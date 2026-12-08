#include "parser.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace simulator {
namespace {

int hex_digit(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

}  // namespace

Matrix parse_matrix(const std::string& path, std::size_t expected_rows,
                    std::size_t expected_cols) {
    if (expected_rows == 0 || expected_cols == 0) {
        throw std::invalid_argument("Matrix dimensions must be positive");
    }

    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Cannot open matrix file: " + path);
    }

    Matrix matrix;
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        std::istringstream tokens(line);
        std::vector<std::int32_t> row;
        std::string token;
        while (tokens >> token) {
            if (token.size() != 2 || hex_digit(token[0]) < 0 || hex_digit(token[1]) < 0)
                throw std::runtime_error(path + ": invalid hex byte on line " + std::to_string(line_number));
            const int byte = hex_digit(token[0]) * 16 + hex_digit(token[1]);
            // Explicit two's-complement decoding avoids unsigned conversion pitfalls.
            row.push_back(byte >= 128 ? byte - 256 : byte);
        }
        if (row.size() != expected_cols)
            throw std::runtime_error(path + ": incorrect column count on line " + std::to_string(line_number));
        matrix.push_back(row);
        if (matrix.size() > expected_rows)
            throw std::runtime_error(path + ": too many rows");
    }
    if (input.bad()) throw std::runtime_error("Failed reading " + path);
    if (matrix.size() != expected_rows)
        throw std::runtime_error(path + ": incorrect row count");
    return matrix;
}

}  
