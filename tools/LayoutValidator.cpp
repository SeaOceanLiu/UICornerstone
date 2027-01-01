// ============================================================================
// LayoutValidator.cpp -- 校验核心实现（设计：design/JSON_Schema_Design.md §5.2）
// Schema 子集（10 关键字）：type/required/enum/const/pattern/properties/
//   additionalProperties/oneOf/allOf/$ref（限 $defs 内 + 自引用，深度上限 32）
// ============================================================================
#include "LayoutValidator.h"
#include "ComponentValidation.h"

#include <algorithm>
#include <fstream>
#include <regex>
#include <sstream>
#include <unordered_map>

namespace uic_tools {

using json = nlohmann::json;
// 类内嵌套类型的命名空间级别名（供本 TU 自由函数使用）
using Keys   = LayoutValidator::Keys;
using Issues = LayoutValidator::Issues;

namespace {

// CR20261214003/14004：part 类型注册表（由 validateLayout 作用域设置）。
const json* g_partTypes = nullptr;

const json* findPartTypeSpec(const std::string& schema) {
    if (!g_partTypes || !g_partTypes->contains("types") ||
        !(*g_partTypes)["types"].is_array()) return nullptr;
    for (const auto& t : (*g_partTypes)["types"]) {
        if (t.is_object() && t.value("schema", std::string()) == schema) return &t;
    }
    return nullptr;
}

const json* findPartFieldSpec(const json& spec, const std::string& path) {
    if (!spec.contains("fields") || !spec["fields"].is_array()) return nullptr;
    for (const auto& f : spec["fields"])
        if (f.is_object() && f.value("path", std::string()) == path) return &f;
    return nullptr;
}

// CR20261228001：tools 侧共享校验 PartCatalog 适配器（由运行时 part-types.json 构建）。
class ToolsPartCatalog : public ui_component_validation::PartCatalog {
public:
    explicit ToolsPartCatalog(const json* roots) {
        if (!roots || !roots->contains("types") || !(*roots)["types"].is_array()) return;
        for (const auto& t : (*roots)["types"]) {
            if (!t.is_object()) continue;
            ui_component_validation::PartTypeInfo ti;
            ti.schema = t.value("schema", std::string());
            ti.root = t.value("root", false);
            ti.child = t.value("child", true);
            ti.propertyMap = t.value("propertyMap", false);
            if (ti.schema.empty()) continue;
            if (t.contains("fields") && t["fields"].is_array()) {
                for (const auto& f : t["fields"]) {
                    if (!f.is_object()) continue;
                    ui_component_validation::PartFieldInfo fi;
                    fi.path = f.value("path", std::string());
                    fi.type = f.value("type", std::string());
                    fi.typeRef = f.value("typeRef", std::string());
                    fi.runtimeKey = f.value("runtimeKey", std::string());
                    if (f.contains("enum") && f["enum"].is_array()) {
                        for (const auto& e : f["enum"])
                            if (e.is_string()) fi.enumValues.push_back(e.get<std::string>());
                    }
                    ti.fields.push_back(std::move(fi));
                }
            }
            infos_.push_back(std::move(ti));
        }
    }
    const ui_component_validation::PartTypeInfo* find(const std::string& schema) const override {
        for (const auto& t : infos_)
            if (t.schema == schema) return &t;
        return nullptr;
    }
    bool selfCheck(std::string* err = nullptr) const override {
        if (!infos_.empty()) return true;
        if (err) *err = "part-types empty";
        return false;
    }
private:
    std::vector<ui_component_validation::PartTypeInfo> infos_;
};

bool partTypeHasField(const json& spec, const std::string& path) {
    return findPartFieldSpec(spec, path) != nullptr;
}

bool partTypeBool(const json& spec, const char* key) {
    return spec.is_object() && spec.value(key, false);
}

bool partFieldPathMatches(const json& spec, const std::string& path) {
    if (path == "rect") return true;   // 兼容 v4 的 exclude:["rect"] 写法
    if (!spec.contains("fields") || !spec["fields"].is_array()) return false;
    for (const auto& f : spec["fields"]) {
        if (!f.is_object()) continue;
        const std::string fp = f.value("path", std::string());
        if (fp.empty()) continue;
        if (path == fp) return true;
        if (path.size() > fp.size() && path.compare(0, fp.size(), fp) == 0 &&
            path[fp.size()] == '.') return true;
    }
    return false;
}

// 结构性容器键白名单：跨控件出现、内部结构由专用分支处理，不做控件级未知键检查
// （children 下钻控件、items/menus 走数据节点校验、events/bind/template/actors 动态或嵌套描述；
//   flowWeight/anchor/grid/row/col 等为布局子属性——写在任意子控件上、由父 panel 布局引擎解释）
const std::set<std::string>& structuralKeys() {
    static const std::set<std::string> kSet = {
        "children", "items", "menus", "events",
        "actors", "bind", "template", "luotiAni", "colors", "titleBar",
        "confirmButton", "cancelButton", "range", "presets",
        "flowWeight", "anchor", "anchorOffset", "grid",
        "row", "col", "rowSpan", "colSpan",
    };
    return kSet;
}

// 动态语法节点键（决策 4.5）：整节点跳过
bool isDynamicNodeKey(const std::string& key) {
    return key == "components" || key == "template" || key == "bind";
}

// 占位符值 {{xxx}} 通配合法（决策 4.5）
bool isPlaceholderValue(const json& v) {
    if (!v.is_string()) return false;
    const std::string s = v.get<std::string>();
    return s.size() >= 4 && s.rfind("{{", 0) == 0 && s.rfind("}}") == s.size() - 2;
}

int g_depth = 0;
constexpr int kMaxDepth = 32;
bool depthExceeded() { return g_depth >= kMaxDepth; }
struct DepthGuard {
    bool exceeded_;
    DepthGuard() : exceeded_(++g_depth > kMaxDepth) {}
    ~DepthGuard() { --g_depth; }
};

void addIssue(Issues& out, Level lv, const std::string& ptr, const std::string& msg) {
    out.push_back({ptr, lv, msg});
}

// ── JSON 值类型 vs schema type 关键字 ──
bool typeMatches(const json& v, const std::string& t) {
    if (t == "string")  return v.is_string();
    if (t == "boolean") return v.is_boolean();
    if (t == "array")   return v.is_array();
    if (t == "object")  return v.is_object();
    if (t == "number")  return v.is_number();
    if (t == "integer") return v.is_number_integer() || v.is_number_unsigned();
    return true; // 未知类型关键字不判错（子集外交由 Schema 合法性阶段约束）
}

std::string typeName(const json& v) {
    if (v.is_string())  return "string";
    if (v.is_boolean()) return "boolean";
    if (v.is_array())   return "array";
    if (v.is_object())  return "object";
    if (v.is_number_integer() || v.is_number_unsigned()) return "integer";
    if (v.is_number_float())  return "number";
    if (v.is_null())    return "null";
    return "unknown";
}

// 颜色："#RRGGBB[AA]" 字符串 或 {r,g,b,a} 对象
bool isColorValue(const json& v) {
    if (isPlaceholderValue(v)) return true;
    if (v.is_string()) {
        static const std::regex re("^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$");
        return std::regex_match(v.get<std::string>(), re);
    }
    if (v.is_object()) {
        for (const char* k : {"r", "g", "b"}) {
            if (!v.contains(k)) return false;
            const auto& x = v.at(k);
            if (!(x.is_number_integer() || x.is_number_unsigned())) return false;
            const long long n = x.is_number_unsigned()
                ? static_cast<long long>(x.get<unsigned long long>()) : x.get<long long>();
            if (n < 0 || n > 255) return false;
        }
        if (v.contains("a")) {
            const auto& x = v.at("a");
            if (!(x.is_number_integer() || x.is_number_unsigned())) return false;
            const long long n = x.is_number_unsigned()
                ? static_cast<long long>(x.get<unsigned long long>()) : x.get<long long>();
            if (n < 0 || n > 255) return false;
        }
        return true; // a 可选
    }
    return false;
}

// 收集一个 def 的有效属性键（含 allOf $ref 展开，深度 2 层足够：def→common）
Keys collectDefPropsInto(const json& defs, const json& def, int depth = 0) {
    Keys out;
    if (depth > 4 || !def.is_object()) return out;
    if (def.contains("properties") && def["properties"].is_object()) {
        for (auto it = def["properties"].begin(); it != def["properties"].end(); ++it)
            out.insert(it.key());
    }
    if (def.contains("allOf") && def["allOf"].is_array()) {
        for (const auto& sub : def["allOf"]) {
            if (!sub.is_object() || !sub.contains("$ref")) continue;
            const std::string ref = sub["$ref"].get<std::string>();
            static const std::string kPrefix = "#/$defs/";
            if (ref.rfind(kPrefix, 0) == 0) {
                const std::string name = ref.substr(kPrefix.size());
                if (defs.contains(name)) {
                    Keys subKeys = collectDefPropsInto(defs, defs[name], depth + 1);
                    out.insert(subKeys.begin(), subKeys.end());
                }
            }
        }
    }
    return out;
}

// 在 def（含 allOf $ref 展开）中查找某属性的类型规则；未找到返回 null
json findRule(const json& defs, const json& def, const std::string& key, int depth = 0) {
    if (depth > 4 || !def.is_object()) return json();
    if (def.contains("properties") && def["properties"].is_object() &&
        def["properties"].contains(key))
        return def["properties"][key];
    if (def.contains("allOf") && def["allOf"].is_array()) {
        for (const auto& sub : def["allOf"]) {
            if (!sub.is_object() || !sub.contains("$ref")) continue;
            static const std::string kPrefix = "#/$defs/";
            const std::string ref = sub["$ref"].get<std::string>();
            if (ref.rfind(kPrefix, 0) == 0) {
                const std::string name = ref.substr(kPrefix.size());
                if (defs.contains(name)) {
                    json r = findRule(defs, defs[name], key, depth + 1);
                    if (!r.is_null()) return r;
                }
            }
        }
    }
    return json();
}

// 控件级未知键等级
Level unknownKeyLevel(bool strict) { return strict ? Level::Error : Level::Warn; }

// ── 数据节点校验（items / menus 元素：非控件，浅校验）──
void validateDataNode(const json& node, const Keys& keys, bool strict,
                      Issues& issues, const std::string& ptr) {
    DepthGuard dg;
    if (depthExceeded()) return;
    if (!node.is_object()) {
        addIssue(issues, Level::Error, ptr, "期望 object 的数据节点");
        return;
    }
    for (auto it = node.begin(); it != node.end(); ++it) {
        const std::string& k = it.key();
        if (isDynamicNodeKey(k)) continue;
        if (LayoutValidator::isUnknownKey(k, keys)) {
            addIssue(issues, unknownKeyLevel(strict), ptr + "/" + k,
                     "全局未知键（不在 PropertyNames.h）");
            continue;
        }
        // children 递归（tree items / menu 子项均经 children 嵌套）
        if ((k == "children" || k == "items") && it.value().is_array()) {
            int i = 0;
            for (const auto& child : it.value())
                validateDataNode(child, keys, strict, issues, ptr + "/" + k + "/" + std::to_string(i++));
        }
    }
}

} // namespace

// ────────────────────────── 公共 API ──────────────────────────

bool LayoutValidator::isUnknownKey(const std::string& key, const Keys& keys) {
    return keys.find(key) == keys.end();
}

Keys LayoutValidator::extractPropertyKeys(const std::string& headerPath, std::string& err) {
    Keys keys;
    std::ifstream in(headerPath);
    if (!in) { err = "无法打开 PropertyNames.h: " + headerPath; return keys; }

    // 匹配宏未展开形态：PROP_CONSTEXPR const char* kXxx = "...";（C 模式为 PROP_CONSTEXPR static，同前缀）
    static const std::regex re(
        R"re(PROP_CONSTEXPR\s+(?:inline\s+constexpr\s+|static\s+)?const\s+char\*\s+k\w+\s*=\s*"([^"]+)")re");
    std::string line;
    while (std::getline(in, line)) {
        std::smatch m;
        if (std::regex_search(line, m, re)) keys.insert(m[1].str());
    }
    if (keys.empty()) err = "未从 PropertyNames.h 提取到任何键: " + headerPath;
    return keys;
}

bool LayoutValidator::loadSchema(const std::string& schemaPath, json& out, std::string& err) {
    std::ifstream in(schemaPath);
    if (!in) { err = "无法打开 Schema 文件: " + schemaPath; return false; }
    try {
        in >> out;
    } catch (const json::parse_error& e) {
        err = std::string("Schema JSON 解析失败: ") + e.what();
        return false;
    }
    if (!out.is_object()) { err = "Schema 根必须是 object"; return false; }
    return true;
}

// CR20261203005：x-embedded-control 元校验（schema/handle-id/apply/数组/映射）
static void validateEmbeddedDescriptor(const json& ec, const json& defs,
                                       Issues& issues, const std::string& ptr) {
    if (!ec.is_object()) {
        addIssue(issues, Level::SchemaInvalid, ptr, "x-embedded-control 必须是 object");
        return;
    }
    const std::string schema = ec.value("schema", std::string());
    if (schema.empty() || !defs.contains(schema))
        addIssue(issues, Level::SchemaInvalid, ptr + "/schema",
                 "schema 缺失或未知: " + schema);
    const std::string handle = ec.value("handle", std::string());
    const std::string id = ec.value("id", std::string());
    if ((handle.empty() && id.empty()) || (!handle.empty() && !id.empty()))
        addIssue(issues, Level::SchemaInvalid, ptr, "handle/id 必须二选一");
    if (ec.contains("apply") && ec["apply"].is_string() &&
        ec["apply"].get<std::string>() != "after-create")
        addIssue(issues, Level::SchemaInvalid, ptr + "/apply", "apply 仅允许 after-create");
    if (ec.contains("ownership") && ec["ownership"].is_string() &&
        ec["ownership"].get<std::string>() != "host")
        addIssue(issues, Level::SchemaInvalid, ptr + "/ownership", "ownership 仅允许 host");
    for (const char* key : {"include", "exclude", "hostForwarded"}) {
        if (!ec.contains(key)) continue;
        if (!ec[key].is_array()) {
            addIssue(issues, Level::SchemaInvalid, ptr + "/" + key, "必须是字符串数组");
            continue;
        }
        for (const auto& v : ec[key])
            if (!v.is_string())
                addIssue(issues, Level::SchemaInvalid, ptr + "/" + key, "数组元素必须是 string");
    }
    if (ec.contains("propertyMap")) {
        if (!ec["propertyMap"].is_object()) {
            addIssue(issues, Level::SchemaInvalid, ptr + "/propertyMap", "必须是 object");
        } else {
            for (auto it = ec["propertyMap"].begin(); it != ec["propertyMap"].end(); ++it)
                if (!it.value().is_string())
                    addIssue(issues, Level::SchemaInvalid,
                             ptr + "/propertyMap/" + it.key(), "映射值必须是 string");
        }
    }
    if (ec.contains("serializable") && !ec["serializable"].is_boolean())
        addIssue(issues, Level::SchemaInvalid, ptr + "/serializable", "必须是 boolean");
    if (ec.contains("persist") && !ec["persist"].is_string())
        addIssue(issues, Level::SchemaInvalid, ptr + "/persist", "必须是 string");
}

// 递归收集 properties 键并检查注册 + $ref 目标存在性
static void validateSchemaWalk(const json& node, const Keys& keys,
                               const json* defs, Issues& issues, const std::string& ptr) {
    if (!node.is_object()) return;

    if (node.contains("x-embedded-control") && defs)
        validateEmbeddedDescriptor(node["x-embedded-control"], *defs, issues,
                                   ptr + "/x-embedded-control");

    // $defs 内每个 def 同样受检（根入口唯一可达 $defs 的路径）
    if (node.contains("$defs") && node["$defs"].is_object()) {
        for (auto it = node["$defs"].begin(); it != node["$defs"].end(); ++it)
            validateSchemaWalk(it.value(), keys, defs, issues, ptr + "/$defs/" + it.key());
    }

    if (node.contains("$ref") && node["$ref"].is_string() && defs) {
        const std::string ref = node["$ref"].get<std::string>();
        static const std::string kPrefix = "#/$defs/";
        if (ref.rfind(kPrefix, 0) == 0) {
            const std::string name = ref.substr(kPrefix.size());
            if (!defs->contains(name))
                addIssue(issues, Level::SchemaInvalid, ptr + "/$ref",
                         "$ref 目标不存在: " + ref);
        }
    }
    if (node.contains("properties") && node["properties"].is_object()) {
        for (auto it = node["properties"].begin(); it != node["properties"].end(); ++it) {
            if (LayoutValidator::isUnknownKey(it.key(), keys))
                addIssue(issues, Level::SchemaInvalid, ptr + "/properties/" + it.key(),
                         "Schema 引用未注册键: " + it.key());
            validateSchemaWalk(it.value(), keys, defs, issues, ptr + "/properties/" + it.key());
        }
    }
    for (const char* member : {"allOf", "oneOf", "items"}) {
        if (node.contains(member)) {
            const json& arr = node[member];
            if (arr.is_array()) {
                int i = 0;
                for (const auto& sub : arr)
                    validateSchemaWalk(sub, keys, defs, issues, ptr + "/" + member + "/" + std::to_string(i++));
            } else if (arr.is_object()) {
                validateSchemaWalk(arr, keys, defs, issues, ptr + "/" + member);
            }
        }
    }
}

Issues LayoutValidator::validateSchema(const json& schema, const Keys& keys) {
    Issues issues;
    if (!schema.is_object()) {
        addIssue(issues, Level::SchemaInvalid, "", "Schema 根不是 object");
        return issues;
    }
    const json* defs = schema.contains("$defs") ? &schema["$defs"] : nullptr;
    validateSchemaWalk(schema, keys, defs, issues, "");
    return issues;
}

// ── CR20261203005：x-embedded-control 递归校验 ──
static bool embeddedPathMatch(const json& arr, const std::string& path) {
    if (!arr.is_array()) return false;
    for (const auto& e : arr) {
        if (!e.is_string()) continue;
        const std::string p = e.get<std::string>();
        if (path == p) return true;
        if (path.size() > p.size() && path.compare(0, p.size(), p) == 0 &&
            path[p.size()] == '.')
            return true;
    }
    return false;
}

static bool embeddedAllowed(const json& ec, const std::string& path) {
    if (embeddedPathMatch(ec.value("exclude", json::array()), path)) return false;
    return embeddedPathMatch(ec.value("include", json::array()), path) ||
           embeddedPathMatch(ec.value("hostForwarded", json::array()), path);
}

static json resolveRuleRef(const json& defs, json rule) {
    if (rule.is_object() && rule.contains("$ref") && rule["$ref"].is_string()) {
        static const std::string kPrefix = "#/$defs/";
        const std::string ref = rule["$ref"].get<std::string>();
        if (ref.rfind(kPrefix, 0) == 0 && defs.contains(ref.substr(kPrefix.size())))
            rule = defs[ref.substr(kPrefix.size())];
    }
    return rule;
}

static void validateRuleValue(const json& v, const json& rawRule, const json& defs,
                              Issues& issues, const std::string& ptr) {
    json rule = resolveRuleRef(defs, rawRule);
    if (!rule.is_object()) return;
    if (rule.contains("x-color")) {
        if (!isColorValue(v)) addIssue(issues, Level::Error, ptr, "颜色格式非法");
        return;
    }
    if (rule.contains("oneOf") && rule["oneOf"].is_array()) {
        // font.style 等 oneOf：任一分支通过即可（这里做类型级判断）。
        for (const auto& branch : rule["oneOf"]) {
            if (!branch.is_object()) continue;
            if (branch.contains("type") && branch["type"].is_string() &&
                typeMatches(v, branch["type"].get<std::string>()))
                return;
        }
        addIssue(issues, Level::Error, ptr, "oneOf 类型不匹配");
        return;
    }
    if (rule.contains("type") && rule["type"].is_string()) {
        const std::string t = rule["type"].get<std::string>();
        if (!typeMatches(v, t)) {
            addIssue(issues, Level::Error, ptr, "期望 " + t + ", 实际 " + typeName(v));
            return;
        }
        if (t == "object" && v.is_object()) {
            const json& props = rule.contains("properties") && rule["properties"].is_object()
                ? rule["properties"] : json::object();
            if (rule.contains("required") && rule["required"].is_array()) {
                for (const auto& req : rule["required"]) {
                    if (req.is_string() && !v.contains(req.get<std::string>()))
                        addIssue(issues, Level::Error, ptr,
                                 "缺少必选字段: " + req.get<std::string>());
                }
            }
            const bool extraClosed = rule.contains("additionalProperties") &&
                                    rule["additionalProperties"].is_boolean() &&
                                    !rule["additionalProperties"].get<bool>();
            for (auto it = v.begin(); it != v.end(); ++it) {
                if (props.contains(it.key())) {
                    validateRuleValue(it.value(), props[it.key()], defs, issues,
                                      ptr + "/" + it.key());
                } else if (extraClosed) {
                    addIssue(issues, Level::Error, ptr + "/" + it.key(),
                             "object 未知字段");
                }
            }
            return;
        }
        if (t == "array" && v.is_array() && rule.contains("items")) {
            for (size_t i = 0; i < v.size(); ++i)
                validateRuleValue(v[i], rule["items"], defs, issues,
                                  ptr + "/" + std::to_string(i));
            return;
        }
        if (t == "integer" && !(v.is_number_integer() || v.is_number_unsigned())) {
            addIssue(issues, Level::Error, ptr, "期望 integer");
            return;
        }
    }
    if (v.is_number()) {
        if (rule.contains("minimum") && rule["minimum"].is_number() &&
            v.get<double>() < rule["minimum"].get<double>()) {
            addIssue(issues, Level::Error, ptr,
                     "数值小于 minimum " + std::to_string(rule["minimum"].get<double>()));
            return;
        }
        if (rule.contains("maximum") && rule["maximum"].is_number() &&
            v.get<double>() > rule["maximum"].get<double>()) {
            addIssue(issues, Level::Error, ptr,
                     "数值大于 maximum " + std::to_string(rule["maximum"].get<double>()));
            return;
        }
    }
    if (rule.contains("enum") && rule["enum"].is_array() && v.is_string()) {
        bool ok = false;
        for (const auto& e : rule["enum"])
            if (e.is_string() && e.get<std::string>() == v.get<std::string>()) { ok = true; break; }
        if (!ok) addIssue(issues, Level::Error, ptr, "枚举非法: " + v.get<std::string>());
    }
}

static void checkEmbeddedScalar(const json& v, const json& rawRule, const json& defs,
                                Issues& issues, const std::string& ptr) {
    validateRuleValue(v, rawRule, defs, issues, ptr);
}

static void validateEmbeddedColors(const json& colors, const json& ec, const json& defs,
                                   Issues& issues, const std::string& ptr,
                                   const std::string& typeRef) {
    static const char* kGroups[] = {"background", "border", "text", "text-shadow"};
    static const char* kStates[] = {"normal", "hover", "pressed", "disabled"};
    static const unsigned kStateBits[] = {1u, 2u, 4u, 8u};
    if (!colors.is_object()) {
        addIssue(issues, Level::Error, ptr, "colors 必须是 object");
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
            addIssue(issues, Level::Error, ptr + "/" + it.key(), "未知 colors 分组");
            continue;
        }
        const unsigned mask = allowedMask(it.key());
        if (mask == 0u) {
            addIssue(issues, Level::Error, ptr + "/" + it.key(),
                     "该 colors 类型不允许此分组: " + it.key());
            continue;
        }
        const std::string base = "colors." + it.key();
        const json& gv = it.value();
        if (gv.is_string()) {
            if (!(mask & 1u)) {
                addIssue(issues, Level::Error, ptr + "/" + it.key(),
                         "该 colors 分组不允许 normal 状态");
                continue;
            }
            if (!embeddedAllowed(ec, base + ".normal")) continue;
            anyProvidedAllowed = true;
            if (!isColorValue(gv))
                addIssue(issues, Level::Error, ptr + "/" + it.key(), "颜色格式非法");
            continue;
        }
        if (!gv.is_object()) {
            addIssue(issues, Level::Error, ptr + "/" + it.key(), "颜色组必须是 string/object");
            continue;
        }
        for (auto sit = gv.begin(); sit != gv.end(); ++sit) {
            int stateIdx = -1;
            for (int i = 0; i < 4; ++i)
                if (sit.key() == kStates[i]) { stateIdx = i; break; }
            if (stateIdx < 0) {
                addIssue(issues, Level::Error, ptr + "/" + it.key() + "/" + sit.key(),
                         "未知颜色状态");
                continue;
            }
            if (!(mask & kStateBits[stateIdx])) {
                addIssue(issues, Level::Error, ptr + "/" + it.key() + "/" + sit.key(),
                         "该 colors 类型不允许此状态: " + sit.key());
                continue;
            }
            if (!embeddedAllowed(ec, base + "." + sit.key())) continue;
            anyProvidedAllowed = true;
            if (!isColorValue(sit.value()))
                addIssue(issues, Level::Error, ptr + "/" + it.key() + "/" + sit.key(),
                         "颜色格式非法");
        }
    }
    if (!colors.empty() && !anyProvidedAllowed) {
        addIssue(issues, Level::Error, ptr,
                 "colors 没有任何允许字段（include/exclude）");
    }
    (void)defs;
}

static void validateEmbeddedPart(const json& v, const json& partRule, const json& defs,
                                 const Keys& keys, bool strict, Issues& issues,
                                 const std::string& ptr, bool componentPart = false) {
    if (!v.is_object()) {
        addIssue(issues, Level::Error, ptr, "内嵌部件必须是 object");
        return;
    }
    const json& ec = partRule["x-embedded-control"];
    const std::string schema = ec.value("schema", std::string());
    if (!defs.contains(schema)) {
        addIssue(issues, Level::SchemaInvalid, ptr, "x-embedded-control.schema 未知: " + schema);
        return;
    }
    const char* kRemovedHint = "scrollbar-thickness 已移除，请改用内嵌 scroll-bar.thickness（或 GetPtr SetFloat(\"thickness\")）";
    if (v.contains("scrollbar-thickness")) {
        addIssue(issues, unknownKeyLevel(strict), ptr + "/scrollbar-thickness", kRemovedHint);
    }
    if (componentPart) {
        if (!findPartTypeSpec(schema)) {
            addIssue(issues, Level::Error, ptr,
                     "part schema 不在 part 类型注册表: " + schema);
            return;
        }
        ui_component_validation::LeafPartContext ctx;
        ctx.schema = schema;
        ctx.descriptor = ec;
        ctx.legacyRectCompat = false;
        ToolsPartCatalog catalog(g_partTypes);
        std::vector<ui_component_validation::ValidationIssue> out;
        ui_component_validation::validateLeafPartValue(ctx, v, catalog, ptr, out);
        for (const auto& e : out)
            addIssue(issues, Level::Error, e.path, e.message);
        return;
    }
    const json targetDef = defs[schema];
    const json* partSpec = nullptr;
    if (componentPart) {
        partSpec = findPartTypeSpec(schema);
        if (!partSpec) {
            addIssue(issues, Level::Error, ptr,
                     "part schema 不在 part 类型注册表: " + schema);
            return;
        }
    }

    if (componentPart && schema == "image" &&
        v.contains("image") && v.contains("image-resource")) {
        addIssue(issues, Level::Error, ptr, "image 与 image-resource 互斥");
    }
    if (componentPart && schema == "check-box" &&
        v.contains("checked") && v.contains("check-state")) {
        addIssue(issues, Level::Error, ptr,
                 "checked 与 check-state 不能同时出现（check-state 优先）");
    }

    for (auto it = v.begin(); it != v.end(); ++it) {
        const std::string key = it.key();
        const std::string fptr = ptr + "/" + key;
        const json& fv = it.value();
        if (key == "scrollbar-thickness") continue;   // 已在入口给出迁移提示
        if (isPlaceholderValue(fv)) continue;   // 模板默认 parts 的 {{prop}} 允许
        if (partSpec && !partTypeHasField(*partSpec, key)) {
            addIssue(issues, Level::Error, fptr,
                     "字段不在 part 类型注册表: " + key);
            continue;
        }
        const json* fieldDef = partSpec ? findPartFieldSpec(*partSpec, key) : nullptr;
        const std::string fieldRef = fieldDef ? fieldDef->value("typeRef", std::string()) : std::string();

        // B1：组件 part 先按表项 type/typeRef/enum 校验；目标 schema 规则仅用于
        // font/shadow/box-shadow 对象子结构或兼容回退。
        if (componentPart && fieldDef) {
            const bool objectField =
                fieldRef == "#/$defs/colors-full" || fieldRef == "#/$defs/colors-input" ||
                fieldRef == "#/$defs/colors-3state" || fieldRef == "#/$defs/colors-3full" ||
                fieldRef == "#/$defs/font-spec" || fieldRef == "#/$defs/shadow" ||
                fieldRef == "#/$defs/box-shadow";
            if (!objectField && !embeddedAllowed(ec, key)) {
                addIssue(issues, Level::Error, fptr,
                         "字段不在 include ∪ hostForwarded");
                continue;
            }
            if (fieldRef == "#/$defs/color") {
                if (!isColorValue(fv))
                    addIssue(issues, Level::Error, fptr, "颜色格式非法");
                continue;
            }
            if (fieldRef == "#/$defs/align9") {
                if (!fv.is_string()) {
                    addIssue(issues, Level::Error, fptr, "alignment 必须是 string");
                } else if (!defs.contains("align9")) {
                    addIssue(issues, Level::SchemaInvalid, fptr, "align9 未定义");
                } else {
                    validateRuleValue(fv, defs["align9"], defs, issues, fptr);
                }
                continue;
            }
            if (fieldDef->contains("enum")) {
                bool ok = false;
                if (fv.is_string()) {
                    for (const auto& ev : (*fieldDef)["enum"])
                        if (ev.is_string() && ev.get<std::string>() == fv.get<std::string>()) {
                            ok = true; break;
                        }
                }
                if (!ok) addIssue(issues, Level::Error, fptr, "枚举值非法");
                continue;
            }
            const std::string ty = fieldDef->value("type", std::string());
            if (ty == "char") {
                if (!fv.is_string() || fv.get<std::string>().size() > 1)
                    addIssue(issues, Level::Error, fptr, "char 必须是空串或单字节字符");
                continue;
            }
            if (ty == "string") {
                if (!fv.is_string()) addIssue(issues, Level::Error, fptr, "期望 string");
                continue;
            }
            if (ty == "number") {
                if (!fv.is_number()) addIssue(issues, Level::Error, fptr, "期望 number");
                continue;
            }
            if (ty == "integer") {
                if (!(fv.is_number_integer() || fv.is_number_unsigned()))
                    addIssue(issues, Level::Error, fptr, "期望 integer");
                continue;
            }
            if (ty == "boolean") {
                if (!fv.is_boolean()) addIssue(issues, Level::Error, fptr, "期望 boolean");
                continue;
            }
            if (ty == "color") {
                if (!isColorValue(fv)) addIssue(issues, Level::Error, fptr, "颜色格式非法");
                continue;
            }
            // typeRef colors/font/shadow/box-shadow 继续走对象分支；
            // 其它对象字段由 target schema 兼容回退。
        }

        if (key == "colors" && fv.is_object()) {
            validateEmbeddedColors(fv, ec, defs, issues, fptr, fieldRef);
            continue;
        }
        if (key == "font" && fv.is_object()) {
            for (auto fit = fv.begin(); fit != fv.end(); ++fit) {
                const std::string fk = fit.key();
                const std::string sub = "font." + fk;
                if (isPlaceholderValue(fit.value())) continue;
                if (fk != "name" && fk != "size" && fk != "style") {
                    addIssue(issues, Level::Error, fptr + "/" + fk,
                             "font 未知字段（仅 name/size/style）");
                    continue;
                }
                if (!embeddedAllowed(ec, sub)) {
                    addIssue(issues, Level::Error, fptr + "/" + fk,
                             "字段不在 include ∪ hostForwarded");
                } else if (fk == "name" && !fit.value().is_string()) {
                    addIssue(issues, Level::Error, fptr + "/name", "font.name 必须是 string");
                } else if (fk == "size" &&
                           !(fit.value().is_number_integer() || fit.value().is_number_unsigned())) {
                    addIssue(issues, Level::Error, fptr + "/size", "font.size 必须是 integer");
                } else if (fk == "style") {
                    if (fit.value().is_array()) {
                        for (const auto& sv : fit.value())
                            if (!sv.is_string())
                                addIssue(issues, Level::Error, fptr + "/style",
                                         "font.style 数组元素必须是 string");
                    } else if (!fit.value().is_string()) {
                        addIssue(issues, Level::Error, fptr + "/style",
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
                    // $defs/shadow 仅 enabled/offset/blur；颜色用 colors.text-shadow。
                    addIssue(issues, Level::Error, fptr + "/" + sk,
                             "shadow 未知字段（仅 enabled/offset/blur）");
                    continue;
                }
                if (sk == "offset" && !sit.value().is_object()) {
                    addIssue(issues, Level::Error, fptr + "/offset",
                             "shadow.offset 必须是 object");
                    continue;
                }
                if (sk == "offset" && sit.value().is_object()) {
                    for (auto oit = sit.value().begin(); oit != sit.value().end(); ++oit) {
                        const std::string ok = oit.key();
                        const std::string op = "shadow.offset." + ok;
                        if (isPlaceholderValue(oit.value())) continue;
                        if (ok != "x" && ok != "y") {
                            addIssue(issues, Level::Error, fptr + "/offset/" + ok,
                                     "offset 未知字段（仅 x/y）");
                        } else if (!embeddedAllowed(ec, op)) {
                            addIssue(issues, Level::Error, fptr + "/offset/" + ok,
                                     "字段不在 include ∪ hostForwarded");
                        } else if (!oit.value().is_number()) {
                            addIssue(issues, Level::Error, fptr + "/offset/" + ok,
                                     "offset 分量必须是 number");
                        }
                    }
                    continue;
                }
                if (!embeddedAllowed(ec, sub)) {
                    addIssue(issues, Level::Error, fptr + "/" + sk,
                             "字段不在 include ∪ hostForwarded");
                    continue;
                }
                if (sk == "enabled" && !sit.value().is_boolean()) {
                    addIssue(issues, Level::Error, fptr + "/enabled",
                             "shadow.enabled 必须是 boolean");
                } else if (sk == "blur") {
                    if (!sit.value().is_number()) {
                        addIssue(issues, Level::Error, fptr + "/blur",
                                 "shadow.blur 必须是 number");
                    } else {
                        const double b = sit.value().get<double>();
                        if (b < 0 || b > 64)
                            addIssue(issues, Level::Error, fptr + "/blur",
                                     "shadow.blur 超出 [0,64]");
                    }
                }
            }
            continue;
        }
        if (key == "box-shadow" && fv.is_object()) {
            // CR20261214002：按原始 JSON 路径逐字段 allowlist；include:["box-shadow.color"]
            // 不应因为缺少 box-shadow 基础键而整段拒绝。
            static const char* kFields[] = {"color", "offset-x", "offset-y", "blur", "spread"};
            static const char* kStates[] = {"hover", "pressed", "disabled"};
            auto fieldPath = [](const std::string& state, const std::string& field) {
                return std::string("box-shadow.") +
                    (state.empty() ? "" : state + ".") + field;
            };
            auto anyStateFieldAllowed = [&](const std::string& state) {
                for (const char* f : kFields)
                    if (embeddedAllowed(ec, fieldPath(state, f))) return true;
                return false;
            };
            auto validateState = [&](const json& obj, const std::string& state) {
                for (const char* f : kFields) {
                    if (!obj.contains(f)) continue;
                    const std::string path = fieldPath(state, f);
                    if (!embeddedAllowed(ec, path)) continue;
                    const json& fv2 = obj[f];
                    if (isPlaceholderValue(fv2)) continue;
                    const std::string fptr = ptr + "/" + key + "/" +
                        (state.empty() ? "" : state + "/") + f;
                    if (std::string(f) == "color") {
                        if (!isColorValue(fv2))
                            addIssue(issues, Level::Error, fptr, "box-shadow.color 格式非法");
                    } else if (!fv2.is_number()) {
                        addIssue(issues, Level::Error, fptr, "box-shadow 数值字段必须是 number");
                    } else if (std::string(f) == "blur") {
                        const double v = fv2.get<double>();
                        if (v < 0 || v > 64)
                            addIssue(issues, Level::Error, fptr, "box-shadow.blur 超出 [0,64]");
                    } else if (std::string(f) == "spread" && fv2.get<double>() < 0) {
                        addIssue(issues, Level::Error, fptr, "box-shadow.spread 不能为负");
                    }
                }
                for (auto it = obj.begin(); it != obj.end(); ++it) {
                    bool known = false;
                    for (const char* f : kFields)
                        if (it.key() == f) { known = true; break; }
                    if (known) continue;
                    if (state.empty() &&
                        (it.key() == "hover" || it.key() == "pressed" || it.key() == "disabled"))
                        continue;
                    const std::string path = fieldPath(state, it.key());
                    if (embeddedAllowed(ec, path))
                        addIssue(issues, Level::Error,
                                 ptr + "/" + key + "/" +
                                     (state.empty() ? "" : state + "/") + it.key(),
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
                        addIssue(issues, Level::Error,
                                 ptr + "/" + key + "/" + stateName,
                                 "box-shadow 状态必须是 object");
                    continue;
                }
                validateState(sv, stateName);
            }
            continue;
        }
        // 优先按目标 schema 的声明键查找；仅当缺失时用 propertyMap 的别名
        // （如 Dialog button 的 text → caption）。alignment→align 是运行时映射，
        // 不能覆盖 schema 的 alignment 声明。
        json rule = findRule(defs, targetDef, key);
        if (rule.is_null() && ec.contains("propertyMap") && ec["propertyMap"].is_object() &&
            ec["propertyMap"].contains(key) && ec["propertyMap"][key].is_string()) {
            rule = findRule(defs, targetDef,
                            ec["propertyMap"][key].get<std::string>());
        }
        if (fv.is_object()) {
            if (!embeddedAllowed(ec, key)) {
                addIssue(issues, Level::Error, fptr,
                         "字段不在 include ∪ hostForwarded");
                continue;
            }
            // 原子 rect：叶子 exclude 不能半应用，strict 直接拒绝。
            if (key == "rect") {
                for (const char* f : {"x", "y", "w", "h"}) {
                    if (embeddedPathMatch(ec.value("exclude", json::array()),
                                          std::string("rect.") + f)) {
                        addIssue(issues, Level::Error, fptr + "/" + f,
                                 "rect 叶子 exclude 不支持（rect 为原子对象）");
                    }
                }
            }
            if (rule.is_null()) {
                addIssue(issues, Level::Error, fptr, "目标 schema 未定义字段");
                continue;
            }
            validateRuleValue(fv, rule, defs, issues, fptr);
            continue;
        }
        if (!embeddedAllowed(ec, key)) {
            addIssue(issues, Level::Error, fptr, "字段不在 include ∪ hostForwarded");
            continue;
        }
        if (rule.is_null()) {
            addIssue(issues, Level::Error, fptr, "目标 schema 未定义字段");
            continue;
        }
        checkEmbeddedScalar(fv, rule, defs, issues, fptr);
    }
    (void)strict;
    (void)keys;
}

// ── 控件对象校验 ──
// componentNames：顶层 components 定义的组件名（实例 type=组件名 → 动态机制，跳过）
static void validateControl(const json& ctrl, const json& defs, const Keys& keys,
                            bool strict, Issues& issues, const std::string& ptr,
                            const Keys& componentNames) {
    DepthGuard dg;
    if (depthExceeded()) {
        addIssue(issues, Level::Warn, ptr, "嵌套深度超上限，停止下钻（上限 32）");
        return;
    }
    if (!ctrl.is_object()) {
        addIssue(issues, Level::Error, ptr, "控件定义必须是 object");
        return;
    }

    // required: type（决策：全部控件 type 必填）
    if (!ctrl.contains("type") || !ctrl.at("type").is_string()) {
        addIssue(issues, Level::Error, ptr + "/type", "缺少必选字段 type（string）");
        return;
    }
    const std::string type = ctrl.at("type").get<std::string>();
    if (componentNames.count(type)) return;  // 组件实例（决策 4.5 动态机制，宽松放行）
    if (!defs.contains(type)) {
        addIssue(issues, Level::Error, ptr + "/type", "未知控件类型: " + type);
        return;
    }
    const json def = defs[type];

    // 有效属性集 = 本控件 properties ∪ allOf 展开(common)
    Keys valid = collectDefPropsInto(defs, def);

    for (auto it = ctrl.begin(); it != ctrl.end(); ++it) {
        const std::string& k = it.key();
        const json& v = it.value();
        const std::string kPtr = ptr + "/" + k;

        if (k == "type") continue;
        if (isDynamicNodeKey(k)) continue;                       // 决策 4.5
        if (isPlaceholderValue(v)) continue;                     // {{占位符}}

        // CR20261230002：旧宿主/独立条 scrollbar-thickness 严格拒绝并给出迁移提示
        if (k == "scrollbar-thickness") {
            addIssue(issues, unknownKeyLevel(strict), kPtr,
                     "scrollbar-thickness 已移除，请改用内嵌 scroll-bar.thickness（或 GetPtr SetFloat(\"thickness\")）");
            continue;
        }

        // 双层防御第一层：全局未知键
        if (LayoutValidator::isUnknownKey(k, keys)) {
            addIssue(issues, unknownKeyLevel(strict), kPtr,
                     "全局未知键（不在 PropertyNames.h）");
            continue;
        }

        // CR20261223001：TabControl tabs[] 元素槽控件键（schema 声明为 object；元素宽松校验但显式类型错误须报错）
        if (type == "tab-control" && k == "tabs" && v.is_array()) {
            int ti = 0;
            for (const auto& tj : v) {
                const std::string tPtr = kPtr + "/" + std::to_string(ti++);
                if (!tj.is_object()) continue;
                for (const char* slotKey : {"leadingControl", "trailingControl"}) {
                    if (tj.contains(slotKey) && !tj[slotKey].is_object())
                        addIssue(issues, Level::Error, tPtr + "/" + slotKey,
                                 "期望 object, 实际 " + typeName(tj[slotKey]));
                }
            }
            continue;
        }

        // 结构性容器：children 下钻控件；其余(items/menus/events/actors…)浅处理
        if (structuralKeys().count(k)) {
            if (k == "children" && v.is_array()) {
                int i = 0;
                for (const auto& child : v)
                    validateControl(child, defs, keys, strict, issues,
                                    kPtr + "/" + std::to_string(i++), componentNames);
            } else if ((k == "items" || k == "menus") && v.is_array()) {
                int i = 0;
                for (const auto& node : v)
                    validateDataNode(node, keys, strict, issues,
                                     kPtr + "/" + std::to_string(i++));
            }
            continue;
        }

        // 双层防御第二层：控件级未知键（已注册但非本控件所有）
        if (!valid.count(k)) {
            addIssue(issues, unknownKeyLevel(strict), kPtr,
                     "控件级未知键（type=" + type + " 不支持此属性）");
            continue;
        }

        // 类型 / 枚举 / const / pattern 校验（Schema 子集解释器；$ref/allOf 展开一层）
        json rule = findRule(defs, def, k);
        if (rule.is_null()) continue;
        if (rule.is_object() && rule.contains("$ref") && rule["$ref"].is_string()) {
            static const std::string kRefPrefix = "#/$defs/";
            const std::string ref = rule["$ref"].get<std::string>();
            if (ref.rfind(kRefPrefix, 0) == 0) {
                const std::string name = ref.substr(kRefPrefix.size());
                if (defs.contains(name)) rule = defs[name];
            }
        }
        if (!rule.is_object()) continue;
        if (rule.contains("x-embedded-control")) {
            validateEmbeddedPart(v, rule, defs, keys, strict, issues, kPtr);
            continue;
        }
        if (rule.contains("x-color")) {
            if (!isColorValue(v))
                addIssue(issues, Level::Error, kPtr, "颜色格式非法（#RRGGBB[AA] 或 {r,g,b,a}）");
            continue;
        }
        if (rule.contains("type") && rule["type"].is_string()) {
            const std::string t = rule["type"].get<std::string>();
            if (!typeMatches(v, t)) {
                addIssue(issues, Level::Error, kPtr,
                         "期望 " + t + ", 实际 " + typeName(v));
                continue;
            }
        }
        if (v.is_number()) {
            if (rule.contains("minimum") && rule["minimum"].is_number() &&
                v.get<double>() < rule["minimum"].get<double>()) {
                addIssue(issues, Level::Error, kPtr,
                         "数值小于 minimum " + std::to_string(rule["minimum"].get<double>()));
                continue;
            }
            if (rule.contains("maximum") && rule["maximum"].is_number() &&
                v.get<double>() > rule["maximum"].get<double>()) {
                addIssue(issues, Level::Error, kPtr,
                         "数值大于 maximum " + std::to_string(rule["maximum"].get<double>()));
                continue;
            }
        }
        if (rule.contains("enum") && rule["enum"].is_array() && v.is_string()) {
            bool ok = false;
            for (const auto& e : rule["enum"])
                if (e.is_string() && e.get<std::string>() == v.get<std::string>()) { ok = true; break; }
            if (!ok)
                addIssue(issues, Level::Error, kPtr,
                         "枚举非法: \"" + v.get<std::string>() + "\"");
            continue;
        }
        if (rule.contains("const")) {
            if (rule["const"] != v)
                addIssue(issues, Level::Error, kPtr, "const 不匹配");
            continue;
        }
        if (rule.contains("pattern") && rule["pattern"].is_string() && v.is_string()) {
            try {
                static std::unordered_map<std::string, std::regex> cache;
                auto itc = cache.find(rule["pattern"].get<std::string>());
                if (itc == cache.end())
                    itc = cache.emplace(rule["pattern"].get<std::string>(),
                                        std::regex(rule["pattern"].get<std::string>())).first;
                if (!std::regex_match(v.get<std::string>(), itc->second))
                    addIssue(issues, Level::Error, kPtr, "不匹配 pattern");
            } catch (const std::regex_error&) { /* Schema 正则非法：合法性阶段不查 pattern，此处静默 */ }
        }
    }
}

// ── CR20261211003：组件定义/实例 parts 校验 ──
static bool validComponentPartToken(const std::string& s) {
    if (s.empty()) return false;
    return s.find('.') == std::string::npos && s.find("__") == std::string::npos &&
           s.find('/') == std::string::npos && s.find('\\') == std::string::npos;
}

static void validateComponentInstances(const json& node, const json& components,
                                       const json& defs, const Keys& keys,
                                       bool strict, Issues& issues,
                                       const std::string& ptr,
                                       int depth = 0,
                                       const std::vector<std::string>& ancestors = {});

static void validateComponentPartsValue(const json& partsVal, const std::string& owner,
                                        const json& components, const json& defs,
                                        const Keys& keys, bool strict, Issues& issues,
                                        const std::string& ptr, int depth,
                                        const std::vector<std::string>& ancestors) {
    if (depth > 8) {
        addIssue(issues, Level::Error, ptr, "嵌套组件部件深度超过 8");
        return;
    }
    if (!partsVal.is_object()) {
        addIssue(issues, Level::Error, ptr, "嵌套 parts 必须是 object");
        return;
    }
    if (std::find(ancestors.begin(), ancestors.end(), owner) != ancestors.end()) {
        addIssue(issues, Level::Error, ptr, "组件部件递归循环: " + owner);
        return;
    }
    if (!components.contains(owner) || !components[owner].is_object()) {
        addIssue(issues, Level::Error, ptr, "目标组件不存在: " + owner);
        return;
    }
    const json& partsDef = components[owner].contains("parts") &&
        components[owner]["parts"].is_object()
        ? components[owner]["parts"] : json::object();

    for (auto it = partsVal.begin(); it != partsVal.end(); ++it) {
        const std::string pp = ptr + "/" + it.key();
        if (!validComponentPartToken(it.key()))
            addIssue(issues, Level::Error, pp, "part 名称必须是单 token（无 . / __ / 路径）");
        if (!partsDef.contains(it.key())) {
            // R1：结构 orphan 是 Error；运行时 target missing 才走 Warning。
            addIssue(issues, Level::Error, pp, "嵌套 part 未在组件定义中声明");
            continue;
        }
        if (!it.value().is_object()) {
            addIssue(issues, Level::Error, pp, "part 值必须是 object");
            continue;
        }
        const json& pd = partsDef[it.key()];
        const std::string schema = pd.value("schema", std::string());
        const bool componentTarget = components.contains(schema) &&
            components[schema].is_object();
        if (componentTarget) {
            for (auto vit = it.value().begin(); vit != it.value().end(); ++vit) {
                if (vit.key() != "parts")
                    addIssue(issues, Level::Error, pp + "/" + vit.key(),
                             "组件目标 part 只允许 parts 字段");
            }
            if (!it.value().contains("parts")) continue;   // {} / 仅空对象按 no-op
            const json& nested = it.value()["parts"];
            if (!nested.is_object()) {
                addIssue(issues, Level::Error, pp + "/parts", "parts 必须是 object");
                continue;
            }
            std::vector<std::string> next = ancestors;
            next.push_back(owner);
            validateComponentPartsValue(nested, schema, components, defs, keys, strict,
                                        issues, pp + "/parts", depth + 1, next);
        } else {
            if (it.value().contains("parts")) {
                addIssue(issues, Level::Error, pp + "/parts",
                         "叶/根 part 值不允许 parts");
                continue;
            }
            json fake = json::object();
            fake["x-embedded-control"] = pd;
            validateEmbeddedPart(it.value(), fake, defs, keys, strict, issues, pp, true);
        }
    }
}

static void validateComponentDefinitions(const json& components, const json& defs,
                                         const Keys& keys, bool strict, Issues& issues) {
    if (!components.is_object()) {
        addIssue(issues, Level::Error, "/components", "components 必须是 object");
        return;
    }
    for (auto cit = components.begin(); cit != components.end(); ++cit) {
        const std::string base = "/components/" + cit.key();
        const json& def = cit.value();
        if (!def.is_object()) {
            addIssue(issues, Level::Error, base, "组件定义必须是 object");
            continue;
        }
        if (def.contains("props")) {
            if (!def["props"].is_object()) {
                addIssue(issues, Level::Error, base + "/props", "props 必须是 object");
            } else {
                for (auto pit = def["props"].begin(); pit != def["props"].end(); ++pit) {
                    if (!pit.value().is_object() || !pit.value().contains("type") ||
                        !pit.value()["type"].is_string()) {
                        addIssue(issues, Level::Error, base + "/props/" + pit.key(),
                                 "prop 必须是含 string type 的 object");
                    }
                }
            }
        }
        if (!def.contains("template") || !def["template"].is_object()) {
            addIssue(issues, Level::Error, base + "/template", "template 必须是 object");
            continue;
        }
        const json& tmplCheck = def["template"];
        const std::string templateRootType = tmplCheck.value("type", std::string());
        if (templateRootType != "panel") {
            addIssue(issues, Level::Error, base + "/template/type",
                     "组件模板根仅支持 panel；非容器根请使用透明 Panel 包装后作为模板根");
        }
        // R4：组件模板内的默认嵌套 parts 也走实例校验；以当前组件名为祖先，
        // 目标组件（如 A）使用自己的 parts 表递归。
        validateComponentInstances(def["template"], components, defs, keys, strict,
                                   issues, base + "/template", 0, {cit.key()});
        if (!def.contains("parts")) continue;
        if (!def["parts"].is_object()) {
            addIssue(issues, Level::Error, base + "/parts", "parts 必须是 object");
            continue;
        }
        // 模板直接子控件 id -> type（parts.id 只能指向直接子控件，且 schema 必须匹配）
        std::unordered_map<std::string, std::string> directChildren;
        const json& tmpl = def["template"];
        const std::string templateType = templateRootType;
        if (tmpl.contains("children") && tmpl["children"].is_array()) {
            int ci = 0;
            for (const auto& ch : tmpl["children"]) {
                if (ch.is_object() && ch.contains("id") && ch["id"].is_string()) {
                    const std::string cid = ch["id"].get<std::string>();
                    const std::string ctype = ch.value("type", std::string());
                    if (cid == "$root") {
                        addIssue(issues, Level::Error,
                                 base + "/template/children/" + std::to_string(ci) + "/id",
                                 "组件模板直接子控件 id 不能使用 $root");
                    }
                    directChildren[cid] = ctype;
                }
                ++ci;
            }
        }
        std::unordered_map<std::string, std::string> targetIds;   // id -> part 名，查重复目标
        for (auto pit = def["parts"].begin(); pit != def["parts"].end(); ++pit) {
            const std::string pp = base + "/parts/" + pit.key();
            if (!validComponentPartToken(pit.key()) || pit.key() == "$root")
                addIssue(issues, Level::Error, pp,
                         "part 名称必须是单 token（无 . / __ / 路径），且不能使用 $root");
            if (!pit.value().is_object()) {
                addIssue(issues, Level::Error, pp, "part 定义必须是 object");
                continue;
            }
            const json& pd = pit.value();
            const std::string id = pd.value("id", std::string());
            const std::string schema = pd.value("schema", std::string());
            const bool isRootTarget = (id == "$root");
            if (isRootTarget) {
                if (targetIds.count("$root"))
                    addIssue(issues, Level::Error, pp + "/id",
                             "同一模板多个 part 指向同一根目标: $root");
                else
                    targetIds["$root"] = pit.key();
            } else if (validComponentPartToken(id)) {
                if (targetIds.count(id))
                    addIssue(issues, Level::Error, pp + "/id",
                             "同一模板多个 part 指向同一 id: " + id);
                else
                    targetIds[id] = pit.key();
            }
            if (!isRootTarget) {
                if (!validComponentPartToken(id))
                    addIssue(issues, Level::Error, pp + "/id",
                             "id 必须是单 token（无 . / __ / 路径）");
                else if (!directChildren.count(id))
                    addIssue(issues, Level::Error, pp + "/id",
                             "id 不是模板直接子控件: " + id);
            }

            const bool componentTarget = components.contains(schema) &&
                components[schema].is_object();
            const json* spec = componentTarget ? nullptr : findPartTypeSpec(schema);
            if (componentTarget) {
                if (isRootTarget)
                    addIssue(issues, Level::Error, pp + "/id",
                             "组件目标 part 不能使用 $root");
                if (pd.contains("include"))
                    addIssue(issues, Level::Error, pp + "/include",
                             "组件目标 part 不允许 include");
                if (pd.contains("exclude"))
                    addIssue(issues, Level::Error, pp + "/exclude",
                             "组件目标 part 不允许 exclude");
                if (pd.contains("propertyMap"))
                    addIssue(issues, Level::Error, pp + "/propertyMap",
                             "组件目标 part 不允许 propertyMap");
                if (validComponentPartToken(id) && directChildren.count(id)) {
                    const std::string targetType = directChildren[id];
                    if (targetType != schema)
                        addIssue(issues, Level::Error, pp + "/schema",
                                 "schema 与目标组件类型不匹配: " + schema + " vs " + targetType);
                }
            } else if (!spec) {
                addIssue(issues, Level::Error, pp + "/schema",
                         "schema 必须是注册表叶类型或已知组件名: " + schema);
            } else if (isRootTarget) {
                if (!partTypeBool(*spec, "root"))
                    addIssue(issues, Level::Error, pp + "/id",
                             "该 schema 不允许作为模板根 part: " + schema);
                if (schema != "panel" || templateType != "panel")
                    addIssue(issues, Level::Error, pp + "/schema",
                             "根 part 的 schema 与模板根必须都是 panel: " +
                                 schema + " vs " + templateType);
                if (!defs.contains(schema))
                    addIssue(issues, Level::Error, pp + "/schema", "schema 未知: " + schema);
            } else {
                if (!partTypeBool(*spec, "child"))
                    addIssue(issues, Level::Error, pp + "/id",
                             "该 schema 不允许作为直接子 part: " + schema);
                if (!defs.contains(schema))
                    addIssue(issues, Level::Error, pp + "/schema", "schema 未知: " + schema);
                else if (validComponentPartToken(id) && directChildren.count(id)) {
                    const std::string targetType = directChildren[id];
                    if (targetType != schema)
                        addIssue(issues, Level::Error, pp + "/schema",
                                 "schema 与目标控件类型不匹配: " + schema + " vs " + targetType);
                }
            }
            if (!componentTarget) {
                for (const char* key : {"include", "exclude"}) {
                    if (!pd.contains(key)) continue;
                    if (!pd[key].is_array()) {
                        addIssue(issues, Level::Error, pp + "/" + key, "必须是字符串数组");
                    } else {
                        for (const auto& e : pd[key])
                            if (!e.is_string())
                                addIssue(issues, Level::Error, pp + "/" + key,
                                         "数组元素必须是 string");
                    }
                }
                if (spec) {
                    for (const char* key : {"include", "exclude"}) {
                        if (!pd.contains(key) || !pd[key].is_array()) continue;
                        for (const auto& e : pd[key]) {
                            if (!e.is_string()) continue;
                            if (!partFieldPathMatches(*spec, e.get<std::string>()))
                                addIssue(issues, Level::Error, pp + "/" + key,
                                         "include/exclude 字段不在 part 类型表: " +
                                             e.get<std::string>());
                        }
                    }
                }
                if (pd.contains("propertyMap")) {
                    if (!pd["propertyMap"].is_object()) {
                        addIssue(issues, Level::Error, pp + "/propertyMap", "必须是 object");
                    } else {
                        if (spec && !partTypeBool(*spec, "propertyMap"))
                            addIssue(issues, Level::Error, pp + "/propertyMap",
                                     "该 schema 不允许 propertyMap");
                        for (auto mit = pd["propertyMap"].begin(); mit != pd["propertyMap"].end(); ++mit)
                            if (!mit.value().is_string())
                                addIssue(issues, Level::Error, pp + "/propertyMap/" + mit.key(),
                                         "映射值必须是 string");
                    }
                }
            }
        }
    }
}

static void validateComponentInstances(const json& node, const json& components,
                                       const json& defs, const Keys& keys,
                                       bool strict, Issues& issues,
                                       const std::string& ptr, int depth,
                                       const std::vector<std::string>& ancestors) {
    if (!node.is_object()) return;
    if (node.contains("type") && node["type"].is_string()) {
        const std::string type = node["type"].get<std::string>();
        const bool isComponent = components.contains(type) && components[type].is_object();
        if (isComponent && node.contains("parts")) {
            if (!node["parts"].is_object()) {
                addIssue(issues, Level::Error, ptr + "/parts", "实例 parts 必须是 object");
            } else {
                validateComponentPartsValue(node["parts"], type, components, defs,
                                            keys, strict, issues, ptr + "/parts",
                                            depth, ancestors);
            }
        } else if (!isComponent && node.contains("parts")) {
            addIssue(issues, Level::Error, ptr + "/parts", "普通控件不允许 parts");
        }
    }
    if (node.contains("children") && node["children"].is_array()) {
        int i = 0;
        for (const auto& ch : node["children"])
            validateComponentInstances(ch, components, defs, keys, strict, issues,
                                       ptr + "/children/" + std::to_string(i++),
                                       depth, ancestors);
    }
}

Issues LayoutValidator::validateLayout(const json& layout, const json& schema,
                                       const Keys& keys, bool strict,
                                       const json& partTypes) {
    struct PartTypesScope {
        const json* old;
        explicit PartTypesScope(const json* p) : old(g_partTypes) { g_partTypes = p; }
        ~PartTypesScope() { g_partTypes = old; }
    } partTypesScope(&partTypes);
    Issues issues;
    if (!layout.is_object()) {
        addIssue(issues, Level::Error, "", "布局根必须是 object");
        return issues;
    }
    const json defs = schema.value("$defs", json::object());
    const json components = layout.contains("components") && layout["components"].is_object()
        ? layout["components"] : json::object();

    // 收集组件名（components 定义键）——实例 type=组件名的节点跳过严格校验（决策 4.5）
    Keys componentNames;
    for (auto it = components.begin(); it != components.end(); ++it)
        componentNames.insert(it.key());
    if (layout.contains("components"))
        validateComponentDefinitions(layout["components"], defs, keys, strict, issues);

    for (auto it = layout.begin(); it != layout.end(); ++it) {
        const std::string& k = it.key();
        const json& v = it.value();
        if (isDynamicNodeKey(k)) continue;                       // components/template/bind
        if (LayoutValidator::isUnknownKey(k, keys)) {
            addIssue(issues, unknownKeyLevel(strict), "/" + k, "全局未知键（不在 PropertyNames.h）");
            continue;
        }
        if ((k == "controls" || k == "dialogs") && v.is_array()) {
            int i = 0;
            for (const auto& ctl : v) {
                const std::string cptr = "/" + k + "/" + std::to_string(i++);
                validateControl(ctl, defs, keys, strict, issues, cptr, componentNames);
                validateComponentInstances(ctl, components, defs, keys, strict, issues, cptr);
            }
        }
        // 其余顶层成员（theme/layouts/viewport/resourceProviders…）一期放行（§9 语法层 only）
    }
    return issues;
}

} // namespace uic_tools
