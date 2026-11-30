#include <arvek/core/application_startup_context.h>

#include <arvek/scene/scene.h>

#include <stdexcept>
#include <utility>

namespace arvek
{
    ApplicationStartupContext::~ApplicationStartupContext() = default;

    ApplicationStartupContext::ApplicationStartupContext(
        ServiceProvider& provider,
        ServiceRegistrar& registrar) noexcept
        : provider_(provider),
        registrar_(registrar)
    {
    }

    void ApplicationStartupContext::setInitialScene(std::unique_ptr<Scene> scene)
    {
        if (!scene)
        {
            throw std::invalid_argument("Initial scene cannot be null!");
        }

        if (initialScene_)
        {
            throw std::logic_error("Initial scene has already been set!");
        }

        initialScene_ = std::move(scene);
    }

    ServiceProvider& ApplicationStartupContext::serviceProvider() noexcept
    {
        return provider_;
    }

    ServiceRegistrar& ApplicationStartupContext::serviceRegistrar() noexcept
    {
        return registrar_;
    }

    std::unique_ptr<Scene> ApplicationStartupContext::takeInitialScene() noexcept
    {
        return std::move(initialScene_);
    }
}
