#include "ComponentHash.h"
#include "Sha256.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace ui_component_hash {
namespace {

bool byteLess(const std::string& a, const std::string& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char ca = static_cast<unsigned char>(a[i]);
        const unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

void appendEscapedString(const std::string& s, std::string& out) {
    static const char* kHex = "0123456789abcdef";
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20u) {
                    out += "\\u00";
                    out.push_back(kHex[(c >> 4) & 0x0Fu]);
                    out.push_back(kHex[c & 0x0Fu]);
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
}

void appendFloat(double v, std::string& out) {
    if (v == 0.0) {
        out += "0.0";   // -0.0 -> 0.0
        return;
    }
    char buf[64];
    auto res = std::to_chars(buf, buf + sizeof(buf), v);
    if (res.ec != std::errc()) {
        // 理论上不会发生；使用 locale 无关的十六进制浮点回退，避免 printf 受 locale 影响
        res = std::to_chars(buf, buf + sizeof(buf), v, std::chars_format::hex);
        if (res.ec != std::errc()) {
            out += "0.0";
            return;
        }
        out.append(buf, res.ptr);
        return;
    }
    {
        std::string s(buf, res.ptr);
        // 规范化指数：小写 e、去 '+'、去前导 0
        const std::size_t epos = s.find_first_of("eE");
        if (epos != std::string::npos) {
            s[epos] = 'e';
            std::size_t p = epos + 1;
            bool neg = false;
            if (p < s.size() && (s[p] == '+' || s[p] == '-')) {
                neg = (s[p] == '-');
                ++p;
            }
            while (p + 1 < s.size() && s[p] == '0') ++p;
            const std::string mant = s.substr(0, epos);
            const std::string exp = s.substr(p);
            s = mant + "e" + (neg ? "-" : "") + exp;
        }
        if (s.find('.') == std::string::npos && s.find('e') == std::string::npos)
            s += ".0";
        out += s;
    }
}

void writeValue(const nlohmann::json& v, std::string& out) {
    switch (v.type()) {
        case nlohmann::json::value_t::null:
            out += "null";
            break;
        case nlohmann::json::value_t::boolean:
            out += v.get<bool>() ? "true" : "false";
            break;
        case nlohmann::json::value_t::number_integer:
            out += std::to_string(v.get<std::int64_t>());
            break;
        case nlohmann::json::value_t::number_unsigned:
            out += std::to_string(v.get<std::uint64_t>());
            break;
        case nlohmann::json::value_t::number_float:
            appendFloat(v.get<double>(), out);
            break;
        case nlohmann::json::value_t::string:
            appendEscapedString(v.get_ref<const std::string&>(), out);
            break;
        case nlohmann::json::value_t::array: {
            out.push_back('[');
            bool first = true;
            for (const auto& e : v) {
                if (!first) out.push_back(',');
                first = false;
                writeValue(e, out);
            }
            out.push_back(']');
            break;
        }
        case nlohmann::json::value_t::object: {
            out.push_back('{');
            std::vector<const std::string*> keys;
            keys.reserve(v.size());
            for (auto it = v.begin(); it != v.end(); ++it) keys.push_back(&it.key());
            std::sort(keys.begin(), keys.end(),
                      [](const std::string* a, const std::string* b) { return byteLess(*a, *b); });
            bool first = true;
            for (const std::string* k : keys) {
                if (!first) out.push_back(',');
                first = false;
                appendEscapedString(*k, out);
                out.push_back(':');
                writeValue(v[*k], out);
            }
            out.push_back('}');
            break;
        }
        default:
            out += "null";
            break;
    }
}

} // namespace

std::string canonicalJson(const nlohmann::json& value) {
    std::string out;
    writeValue(value, out);
    return out;
}

std::string componentContentHash(const nlohmann::json& components) {
    static const std::string kDomain = "cornerstone.components.v1\n";
    return ui_sha256::hex(kDomain + canonicalJson(components));
}

} // namespace ui_component_hash
