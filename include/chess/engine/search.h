#pragma once
#include <atomic>
#include <chess/core/position.h>
#include <chess/engine/evaluation.h>
#include <chess/engine/options.h>
#include <chess/engine/transposition_table.h>
#include <chrono>

inline const int INF_SCORE  = 100000;
inline const int MATE_SCORE = 32767;
inline int SEARCH_MARGIN    = 50;

struct SearchResult {
  Move best_move{0, 0};
  int best_score     = -INF_SCORE;
  int depth          = 1;
  U64 nodes_searched = 0;
  std::chrono::milliseconds::rep time_taken;
};

namespace engine {
  inline Position position;
  inline size_t hash_size                             = 64;
  inline bool depth_limit                             = false;
  inline int max_depth                                = 10;
  inline std::chrono::milliseconds MAX_SEARCH_TIME    = std::chrono::milliseconds(1000);
  inline std::chrono::milliseconds SEARCH_TIME_MARGIN = std::chrono::milliseconds(0);

  inline std::atomic<bool> stop_search = false;
  inline std::chrono::steady_clock::time_point deadline;

  inline size_t max_nodes = 0; // for self gen

  void find_next_move(
    Position& position, MoveList& move_list, size_t current_idx, int ply_from_root = 0);
  int quiescence(
    Position& position, int alpha, int beta, U64& nodes_searched, int ply_from_root);
  int move_order_score(Position& position, Move move, int ply_from_root);
  int negamax(Position& position, int depth, int alpha, int beta, U64& nodes_searched,
    int ply_from_root);
  SearchResult search(Position& position);

  inline std::vector<Option> options = {
    Option{OptionType::SPIN,  "hash size",   std::to_string(hash_size),              16, 2048,
           [](const std::string& value) {
        hash_size = std::stoul(value);
        TranspositionTable.resize_mb(hash_size);
      }                                                                                  },
    Option{OptionType::CHECK, "depth limit", depth_limit == true ? "true" : "false", 0,  1,
           [](const std::string& value) { depth_limit = value == "true" ? true : false; }},
    Option{OptionType::SPIN,  "depth",       std::to_string(max_depth),              1,  20,
           [](const std::string& value) { max_depth = std::stoul(value); }               },
  };

}; // namespace engine
