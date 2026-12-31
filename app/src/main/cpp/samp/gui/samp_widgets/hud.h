#pragma once

#include <string>
#include <cstdint>
#include "../imguirenderer.h"
#include "../widget.h"

struct RwTexture;
struct RwRaster;

class CustomHUD : public Widget
{
public:
    CustomHUD();

    void draw(ImGuiRenderer* renderer) override;

    // Dùng để đồng bộ từ server NGG ở Giai đoạn 2
    void setBank(int64_t amount) { m_bank = amount; }
    void setJob(const std::string& job) { m_job = job; }
    void setMaxPlayers(int maxPlayers) { m_maxPlayers = maxPlayers; }

private:
    static std::string formatMoney(int64_t amount);
    static const char* getWeaponName(uint8_t weaponId);

    void loadTextures();
    bool loadLogoFromAssets();
    void drawSpeedometer(ImGuiRenderer* renderer, float sc);
    void drawIconUser(ImGuiRenderer* renderer, const ImVec2& pos, float size, const ImColor& col);
    void drawIconCard(ImGuiRenderer* renderer, const ImVec2& pos, float size, const ImColor& col);
    void drawIconWallet(ImGuiRenderer* renderer, const ImVec2& pos, float size, const ImColor& col);
    void drawIconSignal(ImGuiRenderer* renderer, const ImVec2& pos, float size, const ImColor& col);
    void drawIconAmmo(ImGuiRenderer* renderer, const ImVec2& pos, float size, const ImColor& col);
    void drawFallbackLogo(ImGuiRenderer* renderer, const ImVec2& pos, float size);

private:
    bool m_texturesLoaded = false;
    RwTexture* m_logoTex = nullptr;
    RwRaster* m_logoRaster = nullptr;
    RwTexture* m_weaponTex[47] = { nullptr };

    int64_t m_bank = 0;
    std::string m_job = "CITIZEN";
    int m_maxPlayers = 128;

    float m_smoothRpm = 0.08f;
    float m_smoothSpeed = 0.0f;
    float m_smoothBoost = 0.0f;
    float m_smoothHealth = 1.0f;
};
class WeaponHudButton : public Widget
{
public:
    WeaponHudButton();
    void draw(ImGuiRenderer* renderer) override;
    void touchPopEvent() override;
private:
    RwTexture* getWeaponTex(uint8_t id);
    static uint32_t getMaxClip(uint8_t id);
    RwTexture* m_weaponTex[47] = { nullptr };
    bool m_texTried[47] = { false };
};
