#include <atomic>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/evaluation.h>

const int MAX_PHASE = 24;
namespace engine {
  namespace pst {

    int array[12][64] = {};
    void init() {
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
        array[PAWN + MID_STAGE][square] = (rank * 5) + ((3 - std::abs(3 - file)) * 3);
        array[PAWN + LATE_STAGE][square] = rank * 12;

        // KNIGHT
        array[KNIGHT + MID_STAGE][square] = (3 - center_dist) * 10 - (center_dist == 3 ? 15 : 0);
        array[KNIGHT + LATE_STAGE][square] = (3 - center_dist) * 8;

        // BISHOP: likes long diagonals & central/fianchetto squares; avoids rim/corner traps early
        const bool rim = (file == 0 || file == 7 || rank == 0 || rank == 7);
        array[BISHOP + MID_STAGE][square] = ((3 - diag_dist) * 5) + ((3 - center_dist) * 4) - (rim ? 10 : 0);
        array[BISHOP + LATE_STAGE][square] = ((3 - diag_dist) * 4) + ((3 - center_dist) * 6);

        // ROOK: rewards 7th rank (rank == 6 for White) and central/active files; penalizes corner clutter
        const bool seventh_rank = (rank == 6);
        const bool central_file = (file == 3 || file == 4);
        const bool corner = ((file == 0 || file == 7) && (rank == 0 || rank == 7));
        array[ROOK + MID_STAGE][square] = (seventh_rank ? 20 : 0) + (central_file ? 6 : 0) - (corner ? 12 : 0);
        array[ROOK + LATE_STAGE][square] = (seventh_rank ? 25 : 0) + ((3 - center_dist) * 5);

        // QUEEN: slight penalty on exposed edge/back-rank early; favors centralization & endgame activity
        array[QUEEN + MID_STAGE][square] = ((3 - center_dist) * 5) - (rim ? 8 : 0);
        array[QUEEN + LATE_STAGE][square] = ((3 - center_dist) * 10);

        array[KING + MID_STAGE][square] = (rank == 0 && (file <= 2 || file >= 6)) ? 25 : -center_dist * 10;
        array[KING + LATE_STAGE][square] = (3 - center_dist) * 15;
      }
    }
  } // namespace pst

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
  namespace evaluate {
    int piece(PieceType type) {
      switch (type) {
      case PieceType::PAWN: return 100;
      case PieceType::KNIGHT: return 320;
      case PieceType::BISHOP: return 330;
      case PieceType::ROOK: return 500;
      case PieceType::QUEEN: return 900;
      default: return 0;
      }
    }
    void material(Position &position, int &score) {
      for (int i = 0; i < 12; i++) {
        int perspective = i < 6 ? 1 : -1;
        PieceType piece_type = static_cast<PieceType>(i % 6);
        if (piece_type == KING) continue;
        score += engine::evaluate::piece(piece_type) * bitboard::count_bits(position.piece_boards[i]) * perspective;
      }
    }

    void piece_placement(Position &position, int &score, int &game_stage) {
      for (int i = 0; i < 12; i++) {
        int perspective = i < 6 ? 1 : -1;
        PieceType piece_type = static_cast<PieceType>(i % 6);
        U64 bitboard = position.piece_boards[i];
        while (bitboard) {
          int square = bitboard::pop_lsb(bitboard);
          score += engine::pst::array[piece_type + game_stage][square] * perspective;
        }
      }
    }

  } // namespace evaluate

  int eval(Position &position) {
    int game_stage = get_current_stage(position);
    int score = 0;
    engine::evaluate::material(position, score);
    engine::evaluate::piece_placement(position, score, game_stage);

    return score;
  }
} // namespace engine