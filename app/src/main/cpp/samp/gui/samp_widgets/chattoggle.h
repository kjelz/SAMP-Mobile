#pragma once

class ChatToggleButton : public Button
{
public:
    ChatToggleButton();
    void draw(ImGuiRenderer* renderer) override;
    void touchPopEvent() override;
};