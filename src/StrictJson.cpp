#include "StrictJson.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>

namespace ui_strict_json {
namespace {

bool readStringToken(const std::string& s, std::size_t& i, std::string& out) {
    if (i >= s.size() || s[i] != '"') return false;
    const std::size_t start = i++;
    bool esc = false;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (esc) {
            esc = false;
            ++i;
            continue;
        }
        if (c == '\\') {
            esc = true;
            ++i;
            continue;
        }
        if (c == '"') {
            ++i;
            out.assign(s, start, i - start);
            return true;
        }
        ++i;
    }
    return false;
}

void skipWs(const std::string& s, std::size_t& i) {
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') ++i;
        else break;
    }
}

bool decodeKey(const std::string& raw, std::string& key) {
    try {
        nlohmann::json v = nlohmann::json::parse(raw);
        if (!v.is_string()) return false;
        key = v.get<std::string>();
        return true;
    } catch (...) {
        return false;
    }
}

bool scanValue(const std::string& s, std::size_t& i, int depth, int maxDepth,
               Error& err) {
    skipWs(s, i);
    if (i >= s.size()) {
        err.kind = ErrorKind::Syntax;
        err.offset = i; err.hasOffset = true;
        err.message = "unexpected end of JSON";
        return false;
    }
    const char c = s[i];
    if (c == '{') {
        if (depth > maxDepth) {
            err.kind = ErrorKind::TooDeep;
            err.offset = i; err.hasOffset = true;
            err.message = "JSON nesting depth exceeds limit";
            return false;
        }
        ++i;
        std::set<std::string> keys;
        skipWs(s, i);
        if (i < s.size() && s[i] == '}') { ++i; return true; }
        while (i < s.size()) {
            skipWs(s, i);
            std::string raw;
            if (!readStringToken(s, i, raw)) {
                err.kind = ErrorKind::Syntax;
                err.offset = i; err.hasOffset = true;
                err.message = "expected object key string";
                return false;
            }
            std::string key;
            if (!decodeKey(raw, key)) {
                err.kind = ErrorKind::Syntax;
                err.offset = i; err.hasOffset = true;
                err.message = "invalid object key string";
                return false;
            }
            if (!keys.insert(key).second) {
                err.kind = ErrorKind::DuplicateKey;
                err.offset = i; err.hasOffset = true;
                err.key = key;
                err.message = "duplicate JSON object key: " + key;
                return false;
            }
            skipWs(s, i);
            if (i >= s.size() || s[i] != ':') {
                err.kind = ErrorKind::Syntax;
                err.offset = i; err.hasOffset = true;
                err.message = "expected ':' after object key";
                return false;
            }
            ++i;
            if (!scanValue(s, i, depth + 1, maxDepth, err)) return false;
            skipWs(s, i);
            if (i < s.size() && s[i] == ',') { ++i; continue; }
            if (i < s.size() && s[i] == '}') { ++i; return true; }
            err.kind = ErrorKind::Syntax;
            err.offset = i; err.hasOffset = true;
            err.message = "expected ',' or '}' in object";
            return false;
        }
        err.kind = ErrorKind::Syntax;
        err.offset = i; err.hasOffset = true;
        err.message = "unterminated object";
        return false;
    }
    if (c == '[') {
        if (depth > maxDepth) {
            err.kind = ErrorKind::TooDeep;
            err.offset = i; err.hasOffset = true;
            err.message = "JSON nesting depth exceeds limit";
            return false;
        }
        ++i;
        skipWs(s, i);
        if (i < s.size() && s[i] == ']') { ++i; return true; }
        while (i < s.size()) {
            if (!scanValue(s, i, depth + 1, maxDepth, err)) return false;
            skipWs(s, i);
            if (i < s.size() && s[i] == ',') { ++i; continue; }
            if (i < s.size() && s[i] == ']') { ++i; return true; }
            err.kind = ErrorKind::Syntax;
            err.offset = i; err.hasOffset = true;
            err.message = "expected ',' or ']' in array";
            return false;
        }
        err.kind = ErrorKind::Syntax;
        err.offset = i; err.hasOffset = true;
        err.message = "unterminated array";
        return false;
    }
    if (c == '"') {
        std::string raw;
        if (!readStringToken(s, i, raw)) {
            err.kind = ErrorKind::Syntax;
            err.offset = i; err.hasOffset = true;
            err.message = "unterminated string";
            return false;
        }
        return true;
    }
    // true/false/null/number：语法已由 nlohmann 验证；跳过 token。
    const std::size_t start = i;
    while (i < s.size()) {
        const unsigned char ch = static_cast<unsigned char>(s[i]);
        if (ch == ',' || ch == '}' || ch == ']' || ch == ' ' || ch == '\t' ||
            ch == '\n' || ch == '\r')
            break;
        ++i;
    }
    if (i == start) {
        err.kind = ErrorKind::Syntax;
        err.offset = i; err.hasOffset = true;
        err.message = "unexpected token";
        return false;
    }
    return true;
}

bool checkDecodedStrings(const nlohmann::json& j, std::string& bad) {
    if (j.is_string()) {
        const std::string& s = j.get_ref<const std::string&>();
        if (!isValidUtf8(s)) {
            bad = s;
            return false;
        }
        return true;
    }
    if (j.is_array()) {
        for (const auto& e : j)
            if (!checkDecodedStrings(e, bad)) return false;
        return true;
    }
    if (j.is_object()) {
        for (auto it = j.begin(); it != j.end(); ++it) {
            if (!isValidUtf8(it.key())) {
                bad = it.key();
                return false;
            }
            if (!checkDecodedStrings(it.value(), bad)) return false;
        }
        return true;
    }
    return true;
}

} // namespace

bool isValidUtf8(const std::string& s) {
    std::size_t i = 0;
    const std::size_t n = s.size();
    while (i < n) {
        const unsigned char b = static_cast<unsigned char>(s[i]);
        if (b < 0x80u) { ++i; continue; }
        int len = 0;
        std::uint32_t cp = 0;
        if (b >= 0xC2u && b <= 0xDFu) { len = 2; cp = b & 0x1Fu; }
        else if (b >= 0xE0u && b <= 0xEFu) { len = 3; cp = b & 0x0Fu; }
        else if (b >= 0xF0u && b <= 0xF4u) { len = 4; cp = b & 0x07u; }
        else return false;
        if (i + static_cast<std::size_t>(len) > n) return false;
        for (int k = 1; k < len; ++k) {
            const unsigned char c = static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]);
            if ((c & 0xC0u) != 0x80u) return false;
            cp = (cp << 6u) | (c & 0x3Fu);
        }
        if (len == 2 && cp < 0x80u) return false;
        if (len == 3 && (cp < 0x800u || (cp >= 0xD800u && cp <= 0xDFFFu))) return false;
        if (len == 4 && (cp < 0x10000u || cp > 0x10FFFFu)) return false;
        i += static_cast<std::size_t>(len);
    }
    return true;
}

bool parse(const std::string& input, nlohmann::json& out, Error& err, int maxDepth) {
    err = Error{};
    std::string_view body(input.data(), input.size());
    if (body.size() >= 3 &&
        static_cast<unsigned char>(body[0]) == 0xEFu &&
        static_cast<unsigned char>(body[1]) == 0xBBu &&
        static_cast<unsigned char>(body[2]) == 0xBFu) {
        body.remove_prefix(3);
    }
    const std::size_t bomOffset = input.size() - body.size();
    if (body.empty()) {
        err.kind = ErrorKind::Syntax;
        err.message = "empty JSON input";
        return false;
    }
    std::string text(body);
    if (!isValidUtf8(text)) {
        err.kind = ErrorKind::InvalidUtf8;
        err.message = "input is not valid UTF-8";
        return false;
    }
    // 先做括号深度预扫描（字符串内不计数；语法合法性随后由 nlohmann 验证）。
    {
        int depth = 0;
        bool inStr = false;
        bool esc = false;
        for (std::size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (inStr) {
                if (esc) esc = false;
                else if (c == '\\') esc = true;
                else if (c == '"') inStr = false;
                continue;
            }
            if (c == '"') { inStr = true; continue; }
            if (c == '{' || c == '[') {
                ++depth;
                if (depth > maxDepth) {
                    err.kind = ErrorKind::TooDeep;
                    err.offset = bomOffset + i; err.hasOffset = true;
                    err.message = "JSON nesting depth exceeds limit";
                    return false;
                }
            } else if (c == '}' || c == ']') {
                if (depth > 0) --depth;
            }
        }
    }
    try {
        out = nlohmann::json::parse(text);
    } catch (const nlohmann::json::parse_error& e) {
        err.kind = ErrorKind::Syntax;
        err.offset = bomOffset + (e.byte > 0 ? e.byte - 1 : 0);
        err.hasOffset = true;
        err.message = e.what();
        return false;
    } catch (const std::exception& e) {
        err.kind = ErrorKind::Syntax;
        err.message = e.what();
        return false;
    }
    std::string bad;
    if (!checkDecodedStrings(out, bad)) {
        err.kind = ErrorKind::InvalidUtf8;
        err.message = "decoded JSON string is not valid UTF-8";
        return false;
    }
    std::size_t pos = 0;
    skipWs(text, pos);
    if (pos >= text.size() || !scanValue(text, pos, 1, maxDepth, err)) {
        if (err.kind == ErrorKind::None) {
            err.kind = ErrorKind::Syntax;
            err.message = "JSON structural validation failed";
        }
        if (err.hasOffset) err.offset += bomOffset;
        return false;
    }
    return true;
}

} // namespace ui_strict_json
