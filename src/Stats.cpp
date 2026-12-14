#include "Stats.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

using namespace geode::prelude;

namespace st {

// ---------------------------------------------------------------- helpers

int sectionOf(float percent) {
    int i = static_cast<int>(std::floor(percent / kSectionWidth));
    return std::clamp(i, 0, kSections - 1);
}

std::string formatTime(int64_t t) {
    if (t <= 0) return "-";
    std::time_t tt = static_cast<std::time_t>(t);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &tt);
#else
    localtime_r(&tt, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%m/%d %H:%M", &tmv);
    return buf;
}

// ------------------------------------------------------------ LevelStats

void LevelStats::record(float start, float end, bool completed, size_t historyLimit) {
    start = std::clamp(start, 0.f, 100.f);
    end = std::clamp(end, 0.f, 100.f);
    if (completed) end = 100.f;

    int endSec = completed ? kSections - 1 : sectionOf(end);
    int startSec = std::min(sectionOf(start), endSec);

    // Every section from where the attempt began up to where it ended was
    // reached. Every one of them except the death section was passed.
    for (int i = startSec; i <= endSec; ++i) {
        secReached[i]++;
        if (completed || i < endSec) secPassed[i]++;
    }
    if (!completed) {
        secDeaths[endSec]++;
        totalDeaths++;
    }

    int endBlock = endSec / kSectionsPerBlock;
    for (int b = startSec / kSectionsPerBlock; b <= endBlock; ++b) {
        blockEntered[b]++;
        if (completed || b < endBlock) blockCleared[b]++;
    }

    attempts++;
    if (completed) completions++;
    best = std::max(best, end);

    int64_t now = static_cast<int64_t>(std::time(nullptr));
    if (firstPlayed == 0) firstPlayed = now;
    lastPlayed = now;

    Attempt a;
    a.number = attempts;
    a.start = start;
    a.end = end;
    a.best = best;
    a.section = endSec;
    a.completed = completed;
    a.time = now;
    history.push_back(a);

    if (historyLimit > 0 && history.size() > historyLimit) {
        history.erase(history.begin(), history.begin() + (history.size() - historyLimit));
    }
}

float LevelStats::sectionRate(int i) const {
    if (secReached[i] <= 0) return -1.f;
    return static_cast<float>(secPassed[i]) / static_cast<float>(secReached[i]);
}

float LevelStats::blockRate(int b) const {
    if (blockEntered[b] <= 0) return -1.f;
    return static_cast<float>(blockCleared[b]) / static_cast<float>(blockEntered[b]);
}

// ------------------------------------------------------ level identity

bool isSupported(GJGameLevel* level) {
    // Platformer levels have no meaningful "percent", so they are skipped.
    return level && !level->isPlatformer();
}

std::string nameOf(GJGameLevel* level) {
    if (!level) return "Unknown";
    std::string n = std::string(level->m_levelName);
    return n.empty() ? "Unnamed" : n;
}

std::string keyFor(GJGameLevel* level) {
    int id = level->m_levelID.value();
    if (id > 0) return fmt::format("online_{}", id);

    // Local / unuploaded levels have no ID, so fall back to the name.
    std::string n = nameOf(level);
    for (auto& c : n) {
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    }
    if (n.size() > 40) n.resize(40);
    return "local_" + n;
}

// ----------------------------------------------------------- persistence

static std::filesystem::path pathFor(std::string const& key) {
    auto dir = Mod::get()->getSaveDir() / "levels";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir / (key + ".txt");
}

bool saveStats(LevelStats const& s) {
    std::ofstream f(pathFor(s.key), std::ios::trunc);
    if (!f) return false;

    f << std::setprecision(5);
    f << "v1\n";
    f << "key " << s.key << "\n";

    std::string cleanName = s.name;
    for (auto& c : cleanName) if (c == '\n' || c == '\r') c = ' ';
    f << "name " << cleanName << "\n";

    f << "a " << s.attempts << ' ' << s.totalDeaths << ' ' << s.completions << ' '
      << s.best << ' ' << s.firstPlayed << ' ' << s.lastPlayed << "\n";

    auto writeArr = [&](char const* tag, auto const& arr) {
        f << tag;
        for (auto v : arr) f << ' ' << v;
        f << '\n';
    };
    writeArr("sd", s.secDeaths);
    writeArr("sr", s.secReached);
    writeArr("sp", s.secPassed);
    writeArr("be", s.blockEntered);
    writeArr("bc", s.blockCleared);

    for (auto const& h : s.history) {
        f << "h " << h.number << ' ' << h.start << ' ' << h.end << ' ' << h.best << ' '
          << h.section << ' ' << (h.completed ? 1 : 0) << ' ' << h.time << '\n';
    }
    return static_cast<bool>(f);
}

LevelStats loadStats(std::string const& key, std::string const& name) {
    LevelStats s;
    s.key = key;
    s.name = name;

    std::ifstream f(pathFor(key));
    if (!f) return s;

    std::string line;
    while (std::getline(f, line)) {
        std::istringstream ss(line);
        std::string tag;
        ss >> tag;

        if (tag == "name") {
            auto p = line.find(' ');
            if (s.name.empty() && p != std::string::npos && p + 1 < line.size()) {
                s.name = line.substr(p + 1);
            }
        } else if (tag == "a") {
            ss >> s.attempts >> s.totalDeaths >> s.completions >> s.best
               >> s.firstPlayed >> s.lastPlayed;
        } else if (tag == "sd") {
            for (auto& v : s.secDeaths) ss >> v;
        } else if (tag == "sr") {
            for (auto& v : s.secReached) ss >> v;
        } else if (tag == "sp") {
            for (auto& v : s.secPassed) ss >> v;
        } else if (tag == "be") {
            for (auto& v : s.blockEntered) ss >> v;
        } else if (tag == "bc") {
            for (auto& v : s.blockCleared) ss >> v;
        } else if (tag == "h") {
            Attempt a;
            int completed = 0;
            ss >> a.number >> a.start >> a.end >> a.best >> a.section >> completed >> a.time;
            a.completed = completed != 0;
            if (ss || ss.eof()) s.history.push_back(a);
        }
    }
    return s;
}

// -------------------------------------------------------------- analysis

std::array<std::vector<bool>, kSections> sectionSamples(LevelStats const& s) {
    std::array<std::vector<bool>, kSections> out;
    for (auto const& a : s.history) {
        int endSec = a.completed ? kSections - 1 : sectionOf(a.end);
        int startSec = std::min(sectionOf(a.start), endSec);
        for (int i = startSec; i <= endSec; ++i) {
            out[i].push_back(a.completed || i < endSec);
        }
    }
    return out;
}

std::array<std::vector<bool>, kBlocks> blockSamples(LevelStats const& s) {
    std::array<std::vector<bool>, kBlocks> out;
    for (auto const& a : s.history) {
        int endSec = a.completed ? kSections - 1 : sectionOf(a.end);
        int startSec = std::min(sectionOf(a.start), endSec);
        int endBlock = endSec / kSectionsPerBlock;
        for (int b = startSec / kSectionsPerBlock; b <= endBlock; ++b) {
            out[b].push_back(a.completed || b < endBlock);
        }
    }
    return out;
}

Trend trendOf(std::vector<bool> const& v) {
    size_t n = v.size();
    if (n < 8) return Trend::Unknown;

    // Compare the success rate of the most recent window against the window before it.
    size_t k = std::min<size_t>(20, n / 2);
    auto rate = [&](size_t from, size_t to) {
        int c = 0;
        for (size_t i = from; i < to; ++i) c += v[i] ? 1 : 0;
        return static_cast<float>(c) / static_cast<float>(to - from);
    };
    float recent = rate(n - k, n);
    float older = rate(n - 2 * k, n - k);
    float d = recent - older;
    if (d > 0.10f) return Trend::Improving;
    if (d < -0.10f) return Trend::Worsening;
    return Trend::Steady;
}

// --------------------------------------------------------------- Tracker

Tracker& Tracker::get() {
    static Tracker instance;
    return instance;
}

void Tracker::beginLevel(GJGameLevel* level) {
    if (!isSupported(level)) {
        m_active = false;
        m_open = false;
        return;
    }
    auto key = keyFor(level);
    if (m_active && m_stats.key == key) return; // same level, e.g. restart

    if (m_active) saveStats(m_stats);
    m_stats = loadStats(key, nameOf(level));
    m_active = true;
    m_open = false;
    m_unsaved = 0;
}

void Tracker::beginAttempt(float percent, bool practice) {
    if (!m_active) return;
    // If an attempt was still open the player restarted manually. That is
    // neither a death nor a pass, so it is simply discarded.
    m_open = true;
    m_start = percent;
    m_practice = practice;
}

void Tracker::endAttempt(float percent, bool completed) {
    if (!m_active || !m_open) return;
    m_open = false;

    auto mod = Mod::get();
    if (m_practice && !mod->getSettingValue<bool>("track-practice")) return;

    size_t limit = static_cast<size_t>(std::max<int64_t>(50, mod->getSettingValue<int64_t>("history-limit")));
    m_stats.record(m_start, percent, completed, limit);

    // Save regularly so a crash never loses much, and always on completion/exit.
    if (completed || ++m_unsaved >= 5) {
        saveStats(m_stats);
        m_unsaved = 0;
    }
}

void Tracker::endLevel() {
    if (m_active) saveStats(m_stats);
    m_active = false;
    m_open = false;
    m_unsaved = 0;
}

LevelStats Tracker::snapshot(std::string const& key, std::string const& name) {
    if (m_active && m_stats.key == key) return m_stats;
    return loadStats(key, name);
}

void Tracker::reset(std::string const& key, std::string const& name) {
    LevelStats fresh;
    fresh.key = key;
    fresh.name = name;
    if (m_active && m_stats.key == key) m_stats = fresh;
    saveStats(fresh);
}

} // namespace st
