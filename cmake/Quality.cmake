# Export the compiler flags used by the current configuration.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(CHECK_QUALITY_ON_BUILD "Run first-party C/C++ quality checks on normal builds" ON)
set(CLANG_FORMAT "" CACHE FILEPATH "Path to clang-format (defaults to PATH)")
set(CLANG_TIDY "" CACHE FILEPATH "Path to clang-tidy (defaults to PATH)")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(quality_script "${CMAKE_CURRENT_LIST_DIR}/../tools/check_c_quality.py")
set(quality_scope --root "${quality_root}")
foreach(tree IN LISTS quality_trees)
  list(APPEND quality_scope --tree "${tree}")
endforeach()
set(tidy_flags --build-dir "${CMAKE_BINARY_DIR}")
if(CMAKE_CROSSCOMPILING)
  list(APPEND tidy_flags --target arm-none-eabi)
endif()
set(format_tool)
set(tidy_tool)
if(CLANG_FORMAT)
  list(APPEND format_tool --tool "${CLANG_FORMAT}")
endif()
if(CLANG_TIDY)
  list(APPEND tidy_tool --tool "${CLANG_TIDY}")
endif()
add_custom_target(format
  COMMAND "${Python3_EXECUTABLE}" "${quality_script}" format ${quality_scope} ${format_tool}
  VERBATIM)
add_custom_target(format-check
  COMMAND "${Python3_EXECUTABLE}" "${quality_script}" format-check ${quality_scope} ${format_tool}
  VERBATIM)
add_custom_target(tidy
  COMMAND "${Python3_EXECUTABLE}" "${quality_script}" tidy ${quality_scope} ${tidy_tool} ${tidy_flags}
  VERBATIM)
if(CHECK_QUALITY_ON_BUILD)
  add_custom_target(quality ALL DEPENDS format-check tidy)
else()
  add_custom_target(quality DEPENDS format-check tidy)
endif()
