#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>

#include "Stats.hpp"
#include "StatsPopup.hpp"

using namespace geode::prelude;

static CCMenuItemSpriteExtra* makeStatsButton(CCObject* target, SEL_MenuHandler callback) {
    auto spr = CCSprite::createWithSpriteFrameName("GJ_statsBtn_001.png");
    spr->setScale(0.75f);
    auto btn = CCMenuItemSpriteExtra::create(spr, target, callback);
    btn->setID("open-button"_spr);
    return btn;
}

// ------------------------------------------------------------- PlayLayer
// Detects the level, tracks each attempt and records where it ended.

class $modify(STPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        st::Tracker::get().beginLevel(level);
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        // resetLevel can run before our init hook has finished, so make sure
        // the level is loaded (no-op if it already is).
        st::Tracker::get().beginLevel(m_level);
        // After the reset the player sits at the start position / checkpoint,
        // so the current percent is where this attempt begins.
        st::Tracker::get().beginAttempt(this->getCurrentPercent(), m_isPracticeMode);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        float percent = this->getCurrentPercent();
        PlayLayer::destroyPlayer(player, object);

        if (object == m_anticheatSpike) return;
        if (m_isTestMode) return;
        if (!(m_player1->m_isDead || m_player2->m_isDead)) return; // e.g. noclip

        st::Tracker::get().endAttempt(percent, false);
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        if (!m_isTestMode) {
            st::Tracker::get().endAttempt(100.f, true);
        }
    }

    void onQuit() {
        // Save everything when the player leaves the level.
        st::Tracker::get().endLevel();
        PlayLayer::onQuit();
    }
};

// ------------------------------------------------------------ PauseLayer
// Adds a stats button to the pause menu.

class $modify(STPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto pl = PlayLayer::get();
        if (!pl || !st::isSupported(pl->m_level)) return;

        auto btn = makeStatsButton(this, menu_selector(STPauseLayer::onSkillTracker));

        if (auto menu = this->getChildByID("right-button-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto menu2 = CCMenu::create();
            auto win = CCDirector::get()->getWinSize();
            menu2->setPosition({win.width - 32.f, 32.f});
            menu2->addChild(btn);
            this->addChild(menu2);
        }
    }

    void onSkillTracker(CCObject*) {
        if (auto pl = PlayLayer::get()) {
            if (auto popup = StatsPopup::create(pl->m_level)) popup->show();
        }
    }
};

// -------------------------------------------------------- LevelInfoLayer
// Lets players check a level's stats from its info page too.

class $modify(STLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;
        if (!st::isSupported(level)) return true;

        if (auto menu = this->getChildByID("left-side-menu")) {
            menu->addChild(makeStatsButton(this, menu_selector(STLevelInfoLayer::onSkillTracker)));
            menu->updateLayout();
        }
        return true;
    }

    void onSkillTracker(CCObject*) {
        if (auto popup = StatsPopup::create(m_level)) popup->show();
    }
};
