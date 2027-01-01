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
                Vertex tri[3] = {poly[0], poly[k], poly[k + 1]};
                for (Vertex& v : tri) ApplyTransform(t, v);
                // The gun materials (Reflect8Z) use the shared shader's
                // normal-derived reflection-mapping UV.  modelparser's Vertex
                // does not retain source normals, so use a flat face normal;
                // this is sufficient for the cylindrical barrel and gives the
                // cannon real metal texture instead of a gray mesh.
                const float e1x = tri[1].x - tri[0].x, e1y = tri[1].y - tri[0].y, e1z = tri[1].z - tri[0].z;
                const float e2x = tri[2].x - tri[0].x, e2y = tri[2].y - tri[0].y, e2z = tri[2].z - tri[0].z;
                float nx = e1y * e2z - e1z * e2y;
                float ny = e1z * e2x - e1x * e2z;
                float nz = e1x * e2y - e1y * e2x;
                const float nl = std::sqrt(nx * nx + ny * ny + nz * nz);
                if (nl > 1e-8f) { nx /= nl; ny /= nl; nz /= nl; }
                else { nx = 0.0f; ny = 0.0f; nz = -1.0f; }
                for (const Vertex& v : tri) {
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
    out.staticBatches.clear(); out.bargeBatches.clear();
    out.gunMgBatches.clear(); out.gunCannonBatches.clear(); error.clear();
    Model3D model;
    if (!model.parse(dir + "/Beachhead.3D")) {
        error = "Beachhead.3D parse failed";
        return false;
    }
    const ModelObject* sky = nullptr;
    const ModelObject* terrain = nullptr;
    const ModelObject* bunker = nullptr;
    const ModelObject* barge = nullptr;
    const ModelObject* gunMount = nullptr;
    const ModelObject* canon = nullptr;
    for (const auto& o : model.objects) {
        if (!sky && o.name == "Sky") sky = &o;
        else if (!terrain && o.name == "NewTerrain") terrain = &o;
        else if (!bunker && o.name == "MyBunker") bunker = &o;
        else if (!barge && o.name == "Barge1A" && o.transform.hasTranslate &&
                 std::fabs(o.transform.tz) > 100.0f) barge = &o;
        else if (!gunMount && o.name == "Gun Mount") gunMount = &o;
        else if (!canon && o.name == "Canon") canon = &o;
    }
    if (!sky || !terrain || !bunker) {
        error = "Beachhead.3D missing Sky/NewTerrain/MyBunker";
        return false;
    }
    AppendObject(*sky, true, model, out.staticBatches);
    AppendObject(*terrain, true, model, out.staticBatches);
    AppendObject(*bunker, true, model, out.staticBatches);
    if (barge) AppendObject(*barge, false, model, out.bargeBatches);
    // Local geometry only.  They are drawn with a camera fixed to the turret,
    // so they stay in view when the player's aim yaw/pitch changes.
    if (gunMount) AppendObject(*gunMount, false, model, out.gunMgBatches);
    if (canon) AppendObject(*canon, false, model, out.gunCannonBatches);

    // Level_00's remaining visible unit types.  m48Normal prefers the later
    // M48 block that carries the normal M48x512 texture (the earlier blocks
    // are the burning variants).
    const ModelObject* m48Normal = nullptr;
    const ModelObject* m48Any = nullptr;
    const ModelObject* m113 = nullptr;
    const ModelObject* b52 = nullptr;
    const ModelObject* f4 = nullptr;
    const ModelObject* cobra = nullptr;
    const ModelObject* ch53 = nullptr;
    const ModelObject* c130 = nullptr;
    for (const auto& o : model.objects) {
        if (o.name == "M48") {
            if (!m48Any) m48Any = &o;
            if (!m48Normal && o.transform.ty > 100.0f) m48Normal = &o;
        }
        else if (!m113 && o.name == "M113") m113 = &o;
        else if (!b52 && o.name == "B52") b52 = &o;
        else if (!f4 && o.name == "F4") f4 = &o;
        else if (!cobra && o.name == "Cobra") cobra = &o;
        else if (!ch53 && o.name == "CH53") ch53 = &o;
        else if (!c130 && o.name == "C130") c130 = &o;
    }
    if (barge) AppendObject(*barge, false, model, out.unitBatches["Barge"]);
    if (m48Normal ? m48Normal : m48Any) AppendObject(*(m48Normal ? m48Normal : m48Any), false, model, out.unitBatches["Tank"]);
    if (m113) AppendObject(*m113, false, model, out.unitBatches["APC"]);
    if (b52) AppendObject(*b52, false, model, out.unitBatches["Bomber"]);
    if (f4) AppendObject(*f4, false, model, out.unitBatches["Jet"]);
    if (cobra) AppendObject(*cobra, false, model, out.unitBatches["Helicopter1"]);
    if (ch53) AppendObject(*ch53, false, model, out.unitBatches["Helicopter2"]);
    if (c130) AppendObject(*c130, false, model, out.unitBatches["C130"]);
    return true;
}

} // namespace bh2000
