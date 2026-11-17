#pragma once
#include <chess/core/game.h>
#include <optional>

inline int MATE_SCORE = 50000;
inline int MAX_DEPTH = 8;

int negamax(Position &position, int depth, int alpha, int beta, U64 &nodes_searched);

struct Engine {
  PieceColor ai_color;
  std::optional<Move> find_best_move(Position &position);
};