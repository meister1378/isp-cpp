// noise_reduction.hpp - 노이즈 제거: 2D(공간) BilateralDenoiser, 3D(시간) TemporalDenoiser
//
// BilateralDenoiser (2D NR)
//   이웃 화소를 거리와 밝기 차이로 가중 평균한다. 밝기 차이가 큰 경계는 섞이지 않아 보존된다.
//   한 장만으로 동작하지만, 세게 걸면 질감도 함께 뭉개진다(실측: 노이즈 -50%, 디테일 88).
//
// TemporalDenoiser (3D NR)
//   직전 출력과 현재 프레임을 재귀적으로 섞는다: out = a*cur + (1-a)*prev.
//   정지 영역에서는 여러 프레임 평균 효과로 노이즈가 줄고(a=0.25면 이론상 std 약 38%) 디테일은 그대로다.
//   움직이는 화소까지 섞으면 잔상이 남으므로, 변화가 motionThreshold보다 크면 현재 값을 그대로 쓴다.
//   조명 깜빡임(50/60 Hz 전등)이 있으면 화면 전체 밝기가 프레임마다 달라지므로, 비교 전에
//   직전 출력의 밝기를 현재 프레임에 맞춘다(flickerCompensation).
//   실측(Gemini IR, 사람 움직임 + 전등 깜빡임): 움직임 판정 없음 잔상 11.3 DN -> 판정 + 깜빡임 보정 0.4 DN.
//   RAW(Bayer) 단계와 RGB 단계 모두에 쓸 수 있다(채널 수와 무관).
#pragma once

#include "isp/image.hpp"

namespace isp {

class BilateralDenoiser {
public:
    // radius: 커널 반경(화소), sigmaSpace: 거리 가중 폭, sigmaRange: 밝기 차이 가중 폭(0..1 스케일)
    BilateralDenoiser(int radius, float sigmaSpace, float sigmaRange)
        : radius_(radius), sigmaSpace_(sigmaSpace), sigmaRange_(sigmaRange) {}
    Image apply(const Image& img) const;

private:
    int radius_;
    float sigmaSpace_, sigmaRange_;
};

class TemporalDenoiser {
public:
    // alpha: 현재 프레임 비중(작을수록 강함), motionThreshold: 움직임으로 볼 변화량(0..1 스케일)
    TemporalDenoiser(float alpha, float motionThreshold, bool flickerCompensation = true)
        : alpha_(alpha), threshold_(motionThreshold), flicker_(flickerCompensation) {}

    // 프레임을 순서대로 넣는다. 첫 프레임은 그대로 나온다.
    Image process(const Image& frame);
    void reset() { prev_ = Image(); }

private:
    float alpha_, threshold_;
    bool flicker_;
    Image prev_;
};

}  // namespace isp
