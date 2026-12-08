set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
cmake_minimum_required(VERSION 3.10)
project(where_am_i_server CXX)

# Custom file extension configuration
if(NOT DEFINED DEFAULT_SOURCE_EXTENSION)
    set(DEFAULT_SOURCE_EXTENSION "cc" CACHE STRING "Default source file extension (e.g., cc, cpp, cxx)")
endif()
if(NOT DEFINED DEFAULT_HEADER_EXTENSION)
    set(DEFAULT_HEADER_EXTENSION "h" CACHE STRING "Default header file extension (e.g., h, hpp, hxx)")
endif()

include(CheckIncludeFileCXX)

check_include_file_cxx(any HAS_ANY)
check_include_file_cxx(string_view HAS_STRING_VIEW)
check_include_file_cxx(coroutine HAS_COROUTINE)
if (NOT "${CMAKE_CXX_STANDARD}" STREQUAL "")
    # Do nothing
elseif (HAS_ANY AND HAS_STRING_VIEW AND HAS_COROUTINE)
    set(CMAKE_CXX_STANDARD 20)
elseif (HAS_ANY AND HAS_STRING_VIEW)
    set(CMAKE_CXX_STANDARD 17)
else ()
    set(CMAKE_CXX_STANDARD 14)
endif ()

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(${PROJECT_NAME} main.${DEFAULT_SOURCE_EXTENSION})

# ##############################################################################
# MSYS2 ships two Drogon configs: lib/cmake/Drogon (DLL) and lib/cmake/Drogon-static.
# The headers are built for the DLL (dllimport), so linking the static one gives
# "undefined reference to __imp_...". Prefer the DLL config when it exists.
if(MINGW)
    get_filename_component(_toolchain_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    if(EXISTS "${_toolchain_bin}/../lib/cmake/Drogon/DrogonConfig.cmake")
        set(Drogon_DIR "${_toolchain_bin}/../lib/cmake/Drogon" CACHE PATH "" FORCE)
    endif()
endif()

find_package(Drogon CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE Drogon::Drogon)

# Only the static package exists: tell the headers not to use dllimport.
if(MINGW AND Drogon_DIR MATCHES "static")
    add_compile_definitions(DROGON_STATIC_DEFINE TRANTOR_STATIC_DEFINE)
endif()

# ##############################################################################

if (CMAKE_CXX_STANDARD LESS 20)
    message(FATAL_ERROR "c++20 is required (the controllers use coroutines)")
endif ()

aux_source_directory(controllers CTL_SRC)
aux_source_directory(models MODEL_SRC)
aux_source_directory(settings SETTINGS_SRC)
aux_source_directory(utils UTILS_SRC)
aux_source_directory(bootstrap BOOTSTRAP_SRC)
aux_source_directory(middleware MIDDLEWARE_SRC)
# To read every file in every folders of services
file(GLOB_RECURSE SERVICES_SRC CONFIGURE_DEPENDS services/*.cpp services/*.cc)

# ---- Header-only libraries, downloaded by CMake (same version on Windows and in Docker) ----
include(FetchContent)

# nlohmann/json: request validation (utils/Validation.hpp)
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(nlohmann_json)

# libsodium: random trail ids, edit tokens and their hashes (utils/Token.hpp)
# MSYS2: pacman -S mingw-w64-ucrt-x86_64-libsodium   Debian/Ubuntu: apt install libsodium-dev
find_package(PkgConfig REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)

target_link_libraries(${PROJECT_NAME} PRIVATE nlohmann_json::nlohmann_json PkgConfig::SODIUM)

target_include_directories(${PROJECT_NAME}
                           PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
                                   ${CMAKE_CURRENT_SOURCE_DIR}/models)
target_sources(${PROJECT_NAME}
               PRIVATE
               ${CTL_SRC}
               ${MODEL_SRC}
               ${SETTINGS_SRC}
               ${UTILS_SRC}
               ${SERVICES_SRC}
               ${BOOTSTRAP_SRC}
               ${MIDDLEWARE_SRC}
               )

add_subdirectory(test)
