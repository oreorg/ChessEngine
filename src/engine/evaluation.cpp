#include <atomic>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/evaluation.h>

const int MAX_PHASE = 24;

int pst[12][64] = {};

void precompute_pst() {
  for (int square = SQ_A1; square <= SQ_H8; square++) {
    const int file = square % 8;
    const int rank = square / 8;

    // Chebyshev distance to the 4 central squares (d4/e4/d5/e5), in range 0..3
    const int file_dist = (file < 3) ? (3 - file) : (file > 4 ? file - 4 : 0);
    const int rank_dist = (rank < 3) ? (3 - rank) : (rank > 4 ? rank - 4 : 0);
    const int center_dist = std::max(file_dist, rank_dist);

    // Distance to main diagonals (a1-h8 and h1-a8): 0 on main diagonals, up to 3-4 off them
    const int diag_dist = std::min(std::abs(file - rank), std::abs((7 - file) - rank));

    // PAWN
    pst[PAWN + MID_STAGE][square] = (rank * 5) + ((3 - std::abs(3 - file)) * 3);
    pst[PAWN + LATE_STAGE][square] = rank * 12;

    // KNIGHT
    pst[KNIGHT + MID_STAGE][square] = (3 - center_dist) * 10 - (center_dist == 3 ? 15 : 0);
    pst[KNIGHT + LATE_STAGE][square] = (3 - center_dist) * 8;

    // BISHOP: likes long diagonals & central/fianchetto squares; avoids rim/corner traps early
    const bool rim = (file == 0 || file == 7 || rank == 0 || rank == 7);
    pst[BISHOP + MID_STAGE][square] = ((3 - diag_dist) * 5) + ((3 - center_dist) * 4) - (rim ? 10 : 0);
    pst[BISHOP + LATE_STAGE][square] = ((3 - diag_dist) * 4) + ((3 - center_dist) * 6);

    // ROOK: rewards 7th rank (rank == 6 for White) and central/active files; penalizes corner clutter
    const bool seventh_rank = (rank == 6);
    const bool central_file = (file == 3 || file == 4);
    const bool corner = ((file == 0 || file == 7) && (rank == 0 || rank == 7));
    pst[ROOK + MID_STAGE][square] = (seventh_rank ? 20 : 0) + (central_file ? 6 : 0) - (corner ? 12 : 0);
    pst[ROOK + LATE_STAGE][square] = (seventh_rank ? 25 : 0) + ((3 - center_dist) * 5);

    // QUEEN: slight penalty on exposed edge/back-rank early; favors centralization & endgame activity
    pst[QUEEN + MID_STAGE][square] = ((3 - center_dist) * 5) - (rim ? 8 : 0);
    pst[QUEEN + LATE_STAGE][square] = ((3 - center_dist) * 10);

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

int get_current_stage(Position &position) {
  int phase = 0;
  for (int i = 0; i < 12; i++) {
    int index = i % 6;
    const PieceType type = static_cast<PieceType>(index);
    if (type == KING) continue;
    if (type == BISHOP) index -= 1;
    phase += bitboard::count_bits(position.piece_boards[i]) * index;
  }
  if (phase > MAX_PHASE) phase = MAX_PHASE;

  return phase > 12 ? MID_STAGE : LATE_STAGE;
}

void evaluate_material(Position &position, int &score) {
  for (int i = 0; i < 12; i++) {
    int perspective = i < 6 ? 1 : -1;
    PieceType piece_type = static_cast<PieceType>(i % 6);
    if (piece_type == KING) continue;
    score += get_piece_value(piece_type) * bitboard::count_bits(position.piece_boards[i]) * perspective;
  }
}

void evaluate_piece_placement(Position &position, int &score, int &game_stage) {
  for (int i = 0; i < 12; i++) {
    int perspective = i < 6 ? 1 : -1;
    PieceType piece_type = static_cast<PieceType>(i % 6);
    U64 bitboard = position.piece_boards[i];
    while (bitboard) {
      int square = bitboard::pop_lsb(bitboard);
      score += pst[piece_type + game_stage][square] * perspective;
    }
  }
}

int evaluate(Position &position) {
  int game_stage = get_current_stage(position);
  int score = 0;
  evaluate_material(position, score);
  evaluate_piece_placement(position, score, game_stage);

  return score;
}