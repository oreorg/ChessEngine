#include <bit>
#include <chess/core/bitboard.h>
#include <chess/core/move_generator.h>
#include <iterator>
#include <vector>

using namespace std;

constexpr U64 FILE_A = 0x0101010101010101ULL;
constexpr U64 FILE_B = 0x0202020202020202ULL;
constexpr U64 FILE_G = 0x4040404040404040ULL;
constexpr U64 FILE_H = 0x8080808080808080ULL;

constexpr U64 NOT_A = ~FILE_A;
constexpr U64 NOT_AB = ~(FILE_A | FILE_B);
constexpr U64 NOT_H = ~FILE_H;
constexpr U64 NOT_GH = ~(FILE_G | FILE_H);

constexpr U64 WHITE_START_RANK = 0x000000000000FF00ULL;
constexpr U64 BLACK_START_RANK = 0x00FF000000000000ULL;
namespace moves {
  MoveList legal(Position &position) {
    MoveList legal_moves;
    MoveList psuedo_moves;
    moves::pseudo(position, psuedo_moves);

    for (const Move move : psuedo_moves) {
      if (!position.make_move(move)) continue;

      legal_moves.push_back(move);

      position.undo_move();
    }
    return legal_moves;
  }

  void pawn(Position &position, MoveList &move_list) {
    const bool is_white = position.side_to_move == WHITE;
    const int index = position.side_to_move * 6;
    const int direction = !index ? 8 : -8;
    const U64 pawns = position.piece_boards[PAWN + index];
    const PieceColor opponent_color = is_white ? BLACK : WHITE;
    const U64 opponent = position.occupancies[opponent_color] & ~position.piece_boards[KING + opponent_color * 6];
    const U64 occupied = position.occupancies[BOTH];

    auto add_moves = [&move_list, direction](U64 targets, int offset, MoveType type = NORMAL) {
      while (targets != 0) {
        int promotion_rank = direction == 8 ? 7 : 0;
        const int target = bitboard::pop_lsb(targets);
        if (target / 8 == promotion_rank) {
          move_list.push_back({target - offset, target, PROMOTION, KNIGHT - 1});
          move_list.push_back({target - offset, target, PROMOTION, BISHOP - 1});
          move_list.push_back({target - offset, target, PROMOTION, ROOK - 1});
          move_list.push_back({target - offset, target, PROMOTION, QUEEN - 1});
        } else {
          move_list.push_back({target - offset, target, type});
        }
      }
    };

    auto shift_forward = [is_white](U64 board) { return is_white ? board << 8 : board >> 8; };

    add_moves(shift_forward(pawns) & ~occupied, direction);

    const U64 starting_pawns = pawns & (is_white ? WHITE_START_RANK : BLACK_START_RANK);
    const U64 clear_first_step = shift_forward(starting_pawns) & ~occupied;

    add_moves(shift_forward(clear_first_step) & ~occupied, 2 * direction);

    const U64 en_passant_square =
        position.en_passant_square >= SQ_A1 && position.en_passant_square <= SQ_H8 ? 1ULL << position.en_passant_square : 0ULL;

    U64 capture_one = is_white ? ((pawns & ~FILE_A) << 7) : ((pawns & ~FILE_H) >> 7);
    U64 capture_two = is_white ? ((pawns & ~FILE_H) << 9) : ((pawns & ~FILE_A) >> 9);

    // generating enpassant moves
    if (capture_one & en_passant_square) {
      add_moves(capture_one & en_passant_square, is_white ? 7 : -7, EN_PASSANT);
    }

    if (capture_two & en_passant_square) {
      add_moves(capture_two & en_passant_square, is_white ? 9 : -9, EN_PASSANT);
    }
    // filter captures after generating enpassant move
    capture_one &= opponent;
    capture_two &= opponent;
    add_moves(capture_one, is_white ? 7 : -7, NORMAL);
    add_moves(capture_two, is_white ? 9 : -9, NORMAL);
  }
  void knight(Position &position, MoveList &move_list) {
    const int index = position.side_to_move * 6;
    const U64 player_pieces = position.occupancies[position.side_to_move];
    const PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;
    const U64 opponent_king = position.piece_boards[KING + opponent * 6];

    U64 knights = position.piece_boards[KNIGHT + index];
    U64 attacks;

    while (knights) {
      const int square = bitboard::pop_lsb(knights);
      attacks = bitboard::attacks::knight[square];
      attacks &= ~player_pieces & ~opponent_king;
      while (attacks) {
        const int target = bitboard::pop_lsb(attacks);
        move_list.push_back({square, target});
      }
    }
  }
  void king(Position &position, MoveList &move_list) {
    const int index = position.side_to_move * 6;
    const U64 player_pieces = position.occupancies[position.side_to_move];
    const PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;
    const U64 opponent_king = position.piece_boards[KING + opponent * 6];

    U64 king = position.piece_boards[KING + index];
    int square = bitboard::pop_lsb(king);

    U64 attacks = bitboard::attacks::king[square];
    attacks &= ~player_pieces & ~opponent_king;
    while (attacks) {
      const int target = bitboard::pop_lsb(attacks);
      move_list.push_back({square, target});
    }
    bool is_white = position.side_to_move == WHITE;
    const uint8_t king_side = is_white ? WHITE_KING_SIDE : BLACK_KING_SIDE;
    const uint8_t queen_side = is_white ? WHITE_QUEEN_SIDE : BLACK_QUEEN_SIDE;
    const int rank_offset = is_white ? 0 : 56;
    const int king_side_square = SQ_G1 + rank_offset;
    const int queen_side_square = SQ_C1 + rank_offset;
    const U64 king_side_path = 0x60ULL << rank_offset;
    const U64 queen_side_path = 0x0EULL << rank_offset;

    const bool king_side_clear = !position.is_square_attacked(SQ_F1 + rank_offset, opponent) &&
                                 !position.is_square_attacked(SQ_G1 + rank_offset, opponent) &&
                                 !position.is_square_attacked(SQ_E1 + rank_offset, opponent);

    const bool queen_side_clear = !position.is_square_attacked(SQ_D1 + rank_offset, opponent) &&
                                  !position.is_square_attacked(SQ_C1 + rank_offset, opponent) &&
                                  !position.is_square_attacked(SQ_E1 + rank_offset, opponent);

    if ((position.castling_rights & king_side) && king_side_clear) {
      if (!(position.occupancies[BOTH] & king_side_path)) move_list.push_back({square, king_side_square, CASTLE, KING_SIDE});
    }

    if ((position.castling_rights & queen_side) && queen_side_clear) {
      if (!(position.occupancies[BOTH] & queen_side_path)) move_list.push_back({square, queen_side_square, CASTLE, QUEEN_SIDE});
    }
  }
  void rook(Position &position, MoveList &move_list) { moves::sliding(position, move_list, ROOK); }
  void bishop(Position &position, MoveList &move_list) { moves::sliding(position, move_list, BISHOP); }

  void sliding(Position &position, MoveList &move_list, PieceType type) {
    const U64 player_pieces = position.occupancies[position.side_to_move];
    const PieceColor opponent = position.side_to_move == WHITE ? BLACK : WHITE;
    const U64 opponent_king = position.piece_boards[KING + opponent * 6];

    U64 pieces = position.piece_boards[type + position.side_to_move * 6] | position.piece_boards[QUEEN + position.side_to_move * 6];
    U64 attacks;
    while (pieces) {
      const int square = bitboard::pop_lsb(pieces);

      if (type == ROOK) {
        attacks = bitboard::attacks::rook(square, position.occupancies[BOTH]);
      } else if (type == BISHOP) {
        attacks = bitboard::attacks::bishop(square, position.occupancies[BOTH]);
      }

      attacks &= ~player_pieces & ~opponent_king;
      while (attacks) {
        const int target = bitboard::pop_lsb(attacks);
        move_list.push_back({square, target});
      }
    }
  }

  void pseudo(Position &position, MoveList &move_list) {
    moves::pawn(position, move_list);
    moves::knight(position, move_list);
    moves::king(position, move_list);
    moves::bishop(position, move_list);
    moves::rook(position, move_list);
  }
} // namespace moves