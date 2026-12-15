# ISP 용어 정리

isp-cpp에서 쓰는 용어입니다. **클래스** 열은 해당 기능을 구현한 코드입니다.

## 기본 개념

| 용어 | 의미 |
|---|---|
| **ISP** (Image Signal Processor) | 센서의 RAW 데이터를 사람이 보는 영상으로 바꾸는 처리 과정. 보통 칩 안의 하드웨어이며, isp-cpp는 이것을 소프트웨어로 구현한 것 |
| **RAW** | 센서가 측정한 값 그대로의 데이터. 색 처리, 감마, 압축이 되어 있지 않다 |
| **DN** (Digital Number) | RAW의 화소 값. 10비트 센서는 0~1023 |
| **Bayer / CFA** (Color Filter Array) | 화소마다 R, G, B 중 한 색 필터만 붙인 배열. 2x2 반복 순서에 따라 RGGB, BGGR 등으로 부른다 |
| **Mono** | 컬러 필터가 없는 흑백 센서. IR 카메라가 여기에 해당한다 |
| **SNR** (Signal-to-Noise Ratio) | 신호 대 잡음비. dB 단위이며, 높을수록 깨끗하다. 6 dB 오르면 노이즈가 절반이 된다 |
| **Dynamic Range** (동적 범위) | 한 장면에서 동시에 담을 수 있는 가장 밝은 값과 가장 어두운 값의 비. dB 단위 |
| **Clipping / Saturation** (포화) | 센서가 담을 수 있는 최대값을 넘어 하얗게 날아간 상태 |
| **Laplacian 분산** (선명도 지표) | 영상을 흑백으로 바꾼 뒤 Laplacian 필터(화소 × −4 + 상하좌우 4개 이웃의 합)를 씌우고, 그 결과의 분산을 구한 값. 평평한 곳에서는 0에 가깝고 경계·잔무늬에서 크게 나오므로, **값이 클수록 디테일이 많다(선명하다)**. 노이즈도 값을 키우기 때문에 노이즈가 늘어도 커진다는 한계가 있다 |

## 처리 단계 (처리 순서대로)

| 용어 | 의미 | 클래스 |
|---|---|---|
| **BLC** (Black Level Correction) | 빛이 없어도 센서가 내보내는 오프셋(블랙 레벨)을 빼고 0~1로 정규화한다 | `BlackLevelCorrector` |
| **Row FPN** (Fixed Pattern Noise) | 행마다 고정된 오프셋 때문에 생기는 가로 줄무늬. 매 프레임 같아서 3D NR로는 지워지지 않으므로, 측정한 행별 값을 뺀다 | `RowNoiseCorrector` |
| **DPC** (Defect Pixel Correction) | 고장 난 화소(항상 밝은 hot pixel, 항상 어두운 dead pixel)를 이웃 화소 값으로 바꾼다. 미리 측정한 지도를 쓰는 정적 방식과, 매 프레임 찾는 동적 방식이 있다 | `DefectPixelCorrector` |
| **LSC** (Lens Shading Correction) | 렌즈 때문에 화면 가장자리가 어두워지고(비네팅) 색이 틀어지는 것을, 위치별 게인 표로 보정한다 | `LensShadingCorrector` |
| **WB** (White Balance) | 조명 색과 센서 감도 차이를 R/G/B 게인으로 맞춰, 흰 물체가 흰색으로 보이게 한다 | `WhiteBalancer` |
| **AWB** (Auto White Balance) | WB 게인을 영상에서 자동으로 추정한다. 방식은 아래 세 가지다 | `AwbEstimator` |
| └ Gray World | 장면 전체의 평균색이 회색이라고 가정한다 | |
| └ White Patch | 가장 밝은 영역이 흰색이라고 가정한다 | |
| └ Gray Edge | 경계 부분의 평균색이 회색이라고 가정한다 | |
| **Highlight Clipping** | 포화된 화소에 WB 게인이 색마다 다르게 곱해져 흰색이 분홍/보라로 변하는 것을 막기 위해, 모든 채널을 같은 값에서 자른다 | `Pipeline` |
| **Demosaic** | Bayer 모자이크에서 화소마다 없는 두 색을 이웃 화소로 채워 RGB를 만든다 | `Demosaicer` |
| └ Bilinear | 같은 색 이웃의 단순 평균. 빠르지만 경계가 흐리다 | |
| └ MHC (Malvar-He-Cutler) | 다른 색 채널의 밝기 변화를 함께 써서 경계를 보존한다 | |
| **CCM** (Color Correction Matrix) | 센서 RGB를 표준 색공간(sRGB)으로 바꾸는 3x3 행렬 | `ColorCorrector` |
| **Digital Gain** | 영상 값에 일정 배율을 곱해 밝기를 올린다. 노이즈도 함께 커진다 | `Pipeline` |
| **2D NR** (Noise Reduction) | 한 장 안에서 주변 화소와 섞어 노이즈를 줄인다. 질감도 함께 뭉개질 수 있다 | `BilateralDenoiser` |
| └ Bilateral Filter | 거리가 가깝고 밝기가 비슷한 화소만 섞어 경계를 보존한다 | |
| **3D NR** (Temporal NR) | 여러 프레임을 시간 방향으로 섞어 노이즈를 줄인다. 정지 영역은 디테일 손실 없이 깨끗해진다 | `TemporalDenoiser` |
| └ Motion Detection | 변화가 큰 화소는 움직임으로 보고 섞지 않는다. 이 과정이 없으면 Ghosting이 생긴다 | |
| └ Ghosting | 이전 프레임의 물체가 잔상처럼 남는 현상 | |
| └ Flicker Compensation | 전등 깜빡임으로 화면 전체 밝기가 프레임마다 달라지는 것을 보정한 뒤 비교한다 | |
| **Tone Mapping / Gamma** | 선형 값을 화면 표시에 맞게 압축한다. sRGB 감마, 곡선, 로그(HDR용) 방식이 있다 | `ToneMapper` |
| **Sharpening** (Unsharp Mask) | 원본에서 흐린 영상을 빼서 얻은 경계 성분을 더해 선명하게 한다 | `Sharpener` |
| **Local Contrast** | 넓은 영역의 평균 밝기를 기준으로 세부 밝기 차이를 키운다 | `ContrastEnhancer` |
| **Lens Distortion Correction** | 렌즈 때문에 직선이 휘는 왜곡(술통형/실패형)을 펴는 보정 | `LensDistortionCorrector` |
| └ Brown-Conrady | 방사형 계수(k1, k2, k3)와 접선형 계수(p1, p2)로 왜곡을 표현하는 모델 | |
| └ Intrinsics | 카메라 내부 파라미터: 초점거리(fx, fy)와 광학 중심(cx, cy) | |

## HDR

| 용어 | 의미 | 클래스 |
|---|---|---|
| **HDR** (High Dynamic Range) | 노출이 다른 여러 장을 합성해, 밝은 곳과 어두운 곳을 함께 담는다 | `HdrMerger` |
| **Exposure Bracketing** | 노출만 바꿔 같은 장면을 연속으로 찍는 것 | |
| **Radiance** | 단위 노출당 밝기. 노출이 다른 프레임을 같은 기준으로 합칠 때 쓴다 | |
| **Exposure Ratio 실측** | 전등 깜빡임 등으로 실제 밝기 비율이 설정값과 다를 수 있어, 화소에서 직접 비율을 측정한다 | |

## 3A

| 용어 | 의미 | 클래스 |
|---|---|---|
| **3A** | 카메라 자동 제어 세 가지: AE, AWB, AF | |
| **AE** (Auto Exposure) | 목표 밝기가 되도록 노출 시간과 게인을 자동으로 정한다 | `AutoExposure` |
| └ Anti-flicker | 노출 시간을 전등 깜빡임 주기(60 Hz 전원이면 1/120초)의 배수로 맞춰, 프레임마다 밝기가 흔들리지 않게 한다 | |
| **AWB** (Auto White Balance) | 위 처리 단계 참고 | `AwbEstimator` |
| **AF** (Auto Focus) | 렌즈 초점을 자동으로 맞춘다. 검증한 두 카메라는 고정 초점이라 구현하지 않았다 | |
