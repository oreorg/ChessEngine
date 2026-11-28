#pragma once
#include <chess/core/bitboard.h>

const int MID_STAGE = 0;
const int LATE_STAGE = 1;

inline int get_black_equivalent_square(int square) { return bitboard::get_file(square) + (7 - bitboard::get_rank(square)) * 8; }
void precompute_pst();

int get_current_stage(Position &position);

void evaluate_piece_placement(Position &position, int &score, int &game_stage);
void evaluate_material(Position &position, int &score);
int get_piece_value(PieceType type);
int evaluate(Position &position);
int quience(Position &position);