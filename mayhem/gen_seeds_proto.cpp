// Seed generator for fuzz_proto_deserialize and fuzz_mcap_replay (run by hand; the seeds are committed):
// real protobuf messages from the library's own serializeProto(), the first byte being the datatype index
// used by fuzz_proto_deserialize, and .mcap files written by the library's own ByteRecorder.
// Usage: gen_seeds_proto <proto seed dir> <mcap seed dir>
#include <fstream>
#include <string>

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
#include "depthai/schemas/ImgFrame.pb.h"
#include "utility/RecordReplayImpl.hpp"

static void emit(const std::string& dir, const std::string& name, uint8_t idx, const dai::ProtoSerializable& m) {
    auto bytes = m.serializeProto();
    bytes.insert(bytes.begin(), idx);
    std::ofstream f(dir + "/" + name, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

int main(int argc, char** argv) {
    if(argc < 3) return 2;
    const std::string pd = argv[1], md = argv[2];
    dai::ImgFrame f;
    f.setSize(8, 4).setType(dai::ImgFrame::Type::GRAY8).setStride(8);
    f.setData(std::vector<uint8_t>(32, 0x55));
    emit(pd, "imgframe", 0, f);
    emit(pd, "encodedframe", 1, dai::EncodedFrame());
    dai::IMUData imu;
    imu.packets.resize(2);
    emit(pd, "imudata", 2, imu);
    emit(pd, "imgannotations", 3, dai::ImgAnnotations());
    dai::ImgDetections det;
    det.detections.resize(2);
    emit(pd, "imgdetections", 4, det);
    emit(pd, "spatialimgdetections", 5, dai::SpatialImgDetections());
    emit(pd, "nndata", 6, dai::NNData());
    emit(pd, "segmentationmask", 7, dai::SegmentationMask());
    emit(pd, "pointcloud", 8, dai::PointCloudData());
    emit(pd, "rgbd", 9, dai::RGBDData());
    // mcap: one and three ImgFrame messages, uncompressed and (default) compressed
    for(int variant = 0; variant < 3; ++variant) {
        const std::string path = md + "/imgframes" + std::to_string(variant) + ".mcap";
        dai::utility::ByteRecorder rec;
        rec.init<dai::proto::img_frame::ImgFrame>(
            path, variant == 0 ? dai::RecordConfig::CompressionLevel::NONE : dai::RecordConfig::CompressionLevel::DEFAULT, "frames");
        auto msg = f.serializeProto();
        for(int i = 0; i <= variant; ++i) rec.write(msg);
        rec.close();
    }
    return 0;
}
