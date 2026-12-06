// CR20261203007：Splitter 清空 first-linked/second-linked
#include <cmath>
#include <cstdio>
#include <memory>

#include "Bench.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "Splitter.h"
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
shared_ptr<Panel> g_root, g_p1, g_p2;
shared_ptr<Splitter> g_sp;

void setup() {
    g_root = make_shared<Panel>(nullptr, SRect(0, 0, 600, 400));
    BENCH->addControl(g_root); g_root->create();

    g_p1 = make_shared<Panel>(nullptr, SRect(0, 0, 200, 400));
    g_p2 = make_shared<Panel>(nullptr, SRect(200, 0, 200, 400));
    g_sp = make_shared<Splitter>(nullptr, SRect(200, 0, 6, 400));
    g_root->addControl(g_p1); g_p1->create();
    g_root->addControl(g_p2); g_p2->create();
    g_root->addControl(g_sp); g_sp->create();
    g_sp->setLinkedControls(g_p1, g_p2);
}

void runChecks() {
    Control* sp = static_cast<Control*>(g_sp.get());

    // T1 清空 first：second 保留
    CHECK(UICornerstone_SetPtr(g_uiInstance, sp, "first-linked", nullptr) == 1, "T1 clear first");
    void* out = (void*)1;
    CHECK(UICornerstone_GetPtr(g_uiInstance, sp, "first-linked", &out) == 0 && out == nullptr,
          "T1b first empty");
    out = nullptr;
    CHECK(UICornerstone_GetPtr(g_uiInstance, sp, "second-linked", &out) == 1 && out != nullptr,
          "T1c second kept");

    // 重新链接后清空 second；拖拽/比例不再调整 p2
    g_sp->setLinkedControls(g_p1, g_p2);
    float p2w = g_p2->getRect().width;
    CHECK(UICornerstone_SetPtr(g_uiInstance, sp, "second-linked", nullptr) == 1, "T2 clear second");
    g_sp->setSplitRatio(0.8f);
    CHECK(std::fabs(g_p2->getRect().width - p2w) < 0.01f, "T2b drag/ratio no longer adjusts p2");

    // T3 两侧都清空
    CHECK(UICornerstone_SetPtr(g_uiInstance, sp, "first-linked", nullptr) == 1, "T3 clear first again");
    out = (void*)1;
    CHECK(UICornerstone_GetPtr(g_uiInstance, sp, "first-linked", &out) == 0 && out == nullptr, "T3b both empty");
    p2w = g_p2->getRect().width;
    g_sp->setSplitRatio(0.2f);
    CHECK(std::fabs(g_p2->getRect().width - p2w) < 0.01f, "T3c no linked no auto layout");

    // T4 清空后重新链接
    g_sp->setLinkedControls(g_p1, g_p2);
    out = nullptr;
    CHECK(UICornerstone_GetPtr(g_uiInstance, sp, "first-linked", &out) == 1 && out != nullptr,
          "T4 relink first");
    g_sp->setSplitRatio(0.6f);
    CHECK(g_p1->getRect().width > 0.0f && g_p2->getRect().width > 0.0f, "T4b relink layout works");

    // T5 非空错误类型返回 0（用非 ControlImpl? 所有控件都是；用无效指针不再测试，避免 UB）

    printf("== CR20261203007 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class ClearLinksApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_splitter_clear_links"); setup(); return true; }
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
    return TestRunMain<ClearLinksApp>(argc, argv);
}
