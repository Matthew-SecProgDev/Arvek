#pragma once

#include <arvek/rendering/render_commands.h>
#include <arvek/rendering/render_context.h>

#include <cstddef>
#include <vector>
#include <cstdint>

namespace arvek
{
    class RenderSubmissionQueue final
    {
    public:
        // Existing internal submission API.
        void submit(const ColoredQuadCommand& command);

        // Submit through a frame-scoped context.
        void submit(const ColoredQuadCommand& command, std::uint64_t frameId);

        [[nodiscard]]
        RenderContext beginFrame();

        void endFrame() noexcept;

        void clear() noexcept;

        [[nodiscard]]
        bool empty() const noexcept;

        [[nodiscard]]
        std::size_t size() const noexcept;

        [[nodiscard]]
        const std::vector<ColoredQuadCommand>& commands() const noexcept;

    private:
        std::vector<ColoredQuadCommand> commands_;

        std::uint64_t frameId_{ 0 };
        bool frameActive_{ false };
    };
}
