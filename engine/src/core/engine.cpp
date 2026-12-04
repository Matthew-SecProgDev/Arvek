#include <arvek/core/engine.h>

#include <arvek/core/logger.h>
#include <arvek/core/window.h>
#include "service_registry.h"
#include "glfw_runtime.h"
#include "window_config.h"
#include "../rendering/vulkan_renderer.h"
#include "window_factory.h"
#include <arvek/core/application.h>
#include <arvek/core/application_startup_context.h>
#include <arvek/core/service_registrar.h>
#include <arvek/core/service_provider.h>
#include "game_time.h"
#include <arvek/input/input.h>
#include <arvek/core/frame_time.h>
#include "scene_manager.h"
#include "../rendering/render_submission_queue.h"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <chrono>
#include <exception>
#include <utility>

namespace arvek
{
    Engine::Engine() = default;

    Engine::~Engine()
    {
        shutdown();
    }

    void Engine::initialize()
    {
        if(state_ != State::Constructed)
        {
            throw std::logic_error(
                "Engine cannot be initialized more than once!"
            );
        }

        auto registry = std::make_unique<ServiceRegistry>();
        auto runtime = std::make_unique<GlfwRuntime>();

        WindowConfig config;
        config.width = 1024;
        config.height = 768;
        config.title = "Arvek Engine";

        auto window = WindowFactory::create(config);
        auto input = std::unique_ptr<Input>(new Input(*window));
        auto renderer = std::make_unique<VulkanRenderer>(*window);

        registry->addEngineServiceReference(*input);

        serviceRegistry_ = std::move(registry);
        glfwRuntime_ = std::move(runtime);
        window_ = std::move(window);
        input_ = std::move(input);
        renderer_ = std::move(renderer);

        state_ = State::Initialized;

        ARV_LOG_INFO("Arvek Engine initialized successfully.");
    }

    void Engine::requestExit() noexcept
    {
        if (state_ == State::Running)
        {
            exitRequested_ = true;
        }
    }

    void Engine::shutdown()
    {
        if (state_ == State::Shutdown)
        {
            return;
        }

        // Destroying engine resources while the frame loop
        // is executing would invalidate active references.
        if (state_ == State::Running)
        {
            throw std::logic_error(
                "Cannot shut down Engine while it is running! "
                "Use requestExit() instead."
            );
        }

        serviceRegistry_.reset();

        renderer_.reset();
        input_.reset();
        window_.reset();
        glfwRuntime_.reset();

        exitRequested_ = false;
        state_ = State::Shutdown;

        ARV_LOG_INFO("Arvek Engine shutdown complete.");
    }

    Window& Engine::window()
    {
        if ((state_ != State::Initialized &&
            state_ != State::Running) ||
            !window_)
        {
            throw std::logic_error("Engine window is not available!");
        }

        return *window_;
    }

    void Engine::runApplication(Application& app)
    {
        if (state_ != State::Initialized ||
            !serviceRegistry_ ||
            !window_ ||
            !renderer_)
        {
            throw std::logic_error(
                "Engine is not ready to run an application!"
            );
        }

        // Enter the running state before onStart(), so a
        // startup callback can request an immediate exit.
        state_ = State::Running;
        exitRequested_ = false;

        auto provider = serviceRegistry_->provider();
        auto registrar = serviceRegistry_->gameRegistrar();

        ApplicationStartupContext context(
            provider,
            registrar
        );

        try
        {
            app.onStart(context);
        }
        catch (...)
        {
            // Destroy any submitted scene before releasing the game services it might depend on.
            context.takeInitialScene().reset();

            serviceRegistry_->clearGameServices();

            exitRequested_ = false;
            state_ = State::Initialized;

            throw;
        }

        SceneManager sceneManager(provider);

        // This queue belongs to the runApplication(), not to an individual scene
        RenderSubmissionQueue renderQueue;

        // Preserve the first failure, even if shutdown
        // subsequently throws another exception.
        std::exception_ptr failure;

        try
        {
            // Transfer the initial scene to SceneManager.
            auto initialScene = context.takeInitialScene();

            if (initialScene)
            {
                sceneManager.start(std::move(initialScene));
            }

            // Process a startup-requested transition only if the application is continuing.
            if (!exitRequested_ && !window_->shouldClose())
            {
                sceneManager.processPendingSceneChange();
            }

            using Clock = std::chrono::steady_clock;

            // Create the timing state for this execution session.
            GameTime gameTime;
            gameTime.reset();

            // Start measuring immediately before the main loop.
            auto previousFrameTime = Clock::now();

            while (!exitRequested_ && !window_->shouldClose())
            {
                window_->pollEvents();

                // Measure elapsed real time.
                const auto currentFrameTime = Clock::now();

                const double realDeltaSeconds = std::chrono::duration<double>(
                    currentFrameTime - previousFrameTime
                ).count();

                previousFrameTime = currentFrameTime;

                // Update the engine's authoritative timing state for this execution session.
                gameTime.advance(realDeltaSeconds);

                const FrameTime frameTime{
                    gameTime.deltaTime(),
                    gameTime.unscaledDeltaTime(),
                    gameTime.totalTime(),
                    gameTime.unscaledTotalTime(),
                    gameTime.frameCount()
                };

                // The engine controls scene updates.
                sceneManager.update(frameTime);

                // An application exit takes priority over a pending scene transition.
                if (exitRequested_ || window_->shouldClose())
                {
                    break;
                }

                // Process the pending transition only if the application is continuing.
                sceneManager.processPendingSceneChange();

                // A transition's onStart() may also request an exit.
                if (exitRequested_ || window_->shouldClose())
                {
                    break;
                }

                // Begin collecting this frame's rendering commands.
                auto renderContext = renderQueue.beginFrame();

                try
                {
                    sceneManager.render(renderContext);
                }
                catch (...)
                {
                    // Close the submission phase even if onRender() throws.
                    // Discard its incomplete commands.
                    renderQueue.endFrame();
                    renderQueue.clear();

                    throw;
                }

                // The scene must not submit more commands after this.
                renderQueue.endFrame();

                // Preserve the existing renderer behavior.
                const bool frameRendered = renderer_->drawFrame();

                // Discard submissions from this frame.
                renderQueue.clear();

                if (!frameRendered)
                {
                    requestExit();
                }
            }
        }
        catch (...)
        {
            failure = std::current_exception();
        }

        // Stop the scene while game and engine services are still available.
        try
        {
            sceneManager.stop();
        }
        catch (...)
        {
            if (!failure)
            {
                failure = std::current_exception();
            }
        }

        // The application shuts down after its scene.
        try
        {
            app.onShutdown();
        }
        catch (...)
        {
            if (!failure)
            {
                failure = std::current_exception();
            }
        }

        // Game-owned services must outlive onShutdown().
        // Engine-owned services remain registered.
        serviceRegistry_->clearGameServices();

        exitRequested_ = false;
        state_ = State::Initialized;

        if (failure)
        {
            std::rethrow_exception(failure);
        }
    }
}
