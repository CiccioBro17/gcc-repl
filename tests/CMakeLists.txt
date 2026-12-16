add_executable(gcc_repl_unit_tests unit_tests.cpp)
target_link_libraries(gcc_repl_unit_tests PRIVATE gcc_repl_core)
target_compile_options(gcc_repl_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME unit COMMAND gcc_repl_unit_tests)

find_program(BASH_EXECUTABLE bash)
if(BASH_EXECUTABLE)
  add_test(NAME integration
           COMMAND ${BASH_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/integration.sh
                   $<TARGET_FILE:gcc-repl>)
endif()
