cmake_minimum_required(VERSION 3.16)
project(MixFrame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(MixFrame STATIC
    src/Application.cpp
    src/GuiControl.cpp
    src/GuiDarkMode.cpp
    src/GuiExtensions.cpp
    src/GuiImmediate.cpp
    src/Input.cpp
    src/MixTime.cpp
    src/Window.cpp
    src/WindowManager.cpp
)

target_include_directories(MixFrame PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include/MixFrame)
target_compile_definitions(MixFrame PUBLIC UNICODE _UNICODE NOMINMAX)
target_link_libraries(MixFrame PUBLIC comctl32 dwmapi uxtheme gdi32 winmm)

option(MIXFRAME_BUILD_SAMPLE "Build the Immediate-Mode UI sample app" ON)
if(MIXFRAME_BUILD_SAMPLE)
    add_executable(MixFrameDemo WIN32 samples/Nowtl.cpp)
    target_link_libraries(MixFrameDemo PRIVATE MixFrame)
endif()
