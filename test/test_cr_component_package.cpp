// CR20261228001：实例级组件包独立加载、可选映射表与布局解析集成（标准 C++ 测试）
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "nlohmann/json.hpp"
#include "../src/ComponentHash.h"
#include "../src/ComponentPackageAPIInternal.h"
#include "../src/ComponentPackageStore.h"
#include "PartTypeRegistry.h"
#include "../src/ComponentValidation.h"
#include "../src/Sha256.h"
#include "../src/StrictJson.h"
#include "UICornerstoneAPI.h"
#include "TestInstance.h"
#include "TestUtils.h"

using namespace std;
using json = nlohmann::json;

namespace {

int g_pass = 0;
int g_fail = 0;
bool g_done = false;
int g_frame = 0;

#define CHECK(cond, msg) do { \
    if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
    else { ++g_fail; printf("FAIL %s\n", msg); } \
} while (0)

UIComponentResultHandle loadPkg(const string& text, const char* id = nullptr,
                                const char* ver = nullptr) {
    return UICornerstone_LoadComponentPackage(g_uiInstance, text.c_str(), id, ver);
}
UIComponentResultHandle loadMap(const string& text) {
    return UICornerstone_BindComponentMap(g_uiInstance, text.c_str());
}
void freeRes(UIComponentResultHandle h) { UICornerstone_FreeComponentResult(h); }
int resStatus(UIComponentResultHandle h) { return UICornerstone_ComponentResult_GetStatus(h); }
int resCode(UIComponentResultHandle h) { return UICornerstone_ComponentResult_GetErrorCode(h); }
int resIdem(UIComponentResultHandle h) { return UICornerstone_ComponentResult_GetIdempotent(h); }
string resStr(UIComponentResultHandle h, int field) {
    const char* p = UICornerstone_ComponentResult_GetString(h, field);
    return p ? string(p) : string();
}
string controlCaption(const char* id) {
    char buf[256] = {0};
    int len = 0;
    auto h = UICornerstone_FindControl(g_uiInstance, id);
    if (h) UICornerstone_GetString(g_uiInstance, h, "caption", buf, sizeof(buf), &len);
    return string(buf);
}
string firstDiagPath(UIComponentResultHandle h) {
    const UIComponentDiagnostic* d = UICornerstone_ComponentResult_GetDiagnostic(h, 0);
    return d && d->path ? string(d->path) : string();
}
string firstDiagMsg(UIComponentResultHandle h) {
    const UIComponentDiagnostic* d = UICornerstone_ComponentResult_GetDiagnostic(h, 0);
    return d && d->message ? string(d->message) : string();
}
bool hasDiag(UIComponentResultHandle h, int code) {
    int n = UICornerstone_ComponentResult_GetDiagnosticCount(h);
    for (int i = 0; i < n; ++i) {
        const UIComponentDiagnostic* d = UICornerstone_ComponentResult_GetDiagnostic(h, i);
        if (d && d->code == code) return true;
    }
    return false;
}
bool hasDiagPath(UIComponentResultHandle h, int code, const string& pathSub) {
    int n = UICornerstone_ComponentResult_GetDiagnosticCount(h);
    for (int i = 0; i < n; ++i) {
        const UIComponentDiagnostic* d = UICornerstone_ComponentResult_GetDiagnostic(h, i);
        if (d && d->code == code && d->path && string(d->path).find(pathSub) != string::npos)
            return true;
    }
    return false;
}
void expectFail(const string& text, int expectCode, const char* label) {
    auto h = loadPkg(text);
    const char* ps = h ? UICornerstone_ComponentResult_GetString(h, UI_COMPONENT_RESULT_PACKAGE) : nullptr;
    const char* pv = h ? UICornerstone_ComponentResult_GetString(h, UI_COMPONENT_RESULT_PACKAGE_VERSION) : nullptr;
    const char* hh = h ? UICornerstone_ComponentResult_GetString(h, UI_COMPONENT_RESULT_CONTENT_HASH) : nullptr;
    bool ok = h && ps && pv && hh && resStatus(h) == 0 && resCode(h) == expectCode &&
          UICornerstone_ComponentResult_GetDiagnosticCount(h) >= 1 &&
          ps[0] == '\0' && pv[0] == '\0' && hh[0] == '\0';
    if (ok) {
        const UIComponentDiagnostic* d = UICornerstone_ComponentResult_GetDiagnostic(h, 0);
        ok = d && d->severity == UI_COMPONENT_DIAG_ERROR && d->code == expectCode;
    }
    CHECK(ok, label);
    freeRes(h);
}
json baseComponents() {
    json comps;
    comps["Badge"] = {
        {"props", {{"label", {{"type", "string"}, {"default", "Hi"}}}}},
        {"parts", {{"txt", {{"id", "txt"}, {"schema", "label"},
                            {"include", {"caption", "colors"}}}}}},
        {"template", {
            {"type", "panel"},
            {"rect", {{"x", 0}, {"y", 0}, {"w", 120}, {"h", 30}}},
            {"children", json::array({
                {{"type", "label"}, {"id", "txt"}, {"rect", {{"x", 0}, {"y", 0}, {"w", 120}, {"h", 30}}},
                 {"caption", "{{label}}"}}
            })}
        }}
    };
    comps["Card"] = {
        {"parts", {{"badge", {{"id", "badge"}, {"schema", "Badge"}}}}},
        {"template", {
            {"type", "panel"},
            {"rect", {{"x", 0}, {"y", 0}, {"w", 240}, {"h", 60}}},
            {"children", json::array({
                {{"type", "Badge"}, {"id", "badge"},
                 {"rect", {{"x", 0}, {"y", 0}, {"w", 240}, {"h", 60}}},
                 {"label", "CardBadge"}}
            })}
        }}
    };
    return comps;
}
string makePkg(const string& id, const string& ver, const json& comps,
               const string& format = "cornerstone.components",
               const json& version = 1) {
    json j;
    j["format"] = format;
    j["version"] = version;
    j["meta"] = {{"id", id}, {"version", ver}};
    j["components"] = comps;
    return j.dump();
}
string makeMap(const string& pkg, const string& ver, const json& map) {
    json j;
    j["format"] = "cornerstone.component-map";
    j["version"] = 1;
    j["bindings"] = json::array({{ {"package", pkg}, {"packageVersion", ver}, {"map", map} }});
    return j.dump();
}

void runChecks() {
    // ── 基础：SHA-256 / 规范化 / 严格 JSON / 名称规则 ──
    CHECK(ui_sha256::hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          "sha256 empty vector");
    CHECK(ui_sha256::hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "sha256 abc vector");
    {
        json comps = {{"Card", {{"template", {{"type", "panel"}}}}}};
        CHECK(ui_component_hash::componentContentHash(comps) ==
              "c6de6e3b8572d31f7b351ecb9ae4a043339dc833178394ab8200da8362b9f2f2",
              "componentHash golden fixture");
        json reordered = json::parse(R"({"Card":{"template":{"type":"panel"}}})");
        CHECK(ui_component_hash::canonicalJson(comps) == ui_component_hash::canonicalJson(reordered),
              "canonical json key order stable");
        json floatComps = {{"V", {{"a", 1.0}, {"b", 0.5}, {"c", -0.0}, {"d", 1}}}};
        string canon = ui_component_hash::canonicalJson(floatComps);
        CHECK(canon == "{\"V\":{\"a\":1.0,\"b\":0.5,\"c\":0.0,\"d\":1}}",
              "canonical float/int normalization golden");
        string hashA = ui_component_hash::componentContentHash(floatComps);
        CHECK(hashA.size() == 64 && hashA == ui_component_hash::componentContentHash(floatComps),
              "hash deterministic 64 hex");
        json esc = json::object();
        esc["s"] = string("a\"b\\c\n") + char(1) + "\t~\xC3\xA9";
        string escCanon = ui_component_hash::canonicalJson(esc);
        CHECK(escCanon == "{\"s\":\"a\\\"b\\\\c\\n\\u0001\\t~\xC3\xA9\"}",
              "canonical string escaping/utf8 golden");
        json exp = {{"a", 1.25}, {"b", 1e20}};
        CHECK(ui_component_hash::canonicalJson(exp) == "{\"a\":1.25,\"b\":1e20}",
              "canonical float exponent normalization golden");
        json reorderedTop = json::parse(R"({"Card":{"template":{"type":"panel"}}})");
        CHECK(ui_component_hash::componentContentHash(comps) ==
              ui_component_hash::componentContentHash(reorderedTop),
              "hash invariant to key order");
    }
    {
        CHECK(ui_sha256::hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
              "sha256 56-byte vector");
        CHECK(static_cast<int>(ui_component_validation::ValidationCode::Limit) == UI_COMPONENT_ERR_LIMIT &&
              static_cast<int>(ui_component_validation::ValidationCode::Components) == UI_COMPONENT_ERR_COMPONENTS &&
              static_cast<int>(ui_component_validation::ValidationCode::NameInvalid) == UI_COMPONENT_ERR_NAME_INVALID &&
              static_cast<int>(ui_component_validation::ValidationCode::TemplateRoot) == UI_COMPONENT_ERR_TEMPLATE_ROOT &&
              static_cast<int>(ui_component_validation::ValidationCode::Props) == UI_COMPONENT_ERR_PROPS &&
              static_cast<int>(ui_component_validation::ValidationCode::Parts) == UI_COMPONENT_ERR_PARTS &&
              static_cast<int>(ui_component_validation::ValidationCode::Reference) == UI_COMPONENT_ERR_REFERENCE &&
              static_cast<int>(ui_component_validation::ValidationCode::DependencyCycle) == UI_COMPONENT_ERR_DEPENDENCY_CYCLE &&
              static_cast<int>(ui_component_validation::ValidationCode::Internal) == UI_COMPONENT_ERR_INTERNAL,
              "validation codes match C ABI error codes");
        string err;
        CHECK(PartTypeRegistry::selfCheck(&err), "PartTypeRegistry selfCheck");
        std::ifstream pf("../../../docs/schema/part-types.json");
        if (!pf) pf.open("../../../../docs/schema/part-types.json");
        bool partTypesRead = static_cast<bool>(pf);
        CHECK(partTypesRead, "docs/schema/part-types.json readable from test cwd");
        if (pf) {
            json raw = json::parse(pf);
            const auto& types = raw["types"];
            const auto& regTypes = PartTypeRegistry::types();
            bool same = types.is_array() && types.size() == regTypes.size();
            for (const auto& t : regTypes) {
                bool found = false;
                for (const auto& rt : types)
                    if (rt.value("schema", string()) == t.schema) {
                        found = rt.value("root", false) == t.root &&
                                rt.value("child", true) == t.child &&
                                rt.value("propertyMap", false) == t.propertyMap &&
                                rt.contains("fields") && rt["fields"].is_array() &&
                                rt["fields"].size() == t.fields.size();
                        if (found) {
                            for (std::size_t j = 0; j < t.fields.size(); ++j) {
                                const auto& f = rt["fields"][j];
                                const auto& tf = t.fields[j];
                                if (!f.is_object() ||
                                    f.value("path", string()) != tf.path ||
                                    f.value("type", string()) != tf.type ||
                                    f.value("typeRef", string()) != tf.typeRef ||
                                    f.value("runtimeKey", string()) != tf.runtimeKey ||
                                    f.value("applyOrder", 0) != tf.applyOrder) {
                                    found = false;
                                    break;
                                }
                                std::vector<string> ev;
                                if (f.contains("enum") && f["enum"].is_array())
                                    for (const auto& x : f["enum"]) ev.push_back(x.get<string>());
                                else if (f.contains("enum")) {
                                    found = false;
                                    break;
                                }
                                if (ev != tf.enumValues) {
                                    found = false;
                                    break;
                                }
                            }
                        }
                        break;
                    }
                if (!found) same = false;
            }
            CHECK(same, "PartTypeRegistry matches docs/schema/part-types.json");
        }
    }
    {
        json out;
        ui_strict_json::Error err;
        CHECK(!ui_strict_json::parse(R"({"a":1,"a":2})", out, err) &&
              err.kind == ui_strict_json::ErrorKind::DuplicateKey,
              "strict json duplicate key rejected");
        CHECK(!ui_strict_json::parse(R"({"a":{"b":1,"b":2}})", out, err) &&
              err.kind == ui_strict_json::ErrorKind::DuplicateKey,
              "strict json nested duplicate key rejected");
        string dupSrc = "{\n  \"a\": 1,\n  \"b\": 2,\n  \"a\": 3\n}";
        size_t a1 = dupSrc.find("\"a\"");
        size_t a2 = dupSrc.find("\"a\"", a1 + 1);
        size_t dupEnd = a2 + 3;  // token 结束后偏移（0-based）
        auto hDup = loadPkg(dupSrc);
        CHECK(hDup && resCode(hDup) == UI_COMPONENT_ERR_JSON_DUPLICATE_KEY &&
              firstDiagMsg(hDup).find("(byte " + to_string(dupEnd + 1) + ", line 4)") !=
                  string::npos,
              "duplicate key diagnostic has byte/line");
        freeRes(hDup);
        string dupBom = string("\xEF\xBB\xBF") + dupSrc;
        auto hDupBom = loadPkg(dupBom);
        CHECK(hDupBom && resCode(hDupBom) == UI_COMPONENT_ERR_JSON_DUPLICATE_KEY &&
              firstDiagMsg(hDupBom).find("(byte " + to_string(dupEnd + 4) + ", line 4)") !=
                  string::npos,
              "duplicate key diagnostic offset includes BOM");
        freeRes(hDupBom);
        string deep = "{\"a\":" + string(63, '[') + "0" + string(63, ']') + "}";
        CHECK(ui_strict_json::parse(deep, out, err, 64), "strict json depth 64 accepted");
        string deep2 = "{\"a\":" + string(64, '[') + "0" + string(64, ']') + "}";
        CHECK(!ui_strict_json::parse(deep2, out, err, 64) &&
              err.kind == ui_strict_json::ErrorKind::TooDeep,
              "strict json depth 65 rejected");
        string bad = string("{\"a\":\"") + "\xFF" + "\"}";
        CHECK(!ui_strict_json::parse(bad, out, err), "strict json invalid utf8 rejected");
        json arr = json::array({1});
        string arrText = arr.dump();
        // top-level array parses at StrictJson level; API enforces object
        {
            auto h = loadPkg(arrText);
            CHECK(resCode(h) == UI_COMPONENT_ERR_JSON_SYNTAX, "top-level array JSON_SYNTAX");
            freeRes(h);
        }
    }
    {
        using namespace ui_component_validation;
        CHECK(isReservedControlType("numeric-up-down") &&
              isReservedControlType("list-view") && isReservedControlType("image-button") &&
              !isReservedControlType("menu-item") && !isReservedControlType("Button"),
              "reserved builtin set boundaries");
        CHECK(isValidComponentName("A_b-09") && isValidComponentName("中文_Component") &&
              isValidComponentName(string(64, 'a')) &&
              !isValidComponentName(string(65, 'a')) &&
              !isValidComponentName("A__B") && !isValidComponentName("Card.V2") &&
              !isValidComponentName("$Root") && !isValidComponentName("a b") && !isValidComponentName("	") &&
              !isValidComponentName("中文，") && !isValidComponentName("😀") &&
              isValidComponentName("e\u0301"),
              "component name whitelist/unicode boundaries");
        string badUtf8 = "A";
        badUtf8.push_back(char(0xC0));
        badUtf8.push_back(char(0xAF));
        CHECK(!isValidComponentName(badUtf8), "component name rejects overlong utf8");
    }

    // ── 包装载/身份/校验 ──
    const string comps = baseComponents().dump();
    expectFail(makePkg("p", "1", baseComponents(), "cornerstone.theme"), UI_COMPONENT_ERR_FORMAT,
               "package format reject");
    expectFail(makePkg("p", "1", baseComponents(), "cornerstone.components", 1.0),
               UI_COMPONENT_ERR_VERSION, "package version float reject");
    expectFail(string(R"({"format":"cornerstone.components","version":"1","meta":{"id":"p","version":"1"},"components":{}})"),
               UI_COMPONENT_ERR_VERSION, "package version string reject");
    expectFail(makePkg("p", "1", json::object()), UI_COMPONENT_ERR_COMPONENTS,
               "package empty components reject");
    expectFail(R"({"format":"cornerstone.components","version":1,"meta":{"id":"p","version":"1"},"components":{"A":{"template":{"type":"panel"}}},"components":{}})",
               UI_COMPONENT_ERR_JSON_DUPLICATE_KEY, "package duplicate JSON key reject");
    expectFail(R"({"format":"cornerstone.components","version":1,"meta":{"id":"p"},"components":{"A":{"template":{"type":"panel"}}}})",
               UI_COMPONENT_ERR_IDENTITY, "package missing effective version reject");
    expectFail(R"({"format":"cornerstone.components","version":1,"meta":{"id":5,"version":"1"},"components":{"A":{"template":{"type":"panel"}}}})",
               UI_COMPONENT_ERR_META, "package meta.id non-string reject");
    {
        json tiny;
        tiny["IdTrim"] = {{"template", {{"type", "panel"}}}};
        auto h = loadPkg(makePkg("p", "1", tiny), "  override  ", "  ");
        CHECK(resStatus(h) == 1 && resStr(h, UI_COMPONENT_RESULT_PACKAGE) == "override" &&
              resStr(h, UI_COMPONENT_RESULT_PACKAGE_VERSION) == "1",
              "package identity trim override/fallback");
        freeRes(h);
    }

    // extended strict JSON / format / meta / name boundaries
    {
        json bomComps;
        bomComps["BomOnly"] = {{"template", {{"type", "panel"}}}};
        auto h = loadPkg(std::string("\xEF\xBB\xBF") + makePkg("bom", "1", bomComps));
        CHECK(h && resStatus(h) == 1, "package accepts optional UTF-8 BOM");
        freeRes(h);
        const char* scalars[] = {"null", "123", "true", "\"str\""};
        for (const char* t : scalars) {
            auto hs = loadPkg(t);
            CHECK(hs && resCode(hs) == UI_COMPONENT_ERR_JSON_SYNTAX, "top-level scalar JSON_SYNTAX");
            freeRes(hs);
        }
        auto he = loadPkg(R"({"format":"cornerstone.components","version":1,"meta":{"id":"p","version":"1"},"components":{"A":{"template":{"type":"panel"}},"\u0041":{"template":{"type":"panel"}}}})");
        CHECK(he && resCode(he) == UI_COMPONENT_ERR_JSON_DUPLICATE_KEY,
              "escaped duplicate JSON key rejected");
        freeRes(he);
        auto hb = loadPkg(makePkg("p", "1", baseComponents(), "cornerstone.components", true));
        CHECK(hb && resCode(hb) == UI_COMPONENT_ERR_VERSION, "version bool rejected");
        freeRes(hb);
        auto h0 = loadPkg(makePkg("p", "1", baseComponents(), "cornerstone.components", 0));
        CHECK(h0 && resCode(h0) == UI_COMPONENT_ERR_VERSION, "version 0 rejected");
        freeRes(h0);
        auto h2 = loadPkg(makePkg("p", "1", baseComponents(), "cornerstone.components", 2));
        CHECK(h2 && resCode(h2) == UI_COMPONENT_ERR_VERSION, "version 2 rejected");
        freeRes(h2);
        expectFail(R"({"format":"cornerstone.components","version":1,"meta":[],"components":{"A":{"template":{"type":"panel"}}}})",
                   UI_COMPONENT_ERR_META, "meta non-object reject");
        expectFail(R"({"format":"cornerstone.components","version":1,"meta":{"id":"p","version":5},"components":{"A":{"template":{"type":"panel"}}}})",
                   UI_COMPONENT_ERR_META, "meta.version non-string reject");
        json tiny;
        tiny["IdOvr"] = {{"template", {{"type", "panel"}}}};
        auto hOv = loadPkg(makePkg("", "", tiny), "ovr", "9");
        CHECK(hOv && resStatus(hOv) == 1 &&
              UICornerstone_ComponentResult_GetString(hOv, UI_COMPONENT_RESULT_PACKAGE) != nullptr &&
              UICornerstone_ComponentResult_GetString(hOv, UI_COMPONENT_RESULT_PACKAGE_VERSION) != nullptr &&
              UICornerstone_ComponentResult_GetString(hOv, UI_COMPONENT_RESULT_CONTENT_HASH) != nullptr &&
              resStr(hOv, UI_COMPONENT_RESULT_PACKAGE) == "ovr" &&
              resStr(hOv, UI_COMPONENT_RESULT_PACKAGE_VERSION) == "9",
              "empty meta + explicit both overrides accepted");
        freeRes(hOv);
        string noMeta = R"({"format":"cornerstone.components","version":1,"components":{"NoMeta":{"template":{"type":"panel"}}}})";
        auto hNm = loadPkg(noMeta, "no.meta.pkg", "3");
        CHECK(hNm && resStatus(hNm) == 1 &&
              resStr(hNm, UI_COMPONENT_RESULT_PACKAGE) == "no.meta.pkg" &&
              resStr(hNm, UI_COMPONENT_RESULT_PACKAGE_VERSION) == "3",
              "meta key absent + explicit overrides accepted");
        freeRes(hNm);
        auto hNmFail = loadPkg(noMeta);
        CHECK(hNmFail && resStatus(hNmFail) == 0 && resCode(hNmFail) == UI_COMPONENT_ERR_IDENTITY,
              "meta key absent without overrides rejected");
        freeRes(hNmFail);
        auto hEmptyMeta = loadPkg(makePkg("", "", tiny));
        CHECK(hEmptyMeta && resCode(hEmptyMeta) == UI_COMPONENT_ERR_IDENTITY,
              "empty meta identity without override rejected");
        freeRes(hEmptyMeta);
        json unk;
        unk["Unknown"] = {{"template", {{"type", "panel"}}}};
        string unkJson = makePkg("p", "1", unk);
        auto hUnk = loadPkg(unkJson);
        CHECK(hUnk && resStatus(hUnk) == 1, "unknown top/component fields ignored");
        freeRes(hUnk);
    }
    {
        using namespace ui_component_validation;
        static const char* const kAllReserved[] = {
            "label","button","edit-box","combo-box","text-area","code-editor","check-box",
            "progress-bar","slider","scroll-bar","panel","win-frame","color-picker","popup",
            "confirm-popup","dialog","context-menu","menu-bar","numeric-up-down","splitter",
            "tree-view","list-view","tab-control","image","animation","shape","status-bar",
            "image-button"
        };
        bool allReserved = true;
        for (const char* n : kAllReserved)
            if (!isReservedControlType(n) || isValidComponentName(n)) allReserved = false;
        CHECK(allReserved, "28 reserved names rejected as component names");
        CHECK(isValidComponentName("menu-item") && isValidComponentName("menu-panel") &&
              isValidComponentName("handle-control"),
              "non-layout internal types allowed as component names");
        CHECK(!isValidComponentName("bad@name") && !isValidComponentName("bad name") &&
              !isValidComponentName("bad$name") && !isValidComponentName("bad:name") &&
              !isValidComponentName("bad/name") && !isValidComponentName("bad\\name") &&
              !isValidComponentName("bad.name"),
              "ASCII forbidden character set rejected");
        CHECK(isValidComponentName("\xEF\xBC\xA1") && !isValidComponentName("A\xEF\xBC\x8C"),
              "fullwidth letter accepted / mixed fullwidth punctuation rejected");
        CHECK(isValidComponentName("\xCC\x81") && !isValidComponentName("\xE2\x80\x8D") &&
              !isValidComponentName("\xE3\x80\x80") && !isValidComponentName("\xC2\xB7") &&
              !isValidComponentName("\xF0\x9F\x98\x80") &&
              isValidComponentName("\xC3\xA9") && isValidComponentName("\xD9\xA0"),
              "Unicode L/N/M accepted vs punctuation/space/format/emoji rejected");
        string truncated = "A";
        truncated.push_back(char(0xE4));
        truncated.push_back(char(0xB8));
        CHECK(!isValidComponentName(truncated), "truncated UTF-8 predicate reject");
    }
    {
        // invalid component definition (non-object) -> TEMPLATE_ROOT per design T5
        json c = baseComponents();
        c["BadDef"] = 5;
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_TEMPLATE_ROOT,
                   "non-object component definition TEMPLATE_ROOT");
    }
    {
        // 按设计 §4.4/§4.6：控制树引用检查先于 parts 声明检查
        json c = json::object();
        json badDecl = json::object();
        badDecl["id"] = "x";
        badDecl["schema"] = "NoSuchLeaf";
        c["Order"] = json::object();
        c["Order"]["parts"] = json::object({{"bad", badDecl}});
        json badNode = json::object({{"type", "NoSuchComponent"}, {"id", "c1"}});
        json badPanel = json::object();
        badPanel["type"] = "panel";
        badPanel["children"] = json::array({badNode});
        c["Order"]["template"] = badPanel;
        expectFail(makePkg("order", "1", c), UI_COMPONENT_ERR_REFERENCE,
                   "control tree reference checked before parts declaration");
    }
    {
        // hostForwarded is unknown descriptor key in strict package and must be ignored
        json c;
        c["Inner"] = {{"parts", {{"txt", {{"id", "txt"}, {"schema", "label"},
            {"include", json::array()}, {"hostForwarded", {"caption"}}}}}},
            {"template", {{"type", "panel"}, {"children", json::array({
                {{"type", "label"}, {"id", "txt"}, {"caption", "x"}}
            })}}}};
        json outer;
        outer["template"] = json::object({{"type", "panel"}, {"children", json::array({json::object({
            {"type", "Inner"}, {"id", "in1"},
            {"parts", json::object({{"txt", json::object({{"caption", "X"}})}})}
        })})}});
        c["Outer"] = outer;
        expectFail(makePkg("hf", "1", c), UI_COMPONENT_ERR_PARTS,
                   "hostForwarded unknown field ignored in strict package");
        json okc;
        okc["InnerOk"] = {{"parts", {{"txt", {{"id", "txt"}, {"schema", "label"},
            {"include", {"caption"}}, {"hostForwarded", {"caption"}},
            {"futureUnknownDescriptorKey", {{"x", 1}}}}}}},
            {"template", {{"type", "panel"}, {"children", json::array({
                {{"type", "label"}, {"id", "txt"}, {"caption", "x"}}
            })}}}};
        json okOuter;
        okOuter["template"] = json::object({{"type", "panel"}, {"children", json::array({json::object({
            {"type", "InnerOk"}, {"id", "inok"},
            {"parts", json::object({{"txt", json::object({{"caption", "X"}})}})}
        })})}});
        okc["OuterOk"] = okOuter;
        auto hOk = loadPkg(makePkg("hf.ok", "1", okc));
        CHECK(hOk && resStatus(hOk) == 1,
              "unknown descriptor keys silently ignored with valid value");
        freeRes(hOk);
    }
    {
        // strict whitespace / props / parts / template duplicate keys
        expectFail(R"({"format":"cornerstone.components","version":1,"meta":{"id":"p","version":"1"},"components":{"A":{"props":5,"template":{"type":"panel"}}}})",
                   UI_COMPONENT_ERR_PROPS, "props non-object reject");
        expectFail(R"({"format":"cornerstone.components","version":1,"components":{"A":{"template":{"type":"panel"},"template":{"type":"panel"}}}})",
                   UI_COMPONENT_ERR_JSON_DUPLICATE_KEY, "duplicate template key reject");
        expectFail(R"({"format":"cornerstone.components","version":1,"components":{"A":{"parts":{},"parts":{},"template":{"type":"panel"}}}})",
                   UI_COMPONENT_ERR_JSON_DUPLICATE_KEY, "duplicate parts key reject");
        expectFail(R"({"format":"cornerstone.component-map","version":1,"bindings":[{"package":"p","packageVersion":"1","map":{"A":"B","A":"C"}}]})",
                   UI_COMPONENT_ERR_JSON_DUPLICATE_KEY, "duplicate map key reject");
    }

    // validation negatives
    {
        json c = baseComponents();
        c["Badge"]["template"]["type"] = "button";
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_TEMPLATE_ROOT, "template root non-panel reject");
    }
    {
        json c = baseComponents();
        c["Badge"]["props"]["bad"] = {{"type", "array"}};
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_PROPS, "prop type invalid reject");
    }
    {
        json c = baseComponents();
        json badName; badName["list-view"] = c["Badge"];
        expectFail(makePkg("v", "1", badName), UI_COMPONENT_ERR_NAME_INVALID,
                   "reserved list-view component name reject");
    }
    {
        json c = baseComponents();
        c["Badge"]["template"]["children"][0]["id"] = "$root";
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_PARTS,
                   "direct child id $root reject even without parts");
    }
    {
        json c = baseComponents();
        c["Badge"]["parts"]["txt"]["include"] = json::array({"rect"});
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_PARTS,
                   "parts include rect rejected in strict package");
    }
    {
        json c = baseComponents();
        c["Badge"]["parts"]["txt"]["propertyMap"] = {{"bogus", "caption"}};
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_PARTS,
                   "propertyMap unknown key reject");
    }
    {
        json c = baseComponents();
        c["Badge"]["parts"]["txt"]["parts"] = json::object();
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_PARTS,
                   "leaf descriptor parts key reject");
    }
    {
        json c = baseComponents();
        c["Card"]["parts"]["badge"]["include"] = json::array({"caption"});
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_PARTS,
                   "component target descriptor extra key reject");
    }
    {
        json c = baseComponents();
        c["Card"]["parts"]["badge"]["id"] = "bad.ge";
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_PARTS,
                   "component target id token reject");
    }
    {
        json c = baseComponents();
        c["A"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "A"}, {"id", "self"}}
        })}}}};
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_DEPENDENCY_CYCLE,
                   "template self reference cycle reject");
    }
    {
        json c = baseComponents();
        c["A"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "B"}, {"id", "b"}}
        })}}}};
        c["B"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "A"}, {"id", "a"}}
        })}}}};
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_DEPENDENCY_CYCLE,
                   "template mutual dependency cycle reject");
    }
    {
        json c = baseComponents();
        c["X"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "not-loaded"}, {"id", "n"}}
        })}}}};
        expectFail(makePkg("v", "1", c), UI_COMPONENT_ERR_REFERENCE,
                   "non-self-contained template ref reject");
    }
    {
        // TreeView nested items[].children[] data with slot controls + unknown data fields
        json c;
        {
            json td;
            td["props"] = json::object();
            td["props"]["leadingControl"] = json::object({{"type", "string"}});
            json item3 = json::object();
            item3["label"] = "n3";
            item3["leadingControl"] = json::object({{"type", "label"}, {"id", "lc"}});
            item3["unknownExt"] = json::object({{"type", "x"}, {"children", json::array({1})}});
            json item2 = json::object();
            item2["label"] = "n2";
            item2["children"] = json::array({item3});
            json item1 = json::object();
            item1["label"] = "n1";
            item1["children"] = json::array({item2});
            json tv = json::object();
            tv["type"] = "tree-view";
            tv["id"] = "tv";
            tv["items"] = json::array({item1});
            td["template"] = json::object({
                {"type", "panel"},
                {"children", json::array({tv})}
            });
            c["TreeData"] = td;
            json holderChild = json::object();
            holderChild["type"] = "TreeData";
            holderChild["id"] = "td";
            holderChild["leadingControl"] = json::object({{"type", "button"}, {"id", "propSlot"}});
            holderChild["children"] = "just-a-prop-value";
            json holder;
            holder["template"] = json::object({
                {"type", "panel"},
                {"children", json::array({holderChild})}
            });
            c["Holder"] = holder;
        }
        auto h = loadPkg(makePkg("tree", "1", c));
        CHECK(resStatus(h) == 1, "TreeView nested data + component instance prop slot names accepted");
        freeRes(h);
        json bad = c;
        bad["Bad"]["template"] = {{"type", "panel"}, {"children", json::array({
            {{"type", "tree-view"}, {"id", "tv"}, {"items", json::array({
                {{"label", "n"}, {"leadingControl", "not-an-object"}}
            })}}
        })}};
        expectFail(makePkg("treebad", "1", bad), UI_COMPONENT_ERR_REFERENCE,
                   "reserved slot key non-object in builtin data reject");
    }
    {
        // Template default parts placeholders + cross-field mutual exclusion
        json c;
        c["Inner"] = {{"parts", {{"txt", {{"id", "txt"}, {"schema", "label"},
                                          {"include", {"caption", "colors"}}}}}},
            {"template", {{"type", "panel"}, {"children", json::array({
                {{"type", "label"}, {"id", "txt"}, {"caption", "x"}}
            })}}}};
        json outer;
        outer["props"] = json::object();
        outer["props"]["title"] = json::object({{"type", "string"}});
        outer["props"]["img"] = json::object({{"type", "string"}});
        json outerChild = json::object();
        outerChild["type"] = "Inner";
        outerChild["id"] = "in1";
        outerChild["parts"] = json::object({
            {"txt", json::object({{"caption", "{{title}}"}, {"unknownKey", "{{title}}"}})}
        });
        outer["template"] = json::object({
            {"type", "panel"},
            {"children", json::array({outerChild})}
        });
        c["Outer"] = outer;
        auto h = loadPkg(makePkg("ph", "1", c));
        CHECK(resStatus(h) == 1, "template default parts placeholder-first accepted");
        freeRes(h);
        json bad = c;
        bad["Outer"]["template"]["children"][0]["parts"]["txt"]["colors"] = json::object();
        bad["ImgBad"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "image"}, {"id", "im"}, {"parts", json::object()}}
        })}}}};
        expectFail(makePkg("imgpart", "1", bad), UI_COMPONENT_ERR_PARTS,
                   "builtin control parts key rejected");
    }

    {
        // Cross-field mutual exclusion before placeholder skip
        json c;
        c["ImgComp"] = {{"parts", {{"img", {{"id", "img"}, {"schema", "image"},
            {"include", {"image", "image-resource"}}}}}},
            {"template", {{"type", "panel"}, {"children", json::array({
                {{"type", "image"}, {"id", "img"}}
            })}}}};
        json outer = json::object();
        outer["template"] = json::object({{"type", "panel"}, {"children", json::array({json::object({
            {"type", "ImgComp"}, {"id", "ic"},
            {"parts", json::object({{"img", json::object({{"image", "{{a}}"}, {"image-resource", "{{b}}"}})}})}
        })})}});
        c["Outer"] = outer;
        expectFail(makePkg("mutex", "1", c), UI_COMPONENT_ERR_PARTS,
                   "image/image-resource mutual exclusion rejects even placeholders");
        json c2;
        c2["CbComp"] = {{"parts", {{"cb", {{"id", "cb"}, {"schema", "check-box"},
            {"include", {"checked", "check-state"}}}}}},
            {"template", {{"type", "panel"}, {"children", json::array({
                {{"type", "check-box"}, {"id", "cb"}}
            })}}}};
        json cbVal = json::object();
        cbVal["checked"] = "{{a}}";
        cbVal["check-state"] = "{{b}}";
        json cbParts = json::object();
        cbParts["cb"] = cbVal;
        json cbChild = json::object();
        cbChild["type"] = "CbComp";
        cbChild["id"] = "cc";
        cbChild["parts"] = cbParts;
        json cbOuter = json::object();
        cbOuter["template"] = json::object();
        cbOuter["template"]["type"] = "panel";
        cbOuter["template"]["children"] = json::array({cbChild});
        c2["CbOuter"] = cbOuter;
        expectFail(makePkg("cb.mutex", "1", c2), UI_COMPONENT_ERR_PARTS,
                   "checked/check-state mutual exclusion rejects even placeholders");
    }
    {
        // propertyMap key whitelist positive case
        json c;
        c["Pm"] = {{"parts", {{"txt", {{"id", "txt"}, {"schema", "label"},
            {"propertyMap", {{"caption", "caption"}}}}}}},
            {"template", {{"type", "panel"}, {"children", json::array({
                {{"type", "label"}, {"id", "txt"}, {"caption", "pm"}}
            })}}}};
        auto h = loadPkg(makePkg("pm", "1", c));
        CHECK(resStatus(h) == 1, "propertyMap valid key path accepted");
        freeRes(h);
    }

    {
        // tabs partial page / slot structure / cellControls / dependency cycles
        json c;
        c["TabNoPage"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "tab-control"}, {"id", "tabs"},
             {"tabs", json::array({json::object({{"title", "Empty"}})})}}
        })}}}};
        auto h = loadPkg(makePkg("tabs.valid", "1", c));
        CHECK(h && resStatus(h) == 1, "tab missing page allowed / valid tabs");
        freeRes(h);
        json bad = c;
        bad["TabNoPage"]["template"]["children"][0]["tabs"] = json::object();
        expectFail(makePkg("tabs.bad1", "1", bad), UI_COMPONENT_ERR_REFERENCE,
                   "tabs non-array reject");
        bad = c;
        bad["TabNoPage"]["template"]["children"][0]["tabs"] = json::array({5});
        expectFail(makePkg("tabs.bad2", "1", bad), UI_COMPONENT_ERR_REFERENCE,
                   "tab element non-object reject");
        bad = c;
        bad["TabNoPage"]["template"]["children"][0]["tabs"] =
            json::array({json::object({{"title", "t"}, {"page", "x"}})});
        // page 非 object 但 content 非 string 也行；用对象节点确保命中 page 类型检查
        bad["TabNoPage"]["template"]["children"][0]["tabs"][0]["page"] = 5;
        expectFail(makePkg("tabs.bad3", "1", bad), UI_COMPONENT_ERR_REFERENCE,
                   "tab page non-object reject");
        bad = c;
        bad["TabNoPage"]["template"]["children"][0]["tabs"] = json::array({
            json::object({{"title", "t"}, {"page", {{"type", "label"}, {"id", "p"}}}})
        });
        auto hp = loadPkg(makePkg("tabs.page", "1", bad));
        CHECK(hp && resStatus(hp) == 1, "tab page control accepted");
        freeRes(hp);
        bad = c;
        bad["TabNoPage"]["template"]["children"][0]["tabs"] = json::array({
            json::object({{"title", "t"}, {"page", {{"type", "MissingComp"}, {"id", "p"}}}})
        });
        expectFail(makePkg("tabs.badref", "1", bad), UI_COMPONENT_ERR_REFERENCE,
                   "tab page unknown component reference reject");
        json slot = json::object();
        json list = json::object();
        list["type"] = "list-view";
        list["id"] = "lv";
        json cell = json::object();
        cell["control"] = json::object({{"type", "label"}, {"id", "lc"}});
        json col = json::object();
        col["title"] = "c";
        col["cellControls"] = json::array({cell});
        list["columns"] = json::array({col});
        json lroot = json::object();
        lroot["type"] = "panel";
        lroot["children"] = json::array({list});
        slot["List"] = json::object({{"template", lroot}});
        auto hs = loadPkg(makePkg("slot.valid", "1", slot));
        CHECK(hs && resStatus(hs) == 1, "list-view cellControls.control accepted");
        freeRes(hs);
        json sbad = slot;
        sbad["List"]["template"]["children"][0]["columns"][0]["cellControls"] = json::array({5});
        expectFail(makePkg("slot.bad1", "1", sbad), UI_COMPONENT_ERR_REFERENCE,
                   "cellControls element non-object reject");
        sbad = slot;
        sbad["List"]["template"]["children"][0]["columns"][0]["cellControls"] =
            json::array({json::object({{"title", "no control"}})});
        expectFail(makePkg("slot.bad2", "1", sbad), UI_COMPONENT_ERR_REFERENCE,
                   "cellControls element missing control reject");
        json cyc;
        json slotNode = json::object({{"type", "A"}, {"id", "slot"}});
        json cycTab = json::object({{"title", "t"}, {"leadingControl", slotNode}});
        json cycTabs = json::object({{"type", "tab-control"}, {"id", "tabs"},
                                     {"tabs", json::array({cycTab})}});
        json cycPanel = json::object({{"type", "panel"}, {"children", json::array({cycTabs})}});
        cyc["A"] = json::object({{"template", cycPanel}});
        expectFail(makePkg("slot.cycle", "1", cyc), UI_COMPONENT_ERR_DEPENDENCY_CYCLE,
                   "slot control dependency cycle detected");
        json nested;
        json edit = json::object({{"type", "MissingX"}, {"id", "e"}});
        json childItem = json::object({{"label", "c"}, {"editorControl", edit}});
        json rootItem = json::object({{"label", "r"}, {"children", json::array({childItem})}});
        json tv = json::object({{"type", "tree-view"}, {"id", "tv"},
                                {"items", json::array({rootItem})}});
        json tvPanel = json::object({{"type", "panel"}, {"children", json::array({tv})}});
        nested["A"] = json::object({{"template", tvPanel}});
        expectFail(makePkg("slot.nested", "1", nested), UI_COMPONENT_ERR_REFERENCE,
                   "nested TreeView editorControl reference validated");
    }
    {
        // default parts negatives and descriptor include/exclude
        json base;
        base["Leaf"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "label"}, {"id", "txt"}, {"caption", "x"}}
        })}}}};
        json c = base;
        c["Leaf"]["parts"] = {{"txt", {{"id", "txt"}, {"schema", "label"}, {"include", {"caption"}}}}};
        json outer;
        outer["template"] = json::object({{"type", "panel"}, {"children", json::array({json::object({
            {"type", "Leaf"}, {"id", "in"}, {"parts", json::object({{"missing", json::object()}})}
        })})}});
        c["Outer"] = outer;
        expectFail(makePkg("dp1", "1", c), UI_COMPONENT_ERR_PARTS,
                   "default parts undeclared part reject");
        c["Outer"]["template"]["children"][0]["parts"] = "not-object";
        expectFail(makePkg("dp2", "1", c), UI_COMPONENT_ERR_PARTS,
                   "default parts non-object value reject");
        c["Outer"]["template"]["children"][0]["parts"] = json::object({
            {"txt", json::object({{"colors", json::object({{"normal", "#fff"}})}})}
        });
        expectFail(makePkg("dp3", "1", c), UI_COMPONENT_ERR_PARTS,
                   "default parts field outside include rejected");
        json cc;
        cc["InnerC"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "label"}, {"id", "txt"}, {"caption", "x"}}
        })}}}};
        json oc;
        oc["template"] = json::object({{"type", "panel"}, {"children", json::array({json::object({
            {"type", "InnerC"}, {"id", "ic"}, {"parts", json::object({{"bad", json::object()}})}
        })})}});
        cc["OuterC"] = oc;
        expectFail(makePkg("dp4", "1", cc), UI_COMPONENT_ERR_PARTS,
                   "component target default part undeclared reject");
        json cardC = baseComponents();
        json ocard = json::object();
        json ocardBadgeVal = json::object();
        ocardBadgeVal["parts"] = "not-object";
        json ocardParts = json::object();
        ocardParts["badge"] = ocardBadgeVal;
        json ocardChild = json::object();
        ocardChild["type"] = "Card";
        ocardChild["id"] = "c1";
        ocardChild["parts"] = ocardParts;
        ocard["template"] = json::object();
        ocard["template"]["type"] = "panel";
        ocard["template"]["children"] = json::array({ocardChild});
        cardC["OuterCard"] = ocard;
        expectFail(makePkg("dp5", "1", cardC), UI_COMPONENT_ERR_PARTS,
                   "component target nested parts non-object reject");
        // target with declared component part but non-object value / extra field
        cc["Leaf2"] = {{"template", {{"type", "panel"}, {"children", json::array({
            {{"type", "label"}, {"id", "l2"}, {"caption", "l2"}}
        })}}}};
        json host = json::object();
        json hostSub = json::object({{"id", "n"}, {"schema", "Leaf2"}});
        host["parts"] = json::object({{"sub", hostSub}});
        json hostChild = json::object({{"type", "Leaf2"}, {"id", "n"}});
        host["template"] = json::object({{"type", "panel"}, {"children", json::array({hostChild})}});
        cc["Host"] = host;
        json outerH;
        json outerHChild = json::object({{"type", "Host"}, {"id", "h"},
                                         {"parts", json::object({{"sub", nullptr}})}});
        outerH["template"] = json::object({{"type", "panel"}, {"children", json::array({outerHChild})}});
        cc["OuterH"] = outerH;
        expectFail(makePkg("dp6", "1", cc), UI_COMPONENT_ERR_PARTS,
                   "component target part null value reject");
        cc["OuterH"]["template"]["children"][0]["parts"] = json::object({
            {"sub", json::object({{"x", 1}})}
        });
        expectFail(makePkg("dp7", "1", cc), UI_COMPONENT_ERR_PARTS,
                   "component target part extra field reject");
    }
    {
        // RFC 6901 escaping in colors path and non-ASCII / placeholder
        json c;
        c["Inner"] = {{"parts", {{"txt", {{"id", "txt"}, {"schema", "label"},
            {"include", {"caption", "colors"}}}}}},
            {"template", {{"type", "panel"}, {"children", json::array({
                {{"type", "label"}, {"id", "txt"}, {"caption", "x"}}
            })}}}};
        json outer;
        json partsVal = json::object();
        json colors = json::object();
        colors["a~b/c"] = "#fff";
        partsVal["txt"] = json::object({{"colors", colors}});
        outer["template"] = json::object({{"type", "panel"}, {"children", json::array({json::object({
            {"type", "Inner"}, {"id", "in"}, {"parts", partsVal}
        })})}});
        c["Outer"] = outer;
        auto h = loadPkg(makePkg("esc.path", "1", c));
        CHECK(h && resStatus(h) == 0 && resCode(h) == UI_COMPONENT_ERR_PARTS &&
              firstDiagPath(h) == "/components/Outer/template/children/0/parts/txt/colors/a~0b~1c",
              "RFC6901 escape in colors diagnostic path");
        freeRes(h);
    }
    {
        // mapping structure negatives + unknown field ignored
        auto mb = loadMap(R"({"format":"cornerstone.component-map","version":1,"bindings":"x"})");
        CHECK(mb && resCode(mb) == UI_COMPONENT_ERR_MAP_STRUCTURE, "map bindings non-array reject");
        freeRes(mb);
        auto mg = loadMap(R"({"format":"cornerstone.component-map","version":1,"bindings":[5]})");
        CHECK(mg && resCode(mg) == UI_COMPONENT_ERR_MAP_STRUCTURE, "map group non-object reject");
        freeRes(mg);
        auto mm = loadMap(R"({"format":"cornerstone.component-map","version":1,"bindings":[{"package":"pkg.a","packageVersion":"1.0.0","map":{"Card":5}}]})");
        CHECK(mm && resCode(mm) == UI_COMPONENT_ERR_MAP_STRUCTURE, "map target value non-string reject");
        freeRes(mm);
        auto mf = loadMap(R"({"format":"bad","version":1,"bindings":[{"package":"pkg.a","packageVersion":"1.0.0","map":{"Card":"X_Card"}}]})");
        CHECK(mf && resCode(mf) == UI_COMPONENT_ERR_FORMAT, "map format reject");
        freeRes(mf);
        auto mv = loadMap(R"({"format":"cornerstone.component-map","version":"1","bindings":[{"package":"pkg.a","packageVersion":"1.0.0","map":{"Card":"X_Card"}}]})");
        CHECK(mv && resCode(mv) == UI_COMPONENT_ERR_VERSION, "map version type reject");
        freeRes(mv);
    }

    // real package load + default bindings + idempotent
    string pkgA = makePkg("pkg.a", "1.0.0", baseComponents());
    string hashA;
    {
        auto h = loadPkg(pkgA);
        CHECK(h && resStatus(h) == 1 && resCode(h) == 0 && resIdem(h) == 0 &&
              resStr(h, UI_COMPONENT_RESULT_PACKAGE) == "pkg.a" &&
              resStr(h, UI_COMPONENT_RESULT_PACKAGE_VERSION) == "1.0.0" &&
              resStr(h, UI_COMPONENT_RESULT_CONTENT_HASH).size() == 64 &&
              UICornerstone_ComponentResult_GetBindingCount(h) == 2,
              "load pkg.a first success identity/default bindings");
        hashA = resStr(h, UI_COMPONENT_RESULT_CONTENT_HASH);
        const UIComponentBindingInfo* b0 = UICornerstone_ComponentResult_GetBinding(h, 0);
        const UIComponentBindingInfo* b1 = UICornerstone_ComponentResult_GetBinding(h, 1);
        CHECK(b0 && b1 && b0->isDefault && b1->isDefault &&
              string(b0->targetName) == "Badge" && string(b1->targetName) == "Card",
              "default bindings sorted by target name");
        CHECK(UICornerstone_ComponentResult_GetBinding(h, -1) == nullptr &&
              UICornerstone_ComponentResult_GetDiagnostic(h, 99) == nullptr,
              "result accessor bounds safe");
        CHECK(UICornerstone_ComponentResult_GetString(h, 99) == nullptr,
              "GetString invalid field null");
        freeRes(h);
    }
    {
        auto h = loadPkg(pkgA);
        CHECK(h && resStatus(h) == 1 && resIdem(h) == 1 &&
              UICornerstone_ComponentResult_GetBindingCount(h) == 0 &&
              UICornerstone_ComponentResult_GetDiagnosticCount(h) == 0 &&
              resStr(h, UI_COMPONENT_RESULT_CONTENT_HASH) == hashA,
              "load pkg.a same hash idempotent empty new");
        freeRes(h);
    }
    {
        json c = baseComponents();
        c["Card"]["template"]["children"][0]["label"] = "Changed";
        auto h = loadPkg(makePkg("pkg.a", "1.0.0", c));
        CHECK(h && resStatus(h) == 0 && resCode(h) == UI_COMPONENT_ERR_CONTENT_HASH_CONFLICT &&
              resStr(h, UI_COMPONENT_RESULT_PACKAGE).empty(),
              "same identity different hash conflict atomic");
        freeRes(h);
    }

    // layout using original name
    {
        const char* layout = R"({"controls":[{"type":"Card","id":"cardA","rect":{"x":0,"y":0,"w":240,"h":60}}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "layout original default name load");
        CHECK(UICornerstone_FindControl(g_uiInstance, "cardA") != nullptr &&
              UICornerstone_FindControl(g_uiInstance, "cardA__badge__txt") != nullptr,
              "layout original default name expands nested package component");
    }

    // second package same source name -> skipped default binding warning
    {
        json c = baseComponents();
        c["Badge"]["props"]["label"]["default"] = "HiB";
        c["Card"]["template"]["children"][0]["label"] = "SecondCard";
        string pkgB = makePkg("pkg.b", "1.0.0", c);
        auto h = loadPkg(pkgB);
        CHECK(h && resStatus(h) == 1 && resIdem(h) == 0 &&
              UICornerstone_ComponentResult_GetBindingCount(h) == 0 &&
              hasDiag(h, UI_COMPONENT_WARN_DEFAULT_BINDING_SKIPPED) &&
              hasDiagPath(h, UI_COMPONENT_WARN_DEFAULT_BINDING_SKIPPED, "/components/Badge") &&
              hasDiagPath(h, UI_COMPONENT_WARN_DEFAULT_BINDING_SKIPPED, "/components/Card"),
              "second package skips occupied defaults with warnings");
        freeRes(h);
        const char* layout = R"({"controls":[
            {"type":"Badge","id":"badgeA"},
            {"type":"B_Badge","id":"badgeB"}
        ]})";
        auto hm = loadMap(makeMap("pkg.b", "1.0.0", {{"Badge", "B_Badge"}, {"Card", "B_Card"}}));
        CHECK(hm && resStatus(hm) == 1 && resIdem(hm) == 0 &&
              UICornerstone_ComponentResult_GetBindingCount(hm) == 2,
              "map pkg.b alias both components");
        freeRes(hm);
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "layout default vs mapped alias load");
        CHECK(UICornerstone_FindControl(g_uiInstance, "badgeA__txt") != nullptr &&
              UICornerstone_FindControl(g_uiInstance, "badgeB__txt") != nullptr &&
              controlCaption("badgeA__txt") == "Hi" &&
              controlCaption("badgeB__txt") == "HiB",
              "default Badge resolves pkg.a and B_Badge resolves pkg.b (captions distinct)");
    }

    // map validations / idempotent / conflicts atomic
    {
        auto hm = loadMap(makeMap("pkg.a", "1.0.0", {{"Card", "App_Card"}}));
        CHECK(hm && resStatus(hm) == 1 && resIdem(hm) == 0 &&
              UICornerstone_ComponentResult_GetBindingCount(hm) == 1 &&
              UICornerstone_ComponentResult_GetBinding(hm, 0)->isDefault == 0 &&
              string(UICornerstone_ComponentResult_GetBinding(hm, 0)->targetName) == "App_Card",
              "map explicit alias added");
        freeRes(hm);
        auto hm2 = loadMap(makeMap("pkg.a", "1.0.0", {{"Card", "App_Card"}}));
        CHECK(hm2 && resStatus(hm2) == 1 && resIdem(hm2) == 1 &&
              UICornerstone_ComponentResult_GetBindingCount(hm2) == 0,
              "map same explicit target idempotent");
        freeRes(hm2);
        auto hc = loadMap(makeMap("pkg.a", "1.0.0", {{"Card", "Other_Card"}}));
        CHECK(hc && resStatus(hc) == 0 && resCode(hc) == UI_COMPONENT_ERR_BINDING_CONFLICT,
              "map explicit different target conflict");
        freeRes(hc);
        auto ht = loadMap(makeMap("pkg.a", "1.0.0", {{"Badge", "App_Card"}}));
        CHECK(ht && resStatus(ht) == 0 && resCode(ht) == UI_COMPONENT_ERR_TARGET_CONFLICT,
              "map target occupied conflict");
        freeRes(ht);
        auto hb = loadMap(makeMap("pkg.a", "1.0.0", {{"Card", "button"}}));
        CHECK(hb && resStatus(hb) == 0 && resCode(hb) == UI_COMPONENT_ERR_TARGET_NAME_INVALID,
              "map reserved target name reject");
        freeRes(hb);
        auto hd = loadMap(makeMap("pkg.a", "1.0.0", {{"Card", "bad.name"}}));
        CHECK(hd && resStatus(hd) == 0 && resCode(hd) == UI_COMPONENT_ERR_TARGET_NAME_INVALID,
              "map dot target name reject");
        freeRes(hd);
        auto hu = loadMap(makeMap("pkg.a", "1.0.0", {{"Missing", "X_Name"}}));
        CHECK(hu && resStatus(hu) == 0 && resCode(hu) == UI_COMPONENT_ERR_UNKNOWN_COMPONENT,
              "map unknown source reject");
        freeRes(hu);
        auto hn = loadMap(makeMap("pkg.missing", "1.0.0", {{"Card", "X_Name"}}));
        CHECK(hn && resStatus(hn) == 0 && resCode(hn) == UI_COMPONENT_ERR_PACKAGE_NOT_LOADED,
              "map package not loaded reject");
        freeRes(hn);
        auto hv = loadMap(makeMap("pkg.a", "2.0.0", {{"Card", "X_Name"}}));
        CHECK(hv && resStatus(hv) == 0 && resCode(hv) == UI_COMPONENT_ERR_PACKAGE_VERSION_MISMATCH,
              "map package version mismatch reject");
        freeRes(hv);
        string dupGroup = R"({"format":"cornerstone.component-map","version":1,"bindings":[
            {"package":" pkg.a ","packageVersion":"1.0.0","map":{"Card":"X_Card"}},
            {"package":"pkg.a","packageVersion":" 1.0.0 ","map":{"Badge":"X_Badge"}}]})";
        auto hg = loadMap(dupGroup);
        CHECK(hg && resStatus(hg) == 0 && resCode(hg) == UI_COMPONENT_ERR_DUPLICATE_PACKAGE_GROUP,
              "map trim duplicate group reject");
        freeRes(hg);
        string atomic2 = R"({"format":"cornerstone.component-map","version":1,"bindings":[
            {"package":"pkg.a","packageVersion":"1.0.0","map":{"Badge":"Atomic_Badge"}},
            {"package":"pkg.missing","packageVersion":"1.0.0","map":{"X":"Atomic_X"}}]})";
        auto ha = loadMap(atomic2);
        CHECK(ha && resStatus(ha) == 0 && resCode(ha) == UI_COMPONENT_ERR_PACKAGE_NOT_LOADED,
              "map multi-group later failure atomic");
        freeRes(ha);
        // Badge had no explicit binding; failure must not commit Atomic_Badge
        auto ha2 = loadMap(makeMap("pkg.a", "1.0.0", {{"Badge", "Atomic_Badge"}}));
        CHECK(ha2 && resStatus(ha2) == 1 && UICornerstone_ComponentResult_GetBindingCount(ha2) == 1,
              "map failed atomic leaves no partial binding");
        freeRes(ha2);
    }

    // layout nested parts override through package + alias + component target part canonical match
    {
        const char* layout = R"({
            "controls":[{"type":"App_Card","id":"cardMapped","rect":{"x":0,"y":0,"w":240,"h":60}}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "layout mapped alias load");
        CHECK(UICornerstone_FindControl(g_uiInstance, "cardMapped") != nullptr &&
              UICornerstone_FindControl(g_uiInstance, "cardMapped__badge__txt") != nullptr,
              "mapped alias expands source Card/Badge");
        // default instance id uses source name (no explicit id)
        const char* layoutNoId = R"({"controls":[{"type":"App_Card"}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutNoId) == 1, "layout mapped alias default id");
        CHECK(UICornerstone_FindControl(g_uiInstance, "_comp_Card_1") != nullptr,
              "default instance id uses source name");
    }
    {
        // layout embedded component parts schema referencing package visible name
        const char* layout = R"({
            "components": {
              "Wrap": {
                "parts": {"b": {"id": "b1", "schema": "App_Card"}},
                "template": {"type": "panel", "rect": {"x":0,"y":0,"w":240,"h":60},
                  "children": [{"type": "App_Card", "id": "b1",
                    "parts": {"badge": {"parts": {"txt": {"caption": "NestedInjected"}}}},
                    "rect":{"x":0,"y":0,"w":240,"h":60}}] }
              }
            },
            "controls": [{"type": "Wrap", "id": "wrap1"}]
        })";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1,
              "layout embedded parts schema visible package name load");
        CHECK(UICornerstone_FindControl(g_uiInstance, "wrap1__b1__badge__txt") != nullptr &&
              controlCaption("wrap1__b1__badge__txt") == "NestedInjected",
              "layout embedded visible alias resolves package source nested and injects parts");
    }
    {
        auto captionOf = [](const char* id) {
            char buf[128] = {0}; int len = 0;
            auto h = UICornerstone_FindControl(g_uiInstance, id);
            if (h) UICornerstone_GetString(g_uiInstance, h, "caption", buf, sizeof(buf), &len);
            return string(buf);
        };
        // legal layout embedded component shadows package visible binding
        const char* layoutShadow = R"({
            "components": { "Badge": { "template": { "type": "panel",
                "rect": {"x":0,"y":0,"w":100,"h":20},
                "children": [{"type":"label","id":"txt","caption":"ShadowBadge",
                  "rect":{"x":0,"y":0,"w":100,"h":20}}] } } },
            "controls": [
              {"type":"Badge","id":"shadowBadge","rect":{"x":0,"y":0,"w":100,"h":20}},
              {"type":"Atomic_Badge","id":"pkgBadge","rect":{"x":0,"y":0,"w":100,"h":20}}
            ]
        })";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutShadow) == 1,
              "legal layout embedded shadow loads");
        CHECK(captionOf("shadowBadge__txt") == "ShadowBadge" &&
              captionOf("pkgBadge__txt") == "Hi",
              "layout embedded shadows visible binding; explicit alias accesses package");
        // invalid layout embedded definition skipped -> visible binding used
        const char* layout2 = R"({
            "components": { "Badge": { "props": 5 } },
            "controls": [{"type": "Badge", "id": "shadowBadge"}]
        })";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layout2) == 1,
              "invalid layout embedded def skip falls back visible binding");
        CHECK(UICornerstone_FindControl(g_uiInstance, "shadowBadge") != nullptr &&
              UICornerstone_FindControl(g_uiInstance, "shadowBadge__txt") != nullptr &&
              captionOf("shadowBadge__txt") == "Hi",
              "fallback visible package binding expands");
    }
    {
        // Package scope isolation: layout local Inner must not hijack package Outer -> Package Inner
        json c;
        c["SInner"] = {{"template", {{"type", "panel"},
            {"rect", {{"x",0},{"y",0},{"w",100},{"h",20}}},
            {"children", json::array({
                json::object({{"type", "panel"}, {"id", "wrap"},
                    {"rect", {{"x",0},{"y",0},{"w",100},{"h",20}}},
                    {"children", json::array({json::object({{"type","label"},{"id","txt"},
                        {"caption","PackageInner"},{"rect",{{"x",0},{"y",0},{"w",100},{"h",20}}}})})}})
            })}}}};
        c["SOuter"] = {{"template", {{"type", "panel"},
            {"rect", {{"x",0},{"y",0},{"w",120},{"h",30}}},
            {"children", json::array({json::object({{"type","SInner"},{"id","in"},
                {"rect",{{"x",0},{"y",0},{"w",120},{"h",30}}}})})}}}};
        auto hp = loadPkg(makePkg("scope.pkg", "1", c));
        CHECK(hp && resStatus(hp) == 1, "scope isolation package load");
        freeRes(hp);
        const char* lay = R"({
            "components": { "SInner": { "template": { "type": "panel",
                "rect": {"x":0,"y":0,"w":100,"h":20},
                "children": [{"type":"label","id":"txt","caption":"LayoutInner",
                  "rect":{"x":0,"y":0,"w":100,"h":20}}] } } },
            "controls": [{"type":"SOuter","id":"outerIso","rect":{"x":0,"y":0,"w":120,"h":30}}]
        })";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, lay) == 1, "scope isolation layout load");
        char buf[128] = {0}; int len = 0;
        auto lbl = UICornerstone_FindControl(g_uiInstance, "outerIso__in__txt");
        CHECK(lbl != nullptr, "package Inner expanded under Outer");
        if (lbl) {
            UICornerstone_GetString(g_uiInstance, lbl, "caption", buf, sizeof(buf), &len);
            CHECK(string(buf) == "PackageInner", "package scope not hijacked by layout local Inner");
        }
    }
    {
        // legacy layout embedded component still works (non-panel root warning fallback)
        const char* legacy = R"({
            "components": { "Old": { "template": { "type": "button", "id": "b", "caption": "OldBtn",
                "rect": {"x":0,"y":0,"w":80,"h":30} } } },
            "controls": [{"type":"Old","id":"old1"}]
        })";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, legacy) == 1, "legacy inline non-panel still loads");
        CHECK(UICornerstone_FindControl(g_uiInstance, "old1") != nullptr,
              "legacy inline component instance present");
    }

    // subviewport isolation
    {
        UIRect r{0, 0, 320, 200};
        UIInstance vp = UICornerstone_CreateViewport(g_uiInstance, r);
        CHECK(vp != nullptr, "create viewport");
        if (vp) {
            const char* layout = R"({"controls":[{"type":"Card","id":"vpCard"}]})";
            UICornerstone_LoadLayout(vp, layout);
            CHECK(UICornerstone_FindControl(vp, "vpCard") == nullptr,
                  "viewport does not inherit owner package/bindings");
            auto hv = UICornerstone_LoadComponentPackage(vp, pkgA.c_str(), nullptr, nullptr);
            CHECK(hv && resStatus(hv) == 1, "viewport loads own package");
            freeRes(hv);
            const char* layout2 = R"({"controls":[{"type":"Badge","id":"vpBadge"}]})";
            CHECK(UICornerstone_LoadLayout(vp, layout2) == 1 &&
                  UICornerstone_FindControl(vp, "vpBadge__txt") != nullptr,
                  "viewport resolves own binding");
            UIInstance vp2 = UICornerstone_CreateViewport(g_uiInstance, UIRect{0, 0, 160, 80});
            UIComponentResultHandle afterDestroy = nullptr;
            if (vp2) {
                afterDestroy = UICornerstone_LoadComponentPackage(
                    vp2, pkgA.c_str(), nullptr, nullptr);
                UICornerstone_DestroyInstance(vp2);
            }
            CHECK(afterDestroy && resStatus(afterDestroy) == 1 &&
                  resStr(afterDestroy, UI_COMPONENT_RESULT_PACKAGE) == "pkg.a" &&
                  resStr(afterDestroy, UI_COMPONENT_RESULT_CONTENT_HASH).size() == 64 &&
                  UICornerstone_ComponentResult_GetBindingCount(afterDestroy) == 2,
                  "result handle remains readable after instance destroy");
            freeRes(afterDestroy);
        }
    }

    // file API + IO/limit errors + thread restriction
    {
        const string path = "cr20261228001_pkg_tmp.json";
        {
            ofstream f(path, ios::binary);
            f << makePkg("file.pkg", "1.0.0", baseComponents());
        }
        auto hf = UICornerstone_LoadComponentPackageFromFile(g_uiInstance, path.c_str(), nullptr, nullptr);
        CHECK(hf && resStatus(hf) == 1 && resStr(hf, UI_COMPONENT_RESULT_PACKAGE) == "file.pkg",
              "package FromFile load");
        freeRes(hf);
        remove(path.c_str());
        auto hi = UICornerstone_LoadComponentPackageFromFile(g_uiInstance, "missing_file_xyz.json", nullptr, nullptr);
        CHECK(hi && resStatus(hi) == 0 && resCode(hi) == UI_COMPONENT_ERR_IO,
              "package FromFile missing -> IO");
        freeRes(hi);
        const string bigPath = "cr20261228001_too_big_pkg_tmp.json";
        {
            ofstream f(bigPath, ios::binary);
            string chunk(1024 * 1024, ' ');
            for (int i = 0; i < 17; ++i) f.write(chunk.data(), static_cast<streamsize>(chunk.size()));
        }
        auto hb = UICornerstone_LoadComponentPackageFromFile(
            g_uiInstance, bigPath.c_str(), nullptr, nullptr);
        CHECK(hb && resStatus(hb) == 0 && resCode(hb) == UI_COMPONENT_ERR_LIMIT,
              "package FromFile size limit");
        freeRes(hb);
        remove(bigPath.c_str());
        const string bigMapPath = "cr20261228001_too_big_map_tmp.json";
        {
            ofstream f(bigMapPath, ios::binary);
            string chunk(1024 * 1024, ' ');
            for (int i = 0; i < 5; ++i) f.write(chunk.data(), static_cast<streamsize>(chunk.size()));
        }
        auto hmb = UICornerstone_BindComponentMapFromFile(g_uiInstance, bigMapPath.c_str());
        CHECK(hmb && resStatus(hmb) == 0 && resCode(hmb) == UI_COMPONENT_ERR_LIMIT,
              "map FromFile size limit");
        freeRes(hmb);
        remove(bigMapPath.c_str());
    }
    {
        UIComponentResultHandle threadHandle = nullptr;
        std::thread th([&]() {
            threadHandle = loadPkg(pkgA);
        });
        th.join();
        CHECK(threadHandle && resStatus(threadHandle) == 0 &&
              resCode(threadHandle) == UI_COMPONENT_ERR_WRONG_THREAD,
              "package load rejects non-UI thread");
        freeRes(threadHandle);
    }
    {
        // direct argument errors / NULL safety
        CHECK(UICornerstone_ComponentResult_GetStatus(nullptr) == 0 &&
              UICornerstone_ComponentResult_GetErrorCode(nullptr) == 0 &&
              UICornerstone_ComponentResult_GetString(nullptr, 0) == nullptr,
              "C ABI NULL handle safe");
        auto hn = UICornerstone_LoadComponentPackage(nullptr, pkgA.c_str(), nullptr, nullptr);
        CHECK(hn && resCode(hn) == UI_COMPONENT_ERR_INVALID_ARGUMENT, "null instance invalid arg");
        freeRes(hn);
        auto hj = UICornerstone_LoadComponentPackage(g_uiInstance, nullptr, nullptr, nullptr);
        CHECK(hj && resCode(hj) == UI_COMPONENT_ERR_INVALID_ARGUMENT, "null json invalid arg");
        freeRes(hj);
        UICornerstone_FreeComponentResult(nullptr);
    }

    // error boundary + exception classification helper
    {
        auto r = ui_component_package::withComponentApiBoundary([]() -> ui_component_package::OperationResult {
            throw std::runtime_error("injected");
        });
        CHECK(r.status == 0 && r.errorCode == UI_COMPONENT_ERR_INTERNAL && !r.diagnostics.empty(),
              "exception boundary std::runtime_error -> INTERNAL");
        auto r2 = ui_component_package::withComponentApiBoundary([]() -> ui_component_package::OperationResult {
            throw std::bad_alloc();
        });
        CHECK(r2.status == 0 && r2.errorCode == UI_COMPONENT_ERR_INTERNAL,
              "exception boundary bad_alloc -> INTERNAL");
        auto r3 = ui_component_package::withComponentApiBoundary([]() -> ui_component_package::OperationResult {
            throw nlohmann::json::parse_error::create(101, 1, "bad json", nullptr);
        });
        CHECK(r3.status == 0 && r3.errorCode == UI_COMPONENT_ERR_JSON_SYNTAX,
              "exception boundary parse_error -> JSON_SYNTAX");
    }

    // limits (cheap variants)
    {
        expectFail(string(UI_COMPONENT_PACKAGE_MAX_BYTES + 1, ' '), UI_COMPONENT_ERR_LIMIT,
                   "package byte size limit");
        // deep JSON via strict parser
        string deep = "{\"a\":" + string(65, '[') + "0" + string(65, ']') + "}";
        expectFail(deep, UI_COMPONENT_ERR_JSON_DEPTH, "package strict json depth limit");
        json many;
        for (int i = 0; i <= UI_COMPONENT_MAX_COMPONENTS; ++i) {
            string n = "C" + to_string(i);
            many[n] = {{"template", {{"type", "panel"}}}};
        }
        expectFail(makePkg("many", "1", many), UI_COMPONENT_ERR_LIMIT, "component count limit 1025");
        auto emptyMap = loadMap(R"({"format":"cornerstone.component-map","version":1,"bindings":[]})");
        CHECK(emptyMap && resCode(emptyMap) == UI_COMPONENT_ERR_MAP_STRUCTURE,
              "map empty bindings reject");
        freeRes(emptyMap);
    }

    {
        // Nested default parts depth 9 -> LIMIT
        json c;
        for (int i = 0; i <= 9; ++i) {
            string name = "C" + to_string(i);
            if (i < 9) {
                string next = "C" + to_string(i + 1);
                json def = json::object();
                def["parts"] = json::object();
                def["parts"]["next"] = json::object({{"id", "n"}, {"schema", next}});
                def["template"] = json::object();
                def["template"]["type"] = "panel";
                def["template"]["children"] = json::array({json::object({{"type", next}, {"id", "n"}})});
                c[name] = def;
            } else {
                json def = json::object();
                def["template"] = json::object({{"type", "panel"}});
                c[name] = def;
            }
        }
        json nested = json::object();
        for (int i = 8; i >= 0; --i) {
            json pv = json::object();
            pv["parts"] = nested;
            nested = json::object({{"next", pv}});
        }
        json top;
        top["template"] = json::object({{"type", "panel"}, {"children", json::array({
            json::object({{"type", "C0"}, {"id", "c0"}, {"parts", nested}})
        })}});
        c["Top"] = top;
        expectFail(makePkg("deep.parts", "1", c), UI_COMPONENT_ERR_LIMIT,
                   "nested default parts depth 9 limit");
    }
    {
        // 28 reserved names precise package check, target==source skipped default conflict
        json c;
        c["menu-item"] = {{"template", {{"type", "panel"}}}};
        auto hm = loadPkg(makePkg("mi", "1", c));
        CHECK(hm && resStatus(hm) == 1, "menu-item component name allowed in package");
        freeRes(hm);
        // fresh package with skipped default binding: map target==source still occupied -> conflict
        json dc;
        dc["Badge"] = {{"template", {{"type", "panel"}}}};
        auto hd = loadPkg(makePkg("pkg.dup", "1.0.0", dc));
        CHECK(hd && resStatus(hd) == 1 &&
              UICornerstone_ComponentResult_GetBindingCount(hd) == 0 &&
              hasDiag(hd, UI_COMPONENT_WARN_DEFAULT_BINDING_SKIPPED),
              "package skipped default binding loaded");
        freeRes(hd);
        auto ht = loadMap(makeMap("pkg.dup", "1.0.0", {{"Badge", "Badge"}}));
        CHECK(ht && resStatus(ht) == 0 && resCode(ht) == UI_COMPONENT_ERR_TARGET_CONFLICT,
              "map skipped-default target==source occupied target conflict");
        freeRes(ht);
    }
    {
        // Control node count boundary: 16384 accepted, 16385 rejected
        UIInstance vp = UICornerstone_CreateViewport(g_uiInstance, UIRect{0, 0, 160, 80});
        CHECK(vp != nullptr, "node limit viewport created");
        if (vp) {
            auto makeBig = [](int children) {
                json c;
                json t = json::object({{"type", "panel"}});
                json ch = json::array();
                for (int i = 0; i < children; ++i)
                    ch.push_back(json::object({{"type", "label"}, {"id", "x"}}));
                t["children"] = ch;
                c["Big"] = {{"template", t}};
                return makePkg("big", "1", c);
            };
            string okJson = makeBig(UI_COMPONENT_MAX_CONTROL_NODES - 1);
            auto ho = UICornerstone_LoadComponentPackage(vp, okJson.c_str(), nullptr, nullptr);
            CHECK(ho && resStatus(ho) == 1, "control node count 16384 accepted (incl root)");
            freeRes(ho);
            json c;
            json t = json::object({{"type", "panel"}});
            json ch = json::array();
            for (int i = 0; i < UI_COMPONENT_MAX_CONTROL_NODES; ++i)
                ch.push_back(json::object({{"type", "label"}, {"id", "x"}}));
            t["children"] = ch;
            c["Big2"] = {{"template", t}};
            auto hb = UICornerstone_LoadComponentPackage(
                vp, makePkg("big2", "1", c).c_str(), nullptr, nullptr);
            CHECK(hb && resStatus(hb) == 0 && resCode(hb) == UI_COMPONENT_ERR_LIMIT,
                  "control node count 16385 limit");
            freeRes(hb);
        }
    }

    // ── 上限/边界（独立子视口避免污染主实例状态） ──
    {
        // map groups 1025 / entries 4097 / bytes limit
        json m;
        m["format"] = "cornerstone.component-map";
        m["version"] = 1;
        m["bindings"] = json::array();
        for (int i = 0; i < 1025; ++i) {
            json g = json::object();
            g["package"] = "g" + to_string(i);
            g["packageVersion"] = "1";
            g["map"] = json::object({{"A", "B"}});
            m["bindings"].push_back(g);
        }
        auto hg = loadMap(m.dump());
        CHECK(hg && resStatus(hg) == 0 && resCode(hg) == UI_COMPONENT_ERR_LIMIT,
              "map group count 1025 limit");
        freeRes(hg);
        json m2;
        m2["format"] = "cornerstone.component-map";
        m2["version"] = 1;
        json mapObj = json::object();
        for (int i = 0; i < 4097; ++i) mapObj["K" + to_string(i)] = "V" + to_string(i);
        m2["bindings"] = json::array({json::object({{"package", "p"}, {"packageVersion", "1"}, {"map", mapObj}})});
        auto he = loadMap(m2.dump());
        CHECK(he && resStatus(he) == 0 && resCode(he) == UI_COMPONENT_ERR_LIMIT,
              "map entry count 4097 limit");
        freeRes(he);
        string hugeMap = string(UI_COMPONENT_MAP_MAX_BYTES + 1, ' ');
        auto hb = loadMap(hugeMap);
        CHECK(hb && resStatus(hb) == 0 && resCode(hb) == UI_COMPONENT_ERR_LIMIT,
              "map byte size limit");
        freeRes(hb);
    }
    {
        // component count boundary 1024 accepted (fresh viewport)
        UIInstance vp = UICornerstone_CreateViewport(g_uiInstance, UIRect{0, 0, 200, 120});
        CHECK(vp != nullptr, "limit viewport created");
        if (vp) {
            json comps;
            for (int i = 0; i < UI_COMPONENT_MAX_COMPONENTS; ++i) {
                string n = "C" + to_string(i);
                comps[n] = {{"template", {{"type", "panel"}}}};
            }
            auto hp = UICornerstone_LoadComponentPackage(vp, makePkg("cmp1024", "1", comps).c_str(),
                                                         nullptr, nullptr);
            CHECK(hp && resStatus(hp) == 1 &&
                  UICornerstone_ComponentResult_GetBindingCount(hp) == UI_COMPONENT_MAX_COMPONENTS,
                  "component count 1024 accepted");
            freeRes(hp);
        }
    }
    {
        // package count 256/257 (fresh viewport)
        UIInstance vp = UICornerstone_CreateViewport(g_uiInstance, UIRect{0, 0, 200, 120});
        CHECK(vp != nullptr, "package limit viewport created");
        if (vp) {
            auto loadTiny = [&](int i) {
                json c;
                c["P" + to_string(i)] = {{"template", {{"type", "panel"}}}};
                return UICornerstone_LoadComponentPackage(
                    vp, makePkg("p" + to_string(i), "1", c).c_str(), nullptr, nullptr);
            };
            bool allOk = true;
            for (int i = 0; i < UI_COMPONENT_MAX_PACKAGES_PER_INSTANCE; ++i) {
                auto h = loadTiny(i);
                if (!h || resStatus(h) != 1) allOk = false;
                freeRes(h);
            }
            CHECK(allOk, "package count 256 accepted");
            auto h257 = loadTiny(UI_COMPONENT_MAX_PACKAGES_PER_INSTANCE);
            CHECK(h257 && resStatus(h257) == 0 && resCode(h257) == UI_COMPONENT_ERR_LIMIT,
                  "package count 257 limit");
            freeRes(h257);
        }
    }
    {
        // binding count 4096/4097 (fresh viewport): 128 packages x 32 unique components
        UIInstance vp = UICornerstone_CreateViewport(g_uiInstance, UIRect{0, 0, 200, 120});
        CHECK(vp != nullptr, "binding limit viewport created");
        if (vp) {
            bool allOk = true;
            for (int p = 0; p < 128; ++p) {
                json comps;
                for (int c = 0; c < 32; ++c)
                    comps["B" + to_string(p) + "_" + to_string(c)] =
                        {{"template", {{"type", "panel"}}}};
                auto h = UICornerstone_LoadComponentPackage(
                    vp, makePkg("bp" + to_string(p), "1", comps).c_str(), nullptr, nullptr);
                if (!h || resStatus(h) != 1) allOk = false;
                freeRes(h);
            }
            CHECK(allOk, "binding count 4096 accepted");
            json extra;
            extra["ExtraOne"] = {{"template", {{"type", "panel"}}}};
            auto h4097 = UICornerstone_LoadComponentPackage(
                vp, makePkg("bp_extra", "1", extra).c_str(), nullptr, nullptr);
            CHECK(h4097 && resStatus(h4097) == 0 && resCode(h4097) == UI_COMPONENT_ERR_LIMIT,
                  "binding count 4097 limit");
            freeRes(h4097);
        }
    }

    printf("== CR20261228001 component packages: pass=%d fail=%d ==\n", g_pass, g_fail);
    fflush(stdout);
}

class ComponentPackageApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_component_package"); return true; }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 3 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<ComponentPackageApp>(argc, argv);
}
