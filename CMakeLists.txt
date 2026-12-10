cmake_minimum_required(VERSION 3.20)
project(kpcbot CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "kpcbot targets the 32-bit game: configure with the x86 MSVC toolset (tools\\build.cmd)")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options(/W4 /WX /utf-8 /Zi /permissive- /EHsc)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
add_link_options(/DEBUG /OPT:REF /OPT:ICF)

add_library(kpcbot SHARED
  src/common/inject.cpp
  src/dll/main.cpp
  src/dll/log.cpp
  src/dll/hook.cpp
  src/dll/build.cpp
  src/dll/shell.cpp
  src/dll/dedicated.cpp
  src/dll/net.cpp
  src/dll/bots.cpp
  src/dll/message.cpp)
target_include_directories(kpcbot PRIVATE src)
target_link_libraries(kpcbot PRIVATE bcrypt winmm)

add_executable(kpcbot-launch src/launcher/launch.cpp src/common/inject.cpp)
target_include_directories(kpcbot-launch PRIVATE src)
