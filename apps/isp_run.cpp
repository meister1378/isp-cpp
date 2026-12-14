// isp_run - 명령줄에서 RAW 파일을 ISP로 처리한다.
//
//   isp_run -c camera.cfg -o out.ppm frame.raw                    # 한 장
//   isp_run -c camera.cfg -o out.ppm --temporal f0.raw f1.raw ...  # 3D NR (마지막 프레임을 저장)
//   isp_run -c camera.cfg -o out.ppm --hdr 4000,16000,64000 a.raw b.raw c.raw   # 노출(us) 순서대로
//   isp_run -c camera.cfg --calibrate-rows rows.txt f0.raw f1.raw ...  # 행 노이즈 프로파일 측정
//   --dump-stages DIR : 마지막 프레임의 단계별 중간 영상을 DIR에 저장(NN_단계.pgm/ppm)
//
// 설정의 bayer 값이 MONO면 IR 갈래(1채널, PGM 출력), 그 외에는 RGB 갈래(3채널, PPM 출력)로 처리한다.
//
// 단계별 처리 시간과 화이트밸런스 게인을 출력한다.
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "isp/hdr.hpp"
#include "isp/pipeline.hpp"
#include "isp/raw_io.hpp"

namespace {

void usage() {
    std::puts("usage: isp_run -c CONFIG -o OUT.ppm [--temporal | --hdr E1,E2,...] [--dump-stages DIR] RAW [RAW ...]\n"
              "       isp_run -c CONFIG --calibrate-rows PROFILE.txt RAW [RAW ...]");
}

std::vector<float> parseList(const std::string& s) {
    std::vector<float> v;
    std::stringstream in(s);
    for (std::string item; std::getline(in, item, ',');) v.push_back(std::stof(item));
    return v;
}

}  // namespace

int main(int argc, char** argv) {
    std::string cfgPath, outPath, dumpDir, mode = "single";
    std::vector<float> exposures;
    std::vector<std::string> inputs;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-c" && i + 1 < argc) cfgPath = argv[++i];
        else if (a == "-o" && i + 1 < argc) outPath = argv[++i];
        else if (a == "--temporal") mode = "temporal";
        else if (a == "--dump-stages" && i + 1 < argc) dumpDir = argv[++i];
        else if (a == "--calibrate-rows" && i + 1 < argc) { mode = "rows"; outPath = argv[++i]; }
        else if (a == "--hdr" && i + 1 < argc) { mode = "hdr"; exposures = parseList(argv[++i]); }
        else if (a == "-h" || a == "--help") { usage(); return 0; }
        else inputs.push_back(a);
    }
    if (cfgPath.empty() || outPath.empty() || inputs.empty()) { usage(); return 1; }

    try {
        const isp::Config cfg = isp::Config::load(cfgPath);
        isp::Pipeline pipe(cfg);
        std::printf("branch: %s\n", pipe.branchName());
        if (mode == "rows") {
            std::vector<isp::Image> frames;
            for (const auto& path : inputs) frames.push_back(pipe.blackLevelOnly(pipe.loadRaw(path)));
            isp::RowNoiseCorrector::saveProfile(outPath, isp::RowNoiseCorrector::calibrate(frames));
            std::printf("row profile from %zu frames -> %s\n", frames.size(), outPath.c_str());
            return 0;
        }
        isp::Image out;
        bool hdr = false;

        if (mode == "single") {
            pipe.setDumpDir(dumpDir);
            out = pipe.develop(pipe.prepareRaw(pipe.loadRaw(inputs.back())));
        } else if (mode == "temporal") {
            // RAW 영역에서 프레임을 차례로 3D NR에 통과시키고 마지막 결과를 현상한다.
            isp::TemporalDenoiser nr(cfg.getFloat("nr3d.alpha", 0.25f), cfg.getFloat("nr3d.threshold", 0.008f));
            isp::Image raw;
            for (size_t i = 0; i < inputs.size(); ++i) {
                if (i + 1 == inputs.size()) pipe.setDumpDir(dumpDir);   // 마지막 프레임만 저장
                raw = nr.process(pipe.prepareRaw(pipe.loadRaw(inputs[i])));
            }
            pipe.dumpStage("temporal_nr", raw);
            out = pipe.develop(raw);
        } else {
            if (exposures.size() != inputs.size()) { std::puts("--hdr needs one exposure per RAW file"); return 1; }
            std::vector<isp::HdrMerger::Frame> frames;
            for (size_t i = 0; i < inputs.size(); ++i)
                frames.push_back({pipe.prepareRaw(pipe.loadRaw(inputs[i])), exposures[i]});
            isp::HdrMerger merger;
            isp::Image merged = merger.merge(frames);
            pipe.setDumpDir(dumpDir);
            std::printf("HDR scales (longest = 1):");
            for (float s : merger.lastScales()) std::printf(" %.4f", s);
            std::printf("\n");
            out = pipe.develop(merged, true, merger.whiteLevel());
            hdr = true;
        }
        isp::ImageWriter::writeNetpbm(outPath, out);

        double total = 0;
        for (const auto& [name, ms] : pipe.timings()) { std::printf("  %-14s %8.1f ms\n", name.c_str(), ms); total += ms; }
        std::printf("  %-14s %8.1f ms (last frame%s)\n", "total", total, hdr ? ", develop only" : "");
        const auto& g = pipe.lastWbGains();
        std::printf("WB gains R %.3f G %.3f B %.3f -> %s\n", g.r, g.g, g.b, outPath.c_str());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
