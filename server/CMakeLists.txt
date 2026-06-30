message(STATUS "Configuring AI server modules")

find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavformat
    libavcodec
    libavutil
    libswscale
)

add_executable(ai_server
    app/main.cpp
    decoder/ffmpeg_decoder.cpp
    stream/stream_worker.cpp
)

target_include_directories(ai_server
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ai_server
    PRIVATE
        PkgConfig::FFMPEG
)

set_target_properties(ai_server PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/ai_server/bin"
)
