#pragma once

#include <cstddef>
#include <vector>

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

    class RenderSubmissionQueue final
    {
    public:
        void submit(const ColoredQuadCommand& command);

        void clear() noexcept;

        [[nodiscard]]
        bool empty() const noexcept;

        [[nodiscard]]
        std::size_t size() const noexcept;

        [[nodiscard]]
        const std::vector<ColoredQuadCommand>& commands() const noexcept;

    private:
        std::vector<ColoredQuadCommand> commands_;
    };
}
