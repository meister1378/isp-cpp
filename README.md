# isp-cpp

센서 RAW를 표시용 영상으로 바꾸는 **ISP를 C++17로 직접 구현**한 라이브러리입니다.
처리 단계마다 클래스 하나이고, 외부 의존성은 없습니다(OpenMP는 선택).

입력에 따라 두 경로로 나뉩니다.

| | RGB 경로 | IR 경로 |
|---|---|---|
| 입력 | Bayer 컬러 RAW | 흑백 RAW (`bayer = MONO`) |
| 검증 카메라 | Raspberry Pi IMX219 (RAW10) | Orbbec Gemini 335 IR (10비트) |
| 설정 | [`configs/rgb_imx219.cfg`](configs/rgb_imx219.cfg) | [`configs/ir_gemini335.cfg`](configs/ir_gemini335.cfg) |

```
공통  : 블랙레벨 → 행 노이즈 → 불량 화소 → 렌즈 셰이딩 → (3D NR / HDR)
RGB만 : 화이트밸런스(AWB) → 디모자이크 → 색 보정
공통  : 디지털 게인 → 2D NR → 톤 → 선명화 → 대비 → 렌즈 왜곡 보정
```

## RGB 결과 (Pi IMX219)

| | 개선 전 | isp-cpp |
|---|---|---|
| 노이즈 (게인 5.2배) | SNR 36.7 dB | **47.4 dB** (3D NR) |
| HDR | 포화 2.34%, 범위 60 dB | **0.16%, 83 dB** |
| AWB (흰색의 채도) | 15.4 (Pi 내장) | **4.1** |
| AE 수렴 | 18프레임 (Pi 내장) | **8프레임** |
| 속도 (1640x1232) | 800 ms (Python) | **115 ms** |

![](results/rgb/1_before_after.jpg)
![](results/rgb/2_stages.jpg)
![](results/rgb/3_noise.jpg)
![](results/rgb/6_hdr.jpg)
![](results/rgb/5_awb.jpg)

<details><summary>디모자이크 비교, AE 그래프</summary>

![](results/rgb/4_demosaic.jpg)
![](results/rgb/7_auto_exposure.jpg)
</details>

## IR 결과 (Gemini 335)

| | 카메라 출력 | isp-cpp |
|---|---|---|
| 정밀도 | 8비트 | **10비트** |
| 노이즈 | 2.89 | **1.76** (−39%) |
| 가로 줄무늬 | 1.40 | **0.55** |
| HDR | 포화 2.95%, 범위 54 dB | **0.11%, 88 dB** |
| AE 수렴 | 35프레임 | **12프레임** |

![](results/ir/1_before_after.jpg)
![](results/ir/2_stages.jpg)
![](results/ir/3_hdr.jpg)

<details><summary>AE 그래프</summary>

![](results/ir/4_auto_exposure.jpg)
</details>

IR 경로에 없는 단계와 이유입니다.
- 디모자이크·AWB·CCM: 흑백 센서라 필요 없습니다.
- AF: 고정 초점입니다.
- 렌즈 왜곡: 카메라가 이미 보정한 영상을 내보냅니다.

## 렌즈 왜곡 보정
왜곡 계수를 알고 있는 합성 격자로 검증했습니다. 실제 렌즈는 아직 측정하지 않았습니다.

![](results/common/lens_distortion.jpg)

## 빌드와 사용

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
./build/isp_tests                                                   # 단위 테스트 14개

./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm frame.raw     # 한 장
./build/isp_run -c CFG -o out.ppm --temporal f0.raw f1.raw ...     # 3D NR
./build/isp_run -c CFG -o out.ppm --hdr 4000,16000,64000 a.raw b.raw c.raw   # HDR(노출 us)
./build/isp_run -c CFG -o out.ppm --dump-stages DIR frame.raw      # 단계별 중간 결과 저장
./build/isp_run -c CFG --calibrate-rows rows.txt c0.raw ...        # 행 노이즈 프로파일 측정
```

```cpp
isp::Pipeline pipe(isp::Config::load("configs/rgb_imx219.cfg"));
isp::Image out = pipe.process(pipe.loadRaw("frame.raw"));   // RGB는 3채널, IR은 1채널 (0..1)
```

## 구성

| 단계 | 클래스 | 경로 |
|---|---|---|
| RAW 읽기 (RAW10 / 16비트) | `RawReader` | 공통 |
| 블랙레벨, 행 노이즈, 불량 화소, 렌즈 셰이딩 | `BlackLevelCorrector`, `RowNoiseCorrector`, `DefectPixelCorrector`, `LensShadingCorrector` | 공통 |
| 3D NR, HDR | `TemporalDenoiser`, `HdrMerger` | 공통 |
| 화이트밸런스 / AWB, 디모자이크, 색 보정 | `WhiteBalancer` / `AwbEstimator`, `Demosaicer`, `ColorCorrector` | RGB |
| 톤, 2D NR, 선명화, 대비, 렌즈 왜곡 | `ToneMapper`, `BilateralDenoiser`, `Sharpener`, `ContrastEnhancer`, `LensDistortionCorrector` | 공통 |
| 자동 노출 | `AutoExposure` | 공통 |
| 파이프라인, 설정 | `Pipeline`, `Config` | |

`tools/`에는 다음 도구가 있습니다(Python).
- `make_config.py`: Pi 캡처로 설정을 만듭니다.
- `calibrate_distortion.py`: 체커보드로 왜곡 계수를 구합니다.
- `compare_stages.py`, `side_by_side.py`: 결과 비교 이미지를 만듭니다.

설정 키의 의미는 [`configs/`](configs/)의 예시 파일 주석을 보시면 됩니다.

## 참고
- AE 그래프는 같은 제어 방식의 Python 시제품으로 측정했습니다.
- AWB는 한 장면에서만 비교했습니다.
- 3D NR은 움직임 보상 없이, 움직인 화소를 건너뛰는 방식입니다.
