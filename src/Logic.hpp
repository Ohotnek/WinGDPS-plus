#pragma once
// Pure logic of WinGDPS custom difficulties. No Geode includes on purpose,
// so it can be tested on a normal computer (tests/logic_test.cpp).
//
// How the server data looks to the stock game (no custom icons in the game):
//   a custom difficulty is shown as the NEAREST LOWER stock face
//   (Medium 5* looks like Normal, Insane 9* like Insane, ...).
//   Challenge = N/A face + 3 / 9 / 15 stars.
//   Memory = the face of the base difficulty, but with base+2 stars.
#include <optional>
#include <string>
#include <string_view>

namespace wdps {

enum class Kind { Base, Memory, Challenge };

// the face the STOCK game draws for the level
enum class Stock {
    NA, Auto, Easy, Normal, Hard, Harder, Insane,
    DEasy, DMedium, DHard, DInsane, DExtreme
};

struct Resolved {
    Kind kind = Kind::Base;
    int base = 0;        // 1..20 difficulty (for Challenge: 3, 9 or 15)
    int stars = 0;       // stars as the server reports them
    std::string name;    // human readable name (for logs)
};

inline const char* baseName(int base) {
    static const char* names[21] = {
        "", "Auto", "Free", "Easy", "Normal", "Medium", "Hard", "Badly", "Harder",
        "Insane", "Extreme", "Easy Demon", "Normal Demon", "Medium Demon",
        "Hard Demon", "Harder Demon", "Insane Demon", "Extreme Demon",
        "Horrible Demon", "Evil Demon", "Ultimate Demon"
    };
    return (base >= 0 && base <= 20) ? names[base] : "";
}

// Stock face of a level.
//   avg - GJGameLevel::getAverageDifficulty(): 0 N/A, 1 Easy, 2 Normal, 3 Hard, 4 Harder, 5 Insane
//   demonDiff - GJGameLevel::m_demonDifficulty (3 easy, 4 medium, 0/other hard, 5 insane, 6 extreme)
inline Stock stockFace(bool autoLevel, bool demon, int demonDiff, int avg) {
    if (demon) {
        switch (demonDiff) {
            case 3: return Stock::DEasy;
            case 4: return Stock::DMedium;
            case 5: return Stock::DInsane;
            case 6: return Stock::DExtreme;
            default: return Stock::DHard;
        }
    }
    if (autoLevel) return Stock::Auto;
    switch (avg) {
        case 1: return Stock::Easy;
        case 2: return Stock::Normal;
        case 3: return Stock::Hard;
        case 4: return Stock::Harder;
        case 5: return Stock::Insane;
        default: return Stock::NA;
    }
}

// Which stock faces the custom difficulty `base` (1..20) can look like.
// Returns the primary one in `first`, an alternative (or the same) in `second`.
inline void stockFor(int base, Stock& first, Stock& second) {
    switch (base) {
        case 1:  first = second = Stock::Auto; return;
        case 2:  first = Stock::Easy; second = Stock::Auto; return;   // Free: below Easy
        case 3:  first = second = Stock::Easy; return;
        case 4:  first = second = Stock::Normal; return;
        case 5:  first = second = Stock::Normal; return;
        case 6:  first = second = Stock::Hard; return;
        case 7:  first = second = Stock::Hard; return;
        case 8:  first = second = Stock::Harder; return;
        case 9:  first = second = Stock::Insane; return;
        case 10: first = second = Stock::Insane; return;
        case 11: first = second = Stock::DEasy; return;
        case 12: first = second = Stock::DEasy; return;
        case 13: first = second = Stock::DMedium; return;
        case 14: first = second = Stock::DHard; return;
        case 15: first = second = Stock::DHard; return;
        case 16: first = second = Stock::DInsane; return;
        default: first = second = Stock::DExtreme; return;            // 17..20
    }
}

inline bool stockMatches(int base, Stock face) {
    Stock a, b;
    stockFor(base, a, b);
    return face == a || face == b;
}

inline bool contains(std::string_view hay, std::string_view needle) {
    return hay.find(needle) != std::string_view::npos;
}

// Optional hint: Memory is marked in the level NAME: "memory", "мемори" (any case), "[M]" or "(M)".
inline bool hasMemoryTag(std::string_view name) {
    std::string low;
    low.reserve(name.size());
    for (unsigned char c : name)
        low.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : static_cast<char>(c));
    if (contains(low, "memory") || contains(low, "[m]") || contains(low, "(m)")) return true;
    // Cyrillic: lower, Title and UPPER case written out in UTF-8
    return contains(name, "\xD0\xBC\xD0\xB5\xD0\xBC\xD0\xBE\xD1\x80\xD0\xB8")      // мемори
        || contains(name, "\xD0\x9C\xD0\xB5\xD0\xBC\xD0\xBE\xD1\x80\xD0\xB8")      // Мемори
        || contains(name, "\xD0\x9C\xD0\x95\xD0\x9C\xD0\x9E\xD0\xA0\xD0\x98");     // МЕМОРИ
}

inline Resolved make(Kind kind, int base, int stars) {
    Resolved r;
    r.kind = kind;
    r.base = base;
    r.stars = stars;
    if (kind == Kind::Challenge)
        r.name = base == 3 ? "Easy Challenge" : base == 9 ? "Hard Challenge" : "Extreme Challenge";
    else
        r.name = std::string(kind == Kind::Memory ? "Memory " : "") + baseName(base);
    return r;
}

// stars        - level star count from the server (0 = not rated)
// face         - what the stock game draws for this level
// nameHint     - level name, used only when memoryByName is on
inline std::optional<Resolved> resolve(int stars, Stock face, std::string_view levelName, bool memoryByName) {
    if (stars < 1 || stars > 22) return std::nullopt;

    // Challenge: N/A face + 3 / 9 / 15 stars
    if (face == Stock::NA && (stars == 3 || stars == 9 || stars == 15))
        return make(Kind::Challenge, stars, stars);

    // name hint: forces Memory whenever the numbers allow it
    if (memoryByName && hasMemoryTag(levelName) && stars - 2 >= 2 && stars - 2 <= 20)
        return make(Kind::Memory, stars - 2, stars);

    // the face already agrees with the plain difficulty of these stars -> plain
    if (stars <= 20 && stockMatches(stars, face))
        return make(Kind::Base, stars, stars);

    // the face agrees with "stars - 2" -> Memory of that difficulty
    const int mb = stars - 2;
    if (mb >= 2 && mb <= 20 && stockMatches(mb, face))
        return make(Kind::Memory, mb, stars);

    // nothing fits: trust the stars
    if (stars > 20) return std::nullopt;
    return make(Kind::Base, stars, stars);
}

// Rate panel preview: plain difficulty by stars (1..20)
inline std::optional<Resolved> plainStars(int stars) {
    if (stars < 1 || stars > 20) return std::nullopt;
    return make(Kind::Base, stars, stars);
}

// ---- filter -------------------------------------------------------------
struct FilterState {
    bool base[21] = {};      // 1..20
    bool chal[3] = {};       // Easy / Hard / Extreme challenge
    int memory = 0;          // 0 = plain and Memory, 1 = hide Memory, 2 = only Memory
    bool any() const {
        for (int i = 1; i <= 20; ++i) if (base[i]) return true;
        for (bool c : chal) if (c) return true;
        return memory == 2;
    }
};

inline int chalIndex(int base) { return base == 3 ? 0 : base == 9 ? 1 : 2; }

// does a level (already resolved) pass the filter?
inline bool passes(FilterState const& f, std::optional<Resolved> const& r) {
    if (!f.any()) return true;
    if (!r) return false;
    if (r->kind == Kind::Challenge) {
        if (f.memory == 2) return false;
        bool anyChal = f.chal[0] || f.chal[1] || f.chal[2];
        bool anyBase = false;
        for (int i = 1; i <= 20; ++i) anyBase = anyBase || f.base[i];
        if (!anyChal && anyBase) return false;           // difficulties chosen, no challenges
        return !anyChal || f.chal[chalIndex(r->base)];
    }
    const bool isMem = r->kind == Kind::Memory;
    if (f.memory == 1 && isMem) return false;
    if (f.memory == 2 && !isMem) return false;
    bool anyBase = false;
    for (int i = 1; i <= 20; ++i) anyBase = anyBase || f.base[i];
    bool anyChal = f.chal[0] || f.chal[1] || f.chal[2];
    if (!anyBase) return !anyChal;                       // only memory / nothing chosen from bases
    return f.base[r->base];
}

// stock "difficulty" request string for the selected faces ("-1" N/A, "-3" auto, "1".."5", "-2" demon)
inline std::string serverDifficulty(FilterState const& f, bool& hasDemon, int& singleDemon) {
    bool seen[12] = {};
    auto add = [&](Stock s) { seen[static_cast<int>(s)] = true; };
    for (int b = 1; b <= 20; ++b) {
        if (!f.base[b]) continue;
        Stock a, c;
        stockFor(b, a, c);
        add(a);
        add(c);                                           // memory shares the face of its base
    }
    for (int i = 0; i < 3; ++i) if (f.chal[i]) add(Stock::NA);
    hasDemon = false;
    singleDemon = -1;
    int demons = 0;
    static const Stock ds[5] = {Stock::DEasy, Stock::DMedium, Stock::DHard, Stock::DInsane, Stock::DExtreme};
    static const int dcode[5] = {3, 4, 0, 5, 6};
    for (int i = 0; i < 5; ++i)
        if (seen[static_cast<int>(ds[i])]) { ++demons; singleDemon = dcode[i]; hasDemon = true; }
    if (demons != 1) singleDemon = -1;
    std::string out;
    auto push = [&](const char* s) { if (!out.empty()) out += ","; out += s; };
    if (seen[static_cast<int>(Stock::NA)]) push("-1");
    if (seen[static_cast<int>(Stock::Auto)]) push("-3");
    if (seen[static_cast<int>(Stock::Easy)]) push("1");
    if (seen[static_cast<int>(Stock::Normal)]) push("2");
    if (seen[static_cast<int>(Stock::Hard)]) push("3");
    if (seen[static_cast<int>(Stock::Harder)]) push("4");
    if (seen[static_cast<int>(Stock::Insane)]) push("5");
    if (hasDemon) push("-2");
    return out;
}

} // namespace wdps
