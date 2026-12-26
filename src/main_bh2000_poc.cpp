// BH2000-NX playable slice PoC #2
// Real BH2000 Sky / NewTerrain / MyBunker / Barge1A geometry + TMAP8/RGB
// textures, rendered with the BH2002-NX Switch GLES2 platform layer.
//
// SD layout: sdmc:/switch/BH2000-PoC/data/...
// Boots into the 3D scene.  Right stick = aim, ZR or A = fire, B = menu.

#include "assets/images.hpp"
#include "assets/loc.hpp"
#include "bh2000/bh2000_level.hpp"
#include "bh2000/bh2000_world.hpp"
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
#include <map>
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

static void BuildViewProj(const CameraState& cam, float* out) {
    static const float eye[3] = {0.0f, 800.0f, 0.0f};
    float f[3];
    CameraForward(cam, f);
    const float center[3] = {eye[0] + f[0], eye[1] + f[1], eye[2] + f[2]};
    static const float up[3] = {0.0f, 1.0f, 0.0f};
    float view[16], proj[16];
    LookAt(eye, center, up, view);
    MakePerspective(60.0f, 1280.0f / 720.0f, 10.0f, 80000.0f, proj);
    MatMul4(proj, view, out);
}

static bool RayHitsBarge(const CameraState& cam, float bargeZ) {
    float f[3];
    CameraForward(cam, f);
    if (f[2] > -0.001f) return false;
    const float eyeY = 800.0f;
    const float t = bargeZ / f[2];
    if (t <= 0.0f) return false;
    const float x = f[0] * t;
    const float y = eyeY + f[1] * t;
    // Barge1A local bounds: x [-177,177], y [0,177], z [-488,455].
    return std::fabs(x) < 225.0f && y > -25.0f && y < 215.0f;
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
            std::printf("BH2000 PoC: world texture %d %s %dx%d\n",
                        spec.index, spec.file, img.w, img.h);
        }
    }

    // BH2000 Level_00: actually use its mission values for this slice.
    int ammoMax = 250, timeLimit = 120, aggression0 = 6, targetsTotal = 1;
    bool levelOk = false;
    {
        std::vector<uint8_t> lb;
        bh2000::LevelFile level;
        std::string le;
        if (bh2::fs::ReadAbsBytes(worldDir + "/Level_00", lb) &&
            bh2000::ParseLevel(lb, "Level_00", level, le)) {
            levelOk = true;
            int bargeCount = 0;
            bool inBargeGroup = false;
            for (const auto& c : level.commands) {
                if (c.name == "Ammo" && c.args.size() >= 1) ammoMax = c.args[0];
                else if (c.name == "Time" && c.args.size() >= 1) timeLimit = c.args[0];
                else if (c.name == "Aggression" && c.args.size() >= 1) aggression0 = c.args[0];
                if (c.name == "Object") {
                    inBargeGroup = (c.objectType == "Barge");
                    if (inBargeGroup) ++bargeCount;
                } else if (c.name == "ObjectInc" && inBargeGroup) {
                    ++bargeCount;
                }
            }
            if (bargeCount > 0) targetsTotal = bargeCount;
            std::printf("BH2000 PoC: Level_00 ammo=%d time=%d aggression=%d barges=%d\n",
                        ammoMax, timeLimit, aggression0, targetsTotal);
        } else {
            std::printf("BH2000 PoC: Level_00 parse FAILED: %s\n", le.c_str());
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

    CameraState cam;
    float bargeZ = -6000.0f;
    float hitFlash = 0.0f;
    float shotFlash = 0.0f;
    int ammo = ammoMax;
    float timeLeft = static_cast<float>(timeLimit);
    int score = 0;
    int targetsLeft = targetsTotal;
    const float bargeSpeed = std::clamp(45.0f + 10.0f * static_cast<float>(aggression0), 60.0f, 220.0f);
    auto resetRun = [&]() {
        cam.yaw = 0.0f; cam.pitch = -0.11f;
        bargeZ = -6000.0f; ammo = ammoMax; timeLeft = static_cast<float>(timeLimit);
        score = 0; targetsLeft = targetsTotal; hitFlash = 0.0f; shotFlash = 0.0f;
    };
    int page = worldOk ? 5 : 0;
    u64 lastTick = armGetSystemTick();
    const double tickFreq = static_cast<double>(armGetSystemTickFreq());

    while (appletMainLoop()) {
        const u64 now = armGetSystemTick();
        float dt = static_cast<float>(static_cast<double>(now - lastTick) / tickFreq);
        lastTick = now;
        dt = std::clamp(dt, 0.0f, 0.1f);

        padUpdate(&pad);
        const u64 down = padGetButtonsDown(&pad);
        if (down & HidNpadButton_Plus) break;
        hitFlash = std::max(0.0f, hitFlash - dt);
        shotFlash = std::max(0.0f, shotFlash - dt);

        if ((down & HidNpadButton_B) && worldOk) {
            page = (page == 5) ? 0 : 5;
        }
        if (page != 5 && (down & (HidNpadButton_A | HidNpadButton_Right | HidNpadButton_Down))) {
            page = (page + 1) % 5;
        }

        if (page == 5) {
            if (timeLeft > 0.0f) timeLeft = std::max(0.0f, timeLeft - dt);
            HidAnalogStickState rs = padGetStickPos(&pad, 1);
            const float rx = static_cast<float>(rs.x) / 32768.0f;
            const float ry = static_cast<float>(rs.y) / 32768.0f;
            if (std::fabs(rx) > 0.12f) cam.yaw += rx * 1.7f * dt;
            if (std::fabs(ry) > 0.12f) cam.pitch += ry * 1.15f * dt;
            cam.pitch = std::clamp(cam.pitch, -1.15f, 0.65f);

            if (timeLeft <= 0.0f || ammo <= 0) {
                if (down & HidNpadButton_A) resetRun();
            } else {
                // Barge1A advances toward the beachhead; if not hit it loops.
                bargeZ += bargeSpeed * dt;
                if (bargeZ > -600.0f) bargeZ = -6000.0f;
                if (down & (HidNpadButton_ZR | HidNpadButton_A)) {
                    --ammo;
                    if (RayHitsBarge(cam, bargeZ)) {
                        hitFlash = 0.20f;
                        score += 100;
                        --targetsLeft;
                        if (targetsLeft <= 0) targetsLeft = targetsTotal;
                        bargeZ = -6000.0f;
                    } else {
                        shotFlash = 0.10f;
                    }
                }
            }
        }

        renderer.BeginFrame(1280, 720);
        if (page == 5 && worldOk) {
            float vp[16];
            BuildViewProj(cam, vp);
            for (const auto& b : world.staticBatches) {
                auto it = worldTex.find(b.textureIndex);
                const uint32_t t = (it == worldTex.end()) ? 0 : it->second;
                renderer.DrawWorldTriangles(b.verts, t, it != worldTex.end(), vp);
            }
            std::vector<float> shifted;
            for (const auto& b : world.bargeBatches) {
                shifted = b.verts;
                for (std::size_t i = 2; i < shifted.size(); i += 12) shifted[i] += bargeZ;
                auto it = worldTex.find(b.textureIndex);
                const uint32_t t = (it == worldTex.end()) ? 0 : it->second;
                renderer.DrawWorldTriangles(shifted, t, it != worldTex.end(), vp);
            }

            // Simple optical crosshair; turns yellow on a miss, red on a hit.
            float cr = 1.0f, cg = 1.0f, cb = 1.0f;
            if (hitFlash > 0.0f) { cr = 1.0f; cg = 0.15f; cb = 0.15f; }
            else if (shotFlash > 0.0f) { cr = 1.0f; cg = 0.85f; cb = 0.25f; }
            renderer.DrawRect(639.0f, 348.0f, 2.0f, 24.0f, cr, cg, cb, 1.0f);
            renderer.DrawRect(628.0f, 359.0f, 24.0f, 2.0f, cr, cg, cb, 1.0f);

            if (locOk) {
                char hud[128];
                std::snprintf(hud, sizeof(hud), "LEVEL 00    SCORE %d", score);
                renderer.DrawText(hud, 28.0f, 20.0f, 22.0f, 1.0f, 0.88f, 0.55f, 1.0f, false, true);
                std::snprintf(hud, sizeof(hud), "BARGES %d / %d    AMMO %d / %d",
                              targetsLeft, targetsTotal, ammo, ammoMax);
                renderer.DrawText(hud, 28.0f, 50.0f, 19.0f, 0.95f, 0.95f, 0.82f, 1.0f, false, true);
                std::snprintf(hud, sizeof(hud), "TIME %d", static_cast<int>(std::ceil(timeLeft)));
                renderer.DrawText(hud, 1080.0f, 20.0f, 22.0f, 1.0f, 0.88f, 0.55f, 1.0f, false, true);
                renderer.DrawText("RIGHT STICK AIM    ZR / A FIRE    B MENU", 640.0f, 688.0f,
                                  15.0f, 0.9f, 0.9f, 0.8f, 0.85f, true, true);
                if (timeLeft <= 0.0f) {
                    renderer.DrawText("TIME UP - PRESS A TO RESTART", 640.0f, 280.0f,
                                      38.0f, 1.0f, 0.35f, 0.3f, 1.0f, true, true);
                } else if (ammo <= 0) {
                    renderer.DrawText("OUT OF AMMO - PRESS A TO RESTART", 640.0f, 280.0f,
                                      38.0f, 1.0f, 0.65f, 0.25f, 1.0f, true, true);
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
        } else {
            // world requested but failed to load: show an empty dark screen
        }
        renderer.EndFrame();
        eglSwapBuffers(g_eglDisplay, g_eglSurface);
    }

    for (const auto& t : worldTex) if (t.second) renderer.DestroyTexture(t.second);
    for (uint32_t t : menuTex) if (t) renderer.DestroyTexture(t);
    if (tex[0]) renderer.DestroyTexture(tex[0]);
    renderer.Shutdown();
    DeinitEgl();
    return 0;
}
