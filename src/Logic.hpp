#pragma once
// Pure logic of WinGDPS custom difficulties. No Geode includes on purpose,
// so it can be tested on a normal computer (tests/logic_test.cpp).
#include <optional>
#include <string>
#include <string_view>

namespace wdps {

enum class Kind { Base, Memory, Challenge };

struct Resolved {
    Kind kind = Kind::Base;
    int base = 0;        // 1..20 difficulty by stars (for Challenge: 3, 9 or 15)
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

inline bool contains(std::string_view hay, std::string_view needle) {
    return hay.find(needle) != std::string_view::npos;
}

// Memory is marked in the level NAME: "memory", "мемори" (any case), "[M]" or "(M)".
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

// stars        - level star count from the server (0 = not rated)
// isNA         - the level has the N/A face (average difficulty 0)
// memoryByName - detect Memory by the level name
inline std::optional<Resolved> resolve(int stars, bool isNA, std::string_view levelName, bool memoryByName) {
    if (stars < 1 || stars > 22) return std::nullopt;

    // Challenge: N/A face + 3 / 9 / 15 stars
    if (isNA && (stars == 3 || stars == 9 || stars == 15)) {
        Resolved r;
        r.kind = Kind::Challenge;
        r.base = stars;
        r.stars = stars;
        r.name = stars == 3 ? "Easy Challenge" : stars == 9 ? "Hard Challenge" : "Extreme Challenge";
        return r;
    }

    const bool mem = memoryByName && hasMemoryTag(levelName);
    const int base = mem ? stars - 2 : stars;     // Memory adds +2 stars
    if (base < 1 || base > 20) {
        if (stars > 20) return std::nullopt;       // no icon above 20 stars
        Resolved r;                                // Memory with a too low base: draw as plain
        r.kind = Kind::Base;
        r.base = stars;
        r.stars = stars;
        r.name = baseName(stars);
        return r;
    }
    Resolved r;
    r.kind = mem && base >= 2 ? Kind::Memory : Kind::Base;
    r.base = base;
    r.stars = stars;
    r.name = std::string(r.kind == Kind::Memory ? "Memory " : "") + baseName(base);
    return r;
}

} // namespace wdps
