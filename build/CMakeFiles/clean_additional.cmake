# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "")
  file(REMOVE_RECURSE
  [[CMakeFiles\app_gui_autogen.dir\AutogenUsed.txt]]
  [[CMakeFiles\app_gui_autogen.dir\ParseCache.txt]]
  [[CMakeFiles\core_autogen.dir\AutogenUsed.txt]]
  [[CMakeFiles\core_autogen.dir\ParseCache.txt]]
  [[CMakeFiles\tests_autogen.dir\AutogenUsed.txt]]
  [[CMakeFiles\tests_autogen.dir\ParseCache.txt]]
  "app_gui_autogen"
  "core_autogen"
  "tests_autogen"
  )
endif()
