

# Platform-specific dependencies
if(WIN32)
    # Windows uses DirectX 11 (built into Windows SDK, no external dependency needed)
    message(STATUS "Using DirectX 11 backend for Windows")
elseif(LINUX OR APPLE)
    # Linux/Mac use SDL2 + OpenGL
    find_package(SDL2 QUIET)
    if(NOT SDL2_FOUND)
        message(STATUS "SDL2 not found. Skipping ImGui GUI build.")
        message(STATUS "  To enable: sudo apt-get install libsdl2-dev")
        return()
    endif()

    # Find OpenGL
    # Prefer GLVND (modern) over legacy OpenGL libraries
    if(POLICY CMP0072)
        cmake_policy(SET CMP0072 NEW)
    endif()
    set(OpenGL_GL_PREFERENCE GLVND)

    find_package(OpenGL QUIET)
    if(NOT OPENGL_FOUND)
        message(STATUS "OpenGL not found. Skipping ImGui GUI build.")
        return()
    endif()
    message(STATUS "Using SDL2 + OpenGL backend for Linux/Mac")
endif()

# Determine the correct path to imgui_poc directory
# When included from parent, CMAKE_CURRENT_LIST_DIR points to imgui_poc/
get_filename_component(IMGUI_POC_DIR "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)

# ImGui sources (located in lib folder)
set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/lib/imgui" CACHE PATH "ImGui directory")

# Check if ImGui is available
if(NOT EXISTS ${IMGUI_DIR}/imgui.h)
    message(STATUS "ImGui not found at ${IMGUI_DIR}")
    message(STATUS "  To install:")
    message(STATUS "    cd ${CMAKE_SOURCE_DIR}/lib")
    message(STATUS "    git clone https://github.com/ocornut/imgui.git")
    message(STATUS "  Skipping ImGui GUI build.")
    return()
endif()

message(STATUS "Found ImGui at ${IMGUI_DIR}")

# Platform-specific backend sources
if(WIN32)
    set(IMGUI_BACKEND_SOURCES
        ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
        ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
    )
    set(IMGUI_BACKEND_HEADERS
        ${IMGUI_DIR}/backends/imgui_impl_win32.h
        ${IMGUI_DIR}/backends/imgui_impl_dx11.h
    )
else()
    set(IMGUI_BACKEND_SOURCES
        ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
        ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
    )
    set(IMGUI_BACKEND_HEADERS
        ${IMGUI_DIR}/backends/imgui_impl_sdl2.h
        ${IMGUI_DIR}/backends/imgui_impl_opengl3.h
    )
endif()

set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_stdlib.cpp
    ${IMGUI_BACKEND_SOURCES}
)

set(IMGUI_HEADERS
    ${IMGUI_DIR}/imgui.h
    ${IMGUI_DIR}/imgui_internal.h
    ${IMGUI_BACKEND_HEADERS}
)

# ImPlot sources (located in lib folder)
set(IMPLOT_DIR "${CMAKE_SOURCE_DIR}/lib/implot" CACHE PATH "ImPlot directory")
if(EXISTS ${IMPLOT_DIR}/implot.h)
    message(STATUS "Found ImPlot at ${IMPLOT_DIR}")
    set(IMPLOT_SOURCES
        ${IMPLOT_DIR}/implot.cpp
        ${IMPLOT_DIR}/implot_items.cpp
    )
    set(IMPLOT_HEADERS
        ${IMPLOT_DIR}/implot.h
        ${IMPLOT_DIR}/implot_internal.h
    )
else()
    message(STATUS "ImPlot not found at ${IMPLOT_DIR}")
    message(STATUS "  To install:")
    message(STATUS "    cd ${CMAKE_SOURCE_DIR}/lib")
    message(STATUS "    git clone https://github.com/epezent/implot.git")
    message(STATUS "  Plotting features will not be available.")
    set(IMPLOT_SOURCES "")
    set(IMPLOT_HEADERS "")
endif()

# ALMaSS ImGui GUI sources
set(IMGUI_GUI_SOURCES
    ${IMGUI_POC_DIR}/main_imgui.cpp
    ${IMGUI_POC_DIR}/almass_window.cpp
    ${IMGUI_POC_DIR}/map_renderer.cpp
    ${IMGUI_POC_DIR}/plot_panel.cpp
    ${IMGUI_POC_DIR}/habitatmap_imgui.cpp
    ${IMGUI_POC_DIR}/colmap.cpp
    ${IMGUI_POC_DIR}/run_setup_window.cpp
)

set(IMGUI_GUI_HEADERS
    ${IMGUI_POC_DIR}/almass_window.h
    ${IMGUI_POC_DIR}/map_renderer.h
    ${IMGUI_POC_DIR}/plot_panel.h
    ${IMGUI_POC_DIR}/habitatmap_imgui.h
    ${IMGUI_POC_DIR}/colmap.h
    ${IMGUI_POC_DIR}/run_setup_window.h
)

# Create the executable (the same sources on all platforms; CrashHandler.cpp in COMMON_SOURCES covers each OS)
add_executable(almass_imgui
    ${IMGUI_SOURCES}
    ${IMGUI_HEADERS}
    ${IMPLOT_SOURCES}
    ${IMPLOT_HEADERS}
    ${IMGUI_GUI_SOURCES}
    ${IMGUI_GUI_HEADERS}
    ${COMMON_SOURCES}
    ${COMMON_HEADERS}
)

# Include directories
target_include_directories(almass_imgui PRIVATE
    ${IMGUI_POC_DIR}
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${IMPLOT_DIR}
    ${CMAKE_SOURCE_DIR}
)

# Platform-specific includes
if(NOT WIN32)
    target_include_directories(almass_imgui PRIVATE
        ${SDL2_INCLUDE_DIRS}
        ${OPENGL_INCLUDE_DIR}
    )
endif()

# Base link libraries
if(WIN32)
    # Windows: DirectX 11 libraries
    target_link_libraries(almass_imgui
        d3d11.lib
        dxgi.lib
        d3dcompiler.lib
    )
else()
    # Linux/Mac: SDL2 + OpenGL
    target_link_libraries(almass_imgui
        ${SDL2_LIBRARIES}
        ${OPENGL_LIBRARIES}
        ${CMAKE_DL_LIBS}
        pthread
    )
endif()

# Platform-specific settings
if(LINUX)
    # -rdynamic lets the crash handler (BatchALMaSS/CrashHandler.cpp) name functions in its stack traces
    target_link_libraries(almass_imgui -rdynamic)
elseif(APPLE)
    # macOS marks OpenGL as deprecated; still works, so silence the warning flood
    target_compile_definitions(almass_imgui PRIVATE GL_SILENCE_DEPRECATION)
endif()

# OpenMP support (same as other targets)
if(OpenMP_CXX_FOUND)
    target_link_libraries(almass_imgui OpenMP::OpenMP_CXX)
endif()

# zlib for gzip compressed .lsb maps (same as almass_cmd).
# ALMASS_USE_ZLIB is defined globally by the top-level CMakeLists, and Rastermap.cpp is in
# COMMON_SOURCES, so BOTH executables call gzopen/gzread/gzclose. The top-level file links zlib
# to almass_cmd only, and it cannot link it here because almass_imgui does not exist yet at that
# point -- hence this block.
if(ZLIB_FOUND)
    target_link_libraries(almass_imgui ZLIB::ZLIB)
endif()

