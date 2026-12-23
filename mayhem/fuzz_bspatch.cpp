// Fuzz harness: bsdiff patch application (src/bspatch/bspatch.c), used for firmware patches.
// Input: 4-byte little-endian size of the old file, the old file, then the patch.
#include <cstdint>
#include <cstring>
#include <vector>

extern "C" {
#include "bspatch/bspatch.h"
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if(size < 4) return -1;
    uint32_t oldSize;
    std::memcpy(&oldSize, data, 4);
    data += 4;
    size -= 4;
    if(oldSize > size) return -1;
    const uint8_t* oldFile = data;
    const uint8_t* patch = data + oldSize;
    const int64_t patchSize = static_cast<int64_t>(size - oldSize);

    // Caller contract of bspatch_mem (bspatch.h): the new file buffer is allocated by the caller with the
    // size bspatch_mem_get_newsize() reports, and -1 means the patch is invalid.
    const int64_t newSize = bspatch_mem_get_newsize(patch, patchSize);
    if(newSize < 0) return -1;
    // Bound the caller's own allocation (the header field is a full int64); not a library precondition.
    if(newSize > (int64_t{1} << 26)) return -1;
    std::vector<uint8_t> newFile(static_cast<size_t>(newSize) + 1);  // +1: never hand the patcher a null buffer
    (void)bspatch_mem(oldFile, static_cast<int64_t>(oldSize), patch, patchSize, newFile.data());
    return 0;
}
