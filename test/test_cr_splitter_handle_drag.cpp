// CR20261127006：Splitter 手柄模式拖动 1:1（累计位移不得重复叠加）
#include <cmath>
#include <cstdio>
#include <memory>

#include "Bench.h"
#include "Panel.h"
#include "Splitter.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"

using namespace std;

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

shared_ptr<Event> mouseEvent(EventType type, float x, float y) {
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) ev->mousePos = {x, y};
    else ev->mouseButton = {x, y, MouseButton::Left};
    return ev;
}

struct Fixture {
    shared_ptr<Panel> holder;
    shared_ptr<Splitter> handle;
};

Fixture makeFixture(bool horizontal, float xScale = 1.0f, float yScale = 1.0f,
                    float start = 300.0f, float parentW = 800.0f, float parentH = 400.0f) {
    Fixture f;
    f.holder = make_shared<Panel>(nullptr, SRect(10, 10, parentW, parentH), xScale, yScale);
    f.holder->create();
    BENCH->addControl(f.holder);
    f.handle = make_shared<Splitter>(nullptr,
        horizontal ? SRect(start, 0, 8, parentH) : SRect(0, start, parentW, 8));
    f.handle->setOrientation(horizontal);
    f.handle->setThickness(8);
    f.holder->addControl(f.handle);
    return f;
}

void dragBy(Fixture& f, int steps, float stepPx) {
    SRect d = f.handle->getDrawRect();
    const float cx = d.left + d.width * 0.5f;
    const float cy = d.top + d.height * 0.5f;
    f.handle->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
    for (int i = 1; i <= steps; ++i) {
        if (f.handle->isHorizontal())
            f.handle->handleEvent(mouseEvent(EventType::MouseMove, cx + stepPx * i, cy));
        else
            f.handle->handleEvent(mouseEvent(EventType::MouseMove, cx, cy + stepPx * i));
    }
    f.handle->handleEvent(mouseEvent(EventType::MouseUp,
        f.handle->isHorizontal() ? cx + stepPx * steps : cx,
        f.handle->isHorizontal() ? cy : cy + stepPx * steps));
}

void runChecks() {
    // T1/T2/T3：单步、10×10、1×100 结果一致；多步不得加速
    {
        auto f1 = makeFixture(true);
        dragBy(f1, 1, 100.0f);
        CHECK(std::fabs(f1.handle->getRect().left - 400.0f) < 0.01f,
              "T1 handle mode single +100 -> 400");

        auto f10 = makeFixture(true);
        dragBy(f10, 10, 10.0f);
        CHECK(std::fabs(f10.handle->getRect().left - 400.0f) < 0.01f,
              "T2 handle mode 10x10 -> 400 (no accumulation)");
        CHECK(f10.handle->getSplitRatio() > 0.49f && f10.handle->getSplitRatio() < 0.51f,
              "T2 ratio ~0.5");

        auto f100 = makeFixture(true);
        dragBy(f100, 100, 1.0f);
        CHECK(std::fabs(f100.handle->getRect().left - 400.0f) < 0.01f,
              "T3 handle mode 100x1 -> 400 (fast/slow equivalent)");
    }

    // T4：往返回到起点
    {
        auto f = makeFixture(true);
        SRect d = f.handle->getDrawRect();
        const float cx = d.left + d.width * 0.5f, cy = d.top + d.height * 0.5f;
        f.handle->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        f.handle->handleEvent(mouseEvent(EventType::MouseMove, cx + 100.0f, cy));
        f.handle->handleEvent(mouseEvent(EventType::MouseMove, cx, cy));
        f.handle->handleEvent(mouseEvent(EventType::MouseUp, cx, cy));
        CHECK(std::fabs(f.handle->getRect().left - 300.0f) < 0.01f,
              "T4 drag +100 then -100 returns to 300");
    }

    // T5：父边界钳制
    {
        auto f = makeFixture(true);
        SRect d = f.handle->getDrawRect();
        const float cx = d.left + d.width * 0.5f, cy = d.top + d.height * 0.5f;
        f.handle->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        f.handle->handleEvent(mouseEvent(EventType::MouseMove, cx + 5000.0f, cy));
        f.handle->handleEvent(mouseEvent(EventType::MouseUp, cx + 5000.0f, cy));
        CHECK(std::fabs(f.handle->getRect().left - 792.0f) < 0.01f,
              "T5 clamp right = parent.width - thickness");
        CHECK(f.handle->getSplitRatio() >= 0.99f, "T5 ratio <= 1");
    }

    // T6：2x 缩放屏幕 1:1（逻辑位移 = 屏幕位移 / 2）
    {
        auto f = makeFixture(true, 2.0f, 2.0f, 100.0f, 400.0f, 200.0f);
        SRect d = f.handle->getDrawRect();
        const float cx = d.left + d.width * 0.5f, cy = d.top + d.height * 0.5f;
        f.handle->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        f.handle->handleEvent(mouseEvent(EventType::MouseMove, cx + 100.0f, cy));
        f.handle->handleEvent(mouseEvent(EventType::MouseUp, cx + 100.0f, cy));
        CHECK(std::fabs(f.handle->getRect().left - 150.0f) < 0.01f,
              "T6 2x scale: +100 screen -> +50 logical");
    }

    // T7：垂直方向多步
    {
        auto f = makeFixture(false, 1.0f, 1.0f, 150.0f, 800.0f, 400.0f);
        dragBy(f, 10, 10.0f);
        CHECK(std::fabs(f.handle->getRect().top - 250.0f) < 0.01f,
              "T7 vertical 10x10 -> 250");
    }

    // T13：拖拽中应用每帧 SetRect 到当前一致位置，下一次 Move 仍 1:1
    {
        auto f = makeFixture(true);
        SRect d = f.handle->getDrawRect();
        const float cx = d.left + d.width * 0.5f, cy = d.top + d.height * 0.5f;
        f.handle->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        for (int i = 1; i <= 5; ++i) {
            f.handle->handleEvent(mouseEvent(EventType::MouseMove, cx + i * 10.0f, cy));
            SRect r = f.handle->getRect();
            f.handle->setRect(SRect(r.left, r.top, r.width, r.height));   // 应用幂等校准
        }
        f.handle->handleEvent(mouseEvent(EventType::MouseUp, cx + 50.0f, cy));
        CHECK(std::fabs(f.handle->getRect().left - 350.0f) < 0.01f,
              "T13 app SetRect each frame, drag remains 1:1");
    }

    // T14：按下未移动直接抬起，位置/ratio 不变
    {
        auto f = makeFixture(true);
        SRect d = f.handle->getDrawRect();
        const float cx = d.left + d.width * 0.5f, cy = d.top + d.height * 0.5f;
        const float before = f.handle->getRect().left;
        f.handle->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        f.handle->handleEvent(mouseEvent(EventType::MouseUp, cx, cy));
        CHECK(std::fabs(f.handle->getRect().left - before) < 0.01f,
              "T14 down/up without move keeps position");
        CHECK(std::fabs(f.handle->getSplitRatio() - 0.5f) < 0.01f,
              "T14 ratio unchanged (start ratio 0.5)");
    }

    printf("---- CR20261127006 splitter handle drag: pass=%d fail=%d ----\n", g_pass, g_fail);
}

} // namespace

class SplitterHandleDragApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_splitter_handle_drag");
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
    return TestRunMain<SplitterHandleDragApp>(argc, argv);
}
