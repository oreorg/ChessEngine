#pragma once
#include <chess/core/bitboard.h>
#include <chess/core/fen.h>
#include <chess/core/move.h>
#include <chess/core/types.h>
#include <chess/engine/nnue.h>
#include <cstdint>
#include <vector>


inline constexpr uint8_t WHITE_KING_SIDE  = 1ULL << 0;
inline constexpr uint8_t WHITE_QUEEN_SIDE = 1ULL << 1;
inline constexpr uint8_t BLACK_KING_SIDE  = 1ULL << 2;
inline constexpr uint8_t BLACK_QUEEN_SIDE = 1ULL << 3;

inline constexpr int DISTANCE_TO_KING_ROOK  = 3;
inline constexpr int DISTANCE_TO_QUEEN_ROOK = 4;

class Position {
public:
  uint8_t castling_rights =
    WHITE_KING_SIDE | WHITE_QUEEN_SIDE | BLACK_KING_SIDE | BLACK_QUEEN_SIDE;
  int half_moves          = 0;
  int en_passant_square   = -1;
  PieceColor side_to_move = WHITE;

  int board[64]        = {NO_PIECE_TYPE};
  U64 piece_boards[12] = {0};
  U64 occupancies[3]   = {0};
  U64 hash_key         = 0;
  std::vector<U64> hash_history;
  std::vector<UndoInfo> history;
  nnue::Accumulator accumulator{};

  bool is_square_attacked(int square, PieceColor opponent);
  bool make_move(Move move);
  bool undo_move();
  bool is_draw();
  void set_castling_right(uint8_t);
  void update_castling_hash(int cr, int old_cr);
  void set_side_to_play(PieceColor color);
  // DEBUG
  void dump_debug_state();

private:
  friend MoveList generate_legal_moves(Position& position);
  friend Position fen::parse(std::string_view fen);

  void clear();
  void place_piece(PieceType piece_type, PieceColor color, int square);
  void remove_piece(int square);
  void update_hash(bool is_white);
  bool validate_move(Move& move, PieceColor piece_color, int index);
  void make_special_move(Move& move, int index, UndoInfo& info);
};
