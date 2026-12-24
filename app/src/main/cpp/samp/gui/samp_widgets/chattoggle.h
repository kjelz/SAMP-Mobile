#pragma once

#include "../gui.h"
#include <algorithm>

class ChatToggleButton : public Button
{
public:
    ChatToggleButton() : Button("", UISettings::fontSize() / 2) {}

    void draw(ImGuiRenderer* renderer) override
    {
        if (!renderer || !renderer->m_drawList) return;

        ImVec2 p0 = absolutePosition();
        ImVec2 p1 = p0 + size();
        float w = p1.x - p0.x;
        float h = p1.y - p0.y;
        ImVec2 center(p0.x + w * 0.5f, p0.y + h * 0.5f);
        float r = std::min(w, h) * 0.44f;
        float stroke = std::max(1.0f, r * 0.085f);

        bool isOpen = (pUI && pUI->chat()) ? pUI->chat()->visible() : false;

        ImColor bg = isOpen ? ImColor(28, 16, 22, 130) : ImColor(16, 18, 22, 105);
        ImColor border = isOpen ? ImColor(230, 30, 77, 235) : ImColor(255, 255, 255, 130);
        ImColor iconCol = isOpen ? ImColor(230, 30, 77, 245) : ImColor(255, 255, 255, 235);

        if (isOpen)
            renderer->m_drawList->AddCircle(center, r + stroke * 1.4f, ImColor(230, 30, 77, 55), 32, stroke * 1.8f);

        // Nền tròn kính mờ + viền mảnh
        renderer->m_drawList->AddCircleFilled(center, r, bg, 32);
        renderer->m_drawList->AddCircle(center, r, border, 32, stroke);

        // Icon bong bóng chat nét mảnh (line-art)
        float bx = r * 0.46f;
        float byTop = center.y - r * 0.34f;
        float byBot = center.y + r * 0.22f;
        float tailX = center.x - r * 0.22f;

        renderer->m_drawList->AddRect(
            ImVec2(center.x - bx, byTop),
            ImVec2(center.x + bx, byBot),
            iconCol, r * 0.16f, 0, stroke * 1.05f);

        // Đuôi bong bóng nét mảnh
        renderer->m_drawList->AddLine(
            ImVec2(tailX, byBot - stroke * 0.3f),
            ImVec2(tailX - r * 0.12f, byBot + r * 0.20f),
            iconCol, stroke * 1.05f);
        renderer->m_drawList->AddLine(
            ImVec2(tailX - r * 0.12f, byBot + r * 0.20f),
            ImVec2(tailX + r * 0.18f, byBot - stroke * 0.3f),
            iconCol, stroke * 1.05f);

        // 2 dòng tin nhắn mảnh bên trong
        float ly1 = byTop + (byBot - byTop) * 0.36f;
        float ly2 = byTop + (byBot - byTop) * 0.66f;
        renderer->m_drawList->AddLine(
            ImVec2(center.x - bx * 0.56f, ly1),
            ImVec2(center.x + bx * 0.56f, ly1),
            iconCol, stroke * 0.9f);
        renderer->m_drawList->AddLine(
            ImVec2(center.x - bx * 0.56f, ly2),
            ImVec2(center.x + bx * 0.22f, ly2),
            iconCol, stroke * 0.9f);
    }

    void touchPopEvent() override
    {
        if (pUI && pUI->chat())
        {
            pUI->chat()->setVisible(!pUI->chat()->visible());
        }
    }
};