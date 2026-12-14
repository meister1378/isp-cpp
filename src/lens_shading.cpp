#include "isp/lens_shading.hpp"

#include <algorithm>
#include <cmath>

namespace isp {

LensShadingCorrector::LensShadingCorrector(const BayerPattern& pattern, int gridW, int gridH,
                                           std::vector<float> gainR, std::vector<float> gainG,
                                           std::vector<float> gainB)
    : pattern_(pattern), gridW_(gridW), gridH_(gridH) {
    gain_[0] = std::move(gainR);
    gain_[1] = std::move(gainG);
    gain_[2] = std::move(gainB);
}

float LensShadingCorrector::sample(const std::vector<float>& grid, float gx, float gy) const {
    if (grid.empty()) return 1.0f;
    gx = std::clamp(gx, 0.0f, static_cast<float>(gridW_ - 1));
    gy = std::clamp(gy, 0.0f, static_cast<float>(gridH_ - 1));
    const int x0 = static_cast<int>(gx), y0 = static_cast<int>(gy);
    const int x1 = std::min(x0 + 1, gridW_ - 1), y1 = std::min(y0 + 1, gridH_ - 1);
    const float fx = gx - x0, fy = gy - y0;
    auto g = [&](int x, int y) { return grid[static_cast<size_t>(y) * gridW_ + x]; };
    return (g(x0, y0) * (1 - fx) + g(x1, y0) * fx) * (1 - fy) + (g(x0, y1) * (1 - fx) + g(x1, y1) * fx) * fy;
}

void LensShadingCorrector::apply(Image& raw) const {
    // 격자 셀의 중심이 화면을 고르게 덮도록 화소 좌표를 격자 좌표로 바꾼다.
    const float sx = static_cast<float>(gridW_) / raw.width();
    const float sy = static_cast<float>(gridH_) / raw.height();
#pragma omp parallel for
    for (int y = 0; y < raw.height(); ++y) {
        const float gy = (y + 0.5f) * sy - 0.5f;
        for (int x = 0; x < raw.width(); ++x) {
            const int c = pattern_.isMono() ? 1 : static_cast<int>(pattern_.colorAt(x, y));
            raw.at(x, y) *= sample(gain_[c], (x + 0.5f) * sx - 0.5f, gy);
        }
    }
}

}  // namespace isp
