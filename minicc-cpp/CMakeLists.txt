cmake_minimum_required(VERSION 3.10)
project(minicc CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(NOT MSVC)
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(minicc_lib
  src/lexer.cpp src/parser.cpp src/semantic.cpp src/ir.cpp src/irgen.cpp
  src/optimizer.cpp src/vm.cpp src/codegen_c.cpp src/compiler.cpp)
target_include_directories(minicc_lib PUBLIC src)

add_executable(minicc src/main.cpp)
target_link_libraries(minicc minicc_lib)

enable_testing()
add_executable(minicc_tests tests/test_minicc.cpp)
target_link_libraries(minicc_tests minicc_lib)
target_compile_definitions(minicc_tests PRIVATE EXAMPLES_DIR="${CMAKE_SOURCE_DIR}/examples")
add_test(NAME minicc_tests COMMAND minicc_tests)
