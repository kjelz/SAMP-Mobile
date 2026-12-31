#include "../gui.h"
#include "chattoggle.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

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

    int unread = (pUI && pUI->chat()) ? pUI->chat()->unreadCount() : 0;
    if (unread > 0 && !isOpen) {
        char badgeBuf[8];
        if (unread > 99) snprintf(badgeBuf, sizeof(badgeBuf), "99+");
        else snprintf(badgeBuf, sizeof(badgeBuf), "%d", unread);
        float badgeR = std::max(7.5f, r * 0.42f);
        ImVec2 badgeCenter(center.x + r * 0.68f, center.y - r * 0.68f);
        float badgeFontSize = badgeR * 1.18f;
        ImFont* font = (ImGui::GetCurrentContext() && ImGui::GetIO().Fonts && !ImGui::GetIO().Fonts->Fonts.empty()) ? ImGui::GetIO().Fonts->Fonts[0] : nullptr;
        float textW = font ? font->CalcTextSizeA(badgeFontSize, FLT_MAX, 0.0f, badgeBuf).x : badgeR;
        float pillHalfW = std::max(badgeR, textW * 0.5f + badgeR * 0.42f);
        ImVec2 bMin(badgeCenter.x - pillHalfW, badgeCenter.y - badgeR);
        ImVec2 bMax(badgeCenter.x + pillHalfW, badgeCenter.y + badgeR);
        renderer->m_drawList->AddRectFilled(ImVec2(bMin.x - 1.5f, bMin.y - 1.5f), ImVec2(bMax.x + 1.5f, bMax.y + 1.5f), ImColor(18, 20, 26, 235), badgeR + 1.5f, kRoundAll);
        renderer->m_drawList->AddRectFilled(bMin, bMax, ImColor(239, 54, 62, 255), badgeR, kRoundAll);
        if (font) {
            ImVec2 tSize = font->CalcTextSizeA(badgeFontSize, FLT_MAX, 0.0f, badgeBuf);
            renderer->m_drawList->AddText(font, badgeFontSize, ImVec2(badgeCenter.x - tSize.x * 0.5f, badgeCenter.y - tSize.y * 0.5f), ImColor(255, 255, 255, 255), badgeBuf);
        }
    }
}

void ChatToggleButton::touchPopEvent()
{
    if (pUI && pUI->chat())
    {
        pUI->chat()->toggleChat();
    }
}