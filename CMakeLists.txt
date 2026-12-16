cmake_minimum_required(VERSION 3.16)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "Export compile commands for editors")
project(ParaCL LANGUAGES C CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_RUN_PROGRAM "Build ParaCL executable" ON)
include(CTest)

find_package(LLVM 23.1 REQUIRED CONFIG)

add_library(paracl_core
    src/diagnostic.cpp
    src/token.cpp
    src/lexer.cpp
    src/ast.cpp
    src/parser.cpp
    src/semantic_analyzer.cpp
    src/interpreter.cpp
    graphviz/graphviz.cpp
)

target_compile_features(paracl_core PUBLIC cxx_std_20)
target_include_directories(paracl_core PUBLIC include graphviz)

add_library(paracl_llvm
    src/creat_llvm.cpp
    src/llvm_output.cpp
)

target_include_directories(paracl_llvm SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})

separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND "${LLVM_DEFINITIONS}")
target_compile_definitions(paracl_llvm
    PUBLIC ${LLVM_DEFINITIONS_LIST}
    PRIVATE PARACL_CLANGXX="${LLVM_TOOLS_BINARY_DIR}/clang++"
)

target_link_libraries(paracl_llvm PUBLIC paracl_core LLVM)

add_library(paracl_runtime STATIC src/runtime.cpp)
target_compile_features(paracl_runtime PRIVATE cxx_std_20)

if(BUILD_RUN_PROGRAM)
    add_executable(paracl src/main.cpp)
    add_dependencies(paracl paracl_runtime)
    target_link_libraries(paracl PRIVATE paracl_llvm)
endif()

if(NOT BUILD_TESTING)
    return()
endif()

include(FetchContent)

FetchContent_Declare(googletest
    GIT_REPOSITORY git@github.com:google/googletest.git
    GIT_TAG v1.18.0
)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

function(add_paracl_test name)
    set(target paracl_${name}_tests)

    add_executable(${target} tests/${name}_test.cpp)
    target_link_libraries(${target} PRIVATE paracl_core GTest::gtest_main)
    gtest_discover_tests(${target})
endfunction()

add_paracl_test(lexer)
add_paracl_test(parser)
add_paracl_test(semantic_analyzer)
add_paracl_test(interpreter)

set(PARACL_CODE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_code_test/test_code")
add_executable(paracl_interpreter_code_tests tests/run_code_test/interpreter_code_test.cpp)
target_include_directories(paracl_interpreter_code_tests PRIVATE tests)
target_link_libraries(paracl_interpreter_code_tests PRIVATE paracl_core GTest::gtest_main)
target_compile_definitions(paracl_interpreter_code_tests PRIVATE PARACL_CODE_DIR="${PARACL_CODE_DIR}")
gtest_discover_tests(paracl_interpreter_code_tests)

if(TARGET paracl)
    add_executable(paracl_llvm_code_tests tests/run_code_test/llvm_code_test.cpp)
    target_include_directories(paracl_llvm_code_tests PRIVATE tests)
    target_link_libraries(paracl_llvm_code_tests PRIVATE paracl_llvm GTest::gtest_main)
    target_compile_definitions(paracl_llvm_code_tests PRIVATE
        PARACL_EXECUTABLE="$<TARGET_FILE:paracl>"
        PARACL_RUNTIME="$<TARGET_FILE:paracl_runtime>"
        PARACL_CODE_DIR="${PARACL_CODE_DIR}"
    )
    add_dependencies(paracl_llvm_code_tests paracl)
    gtest_discover_tests(paracl_llvm_code_tests)
endif()
