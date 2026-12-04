#pragma once

#include <arvek/rendering/render_commands.h>

#include <cstdint>

namespace arvek
{
    class RenderSubmissionQueue;

    class RenderContext final
    {
    public:
        RenderContext(const RenderContext&) = delete;
        RenderContext& operator=(const RenderContext&) = delete;
        RenderContext(RenderContext&&) = delete;
        RenderContext& operator=(RenderContext&&) = delete;

        void drawQuad(const ColoredQuadCommand& command);

    private:
        friend class RenderSubmissionQueue;

        RenderContext(RenderSubmissionQueue& queue, std::uint64_t frameId) noexcept;

        RenderSubmissionQueue& queue_;
        std::uint64_t frameId_;
    };
}
