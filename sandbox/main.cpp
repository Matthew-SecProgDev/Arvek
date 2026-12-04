#include <arvek/core/application_runtime.h>
#include <arvek/core/application_startup_context.h>
#include <arvek/scene/scene.h>
#include <arvek/scene/scene_context.h>
#include <arvek/core/frame_time.h>
#include <arvek/core/logger.h>

#include <cstdlib>
#include <memory>
#include <cstdint>

namespace
{
    class SecondScene final : public arvek::Scene
    {
    public:
        void onStart(arvek::SceneContext&) override
        {
            ARV_LOG_INFO("Second scene started.");
        }

        void onUpdate(const arvek::FrameTime& time) override
        {
            ++frameCount_;

            // Avoid logging every frame.
            if (frameCount_ == 60)
            {
                ARV_LOG_INFO(
                    "Scene updated 60 times. DeltaTime={}",
                    time.deltaTime
                );
            }
        }

        void onShutdown() override
        {
            ARV_LOG_INFO("Second scene stopped.");
        }

    private:
        std::uint64_t frameCount_{ 0 };
    };

    class FirstScene final : public arvek::Scene
    {
    public:
        void onStart(arvek::SceneContext& context) override
        {
            context_ = &context;
            ARV_LOG_INFO("First scene started.");
        }

        void onUpdate(const arvek::FrameTime&) override
        {
            ARV_LOG_INFO("First scene updating...");

            if (!transitionRequested_)
            {
                transitionRequested_ = true;

                ARV_LOG_INFO("Requesting scene transition.");

                context_->requestSceneChange(
                    std::make_unique<SecondScene>()
                );
            }
        }

        void onShutdown() override
        {
            ARV_LOG_INFO("First scene stopped.");
        }

    private:
        arvek::SceneContext* context_{ nullptr };
        bool transitionRequested_{ false };
    };

    class SandboxGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            ARV_LOG_INFO("Sandbox application started.");
            context.setInitialScene(std::make_unique<FirstScene>());
        }

        void onShutdown() override
        {
            ARV_LOG_INFO("Sandbox application shutting down.");
        }
    };
}

int main()
{
    return arvek::runApplication<SandboxGame>();
}
