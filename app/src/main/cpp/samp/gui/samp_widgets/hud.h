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
};