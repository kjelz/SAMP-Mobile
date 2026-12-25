#include "../../main.h"
#include "../gui.h"
#include "../../game/game.h"
#include "../../net/netgame.h"
#include "../../net/localplayer.h"
#include <algorithm>
#include <cmath>

extern UI* pUI;
extern CNetGame* pNetGame;
extern CGame* pGame;

bool bNeedEnterVehicle = false;
bool OpenButton = false;
int Tab = 0;

namespace
{
#ifdef ImDrawFlags_RoundCornersAll
	constexpr int kRoundAll = ImDrawFlags_RoundCornersAll;
#else
	constexpr int kRoundAll = 15; // ImDrawCornerFlags_All (Dear ImGui 1.7x)
#endif

	constexpr int kBtnCount = 9;
	constexpr int kCols = 3;
	constexpr int kRows = 3;

	float clamp01(float v)
	{
		return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
	}

	float easeOutCubic(float t)
	{
		float inv = 1.0f - clamp01(t);
		return 1.0f - inv * inv * inv;
	}

	ImU32 scaleAlpha(ImU32 col, float aScale)
	{
		float a = static_cast<float>((col >> IM_COL32_A_SHIFT) & 0xFF) * clamp01(aScale);
		return (col & ~(static_cast<ImU32>(0xFF) << IM_COL32_A_SHIFT)) |
			(static_cast<ImU32>(a) << IM_COL32_A_SHIFT);
	}
}

ButtonPanel::ButtonPanel()
	: Layout(Orientation::HORIZONTAL)
	, m_bH(nullptr)
	, m_openAnim(0.0f)
	, m_pressedIdx(-1)
{
	// Giữ m_bH ẩn để hooks.cpp (m_bH->setCaption) chạy an toàn và tự giải phóng bộ nhớ
	m_bH = new CButton("H", UISettings::fontSize() * 0.34f);
	m_bH->setVisible(false);
	this->addChild(m_bH);
}

ButtonPanel::PanelGeometry ButtonPanel::computeGeometry() const
{
	PanelGeometry g{};
	ImVec2 ds = pUI ? pUI->displaySize() : ImVec2(1920.0f, 1080.0f);
	float sc = pUI ? std::min(pUI->ScaleX(1.0f), pUI->ScaleY(1.0f)) : 1.0f;
	if (sc <= 0.0f) sc = 1.0f;
	g.sc = sc;

	// Khớp hàng ngang & kích thước với [Chat] [Mic] [Map]
	g.toggleRadius = ds.y * 0.029f;
	g.toggleCenter = ImVec2(ds.x * 0.190f, ds.y * 0.046f);

	// Bảng kính mờ 3x3 xổ dọc ngay bên dưới cụm nút trên-trái
	const float pad = 8.0f * sc;
	const float gap = 6.0f * sc;
	const float cellW = std::max(46.0f * sc, ds.x * 0.042f);
	const float cellH = std::max(28.0f * sc, ds.y * 0.042f);

	const float panelW = pad * 2.0f + cellW * kCols + gap * (kCols - 1);
	const float panelH = pad * 2.0f + cellH * kRows + gap * (kRows - 1);

	float panelX = std::max(8.0f * sc, g.toggleCenter.x - panelW + g.toggleRadius);
	float panelY = g.toggleCenter.y + g.toggleRadius + 8.0f * sc;

	g.panelMin = ImVec2(panelX, panelY);
	g.panelMax = ImVec2(panelX + panelW, panelY + panelH);

	for (int i = 0; i < kBtnCount; ++i)
	{
		int col = i % kCols;
		int row = i / kCols;
		float x = panelX + pad + col * (cellW + gap);
		float y = panelY + pad + row * (cellH + gap);
		g.cellMin[i] = ImVec2(x, y);
		g.cellMax[i] = ImVec2(x + cellW, y + cellH);
	}

	return g;
}

void ButtonPanel::triggerAction(int idx)
{
	switch (idx)
	{
		case 0: // TAB
			if (pUI && pUI->playertablist())
			{
				if (!pUI->playertablist()->visible())
				{
					pUI->playertablist()->show();
					Tab = 1;
				}
				else
				{
					pUI->playertablist()->setVisible(false);
					Tab = 0;
				}
			}
			break;

		case 1: // ESC
			if (pNetGame && pNetGame->GetTextDrawPool())
			{
				pNetGame->GetTextDrawPool()->SetSelectState(false, 0);
			}
			break;

		case 2: // ALT
			LocalPlayerKeys.bKeys[ePadKeys::KEY_WALK] = true;
			break;

		case 3: // H / D/B
			LocalPlayerKeys.bKeys[ePadKeys::KEY_CTRL_BACK] = true;
			break;

		case 4: // F
			LocalPlayerKeys.bKeys[ePadKeys::KEY_SECONDARY_ATTACK] = true;
			break;

		case 5: // G
			bNeedEnterVehicle = true;
			break;

		case 6: // Y
			LocalPlayerKeys.bKeys[ePadKeys::KEY_YES] = true;
			break;

		case 7: // N
			LocalPlayerKeys.bKeys[ePadKeys::KEY_NO] = true;
			break;

		case 8: // 2
			LocalPlayerKeys.bKeys[ePadKeys::KEY_SUBMISSION] = true;
			break;

		default:
			break;
	}
}

void ButtonPanel::draw(ImGuiRenderer* renderer)
{
	if (!renderer || !renderer->m_drawList || !pUI) return;
	if (pUI->dialog()->visible() || pUI->keyboard()->visible() || pUI->playertablist()->visible())
		return;

	float dt = ImGui::GetIO().DeltaTime;
	if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;

	// Animation mở/đóng nhanh 0.14s, mượt và không tốn tài nguyên
	float target = OpenButton ? 1.0f : 0.0f;
	float speed = 1.0f / 0.14f;
	if (m_openAnim < target)
		m_openAnim = std::min(target, m_openAnim + dt * speed);
	else if (m_openAnim > target)
		m_openAnim = std::max(target, m_openAnim - dt * speed);

	PanelGeometry g = computeGeometry();
	float sc = g.sc;
	ImDrawList* dl = renderer->m_drawList;

	// Đồng bộ khung chứa của widget để hooks.cpp chặn chạm xuyên xuống game
	if (OpenButton || m_openAnim > 0.05f)
	{
		float minX = std::min(g.toggleCenter.x - g.toggleRadius, g.panelMin.x);
		float minY = g.toggleCenter.y - g.toggleRadius;
		float maxX = std::max(g.toggleCenter.x + g.toggleRadius, g.panelMax.x);
		float maxY = g.panelMax.y;
		this->setPosition(ImVec2(minX, minY));
		this->setSize(ImVec2(maxX - minX, maxY - minY));
	}
	else
	{
		float r = g.toggleRadius;
		this->setPosition(ImVec2(g.toggleCenter.x - r, g.toggleCenter.y - r));
		this->setSize(ImVec2(r * 2.0f, r * 2.0f));
	}

	// 1. Nút tròn kính mờ [>>] / [×] đồng bộ với [Chat] [Mic] [Map]
	bool toggleDown = (m_pressedIdx == -2);
	ImU32 circleFill = toggleDown
		? IM_COL32(255, 255, 255, 42)
		: (OpenButton ? IM_COL32(28, 36, 50, 175) : IM_COL32(15, 20, 30, 125));
	ImU32 circleBorder = OpenButton ? IM_COL32(255, 255, 255, 220) : IM_COL32(255, 255, 255, 165);

	dl->AddCircleFilled(g.toggleCenter, g.toggleRadius, circleFill, 28);
	dl->AddCircle(g.toggleCenter, g.toggleRadius, circleBorder, 28, std::max(1.2f, 1.5f * sc));

	// Vẽ icon vector mũi tên đôi (>> khi đóng, << khi mở) sắc nét
	float s = g.toggleRadius * 0.34f;
	float lt = std::max(1.4f, 1.6f * sc);
	ImU32 icoCol = IM_COL32(245, 248, 255, 235);

	if (!OpenButton)
	{
		// >>
		for (int k = 0; k < 2; ++k)
		{
			float ox = (k == 0) ? -s * 0.55f : s * 0.25f;
			ImVec2 top(g.toggleCenter.x + ox, g.toggleCenter.y - s * 0.78f);
			ImVec2 mid(g.toggleCenter.x + ox + s * 0.72f, g.toggleCenter.y);
			ImVec2 bot(g.toggleCenter.x + ox, g.toggleCenter.y + s * 0.78f);
			dl->AddLine(top, mid, icoCol, lt);
			dl->AddLine(mid, bot, icoCol, lt);
		}
	}
	else
	{
		// × (đóng menu)
		float cs = s * 0.72f;
		dl->AddLine(
			ImVec2(g.toggleCenter.x - cs, g.toggleCenter.y - cs),
			ImVec2(g.toggleCenter.x + cs, g.toggleCenter.y + cs),
			icoCol, lt);
		dl->AddLine(
			ImVec2(g.toggleCenter.x + cs, g.toggleCenter.y - cs),
			ImVec2(g.toggleCenter.x - cs, g.toggleCenter.y + cs),
			icoCol, lt);
	}

	// 2. Bảng kính mờ 3x3 xổ xuống bên dưới
	if (m_openAnim <= 0.01f) return;

	float eased = easeOutCubic(m_openAnim);
	float slideY = (1.0f - eased) * (-8.0f * sc);
	float alpha = eased;
	float rounding = 12.0f * sc;

	ImVec2 pMin(g.panelMin.x, g.panelMin.y + slideY);
	ImVec2 pMax(g.panelMax.x, g.panelMax.y + slideY);

	// Bóng đổ + nền kính mờ tối + viền sáng mảnh
	dl->AddRectFilled(
		ImVec2(pMin.x - 1.5f * sc, pMin.y + 3.0f * sc),
		ImVec2(pMax.x + 1.5f * sc, pMax.y + 5.0f * sc),
		scaleAlpha(IM_COL32(0, 0, 0, 75), alpha),
		rounding + 1.5f * sc,
		kRoundAll);

	dl->AddRectFilled(
		pMin, pMax,
		scaleAlpha(IM_COL32(16, 19, 25, 188), alpha),
		rounding,
		kRoundAll);

	dl->AddRect(
		pMin, pMax,
		scaleAlpha(IM_COL32(255, 255, 255, 55), alpha),
		rounding,
		kRoundAll,
		std::max(1.0f, 1.1f * sc));

	bool inVeh = (pGame && pGame->FindPlayerPed() && pGame->FindPlayerPed()->IsInVehicle());
	const char* labels[kBtnCount] = {
		"TAB", "ESC", "ALT",
		inVeh ? "D/B" : "H", "F", "G",
		"Y", "N", "2"
	};

	float fontSz = UISettings::fontSize() * 0.34f;
	float cellRound = 7.0f * sc;

	for (int i = 0; i < kBtnCount; ++i)
	{
		ImVec2 cMin(g.cellMin[i].x, g.cellMin[i].y + slideY);
		ImVec2 cMax(g.cellMax[i].x, g.cellMax[i].y + slideY);

		bool pressed = (m_pressedIdx == i);
		ImU32 bg = pressed ? IM_COL32(255, 255, 255, 58) : IM_COL32(255, 255, 255, 18);
		ImU32 bd = pressed ? IM_COL32(255, 255, 255, 145) : IM_COL32(255, 255, 255, 48);

		dl->AddRectFilled(cMin, cMax, scaleAlpha(bg, alpha), cellRound, kRoundAll);
		dl->AddRect(cMin, cMax, scaleAlpha(bd, alpha), cellRound, kRoundAll, std::max(1.0f, 1.0f * sc));

		std::string txt(labels[i]);
		ImVec2 tsz = renderer->calculateTextSize(txt, fontSz);
		ImVec2 tpos(
			cMin.x + ((cMax.x - cMin.x) - tsz.x) * 0.5f,
			cMin.y + ((cMax.y - cMin.y) - tsz.y) * 0.5f);

		ImColor tcol(245, 248, 255, static_cast<int>(240.0f * alpha));
		renderer->drawText(tpos, tcol, txt, false, fontSz);
	}
}

void ButtonPanel::touchEvent(const ImVec2& pos, TouchType type)
{
	if (!visible() || !pUI) return;
	if (pUI->dialog()->visible() || pUI->keyboard()->visible() || pUI->playertablist()->visible())
		return;

	PanelGeometry g = computeGeometry();

	if (type == TouchType::push)
	{
		if (pointInCircle(pos, g.toggleCenter, g.toggleRadius * 1.15f))
		{
			m_pressedIdx = -2;
			return;
		}

		if (OpenButton)
		{
			for (int i = 0; i < kBtnCount; ++i)
			{
				if (pointInRect(pos, g.cellMin[i], g.cellMax[i]))
				{
					m_pressedIdx = i;
					return;
				}
			}
		}
		return;
	}

	if (type == TouchType::pop)
	{
		int prev = m_pressedIdx;
		m_pressedIdx = -1;

		if (prev == -2 && pointInCircle(pos, g.toggleCenter, g.toggleRadius * 1.25f))
		{
			OpenButton = !OpenButton;
			return;
		}

		if (OpenButton && prev >= 0 && prev < kBtnCount &&
			pointInRect(pos, g.cellMin[prev], g.cellMax[prev]))
		{
			triggerAction(prev);
			return;
		}
	}
}

bool ButtonPanel::pointInRect(const ImVec2& p, const ImVec2& rMin, const ImVec2& rMax)
{
	return p.x >= rMin.x && p.x <= rMax.x && p.y >= rMin.y && p.y <= rMax.y;
}

bool ButtonPanel::pointInCircle(const ImVec2& p, const ImVec2& c, float r)
{
	float dx = p.x - c.x;
	float dy = p.y - c.y;
	return (dx * dx + dy * dy) <= (r * r);
}