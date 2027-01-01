// BH2000-NX playable slice PoC #2
// Real BH2000 Sky / NewTerrain / MyBunker / Barge1A geometry + TMAP8/RGB
// textures, rendered with the BH2002-NX Switch GLES2 platform layer.
//
// SD layout: sdmc:/switch/BH2000-PoC/data/...
// Boots into the 3D scene.  Right stick = aim, ZR or A = fire, B = menu.

#include "assets/images.hpp"
#include "assets/loc.hpp"
#include "audio/switch_audio.hpp"
#include "bh2000/bh2000_level.hpp"
#include "bh2000/bh2000_world.hpp"
#include "core/bh2_engine.hpp"
#include "platform/fs.hpp"
#include "render/gles_renderer.hpp"
#include "texparser.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <switch.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

static const char* kDataRoot = "sdmc:/switch/BH2000-PoC/data";

static EGLDisplay g_eglDisplay = EGL_NO_DISPLAY;
static EGLContext g_eglContext = EGL_NO_CONTEXT;
static EGLSurface g_eglSurface = EGL_NO_SURFACE;

static bool InitEgl(NWindow* win) {
    g_eglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!g_eglDisplay) return false;
    eglInitialize(g_eglDisplay, nullptr, nullptr);
    if (!eglBindAPI(EGL_OPENGL_ES_API)) return false;

    EGLConfig config;
    EGLint numConfigs = 0;
    static const EGLint fbAttrs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE
    };
    if (!eglChooseConfig(g_eglDisplay, fbAttrs, &config, 1, &numConfigs) || numConfigs == 0) return false;
    g_eglSurface = eglCreateWindowSurface(g_eglDisplay, config, win, nullptr);
    if (!g_eglSurface) return false;
    static const EGLint ctxAttrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    g_eglContext = eglCreateContext(g_eglDisplay, config, EGL_NO_CONTEXT, ctxAttrs);
    if (!g_eglContext) return false;
    eglMakeCurrent(g_eglDisplay, g_eglSurface, g_eglSurface, g_eglContext);
    eglSwapInterval(g_eglDisplay, 1);
    return true;
}

static void DeinitEgl() {
    if (g_eglDisplay != EGL_NO_DISPLAY) {
        eglMakeCurrent(g_eglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (g_eglContext != EGL_NO_CONTEXT) eglDestroyContext(g_eglDisplay, g_eglContext);
        if (g_eglSurface != EGL_NO_SURFACE) eglDestroySurface(g_eglDisplay, g_eglSurface);
        eglTerminate(g_eglDisplay);
    }
    g_eglDisplay = EGL_NO_DISPLAY;
    g_eglContext = EGL_NO_CONTEXT;
    g_eglSurface = EGL_NO_SURFACE;
}

struct PcxArt {
    const char* path;
    bh2::assets::Image image;
};

static bh2::assets::Image FromBlImage(const bl::Image& src) {
    bh2::assets::Image out;
    out.width = src.w;
    out.height = src.h;
    out.hasAlpha = true;
    out.rgba.resize(src.pixels.size() * 4);
    for (std::size_t i = 0; i < src.pixels.size(); ++i) {
        const uint32_t c = src.pixels[i];
        out.rgba[i * 4 + 0] = bl::red(c);
        out.rgba[i * 4 + 1] = bl::green(c);
        out.rgba[i * 4 + 2] = bl::blue(c);
        out.rgba[i * 4 + 3] = bl::alpha(c);
    }
    return out;
}

// Column-major 4x4 helpers for the GLES2 3D shader.
static void MatMul4(const float* a, const float* b, float* out) {
    float r[16];
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            r[c * 4 + row] =
                a[0 * 4 + row] * b[c * 4 + 0] +
                a[1 * 4 + row] * b[c * 4 + 1] +
                a[2 * 4 + row] * b[c * 4 + 2] +
                a[3 * 4 + row] * b[c * 4 + 3];
        }
    }
    std::memcpy(out, r, sizeof(r));
}

static void MakePerspective(float fovyDeg, float aspect, float nearZ, float farZ, float* m) {
    std::memset(m, 0, 16 * sizeof(float));
    const float f = 1.0f / std::tan(fovyDeg * 0.5f * 3.14159265358979323846f / 180.0f);
    m[0] = f / aspect;
    m[5] = f;
    m[10] = (farZ + nearZ) / (nearZ - farZ);
    m[11] = -1.0f;
    m[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
}

static void LookAt(const float* eye, const float* center, const float* up, float* m) {
    float f[3] = {center[0] - eye[0], center[1] - eye[1], center[2] - eye[2]};
    float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (fl > 1e-8f) { f[0] /= fl; f[1] /= fl; f[2] /= fl; }
    float s[3] = {f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0]};
    float sl = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    if (sl > 1e-8f) { s[0] /= sl; s[1] /= sl; s[2] /= sl; }
    float u[3] = {s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0]};
    std::memset(m, 0, 16 * sizeof(float));
    m[0] = s[0]; m[4] = s[1]; m[8] = s[2];
    m[1] = u[0]; m[5] = u[1]; m[9] = u[2];
    m[2] = -f[0]; m[6] = -f[1]; m[10] = -f[2];
    m[12] = -(s[0] * eye[0] + s[1] * eye[1] + s[2] * eye[2]);
    m[13] = -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]);
    m[14] = (f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2]);
    m[15] = 1.0f;
}

struct CameraState {
    float yaw = 0.0f;
    float pitch = -0.11f; // look slightly down toward the beach
};

static void CameraForward(const CameraState& c, float* f) {
    const float cp = std::cos(c.pitch), sp = std::sin(c.pitch);
    f[0] = std::sin(c.yaw) * cp;
    f[1] = sp;
    f[2] = -std::cos(c.yaw) * cp;
}

static void BuildViewProjAt(const CameraState& cam, float eyeY, float* out) {
    const float eye[3] = {0.0f, eyeY, 0.0f};
    float f[3];
    CameraForward(cam, f);
    const float center[3] = {eye[0] + f[0], eye[1] + f[1], eye[2] + f[2]};
    static const float up[3] = {0.0f, 1.0f, 0.0f};
    float view[16], proj[16];
    LookAt(eye, center, up, view);
    MakePerspective(60.0f, 1280.0f / 720.0f, 10.0f, 80000.0f, proj);
    MatMul4(proj, view, out);
}

static void BuildViewProj(const CameraState& cam, float* out) {
    BuildViewProjAt(cam, 800.0f, out);
}

static bool RayHitsUnit(const CameraState& cam, float x, float centerY, float z,
                        float halfW, float halfH) {
    float f[3];
    CameraForward(cam, f);
    if (f[2] > -0.001f) return false;
    const float eyeY = 800.0f;
    const float t = z / f[2];
    if (t <= 0.0f) return false;
    const float rx = f[0] * t;
    const float ry = eyeY + f[1] * t;
    return std::fabs(rx - x) < halfW && std::fabs(ry - centerY) < halfH;
}

struct UnitSpec {
    const char* type;
    int hp;
    float baseY;
    float baseSpeed;
    float speedPerAggression;
    float laneSpacing;
    float centerY;
    float halfW;
    float halfH;
    bool air;
};

static const UnitSpec kUnitSpecs[] = {
    {"Barge",         3,    0.0f,  45.0f, 10.0f, 1000.0f,    90.0f,  225.0f, 120.0f, false},
    {"Tank",          5,    0.0f,  25.0f,  5.0f, 1000.0f,    70.0f,  140.0f,  90.0f, false},
    {"APC",           4,    0.0f,  30.0f,  4.0f, 1000.0f,    70.0f,  100.0f,  90.0f, false},
    {"Bomber",        8, 2600.0f,  35.0f,  4.0f, 2600.0f,   220.0f, 1900.0f, 550.0f, true},
    {"Jet",           3, 3000.0f,  90.0f,  8.0f, 1400.0f,    80.0f,  450.0f, 200.0f, true},
    {"Helicopter1",   4, 1800.0f,  50.0f,  5.0f, 1300.0f,  -110.0f,  160.0f, 160.0f, true},
    {"Helicopter2",   6, 2200.0f,  40.0f,  4.0f, 1500.0f,  -130.0f,  240.0f, 220.0f, true},
    {"C130",          8, 2400.0f,  30.0f,  3.0f, 1600.0f,   185.0f, 1350.0f, 350.0f, true},
};

static const UnitSpec* FindUnitSpec(const std::string& type) {
    for (const UnitSpec& s : kUnitSpecs)
        if (type == s.type) return &s;
    return nullptr;
}

struct WorldTexSpec {
    int index;
    const char* file;
    const char* clut;
};

static const WorldTexSpec kWorldTex[] = {
    {0,   "SkyTop1024x1024.tmap8",     "SkyTop.clut"},
    {1,   "SkyCylinder1024x256.tmap8", "SkyCylinder.clut"},
    {2,   "Ocean512x256.tmap8",        "Ocean.clut"},
    {3,   "Terrain1024x1024.tmap8",    "Terrain1024.clut"},
    {14,  "Barge256x256.RGB",          nullptr},
    {15,  "M48x512x512.RGB",            nullptr},
    {16,  "M113x512x512.RGB",           nullptr},
    {17,  "Track32x128.RGB",            nullptr},
    {18,  "B52x256x512.RGB",            nullptr},
    {19,  "Phantom256x512.RGB",         nullptr},
    {20,  "C130x256x512.RGB",           nullptr},
    {21,  "Cobra128x640.RGB",           nullptr},
    {22,  "CH53x128x520.RGB",           nullptr},
    {23,  "WindowGlass256x256.rmap8",   "WindowGlass.clut"},
    {25,  "Prop64x64.tmap8",            "WindowGlass.clut"},
    {30,  "GunMetal256x256.rmap8",      "GunMetal.clut"},
    {474, "M48Burn512x512.tmap8",       "M48Burn.clut"},
    {475, "M113Burn512x512.tmap8",      "M113Burn.clut"},
    {483, "Canon256x256.rmap8",        "Canon.clut"},
    {471, "Terrain512x512.tmap8",      "Terrain512.clut"},
    {472, "SkyCylinder128x64.tmap8",   "SkyCylinder128.clut"},
    {476, "ConcreteTop256x256.tmap8",  "ConcreteTop.clut"},
};

static bool IsMenuPage(int page) { return page >= 0 && page <= 4; }

} // namespace

int main(int, char**) {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    NWindow* win = nwindowGetDefault();
    nwindowSetDimensions(win, 1280, 720);
    if (!InitEgl(win)) {
        std::printf("BH2000 PoC: EGL init failed\n");
        return 1;
    }

    bh2::fs::Init(kDataRoot);
    // The real BH2000->Bh2Engine path (new in this test build).  Keep the
    // legacy self-written slice above available as a fallback, but menu A
    // enters this engine view when construction succeeded.
    std::unique_ptr<bh2::core::Bh2Engine> engine;
    bool engineReady = false;
    try {
        bh2::core::Bh2StartSettings es = bh2::core::Bh2StartSettings::Default(0);
        es.Level = 0; // BH2000 first mission is Level_00.
        es.WindowSize = 640;
        es.Sound = false;
        es.DirectMouseAim = true;
        engine = std::make_unique<bh2::core::Bh2Engine>(es, 1);
        engine->ApplyPortSettings(0, 0, 0, true);
        // Equivalent of the old PoC camera: y=820 (engine default), pitch ~-0.11 rad.
        engine->camerax = -6.3f;
        engine->cameray = 0.0f;
        engine->cameraz = 0.0f;
        // Until the BH2000 VehicleManager/WeaponsManager migration is done,
        // the engine view is a static-scene renderer preview (camera only).
        // This prevents BH2002 object-range logic from making BH2000 units
        // float/disappear while still exercising the real Bh2Engine renderer.
        engine->Bh2000StaticPreview = true;
        engineReady = (engine->gamestatus == 3);
        std::printf("BH2000 PoC: Bh2Engine ready=%d status=%d level=%d polycount=%d surfaces=%zu "
                    "objects=%zu diags=%zu\n",
                    engineReady ? 1 : 0, engine->gamestatus, engine->level, engine->polycount,
                    engine->Surfaces.size(), engine->RenderList.Draws.size(),
                    engine->LoadDiagnostics.size());
        for (std::size_t i = 0; i < engine->LoadDiagnostics.size(); ++i) {
            std::printf("BH2000 PoC: engine diag %zu: %s\n", i, engine->LoadDiagnostics[i].c_str());
        }
    } catch (const std::exception& ex) {
        std::printf("BH2000 PoC: Bh2Engine construction FAILED: %s\n", ex.what());
    } catch (...) {
        std::printf("BH2000 PoC: Bh2Engine construction FAILED (unknown exception)\n");
    }
    PcxArt art[] = {
        {"scn/Beach.pcx", {}},
    };
    for (auto& a : art) {
        if (!bh2::assets::LoadImage(a.path, a.image, true))
            std::printf("BH2000 PoC: missing %s\n", a.path);
    }

    TexParser menuParser;
    std::vector<bh2::assets::Image> menuImages;
    const std::string menuPath = std::string(kDataRoot) + "/Menus.spr";
    if (menuParser.parseFile(menuPath)) {
        const int n = menuParser.getFrameCount();
        menuImages.resize(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            const bl::Image frame = menuParser.getFrame(i);
            if (!frame.isNull()) menuImages[static_cast<std::size_t>(i)] = FromBlImage(frame);
        }
        std::printf("BH2000 PoC: Menus.spr frames=%d\n", n);
    } else {
        std::printf("BH2000 PoC: Menus.spr parse FAILED\n");
    }

    const std::string worldDir = std::string(kDataRoot) + "/beachhead";
    bh2000::WorldData world;
    std::string worldError;
    bool worldOk = bh2000::LoadBh2000World(worldDir, world, worldError);
    if (worldOk) {
        std::printf("BH2000 PoC: world static batches=%zu barge batches=%zu\n",
                    world.staticBatches.size(), world.bargeBatches.size());
    } else {
        std::printf("BH2000 PoC: world load FAILED: %s\n", worldError.c_str());
    }
    std::map<int, bh2::assets::Image> worldImages;
    if (worldOk) {
        for (const auto& spec : kWorldTex) {
            TexParser tp;
            const std::string path = worldDir + "/" + spec.file;
            const bool ok = spec.clut
                ? tp.parseFile(path, worldDir + "/" + spec.clut)
                : tp.parseFile(path);
            if (!ok) {
                std::printf("BH2000 PoC: world texture %d FAILED: %s\n", spec.index, spec.file);
                continue;
            }
            const bl::Image img = tp.getImage(0);
            if (img.isNull()) continue;
            worldImages[spec.index] = FromBlImage(img);
        }
    }

    // Parse Level_00 once into mission values and Object/ObjectInc entities.
    int ammoMax = 250, ammoShellsMax = 15, ammoMissilesMax = 15, timeLimit = 120, aggression0 = 6;
    bh2000::LevelPlan plan;
    bool levelOk = false;
    {
        std::vector<uint8_t> lb;
        bh2000::LevelFile level;
        std::string le;
        if (bh2::fs::ReadAbsBytes(worldDir + "/Level_00", lb) &&
            bh2000::ParseLevel(lb, "Level_00", level, le) &&
            bh2000::BuildLevelPlan(level, plan, le)) {
            levelOk = true;
            if (plan.ammo > 0) ammoMax = plan.ammo;
            if (plan.ammoShells > 0) ammoShellsMax = plan.ammoShells;
            if (plan.ammoMissiles > 0) ammoMissilesMax = plan.ammoMissiles;
            if (plan.time > 0) timeLimit = plan.time;
            aggression0 = plan.aggression[0];
            int bargeCount = 0;
            for (const auto& e : plan.entities)
                if (e.objectType == "Barge" && e.visible) ++bargeCount;
            std::printf("BH2000 PoC: Level_00 plan bullets=%d shells=%d missiles=%d time=%d "
                        "aggression=%d entities=%zu visibleBarges=%d\n",
                        ammoMax, ammoShellsMax, ammoMissilesMax, timeLimit, aggression0,
                        plan.entities.size(), bargeCount);
        } else {
            std::printf("BH2000 PoC: Level_00 plan FAILED: %s\n", le.c_str());
        }
    }

    bh2::render::GlesRenderer renderer;
    if (!renderer.Init()) return 1;
    uint32_t tex[1] = {0};
    if (!art[0].image.rgba.empty()) tex[0] = renderer.CreateTexture(art[0].image, false, true);
    std::vector<uint32_t> menuTex(menuImages.size(), 0);
    for (std::size_t i = 0; i < menuImages.size(); ++i) {
        if (!menuImages[i].rgba.empty()) menuTex[i] = renderer.CreateTexture(menuImages[i], false, true);
    }
    std::map<int, uint32_t> worldTex;
    for (const auto& kv : worldImages) {
        if (!kv.second.rgba.empty()) worldTex[kv.first] = renderer.CreateTexture(kv.second, true, true);
    }
    worldImages.clear();

    bh2::assets::Localization loc;
    const bool locOk = loc.Load();
    if (locOk) renderer.SetLocalization(&loc);
    std::printf("BH2000 PoC: HUD font %s\n", locOk ? "loaded" : "MISSING");

    // BH2000 WAV SFX through the reused BH2002-NX audio mixer.
    bh2::audio::SwitchAudio audio;
    const bool audioOk = audio.Init();
    int sfxRifle = -1, sfxCannon = -1, sfxBig = -1, sfxHit = -1, sfxPrize = -1;
    if (audioOk) {
        sfxRifle = audio.LoadWavSfx("beachhead/Rifle.wav", 0.60f);
        sfxCannon = audio.LoadWavSfx("beachhead/CanonClose.wav", 0.85f);
        sfxBig = audio.LoadWavSfx("beachhead/ExBig.wav", 0.70f);
        sfxHit = audio.LoadWavSfx("beachhead/ExHit.wav", 0.55f);
        sfxPrize = audio.LoadWavSfx("beachhead/Prize.wav", 0.65f);
        if (audio.PlayMusic("beachhead/Beach.xm", true)) {
            std::printf("BH2000 PoC: music Beach.xm loaded\n");
        } else {
            std::printf("BH2000 PoC: music Beach.xm failed\n");
        }
    }
    std::printf("BH2000 PoC: audio %s; sfx slots rifle=%d cannon=%d big=%d hit=%d prize=%d\n",
                audioOk ? "initialized" : "FAILED", sfxRifle, sfxCannon, sfxBig, sfxHit, sfxPrize);

    struct BargeUnit {
        std::string type = "Barge";
        float x = 0.0f;
        float y = 0.0f;
        float z = -6000.0f;
        float spawnAt = 0.0f;
        int group = 0;
        int hp = 3;
        bool spawned = false;
        bool active = false;
        bool destroyed = false;
        bool escaped = false;
    };

    CameraState cam;
    std::vector<BargeUnit> units;
    std::map<std::string, int> typeCount;
    for (const auto& e : plan.entities) {
        if (e.visible && FindUnitSpec(e.objectType) && world.unitBatches.count(e.objectType))
            typeCount[e.objectType]++;
    }
    int totalTargets = 0;
    int destroyed = 0;
    int escaped = 0;
    int ammo = ammoMax;
    int ammoShells = ammoShellsMax;
    int weapon = 1; // 0 = machine gun (auto), 1 = cannon
    float fireCooldown = 0.0f;
    float timeLeft = static_cast<float>(timeLimit);
    int score = 0;
    float levelElapsed = 0.0f;
    float hitFlash = 0.0f;
    float shotFlash = 0.0f;
    int levelPhase = 0; // 0 level intro, 1 playing, 2 complete, 3 failed
    int page = 0;       // 0..4 menu pages, 5 legacy slice, 6 Bh2Engine level
    float engineAccumulator = 0.0f;
    float engineAimAccumX = 0.0f;
    float engineAimAccumY = 0.0f;
    char enginePendingKey = 0;
    bool engineFireDown = false;
    unsigned lastEngineShots = 0;
    constexpr float kEngineStep = 0.029f;

    auto prepareLevel = [&]() {
        units.clear();
        std::map<std::string, int> laneOf;
        double cumulative = 0.0;
        for (const auto& e : plan.entities) {
            if (!e.visible) continue;
            const UnitSpec* spec = FindUnitSpec(e.objectType);
            if (!spec || !world.unitBatches.count(e.objectType)) continue;
            cumulative += static_cast<double>(e.delay) / 1000.0;
            BargeUnit u;
            u.type = e.objectType;
            u.group = e.objectGroup;
            u.hp = spec->hp;
            u.y = spec->baseY;
            auto it = typeCount.find(e.objectType);
            const int n = (it == typeCount.end() || it->second <= 0) ? 1 : it->second;
            const int lanes = std::min(n, 6);
            const int lane = (laneOf[e.objectType]++) % lanes;
            u.x = (static_cast<float>(lane) - 0.5f * static_cast<float>(lanes - 1)) * spec->laneSpacing;
            u.z = -6000.0f;
            u.spawnAt = static_cast<float>(cumulative);
            units.push_back(u);
        }
        totalTargets = static_cast<int>(units.size());
        destroyed = 0;
        escaped = 0;
        levelElapsed = 0.0f;
        ammo = ammoMax;
        ammoShells = ammoShellsMax;
        weapon = 1;
        fireCooldown = 0.0f;
        timeLeft = static_cast<float>(timeLimit);
        score = 0;
        hitFlash = 0.0f;
        shotFlash = 0.0f;
        cam.yaw = 0.0f;
        cam.pitch = -0.11f;
        levelPhase = 0;
    };

    auto startLevel = [&]() {
        if (!worldOk || !levelOk) return;
        prepareLevel();
        if (units.empty()) {
            std::printf("BH2000 PoC: no visible supported Level_00 units\n");
            return;
        }
        page = 5;
    };

    auto startEngine = [&]() {
        if (!engineReady || !engine) return;
        engineAccumulator = 0.0f;
        engineAimAccumX = 0.0f;
        engineAimAccumY = 0.0f;
        enginePendingKey = 0;
        engineFireDown = false;
        engine->ResetBh2000PreviewGame();
        lastEngineShots = engine->Bh2000PreviewShots;
        // Populate RenderList before the first page-6 draw so there is no
        // blank frame while the 29ms fixed-step accumulator fills.
        bh2::core::Bh2FrameInput initial{};
        initial.CursorX = 320;
        initial.CursorY = 240;
        engine->Frame(initial);
        page = 6;
    };

    auto drawWorld = [&](bool drawUnits) {
        float vp[16];
        BuildViewProj(cam, vp);
        for (const auto& b : world.staticBatches) {
            auto it = worldTex.find(b.textureIndex);
            const uint32_t t = (it == worldTex.end()) ? 0 : it->second;
            renderer.DrawWorldTriangles(b.verts, t, it != worldTex.end(), vp);
        }
        if (!drawUnits) return;
        std::vector<float> shifted;
        for (const auto& u : units) {
            if (!u.active) continue;
            auto tb = world.unitBatches.find(u.type);
            if (tb == world.unitBatches.end()) continue;
            for (const auto& b : tb->second) {
                shifted = b.verts;
                for (std::size_t i = 0; i < shifted.size(); i += 12) {
                    shifted[i] += u.x;
                    shifted[i + 1] += u.y;
                    shifted[i + 2] += u.z;
                }
                auto it = worldTex.find(b.textureIndex);
                const uint32_t t = (it == worldTex.end()) ? 0 : it->second;
                renderer.DrawWorldTriangles(shifted, t, it != worldTex.end(), vp);
            }
        }
    };

    u64 lastTick = armGetSystemTick();
    const double tickFreq = static_cast<double>(armGetSystemTickFreq());

    while (appletMainLoop()) {
        const u64 now = armGetSystemTick();
        float dt = static_cast<float>(static_cast<double>(now - lastTick) / tickFreq);
        lastTick = now;
        dt = std::clamp(dt, 0.0f, 0.1f);

        padUpdate(&pad);
        const u64 down = padGetButtonsDown(&pad);
        const u64 held = padGetButtons(&pad);
        audio.Update();
        if (down & HidNpadButton_Plus) break;
        hitFlash = std::max(0.0f, hitFlash - dt);
        shotFlash = std::max(0.0f, shotFlash - dt);
        if (fireCooldown > 0.0f) fireCooldown = std::max(0.0f, fireCooldown - dt);

        if (page == 6 && engine) {
            if (down & HidNpadButton_B) {
                if (engineFireDown) {
                    bh2::core::Bh2FrameInput rel{};
                    rel.ButtonEvent = bh2::core::Bh2ButtonEvent::Up;
                    engine->Frame(rel);
                    engineFireDown = false;
                }
                enginePendingKey = 0;
                engineAimAccumX = 0.0f;
                engineAimAccumY = 0.0f;
                engineAccumulator = 0.0f;
                page = 0;
            } else if (engine->Running) {
                HidAnalogStickState rs = padGetStickPos(&pad, 1);
                HidAnalogStickState ls = padGetStickPos(&pad, 0);
                const float ax =
                    (std::fabs(static_cast<float>(rs.x)) > 3000.0f ? static_cast<float>(rs.x) / 32768.0f : 0.0f) +
                    (std::fabs(static_cast<float>(ls.x)) > 3000.0f ? static_cast<float>(ls.x) / 32768.0f : 0.0f);
                const float ay =
                    (std::fabs(static_cast<float>(rs.y)) > 3000.0f ? static_cast<float>(rs.y) / 32768.0f : 0.0f) +
                    (std::fabs(static_cast<float>(ls.y)) > 3000.0f ? static_cast<float>(ls.y) / 32768.0f : 0.0f);
                // Bh2Engine's DirectMouseAim applies AimDelta*0.1 degrees.
                // Stick right/up -> positive delta -> camera looks right/up.
                engineAimAccumX += ax * 1200.0f * dt;
                engineAimAccumY += ay * 1200.0f * dt;

                if (down & HidNpadButton_Y) enginePendingKey = ' ';
                const bool fireHeld = (held & (HidNpadButton_ZR | HidNpadButton_A)) != 0;

                engineAccumulator += dt;
                if (engineAccumulator > 0.20f) engineAccumulator = 0.20f;
                int steps = 0;
                while (engineAccumulator >= kEngineStep && engine->Running && steps < 6) {
                    engineAccumulator -= kEngineStep;
                    bh2::core::Bh2FrameInput inp{};
                    inp.CursorX = 320;
                    inp.CursorY = 240;
                    inp.AimDeltaX = engineAimAccumX;
                    inp.AimDeltaY = engineAimAccumY;
                    engineAimAccumX = 0.0f;
                    engineAimAccumY = 0.0f;
                    if (fireHeld != engineFireDown) {
                        inp.ButtonEvent = fireHeld ? bh2::core::Bh2ButtonEvent::Down
                                                   : bh2::core::Bh2ButtonEvent::Up;
                        engineFireDown = fireHeld;
                    }
                    if (enginePendingKey != 0) {
                        inp.Key = enginePendingKey;
                        enginePendingKey = 0;
                    }
                    engine->Frame(inp);
                    ++steps;
                }
                if (engine->Bh2000PreviewShots != lastEngineShots) {
                    lastEngineShots = engine->Bh2000PreviewShots;
                    const int sfx = (engine->Bh2000PreviewWeapon == 0) ? sfxRifle : sfxCannon;
                    if (sfx >= 0) audio.PlayUiSfx(sfx);
                }
            }
        } else if (page == 5) {
            if (down & HidNpadButton_B) {
                page = 0;
            } else if (levelPhase == 0) {
                if (down & (HidNpadButton_A | HidNpadButton_ZR)) {
                    levelPhase = 1;
                    levelElapsed = 0.0f;
                }
            } else if (levelPhase == 1) {
                levelElapsed += dt;
                timeLeft = std::max(0.0f, timeLeft - dt);

                HidAnalogStickState rs = padGetStickPos(&pad, 1);
                const float rx = static_cast<float>(rs.x) / 32768.0f;
                const float ry = static_cast<float>(rs.y) / 32768.0f;
                if (std::fabs(rx) > 0.12f) cam.yaw += rx * 1.7f * dt;
                if (std::fabs(ry) > 0.12f) cam.pitch += ry * 1.15f * dt;
                cam.pitch = std::clamp(cam.pitch, -1.15f, 0.65f);

                for (auto& u : units) {
                    if (!u.spawned && levelElapsed >= u.spawnAt) {
                        u.spawned = true;
                        u.active = true;
                    }
                }
                for (auto& u : units) {
                    if (!u.active) continue;
                    const UnitSpec* spec = FindUnitSpec(u.type);
                    if (!spec) continue;
                    // Public BH2000 level-editing docs describe Aggression as
                    // enemy accuracy/aggressiveness (Tank, Jet, HelicopterGun,
                    // HelicopterRocket), not movement speed.  Keep base movement
                    // independent until the original accuracy logic is recovered.
                    u.z += spec->baseSpeed * dt;
                    // Ground units stop at the BH2000 ocean/terrain boundary
                    // z=-5000 instead of sliding through the beach/bunker.
                    const float escapeZ = spec->air ? -900.0f : -5000.0f;
                    if (u.z > escapeZ) {
                        u.active = false;
                        u.escaped = true;
                        ++escaped;
                    }
                }

                if (down & HidNpadButton_Y) {
                    weapon ^= 1;
                    fireCooldown = 0.0f;
                }
                // Both weapons can be held: machine gun is rapid automatic,
                // cannon repeats at its slow reload cadence.
                if ((held & (HidNpadButton_ZR | HidNpadButton_A)) && fireCooldown <= 0.0f) {
                    const bool cannon = (weapon == 1);
                    if ((cannon && ammoShells > 0) || (!cannon && ammo > 0)) {
                        if (cannon) {
                            --ammoShells;
                            fireCooldown = 1.05f;
                            if (sfxCannon >= 0) audio.PlayUiSfx(sfxCannon);
                        } else {
                            --ammo;
                            fireCooldown = 0.075f;
                            if (sfxRifle >= 0) audio.PlayUiSfx(sfxRifle);
                        }
                        bool hit = false;
                        const int damage = cannon ? 3 : 1;
                        for (auto& u : units) {
                            const UnitSpec* spec = FindUnitSpec(u.type);
                            if (u.active && spec &&
                                RayHitsUnit(cam, u.x, u.y + spec->centerY, u.z, spec->halfW, spec->halfH)) {
                                u.hp -= damage;
                                hit = true;
                                if (u.hp <= 0) {
                                    u.active = false;
                                    u.destroyed = true;
                                    ++destroyed;
                                    score += 100;
                                    if (sfxBig >= 0) audio.PlayUiSfx(sfxBig);
                                } else if (sfxHit >= 0) {
                                    audio.PlayUiSfx(sfxHit);
                                }
                                break;
                            }
                        }
                        if (hit) hitFlash = 0.20f;
                        else shotFlash = 0.10f;
                    }
                }

                if (destroyed == totalTargets) {
                    levelPhase = 2;
                    if (sfxPrize >= 0) audio.PlayUiSfx(sfxPrize);
                }
                else if (destroyed + escaped == totalTargets) levelPhase = 3;
                else if (timeLeft <= 0.0f || (ammo <= 0 && ammoShells <= 0)) levelPhase = 3;
            } else {
                if (down & (HidNpadButton_A | HidNpadButton_ZR)) page = 0;
            }
        } else {
            if (down & HidNpadButton_B) {
                page = 0;
            } else if (page == 0) {
                if (down & (HidNpadButton_A | HidNpadButton_ZR)) {
                    // Primary action now enters the real Bh2Engine level path.
                    // X keeps the old hand-written playable slice available
                    // for comparison until the engine managers are migrated.
                    if (engineReady) startEngine();
                    else startLevel();
                } else if (down & HidNpadButton_X) {
                    startLevel();
                } else if (down & (HidNpadButton_Right | HidNpadButton_Down)) {
                    page = 1;
                } else if (down & HidNpadButton_Left) {
                    page = 4;
                }
            } else {
                if (down & (HidNpadButton_A | HidNpadButton_Right | HidNpadButton_Down))
                    page = (page + 1) % 5;
                else if (down & HidNpadButton_Left)
                    page = (page + 4) % 5;
            }
        }

        renderer.BeginFrame(1280, 720);
        if (page == 6 && engine && engineReady) {
            // The real Bh2Engine renderer path: GLES2 draws from
            // engine.RenderList, which is now fed by our BH2000 geometry
            // reader and the recovered BH2000 level group bases.
            renderer.RenderGame(*engine, true, true, false, false, 0.0f, 1280, 720);
            // Firing feedback: the engine decrements BH2000 ammo counters and
            // keeps a short muzzle-flash counter; main adds the HUD/visual.
            if (engine->Bh2000PreviewFlash > 0) {
                renderer.DrawRect(540.0f, 555.0f, 200.0f, 75.0f, 1.0f, 0.78f, 0.28f, 0.32f);
            }
            const float chr = engine->Bh2000PreviewFlash > 0 ? 1.0f : 1.0f;
            const float chg = engine->Bh2000PreviewFlash > 0 ? 0.86f : 1.0f;
            const float chb = engine->Bh2000PreviewFlash > 0 ? 0.30f : 1.0f;
            renderer.DrawRect(639.0f, 348.0f, 2.0f, 24.0f, chr, chg, chb, 1.0f);
            renderer.DrawRect(628.0f, 359.0f, 24.0f, 2.0f, chr, chg, chb, 1.0f);

            renderer.DrawRect(0.0f, 0.0f, 1280.0f, 60.0f, 0.0f, 0.0f, 0.0f, 0.58f);
            if (locOk) {
                char engHud[192];
                renderer.DrawText(
                    "BH2000 ENGINE / LEVEL_00   |   RIGHT STICK AIM   ZR/A FIRE   Y SWITCH   B MENU",
                    640.0f, 12.0f, 13.0f, 1.0f, 0.9f, 0.55f, 1.0f, true, true);
                std::snprintf(engHud, sizeof(engHud),
                              "WEAPON: %s   MG %d   CANNON %d   SCORE %d   TARGETS %d/%d   TIME %d",
                              engine->Bh2000PreviewWeapon == 0 ? "MACHINE GUN" : "CANNON",
                              engine->bullets, engine->rounds, engine->Bh2000PreviewScore,
                              engine->Bh2000PreviewKills, engine->Bh2000PreviewTotal,
                              (engine->Bh2000PreviewTimeLeftMs + 999) / 1000);
                renderer.DrawText(engHud, 640.0f, 34.0f, 16.0f, 0.95f, 0.95f, 0.84f, 1.0f, true, true);
            }
            if (!engine->Running) {
                renderer.DrawRect(0.0f, 0.0f, 1280.0f, 720.0f, 0.01f, 0.01f, 0.01f, 0.55f);
                if (locOk) {
                    char endHud[160];
                    renderer.DrawText(engine->Bh2000PreviewVictory ? "LEVEL 00 COMPLETE" : "MISSION FAILED",
                                      640.0f, 320.0f, 44.0f, 1.0f, 0.85f, 0.45f, 1.0f, true, true);
                    std::snprintf(endHud, sizeof(endHud), "SCORE %d    TARGETS %d/%d    ESCAPED %d",
                                  engine->Bh2000PreviewScore, engine->Bh2000PreviewKills,
                                  engine->Bh2000PreviewTotal, engine->Bh2000PreviewEscaped);
                    renderer.DrawText(endHud, 640.0f, 392.0f, 24.0f, 0.95f, 0.95f, 0.84f, 1.0f, true, true);
                    renderer.DrawText("PRESS B FOR MENU", 640.0f, 456.0f, 23.0f,
                                      0.95f, 0.95f, 0.84f, 1.0f, true, true);
                }
            }
        } else if (page == 5 && worldOk) {
            drawWorld(true);
            {
                CameraState gunCam;
                gunCam.yaw = 0.0f;
                gunCam.pitch = 0.0f;
                float gvp[16];
                BuildViewProjAt(gunCam, 0.0f, gvp);
                const auto& gunBatches = (weapon == 1) ? world.gunCannonBatches : world.gunMgBatches;
                for (const auto& b : gunBatches) {
                    auto it = worldTex.find(b.textureIndex);
                    const uint32_t t = (it == worldTex.end()) ? 0 : it->second;
                    // 2 = BH2002-NX shader's reflected-environment mode.
                    renderer.DrawWorldTriangles(b.verts, t, it != worldTex.end(), gvp, 2);
                }
            }

            if (levelPhase == 0) {
                // Real level-start card: Level_00 loaded, waiting for the player.
                renderer.DrawRect(0.0f, 0.0f, 1280.0f, 720.0f, 0.01f, 0.02f, 0.04f, 0.58f);
                if (locOk) {
                    char hud[160];
                    renderer.DrawText("LEVEL 00", 640.0f, 170.0f, 72.0f,
                                      1.0f, 0.88f, 0.55f, 1.0f, true, true);
                    renderer.DrawText("BARGES / TANKS / APC / AIRCRAFT", 640.0f, 268.0f,
                                      28.0f, 0.96f, 0.96f, 0.86f, 1.0f, true, true);
                    std::snprintf(hud, sizeof(hud), "TARGETS %d    MG %d    CANNON %d    TIME %d",
                                  totalTargets, ammoMax, ammoShellsMax, timeLimit);
                    renderer.DrawText(hud, 640.0f, 326.0f, 26.0f,
                                      0.95f, 0.95f, 0.82f, 1.0f, true, true);
                    renderer.DrawText("PRESS A TO BEGIN", 640.0f, 448.0f, 42.0f,
                                      1.0f, 0.88f, 0.55f, 1.0f, true, true);
                    renderer.DrawText("RIGHT STICK AIM    ZR / A HOLD FIRE    Y SWITCH    B MENU", 640.0f, 652.0f,
                                      17.0f, 0.9f, 0.9f, 0.8f, 0.85f, true, true);
                }
            } else if (levelPhase == 1) {
                // Optical crosshair; turns yellow on a miss, red on a hit.
                float cr = 1.0f, cg = 1.0f, cb = 1.0f;
                if (hitFlash > 0.0f) { cr = 1.0f; cg = 0.15f; cb = 0.15f; }
                else if (shotFlash > 0.0f) { cr = 1.0f; cg = 0.85f; cb = 0.25f; }
                renderer.DrawRect(639.0f, 348.0f, 2.0f, 24.0f, cr, cg, cb, 1.0f);
                renderer.DrawRect(628.0f, 359.0f, 24.0f, 2.0f, cr, cg, cb, 1.0f);

                if (locOk) {
                    char hud[160];
                    std::snprintf(hud, sizeof(hud), "LEVEL 00    SCORE %d", score);
                    renderer.DrawText(hud, 28.0f, 20.0f, 22.0f, 1.0f, 0.88f, 0.55f, 1.0f, false, true);
                    std::snprintf(hud, sizeof(hud), "TARGETS %d / %d    MG %d    CANNON %d",
                                  destroyed, totalTargets, ammo, ammoShells);
                    renderer.DrawText(hud, 28.0f, 50.0f, 19.0f, 0.95f, 0.95f, 0.82f, 1.0f, false, true);
                    std::snprintf(hud, sizeof(hud), "TIME %d", static_cast<int>(std::ceil(timeLeft)));
                    renderer.DrawText(hud, 1080.0f, 20.0f, 22.0f, 1.0f, 0.88f, 0.55f, 1.0f, false, true);
                    renderer.DrawText(weapon == 1 ? "WEAPON: CANNON" : "WEAPON: MACHINE GUN",
                                      28.0f, 80.0f, 20.0f, 0.85f, 0.95f, 1.0f, 1.0f, false, true);
                    renderer.DrawText("RIGHT STICK AIM    ZR / A HOLD FIRE    Y SWITCH    B MENU",
                                      640.0f, 690.0f, 15.0f, 0.9f, 0.9f, 0.8f, 0.85f, true, true);
                }
            } else if (levelPhase == 2) {
                renderer.DrawRect(0.0f, 0.0f, 1280.0f, 720.0f, 0.01f, 0.02f, 0.04f, 0.58f);
                if (locOk) {
                    char hud[160];
                    renderer.DrawText("LEVEL 00 COMPLETE", 640.0f, 250.0f, 58.0f,
                                      1.0f, 0.88f, 0.45f, 1.0f, true, true);
                    std::snprintf(hud, sizeof(hud), "SCORE %d", score);
                    renderer.DrawText(hud, 640.0f, 350.0f, 38.0f, 1.0f, 1.0f, 0.9f, 1.0f, true, true);
                    renderer.DrawText("PRESS A TO RETURN TO MENU", 640.0f, 468.0f, 30.0f,
                                      0.95f, 0.95f, 0.82f, 1.0f, true, true);
                }
            } else {
                renderer.DrawRect(0.0f, 0.0f, 1280.0f, 720.0f, 0.02f, 0.0f, 0.0f, 0.58f);
                if (locOk) {
                    char hud[160];
                    const char* msg = "MISSION FAILED";
                    if (escaped > 0 && destroyed + escaped == totalTargets) msg = "UNITS ESCAPED";
                    else if (timeLeft <= 0.0f) msg = "TIME UP";
                    else if (ammo <= 0 && ammoShells <= 0) msg = "OUT OF AMMO";
                    renderer.DrawText(msg, 640.0f, 250.0f, 56.0f,
                                      1.0f, 0.35f, 0.28f, 1.0f, true, true);
                    std::snprintf(hud, sizeof(hud), "SCORE %d    TARGETS %d / %d",
                                  score, destroyed, totalTargets);
                    renderer.DrawText(hud, 640.0f, 350.0f, 32.0f, 1.0f, 0.95f, 0.85f, 1.0f, true, true);
                    renderer.DrawText("PRESS A TO RETURN TO MENU", 640.0f, 468.0f, 30.0f,
                                      0.95f, 0.95f, 0.82f, 1.0f, true, true);
                }
            }
        } else if (page != 5) {
            const float kLeft = 160.0f;
            const float kScale = 1.5f;
            if (tex[0]) renderer.DrawTexture(tex[0], kLeft, 0.0f, 640.0f * kScale, 480.0f * kScale);
            auto drawSpr = [&](int frame, float cx, float cy) {
                if (frame < 0 || frame >= static_cast<int>(menuTex.size()) || !menuTex[frame]) return;
                const auto& img = menuImages[static_cast<std::size_t>(frame)];
                const float w = img.width * kScale;
                const float h = img.height * kScale;
                renderer.DrawTexture(menuTex[frame],
                                     kLeft + cx * kScale - w * 0.5f,
                                     cy * kScale - h * 0.5f,
                                     w, h);
            };
            if (page == 0) {
                static const struct { int frame; float cx; float cy; } labels[] = {
                    {11, 66.0f, 447.0f}, {12, 193.0f, 448.0f}, {13, 322.0f, 448.0f},
                    {14, 450.0f, 448.0f}, {10, 578.0f, 448.0f},
                };
                for (const auto& l : labels) drawSpr(l.frame, l.cx, l.cy);
            } else {
                static const int pages[] = {0, 1, 2, 3};
                drawSpr(pages[page - 1], 320.0f, 240.0f);
            }
            if (page == 0 && locOk) {
                renderer.DrawRect(160.0f, 686.0f, 960.0f, 34.0f, 0.0f, 0.0f, 0.0f, 0.68f);
                renderer.DrawText(
                    engineReady ? "A: BH2000 ENGINE VIEW (Bh2Engine)   |   X: OLD LEGACY SLICE"
                                : "A: LEGACY SLICE (Bh2Engine not ready)",
                    640.0f, 703.0f, 15.0f, 1.0f, 0.86f, 0.52f, 1.0f, true, true);
            }
        }
        renderer.EndFrame();
        eglSwapBuffers(g_eglDisplay, g_eglSurface);
    }

    for (const auto& t : worldTex) if (t.second) renderer.DestroyTexture(t.second);
    for (uint32_t t : menuTex) if (t) renderer.DestroyTexture(t);
    if (tex[0]) renderer.DestroyTexture(tex[0]);
    if (audioOk) audio.Shutdown();
    renderer.Shutdown();
    DeinitEgl();
    return 0;
}
