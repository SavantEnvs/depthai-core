// No-device environment shim for the in-process harnesses. dai::initialize() (src/utility/Initialization.cpp)
// brings up logging, telemetry and the device firmware resources; the packet parsers never need them, so
// XLinkConnection.cpp's calls to it are satisfied by a no-op.
namespace dai {
bool initialize() {
    return true;
}
}  // namespace dai
