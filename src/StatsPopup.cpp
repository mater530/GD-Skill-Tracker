#include "StatsPopup.hpp"

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {

constexpr float kPopupW = 440.f;
constexpr float kPopupH = 290.f;
constexpr float kW = 400.f;   // content width
constexpr float kH = 186.f;   // content height

char const* kTabNames[5] = {"Sections", "Consistency", "Weakest", "History", "Compare"};

// ------------------------------------------------------------- helpers

ccColor3B rateColor(float r) {
    if (r < 0.f) return {150, 150, 150};
    if (r >= 0.90f) return {80, 255, 120};
    if (r >= 0.75f) return {170, 255, 90};
    if (r >= 0.50f) return {255, 230, 80};
    if (r >= 0.25f) return {255, 150, 60};
    return {255, 80, 80};
}

char const* ratingOf(float r) {
    if (r < 0.f) return "No data";
    if (r >= 0.90f) return "Rock solid";
    if (r >= 0.75f) return "Consistent";
    if (r >= 0.50f) return "Shaky";
    if (r >= 0.25f) return "Weak";
    return "Problem";
}

void trendStyle(st::Trend t, std::string& text, ccColor3B& col) {
    switch (t) {
        case st::Trend::Improving: text = "Better"; col = {90, 255, 130}; break;
        case st::Trend::Steady:    text = "Steady"; col = {255, 230, 90}; break;
        case st::Trend::Worsening: text = "Worse";  col = {255, 90, 90};  break;
        default:                   text = "?";      col = {150, 150, 150}; break;
    }
}

CCLabelBMFont* mkLabel(std::string const& text, float x, float y, float scale,
                       ccColor3B col = {255, 255, 255}, CCPoint anchor = {0.f, 0.5f}) {
    auto l = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
    l->setScale(scale);
    l->setColor(col);
    l->setAnchorPoint(anchor);
    l->setPosition({x, y});
    return l;
}

std::string pctStr(float rate) {
    return rate < 0.f ? std::string("-") : fmt::format("{:.0f}%", rate * 100.f);
}

int floorPct(float p) { return static_cast<int>(std::floor(p)); }

std::string rangeStr(int section) {
    return fmt::format("{}-{}%", section * 2, section * 2 + 2);
}

void addEmpty(CCNode* root, std::string const& msg = "No attempts recorded yet.\nPlay this level and your stats will appear here.") {
    auto l = CCLabelBMFont::create(msg.c_str(), "chatFont.fnt");
    l->setScale(0.6f);
    l->setColor({170, 170, 170});
    l->setAlignment(kCCTextAlignmentCenter);
    l->setPosition({kW / 2, kH / 2});
    root->addChild(l);
}

ScrollLayer* makeScroll(CCSize size) {
    auto scroll = ScrollLayer::create(size);
    scroll->m_contentLayer->setLayout(
        ColumnLayout::create()
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::End)
            ->setAutoGrowAxis(size.height)
            ->setGap(1.f)
    );
    return scroll;
}

void finishScroll(ScrollLayer* scroll) {
    scroll->m_contentLayer->updateLayout();
    scroll->moveToTop();
}

CCNode* mkRow(int index, float height = 15.f) {
    auto row = CCNode::create();
    row->setContentSize({kW, height});
    if (index % 2 == 0) {
        auto bg = CCLayerColor::create({255, 255, 255, 14}, kW, height);
        row->addChild(bg);
    }
    return row;
}

void addBar(CCNode* parent, float x, float y, float maxW, float rate) {
    if (rate < 0.f || maxW <= 0.f) return;
    auto c = rateColor(rate);
    float w = std::max(1.f, maxW * rate);
    auto bar = CCLayerColor::create({c.r, c.g, c.b, 170}, w, 2.f);
    bar->setPosition({x, y});
    parent->addChild(bar);
}

// ---------------------------------------------------------------- tab 0

void buildSections(CCNode* root, st::LevelStats const& s) {
    if (s.attempts == 0) return addEmpty(root);

    auto samples = st::sectionSamples(s);
    float xs[7] = {4, 66, 114, 164, 214, 272, 336};
    char const* heads[7] = {"Section", "Deaths", "Reached", "Passes", "Success", "Death %", "Trend"};
    for (int i = 0; i < 7; ++i) {
        root->addChild(mkLabel(heads[i], xs[i], kH - 7, 0.45f, {170, 170, 170}));
    }

    auto scroll = makeScroll({kW, kH - 16});
    for (int i = 0; i < st::kSections; ++i) {
        auto row = mkRow(i);
        bool hasData = s.secReached[i] > 0;
        GLubyte op = hasData ? 255 : 90;
        float rate = s.sectionRate(i);

        std::string trendText;
        ccColor3B trendCol;
        trendStyle(st::trendOf(samples[i]), trendText, trendCol);

        std::string deathShare = (hasData && s.totalDeaths > 0)
            ? fmt::format("{:.1f}%", 100.f * s.secDeaths[i] / s.totalDeaths)
            : std::string("-");

        std::vector<CCLabelBMFont*> cells = {
            mkLabel(rangeStr(i), xs[0], 7.5f, 0.5f),
            mkLabel(std::to_string(s.secDeaths[i]), xs[1], 7.5f, 0.5f, {255, 150, 150}),
            mkLabel(std::to_string(s.secReached[i]), xs[2], 7.5f, 0.5f),
            mkLabel(std::to_string(s.secPassed[i]), xs[3], 7.5f, 0.5f),
            mkLabel(pctStr(rate), xs[4], 7.5f, 0.5f, rateColor(rate)),
            mkLabel(deathShare, xs[5], 7.5f, 0.5f),
            mkLabel(hasData ? trendText : "-", xs[6], 7.5f, 0.5f, hasData ? trendCol : ccColor3B{150, 150, 150}),
        };
        for (auto c : cells) {
            c->setOpacity(op);
            row->addChild(c);
        }
        addBar(row, 0.f, 0.f, kW, rate);
        scroll->m_contentLayer->addChild(row);
    }
    finishScroll(scroll);
    root->addChild(scroll);
}

// ---------------------------------------------------------------- tab 1

void buildConsistency(CCNode* root, st::LevelStats const& s) {
    if (s.attempts == 0) return addEmpty(root);

    int withData = 0;
    int totalReached = 0, totalPassed = 0;
    double chain = 1.0;
    for (int i = 0; i < st::kSections; ++i) {
        if (s.secReached[i] > 0) {
            withData++;
            totalReached += s.secReached[i];
            totalPassed += s.secPassed[i];
            chain *= s.sectionRate(i);
        }
    }
    float avg = totalReached > 0 ? static_cast<float>(totalPassed) / totalReached : -1.f;

    root->addChild(mkLabel(
        fmt::format("Average section consistency: {}   |   Sections with data: {}/{}",
                    pctStr(avg), withData, st::kSections),
        4, kH - 8, 0.5f, rateColor(avg)));
    root->addChild(mkLabel(
        fmt::format("Estimated chance of a clean 0-100% run (from section data): {:.2g}%", chain * 100.0),
        4, kH - 21, 0.45f, {190, 190, 190}));

    float xs[5] = {4, 62, 150, 238, 318};
    char const* heads[5] = {"Block", "Consistency", "Last 10 tries", "Cleared/Entered", "Rating"};
    for (int i = 0; i < 5; ++i) {
        root->addChild(mkLabel(heads[i], xs[i], kH - 36, 0.45f, {170, 170, 170}));
    }

    auto blocks = st::blockSamples(s);
    for (int b = 0; b < st::kBlocks; ++b) {
        float y = kH - 49 - b * 13.5f;
        float rate = s.blockRate(b);

        // recent consistency: last 10 times this block was entered
        float recent = -1.f;
        auto const& v = blocks[b];
        if (!v.empty()) {
            size_t n = std::min<size_t>(10, v.size());
            int c = 0;
            for (size_t i = v.size() - n; i < v.size(); ++i) c += v[i] ? 1 : 0;
            recent = static_cast<float>(c) / static_cast<float>(n);
        }

        root->addChild(mkLabel(fmt::format("{}-{}%", b * 10, b * 10 + 10), xs[0], y, 0.5f));
        root->addChild(mkLabel(pctStr(rate), xs[1], y, 0.5f, rateColor(rate)));
        addBar(root, xs[1] + 28, y - 3, 50.f, rate);
        root->addChild(mkLabel(pctStr(recent), xs[2], y, 0.5f, rateColor(recent)));
        root->addChild(mkLabel(fmt::format("{}/{}", s.blockCleared[b], s.blockEntered[b]), xs[3], y, 0.5f));
        root->addChild(mkLabel(ratingOf(rate), xs[4], y, 0.5f, rateColor(rate)));
    }
}

// ---------------------------------------------------------------- tab 2

void buildWeakest(CCNode* root, st::LevelStats const& s) {
    std::vector<int> idx;
    for (int i = 0; i < st::kSections; ++i) {
        if (s.secReached[i] >= 3 && s.secDeaths[i] > 0) idx.push_back(i);
    }
    if (idx.empty()) {
        return addEmpty(root, "Not enough data yet.\nA section needs at least 3 visits and 1 death to be ranked.");
    }
    std::sort(idx.begin(), idx.end(), [&](int a, int b) {
        float ra = s.sectionRate(a), rb = s.sectionRate(b);
        if (std::abs(ra - rb) > 0.0001f) return ra < rb;
        return s.secDeaths[a] > s.secDeaths[b];
    });
    if (idx.size() > 12) idx.resize(12);

    auto samples = st::sectionSamples(s);

    float xs[5] = {4, 30, 130, 260, 340};
    char const* heads[5] = {"#", "Section", "Success", "Deaths / Reached", "Trend"};
    for (int i = 0; i < 5; ++i) {
        root->addChild(mkLabel(heads[i], xs[i], kH - 7, 0.45f, {170, 170, 170}));
    }

    for (size_t r = 0; r < idx.size(); ++r) {
        int i = idx[r];
        float y = kH - 22 - r * 14.f;
        float rate = s.sectionRate(i);
        std::string trendText;
        ccColor3B trendCol;
        trendStyle(st::trendOf(samples[i]), trendText, trendCol);

        root->addChild(mkLabel(std::to_string(r + 1), xs[0], y, 0.5f, {200, 200, 200}));
        root->addChild(mkLabel(rangeStr(i), xs[1], y, 0.5f));
        root->addChild(mkLabel(pctStr(rate), xs[2], y, 0.5f, rateColor(rate)));
        addBar(root, xs[2] + 30, y - 3, 70.f, rate);
        root->addChild(mkLabel(fmt::format("{} / {}", s.secDeaths[i], s.secReached[i]), xs[3], y, 0.5f));
        root->addChild(mkLabel(trendText, xs[4], y, 0.5f, trendCol));
    }
}

// ---------------------------------------------------------------- tab 3

void buildHistory(CCNode* root, st::LevelStats const& s) {
    if (s.history.empty()) return addEmpty(root);

    float avgEnd = 0.f;
    for (auto const& a : s.history) avgEnd += a.end;
    avgEnd /= static_cast<float>(s.history.size());

    float xs[5] = {4, 44, 130, 176, 318};
    char const* heads[5] = {"Attempt", "Start > End", "Best", "Ended at", "Date"};
    for (int i = 0; i < 5; ++i) {
        root->addChild(mkLabel(heads[i], xs[i], kH - 7, 0.45f, {170, 170, 170}));
    }

    auto scroll = makeScroll({kW, kH - 16});
    int n = 0;
    float prevBest = 0.f;
    // history is stored oldest-first; show newest-first (cap the UI at 150 rows)
    for (size_t k = s.history.size(); k-- > 0 && n < 150; ++n) {
        auto const& a = s.history[k];
        bool wasNewBest = a.end > (k > 0 ? s.history[k - 1].best : 0.f) && !a.completed;
        (void)prevBest;

        ccColor3B endCol = {255, 255, 255};
        if (a.completed) endCol = {90, 255, 130};
        else if (wasNewBest) endCol = {255, 215, 60};
        else if (a.end >= avgEnd) endCol = {190, 255, 150};
        else if (a.end < avgEnd * 0.5f) endCol = {255, 130, 130};

        std::string died = a.completed
            ? std::string("Completed!")
            : fmt::format("{}%  (sec {}: {})", floorPct(a.end), a.section + 1, rangeStr(a.section));

        auto row = mkRow(n);
        row->addChild(mkLabel(fmt::format("#{}", a.number), xs[0], 7.5f, 0.5f, {200, 200, 200}));
        row->addChild(mkLabel(fmt::format("{}% > {}%", floorPct(a.start), a.completed ? 100 : floorPct(a.end)),
                              xs[1], 7.5f, 0.5f, endCol));
        row->addChild(mkLabel(fmt::format("{}%", a.completed ? 100 : floorPct(a.best)), xs[2], 7.5f, 0.5f));
        row->addChild(mkLabel(died, xs[3], 7.5f, 0.5f, endCol));
        row->addChild(mkLabel(st::formatTime(a.time), xs[4], 7.5f, 0.5f, {170, 170, 170}));
        scroll->m_contentLayer->addChild(row);
    }
    finishScroll(scroll);
    root->addChild(scroll);
}

// ---------------------------------------------------------------- tab 4

struct Group {
    int n = 0;
    float sumEnd = 0.f;
    float sumGain = 0.f;
    float best = 0.f;
    int clears = 0;
    std::array<int, st::kSections> deathSec{};

    float avgEnd() const { return n ? sumEnd / n : 0.f; }
    float avgGain() const { return n ? sumGain / n : 0.f; }
    int topSpot() const {
        int bi = -1, bv = 0;
        for (int i = 0; i < st::kSections; ++i) {
            if (deathSec[i] > bv) { bv = deathSec[i]; bi = i; }
        }
        return bi;
    }
};

Group makeGroup(std::vector<st::Attempt> const& h, size_t from, size_t to) {
    Group g;
    for (size_t i = from; i < to; ++i) {
        auto const& a = h[i];
        g.n++;
        g.sumEnd += a.end;
        g.sumGain += a.end - a.start;
        g.best = std::max(g.best, a.end);
        if (a.completed) g.clears++;
        else g.deathSec[a.section]++;
    }
    return g;
}

void buildCompare(CCNode* root, st::LevelStats const& s) {
    auto const& h = s.history;
    if (h.empty()) return addEmpty(root);

    size_t N = h.size();
    size_t latestFrom = N > 10 ? N - 10 : 0;
    size_t prevFrom = latestFrom > 10 ? latestFrom - 10 : 0;

    Group latest = makeGroup(h, latestFrom, N);
    Group prev = makeGroup(h, prevFrom, latestFrom);
    Group older = makeGroup(h, 0, prevFrom);

    float xs[7] = {4, 100, 150, 208, 262, 306, 346};
    char const* heads[7] = {"Group", "Tries", "Avg end", "Avg gain", "Best", "Clears", "Top death"};
    for (int i = 0; i < 7; ++i) {
        root->addChild(mkLabel(heads[i], xs[i], kH - 7, 0.45f, {170, 170, 170}));
    }

    auto spot = [](Group const& g) {
        int t = g.topSpot();
        return t < 0 ? std::string("-") : rangeStr(t);
    };

    struct Entry { std::string name; Group const* g; };
    std::vector<Entry> entries = {
        {"Latest attempts", &latest},
        {"Previous 10", &prev},
        {"Earlier", &older},
    };
    float y = kH - 23;
    for (auto const& e : entries) {
        auto const& g = *e.g;
        if (g.n == 0) {
            root->addChild(mkLabel(e.name, xs[0], y, 0.5f, {120, 120, 120}));
            root->addChild(mkLabel("-", xs[1], y, 0.5f, {120, 120, 120}));
        } else {
            root->addChild(mkLabel(e.name, xs[0], y, 0.5f, {220, 220, 220}));
            root->addChild(mkLabel(std::to_string(g.n), xs[1], y, 0.5f));
            root->addChild(mkLabel(fmt::format("{:.1f}%", g.avgEnd()), xs[2], y, 0.5f));
            root->addChild(mkLabel(fmt::format("{:.1f}%", g.avgGain()), xs[3], y, 0.5f));
            root->addChild(mkLabel(fmt::format("{}%", floorPct(g.best)), xs[4], y, 0.5f));
            root->addChild(mkLabel(std::to_string(g.clears), xs[5], y, 0.5f));
            root->addChild(mkLabel(spot(g), xs[6], y, 0.5f));
        }
        y -= 16.f;
    }

    // Verdict lines
    y -= 8.f;
    if (latest.n > 0 && prev.n > 0) {
        float d = latest.avgEnd() - prev.avgEnd();
        ccColor3B col = d > 3.f ? ccColor3B{90, 255, 130} : d < -3.f ? ccColor3B{255, 110, 110} : ccColor3B{255, 230, 90};
        char const* verdict = d > 3.f ? "you are improving" : d < -3.f ? "you are slipping" : "about the same";
        root->addChild(mkLabel(
            fmt::format("Latest {} attempts average {:.1f}% vs {:.1f}% before ({:+.1f}%): {}",
                        latest.n, latest.avgEnd(), prev.avgEnd(), d, verdict),
            4, y, 0.5f, col));
        y -= 15.f;
    } else {
        root->addChild(mkLabel("Play at least 11 attempts to compare latest vs previous.", 4, y, 0.5f, {170, 170, 170}));
        y -= 15.f;
    }

    // Best run
    size_t bestIdx = 0;
    for (size_t i = 0; i < N; ++i) if (h[i].end > h[bestIdx].end) bestIdx = i;
    root->addChild(mkLabel(
        fmt::format("Best run in history: {}% (attempt #{}, {})",
                    h[bestIdx].completed ? 100 : floorPct(h[bestIdx].end), h[bestIdx].number,
                    st::formatTime(h[bestIdx].time)),
        4, y, 0.5f, {255, 215, 60}));
    y -= 15.f;

    // Latest attempt vs overall average
    float overall = 0.f;
    for (auto const& a : h) overall += a.end;
    overall /= static_cast<float>(N);
    auto const& last = h.back();
    float diff = last.end - overall;
    root->addChild(mkLabel(
        fmt::format("Last attempt: {}% ({:+.1f}% vs your average of {:.1f}%)",
                    last.completed ? 100 : floorPct(last.end), diff, overall),
        4, y, 0.5f, diff >= 0 ? ccColor3B{170, 255, 130} : ccColor3B{255, 160, 140}));
    y -= 15.f;

    // Death hotspot shift
    int a = latest.topSpot(), b = prev.n > 0 ? prev.topSpot() : (older.n > 0 ? older.topSpot() : -1);
    if (a >= 0 && b >= 0) {
        std::string msg = a == b
            ? fmt::format("Your most common death spot is still {}", rangeStr(a))
            : fmt::format("Most common death spot moved from {} to {}", rangeStr(b), rangeStr(a));
        root->addChild(mkLabel(msg, 4, y, 0.5f, {200, 200, 255}));
    }
}

} // namespace

// ------------------------------------------------------------ StatsPopup

StatsPopup* StatsPopup::create(GJGameLevel* level) {
    auto ret = new StatsPopup();
    if (ret->init(level)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool StatsPopup::init(GJGameLevel* level) {
    if (!Popup::init(kPopupW, kPopupH)) return false;

    auto name = st::nameOf(level);
    m_stats = st::Tracker::get().snapshot(st::keyFor(level), name);

    std::string shown = name.size() > 28 ? name.substr(0, 27) + "..." : name;
    this->setTitle(fmt::format("Skill Tracker: {}", shown));

    m_summary = mkLabel("", kPopupW / 2, kPopupH - 38, 0.55f, {255, 255, 255}, {0.5f, 0.5f});
    m_mainLayer->addChild(m_summary);
    this->updateSummary();

    for (int i = 0; i < 5; ++i) {
        auto spr = ButtonSprite::create(kTabNames[i], 78, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.45f);
        m_tabSprites[i] = spr;
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(StatsPopup::onTab));
        btn->setTag(i);
        m_buttonMenu->addChildAtPosition(btn, Anchor::BottomLeft, ccp(kPopupW / 2 + (i - 2) * 82.f, kPopupH - 58.f));
    }

    auto resetSpr = ButtonSprite::create("Reset Stats", 90, true, "bigFont.fnt", "GJ_button_06.png", 20.f, 0.45f);
    auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(StatsPopup::onReset));
    m_buttonMenu->addChildAtPosition(resetBtn, Anchor::BottomLeft, ccp(kPopupW - 60.f, 16.f));

    this->showTab(0);
    return true;
}

void StatsPopup::updateSummary() {
    if (!m_summary) return;
    m_summary->setString(fmt::format(
        "Attempts: {}    Deaths: {}    Clears: {}    Best: {}%",
        m_stats.attempts, m_stats.totalDeaths, m_stats.completions, floorPct(m_stats.best)).c_str());
}

void StatsPopup::onTab(CCObject* sender) {
    this->showTab(static_cast<CCNode*>(sender)->getTag());
}

void StatsPopup::showTab(int tab) {
    m_tab = tab;
    for (int i = 0; i < 5; ++i) {
        if (m_tabSprites[i]) {
            m_tabSprites[i]->updateBGImage(i == tab ? "GJ_button_01.png" : "GJ_button_04.png");
        }
    }

    if (m_content) m_content->removeFromParent();
    m_content = CCNode::create();
    m_content->setContentSize({kW, kH});
    m_content->setPosition({20.f, 32.f});
    m_mainLayer->addChild(m_content);

    switch (tab) {
        case 0: buildSections(m_content, m_stats); break;
        case 1: buildConsistency(m_content, m_stats); break;
        case 2: buildWeakest(m_content, m_stats); break;
        case 3: buildHistory(m_content, m_stats); break;
        default: buildCompare(m_content, m_stats); break;
    }
}

void StatsPopup::onReset(CCObject*) {
    createQuickPopup(
        "Reset Stats",
        "Delete <cr>all</c> tracked stats and attempt history for this level?\nThis cannot be undone.",
        "Cancel", "Reset",
        [this](FLAlertLayer*, bool confirmed) {
            if (!confirmed) return;
            st::Tracker::get().reset(m_stats.key, m_stats.name);
            m_stats = st::Tracker::get().snapshot(m_stats.key, m_stats.name);
            this->updateSummary();
            this->showTab(m_tab);
        }
    );
}
