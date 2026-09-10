cmake_minimum_required(VERSION 3.20)
project(ChessBot LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler warnings
add_compile_options(-Wall -Wextra -Wpedantic -Werror=return-type)

# ── Engine library ───────────────────────────────────────────────────────────
add_library(chess_engine STATIC
    src/board/position.cpp
    src/board/movegen.cpp
    src/search/search.cpp
    src/search/tt.cpp
    src/search/order.cpp
    src/search/see.cpp
    src/eval/heuristic.cpp
    src/uci/uci.cpp
    src/search/book.cpp
)
target_include_directories(chess_engine PUBLIC ${CMAKE_SOURCE_DIR}/src)

# ── Standalone executable ────────────────────────────────────────────────────
add_executable(chess_bot
    src/main.cpp
)
target_link_libraries(chess_bot PRIVATE chess_engine)
target_include_directories(chess_bot PRIVATE ${CMAKE_SOURCE_DIR}/src)

# ── Variant Engine library & Executable ──────────────────────────────────────
add_library(chess_engine_variant STATIC
    src/board/position.cpp
    src/board/movegen.cpp
    src/search/search.cpp
    src/search/tt.cpp
    src/search/order.cpp
    src/search/see.cpp
    src/eval_variant/heuristic.cpp
    src/eval_variant/heuristic_adapter.cpp
    src/uci/uci.cpp
    src/search/book.cpp
)
target_compile_definitions(chess_engine_variant PRIVATE ENGINE_NAME="ChessBot-Variant")
target_include_directories(chess_engine_variant PUBLIC ${CMAKE_SOURCE_DIR}/src)

add_executable(chess_bot_variant
    src/main.cpp
)
target_link_libraries(chess_bot_variant PRIVATE chess_engine_variant)
target_include_directories(chess_bot_variant PRIVATE ${CMAKE_SOURCE_DIR}/src)

# ── GoogleTest ──────────────────────────────────────────────────────────────────
include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

# ── Tests ───────────────────────────────────────────────────────────────────────
add_executable(chess_tests
    tests/test_types.cpp
    tests/test_bitboard.cpp
    tests/test_move.cpp
    tests/test_position.cpp
    tests/test_attacks.cpp
    tests/test_movegen.cpp
    tests/test_search.cpp
    tests/test_heuristic.cpp
    tests/test_quiescence.cpp
    tests/test_tt.cpp
    tests/test_order.cpp
    tests/test_uci.cpp
    tests/test_see.cpp
    tests/test_tactical_blunder_repro.cpp
    tests/test_see_pruning_main_search.cpp
    tests/test_book.cpp
)
target_link_libraries(chess_tests PRIVATE chess_engine GTest::gtest_main)
target_include_directories(chess_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)

include(GoogleTest)
gtest_discover_tests(chess_tests)

# ── Lichess Adapter Integration Tests (docs/17 Phase 14) ──────────────────────
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME lichess_adapter_integration
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/test_lichess_adapter.py
    )
endif()
