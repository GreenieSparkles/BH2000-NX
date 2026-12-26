#include "modelparser.h"
#include <cstdio>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <Beachhead.3D>\n", argv[0]);
        return 2;
    }
    Model3D model;
    if (!model.parse(argv[1])) {
        std::fprintf(stderr, "model parse failed\n");
        return 1;
    }
    std::printf("objects=%zu textures=%zu\n", model.objects.size(), model.textures.size());
    for (const auto& o : model.objects) {
        int polys = o.totalPolygons;
        if (polys == 0 && o.parts.empty()) continue;
        std::printf("object id=%d name='%s' parts=%zu polys=%d verts=%d inherit=%d from='%s' "
                    "bounds=(%.0f,%.0f,%.0f)-(%.0f,%.0f,%.0f) T=(%.0f,%.0f,%.0f) R=(%.0f,%.0f,%.0f) S=(%.2f,%.2f,%.2f)\n",
                    o.objectId, o.name.c_str(), o.parts.size(), o.totalPolygons, o.totalVertices,
                    o.geometryInherited ? 1 : 0, o.inheritedFrom.c_str(),
                    o.minX, o.minY, o.minZ, o.maxX, o.maxY, o.maxZ,
                    o.transform.tx, o.transform.ty, o.transform.tz,
                    o.transform.rx, o.transform.ry, o.transform.rz,
                    o.transform.sx, o.transform.sy, o.transform.sz);
    }
    std::printf("--- textures ---\n");
    for (const auto& [idx, t] : model.textures) {
        std::printf("tex %d %s fmt=%s bpp=%d %dx%d clut='%s' mode='%s' reflect='%s' anim=%d frames=%d\n",
                    idx, t.fileName.c_str(), t.format.c_str(), t.bpp, t.width, t.height,
                    t.clutFile.c_str(), t.clutMode.c_str(), t.reflectanceFile.c_str(),
                    t.animated ? 1 : 0, t.animFrames);
    }
    return 0;
}
