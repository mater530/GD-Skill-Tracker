#pragma once

#include <Geode/Geode.hpp>
#include "Stats.hpp"

class StatsPopup : public geode::Popup {
protected:
    st::LevelStats m_stats;
    cocos2d::CCNode* m_content = nullptr;
    cocos2d::CCLabelBMFont* m_summary = nullptr;
    std::array<ButtonSprite*, 5> m_tabSprites{};
    int m_tab = 0;

    bool init(GJGameLevel* level);
    void showTab(int tab);
    void updateSummary();
    void onTab(cocos2d::CCObject* sender);
    void onReset(cocos2d::CCObject*);

public:
    static StatsPopup* create(GJGameLevel* level);
};
