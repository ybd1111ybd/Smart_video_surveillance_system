message(STATUS "Configuring Qt client modules")

set(CMAKE_AUTOMOC ON)

find_package(Threads REQUIRED)
find_package(Qt5 REQUIRED COMPONENTS Widgets)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavformat
    libavcodec
    libavutil
    libswscale
)

add_executable(qt_client_ws_probe
    net/websocket_receiver.cpp
    protocol/detection_message.cpp
)

target_include_directories(qt_client_ws_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(qt_client_ws_probe
    PRIVATE
        Threads::Threads
)

set_target_properties(qt_client_ws_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/qt_client/bin"
)

add_executable(qt_client_detection_parser_probe
    protocol/detection_message_probe.cpp
    protocol/detection_message.cpp
)

target_include_directories(qt_client_detection_parser_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

set_target_properties(qt_client_detection_parser_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/qt_client/bin"
)

add_executable(qt_client_rtsp_probe
    video/rtsp_probe.cpp
    video/rtsp_frame_reader.cpp
)

target_include_directories(qt_client_rtsp_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(qt_client_rtsp_probe
    PRIVATE
        PkgConfig::FFMPEG
)

set_target_properties(qt_client_rtsp_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/qt_client/bin"
)

add_executable(qt_client_overlay_probe
    overlay/overlay_probe.cpp
    overlay/overlay_mapper.cpp
    protocol/detection_message.cpp
)

target_include_directories(qt_client_overlay_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

set_target_properties(qt_client_overlay_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/qt_client/bin"
)

add_executable(qt_client_ui_probe
    ui/ui_probe.cpp
    ui/frame_cache.cpp
    ui/video_overlay_widget.cpp
    ui/video_frame_worker.cpp
    net/detection_ws_client.cpp
    video/rtsp_frame_reader.cpp
    video/video_frame_source.cpp
    overlay/overlay_mapper.cpp
    protocol/detection_message.cpp
)

add_executable(qt_client_frame_alignment_probe
    ui/frame_alignment_probe.cpp
    ui/frame_cache.cpp
    overlay/overlay_mapper.cpp
    protocol/detection_message.cpp
)

target_include_directories(qt_client_frame_alignment_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(qt_client_frame_alignment_probe
    PRIVATE
        Qt5::Widgets
)

set_target_properties(qt_client_frame_alignment_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/qt_client/bin"
)

target_include_directories(qt_client_ui_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(qt_client_ui_probe
    PRIVATE
        Threads::Threads
        Qt5::Widgets
        PkgConfig::FFMPEG
)

set_target_properties(qt_client_ui_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/qt_client/bin"
)
