cmake_minimum_required(VERSION 3.16)

project(SmartVideoSurveillanceSystem LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_EDGE "Configure i.MX6ULL edge target" OFF)
option(BUILD_SERVER "Configure AI server target" OFF)
option(BUILD_CLIENT "Configure Qt client target" OFF)

set(PROJECT_DEPLOY_DIR "${CMAKE_SOURCE_DIR}/deploy" CACHE PATH "Deployment output directory")

if(BUILD_EDGE)
    add_subdirectory(edge)
endif()

if(BUILD_SERVER)
    add_subdirectory(server)
endif()

if(BUILD_CLIENT)
    add_subdirectory(client)
endif()

