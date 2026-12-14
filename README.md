# isp-cpp

센서 RAW 데이터를 받아 사람이 볼 수 있는 영상으로 만드는 **ISP(Image Signal Processor)를 C++17로 직접 구현**한 라이브러리입니다.
단계마다 클래스 하나로 나눠 두어서, 단계를 하나씩 켜고 끄며 효과를 비교할 수 있습니다.

- 외부 의존성 없음(C++17 표준 라이브러리만). OpenMP가 있으면 멀티코어로 실행합니다.
- 실제 카메라 두 대로 검증했습니다.
  - Raspberry Pi Camera v2(IMX219): 컬러 Bayer RAW10
  - Orbbec Gemini 335: IR 10비트 RAW

## 처리 단계

```
RAW(DN) ─► 블랙레벨 ─► 행 노이즈 ─► 불량 화소 ─► 렌즈 셰이딩 ─┬─► (3D NR / HDR 합성)
                                                                 │
          ┌──────────────────────────────────────────────────────┘
          ▼
   화이트밸런스(고정/AWB) ─► 디모자이크 ─► 색 보정(CCM) ─► 2D NR ─► 톤 매핑 ─► 선명화 ─► 대비 ─► 렌즈 왜곡 보정 ─► RGB
```

| 단계 | 클래스 | 파일 | 하는 일 |
|---|---|---|---|
| RAW 읽기 | `RawReader` | `raw_io` | CSI-2 RAW10 packed, 16비트 RAW 읽기 |
| 블랙레벨 | `BlackLevelCorrector` | `black_level` | 센서 오프셋을 빼고 0..1로 정규화 |
| 행 노이즈 | `RowNoiseCorrector` | `row_noise` | 행마다 고정된 오프셋(가로 줄무늬) 측정과 제거 |
| 불량 화소 | `DefectPixelCorrector` | `defect_pixel` | 정적 지도와 동적 검출로 불량 화소를 이웃 중앙값으로 교체 |
| 렌즈 셰이딩 | `LensShadingCorrector` | `lens_shading` | 격자 게인 테이블로 주변부 어두움과 색 틀어짐 보정 |
| 화이트밸런스 | `WhiteBalancer`, `AwbEstimator` | `white_balance` | 색별 게인 적용, AWB(Gray World / White Patch / Gray Edge) |
| 디모자이크 | `Demosaicer` | `demosaic` | Bilinear, Malvar-He-Cutler |
| 색 보정·톤 | `ColorCorrector`, `ToneMapper` | `color` | 3x3 CCM, sRGB/곡선/로그 톤 |
| 노이즈 제거 | `BilateralDenoiser`, `TemporalDenoiser` | `noise_reduction` | 2D bilateral, 3D(움직임 감지 + 깜빡임 보정) |
| 선명화·대비 | `Sharpener`, `ContrastEnhancer` | `sharpen` | 언샤프 마스크, 지역 대비 개선 |
| HDR | `HdrMerger` | `hdr` | 다중 노출을 RAW 단계에서 합성(노출 배율 실측) |
| 렌즈 왜곡 | `LensDistortionCorrector` | `lens_distortion` | Brown-Conrady 모델 remap |
| 자동 노출 | `AutoExposure` | `auto_exposure` | 3A의 AE. 실제 노출 기준 제어, 깜빡임 방지, 하이라이트 보호 |
| 파이프라인 | `Pipeline`, `Config` | `pipeline`, `config` | 설정 파일대로 단계를 묶고 단계별 시간 측정 |

## 빌드

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/isp_tests          # 합성 데이터 단위 테스트 14개
```

## 사용법

```bash
# 한 장 처리
./build/isp_run -c configs/imx219_example.cfg -o out.ppm frame.raw

# 3D NR: 여러 프레임을 순서대로 넣고 마지막 결과를 저장
./build/isp_run -c configs/imx219_example.cfg -o out.ppm --temporal f0.raw f1.raw f2.raw ...

# HDR: 노출 시간(us)을 파일 순서대로
./build/isp_run -c configs/imx219_example.cfg -o out.ppm --hdr 4000,16000,64000,250000 e1.raw e2.raw e3.raw e4.raw

# 행 노이즈 프로파일 측정(짧은 노출 프레임 몇 장) -> 설정에 rownoise.profile 로 지정
./build/isp_run -c configs/gemini335_ir.cfg --calibrate-rows rows.txt c0.raw c1.raw ...
```

출력은 PPM(컬러)/PGM(흑백)입니다. 단계별 처리 시간과 화이트밸런스 게인도 함께 출력합니다.

라이브러리로 쓸 때는 다음과 같습니다.

```cpp
#include "isp/pipeline.hpp"

isp::Pipeline pipe(isp::Config::load("camera.cfg"));
isp::Image rgb = pipe.process(pipe.loadRaw("frame.raw"));   // 0..1 RGB
```

## 설정 파일

`key = value` 형식이고, `#`는 주석입니다. 예시는 `configs/`에 있습니다.

| 키 | 의미 |
|---|---|
| `raw.format`, `raw.width`, `raw.height`, `raw.stride`, `raw.shift` | 입력 형식(`raw10` / `raw16`) |
| `bayer` | `RGGB` `BGGR` `GRBG` `GBRG` `MONO` |
| `black`, `white` | 블랙레벨과 포화값(DN) |
| `rownoise.profile` | 행 노이즈 프로파일 파일 |
| `dpc.threshold`, `dpc.static` | 동적 검출 임계값(0..1, 0이면 끔), 정적 불량 화소 목록 파일(`x y` 줄 단위) |
| `lsc.grid`, `lsc.r/g/b` | 렌즈 셰이딩 격자 크기와 색별 게인 |
| `wb.mode`, `wb.gains` | `fixed` / `grayworld` / `whitepatch` / `grayedge`, 고정 게인 `r g b` |
| `demosaic` | `mhc`(기본) / `bilinear` |
| `ccm` | 3x3 행렬(행 우선 9개 값) |
| `tone`, `tone.curve` | `srgb` / `curve`(`x y` 점 목록) |
| `nr2d`, `nr2d.radius`, `nr2d.sigma_space`, `nr2d.sigma_range` | 2D NR |
| `nr3d.alpha`, `nr3d.threshold` | 3D NR(현재 프레임 비중, 움직임 판정값) |
| `sharpen`, `contrast` | 강도(0이면 끔) |
| `distortion` | `fx fy cx cy k1 k2 k3 p1 p2` |

### 도구 (`tools/`)

- `make_config.py`: Raspberry Pi 캡처 메타데이터와 libcamera 튜닝 파일로 설정 파일을 만듭니다. WB, CCM, 블랙레벨, 렌즈 셰이딩, 톤 곡선이 들어갑니다.
- `calibrate_distortion.py`: 체커보드 사진으로 `distortion = ...` 줄을 만듭니다(OpenCV 필요).

## 검증 결과

측정 환경은 ODROID-M2(RK3588S, 8코어), 입력 1640x1232입니다.

| 항목 | 결과 |
|---|---|
| Python 기준 구현과 일치도 | PSNR 50.8 dB, 평균 차이 0.04단계(8비트) |
| 처리 시간 | 한 장에 약 115 ms(Python 800 ms) |
| 노이즈(Pi, 게인 5.2배) | 디모자이크만 했을 때 SNR 36.7 dB → 3D NR 47.4 dB, 디테일 유지 |
| HDR(Pi, 4단계 노출) | 동적 범위 64.4 → 83.0 dB, 포화 2.34 → 0.16% |
| AWB(흰 천장 + 전등 장면) | 흰색의 채도 Gray World 4.1 / Pi 내장 AWB 15.4 |
| AE | 수렴 8프레임(Pi 내장 AE 17~18) |
| 행 노이즈(Gemini IR) | 가로 줄무늬 8.0 → 0.73 |
| 렌즈 왜곡(합성 격자) | 곧은 격자와의 일치도 32% → 100% |

## 한계

- 실시간 처리가 목표라면 디모자이크와 2D NR을 SIMD나 GPU로 옮겨야 합니다.
- AWB 비교는 한 장면에서만 했습니다. Gray World는 장면에 한 색이 많으면 틀립니다.
- 3D NR은 프레임 정렬(움직임 보상) 없이 움직임 영역을 건너뛰는 방식입니다.
- 하이라이트 처리는 단순 클리핑이라, 포화된 영역의 색은 흰색으로 처리됩니다.
