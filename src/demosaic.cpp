#include "isp/demosaic.hpp"

namespace isp {

Image Demosaicer::apply(const Image& raw) const {
    if (pattern_.isMono()) {
        Image out(raw.width(), raw.height(), 3);
        for (int y = 0; y < raw.height(); ++y)
            for (int x = 0; x < raw.width(); ++x)
                for (int c = 0; c < 3; ++c) out.at(x, y, c) = raw.at(x, y);
        return out;
    }
    return method_ == Method::Bilinear ? bilinear(raw) : malvar(raw);
}

Image Demosaicer::bilinear(const Image& raw) const {
    Image out(raw.width(), raw.height(), 3);
#pragma omp parallel for
    for (int y = 0; y < raw.height(); ++y)
        for (int x = 0; x < raw.width(); ++x) {
            // 3x3 이웃에서 색별로 합과 개수를 모아 평균한다. 자기 색은 측정값 그대로.
            float sum[3] = {0, 0, 0};
            int cnt[3] = {0, 0, 0};
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int c = static_cast<int>(pattern_.colorAt(x + dx + 2, y + dy + 2));  // +2: 음수 좌표 회피
                    sum[c] += raw.atClamped(x + dx, y + dy);
                    ++cnt[c];
                }
            const int own = static_cast<int>(pattern_.colorAt(x, y));
            for (int c = 0; c < 3; ++c)
                out.at(x, y, c) = (c == own) ? raw.at(x, y) : sum[c] / cnt[c];
        }
    return out;
}

// Malvar, He, Cutler, "High-quality linear interpolation for demosaicing of Bayer-patterned
// color images", ICASSP 2004. 커널 계수는 논문 Fig. 2 (모두 1/8 배).
Image Demosaicer::malvar(const Image& raw) const {
    // 5x5 커널을 (dx, dy, 가중치) 목록으로 표현한다. 0인 항은 생략.
    struct Tap { int dx, dy; float w; };
    static const Tap kGAtRB[] = {  // R 또는 B 위치에서 G
        {0, -2, -1}, {0, -1, 2}, {-2, 0, -1}, {-1, 0, 2}, {0, 0, 4}, {1, 0, 2}, {2, 0, -1}, {0, 1, 2}, {0, 2, -1}};
    static const Tap kRBAtGRow[] = {  // G 위치, 같은 행에 목표 색이 있을 때
        {0, -2, 0.5f}, {-1, -1, -1}, {1, -1, -1}, {-2, 0, -1}, {-1, 0, 4}, {0, 0, 5},
        {1, 0, 4}, {2, 0, -1}, {-1, 1, -1}, {1, 1, -1}, {0, 2, 0.5f}};
    static const Tap kRBAtGCol[] = {  // G 위치, 같은 열에 목표 색이 있을 때 (위 커널의 전치)
        {-2, 0, 0.5f}, {-1, -1, -1}, {-1, 1, -1}, {0, -2, -1}, {0, -1, 4}, {0, 0, 5},
        {0, 1, 4}, {0, 2, -1}, {1, -1, -1}, {1, 1, -1}, {2, 0, 0.5f}};
    static const Tap kRBAtBR[] = {  // B 위치에서 R, 또는 R 위치에서 B
        {0, -2, -1.5f}, {-1, -1, 2}, {1, -1, 2}, {-2, 0, -1.5f}, {0, 0, 6},
        {2, 0, -1.5f}, {-1, 1, 2}, {1, 1, 2}, {0, 2, -1.5f}};

    auto conv = [&raw](const Tap* taps, int n, int x, int y) {
        float s = 0;
        for (int i = 0; i < n; ++i) s += taps[i].w * raw.atClamped(x + taps[i].dx, y + taps[i].dy);
        return s * 0.125f;
    };
#define TAPS(k) k, static_cast<int>(sizeof(k) / sizeof(k[0]))

    const int redRow = pattern_.redRow();
    Image out(raw.width(), raw.height(), 3);
#pragma omp parallel for
    for (int y = 0; y < raw.height(); ++y) {
        const bool onRedRow = ((y & 1) == redRow);
        for (int x = 0; x < raw.width(); ++x) {
            const Color own = pattern_.colorAt(x, y);
            const float v = raw.at(x, y);
            float r, g, b;
            if (own == Color::G) {
                g = v;
                // R이 있는 행의 G는 R이 좌우에, B가 위아래에 있다. B 행은 반대.
                const float rowVal = conv(TAPS(kRBAtGRow), x, y), colVal = conv(TAPS(kRBAtGCol), x, y);
                r = onRedRow ? rowVal : colVal;
                b = onRedRow ? colVal : rowVal;
            } else {
                g = conv(TAPS(kGAtRB), x, y);
                const float other = conv(TAPS(kRBAtBR), x, y);
                r = (own == Color::R) ? v : other;
                b = (own == Color::B) ? v : other;
            }
            out.at(x, y, 0) = r;
            out.at(x, y, 1) = g;
            out.at(x, y, 2) = b;
        }
    }
#undef TAPS
    return out;
}

}  // namespace isp
