#include "isp/lens_distortion.hpp"

#include <cmath>

namespace isp {

LensDistortionCorrector::LensDistortionCorrector(const CameraIntrinsics& c, int width, int height)
    : width_(width), height_(height),
      mapX_(static_cast<size_t>(width) * height), mapY_(static_cast<size_t>(width) * height) {
    for (int v = 0; v < height; ++v)
        for (int u = 0; u < width; ++u) {
            // 보정된(이상적인) 화소 -> 정규화 좌표 -> 왜곡 모델 적용 -> 원본 화소 좌표
            const float x = (u - c.cx) / c.fx, y = (v - c.cy) / c.fy;
            const float r2 = x * x + y * y;
            const float radial = 1 + c.k1 * r2 + c.k2 * r2 * r2 + c.k3 * r2 * r2 * r2;
            const float xd = x * radial + 2 * c.p1 * x * y + c.p2 * (r2 + 2 * x * x);
            const float yd = y * radial + c.p1 * (r2 + 2 * y * y) + 2 * c.p2 * x * y;
            const size_t i = static_cast<size_t>(v) * width + u;
            mapX_[i] = xd * c.fx + c.cx;
            mapY_[i] = yd * c.fy + c.cy;
        }
}

Image LensDistortionCorrector::apply(const Image& img) const {
    Image out(width_, height_, img.channels());
#pragma omp parallel for
    for (int v = 0; v < height_; ++v)
        for (int u = 0; u < width_; ++u) {
            const size_t i = static_cast<size_t>(v) * width_ + u;
            const float sx = mapX_[i], sy = mapY_[i];
            const int x0 = static_cast<int>(std::floor(sx)), y0 = static_cast<int>(std::floor(sy));
            const float fx = sx - x0, fy = sy - y0;
            const bool inside = x0 >= 0 && y0 >= 0 && x0 + 1 < img.width() && y0 + 1 < img.height();
            for (int c = 0; c < img.channels(); ++c) {
                // 원본 밖에서 온 화소는 검게(0) 둔다.
                out.at(u, v, c) = inside
                    ? (img.at(x0, y0, c) * (1 - fx) + img.at(x0 + 1, y0, c) * fx) * (1 - fy) +
                      (img.at(x0, y0 + 1, c) * (1 - fx) + img.at(x0 + 1, y0 + 1, c) * fx) * fy
                    : 0.0f;
            }
        }
    return out;
}

}  // namespace isp
