# Report: what the video shows and what matters most

The screen recording scrolls through two documents and ends on two links:

- **03 – Thể lệ IT Hackathon 2026** (rules, 16 pages, issued 02/12/2026 by Đoàn Khoa CNTT, HCMIU).
- **02 – Đề thi IT Hackathon 2026, Vòng loại** (the official qualifying problem).
- Demo (checker + manual placement): https://it-hackathon-2026.vercel.app/
- Dataset: https://github.com/miqua2308/ITHackathon (1000 training inputs)

There is no useful speech in the video: it is a silent scroll.

---

## 1. Very critical points (problem / checker)

| # | Point | What it means for the code |
|---|---|---|
| 1 | **Score = WA = L·W − n·A_set**, ranking by **total WA over a hidden test set** | Only `n` matters; A_set is fixed |
| 2 | **Tie (|ΔWA| < 0.01 mm²) → faster run wins** | Stop as soon as `n` = area upper bound; do not waste time |
| 3 | **2 minutes per test**. Over time **or** invalid → WA = L·W (counted as n = 0) | Hard wall-clock budget with margin (default 60 s) |
| 4 | **Gap ≥ 1 mm between every pair of pieces** (also inside one set), **not** needed to the sheet edge; touching the edge is OK; exactly 1 mm is OK | Dilate each piece by 0.5 mm + safety |
| 5 | **"Only one gap violation ⇒ n = 0"** (note under "Sử dụng dữ liệu") | Zero tolerance: exact vector re-check before writing |
| 6 | Checker tolerance **ε = 1e-6 mm**; it fits rotation+translation (vertex mean + complex rotation) and requires every vertex within ε | Print **≥ 9 decimals** (we print 10); compute vertices directly from input |
| 7 | **Any rotation, never flip**. Mirror pieces (left/right leg) are separate types | Only rigid transforms |
| 8 | **Vertex order must be kept**; missing one vertex ⇒ that set is not counted | Output in input order |
| 9 | **Output keys: `set_id` (int, from 1), `piece_id`, `vertices` / `center`** | Not `id` / `set_index` (the earlier draft prompt had the wrong keys) |
| 10 | **No incomplete sets** in the output | Only full sets are written |
| 11 | Input: `L`, `W` integers; vertices **CCW**, ≤ 6 decimals; **radius = integer ≥ 1**; 3–256 vertices; ≤ 30 types, ≤ 40 pieces/set; collinear vertices allowed | Parser + circles supported |
| 12 | **Bitmaps are allowed for searching**, but the final answer is checked with exact geometry; a 1 mm raster can break the 1 mm gap | Conservative raster + exact check (done) |
| 13 | **Forbidden**: recognising test files (name/hash/size) to return prepared layouts; **network access** at run time | Solver computes everything from the input |
| 14 | Training data: real **trouser pattern pieces**, 6–16 types, 9–40 pieces/set, 4–96 vertices, **no circles** (tests may still have circles) | Area upper bound n ≈ 7–44, median ≈ 21 |

## 2. Very critical points (rules / preparation)

- **Deadlines**: registration and qualifying problem: 03/12 → **20/12/2026 23:59**. Qualifying judging **21/12** (≤ 10 teams to the final). List 22/12.
- **Final**: 26/12 08:00 opening and final task; coding 09:00 26/12 → ~11:00 27/12; **submit before 11:15 27/12**; pitch 13:00; awards 14:30.
- **Final product must extend the qualifying product** ("phát triển thêm" is announced at the start of the final).
- **Final repo**: create a **new repository after the final task is announced**, give the organisers read access, **commit at least every 2 hours**.
- **Own code written before the contest** may be reused **only if it was public before the opening day (26/12) and declared**; that part earns no creativity/technical points. → **Push this repo publicly before 26/12 and declare it.**
- **AI tools are allowed only if declared** (tool, scope, purpose) on the organisers' form. Not declaring = up to −30 points or disqualification. → see `docs/AI_USAGE.md`.
- Submission: repo link + **README (install/run)**, **slides ≤ 12 pages**, **demo video ≤ 3 min**. The **git tag at the deadline** is the graded version. Late < 15 min = −5…15 points.
- Pitch **5 min + 3 min Q&A**; at least one member must stay in the contest area; no leaving at night.
- Team: **3–5 members**, one leader; max 2 member changes before the final list.
- Rubric (100): Creativity 20 · **Technical & AI 25** · Feasibility/value 20 · Product & demo 15 · Presentation 10 · Responsible AI 10. Tie-break: criterion 2 → 1 → 6.
- Prizes: 1st 15.5M VND, 2nd 5.5M, 3rd 2.5M, + two 1.1M idea prizes.

## 3. Why C++

Ties on WA are broken by run time, and a sheet can hold up to ~1,700 pieces (44 sets × 40 pieces), each search scanning a 6000 × 1500 grid many times. C++ with bitset rows (64 cells per instruction) gives about 10–50× more search attempts per second than Python + Shapely in the same 2-minute budget.

## 4. Open questions (ask the organisers if unclear)

1. **How is the program run?** (command line args vs stdin/stdout, OS, compiler, single core?) → decides default flags.
2. **Conflict**: "one gap violation ⇒ n = 0" vs "violating sets are subtracted". We assume the strict one.
3. **How does total WA combine with the 100-point rubric?** (The problem says ranking by WA, the rules give a jury rubric.)
4. **How is run time measured** (wall clock, CPU time, with or without threads)?
5. **Hidden tests**: same L × W? circles? more than 40 pieces?
