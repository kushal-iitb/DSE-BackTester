cmake_minimum_required(VERSION 3.16)
project(pcap_backtester CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-O3 -g -march=native -flto -Wall -Wextra -Wno-unused-parameter)
add_link_options(-flto)

set(DSE_QUILL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../DSE/DSE-TBT/third_party/quill"
    CACHE PATH "Path to vendored quill from the DSE project")

if(NOT EXISTS "${DSE_QUILL_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "quill not found at ${DSE_QUILL_DIR} - set -DDSE_QUILL_DIR=/path/to/DSE/DSE-TBT/third_party/quill")
endif()

add_subdirectory(${DSE_QUILL_DIR} ${CMAKE_BINARY_DIR}/_quill_build EXCLUDE_FROM_ALL)

include_directories(include)

add_library(pcap_bt_core STATIC
    src/logging_object.cpp
    src/pcap_writer.cpp
    src/pcap_reader.cpp
    src/orderbook.cpp
    src/backtester.cpp
)

target_link_libraries(pcap_bt_core PUBLIC quill::quill)

add_executable(pcap_recorder   src/recorder_main.cpp)
add_executable(pcap_backtester src/backtest_main.cpp)
add_executable(gen_test_pcap   src/gen_test_pcap.cpp)

target_link_libraries(pcap_recorder   PRIVATE pcap_bt_core)
target_link_libraries(pcap_backtester PRIVATE pcap_bt_core)
target_link_libraries(gen_test_pcap   PRIVATE pcap_bt_core)
