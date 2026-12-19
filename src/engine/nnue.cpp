#include <algorithm>
#include <array>
#include <chess/core/position.h>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <math.h>
#include <vector>

namespace nnue {

  Weights load_weights(std::string path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
      throw std::runtime_error("Failed to open NNUE weights file");
    }

    char magic[4]{};
    uint32_t version = 0;
    uint32_t flag    = 0;

    file.read(magic, 4);
    file.read(reinterpret_cast<char*>(&version), sizeof(uint32_t));
    file.read(reinterpret_cast<char*>(&flag), sizeof(uint32_t));

    if (!file || std::memcmp(magic, "NNUE", 4) != 0 || version != 1) {
      throw std::runtime_error("Invalid NNUE weights header");
    }

    Weights weights;
    weights.w1.resize(256 * 768);
    // clang-format off
          file.read(reinterpret_cast<char*>(weights.w1.data()), weights.w1.size() * sizeof(float));
          file.read(reinterpret_cast<char*>(weights.b1.data()), weights.b1.size() * sizeof(float));
          file.read(reinterpret_cast<char*>(weights.w2.data()), weights.w2.size() * sizeof(float));
          file.read(reinterpret_cast<char*>(&weights.b2), sizeof(float));
    // clang-format on
    //
    if (!file) {
      throw std::runtime_error("Failed or hit unexpected EOF while reading NNUE weights");
    }
    return weights;
  }

  int evaluate(Position& position) {
    float output = weights.b2;

    for (int i = 0; i < 256; i++) {

      float activated = std::max(position.accumulator[i], 0.0f);

      output += activated * weights.w2[i];
    }
    return output;
  }

  void Accumulator::add_feature(size_t feature) {
    for (int i = 0; i < 256; i++) {
      hidden[i] += weights.w1[feature * 256 + i];
    }
  }
  void Accumulator::sub_feature(size_t feature) {
    for (int i = 0; i < 256; i++) {
      hidden[i] -= weights.w1[feature * 256 + i];
    }
  }
  void Accumulator::reset() {
    std::copy(weights.b1.begin(), weights.b1.end(), hidden.begin());
  }
} // namespace nnue
