# isp-cpp

카메라 센서의 RAW 데이터를 영상으로 만드는 **ISP를 C++17로 직접 구현**했습니다.
처리 단계마다 클래스 하나이고, 외부 의존성은 없습니다.
용어 설명은 [docs/GLOSSARY.md](docs/GLOSSARY.md)에 있습니다.

| 경로 | 입력 | 검증 카메라 |
|---|---|---|
| **RGB** | Bayer RAW | 현장 Raspberry Pi 카메라 6대 (IMX219, CAM1 ~ CAM6) |
| **IR** | Mono RAW (`bayer = MONO`) | Orbbec Gemini 335 IR |

## RGB 결과 (현장 카메라 CAM1 ~ CAM6)

운영 중인 Pi 카메라(IMX219) 6대에서 RAW를 찍고, isp-cpp를 **Pi 위에서 빌드·실행**했습니다.
현장 회선이 느려서 RAW는 밖으로 가져오지 않았습니다.
촬영과 처리 동안만 캡처 서비스를 1분 이내로 멈췄고, 작업이 끝난 뒤 임시 파일을 모두 지웠습니다.

**적용한 처리** (RAW 1640x1232, 10-bit)

| 순서 | 단계 | 적용 내용 |
|---|---|---|
| 1 | BLC | Black level 64 DN을 빼고 0..1로 정규화 |
| 2 | DPC | 같은 색 이웃 8개의 범위를 0.08(정규화 값) 넘게 벗어난 화소를 이웃 중앙값으로 교체 |
| 3 | LSC | libcamera IMX219 튜닝 표(16x12)로 가장자리 밝기·색 보정 (색온도로 보간, 중앙 = 1) |
| 4 | WB | 해당 프레임의 Pi AWB gain (R, B) |
| 5 | Demosaic | MHC (Malvar-He-Cutler) |
| 6 | CCM | 해당 프레임의 Pi 메타데이터 3x3 행렬 |
| 7 | Tone Mapping | libcamera 튜닝의 gamma curve |
| 8 | Sharpening | Unsharp mask, `out = in + 0.6 × (in − blur)` |
| 9 | Local Contrast | 큰 반경 blur 기준으로 지역 대비 강화, 강도 0.4 |

- 노출(AE)은 Pi가 정했습니다.
- 적용하지 않은 단계: Row FPN, 2D NR, 3D NR, HDR, Lens Distortion Correction. 3D NR과 HDR은 따로 실행해서 결과만 아래 표에 적었습니다.

![](results/rgb_1_raw_vs_isp.jpg)
![](results/rgb_2_detail.jpg)

| 항목 | 결과 |
|---|---|
| RAW → Pi ISP → isp-cpp | 6대 모두 같은 프레임으로 비교. 전체 화면은 비슷하고, 차이는 확대했을 때의 질감 |
| Pi 기본 ISP 대비 디테일 (확대 영역 Laplacian 분산) | Sharpening·Contrast 적용 시 **5.5 ~ 11배**, 둘 다 끄면 1.2 ~ 2.3배. Pi ISP의 NR이 뭉갠 슬러지 질감이 살아남. 대신 Color noise가 일부 늘어남 |
| 처리 속도 (1640x1232) | Pi 3B+ 1.8 s, Pi 4 0.57 s |
| 3D NR | 개선 1 ~ 12%. 벨트가 계속 움직여서 화면의 97% 이상이 움직임으로 판정되고, 그 영역은 단일 프레임을 그대로 씀(고스트 없음) |
| HDR | **부적합**. 노출을 바꿔 차례로 찍는 동안 슬러지가 움직여 고스트가 생김 |

**Laplacian 분산이란?** 영상의 선명도(디테일 양)를 숫자 하나로 나타낸 지표입니다.

- **계산**: 흑백으로 바꾼 영상에 Laplacian 필터를 씌웁니다. 각 화소에서 자기 값 × −4에 상하좌우 4개 이웃 값을 더합니다. 그 결과 값들의 분산을 구합니다.
- **해석**: 밝기가 고른 곳에서는 0에 가깝고, 경계와 잔무늬가 많을수록 커집니다. **클수록 선명합니다.** 위 확대 이미지(400x300)에서 Pi ISP 375 → isp-cpp 2513이면 약 6.7배입니다.
- **주의**: 노이즈도 값을 키웁니다. 그래서 Sharpening·Contrast를 끈 isp-cpp 값(1.2 ~ 2.3배)도 함께 적었고, 늘어난 Color noise도 이미지에서 같이 확인해야 합니다.

## IR 결과

![](results/ir_1_stripes_noise.jpg)
![](results/ir_2_hdr.jpg)

## 성과 요약

| 항목 | 개선 전 | isp-cpp |
|---|---|---|
| RGB 디테일 (현장, Pi ISP 대비 Laplacian 분산) | 1배 | **5.5 ~ 11배** |
| RGB 3D NR (현장, 움직이는 벨트) | - | 1 ~ 12% (움직임 97% 이상) |
| RGB HDR (현장) | - | 부적합 (고스트) |
| Row FPN + 3D NR (IR) | 노이즈 2.89 | **1.76** |
| HDR Dynamic Range (IR) | 54 dB | **88 dB** |
| AE 수렴 (IR) | 35프레임 | **12프레임** |
| 처리 속도 (1640x1232, Pi 3B+ / Pi 4) | - | 1.8 s / 0.57 s |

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
