$ErrorActionPreference = "Stop"
$root = "D:\SAMP-Mobile-2.10\app\src\main\cpp\samp"

# 1. Tao file header gps_route.h (tuyen duong tim GTA V 60 FPS + tu cat doan da di qua)
$gpsHeader = @'
#pragma once
#include <vector>
#include <mutex>
#include <cmath>
#include <algorithm>

struct GpsRoutePoint {
    float x;
    float y;
};

struct GpsRouteState {
    std::mutex mtx;
    std::vector<GpsRoutePoint> points;
    size_t cursor = 0;
};

inline GpsRouteState& GpsRoute_GetState() {
    static GpsRouteState s;
    return s;
}

inline void GpsRoute_Set(const std::vector<GpsRoutePoint>& pts) {
    auto& s = GpsRoute_GetState();
    std::lock_guard<std::mutex> lk(s.mtx);
    s.points = pts;
    s.cursor = 0;
}

inline void GpsRoute_Clear() {
    auto& s = GpsRoute_GetState();
    std::lock_guard<std::mutex> lk(s.mtx);
    s.points.clear();
    s.cursor = 0;
}

extern void GetMiniRadarRect(float& rx, float& ry, float& rw, float& rh);
extern bool GpsRoute_WorldToRadar(float wx, float wy, float& outX, float& outY);

#ifdef IMGUI_VERSION
inline void GpsRoute_DrawOnImGui(ImDrawList* dl, float sc) {
    if (!dl) return;

    std::vector<GpsRoutePoint> pts;
    size_t cur = 0;
    {
        auto& s = GpsRoute_GetState();
        std::lock_guard<std::mutex> lk(s.mtx);
        if (s.points.size() < 2) return;
        pts = s.points;
        cur = s.cursor;
    }

    if (cur >= pts.size() - 1) {
        GpsRoute_Clear();
        return;
    }

    float rx, ry, rw, rh;
    GetMiniRadarRect(rx, ry, rw, rh);
    const float cx = rx + rw * 0.5f;
    const float cy = ry + rh * 0.5f;
    const float hw = rw * 0.5f;
    const float hh = rh * 0.5f;

    // Chuyen cac diem con lai sang toa do radar (nguoi choi luon o goc (0, 0))
    std::vector<ImVec2> rad;
    rad.reserve(pts.size() - cur);
    for (size_t i = cur; i < pts.size(); ++i) {
        float ox = 0.0f, oy = 0.0f;
        if (!GpsRoute_WorldToRadar(pts[i].x, pts[i].y, ox, oy)) return;
        rad.push_back(ImVec2(ox, oy));
    }

    // Tu dong xoa dan doan da di qua tai 60 FPS (chieu (0,0) len doan gan nhat phia truoc)
    size_t bestSeg = 0;
    float bestDist2 = 1e9f;
    ImVec2 bestProj = rad[0];
    size_t lookAhead = std::min<size_t>(rad.size() - 1, 14);
    for (size_t i = 0; i < lookAhead; ++i) {
        float ax = rad[i].x, ay = rad[i].y;
        float bx = rad[i + 1].x, by = rad[i + 1].y;
        float abx = bx - ax, aby = by - ay;
        float len2 = abx * abx + aby * aby;
        float t = 0.0f;
        if (len2 > 1e-6f) {
            t = -(ax * abx + ay * aby) / len2;
            if (t < 0.0f) t = 0.0f;
            else if (t > 1.0f) t = 1.0f;
        }
        float px = ax + abx * t;
        float py = ay + aby * t;
        float d2 = px * px + py * py;
        if (d2 < bestDist2) {
            bestDist2 = d2;
            bestSeg = i;
            bestProj = ImVec2(px, py);
        }
    }

    // Neu gan diem dich -> tu xoa tuyen duong
    ImVec2 lastR = rad.back();
    if (lastR.x * lastR.x + lastR.y * lastR.y < 0.0045f) {
        GpsRoute_Clear();
        return;
    }

    std::vector<ImVec2> screenPts;
    screenPts.reserve(rad.size() + 1);

    size_t startIdx = 0;
    if (bestDist2 < 0.18f * 0.18f) {
        if (bestSeg > 0) {
            auto& s = GpsRoute_GetState();
            std::lock_guard<std::mutex> lk(s.mtx);
            if (s.points.size() == pts.size() && cur + bestSeg > s.cursor) {
                s.cursor = cur + bestSeg;
            }
        }
        ImVec2 startR = (bestDist2 < 0.06f * 0.06f) ? ImVec2(0.0f, 0.0f) : bestProj;
        screenPts.push_back(ImVec2(cx + startR.x * hw, cy - startR.y * hh));
        startIdx = bestSeg + 1;
    }

    for (size_t i = startIdx; i < rad.size(); ++i) {
        screenPts.push_back(ImVec2(cx + rad[i].x * hw, cy - rad[i].y * hh));
    }

    if (screenPts.size() < 2) return;

    dl->PushClipRect(ImVec2(rx + 2.0f, ry + 2.0f), ImVec2(rx + rw - 2.0f, ry + rh - 2.0f), true);

    float outerW = std::max(5.5f, 6.8f * sc);
    float innerW = std::max(3.2f, 4.0f * sc);
    dl->AddPolyline(screenPts.data(), (int)screenPts.size(), IM_COL32(22, 10, 42, 225), false, outerW);
    dl->AddPolyline(screenPts.data(), (int)screenPts.size(), IM_COL32(168, 85, 247, 255), false, innerW);

    // Cham tron diem dich
    ImVec2 dest = screenPts.back();
    float dotR = std::max(4.5f, 5.5f * sc);
    dl->AddCircleFilled(dest, dotR, IM_COL32(168, 85, 247, 255), 16);
    dl->AddCircle(dest, dotR, IM_COL32(255, 255, 255, 240), 16, std::max(1.2f, 1.5f * sc));

    dl->PopClipRect();
}
#endif
'@
[System.IO.File]::WriteAllText("$root\game\gps_route.h", $gpsHeader, (New-Object System.Text.UTF8Encoding $false))
Write-Host "[OK] Created gps_route.h"

# 2. Va hooks.cpp: bo static GetMiniRadarRect, them GpsRoute_WorldToRadar, fix nut [Map]
$hooksPath = "$root\game\hooks.cpp"
$hooks = [System.IO.File]::ReadAllText($hooksPath)

$hooks = $hooks.Replace("static void GetMiniRadarRect(float& rx, float& ry, float& rw, float& rh)", "void GetMiniRadarRect(float& rx, float& ry, float& rw, float& rh)")

if ($hooks -notmatch "GpsRoute_WorldToRadar") {
    $helper = @"
bool GpsRoute_WorldToRadar(float wx, float wy, float& outX, float& outY)
{
    CVector2D in(wx, wy), out(0.0f, 0.0f);
    CHook::CallFunction<void>("_ZN6CRadar37TransformRealWorldPointToRadarSpaceER9CVector2DRKS0_", &out, &in);
    outX = out.x;
    outY = out.y;
    return true;
}

void DrawMiniRadarGTA5()
"@
    $hooks = $hooks.Replace("void DrawMiniRadarGTA5()", $helper)
}

$oldRect = @"
            wRadar->m_RectScreen.left   = rx;
            wRadar->m_RectScreen.top    = ry;
            wRadar->m_RectScreen.right  = rx + rw;
            wRadar->m_RectScreen.bottom = ry + rh;

            // Chỉ giữ vùng chạm mở map lớn tại đúng nút tròn [Map] trên-trái
            wRadar->m_RectPaddedScreen.left   = bx - br;
            wRadar->m_RectPaddedScreen.top    = by - br;
            wRadar->m_RectPaddedScreen.right  = bx + br;
            wRadar->m_RectPaddedScreen.bottom = by + br;
"@
$newRect = @"
            float hitR = br * 1.25f;
            wRadar->m_RectScreen.left         = bx - hitR;
            wRadar->m_RectScreen.top          = by - hitR;
            wRadar->m_RectScreen.right        = bx + hitR;
            wRadar->m_RectScreen.bottom       = by + hitR;
            wRadar->m_RectPaddedScreen.left   = bx - hitR;
            wRadar->m_RectPaddedScreen.top    = by - hitR;
            wRadar->m_RectPaddedScreen.right  = bx + hitR;
            wRadar->m_RectPaddedScreen.bottom = by + hitR;
"@
if ($hooks.Contains("wRadar->m_RectScreen.left   = rx;")) {
    $hooks = [regex]::Replace($hooks, "wRadar->m_RectScreen\.left\s*=\s*rx;[\s\S]*?wRadar->m_RectPaddedScreen\.bottom\s*=\s*by \+ br;", $newRect.Trim())
}
$hooks = $hooks.Replace("g_nAllowMapFrames = 12;", "g_nAllowMapFrames = 30;")
[System.IO.File]::WriteAllText($hooksPath, $hooks, (New-Object System.Text.UTF8Encoding $false))
Write-Host "[OK] Patched hooks.cpp"

# 3. Va netgame.cpp: them Packet 220 action = 4 nhan mang toa do GPS
$netPath = "$root\net\netgame.cpp"
$net = [System.IO.File]::ReadAllText($netPath)
if ($net -notmatch "gps_route\.h") {
    $net = "#include ""../game/gps_route.h""`r`n" + $net
}
if ($net -notmatch "case 4: // GPS Route") {
    $case4 = @"
                case 4: // GPS Route (uint16 count + count * (float x, float y))
                {
                        uint16_t count = 0;
                        if (!bs.Read(count)) return;
                        if (count == 0) {
                                GpsRoute_Clear();
                                break;
                        }
                        if (count > 512) count = 512;
                        std::vector<GpsRoutePoint> pts;
                        pts.reserve(count);
                        for (uint16_t i = 0; i < count; i++) {
                                float gx = 0.0f, gy = 0.0f;
                                if (!bs.Read(gx) || !bs.Read(gy)) break;
                                pts.push_back({gx, gy});
                        }
                        GpsRoute_Set(pts);
                        break;
                }
"@
    $net = [regex]::Replace($net, "(pJavaWrapper->CefEvalJs\([^\r\n]+\);\s*break;\s*\})", "`$1`r`n$case4")
}
[System.IO.File]::WriteAllText($netPath, $net, (New-Object System.Text.UTF8Encoding $false))
Write-Host "[OK] Patched netgame.cpp"

# 4. Va hud.cpp: goi GpsRoute_DrawOnImGui trong HUD::draw()
$hudPath = "$root\gui\samp_widgets\hud.cpp"
$hud = [System.IO.File]::ReadAllText($hudPath)
if ($hud -notmatch "gps_route\.h") {
    $hud = $hud -replace '(#include\s+"hud\.h")', "`$1`r`n#include ""../../game/gps_route.h"""
}
if ($hud -notmatch "GpsRoute_DrawOnImGui") {
    $hud = $hud.Replace("float bx = ds.x * 0.139f;", "GpsRoute_DrawOnImGui(renderer->m_drawList, sc);`r`n            float bx = ds.x * 0.139f;")
}
[System.IO.File]::WriteAllText($hudPath, $hud, (New-Object System.Text.UTF8Encoding $false))
Write-Host "[OK] Patched hud.cpp"