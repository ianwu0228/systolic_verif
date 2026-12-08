#include "writer.hpp"

#include <fstream>
#include <iomanip>
#include <stdexcept>

namespace simulator {

void write_matrix(const std::string& path, const Matrix& matrix) {
    // Validate before opening, so bad data does not truncate an existing file.
    if (matrix.empty() || matrix[0].empty())
        throw std::invalid_argument("Cannot write an empty matrix");
    for (const auto& row : matrix) {
        if (row.size() != matrix[0].size()) throw std::invalid_argument("Cannot write a ragged matrix");
        for (auto value : row)
            if (value < -128 || value > 127)
                throw std::invalid_argument("Output elements must be signed 8-bit");
    }
    std::ofstream output(path);
    if (!output) throw std::runtime_error("Cannot open output file: " + path);
    output << std::hex << std::uppercase << std::setfill('0');
    for (const auto& row : matrix) {
        for (std::size_t c = 0; c < row.size(); ++c) {
            if (c != 0) output << ' ';
            const int byte = row[c] < 0 ? row[c] + 256 : row[c];
            output << std::setw(2) << byte;
        }
        output << '\n';
    }
    output.close();
    if (!output) throw std::runtime_error("Failed to write output file: " + path);
}

}  // namespace simulator
