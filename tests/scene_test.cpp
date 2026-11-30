#include <arvek/scene/scene.h>
#include <arvek/scene/scene_context.h>
#include <arvek/core/application_startup_context.h>

#include <type_traits>
#include <cstdlib>
#include <memory>
#include <utility>

namespace
{
    class TestScene final : public arvek::Scene
    {
    public:
        double lastDeltaTime_{ 0.0 };

        void onStart(arvek::SceneContext&) override
        {
        }

        void onUpdate(const arvek::FrameTime& time) override
        {
            lastDeltaTime_ = time.deltaTime;
        }
    };

    static_assert(std::is_same_v<
        decltype(
            std::declval<arvek::ApplicationStartupContext&>()
            .setInitialScene(std::declval<std::unique_ptr<arvek::Scene>>())
            ),
        void>
        );

    static_assert(std::is_abstract_v<arvek::Scene>);
    static_assert(std::has_virtual_destructor_v<arvek::Scene>);

    static_assert(!std::is_copy_constructible_v<arvek::Scene>);
    static_assert(!std::is_copy_assignable_v<arvek::Scene>);

    static_assert(!std::is_default_constructible_v<arvek::SceneContext>);
    static_assert(!std::is_copy_constructible_v<arvek::SceneContext>);

    static_assert(!std::is_abstract_v<TestScene>);
}

int main()
{
    TestScene scene;

    arvek::FrameTime time{};
    time.deltaTime = 0.016;

    scene.onUpdate(time);

    if (scene.lastDeltaTime_ != 0.016)
    {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
