cmake_minimum_required(VERSION 3.20)
project(rp3d LANGUAGES C CXX)

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/utf-8 /bigobj)
endif()
include(CTest)
option(RP3D_BUILD_EDITOR "Build the desktop editor" ON)
option(RP3D_GL_TESTS "Build OpenGL tests (requires a graphics context)" OFF)


include(FetchContent)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
)
set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
if(RP3D_BUILD_EDITOR)
    FetchContent_MakeAvailable(glfw)
endif()

FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        1.0.3
)
FetchContent_MakeAvailable(glm)

FetchContent_Declare(
    earcuthpp
    GIT_REPOSITORY https://github.com/mapbox/earcut.hpp.git
    GIT_TAG        v2.2.4
    SOURCE_SUBDIR  headers_only
)
FetchContent_MakeAvailable(earcuthpp)

add_library(rp3d_core
    src/render/MeshBuilder.cpp
    src/UndoManager.cpp
    src/Project.cpp
    src/SceneEdit.cpp
)
target_include_directories(rp3d_core PUBLIC src PRIVATE ${earcuthpp_SOURCE_DIR}/include)
target_link_libraries(rp3d_core PUBLIC glm::glm)
if(BUILD_TESTING)
    add_executable(core_tests tests/CoreTests.cpp)
    target_link_libraries(core_tests PRIVATE rp3d_core)
    add_test(NAME core COMMAND core_tests)
endif()
if(NOT RP3D_BUILD_EDITOR)
    return()
endif()

set(APP_SOURCES
    src/EditorApp.cpp
    src/Utils.cpp
    src/panels/PropertiesPanel.cpp
    src/panels/ObjectsPanel.cpp
    src/panels/ScenePanel.cpp
    src/panels/StylePanel.cpp
    src/render/Renderer.cpp
    src/render/SceneRenderData.cpp
    src/render/Shaders.cpp
    src/Widgets.cpp
    src/Native.cpp
)

set(EXTERNAL_SOURCES
    external/glad/glad.c
    external/imgui/imgui.cpp
    external/imgui/imgui_demo.cpp
    external/imgui/imgui_draw.cpp
    external/imgui/imgui_tables.cpp
    external/imgui/imgui_widgets.cpp
    external/imgui/imgui_stdlib.cpp
    external/imgui/backends/imgui_impl_glfw.cpp
    external/imgui/backends/imgui_impl_opengl3.cpp
    external/ImGuizmo/ImGuizmo.cpp
)

find_package(OpenGL REQUIRED)

add_library(rp3d_editor STATIC ${APP_SOURCES} ${EXTERNAL_SOURCES})
target_include_directories(rp3d_editor PUBLIC src external/glad/include external/imgui
    external/imgui/backends external/ImGuizmo external/icons)
target_link_libraries(rp3d_editor PUBLIC glfw rp3d_core OpenGL::GL)
if(WIN32)
    target_link_libraries(rp3d_editor PUBLIC dwmapi comctl32 comdlg32)
endif()

add_executable(rp3d src/main.cpp)
target_link_libraries(rp3d PRIVATE rp3d_editor)
if(WIN32)
    enable_language(RC)
    target_sources(rp3d PRIVATE packaging/rp3d.rc)
    target_include_directories(rp3d PRIVATE packaging)
    set_property(SOURCE packaging/rp3d.rc PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/rp3d.ico")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(GNUInstallDirs)
    install(TARGETS rp3d RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(DIRECTORY examples DESTINATION ${CMAKE_INSTALL_DATADIR}/rp3d)
    install(FILES LICENSE THIRD_PARTY.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/rp3d)
    install(FILES packaging/rp3d.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/rp3d.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()
if(MSVC)
    target_link_options(rp3d PRIVATE "$<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS>" "$<$<CONFIG:Release>:/ENTRY:mainCRTStartup>")
endif()

# Generate one translation unit per input, so editing GLSL never rebuilds the fonts.
function(rp3d_embed name path)
    set(input "${CMAKE_CURRENT_SOURCE_DIR}/assets/${path}")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/embedded/${name}.cpp")
    set(script "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Embed.cmake")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" "-DINPUT=${input}" "-DOUTPUT=${output}" "-DNAME=${name}" -P "${script}"
        DEPENDS "${input}" "${script}"
        VERBATIM)
    target_sources(rp3d_editor PRIVATE "${output}")
endfunction()

rp3d_embed(jetbrains_mono fonts/JetBrainsMono-Regular.ttf)
rp3d_embed(lucide fonts/lucide.ttf)
foreach(shader IN ITEMS scene.vert scene.frag grid.vert grid.frag selection_mask.vert
                        selection_mask.frag fullscreen.vert outline_composite.frag)
    string(MAKE_C_IDENTIFIER "${shader}" symbol)
    rp3d_embed("${symbol}" "shaders/${shader}")
endforeach()

if(BUILD_TESTING AND RP3D_GL_TESTS)
    add_executable(renderer_tests tests/RendererTests.cpp)
    add_executable(editor_tests tests/EditorTests.cpp)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-cwd")
    foreach(test_name IN ITEMS renderer editor)
        target_link_libraries(${test_name}_tests PRIVATE rp3d_editor)
        add_test(NAME ${test_name} COMMAND ${test_name}_tests)
        set_tests_properties(${test_name} PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-cwd")
    endforeach()
endif()
