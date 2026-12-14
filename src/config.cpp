#include "isp/config.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace isp {

namespace {
std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    const auto b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
}  // namespace

Config Config::load(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open config " + path);
    Config cfg;
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line.substr(0, line.find('#')));
        const auto eq = line.find('=');
        if (line.empty() || eq == std::string::npos) continue;
        cfg.values_[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return cfg;
}

std::string Config::getString(const std::string& key, const std::string& def) const {
    const auto it = values_.find(key);
    return it == values_.end() ? def : it->second;
}

float Config::getFloat(const std::string& key, float def) const {
    return has(key) ? std::stof(getString(key)) : def;
}

int Config::getInt(const std::string& key, int def) const {
    return has(key) ? std::stoi(getString(key)) : def;
}

std::vector<float> Config::getFloats(const std::string& key) const {
    std::string s = getString(key);
    for (char& c : s) if (c == ',') c = ' ';
    std::istringstream in(s);
    std::vector<float> v;
    for (float x; in >> x;) v.push_back(x);
    return v;
}

}  // namespace isp
