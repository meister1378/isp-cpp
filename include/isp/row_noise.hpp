// row_noise.hpp - 행 고정 패턴 노이즈(row FPN) 보정
//
// 일부 센서는 행마다 고정된 오프셋을 더해 가로 줄무늬를 만든다. 매 프레임 같은 값이라 3D NR로는
// 지워지지 않는다. 노출과 무관한 오프셋이면 한 번 측정한 행별 프로파일을 빼기만 하면 된다.
//
// 측정(calibrate): 각 프레임에서 세로 방향으로 흐린 영상(장면의 큰 구조)을 빼고, 남은 값의 행별
// 중앙값을 구한다. 여러 프레임의 중앙값으로 노이즈를 줄인다. 평가할 장면과 다른 프레임(예: 짧은
// 노출)으로 측정해야 장면 내용이 프로파일에 섞이지 않는다.
// 실측(Gemini 335 IR 10비트): 줄무늬 0.91 -> 0.04 (8비트 단위). 카메라 내장 보정은 0.15.
#pragma once

#include <string>
#include <vector>

#include "isp/image.hpp"

namespace isp {

class RowNoiseCorrector {
public:
    explicit RowNoiseCorrector(std::vector<float> rowOffsets) : offsets_(std::move(rowOffsets)) {}

    // 블랙레벨 보정된 프레임들로 행별 오프셋을 측정한다.
    static std::vector<float> calibrate(const std::vector<Image>& frames, int verticalRadius = 15);

    static std::vector<float> loadProfile(const std::string& path);
    static void saveProfile(const std::string& path, const std::vector<float>& offsets);

    void apply(Image& raw) const;

private:
    std::vector<float> offsets_;
};

}  // namespace isp
