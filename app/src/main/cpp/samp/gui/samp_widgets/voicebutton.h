#pragma once
#include "../../game/game.h"
#include "../../game/util.h"
#include "../../main.h"
#include "../../settings.h"
#include "util/CUtil.h"
#include <algorithm>

extern CSettings* pSettings;

class VoiceButton : public Button
{
public:
    VoiceButton() : Button("", UISettings::fontSize() / 2) {
        m_recording = false;
        m_texture_micro_on = (RwTexture*)CUtil::LoadTextureFromDB("samp", "voiceactive");
        m_texture_micro_off = (RwTexture*)CUtil::LoadTextureFromDB("samp", "voicepassive");
    }

    virtual void draw(ImGuiRenderer* renderer) override
    {
        if (!pSettings || !pSettings->Get().bVoiceChatEnable) return;
        if (!renderer || !renderer->m_drawList) return;

        if (countdown > 0 && recording() == 1) countdown--;
        if (countdown == 0 && recording() == 1) setRecording(0);

        ImVec2 p0 = absolutePosition();
        ImVec2 p1 = p0 + size();
        float w = p1.x - p0.x;
        float h = p1.y - p0.y;
        ImVec2 center(p0.x + w * 0.5f, p0.y + h * 0.5f);
        float r = std::min(w, h) * 0.44f;
        float stroke = std::max(1.0f, r * 0.085f);

        ImColor bg = m_recording ? ImColor(28, 16, 22, 130) : ImColor(16, 18, 22, 105);
        ImColor border = m_recording ? ImColor(230, 30, 77, 235) : ImColor(255, 255, 255, 130);
        ImColor iconCol = m_recording ? ImColor(230, 30, 77, 245) : ImColor(255, 255, 255, 235);

        if (m_recording)
            renderer->m_drawList->AddCircle(center, r + stroke * 1.4f, ImColor(230, 30, 77, 60), 32, stroke * 1.8f);

        // Nền tròn kính mờ + viền mảnh
        renderer->m_drawList->AddCircleFilled(center, r, bg, 32);
        renderer->m_drawList->AddCircle(center, r, border, 32, stroke);

        // Icon micro nét mảnh (line-art)
        float mw = r * 0.18f;
        float mhTop = center.y - r * 0.46f;
        float mhBot = center.y + r * 0.08f;
        renderer->m_drawList->AddRect(
            ImVec2(center.x - mw, mhTop),
            ImVec2(center.x + mw, mhBot),
            iconCol, mw, 0, stroke * 1.05f);

        // Vòng cung chữ U đỡ micro
        float arcR = r * 0.34f;
        ImVec2 arcCenter(center.x, center.y - r * 0.06f);
        renderer->m_drawList->PathArcTo(arcCenter, arcR, 0.0f, 3.1415926f, 20);
        renderer->m_drawList->PathStroke(iconCol, 0, stroke * 1.05f);

        // Chân đế micro
        float standTop = arcCenter.y + arcR;
        float standBot = center.y + r * 0.46f;
        renderer->m_drawList->AddLine(
            ImVec2(center.x, standTop),
            ImVec2(center.x, standBot),
            iconCol, stroke * 1.05f);
        renderer->m_drawList->AddLine(
            ImVec2(center.x - r * 0.22f, standBot),
            ImVec2(center.x + r * 0.22f, standBot),
            iconCol, stroke * 1.05f);
    }

    void touchPopEvent() override
    {
        countdown = 500;
        setRecording(0);
    }

    void touchPushEvent() override
    {
        setRecording(1);
        countdown = 500;
    }

    void setRecording(bool recording)
    {
        if (recording == 1) countdown = 200;
        m_recording = recording;
        this->setCaptionColor(m_recording ? ImColor(1.0f, 0.0f, 0.0f) : ImColor(1.0f, 1.0f, 1.0f));
    }

    bool recording() const { return m_recording; }

private:
    bool m_recording;
    RwTexture* m_texture_micro_on;
    RwTexture* m_texture_micro_off;
public:
    int countdown = 1000;
};