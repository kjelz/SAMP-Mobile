#pragma once
// ViceRP-VN: Modular Female Ped Port for Android SAMP-Mobile-2.10 (libGTASA.so)
// Uses dlopen/dlsym so compilation never depends on custom headers.
// Slots: 50=head, 51=torso, 52=legs, 53=feet (dff="none" hides that slot).

#include <dlfcn.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace ViceFemaleMob {

typedef void* (*tClumpForAll)(void* clump, void* (*cb)(void* atomic, void* data), void* data);
typedef void* (*tClumpAtomic)(void* clump, void* atomic);
typedef void* (*tSkinSetHAnim)(void* atomic, void* hier);
typedef void* (*tGetAnimHier)(void* clump);
typedef void* (*tRwStreamOpen)(int type, int accessType, const void* data);
typedef int   (*tRwStreamClose)(void* stream, void* data);
typedef int   (*tRwStreamFindChunk)(void* stream, uint32_t type, uint32_t* len, uint32_t* ver);
typedef void* (*tRpClumpStreamRead)(void* stream);

struct Sym {
    bool init = false;
    tClumpForAll       clumpForAll = nullptr;
    tClumpAtomic       addAtomic   = nullptr;
    tClumpAtomic       remAtomic   = nullptr;
    tSkinSetHAnim      skinSetHier = nullptr;
    tGetAnimHier       getAnimHier = nullptr;
    tRwStreamOpen      streamOpen  = nullptr;
    tRwStreamClose     streamClose = nullptr;
    tRwStreamFindChunk findChunk   = nullptr;
    tRpClumpStreamRead clumpRead   = nullptr;
};

static Sym g_sym;
static std::map<std::string, void*> g_partAtomicCache;

struct PedState {
    void* clump = nullptr;
    void* origAtomic = nullptr;
    void* activeAtomic[4] = { nullptr, nullptr, nullptr, nullptr };
    bool  origRemoved = false;
};

static std::map<uint16_t, PedState> g_pedStates;

static bool EnsureSyms() {
    if (g_sym.init) return g_sym.clumpForAll && g_sym.addAtomic && g_sym.remAtomic && g_sym.clumpRead;
    g_sym.init = true;
    void* h = dlopen("libGTASA.so", RTLD_LAZY);
    if (!h) return false;
    g_sym.clumpForAll = (tClumpForAll)dlsym(h, "_Z20RpClumpForAllAtomicsP7RpClumpPFP8RpAtomicS2_PvES3_");
    g_sym.addAtomic   = (tClumpAtomic)dlsym(h, "_Z16RpClumpAddAtomicP7RpClumpP8RpAtomic");
    g_sym.remAtomic   = (tClumpAtomic)dlsym(h, "_Z19RpClumpRemoveAtomicP7RpClumpP8RpAtomic");
    g_sym.skinSetHier = (tSkinSetHAnim)dlsym(h, "_Z29RpSkinAtomicSetHAnimHierarchyP8RpAtomicP16RpHAnimHierarchy");
    g_sym.getAnimHier = (tGetAnimHier)dlsym(h, "_Z29GetAnimHierarchyFromSkinClumpP7RpClump");
    g_sym.streamOpen  = (tRwStreamOpen)dlsym(h, "_Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv");
    g_sym.streamClose = (tRwStreamClose)dlsym(h, "_Z13RwStreamCloseP8RwStreamPv");
    g_sym.findChunk   = (tRwStreamFindChunk)dlsym(h, "_Z17RwStreamFindChunkP8RwStreamjPjS1_");
    g_sym.clumpRead   = (tRpClumpStreamRead)dlsym(h, "_Z17RpClumpStreamReadP8RwStream");
    return g_sym.clumpForAll && g_sym.addAtomic && g_sym.remAtomic && g_sym.clumpRead;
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

static void* LoadPartAtomic(const std::string& dffName) {
    if (dffName.empty() || dffName == "none" || dffName == "hide") return nullptr;
    auto it = g_partAtomicCache.find(dffName);
    if (it != g_partAtomicCache.end()) return it->second;

    if (!g_sym.streamOpen || !g_sym.findChunk || !g_sym.clumpRead || !g_sym.streamClose) return nullptr;

    // Try standard ViceRP Mobile cache paths
    const char* prefixes[] = {
        "/storage/emulated/0/Android/data/com.vicerp.mobile/files/female/",
        "/sdcard/Android/data/com.vicerp.mobile/files/female/"
    };
    FILE* f = nullptr;
    for (int i = 0; i < 2; i++) {
        std::string p = std::string(prefixes[i]) + dffName + ".dff";
        f = fopen(p.c_str(), "rb");
        if (f) break;
    }
    if (!f) {
        g_partAtomicCache[dffName] = nullptr;
        return nullptr;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 8 * 1024 * 1024) { fclose(f); return nullptr; }
    std::vector<uint8_t> buf((size_t)sz);
    fread(buf.data(), 1, (size_t)sz, f);
    fclose(f);

    struct RwMem { uint8_t* start; uint32_t len; } mem = { buf.data(), (uint32_t)sz };
    void* clump = nullptr;
    void* s = g_sym.streamOpen(3, 1, &mem);
    if (s) {
        if (g_sym.findChunk(s, 0x10, nullptr, nullptr)) {
            clump = g_sym.clumpRead(s);
        }
        g_sym.streamClose(s, nullptr);
    }

    void* atomic = GetFirstAtomic(clump);
    if (atomic && clump && g_sym.remAtomic) {
        g_sym.remAtomic(clump, atomic);
    }
    g_partAtomicCache[dffName] = atomic;
    return atomic;
}

static void ApplyPartToPed(uint16_t subjectId, void* pedGta, int slot, const std::string& dff, const std::string& /*txd*/) {
    if (!pedGta || slot < 50 || slot > 53) return;
    if (!EnsureSyms()) return;

    // On Android GTA:SA 2.10, CEntity::m_pRwObject is at offset +0x18 (32-bit) / check arm64 if needed
    void* rwObj = *(void**)((char*)pedGta + 0x18);
    if (!rwObj) return;

    PedState& st = g_pedStates[subjectId];
    if (st.clump != rwObj) {
        st.clump = rwObj;
        st.origAtomic = GetFirstAtomic(rwObj);
        for (int i = 0; i < 4; i++) st.activeAtomic[i] = nullptr;
        st.origRemoved = false;
    }
    if (!st.origAtomic) return;

    int idx = slot - 50;
    if (!st.origRemoved) {
        g_sym.remAtomic(st.clump, st.origAtomic);
        st.origRemoved = true;
    }

    if (st.activeAtomic[idx]) {
        g_sym.remAtomic(st.clump, st.activeAtomic[idx]);
        st.activeAtomic[idx] = nullptr;
    }

    void* newAtomic = LoadPartAtomic(dff);
    if (newAtomic) {
        void* hier = g_sym.getAnimHier ? g_sym.getAnimHier(st.clump) : nullptr;
        if (hier && g_sym.skinSetHier) g_sym.skinSetHier(newAtomic, hier);
        void* baseFrame = *(void**)((char*)st.origAtomic + 0x04);
        if (baseFrame) *(void**)((char*)newAtomic + 0x04) = baseFrame;
        g_sym.addAtomic(st.clump, newAtomic);
        st.activeAtomic[idx] = newAtomic;
    }
}

} // namespace ViceFemaleMob