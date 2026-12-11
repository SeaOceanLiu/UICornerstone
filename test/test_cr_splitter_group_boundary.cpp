// CR20261205001：Splitter linked 组边界 + LayoutLayoutMode + anchor 扩展
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

#include "Bench.h"
#include "LayoutEngine.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "PropertyNames.h"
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

struct Fx {
    shared_ptr<Panel> root, first, second;
    shared_ptr<Splitter> sp;
};

Fx makeAbsolute(float pw, float ph, SRect fr, SRect sr,
                bool vertical = true, float thickness = 6.0f,
                float ratio = 0.5f, bool link = true) {
    Fx f;
    f.root = make_shared<Panel>(nullptr, SRect(0, 0, pw, ph));
    BENCH->addControl(f.root); f.root->create();
    f.first = make_shared<Panel>(nullptr, fr);
    f.second = make_shared<Panel>(nullptr, sr);
    f.sp = make_shared<Splitter>(nullptr,
        vertical ? SRect(fr.left + fr.width, fr.top, thickness, fr.height)
                 : SRect(fr.left, fr.top + fr.height, fr.width, thickness));
    f.root->addControl(f.first); f.first->create();
    f.root->addControl(f.second); f.second->create();
    f.root->addControl(f.sp); f.sp->create();
    f.sp->setThickness(thickness);
    if (!vertical) f.sp->setOrientation(false);
    f.sp->setMinSize(20, 20);
    if (link) {
        f.sp->setLinkedControls(f.first, f.second);
        if (!approx(ratio, 0.5f)) f.sp->setSplitRatio(ratio);
    }
    return f;
}

AnchorInfo anchorInfo(const char* anchor, float l = 0, float t = 0,
                      float r = 0, float b = 0, bool has = true) {
    AnchorInfo i;
    i.anchor = anchor;
    i.offset = Margin(l, t, r, b);
    i.hasAnchor = has;
    return i;
}

const char* modeOf(Fx& f) {
    static char buf[32];
    buf[0] = 0;
    UICornerstone_GetEnum(g_uiInstance, static_cast<Control*>(f.sp.get()),
                          PropertyNames::kLinkedLayoutMode, buf, (int)sizeof(buf));
    return buf;
}

bool sameRect(const SRect& a, const SRect& b) {
    return approx(a.left, b.left) && approx(a.top, b.top) &&
           approx(a.width, b.width) && approx(a.height, b.height);
}

shared_ptr<Event> mouseEvent(EventType type, float x, float y) {
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) ev->mousePos = {x, y};
    else ev->mouseButton = {x, y, MouseButton::Left};
    return ev;
}

void dragBy(Fx& f, float dx, float dy, int steps = 2) {
    SRect d = f.sp->getDrawRect();
    const float cx = d.left + d.width * 0.5f;
    const float cy = d.top + d.height * 0.5f;
    f.sp->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
    for (int i = 1; i <= steps; ++i)
        f.sp->handleEvent(mouseEvent(EventType::MouseMove, cx + dx * i / steps,
                                     cy + dy * i / steps));
    f.sp->handleEvent(mouseEvent(EventType::MouseUp, cx + dx, cy + dy));
}

void keyDown(Fx& f, KeyCode code) {
    f.sp->setFocused(true);
    auto ev = make_shared<Event>(EventType::KeyDown);
    ev->keyEvent.keycode = code;
    f.sp->handleEvent(ev);
}

void runChecks() {
    // G1/T16：absolute，second 右侧留白；ratio/drag/key 保持组边界
    {
        auto f = makeAbsolute(1280, 400, SRect(80, 0, 200, 400),
                              SRect(724, 0, 276, 400), true, 6, 0.5f);
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 1000.0f),
              "G1 initial group edge 1000");
        f.sp->setSplitRatio(0.6f);
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 1000.0f),
              "G1 ratio keeps group edge");
        dragBy(f, 30, 0);
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 1000.0f),
              "G1 drag keeps group edge");
        keyDown(f, KeyCode::Right);
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 1000.0f),
              "G1 key keeps group edge");
    }

    // G2/T17：absolute，second 下侧留白（横条）
    {
        auto f = makeAbsolute(800, 800, SRect(0, 60, 800, 200),
                              SRect(0, 433, 800, 267), false, 6, 0.5f);
        CHECK(approx(f.second->getRect().top + f.second->getRect().height, 700.0f),
              "G2 initial group bottom 700");
        f.sp->setSplitRatio(0.7f);
        CHECK(approx(f.second->getRect().top + f.second->getRect().height, 700.0f),
              "G2 ratio keeps group bottom");
    }

    // G23：外部移动 second 后，下一次操作采样新边界
    {
        auto f = makeAbsolute(1280, 400, SRect(80, 0, 200, 400),
                              SRect(724, 0, 276, 400), true, 6, 0.5f);
        f.second->setRect(SRect(724, 0, 176, 400));   // right=900
        f.sp->setSplitRatio(0.6f);
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 900.0f),
              "G23 ratio samples external 900");
        f.second->setRect(SRect(724, 0, 376, 400));   // right=1100
        keyDown(f, KeyCode::Right);
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 1100.0f),
              "G23 key samples external 1100");
    }

    // G24：groupEdge 退化/重叠/origin 越界
    {
        auto f = makeAbsolute(50, 400, SRect(0, 0, 1, 400),
                              SRect(4, 0, 1, 400), true, 6, 0.5f);
        const SRect before = f.sp->getRect();
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        f.sp->setSplitRatio(0.7f);
        dragBy(f, 20, 0);
        keyDown(f, KeyCode::Right);
        CHECK(sameRect(f.sp->getRect(), before) && moved == 0,
              "G24 groupEdge<thickness invalid no geometry/moved");

        auto f2 = makeAbsolute(200, 400, SRect(190, 0, 2, 400),
                               SRect(192, 0, 1, 400), true, 6, 0.5f);
        CHECK(approx(f2.second->getRect().left, 193.0f) &&
              approx(f2.second->getRect().width, 0.0f) &&
              approx(f2.second->getRect().left + f2.second->getRect().width, 193.0f),
              "G24 origin clamp -> second.right=groupEdge");

        auto f3 = makeAbsolute(1280, 400, SRect(80, 0, 1020, 400),
                               SRect(724, 0, 276, 400), true, 6, 0.5f);
        CHECK(approx(f3.second->getRect().left + f3.second->getRect().width, 1100.0f),
              "G24 overlap union keeps right member");
    }

    // G3/G12：anchor 父、组内无 anchor -> Manual/组边界
    {
        auto f = makeAbsolute(1000, 400, SRect(80, 0, 200, 400),
                              SRect(724, 0, 176, 400), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        f.sp->setSplitRatio(0.5f);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutManual,
              "G3 anchor no group anchors -> manual");
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 900.0f),
              "G3 group edge 900");
    }

    // G13：竖条三者 stretch-y + 同跨轴 offset -> Manual，跨轴固定
    {
        auto f = makeAbsolute(1000, 600, SRect(80, 0, 200, 600),
                              SRect(724, 0, 176, 600), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        const auto a = anchorInfo(PropertyNames::kJsonAnchorStretchY, 0, 10, 0, 20);
        f.root->setChildAnchorProps(f.first.get(), a);
        f.root->setChildAnchorProps(f.second.get(), a);
        f.root->setChildAnchorProps(f.sp.get(), a);
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        f.sp->setSplitRatio(0.5f);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutManual,
              "G13 stretch-y all -> manual");
        CHECK(approx(f.first->getRect().top, 10.0f) &&
              approx(f.first->getRect().height, 570.0f) &&
              approx(f.second->getRect().top, 10.0f) &&
              approx(f.sp->getRect().top, 10.0f),
              "G13 cross-axis anchor fixed");
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 900.0f),
              "G13 axis group edge 900");
    }

    // G14：横条三者 stretch-x + 同跨轴 offset -> Manual
    {
        auto f = makeAbsolute(800, 800, SRect(0, 60, 800, 200),
                              SRect(0, 433, 800, 267), false, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        const auto a = anchorInfo(PropertyNames::kJsonAnchorStretchX, 15, 0, 25, 0);
        f.root->setChildAnchorProps(f.first.get(), a);
        f.root->setChildAnchorProps(f.second.get(), a);
        f.root->setChildAnchorProps(f.sp.get(), a);
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        f.sp->setSplitRatio(0.5f);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutManual,
              "G14 stretch-x all -> manual");
        CHECK(approx(f.first->getRect().left, 15.0f) &&
              approx(f.first->getRect().width, 760.0f) &&
              approx(f.second->getRect().left, 15.0f),
              "G14 cross-axis anchor fixed");
        CHECK(approx(f.second->getRect().top + f.second->getRect().height, 700.0f),
              "G14 axis group edge 700");
    }

    // G4~G7/G27：Priority 下 ratio/geometry/moved 语义
    {
        const char* anchors[] = { PropertyNames::kAlignLowerTopLeft,
                                  PropertyNames::kJsonAnchorTopStretch,
                                  PropertyNames::kJsonAnchorFill,
                                  PropertyNames::kJsonAnchorStretchY };
        for (const char* an : anchors) {
            auto f = makeAbsolute(1000, 600, SRect(80, 0, 200, 400),
                                  SRect(724, 0, 176, 400), true, 6, 0.5f, false);
            f.root->setLayoutEngine(make_shared<AnchorLayout>());
            f.root->setChildAnchorProps(f.sp.get(), anchorInfo(an));
            f.root->reflowChildren();
            f.sp->setLinkedControls(f.first, f.second);
            int moved = 0;
            f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
            const SRect firstBefore = f.first->getRect();
            const SRect secondBefore = f.second->getRect();
            const SRect spBefore = f.sp->getRect();
            f.sp->setSplitRatio(0.7f);
            CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutPriority,
                  "G4-G7 mode priority");
            CHECK(sameRect(f.first->getRect(), firstBefore) &&
                  sameRect(f.second->getRect(), secondBefore) &&
                  sameRect(f.sp->getRect(), spBefore),
                  "G4-G7 priority geometry unchanged");
            CHECK(approx(f.sp->getSplitRatio(), 0.7f) && moved == 0,
                  "G27 priority ratio readback/no moved");
        }
    }

    // G15/G16/G17：单侧/offset 不一致/轴向 anchor -> Priority
    {
        auto f = makeAbsolute(1000, 600, SRect(80, 0, 200, 400),
                              SRect(724, 0, 176, 400), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        f.root->setChildAnchorProps(f.first.get(), anchorInfo(PropertyNames::kJsonAnchorStretchY));
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutPriority,
              "G15 single anchor -> priority");

        auto f2 = makeAbsolute(1000, 600, SRect(80, 0, 200, 400),
                               SRect(724, 0, 176, 400), true, 6, 0.5f, false);
        f2.root->setLayoutEngine(make_shared<AnchorLayout>());
        f2.root->setChildAnchorProps(f2.first.get(), anchorInfo(PropertyNames::kJsonAnchorStretchY, 0, 10, 0, 20));
        f2.root->setChildAnchorProps(f2.second.get(), anchorInfo(PropertyNames::kJsonAnchorStretchY, 0, 20, 0, 10));
        f2.root->setChildAnchorProps(f2.sp.get(), anchorInfo(PropertyNames::kJsonAnchorStretchY, 0, 10, 0, 20));
        f2.root->reflowChildren();
        f2.sp->setLinkedControls(f2.first, f2.second);
        CHECK(string(modeOf(f2)) == PropertyNames::kLinkedLayoutPriority,
              "G16 offset mismatch -> priority");

        auto f3 = makeAbsolute(1000, 600, SRect(80, 0, 200, 400),
                               SRect(724, 0, 176, 400), true, 6, 0.5f, false);
        f3.root->setLayoutEngine(make_shared<AnchorLayout>());
        const auto wx = anchorInfo(PropertyNames::kJsonAnchorStretchX);
        f3.root->setChildAnchorProps(f3.first.get(), wx);
        f3.root->setChildAnchorProps(f3.second.get(), wx);
        f3.root->setChildAnchorProps(f3.sp.get(), wx);
        f3.root->reflowChildren();
        f3.sp->setLinkedControls(f3.first, f3.second);
        CHECK(string(modeOf(f3)) == PropertyNames::kLinkedLayoutPriority,
              "G17 wrong-axis anchor -> priority");
    }

    // G18/G26：anchor 方向切换 priority/manual 双向
    {
        auto f = makeAbsolute(1000, 600, SRect(80, 0, 200, 600),
                              SRect(724, 0, 176, 600), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        const auto a = anchorInfo(PropertyNames::kJsonAnchorStretchY, 0, 10, 0, 20);
        f.root->setChildAnchorProps(f.first.get(), a);
        f.root->setChildAnchorProps(f.second.get(), a);
        f.root->setChildAnchorProps(f.sp.get(), a);
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutManual,
              "G18 initial vertical manual");
        f.sp->setOrientation(false);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutPriority,
              "G18 horizontal -> priority");
        f.sp->setOrientation(true);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutManual,
              "G26 back vertical -> manual");
        f.sp->setSplitRatio(0.6f);
        CHECK(approx(f.second->getRect().left + f.second->getRect().width, 900.0f),
              "G26 manual apply after return");
    }

    // G25：仅 offset 不算 anchor -> Manual
    {
        auto f = makeAbsolute(1000, 400, SRect(80, 0, 200, 400),
                              SRect(724, 0, 176, 400), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        AnchorInfo off; off.offset = Margin(10, 10, 10, 10); off.hasAnchor = false;
        f.root->setChildAnchorProps(f.first.get(), off);
        f.root->setChildAnchorProps(f.second.get(), off);
        f.root->setChildAnchorProps(f.sp.get(), off);
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutManual,
              "G25 offset-only -> manual");
    }

    // G10：无 anchor 方向切换，cross-axis 用正确轴
    {
        auto f = makeAbsolute(1000, 600, SRect(80, 0, 200, 500),
                              SRect(724, 0, 176, 500), true, 6, 0.5f);
        f.sp->setOrientation(false);
        CHECK(approx(f.sp->getRect().width, 820.0f) &&
              approx(f.second->getRect().left, 80.0f) &&
              approx(f.second->getRect().left + f.second->getRect().width, 900.0f),
              "G10 V->H cross-axis X union");
        CHECK(approx(f.second->getRect().top + f.second->getRect().height, 500.0f),
              "G10 V->H axis group bottom");
    }

    // G8：h-flow -> FlowEngine，ratio 只读回
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 500, 400), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<HFlowLayout>());
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        f.sp->setSplitRatio(0.7f);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutFlow,
              "G8 h-flow -> flow");
        CHECK(approx(f.sp->getSplitRatio(), 0.7f) && moved == 0,
              "G8 flow ratio readback/no moved");
    }

    // G9：grid -> LayoutPriority，linked 几何不变
    {
        Fx f;
        f.root = make_shared<Panel>(nullptr, SRect(0, 0, 800, 600));
        auto grid = make_shared<GridLayout>(0.0f, Margin(0, 0, 0, 0));
        grid->setColumns({GridSize{GridSize::Fixed, 400.0f}, GridSize{GridSize::Fixed, 400.0f}});
        grid->setRows({GridSize{GridSize::Fixed, 300.0f}, GridSize{GridSize::Fixed, 300.0f}});
        f.root->setLayoutEngine(grid);
        BENCH->addControl(f.root); f.root->create();
        f.first = make_shared<Panel>(nullptr, SRect(0, 0, 400, 300));
        f.second = make_shared<Panel>(nullptr, SRect(400, 0, 400, 300));
        f.sp = make_shared<Splitter>(nullptr, SRect(400, 0, 6, 300));
        f.root->addControl(f.first); f.first->create();
        f.root->addControl(f.second); f.second->create();
        f.root->addControl(f.sp); f.sp->create();
        f.root->setChildGridProps(f.first.get(), GridItemProps{0, 0, 1, 1});
        f.root->setChildGridProps(f.second.get(), GridItemProps{0, 1, 1, 1});
        f.root->setChildGridProps(f.sp.get(), GridItemProps{0, 0, 1, 1});
        f.sp->setThickness(6);
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        const SRect firstBefore = f.first->getRect();
        const SRect secondBefore = f.second->getRect();
        f.sp->setSplitRatio(0.7f);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutPriority,
              "G9 grid -> priority");
        CHECK(sameRect(f.first->getRect(), firstBefore) &&
              sameRect(f.second->getRect(), secondBefore) && moved == 0,
              "G9 grid ratio no geometry/moved");
    }

    // H1~H3：无 linked 手柄模式 setSplitRatio moved
    {
        auto f = makeAbsolute(600, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 200, 400), true, 6, 0.5f, false);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        const SRect before = f.sp->getRect();
        f.sp->setSplitRatio(0.58f);
        CHECK(approx(f.sp->getSplitRatio(), 0.58f) && moved == 1 &&
              sameRect(f.sp->getRect(), before),
              "H1 handle ratio moved once/no geometry");
        f.sp->setSplitRatio(0.58f);
        CHECK(moved == 1, "H2 handle same ratio no moved");
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutManual,
              "H3 handle mode manual");
    }

    // H1b：单侧 linked 半链接不 apply/不 moved
    {
        auto f = makeAbsolute(600, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 200, 400), true, 6, 0.5f, false);
        f.sp->setFirstControl(f.first);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        const SRect before = f.sp->getRect();
        f.sp->setSplitRatio(0.6f);
        CHECK(moved == 0 && sameRect(f.sp->getRect(), before) &&
              approx(f.sp->getSplitRatio(), 0.6f),
              "H1b half-link ratio readback/no moved/no geometry");
    }

    // H6：无 linked Flow/Priority 仍不 moved/不改几何
    {
        auto f = makeAbsolute(600, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 200, 400), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<HFlowLayout>());
        f.root->reflowChildren();
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        const SRect before = f.sp->getRect();
        f.sp->setSplitRatio(0.7f);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutFlow &&
              moved == 0 && sameRect(f.sp->getRect(), before),
              "H6 no-link flow no moved/no geometry");
    }
    {
        auto f = makeAbsolute(600, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 200, 400), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        f.root->setChildAnchorProps(f.sp.get(), anchorInfo(PropertyNames::kAlignLowerTopLeft));
        f.root->reflowChildren();
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        const SRect before = f.sp->getRect();
        f.sp->setSplitRatio(0.7f);
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutPriority &&
              moved == 0 && sameRect(f.sp->getRect(), before),
              "H6b no-link priority no moved/no geometry");
    }

    // H7/H7b：无效 groupEdge + orientation 不改 rect；恢复后下一次 apply 归一
    {
        auto f = makeAbsolute(50, 200, SRect(0, 0, 4, 1),
                              SRect(4, 0, 1, 1), true, 6, 0.5f);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        const SRect firstBefore = f.first->getRect();
        const SRect secondBefore = f.second->getRect();
        const SRect spBefore = f.sp->getRect();
        f.sp->setOrientation(false);
        CHECK(!f.sp->isHorizontal() &&
              sameRect(f.first->getRect(), firstBefore) &&
              sameRect(f.second->getRect(), secondBefore) &&
              sameRect(f.sp->getRect(), spBefore) && moved == 0,
              "H7 invalid groupEdge orientation keeps rects");

        f.first->setRect(SRect(0, 0, 4, 100));
        f.second->setRect(SRect(4, 0, 1, 100));
        f.sp->setSplitRatio(0.6f);
        CHECK(approx(f.second->getRect().top + f.second->getRect().height, 100.0f) &&
              approx(f.sp->getRect().height, 6.0f),
              "H7b valid recovery re-unions cross-axis");
    }

    // H8：SetEnum 链接未齐 pending；attach 后无效 groupEdge 清 pending、不改几何；恢复后 apply 归一
    {
        auto f = makeAbsolute(50, 200, SRect(0, 0, 4, 1),
                              SRect(4, 0, 1, 1), true, 6, 0.5f, false);
        f.sp->setOrientation(false);   // 链接未齐：pending
        const SRect firstBefore = f.first->getRect();
        const SRect secondBefore = f.second->getRect();
        const SRect spBefore = f.sp->getRect();
        f.sp->setLinkedControls(f.first, f.second);  // 同父但 groupEdge 无效
        CHECK(sameRect(f.first->getRect(), firstBefore) &&
              sameRect(f.second->getRect(), secondBefore) &&
              sameRect(f.sp->getRect(), spBefore),
              "H8 invalid pending attach no geometry");
        f.first->setRect(SRect(0, 0, 4, 100));
        f.second->setRect(SRect(4, 0, 1, 100));
        f.sp->setSplitRatio(0.6f);
        CHECK(approx(f.second->getRect().top + f.second->getRect().height, 100.0f) &&
              approx(f.sp->getRect().height, 6.0f),
              "H8 recovery after valid groupEdge");
    }

    // F1/F2：Manual linked 与 Handle 拖拽频率一致（4 次 Move → 4 次 moved，松开不重复）
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        dragBy(f, 120.0f, 0.0f, 4);
        CHECK(moved == 4, "F1 Manual linked 4 moves -> 4 moved/no release dup");
    }
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f, false);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        dragBy(f, 120.0f, 0.0f, 4);
        CHECK(moved == 4, "F2 Handle 4 moves -> 4 moved/no release dup");
    }

    // F3：FlowEngine 同轨迹 4 次变化 -> 4 次 moved
    {
        Fx f;
        f.root = make_shared<Panel>(nullptr, SRect(0, 0, 1000, 400));
        f.root->setLayoutEngine(make_shared<HFlowLayout>());
        BENCH->addControl(f.root); f.root->create();
        auto left = make_shared<Panel>(nullptr, SRect(0, 0, 300, 400));
        auto right = make_shared<Panel>(nullptr, SRect(306, 0, 694, 400));
        f.sp = make_shared<Splitter>(nullptr, SRect(300, 0, 6, 400));
        f.root->addControl(left); left->create();
        f.root->addControl(f.sp); f.sp->create();
        f.root->addControl(right); right->create();
        f.sp->setThickness(6);
        f.root->setChildFlowProps(left.get(), FlowItemProps{0.0f});
        f.root->setChildFlowProps(right.get(), FlowItemProps{1.0f});
        f.root->reflowChildren();
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        dragBy(f, 120.0f, 0.0f, 4);
        CHECK(moved == 4, "F3 Flow 4 moves -> 4 moved/no release dup");
    }

    // F4：Priority 同轨迹 0 次
    {
        auto f = makeAbsolute(1000, 600, SRect(80, 0, 200, 400),
                              SRect(724, 0, 176, 400), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        f.root->setChildAnchorProps(f.sp.get(), anchorInfo(PropertyNames::kAlignLowerTopLeft));
        f.root->reflowChildren();
        f.sp->setLinkedControls(f.first, f.second);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        dragBy(f, 120.0f, 0.0f, 4);
        CHECK(moved == 0, "F4 Priority drag moves=0");
    }

    // F5：Manual 同值/未移动不触发
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        SRect d = f.sp->getDrawRect();
        f.sp->handleEvent(mouseEvent(EventType::MouseDown, d.left + 3, d.top + 100));
        f.sp->handleEvent(mouseEvent(EventType::MouseUp, d.left + 3, d.top + 100));
        CHECK(moved == 0, "F5 no move no moved");
    }

    // F6：外部修改 first rect，使 endDrag candidate 与最后 Move 不同
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        SRect d = f.sp->getDrawRect();
        const float cx = d.left + d.width * 0.5f, cy = d.top + d.height * 0.5f;
        f.sp->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        f.sp->handleEvent(mouseEvent(EventType::MouseMove, cx + 40, cy));
        CHECK(moved == 1, "F6 move emits once");
        SRect fr = f.first->getRect();
        f.first->setRect(SRect(fr.left, fr.top, fr.width + 10, fr.height));
        f.sp->handleEvent(mouseEvent(EventType::MouseUp, cx + 40, cy));
        CHECK(moved == 2, "F6 external first rect release补发一次");
    }

    // F7/F8：程序化 setter 语义
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        f.sp->setSplitRatio(0.6f);
        CHECK(moved == 1, "F7 setter Manual linked moved once");
        f.sp->setSplitRatio(0.6f);
        CHECK(moved == 1, "F7 setter same ratio no moved");
    }
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f, false);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        f.sp->setSplitRatio(0.6f);
        CHECK(moved == 1, "F7 handle setter moved once");
    }
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f, false);
        f.root->setLayoutEngine(make_shared<AnchorLayout>());
        f.root->setChildAnchorProps(f.sp.get(), anchorInfo(PropertyNames::kAlignLowerTopLeft));
        f.root->reflowChildren();
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        f.sp->setSplitRatio(0.6f);
        CHECK(moved == 0 && approx(f.sp->getSplitRatio(), 0.6f),
              "F8 priority setter readback/no moved");
    }

    // F11：半链接鼠标入口/setter 不 moved/不改几何
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f, false);
        f.sp->setFirstControl(f.first);
        int moved = 0;
        f.sp->setOnSplitterMoved([&moved](shared_ptr<Splitter>, float) { ++moved; });
        const SRect before = f.sp->getRect();
        SRect d = f.sp->getDrawRect();
        f.sp->handleEvent(mouseEvent(EventType::MouseDown, d.left + 3, d.top + 100));
        f.sp->handleEvent(mouseEvent(EventType::MouseMove, d.left + 43, d.top + 100));
        f.sp->handleEvent(mouseEvent(EventType::MouseUp, d.left + 43, d.top + 100));
        CHECK(moved == 0 && sameRect(f.sp->getRect(), before),
              "F11a half-link entry no moved/no geometry");
        f.sp->setSplitRatio(0.6f);
        CHECK(moved == 0 && approx(f.sp->getSplitRatio(), 0.6f),
              "F11b half-link setter readback/no moved");
    }

    // F12：拖拽回调内 setSplitRatio 重入，baseline 同步且不死循环
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 794, 400), true, 6, 0.5f);
        int moved = 0;
        bool once = false;
        Splitter* sp = f.sp.get();
        f.sp->setOnSplitterMoved([&moved, &once, sp](shared_ptr<Splitter>, float) {
            ++moved;
            if (!once) { once = true; sp->setSplitRatio(0.7f); }
        });
        SRect d = f.sp->getDrawRect();
        const float cx = d.left + d.width * 0.5f, cy = d.top + d.height * 0.5f;
        f.sp->handleEvent(mouseEvent(EventType::MouseDown, cx, cy));
        f.sp->handleEvent(mouseEvent(EventType::MouseMove, cx + 40, cy));
        f.sp->handleEvent(mouseEvent(EventType::MouseUp, cx + 40, cy));
        const float span = 1000.0f - 0.0f - 6.0f;
        CHECK(moved >= 2 && approx(f.sp->getSplitRatio(),
              f.first->getRect().width / span),
              "F12 setter reentry baseline/current consistent");
    }

    // G28：只读属性 SetEnum 返回 0
    {
        auto f = makeAbsolute(1000, 400, SRect(0, 0, 200, 400),
                              SRect(206, 0, 500, 400), true, 6, 0.5f);
        CHECK(UICornerstone_SetEnum(g_uiInstance, static_cast<Control*>(f.sp.get()),
                                    PropertyNames::kLinkedLayoutMode, "priority") == 0,
              "G28 linked-layout-mode read-only");
        CHECK(string(modeOf(f)) == PropertyNames::kLinkedLayoutManual,
              "G28 manual readback");
    }

    printf("== CR20261205001 checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class GroupBoundaryApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_splitter_group_boundary"); return true; }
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
    return TestRunMain<GroupBoundaryApp>(argc, argv);
}
