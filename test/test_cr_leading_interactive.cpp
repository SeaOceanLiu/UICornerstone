// CR20261126002：Tab/Status 槽 leadingInteractive 运行期 ABI
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "CheckBox.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "StatusBar.h"
#include "TabControl.h"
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
int g_statusClicks = 0;

shared_ptr<TabControl> g_tab;
shared_ptr<StatusBar> g_bar;
shared_ptr<CheckBox> g_tabSlot;
shared_ptr<CheckBox> g_barSlot;

void sendMouseEvent(Control* ctl, EventType type, float x, float y) {
    if (!ctl) return;
    auto ev = make_shared<Event>(type);
    ev->mouseButton.button = MouseButton::Left;
    ev->mouseButton.x = x;
    ev->mouseButton.y = y;
    ctl->handleEvent(ev);
}
void sendClick(Control* ctl, float x, float y) {
    sendMouseEvent(ctl, EventType::MouseDown, x, y);
    sendMouseEvent(ctl, EventType::MouseUp, x, y);
}

void setup() {
    g_tab = make_shared<TabControl>(nullptr, SRect(20, 20, 320, 180));
    g_tab->addTab("A", nullptr);
    g_tab->addTab("B", nullptr);
    BENCH->addControl(g_tab);
    g_tab->create();

    g_tabSlot = make_shared<CheckBox>(nullptr, SRect(0, 0, 60, 24));
    g_tab->setTabLeadingControl(0, g_tabSlot);
    g_tab->create();

    g_bar = make_shared<StatusBar>(nullptr, SRect(20, 220, 320, 28));
    g_bar->addStatusItem("s1", "S1");
    g_bar->addStatusItem("s2", "S2");
    BENCH->addControl(g_bar);
    g_bar->create();

    g_barSlot = make_shared<CheckBox>(nullptr, SRect(0, 0, 60, 24));
    g_bar->setStatusItemLeadingControl("s1", g_barSlot);
    g_bar->create();
}

void runChecks() {
    Control* tabH = static_cast<Control*>(g_tab.get());
    Control* barH = static_cast<Control*>(g_bar.get());

    // T1 Tab 槽 interactive=1：点击不切页、不残留 Pressed
    CHECK(UICornerstone_TabSetTabLeadingInteractive(g_uiInstance, tabH, 0, 1) == 1, "T1 set tab interactive");
    CHECK(g_tab->getTabs()[0].leadingInteractive, "T1b flag true");
    g_tab->setCurrentIndex(1);
    {
        SRect sr = g_tabSlot->getDrawRect();
        sendClick(g_tab.get(), sr.left + sr.width * 0.5f, sr.top + sr.height * 0.5f);
        CHECK(g_tab->getCurrentIndex() == 1, "T1c click slot does not switch tab");
    }

    // T2 interactive=0：legacy 切页
    CHECK(UICornerstone_TabSetTabLeadingInteractive(g_uiInstance, tabH, 0, 0) == 1, "T2 set legacy");
    g_tab->setCurrentIndex(1);
    {
        SRect sr = g_tabSlot->getDrawRect();
        sendClick(g_tab.get(), sr.left + sr.width * 0.5f, sr.top + sr.height * 0.5f);
        CHECK(g_tab->getCurrentIndex() == 0, "T2b legacy click switches tab");
    }

    // T3 Status 槽 interactive=1：段 onClick 不触发
    g_bar->setStatusItemOnClick("s1", [](shared_ptr<StatusItem>) { ++g_statusClicks; });
    CHECK(UICornerstone_StatusBarSetItemLeadingInteractive(g_uiInstance, barH, "s1", 1) == 1,
          "T3 set status interactive");
    g_statusClicks = 0;
    {
        SRect sr = g_barSlot->getDrawRect();
        sendClick(g_bar.get(), sr.left + sr.width * 0.5f, sr.top + sr.height * 0.5f);
        CHECK(g_statusClicks == 0, "T3b slot click suppresses item onClick");
    }

    // T4 interactive=0：legacy 触发段 onClick
    CHECK(UICornerstone_StatusBarSetItemLeadingInteractive(g_uiInstance, barH, "s1", 0) == 1,
          "T4 set status legacy");
    g_statusClicks = 0;
    {
        SRect sr = g_barSlot->getDrawRect();
        sendClick(g_bar.get(), sr.left + sr.width * 0.5f, sr.top + sr.height * 0.5f);
        CHECK(g_statusClicks == 1, "T4b legacy slot click triggers item onClick");
    }

    // T5 重新挂槽复位 legacy；再设 1 恢复
    g_tab->setTabLeadingControl(0, g_tabSlot);
    CHECK(!g_tab->getTabs()[0].leadingInteractive, "T5 reattach resets legacy");
    CHECK(UICornerstone_TabSetTabLeadingInteractive(g_uiInstance, tabH, 0, 1) == 1 &&
          g_tab->getTabs()[0].leadingInteractive, "T5b re-set interactive");

    // T6 非法参数（无断言）
    CHECK(UICornerstone_TabSetTabLeadingInteractive(g_uiInstance, nullptr, 0, 1) == 0, "T6 null tab");
    CHECK(UICornerstone_TabSetTabLeadingInteractive(g_uiInstance, barH, 0, 1) == 0, "T6 wrong type");
    CHECK(UICornerstone_StatusBarSetItemLeadingInteractive(g_uiInstance, tabH, "s1", 1) == 0, "T6 wrong type status");
    CHECK(UICornerstone_TabSetTabLeadingInteractive(g_uiInstance, tabH, -1, 1) == 0, "T6 index -1");
    CHECK(UICornerstone_TabSetTabLeadingInteractive(g_uiInstance, tabH, 99, 1) == 0, "T6 index oob");
    CHECK(UICornerstone_TabSetTabLeadingInteractive(g_uiInstance, tabH, 1, 1) == 0, "T6 tab slot missing");
    CHECK(UICornerstone_StatusBarSetItemLeadingInteractive(g_uiInstance, barH, "", 1) == 0, "T6 empty id");
    CHECK(UICornerstone_StatusBarSetItemLeadingInteractive(g_uiInstance, barH, "missing", 1) == 0, "T6 id missing");
    CHECK(UICornerstone_StatusBarSetItemLeadingInteractive(g_uiInstance, barH, "s2", 1) == 0, "T6 status slot missing");

    // T6b 重复 id：首匹配生效；移除第一个后，第二个未设置
    g_bar->addStatusItem("dup", "D1");
    g_bar->addStatusItem("dup", "D2");
    auto dupSlot = make_shared<CheckBox>(nullptr, SRect(0, 0, 40, 20));
    g_bar->setStatusItemLeadingControl("dup", dupSlot);
    CHECK(UICornerstone_StatusBarSetItemLeadingInteractive(g_uiInstance, barH, "dup", 1) == 1,
          "T6b duplicate id first match returns 1");
    {
        int dupCount = 0, setCount = 0;
        for (const auto& it : g_bar->getStatusItems()) {
            if (it.id != "dup") continue;
            ++dupCount;
            if (it.leadingInteractive) ++setCount;
        }
        CHECK(dupCount == 2 && setCount == 1, "T6b only first duplicate set");
    }

    printf("== CR20261126002 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class LeadIntApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_leading_interactive");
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
    return TestRunMain<LeadIntApp>(argc, argv);
}
