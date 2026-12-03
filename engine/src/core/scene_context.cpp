#include <arvek/scene/scene_context.h>

#include <arvek/scene/scene.h>
#include "scene_manager.h"

#include <utility>

namespace arvek
{
    SceneContext::SceneContext(ServiceProvider& provider,
        SceneManager& manager) noexcept
        : provider_(provider),
        manager_(manager)
    {
    }

    ServiceProvider& SceneContext::serviceProvider() const noexcept
    {
        return provider_;
    }

    void SceneContext::requestSceneChange(std::unique_ptr<Scene> scene)
    {
        manager_.requestSceneChange(std::move(scene));
    }
}
