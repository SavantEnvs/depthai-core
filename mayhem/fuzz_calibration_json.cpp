// Fuzz harness: device calibration / EEPROM JSON (dai::CalibrationHandler::fromJson, EepromDataParser).
#include <cstdint>
#include <exception>
#include <nlohmann/json.hpp>

#include "depthai/device/CalibrationHandler.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    nlohmann::json j = nlohmann::json::parse(data, data + size, nullptr, /*allow_exceptions=*/false);
    if(j.is_discarded()) return -1;  // not JSON
    try {
        dai::CalibrationHandler h = dai::CalibrationHandler::fromJson(j);
        (void)h.eepromToJson();
    } catch(const std::exception&) {
        return -1;  // rejected by the calibration validator
    }
    return 0;
}
