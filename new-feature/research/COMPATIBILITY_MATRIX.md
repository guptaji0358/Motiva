# Compatibility matrix

Only observed rows may be filled. Empty rows mean "not run".

| Windows build | DPI scale | Monitors | Explorer restart | Items | SelectAndPositionItems read | Set+verify | Persist restart | Off-screen | Date | Evidence |
|---|---|---|---|---|---|---|---|---|---|---|
| 10.0.26300 (Windows 11 Home, dev machine) | unknown (E-05) | 1 known (E-06: second monitor unknown) | not run | PASS (24 items, T02) | PASS (positions read, T02) | not run (T05, needs approval) | not run | not run | 2026-12-12 | research/logs/poc-2026-12-12-T01-T03.log |

Notes:
- Dev machine build from the environment (`Windows 11 Home Single Language 10.0.26300`).
- Add rows only with a link to a log file in `research/logs/`.

| 10.0.26300 (M01 writes, same machine) | 100% (DPI 96) | 1 (E-06 not run) | 2 restarts | 24 items | PASS | T05 FAIL (snapped to grid) | FAIL (moved on restart) | FAIL (302,0 after restart) | 2026-12-12 | research/logs/poc-2026-12-12-T05..T08 |
| 10.0.26300 (M01 T09, same machine) | 100% (DPI 96) | 1 (multi-monitor not run) | not run | 24 items | PASS | FAIL: target (100,100), observed (90,102) | not run | not run | 2026-12-25 | research/logs/poc-2026-12-25-T05-set-100-100-100pct.log |
| 10.0.26300 (M01 T09, same machine) | 125% (DPI 120) | 1 (multi-monitor not run) | not run | 24 items | PASS | FAIL: target (100,100), observed (112,124) | not run | not run | 2026-12-25 | research/logs/poc-2026-12-25-T09-set-100-100-125pct.log |
| 10.0.26100.10248 (as recorded in the soak log) | not recorded | not recorded | 100 forced restarts, 100 Recovered | 50 test items, 19 user icons | PASS | PASS (5000 re-apply writes) | FAIL (50/50 drift every restart) | not run | 2026-12-16 | research/m06-t01-soak.md, research/logs/m06-t01-live-full-2026-12-16/ |
| 10.0.26300 (M06-T01 rerun, same machine) | not recorded | 1 | 100 forced restarts, 100 Recovered | 50 test items, 27 own icons | PASS | PASS (5000 re-apply writes) | FAIL (50/50 drift every restart) | not run | 2026-12-31 | research/m06-t01-soak.md, research/logs/m06-t01-live-full-2026-12-31/ |

- Not a matrix row: the T03 scale test (500 and 5,000 items, off-screen Explorer view, build 10.0.26300) is in research/m06-t03-scale.md.
- The soak log records build 26100.10248 while other records from the same machine say 10.0.26300. The difference is not explained.
