#include <arvek/core/application_runtime.h>
#include <arvek/core/application_startup_context.h>
#include <arvek/scene/scene.h>
#include <arvek/scene/scene_context.h>
#include <arvek/core/frame_time.h>
#include <arvek/core/logger.h>

#include <cstdlib>
#include <string>
#include <exception>
#include <memory>
#include <cstdint>

namespace
{
    class TestScene final : public arvek::Scene
    {
    public:
        void onStart(arvek::SceneContext& context) override
        {
            (void)context;

            ARV_LOG_INFO("Scene started.");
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
            ARV_LOG_INFO("Scene stopped.");
        }

    private:
        std::uint64_t frameCount_{ 0 };
    };

    class SandboxGame final : public arvek::Application
    {
    public:
        void onStart(arvek::ApplicationStartupContext& context) override
        {
            ARV_LOG_INFO("Sandbox application started.");
            context.setInitialScene(std::make_unique<TestScene>());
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
