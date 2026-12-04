#pragma once

namespace arvek
{
    struct ColoredQuadCommand
    {
        float x{ 0.0f };
        float y{ 0.0f };

        float width{ 1.0f };
        float height{ 1.0f };

        float red{ 1.0f };
        float green{ 1.0f };
        float blue{ 1.0f };
        float alpha{ 1.0f };
    };
}
