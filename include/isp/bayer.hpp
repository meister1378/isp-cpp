// bayer.hpp - Bayer 컬러필터 배열(CFA)의 배치 정보
//
// 센서는 화소마다 R, G, B 중 한 색만 측정한다. 2x2 타일이 반복되며, 그 순서를
// 왼쪽 위부터 읽은 이름(RGGB, BGGR, GRBG, GBRG)으로 표기한다.
#pragma once

#include <stdexcept>
#include <string>

namespace isp {

enum class Color { R = 0, G = 1, B = 2 };

class BayerPattern {
public:
    // "RGGB", "BGGR", "GRBG", "GBRG" 중 하나. 흑백 센서는 "MONO".
    explicit BayerPattern(const std::string& name = "RGGB") : name_(name) {
        if (name == "MONO") { mono_ = true; return; }
        if (name.size() != 4) throw std::invalid_argument("bad Bayer pattern: " + name);
        for (int i = 0; i < 4; ++i) {
            switch (name[i]) {
                case 'R': tile_[i] = Color::R; break;
                case 'G': tile_[i] = Color::G; break;
                case 'B': tile_[i] = Color::B; break;
                default: throw std::invalid_argument("bad Bayer pattern: " + name);
            }
        }
    }

    bool isMono() const { return mono_; }
    const std::string& name() const { return name_; }

    // (x, y) 화소가 측정하는 색
    Color colorAt(int x, int y) const { return tile_[((y & 1) << 1) | (x & 1)]; }

    // R 화소가 있는 행이 짝수 행(0)인지 홀수 행(1)인지. 디모자이크에서 G 위치의 R/B 방향 판단에 사용.
    int redRow() const { return (tile_[0] == Color::R || tile_[1] == Color::R) ? 0 : 1; }

private:
    std::string name_;
    bool mono_ = false;
    Color tile_[4] = {Color::R, Color::G, Color::G, Color::B};
};

}  // namespace isp
