#include "partial_sum_memory.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace simulator {

PartialSumMemory::PartialSumMemory(std::size_t rows, std::size_t cols)
    : rows_(rows), cols_(cols) {
    if (rows == 0 || cols == 0 || rows > std::numeric_limits<std::size_t>::max() / cols)
        throw std::invalid_argument("Invalid partial-sum memory dimensions");
    data_.assign(rows * cols, 0);
}

std::size_t PartialSumMemory::address(std::size_t row, std::size_t col) const {
    if (row >= rows_ || col >= cols_) throw std::out_of_range("Partial-sum address out of range");
    return row * cols_ + col;
}

void PartialSumMemory::accumulate(std::size_t row, std::size_t col,
                                 std::int32_t contribution) {
    auto& stored = data_[address(row, col)];
    // Do not clamp the contribution before adding it to the stored sum.
    const std::int64_t sum = static_cast<std::int64_t>(stored) + contribution;
    stored = static_cast<std::int16_t>(std::max<std::int64_t>(-32768,
        std::min<std::int64_t>(32767, sum)));
}

std::int32_t PartialSumMemory::read(std::size_t row, std::size_t col) const {
    return data_[address(row, col)];
}

Matrix PartialSumMemory::final_output() const {
    Matrix output(rows_, std::vector<std::int32_t>(cols_));
    for (std::size_t r = 0; r < rows_; ++r)
        for (std::size_t c = 0; c < cols_; ++c)
            output[r][c] = std::max(-128, std::min(127, static_cast<int>(read(r, c))));
    return output;
} 

}  // namespace simulator
