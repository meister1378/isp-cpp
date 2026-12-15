#include "isp/white_balance.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace isp {

void WhiteBalancer::apply(Image& raw, const WbGains& gains) const {
    const float g[3] = {gains.r, gains.g, gains.b};
#pragma omp parallel for
    for (int y = 0; y < raw.height(); ++y)
        for (int x = 0; x < raw.width(); ++x)
            raw.at(x, y) *= g[static_cast<int>(pattern_.colorAt(x, y))];
}

namespace {

// 2x2 Bayer 타일 하나를 R, G(두 개 평균), B 한 점으로 묶은 반 해상도 색 평면.
// 통계용이라 디모자이크보다 단순하고 빠르다.
struct HalfPlanes {
    int w, h;
    std::vector<float> c[3];
    std::vector<uint8_t> saturated;  // 타일 안에 포화 화소가 있으면 1
};

HalfPlanes toHalfPlanes(const Image& raw, const BayerPattern& p, float sat) {
    HalfPlanes hp{raw.width() / 2, raw.height() / 2, {}, {}};
    for (auto& v : hp.c) v.assign(static_cast<size_t>(hp.w) * hp.h, 0.0f);
    hp.saturated.assign(static_cast<size_t>(hp.w) * hp.h, 0);
    for (int ty = 0; ty < hp.h; ++ty)
        for (int tx = 0; tx < hp.w; ++tx) {
            const size_t i = static_cast<size_t>(ty) * hp.w + tx;
            for (int k = 0; k < 4; ++k) {
                const int x = 2 * tx + (k & 1), y = 2 * ty + (k >> 1);
                const float v = raw.at(x, y);
                const int c = static_cast<int>(p.colorAt(x, y));
                hp.c[c][i] += (c == 1) ? 0.5f * v : v;
                if (v >= sat) hp.saturated[i] = 1;
            }
        }
    return hp;
}

}  // namespace

WbGains AwbEstimator::estimate(const Image& raw, Method method, float saturation) const {
    HalfPlanes hp = toHalfPlanes(raw, pattern_, saturation);
    const size_t n = hp.c[0].size();

    // 포화 화소 주변(반 해상도 기준 7타일)은 색이 틀어져 있으므로 통계에서 뺀다.
    std::vector<uint8_t> skip(n, 0);
    const int r = 7;
    for (int y = 0; y < hp.h; ++y)
        for (int x = 0; x < hp.w; ++x)
            if (hp.saturated[static_cast<size_t>(y) * hp.w + x])
                for (int dy = -r; dy <= r; ++dy)
                    for (int dx = -r; dx <= r; ++dx) {
                        const int xx = x + dx, yy = y + dy;
                        if (xx >= 0 && yy >= 0 && xx < hp.w && yy < hp.h) skip[static_cast<size_t>(yy) * hp.w + xx] = 1;
                    }

    double s[3] = {0, 0, 0};
    if (method == Method::GrayWorld) {
        for (size_t i = 0; i < n; ++i)
            if (!skip[i]) for (int c = 0; c < 3; ++c) s[c] += hp.c[c][i];
    } else if (method == Method::WhitePatch) {
        // 색마다 상위 1% 값(포화 제외)을 흰색의 기준으로 쓴다.
        for (int c = 0; c < 3; ++c) {
            std::vector<float> v;
            v.reserve(n);
            for (size_t i = 0; i < n; ++i) if (!skip[i]) v.push_back(hp.c[c][i]);
            if (v.empty()) return {};
            const size_t k = v.size() * 99 / 100;
            std::nth_element(v.begin(), v.begin() + k, v.end());
            s[c] = v[k];
        }
    } else {  // GrayEdge
        // 3x3 상자 필터로 노이즈를 줄인 뒤 중앙 차분 기울기의 크기를 합한다.
        auto smooth = [&](const std::vector<float>& src) {
            std::vector<float> dst(src.size());
            for (int y = 0; y < hp.h; ++y)
                for (int x = 0; x < hp.w; ++x) {
                    float a = 0;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            const int xx = std::clamp(x + dx, 0, hp.w - 1), yy = std::clamp(y + dy, 0, hp.h - 1);
                            a += src[static_cast<size_t>(yy) * hp.w + xx];
                        }
                    dst[static_cast<size_t>(y) * hp.w + x] = a / 9.0f;
                }
            return dst;
        };
        for (int c = 0; c < 3; ++c) {
            const std::vector<float> v = smooth(hp.c[c]);
            for (int y = 1; y < hp.h - 1; ++y)
                for (int x = 1; x < hp.w - 1; ++x) {
                    const size_t i = static_cast<size_t>(y) * hp.w + x;
                    if (skip[i]) continue;
                    const float gx = v[i + 1] - v[i - 1], gy = v[i + hp.w] - v[i - hp.w];
                    s[c] += std::sqrt(gx * gx + gy * gy);
                }
        }
    }
    if (s[0] <= 0 || s[2] <= 0) return {};
    return {static_cast<float>(s[1] / s[0]), 1.0f, static_cast<float>(s[1] / s[2])};
}

}  // namespace isp
