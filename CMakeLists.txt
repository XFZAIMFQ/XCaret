cmake_minimum_required(VERSION 3.23)
project(XCaret VERSION 0.3.0 LANGUAGES CXX RC)
if(NOT WIN32)
  message(FATAL_ERROR "XCaret requires Windows")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8 /EHsc)
endif()
add_library(tracking
  src/tracking/tracking.cpp
  src/tracking/automation.cpp
  src/tracking/blink.cpp
  src/tracking/java.cpp
  src/settings/preferences.cpp
)
target_include_directories(tracking PUBLIC src)
target_link_libraries(tracking PUBLIC user32 imm32 ole32 oleaut32 oleacc advapi32 uuid shell32 gdi32 shcore)

include(cmake/Resources.cmake)
add_executable(XCaret WIN32
  src/app/main.cpp
  src/overlay/marker.cpp
  src/settings/settings_window.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/app.rc"
)
target_include_directories(XCaret PRIVATE src/resources "${CMAKE_CURRENT_BINARY_DIR}")
include(cmake/WebView.cmake)
if(MINGW)
  target_link_options(XCaret PRIVATE -municode)
  get_filename_component(mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
  foreach(dll IN ITEMS libgcc_s_seh-1.dll libwinpthread-1.dll libstdc++-6.dll)
    if(EXISTS "${mingw_bin}/${dll}")
      configure_file("${mingw_bin}/${dll}" "${CMAKE_CURRENT_BINARY_DIR}/${dll}" COPYONLY)
    endif()
  endforeach()
endif()
target_link_libraries(XCaret PRIVATE tracking comdlg32 gdi32 shcore dwmapi)
include(CTest)
if(BUILD_TESTING)
  add_executable(xcaret_tests tests/tests.cpp)
  target_link_libraries(xcaret_tests PRIVATE tracking)
  foreach(group IN ITEMS modes geometry preferences)
    add_test(NAME ${group} COMMAND xcaret_tests ${group})
    set_tests_properties(${group} PROPERTIES TIMEOUT 8)
  endforeach()
  add_executable(xcaret_probe tests/probe.cpp)
  if(MINGW)
    target_link_options(xcaret_probe PRIVATE -municode)
  endif()
  target_link_libraries(xcaret_probe PRIVATE tracking)
endif()
