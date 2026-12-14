#include <chess/core/bitboard.h>
#include <chess/engine/bitboard.h>

namespace engine {

  void init() {
    engine::initialize::passed_pawn();
  }

  namespace initialize {
    void passed_pawn() {
      for (int square = SQ_A1; square <= SQ_H8; square++) {
        const int file = bitboard::get_file(square);
        const int rank = bitboard::get_rank(square);
        U64 mask       = bitboard::FILE_A << file;
        mask |= bitboard::FILE_A << (file + 1) & ~bitboard::FILE_A;
        mask |= bitboard::FILE_A << ((file - 1) < 0 ? 0 : (file - 1));
        passed_mask[WHITE][square] = mask << 8 * (rank + 1);
        passed_mask[BLACK][square] = mask >> 8 * (8 - rank);
      }
    }
  } // namespace initialize
} // namespace engine