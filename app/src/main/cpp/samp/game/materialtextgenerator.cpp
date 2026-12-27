#include <string>
#include "../main.h"
#include "game.h"
#include "../gui/gui.h"
#include "RW/RenderWare.h"
#include "Scene.h"
#include "VisibilityPlugins.h"

extern UI* pUI;

MaterialTextGenerator::MaterialTextGenerator()
{
    m_camera = 0;
    m_frame = 0;

    SetUpScene();
}

void MaterialTextGenerator::SetUpScene()
{
    m_camera = RwCameraCreate();
    m_frame = RwFrameCreate();

    if (!m_camera) return;
    if (!m_frame) return;

    _rwObjectHasFrameSetFrame(m_camera, m_frame);
    RwCameraSetFarClipPlane(m_camera, 300.0f);
    RwCameraSetNearClipPlane(m_camera, 0.01f);
    RwV2d view = { 0.5f, 0.5f };
    RwCameraSetViewWindow(m_camera, &view);
    RwCameraSetProjection(m_camera, rwPERSPECTIVE);
    RpWorldAddCamera(Scene.m_pRpWorld, m_camera);
}

void MaterialTextGenerator::Render(const char* text, const ImVec2& size, int font_size, bool bold,
                                   const ImColor& font_color, const ImColor& background_color, int text_align)
{
    if (!pUI) return;

    // Giu nguyen std::string tren stack (tranh con tro rac khi .c_str())
    std::string utfText = Encoding::cp2utf(text ? text : "");
    const char* info = utfText.c_str();

    // Tam doi DisplaySize cua ImGui ve dung kich thuoc texture (vd: 256x64)
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 oldDisplaySize = io.DisplaySize;
    ImVec2 oldFbScale = io.DisplayFramebufferScale;
    io.DisplaySize = size;
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

    ImGui::NewFrame();

    if (background_color.Value.w > 0.0f) {
        pUI->renderer()->drawRect(ImVec2(0.0f, 0.0f), size, background_color, true);
    }

    float fsize = (font_size > 0) ? (float)font_size : 24.0f;
    ImVec2 text_size = pUI->renderer()->calculateTextSize(info, fsize);

    ImVec2 text_pos(0.0f, (size.y - text_size.y) * 0.5f);
    switch (text_align)
    {
        case 0: // LEFT
            text_pos.x = 6.0f;
            break;
        case 1: // CENTER
            text_pos.x = (size.x - text_size.x) * 0.5f;
            break;
        case 2: // RIGHT
            text_pos.x = size.x - text_size.x - 6.0f;
            break;
        default:
            text_pos.x = (size.x - text_size.x) * 0.5f;
            break;
    }

    pUI->renderer()->drawText(text_pos, font_color, info, false, fsize);
    if (bold) {
        // Gia lap in dam sac net (ve lech +1px ngang)
        pUI->renderer()->drawText(ImVec2(text_pos.x + 1.0f, text_pos.y), font_color, info, false, fsize);
    }

    ImGui::EndFrame();
    ImGui::Render();
    pUI->renderDrawData(ImGui::GetDrawData());

    // Khoi phuc lai kich thuoc man hinh chinh cho ImGui HUD
    io.DisplaySize = oldDisplaySize;
    io.DisplayFramebufferScale = oldFbScale;
}

const ImColor fix_color(uint32_t color)
{
    unsigned char a = (unsigned char)((color & 0xFF000000) >> 24);
    unsigned char r = (unsigned char)((color & 0x00FF0000) >> 16);
    unsigned char g = (unsigned char)((color & 0x0000FF00) >> 8);
    unsigned char b = (unsigned char)(color & 0x000000FF);

    return ImColor(r, g, b, a);
}

RwTexture* MaterialTextGenerator::Generate(const char* text, int size, int font_size, bool bold,
                                           uint32_t font_color, uint32_t background_color, int alignment)
{
    int width, height;
    GetMaterialSize(size, &width, &height);

    RwRaster* raster = RwRasterCreate(width, height, 32, rwRASTERFORMAT8888 | rwRASTERTYPECAMERATEXTURE);
    RwTexture* bufferTexture = raster ? RwTextureCreate(raster) : nullptr;

    if (raster && bufferTexture && m_camera)
    {
        m_camera->frameBuffer = raster;
        CVisibilityPlugins::SetRenderWareCamera(m_camera);

        RwRGBA clearCol;
        clearCol.red   = (RwUInt8)((background_color >> 16) & 0xFF);
        clearCol.green = (RwUInt8)((background_color >> 8)  & 0xFF);
        clearCol.blue  = (RwUInt8)(background_color & 0xFF);
        clearCol.alpha = (RwUInt8)((background_color >> 24) & 0xFF);

        RwCameraClear(m_camera, &clearCol, 3);
        RwCameraBeginUpdate((RwCamera*)m_camera);
        DefinedState();
        Render(text, ImVec2((float)width, (float)height), font_size, bold,
               fix_color(font_color), fix_color(background_color), alignment);
        RwCameraEndUpdate((RwCamera*)m_camera);
        m_camera->frameBuffer = nullptr;
    }

    return bufferTexture;
}

void MaterialTextGenerator::GetMaterialSize(int size, int* x, int* y)
{
    static const int sizes[14][2] = {
        { 32, 32 }, { 64, 32 }, { 64, 64 }, { 128, 32 }, { 128, 64 }, { 128, 128 }, { 256, 32 },
        { 256, 64 }, { 256, 128 }, { 256, 256 }, { 512, 64 }, { 512, 128 }, { 512, 256 }, { 512, 512 }
    };

    int del = (size / 10) - 1;
    if (del < 0) del = 0;
    if (del > 13) del = 13;
    *x = sizes[del][0];
    *y = sizes[del][1];
}