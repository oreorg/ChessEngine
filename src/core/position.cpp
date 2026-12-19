#include "chess/core/position.h"
#include "chess/core/bitboard.h"
#include "chess/core/move.h"
#include "chess/core/types.h"
#include "chess/core/zobrist_hash.h"
#include <bit>
#include <cassert>
#include <cstdlib>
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
  accumulator.reset();
}

void Position::place_piece(PieceType piece_type, PieceColor color, int square) {
  int index = piece_type + (color * 6);
  hash_key ^= ZOBRIST_KEYS.piece_keys[index][square];

  bitboard::set_bit(piece_boards[index], square);
  bitboard::set_bit(occupancies[color], square);
  bitboard::set_bit(occupancies[BOTH], square);
  board[square] = index;

  size_t feature = index * 64 + square;
  accumulator.add_feature(feature);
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

  size_t feature = index * 64 + square;
  accumulator.sub_feature(feature);
}

void Position::update_castling_hash(int cr, int old_cr) {
  hash_key ^= ZOBRIST_KEYS.castling_keys[old_cr];
  hash_key ^= ZOBRIST_KEYS.castling_keys[cr];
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

bool Position::is_draw() {
  std::unordered_map<U64, int> repetition;
  repetition.reserve(hash_history.size());
  if (!hash_history.empty()) {
    size_t window =
      std::min<size_t>(static_cast<size_t>(half_moves) + 1, hash_history.size());
    size_t begin = hash_history.size() - window;
    for (size_t i = begin; i < hash_history.size(); ++i) {
      if (++repetition[hash_history[i]] == 3) return true;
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
void Position::dump_debug_state() {
  U64 expected_hash = ZOBRIST_KEYS.generate_from_scratch(*this);
  if (hash_key != expected_hash) {
    std::cout << "[DEBUG] hash unmatched current hash: " << hash_key
              << " expected: " << expected_hash << std::endl;
    U64 diff = expected_hash ^ hash_key;
    std::cout << "[DEBUG] xor: " << diff << std::endl;

    ZOBRIST_KEYS.get_hash_error(diff);

    // Print board
    std::cout << "[DEBUG] Board: " << std::endl;
    const char* piece_repr[12] = {
      "P", "N", "B", "R", "Q", "K", "p", "n", "b", "r", "q", "k"};
    for (int rank = 7; rank >= 0; --rank) {
      for (int file = 0; file < 8; ++file) {
        int idx   = rank * 8 + file;
        int piece = board[idx];
        if (piece == NO_PIECE_TYPE)
          std::cout << ".";
        else
          std::cout << piece_repr[piece];
        std::cout << " ";
      }
      std::cout << std::endl;
    }
    // Print castling rights, en passant, side to move
    std::cout << "[DEBUG] Castling rights: " << (int)castling_rights << std::endl;
    std::cout << "[DEBUG] En passant square: " << en_passant_square << std::endl;
    std::cout << "[DEBUG] Side to move: " << (side_to_move == WHITE ? "WHITE" : "BLACK")
              << std::endl;
    Move move = history.back().move;

    std::cout << "square: " << move.square() << "target: " << move.target_square()
              << std::endl;

    std::abort();
  }
}

bool Position::make_move(Move move) {
  const int start_square       = move.square();
  const int target_square      = move.target_square();
  const int index              = board[start_square];
  const MoveFlag move_flag     = move.flag();
  const PieceColor piece_color = static_cast<PieceColor>(index >= 6 ? BLACK : WHITE);
  const bool is_white          = side_to_move == WHITE;

  const int old_cr = castling_rights;

  half_moves += 1;

  PieceType piece_type = static_cast<PieceType>(index % 6);
  UndoInfo info{move, castling_rights, en_passant_square, hash_key};

  if (static_cast<PieceType>(board[target_square] != NO_PIECE_TYPE)) {
    half_moves          = 0;
    info.captured_piece = board[target_square];
  }

  if (en_passant_square != -1) hash_key ^= ZOBRIST_KEYS.ep_keys[en_passant_square % 8];

  en_passant_square = -1;
  if (piece_type == PAWN) {
    half_moves    = 0;
    int direction = is_white ? 8 : -8;
    if (move_flag == MoveFlag::DOUBLE_PAWN) {
      en_passant_square = target_square - direction;
    }
    if (move_flag == MoveFlag::ENPASSANT) {
      info.captured_piece = board[target_square - direction];
      remove_piece(target_square - direction);
    }
  }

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

  if (board[target_square] != NO_PIECE_TYPE) {
    if (board[target_square] % 6 == ROOK) {
      if (target_square == SQ_H1) castling_rights &= ~WHITE_KING_SIDE;
      if (target_square == SQ_A1) castling_rights &= ~WHITE_QUEEN_SIDE;
      if (target_square == SQ_H8) castling_rights &= ~BLACK_KING_SIDE;
      if (target_square == SQ_A8) castling_rights &= ~BLACK_QUEEN_SIDE;
    }
  }

  if (move.is_promotion()) piece_type = move.promotion_piece();

  remove_piece(target_square);
  remove_piece(start_square);
  place_piece(piece_type, piece_color, target_square);

  if (en_passant_square != -1) hash_key ^= ZOBRIST_KEYS.ep_keys[en_passant_square % 8];

  side_to_move = side_to_move == WHITE ? BLACK : WHITE;

  info.half_moves = half_moves;

  hash_key ^= ZOBRIST_KEYS.side_key;
  update_castling_hash(castling_rights, old_cr);
  hash_history.push_back(hash_key);
  history.push_back(info);

  U64 king_bitboard = piece_boards[KING + piece_color * 6];
  if (is_square_attacked(bitboard::pop_lsb(king_bitboard), side_to_move) ||
      move == Move(0, 0)) {
    undo_move();
    return false;
  };

  dump_debug_state();
  return true;
}

bool Position::undo_move() {
  if (history.empty()) return false;
  UndoInfo info = history.back();
  history.pop_back();
  hash_history.pop_back();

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
  hash_key          = info.hash_key;
  side_to_move      = side_to_move == WHITE ? BLACK : WHITE;

  return true;
}
