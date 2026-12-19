cmake_minimum_required(VERSION 3.20)

# CMake initializes Apple deployment defaults during the first project() call.
# Explicit settings and toolchains retain ownership of their target platform.
if (CMAKE_HOST_APPLE AND (NOT CMAKE_SYSTEM_NAME OR CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        AND NOT CMAKE_TOOLCHAIN_FILE AND "$ENV{CMAKE_TOOLCHAIN_FILE}" STREQUAL ""
        AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET AND "$ENV{MACOSX_DEPLOYMENT_TARGET}" STREQUAL "")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment target")
endif ()

project(lib_google_map VERSION 0.1.0 LANGUAGES NONE)

option(HUXERUI_GOOGLEMAP_BUILD_TESTS "Build Google Maps tests" OFF)
if (HUXERUI_GOOGLEMAP_BUILD_TESTS)
    set(HUXERUI_BUILD_TESTING_LIBRARY ON)
endif ()
include("${CMAKE_CURRENT_SOURCE_DIR}/HuxerUIProject.cmake")

set(map_sources src/googlemap.cpp src/camera.cpp src/payload.cpp)
if (ANDROID)
    list(APPEND map_sources platform/android/src/main/cpp/googlemap_android.cpp)
elseif (IOS)
    list(APPEND map_sources platform/ios/src/googlemap_ios.mm)
else ()
    list(APPEND map_sources platform/unsupported/googlemap_unavailable.cpp)
endif ()

huxerui_add_library(huxerui_googlemap
        SOURCES ${map_sources}
        PUBLIC_INCLUDES
            "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
            "$<INSTALL_INTERFACE:include>"
)
add_library(HuxerUI::GoogleMap ALIAS huxerui_googlemap)

if (HUXERUI_LIBRARY_GRAPH_ONLY)
    return()
endif ()

target_compile_features(huxerui_googlemap PUBLIC cxx_std_20)
target_include_directories(huxerui_googlemap PRIVATE src)
set_target_properties(huxerui_googlemap PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(huxerui_googlemap PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8;/W4;/permissive->"
        "$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall;-Wextra;-Wpedantic>"
)
if (TARGET HuxerUI::huxerui_static)
    target_link_libraries(huxerui_googlemap PUBLIC HuxerUI::huxerui_static)
else ()
    target_link_libraries(huxerui_googlemap PUBLIC HuxerUI::huxerui)
endif ()

if (IOS)
    target_compile_options(huxerui_googlemap PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
    set_target_properties(huxerui_googlemap PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON)
    target_link_options(huxerui_googlemap PUBLIC "LINKER:-ObjC")
endif ()

if (HUXERUI_GOOGLEMAP_BUILD_TESTS)
    enable_testing()
    if (NOT TARGET HuxerUI::testing)
        find_package(HuxerUI CONFIG REQUIRED COMPONENTS testing)
    endif ()
    foreach (test IN ITEMS model payload controller)
        add_executable(googlemap_${test}_tests tests/${test}_tests.cpp)
        target_include_directories(googlemap_${test}_tests PRIVATE src)
        target_link_libraries(googlemap_${test}_tests PRIVATE HuxerUI::GoogleMap)
        add_test(NAME googlemap.${test} COMMAND googlemap_${test}_tests)
    endforeach ()
    target_link_libraries(googlemap_controller_tests PRIVATE HuxerUI::testing)
endif ()
