#include "pe.hpp"

#include <limits>
#include <stdexcept>

namespace simulator {

void PE::reset() {
    weight_ = 0;
    state_ = PEState{};
}

void PE::step(const PEInputs& inputs) {
    if (inputs.weight_load) {
        if (inputs.weight_north < -128 || inputs.weight_north > 127) {
            throw std::invalid_argument("PE north weight must be in [-128, 127]");
        }
        weight_ = inputs.weight_north;
        return;
    }
    if (inputs.activation < -128 || inputs.activation > 127) {
        throw std::invalid_argument("PE activation must be in [-128, 127]");
    }
    const std::int64_t result = static_cast<std::int64_t>(inputs.partial_sum)
        + static_cast<std::int64_t>(inputs.activation) * weight_;
    if (result < std::numeric_limits<std::int32_t>::min()
        || result > std::numeric_limits<std::int32_t>::max()) {
        throw std::overflow_error("PE partial sum exceeds 32-bit model storage");
    }
    state_.activation = inputs.activation;
    state_.partial_sum = static_cast<std::int32_t>(result);
}

}  // namespace simulator
