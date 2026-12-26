#include "bh2000_world.hpp"

#include "modelparser.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

namespace bh2000 {

namespace {

static bool ContainsNoCase(const std::string& s, const char* needle) {
    std::string a = s, b = needle;
    for (char& c : a) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (char& c : b) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return a.find(b) != std::string::npos;
}

static void ApplyTransform(const ModelTransform& t, Vertex& v) {
    float x = v.x * (t.hasScale ? t.sx : 1.0f);
    float y = v.y * (t.hasScale ? t.sy : 1.0f);
    float z = v.z * (t.hasScale ? t.sz : 1.0f);
    if (t.hasRotate) {
        const float rx = t.rx * 0.017453292519943295f;
        const float ry = t.ry * 0.017453292519943295f;
        const float rz = t.rz * 0.017453292519943295f;
        const float sx = std::sin(rx), cx = std::cos(rx);
        const float sy = std::sin(ry), cy = std::cos(ry);
        const float sz = std::sin(rz), cz = std::cos(rz);
        // X then Y then Z; all selected scene meshes here have zero rotation,
        // but keep the path complete for Barge/other instances later.
        float y1 = y * cx - z * sx;
        float z1 = y * sx + z * cx;
        float x2 = x * cy + z1 * sy;
        float z2 = -x * sy + z1 * cy;
        x = x2 * cz - y1 * sz;
        y = x2 * sz + y1 * cz;
        z = z2;
    }
    if (t.hasTranslate) {
        x += t.tx;
        y += t.ty;
        z += t.tz;
    }
    v.x = x; v.y = y; v.z = z;
}

static void AppendObject(const ModelObject& o, bool applyObjectTransform,
                         const Model3D& model, std::vector<WorldBatch>& out) {
    std::map<int, std::size_t> batchOf;
    for (const ModelPart& part : o.parts) {
        if (ContainsNoCase(part.polyType, "bound")) continue;
        if (ContainsNoCase(part.polyType, "coll")) continue;
        if (part.polygons.empty()) continue;
        const auto ti = model.textures.find(part.textureIndex);
        if (ti == model.textures.end()) continue;
        const int tex = part.textureIndex;
        float tw = static_cast<float>(std::max(1, ti->second.width));
        float th = static_cast<float>(std::max(1, ti->second.height));
        std::size_t bi;
        auto it = batchOf.find(tex);
        if (it == batchOf.end()) {
            bi = out.size();
            batchOf[tex] = bi;
            WorldBatch b;
            b.textureIndex = tex;
            out.push_back(std::move(b));
        } else {
            bi = it->second;
        }
        WorldBatch& b = out[bi];
        for (const auto& poly : part.polygons) {
            if (poly.size() < 3) continue;
            ModelTransform t = applyObjectTransform ? part.transform : ModelTransform();
            for (std::size_t k = 1; k + 1 < poly.size(); ++k) {
                const Vertex* tri[3] = {&poly[0], &poly[k], &poly[k + 1]};
                for (const Vertex* vp : tri) {
                    Vertex v = *vp;
                    ApplyTransform(t, v);
                    // World rendering currently uses unlit textures. Keep a
                    // valid normal for the shared GLES2 shader.
                    const float nx = 0.0f, ny = 0.0f, nz = -1.0f;
                    b.verts.insert(b.verts.end(), {
                        v.x, v.y, v.z,
                        nx, ny, nz,
                        v.u / tw, v.v / th,
                        1.0f, 1.0f, 1.0f, 1.0f
                    });
                }
            }
        }
    }
}

} // namespace

bool LoadBh2000World(const std::string& dir, WorldData& out, std::string& error) {
    out.staticBatches.clear(); out.bargeBatches.clear(); error.clear();
    Model3D model;
    if (!model.parse(dir + "/Beachhead.3D")) {
        error = "Beachhead.3D parse failed";
        return false;
    }
    const ModelObject* sky = nullptr;
    const ModelObject* terrain = nullptr;
    const ModelObject* bunker = nullptr;
    const ModelObject* barge = nullptr;
    for (const auto& o : model.objects) {
        if (!sky && o.name == "Sky") sky = &o;
        else if (!terrain && o.name == "NewTerrain") terrain = &o;
        else if (!bunker && o.name == "MyBunker") bunker = &o;
        else if (!barge && o.name == "Barge1A" && o.transform.hasTranslate &&
                 std::fabs(o.transform.tz) > 100.0f) barge = &o;
    }
    if (!sky || !terrain || !bunker) {
        error = "Beachhead.3D missing Sky/NewTerrain/MyBunker";
        return false;
    }
    AppendObject(*sky, true, model, out.staticBatches);
    AppendObject(*terrain, true, model, out.staticBatches);
    AppendObject(*bunker, true, model, out.staticBatches);
    if (barge) AppendObject(*barge, false, model, out.bargeBatches);
    return true;
}

} // namespace bh2000
