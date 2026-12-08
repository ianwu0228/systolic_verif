#include "input_skew_buffer.hpp"

#include <algorithm>
#include <stdexcept>

namespace simulator {

InputSkewBuffer::InputSkewBuffer(std::size_t rows) {
    if (rows == 0) throw std::invalid_argument("Skew buffer must have at least one lane");
    delays_.resize(rows);
    for (std::size_t r = 0; r < rows; ++r) delays_[r].assign(r, 0);
}

void InputSkewBuffer::reset() {
    for (auto& lane : delays_) std::fill(lane.begin(), lane.end(), 0);
}

std::vector<std::int32_t> InputSkewBuffer::step(
    const std::vector<std::int32_t>& input_word) {
    if (input_word.size() != delays_.size()) {
        throw std::invalid_argument("Incorrect skew buffer input word width");
    }
    for (auto value : input_word) {
        if (value < -128 || value > 127) {
            throw std::invalid_argument("Skew buffer inputs must be signed 8-bit");
        }
    }

    std::vector<std::int32_t> outputs(delays_.size());
    outputs[0] = input_word[0];
    for (std::size_t r = 1; r < delays_.size(); ++r) {
        auto& lane = delays_[r];
        outputs[r] = lane.back();
        // Shift from the tail toward the head to preserve old register values.
        for (std::size_t j = lane.size() - 1; j > 0; --j) lane[j] = lane[j - 1];
        lane[0] = input_word[r];
    }
    return outputs;
}

}  // namespace simulator
