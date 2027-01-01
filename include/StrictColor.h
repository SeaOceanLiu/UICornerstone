#pragma once
#include <cmath>
#include <cstdio>
#include <string>
#include <nlohmann/json.hpp>
#include "SColor.h"

// CR20261230001/30003：严格颜色解析辅助（布局 JSON 颜色键共享）
namespace StrictColor {

inline int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// 支持 #RGB（逐位双写）/ #RRGGBB / #RRGGBBAA；明确拒绝 4 位 #RGBA 及其它长度
inline bool parseString(const std::string& s, SColor& out) {
    if (s.size() < 4 || s[0] != '#') return false;
    const char* h = s.c_str() + 1;
    const size_t n = s.size() - 1;
    if (n == 3) {
        int r = hexNibble(h[0]), g = hexNibble(h[1]), b = hexNibble(h[2]);
        if (r < 0 || g < 0 || b < 0) return false;
        out = SColor(r * 17, g * 17, b * 17, 255);
        return true;
    }
    if (n == 6 || n == 8) {
        for (size_t i = 0; i < n; ++i)
            if (hexNibble(h[i]) < 0) return false;
        auto pair = [&](size_t i) { return hexNibble(h[i]) * 16 + hexNibble(h[i + 1]); };
        int a = (n == 8) ? pair(6) : 255;
        out = SColor(pair(0), pair(2), pair(4), a);
        return true;
    }
    return false;
}

inline bool component(const nlohmann::json& v, const char* key, int& out) {
    if (!v.contains(key)) return false;
    const auto& x = v[key];
    if (!(x.is_number_integer() || x.is_number_unsigned())) return false;
    if (x.is_number_unsigned()) {
        const unsigned long long u = x.get<unsigned long long>();
        if (u > 255ull) return false;
        out = static_cast<int>(u);
        return true;
    }
    const long long n = x.get<long long>();
    if (n < 0 || n > 255) return false;
    out = static_cast<int>(n);
    return true;
}

// 支持 "#RGB" / "#RRGGBB" / "#RRGGBBAA" 或 {"r","g","b","a"}（r/g/b 必填整数 0..255，a 可缺省 255）
inline bool parseJson(const nlohmann::json& v, SColor& out) {
    if (v.is_string()) return parseString(v.get<std::string>(), out);
    if (!v.is_object()) return false;
    int r = 0, g = 0, b = 0, a = 255;
    if (!component(v, "r", r) || !component(v, "g", g) || !component(v, "b", b)) return false;
    if (v.contains("a") && !component(v, "a", a)) return false;
    out = SColor(r, g, b, a);
    return true;
}

inline std::string toHex(const SColor& c) {
    char b[16];
    snprintf(b, sizeof(b), "#%02X%02X%02X%02X",
             (int)(c.red() * 255.0f + 0.5f), (int)(c.green() * 255.0f + 0.5f),
             (int)(c.blue() * 255.0f + 0.5f), (int)(c.alpha() * 255.0f + 0.5f));
    return std::string(b);
}

} // namespace StrictColor
