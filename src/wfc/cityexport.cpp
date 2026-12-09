#include "cityexport.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <random>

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

static QJsonObject box(float tx, float ty, float tz,
                       float sx, float sy, float sz, QJsonArray color) {
    QJsonObject g;
    g["translate"] = vec3(tx, ty, tz);
    g["scale"] = vec3(sx, sy, sz);
    g["primitives"] = QJsonArray{ primitive("cube", color) };
    return g;
}

// One group per cell: translate to the cell, rotate by tile rotation, then children.
static QJsonObject tileGroup(const Tile &tile, int x, int z,
                             const CityParams &p, std::mt19937 &rng) {
    QJsonObject group;
    group["translate"] = vec3(x * p.tileSize, 0, z * p.tileSize);
    // group["rotate"]    = QJsonArray{ 0, 1, 0, -90.0f * tile.rotation };  // check sign convention + sockets encode rotation
    QJsonArray children;

    const float ts = p.tileSize;
    QJsonArray sidewalk = vec3(0.6f, 0.6f, 0.58f);
    QJsonArray asphalt  = vec3(0.15f, 0.15f, 0.16f);
    QJsonArray grass    = vec3(0.3f, 0.5f, 0.25f);

    // Base slab: green for parks, sidewalk for everything else. Top surface sits at y = 0.
    QJsonArray base = (tile.kind == TileKind::PARK) ? grass : sidewalk;
    children.append(box(0, -0.025f, 0, ts, 0.05f, ts, base));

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

    switch (tile.kind) {
    case TileKind::BUILDING:
    case TileKind::TOWER: {
        bool tower = tile.kind == TileKind::TOWER;
        std::uniform_real_distribution<float> h(tower ? p.towerMin : p.minHeight,
                                                tower ? p.towerMax : p.maxHeight);
        float height = h(rng);
        QJsonObject b;
        b["translate"] = vec3(0, height / 2, 0);
        b["scale"] = vec3(0.7f * p.tileSize, height, 0.7f * p.tileSize);
        b["primitives"] = QJsonArray{ primitive("cube", vec3(0.8f, 0.75f, 0.7f)) };
        children.append(b);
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
    QJsonArray groups;
    for (int z = 0; z < solver.depth(); z++)
        for (int x = 0; x < solver.width(); x++) {
            int t = solver.tileAt(x, z);
            if (t >= 0) groups.append(tileGroup(tiles.tile(t), x, z, params, rng));
        }

    QJsonObject root;
    root["name"] = "wfc_city";

    // Required by ScenefileReader
    QJsonObject global;
    global["ambientCoeff"]  = 0.3;
    global["diffuseCoeff"]  = 0.6;
    global["specularCoeff"] = 0.3;
    root["globalData"] = global;

    // Camera looks at the city center from a raised corner
    float cx = 0.5f * (solver.width() - 1) * params.tileSize;
    float cz = 0.5f * (solver.depth() - 1) * params.tileSize;
    float span = std::max(solver.width(), solver.depth()) * params.tileSize;
    QJsonObject camera;
    camera["position"]    = vec3(cx + 0.9f * span, 0.8f * span, cz + 0.9f * span);
    camera["focus"]       = vec3(cx, 0, cz);
    camera["up"]          = vec3(0, 1, 0);
    camera["heightAngle"] = 45.0;
    root["cameraData"] = camera;

    // Placeholder light so the city renders now; swap for your area light later
    QJsonObject sun;
    sun["type"]      = "directional";
    sun["color"]     = vec3(1.0f, 0.95f, 0.85f);
    sun["direction"] = vec3(-1.0f, -2.0f, -0.6f);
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
