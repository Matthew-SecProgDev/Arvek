#include "render_submission_queue.h"

#include <cmath>
#include <stdexcept>

namespace arvek
{
    void RenderSubmissionQueue::submit(const ColoredQuadCommand& command)
    {
        const bool valid =
            std::isfinite(command.x) &&
            std::isfinite(command.y) &&
            std::isfinite(command.width) &&
            std::isfinite(command.height) &&
            std::isfinite(command.red) &&
            std::isfinite(command.green) &&
            std::isfinite(command.blue) &&
            std::isfinite(command.alpha) &&
            command.width > 0.0f &&
            command.height > 0.0f;

        if (!valid)
        {
            throw std::invalid_argument("Invalid colored quad submission!");
        }

        commands_.push_back(command);
    }

    void RenderSubmissionQueue::clear() noexcept
    {
        commands_.clear();
    }

    bool RenderSubmissionQueue::empty() const noexcept
    {
        return commands_.empty();
    }

    std::size_t RenderSubmissionQueue::size() const noexcept
    {
        return commands_.size();
    }

    const std::vector<ColoredQuadCommand>& RenderSubmissionQueue::commands() const noexcept
    {
        return commands_;
    }
}
