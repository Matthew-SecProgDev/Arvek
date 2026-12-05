#include "quad_geometry.h"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace arvek
{
    std::vector<QuadVertex> buildQuadVertices(
        const std::vector<ColoredQuadCommand>& commands,
        std::uint32_t viewportWidth,
        std::uint32_t viewportHeight)
    {
        if (viewportWidth == 0 || viewportHeight == 0)
        {
            throw std::invalid_argument(
                "Quad geometry requires a nonzero viewport!"
            );
        }

        if (commands.size() > std::vector<QuadVertex>().max_size() / 6)
        {
            throw std::length_error("Too many quad commands!");
        }

        std::vector<QuadVertex> vertices;
        vertices.reserve(commands.size() * 6);

        const double width = static_cast<double>(viewportWidth);
        const double height = static_cast<double>(viewportHeight);

        for (const auto& command : commands)
        {
            // Validate here too: this function can be called without RenderSubmissionQueue.
            const float values[] = {
                command.x, command.y,
                command.width, command.height,
                command.red, command.green,
                command.blue, command.alpha
            };

            for (float value : values)
            {
                if (!std::isfinite(value))
                {
                    throw std::invalid_argument("Quad contains a non-finite value!");
                }
            }

            if (command.width <= 0.0f || command.height <= 0.0f)
            {
                throw std::invalid_argument("Quad dimensions must be positive!");
            }

            const auto commandX = static_cast<double>(command.x);
            const auto commandY = static_cast<double>(command.y);
            const double left = (2.0 * commandX / width) - 1.0;
            const double right = (2.0 * (commandX + command.width) / width) - 1.0;
            const double top = 1.0 - (2.0 * commandY / height);
            const double bottom = 1.0 - (2.0 * (commandY + command.height) / height);

            const auto makeVertex = [&](double x, double y)
                {
                    if (!std::isfinite(x) || !std::isfinite(y) ||
                        std::abs(x) > std::numeric_limits<float>::max() ||
                        std::abs(y) > std::numeric_limits<float>::max())
                    {
                        throw std::invalid_argument(
                            "Quad coordinates exceed vertex range!"
                        );
                    }

                    return QuadVertex{
                        static_cast<float>(x),
                        static_cast<float>(y),
                        command.red,
                        command.green,
                        command.blue,
                        command.alpha
                    };
                };

            const auto tl = makeVertex(left, top);
            const auto tr = makeVertex(right, top);
            const auto br = makeVertex(right, bottom);
            const auto bl = makeVertex(left, bottom);

            // Two triangles, preserving command order.
            vertices.push_back(tl);
            vertices.push_back(tr);
            vertices.push_back(br);

            vertices.push_back(tl);
            vertices.push_back(br);
            vertices.push_back(bl);
        }

        return vertices;
    }
}
