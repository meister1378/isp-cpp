// raw_io.hpp - RAW 파일 읽기와 결과 영상 쓰기
//
// 지원 입력
//  - MIPI CSI-2 RAW10 packed : 4화소 = 5바이트(상위 8비트 4개 + 하위 2비트 묶음 1바이트).
//                             Raspberry Pi(libcamera)의 Sxxxx10_CSI2P 포맷.
//  - 16비트 little-endian    : 상위 비트 정렬된 데이터(Orbbec IR Y16 등)는 shift로 원래 비트 수로 내린다.
// 출력
//  - PGM(흑백)/PPM(컬러) 8비트. 외부 라이브러리 없이 어떤 뷰어로도 열 수 있다.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "isp/image.hpp"

namespace isp {

class RawReader {
public:
    // 파일 전체를 바이트 배열로 읽는다.
    static std::vector<uint8_t> readFile(const std::string& path);

    // CSI-2 RAW10 packed -> 센서 DN(0..1023) 1채널 영상. stride는 한 행의 바이트 수(패딩 포함).
    static Image unpackRaw10(const std::vector<uint8_t>& bytes, int width, int height, int stride);

    // 16비트 RAW -> DN 1채널 영상. rightShift만큼 내려서 실제 비트 수로 맞춘다(Y16 10비트면 6).
    static Image unpackRaw16(const std::vector<uint8_t>& bytes, int width, int height, int rightShift);
};

class ImageWriter {
public:
    // 0..1 값을 8비트로 저장한다(1채널은 PGM, 3채널은 PPM).
    static void writeNetpbm(const std::string& path, const Image& img);
};

}  // namespace isp
