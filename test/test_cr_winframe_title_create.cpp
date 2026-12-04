// CR20261203001：WinFrame 布局加载后标题 Label 可见
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Label.h"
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
shared_ptr<WinFrame> g_wf;

WinFrame* findWf(const string& id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id.c_str());
    return h ? dynamic_cast<WinFrame*>(static_cast<Control*>(h)) : nullptr;
}

void setup() {
    g_wf = make_shared<WinFrame>(nullptr, SRect(20, 20, 320, 200));
    g_wf->setTitle("BuilderTitle");
    BENCH->addControl(g_wf);
    g_wf->create();
}

void runChecks() {
    // T2 Builder 路径：create 后 titleLabel 已创建/可见
    auto lab = g_wf->getTitleLabel();
    CHECK(lab != nullptr, "T2 title label exists");
    if (lab) {
        CHECK(lab->getVisible(), "T2b builder title visible");
        CHECK(lab->getCaption() == "BuilderTitle", "T2c builder caption");
    }

    // T1 布局路径
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf_json","rect":{"x":360,"y":20,"w":320,"h":200},"title":"JsonTitle"}
    ]})");
    WinFrame* jw = findWf("wf_json");
    CHECK(jw != nullptr, "T1 layout win-frame loaded");
    if (jw) {
        jw->show();
        auto* jl = jw->getTitleLabel().get();
        CHECK(jl && jl->getVisible() && jl->getCaption() == "JsonTitle",
              "T1b layout title visible/caption");
    }

    // T3 初始隐藏：自身 hidden，titleLabel 已创建/visible；show 后文字可见
    UICornerstone_LoadLayout(g_uiInstance, R"({"controls":[
        {"type":"win-frame","id":"wf_hidden","rect":{"x":20,"y":240,"w":320,"h":200},"title":"HiddenTitle","visible":false}
    ]})");
    WinFrame* hw = findWf("wf_hidden");
    CHECK(hw != nullptr, "T3 hidden win-frame loaded");
    if (hw) {
        auto* hl = hw->getTitleLabel().get();
        CHECK(!hw->getVisible(), "T3b frame stays hidden");
        CHECK(hl && hl->getVisible() && hl->getCaption() == "HiddenTitle",
              "T3c title label created while frame hidden");
        hw->show();
        CHECK(hw->getVisible() && hw->getTitleLabel()->getVisible(), "T3d show reveals title");
    }

    // T4 create 后 setTitle 更新
    g_wf->setTitle("Updated");
    CHECK(g_wf->getTitleLabel() && g_wf->getTitleLabel()->getCaption() == "Updated", "T4 setTitle after create");

    // T7 setRect 后标题不丢
    g_wf->setRect(SRect(20, 20, 360, 220));
    CHECK(g_wf->getTitleLabel() && g_wf->getTitleLabel()->getCaption() == "Updated" &&
          g_wf->getTitleLabel()->getVisible(), "T7 setRect keeps title");

    // T5 hide/show 回归
    g_wf->hide();
    g_wf->show();
    CHECK(g_wf->getVisible() && g_wf->getTitleLabel()->getVisible(), "T5 hide/show title");

    printf("== CR20261203001 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class WfTitleApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_winframe_title_create");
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
    return TestRunMain<WfTitleApp>(argc, argv);
}
