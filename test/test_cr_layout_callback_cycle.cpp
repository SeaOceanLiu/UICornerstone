// CR20261206003：LayoutParser 回调 self-cycle 强引用修复回归。
#include <cstdio>
#include <memory>
#include <string>

#include "CheckBox.h"
#include "DataContext.h"
#include "EventTypes.h"
#include "LayoutParser.h"
#include "TreeView.h"

using namespace std;

namespace {
int g_pass = 0;
int g_fail = 0;

void check(bool ok, const char* name) {
    if (ok) {
        ++g_pass;
        printf("OK   %s\n", name);
    } else {
        ++g_fail;
        printf("FAIL %s\n", name);
    }
}

const char* kTreeLayout = R"({"controls":[{
  "type":"tree-view","id":"tv","rect":{"x":0,"y":0,"w":240,"h":160},
  "items":[{"id":"n1","label":"Node 1"}],
  "events":{"onSelect":"onSel"}
}]})";

const char* kCheckLayout = R"({"controls":[{
  "type":"check-box","id":"cb","caption":"Flag","rect":{"x":10,"y":10,"w":160,"h":30},
  "bind":{"check-state":{"source":"flag","mode":"twoway"}}
}]})";

void testTreeViewSenderAndCycle() {
    // C1：sender 非空/类型正确/正常事件值。
    {
        LayoutParser parser;
        shared_ptr<Control> sender;
        parser.registerHandler("onSel", [&sender](shared_ptr<Control> ctl) { sender = ctl; });
        auto root = parser.parseLayout(kTreeLayout);
        auto tv = dynamic_pointer_cast<TreeView>(parser.findControlById("tv"));
        check(root != nullptr && tv != nullptr, "C1 TreeView layout parsed/found");
        bool selected = tv ? tv->selectNode("n1") : false;
        check(selected, "C1 TreeView selectNode succeeds");
        check(sender != nullptr && sender.get() == tv.get(),
              "C1 TreeView onSelect handler sender non-null/type");
        sender.reset();
    }

    // C2：TreeView 含 onSelect 回调时仍可析构（无 self-cycle）。
    {
        weak_ptr<Control> weakTv;
        {
            LayoutParser parser;
            parser.registerHandler("onSel", [](shared_ptr<Control>) {});
            auto root = parser.parseLayout(kTreeLayout);
            auto tv = dynamic_pointer_cast<TreeView>(parser.findControlById("tv"));
            check(root != nullptr && tv != nullptr, "C2 TreeView layout parsed/found");
            weakTv = tv;
            tv.reset();
            root.reset();
            parser.reset();   // clear + clearHandlers
        }
        check(weakTv.expired(), "C2 TreeView weak_ptr expired after release");
    }
}

void testCheckBoxBindingAndCycle() {
    // C3：one-way watch + 双向点击 handleEvent 路径（非 setCheckState）。
    {
        DataContext dc;
        LayoutParser parser(&dc);
        auto root = parser.parseLayout(kCheckLayout);
        auto cb = dynamic_pointer_cast<CheckBox>(parser.findControlById("cb"));
        check(root != nullptr && cb != nullptr, "C3 CheckBox layout parsed/found");
        if (cb) {
            dc.set("flag", string("checked"));
            check(cb->getCheckState() == CheckState::Checked,
                  "C3 one-way watch updates CheckBox state");
            dc.set("flag", string("unchecked"));
            check(cb->getCheckState() == CheckState::Unchecked,
                  "C3 one-way watch resets CheckBox state");

            auto ev = make_shared<Event>(EventType::MouseUp);
            ev->mouseButton = {50.0f, 20.0f, MouseButton::Left};
            bool handled = cb->handleEvent(ev);
            check(handled, "C3 CheckBox MouseUp handled");
            check(cb->getCheckState() == CheckState::Checked,
                  "C3 CheckBox toggled by MouseUp");
            check(dc.get("flag").asString() == "checked",
                  "C3 two-way onCheckChanged updates DataContext via handleEvent");
        }
    }

    // C4：CheckBox 双向绑定回调无 self-cycle，释放后析构。
    {
        weak_ptr<Control> weakCb;
        {
            DataContext dc;
            LayoutParser parser(&dc);
            auto root = parser.parseLayout(kCheckLayout);
            auto cb = dynamic_pointer_cast<CheckBox>(parser.findControlById("cb"));
            check(root != nullptr && cb != nullptr, "C4 CheckBox layout parsed/found");
            weakCb = cb;
            cb.reset();
            root.reset();
            parser.reset();
        }
        check(weakCb.expired(), "C4 CheckBox weak_ptr expired after release");
    }
}

void testRepeatedLoadRelease() {
    // C5：反复解析/释放，回调不残留引用环。
    bool allExpired = true;
    for (int i = 0; i < 20; ++i) {
        weak_ptr<Control> weakTv;
        weak_ptr<Control> weakCb;
        {
            LayoutParser parserTv;
            parserTv.registerHandler("onSel", [](shared_ptr<Control>) {});
            auto rootTv = parserTv.parseLayout(kTreeLayout);
            auto tv = dynamic_pointer_cast<TreeView>(parserTv.findControlById("tv"));
            weakTv = tv;
            tv.reset();
            rootTv.reset();
            parserTv.reset();
        }
        {
            DataContext dc;
            LayoutParser parserCb(&dc);
            auto rootCb = parserCb.parseLayout(kCheckLayout);
            auto cb = dynamic_pointer_cast<CheckBox>(parserCb.findControlById("cb"));
            weakCb = cb;
            cb.reset();
            rootCb.reset();
            parserCb.reset();
        }
        if (!weakTv.expired() || !weakCb.expired()) allExpired = false;
    }
    check(allExpired, "C5 repeated parse/release 20x all controls expired");
}

} // namespace

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    testTreeViewSenderAndCycle();
    testCheckBoxBindingAndCycle();
    testRepeatedLoadRelease();
    printf("== CR20261206003 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
