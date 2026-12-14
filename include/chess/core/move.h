#pragma once
#include <chess/core/bitboard.h>
#include <cstdint>
#include <string>
#include <vector>

enum class MoveFlag : uint8_t {
  QUIET                = 0x0,
  DOUBLE_PAWN          = 0x1,
  KING_CASTLE          = 0x2,
  QUEEN_CASTLE         = 0x3,
  CAPTURE              = 0x4,
  ENPASSANT            = 0x5,
  PROMO_KNIGHT         = 0x8,
  PROMO_BISHOP         = 0x9,
  PROMO_ROOK           = 0xA,
  PROMO_QUEEN          = 0xB,
  PROMO_KNIGHT_CAPTURE = 0xC,
  PROMO_BISHOP_CAPTURE = 0xD,
  PROMO_ROOK_CAPTURE   = 0xE,
  PROMO_QUEEN_CAPTURE  = 0xF,
};

enum CastleSide { KING_SIDE, QUEEN_SIDE };

struct Move {
private:
  uint16_t data = 0;

public:
  constexpr Move() = default;

  constexpr void set_data(uint16_t data_to_set) { data = data_to_set; }

  constexpr Move(int square, int target, MoveFlag move_flag = MoveFlag::QUIET) {
    data = (square & 0x3F) | (target & 0x3F) << 6 |
           (static_cast<uint8_t>(move_flag) & 0xf) << 12;
  }
  constexpr int square() const { return data & 0x3f; }

  constexpr int target_square() const { return (data >> 6) & 0x3f; }

  constexpr MoveFlag flag() const { return static_cast<MoveFlag>((data >> 12) & 0xf); }

  constexpr bool is_capture() const {
    if (static_cast<uint8_t>(flag()) & 0x4) return true;
    return false;
  }

  constexpr bool is_promotion() const {
    if (static_cast<uint8_t>(flag()) & 0x8) return true;
    return false;
  }

  constexpr bool is_castle() const {
    if (is_promotion()) return false;
    if (static_cast<uint8_t>(flag()) & 0x2) return true;
    return false;
  }

  constexpr bool is_king_castle() const {
    if (static_cast<uint8_t>(flag()) & 0x1) return false;
    return true;
  }

  constexpr PieceType promotion_piece() const {
    return static_cast<PieceType>((static_cast<uint8_t>(flag()) & 0x3) + 1);
  }

  std::string to_string() const {
    std::string move_string = bitboard::index_to_notation(square()) +
                              bitboard::index_to_notation(target_square());
    if (is_promotion()) {
      PieceType type = promotion_piece();
      move_string += std::tolower(get_piece_name_by_index(type));
    }
    return move_string;
  }
  constexpr uint16_t get_data() const { return data; }

  bool operator==(Move other) const { return data == other.data; }
};

struct MoveList {
  Move move_list[256];
  int count = 0;
  
  const Move* begin() const { return move_list; }
  Move* begin() { return move_list; }

  Move* end() { return move_list + count; }
  const Move* end() const { return move_list + count; }

  Move& operator[](size_t index) { return move_list[index]; }
  const Move& operator[](size_t index) const { return move_list[index]; };

  bool operator==(const MoveList& other) const {
    if (count != other.count) return false;
    for (int i = 0; i < count; i++) {
      if (!(move_list[i] == other.move_list[i])) return false;
    }
    return true;
  }

  void push_back(Move move) { move_list[count++] = move; }
  void remove(Move remove_move) {
    for (int i = 0; i < count; i++) {
      if (move_list[i] == remove_move) {
        count--;
        move_list[i] = move_list[count];
        return;
      }
    }
  }
  bool empty() const { return count == 0; }

  size_t size() const { return count; }
};

struct UndoInfo {
  Move move;
  uint8_t castling_rights = 0;
  int en_passant_square   = -1;
  U64 hash_key;
  std::vector<U64> hash_history{};
  int half_moves     = -1;
  int captured_piece = NO_PIECE_TYPE;
};