#include <chess/core/types.h>
#include <cstdint>
#include <fstream>
#include <vector>

inline int calculate_index(PieceColor color, PieceType type, int square) {
  return color * 64 * 6 + type * 64 + square;
}
namespace Records {
  struct TrainingRecord {
    uint64_t occupancies;
    uint8_t pieces[16];
    int16_t score;
    int8_t result;
    int8_t pads[5];
  };
  inline std::vector<TrainingRecord> buffer;
  static_assert(sizeof(TrainingRecord), "It must be 32 byte");

  inline void flush() {
    std::ofstream outFile("games.bin", std::ios::binary | std::ios::app);
    outFile.write(reinterpret_cast<const char*>(Records::buffer.data()),
      Records::buffer.size() * sizeof(Records::TrainingRecord));
    Records::buffer.clear();
  }
} // namespace Records
