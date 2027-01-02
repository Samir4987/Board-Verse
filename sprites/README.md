# BOARDVERSE Sprites

Place replaceable sprite artwork here. Use transparent PNG where possible and keep sprite dimensions close to the intended on-screen size.

## Planned layout

- `chess/` — pawn, rook, knight, bishop, queen, and king.
- `checkers/` — regular and crowned pieces.
- `ludo/` — player tokens, dice, and home markers.
- `snake-ladder/` — snakes, ladders, and board decorations.
- `pool/` — balls, cue, pockets, and table details.
- `carrom/` — coins, striker, queen, and board details.
- `disc-pool/` — discs, pockets, and table details.
- `ui/` — shared icons and menu sprites.

The current game still has built-in procedural fallback artwork. Adding files here does not automatically replace in-game sprites yet; asset loading and per-piece image/voice assignment will be connected in a later implementation step.
