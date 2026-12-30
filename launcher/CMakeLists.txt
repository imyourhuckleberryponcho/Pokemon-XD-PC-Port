
get_target_property(_imgui_dir imgui_headers INTERFACE_INCLUDE_DIRECTORIES)
add_library(launcher_imgui STATIC
  ${_imgui_dir}/imgui.cpp
  ${_imgui_dir}/imgui_draw.cpp
  ${_imgui_dir}/imgui_tables.cpp
  ${_imgui_dir}/imgui_widgets.cpp
  ${_imgui_dir}/misc/cpp/imgui_stdlib.cpp
  ${_imgui_dir}/backends/imgui_impl_sdl3.cpp
  ${_imgui_dir}/backends/imgui_impl_sdlrenderer3.cpp
)
target_include_directories(launcher_imgui PUBLIC ${_imgui_dir})
target_link_libraries(launcher_imgui PUBLIC ${AURORA_SDL3_TARGET})

add_library(launcher_ui STATIC launcher_app.cpp launcher_browse.cpp launcher_data.cpp launcher_modupdate.cpp launcher_modtools.cpp launcher_icon.cpp launcher_reports.cpp launcher_extra.cpp launcher_pad.cpp launcher_text_check.cpp)
if (WIN32)
  target_sources(launcher_ui PRIVATE launcher_sys_win.cpp)
elseif (ANDROID)
  target_sources(launcher_ui PRIVATE launcher_sys_android.cpp) # (the phone launcher: docs/ANDROID.md)
else ()
  target_sources(launcher_ui PRIVATE launcher_sys_posix.cpp)
endif ()
target_include_directories(launcher_ui PUBLIC include)
set(_blender_script "${PROJECT_SOURCE_DIR}/tools/model_convert/blender_to_glb.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_blender_script}")
file(READ "${_blender_script}" _blender_source)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/launcher_blender_script.inc"
  CONTENT "R\"blender_py(${_blender_source})blender_py\"\n" @ONLY)
target_include_directories(launcher_ui PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(launcher_ui PUBLIC engine_hdmaker engine_presence engine_settings engine_controls engine_settings_ui engine_mods engine_update engine_modupdate engine_modbrowse
  engine_memcard # the Save page's backups (save_backups.h)
  engine_save_slots # the Save page's "Saves" list (save_slots.h)
  launcher_imgui platform_os
  ${AURORA_SDL3_TARGET})
target_compile_options(launcher_ui PRIVATE ${XD_FLAG_UTF8})

set(LAUNCHER_FONT_DIR "${PROJECT_SOURCE_DIR}/third_party/fonts/inter" CACHE INTERNAL "")
function(launcher_copy_fonts target)
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${LAUNCHER_FONT_DIR}/Inter-Regular.ttf"
      "${LAUNCHER_FONT_DIR}/Inter-SemiBold.ttf" "${LAUNCHER_FONT_DIR}/InterDisplay-Bold.ttf"
      "${LAUNCHER_FONT_DIR}/OFL.txt" "$<TARGET_FILE_DIR:${target}>/fonts/"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${LAUNCHER_FONT_DIR}/../noto/NotoSansJP-Regular-subset.ttf"
      "$<TARGET_FILE_DIR:${target}>/fonts/NotoSansJP-Regular-subset.ttf"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${LAUNCHER_FONT_DIR}/../noto/OFL.txt"
      "$<TARGET_FILE_DIR:${target}>/fonts/OFL-NotoSansJP.txt"
    VERBATIM)
endfunction()

add_executable(launcher_data_test tests/data_test.cpp launcher_data.cpp)
target_include_directories(launcher_data_test PRIVATE include)
target_compile_options(launcher_data_test PRIVATE ${XD_FLAG_UTF8})

add_executable(launcher_shortcut_test tests/shortcut_test.cpp)
target_include_directories(launcher_shortcut_test PRIVATE include)
target_compile_options(launcher_shortcut_test PRIVATE ${XD_FLAG_UTF8})
if (WIN32)
  target_link_libraries(launcher_shortcut_test PRIVATE shell32)
endif ()

add_executable(launcher_reports_test tests/reports_test.cpp launcher_reports.cpp)
target_include_directories(launcher_reports_test PRIVATE include)
target_link_libraries(launcher_reports_test PRIVATE platform_os engine_i18n ZLIB::ZLIB)
target_compile_options(launcher_reports_test PRIVATE ${XD_FLAG_UTF8})

add_executable(pbr_models_standin tests/pbr_models_standin.cpp)
add_executable(launcher_modtools_test tests/modtools_test.cpp)
target_link_libraries(launcher_modtools_test PRIVATE launcher_ui)
aurora_copy_runtime_dlls(launcher_modtools_test)

add_executable(launcher_text_check_test tests/text_check_test.cpp launcher_text_check.cpp)
target_include_directories(launcher_text_check_test PRIVATE include)
target_link_libraries(launcher_text_check_test PRIVATE ${AURORA_SDL3_TARGET})
target_compile_options(launcher_text_check_test PRIVATE ${XD_FLAG_UTF8})
aurora_copy_runtime_dlls(launcher_text_check_test)

add_executable(launcher_extra_test tests/extra_test.cpp)
add_dependencies(launcher_extra_test pbr_models_standin)
target_link_libraries(launcher_extra_test PRIVATE launcher_ui)
target_compile_options(launcher_extra_test PRIVATE ${XD_FLAG_UTF8})
aurora_copy_runtime_dlls(launcher_extra_test)

add_executable(launcher_browse_test tests/browse_test.cpp)
target_link_libraries(launcher_browse_test PRIVATE launcher_ui)
target_compile_options(launcher_browse_test PRIVATE ${XD_FLAG_UTF8})
aurora_copy_runtime_dlls(launcher_browse_test)
add_library(launcher_studio STATIC launcher_studio.cpp)
target_include_directories(launcher_studio PUBLIC include)
target_link_libraries(launcher_studio PUBLIC engine_script engine_rooms engine_pbr engine_formats engine_hdtex platform_disc)
target_compile_options(launcher_studio PRIVATE ${XD_FLAG_UTF8})
target_link_libraries(launcher_ui PUBLIC launcher_studio)
add_executable(studio_test tests/studio_test.cpp)
target_link_libraries(studio_test PRIVATE launcher_studio)
aurora_copy_runtime_dlls(studio_test)
add_test(NAME studio_test COMMAND studio_test)
