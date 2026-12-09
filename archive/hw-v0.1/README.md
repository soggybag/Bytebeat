# Bytebeat hw-v0.1: archived revision

- **Git tag:** `hw-v0.1` (commit `361e3a3`, 2026-12-09)
- **Tag note:** Board v0.1 (main board + front panel) ordered from JLCPCB 2026-12-09
- **Archived:** 2026-12-09 with `_tools/archive_version.py`

## Finding a part

1. Open `Bytebeat_ibom.html` in a browser. Type a reference (R14) or a value (100k) in the filter box; the part lights up on the board.
   - Hover over a pad to see its net.
   - F / B switch sides.
2. Find the same reference in `Bytebeat_schematic.pdf` with Cmd-F.
3. `Bytebeat_board_front.pdf` / `_back.pdf` are printable: page 1 has the outlines and references, page 2 the copper. The back is mirrored, as you see it holding the board.

## Files

- `Bytebeat_board_back.pdf`
- `Bytebeat_board_front.pdf`
- `Bytebeat_ibom.html`
- `Bytebeat_render_bottom.png`
- `Bytebeat_render_top.png`
- `Bytebeat_schematic.pdf`
- `docs`/
- `parts.csv`
- `production`/

`production/` holds the files sent to JLCPCB for this revision: Bytebeat.zip, Bytebeat_hand_solder.csv, bom.csv, designators.csv, positions.csv, Front-Panel/Front-Panel.zip.
