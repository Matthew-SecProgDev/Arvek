# Arvek

**Arvek** is an early-stage, open-source game engine written in **C++17**, with a **Vulkan** rendering backend. It is being built incrementally, with an emphasis on clear subsystem boundaries, explicit resource ownership, testability, and performance-conscious design.

The long-term goal is a general-purpose engine for creating games, particularly fast-paced 3D experiences. Arvek is **under active development** and is not yet ready for building complete games.

## Public repository and development status

Arvek is being rebuilt incrementally from an earlier private engine implementation. Rather than publishing the old code as-is, I am refactoring and migrating its subsystems into this public repository, improving their design and adding tests along the way.

**The capabilities listed below describe the current public implementation.** Other systems from the earlier private implementation including ECS, game-facing rendering APIs, and mesh/material resource handling are being reconsidered and migrated incrementally.

## Current capabilities

### Core and application lifecycle

- Engine initialization and shutdown with explicit lifecycle checks and execution-state handling.
- Logging and debug assertions.
- Service registration and lookup, with distinct provider and registrar responsibilities.
- Engine-owned and game-owned service lifetimes, plus internal non-owning registration for engine-owned services such as `Input`.
- GLFW-based window management and event handling.
- An `Application` abstraction with a required `onStart()` callback and an optional `onShutdown()` callback.
- `ApplicationStartupContext` for controlled service registration and lookup during application startup.
- An engine-controlled event/rendering loop, with graceful exit requests and application lifecycle cleanup.
- `arvek::runApplication<TApp>()` as a high-level entry point that creates and runs the engine, handles top-level exceptions, and returns a process exit code.

### Time

- Internal `Timer` utility for elapsed-time measurement.
- Internal `GameTime` for frame delta, accumulated time, unscaled time, time scaling, and frame counting.
- Frame timing advanced by the engine's application loop.
- Public `FrameTime` data structure for passing frame timing to future scene updates, with time values expressed in **seconds**.
- Fixed-step simulation and accumulator-driven updates are **not implemented yet**.

### Input

- GLFW keyboard and mouse event callbacks integrated into the window backend.
- Keyboard and mouse state tracking for held, pressed, and released states, with pending-event publication at frame boundaries.
- Mouse cursor position, cursor movement delta, and scroll delta tracking.
- Arvek-defined `Key` and `MouseButton` identifiers with explicit GLFW translation; the initial supported key/button set is intentionally limited.
- A public, read-only `Input` facade supporting keyboard, mouse-button, cursor, and scroll queries without exposing GLFW to game code.
- An engine-owned `Input` instance accessible through `ServiceProvider` during application startup.

### Scene foundation (in progress)

- Public `Scene` lifecycle contract: `onStart(SceneContext&)`, `onUpdate(const FrameTime&)`, and optional `onShutdown()`.
- `SceneContext` for retrieving services without exposing the engine directly.
- An internal `SceneManager` that owns one active scene and manages its startup, update, and shutdown, with tests for lifecycle and failure paths.
- **Not yet integrated into the engine application loop.** Applications cannot yet submit an initial scene through `ApplicationStartupContext`; that is the next development step.
- Scene transitions, ECS, and gameplay system scheduling are **not implemented yet**.

### Rendering

- Vulkan instance, surface, physical-device selection, and logical-device setup.
- Swapchain creation and recreation, with image views.
- Render passes and framebuffers.
- Command pools, command buffers, fences, and semaphores.
- SPIR-V shader modules, pipeline layouts, and graphics pipelines.
- A `VulkanRenderer` owned by the engine, with a default clear-only rendering configuration.
- Manual examples/tests for clearing a window, presenting frames, rendering a triangle, and handling resize scenarios.

### Testing

- Automated tests using CTest, including engine/application lifecycle, services, time, keyboard and mouse state, input-code translation, public API contracts, scene interfaces, scene-manager lifecycle, window-related behavior, and Vulkan subsystems.
- Deterministic state tests for input event publication, held states, short press/release transitions, cursor movement, and scrolling.
- Service tests covering owned and borrowed registrations, lookup, duplicate rejection, and lifetime behavior.
- Separate window test fixtures so low-level Vulkan tests do not initialize a competing engine-owned renderer.
- Manual graphics and input integration checks for behavior requiring a window or visual inspection.

## Technology stack

| Area | Technology |
| --- | --- |
| Language | C++17 |
| Build system | CMake |
| Primary development platform | Windows / Visual Studio 2022 / MSVC |
| Graphics API | Vulkan |
| Windowing and input backend | GLFW |
| Logging and formatting | {fmt} |
| Testing | CTest |
| Shader compilation | Vulkan SDK tools (`glslc`) |

Dependency discovery and installation are governed by the repository's CMake configuration. The project is currently developed and tested primarily on Windows; other platforms should not be considered supported without verification.

## Getting started

### Prerequisites

Install:

1. **Visual Studio 2022** with C++ desktop development tools.
2. **CMake** and a supported build tool (for example, Ninja).
3. **Vulkan SDK**, including a compatible Vulkan driver and shader compilation tools.
4. The project dependencies required by its CMake configuration, including **GLFW** and **{fmt}**.

### Configure and build

From the repository root, using a **Developer PowerShell for VS 2022** terminal:

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

If your local setup requires a specific generator or dependency paths, supply them to CMake during configuration.

### Run tests

```powershell
ctest --test-dir build -C Debug --output-on-failure
```

To validate Release as well:

```powershell
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

**Note:** Some graphics and input tests require manual execution and are not necessarily covered by ordinary CTest runs. Check the targets defined in `tests/CMakeLists.txt` and run relevant manual executables separately. Successful automated tests do not establish that all rendering and platform-event scenarios have been verified.

## Application API

For ordinary game applications, use the high-level runtime entry point. Game code does not need to construct or shut down `Engine` directly:

```cpp
#include <arvek/core/application.h>
#include <arvek/core/application_runtime.h>
#include <arvek/core/application_startup_context.h>

class MyGame final : public arvek::Application
{
public:
    void onStart(arvek::ApplicationStartupContext& context) override
    {
        // Register game services and configure startup here.
        (void)context;
    }

    // onShutdown() is optional; use RAII for resource ownership.
};

int main()
{
    return arvek::runApplication<MyGame>();
}
```

`runApplication<TApp>()` manages engine creation, initialization, application execution, shutdown, and top-level exception reporting. The engine runs a continuous event/rendering loop until the window closes or an exit is requested. The default engine renderer clears/presents frames; the example is **not yet a complete game**.

### Accessing input at startup

The engine provides an `Input` service through the existing service provider:

```cpp
#include <arvek/core/application_startup_context.h>
#include <arvek/core/service_provider.h>
#include <arvek/input/input.h>

void MyGame::onStart(arvek::ApplicationStartupContext& context)
{
    const auto& input = context.serviceProvider().require<arvek::Input>();

    // Read-only queries are available; onStart executes before
    // normal per-frame input processing begins.
    const bool spaceDown = input.isKeyDown(arvek::Key::Space);
    (void)spaceDown;
}
```

`Input` is owned by the engine. A reference obtained from the service provider is **non-owning** and must not be used after the application's engine lifetime ends.

## Architecture direction

Arvek is being designed around distinct responsibilities:

- **Runtime entry point:** manages engine construction, execution, cleanup, and top-level error reporting.
- **Engine:** owns the core runtime, renderer, window, and input facade; controls subsystem lifetimes and coordinates the event/rendering loop.
- **Application:** configures the game during startup; shutdown customization is optional. Gameplay updates are intended to run in scenes and systems, not in `Application::onUpdate()`.
- **Service infrastructure:** separates service registration from retrieval and distinguishes owned services from narrowly controlled non-owning engine-service references.
- **Time layer:** internal `GameTime` maintains authoritative timing state; public `FrameTime` conveys a snapshot to gameplay code.
- **Input layer:** GLFW callbacks update internal keyboard/mouse state; game-facing `Input` offers read-only typed queries through a service.
- **Window layer:** abstracts platform/window operations from higher-level engine code.
- **Scene layer:** `Scene` and `SceneContext` define the initial gameplay lifecycle contract; the internal `SceneManager` currently manages one scene independently of the engine loop.
- **VulkanRenderer:** owns low-level Vulkan rendering resources and GPU frame execution.
- **Future ECS and system layers:** will manage entities, components, and game logic under engine-controlled scene execution.

## Roadmap

This is a development direction, **not a release schedule**.

- [x] Core utilities, service infrastructure, and engine lifecycle.
- [x] Windowing and foundational Vulkan resource management.
- [x] Vulkan triangle rendering and renderer ownership in `Engine`.
- [x] Isolated Vulkan tests using independent window fixtures.
- [x] Basic `Application` / `ApplicationStartupContext` integration.
- [x] Engine-controlled application/rendering loop and exit handling.
- [x] Application execution-state handling and expanded lifecycle tests.
- [x] High-level `runApplication<TApp>()` runtime entry point.
- [x] Refine `Application` lifecycle (`onStart()` required; `onShutdown()` optional).
- [x] Add internal timing (`Timer`, `GameTime`) and a public `FrameTime` snapshot.
- [x] Implement keyboard and mouse input tracking, GLFW translation, read-only `Input`, and engine-service access.
- [x] Define `Scene` and `SceneContext` interfaces.
- [x] Implement a minimal, independently tested, single-active-scene `SceneManager`.
- [ ] Allow applications to submit an initial scene during startup.
- [ ] Integrate scene startup, frame updates, and shutdown into the engine loop.
- [ ] Add scene transitions and progressively introduce ECS and gameplay system execution.
- [ ] Add fixed-timestep simulation when there is a concrete gameplay/physics consumer.
- [ ] Harden Vulkan synchronization, presentation, resize, and resource lifetimes.
- [ ] Add a game-facing renderer API and mesh/material/texture submission.
- [ ] Expand toward gameplay tooling and a broader game engine feature set.

## Project layout

```text
Arvek/
├── engine/
│   ├── include/arvek/
│   │   ├── core/               # Public application and timing APIs
│   │   ├── input/              # Public input identifiers and read-only facade
│   │   └── scene/              # Public scene and scene-context contracts
│   └── src/
│       ├── core/               # Engine, services, time, input, scene manager
│       └── rendering/          # Vulkan implementation
├── tests/                      # Automated and manual tests
└── sandbox/                    # Development sandbox
```

## License

Arvek is intended to be distributed under the **Apache License 2.0**. See the repository's `LICENSE` file for the authoritative license terms.
