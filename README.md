# isp-cpp

카메라 센서의 RAW 데이터를 사람이 보는 영상으로 바꾸는 **ISP를 C++17로 직접 구현**했습니다.
처리 단계마다 클래스 하나이고, 외부 의존성은 없습니다.

| 경로 | 입력 | 검증 카메라 |
|---|---|---|
| **RGB** | 컬러 Bayer RAW | Raspberry Pi Camera v2 (IMX219) |
| **IR** | 흑백 RAW (`bayer = MONO`) | Orbbec Gemini 335 적외선 카메라 |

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
| 노이즈 (RGB, 어두운 실내) | SNR 36.7 dB | **47.4 dB** |
| 노이즈 (IR) | 2.89 | **1.76** |
| HDR 동적 범위 (RGB / IR) | 60 / 54 dB | **83 / 88 dB** |
| 자동 노출 수렴 (RGB / IR) | 18 / 35프레임 | **8 / 12프레임** |
| 처리 속도 (1640x1232) | 800 ms (Python) | **115 ms** |

## 처리 단계

```
공통  : 블랙레벨 → 행 노이즈 → 불량 화소 → 렌즈 셰이딩 → (3D 노이즈 제거 / HDR)
RGB만 : 화이트밸런스 → 디모자이크 → 색 보정
공통  : 2D 노이즈 제거 → 톤 → 선명화 → 대비 → 렌즈 왜곡 보정
```

## 빌드와 사용

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
./build/isp_tests

./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm frame.raw              # 한 장
./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm --temporal f0.raw ...  # 3D 노이즈 제거
./build/isp_run -c configs/rgb_imx219.cfg -o out.ppm --hdr 4000,16000,64000 a.raw b.raw c.raw
```

설정 키는 [`configs/rgb_imx219.cfg`](configs/rgb_imx219.cfg) 맨 위 주석에 설명돼 있습니다.
