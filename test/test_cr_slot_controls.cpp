// CR20261121001：声明式槽控件标准加载器
#include <cstdio>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "CheckBox.h"
#include "PlatformUtils.h"
#include "EditBox.h"
#include "Label.h"
#include "LayoutParser.h"
#include "ListView.h"
#include "Menu.h"
#include "StatusBar.h"
#include "TabControl.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "TreeView.h"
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

void sendClick(Control* ctl, float x, float y) {
    if (!ctl) return;
    auto down = make_shared<Event>(EventType::MouseDown);
    down->mouseButton.button = MouseButton::Left;
    down->mouseButton.x = x;
    down->mouseButton.y = y;
    ctl->handleEvent(down);
    auto up = make_shared<Event>(EventType::MouseUp);
    up->mouseButton.button = MouseButton::Left;
    up->mouseButton.x = x;
    up->mouseButton.y = y;
    ctl->handleEvent(up);
}

void clickControlCenter(Control* host, Control* child) {
    if (!host || !child) return;
    const SRect r = child->getDrawRect();
    sendClick(host, r.left + r.width * 0.5f, r.top + r.height * 0.5f);
}

// 设备坐标：宿主绘制原点 + 宿主本地坐标 × 宿主缩放
void clickHostLocal(Control* host, float lx, float ly) {
    if (!host) return;
    const SRect dr = host->getDrawRect();
    sendClick(host, dr.left + lx * host->getScaleXX(), dr.top + ly * host->getScaleYY());
}

void runChecks() {
    UIControlHandle hTree = UICornerstone_FindControl(g_uiInstance, "slotTree");
    UIControlHandle hList = UICornerstone_FindControl(g_uiInstance, "slotList");
    UIControlHandle hTab = UICornerstone_FindControl(g_uiInstance, "slotTab");
    UIControlHandle hBar = UICornerstone_FindControl(g_uiInstance, "slotBar");
    CHECK(hTree && hList && hTab && hBar, "hosts loaded");

    auto* tree = dynamic_cast<TreeView*>(static_cast<Control*>(hTree));
    auto* list = dynamic_cast<ListView*>(static_cast<Control*>(hList));
    auto* tab = dynamic_cast<TabControl*>(static_cast<Control*>(hTab));
    auto* bar = dynamic_cast<StatusBar*>(static_cast<Control*>(hBar));
    auto* treeEdit = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "treeEdit")));
    auto* treeLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "treeLead")));
    auto* rowLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "rowLead")));
    auto* colLead = dynamic_cast<Label*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "colLead")));
    auto* tabLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "tabLead")));
    auto* barLead = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "barLead")));
    auto* menuLead = dynamic_cast<Label*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "menuLead")));

    CHECK(tree && list && tab && bar, "host types");
    CHECK(treeEdit && treeLead, "tree slots found");
    CHECK(rowLead && colLead, "list row/column slots found");
    CHECK(tabLead && barLead, "tab/status slots found");
    CHECK(menuLead != nullptr, "menu leading slot found");
    CHECK(menuLead && dynamic_cast<MenuItem*>(menuLead->getParent()) != nullptr,
          "menu leading parented to menu item");
    if (list) CHECK(UICornerstone_FindControl(g_uiInstance, "cellCtl") != nullptr, "list cell control found");

    if (tree && treeEdit) {
        CHECK(treeEdit->getParent() == tree, "tree editor parented to tree");
        SRect r;
        CHECK(tree->getNodeRect("n1", r) && r.height > 29.0f, "tree rowHeight applied");
        CHECK(treeEdit->getRect().width > 20.0f, "tree editor layout width");
    }
    if (treeLead) CHECK(treeLead->getParent() != nullptr, "tree leading parented");
    if (list && rowLead && colLead) {
        CHECK(rowLead->getParent() == list, "list row leading parented");
        CHECK(colLead->getParent() == list, "list column leading parented");
    }
    if (tab && tabLead) {
        CHECK(tabLead->getParent() == tab, "tab leading parented");
        CHECK(tabLead->getRect().width > 0.0f, "tab leading rect");
    }
    if (bar && barLead) {
        CHECK(barLead->getParent() == bar, "status leading parented");
        CHECK(barLead->getRect().width > 0.0f, "status leading rect");
    }

    // Status：声明式槽抑制段 onClick；槽外点击触发
    if (bar && barLead) {
        g_statusClicks = 0;
        bar->setStatusItemOnClick("s1", [](shared_ptr<StatusItem>) { ++g_statusClicks; });
        auto* item = bar->getStatusItem("s1");
        if (item) {
            clickControlCenter(bar, barLead);
            CHECK(g_statusClicks == 0, "status declarative slot suppresses item click");
            clickHostLocal(bar, item->hitRect.left + item->hitRect.width - 2.0f,
                           item->hitRect.top + item->hitRect.height * 0.5f);
            CHECK(g_statusClicks == 1, "status non-slot click triggers item onClick");
        }
    }

    // 列表列槽生命周期：删除列后槽必须析构
    if (list && !list->getColumns().empty()) {
        weak_ptr<Control> colWeak = list->getColumns()[0].leadingControl;
        CHECK(UICornerstone_ListViewRemoveColumn(g_uiInstance, hList, 0) == 1,
              "list removeColumn with slot");
        CHECK(colWeak.expired(), "list column slot destroyed on removeColumn");
    }

    // 点击声明式 tab 槽：先把当前页切到第 2 页，确保“未切换”不是同值假象
    if (tab && tabLead && tab->getTabCount() >= 2) {
        tab->setCurrentIndex(1);
        clickControlCenter(tab, tabLead);
        CHECK(tab->getCurrentIndex() == 1, "tab declarative slot suppresses tab switch");
    }

    // legacy CABI 槽：派发但不抑制，且只派发一次
    if (tab && tab->getTabCount() >= 2) {
        auto tabSlot = tab->getTabs()[0].leadingControl;
        auto cb = dynamic_pointer_cast<CheckBox>(tabSlot);
        if (cb) {
            tab->setTabLeadingControl(0, tabSlot);   // 同槽重设 → legacy（interactive=false）
            int changes = 0;
            cb->setOnCheckChanged([&](shared_ptr<CheckBox>, CheckState, CheckState) { ++changes; });
            CheckState beforeState = cb->getCheckState();
            tab->setCurrentIndex(1);
            clickControlCenter(tab, cb.get());
            CHECK(tab->getCurrentIndex() == 0, "legacy tab slot does not suppress switch");
            CHECK(changes == 1, "legacy tab slot dispatched once");
            CHECK(cb->getCheckState() != beforeState, "legacy tab slot toggles once");
            cb->setOnCheckChanged(nullptr);
        }
    }

    // legacy Status 槽：段点击照常触发，槽只派发一次
    if (bar) {
        auto* item = bar->getStatusItem("s1");
        auto barSlot = item ? item->leadingControl : shared_ptr<Control>();
        auto cb = dynamic_pointer_cast<CheckBox>(barSlot);
        if (cb) {
            bar->setStatusItemLeadingControl("s1", barSlot);   // 同槽重设 → legacy
            int changes = 0;
            cb->setOnCheckChanged([&](shared_ptr<CheckBox>, CheckState, CheckState) { ++changes; });
            CheckState beforeState = cb->getCheckState();
            g_statusClicks = 0;
            clickControlCenter(bar, cb.get());
            CHECK(g_statusClicks == 1, "legacy status slot does not suppress item click");
            CHECK(changes == 1, "legacy status slot dispatched once");
            CHECK(cb->getCheckState() != beforeState, "legacy status slot toggles once");
            cb->setOnCheckChanged(nullptr);
        }
    }

    // 行/页签/段删除后的槽析构
    if (list && list->getRowCount() > 0) {
        weak_ptr<Control> rowWeak = list->getRowLeadingControl(0);
        list->setRowLeadingControl(0, nullptr);
        CHECK(rowWeak.expired(), "list row slot destroyed on clear");
    }
    if (tab && tab->getTabCount() > 0) {
        weak_ptr<Control> tabWeak = tab->getTabs()[0].leadingControl;
        tab->removeTab(0);
        CHECK(tabWeak.expired(), "tab slot destroyed on removeTab");
    }
    if (bar && bar->getStatusItem("s1")) {
        weak_ptr<Control> barWeak = bar->getStatusItem("s1")->leadingControl;
        bar->removeStatusItem("s1");
        CHECK(barWeak.expired(), "status slot destroyed on removeStatusItem");
    }

    // 缩放：tab/status 宽度与槽自身显示宽一致，不重复乘宿主 scale；缩放后命中正确
    {
        const char* tabA = R"({"controls":[{"type":"tab-control","id":"scaleTabA","rect":{"x":0,"y":0,"w":300,"h":120},"scale":{"x":1.5,"y":1.5},"tabs":[{"title":"T","leadingControl":{"type":"check-box","id":"scaleSlotA","scale":{"x":1,"y":1}}}]}]})";
        const char* tabB = R"({"controls":[{"type":"tab-control","id":"scaleTabB","rect":{"x":0,"y":0,"w":300,"h":120},"scale":{"x":1.5,"y":1.5},"tabs":[{"title":"T","leadingControl":{"type":"check-box","id":"scaleSlotB","scale":{"x":2,"y":2}}}]}]})";
        const char* tabHit = R"({"controls":[{"type":"tab-control","id":"scaleTabHit","rect":{"x":0,"y":0,"w":300,"h":120},"scale":{"x":1.5,"y":1.5},"tabs":[{"title":"A","leadingControl":{"type":"check-box","id":"scaleSlotHit","scale":{"x":2,"y":2}}},{"title":"B"}]}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, tabA) == 1, "scale tab layout A");
        auto* ta = dynamic_cast<TabControl*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleTabA")));
        auto* la = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleSlotA")));
        float w1 = ta ? ta->getTabs()[0].tabRect.width : 0.0f;
        float slotW = la ? la->getRect().width : 0.0f;

        CHECK(UICornerstone_LoadLayout(g_uiInstance, tabB) == 1, "scale tab layout B");
        auto* tb = dynamic_cast<TabControl*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleTabB")));
        float w2 = tb ? tb->getTabs()[0].tabRect.width : 0.0f;
        CHECK(slotW > 0.0f && std::fabs((w2 - w1) - slotW) < 1.0f,
              "tab width uses slot own scale once (no host double scale)");

        CHECK(UICornerstone_LoadLayout(g_uiInstance, tabHit) == 1, "scale tab hit layout");
        auto* th = dynamic_cast<TabControl*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleTabHit")));
        auto* sh = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleSlotHit")));
        if (th && sh) {
            clickControlCenter(th, sh);
            CHECK(th->getCurrentIndex() == 0, "scaled tab slot hit suppresses switch");
            const SRect dr = th->getDrawRect();
            const SRect& tr = th->getTabs()[1].tabRect;
            sendClick(th, dr.left + (tr.left + tr.width * 0.5f) * th->getScaleXX(),
                      dr.top + (tr.top + tr.height * 0.5f) * th->getScaleYY());
            CHECK(th->getCurrentIndex() == 1, "scaled tab non-slot click switches");
        }
    }

    {
        const char* barA = R"({"controls":[{"type":"status-bar","id":"scaleBarA","rect":{"x":0,"y":0,"w":400,"h":32},"scale":{"x":1.5,"y":1.5},"items":[{"id":"s","text":"S","leadingControl":{"type":"check-box","id":"scaleBarSlotA","scale":{"x":1,"y":1}}}]}]})";
        const char* barB = R"({"controls":[{"type":"status-bar","id":"scaleBarB","rect":{"x":0,"y":0,"w":400,"h":32},"scale":{"x":1.5,"y":1.5},"items":[{"id":"s","text":"S","leadingControl":{"type":"check-box","id":"scaleBarSlotB","scale":{"x":2,"y":2}}}]}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, barA) == 1, "scale status layout A");
        auto* ba = dynamic_cast<StatusBar*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleBarA")));
        auto* sa = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleBarSlotA")));
        float bw1 = (ba && ba->getStatusItem("s")) ? ba->getStatusItem("s")->hitRect.width : 0.0f;
        float bslotW = sa ? sa->getRect().width : 0.0f;

        CHECK(UICornerstone_LoadLayout(g_uiInstance, barB) == 1, "scale status layout B");
        auto* bb = dynamic_cast<StatusBar*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleBarB")));
        auto* sb = dynamic_cast<CheckBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "scaleBarSlotB")));
        float bw2 = (bb && bb->getStatusItem("s")) ? bb->getStatusItem("s")->hitRect.width : 0.0f;
        CHECK(bslotW > 0.0f && std::fabs((bw2 - bw1) - bslotW) < 1.0f,
              "status width uses slot own scale once (no host double scale)");
        if (bb && sb && bb->getStatusItem("s")) {
            g_statusClicks = 0;
            bb->setStatusItemOnClick("s", [](shared_ptr<StatusItem>) { ++g_statusClicks; });
            clickControlCenter(bb, sb);
            CHECK(g_statusClicks == 0, "scaled status slot hit suppresses item click");
            auto* item = bb->getStatusItem("s");
            clickHostLocal(bb, item->hitRect.left + item->hitRect.width - 2.0f,
                           item->hitRect.top + item->hitRect.height * 0.5f);
            CHECK(g_statusClicks == 1, "scaled status non-slot click triggers item onClick");
        }
    }

    // 解析器深度：持久设置、根级单次覆盖、非法值忽略
    {
        LayoutParser p;
        p.setMaxParseDepth(3);
        CHECK(p.parseLayout(R"({"controls":[{"type":"panel","id":"pd1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"pd2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"pd3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"pd4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})") != nullptr,
              "parser persistent depth layout");
        CHECK(p.findControlById("pd3") && !p.findControlById("pd4"),
              "setMaxParseDepth persistent=3");

        p.parseLayout(R"({"max-nest-depth":2,"controls":[{"type":"panel","id":"od1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"od2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"od3","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]})");
        CHECK(p.findControlById("od2") && !p.findControlById("od3"),
              "JSON max-nest-depth overrides once");

        p.parseLayout(R"({"controls":[{"type":"panel","id":"rd1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"rd2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"rd3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"rd4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})");
        CHECK(p.findControlById("rd3") && !p.findControlById("rd4"),
              "JSON depth override restored after parse");

        p.parseLayout(R"({"max-nest-depth":0,"controls":[{"type":"panel","id":"id1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"id2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"id3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"id4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})");
        CHECK(p.findControlById("id3") && !p.findControlById("id4"),
              "invalid JSON max-nest-depth ignored");

        p.setMaxParseDepth(0);
        p.parseLayout(R"({"controls":[{"type":"panel","id":"jd1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"jd2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"jd3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"jd4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})");
        CHECK(p.findControlById("jd3") && !p.findControlById("jd4"),
              "invalid setMaxParseDepth ignored");
    }

    // 端到端：根级 max-nest-depth 3，第 4 层跳过
    {
        const char* deep = R"({"max-nest-depth":3,"controls":[{"type":"panel","id":"d1","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"d2","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"d3","rect":{"x":0,"y":0,"w":10,"h":10},"children":[{"type":"panel","id":"d4","rect":{"x":0,"y":0,"w":10,"h":10}}]}]}]}]})";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, deep) == 1, "depth layout loaded");
        CHECK(UICornerstone_FindControl(g_uiInstance, "d3") != nullptr, "depth 3 present");
        CHECK(UICornerstone_FindControl(g_uiInstance, "d4") == nullptr, "depth 4 skipped");
    }

    printf("---- CR20261121001 slot controls: pass=%d fail=%d ----\n", g_pass, g_fail);
}
} // namespace

class SlotControlsApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_slot_controls");
        BENCH->setOnInitial([](shared_ptr<Bench>) {
            UICornerstone_LoadLayoutFromFile(g_uiInstance,
                (Platform::GetBasePath() + "layouts/cr_slot_controls.json").c_str());
        });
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
    return TestRunMain<SlotControlsApp>(argc, argv);
}
