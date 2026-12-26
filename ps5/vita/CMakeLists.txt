# The PS5 engine of VitaStream: VitaPlay's engine, chiaki and the libraries only they
# use, joined into one object file (ps5_engine.o) for the app at the root of the
# repository to link.
#
# One object, and everything in it local but the calls of ../api/ps5_engine.h, because
# the two engines come from two apps: both have a config_parse(), a decoder_info, an
# h264bitstream, and the PS5 one needs its own curl (the SDK's fails on PlayStation's
# servers) while the PC one uses the SDK's. What both share is left for the last link:
# vita2d, OpenSSL, Opus, zlib, pthread, libc and the system's calls.

include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

file(GLOB ENGINE_SOURCES CONFIGURE_DEPENDS src/*.c src/ui/*.c src/bridge/*.c)

add_library(ps5-vita STATIC
    ${ENGINE_SOURCES}
    third_party/tomlc99/toml.c
    third_party/h264-bitstream/h264_nal.c
    third_party/h264-bitstream/h264_sei.c
    third_party/h264-bitstream/h264_stream.c
    ../third-party/vita-stubs/posix_stubs.c
)
target_include_directories(ps5-vita PRIVATE
    ../api
    include
    third_party
    third_party/h264-bitstream
    ../../third_party/libvita2d
)
# The public "PlayStation App" client of the sign-in: it names the app, not a player
# (docs/psn.md). Settings of the log: always on, as in VitaPlay's builds.
file(STRINGS ../psn_client.txt PSN_CLIENT REGEX "^[A-Z]")
foreach(line ${PSN_CLIENT})
    if(line MATCHES "^([A-Z_]+)=(.*)$")
        set(PSN_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif()
endforeach()
target_compile_definitions(ps5-vita PRIVATE
    VITARPS5_PSN_OAUTH_CLIENT_ID="${PSN_CLIENT_ID}"
    VITARPS5_PSN_OAUTH_CLIENT_SECRET="${PSN_CLIENT_SECRET}"
    VITARPS5_DEFAULT_LOG_PROFILE=VITA_LOG_PROFILE_FULL
    VITARPS5_LOGGING_DEFAULT_ENABLED=1
    VITARPS5_LOGGING_DEFAULT_FORCE_ERRORS=1
    VITARPS5_FORCE_LOGGING=1
    VITARPS5_LOGGING_DEFAULT_QUEUE_DEPTH=512
    VITARPS5_LOGGING_DEFAULT_PATH="ux0:data/vitastream/ps5/logs/ps5.txt"
    VITARPS5_ALLOW_RUNTIME_LOGGING_CONFIG=0
    VITARPS5_DEBUG_TOOLS=0
)
# The version and the build, given by the app (../../CMakeLists.txt).
if(VITASTREAM_VERSION)
    target_compile_definitions(ps5-vita PRIVATE
        VITASTREAM_VERSION="${VITASTREAM_VERSION}"
        VITARPS5_BUILD_GIT_COMMIT="${VITASTREAM_COMMIT}"
        VITARPS5_BUILD_GIT_BRANCH="${VITASTREAM_BRANCH}")
endif()
target_link_libraries(ps5-vita chiaki-lib)

# The calls the app may use; the others become local.
set(ENGINE_OBJECT ${CMAKE_BINARY_DIR}/ps5_engine.o)
add_custom_command(OUTPUT ${ENGINE_OBJECT}
    COMMAND ${CMAKE_COMMAND}
        -DOUT=${ENGINE_OBJECT}
        -DAPI=${CMAKE_CURRENT_SOURCE_DIR}/../api/ps5_engine.h
        -DLINKER=${CMAKE_LINKER} -DOBJCOPY=${CMAKE_OBJCOPY}
        "-DWHOLE=$<TARGET_FILE:ps5-vita>"
        "-DLIBS=$<TARGET_FILE:chiaki-lib>|$<TARGET_FILE:CURL::libcurl_static>|$<TARGET_FILE:protobuf-nanopb-static>|$<TARGET_FILE:jerasure>|$<TARGET_FILE:gf_complete>|${JSON_C_LIBRARY}|${MINIUPNPC_LIBRARY}"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/join.cmake
    DEPENDS ps5-vita chiaki-lib ../api/ps5_engine.h join.cmake
    VERBATIM)
add_custom_target(ps5-engine ALL DEPENDS ${ENGINE_OBJECT})
