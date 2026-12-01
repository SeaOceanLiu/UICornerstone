// CR20261127002：Popup/Dialog 空白区鼠标/触摸事件吸收
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "Dialog.h"
#include "Label.h"
#include "Menu.h"
#include "Panel.h"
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
int g_lowerClicks = 0;
int g_outsideClicks = 0;
int g_childClicks = 0;
int g_wheelEvents = 0;

shared_ptr<Event> mouseEvent(EventType type, float x, float y) {
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) { ev->mousePos = {x, y}; }
    else if (type == EventType::MouseWheel) { ev->mouseWheel = {x, y, 0.0f, -1.0f}; }
    else { ev->mouseButton = {x, y, MouseButton::Left}; }
    return ev;
}

shared_ptr<Event> fingerEvent(EventType type, float x, float y) {
    auto ev = make_shared<Event>(type);
    ev->mousePos = {x, y};
    return ev;
}

void sendViaBench(shared_ptr<Event> ev) {
    BENCH->handleEvent(ev);
}

void runChecks() {
    // 下层两个按钮：一个在 Popup 下，一个在外部
    auto lower = make_shared<Button>(nullptr, SRect(100, 100, 200, 40));
    lower->setCaption("lower");
    lower->setOnClick([](shared_ptr<Button>) { ++g_lowerClicks; });
    lower->create();
    BENCH->addControl(lower);

    auto outside = make_shared<Button>(nullptr, SRect(10, 10, 80, 30));
    outside->setCaption("outside");
    outside->setOnClick([](shared_ptr<Button>) { ++g_outsideClicks; });
    outside->create();
    BENCH->addControl(outside);

    auto content = make_shared<Panel>(nullptr, SRect(0, 0, 200, 100));
    content->setNormalStateBGColor(SColor(50, 50, 55, 255));
    auto child = make_shared<Button>(nullptr, SRect(20, 20, 80, 30));
    child->setCaption("child");
    child->setOnClick([](shared_ptr<Button>) { ++g_childClicks; });
    child->create();
    content->addControl(child);
    content->create();

    auto popup = make_shared<Popup>(nullptr, SRect(0, 0, 200, 100));
    popup->setContext(g_uiInstance);
    popup->setAbsolute(SRect(100, 100, 200, 100));
    popup->setNormalStateBGColor(SColor(60, 60, 65, 255));
    popup->setCloseOnClickOutside(true);
    popup->setContent(content);
    popup->setCallbackProperty(PropertyNames::kEventMouseWheel,
        [](void*, const void*, void*) { ++g_wheelEvents; }, nullptr);
    popup->create();
    popup->open();

    const SRect pr = popup->getDrawRect();
    const float blankX = pr.left + pr.width - 20.0f;
    const float blankY = pr.top + pr.height - 15.0f;

    CHECK(UICornerstone_IsPointInVisiblePopup(g_uiInstance, blankX, blankY) == 1,
          "visible popup query inside");
    CHECK(UICornerstone_IsPointInVisiblePopup(g_uiInstance, 5.0f, 5.0f) == 0,
          "popup query outside");

    g_lowerClicks = 0;
    sendViaBench(mouseEvent(EventType::MouseDown, blankX, blankY));
    sendViaBench(mouseEvent(EventType::MouseUp, blankX, blankY));
    CHECK(g_lowerClicks == 0, "popup blank MouseDown/Up absorbed");
    CHECK(popup->isPopupVisible(), "popup stays open on blank click");

    g_wheelEvents = 0;
    sendViaBench(mouseEvent(EventType::MouseWheel, blankX, blankY));
    CHECK(g_wheelEvents == 1, "popup own mouse-wheel callback fires on blank");
    CHECK(popup->isPopupVisible(), "popup stays open on blank wheel");

    g_childClicks = 0;
    const SRect cr = child->getDrawRect();
    sendViaBench(mouseEvent(EventType::MouseDown, cr.left + cr.width * 0.5f, cr.top + cr.height * 0.5f));
    sendViaBench(mouseEvent(EventType::MouseUp, cr.left + cr.width * 0.5f, cr.top + cr.height * 0.5f));
    CHECK(g_childClicks == 1, "child button click works inside popup");
    CHECK(popup->isPopupVisible(), "child button click doesn't close popup");

    // 浮层内按下 → 浮层外抬起：捕获手势吸收，外部按钮不应被点到
    g_outsideClicks = 0;
    sendViaBench(mouseEvent(EventType::MouseDown, blankX, blankY));
    sendViaBench(mouseEvent(EventType::MouseUp, 20.0f, 20.0f));
    CHECK(g_outsideClicks == 0, "inside-down/outside-up is absorbed");

    // 捕获手势已清除：浮层外 Move 不再被吸收（直接问 Popup）
    CHECK(popup->handleEvent(mouseEvent(EventType::MouseMove, 5.0f, 5.0f)) == false,
          "gesture reset after up");

    // 外部点击关闭：watcher 先关闭，事件继续到外部按钮
    g_outsideClicks = 0;
    auto outsideDown = mouseEvent(EventType::MouseDown, 30.0f, 20.0f);
    popup->beforeEventHandlingWatcher(outsideDown);
    sendViaBench(outsideDown);
    sendViaBench(mouseEvent(EventType::MouseUp, 30.0f, 20.0f));
    CHECK(g_outsideClicks == 1, "outside click closes popup and reaches lower button");
    CHECK(!popup->isPopupVisible(), "popup closed by outside click");
    CHECK(UICornerstone_IsPointInVisiblePopup(g_uiInstance, blankX, blankY) == 0,
          "popup query after close");

    // Finger 空白区吸收
    popup->open();
    g_lowerClicks = 0;
    sendViaBench(fingerEvent(EventType::FingerDown, blankX, blankY));
    sendViaBench(fingerEvent(EventType::FingerMotion, blankX, blankY));
    sendViaBench(fingerEvent(EventType::FingerUp, blankX, blankY));
    CHECK(g_lowerClicks == 0, "popup blank finger absorbed");
    CHECK(popup->isPopupVisible(), "popup stays open on finger blank");

    // Finger 外部点击关闭
    auto fingerOutside = fingerEvent(EventType::FingerDown, 30.0f, 20.0f);
    popup->beforeEventHandlingWatcher(fingerOutside);
    sendViaBench(fingerOutside);
    sendViaBench(fingerEvent(EventType::FingerUp, 30.0f, 20.0f));
    CHECK(!popup->isPopupVisible(), "finger outside closes popup");

    // FocusLost 终止捕获手势，后续浮层外 FingerUp 不再吸收
    popup->open();
    sendViaBench(fingerEvent(EventType::FingerDown, blankX, blankY));
    auto focusLost = make_shared<Event>(EventType::FocusLost);
    popup->beforeEventHandlingWatcher(focusLost);
    CHECK(popup->handleEvent(fingerEvent(EventType::FingerUp, 5.0f, 5.0f)) == false,
          "focus lost resets absorb gesture");
    popup->close();

    // 子视口查询：主实例能查到子视口 Popup，子视口自身也能查到；视口外为 0
    UIInstance vp = UICornerstone_CreateViewport(g_uiInstance, UIRect{400, 0, 300, 300});
    CHECK(vp != nullptr, "create child viewport");
    auto vpPopup = make_shared<Popup>(nullptr, SRect(0, 0, 100, 80));
    vpPopup->setContext(vp);
    vpPopup->setAbsolute(SRect(50, 50, 100, 80));
    vpPopup->setCloseOnClickOutside(false);
    vpPopup->create();
    vpPopup->open();
    const SRect vr = vpPopup->getDrawRect();
    const float vx = vr.left + vr.width * 0.5f;
    const float vy = vr.top + vr.height * 0.5f;
    CHECK(UICornerstone_IsPointInVisiblePopup(g_uiInstance, vx, vy) == 1,
          "main instance query reaches child viewport popup");
    CHECK(UICornerstone_IsPointInVisiblePopup(vp, vx, vy) == 1,
          "child viewport query finds its popup");
    CHECK(UICornerstone_IsPointInVisiblePopup(g_uiInstance, 5.0f, 5.0f) == 0,
          "child viewport popup outside point returns 0");
    vpPopup->close();
    UICornerstone_DestroyInstance(vp);

    // MenuPanel 不在 Popup 查询范围
    auto menuPanel = make_shared<MenuPanel>(nullptr, 1.0f, 1.0f);
    menuPanel->setContext(g_uiInstance);
    menuPanel->setRect(SRect(600, 100, 100, 100));
    menuPanel->setVisible(true);
    BENCH->addControl(menuPanel);
    CHECK(UICornerstone_IsPointInVisiblePopup(g_uiInstance, 650.0f, 150.0f) == 0,
          "MenuPanel excluded from popup query");
    BENCH->removeControl(menuPanel);

    printf("---- CR20261127002 popup absorb: pass=%d fail=%d ----\n", g_pass, g_fail);
}
} // namespace

class PopupAbsorbApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_popup_absorb");
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 4 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

int main(int argc, char* argv[]) {
    return TestRunMain<PopupAbsorbApp>(argc, argv);
}
