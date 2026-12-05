add_library(ArvekEngine STATIC
    src/core/engine.cpp
    src/core/logger.cpp
    src/core/assert.cpp
    src/core/service_registry.cpp
    src/core/service_provider.cpp
    src/core/service_registrar.cpp
    src/core/glfw_runtime.cpp
    src/core/glfw_window_backend.cpp
    src/core/window.cpp
    src/core/window_factory.cpp
    src/rendering/instance.cpp
    src/rendering/surface.cpp
    src/rendering/physical_device.cpp
    src/rendering/device.cpp
    src/rendering/swapchain.cpp
    src/rendering/command_pool.cpp
    src/rendering/fence.cpp
    src/rendering/semaphore.cpp
    src/rendering/shader_module.cpp
    src/rendering/render_pass.cpp
    src/rendering/framebuffer.cpp
    src/rendering/pipeline_layout.cpp
    src/rendering/graphics_pipeline.cpp
    src/rendering/vulkan_renderer.cpp
    src/core/timer.cpp
    src/core/game_time.cpp
    src/core/keyboard_state.cpp
    src/core/mouse_state.cpp
    src/core/glfw_input_codes.cpp
    src/core/input.cpp
    src/core/scene_manager.cpp
    src/core/application_startup_context.cpp
    src/core/scene_context.cpp
    src/rendering/render_submission_queue.cpp
    src/rendering/render_context.cpp
    src/rendering/quad_geometry.cpp
)

add_library(Arvek::Engine ALIAS ArvekEngine)

target_compile_features(ArvekEngine
    PUBLIC cxx_std_17
)

target_include_directories(ArvekEngine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/rendering
)

target_link_libraries(ArvekEngine
    PUBLIC
        fmt::fmt
    PRIVATE
        glfw
        Vulkan::Vulkan
)

if(MSVC)
    target_compile_options(ArvekEngine PRIVATE /W4 /utf-8)
else()
    target_compile_options(ArvekEngine PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()
