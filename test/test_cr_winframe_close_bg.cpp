// CR20261203004：WinFrame 关闭按钮背景色声明式入口
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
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

bool g_done = false;
int g_frame = 0;

WinFrame* wf(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<WinFrame*>(static_cast<Control*>(h)) : nullptr;
}
string hx(const SColor& c) { return c.toHex(true); }

void clickClose(Button* b) {
    SRect r = b->getDrawRect();
    auto down = make_shared<Event>(EventType::MouseDown);
    down->mouseButton.button = MouseButton::Left;
    down->mouseButton.x = r.left + r.width * 0.5f;
    down->mouseButton.y = r.top + r.height * 0.5f;
    auto up = make_shared<Event>(EventType::MouseUp);
    up->mouseButton.button = MouseButton::Left;
    up->mouseButton.x = down->mouseButton.x;
    up->mouseButton.y = down->mouseButton.y;
    b->handleEvent(down);
    b->handleEvent(up);
}

void runChecks() {
    // T1 四态完整
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf_cb","rect":{"x":20,"y":20,"w":320,"h":200},"title":"CB",
         "colors":{"close-button":{"normal":"#112233FF","hover":"#223344FF","pressed":"#334455FF","disabled":"#445566FF"}}}
    ]})");
    WinFrame* w = wf("wf_cb");
    CHECK(w != nullptr && w->getCloseButton() != nullptr, "T1 layout loaded");
    if (!w) { printf("== CR20261203004 checks: pass=%d fail=%d ==\n", g_pass, g_fail); return; }
    auto sc = w->getCloseButton()->getBackgroundStateColor();
    CHECK(hx(sc.getNormal()) == "#112233FF" && hx(sc.getHover()) == "#223344FF" &&
          hx(sc.getPressed()) == "#334455FF" && hx(sc.getDisabled()) == "#445566FF",
          "T1b four states applied");

    // T2 部分状态：只写 normal，其余保持默认
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf_part","rect":{"x":360,"y":20,"w":320,"h":200},"title":"Part",
         "colors":{"close-button":{"normal":"#FF0000FF"}}}
    ]})");
    WinFrame* p = wf("wf_part");
    CHECK(p != nullptr, "T2 partial loaded");
    if (p) {
        auto ps = p->getCloseButton()->getBackgroundStateColor();
        CHECK(hx(ps.getNormal()) == "#FF0000FF", "T2b partial normal applied");
        CHECK(hx(ps.getHover()) == "#606060FF" && hx(ps.getPressed()) == "#404040FF" &&
              hx(ps.getDisabled()) == "#505050FF", "T2c unspecified states keep defaults");
    }

    // T3 透明色
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf_tr","rect":{"x":20,"y":240,"w":320,"h":200},"title":"Tr",
         "colors":{"close-button":{"normal":"#00000000"}}}
    ]})");
    WinFrame* tr = wf("wf_tr");
    CHECK(tr && tr->getCloseButton()->getBackgroundStateColor().getNormal().alpha() == 0.0f,
          "T3 transparent normal");

    // T4 点击关闭行为不变（CR20261211001：LoadLayout 会释放旧布局，重新加载 T1 夹具再取句柄）
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf_cb","rect":{"x":20,"y":20,"w":320,"h":200},"title":"CB",
         "colors":{"close-button":{"normal":"#112233FF","hover":"#223344FF","pressed":"#334455FF","disabled":"#445566FF"}}}
    ]})");
    w = wf("wf_cb");
    CHECK(w != nullptr, "T4 reload fixture");
    if (!w) { printf("== CR20261203004 checks: pass=%d fail=%d ==\n", g_pass, g_fail); return; }
    w->show();
    clickClose(w->getCloseButton().get());
    CHECK(!w->getVisible(), "T4 close button still hides win-frame");

    // T5 GetStateColor 读回（GetPtr 路径）
    void* cb = nullptr;
    CHECK(UICornerstone_GetPtr(g_uiInstance, static_cast<Control*>(w), "close-button", &cb) == 1 && cb,
          "T5 close-button ptr");
    if (cb) {
        UIStateColor sc4{};
        CHECK(UICornerstone_GetStateColor(g_uiInstance, static_cast<Control*>(cb), "background", &sc4) == 1 &&
              sc4.normal.r == 0x11 && sc4.hover.r == 0x22,
              "T5b GetStateColor readback");
    }

    printf("== CR20261203004 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class WfCloseBgApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_winframe_close_bg"); return true; }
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
    return TestRunMain<WfCloseBgApp>(argc, argv);
}
