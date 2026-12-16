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

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_test(NAME clear_pty
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/clear_pty.py
                   $<TARGET_FILE:gcc-repl>)
  add_test(NAME line_editing_pty
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/line_editing_pty.py
                   $<TARGET_FILE:gcc-repl>)
  add_test(NAME highlighting_pty
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/highlighting_pty.py
                   $<TARGET_FILE:gcc-repl>)
endif()
