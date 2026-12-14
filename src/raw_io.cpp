#include "isp/raw_io.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace isp {

std::vector<uint8_t> RawReader::readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}

Image RawReader::unpackRaw10(const std::vector<uint8_t>& bytes, int width, int height, int stride) {
    if (static_cast<size_t>(stride) * height > bytes.size())
        throw std::runtime_error("RAW10 file is smaller than height * stride");
    Image out(width, height, 1);
    for (int y = 0; y < height; ++y) {
        const uint8_t* row = bytes.data() + static_cast<size_t>(y) * stride;
        for (int x = 0; x < width; x += 4) {
            const uint8_t* g = row + (x / 4) * 5;   // 4화소 묶음의 시작
            const uint8_t low = g[4];               // 4화소의 하위 2비트가 순서대로 들어 있다
            for (int k = 0; k < 4 && x + k < width; ++k)
                out.at(x + k, y) = static_cast<float>((g[k] << 2) | ((low >> (2 * k)) & 0x3));
        }
    }
    return out;
}

Image RawReader::unpackRaw16(const std::vector<uint8_t>& bytes, int width, int height, int rightShift) {
    if (static_cast<size_t>(width) * height * 2 > bytes.size())
        throw std::runtime_error("RAW16 file is smaller than width * height * 2");
    Image out(width, height, 1);
    for (size_t i = 0; i < static_cast<size_t>(width) * height; ++i) {
        const uint16_t v = static_cast<uint16_t>(bytes[2 * i] | (bytes[2 * i + 1] << 8));
        out.data()[i] = static_cast<float>(v >> rightShift);
    }
    return out;
}

void ImageWriter::writeNetpbm(const std::string& path, const Image& img) {
    if (img.channels() != 1 && img.channels() != 3)
        throw std::invalid_argument("writeNetpbm: 1 or 3 channels only");
    std::ofstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot write " + path);
    f << (img.channels() == 1 ? "P5\n" : "P6\n") << img.width() << ' ' << img.height() << "\n255\n";
    std::vector<uint8_t> buf(img.size());
    for (size_t i = 0; i < img.size(); ++i)
        buf[i] = static_cast<uint8_t>(std::clamp(img.data()[i], 0.0f, 1.0f) * 255.0f + 0.5f);
    f.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
}

}  // namespace isp
