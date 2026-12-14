// image.hpp - 모든 ISP 단계가 주고받는 기본 영상 컨테이너
//
// 픽셀은 float로 저장하고, 채널은 한 픽셀 안에 연속으로 놓는다(interleaved: RGBRGB...).
// RAW(Bayer 모자이크, 흑백 IR)는 channels = 1, 디모자이크 이후 컬러는 channels = 3(R,G,B 순서).
// 값의 범위는 단계마다 다르다: RAW는 센서 DN, 블랙레벨 보정 이후는 0..1 선형값.
#pragma once

#include <cstddef>
#include <vector>

namespace isp {

class Image {
public:
    Image() = default;
    Image(int width, int height, int channels, float fill = 0.0f)
        : width_(width), height_(height), channels_(channels),
          data_(static_cast<size_t>(width) * height * channels, fill) {}

    int width() const { return width_; }
    int height() const { return height_; }
    int channels() const { return channels_; }
    size_t size() const { return data_.size(); }
    bool empty() const { return data_.empty(); }

    // (x, y) 위치의 c번째 채널. 경계 검사는 하지 않는다(속도 우선).
    float& at(int x, int y, int c = 0) { return data_[index(x, y, c)]; }
    float at(int x, int y, int c = 0) const { return data_[index(x, y, c)]; }

    // 경계 밖 좌표는 가장자리 값으로 고정(clamp)해서 읽는다. 필터 커널에서 사용.
    float atClamped(int x, int y, int c = 0) const {
        x = x < 0 ? 0 : (x >= width_ ? width_ - 1 : x);
        y = y < 0 ? 0 : (y >= height_ ? height_ - 1 : y);
        return data_[index(x, y, c)];
    }

    float* data() { return data_.data(); }
    const float* data() const { return data_.data(); }

private:
    size_t index(int x, int y, int c) const {
        return (static_cast<size_t>(y) * width_ + x) * channels_ + c;
    }

    int width_ = 0, height_ = 0, channels_ = 0;
    std::vector<float> data_;
};

}  // namespace isp
