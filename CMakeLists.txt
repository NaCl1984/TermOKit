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
    set(TOK_HAS_PIPEWIRE 0)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PIPEWIRE QUIET IMPORTED_TARGET libpipewire-0.3 libspa-0.2)
        if(PIPEWIRE_FOUND)
            set(TOK_HAS_PIPEWIRE 1)
            target_link_libraries(termokit PRIVATE PkgConfig::PIPEWIRE)
        endif()
    endif()
    target_compile_definitions(termokit PUBLIC TOK_HAS_PIPEWIRE=${TOK_HAS_PIPEWIRE})

    set(TOK_HAS_X11 0)
    set(TOK_HAS_XI2 0)
    find_package(X11 QUIET)
    if(X11_FOUND)
        set(TOK_HAS_X11 1)
        target_include_directories(termokit PRIVATE ${X11_INCLUDE_DIR})
        target_link_libraries(termokit PRIVATE ${X11_LIBRARIES})
        if(PKG_CONFIG_FOUND)
            pkg_check_modules(XI QUIET IMPORTED_TARGET xi)
            if(XI_FOUND)
                set(TOK_HAS_XI2 1)
                target_link_libraries(termokit PRIVATE PkgConfig::XI)
            endif()
        endif()
        if(NOT TOK_HAS_XI2)
            find_library(X11_XI_LIB NAMES Xi)
            if(X11_XI_LIB)
                set(TOK_HAS_XI2 1)
                target_link_libraries(termokit PRIVATE ${X11_XI_LIB})
            endif()
        endif()
    endif()
    target_compile_definitions(termokit PUBLIC TOK_HAS_X11=${TOK_HAS_X11} TOK_HAS_XI2=${TOK_HAS_XI2})
endif()
