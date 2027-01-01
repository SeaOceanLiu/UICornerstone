// CR20261203005：EmbeddedPart v2（WinFrame title-label / close-button）
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <set>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "EmbeddedConfig.h"
#include "Label.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"
#include "WinFrame.h"

using namespace std;

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool checkRegistrySchema() {
    // 兼容 build/test/Debug（../../../docs）与 build/<backend>/test/Debug（../../../../docs）
    std::ifstream in(Platform::GetBasePath() + "../../../docs/schema/declarative-ui.schema.json");
    if (!in) in.open(Platform::GetBasePath() + "../../../../docs/schema/declarative-ui.schema.json");
    if (!in) { CHECK(false, "E9 registry schema file"); return false; }
    nlohmann::json schema;
    in >> schema;
    bool ok = true;
    std::set<std::string> seen;
    for (const auto& d : embeddedDescriptorSnapshot()) {
        if (!schema["$defs"].contains(d.host)) {
            CHECK(false, "E9 registry schema host"); ok = false; continue;
        }
        const auto& props = schema["$defs"][d.host]["properties"];
        if (!props.contains(d.key) || !props[d.key].contains("x-embedded-control")) {
            CHECK(false, "E9 registry schema entry"); ok = false; continue;
        }
        const auto& ec = props[d.key]["x-embedded-control"];
        auto sameArray = [](const nlohmann::json& a, const std::vector<std::string>& b) {
            if (!a.is_array() || a.size() != b.size()) return false;
            for (size_t i = 0; i < b.size(); ++i)
                if (!a[i].is_string() || a[i].get<std::string>() != b[i]) return false;
            return true;
        };
        bool same = ec.value("schema", string()) == d.schema &&
                    ec.value("persist", string()) == d.persist &&
                    ec.value("handle", string()) == d.key &&
                    ec.value("lazy", true) == d.lazy &&
                    ec.value("owned", true) == true &&
                    ec.value("serializable", true) == true &&
                    sameArray(ec.value("include", nlohmann::json::array()), d.include) &&
                    sameArray(ec.value("exclude", nlohmann::json::array()), d.exclude) &&
                    sameArray(ec.value("hostForwarded", nlohmann::json::array()), d.hostForwarded);
        for (const char* req : {"schema", "persist", "handle", "group", "ownership",
                                "apply", "include", "exclude", "hostForwarded",
                                "propertyMap", "lazy", "owned", "serializable"}) {
            if (!ec.contains(req)) same = false;
        }
        if (same && ec.contains("propertyMap")) {
            for (const auto& kv : d.propertyMap)
                same = same && ec["propertyMap"].contains(kv.first) &&
                       ec["propertyMap"][kv.first].get<string>() == kv.second;
            same = same && ec["propertyMap"].size() == d.propertyMap.size();
        }
        CHECK(same, (string("E9 registry/schema ") + d.key).c_str());
        ok = ok && same;
        seen.insert(d.host + "|" + d.key);
    }
    // 反向检查：schema 注解 ↔ M2 descriptors（V1 caption-label 例外清单明确排除）
    for (auto hostIt = schema["$defs"].begin(); hostIt != schema["$defs"].end(); ++hostIt) {
        const string host = hostIt.key();
        if (!hostIt.value().is_object() || !hostIt.value().contains("properties")) continue;
        const auto& props = hostIt.value()["properties"];
        for (auto propIt = props.begin(); propIt != props.end(); ++propIt) {
            if (!propIt.value().is_object() ||
                !propIt.value().contains("x-embedded-control")) continue;
            const string key = propIt.key();
            // V1 例外：Button/CheckBox caption-label 走 V1 路径（无 M2 descriptor）
            if (key == "caption-label" && (host == "button" || host == "check-box")) continue;
            const bool found = seen.count(host + "|" + key) != 0;
            CHECK(found, (string("E9 schema/registry reverse ") + host + "." + key).c_str());
            ok = ok && found;
        }
    }
    return ok;
}

bool g_done = false;
int g_frame = 0;

WinFrame* wf(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<WinFrame*>(static_cast<Control*>(h)) : nullptr;
}

string hx(const SColor& c) { return c.toHex(true); }

void runChecks() {
    checkRegistrySchema();
    const char* layout = R"({"controls":[{"type":"win-frame","id":"wfEmb2",
        "rect":{"x":20,"y":20,"w":360,"h":220},"title":"Host",
        "font":{"name":"maplemono-nf-cn-regular","size":16},
        "colors":{"text":"#AABBCCFF","close-button":{"normal":"#FF0000FF"}},
        "title-label":{
            "font":{"name":"harmonyos-sans-sc-regular","size":22,"style":["bold","italic"]},
            "alignment":"center","line-height":24,"line-spacing-ratio":1.3,
            "colors":{"text":{"normal":"#112233FF"}},
            "shadow":{"enabled":true,"offset":{"x":3,"y":4},"blur":5}
        },
        "close-button":{"colors":{"background":{
            "normal":"#102030FF","hover":"#203040FF",
            "pressed":"#304050FF","disabled":"#405060FF"}}}
    }]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "E1 load win-frame embedded parts");
    WinFrame* w = wf("wfEmb2");
    CHECK(w != nullptr, "E1b win-frame found");
    if (!w) { printf("== CR20261203005 embedded v2: pass=%d fail=%d ==\n", g_pass, g_fail); return; }

    auto label = w->getTitleLabel();
    CHECK(label != nullptr, "E1c title-label exists");
    if (label) {
        CHECK(label->getAlignmentMode() == AlignmentMode::AM_CENTER, "E1d title-label alignment");
        CHECK(label->getLineHeight() == 24, "E1e title-label line-height");
        CHECK(std::abs(label->getLineSpacingRatio() - 1.3f) < 0.001f,
              "E1f title-label line-spacing-ratio");
        CHECK(label->getFontName() == FontName::HarmonyOS_Sans_SC_Regular,
              "E1g title-label font name (inner wins)");
        CHECK(label->getFontSize() == 22, "E1h title-label font size (inner wins)");
        CHECK(label->GetFontStyle() == 3, "E1h2 title-label font style array OR");
        SColor text;
        CHECK(label->getColorProperty(PropertyNames::kText, text) &&
              hx(text) == "#112233FF", "E1i title-label text color");
        CHECK(label->isShadowEnabled(), "E1j title-label shadow enabled");
        CHECK(label->getShadowOffset().x == 3 && label->getShadowOffset().y == 4,
              "E1k title-label shadow offset");
        float blur = 0;
        CHECK(label->getFloatProperty(PropertyNames::kTextShadowBlur, blur) && blur == 5,
              "E1l title-label shadow blur");
    }

    // E9b：object 型 part 字段 rect（合成配置，验证 applier 的 setRect 路径）
    if (label) {
        auto rectCfg = make_shared<EmbeddedConfig>();
        rectCfg->persist = "test-rect";
        rectCfg->schema = "label";
        rectCfg->handle = "title-label";
        rectCfg->include = {"rect"};
        rectCfg->lazy = false;
        rectCfg->value = {{"rect", {{"x", 5}, {"y", 6}, {"w", 120}, {"h", 18}}}};
        g_uiInstance->registerEmbeddedConfig(w, rectCfg);
        g_uiInstance->applyEmbeddedConfigs(w);
        SRect r = label->getRect();
        CHECK(r.left == 5 && r.top == 6 && r.width == 120 && r.height == 18,
              "E9b rect object applied via setRect");

        auto excludedCfg = make_shared<EmbeddedConfig>();
        excludedCfg->persist = "test-rect-exclude";
        excludedCfg->schema = "label";
        excludedCfg->handle = "title-label";
        excludedCfg->include = {"rect"};
        excludedCfg->exclude = {"rect.x"};
        excludedCfg->lazy = false;
        excludedCfg->value = {{"rect", {{"x", 99}, {"y", 99}, {"w", 99}, {"h", 99}}}};
        g_uiInstance->registerEmbeddedConfig(w, excludedCfg);
        g_uiInstance->applyEmbeddedConfigs(w);
        r = label->getRect();
        CHECK(r.left == 5 && r.top == 6 && r.width == 120 && r.height == 18,
              "E9c rect leaf exclude is rejected, not half-applied");
    }

    // E5：主题晚应用不得覆盖 embedded shadow.enabled（bool 显式值）
    CHECK(UICornerstone_ApplyTheme(g_uiInstance,
        R"({"styles":[{"selector":"label","declarations":{"shadow":false}}]})") == 1,
        "E5 theme apply");
    if (label)
        CHECK(label->isShadowEnabled(), "E5b embedded shadow.enabled survives late theme");

    auto close = w->getCloseButton();
    CHECK(close != nullptr, "E3 close-button exists");
    if (close) {
        auto bg = close->getBackgroundStateColor();
        CHECK(hx(bg.getNormal()) == "#102030FF" &&
              hx(bg.getHover()) == "#203040FF" &&
              hx(bg.getPressed()) == "#304050FF" &&
              hx(bg.getDisabled()) == "#405060FF",
              "E3b close-button four states (embedded wins alias)");
    }

    // E2：显式 recreate 路径回放（setContext 触发 ControlImpl::recreate）
    w->setRect({40, 40, 380, 240});
    w->setContext(w->getContext());
    if (label) {
        CHECK(label->getAlignmentMode() == AlignmentMode::AM_CENTER &&
              label->getFontSize() == 22 &&
              label->getLineHeight() == 24,
              "E2 title-label survives recreate");
    }
    if (close) {
        CHECK(hx(close->getBackgroundStateColor().getNormal()) == "#102030FF",
              "E2b close-button survives recreate");
    }

    // E4：重载后配置仍按新布局应用（旧布局被释放）
    CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "E4 reload");
    w = wf("wfEmb2");
    CHECK(w != nullptr, "E4b reload win-frame");
    if (w && w->getTitleLabel()) {
        CHECK(w->getTitleLabel()->getFontSize() == 22, "E4c reload title-label");
        SColor text;
        CHECK(w->getTitleLabel()->getColorProperty(PropertyNames::kText, text) &&
              hx(text) == "#112233FF", "E4d reload title-label color");
    }

    printf("== CR20261203005 embedded v2: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class EmbeddedV2App : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_embedded_v2"); return true; }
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
    return TestRunMain<EmbeddedV2App>(argc, argv);
}
