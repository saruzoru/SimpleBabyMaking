cmake_minimum_required(VERSION 3.25)
project(SimpleBabyMaking VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(SBM_COMMONLIB_DIR "" CACHE PATH "CommonLibSSE-NG checkout")
set(SBM_VCPKG_DIR "" CACHE PATH "vcpkg root (paths trimmed from the binary)")

if(MSVC)
  file(TO_NATIVE_PATH "${SBM_COMMONLIB_DIR}" SBM_CLIB_NATIVE)
  file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" SBM_SRC_NATIVE)
  add_compile_options(
    "/d1trimfile:${SBM_CLIB_NATIVE}\\"
    "/d1trimfile:${SBM_COMMONLIB_DIR}/"
    "/d1trimfile:${SBM_SRC_NATIVE}\\"
    "/d1trimfile:${CMAKE_CURRENT_SOURCE_DIR}/"
  )
  if(SBM_VCPKG_DIR)
    file(TO_NATIVE_PATH "${SBM_VCPKG_DIR}" SBM_VCPKG_NATIVE)
    add_compile_options("/d1trimfile:${SBM_VCPKG_NATIVE}\\" "/d1trimfile:${SBM_VCPKG_DIR}/")
  endif()
endif()

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR ON CACHE BOOL "" FORCE)
set(COMMONLIB_ENABLE_IPO OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_PATCH_SAFETY OFF CACHE BOOL "" FORCE)
add_subdirectory("${SBM_COMMONLIB_DIR}" CommonLib EXCLUDE_FROM_ALL)

add_library(SimpleBabyMaking SHARED
  src/Settings.cpp
  src/Names.cpp
  src/Appearance.cpp
  src/OStimBridge.cpp
  src/Core.cpp
  src/Drape.cpp
  src/Morphs.cpp
  src/Worn.cpp
  src/Skeleton.cpp
  src/Dialogs.cpp
  src/Papyrus.cpp
  src/Menu.cpp
  src/main.cpp
)
target_link_libraries(SimpleBabyMaking PRIVATE CommonLibSSE::CommonLibSSE Shell32 Ole32)
target_include_directories(SimpleBabyMaking PRIVATE src)
target_precompile_headers(SimpleBabyMaking PRIVATE src/PCH.h)
target_compile_definitions(SimpleBabyMaking PRIVATE
  NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE _SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)
if(MSVC)
  target_compile_options(SimpleBabyMaking PRIVATE /W4 /permissive- /Zc:preprocessor /EHsc /MP /utf-8)
  target_link_options(SimpleBabyMaking PRIVATE "/PDBALTPATH:SimpleBabyMaking.pdb")
endif()
