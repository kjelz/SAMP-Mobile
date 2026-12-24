#include "../../main.h"
#include "..//gui.h"
#include "button.h"
#include <algorithm>

extern bool OpenButton;
extern UI* pUI;

Button::Button(const std::string& caption, float font_size)
{
        m_callback = nullptr;

        m_label = new Label(caption, ImColor(1.0f, 1.0f, 1.0f), false, font_size);
        this->addChild(m_label);

        m_color = UISettings::buttonColor();
        m_colorFocused = UISettings::buttonFocusedColor();
}

void Button::performLayout()
{
        float padding = UISettings::padding();

        m_label->performLayout();
        this->setSize(m_label->size() + ImVec2(padding * 2, padding / 2 * 2));

        m_label->setPosition((size() - m_label->size()) / 2);
}

void Button::draw(ImGuiRenderer* renderer)
{
        renderer->drawRect(absolutePosition(), absolutePosition() + size(),
                focused() ? m_colorFocused : m_color, true);

        //Outline
        renderer->drawRect(absolutePosition() + ImVec2(UISettings::outlineSize(), UISettings::outlineSize()),
                (absolutePosition() + size()) - ImVec2(UISettings::outlineSize(), UISettings::outlineSize()),
                ImColor(0.287f, 0.287f, 0.287f, 0.890f)/*ImColor(0xF5, 0x91, 0x32)*/, false, UISettings::outlineSize());

        Widget::draw(renderer);
}

void Button::touchPopEvent()
{
        if (m_callback) m_callback();
}


//============== Custom Button=========================//
CButton::CButton(const std::string& caption, float font_size)
{
        m_callback = nullptr;

        m_label = new Label(caption, ImColor(1.0f, 1.0f, 1.0f), false, font_size);
        this->addChild(m_label);

        m_color = UISettings::buttonColor();
        m_colorFocused = UISettings::buttonFocusedColor();
}

void CButton::performLayout()
{
        float padding = UISettings::padding();

        m_label->performLayout();
        this->setSize(m_label->size() + ImVec2(padding * 2, padding / 2 * 2));

        m_label->setPosition((size() - m_label->size()) / 2);
}

void CButton::draw(ImGuiRenderer* renderer)
{
        if (OpenButton == false) return;

        renderer->drawRect(absolutePosition(), absolutePosition() + size(),
                focused() ? m_colorFocused : m_color, true);


        renderer->drawRect(absolutePosition() + ImVec2(UISettings::outlineSize(), UISettings::outlineSize()),
                (absolutePosition() + size()) - ImVec2(UISettings::outlineSize(), UISettings::outlineSize()),
                ImColor(0x64, 0x95, 0xED)/*ImColor(0, 0, 0, 200)*/, false, UISettings::outlineSize());

        Widget::draw(renderer);
}

void CButton::touchPopEvent()
{
        if (m_callback) m_callback();
}
//=======================================//

//======== >> Button ====================//
OButton::OButton(const std::string& caption, float font_size)
{
        m_callback = nullptr;

        m_label = new Label(caption, ImColor(1.0f, 1.0f, 1.0f), false, font_size);
        this->addChild(m_label);

        m_color = UISettings::buttonColor();
        m_colorFocused = UISettings::buttonFocusedColor();
}

void OButton::performLayout()
{
        float padding = UISettings::padding();

        m_label->performLayout();
        float d = pUI ? (pUI->displaySize().y * 0.060f) : (padding * 3.8f);
        this->setSize(ImVec2(d, d));

        m_label->setPosition((size() - m_label->size()) / 2);
}

void OButton::draw(ImGuiRenderer* renderer)
{
        if (OpenButton == true)
        {
                //Set >> to hide position
                this->setPosition(ImVec2(-150.0f, -150.0f));
                return;
        }

        if (pUI && pUI->displaySize().y > 0.0f)
        {
                float d = pUI->displaySize().y * 0.060f;
                this->setSize(ImVec2(d, d));
        }

        if (renderer && renderer->m_drawList)
        {
                ImVec2 pos = absolutePosition();
                ImVec2 sz = size();
                float r = std::min(sz.x, sz.y) * 0.5f;
                ImVec2 c(pos.x + r, pos.y + r);

                ImColor bgCol = focused() ? ImColor(15, 20, 30, 180) : ImColor(15, 20, 30, 120);
                ImColor bdCol = focused() ? ImColor(255, 255, 255, 225) : ImColor(255, 255, 255, 165);
                ImColor icoCol(255, 255, 255, focused() ? 255 : 225);

                renderer->m_drawList->AddCircleFilled(c, r, bgCol, 32);
                renderer->m_drawList->AddCircle(c, r, bdCol, 32, 1.5f);

                // Icon >> nét mảnh cân giữa hình tròn
                float s = r * 0.30f;
                float gap = r * 0.16f;
                float t = 1.6f;

                renderer->m_drawList->AddLine(ImVec2(c.x - gap - s * 0.45f, c.y - s), ImVec2(c.x - gap + s * 0.45f, c.y), icoCol, t);
                renderer->m_drawList->AddLine(ImVec2(c.x - gap + s * 0.45f, c.y), ImVec2(c.x - gap - s * 0.45f, c.y + s), icoCol, t);

                renderer->m_drawList->AddLine(ImVec2(c.x + gap - s * 0.45f, c.y - s), ImVec2(c.x + gap + s * 0.45f, c.y), icoCol, t);
                renderer->m_drawList->AddLine(ImVec2(c.x + gap + s * 0.45f, c.y), ImVec2(c.x + gap - s * 0.45f, c.y + s), icoCol, t);
        }

        //Set >> to position
        this->setPosition(ImVec2(15.0f, 15.0f));
}

void OButton::touchPopEvent()
{
        if (m_callback) m_callback();
}
//======================================//