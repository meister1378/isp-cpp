// hdr.hpp - 다중 노출 HDR 합성 (RAW 선형 영역)
//
// 같은 장면을 노출만 바꿔 여러 장 찍고, 화소마다 "포화되지 않았고 노이즈에 묻히지 않은" 노출만 골라
// 단위 노출당 밝기(radiance)로 환산해 가중 평균한다. 긴 노출일수록 빛을 많이 모아 SNR이 높으므로
// 가중치를 크게 준다. 디모자이크 전 Bayer RAW(또는 흑백 RAW)에 적용하고, 결과는 나머지 ISP를 그대로 통과한다.
//
// 노출 배율 실측(measureRatios): 전등이 120 Hz로 깜빡이면 그 주기(8.3 ms)보다 짧은 노출은 설정값과 실제
// 밝기가 다르다(실측 0.31~2.1배). 이웃 노출 둘 다 정상인 화소들의 밝기 비율(중앙값)로 배율을 직접 구한다.
// 실측: Pi IMX219 동적 범위 64.4 -> 83.0 dB, Gemini IR 54.2 -> 87.9 dB.
#pragma once

#include <vector>

#include "isp/image.hpp"

namespace isp {

class HdrMerger {
public:
    struct Frame {
        Image raw;           // 블랙레벨 보정된 0..1 RAW
        float exposureUs;    // 설정한 노출 시간
    };

    // saturation: 포화로 볼 값, noiseFloor: 이 값 이하는 짧은 노출에서 버린다(가장 긴 노출은 항상 사용)
    HdrMerger(float saturation = 0.97f, float noiseFloor = 0.004f, bool measureRatios = true)
        : saturation_(saturation), noiseFloor_(noiseFloor), measureRatios_(measureRatios) {}

    // 결과 단위: 가장 긴 노출 기준의 0..1 스케일(1을 넘는 값 = 그 노출에서는 포화됐을 밝기)
    Image merge(std::vector<Frame> frames) const;

    // 마지막 merge에서 쓴 노출별 상대 배율(가장 긴 노출 = 1). 진단용.
    const std::vector<float>& lastScales() const { return scales_; }

    // 합성 결과에서 표현 가능한 최대 밝기(가장 짧은 노출의 포화값). 이보다 밝은 곳은 복원할 수 없다.
    float whiteLevel() const { return scales_.empty() ? 1.0f : saturation_ * scales_.front(); }

private:
    float saturation_, noiseFloor_;
    bool measureRatios_;
    mutable std::vector<float> scales_;
};

}  // namespace isp
