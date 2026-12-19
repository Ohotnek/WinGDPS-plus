#include <Geode/Geode.hpp>
#include <Geode/modify/GJDifficultySprite.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/RateStarsLayer.hpp>

#include <string>

#include "Difficulty.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// 1) Custom difficulty icons in level lists, profile lists and the level page
// ---------------------------------------------------------------------------

// Works everywhere the game builds a difficulty face from a level
// (lists, level page, daily/weekly, level lists ...).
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
        }
    }

    // the game redraws the face later (e.g. after the download): keep our icon
    void updateDifficultyFrame(int difficulty, GJDifficultyName name) {
        GJDifficultySprite::updateDifficultyFrame(difficulty, name);
        if (m_fields->m_has && Mod::get()->getSettingValue<bool>("enable-icons"))
            wdps::applyResolved(this, m_fields->m_res);
    }
};

class $modify(WinGDPSLevelCell, LevelCell) {
    void loadFromLevel(GJGameLevel* level) {
        LevelCell::loadFromLevel(level);
        wdps::applyTree(this, level);
    }
};

class $modify(WinGDPSLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge))
            return false;
        wdps::applyTree(this, level);
        return true;
    }

    void levelDownloadFinished(GJGameLevel* level) {
        LevelInfoLayer::levelDownloadFinished(level);
        wdps::applyTree(this, level ? level : m_level);
    }
};

// Moderator rate panel: the preview face follows the chosen star count
class $modify(WinGDPSRateStarsLayer, RateStarsLayer) {
    void showCustomFace() {
        if (!m_difficultySprite) return;
        if (auto res = wdps::resolveStars(m_starsRate))
            wdps::applyResolved(m_difficultySprite, *res);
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
// 2) Experimental search filter buttons (off by default, see settings)
// ---------------------------------------------------------------------------
namespace {
    // This is a local UI state. The server-side meaning of custom filters must
    // match the WinGDPS backend; see docs/PROTOCOL_NOTES_RU.md.
    struct WinGDPSFilterState {
        int stars = 0;        // 0 = all, 1..20 = WinGDPS star/difficulty value
        int demon = 0;        // 0 = all, 1..10 = WinGDPS demon filter index
        int challenge = 0;    // 0 = off, 1 = N/A, 2..4 = Easy/Hard/Extreme Challenge
        bool memory = false;
    };

    WinGDPSFilterState g_state;

    std::string starsText() {
        return g_state.stars == 0 ? "Stars: All" : "Stars: " + std::to_string(g_state.stars);
    }

    std::string demonText() {
        static const char* names[] = {
            "Demon: All", "Demon: Easy", "Demon: Normal", "Demon: Medium",
            "Demon: Hard", "Demon: Harder", "Demon: Insane", "Demon: Extreme",
            "Demon: Horrible", "Demon: Evil", "Demon: Ultimate"
        };
        return names[g_state.demon];
    }

    std::string challengeText() {
        static const char* names[] = {
            "Challenge: Off", "Challenge: N/A", "Challenge: Easy",
            "Challenge: Hard", "Challenge: Extreme"
        };
        return names[g_state.challenge];
    }

    std::string memoryText() {
        return g_state.memory ? "Memory: ON" : "Memory: OFF";
    }
}

class $modify(WinGDPSLevelSearchLayer, LevelSearchLayer) {
    struct Fields {
        CCLabelBMFont* starsLabel = nullptr;
        CCLabelBMFont* demonLabel = nullptr;
        CCLabelBMFont* challengeLabel = nullptr;
        CCLabelBMFont* memoryLabel = nullptr;
    };

    bool init(int type) {
        if (!LevelSearchLayer::init(type))
            return false;
        if (!Mod::get()->getSettingValue<bool>("search-filters"))
            return true;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        if (!menu) return true;
        menu->setPosition(CCPointZero);
        this->addChild(menu, 1000);

        // The controls are deliberately placed in a narrow right-side stack,
        // below the stock clear/more-options/view-mode controls.
        const float x = winSize.width - 78.f;
        const float firstY = winSize.height - 165.f;
        const float stepY = 25.f;

        m_fields->starsLabel = CCLabelBMFont::create(starsText().c_str(), "bigFont.fnt");
        m_fields->demonLabel = CCLabelBMFont::create(demonText().c_str(), "bigFont.fnt");
        m_fields->challengeLabel = CCLabelBMFont::create(challengeText().c_str(), "bigFont.fnt");
        m_fields->memoryLabel = CCLabelBMFont::create(memoryText().c_str(), "bigFont.fnt");

        if (!m_fields->starsLabel || !m_fields->demonLabel ||
            !m_fields->challengeLabel || !m_fields->memoryLabel) {
            log::warn("WinGDPS Plus: could not create filter labels");
            return true;
        }

        auto addFilterItem = [&](CCLabelBMFont* label, float y, SEL_MenuHandler callback) {
            label->setScale(0.36f);
            auto item = CCMenuItemLabel::create(label, this, callback);
            if (!item) return;
            item->setScale(0.95f);
            item->setPosition({x, y});
            menu->addChild(item);
        };

        addFilterItem(m_fields->starsLabel, firstY, menu_selector(WinGDPSLevelSearchLayer::onWinGDPSStars));
        addFilterItem(m_fields->demonLabel, firstY - stepY, menu_selector(WinGDPSLevelSearchLayer::onWinGDPSDemon));
        addFilterItem(m_fields->challengeLabel, firstY - stepY * 2.f, menu_selector(WinGDPSLevelSearchLayer::onWinGDPSChallenge));
        addFilterItem(m_fields->memoryLabel, firstY - stepY * 3.f, menu_selector(WinGDPSLevelSearchLayer::onWinGDPSMemory));

        log::info("WinGDPS Plus: search filter controls added");
        return true;
    }

    void refreshWinGDPSLabels() {
        if (m_fields->starsLabel) m_fields->starsLabel->setString(starsText().c_str());
        if (m_fields->demonLabel) m_fields->demonLabel->setString(demonText().c_str());
        if (m_fields->challengeLabel) m_fields->challengeLabel->setString(challengeText().c_str());
        if (m_fields->memoryLabel) m_fields->memoryLabel->setString(memoryText().c_str());
    }

    void onWinGDPSStars(CCObject*) {
        g_state.stars = (g_state.stars + 1) % 21;
        if (g_state.stars > 0) {
            g_state.demon = 0;
            g_state.challenge = 0;
        }
        refreshWinGDPSLabels();
        log::info("WinGDPS Plus: star filter = {}", g_state.stars);
    }

    void onWinGDPSDemon(CCObject*) {
        g_state.demon = (g_state.demon + 1) % 11;
        if (g_state.demon > 0) {
            g_state.stars = 0;
            g_state.challenge = 0;
            g_state.memory = false;
        }
        refreshWinGDPSLabels();
        log::info("WinGDPS Plus: demon filter = {}", g_state.demon);
    }

    void onWinGDPSChallenge(CCObject*) {
        g_state.challenge = (g_state.challenge + 1) % 5;
        if (g_state.challenge > 0) {
            g_state.stars = 0;
            g_state.demon = 0;
            g_state.memory = false;
        }
        refreshWinGDPSLabels();
        log::info("WinGDPS Plus: challenge filter = {}", g_state.challenge);
    }

    void onWinGDPSMemory(CCObject*) {
        g_state.memory = !g_state.memory;
        if (g_state.memory)
            g_state.challenge = 0;
        refreshWinGDPSLabels();
        log::info("WinGDPS Plus: memory filter = {}", g_state.memory ? "on" : "off");
    }

    GJSearchObject* getSearchObject(SearchType type, gd::string query) {
        auto result = LevelSearchLayer::getSearchObject(type, query);
        if (!result)
            return nullptr;
        if (!Mod::get()->getSettingValue<bool>("search-filters"))
            return result;

        // Known Geometry Dash search-object fields. The target GDPS must accept
        // values 11..20 and demon filter IDs 1..10 for the custom categories.
        if (g_state.stars > 0) {
            result->m_difficulty = std::to_string(g_state.stars);
        }

        if (g_state.demon > 0) {
            result->m_demonFilter = static_cast<decltype(result->m_demonFilter)>(g_state.demon);
        }

        // Challenge levels are represented by N/A in the supplied WinGDPS spec.
        // This requests the game's no-star bucket. The server must distinguish
        // Easy/Hard/Extreme Challenge to make the three subfilters exact.
        if (g_state.challenge > 0) {
            result->m_noStarFilter = true;
        }

        // Geometry Dash's stock GJSearchObject has no documented Memory field.
        // We retain the toggle in the UI without inventing an HTTP parameter.
        if (g_state.memory) {
            log::warn("WinGDPS Plus: Memory is selected, but no Memory search field is defined by the supplied server protocol yet");
        }

        return result;
    }
};

$on_mod(Loaded) {
    log::info("WinGDPS Plus 1.1.0 loaded: custom difficulty icons are {}.", Mod::get()->getSettingValue<bool>("enable-icons") ? "on" : "off");
}
