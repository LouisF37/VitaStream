#!/bin/bash
# Builds the two libraries of the PS5 engine that VitaSDK does not package, and installs them in it:
# json-c and miniupnpc, at the versions VitaPlay uses. Needed once.
#   VITASDK=/path/to/vitasdk tools/dev/ps5_libs.sh
set -e
: "${VITASDK:?set VITASDK to the folder of the SDK}"
export PATH="$VITASDK/bin:$PATH"
root="$(cd "$(dirname "$0")/../.." && pwd)"
prefix="${PS5_LIBS_PREFIX:-$VITASDK/arm-vita-eabi}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cd "$work"
common=(-DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DCMAKE_POLICY_VERSION_MINIMUM=3.5
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix")

# The answers CMake cannot find by itself: a test program does not link without the Vita's own flags.
git clone -q --depth 1 -c advice.detachedHead=false -b json-c-0.17-20230812 https://github.com/json-c/json-c
cmake -S json-c -B json-c/b "${common[@]}" -DCMAKE_C_FLAGS=-fno-pic -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF \
      -DBUILD_APPS=OFF -DDISABLE_WERROR=ON -DDISABLE_STATIC_FPIC=ON \
      -DHAVE_SNPRINTF=ON -DHAVE_VSNPRINTF=ON -DHAVE_VASPRINTF=ON -DHAVE___THREAD=OFF \
      -DHAVE_DECL_ISINF=ON -DHAVE_DECL_ISNAN=ON -DHAVE_DECL_INFINITY=ON -DHAVE_DECL_NAN=ON > /dev/null
cmake --build json-c/b -j"$(nproc)" --target install > json-c.log 2>&1 || { tail -40 json-c.log; exit 1; }

git clone -q --depth 1 -c advice.detachedHead=false -b miniupnpc_2_3_3 https://github.com/miniupnp/miniupnp
# Position independent code does not link in a Vita app.
sed -i '/CMAKE_POSITION_INDEPENDENT_CODE ON/d' miniupnp/miniupnpc/CMakeLists.txt
cmake -S miniupnp/miniupnpc -B miniupnp/b "${common[@]}" -DNO_GETADDRINFO=ON -DUPNPC_BUILD_SHARED=OFF -DUPNPC_BUILD_STATIC=ON \
      -DUPNPC_BUILD_TESTS=OFF -DUPNPC_BUILD_SAMPLE=OFF \
      -DCMAKE_C_FLAGS="-fno-pic -I$root/ps5/third-party/vita-stubs -Wno-error -DNEED_STRUCT_IP_MREQN" > /dev/null
cmake --build miniupnp/b -j"$(nproc)" --target install > miniupnpc.log 2>&1 || { tail -40 miniupnpc.log; exit 1; }
ls -l "$prefix"/lib/libjson-c.a "$prefix"/lib/libminiupnpc.a
