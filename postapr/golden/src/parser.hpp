#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace simulator {

// Values represent signed 8-bit elements, stored wider for later arithmetic.
using Matrix = std::vector<std::vector<std::int32_t>>;

// Read one matrix row per nonempty line, with whitespace-separated two-digit
// hexadecimal bytes (e.g. "01 FE" represents 1, -2). Blank lines are ignored.
// Dimensions come from the caller, not from a header in the file.
// Throws std::invalid_argument for zero dimensions and std::runtime_error for
// file errors, malformed elements, or dimensions that do not match.
Matrix parse_matrix(const std::string& path, std::size_t expected_rows,
                    std::size_t expected_cols);

}  // namespace simulator
