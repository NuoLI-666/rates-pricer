cmake_minimum_required(VERSION 3.20)
project(rates_pricer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(RP_BUILD_TESTS "Build GoogleTest unit tests" ON)
option(RP_BUILD_BENCH "Build Google Benchmark executables" ON)
option(RP_BUILD_PYTHON "Build the pybind11 Python module" ON)
option(RP_BUILD_EXAMPLES "Build example programs" ON)

find_package(Threads REQUIRED)

file(GLOB RP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(rates_pricer STATIC ${RP_SOURCES})
target_include_directories(rates_pricer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(rates_pricer PUBLIC Threads::Threads)
if(MSVC)
  target_compile_options(rates_pricer PRIVATE /W4)
else()
  target_compile_options(rates_pricer PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(FetchContent)

if(RP_BUILD_TESTS)
  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
    GIT_SHALLOW TRUE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
  enable_testing()
  file(GLOB RP_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/*.cpp)
  add_executable(rp_tests ${RP_TEST_SOURCES})
  target_link_libraries(rp_tests PRIVATE rates_pricer GTest::gtest_main)
  target_compile_definitions(rp_tests PRIVATE RP_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
  include(GoogleTest)
  gtest_discover_tests(rp_tests)
endif()

if(RP_BUILD_BENCH)
  FetchContent_Declare(benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG v1.9.1
    GIT_SHALLOW TRUE)
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(benchmark)
  add_executable(rp_bench bench/bench_main.cpp)
  target_link_libraries(rp_bench PRIVATE rates_pricer benchmark::benchmark)
  target_compile_definitions(rp_bench PRIVATE RP_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
endif()

if(RP_BUILD_EXAMPLES)
  add_executable(risk_report examples/risk_report.cpp)
  target_link_libraries(risk_report PRIVATE rates_pricer)
  add_executable(make_portfolio examples/make_portfolio.cpp)
  target_link_libraries(make_portfolio PRIVATE rates_pricer)
endif()

if(RP_BUILD_PYTHON)
  find_package(Python3 COMPONENTS Interpreter Development.Module REQUIRED)
  execute_process(COMMAND ${Python3_EXECUTABLE} -m pybind11 --cmakedir
                  OUTPUT_VARIABLE pybind11_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
  find_package(pybind11 CONFIG REQUIRED)
  pybind11_add_module(pyrates python/bindings.cpp)
  target_link_libraries(pyrates PRIVATE rates_pricer)
endif()
