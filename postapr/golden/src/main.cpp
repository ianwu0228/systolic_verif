#include "parser.hpp"
#include "tiled_multiplier.hpp"
#include "writer.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void usage(std::ostream& out, const char* program) {
    out << "Usage: " << program
        << " <Array Rows> <Array Cols> <M> <N> <K> <Input A> <Weight B> <Output C>\n"
        << "Compute A (MxK) * B (KxN) with signed 8-bit hexadecimal matrix files.\n"
        << "Dimensions must be 1..64; M and K must be multiples of array rows,\n"
        << "and N must be a multiple of array columns.\n";
}

std::size_t dimension(const char* argument, const char* name) {
    const std::string text(argument);
    std::size_t value = 0;
    if (text.empty()) throw std::invalid_argument(std::string(name) + " must be an integer in 1..64");
    for (char ch : text) {
        if (ch < '0' || ch > '9')
            throw std::invalid_argument(std::string(name) + " must be an integer in 1..64");
        value = value * 10 + static_cast<std::size_t>(ch - '0');
        if (value > 64) throw std::invalid_argument(std::string(name) + " must be in 1..64");
    }
    if (value == 0) throw std::invalid_argument(std::string(name) + " must be in 1..64");
    return value;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--help") {
        usage(std::cout, argv[0]);
        return 0;
    }
    if (argc != 9) {
        usage(std::cerr, argv[0]);
        return 1;
    }
    try {
        const auto rows = dimension(argv[1], "Array rows");
        const auto cols = dimension(argv[2], "Array columns");
        const auto m = dimension(argv[3], "M");
        const auto n = dimension(argv[4], "N");
        const auto k = dimension(argv[5], "K");
        if (m % rows != 0 || k % rows != 0 || n % cols != 0)
            throw std::invalid_argument("Matrix dimensions must match whole array tiles");

        const auto a = simulator::parse_matrix(argv[6], m, k);
        const auto b = simulator::parse_matrix(argv[7], k, n);
        const auto c = simulator::multiply_tiled(a, b, rows, cols);
        simulator::write_matrix(argv[8], c);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
