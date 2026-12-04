#include "scene_manager.h"
#include "service_registry.h"
#include <arvek/core/service_provider.h>
#include <arvek/rendering/render_context.h>
#include "render_submission_queue.h"

#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <vector>

namespace
{
    void check(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    struct SceneEvents
    {
        std::vector<int> calls;
    };

    class TestScene final : public arvek::Scene
    {
    public:
        explicit TestScene(SceneEvents& events) : events_(events)
        {
        }

        ~TestScene() override
        {
            events_.calls.push_back(4);
        }

        void onStart(arvek::SceneContext&) override
        {
            events_.calls.push_back(1);
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            events_.calls.push_back(2);
        }

        void onShutdown() override
        {
            events_.calls.push_back(3);
        }

    private:
        SceneEvents& events_;
    };

    class FailingScene final : public arvek::Scene
    {
    public:
        explicit FailingScene(bool& destroyed) : destroyed_(destroyed)
        {
        }

        ~FailingScene() override
        {
            destroyed_ = true;
        }

        void onStart(arvek::SceneContext&) override
        {
            throw std::runtime_error("Scene startup failed!");
        }

        void onUpdate(const arvek::FrameTime&) override
        {
        }

    private:
        bool& destroyed_;
    };

    class ThrowOnUpdateScene final : public arvek::Scene
    {
    public:
        explicit ThrowOnUpdateScene(SceneEvents& events) : events_(events)
        {
        }

        ~ThrowOnUpdateScene() override
        {
            events_.calls.push_back(4);
        }

        void onStart(arvek::SceneContext&) override
        {
            events_.calls.push_back(1);
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            events_.calls.push_back(2);
            throw std::runtime_error("Update failed!");
        }

        void onShutdown() override
        {
            events_.calls.push_back(3);
        }

    private:
        SceneEvents& events_;
    };

    class ThrowOnShutdownScene final : public arvek::Scene
    {
    public:
        explicit ThrowOnShutdownScene(SceneEvents& events) : events_(events)
        {
        }

        ~ThrowOnShutdownScene() override
        {
            events_.calls.push_back(4);
        }

        void onStart(arvek::SceneContext&) override
        {
            events_.calls.push_back(1);
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            events_.calls.push_back(2);
        }

        void onShutdown() override
        {
            events_.calls.push_back(3);
            throw std::runtime_error("Shutdown failed!");
        }

    private:
        SceneEvents& events_;
    };

    class PendingTestScene final : public arvek::Scene
    {
    public:
        explicit PendingTestScene(bool& destroyed)
            : destroyed_(destroyed)
        {
        }

        ~PendingTestScene() override
        {
            destroyed_ = true;
        }

        void onStart(arvek::SceneContext&) override
        {
        }

        void onUpdate(const arvek::FrameTime&) override
        {
        }

    private:
        bool& destroyed_;
    };

    class TransitionRequestScene final : public arvek::Scene
    {
    public:
        explicit TransitionRequestScene(bool& nextSceneDestroyed)
            : nextSceneDestroyed_(nextSceneDestroyed)
        {
        }

        void onStart(arvek::SceneContext& context) override
        {
            context_ = &context;
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            if (!requested_)
            {
                context_->requestSceneChange(
                    std::make_unique<PendingTestScene>(
                        nextSceneDestroyed_
                    )
                );

                requested_ = true;
            }
        }

    private:
        arvek::SceneContext* context_{ nullptr };
        bool& nextSceneDestroyed_;
        bool requested_{ false };
    };

    class TransitionScene final : public arvek::Scene
    {
    public:
        TransitionScene(std::vector<int>& events, int id) : events_(events), id_(id)
        {
        }

        ~TransitionScene() override
        {
            events_.push_back(id_ * 10 + 4);
        }

        void onStart(arvek::SceneContext&) override
        {
            events_.push_back(id_ * 10 + 1);
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            events_.push_back(id_ * 10 + 2);
        }

        void onShutdown() override
        {
            events_.push_back(id_ * 10 + 3);
        }

    private:
        std::vector<int>& events_;
        int id_;
    };

    class ChainedStartupScene final : public arvek::Scene
    {
    public:
        explicit ChainedStartupScene(std::vector<int>& events) : events_(events) {}

        ~ChainedStartupScene() override { events_.push_back(24); }

        void onStart(arvek::SceneContext& context) override
        {
            events_.push_back(21);
            context.requestSceneChange(std::make_unique<TransitionScene>(events_, 3));
        }

        void onUpdate(const arvek::FrameTime&) override { events_.push_back(22); }
        void onShutdown() override { events_.push_back(23); }

    private:
        std::vector<int>& events_;
    };

    // Verify that onShutdown() is not allowed to schedule new scenes.
    class ShutdownRequestScene final : public arvek::Scene
    {
    public:
        ShutdownRequestScene(bool& rejected, bool& candidateDestroyed)
            : rejected_(rejected), candidateDestroyed_(candidateDestroyed) {
        }

        void onStart(arvek::SceneContext& context) override { context_ = &context; }
        void onUpdate(const arvek::FrameTime&) override {}
        void onShutdown() override
        {
            try
            {
                context_->requestSceneChange(
                    std::make_unique<PendingTestScene>(candidateDestroyed_));
            }
            catch (const std::logic_error&)
            {
                rejected_ = true;
            }
        }

    private:
        arvek::SceneContext* context_{ nullptr };
        bool& rejected_;
        bool& candidateDestroyed_;
    };

    // Verify cleanup when a scene requests another scene and then fails to start.
    class FailingStartupRequestScene final : public arvek::Scene
    {
    public:
        FailingStartupRequestScene(bool& destroyed, bool& candidateDestroyed)
            : destroyed_(destroyed), candidateDestroyed_(candidateDestroyed) {
        }

        ~FailingStartupRequestScene() override { destroyed_ = true; }

        void onStart(arvek::SceneContext& context) override
        {
            context.requestSceneChange(
                std::make_unique<PendingTestScene>(candidateDestroyed_));
            throw std::runtime_error("Expected chained scene startup failure!");
        }

        void onUpdate(const arvek::FrameTime&) override {}

    private:
        bool& destroyed_;
        bool& candidateDestroyed_;
    };

    class RenderTestScene final : public arvek::Scene
    {
    public:
        explicit RenderTestScene(std::vector<int>& events,
            bool throwOnRender = false)
            : events_(events),
            throwOnRender_(throwOnRender)
        {
        }

        ~RenderTestScene() override
        {
            events_.push_back(4);
        }

        void onStart(arvek::SceneContext&) override
        {
            events_.push_back(1);
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            events_.push_back(2);
        }

        void onRender(arvek::RenderContext& context) override
        {
            events_.push_back(5);

            if (throwOnRender_)
            {
                throw std::runtime_error(
                    "Expected scene rendering failure!"
                );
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
            events_.push_back(3);
        }

    private:
        std::vector<int>& events_;
        bool throwOnRender_;
    };
}

int main()
{
    using namespace arvek;

    ServiceRegistry registry;
    auto provider = registry.provider();

    SceneManager manager(provider);
    FrameTime time{};

    // No active scene initially.
    check(
        !manager.hasActiveScene(),
        "SceneManager should initially be empty."
    );

    // Updating or stopping an empty manager is safe.
    manager.update(time);
    manager.stop();

    {
        // Null scenes must be rejected.
        bool nullRejected = false;

        try
        {
            manager.start(nullptr);
        }
        catch (const std::invalid_argument&)
        {
            nullRejected = true;
        }

        check(
            nullRejected,
            "Null scene was accepted."
        );
    }

    // Test normal lifecycle.
    SceneEvents events;

    manager.start(std::make_unique<TestScene>(events));

    check(
        manager.hasActiveScene(),
        "Scene was not activated."
    );

    manager.update(time);
    manager.update(time);

    {
        // Starting another scene must fail.
        bool duplicateRejected = false;

        try
        {
            manager.start(std::make_unique<TestScene>(events));
        }
        catch (const std::logic_error&)
        {
            duplicateRejected = true;
        }

        check(
            duplicateRejected,
            "Second scene was accepted."
        );
    }

    // The rejected scene was destroyed, so clear
    // that event before checking the active lifecycle.
    events.calls.clear();

    manager.stop();

    check(
        !manager.hasActiveScene(),
        "Scene was not removed."
    );

    check(
        events.calls == std::vector<int>({ 3, 4 }),
        "Scene shutdown/destruction order is incorrect."
    );

    // A failed startup must leave the manager empty.
    bool destroyed = false;
    bool startupRejected = false;

    try
    {
        manager.start(std::make_unique<FailingScene>(destroyed));
    }
    catch (const std::runtime_error&)
    {
        startupRejected = true;
    }

    check(
        startupRejected,
        "Scene startup exception was not propagated."
    );

    check(destroyed,
        "Failed scene was not destroyed.");

    check(
        !manager.hasActiveScene(),
        "Failed scene remained active."
    );

    // Verify the manager can start a new scene afterward.
    SceneEvents secondEvents;

    manager.start(std::make_unique<TestScene>(secondEvents));

    manager.update(time);
    manager.stop();

    check(
        secondEvents.calls == std::vector<int>({ 1, 2, 3, 4 }),
        "Scene lifecycle order is incorrect."
    );

    {
        SceneEvents throwEvents;
        SceneManager testManager(provider);

        testManager.start(
            std::make_unique<ThrowOnUpdateScene>(throwEvents)
        );

        bool updateFailed = false;

        try
        {
            testManager.update(time);
        }
        catch (const std::runtime_error&)
        {
            updateFailed = true;
        }

        check(
            updateFailed,
            "Scene update exception was not propagated."
        );

        check(
            testManager.hasActiveScene(),
            "Scene was unexpectedly removed after update failure."
        );

        testManager.stop();

        check(
            throwEvents.calls == std::vector<int>({ 1, 2, 3, 4 }),
            "Incorrect lifecycle after update failure."
        );
    }

    {
        SceneEvents throwEvents;
        SceneManager testManager(provider);

        testManager.start(
            std::make_unique<ThrowOnShutdownScene>(throwEvents)
        );

        bool shutdownFailed = false;

        try
        {
            testManager.stop();
        }
        catch (const std::runtime_error&)
        {
            shutdownFailed = true;
        }

        check(
            shutdownFailed,
            "Scene shutdown exception was not propagated.");

        check(
            !testManager.hasActiveScene(),
            "Failed shutdown left a scene active.");

        check(
            throwEvents.calls == std::vector<int>({ 1, 3, 4 }),
            "Scene was not destroyed after shutdown failure."
        );
    }

    {
        bool pendingDestroyed = false;

        SceneManager testManager(provider);

        testManager.start(
            std::make_unique<TransitionRequestScene>(
                pendingDestroyed
            )
        );

        testManager.update(time);

        check(
            testManager.hasActiveScene(),
            "Active scene was lost after transition request."
        );

        check(
            !pendingDestroyed,
            "Pending scene was destroyed prematurely."
        );

        testManager.stop();

        check(
            pendingDestroyed,
            "Pending scene was not destroyed on stop."
        );

        check(
            !testManager.hasActiveScene(),
            "Scene remained active after stop."
        );
    }

    {
        SceneManager testManager(provider);

        bool nullRejected = false;

        try
        {
            testManager.requestSceneChange(nullptr);
        }
        catch (const std::invalid_argument&)
        {
            nullRejected = true;
        }

        check(nullRejected, "Null transition was accepted.");

        bool firstDestroyed = false;
        bool secondDestroyed = false;

        testManager.requestSceneChange(
            std::make_unique<PendingTestScene>(firstDestroyed)
        );

        bool duplicateRejected = false;

        try
        {
            testManager.requestSceneChange(
                std::make_unique<PendingTestScene>(secondDestroyed)
            );
        }
        catch (const std::logic_error&)
        {
            duplicateRejected = true;
        }

        check(
            duplicateRejected,
            "Duplicate transition was accepted."
        );

        check(
            secondDestroyed,
            "Rejected scene was not destroyed."
        );

        check(
            !firstDestroyed,
            "First pending scene was lost."
        );

        testManager.stop();

        check(
            firstDestroyed,
            "Pending scene was not cleaned up."
        );
    }

    {
        std::vector<int> transitionEvents;
        SceneManager testManager(provider);

        check(
            !testManager.processPendingSceneChange(),
            "Empty transition was processed."
        );

        testManager.start(
            std::make_unique<TransitionScene>(transitionEvents, 1)
        );

        testManager.update(time);

        testManager.requestSceneChange(
            std::make_unique<TransitionScene>(transitionEvents, 2)
        );

        // Requesting a transition must not immediately shut down the active scene.
        check(
            transitionEvents == std::vector<int>({ 11, 12 }),
            "Transition executed prematurely."
        );

        check(
            testManager.processPendingSceneChange(),
            "Pending transition was not processed."
        );

        check(
            transitionEvents == std::vector<int>({ 11, 12, 13, 14, 21 }),
            "Incorrect scene transition order."
        );

        testManager.update(time);
        testManager.stop();

        check(
            transitionEvents == std::vector<int>(
                { 11, 12, 13, 14, 21, 22, 23, 24 }
            ),
            "Incorrect final scene lifecycle."
        );

        check(
            !testManager.hasActiveScene(),
            "Scene remained active after stop."
        );
    }

    {
        std::vector<int> transitionEvents;
        bool transitionDestroyed = false;

        SceneManager testManager(provider);

        testManager.start(
            std::make_unique<TransitionScene>(transitionEvents, 1)
        );

        testManager.requestSceneChange(std::make_unique<FailingScene>(transitionDestroyed));

        bool failed = false;

        try
        {
            testManager.processPendingSceneChange();
        }
        catch (const std::runtime_error&)
        {
            failed = true;
        }

        check(
            failed,
            "Transition startup failure was not propagated."
        );

        check(
            transitionDestroyed,
            "Failed incoming scene was not destroyed."
        );

        check(
            !testManager.hasActiveScene(),
            "Failed transition left an active scene."
        );

        check(
            transitionEvents == std::vector<int>({ 11, 13, 14 }),
            "Outgoing scene cleanup was incorrect."
        );

        check(
            !testManager.processPendingSceneChange(),
            "Failed transition left a pending scene."
        );
    }

    {
        SceneEvents transitionEvents;
        std::vector<int> incomingEvents;

        SceneManager testManager(provider);

        testManager.start(
            std::make_unique<ThrowOnShutdownScene>(transitionEvents)
        );

        testManager.requestSceneChange(
            std::make_unique<TransitionScene>(incomingEvents, 2)
        );

        bool failed = false;

        try
        {
            testManager.processPendingSceneChange();
        }
        catch (const std::runtime_error&)
        {
            failed = true;
        }

        check(
            failed,
            "Outgoing shutdown failure was not propagated."
        );

        check(
            !testManager.hasActiveScene(),
            "Manager retained a scene after failure."
        );

        check(
            transitionEvents.calls == std::vector<int>({ 1, 3, 4 }),
            "Outgoing scene cleanup was incorrect."
        );

        check(
            incomingEvents == std::vector<int>({ 24 }),
            "Incoming scene should be destroyed without starting."
        );
    }

    {
        std::vector<int> calls;
        SceneManager testManager(provider);
        testManager.start(std::make_unique<TransitionScene>(calls, 1));
        testManager.requestSceneChange(std::make_unique<ChainedStartupScene>(calls));

        check(testManager.processPendingSceneChange(), "First transition did not run.");
        check(calls == std::vector<int>({ 11, 13, 14, 21 }),
            "Transition from onStart was processed recursively.");
        check(testManager.hasActiveScene(), "Chained startup scene was not activated.");

        check(testManager.processPendingSceneChange(), "Second transition did not run.");
        check(calls == std::vector<int>({ 11, 13, 14, 21, 23, 24, 31 }),
            "Chained transition lifecycle order is incorrect.");
        check(!testManager.processPendingSceneChange(), "Transition remained pending.");

        testManager.stop();
        check(calls == std::vector<int>({ 11, 13, 14, 21, 23, 24, 31, 33, 34 }),
            "Final chained transition cleanup is incorrect.");
    }

    // onShutdown must not be allowed to submit another transition.
    {
        bool rejected = false;
        bool candidateDestroyed = false;
        SceneManager testManager(provider);
        testManager.start(
            std::make_unique<ShutdownRequestScene>(rejected, candidateDestroyed));
        testManager.stop();

        check(rejected, "onShutdown transition request was not rejected.");
        check(candidateDestroyed, "Rejected shutdown-time scene was not destroyed.");
        check(!testManager.processPendingSceneChange(),
            "Shutdown-time request left a pending scene.");
    }

    // Failed incoming onStart must discard any further transition it requested.
    {
        bool failedSceneDestroyed = false;
        bool candidateDestroyed = false;
        SceneManager testManager(provider);
        testManager.start(std::make_unique<TestScene>(events));
        testManager.requestSceneChange(
            std::make_unique<FailingStartupRequestScene>(
                failedSceneDestroyed, candidateDestroyed));

        bool failed = false;
        try
        {
            testManager.processPendingSceneChange();
        }
        catch (const std::runtime_error&)
        {
            failed = true;
        }

        check(failed, "Incoming startup failure was not propagated.");
        check(failedSceneDestroyed, "Failed incoming scene survived.");
        check(candidateDestroyed, "Scene requested by failed startup survived.");
        check(!testManager.hasActiveScene(), "Failed startup retained an active scene.");
        check(!testManager.processPendingSceneChange(), "Failed startup retained a pending scene.");
    }

    // Failed initial startup must discard pending transitions.
    {
        bool failedSceneDestroyed = false;
        bool candidateDestroyed = false;

        SceneManager testManager(provider);

        bool failed = false;

        try
        {
            testManager.start(
                std::make_unique<FailingStartupRequestScene>(
                    failedSceneDestroyed,
                    candidateDestroyed
                )
            );
        }
        catch (const std::runtime_error&)
        {
            failed = true;
        }

        check(failed,
            "Initial scene startup failure was not propagated.");

        check(failedSceneDestroyed,
            "Failed initial scene was not destroyed.");

        check(candidateDestroyed,
            "Pending scene survived failed initial startup.");

        check(!testManager.hasActiveScene(),
            "Failed initial scene remained active.");

        check(!testManager.processPendingSceneChange(),
            "Failed startup left a pending transition.");
    }

    // Rendering is forwarded to the active scene.
    {
        std::vector<int> renderEvents;
        SceneManager testManager(provider);
        RenderSubmissionQueue queue;

        // Rendering without an active scene must be safe.
        {
            auto context = queue.beginFrame();

            testManager.render(context);

            check(queue.empty(),
                "Empty SceneManager submitted rendering commands."
            );

            queue.endFrame();
        }

        testManager.start(
            std::make_unique<RenderTestScene>(renderEvents)
        );

        testManager.update(time);

        {
            auto context = queue.beginFrame();

            testManager.render(context);

            check(queue.size() == 1,
                "Scene rendering did not submit a command."
            );

            check(queue.commands()[0].x == 10.0f,
                "Scene submitted incorrect rendering data."
            );

            queue.endFrame();
        }

        testManager.stop();

        check(
            renderEvents == std::vector<int>({ 1, 2, 5, 3, 4 }),
            "Scene rendering lifecycle order is incorrect."
        );
    }

    // A rendering exception propagates without destroying the active scene prematurely.
    {
        std::vector<int> renderEvents;
        SceneManager testManager(provider);
        RenderSubmissionQueue queue;

        testManager.start(
            std::make_unique<RenderTestScene>(
                renderEvents,
                true
            )
        );

        bool renderFailed = false;

        {
            auto context = queue.beginFrame();

            try
            {
                testManager.render(context);
            }
            catch (const std::runtime_error&)
            {
                renderFailed = true;
            }

            queue.endFrame();
        }

        check(renderFailed,
            "Scene rendering exception was not propagated."
        );

        check(testManager.hasActiveScene(),
            "Rendering exception removed the active scene."
        );

        testManager.stop();

        check(
            renderEvents == std::vector<int>({ 1, 5, 3, 4 }),
            "Scene cleanup after rendering failure is incorrect."
        );
    }

    return EXIT_SUCCESS;
}
