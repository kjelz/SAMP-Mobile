#include "hud.h"
#include "../../game/gps_route.h"
#include "../../main.h"
#include "../gui.h"
#include "../../game/game.h"
#include "../../game/util.h"
#include "../../game/playerped.h"
#include "../../game/vehicle.h"
#include "../../game/Entity/CVehicleGTA.h"
#include "../../net/netgame.h"
#include "../../java/jniutil.h"
#include "util/CUtil.h"
#include <cstdio>
#include <cmath>
#include <algorithm>

extern UI* pUI;
extern bool IsInGameHUDVisible();
extern CNetGame* pNetGame;
extern CGame* pGame;
extern CJavaWrapper* pJavaWrapper;
extern JavaVM* javaVM;

namespace
{
    constexpr float kPi = 3.14159265f;

    float clampf(float v, float lo, float hi)
    {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }

    // Vẽ 1 ký tự LED 7 thanh: bit 0=A(top), 1=B(TR), 2=C(BR), 3=D(bot), 4=E(BL), 5=F(TL), 6=G(mid)
    void drawSevenSegMask(ImDrawList* dl, float x, float y, float w, float h, int mask,
                          const ImColor& litCol, const ImColor& ghostCol, float thick, bool showGhost)
    {
        float gap = thick * 0.65f;
        float midY = y + h * 0.5f;

        auto seg = [&](int bit, ImVec2 a, ImVec2 b) {
            bool on = (mask & (1 << bit)) != 0;
            if (!on && !showGhost) return;
            if (on)
            {
                ImColor glow(litCol.Value.x, litCol.Value.y, litCol.Value.z, 0.28f);
                dl->AddLine(a, b, glow, thick * 2.2f);
                dl->AddLine(a, b, litCol, thick);
            }
            else
            {
                dl->AddLine(a, b, ghostCol, thick);
            }
        };

        seg(0, ImVec2(x + gap, y),               ImVec2(x + w - gap, y));             // A
        seg(1, ImVec2(x + w, y + gap),           ImVec2(x + w, midY - gap * 0.8f));   // B
        seg(2, ImVec2(x + w, midY + gap * 0.8f), ImVec2(x + w, y + h - gap));         // C
        seg(3, ImVec2(x + gap, y + h),           ImVec2(x + w - gap, y + h));         // D
        seg(4, ImVec2(x, midY + gap * 0.8f),     ImVec2(x, y + h - gap));             // E
        seg(5, ImVec2(x, y + gap),               ImVec2(x, midY - gap * 0.8f));       // F
        seg(6, ImVec2(x + gap, midY),            ImVec2(x + w - gap, midY));          // G
    }

    int digitToMask(int d)
    {
        static const int kMasks[10] = {
            0x3F, // 0
            0x06, // 1
            0x5B, // 2
            0x4F, // 3
            0x66, // 4
            0x6D, // 5
            0x7D, // 6
            0x07, // 7
            0x7F, // 8
            0x6F  // 9
        };
        if (d < 0 || d > 9) return 0;
        return kMasks[d];
    }

    int gearCharToMask(char g)
    {
        if (g >= '0' && g <= '9') return digitToMask(g - '0');
        if (g == 'N') return 0x37; // chữ n/N LED cách điệu
        if (g == 'R') return 0x50; // chữ r LED
        return 0;
    }

    void drawGlowingNeedle(ImDrawList* dl, ImVec2 center, float angle, float innerR, float outerR, float thick)
    {
        float ca = cosf(angle);
        float sa = sinf(angle);
        ImVec2 p0(center.x - ca * innerR, center.y - sa * innerR);
        ImVec2 p1(center.x + ca * outerR, center.y + sa * outerR);

        dl->AddLine(p0, p1, ImColor(255, 45, 25, 65),  thick * 3.4f);
        dl->AddLine(p0, p1, ImColor(255, 55, 30, 145), thick * 1.9f);
        dl->AddLine(p0, p1, ImColor(255, 40, 20, 255), thick);
    }

    void drawCenteredText(ImDrawList* dl, ImVec2 pos, const ImColor& col, const char* text, float fontSize, float glowAlpha = 0.0f)
    {
        ImFont* font = ImGui::GetFont();
        if (!font) return;

        ImVec2 sz = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text);
        ImVec2 p(pos.x - sz.x * 0.5f, pos.y - sz.y * 0.5f);

        if (glowAlpha > 0.0f)
        {
            ImColor glow(col.Value.x, col.Value.y, col.Value.z, glowAlpha);
            dl->AddText(font, fontSize, ImVec2(p.x - 1.0f, p.y), glow, text);
            dl->AddText(font, fontSize, ImVec2(p.x + 1.0f, p.y), glow, text);
            dl->AddText(font, fontSize, ImVec2(p.x, p.y - 1.0f), glow, text);
            dl->AddText(font, fontSize, ImVec2(p.x, p.y + 1.0f), glow, text);
        }
        dl->AddText(font, fontSize, ImVec2(p.x + 1.0f, p.y + 1.0f), ImColor(0, 0, 0, 195), text);
        dl->AddText(font, fontSize, p, col, text);
    }
}

CustomHUD::CustomHUD()
{
    for (int i = 0; i < 47; ++i) m_weaponTex[i] = nullptr;
}

bool CustomHUD::loadLogoFromAssets()
{
    if (!javaVM || !pJavaWrapper || !pJavaWrapper->activity) return false;

    JNIEnv* env = nullptr;
    bool didAttach = false;
    jint envRes = javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);
    if (envRes == JNI_EDETACHED)
    {
        if (javaVM->AttachCurrentThread(&env, nullptr) != JNI_OK || !env)
            return false;
        didAttach = true;
    }
    else if (envRes != JNI_OK || !env)
    {
        return false;
    }

    auto clearEx = [&]() {
        if (env->ExceptionCheck()) env->ExceptionClear();
    };

    bool ok = false;
    jclass actCls = env->GetObjectClass(pJavaWrapper->activity);
    jmethodID getAssetsMid = actCls ? env->GetMethodID(actCls, "getAssets", "()Landroid/content/res/AssetManager;") : nullptr;
    jobject assetMgr = getAssetsMid ? env->CallObjectMethod(pJavaWrapper->activity, getAssetsMid) : nullptr;
    clearEx();

    if (assetMgr)
    {
        jclass amCls = env->GetObjectClass(assetMgr);
        jmethodID openMid = amCls ? env->GetMethodID(amCls, "open", "(Ljava/lang/String;)Ljava/io/InputStream;") : nullptr;
        jstring fileName = env->NewStringUTF("serverlogo.png");
        jobject stream = (openMid && fileName) ? env->CallObjectMethod(assetMgr, openMid, fileName) : nullptr;
        if (env->ExceptionCheck())
        {
            env->ExceptionClear();
            stream = nullptr;
        }

        if (stream)
        {
            jclass bfCls = env->FindClass("android/graphics/BitmapFactory");
            jmethodID decodeMid = bfCls ? env->GetStaticMethodID(bfCls, "decodeStream", "(Ljava/io/InputStream;)Landroid/graphics/Bitmap;") : nullptr;
            jobject bmp = decodeMid ? env->CallStaticObjectMethod(bfCls, decodeMid, stream) : nullptr;
            clearEx();

            jclass isCls = env->GetObjectClass(stream);
            jmethodID closeMid = isCls ? env->GetMethodID(isCls, "close", "()V") : nullptr;
            if (closeMid) { env->CallVoidMethod(stream, closeMid); clearEx(); }

            if (bmp)
            {
                jclass bmpCls = env->GetObjectClass(bmp);
                jmethodID getW = env->GetMethodID(bmpCls, "getWidth", "()I");
                jmethodID getH = env->GetMethodID(bmpCls, "getHeight", "()I");
                jmethodID getPixels = env->GetMethodID(bmpCls, "getPixels", "([IIIIIII)V");
                jmethodID recycle = env->GetMethodID(bmpCls, "recycle", "()V");

                jint w = getW ? env->CallIntMethod(bmp, getW) : 0;
                jint h = getH ? env->CallIntMethod(bmp, getH) : 0;

                if (w > 0 && h > 0 && w <= 1024 && h <= 1024 && getPixels)
                {
                    jintArray arr = env->NewIntArray(w * h);
                    if (arr)
                    {
                        env->CallVoidMethod(bmp, getPixels, arr, 0, w, 0, 0, w, h);
                        clearEx();

                        jint* argb = env->GetIntArrayElements(arr, nullptr);
                        if (argb)
                        {
                            RwRaster* raster = RwRasterCreate(w, h, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
                            if (raster)
                            {
                                uint8_t* dst = (uint8_t*)RwRasterLock(raster, 0, rwRASTERLOCKWRITE);
                                if (dst)
                                {
                                    for (int i = 0; i < w * h; ++i)
                                    {
                                        uint32_t c = (uint32_t)argb[i];
                                        dst[i * 4 + 0] = (uint8_t)((c >> 16) & 0xFF);
                                        dst[i * 4 + 1] = (uint8_t)((c >> 8) & 0xFF);
                                        dst[i * 4 + 2] = (uint8_t)(c & 0xFF);
                                        dst[i * 4 + 3] = (uint8_t)((c >> 24) & 0xFF);
                                    }
                                    RwRasterUnlock(raster);
                                    m_logoRaster = raster;
                                    ok = true;
                                }
                            }
                            env->ReleaseIntArrayElements(arr, argb, JNI_ABORT);
                        }
                        env->DeleteLocalRef(arr);
                    }
                }

                if (recycle) { env->CallVoidMethod(bmp, recycle); clearEx(); }
                if (bmpCls) env->DeleteLocalRef(bmpCls);
                env->DeleteLocalRef(bmp);
            }

            if (isCls) env->DeleteLocalRef(isCls);
            if (bfCls) env->DeleteLocalRef(bfCls);
            env->DeleteLocalRef(stream);
        }

        if (fileName) env->DeleteLocalRef(fileName);
        if (amCls) env->DeleteLocalRef(amCls);
        env->DeleteLocalRef(assetMgr);
    }

    if (actCls) env->DeleteLocalRef(actCls);
    if (didAttach) javaVM->DetachCurrentThread();
    return ok;
}

void CustomHUD::loadTextures()
{
    if (m_texturesLoaded) return;
    m_texturesLoaded = true;

    if (!loadLogoFromAssets())
    {
        m_logoTex = (RwTexture*)CUtil::LoadTextureFromDB("samp", "serverlogo");
    }
}

std::string CustomHUD::formatMoney(int64_t amount) { return ""; }
const char* CustomHUD::getWeaponName(uint8_t id) { return ""; }
void CustomHUD::drawIconUser(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col) {}
void CustomHUD::drawIconCard(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col) {}
void CustomHUD::drawIconWallet(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col) {}
void CustomHUD::drawIconSignal(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col) {}
void CustomHUD::drawIconAmmo(ImGuiRenderer* r, const ImVec2& p, float s, const ImColor& col) {}
void CustomHUD::drawFallbackLogo(ImGuiRenderer* r, const ImVec2& pos, float size) {}

void CustomHUD::drawSpeedometer(ImGuiRenderer* renderer, float sc)
{
    if (!pGame || !renderer || !renderer->m_drawList) return;

    CPlayerPed* pPed = pGame->FindPlayerPed();
    if (!pPed) return;

    CVehicle* pSampVeh = pPed->GetCurrentVehicle();
    CVehicleGTA* pGtaVeh = pPed->GetGtaVehicle();
    if (!pSampVeh || !pGtaVeh)
    {
        m_smoothRpm = 0.08f;
        m_smoothSpeed = 0.0f;
        m_smoothBoost = 0.0f;
        return;
    }

    // CHỈ hiện đồng hồ khi động cơ xe đang khởi động (engine ON)
    if (pSampVeh->GetEngineState() != 1)
    {
        m_smoothRpm = 0.0f;
        m_smoothSpeed = 0.0f;
        m_smoothBoost = 0.0f;
        return;
    }

    const CVector& vel = pGtaVeh->m_vecMoveSpeed;
    float speedKmh = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z) * 180.0f;
    float gas = clampf(fabsf(pGtaVeh->m_fGasPedal), 0.0f, 1.0f);
    unsigned char rawGear = pGtaVeh->m_nCurrentGear;

    float targetRpm = 0.11f;
    if (speedKmh < 1.5f)
    {
        targetRpm = 0.10f + gas * 0.48f;
    }
    else
    {
        float gearMax = 38.0f + (float)std::max((int)rawGear, 1) * 32.0f;
        float ratio = fmodf(speedKmh, 44.0f) / 44.0f;
        float load = speedKmh / gearMax;
        targetRpm = clampf(0.24f + ratio * 0.46f + load * 0.25f + gas * 0.14f, 0.14f, 0.96f);
    }

    float targetBoost = clampf(gas * 0.72f + (speedKmh / 240.0f) * 0.30f, 0.0f, 1.0f);
    float targetHealth = clampf((pGtaVeh->fHealth - 250.0f) / 750.0f, 0.0f, 1.0f);

    m_smoothRpm    += (targetRpm - m_smoothRpm) * 0.14f;
    m_smoothSpeed  += (speedKmh - m_smoothSpeed) * 0.18f;
    m_smoothBoost  += (targetBoost - m_smoothBoost) * 0.12f;
    m_smoothHealth += (targetHealth - m_smoothHealth) * 0.10f;

    ImDrawList* dl = renderer->m_drawList;
    ImVec2 ds = pUI->displaySize();

    // Tính R theo chiều cao màn hình -> luôn cân đối mọi máy/emulator
    float R = ds.y * 0.118f;
    float k = R / 104.0f;
    ImVec2 mainC(ds.x * 0.520f, ds.y - R * 1.16f - ds.y * 0.020f);

    float numFontSz  = 16.5f * k;
    float lblFontSz  = 9.5f * k;
    float kmhFontSz  = 11.5f * k;
    float miniFontSz = 8.8f * k;

    // Nền tròn tối mờ để đồng hồ amber nổi bật rõ trên nền đường sáng
    dl->AddCircleFilled(mainC, R * 1.08f, ImColor(8, 10, 14, 165), 48);
    dl->AddCircleFilled(mainC, R * 0.96f, ImColor(12, 14, 18, 180), 48);
    dl->AddCircle(mainC, R * 1.08f, ImColor(255, 190, 95, 60), 48, std::max(1.0f, 1.2f * k));

    const float aStart = 2.3561945f; // 135 độ (0)
    const float aEnd   = 7.0685835f; // 405 độ (10)
    const float aSweep = aEnd - aStart;

    ImColor amber(255, 195, 90, 245);
    ImColor amberGlow(255, 165, 55, 70);
    ImColor redline(255, 55, 30, 250);
    ImColor redlineGlow(255, 45, 20, 85);

    // Vạch chia RPM 0..10 (major + minor) và số
    for (int i = 0; i <= 20; ++i)
    {
        float t = (float)i / 20.0f;
        float a = aStart + t * aSweep;
        bool major = (i % 2 == 0);
        bool isRed = (i >= 16); // 8..10

        float rOut = R * 0.95f;
        float rIn  = major ? R * 0.80f : R * 0.88f;
        ImVec2 p0(mainC.x + cosf(a) * rIn,  mainC.y + sinf(a) * rIn);
        ImVec2 p1(mainC.x + cosf(a) * rOut, mainC.y + sinf(a) * rOut);

        float thick = std::max(1.0f, (major ? 3.0f : 1.7f) * k);
        dl->AddLine(p0, p1, isRed ? redlineGlow : amberGlow, thick * 2.2f);
        dl->AddLine(p0, p1, isRed ? redline : amber, thick);

        if (major)
        {
            char numBuf[8];
            snprintf(numBuf, sizeof(numBuf), "%d", i / 2);
            float rTxt = R * 0.65f;
            ImVec2 tp(mainC.x + cosf(a) * rTxt, mainC.y + sinf(a) * rTxt);
            drawCenteredText(dl, tp, isRed ? ImColor(255, 120, 85, 255) : amber, numBuf, numFontSz, 0.22f);
        }
    }

    drawCenteredText(dl, ImVec2(mainC.x, mainC.y - R * 0.30f), ImColor(255, 205, 130, 220), "RPM", lblFontSz, 0.14f);
    drawCenteredText(dl, ImVec2(mainC.x, mainC.y - R * 0.17f), ImColor(255, 205, 130, 175), "X1000", lblFontSz * 0.88f, 0.0f);

    // Chữ số LED 7 thanh: Gear (R / N / 1..6)
    char gearCh = 'N';
    if (speedKmh < 1.5f)   gearCh = 'N';
    else if (rawGear == 0) gearCh = 'R';
    else                   gearCh = (char)('0' + std::min((int)rawGear, 9));

    ImColor ledLit(255, 205, 105, 250);
    ImColor ledGhost(110, 68, 22, 30);

    float gW = R * 0.18f;
    float gH = R * 0.30f;
    drawSevenSegMask(dl, mainC.x - gW * 0.5f, mainC.y + R * 0.22f, gW, gH,
                     gearCharToMask(gearCh), ledLit, ledGhost, std::max(1.4f, 2.8f * k), true);

    // Khung tối & LED 7 thanh 3 chữ số cho km/h (có bóng mờ 888 phía sau)
    int dispSpeed = std::min((int)(m_smoothSpeed + 0.5f), 999);
    float dW = R * 0.16f;
    float dH = R * 0.26f;
    float dGap = R * 0.08f;
    float totalW = dW * 3.0f + dGap * 2.0f;
    float sX = mainC.x - totalW * 0.5f;
    float sY = mainC.y + R * 0.60f;

    dl->AddRectFilled(
        ImVec2(sX - 6.0f * k, sY - 4.0f * k),
        ImVec2(sX + totalW + 6.0f * k, sY + dH + 4.0f * k),
        ImColor(8, 10, 12, 215), 3.0f * k);

    int hDigit = (dispSpeed / 100) % 10;
    int tDigit = (dispSpeed / 10) % 10;
    int oDigit = dispSpeed % 10;

    drawSevenSegMask(dl, sX, sY, dW, dH,
                     (dispSpeed >= 100) ? digitToMask(hDigit) : 0, ledLit, ledGhost, std::max(1.2f, 2.5f * k), true);
    drawSevenSegMask(dl, sX + dW + dGap, sY, dW, dH,
                     (dispSpeed >= 10) ? digitToMask(tDigit) : 0, ledLit, ledGhost, std::max(1.2f, 2.5f * k), true);
    drawSevenSegMask(dl, sX + (dW + dGap) * 2.0f, sY, dW, dH,
                     digitToMask(oDigit), ledLit, ledGhost, std::max(1.2f, 2.5f * k), true);

    drawCenteredText(dl, ImVec2(mainC.x, sY + dH + 10.0f * k), ImColor(245, 245, 245, 235), "km/h", kmhFontSz, 0.0f);

    // Quầng sáng đỏ & kim RPM ở tâm
    float needleAngle = aStart + clampf(m_smoothRpm, 0.0f, 1.0f) * aSweep;
    dl->AddCircle(mainC, R * 0.14f, ImColor(255, 45, 25, 85), 24, std::max(2.0f, 4.8f * k));
    dl->AddCircle(mainC, R * 0.11f, ImColor(255, 50, 25, 200), 24, std::max(1.2f, 2.0f * k));
    drawGlowingNeedle(dl, mainC, needleAngle, R * 0.08f, R * 0.87f, std::max(1.4f, 2.6f * k));
    dl->AddCircleFilled(mainC, R * 0.075f, ImColor(14, 14, 18, 255), 20);

    // ================= 3 ĐỒNG HỒ PHỤ XẾP DỌC BÊN TRÁI =================
    float mr = R * 0.30f;
    float mx = mainC.x - R * 1.46f;
    float myTop = mainC.y - R * 0.66f;
    float myMid = mainC.y + R * 0.04f;
    float myBot = mainC.y + R * 0.74f;

    auto drawMiniDial = [&](ImVec2 c, float val, const ImColor& arcCol, const char* label, bool boostStyle) {
        dl->AddCircleFilled(c, mr * 1.06f, ImColor(8, 10, 14, 160), 28);

        if (boostStyle)
        {
            for (int i = 0; i <= 10; ++i)
            {
                float a = aStart + ((float)i / 10.0f) * aSweep;
                ImVec2 p0(c.x + cosf(a) * mr * 0.76f, c.y + sinf(a) * mr * 0.76f);
                ImVec2 p1(c.x + cosf(a) * mr * 0.94f, c.y + sinf(a) * mr * 0.94f);
                ImColor tc = (i <= 1 || i >= 9) ? redline : amber;
                dl->AddLine(p0, p1, tc, std::max(1.0f, 1.8f * k));
            }
        }
        else
        {
            dl->PathClear();
            dl->PathArcTo(c, mr * 0.84f, aStart, aEnd, 24);
            dl->PathStroke(ImColor(arcCol.Value.x, arcCol.Value.y, arcCol.Value.z, 0.25f), 0, std::max(2.0f, 3.8f * k));

            float fillEnd = aStart + clampf(val, 0.0f, 1.0f) * aSweep;
            dl->PathClear();
            dl->PathArcTo(c, mr * 0.84f, aStart, fillEnd, 24);
            dl->PathStroke(arcCol, 0, std::max(2.0f, 3.8f * k));
        }

        float na = aStart + clampf(val, 0.0f, 1.0f) * aSweep;
        drawGlowingNeedle(dl, c, na, mr * 0.10f, mr * 0.76f, std::max(1.0f, 1.6f * k));
        dl->AddCircle(c, mr * 0.13f, ImColor(255, 50, 25, 190), 16, std::max(1.0f, 1.2f * k));
        dl->AddCircleFilled(c, mr * 0.09f, ImColor(12, 12, 16, 255), 14);

        if (label && label[0])
            drawCenteredText(dl, ImVec2(c.x, c.y + mr * 0.78f), ImColor(245, 245, 245, 230), label, miniFontSz, 0.0f);
    };

    drawMiniDial(ImVec2(mx, myTop), m_smoothBoost, amber, "BOOST", true);
    drawMiniDial(ImVec2(mx, myMid), 0.75f, ImColor(185, 230, 45, 240), "N2O", false);

    ImColor hpCol = (m_smoothHealth > 0.35f) ? ImColor(255, 165, 65, 245) : ImColor(255, 65, 40, 250);
    drawMiniDial(ImVec2(mx, myBot), m_smoothHealth, hpCol, "ENG", false);
}

void CustomHUD::draw(ImGuiRenderer* renderer)
{
    if (!pUI || !pNetGame || !pGame || !renderer) return;
    if (pUI->dialog()->visible() || pUI->keyboard()->visible() || pUI->playertablist()->visible())
        return;

    loadTextures();

    float sx = pUI->ScaleX(1.0f);
    float sy = pUI->ScaleY(1.0f);
    float sc = std::min(sx, sy);

    float marginRight = 36.0f * sc;
    float marginTop = 28.0f * sc;
    float logoSz = 112.0f * sc;

    float rightEdge = pUI->displaySize().x - marginRight;
    float logoX = rightEdge - logoSz;
    float logoY = marginTop;

    // Chỉ vẽ Logo ViceRP góc trên-phải (thống kê RP để bên server code)
    if (m_logoRaster)
        renderer->drawImage(ImVec2(logoX, logoY), ImVec2(logoX + logoSz, logoY + logoSz), (ImTextureID)m_logoRaster);
    else if (m_logoTex && m_logoTex->raster)
        renderer->drawImage(ImVec2(logoX, logoY), ImVec2(logoX + logoSz, logoY + logoSz), (ImTextureID)m_logoTex->raster);

    if (renderer->m_drawList)
    {
        ImVec2 ds = pUI->displaySize();

        // Nút tròn [Map] đặt cùng hàng trên-trái: [Chat] [Mic] [Map] [>>] (tự ẩn khi mở chat)
        if (IsInGameHUDVisible() && !(pUI->chat() && pUI->chat()->shouldHideHudButtons()))
        { { extern volatile bool g_bClearGpsRoute; if (g_bClearGpsRoute) { g_bClearGpsRoute = false; GpsRoute_Clear(); } } GpsRoute_DrawOnImGui(renderer->m_drawList, sc); float rrx, rry, rrw, rrh; GetMiniRadarRect(rrx, rry, rrw, rrh); /* GTA VI rounded radar border */ renderer->m_drawList->AddRect(ImVec2(rrx, rry), ImVec2(rrx + rrw, rry + rrh), ImColor(255, 255, 255, 130), rrh * 0.16f, 15, std::max(1.2f, 1.5f * sc)); } if (false) { float br = ds.y * 0.029f;
            
            float bx = ds.x * 0.139f;
            float by = ds.y * 0.046f;

            renderer->m_drawList->AddCircleFilled(ImVec2(bx, by), br, ImColor(15, 20, 30, 120), 28);
            renderer->m_drawList->AddCircle(ImVec2(bx, by), br, ImColor(255, 255, 255, 165), 28, std::max(1.2f, 1.5f * sc));

            float s = br * 0.44f;
            ImColor icoCol(255, 255, 255, 220);
            ImVec2 p0(bx - s,         by - s * 0.65f);
            ImVec2 p1(bx - s * 0.33f, by - s * 0.90f);
            ImVec2 p2(bx + s * 0.33f, by - s * 0.65f);
            ImVec2 p3(bx + s,         by - s * 0.90f);
            ImVec2 p4(bx + s,         by + s * 0.65f);
            ImVec2 p5(bx + s * 0.33f, by + s * 0.90f);
            ImVec2 p6(bx - s * 0.33f, by + s * 0.65f);
            ImVec2 p7(bx - s,         by + s * 0.90f);

            float lt = std::max(1.1f, 1.3f * sc);
            renderer->m_drawList->AddLine(p0, p1, icoCol, lt);
            renderer->m_drawList->AddLine(p1, p2, icoCol, lt);
            renderer->m_drawList->AddLine(p2, p3, icoCol, lt);
            renderer->m_drawList->AddLine(p3, p4, icoCol, lt);
            renderer->m_drawList->AddLine(p4, p5, icoCol, lt);
            renderer->m_drawList->AddLine(p5, p6, icoCol, lt);
            renderer->m_drawList->AddLine(p6, p7, icoCol, lt);
            renderer->m_drawList->AddLine(p7, p0, icoCol, lt);
            renderer->m_drawList->AddLine(p1, p6, icoCol, lt * 0.85f);
            renderer->m_drawList->AddLine(p2, p5, icoCol, lt * 0.85f);
        }
    }

    // Đồng hồ tốc độ NFS (chỉ hiện khi động cơ xe đang nổ)
    // drawSpeedometer(renderer, sc);
}
WeaponHudButton::WeaponHudButton() : Widget() {}

RwTexture* WeaponHudButton::getWeaponTex(uint8_t id)
{
    if (id == 0 || id >= 47) return nullptr;
    if (m_texTried[id]) return m_weaponTex[id];
    m_texTried[id] = true;
    static const char* kNames[47] = {
        nullptr, "brassknuckle", "golfclub", "nitestick", "knifecur", "bat", "shovel", "poolcue", "katana", "chnsaw",
        "gun_dildo1", "gun_dildo2", "gun_vibe1", "gun_vibe2", "flowera", "gun_cane",
        "grenade", "teargas", "molotov", nullptr, nullptr, nullptr,
        "colt45", "silenced", "desert_eagle", "chromegun", "sawnoff", "shotgspa",
        "micro_uzi", "mp5lng", "ak47", "m4", "tec9", "cuntgun", "sniper",
        "rocketla", "heatseek", "flame", "minigun", "satchel", "bomb",
        "spraycan", "fire_ex", "camera", "nvgoggles", "irgoggles", "gun_para"
    };
    if (!kNames[id]) return nullptr;
    RwTexture* tex = (RwTexture*)CUtil::LoadTextureFromDB("samp", kNames[id]);
    if (!tex) tex = (RwTexture*)CUtil::LoadTextureFromDB("txd", kNames[id]);
    m_weaponTex[id] = tex;
    return tex;
}

uint32_t WeaponHudButton::getMaxClip(uint8_t id)
{
    switch (id) {
        case 22: case 23: return 17;
        case 24: case 27: return 7;
        case 26: return 2;
        case 28: case 31: case 32: return 50;
        case 29: case 30: return 30;
        default: return 1;
    }
}

void WeaponHudButton::draw(ImGuiRenderer* renderer)
{
    if (!pUI || !pNetGame || !pGame || !renderer || !renderer->m_drawList) return;
    if (pUI->dialog()->visible() || pUI->keyboard()->visible() || pUI->playertablist()->visible()) return;
    if (pUI->chat() && pUI->chat()->shouldHideHudButtons()) return;
    CPlayerPed* pPed = pGame->FindPlayerPed();
    CWeapon* pw = pPed ? pPed->GetCurrentWeaponSlot() : nullptr;
    if (!pw) return;
    uint8_t wid = static_cast<uint8_t>(pw->dwType);
    if (wid == 0 || wid >= 47) return;
    ImVec2 p0 = absolutePosition();
    ImVec2 sz = size();
    float iconH = sz.y * 0.92f;
    float iconW = iconH * 1.25f;
    ImVec2 iMin(p0.x, p0.y + (sz.y - iconH) * 0.5f);
    ImVec2 iMax(iMin.x + iconW, iMin.y + iconH);
    RwTexture* tex = getWeaponTex(wid);
    if (tex && tex->raster) renderer->drawImage(iMin, iMax, (ImTextureID)tex->raster);
    bool isGun = (wid >= 22 && wid <= 38);
    bool isThrow = (wid >= 16 && wid <= 18) || (wid == 39) || (wid == 41) || (wid == 42) || (wid == 43);
    if (isGun || isThrow) {
        ImFont* font = ImGui::GetFont();
        if (font) {
            float tx = iMax.x + sz.y * 0.14f;
            ImColor col = (pw->dwState == WEAPONSTATE_RELOADING) ? ImColor(255, 200, 95, 235) : ImColor(255, 255, 255, 255);
            if (isGun) {
                uint32_t clipVal = pw->dwAmmoInClip;
                uint32_t resVal = (pw->dwAmmo > clipVal) ? (pw->dwAmmo - clipVal) : 0;
                char b1[16], b2[16];
                snprintf(b1, sizeof(b1), "%u", clipVal);
                snprintf(b2, sizeof(b2), "%u", resVal);
                float f1 = sz.y * 0.50f, f2 = sz.y * 0.34f;
                renderer->m_drawList->AddText(font, f1, ImVec2(tx + 1.5f, p0.y + sz.y * 0.05f + 1.5f), ImColor(0, 0, 0, 210), b1);
                renderer->m_drawList->AddText(font, f1, ImVec2(tx, p0.y + sz.y * 0.05f), col, b1);
                renderer->m_drawList->AddText(font, f2, ImVec2(tx + 1.2f, p0.y + sz.y * 0.56f + 1.2f), ImColor(0, 0, 0, 195), b2);
                renderer->m_drawList->AddText(font, f2, ImVec2(tx, p0.y + sz.y * 0.56f), ImColor(200, 208, 218, 230), b2);
            } else {
                char b1[16];
                snprintf(b1, sizeof(b1), "%u", pw->dwAmmo);
                float f1 = sz.y * 0.56f;
                ImVec2 tSz = font->CalcTextSizeA(f1, FLT_MAX, 0.0f, b1);
                float ty = p0.y + (sz.y - tSz.y) * 0.5f;
                renderer->m_drawList->AddText(font, f1, ImVec2(tx + 1.5f, ty + 1.5f), ImColor(0, 0, 0, 210), b1);
                renderer->m_drawList->AddText(font, f1, ImVec2(tx, ty), col, b1);
            }
        }
    }
}

void WeaponHudButton::touchPopEvent()
{
    if (!pUI || !pNetGame || !pGame) return;
    if (pUI->dialog()->visible() || pUI->keyboard()->visible() || pUI->playertablist()->visible()) return;
    if (pUI->chat() && pUI->chat()->shouldHideHudButtons()) return;
    CPlayerPed* pPed = pGame->FindPlayerPed();
    CWeapon* pw = pPed ? pPed->GetCurrentWeaponSlot() : nullptr;
    if (!pw) return;
    uint8_t wid = static_cast<uint8_t>(pw->dwType);
    uint32_t maxClip = getMaxClip(wid);
    if (maxClip > 1 && pw->dwState == WEAPONSTATE_READY && pw->dwAmmoInClip > 0 && pw->dwAmmoInClip < maxClip && pw->dwAmmo > pw->dwAmmoInClip) {
        pw->dwAmmoInClip = 0;
    }
}
