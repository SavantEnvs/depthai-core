// Fuzz harness: protobuf deserialization of the recorded/replayed datatypes (src/utility/ProtoSerialize.cpp).
// The first input byte picks the datatype (modulo the 10 deserializable ones, same list as
// utility::deserializationSupported), the rest is the protobuf wire message handed to its
// deserializeProto(bytes), which is the library's own entry point (the Replay node calls it).
#include <cstdint>
#include <exception>
#include <vector>

#include "depthai/pipeline/datatype/EncodedFrame.hpp"
#include "depthai/pipeline/datatype/IMUData.hpp"
#include "depthai/pipeline/datatype/ImgAnnotations.hpp"
#include "depthai/pipeline/datatype/ImgDetections.hpp"
#include "depthai/pipeline/datatype/ImgFrame.hpp"
#include "depthai/pipeline/datatype/NNData.hpp"
#include "depthai/pipeline/datatype/PointCloudData.hpp"
#include "depthai/pipeline/datatype/RGBDData.hpp"
#include "depthai/pipeline/datatype/SegmentationMask.hpp"
#include "depthai/pipeline/datatype/SpatialImgDetections.hpp"

template <typename T>
static int run(const std::vector<std::uint8_t>& bytes) {
    try {
        T obj;
        obj.deserializeProto(bytes);
    } catch(const std::exception&) {
        return -1;  // the library rejected the message
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if(size < 1) return -1;
    std::vector<std::uint8_t> bytes(data + 1, data + size);
    switch(data[0] % 10) {
        case 0: return run<dai::ImgFrame>(bytes);
        case 1: return run<dai::EncodedFrame>(bytes);
        case 2: return run<dai::IMUData>(bytes);
        case 3: return run<dai::ImgAnnotations>(bytes);
        case 4: return run<dai::ImgDetections>(bytes);
        case 5: return run<dai::SpatialImgDetections>(bytes);
        case 6: return run<dai::NNData>(bytes);
        case 7: return run<dai::SegmentationMask>(bytes);
        case 8: return run<dai::PointCloudData>(bytes);
        default: return run<dai::RGBDData>(bytes);
    }
}
