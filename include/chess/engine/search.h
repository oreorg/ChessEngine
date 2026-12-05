#pragma once
#include <atomic>
#include <chess/engine/evaluation.h>
#include <chess/engine/transposition_table.h>
#include <optional>
#include <thread>

inline const int INF_SCORE = 100000;
inline const int MATE_SCORE = 32767;
inline const int MAX_DEPTH = 100; // this is used to get lower mates
inline int SEARCH_MARGIN = 50;

inline std::chrono::milliseconds MAX_SEARCH_TIME = std::chrono::milliseconds(1000);
inline std::chrono::milliseconds SEARCH_TIME_MARGIN = std::chrono::milliseconds(20);

static constexpr size_t tt_size = 1024 * 1024 * 64UL; // MiB size
const std::size_t num_entries = tt_size / sizeof(U64);

struct SearchResult {
  int best_score = -INF_SCORE;
  Move best_move{0, 0};
  int depth = 1;
  std::chrono::milliseconds::rep last_iteration_time = 0;
};

namespace engine {
  inline Position position;

  inline std::atomic<bool> stop_search = false;
  inline std::chrono::steady_clock::time_point deadline;
  inline std::chrono::milliseconds::rep last_iteration_time;

  inline std::vector<std::atomic<U64>> global_tt = std::vector<std::atomic<U64>>(num_entries);

  inline size_t device_threads = 1;

  Move search();
  int negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched);
  int move_order_score(Position &position, Move move, Move tt_move = Move(0, 0));
  int quiescence(Position &position, int alpha, int beta);
}; // namespace engine