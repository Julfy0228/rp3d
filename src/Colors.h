#pragma once
#include <imgui.h>
#include <glm/glm.hpp>

namespace Colors
{
    inline constexpr ImVec4 Axis[3] = {
        {1.f, .43f, .46f, 1.f},
        {.35f, .91f, .58f, 1.f},
        {.34f, .74f, 1.f, 1.f}
    };

    inline constexpr ImVec4 TextDanger        = ImVec4(0.92f, 0.34f, 0.34f, 1.00f);

    inline constexpr ImVec4 GridLine          = ImVec4(0.55f, 0.58f, 0.62f, 0.30f);

    inline constexpr ImVec4 PlotLine          = ImVec4(0.26f, 0.59f, 0.98f, 1.00f);
    inline constexpr ImVec4 PlotLineClosing   = ImVec4(0.26f, 0.59f, 0.98f, 0.45f);

    inline constexpr ImVec4 PlotPoint         = ImVec4(0.92f, 0.34f, 0.34f, 1.00f);
    inline constexpr ImVec4 PlotPointHovered  = ImVec4(0.92f, 0.58f, 0.20f, 1.00f);
    inline constexpr ImVec4 PlotPointActive   = ImVec4(0.30f, 0.85f, 0.39f, 1.00f);

    inline constexpr glm::vec4 ViewportGridMinor = glm::vec4(0.40f, 0.40f, 0.40f, 0.50f);
    inline constexpr glm::vec4 ViewportGridMajor = glm::vec4(0.65f, 0.65f, 0.65f, 0.50f);
}
