// sharpen.hpp - 선명화(언샤프 마스크)와 지역 대비 개선
//
// Sharpener     : out = in + amount * (in - blur(in)). 경계의 밝기 차이를 키운다.
//                 노이즈 제거로 줄어든 선명도를 되살리는 용도(실측: 디테일 62 -> 87, Pi ISP = 100).
// ContrastEnhancer: 큰 반경의 흐림을 기준으로 지역 대비를 키운다(로컬 톤 개선).
//                 어두운 영역의 구조가 잘 보이지만 노이즈도 같이 커진다.
#pragma once

#include "isp/image.hpp"

namespace isp {

class Sharpener {
public:
    Sharpener(float amount, int radius = 2) : amount_(amount), radius_(radius) {}
    void apply(Image& img) const;

private:
    float amount_;
    int radius_;
};

class ContrastEnhancer {
public:
    ContrastEnhancer(float strength, int radius = 32) : strength_(strength), radius_(radius) {}
    void apply(Image& img) const;

private:
    float strength_;
    int radius_;
};

// 정사각형 상자 평균(누적합 사용, 반경과 무관하게 O(N)). 두 클래스가 공유한다.
Image boxBlur(const Image& src, int radius);

}  // namespace isp
