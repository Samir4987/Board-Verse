# BOARDVERSE — Multiplayer Variant Rules

These are BOARDVERSE house variants for games that are normally designed for two players. They preserve each game's core movement and capture ideas while adapting the board and turn order. They are rules specifications; the current prototype does not yet implement these variants.

## Shared multiplayer rules

- The player count is selected in the game room: 1 player vs computer, 2 players, 3 players, or 4 players.
- In 3- and 4-player modes, every seat has its own colour and turn. Turns advance clockwise.
- A player who is eliminated is skipped. The game ends when one player remains, unless a game's team mode says otherwise.
- No player may move or capture their own pieces.
- The UI must show whose turn it is, each player's remaining pieces, and the current game status.
- AI takes one complete turn for its seat; in 3- and 4-player modes it must not take another player's turn.

## Chess

### Two players
Use standard chess: the normal 8×8 board, legal moves, check, checkmate, stalemate, castling, en passant, promotion, and draw rules.

### Three players — three-sided chess (free-for-all)
- Use a 24×24 board grid (3× the normal 8×8 width and height) with a triangular playable region and three armies, one per side, rather than squeezing three armies onto the standard 8×8 board. The 24×24 grid is the layout's coordinate space; cells outside the triangle are inactive.
- Each army uses the normal chess piece movement: king, queen, rooks, bishops, knights, and pawns.
- Turns proceed clockwise. A player may capture either opponent's pieces.
- Check applies to the player whose king is attacked. A player may not make a move that leaves their own king in check.
- A player is checkmated when they have no legal move that removes check; that player is eliminated and their remaining pieces are removed.
- The last player with a king remaining wins. If a position leaves no legal move for any active player without check, the remaining players draw.
- Castling is available only if the chosen three-sided board layout provides a clearly defined home rook and king route; otherwise castling is disabled for this variant. En passant is available only when the board geometry defines an unambiguous adjacent-pawn capture. Promotion occurs on the player's marked far edge.

### Four players — cross-board chess (free-for-all or teams)
- Use a 24×24 board grid (3× the normal 8×8 width and height) in a cross-shaped layout. The four 6×6 corner blocks are inactive, leaving 432 playable squares.
- Place one army on each outer edge, rotated to face the board centre. Each army has the standard chess pieces and pawns.
- Default mode is free-for-all: turns proceed clockwise and any opponent may be captured. The last player with a king remaining wins.
- Optional team mode pairs opposite seats (North–South against East–West). A team wins when both opposing kings are checkmated. A teammate's king is not a legal capture target; checkmate eliminates that seat, and its pieces are removed.
- Check, legal king safety, checkmate, stalemate, and promotion follow chess principles, adapted to the cross-board geometry.
- Castling and en passant are disabled until their routes and edge cases are explicitly implemented for the cross-board layout.

## Checkers

### Two players
Use standard 8×8 checkers on the dark squares: diagonal forward moves, diagonal jumps to capture, multi-jumps when available, and kinging on the far row. A captured piece is removed from play.

### Three players — triangular checkers (free-for-all)
- Use a 24×24 board grid (3× the normal 8×8 width and height) with a triangular playable region, three equal home zones, and three distinct colours. Cells outside the triangle are inactive.
- Each player starts in one home zone and moves toward the opposite side of the triangle.
- Men move one diagonal step forward into an empty playable square and capture by jumping an adjacent opponent piece into an empty square beyond it.
- A capture is compulsory when one is available. Continue a multi-jump while another capture is available.
- A man becomes a king on reaching the far promotion zone. Kings move and capture one diagonal step in either direction.
- A player is eliminated when they have no pieces or no legal move. The last active player wins.

### Four players — four-corner checkers (free-for-all)
- Use a 24×24 board grid (3× the normal 8×8 width and height) in a cross-shaped layout, with the four 6×6 corner blocks inactive, four home zones, and four distinct colours.
- Each player advances from their home zone toward the opposite side; turns proceed clockwise.
- Men move and capture diagonally forward relative to their own starting edge. Kings move and capture diagonally in either direction.
- Captures are compulsory. Multi-jumps must be completed when available. A piece may capture any opponent's piece but never a friendly piece.
- A player is eliminated when they have no pieces or no legal move. The last active player wins.

## Implementation requirements before these modes are marked playable

- Keep the standard 8×8 board for 1-player-vs-AI and 2-player modes. For 3- and 4-player Chess and Checkers, implement a 24×24 coordinate grid with variant-specific active-cell masks, multiple home edges, and per-player ownership.
- Store each seat's colour, pieces, active/eliminated status, and AI/human controller separately.
- Implement legal-move generation and capture rules for each board variant. Never allow arbitrary destination moves.
- Add tests for edge squares, promotion, multi-jumps, check, checkmate, elimination, turn skipping, and end-game detection.
- Keep standard two-player chess and checkers rules unchanged.
