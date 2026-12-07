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

struct SearchResult {
  Move best_move{0, 0};
  int best_score = -INF_SCORE;
  int depth = 1;
  U64 nodes_searched;
};

namespace engine {
  inline Position position;

  inline std::atomic<bool> stop_search = false;
  inline std::chrono::steady_clock::time_point deadline;

  inline size_t device_threads = 1;

  void find_next_move(Position &position, MoveList &move_list, size_t current_idx);
  int quiescence(Position &position, int alpha, int beta);
  int move_order_score(Position &position, Move move);
  int negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched);
  SearchResult search();
}; // namespace engine