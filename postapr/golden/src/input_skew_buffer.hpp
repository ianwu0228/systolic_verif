#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace simulator {

class InputSkewBuffer {
public:
    // Lane r has r zero-initialized delay registers. rows must be positive.
    explicit InputSkewBuffer(std::size_t rows);
    void reset();

    // Return the values presented to the array for this cycle, then advance
    // the registers. Lane 0 bypasses storage; other lanes return their old tail.
    // Call once per computation cycle, using zero words during pipeline drain.
    // Requires exactly rows signed 8-bit elements; invalid inputs throw
    // std::invalid_argument without changing any registers.
    std::vector<std::int32_t> step(const std::vector<std::int32_t>& input_word);

private:
    std::vector<std::vector<std::int32_t>> delays_;
};

}  // namespace simulator
