message(STATUS "Configuring AI server modules")

option(ENABLE_TENSORRT "Enable TensorRT runtime integration for AI server" OFF)

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
find_package(OpenCV REQUIRED COMPONENTS core imgcodecs imgproc)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavformat
    libavcodec
    libavutil
    libswscale
)
pkg_check_modules(SQLITE3 REQUIRED IMPORTED_TARGET sqlite3)

add_library(analysis_job_core STATIC
    behavior/behavior_event_service.cpp
    behavior/behavior_types.cpp
    behavior/temporal_behavior_rule.cpp
    jobs/analysis_job_service.cpp
    persistence/sqlite_behavior_repository.cpp
    persistence/sqlite_job_repository.cpp
    persistence/sqlite_schema_migrator.cpp
    product/mock_analysis_pipeline.cpp
)

target_include_directories(analysis_job_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(analysis_job_core
    PUBLIC
        PkgConfig::SQLITE3
        Threads::Threads
)

add_executable(image_job_server
    app/image_job_main.cpp
    http/image_job_http_server.cpp
    http/multipart_form_data.cpp
    websocket/websocket_auth.cpp
    websocket/websocket_server.cpp
)

target_include_directories(image_job_server
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(image_job_server
    PRIVATE
        analysis_job_core
        ${OpenCV_LIBS}
        Threads::Threads
)

add_executable(ai_server_image_job_probe
    jobs/analysis_job_probe.cpp
)

add_executable(ai_server_behavior_probe
    behavior/behavior_probe.cpp
)

add_executable(ai_server_schema_migration_probe
    persistence/sqlite_schema_migration_probe.cpp
)

add_executable(ai_server_websocket_auth_probe
    websocket/websocket_auth.cpp
    websocket/websocket_auth_probe.cpp
)

target_include_directories(ai_server_websocket_auth_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ai_server_behavior_probe PRIVATE analysis_job_core)
target_link_libraries(ai_server_schema_migration_probe PRIVATE analysis_job_core)

target_link_libraries(ai_server_image_job_probe
    PRIVATE
        analysis_job_core
)

add_executable(ai_server_image_job_http_probe
    http/image_job_http_probe.cpp
    http/image_job_http_server.cpp
    http/multipart_form_data.cpp
)

add_executable(ai_server_edge_upload_compatibility_probe
    http/edge_image_job_compatibility_probe.cpp
    http/image_job_http_server.cpp
    http/multipart_form_data.cpp
    ${CMAKE_SOURCE_DIR}/edge/upload/image_upload_client.cpp
)

target_include_directories(ai_server_edge_upload_compatibility_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/edge
)

target_link_libraries(ai_server_edge_upload_compatibility_probe
    PRIVATE
        analysis_job_core
        ${OpenCV_LIBS}
        Threads::Threads
)

target_include_directories(ai_server_image_job_http_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ai_server_image_job_http_probe
    PRIVATE
        analysis_job_core
        ${OpenCV_LIBS}
        Threads::Threads
)

set_target_properties(image_job_server ai_server_image_job_probe ai_server_behavior_probe
    ai_server_schema_migration_probe
    ai_server_websocket_auth_probe
    ai_server_image_job_http_probe ai_server_edge_upload_compatibility_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/ai_server/bin"
)

add_custom_target(ai_server_web ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_DEPLOY_DIR}/ai_server/web"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/client/web/index.html"
            "${PROJECT_DEPLOY_DIR}/ai_server/web/index.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/client/web/styles.css"
            "${PROJECT_DEPLOY_DIR}/ai_server/web/styles.css"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/client/web/app.js"
            "${PROJECT_DEPLOY_DIR}/ai_server/web/app.js"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/client/web/api_contract.js"
            "${PROJECT_DEPLOY_DIR}/ai_server/web/api_contract.js"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/client/web/preview.html"
            "${PROJECT_DEPLOY_DIR}/ai_server/web/preview.html"
    DEPENDS
            "${CMAKE_SOURCE_DIR}/client/web/index.html"
            "${CMAKE_SOURCE_DIR}/client/web/styles.css"
            "${CMAKE_SOURCE_DIR}/client/web/app.js"
            "${CMAKE_SOURCE_DIR}/client/web/api_contract.js"
            "${CMAKE_SOURCE_DIR}/client/web/preview.html"
    COMMENT "Packaging behavior dashboard"
)

set(AI_SERVER_STREAM_SAMPLER_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/rtsp_frame_sampler.sh"
)
set(AI_SERVER_STREAM_SAMPLER_DEPLOY
    "${PROJECT_DEPLOY_DIR}/ai_server/bin/rtsp_frame_sampler"
)

add_custom_target(ai_server_runtime_scripts ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_DEPLOY_DIR}/ai_server/bin"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${AI_SERVER_STREAM_SAMPLER_SOURCE}"
            "${AI_SERVER_STREAM_SAMPLER_DEPLOY}"
    COMMAND chmod +x "${AI_SERVER_STREAM_SAMPLER_DEPLOY}"
    BYPRODUCTS "${AI_SERVER_STREAM_SAMPLER_DEPLOY}"
    DEPENDS "${AI_SERVER_STREAM_SAMPLER_SOURCE}"
    COMMENT "Packaging RTSP frame sampler"
    VERBATIM
)

add_custom_target(ai_server_rtsp_frame_sampler_probe
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/rtsp_frame_sampler_probe.sh"
    DEPENDS
        "${AI_SERVER_STREAM_SAMPLER_SOURCE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/rtsp_frame_sampler_probe.sh"
    COMMENT "Probing RTSP frame sampler multipart submission"
    VERBATIM
)

add_executable(ai_server
    app/main.cpp
    alarm/roi_intrusion_rule.cpp
    decoder/ffmpeg_decoder.cpp
    inference/preprocess.cpp
    inference/tensorrt_detector.cpp
    stream/stream_worker.cpp
    tracking/byte_tracker.cpp
    visualization/snapshot_writer.cpp
    websocket/detection_publisher.cpp
    websocket/websocket_auth.cpp
    websocket/websocket_server.cpp
)

add_executable(ai_server_tracking_alarm_probe
    tracking/tracking_alarm_probe.cpp
    tracking/byte_tracker.cpp
    alarm/roi_intrusion_rule.cpp
    websocket/detection_publisher.cpp
    websocket/websocket_auth.cpp
    websocket/websocket_server.cpp
)

target_include_directories(ai_server_tracking_alarm_probe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ai_server_tracking_alarm_probe
    PRIVATE
        Threads::Threads
)

set_target_properties(ai_server_tracking_alarm_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/ai_server/bin"
)

target_include_directories(ai_server
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ai_server
    PRIVATE
        PkgConfig::FFMPEG
        ${OpenCV_LIBS}
        Threads::Threads
)

target_compile_definitions(ai_server
    PRIVATE
        SVSS_ENABLE_TENSORRT=$<BOOL:${ENABLE_TENSORRT}>
)

if(ENABLE_TENSORRT)
    find_path(TENSORRT_INCLUDE_DIR NvInfer.h
        PATHS /usr/include /usr/include/x86_64-linux-gnu /usr/local/cuda/include
    )
    find_library(TENSORRT_LIB nvinfer
        PATHS /usr/lib /usr/lib/x86_64-linux-gnu /usr/local/cuda/lib64
    )
    find_path(CUDA_RUNTIME_INCLUDE_DIR cuda_runtime_api.h
        PATHS
            /usr/local/cuda/include
            /usr/local/cuda/targets/x86_64-linux/include
            /usr/local/cuda-12.1/include
            /usr/local/cuda-12.1/targets/x86_64-linux/include
            /usr/include
            /usr/include/x86_64-linux-gnu
    )
    find_library(CUDA_RUNTIME_LIB cudart
        PATHS
            /usr/local/cuda/lib64
            /usr/local/cuda/targets/x86_64-linux/lib
            /usr/local/cuda-12.1/lib64
            /usr/local/cuda-12.1/targets/x86_64-linux/lib
            /usr/lib
            /usr/lib/x86_64-linux-gnu
    )
    if(NOT TENSORRT_INCLUDE_DIR OR NOT TENSORRT_LIB OR
       NOT CUDA_RUNTIME_INCLUDE_DIR OR NOT CUDA_RUNTIME_LIB)
        message(FATAL_ERROR "TensorRT or CUDA runtime headers/libraries not found")
    endif()
    target_include_directories(ai_server PRIVATE
        ${TENSORRT_INCLUDE_DIR}
        ${CUDA_RUNTIME_INCLUDE_DIR}
    )
    target_link_libraries(ai_server PRIVATE
        ${TENSORRT_LIB}
        ${CUDA_RUNTIME_LIB}
    )
endif()

set_target_properties(ai_server PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/ai_server/bin"
)
