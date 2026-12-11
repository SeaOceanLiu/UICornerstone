// CR20261203003：WinFrame 标题字体/字号/文字色
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"
#include "WinFrame.h"

static std::string hx(UIColor c) { return SColor(c.r, c.g, c.b, c.a).toHex(true); }

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

WinFrame* wf(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<WinFrame*>(static_cast<Control*>(h)) : nullptr;
}

void runChecks() {
    // T1 字体/字号/文字色 + 优先级（font.size=20 vs font-size=33 → 33）
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf1","rect":{"x":20,"y":20,"w":320,"h":200},"title":"Probe",
         "font":{"name":"harmonyos-sans-sc-thin","size":20},"font-size":33,
         "colors":{"text":{"normal":"#000000FF","hover":"#112233FF","pressed":"#445566FF","disabled":"#778899FF"},
                   "text-shadow":{"normal":"#00000080","hover":"#00000040","pressed":"#00000060","disabled":"#00000020"}}}
    ]})");
    WinFrame* w = wf("wf1");
    CHECK(w != nullptr, "T1 layout loaded");
    if (!w) { printf("== CR20261203003 checks: pass=%d fail=%d ==\n", g_pass, g_fail); return; }
    auto lab = w->getTitleLabel();
    CHECK(lab != nullptr && lab->getFontSize() == 33, "T1b font-size top-level wins");
    CHECK(FontNameToString(lab->getFontName()) == string("harmonyos-sans-sc-thin"), "T1c font name");
    CHECK(lab->getTextStateColor().getNormal().toHex(true) == "#000000FF", "T1d text normal");

    // T2 四态 + WinFrame 读回
    Control* wh = static_cast<Control*>(w);
    int fs = 0; char fn[64] = {0}; UIColor c{};
    CHECK(UICornerstone_GetInt(g_uiInstance, wh, "font-size", &fs) == 1 && fs == 33, "T2 GetInt font-size");
    CHECK(UICornerstone_GetEnum(g_uiInstance, wh, "font", fn, (int)sizeof(fn)) == 1 &&
          string(fn) == "harmonyos-sans-sc-thin", "T2b GetEnum font");
    CHECK(UICornerstone_GetColor(g_uiInstance, wh, "text", &c) == 1 && hx(c) == "#000000FF",
          "T2c GetColor text");
    CHECK(UICornerstone_GetColor(g_uiInstance, wh, "text.hover", &c) == 1 && hx(c) == "#112233FF",
          "T2d text hover");
    CHECK(UICornerstone_GetColor(g_uiInstance, wh, "text.pressed", &c) == 1 && hx(c) == "#445566FF",
          "T2e text pressed");
    CHECK(UICornerstone_GetColor(g_uiInstance, wh, "text.disabled", &c) == 1 && hx(c) == "#778899FF",
          "T2f text disabled");
    CHECK(UICornerstone_GetColor(g_uiInstance, wh, "title-text", &c) == 1 && hx(c) == "#000000FF",
          "T2g title-text getter consistent");

    // T3 text-shadow 四态
    CHECK(UICornerstone_GetColor(g_uiInstance, wh, "text-shadow", &c) == 1 &&
          hx(c) == "#00000080", "T3 text-shadow normal");
    CHECK(UICornerstone_GetColor(g_uiInstance, wh, "text-shadow.hover", &c) == 1 &&
          hx(c) == "#00000040", "T3b text-shadow hover");

    // T4 旧 title-text 兼容 + text 优先
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf_old","rect":{"x":20,"y":240,"w":320,"h":200},"title":"Old",
         "colors":{"title-text":{"normal":"#FF0000FF"}}},
        {"type":"win-frame","id":"wf_both","rect":{"x":360,"y":240,"w":320,"h":200},"title":"Both",
         "colors":{"title-text":{"normal":"#FF0000FF"},"text":{"normal":"#00FF00FF"}}}
    ]})");
    WinFrame* wo = wf("wf_old");
    CHECK(wo && wo->getTitleLabel()->getTextStateColor().getNormal().toHex(true) == "#FF0000FF",
          "T4 legacy title-text still works");
    WinFrame* wb = wf("wf_both");
    CHECK(wb && wb->getTitleLabel()->getTextStateColor().getNormal().toHex(true) == "#00FF00FF",
          "T4b colors.text wins over title-text");

    // T5 默认值 + 读回一致
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf_def","rect":{"x":360,"y":20,"w":320,"h":200},"title":"Def"}
    ]})");
    WinFrame* wd = wf("wf_def");
    CHECK(wd != nullptr, "T5 default loaded");
    if (wd) {
        int defFs = 0;
        UICornerstone_GetInt(g_uiInstance, static_cast<Control*>(wd), "font-size", &defFs);
        CHECK(defFs == wd->getTitleLabel()->getFontSize(), "T5b default font-size readback");
        CHECK(wd->getTitleLabel()->getTextStateColor().getNormal().toHex(true) == "#DBDBDBFF",
              "T5c default text color");
    }

    // T6 setRect 后不丢（CR20261211001：LoadLayout 会释放旧布局，重新加载 T1 夹具）
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf1","rect":{"x":20,"y":20,"w":320,"h":200},"title":"Probe",
         "font":{"name":"harmonyos-sans-sc-thin","size":20},"font-size":33,
         "colors":{"text":{"normal":"#000000FF","hover":"#112233FF","pressed":"#445566FF","disabled":"#778899FF"},
                   "text-shadow":{"normal":"#00000080","hover":"#00000040","pressed":"#00000060","disabled":"#00000020"}}}
    ]})");
    w = wf("wf1");
    CHECK(w != nullptr, "T6 reload fixture");
    if (w) {
        w->setRect(SRect(20, 20, 360, 220));
        CHECK(w->getTitleLabel()->getFontSize() == 33 &&
              w->getTitleLabel()->getTextStateColor().getNormal().toHex(true) == "#000000FF",
              "T6 setRect keeps style");
    }

    printf("== CR20261203003 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class WfStyleApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_winframe_title_style"); return true; }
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
    return TestRunMain<WfStyleApp>(argc, argv);
}
