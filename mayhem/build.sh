#!/usr/bin/env bash
#
# mayhem/build.sh — builds the depthai-core fuzz harnesses and the known-answer self-test.
#
# depthai-core's own build (CMake + vcpkg + device firmware downloads) cannot run offline, so the parts of the
# library that read untrusted data are compiled directly from the checkout, with the sanitizer flags, from
# in-image dependencies (apt -dev packages and /opt/toolchains/deps, see mayhem/Dockerfile). Nothing is fetched.
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
D=/opt/toolchains/deps
XLINK=$D/XLink-a5b18b1
GEN="$SRC/build-fuzz/gen/include"

# Headers CMake would generate (cmake/version.hpp.in, cmake/definitions.hpp.in)
mkdir -p "$GEN/depthai/build"
sed -e 's/\${DEPTHAI_VERSION}/3.0.0/;s/\${PROJECT_VERSION_MAJOR}/3/;s/\${PROJECT_VERSION_MINOR}/0/;s/\${PROJECT_VERSION_PATCH}/0/;s/\${DEPTHAI_PRE_RELEASE_TYPE}//;s/\${DEPTHAI_PRE_RELEASE_VERSION}/0/;s/\${[A-Z_0-9]*}/unknown/' \
    cmake/version.hpp.in > "$GEN/depthai/build/version.hpp"
sed 's/@DEPTHAI_PUBLIC_DEFINITIONS@//' cmake/definitions.hpp.in > "$GEN/depthai/build/definitions.hpp"

# Protobuf messages (DEPTHAI_ENABLE_PROTOBUF): generated like protos/CMakeLists.txt does, from the checkout's protos/.
PROTO_OUT="$GEN/depthai/schemas"
mkdir -p "$PROTO_OUT"
protoc --cpp_out="$PROTO_OUT" -I "$SRC/protos" "$SRC"/protos/*.proto
PROTO_SRCS="$(ls "$PROTO_OUT"/*.pb.cc)"

INC="-I$SRC/include -I$SRC/include/depthai -I$SRC/src -I$GEN -I$GEN/depthai \
 -I$XLINK/src/include -I$XLINK/include -I$D/libnop-ab842f5/src/include -I$D/magic_enum-0.9.7/src/include \
 -I$D/semver-0.3.1/src/include -I/usr/include/eigen3 -DDEPTHAI_TARGET_CORE \
 -I$D/mcap-2.2.0/src/cpp/mcap/include -I$PROTO_OUT -DDEPTHAI_ENABLE_PROTOBUF -DMCAP_STATIC \
 -Wno-missing-template-arg-list-after-template-kw"

# The parts of the library compiled in: all stream datatypes + their serialization, the packet/memory
# plumbing, the calibration (EEPROM) JSON handler, and the H.26x / bspatch parsers.
LIB_SRCS="$(ls src/pipeline/datatype/*.cpp)
src/xlink/XLinkStream.cpp src/xlink/XLinkConnection.cpp
src/utility/Serialization.cpp src/utility/serialization/Common.cpp src/utility/serialization/Datatypes.cpp
src/utility/serialization/Pipeline.cpp src/utility/serialization/Device.cpp src/utility/serialization/Properties.cpp
src/utility/Environment.cpp src/utility/Platform.cpp src/utility/Logging.cpp src/utility/Memory.cpp
src/utility/VectorMemory.cpp src/utility/SharedMemory.cpp src/utility/ProtoSerializable.cpp
src/utility/matrixOps.cpp src/utility/OCVPorts.cpp src/utility/ImageManipImpl.cpp src/utility/EepromDataParser.cpp
src/common/ModelType.cpp src/nn_archive/NNArchive.cpp src/nn_archive/NNArchiveVersionedConfig.cpp src/utility/ArchiveUtil.cpp src/openvino/OpenVINO.cpp src/openvino/BlobReader.cpp
mayhem/h26x_abort.cpp src/device/CalibrationHandler.cpp
src/utility/ProtoSerialize.cpp src/utility/RecordReplay.cpp src/utility/McapImpl.cpp src/utility/Compression.cpp
$PROTO_SRCS
src/capabilities/Capabilities.cpp src/properties/Properties.cpp
src/pipeline/utilities/Alignment/AlignmentUtilities.cpp
mayhem/env_shim.cpp"
export INC

# compile_all <objdir> <flags...>: one object per source, in parallel; always rebuilt, so a re-run is safe.
compile_all() {
  local objdir="$1"; shift
  mkdir -p "$objdir"
  export OBJFLAGS="$*" OBJDIR="$objdir"
  printf '%s\n' $LIB_SRCS | xargs -P "$MAYHEM_JOBS" -I{} bash -c \
    'f={}; $CXX -std=c++17 -c $OBJFLAGS $INC "$f" -o "$OBJDIR/$(echo "$f" | tr / _).o"'
  # bspatch.c only: a valid patch with an empty block does `NULL + 0` (realloc(p, 0) returns NULL, line 147) and `memcpy(new, NULL, 0)`, which
  # UBSan pointer-overflow and nonnull-attribute halt on for every valid seed; relaxed here so the fuzzer gets past it to the real bugs.
  $CC -c $OBJFLAGS -fno-sanitize=pointer-overflow,nonnull-attribute src/bspatch/bspatch.c -I"$SRC/src" -o "$objdir/bspatch.o"
}

LIBS="$XLINK/lib/libXLink.a -lfmt -lbz2 -larchive -lprotobuf -llz4 -lpthread"

# 1) sanitized + SanCov-instrumented library objects (the fuzzed code)
FUZZ_FLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
compile_all "$SRC/build-fuzz/obj" $FUZZ_FLAGS

# 2) harnesses: fuzzer binary + standalone reproducer
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o build-fuzz/lsan_off.o
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o build-fuzz/standalone_main.o
for h in fuzz_stream_message fuzz_h26x fuzz_bspatch fuzz_calibration_json fuzz_nnarchive fuzz_proto_deserialize fuzz_mcap_replay; do
  $CXX -std=c++17 -c $FUZZ_FLAGS $INC "mayhem/$h.cpp" -o "build-fuzz/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "build-fuzz/$h.o" build-fuzz/lsan_off.o build-fuzz/obj/*.o $LIBS -o "$SRC/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "build-fuzz/$h.o" build-fuzz/lsan_off.o build-fuzz/standalone_main.o build-fuzz/obj/*.o $LIBS -o "$SRC/$h-standalone"
done

# 3) the known-answer self-test (mayhem/test.sh runs it), with NORMAL flags: no sanitizers
NORMAL_FLAGS="-O2 $COVERAGE_FLAGS"
compile_all "$SRC/build-tests/obj" $NORMAL_FLAGS
$CXX -std=c++17 -c $NORMAL_FLAGS $INC mayhem/selftest.cpp -o build-tests/selftest.o
$CXX $NORMAL_FLAGS $COVERAGE_FLAGS build-tests/selftest.o build-tests/obj/*.o $LIBS -o "$SRC/build-tests/selftest"
