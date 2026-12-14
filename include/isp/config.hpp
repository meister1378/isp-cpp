// config.hpp - 간단한 key=value 설정 파일
//
//   # 주석
//   bayer = BGGR
//   wb.gains = 2.036 1.0 1.372
//
// 값 목록은 공백 또는 쉼표로 구분한다. 외부 JSON 라이브러리 없이 읽기 위해 이 형식을 쓴다.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace isp {

class Config {
public:
    static Config load(const std::string& path);

    bool has(const std::string& key) const { return values_.count(key) > 0; }
    std::string getString(const std::string& key, const std::string& def = "") const;
    float getFloat(const std::string& key, float def = 0.0f) const;
    int getInt(const std::string& key, int def = 0) const;
    std::vector<float> getFloats(const std::string& key) const;

    void set(const std::string& key, const std::string& value) { values_[key] = value; }

private:
    std::map<std::string, std::string> values_;
};

}  // namespace isp
