# iPlug2 has no LV2 target, so this makes one from the same pieces its other formats use.
# Call after iplug_add_plugin(), which defines _<name>-base.
function(add_lv2_target name uri)
  cmake_parse_arguments(ARG "" "" "SOURCES" ${ARGN})
  set(target ${name}-lv2)
  set(bundle ${CMAKE_BINARY_DIR}/out/${name}.lv2)

  add_library(${target} MODULE ${ARG_SOURCES} src/lv2/IPlugLV2.cpp src/lv2/IPlugLV2.h src/lv2/IPlugLV2_src.h)
  target_link_libraries(${target} PRIVATE _${name}-base ${IGRAPHICS_LIB})
  target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/deps/lv2/include)
  target_compile_definitions(${target} PRIVATE LV2_API IPLUG_EDITOR=1 IPLUG_DSP=1 LV2_URI="${uri}")
  set_target_properties(${target} PROPERTIES
    PREFIX "" OUTPUT_NAME ${name} LIBRARY_OUTPUT_DIRECTORY ${bundle})

  set(LV2_URI ${uri})
  set(LV2_BINARY ${name}${CMAKE_SHARED_MODULE_SUFFIX})
  if(WIN32)
    set(LV2_UI_CLASS WindowsUI)
    target_sources(${target} PRIVATE resources/main.rc)
  else()
    set(LV2_UI_CLASS X11UI)
  endif()
  configure_file(resources/lv2/manifest.ttl.in ${bundle}/manifest.ttl @ONLY)
  configure_file(resources/lv2/${name}.ttl.in ${bundle}/${name}.ttl @ONLY)
endfunction()
