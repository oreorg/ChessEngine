#pragma once
#include <atomic>
#include <chess/core/game.h>
#include <chess/engine/evaluation.h>
#include <chess/engine/transposition_table.h>
#include <optional>
#include <thread>

inline const int MATE_SCORE = 32767;
inline const int MAX_DEPTH = 100; // this is used to get lower mates

inline std::chrono::milliseconds MAX_SEARCH_TIME = std::chrono::milliseconds(500);

static constexpr size_t tt_size = 1024 * 1024 * 32ULL; // MiB size
const std::size_t num_entries = tt_size / sizeof(U64);

struct SearchResult {
  int best_score = std::numeric_limits<int>::lowest();
  Move best_move{0, 0};
  int depth = 1;
  std::chrono::milliseconds::rep last_iteration_time = 0;
};

struct Engine {
  Position position;
  PieceColor ai_color = BLACK;

  std::atomic<bool> stop_search = false;
  std::chrono::steady_clock::time_point deadline;
  std::chrono::milliseconds::rep last_iteration_time;

  std::vector<std::atomic<U64>> global_tt = std::vector<std::atomic<U64>>(num_entries); // 2.1M Positions

  size_t device_threads = [] {
    const size_t thread_count = std::thread::hardware_concurrency();
    return thread_count > 1 ? thread_count - 1 : size_t{1};
  }();

  Move find_best_move();
  int negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched);
  int move_order_score(Position &position, Move move, Move tt_move);
};