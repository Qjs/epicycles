cmake_minimum_required(VERSION 3.25)

project(epicycles VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(EPI_WARNINGS_AS_ERRORS "Treat Epicycles warnings as errors" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(EpiWarnings)
include(EpiEmbed)

# ---- SDL3 ------------------------------------------------------------------
add_library(epi_sdl INTERFACE)
if(EMSCRIPTEN)
    target_compile_options(epi_sdl INTERFACE --use-port=sdl3)
    target_link_options(epi_sdl INTERFACE --use-port=sdl3)
else()
    find_package(SDL3 CONFIG REQUIRED)
    find_package(OpenGL REQUIRED)
    target_link_libraries(epi_sdl INTERFACE SDL3::SDL3 OpenGL::GL)
endif()

# ---- cimgui (C API + SDL3/OpenGL3 backends) --------------------------------
set(CIMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external/cimgui)
set(IMGUI_DIR ${CIMGUI_DIR}/imgui)
add_library(epi_imgui STATIC
    ${CIMGUI_DIR}/cimgui.cpp
    ${CIMGUI_DIR}/cimgui_impl.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(epi_imgui SYSTEM PUBLIC ${CIMGUI_DIR} ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_compile_definitions(epi_imgui PUBLIC
    CIMGUI_USE_SDL3 CIMGUI_USE_OPENGL3 IMGUI_DISABLE_OBSOLETE_FUNCTIONS=1)
if(EMSCRIPTEN)
    target_compile_definitions(epi_imgui PUBLIC IMGUI_IMPL_OPENGL_ES3)
    target_compile_options(epi_imgui PRIVATE -fno-exceptions -fno-rtti)
endif()
# The backends must be built with C linkage so cimgui_impl.h can call them from C.
target_compile_definitions(epi_imgui PRIVATE "IMGUI_IMPL_API=extern \"C\"")
target_link_libraries(epi_imgui PUBLIC epi_sdl)

# ---- app -------------------------------------------------------------------
add_executable(epicycles
    src/main.c
    src/app.c
)
target_include_directories(epicycles PRIVATE src)
target_link_libraries(epicycles PRIVATE epi_imgui epi_sdl m)
epi_set_warnings(epicycles)

if(EMSCRIPTEN)
    set(EPI_SHELL ${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html)
    set_target_properties(epicycles PROPERTIES SUFFIX ".html" LINK_DEPENDS ${EPI_SHELL})
    target_link_options(epicycles PRIVATE
        "-sMIN_WEBGL_VERSION=2"
        "-sMAX_WEBGL_VERSION=2"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sSTACK_SIZE=1MB"
        "-sENVIRONMENT=web"
        "-sEXPORTED_FUNCTIONS=_main,_malloc,_free"
        "--shell-file=${EPI_SHELL}"
    )
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        target_compile_options(epicycles PRIVATE -O3 -flto)
        target_link_options(epicycles PRIVATE -O3 -flto)
    endif()
endif()
