// curve.hpp - velocity/pressure response curve (wrapper over mk3_core,
// shared with the kernel driver).
#pragma once

#include <cstdint>
#include "mk3-core/curve.h"

namespace mk3 {

inline uint8_t apply_curve(int in, int max, double gamma)
{
    return mk3_apply_curve(in, max, gamma);
}

} // namespace mk3
