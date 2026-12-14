// defect_pixel.hpp - 불량 화소 보정 (DPC: Defect Pixel Correction)
//
// 두 가지 방식을 제공한다.
//  1) 정적(static) 지도: 미리 측정한 불량 화소 좌표 목록. 렌즈를 가리고 찍은 dark frame 등에서 얻는다.
//  2) 동적(dynamic) 검출: 화소가 같은 색 이웃 8개의 최댓값보다 threshold 이상 크거나
//     최솟값보다 threshold 이상 작으면 불량으로 보고 이웃의 중앙값으로 바꾼다.
// 같은 색 이웃은 Bayer에서는 2화소 간격, 흑백 센서에서는 1화소 간격이다.
//
// 실측 메모: Gemini 335 IR은 공장 보정이 되어 있어 동적 검출이 진짜 불량을 거의 잡지 못하고
// 장면의 작은 밝은 점을 지웠다. 그런 센서에는 정적 지도만 쓰는 것이 낫다.
#pragma once

#include <utility>
#include <vector>

#include "isp/bayer.hpp"
#include "isp/image.hpp"

namespace isp {

class DefectPixelCorrector {
public:
    explicit DefectPixelCorrector(const BayerPattern& pattern) : step_(pattern.isMono() ? 1 : 2) {}

    // 정적 불량 화소 목록 (x, y)
    void setStaticMap(std::vector<std::pair<int, int>> pixels) { staticMap_ = std::move(pixels); }

    // 동적 검출 임계값(0..1 스케일). 0 이하이면 동적 검출을 끈다.
    void setDynamicThreshold(float t) { dynamicThreshold_ = t; }

    // 보정한 화소 수를 돌려준다.
    int apply(Image& raw) const;

private:
    float medianOfNeighbours(const Image& raw, int x, int y) const;

    int step_;
    float dynamicThreshold_ = 0.0f;
    std::vector<std::pair<int, int>> staticMap_;
};

}  // namespace isp
