// CR20261223002：焦点环按输入来源显示（指针按下隐藏、仅键盘导航/激活显示）
// 覆盖：默认值/优先级、事件级来源（中性事件/白名单）、focusControl 默认口径、
//       已聚焦来源刷新、指针点击隐藏/不新增 Button/CheckBox 指针聚焦、像素焦点环探针。
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "Button.h"
#include "CheckBox.h"
#include "ControlBase.h"
#include "EditBox.h"
#include "FocusManager.h"
#include "Panel.h"
#include "PropertyNames.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

const SColor kRingMagenta(255, 0, 255, 255);

shared_ptr<Event> mouseEv(EventType type, float x, float y, MouseButton btn = MouseButton::Left) {
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) ev->mousePos = {x, y};
    else ev->mouseButton = {x, y, btn};
    return ev;
}
shared_ptr<Event> wheelEv(float x, float y) {
    auto ev = make_shared<Event>(EventType::MouseWheel);
    ev->mouseWheel = {x, y, 0.0f, 1.0f};
    return ev;
}
shared_ptr<Event> keyEv(EventType type, KeyCode code, KeyMod mod = KeyMod::None) {
    auto ev = make_shared<Event>(type);
    ev->keyEvent.keycode = code;
    ev->keyEvent.mod = mod;
    ev->keyEvent.scancode = 0;
    ev->keyEvent.repeat = false;
    return ev;
}
shared_ptr<Event> textEv(const char* s) {
    auto ev = make_shared<Event>(EventType::TextInput);
    strncpy(ev->textInput.text, s, 31);
    ev->textInput.text[31] = '\0';
    return ev;
}
void send(Bench* bench, shared_ptr<Event> ev) { bench->handleEvent(ev); }
void clickBlank(Bench* bench) {
    send(bench, mouseEv(EventType::MouseDown, 6.0f, 6.0f));
    send(bench, mouseEv(EventType::MouseUp, 6.0f, 6.0f));
}
void clickControl(Bench* bench, Control* ctl) {
    SRect r = ctl->getDrawRect();
    float x = r.left + r.width * 0.5f;
    float y = r.top + r.height * 0.5f;
    send(bench, mouseEv(EventType::MouseMove, x, y));
    send(bench, mouseEv(EventType::MouseDown, x, y));
    send(bench, mouseEv(EventType::MouseUp, x, y));
}

shared_ptr<Button> g_btn, g_btn2;
shared_ptr<CheckBox> g_chk;
shared_ptr<EditBox> g_edit;
shared_ptr<Panel> g_blankPanel;
bool g_done = false;

void setup() {
    g_blankPanel = make_shared<Panel>(nullptr, SRect(0, 0, 1400, 900));
    g_blankPanel->setTransparent(true);
    g_blankPanel->setFocusable(false);
    BENCH->addControl(g_blankPanel);
    g_blankPanel->create();

    g_btn = make_shared<Button>(nullptr, SRect(40, 40, 160, 48));
    g_btn->setCaption("Btn");
    g_btn->setFocusRingColor(kRingMagenta);
    BENCH->addControl(g_btn);
    g_btn->create();

    g_btn2 = make_shared<Button>(nullptr, SRect(240, 40, 160, 48));
    g_btn2->setCaption("Btn2");
    g_btn2->setFocusRingColor(kRingMagenta);
    BENCH->addControl(g_btn2);
    g_btn2->create();

    g_chk = make_shared<CheckBox>(nullptr, SRect(440, 40, 180, 32));
    g_chk->setFocusRingColor(kRingMagenta);
    BENCH->addControl(g_chk);
    g_chk->create();

    g_edit = make_shared<EditBox>(nullptr, SRect(40, 120, 220, 34));
    g_edit->setFocusRingColor(kRingMagenta);
    BENCH->addControl(g_edit);
    g_edit->create();
}

void redraw() {
    auto* dev = BENCH->getRenderDevice();
    if (!dev) return;
    dev->setDrawColor(SColor(22, 24, 28));
    dev->clear();
    BENCH->draw();
    dev->flush();
}

bool hasRingPixel(Control* ctl, SColor color) {
    auto* dev = BENCH->getRenderDevice();
    if (!dev || !ctl) return false;
    SRect dr = ctl->getDrawRect();
    int l = (int)std::floor(dr.left) - 3;
    int t = (int)std::floor(dr.top) - 3;
    int w = (int)std::ceil(dr.width) + 7;
    int h = (int)std::ceil(dr.height) + 7;
    if (w <= 0 || h <= 0) return false;
    std::vector<uint32_t> buf((size_t)w * h, 0);
    dev->flush();
    dev->readPixels(buf.data(), SRect((float)l, (float)t, (float)w, (float)h));
    // readPixels 内存字节序 R,G,B,A（LE uint32 = A<<24|B<<16|G<<8|R）
    const uint32_t want = (uint32_t(color.alphaByte()) << 24) |
                          (uint32_t(color.blueByte()) << 16) |
                          (uint32_t(color.greenByte()) << 8) |
                          uint32_t(color.redByte());
    for (int i = 0; i < w * h; ++i) if (buf[(size_t)i] == want) return true;
    return false;
}

void runChecks() {
    auto* fm = GET_FOCUSMANAGER;
    CHECK(fm != nullptr, "FocusManager exists");
    if (!fm) return;

    // ── T1 默认值/默认口径 ──
    {
        UIControlHandle h = reinterpret_cast<UIControlHandle>(static_cast<Control*>(g_btn.get()));
        int av = -1, show = -1;
        CHECK(UICornerstone_GetBool(g_uiInstance, h, PropertyNames::kFocusRingAlwaysVisible, &av) == 1 &&
              av == 0, "T1 C ABI focus-ring-always-visible default false");
        CHECK(UICornerstone_GetBool(g_uiInstance, h, PropertyNames::kShowFocusRing, &show) == 1 &&
              show == 1, "T1 C ABI show-focus-ring default true");
        CHECK(!g_btn->getFocusRingAlwaysVisible() && g_btn->getShowFocusRing(),
              "T1 C++ defaults always-visible=false show=true");
    }

    // ── T2 focusControl(ctl) 固定默认 false / 显式重载 / 已聚焦刷新（不重复 onFocusGained） ──
    fm->clearFocus();
    CHECK(fm->focusControl(g_btn.get()), "T2 focusControl(ctl) succeeds");
    CHECK(g_btn->getFocused(), "T2 focusControl focuses button");
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T2 default focusControl is pointer-source (no ring)");
    CHECK(fm->focusControl(g_btn.get(), true), "T2 focusControl(ctl,true)");
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T2 keyboard focusControl(ctl,true) shows ring");
    CHECK(fm->focusControl(g_btn.get(), false) && g_btn->getFocused(),
          "T2 refocus already focused false keeps focus");
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T2 refocus already focused false refreshes source/hides ring");
    g_btn->setFocused(true, true);
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T2 setFocused(true,true) on focused refreshes source/shows ring");
    g_btn->setFocused(true, false);
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T2 setFocused(true,false) on focused refreshes source/hides ring");

    // ── T3 事件级来源：中性事件不清除/不点亮；指针按下隐藏；白名单显示 ──
    fm->clearFocus();
    g_btn->setShowFocusRing(true);
    g_btn->setFocusRingAlwaysVisible(false);
    CHECK(fm->focusControl(g_btn.get(), true), "T3 setup keyboard focus");
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T3 keyboard focus ring baseline");
    // 中性事件集合（MouseMove/MouseWheel/MouseUp/TextInput/普通字符/修饰键/F 键/KeyUp）
    send(BENCH, mouseEv(EventType::MouseMove, 500.0f, 400.0f));
    send(BENCH, wheelEv(500.0f, 400.0f));
    send(BENCH, mouseEv(EventType::MouseUp, 500.0f, 400.0f));
    send(BENCH, textEv("a"));
    send(BENCH, keyEv(EventType::KeyDown, KeyCode::A));
    send(BENCH, keyEv(EventType::KeyDown, KeyCode::LShift));
    send(BENCH, keyEv(EventType::KeyDown, KeyCode::F1));
    send(BENCH, keyEv(EventType::KeyUp, KeyCode::Tab));
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T3 neutral events (move/wheel/up/text/char/mod/F/KeyUp) keep ring");
    CHECK(!FocusManager::isKeyboardEventInProgress(), "T3 event scope cleared after dispatch (no persistent source)");

    // 指针按下（空白区域）隐藏当前焦点环，不改变焦点归属
    send(BENCH, mouseEv(EventType::MouseDown, 6.0f, 6.0f));
    send(BENCH, mouseEv(EventType::MouseUp, 6.0f, 6.0f));
    redraw();
    CHECK(g_btn->getFocused(), "T3 pointer down blank keeps focus ownership");
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T3 pointer down hides keyboard ring");

    // 白名单 KeyDown（含焦点对象不变）重新显示环
    const KeyCode whitelist[] = {
        KeyCode::Home, KeyCode::End, KeyCode::PageUp, KeyCode::PageDown,
        KeyCode::Left, KeyCode::Right, KeyCode::Up, KeyCode::Down,
        KeyCode::Return, KeyCode::Space
    };
    for (KeyCode kc : whitelist) {
        clickBlank(BENCH);
        send(BENCH, keyEv(EventType::KeyDown, kc));
        redraw();
        CHECK(hasRingPixel(g_btn.get(), kRingMagenta),
              (string("T3 whitelist KeyDown shows ring: ") + std::to_string((int)kc)).c_str());
    }
    CHECK(!FocusManager::isKeyboardEventInProgress(), "T3 scope not persistent after whitelist key");

    // 键盘 Tab 导航实际焦点切换（焦点对象变化→目标 true）
    fm->clearFocus();
    send(BENCH, keyEv(EventType::KeyDown, KeyCode::Tab));
    CHECK(g_btn->getFocused(), "T3 Tab focuses first control");
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T3 Tab focus shows ring");
    send(BENCH, keyEv(EventType::KeyDown, KeyCode::Tab));
    CHECK(g_btn2->getFocused() && !g_btn->getFocused(), "T3 second Tab moves focus to btn2");
    redraw();
    CHECK(hasRingPixel(g_btn2.get(), kRingMagenta) && !hasRingPixel(g_btn.get(), kRingMagenta),
          "T3 keyboard navigation ring follows new focus only");

    // ── T4 Q3：指针点击 Button/CheckBox 不新增焦点转移，仅隐藏旧环 ──
    fm->clearFocus();
    CHECK(fm->focusControl(g_btn.get(), true), "T4 focus btn keyboard");
    clickControl(BENCH, g_chk.get());
    CHECK(!g_chk->getFocused(), "T4 pointer click CheckBox does not gain focus");
    CHECK(g_btn->getFocused(), "T4 CheckBox click keeps old focus owner");
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T4 CheckBox pointer click hides old ring");
    CHECK(fm->focusControl(g_btn.get(), true), "T4 refocus btn keyboard");
    clickControl(BENCH, g_btn.get());
    CHECK(g_btn->getFocused(), "T4 Button pointer click keeps focus (no transfer)");
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T4 Button pointer click hides ring");
    send(BENCH, keyEv(EventType::KeyDown, KeyCode::Space));
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T4 Space on pointer-focused button shows ring");

    // ── T5 EditBox 鼠标点击 pointer source 隐藏；键盘导航显示 ──
    fm->clearFocus();
    clickControl(BENCH, g_edit.get());
    CHECK(g_edit->getFocused(), "T5 EditBox mouse click focuses itself");
    redraw();
    CHECK(!hasRingPixel(g_edit.get(), kRingMagenta), "T5 EditBox pointer focus hides ring");
    send(BENCH, keyEv(EventType::KeyDown, KeyCode::End));
    redraw();
    CHECK(hasRingPixel(g_edit.get(), kRingMagenta), "T5 EditBox keyboard nav shows ring");
    send(BENCH, mouseEv(EventType::MouseDown, 6.0f, 6.0f));
    send(BENCH, mouseEv(EventType::MouseUp, 6.0f, 6.0f));
    redraw();
    CHECK(!hasRingPixel(g_edit.get(), kRingMagenta), "T5 pointer down blank hides EditBox ring");

    // ── T6 优先级：show-focus-ring=false 最高；always-visible=true 覆盖来源 ──
    fm->clearFocus();
    fm->focusControl(g_btn.get(), false);
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T6 pointer focus no ring baseline");
    g_btn->setFocusRingAlwaysVisible(true);
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T6 always-visible=true shows ring for pointer focus");
    send(BENCH, mouseEv(EventType::MouseDown, 6.0f, 6.0f));
    send(BENCH, mouseEv(EventType::MouseUp, 6.0f, 6.0f));
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T6 pointer down still shows ring when always-visible=true");
    g_btn->setShowFocusRing(false);
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T6 show-focus-ring=false overrides always-visible");
    g_btn->setFocusRingAlwaysVisible(false);
    g_btn->setFocusRingAlwaysVisible(true);
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T6 show-focus-ring=false remains highest priority");
    g_btn->setShowFocusRing(true);
    g_btn->setFocusRingAlwaysVisible(false);
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T6 restore defaults hides pointer-source ring again");

    // ── T7 禁用/隐藏：仅隐藏环，焦点归属保留；重新启用/显示后按来源恢复 ──
    fm->clearFocus();
    fm->focusControl(g_btn.get(), true);
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T7 keyboard ring baseline");
    g_btn->setEnable(false);
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T7 disabled focused control hides ring");
    CHECK(g_btn->getFocused(), "T7 disabled control keeps focus ownership");
    g_btn->setEnable(true);
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T7 re-enable restores ring by source/history");
    g_btn->setVisible(false);
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T7 hidden focused control hides ring");
    g_btn->setVisible(true);
    redraw();
    CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T7 show restores ring");

    // ── T8 事件结束后程序化 focusControl 仍固定 false（无 last source 残留） ──
    send(BENCH, keyEv(EventType::KeyDown, KeyCode::Tab));
    CHECK(!FocusManager::isKeyboardEventInProgress(), "T8 no keyboard scope after event");
    fm->clearFocus();
    fm->focusControl(g_btn.get());
    redraw();
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T8 programmatic focusControl after keyboard events still false");

    // ── T10 多上下文/多视口：指针按下覆盖同窗口 owner+子视口；键盘仅标记实际接收焦点上下文 ──
    {
        fm->clearFocus();
        UIInstance vp = UICornerstone_CreateViewport(g_uiInstance, UIRect{700, 500, 300, 220});
        CHECK(vp != nullptr, "T10 create child viewport");
        if (vp) {
            UIControlHandle vbh = UICornerstone_CreateButton(vp, "V", 30, 30, 120, 44, 1.0f, 1.0f);
            CHECK(vbh != nullptr, "T10 create button in viewport");
            if (vbh) {
                Control* vpBtn = reinterpret_cast<Control*>(vbh);
                vpBtn->setFocusRingColor(kRingMagenta);
                fm->focusControl(g_btn.get(), true);
                vp->focusManager->focusControl(vpBtn, true);
                CHECK(g_btn->getFocused() && vpBtn->getFocused(), "T10 both contexts focused");
                auto redrawBoth = [&]() {
                    auto* dev = BENCH->getRenderDevice();
                    if (!dev) return;
                    dev->setDrawColor(SColor(22, 24, 28));
                    dev->clear();
                    BENCH->draw();
                    UICornerstone_Render(vp);
                    dev->flush();
                };
                redrawBoth();
                CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T10 owner ring visible before pointer");
                CHECK(hasRingPixel(vpBtn, kRingMagenta), "T10 viewport ring visible before pointer");
                send(BENCH, mouseEv(EventType::MouseDown, 6.0f, 6.0f));
                send(BENCH, mouseEv(EventType::MouseUp, 6.0f, 6.0f));
                CHECK(g_btn->getFocused() && vpBtn->getFocused(), "T10 pointer down does not alter focus ownership");
                redrawBoth();
                CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T10 pointer down hides owner ring");
                CHECK(!hasRingPixel(vpBtn, kRingMagenta), "T10 pointer down hides child viewport ring");
                // 键盘事件仅标记实际接收焦点上下文（vp），不点亮 owner 焦点
                vp->bench->handleEvent(keyEv(EventType::KeyDown, KeyCode::End));
                redrawBoth();
                CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T10 keyboard in vp does not light owner context");
                CHECK(hasRingPixel(vpBtn, kRingMagenta), "T10 keyboard in vp lights its own focused ring");
            }
            UICornerstone_DestroyInstance(vp);
        }
    }

    // ── T11 窗口 FocusLost 保持既有清焦点生命周期（环随之消失） ──
    {
        fm->clearFocus();
        fm->focusControl(g_btn.get(), true);
        redraw();
        CHECK(hasRingPixel(g_btn.get(), kRingMagenta), "T11 keyboard ring before FocusLost");
        UIEvent ue;
        memset(&ue, 0, sizeof(ue));
        ue.type = UI_EVENT_FOCUS_LOST;
        UICornerstone_PushUIEvent(g_uiInstance, &ue);
        UICornerstone_ProcessEvents(g_uiInstance);
        CHECK(!g_btn->getFocused(), "T11 FocusLost clears focus ownership (existing lifecycle)");
        redraw();
        CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T11 FocusLost removes ring");
    }

    // ── T9 失焦/清焦清理 ──
    fm->clearFocus();
    redraw();
    CHECK(!g_btn->getFocused(), "T9 clearFocus clears focused state");
    CHECK(!hasRingPixel(g_btn.get(), kRingMagenta), "T9 clearFocus removes ring");
    // 重置状态供后续帧/回归
    g_btn->setFocusRingAlwaysVisible(false);
    g_btn->setShowFocusRing(true);
    g_btn->setEnable(true);
    g_btn->setVisible(true);

    printf("---- CR20261223002 focus ring checks: pass=%d fail=%d ----\n", g_pass, g_fail);
}

} // namespace

class FocusRingApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_focus_ring_source");
        setup();
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(22, 24, 28));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (m_frames == 2 && !g_done) {
            g_done = true;
            runChecks();
        }
        ++m_frames;
    }
    void onQuit() override { printf("---- CR20261223002 final pass=%d fail=%d ----\n", g_pass, g_fail); }
private:
    int m_frames = 0;
};

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<FocusRingApp>(argc, argv);
}
