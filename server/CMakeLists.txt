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

add_executable(ai_server
    app/main.cpp
    decoder/ffmpeg_decoder.cpp
    inference/preprocess.cpp
    inference/tensorrt_detector.cpp
    stream/stream_worker.cpp
    visualization/snapshot_writer.cpp
    websocket/detection_publisher.cpp
    websocket/websocket_server.cpp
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
