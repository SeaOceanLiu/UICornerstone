// CR20261130002：主题布尔声明（shadow/border-visible/变体/显式优先/状态忽略）
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Label.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;
shared_ptr<Label> g_lbl;

Label* findLabel(const string& id) {
    for (auto& ch : BENCH->getChildren()) {
        auto* l = dynamic_cast<Label*>(ch.get());
        if (l && l->getJsonId() == id) return l;
    }
    return nullptr;
}

void applyTheme(const char* styles) {
    string json = string("{\"styles\":[") + styles + "]}";
    UICornerstone_ApplyTheme(g_uiInstance, json.c_str());
}

void setup() {
    g_lbl = make_shared<Label>(nullptr, SRect(20, 20, 160, 28));
    g_lbl->setFontSize(18);
    g_lbl->setCaption("bool");
    g_lbl->setThemeClasses({"lbl"});
    BENCH->addControl(g_lbl);
    g_lbl->create();

    // 显式布尔（顶层）与对象形式 shadow
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"label","id":"lbl_exp","classes":["lbl"],"rect":{"x":20,"y":60,"w":160,"h":28},"caption":"exp","shadow":false},
        {"type":"label","id":"lbl_obj","classes":["lbl"],"rect":{"x":20,"y":100,"w":160,"h":28},"caption":"obj",
         "shadow":{"enabled":false,"offset":{"x":3,"y":4}}}
    ]})");
}

void runChecks() {
    Control* lbl = static_cast<Control*>(g_lbl.get());

    // T1/T2/T10：全局布尔生效；状态内布尔忽略
    applyTheme(R"({"selector":".lbl","declarations":{"shadow":true,"text-shadow":"#00000080","shadow-offset-x":2,"shadow-offset-y":1}},)"
               R"({"selector":".lbl:hover","declarations":{"shadow":false}})");
    int b = 0;
    CHECK(UICornerstone_GetBool(g_uiInstance, lbl, "shadow", &b) == 1 && b == 1, "T1 theme shadow:true enables");
    float fx = 0, fy = 0;
    CHECK(UICornerstone_GetFloat(g_uiInstance, lbl, "shadow-offset-x", &fx) == 1 && std::fabs(fx - 2.0f) < 0.01f,
          "T2 shadow offset x");
    CHECK(UICornerstone_GetFloat(g_uiInstance, lbl, "shadow-offset-y", &fy) == 1 && std::fabs(fy - 1.0f) < 0.01f,
          "T2b shadow offset y");
    CHECK(UICornerstone_GetBool(g_uiInstance, lbl, "shadow", &b) == 1 && b == 1,
          "T10 state-qualified bool ignored (global stays on)");

    // T3 字符串 true/false
    applyTheme(R"({"selector":".lbl","declarations":{"shadow":"false"}})");
    CHECK(UICornerstone_GetBool(g_uiInstance, lbl, "shadow", &b) == 1 && b == 0, "T3 string false disables");
    applyTheme(R"({"selector":".lbl","declarations":{"shadow":"true"}})");
    CHECK(UICornerstone_GetBool(g_uiInstance, lbl, "shadow", &b) == 1 && b == 1, "T3b string true enables");

    // T4 数值键不误伤
    applyTheme(R"({"selector":".lbl","declarations":{"font-size":1}})");
    int fs = 0;
    CHECK(UICornerstone_GetInt(g_uiInstance, lbl, "font-size", &fs) == 1 && fs == 1, "T4 font-size:1 stays numeric");

    // T5 其它布尔键
    applyTheme(R"({"selector":".lbl","declarations":{"border-visible":true}})");
    CHECK(UICornerstone_GetBool(g_uiInstance, lbl, "border-visible", &b) == 1 && b == 1,
          "T5 border-visible bool applies");

    // T6 变体中的布尔
    UICornerstone_ApplyTheme(g_uiInstance,
        R"({"styles":[{"selector":".lbl","declarations":{"shadow":false}}],)"
        R"("variants":{"dark":{"styles":[{"selector":".lbl","declarations":{"shadow":true}}]}}})");
    CHECK(UICornerstone_SetThemeVariant(g_uiInstance, "dark") == 1, "T6 variant set");
    CHECK(UICornerstone_GetBool(g_uiInstance, lbl, "shadow", &b) == 1 && b == 1, "T6b variant bool applies");

    // T7 显式顶层布尔优先
    applyTheme(R"({"selector":".lbl","declarations":{"shadow":true}})");
    Label* exp = findLabel("lbl_exp");
    CHECK(exp != nullptr, "T7 explicit label loaded");
    if (exp) {
        CHECK(UICornerstone_GetBool(g_uiInstance, static_cast<Control*>(exp), "shadow", &b) == 1 && b == 0,
              "T7b explicit shadow:false wins over theme true");
    }

    // T12 对象形式 shadow.enabled 显式优先 + offset 保留
    Label* obj = findLabel("lbl_obj");
    CHECK(obj != nullptr, "T12 object-shadow label loaded");
    if (obj) {
        Control* oc = static_cast<Control*>(obj);
        CHECK(UICornerstone_GetBool(g_uiInstance, oc, "shadow", &b) == 1 && b == 0,
              "T12b object shadow.enabled:false wins");
        CHECK(UICornerstone_GetFloat(g_uiInstance, oc, "shadow-offset-x", &fx) == 1 && std::fabs(fx - 3.0f) < 0.01f,
              "T12c object offset x explicit");
        CHECK(UICornerstone_GetFloat(g_uiInstance, oc, "shadow-offset-y", &fy) == 1 && std::fabs(fy - 4.0f) < 0.01f,
              "T12d object offset y explicit");
    }

    printf("== CR20261130002 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class ThemeBoolApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_theme_bool");
        setup();
        return true;
    }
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
    return TestRunMain<ThemeBoolApp>(argc, argv);
}
