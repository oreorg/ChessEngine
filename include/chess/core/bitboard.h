#pragma once
#include <chess/core/types.h>
#include <cstdint>
#include <vector>

using U64 = std::uint64_t;

struct Move;

template <std::size_t TableSize> struct MagicTable {
  int shift[64];
  U64 number[64];
  U64 mask[64];
  U64 attacks[64][TableSize];
};

namespace bitboard {
  inline constexpr U64 BORDER_MASK = 0xFF818181818181FFULL;

  inline constexpr U64 FILE_A = 0x0101010101010101ULL;
  inline constexpr U64 FILE_B = 0x0202020202020202ULL;
  inline constexpr U64 FILE_G = 0x4040404040404040ULL;
  inline constexpr U64 FILE_H = 0x8080808080808080ULL;

  inline int get_rank(int square) {
    return square / 8;
  }
  
  inline int get_file(int square) {
    return square % 8;
  }
  
  inline int get_square(int col, int rank) {
    return rank * 8 + col;
  }
  
  inline void set_bit(U64& bb, int square) {
    bb |= 1ULL << square;
  }
  
  inline void pop_bit(U64& bb, int square) {
    bb &= ~(1ULL << square);
  }
  
  inline bool check_bit(U64 bb, int square) {
    return (bb & (1ULL << square)) != 0;
  }

  inline int count_bits(U64 bb) {
    int counter = 0;
    while (bb) {
      counter += 1;
      bb &= bb - 1;
    }
    return counter;
  }

  inline int pop_lsb(U64& bb) {
    int index = std::countr_zero(bb);
    bb &= bb - 1;
    return index;
  }
  inline uint64_t vertical_flip(U64 bb) {
    return ((bb >> 56) & 0x00000000000000FFULL) | ((bb >> 40) & 0x000000000000FF00ULL) |
           ((bb >> 24) & 0x0000000000FF0000ULL) | ((bb >> 8) & 0x00000000FF000000ULL) |
           ((bb << 8) & 0x000000FF00000000ULL) | ((bb << 24) & 0x0000FF0000000000ULL) |
           ((bb << 40) & 0x00FF000000000000ULL) | ((bb << 56) & 0xFF00000000000000ULL);
  }
  inline std::string index_to_notation(int square) {
    if (square < 0 || square > 63) return "";

    int rank      = (square / 8) + 1;
    int file      = (square % 8);
    char notation = static_cast<char>('a' + file);
    return notation + std::to_string(rank);
  }

  inline PieceType piece_type_by_char(char character) {
    switch (character) {
    case 'p': return PAWN;
    case 'n': return KNIGHT;
    case 'b': return BISHOP;
    case 'r': return ROOK;
    case 'q': return QUEEN;
    case 'k': return KING;
    default: return NO_PIECE_TYPE;
    }
  }

  U64 shift_bitboard(U64 bitboard, int direction);

  namespace attacks {
    extern U64 knight[64];
    extern U64 king[64];
    extern U64 pawn[2][64];

    U64 bishop(int square, U64 occupied);
    U64 rook(int square, U64 occupied);
    U64 queen(int square, U64 occupied);

    U64 relevant_sliding_mask(int square, PieceType type);

    void init();
    U64 slow(int square, U64 occupied, PieceType type);

    namespace initialize {
      void pawn();
      void knight();
      void bishop();
      void rook();
      void king();

    } // namespace initialize
  } // namespace attacks

  namespace magic {
    extern MagicTable<512> bishop;
    extern MagicTable<4096> rook;

    void blockers(U64 mask, std::vector<U64>& blockers);
    U64 generate();

    void init();

    namespace find {
      void bishop();
      void rook();
    } // namespace find
  } // namespace magic
} // namespace bitboard