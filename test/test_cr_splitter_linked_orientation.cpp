// CR20261203008：Splitter linked 模式 orientation/live rect
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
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

constexpr float kEps = 0.01f;

bool approx(float a, float b) { return std::fabs(a - b) < kEps; }

shared_ptr<Event> mouseEvent(EventType type, float x, float y) {
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) ev->mousePos = {x, y};
    else ev->mouseButton = {x, y, MouseButton::Left};
    return ev;
}

void keyDown(Splitter& sp, KeyCode code, KeyMod mod = KeyMod::None) {
    sp.setFocused(true);
    auto ev = make_shared<Event>(EventType::KeyDown);
    ev->keyEvent.keycode = code;
    ev->keyEvent.mod = mod;
    sp.handleEvent(ev);
}

struct Fixture {
    shared_ptr<Panel> root;
    shared_ptr<Panel> first;
    shared_ptr<Panel> second;
    shared_ptr<Splitter> sp;
};

Fixture makeFixture(bool vertical, float parentW, float parentH,
                    float firstX, float firstY, float thickness,
                    float ratio = 0.5f, float minFirst = 20.0f, float minSecond = 20.0f,
                    float parentLeft = 0.0f, float parentTop = 0.0f,
                    float parentScale = 1.0f, float splitterScale = 1.0f,
                    bool link = true) {
    Fixture f;
    f.root = make_shared<Panel>(nullptr, SRect(parentLeft, parentTop, parentW, parentH),
                                parentScale, parentScale);
    BENCH->addControl(f.root);
    f.root->create();

    const float secondX = vertical ? firstX + 100.0f + thickness : firstX;
    const float secondY = vertical ? firstY : firstY + 100.0f + thickness;
    f.first = make_shared<Panel>(nullptr,
        SRect(firstX, firstY, vertical ? 100.0f : parentW, vertical ? parentH : 100.0f));
    // CR20261205001：既有用例期望 second 原边界 = parent 边缘
    f.second = make_shared<Panel>(nullptr,
        SRect(secondX, secondY,
              vertical ? std::max(0.0f, parentW - secondX) : parentW,
              vertical ? parentH : std::max(0.0f, parentH - secondY)));
    f.sp = make_shared<Splitter>(nullptr,
        vertical ? SRect(firstX, firstY, thickness, parentH)
                 : SRect(firstX, firstY, parentW, thickness),
        splitterScale, splitterScale);

    f.root->addControl(f.first); f.first->create();
    f.root->addControl(f.second); f.second->create();
    f.root->addControl(f.sp); f.sp->create();

    f.sp->setThickness(thickness);
    if (!vertical) f.sp->setOrientation(false);
    f.sp->setMinSize(minFirst, minSecond);
    if (link) {
        f.sp->setLinkedControls(f.first, f.second);
        if (!approx(ratio, 0.5f)) f.sp->setSplitRatio(ratio);
    }
    return f;
}

void dragBy(Fixture& f, float dx, float dy, int steps = 2) {
    SRect d = f.sp->getDrawRect();
    const float cx = d.left + d.width * 0.5f;
    const float cy = d.top + d.height * 0.5f;
    f.sp->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
    for (int i = 1; i <= steps; ++i)
        f.sp->handleEvent(mouseEvent(EventType::MouseMove, cx + dx * i / steps,
                                     cy + dy * i / steps));
    f.sp->handleEvent(mouseEvent(EventType::MouseUp, cx + dx, cy + dy));
}

// 以 first/second 的 union 计算组边界（父局部）
void groupX(Fixture& f, float& left, float& right, float& width) {
    left = std::min(f.first->getRect().left, f.second->getRect().left);
    right = std::max(f.first->getRect().left + f.first->getRect().width,
                     f.second->getRect().left + f.second->getRect().width);
    width = right - left;
}
void groupY(Fixture& f, float& top, float& bottom, float& height) {
    top = std::min(f.first->getRect().top, f.second->getRect().top);
    bottom = std::max(f.first->getRect().top + f.first->getRect().height,
                      f.second->getRect().top + f.second->getRect().height);
    height = bottom - top;
}

void runChecks() {
    // T1 orientation enum ↔ bool 语义（vertical = 竖条 = horizontal:true）
    {
        auto f = makeFixture(true, 600, 400, 0, 0, 6);
        Control* sp = static_cast<Control*>(f.sp.get());
        char buf[32] = {0};
        CHECK(UICornerstone_SetEnum(g_uiInstance, sp, "orientation", "vertical") == 1, "T1 set vertical");
        CHECK(UICornerstone_GetEnum(g_uiInstance, sp, "orientation", buf, (int)sizeof(buf)) == 1 &&
              string(buf) == "vertical", "T1b get vertical");
        int hb = -1;
        CHECK(UICornerstone_GetBool(g_uiInstance, sp, "horizontal", &hb) == 1 && hb == 1,
              "T1c horizontal true == vertical");
    }

    // T2 vertical linked：SetRect y/height 立即生效并统一跨轴
    {
        auto f = makeFixture(true, 600, 400, 0, 0, 6);
        f.sp->setRect(SRect(f.sp->getRect().left, 10, 6, 300));
        CHECK(approx(f.sp->getRect().top, 10.0f), "T2 GetRect y immediate");
        CHECK(approx(f.first->getRect().top, 10.0f) && approx(f.first->getRect().height, 300.0f),
              "T2b first cross-axis synced");
        CHECK(approx(f.second->getRect().top, 10.0f) && approx(f.second->getRect().height, 300.0f),
              "T2c second cross-axis synced");
        CHECK(f.second->getRect().left >= f.first->getRect().left + f.first->getRect().width - 0.5f,
              "T2d second on the right");
    }

    // T3 horizontal linked：SetRect x/width 立即生效并统一跨轴
    {
        auto f = makeFixture(true, 600, 400, 0, 0, 6);
        Control* sp = static_cast<Control*>(f.sp.get());
        int hb = -1;
        CHECK(UICornerstone_SetEnum(g_uiInstance, sp, "orientation", "horizontal") == 1, "T3 set horizontal");
        CHECK(UICornerstone_GetBool(g_uiInstance, sp, "horizontal", &hb) == 1 && hb == 0,
              "T3b horizontal false");
        f.sp->setRect(SRect(20, f.sp->getRect().top, 300, 6));
        CHECK(approx(f.sp->getRect().left, 20.0f), "T3c GetRect x immediate");
        CHECK(approx(f.first->getRect().left, 20.0f) && approx(f.first->getRect().width, 300.0f),
              "T3d first cross-axis synced");
        CHECK(approx(f.second->getRect().left, 20.0f) && approx(f.second->getRect().width, 300.0f),
              "T3e second cross-axis synced");
        CHECK(f.second->getRect().top >= f.first->getRect().top + f.first->getRect().height - 0.5f,
              "T3f second below");
    }

    // T4 union：竖→横保组宽、横→竖保组高；命中 axis 厚度与 union 长度
    {
        auto f = makeFixture(true, 1280, 400, 80, 0, 6, 638.0f / 1194.0f);
        float gL, gR, gW;
        groupX(f, gL, gR, gW);
        CHECK(approx(gL, 80.0f) && approx(gR, 1280.0f) && approx(gW, 1200.0f),
              "T4 setup vertical group 80..1280/1200");

        CHECK(UICornerstone_SetEnum(g_uiInstance, static_cast<Control*>(f.sp.get()), "orientation", "horizontal") == 1,
              "T4 set horizontal");
        CHECK(approx(f.sp->getRect().left, gL) && approx(f.sp->getRect().width, gW) &&
              approx(f.sp->getRect().height, f.sp->getThickness()),
              "T4b horizontal axis/union");
        CHECK(approx(f.first->getRect().left, gL) && approx(f.first->getRect().width, gW) &&
              approx(f.second->getRect().left, gL) && approx(f.second->getRect().width, gW),
              "T4c first/second cross-axis union");
        CHECK(f.sp->isContainsPoint(f.sp->getRect().left + gW * 0.5f,
                                    f.sp->getRect().top + f.sp->getThickness() * 0.5f),
              "T4d hit center");
        CHECK(!f.sp->isContainsPoint(f.sp->getRect().left + gW * 0.5f,
                                     f.sp->getRect().top - 1.0f),
              "T4e miss axis outside");
        CHECK(!f.sp->isContainsPoint(f.sp->getRect().left - 1.0f,
                                     f.sp->getRect().top + f.sp->getThickness() * 0.5f),
              "T4f miss union outside");

        // 宿主 SetRect 仍可覆盖跨轴
        f.sp->setRect(SRect(20, f.sp->getRect().top, 300, f.sp->getThickness()));
        CHECK(approx(f.first->getRect().left, 20.0f) && approx(f.first->getRect().width, 300.0f),
              "T4g host SetRect overrides cross-axis");

        float gT, gB, gH;
        groupY(f, gT, gB, gH);
        CHECK(UICornerstone_SetEnum(g_uiInstance, static_cast<Control*>(f.sp.get()), "orientation", "vertical") == 1,
              "T4h set vertical");
        CHECK(approx(f.sp->getRect().top, gT) && approx(f.sp->getRect().height, gH) &&
              approx(f.sp->getRect().width, f.sp->getThickness()),
              "T4i vertical axis/union");
        CHECK(approx(f.first->getRect().top, gT) && approx(f.first->getRect().height, gH) &&
              approx(f.second->getRect().top, gT) && approx(f.second->getRect().height, gH),
              "T4j first/second cross-axis union");
    }

    // T4c changed=false 保留自定义 thickness
    {
        auto f = makeFixture(true, 600, 400, 0, 0, 6);
        f.sp->setThickness(9);
        CHECK(UICornerstone_SetEnum(g_uiInstance, static_cast<Control*>(f.sp.get()), "orientation", "vertical") == 1,
              "T4c same orientation");
        CHECK(approx(f.sp->getThickness(), 9.0f), "T4c thickness kept 9");
    }

    // T4d changed=true 保留显式 thickness，axis 尺寸=9
    {
        auto f = makeFixture(true, 600, 400, 0, 0, 6);
        f.sp->setThickness(9);
        CHECK(UICornerstone_SetEnum(g_uiInstance, static_cast<Control*>(f.sp.get()), "orientation", "horizontal") == 1,
              "T4d switch with explicit thickness");
        CHECK(approx(f.sp->getThickness(), 9.0f), "T4d thickness kept 9");
        CHECK(approx(f.sp->getRect().height, 9.0f), "T4d axis height 9");
    }

    // T4e 链接为空 + 同帧 SetEnum → SetPtr：pending 后 union
    {
        auto f = makeFixture(true, 1280, 400, 80, 0, 6, 0.5f, 20.0f, 20.0f,
                             0.0f, 0.0f, 1.0f, 1.0f, false);
        f.first->setRect(SRect(80, 0, 638, 400));
        f.second->setRect(SRect(724, 0, 556, 400));
        CHECK(UICornerstone_SetEnum(g_uiInstance, static_cast<Control*>(f.sp.get()), "orientation", "horizontal") == 1,
              "T4e set horizontal with empty links");
        CHECK(f.sp->getFirstControl() == nullptr && f.sp->getSecondControl() == nullptr,
              "T4e links still empty");
        CHECK(UICornerstone_SetPtr(g_uiInstance, static_cast<Control*>(f.sp.get()), "first-linked",
                                   static_cast<Control*>(f.first.get())) == 1,
              "T4e attach first");
        CHECK(UICornerstone_SetPtr(g_uiInstance, static_cast<Control*>(f.sp.get()), "second-linked",
                                   static_cast<Control*>(f.second.get())) == 1,
              "T4e attach second");
        CHECK(approx(f.sp->getRect().left, 80.0f) && approx(f.sp->getRect().width, 1200.0f) &&
              approx(f.sp->getRect().height, 6.0f),
              "T4e union after attach");
        CHECK(approx(f.first->getRect().left, 80.0f) && approx(f.first->getRect().width, 1200.0f) &&
              approx(f.second->getRect().left, 80.0f) && approx(f.second->getRect().width, 1200.0f),
              "T4f first/second union cross-axis");
    }

    // T4g 链接先于 parent 挂载：挂父后 setParent 补 consume pending
    {
        auto root = make_shared<Panel>(nullptr, SRect(0, 0, 1280, 400));
        BENCH->addControl(root); root->create();
        auto first = make_shared<Panel>(nullptr, SRect(80, 0, 638, 400));
        auto second = make_shared<Panel>(nullptr, SRect(724, 0, 556, 400));
        root->addControl(first); first->create();
        root->addControl(second); second->create();
        auto sp = make_shared<Splitter>(nullptr, SRect(718, 0, 6, 400));
        sp->setThickness(6);
        sp->setOrientation(false);          // 无链接：pending
        sp->setFirstControl(first);
        sp->setSecondControl(second);       // 无 parent：consume 不成立，pending 保留
        CHECK(near(sp->getRect().width, 6.0f), "T4g pending before parent");
        root->addControl(sp); sp->create();  // setParent 后补 union
        CHECK(near(sp->getRect().left, 80.0f) && near(sp->getRect().width, 1200.0f) &&
              near(sp->getRect().height, 6.0f),
              "T4g union after parent attach");
    }

    // T5 比例只改轴尺寸，跨轴保持
    {
        auto f = makeFixture(true, 600, 400, 0, 0, 6);
        float top = f.second->getRect().top, height = f.second->getRect().height;
        f.sp->setSplitRatio(0.7f);
        CHECK(approx(f.second->getRect().top, top) && approx(f.second->getRect().height, height),
              "T5 ratio keeps cross-axis");
    }

    // T6 清空 linked 后 setRect 只更新自身
    {
        auto f = makeFixture(true, 600, 400, 0, 0, 6);
        UICornerstone_SetPtr(g_uiInstance, static_cast<Control*>(f.sp.get()), "first-linked", nullptr);
        UICornerstone_SetPtr(g_uiInstance, static_cast<Control*>(f.sp.get()), "second-linked", nullptr);
        f.sp->setRect(SRect(30, 40, 5, 50));
        CHECK(approx(f.sp->getRect().left, 30.0f) && approx(f.sp->getRect().top, 40.0f) &&
              approx(f.sp->getRect().width, 5.0f) && approx(f.sp->getRect().height, 50.0f),
              "T6 no linked setRect");
    }

    // T9 竖条非零偏移
    {
        auto f = makeFixture(true, 1280, 400, 80, 0, 6);
        CHECK(approx(f.first->getRect().left, 80.0f) && approx(f.first->getRect().width, 597.0f),
              "T9 first 597 from x=80");
        CHECK(approx(f.second->getRect().left, 683.0f) && approx(f.second->getRect().width, 597.0f) &&
              approx(f.second->getRect().left + f.second->getRect().width, 1280.0f),
              "T9 second right=1280");
    }

    // T10 横条非零偏移
    {
        auto f = makeFixture(false, 800, 800, 0, 60, 6);
        CHECK(approx(f.first->getRect().top, 60.0f) && approx(f.first->getRect().height, 367.0f),
              "T10 first 367 from y=60");
        CHECK(approx(f.second->getRect().top, 433.0f) && approx(f.second->getRect().height, 367.0f) &&
              approx(f.second->getRect().top + f.second->getRect().height, 800.0f),
              "T10 second bottom=800");
    }

    // T11 父容器非零偏移：局部边界与绘制边界
    {
        auto f = makeFixture(true, 1280, 800, 40, 20, 6, 0.5f, 20.0f, 20.0f, 80, 60);
        const float localRight = f.second->getRect().left + f.second->getRect().width;
        const SRect pd = f.root->getDrawRect();
        const SRect sd = f.second->getDrawRect();
        CHECK(approx(localRight, 1280.0f) &&
              approx(sd.left + sd.width, pd.left + pd.width),
              "T11 vertical parent offset containment");
    }
    {
        auto f = makeFixture(false, 800, 800, 40, 20, 6, 0.5f, 20.0f, 20.0f, 80, 60);
        const float localBottom = f.second->getRect().top + f.second->getRect().height;
        const SRect pd = f.root->getDrawRect();
        const SRect sd = f.second->getDrawRect();
        CHECK(approx(localBottom, 800.0f) &&
              approx(sd.top + sd.height, pd.top + pd.height),
              "T11b horizontal parent offset containment");
    }

    // T12 父 scale=2 + 真实拖拽
    {
        auto f = makeFixture(true, 640, 400, 40, 0, 6, 0.5f, 20.0f, 20.0f,
                             0.0f, 0.0f, 2.0f, 1.0f);
        const float before = f.sp->getRect().left;
        dragBy(f, 100.0f, 0.0f);
        CHECK(approx(f.sp->getRect().left, before + 50.0f), "T12 2x parent: +100 screen -> +50 local");
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 640.0f),
              "T12 second right=640 local");
        const SRect pd = f.root->getDrawRect();
        const SRect sd = f.second->getDrawRect();
        CHECK(approx(sd.left + sd.width, pd.left + pd.width), "T12b draw right=parent draw right");
    }

    // T12b Splitter 自身 scale=2：位置 +100，宽度 2×
    {
        auto f = makeFixture(true, 1280, 400, 80, 0, 6, 0.5f, 20.0f, 20.0f,
                             0.0f, 0.0f, 1.0f, 2.0f);
        const float localBefore = f.sp->getRect().left;
        const SRect drawBefore = f.sp->getDrawRect();
        dragBy(f, 100.0f, 0.0f);
        CHECK(approx(f.sp->getRect().left, localBefore + 100.0f), "T12c own scale: local +100");
        CHECK(approx(f.sp->getDrawRect().left, drawBefore.left + 100.0f), "T12d draw left +100 (not +200)");
        CHECK(approx(f.sp->getDrawRect().width, f.sp->getRect().width * 2.0f),
              "T12e draw width 2x");
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 1280.0f),
              "T12f second right=parent width");
    }

    // T13 min 总和超跨度
    {
        auto f = makeFixture(true, 200, 400, 0, 0, 6, 0.5f, 120.0f, 120.0f);
        CHECK(approx(f.first->getRect().width, 120.0f) &&
              approx(f.second->getRect().width, 74.0f) &&
              approx(f.second->getRect().left + f.second->getRect().width, 200.0f),
              "T13 min clamp 120/74 right=200");
    }
    {
        auto f = makeFixture(true, 50, 400, 0, 0, 6, 0.5f, 120.0f, 120.0f);
        CHECK(approx(f.first->getRect().width, 44.0f) &&
              approx(f.second->getRect().width, 0.0f) &&
              approx(f.second->getRect().left + f.second->getRect().width, 50.0f),
              "T13b min clamp 44/0 right=50");
    }

    // T13c span=0：ratio 保持请求值
    {
        auto f = makeFixture(true, 6, 400, 0, 0, 6, 0.75f);
        CHECK(approx(f.first->getRect().width, 0.0f) &&
              approx(f.second->getRect().width, 0.0f),
              "T13c span=0 sizes 0");
        CHECK(approx(f.sp->getSplitRatio(), 0.75f), "T13d span=0 keeps request ratio 0.75");
    }

    // T13e origin 越界：clamp 到 parentSize-thickness
    {
        auto f = makeFixture(true, 200, 400, 250, 0, 6, 0.5f);
        CHECK(approx(f.first->getRect().left, 194.0f) &&
              approx(f.first->getRect().width, 0.0f) &&
              approx(f.second->getRect().left, 200.0f) &&
              approx(f.second->getRect().width, 0.0f) &&
              approx(f.second->getRect().left + f.second->getRect().width, 200.0f),
              "T13e origin clamp 194 / second right 200");
    }

    // T14a 真实鼠标拖拽（CR20261208001）：每次实际 ratio 变化即 moved；释放同值不重复
    {
        auto f = makeFixture(true, 1280, 400, 80, 0, 6);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        const float left0 = f.sp->getRect().left;
        const float span = 1280.0f - 80.0f - 6.0f;
        SRect d = f.sp->getDrawRect();
        const float cx = d.left + d.width * 0.5f;
        const float cy = d.top + d.height * 0.5f;

        f.sp->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        f.sp->handleEvent(mouseEvent(EventType::MouseMove, cx + 25.0f, cy));
        CHECK(approx(f.sp->getRect().left, left0 + 25.0f), "T14a move 25 geometry");
        CHECK(approx(f.sp->getSplitRatio(), f.first->getRect().width / span),
              "T14b move 25 ratio actual");
        CHECK(moved == 1, "T14c move 25 moved once");
        f.sp->handleEvent(mouseEvent(EventType::MouseMove, cx + 50.0f, cy));
        CHECK(approx(f.sp->getRect().left, left0 + 50.0f), "T14d move 50 geometry");
        CHECK(approx(f.sp->getSplitRatio(), f.first->getRect().width / span),
              "T14e move 50 ratio actual");
        CHECK(moved == 2, "T14f move 50 moved twice");
        f.sp->handleEvent(mouseEvent(EventType::MouseUp, cx + 50.0f, cy));
        CHECK(approx(f.sp->getSplitRatio(), f.first->getRect().width / span),
              "T14g release ratio actual");
        CHECK(moved == 2, "T14h release no duplicate");
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 1280.0f),
              "T14i release second right=1280");

        // T14b 键盘：每次按键 ratio 立即更新，moved 递增
        const int beforeKey = moved;
        keyDown(*f.sp, KeyCode::Right);
        CHECK(approx(f.sp->getSplitRatio(), f.first->getRect().width / span),
              "T14j key Right ratio actual");
        CHECK(moved == beforeKey + 1, "T14k key Right moved+1");
        keyDown(*f.sp, KeyCode::Left);
        CHECK(approx(f.sp->getSplitRatio(), f.first->getRect().width / span),
              "T14l key Left ratio actual");
        CHECK(moved == beforeKey + 2, "T14m key Left moved+1");
        keyDown(*f.sp, KeyCode::Right, KeyMod::Shift);
        CHECK(approx(f.sp->getSplitRatio(), f.first->getRect().width / span),
              "T14n key Shift+Right ratio actual");
        CHECK(moved == beforeKey + 3, "T14o key Shift+Right moved+1");
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 1280.0f),
              "T14p keyboard second right=1280");
    }

    printf("== CR20261203008 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class LinkedOrientApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_splitter_linked_orientation"); return true; }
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
    return TestRunMain<LinkedOrientApp>(argc, argv);
}
