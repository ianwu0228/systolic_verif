#pragma once

#include "parser.hpp"

namespace simulator {

struct TilingStats {
    std::size_t weight_tiles_loaded = 0;
    std::size_t array_cycles = 0;  // Loading + compute/drain; excludes memory latency.
};

// A: MxK, B: KxN. Dimensions are <=64; M and K must be multiples of
// array_rows, and N a multiple of array_cols. Values must be signed 8-bit.
// Visits output-column blocks, then K blocks in increasing order. Loads each
// weight tile once and streams all M input rows through it. Partial sums are
// saturated to int16 on EVERY write, then final outputs to int8.
// Optional stats are overwritten on successful completion.
Matrix multiply_tiled(const Matrix& a, const Matrix& b, std::size_t array_rows,
                      std::size_t array_cols, TilingStats* stats = nullptr);

}  // namespace simulator
