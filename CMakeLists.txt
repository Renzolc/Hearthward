cmake_minimum_required(VERSION 3.21)
project(RenzoHearthward VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(COMMONLIB_PATH "" CACHE PATH "CommonLibSSE-NG root")
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${COMMONLIB_PATH}" _commonlibsse)
include("${COMMONLIB_PATH}/cmake/CommonLibSSE.cmake")

add_commonlibsse_plugin(${PROJECT_NAME}
    NAME "Renzo-Hearthward"
    AUTHOR "Renzo"
    VERSION ${PROJECT_VERSION}
    USE_ADDRESS_LIBRARY
    SOURCES
        src/main.cpp
        src/Settings.cpp
        src/Lair.cpp
        src/Ground.cpp
        src/Terrain.cpp
        src/Warmth.cpp
        src/Unlocks.cpp
)
set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "Renzo-Hearthward")
target_precompile_headers(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h")
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE "HW_VERSION_STRING=\"${PROJECT_VERSION}\"")
