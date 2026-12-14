// lens_distortion.hpp - 렌즈 왜곡 보정 (Brown-Conrady 모델)
//
// 광각 렌즈는 직선을 휘게 찍는다(술통형/실패형 왜곡). 카메라 내부 파라미터(fx, fy, cx, cy)와
// 왜곡 계수(방사형 k1, k2, k3 / 접선형 p1, p2)로, 보정된 영상의 각 화소가 원본 어디에서 왔는지 계산하고
// 그 위치를 쌍선형 보간으로 읽는다(remap). 좌표 맵은 생성자에서 한 번만 계산한다.
// 계수는 체커보드를 여러 각도로 찍어 보정(OpenCV calibrateCamera 등)해서 얻는다.
// 참고: Gemini 335의 IR은 카메라가 이미 보정한 영상을 내보내 계수가 0이다.
#pragma once

#include <vector>

#include "isp/image.hpp"

namespace isp {

struct CameraIntrinsics {
    float fx = 0, fy = 0, cx = 0, cy = 0;
    float k1 = 0, k2 = 0, k3 = 0, p1 = 0, p2 = 0;
};

class LensDistortionCorrector {
public:
    LensDistortionCorrector(const CameraIntrinsics& cam, int width, int height);
    Image apply(const Image& img) const;

private:
    int width_, height_;
    std::vector<float> mapX_, mapY_;  // 출력 화소 -> 원본 좌표
};

}  // namespace isp
