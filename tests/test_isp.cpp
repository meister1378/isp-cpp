// test_isp.cpp - 합성 데이터로 각 ISP 단계의 기본 동작을 확인하는 테스트
// 외부 테스트 프레임워크 없이 CHECK 매크로만 쓴다. 실패하면 0이 아닌 값으로 끝난다.
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

#include "isp/auto_exposure.hpp"
#include "isp/black_level.hpp"
#include "isp/color.hpp"
#include "isp/defect_pixel.hpp"
#include "isp/demosaic.hpp"
#include "isp/hdr.hpp"
#include "isp/lens_distortion.hpp"
#include "isp/noise_reduction.hpp"
#include "isp/raw_io.hpp"
#include "isp/row_noise.hpp"
#include "isp/white_balance.hpp"

using namespace isp;

static int failures = 0;
#define CHECK(cond, msg)                                              \
    do {                                                              \
        if (!(cond)) { std::printf("FAIL  %s\n", msg); ++failures; } \
        else std::printf("ok    %s\n", msg);                          \
    } while (0)

// R, G, B 값이 일정한 장면을 주어진 Bayer 배열로 찍은 모자이크
static Image flatBayer(const BayerPattern& p, int w, int h, float r, float g, float b) {
    Image img(w, h, 1);
    const float v[3] = {r, g, b};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) img.at(x, y) = v[static_cast<int>(p.colorAt(x, y))];
    return img;
}

static void testRaw10() {
    // 4화소 [1023, 0, 512, 3] -> 상위 8비트 [255, 0, 128, 0], 하위 2비트 [3, 0, 0, 3]
    std::vector<uint8_t> bytes = {255, 0, 128, 0, static_cast<uint8_t>(3 | (0 << 2) | (0 << 4) | (3 << 6))};
    const Image img = RawReader::unpackRaw10(bytes, 4, 1, 5);
    CHECK(img.at(0, 0) == 1023 && img.at(1, 0) == 0 && img.at(2, 0) == 512 && img.at(3, 0) == 3, "RAW10 unpack");
}

static void testBlackLevel() {
    Image img(2, 1, 1);
    img.at(0, 0) = 64;
    img.at(1, 0) = 1023;
    BlackLevelCorrector(64, 1023).apply(img);
    CHECK(img.at(0, 0) == 0.0f && std::fabs(img.at(1, 0) - 1.0f) < 1e-6f, "black level maps [64,1023] to [0,1]");
}

static void testDefectPixel() {
    const BayerPattern p("RGGB");
    Image img = flatBayer(p, 16, 16, 0.2f, 0.4f, 0.3f);
    img.at(8, 8) = 1.0f;  // R 위치의 hot pixel
    DefectPixelCorrector dpc(p);
    dpc.setDynamicThreshold(0.1f);
    const int fixed = dpc.apply(img);
    CHECK(fixed == 1 && std::fabs(img.at(8, 8) - 0.2f) < 1e-6f, "dynamic DPC fixes exactly the injected hot pixel");
}

static void testDemosaicFlat() {
    const BayerPattern p("BGGR");
    const Image raw = flatBayer(p, 32, 32, 0.25f, 0.5f, 0.75f);
    for (auto m : {Demosaicer::Method::Bilinear, Demosaicer::Method::MalvarHeCutler}) {
        const Image rgb = Demosaicer(p, m).apply(raw);
        float err = 0;
        for (int y = 4; y < 28; ++y)
            for (int x = 4; x < 28; ++x)
                err = std::max({err, std::fabs(rgb.at(x, y, 0) - 0.25f), std::fabs(rgb.at(x, y, 1) - 0.5f),
                                std::fabs(rgb.at(x, y, 2) - 0.75f)});
        CHECK(err < 1e-5f, m == Demosaicer::Method::Bilinear ? "bilinear demosaic of a flat colour"
                                                              : "Malvar-He-Cutler demosaic of a flat colour");
    }
}

static void testAwb() {
    // 회색 장면을 R 0.5배, B 0.7배 감도 센서로 찍었다 -> 게인 2.0, 1.43이 나와야 한다
    const BayerPattern p("RGGB");
    Image raw = flatBayer(p, 64, 64, 0.2f, 0.4f, 0.28f);
    const WbGains g = AwbEstimator(p).estimate(raw, AwbEstimator::Method::GrayWorld);
    CHECK(std::fabs(g.r - 2.0f) < 1e-3f && std::fabs(g.b - 0.4f / 0.28f) < 1e-3f, "gray-world AWB recovers sensor gains");
}

static void testHdr() {
    // 밝기가 0..4로 퍼진 장면을 노출 1과 4로 찍음(긴 노출은 1에서 포화). 짧은 노출은 실제로 0.9배만 노출됐다(깜빡임 흉내).
    const int w = 256, h = 64;
    Image shortExp(w, h, 1), longExp(w, h, 1);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float radiance = 0.02f + 4.0f * x / w;           // 긴 노출 기준 밝기
            longExp.at(x, y) = std::min(radiance, 1.0f);
            shortExp.at(x, y) = std::min(radiance * 0.25f * 0.9f, 1.0f);
        }
    HdrMerger merger(0.97f, 0.004f, true);
    const Image m = merger.merge({{shortExp, 1000}, {longExp, 4000}});
    const float measured = merger.lastScales()[0];                   // 짧은 노출의 배율(기대값 4/0.9)
    float err = 0;
    for (int x = 0; x < w; ++x) err = std::max(err, std::fabs(m.at(x, 10) - (0.02f + 4.0f * x / w)) / (0.02f + 4.0f * x / w));
    CHECK(std::fabs(measured - 4.0f / 0.9f) < 0.01f, "HDR measures the real exposure ratio");
    CHECK(err < 0.01f, "HDR merge recovers radiance beyond the long exposure's clipping");
}

static void testAutoExposure() {
    // 가상 센서: 평균 밝기 = 장면 밝기 x 노출 x 게인
    AutoExposure::Params prm;
    prm.target = 0.18f;
    prm.flickerHz = 0;
    AutoExposure ae(prm);
    ExposureSetting s{100, 1};
    const float scene = 1.0f / 30000;   // 노출 5400us에서 목표 도달
    int steps = 0;
    for (; steps < 10; ++steps) {
        Image raw(64, 64, 1, std::min(scene * s.exposureUs * s.gain, 1.0f));
        const auto next = ae.update(raw, s);
        if (!next) break;
        s = *next;
    }
    CHECK(steps <= 2 && std::fabs(scene * s.exposureUs * s.gain - 0.18f) < 0.01f, "AE reaches the target in <= 2 steps");
}

static void testTemporalNr() {
    std::mt19937 rng(1);
    std::normal_distribution<float> noise(0.0f, 0.02f);
    TemporalDenoiser nr(0.25f, 0.05f, false);
    Image out;
    double var = 0;
    for (int k = 0; k < 30; ++k) {
        Image f(64, 64, 1);
        for (size_t i = 0; i < f.size(); ++i) f.data()[i] = 0.5f + noise(rng);
        out = nr.process(f);
    }
    for (size_t i = 0; i < out.size(); ++i) var += (out.data()[i] - 0.5) * (out.data()[i] - 0.5);
    const double sd = std::sqrt(var / out.size());
    CHECK(sd < 0.02 * 0.5, "3D NR reduces static noise by more than half");

    Image step(64, 64, 1, 0.9f);   // 갑자기 장면이 바뀌면(움직임) 이전 값을 섞지 않아야 한다
    const Image moved = nr.process(step);
    CHECK(std::fabs(moved.at(32, 32) - 0.9f) < 1e-4f, "3D NR passes motion through without ghosting");
}

static void testDistortionIdentity() {
    Image img(40, 30, 1);
    for (size_t i = 0; i < img.size(); ++i) img.data()[i] = static_cast<float>(i % 7);
    const LensDistortionCorrector ldc({30, 30, 20, 15}, 40, 30);   // 왜곡 계수 0
    const Image out = ldc.apply(img);
    CHECK(std::fabs(out.at(10, 10) - img.at(10, 10)) < 1e-4f, "distortion correction with zero coefficients is identity");
}

static void testRowNoise() {
    // 세로 그라데이션 장면 + 행마다 고정된 오프셋. 측정한 프로파일로 빼면 줄무늬가 사라져야 한다.
    std::mt19937 rng(2);
    std::uniform_real_distribution<float> u(-0.02f, 0.02f);
    std::vector<float> stripes(48);
    for (auto& v : stripes) v = u(rng);
    std::vector<Image> frames;
    for (int k = 0; k < 4; ++k) {
        Image f(64, 48, 1);
        for (int y = 0; y < 48; ++y)
            for (int x = 0; x < 64; ++x) f.at(x, y) = 0.3f + 0.004f * y + stripes[y];
        frames.push_back(f);
    }
    const auto profile = RowNoiseCorrector::calibrate(frames, 7);
    Image f = frames[0];
    RowNoiseCorrector(profile).apply(f);
    float worst = 0;   // 보정 후 행 간 계단(그라데이션 기울기 0.004 제외)
    for (int y = 10; y < 38; ++y) worst = std::max(worst, std::fabs(f.at(5, y + 1) - f.at(5, y) - 0.004f));
    CHECK(worst < 0.006f, "row-noise profile removes fixed row stripes");
}

static void testTone() {
    const ToneMapper t = ToneMapper::srgb();
    CHECK(t.map(0) == 0 && std::fabs(t.map(1) - 1) < 1e-6f && std::fabs(t.map(0.18f) - 0.4613f) < 1e-3f, "sRGB tone curve");
}

int main() {
    testRaw10();
    testBlackLevel();
    testDefectPixel();
    testDemosaicFlat();
    testAwb();
    testHdr();
    testAutoExposure();
    testTemporalNr();
    testDistortionIdentity();
    testRowNoise();
    testTone();
    std::printf(failures ? "\n%d test(s) failed\n" : "\nall tests passed\n", failures);
    return failures ? 1 : 0;
}
