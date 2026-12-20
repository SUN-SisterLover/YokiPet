set(YOKIPET_STB_INCLUDE_DIR "" CACHE PATH
  "Directory containing stb_image.h and stb_image_write.h")
set(YOKIPET_NUKLEAR_INCLUDE_DIR "" CACHE PATH
  "Directory containing nuklear.h")
set(YOKIPET_MINIAUDIO_INCLUDE_DIR "" CACHE PATH
  "Directory containing miniaudio.h")

function(yokipet_require_dependency_header variable header guidance)
  if(NOT EXISTS "${${variable}}/${header}")
    message(FATAL_ERROR
      "YOKIPET_FETCH_DEPS=OFF requires ${header}. ${guidance} "
      "or set -D${variable}=<directory containing ${header}>.")
  endif()
endfunction()

# Decode only the user-selected CSP pairing region, entirely offline.
if(WIN32)
  if(YOKIPET_FETCH_DEPS)
    FetchContent_Declare(quirc
      URL https://codeload.github.com/dlbeer/quirc/tar.gz/92ebeb5430247769c13c7836e6855fd75b75c850
      URL_HASH SHA256=8a4e32f6bcc16486529080e1fcb77ebebb4c66d55da61829bd976f8f3521822b)
    FetchContent_MakeAvailable(quirc)
    add_library(yokipet_quirc STATIC
      ${quirc_SOURCE_DIR}/lib/quirc.c ${quirc_SOURCE_DIR}/lib/decode.c
      ${quirc_SOURCE_DIR}/lib/identify.c ${quirc_SOURCE_DIR}/lib/version_db.c)
    target_include_directories(yokipet_quirc SYSTEM PUBLIC ${quirc_SOURCE_DIR}/lib)
    target_compile_definitions(yokipet_quirc PRIVATE _USE_MATH_DEFINES)
  else()
    find_path(YOKIPET_QUIRC_INCLUDE_DIR NAMES quirc.h REQUIRED)
    find_library(YOKIPET_QUIRC_LIBRARY NAMES quirc REQUIRED)
    add_library(yokipet_quirc UNKNOWN IMPORTED)
    set_target_properties(yokipet_quirc PROPERTIES
      IMPORTED_LOCATION "${YOKIPET_QUIRC_LIBRARY}"
      INTERFACE_INCLUDE_DIRECTORIES "${YOKIPET_QUIRC_INCLUDE_DIR}")
  endif()
endif()

if(YOKIPET_FETCH_DEPS)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
  set(SDL_RENDER OFF CACHE BOOL "" FORCE)
  set(SDL_GPU OFF CACHE BOOL "" FORCE)
  set(SDL_OPENGLES OFF CACHE BOOL "" FORCE)
  set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
  set(SDL_OFFSCREEN OFF CACHE BOOL "" FORCE)
  set(SDL_VIRTUAL_JOYSTICK OFF CACHE BOOL "" FORCE)
  set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
  set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
  set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
  set(SDL_POWER OFF CACHE BOOL "" FORCE)
  set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
  set(MINIAUDIO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(MINIAUDIO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(MINIAUDIO_INSTALL OFF CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_EXTRA_NODES ON CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_LIBVORBIS ON CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_LIBOPUS ON CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_ENCODING ON CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_GENERATION ON CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_WAV OFF CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_MP3 OFF CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_FLAC OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3 URL https://github.com/libsdl-org/SDL/archive/402fc52af4e731184ad6a704068b5ccd27d8f1b8.tar.gz
    URL_HASH SHA256=e413151af71c23d316b6076a96a999342142afa792394eaf8a542a03503fc491)
  FetchContent_Declare(yyjson URL https://github.com/ibireme/yyjson/archive/ac8f6074e1fbc43ec496aa1404b460d08b55d7a5.tar.gz
    URL_HASH SHA256=bfc16e407ddb303c98e333920d5e01386afa42a15e0a750251342e04b074e736)
  FetchContent_Declare(stb URL https://github.com/nothings/stb/archive/31c1ad37456438565541f4919958214b6e762fb4.tar.gz
    URL_HASH SHA256=e4e3bba9c572a4a4148373a914d88ea0f0d11de8cc2c66739926e7eca0223319)
  FetchContent_Declare(nuklear URL https://github.com/Immediate-Mode-UI/Nuklear/archive/8109cfbabe04f8705408c5d8ab1a6cd48649ccda.tar.gz
    URL_HASH SHA256=23e5e1b12e897f1d568eb703aa313b7224c9b75e1118764ceba477d13b8e39f4)
  FetchContent_Declare(miniaudio URL https://github.com/mackron/miniaudio/archive/9634bedb5b5a2ca38c1ee7108a9358a4e233f14d.tar.gz
    URL_HASH SHA256=1a3a79b80fc6f0b0cc155e28b954a598e0ddfa2db64e2afa8466be88c476fa55)
  FetchContent_MakeAvailable(SDL3 yyjson stb nuklear miniaudio)
  set(YOKIPET_STB_INCLUDE_DIR "${stb_SOURCE_DIR}")
  set(YOKIPET_NUKLEAR_INCLUDE_DIR "${nuklear_SOURCE_DIR}")
  set(YOKIPET_MINIAUDIO_INCLUDE_DIR "${miniaudio_SOURCE_DIR}")
  set(YOKIPET_MINIAUDIO_TARGET miniaudio)
else()
  find_package(SDL3 CONFIG REQUIRED COMPONENTS SDL3-static)
  find_package(yyjson CONFIG REQUIRED)
  if(NOT TARGET yyjson AND TARGET yyjson::yyjson)
    add_library(yyjson ALIAS yyjson::yyjson)
  elseif(NOT TARGET yyjson)
    message(FATAL_ERROR "The yyjson package was found but provides no yyjson target")
  endif()
  if(NOT YOKIPET_STB_INCLUDE_DIR)
    find_path(YOKIPET_STB_INCLUDE_DIR NAMES stb_image.h PATH_SUFFIXES stb)
  endif()
  yokipet_require_dependency_header(YOKIPET_STB_INCLUDE_DIR stb_image.h
    "Install the stb development headers")
  yokipet_require_dependency_header(YOKIPET_STB_INCLUDE_DIR stb_image_write.h
    "Install the complete stb development headers")
  if(NOT YOKIPET_NUKLEAR_INCLUDE_DIR)
    find_path(YOKIPET_NUKLEAR_INCLUDE_DIR NAMES nuklear.h)
  endif()
  yokipet_require_dependency_header(YOKIPET_NUKLEAR_INCLUDE_DIR nuklear.h
    "Install the Nuklear development header")
  if(NOT YOKIPET_MINIAUDIO_INCLUDE_DIR)
    find_package(miniaudio CONFIG QUIET)
  endif()
  if(TARGET miniaudio)
    set(YOKIPET_MINIAUDIO_TARGET miniaudio)
  elseif(TARGET miniaudio::miniaudio)
    set(YOKIPET_MINIAUDIO_TARGET miniaudio::miniaudio)
  elseif(TARGET unofficial::miniaudio::miniaudio)
    set(YOKIPET_MINIAUDIO_TARGET unofficial::miniaudio::miniaudio)
  else()
    if(NOT YOKIPET_MINIAUDIO_INCLUDE_DIR)
      find_path(YOKIPET_MINIAUDIO_INCLUDE_DIR NAMES miniaudio.h PATH_SUFFIXES miniaudio)
    endif()
    yokipet_require_dependency_header(YOKIPET_MINIAUDIO_INCLUDE_DIR miniaudio.h
      "Install miniaudio headers or a miniaudio CMake package")
    set(miniaudio_impl "${CMAKE_CURRENT_BINARY_DIR}/generated/miniaudio_impl.c")
    file(CONFIGURE OUTPUT "${miniaudio_impl}" CONTENT [=[
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
]=] @ONLY)
    add_library(yokipet_miniaudio_system STATIC "${miniaudio_impl}")
    target_include_directories(yokipet_miniaudio_system SYSTEM PUBLIC
      "${YOKIPET_MINIAUDIO_INCLUDE_DIR}")
    target_compile_definitions(yokipet_miniaudio_system PRIVATE
      MA_NO_ENCODING MA_NO_GENERATION)
    set(YOKIPET_MINIAUDIO_TARGET yokipet_miniaudio_system)
  endif()
endif()
