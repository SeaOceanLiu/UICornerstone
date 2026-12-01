// CR20261130003：复合控件 caption text-shadow-blur 转发（宿主持久化）
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "CheckBox.h"
#include "ColorPicker.h"
#include "Label.h"
#include "PlatformUtils.h"
#include "ProgressBar.h"
#include "Slider.h"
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
shared_ptr<Button> g_btn;
shared_ptr<CheckBox> g_chk;
shared_ptr<ProgressBar> g_bar;
shared_ptr<Slider> g_sld;
shared_ptr<ColorPicker> g_cp;

Control* ctlOf(shared_ptr<ControlImpl> c) { return static_cast<Control*>(c.get()); }

float gf(Control* c, const char* p) { float v = -1; UICornerstone_GetFloat(g_uiInstance, c, p, &v); return v; }
int gb(Control* c, const char* p) { int v = -1; UICornerstone_GetBool(g_uiInstance, c, p, &v); return v; }

void applyTheme(const char* styles) {
    string json = string("{\"styles\":[") + styles + "]}";
    UICornerstone_ApplyTheme(g_uiInstance, json.c_str());
}

template<typename T>
T* findById(const string& id) {
    for (auto& ch : BENCH->getChildren()) {
        auto* p = dynamic_cast<T*>(ch.get());
        if (p && p->getJsonId() == id) return p;
    }
    return nullptr;
}

void setup() {
    g_btn = make_shared<Button>(nullptr, SRect(20, 20, 160, 32));
    g_btn->setCaption("Blur");
    BENCH->addControl(g_btn); g_btn->create();

    g_chk = make_shared<CheckBox>(nullptr, SRect(20, 60, 160, 28));
    BENCH->addControl(g_chk); g_chk->create();
    UICornerstone_SetString(g_uiInstance, static_cast<Control*>(g_chk.get()), "caption", "Blur");

    g_bar = make_shared<ProgressBar>(nullptr, SRect(20, 100, 160, 24));
    BENCH->addControl(g_bar); g_bar->create();

    g_sld = make_shared<Slider>(nullptr, SRect(20, 140, 160, 28));
    BENCH->addControl(g_sld); g_sld->create();

    g_cp = make_shared<ColorPicker>(nullptr, SRect(20, 180, 160, 28));
    BENCH->addControl(g_cp); g_cp->create();
}

void runChecks() {
    Control* btn = ctlOf(g_btn);
    Control* chk = ctlOf(g_chk);
    Control* bar = ctlOf(g_bar);
    Control* sld = ctlOf(g_sld);
    Control* cp  = ctlOf(g_cp);

    // T1 五类宿主读写
    Control* all[] = {btn, chk, bar, sld, cp};
    const char* names[] = {"button", "check-box", "progress-bar", "slider", "color-picker"};
    for (int i = 0; i < 5; ++i) {
        CHECK(UICornerstone_SetFloat(g_uiInstance, all[i], "text-shadow-blur", 2.0f) == 1 &&
              std::fabs(gf(all[i], "text-shadow-blur") - 2.0f) < 0.01f, names[i]);
    }

    // T2 重置后 caption Label 同步（Button/CheckBox 有公开 caption-label）
    UICornerstone_SetFloat(g_uiInstance, btn, "text-shadow-blur", 0.0f);
    UICornerstone_SetFloat(g_uiInstance, chk, "text-shadow-blur", 0.0f);
    UICornerstone_SetFloat(g_uiInstance, btn, "text-shadow-blur", 2.0f);
    UICornerstone_SetFloat(g_uiInstance, chk, "text-shadow-blur", 2.0f);
    void* capBtn = nullptr;
    void* capChk = nullptr;
    CHECK(UICornerstone_GetPtr(g_uiInstance, btn, "caption-label", &capBtn) == 1 && capBtn,
          "T2 button caption-label");
    if (capBtn) {
        float v = -1;
        UICornerstone_GetFloat(g_uiInstance, static_cast<Control*>(capBtn), "text-shadow-blur", &v);
        CHECK(std::fabs(v - 2.0f) < 0.01f, "T2b button caption blur synced");
    }
    UICornerstone_GetPtr(g_uiInstance, chk, "caption-label", &capChk);
    if (capChk) {
        float v = -1;
        UICornerstone_GetFloat(g_uiInstance, static_cast<Control*>(capChk), "text-shadow-blur", &v);
        CHECK(std::fabs(v - 2.0f) < 0.01f, "T2c checkbox caption blur synced");
    }

    // T3 type 选择器 button/check-box
    applyTheme(R"({"selector":"button","declarations":{"shadow":true,"text-shadow":"#00000080","shadow-offset-x":1,"shadow-offset-y":1,"text-shadow-blur":2}},)"
               R"({"selector":"check-box","declarations":{"shadow":true,"text-shadow":"#00000080","shadow-offset-x":1,"shadow-offset-y":1,"text-shadow-blur":2}})");
    CHECK(gb(btn, "shadow") == 1 && std::fabs(gf(btn, "text-shadow-blur") - 2.0f) < 0.01f, "T3 button type rule");
    CHECK(gb(chk, "shadow") == 1 && std::fabs(gf(chk, "text-shadow-blur") - 2.0f) < 0.01f, "T3b check-box type rule");

    // T4 type 选择器 progress-bar/slider/color-picker（宿主属性；ColorPicker 无公开 closed-label）
    applyTheme(R"({"selector":"progress-bar","declarations":{"shadow":true,"shadow-offset-x":1,"shadow-offset-y":1,"text-shadow-blur":2}},)"
               R"({"selector":"slider","declarations":{"shadow":true,"shadow-offset-x":1,"shadow-offset-y":1,"text-shadow-blur":2}},)"
               R"({"selector":"color-picker","declarations":{"shadow":true,"shadow-offset-x":1,"shadow-offset-y":1,"text-shadow-blur":2}})");
    CHECK(gb(bar, "shadow") == 1 && std::fabs(gf(bar, "text-shadow-blur") - 2.0f) < 0.01f, "T4 progress-bar type rule");
    CHECK(gb(sld, "shadow") == 1 && std::fabs(gf(sld, "text-shadow-blur") - 2.0f) < 0.01f, "T4b slider type rule");
    CHECK(gb(cp, "shadow") == 1 && std::fabs(gf(cp, "text-shadow-blur") - 2.0f) < 0.01f, "T4c color-picker type rule");

    // T5 JSON 顶层与 shadow.blur
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"button","id":"btn_json","rect":{"x":20,"y":220,"w":160,"h":32},"caption":"J","text-shadow-blur":3},
        {"type":"button","id":"btn_obj","rect":{"x":20,"y":260,"w":160,"h":32},"caption":"O","shadow":{"enabled":true,"blur":4}}
    ]})");
    Button* jb = findById<Button>("btn_json");
    CHECK(jb != nullptr && std::fabs(gf(static_cast<Control*>(jb), "text-shadow-blur") - 3.0f) < 0.01f,
          "T5 JSON top-level text-shadow-blur");
    Button* ob = findById<Button>("btn_obj");
    CHECK(ob != nullptr && std::fabs(gf(static_cast<Control*>(ob), "text-shadow-blur") - 4.0f) < 0.01f,
          "T5b JSON shadow.blur");

    // T6 懒建/重建路径
    g_btn->setCaptionLabel(make_shared<Label>(nullptr, SRect(0, 0, 0, 0)));
    CHECK(std::fabs(gf(btn, "text-shadow-blur") - 2.0f) < 0.01f, "T6 button host blur after setCaptionLabel");
    if (capBtn) {
        void* nc = nullptr;
        UICornerstone_GetPtr(g_uiInstance, btn, "caption-label", &nc);
        if (nc) {
            float v = -1;
            UICornerstone_GetFloat(g_uiInstance, static_cast<Control*>(nc), "text-shadow-blur", &v);
            CHECK(std::fabs(v - 2.0f) < 0.01f, "T6b button new caption blur");
        }
    }
    UICornerstone_SetBool(g_uiInstance, sld, "show-value-label", 0);
    UICornerstone_SetBool(g_uiInstance, sld, "show-value-label", 1);
    CHECK(std::fabs(gf(sld, "text-shadow-blur") - 2.0f) < 0.01f, "T6c slider valueLabel toggle");

    // T9 内嵌 blur 重建（内嵌 5 胜出顶层 2）
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"button","id":"btn_inner","rect":{"x":20,"y":300,"w":160,"h":32},"caption":"I","text-shadow-blur":2,
         "caption-label":{"shadow":{"enabled":true,"blur":5}}}
    ]})");
    Button* ib = findById<Button>("btn_inner");
    CHECK(ib != nullptr, "T9 inner button loaded");
    if (ib) {
        CHECK(std::fabs(gf(static_cast<Control*>(ib), "text-shadow-blur") - 5.0f) < 0.01f,
              "T9b inner blur wins over top-level");
        ib->setCaptionLabel(make_shared<Label>(nullptr, SRect(0, 0, 0, 0)));
        CHECK(std::fabs(gf(static_cast<Control*>(ib), "text-shadow-blur") - 5.0f) < 0.01f,
              "T9c inner blur survives rebuild");
    }

    // T10 create 前 JSON shadow{enabled,offset,blur}
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"progress-bar","id":"bar_j","rect":{"x":20,"y":340,"w":160,"h":24},"shadow":{"enabled":true,"offset":{"x":1,"y":1},"blur":2}},
        {"type":"slider","id":"sld_j","rect":{"x":20,"y":380,"w":160,"h":28},"shadow":{"enabled":true,"offset":{"x":1,"y":1},"blur":2}},
        {"type":"color-picker","id":"cp_j","rect":{"x":20,"y":420,"w":160,"h":28},"shadow":{"enabled":true,"offset":{"x":1,"y":1},"blur":2}}
    ]})");
    ProgressBar* jbar = findById<ProgressBar>("bar_j");
    Slider* jsld = findById<Slider>("sld_j");
    ColorPicker* jcp = findById<ColorPicker>("cp_j");
    CHECK(jbar && gb(static_cast<Control*>(jbar), "shadow") == 1 &&
          std::fabs(gf(static_cast<Control*>(jbar), "text-shadow-blur") - 2.0f) < 0.01f,
          "T10 progress-bar JSON shadow before create");
    CHECK(jsld && gb(static_cast<Control*>(jsld), "shadow") == 1 &&
          std::fabs(gf(static_cast<Control*>(jsld), "shadow-offset-x") - 1.0f) < 0.01f,
          "T10b slider JSON shadow before create");
    CHECK(jcp && gb(static_cast<Control*>(jcp), "shadow") == 1 &&
          std::fabs(gf(static_cast<Control*>(jcp), "text-shadow-blur") - 2.0f) < 0.01f,
          "T10c color-picker JSON shadow before create");

    printf("== CR20261130003 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class BlurApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_caption_blur");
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
    return TestRunMain<BlurApp>(argc, argv);
}
