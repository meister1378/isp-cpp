// pipeline.hpp - 설정에 따라 ISP 단계들을 순서대로 묶는 클래스
//
// 입력 센서에 따라 두 갈래(branch)로 나뉜다. 설정의 bayer 값으로 정해진다.
//
//   공통 RAW 단계 (prepareRaw)
//     블랙레벨 -> 행 노이즈 -> 불량 화소 -> 렌즈 셰이딩
//   (선택) 여러 프레임: 3D NR 또는 HDR 합성은 여기서 앱이 직접 수행
//
//   RGB 갈래 (bayer = RGGB/BGGR/GRBG/GBRG, 예: Raspberry Pi IMX219)
//     화이트밸런스(고정/AWB) -> 하이라이트 처리 -> 디모자이크 -> 색 보정(CCM) -> [공통 마무리]
//   IR 갈래 (bayer = MONO, 예: Orbbec Gemini 335 IR)
//     색 단계 없음, 1채널 그대로 -> [공통 마무리]
//
//   공통 마무리
//     디지털 게인 -> 2D NR -> 톤 매핑 -> 선명화 -> 대비 개선 -> 렌즈 왜곡 보정
//
// 단계별 처리 시간(ms)을 기록하고, 원하면 단계마다 중간 영상을 파일로 남긴다(setDumpDir).
#pragma once

#include <map>
#include <memory>
#include <string>

#include "isp/bayer.hpp"
#include "isp/black_level.hpp"
#include "isp/color.hpp"
#include "isp/config.hpp"
#include "isp/defect_pixel.hpp"
#include "isp/demosaic.hpp"
#include "isp/lens_distortion.hpp"
#include "isp/lens_shading.hpp"
#include "isp/noise_reduction.hpp"
#include "isp/row_noise.hpp"
#include "isp/sharpen.hpp"
#include "isp/white_balance.hpp"

namespace isp {

class Pipeline {
public:
    enum class Branch { Rgb, Ir };

    explicit Pipeline(const Config& cfg);

    Branch branch() const { return pattern_.isMono() ? Branch::Ir : Branch::Rgb; }
    const char* branchName() const { return branch() == Branch::Rgb ? "RGB (Bayer)" : "IR (mono)"; }

    // 센서 DN -> 블랙레벨/행 노이즈/불량 화소/렌즈 셰이딩이 끝난 0..1 선형 RAW
    Image prepareRaw(Image dn);

    // 블랙레벨만 보정한 0..1 RAW (행 노이즈 프로파일 측정용)
    Image blackLevelOnly(Image dn) { blc_.apply(dn); return dn; }

    // 선형 RAW -> 표시용 영상(0..1). RGB 갈래는 3채널, IR 갈래는 1채널.
    // hdr=true면 1을 넘는 값(HDR 합성 결과)을 로그 톤으로 압축한다. whiteLevel은 RAW의 포화 밝기
    // (일반 프레임 1, HDR은 HdrMerger::whiteLevel())로, RGB의 포화 영역을 흰색으로 처리하는 데 쓴다.
    Image develop(Image raw, bool hdr = false, float whiteLevel = 1.0f);

    Image process(Image dn) { return develop(prepareRaw(std::move(dn))); }

    // 설정 파일의 raw.* 항목대로 RAW 파일을 읽는다.
    Image loadRaw(const std::string& path) const;

    // 단계마다 중간 영상을 dir/NN_단계.pgm|ppm 으로 저장한다(빈 문자열이면 끔).
    // 선형 단계는 보기 좋게 밝기를 맞추고 sRGB 감마를 씌워 저장한다(데이터 자체는 바꾸지 않음).
    void setDumpDir(const std::string& dir) { dumpDir_ = dir; dumpIndex_ = 0; previewGain_ = 0; }
    void dumpStage(const std::string& name, const Image& img, bool linear = true);

    const std::map<std::string, double>& timings() const { return timings_; }
    const WbGains& lastWbGains() const { return lastGains_; }
    const BayerPattern& pattern() const { return pattern_; }

private:
    Image developRgb(Image raw, float whiteLevel);   // WB -> 하이라이트 -> 디모자이크 -> CCM
    Image finish(Image img, bool hdr);               // 공통 마무리
    void applyDigitalGain(Image& img);
    void applyHdrTone(Image& img) const;
    template <class F> void timed(const std::string& name, F&& f);

    const Config cfg_;
    BayerPattern pattern_;
    BlackLevelCorrector blc_;
    std::unique_ptr<RowNoiseCorrector> rowNoise_;
    DefectPixelCorrector dpc_;
    std::unique_ptr<LensShadingCorrector> lsc_;
    WhiteBalancer wb_;
    AwbEstimator awb_;
    Demosaicer demosaic_;
    std::unique_ptr<ColorCorrector> ccm_;
    std::unique_ptr<BilateralDenoiser> nr2d_;
    ToneMapper tone_;
    std::unique_ptr<Sharpener> sharpen_;
    std::unique_ptr<ContrastEnhancer> contrast_;
    std::unique_ptr<LensDistortionCorrector> distortion_;

    WbGains lastGains_;
    std::map<std::string, double> timings_;
    std::string dumpDir_;
    int dumpIndex_ = 0;
    float previewGain_ = 0;   // 중간 영상 저장용 밝기 배율(첫 선형 단계에서 정함)
};

}  // namespace isp
