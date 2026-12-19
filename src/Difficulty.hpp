#pragma once
// Geode side: show WinGDPS custom icons (and captions) on top of GJDifficultySprite.
//
// The stock face of the sprite is NOT replaced (that would change its content size and
// move the featured/epic glow). It is only made transparent, and our face is added as a child
// in the centre, so the glow keeps the position the game gave it.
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

inline atlas::R captionRectFor(Resolved const& r) {
    if (r.kind == Kind::Challenge)
        return r.base == 3 ? atlas::capChal3 : r.base == 9 ? atlas::capChal9 : atlas::capChal15;
    return atlas::cap[r.base];
}

inline CCSpriteFrame* frameForRect(atlas::R const& rc) {
    static const std::string path = std::string("dif_atlas.png"_spr);
    auto tex = CCTextureCache::sharedTextureCache()->addImage(path.c_str(), false);
    if (!tex) return nullptr;
    if (rc.w <= 0 || rc.h <= 0) return nullptr;
    // texture size in points: UHD = 1/4 of pixels, HD = 1/2, SD = 1/1
    float k = tex->getContentSize().width / static_cast<float>(atlas::W);
    return CCSpriteFrame::createWithTexture(tex, CCRectMake(rc.x * k, rc.y * k, rc.w * k, rc.h * k));
}

inline CCSprite* spriteForRect(atlas::R const& rc) {
    auto frame = frameForRect(rc);
    if (!frame) return nullptr;
    return CCSprite::createWithSpriteFrame(frame);
}

// What the stock game draws for this level (the custom face is derived from it).
inline Stock stockFaceOf(GJGameLevel* level) {
    return stockFace(level->m_autoLevel, intValue(level->m_demon) != 0,
                     level->m_demonDifficulty, level->getAverageDifficulty());
}

// resolution without checking the "enable-icons" setting (used by the search filter too)
inline std::optional<Resolved> resolveLevelRaw(GJGameLevel* level) {
    if (!level) return std::nullopt;
    std::string name = level->m_levelName;
    return resolve(intValue(level->m_stars), stockFaceOf(level), name,
                   Mod::get()->getSettingValue<bool>("memory-by-name"));
}

inline std::optional<Resolved> resolveLevel(GJGameLevel* level) {
    if (!Mod::get()->getSettingValue<bool>("enable-icons")) return std::nullopt;
    return resolveLevelRaw(level);
}

// plain difficulty by star count (used by the rate panel preview)
inline std::optional<Resolved> resolveStars(int stars) {
    if (!Mod::get()->getSettingValue<bool>("enable-icons")) return std::nullopt;
    return wdps::plainStars(stars);
}

inline const char* faceID() {
    static const std::string id = "wingdps-face"_spr;
    return id.c_str();
}
inline const char* captionID() {
    static const std::string id = "wingdps-caption"_spr;
    return id.c_str();
}

// back to the stock face
inline void clearCustom(GJDifficultySprite* spr) {
    if (!spr) return;
    if (auto old = spr->getChildByID(faceID())) old->removeFromParent();
    if (auto cap = spr->getChildByID(captionID())) cap->removeFromParent();
    spr->setOpacity(255);
}

inline void applyResolved(GJDifficultySprite* spr, Resolved const& res) {
    if (!spr) return;
    auto face = spriteForRect(rectFor(res));
    if (!face) {
        log::warn("WinGDPS Plus: icon for '{}' is missing", res.name);
        return;
    }
    if (auto old = spr->getChildByID(faceID())) old->removeFromParent();
    auto size = spr->getContentSize();
    face->setID(faceID());
    face->setPosition({size.width / 2.f, size.height / 2.f});
    spr->addChild(face, 0);
    spr->setOpacity(0);      // hide the stock face, keep its size and the glow around it
}

// caption as a child of the face sprite (used in lists)
inline void addCaptionChild(GJDifficultySprite* spr, Resolved const& res, float scale) {
    if (!spr) return;
    if (auto old = spr->getChildByID(captionID())) old->removeFromParent();
    auto cap = spriteForRect(captionRectFor(res));
    if (!cap) return;
    auto size = spr->getContentSize();
    cap->setID(captionID());
    cap->setScale(scale);
    cap->setPosition({size.width / 2.f, -cap->getContentSize().height * scale * 0.5f});
    spr->addChild(cap, 1);
}

inline void applyTo(GJDifficultySprite* spr, GJGameLevel* level) {
    if (auto res = resolveLevel(level)) applyResolved(spr, *res);
    else clearCustom(spr);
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

// first GJDifficultySprite in a node tree
inline GJDifficultySprite* findFace(CCNode* node) {
    if (!node) return nullptr;
    if (auto d = typeinfo_cast<GJDifficultySprite*>(node)) return d;
    auto children = node->getChildren();
    if (!children) return nullptr;
    for (auto child : CCArrayExt<CCNode*>(children))
        if (auto d = findFace(child)) return d;
    return nullptr;
}

} // namespace wdps
