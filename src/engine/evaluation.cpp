#include <atomic>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/evaluation.h>

int pst[12][64] = {};

void precompute_pst() {
  for (int square = SQ_A1; square <= SQ_H8; square++) {
    const int file = square % 8;
    const int rank = square / 8;

    int center_dist = std::max((std::abs(3 - file) - (file > 3 ? 1 : 0)), (std::abs(3 - rank) - (rank > 3 ? 1 : 0)));

    pst[PAWN + MID_STAGE][square] = (rank * 5) + ((3 - std::abs(3 - file)) * 3);
    pst[PAWN + LATE_STAGE][square] = rank * 12;

    pst[KNIGHT + MID_STAGE][square] = (3 - center_dist) * 10 - (center_dist == 3 ? 15 : 0);
    pst[KNIGHT + LATE_STAGE][square] = (3 - center_dist) * 8;

    pst[KING + MID_STAGE][square] = (rank == 0 && (file <= 2 || file >= 6)) ? 25 : -center_dist * 10;
    pst[KING + LATE_STAGE][square] = (3 - center_dist) * 15;
  }
}

int get_piece_value(PieceType type) {
  switch (type) {
  case PieceType::PAWN: return 100;
  case PieceType::KNIGHT: return 320;
  case PieceType::BISHOP: return 330;
  case PieceType::ROOK: return 500;
  case PieceType::QUEEN: return 900;
  default: return 0;
  }
}

void evaluate_material(Position &position, int &score) {
  for (int i = 0; i < 12; i++) {
    int perspective = i < 6 ? 1 : -1;
    PieceType piece_type = static_cast<PieceType>(i % 6);
    if (piece_type == KING) continue;
    score += get_piece_value(piece_type) * count_bits(position.piece_boards[i]) * perspective;
  }
}

void evaluate_piece_placement(Position &position, int &score) {
  int game_stage = MID_STAGE;
  for (int i = 0; i < 12; i++) {
    int perspective = i < 6 ? 1 : -1;
    PieceType piece_type = static_cast<PieceType>(i % 6);
    U64 bitboard = position.piece_boards[i];
    while (bitboard) {
      int square = i < 6 ? pop_lsb(bitboard) : get_black_equivalent_square(pop_lsb(bitboard));
      score += pst[piece_type + game_stage][square] * perspective;
    }
  }
}

int evaluate(Position &position) {
  int score = 0;
  evaluate_material(position, score);
  evaluate_piece_placement(position, score);

  return score;
}