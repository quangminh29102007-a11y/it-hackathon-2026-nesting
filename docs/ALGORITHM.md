# Algorithm

## Pipeline

```
input.json ─► parse ─► orientations (rotate, rasterize) ─► Phase 1: binary search on n (greedy BLF)
                                                       ─► Phase 2: parallel improvement until time limit
                                                              ├─ tile workers   (periodic nesting of m sets)
                                                              └─ squeaky-wheel  (whole sheet, n+1 target)
          output.json ◄─ write 10 decimals ◄─ exact vector check (drop any bad set) ◄─ best n
```

## 1. Geometry and the 1 mm gap (never violated)

- Each piece is **dilated by r = 0.5 mm + 0.002 mm** (safety).
- **Conservative rasterization** (cell = 1 mm): a cell is marked if the closed cell square touches the dilated
  shape. Tested exactly (square-to-segment distance + scanline interior), no sampling.
- Two pieces whose marked cells are disjoint ⇒ their dilated shapes are disjoint ⇒ **distance ≥ 1.004 mm**.
- Placements are whole-cell offsets, so one mask per (piece type, angle) is exact for every position.
- The sheet edge needs no gap: positions are limited with the **exact** bounding box of the rotated piece.
- Before writing, an **independent exact checker** (segment–segment distances, point-in-polygon, circles)
  re-checks every pair with a 1.001 mm threshold. Any failing set is removed (complete sets only).

## 2. Placement: bottom-left fill on bitset rows

- The sheet is a bit grid: 1500 rows × 6000 columns, 64 cells per machine word.
- `findLeftmost(mask)`: smallest x (then smallest y) where the mask fits.
  For each row y the scan **jumps**: when a mask row is blocked at column `o`, x moves directly to the next
  free run long enough for that row (`nextZeroRun`, using `ctz` on words). Blocking rows move to the front.
- Big pieces: rows are scanned with a coarse step (rows/24), then refined around the best row, then the piece
  slides down while it fits.
- Rotation choice: every allowed angle (0/90/180/270 by default) is searched; score = `x + α·width`
  (α varies between attempts).

## 3. Search on n (number of complete sets)

- Upper bound: `n_ub = floor(L·W / A_set)`. Stop immediately if reached (run time is a tie-breaker).
- **Phase 1**: binary search on n with the deterministic greedy (largest area first).
- **Phase 2** (threads):
  - **Squeaky wheel** on the whole sheet for target n+1: pieces that did not fit get a higher priority next time;
    small noise; shake on stagnation.
  - **Periodic tiles**: all sets are identical, so pack m sets (m = 1..6) in a 1500-wide tile, optimise the order
    with local search (swap / insert / reverse / change α), compute the **smallest interlocking period**
    between copies (forbidden-shift intervals from row runs), repeat the tile along the sheet, then add extra
    complete sets greedily in the space left.

## 4. Complexity (typical)

| Item | Cost |
|---|---|
| Mask per (type, angle) | O(perimeter/h · r/h) |
| One `findLeftmost` | O(rows/step × jumps) word operations |
| One full attempt | 0.05–1 s for 300–1700 pieces |

## 5. Known limits / next steps (roadmap)

1. **180° pair clusters**: pre-nest two identical pieces (one rotated 180°); trouser pieces become 5–15 points
   more rectangular. Pack clusters as single items.
2. **Exact compaction**: after raster placement, slide each piece left/down with exact distance checks to
   recover the ~0.5–1 mm raster slack per contact.
3. **Finer resolution (0.5 mm)** when time allows (slower, tighter).
4. More angles near 0°/180° (±2…10°) for interlocking curves.
5. Overlap-minimisation local search (GLS-style) for the last few percent.
