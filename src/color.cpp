#include "isp/color.hpp"

#include <algorithm>
#include <cmath>

namespace isp {

void ColorCorrector::apply(Image& rgb) const {
    const long n = static_cast<long>(rgb.width()) * rgb.height();
    float* p = rgb.data();
#pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        float* px = p + 3 * i;
        const float r = px[0], g = px[1], b = px[2];
        px[0] = m_[0] * r + m_[1] * g + m_[2] * b;
        px[1] = m_[3] * r + m_[4] * g + m_[5] * b;
        px[2] = m_[6] * r + m_[7] * g + m_[8] * b;
    }
}

ToneMapper ToneMapper::curve(std::vector<std::pair<float, float>> points) {
    ToneMapper t(Mode::Curve);
    t.points_ = std::move(points);
    std::sort(t.points_.begin(), t.points_.end());
    t.buildLut();
    return t;
}

ToneMapper ToneMapper::log(float lo, float hi) {
    ToneMapper t(Mode::Log);
    t.lo_ = std::max(lo, 1e-9f);
    t.hi_ = std::max(hi, t.lo_ * 1.0001f);
    return t;
}

void ToneMapper::buildLut() {
    // 곡선 사이는 직선 보간. 범위 밖은 끝점 값.
    lut_.resize(4096);
    size_t k = 0;
    for (size_t i = 0; i < lut_.size(); ++i) {
        const float x = static_cast<float>(i) / (lut_.size() - 1);
        while (k + 1 < points_.size() && points_[k + 1].first < x) ++k;
        if (points_.empty()) { lut_[i] = x; continue; }
        if (x <= points_.front().first) { lut_[i] = points_.front().second; continue; }
        if (k + 1 >= points_.size()) { lut_[i] = points_.back().second; continue; }
        const auto [x0, y0] = points_[k];
        const auto [x1, y1] = points_[k + 1];
        lut_[i] = y0 + (y1 - y0) * (x - x0) / std::max(x1 - x0, 1e-9f);
    }
}

float ToneMapper::map(float v) const {
    switch (mode_) {
        case Mode::Srgb:
            v = std::clamp(v, 0.0f, 1.0f);
            return v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
        case Mode::Curve: {
            v = std::clamp(v, 0.0f, 1.0f);
            return lut_[static_cast<size_t>(v * (lut_.size() - 1))];
        }
        case Mode::Log:
            v = std::clamp(v, lo_, hi_);
            return std::log(v / lo_) / std::log(hi_ / lo_);
    }
    return v;
}

void ToneMapper::apply(Image& img) const {
    float* p = img.data();
#pragma omp parallel for
    for (long i = 0; i < static_cast<long>(img.size()); ++i) p[i] = map(p[i]);
}

}  // namespace isp
