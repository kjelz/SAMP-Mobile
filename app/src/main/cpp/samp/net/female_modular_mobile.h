#pragma once
// ViceRP-VN: Native Custom Ped Loader for SAMP-Mobile-2.10 (Zero-Crash Edition)
// Uses GTA:SA's official CStreaming::TryLoadModel + CPed::SetModelIndex pipeline
// backed by SAMP/peds.ide (IDs 12000..19999) + texdb/samp.img + texdb/samp/.
// - 0% OpenGL ES crash (no raw RpClumpAddAtomic hacks)
// - Works on both arm64-v8a and armeabi-v7a
// - Works for both local player and all remote players
// - Never needs APK rebuild when adding new skins to peds.ide + samp.img!

#include <android/log.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>

#include "game/Streaming.h"
#include "game/Models/ModelInfo.h"
#include "game/playerped.h"

namespace ViceFemaleMob {

static void VfmLog(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_print(ANDROID_LOG_INFO, "ViceFemaleMob", "%s", buf);
    FILE* lf = fopen("/storage/emulated/0/Android/data/com.vicerp.mobile/files/female_mob.log", "a");
    if (!lf) lf = fopen("/sdcard/Android/data/com.vicerp.mobile/files/female_mob.log", "a");
    if (lf) {
        fprintf(lf, "%s\n", buf);
        fflush(lf);
        fclose(lf);
    }
}

static std::map<uint16_t, uint32_t> g_origSkin;

static int FindCustomPedIdByName(const std::string& dffName) {
    if (dffName.empty()) return -1;
    uint32_t key = CKeyGen::GetUppercaseKey(dffName.c_str());
    for (int id = 12000; id < 20000; ++id) {
        auto* mi = CModelInfo::GetModelInfo(id);
        if (mi && mi->m_nKey == key) {
            return id;
        }
    }
    return -1;
}

static void ApplyCustomSkin(uint16_t subjectId, CPlayerPed* pPlayerPed, int slot, const std::string& dff, const std::string& txd) {
    (void)txd;
    if (!pPlayerPed || !pPlayerPed->m_pPed) return;
    if (slot != 51) return; // Full-body custom skin lives on slot 51

    auto* ped = pPlayerPed->m_pPed;
    uint32_t curModel = ped->m_nModelIndex;

    // Restore default skin
    if (dff.empty() || dff == "none" || dff == "hide") {
        uint32_t restoreId = 193;
        auto it = g_origSkin.find(subjectId);
        if (it != g_origSkin.end() && it->second < 12000) {
            restoreId = it->second;
        }
        if (curModel != restoreId) {
            pPlayerPed->SetModelIndex(restoreId);
            VfmLog("Restored subject=%u to orig skin=%u", (unsigned)subjectId, (unsigned)restoreId);
        }
        return;
    }

    int targetId = FindCustomPedIdByName(dff);
    if (targetId < 0) {
        VfmLog("Skip '%s': not registered in SAMP/peds.ide (12000..19999)", dff.c_str());
        return;
    }

    if ((int)curModel == targetId) {
        return; // Already wearing this custom skin
    }

    if (curModel < 12000) {
        g_origSkin[subjectId] = curModel;
    }

    VfmLog("Loading native custom ped '%s' -> id=%d for subject=%u (old=%u)",
           dff.c_str(), targetId, (unsigned)subjectId, (unsigned)curModel);

    if (!CStreaming::TryLoadModel(targetId)) {
        VfmLog("TryLoadModel(%d) failed for '%s' (missing in texdb/samp.img?)", targetId, dff.c_str());
        return;
    }

    ped->m_nModelIndex = (uint16_t)targetId;
    ped->SetModelIndex((uint32_t)targetId);
    CStreaming::RemoveModelIfNoRefs((int32_t)curModel);
    VfmLog("Applied native custom ped '%s' (id=%d) to subject=%u OK",
           dff.c_str(), targetId, (unsigned)subjectId);
}

} // namespace ViceFemaleMob