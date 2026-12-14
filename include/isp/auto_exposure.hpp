// auto_exposure.hpp - 자동 노출 제어 (3A의 AE)
//
// 매 프레임: (1) 블랙레벨 보정된 RAW의 평균 밝기와 포화 비율을 재고,
//            (2) 그 프레임의 *실제* 노출·게인(센서 메타데이터)으로 나눠 장면 밝기를 구한 뒤,
//            (3) 목표 밝기가 되는 노출x게인을 바로 계산한다.
// 실제 적용값을 쓰기 때문에 센서의 제어 지연(1~3프레임)을 몰라도 진동하지 않는다.
// 노출을 먼저 늘리고(노이즈가 적다) 최대 노출에서 모자라면 게인을 올린다.
// 깜빡임 방지: 노출이 조명 깜빡임 주기(60 Hz 전원이면 1/120 s)보다 길면 그 배수로 맞춘다.
// 하이라이트 보호: 포화 비율이 허용치(maxClipFraction)를 넘으면 목표와 무관하게 노출을 줄인다.
// 실측: Pi IMX219 수렴 8프레임(Pi 내장 AE 17~18), Gemini IR 12프레임(카메라 내장 AE 35).
#pragma once

#include <optional>

#include "isp/image.hpp"

namespace isp {

struct ExposureSetting {
    float exposureUs;
    float gain;
};

class AutoExposure {
public:
    struct Params {
        float target = 0.18f;           // 목표 평균 밝기(0..1)
        float minExposureUs = 20;
        float maxExposureUs = 33000;    // 보통 프레임 시간이 상한
        float minGain = 1.0f, maxGain = 8.0f;
        float deadBand = 0.05f;         // 목표와의 차이가 이 비율 이하면 그대로 둔다(노이즈 추종 방지)
        float maxClipFraction = 0.05f;  // 이 비율 이상 포화되면 노출을 줄인다
        float flickerHz = 120.0f;       // 0이면 깜빡임 방지 끔
        float damping = 1.0f;           // 1 = 한 번에 목표로, 작을수록 천천히
    };

    explicit AutoExposure(const Params& p) : p_(p) {}

    // raw: 블랙레벨 보정된 0..1 RAW, current: 그 프레임에 실제로 적용된 노출·게인.
    // 바꿀 필요가 없으면 std::nullopt.
    std::optional<ExposureSetting> update(const Image& raw, const ExposureSetting& current) const;

private:
    Params p_;
};

}  // namespace isp
