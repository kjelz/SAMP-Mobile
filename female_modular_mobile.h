#pragma once
// ViceRP-VN: Modular Female Ped Port (Safe / Crash-Proof v2) for SAMP-Mobile-2.10
// Fixes SIGSEGV when tapping female clothes (slots 50..53):
// 1. Passes valid &len, &ver to RwStreamFindChunk (never nullptr).
// 2. Uses architecture-aware RwObject::parent offset (+0x04 32-bit, +0x08 64-bit).
// 3. Never removes origAtomic if target .dff is missing or fails to load.
// 4. Guards against double-adding the same RpAtomic* across peds/re-selects.
// 5. Uses Push/Set/PopCurrentTxd if symbols exist in libGTASA.so.
// 6. Logs clearly to Android logcat (tag: ViceFemaleMob).

#include <android/log.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#define VFM_LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "ViceFemaleMob", __VA_ARGS__)
#define VFM_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ViceFemaleMob", __VA_ARGS__)

namespace ViceFemaleMob {

typedef void* (*tClumpForAll)(void* clump, void* (*cb)(void* atomic, void* data), void* data);
typedef void* (*tClumpAtomic)(void* clump, void* atomic);
typedef void* (*tAtomicClone)(void* atomic);
typedef void* (*tSkinSetHAnim)(void* atomic, void* hier);
typedef void* (*tGetAnimHier)(void* clump);
typedef void* (*tRwStreamOpen)(int type, int accessType, const void* data);
typedef int   (*tRwStreamClose)(void* stream, void* data);
typedef int   (*tRwStreamFindChunk)(void* stream, uint32_t type, uint32_t* len, uint32_t* ver);
typedef void* (*tRpClumpStreamRead)(void* stream);
typedef void  (*tVoidFn)();
typedef int   (*tFindTxdSlot)(const char* name);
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
    tRwStreamOpen      streamOpen  = nullptr;
    tRwStreamClose     streamClose = nullptr;
    tRwStreamFindChunk findChunk   = nullptr;
    tRpClumpStreamRead clumpRead   = nullptr;
    tVoidFn            pushTxd     = nullptr;
    tVoidFn            popTxd      = nullptr;
    tFindTxdSlot       findTxd     = nullptr;
    tSetCurrentTxd     setTxd      = nullptr;
};

static Sym g_sym;
static std::map<std::string, void*> g_partAtomicCache;
static std::map<void*, uint16_t>    g_atomicOwner;

struct PedState {
    void* clump = nullptr;
    void* origAtomic = nullptr;
    void* activeAtomic[4] = { nullptr, nullptr, nullptr, nullptr };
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
    g_sym.streamOpen  = (tRwStreamOpen)dlsym(h, "_Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv");
    g_sym.streamClose = (tRwStreamClose)dlsym(h, "_Z13RwStreamCloseP8RwStreamPv");
    g_sym.findChunk   = (tRwStreamFindChunk)dlsym(h, "_Z17RwStreamFindChunkP8RwStreamjPjS1_");
    g_sym.clumpRead   = (tRpClumpStreamRead)dlsym(h, "_Z17RpClumpStreamReadP8RwStream");

    // Optional TXD store helpers (safe if missing)
    g_sym.pushTxd = (tVoidFn)dlsym(h, "_ZN9CTxdStore14PushCurrentTxdEv");
    g_sym.popTxd  = (tVoidFn)dlsym(h, "_ZN9CTxdStore13PopCurrentTxdEv");
    g_sym.findTxd = (tFindTxdSlot)dlsym(h, "_ZN9CTxdStore11FindTxdSlotEPKc");
    g_sym.setTxd  = (tSetCurrentTxd)dlsym(h, "_ZN9CTxdStore13SetCurrentTxdEi");

    g_sym.ok = g_sym.clumpForAll && g_sym.addAtomic && g_sym.remAtomic &&
               g_sym.streamOpen  && g_sym.streamClose && g_sym.findChunk && g_sym.clumpRead;

    VFM_LOGI("EnsureSyms ok=%d clone=%d hier=%d txd=%d",
        (int)g_sym.ok, (int)(g_sym.atomicClone != nullptr),
        (int)(g_sym.getAnimHier != nullptr), (int)(g_sym.findTxd != nullptr));
    return g_sym.ok;
}

static inline void* GetRwObject(void* pedGta) {
    if (!pedGta) return nullptr;
#if defined(__aarch64__) || defined(__x86_64__)
    // Safety guard: do not blindly dereference 32-bit +0x18 offset on 64-bit builds
    return nullptr;
#else
    return *(void**)((char*)pedGta + 0x18);
#endif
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

static void* LoadPartAtomic(const std::string& dffName, const std::string& txdName) {
    if (dffName.empty() || dffName == "none" || dffName == "hide") return nullptr;
    auto it = g_partAtomicCache.find(dffName);
    if (it != g_partAtomicCache.end()) {
        void* base = it->second;
        if (!base) return nullptr;
        return g_sym.atomicClone ? g_sym.atomicClone(base) : base;
    }

    const char* prefixes[] = {
        "/storage/emulated/0/Android/data/com.vicerp.mobile/files/female/",
        "/sdcard/Android/data/com.vicerp.mobile/files/female/"
    };
    FILE* f = nullptr;
    std::string usedPath;
    for (int i = 0; i < 2; i++) {
        std::string p = std::string(prefixes[i]) + dffName + ".dff";
        f = fopen(p.c_str(), "rb");
        if (f) { usedPath = p; break; }
    }
    if (!f) {
        VFM_LOGE("Missing DFF: %s.dff", dffName.c_str());
        g_partAtomicCache[dffName] = nullptr;
        return nullptr;
    }

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 8 * 1024 * 1024) {
        fclose(f);
        VFM_LOGE("Invalid DFF size (%ld): %s", sz, usedPath.c_str());
        g_partAtomicCache[dffName] = nullptr;
        return nullptr;
    }

    std::vector<uint8_t> buf((size_t)sz);
    size_t got = fread(buf.data(), 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) {
        VFM_LOGE("Short read for %s", usedPath.c_str());
        return nullptr;
    }

    // Bind TXD store if available so texture pointers resolve safely
    bool txdPushed = false;
    if (g_sym.pushTxd && g_sym.popTxd && g_sym.findTxd && g_sym.setTxd) {
        const char* wantTxd = (txdName.empty() || txdName == "default") ? "nurgrl3" : txdName.c_str();
        int slot = g_sym.findTxd(wantTxd);
        if (slot < 0) slot = g_sym.findTxd("nurgrl3");
        if (slot >= 0) {
            g_sym.pushTxd();
            g_sym.setTxd(slot);
            txdPushed = true;
        }
    }

    struct RwMem { uint8_t* start; uint32_t len; } mem = { buf.data(), (uint32_t)sz };
    void* clump = nullptr;
    void* s = g_sym.streamOpen(3, 1, &mem);
    if (s) {
        uint32_t chunkLen = 0, chunkVer = 0;
        if (g_sym.findChunk(s, 0x10, &chunkLen, &chunkVer)) {
            clump = g_sym.clumpRead(s);
        } else {
            VFM_LOGE("rwID_CLUMP not found in %s", usedPath.c_str());
        }
        g_sym.streamClose(s, nullptr);
    }

    if (txdPushed) g_sym.popTxd();

    void* atomic = GetFirstAtomic(clump);
    if (atomic && clump && g_sym.remAtomic) {
        g_sym.remAtomic(clump, atomic);
    }
    VFM_LOGI("Loaded %s -> clump=%p atomic=%p txdPushed=%d", dffName.c_str(), clump, atomic, (int)txdPushed);
    g_partAtomicCache[dffName] = atomic;
    if (!atomic) return nullptr;
    return g_sym.atomicClone ? g_sym.atomicClone(atomic) : atomic;
}

static void ApplyPartToPed(uint16_t subjectId, void* pedGta, int slot, const std::string& dff, const std::string& txd) {
    if (!pedGta || slot < 50 || slot > 53) return;
    if (!EnsureSyms()) return;

    void* rwObj = GetRwObject(pedGta);
    if (!rwObj) {
        VFM_LOGE("GetRwObject returned null for subject=%u slot=%d", (unsigned)subjectId, slot);
        return;
    }

    PedState& st = g_pedStates[subjectId];
    if (st.clump != rwObj) {
        st.clump = rwObj;
        st.origAtomic = GetFirstAtomic(rwObj);
        for (int i = 0; i < 4; i++) st.activeAtomic[i] = nullptr;
        st.origRemoved = false;
    }
    if (!st.origAtomic) return;

    bool isHide = (dff.empty() || dff == "none" || dff == "hide");
    int idx = slot - 50;

    // Load new part FIRST — never strip origAtomic if missing/failed!
    void* newAtomic = isHide ? nullptr : LoadPartAtomic(dff, txd);
    if (!isHide && !newAtomic) {
        VFM_LOGE("Skip slot %d (%s) — failed to load, keeping current model", slot, dff.c_str());
        return;
    }

    // Remove previous atomic in this slot safely
    if (st.activeAtomic[idx]) {
        g_sym.remAtomic(st.clump, st.activeAtomic[idx]);
        g_atomicOwner.erase(st.activeAtomic[idx]);
        st.activeAtomic[idx] = nullptr;
    }

    // Only hide origAtomic once we actually have a valid replacement or explicit hide
    if (!st.origRemoved) {
        g_sym.remAtomic(st.clump, st.origAtomic);
        st.origRemoved = true;
    }

    if (newAtomic) {
        // Guard against double-attaching an uncloned cached atomic across peds
        auto ownIt = g_atomicOwner.find(newAtomic);
        if (ownIt != g_atomicOwner.end() && ownIt->second != subjectId) {
            VFM_LOGE("Atomic %p already owned by %u, skipping for %u", newAtomic, (unsigned)ownIt->second, (unsigned)subjectId);
            return;
        }
        void* hier = g_sym.getAnimHier ? g_sym.getAnimHier(st.clump) : nullptr;
        if (hier && g_sym.skinSetHier) g_sym.skinSetHier(newAtomic, hier);
        void* baseFrame = GetAtomicParent(st.origAtomic);
        if (baseFrame) SetAtomicParent(newAtomic, baseFrame);
        g_sym.addAtomic(st.clump, newAtomic);
        st.activeAtomic[idx] = newAtomic;
        g_atomicOwner[newAtomic] = subjectId;
        VFM_LOGI("Applied slot=%d dff=%s to subject=%u", slot, dff.c_str(), (unsigned)subjectId);
    }
}

} // namespace ViceFemaleMob