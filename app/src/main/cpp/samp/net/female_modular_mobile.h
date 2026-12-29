#pragma once
// ViceRP-VN: Modular Female Ped Port (Safe / Crash-Proof v3 — 32-bit & 64-bit arm64-v8a)
// Uses ApplyPartToRwObject(subjectId, m_pPed->m_pRwObject, slot, dff, txd) directly
// so there are ZERO hardcoded CEntity::m_pRwObject offsets on either ABI.

#include <android/log.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <cstdarg>
static void VfmLogToFile(const char* fmt, ...) {
    FILE* lf = fopen("/storage/emulated/0/Android/data/com.vicerp.mobile/files/female_mob.log", "a");
    if (!lf) lf = fopen("/sdcard/Android/data/com.vicerp.mobile/files/female_mob.log", "a");
    if (!lf) return;
    va_list ap; va_start(ap, fmt); vfprintf(lf, fmt, ap); va_end(ap);
    fputc('\n', lf); fflush(lf); fclose(lf);
}
#define VFM_LOGI(...) do { __android_log_print(ANDROID_LOG_INFO,  "ViceFemaleMob", __VA_ARGS__); VfmLogToFile(__VA_ARGS__); } while(0)
#define VFM_LOGE(...) do { __android_log_print(ANDROID_LOG_ERROR, "ViceFemaleMob", __VA_ARGS__); VfmLogToFile(__VA_ARGS__); } while(0)

namespace ViceFemaleMob {

typedef void* (*tClumpForAll)(void* clump, void* (*cb)(void* atomic, void* data), void* data);
typedef void* (*tClumpAtomic)(void* clump, void* atomic);
typedef void* (*tAtomicClone)(void* atomic);
typedef void* (*tSkinSetHAnim)(void* atomic, void* hier);
typedef void* (*tGetAnimHier)(void* clump);
typedef void* (*tAtomicSetFrame)(void* atomic, void* frame);
typedef void* (*tRwStreamOpen)(int type, int accessType, const void* data);
typedef int   (*tRwStreamClose)(void* stream, void* data);
typedef int   (*tRwStreamFindChunk)(void* stream, uint32_t type, uint32_t* len, uint32_t* ver);
typedef void* (*tRpClumpStreamRead)(void* stream);
typedef void  (*tVoidFn)();
typedef int   (*tFindTxdSlot)(const char* name);
typedef int   (*tAddTxdSlot)(const char* name);
typedef bool  (*tLoadTxd)(int slot, const char* path);
typedef void  (*tAddRefTxd)(int slot);
typedef void  (*tSetCurrentTxd)(int slot);

struct Sym {
    bool init = false;
    bool ok   = false;
    tClumpForAll       clumpForAll = nullptr;
    tClumpAtomic       addAtomic   = nullptr;
    tClumpAtomic       remAtomic   = nullptr;
    tAtomicClone       atomicClone = nullptr;
    tSkinSetHAnim      skinSetHier = nullptr;
    tGetAnimHier       getAnimHier = nullptr;
    tAtomicSetFrame    setFrame    = nullptr;
    tRwStreamOpen      streamOpen  = nullptr;
    tRwStreamClose     streamClose = nullptr;
    tRwStreamFindChunk findChunk   = nullptr;
    tRpClumpStreamRead clumpRead   = nullptr;
    tVoidFn            pushTxd     = nullptr;
    tVoidFn            popTxd      = nullptr;
    tFindTxdSlot       findTxd     = nullptr;
    tAddTxdSlot        addTxd      = nullptr;
    tLoadTxd           loadTxd     = nullptr;
    tAddRefTxd         addRefTxd   = nullptr;
    tSetCurrentTxd     setTxd      = nullptr;
};

static Sym g_sym;
static std::map<std::string, std::vector<uint8_t>> g_rawDffCache;
static std::map<void*, uint16_t> g_atomicOwner;

struct PedState {
    void* clump = nullptr;
    void* origAtomic = nullptr;
    void* activeAtomic[4] = { nullptr, nullptr, nullptr, nullptr };
    std::vector<void*> extraAtomics;
    bool  origRemoved = false;
};

static std::map<uint16_t, PedState> g_pedStates;

static bool EnsureSyms() {
    if (g_sym.init) return g_sym.ok;
    g_sym.init = true;

    void* h = dlopen("libGTASA.so", RTLD_LAZY);
    if (!h) {
        VFM_LOGE("dlopen(libGTASA.so) failed");
        g_sym.ok = false;
        return false;
    }

    g_sym.clumpForAll = (tClumpForAll)dlsym(h, "_Z20RpClumpForAllAtomicsP7RpClumpPFP8RpAtomicS2_PvES3_");
    g_sym.addAtomic   = (tClumpAtomic)dlsym(h, "_Z16RpClumpAddAtomicP7RpClumpP8RpAtomic");
    g_sym.remAtomic   = (tClumpAtomic)dlsym(h, "_Z19RpClumpRemoveAtomicP7RpClumpP8RpAtomic");
    g_sym.atomicClone = (tAtomicClone)dlsym(h, "_Z13RpAtomicCloneP8RpAtomic");
    g_sym.skinSetHier = (tSkinSetHAnim)dlsym(h, "_Z29RpSkinAtomicSetHAnimHierarchyP8RpAtomicP16RpHAnimHierarchy");
    g_sym.getAnimHier = (tGetAnimHier)dlsym(h, "_Z29GetAnimHierarchyFromSkinClumpP7RpClump");
    g_sym.setFrame    = (tAtomicSetFrame)dlsym(h, "_Z16RpAtomicSetFrameP8RpAtomicP7RwFrame");
    g_sym.streamOpen  = (tRwStreamOpen)dlsym(h, "_Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv");
    g_sym.streamClose = (tRwStreamClose)dlsym(h, "_Z13RwStreamCloseP8RwStreamPv");
    g_sym.findChunk   = (tRwStreamFindChunk)dlsym(h, "_Z17RwStreamFindChunkP8RwStreamjPjS1_");
    g_sym.clumpRead   = (tRpClumpStreamRead)dlsym(h, "_Z17RpClumpStreamReadP8RwStream");

    g_sym.pushTxd = (tVoidFn)dlsym(h, "_ZN9CTxdStore14PushCurrentTxdEv");
    g_sym.popTxd  = (tVoidFn)dlsym(h, "_ZN9CTxdStore13PopCurrentTxdEv");
    g_sym.findTxd   = (tFindTxdSlot)dlsym(h, "_ZN9CTxdStore11FindTxdSlotEPKc");
    g_sym.addTxd    = (tAddTxdSlot)dlsym(h, "_ZN9CTxdStore10AddTxdSlotEPKc");
    g_sym.loadTxd   = (tLoadTxd)dlsym(h, "_ZN9CTxdStore7LoadTxdEiPKc");
    g_sym.addRefTxd = (tAddRefTxd)dlsym(h, "_ZN9CTxdStore6AddRefEi");
    g_sym.setTxd    = (tSetCurrentTxd)dlsym(h, "_ZN9CTxdStore13SetCurrentTxdEi");

    g_sym.ok = g_sym.clumpForAll && g_sym.addAtomic && g_sym.remAtomic &&
               g_sym.streamOpen  && g_sym.streamClose && g_sym.findChunk && g_sym.clumpRead;

    VFM_LOGI("EnsureSyms ok=%d clone=%d hier=%d setFrame=%d txd=%d",
        (int)g_sym.ok, (int)(g_sym.atomicClone != nullptr),
        (int)(g_sym.getAnimHier != nullptr), (int)(g_sym.setFrame != nullptr), (int)(g_sym.findTxd != nullptr));
    return g_sym.ok;
}

static inline void* GetAtomicParent(void* atomic) {
    if (!atomic) return nullptr;
#if defined(__aarch64__) || defined(__x86_64__)
    return *(void**)((char*)atomic + 0x08);
#else
    return *(void**)((char*)atomic + 0x04);
#endif
}

static inline void SetAtomicParent(void* atomic, void* parent) {
    if (!atomic) return;
#if defined(__aarch64__) || defined(__x86_64__)
    *(void**)((char*)atomic + 0x08) = parent;
#else
    *(void**)((char*)atomic + 0x04) = parent;
#endif
}

static void* GrabFirstAtomicCb(void* atomic, void* data) {
    void** out = (void**)data;
    if (*out == nullptr) *out = atomic;
    return nullptr;
}

static void* GetFirstAtomic(void* clump) {
    if (!clump || !g_sym.clumpForAll) return nullptr;
    void* res = nullptr;
    g_sym.clumpForAll(clump, GrabFirstAtomicCb, &res);
    return res;
}

static void* GrabAllAtomicsCb(void* atomic, void* data) {
    auto* out = (std::vector<void*>*)data;
    if (atomic) out->push_back(atomic);
    return atomic;
}

static std::vector<void*> GetAllAtomics(void* clump) {
    std::vector<void*> out;
    if (!clump || !g_sym.clumpForAll) return out;
    g_sym.clumpForAll(clump, GrabAllAtomicsCb, &out);
    return out;
}

static std::string ResolveFemaleFile(const std::string& fileName) {
    const char* prefixes[] = {
        "/storage/emulated/0/Android/data/com.vicerp.mobile/files/female/",
        "/sdcard/Android/data/com.vicerp.mobile/files/female/"
    };
    for (int i = 0; i < 2; i++) {
        std::string p = std::string(prefixes[i]) + fileName;
        FILE* f = fopen(p.c_str(), "rb");
        if (f) { fclose(f); return p; }
    }
    return "";
}

static int EnsurePrivateTxd(const std::string& txdName) {
    // Safe v5: only use FindTxdSlot (AddTxdSlot/LoadTxd on GTA:SA Android 2.10 differ in signature -> SIGSEGV)
    if (!g_sym.findTxd) return -1;
    std::string clean = (txdName.empty() || txdName == "default" || txdName == "none") ? "nurgrl3" : txdName;
    int slot = g_sym.findTxd(clean.c_str());
    VFM_LOGI("FindTxdSlot(%s) -> %d", clean.c_str(), slot);
    return slot;
}

static std::vector<void*> LoadFreshAtomics(const std::string& dffName, const std::string& txdName) {
    if (dffName.empty() || dffName == "none" || dffName == "hide") return {};

    auto rit = g_rawDffCache.find(dffName);
    if (rit == g_rawDffCache.end()) {
        std::string usedPath = ResolveFemaleFile(dffName + ".dff");
        if (usedPath.empty()) {
            VFM_LOGE("Missing DFF: %s.dff", dffName.c_str());
            return {};
        }
        FILE* f = fopen(usedPath.c_str(), "rb");
        if (!f) return {};
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz <= 0 || sz > 16 * 1024 * 1024) {
            fclose(f);
            VFM_LOGE("Invalid DFF size (%ld): %s", sz, usedPath.c_str());
            return {};
        }
        std::vector<uint8_t> buf((size_t)sz);
        size_t got = fread(buf.data(), 1, (size_t)sz, f);
        fclose(f);
        if (got != (size_t)sz) {
            VFM_LOGE("Short read for %s", usedPath.c_str());
            return {};
        }
        rit = g_rawDffCache.emplace(dffName, std::move(buf)).first;
    }

    bool txdPushed = false;
    if (g_sym.pushTxd && g_sym.popTxd && g_sym.setTxd) {
        int slot = EnsurePrivateTxd(txdName);
        if (slot < 0) slot = EnsurePrivateTxd("nurgrl3");
        if (slot >= 0) {
            g_sym.pushTxd();
            g_sym.setTxd(slot);
            txdPushed = true;
        }
    }

    auto& buf = rit->second;
    struct RwMem { uint8_t* start; uint32_t len; } mem = { buf.data(), (uint32_t)buf.size() };
    void* clump = nullptr;
    VFM_LOGI("Step: streamOpen %s (%u bytes)", dffName.c_str(), (unsigned)buf.size());
    void* s = g_sym.streamOpen(3, 1, &mem);
    if (s) {
        uint32_t chunkLen = 0, chunkVer = 0;
        if (g_sym.findChunk(s, 0x10, &chunkLen, &chunkVer)) {
            VFM_LOGI("Step: clumpRead %s len=%u ver=0x%X", dffName.c_str(), chunkLen, chunkVer);
            clump = g_sym.clumpRead(s);
        } else {
            VFM_LOGE("rwID_CLUMP not found in %s.dff", dffName.c_str());
        }
        g_sym.streamClose(s, nullptr);
    }

    if (txdPushed) g_sym.popTxd();

    if (!clump) { VFM_LOGE("clumpRead returned NULL for %s", dffName.c_str()); return {}; }
    auto atomics = GetAllAtomics(clump);
    for (void* a : atomics) {
        if (clump && g_sym.remAtomic) g_sym.remAtomic(clump, a);
    }
    VFM_LOGI("FreshBuild %s -> clump=%p atomics=%d txdPushed=%d", dffName.c_str(), clump, (int)atomics.size(), (int)txdPushed);
    return atomics;
}

static bool IsFullBodyName(const std::string& dff) {
    if (dff.empty() || dff == "none" || dff == "hide") return false;
    return !(dff.size() >= 2 && dff[0] == 'f' && dff[1] == '_');
}

// Primary ABI-independent entry point: pass m_pPed->m_pRwObject directly!
static void ApplyPartToRwObject(uint16_t subjectId, void* rwObj, int slot, const std::string& dff, const std::string& txd) {
    if (!rwObj || slot < 50 || slot > 53) return;
    if (!EnsureSyms()) return;

    PedState& st = g_pedStates[subjectId];
    if (st.clump != rwObj) {
        st.clump = rwObj;
        st.origAtomic = GetFirstAtomic(rwObj);
        for (int i = 0; i < 4; i++) st.activeAtomic[i] = nullptr;
        st.extraAtomics.clear();
        st.origRemoved = false;
    }
    if (!st.origAtomic) return;

    bool isHide = (dff.empty() || dff == "none" || dff == "hide");
    int idx = slot - 50;

    // Slot 51 full-body restore to default skin
    if (slot == 51 && isHide) {
        for (int i = 0; i < 4; i++) {
            if (st.activeAtomic[i]) {
                g_sym.remAtomic(st.clump, st.activeAtomic[i]);
                g_atomicOwner.erase(st.activeAtomic[i]);
                st.activeAtomic[i] = nullptr;
            }
        }
        for (void* a : st.extraAtomics) {
            if (a) { g_sym.remAtomic(st.clump, a); g_atomicOwner.erase(a); }
        }
        st.extraAtomics.clear();
        if (st.origRemoved) {
            g_sym.addAtomic(st.clump, st.origAtomic);
            st.origRemoved = false;
        }
        VFM_LOGI("Restored default skin for subject=%u", (unsigned)subjectId);
        return;
    }

    // Slot 51 full-body mode (DOA, girl1..5, ah_female)
    if (slot == 51 && IsFullBodyName(dff)) {
        // CRITICAL: Never attach a skinned atomic when hier == NULL (e.g. CJ / login screen / unready clump)
        // Attaching with hier=0x0 causes GTA:SA renderer SIGSEGV on the very next frame!
        void* checkHier = g_sym.getAnimHier ? g_sym.getAnimHier(st.clump) : nullptr;
        if (!checkHier) {
            VFM_LOGE("Skip FullBody %s: hier is NULL (subject=%u clump=%p orig=%p)", dff.c_str(), (unsigned)subjectId, st.clump, st.origAtomic);
            return;
        }
        auto atomics = LoadFreshAtomics(dff, txd);
        if (atomics.empty()) {
            VFM_LOGE("Skip FullBody %s — missing/failed, keeping current skin", dff.c_str());
            return;
        }
        for (int i = 0; i < 4; i++) {
            if (st.activeAtomic[i]) {
                g_sym.remAtomic(st.clump, st.activeAtomic[i]);
                g_atomicOwner.erase(st.activeAtomic[i]);
                st.activeAtomic[i] = nullptr;
            }
        }
        for (void* a : st.extraAtomics) {
            if (a) { g_sym.remAtomic(st.clump, a); g_atomicOwner.erase(a); }
        }
        st.extraAtomics.clear();
        if (!st.origRemoved) {
            g_sym.remAtomic(st.clump, st.origAtomic);
            st.origRemoved = true;
        }
        void* hier = checkHier;
        void* baseFrame = GetAtomicParent(st.origAtomic);
        for (size_t k = 0; k < atomics.size(); k++) {
            void* a = atomics[k];
            if (!a) continue;
            VFM_LOGI("Step: attach atomic[%d]=%p hier=%p frame=%p", (int)k, a, hier, baseFrame);
            if (hier && g_sym.skinSetHier) g_sym.skinSetHier(a, hier);
            if (baseFrame) { if (g_sym.setFrame) g_sym.setFrame(a, baseFrame); else SetAtomicParent(a, baseFrame); }
            g_sym.addAtomic(st.clump, a);
            g_atomicOwner[a] = subjectId;
            if (k == 0) st.activeAtomic[1] = a;
            else st.extraAtomics.push_back(a);
        }
        VFM_LOGI("FullBody applied %s (%d atomics) to subject=%u", dff.c_str(), (int)atomics.size(), (unsigned)subjectId);
        return;
    }

    // Legacy 4-part split mode (f_head/f_torso/f_legs/f_feet)
    void* legHier = nullptr;
    if (!isHide) {
        legHier = g_sym.getAnimHier ? g_sym.getAnimHier(st.clump) : nullptr;
        if (!legHier) {
            VFM_LOGE("Skip slot %d (%s): hier is NULL", slot, dff.c_str());
            return;
        }
    }
    std::vector<void*> atomics = isHide ? std::vector<void*>{} : LoadFreshAtomics(dff, txd);
    if (!isHide && atomics.empty()) {
        VFM_LOGE("Skip slot %d (%s) — failed to load, keeping current model", slot, dff.c_str());
        return;
    }
    if (st.activeAtomic[idx]) {
        g_sym.remAtomic(st.clump, st.activeAtomic[idx]);
        g_atomicOwner.erase(st.activeAtomic[idx]);
        st.activeAtomic[idx] = nullptr;
    }
    if (!st.origRemoved) {
        g_sym.remAtomic(st.clump, st.origAtomic);
        st.origRemoved = true;
    }
    if (!atomics.empty()) {
        void* newAtomic = atomics[0];
        if (legHier && g_sym.skinSetHier) g_sym.skinSetHier(newAtomic, legHier);
        void* baseFrame = GetAtomicParent(st.origAtomic);
        if (baseFrame) { if (g_sym.setFrame) g_sym.setFrame(newAtomic, baseFrame); else SetAtomicParent(newAtomic, baseFrame); }
        g_sym.addAtomic(st.clump, newAtomic);
        st.activeAtomic[idx] = newAtomic;
        g_atomicOwner[newAtomic] = subjectId;
        VFM_LOGI("Applied slot=%d dff=%s to subject=%u", slot, dff.c_str(), (unsigned)subjectId);
    }
}

} // namespace ViceFemaleMob