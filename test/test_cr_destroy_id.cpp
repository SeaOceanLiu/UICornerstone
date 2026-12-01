// CR20261130004：DestroyControl 清理树 id / GetControlId 无断言入口
#include <cstdio>
#include <string>

#include "Bench.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UIContext.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

string idOf(UIControlHandle h) { return string(UICornerstone_GetControlId(g_uiInstance, h)); }

UIControlHandle mkButton(const char* text, float y) {
    return UICornerstone_CreateButton(g_uiInstance, text, 20, y, 120, 30, 1.0f, 1.0f);
}
UIControlHandle mkPanel(float y) {
    return UICornerstone_CreatePanel(g_uiInstance, 20, y, 260, 80, 1.0f, 1.0f);
}

void runChecks() {
    // T1 销毁后旧句柄为空（地址复用前），新控件 id 正确
    UIControlHandle a = mkButton("A", 20);
    UICornerstone_SetControlId(g_uiInstance, a, "a");
    UICornerstone_DestroyControl(g_uiInstance, a);
    CHECK(idOf(a).empty(), "T1 old handle id empty before reuse");

    UIControlHandle b = mkButton("B", 20);
    UICornerstone_SetControlId(g_uiInstance, b, "b");
    CHECK(idOf(b) == "b", "T1b new control keeps own id");
    char ibuf[32] = {0}; int ilen = -1;
    UICornerstone_GetString(g_uiInstance, b, "id", ibuf, (int)sizeof(ibuf), &ilen);
    CHECK(string(ibuf).empty(), "T1c GetString(id) empty (SetControlId does not sync jsonId)");

    // T2 1000 次 create/destroy + map 不增长
    const size_t base = g_uiInstance->controlsById.size();
    bool loopOk = true;
    for (int i = 0; i < 1000; ++i) {
        UIControlHandle h = mkButton("L", 60);
        UICornerstone_SetControlId(g_uiInstance, h, ("btn_" + std::to_string(i)).c_str());
        if (idOf(h) != "btn_" + std::to_string(i)) loopOk = false;
        UICornerstone_DestroyControl(g_uiInstance, h);
    }
    CHECK(loopOk, "T2 1000 create/destroy ids correct");
    CHECK(g_uiInstance->controlsById.size() == base, "T2b controlsById does not grow");

    // T3 父销毁连带子 id（复用前断言旧句柄为空）
    UIControlHandle p = mkPanel(120);
    UICornerstone_SetControlId(g_uiInstance, p, "parent");
    UIControlHandle c1 = mkButton("C1", 130);
    UIControlHandle c2 = mkButton("C2", 160);
    UICornerstone_SetControlId(g_uiInstance, c1, "child1");
    UICornerstone_SetControlId(g_uiInstance, c2, "child2");
    UICornerstone_AddChildControl(g_uiInstance, p, c1);
    UICornerstone_AddChildControl(g_uiInstance, p, c2);
    UICornerstone_DestroyControl(g_uiInstance, p);
    CHECK(idOf(p).empty() && idOf(c1).empty() && idOf(c2).empty(),
          "T3 parent+children ids cleared after destroy");
    UIControlHandle n1 = mkButton("N1", 120);
    UICornerstone_SetControlId(g_uiInstance, n1, "new1");
    CHECK(idOf(n1) == "new1", "T3b reused address gets new id");

    // T3c RemoveChild 保活：父销毁但子 id 保留
    UIControlHandle p2 = mkPanel(260);
    UICornerstone_SetControlId(g_uiInstance, p2, "parent2");
    UIControlHandle k = mkButton("K", 270);
    UICornerstone_SetControlId(g_uiInstance, k, "child_keep");
    UICornerstone_AddChildControl(g_uiInstance, p2, k);
    CHECK(UICornerstone_RemoveChild(g_uiInstance, p2, k) == 1, "T3c remove child ok");
    UICornerstone_DestroyControl(g_uiInstance, p2);
    CHECK(idOf(k) == "child_keep", "T3d kept child id preserved");
    UICornerstone_DestroyControl(g_uiInstance, k);

    // T4 改 id 后销毁
    UIControlHandle d = mkButton("D", 360);
    UICornerstone_SetControlId(g_uiInstance, d, "d1");
    UICornerstone_SetControlId(g_uiInstance, d, "d2");
    UICornerstone_DestroyControl(g_uiInstance, d);
    CHECK(idOf(d).empty(), "T4 changed id cleaned");

    // T7 幂等/无效句柄（Debug 不触发断言）
    UICornerstone_DestroyControl(g_uiInstance, a);      // repeated
    UICornerstone_DestroyControl(g_uiInstance, nullptr);
    UICornerstone_DestroyControl(g_uiInstance, c1);     // already destroyed with parent
    CHECK(idOf(nullptr).empty(), "T7 no crash / idempotent destroy");

    UICornerstone_DestroyControl(g_uiInstance, b);
    UICornerstone_DestroyControl(g_uiInstance, n1);

    printf("== CR20261130004 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class DestroyIdApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_destroy_id");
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
    return TestRunMain<DestroyIdApp>(argc, argv);
}
