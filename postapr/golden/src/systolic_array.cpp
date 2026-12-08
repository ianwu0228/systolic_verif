#include "systolic_array.hpp"
#include "pe.hpp"
#include "input_skew_buffer.hpp"

#include <algorithm>
#include <stdexcept>

namespace simulator {
namespace {

void validate(const Matrix& matrix, std::size_t cols) {
    if (matrix.empty()) throw std::invalid_argument("Matrix must not be empty");
    for (const auto& row : matrix) {
        if (row.size() != cols) throw std::invalid_argument("Incorrect tile dimensions");
        for (auto value : row) {
            if (value < -128 || value > 127) {
                throw std::invalid_argument("Tile elements must be signed 8-bit");
            }
        }
    }
}

}  // namespace

SystolicArray::SystolicArray(std::size_t rows, std::size_t cols)
    : rows_(rows), cols_(cols) {
    if (rows == 0 || cols == 0) {
        throw std::invalid_argument("Array dimensions must be positive");
    }
    pes_.assign(rows_, std::vector<PE>(cols_));
}

void SystolicArray::reset() {
    for (auto& row : pes_)
        for (auto& pe : row) pe.reset();
    elapsed_cycles_ = 0;
}

void SystolicArray::load_weight_row(const std::vector<std::int32_t>& incoming) {
    // Validate the entire input before changing any registers.
    if (incoming.size() != cols_) throw std::invalid_argument("Incorrect weight row width");
    for (auto value : incoming) {
        if (value < -128 || value > 127) {
            throw std::invalid_argument("Weights must be signed 8-bit");
        }
    }
    // Bottom-up updates preserve the old upstream weight without a second grid.
    for (std::size_t remaining = rows_; remaining > 0; --remaining) {
        const std::size_t r = remaining - 1;
        for (std::size_t c = 0; c < cols_; ++c) {
            PEInputs ports;
            ports.weight_load = true;
            ports.weight_north = r == 0 ? incoming[c] : pes_[r - 1][c].weight_south();
            pes_[r][c].step(ports);
        }
    }
    ++elapsed_cycles_;
}

Matrix SystolicArray::weights() const {
    Matrix result(rows_, std::vector<std::int32_t>(cols_));
    for (std::size_t r = 0; r < rows_; ++r)
        for (std::size_t c = 0; c < cols_; ++c)
            result[r][c] = pes_[r][c].weight();
    return result;
}

Matrix SystolicArray::multiply_tile(const Matrix& inputs, const Matrix& weights) {
    validate(inputs, rows_);
    validate(weights, cols_);
    if (weights.size() != rows_) throw std::invalid_argument("Incorrect weight tile rows");

    reset();
    for (std::size_t remaining = rows_; remaining > 0; --remaining)
        load_weight_row(weights[remaining - 1]);

    Matrix outputs(inputs.size(), std::vector<std::int32_t>(cols_));
    InputSkewBuffer skew(rows_);
    const std::vector<std::int32_t> zero_word(rows_, 0);
    // Compute edge 0 follows the loading phase. Result (i,c) emerges after edge
    // i + rows - 1 + c. Run through the final result's edge, including drain.
    const std::size_t cycles = inputs.size() + rows_ + cols_ - 2;
    for (std::size_t cycle = 0; cycle < cycles; ++cycle) {
        // One compact word per cycle; delayed values keep emerging during drain.
        const auto west_inputs = skew.step(cycle < inputs.size() ? inputs[cycle] : zero_word);
        // Visit diagonals in descending r+c order. Top and left neighbors
        // lie on the next, unvisited diagonal, so their outputs are still old.
        // A complete traversal represents ONE cycle, not one cycle per diagonal.
        for (std::size_t remaining = rows_ + cols_ - 1; remaining > 0; --remaining) {
            const std::size_t diagonal = remaining - 1;
            const std::size_t first_row = diagonal >= cols_ ? diagonal - cols_ + 1 : 0;
            const std::size_t last_row = std::min(diagonal, rows_ - 1);
            for (std::size_t r = first_row; r <= last_row; ++r) {
                const std::size_t c = diagonal - r;
                PEInputs in;
                if (c > 0) {
                    in.activation = pes_[r][c - 1].state().activation;
                } else {
                    in.activation = west_inputs[r];
                }
                if (r > 0) in.partial_sum = pes_[r - 1][c].state().partial_sum;
                pes_[r][c].step(in);
            }
        }
        ++elapsed_cycles_;

        for (std::size_t c = 0; c < cols_; ++c) {
            const std::size_t delay = rows_ - 1 + c;
            if (cycle >= delay && cycle - delay < inputs.size()) {
                outputs[cycle - delay][c] = pes_[rows_ - 1][c].state().partial_sum;
            }
        }
    }
    return outputs;
}

}  // namespace simulator
