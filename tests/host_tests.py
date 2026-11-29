"""Exercise the compiled C main and check every emitted command pair."""
import os
import subprocess
import sys

exe, case = sys.argv[1:]
initial = "0 forward clean_on\n"
# A closed consumer must stop the program at startup or on a later tick.
if case == "input_error":
    with open(os.devnull, "wb") as unreadable:
        result = subprocess.run([exe], stdin=unreadable, capture_output=True, timeout=5)
    if result.returncode == 0 or result.stdout.splitlines() != [initial.strip().encode("ascii")]:
        raise SystemExit("unreadable input must fail before the first tick")
    raise SystemExit(0)

if case == "output_closed":
    reader, writer = os.pipe()
    os.close(reader)
    with os.fdopen(writer, "wb") as sink:
        result = subprocess.run([exe], input=b"", stdout=sink, restore_signals=False, timeout=5)
    raise SystemExit(result.returncode == 0)

if case == "output_closed_after_start":
    with subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, restore_signals=False) as child:
        if child.stdout.readline().rstrip() != initial.strip().encode("ascii"):
            raise SystemExit("missing startup command")
        child.stdout.close()
        child.stdin.write(b"----\n")
        child.stdin.close()
        status = child.wait(timeout=5)
    raise SystemExit(status == 0)

cases = {
    "independent": ("-1--\n--1-\n---1\n1---\n----\n",
                    initial + "1 forward clean_on\n2 forward clean_on\n"
                    "3 forward clean_up\n4 stop clean_up\n5 stop clean_up\n", True),
    "startup": ("", initial, True),
    "partial": ("1-1-\n-1--\n----\n----\n----\n",
                initial + "1 turn_left clean_off\n2 turn_left clean_off\n"
                "3 turn_left clean_off\n4 forward clean_on\n5 backward clean_off\n", True),
    "dust": ("---1\r\n1---\n0---\n---0", initial + "1 forward clean_up\n"
             "2 stop clean_up\n3 stop clean_up\n4 forward clean_on\n", True),
    "right": ("1100\n", initial + "1 turn_right clean_off\n", True),
    "bad_sample": ("---0\n-2--\n", initial + "1 forward clean_on\n", False),
    "truncated": ("--", initial, False),
    "extra": ("00001\n", initial, False),
    "blank": ("\n", initial, False),
    "bare_cr": ("0000\rx", initial, False),
}
data, expected, valid = cases[case]
result = subprocess.run([exe], input=data.encode("ascii"), capture_output=True, timeout=5)
actual = result.stdout.decode("ascii").replace("\r\n", "\n")
if actual != expected or (result.returncode == 0) != valid:
    raise SystemExit(f"{case}: status={result.returncode}, output={actual!r}, "
                     f"expected={expected!r}, stderr={result.stderr!r}")
