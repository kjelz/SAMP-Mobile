#pragma once

#include <string>

class ButtonPanel : public Layout
{
public:
	ButtonPanel();

	virtual void draw(ImGuiRenderer* renderer) override;
	virtual void touchEvent(const ImVec2& pos, TouchType type) override;

	// Giữ nguyên biến công khai để hooks.cpp gọi setCaption("D/B") / ("H") không lỗi
	CButton* m_bH;

private:
	struct PanelGeometry
	{
		ImVec2 toggleCenter;
		float toggleRadius;
		ImVec2 panelMin;
		ImVec2 panelMax;
		ImVec2 cellMin[9];
		ImVec2 cellMax[9];
		float sc;
	};

	PanelGeometry computeGeometry() const;
	void triggerAction(int idx);
	static bool pointInRect(const ImVec2& p, const ImVec2& rMin, const ImVec2& rMax);
	static bool pointInCircle(const ImVec2& p, const ImVec2& c, float r);

	float m_openAnim;
	int m_pressedIdx; // -1: none, -2: toggle button, 0..8: 9 phím tắt
};