# Production coverage

GCC/gcov 15.2.0. CTest passed 43 cases.

| Source | Statement | Branch | MC/DC conditions | MC/DC outcomes | Line |
|---|---:|---:|---:|---:|---:|
| actuators.c | 4/4 (100.00%) | n/a | n/a | n/a | 10/10 (100.00%) |
| controller.c | 44/45 (97.78%) | 39/40 (97.50%) | 17/17 (100.00%) | 34/34 (100.00%) | 59/60 (98.33%) |
| host.c | 28/28 (100.00%) | 31/32 (96.88%) | 13/14 (92.86%) | 27/28 (96.43%) | 42/42 (100.00%) |
| main.c | 13/13 (100.00%) | 10/10 (100.00%) | 5/5 (100.00%) | 10/10 (100.00%) | 14/14 (100.00%) |
| sensors.c | 14/14 (100.00%) | 8/8 (100.00%) | 4/4 (100.00%) | 8/8 (100.00%) | 25/25 (100.00%) |
| tick.c | 2/2 (100.00%) | n/a | n/a | n/a | 5/5 (100.00%) |
| **Total** | 105/106 (99.06%) | 88/90 (97.78%) | 39/40 (97.50%) | 79/80 (98.75%) | 155/156 (99.36%) |

The 90% gate applies to aggregate production statements, branches and masking MC/DC. A complete MC/DC condition requires both independent outcomes. The outcomes column also shows GCC's native outcome count. Cells marked n/a have an empty denominator.

Statement counts use C syntax-tree statement entries and automatic initializers. Each maps to its own gcov source counter. A loop header counts once. Labels, braces, function signatures and static initialization contribute no executable statements.

## Uncovered obligations

- `controller.c` statements at lines 106.
- `controller.c` branches at lines 91.
- `host.c` branches at lines 79.
- `host.c` conditions at lines 79.

Gate result: **PASS**.
