#include <array>
#include <string>
#include <vector>

class Position;

namespace nnue {
  struct Weights {
    std::vector<float> w1;
    std::array<float, 256> b1;
    std::array<float, 256> w2;
    float b2 = 0.0f;
  };

  struct Accumulator {
    alignas(64) std::array<float, 256> hidden{};

    const float* begin() const { return hidden.data(); }
    float* begin() { return hidden.data(); }

    const float* end() const { return hidden.data() + hidden.size(); }
    float* end() { return hidden.data() + hidden.size(); }

    float& operator[](size_t index) { return hidden[index]; }
    const float& operator[](size_t index) const { return hidden[index]; }

    void add_feature(size_t feature);
    void sub_feature(size_t feature);
    void reset();
  };

  Weights load_weights(std::string path);
  int evaluate(Position& position);

  inline Weights weights = load_weights("nnue_weights.bin");
} // namespace nnue
