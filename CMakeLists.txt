cmake_minimum_required(VERSION 3.16)
project(bminor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(bminor_lib
  src/common/diagnostics.cpp
  src/lexer/token.cpp
  src/lexer/keyword_table.cpp
  src/lexer/lexer.cpp
  src/ast/ast_dump.cpp
  src/parser/parser.cpp
  src/highlight/highlight.cpp
  src/semantic/analysis.cpp
  src/semantic/intellisense.cpp
  src/cli/semantic_commands.cpp
)

target_include_directories(bminor_lib PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(bminor src/cli/main.cpp)
target_link_libraries(bminor PRIVATE bminor_lib)

enable_testing()

add_executable(lexer_tests tests/runner/lexer_tests.cpp)
target_link_libraries(lexer_tests PRIVATE bminor_lib)
add_test(NAME lexer_tests COMMAND lexer_tests)

add_executable(parser_tests tests/runner/parser_tests.cpp)
target_link_libraries(parser_tests PRIVATE bminor_lib)
add_test(NAME parser_tests COMMAND parser_tests)

add_executable(highlight_tests tests/runner/highlight_tests.cpp)
target_link_libraries(highlight_tests PRIVATE bminor_lib)
add_test(NAME highlight_tests COMMAND highlight_tests)

add_executable(semantic_tests tests/runner/semantic_tests.cpp)
target_link_libraries(semantic_tests PRIVATE bminor_lib)
add_test(NAME semantic_tests COMMAND semantic_tests)
