// pipeline.hpp - 설정에 따라 ISP 단계들을 순서대로 묶는 클래스
//
// 처리 순서
//   [RAW 영역]  블랙레벨 -> 행 노이즈 -> 불량 화소 -> 렌즈 셰이딩   (prepareRaw)
//   (선택)      여러 프레임: 3D NR 또는 HDR 합성은 이 사이에서 앱이 직접 수행
//   [색 영역]   화이트밸런스(고정/AWB) -> 디모자이크 -> 색 보정 -> 2D NR
//               -> 톤 매핑 -> 선명화 -> 대비 개선 -> 렌즈 왜곡 보정    (develop)
// 단계별 처리 시간(ms)을 기록해 어느 단계가 병목인지 볼 수 있다.
#pragma once

#include <map>
#include <memory>
#include <string>

#include "isp/auto_exposure.hpp"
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
    explicit Pipeline(const Config& cfg);

    // 센서 DN -> 블랙레벨/행 노이즈/불량 화소/렌즈 셰이딩이 끝난 0..1 선형 RAW
    Image prepareRaw(Image dn);

    // 블랙레벨만 보정한 0..1 RAW (행 노이즈 프로파일 측정용)
    Image blackLevelOnly(Image dn) { blc_.apply(dn); return dn; }

    // 선형 RAW -> 표시용 RGB(0..1).
    // hdr=true면 1을 넘는 값(HDR 합성 결과)을 로그 톤으로 압축한다. whiteLevel은 RAW의 포화 밝기
    // (일반 프레임 1, HDR은 HdrMerger::whiteLevel())로, 포화 영역을 흰색으로 처리하는 데 쓴다.
    Image develop(Image raw, bool hdr = false, float whiteLevel = 1.0f);

    Image process(Image dn) { return develop(prepareRaw(std::move(dn))); }

    // 설정 파일의 raw.* 항목대로 RAW 파일을 읽는다.
    Image loadRaw(const std::string& path) const;

    const std::map<std::string, double>& timings() const { return timings_; }
    const WbGains& lastWbGains() const { return lastGains_; }
    const BayerPattern& pattern() const { return pattern_; }

private:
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
};

}  // namespace isp
