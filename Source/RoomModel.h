#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace roomspace
{

inline constexpr int kNumBands = 8;
inline constexpr std::array<float, kNumBands> kBandFreqs = { 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f };

enum class SurfaceId : int { Floor = 0, Ceiling, West, East, South, North, Count };
enum class MaterialId : int { Concrete = 0, Plaster, Wood, Glass, Curtain, Carpet, Absorber, Audience, Count };
enum class RoomShape : int { Rect = 0, LShaped };
enum class RoomPreset : int { Custom = 0, LivingRoom, Bedroom, Kitchen, Bathroom, JapaneseRoom, Count };
enum class ObjectType : int
{
    Sofa = 0, Bed, Bookcase, Wardrobe, ClothesRack, Curtain, Rug, Desk,
    AbsorberBoard, DiffuserPanel, OpenWindow, GlassWindow, Houseplant, Cushion, DiningTable, Cabinet,
    Count
};

struct MaterialSpec
{
    const char* nameEn;
    const char* nameJa;
    std::array<float, kNumBands> alpha;
    std::array<float, kNumBands> scatter;
    unsigned int colorArgb;
};

inline const MaterialSpec& getMaterialSpec(MaterialId id)
{
    static const std::array<MaterialSpec, (size_t)MaterialId::Count> kTable = {{
        { "Concrete", "コンクリート", { .02f,.02f,.03f,.03f,.04f,.05f,.06f,.08f }, { .02f,.02f,.03f,.04f,.06f,.08f,.10f,.12f }, 0xff5a6670 },
        { "Plaster",  "しっくい",     { .12f,.10f,.08f,.06f,.05f,.04f,.04f,.04f }, { .04f,.04f,.05f,.06f,.08f,.10f,.12f,.14f }, 0xffb8b2a6 },
        { "Wood",     "木材",         { .15f,.11f,.10f,.08f,.08f,.08f,.08f,.08f }, { .08f,.08f,.10f,.12f,.15f,.18f,.20f,.22f }, 0xff9e7b56 },
        { "Glass",    "ガラス",       { .18f,.06f,.04f,.03f,.02f,.02f,.02f,.02f }, { .01f,.01f,.02f,.02f,.03f,.04f,.05f,.06f }, 0xff6cabc1 },
        { "Curtain",  "カーテン",     { .08f,.15f,.35f,.55f,.65f,.72f,.75f,.75f }, { .08f,.10f,.14f,.20f,.28f,.34f,.38f,.40f }, 0xff8a82b3 },
        { "Carpet",   "カーペット",   { .02f,.06f,.14f,.37f,.60f,.65f,.70f,.70f }, { .10f,.12f,.16f,.20f,.22f,.24f,.26f,.28f }, 0xff8f6e64 },
        { "Absorber", "吸音材",       { .18f,.45f,.80f,.92f,.95f,.95f,.95f,.95f }, { .12f,.18f,.25f,.32f,.38f,.42f,.45f,.48f }, 0xff568c7e },
        { "Audience", "客席",         { .25f,.40f,.55f,.70f,.78f,.82f,.82f,.82f }, { .16f,.20f,.24f,.30f,.35f,.40f,.42f,.44f }, 0xff9d7858 }
    }};
    int idx = (int)id;
    if (idx < 0 || idx >= (int)MaterialId::Count) idx = 0;
    return kTable[(size_t)idx];
}

struct ObjectCatalogEntry
{
    const char* nameEn;
    const char* nameJa;
    float w, d, h;
    unsigned int colorArgb;
    bool wallMounted;
    bool isOpening;
    std::array<float, kNumBands> alpha;
    std::array<float, kNumBands> scatter;
};

inline const ObjectCatalogEntry& getObjectSpec(ObjectType type)
{
    static const std::array<ObjectCatalogEntry, (size_t)ObjectType::Count> kCatalog = {{
        { "Sofa",          "ソファ",             2.00f, 0.90f, 0.85f, 0xffb38f66, false, false, { .08f,.14f,.28f,.42f,.52f,.58f,.60f,.60f }, { .35f,.38f,.40f,.42f,.45f,.48f,.50f,.52f } },
        { "Bed",           "ベッド",             2.00f, 2.00f, 0.62f, 0xff9b866a, false, false, { .12f,.20f,.34f,.50f,.60f,.66f,.68f,.68f }, { .28f,.32f,.36f,.40f,.44f,.47f,.50f,.52f } },
        { "Bookcase",      "本棚",               1.20f, 0.38f, 2.00f, 0xff8e7251, false, false, { .08f,.10f,.12f,.16f,.20f,.22f,.24f,.25f }, { .40f,.45f,.50f,.54f,.58f,.62f,.65f,.67f } },
        { "Wardrobe",      "ワードローブ",       1.20f, 0.62f, 2.10f, 0xffa17d58, false, false, { .08f,.10f,.12f,.14f,.15f,.16f,.17f,.18f }, { .18f,.20f,.22f,.24f,.26f,.28f,.30f,.32f } },
        { "Clothes rack",  "衣類ラック",         1.40f, 0.55f, 1.65f, 0xff7b9d91, false, false, { .10f,.22f,.40f,.62f,.72f,.76f,.78f,.78f }, { .28f,.34f,.40f,.46f,.50f,.54f,.56f,.58f } },
        { "Curtain",       "カーテン",           1.80f, 0.08f, 2.40f, 0xff8a82b3, false, false, { .08f,.16f,.34f,.55f,.68f,.74f,.76f,.76f }, { .12f,.16f,.20f,.25f,.30f,.34f,.38f,.40f } },
        { "Rug",           "ラグ",               2.00f, 1.50f, 0.04f, 0xff987b72, false, false, { .02f,.05f,.14f,.38f,.62f,.68f,.72f,.72f }, { .12f,.15f,.18f,.22f,.25f,.28f,.30f,.32f } },
        { "Desk",          "机",                 1.40f, 0.70f, 0.75f, 0xffaa966f, false, false, { .06f,.08f,.10f,.12f,.14f,.15f,.16f,.16f }, { .30f,.34f,.38f,.42f,.45f,.48f,.50f,.52f } },
        { "Absorber board","吸音ボード",         1.20f, 0.08f, 1.00f, 0xff568c7e, true,  false, { .18f,.45f,.80f,.92f,.95f,.95f,.95f,.95f }, { .08f,.12f,.18f,.22f,.25f,.28f,.30f,.32f } },
        { "Diffuser panel","乱反射板",           1.20f, 0.12f, 1.00f, 0xff9475a8, true,  false, { .04f,.05f,.07f,.09f,.12f,.16f,.20f,.24f }, { .25f,.45f,.68f,.82f,.88f,.88f,.85f,.82f } },
        { "Open window",   "開放窓",             1.00f, 0.08f, 0.90f, 0xff527d91, true,  true,  { .98f,.98f,.98f,.98f,.98f,.98f,.98f,.98f }, { 0,0,0,0,0,0,0,0 } },
        { "Glass window",  "ガラス窓",           1.00f, 0.08f, 0.90f, 0xff6cabc1, true,  false, { .18f,.06f,.04f,.03f,.02f,.02f,.02f,.02f }, { .01f,.01f,.02f,.02f,.03f,.04f,.05f,.06f } },
        { "Houseplant",    "観葉植物",           0.65f, 0.65f, 1.40f, 0xff668e62, false, false, { .12f,.20f,.30f,.40f,.48f,.52f,.54f,.54f }, { .55f,.62f,.68f,.72f,.75f,.76f,.78f,.78f } },
        { "Cushion",       "クッション",         0.55f, 0.55f, 0.18f, 0xffc08071, false, false, { .12f,.22f,.42f,.62f,.72f,.76f,.78f,.78f }, { .18f,.22f,.28f,.32f,.36f,.38f,.40f,.40f } },
        { "Dining table",  "ダイニングテーブル", 1.50f, 0.85f, 0.75f, 0xffa88c68, false, false, { .04f,.06f,.08f,.10f,.12f,.13f,.14f,.14f }, { .25f,.28f,.32f,.36f,.40f,.42f,.44f,.45f } },
        { "Cabinet",       "収納棚",             1.50f, 0.55f, 2.00f, 0xff8c7860, false, false, { .08f,.10f,.12f,.14f,.16f,.18f,.20f,.20f }, { .18f,.20f,.24f,.28f,.32f,.34f,.36f,.38f } }
    }};
    int idx = (int)type;
    if (idx < 0 || idx >= (int)ObjectType::Count) idx = 0;
    return kCatalog[(size_t)idx];
}

struct RoomObject
{
    int id = 1;
    ObjectType type = ObjectType::Sofa;
    float x = 3.0f, y = 4.0f, z = 0.0f;
    float w = 2.0f, d = 0.9f, h = 0.85f;
    float rotationDeg = 0.0f;
    bool wallMounted = false;
    SurfaceId wall = SurfaceId::North;
};

struct RoomScene
{
    float dimX = 6.0f, dimY = 8.0f, dimZ = 3.0f;
    RoomShape shape = RoomShape::Rect;

    float srcX = 3.0f, srcY = 6.0f, srcZ = 1.5f, srcAzimuthDeg = 180.0f, srcBeamWidthDeg = 360.0f;
    float micX = 3.0f, micY = 2.0f, micZ = 1.5f, micAzimuthDeg = 0.0f, micBeamWidthDeg = 360.0f;
    bool micStereoEnabled = true;
    float micSpacing = 0.20f;

    std::array<MaterialId, (size_t)SurfaceId::Count> surfaces = {
        MaterialId::Wood, MaterialId::Plaster, MaterialId::Concrete,
        MaterialId::Concrete, MaterialId::Concrete, MaterialId::Concrete
    };

    int reflectionOrder = 4;
    float modeLimitHz = 250.0f;
    std::vector<RoomObject> objects;

    float mixPct = 35.0f;
    float outputDb = 0.0f;

    // Clutter & spatial density distribution macros (defaults match v0.1.1 behavior)
    float clutterPct = 0.0f;      // 0..100%
    int clutterSeed = 1;          // 1..16
    float biasX = 0.0f;           // -100..+100% (west <-> east)
    float biasY = 0.0f;           // -100..+100% (south <-> north)
    float wallCenter = 0.0f;      // -100..+100% (center <-> perimeter)
    float preDelayMs = 0.0f;      // 0..100 ms
    float diffusionPct = 50.0f;   // 0..100%
    bool manualDecay = false;     // false=Auto (room physics), true=Manual targetDecaySec
    float targetDecaySec = 1.20f; // 0.15..8.00 s
};

struct ClutterDot
{
    float nx = 0.5f, ny = 0.5f, radius = 0.08f;
};

inline float hashSigned(uint32_t n)
{
    n ^= n >> 16; n *= 0x7feb352dU;
    n ^= n >> 15; n *= 0x846ca68bU;
    n ^= n >> 16;
    return ((float)n / 4294967295.0f) * 2.0f - 1.0f;
}

inline float hash01(uint32_t n)
{
    return 0.5f * (hashSigned(n) + 1.0f);
}

inline float localDensityFactor(const RoomScene& s, float nx, float ny)
{
    const float px = std::clamp(nx, 0.0f, 1.0f) * 2.0f - 1.0f;
    const float py = std::clamp(ny, 0.0f, 1.0f) * 2.0f - 1.0f;
    const float edge = std::max(std::abs(px), std::abs(py)) * 2.0f - 1.0f; // -1 center .. +1 wall
    const float bx = s.biasX * 0.01f;
    const float by = s.biasY * 0.01f;
    const float wc = s.wallCenter * 0.01f;
    const float raw = 1.0f + 0.75f * bx * px + 0.75f * by * py + 0.75f * wc * edge;
    return std::clamp(raw, 0.08f, 2.4f);
}

inline std::vector<ClutterDot> generateClutterDots(const RoomScene& s)
{
    std::vector<ClutterDot> dots;
    if (s.clutterPct <= 0.5f) return dots;
    const int targetCount = std::clamp((int)std::round(s.clutterPct * 1.4f), 4, 140);
    const uint32_t baseSeed = (uint32_t)std::max(1, s.clutterSeed) * 2654435761U;
    dots.reserve((size_t)targetCount);

    for (int i = 0; i < targetCount * 8 && (int)dots.size() < targetCount; ++i)
    {
        const float nx = 0.04f + 0.92f * hash01(baseSeed + (uint32_t)i * 3U + 1U);
        const float ny = 0.04f + 0.92f * hash01(baseSeed + (uint32_t)i * 3U + 2U);
        if (s.shape == RoomShape::LShaped && nx > 0.54f && ny > 0.59f) continue;
        const float dens = localDensityFactor(s, nx, ny);
        const float accept = std::clamp(dens / 2.2f, 0.04f, 1.0f);
        if (hash01(baseSeed + (uint32_t)i * 3U + 3U) <= accept)
        {
            const float r = 0.05f + 0.08f * hash01(baseSeed + (uint32_t)i * 5U + 7U);
            dots.push_back({ nx, ny, r });
        }
    }
    return dots;
}

struct ReflectionPath
{
    float timeSec = 0.0f;
    float lengthMeters = 0.0f;
    float gain = 0.0f;
    float fcHz = 16000.0f;
    float pan = 0.0f;
    int order = 0;
    std::array<float, 3> imagePos = { 0, 0, 0 };
    std::array<SurfaceId, 4> surfaces = {};
    int numSurfaces = 0;
};

struct RoomMode
{
    int nx = 0, ny = 0, nz = 0;
    float frequencyHz = 0.0f;
    float residue = 0.0f;
    float t60Sec = 1.0f;
};

inline RoomScene makePresetScene(RoomPreset preset)
{
    RoomScene s;
    auto addObj = [&](int id, ObjectType t, float x, float y, float rot = 0.0f) {
        const auto& sp = getObjectSpec(t);
        RoomObject o;
        o.id = id; o.type = t; o.x = x; o.y = y; o.z = 0.0f;
        o.w = sp.w; o.d = sp.d; o.h = sp.h; o.rotationDeg = rot;
        o.wallMounted = sp.wallMounted;
        if (o.wallMounted) { o.wall = SurfaceId::North; o.y = s.dimY - o.d * 0.5f; o.z = 1.1f; }
        s.objects.push_back(o);
    };

    switch (preset)
    {
        case RoomPreset::LivingRoom:
            s.dimX = 5.4f; s.dimY = 6.8f; s.dimZ = 2.6f; s.shape = RoomShape::Rect;
            s.srcX = 1.6f; s.srcY = 5.3f; s.micX = 3.7f; s.micY = 2.0f;
            s.surfaces = { MaterialId::Wood, MaterialId::Plaster, MaterialId::Plaster, MaterialId::Plaster, MaterialId::Glass, MaterialId::Plaster };
            addObj(1, ObjectType::Sofa, 2.7f, 1.8f, 180.0f);
            addObj(2, ObjectType::Rug, 2.7f, 3.3f, 0.0f);
            addObj(3, ObjectType::Bookcase, 0.35f, 3.5f, 90.0f);
            addObj(4, ObjectType::Houseplant, 4.7f, 5.8f, 0.0f);
            addObj(5, ObjectType::Curtain, 2.7f, 6.68f, 0.0f);
            break;
        case RoomPreset::Bedroom:
            s.dimX = 4.2f; s.dimY = 4.8f; s.dimZ = 2.5f; s.shape = RoomShape::Rect;
            s.srcX = 1.2f; s.srcY = 3.5f; s.micX = 2.8f; s.micY = 1.4f;
            s.surfaces = { MaterialId::Carpet, MaterialId::Plaster, MaterialId::Plaster, MaterialId::Plaster, MaterialId::Curtain, MaterialId::Plaster };
            addObj(1, ObjectType::Bed, 2.1f, 1.4f, 180.0f);
            addObj(2, ObjectType::Wardrobe, 0.45f, 3.6f, 90.0f);
            addObj(3, ObjectType::Cushion, 1.8f, 0.9f, 0.0f);
            addObj(4, ObjectType::Desk, 3.4f, 3.7f, 0.0f);
            break;
        case RoomPreset::Kitchen:
            s.dimX = 3.6f; s.dimY = 4.6f; s.dimZ = 2.5f; s.shape = RoomShape::LShaped;
            s.srcX = 1.0f; s.srcY = 3.4f; s.micX = 2.4f; s.micY = 1.3f;
            s.surfaces = { MaterialId::Wood, MaterialId::Plaster, MaterialId::Concrete, MaterialId::Plaster, MaterialId::Glass, MaterialId::Concrete };
            addObj(1, ObjectType::Cabinet, 0.9f, 4.25f, 0.0f);
            addObj(2, ObjectType::DiningTable, 2.2f, 1.8f, 0.0f);
            addObj(3, ObjectType::GlassWindow, 1.8f, 4.55f, 0.0f);
            break;
        case RoomPreset::Bathroom:
            s.dimX = 2.4f; s.dimY = 3.0f; s.dimZ = 2.3f; s.shape = RoomShape::Rect;
            s.srcX = 0.8f; s.srcY = 2.1f; s.micX = 1.6f; s.micY = 0.9f;
            s.surfaces = { MaterialId::Concrete, MaterialId::Concrete, MaterialId::Concrete, MaterialId::Glass, MaterialId::Concrete, MaterialId::Concrete };
            addObj(1, ObjectType::GlassWindow, 1.2f, 2.95f, 0.0f);
            break;
        case RoomPreset::JapaneseRoom:
            s.dimX = 3.6f; s.dimY = 5.4f; s.dimZ = 2.4f; s.shape = RoomShape::Rect;
            s.srcX = 1.1f; s.srcY = 3.9f; s.micX = 2.4f; s.micY = 1.5f;
            s.surfaces = { MaterialId::Carpet, MaterialId::Wood, MaterialId::Plaster, MaterialId::Wood, MaterialId::Curtain, MaterialId::Plaster };
            addObj(1, ObjectType::Cushion, 1.4f, 2.7f, 0.0f);
            addObj(2, ObjectType::Cushion, 2.2f, 2.7f, 0.0f);
            addObj(3, ObjectType::Cabinet, 0.45f, 4.5f, 90.0f);
            addObj(4, ObjectType::Curtain, 1.8f, 0.12f, 0.0f);
            break;
        default:
            break;
    }
    return s;
}

inline void clampScene(RoomScene& s)
{
    auto clampf = [](float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); };
    s.dimX = clampf(s.dimX, 2.0f, 30.0f);
    s.dimY = clampf(s.dimY, 2.0f, 40.0f);
    s.dimZ = clampf(s.dimZ, 2.0f, 12.0f);

    auto insideL = [&](float x, float y) {
        return !(s.shape == RoomShape::LShaped && x > s.dimX * 0.54f && y > s.dimY * 0.59f);
    };
    auto clampPoint = [&](float& x, float& y, float& z) {
        x = clampf(x, 0.15f, s.dimX - 0.15f);
        y = clampf(y, 0.15f, s.dimY - 0.15f);
        z = clampf(z, 0.15f, s.dimZ - 0.15f);
        if (!insideL(x, y))
        {
            float cx = s.dimX * 0.54f - 0.15f;
            float cy = s.dimY * 0.59f - 0.15f;
            if (x - cx < y - cy) x = std::max(0.15f, cx);
            else y = std::max(0.15f, cy);
        }
    };
    clampPoint(s.srcX, s.srcY, s.srcZ);
    clampPoint(s.micX, s.micY, s.micZ);
    s.micSpacing = clampf(s.micSpacing, 0.05f, 1.0f);
    s.reflectionOrder = s.reflectionOrder < 1 ? 1 : (s.reflectionOrder > 4 ? 4 : s.reflectionOrder);
    s.modeLimitHz = clampf(s.modeLimitHz, 100.0f, 500.0f);
    s.clutterPct = clampf(s.clutterPct, 0.0f, 100.0f);
    s.clutterSeed = s.clutterSeed < 1 ? 1 : (s.clutterSeed > 16 ? 16 : s.clutterSeed);
    s.biasX = clampf(s.biasX, -100.0f, 100.0f);
    s.biasY = clampf(s.biasY, -100.0f, 100.0f);
    s.wallCenter = clampf(s.wallCenter, -100.0f, 100.0f);
    s.preDelayMs = clampf(s.preDelayMs, 0.0f, 100.0f);
    s.diffusionPct = clampf(s.diffusionPct, 0.0f, 100.0f);
    s.targetDecaySec = clampf(s.targetDecaySec, 0.15f, 8.0f);

    for (auto& o : s.objects)
    {
        o.w = clampf(o.w, 0.2f, s.dimX - 0.1f);
        o.d = clampf(o.d, 0.06f, s.dimY - 0.1f);
        o.h = clampf(o.h, 0.04f, s.dimZ - 0.05f);
        o.x = clampf(o.x, 0.15f, s.dimX - 0.15f);
        o.y = clampf(o.y, 0.15f, s.dimY - 0.15f);
        o.z = clampf(o.z, 0.0f, std::max(0.0f, s.dimZ - o.h));
    }
}

} // namespace roomspace
