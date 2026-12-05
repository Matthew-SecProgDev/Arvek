#pragma once

#include <arvek/rendering/render_commands.h>

#include <cstdint>
#include <vector>

namespace arvek
{
    struct QuadVertex
    {
        float x;
        float y;

        float red;
        float green;
        float blue;
        float alpha;
    };

    [[nodiscard]]
    std::vector<QuadVertex> buildQuadVertices(
        const std::vector<ColoredQuadCommand>& commands,
        std::uint32_t viewportWidth,
        std::uint32_t viewportHeight
    );
}
