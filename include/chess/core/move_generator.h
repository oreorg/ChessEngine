#pragma once
#include <chess/core/move.h>
#include <chess/core/position.h>
namespace moves {
  MoveList pseudo(Position &position);
  MoveList legal(Position &position);

  MoveList tactical(Position &position);

  void pawn(Position &position, MoveList &move_list);
  void knight(Position &position, MoveList &move_list);
  void king(Position &position, MoveList &move_list);
  void rook(Position &position, MoveList &move_list);
  void bishop(Position &position, MoveList &move_list);
  void sliding(Position &position, MoveList &move_list, PieceType type);
} // namespace moves