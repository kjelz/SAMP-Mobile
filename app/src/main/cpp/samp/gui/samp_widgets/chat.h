#pragma once

#include <list>
#include <string>

class Chat : public ListBox
{
public:
	enum class DisplayState
	{
		Closed,
		Loading,
		Revealing,
		Open,
		Closing
	};

	Chat();

	void addChatMessage(const std::string& message, const std::string& nick, const ImColor& nick_color);
	void addInfoMessage(const std::string& format, ...);
	void addDebugMessage(const std::string& format, ...);
	void addClientMessage(const std::string& message, const ImColor& color);

	virtual void draw(ImGuiRenderer* renderer) override;
	virtual void touchEvent(const ImVec2& pos, TouchType type) override;

	virtual void activateEvent(bool active) override;
	virtual void touchPopEvent() override;
	virtual void keyboardEvent(const std::string& input) override;

	// Mở/đóng chat có lazy-loading + tự ẩn [Mic] [Map] [>>]
	void openChat();
	void closeChat();
	void toggleChat();

	bool isChatOpen() const;
	bool isLoading() const { return m_displayState == DisplayState::Loading; }
	bool shouldHideHudButtons() const { return isChatOpen(); }
	float animClock() const { return m_animClock; }
	DisplayState displayState() const { return m_displayState; }

	void setLazyLoadTimings(float loadingSec, float revealSec, float closeSec = 0.18f);

private:
	void addMessage(const std::string& message, const ImColor& color = ImColor(1.0f, 1.0f, 1.0f));
	void addPlayerMessage(const std::string& message, const std::string& nick, const ImColor& nick_color);

	void updateAnimation(float dt);
	void syncExtraHudButtons(bool hide);
	void submitMessage(const std::string& text);

	void computeLayout(
		float sc,
		ImVec2& panelMin, ImVec2& panelMax,
		ImVec2& listMin, ImVec2& listMax,
		ImVec2& inputMin, ImVec2& inputMax,
		ImVec2& sendMin, ImVec2& sendMax) const;

	void drawGlassPanel(ImDrawList* dl, const ImVec2& minPos, const ImVec2& maxPos, float sc, float alpha) const;
	void drawLoadingSkeleton(ImDrawList* dl, const ImVec2& listMin, const ImVec2& listMax, float sc, float alpha) const;
	void drawInputBar(ImGuiRenderer* renderer, const ImVec2& inputMin, const ImVec2& inputMax, const ImVec2& sendMin, const ImVec2& sendMax, float sc, float alpha) const;
	void drawPaperPlaneIcon(ImDrawList* dl, const ImVec2& center, float size, ImU32 color) const;

	static float clamp01(float v);
	static float easeOutCubic(float t);
	static float easeInOutQuad(float t);
	static bool pointInRect(const ImVec2& p, const ImVec2& rMin, const ImVec2& rMax);

	class MessageItem : public ListBoxItem
	{
	public:
		MessageItem(const std::string& message, const ImColor& color)
		{
			m_text = new Label(message, color, true, UISettings::fontSize() / 2);
			this->addChild(m_text);
		}

		void performLayout() override
		{
			m_text->performLayout();
			m_text->setPosition(ImVec2(0.0f, (height() - m_text->height()) / 2));
		}

	private:
		Label* m_text;
	};

	class PlayerMessageItem : public ListBoxItem
	{
	public:
		PlayerMessageItem(const std::string& message, const std::string& nick, const ImColor& nick_color)
		{
			m_nick = new Label(nick, nick_color, true, UISettings::fontSize() / 2);
			m_text = new Label(": " + message, ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
			this->addChild(m_nick);
			this->addChild(m_text);
		}

		void performLayout() override
		{
			m_nick->performLayout();
			m_nick->setPosition(ImVec2(0.0f, (height() - m_nick->height()) / 2));

			m_text->performLayout();
			m_text->setPosition(ImVec2(m_nick->position().x + m_nick->width(), (height() - m_text->height()) / 2));
		}

	private:
		Label* m_nick;
		Label* m_text;
	};

	DisplayState m_displayState;
	float m_stateTimer;
	float m_animClock;

	float m_loadingDuration;
	float m_revealDuration;
	float m_closeDuration;

	float m_panelAlpha;
	float m_contentReveal;

	bool m_inputPressed;
	bool m_hudHiddenByChat;
	bool m_savedVoiceVisible;
	bool m_savedPanelVisible;
	std::string m_draftText;
};