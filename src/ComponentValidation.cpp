#include "ComponentValidation.h"
#include "UnicodeNameTable.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace ui_component_validation {
namespace {

using json = nlohmann::json;
using keys::kComponents;

constexpr int kMaxComponents = 1024;
constexpr int kMaxControlNodes = 16384;
constexpr int kMaxParts = 1024;
constexpr int kMaxPartsDepth = 8;

const char* const kLayoutBuiltins[] = {
    "label", "button", "edit-box", "combo-box", "text-area", "code-editor",
    "check-box", "progress-bar", "slider", "scroll-bar", "panel", "win-frame",
    "color-picker", "popup", "confirm-popup", "dialog", "context-menu", "menu-bar",
    "numeric-up-down", "splitter", "tree-view", "list-view", "tab-control", "image",
    "animation", "shape", "status-bar"
};

const char* const kReservedNames[] = {
    "label", "button", "edit-box", "combo-box", "text-area", "code-editor",
    "check-box", "progress-bar", "slider", "scroll-bar", "panel", "win-frame",
    "color-picker", "popup", "confirm-popup", "dialog", "context-menu", "menu-bar",
    "numeric-up-down", "splitter", "tree-view", "list-view", "tab-control", "image",
    "animation", "shape", "status-bar", "image-button"
};

bool byteLess(const std::string& a, const std::string& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char ca = static_cast<unsigned char>(a[i]);
        const unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

std::string ptrEscape(const std::string& key) {
    std::string out;
    out.reserve(key.size() + 4);
    for (char c : key) {
        if (c == '~') out += "~0";
        else if (c == '/') out += "~1";
        else out.push_back(c);
    }
    return out;
}

std::string ptrJoin(const std::string& base, const std::string& key) {
    return base + "/" + ptrEscape(key);
}

std::string ptrIndex(const std::string& base, std::size_t idx) {
    return base + "/" + std::to_string(idx);
}

bool decodeStrictUtf8(const std::string& s, std::vector<std::uint32_t>& cps) {
    cps.clear();
    std::size_t i = 0;
    const std::size_t n = s.size();
    while (i < n) {
        const unsigned char b = static_cast<unsigned char>(s[i]);
        if (b < 0x80u) { cps.push_back(b); ++i; continue; }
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
        cps.push_back(cp);
        i += static_cast<std::size_t>(len);
    }
    return true;
}

bool embeddedPathMatch(const json& arr, const std::string& path, bool legacyRect) {
    if (!arr.is_array()) return false;
    if (legacyRect && path == "rect") return true;
    for (const auto& e : arr) {
        if (!e.is_string()) continue;
        const std::string p = e.get<std::string>();
        if (legacyRect && p == "rect") return true;
        if (path == p) return true;
        if (path.size() > p.size() && path.compare(0, p.size(), p) == 0 &&
            path[p.size()] == '.')
            return true;
    }
    return false;
}

bool descriptorAllowed(const json& ec, const std::string& path, bool legacyRect = false,
                       bool includeHostForwarded = true) {
    if (ec.contains(keys::kExclude) && ec[keys::kExclude].is_array() &&
        embeddedPathMatch(ec[keys::kExclude], path, legacyRect))
        return false;
    if (ec.contains(keys::kInclude) && ec[keys::kInclude].is_array() &&
        embeddedPathMatch(ec[keys::kInclude], path, legacyRect))
        return true;
    if (includeHostForwarded && ec.contains(keys::kHostForwarded) &&
        ec[keys::kHostForwarded].is_array() &&
        embeddedPathMatch(ec[keys::kHostForwarded], path, legacyRect))
        return true;
    return false;
}

bool isColorValue(const json& v) {
    if (isPlaceholderValue(v)) return true;
    if (v.is_string()) {
        const std::string s = v.get<std::string>();
        if (s.size() != 4 && s.size() != 7 && s.size() != 9) return false;
        if (s[0] != '#') return false;
        for (std::size_t i = 1; i < s.size(); ++i) {
            const char c = s[i];
            const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
            if (!hex) return false;
        }
        return true;
    }
    if (v.is_object()) {
        for (const char* k : {"r", "g", "b"}) {
            if (!v.contains(k)) return false;
            const auto& x = v[k];
            if (!(x.is_number_integer() || x.is_number_unsigned())) return false;
            const long long n = x.is_number_unsigned()
                ? static_cast<long long>(x.get<unsigned long long>()) : x.get<long long>();
            if (n < 0 || n > 255) return false;
        }
        if (v.contains("a")) {
            const auto& x = v["a"];
            if (!(x.is_number_integer() || x.is_number_unsigned())) return false;
            const long long n = x.is_number_unsigned()
                ? static_cast<long long>(x.get<unsigned long long>()) : x.get<long long>();
            if (n < 0 || n > 255) return false;
        }
        return true;
    }
    return false;
}

void addLeafIssue(std::vector<ValidationIssue>& out, const std::string& path,
                  const std::string& msg) {
    ValidationIssue issue;
    issue.code = static_cast<int>(ValidationCode::Parts);
    issue.path = path;
    issue.message = msg;
    out.push_back(std::move(issue));
}

void validateColorsValue(const json& colors, const json& ec, const std::string& ptr,
                         const std::string& typeRef, const LeafPartContext& ctx,
                         std::vector<ValidationIssue>& issues) {
    static const char* kGroups[] = {"background", "border", "text", "text-shadow"};
    static const char* kStates[] = {"normal", "hover", "pressed", "disabled"};
    static const unsigned kStateBits[] = {1u, 2u, 4u, 8u};
    if (!colors.is_object()) {
        addLeafIssue(issues, ptr, "colors 必须是 object");
        return;
    }
    auto allowedMask = [&](const std::string& group) -> unsigned {
        if (typeRef == "#/$defs/colors-input") {
            if (group == "background" || group == "border") return 1u | 2u | 8u;
            if (group == "text") return 1u;
            return 0u;
        }
        if (typeRef == "#/$defs/colors-3state")
            return (group == "background" || group == "border") ? (1u | 2u | 8u) : 0u;
        if (typeRef == "#/$defs/colors-3full") return 1u | 2u | 8u;
        return 15u;
    };
    bool anyProvidedAllowed = false;
    for (auto it = colors.begin(); it != colors.end(); ++it) {
        bool known = false;
        for (const char* g : kGroups) if (it.key() == g) { known = true; break; }
        if (!known) {
            addLeafIssue(issues, ptr + "/" + ptrEscape(it.key()), "未知 colors 分组");
            continue;
        }
        const unsigned mask = allowedMask(it.key());
        if (mask == 0u) {
            addLeafIssue(issues, ptr + "/" + ptrEscape(it.key()),
                         "该 colors 类型不允许此分组: " + it.key());
            continue;
        }
        const std::string base = "colors." + it.key();
        const json& gv = it.value();
        if (gv.is_string()) {
            if (!(mask & 1u)) {
                addLeafIssue(issues, ptr + "/" + it.key(),
                             "该 colors 分组不允许 normal 状态");
                continue;
            }
            if (!descriptorAllowed(ec, base + ".normal", ctx.legacyRectCompat,
                                   ctx.includeHostForwarded)) continue;
            anyProvidedAllowed = true;
            if (!isColorValue(gv))
                addLeafIssue(issues, ptr + "/" + ptrEscape(it.key()), "颜色格式非法");
            continue;
        }
        if (!gv.is_object()) {
            addLeafIssue(issues, ptr + "/" + ptrEscape(it.key()), "颜色组必须是 string/object");
            continue;
        }
        for (auto sit = gv.begin(); sit != gv.end(); ++sit) {
            int stateIdx = -1;
            for (int i = 0; i < 4; ++i)
                if (sit.key() == kStates[i]) { stateIdx = i; break; }
            if (stateIdx < 0) {
                addLeafIssue(issues, ptr + "/" + ptrEscape(it.key()) + "/" + ptrEscape(sit.key()),
                             "未知颜色状态");
                continue;
            }
            if (!(mask & kStateBits[stateIdx])) {
                addLeafIssue(issues, ptr + "/" + ptrEscape(it.key()) + "/" + ptrEscape(sit.key()),
                             "该 colors 类型不允许此状态: " + sit.key());
                continue;
            }
            if (!descriptorAllowed(ec, base + "." + sit.key(), ctx.legacyRectCompat,
                                   ctx.includeHostForwarded)) continue;
            anyProvidedAllowed = true;
            if (!isColorValue(sit.value()))
                addLeafIssue(issues, ptr + "/" + ptrEscape(it.key()) + "/" + ptrEscape(sit.key()),
                             "颜色格式非法");
        }
    }
    if (!colors.empty() && !anyProvidedAllowed) {
        addLeafIssue(issues, ptr, "colors 没有任何允许字段（include/exclude）");
    }
}

bool isKnownPartTypeRef(const std::string& ref) {
    return ref == "#/$defs/colors-full" || ref == "#/$defs/colors-input" ||
           ref == "#/$defs/colors-3state" || ref == "#/$defs/colors-3full" ||
           ref == "#/$defs/font-spec" || ref == "#/$defs/shadow" ||
           ref == "#/$defs/box-shadow";
}

void validateLeafValueInto(const LeafPartContext& ctx, const json& v,
                           const PartCatalog& catalog, const std::string& ptr,
                           std::vector<ValidationIssue>& issues) {
    if (!v.is_object()) {
        addLeafIssue(issues, ptr, "内嵌部件必须是 object");
        return;
    }
    const PartTypeInfo* partSpec = catalog.find(ctx.schema);
    if (!partSpec) {
        addLeafIssue(issues, ptr, "part schema 不在 part 类型注册表: " + ctx.schema);
        return;
    }
    const json& ec = ctx.descriptor;
    if (ctx.schema == keys::kImage && v.contains(keys::kImage) && v.contains(keys::kImageResource)) {
        addLeafIssue(issues, ptr, "image 与 image-resource 互斥");
    }
    if (ctx.schema == "check-box" && v.contains(keys::kChecked) && v.contains(keys::kCheckState)) {
        addLeafIssue(issues, ptr, "checked 与 check-state 不能同时出现（check-state 优先）");
    }
    if (v.contains(keys::kParts)) {
        addLeafIssue(issues, ptr, "叶/根 part 值不允许 parts");
        return;
    }
    static const char* kAlign9Values[] = {
        "top-left", "mid-left", "bottom-left",
        "top-right", "mid-right", "bottom-right",
        "top-center", "center", "bottom-center"
    };
    for (auto it = v.begin(); it != v.end(); ++it) {
        const std::string key = it.key();
        const std::string fptr = ptr + "/" + ptrEscape(key);
        const json& fv = it.value();
        if (isPlaceholderValue(fv)) continue;
        const PartFieldInfo* fieldDef = findPartField(*partSpec, key);
        if (!fieldDef) {
            addLeafIssue(issues, fptr, "字段不在 part 类型注册表: " + key);
            continue;
        }
        const std::string fieldRef = fieldDef->typeRef;
        const bool objectField = isKnownPartTypeRef(fieldRef);
        if (!objectField && !descriptorAllowed(ec, key, ctx.legacyRectCompat,
                                                ctx.includeHostForwarded)) {
            addLeafIssue(issues, fptr, "字段不在 include ∪ hostForwarded");
            continue;
        }
        if (fieldRef == "#/$defs/color") {
            if (!isColorValue(fv)) addLeafIssue(issues, fptr, "颜色格式非法");
            continue;
        }
        if (fieldRef == "#/$defs/align9") {
            if (!fv.is_string()) {
                addLeafIssue(issues, fptr, "alignment 必须是 string");
            } else {
                const std::string val = fv.get<std::string>();
                bool ok = false;
                for (const char* e : kAlign9Values)
                    if (val == e) { ok = true; break; }
                if (!ok) addLeafIssue(issues, fptr, "枚举非法: " + val);
            }
            continue;
        }
        if (!fieldDef->enumValues.empty()) {
            bool ok = false;
            if (fv.is_string()) {
                const std::string val = fv.get<std::string>();
                for (const auto& ev : fieldDef->enumValues)
                    if (ev == val) { ok = true; break; }
            }
            if (!ok) addLeafIssue(issues, fptr, "枚举值非法");
            continue;
        }
        const std::string& ty = fieldDef->type;
        if (ty == "char") {
            if (!fv.is_string() || fv.get<std::string>().size() > 1)
                addLeafIssue(issues, fptr, "char 必须是空串或单字节字符");
            continue;
        }
        if (ty == "string") {
            if (!fv.is_string()) addLeafIssue(issues, fptr, "期望 string");
            continue;
        }
        if (ty == "number") {
            if (!fv.is_number()) addLeafIssue(issues, fptr, "期望 number");
            continue;
        }
        if (ty == "integer") {
            if (!(fv.is_number_integer() || fv.is_number_unsigned()))
                addLeafIssue(issues, fptr, "期望 integer");
            continue;
        }
        if (ty == "boolean") {
            if (!fv.is_boolean()) addLeafIssue(issues, fptr, "期望 boolean");
            continue;
        }
        if (ty == "color") {
            if (!isColorValue(fv)) addLeafIssue(issues, fptr, "颜色格式非法");
            continue;
        }
        // objectField typeRef：由下方 key 分支校验；若未知键由 schema 派生字段无对应分支则拒绝。
        if (!objectField) {
            addLeafIssue(issues, fptr, "字段类型不支持的 part 字段");
            continue;
        }
        if (key == "colors") {
            validateColorsValue(fv, ec, fptr, fieldRef, ctx, issues);
            continue;
        }
        if (key == "font" && fv.is_object()) {
            for (auto fit = fv.begin(); fit != fv.end(); ++fit) {
                const std::string fk = fit.key();
                const std::string sub = "font." + fk;
                if (isPlaceholderValue(fit.value())) continue;
                if (fk != "name" && fk != "size" && fk != "style") {
                    addLeafIssue(issues, fptr + "/" + ptrEscape(fk),
                                 "font 未知字段（仅 name/size/style）");
                    continue;
                }
                if (!descriptorAllowed(ec, sub, ctx.legacyRectCompat,
                                       ctx.includeHostForwarded)) {
                    addLeafIssue(issues, fptr + "/" + ptrEscape(fk),
                                 "字段不在 include ∪ hostForwarded");
                } else if (fk == "name" && !fit.value().is_string()) {
                    addLeafIssue(issues, fptr + "/" + ptrEscape(fk), "font.name 必须是 string");
                } else if (fk == "size" &&
                           !(fit.value().is_number_integer() || fit.value().is_number_unsigned())) {
                    addLeafIssue(issues, fptr + "/" + ptrEscape(fk), "font.size 必须是 integer");
                } else if (fk == "style") {
                    if (fit.value().is_array()) {
                        for (const auto& sv : fit.value())
                            if (!sv.is_string())
                                addLeafIssue(issues, fptr + "/" + ptrEscape(fk),
                                             "font.style 数组元素必须是 string");
                    } else if (!fit.value().is_string()) {
                        addLeafIssue(issues, fptr + "/" + ptrEscape(fk),
                                     "font.style 必须是 string/array");
                    }
                }
            }
            continue;
        }
        if (key == "shadow" && fv.is_object()) {
            for (auto sit = fv.begin(); sit != fv.end(); ++sit) {
                const std::string sk = sit.key();
                const std::string sub = "shadow." + sk;
                if (isPlaceholderValue(sit.value())) continue;
                if (sk != "enabled" && sk != "blur" && sk != "offset") {
                    addLeafIssue(issues, fptr + "/" + ptrEscape(sk),
                                 "shadow 未知字段（仅 enabled/offset/blur）");
                    continue;
                }
                if (sk == "offset" && !sit.value().is_object()) {
                    addLeafIssue(issues, fptr + "/offset", "shadow.offset 必须是 object");
                    continue;
                }
                if (sk == "offset" && sit.value().is_object()) {
                    for (auto oit = sit.value().begin(); oit != sit.value().end(); ++oit) {
                        const std::string ok = oit.key();
                        const std::string op = "shadow.offset." + ok;
                        if (isPlaceholderValue(oit.value())) continue;
                        if (ok != "x" && ok != "y") {
                            addLeafIssue(issues, fptr + "/offset/" + ptrEscape(ok),
                                         "offset 未知字段（仅 x/y）");
                        } else if (!descriptorAllowed(ec, op, ctx.legacyRectCompat,
                                                      ctx.includeHostForwarded)) {
                            addLeafIssue(issues, fptr + "/offset/" + ptrEscape(ok),
                                         "字段不在 include ∪ hostForwarded");
                        } else if (!oit.value().is_number()) {
                            addLeafIssue(issues, fptr + "/offset/" + ptrEscape(ok),
                                         "offset 分量必须是 number");
                        }
                    }
                    continue;
                }
                if (!descriptorAllowed(ec, sub, ctx.legacyRectCompat,
                                       ctx.includeHostForwarded)) {
                    addLeafIssue(issues, fptr + "/" + ptrEscape(sk),
                                 "字段不在 include ∪ hostForwarded");
                    continue;
                }
                if (sk == "enabled" && !sit.value().is_boolean()) {
                    addLeafIssue(issues, fptr + "/enabled", "shadow.enabled 必须是 boolean");
                } else if (sk == "blur") {
                    if (!sit.value().is_number()) {
                        addLeafIssue(issues, fptr + "/blur", "shadow.blur 必须是 number");
                    } else {
                        const double b = sit.value().get<double>();
                        if (b < 0 || b > 64)
                            addLeafIssue(issues, fptr + "/blur", "shadow.blur 超出 [0,64]");
                    }
                }
            }
            continue;
        }
        if (key == "box-shadow" && fv.is_object()) {
            static const char* kFields[] = {"color", "offset-x", "offset-y", "blur", "spread"};
            static const char* kStates[] = {"hover", "pressed", "disabled"};
            auto fieldPath = [](const std::string& state, const std::string& field) {
                return std::string("box-shadow.") + (state.empty() ? "" : state + ".") + field;
            };
            auto anyStateFieldAllowed = [&](const std::string& state) {
                for (const char* f : kFields)
                    if (descriptorAllowed(ec, fieldPath(state, f), ctx.legacyRectCompat,
                                          ctx.includeHostForwarded))
                        return true;
                return false;
            };
            auto validateState = [&](const json& obj, const std::string& state) {
                for (const char* f : kFields) {
                    if (!obj.contains(f)) continue;
                    const std::string p = fieldPath(state, f);
                    if (!descriptorAllowed(ec, p, ctx.legacyRectCompat,
                                           ctx.includeHostForwarded)) continue;
                    const json& fv2 = obj[f];
                    if (isPlaceholderValue(fv2)) continue;
                    const std::string fpath = fptr + "/" +
                        (state.empty() ? "" : state + "/") + f;
                    if (std::string(f) == "color") {
                        if (!isColorValue(fv2))
                            addLeafIssue(issues, fpath, "box-shadow.color 格式非法");
                    } else if (!fv2.is_number()) {
                        addLeafIssue(issues, fpath, "box-shadow 数值字段必须是 number");
                    } else if (std::string(f) == "blur") {
                        const double b = fv2.get<double>();
                        if (b < 0 || b > 64)
                            addLeafIssue(issues, fpath, "box-shadow.blur 超出 [0,64]");
                    } else if (std::string(f) == "spread" && fv2.get<double>() < 0) {
                        addLeafIssue(issues, fpath, "box-shadow.spread 不能为负");
                    }
                }
                for (auto oit = obj.begin(); oit != obj.end(); ++oit) {
                    bool known = false;
                    for (const char* f : kFields)
                        if (oit.key() == f) { known = true; break; }
                    if (known) continue;
                    if (state.empty() &&
                        (oit.key() == "hover" || oit.key() == "pressed" || oit.key() == "disabled"))
                        continue;
                    const std::string p = fieldPath(state, oit.key());
                    if (descriptorAllowed(ec, p, ctx.legacyRectCompat,
                                          ctx.includeHostForwarded))
                        addLeafIssue(issues, fptr + "/" +
                                         (state.empty() ? "" : state + "/") + ptrEscape(oit.key()),
                                     "box-shadow 未知字段");
                }
            };
            validateState(fv, "");
            for (const char* stateName : kStates) {
                if (!fv.contains(stateName)) continue;
                const json& sv = fv[stateName];
                const bool anyAllowed = anyStateFieldAllowed(stateName);
                if (!sv.is_object()) {
                    if (anyAllowed)
                        addLeafIssue(issues, fptr + "/" + stateName,
                                     "box-shadow 状态必须是 object");
                    continue;
                }
                validateState(sv, stateName);
            }
            continue;
        }
        // objectField 但非上述已知对象键：拒绝以免静默放行
        addLeafIssue(issues, fptr, "字段不在 part 类型注册表对象分支: " + key);
    }
}

class PackageValidator {
public:
    PackageValidator(const json& components, const PartCatalog& catalog, ValidationResult& out)
        : components_(components), catalog_(catalog), out_(out) {}

    ValidationResult run() {
        if (!components_.is_object()) {
            fail(ValidationCode::Components, "/components", "components 必须是 object");
            return out_;
        }
        if (components_.empty()) {
            fail(ValidationCode::Components, "/components", "components 不能为空");
            return out_;
        }
        if (components_.size() > static_cast<std::size_t>(kMaxComponents)) {
            fail(ValidationCode::Limit, "/components", "组件数量超过上限 1024");
            return out_;
        }
        std::vector<std::string> names;
        names.reserve(components_.size());
        for (auto it = components_.begin(); it != components_.end(); ++it)
            names.push_back(it.key());
        std::sort(names.begin(), names.end(), byteLess);
        for (const std::string& name : names) {
            std::string err;
            if (!isValidComponentName(name, &err)) {
                fail(ValidationCode::NameInvalid, ptrJoin("/components", name),
                     "组件名非法: " + (err.empty() ? name : err));
                return out_;
            }
        }
        for (const std::string& name : names) {
            if (!validateComponentDef(name)) return out_;
        }
        // 默认 parts 值校验（本地化嵌套覆盖）
        for (const auto& pending : pendingDefaults_) {
            std::vector<std::string> ancestors;
            if (!validateNestedParts(*pending.partsVal, pending.targetComponent,
                                     pending.path, 0, ancestors))
                return out_;
        }
        if (!detectCycles(names)) return out_;
        out_.ok = true;
        return out_;
    }

private:
    struct PartDeclInfo {
        bool componentTarget = false;
        std::string schema;
        const json* descriptor = nullptr;
        const PartTypeInfo* spec = nullptr;
    };
    struct ComponentInfo {
        const json* def = nullptr;
        std::map<std::string, PartDeclInfo> parts;
        std::set<std::string> deps;
    };
    struct PendingDefaultParts {
        std::string targetComponent;
        const json* partsVal = nullptr;
        std::string path;
    };

    const json& components_;
    const PartCatalog& catalog_;
    ValidationResult& out_;
    std::map<std::string, ComponentInfo> infos_;
    std::vector<PendingDefaultParts> pendingDefaults_;

    void fail(ValidationCode code, const std::string& path, const std::string& msg) {
        out_.ok = false;
        out_.issue.code = static_cast<int>(code);
        out_.issue.path = path;
        out_.issue.message = msg;
    }

    bool failIf(bool cond, ValidationCode code, const std::string& path,
                const std::string& msg) {
        if (!cond) return false;
        fail(code, path, msg);
        return true;
    }

    bool isBuiltin(const std::string& type) const {
        return isReservedControlType(type);
    }

    bool validateComponentDef(const std::string& name) {
        const std::string base = ptrJoin("/components", name);
        const json& def = components_[name];
        if (!def.is_object()) {
            fail(ValidationCode::TemplateRoot, base, "组件定义必须是 object");
            return false;
        }
        if (!def.contains(keys::kTemplate) || !def[keys::kTemplate].is_object()) {
            fail(ValidationCode::TemplateRoot, base + "/template", "template 必须是 object");
            return false;
        }
        const json& tmpl = def[keys::kTemplate];
        if (!tmpl.contains(keys::kType) || !tmpl[keys::kType].is_string() ||
            tmpl[keys::kType].get<std::string>() != keys::kPanel) {
            fail(ValidationCode::TemplateRoot, base + "/template/type",
                 "组件模板根仅支持 panel");
            return false;
        }
        ComponentInfo& info = infos_[name];
        info.def = &def;
        // 模板根直接子控件 id == $root 无条件拒绝
        if (tmpl.contains(keys::kChildren) && tmpl[keys::kChildren].is_array()) {
            const json& chs = tmpl[keys::kChildren];
            for (std::size_t i = 0; i < chs.size(); ++i) {
                const json& ch = chs[i];
                if (ch.is_object() && ch.contains(keys::kId) && ch[keys::kId].is_string() &&
                    ch[keys::kId].get<std::string>() == "$root") {
                    fail(ValidationCode::Parts, base + "/template/children/" +
                         std::to_string(i) + "/id",
                         "组件模板直接子控件 id 不能使用 $root");
                    return false;
                }
            }
        }
        // props
        if (def.contains(keys::kProps)) {
            if (!def[keys::kProps].is_object()) {
                fail(ValidationCode::Props, base + "/props", "props 必须是 object");
                return false;
            }
            for (auto pit = def[keys::kProps].begin(); pit != def[keys::kProps].end(); ++pit) {
                const std::string ppath = base + "/props/" + ptrEscape(pit.key());
                if (!pit.value().is_object() || !pit.value().contains(keys::kType) ||
                    !pit.value()[keys::kType].is_string()) {
                    fail(ValidationCode::Props, ppath,
                         "prop 必须是含 string type 的 object");
                    return false;
                }
                const std::string ptype = pit.value()[keys::kType].get<std::string>();
                if (ptype != "string" && ptype != "number" && ptype != "bool") {
                    fail(ValidationCode::Props, ppath, "prop type 非法: " + ptype);
                    return false;
                }
            }
        }
        // direct children map
        std::map<std::string, std::string> directChildren;
        if (tmpl.contains(keys::kChildren) && tmpl[keys::kChildren].is_array()) {
            for (const auto& ch : tmpl[keys::kChildren]) {
                if (!ch.is_object()) continue;
                if (ch.contains(keys::kId) && ch[keys::kId].is_string()) {
                    const std::string cid = ch[keys::kId].get<std::string>();
                    const std::string ctype = ch.contains(keys::kType) && ch[keys::kType].is_string()
                        ? ch[keys::kType].get<std::string>() : std::string();
                    directChildren[cid] = ctype;
                }
            }
        }
        // 控制树遍历（按设计 §4.4/§4.6：先控制树/槽引用，再 parts 声明）
        controlNodeCount_ = 0;
        currentOwner_ = name;
        if (!visitControl(tmpl, base + "/template")) return false;
        // parts declarations
        if (def.contains(keys::kParts)) {
            const json& partsVal = def[keys::kParts];
            if (!partsVal.is_object()) {
                fail(ValidationCode::Parts, base + "/parts", "parts 必须是 object");
                return false;
            }
            if (partsVal.size() > static_cast<std::size_t>(kMaxParts)) {
                fail(ValidationCode::Limit, base + "/parts", "parts 数量超过上限 1024");
                return false;
            }
            std::set<std::string> targetIds;
            for (auto pit = partsVal.begin(); pit != partsVal.end(); ++pit) {
                const std::string partName = pit.key();
                const std::string ppath = base + "/parts/" + ptrEscape(partName);
                if (!isValidPartToken(partName) || partName == "$root") {
                    fail(ValidationCode::Parts, ppath,
                         "part 名称必须是单 token（无 . / __ / 路径），且不能使用 $root");
                    return false;
                }
                const json& pd = pit.value();
                if (!pd.is_object()) {
                    fail(ValidationCode::Parts, ppath, "part 定义必须是 object");
                    return false;
                }
                if (!pd.contains("id") || !pd["id"].is_string() ||
                    !pd.contains("schema") || !pd["schema"].is_string()) {
                    fail(ValidationCode::Parts, ppath,
                         "part 定义必须含 string id 与 schema");
                    return false;
                }
                const std::string id = pd["id"].get<std::string>();
                const std::string schema = pd["schema"].get<std::string>();
                const bool componentTarget =
                    components_.contains(schema) && components_[schema].is_object();
                PartDeclInfo decl;
                decl.componentTarget = componentTarget;
                decl.schema = schema;
                decl.descriptor = &pd;
                if (componentTarget) {
                    if (id == "$root" || !isValidPartToken(id)) {
                        fail(ValidationCode::Parts, ppath + "/id",
                             "组件目标 part 的 id 必须是合法 part token 且不能为 $root");
                        return false;
                    }
                    for (auto dit = pd.begin(); dit != pd.end(); ++dit) {
                        if (dit.key() != "id" && dit.key() != "schema") {
                            fail(ValidationCode::Parts, ppath + "/" + ptrEscape(dit.key()),
                                 "组件目标 part 仅允许 id/schema 两键");
                            return false;
                        }
                    }
                    if (!directChildren.count(id)) {
                        fail(ValidationCode::Parts, ppath + "/id",
                             "id 不是模板直接子控件: " + id);
                        return false;
                    }
                    if (directChildren[id] != schema) {
                        fail(ValidationCode::Parts, ppath + "/schema",
                             "schema 与目标组件类型不匹配: " + schema + " vs " +
                                 directChildren[id]);
                        return false;
                    }
                    if (!targetIds.insert(id).second) {
                        fail(ValidationCode::Parts, ppath + "/id",
                             "同一模板多个 part 指向同一 id: " + id);
                        return false;
                    }
                    info.deps.insert(schema);
                } else {
                    const PartTypeInfo* spec = catalog_.find(schema);
                    if (!spec) {
                        fail(ValidationCode::Parts, ppath + "/schema",
                             "schema 必须是注册表叶类型或已知组件名: " + schema);
                        return false;
                    }
                    decl.spec = spec;
                    if (pd.contains(keys::kParts)) {
                        fail(ValidationCode::Parts, ppath + "/parts",
                             "叶/根 part descriptor 不允许 parts 字段");
                        return false;
                    }
                    const bool isRoot = (id == "$root");
                    if (isRoot) {
                        if (!spec->root) {
                            fail(ValidationCode::Parts, ppath + "/id",
                                 "该 schema 不允许作为模板根 part: " + schema);
                            return false;
                        }
                        if (schema != keys::kPanel) {
                            fail(ValidationCode::Parts, ppath + "/schema",
                                 "根 part 的 schema 必须为 panel");
                            return false;
                        }
                    } else {
                        if (!isValidPartToken(id) || !spec->child) {
                            fail(ValidationCode::Parts, ppath + "/id",
                                 "id 必须为合法 part token 且该 schema 不允许作为直接子 part");
                            return false;
                        }
                        if (!directChildren.count(id)) {
                            fail(ValidationCode::Parts, ppath + "/id",
                                 "id 不是模板直接子控件: " + id);
                            return false;
                        }
                        if (directChildren[id] != schema) {
                            fail(ValidationCode::Parts, ppath + "/schema",
                                 "schema 与目标控件类型不匹配: " + schema + " vs " +
                                     directChildren[id]);
                            return false;
                        }
                    }
                    if (!targetIds.insert(id).second) {
                        fail(ValidationCode::Parts, ppath + "/id",
                             "同一模板多个 part 指向同一 id: " + id);
                        return false;
                    }
                    for (const char* key : {"include", "exclude"}) {
                        if (!pd.contains(key)) continue;
                        if (!pd[key].is_array()) {
                            fail(ValidationCode::Parts, ppath + "/" + key,
                                 "include/exclude 必须是字符串数组");
                            return false;
                        }
                        for (const auto& e : pd[key]) {
                            if (!e.is_string()) {
                                fail(ValidationCode::Parts, ppath + "/" + key,
                                     "include/exclude 数组元素必须是 string");
                                return false;
                            }
                            const std::string path = e.get<std::string>();
                            if (!strictPartFieldPathMatches(*spec, path)) {
                                fail(ValidationCode::Parts, ppath + "/" + key,
                                     "include/exclude 字段不在 part 类型表: " + path);
                                return false;
                            }
                        }
                    }
                    if (pd.contains("propertyMap")) {
                        const json& pm = pd["propertyMap"];
                        if (!pm.is_object()) {
                            fail(ValidationCode::Parts, ppath + "/propertyMap",
                                 "propertyMap 必须是 object");
                            return false;
                        }
                        if (!spec->propertyMap) {
                            fail(ValidationCode::Parts, ppath + "/propertyMap",
                                 "该 schema 不允许 propertyMap");
                            return false;
                        }
                        for (auto mit = pm.begin(); mit != pm.end(); ++mit) {
                            if (mit.key().empty() || !strictPartFieldPathMatches(*spec, mit.key())) {
                                fail(ValidationCode::Parts,
                                     ppath + "/propertyMap/" + ptrEscape(mit.key()),
                                     "propertyMap 键不在 part 类型表: " + mit.key());
                                return false;
                            }
                            if (!mit.value().is_string()) {
                                fail(ValidationCode::Parts,
                                     ppath + "/propertyMap/" + ptrEscape(mit.key()),
                                     "propertyMap 映射值必须是 string");
                                return false;
                            }
                        }
                    }
                }
                info.parts[partName] = std::move(decl);
            }
        }
        return true;
    }

    int controlNodeCount_ = 0;
    std::string currentOwner_;

    bool isSlotKey(const std::string& key) const {
        return key == keys::kLeadingControl || key == keys::kTrailingControl ||
               key == keys::kEditorControl;
    }

    bool handleCellControls(const json& v, const std::string& path) {
        if (!v.is_array()) {
            fail(ValidationCode::Reference, path, "cellControls 必须是 array");
            return false;
        }
        for (std::size_t i = 0; i < v.size(); ++i) {
            const json& item = v[i];
            const std::string ipath = ptrIndex(path, i);
            if (!item.is_object() || !item.contains(keys::kControl) ||
                !item[keys::kControl].is_object()) {
                fail(ValidationCode::Reference, ipath,
                     "cellControls 元素必须是含 object control 的对象");
                return false;
            }
            if (!visitControl(item[keys::kControl], ipath + "/control")) return false;
        }
        return true;
    }

    bool scanStructure(const json& value, const std::string& path,
                       const std::string* skipTopKey = nullptr) {
        if (value.is_array()) {
            for (std::size_t i = 0; i < value.size(); ++i) {
                if (!scanStructure(value[i], ptrIndex(path, i))) return false;
            }
            return true;
        }
        if (!value.is_object()) return true;
        for (auto it = value.begin(); it != value.end(); ++it) {
            const std::string& key = it.key();
            if (skipTopKey && key == *skipTopKey) continue;
            const std::string kpath = ptrJoin(path, key);
            if (isSlotKey(key)) {
                if (!it.value().is_object()) {
                    fail(ValidationCode::Reference, kpath,
                         "槽控件字段必须是 object: " + key);
                    return false;
                }
                if (!visitControl(it.value(), kpath)) return false;
                continue;
            }
            if (key == keys::kCellControls) {
                if (!handleCellControls(it.value(), kpath)) return false;
                continue;
            }
            if (key == keys::kProps || key == keys::kParts ||
                key == keys::kEvents || key == keys::kBind)
                continue;
            if (!scanStructure(it.value(), kpath)) return false;
        }
        return true;
    }

    bool visitControl(const json& node, const std::string& path) {
        if (!node.is_object()) {
            fail(ValidationCode::Reference, path, "控制节点必须是 object");
            return false;
        }
        ++controlNodeCount_;
        if (controlNodeCount_ > kMaxControlNodes) {
            fail(ValidationCode::Limit, path, "控制节点数量超过上限 16384");
            return false;
        }
        if (!node.contains(keys::kType) || !node[keys::kType].is_string()) {
            fail(ValidationCode::Reference, path + "/type", "控制节点缺少 string type");
            return false;
        }
        const std::string type = node[keys::kType].get<std::string>();
        const bool builtin = isBuiltin(type);
        const bool component = !builtin && components_.contains(type) &&
            components_[type].is_object();
        if (!builtin && !component) {
            fail(ValidationCode::Reference, path + "/type",
                 "组件模板引用了未知/非自包含类型: " + type);
            return false;
        }
        ComponentInfo& info = infos_[currentOwner_];
        if (component) {
            info.deps.insert(type);
            if (node.contains(keys::kParts)) {
                pendingDefaults_.push_back(
                    PendingDefaultParts{type, &node[keys::kParts], path + "/parts"});
            }
            // 组件实例节点上的字段为 props 值：不做结构/槽控件扫描。
            return true;
        }
        if (node.contains(keys::kParts)) {
            fail(ValidationCode::Parts, path + "/parts", "普通控件不允许 parts");
            return false;
        }
        if (node.contains(keys::kChildren)) {
            const json& chs = node[keys::kChildren];
            if (!chs.is_array()) {
                fail(ValidationCode::Reference, path + "/children", "children 必须是 array");
                return false;
            }
            for (std::size_t i = 0; i < chs.size(); ++i) {
                if (!chs[i].is_object()) {
                    fail(ValidationCode::Reference,
                         ptrIndex(path + "/children", i), "子控件必须是 object");
                    return false;
                }
                if (!visitControl(chs[i], ptrIndex(path + "/children", i))) return false;
            }
        }
        if (node.contains(keys::kTabs)) {
            const json& tabs = node[keys::kTabs];
            if (!tabs.is_array()) {
                fail(ValidationCode::Reference, path + "/tabs", "tabs 必须是 array");
                return false;
            }
            for (std::size_t i = 0; i < tabs.size(); ++i) {
                const json& tab = tabs[i];
                const std::string tpath = ptrIndex(path + "/tabs", i);
                if (!tab.is_object()) {
                    fail(ValidationCode::Reference, tpath, "tab 必须是 object");
                    return false;
                }
                if (tab.contains(keys::kPage)) {
                    if (!tab[keys::kPage].is_object()) {
                        fail(ValidationCode::Reference, tpath + "/page", "page 必须是 object");
                        return false;
                    }
                    if (!visitControl(tab[keys::kPage], tpath + "/page")) return false;
                }
                static const std::string kPageKey = keys::kPage;
                if (!scanStructure(tab, tpath, &kPageKey)) return false;
            }
        }
        for (auto it = node.begin(); it != node.end(); ++it) {
            const std::string& key = it.key();
            if (key == keys::kChildren || key == keys::kTabs || key == keys::kProps ||
                key == keys::kParts || key == keys::kEvents || key == keys::kBind)
                continue;
            const std::string kpath = ptrJoin(path, key);
            if (isSlotKey(key)) {
                if (!it.value().is_object()) {
                    fail(ValidationCode::Reference, kpath, "槽控件字段必须是 object: " + key);
                    return false;
                }
                if (!visitControl(it.value(), kpath)) return false;
                continue;
            }
            if (key == keys::kCellControls) {
                if (!handleCellControls(it.value(), kpath)) return false;
                continue;
            }
            if (!scanStructure(it.value(), kpath)) return false;
        }
        return true;
    }

    bool containsNull(const json& v) const {
        if (v.is_null()) return true;
        if (v.is_array()) {
            for (const auto& e : v) if (containsNull(e)) return true;
            return false;
        }
        if (v.is_object()) {
            for (auto it = v.begin(); it != v.end(); ++it)
                if (containsNull(it.value())) return true;
            return false;
        }
        return false;
    }

    bool validateNestedParts(const json& partsVal, const std::string& owner,
                             const std::string& path, int depth,
                             std::vector<std::string>& ancestors) {
        if (depth > kMaxPartsDepth) {
            fail(ValidationCode::Limit, path, "嵌套组件部件深度超过 8");
            return false;
        }
        if (!partsVal.is_object()) {
            fail(ValidationCode::Parts, path, "嵌套 parts 必须是 object");
            return false;
        }
        if (std::find(ancestors.begin(), ancestors.end(), owner) != ancestors.end()) {
            fail(ValidationCode::Parts, path, "组件部件递归循环: " + owner);
            return false;
        }
        auto iit = infos_.find(owner);
        if (iit == infos_.end() || !components_.contains(owner) ||
            !components_[owner].is_object()) {
            fail(ValidationCode::Reference, path, "目标组件不存在: " + owner);
            return false;
        }
        const ComponentInfo& info = iit->second;
        for (auto it = partsVal.begin(); it != partsVal.end(); ++it) {
            const std::string partName = it.key();
            const std::string ppath = path + "/" + ptrEscape(partName);
            if (!isValidPartToken(partName) || partName == "$root") {
                fail(ValidationCode::Parts, ppath,
                     "part 名称必须是单 token（无 . / __ / 路径），且不能使用 $root");
                return false;
            }
            auto pit = info.parts.find(partName);
            if (pit == info.parts.end()) {
                fail(ValidationCode::Parts, ppath, "嵌套 part 未在组件定义中声明");
                return false;
            }
            const json& pv = it.value();
            if (!pv.is_object()) {
                fail(ValidationCode::Parts, ppath, "part 值必须是 object");
                return false;
            }
            const PartDeclInfo& decl = pit->second;
            if (decl.componentTarget) {
                for (auto vit = pv.begin(); vit != pv.end(); ++vit) {
                    if (vit.key() != keys::kParts) {
                        fail(ValidationCode::Parts, ppath + "/" + ptrEscape(vit.key()),
                             "组件目标 part 只允许 parts 字段");
                        return false;
                    }
                }
                if (!pv.contains(keys::kParts)) continue;
                const json& nested = pv[keys::kParts];
                if (!nested.is_object()) {
                    fail(ValidationCode::Parts, ppath + "/parts", "parts 必须是 object");
                    return false;
                }
                if (containsNull(nested)) {
                    fail(ValidationCode::Parts, ppath + "/parts", "嵌套 parts 不能包含 null");
                    return false;
                }
                std::vector<std::string> next = ancestors;
                next.push_back(owner);
                if (!validateNestedParts(nested, decl.schema, ppath + "/parts",
                                         depth + 1, next))
                    return false;
            } else {
                if (pv.contains(keys::kParts)) {
                    fail(ValidationCode::Parts, ppath + "/parts",
                         "叶/根 part 值不允许 parts");
                    return false;
                }
                LeafPartContext ctx;
                ctx.schema = decl.schema;
                ctx.includeHostForwarded = false; // 标准包严格口径：未知 hostForwarded 不参与语义
                if (decl.descriptor) ctx.descriptor = *decl.descriptor;
                std::vector<ValidationIssue> leafIssues;
                validateLeafPartValue(ctx, pv, catalog_, ppath, leafIssues);
                if (!leafIssues.empty()) {
                    const auto& e = leafIssues.front();
                    fail(static_cast<ValidationCode>(e.code), e.path, e.message);
                    return false;
                }
            }
        }
        return true;
    }

    bool detectCycles(const std::vector<std::string>& names) {
        std::map<std::string, int> color;
        std::vector<std::string> stack;
        std::function<bool(const std::string&)> dfs = [&](const std::string& name) -> bool {
            color[name] = 1;
            stack.push_back(name);
            const ComponentInfo& info = infos_[name];
            for (const std::string& dep : info.deps) {
                if (!components_.contains(dep)) continue;
                const int c = color[dep];
                if (c == 1) {
                    std::string msg = "组件依赖循环: ";
                    auto it = std::find(stack.begin(), stack.end(), dep);
                    for (; it != stack.end(); ++it) {
                        if (it != std::find(stack.begin(), stack.end(), dep)) msg += " -> ";
                        msg += *it;
                    }
                    msg += " -> " + dep;
                    fail(ValidationCode::DependencyCycle, ptrJoin("/components", dep), msg);
                    return false;
                }
                if (c == 0) {
                    if (!dfs(dep)) return false;
                }
            }
            stack.pop_back();
            color[name] = 2;
            return true;
        };
        for (const std::string& n : names) {
            if (color[n] == 0) {
                if (!dfs(n)) return false;
            }
        }
        return true;
    }
};

} // namespace

const PartFieldInfo* findPartField(const PartTypeInfo& spec, const std::string& path) {
    for (const auto& f : spec.fields)
        if (f.path == path) return &f;
    return nullptr;
}

bool isBuiltinLayoutControlType(const std::string& name) {
    for (const char* s : kLayoutBuiltins)
        if (name == s) return true;
    return false;
}

bool isReservedControlType(const std::string& name) {
    for (const char* s : kReservedNames)
        if (name == s) return true;
    return false;
}

bool isValidComponentName(const std::string& name, std::string* err) {
    std::vector<std::uint32_t> cps;
    if (!decodeStrictUtf8(name, cps)) {
        if (err) *err = "invalid UTF-8";
        return false;
    }
    if (cps.empty() || cps.size() > 64) {
        if (err) *err = "length must be 1..64 code points";
        return false;
    }
    bool prevUnderscore = false;
    for (std::uint32_t cp : cps) {
        if (cp < 0x80u) {
            const bool ok = (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') ||
                            (cp >= '0' && cp <= '9') || cp == '_' || cp == '-';
            if (!ok) {
                if (err) *err = "ASCII character not allowed";
                return false;
            }
            if (cp == '_' && prevUnderscore) {
                if (err) *err = "consecutive underscores are not allowed";
                return false;
            }
            prevUnderscore = (cp == '_');
        } else {
            if (!ui_unicode_name::allowed(cp)) {
                if (err) *err = "non-ASCII character category not allowed";
                return false;
            }
            prevUnderscore = false;
        }
    }
    if (isReservedControlType(name)) {
        if (err) *err = "reserved built-in control type name";
        return false;
    }
    return true;
}

bool isValidPartToken(const std::string& token) {
    if (token.empty()) return false;
    if (token.find('.') != std::string::npos ||
        token.find("__") != std::string::npos ||
        token.find('/') != std::string::npos ||
        token.find('\\') != std::string::npos)
        return false;
    return true;
}

bool isPlaceholderValue(const nlohmann::json& v) {
    if (!v.is_string()) return false;
    const std::string s = v.get<std::string>();
    return s.size() >= 4 && s.rfind("{{", 0) == 0 &&
           s.rfind("}}") == s.size() - 2;
}

bool strictPartFieldPathMatches(const PartTypeInfo& spec, const std::string& path) {
    if (path.empty()) return false;
    for (const auto& f : spec.fields) {
        if (f.path.empty()) continue;
        if (path == f.path) return true;
        if (path.size() > f.path.size() &&
            path.compare(0, f.path.size(), f.path) == 0 &&
            path[f.path.size()] == '.')
            return true;
    }
    return false;
}

void validateLeafPartValue(const LeafPartContext& ctx,
                           const nlohmann::json& value,
                           const PartCatalog& catalog,
                           const std::string& path,
                           std::vector<ValidationIssue>& issues) {
    validateLeafValueInto(ctx, value, catalog, path, issues);
}

ValidationResult validateStandardComponents(const nlohmann::json& components,
                                            const PartCatalog& catalog) {
    ValidationResult result;
    PackageValidator v(components, catalog, result);
    return v.run();
}

} // namespace ui_component_validation
