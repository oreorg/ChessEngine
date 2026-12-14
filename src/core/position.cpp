#include "chess/core/position.h"
#include "chess/core/bitboard.h"
#include "chess/core/types.h"
#include "chess/core/zobrist_hash.h"
#include "chess/engine/evaluation.h"
#include "chess/engine/search.h"
#include <bit>
#include <unordered_map>

void Position::clear() {
  for (int i = SQ_A1; i <= SQ_H8; i++) {
    board[i] = NO_PIECE_TYPE;
    if (i < 12) {
      piece_boards[i] = 0ULL;
    }
    if (i < 3) {
      occupancies[i] = 0ULL;
    }
  }
}

void Position::place_piece(PieceType piece_type, PieceColor color, int square) {
  int index = piece_type + (color * 6);
  hash_key ^= ZOBRIST_KEYS.piece_keys[index][square];

  bitboard::set_bit(piece_boards[index], square);
  bitboard::set_bit(occupancies[color], square);
  bitboard::set_bit(occupancies[BOTH], square);
  board[square] = index;
}

void Position::remove_piece(int square) {
  int index = board[square];
  if (index == NO_PIECE_TYPE) return;
  PieceColor color = (index >= 6) ? BLACK : WHITE;
  hash_key ^= ZOBRIST_KEYS.piece_keys[index][square];

  bitboard::pop_bit(piece_boards[index], square);
  bitboard::pop_bit(occupancies[color], square);
  bitboard::pop_bit(occupancies[BOTH], square);
  board[square] = NO_PIECE_TYPE;
}

void Position::set_castling_right(uint8_t right) {
  hash_key ^= ZOBRIST_KEYS.castling_keys[castling_rights];

  if (WHITE_KING_SIDE & right) castling_rights |= WHITE_KING_SIDE;
  if (WHITE_QUEEN_SIDE & right) castling_rights |= WHITE_QUEEN_SIDE;
  if (BLACK_KING_SIDE & right) castling_rights |= BLACK_KING_SIDE;
  if (BLACK_QUEEN_SIDE & right) castling_rights |= BLACK_QUEEN_SIDE;

  hash_key ^= ZOBRIST_KEYS.castling_keys[castling_rights];
}

void Position::set_side_to_play(PieceColor color) {
  if (color == BLACK) {
    hash_key ^= ZOBRIST_KEYS.side_key;
    side_to_move = BLACK;
  } else {
    side_to_move = WHITE;
  }
}

bool Position::is_square_attacked(int square, PieceColor opponent) {
  if (bitboard::attacks::bishop(square, occupancies[BOTH]) &
      (piece_boards[BISHOP + opponent * 6] | piece_boards[QUEEN + opponent * 6]))
    return true;
  if (bitboard::attacks::rook(square, occupancies[BOTH]) &
      (piece_boards[ROOK + opponent * 6] | piece_boards[QUEEN + opponent * 6]))
    return true;
  if (bitboard::attacks::knight[square] & piece_boards[KNIGHT + opponent * 6])
    return true;
  if (bitboard::attacks::pawn[opponent == WHITE ? BLACK : WHITE][square] &
      piece_boards[PAWN + opponent * 6])
    return true;
  if (bitboard::attacks::king[square] & piece_boards[KING + opponent * 6]) return true;

  return false;
}

void Position::reset_history() {
  half_moves = 0;
  hash_history.clear();
}

bool Position::is_draw() {
  std::unordered_map<U64, int> repetition;
  repetition.reserve(hash_history.size());
  if (!hash_history.empty()) {
    for (size_t i = 0; i < hash_history.size(); i++) {
      size_t index = hash_history.size() - i - 1;
      if (++repetition[hash_history[index]] == 3) return true;
    }
  }

  const U64 pawns  = piece_boards[PAWN] | piece_boards[PAWN + 6];
  const U64 rooks  = piece_boards[ROOK] | piece_boards[ROOK + 6];
  const U64 queens = piece_boards[QUEEN] | piece_boards[QUEEN + 6];

  if ((pawns | rooks | queens) != 0ULL) return false;

  const int w_knights = std::popcount(piece_boards[KNIGHT]);
  const int w_bishops = std::popcount(piece_boards[BISHOP]);

  const int b_knights = std::popcount(piece_boards[KNIGHT + 6]);
  const int b_bishops = std::popcount(piece_boards[BISHOP + 6]);

  const int b_minor = b_bishops + b_knights;
  const int w_minor = w_bishops + w_knights;
  if (w_minor <= 1 && b_minor <= 1) return true;
  return false;
}

bool Position::make_move(Move move) {
  const int start_square       = move.square();
  const int target_square      = move.target_square();
  const int index              = board[start_square];
  const MoveFlag move_flag     = move.flag();
  const PieceColor piece_color = static_cast<PieceColor>(index >= 6 ? BLACK : WHITE);
  const bool is_white          = side_to_move == WHITE;

  half_moves += 1;
  if (board[target_square] != NO_PIECE_TYPE) reset_history();
  PieceType piece_type = static_cast<PieceType>(index % 6);
  UndoInfo info{move, castling_rights, en_passant_square, hash_key};
  info.captured_piece = static_cast<PieceType>(board[target_square]);

  if (move.is_promotion()) piece_type = move.promotion_piece();

  hash_key ^= ZOBRIST_KEYS.side_key;
  // removes the old enpassant_square
  if (en_passant_square != -1) {
    hash_key ^= ZOBRIST_KEYS.ep_keys[en_passant_square % 8];
  }
  en_passant_square = -1;
  if (piece_type == PAWN) {
    reset_history();

    int direction = is_white ? 8 : -8;
    if (move_flag == MoveFlag::DOUBLE_PAWN) {
      en_passant_square = target_square - direction;
    }
    if (move_flag == MoveFlag::ENPASSANT) {
      info.captured_piece = static_cast<PieceType>(board[target_square - direction]);
      remove_piece(target_square - direction);
    }
  }

  hash_key ^= ZOBRIST_KEYS.castling_keys[castling_rights];

  // Checking for King Special Moves
  if (piece_type == KING) {
    if (is_white) {
      castling_rights &= ~WHITE_KING_SIDE;
      castling_rights &= ~WHITE_QUEEN_SIDE;
    } else {
      castling_rights &= ~BLACK_KING_SIDE;
      castling_rights &= ~BLACK_QUEEN_SIDE;
    }

    if (move.is_castle()) {
      const int rook_king_side  = is_white ? SQ_H1 : SQ_H8;
      const int rook_queen_side = is_white ? SQ_A1 : SQ_A8;

      if (move.is_king_castle()) {
        place_piece(ROOK, piece_color, target_square - 1);
        remove_piece(rook_king_side);
      } else {
        place_piece(ROOK, piece_color, target_square + 1);
        remove_piece(rook_queen_side);
      }
    }
  }

  if (piece_type == ROOK) {
    if (start_square == SQ_H1) castling_rights &= ~WHITE_KING_SIDE;
    if (start_square == SQ_A1) castling_rights &= ~WHITE_QUEEN_SIDE;
    if (start_square == SQ_H8) castling_rights &= ~BLACK_KING_SIDE;
    if (start_square == SQ_A8) castling_rights &= ~BLACK_QUEEN_SIDE;
  }
  if (board[target_square] % 6 == ROOK) {
    if (target_square == SQ_H1) castling_rights &= ~WHITE_KING_SIDE;
    if (target_square == SQ_A1) castling_rights &= ~WHITE_QUEEN_SIDE;
    if (target_square == SQ_H8) castling_rights &= ~BLACK_KING_SIDE;
    if (target_square == SQ_A8) castling_rights &= ~BLACK_QUEEN_SIDE;
  }

  hash_key ^= ZOBRIST_KEYS.castling_keys[castling_rights];

  // assign the new one;
  if (en_passant_square != -1) {
    hash_key ^= ZOBRIST_KEYS.ep_keys[en_passant_square % 8];
  }

  remove_piece(target_square);
  remove_piece(start_square);
  place_piece(piece_type, piece_color, target_square);

  side_to_move      = side_to_move == WHITE ? BLACK : WHITE;
  info.half_moves   = half_moves;
  info.hash_history = hash_history;

  hash_history.push_back(hash_key);
  history.push_back(info);

  U64 king_bitboard = piece_boards[KING + piece_color * 6];
  if (is_square_attacked(bitboard::pop_lsb(king_bitboard), side_to_move)) {
    undo_move();
    return false;
  };
  return true;
}

bool Position::undo_move() {
  if (history.empty()) return false;
  UndoInfo info = history.back();
  history.pop_back();
  Move move          = info.move;
  int start_square   = move.square();
  int target_square  = move.target_square();
  MoveFlag move_flag = move.flag();

  PieceColor piece_color = board[target_square] >= 6 ? BLACK : WHITE;
  PieceType piece_type   = static_cast<PieceType>(board[target_square] % 6);

  if (move.is_promotion()) piece_type = PAWN;

  if (move.is_castle()) {
    if (move.is_king_castle()) {
      remove_piece(start_square + 1);
      place_piece(ROOK, piece_color, start_square + 3);
    } else {
      remove_piece(start_square - 1);
      place_piece(ROOK, piece_color, start_square - 4);
    }
  }
  if (move_flag == MoveFlag::ENPASSANT) {
    PieceColor captured_color = info.captured_piece >= 6 ? BLACK : WHITE;
    int direction             = captured_color ? -8 : 8;
    place_piece(PAWN, captured_color, target_square + direction);
  }
  remove_piece(target_square);
  place_piece(piece_type, piece_color, start_square);
  if (info.captured_piece != NO_PIECE_TYPE && move_flag != MoveFlag::ENPASSANT) {
    PieceColor captured_color = info.captured_piece >= 6 ? BLACK : WHITE;
    PieceType captured_type   = static_cast<PieceType>(info.captured_piece % 6);
    place_piece(captured_type, captured_color, target_square);
  }

  castling_rights   = info.castling_rights;
  en_passant_square = info.en_passant_square;
  half_moves        = info.half_moves;

  hash_key     = info.hash_key;
  hash_history = info.hash_history;
  side_to_move = side_to_move == WHITE ? BLACK : WHITE;

  return true;
}
