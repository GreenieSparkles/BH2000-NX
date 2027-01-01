#include "core/bh2_engine.hpp"
#include "platform/fs.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using bh2::core::Bh2Engine;

static const char* OpcodeName(int word) {
    switch ((word >> 24) & 0xFF) {
        case 0: return ((word & 1) != 0) ? "OBJECTEND/bit" : "END";
        case 1: return "OBJECTEND?";
        case 4: return "COLOR";
        case 8: return "TEXTURE/SETTEXTURE";
        case 12: return "RENDERSTATE";
        case 16: return "BOUNDINGVOL";
        case 20: return "SMOOTH";
        case 24: return "SMOOTHL";
        case 28: return "VERTICES";
        case 32: return "TEXTURED";
        case 36: return "TEXTUREDL";
        case 40: return "SORTTXTR";
        case 44: return "REFLECTED";
        case 48: return "REFLECTEDL";
        case 52: return "SORTTXTRL";
        case 68: return "LIGHTDISTANT";
        case 72: return "LIGHTPOINT";
        case 76: return "LIGHTSPOT";
        case 128: return "CONVERTSMOOTHL";
        case 144: return "CONVERTTEXTUREDL";
        default: return "unknown";
    }
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    bh2::fs::Init(argv[1]);
    bh2::core::Bh2StartSettings settings = bh2::core::Bh2StartSettings::Default(1);
    settings.Level = 0; // BH2000 first level, Level_00
    settings.Sound = false;
    settings.WindowSize = 640;
    auto engine = std::make_unique<Bh2Engine>(settings, 1);
    std::printf("constructed: status=%d level=%d polycount=%d memptr=%d diagnostics=%zu\n",
                engine->gamestatus, engine->level, engine->polycount, engine->memptr,
                engine->LoadDiagnostics.size());
    std::printf("visible object summary (index: dataPtr firstword -> opcode name):\n");
    int shown = 0;
    for (int i = 0; i < 650; ++i) {
        const auto& o = engine->Object[i];
        if (o.Visible == 0) continue;
        int w0 = engine->mem[o.DataPtr].i;
        if (shown < 45) {
            std::printf("  obj[%3d] visible=%2d dp=%6d w0=0x%08X (%d) %s rot=(%.1f,%.1f,%.1f) trans=(%.1f,%.1f,%.1f)\n",
                        i, o.Visible, o.DataPtr, static_cast<unsigned>(w0), w0, OpcodeName(w0),
                        o.RotateX, o.RotateY, o.RotateZ, o.TranslateX, o.TranslateY, o.TranslateZ);
            ++shown;
        }
    }
    auto dump = [&](int obj, int count) {
        if (obj < 0 || obj >= 650) return;
        int dp = engine->Object[obj].DataPtr;
        std::printf("mem dump obj[%d] dp=%d count=%d:\n", obj, dp, count);
        for (int i = 0; i < count; ++i) {
            int w = engine->mem[dp + i].i;
            std::printf("  +%3d 0x%08X i=%11d u=%10u f=%.6g  %s\n",
                        i, static_cast<unsigned>(w), w, static_cast<unsigned>(w),
                        engine->mem[dp + i].f, OpcodeName(w));
        }
    };
    dump(37, 120);
    // Decode just the first few objects as a compact opcode stream.
    for (int obj : {10, 37}) {
        int dp = engine->Object[obj].DataPtr;
        std::printf("decoded stream obj[%d] dp=%d:\n", obj, dp);
        int p = dp;
        for (int step = 0; step < 40; ++step) {
            int w = engine->mem[p].i;
            int op = (w >> 24) & 0xFF;
            int len = (w >> 8) & 0xFF;
            int count = w & 0xFF;
            std::printf("  step=%2d p=%d w=0x%08X op=%d count=%d len=%d %s\n", step, p,
                        static_cast<unsigned>(w), op, count, len, OpcodeName(w));
            if (op == 0 && (w & 1) == 0) break;
            if (op == 1) { ++p; continue; }
            if (len == 0) { ++p; continue; }
            p += len;
        }
    }
    std::printf("selected explicit objects:\n");
    for (int obj : {0, 1, 8, 10, 37, 73, 117, 133, 142, 178, 210, 536}) {
        if (obj < 0 || obj >= 650) continue;
        const auto& o = engine->Object[obj];
        int w = engine->mem[o.DataPtr].i;
        std::printf("  obj[%3d] visible=%d dp=%d w0=0x%08X %s\n", obj, o.Visible,
                    o.DataPtr, static_cast<unsigned>(w), OpcodeName(w));
    }
    bh2::core::Bh2FrameInput input;
    // Keep the probe deterministic: direct aim ignores the desktop pointer
    // position, which otherwise snaps the camera upward on the first frame.
    engine->ApplyPortSettings(0, 0, 0, true);
    // BH2000's camera starts facing -Z; this is the value the BH2002 script
    // default (180) is expected to be replaced by in the compatibility path.
    if (argc > 2 && std::strcmp(argv[2], "forward") == 0) {
        engine->camerax = 0.0f;
        engine->cameray = 0.0f;
        engine->cameraz = 0.0f;
    } else if (argc > 2) {
        engine->camerax = static_cast<float>(std::atof(argv[2]));
    }
    engine->Frame(input);
    std::printf("after Frame: draws=%zu sorted=%zu aborted=%d rejected=%d clipped=%d lights=%zu hud=%zu diag=%zu\n",
                engine->RenderList.Draws.size(), engine->RenderList.Sorted.size(),
                engine->RenderList.Aborted ? 1 : 0, engine->RenderList.RejectedObjects,
                engine->RenderList.ClippedSortPolys, engine->RenderList.Lights.size(),
                engine->Hud.size(), engine->LoadDiagnostics.size());
    std::printf("camera=(%.2f,%.2f,%.2f) view ty=%.1f m=(%.2f,%.2f,%.2f; %.2f,%.2f,%.2f; %.2f,%.2f,%.2f)\n",
                engine->camerax, engine->cameray, engine->cameraz, engine->view.ty,
                engine->view.m1, engine->view.m2, engine->view.m3,
                engine->view.m4, engine->view.m5, engine->view.m6,
                engine->view.m7, engine->view.m8, engine->view.m9);
    for (int obj : {10, 37, 73, 88, 106}) {
        const auto& o = engine->Object[obj];
        std::printf("  after obj[%3d] visible=%d rot=(%.1f,%.1f,%.1f) trans=(%.1f,%.1f,%.1f) mat10=(%.1f,%.1f,%.1f)\n",
                    obj, o.Visible, o.RotateX, o.RotateY, o.RotateZ,
                    o.TranslateX, o.TranslateY, o.TranslateZ, o.Mat10, o.Mat11, o.Mat12);
    }
    for (size_t i = 0; i < engine->RenderList.Draws.size(); ++i) {
        const auto& d = engine->RenderList.Draws[i];
        std::printf("  draw[%zu] obj=%d start=%d polys=%d class=%d\n", i, d.Object, d.Start, d.Polys,
                    static_cast<int>(d.Class));
    }
    for (size_t i = 0; i < engine->LoadDiagnostics.size(); ++i) {
        std::printf("DIAG[%zu] %s\n", i, engine->LoadDiagnostics[i].c_str());
    }
    return 0;
}
