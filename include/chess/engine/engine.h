#pragma once
#include <chess/core/game.h>
#include <chess/engine/transposition_table.h>
#include <optional>
#include <thread>

inline int MATE_SCORE = 50000;
inline int MAX_DEPTH = 8;

int negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched);

struct Engine {
  static constexpr size_t tt_size = 1024 * 1024 * 8ULL; // 16MiB size
  size_t device_threads = std::thread::hardware_concurrency() - 1;

  PieceColor ai_color;
  std::vector<TTEntry> transposition_table{tt_size / sizeof(TTEntry)}; // 2.1M position;

  std::optional<Move> find_best_move(Position &position);
  int negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched, std::vector<TTEntry> &worker_table);
};