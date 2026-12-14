// white_balance.hpp - 화이트밸런스 적용(WhiteBalancer)과 추정(AwbEstimator)
//
// 센서의 R/G/B 감도와 조명 색이 달라서, 흰 물체도 RAW에서는 같은 값이 나오지 않는다.
// 색별 게인을 곱해 흰색을 흰색으로 맞춘다. 관례대로 G 게인은 1로 두고 R, B만 조정한다.
//
// AwbEstimator(자동 화이트밸런스, 3A의 AWB)는 RAW 통계에서 게인을 추정한다.
//  - Gray World  : 장면 평균이 회색이라고 가정. 단순하지만 장면 색에 따라 틀린다.
//  - White Patch : 가장 밝은(포화 전) 영역이 흰색이라고 가정.
//  - Gray Edge   : 경계(기울기)의 평균이 회색이라고 가정. 노이즈와 포화 경계를 빼고 계산해야 한다.
// 실측 메모(Pi IMX219, 흰 천장 + 전등 장면): 흰 천장 채도 Gray World 4.1, Gray Edge 11.0,
// White Patch 11.8, Pi 내장 AWB 15.4 (낮을수록 정확).
#pragma once

#include "isp/bayer.hpp"
#include "isp/image.hpp"

namespace isp {

struct WbGains {
    float r = 1.0f, g = 1.0f, b = 1.0f;
};

class WhiteBalancer {
public:
    explicit WhiteBalancer(const BayerPattern& pattern) : pattern_(pattern) {}
    void apply(Image& raw, const WbGains& gains) const;

private:
    BayerPattern pattern_;
};

class AwbEstimator {
public:
    enum class Method { GrayWorld, WhitePatch, GrayEdge };

    explicit AwbEstimator(const BayerPattern& pattern) : pattern_(pattern) {}

    // saturation: 이 값 이상인 화소(포화)와 그 주변은 통계에서 뺀다(0..1 스케일).
    WbGains estimate(const Image& raw, Method method, float saturation = 0.95f) const;

private:
    BayerPattern pattern_;
};

}  // namespace isp
