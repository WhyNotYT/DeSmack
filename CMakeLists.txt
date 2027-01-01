cmake_minimum_required(VERSION 3.18)
project(DeSmack VERSION 1.0.0)

set(IPLUG2_DIR ${CMAKE_CURRENT_SOURCE_DIR}/deps/iPlug2)
if(NOT EXISTS ${IPLUG2_DIR}/iPlug2.cmake)
  message(FATAL_ERROR "Run ./deps.sh first, it downloads iPlug2 and the plugin SDKs into deps/")
endif()
include(${IPLUG2_DIR}/iPlug2.cmake)
find_package(iPlug2 REQUIRED)
include(cmake/LV2.cmake)

# Only the entry points are visible to the host
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
if(MINGW)
  add_compile_options(-Wa,-mbig-obj -Wno-multichar -D_USE_MATH_DEFINES)
  add_link_options(-static) # no runtime DLLs next to the plugin
else()
  add_link_options(-Wl,--exclude-libs,ALL)
endif()

# The network comes as a prebuilt library, see model/LICENSE
string(TOLOWER ${CMAKE_SYSTEM_NAME} system)
add_library(desmack_model STATIC IMPORTED)
set_target_properties(desmack_model PROPERTIES
  IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/model/${system}-x86_64/libdesmack_model.a
  INTERFACE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/model)

# The font and logo go into the binary, so that the plugin files work on their own
set(header "#pragma once\n")
foreach(file fonts/Roboto-Regular.ttf logo.svg)
  set(path ${CMAKE_CURRENT_SOURCE_DIR}/resources/${file})
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${path})
  file(READ ${path} bytes HEX)
  string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
  get_filename_component(name ${file} NAME)
  string(MAKE_C_IDENTIFIER ${name} name)
  string(APPEND header "inline constexpr unsigned char ${name}[] = {${bytes}};\n")
endforeach()
file(CONFIGURE OUTPUT generated/resources.h CONTENT "${header}" @ONLY)
include_directories(${CMAKE_CURRENT_BINARY_DIR}/generated)

set(sources src/DeSmack.cpp src/DeSmack.h src/Controls.h src/History.h src/SmackEngine.h config.h)

iplug_add_plugin(${PROJECT_NAME}
  SOURCES ${sources}
  FORMATS VST3 CLAP
  LINK desmack_model $<$<PLATFORM_ID:Linux>:-Wl,-z,defs> $<$<PLATFORM_ID:Windows>:opengl32>
)
set_target_properties(${PROJECT_NAME}-vst3 ${PROJECT_NAME}-clap PROPERTIES PREFIX "")
add_lv2_target(${PROJECT_NAME} https://github.com/WhyNotYT/DeSmack SOURCES ${sources})

add_executable(engine_test EXCLUDE_FROM_ALL tests/engine_test.cpp)
target_compile_features(engine_test PRIVATE cxx_std_17)
target_link_libraries(engine_test desmack_model)
