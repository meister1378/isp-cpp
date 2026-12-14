#include "isp/sharpen.hpp"

#include <algorithm>
#include <vector>

namespace isp {

Image boxBlur(const Image& src, int radius) {
    const int w = src.width(), h = src.height(), ch = src.channels();
    Image tmp(w, h, ch), out(w, h, ch);
    // 가로 방향 누적합 -> 세로 방향 누적합 (분리 가능한 상자 필터)
#pragma omp parallel for
    for (int y = 0; y < h; ++y)
        for (int c = 0; c < ch; ++c) {
            std::vector<double> acc(w + 1, 0.0);
            for (int x = 0; x < w; ++x) acc[x + 1] = acc[x] + src.at(x, y, c);
            for (int x = 0; x < w; ++x) {
                const int a = std::max(0, x - radius), b = std::min(w - 1, x + radius);
                tmp.at(x, y, c) = static_cast<float>((acc[b + 1] - acc[a]) / (b - a + 1));
            }
        }
#pragma omp parallel for
    for (int x = 0; x < w; ++x)
        for (int c = 0; c < ch; ++c) {
            std::vector<double> acc(h + 1, 0.0);
            for (int y = 0; y < h; ++y) acc[y + 1] = acc[y] + tmp.at(x, y, c);
            for (int y = 0; y < h; ++y) {
                const int a = std::max(0, y - radius), b = std::min(h - 1, y + radius);
                out.at(x, y, c) = static_cast<float>((acc[b + 1] - acc[a]) / (b - a + 1));
            }
        }
    return out;
}

void Sharpener::apply(Image& img) const {
    const Image blur = boxBlur(img, radius_);
    float* p = img.data();
    const float* b = blur.data();
#pragma omp parallel for
    for (long i = 0; i < static_cast<long>(img.size()); ++i)
        p[i] = std::clamp(p[i] + amount_ * (p[i] - b[i]), 0.0f, 1.0f);
}

void ContrastEnhancer::apply(Image& img) const {
    const Image base = boxBlur(img, radius_);
    float* p = img.data();
    const float* b = base.data();
#pragma omp parallel for
    for (long i = 0; i < static_cast<long>(img.size()); ++i)
        p[i] = std::clamp(b[i] + (1.0f + strength_) * (p[i] - b[i]), 0.0f, 1.0f);
}

}  // namespace isp
