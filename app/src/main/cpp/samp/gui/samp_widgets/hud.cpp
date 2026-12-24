#include "hud.h"
#include "../../main.h"
#include "../gui.h"
#include "../../game/game.h"
#include "../../game/util.h"
#include "../../net/netgame.h"
#include "util/CUtil.h"
#include <cstdio>
#include <cmath>
#include <algorithm>

extern UI* pUI;
extern CNetGame* pNetGame;
extern CGame* pGame;

CustomHUD::CustomHUD()
{
    for (int i = 0; i < 47; ++i) m_weaponTex[i] = nullptr;
}

void CustomHUD::loadTextures()
{
    if (m_texturesLoaded) return;
    m_texturesLoaded = true;

    // Đặt ảnh PNG tên "serverlogo" và "gun_0".."gun_46" vào database texture "samp" (samp.txd)
    m_logoTex = (RwTexture*)CUtil::LoadTextureFromDB("samp", "serverlogo");

    char texName[24];
    for (int i = 0; i < 47; ++i)
    {
        snprintf(texName, sizeof(texName), "gun_%d", i);
        m_weaponTex[i] = (RwTexture*)CUtil::LoadTextureFromDB("samp", texName);
    }
}

std::string CustomHUD::formatMoney(int64_t amount)
{
    bool neg = amount < 0;
    uint64_t absVal = neg ? (uint64_t)(-amount) : (uint64_t)amount;

    char raw[32];
    snprintf(raw, sizeof(raw), "%llu", (unsigned long long)absVal);

    std::string s(raw);
    std::string out;
    int count = 0;
    for (int i = (int)s.size() - 1; i >= 0; --i)
    {
        if (count > 0 && count % 3 == 0) out.push_back('.');
        out.push_back(s[i]);
        count++;
    }
    std::reverse(out.begin(), out.end());
    return std::string(neg ? "-$" : "$") + out + ".00";
}

const char* CustomHUD::getWeaponName(uint8_t id)
{
    switch (id)
    {
        case 0:  return "FIST";
        case 1:  return "KNUCKLES";
        case 4:  return "KNIFE";
        case 5:  return "BAT";
        case 22: return "9MM";
        case 23: return "SILENCED";
        case 24: return "DEAGLE";
        case 25: return "SHOTGUN";
        case 26: return "SAWN-OFF";
        case 27: return "SPAS-12";
        case 28: return "UZI";
        case 29: return "MP5";
        case 30: return "AK-47";
        case 31: return "M4";
        case 32: return "TEC-9";
        case 33: return "RIFLE";
        case 34: return "SNIPER";
        default: return "WEAPON";
    }
}

void CustomHUD::drawIconUser(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col)
{
    if (!r->m_drawList) return;
    r->m_drawList->AddCircleFilled(ImVec2(p.x + s * 0.5f, p.y + s * 0.30f), s * 0.24f, col);
    r->m_drawList->AddRectFilled(ImVec2(p.x + s * 0.14f, p.y + s * 0.58f),
                                 ImVec2(p.x + s * 0.86f, p.y + s * 0.96f), col, s * 0.22f);
}

void CustomHUD::drawIconCard(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col)
{
    if (!r->m_drawList) return;
    r->m_drawList->AddRectFilled(ImVec2(p.x, p.y + s * 0.18f),
                                 ImVec2(p.x + s, p.y + s * 0.86f), col, s * 0.15f);
    r->m_drawList->AddRectFilled(ImVec2(p.x + s * 0.12f, p.y + s * 0.36f),
                                 ImVec2(p.x + s * 0.88f, p.y + s * 0.48f), ImColor(20, 20, 24, 220), 0.0f);
}

void CustomHUD::drawIconWallet(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col)
{
    if (!r->m_drawList) return;
    r->m_drawList->AddRectFilled(ImVec2(p.x, p.y + s * 0.16f),
                                 ImVec2(p.x + s, p.y + s * 0.88f), col, s * 0.15f);
    r->m_drawList->AddCircleFilled(ImVec2(p.x + s * 0.72f, p.y + s * 0.52f), s * 0.13f, ImColor(20, 20, 24, 220));
}

void CustomHUD::drawIconSignal(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col)
{
    if (!r->m_drawList) return;
    float w = s * 0.22f;
    float gap = s * 0.10f;
    r->m_drawList->AddRectFilled(ImVec2(p.x, p.y + s * 0.62f),
                                 ImVec2(p.x + w, p.y + s * 0.94f), col, 1.0f);
    r->m_drawList->AddRectFilled(ImVec2(p.x + w + gap, p.y + s * 0.38f),
                                 ImVec2(p.x + w * 2 + gap, p.y + s * 0.94f), col, 1.0f);
    r->m_drawList->AddRectFilled(ImVec2(p.x + (w + gap) * 2, p.y + s * 0.12f),
                                 ImVec2(p.x + w * 3 + gap * 2, p.y + s * 0.94f), col, 1.0f);
}

void CustomHUD::drawIconAmmo(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col)
{
    if (!r->m_drawList) return;
    r->m_drawList->AddRectFilled(ImVec2(p.x + s * 0.22f, p.y + s * 0.10f),
                                 ImVec2(p.x + s * 0.78f, p.y + s * 0.92f), col, s * 0.10f);
    r->m_drawList->AddLine(ImVec2(p.x + s * 0.22f, p.y + s * 0.34f),
                           ImVec2(p.x + s * 0.78f, p.y + s * 0.34f), ImColor(20, 20, 24, 200), 1.0f);
}

void CustomHUD::drawFallbackLogo(ImGuiRenderer* r, const ImVec2& pos, float size)
{
    if (!r->m_drawList) return;
    const ImColor white(255, 255, 255, 255);
    float cx = pos.x + size * 0.5f;
    // Khối chữ T/mũi tên tối giản giống layout mẫu khi chưa có file serverlogo
    r->m_drawList->AddTriangleFilled(
        ImVec2(pos.x + size * 0.06f, pos.y + size * 0.10f),
        ImVec2(pos.x + size * 0.94f, pos.y + size * 0.10f),
        ImVec2(cx, pos.y + size * 0.42f), white);
    r->m_drawList->AddTriangleFilled(
        ImVec2(cx, pos.y + size * 0.22f),
        ImVec2(pos.x + size * 0.76f, pos.y + size * 0.66f),
        ImVec2(pos.x + size * 0.24f, pos.y + size * 0.66f), white);
    r->m_drawList->AddTriangleFilled(
        ImVec2(cx, pos.y + size * 0.56f),
        ImVec2(pos.x + size * 0.64f, pos.y + size * 0.78f),
        ImVec2(pos.x + size * 0.36f, pos.y + size * 0.78f), white);
    r->m_drawList->AddTriangleFilled(
        ImVec2(pos.x + size * 0.36f, pos.y + size * 0.78f),
        ImVec2(pos.x + size * 0.64f, pos.y + size * 0.78f),
        ImVec2(cx, pos.y + size * 0.94f), white);
}

void CustomHUD::draw(ImGuiRenderer* renderer)
{
    if (!pUI || !pNetGame || !pGame || !renderer) return;
    if (pUI->dialog()->visible() || pUI->keyboard()->visible() || pUI->playertablist()->visible())
        return;

    CPlayerPool* pPool = pNetGame->GetPlayerPool();
    CPlayerPed* pPed = pGame->FindPlayerPed();
    if (!pPool || !pPed) return;

    loadTextures();

    // Tỉ lệ theo độ phân giải màn hình (chuẩn 1920x1080)
    float sx = pUI->ScaleX(1.0f);
    float sy = pUI->ScaleY(1.0f);
    float sc = std::min(sx, sy);

    const ImColor colAccent(230, 30, 77, 255);    // Đỏ crimson #E61E4D
    const ImColor colLabel(185, 185, 195, 225);   // Xám sáng
    const ImColor colValue(255, 255, 255, 255);   // Trắng rõ
    const ImColor colDivider(255, 255, 255, 160); // Vạch dọc ngăn súng & đạn

    float fsLabel = 19.0f * sc;
    float fsValue = 28.0f * sc;
    float fsAmmoBig = 36.0f * sc;
    float iconSz = 16.0f * sc;
    float gap = 28.0f * sc;
    float marginRight = 36.0f * sc;
    float marginTop = 28.0f * sc;
    float logoSz = 112.0f * sc;

    auto textW = [](const std::string& t, float fs) -> float {
        ImVec2 sz = ImGui::CalcTextSize(t.c_str());
        float base = ImGui::GetFontSize();
        return base > 0.0f ? sz.x * (fs / base) : sz.x;
    };

    // Lấy dữ liệu thật từ client
    int localId = pPool->GetLocalPlayerID();
    int ping = pPool->GetLocalPlayerPing();
    int money = pGame->GetLocalMoney();

    int onlineCount = 1; // tính cả bản thân
    for (int i = 0; i < MAX_PLAYERS; ++i)
    {
        if (i != localId && pPool->GetSlotState(i))
            onlineCount++;
    }

    uint8_t wepId = pPed->GetCurrentWeapon();
    uint32_t clipAmmo = 0;
    uint32_t reserveAmmo = 0;
    CWeapon* pSlot = pPed->GetCurrentWeaponSlot();
    if (pSlot && wepId > 1)
    {
        clipAmmo = pSlot->dwAmmoInClip;
        reserveAmmo = (pSlot->dwAmmo > pSlot->dwAmmoInClip) ? (pSlot->dwAmmo - pSlot->dwAmmoInClip) : 0;
    }

    char bufId[16], bufPlayers[24], bufPing[24], bufClip[16], bufReserve[16];
    snprintf(bufId, sizeof(bufId), "%d", localId);
    snprintf(bufPlayers, sizeof(bufPlayers), "%d/%d", onlineCount, m_maxPlayers);
    snprintf(bufPing, sizeof(bufPing), "%dms", ping);
    snprintf(bufClip, sizeof(bufClip), "%u", clipAmmo);
    snprintf(bufReserve, sizeof(bufReserve), "%u", reserveAmmo);

    std::string strMoney = formatMoney(money);
    std::string strBank = formatMoney(m_bank);

    // Mốc phải của vùng text (bên trái Logo)
    float rightEdge = pUI->displaySize().x - marginRight;
    float logoX = rightEdge - logoSz;
    float logoY = marginTop;
    float textRight = logoX - 24.0f * sc;

    // Vẽ Logo server
    if (m_logoTex && m_logoTex->raster)
        renderer->drawImage(ImVec2(logoX, logoY), ImVec2(logoX + logoSz, logoY + logoSz), (ImTextureID)m_logoTex->raster);
    else
        drawFallbackLogo(renderer, ImVec2(logoX, logoY), logoSz);

    // Helper vẽ 1 cột: nhãn + icon đỏ nhỏ phía trên, giá trị to phía dưới (căn phải)
    auto drawStat = [&](float colRight, float y, const char* label, const std::string& val, int iconType)
    {
        float lw = textW(label, fsLabel);
        float vw = textW(val, fsValue);
        float labelX = colRight - iconSz - 6.0f * sc - lw;
        float iconX = colRight - iconSz;

        renderer->drawText(ImVec2(labelX, y), colLabel, label, true, fsLabel);
        ImVec2 ip(iconX, y + 1.0f * sc);
        if (iconType == 0) drawIconUser(renderer, ip, iconSz, colAccent);
        else if (iconType == 1) drawIconCard(renderer, ip, iconSz, colAccent);
        else if (iconType == 2) drawIconWallet(renderer, ip, iconSz, colAccent);
        else if (iconType == 3) drawIconSignal(renderer, ip, iconSz, colAccent);

        renderer->drawText(ImVec2(colRight - vw, y + fsLabel + 2.0f * sc), colValue, val, true, fsValue);

        return std::max(lw + iconSz + 6.0f * sc, vw);
    };

    // --- HÀNG 1: ID | BANK | MONEY ---
    float row1Y = marginTop;
    float curX = textRight;
    float wMoney = drawStat(curX, row1Y, "MONEY", strMoney, 2); curX -= wMoney + gap;
    float wBank  = drawStat(curX, row1Y, "BANK",  strBank,  1); curX -= wBank + gap;
    drawStat(curX, row1Y, "ID", bufId, 0);

    // --- HÀNG 2: JOB | PLAYERS | PING ---
    float row2Y = row1Y + fsLabel + fsValue + 16.0f * sc;
    curX = textRight;
    float wPing    = drawStat(curX, row2Y, "PING",    bufPing,    3); curX -= wPing + gap;
    float wPlayers = drawStat(curX, row2Y, "PLAYERS", bufPlayers, 0); curX -= wPlayers + gap;
    drawStat(curX, row2Y, "JOB", m_job, 0);

    // --- HÀNG 3: Ảnh súng | vạch | Đạn dự trữ / Đạn băng ---
    float row3Y = logoY + logoSz + 18.0f * sc;
    if (wepId > 1)
    {
        float resW = textW(bufReserve, fsLabel) + iconSz + 5.0f * sc;
        float clipW = textW(bufClip, fsAmmoBig);
        float ammoBlockW = std::max(resW, clipW);

        // Đạn dự trữ + icon đạn đỏ (phía trên)
        renderer->drawText(ImVec2(rightEdge - iconSz - 5.0f * sc - textW(bufReserve, fsLabel), row3Y),
                           colLabel, bufReserve, true, fsLabel);
        drawIconAmmo(renderer, ImVec2(rightEdge - iconSz, row3Y + 1.0f * sc), iconSz, colAccent);

        // Đạn trong băng (to trắng phía dưới)
        renderer->drawText(ImVec2(rightEdge - clipW, row3Y + fsLabel + 1.0f * sc),
                           colValue, bufClip, true, fsAmmoBig);

        // Vạch dọc |
        float divX = rightEdge - ammoBlockW - 14.0f * sc;
        renderer->drawLine(ImVec2(divX, row3Y + 2.0f * sc),
                           ImVec2(divX, row3Y + fsLabel + fsAmmoBig + 2.0f * sc), colDivider, 2.0f * sc);

        // Ảnh súng bên trái vạch dọc
        float gunH = 54.0f * sc;
        float gunW = 148.0f * sc;
        float gunX = divX - 16.0f * sc - gunW;
        float gunY = row3Y + ((fsLabel + fsAmmoBig) - gunH) * 0.5f;

        if (wepId < 47 && m_weaponTex[wepId] && m_weaponTex[wepId]->raster)
            renderer->drawImage(ImVec2(gunX, gunY), ImVec2(gunX + gunW, gunY + gunH), (ImTextureID)m_weaponTex[wepId]->raster);
        else
        {
            const char* wName = getWeaponName(wepId);
            float nw = textW(wName, fsValue);
            renderer->drawText(ImVec2(divX - 16.0f * sc - nw, row3Y + fsLabel), colValue, wName, true, fsValue);
        }
    }
    else
    {
        // Tay không / cận chiến
        float gunH = 50.0f * sc;
        float gunW = 50.0f * sc;
        if (wepId < 47 && m_weaponTex[wepId] && m_weaponTex[wepId]->raster)
            renderer->drawImage(ImVec2(rightEdge - gunW, row3Y), ImVec2(rightEdge, row3Y + gunH), (ImTextureID)m_weaponTex[wepId]->raster);
    }

    // --- KHUNG VIỀN MINIMAP CHỮ NHẬT GTA 5 (khớp GetMiniRadarRect trong hooks.cpp) ---
    if (renderer->m_drawList)
    {
        ImVec2 ds = pUI->displaySize();
        float rx = ds.x * 0.020f;
        float ry = ds.y * 0.720f;
        float rw = ds.x * 0.165f;
        float rh = ds.y * 0.235f;

        ImVec2 pMin(rx, ry);
        ImVec2 pMax(rx + rw, ry + rh);
        float rounding = 4.0f * sc;

        // Viền tối ngoài tạo độ nổi
        renderer->m_drawList->AddRect(
            ImVec2(pMin.x - 1.5f * sc, pMin.y - 1.5f * sc),
            ImVec2(pMax.x + 1.5f * sc, pMax.y + 1.5f * sc),
            ImColor(0, 0, 0, 175), rounding, 0, 3.0f * sc);

        // Viền trắng mỏng bên trong
        renderer->m_drawList->AddRect(
            pMin, pMax,
            ImColor(255, 255, 255, 215), rounding, 0, 1.5f * sc);
    }
}