
add_executable(converter "converter.cpp" "meshes.cpp" "meshes.h" "camera.cpp" "camera.h" "statistics.cpp" "statistics.h" "renderer.cpp" "renderer.h" "players.cpp" "players.h")

find_package(openusd CONFIG REQUIRED)
find_package(glfw3 CONFIG REQUIRED)


target_compile_definitions(converter PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
if (CMAKE_VERSION VERSION_GREATER 3.12)
    set_property(TARGET converter PROPERTY CXX_STANDARD 20)
endif()

target_link_libraries(converter PRIVATE
    openusd::usd
    openusd::usdGeom
    openusd::usdSkel
)

add_subdirectory(
    ../external/glm
    external/glfm-build
)


add_library(glad ../external/glad/src/glad.c)


set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../external/imgui)

add_library(imgui
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
    )
target_link_libraries(converter PRIVATE glfw)
target_link_libraries(converter PRIVATE glm::glm)
target_link_libraries(converter PRIVATE glad)
target_include_directories(imgui PUBLIC
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)
target_include_directories(glad PUBLIC ../external/glad/include)
target_link_libraries(imgui PUBLIC glfw)
target_link_libraries(converter PRIVATE glfw opengl32 imgui)
