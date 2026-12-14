#pragma once
#include <cstdint>
namespace engine {
  void init();
  inline uint64_t passed_mask[2][64];
  namespace initialize {
    void passed_pawn();
  } // namespace initialize
} // namespace engine
