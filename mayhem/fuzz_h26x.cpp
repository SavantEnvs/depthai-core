// Fuzz harness: H.264 / H.265 byte-stream slice-type parser (src/utility/H26xParsers.cpp).
// Note: readGE() calls exit(30) on a truncated exp-Golomb code; libFuzzer reports that as "fuzz target exited".
#include <cstdint>
#include <vector>

#include "utility/H26xParsers.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const std::vector<uint8_t> bs(data, data + size);
    (void)dai::utility::getTypesH264(bs, false);
    (void)dai::utility::getTypesH264(bs, true);
    (void)dai::utility::getTypesH265(bs, false);
    (void)dai::utility::getTypesH265(bs, true);
    return 0;
}
