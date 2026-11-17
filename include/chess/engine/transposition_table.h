#pragma once
#include <chess/core/move.h>

enum class TTBound { EXACT, LOWER, UPPER };

struct TTEntry {
  bool valid = false;
  U64 hash_key;
  Move best_move;
  int depth;
  int score;
  TTBound bound = TTBound::EXACT;
};