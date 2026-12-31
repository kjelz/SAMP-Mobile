#pragma once
#include <jni.h>
#include <dirent.h>
#include <sys/stat.h>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include "../main.h"
#include "../java/jniutil.h"
#include "RW/RenderWare.h"

extern JavaVM* javaVM;
extern CJavaWrapper* pJavaWrapper;
extern char* g_pszStorage;

namespace ViceModLoader {
struct ModEntry { std::string path; bool isAsset; };
static std::mutex g_mtx;
static bool g_inited = false;
static std::unordered_map<std::string, ModEntry> g_entries;
static std::unordered_map<std::string, RwTexture*> g_cache;

static inline std::string ToLower(const char* s) {
    std::string out;
    if (!s) return out;
    out.reserve(strlen(s));
    for (const unsigned char* p = (const unsigned char*)s; *p; ++p)
        out.push_back((char)std::tolower(*p));
    return out;
}

static inline bool ExtractStem(const std::string& fn, std::string& stem) {
    size_t dot = fn.find_last_of('.');
    if (dot == std::string::npos || dot == 0) return false;
    std::string ext = ToLower(fn.c_str() + dot + 1);
    if (ext != "png" && ext != "jpg" && ext != "jpeg" && ext != "webp") return false;
    stem = ToLower(fn.substr(0, dot).c_str());
    return !stem.empty();
}

static void ScanDisk(const std::string& dirPath, int depth) {
    if (depth > 5) return;
    DIR* dir = opendir(dirPath.c_str());
    if (!dir) return;
    struct dirent* ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        if (ent->d_name[0] == '.' && (!ent->d_name[1] || (ent->d_name[1] == '.' && !ent->d_name[2]))) continue;
        std::string full = dirPath;
        if (!full.empty() && full.back() != '/') full.push_back('/');
        full += ent->d_name;
        struct stat st {};
        if (stat(full.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) ScanDisk(full, depth + 1);
        else if (S_ISREG(st.st_mode)) {
            std::string stem;
            if (ExtractStem(ent->d_name, stem)) g_entries[stem] = { full, false };
        }
    }
    closedir(dir);
}

static void ScanAssets(JNIEnv* env, jobject am, jmethodID listMid, const std::string& rel, int depth) {
    if (depth > 5 || !am || !listMid) return;
    jstring jRel = env->NewStringUTF(rel.c_str());
    if (!jRel) return;
    jobjectArray arr = (jobjectArray)env->CallObjectMethod(am, listMid, jRel);
    if (env->ExceptionCheck()) { env->ExceptionClear(); arr = nullptr; }
    env->DeleteLocalRef(jRel);
    if (!arr) return;
    jsize len = env->GetArrayLength(arr);
    for (jsize i = 0; i < len; ++i) {
        jstring jName = (jstring)env->GetObjectArrayElement(arr, i);
        if (!jName) continue;
        const char* cName = env->GetStringUTFChars(jName, nullptr);
        std::string name = cName ? cName : "";
        if (cName) env->ReleaseStringUTFChars(jName, cName);
        env->DeleteLocalRef(jName);
        if (name.empty()) continue;
        std::string child = rel.empty() ? name : (rel + "/" + name);
        std::string stem;
        if (ExtractStem(name, stem)) {
            if (g_entries.find(stem) == g_entries.end()) g_entries[stem] = { child, true };
        } else if (name.find('.') == std::string::npos) {
            ScanAssets(env, am, listMid, child, depth + 1);
        }
    }
    env->DeleteLocalRef(arr);
}

static void EnsureInitLocked() {
    if (g_inited || !javaVM || !pJavaWrapper || !pJavaWrapper->activity) return;
    g_inited = true;
    if (g_pszStorage && g_pszStorage[0]) {
        std::string base = g_pszStorage;
        if (base.back() != '/') base.push_back('/');
        ScanDisk(base + "modloader", 0);
    }
    JNIEnv* env = nullptr; bool att = false;
    jint res = javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);
    if (res == JNI_EDETACHED) {
        if (javaVM->AttachCurrentThread(&env, nullptr) == JNI_OK && env) att = true; else env = nullptr;
    }
    if (env) {
        jclass actCls = env->GetObjectClass(pJavaWrapper->activity);
        jmethodID getAm = actCls ? env->GetMethodID(actCls, "getAssets", "()Landroid/content/res/AssetManager;") : nullptr;
        jobject am = getAm ? env->CallObjectMethod(pJavaWrapper->activity, getAm) : nullptr;
        if (env->ExceptionCheck()) { env->ExceptionClear(); am = nullptr; }
        if (am) {
            jclass amCls = env->GetObjectClass(am);
            jmethodID listMid = amCls ? env->GetMethodID(amCls, "list", "(Ljava/lang/String;)[Ljava/lang/String;") : nullptr;
            ScanAssets(env, am, listMid, "modloader", 0);
            if (amCls) env->DeleteLocalRef(amCls);
            env->DeleteLocalRef(am);
        }
        if (actCls) env->DeleteLocalRef(actCls);
        if (att) javaVM->DetachCurrentThread();
    }
}

static RwTexture* DecodeTex(const ModEntry& entry, const char* origName) {
    if (!javaVM || !pJavaWrapper || !pJavaWrapper->activity) return nullptr;
    JNIEnv* env = nullptr; bool att = false;
    jint res = javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);
    if (res == JNI_EDETACHED) {
        if (javaVM->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return nullptr;
        att = true;
    } else if (res != JNI_OK || !env) return nullptr;
    auto clr = [&]() { if (env->ExceptionCheck()) env->ExceptionClear(); };
    jobject bmp = nullptr;
    jclass bfCls = env->FindClass("android/graphics/BitmapFactory");
    if (bfCls) {
        if (entry.isAsset) {
            jclass actCls = env->GetObjectClass(pJavaWrapper->activity);
            jmethodID getAm = actCls ? env->GetMethodID(actCls, "getAssets", "()Landroid/content/res/AssetManager;") : nullptr;
            jobject am = getAm ? env->CallObjectMethod(pJavaWrapper->activity, getAm) : nullptr;
            clr();
            if (am) {
                jclass amCls = env->GetObjectClass(am);
                jmethodID openMid = amCls ? env->GetMethodID(amCls, "open", "(Ljava/lang/String;)Ljava/io/InputStream;") : nullptr;
                jstring jPath = env->NewStringUTF(entry.path.c_str());
                jobject st = (openMid && jPath) ? env->CallObjectMethod(am, openMid, jPath) : nullptr;
                clr();
                if (st) {
                    jmethodID dec = env->GetStaticMethodID(bfCls, "decodeStream", "(Ljava/io/InputStream;)Landroid/graphics/Bitmap;");
                    bmp = dec ? env->CallStaticObjectMethod(bfCls, dec, st) : nullptr;
                    clr();
                    jclass isCls = env->GetObjectClass(st);
                    jmethodID cl = isCls ? env->GetMethodID(isCls, "close", "()V") : nullptr;
                    if (cl) { env->CallVoidMethod(st, cl); clr(); }
                    if (isCls) env->DeleteLocalRef(isCls);
                    env->DeleteLocalRef(st);
                }
                if (jPath) env->DeleteLocalRef(jPath);
                if (amCls) env->DeleteLocalRef(amCls);
                env->DeleteLocalRef(am);
            }
            if (actCls) env->DeleteLocalRef(actCls);
        } else {
            jmethodID decF = env->GetStaticMethodID(bfCls, "decodeFile", "(Ljava/lang/String;)Landroid/graphics/Bitmap;");
            jstring jPath = env->NewStringUTF(entry.path.c_str());
            bmp = (decF && jPath) ? env->CallStaticObjectMethod(bfCls, decF, jPath) : nullptr;
            clr();
            if (jPath) env->DeleteLocalRef(jPath);
        }
        env->DeleteLocalRef(bfCls);
    }
    RwTexture* tex = nullptr;
    if (bmp) {
        jclass bc = env->GetObjectClass(bmp);
        jmethodID gW = env->GetMethodID(bc, "getWidth", "()I");
        jmethodID gH = env->GetMethodID(bc, "getHeight", "()I");
        jmethodID gP = env->GetMethodID(bc, "getPixels", "([IIIIIII)V");
        jmethodID rc = env->GetMethodID(bc, "recycle", "()V");
        jint w = gW ? env->CallIntMethod(bmp, gW) : 0;
        jint h = gH ? env->CallIntMethod(bmp, gH) : 0;
        if (w > 0 && h > 0 && w <= 2048 && h <= 2048 && gP) {
            jintArray arr = env->NewIntArray(w * h);
            if (arr) {
                env->CallVoidMethod(bmp, gP, arr, 0, w, 0, 0, w, h);
                clr();
                jint* argb = env->GetIntArrayElements(arr, nullptr);
                if (argb) {
                    RwRaster* r = RwRasterCreate(w, h, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
                    if (r) {
                        uint8_t* dst = (uint8_t*)RwRasterLock(r, 0, rwRASTERLOCKWRITE);
                        if (dst) {
                            for (int i = 0; i < w * h; ++i) {
                                uint32_t c = (uint32_t)argb[i];
                                dst[i * 4 + 0] = (uint8_t)((c >> 16) & 0xFF);
                                dst[i * 4 + 1] = (uint8_t)((c >> 8) & 0xFF);
                                dst[i * 4 + 2] = (uint8_t)(c & 0xFF);
                                dst[i * 4 + 3] = (uint8_t)((c >> 24) & 0xFF);
                            }
                            RwRasterUnlock(r);
                            tex = RwTextureCreate(r);
                            if (tex) {
                                if (origName) { strncpy(tex->name, origName, 31); tex->name[31] = 0; }
                                RwTextureSetFilterMode(tex, (RwTextureFilterMode)2);
                                RwTextureSetAddressing(tex, (RwTextureAddressMode)1);
                            }
                        }
                    }
                    env->ReleaseIntArrayElements(arr, argb, JNI_ABORT);
                }
                env->DeleteLocalRef(arr);
            }
        }
        if (rc) { env->CallVoidMethod(bmp, rc); clr(); }
        if (bc) env->DeleteLocalRef(bc);
        env->DeleteLocalRef(bmp);
    }
    if (att) javaVM->DetachCurrentThread();
    return tex;
}

static inline bool IsHiddenRadarTex(const char* n) {
    if (!n || !n[0]) return false;
    return !strcasecmp(n,"radardisc")||!strcasecmp(n,"radarringplane")||!strcasecmp(n,"radardisc_rect")||!strcasecmp(n,"radar_frame")||!strcasecmp(n,"radar_disc")||!strcasecmp(n,"radarring")||!strcasecmp(n,"radar_rect")||!strcasecmp(n,"radar_border")||!strcasecmp(n,"hud_radar")||!strcasecmp(n,"radar_north");
}
static RwTexture* GetTransparentTex() {
    static RwTexture* s_empty = nullptr;
    if (!s_empty) {
        RwRaster* r = RwRasterCreate(2, 2, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
        if (r) {
            uint8_t* dst = (uint8_t*)RwRasterLock(r, 0, rwRASTERLOCKWRITE);
            if (dst) { memset(dst, 0, 16); RwRasterUnlock(r); }
            s_empty = RwTextureCreate(r);
            if (s_empty) { strncpy(s_empty->name, "vice_empty", 31); RwTextureAddRef(s_empty); }
        }
    }
    if (s_empty) RwTextureAddRef(s_empty);
    return s_empty;
}

static inline RwTexture* TryGetTexture(const char* name) {
    if (!name || !name[0]) return nullptr;
    if (IsHiddenRadarTex(name)) return GetTransparentTex();
    std::lock_guard<std::mutex> lk(g_mtx);
    EnsureInitLocked();
    if (g_entries.empty()) return nullptr;
    std::string key = ToLower(name);
    auto it = g_entries.find(key);
    if (it == g_entries.end()) return nullptr;
    auto cit = g_cache.find(key);
    if (cit != g_cache.end()) {
        if (cit->second) RwTextureAddRef(cit->second);
        return cit->second;
    }
    RwTexture* tex = DecodeTex(it->second, name);
    g_cache[key] = tex;
    if (tex) RwTextureAddRef(tex);
    return tex;
}
}
