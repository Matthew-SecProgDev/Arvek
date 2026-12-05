#include "quad_geometry.h"

#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace
{
    void check(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    bool approximatelyEqual(float a, float b)
    {
        return std::abs(a - b) < 0.0001f;
    }
}

int main()
{
    using namespace arvek;

    // Empty command list.
    check(
        buildQuadVertices({}, 800, 600).empty(),
        "Empty commands produced vertices."
    );

    ColoredQuadCommand quad{};
    quad.x = 0.0f;
    quad.y = 0.0f;
    quad.width = 800.0f;
    quad.height = 600.0f;
    quad.red = 0.25f;
    quad.green = 0.5f;

    auto vertices = buildQuadVertices({ quad }, 800, 600);

    check(vertices.size() == 6,
        "One quad must produce six vertices."
    );

    // Top-left of the viewport maps to (-1, +1).
    check(
        approximatelyEqual(vertices[0].x, -1.0f) &&
        approximatelyEqual(vertices[0].y, 1.0f),
        "Top-left coordinate is incorrect."
    );

    // Bottom-right maps to (+1, -1).
    check(
        approximatelyEqual(vertices[2].x, 1.0f) &&
        approximatelyEqual(vertices[2].y, -1.0f),
        "Bottom-right coordinate is incorrect."
    );

    check(
        approximatelyEqual(vertices[0].red, 0.25f) &&
        approximatelyEqual(vertices[0].green, 0.5f),
        "Vertex color was not preserved."
    );

    // Multiple commands preserve their submission order.
    ColoredQuadCommand second{};
    second.x = 400.0f;
    second.y = 300.0f;

    vertices = buildQuadVertices(
        { quad, second }, 800, 600
    );

    check(vertices.size() == 12,
        "Two quads must produce twelve vertices."
    );

    check(
        approximatelyEqual(vertices[6].x, 0.0f) &&
        approximatelyEqual(vertices[6].y, 0.0f),
        "Second quad vertex position is incorrect."
    );

    bool invalidViewportRejected = false;

    try
    {
        (void)buildQuadVertices({ quad }, 0, 600);
    }
    catch (const std::invalid_argument&)
    {
        invalidViewportRejected = true;
    }

    check(invalidViewportRejected,
        "Zero-width viewport was accepted."
    );

    return EXIT_SUCCESS;
}
