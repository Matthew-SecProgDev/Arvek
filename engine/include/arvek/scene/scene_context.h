#pragma once

#include <memory>

namespace arvek
{
    class SceneManager;
    class ServiceProvider;
    class Scene;

    class SceneContext final
    {
    public:
        SceneContext(const SceneContext&) = delete;
        SceneContext& operator=(const SceneContext&) = delete;

        [[nodiscard]]
        ServiceProvider& serviceProvider() const noexcept;

        void requestSceneChange(std::unique_ptr<Scene> scene);

    private:
        friend class SceneManager;

        SceneContext(ServiceProvider& provider, SceneManager& manager) noexcept;

        ServiceProvider& provider_;
        SceneManager& manager_;
    };
}
