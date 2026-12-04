#include <arvek/core/engine.h>
#include <arvek/core/window.h>
#include <arvek/core/application.h>
#include <arvek/core/application_startup_context.h>
#include <arvek/core/service_registrar.h>
#include <arvek/core/service_provider.h>
#include <arvek/scene/scene.h>
#include <arvek/scene/scene_context.h>
#include <arvek/core/frame_time.h>
#include <arvek/rendering/render_context.h>

#include <stdexcept>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <cstdint>
#include <vector>
#include <string>

namespace
{
    void check(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    struct TestGameService
    {
        static int destructionCount;

        ~TestGameService()
        {
            ++destructionCount;
        }
    };

    int TestGameService::destructionCount{ 0 };

    struct TestEnvironment
    {
        static arvek::Engine* engine;
        static int startCount;
        static int shutdownCount;
        static bool serviceAvailableDuringShutdown;

        static void reset(arvek::Engine& value)
        {
            engine = &value;
            startCount = 0;
            shutdownCount = 0;
            serviceAvailableDuringShutdown = false;
        }
    };

    arvek::Engine* TestEnvironment::engine{ nullptr };
    int TestEnvironment::startCount{ 0 };
    int TestEnvironment::shutdownCount{ 0 };
    bool TestEnvironment::serviceAvailableDuringShutdown{ false };

    class ExitOnStartGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            ++TestEnvironment::startCount;

            // Test-only access to Engine.
            // Production Application does not receive Engine.
            TestEnvironment::engine->requestExit();
        }

        void onShutdown() override
        {
            ++TestEnvironment::shutdownCount;
        }
    };

    class RegisterServiceGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            context.serviceRegistrar().addGameService(
                std::make_unique<TestGameService>()
            );

            ++TestEnvironment::startCount;
            TestEnvironment::engine->requestExit();
        }

        void onShutdown() override
        {
            ++TestEnvironment::shutdownCount;
        }
    };

    class ThrowOnStartGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            ++TestEnvironment::startCount;

            throw std::runtime_error("Expected startup failure!");
        }

        void onShutdown() override
        {
            ++TestEnvironment::shutdownCount;
        }
    };

    class ThrowOnShutdownGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            ++TestEnvironment::startCount;
            TestEnvironment::engine->requestExit();
        }

        void onShutdown() override
        {
            ++TestEnvironment::shutdownCount;

            throw std::runtime_error("Expected shutdown failure!");
        }
    };

    class RecursiveRunGame final : public arvek::Application
    {
    public:
        static bool recursiveRunRejected;

        void onStart(arvek::ApplicationStartupContext& context) override
        {
            ++TestEnvironment::startCount;

            try
            {
                TestEnvironment::engine->run<ExitOnStartGame>();
            }
            catch (const std::logic_error&)
            {
                recursiveRunRejected = true;
            }

            TestEnvironment::engine->requestExit();
        }

        void onShutdown() override
        {
            ++TestEnvironment::shutdownCount;
        }
    };

    bool RecursiveRunGame::recursiveRunRejected{ false };

    class ShutdownDuringRunGame final : public arvek::Application
    {
    public:
        static bool shutdownRejected;

        void onStart(arvek::ApplicationStartupContext& context) override
        {
            ++TestEnvironment::startCount;

            try
            {
                TestEnvironment::engine->shutdown();
            }
            catch (const std::logic_error&)
            {
                shutdownRejected = true;
            }

            TestEnvironment::engine->requestExit();
        }

        void onShutdown() override
        {
            ++TestEnvironment::shutdownCount;
        }
    };

    bool ShutdownDuringRunGame::shutdownRejected{ false };

    class ApplicationWithoutShutdown final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            // The test harness requests exit so that the rendering loop does not block.
            TestEnvironment::engine->requestExit();
        }

        // No onShutdown() override.
    };

    struct SceneLifecycleProbe
    {
        enum class Failure
        {
            Startup,
            Update,
            Shutdown
        };

        static inline Failure failure = Failure::Startup;

        static inline int starts = 0;
        static inline int updates = 0;
        static inline int shutdowns = 0;
        static inline int destructions = 0;
        static inline int applicationShutdowns = 0;

        static inline bool receivedFrameTime = false;

        static void reset(Failure mode)
        {
            failure = mode;
            starts = 0;
            updates = 0;
            shutdowns = 0;
            destructions = 0;
            applicationShutdowns = 0;
            receivedFrameTime = false;
        }
    };

    class LifecycleTestScene final : public arvek::Scene
    {
    public:
        ~LifecycleTestScene() override
        {
            ++SceneLifecycleProbe::destructions;
        }

        void onStart(arvek::SceneContext&) override
        {
            ++SceneLifecycleProbe::starts;

            if (SceneLifecycleProbe::failure == SceneLifecycleProbe::Failure::Startup)
            {
                throw std::runtime_error("Scene startup failure!");
            }
        }

        void onUpdate(const arvek::FrameTime& time) override
        {
            ++SceneLifecycleProbe::updates;

            SceneLifecycleProbe::receivedFrameTime = time.frameIndex > 0 && time.deltaTime >= 0.0;

            if (SceneLifecycleProbe::failure == SceneLifecycleProbe::Failure::Update)
            {
                throw std::runtime_error("Scene update failure!");
            }

            // End the test without relying on user input.
            TestEnvironment::engine->requestExit();
        }

        void onShutdown() override
        {
            ++SceneLifecycleProbe::shutdowns;

            if (SceneLifecycleProbe::failure == SceneLifecycleProbe::Failure::Shutdown)
            {
                throw std::runtime_error("Scene shutdown failure!");
            }
        }
    };

    class SceneLifecycleTestGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            context.setInitialScene(std::make_unique<LifecycleTestScene>());
        }

        void onShutdown() override
        {
            ++SceneLifecycleProbe::applicationShutdowns;
        }
    };

    struct TransitionProbe
    {
        enum class Mode
        {
            DuringUpdate,
            DuringStartup,
            ExitPriority,
            IncomingStartupFailure,
            OutgoingShutdownFailure,
            StartupExitPriority
        };

        static inline Mode mode = Mode::DuringUpdate;
        static inline std::vector<int> events{};

        static void reset(Mode newMode)
        {
            mode = newMode;
            events.clear();
        }
    };

    class IncomingTransitionScene final : public arvek::Scene
    {
    public:
        ~IncomingTransitionScene() override
        {
            TransitionProbe::events.push_back(24);
        }

        void onStart(arvek::SceneContext&) override
        {
            TransitionProbe::events.push_back(21);
            if (TransitionProbe::mode == TransitionProbe::Mode::IncomingStartupFailure)
            {
                throw std::runtime_error("Expected incoming transition startup failure!");
            }
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            TransitionProbe::events.push_back(22);
            TestEnvironment::engine->requestExit();
        }

        void onShutdown() override
        {
            TransitionProbe::events.push_back(23);
        }
    };

    class OutgoingTransitionScene final : public arvek::Scene
    {
    public:
        ~OutgoingTransitionScene() override
        {
            TransitionProbe::events.push_back(14);
        }

        void onStart(arvek::SceneContext& context) override
        {
            context_ = &context;
            TransitionProbe::events.push_back(11);

            if (TransitionProbe::mode == TransitionProbe::Mode::DuringStartup ||
                TransitionProbe::mode == TransitionProbe::Mode::StartupExitPriority)
            {
                context_->requestSceneChange(
                    std::make_unique<IncomingTransitionScene>()
                );

                if (TransitionProbe::mode == TransitionProbe::Mode::StartupExitPriority)
                {
                    TestEnvironment::engine->requestExit();
                }
            }
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            TransitionProbe::events.push_back(12);
            context_->requestSceneChange(std::make_unique<IncomingTransitionScene>());

            if (TransitionProbe::mode == TransitionProbe::Mode::ExitPriority)
            {
                TestEnvironment::engine->requestExit();
            }
        }

        void onShutdown() override
        {
            TransitionProbe::events.push_back(13);
            if (TransitionProbe::mode == TransitionProbe::Mode::OutgoingShutdownFailure)
            {
                throw std::runtime_error("Expected outgoing transition shutdown failure!");
            }
        }

    private:
        arvek::SceneContext* context_{ nullptr };  // Borrowed from SceneManager.
    };

    class TransitionLifecycleGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            context.setInitialScene(std::make_unique<OutgoingTransitionScene>());
        }

        void onShutdown() override
        {
            TransitionProbe::events.push_back(30);
        }
    };

    struct RenderingProbe
    {
        static inline int starts = 0;
        static inline int updates = 0;
        static inline int renders = 0;
        static inline int shutdowns = 0;
        static inline int destructions = 0;
        static inline int applicationShutdowns = 0;

        static inline bool throwOnRender = false;

        static void reset(bool shouldThrow = false)
        {
            starts = 0;
            updates = 0;
            renders = 0;
            shutdowns = 0;
            destructions = 0;
            applicationShutdowns = 0;
            throwOnRender = shouldThrow;
        }
    };

    class EngineRenderingTestScene final : public arvek::Scene
    {
    public:
        ~EngineRenderingTestScene() override
        {
            ++RenderingProbe::destructions;
        }

        void onStart(arvek::SceneContext&) override
        {
            ++RenderingProbe::starts;
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            ++RenderingProbe::updates;

            // Allow one frame to render, then exit during the second update.
            if (RenderingProbe::updates == 2)
            {
                TestEnvironment::engine->requestExit();
            }
        }

        void onRender(arvek::RenderContext& context) override
        {
            ++RenderingProbe::renders;

            if (RenderingProbe::throwOnRender)
            {
                throw std::runtime_error("Expected scene render failure!");
            }

            arvek::ColoredQuadCommand quad{};
            quad.x = 10.0f;
            quad.y = 20.0f;
            quad.width = 32.0f;
            quad.height = 32.0f;

            context.drawQuad(quad);
        }

        void onShutdown() override
        {
            ++RenderingProbe::shutdowns;
        }
    };

    class EngineRenderingTestGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            context.setInitialScene(
                std::make_unique<EngineRenderingTestScene>()
            );
        }

        void onShutdown() override
        {
            ++RenderingProbe::applicationShutdowns;
        }
    };
}

int main()
{
    using namespace arvek;

    try
    {
        // 1. Running before initialization must fail.
        Engine uninitializedEngine;

        bool runBeforeInitializationRejected{ false };

        try
        {
            uninitializedEngine.run<ExitOnStartGame>();
        }
        catch (const std::logic_error&)
        {
            runBeforeInitializationRejected = true;
        }

        check(
            runBeforeInitializationRejected,
            "Run before initialization was not rejected!"
        );

        // Shutdown before initialization is safe.
        uninitializedEngine.shutdown();
        uninitializedEngine.shutdown();

        // 2. Initialize the main engine.
        Engine engine;
        engine.initialize();

        auto& window = engine.window();
        const auto extent = window.framebufferExtent();

        check(
            extent.width > 0 && extent.height > 0,
            "Initialized window has an invalid extent!"
        );

        // 3. Double initialization must fail.
        bool doubleInitializationRejected{ false };

        try
        {
            engine.initialize();
        }
        catch (const std::logic_error&)
        {
            doubleInitializationRejected = true;
        }

        check(
            doubleInitializationRejected,
            "Double initialization was not rejected!"
        );

        // 4. Normal application startup and shutdown.
        TestEnvironment::reset(engine);
        engine.run<ExitOnStartGame>();

        check(
            TestEnvironment::startCount == 1,
            "onStart() was not called exactly once!"
        );

        check(
            TestEnvironment::shutdownCount == 1,
            "onShutdown() was not called exactly once!"
        );

        // 5. A second sequential run must succeed.
        TestEnvironment::reset(engine);
        engine.run<ExitOnStartGame>();

        check(
            TestEnvironment::startCount == 1 &&
            TestEnvironment::shutdownCount == 1,
            "Second application run failed!"
        );

        // 6. Game services must be released after run().
        TestEnvironment::reset(engine);
        TestGameService::destructionCount = 0;

        engine.run<RegisterServiceGame>();

        check(
            TestGameService::destructionCount == 1,
            "Game service was not destroyed after run!"
        );

        // Verify a second registration of the same type works.
        engine.run<RegisterServiceGame>();

        check(
            TestGameService::destructionCount == 2,
            "Game service survived between application runs!"
        );

        // 7. A startup exception must propagate.
        TestEnvironment::reset(engine);

        bool startupExceptionCaught{ false };

        try
        {
            engine.run<ThrowOnStartGame>();
        }
        catch (const std::runtime_error&)
        {
            startupExceptionCaught = true;
        }

        check(
            startupExceptionCaught,
            "Startup exception was not propagated!"
        );

        check(
            TestEnvironment::shutdownCount == 0,
            "onShutdown() called after failed startup!"
        );

        // Verify engine state was restored.
        TestEnvironment::reset(engine);
        engine.run<ExitOnStartGame>();

        // 8. A shutdown exception must propagate.
        TestEnvironment::reset(engine);

        bool shutdownExceptionCaught{ false };

        try
        {
            engine.run<ThrowOnShutdownGame>();
        }
        catch (const std::runtime_error&)
        {
            shutdownExceptionCaught = true;
        }

        check(
            shutdownExceptionCaught,
            "Shutdown exception was not propagated!"
        );

        // Verify engine state was restored again.
        TestEnvironment::reset(engine);
        engine.run<ExitOnStartGame>();

        // 9. Recursive execution must be rejected.
        TestEnvironment::reset(engine);
        RecursiveRunGame::recursiveRunRejected = false;

        engine.run<RecursiveRunGame>();

        check(
            RecursiveRunGame::recursiveRunRejected,
            "Recursive Engine::run() was not rejected!"
        );

        // 10. Direct shutdown during execution is rejected.
        TestEnvironment::reset(engine);
        ShutdownDuringRunGame::shutdownRejected = false;

        engine.run<ShutdownDuringRunGame>();

        check(
            ShutdownDuringRunGame::shutdownRejected,
            "Shutdown during active execution was not rejected!"
        );

        // 11. Running app without having to do override its 'onShutdown()' method.
        TestEnvironment::reset(engine);
        engine.run<ApplicationWithoutShutdown>();

        //12. Test scene failures and engine recovery
        {
            const auto verifySceneFailure = [&](SceneLifecycleProbe::Failure failure)
                {
                    using Probe = SceneLifecycleProbe;

                    TestEnvironment::reset(engine);
                    Probe::reset(failure);

                    bool exceptionCaught = false;

                    try
                    {
                        engine.run<SceneLifecycleTestGame>();
                    }
                    catch (const std::runtime_error&)
                    {
                        exceptionCaught = true;
                    }

                    check(
                        exceptionCaught,
                        "Expected scene exception was not propagated."
                    );

                    check(
                        Probe::starts == 1,
                        "Scene must start exactly once."
                    );

                    check(
                        Probe::destructions == 1,
                        "Scene must be destroyed exactly once."
                    );

                    check(
                        Probe::applicationShutdowns == 1,
                        "Application shutdown was not called."
                    );

                    if (failure == Probe::Failure::Startup)
                    {
                        check(
                            Probe::updates == 0,
                            "Failed scene startup reached update."
                        );

                        check(
                            Probe::shutdowns == 0,
                            "Incomplete scene startup invoked shutdown."
                        );
                    }
                    else
                    {
                        check(
                            Probe::updates == 1,
                            "Scene update count is incorrect."
                        );

                        check(
                            Probe::shutdowns == 1,
                            "Scene shutdown count is incorrect."
                        );

                        check(
                            Probe::receivedFrameTime,
                            "Scene did not receive valid frame timing."
                        );
                    }

                    // An exception must not permanently leave Engine in its Running state.
                    TestEnvironment::reset(engine);
                    engine.run<ExitOnStartGame>();

                    check(
                        TestEnvironment::startCount == 1 && TestEnvironment::shutdownCount == 1,
                        "Engine could not run after scene failure."
                    );
                };

            verifySceneFailure(SceneLifecycleProbe::Failure::Startup);

            verifySceneFailure(SceneLifecycleProbe::Failure::Update);

            verifySceneFailure(SceneLifecycleProbe::Failure::Shutdown);
        }

        {
            using Mode = TransitionProbe::Mode;

            const auto verifyTransition = [&](Mode mode,
                const std::vector<int>& expectedEvents,
                const char* expectedError = nullptr)
                {
                    TestEnvironment::reset(engine);
                    TransitionProbe::reset(mode);

                    bool exceptionCaught = false;
                    try
                    {
                        engine.run<TransitionLifecycleGame>();
                    }
                    catch (const std::runtime_error& exception)
                    {
                        if (!expectedError)
                        {
                            throw;
                        }
                        exceptionCaught = std::string(exception.what()) == expectedError;
                    }

                    check(exceptionCaught == (expectedError != nullptr),
                        "Transition exception propagation was incorrect.");
                    check(TransitionProbe::events == expectedEvents,
                        "Engine transition lifecycle events are out of order.");

                    // A failed transition must leave Engine reusable.
                    TestEnvironment::reset(engine);
                    engine.run<ExitOnStartGame>();
                    check(TestEnvironment::startCount == 1 &&
                        TestEnvironment::shutdownCount == 1,
                        "Engine failed to recover after a transition test.");
                };

            verifyTransition(Mode::DuringUpdate,
                { 11, 12, 13, 14, 21, 22, 23, 24, 30 });

            verifyTransition(Mode::DuringStartup,
                { 11, 13, 14, 21, 22, 23, 24, 30 });

            verifyTransition(Mode::StartupExitPriority,
                { 11, 24, 13, 14, 30 });

            // stop() discards the pending scene before shutting down the active one.
            verifyTransition(Mode::ExitPriority,
                { 11, 12, 24, 13, 14, 30 });

            verifyTransition(Mode::IncomingStartupFailure,
                { 11, 12, 13, 14, 21, 24, 30 },
                "Expected incoming transition startup failure!");

            verifyTransition(Mode::OutgoingShutdownFailure,
                { 11, 12, 13, 14, 24, 30 },
                "Expected outgoing transition shutdown failure!");
        }

        // Verify that Engine invokes Scene::onRender().
        {
            TestEnvironment::reset(engine);
            RenderingProbe::reset();

            engine.run<EngineRenderingTestGame>();

            check(RenderingProbe::starts == 1,
                "Rendering test scene did not start."
            );

            check(RenderingProbe::updates == 2,
                "Scene update count was incorrect."
            );

            check(RenderingProbe::renders == 1,
                "Scene rendering callback count was incorrect."
            );

            check(RenderingProbe::shutdowns == 1,
                "Rendering test scene did not shut down."
            );

            check(RenderingProbe::destructions == 1,
                "Rendering test scene was not destroyed."
            );

            check(RenderingProbe::applicationShutdowns == 1,
                "Application shutdown was not called."
            );
        }

        // Verify cleanup when Scene::onRender() throws.
        {
            TestEnvironment::reset(engine);
            RenderingProbe::reset(true);

            bool exceptionCaught = false;

            try
            {
                engine.run<EngineRenderingTestGame>();
            }
            catch (const std::runtime_error& exception)
            {
                exceptionCaught = std::string(exception.what()) ==
                    "Expected scene render failure!";
            }

            check(exceptionCaught,
                "Scene rendering exception was not propagated."
            );

            check(RenderingProbe::starts == 1,
                "Rendering failure scene did not start."
            );

            check(RenderingProbe::updates == 1,
                "Unexpected update count after rendering failure."
            );

            check(RenderingProbe::renders == 1,
                "Rendering failure callback count is incorrect."
            );

            check(RenderingProbe::shutdowns == 1,
                "Scene was not shut down after rendering failure."
            );

            check(RenderingProbe::destructions == 1,
                "Scene was not destroyed after rendering failure."
            );

            check(RenderingProbe::applicationShutdowns == 1,
                "Application shutdown was skipped."
            );

            // Verify that the Engine returned to a reusable state.
            TestEnvironment::reset(engine);
            engine.run<ExitOnStartGame>();

            check(
                TestEnvironment::startCount == 1 &&
                TestEnvironment::shutdownCount == 1,
                "Engine could not recover after rendering failure."
            );
        }

        // 13. Normal engine shutdown.
        engine.shutdown();

        // Repeated shutdown must be safe.
        engine.shutdown();

        // 14. Window access after shutdown fails.
        bool windowAccessRejected{ false };

        try
        {
            (void)engine.window();
        }
        catch (const std::logic_error&)
        {
            windowAccessRejected = true;
        }

        check(
            windowAccessRejected,
            "Window access after shutdown was not rejected!"
        );

        // 15. Running after shutdown fails.
        bool runAfterShutdownRejected{ false };

        try
        {
            engine.run<ExitOnStartGame>();
        }
        catch (const std::logic_error&)
        {
            runAfterShutdownRejected = true;
        }

        check(
            runAfterShutdownRejected,
            "Run after shutdown was not rejected!"
        );

        // 16. Reinitialization after shutdown fails.
        bool reinitializationRejected{ false };

        try
        {
            engine.initialize();
        }
        catch (const std::logic_error&)
        {
            reinitializationRejected = true;
        }

        check(
            reinitializationRejected,
            "Reinitialization after shutdown was not rejected!"
        );

        std::cout << "All Arvek engine lifecycle tests passed!\n";

        return EXIT_SUCCESS;
    }
    catch (const std::exception& exception)
    {
        std::cerr
            << "Engine lifecycle test failed: "
            << exception.what()
            << '\n';

        return EXIT_FAILURE;
    }
}
