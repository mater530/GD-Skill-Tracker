#pragma once

#include <Geode/Geode.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace st {

// The level is always split into percentage-based sections, so level length
// (in blocks, seconds or objects) never matters. 50 sections = 2% each.
constexpr int kSections = 50;
constexpr int kSectionsPerBlock = 5;                       // 5 sections = 10%
constexpr int kBlocks = kSections / kSectionsPerBlock;     // 10 blocks of 10%
constexpr float kSectionWidth = 100.f / kSections;

struct Attempt {
    int number = 0;
    float start = 0.f;       // percent the attempt started at
    float end = 0.f;         // percent the attempt ended at (100 if completed)
    float best = 0.f;        // personal best (for this level) right after the attempt
    int section = 0;         // section index (0-49) the attempt ended in
    bool completed = false;
    int64_t time = 0;        // unix timestamp
};

enum class Trend { Unknown, Improving, Steady, Worsening };

struct LevelStats {
    std::string key;
    std::string name;

    int attempts = 0;
    int totalDeaths = 0;
    int completions = 0;
    float best = 0.f;
    int64_t firstPlayed = 0;
    int64_t lastPlayed = 0;

    // Per-section counters (index 0 = 0-2%, index 49 = 98-100%)
    std::array<int, kSections> secDeaths{};
    std::array<int, kSections> secReached{};
    std::array<int, kSections> secPassed{};

    // Per-10%-block counters used by the consistency tracker
    std::array<int, kBlocks> blockEntered{};
    std::array<int, kBlocks> blockCleared{};

    std::vector<Attempt> history;

    void record(float start, float end, bool completed, size_t historyLimit);

    // -1 if the section was never reached
    float sectionRate(int section) const;
    float blockRate(int block) const;
};

int sectionOf(float percent);
std::string formatTime(int64_t t);

// Level identification
bool isSupported(GJGameLevel* level);
std::string keyFor(GJGameLevel* level);
std::string nameOf(GJGameLevel* level);

// Persistence (one text file per level in the mod's save directory)
LevelStats loadStats(std::string const& key, std::string const& name);
bool saveStats(LevelStats const& stats);

// Analysis helpers (computed from the attempt history, oldest first)
// true = the section/block was passed, false = the attempt died in it.
std::array<std::vector<bool>, kSections> sectionSamples(LevelStats const& s);
std::array<std::vector<bool>, kBlocks> blockSamples(LevelStats const& s);
Trend trendOf(std::vector<bool> const& samples);

// Live tracker driven by the PlayLayer hooks
class Tracker {
public:
    static Tracker& get();

    void beginLevel(GJGameLevel* level);
    void beginAttempt(float percent, bool practice);
    void endAttempt(float percent, bool completed);
    void endLevel();

    LevelStats snapshot(std::string const& key, std::string const& name);
    void reset(std::string const& key, std::string const& name);

private:
    bool m_active = false;
    bool m_open = false;
    bool m_practice = false;
    float m_start = 0.f;
    int m_unsaved = 0;
    LevelStats m_stats;
};

} // namespace st
