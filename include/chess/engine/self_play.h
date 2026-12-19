#include <chess/core/types.h>
#include <cstdint>
#include <filesystem>
#include <stop_token>
#include <vector>

inline int calculate_index(PieceColor color, PieceType type, int square) {
  return color * 64 * 6 + type * 64 + square;
}
namespace selfplay {
  struct Record {
    uint64_t occupancies;
    uint8_t pieces[16];
    int16_t score;
    int8_t result;
    int8_t pads[5];
  };
  static_assert(sizeof(Record) == 32, "Training Record must be 32 byte");

  struct GenConfig {
    int threads                   = 1;
    uint64_t games_per_thread     = 25000;
    std::filesystem::path out_dir = "selfplay_data";
  };

  void flush_buffer(const std::filesystem::path& path, std::vector<Record>& buf);
  void start_gen();
  void worker_loop(std::stop_token stoken, int tid, const GenConfig& cfg,
    std::atomic<uint64_t>& total_positions, std::atomic<uint64_t>& total_games);
} // namespace selfplay
