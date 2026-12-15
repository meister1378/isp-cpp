# isp-cpp

카메라 센서의 RAW 데이터를 영상으로 만드는 **ISP를 C++17로 직접 구현**했습니다.
처리 단계마다 클래스 하나이고, 외부 의존성은 없습니다.
용어 설명은 [docs/GLOSSARY.md](docs/GLOSSARY.md)에 있습니다.

| 경로 | 입력 | 검증 카메라 |
|---|---|---|
| **RGB** | Bayer RAW | Raspberry Pi Camera v2 (IMX219) |
| **IR** | Mono RAW (`bayer = MONO`) | Orbbec Gemini 335 IR |

## RGB 결과

![](results/rgb_1_raw_vs_isp.jpg)
![](results/rgb_2_noise.jpg)
![](results/rgb_3_hdr.jpg)
![](results/rgb_4_white_balance.jpg)

## IR 결과

![](results/ir_1_stripes_noise.jpg)
![](results/ir_2_hdr.jpg)

## 성과 요약

| 항목 | 개선 전 | isp-cpp |
|---|---|---|
| 3D NR (RGB, Gain 5x) | SNR 36.7 dB | **47.4 dB** |
| Row FPN + 3D NR (IR) | 노이즈 2.89 | **1.76** |
| HDR Dynamic Range (RGB / IR) | 60 / 54 dB | **83 / 88 dB** |
| AE 수렴 (RGB / IR) | 18 / 35프레임 | **8 / 12프레임** |
| 처리 속도 (1640x1232) | 800 ms (Python) | **115 ms** |

## Pipeline

```
공통  : BLC → Row FPN → DPC → LSC → (3D NR / HDR)
RGB만 : AWB → Demosaic (MHC) → CCM
공통  : 2D NR → Tone Mapping → Sharpening → Local Contrast → Lens Distortion Correction
3A    : AE, AWB (AF는 고정 초점 렌즈라 미구현)
```

## 빌드와 사용

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
./build/isp_tests

./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm frame.raw              # 한 장
./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm --temporal f0.raw ...  # 3D NR
./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm --hdr 4000,16000,64000 a.raw b.raw c.raw
```

설정 키는 [`configs/rgb_imx219.cfg`](configs/rgb_imx219.cfg) 맨 위 주석에 설명돼 있습니다.
