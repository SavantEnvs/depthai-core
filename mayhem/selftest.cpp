// Known-answer self-test for the pieces the harnesses fuzz, built with the project's NORMAL flags (no sanitizers).
// Prints one "PASS <name>" / "FAIL <name>" line per check; mayhem/test.sh counts them.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "depthai/device/CalibrationHandler.hpp"
#include "depthai/pipeline/datatype/ImgFrame.hpp"
#include "depthai/pipeline/datatype/StreamMessageParser.hpp"
#include "utility/H26xParsers.hpp"

extern "C" {
#include "bspatch/bspatch.h"
}

// bsdiff patch turning "hello world" into "hello there"
static const unsigned char kPatch[] = {66,83,68,73,70,70,52,48,41,0,0,0,0,0,0,0,45,0,0,0,0,0,0,0,11,0,0,0,0,0,0,0,66,90,104,57,49,65,89,38,83,89,67,93,243,237,0,0,2,96,0,64,8,8,0,32,0,48,204,12,245,5,206,46,228,138,112,161,32,134,187,231,218,66,90,104,57,49,65,89,38,83,89,132,103,161,112,0,0,0,64,0,241,0,8,34,32,0,34,30,166,16,134,0,53,14,91,226,238,72,167,10,18,16,140,244,46,0,66,90,104,57,23,114,69,56,80,144,0,0,0,0};

static void check(const char* name, bool ok) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
}

static std::shared_ptr<dai::ImgFrame> roundTrip(const dai::ImgFrame& f, const std::vector<uint8_t>& payload) {
    auto bytes = payload;
    const auto meta = dai::StreamMessageParser::serializeMetadata(f);
    bytes.insert(bytes.end(), meta.begin(), meta.end());
    return std::dynamic_pointer_cast<dai::ImgFrame>(dai::StreamMessageParser::parseMessage(bytes));
}

int main() {
    // H.264: three NAL units (P, B, IDR/I slices)
    const std::vector<uint8_t> h264 = {0, 0, 1, 0x41, 0x98, 0x80, 0, 0, 1, 0x41, 0x9C, 0x80, 0, 0, 1, 0x65, 0x88, 0x80};
    const auto types = dai::utility::getTypesH264(h264, false);
    check("h264_slice_types", types.size() == 3 && types[0] == dai::utility::SliceType::P && types[1] == dai::utility::SliceType::B
                                  && types[2] == dai::utility::SliceType::I);
    check("h264_break_on_first", dai::utility::getTypesH264(h264, true).size() == 1);
    check("h264_garbage_has_no_slices", dai::utility::getTypesH264({1, 2, 3, 4}, false).empty());

    // bspatch
    const uint8_t oldFile[] = "hello world";
    const int64_t newSize = bspatch_mem_get_newsize(kPatch, sizeof(kPatch));
    check("bspatch_newsize", newSize == 11);
    std::vector<uint8_t> out(newSize > 0 ? static_cast<size_t>(newSize) : 1);
    const int rc = bspatch_mem(oldFile, 11, kPatch, sizeof(kPatch), out.data());
    check("bspatch_result", rc == 0 && std::memcmp(out.data(), "hello there", 11) == 0);
    check("bspatch_rejects_bad_magic", [&] {
        unsigned char bad[sizeof(kPatch)];
        std::memcpy(bad, kPatch, sizeof(kPatch));
        bad[0] = 'X';
        return bspatch_mem_get_newsize(bad, sizeof(bad)) == -1;
    }());

    // ImgFrame through the stream-packet parser
    {
        dai::ImgFrame f;
        f.setSize(8, 4).setType(dai::ImgFrame::Type::GRAY8).setStride(8);
        auto g = roundTrip(f, std::vector<uint8_t>(32, 7));
        check("imgframe_roundtrip", g && g->getWidth() == 8 && g->getHeight() == 4 && g->getStride() == 8 && g->getType() == dai::ImgFrame::Type::GRAY8
                                        && g->getData().size() == 32 && g->getData()[0] == 7);
        check("imgframe_plane_height", g && g->getPlaneHeight() == 4);
    }
    {
        dai::ImgFrame f;  // unsized: stride 0 (division by zero fixed in 4e50f63509)
        auto g = roundTrip(f, {});
        check("imgframe_unsized_plane_height", g && g->getStride() == 0 && g->getPlaneHeight() == 0);
    }
    {
        bool threw = false;
        try {
            dai::StreamMessageParser::parseMessage(std::vector<uint8_t>{1, 2, 3});
        } catch(const std::exception&) {
            threw = true;
        }
        check("parse_rejects_short_packet", threw);
    }

    // Calibration JSON
    {
        dai::EepromData e;
        e.version = 7;
        e.boardName = "OAK-D";
        const auto j = dai::CalibrationHandler(e, false).eepromToJson();
        const auto h = dai::CalibrationHandler::fromJson(j, false);
        check("calibration_json_roundtrip", h.getEepromData().boardName == "OAK-D" && h.getEepromData().version == 7);
    }
    return 0;
}
