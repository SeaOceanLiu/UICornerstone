// CR20261202001：ContextMenu/Popup 首次弹出置顶
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "ContextMenu.h"
#include "Dialog.h"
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

shared_ptr<ContextMenu> g_cm;
shared_ptr<Button> g_btn;

int indexOf(Control* c) {
    auto& ch = BENCH->getChildren();
    for (size_t i = 0; i < ch.size(); ++i) if (ch[i].get() == c) return (int)i;
    return -1;
}
int countOf(Control* c) {
    int n = 0;
    for (auto& ch : BENCH->getChildren()) if (ch.get() == c) ++n;
    return n;
}
Control* firstHit(float x, float y) {
    auto& ch = BENCH->getChildren();
    for (auto it = ch.rbegin(); it != ch.rend(); ++it) {
        Control* c = it->get();
        if (c->getVisible() && c->isContainsPoint(x, y)) return c;
    }
    return nullptr;
}

void setup() {
    // 声明顺序：ContextMenu 先于 Button（等价 CR 复现布局）
    g_cm = make_shared<ContextMenu>(nullptr);
    g_cm->addItem("复制");
    g_cm->addItem("粘贴");
    BENCH->addControl(g_cm);
    g_cm->create();

    g_btn = make_shared<Button>(nullptr, SRect(20, 20, 200, 40));
    g_btn->setCaption("Target");
    BENCH->addControl(g_btn);
    g_btn->create();
}

void runChecks() {
    // T1 首次 show：子序与命中均在 Button 之上
    g_cm->show(30, 30);
    CHECK(g_cm->getVisible(), "T1 first show visible");
    CHECK(indexOf(g_cm.get()) > indexOf(g_btn.get()), "T1b first show moves menu to end");
    SRect mr = g_cm->getDrawRect();
    CHECK(firstHit(mr.left + 5, mr.top + 5) == g_cm.get(), "T1c hit test resolves menu first");

    // T2 重复 show/close
    const size_t base = BENCH->getChildren().size();
    g_cm->close();
    CHECK(countOf(g_cm.get()) == 0, "T2 close removes from bench");
    g_cm->show(30, 30);
    CHECK(countOf(g_cm.get()) == 1, "T2b show adds single instance");
    g_cm->show(30, 30);
    CHECK(countOf(g_cm.get()) == 1 && BENCH->getChildren().size() <= base + 1,
          "T2c repeated show while visible no duplicate");
    g_cm->close();
    g_cm->show(30, 30);
    CHECK(indexOf(g_cm.get()) > indexOf(g_btn.get()), "T2d reopen still top");

    // T4 close → 修改 bench 缩放 → show：重挂刷新缩放
    g_cm->close();
    BENCH->setScaleX(1.5f);
    BENCH->setScaleY(1.5f);
    g_cm->show(30, 30);
    CHECK(std::fabs(g_cm->getScaleXX() - 1.5f) < 0.01f, "T4 reattach refresh scale");
    BENCH->setScaleX(1.0f);
    BENCH->setScaleY(1.0f);

    // T3 Dialog 首次 open 位于普通控件之上
    auto dlg = make_shared<Dialog>(nullptr, SRect(60, 60, 220, 120));
    BENCH->addControl(dlg);
    dlg->create();
    dlg->open();
    CHECK(dlg->getVisible() && indexOf(dlg.get()) > indexOf(g_btn.get()), "T3 dialog first open top");
    dlg->close();

    // T7 C ABI：CreateContextMenu 后再添加控件，首次 Show 在顶层
    UIControlHandle hMenu = UICornerstone_CreateContextMenu(g_uiInstance, 0, 0, 120, 80, 1, 1);
    CHECK(hMenu != nullptr, "T7 create contextmenu");
    CHECK(UICornerstone_ContextMenuAddItem(g_uiInstance, hMenu, "A", nullptr) == 1, "T7b add item");
    UIControlHandle hBtn2 = UICornerstone_CreateButton(g_uiInstance, "B2", 20, 80, 200, 40, 1, 1);
    CHECK(hBtn2 != nullptr, "T7c create button after menu");
    CHECK(UICornerstone_ContextMenuShow(g_uiInstance, hMenu, 30, 90) == 1, "T7d show menu");
    auto* cm2 = dynamic_cast<ContextMenu*>(static_cast<Control*>(hMenu));
    auto* b2 = static_cast<Control*>(hBtn2);
    CHECK(cm2 && indexOf(cm2) > indexOf(b2), "T7e C ABI menu top after show");
    CHECK(UICornerstone_ContextMenuClose(g_uiInstance, hMenu) == 1, "T7f close");

    printf("== CR20261202001 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class CmTopApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_contextmenu_first_open");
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
    return TestRunMain<CmTopApp>(argc, argv);
}
