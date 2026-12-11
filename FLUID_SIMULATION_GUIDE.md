# 3D Fluid Simulation Implementation Guide (SPH in OpenGL)

This guide walks you through implementing a real-time **3D Smoothed Particle Hydrodynamics (SPH)** fluid simulation inside the OpenGL project that has been set up for you.

By following these milestones in order, you will always have a working, visualizable program at every step instead of debugging physics and rendering at the same time.

---

## 1. How This Connects to Your Existing Codebase

Your base project already handles windowing, OpenGL 3.3 Core loading, shaders, the container bounding box, and mouse orbit camera controls:

| File | Role | How the Simulation Uses It |
| :--- | :--- | :--- |
| `src/main.cpp` | Window, input, main loop | Step your simulation with a fixed timestep and call your particle renderer after `boxRenderer.render(...)`. |
| `src/BoxRenderer.hpp` / `.cpp` | Renders the `[-1, 1]^3` container box & floor grid | Provides `boxRenderer.getMinBounds()` and `boxRenderer.getMaxBounds()` for fluid wall collisions. |
| `src/Shader.hpp` / `.cpp` | Compiles GLSL shaders and sets uniforms | Reuse this directly to load your new `shaders/particle.vert` and `shaders/particle.frag`. |
| `src/OrbitCamera.hpp` / `.cpp` | Spherical mouse orbit/pan/zoom camera | Provides `view` and `projection` matrices for your particle shader. |
| `CMakeLists.txt` | Build configuration | Add your new `.cpp` files to `add_executable(fluidsim ...)`. |

---

## 2. Recommended File Additions

Create two new modules and a pair of particle shaders:

```text
fluidsim/
├── shaders/
│   ├── box.vert / box.frag          (existing)
│   ├── particle.vert                (new)
│   └── particle.frag                (new)
└── src/
    ├── FluidSimulation.hpp / .cpp   (new: particle state & SPH solver)
    └── ParticleRenderer.hpp / .cpp  (new: dynamic VBO + sphere billboard shader)
```

In `CMakeLists.txt`, add `src/FluidSimulation.cpp` and `src/ParticleRenderer.cpp` inside `add_executable(fluidsim ...)`.

---

## 3. Milestone 1 — Particle Data, Spawning & Box Collisions

Before writing any fluid pressure math, verify that particles spawn inside `BoxRenderer`'s bounds, fall under gravity, and bounce off the walls.

### 3.1 Particle Struct

```cpp
struct Particle
{
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 force{0.0f};
    float density = 0.0f;
    float pressure = 0.0f;
};
```

### 3.2 Spawning a Dam-Break Block

Query the box bounds from `BoxRenderer`:

```cpp
glm::vec3 minB = boxRenderer.getMinBounds(); // (-1, -1, -1)
glm::vec3 maxB = boxRenderer.getMaxBounds(); // ( 1,  1,  1)
```

Pick a uniform particle spacing `s` (for example `s = 0.08f`) and spawn a grid of particles inside one half of the container (leaving room to splash across the box):

```cpp
// Example: 10 x 16 x 12 = 1,920 particles
for (int x = 0; x < 10; ++x)
    for (int y = 0; y < 16; ++y)
        for (int z = 0; z < 12; ++z)
        {
            glm::vec3 pos = glm::vec3(
                minB.x + 0.10f + x * s,
                minB.y + 0.10f + y * s,
                minB.z + 0.10f + z * s
            );
            // Small jitter (e.g., +/- 0.002f) prevents perfectly stacked columns
            particles.push_back(Particle{pos});
        }
```

### 3.3 Fixed-Timestep Loop in `src/main.cpp`

Never feed raw variable `deltaTime` directly into SPH — if you drag the window or hit a frame hitch, a large `dt` will launch particles to infinity. Use an accumulator:

```cpp
constexpr float fixedDt = 1.0f / 120.0f;
float accumulator = 0.0f;

// Inside the while (!glfwWindowShouldClose(window)) loop:
accumulator += std::min(deltaTime, 0.05f); // Clamp hitch spikes
while (accumulator >= fixedDt)
{
    fluidSim.step(fixedDt);
    accumulator -= fixedDt;
}
```

### 3.4 Semi-Implicit Euler & Container Boundary Collisions

For Milestone 1, integrate only gravity `(0, -9.81f, 0)` and clamp each particle to `[minB + r, maxB - r]` where `r` is the visual/collision particle radius (e.g., `r = 0.025f`):

```cpp
constexpr float restitution = 0.3f; // 0 = sticky wall, 1 = elastic bounce

for (auto& p : particles)
{
    glm::vec3 accel = (p.force / std::max(p.density, 1e-4f)) + glm::vec3(0.0f, -9.81f, 0.0f);
    p.velocity += accel * dt;
    p.position += p.velocity * dt;

    for (int axis = 0; axis < 3; ++axis)
    {
        const float lo = minBounds[axis] + particleRadius;
        const float hi = maxBounds[axis] - particleRadius;
        if (p.position[axis] < lo)
        {
            p.position[axis] = lo;
            if (p.velocity[axis] < 0.0f) p.velocity[axis] *= -restitution;
        }
        else if (p.position[axis] > hi)
        {
            p.position[axis] = hi;
            if (p.velocity[axis] > 0.0f) p.velocity[axis] *= -restitution;
        }
    }
}
```

*(Note: For Milestone 1 before density is computed, just use `accel = glm::vec3(0.0f, -9.81f, 0.0f)`.)*

---

## 4. Milestone 2 — Rendering Particles in OpenGL

The cleanest and fastest way to render thousands of 3D fluid particles in OpenGL 3.3 Core is **ray-cast sphere impostors using `GL_POINTS`**. Each particle is a single vertex uploaded to a dynamic VBO, sized in perspective by the vertex shader, and shaded as a lit 3D sphere in the fragment shader.

### 4.1 GPU Data Layout & Dynamic VBO (`ParticleRenderer`)

Define a compact GPU-friendly struct:

```cpp
struct ParticleVertex
{
    glm::vec3 position;
    float speed; // Used to color calm water blue and fast splashes white/cyan
};
```

Setup the VAO/VBO once in `ParticleRenderer::init(size_t maxParticles)`:

```cpp
glGenVertexArrays(1, &vao_);
glGenBuffers(1, &vbo_);
glBindVertexArray(vao_);
glBindBuffer(GL_ARRAY_BUFFER, vbo_);
glBufferData(GL_ARRAY_BUFFER, maxParticles * sizeof(ParticleVertex), nullptr, GL_DYNAMIC_DRAW);

// location 0: position
glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), (void*)offsetof(ParticleVertex, position));
glEnableVertexAttribArray(0);

// location 1: speed
glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleVertex), (void*)offsetof(ParticleVertex, speed));
glEnableVertexAttribArray(1);
glBindVertexArray(0);
```

Each frame, pack `particles` into `std::vector<ParticleVertex>` and upload with `glBufferSubData`:

```cpp
glBindBuffer(GL_ARRAY_BUFFER, vbo_);
glBufferSubData(GL_ARRAY_BUFFER, 0, gpuVertices.size() * sizeof(ParticleVertex), gpuVertices.data());
```

Enable point sizing in `main.cpp` (once after `gladLoadGLLoader`):

```cpp
glEnable(GL_PROGRAM_POINT_SIZE);
```

And draw with:

```cpp
glBindVertexArray(vao_);
glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(gpuVertices.size()));
```

### 4.2 `shaders/particle.vert`

Compute screen-space point size from view-space depth so spheres shrink naturally with distance:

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

    // Perspective point size: proj[1][1] = 1 / tan(fov / 2)
    float dist = max(-viewPos.z, 0.05);
    gl_PointSize = (uParticleRadius * uViewportHeight * uProjection[1][1]) / dist;
}
```

### 4.3 `shaders/particle.frag`

Turn each square `GL_POINT` into a shaded 3D sphere by discarding pixels outside the unit circle and reconstructing the sphere normal:

```glsl
#version 330 core

in float vSpeed;
in vec3 vViewPos;

uniform mat4 uProjection;
uniform float uParticleRadius;

out vec4 FragColor;

void main()
{
    // Map gl_PointCoord from [0, 1] to [-1, 1] (flip Y so +Y is up)
    vec2 coord = gl_PointCoord * 2.0 - 1.0;
    coord.y = -coord.y;

    float r2 = dot(coord, coord);
    if (r2 > 1.0)
        discard;

    float z = sqrt(1.0 - r2);
    vec3 normal = normalize(vec3(coord, z));

    // Simple directional key light in view space
    vec3 lightDir = normalize(vec3(0.4, 0.8, 0.6));
    float diffuse = max(dot(normal, lightDir), 0.0);
    float ambient = 0.28;

    vec3 deepBlue = vec3(0.08, 0.38, 0.82);
    vec3 foamCyan = vec3(0.65, 0.92, 1.00);
    vec3 baseColor = mix(deepBlue, foamCyan, clamp(vSpeed / 4.5, 0.0, 1.0));

    vec3 color = baseColor * (ambient + 0.72 * diffuse);
    FragColor = vec4(color, 1.0);

    // Optional: write true sphere depth so overlapping particles occlude accurately
    vec4 clipPos = uProjection * vec4(vViewPos + normal * uParticleRadius, 1.0);
    float ndcDepth = clipPos.z / clipPos.w;
    gl_FragDepth = ndcDepth * 0.5 + 0.5;
}
```

*(Once you verify particles fall and bounce inside the wireframe box while you orbit the camera, move to Milestone 3!)*

---

## 5. Milestone 3 — Core 3D SPH Physics

In Smoothed Particle Hydrodynamics, every particle represents a small parcel of fluid of mass `m`. Physical quantities at particle `i` are interpolated from neighbors `j` within smoothing radius `h`.

### 5.1 Parameter Sizing (Avoiding Exploding or Collapsing Fluid)

The #1 beginner mistake in SPH is picking `h`, `mass`, and `restDensity` independently. Tie them directly to your spawn spacing `s` (e.g. `s = 0.08f`):

```cpp
const float spacing     = 0.08f;
const float h           = spacing * 2.1f; // ~0.168f (each particle sees ~20-40 neighbors)
const float restDensity = 1000.0f;        // kg/m^3 (water)
const float mass        = restDensity * spacing * spacing * spacing; // ~0.512f
const float stiffness   = 18.0f;          // Gas constant k (or Tait B); tune upward if too squishy
const float viscosity   = 0.08f;          // Dynamic viscosity mu
```

Because `mass = restDensity * spacing^3`, a uniform grid of particles at spacing `s` will naturally evaluate close to `restDensity`!

### 5.2 3D Smoothing Kernels

Make sure you use the **3D** normalization constants (2D tutorials use different constants):

Let $r = \|\mathbf{x}_i - \mathbf{x}_j\|$ and $\mathbf{r} = \mathbf{x}_i - \mathbf{x}_j$. All kernels are `0` when $r \ge h$.

1. **Poly6 Kernel** (used for **density**):
   $$W_{\text{poly6}}(r, h) = \frac{315}{64 \pi h^9} (h^2 - r^2)^3$$

2. **Spiky Kernel Gradient** (used for **pressure force** — prevents clumping when $r \to 0$):
   $$\nabla W_{\text{spiky}}(\mathbf{r}, h) = -\frac{45}{\pi h^6} (h - r)^2 \frac{\mathbf{r}}{r}$$
   *(Guard `r < 1e-6f`! For `i == j` skip; if two distinct particles overlap at `r ~ 0`, nudge along a tiny deterministic offset.)*

3. **Viscosity Kernel Laplacian** (used for **viscosity force**):
   $$\nabla^2 W_{\text{visc}}(r, h) = \frac{45}{\pi h^6} (h - r)$$

Precompute the constant multipliers once when `h` changes:

```cpp
const float pi = 3.14159265358979323846f;
const float poly6Coeff = 315.0f / (64.0f * pi * std::pow(h, 9));
const float spikyGradCoeff = -45.0f / (pi * std::pow(h, 6));
const float viscLapCoeff = 45.0f / (pi * std::pow(h, 6));
```

### 5.3 Simulation Substep Order

Every `step(dt)` performs three passes over the particles:

#### Pass 1: Density & Pressure
For each particle `i`:

```cpp
float rho = 0.0f;
for (int j : neighborsOf(i)) // includes j == i!
{
    glm::vec3 diff = particles[i].position - particles[j].position;
    float r2 = glm::dot(diff, diff);
    if (r2 < h * h)
    {
        float term = (h * h - r2);
        rho += mass * poly6Coeff * term * term * term;
    }
}
particles[i].density = std::max(rho, restDensity * 0.01f);

// Clamp negative pressure to 0 (prevents tensile clustering at free surfaces)
particles[i].pressure = std::max(0.0f, stiffness * (particles[i].density - restDensity));
```

*(Tip: For noticeably more incompressible water-like splashes, try the **Tait equation of state** later: `pressure = B * (std::pow(rho / restDensity, 7.0f) - 1.0f)`.)*

#### Pass 2: Pressure & Viscosity Forces
For each particle `i`:

```cpp
glm::vec3 fPressure(0.0f);
glm::vec3 fViscosity(0.0f);

for (int j : neighborsOf(i))
{
    if (i == j) continue;

    glm::vec3 rVec = particles[i].position - particles[j].position;
    float r = glm::length(rVec);
    if (r >= h || r < 1e-6f) continue;

    glm::vec3 dir = rVec / r;
    float hr = h - r;

    // Symmetric pressure force (conserves momentum: F_ij = -F_ji)
    float pressureTerm = -mass * (particles[i].pressure + particles[j].pressure) / (2.0f * particles[j].density);
    fPressure += pressureTerm * spikyGradCoeff * (hr * hr) * dir;

    // Viscosity force (dampens relative velocity between neighbors)
    glm::vec3 velDiff = particles[j].velocity - particles[i].velocity;
    fViscosity += viscosity * mass * (velDiff / particles[j].density) * (viscLapCoeff * hr);
}

particles[i].force = fPressure + fViscosity;
```

*(Note on units: following Müller et al. (2003), `fPressure` and `fViscosity` above are **force densities** in $\text{N}/\text{m}^3$, so dividing `p.force` by `p.density` in Pass 3 yields acceleration in $\text{m}/\text{s}^2$. Alternatively, if you use the momentum-conserving acceleration form $\mathbf{a}_{\text{pressure}} = -\sum_j m (p_i / \rho_i^2 + p_j / \rho_j^2)\nabla W$, do not divide by `p.density` again in Pass 3.)*

#### Pass 3: Integrate & Collide with Box Bounds
Run the Semi-Implicit Euler integration and box boundary bounce from Milestone 1.

---

## 6. Milestone 4 — Fast Neighbor Search (3D Spatial Hash Grid)

Brute-force `O(N^2)` neighbor loops slow down sharply above ~1,500 particles. Because all interactions vanish beyond `h`, you can partition space into cubic cells of side length `cellSize = h` and only check the $3 \times 3 \times 3 = 27$ neighboring cells!

### Zero-Allocation Spatial Hash Pattern

1. Pick a hash table size `tableSize` (e.g. a prime near `2 * numParticles`, or simply `gridResX * gridResY * gridResZ` since your box is bounded to `[-1, 1]^3`!).
   - In fact, because your box is fixed (`[-1, 1]^3`, width `2.0`), with `h = 0.168`, a dense 3D grid is only `12 x 12 x 12 = 1,728` cells!
   - A **dense 3D grid of `(cellStart, cellCount)`** has **zero hash collisions** and takes just a few kilobytes!

2. Algorithm every substep:
   - Compute cell coordinate `(cx, cy, cz) = floor((pos - minBounds) / h)` clamped to `[0, gridDim - 1]`.
   - Linear index `cellIdx = cx + gridDim.x * (cy + gridDim.y * cz)`.
   - Count particles per cell (`cellCounts[cellIdx]++`).
   - Compute prefix sum into `cellStart[cellIdx]`.
   - Scatter particle indices into `sortedParticleIndices`.
   - When querying neighbors of particle `i`, loop `dx, dy, dz in {-1, 0, +1}` and iterate over `sortedParticleIndices[cellStart[nCell] ... cellStart[nCell] + cellCounts[nCell])`.

With this grid in place, **10,000–25,000+ 3D particles** will easily run in real time at 60 FPS on CPU!

---

## 7. Milestone 5 — Adding a Skybox Environment (`./assets`)

Your repository already contains the six cubemap PNG faces under `./assets/`:
- `assets/px.png` (`+X` / right)
- `assets/nx.png` (`-X` / left)
- `assets/py.png` (`+Y` / top)
- `assets/ny.png` (`-Y` / bottom)
- `assets/pz.png` (`+Z` / front)
- `assets/nz.png` (`-Z` / back)

Adding a skybox gives the scene a full 3D backdrop as you orbit the camera—and later lets you sample realistic sky reflections on the fluid surface.

### 7.1 Add Files & Image Loader (`stb_image.h`)

Create a `Skybox` class and two shaders:

```text
fluidsim/
├── assets/                          (existing: px, nx, py, ny, pz, nz .png)
├── external/
│   └── stb/
│       └── stb_image.h              (new: single-header PNG decoder from nothings/stb)
├── shaders/
│   ├── skybox.vert                  (new)
│   └── skybox.frag                  (new)
└── src/
    └── Skybox.hpp / .cpp            (new: cubemap texture + unit cube VAO/VBO)
```

1. **Get `stb_image.h`:**
   - Download `stb_image.h` from the official `nothings/stb` repository into `external/stb/stb_image.h` (or fetch `nothings/stb` via `FetchContent` in `CMakeLists.txt`), then add `${CMAKE_CURRENT_SOURCE_DIR}/external/stb` to `target_include_directories(fluidsim PRIVATE ...)`.
   - In **exactly one** `.cpp` file (for example, at the top of `src/Skybox.cpp`), define the implementation before including it:

     ```cpp
     #define STB_IMAGE_IMPLEMENTATION
     #include "stb_image.h"
     ```

2. **Update `CMakeLists.txt`:**
   - Add `src/Skybox.cpp` to `add_executable(fluidsim ...)`.
   - Copy `assets/` into the build output folder alongside `shaders/` (and add a fallback compile definition just like `FLUIDSIM_SOURCE_SHADERS_DIR`):

     ```cmake
     target_compile_definitions(fluidsim PRIVATE
         FLUIDSIM_SOURCE_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
     )

     add_custom_command(TARGET fluidsim POST_BUILD
         COMMAND ${CMAKE_COMMAND} -E copy_directory
             ${CMAKE_CURRENT_SOURCE_DIR}/assets
             $<TARGET_FILE_DIR:fluidsim>/assets
         COMMENT "Copying assets to build output directory"
     )
     ```

   - In `src/main.cpp`, mirror `resolveShaderPath` with a `resolveAssetPath(filename)` helper checking `"assets"` first and `FLUIDSIM_SOURCE_ASSETS_DIR` second.

### 7.2 Loading the Cubemap Texture (`Skybox.cpp`)

In OpenGL, a cubemap is a single texture object (`GL_TEXTURE_CUBE_MAP`) whose 6 faces are uploaded to `GL_TEXTURE_CUBE_MAP_POSITIVE_X + i` in the exact order `+X, -X, +Y, -Y, +Z, -Z`:

```cpp
bool Skybox::load(const std::string& assetsDir)
{
    const std::array<std::string, 6> faceFiles = {
        "px.png", // GL_TEXTURE_CUBE_MAP_POSITIVE_X (Right)
        "nx.png", // GL_TEXTURE_CUBE_MAP_NEGATIVE_X (Left)
        "py.png", // GL_TEXTURE_CUBE_MAP_POSITIVE_Y (Top)
        "ny.png", // GL_TEXTURE_CUBE_MAP_NEGATIVE_Y (Bottom)
        "pz.png", // GL_TEXTURE_CUBE_MAP_POSITIVE_Z (Front)
        "nz.png"  // GL_TEXTURE_CUBE_MAP_NEGATIVE_Z (Back)
    };

    glGenTextures(1, &cubemapTex_);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTex_);

    // Cubemap faces use top-left origin in OpenGL; do NOT flip vertically
    stbi_set_flip_vertically_on_load(false);

    for (unsigned int i = 0; i < 6; ++i)
    {
        const std::string path = (std::filesystem::path(assetsDir) / faceFiles[i]).string();
        int width = 0, height = 0, channels = 0;
        // Request 4 channels (RGBA) so pixel rows are always 4-byte aligned
        unsigned char* data = stbi_load(path.c_str(), &width, &height, &channels, 4);
        if (!data)
        {
            std::cerr << "[Skybox] Failed to load cubemap face: " << path << '\n';
            glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
            return false;
        }

        glTexImage2D(
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
            0,
            GL_RGBA8,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            data
        );
        stbi_image_free(data);
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    return true;
}
```

*(Tip: Call `glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);` once during OpenGL initialization in `src/main.cpp` so linear filtering blends smoothly across the 12 cube edges instead of leaving faint seam lines.)*

### 7.3 Unit Cube VAO & VBO

Set up a simple 36-vertex cube spanning `[-1, 1]^3` inside `Skybox::setupMesh()` (no EBO needed):

```cpp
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
```

Upload to a `VAO`/`VBO` with `glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr)` and draw 36 vertices with `glDrawArrays(GL_TRIANGLES, 0, 36)`.

### 7.4 Skybox Shaders (`shaders/skybox.vert` & `shaders/skybox.frag`)

In `skybox.vert`, output `pos.xyww` so after perspective division `z / w = 1.0` — placing the skybox at the far plane behind all scene geometry:

```glsl
#version 330 core

layout (location = 0) in vec3 aPos;

uniform mat4 uView;
uniform mat4 uProjection;

out vec3 vTexDir;

void main()
{
    vTexDir = aPos;
    vec4 pos = uProjection * uView * vec4(aPos, 1.0);
    gl_Position = pos.xyww;
}
```

In `skybox.frag`, sample the `samplerCube` directly using the 3D direction vector:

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

### 7.5 Rendering Order & Removing Camera Translation

Render the skybox **last** in your frame (after `boxRenderer.render(...)` and your `particleRenderer.render(...)`, before any transparent glass box walls if you add them later). Two crucial details:

1. **Strip translation from `view`:** Convert `view` to `mat3` and back to `mat4` (`glm::mat4 skyView = glm::mat4(glm::mat3(view));`) so orbiting rotates the sky, while zooming or panning never moves you closer to a skybox wall.
2. **Use `GL_LEQUAL` depth testing:** Because `gl_Position.z` equals `1.0` after perspective divide, `GL_LESS` (OpenGL's default) would reject every skybox pixel against the cleared depth buffer (`1.0`).

```cpp
void Skybox::render(const Shader& shader, const glm::mat4& view, const glm::mat4& projection) const
{
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);

    shader.use();
    // Keep only camera rotation, remove translation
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

### 7.6 Bonus: Reflecting the Skybox on Your Fluid

Once `cubemapTex_` is loaded, you can bind the exact same cubemap texture on texture unit `1` during `ParticleRenderer::render(...)` and blend a subtle Fresnel sky reflection into `shaders/particle.frag`:

```glsl
// In particle.frag (with normal and view-space position, or world-space inverse view)
vec3 viewDir = normalize(-vViewPos);
vec3 reflView = reflect(-viewDir, normal);
// Transform reflection vector back to world space using mat3(uInvView)
vec3 reflWorld = mat3(uInvView) * reflView;
vec3 skyColor = texture(uSkybox, reflWorld).rgb;

float fresnel = pow(1.0 - max(dot(normal, viewDir), 0.0), 3.0);
color = mix(color, skyColor, 0.45 * fresnel);
```

---

## 8. Milestone 6 — Polish & Next Steps

Once the core SPH simulation and skybox are running smoothly inside the orbitable box, here are rewarding upgrades to tackle next:

1. **Interactive Controls in `main.cpp`:**
   - `Space`: Pause / resume simulation.
   - `Backspace`: Reset particles to initial dam-break state.
   - `G` or arrow keys: Tilt gravity vector so you can slosh water around the box.
2. **Translucent Glass Box Walls:**
   - Add 6 semi-transparent quads to `BoxRenderer` (rendered *after* opaque particles and the skybox, with `glDepthMask(GL_FALSE)` and `GL_BLEND` enabled) so the box reads as a glass tank.
3. **Better Incompressibility (PBF / WCSPH):**
   - Upgrade from standard SPH to **Position Based Fluids (PBF)** (Macklin & Müller 2013) — PBF lets you take larger `1/60s` timesteps without pressure explosions.
4. **Fluid Surface Rendering (Advanced):**
   - **Screen-Space Fluid Rendering (SSFR):** Render particle depths to an FBO, apply bilateral Gaussian blur in screen space to smooth spheres into a continuous sheet, reconstruct normals, and shade with Fresnel reflection (sampling `uSkybox`) + refraction.
   - **Marching Cubes:** Sample density onto a 3D voxel grid and extract an actual triangle mesh.

---

## 9. Troubleshooting Checklist

| Symptom | Likely Cause | Fix |
| :--- | :--- | :--- |
| Particles explode immediately on frame 1 | `dt` too large, `stiffness` too high, or 2D kernel constants used | Clamp `dt`, use `fixedDt = 1/120`, double-check 3D `poly6` / `spiky` constants. |
| Particles collapse into a tight ball | Using `poly6` gradient instead of `spiky` gradient, or negative pressure not clamped | Switch pressure gradient to `spiky` and clamp `pressure = max(0, ...)`. |
| Fluid feels like compressible smoke | `stiffness` too low for `restDensity` | Increase `stiffness`, reduce `fixedDt`, or use Tait EOS. |
| Particles fall through the floor | Missing wall clamp or `particleRadius` = 0 | Clamp position to `[minBounds + r, maxBounds - r]` after integrating position. |
| Frame rate drops when window is moved | Accumulated `deltaTime` spikes | Always cap frame `deltaTime` (e.g. `std::min(deltaTime, 0.05f)`). |
| Skybox does not appear at all | `glDepthFunc(GL_LEQUAL)` not set, or `pos.xyww` missing | Draw skybox with `glDepthFunc(GL_LEQUAL)` and `gl_Position = pos.xyww;`. |
| Skybox faces look upside down or seams are visible | `stbi_set_flip_vertically_on_load(true)` left on, or seam filtering off | Set `stbi_set_flip_vertically_on_load(false)`, use `GL_CLAMP_TO_EDGE`, and call `glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS)`. |
