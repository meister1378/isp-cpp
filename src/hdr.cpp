#include "isp/hdr.hpp"

#include <algorithm>
#include <stdexcept>

namespace isp {

namespace {

// 두 노출 모두 정상 범위인 화소들에서 hi/lo 밝기 비율의 중앙값
float measuredRatio(const Image& lo, const Image& hi, float sat, float floor) {
    std::vector<float> r;
    r.reserve(lo.size() / 4);
    for (size_t i = 0; i < lo.size(); ++i) {
        const float a = lo.data()[i], b = hi.data()[i];
        if (a > 10 * floor && b > 10 * floor && a < sat && b < sat) r.push_back(b / a);
    }
    if (r.size() < 200) return -1.0f;  // 겹치는 화소가 너무 적으면 측정하지 않는다
    std::nth_element(r.begin(), r.begin() + r.size() / 2, r.end());
    return r[r.size() / 2];
}

}  // namespace

Image HdrMerger::merge(std::vector<Frame> frames) const {
    if (frames.empty()) throw std::invalid_argument("HdrMerger: no frames");
    std::sort(frames.begin(), frames.end(), [](const Frame& a, const Frame& b) { return a.exposureUs < b.exposureUs; });
    const size_t n = frames.size();

    // 1) 노출별 배율 s[k]: frame_k * s[k] = 가장 긴 노출 기준 밝기
    scales_.assign(n, 1.0f);
    for (size_t k = n - 1; k-- > 0;) {
        float ratio = frames[k + 1].exposureUs / frames[k].exposureUs;   // 설정값 기준
        if (measureRatios_) {
            const float m = measuredRatio(frames[k].raw, frames[k + 1].raw, saturation_, noiseFloor_);
            if (m > 0) ratio = m;
        }
        scales_[k] = scales_[k + 1] * ratio;
    }

    // 2) 화소별 가중 평균. 가중치 = 1/s (긴 노출일수록 큼), 포화/바닥 노이즈 노출은 제외.
    const Image& ref = frames.back().raw;
    Image out(ref.width(), ref.height(), ref.channels());
#pragma omp parallel for
    for (long i = 0; i < static_cast<long>(ref.size()); ++i) {
        float num = 0, den = 0;
        for (size_t k = 0; k < n; ++k) {
            const float v = frames[k].raw.data()[i];
            const bool longest = (k == n - 1);
            if (v >= saturation_ || (v <= noiseFloor_ && !longest)) continue;
            const float w = 1.0f / scales_[k];
            num += w * v * scales_[k];
            den += w;
        }
        // 모든 노출이 포화: 가장 짧은 노출 값을 그대로 쓴다(그 이상은 복원 불가).
        out.data()[i] = den > 0 ? num / den : frames[0].raw.data()[i] * scales_[0];
    }
    return out;
}

}  // namespace isp
