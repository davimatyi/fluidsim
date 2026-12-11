# fluidsim

3D OpenGL 3.3 Core visualization base for a fluid simulation inside an orbitable 3D bounding box.

## Tech Stack
- **Language:** C++17
- **Build System:** CMake + Ninja / MSVC (Visual Studio 2019 Build Tools)
- **Windowing & Input:** GLFW 3.4 (fetched automatically via CMake `FetchContent`)
- **OpenGL Loader:** GLAD (OpenGL 3.3 Core, generated in `external/glad`)
- **Math:** GLM 1.0.1 (fetched automatically via CMake `FetchContent`)

## Building & Running

Using the included PowerShell scripts (automatically locates Visual Studio Build Tools CMake & Ninja):

```powershell
.\build.ps1
.\run.ps1
```

Or manually with CMake (from a Developer Command Prompt / Ninja or Visual Studio generator):

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\fluidsim.exe
```

## Camera Controls
- **Left-click + drag:** Orbit camera around the box
- **Right-click / Middle-click + drag:** Pan camera target
- **Mouse wheel:** Zoom in / out
- **`R`:** Reset camera to default view
- **`ESC`:** Close application

## Implementing the Fluid Simulation
See [FLUID_SIMULATION_GUIDE.md](FLUID_SIMULATION_GUIDE.md) for a step-by-step guide to building a 3D SPH fluid simulation on top of this pipeline.
