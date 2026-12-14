#include "isp/black_level.hpp"

#include <algorithm>

namespace isp {

void BlackLevelCorrector::apply(Image& raw) const {
    const float scale = 1.0f / (white_ - black_);
    float* p = raw.data();
#pragma omp parallel for
    for (long i = 0; i < static_cast<long>(raw.size()); ++i)
        p[i] = std::max(0.0f, (p[i] - black_) * scale);
}

}  // namespace isp
