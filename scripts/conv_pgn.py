import chess.pgn

input_pgn = "8moves_v3.pgn"
output_txt = "opening_uci.text"

count = 0

with (
    open(input_pgn, encoding="utf-8", errors="replace") as pgn,
    open(output_txt, "w") as out,
):
    while (game := chess.pgn.read_game(pgn)) is not None:
        uci_moves = " ".join(move.uci() for move in game.mainline_moves())
        if uci_moves:
            out.write(uci_moves + "\n")
            count += 1

print(f"Converted {count} games to {output_txt}")
