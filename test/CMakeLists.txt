cmake_minimum_required(VERSION 3.16)

project(test_runner LANGUAGES CXX)

# Warning flags stay inside test/ so host projects are not polluted.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(
        -m64
        -Wall
        -gdwarf-2
        -Wno-unused-parameter
        -Wno-unused-variable
        -Wno-unused-function
        -Wno-unused-but-set-variable
        -Wno-misleading-indentation
        -Wno-class-memaccess
        -Wno-stringop-truncation
        $<$<CXX_COMPILER_ID:Clang>:-Wno-invalid-source-encoding>
    )
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-fwrapv>")
endif()

# 1. Legacy test suite (mainapp based)
file(GLOB LEGACY_TEST_SRCS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*/*.cpp"
)
list(FILTER LEGACY_TEST_SRCS EXCLUDE REGEX ".*/unit/.*")

add_executable(faketest ${LEGACY_TEST_SRCS})
set_target_properties(faketest PROPERTIES OUTPUT_NAME "test")
target_include_directories(faketest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(faketest PRIVATE fengine)
target_compile_features(faketest PRIVATE cxx_std_17)

set(TEST_CASES
    hashmapapp
    compressapp
    inifileapp
    ftrieapp
    fstringapp
    fpoolapp
    fallocapp
    fkeybufferapp
    fmd5app
    fpointapp
)

foreach(tc ${TEST_CASES})
    add_test(NAME "legacy_${tc}" COMMAND faketest ${tc} --once)
    set_tests_properties("legacy_${tc}" PROPERTIES TIMEOUT 60)
endforeach()

# 2. Modern GoogleTest unit tests (optional / offline-friendly)
set(FORGOTTEN_LIB_GTEST_READY FALSE)

if(FORGOTTEN_LIB_ENABLE_GTEST)
    find_package(GTest QUIET)
    if(GTest_FOUND)
        set(FORGOTTEN_LIB_GTEST_READY TRUE)
    elseif(FORGOTTEN_LIB_FETCH_GTEST)
        include(FetchContent)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
        if(TARGET GTest::gtest OR TARGET gtest)
            set(FORGOTTEN_LIB_GTEST_READY TRUE)
        endif()
    else()
        message(STATUS "forgotten-lib: GTest not found; modern unit tests disabled (set FORGOTTEN_LIB_FETCH_GTEST=ON to download)")
    endif()
endif()

if(FORGOTTEN_LIB_GTEST_READY)
    if(TARGET GTest::gtest)
        set(_forgotten_gtest_lib GTest::gtest)
    else()
        set(_forgotten_gtest_lib gtest)
    endif()

    file(GLOB UNIT_TEST_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/unit/*.cpp")
    add_executable(unit_tests ${UNIT_TEST_SRCS})
    target_include_directories(unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(unit_tests PRIVATE fengine ${_forgotten_gtest_lib})
    target_compile_features(unit_tests PRIVATE cxx_std_17)
    add_test(NAME "modern_unit_tests" COMMAND unit_tests)
    set_tests_properties("modern_unit_tests" PROPERTIES TIMEOUT 120)
endif()
