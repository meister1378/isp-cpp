#include "isp/noise_reduction.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace isp {

Image BilateralDenoiser::apply(const Image& img) const {
    // 거리 가중치는 미리 계산해 둔다.
    const int r = radius_, d = 2 * r + 1;
    std::vector<float> wSpace(static_cast<size_t>(d) * d);
    for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx)
            wSpace[static_cast<size_t>(dy + r) * d + dx + r] =
                std::exp(-(dx * dx + dy * dy) / (2 * sigmaSpace_ * sigmaSpace_));
    const float invRange = -1.0f / (2 * sigmaRange_ * sigmaRange_);

    Image out(img.width(), img.height(), img.channels());
#pragma omp parallel for
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            for (int c = 0; c < img.channels(); ++c) {
                const float center = img.at(x, y, c);
                float sum = 0, wsum = 0;
                for (int dy = -r; dy <= r; ++dy)
                    for (int dx = -r; dx <= r; ++dx) {
                        const float v = img.atClamped(x + dx, y + dy, c);
                        const float diff = v - center;
                        const float w = wSpace[static_cast<size_t>(dy + r) * d + dx + r] * std::exp(diff * diff * invRange);
                        sum += w * v;
                        wsum += w;
                    }
                out.at(x, y, c) = sum / wsum;
            }
    return out;
}

namespace {

// 화면 밝기의 대표값. 표본 추출 중앙값이라 움직이는 물체에 덜 흔들린다.
float sampledMedian(const Image& img) {
    std::vector<float> v;
    v.reserve(img.size() / 16 + 1);
    for (size_t i = 0; i < img.size(); i += 16) v.push_back(img.data()[i]);
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    return v[v.size() / 2];
}

// 3x3 상자 평균(경계는 clamp). 움직임 판정을 노이즈에 덜 민감하게 만든다.
Image boxBlur3(const Image& src) {
    Image out(src.width(), src.height(), src.channels());
#pragma omp parallel for
    for (int y = 0; y < src.height(); ++y)
        for (int x = 0; x < src.width(); ++x)
            for (int c = 0; c < src.channels(); ++c) {
                float s = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) s += src.atClamped(x + dx, y + dy, c);
                out.at(x, y, c) = s / 9.0f;
            }
    return out;
}

}  // namespace

Image TemporalDenoiser::process(const Image& frame) {
    if (prev_.empty() || prev_.width() != frame.width() || prev_.height() != frame.height()) {
        prev_ = frame;
        return prev_;
    }
    // 1) 깜빡임 보정: 직전 출력 전체 밝기를 현재 프레임에 맞춘다.
    float gain = 1.0f;
    if (flicker_) {
        const float m = sampledMedian(prev_);
        if (m > 1e-6f) gain = sampledMedian(frame) / m;
    }
    // 2) 화소별 변화량(노이즈를 줄이려고 3x3 평균한 차이)으로 움직임을 판정한다.
    Image diff(frame.width(), frame.height(), frame.channels());
    for (size_t i = 0; i < frame.size(); ++i) diff.data()[i] = frame.data()[i] - gain * prev_.data()[i];
    const Image smoothDiff = boxBlur3(diff);

    // 3) 정지 화소는 alpha로 섞고, 움직인 화소는 현재 값을 쓴다.
    float* p = prev_.data();
    const float* f = frame.data();
    const float* sd = smoothDiff.data();
#pragma omp parallel for
    for (long i = 0; i < static_cast<long>(frame.size()); ++i) {
        const float a = std::fabs(sd[i]) > threshold_ ? 1.0f : alpha_;
        p[i] = a * f[i] + (1.0f - a) * gain * p[i];
    }
    return prev_;
}

}  // namespace isp
