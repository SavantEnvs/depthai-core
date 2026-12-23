// Fuzz harness: MCAP replay reader (src/utility/RecordReplay.cpp BytePlayer + the mcap library's reader).
// The input is the .mcap file. BytePlayer only takes a path, so it is written to a per-process scratch file
// under $TMPDIR and overwritten for every input, so a result depends only on the current input. It then
// opens it the way the Replay node does (BytePlayer::init, then next<ImgFrame>() over every message,
// restart()), and calls BytePlayer::getVideoSize(path).
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#include "utility/RecordReplayImpl.hpp"
#include "depthai/schemas/ImgFrame.pb.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static const std::string path = [] {
        const char* t = std::getenv("TMPDIR");
        return std::string(t && *t ? t : "/tmp") + "/fuzz_mcap_replay." + std::to_string(getpid()) + ".mcap";
    }();
    FILE* f = std::fopen(path.c_str(), "wb");
    if(!f) return -1;
    if(size > 0) std::fwrite(data, 1, size, f);
    std::fclose(f);
    try {
        dai::utility::BytePlayer player;
        player.init(path);
        while(player.next<dai::proto::img_frame::ImgFrame>().has_value()) {
        }
        player.restart();
        (void)dai::utility::BytePlayer::getVideoSize(path);
    } catch(const std::exception&) {
        return -1;  // rejected: not a valid mcap / message
    }
    return 0;
}
