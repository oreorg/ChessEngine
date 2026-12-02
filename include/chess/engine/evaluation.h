#pragma once
#include <chess/core/bitboard.h>

namespace engine {
  const int MID_STAGE = 0;
  const int LATE_STAGE = 1;

  inline int get_black_equivalent_square(int square) { return bitboard::get_file(square) + (7 - bitboard::get_rank(square)) * 8; }
  namespace pst {
    void init();
  }

  int get_current_stage(Position &position);
  namespace evaluate {
    int piece(PieceType type);
    void piece_placement(Position &position, int &score, int &game_stage);
    void material(Position &position, int &score);
  }; // namespace evaluate
  int eval(Position &position);
} // namespace engine