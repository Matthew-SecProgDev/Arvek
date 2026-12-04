#include "render_submission_queue.h"

#include <cmath>
#include <stdexcept>
#include <limits>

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

    void RenderSubmissionQueue::submit(
        const ColoredQuadCommand& command,
        std::uint64_t frameId)
    {
        if (!frameActive_ || frameId != frameId_)
        {
            throw std::logic_error(
                "RenderContext is not valid for this frame!"
            );
        }

        submit(command);
    }

    RenderContext RenderSubmissionQueue::beginFrame()
    {
        if (frameActive_)
        {
            throw std::logic_error(
                "A rendering frame is already active!"
            );
        }

        if (frameId_ == std::numeric_limits<std::uint64_t>::max())
        {
            throw std::overflow_error(
                "Render frame generation exhausted!"
            );
        }

        // Discard submissions from the previous frame.
        commands_.clear();

        ++frameId_;
        frameActive_ = true;

        return RenderContext(*this, frameId_);
    }

    void RenderSubmissionQueue::endFrame() noexcept
    {
        frameActive_ = false;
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
