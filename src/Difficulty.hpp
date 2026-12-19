#pragma once
// Geode side: replace the face of GJDifficultySprite by WinGDPS custom icons.
#include <Geode/Geode.hpp>
#include <optional>
#include <string>
#include <string_view>

#include "AtlasRects.hpp"
#include "Logic.hpp"

namespace wdps {

using namespace geode::prelude;

// GD 2.2 stores many numbers as "seed values" (.value()), older ones as plain ints.
template <class T>
inline int intValue(T&& v) {
    if constexpr (requires { v.value(); })
        return static_cast<int>(v.value());
    else
        return static_cast<int>(v);
}

inline atlas::R rectFor(Resolved const& r) {
    switch (r.kind) {
        case Kind::Challenge:
            return r.base == 3 ? atlas::chal3 : r.base == 9 ? atlas::chal9 : atlas::chal15;
        case Kind::Memory:
            if (atlas::mem[r.base].w > 0) return atlas::mem[r.base];
            return atlas::base[r.base];
        default:
            return atlas::base[r.base];
    }
}

inline CCSpriteFrame* frameFor(Resolved const& r) {
    static const std::string path = std::string("dif_atlas.png"_spr);
    auto tex = CCTextureCache::sharedTextureCache()->addImage(path.c_str(), false);
    if (!tex) return nullptr;
    auto rc = rectFor(r);
    if (rc.w <= 0 || rc.h <= 0) return nullptr;
    // texture size in points: UHD = 1/4 of pixels, HD = 1/2, SD = 1/1
    float k = tex->getContentSize().width / static_cast<float>(atlas::W);
    return CCSpriteFrame::createWithTexture(tex, CCRectMake(rc.x * k, rc.y * k, rc.w * k, rc.h * k));
}

inline std::optional<Resolved> resolveLevel(GJGameLevel* level) {
    if (!level) return std::nullopt;
    auto mod = Mod::get();
    if (!mod->getSettingValue<bool>("enable-icons")) return std::nullopt;

    std::string name = level->m_levelName;
    int stars = intValue(level->m_stars);
    // "N/A" face: not auto, not demon and the stored difficulty is NA (-1) or 0
    bool isNA = !level->m_autoLevel && intValue(level->m_demon) == 0 &&
                static_cast<int>(level->m_difficulty) <= 0;
    return resolve(stars, isNA, name, mod->getSettingValue<bool>("memory-by-name"));
}

// plain difficulty by star count (used by the rate panel preview)
inline std::optional<Resolved> resolveStars(int stars) {
    if (!Mod::get()->getSettingValue<bool>("enable-icons")) return std::nullopt;
    if (stars < 1 || stars > 20) return std::nullopt;
    return resolve(stars, false, "", false);
}

inline void applyResolved(GJDifficultySprite* spr, Resolved const& res) {
    if (!spr) return;
    auto frame = frameFor(res);
    if (!frame) {
        log::warn("WinGDPS Plus: icon for '{}' is missing", res.name);
        return;
    }
    spr->setDisplayFrame(frame);
}

inline void applyTo(GJDifficultySprite* spr, GJGameLevel* level) {
    if (auto res = resolveLevel(level)) applyResolved(spr, *res);
}

// walks a node tree and re-skins every difficulty sprite it finds
inline void applyTree(CCNode* node, GJGameLevel* level) {
    if (!node || !level) return;
    if (auto d = typeinfo_cast<GJDifficultySprite*>(node)) {
        applyTo(d, level);
        return;
    }
    auto children = node->getChildren();
    if (!children) return;
    for (auto child : CCArrayExt<CCNode*>(children))
        applyTree(child, level);
}

} // namespace wdps
