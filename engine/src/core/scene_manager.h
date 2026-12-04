#pragma once

#include <arvek/scene/scene.h>
#include <arvek/scene/scene_context.h>

#include <memory>

namespace arvek
{
    class ServiceProvider;
    class RenderContext;

    class SceneManager final
    {
    public:
        explicit SceneManager(ServiceProvider& provider) noexcept;
        ~SceneManager() noexcept;

        SceneManager(const SceneManager&) = delete;
        SceneManager& operator=(const SceneManager&) = delete;

        void start(std::unique_ptr<Scene> scene);
        void update(const FrameTime& time);
        void render(RenderContext& context);
        bool processPendingSceneChange(); // Returns true if a pending transition was processed.
        void stop();

        [[nodiscard]]
        bool hasActiveScene() const noexcept;

        void requestSceneChange(std::unique_ptr<Scene> scene);

    private:
        SceneContext context_;

        std::unique_ptr<Scene> activeScene_;
        std::unique_ptr<Scene> pendingScene_;

        bool shuttingDown_{ false };
    };
}
