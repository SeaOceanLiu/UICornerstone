// CR20261206002：LayoutParser 事件绑定必须传实际 Control sender
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "ContextMenu.h"
#include "LayoutParser.h"
#include "ListView.h"
#include "Menu.h"
#include "NumericUpDown.h"
#include "PlatformUtils.h"
#include "Splitter.h"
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

shared_ptr<Control> g_e1Sender;
float g_e1Ratio = -1.0f;

UIControlHandle g_e2Ctl = nullptr;
float g_e2Ratio = -1.0f;

shared_ptr<Control> g_tabSender;
shared_ptr<Control> g_nudSender;
shared_ptr<Control> g_lvSender;
shared_ptr<Control> g_tvSender;
shared_ptr<Control> g_ctxSender;

void e2Action(UIControlHandle ctl, void* userData) {
    (void)userData;
    g_e2Ctl = ctl;
    float r = -1.0f;
    if (ctl && UICornerstone_GetFloat(g_uiInstance, ctl, "ratio", &r) == 1)
        g_e2Ratio = r;
}

const char* kRootStart = R"({"controls":[{"type":"panel","id":"root","rect":{"x":0,"y":0,"w":800,"h":600},"children":[)";
const char* kRootEnd = R"(]}]})";

string wrap(const char* child) { return string(kRootStart) + child + kRootEnd; }

void activate(const shared_ptr<Control>& root) {
    if (!root) return;
    BENCH->addControl(root);
    root->create();
    BENCH->update();
}

void runChecks() {
    // E1：LayoutParser C++ handler 收到 Splitter sender
    {
        LayoutParser parser;
        parser.registerHandler("onMoved", [](shared_ptr<Control> ctl) {
            g_e1Sender = ctl;
            auto* sp = dynamic_cast<Splitter*>(ctl.get());
            if (sp) g_e1Ratio = sp->getSplitRatio();
        });
        auto root = parser.parseLayout(wrap(R"(
            {"type":"splitter","id":"sp","rect":{"x":200,"y":0,"w":6,"h":600},
             "events":{"onSplitterMoved":"onMoved"}})"));
        CHECK(root != nullptr, "E1 layout parsed");
        auto sp = dynamic_pointer_cast<Splitter>(parser.findControlById("sp"));
        CHECK(sp != nullptr, "E1 splitter found");
        if (sp) sp->setSplitRatio(0.6f);
        CHECK(g_e1Sender != nullptr && g_e1Sender.get() == sp.get(),
              "E1 handler sender non-null/type");
        CHECK(std::fabs(g_e1Ratio - 0.6f) < 0.01f, "E1 sender ratio 0.6");
    }

    // E2：C ABI action 收到 ctl，并可 GetFloat("ratio")
    {
        UICornerstone_RegisterAction(g_uiInstance, "onMovedCabi", e2Action, nullptr);
        const string json = wrap(R"(
            {"type":"splitter","id":"spCabi","rect":{"x":200,"y":0,"w":6,"h":600},
             "events":{"onSplitterMoved":"onMovedCabi"}})");
        CHECK(UICornerstone_LoadLayout(g_uiInstance, json.c_str()) == 1,
              "E2 load layout");
        UIControlHandle sp = UICornerstone_FindControl(g_uiInstance, "spCabi");
        CHECK(sp != nullptr, "E2 splitter found");
        if (sp) UICornerstone_SetFloat(g_uiInstance, sp, "ratio", 0.58f);
        CHECK(g_e2Ctl != nullptr, "E2 action ctl non-null");
        CHECK(std::fabs(g_e2Ratio - 0.58f) < 0.01f,
              "E2 GetFloat(ratio)==0.58 via ctl");
    }

    // E5a：TabControl sender
    {
        LayoutParser parser;
        parser.registerHandler("onTab", [](shared_ptr<Control> ctl) { g_tabSender = ctl; });
        auto root = parser.parseLayout(wrap(R"(
            {"type":"tab-control","id":"tabs","rect":{"x":0,"y":0,"w":400,"h":200},
             "tabs":[{"title":"A","page":{"type":"panel"}},{"title":"B","page":{"type":"panel"}}],
             "events":{"onTabChange":"onTab"}})"));
        auto tc = dynamic_pointer_cast<TabControl>(parser.findControlById("tabs"));
        CHECK(root != nullptr && tc != nullptr, "E5a tab parsed");
        if (tc) tc->setCurrentIndex(1);
        CHECK(g_tabSender != nullptr && g_tabSender.get() == tc.get(),
              "E5a tab sender non-null/type");
    }

    // E5b：NumericUpDown sender
    {
        LayoutParser parser;
        parser.registerHandler("onNud", [](shared_ptr<Control> ctl) { g_nudSender = ctl; });
        auto root = parser.parseLayout(wrap(R"(
            {"type":"numeric-up-down","id":"nud","rect":{"x":0,"y":0,"w":150,"h":34},
             "value":5,"range":{"min":0,"max":10},"events":{"onValueChanged":"onNud"}})"));
        auto nud = dynamic_pointer_cast<NumericUpDown>(parser.findControlById("nud"));
        CHECK(root != nullptr && nud != nullptr, "E5b nud parsed");
        if (nud) nud->setValue(7.0);
        CHECK(g_nudSender != nullptr && g_nudSender.get() == nud.get(),
              "E5b nud sender non-null/type");
    }

    // E5c：ListView cell edit sender
    {
        LayoutParser parser;
        parser.registerHandler("onCell", [](shared_ptr<Control> ctl) { g_lvSender = ctl; });
        auto root = parser.parseLayout(wrap(R"(
            {"type":"list-view","id":"lv","rect":{"x":0,"y":0,"w":400,"h":200},
             "columns":[{"title":"A","width":120,"sortable":true}],
             "rows":[{"id":"r1","cells":["x"]}],
             "cell-editing":true,
             "editable-columns":"0",
             "events":{"onCellEditBegin":"onCell"}})"));
        auto lv = dynamic_pointer_cast<ListView>(parser.findControlById("lv"));
        CHECK(root != nullptr && lv != nullptr, "E5c list parsed");
        activate(root);
        if (lv) lv->beginEditCell(0, 0);
        CHECK(g_lvSender != nullptr && g_lvSender.get() == lv.get(),
              "E5c list sender non-null/type");
    }

    // E5d：TreeView node edit sender
    {
        LayoutParser parser;
        parser.registerHandler("onNode", [](shared_ptr<Control> ctl) { g_tvSender = ctl; });
        auto root = parser.parseLayout(wrap(R"(
            {"type":"tree-view","id":"tv","rect":{"x":0,"y":0,"w":400,"h":200},
             "label-editing":true,
             "items":[{"id":"n1","label":"Node 1"}],
             "events":{"onNodeEditBegin":"onNode"}})"));
        auto tv = dynamic_pointer_cast<TreeView>(parser.findControlById("tv"));
        CHECK(root != nullptr && tv != nullptr, "E5d tree parsed");
        activate(root);
        if (tv) tv->beginEditNode("n1");
        CHECK(g_tvSender != nullptr && g_tvSender.get() == tv.get(),
              "E5d tree sender non-null/type");
    }

    // E5e：ContextMenu MenuItem sender
    {
        LayoutParser parser;
        parser.registerHandler("onCtx", [](shared_ptr<Control> ctl) { g_ctxSender = ctl; });
        auto root = parser.parseLayout(R"({"controls":[{"type":"context-menu","id":"ctx",
            "items":[{"caption":"Copy","events":{"onClick":"onCtx"}}]}]})");
        auto cm = dynamic_pointer_cast<ContextMenu>(parser.findControlById("ctx"));
        CHECK(root != nullptr && cm != nullptr, "E5e context parsed");
        if (cm && cm->getMenuPanel() && !cm->getMenuPanel()->getItems().empty()) {
            auto item = cm->getMenuPanel()->getItems()[0];
            if (item && item->getOnClick()) item->getOnClick()(item);
        }
        CHECK(g_ctxSender != nullptr && g_ctxSender.get() != nullptr,
              "E5e context sender non-null");
    }

    printf("== CR20261206002 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class EventSenderApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_layout_event_sender"); return true; }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 4 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<EventSenderApp>(argc, argv);
}
