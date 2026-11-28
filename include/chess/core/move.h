#pragma once
#include <chess/core/bitboard.h>
#include <cstdint>
#include <string>
#include <vector>

enum MoveType { NORMAL, PROMOTION, CASTLE, EN_PASSANT };

enum CastleSide { KING_SIDE, QUEEN_SIDE };

struct Move {
private:
  uint16_t data;

public:
  constexpr Move() = default;

  constexpr void set_data(uint16_t data_to_set) { data = data_to_set; }

  constexpr Move(int square, int target, MoveType type = NORMAL, int extra = -1) {
    data = (square & 0x3F) | (target & 0x3F) << 6 | (static_cast<int>(type) & 0x3) << 12 | (extra & 0x3) << 14;
  }
  constexpr int square() const { return data & 0x3f; }

  constexpr int target_square() const { return (data >> 6) & 0x3f; }

  constexpr MoveType type() const { return static_cast<MoveType>((data >> 12) & 0x3); }

  constexpr int extra() const { return (data >> 14) & 0x3; }

  std::string to_string() const {
    std::string move_string = bitboard::index_to_notation(square()) + bitboard::index_to_notation(target_square());
    if (type() == PROMOTION) {
      PieceType type = static_cast<PieceType>(extra());
      move_string + static_cast<std::string>(get_piece_name_by_index(type));
    }
    return move_string;
  }
  constexpr uint16_t get_data() const { return data; }

  bool operator==(Move other) const { return data == other.data; }
};

struct MoveList {
  Move move_list[256];
  int count = 0;
  const Move *begin() const { return move_list; }
  Move *begin() { return move_list; }

  Move *end() { return move_list + count; }
  const Move *end() const { return move_list + count; }

  Move &operator[](size_t index) { return move_list[index]; }
  const Move &operator[](size_t index) const { return move_list[index]; };

  bool operator==(const MoveList &other) const {
    if (count != other.count) return false;
    for (int i = 0; i < count; i++) {
      if (!(move_list[i] == other.move_list[i])) return false;
    }
    return true;
  }

  void push_back(Move move) { move_list[count++] = move; }
  bool empty() const { return count == 0; }

  size_t size() const { return count; }
};

struct UndoInfo {
  int start_square;
  int target_square;
  PieceType captured_piece = NO_PIECE_TYPE;
  uint8_t castling_rights = 0;
  int en_passant_square = -1;
  MoveType move_type = NORMAL;
  int extra = -1;
  std::vector<U64> hash_history{};

  int half_moves = -1;
};