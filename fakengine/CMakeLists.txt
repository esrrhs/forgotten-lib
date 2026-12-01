cmake_minimum_required(VERSION 3.16)

# forgotten-lib headers (legacy directory / target name: fakengine / fengine)
project(FENGINE LANGUAGES C CXX)

add_library(fengine INTERFACE)
add_library(forgotten-lib::fengine ALIAS fengine)

target_include_directories(fengine INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(fengine INTERFACE cxx_std_17)
target_compile_definitions(fengine INTERFACE _USE_MATH_DEFINES)

if(WIN32)
    target_compile_definitions(fengine INTERFACE WIN32 _WIN32 NOMINMAX)
endif()

if(TARGET ZLIB::ZLIB)
    target_compile_definitions(fengine INTERFACE HAVE_ZLIB)
    target_link_libraries(fengine INTERFACE ZLIB::ZLIB)
endif()

if(WIN32)
    target_link_libraries(fengine INTERFACE ws2_32)
else()
    target_link_libraries(fengine INTERFACE
        dl
        pthread
        rt
    )
endif()

if(TARGET ZLIB::ZLIB)
    set(FORGOTTEN_LIB_HAS_ZLIB 1)
else()
    set(FORGOTTEN_LIB_HAS_ZLIB 0)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS fengine EXPORT forgotten-libTargets)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
        PATTERN "CMakeLists.txt" EXCLUDE
        PATTERN "build.sh" EXCLUDE
)

install(EXPORT forgotten-libTargets
    FILE forgotten-libTargets.cmake
    NAMESPACE forgotten-lib::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/forgotten-lib
)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/forgotten-libConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/forgotten-libConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/forgotten-lib
)

set(_forgotten_lib_version "${forgotten-lib_VERSION}")
if(NOT _forgotten_lib_version)
    set(_forgotten_lib_version "1.177")
endif()

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/forgotten-libConfigVersion.cmake
    VERSION ${_forgotten_lib_version}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/forgotten-libConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/forgotten-libConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/forgotten-lib
)
