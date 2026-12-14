#include <bit>
#include <chess/core/bitboard.h>
#include <chess/core/move.h>
#include <iterator>
#include <random>

std::mt19937_64 rng{666}; // Fixed seed makes magic search reproducible.

namespace bitboard {
  U64 shift_bitboard(U64 bitboard, int direction) {
    switch (direction) {
    case 1: return (bitboard & ~bitboard::FILE_H) << 1;
    case -1: return (bitboard & ~bitboard::FILE_A) >> 1;
    case 8: return bitboard << 8;
    case -8: return bitboard >> 8;
    case 9: return (bitboard & ~bitboard::FILE_H) << 9;
    case 7: return (bitboard & ~bitboard::FILE_A) << 7;
    case -7: return (bitboard & ~bitboard::FILE_H) >> 7;
    case -9: return (bitboard & ~bitboard::FILE_A) >> 9;
    default: return 0;
    }
  }

  namespace attacks {
    U64 knight[64]{};
    U64 king[64]{};
    U64 pawn[2][64]{};
    U64 passed_pawn_mask[2][64];

    namespace initialize {
      void knight() {
        for (int square = SQ_A1; square <= SQ_H8; square++) {
          U64 bitboard = 1ULL << square;
          U64 attacks  = 0ULL;

          // KNIGHT WHEN ON LEFT SIDE
          if ((bitboard << 17) & ~FILE_A) attacks |= bitboard << 17;
          if ((bitboard << 10) & ~(FILE_A | FILE_B)) attacks |= bitboard << 10;
          if ((bitboard >> 15) & ~(FILE_A)) attacks |= bitboard >> 15;
          if ((bitboard >> 6) & ~(FILE_A | FILE_B)) attacks |= bitboard >> 6;

          // KNIGHT WHEN ON RIGHT SIDE
          if ((bitboard << 15) & ~FILE_H) attacks |= bitboard << 15;
          if ((bitboard << 6) & ~(FILE_G | FILE_H)) attacks |= bitboard << 6;
          if ((bitboard >> 17) & ~FILE_H) attacks |= bitboard >> 17;
          if ((bitboard >> 10) & ~(FILE_G | FILE_H)) attacks |= bitboard >> 10;

          bitboard::attacks::knight[square] = attacks;
        }
      }
      void pawn() {
        for (int square = SQ_A1; square <= SQ_H8; square++) {
          U64 bitboard      = 1ULL << square;
          U64 white_attacks = 0ULL;
          U64 black_attacks = 0ULL;
          if (bitboard << 7 & ~FILE_H) white_attacks |= bitboard << 7;
          if (bitboard << 9 & ~FILE_A) white_attacks |= bitboard << 9;

          if (bitboard >> 7 & ~FILE_A) black_attacks |= bitboard >> 7;
          if (bitboard >> 9 & ~FILE_H) black_attacks |= bitboard >> 9;
          bitboard::attacks::pawn[0][square] = white_attacks;
          bitboard::attacks::pawn[1][square] = black_attacks;
        }
      }
      void king() {
        for (int square = SQ_A1; square <= SQ_H8; square++) {
          U64 bitboard = 1ULL << square;
          U64 attacks  = 0ULL;

          if ((bitboard << 1) & ~FILE_A) attacks |= bitboard << 1;
          if ((bitboard << 7) & ~FILE_H) attacks |= bitboard << 7;
          if ((bitboard << 9) & ~FILE_A) attacks |= bitboard << 9;
          if ((bitboard << 8)) attacks |= bitboard << 8;

          if ((bitboard >> 1) & ~FILE_H) attacks |= bitboard >> 1;
          if ((bitboard >> 7) & ~FILE_A) attacks |= bitboard >> 7;
          if ((bitboard >> 9) & ~FILE_H) attacks |= bitboard >> 9;
          if ((bitboard >> 8)) attacks |= bitboard >> 8;

          bitboard::attacks::king[square] = attacks;
        }
      }
      void bishop() {
        for (int square = SQ_A1; square <= SQ_H8; square++) {
          bitboard::magic::bishop.mask[square] =
            bitboard::attacks::relevant_sliding_mask(square, BISHOP);
        }
      }

      void rook() {
        for (int square = SQ_A1; square <= SQ_H8; square++) {
          bitboard::magic::rook.mask[square] =
            bitboard::attacks::relevant_sliding_mask(square, ROOK);
        }
      }
    } // namespace initialize

    void init() {
      bitboard::attacks::initialize::pawn();
      bitboard::attacks::initialize::knight();
      bitboard::attacks::initialize::bishop();
      bitboard::attacks::initialize::rook();
      bitboard::attacks::initialize::king();
    }

    U64 slow(int square, U64 occupied, PieceType type) {
      const std::array<int, 4> directions = type == BISHOP
                                            ? std::array<int, 4>{9, 7, -7, -9}
                                            : std::array<int, 4>{1, 8, -1, -8};
      U64 attacks                         = 0ULL;
      for (const int direction : directions) {
        U64 bitboard = 1ULL << square;
        while ((bitboard = shift_bitboard(bitboard, direction)) != 0) {
          attacks |= bitboard;
          if (bitboard & occupied) break;
        }
      }
      return attacks;
    }

    U64 relevant_sliding_mask(int square, PieceType type) {
      const std::array<int, 4> directions = type == BISHOP
                                            ? std::array<int, 4>{9, 7, -7, -9}
                                            : std::array<int, 4>{1, 8, -1, -8};

      U64 mask = 0ULL;
      for (const int direction : directions) {
        U64 bitboard = 1ULL << square;
        while (true) {
          bitboard = shift_bitboard(bitboard, direction);
          if (bitboard == 0ULL) break;

          const U64 next = shift_bitboard(bitboard, direction);
          if (next == 0ULL) break;

          mask |= bitboard;
        }
      }

      return mask;
    }

    U64 rook(int square, U64 occupied) {
      const int index =
        ((magic::rook.mask[square] & occupied) * magic::rook.number[square]) >>
        magic::rook.shift[square];
      return magic::rook.attacks[square][index];
    }

    U64 bishop(int square, U64 occupied) {
      const int index =
        ((magic::bishop.mask[square] & occupied) * magic::bishop.number[square]) >>
        magic::bishop.shift[square];
      return magic::bishop.attacks[square][index];
    }

    U64 queen(int square, U64 occupied) {
      const U64 rook   = attacks::rook(square, occupied);
      const U64 bishop = attacks::bishop(square, occupied);
      return rook | bishop;
    }
  } // namespace attacks

  namespace magic {
    MagicTable<512> bishop{};
    MagicTable<4096> rook{};
    U64 generate() {
      return rng() & rng() & rng();
    }

    void blockers(U64 mask, std::vector<U64>& blockers) {
      U64 current = 0ULL;
      do {
        blockers.push_back(current);
        current = (current - mask) & mask;
      } while (current);
    }

    void init() {
      magic::find::bishop();
      magic::find::rook();
    }
    namespace find {

      void bishop() {
        for (int square = SQ_A1; square <= SQ_H8; square++) {
          const U64 mask              = magic::bishop.mask[square];
          const int bits              = count_bits(mask);
          magic::bishop.shift[square] = 64 - bits;

          std::vector<U64> blockers;
          bitboard::magic::blockers(mask, blockers);

          std::vector<U64> attacks(blockers.size());
          for (std::size_t i = 0; i < blockers.size(); ++i) {
            attacks[i] = bitboard::attacks::slow(square, blockers[i], BISHOP);
          }
          while (true) {
            const U64 magic = generate();
            std::fill(std::begin(magic::bishop.attacks[square]),
              std::end(magic::bishop.attacks[square]), 0ULL);

            bool fail = false;

            for (std::size_t i = 0; i < blockers.size(); ++i) {
              const std::size_t index =
                (blockers[i] * magic >> magic::bishop.shift[square]);

              if (magic::bishop.attacks[square][index] &&
                  magic::bishop.attacks[square][index] != attacks[i]) {
                fail = true;
                break;
              }

              magic::bishop.attacks[square][index] = attacks[i];
            }

            if (!fail) {
              magic::bishop.number[square] = magic;
              break;
            }
          }
        }
      }

      void rook() {
        for (int square = SQ_A1; square <= SQ_H8; square++) {
          const U64 mask            = magic::rook.mask[square];
          const int bits            = count_bits(mask);
          magic::rook.shift[square] = 64 - bits;

          std::vector<U64> blockers;
          bitboard::magic::blockers(mask, blockers);

          std::vector<U64> attacks(blockers.size());
          for (std::size_t i = 0; i < blockers.size(); i++) {
            attacks[i] = bitboard::attacks::slow(square, blockers[i], ROOK);
          }
          while (true) {
            const U64 magic = bitboard::magic::generate();
            std::fill(std::begin(magic::rook.attacks[square]),
              std::end(magic::rook.attacks[square]), 0ULL);

            bool fail = false;

            for (std::size_t i = 0; i < blockers.size(); i++) {
              const std::size_t index =
                (blockers[i] * magic >> magic::rook.shift[square]);

              if (magic::rook.attacks[square][index] &&
                  magic::rook.attacks[square][index] != attacks[i]) {
                fail = true;
                break;
              }

              magic::rook.attacks[square][index] = attacks[i];
            }

            if (!fail) {
              magic::rook.number[square] = magic;
              break;
            }
          }
        }
      }
    } // namespace find
  } // namespace magic

} // namespace bitboard