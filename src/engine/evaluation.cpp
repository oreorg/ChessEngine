#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/evaluation.h>

int get_piece_value(PieceType type) {
  switch (type) {
  case PieceType::PAWN: return 100;
  case PieceType::KNIGHT: return 300;
  case PieceType::BISHOP: return 300;
  case PieceType::ROOK: return 500;
  case PieceType::QUEEN: return 900;
  default: return 0;
  }
}

int evaluate_material(Position &position) {
  int white_pieces = 0;
  int black_pieces = 0;
  for (int i = 0; i < 12; i++) {
    int &pieces_to_edit = i < 6 ? white_pieces : black_pieces;
    PieceType piece_type = static_cast<PieceType>(i % 6);
    if (piece_type == KING) continue;
    pieces_to_edit += get_piece_value(piece_type) * count_bits(position.piece_boards[i]);
  }
  return white_pieces - black_pieces;
}

int evaluate_piece_placement(Position &position) {
  int white_bonus = 0;
  int black_bonus = 0;
  for (int i = 0; i < 12; i++) {
    int &bonus_to_edit = i < 6 ? white_bonus : black_bonus;
    PieceType piece_type = static_cast<PieceType>(i % 6);
    U64 bitboard = position.piece_boards[i];
    while (bitboard) {
      int square = i < 6 ? pop_lsb(bitboard) : get_black_equivalent_square(pop_lsb(bitboard));
      bonus_to_edit += bonus[piece_type][square];
    }
  }
  return white_bonus - black_bonus;
}

int evaluate(Position &position) {
  int material = evaluate_material(position);

  int piece_placement = evaluate_piece_placement(position);

  return material + piece_placement;
}