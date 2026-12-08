#include <array>
#include <chess/core/move.h>

inline class {
private:
  std::array<std::array<Move, 2>, 128> list{};

public:
  std::array<Move, 2> &operator[](size_t ply) { return list[ply]; }

  const std::array<Move, 2> &operator[](size_t ply) const { return list[ply]; }

  void push_back(int ply, Move move) {
    if (ply >= 128) return;
    if (list[ply][0] == move) {
      list[ply][0] == list[ply][1];
      list[ply][1] == move;
    }
  }

  void clear() { list = {}; }

} KillerTable;