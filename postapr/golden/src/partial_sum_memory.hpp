#pragma once

#include "parser.hpp"

namespace simulator {

// Compact row-major signed 16-bit storage, initially zero. Memory latency is
// not modeled. Each accumulate() is one read/add/saturating-write operation.
class PartialSumMemory {
public:
    PartialSumMemory(std::size_t rows, std::size_t cols);
    void accumulate(std::size_t row, std::size_t col, std::int32_t contribution);
    std::int32_t read(std::size_t row, std::size_t col) const;
    Matrix final_output() const;

private:
    std::size_t address(std::size_t row, std::size_t col) const;
    std::size_t rows_;
    std::size_t cols_;
    std::vector<std::int16_t> data_;
};

}  // namespace simulator
