#pragma once

#include <memory>

namespace arvek
{
    class Engine;
    class ServiceProvider;
    class ServiceRegistrar;
    class Scene;

    class ApplicationStartupContext final
    {
    public:
        ApplicationStartupContext() = delete;
        ~ApplicationStartupContext();

        ApplicationStartupContext(const ApplicationStartupContext&) = delete;
        ApplicationStartupContext& operator=(const ApplicationStartupContext&) = delete;

        void setInitialScene(std::unique_ptr<Scene> scene);

        [[nodiscard]]
        ServiceProvider& serviceProvider() noexcept;

        [[nodiscard]]
        ServiceRegistrar& serviceRegistrar() noexcept;

    private:
        friend class Engine;

        ApplicationStartupContext(ServiceProvider& provider, ServiceRegistrar& registrar) noexcept;

        ServiceProvider& provider_;
        ServiceRegistrar& registrar_;

        std::unique_ptr<Scene> initialScene_;

        [[nodiscard]]
        std::unique_ptr<Scene> takeInitialScene() noexcept;
    };
}
