#pragma once
#include <chess/core/types.h>
#include <string_view>

class Position;

namespace fen {
  constexpr std::string_view STARTPOS =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
  Position parse(std::string_view fen);
} // namespace fen