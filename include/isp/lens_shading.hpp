// lens_shading.hpp - 렌즈 셰이딩 보정 (LSC)
//
// 렌즈를 통과한 빛은 화면 가장자리로 갈수록 약해지고(비네팅), 색에 따라 정도가 달라 모서리 색도 틀어진다.
// 색별로 작은 격자(예: 16x12)의 게인 테이블을 두고, 화소 위치에 맞게 쌍선형 보간한 게인을 곱한다.
// 테이블은 흰 평면을 찍어 측정하거나 Raspberry Pi 튜닝 파일(rpi.alsc)에서 가져온다.
#pragma once

#include <vector>

#include "isp/bayer.hpp"
#include "isp/image.hpp"

namespace isp {

class LensShadingCorrector {
public:
    // gridW x gridH 격자, 각 색의 게인을 행 우선(row-major)으로. 비어 있는 색은 게인 1.
    LensShadingCorrector(const BayerPattern& pattern, int gridW, int gridH,
                         std::vector<float> gainR, std::vector<float> gainG, std::vector<float> gainB);

    void apply(Image& raw) const;

private:
    // 격자 좌표 (gx, gy)(실수)에서 쌍선형 보간한 게인
    float sample(const std::vector<float>& grid, float gx, float gy) const;

    BayerPattern pattern_;
    int gridW_, gridH_;
    std::vector<float> gain_[3];
};

}  // namespace isp
