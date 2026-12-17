cmake_minimum_required(VERSION 3.16)
project(termokit LANGUAGES CXX)

# Use C++11 for maximum legacy compiler/OS compatibility (switch to 17 if required)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE TOK_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)
list(FILTER TOK_SOURCES EXCLUDE REGEX "${CMAKE_CURRENT_BINARY_DIR}/.*")

add_library(termokit STATIC ${TOK_SOURCES})

target_include_directories(termokit
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

if(MSVC)
    target_compile_options(termokit PRIVATE /W4)
else()
    target_compile_options(termokit PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
endif()

if(WIN32)
    target_compile_definitions(termokit PRIVATE NOMINMAX)
elseif(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(PIPEWIRE REQUIRED IMPORTED_TARGET libpipewire-0.3 libspa-0.2)
    target_link_libraries(termokit PRIVATE PkgConfig::PIPEWIRE)
endif()

