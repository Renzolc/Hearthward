cmake_minimum_required(VERSION 3.21)
project(Hearthward VERSION 0.53.14 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(COMMONLIB_PATH "" CACHE PATH "CommonLibSSE-NG root")
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory("${COMMONLIB_PATH}" _commonlibsse)
include("${COMMONLIB_PATH}/cmake/CommonLibSSE.cmake")

add_commonlibsse_plugin(${PROJECT_NAME}
    NAME "Hearthward"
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
        src/Blessings.cpp
        src/Integrations.cpp
        src/Shrines.cpp
        src/Missives.cpp
        src/Quota.cpp
        src/CampWell.cpp
        src/Bundles.cpp
        src/Sites.cpp
        src/CampingXP.cpp
        src/DevShots.cpp
        src/TestMode.cpp
        src/Menu.cpp
        src/NavmeshBridge.cpp
        src/Arrange.cpp
        src/Sounds.cpp
        src/WardFx.cpp
)
set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "Hearthward")
target_precompile_headers(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h")
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
# 0.7.0: SKSE Menu Framework 3 API header (LGPL-2.1, QTR-Modding/SKSE-Menu-Framework-3-API); loads the framework at run time, no link library.
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/skse-menu-framework")
target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE "HW_VERSION_STRING=\"${PROJECT_VERSION}\"")

# SkyBuild terrain port (GPL-3.0-or-later, (c) Sokco; modified by Renzo) with
# MC33++ (MIT, David E. Vega M.) and MinHook (BSD-2-Clause, Tsuda Kageyu).
add_library(HWMinHook STATIC
    third_party/minhook/src/buffer.c
    third_party/minhook/src/hook.c
    third_party/minhook/src/trampoline.c
    third_party/minhook/src/hde/hde64.c)
target_compile_definitions(HWMinHook PRIVATE HW_MINHOOK_NO_FREEZE)
target_include_directories(HWMinHook PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook/include")

add_library(HWMC33 STATIC third_party/mc33/source/libMC33++.cpp)
target_include_directories(HWMC33 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mc33/include")
target_compile_definitions(HWMC33 PUBLIC MC33_DOUBLE_PRECISION=1 MC33_NORMAL_NEG=1)
target_compile_options(HWMC33 PRIVATE /EHsc -Wno-everything)

add_library(HWSkyBuildTerrain STATIC
    src/skybuild/terrain/TerrainTool.cpp
    src/skybuild/terrain/NativeTerrainChunk.cpp
    src/skybuild/terrain/LandscapeGeometry.cpp
    src/skybuild/terrain/TerrainMesher.cpp
    src/skybuild/terrain/TerrainGrass.cpp
    src/skybuild/terrain/LegacyGrassCapture.cpp)
target_link_libraries(HWSkyBuildTerrain PUBLIC CommonLibSSE::CommonLibSSE HWMinHook HWMC33)
target_include_directories(HWSkyBuildTerrain PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/skybuild")
target_precompile_headers(HWSkyBuildTerrain PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/skybuild/PCH.h")
target_compile_definitions(HWSkyBuildTerrain PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(HWSkyBuildTerrain PRIVATE /EHsc)
target_link_libraries(${PROJECT_NAME} PRIVATE HWSkyBuildTerrain d3d11 dxgi)
# Recast 1.6.0 (zlib), as SkyBuild uses via vcpkg; vendored in third_party/recast.
file(GLOB HW_RECAST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/recast/Source/*.cpp")
add_library(HWRecast STATIC ${HW_RECAST_SOURCES})
target_include_directories(HWRecast PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/recast/Include")
target_compile_options(HWRecast PRIVATE /EHsc -Wno-everything)

# SkyBuild's runtime navmesh (src/navmesh at upstream 802b7a1), vendored in src/skybuild/navmesh.
file(GLOB_RECURSE HW_NAVMESH_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/skybuild/navmesh/*.cpp")
add_library(HWSkyBuildNavmesh STATIC ${HW_NAVMESH_SOURCES})
target_link_libraries(HWSkyBuildNavmesh PUBLIC CommonLibSSE::CommonLibSSE HWRecast HWSkyBuildTerrain)
target_include_directories(HWSkyBuildNavmesh PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/skybuild")
target_precompile_headers(HWSkyBuildNavmesh PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/skybuild/PCH.h")
target_compile_definitions(HWSkyBuildNavmesh PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(HWSkyBuildNavmesh PRIVATE /EHsc)
target_link_libraries(${PROJECT_NAME} PRIVATE HWSkyBuildNavmesh)

