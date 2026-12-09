#include "cityexport.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <random>
#include <glm/glm.hpp>

// Output matches ScenefileReader: groups apply translate -> rotate -> scale,
// rotate is [axisX, axisY, axisZ, degrees], primitives only require "type".

namespace wfc {

static QJsonArray vec3(float x, float y, float z) { return QJsonArray{ x, y, z }; }

static QJsonObject primitive(const char *type, QJsonArray diffuse) {
    QJsonObject p;
    p["type"] = type;          // "cube", "cylinder", "cone", "sphere"
    p["diffuse"] = diffuse;
    p["ambient"] = QJsonArray{ diffuse[0].toDouble() * 0.5,
                              diffuse[1].toDouble() * 0.5,
                              diffuse[2].toDouble() * 0.5 };
    p["specular"] = QJsonArray{ 0.2, 0.2, 0.2 };
    p["shininess"] = 10.0;
    // ambient/specular/shininess to match existing scenefiles
    return p;
}

// Color texture + matching height map (used for bump mapping and parallax).
struct SurfaceTexture {
    const char *color;
    const char *height;
};

// Building facades, picked at random per building; concrete for sidewalk slabs.
static const SurfaceTexture kFacadeTextures[] = {
    { "Facade002_1K-PNG_Color.png",  "Facade002_height_refined.png" },
};
static const SurfaceTexture kConcreteTexture =
    { "Concrete041C_1K-PNG_Color.png", "Concrete041C_1K-PNG_Displacement.png" };

// Puts a color texture and its height map on the (single) primitive of a box group.
// The color fully replaces the diffuse color; the height map drives bump mapping and,
// when the .ini sets parallax = true, parallax mapping. Both use the same repeat.
static QJsonObject withTexture(QJsonObject boxGroup, const std::string &folder,
                               const SurfaceTexture &tex, float repeatU, float repeatV) {
    QJsonArray prims = boxGroup["primitives"].toArray();
    QJsonObject prim = prims[0].toObject();
    prim["textureFile"] = QString::fromStdString(folder + tex.color);
    prim["textureU"] = repeatU;
    prim["textureV"] = repeatV;
    prim["blend"] = 1.0;
    prim["bumpMapFile"] = QString::fromStdString(folder + tex.height);
    prim["bumpMapU"] = repeatU;
    prim["bumpMapV"] = repeatV;
    prims[0] = prim;
    boxGroup["primitives"] = prims;
    return boxGroup;
}

static QJsonObject box(float tx, float ty, float tz,
                       float sx, float sy, float sz, QJsonArray color) {
    QJsonObject g;
    g["translate"] = vec3(tx, ty, tz);
    g["scale"] = vec3(sx, sy, sz);
    g["primitives"] = QJsonArray{ primitive("cube", color) };
    return g;
}

// A box whose primitive glows: dark diffuse, bright emissive color.
static QJsonObject glowBox(float tx, float ty, float tz,
                           float sx, float sy, float sz, QJsonArray emissive) {
    QJsonObject g = box(tx, ty, tz, sx, sy, sz, vec3(0.05f, 0.05f, 0.05f));
    QJsonArray prims = g["primitives"].toArray();
    QJsonObject prim = prims[0].toObject();
    prim["emissive"] = emissive;
    prims[0] = prim;
    g["primitives"] = prims;
    return g;
}

// Neon colors, roughly matching Hong Kong street signs (red, green, amber, blue, magenta).
// Very bright glow (hdr = false): each channel is clipped at 1, so the main channels are
// ~400 and the others stay below 1 so the clipped color is the neon hue, not white. The huge
// values also make partially covered pixels (edges, motion-blur streaks) saturate fully.
static const float kNeon[][3] = {
    { 400.f, 0.12f, 0.06f },   // red
    { 0.15f, 400.f, 0.35f },   // green
    { 400.f, 0.55f, 0.05f },   // amber
    { 0.15f, 0.35f, 400.f },   // blue
    { 400.f, 0.15f, 400.f },   // magenta
};

// One neon billboard on a building face: a dark backing panel, a glowing frame,
// and a few glowing strokes inside it (suggesting lettering) in a second color.
// Coordinates are in the tile's local space; the building is centered at the origin.
static void addBillboard(QJsonArray &children, float bWidth, float bHeight, std::mt19937 &rng) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    std::uniform_int_distribution<int> face(0, 3), color(0, int(std::size(kNeon)) - 1);

    // Size: tall and narrow (vertical sign) or short and wide (horizontal sign)
    bool vertical = U(rng) < 0.6f;
    float w = vertical ? 0.15f + 0.10f * U(rng) : 0.35f + 0.20f * U(rng);
    float h = vertical ? 0.40f + 0.40f * U(rng) : 0.15f + 0.10f * U(rng);
    w = std::min(w, bWidth * 0.9f);
    h = std::min(h, bHeight * 0.7f);
    if (h < 0.08f) return;   // building too short for a sign

    float along = (U(rng) - 0.5f) * (bWidth - w);            // position along the face
    float y = h / 2 + 0.08f + U(rng) * std::max(0.f, bHeight - h - 0.12f);

    int d = face(rng);                                        // 0..3 = N, E, S, W (matches Dir)
    float nx = float(dx(Dir(d))), nz = float(dz(Dir(d)));     // outward normal of that face
    bool spansX = (nz != 0.f);                                // N/S faces run along x

    const float depth = 0.015f, gap = 0.005f, bar = 0.012f;
    float out = bWidth / 2 + gap;                             // distance from building center to sign back

    auto place = [&](float a, float yy, float sa, float sy, float layer, float thick) {
        // a = offset along the face, layer = distance out from the sign's back
        float o = out + layer + thick / 2;
        float px = spansX ? a : nx * o;
        float pz = spansX ? nz * o : a;
        float sx = spansX ? sa : thick;
        float sz = spansX ? thick : sa;
        return std::array<float, 6>{ px, yy, pz, sx, sy, sz };
    };

    // backing panel
    auto b = place(along, y, w, h, 0.f, depth);
    children.append(box(b[0], b[1], b[2], b[3], b[4], b[5], vec3(0.04f, 0.04f, 0.05f)));

    const float *c1 = kNeon[color(rng)];
    const float *c2 = kNeon[color(rng)];
    QJsonArray frameColor = vec3(c1[0], c1[1], c1[2]);
    QJsonArray strokeColor = vec3(c2[0], c2[1], c2[2]);

    // glowing frame: top, bottom, left, right
    float front = depth;
    auto f1 = place(along, y + h / 2 - bar / 2, w, bar, front, bar);
    auto f2 = place(along, y - h / 2 + bar / 2, w, bar, front, bar);
    auto f3 = place(along - w / 2 + bar / 2, y, bar, h, front, bar);
    auto f4 = place(along + w / 2 - bar / 2, y, bar, h, front, bar);
    for (auto &f : { f1, f2, f3, f4 })
        children.append(glowBox(f[0], f[1], f[2], f[3], f[4], f[5], frameColor));

    // "lettering": a few strokes inside the frame
    int strokes = 2 + int(U(rng) * 3);                        // 2..4
    for (int i = 0; i < strokes; i++) {
        float t = (i + 1.f) / (strokes + 1.f);
        if (vertical) {   // stacked horizontal strokes, like characters in a vertical sign
            float sw = (w - 4 * bar) * (0.5f + 0.5f * U(rng));
            auto s = place(along, y - h / 2 + t * h, sw, bar * 0.8f, front, bar);
            children.append(glowBox(s[0], s[1], s[2], s[3], s[4], s[5], strokeColor));
        } else {          // side-by-side vertical strokes, like letters in a horizontal sign
            float sh = (h - 4 * bar) * (0.5f + 0.5f * U(rng));
            auto s = place(along - w / 2 + t * w, y, bar * 0.8f, sh, front, bar);
            children.append(glowBox(s[0], s[1], s[2], s[3], s[4], s[5], strokeColor));
        }
    }
}

// A box that moves by `motion` (world space) during the exposure, optionally glowing.
static QJsonObject movingBox(float tx, float ty, float tz, float sx, float sy, float sz,
                             QJsonArray color, const glm::vec3 &motion,
                             const float *emissive = nullptr) {
    QJsonObject g = box(tx, ty, tz, sx, sy, sz, color);
    QJsonArray prims = g["primitives"].toArray();
    QJsonObject prim = prims[0].toObject();
    prim["motionDelta"] = vec3(motion.x, motion.y, motion.z);
    if (emissive) prim["emissive"] = vec3(emissive[0], emissive[1], emissive[2]);
    prims[0] = prim;
    g["primitives"] = prims;
    return g;
}

static const float kCarColors[][3] = {
    { 0.70f, 0.08f, 0.08f },   // red
    { 0.90f, 0.90f, 0.88f },   // white
    { 0.10f, 0.12f, 0.15f },   // black
    { 0.85f, 0.65f, 0.10f },   // taxi yellow
    { 0.15f, 0.30f, 0.65f },   // blue
    { 0.55f, 0.57f, 0.60f },   // silver
};
static const float kHeadlight[3] = { 400.f, 400.f, 380.f }; // white, bright enough to streak
static const float kTaillight[3] = { 400.f, 0.08f, 0.05f }; // red

// A simple car on a straight road tile: body, cabin, two headlights, two taillights.
// alongZ: the road runs north-south (car moves along z), otherwise east-west (along x).
// dir: +1 or -1 along that axis. Every part shares the same motionDelta, so the whole
// car (and its lights) streak together with motion blur.
static void addCar(QJsonArray &children, bool alongZ, int dir, const CityParams &p,
                   std::mt19937 &rng) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    std::uniform_int_distribution<int> pickColor(0, int(std::size(kCarColors)) - 1);
    const float ts = p.tileSize;

    const float L = 0.16f * ts, W = 0.08f * ts;        // body length / width
    const float bodyH = 0.035f * ts, cabinH = 0.03f * ts;
    const float road = 0.01f;                            // road surface height
    const float bodyY = road + 0.008f + bodyH / 2;       // small ground clearance
    const float lamp = 0.014f * ts;

    // Drive on the right: lane is 0.1 tiles to the right of the center line.
    float lane = 0.1f * ts;
    float lateral = alongZ ? -dir * lane : dir * lane;   // x offset for N-S roads, z offset for E-W

    float speed = (0.45f + 0.45f * U(rng)) * ts;         // distance moved during the exposure (long streaks)
    float along = (U(rng) - 0.5f) * 0.4f * ts - dir * speed / 2;   // keep the streak mostly on this tile
    glm::vec3 motion = alongZ ? glm::vec3(0, 0, dir * speed) : glm::vec3(dir * speed, 0, 0);

    // Position helper: (a = offset along the road, l = offset across it) -> local x, z
    auto pos = [&](float a, float l) {
        return alongZ ? std::array<float, 2>{ l, a } : std::array<float, 2>{ a, l };
    };
    auto size = [&](float lenAlong, float widAcross) {
        return alongZ ? std::array<float, 2>{ widAcross, lenAlong } : std::array<float, 2>{ lenAlong, widAcross };
    };

    const float *c = kCarColors[pickColor(rng)];
    QJsonArray bodyColor = vec3(c[0], c[1], c[2]);

    // body
    auto bp = pos(along, lateral);
    auto bs = size(L, W);
    children.append(movingBox(bp[0], bodyY, bp[1], bs[0], bodyH, bs[1], bodyColor, motion));

    // cabin: shorter, a bit narrower, dark glass, set slightly back from the front
    auto cp = pos(along - dir * 0.015f * ts, lateral);
    auto cs = size(L * 0.55f, W * 0.85f);
    children.append(movingBox(cp[0], bodyY + bodyH / 2 + cabinH / 2, cp[1], cs[0], cabinH, cs[1],
                              vec3(0.08f, 0.09f, 0.11f), motion));

    // headlights at the front, taillights at the back, near each side of the body
    for (float side : { -1.f, 1.f }) {
        float l = lateral + side * W * 0.3f;
        auto hp = pos(along + dir * (L / 2 + lamp / 4), l);
        auto tp = pos(along - dir * (L / 2 + lamp / 4), l);
        auto ls = size(lamp / 2, lamp);
        children.append(movingBox(hp[0], bodyY, hp[1], ls[0], lamp * 0.7f, ls[1],
                                  vec3(0.1f, 0.1f, 0.1f), motion, kHeadlight));
        children.append(movingBox(tp[0], bodyY, tp[1], ls[0], lamp * 0.7f, ls[1],
                                  vec3(0.1f, 0.1f, 0.1f), motion, kTaillight));
    }
}

// Lit (yellow) windows in Facade002_1K-PNG_Color.png as { u0, top0, u1, top1 }:
// u across the image left to right, "top" measured down from the image's top edge,
// both in [0, 1]. Found by detecting the warm yellow window pixels in the texture.
static const float kLitWindows[][4] = {
    {0.1270f, 0.0029f, 0.1855f, 0.0977f}, {0.1270f, 0.1025f, 0.1855f, 0.1973f},
    {0.5635f, 0.2031f, 0.6240f, 0.2969f}, {0.1885f, 0.4023f, 0.2490f, 0.4971f},
    {0.3135f, 0.4023f, 0.3740f, 0.4971f}, {0.8770f, 0.4023f, 0.9355f, 0.4971f},
    {0.5020f, 0.5029f, 0.5605f, 0.5977f}, {0.9395f, 0.5029f, 0.9980f, 0.5977f},
    {0.0010f, 0.6025f, 0.0615f, 0.6973f}, {0.3135f, 0.6025f, 0.3740f, 0.6973f},
    {0.3770f, 0.6025f, 0.4355f, 0.6973f}, {0.5020f, 0.6025f, 0.5605f, 0.6973f},
    {0.5645f, 0.6025f, 0.6230f, 0.6973f}, {0.0010f, 0.7031f, 0.0615f, 0.7969f},
    {0.6895f, 0.7031f, 0.7480f, 0.7969f}, {0.2520f, 0.8027f, 0.3105f, 0.8975f},
    {0.6260f, 0.8027f, 0.6865f, 0.8975f}, {0.7520f, 0.8027f, 0.8105f, 0.8975f},
    {0.8760f, 0.8027f, 0.9365f, 0.8975f}, {0.3760f, 0.9023f, 0.4365f, 0.9971f},
    {0.6270f, 0.9023f, 0.6855f, 0.9971f}, {0.7510f, 0.9023f, 0.8115f, 0.9971f},
    {0.8135f, 0.9023f, 0.8740f, 0.9971f},
};

// Cyberpunk window glow: blues and purples.
static const float kWindowGlow[][3] = {
    { 0.12f, 0.45f, 400.f },   // electric blue
    { 0.05f, 0.85f, 400.f },   // cyan-blue
    { 0.55f, 0.10f, 400.f },   // purple
    { 0.85f, 0.10f, 400.f },   // magenta-purple
};

// Puts a thin glowing panel over every lit window of the facade texture, on all four
// sides of a building (width x height x width, centered at the origin, base at y = 0).
// Positions follow Cube::getUV, so the panels land exactly on the yellow windows:
//   +z face: u = x + 0.5      -z face: u = 0.5 - x
//   +x face: u = 0.5 - z      -x face: u = z + 0.5
//   all sides: v = y + 0.5, and the texture repeats repeatV times up the building.
static void addWindowGlow(QJsonArray &children, float width, float height, float repeatV,
                          std::mt19937 &rng) {
    std::uniform_int_distribution<int> pick(0, int(std::size(kWindowGlow)) - 1);
    const float thick = 0.003f;
    const float out = width / 2 + 0.002f + thick / 2;   // just outside the wall
    const int repeats = int(repeatV);

    for (int face = 0; face < 4; face++) {
        for (int k = 0; k < repeats; k++) {
            for (const auto &w : kLitWindows) {
                // vertical: image "top" fraction -> height above the ground
                float yTop = height * (1.f - (k + w[1]) / repeatV);
                float yBot = height * (1.f - (k + w[3]) / repeatV);

                // horizontal: u -> offset along this face
                auto along = [&](float u) {
                    switch (face) {
                    case 0:  return (u - 0.5f) * width;   // +z face, runs along x
                    case 1:  return (0.5f - u) * width;   // -z face, runs along x
                    case 2:  return (0.5f - u) * width;   // +x face, runs along z
                    default: return (u - 0.5f) * width;   // -x face, runs along z
                    }
                };
                float a0 = along(w[0]), a1 = along(w[2]);
                float aMid = (a0 + a1) / 2, aLen = std::abs(a1 - a0);
                float y = (yTop + yBot) / 2, h = yTop - yBot;

                const float *c = kWindowGlow[pick(rng)];
                QJsonArray glow = vec3(c[0], c[1], c[2]);
                switch (face) {
                case 0: children.append(glowBox(aMid, y,  out, aLen, h, thick, glow)); break;
                case 1: children.append(glowBox(aMid, y, -out, aLen, h, thick, glow)); break;
                case 2: children.append(glowBox( out, y, aMid, thick, h, aLen, glow)); break;
                default: children.append(glowBox(-out, y, aMid, thick, h, aLen, glow)); break;
                }
            }
        }
    }
}

// One group per cell: translate to the cell, rotate by tile rotation, then children.
static QJsonObject tileGroup(const Tile &tile, int x, int z,
                             const CityParams &p, std::mt19937 &rng, std::mt19937 &texRng,
                             std::mt19937 &signRng, std::mt19937 &carRng,
                             std::mt19937 &windowRng) {
    QJsonObject group;
    group["translate"] = vec3(x * p.tileSize, 0, z * p.tileSize);
    // group["rotate"]    = QJsonArray{ 0, 1, 0, -90.0f * tile.rotation };  // check sign convention + sockets encode rotation
    QJsonArray children;

    const float ts = p.tileSize;
    QJsonArray sidewalk = vec3(0.6f, 0.6f, 0.58f);
    QJsonArray asphalt  = vec3(0.15f, 0.15f, 0.16f);
    QJsonArray grass    = vec3(0.3f, 0.5f, 0.25f);

    // Base slab: green for parks, sidewalk for everything else. Top surface sits at y = 0.
    // Sidewalk slabs get the concrete texture; parks stay plain green.
    if (tile.kind == TileKind::PARK) {
        children.append(box(0, -0.025f, 0, ts, 0.05f, ts, grass));
    } else {
        children.append(withTexture(box(0, -0.025f, 0, ts, 0.05f, ts, sidewalk),
                                    p.texturePath, kConcreteTexture, 1.f, 1.f));
    }

    // Road: a center square plus one arm toward each ROAD edge
    bool isRoad = false;
    for (Socket s : tile.sockets) if (s == Socket::ROAD) isRoad = true;

    if (isRoad) {
        float w = 0.4f * ts;              // road width
        float L = (ts - w) / 2;           // arm length: center square edge → tile edge
        float off = (ts + w) / 4;         // arm center, measured from tile center
        float h = 0.01f;                  // thin layer on top of the slab

        children.append(box(0, h / 2, 0, w, h, w, asphalt));
        for (int d = 0; d < 4; d++) {
            if (tile.sockets[d] != Socket::ROAD) continue;
            int ddx = dx(Dir(d)), ddz = dz(Dir(d));
            if (ddx != 0) children.append(box(ddx * off, h / 2, 0, L, h, w, asphalt));  // east/west arm
            else          children.append(box(0, h / 2, ddz * off, w, h, L, asphalt));  // north/south arm
        }
    }

    // Cars: about half of the straight road tiles get traffic, sometimes in both lanes.
    if (tile.kind == TileKind::ROAD_STRAIGHT) {
        bool alongZ = tile.sockets[NORTH] == Socket::ROAD;   // north-south road
        std::uniform_real_distribution<float> chance(0.f, 1.f);
        if (chance(carRng) < 0.5f) addCar(children, alongZ, +1, p, carRng);
        if (chance(carRng) < 0.35f) addCar(children, alongZ, -1, p, carRng);
    }

    switch (tile.kind) {
    case TileKind::BUILDING:
    case TileKind::TOWER: {
        bool tower = tile.kind == TileKind::TOWER;
        std::uniform_real_distribution<float> h(tower ? p.towerMin : p.minHeight,
                                                tower ? p.towerMax : p.maxHeight);
        float height = h(rng);
        float width = 0.7f * p.tileSize;

        // Random facade per building. Repeat the texture vertically about once per
        // building-width of height so tall buildings get more floors, not stretched ones.
        std::uniform_int_distribution<int> pick(0, int(std::size(kFacadeTextures)) - 1);
        const SurfaceTexture &facade = kFacadeTextures[pick(texRng)];
        float repeatV = std::max(1.f, std::round(height / width));

        children.append(withTexture(box(0, height / 2, 0, width, height, width, vec3(0.8f, 0.75f, 0.7f)),
                                    p.texturePath, facade, 1.f, repeatV));

        // Glowing blue/purple panels over the texture's lit windows
        addWindowGlow(children, width, height, repeatV, windowRng);

        // Plain gray roof: a thin untextured cap covering the textured top face.
        // Slightly wider than the building so its edges hide the facade's top edge.
        const float cap = 0.01f;
        children.append(box(0, height + cap / 2, 0, width + 0.004f, cap, width + 0.004f,
                            vec3(0.45f, 0.45f, 0.47f)));

        // Neon billboards: most buildings get one, some get two.
        std::uniform_real_distribution<float> chance(0.f, 1.f);
        int signs = chance(signRng) < 0.75f ? 1 : 0;
        if (chance(signRng) < 0.35f) signs++;
        for (int i = 0; i < signs; i++) addBillboard(children, width, height, signRng);
        break;
    }
    case TileKind::PARK:
        // TODO: a few cone/sphere trees
        break;
    default:
        // TODO: road markings, curbs, plaza fountain, etc.
        break;
    }

    group["groups"] = children;
    return group;
}

bool exportScenefile(const Solver &solver, const Tileset &tiles,
                     const CityParams &params, const std::string &path) {
    std::mt19937 rng(params.seed);
    // Separate generator for textures, so adding textures doesn't change building heights
    std::mt19937 texRng(params.seed ^ 0x5bd1e995u);
    // ...and another for billboards, so they don't change heights or textures either
    std::mt19937 signRng(params.seed ^ 0x9e3779b9u);
    std::mt19937 carRng(params.seed ^ 0x85ebca6bu);
    std::mt19937 windowRng(params.seed ^ 0xc2b2ae35u);
    QJsonArray groups;
    for (int z = 0; z < solver.depth(); z++)
        for (int x = 0; x < solver.width(); x++) {
            int t = solver.tileAt(x, z);
            if (t >= 0) groups.append(tileGroup(tiles.tile(t), x, z, params, rng, texRng, signRng, carRng, windowRng));
        }

    QJsonObject root;
    root["name"] = "wfc_city";

    // Required by ScenefileReader
    QJsonObject global;
    global["ambientCoeff"]  = 0.12;   // low ambient: night
    global["diffuseCoeff"]  = 0.6;
    global["specularCoeff"] = 0.3;
    root["globalData"] = global;

    // Camera looks at the city center from a raised corner
    float cx = 0.5f * (solver.width() - 1) * params.tileSize;
    float cz = 0.5f * (solver.depth() - 1) * params.tileSize;
    float span = std::max(solver.width(), solver.depth()) * params.tileSize;
    QJsonObject camera;
    // Lower, more street-level angle; looks at mid-building height rather than the ground
    camera["position"]    = vec3(cx + 0.9f * span, 0.3f * span, cz + 0.9f * span);
    camera["focus"]       = vec3(cx, 0.4f * params.tileSize, cz);
    // Depth of field (used when the .ini has depthoffield = true):
    // focalLength = distance that is in sharp focus, aperture = lens size (bigger = blurrier)
    camera["focalLength"] = 10.0;
    camera["aperture"]    = 0.1;
    camera["up"]          = vec3(0, 1, 0);
    camera["heightAngle"] = 45.0;
    root["cameraData"] = camera;

    // Placeholder light so the city renders now; swap for your area light later
    QJsonObject sun;
    sun["type"]      = "directional";
    sun["color"]     = vec3(0.35f, 0.42f, 0.65f);   // cool, dim moonlight (also scaled by .ini "intensity")
    sun["direction"] = vec3(-0.6f, -1.5f, -0.4f);
    QJsonObject lightGroup;
    lightGroup["lights"] = QJsonArray{ sun };

    QJsonObject city;
    city["groups"] = groups;
    root["groups"] = QJsonArray{ lightGroup, city };

    QFile f(QString::fromStdString(path));
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson());
    return true;
}

}
