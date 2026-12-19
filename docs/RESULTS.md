# Results (training data)

Settings: `--time 20 --threads 2` (default resolution 1 mm, angles 0/90/180/270), 2-core cloud VM.
Every answer checked with `./validate` (official rules, ε = 1e-6).

| file | types | pieces/set | upper bound n | **n** | WA (mm²) | utilization % | valid |
|---|---|---|---|---|---|---|---|
| set_000000 | 6 | 12 | 35 | **28** | 1,974,007 | 78.1 | yes |
| set_000001 | 10 | 19 | 28 | **22** | 1,967,369 | 78.1 | yes |
| set_000002 | 14 | 26 | 32 | **27** | 1,428,882 | 84.1 | yes |
| set_000100 | 13 | 28 | 21 | **16** | 2,152,682 | 76.1 | yes |
| set_000250 | 15 | 27 | 42 | **34** | 1,715,667 | 80.9 | yes |
| set_000500 | 12 | 28 | 12 | **9** | 2,700,476 | 70.0 | yes |
| set_000600 | 8 | 22 | 37 | **30** | 1,722,444 | 80.9 | yes |
| set_000749 | 16 | 34 | 42 | **35** | 1,622,630 | 82.0 | yes |
| set_000900 | 15 | 31 | 20 | **16** | 1,965,247 | 78.2 | yes |
| set_000999 | 12 | 18 | 24 | **18** | 2,431,857 | 73.0 | yes |

Total n = 235 on these 10 files. Utilization 70–84 %.
The upper bound assumes 100 % fill (impossible with curved pieces and the 1 mm gap).

Re-generate: `scripts/run_all.sh data/train results 20 10`.
