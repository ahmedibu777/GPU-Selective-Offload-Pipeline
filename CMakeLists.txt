cmake_minimum_required(VERSION 3.20)

project(GPUSelectiveOffloadPipeline
    VERSION 1.0.0
    DESCRIPTION "CPU-first selective data offload pipeline for autonomous vehicles"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(OFFLOAD_ENABLE_SANITIZERS
    "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(OFFLOAD_ENABLE_SANITIZERS)
    if(MSVC)
        message(FATAL_ERROR
            "ASan/UBSan configuration is intended for GCC/Clang on Linux.")
    else()
        add_compile_options(
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -g
        )
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

include(GNUInstallDirs)
include(CTest)

add_library(offload_core
    src/event_selector.cpp
    src/priority_queue.cpp
    src/offload_worker.cpp
    src/safety_guard.cpp
    src/local_processor.cpp
    src/attempt_key.cpp
    src/outcome_audit.cpp
    src/offload_pipeline.cpp
    src/experiment.cpp
)

target_include_directories(offload_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(offload_core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wconversion -Wshadow>
)

add_executable(offload_pipeline src/main.cpp)
target_link_libraries(offload_pipeline PRIVATE offload_core)

add_executable(offload_sweep src/experiment_main.cpp)
target_link_libraries(offload_sweep PRIVATE offload_core)

if(BUILD_TESTING)
    enable_testing()

    add_executable(test_event_selector tests/test_event_selector.cpp)
    target_link_libraries(test_event_selector PRIVATE offload_core)
    target_include_directories(test_event_selector PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME event_selector COMMAND test_event_selector)

    add_executable(test_priority_queue tests/test_priority_queue.cpp)
    target_link_libraries(test_priority_queue PRIVATE offload_core)
    target_include_directories(test_priority_queue PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME priority_queue COMMAND test_priority_queue)

    add_executable(test_offload_worker tests/test_offload_worker.cpp)
    target_link_libraries(test_offload_worker PRIVATE offload_core)
    target_include_directories(test_offload_worker PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME offload_worker COMMAND test_offload_worker)

    add_executable(test_pipeline tests/test_pipeline.cpp)
    target_link_libraries(test_pipeline PRIVATE offload_core)
    target_include_directories(test_pipeline PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME pipeline COMMAND test_pipeline)

    add_executable(test_outcome_precedence tests/test_outcome_precedence.cpp)
    target_link_libraries(test_outcome_precedence PRIVATE offload_core)
    target_include_directories(test_outcome_precedence PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME outcome_precedence COMMAND test_outcome_precedence)

    add_executable(test_horizon_boundary tests/test_horizon_boundary.cpp)
    target_link_libraries(test_horizon_boundary PRIVATE offload_core)
    target_include_directories(test_horizon_boundary PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME horizon_boundary COMMAND test_horizon_boundary)

    add_executable(test_cross_mode_identity tests/test_cross_mode_identity.cpp)
    target_link_libraries(test_cross_mode_identity PRIVATE offload_core)
    target_include_directories(test_cross_mode_identity PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME cross_mode_identity COMMAND test_cross_mode_identity)

    add_executable(test_retry_exhaustion tests/test_retry_exhaustion.cpp)
    target_link_libraries(test_retry_exhaustion PRIVATE offload_core)
    target_include_directories(test_retry_exhaustion PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME retry_exhaustion COMMAND test_retry_exhaustion)

    add_executable(test_accounting_invariant tests/test_accounting_invariant.cpp)
    target_link_libraries(test_accounting_invariant PRIVATE offload_core)
    target_include_directories(test_accounting_invariant PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    add_test(NAME accounting_invariant COMMAND test_accounting_invariant)
endif()
