cmake_minimum_required(VERSION 3.20)
project(marketdata_latency_lab VERSION 0.1.0 LANGUAGES CXX)

option(MARKETLAB_ENABLE_ASAN "Build with AddressSanitizer where supported" OFF)
option(MARKETLAB_ENABLE_TSAN "Build with ThreadSanitizer where supported" OFF)

if(MARKETLAB_ENABLE_ASAN AND MARKETLAB_ENABLE_TSAN)
    message(FATAL_ERROR "AddressSanitizer and ThreadSanitizer cannot be enabled together")
endif()

find_package(Threads REQUIRED)

add_library(marketlab_core
    src/book.cpp
    src/decoder.cpp
    src/generator.cpp
    src/metrics.cpp
    src/pcap.cpp
    src/pipeline.cpp
)
target_include_directories(marketlab_core PUBLIC include)
target_compile_features(marketlab_core PUBLIC cxx_std_20)
target_compile_options(marketlab_core PRIVATE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion
)
target_link_libraries(marketlab_core PUBLIC Threads::Threads)

add_executable(marketdata-lab src/main.cpp)
target_compile_features(marketdata-lab PRIVATE cxx_std_20)
target_compile_options(marketdata-lab PRIVATE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion
)
target_link_libraries(marketdata-lab PRIVATE marketlab_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(book-recovery-test tests/book_recovery.cpp)
    target_link_libraries(book-recovery-test PRIVATE marketlab_core)
    add_test(NAME book_recovery COMMAND book-recovery-test)
endif()

if(MARKETLAB_ENABLE_ASAN)
    target_compile_options(marketlab_core PUBLIC -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(marketlab_core PUBLIC -fsanitize=address)
endif()

if(MARKETLAB_ENABLE_TSAN)
    target_compile_options(marketlab_core PUBLIC -fsanitize=thread -fno-omit-frame-pointer)
    target_link_options(marketlab_core PUBLIC -fsanitize=thread)
endif()
