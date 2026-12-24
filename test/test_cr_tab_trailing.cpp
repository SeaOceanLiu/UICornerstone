// CR20261223001：TabControl 尾部槽 trailingControl + 页签溢出滚动
// 覆盖：JSON trailingControl、几何/缩放、槽交互/legacy、生命周期、
//       溢出滚动条（四方向/拖动/轨道翻页/滚轮/ensure-visible/裁剪）、C ABI、像素探针。
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "Button.h"
#include "CheckBox.h"
#include "Label.h"
#include "LayoutParser.h"
#include "Panel.h"
#include "PropertyNames.h"
#include "Shape.h"
#include "TabControl.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool feq(float a, float b, float eps = 0.05f) { return std::fabs(a - b) <= eps; }

shared_ptr<Event> mouseEv(EventType type, float x, float y, MouseButton btn = MouseButton::Left) {
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) ev->mousePos = {x, y};
    else ev->mouseButton = {x, y, btn};
    return ev;
}
shared_ptr<Event> wheelEv(float x, float y, float sy, float sx = 0.0f) {
    auto ev = make_shared<Event>(EventType::MouseWheel);
    ev->mouseWheel = {x, y, sx, sy};
    return ev;
}
void clickCtl(Control* c, float x, float y) {
    auto d = mouseEv(EventType::MouseDown, x, y);
    auto u = mouseEv(EventType::MouseUp, x, y);
    c->handleEvent(d);
    c->handleEvent(u);
}
void dragCtl(Control* c, float x0, float y0, float x1, float y1) {
    c->handleEvent(mouseEv(EventType::MouseDown, x0, y0));
    c->handleEvent(mouseEv(EventType::MouseMove, x1, y1));
    c->handleEvent(mouseEv(EventType::MouseUp, x1, y1));
}
bool inRect(const SRect& r, float x, float y) {
    return x >= r.left && x <= r.left + r.width && y >= r.top && y <= r.top + r.height;
}
shared_ptr<TabControl> makeTabs(int count, const string& prefix, int rectX, int rectY, int rectW, int rectH, TabPosition pos,
                               bool addToBench = true) {
    auto tc = make_shared<TabControl>(nullptr, SRect((float)rectX, (float)rectY, (float)rectW, (float)rectH));
    tc->setPosition(pos);
    for (int i = 0; i < count; ++i)
        tc->addTab(prefix + std::to_string(i), nullptr);
    tc->setCurrentIndex(0);
    tc->create();
    tc->show();
    if (addToBench) BENCH->addControl(tc);
    return tc;
}
float tabEnd(int idx, const TabControl& tc) {
    return tc.getTabs()[idx].tabRect.left + tc.getTabs()[idx].tabRect.width;
}
float sumWidths(const TabControl& tc) {
    float s = 0.0f;
    for (const auto& tp : tc.getTabs()) s += tp.tabRect.width;
    return s;
}

// 测试实例（在 onRender 中驱动，确保 render device 可用于像素探针）
shared_ptr<TabControl> g_geoTop, g_geoLeft, g_geoBottom, g_geoRight;
shared_ptr<Button> g_trailBtn, g_leadBtn;
int g_trailClicks = 0;
int g_leadClicks = 0;
shared_ptr<TabControl> g_overflowTop, g_overflowLeft, g_overflowLeftEnd;
shared_ptr<Button> g_offSlot;
int g_offSlotClicks = 0;
shared_ptr<TabControl> g_pixelTop;
shared_ptr<Shape> g_pixelHiddenSlot;
shared_ptr<TabControl> g_scaleTop;
bool g_done = false;

void setup() {
    // 非溢出几何（四方向）；挂槽的控件先挂槽再入树，避免 SFML 下 setup 阶段逐个加载字体导致超时
    g_geoTop = makeTabs(2, "Top", 20, 20, 360, 150, TabPosition::Top, false);
    g_geoBottom = makeTabs(2, "Bot", 400, 20, 360, 150, TabPosition::Bottom);
    g_geoLeft = makeTabs(2, "Lft", 780, 20, 360, 150, TabPosition::Left);
    g_geoRight = makeTabs(2, "Rgt", 20, 200, 360, 150, TabPosition::Right);

    g_leadBtn = make_shared<Button>(nullptr, SRect(0, 0, 18, 18));
    g_leadBtn->setCaption("L");
    g_leadBtn->setOnClick([](shared_ptr<Button>) { ++g_leadClicks; });
    g_trailBtn = make_shared<Button>(nullptr, SRect(0, 0, 18, 18));
    g_trailBtn->setCaption("x");
    g_trailBtn->setOnClick([](shared_ptr<Button>) { ++g_trailClicks; });
    g_geoTop->setTabLeadingControl(0, g_leadBtn);
    g_geoTop->setTabTrailingControl(0, g_trailBtn);
    g_geoTop->setTabTrailingInteractive(0, true);
    BENCH->addControl(g_geoTop);

    // 溢出（Top 水平）
    g_overflowTop = makeTabs(10, "LongTab", 400, 200, 260, 160, TabPosition::Top, false);
    auto offBtn = make_shared<Button>(nullptr, SRect(0, 0, 18, 18));
    offBtn->setOnClick([](shared_ptr<Button>) { ++g_offSlotClicks; });
    g_offSlot = offBtn;
    g_overflowTop->setTabTrailingControl(9, offBtn);
    g_overflowTop->setTabTrailingInteractive(9, true);
    BENCH->addControl(g_overflowTop);

    // 溢出（Left 竖向）
    g_overflowLeft = makeTabs(8, "VerticalLong", 700, 200, 220, 120, TabPosition::Left);

    // 溢出（Bottom 用于像素/裁剪/轨道/拖动；放在窗口内使视口外槽像素探针坐标仍合法）
    g_pixelTop = makeTabs(8, "PixTab", 760, 360, 280, 160, TabPosition::Bottom, false);
    g_pixelTop->setColorProperty(PropertyNames::kTabHoverBackground, SColor(0, 255, 0, 255));
    g_pixelTop->setColorProperty(PropertyNames::kTabScrollbarThumbColor, SColor(255, 0, 0, 255));
    g_pixelHiddenSlot = make_shared<Shape>(nullptr, SRect(0, 0, 18, 18));
    g_pixelHiddenSlot->setShape(ShapeType::FilledRect);
    g_pixelHiddenSlot->setFillColor(SColor(255, 0, 0, 255));
    g_pixelTop->setTabTrailingControl(7, g_pixelHiddenSlot);
    g_pixelTop->setTabTrailingInteractive(7, true);
    BENCH->addControl(g_pixelTop);

    // 缩放：宿主 scale=2，逻辑溢出测量保持逻辑单位
    g_scaleTop = make_shared<TabControl>(nullptr, SRect(20, 400, 220, 120), 2.0f, 2.0f);
    for (int i = 0; i < 6; ++i) g_scaleTop->addTab("Scaled" + std::to_string(i), nullptr);
    g_scaleTop->setCurrentIndex(0);
    g_scaleTop->create();
    g_scaleTop->show();
    BENCH->addControl(g_scaleTop);

}

void runLateSetup() {
    static bool done = false;
    if (done) return;
    done = true;
    // JSON trailingControl / leadingControl 共存 / 非法类型容错
    {
        const string json = R"({
          "controls":[{
            "type":"tab-control","id":"jsonTab","rect":[10,10,320,120],
            "tabs":[
              {"title":"A","leadingControl":{"type":"label","id":"jl","caption":"L"},
               "trailingControl":{"type":"button","id":"jb","caption":"x"}},
              {"title":"B","trailingControl":{"type":"check-box","id":"jc","checked":true}},
              {"title":"C","trailingControl":"bad-type"}
            ]
          }]
        })";
        LayoutParser parser;
        auto root = parser.parseLayout(json);
        auto* impl = root ? dynamic_cast<ControlImpl*>(root.get()) : nullptr;
        auto jtc = impl ? dynamic_pointer_cast<TabControl>(impl->getThis()) : nullptr;
        CHECK(jtc != nullptr && jtc->getTabCount() == 3, "JSON tab-control parsed");
        if (jtc) {
            CHECK(jtc->getTabs()[0].leadingControl && jtc->getTabs()[0].trailingControl, "JSON leading+trailing coexist");
            CHECK(jtc->getTabs()[0].trailingInteractive, "JSON trailing default interactive=true");
            CHECK(jtc->getTabs()[1].trailingControl && jtc->getTabs()[1].trailingInteractive, "JSON trailing on tab B");
            CHECK(!jtc->getTabs()[2].trailingControl, "JSON invalid trailing type skipped");
            auto tb = jtc->getTabs()[0].trailingControl;
            if (tb) {
                CHECK(tb->getParent() == jtc.get(), "JSON trailing parent==tab");
                SRect r = tb->getRect();
                CHECK(feq(r.width, 13.0f * 1.4f) && feq(r.height, 13.0f * 1.4f), "trailing rect width/height=slot");
                SRect tr = jtc->getTabs()[0].tabRect;
                CHECK(r.left + r.width <= tr.left + tr.width + 0.1f, "trailing on right side of tab");
            }
        }
    }

    // C ABI
    {
        UIControlHandle tab = UICornerstone_CreateTabControl(g_uiInstance, 400.f, 540.f, 320.f, 140.f, 1.f, 1.f);
        CHECK(tab != nullptr, "CABI CreateTabControl");
        CHECK(UICornerstone_TabAddPage(g_uiInstance, tab, "One") == 0, "CABI TabAddPage 0");
        CHECK(UICornerstone_TabAddPage(g_uiInstance, tab, "Two") == 1, "CABI TabAddPage 1");
        UIControlHandle slot = UICornerstone_CreateLabel(g_uiInstance, "cabiTrailLabel", 12.f, 0, 0, 12, 12, 1.f, 1.f);
        UIControlHandle other = UICornerstone_CreateLabel(g_uiInstance, "cabiOther", 12.f, 0, 0, 12, 12, 1.f, 1.f);
        CHECK(slot && other, "CABI create slot controls");
        auto* tcpImpl = dynamic_cast<ControlImpl*>(static_cast<Control*>(tab));
        auto* tcp = dynamic_cast<TabControl*>(tcpImpl);
        CHECK(UICornerstone_TabSetTabTrailingControl(g_uiInstance, tab, 0, slot) == 1, "CABI set trailing 0");
        CHECK(tcp->getTabs()[0].trailingControl != nullptr, "CABI trailing attached");
        CHECK(!tcp->getTabs()[0].trailingInteractive, "CABI trailing legacy default false");
        CHECK(UICornerstone_TabSetTabTrailingInteractive(g_uiInstance, tab, 0, 1) == 1 &&
              tcp->getTabs()[0].trailingInteractive, "CABI trailing interactive set 1");
        CHECK(UICornerstone_TabSetTabTrailingInteractive(g_uiInstance, tab, 1, 1) == 0, "CABI interactive missing slot -> 0");
        CHECK(UICornerstone_TabSetTabTrailingControl(g_uiInstance, tab, 99, slot) == 0, "CABI index oob -> 0");
        CHECK(UICornerstone_TabSetTabTrailingControl(g_uiInstance, tab, -1, slot) == 0, "CABI index -1 -> 0");
        CHECK(UICornerstone_TabSetTabTrailingControl(g_uiInstance, tab, 0, other) == 1 &&
              !tcp->getTabs()[0].trailingInteractive, "CABI replace resets interactive legacy");
        CHECK(UICornerstone_TabSetTabTrailingControl(g_uiInstance, tab, 0, nullptr) == 1 &&
              tcp->getTabs()[0].trailingControl == nullptr, "CABI NULL clears trailing");
        CHECK(UICornerstone_TabSetTabTrailingInteractive(g_uiInstance, tab, 0, 1) == 0, "CABI interactive cleared -> 0");
        CHECK(UICornerstone_TabSetTabTrailingControl(g_uiInstance, nullptr, 0, slot) == 0, "CABI null tab -> 0");
        CHECK(UICornerstone_TabSetTabTrailingControl(g_uiInstance, tab, 0, tcp ? nullptr : nullptr) == 1, "CABI null handle clears");
        CHECK(UICornerstone_TabSetTabTrailingInteractive(g_uiInstance, nullptr, 0, 1) == 0, "CABI interactive null -> 0");
        // 旧 DLL 缺符号安全的 Binding 行为由 release probe 覆盖；此处验证 C ABI 已导出
        int xidx = 0;
        float rx = -1, ry = -1, rw = -1, rh = -1;
        CHECK(UICornerstone_TabGetItemRect(g_uiInstance, tab, 1, &rx, &ry, &rw, &rh) == 1 && rw > 0 && rh > 0,
              "CABI TabGetItemRect works");
        (void)xidx;
    }
}

void checkGeometry() {
    runLateSetup();
    // 非溢出：四方向槽 rect 宽高=slot、垂直居中、trailing 靠右；leading/trailing 共存
    const float slot = 13.0f * 1.4f;
    for (auto* tc : {g_geoTop.get(), g_geoBottom.get(), g_geoLeft.get(), g_geoRight.get()}) {
        CHECK(tc->getTabCount() == 2, "geometry: 2 tabs");
        CHECK(tc->getTabs()[0].tabRect.width > 0 && tc->getTabs()[0].tabRect.height > 0, "geometry: tab rect non-empty");
    }
    {
        auto& tp = g_geoTop->getTabs()[0];
        CHECK(tp.leadingControl && tp.trailingControl, "geoTop slots attached");
        if (tp.leadingControl && tp.trailingControl) {
            SRect lr = tp.leadingControl->getRect();
            SRect tr = tp.trailingControl->getRect();
            CHECK(feq(lr.width, slot) && feq(lr.height, slot), "leading rect size=slot");
            CHECK(feq(tr.width, slot) && feq(tr.height, slot), "trailing rect size=slot");
            CHECK(feq(lr.top, tp.tabRect.top + (tp.tabRect.height - slot) / 2.f), "leading vertically centered");
            CHECK(feq(tr.top, tp.tabRect.top + (tp.tabRect.height - slot) / 2.f), "trailing vertically centered");
            CHECK(feq(tr.left, tp.tabRect.left + tp.tabRect.width - 8.0f - slot), "trailing right aligned with padding");
            CHECK(lr.left >= tp.tabRect.left && tr.left + tr.width <= tp.tabRect.left + tp.tabRect.width,
                  "leading/trailing inside tab");
            CHECK(lr.left + lr.width <= tr.left + 0.01f, "leading before trailing (no overlap)");
        }
        CHECK(feq(g_geoTop->getTabs()[0].tabRect.left, 8.0f), "Top first tab starts at padding");
        CHECK(feq(g_geoTop->getTabs()[0].tabRect.top, 0.0f), "Top tab at bar top");
        CHECK(feq(g_geoTop->getTabs()[0].tabRect.height, g_geoTop->getTabs()[1].tabRect.height), "Top tab same height");
    }
    {
        // Bottom/Left/Right 的槽几何同样为 slot 且靠右侧/居中
        auto checkSlotGeom = [&](shared_ptr<TabControl>& tc, const char* tag) {
            auto& tp = tc->getTabs()[0];
            if (!tp.leadingControl) return;
            SRect lr = tp.leadingControl->getRect();
            SRect tr = tp.trailingControl->getRect();
            CHECK(feq(lr.width, slot) && feq(tr.width, slot) &&
                  feq(lr.height, slot) && feq(tr.height, slot), (string(tag) + " slot size=slot").c_str());
            CHECK(feq(tr.left, tp.tabRect.left + tp.tabRect.width - 8.0f - slot),
                  (string(tag) + " trailing right aligned").c_str());
            CHECK(feq(tr.top, tp.tabRect.top + (tp.tabRect.height - slot) / 2.f),
                  (string(tag) + " trailing centered").c_str());
        };
        // 用 Top 槽逻辑同样挂到其他方向验证（copy 槽不可复用同一 shared_ptr？会移动父指针；改为创建新槽）
        auto addSlots = [&](shared_ptr<TabControl>& tc, const char* tag) {
            auto l = make_shared<Button>(nullptr, SRect(0, 0, slot, slot));
            auto t = make_shared<Button>(nullptr, SRect(0, 0, slot, slot));
            tc->setTabLeadingControl(0, l);
            tc->setTabTrailingControl(0, t);
            tc->create();
            checkSlotGeom(tc, tag);
        };
        addSlots(g_geoBottom, "Bottom");
        addSlots(g_geoLeft, "Left");
        addSlots(g_geoRight, "Right");
    }

    // 槽交互：interactive=true 抑制切页、Button click 一次；legacy 切页
    g_geoTop->setCurrentIndex(1);
    {
        Button* btn = g_trailBtn.get();
        SRect sr = btn->getDrawRect();
        g_trailClicks = 0;
        clickCtl(g_geoTop.get(), sr.left + sr.width / 2.f, sr.top + sr.height / 2.f);
        CHECK(g_geoTop->getCurrentIndex() == 1, "interactive trailing click does not switch tab");
        CHECK(g_trailClicks == 1, "interactive trailing click triggers slot once");
    }
    g_geoTop->setTabTrailingInteractive(0, false);
    {
        SRect sr = g_trailBtn->getDrawRect();
        g_trailClicks = 0;
        clickCtl(g_geoTop.get(), sr.left + sr.width / 2.f, sr.top + sr.height / 2.f);
        CHECK(g_trailClicks == 1, "legacy trailing dispatches once");
        CHECK(g_geoTop->getCurrentIndex() == 0, "legacy trailing click switches tab");
    }
    // leading/to trailing 优先级：同一位置只派发一个槽（异常缩放制造重叠）；此处至少验证 leading 仍可点击
    g_geoTop->setTabLeadingInteractive(0, true);
    {
        SRect lr = g_leadBtn->getDrawRect();
        g_leadClicks = 0;
        clickCtl(g_geoTop.get(), lr.left + lr.width / 2.f, lr.top + lr.height / 2.f);
        CHECK(g_leadClicks == 1, "leading click still dispatched once");
    }

    // 生命周期：moveTab 迁移槽/标志、removeTab 清理、替换清焦点
    {
        auto tc = make_shared<TabControl>(nullptr, SRect(0, 0, 360, 120));
        tc->addTab("A", nullptr);
        tc->addTab("B", nullptr);
        auto b0 = make_shared<Button>(nullptr, SRect(0, 0, 18, 18));
        tc->setTabTrailingControl(0, b0);
        tc->setTabTrailingInteractive(0, true);
        auto weak = std::weak_ptr<Control>(b0);
        CHECK(tc->moveTab(0, 1), "moveTab succeeds");
        CHECK(tc->getTabs()[1].trailingControl == b0 && tc->getTabs()[1].trailingInteractive,
              "moveTab migrates trailing slot + interactive");
        tc->removeTab(1);
        CHECK(!tc->getTabs().empty() && tc->getTabs()[0].trailingControl == nullptr, "removeTab clears slot");
        b0.reset();
        CHECK(weak.expired(), "removed slot released");
        // 替换/清空清焦点
        auto tc2 = make_shared<TabControl>(nullptr, SRect(0, 0, 300, 100));
        tc2->create(); tc2->show();
        BENCH->addControl(tc2);
        tc2->addTab("X", nullptr);
        auto b1 = make_shared<Button>(nullptr, SRect(0, 0, 18, 18));
        tc2->setTabTrailingControl(0, b1);
        b1->create();
        b1->setFocused(true, true);
        tc2->setTabTrailingControl(0, nullptr);
        CHECK(!b1->getFocused(), "clearing trailing clears slot focus");
        BENCH->removeControl(tc2);
    }

    // Ensure/剪切：溢出控制（Top）
    {
        auto& tc = *g_overflowTop;
        int n = tc.getTabCount();
        float sum = sumWidths(tc);
        float contentExtent = 8.0f + sum;
        float maxScroll = std::max(0.0f, contentExtent - 260.0f);
        CHECK(maxScroll > 50.0f, "overflowTop actually overflows");
        CHECK(feq(tc.getTabs()[0].tabRect.left, 8.0f), "overflow starts at padding");
        // 初始 current=0 可见；Ensure last：setCurrentIndex(last) 使 last 完整可见
        tc.setCurrentIndex(n - 1);
        SRect lastR = tc.getTabs()[n - 1].tabRect;
        CHECK(lastR.left >= -0.01f && lastR.left + lastR.width <= 260.01f,
              "setCurrentIndex ensures last tab fully visible");
        CHECK(tc.getCurrentIndex() == n - 1, "current index last");
        // 手动滚回起点：滚轮 +scrollY 向起点（scroll 减小）
        float wx = tc.getDrawRect().left + 100.0f;
        float wy = tc.getDrawRect().top + 8.0f;
        int curBefore = tc.getCurrentIndex();
        float leftBefore = tc.getTabs()[0].tabRect.left;
        bool consumed = tc.handleEvent(wheelEv(wx, wy, 10.0f));
        CHECK(consumed, "wheel over tab bar consumes when overflowing");
        CHECK(tc.getCurrentIndex() == curBefore, "wheel does not switch tab");
        CHECK(tc.getTabs()[0].tabRect.left > leftBefore + 1.0f,
              "wheel positive scrollY scrolls toward start");
        // 手动滚到最前：当前最后页可能滚出视口，手动滚动不自动拉回
        for (int i = 0; i < 30; ++i) tc.handleEvent(wheelEv(wx, wy, 10.0f));
        CHECK(feq(tc.getTabs()[0].tabRect.left, 8.0f), "wheel clamps at scroll=0");
        CHECK(tc.getTabs()[n - 1].tabRect.left >= 260.0f, "manual scroll lets current tab go off-view");
        // 同索引 setCurrentIndex 触发 ensure
        tc.setCurrentIndex(n - 1);
        lastR = tc.getTabs()[n - 1].tabRect;
        CHECK(lastR.left >= -0.01f && lastR.left + lastR.width <= 260.01f, "same-index setCurrentIndex re-ensures");
        // 溢出条带优先：CR20261223003 Top 内缘在 bar 下缘（最后 5px）；点击带内不切页不置 pressed
        {
            SRect tb0 = tc.getTabs()[0].tabRect;
            float bandY = tc.getDrawRect().top + tb0.top + tb0.height - 2.0f;
            int cur = tc.getCurrentIndex();
            tc.handleEvent(mouseEv(EventType::MouseDown, wx, bandY));
            tc.handleEvent(mouseEv(EventType::MouseUp, wx, bandY));
            CHECK(tc.getCurrentIndex() == cur, "scrollbar band click does not switch tab");
            CHECK(tc.getState() != ControlState::Pressed, "scrollbar band click not pressed");
        }
        // 滚轮：横排优先 scrollY；含 X 分量回退；无溢出不消费
        auto tc2 = makeTabs(2, "NoOverflow", 1000, 380, 320, 120, TabPosition::Top);
        CHECK(!tc2->handleEvent(wheelEv(tc2->getDrawRect().left + 100, tc2->getDrawRect().top + 8, -2.0f)),
              "no-overflow wheel not consumed");
        CHECK(g_overflowTop->handleEvent(wheelEv(wx, wy, 0.0f, -1.0f)),
              "wheel fallback uses scrollX when scrollY=0");
        (void)maxScroll;
    }

    // Bottom 滚轮/轨道翻页/拖动/裁剪/颜色像素（onRender 调用时 pix 读取有效）
    {
        auto& tc = *g_pixelTop;
        int n = tc.getTabCount();
        float sum = sumWidths(tc);
        float barW = 280.0f;
        float trackLen = barW - 16.0f;
        float contentExtent = 8.0f + sum;
        float maxScroll = std::max(0.0f, contentExtent - barW);
        CHECK(maxScroll > 40.0f, "pixelTop overflows");
        // 初始 scroll=0：CR20261223003 Bottom 内缘在 bar 上缘（y = bar.top..bar.top+5）
        SRect dr = tc.getDrawRect();
        SRect tab0 = tc.getTabs()[0].tabRect;
        float barTop = tab0.top;
        float barH = tab0.height;
        float bandY = dr.top + barTop + 2.0f;
        // 轨道点击（thumb 在起点）右侧 → +viewportLen(280 logical) clamp max
        float xRight = dr.left + 260.0f;
        tc.handleEvent(mouseEv(EventType::MouseDown, xRight, bandY));
        tc.handleEvent(mouseEv(EventType::MouseUp, xRight, bandY));
        CHECK(tc.getCurrentIndex() == 0, "track click does not switch tab");
        float expectedAfterClick = std::min(maxScroll, barW);
        float lastRight = tabEnd(n - 1, tc);
        CHECK(feq(lastRight, expectedAfterClick >= maxScroll - 0.01f ? barW :
                  8.0f + sum - expectedAfterClick, 0.2f),
              "track click page-forward by viewportLen");
        // 回到起点：滚轮 +scrollY 多次（坐标在 Bottom 页签条内；滚轮同时置 hover 显示滚动条）
        float wx = dr.left + 80.0f;
        float wy = dr.top + barTop + barH * 0.5f;
        for (int i = 0; i < 20; ++i) tc.handleEvent(wheelEv(wx, wy, 10.0f));
        CHECK(feq(tc.getTabs()[0].tabRect.left, 8.0f), "bottom wheel scrolls back to start");
        // 拖动 thumb：计算 thumb 位置/长度（scroll=0）
        float thumbLen = std::max(24.0f, std::min(trackLen, trackLen * barW / contentExtent));
        float travel = std::max(0.0f, trackLen - thumbLen);
        float thumbStartScreen = dr.left + 8.0f + thumbLen * 0.5f;
        float targetX = dr.left + 8.0f + trackLen + 120.0f;   // 移出控件仍持续
        int focusCountBefore = 0; (void)focusCountBefore;
        bool wasFocused = tc.getFocused();
        dragCtl(&tc, thumbStartScreen, bandY, targetX, bandY);
        CHECK(tc.getCurrentIndex() == 0, "thumb drag does not switch tab");
        CHECK(tc.getFocused() == wasFocused, "thumb drag does not change focus");
        CHECK(tc.getState() != ControlState::Pressed, "thumb drag not pressed");
        CHECK(feq(tc.getTabs()[0].tabRect.left, 8.0f - maxScroll, 0.2f) ||
              tc.getTabs()[n - 1].tabRect.left < 8.0f * 0 + 260.0f,
              "thumb drag clamps at end");
        // 拖后位置：最后页完整可见（max scroll 时 end=barW）
        CHECK(feq(tabEnd(n - 1, tc), barW, 0.5f), "thumb drag to end puts last tab right at viewport end");
        // 轨道点击 thumb 之前 → 回退一个 viewportLen
        tc.handleEvent(mouseEv(EventType::MouseDown, dr.left + 14.0f, bandY));
        tc.handleEvent(mouseEv(EventType::MouseUp, dr.left + 14.0f, bandY));
        CHECK(tc.getCurrentIndex() == 0, "track back click no switch");
        // 滚回起点用于像素：scroll=0
        for (int i = 0; i < 20; ++i) tc.handleEvent(wheelEv(wx, wy, 10.0f));
        // 滚出视口的页面槽不命中：最后页 trailing slot 位于 bar 外（scroll0 时）
        if (g_offSlot && n > 0) {
            // 用 pixelTop 上的最后一个槽替换已挂的 shape? shape 不可点击；改用 overflowTop 槽测试
        }
        // 像素：Bottom 滚动条位于内缘（bar 上缘）5px；轨道绿、滑块红（像素检查在 onRender 完成）
    }

    // Left 竖向：溢出 -> 滚轮 vertical；ensure
    {
        auto& tc = *g_overflowLeft;
        int n = tc.getTabCount();
        float sumH = 0.0f;
        for (int i = 0; i < n; ++i) sumH += tc.getTabs()[i].tabRect.height;
        float maxScroll = std::max(0.0f, 8.0f + sumH - 120.0f);
        CHECK(maxScroll > 20.0f, "overflowLeft overflows vertically");
        float wx = tc.getDrawRect().left + 10.0f;
        float wy = tc.getDrawRect().top + 60.0f;
        tc.setCurrentIndex(n - 1);
        SRect lr = tc.getTabs()[n - 1].tabRect;
        CHECK(lr.top >= -0.01f && lr.top + lr.height <= 120.0f + 0.01f, "Left ensures current visible");
        tc.setCurrentIndex(0);
        SRect firstR = tc.getTabs()[0].tabRect;
        CHECK(firstR.top >= -0.01f && firstR.top + firstR.height <= 120.01f,
              "Left ensures first visible");
        float topBeforeWheel = firstR.top;
        bool consumed = tc.handleEvent(wheelEv(wx, wy, -1.0f));
        CHECK(consumed, "Left wheel over bar consumes");
        CHECK(feq(tc.getTabs()[0].tabRect.top, topBeforeWheel - 48.0f, 0.1f),
              "Left wheel scrolls vertically by 48");
        CHECK(tc.getCurrentIndex() == 0, "Left wheel does not switch tab");
        // 竖向滚动条带优先：CR20261223003 Left 内缘在 bar 右缘
        float bandX = tc.getDrawRect().left + firstR.width - 2.0f;
        tc.handleEvent(mouseEv(EventType::MouseDown, bandX, tc.getDrawRect().top + 20.0f));
        CHECK(tc.getCurrentIndex() == 0, "Left scrollbar band click no switch");
    }

    // 视口外槽不命中（overflowTop：scroll0 时最后页槽在 bar 外）
    {
        auto& tc = *g_overflowTop;
        tc.setCurrentIndex(0);
        for (int i = 0; i < 20; ++i) tc.handleEvent(wheelEv(tc.getDrawRect().left + 80, tc.getDrawRect().top + 8, 10.0f));
        int n = tc.getTabCount();
        SRect slotRect = g_offSlot->getDrawRect();
        g_offSlotClicks = 0;
        // 槽完全在 bar 右外侧（bar 右边界 = control drawRect.right）
        if (slotRect.left >= tc.getDrawRect().left + 260.0f) {
            clickCtl(&tc, slotRect.left + slotRect.width * 0.5f, slotRect.top + slotRect.height * 0.5f);
            CHECK(g_offSlotClicks == 0, "off-view trailing slot not dispatched");
            CHECK(tc.getCurrentIndex() == 0, "off-view slot click does not switch tab");
        } else {
            CHECK(false, "off-view slot expected outside bar at scroll=0");
        }
        // 滚到末页使其可见并可点击（interactive 不切页）
        tc.setCurrentIndex(n - 1);
        slotRect = g_offSlot->getDrawRect();
        g_offSlotClicks = 0;
        clickCtl(&tc, slotRect.left + slotRect.width * 0.5f, slotRect.top + slotRect.height * 0.5f);
        CHECK(g_offSlotClicks == 1, "visible trailing slot clickable after ensure");
        CHECK(tc.getCurrentIndex() == n - 1, "interactive visible slot suppresses switch");
    }

    // 缩放到 2x：逻辑滚动偏移 48 不变，TabGetItemRect 返回逻辑局部矩形（可超视口）
    {
        auto& tc = *g_scaleTop;
        float w = tc.getTabs()[0].tabRect.width;
        float beforeLeft = tc.getTabs()[0].tabRect.left;
        CHECK(feq(tc.getDrawRect().width, 440.0f), "scaled drawRect width=2x logical");
        CHECK(feq(beforeLeft, 8.0f), "scaled logical rect starts at padding");
        float wx = tc.getDrawRect().left + 80.0f, wy = tc.getDrawRect().top + 8.0f;
        CHECK(tc.handleEvent(wheelEv(wx, wy, -1.0f)), "scaled wheel consumed");
        CHECK(feq(tc.getTabs()[0].tabRect.left, beforeLeft - 48.0f, 0.1f),
              "scaled wheel shifts logical rect by 48");
        (void)w;
    }

    // ensure triggers: setTabText / setRect / insertTab / moveTab
    {
        auto tc = makeTabs(8, "Ensure", 40, 560, 240, 110, TabPosition::Top);
        int last = tc->getTabCount() - 1;
        tc->setCurrentIndex(last);
        CHECK(tc->getTabs()[last].tabRect.left >= -0.01f &&
              tabEnd(last, *tc) <= 240.01f, "ensure last initial");
        // 改标题使当前页变化 → 重排后仍完整可见
        tc->setTabText(last, "En7X");
        CHECK(tc->getTabs()[last].tabRect.left >= -0.01f &&
              tabEnd(last, *tc) <= 240.01f, "setTabText ensures current visible");
        // 缩小控件 → ensure 仍保持当前完整可见
        tc->setRect(SRect(40, 560, 180, 110));
        CHECK(tc->getTabs()[last].tabRect.left >= -0.01f &&
              tabEnd(last, *tc) <= 180.01f, "setRect shrink ensures current visible");
        // insertTab 在末页前增加页面后 relayout ensure
        tc->insertTab(last, "Ins", nullptr);
        int newLast = tc->getCurrentIndex();
        CHECK(tc->getTabs()[newLast].tabRect.left >= -0.01f &&
              tabEnd(newLast, *tc) <= 180.01f, "insertTab ensures current visible");
        BENCH->removeControl(tc);
    }

    printf("---- CR20261223001 tab trailing/overflow checks: pass=%d fail=%d ----\n", g_pass, g_fail);
}

void checkPixels() {
    // 像素探针：Bottom 滚动条轨道/滑块颜色 + 滚出视口的 trailing slot 不绘制
    auto& tc = *g_pixelTop;
    SRect dr = tc.getDrawRect();
    // 回起点保证 thumb 在轨道左端
    float wx = dr.left + 80.0f, wy = dr.top + 150.0f;
    for (int i = 0; i < 20; ++i) tc.handleEvent(wheelEv(wx, wy, 10.0f));
    // 重绘由 onRender 在 BENCH->draw 后进行；读要点由 runBeforePixel? 此处直接读取上帧（scroll 变化后需重绘）
}

} // namespace

class TabTrailingApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_tab_trailing");
        setup();
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(22, 24, 28));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (!g_done) {
            // 首帧完成字体加载后立即检查（避免 SFML 下多控件首次字体加载耗时导致 auto 计时在后续帧前到期）
            // 先运行全部交互检查（改变 scroll 状态），再做像素探针前重置 pixelTop 到起点并重绘
            checkGeometry();
            auto& tc = *g_pixelTop;
            SRect dr = tc.getDrawRect();
            SRect tab0 = tc.getTabs()[0].tabRect;
            float bandY = dr.top + tab0.top + 2.0f;   // CR20261223003：Bottom 内缘 = bar 上缘
            float wx = dr.left + 80.0f;
            float wy = dr.top + tab0.top + tab0.height * 0.5f;
            for (int i = 0; i < 20; ++i) tc.handleEvent(wheelEv(wx, wy, 10.0f));
            // 重置完成后重绘并读像素
            GET_RENDERDEVICE->setDrawColor(SColor(22, 24, 28));
            GET_RENDERDEVICE->clear();
            BENCH->draw();
            auto dev = BENCH->getRenderDevice();
            auto pixelAt = [&](int x, int y) -> uint32_t {
                dev->flush();
                uint32_t p = 0;
                dev->readPixels(&p, SRect((float)x, (float)y, 1.0f, 1.0f));
                return p;
            };
            // Bottom 滚动条：CR20261223003 内缘（页签条上缘）y = bar.top .. bar.top + 5；轨道绿、滑块红
            uint32_t thumbPx = pixelAt((int)(dr.left + 8.0f + 3.0f), (int)bandY);
            uint32_t trackPx = pixelAt((int)(dr.left + 220.0f), (int)bandY);
            CHECK(thumbPx == 0xFF0000FFu, "pixel: scrollbar thumb uses tab-scrollbar-thumb-color (red)");
            CHECK(trackPx == 0xFF00FF00u, "pixel: scrollbar track uses tab-hover-background (green)");
            // 滚出视口的 trailing slot 不绘制（最后页槽在 bar 右侧外；应不是红色）
            SRect slotR = g_pixelHiddenSlot->getDrawRect();
            uint32_t outPx = pixelAt((int)(slotR.left + 4.0f), (int)(slotR.top + 4.0f));
            CHECK(outPx != 0xFFFF0000u, "pixel: scrolled-out trailing slot clipped (not drawn)");
            // 内容区/背景不出现滚动条色
            uint32_t bgPx = pixelAt((int)(dr.left + 2.0f), (int)bandY);
            CHECK(bgPx != 0xFF00FF00u, "pixel: track limited to padding (not full width)");
            // 无溢出时滚动条不绘制：用 g_geoTop 顶部边缘检查非默认指示色/轨道色
            SRect gr = g_geoTop->getDrawRect();
            uint32_t noBarPx = pixelAt((int)(gr.left + 20.0f), (int)(gr.top + 1.0f));
            CHECK(noBarPx != 0xFF00FF00u && noBarPx != 0xFF0000FFu,
                  "pixel: no scrollbar drawn when no overflow");
            printf("---- CR20261223001 pixel checks done ----\n");
            g_done = true;
        }
        ++m_frames;
    }
    void onQuit() override { printf("---- CR20261223001 final pass=%d fail=%d ----\n", g_pass, g_fail); }
private:
    int m_frames = 0;
};

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<TabTrailingApp>(argc, argv);
}
