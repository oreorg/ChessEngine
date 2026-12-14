#include <array>
#include <chess/core/move_generator.h>
#include <chess/core/position.h>
#include <chess/engine/bitboard.h>
#include <chess/engine/evaluation.h>
#include <chess/engine/pst.h>

const int MAX_PHASE = 24;
namespace engine {
  int get_current_stage(Position& position) {
    int phase = 0;
    for (int i = 0; i < 12; i++) {
      int index            = i % 6;
      const PieceType type = static_cast<PieceType>(index);
      if (type == KING) continue;
      phase += bitboard::count_bits(position.piece_boards[i]) * index;
    }
    if (phase > MAX_PHASE) phase = MAX_PHASE;

    return phase > 12 ? MID_STAGE : LATE_STAGE;
  }

  int eval(Position& position) {
    int game_stage = engine::get_current_stage(position);
    int score      = 0;
    engine::evaluate::material(position, score);
    engine::evaluate::piece_placement(position, score, game_stage);
    engine::evaluate::force_king_to_the_corner_bonus(position, score);
    engine::evaluate::passed_pawn_bonus(position, score);
    return score;
  }

  namespace evaluate {
    int piece_value(PieceType type) {
      switch (type) {
      case PieceType::PAWN: return 100;
      case PieceType::KNIGHT: return 320;
      case PieceType::BISHOP: return 330;
      case PieceType::ROOK: return 500;
      case PieceType::QUEEN: return 900;
      default: return 0;
      }
    }

    void material(Position& position, int& score) {
      for (int color = WHITE; color <= BLACK; color++) {
        for (int i = PAWN; i <= QUEEN; i++) {
          int perspective      = color == WHITE ? 1 : -1;
          PieceType piece_type = static_cast<PieceType>(i);
          score += engine::evaluate::piece_value(piece_type) *
                   bitboard::count_bits(position.piece_boards[i + 6 * color]) *
                   perspective;
        }
      }
    }

    void piece_placement(Position& position, int& score, int game_stage) {
      for (int color = WHITE; color <= BLACK; color++) {
        for (int piece = PAWN; piece <= KING; piece++) {
          int perspective      = color == WHITE ? 1 : -1;
          PieceType piece_type = static_cast<PieceType>(piece);
          U64 bitboard         = position.piece_boards[piece + 6 * color];
          while (bitboard) {
            int square = bitboard::pop_lsb(bitboard);
            if (color == BLACK) square ^= 56;
            score += engine::pst::array[piece_type + game_stage][square] * perspective;
          }
        }
      }
    }

    void force_king_to_the_corner_bonus(Position& position, int& score) {
      int game_stage = get_current_stage(position);
      if (game_stage == MID_STAGE) return;
      for (int color = WHITE; color <= BLACK; color++) {
        int evaluation    = 0;
        int perspective   = color == WHITE ? 1 : -1;
        U64 king          = position.piece_boards[color == WHITE ? KING : KING + 6];
        U64 opponent_king = position.piece_boards[color == WHITE ? KING + 6 : KING];

        int square          = bitboard::pop_lsb(king);
        int opponent_square = bitboard::pop_lsb(opponent_king);

        int opponent_king_rank = bitboard::get_rank(opponent_square);
        int opponent_king_file = bitboard::get_file(opponent_square);

        int opponent_king_dst_to_center_file =
          std::max(3 - opponent_king_file, opponent_king_file - 4);
        int opponent_king_dst_to_center_rank =
          std::max(3 - opponent_king_rank, opponent_king_rank - 4);
        int opponent_king_dst_from_centre =
          opponent_king_dst_to_center_file + opponent_king_dst_to_center_rank;
        evaluation += opponent_king_dst_from_centre;

        int friendly_king_rank = bitboard::get_rank(square);
        int friendly_king_file = bitboard::get_file(square);

        int dst_between_kings_file = std::abs(friendly_king_file - opponent_king_file);
        int dst_between_kings_rank = std::abs(friendly_king_rank - opponent_king_rank);
        int dst_between_kings      = dst_between_kings_file + dst_between_kings_rank;
        evaluation += 14 - dst_between_kings;

        score += evaluation * 10 * game_stage * perspective;
      }
    }

    void passed_pawn_bonus(Position& position, int& score) {
      for (int color = WHITE; color <= BLACK; color++) {
        int evaluation     = 0;
        int perspective    = color == WHITE ? 1 : -1;
        U64 pawns          = position.piece_boards[PAWN + color * 6];
        U64 opponent_pawns = position.piece_boards[color == WHITE ? PAWN + 6 : PAWN];
        while (pawns) {
          int square           = bitboard::pop_lsb(pawns);
          int rank             = bitboard::get_rank(square);
          int promotion_rank   = color == WHITE ? 7 : 0;
          int moves_to_promote = std::abs(promotion_rank - rank);
          int bonus_multiplier = 6 - moves_to_promote;
          U64 mask             = engine::passed_mask[color][square];
          evaluation += (mask & opponent_pawns) == 0 ? 5 * (bonus_multiplier + 1) : 0;
        }
        score += evaluation * perspective;
      }
    }
  } // namespace evaluate
} // namespace engine
