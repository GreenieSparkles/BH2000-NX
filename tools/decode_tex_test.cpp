#include "texparser.h"
#include "bl_types.h"
#include <cstdio>

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    TexParser p;
    if (!p.parseFile(argv[1])) { std::fprintf(stderr, "parse failed: %s\n", argv[1]); return 1; }
    const auto& info = p.getInfo();
    std::printf("ok fmt=%s %dx%d frames=%d palettes=%d\n", info.formatName.c_str(), info.width, info.height, info.frameCount, (int)p.getPalPalettes().size());
    bl::Image im = p.getImage(0);
    if (im.isNull()) { std::fprintf(stderr, "null image\n"); return 1; }
    std::string out = argc > 2 ? argv[2] : (std::string(argv[1]) + ".png");
    if (!im.savePNG(out)) { std::fprintf(stderr, "save failed: %s\n", out.c_str()); return 1; }
    std::printf("saved %s\n", out.c_str());
    return 0;
}
