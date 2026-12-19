#include <Geode/Geode.hpp>
#include <Geode/modify/GJDifficultySprite.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/RateStarsLayer.hpp>

#include <algorithm>
#include <string>
#include <vector>

#include "Difficulty.hpp"

using namespace geode::prelude;

namespace {
    wdps::FilterState g_filter;

    bool setting(char const* key) {
        return Mod::get()->getSettingValue<bool>(key);
    }

    // ---- filter state is remembered between launches -------------------
    std::string encodeFilter() {
        std::string s;
        for (int i = 1; i <= 20; ++i) s += g_filter.base[i] ? '1' : '0';
        for (int i = 0; i < 3; ++i) s += g_filter.chal[i] ? '1' : '0';
        s += static_cast<char>('0' + g_filter.memory);
        return s;
    }

    void saveFilter() {
        Mod::get()->setSavedValue<std::string>("filter", encodeFilter());
    }

    void loadFilter() {
        auto s = Mod::get()->getSavedValue<std::string>("filter", "");
        if (s.size() != 24) return;
        for (int i = 1; i <= 20; ++i) g_filter.base[i] = s[i - 1] == '1';
        for (int i = 0; i < 3; ++i) g_filter.chal[i] = s[20 + i] == '1';
        int m = s[23] - '0';
        g_filter.memory = (m >= 0 && m <= 2) ? m : 0;
    }

    bool isDigits(std::string const& q) {
        return !q.empty() && std::all_of(q.begin(), q.end(), [](unsigned char c) { return c >= '0' && c <= '9'; });
    }
}

// ---------------------------------------------------------------------------
// 1) Custom difficulty icons everywhere the game draws a difficulty face
// ---------------------------------------------------------------------------

class $modify(WinGDPSDifficultySprite, GJDifficultySprite) {
    struct Fields {
        bool m_has = false;
        wdps::Resolved m_res;
    };

    void updateFeatureStateFromLevel(GJGameLevel* level) {
        GJDifficultySprite::updateFeatureStateFromLevel(level);
        if (auto res = wdps::resolveLevel(level)) {
            m_fields->m_has = true;
            m_fields->m_res = *res;
            wdps::applyResolved(this, *res);
        } else {
            m_fields->m_has = false;
            wdps::clearCustom(this);
        }
    }

    // the game redraws the face later (e.g. after the download): keep our icon
    void updateDifficultyFrame(int difficulty, GJDifficultyName name) {
        GJDifficultySprite::updateDifficultyFrame(difficulty, name);
        if (m_fields->m_has && setting("enable-icons"))
            wdps::applyResolved(this, m_fields->m_res);
    }
};

class $modify(WinGDPSLevelCell, LevelCell) {
    void loadFromLevel(GJGameLevel* level) {
        LevelCell::loadFromLevel(level);
        wdps::applyTree(this, level);
        if (setting("captions-lists")) {
            if (auto face = wdps::findFace(this)) {
                if (auto res = wdps::resolveLevel(level))
                    wdps::addCaptionChild(face, *res, 0.45f);
            }
        }
    }
};

class $modify(WinGDPSLevelInfoLayer, LevelInfoLayer) {
    // caption under the face (and under the stars line)
    void showWinCaption(GJGameLevel* level) {
        auto spr = m_difficultySprite;
        if (!spr || !spr->getParent()) return;
        auto parent = spr->getParent();
        if (auto old = parent->getChildByID(wdps::captionID())) old->removeFromParent();
        if (!setting("captions")) return;
        auto res = wdps::resolveLevel(level);
        if (!res) return;
        auto cap = wdps::spriteForRect(wdps::captionRectFor(*res));
        if (!cap) return;
        const float s = 0.8f;
        cap->setScale(s);
        cap->setID(wdps::captionID());
        const float capH = cap->getContentSize().height * s;
        const float faceH = spr->getContentSize().height * spr->getScale();
        float y = spr->getPositionY() - faceH / 2.f - capH / 2.f - 1.f;
        if (m_starsLabel && m_starsLabel->getParent()) {
            auto world = m_starsLabel->getParent()->convertToWorldSpace(m_starsLabel->getPosition());
            auto local = parent->convertToNodeSpace(world);
            if (local.y < spr->getPositionY())
                y = std::min(y, local.y - 9.f - capH / 2.f);
        }
        cap->setPosition({spr->getPositionX(), y});
        parent->addChild(cap, spr->getZOrder() + 1);
    }

    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge))
            return false;
        wdps::applyTree(this, level);
        this->showWinCaption(level);
        return true;
    }

    void levelDownloadFinished(GJGameLevel* level) {
        LevelInfoLayer::levelDownloadFinished(level);
        auto lvl = level ? level : m_level;
        wdps::applyTree(this, lvl);
        this->showWinCaption(lvl);
    }
};

// Moderator rate panel: the preview face follows the chosen star count
class $modify(WinGDPSRateStarsLayer, RateStarsLayer) {
    void showCustomFace() {
        if (!m_difficultySprite) return;
        if (auto res = wdps::resolveStars(m_starsRate))
            wdps::applyResolved(m_difficultySprite, *res);
        else
            wdps::clearCustom(m_difficultySprite);
    }

    bool init(int levelID, bool platformer, bool moderator) {
        if (!RateStarsLayer::init(levelID, platformer, moderator))
            return false;
        this->showCustomFace();
        return true;
    }

    void selectRating(CCObject* sender) {
        RateStarsLayer::selectRating(sender);
        this->showCustomFace();
    }
};

// ---------------------------------------------------------------------------
// 2) Difficulty filter: WinGDPS faces in the search screen
// ---------------------------------------------------------------------------

// our own panel: 20 difficulties + 3 challenges + Memory mode
class WinFilterLayer : public CCLayerColor {
protected:
    std::vector<CCSprite*> m_faces;
    std::vector<CCSprite*> m_caps;
    std::vector<CCSprite*> m_ticks;
    CCLabelBMFont* m_memLabel = nullptr;

    static constexpr int kCells = 23;

    static bool isChal(int i) { return i >= 20; }
    static int baseOf(int i) { return i < 20 ? i + 1 : (i == 20 ? 3 : i == 21 ? 9 : 15); }

    bool selected(int i) const {
        return isChal(i) ? g_filter.chal[wdps::chalIndex(baseOf(i))] : g_filter.base[baseOf(i)];
    }

    void refresh() {
        for (int i = 0; i < kCells; ++i) {
            bool on = selected(i);
            GLubyte op = on ? 255 : 90;
            if (m_faces[i]) m_faces[i]->setOpacity(op);
            if (m_caps[i]) m_caps[i]->setOpacity(op);
            if (m_ticks[i]) m_ticks[i]->setVisible(on);
        }
        if (m_memLabel) {
            static const char* t[3] = {"Memory: show", "Memory: hide", "Memory: only"};
            m_memLabel->setString(t[g_filter.memory % 3]);
        }
    }

public:
    static WinFilterLayer* create() {
        auto ret = new WinFilterLayer();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    static void open() {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return;
        if (auto layer = create())
            scene->addChild(layer, 9999);
    }

    bool init() override {
        if (!CCLayerColor::initWithColor(ccc4(0, 0, 0, 160)))
            return false;
        this->setTouchEnabled(true);
        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchPriority(-500);
        this->setKeypadEnabled(true);

        auto win = CCDirector::sharedDirector()->getWinSize();
        const float cx = win.width / 2.f;
        const float cy = win.height / 2.f;
        const float panelW = 372.f, panelH = 268.f;

        auto bg = extension::CCScale9Sprite::create("GJ_square01.png");
        if (bg) {
            bg->setContentSize({panelW, panelH});
            bg->setPosition({cx, cy});
            this->addChild(bg);
        }

        auto title = CCLabelBMFont::create("WinGDPS difficulties", "goldFont.fnt");
        title->setScale(0.7f);
        title->setPosition({cx, cy + panelH / 2.f - 20.f});
        this->addChild(title);

        auto menu = CCMenu::create();
        menu->setPosition(CCPointZero);
        menu->setTouchPriority(-501);
        this->addChild(menu);

        // grid 8 x 3
        const int cols = 8;
        const float colW = 44.f, rowH = 62.f;
        const float gx0 = cx - (cols - 1) * colW / 2.f;
        const float gy0 = cy + panelH / 2.f - 76.f;
        m_faces.assign(kCells, nullptr);
        m_caps.assign(kCells, nullptr);
        m_ticks.assign(kCells, nullptr);
        for (int i = 0; i < kCells; ++i) {
            const int b = baseOf(i);
            auto res = wdps::make(isChal(i) ? wdps::Kind::Challenge : wdps::Kind::Base, b, 0);

            auto node = CCNode::create();
            node->setContentSize({colW - 2.f, rowH - 6.f});
            const float w = node->getContentSize().width;
            const float h = node->getContentSize().height;

            if (auto face = wdps::spriteForRect(wdps::rectFor(res))) {
                auto sz = face->getContentSize();
                face->setScale(std::min(1.f, 34.f / std::max(sz.width, sz.height)));
                face->setPosition({w / 2.f, h - 20.f});
                node->addChild(face);
                m_faces[i] = face;
            }
            if (auto cap = wdps::spriteForRect(wdps::captionRectFor(res))) {
                cap->setScale(std::min(0.55f, (colW - 4.f) / cap->getContentSize().width));
                cap->setPosition({w / 2.f, 12.f});
                node->addChild(cap);
                m_caps[i] = cap;
            }
            if (auto tick = CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png")) {
                tick->setScale(0.55f);
                tick->setPosition({w - 5.f, h - 6.f});
                node->addChild(tick, 5);
                m_ticks[i] = tick;
            }

            auto item = CCMenuItemSpriteExtra::create(node, nullptr, this, menu_selector(WinFilterLayer::onCell));
            item->setTag(i);
            item->setPosition({gx0 + (i % cols) * colW, gy0 - (i / cols) * rowH});
            menu->addChild(item);
        }

        // Memory mode (the 24th cell of the grid)
        m_memLabel = CCLabelBMFont::create("Memory: show", "bigFont.fnt");
        m_memLabel->setScale(0.34f);
        auto memItem = CCMenuItemLabel::create(m_memLabel, this, menu_selector(WinFilterLayer::onMemory));
        memItem->setPosition({gx0 + 7 * colW, gy0 - 2 * rowH});
        menu->addChild(memItem);

        auto hint = CCLabelBMFont::create("Tap faces to choose. Nothing chosen = no filter.", "chatFont.fnt");
        hint->setScale(0.55f);
        hint->setPosition({cx, cy - panelH / 2.f + 52.f});
        this->addChild(hint);

        auto clear = CCMenuItemSpriteExtra::create(ButtonSprite::create("Clear"), nullptr, this, menu_selector(WinFilterLayer::onClear));
        clear->setPosition({cx - 50.f, cy - panelH / 2.f + 26.f});
        menu->addChild(clear);
        auto ok = CCMenuItemSpriteExtra::create(ButtonSprite::create("OK"), nullptr, this, menu_selector(WinFilterLayer::onClose));
        ok->setPosition({cx + 50.f, cy - panelH / 2.f + 26.f});
        menu->addChild(ok);

        this->refresh();
        return true;
    }

    bool ccTouchBegan(CCTouch*, CCEvent*) override { return true; }
    void keyBackClicked() override { this->onClose(nullptr); }

    void onCell(CCObject* sender) {
        int i = static_cast<CCNode*>(sender)->getTag();
        if (i < 0 || i >= kCells) return;
        if (isChal(i)) {
            bool& v = g_filter.chal[wdps::chalIndex(baseOf(i))];
            v = !v;
        } else {
            bool& v = g_filter.base[baseOf(i)];
            v = !v;
        }
        saveFilter();
        this->refresh();
    }

    void onMemory(CCObject*) {
        g_filter.memory = (g_filter.memory + 1) % 3;
        saveFilter();
        this->refresh();
    }

    void onClear(CCObject*) {
        g_filter = wdps::FilterState();
        saveFilter();
        this->refresh();
    }

    void onClose(CCObject*) {
        this->setKeypadEnabled(false);
        this->removeFromParentAndCleanup(true);
    }
};

class $modify(WinGDPSLevelSearchLayer, LevelSearchLayer) {
    bool init(int type) {
        if (!LevelSearchLayer::init(type))
            return false;
        if (!setting("custom-filter"))
            return true;

        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition(CCPointZero);
        this->addChild(menu, 1000);

        auto btn = CCMenuItemSpriteExtra::create(ButtonSprite::create("WinGDPS"), nullptr, this,
                                                 menu_selector(WinGDPSLevelSearchLayer::onWinFilter));
        btn->setScale(0.7f);
        btn->setPosition({win.width - 60.f, win.height - 165.f});
        menu->addChild(btn);
        return true;
    }

    void onWinFilter(CCObject*) {
        WinFilterLayer::open();
    }

    // narrow the SERVER query to the stock buckets the chosen faces live in
    GJSearchObject* getSearchObject(SearchType type, gd::string query) {
        auto result = LevelSearchLayer::getSearchObject(type, query);
        if (!result || type != SearchType::Search) return result;
        if (!setting("custom-filter") || !g_filter.any()) return result;
        if (isDigits(std::string(query))) return result;      // a level ID search stays as it is
        if (!setting("filter-narrow-query")) return result;

        bool demon = false;
        int single = -1;
        std::string diff = wdps::serverDifficulty(g_filter, demon, single);
        if (!diff.empty())
            result->m_difficulty = diff;
        result->m_starFilter = true;         // custom difficulties are rated levels
        return result;
    }
};

// results of a search: hide the levels that are not in the chosen faces
class $modify(WinGDPSLevelBrowserLayer, LevelBrowserLayer) {
    void loadLevelsFinished(CCArray* levels, char const* key, int type) {
        if (levels && setting("custom-filter") && g_filter.any() && m_searchObject &&
            m_searchObject->m_searchType == SearchType::Search &&
            !isDigits(std::string(m_searchObject->m_searchQuery))) {
            auto out = CCArray::create();
            for (auto obj : CCArrayExt<CCObject*>(levels)) {
                auto level = typeinfo_cast<GJGameLevel*>(obj);
                if (!level) { out->addObject(obj); continue; }
                if (wdps::passes(g_filter, wdps::resolveLevelRaw(level)))
                    out->addObject(obj);
            }
            LevelBrowserLayer::loadLevelsFinished(out, key, type);
            return;
        }
        LevelBrowserLayer::loadLevelsFinished(levels, key, type);
    }
};

$on_mod(Loaded) {
    loadFilter();
    log::info("WinGDPS Plus 1.2.0 loaded: icons {}, filter {}.",
              setting("enable-icons") ? "on" : "off", setting("custom-filter") ? "on" : "off");
}
