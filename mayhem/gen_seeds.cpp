// Seed generator for fuzz_stream_message: serializes real messages with the library's own
// StreamMessageParser::serializeMetadata and prepends the payload bytes (wire format: data, metadata,
// datatype 4B LE, metadata size 4B LE, 16-byte marker). Usage: gen_seeds <out dir>
#include <cstdio>
#include <fstream>
#include <string>

#include "depthai/device/CalibrationHandler.hpp"
#include "depthai/pipeline/datatype/Buffer.hpp"
#include "depthai/pipeline/datatype/CameraControl.hpp"
#include "depthai/pipeline/datatype/IMUData.hpp"
#include "depthai/pipeline/datatype/ImageManipConfig.hpp"
#include "depthai/pipeline/datatype/ImgDetections.hpp"
#include "depthai/pipeline/datatype/ImgFrame.hpp"
#include "depthai/pipeline/datatype/NNData.hpp"
#include "depthai/pipeline/datatype/SpatialLocationCalculatorConfig.hpp"
#include "depthai/pipeline/datatype/StereoDepthConfig.hpp"
#include "depthai/pipeline/datatype/StreamMessageParser.hpp"

static std::string outDir;

static void emit(const std::string& name, const dai::ADatatype& msg, const std::vector<uint8_t>& payload = {}) {
    auto bytes = payload;
    auto meta = dai::StreamMessageParser::serializeMetadata(msg);
    bytes.insert(bytes.end(), meta.begin(), meta.end());
    std::ofstream f(outDir + "/" + name, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

int main(int argc, char** argv) {
    if(argc < 2) return 2;
    outDir = argv[1];
    {
        dai::ImgFrame f;
        f.setSize(8, 4).setType(dai::ImgFrame::Type::GRAY8).setStride(8);
        emit("imgframe_gray8", f, std::vector<uint8_t>(32, 0x55));
    }
    {
        dai::ImgFrame f;
        f.setSize(4, 4).setType(dai::ImgFrame::Type::BGR888i);
        emit("imgframe_bgr", f, std::vector<uint8_t>(48, 0x11));
    }
    {
        dai::ImgFrame f;  // unsized frame: stride 0 (the getPlaneHeight division by zero fixed in 4e50f63509)
        emit("imgframe_unsized", f);
    }
    {
        dai::ImgFrame f;
        f.setSize(4, 6).setType(dai::ImgFrame::Type::NV12);
        emit("imgframe_nv12", f, std::vector<uint8_t>(36, 0x80));
    }
    {
        dai::NNData nn;
        emit("nndata", nn, std::vector<uint8_t>(16, 0x3f));
    }
    {
        dai::IMUData imu;
        imu.packets.emplace_back();
        emit("imudata", imu);
    }
    {
        dai::ImgDetections d;
        dai::ImgDetection det;
        det.label = 3;
        det.confidence = 0.5f;
        det.xmin = 0.1f;
        det.ymin = 0.1f;
        det.xmax = 0.6f;
        det.ymax = 0.7f;
        d.detections.push_back(det);
        emit("imgdetections", d);
    }
    {
        dai::Buffer b;
        emit("buffer", b, std::vector<uint8_t>{1, 2, 3, 4});
    }
    {
        dai::CameraControl c;
        c.setManualExposure(1000, 200);
        emit("cameracontrol", c);
    }
    {
        dai::ImageManipConfig c;
        c.addCrop(0, 0, 10, 10).addRotateDeg(45.f);
        emit("imagemanipconfig", c);
    }
    {
        dai::StereoDepthConfig c;
        emit("stereodepthconfig", c);
    }
    {
        dai::SpatialLocationCalculatorConfig c;
        emit("spatiallocationconfig", c);
    }
    if(argc > 2) {  // calibration JSON seed
        dai::EepromData e;
        e.version = 7;
        e.boardName = "OAK-D";
        std::ofstream f(std::string(argv[2]) + "/eeprom_default.json");
        f << dai::CalibrationHandler(e, false).eepromToJson().dump();
    }
    return 0;
}
