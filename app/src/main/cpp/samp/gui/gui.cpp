#include "../main.h"
#include "../game/game.h"
#include "../net/netgame.h"
#include "gui.h"
#include "../playertags.h"
#include "../net/playerbubblepool.h"
#include "vendor/str_obfuscator/str_obfuscator.hpp"
// voice
#include "../voice_new/Plugin.h"
#include "../voice_new/MicroIcon.h"
#include "../voice_new/SpeakerList.h"
#include "../voice_new/Network.h"

#include "../gui/samp_widgets/voicebutton.h"
#include "game/Textures/TextureDatabaseRuntime.h"
#include "game/Streaming.h"
#include "game/Pools.h"

extern CNetGame* pNetGame;
extern CPlayerTags* pPlayerTags;
extern UI* pUI;

UI::UI(const ImVec2& display_size, const std::string& font_path)
        : Widget(), ImGuiWrapper(display_size, font_path)
{
        UISettings::Initialize(display_size);
        this->setFixedSize(display_size);
}

bool UI::initialize()
{
        if (!ImGuiWrapper::initialize()) return false;

        m_splashScreen = new SplashScreen();
        this->addChild(m_splashScreen);
        m_splashScreen->setFixedSize(size());
        m_splashScreen->setPosition(ImVec2(0.0f, 0.0f));
        m_splashScreen->setVisible(true);

        m_chat = new Chat();
        this->addChild(m_chat);
        m_chat->setFixedSize(UISettings::chatSize());
        m_chat->setPosition(UISettings::chatPos());
        m_chat->setItemSize(UISettings::chatItemSize());
        m_chat->setVisible(false);

        m_buttonPanel = new ButtonPanel();
        this->addChild(m_buttonPanel);
        m_buttonPanel->setFixedSize(UISettings::buttonPanelSize());
        m_buttonPanel->setPosition(UISettings::buttonPanelPos());
        m_buttonPanel->setVisible(false);

        m_hud = new CustomHUD();
        this->addChild(m_hud);

        m_voiceButton = new VoiceButton();
        this->addChild(m_voiceButton);
        m_voiceButton->setFixedSize(UISettings::buttonVoiceSize());
        m_voiceButton->setPosition(UISettings::buttonVoicePos());
        m_voiceButton->setVisible(false);

        m_chatToggle = new ChatToggleButton();
        this->addChild(m_chatToggle);
        m_chatToggle->setFixedSize(UISettings::buttonVoiceSize());
        m_chatToggle->setPosition(ImVec2(displaySize().x * (6.0f / 640.0f), displaySize().y * (8.0f / 480.0f)));
        m_chatToggle->setVisible(true);

	m_weaponHud = new WeaponHudButton();
	this->addChild(m_weaponHud);
	ImVec2 chatBtnSz = UISettings::buttonVoiceSize();
	m_weaponHud->setFixedSize(ImVec2(chatBtnSz.x * 2.45f, chatBtnSz.y * 0.92f));
	m_weaponHud->setPosition(ImVec2(displaySize().x * (6.0f / 640.0f), displaySize().y * (8.0f / 480.0f) + chatBtnSz.y + displaySize().y * (6.0f / 480.0f)));
	m_weaponHud->setVisible(true);

        m_spawn = new Spawn();
        this->addChild(m_spawn);
        m_spawn->setFixedSize(UISettings::spawnSize());
        m_spawn->setPosition(UISettings::spawnPos());
        m_spawn->setVisible(false);

        m_dialog = new Dialog();
        this->addChild(m_dialog);
        m_dialog->setVisible(false);
        m_dialog->setMinSize(UISettings::dialogMinSize());
        m_dialog->setMaxSize(UISettings::dialogMaxSize());

        m_keyboard = new Keyboard();
        this->addChild(m_keyboard);
        m_keyboard->setFixedSize(UISettings::keyboardSize());
        m_keyboard->setPosition(UISettings::keyboardPos());
        m_keyboard->setVisible(false);

        m_playerTabList = new PlayerTabList();
        this->addChild(m_playerTabList);
        m_playerTabList->setMinSize(UISettings::dialogMinSize());
        m_playerTabList->setMaxSize(UISettings::dialogMaxSize());
        m_playerTabList->setVisible(false);

    label = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2.6f);
    pUI->addChild(label);

    label2 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    pUI->addChild(label2);

    label3 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    pUI->addChild(label3);

    label4 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    pUI->addChild(label4);

    // Ẩn watermark "SA:MP Mobile 2.10 x64" để không đè lên cụm [Chat] [Mic] [>>]
    // Label* d_label1 = new Label(cryptor::create("SA:MP Mobile 2.10 x64").decrypt(), ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 3);
    // this->addChild(d_label1);
    // d_label1->setPosition(ImVec2(3.0, 3.0));

        return true;
}

void UI::render()
{
        ImGuiWrapper::render();

    renderDebug();

    ProcessPushedTextdraws();

        if (m_bNeedClearMousePos) {
                ImGuiIO& io = ImGui::GetIO();
                io.MousePos = ImVec2(-1, -1);
                m_bNeedClearMousePos = false;
        }
}

void UI::shutdown()
{
        ImGuiWrapper::shutdown();
}

void UI::drawList()
{
        if (!visible()) return;

        if (pPlayerTags) pPlayerTags->Render(renderer());
        if (pNetGame && pNetGame->GetTextLabelPool()) pNetGame->GetTextLabelPool()->Render(renderer());
        if (pNetGame && pNetGame->GetPlayerBubblePool()) pNetGame->GetPlayerBubblePool()->Render(renderer());

        draw(renderer());
        Plugin::TickFromUI();
}

void UI::touchEvent(const ImVec2& pos, TouchType type)
{
        // 1 - pop, 2 - push, 3 - move

        if (m_keyboard->visible() && m_keyboard->contains(pos))
        {
                m_keyboard->touchEvent(pos, type);
                return;
        }

        if (m_dialog->visible() && m_dialog->contains(pos))
        {
                m_dialog->touchEvent(pos, type);
                return;
        }

        Widget::touchEvent(pos, type);
}

enum eTouchType
{
        TOUCH_POP = 1,
        TOUCH_PUSH = 2,
        TOUCH_MOVE = 3
};

bool UI::OnTouchEvent(int type, bool multi, int x, int y)
{
        ImGuiIO& io = ImGui::GetIO();

        VoiceButton* vbutton = pUI->voicebutton();
        switch (type)
        {
        case TOUCH_PUSH:
                io.MousePos = ImVec2(x, y);
                io.MouseDown[0] = true;
                break;

        case TOUCH_POP:
                io.MouseDown[0] = false;
                m_bNeedClearMousePos = true;
                break;

        case TOUCH_MOVE:
                io.MousePos = ImVec2(x, y);
                break;
        }

        return true;
}

#include "../settings.h"
extern CGame *pGame;
extern CSettings* pSettings;
void UI::renderDebug()
{
    if (!pSettings->Get().iFPSCounter || !pUI) return;

    if (pUI->dialog()->visible() || pUI->keyboard()->visible() || pUI->playertablist()->visible())
    {
        label->setText(" ");
        return;
    }

    char szStr[30];
    ImVec2 ds = pUI->displaySize();
    float rw = ds.x * 0.165f;
    float rx = ds.x - rw - ds.x * 0.080f;
    ImVec2 pos = ImVec2(rx, ds.y * 0.010f); // gọn ngay trên đầu minimap (map bắt đầu ở 0.042f)

    static float fps = 120.f;
    static auto lastTick = CTimer::m_snTimeInMillisecondsNonClipped;
    if (CTimer::m_snTimeInMillisecondsNonClipped - lastTick > 500) {
        lastTick = CTimer::m_snTimeInMillisecondsNonClipped;
        fps = std::clamp(CTimer::game_FPS, 10.f, (float) 120);
    }
    snprintf(&szStr[0], sizeof(szStr), "FPS: %.0f", fps);

    label->setText(&szStr[0]);
    label->setPosition(pos);
}

void UI::PushToBufferedQueueTextDrawPressed(uint16_t textdrawId)
{
    BUFFERED_COMMAND_TEXTDRAW* pCmd = m_BufferedCommandTextdraws.WriteLock();

    pCmd->textdrawId = textdrawId;

    m_BufferedCommandTextdraws.WriteUnlock();
}

void UI::ProcessPushedTextdraws()
{
    BUFFERED_COMMAND_TEXTDRAW* pCmd = nullptr;
    while (pCmd = m_BufferedCommandTextdraws.ReadLock())
    {
        RakNet::BitStream bs;
        bs.Write(pCmd->textdrawId);
        pNetGame->GetRakClient()->RPC(&RPC_ClickTextDraw, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false, UNASSIGNED_NETWORK_ID, 0);
        m_BufferedCommandTextdraws.ReadUnlock();
    }
}