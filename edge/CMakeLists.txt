message(STATUS "Configuring edge modules")

set(EDGE_CAPTURE_SNAPSHOT_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/scripts/capture_snapshot.sh"
)
set(EDGE_CAPTURE_SNAPSHOT_DEPLOY
    "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin/edge_capture_snapshot"
)

add_custom_target(edge_scripts ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "${PROJECT_DEPLOY_DIR}/edge_imx6ull/bin"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${EDGE_CAPTURE_SNAPSHOT_SOURCE}"
            "${EDGE_CAPTURE_SNAPSHOT_DEPLOY}"
    COMMAND chmod +x "${EDGE_CAPTURE_SNAPSHOT_DEPLOY}"
    BYPRODUCTS "${EDGE_CAPTURE_SNAPSHOT_DEPLOY}"
    DEPENDS "${EDGE_CAPTURE_SNAPSHOT_SOURCE}"
    COMMENT "Packaging edge snapshot scripts"
    VERBATIM
)
