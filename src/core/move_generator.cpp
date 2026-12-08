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
  MoveList pseudo(Position &position) {
    MoveList move_list{};
    moves::pawn(position, move_list);
    moves::knight(position, move_list);
    moves::king(position, move_list);
    moves::bishop(position, move_list);
    moves::rook(position, move_list);
    return move_list;
  }

  MoveList tactical(Position &position) {
    MoveList tactical_list{};
    MoveList moves = moves::pseudo(position);
    for (Move move : moves) {
      if (move.is_capture() || move.is_promotion()) tactical_list.push_back(move);
    }
    return tactical_list;
  }

  MoveList legal(Position &position) {
    MoveList legal_moves;
    MoveList psuedo_moves = moves::pseudo(position);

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

    const PieceColor opponent = is_white ? BLACK : WHITE;
    const U64 promotion_rank = position.side_to_move == WHITE ? 0xFFULL << 56 : 0xFFULL;
    const U64 start_rank = position.side_to_move == WHITE ? WHITE_START_RANK : BLACK_START_RANK;
    const U64 occupied = position.occupancies[BOTH];

    auto shift_forward = [&](U64 pawns) { return position.side_to_move == WHITE ? pawns << 8 : pawns >> 8; };

    U64 pawns = position.piece_boards[PAWN + index];

    U64 first_push = shift_forward(pawns) & ~occupied; // filtering first push if there a piece on that square
    U64 starting_pawns = pawns & start_rank;           // generate double pawn push when its on starting rank
    U64 second_push = shift_forward(shift_forward(starting_pawns) & ~occupied) & ~occupied;

    // generating pawn first push
    while (first_push) {
      int target = bitboard::pop_lsb(first_push);
      int square = position.side_to_move == WHITE ? target - 8 : target + 8;
      if (1ULL << target & promotion_rank) {
        move_list.push_back({square, target, MoveFlag::PROMO_KNIGHT});
        move_list.push_back({square, target, MoveFlag::PROMO_BISHOP});
        move_list.push_back({square, target, MoveFlag::PROMO_ROOK});
        move_list.push_back({square, target, MoveFlag::PROMO_QUEEN});
      } else
        move_list.push_back({square, target, MoveFlag::QUIET});
    }
    // generating pawn second push
    while (second_push) {
      int target = bitboard::pop_lsb(second_push);
      int square = position.side_to_move == WHITE ? target - 16 : target + 16;
      move_list.push_back({square, target, MoveFlag::DOUBLE_PAWN});
    }

    while (pawns) {
      int square = bitboard::pop_lsb(pawns);
      int target;
      U64 captures = bitboard::attacks::pawn[position.side_to_move][square];
      // generating enpassant capture
      U64 enpassant = position.en_passant_square != -1 ? 1ULL << position.en_passant_square & captures : 0ULL;
      if (enpassant) {
        target = bitboard::pop_lsb(enpassant);
        move_list.push_back({square, target, MoveFlag::ENPASSANT});
      }

      captures &= position.occupancies[opponent]; // filter captures

      while (captures) {
        target = bitboard::pop_lsb(captures);
        if (1ULL << target & promotion_rank) {
          move_list.push_back({square, target, MoveFlag::PROMO_KNIGHT_CAPTURE});
          move_list.push_back({square, target, MoveFlag::PROMO_BISHOP_CAPTURE});
          move_list.push_back({square, target, MoveFlag::PROMO_ROOK_CAPTURE});
          move_list.push_back({square, target, MoveFlag::PROMO_QUEEN_CAPTURE});
        } else {
          move_list.push_back({square, target, MoveFlag::CAPTURE});
        }
      }
    }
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
        const int target_mask = 1ULL << target;
        const MoveFlag move_flag = position.occupancies[opponent] & target_mask ? MoveFlag::CAPTURE : MoveFlag::QUIET;
        move_list.push_back({square, target, move_flag});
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
      const int target_mask = 1ULL << target;
      const MoveFlag move_flag = position.occupancies[opponent] & target_mask ? MoveFlag::CAPTURE : MoveFlag::QUIET;
      move_list.push_back({square, target, move_flag});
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
      if (!(position.occupancies[BOTH] & king_side_path)) move_list.push_back({square, king_side_square, MoveFlag::KING_CASTLE});
    }

    if ((position.castling_rights & queen_side) && queen_side_clear) {
      if (!(position.occupancies[BOTH] & queen_side_path)) move_list.push_back({square, queen_side_square, MoveFlag::QUEEN_CASTLE});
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
        const U64 target_mask = 1ULL << target;
        const MoveFlag move_flag = position.occupancies[opponent] & target_mask ? MoveFlag::CAPTURE : MoveFlag::QUIET;
        move_list.push_back({square, target, move_flag});
      }
    }
  }
} // namespace moves