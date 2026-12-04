#include "render_submission_queue.h"

#include <arvek/rendering/render_context.h>

#include <cstdlib>
#include <stdexcept>

namespace
{
    void check(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }
}

int main()
{
    using namespace arvek;

    RenderSubmissionQueue queue;

    ColoredQuadCommand command{};
    command.x = 10.0f;
    command.y = 20.0f;
    command.width = 32.0f;
    command.height = 32.0f;

    // 1. Submit during an active rendering phase.
    {
        auto context = queue.beginFrame();

        context.drawQuad(command);

        check(queue.size() == 1,
            "RenderContext did not submit the command."
        );

        check(queue.commands()[0].x == 10.0f,
            "Submitted command data is incorrect."
        );

        // 2. Nested rendering phases are rejected.
        bool nestedRejected = false;

        try
        {
            auto nested = queue.beginFrame();
            (void)nested;
        }
        catch (const std::logic_error&)
        {
            nestedRejected = true;
        }

        check(nestedRejected,
            "Nested rendering phase was accepted."
        );

        queue.endFrame();

        // 3. A context cannot submit after endFrame().
        bool expiredRejected = false;

        try
        {
            context.drawQuad(command);
        }
        catch (const std::logic_error&)
        {
            expiredRejected = true;
        }

        check(expiredRejected,
            "Expired RenderContext was accepted."
        );
    }

    // 4. A new frame discards previous submissions.
    {
        auto context = queue.beginFrame();

        check(queue.empty(),
            "Previous frame commands were retained."
        );

        context.drawQuad(command);

        check(queue.size() == 1,
            "Submission failed in a new frame."
        );

        queue.endFrame();
    }

    // 5. A previous frame's context must be rejected
    // even while another frame is active.
    {
        RenderSubmissionQueue testQueue;

        auto oldContext = testQueue.beginFrame();
        testQueue.endFrame();

        auto newContext = testQueue.beginFrame();

        bool staleRejected = false;

        try
        {
            oldContext.drawQuad(command);
        }
        catch (const std::logic_error&)
        {
            staleRejected = true;
        }

        check(staleRejected,
            "Stale rendering context was accepted."
        );

        newContext.drawQuad(command);

        check(testQueue.size() == 1,
            "Current rendering context was rejected."
        );

        testQueue.endFrame();
    }

    return EXIT_SUCCESS;
}
