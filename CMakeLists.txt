cmake_minimum_required(VERSION 3.24)
project(YokiPet VERSION 0.1.7 DESCRIPTION "YokiPet PNG desktop pet" LANGUAGES C)
add_compile_definitions(YOKIPET_VERSION="${PROJECT_VERSION}")
include(FetchContent)
include(CTest)
option(YOKIPET_FETCH_DEPS "Download pinned open-source dependencies" ON)
option(YOKIPET_WARNINGS_AS_ERRORS "Treat native source warnings as errors" OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
include(cmake/ReleaseOptimize.cmake)

add_library(yokipet_warnings INTERFACE)
if(MSVC)
  target_compile_options(yokipet_warnings INTERFACE /W4 /permissive- /utf-8)
  target_compile_options(yokipet_warnings INTERFACE
    $<$<COMPILE_LANGUAGE:C>:/experimental:c11atomics>)
  if(YOKIPET_WARNINGS_AS_ERRORS)
    target_compile_options(yokipet_warnings INTERFACE /WX)
  endif()
else()
  target_compile_options(yokipet_warnings INTERFACE -Wall -Wextra)
  if(YOKIPET_WARNINGS_AS_ERRORS)
    target_compile_options(yokipet_warnings INTERFACE -Werror)
  endif()
endif()
include(cmake/Dependencies.cmake)
find_package(OpenGL REQUIRED)

add_library(yokipet_core STATIC
  src/core/config_defaults.c src/core/config_io.c
  src/core/config_file.c src/core/config_session_io.c
  src/core/error.c src/core/file.c src/core/i18n.c
  src/core/input_state.c src/core/mouse_tracking.c
  src/core/sha256.c src/core/utf8.c src/core/model_catalog.c
  src/core/path.c src/core/path_io.c src/core/json.c src/core/shortcut.c
  src/core/palette.c src/core/palette_store.c src/core/palette_extract.c
  src/core/color_harmony.c src/core/web_search.c src/core/web_book.c
  src/core/schedule.c src/core/alarm.c)
target_include_directories(yokipet_core PUBLIC include)
if(UNIX AND NOT APPLE)
  target_link_libraries(yokipet_core PUBLIC m)
endif()
target_link_libraries(yokipet_core PUBLIC yyjson PRIVATE yokipet_warnings)
if(WIN32)
  target_sources(yokipet_core PRIVATE src/core/windows_utf8.c)
endif()

add_library(yokipet_runtime STATIC
  src/media/audio.c src/media/image.c src/media/image_resize.c
  src/media/stb_image_impl.c
  src/platform/memory.c src/render/gl_api.c src/render/pet.c
  src/runtime/app.c src/runtime/config_store.c
  src/runtime/render.c src/runtime/window_context.c
  src/runtime/assets.c src/runtime/startup.c
  src/runtime/frame_audit.c src/runtime/frame_clock.c src/runtime/modal_frame.c
  src/runtime/memory_policy.c src/runtime/mouse.c
  src/runtime/model_files.c src/runtime/model_storage.c src/runtime/model_import.c
  src/runtime/shortcuts.c src/runtime/radial_menu.c src/runtime/radial_menu_draw.c
  src/runtime/sound.c src/runtime/pet_press.c
  src/runtime/tray.c src/runtime/window.c src/runtime/window_display.c
  src/runtime/window_drag.c src/runtime/window_geometry.c
  src/runtime/window_menu_preview.c src/runtime/window_hit.c src/runtime/window_wheel.c
  src/ui/nuklear_impl.c
  src/ui/ui_backend.c src/ui/ui_resize_cache.c src/ui/ui_scale.c src/ui/ui_cursor.c
  src/ui/ui_animation.c src/ui/ui_paint.c src/ui/ui_paint_cache.c
  src/ui/ui_paint_border.c src/ui/ui_paint_shell.c
  src/ui/ui_font.c src/ui/ui_font_atlas.c src/ui/ui_font_atlas_sources.c
  src/ui/ui_font_atlas_ranges.c src/ui/ui_font_atlas_upload.c
  src/ui/ui_font_reload.c src/ui/ui_input.c
  src/ui/ui_catime.c src/ui/ui_catime_tabs.c src/ui/ui_catime_theme.c
  src/ui/ui_catime_icons.c src/ui/ui_native_theme.c
  src/ui/preferences.c src/ui/preferences_scale.c src/ui/preferences_render.c
  src/ui/preferences_language.c src/ui/preferences_assets.c
  src/ui/preferences_live_resize.c src/ui/preferences_dialog.c
  src/ui/preferences_adjust_dialog.c src/ui/preferences_import.c
  src/ui/preferences_overlay.c src/ui/preferences_notice.c
  src/ui/preferences_model.c src/ui/preferences_model_cover.c
  src/ui/preferences_model_glyphs.c src/ui/preferences_pages.c
  src/ui/preferences_theme.c src/ui/preferences_shortcuts.c
  src/ui/alarm_panel.c src/ui/alarm_popup.c src/ui/timer_mode.c src/ui/quick_reference.c src/ui/reference_snip.c src/ui/color_picker.c
  src/ui/web_search.c src/ui/web_search_input.c src/ui/web_search_actions.c
  src/ui/web_search_capture.c src/ui/web_search_icons.c src/ui/web_search_panels.c
  src/ui/web_search_view.c src/ui/web_search_text.c
  src/ui/color_board.c src/ui/color_board_input.c src/ui/color_board_art.c
  src/ui/color_board_image.c src/ui/color_board_pad.c
  src/ui/color_board_motion.c src/ui/color_board_grid.c
  src/ui/color_board_mixer.c src/ui/color_board_tones.c
  src/ui/color_board_selection.c src/ui/color_board_lens.c src/ui/color_magnifier.c
  src/ui/color_board_view.c src/ui/color_board_widgets.c src/ui/color_board_pages.c
  src/runtime/alarms.c src/runtime/studio_store.c
  src/ui/preferences_sound.c src/ui/preferences_schedule.c src/ui/schedule_text.c
  src/ui/studio_ui.c src/ui/studio_calendar.c
  src/ui/preferences_shortcut_clear.c src/ui/preferences_smoke.c
  src/ui/preferences_widgets.c src/ui/preferences_controls.c
  src/ui/preferences_combo.c src/ui/preferences_toggle.c)
target_include_directories(yokipet_runtime PUBLIC include)
target_include_directories(yokipet_runtime SYSTEM PRIVATE
  ${YOKIPET_STB_INCLUDE_DIR} ${YOKIPET_NUKLEAR_INCLUDE_DIR}
  ${YOKIPET_MINIAUDIO_INCLUDE_DIR})
target_link_libraries(yokipet_runtime PRIVATE yokipet_warnings)
target_link_libraries(yokipet_runtime PUBLIC yokipet_core SDL3::SDL3-static
  OpenGL::GL ${YOKIPET_MINIAUDIO_TARGET})
if(MSVC)
  set_source_files_properties(src/media/stb_image_impl.c src/media/image_resize.c
    src/ui/nuklear_impl.c PROPERTIES COMPILE_OPTIONS "/W0")
else()
  set_source_files_properties(src/media/stb_image_impl.c src/media/image_resize.c
    src/ui/nuklear_impl.c PROPERTIES COMPILE_OPTIONS "-w")
endif()
target_compile_definitions(yokipet_runtime PRIVATE
  YOKIPET_DEV_ASSET_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/resources/assets"
  YOKIPET_DEV_LOCALE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/resources/assets/locales")

if(WIN32)
  enable_language(RC)
  target_sources(yokipet_runtime PRIVATE src/platform/windows.c
    src/platform/windows_menu.c src/platform/windows_directory.c
    src/platform/windows_startup.c src/platform/windows_update.c src/platform/windows_borderless.c
    src/platform/windows_capture.c src/platform/windows_pointer.c
    src/platform/windows_direct_input.c src/platform/windows_input.c
    src/platform/windows_popup.c src/platform/windows_layered.c
    src/platform/windows_tray.c src/platform/windows_assets.c
    src/ui/color_board_sync.c
    src/platform/windows_web_browser.c src/platform/windows_web_voice.c
    src/platform/windows_color_sync.c src/platform/windows_csp.c src/platform/windows_csp_color.c src/platform/windows_csp_pair.c
    src/platform/windows_paint_menus.c src/platform/windows_photoshop.c src/platform/windows_reference_hotkeys.c src/platform/windows_keys.c)
  target_link_libraries(yokipet_runtime PRIVATE
    dinput8 dxguid dwmapi ole32 oleaut32 shell32 user32 uuid windowscodecs
    sapi advapi32 shlwapi
    yokipet_quirc bcrypt iphlpapi ws2_32)
elseif(APPLE)
  enable_language(OBJC)
  target_sources(yokipet_runtime PRIVATE src/platform/macos.m
    src/platform/macos_input.m src/platform/macos_keys.m src/platform/macos_menu.m)
  target_link_libraries(yokipet_runtime PRIVATE
    "-framework Cocoa" "-framework ApplicationServices")
else()
  find_package(X11 REQUIRED)
  if(NOT TARGET X11::Xi OR NOT TARGET X11::Xfixes)
    message(FATAL_ERROR "Linux native build requires XInput2 and Xfixes development files")
  endif()
  target_sources(yokipet_runtime PRIVATE src/platform/linux.c
    src/platform/linux_menu.c src/platform/linux_x11.c)
  target_link_libraries(yokipet_runtime PRIVATE X11::X11 X11::Xi X11::Xfixes m)
  target_link_libraries(yokipet_core PRIVATE m)
endif()

add_executable(YokiPet src/main.c)
target_link_libraries(YokiPet PRIVATE yokipet_runtime yokipet_warnings)
set_target_properties(YokiPet PROPERTIES OUTPUT_NAME "YokiPet")
yokipet_enable_release_ipo(yokipet_core yokipet_runtime YokiPet)

if(APPLE)
  set_source_files_properties(resources/icons/icon.icns PROPERTIES
    MACOSX_PACKAGE_LOCATION Resources)
  target_sources(YokiPet PRIVATE resources/icons/icon.icns)
  set_target_properties(YokiPet PROPERTIES
    MACOSX_BUNDLE TRUE MACOSX_BUNDLE_BUNDLE_NAME "YokiPet"
    MACOSX_BUNDLE_GUI_IDENTIFIER com.yokipet.desktop
    MACOSX_BUNDLE_ICON_FILE icon.icns
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in")
  add_custom_command(TARGET YokiPet POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "$<TARGET_BUNDLE_CONTENT_DIR:YokiPet>/MacOS/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources/assets"
      "$<TARGET_BUNDLE_CONTENT_DIR:YokiPet>/MacOS/assets" VERBATIM)
endif()

if(WIN32)
  add_executable(yokipet_asset_packer src/tools/asset_packer.c)
  target_compile_definitions(yokipet_asset_packer PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_link_libraries(yokipet_asset_packer PRIVATE yokipet_warnings)
  set(YOKIPET_ASSET_STAGE "${CMAKE_CURRENT_BINARY_DIR}/embedded-assets")
  set(YOKIPET_ASSET_PACK "${CMAKE_CURRENT_BINARY_DIR}/yoki-pet-assets.pak")
  file(GLOB_RECURSE YOKIPET_ASSET_INPUTS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/assets/*")
  add_custom_command(OUTPUT "${YOKIPET_ASSET_PACK}"
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${YOKIPET_ASSET_STAGE}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${YOKIPET_ASSET_STAGE}/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources/assets"
      "${YOKIPET_ASSET_STAGE}/assets"
    COMMAND "$<TARGET_FILE:yokipet_asset_packer>" "${YOKIPET_ASSET_STAGE}/assets"
      "${YOKIPET_ASSET_PACK}"
    DEPENDS ${YOKIPET_ASSET_INPUTS} yokipet_asset_packer VERBATIM)
  add_custom_target(yokipet_asset_pack DEPENDS "${YOKIPET_ASSET_PACK}")
  file(TO_CMAKE_PATH "${YOKIPET_ASSET_PACK}" YOKIPET_ASSET_PACK_RC)
  file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" YOKIPET_NOTICES_RC)
  file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/icon.ico" YOKIPET_ICON_RC)
  set(YOKIPET_WINDOWS_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/windows.manifest")
  if(MSVC)
    set(YOKIPET_MANIFEST_RESOURCE "")
    target_link_options(YokiPet PRIVATE "/MANIFEST:EMBED"
      "/MANIFESTINPUT:${YOKIPET_WINDOWS_MANIFEST}")
  else()
    file(TO_CMAKE_PATH "${YOKIPET_WINDOWS_MANIFEST}" YOKIPET_MANIFEST_RC)
    set(YOKIPET_MANIFEST_RESOURCE "1 RT_MANIFEST \"${YOKIPET_MANIFEST_RC}\"")
  endif()
  set(YOKIPET_UPDATE_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/scripts/windows-update.ps1")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${YOKIPET_UPDATE_SCRIPT}")
  file(SHA256 "${YOKIPET_UPDATE_SCRIPT}" YOKIPET_UPDATE_HASH)
  configure_file(cmake/windows_resources.rc.in
    "${CMAKE_CURRENT_BINARY_DIR}/windows_resources.rc" @ONLY)
  set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/windows_resources.rc"
    APPEND PROPERTY OBJECT_DEPENDS "${YOKIPET_ASSET_PACK}" "${YOKIPET_ICON_RC}" "${YOKIPET_NOTICES_RC}")
  target_sources(YokiPet PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/windows_resources.rc")
  add_dependencies(YokiPet yokipet_asset_pack)
  set_target_properties(YokiPet PROPERTIES WIN32_EXECUTABLE TRUE)
  add_custom_command(TARGET YokiPet POST_BUILD
    COMMAND ${CMAKE_COMMAND} "-DEXE=$<TARGET_FILE:YokiPet>" "-DVERSION=${PROJECT_VERSION}"
      "-DDESTINATION=$<TARGET_FILE_DIR:YokiPet>/update.json"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/UpdateManifest.cmake" VERBATIM)
endif()

if(MSVC)
  set_property(SOURCE src/main.c APPEND PROPERTY COMPILE_OPTIONS "/experimental:c11atomics")
  get_target_property(YOKIPET_RUNTIME_SOURCES yokipet_runtime SOURCES)
  foreach(YOKIPET_SOURCE IN LISTS YOKIPET_RUNTIME_SOURCES)
    if(YOKIPET_SOURCE MATCHES "\\.c$")
      set_property(SOURCE "${YOKIPET_SOURCE}" APPEND PROPERTY
        COMPILE_OPTIONS "/experimental:c11atomics")
    endif()
  endforeach()
endif()

if(BUILD_TESTING)
  if(WIN32)
    add_test(NAME windows-update COMMAND powershell.exe -NoProfile -NonInteractive -ExecutionPolicy RemoteSigned
      -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_windows_update.ps1")
  endif()
  add_executable(yokipet_core_tests tests/test_main.c tests/test_config.c
    tests/test_input.c tests/test_models.c tests/test_schedule.c tests/test_alarm.c
    tests/test_shortcut.c src/platform/windows_keys.c)
  target_link_libraries(yokipet_core_tests PRIVATE yokipet_core yokipet_warnings
    $<$<PLATFORM_ID:Windows>:user32>)
  target_compile_definitions(yokipet_core_tests PRIVATE
    YOKIPET_NATIVE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME core COMMAND yokipet_core_tests)
  add_executable(yokipet_i18n_tests tests/test_i18n.c)
  target_link_libraries(yokipet_i18n_tests PRIVATE yokipet_core yokipet_warnings)
  target_compile_definitions(yokipet_i18n_tests PRIVATE
    YOKIPET_NATIVE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME i18n COMMAND yokipet_i18n_tests)
  add_executable(yokipet_ui_tests tests/test_nuklear.c src/ui/nuklear_impl.c
    src/ui/ui_paint_border.c)
  target_include_directories(yokipet_ui_tests SYSTEM PRIVATE ${YOKIPET_NUKLEAR_INCLUDE_DIR})
  target_link_libraries(yokipet_ui_tests PRIVATE yokipet_warnings)
  add_test(NAME ui COMMAND yokipet_ui_tests)
  add_executable(yokipet_png_import_tests tests/test_png_import.c)
  target_include_directories(yokipet_png_import_tests PRIVATE src/runtime)
  target_link_libraries(yokipet_png_import_tests PRIVATE yokipet_runtime yokipet_warnings)
  target_compile_definitions(yokipet_png_import_tests PRIVATE
    YOKIPET_NATIVE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME png-import COMMAND yokipet_png_import_tests)
  add_executable(yokipet_sound_tests tests/test_sound.c)
  target_include_directories(yokipet_sound_tests PRIVATE src/runtime)
  target_link_libraries(yokipet_sound_tests PRIVATE yokipet_runtime yokipet_warnings)
  target_compile_definitions(yokipet_sound_tests PRIVATE
    YOKIPET_NATIVE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME sound COMMAND yokipet_sound_tests)
  add_executable(yokipet_schedule_ui_tests tests/test_schedule_ui.c)
  target_include_directories(yokipet_schedule_ui_tests PRIVATE src/ui src/runtime)
  target_include_directories(yokipet_schedule_ui_tests SYSTEM PRIVATE
    ${YOKIPET_STB_INCLUDE_DIR} ${YOKIPET_NUKLEAR_INCLUDE_DIR})
  target_link_libraries(yokipet_schedule_ui_tests PRIVATE yokipet_runtime
    yokipet_warnings)
  add_test(NAME schedule-ui COMMAND yokipet_schedule_ui_tests)
  add_executable(yokipet_palette_tests tests/test_palette.c tests/test_palette_visual.c)
  target_include_directories(yokipet_palette_tests PRIVATE src/ui src/runtime)
  target_include_directories(yokipet_palette_tests SYSTEM PRIVATE
    ${YOKIPET_STB_INCLUDE_DIR} ${YOKIPET_NUKLEAR_INCLUDE_DIR})
  target_link_libraries(yokipet_palette_tests PRIVATE yokipet_runtime yokipet_warnings)
  target_compile_definitions(yokipet_palette_tests PRIVATE
    YOKIPET_TEST_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/resources/assets")
  add_test(NAME palette COMMAND yokipet_palette_tests)
  add_executable(yokipet_web_tests tests/test_web_search.c tests/test_web_view.c)
  target_include_directories(yokipet_web_tests PRIVATE src/ui src/runtime src/platform)
  target_include_directories(yokipet_web_tests SYSTEM PRIVATE
    ${YOKIPET_STB_INCLUDE_DIR} ${YOKIPET_NUKLEAR_INCLUDE_DIR})
  target_link_libraries(yokipet_web_tests PRIVATE yokipet_runtime yokipet_warnings)
  target_compile_definitions(yokipet_web_tests PRIVATE
    YOKIPET_TEST_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/resources/assets")
  add_test(NAME web-search COMMAND yokipet_web_tests)
  if(NOT APPLE)
    add_executable(yokipet_color_tests tests/test_color_picker.c tests/test_reference_visual.c
      tests/test_floating_visual.c)
    target_include_directories(yokipet_color_tests SYSTEM PRIVATE
      ${YOKIPET_STB_INCLUDE_DIR} ${YOKIPET_NUKLEAR_INCLUDE_DIR})
    target_include_directories(yokipet_color_tests PRIVATE src/ui src/runtime)
    target_link_libraries(yokipet_color_tests PRIVATE yokipet_runtime yokipet_warnings)
    target_compile_definitions(yokipet_color_tests PRIVATE
      YOKIPET_TEST_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/resources/assets")
    add_test(NAME color-picker COMMAND yokipet_color_tests)
  endif()
  if(WIN32)
    target_sources(yokipet_schedule_ui_tests PRIVATE tests/test_studio_visual.c)
    target_compile_definitions(yokipet_schedule_ui_tests PRIVATE
      YOKIPET_TEST_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/resources/assets")
    add_executable(yokipet_color_sync_tests tests/test_color_sync.c)
    target_include_directories(yokipet_color_sync_tests PRIVATE src/platform)
    target_link_libraries(yokipet_color_sync_tests PRIVATE yokipet_runtime yokipet_warnings ws2_32)
    add_test(NAME color-sync COMMAND yokipet_color_sync_tests)
    set_tests_properties(color-sync PROPERTIES TIMEOUT 35)
    add_executable(yokipet_windows_capture_tests tests/test_windows_capture.c)
    target_include_directories(yokipet_windows_capture_tests PRIVATE src/platform)
    target_link_libraries(yokipet_windows_capture_tests PRIVATE
      yokipet_runtime yokipet_warnings)
    add_test(NAME windows-capture COMMAND yokipet_windows_capture_tests)
  endif()
  if(UNIX AND NOT APPLE)
    target_link_libraries(yokipet_ui_tests PRIVATE m)
  endif()
endif()
include(cmake/Packaging.cmake)
