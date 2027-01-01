// BH2000 compatibility reader for beachhead/Beachhead.3D.
//
// BH2002's Geometry.3D and BH2000's Beachhead.3D use different text syntax,
// polygon type names and vertex layouts.  This reader turns the BH2000 file
// into the same scratch polygon stream (`mem`) consumed by Bh2Engine::Render.
#include "bh2_engine.hpp"
#include "../platform/fs.hpp"
#include "../../third_party/BeachLattice/src/texparser.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace bh2::core {
namespace {

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// Strip both `//` and `/* ... */` comments, split physical lines, trim and drop
// empty lines. The original file contains a large multi-line block comment.
std::vector<std::string> CleanLines(const std::vector<uint8_t>& bytes) {
    std::string text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::vector<std::string> out;
    std::string cur;
    bool inBlock = false;
    auto flush = [&]() {
        std::string t = Trim(cur);
        if (!t.empty()) out.push_back(std::move(t));
        cur.clear();
    };
    for (size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (inBlock) {
            if (c == '*' && i + 1 < text.size() && text[i + 1] == '/') {
                inBlock = false;
                i += 2;
            } else {
                if (c == '\n') flush();
                ++i;
            }
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '/') {
            i += 2;
            while (i < text.size() && text[i] != '\n') ++i;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            inBlock = true;
            i += 2;
            continue;
        }
        if (c == '\r') {
            ++i;
            continue;
        }
        if (c == '\n') {
            flush();
            ++i;
            continue;
        }
        cur.push_back(c);
        ++i;
    }
    flush();
    return out;
}

std::vector<std::string> Tokens(const std::string& line) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        if (i >= line.size()) break;
        size_t j = i;
        while (j < line.size() && !std::isspace(static_cast<unsigned char>(line[j]))) ++j;
        out.push_back(line.substr(i, j - i));
        i = j;
    }
    return out;
}

int ToInt(const std::string& s, int fallback = 0) {
    if (s.empty()) return fallback;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str() || (end && *end != '\0')) return fallback;
    return static_cast<int>(v);
}

float ToFloat(const std::string& s, float fallback = 0.0f) {
    if (s.empty()) return fallback;
    char* end = nullptr;
    float v = std::strtof(s.c_str(), &end);
    if (end == s.c_str() || (end && *end != '\0')) return fallback;
    return v;
}

struct Bh2000TextureDef {
    std::string file;
    std::string clut;
    std::string reflectance;
    int bpp = 0;
    int width = 0;
    int height = 0;
    bool rgb = false;
    bool alphaClut = false;
    int aliasOf = -1;
};

enum class Bh2000PolyKind {
    None,
    BoundingVol,
    Smooth,
    Textured,
    TexturedL,
    Reflected,
    Sorted
};

struct Bh2000PolyDesc {
    Bh2000PolyKind kind = Bh2000PolyKind::None;
    int texMode = 0;
};

// BH2000's PolyType suffix names both the vertex layout and the blend mode.
// BH2002's renderer already implements the same five blend modes:
//   1 opaque, 2 merge, 3 darken, 4 colour-key, 5 lighten.
Bh2000PolyDesc LookupPolyType(const std::string& name) {
    using K = Bh2000PolyKind;
    if (name == "BoundingVol") return {K::BoundingVol, 0};
    if (name == "SmoothZ") return {K::Smooth, 0};
    if (name == "Textured8Zx" || name == "Textured8" || name == "Textured8Z" ||
        name == "Textured8PP" || name == "Textured8PZ" || name == "TBiLinear8Z" ||
        name == "TxtrSShade8Z") {
        return {K::Textured, 1};
    }
    if (name == "Textured8CZ") return {K::Textured, 4};
    if (name == "Darken8X") return {K::Textured, 3};
    if (name == "Lighten8X") return {K::Textured, 5};
    if (name == "Merge8X") return {K::Textured, 2};
    if (name == "TRHLight16Z") return {K::TexturedL, 1};
    if (name == "Reflect8Z") return {K::Reflected, 1};
    if (name == "SortTxtr32TZ") return {K::Sorted, 1};
    if (name == "SortDarken8X") return {K::Sorted, 3};
    if (name == "SortLighten8") return {K::Sorted, 5};
    if (name == "SortMerge8X") return {K::Sorted, 2};
    return {};
}

std::string ResolveBh2000(const std::string& file) {
    if (file.empty()) return {};
    std::string p = bh2::fs::Resolve("beachhead/" + file);
    if (!p.empty()) return p;
    return bh2::fs::Resolve(file);
}

bool PushWord(Bh2Engine& e, int word) {
    if (e.memptr < 0 || e.memptr >= static_cast<int>(e.mem.size())) return false;
    e.mem[e.memptr++].i = word;
    return true;
}

bool PushFloat(Bh2Engine& e, float value) {
    if (e.memptr < 0 || e.memptr >= static_cast<int>(e.mem.size())) return false;
    e.mem[e.memptr++].f = value;
    return true;
}

} // namespace

void Bh2Engine::ReadBh2000Geometry(const std::vector<uint8_t>& bytes) {
    const std::vector<std::string> lines = CleanLines(bytes);

    // ------------------------------------------------------------------
    // Pass 1: texture table.  BH2000 writes it after the object geometry,
    // but polygon UVs are texel coordinates and need the per-slot size while
    // the geometry is being converted.  Collect metadata first, including
    // InstanceTxtr aliases (e.g. 7..13 -> flash strip 6).
    // ------------------------------------------------------------------
    std::vector<Bh2000TextureDef> defs(TEXTURECOUNT);
    std::string currentClut;
    bool currentAlphaClut = false;
    for (const std::string& line : lines) {
        const std::vector<std::string> t = Tokens(line);
        if (t.empty()) continue;
        const std::string& cmd = t[0];
        if ((cmd == "Clut" || cmd == "ClutGenAlpha") && t.size() >= 2) {
            currentClut = t[1];
            currentAlphaClut = (cmd == "ClutGenAlpha");
        } else if ((cmd == "TextureMap" || cmd == "TextureMapRGB") && t.size() >= 6) {
            int slot = ToInt(t[2], -1);
            if (slot >= 0 && slot < TEXTURECOUNT) {
                Bh2000TextureDef& d = defs[slot];
                d.file = t[1];
                d.bpp = ToInt(t[3], 0);
                d.width = ToInt(t[4], 0);
                d.height = ToInt(t[5], 0);
                d.rgb = (cmd == "TextureMapRGB");
                d.clut = currentClut;
                d.alphaClut = currentAlphaClut;
                d.aliasOf = -1;
            }
        } else if (cmd == "ReflectanceMap" && t.size() >= 6) {
            int slot = ToInt(t[2], -1);
            if (slot >= 0 && slot < TEXTURECOUNT) defs[slot].reflectance = t[1];
        } else if (cmd == "InstanceTxtr" && t.size() >= 3) {
            int dst = ToInt(t[1], -1);
            int src = ToInt(t[2], -1);
            if (dst >= 0 && dst < TEXTURECOUNT && src >= 0 && src < TEXTURECOUNT) {
                Bh2000TextureDef d = defs[src];
                d.aliasOf = (d.aliasOf >= 0) ? d.aliasOf : src;
                defs[dst] = std::move(d);
            }
        }
    }

    // ------------------------------------------------------------------
    // Pass 2: geometry object stream.
    // ------------------------------------------------------------------
    int currentObj = -1;
    int currentTexture = -1;
    uint32_t currentColor = 0xFFFFFFu;
    Bh2000PolyDesc currentType;
    bool stateDirty = true;
    int lastStateTexture = -2;
    int lastStateMode = -1;
    uint32_t lastStateColor = 0xFFFFFFFFu;
    int unsupportedLogged = 0;
    bool ended = false;

    auto objectValid = [&]() { return currentObj >= 0 && currentObj < 650; };

    auto emitState = [&]() {
        int mode = (currentType.kind == Bh2000PolyKind::Smooth ||
                    currentType.kind == Bh2000PolyKind::BoundingVol)
                       ? 0
                       : currentType.texMode;
        int slot = (mode > 0) ? currentTexture : -1;
        // In Beachhead.3D every Color directive occurs inside a SmoothZ
        // section. BH2000 uses it as the material colour of untextured
        // polygons only; textured surfaces keep the texture's own colours
        // (white tint). The file's initial "Color 0 255 0 0" was otherwise
        // leaking as a full-screen red/black tint because our compatibility
        // stream emitted it for every polygon.
        uint32_t effectiveColor =
            (currentType.kind == Bh2000PolyKind::Smooth) ? currentColor : 0xFFFFFFu;
        if (stateDirty || slot != lastStateTexture || mode != lastStateMode ||
            effectiveColor != lastStateColor) {
            // ApplyTexture(texnums, type): SetTexture opcode 8.
            PushWord(*this, 0x08000000);
            // Set the low flag bit as well: the engine initialises rsTexNums
            // to 0, so encoding texture slot 0 as bare 0 made ApplyTexture
            // skip resolving Surface for the very first (sky) polygon.
            PushWord(*this, (mode > 0 && slot >= 0) ? ((slot << 16) | 1) : 0);
            PushWord(*this, mode);
            // Color opcode 4: 24-bit RGB tint state.
            PushWord(*this, 0x04000200);
            PushWord(*this, static_cast<int>(effectiveColor));
            lastStateTexture = slot;
            lastStateMode = mode;
            lastStateColor = effectiveColor;
            stateDirty = false;
        }
    };

    for (size_t li = 0; li < lines.size() && !ended; ++li) {
        const std::vector<std::string> t = Tokens(lines[li]);
        if (t.empty()) continue;
        const std::string& cmd = t[0];

        if (cmd == "Object" && t.size() >= 2) {
            currentObj = ToInt(t[1], -1);
            if (objectValid()) {
                ResetObjectRecord(currentObj);
                stateDirty = true;
            }
            continue;
        }
        if (cmd == "ObjectInc") {
            ++currentObj;
            if (objectValid()) {
                ResetObjectRecord(currentObj);
                stateDirty = true;
            }
            continue;
        }
        if (cmd == "ObjectEnd") {
            if (objectValid()) PushWord(*this, 1);
            continue;
        }
        if (cmd == "End") {
            if (objectValid()) PushWord(*this, 0); // global polygon-stream terminator
            ended = true;
            continue;
        }
        if (cmd == "Color") {
            // BH2000: Color <unused> <r> <g> <b> (four integers).
            if (t.size() >= 5) {
                int r = std::clamp(ToInt(t[2], 255), 0, 255);
                int g = std::clamp(ToInt(t[3], 255), 0, 255);
                int b = std::clamp(ToInt(t[4], 255), 0, 255);
                currentColor = static_cast<uint32_t>((r << 16) | (g << 8) | b);
            } else if (t.size() >= 4) {
                int r = std::clamp(ToInt(t[1], 255), 0, 255);
                int g = std::clamp(ToInt(t[2], 255), 0, 255);
                int b = std::clamp(ToInt(t[3], 255), 0, 255);
                currentColor = static_cast<uint32_t>((r << 16) | (g << 8) | b);
            }
            continue;
        }
        if (cmd == "Texture" && t.size() == 2) {
            currentTexture = ToInt(t[1], -1);
            continue;
        }
        if (cmd == "PolyType" && t.size() >= 2) {
            currentType = LookupPolyType(t[1]);
            if (currentType.kind == Bh2000PolyKind::None && unsupportedLogged < 16) {
                LoadDiagnostics.push_back("Unsupported BH2000 PolyType: " + t[1]);
                ++unsupportedLogged;
            }
            continue;
        }
        if (cmd == "Translate" && t.size() >= 4 && objectValid()) {
            ObjectInfo& o = Object[currentObj];
            o.TranslateX = o.Mat10 = ToFloat(t[1]);
            o.TranslateY = o.Mat11 = ToFloat(t[2]);
            o.TranslateZ = o.Mat12 = ToFloat(t[3]);
            continue;
        }
        if (cmd == "Rotate" && t.size() >= 4 && objectValid()) {
            ObjectInfo& o = Object[currentObj];
            o.RotateX = ToFloat(t[1]);
            o.RotateY = ToFloat(t[2]);
            o.RotateZ = ToFloat(t[3]);
            continue;
        }
        if (cmd == "RotateInc" && t.size() >= 4 && objectValid()) {
            ObjectInfo& o = Object[currentObj];
            o.RotateXInc = ToFloat(t[1]);
            o.RotateYInc = ToFloat(t[2]);
            o.RotateZInc = ToFloat(t[3]);
            continue;
        }
        if (cmd == "Visible" && t.size() >= 2 && objectValid()) {
            Object[currentObj].Visible = ToInt(t[1], 1);
            continue;
        }
        if (cmd == "Link" && t.size() >= 2 && objectValid()) {
            int rel = ToInt(t[1], 0);
            Object[currentObj].Parent = (rel >= 0) ? rel : (currentObj + rel);
            continue;
        }
        if (cmd == "Backup" && objectValid()) {
            Object[currentObj].DataPtrBackup = memptr;
            continue;
        }
        if (cmd == "Instance" && t.size() >= 2 && objectValid()) {
            int rel = ToInt(t[1], 0);
            int src = (rel >= 0) ? rel : (currentObj + rel);
            if (src >= 0 && src < 650 && src != currentObj) {
                const ObjectInfo& from = Object[src];
                ObjectInfo& to = Object[currentObj];
                to.DataPtr = from.DataPtr;
                to.DataPtrBackup = from.DataPtrBackup;
                to.LightMask = from.LightMask;
                to.RotateXInc = from.RotateXInc;
                to.RotateYInc = from.RotateYInc;
                to.RotateZInc = from.RotateZInc;
                // Preserve the BH2002 engine's relative-instance behaviour:
                // cloned barges/vehicles inherit their source translation.
                to.TranslateX = from.TranslateX;
                to.TranslateY = from.TranslateY;
                to.TranslateZ = from.TranslateZ;
                to.Mat10 = from.Mat10;
                to.Mat11 = from.Mat11;
                to.Mat12 = from.Mat12;
            }
            continue;
        }
        if (cmd == "Copy" && t.size() >= 2 && objectValid()) {
            int rel = ToInt(t[1], 0);
            int src = (rel >= 0) ? rel : (currentObj + rel);
            if (src >= 0 && src < 650 && src != currentObj) {
                int p = Object[src].DataPtr;
                int guard = 0;
                while (p >= 0 && p < static_cast<int>(mem.size()) && guard++ < 2000000) {
                    int w = mem[p].i;
                    if (w == 1 || w == 0) break;
                    int len = (w >> 8) & 0xFF;
                    if (len == 0) break;
                    if (memptr + len > static_cast<int>(mem.size())) break;
                    for (int k = 0; k < len; ++k) mem[memptr++] = mem[p++];
                }
            }
            continue;
        }
        if (cmd == "Polygon" && t.size() >= 2) {
            const int n = ToInt(t[1], 0);
            if (n <= 0) continue;
            if (li + static_cast<size_t>(n) >= lines.size()) {
                LoadDiagnostics.push_back("BH2000 Polygon truncated.");
                break;
            }
            if (!objectValid() || currentType.kind == Bh2000PolyKind::None) {
                li += static_cast<size_t>(n);
                continue;
            }

            const int tw = (currentTexture >= 0 && currentTexture < TEXTURECOUNT &&
                            defs[currentTexture].width > 0)
                               ? defs[currentTexture].width
                               : 255;
            const int th = (currentTexture >= 0 && currentTexture < TEXTURECOUNT &&
                            defs[currentTexture].height > 0)
                               ? defs[currentTexture].height
                               : 255;

            // Decode the n BH2000 vertex lines into the common internal form.
            struct V { float x, y, z, a, b, c, d, e; };
            std::vector<V> v;
            v.reserve(static_cast<size_t>(n));
            bool vertexOk = true;
            for (int k = 0; k < n; ++k) {
                const std::vector<std::string> vt = Tokens(lines[li + 1 + k]);
                V q{};
                if (vt.size() < 3) { vertexOk = false; break; }
                q.x = ToFloat(vt[0]);
                q.y = ToFloat(vt[1]);
                q.z = ToFloat(vt[2]);
                using K = Bh2000PolyKind;
                switch (currentType.kind) {
                    case K::Smooth:
                        if (vt.size() < 4) { vertexOk = false; break; }
                        q.a = ToFloat(vt[3]) / 255.0f; // shade
                        break;
                    case K::Textured:
                    case K::Sorted:
                        if (vt.size() < 5) { vertexOk = false; break; }
                        q.a = 1.0f; // shade defaults to white
                        q.b = ToFloat(vt[3]) / static_cast<float>(tw);
                        q.c = ToFloat(vt[4]) / static_cast<float>(th);
                        break;
                    case K::TexturedL: {
                        if (vt.size() < 8) { vertexOk = false; break; }
                        float nx = ToFloat(vt[3]), ny = ToFloat(vt[4]), nz = ToFloat(vt[5]);
                        float nl = std::sqrt(nx * nx + ny * ny + nz * nz);
                        if (nl > 1e-8f) { nx /= nl; ny /= nl; nz /= nl; }
                        q.a = nx; q.b = ny; q.c = nz;
                        q.d = ToFloat(vt[6]) / static_cast<float>(tw);
                        q.e = ToFloat(vt[7]) / static_cast<float>(th);
                        break;
                    }
                    case K::Reflected: {
                        if (vt.size() < 6) { vertexOk = false; break; }
                        float nx = ToFloat(vt[3]), ny = ToFloat(vt[4]), nz = ToFloat(vt[5]);
                        float nl = std::sqrt(nx * nx + ny * ny + nz * nz);
                        if (nl > 1e-8f) { nx /= nl; ny /= nl; nz /= nl; }
                        // Matches BH2002 Read3D's storage scale; the GLES
                        // reflection shader re-normalises before sampling.
                        q.a = nx * 0.5f; q.b = ny * 0.5f; q.c = nz * 0.5f;
                        break;
                    }
                    case K::BoundingVol:
                        break;
                    default:
                        vertexOk = false;
                        break;
                }
                if (!vertexOk) break;
                v.push_back(q);
            }
            li += static_cast<size_t>(n);
            if (!vertexOk) {
                LoadDiagnostics.push_back("BH2000 malformed polygon vertices.");
                continue;
            }

            using K = Bh2000PolyKind;
            int stridePerVertex = 3;
            switch (currentType.kind) {
                case K::Smooth: stridePerVertex = 4; break;
                case K::Textured: stridePerVertex = 6; break;
                case K::TexturedL: stridePerVertex = 8; break;
                case K::Reflected: stridePerVertex = 6; break;
                case K::Sorted: stridePerVertex = 6; break;
                case K::BoundingVol: stridePerVertex = 3; break;
                default: break;
            }
            const int headerLen = n * stridePerVertex + 1;
            if (n > 255 || headerLen > 255) {
                LoadDiagnostics.push_back("BH2000 polygon stride exceeds byte encoding.");
                continue;
            }
            if (memptr + headerLen > static_cast<int>(mem.size())) {
                LoadDiagnostics.push_back("BH2000 polygon buffer exhausted.");
                break;
            }

            emitState();

            const int opcode =
                (currentType.kind == K::BoundingVol) ? 0x10000000 :
                (currentType.kind == K::Smooth) ? 0x14000000 :
                (currentType.kind == K::Textured) ? 0x20000000 :
                (currentType.kind == K::TexturedL) ? 0x24000000 :
                (currentType.kind == K::Sorted) ? 0x28000000 :
                0x2C000000; // Reflected
            PushWord(*this, opcode | (headerLen << 8) | n);

            // Coordinates first (3 per vertex), then the attribute block.
            for (const V& q : v) {
                PushFloat(*this, q.x);
                PushFloat(*this, q.y);
                PushFloat(*this, q.z);
            }
            for (const V& q : v) {
                switch (currentType.kind) {
                    case K::Smooth:
                        PushFloat(*this, q.a);
                        break;
                    case K::Textured:
                    case K::Sorted:
                        PushFloat(*this, q.a); // shade
                        PushFloat(*this, q.b); // u
                        PushFloat(*this, q.c); // v
                        break;
                    case K::TexturedL:
                        PushFloat(*this, q.a);
                        PushFloat(*this, q.b);
                        PushFloat(*this, q.c);
                        PushFloat(*this, q.d);
                        PushFloat(*this, q.e);
                        break;
                    case K::Reflected:
                        PushFloat(*this, q.a);
                        PushFloat(*this, q.b);
                        PushFloat(*this, q.c);
                        break;
                    default:
                        break;
                }
            }
            ++polycount;
            continue;
        }
        // BBox / Scale / RotateInc variants / Texture table commands are
        // intentionally ignored here; runtime systems read the decoded data.
    }

    // ------------------------------------------------------------------
    // Decode the referenced textures into Bh2Surface texels (RGB565), the
    // format the existing GLES renderer uploads.  A missing/failed texture
    // only loses that surface; geometry and draw-list tests stay available.
    // ------------------------------------------------------------------
    for (int slot = 0; slot < TEXTURECOUNT; ++slot) {
        if (defs[slot].aliasOf >= 0 && defs[slot].aliasOf < TEXTURECOUNT) {
            Texture[slot].txtrsurf = Texture[defs[slot].aliasOf].txtrsurf;
            Texture[slot].frame = Texture[defs[slot].aliasOf].frame;
            continue;
        }
        Bh2000TextureDef& def = defs[slot];
        if (def.file.empty()) continue;
        const std::string absFile = ResolveBh2000(def.file);
        if (absFile.empty()) {
            LoadDiagnostics.push_back("Missing BH2000 texture: " + def.file);
            continue;
        }
        std::string absClut;
        if (!def.rgb && !def.clut.empty()) absClut = ResolveBh2000(def.clut);

        TexParser tp;
        bool ok = !absClut.empty() ? tp.parseFile(absFile, absClut) : tp.parseFile(absFile);
        if (!ok) {
            LoadDiagnostics.push_back("BH2000 texture decode failed: " + def.file);
            continue;
        }
        const bl::Image img = tp.getImage(0);
        if (img.isNull()) {
            LoadDiagnostics.push_back("BH2000 texture has no frame 0: " + def.file);
            continue;
        }
        Bh2Surface surf;
        surf.Id = static_cast<int>(Surfaces.size()) + 1;
        surf.File = def.file;
        surf.Width = img.w;
        surf.Height = img.h;
        surf.Frame = 0;
        surf.Texels.resize(static_cast<size_t>(img.w) * static_cast<size_t>(img.h), 0);
        bool hasTransparent = false;
        for (size_t i = 0; i < img.pixels.size(); ++i) {
            const uint32_t c = img.pixels[i];
            const uint8_t r = static_cast<uint8_t>(bl::red(c));
            const uint8_t g = static_cast<uint8_t>(bl::green(c));
            const uint8_t b = static_cast<uint8_t>(bl::blue(c));
            const uint8_t a = static_cast<uint8_t>(bl::alpha(c));
            if (a < 128) {
                surf.Texels[i] = 0;
                hasTransparent = true;
            } else {
                surf.Texels[i] = static_cast<uint16_t>(((r >> 3) << 11) |
                                                       ((g >> 2) << 5) |
                                                       (b >> 3));
            }
        }
        // The shared renderer has one-bit transparency via RGB565==0 plus
        // this flag. The BH2000 PolyType family supplies the actual blend
        // mode (Textured8CZ / Sort*).
        surf.ColorKey = hasTransparent || def.alphaClut;
        Surfaces.push_back(std::move(surf));
        Texture[slot].txtrsurf = static_cast<int>(Surfaces.size());
        Texture[slot].frame = 0;
    }

    DatabaseEnd = memptr;
    ScratchStart = memptr;
}

} // namespace bh2::core
