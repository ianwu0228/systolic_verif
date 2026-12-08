#pragma once

#include "parser.hpp"

namespace simulator {

// Write a nonempty rectangular signed-int8 matrix as uppercase two-digit hex
// bytes, separated by spaces, one row per line. Throws on invalid data or I/O.
void write_matrix(const std::string& path, const Matrix& matrix);

}  // namespace simulator
