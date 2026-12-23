#pragma once
#include "../../game/game.h"
#include "../../game/util.h"

#include "../../main.h"

#include "../../settings.h"
#include "util/CUtil.h"


extern CSettings* pSettings;

class VoiceButton : public Button
{
public:
        VoiceButton() : Button("TALK", UISettings::fontSize() / 2) {
                m_recording = false;
                m_texture_micro_on = (RwTexture*)CUtil::LoadTextureFromDB("samp", "voiceactive");
                m_texture_micro_off = (RwTexture*)CUtil::LoadTextureFromDB("samp", "voicepassive");
        }

        virtual void draw(ImGuiRenderer* renderer) override
        {
                if (!pSettings || !pSettings->Get().bVoiceChatEnable) return;

                if (countdown > 0 && recording() == 1) countdown--;
                if (countdown == 0 && recording() == 1) setRecording(0);

                RwTexture* tex = recording() ? m_texture_micro_on : m_texture_micro_off;
                if (tex && tex->raster) {
                        renderer->drawImage(absolutePosition(), absolutePosition() + size(), tex->raster);
                } else {
                        Button::draw(renderer);
                }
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