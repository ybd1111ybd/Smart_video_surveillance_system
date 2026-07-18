message(STATUS "Configuring edge modules")

find_package(Threads REQUIRED)

add_library(edge_upload_core STATIC
    upload/image_upload_client.cpp
    upload/upload_queue.cpp
)

target_include_directories(edge_upload_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(edge_upload_core
    PUBLIC
        Threads::Threads
)

add_executable(edge_image_uploader
    upload/uploader_main.cpp
)

target_link_libraries(edge_image_uploader
    PRIVATE
        edge_upload_core
)

if(CMAKE_CROSSCOMPILING)
    set(EDGE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin")
else()
    set(EDGE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/edge/bin")
    message(STATUS "Host edge binaries stay in ${EDGE_RUNTIME_OUTPUT_DIRECTORY}; "
                   "only cross-compiled ARM binaries belong in deploy/edge_imx6ull/bin")
endif()

set_target_properties(edge_image_uploader PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${EDGE_RUNTIME_OUTPUT_DIRECTORY}"
)

if(NOT CMAKE_CROSSCOMPILING)
    add_executable(edge_upload_queue_probe
        upload/upload_queue_probe.cpp
    )

    target_link_libraries(edge_upload_queue_probe
        PRIVATE
            edge_upload_core
    )

    set_target_properties(edge_upload_queue_probe PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${EDGE_RUNTIME_OUTPUT_DIRECTORY}"
    )
endif()

set(EDGE_CAPTURE_SNAPSHOT_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/capture_snapshot.sh"
)
set(EDGE_STREAM_REALTIME_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/stream_realtime.sh"
)
set(EDGE_CAMERA_LOCK_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/camera_lock.sh"
)
set(EDGE_REALTIME_SUPERVISOR_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/realtime_supervisor.sh"
)
set(EDGE_CAPTURE_AND_ENQUEUE_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/capture_and_enqueue.sh"
)
set(EDGE_UPLOAD_DAEMON_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/upload_daemon.sh"
)
set(EDGE_UPLOAD_SUPERVISOR_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/upload_supervisor.sh"
)
set(EDGE_BEHAVIOR_SCHEDULER_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/behavior_capture_scheduler.sh"
)
set(EDGE_WIFI_MANAGER_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/wifi_manager.sh"
)
set(EDGE_WIFI_SUPERVISOR_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/wifi_supervisor.sh"
)
set(EDGE_WIFI_CONFIG_SOURCE
    "${CMAKE_SOURCE_DIR}/configs/edge-wifi.env.example"
)
set(EDGE_CAPTURE_SNAPSHOT_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_capture_snapshot"
)
set(EDGE_STREAM_REALTIME_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_stream_realtime"
)
set(EDGE_CAMERA_LOCK_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/camera_lock.sh"
)
set(EDGE_REALTIME_SUPERVISOR_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_realtime_supervisor"
)
set(EDGE_CAPTURE_AND_ENQUEUE_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_capture_and_enqueue"
)
set(EDGE_UPLOAD_DAEMON_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_upload_daemon"
)
set(EDGE_UPLOAD_SUPERVISOR_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_upload_supervisor"
)
set(EDGE_BEHAVIOR_SCHEDULER_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_behavior_capture_scheduler"
)
set(EDGE_WIFI_MANAGER_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_wifi_manager"
)
set(EDGE_WIFI_SUPERVISOR_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_wifi_supervisor"
)
set(EDGE_WIFI_CONFIG_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/config/edge-wifi.env.example"
)
set(EDGE_WIFI_INIT_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/init.d/smart-video-edge-wifi"
)

add_custom_target(edge_scripts ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_CAPTURE_SNAPSHOT_SOURCE}"
            "${EDGE_CAPTURE_SNAPSHOT_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_STREAM_REALTIME_SOURCE}"
            "${EDGE_STREAM_REALTIME_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_CAMERA_LOCK_SOURCE}"
            "${EDGE_CAMERA_LOCK_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_REALTIME_SUPERVISOR_SOURCE}"
            "${EDGE_REALTIME_SUPERVISOR_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_CAPTURE_AND_ENQUEUE_SOURCE}"
            "${EDGE_CAPTURE_AND_ENQUEUE_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_UPLOAD_DAEMON_SOURCE}"
            "${EDGE_UPLOAD_DAEMON_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_UPLOAD_SUPERVISOR_SOURCE}"
            "${EDGE_UPLOAD_SUPERVISOR_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_BEHAVIOR_SCHEDULER_SOURCE}"
            "${EDGE_BEHAVIOR_SCHEDULER_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_WIFI_MANAGER_SOURCE}"
            "${EDGE_WIFI_MANAGER_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_WIFI_SUPERVISOR_SOURCE}"
            "${EDGE_WIFI_SUPERVISOR_DEPLOY}"
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "${PROJECT_DEPLOY_DIR}/edge_imx6ull/config"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_WIFI_CONFIG_SOURCE}"
            "${EDGE_WIFI_CONFIG_DEPLOY}"
    COMMAND chmod +x
            "${EDGE_CAPTURE_SNAPSHOT_DEPLOY}"
            "${EDGE_STREAM_REALTIME_DEPLOY}"
            "${EDGE_REALTIME_SUPERVISOR_DEPLOY}"
            "${EDGE_CAPTURE_AND_ENQUEUE_DEPLOY}"
            "${EDGE_UPLOAD_DAEMON_DEPLOY}"
            "${EDGE_UPLOAD_SUPERVISOR_DEPLOY}"
            "${EDGE_BEHAVIOR_SCHEDULER_DEPLOY}"
            "${EDGE_WIFI_MANAGER_DEPLOY}"
            "${EDGE_WIFI_SUPERVISOR_DEPLOY}"
            "${EDGE_WIFI_INIT_DEPLOY}"
    BYPRODUCTS
            "${EDGE_CAPTURE_SNAPSHOT_DEPLOY}"
            "${EDGE_STREAM_REALTIME_DEPLOY}"
            "${EDGE_CAMERA_LOCK_DEPLOY}"
            "${EDGE_REALTIME_SUPERVISOR_DEPLOY}"
            "${EDGE_CAPTURE_AND_ENQUEUE_DEPLOY}"
            "${EDGE_UPLOAD_DAEMON_DEPLOY}"
            "${EDGE_UPLOAD_SUPERVISOR_DEPLOY}"
            "${EDGE_BEHAVIOR_SCHEDULER_DEPLOY}"
            "${EDGE_WIFI_MANAGER_DEPLOY}"
            "${EDGE_WIFI_SUPERVISOR_DEPLOY}"
            "${EDGE_WIFI_CONFIG_DEPLOY}"
    DEPENDS
            "${EDGE_CAPTURE_SNAPSHOT_SOURCE}"
            "${EDGE_STREAM_REALTIME_SOURCE}"
            "${EDGE_CAMERA_LOCK_SOURCE}"
            "${EDGE_REALTIME_SUPERVISOR_SOURCE}"
            "${EDGE_CAPTURE_AND_ENQUEUE_SOURCE}"
            "${EDGE_UPLOAD_DAEMON_SOURCE}"
            "${EDGE_UPLOAD_SUPERVISOR_SOURCE}"
            "${EDGE_BEHAVIOR_SCHEDULER_SOURCE}"
            "${EDGE_WIFI_MANAGER_SOURCE}"
            "${EDGE_WIFI_SUPERVISOR_SOURCE}"
            "${EDGE_WIFI_CONFIG_SOURCE}"
            "${EDGE_WIFI_INIT_DEPLOY}"
    COMMENT "Packaging edge runtime scripts"
    VERBATIM
)

if(NOT CMAKE_CROSSCOMPILING)
    add_custom_target(edge_behavior_capture_scheduler_probe
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/behavior_capture_scheduler_probe.sh"
        DEPENDS
            "${EDGE_BEHAVIOR_SCHEDULER_SOURCE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/behavior_capture_scheduler_probe.sh"
        COMMENT "Probing coordinated realtime pause and snapshot capture"
        VERBATIM
    )

    add_custom_target(edge_wifi_manager_probe
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/wifi_manager_probe.sh"
        DEPENDS
            "${EDGE_WIFI_MANAGER_SOURCE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/wifi_manager_probe.sh"
        COMMENT "Probing ConnMan WiFi provisioning and status checks"
        VERBATIM
    )

    add_custom_target(edge_wifi_supervisor_probe
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/wifi_supervisor_probe.sh"
        DEPENDS
            "${EDGE_WIFI_SUPERVISOR_SOURCE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/wifi_supervisor_probe.sh"
        COMMENT "Probing persistent WiFi disconnect recovery"
        VERBATIM
    )
endif()
