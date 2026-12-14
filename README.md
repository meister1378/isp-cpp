# isp-cpp

센서 RAW 데이터를 받아 사람이 볼 수 있는 영상으로 만드는 **ISP(Image Signal Processor)를 C++17로 직접 구현**한 라이브러리입니다.
처리 단계마다 클래스 하나로 나눠 두어서, 단계를 하나씩 켜고 끄며 효과를 비교할 수 있습니다.
외부 의존성은 없고(C++17 표준 라이브러리), OpenMP가 있으면 멀티코어로 실행합니다.

입력 센서에 따라 **RGB 경로**와 **IR 경로**로 나뉩니다.

| | RGB 경로 | IR 경로 |
|---|---|---|
| 입력 | Bayer 컬러 RAW (`bayer = RGGB/BGGR/GRBG/GBRG`) | 흑백 RAW (`bayer = MONO`) |
| 검증 카메라 | Raspberry Pi Camera v2 (IMX219), RAW10 | Orbbec Gemini 335 IR, Y16(10비트) |
| 예시 설정 | [`configs/rgb_imx219.cfg`](configs/rgb_imx219.cfg) | [`configs/ir_gemini335.cfg`](configs/ir_gemini335.cfg) |
| 출력 | 3채널 PPM | 1채널 PGM |

```
                    ┌─ 공통 RAW 단계 ───────────────────────────────────────────┐
 RAW(DN) ─────────► │ 블랙레벨 → 행 노이즈 → 불량 화소 → 렌즈 셰이딩 → (3D NR / HDR) │
                    └──────────────────────────────┬────────────────────────────┘
                     bayer = RGGB 등               │               bayer = MONO
              ┌────────────────────────────────────┴───────────────────────┐
              ▼                                                            ▼
   RGB 경로: 화이트밸런스(고정/AWB) → 하이라이트 처리                  IR 경로: 색 단계 없음
            → 디모자이크 → 색 보정(CCM)                                       (1채널 유지)
              └────────────────────────────────────┬───────────────────────┘
                                                   ▼
                    공통 마무리: 디지털 게인 → 2D NR → 톤 매핑 → 선명화 → 대비 → 렌즈 왜곡 보정
```

---

## RGB 경로: Raspberry Pi IMX219 (Bayer RAW10)

### RAW → 최종 결과
![RGB before/after](results/rgb/before_after.jpg)

### 단계별 변화 (같은 부분 확대)
`isp_run --dump-stages`로 저장한 각 단계의 결과입니다.
- 블랙레벨 전에는 화면이 뿌옇습니다.
- 화이트밸런스 전에는 모자이크 무늬와 초록빛이 남아 있습니다.
- 디모자이크를 거쳐 컬러가 되고, 색 보정·톤·선명화로 최종 결과가 됩니다.

![RGB stages](results/rgb/stages_crop.jpg)

<details><summary>전체 화면으로 보기</summary>

![RGB stages full](results/rgb/stages_full.jpg)
</details>

### 디모자이크: Bilinear와 Malvar-He-Cutler
Malvar-He-Cutler 방식이 그릴의 가는 선을 더 선명하게 살립니다. 측정한 디테일 지표는 Pi ISP를 100으로 할 때 51에서 63으로 올랐습니다.
![demosaic](results/rgb/demosaic.jpg)

### 노이즈 제거: 2D와 3D
게인 5.2배로 찍은 어두운 장면입니다. 3D NR은 16프레임을 시간 방향으로 평균하므로, 디테일을 지우지 않고 노이즈만 줄입니다.
![noise reduction](results/rgb/noise_reduction.jpg)

### 자동 화이트밸런스 (3A, AWB)
전등이 켜진 장면에서 Pi 내장 AWB 게인을 쓰면 보랏빛이 남습니다. Gray World AWB를 쓰면 흰 천장이 흰색에 가까워집니다.
![awb](results/rgb/awb.jpg)

### HDR (노출 4장 합성, RAW 영역)
64 ms는 전구 주변이 포화되고, 250 ms는 전등 갓까지 하얗게 날아갑니다. HDR 합성은 전등 갓 무늬와 어두운 선반을 함께 담습니다. 전구 중심처럼 어떤 노출로도 복원할 수 없는 영역은 흰색으로 처리합니다.
![hdr](results/rgb/hdr.jpg)

### 자동 노출 (3A, AE)
직접 만든 AE(파랑)와 Pi 내장 AE(빨강)의 프레임별 밝기 변화입니다. 같은 제어 방식의 Python 시제품으로 측정했습니다.
![ae](results/rgb/auto_exposure.jpg)

### RGB 측정 결과

| 항목 | 개선 전 | isp-cpp |
|---|---|---|
| 노이즈 SNR (게인 5.2배) | 36.7 dB (디모자이크만) | **47.4 dB** (3D NR, 디테일 유지) |
| HDR 동적 범위 / 포화 화소 | 64.4 dB / 2.34% (단일 노출 중 최대) | **83.0 dB / 0.16%** |
| AWB: 흰 천장의 채도 (낮을수록 정확) | 15.4 (Pi 내장 AWB) | **4.1** (Gray World) |
| AE 수렴 프레임 | 17~18 (Pi 내장 AE) | **8** |
| Python 기준 구현과 일치도 | | PSNR 50.8 dB |
| 처리 시간 (1640x1232, ODROID-M2) | 800 ms (Python) | **115 ms** |

---

## IR 경로: Orbbec Gemini 335 (흑백 10비트)

### 카메라 출력 → isp-cpp
왼쪽은 카메라가 내보내는 8비트 영상이고, 오른쪽은 10비트 RAW에 isp-cpp를 적용한 결과입니다. 비교를 위해 두 영상 모두 같은 규칙으로 밝게 맞췄습니다. 두 영상은 서로 다른 카메라 프리셋에서 찍어 화각이 조금 다릅니다.
![IR before/after](results/ir/before_after.jpg)

### 단계별 변화 (같은 부분 확대)
- 블랙레벨 보정 뒤에 가로 줄무늬(행 고정 패턴 노이즈)가 드러납니다.
- 행 노이즈 보정 단계에서 줄무늬가 사라집니다.
- 3D NR로 노이즈가 줄어듭니다.

![IR stages](results/ir/stages_crop.jpg)

### 행 노이즈 보정과 3D NR
행 노이즈는 매 프레임 같은 패턴이라 3D NR로는 지워지지 않습니다. 짧은 노출로 찍은 프레임으로 측정한 행별 프로파일([`configs/ir_gemini335_rows.txt`](configs/ir_gemini335_rows.txt))을 빼서 없앱니다.
![IR row noise + 3D NR](results/ir/row_noise_3dnr.jpg)

### HDR (노출 5장 합성)
전등이 120 Hz로 깜빡여서, 8 ms보다 짧은 노출은 설정값과 실제 밝기가 다릅니다. `HdrMerger`는 노출 사이의 밝기 비율을 화소에서 직접 측정해 합성합니다.
![IR hdr](results/ir/hdr.jpg)

### 자동 노출 (3A, AE)
깜빡임 방지(노출을 8.33 ms의 배수로 맞춤)를 넣은 AE와 카메라 내장 AE를 비교했습니다. 같은 제어 방식의 Python 시제품으로 측정했습니다.
![IR ae](results/ir/auto_exposure.jpg)

### IR 측정 결과

| 항목 | 카메라 출력 / 개선 전 | isp-cpp |
|---|---|---|
| 데이터 정밀도 | 8비트 (사용 계조 44단계) | **10비트** (233단계) |
| 시간 노이즈 (8 ms, 레이저 끔) | 2.89 | **1.76** (−39%) |
| 가로 줄무늬 | 15.6 (RAW) / 1.40 (카메라 내부 보정) | **0.55** |
| HDR 동적 범위 / 포화 화소 | 54.2 dB / 2.95% (64 ms) | **87.9 dB / 0.11%** |
| AE 수렴 프레임 | 35 (카메라 내장 AE) | **12** |
| 불량 화소 | 프레임 단위 동적 보정이 진짜 불량을 하나도 못 잡음 | 정적 지도만 사용 |

IR 경로에서 쓰지 않는 단계와 그 이유입니다.
- **디모자이크, AWB, CCM**: 흑백 센서라 필요 없습니다.
- **AF**: 고정 초점 렌즈라 해당 없습니다.
- **렌즈 왜곡 보정**: 카메라가 이미 왜곡을 보정한 영상을 내보냅니다(보정 계수 0).

---

## 공통: 렌즈 왜곡 보정
실제 렌즈의 계수는 아직 측정하지 않았고, 왜곡 계수를 알고 있는 합성 격자로 검증했습니다. 보정 후 곧은 격자와 일치하는 비율이 32%에서 100%로 올랐습니다. 실제 카메라는 `tools/calibrate_distortion.py`로 체커보드 사진에서 계수를 구합니다.
![distortion](results/common/lens_distortion_synthetic.jpg)

---

## 클래스 구성

| 단계 | 클래스 | 파일 | 경로 |
|---|---|---|---|
| RAW 읽기 | `RawReader` | `raw_io` | 공통 |
| 블랙레벨 | `BlackLevelCorrector` | `black_level` | 공통 |
| 행 노이즈 | `RowNoiseCorrector` | `row_noise` | 공통 (주로 IR) |
| 불량 화소 | `DefectPixelCorrector` | `defect_pixel` | 공통 (Bayer는 2화소, 흑백은 1화소 간격 이웃) |
| 렌즈 셰이딩 | `LensShadingCorrector` | `lens_shading` | 공통 |
| 3D NR | `TemporalDenoiser` | `noise_reduction` | 공통 |
| HDR | `HdrMerger` | `hdr` | 공통 |
| 화이트밸런스 / AWB | `WhiteBalancer`, `AwbEstimator` | `white_balance` | RGB |
| 디모자이크 | `Demosaicer` | `demosaic` | RGB |
| 색 보정 | `ColorCorrector` | `color` | RGB |
| 톤 매핑 | `ToneMapper` | `color` | 공통 |
| 2D NR | `BilateralDenoiser` | `noise_reduction` | 공통 |
| 선명화 / 대비 | `Sharpener`, `ContrastEnhancer` | `sharpen` | 공통 |
| 렌즈 왜곡 | `LensDistortionCorrector` | `lens_distortion` | 공통 |
| 자동 노출 | `AutoExposure` | `auto_exposure` | 공통 |
| 파이프라인 | `Pipeline` (`developRgb` / IR 분기, `finish`) | `pipeline` | |
| 설정 | `Config` | `config` | |

## 빌드

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/isp_tests          # 합성 데이터 단위 테스트 14개
```

## 사용법

```bash
# RGB: 한 장 / 3D NR / HDR
./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm frame.raw
./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm --temporal f0.raw f1.raw ...
./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm --hdr 4000,16000,64000,250000 e1.raw e2.raw e3.raw e4.raw

# IR: 행 노이즈 프로파일 측정(짧은 노출 몇 장) -> 처리
./build/isp_run -c configs/ir_gemini335.cfg --calibrate-rows rows.txt c0.raw c1.raw ...
./build/isp_run -c configs/ir_gemini335.cfg -o out.pgm --temporal f0.raw f1.raw ...

# 단계별 중간 결과 저장 -> 비교 이미지 만들기
./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm --dump-stages stages/ frame.raw
python3 tools/compare_stages.py stages/ stages.jpg --crop 250,560,330,260 --zoom 2
python3 tools/side_by_side.py ab.jpg a.ppm "before" b.ppm "after"
```

라이브러리로 쓸 때는 다음과 같습니다.

```cpp
#include "isp/pipeline.hpp"

isp::Pipeline pipe(isp::Config::load("configs/rgb_imx219.cfg"));
isp::Image out = pipe.process(pipe.loadRaw("frame.raw"));   // RGB 경로는 3채널, IR 경로는 1채널(0..1)
```

## 설정 파일

`key = value` 형식이고, `#` 뒤는 주석입니다.

| 키 | 경로 | 의미 |
|---|---|---|
| `raw.format`, `raw.width`, `raw.height`, `raw.stride`, `raw.shift` | 공통 | 입력 형식(`raw10` / `raw16`) |
| `bayer` | 공통 | `RGGB` `BGGR` `GRBG` `GBRG` → RGB 경로, `MONO` → IR 경로 |
| `black`, `white` | 공통 | 블랙레벨과 포화값(DN) |
| `rownoise.profile` | 공통 | 행 노이즈 프로파일 파일 |
| `dpc.threshold`, `dpc.static` | 공통 | 동적 검출 임계값(0이면 끔), 정적 불량 화소 목록(`x y` 줄 단위) |
| `lsc.grid`, `lsc.r/g/b` | 공통 | 렌즈 셰이딩 격자 크기와 게인(흑백은 `lsc.g`만 사용) |
| `wb.mode`, `wb.gains` | RGB | `fixed` / `grayworld` / `whitepatch` / `grayedge`, 고정 게인 `r g b` |
| `demosaic` | RGB | `mhc`(기본) / `bilinear` |
| `ccm` | RGB | 3x3 행렬(행 우선 9개 값) |
| `digital_gain` | 공통 | 숫자 또는 `auto`(밝은 쪽 99% 지점을 0.9로) |
| `tone`, `tone.curve` | 공통 | `srgb` / `curve`(`x y` 점 목록) |
| `nr2d`, `nr2d.radius`, `nr2d.sigma_space`, `nr2d.sigma_range` | 공통 | 2D NR |
| `nr3d.alpha`, `nr3d.threshold` | 공통 | 3D NR(현재 프레임 비중, 움직임 판정값) |
| `sharpen`, `contrast` | 공통 | 강도(0이면 끔) |
| `distortion` | 공통 | `fx fy cx cy k1 k2 k3 p1 p2` |

## 도구 (`tools/`, Python)

- `make_config.py`: Raspberry Pi 캡처 메타데이터와 libcamera 튜닝 파일로 RGB 설정을 만듭니다. WB, CCM, 블랙레벨, 렌즈 셰이딩, 톤 곡선이 들어갑니다.
- `calibrate_distortion.py`: 체커보드 사진으로 `distortion = ...` 줄을 만듭니다.
- `compare_stages.py`, `side_by_side.py`: `results/`의 비교 이미지를 만든 도구입니다.

설정 생성 도구는 표준 라이브러리만 쓰고, 나머지 세 도구는 OpenCV가 필요합니다.

## 한계

- 실시간 처리가 목표라면 디모자이크와 2D NR을 SIMD나 GPU로 옮겨야 합니다.
- AWB는 한 장면에서만 비교했습니다. Gray World는 장면에 한 가지 색이 많으면 틀립니다.
- 3D NR은 움직임 보상 없이 움직인 화소를 건너뛰는 방식이라, 빠르게 움직이는 영역에서는 노이즈가 그대로 남습니다.
- 하이라이트는 단순 클리핑으로 처리해서, 포화된 영역은 흰색이 됩니다.
- 렌즈 왜곡 보정은 실제 카메라가 아닌 합성 데이터로만 검증했습니다.
