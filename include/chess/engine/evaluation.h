#pragma once
const int MID_STAGE = 0;
const int LATE_STAGE = 1;

inline int get_black_equivalent_square(int square) { return get_file(square) + (7 - get_rank(square)) * 8; }
void precompute_pst();

void evaluate_piece_placement(Position &position, int &score);
void evaluate_material(Position &position, int &score);
int get_piece_value(PieceType type);
int evaluate(Position &position);
int quience(Position &position);