// CR20261130001：ColorPicker 当前颜色属性读回（C ABI）
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "ColorPicker.h"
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
shared_ptr<ColorPicker> g_cp;
int g_colorChanged = 0;

void onColorChanged(UIControlHandle, const UIEventData*, void*) { ++g_colorChanged; }

string getStr(Control* ctl, const char* prop, bool* ok = nullptr) {
    char buf[64] = {0};
    int len = 0;
    const int r = UICornerstone_GetString(g_uiInstance, ctl, prop, buf, (int)sizeof(buf), &len);
    if (ok) *ok = (r != 0);
    return r ? string(buf) : string();
}

void setup() {
    g_cp = make_shared<ColorPicker>(nullptr, SRect(20, 20, 160, 28));
    BENCH->addControl(g_cp);
    g_cp->create();
    UICornerstone_SetCallback(g_uiInstance, static_cast<Control*>(g_cp.get()),
                              "color-changed", &onColorChanged, nullptr);
}

void runChecks() {
    Control* cp = static_cast<Control*>(g_cp.get());
    bool ok = false;

    // T1 默认读回
    string def = getStr(cp, "color", &ok);
    CHECK(ok && def.size() == 9 && def[0] == '#', "T1 default color readable as #RRGGBBAA");
    UIColor c0{};
    CHECK(UICornerstone_GetColor(g_uiInstance, cp, "color", &c0) == 1, "T1b GetColor default");

    // T2 6 位归一
    CHECK(UICornerstone_SetString(g_uiInstance, cp, "color", "#112233") == 1, "T2 SetString 6-digit");
    UIColor c{};
    UICornerstone_GetColor(g_uiInstance, cp, "color", &c);
    CHECK(c.r == 0x11 && c.g == 0x22 && c.b == 0x33 && c.a == 0xFF, "T2b GetColor 6-digit + alpha FF");
    CHECK(getStr(cp, "color") == "#112233FF", "T2c GetString normalized 8-digit");

    // T3 8 位 alpha
    CHECK(UICornerstone_SetString(g_uiInstance, cp, "color", "#11223380") == 1, "T3 SetString 8-digit");
    UICornerstone_GetColor(g_uiInstance, cp, "color", &c);
    CHECK(c.a == 0x80, "T3b alpha preserved");
    CHECK(getStr(cp, "color") == "#11223380", "T3c GetString alpha");

    // T4 程序化不发事件
    CHECK(g_colorChanged == 0, "T4 programmatic set does not fire color-changed");

    // T5 非法值
    const string before = getStr(cp, "color");
    CHECK(UICornerstone_SetString(g_uiInstance, cp, "color", "#XYZ") == 0, "T5 invalid returns 0");
    CHECK(getStr(cp, "color") == before, "T5b invalid does not modify color");

    // T6 表达式模式
    CHECK(UICornerstone_SetString(g_uiInstance, cp, "color-expression", "var(--brand)") == 1, "T6 set expression");
    CHECK(getStr(cp, "color-expression") == "var(--brand)", "T6b expression readable");
    CHECK(getStr(cp, "color") == before, "T6c color independent from expression");

    // T7 缓冲不足
    char sbuf[4] = {'X', 'X', 'X', 'X'};
    int len = 0;
    const int r7 = UICornerstone_GetString(g_uiInstance, cp, "color", sbuf, (int)sizeof(sbuf), &len);
    CHECK(r7 == 1 && len == 9 && sbuf[3] == '\0', "T7 short buffer: NUL end + full length");

    // T8 JSON 初始色读回
    const char* layout = R"({"controls":[
        {"type":"color-picker","id":"cp_json","rect":{"x":20,"y":120,"w":160,"h":28},"color":"#01020304"}
    ]})";
    UICornerstone_LoadLayout(g_uiInstance, layout);
    ColorPicker* jcp = nullptr;
    for (auto& ch : BENCH->getChildren()) {
        auto* p = dynamic_cast<ColorPicker*>(ch.get());
        if (p && p->getJsonId() == "cp_json") { jcp = p; break; }
    }
    CHECK(jcp != nullptr, "T8 json color-picker loaded");
    if (jcp) {
        UIColor jc{};
        UICornerstone_GetColor(g_uiInstance, static_cast<Control*>(jcp), "color", &jc);
        CHECK(jc.r == 1 && jc.g == 2 && jc.b == 3 && jc.a == 4, "T8b json initial color readback");
    }

    printf("== CR20261130001 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class CpApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_colorpicker_readback");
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
    return TestRunMain<CpApp>(argc, argv);
}
