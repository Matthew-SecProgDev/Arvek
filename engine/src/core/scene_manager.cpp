#include "scene_manager.h"

#include <arvek/core/service_provider.h>

#include <stdexcept>
#include <utility>

namespace arvek
{
    SceneManager::SceneManager(ServiceProvider& provider) noexcept
        : context_(provider, *this)
    {
    }

    SceneManager::~SceneManager() noexcept
    {
        // Normal engine shutdown should call stop() explicitly
        // so exceptions can be handled.
        try
        {
            stop();
        }
        catch (...)
        {
            // Destructors must not propagate exceptions.
        }
    }

    void SceneManager::start(std::unique_ptr<Scene> scene)
    {
        if (!scene)
        {
            throw std::invalid_argument("Cannot start a null scene!");
        }

        if (activeScene_)
        {
            throw std::logic_error("A scene is already active!");
        }

        try
        {
            scene->onStart(context_);
        }
        catch (...)
        {
            // Discard transitions requested by a scene whose initial startup did not complete.
            pendingScene_.reset();

            throw;
        }

        activeScene_ = std::move(scene);
    }

    void SceneManager::update(const FrameTime& time)
    {
        if (!activeScene_)
        {
            return;
        }

        activeScene_->onUpdate(time);
    }

    void SceneManager::render(RenderContext& context)
    {
        if (!activeScene_)
        {
            return;
        }

        activeScene_->onRender(context);
    }

    bool SceneManager::processPendingSceneChange()
    {
        if (!pendingScene_)
        {
            return false;
        }

        auto nextScene = std::move(pendingScene_);

        if(activeScene_)
        {
            shuttingDown_ = true;

            try
            {
                activeScene_->onShutdown();

                // Destroy the outgoing scene before starting the next scene.
                activeScene_.reset();
            }
            catch (...)
            {
                activeScene_.reset(); // Ensure the failed scene is not retained.
                shuttingDown_ = false;

                throw;
            }

            shuttingDown_ = false;
        }

        try
        {
            nextScene->onStart(context_);
        }
        catch (...)
        {
            // Discard any new transition requested during the failed scene's onStart().
            pendingScene_.reset();

            throw;
        }

        activeScene_ = std::move(nextScene);

        return true;
    }

    void SceneManager::stop()
    {
        // A pending scene must never be activated after this manager is stopped.
        pendingScene_.reset();

        if (!activeScene_)
        {
            return;
        }

        auto scene = std::move(activeScene_);

        shuttingDown_ = true;

        try
        {
            scene->onShutdown();

            // Destroy the scene while shuttingDown_ is true.
            scene.reset();
        }
        catch (...)
        {
            // If onShutdown() throws, destroy the scene and propagate the original exception.
            scene.reset();
            shuttingDown_ = false;

            throw;
        }

        shuttingDown_ = false;
    }

    bool SceneManager::hasActiveScene() const noexcept
    {
        return activeScene_ != nullptr;
    }

    void SceneManager::requestSceneChange(std::unique_ptr<Scene> scene)
    {
        if (!scene)
        {
            throw std::invalid_argument("Cannot request a null scene!");
        }

        if (shuttingDown_)
        {
            throw std::logic_error("Cannot request a scene change during shutdown!");
        }

        if (pendingScene_)
        {
            throw std::logic_error("A scene transition is already pending!");
        }

        pendingScene_ = std::move(scene);
    }
}
