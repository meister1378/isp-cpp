// color.hpp - 색 보정 행렬(CCM)과 톤 매핑
//
// ColorCorrector: 센서 RGB를 표준 색공간(sRGB) RGB로 바꾸는 3x3 행렬. 화이트밸런스 이후 선형 공간에서 적용.
//                 행렬은 컬러체커로 측정하거나 Pi 메타데이터(ColourCorrectionMatrix)를 쓴다.
// ToneMapper    : 선형 0..1 값을 화면 표시용으로 압축한다.
//  - Srgb  : 표준 sRGB 감마
//  - Curve : (x, y) 점 목록을 잇는 곡선(Pi 튜닝 파일 rpi.contrast.gamma_curve 등)
//  - Log   : HDR 합성 결과처럼 범위가 아주 넓은 값을 로그로 압축(lo..hi를 0..1로)
#pragma once

#include <array>
#include <utility>
#include <vector>

#include "isp/image.hpp"

namespace isp {

class ColorCorrector {
public:
    // 행 우선 3x3: out_R = m[0]*R + m[1]*G + m[2]*B, ...
    explicit ColorCorrector(const std::array<float, 9>& m) : m_(m) {}
    void apply(Image& rgb) const;

private:
    std::array<float, 9> m_;
};

class ToneMapper {
public:
    enum class Mode { Srgb, Curve, Log };

    static ToneMapper srgb() { return ToneMapper(Mode::Srgb); }
    static ToneMapper curve(std::vector<std::pair<float, float>> points);
    static ToneMapper log(float lo, float hi);  // lo..hi(선형)를 로그 스케일로 0..1에 맞춘다

    // 모든 채널에 같은 곡선을 적용한다. 결과는 0..1.
    void apply(Image& img) const;
    float map(float v) const;

private:
    explicit ToneMapper(Mode m) : mode_(m) {}
    void buildLut();

    Mode mode_;
    std::vector<std::pair<float, float>> points_;
    float lo_ = 0, hi_ = 1;
    std::vector<float> lut_;  // Curve 모드: 0..1을 4096칸으로 나눈 미리 계산한 표
};

}  // namespace isp
