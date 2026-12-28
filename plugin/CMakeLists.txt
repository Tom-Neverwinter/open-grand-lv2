# The desktop plugin: VST3 and a standalone app, plus an Audio Unit on a Mac.
# Needs Clang (clang-cl on Windows), because the engine uses its vector types.
cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
project(OpenGrandFamily VERSION 0.5.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# No Visual C++ runtime to install on the family's computers.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)

include(FetchContent)
FetchContent_Declare(JUCE URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.15.tar.gz)
FetchContent_MakeAvailable(JUCE)
if(WIN32)  # Microsoft's loader for the browser that draws the window
    FetchContent_Declare(webview2 URL https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.1901.177
        DOWNLOAD_NAME webview2.zip SOURCE_DIR ${CMAKE_CURRENT_BINARY_DIR}/packages/Microsoft.Web.WebView2)
    FetchContent_MakeAvailable(webview2)
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION ${CMAKE_CURRENT_BINARY_DIR}/packages)
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(V ${ROOT}/vendor/open_grand)
set(LUNE ${CMAKE_CURRENT_BINARY_DIR}/gen/Lune.inc)
file(GLOB_RECURSE solver CONFIGURE_DEPENDS ${V}/src/audio/lune/*)
add_custom_command(OUTPUT ${LUNE}
    COMMAND Python3::Interpreter ${ROOT}/tools/gen.py ${LUNE}
    DEPENDS ${ROOT}/tools/gen.py ${V}/plugin/adapt.py ${solver} VERBATIM)

set(WINDOW ${CMAKE_CURRENT_BINARY_DIR}/gen/window.html)
file(GLOB page CONFIGURE_DEPENDS ${ROOT}/web/*)
add_custom_command(OUTPUT ${WINDOW}
    COMMAND Python3::Interpreter ${ROOT}/web/package_page.py ${WINDOW} DEPENDS ${page} VERBATIM)

set(formats VST3 Standalone)
if(APPLE)
    list(APPEND formats AU)
endif()
juce_add_plugin(OpenGrandFamily PRODUCT_NAME "Open Grand Family" COMPANY_NAME "Open Grand contributors"
    BUNDLE_ID org.open-grand.family PLUGIN_MANUFACTURER_CODE Ogrd PLUGIN_CODE Ogfm FORMATS ${formats}
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_WEB_BROWSER TRUE NEEDS_WEBVIEW2 TRUE VST3_CATEGORIES Instrument Piano)
juce_add_binary_data(OpenGrandData SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../src/lune.bin ${WINDOW})
target_sources(OpenGrandFamily PRIVATE Plugin.cpp ${LUNE})
target_include_directories(OpenGrandFamily PRIVATE ${ROOT}/src ${CMAKE_CURRENT_BINARY_DIR}/gen
    ${juce_SOURCE_DIR}/modules/juce_audio_processors_headless/format_types/LV2_SDK/lv2)
target_compile_definitions(OpenGrandFamily PUBLIC _USE_MATH_DEFINES
    JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(OpenGrandFamily PRIVATE OpenGrandData juce::juce_audio_utils juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags)
