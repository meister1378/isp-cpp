#include "isp/pipeline.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <stdexcept>

#include "isp/raw_io.hpp"

namespace isp {

namespace {

Demosaicer::Method demosaicMethod(const std::string& s) {
    return s == "bilinear" ? Demosaicer::Method::Bilinear : Demosaicer::Method::MalvarHeCutler;
}

ToneMapper makeTone(const Config& cfg) {
    if (cfg.getString("tone", "srgb") == "curve") {
        const auto v = cfg.getFloats("tone.curve");
        std::vector<std::pair<float, float>> pts;
        for (size_t i = 0; i + 1 < v.size(); i += 2) pts.emplace_back(v[i], v[i + 1]);
        return ToneMapper::curve(pts);
    }
    return ToneMapper::srgb();
}

// "x y" 한 줄에 하나씩 적힌 불량 화소 목록
std::vector<std::pair<int, int>> loadPixelList(const std::string& path) {
    std::vector<std::pair<int, int>> v;
    if (path.empty()) return v;
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open defect list " + path);
    for (int x, y; f >> x >> y;) v.emplace_back(x, y);
    return v;
}

}  // namespace

Pipeline::Pipeline(const Config& cfg)
    : cfg_(cfg),
      pattern_(cfg.getString("bayer", "RGGB")),
      blc_(cfg.getFloat("black", 64), cfg.getFloat("white", 1023)),
      dpc_(pattern_),
      wb_(pattern_),
      awb_(pattern_),
      demosaic_(pattern_, demosaicMethod(cfg.getString("demosaic", "mhc"))),
      tone_(makeTone(cfg)) {
    if (cfg.has("rownoise.profile"))
        rowNoise_ = std::make_unique<RowNoiseCorrector>(RowNoiseCorrector::loadProfile(cfg.getString("rownoise.profile")));
    dpc_.setStaticMap(loadPixelList(cfg.getString("dpc.static")));
    dpc_.setDynamicThreshold(cfg.getFloat("dpc.threshold", 0.0f));

    if (cfg.has("lsc.grid")) {
        const auto g = cfg.getFloats("lsc.grid");
        lsc_ = std::make_unique<LensShadingCorrector>(pattern_, static_cast<int>(g[0]), static_cast<int>(g[1]),
                                                      cfg.getFloats("lsc.r"), cfg.getFloats("lsc.g"),
                                                      cfg.getFloats("lsc.b"));
    }
    if (cfg.has("ccm")) {
        const auto m = cfg.getFloats("ccm");
        if (m.size() != 9) throw std::invalid_argument("ccm needs 9 values");
        std::array<float, 9> a{};
        std::copy(m.begin(), m.end(), a.begin());
        ccm_ = std::make_unique<ColorCorrector>(a);
    }
    if (cfg.getInt("nr2d", 0))
        nr2d_ = std::make_unique<BilateralDenoiser>(cfg.getInt("nr2d.radius", 3), cfg.getFloat("nr2d.sigma_space", 2.0f),
                                                    cfg.getFloat("nr2d.sigma_range", 0.05f));
    if (cfg.getFloat("sharpen", 0) > 0) sharpen_ = std::make_unique<Sharpener>(cfg.getFloat("sharpen"));
    if (cfg.getFloat("contrast", 0) > 0) contrast_ = std::make_unique<ContrastEnhancer>(cfg.getFloat("contrast"));
    if (cfg.has("distortion")) {
        const auto d = cfg.getFloats("distortion");  // fx fy cx cy k1 k2 k3 p1 p2
        if (d.size() != 9) throw std::invalid_argument("distortion needs fx fy cx cy k1 k2 k3 p1 p2");
        const CameraIntrinsics cam{d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8]};
        distortion_ = std::make_unique<LensDistortionCorrector>(cam, cfg.getInt("raw.width"), cfg.getInt("raw.height"));
    }
}

template <class F>
void Pipeline::timed(const std::string& name, F&& f) {
    const auto t0 = std::chrono::steady_clock::now();
    f();
    timings_[name] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

Image Pipeline::loadRaw(const std::string& path) const {
    const auto bytes = RawReader::readFile(path);
    const int w = cfg_.getInt("raw.width"), h = cfg_.getInt("raw.height");
    if (cfg_.getString("raw.format", "raw10") == "raw16")
        return RawReader::unpackRaw16(bytes, w, h, cfg_.getInt("raw.shift", 0));
    return RawReader::unpackRaw10(bytes, w, h, cfg_.getInt("raw.stride", w * 5 / 4));
}

Image Pipeline::prepareRaw(Image dn) {
    timings_.clear();
    if (!dumpDir_.empty()) {   // 센서 값 그대로(블랙레벨 포함)를 0..1로만 나눠 저장
        Image v = dn;
        for (size_t i = 0; i < v.size(); ++i) v.data()[i] /= cfg_.getFloat("white", 1023);
        dumpStage("raw_input", v);
    }
    timed("black_level", [&] { blc_.apply(dn); });
    dumpStage("black_level", dn);
    if (rowNoise_) {
        timed("row_noise", [&] { rowNoise_->apply(dn); });
        dumpStage("row_noise", dn);
    }
    timed("defect_pixel", [&] { dpc_.apply(dn); });
    dumpStage("defect_pixel", dn);
    if (lsc_) {
        timed("lens_shading", [&] { lsc_->apply(dn); });
        dumpStage("lens_shading", dn);
    }
    return dn;
}

Image Pipeline::develop(Image raw, bool hdr, float whiteLevel) {
    // 갈래 분기: RGB는 색 단계를 거쳐 3채널이 되고, IR은 1채널 그대로 공통 마무리로 간다.
    Image img = (branch() == Branch::Rgb) ? developRgb(std::move(raw), whiteLevel) : std::move(raw);
    return finish(std::move(img), hdr);
}

Image Pipeline::developRgb(Image raw, float whiteLevel) {
    const std::string mode = cfg_.getString("wb.mode", "fixed");
    timed("white_balance", [&] {
        if (mode == "grayworld") lastGains_ = awb_.estimate(raw, AwbEstimator::Method::GrayWorld);
        else if (mode == "whitepatch") lastGains_ = awb_.estimate(raw, AwbEstimator::Method::WhitePatch);
        else if (mode == "grayedge") lastGains_ = awb_.estimate(raw, AwbEstimator::Method::GrayEdge);
        else {
            const auto g = cfg_.getFloats("wb.gains");
            if (g.size() == 3) lastGains_ = {g[0], g[1], g[2]};
        }
        wb_.apply(raw, lastGains_);
        // 하이라이트 처리: 포화 화소는 색마다 다른 게인을 받아 흰색이 분홍/자홍으로 틀어진다.
        // (가장 작은 게인 x 포화 밝기)에서 모든 채널을 자르면 포화 영역이 흰색으로 남는다.
        const float clip = std::min({lastGains_.r, lastGains_.g, lastGains_.b}) * whiteLevel;
        for (size_t i = 0; i < raw.size(); ++i) raw.data()[i] = std::min(raw.data()[i], clip);
    });
    dumpStage("white_balance", raw);
    Image rgb;
    timed("demosaic", [&] { rgb = demosaic_.apply(raw); });
    dumpStage("demosaic", rgb);
    if (ccm_) {
        timed("color_matrix", [&] { ccm_->apply(rgb); });
        dumpStage("color_matrix", rgb);
    }
    return rgb;
}

Image Pipeline::finish(Image img, bool hdr) {
    if (!hdr) timed("digital_gain", [&] { applyDigitalGain(img); });
    if (nr2d_) {
        timed("noise_2d", [&] { img = nr2d_->apply(img); });
        dumpStage("noise_2d", img);
    }
    timed("tone", [&] { if (hdr) applyHdrTone(img); else tone_.apply(img); });
    dumpStage(hdr ? "tone_hdr" : "tone", img, false);
    if (sharpen_) {
        timed("sharpen", [&] { sharpen_->apply(img); });
        dumpStage("sharpen", img, false);
    }
    if (contrast_) {
        timed("contrast", [&] { contrast_->apply(img); });
        dumpStage("contrast", img, false);
    }
    if (distortion_) {
        timed("distortion", [&] { img = distortion_->apply(img); });
        dumpStage("distortion", img, false);
    }
    return img;
}

void Pipeline::applyDigitalGain(Image& img) {
    // digital_gain = 1(기본) | 숫자 | auto. auto는 밝은 쪽 99% 지점이 0.9가 되게 맞춘다(어두운 IR 등).
    const std::string g = cfg_.getString("digital_gain", "1");
    float gain = 1.0f;
    if (g == "auto") {
        std::vector<float> v;
        for (size_t i = 0; i < img.size(); i += 7) v.push_back(img.data()[i]);
        std::nth_element(v.begin(), v.begin() + v.size() * 99 / 100, v.end());
        gain = std::max(1.0f, 0.9f / std::max(v[v.size() * 99 / 100], 1e-6f));
    } else {
        gain = std::stof(g);
    }
    if (gain == 1.0f) return;
    for (size_t i = 0; i < img.size(); ++i) img.data()[i] *= gain;
}

void Pipeline::applyHdrTone(Image& img) const {
    // HDR: 어두운 쪽 하위 1%와 밝은 쪽 상위 0.01% 사이를 로그로 압축. 화소 밝기 기준이라 색 비율은 유지된다.
    const int ch = img.channels();
    auto luma = [&](const float* p) { float s = 0; for (int c = 0; c < ch; ++c) s += p[c]; return s / ch; };
    std::vector<float> lum;
    for (size_t i = 0; i < img.size(); i += static_cast<size_t>(ch) * 8) lum.push_back(luma(img.data() + i));
    std::sort(lum.begin(), lum.end());
    const ToneMapper logTone = ToneMapper::log(std::max(lum[lum.size() / 100], 1e-6f), lum[lum.size() * 9999 / 10000]);
    for (size_t i = 0; i < img.size(); i += ch) {
        float* p = img.data() + i;
        const float l = std::max(luma(p), 1e-9f);
        const float k = logTone.map(l) / l;
        for (int c = 0; c < ch; ++c) p[c] = std::clamp(p[c] * k, 0.0f, 1.0f);
    }
}

void Pipeline::dumpStage(const std::string& name, const Image& img, bool linear) {
    if (dumpDir_.empty()) return;
    Image v = img;
    if (linear) {
        // 첫 선형 단계에서 밝기 배율을 정해 모든 단계에 같이 쓴다(단계 간 비교가 공정하도록).
        if (previewGain_ <= 0) {
            std::vector<float> s;
            for (size_t i = 0; i < v.size(); i += 7) s.push_back(v.data()[i]);
            std::nth_element(s.begin(), s.begin() + s.size() * 99 / 100, s.end());
            previewGain_ = std::max(1.0f, 0.9f / std::max(s[s.size() * 99 / 100], 1e-6f));
        }
        for (size_t i = 0; i < v.size(); ++i) v.data()[i] *= previewGain_;
        ToneMapper::srgb().apply(v);
    }
    char prefix[8];
    std::snprintf(prefix, sizeof(prefix), "%02d_", dumpIndex_++);
    ImageWriter::writeNetpbm(dumpDir_ + "/" + prefix + name + (v.channels() == 1 ? ".pgm" : ".ppm"), v);
}

}  // namespace isp
