// black_level.hpp - 블랙레벨 보정 (BLC)
//
// 센서는 빛이 없어도 0이 아닌 오프셋(블랙레벨)을 출력한다. 음수 노이즈가 잘리지 않게 하려는 것이다.
// 이 오프셋을 빼고 [black, white] 범위를 0..1 선형값으로 정규화한다. 이후 모든 단계는 이 스케일을 쓴다.
// 예) IMX219 RAW10: black = 64, white = 1023
#pragma once

#include "isp/image.hpp"

namespace isp {

class BlackLevelCorrector {
public:
    BlackLevelCorrector(float black, float white) : black_(black), white_(white) {}

    // DN -> (DN - black) / (white - black). 0 미만은 0으로 자른다.
    void apply(Image& raw) const;

    // 포화 판정용: 정규화 후 값이 이 이상이면 원래 센서에서 포화된 화소다.
    float saturationLevel() const { return 1.0f; }

private:
    float black_, white_;
};

}  // namespace isp
