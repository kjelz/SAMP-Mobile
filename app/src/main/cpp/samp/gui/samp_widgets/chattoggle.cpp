#include "../gui.h"
#include "chattoggle.h"
#include <algorithm>

extern UI* pUI;

namespace
{
#ifdef ImDrawFlags_RoundCornersAll
    constexpr int kRoundAll = ImDrawFlags_RoundCornersAll;
#else
    constexpr int kRoundAll = 15;
#endif
    constexpr float kPi = 3.14159265f;
}

ChatToggleButton::ChatToggleButton()
    : Button("", UISettings::fontSize() / 2)
{
}

void ChatToggleButton::draw(ImGuiRenderer* renderer)
{
    if (!renderer || !renderer->m_drawList) return;

    ImVec2 p0 = absolutePosition();
    ImVec2 p1 = p0 + size();
    float w = p1.x - p0.x;
    float h = p1.y - p0.y;
    ImVec2 center(p0.x + w * 0.5f, p0.y + h * 0.5f);
    float r = std::min(w, h) * 0.44f;
    float stroke = std::max(1.0f, r * 0.085f);

    bool isOpen = (pUI && pUI->chat()) ? pUI->chat()->isChatOpen() : false;
    bool isLoading = (pUI && pUI->chat()) ? pUI->chat()->isLoading() : false;

    ImColor bg = isOpen ? ImColor(24, 28, 36, 175) : ImColor(16, 18, 22, 125);
    ImColor border = isOpen ? ImColor(255, 255, 255, 210) : ImColor(255, 255, 255, 145);
    ImColor iconCol = isOpen ? ImColor(255, 255, 255, 245) : ImColor(255, 255, 255, 225);

    renderer->m_drawList->AddCircleFilled(center, r, bg, 32);
    renderer->m_drawList->AddCircle(center, r, border, 32, stroke);

    // Vòng xoay lazy-loading khi đang mở chat
    if (isLoading && pUI && pUI->chat())
    {
        float startA = pUI->chat()->animClock() * 8.0f;
        renderer->m_drawList->PathClear();
        renderer->m_drawList->PathArcTo(center, r + stroke * 1.3f, startA, startA + kPi * 1.15f, 20);
        renderer->m_drawList->PathStroke(ImColor(160, 220, 255, 240), false, stroke * 1.4f);
    }

    float bx = r * 0.46f;
    float byTop = center.y - r * 0.34f;
    float byBot = center.y + r * 0.22f;
    float tailX = center.x - r * 0.22f;

    renderer->m_drawList->AddRect(
        ImVec2(center.x - bx, byTop),
        ImVec2(center.x + bx, byBot),
        iconCol, r * 0.16f, kRoundAll, stroke * 1.05f);

    renderer->m_drawList->AddLine(
        ImVec2(tailX, byBot - stroke * 0.3f),
        ImVec2(tailX - r * 0.12f, byBot + r * 0.20f),
        iconCol, stroke * 1.05f);
    renderer->m_drawList->AddLine(
        ImVec2(tailX - r * 0.12f, byBot + r * 0.20f),
        ImVec2(tailX + r * 0.18f, byBot - stroke * 0.3f),
        iconCol, stroke * 1.05f);
}

void ChatToggleButton::touchPopEvent()
{
    if (pUI && pUI->chat())
    {
        pUI->chat()->toggleChat();
    }
}