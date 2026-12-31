#include "../gui.h"
#include "../../main.h"
#include "../../game/game.h"
#include "../../net/netgame.h"
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include "../settings.h"
#include "java/jniutil.h"

extern UI* pUI;
extern CGame* pGame;
extern CNetGame* pNetGame;
extern CSettings* pSettings;
extern CJavaWrapper* pJavaWrapper;

namespace
{
#ifdef ImDrawFlags_RoundCornersAll
	constexpr int kRoundAll = ImDrawFlags_RoundCornersAll;
#else
	constexpr int kRoundAll = 15; // ImDrawCornerFlags_All (Dear ImGui 1.7x)
#endif

	constexpr const char* kInputPlaceholder = "Nhap noi dung hoac (/...)";

	ImU32 scaleAlpha(ImU32 col, float alphaScale)
	{
		float a = static_cast<float>((col >> IM_COL32_A_SHIFT) & 0xFF) * alphaScale;
		if (a < 0.0f) a = 0.0f;
		if (a > 255.0f) a = 255.0f;
		return (col & ~(static_cast<ImU32>(0xFF) << IM_COL32_A_SHIFT)) |
			(static_cast<ImU32>(a) << IM_COL32_A_SHIFT);
	}

	bool isHexColorTagAt(const std::string& s, size_t pos)
	{
		if (pos + 7 >= s.size() || s[pos] != '{' || s[pos + 7] != '}')
			return false;
		for (size_t k = 1; k <= 6; ++k)
		{
			if (!std::isxdigit(static_cast<unsigned char>(s[pos + k])))
				return false;
		}
		return true;
	}

	size_t utf8CharLen(unsigned char c)
	{
		if ((c & 0x80) == 0) return 1;
		if ((c & 0xE0) == 0xC0) return 2;
		if ((c & 0xF0) == 0xE0) return 3;
		if ((c & 0xF8) == 0xF0) return 4;
		return 1;
	}
}

Chat::Chat()
	: ListBox()
	, m_displayState(DisplayState::Closed)
	, m_stateTimer(0.0f)
	, m_animClock(0.0f)
	, m_loadingDuration(0.32f)
	, m_revealDuration(0.38f)
	, m_closeDuration(0.18f)
	, m_panelAlpha(0.0f)
	, m_contentReveal(0.0f)
	, m_inputPressed(false)
	, m_hudHiddenByChat(false)
	, m_savedVoiceVisible(false)
	, m_savedPanelVisible(false)
	, m_draftText()
    , m_unreadCount(0)
{
	this->setScrollable(false);
}

float Chat::chatFontSize() const
{
	// Thu gọn cỡ chữ để vừa mắt, không bị to quá khổ so với khung chat
	return UISettings::fontSize() * 0.36f;
}

float Chat::chatTextPadX() const
{
	float sc = 1.0f;
	if (pUI)
	{
		sc = std::min(pUI->ScaleX(1.0f), pUI->ScaleY(1.0f));
		if (sc <= 0.0f) sc = 1.0f;
	}
	return 10.0f * sc;
}

std::vector<std::string> Chat::wrapTextByWidth(const std::string& text, float fontSize, float maxWidth) const
{
	std::vector<std::string> lines;
	if (text.empty())
	{
		lines.push_back("");
		return lines;
	}

	ImFont* font = (ImGui::GetCurrentContext() && ImGui::GetIO().Fonts && !ImGui::GetIO().Fonts->Fonts.empty())
		? ImGui::GetIO().Fonts->Fonts[0]
		: nullptr;

	if (!font || maxWidth <= 20.0f)
	{
		lines.push_back(text);
		return lines;
	}

	auto measureRaw = [&](const char* begin, const char* end) -> float {
		if (begin >= end) return 0.0f;
		return font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, begin, end).x;
	};

	std::string curLine;
	std::string activeColor;
	float curWidth = 0.0f;
	bool curHasText = false;

	auto flushLine = [&]() {
		lines.push_back(curLine);
		curLine = activeColor;
		curWidth = 0.0f;
		curHasText = false;
	};

	const size_t n = text.size();
	size_t i = 0;

	while (i < n)
	{
		// Giữ mã màu {RRGGBB} và tự nối tiếp sang dòng sau nếu bị ngắt dòng
		if (isHexColorTagAt(text, i))
		{
			activeColor = text.substr(i, 8);
			curLine += activeColor;
			i += 8;
			continue;
		}

		// Xuống dòng tường minh
		if (text[i] == '\n')
		{
			flushLine();
			++i;
			continue;
		}

		// Khoảng trắng
		if (text[i] == ' ' || text[i] == '\t')
		{
			char ch = (text[i] == '\t') ? ' ' : text[i];
			++i;
			if (!curHasText)
				continue;

			float spW = measureRaw(&ch, &ch + 1);
			if (curWidth + spW <= maxWidth)
			{
				curLine.push_back(ch);
				curWidth += spW;
			}
			else
			{
				flushLine();
			}
			continue;
		}

		// Lấy nguyên 1 từ (dừng ở space, \n, hoặc mã màu {RRGGBB})
		size_t wordStart = i;
		while (i < n && text[i] != ' ' && text[i] != '\t' && text[i] != '\n' && !isHexColorTagAt(text, i))
		{
			size_t clen = utf8CharLen(static_cast<unsigned char>(text[i]));
			if (i + clen > n) clen = n - i;
			i += clen;
		}

		const char* wBegin = text.c_str() + wordStart;
		const char* wEnd = text.c_str() + i;
		float wordW = measureRaw(wBegin, wEnd);

		if (curWidth + wordW <= maxWidth)
		{
			curLine.append(wBegin, wEnd);
			curWidth += wordW;
			curHasText = true;
		}
		else if (wordW <= maxWidth)
		{
			if (curHasText)
				flushLine();
			curLine.append(wBegin, wEnd);
			curWidth += wordW;
			curHasText = true;
		}
		else
		{
			// Từ quá dài hơn cả khung -> ngắt theo từng ký tự UTF-8
			size_t p = wordStart;
			while (p < i)
			{
				size_t clen = utf8CharLen(static_cast<unsigned char>(text[p]));
				if (p + clen > i) clen = i - p;
				float cw = measureRaw(text.c_str() + p, text.c_str() + p + clen);
				if (curHasText && curWidth + cw > maxWidth)
					flushLine();
				curLine.append(text.c_str() + p, clen);
				curWidth += cw;
				curHasText = true;
				p += clen;
			}
		}
	}

	if (curHasText || lines.empty())
	{
		lines.push_back(curLine);
	}

	return lines;
}

void Chat::addChatMessage(const std::string& message, const std::string& nick, const ImColor& nick_color)
{
	addPlayerMessage(message, nick, nick_color);
}

void Chat::addInfoMessage(const std::string& format, ...)
{
	char tmp_buf[512];

	va_list args;
	va_start(args, format);
	vsnprintf(tmp_buf, sizeof(tmp_buf), format.c_str(), args);
	va_end(args);

	addMessage(std::string(tmp_buf), ImColor(0x00, 0xc8, 0xc8));
}

void Chat::addDebugMessage(const std::string& format, ...)
{
	char tmp_buf[512];

	va_list args;
	va_start(args, format);
	vsnprintf(tmp_buf, sizeof(tmp_buf), format.c_str(), args);
	va_end(args);

	addMessage(std::string(tmp_buf), ImColor(0xbe, 0xbe, 0xbe));
}

void Chat::addClientMessage(const std::string& message, const ImColor& color)
{
	addMessage(message, color);
}

void Chat::addMessage(const std::string& message, const ImColor& color)
{
	const float fontSize = chatFontSize();
	const float padX = chatTextPadX();
	float listW = this->width();
	if (listW <= 1.0f && pUI)
	{
		listW = pUI->ScaleX(UISettings::chatSize().x);
	}
	const float maxTextW = std::max(60.0f, listW - padX * 2.0f);

	std::vector<std::string> wrapped = wrapTextByWidth(message, fontSize, maxTextW);
	const int maxLines = std::max(UISettings::chatMaxMessages() * 2, 40);

	for (const auto& line : wrapped)
	{
		while (this->itemsCount() >= maxLines)
		{
			this->removeItem(0);
		}
		MessageItem* item = new MessageItem(line, color, fontSize, padX);
		this->addItem(item);
	}
	if (m_displayState == DisplayState::Closed || m_displayState == DisplayState::Closing) { if (m_unreadCount < 999) ++m_unreadCount; }

	this->setScrollY(1.0f);
}

void Chat::addPlayerMessage(const std::string& message, const std::string& nick, const ImColor& nick_color)
{
	char hexTag[12];
	int r = static_cast<int>(clamp01(nick_color.Value.x) * 255.0f + 0.5f);
	int g = static_cast<int>(clamp01(nick_color.Value.y) * 255.0f + 0.5f);
	int b = static_cast<int>(clamp01(nick_color.Value.z) * 255.0f + 0.5f);
	snprintf(hexTag, sizeof(hexTag), "{%02X%02X%02X}", r, g, b);

	std::string combined = std::string(hexTag) + nick + "{FFFFFF}: " + message;
	addMessage(combined, ImColor(1.0f, 1.0f, 1.0f));
}

void Chat::openChat()
{
	if (m_displayState == DisplayState::Loading ||
		m_displayState == DisplayState::Revealing ||
		m_displayState == DisplayState::Open)
	{
		return;
	}

	this->setVisible(true);
	m_unreadCount = 0;
	m_displayState = DisplayState::Loading;
	m_stateTimer = 0.0f;
	m_panelAlpha = 0.0f;
	m_contentReveal = 0.0f;
	m_inputPressed = false;
	this->setScrollable(false);

	// Tự ẩn [Mic] và [>>] (còn [Map] tự kiểm tra shouldHideHudButtons() trong hud.cpp)
	syncExtraHudButtons(true);
}

void Chat::closeChat()
{
	if (m_displayState == DisplayState::Closed || m_displayState == DisplayState::Closing)
	{
		return;
	}

	m_displayState = DisplayState::Closing;
	m_stateTimer = 0.0f;
	m_inputPressed = false;
	this->setScrollable(false);
}

void Chat::toggleChat()
{
	if (isChatOpen())
		closeChat();
	else
		openChat();
}

bool Chat::isChatOpen() const
{
	return m_displayState == DisplayState::Loading ||
		m_displayState == DisplayState::Revealing ||
		m_displayState == DisplayState::Open;
}

void Chat::setLazyLoadTimings(float loadingSec, float revealSec, float closeSec)
{
	m_loadingDuration = (loadingSec > 0.05f) ? loadingSec : 0.05f;
	m_revealDuration = (revealSec > 0.05f) ? revealSec : 0.05f;
	m_closeDuration = (closeSec > 0.05f) ? closeSec : 0.05f;
}

void Chat::syncExtraHudButtons(bool hide)
{
	if (!pUI) return;

	if (hide)
	{
		if (!m_hudHiddenByChat)
		{
			m_savedVoiceVisible = (pUI->voicebutton() && pUI->voicebutton()->visible());
			m_savedPanelVisible = (pUI->buttonpanel() && pUI->buttonpanel()->visible());
			m_hudHiddenByChat = true;
		}
		else
		{
			if (pUI->voicebutton() && pUI->voicebutton()->visible()) m_savedVoiceVisible = true;
			if (pUI->buttonpanel() && pUI->buttonpanel()->visible()) m_savedPanelVisible = true;
		}

		if (pUI->voicebutton()) pUI->voicebutton()->setVisible(false);
		if (pUI->buttonpanel()) pUI->buttonpanel()->setVisible(false);
	}
	else if (m_hudHiddenByChat)
	{
		if (pUI->voicebutton()) pUI->voicebutton()->setVisible(m_savedVoiceVisible);
		if (pUI->buttonpanel()) pUI->buttonpanel()->setVisible(m_savedPanelVisible);
		m_hudHiddenByChat = false;
	}
}

void Chat::submitMessage(const std::string& text)
{
	if (text.empty() || !pNetGame) return;

	if (text[0] == '/')
		pNetGame->SendChatCommand(text.c_str());
	else
		pNetGame->SendChatMessage(text.c_str());
}

void Chat::updateAnimation(float dt)
{
	if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;

	m_animClock += dt;
	m_stateTimer += dt;

	switch (m_displayState)
	{
		case DisplayState::Closed:
		{
			if (this->visible())
			{
				openChat();
			}
			break;
		}
		case DisplayState::Loading:
		{
			syncExtraHudButtons(true);
			float t = clamp01(m_stateTimer / m_loadingDuration);
			m_panelAlpha = 0.68f * easeOutCubic(t);
			m_contentReveal = 0.0f;

			if (m_stateTimer >= m_loadingDuration)
			{
				m_displayState = DisplayState::Revealing;
				m_stateTimer = 0.0f;
				this->setScrollY(1.0f);
			}
			break;
		}
		case DisplayState::Revealing:
		{
			syncExtraHudButtons(true);
			float t = clamp01(m_stateTimer / m_revealDuration);
			float eased = easeOutCubic(t);
			m_panelAlpha = 0.68f + 0.32f * eased;
			m_contentReveal = eased;

			if (m_stateTimer >= m_revealDuration)
			{
				m_displayState = DisplayState::Open;
				m_stateTimer = 0.0f;
				m_panelAlpha = 1.0f;
				m_contentReveal = 1.0f;
				this->setScrollable(true);
			}
			break;
		}
		case DisplayState::Open:
		{
			syncExtraHudButtons(true);
			m_panelAlpha = 1.0f;
			m_contentReveal = 1.0f;
			break;
		}
		case DisplayState::Closing:
		{
			float t = clamp01(m_stateTimer / m_closeDuration);
			float inv = 1.0f - easeInOutQuad(t);
			m_panelAlpha = inv;
			m_contentReveal = inv;

			if (m_stateTimer >= m_closeDuration)
			{
				m_displayState = DisplayState::Closed;
				m_stateTimer = 0.0f;
				m_panelAlpha = 0.0f;
				m_contentReveal = 0.0f;
				syncExtraHudButtons(false);
				this->setVisible(false);
			}
			break;
		}
	}
}

void Chat::computeLayout(
	float sc,
	ImVec2& panelMin, ImVec2& panelMax,
	ImVec2& listMin, ImVec2& listMax,
	ImVec2& inputMin, ImVec2& inputMax,
	ImVec2& sendMin, ImVec2& sendMax) const
{
	const float padX = 12.0f * sc;
	const float padTop = 8.0f * sc;
	const float padBot = 10.0f * sc;
	const float dividerGap = 12.0f * sc;
	const float inputHeight = std::max(32.0f * sc, UISettings::fontSize() * 1.05f);

	listMin = absolutePosition();
	listMax = ImVec2(listMin.x + width(), listMin.y + height());

	panelMin = ImVec2(std::max(4.0f, listMin.x - padX * 0.35f), listMin.y - padTop * 0.5f);
	panelMax = ImVec2(listMax.x + padX * 0.55f, listMax.y + dividerGap + inputHeight + padBot);

	inputMin = ImVec2(panelMin.x + padX, listMax.y + dividerGap);
	inputMax = ImVec2(panelMax.x - padX, inputMin.y + inputHeight);

	float sendW = inputHeight * 1.15f;
	sendMin = ImVec2(inputMax.x - sendW, inputMin.y);
	sendMax = inputMax;
}

void Chat::drawGlassPanel(ImDrawList* dl, const ImVec2& minPos, const ImVec2& maxPos, float sc, float alpha) const
{
	if (alpha <= 0.01f) return;

	float rounding = 14.0f * sc;

	// Bóng đổ mềm
	dl->AddRectFilled(
		ImVec2(minPos.x - 2.0f * sc, minPos.y + 3.0f * sc),
		ImVec2(maxPos.x + 2.0f * sc, maxPos.y + 6.0f * sc),
		scaleAlpha(IM_COL32(0, 0, 0, 72), alpha),
		rounding + 2.0f * sc,
		kRoundAll);

	// Nền kính mờ tối
	dl->AddRectFilled(
		minPos,
		maxPos,
		scaleAlpha(IM_COL32(18, 20, 25, 178), alpha),
		rounding,
		kRoundAll);

	// Phản chiếu ánh sáng nhẹ phía trên mặt kính
	float sheenH = (maxPos.y - minPos.y) * 0.25f;
	dl->AddRectFilledMultiColor(
		ImVec2(minPos.x + 1.0f, minPos.y + 1.0f),
		ImVec2(maxPos.x - 1.0f, minPos.y + sheenH),
		scaleAlpha(IM_COL32(255, 255, 255, 20), alpha),
		scaleAlpha(IM_COL32(255, 255, 255, 14), alpha),
		scaleAlpha(IM_COL32(255, 255, 255, 0), alpha),
		scaleAlpha(IM_COL32(255, 255, 255, 0), alpha));

	// Viền kính mảnh
	dl->AddRect(
		minPos,
		maxPos,
		scaleAlpha(IM_COL32(255, 255, 255, 52), alpha),
		rounding,
		kRoundAll,
		std::max(1.0f, 1.2f * sc));
}

void Chat::drawLoadingSkeleton(ImDrawList* dl, const ImVec2& listMin, const ImVec2& listMax, float sc, float alpha) const
{
	if (alpha <= 0.01f || listMax.y <= listMin.y) return;

	const float fullW = listMax.x - listMin.x;
	const float barH = std::max(8.0f, 10.0f * sc);
	const float rowGap = std::max(10.0f, 13.0f * sc);
	const float widths[4] = { 0.72f, 0.88f, 0.52f, 0.66f };

	float pulse = 0.5f + 0.5f * std::sin(m_animClock * 9.0f);
	ImU32 col = scaleAlpha(IM_COL32(255, 255, 255, static_cast<int>(22 + 20 * pulse)), alpha);

	float y = listMin.y + 6.0f * sc;
	for (int i = 0; i < 4; ++i)
	{
		if (y + barH > listMax.y) break;
		dl->AddRectFilled(
			ImVec2(listMin.x + 10.0f * sc, y),
			ImVec2(listMin.x + fullW * widths[i], y + barH),
			col,
			barH * 0.5f,
			kRoundAll);
		y += barH + rowGap;
	}
}

void Chat::drawPaperPlaneIcon(ImDrawList* dl, const ImVec2& center, float size, ImU32 color) const
{
	float s = size * 0.5f;
	ImVec2 tip(center.x + s * 0.95f, center.y - s * 0.85f);
	ImVec2 leftWing(center.x - s * 0.95f, center.y - s * 0.05f);
	ImVec2 midTail(center.x - s * 0.10f, center.y + s * 0.20f);
	ImVec2 bottomWing(center.x + s * 0.25f, center.y + s * 0.95f);

	dl->AddLine(tip, leftWing, color, 1.7f);
	dl->AddLine(leftWing, midTail, color, 1.7f);
	dl->AddLine(midTail, bottomWing, color, 1.7f);
	dl->AddLine(bottomWing, tip, color, 1.7f);
	dl->AddLine(tip, midTail, color, 1.4f);
}

void Chat::drawInputBar(
	ImGuiRenderer* renderer,
	const ImVec2& inputMin, const ImVec2& inputMax,
	const ImVec2& sendMin, const ImVec2& sendMax,
	float sc, float alpha) const
{
	if (alpha <= 0.01f) return;

	ImDrawList* dl = renderer->m_drawList;
	float rounding = 8.0f * sc;

	// Đường kẻ ngăn mảnh giữa tin nhắn và thanh nhập
	dl->AddLine(
		ImVec2(inputMin.x, inputMin.y - 6.0f * sc),
		ImVec2(inputMax.x, inputMin.y - 6.0f * sc),
		scaleAlpha(IM_COL32(255, 255, 255, 28), alpha),
		1.0f);

	// Nền thanh nhập kính mờ
	dl->AddRectFilled(
		inputMin,
		inputMax,
		scaleAlpha(IM_COL32(255, 255, 255, 16), alpha),
		rounding,
		kRoundAll);

	dl->AddRect(
		inputMin,
		inputMax,
		scaleAlpha(IM_COL32(255, 255, 255, 48), alpha),
		rounding,
		kRoundAll,
		std::max(1.0f, 1.0f * sc));

	// Chữ placeholder / nội dung soạn
	float fontSz = chatFontSize();
	std::string displayStr = m_draftText.empty() ? std::string(kInputPlaceholder) : m_draftText;
	ImColor textCol = m_draftText.empty()
		? ImColor(215, 220, 228, static_cast<int>(180.0f * alpha))
		: ImColor(255, 255, 255, static_cast<int>(240.0f * alpha));

	float textY = inputMin.y + ((inputMax.y - inputMin.y) - fontSz) * 0.5f;
	renderer->pushClipRect(
		ImVec2(inputMin.x + 10.0f * sc, inputMin.y),
		ImVec2(sendMin.x - 6.0f * sc, inputMax.y),
		true);
	renderer->drawText(ImVec2(inputMin.x + 12.0f * sc, textY), textCol, displayStr, false, fontSz);
	renderer->popClipRect();

	// Nút gửi máy bay giấy ở góc phải
	ImVec2 sendBtnMin(sendMin.x + 3.0f * sc, sendMin.y + 3.0f * sc);
	ImVec2 sendBtnMax(sendMax.x - 3.0f * sc, sendMax.y - 3.0f * sc);
	dl->AddRectFilled(
		sendBtnMin,
		sendBtnMax,
		scaleAlpha(IM_COL32(255, 255, 255, 22), alpha),
		std::max(4.0f, rounding - 2.0f * sc),
		kRoundAll);

	ImVec2 sendCenter(
		(sendBtnMin.x + sendBtnMax.x) * 0.5f,
		(sendBtnMin.y + sendBtnMax.y) * 0.5f);
	float iconSz = (sendBtnMax.y - sendBtnMin.y) * 0.58f;
	drawPaperPlaneIcon(dl, sendCenter, iconSz, scaleAlpha(IM_COL32(245, 248, 255, 235), alpha));
}

void Chat::draw(ImGuiRenderer* renderer)
{
	if (!renderer || !renderer->m_drawList || !pUI) return;

	updateAnimation(ImGui::GetIO().DeltaTime);

	if (m_displayState == DisplayState::Closed || m_panelAlpha <= 0.01f)
	{
		return;
	}

	float sc = std::min(pUI->ScaleX(1.0f), pUI->ScaleY(1.0f));
	if (sc <= 0.0f) sc = 1.0f;

	ImVec2 panelMin, panelMax, listMin, listMax, inputMin, inputMax, sendMin, sendMax;
	computeLayout(sc, panelMin, panelMax, listMin, listMax, inputMin, inputMax, sendMin, sendMax);

	float slideY = (1.0f - m_panelAlpha) * 10.0f * sc;
	ImVec2 animPanelMin(panelMin.x, panelMin.y + slideY);
	ImVec2 animPanelMax(panelMax.x, panelMax.y + slideY);
	ImVec2 animListMin(listMin.x, listMin.y + slideY);
	ImVec2 animListMax(listMax.x, listMax.y + slideY);
	ImVec2 animInputMin(inputMin.x, inputMin.y + slideY);
	ImVec2 animInputMax(inputMax.x, inputMax.y + slideY);
	ImVec2 animSendMin(sendMin.x, sendMin.y + slideY);
	ImVec2 animSendMax(sendMax.x, sendMax.y + slideY);

	ImDrawList* dl = renderer->m_drawList;

	// 1. Khung kính mờ chính
	drawGlassPanel(dl, animPanelMin, animPanelMax, sc, m_panelAlpha);

	// 2. Pha Loading: chưa vẽ ListBox (lazy-load), chỉ hiện skeleton shimmer
	if (m_displayState == DisplayState::Loading)
	{
		drawLoadingSkeleton(dl, animListMin, animListMax, sc, m_panelAlpha);
		drawInputBar(renderer, animInputMin, animInputMax, animSendMin, animSendMax, sc, m_panelAlpha * 0.55f);
		return;
	}

	// 3. Pha Revealing / Open / Closing: mở dần vùng tin nhắn + lớp phủ tan dần
	float revealH = (animListMax.y - animListMin.y) * clamp01(m_contentReveal);
	if (revealH > 1.0f)
	{
		ImVec2 clipMax(animListMax.x, animListMin.y + revealH);
		renderer->pushClipRect(animListMin, clipMax, true);
		ListBox::draw(renderer);
		renderer->popClipRect();

		if (m_contentReveal < 0.99f)
		{
			float veilAlpha = (1.0f - m_contentReveal) * 0.78f;
			dl->AddRectFilled(
				animListMin,
				clipMax,
				scaleAlpha(IM_COL32(18, 20, 25, 255), veilAlpha),
				6.0f * sc,
				kRoundAll);
		}
	}

	// 4. Thanh nhập kính mờ + nút gửi máy bay giấy
	drawInputBar(renderer, animInputMin, animInputMax, animSendMin, animSendMax, sc, m_contentReveal);
}

void Chat::touchEvent(const ImVec2& pos, TouchType type)
{
	if (!visible() || m_displayState != DisplayState::Open || !pUI)
	{
		return;
	}

	float sc = std::min(pUI->ScaleX(1.0f), pUI->ScaleY(1.0f));
	if (sc <= 0.0f) sc = 1.0f;

	ImVec2 panelMin, panelMax, listMin, listMax, inputMin, inputMax, sendMin, sendMax;
	computeLayout(sc, panelMin, panelMax, listMin, listMax, inputMin, inputMax, sendMin, sendMax);

	if (type == TouchType::push && pointInRect(pos, inputMin, inputMax))
	{
		m_inputPressed = true;
		return;
	}

	if (type == TouchType::pop && m_inputPressed)
	{
		m_inputPressed = false;
		if (pUI->playertablist()->visible()) return;

		if (pointInRect(pos, sendMin, sendMax))
		{
			if (!m_draftText.empty())
			{
				submitMessage(m_draftText);
				m_draftText.clear();
			}
			else
			{
				pUI->keyboard()->show(this);
			}
		}
		else if (pointInRect(pos, inputMin, inputMax))
		{
			pUI->keyboard()->show(this);
		}
		return;
	}

	ListBox::touchEvent(pos, type);
}

void Chat::activateEvent(bool active)
{
	this->setScrollable(m_displayState == DisplayState::Open);
}

void Chat::touchPopEvent()
{
}

void Chat::keyboardEvent(const std::string& input)
{
	m_draftText.clear();
	submitMessage(input);
}

float Chat::clamp01(float v)
{
	return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
}

float Chat::easeOutCubic(float t)
{
	float inv = 1.0f - clamp01(t);
	return 1.0f - inv * inv * inv;
}

float Chat::easeInOutQuad(float t)
{
	t = clamp01(t);
	return (t < 0.5f) ? (2.0f * t * t) : (1.0f - ((-2.0f * t + 2.0f) * (-2.0f * t + 2.0f)) * 0.5f);
}

bool Chat::pointInRect(const ImVec2& p, const ImVec2& rMin, const ImVec2& rMax)
{
	return p.x >= rMin.x && p.x <= rMax.x && p.y >= rMin.y && p.y <= rMax.y;
}