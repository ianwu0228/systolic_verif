#pragma once

#include <cstdint>

namespace simulator {

struct PEInputs {
    std::int32_t activation = 0;
    std::int32_t partial_sum = 0;
    std::int32_t weight_north = 0;  // Connected to northern PE's weight_south().
    bool weight_load = false;      // Shared load control, not a data-valid bit.
};

struct PEState {
    std::int32_t activation = 0;   // Registered output to the right.
    std::int32_t partial_sum = 0;  // Registered output downward.
};

class PE {
public:
    // Construction/reset clears the weight and both output registers.
    void reset();

    // Update outputs in place for one cycle. The array must visit downstream
    // PEs before upstream PEs (descending r+c) so inputs are from the old cycle.
    // With weight_load set, capture weight_north and hold datapath registers.
    // Otherwise compute with the stored weight, which stays stationary.
    // Supply zero at the top partial-sum boundary and on unused input cycles.
    // Activations must be signed 8-bit. No saturation occurs here.
    // Throws std::overflow_error if a result exceeds the 32-bit model storage.
    void step(const PEInputs& inputs);

    std::int32_t weight() const { return weight_; }
    // South output is driven by the weight register, not by weight_north.
    std::int32_t weight_south() const { return weight_; }
    const PEState& state() const { return state_; }

private:
    std::int32_t weight_ = 0;
    PEState state_;
};

}  // namespace simulator
