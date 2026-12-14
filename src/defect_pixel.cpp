#include "isp/defect_pixel.hpp"

#include <algorithm>
#include <array>

namespace isp {

float DefectPixelCorrector::medianOfNeighbours(const Image& raw, int x, int y) const {
    std::array<float, 8> v{};
    int n = 0;
    for (int dy = -step_; dy <= step_; dy += step_)
        for (int dx = -step_; dx <= step_; dx += step_)
            if (dx || dy) v[n++] = raw.atClamped(x + dx, y + dy);
    std::nth_element(v.begin(), v.begin() + 4, v.end());
    return v[4];
}

int DefectPixelCorrector::apply(Image& raw) const {
    // 원본을 읽으면서 고쳐야 이웃 판정이 이미 고친 값에 영향받지 않는다.
    const Image src = raw;
    int fixed = 0;

    for (const auto& [x, y] : staticMap_) {
        if (x < 0 || y < 0 || x >= raw.width() || y >= raw.height()) continue;
        raw.at(x, y) = medianOfNeighbours(src, x, y);
        ++fixed;
    }
    if (dynamicThreshold_ <= 0.0f) return fixed;

#pragma omp parallel for reduction(+ : fixed)
    for (int y = 0; y < raw.height(); ++y) {
        for (int x = 0; x < raw.width(); ++x) {
            float lo = 1e30f, hi = -1e30f;
            for (int dy = -step_; dy <= step_; dy += step_)
                for (int dx = -step_; dx <= step_; dx += step_) {
                    if (!dx && !dy) continue;
                    const float v = src.atClamped(x + dx, y + dy);
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                }
            const float c = src.at(x, y);
            if (c > hi + dynamicThreshold_ || c < lo - dynamicThreshold_) {
                raw.at(x, y) = medianOfNeighbours(src, x, y);
                ++fixed;
            }
        }
    }
    return fixed;
}

}  // namespace isp
