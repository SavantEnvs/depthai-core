// Fuzz harness: device->host stream packets, as parsed by dai::StreamMessageParser::parseMessage.
// Wire format: data bytes, serialized metadata, datatype (4B LE), metadata size (4B LE), 16-byte marker.
// Covers every datatype deserializer (ImgFrame, NNData, IMUData, ImgDetections, configs, ...).
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <vector>

#include "depthai/pipeline/datatype/ImgFrame.hpp"
#include "depthai/pipeline/datatype/StreamMessageParser.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    std::shared_ptr<dai::ADatatype> msg;
    try {
        msg = dai::StreamMessageParser::parseMessage(std::vector<uint8_t>(data, data + size));
    } catch(const std::exception&) {
        return -1;  // malformed packet rejected by the parser
    }
    if(auto frame = std::dynamic_pointer_cast<dai::ImgFrame>(msg)) {
        // The code fixed upstream in 4e50f63509 (division by the stride in getPlaneHeight).
        try {
            (void)frame->getPlaneHeight();
            (void)frame->getStride();
            (void)frame->getWidth();
            (void)frame->getHeight();
            (void)frame->getType();
            (void)frame->getPlaneStride();
        } catch(const std::exception&) {
        }
    }
    return 0;
}
