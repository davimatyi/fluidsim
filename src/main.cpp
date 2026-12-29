#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include "BoxRenderer.hpp"
#include "OrbitCamera.hpp"
#include "Shader.hpp"
#include "Skybox.hpp"
#include "FluidSimulation.hpp"
#include "ParticleRenderer.hpp"

#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <algorithm>

namespace
{
struct AppState
{
    OrbitCamera camera;
    int width = 1280;
    int height = 720;
    bool orbiting = false;
    bool panning = false;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;
    bool paused = false;
    FluidSimulation* fluidSim = nullptr;
};

void framebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (state)
    {
        state->width = width > 0 ? width : 1;
        state->height = height > 0 ? height : 1;
    }
    glViewport(0, 0, width, height);
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int /*mods*/)
{
    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (!state) return;

    const bool pressed = (action == GLFW_PRESS);
    if (button == GLFW_MOUSE_BUTTON_LEFT)
    {
        state->orbiting = pressed;
    }
    else if (button == GLFW_MOUSE_BUTTON_RIGHT || button == GLFW_MOUSE_BUTTON_MIDDLE)
    {
        state->panning = pressed;
    }

    if (pressed)
    {
        glfwGetCursorPos(window, &state->lastMouseX, &state->lastMouseY);
    }
}

void cursorPosCallback(GLFWwindow* window, double xpos, double ypos)
{
    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (!state) return;

    const float dx = static_cast<float>(xpos - state->lastMouseX);
    const float dy = static_cast<float>(ypos - state->lastMouseY);
    state->lastMouseX = xpos;
    state->lastMouseY = ypos;

    if (state->orbiting)
    {
        state->camera.orbit(dx, dy);
    }
    else if (state->panning)
    {
        state->camera.pan(dx, dy);
    }
}

void scrollCallback(GLFWwindow* window, double /*xoffset*/, double yoffset)
{
    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (!state) return;

    state->camera.zoom(static_cast<float>(yoffset));
}

void keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/)
{
    if (action != GLFW_PRESS) return;

    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (state)
    {
        switch (key)
        {
            case GLFW_KEY_ESCAPE:
                glfwSetWindowShouldClose(window, GLFW_TRUE);
                break;
            case GLFW_KEY_R:
                state->camera.reset();
                break;
            case GLFW_KEY_SPACE:
                state->paused = !state->paused;
                break;
            case GLFW_KEY_BACKSPACE:
                state->fluidSim->reset();
                break;
            case GLFW_KEY_G:
                //TODO flip gravity
                break;
        }
    }
}

std::string resolveShaderPath(const std::string& filename)
{
    const std::filesystem::path localPath = std::filesystem::path("shaders") / filename;
    if (std::filesystem::exists(localPath))
    {
        return localPath.string();
    }
#ifdef FLUIDSIM_SOURCE_SHADERS_DIR
    const std::filesystem::path sourcePath = std::filesystem::path(FLUIDSIM_SOURCE_SHADERS_DIR) / filename;
    if (std::filesystem::exists(sourcePath))
    {
        return sourcePath.string();
    }
#endif
    return localPath.string();
}

std::string resolveAssetPath(const std::string& filename)
{
    const std::filesystem::path localPath = std::filesystem::path("assets") / filename;
    if (std::filesystem::exists(localPath))
    {
        return localPath.string();
    }
#ifdef FLUIDSIM_SOURCE_ASSETS_DIR
    const std::filesystem::path sourcePath = std::filesystem::path(FLUIDSIM_SOURCE_ASSETS_DIR) / filename;
    if (std::filesystem::exists(sourcePath))
    {
        return sourcePath.string();
    }
#endif
    return localPath.string();
}
} // namespace

int main(int argc, char** argv)
{
    bool smokeTest = false;
    for (int i = 1; i < argc; ++i)
    {
        if (std::string_view(argv[i]) == "--smoke-test")
        {
            smokeTest = true;
        }
    }

    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    AppState state;
    GLFWwindow* window = glfwCreateWindow(
        state.width,
        state.height,
        "Fluid Simulation - OpenGL",
        nullptr,
        nullptr
    );
    if (!window)
    {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Enable V-Sync

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
    {
        std::cerr << "Failed to initialize GLAD\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    glfwSetWindowUserPointer(window, &state);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetCursorPosCallback(window, cursorPosCallback);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetKeyCallback(window, keyCallback);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    glEnable(GL_PROGRAM_POINT_SIZE);

    Shader boxShader;
    if (!boxShader.loadFromFiles(resolveShaderPath("box.vert"), resolveShaderPath("box.frag")))
    {
        std::cerr << "Failed to load box shaders\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // 2x2x2 container box centered at origin: [-1, 1]^3
    BoxRenderer boxRenderer(glm::vec3(1.0f, 1.0f, 1.0f));
    boxRenderer.init();

    Shader particleShader;
    if (!particleShader.loadFromFiles(resolveShaderPath("particle.vert"), resolveShaderPath("particle.frag")))
    {
        std::cerr << "Failed to load particle shaders\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    FluidSimulation fluidSim(boxRenderer.getMinBounds(), boxRenderer.getMaxBounds());
    state.fluidSim = &fluidSim;

    ParticleRenderer particleRenderer;
    particleRenderer.init(fluidSim.getParticles().size());

    Shader skyboxShader;
    if (!skyboxShader.loadFromFiles(resolveShaderPath("skybox.vert"), resolveShaderPath("skybox.frag")))
    {
        std::cerr << "Failed to load skybox shaders\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    Skybox skybox;
    const std::string assetsDir = std::filesystem::path(resolveAssetPath("px.png")).parent_path().string();
    if(!skybox.load(assetsDir))
    {
        std::cerr << "Failed to load skybox textures from: " << assetsDir << "\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    skybox.init();

    double previousTime = glfwGetTime();
    int frameCount = 0;
    constexpr float fixedDt = 1.0f / 240.f;
    float accumulator = 0.0f;
    float fpsTimer = 0;
    int prevFrameCount = 0;

    while (!glfwWindowShouldClose(window))
    {
        const double currentTime = glfwGetTime();
        const float deltaTime = static_cast<float>(currentTime - previousTime);
        previousTime = currentTime;
        if (!state.paused)
        {
            accumulator += std::min(deltaTime, 0.05f);
            int substeps = 0;
            while(accumulator >= fixedDt && substeps < 4)
            {
                fluidSim.step(fixedDt);
                accumulator -= fixedDt;
                ++substeps;
            }
        }
        fpsTimer += deltaTime;
        if (fpsTimer > 1.f) {
            fpsTimer = 0;
            int fps = frameCount - prevFrameCount;
            prevFrameCount = frameCount;
            std::ostringstream os;
            os << "FluidSim - FPS: " << fps;
            glfwSetWindowTitle(window, os.str().c_str());
        }


        glClearColor(0.08f, 0.10f, 0.14f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const float aspectRatio = static_cast<float>(state.width) / static_cast<float>(state.height);
        const glm::mat4 view = state.camera.getViewMatrix();
        const glm::mat4 projection = state.camera.getProjectionMatrix(aspectRatio);

        boxRenderer.render(boxShader, view, projection);
        particleRenderer.render(
            particleShader,
            fluidSim.getParticles(),
            fluidSim.getParticleRadius(),
            view,
            projection,
            state.height,
            skybox.getCubemapTexture()
        );
        skybox.render(skyboxShader, view, projection);

        // Hook your fluid particle / surface rendering here

        glfwSwapBuffers(window);
        glfwPollEvents();

        ++frameCount;

        if (smokeTest)
        {
            const GLenum err = glGetError();
            if (err != GL_NO_ERROR)
            {
                std::cerr << "OpenGL error during smoke test: 0x" << std::hex << err << std::dec << '\n';
                glfwDestroyWindow(window);
                glfwTerminate();
                return 1;
            }
            if (frameCount >= 5)
            {
                std::cout << "Smoke test passed (" << frameCount << " frames, OpenGL "
                          << glGetString(GL_VERSION) << ", Renderer: "
                          << glGetString(GL_RENDERER) << ")\n";
                break;
            }
        }
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
