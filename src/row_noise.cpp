#include "isp/row_noise.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace isp {

namespace {

// 한 프레임의 행별 오프셋: (원본 - 세로 상자 평균)의 행별 중앙값
std::vector<float> rowProfile(const Image& f, int radius) {
    const int w = f.width(), h = f.height();
    std::vector<float> residual(static_cast<size_t>(w) * h);
    for (int x = 0; x < w; ++x) {
        std::vector<double> acc(h + 1, 0.0);
        for (int y = 0; y < h; ++y) acc[y + 1] = acc[y] + f.at(x, y);
        for (int y = 0; y < h; ++y) {
            const int a = std::max(0, y - radius), b = std::min(h - 1, y + radius);
            residual[static_cast<size_t>(y) * w + x] = f.at(x, y) - static_cast<float>((acc[b + 1] - acc[a]) / (b - a + 1));
        }
    }
    std::vector<float> prof(h);
    for (int y = 0; y < h; ++y) {
        auto first = residual.begin() + static_cast<long>(y) * w;
        std::nth_element(first, first + w / 2, first + w);
        prof[y] = *(first + w / 2);
    }
    return prof;
}

}  // namespace

std::vector<float> RowNoiseCorrector::calibrate(const std::vector<Image>& frames, int verticalRadius) {
    if (frames.empty()) throw std::invalid_argument("RowNoiseCorrector::calibrate: no frames");
    std::vector<std::vector<float>> profiles;
    for (const auto& f : frames) profiles.push_back(rowProfile(f, verticalRadius));
    const size_t h = profiles[0].size();
    std::vector<float> out(h);
    std::vector<float> v(profiles.size());
    for (size_t y = 0; y < h; ++y) {                // 프레임 간 중앙값
        for (size_t k = 0; k < profiles.size(); ++k) v[k] = profiles[k][y];
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
        out[y] = v[v.size() / 2];
    }
    return out;
}

std::vector<float> RowNoiseCorrector::loadProfile(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open row profile " + path);
    std::vector<float> v;
    for (float x; f >> x;) v.push_back(x);
    return v;
}

void RowNoiseCorrector::saveProfile(const std::string& path, const std::vector<float>& offsets) {
    std::ofstream f(path);
    if (!f) throw std::runtime_error("cannot write " + path);
    for (float v : offsets) f << v << '\n';
}

void RowNoiseCorrector::apply(Image& raw) const {
    if (static_cast<int>(offsets_.size()) != raw.height())
        throw std::runtime_error("row profile length does not match the image height");
#pragma omp parallel for
    for (int y = 0; y < raw.height(); ++y)
        for (int x = 0; x < raw.width(); ++x)
            for (int c = 0; c < raw.channels(); ++c) raw.at(x, y, c) = std::max(0.0f, raw.at(x, y, c) - offsets_[y]);
}

}  // namespace isp
