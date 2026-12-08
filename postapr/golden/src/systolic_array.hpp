#pragma once

#include "parser.hpp"
#include "pe.hpp"

namespace simulator {

// Fixed-latency, weight-stationary array with no per-PE valid signals.
class SystolicArray {
public:
    SystolicArray(std::size_t rows, std::size_t cols);

    void reset();
    // One loading clock edge: top row captures incoming weights; every lower
    // row captures the PREVIOUS weight of the PE above. Datapath registers hold.
    // Feed tile rows bottom-first. Do not call while computations are in flight.
    void load_weight_row(const std::vector<std::int32_t>& incoming);
    Matrix weights() const;
    std::size_t elapsed_cycles() const { return elapsed_cycles_; }

    // inputs: M x rows, weights: rows x cols. Returns M x cols full-precision
    // tile contributions. No partial-sum memory or final-output saturation yet.
    // Each call resets, then shifts weights in over rows loading clock edges.
    // Feeding is uninterrupted; an input shift-register buffer delays lane r
    // by r cycles. The buffer starts cleared and receives zero words to drain.
    Matrix multiply_tile(const Matrix& inputs, const Matrix& weights);

private:
    std::size_t rows_;
    std::size_t cols_;
    std::vector<std::vector<PE>> pes_;
    std::size_t elapsed_cycles_ = 0;
};

}  // namespace simulator
