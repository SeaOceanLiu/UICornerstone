#include "ComponentPackageStore.h"
#include "UIContext.h"
#include "EmbeddedConfig.h"
#include "PartTypeRegistry.h"
#include "NestedPartStore.h"

#include "Button.h"
#include "ConstDef.h"
#include "ControlBase.h"
#include "Dialog.h"
#include "Label.h"
#include "PlatformUtils.h"
#include "ThemeStyle.h"
#include "StrictColor.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace {

struct Descriptor {
    ControlType host;
    const char* key;
    const char* schema;
    const char* persist;
    std::vector<std::string> include;
    std::vector<std::string> exclude;
    std::vector<std::string> hostForwarded;
    std::unordered_map<std::string, std::string> propertyMap;
    bool lazy;
};

const std::vector<Descriptor>& descriptors() {
    static const std::vector<Descriptor> kDescriptors = {
        {
            ControlType::WinFrame, "title-label", "label", "title-label",
            {"font", "font-size", "colors", "alignment", "line-height",
             "line-spacing-ratio", "shadow", "text-shadow-blur"},
            {"caption", "events", "rect", "visible", "enabled"},
            {"font", "font-size", "colors"},
            {{"alignment", "align"}, {"shadow.blur", "text-shadow-blur"}},
            true
        },
        {
            ControlType::WinFrame, "close-button", "button", "close-button",
            {"colors.background"},
            {"events", "rect", "visible", "enabled"},
            {},
            {},
            false
        },
        {
            ControlType::ConfirmPopup, "confirm-button", "button", "confirm-button",
            {"text", "rect", "visible", "colors", "font", "font-size", "border-visible"},
            {"events", "enabled"},
            {},
            {{"text", "caption"}},
            true
        },
        {
            ControlType::Dialog, "confirm-button", "button", "confirm-button",
            {"text", "rect", "visible", "colors", "font", "font-size", "border-visible"},
            {"events", "enabled"},
            {},
            {{"text", "caption"}},
            true
        },
        {
            ControlType::Dialog, "cancel-button", "button", "cancel-button",
            {"text", "rect", "visible", "colors", "font", "font-size", "border-visible"},
            {"events", "enabled"},
            {},
            {{"text", "caption"}},
            true
        },
        // CR20261230002：内嵌受管滚动条部件（仅单一规范厚度键 thickness + 4 色）
        {
            ControlType::TreeView, "scroll-bar", "part-scroll-bar", "scroll-bar",
            {"thickness", "track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness"},
            {}, {}, true
        },
        {
            ControlType::TreeView, "h-scroll-bar", "part-scroll-bar", "h-scroll-bar",
            {"track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness", "thickness"},
            {}, {}, true
        },
        {
            ControlType::ListView, "scroll-bar", "part-scroll-bar", "scroll-bar",
            {"thickness", "track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness"},
            {}, {}, true
        },
        {
            ControlType::ListView, "h-scroll-bar", "part-scroll-bar", "h-scroll-bar",
            {"track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness", "thickness"},
            {}, {}, true
        },
        {
            ControlType::ComboBox, "list-scroll-bar", "part-scroll-bar", "list-scroll-bar",
            {"thickness", "track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness"},
            {}, {}, true
        },
        {
            ControlType::TextArea, "scroll-bar", "part-scroll-bar", "scroll-bar",
            {"thickness", "track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness"},
            {}, {}, true
        },
        {
            ControlType::TextArea, "h-scroll-bar", "part-scroll-bar", "h-scroll-bar",
            {"track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness", "thickness"},
            {}, {}, true
        },
        {
            ControlType::CodeEditor, "scroll-bar", "part-scroll-bar", "scroll-bar",
            {"thickness", "track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness"},
            {}, {}, true
        },
        {
            ControlType::CodeEditor, "h-scroll-bar", "part-scroll-bar", "h-scroll-bar",
            {"track", "thumb", "thumb-hover", "thumb-pressed"},
            {"events", "rect", "visible", "orientation", "value", "range", "page-size",
             "step-size", "enabled", "type", "id", "classes", "scrollbar-thickness", "thickness"},
            {}, {}, true
        },
    };
    return kDescriptors;
}

const char* hostName(ControlType type) {
    switch (type) {
    case ControlType::WinFrame: return "win-frame";
    case ControlType::ConfirmPopup: return "confirm-popup";
    case ControlType::Dialog: return "dialog";
    case ControlType::TreeView: return "tree-view";
    case ControlType::ListView: return "list-view";
    case ControlType::ComboBox: return "combo-box";
    case ControlType::TextArea: return "text-area";
    case ControlType::CodeEditor: return "code-editor";
    default: return "";
    }
}

const Descriptor* findDescriptor(ControlType host, const std::string& key) {
    for (const auto& d : descriptors()) {
        if (d.host == host && key == d.key) return &d;
    }
    return nullptr;
}

bool pathMatches(const std::vector<std::string>& paths, const std::string& path) {
    for (const auto& p : paths) {
        if (path == p) return true;
        if (path.size() > p.size() &&
            path.compare(0, p.size(), p) == 0 && path[p.size()] == '.')
            return true;
    }
    return false;
}

bool isAllowed(const EmbeddedConfig& cfg, const std::string& path) {
    if (pathMatches(cfg.exclude, path)) return false;
    return pathMatches(cfg.include, path) || pathMatches(cfg.hostForwarded, path);
}

std::string mappedKey(const EmbeddedConfig& cfg, const std::string& path) {
    auto it = cfg.propertyMap.find(path);
    return it == cfg.propertyMap.end() ? path : it->second;
}

void warnOnce(EmbeddedConfigStore& store, const EmbeddedConfig& cfg,
              Control* host, const std::string& message) {
    const std::string hostKey = host
        ? std::to_string(reinterpret_cast<uintptr_t>(host)) : std::string("null");
    const std::string key = cfg.persist + "|" + hostKey + "|" + message;
    if (!store.warned.insert(key).second) return;
    const char* id = "";
    if (host) {
        const char* got = nullptr;
        if (host->getStringProperty(PropertyNames::kId, got) && got) id = got;
    }
    Platform::Log("[embedded] host=%s part=%s %s", id, cfg.persist.c_str(),
                  message.c_str());
}

bool parseColorValue(const nlohmann::json& v, SColor& out) {
    // CR20261230001：统一严格颜色解析（#RGB/#RRGGBB/#RRGGBBAA/{r,g,b,a}，拒绝 #RGBA/非法分量）
    return StrictColor::parseJson(v, out);
}

void recordColor(UIContext* ctx, Control* target, const char* prop, SColor c) {
    if (ctx && ctx->themeRuntime && target)
        ctx->themeRuntime->recordExplicitColor(target, prop, c);
}

void recordNumber(UIContext* ctx, Control* target, const char* prop, double v) {
    if (ctx && ctx->themeRuntime && target)
        ctx->themeRuntime->recordExplicitNumber(target, prop, v);
}

void recordString(UIContext* ctx, Control* target, const char* prop,
                  const std::string& v) {
    if (ctx && ctx->themeRuntime && target)
        ctx->themeRuntime->recordExplicitString(target, prop, v);
}

void recordBool(UIContext* ctx, Control* target, const char* prop, bool v) {
    if (ctx && ctx->themeRuntime && target)
        ctx->themeRuntime->recordExplicitBool(target, prop, v);
}

void markFontExplicit(Control* target, bool nameSet, bool sizeSet,
                      const std::string& name, int size) {
    auto* impl = dynamic_cast<ControlImpl*>(target);
    if (!impl) return;
    FontName n = impl->getFontContextName();
    float s = impl->getFontContextSize();
    if (nameSet) n = FontNameFromString(name.c_str());
    if (sizeSet) s = static_cast<float>(size);
    impl->setFontContext(n, s, true, true);
}

bool applyScalar(UIContext* ctx, Control* target, const std::string& key,
                 const nlohmann::json& v) {
    bool ok = false;
    if (v.is_boolean()) {
        ok = target->setBoolProperty(key.c_str(), v.get<bool>() ? 1 : 0) != 0;
    } else if (v.is_number_integer()) {
        const int i = v.get<int>();
        ok = target->setIntProperty(key.c_str(), i) != 0;
        if (!ok) ok = target->setFloatProperty(key.c_str(), static_cast<float>(i)) != 0;
    } else if (v.is_number()) {
        ok = target->setFloatProperty(key.c_str(), v.get<float>()) != 0;
    } else if (v.is_string()) {
        const std::string s = v.get<std::string>();
        ok = target->setEnumProperty(key.c_str(), s.c_str()) != 0;
        if (!ok) ok = target->setStringProperty(key.c_str(), s.c_str()) != 0;
    }
    if (!ok) return false;

    // 主题晚应用：把 embedded 显式值记入 ThemeRuntime，避免被主题覆盖。
    if (v.is_boolean()) {
        recordBool(ctx, target, key.c_str(), v.get<bool>());
    } else if (v.is_number()) {
        recordNumber(ctx, target, key.c_str(), v.get<double>());
        if (v.is_number_integer() && key == PropertyNames::kFontSize)
            markFontExplicit(target, false, true, std::string(), v.get<int>());
    } else if (v.is_string()) {
        recordString(ctx, target, key.c_str(), v.get<std::string>());
        if (key == PropertyNames::kFont)
            markFontExplicit(target, true, false, v.get<std::string>(), 0);
    }
    return true;
}

void applyColors(UIContext* ctx, Control* target, const EmbeddedConfig& cfg,
                 const nlohmann::json& colors, const std::string& typeRef) {
    struct Group {
        const char* name;
        const char* normal;
        const char* hover;
        const char* pressed;
        const char* disabled;
    };
    static const Group kGroups[] = {
        {"background", PropertyNames::kBackground, PropertyNames::kStateHover,
         PropertyNames::kStatePressed, PropertyNames::kStateDisabled},
        {"border", PropertyNames::kBorder, PropertyNames::kBorderHover,
         PropertyNames::kBorderPressed, PropertyNames::kBorderDisabled},
        {"text", PropertyNames::kText, PropertyNames::kTextHover,
         PropertyNames::kTextPressed, PropertyNames::kTextDisabled},
        {"text-shadow", PropertyNames::kTextShadow, PropertyNames::kTextShadowHover,
         PropertyNames::kTextShadowPressed, PropertyNames::kTextShadowDisabled},
    };

    for (auto it = colors.begin(); it != colors.end(); ++it) {
        const Group* group = nullptr;
        for (const auto& g : kGroups)
            if (it.key() == g.name) { group = &g; break; }
        if (!group) continue;

        const std::string basePath = std::string("colors.") + group->name;
        const std::string groupName = group->name;
        unsigned stateMask = 15u;
        if (typeRef == "#/$defs/colors-input") {
            stateMask = (groupName == "background" || groupName == "border") ? (1u | 2u | 8u) :
                (groupName == "text" ? 1u : 0u);
        } else if (typeRef == "#/$defs/colors-3state") {
            stateMask = (groupName == "background" || groupName == "border") ? (1u | 2u | 8u) : 0u;
        } else if (typeRef == "#/$defs/colors-3full") {
            stateMask = 1u | 2u | 8u;
        }
        if (stateMask == 0u) continue;
        const nlohmann::json& value = it.value();
        auto applyOne = [&](const char* prop, const nlohmann::json& cv) {
            SColor c;
            if (!parseColorValue(cv, c)) return false;
            if (!target->setColorProperty(prop, c)) return false;
            recordColor(ctx, target, prop, c);
            return true;
        };

        if (value.is_string()) {
            if ((stateMask & 1u) && isAllowed(cfg, basePath + ".normal"))
                applyOne(group->normal, value);
            continue;
        }
        if (!value.is_object()) continue;

        const char* stateNames[] = {"normal", "hover", "pressed", "disabled"};
        const unsigned stateBits[] = {1u, 2u, 4u, 8u};
        const char* stateProps[] = {group->normal, group->hover,
                                    group->pressed, group->disabled};
        for (int i = 0; i < 4; ++i) {
            if (!(stateMask & stateBits[i])) continue;
            if (!value.contains(stateNames[i])) continue;
            const std::string statePath = basePath + "." + stateNames[i];
            if (!isAllowed(cfg, statePath)) continue;
            applyOne(stateProps[i], value[stateNames[i]]);
        }
    }
}

int fontStyleBits(const nlohmann::json& style) {
    static const std::unordered_map<std::string, int> bits = {
        {PropertyNames::kFontStyleNormal, 0},
        {PropertyNames::kFontStyleBold, 1},
        {PropertyNames::kFontStyleItalic, 2},
        {PropertyNames::kFontStyleUnderline, 4},
        {PropertyNames::kFontStyleStrikethrough, 8},
    };
    auto toBits = [&](const std::string& s) {
        auto it = bits.find(s);
        return it == bits.end() ? 0 : it->second;
    };
    if (style.is_array()) {
        int out = 0;
        for (const auto& e : style)
            if (e.is_string()) out |= toBits(e.get<std::string>());
        return out;
    }
    return style.is_string() ? toBits(style.get<std::string>()) : 0;
}

void applyFont(UIContext* ctx, Control* target, const EmbeddedConfig& cfg,
               const nlohmann::json& font) {
    std::string name;
    int size = 0;
    bool nameSet = false, sizeSet = false;

    if (font.contains("name") && font["name"].is_string() &&
        isAllowed(cfg, "font.name")) {
        name = font["name"].get<std::string>();
        if (target->setEnumProperty(PropertyNames::kFont, name.c_str())) {
            recordString(ctx, target, PropertyNames::kFont, name);
            nameSet = true;
        }
    }
    if (font.contains("size") && font["size"].is_number() &&
        isAllowed(cfg, "font.size")) {
        size = font["size"].get<int>();
        if (target->setIntProperty(PropertyNames::kFontSize, size)) {
            recordNumber(ctx, target, PropertyNames::kFontSize, size);
            sizeSet = true;
        }
    }
    if (font.contains("style") &&
        (font["style"].is_string() || font["style"].is_array()) &&
        isAllowed(cfg, "font.style")) {
        const nlohmann::json& styleNode = font["style"];
        const int bits = fontStyleBits(styleNode);
        Label* styleTarget = dynamic_cast<Label*>(target);
        if (!styleTarget) {
            if (auto* btn = dynamic_cast<Button*>(target))
                styleTarget = btn->getCaptionLabel().get();
        }
        if (styleTarget) {
            styleTarget->SetFontStyle(bits);
            if (styleNode.is_string())
                recordString(ctx, target, PropertyNames::kFontStyle,
                             styleNode.get<std::string>());
        } else if (styleNode.is_string()) {
            const std::string style = styleNode.get<std::string>();
            if (target->setEnumProperty(PropertyNames::kFontStyle, style.c_str()))
                recordString(ctx, target, PropertyNames::kFontStyle, style);
        }
    }
    if (nameSet || sizeSet) markFontExplicit(target, nameSet, sizeSet, name, size);
}

void applyBoxShadow(UIContext* ctx, Control* target, const EmbeddedConfig& cfg,
                    const nlohmann::json& shadow, EmbeddedConfigStore& store,
                    Control* host) {
    // CR20261214002：box-shadow 对象的 normal/三态映射。allowlist 用原始 JSON 路径，
    // propertyMap 仅影响写入的运行时键。
    struct Field {
        const char* json;
        const char* propNormal;
        const char* propHover;
        const char* propPressed;
        const char* propDisabled;
        bool isColor;
    };
    static const Field kFields[] = {
        {"color", PropertyNames::kBoxShadowColor, PropertyNames::kBoxShadowColorHover,
         PropertyNames::kBoxShadowColorPressed, PropertyNames::kBoxShadowColorDisabled, true},
        {"offset-x", PropertyNames::kBoxShadowOffsetX, PropertyNames::kBoxShadowOffsetXHover,
         PropertyNames::kBoxShadowOffsetXPressed, PropertyNames::kBoxShadowOffsetXDisabled, false},
        {"offset-y", PropertyNames::kBoxShadowOffsetY, PropertyNames::kBoxShadowOffsetYHover,
         PropertyNames::kBoxShadowOffsetYPressed, PropertyNames::kBoxShadowOffsetYDisabled, false},
        {"blur", PropertyNames::kBoxShadowRadius, PropertyNames::kBoxShadowRadiusHover,
         PropertyNames::kBoxShadowRadiusPressed, PropertyNames::kBoxShadowRadiusDisabled, false},
        {"spread", PropertyNames::kBoxShadowSpread, PropertyNames::kBoxShadowSpreadHover,
         PropertyNames::kBoxShadowSpreadPressed, PropertyNames::kBoxShadowSpreadDisabled, false},
    };
    static const char* kStateNames[] = {"hover", "pressed", "disabled"};

    auto rawPath = [](int state, const char* field) {
        std::string path = "box-shadow.";
        if (state > 0) path += std::string(kStateNames[state - 1]) + ".";
        path += field;
        return path;
    };

    bool anyAllowed = false;
    for (int state = 0; state <= 3 && !anyAllowed; ++state)
        for (const auto& f : kFields)
            if (isAllowed(cfg, rawPath(state, f.json))) { anyAllowed = true; break; }
    if (!anyAllowed) return;   // 没有任何 box-shadow.* 字段被允许：整段静默跳过

    auto applyState = [&](const nlohmann::json& obj, int state) {
        for (const auto& f : kFields) {
            if (!obj.contains(f.json)) continue;
            const std::string path = rawPath(state, f.json);
            if (!isAllowed(cfg, path)) continue;   // 逐字段 allowlist
            const char* defaultProp = state == 0 ? f.propNormal :
                (state == 1 ? f.propHover : (state == 2 ? f.propPressed : f.propDisabled));
            std::string key = defaultProp;
            auto mapped = cfg.propertyMap.find(path);
            if (mapped != cfg.propertyMap.end()) key = mapped->second;
            const nlohmann::json& v = obj[f.json];
            if (f.isColor) {
                SColor c;
                if (!parseColorValue(v, c)) {
                    warnOnce(store, cfg, host,
                             "box-shadow invalid color: " + path);
                    continue;
                }
                if (target->setColorProperty(key.c_str(), c))
                    recordColor(ctx, target, key.c_str(), c);
            } else {
                if (!v.is_number()) {
                    warnOnce(store, cfg, host,
                             "box-shadow invalid number: " + path);
                    continue;
                }
                const float number = v.get<float>();
                if (target->setFloatProperty(key.c_str(), number))
                    recordNumber(ctx, target, key.c_str(), number);
            }
        }
        for (auto it = obj.begin(); it != obj.end(); ++it) {
            bool known = false;
            for (const auto& f : kFields)
                if (it.key() == f.json) { known = true; break; }
            if (known) continue;
            if (state == 0 &&
                (it.key() == "hover" || it.key() == "pressed" || it.key() == "disabled"))
                continue;
            const std::string path = rawPath(state, it.key().c_str());
            if (isAllowed(cfg, path))
                warnOnce(store, cfg, host,
                         "box-shadow unsupported field: " + path);
        }
    };

    applyState(shadow, 0);
    for (int i = 0; i < 3; ++i) {
        if (!shadow.contains(kStateNames[i])) continue;
        const nlohmann::json& stateObj = shadow[kStateNames[i]];
        if (!stateObj.is_object()) {
            warnOnce(store, cfg, host,
                     "box-shadow state must be object: " + std::string(kStateNames[i]));
            continue;
        }
        applyState(stateObj, i + 1);
    }
}

void applyShadow(UIContext* ctx, Control* target, const EmbeddedConfig& cfg,
                 const nlohmann::json& shadow) {
    if (shadow.contains("enabled") && shadow["enabled"].is_boolean() &&
        isAllowed(cfg, "shadow.enabled")) {
        const bool enabled = shadow["enabled"].get<bool>();
        if (target->setBoolProperty(PropertyNames::kShadow, enabled ? 1 : 0))
            recordBool(ctx, target, PropertyNames::kShadow, enabled);
    }
    if (shadow.contains("offset") && shadow["offset"].is_object()) {
        const auto& off = shadow["offset"];
        if (off.contains("x") && off["x"].is_number() &&
            isAllowed(cfg, "shadow.offset.x")) {
            const float x = off["x"].get<float>();
            if (target->setFloatProperty(PropertyNames::kShadowOffsetX, x))
                recordNumber(ctx, target, PropertyNames::kShadowOffsetX, x);
        }
        if (off.contains("y") && off["y"].is_number() &&
            isAllowed(cfg, "shadow.offset.y")) {
            const float y = off["y"].get<float>();
            if (target->setFloatProperty(PropertyNames::kShadowOffsetY, y))
                recordNumber(ctx, target, PropertyNames::kShadowOffsetY, y);
        }
    }
    if (shadow.contains("blur") && shadow["blur"].is_number() &&
        isAllowed(cfg, "shadow.blur")) {
        const std::string key = mappedKey(cfg, "shadow.blur");
        const float blur = shadow["blur"].get<float>();
        if (target->setFloatProperty(key.c_str(), blur))
            recordNumber(ctx, target, key.c_str(), blur);
    }
    if (shadow.contains("color") && isAllowed(cfg, "shadow.color")) {
        SColor c;
        if (parseColorValue(shadow["color"], c) &&
            target->setColorProperty(PropertyNames::kTextShadow, c))
            recordColor(ctx, target, PropertyNames::kTextShadow, c);
    }
}

bool applyRectObject(Control* target, Control* host, const std::string& part,
                     const nlohmann::json& rect);

void applyObject(UIContext* ctx, Control* target, const EmbeddedConfig& cfg,
                 const nlohmann::json& object, EmbeddedConfigStore& store,
                 Control* host, const std::string& prefix) {
    const PartTypeSpec* typeSpec = PartTypeRegistry::find(cfg.schema);
    std::vector<std::string> keys;
    keys.reserve(object.size());
    for (auto it = object.begin(); it != object.end(); ++it) keys.push_back(it.key());
    std::stable_sort(keys.begin(), keys.end(), [&](const std::string& a, const std::string& b) {
        const PartFieldSpec* fa = typeSpec ? PartTypeRegistry::fieldFor(*typeSpec, a) : nullptr;
        const PartFieldSpec* fb = typeSpec ? PartTypeRegistry::fieldFor(*typeSpec, b) : nullptr;
        const int oa = fa ? fa->applyOrder : 0;
        const int ob = fb ? fb->applyOrder : 0;
        if (oa != ob) return oa < ob;
        return a < b;
    });

    for (const auto& key : keys) {
        auto objIt = object.find(key);
        if (objIt == object.end()) continue;
        const nlohmann::json& value = objIt.value();
        const std::string path = prefix.empty() ? key : prefix + "." + key;
        const PartFieldSpec* fspec = typeSpec ? PartTypeRegistry::fieldFor(*typeSpec, key) : nullptr;
        std::string runtimeKey = mappedKey(cfg, path);
        if (runtimeKey == path && fspec && !fspec->runtimeKey.empty())
            runtimeKey = fspec->runtimeKey;
        {
            auto pm = cfg.propertyMap.find(path);
            if (pm != cfg.propertyMap.end()) runtimeKey = pm->second;
        }

        // CR20261203005：object 型 part 字段（首批 rect）；后续对象按目标 schema 增量。
        if (key == "rect" && value.is_object()) {
            if (pathMatches(cfg.exclude, path)) continue;
            if (!isAllowed(cfg, path)) {
                warnOnce(store, cfg, host, "field not allowed: " + path);
                continue;
            }
            bool leafExcluded = false;
            for (const char* f : {"x", "y", "w", "h"})
                if (pathMatches(cfg.exclude, path + "." + f)) leafExcluded = true;
            if (leafExcluded) {
                warnOnce(store, cfg, host, "rect leaf exclude is not supported");
                continue;
            }
            if (!applyRectObject(target, host, cfg.handle, value))
                warnOnce(store, cfg, host, "rect requires x/y/w/h numbers");
            continue;
        }
        if (key == "colors" && value.is_object()) {
            applyColors(ctx, target, cfg, value,
                        fspec ? fspec->typeRef : std::string());
            continue;
        }
        if (key == "font" && value.is_object()) {
            applyFont(ctx, target, cfg, value);
            continue;
        }
        if (key == "shadow" && value.is_object()) {
            applyShadow(ctx, target, cfg, value);
            continue;
        }
        if (key == "box-shadow" && value.is_object()) {
            applyBoxShadow(ctx, target, cfg, value, store, host);
            continue;
        }
        if (fspec && fspec->type == "char") {
            if (pathMatches(cfg.exclude, path)) continue;
            if (!isAllowed(cfg, path)) {
                warnOnce(store, cfg, host, "field not allowed: " + path);
                continue;
            }
            if (!value.is_string() || value.get<std::string>().size() > 1) {
                warnOnce(store, cfg, host, "char field must be empty or single byte: " + path);
                continue;
            }
            const std::string text = value.get<std::string>();
            const int ch = text.empty() ? static_cast<int>('*') :
                static_cast<int>(static_cast<unsigned char>(text[0]));
            if (target->setIntProperty(runtimeKey.c_str(), ch))
                recordNumber(ctx, target, runtimeKey.c_str(), static_cast<double>(ch));
            else
                warnOnce(store, cfg, host, "apply failed: " + path);
            continue;
        }
        // CR20261215001：注册表 typeRef=color 的顶层颜色字段（含 {r,g,b,a} 对象）。
        if (fspec && (fspec->type == "color" || fspec->typeRef == "#/$defs/color")) {
            if (pathMatches(cfg.exclude, path)) continue;
            if (!isAllowed(cfg, path)) {
                warnOnce(store, cfg, host, "field not allowed: " + path);
                continue;
            }
            SColor c;
            if (!parseColorValue(value, c)) {
                warnOnce(store, cfg, host, "invalid color: " + path);
                continue;
            }
            if (target->setColorProperty(runtimeKey.c_str(), c))
                recordColor(ctx, target, runtimeKey.c_str(), c);
            else
                warnOnce(store, cfg, host, "apply failed: " + path);
            continue;
        }
        if (value.is_object()) {
            warnOnce(store, cfg, host, "unsupported object field: " + path);
            continue;
        }
        if (pathMatches(cfg.exclude, path)) continue;
        if (!isAllowed(cfg, path)) {
            warnOnce(store, cfg, host, "field not allowed: " + path);
            continue;
        }
        if (!applyScalar(ctx, target, runtimeKey, value))
            warnOnce(store, cfg, host, "apply failed: " + path);
    }
}

bool applyRectObject(Control* target, Control* host, const std::string& part,
                     const nlohmann::json& rect) {
    if (!target || !rect.is_object()) return false;
    if (!rect.contains("x") || !rect.contains("y") ||
        !rect.contains("w") || !rect.contains("h")) return false;
    if (!rect["x"].is_number() || !rect["y"].is_number() ||
        !rect["w"].is_number() || !rect["h"].is_number()) return false;
    const SRect r(rect["x"].get<float>(), rect["y"].get<float>(),
                  rect["w"].get<float>(), rect["h"].get<float>());
    target->setRect(r);
    // Dialog/ConfirmPopup 的布局以宿主缓存 rect 为准；同步，避免 open/layout 覆盖 part rect。
    if (part == "confirm-button") {
        if (auto* cp = dynamic_cast<ConfirmPopup*>(host)) cp->setConfirmButtonRect(r);
    } else if (part == "cancel-button") {
        if (auto* dlg = dynamic_cast<Dialog*>(host)) dlg->setCancelButtonRect(r);
    }
    return true;
}

bool schemaMatches(const std::string& schema, Control* target) {
    if (!target) return false;
    const ControlType expected = PartTypeRegistry::controlTypeForSchema(schema);
    return expected != ControlType::None && target->getControlType() == expected;
}

Control* resolveTarget(Control* host, const EmbeddedConfig& cfg) {
    if (!host) return nullptr;
    if (!cfg.handle.empty()) {
        void* out = nullptr;
        if (host->getPtrProperty(cfg.handle.c_str(), out) && out)
            return static_cast<Control*>(out);
        return nullptr;
    }
    if (!cfg.id.empty()) {
        UIContext* ctx = host->getContext();
        if (!ctx) return nullptr;
        auto it = ctx->controlsById.find(cfg.id);
        return it == ctx->controlsById.end() ? nullptr : static_cast<Control*>(it->second);
    }
    return nullptr;
}

} // namespace

std::shared_ptr<const EmbeddedConfig> makeEmbeddedConfig(
    ControlType hostType, const std::string& key, const nlohmann::json& value) {
    const Descriptor* d = findDescriptor(hostType, key);
    if (!d) return nullptr;
    auto cfg = std::make_shared<EmbeddedConfig>();
    cfg->persist = d->persist;
    cfg->schema = d->schema;
    cfg->handle = key;
    cfg->include = d->include;
    cfg->exclude = d->exclude;
    cfg->hostForwarded = d->hostForwarded;
    cfg->propertyMap = d->propertyMap;
    cfg->lazy = d->lazy;
    cfg->value = value;
    return cfg;
}

std::shared_ptr<const EmbeddedConfig> makeComponentPartConfig(
    const std::string& partName, const std::string& schema,
    const std::string& fullTargetId, const nlohmann::json& descriptor,
    const nlohmann::json& value) {
    if (partName.empty() || schema.empty() || fullTargetId.empty()) return nullptr;
    auto cfg = std::make_shared<EmbeddedConfig>();
    cfg->persist = partName;
    cfg->schema = schema;
    cfg->id = fullTargetId;
    cfg->lazy = true;
    cfg->owned = true;
    cfg->serializable = true;
    if (descriptor.contains("include") && descriptor["include"].is_array())
        for (const auto& e : descriptor["include"])
            if (e.is_string()) cfg->include.push_back(e.get<std::string>());
    if (descriptor.contains("exclude") && descriptor["exclude"].is_array())
        for (const auto& e : descriptor["exclude"])
            if (e.is_string()) cfg->exclude.push_back(e.get<std::string>());
    if (descriptor.contains("propertyMap") && descriptor["propertyMap"].is_object())
        for (auto it = descriptor["propertyMap"].begin(); it != descriptor["propertyMap"].end(); ++it)
            if (it.value().is_string())
                cfg->propertyMap[it.key()] = it.value().get<std::string>();
    cfg->value = value;
    return cfg;
}

std::vector<EmbeddedDescriptorView> embeddedDescriptorSnapshot() {
    std::vector<EmbeddedDescriptorView> out;
    for (const auto& d : descriptors()) {
        EmbeddedDescriptorView v;
        v.host = hostName(d.host);
        v.key = d.key;
        v.schema = d.schema;
        v.persist = d.persist;
        v.include = d.include;
        v.exclude = d.exclude;
        v.hostForwarded = d.hostForwarded;
        v.propertyMap = d.propertyMap;
        v.lazy = d.lazy;
        out.push_back(std::move(v));
    }
    return out;
}

UIContext::UIContext() = default;
UIContext::~UIContext() = default;

bool UIContext::applyNestedPartConfig(
    Control* host, const std::shared_ptr<const EmbeddedConfig>& config, Control* target) {
    if (!host || !config || !target) return false;
    if (!ControlImpl::isLive(target)) return false;
    if (!schemaMatches(config->schema, target)) return false;
    if (!embeddedConfigStore) embeddedConfigStore = std::make_unique<EmbeddedConfigStore>();
    if (!themeRuntime) themeRuntime = std::make_shared<ThemeRuntime>();
    if (!config->value.is_object()) return false;
    applyObject(this, target, *config, config->value, *embeddedConfigStore, host, "");
    return true;
}

void UIContext::registerEmbeddedConfig(
    Control* host, const std::shared_ptr<const EmbeddedConfig>& config) {
    if (!host || !config) return;
    if (!embeddedConfigStore) embeddedConfigStore = std::make_unique<EmbeddedConfigStore>();
    const std::string key = config->persist.empty() ? config->handle : config->persist;
    embeddedConfigStore->configs[host][key] = config;
}

bool UIContext::applyEmbeddedConfigTo(
    Control* host, const std::shared_ptr<const EmbeddedConfig>& config,
    Control* target) {
    if (!host || !config || !target) return false;
    if (!embeddedConfigStore) embeddedConfigStore = std::make_unique<EmbeddedConfigStore>();
    if (!themeRuntime) themeRuntime = std::make_shared<ThemeRuntime>();
    if (!schemaMatches(config->schema, target)) {
        warnOnce(*embeddedConfigStore, *config, host, "target type mismatch");
        return false;
    }
    if (!config->value.is_object()) {
        warnOnce(*embeddedConfigStore, *config, host, "part value is not object");
        return false;
    }
    applyObject(this, target, *config, config->value, *embeddedConfigStore, host, "");
    return true;
}

void UIContext::applyEmbeddedConfigs(Control* host) {
    if (!host || !embeddedConfigStore) return;
    auto it = embeddedConfigStore->configs.find(host);
    if (it == embeddedConfigStore->configs.end()) return;
    if (!embeddedConfigStore->applying.insert(host).second) return;

    // 主题可能晚于 LoadLayout 应用；提前准备运行时以便记录显式值。
    if (!themeRuntime) themeRuntime = std::make_shared<ThemeRuntime>();

    // 拷贝一份，应用过程中即使注册表变化也不影响本次遍历。
    auto configs = it->second;
    for (const auto& entry : configs) {
        const auto& cfg = entry.second;
        if (!cfg) continue;
        Control* target = resolveTarget(host, *cfg);
        if (!target) {
            if (!cfg->lazy)
                warnOnce(*embeddedConfigStore, *cfg, host, "target not found");
            continue;
        }
        if (!schemaMatches(cfg->schema, target)) {
            warnOnce(*embeddedConfigStore, *cfg, host, "target type mismatch");
            continue;
        }
        if (!cfg->value.is_object()) {
            warnOnce(*embeddedConfigStore, *cfg, host, "part value is not object");
            continue;
        }
        applyObject(this, target, *cfg, cfg->value, *embeddedConfigStore, host, "");
    }
    embeddedConfigStore->applying.erase(host);
}

void UIContext::removeEmbeddedConfigs(Control* host) {
    if (!host || !embeddedConfigStore) return;
    embeddedConfigStore->configs.erase(host);
    embeddedConfigStore->applying.erase(host);
}
