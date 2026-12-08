#include "tiled_multiplier.hpp"
#include "partial_sum_memory.hpp"
#include "systolic_array.hpp"

#include <stdexcept>

namespace simulator {
namespace {

void validate_matrix(const Matrix& matrix) {
    if (matrix.empty() || matrix.size() > 64 || matrix[0].empty() || matrix[0].size() > 64)
        throw std::invalid_argument("Matrix dimensions must be between 1 and 64");
    for (const auto& row : matrix) {
        if (row.size() != matrix[0].size()) throw std::invalid_argument("Ragged matrix");
        for (auto value : row)
            if (value < -128 || value > 127)
                throw std::invalid_argument("Matrix elements must be signed 8-bit");
    }
}

}  // namespace

Matrix multiply_tiled(const Matrix& a, const Matrix& b, std::size_t array_rows,
                      std::size_t array_cols, TilingStats* stats) {
    validate_matrix(a);
    validate_matrix(b);
    const std::size_t m = a.size(), k = a[0].size(), n = b[0].size();
    // checking for format
    if (k != b.size()) throw std::invalid_argument("A columns must equal B rows");
    if (array_rows == 0 || array_cols == 0 || m % array_rows != 0
        || k % array_rows != 0 || n % array_cols != 0)
        throw std::invalid_argument("Matrix dimensions must match whole array tiles");

    PartialSumMemory partial_sums(m, n);
    SystolicArray array(array_rows, array_cols);
    TilingStats totals;
    for (std::size_t col = 0; col < n; col += array_cols) {
        for (std::size_t inner = 0; inner < k; inner += array_rows) {
            Matrix weights(array_rows, std::vector<std::int32_t>(array_cols));
            Matrix inputs(m, std::vector<std::int32_t>(array_rows));
            for (std::size_t r = 0; r < array_rows; ++r)
                for (std::size_t c = 0; c < array_cols; ++c)
                    weights[r][c] = b[inner + r][col + c];
            for (std::size_t i = 0; i < m; ++i)
                for (std::size_t r = 0; r < array_rows; ++r)
                    inputs[i][r] = a[i][inner + r];

            const Matrix contribution = array.multiply_tile(inputs, weights);
            ++totals.weight_tiles_loaded;
            totals.array_cycles += array.elapsed_cycles();
            for (std::size_t i = 0; i < m; ++i)
                for (std::size_t c = 0; c < array_cols; ++c)
                    partial_sums.accumulate(i, col + c, contribution[i][c]);
        }
    }
    Matrix output = partial_sums.final_output();
    if (stats) *stats = totals;
    return output;
}

}  // namespace simulator
