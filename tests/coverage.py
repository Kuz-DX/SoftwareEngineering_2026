"""Run CTest with fresh profiles and enforce the three production coverage gates."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET

from pycparser import c_ast, c_parser

ROOT = Path(__file__).resolve().parents[1]
METRICS = ("Statement", "Branch", "MC/DC conditions", "MC/DC outcomes", "Line")


def executable_statements(node):
    """Walk statement positions only. A for header is one iteration statement."""
    if node is None:
        return
    if isinstance(node, c_ast.Compound):
        for item in node.block_items or ():
            yield from executable_statements(item)
    elif isinstance(node, (c_ast.Case, c_ast.Default)):
        for item in node.stmts or ():
            yield from executable_statements(item)
    elif isinstance(node, c_ast.Decl):
        if node.init is not None and "static" not in node.storage:
            yield node
    elif isinstance(node, c_ast.If):
        yield node
        yield from executable_statements(node.iftrue)
        yield from executable_statements(node.iffalse)
    elif isinstance(node, (c_ast.For, c_ast.While, c_ast.Switch)):
        yield node
        yield from executable_statements(node.stmt)
    elif isinstance(node, (c_ast.Assignment, c_ast.UnaryOp, c_ast.FuncCall,
                           c_ast.Break, c_ast.Return, c_ast.Continue)):
        yield node
    else:
        raise ValueError(f"Review statement mapping for {type(node).__name__} at {node.coord}")


def statement_lines(source, gcc):
    # Keep project declarations and GCC's original source coordinates after macro expansion.
    preprocessed = subprocess.check_output(
        [gcc, "-std=c11", "-E", "-ftrack-macro-expansion=0", "-Iinclude",
         source.relative_to(ROOT)], cwd=ROOT, encoding="utf-8")
    lines = []
    project_file = False
    for line in preprocessed.splitlines():
        marker = re.match(r'^# (\d+) "([^"]+)"', line)
        if marker:
            name = marker[2]
            path = (ROOT / name).resolve()
            project_file = not name.startswith("<") and path.parent in (ROOT/"src", ROOT/"include")
            if project_file:
                lines.append(f'#line {marker[1]} "{path.as_posix()}"')
        elif project_file:
            lines.append(line)
    tree = c_parser.CParser().parse("\n".join(lines))
    result = []
    for function in tree.ext:
        if isinstance(function, c_ast.FuncDef):
            result.extend(n.coord.line for n in executable_statements(function.body))
    if not result or len(result) != len(set(result)):
        raise ValueError(f"{source}: each executable statement needs its own source line")
    return result


def measure(record, source, gcc):
    lines = {line["line_number"]: line for line in record["lines"]}
    statements = statement_lines(source, gcc)
    missing = set(statements) - lines.keys()
    if missing:
        raise ValueError(f"{source}: no gcov counter for statement(s) {sorted(missing)}")
    branches = [b for line in lines.values() for b in line["branches"]]
    conditions = [c for line in lines.values() for c in line["conditions"]]
    atom_count = sum(c["count"] // 2 for c in conditions)
    incomplete = sum(len(set(c["not_covered_true"]) | set(c["not_covered_false"])) for c in conditions)
    stats = [(sum(lines[n]["count"] > 0 for n in statements), len(statements)),
             (sum(b["count"] > 0 for b in branches), len(branches)),
             (atom_count - incomplete, atom_count),
             (sum(c["covered"] for c in conditions), 2 * atom_count),
             (sum(line["count"] > 0 for line in lines.values()), len(lines))]
    details = {
        "statements": [n for n in statements if not lines[n]["count"]],
        "branches": [n for n, line in lines.items() if any(not b["count"] for b in line["branches"])],
        "conditions": [n for n, line in lines.items()
                       if any(c["count"] != c["covered"] for c in line["conditions"])],
    }
    return stats, details


def ratios(stats):
    return " | ".join(f"{hit}/{total} ({100 * hit/total:.2f}%)" if total else "n/a"
                      for hit, total in stats)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--report", type=Path, help="write a Markdown report")
    parser.add_argument("--gcov", default="gcov", help="gcov matching the CMake GCC compiler")
    args = parser.parse_args()
    build = args.build.resolve()
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
    def setting(key):
        return re.search(rf"^{key}:[^=]+=(.+)$", cache, re.MULTILINE)[1]

    if setting("RVC_COVERAGE") != "ON":
        raise SystemExit("Configure with -DRVC_COVERAGE=ON")
    subprocess.run([setting("CMAKE_COMMAND"), "--build", build], check=True)
    sources = {p.name: p for p in (ROOT/"src").rglob("*.c")}
    rows = []
    gaps = []
    totals = [[0, 0] for _ in METRICS]
    with tempfile.TemporaryDirectory(dir=build, prefix="coverage-") as scratch:
        work = Path(scratch)
        # CTest cases run in the build directory. Strip the embedded build path,
        # including non-ASCII Windows components, and collect into an empty directory.
        env = dict(os.environ, GCOV_PREFIX=work.name, GCOV_PREFIX_STRIP="999")
        subprocess.run([setting("CMAKE_CTEST_COMMAND"), "--no-tests=error", "--output-on-failure",
                        "-j1", "--output-junit", str(work/"tests.xml")],
                       cwd=build, env=env, check=True)
        cases = ET.parse(work/"tests.xml").findall(".//testcase")
        if not cases or any(case.get("status") != "run" for case in cases):
            raise SystemExit("At least one test was missing or skipped")
        compile_commands = json.loads((build/"compile_commands.json").read_text(encoding="utf-8"))
        for entry in compile_commands:
            source = Path(entry["file"]).resolve()
            if source.parent != ROOT/"src" or source.suffix != ".c":
                continue
            name = source.name
            sources.pop(name)
            notes = (Path(entry["directory"])/entry["output"]).with_suffix(".gcno")
            if not (work/(name+".gcda")).is_file():
                raise SystemExit(f"Fresh runtime profile missing for {name}")
            shutil.copyfile(notes, work/notes.name)
            raw = subprocess.check_output([args.gcov, "-j", "-b", "-g", "-t", notes.name], cwd=work)
            data = json.loads(raw)
            version = data["gcc_version"]
            record, = (f for f in data["files"] if Path(f["file"]).resolve() == source)
            stats, details = measure(record, source, setting("CMAKE_C_COMPILER"))
            rows.append(f"| {name} | {ratios(stats)} |")
            for total, (hit, count) in zip(totals, stats):
                total[0] += hit
                total[1] += count
            for kind, numbers in details.items():
                if numbers:
                    gaps.append(f"- `{name}` {kind} at lines {', '.join(map(str, numbers))}.")
    if sources or not rows:
        raise SystemExit(f"Missing production coverage for {list(sources)}")
    passed = all(count > 0 and 10 * hit >= 9 * count for hit, count in totals[:4])
    report = "\n".join([
        "# Production coverage", "", f"GCC/gcov {version}. CTest passed {len(cases)} cases.",
        "", "| Source | " + " | ".join(METRICS) + " |", "|---|" + "---:|"*len(METRICS),
        *sorted(rows), f"| **Total** | {ratios(totals)} |", "",
        "The 90% gate applies to aggregate production statements, branches and masking MC/DC. "
        "A complete MC/DC condition requires both independent outcomes. The outcomes column "
        "also shows GCC's native outcome count. Cells marked n/a have an empty denominator.", "",
        "Statement counts use C syntax-tree statement entries and automatic initializers. "
        "Each maps to its own gcov source counter. A loop header counts once. Labels, braces, "
        "function signatures and static initialization contribute no executable statements.", "",
        "## Uncovered obligations", "", *(gaps or ["All obligations covered."]), "",
        f"Gate result: **{'PASS' if passed else 'FAIL'}**.", ""])
    print(report)
    if args.report:
        args.report.write_text(report, encoding="utf-8")
    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
