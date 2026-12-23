// Fuzz harness: dai::NNArchive, the model archive (tar/zip/... via libarchive, config.json via nlohmann).
// The input is the archive file; NNArchive only takes a path, so it is written to a per-process scratch file
// under $TMPDIR and overwritten for every input, so a result depends only on the current input.
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#include "depthai/nn_archive/NNArchive.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static const std::string path = [] {
        const char* t = std::getenv("TMPDIR");
        return std::string(t && *t ? t : "/tmp") + "/fuzz_nnarchive." + std::to_string(getpid()) + ".tar";
    }();
    FILE* f = std::fopen(path.c_str(), "wb");
    if(!f) return -1;
    if(size > 0) std::fwrite(data, 1, size, f);
    std::fclose(f);
    try {
        dai::NNArchive archive{std::filesystem::path(path)};
        (void)archive.getModelType();
    } catch(const std::exception&) {
        return -1;  // rejected: not a valid archive / config
    }
    return 0;
}
