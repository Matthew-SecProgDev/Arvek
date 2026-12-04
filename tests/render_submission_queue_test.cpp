#include "render_submission_queue.h"

#include <cmath>
#include <cstdlib>
#include <limits>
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

    // Initially empty.
    check(queue.empty(), "Queue must start empty.");
    check(queue.size() == 0, "Initial queue size is incorrect.");

    ColoredQuadCommand first{};
    first.x = 10.0f;
    first.y = 20.0f;
    first.width = 32.0f;
    first.height = 48.0f;

    ColoredQuadCommand second{};
    second.x = 100.0f;
    second.y = 200.0f;

    // Commands must preserve submission order.
    queue.submit(first);
    queue.submit(second);

    check(queue.size() == 2, "Submission count is incorrect.");
    check(queue.commands()[0].x == 10.0f,
        "First command was not preserved."
    );
    check(queue.commands()[1].x == 100.0f,
        "Command ordering is incorrect."
    );

    // Invalid dimensions must be rejected.
    ColoredQuadCommand invalid{};
    invalid.width = 0.0f;

    bool rejected = false;

    try
    {
        queue.submit(invalid);
    }
    catch (const std::invalid_argument&)
    {
        rejected = true;
    }

    check(rejected, "Zero-width quad was accepted.");
    check(queue.size() == 2,
        "Invalid submission modified the queue."
    );

    // Non-finite values must be rejected.
    invalid = {};
    invalid.x = std::numeric_limits<float>::quiet_NaN();

    rejected = false;

    try
    {
        queue.submit(invalid);
    }
    catch (const std::invalid_argument&)
    {
        rejected = true;
    }

    check(rejected, "NaN position was accepted.");
    check(queue.size() == 2,
        "Invalid submission modified the queue."
    );

    // Clear without retaining previous frame commands.
    queue.clear();

    check(queue.empty(), "Queue was not cleared.");
    check(queue.size() == 0, "Cleared queue size is incorrect.");

    // Reuse for another frame.
    queue.submit(first);

    check(queue.size() == 1,
        "Queue could not be reused after clearing."
    );

    return EXIT_SUCCESS;
}
