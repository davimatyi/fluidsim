# 3D Fluid Simulation Implementation Guide (C++17 & OpenGL 3.3)

This guide walks you step by step through completing the **Skybox** and building a real-time **3D Smoothed Particle Hydrodynamics (SPH)** fluid simulation on top of the OpenGL 3.3 Core base project.

Every step tells you **which exact file to edit**, **which `#include` headers you need**, and **why each C++ / OpenGL piece is written that way**, so you can compile and run after every milestone.

---

## 1. Project Map & Current Status

Before writing code, here is how all files in the repository fit together:

| File | Status | Responsibility |
| :--- | :--- | :--- |
| `CMakeLists.txt` | Ready | Already includes `src/Skybox.cpp`, `src/FluidSimulation.cpp`, `src/ParticleRenderer.cpp`, `external/` (`glad`, `stb`), and copies `shaders/` + `assets/` to `build/`. |
| `src/main.cpp` | Base ready | Opens the OpenGL 3.3 window, runs the orbit camera, renders `BoxRenderer`, and provides `resolveShaderPath(...)` + `resolveAssetPath(...)`. |
| `src/Shader.hpp` / `.cpp` | Ready | Loads, compiles, and links GLSL shaders; provides `use()`, `setInt()`, `setFloat()`, `setVec3()`, `setMat4()`. |
| `src/OrbitCamera.hpp` / `.cpp` | Ready | Spherical mouse orbit/pan/zoom camera providing `view` and `projection` matrices. |
| `src/BoxRenderer.hpp` / `.cpp` | Ready | Renders the `[-1, 1]^3` wireframe container + floor grid and exposes `getMinBounds()` / `getMaxBounds()`. |
| `src/Skybox.hpp` / `.cpp` | In progress | Loads the 6 PNG cubemap faces in `assets/` and draws the skybox backdrop. |
| `shaders/skybox.vert` / `.frag` | Empty | GLSL shaders for the cubemap skybox. |
| `src/FluidSimulation.hpp` / `.cpp` | Empty | Particle data, SPH physics solver, spatial grid, and container wall collisions. |
| `src/ParticleRenderer.hpp` / `.cpp` | Empty | Uploads particle positions/speeds to a dynamic VBO and renders lit 3D sphere impostors. |
| `shaders/particle.vert` / `.frag` | Empty | GLSL shaders for perspective `GL_POINTS` sphere rendering. |

---

## 2. Milestone 1 — Complete & Verify the Skybox

You already started `src/Skybox.hpp` and implemented `Skybox::load(...)` in `src/Skybox.cpp`. Let's finish the Skybox first so you can immediately see your `assets/*.png` environment around the 3D box.

### Step 1.1 — Finish the Class Declaration
**File to edit:** `src/Skybox.hpp`

Right now `src/Skybox.hpp` only has `bool load(const std::string&);` (and because `class` defaults to `private:` in C++, `main.cpp` wouldn't be able to call `load`!).

Update `src/Skybox.hpp` to expose the public methods, add a destructor to free OpenGL GPU resources (RAII), and delete copy operations so two `Skybox` objects can't accidentally delete the same OpenGL texture/buffer twice:

```cpp
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>

class Shader; // Forward declaration (avoids including Shader.hpp in every header)

class Skybox
{
public:
    Skybox() = default;
    ~Skybox();

    // OpenGL handles (VAO/VBO/Texture) shouldn't be shallow-copied
    Skybox(const Skybox&) = delete;
    Skybox& operator=(const Skybox&) = delete;

    bool load(const std::string& assetsDir);
    void init();
    void render(const Shader& shader, const glm::mat4& view, const glm::mat4& projection) const;

    GLuint getCubemapTexture() const { return cubemapTex_; }

private:
    GLuint cubemapTex_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;

    void setupMesh();
};
```

> **C++ Note:** Forward-declaring `class Shader;` in the `.hpp` keeps header dependencies minimal. You then `#include "Shader.hpp"` inside `src/Skybox.cpp` where `shader.use()` and `shader.setMat4(...)` are actually called.

---

### Step 1.2 — Add Cube Geometry, Cleanup & Render Logic
**File to edit:** `src/Skybox.cpp`

Keep your existing `Skybox::load(...)` function, and make three additions in `src/Skybox.cpp`:
1. Add `#include "Shader.hpp"` at the top (so `render(...)` can call `shader.use()`, `shader.setMat4`, and `shader.setInt`).
2. Add `~Skybox()` to delete `cubemapTex_`, `vbo_`, and `vao_` if they were created.
3. Add `init()`, `setupMesh()`, and `render(...)`.

```cpp
// Add near the top of src/Skybox.cpp (below #include "Skybox.hpp"):
#include "Shader.hpp"

// Keep your existing Skybox::load(...) function, then add below it:

Skybox::~Skybox()
{
    if (cubemapTex_ != 0) glDeleteTextures(1, &cubemapTex_);
    if (vbo_ != 0) glDeleteBuffers(1, &vbo_);
    if (vao_ != 0) glDeleteVertexArrays(1, &vao_);
}

void Skybox::init()
{
    setupMesh();
}

void Skybox::setupMesh()
{
    // 36 vertices (6 faces * 2 triangles * 3 vertices) for a unit cube [-1, 1]^3
    const float skyboxVertices[] = {
        -1.0f,  1.0f, -1.0f,  -1.0f, -1.0f, -1.0f,   1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,   1.0f,  1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,  -1.0f, -1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,

         1.0f, -1.0f, -1.0f,   1.0f, -1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,   1.0f,  1.0f, -1.0f,   1.0f, -1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,   1.0f, -1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,

        -1.0f,  1.0f, -1.0f,   1.0f,  1.0f, -1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f,  1.0f
    };

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), skyboxVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

void Skybox::render(const Shader& shader, const glm::mat4& view, const glm::mat4& projection) const
{
    // Depth is set to 1.0 in skybox.vert (pos.xyww), so use GL_LEQUAL instead of GL_LESS
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);

    shader.use();
    // Strip translation from the view matrix so zooming/panning never moves you closer to the sky
    shader.setMat4("uView", glm::mat4(glm::mat3(view)));
    shader.setMat4("uProjection", projection);
    shader.setInt("uSkybox", 0);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTex_);

    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);

    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}
```

> **Optional cleanup in `Skybox::load(...)`:** If you reload `load(...)` twice or fail halfway through, deleting an old `cubemapTex_` first (or calling `glDeleteTextures(1, &cubemapTex_)` on failure) avoids leaking a texture handle.

---

### Step 1.3 — Write the Skybox Vertex Shader
**File to edit:** `shaders/skybox.vert`

```glsl
#version 330 core

layout (location = 0) in vec3 aPos;

uniform mat4 uView;
uniform mat4 uProjection;

out vec3 vTexDir;

void main()
{
    // The 3D vertex position on the unit cube IS the direction vector for sampling the cubemap
    vTexDir = aPos;

    vec4 pos = uProjection * uView * vec4(aPos, 1.0);

    // Force z = w so after perspective divide (z / w), depth equals 1.0 (the far plane)
    gl_Position = pos.xyww;
}
```

---

### Step 1.4 — Write the Skybox Fragment Shader
**File to edit:** `shaders/skybox.frag`

```glsl
#version 330 core

in vec3 vTexDir;

uniform samplerCube uSkybox;

out vec4 FragColor;

void main()
{
    FragColor = texture(uSkybox, vTexDir);
}
```

---

### Step 1.5 — Wire the Skybox into `main.cpp`
**File to edit:** `src/main.cpp`

1. Include `"Skybox.hpp"` near line 8 (alongside `"Shader.hpp"`).
2. Notice `resolveAssetPath(const std::string& filename)` expects a filename inside `assets/` and returns its full path, whereas `Skybox::load(assetsDir)` wants the **directory** path. You can get the directory cleanly by calling `std::filesystem::path(resolveAssetPath("px.png")).parent_path().string()`.
3. After loading `boxShader` and initializing `boxRenderer` (around line 210), load `skyboxShader` and `skybox`:

```cpp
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
if (!skybox.load(assetsDir))
{
    std::cerr << "Failed to load skybox textures from: " << assetsDir << '\n';
    glfwDestroyWindow(window);
    glfwTerminate();
    return 1;
}
skybox.init();
```

4. Inside the render loop (right **after** `boxRenderer.render(boxShader, view, projection);` at line 228):

```cpp
skybox.render(skyboxShader, view, projection);
```

> **Build & Test Now!** Press `Ctrl+Shift+B` in VS Code (or run `.\run.ps1` in terminal). You should see your 3D wireframe box floating inside the skybox environment, and orbiting with the mouse should smoothly rotate the sky!

---

## 3. Milestone 2 — Particle Data, Gravity & Box Collisions

Now let's build the simulation data structure and get particles falling and bouncing inside the `[-1, 1]^3` container before adding SPH fluid pressure math.

### Step 2.1 — Declare `Particle` and `FluidSimulation`
**File to edit:** `src/FluidSimulation.hpp`

```cpp
#pragma once

#include <glm/glm.hpp>
#include <vector>

struct Particle
{
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 force{0.0f};
    float density = 0.0f;
    float pressure = 0.0f;
};

class FluidSimulation
{
public:
    FluidSimulation(const glm::vec3& minBounds, const glm::vec3& maxBounds);

    void reset();
    void step(float dt);

    const std::vector<Particle>& getParticles() const { return particles_; }
    float getParticleRadius() const { return particleRadius_; }

    // Optional interactive toggles for later
    void setGravity(const glm::vec3& g) { gravity_ = g; }

private:
    glm::vec3 minBounds_;
    glm::vec3 maxBounds_;
    glm::vec3 gravity_{0.0f, -9.81f, 0.0f};

    std::vector<Particle> particles_;

    // Visual & collision radius of each particle
    float particleRadius_ = 0.034f;
    float minSep_ = 2.0f * particleRadius_;
    float maxSpeed_ = 12.0f;
    // Damping on wall bounce (0 = sticks to wall, 1 = perfect elastic bounce)
    float wallRestitution_ = 0.10f;

    void spawnDamBreak();
    void integrateAndCollide(float dt);
};
```

---

### Step 2.2 — Implement Particle Spawning, Gravity & Wall Collisions
**File to edit:** `src/FluidSimulation.cpp`

```cpp
#include "FluidSimulation.hpp"

#include <algorithm>
#include <random>

FluidSimulation::FluidSimulation(const glm::vec3& minBounds, const glm::vec3& maxBounds)
    : minBounds_(minBounds)
    , maxBounds_(maxBounds)
{
    reset();
}

void FluidSimulation::reset()
{
    particles_.clear();
    spawnDamBreak();
}

void FluidSimulation::spawnDamBreak()
{
    // Spawn a 12 x 18 x 14 block (3,024 particles) in one corner of the [-1, 1]^3 box
    const int countX = 12;
    const int countY = 18;
    const int countZ = 14;
    const float spacing = 0.07f;

    particles_.reserve(static_cast<size_t>(countX * countY * countZ));

    // Deterministic RNG so small jitter breaks unnatural grid symmetry
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> jitter(-0.003f, 0.003f);

    const glm::vec3 start = minBounds_ + glm::vec3(0.10f);

    for (int x = 0; x < countX; ++x)
    {
        for (int y = 0; y < countY; ++y)
        {
            for (int z = 0; z < countZ; ++z)
            {
                Particle p;
                p.position = start + glm::vec3(
                    x * spacing + jitter(rng),
                    y * spacing + jitter(rng),
                    z * spacing + jitter(rng)
                );
                particles_.push_back(p);
            }
        }
    }
}

void FluidSimulation::step(float dt)
{
    // In Milestone 4 we will insert density/pressure/viscosity passes right here!
    integrateAndCollide(dt);
}

void FluidSimulation::integrateAndCollide(float dt)
{
    for (Particle& p : particles_)
    {
        // For Milestone 2 (before SPH density is computed), acceleration is just gravity.
        // In Milestone 4 we will add (p.force / p.density).
        const glm::vec3 accel = gravity_;

        // Semi-Implicit Euler: update velocity first, then position using the new velocity
        p.velocity += accel * dt;
        p.velocity *= 0.998f; // Gentle damping so numerical micro-jitter settles
        p.position += p.velocity * dt;

        // Clamp against all 6 faces of the box (axis 0=X, 1=Y, 2=Z)
        for (int axis = 0; axis < 3; ++axis)
        {
            const float lo = minBounds_[axis] + particleRadius_;
            const float hi = maxBounds_[axis] - particleRadius_;

            if (p.position[axis] < lo)
            {
                p.position[axis] = lo;
                if (p.velocity[axis] < 0.0f)
                {
                    p.velocity[axis] *= -wallRestitution_;
                }
            }
            else if (p.position[axis] > hi)
            {
                p.position[axis] = hi;
                // Check velocity (NOT position!) so inward-moving particles aren't flipped back into the wall
                if (p.velocity[axis] > 0.0f)
                {
                    p.velocity[axis] *= -wallRestitution_;
                }
            }
        }

        // Safety speed cap to prevent stray particles from launching on extreme collisions
        const float speed = glm::length(p.velocity);
        if (speed > maxSpeed_)
        {
            p.velocity = (p.velocity / speed) * maxSpeed_;
        }
    }
}
```

> **Why Semi-Implicit Euler?** Updating `velocity` *before* `position` is just as cheap as standard Euler, but much more stable for oscillatory systems like springs and fluids.

---

## 4. Milestone 3 — Rendering Particles as 3D Spheres (`ParticleRenderer`)

Instead of drawing 2,000+ separate sphere meshes (slow draw calls or complex instancing setup), OpenGL lets us send **1 vertex per particle** using `GL_POINTS` and turn each point into a lit 3D sphere inside the fragment shader.

### Step 3.1 — Declare `ParticleRenderer`
**File to edit:** `src/ParticleRenderer.hpp`

```cpp
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <cstddef>
#include <vector>

class Shader;
struct Particle;

class ParticleRenderer
{
public:
    ParticleRenderer() = default;
    ~ParticleRenderer();

    ParticleRenderer(const ParticleRenderer&) = delete;
    ParticleRenderer& operator=(const ParticleRenderer&) = delete;

    void init(std::size_t maxParticles);
    void render(
        const Shader& shader,
        const std::vector<Particle>& particles,
        float particleRadius,
        const glm::mat4& view,
        const glm::mat4& projection,
        int viewportHeight
    );

private:
    struct ParticleVertex
    {
        glm::vec3 position;
        float speed;
    };

    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    std::size_t maxParticles_ = 0;
    std::vector<ParticleVertex> stagingBuffer_;
};
```

---

### Step 3.2 — Implement Dynamic VBO Upload & Drawing
**File to edit:** `src/ParticleRenderer.cpp`

Notice `#include <cstddef>` for `offsetof` and `#include <algorithm>` for `std::min`!

```cpp
#include "ParticleRenderer.hpp"
#include "FluidSimulation.hpp"
#include "Shader.hpp"

#include <algorithm>
#include <cstddef>

ParticleRenderer::~ParticleRenderer()
{
    if (vbo_ != 0) glDeleteBuffers(1, &vbo_);
    if (vao_ != 0) glDeleteVertexArrays(1, &vao_);
}

void ParticleRenderer::init(std::size_t maxParticles)
{
    maxParticles_ = maxParticles;
    stagingBuffer_.reserve(maxParticles_);

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    // Allocate GPU buffer once with GL_DYNAMIC_DRAW (nullptr means uninitialized for now)
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(maxParticles_ * sizeof(ParticleVertex)),
        nullptr,
        GL_DYNAMIC_DRAW
    );

    // Attribute 0: vec3 position
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        sizeof(ParticleVertex),
        reinterpret_cast<const void*>(offsetof(ParticleVertex, position))
    );
    glEnableVertexAttribArray(0);

    // Attribute 1: float speed
    glVertexAttribPointer(
        1, 1, GL_FLOAT, GL_FALSE,
        sizeof(ParticleVertex),
        reinterpret_cast<const void*>(offsetof(ParticleVertex, speed))
    );
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}

void ParticleRenderer::render(
    const Shader& shader,
    const std::vector<Particle>& particles,
    float particleRadius,
    const glm::mat4& view,
    const glm::mat4& projection,
    int viewportHeight)
{
    if (particles.empty() || vao_ == 0) return;

    const std::size_t count = std::min(particles.size(), maxParticles_);
    stagingBuffer_.resize(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        stagingBuffer_[i].position = particles[i].position;
        stagingBuffer_[i].speed = glm::length(particles[i].velocity);
    }

    // Stream new positions into the existing GPU allocation (no reallocation)
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferSubData(
        GL_ARRAY_BUFFER,
        0,
        static_cast<GLsizeiptr>(count * sizeof(ParticleVertex)),
        stagingBuffer_.data()
    );
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    shader.use();
    shader.setMat4("uView", view);
    shader.setMat4("uProjection", projection);
    shader.setFloat("uParticleRadius", particleRadius);
    shader.setFloat("uViewportHeight", static_cast<float>(viewportHeight));

    glBindVertexArray(vao_);
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(count));
    glBindVertexArray(0);
}
```

---

### Step 3.3 — Write the Particle Shaders
**File to edit:** `shaders/particle.vert`

```glsl
#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in float aSpeed;

uniform mat4 uView;
uniform mat4 uProjection;
uniform float uParticleRadius;
uniform float uViewportHeight;

out float vSpeed;
out vec3 vViewPos;

void main()
{
    vec4 viewPos = uView * vec4(aPos, 1.0);
    vViewPos = viewPos.xyz;
    vSpeed = aSpeed;

    gl_Position = uProjection * viewPos;

    // Perspective-correct screen diameter in pixels:
    // projection[1][1] = 1 / tan(fov / 2)
    float dist = max(-viewPos.z, 0.05);
    gl_PointSize = (uParticleRadius * uViewportHeight * uProjection[1][1]) / dist;
}
```

**File to edit:** `shaders/particle.frag`

```glsl
#version 330 core

in float vSpeed;
in vec3 vViewPos;

uniform mat4 uProjection;
uniform float uParticleRadius;

out vec4 FragColor;

void main()
{
    // gl_PointCoord goes from (0,0) top-left to (1,1) bottom-right.
    // Remap to [-1, 1] with +Y pointing up.
    vec2 coord = gl_PointCoord * 2.0 - 1.0;
    coord.y = -coord.y;

    float r2 = dot(coord, coord);
    if (r2 > 1.0)
        discard;

    // Reconstruct unit sphere normal in view space
    float z = sqrt(1.0 - r2);
    vec3 normal = normalize(vec3(coord, z));

    // Diffuse + ambient lighting
    vec3 lightDir = normalize(vec3(0.4, 0.8, 0.6));
    float diffuse = max(dot(normal, lightDir), 0.0);
    float ambient = 0.28;

    // Color calm water deep blue and fast-moving splashes bright cyan/white
    vec3 deepBlue = vec3(0.08, 0.38, 0.82);
    vec3 foamCyan = vec3(0.65, 0.92, 1.00);
    vec3 baseColor = mix(deepBlue, foamCyan, clamp(vSpeed / 4.5, 0.0, 1.0));

    vec3 color = baseColor * (ambient + 0.72 * diffuse);
    FragColor = vec4(color, 1.0);

    // Write accurate sphere surface depth so overlapping spheres intersect cleanly
    vec4 clipPos = uProjection * vec4(vViewPos + normal * uParticleRadius, 1.0);
    float ndcDepth = clipPos.z / clipPos.w;
    gl_FragDepth = ndcDepth * 0.5 + 0.5;
}
```

---

### Step 3.4 — Hook Simulation & Particles into `main.cpp`
**File to edit:** `src/main.cpp`

1. **Add includes** at the top of `src/main.cpp`:
   ```cpp
   #include "FluidSimulation.hpp"
   #include "ParticleRenderer.hpp"
   #include <algorithm>
   ```
2. **Enable programmable point sizes** right after `glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);` (around line 196):
   ```cpp
   glEnable(GL_PROGRAM_POINT_SIZE);
   ```
   *(If you skip `glEnable(GL_PROGRAM_POINT_SIZE);`, OpenGL ignores `gl_PointSize` in `particle.vert` and every particle renders as a tiny 1-pixel dot!)*

3. **Initialize shader, simulation, and renderer** right after `boxRenderer.init();` (around line 210):
   ```cpp
   Shader particleShader;
   if (!particleShader.loadFromFiles(resolveShaderPath("particle.vert"), resolveShaderPath("particle.frag")))
   {
       std::cerr << "Failed to load particle shaders\n";
       glfwDestroyWindow(window);
       glfwTerminate();
       return 1;
   }

   FluidSimulation fluidSim(boxRenderer.getMinBounds(), boxRenderer.getMaxBounds());

   ParticleRenderer particleRenderer;
   particleRenderer.init(fluidSim.getParticles().size());
   ```

4. **Step with a fixed timestep** and render particles inside the `while (!glfwWindowShouldClose(window))` loop:
   ```cpp
   constexpr float fixedDt = 1.0f / 240.0f;
   float accumulator = 0.0f; // Declare once BEFORE the while loop!
   ```
   Inside the loop (replacing `(void)deltaTime;`):
   ```cpp
   // Cap deltaTime and substeps so startup or window-dragging never stalls a frame
   if (!state.paused)
   {
       accumulator += std::min(deltaTime, 0.03f);
       int substeps = 0;
       while (accumulator >= fixedDt && substeps < 4)
       {
           fluidSim.step(fixedDt);
           accumulator -= fixedDt;
           ++substeps;
       }
   }
   ```
   *(Tip: If you measure FPS, throttle `std::cout` to once per second or update the window title—printing to the Windows console every frame slows down the render loop.)*
   And render particles right before `skybox.render(...)`:
   ```cpp
   boxRenderer.render(boxShader, view, projection);
   particleRenderer.render(
       particleShader,
       fluidSim.getParticles(),
       fluidSim.getParticleRadius(),
       view,
       projection,
       state.height
   );
   skybox.render(skyboxShader, view, projection);
   ```

> **Build & Test Now!** Run the app: you should see 3,024 blue spheres drop to the bottom of the box and bounce slightly before settling flat on the floor. Now you're ready to make them behave like real fluid!

---

## 5. Milestone 4 — Core 3D SPH Fluid Physics

In Smoothed Particle Hydrodynamics (SPH), each particle carries mass $m$ and interacts with neighbors $j$ within smoothing radius $h$:
- When particles get too crowded ($\rho_i > \rho_0$), pressure pushes them apart.
- When neighboring particles move at different velocities, viscosity blends their motion smoothly.

### Step 4.1 — Add SPH Parameters & Pass Declarations
**File to edit:** `src/FluidSimulation.hpp`

Add these SPH constants and private methods inside `class FluidSimulation`:

```cpp
private:
    // ... keep existing bounds, gravity_, particles_, particleRadius_, wallRestitution_ ...

    // SPH parameters (tied to spawn spacing = 0.07f)
    float smoothingRadius_ = 0.147f;  // h = 2.1 * spacing (~20-40 neighbors)
    float restDensity_     = 1000.0f; // rho_0 (water)
    float particleMass_    = 0.343f;  // m = restDensity * spacing^3
    float stiffness_       = 55.0f;   // Gas constant k (keeps CFL safe at fixedDt = 1/240)
    float viscosity_       = 2.0f;    // Dynamic viscosity mu (enough damping to settle calmly)

    // Precomputed 3D kernel constants
    float poly6Coeff_     = 0.0f;
    float spikyGradCoeff_ = 0.0f;
    float viscLapCoeff_   = 0.0f;

    void initKernelCoefficients();
    void computeDensitiesAndPressures();
    void computeForces();
```

---

### Step 4.2 — Implement 3D Kernels, Density/Pressure & Force Passes
**File to edit:** `src/FluidSimulation.cpp`

1. Add `#include <cmath>` at the top of `src/FluidSimulation.cpp`.
2. Call `initKernelCoefficients();` inside the `FluidSimulation` constructor (before `reset()`).
3. Update `step(float dt)` and `integrateAndCollide(float dt)` to run all three passes.

```cpp
void FluidSimulation::initKernelCoefficients()
{
    constexpr float pi = 3.14159265358979323846f;
    const float h = smoothingRadius_;

    // 3D SPH normalization constants (different from 2D!)
    poly6Coeff_     = 315.0f / (64.0f * pi * std::pow(h, 9));
    spikyGradCoeff_ = -45.0f / (pi * std::pow(h, 6));
    viscLapCoeff_   =  45.0f / (pi * std::pow(h, 6));
}

void FluidSimulation::step(float dt)
{
    computeDensitiesAndPressures();
    computeForces();
    integrateAndCollide(dt);
}

void FluidSimulation::computeDensitiesAndPressures()
{
    const float h2 = smoothingRadius_ * smoothingRadius_;
    const std::size_t n = particles_.size();

    for (std::size_t i = 0; i < n; ++i)
    {
        float rho = 0.0f;
        const glm::vec3& posI = particles_[i].position;

        for (std::size_t j = 0; j < n; ++j) // Includes i == j (self-density)
        {
            const glm::vec3 diff = posI - particles_[j].position;
            const float r2 = glm::dot(diff, diff);
            if (r2 < h2)
            {
                const float term = h2 - r2;
                rho += particleMass_ * poly6Coeff_ * term * term * term;
            }
        }

        particles_[i].density = std::max(rho, restDensity_ * 0.01f);

        // Clamp negative pressure to 0 so surface particles don't clump together
        particles_[i].pressure = std::max(0.0f, stiffness_ * (particles_[i].density - restDensity_));
    }
}

void FluidSimulation::computeForces()
{
    const float h = smoothingRadius_;
    const float h2 = h * h;
    const std::size_t n = particles_.size();

    for (std::size_t i = 0; i < n; ++i)
    {
        glm::vec3 fPressure(0.0f);
        glm::vec3 fViscosity(0.0f);

        const Particle& pi = particles_[i];

        for (std::size_t j = 0; j < n; ++j)
        {
            if (i == j) continue;

            const Particle& pj = particles_[j];
            const glm::vec3 rVec = pi.position - pj.position;
            const float r2 = glm::dot(rVec, rVec);

            // Check squared distance first so we skip sqrt for out-of-range neighbors
            if (r2 >= h2 || r2 < 1e-12f) continue;

            const float r = std::sqrt(r2);
            const glm::vec3 dir = rVec / r;
            const float hr = h - r;

            // Core separation repulsion: in box corners/edges, SPH density drops below restDensity_
            // so SPH pressure becomes 0. Scaling by restDensity_ (~250 m/s^2) prevents edge clumping.
            if (r < minSep_)
            {
                const float overlap = (minSep_ - r) / minSep_;
                fPressure += (restDensity_ * 250.0f * overlap) * dir;
            }

            // Symmetric pressure force density (N / m^3) using Spiky gradient
            const float pressureTerm = -particleMass_ * (pi.pressure + pj.pressure) / (2.0f * pj.density);
            fPressure += pressureTerm * spikyGradCoeff_ * (hr * hr) * dir;

            // Viscosity force density (N / m^3) using Viscosity Laplacian
            const glm::vec3 velDiff = pj.velocity - pi.velocity;
            fViscosity += viscosity_ * particleMass_ * (velDiff / pj.density) * (viscLapCoeff_ * hr);
        }

        particles_[i].force = fPressure + fViscosity;
    }
}
```

4. Finally, update the single acceleration line inside `integrateAndCollide(float dt)` in `src/FluidSimulation.cpp`:

```cpp
// Replace: const glm::vec3 accel = gravity_;
// With:    (force is force density in N/m^3, so dividing by density gives m/s^2)
const glm::vec3 accel = (p.force / p.density) + gravity_;
```

> **Build & Test Now!** Your block of particles will now collapse as a real liquid dam-break, splash against the opposite wall of the box, and slosh back and forth! (Note: in Debug mode, 3,024 particles with $O(N^2)$ loops may feel a bit slow; **Release** mode or Milestone 5's spatial grid will make it fly!)

---

## 6. Milestone 5 — Fast Neighbor Search (3D Uniform Grid)

Right now, `computeDensitiesAndPressures()` and `computeForces()` check every particle against every other particle ($1{,}920^2 \approx 3.7\text{ million}$ checks per substep). Because particles only interact within distance $h$, we can bin them into a 3D grid of cubes of side length $h$ and only check the $3 \times 3 \times 3 = 27$ neighboring cells!

With a `[-1, 1]^3` box and `h = 0.147f`, the grid is only $14 \times 14 \times 14 = 2{,}744$ cells—meaning we don't even need a hash table with collisions; a **flat 3D array** works with zero allocations per frame!

### Step 5.1 — Add Grid Storage to `FluidSimulation`
**File to edit:** `src/FluidSimulation.hpp`

Add `#include <cstddef>` and these private members/methods to `class FluidSimulation`:

```cpp
private:
    // ... existing members ...

    // Uniform 3D spatial grid for O(N) neighbor lookup
    glm::ivec3 gridDims_{1, 1, 1};
    std::vector<int> cellCounts_;
    std::vector<int> cellStarts_;
    std::vector<int> cellOffsets_;
    std::vector<std::size_t> sortedIndices_;
    std::vector<int> particleCell_;

    glm::ivec3 positionToCell(const glm::vec3& pos) const;
    int cellCoordToIndex(int cx, int cy, int cz) const;
    void rebuildSpatialGrid();
```

---

### Step 5.2 — Implement Counting-Sort Grid & Update Neighbor Loops
**File to edit:** `src/FluidSimulation.cpp`

1. In `FluidSimulation::FluidSimulation(...)` (or `initKernelCoefficients()`), compute `gridDims_` and pre-size the grid vectors once:

```cpp
const glm::vec3 boxSize = maxBounds_ - minBounds_;
gridDims_ = glm::max(glm::ivec3(glm::ceil(boxSize / smoothingRadius_)), glm::ivec3(1));

const std::size_t totalCells = static_cast<std::size_t>(gridDims_.x * gridDims_.y * gridDims_.z);
cellCounts_.assign(totalCells, 0);
cellStarts_.assign(totalCells, 0);
cellOffsets_.assign(totalCells, 0);
```

2. Implement `positionToCell`, `cellCoordToIndex`, and `rebuildSpatialGrid`:

```cpp
glm::ivec3 FluidSimulation::positionToCell(const glm::vec3& pos) const
{
    const glm::ivec3 cell = glm::ivec3(glm::floor((pos - minBounds_) / smoothingRadius_));
    return glm::clamp(cell, glm::ivec3(0), gridDims_ - glm::ivec3(1));
}

int FluidSimulation::cellCoordToIndex(int cx, int cy, int cz) const
{
    return cx + gridDims_.x * (cy + gridDims_.y * cz);
}

void FluidSimulation::rebuildSpatialGrid()
{
    const std::size_t n = particles_.size();
    sortedIndices_.resize(n);
    particleCell_.resize(n);

    std::fill(cellCounts_.begin(), cellCounts_.end(), 0);

    // Pass 1: count how many particles fall into each cell
    for (std::size_t i = 0; i < n; ++i)
    {
        const glm::ivec3 c = positionToCell(particles_[i].position);
        const int idx = cellCoordToIndex(c.x, c.y, c.z);
        particleCell_[i] = idx;
        cellCounts_[idx]++;
    }

    // Pass 2: exclusive prefix sum -> starting index of each cell inside sortedIndices_
    int runningSum = 0;
    for (std::size_t c = 0; c < cellCounts_.size(); ++c)
    {
        cellStarts_[c] = runningSum;
        cellOffsets_[c] = runningSum;
        runningSum += cellCounts_[c];
    }

    // Pass 3: scatter particle indices into contiguous cell ranges
    for (std::size_t i = 0; i < n; ++i)
    {
        const int cell = particleCell_[i];
        const int dst = cellOffsets_[cell]++;
        sortedIndices_[dst] = i;
    }
}
```

3. Call `rebuildSpatialGrid();` at the start of `FluidSimulation::step(float dt)`:

```cpp
void FluidSimulation::step(float dt)
{
    rebuildSpatialGrid();
    computeDensitiesAndPressures();
    computeForces();
    integrateAndCollide(dt);
}
```

4. Replace the inner `for (std::size_t j = 0; j < n; ++j)` loop in **both** `computeDensitiesAndPressures()` and `computeForces()` with a 27-cell neighborhood loop:

```cpp
const glm::ivec3 center = positionToCell(particles_[i].position);

for (int dz = -1; dz <= 1; ++dz)
{
    const int nz = center.z + dz;
    if (nz < 0 || nz >= gridDims_.z) continue;

    for (int dy = -1; dy <= 1; ++dy)
    {
        const int ny = center.y + dy;
        if (ny < 0 || ny >= gridDims_.y) continue;

        for (int dx = -1; dx <= 1; ++dx)
        {
            const int nx = center.x + dx;
            if (nx < 0 || nx >= gridDims_.x) continue;

            const int cellIdx = cellCoordToIndex(nx, ny, nz);
            const int begin = cellStarts_[cellIdx];
            const int end = begin + cellCounts_[cellIdx];

            for (int k = begin; k < end; ++k)
            {
                const std::size_t j = sortedIndices_[k];
                // ... exact same density or force body using j ...
            }
        }
    }
}
```

### Step 5.3 — Parallelize Neighbor Loops Across CPU Cores (OpenMP)
**Files to edit:** `CMakeLists.txt`, `src/FluidSimulation.cpp`

Both `computeDensitiesAndPressures()` and `computeForces()` only write to `particles_[i]` while reading `particles_[j]`, so they can run in parallel across all CPU cores with zero race conditions:

1. In `CMakeLists.txt`, enable OpenMP for MSVC (and GCC/Clang):
   ```cmake
   if(MSVC)
       target_compile_options(fluidsim PRIVATE /W4 /openmp)
   else()
       target_compile_options(fluidsim PRIVATE -Wall -Wextra -Wpedantic -fopenmp)
   endif()
   ```
2. In `src/FluidSimulation.cpp`, change the outer `i` loop in `computeDensitiesAndPressures()` and `computeForces()` to a **signed `int`** (MSVC's OpenMP 2.0 rejects unsigned `std::size_t` loop variables!) and add `#pragma omp parallel for`:
   ```cpp
   const int n = static_cast<int>(particles_.size());

   #pragma omp parallel for schedule(dynamic, 64)
   for (int i = 0; i < n; ++i)
   {
       // ...
   }
   ```

> **Performance Boost:** With the spatial grid + OpenMP enabled in **Release** mode, you can scale `spawnDamBreak()` up to `14 x 24 x 16 = 5,376` particles (setting `spacing = 0.06f`, `particleRadius_ = 0.028f`, `smoothingRadius_ = 0.126f`, `particleMass_ = 0.216f`, `stiffness_ = 55.0f`, `viscosity_ = 2.0f`) while staying smooth.

---

## 7. Milestone 6 — Polish, Skybox Reflections & Controls

### 7.1 Interactive Simulation Controls
**File to edit:** `src/main.cpp`

1. Add `bool paused = false;` and `bool resetRequested = false;` (or a pointer `FluidSimulation* fluidSim = nullptr;`) inside `struct AppState`.
2. In `keyCallback(...)`:
   - `GLFW_KEY_SPACE`: toggle `state->paused = !state->paused;`
   - `GLFW_KEY_BACKSPACE`: call `state->fluidSim->reset();`
   - `GLFW_KEY_G` / arrow keys: rotate or flip `gravity` to slosh the fluid around!

### 7.2 Fresnel Skybox Reflections on Water
**Files to edit:** `src/ParticleRenderer.hpp`, `src/ParticleRenderer.cpp`, `shaders/particle.frag`

1. Pass `skybox.getCubemapTexture()` into `ParticleRenderer::render(...)`, bind it using `glActiveTexture(GL_TEXTURE1)` + `glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexture)` (do **not** pass `GL_TEXTURE1` directly to `glBindTexture`!), and set `shader.setInt("uSkybox", 1);` + `shader.setMat4("uInvView", glm::inverse(view));`. Unbind `GL_TEXTURE_CUBE_MAP` and restore `glActiveTexture(GL_TEXTURE0)` after drawing.
2. In `shaders/particle.frag`, add `uniform samplerCube uSkybox;` and `uniform mat4 uInvView;`, then blend a Fresnel sky reflection:

```glsl
vec3 viewDir = normalize(-vViewPos);
vec3 reflView = reflect(-viewDir, normal);
vec3 reflWorld = mat3(uInvView) * reflView;
vec3 skyColor = texture(uSkybox, reflWorld).rgb;

// Include a base reflectivity (0.20) so small spheres visibly reflect the skybox
// even near their center, ramping up to 0.90 at grazing edges
float fresnel = 0.20 + 0.70 * pow(1.0 - max(dot(normal, viewDir), 0.0), 2.5);
float spec = pow(max(dot(reflView, lightDir), 0.0), 32.0) * 0.45;

vec3 litWater = baseColor * (ambient + 0.72 * diffuse);
vec3 color = mix(litWater, skyColor, fresnel) + vec3(spec);
```

### 7.3 Further Upgrades
- **Tait Equation of State (Less Compressible Water):** In `computeDensitiesAndPressures()`, replace ideal gas pressure with `B * (std::pow(rho / restDensity_, 7.0f) - 1.0f)` (clamped to `>= 0.0f`).
- **Translucent Glass Box Walls:** Add 6 semi-transparent quads to `src/BoxRenderer.cpp` and draw them *after* particles and skybox with `glDepthMask(GL_FALSE)`.
- **Position Based Fluids (PBF) / Screen-Space Fluid Rendering (SSFR):** Smooth particle depths in screen space into a continuous glossy water surface.

---

## 8. Troubleshooting Checklist

| Symptom | Likely Cause | File to Check & Fix |
| :--- | :--- | :--- |
| Compiler error: `cannot access private member` on `Skybox::load` | Methods inside `class Skybox` need `public:` | `src/Skybox.hpp`: add `public:` above constructors/methods. |
| Compiler error: `'offsetof': identifier not found` | Missing `<cstddef>` include | `src/ParticleRenderer.cpp`: add `#include <cstddef>`. |
| Particles render as 1-pixel dots | Programmable point size not enabled | `src/main.cpp`: add `glEnable(GL_PROGRAM_POINT_SIZE);`. |
| Skybox doesn't appear or clips geometry | Wrong depth test or missing `pos.xyww` | `src/Skybox.cpp` (`GL_LEQUAL`) & `shaders/skybox.vert` (`pos.xyww`). |
| Skybox faces look upside down or show seams | Vertical flip left enabled or seamless filtering off | `src/Skybox.cpp` (`stbi_set_flip_vertically_on_load(false)`) & `src/main.cpp` (`GL_TEXTURE_CUBE_MAP_SEAMLESS`). |
| Particles explode on frame 1 or jitter forever | `fixedDt` exceeds CFL limit ($\Delta t \lesssim 0.25\, h / \sqrt{k}$), `viscosity_` too low, or missing `r == 0` guard | `src/main.cpp` (`fixedDt = 1/240`, clamp `deltaTime` & `substeps`), `src/FluidSimulation.hpp` (`stiffness_ = 55`, `viscosity_ = 2.0`), `src/FluidSimulation.cpp` (`p.velocity *= 0.998f`, `r2 < 1e-12f`). |
| Particles clump along bottom edges/corners | Corner SPH density drops below `restDensity_` so pressure = 0; or `+` wall check tests `position` instead of `velocity` | `src/FluidSimulation.cpp`: add `minSep_` core repulsion scaled by `restDensity_` (`250.0f`), and check `p.velocity[axis] > 0.0f` on `hi` bounds. |
| Particles clump into a tight ball | Negative pressure not clamped or wrong kernel | `src/FluidSimulation.cpp`: clamp `pressure >= 0.0f` and use Spiky gradient for pressure. |
| Fluid compresses like gas | `stiffness_` too low for `restDensity_` | `src/FluidSimulation.hpp`: increase `stiffness_` (while keeping `fixedDt` inside CFL). |
| Low FPS in Release build | `sqrt` called before `r2` check, single-threaded SPH loops, or `std::cout` every frame | `src/FluidSimulation.cpp` (`r2 >= h2` check + OpenMP `/openmp`), `src/main.cpp` (throttle console prints). |
| Skybox reflection doesn't work / `GL_INVALID_ENUM` | Passed `GL_TEXTURE1` to `glBindTexture` instead of `glActiveTexture(GL_TEXTURE1)` + `GL_TEXTURE_CUBE_MAP` | `src/ParticleRenderer.cpp`: call `glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexture);`. |


---

## 9. Milestone 7 — Translucent Fluid Surface (Screen-Space Fluid Rendering)

Rendering individual spheres makes the motion clear while debugging, but real water looks like one continuous, glossy, translucent volume. Because OpenGL 3.3 Core does not have compute shaders (added in 4.3), the fastest and cleanest way to turn your particles into real liquid on an Intel Iris Xe GPU is **Screen-Space Fluid Rendering (SSFR)**.

Instead of building a 3D triangle mesh on the CPU every frame, SSFR renders the fluid in **5 GPU passes**:
1. **Background Scene Pass (`sceneFbo_`):** Render your `BoxRenderer` and `Skybox` into an offscreen color + depth texture so the fluid can refract what is behind it.
2. **Fluid Depth Pass (`depthFbo_`):** Render slightly oversized spheres (`1.45 * particleRadius`) into a `GL_R32F` linear-depth texture (`-viewPos.z`).
3. **Bilateral Depth Blur (`blurFboA_` / `blurFboB_`):** Smooth the depth map horizontally and vertically so adjacent spheres fuse into one continuous surface while keeping outer silhouettes sharp.
4. **Fluid Thickness Pass (`thicknessFbo_`):** Accumulate additive (`GL_ONE, GL_ONE`) particle thickness into a `GL_R16F` texture so shallow splashes look clear and deep pools look rich blue.
5. **Composite Pass (Screen):** Reconstruct surface normals from the smoothed depth, apply **Beer-Lambert absorption** from thickness, **refract** `sceneFbo_`, and blend **Fresnel skybox reflection + specular highlights**.

---

### Step 9.1 — Register `FluidSurfaceRenderer` in CMake and Declare the Class
**File to edit:** `CMakeLists.txt`

Add `src/FluidSurfaceRenderer.cpp` inside `add_executable(fluidsim ...)`:

```cmake
add_executable(fluidsim
    src/main.cpp
    src/Shader.cpp
    src/OrbitCamera.cpp
    src/BoxRenderer.cpp
    src/FluidSimulation.cpp
    src/ParticleRenderer.cpp
    src/FluidSurfaceRenderer.cpp
    src/Skybox.cpp
)
```

**File to create:** `src/FluidSurfaceRenderer.hpp`

```cpp
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <cstddef>
#include <vector>

class Shader;
struct Particle;

class FluidSurfaceRenderer
{
public:
    FluidSurfaceRenderer() = default;
    ~FluidSurfaceRenderer();

    FluidSurfaceRenderer(const FluidSurfaceRenderer&) = delete;
    FluidSurfaceRenderer& operator=(const FluidSurfaceRenderer&) = delete;

    void init(std::size_t maxParticles, int width, int height);
    void resize(int width, int height);

    // Call before drawing BoxRenderer and Skybox so they render into sceneFbo_
    void beginScenePass(int width, int height);

    // Runs Passes 2-5 and composites the translucent fluid onto the default framebuffer (0)
    void renderFluid(
        const Shader& depthShader,
        const Shader& blurShader,
        const Shader& thicknessShader,
        const Shader& compositeShader,
        const std::vector<Particle>& particles,
        float particleRadius,
        const glm::mat4& view,
        const glm::mat4& projection,
        GLuint skyboxTexture
    );

private:
    int width_ = 0;
    int height_ = 0;
    std::size_t maxParticles_ = 0;

    // Particle position VBO + empty VAO for fullscreen triangle passes
    GLuint particleVao_ = 0;
    GLuint particleVbo_ = 0;
    GLuint quadVao_ = 0;
    std::vector<glm::vec3> posBuffer_;

    // Pass 1: background scene (box + grid + skybox)
    GLuint sceneFbo_ = 0;
    GLuint sceneColorTex_ = 0;
    GLuint sceneDepthTex_ = 0;

    // Pass 2: raw fluid linear depth (GL_R32F) + hardware depth buffer
    GLuint depthFbo_ = 0;
    GLuint depthTex_ = 0;
    GLuint depthRbo_ = 0;

    // Pass 3: ping-pong FBOs for separable bilateral blur
    GLuint blurFboA_ = 0;
    GLuint blurTexA_ = 0;
    GLuint blurFboB_ = 0;
    GLuint blurTexB_ = 0;

    // Pass 4: additive fluid thickness (GL_R16F)
    GLuint thicknessFbo_ = 0;
    GLuint thicknessTex_ = 0;

    void createFramebuffers(int width, int height);
    void destroyFramebuffers();
};
```

---

### Step 9.2 — Implement FBO Setup & Multi-Pass Rendering
**File to create:** `src/FluidSurfaceRenderer.cpp`

> **Important OpenGL 3.3 Core details handled here:**
> - `GL_R32F` depth textures use `GL_NEAREST` filtering so background `0.0` pixels never bleed into foreground fluid edges.
> - `GL_BLEND` is disabled during depth, blur, and composite passes (because `main.cpp` enables alpha blending globally!) and set to additive `GL_ONE, GL_ONE` only during the thickness pass.
> - Even a bufferless fullscreen triangle needs a bound VAO (`quadVao_`) in Core Profile.

```cpp
#include "FluidSurfaceRenderer.hpp"
#include "FluidSimulation.hpp"
#include "Shader.hpp"

#include <algorithm>
#include <iostream>

namespace
{
GLuint createColorTexture(int width, int height, GLint internalFormat, GLenum format, GLenum type, GLint filter)
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}
} // namespace

FluidSurfaceRenderer::~FluidSurfaceRenderer()
{
    destroyFramebuffers();
    if (particleVbo_ != 0) glDeleteBuffers(1, &particleVbo_);
    if (particleVao_ != 0) glDeleteVertexArrays(1, &particleVao_);
    if (quadVao_ != 0) glDeleteVertexArrays(1, &quadVao_);
}

void FluidSurfaceRenderer::init(std::size_t maxParticles, int width, int height)
{
    maxParticles_ = maxParticles;
    posBuffer_.reserve(maxParticles_);

    glGenVertexArrays(1, &particleVao_);
    glGenBuffers(1, &particleVbo_);
    glBindVertexArray(particleVao_);
    glBindBuffer(GL_ARRAY_BUFFER, particleVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(maxParticles_ * sizeof(glm::vec3)),
        nullptr,
        GL_DYNAMIC_DRAW
    );
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // Empty VAO for gl_VertexID fullscreen triangle
    glGenVertexArrays(1, &quadVao_);

    createFramebuffers(width > 0 ? width : 1, height > 0 ? height : 1);
}

void FluidSurfaceRenderer::resize(int width, int height)
{
    if (width <= 0 || height <= 0) return;
    if (width == width_ && height == height_) return;

    destroyFramebuffers();
    createFramebuffers(width, height);
}

void FluidSurfaceRenderer::createFramebuffers(int width, int height)
{
    width_ = width;
    height_ = height;

    // 1. Background scene FBO (color + depth texture)
    sceneColorTex_ = createColorTexture(width_, height_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    sceneDepthTex_ = createColorTexture(width_, height_, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_FLOAT, GL_NEAREST);

    glGenFramebuffers(1, &sceneFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColorTex_, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneDepthTex_, 0);

    // 2. Fluid linear depth FBO (GL_R32F + depth renderbuffer)
    depthTex_ = createColorTexture(width_, height_, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST);
    glGenRenderbuffers(1, &depthRbo_);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRbo_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width_, height_);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    glGenFramebuffers(1, &depthFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, depthFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, depthTex_, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRbo_);

    // 3. Ping-pong blur FBOs (GL_R32F)
    blurTexA_ = createColorTexture(width_, height_, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST);
    glGenFramebuffers(1, &blurFboA_);
    glBindFramebuffer(GL_FRAMEBUFFER, blurFboA_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blurTexA_, 0);

    blurTexB_ = createColorTexture(width_, height_, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST);
    glGenFramebuffers(1, &blurFboB_);
    glBindFramebuffer(GL_FRAMEBUFFER, blurFboB_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blurTexB_, 0);

    // 4. Additive thickness FBO (GL_R16F)
    thicknessTex_ = createColorTexture(width_, height_, GL_R16F, GL_RED, GL_FLOAT, GL_LINEAR);
    glGenFramebuffers(1, &thicknessFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, thicknessFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, thicknessTex_, 0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "[FluidSurfaceRenderer] Incomplete framebuffer!\n";
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void FluidSurfaceRenderer::destroyFramebuffers()
{
    if (sceneFbo_ != 0) glDeleteFramebuffers(1, &sceneFbo_);
    if (sceneColorTex_ != 0) glDeleteTextures(1, &sceneColorTex_);
    if (sceneDepthTex_ != 0) glDeleteTextures(1, &sceneDepthTex_);

    if (depthFbo_ != 0) glDeleteFramebuffers(1, &depthFbo_);
    if (depthTex_ != 0) glDeleteTextures(1, &depthTex_);
    if (depthRbo_ != 0) glDeleteRenderbuffers(1, &depthRbo_);

    if (blurFboA_ != 0) glDeleteFramebuffers(1, &blurFboA_);
    if (blurTexA_ != 0) glDeleteTextures(1, &blurTexA_);
    if (blurFboB_ != 0) glDeleteFramebuffers(1, &blurFboB_);
    if (blurTexB_ != 0) glDeleteTextures(1, &blurTexB_);

    if (thicknessFbo_ != 0) glDeleteFramebuffers(1, &thicknessFbo_);
    if (thicknessTex_ != 0) glDeleteTextures(1, &thicknessTex_);

    sceneFbo_ = sceneColorTex_ = sceneDepthTex_ = 0;
    depthFbo_ = depthTex_ = depthRbo_ = 0;
    blurFboA_ = blurTexA_ = blurFboB_ = blurTexB_ = 0;
    thicknessFbo_ = thicknessTex_ = 0;
}

void FluidSurfaceRenderer::beginScenePass(int width, int height)
{
    resize(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    glViewport(0, 0, width_, height_);
    glClearColor(0.08f, 0.10f, 0.14f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void FluidSurfaceRenderer::renderFluid(
    const Shader& depthShader,
    const Shader& blurShader,
    const Shader& thicknessShader,
    const Shader& compositeShader,
    const std::vector<Particle>& particles,
    float particleRadius,
    const glm::mat4& view,
    const glm::mat4& projection,
    GLuint skyboxTexture)
{
    const std::size_t count = std::min(particles.size(), maxParticles_);
    posBuffer_.resize(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        posBuffer_[i] = particles[i].position;
    }

    if (count > 0)
    {
        glBindBuffer(GL_ARRAY_BUFFER, particleVbo_);
        glBufferSubData(
            GL_ARRAY_BUFFER,
            0,
            static_cast<GLsizeiptr>(count * sizeof(glm::vec3)),
            posBuffer_.data()
        );
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    // Visual radius slightly larger than collision radius so adjacent spheres merge cleanly
    const float surfaceRadius = particleRadius * 1.45f;
    const glm::vec2 texelSize(1.0f / static_cast<float>(width_), 1.0f / static_cast<float>(height_));

    // --- Pass 2: Render fluid sphere linear depth into depthFbo_ ---
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);

    glBindFramebuffer(GL_FRAMEBUFFER, depthFbo_);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f); // 0.0 marks background (no fluid)
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (count > 0)
    {
        depthShader.use();
        depthShader.setMat4("uView", view);
        depthShader.setMat4("uProjection", projection);
        depthShader.setFloat("uParticleRadius", surfaceRadius);
        depthShader.setFloat("uViewportHeight", static_cast<float>(height_));

        glBindVertexArray(particleVao_);
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(count));
        glBindVertexArray(0);
    }

    // --- Pass 3: Separable Bilateral Depth Smoothing (Horizontal -> Vertical) ---
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(quadVao_);

    blurShader.use();
    blurShader.setInt("uDepthTex", 0);
    blurShader.setInt("uBlurRadius", 10);
    blurShader.setFloat("uDepthFalloff", 0.035f);

    // 3a. Horizontal pass: depthTex_ -> blurTexA_
    glBindFramebuffer(GL_FRAMEBUFFER, blurFboA_);
    blurShader.setVec2("uBlurDir", glm::vec2(texelSize.x, 0.0f));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, depthTex_);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // 3b. Vertical pass: blurTexA_ -> blurTexB_
    glBindFramebuffer(GL_FRAMEBUFFER, blurFboB_);
    blurShader.setVec2("uBlurDir", glm::vec2(0.0f, texelSize.y));
    glBindTexture(GL_TEXTURE_2D, blurTexA_);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // --- Pass 4: Additive Fluid Thickness ---
    glBindFramebuffer(GL_FRAMEBUFFER, thicknessFbo_);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);

    if (count > 0)
    {
        thicknessShader.use();
        thicknessShader.setMat4("uView", view);
        thicknessShader.setMat4("uProjection", projection);
        thicknessShader.setFloat("uParticleRadius", surfaceRadius * 1.15f);
        thicknessShader.setFloat("uViewportHeight", static_cast<float>(height_));

        glBindVertexArray(particleVao_);
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(count));
        glBindVertexArray(0);
    }

    // --- Pass 5: Composite Translucent Fluid onto Default Framebuffer ---
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width_, height_);

    compositeShader.use();
    compositeShader.setMat4("uProjection", projection);
    compositeShader.setMat4("uInvView", glm::inverse(view));
    compositeShader.setVec2("uTexelSize", texelSize);
    compositeShader.setInt("uSmoothDepth", 0);
    compositeShader.setInt("uThickness", 1);
    compositeShader.setInt("uSceneColor", 2);
    compositeShader.setInt("uSceneDepth", 3);
    compositeShader.setInt("uSkybox", 4);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, blurTexB_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, thicknessTex_);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, sceneColorTex_);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, sceneDepthTex_);
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexture);

    glBindVertexArray(quadVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);

    // Restore global OpenGL state expected by the rest of the app
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
```

*(Note: `Shader.hpp` already has `setInt`, `setFloat`, `setMat4`. Add `setVec2(const std::string& name, const glm::vec2& value) const` to `src/Shader.hpp` and `src/Shader.cpp` using `glUniform2fv(..., 1, glm::value_ptr(value));` so `uBlurDir` and `uTexelSize` compile cleanly!)*

---

### Step 9.3 — Write the Shared Fullscreen Triangle Vertex Shader
**File to create:** `shaders/fullscreen.vert`

```glsl
#version 330 core

out vec2 vUv;

void main()
{
    // Generates a single triangle covering the entire [-1, 1] screen from gl_VertexID (0, 1, 2)
    float x = -1.0 + float((gl_VertexID & 1) << 2);
    float y = -1.0 + float((gl_VertexID & 2) << 1);
    vUv = vec2(x, y) * 0.5 + 0.5;
    gl_Position = vec4(x, y, 0.0, 1.0);
}
```

---

### Step 9.4 — Write the Fluid Depth Shaders (Pass 2)
**File to create:** `shaders/fluid_depth.vert`

```glsl
#version 330 core

layout (location = 0) in vec3 aPos;

uniform mat4 uView;
uniform mat4 uProjection;
uniform float uParticleRadius;
uniform float uViewportHeight;

out vec3 vViewPos;

void main()
{
    vec4 viewPos = uView * vec4(aPos, 1.0);
    vViewPos = viewPos.xyz;
    gl_Position = uProjection * viewPos;

    float dist = max(-viewPos.z, 0.05);
    gl_PointSize = (uParticleRadius * uViewportHeight * uProjection[1][1]) / dist;
}
```

**File to create:** `shaders/fluid_depth.frag`

```glsl
#version 330 core

in vec3 vViewPos;

uniform mat4 uProjection;
uniform float uParticleRadius;

layout (location = 0) out float outLinearDepth;

void main()
{
    vec2 coord = gl_PointCoord * 2.0 - 1.0;
    coord.y = -coord.y;

    float r2 = dot(coord, coord);
    if (r2 > 1.0)
        discard;

    float z = sqrt(1.0 - r2);
    vec3 viewSurface = vViewPos + vec3(coord, z) * uParticleRadius;

    // Store positive eye-space distance (-z > 0) for bilateral smoothing
    outLinearDepth = -viewSurface.z;

    vec4 clipPos = uProjection * vec4(viewSurface, 1.0);
    gl_FragDepth = (clipPos.z / clipPos.w) * 0.5 + 0.5;
}
```

---

### Step 9.5 — Write the Bilateral Depth Blur Shader (Pass 3)
**File to create:** `shaders/fluid_blur.frag`

A standard Gaussian blur smears fluid depth into `0.0` sky pixels, creating dark outlines. A **bilateral** filter rejects neighbor samples whose depth jumps abruptly across a silhouette edge:

```glsl
#version 330 core

in vec2 vUv;

uniform sampler2D uDepthTex;
uniform vec2 uBlurDir;
uniform int uBlurRadius;
uniform float uDepthFalloff;

layout (location = 0) out float outDepth;

void main()
{
    float centerDepth = texture(uDepthTex, vUv).r;
    if (centerDepth <= 0.0)
    {
        outDepth = 0.0;
        return;
    }

    float sum = 0.0;
    float weightSum = 0.0;
    float sigmaSpatial = float(uBlurRadius) * 0.5;

    for (int i = -uBlurRadius; i <= uBlurRadius; ++i)
    {
        float sampleDepth = texture(uDepthTex, vUv + uBlurDir * float(i)).r;
        if (sampleDepth <= 0.0) continue;

        float r = float(i) / sigmaSpatial;
        float wSpatial = exp(-0.5 * r * r);

        float dz = (sampleDepth - centerDepth) / uDepthFalloff;
        float wRange = exp(-0.5 * dz * dz);

        float w = wSpatial * wRange;
        sum += sampleDepth * w;
        weightSum += w;
    }

    outDepth = (weightSum > 0.0) ? (sum / weightSum) : centerDepth;
}
```

---

### Step 9.6 — Write the Additive Thickness Shaders (Pass 4)
**File to create:** `shaders/fluid_thickness.vert`

```glsl
#version 330 core

layout (location = 0) in vec3 aPos;

uniform mat4 uView;
uniform mat4 uProjection;
uniform float uParticleRadius;
uniform float uViewportHeight;

void main()
{
    vec4 viewPos = uView * vec4(aPos, 1.0);
    gl_Position = uProjection * viewPos;

    float dist = max(-viewPos.z, 0.05);
    gl_PointSize = (uParticleRadius * uViewportHeight * uProjection[1][1]) / dist;
}
```

**File to create:** `shaders/fluid_thickness.frag`

```glsl
#version 330 core

layout (location = 0) out float outThickness;

void main()
{
    vec2 coord = gl_PointCoord * 2.0 - 1.0;
    float r2 = dot(coord, coord);
    if (r2 > 1.0)
        discard;

    // Smooth sphere chord thickness weighted so pooled water accumulates ~1.0 - 4.0
    outThickness = sqrt(1.0 - r2) * 0.06;
}
```

---

### Step 9.7 — Write the Translucent Composite Shader (Pass 5)
**File to create:** `shaders/fluid_composite.frag`

This shader turns the smoothed depth + thickness into translucent, refractive, reflective liquid:

```glsl
#version 330 core

in vec2 vUv;

uniform sampler2D uSmoothDepth;
uniform sampler2D uThickness;
uniform sampler2D uSceneColor;
uniform sampler2D uSceneDepth;
uniform samplerCube uSkybox;

uniform mat4 uProjection;
uniform mat4 uInvView;
uniform vec2 uTexelSize;

out vec4 FragColor;

// Reconstruct view-space position from UV and positive linear eye-space depth
vec3 uvToViewPos(vec2 uv, float linearDepth)
{
    vec2 ndc = uv * 2.0 - 1.0;
    return vec3(
        ndc.x * linearDepth / uProjection[0][0],
        ndc.y * linearDepth / uProjection[1][1],
        -linearDepth
    );
}

void main()
{
    vec3 bgColor = texture(uSceneColor, vUv).rgb;
    float depth = texture(uSmoothDepth, vUv).r;

    // Background pixel (no fluid)
    if (depth <= 0.0)
    {
        FragColor = vec4(bgColor, 1.0);
        return;
    }

    vec3 viewPos = uvToViewPos(vUv, depth);

    // Respect background depth so front box wireframe edges stay in front of the fluid
    vec4 clipPos = uProjection * vec4(viewPos, 1.0);
    float fluidNdcZ = (clipPos.z / clipPos.w) * 0.5 + 0.5;
    float bgDepth = texture(uSceneDepth, vUv).r;
    if (fluidNdcZ >= bgDepth)
    {
        FragColor = vec4(bgColor, 1.0);
        return;
    }

    // Edge-aware finite differences to reconstruct smooth view-space surface normal
    float dRight = texture(uSmoothDepth, vUv + vec2(uTexelSize.x, 0.0)).r;
    float dLeft  = texture(uSmoothDepth, vUv - vec2(uTexelSize.x, 0.0)).r;
    float dUp    = texture(uSmoothDepth, vUv + vec2(0.0, uTexelSize.y)).r;
    float dDown  = texture(uSmoothDepth, vUv - vec2(0.0, uTexelSize.y)).r;

    vec3 ddx = (dRight > 0.0 && (dLeft <= 0.0 || abs(dRight - depth) < abs(depth - dLeft)))
        ? (uvToViewPos(vUv + vec2(uTexelSize.x, 0.0), dRight) - viewPos)
        : (dLeft > 0.0 ? (viewPos - uvToViewPos(vUv - vec2(uTexelSize.x, 0.0), dLeft)) : vec3(1.0, 0.0, 0.0));

    vec3 ddy = (dUp > 0.0 && (dDown <= 0.0 || abs(dUp - depth) < abs(depth - dDown)))
        ? (uvToViewPos(vUv + vec2(0.0, uTexelSize.y), dUp) - viewPos)
        : (dDown > 0.0 ? (viewPos - uvToViewPos(vUv - vec2(0.0, uTexelSize.y), dDown)) : vec3(0.0, 1.0, 0.0));

    vec3 normal = normalize(cross(ddx, ddy));
    if (normal.z < 0.0) normal = -normal; // Ensure normal faces the camera

    // 1. Refraction: offset background UV by surface normal and thickness
    float thickness = texture(uThickness, vUv).r;
    vec2 refractOffset = normal.xy * clamp(thickness * 0.04, 0.005, 0.06);
    vec2 refractUv = clamp(vUv - refractOffset, vec2(0.001), vec2(0.999));
    vec3 refractedScene = texture(uSceneColor, refractUv).rgb;

    // 2. Beer-Lambert light absorption: red absorbs fastest, blue slowest
    vec3 absorption = exp(-thickness * vec3(1.15, 0.42, 0.14));
    vec3 deepTint = vec3(0.04, 0.24, 0.52);
    vec3 transmitted = mix(deepTint, refractedScene * absorption, clamp(absorption.b, 0.15, 1.0));

    // 3. Fresnel skybox reflection (Schlick approximation)
    vec3 viewDir = normalize(-viewPos);
    vec3 reflView = reflect(-viewDir, normal);
    vec3 reflWorld = mat3(uInvView) * reflView;
    vec3 skyColor = texture(uSkybox, reflWorld).rgb;

    float fresnel = 0.04 + 0.90 * pow(1.0 - max(dot(normal, viewDir), 0.0), 4.0);

    // 4. Crisp specular highlight from key light
    vec3 lightDir = normalize(vec3(0.4, 0.8, 0.6));
    float spec = pow(max(dot(reflView, lightDir), 0.0), 64.0) * 0.75;

    vec3 finalColor = mix(transmitted, skyColor, fresnel) + vec3(spec);
    FragColor = vec4(finalColor, 1.0);
}
```

---

### Step 9.8 — Wire `FluidSurfaceRenderer` into `Shader` & `main.cpp`
**Files to edit:** `src/Shader.hpp`, `src/Shader.cpp`, `src/main.cpp`

1. **Add `setVec2` to `Shader`:**
   - In `src/Shader.hpp`: add `void setVec2(const std::string& name, const glm::vec2& value) const;`
   - In `src/Shader.cpp`:
     ```cpp
     void Shader::setVec2(const std::string& name, const glm::vec2& value) const
     {
         glUniform2fv(glGetUniformLocation(programId_, name.c_str()), 1, glm::value_ptr(value));
     }
     ```
2. **In `src/main.cpp`:**
   - Add `#include "FluidSurfaceRenderer.hpp"` and add `bool showFluidSurface = true;` inside `struct AppState` (toggle it with `GLFW_KEY_V` in `keyCallback` so you can compare individual particles vs. the continuous translucent fluid live!).
   - Load the 4 surface shaders and initialize `FluidSurfaceRenderer` after `particleRenderer.init(...)`:
     ```cpp
     Shader depthShader(resolveShaderPath("fluid_depth.vert"), resolveShaderPath("fluid_depth.frag"));
     Shader blurShader(resolveShaderPath("fullscreen.vert"), resolveShaderPath("fluid_blur.frag"));
     Shader thicknessShader(resolveShaderPath("fluid_thickness.vert"), resolveShaderPath("fluid_thickness.frag"));
     Shader compositeShader(resolveShaderPath("fullscreen.vert"), resolveShaderPath("fluid_composite.frag"));

     FluidSurfaceRenderer surfaceRenderer;
     surfaceRenderer.init(fluidSim.getParticles().size(), state.width, state.height);
     ```
   - Update the render section of the main loop:
     ```cpp
     if (state.showFluidSurface)
     {
         // Pass 1: draw box, floor grid, and skybox into offscreen sceneFbo_
         surfaceRenderer.beginScenePass(state.width, state.height);
         boxRenderer.render(boxShader, view, projection);
         skybox.render(skyboxShader, view, projection);

         // Passes 2-5: render continuous translucent fluid and composite to screen
         surfaceRenderer.renderFluid(
             depthShader,
             blurShader,
             thicknessShader,
             compositeShader,
             fluidSim.getParticles(),
             fluidSim.getParticleRadius(),
             view,
             projection,
             skybox.getCubemapTexture()
         );
     }
     else
     {
         glClearColor(0.08f, 0.10f, 0.14f, 1.0f);
         glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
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
     }
     ```

> **Tuning Tips Once Running:**
> - **Too blobby / merged into one thick jelly?** Lower `surfaceRadius` (e.g. `1.25f * particleRadius`) or reduce `uBlurRadius` (`6`–`8`) in `FluidSurfaceRenderer::renderFluid`.
> - **Individual bumps still visible?** Increase `uBlurRadius` (`12`–`14`) or run two iterations of the horizontal/vertical bilateral blur.
> - **Want clearer or deeper water?** Adjust the Beer-Lambert RGB absorption coefficients `vec3(1.15, 0.42, 0.14)` and `0.06` thickness scale in `fluid_thickness.frag` / `fluid_composite.frag`.
