#include <arvek/rendering/render_context.h>

#include "render_submission_queue.h"

namespace arvek
{
    RenderContext::RenderContext(RenderSubmissionQueue& queue,
        std::uint64_t frameId) noexcept
        : queue_(queue),
        frameId_(frameId)
    {
    }

    void RenderContext::drawQuad(const ColoredQuadCommand& command)
    {
        queue_.submit(command, frameId_);
    }
}
