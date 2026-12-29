cmake_minimum_required(VERSION 3.16)
project(fluidsim VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json for IDE / clangd support
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# --- GLFW (Window & Input) ---
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

# --- GLM (OpenGL Mathematics) ---
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw glm)

# --- OpenGL ---
find_package(OpenGL REQUIRED)

# --- GLAD (OpenGL 3.3 Core Loader) ---
add_library(glad STATIC
    external/glad/src/glad.c
)
target_include_directories(glad PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
)

# --- Application Target ---
add_executable(fluidsim
    src/main.cpp
    src/Shader.cpp
    src/OrbitCamera.cpp
    src/BoxRenderer.cpp
    src/FluidSimulation.cpp
    src/ParticleRenderer.cpp
    src/Skybox.cpp
)

target_include_directories(fluidsim PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/external
)

target_link_libraries(fluidsim PRIVATE
    glad
    glfw
    glm::glm
    OpenGL::GL
)

if(MSVC)
    target_compile_options(fluidsim PRIVATE /W4 /openmp)
else()
    target_compile_options(fluidsim PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Provide fallback shader path and copy shaders into the output directory
target_compile_definitions(fluidsim PRIVATE
    FLUIDSIM_SOURCE_SHADERS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
)

add_custom_command(TARGET fluidsim POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders
        $<TARGET_FILE_DIR:fluidsim>/shaders
    COMMENT "Copying shaders to build output directory"
)

# Provide fallback assets path
target_compile_definitions(fluidsim PRIVATE
    FLUIDSIM_SOURCE_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

add_custom_command(TARGET fluidsim POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:fluidsim>/assets
    COMMENT "Copying assets to build output directory"
)