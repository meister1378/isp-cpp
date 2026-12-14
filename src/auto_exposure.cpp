#include "isp/auto_exposure.hpp"

#include <algorithm>
#include <cmath>

namespace isp {

std::optional<ExposureSetting> AutoExposure::update(const Image& raw, const ExposureSetting& cur) const {
    // 측광: 4화소마다 하나씩 표본 추출(속도), 평균 밝기와 포화 비율
    double sum = 0;
    size_t n = 0, clipped = 0;
    for (size_t i = 0; i < raw.size(); i += 4) {
        const float v = raw.data()[i];
        sum += v;
        clipped += (v >= 0.98f);
        ++n;
    }
    const float mean = static_cast<float>(sum / std::max<size_t>(n, 1)) + 1e-5f;
    const float clipFraction = static_cast<float>(clipped) / std::max<size_t>(n, 1);

    float want = p_.target / mean;                                  // 필요한 밝기 배율
    if (clipFraction > p_.maxClipFraction) want = std::min(want, 0.6f);
    if (std::fabs(want - 1.0f) < p_.deadBand) return std::nullopt;

    // 필요한 총 노출량(노출 x 게인)을 노출 우선으로 나눈다.
    const float total = cur.exposureUs * cur.gain * std::pow(want, p_.damping);
    float exposure = std::clamp(total / p_.minGain, p_.minExposureUs, p_.maxExposureUs);
    if (p_.flickerHz > 0) {
        const float period = 1e6f / p_.flickerHz;
        if (exposure >= period) exposure = std::floor(exposure / period) * period;  // 깜빡임 주기의 배수
    }
    const float gain = std::clamp(total / exposure, p_.minGain, p_.maxGain);

    if (std::fabs(exposure - cur.exposureUs) < 1 && std::fabs(gain - cur.gain) < 1e-3f) return std::nullopt;
    return ExposureSetting{exposure, gain};
}

}  // namespace isp
