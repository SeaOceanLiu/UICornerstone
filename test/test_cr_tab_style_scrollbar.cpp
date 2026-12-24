// CR20261223003：TabControl 取消选中指示条、内缘悬浮滚动条、悬浮显隐与颜色键硬改名
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "ControlBase.h"
#include "LayoutParser.h"
#include "PropertyNames.h"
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

uint32_t packColor(SColor c) {
    return (uint32_t(c.alphaByte()) << 24) | (uint32_t(c.blueByte()) << 16) |
           (uint32_t(c.greenByte()) << 8) | uint32_t(c.redByte());
}

struct Pixels {
    int x = 0, y = 0, w = 0, h = 0;
    vector<uint32_t> data;
};

Pixels readRegion(int x, int y, int w, int h) {
    Pixels p;
    p.x = x; p.y = y; p.w = w; p.h = h;
    if (w <= 0 || h <= 0) return p;
    p.data.assign((size_t)w * h, 0u);
    auto* dev = BENCH->getRenderDevice();
    if (!dev) return p;
    dev->flush();
    dev->readPixels(p.data.data(), SRect((float)x, (float)y, (float)w, (float)h));
    return p;
}

int countColor(const Pixels& p, uint32_t color) {
    int n = 0;
    for (uint32_t v : p.data) if (v == color) ++n;
    return n;
}

int countColorInLocalRect(TabControl* tc, const SRect& local, SColor color) {
    if (!tc) return 0;
    SRect dr = tc->getDrawRect();
    float sx = tc->getScaleXX() != 0.f ? tc->getScaleXX() : 1.f;
    float sy = tc->getScaleYY() != 0.f ? tc->getScaleYY() : 1.f;
    int x0 = (int)std::floor(dr.left + local.left * sx);
    int y0 = (int)std::floor(dr.top + local.top * sy);
    int x1 = (int)std::ceil(dr.left + (local.left + local.width) * sx);
    int y1 = (int)std::ceil(dr.top + (local.top + local.height) * sy);
    return countColor(readRegion(x0, y0, x1 - x0, y1 - y0), packColor(color));
}

uint32_t pixelAtLocal(TabControl* tc, float lx, float ly) {
    SRect dr = tc->getDrawRect();
    float sx = tc->getScaleXX() != 0.f ? tc->getScaleXX() : 1.f;
    float sy = tc->getScaleYY() != 0.f ? tc->getScaleYY() : 1.f;
    int x = (int)std::floor(dr.left + lx * sx);
    int y = (int)std::floor(dr.top + ly * sy);
    Pixels p = readRegion(x, y, 1, 1);
    return p.data.empty() ? 0u : p.data[0];
}

void redraw() {
    auto* dev = BENCH->getRenderDevice();
    if (!dev) return;
    dev->setDrawColor(SColor(16, 18, 22));
    dev->clear();
    BENCH->draw();
    dev->flush();
}

shared_ptr<TabControl> buildTabs(int count, const string& prefix, float x, float y, float w, float h,
                                 TabPosition pos, float sx = 1.0f, float sy = 1.0f) {
    auto tc = make_shared<TabControl>(nullptr, SRect(x, y, w, h), sx, sy);
    tc->setPosition(pos);
    for (int i = 0; i < count; ++i) tc->addTab(prefix + std::to_string(i), nullptr);
    tc->setCurrentIndex(0);
    tc->create();
    tc->show();
    return tc;
}

void addToBench(const shared_ptr<TabControl>& tc) { BENCH->addControl(tc); }

void sendLocal(TabControl* tc, EventType type, float lx, float ly,
               float scrollX = 0.0f, float scrollY = 0.0f) {
    if (!tc) return;
    auto ev = make_shared<Event>(type);
    SRect dr = tc->getDrawRect();
    float sx = tc->getScaleXX() != 0.f ? tc->getScaleXX() : 1.f;
    float sy = tc->getScaleYY() != 0.f ? tc->getScaleYY() : 1.f;
    float px = dr.left + lx * sx, py = dr.top + ly * sy;
    if (type == EventType::MouseMove) ev->mousePos = {px, py};
    else if (type == EventType::MouseDown || type == EventType::MouseUp) ev->mouseButton = {px, py, MouseButton::Left};
    else if (type == EventType::MouseWheel) ev->mouseWheel = {px, py, scrollX, scrollY};
    tc->handleEvent(ev);
}

void sendLocalScreen(TabControl* tc, EventType type, float px, float py) {
    if (!tc) return;
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) ev->mousePos = {px, py};
    else ev->mouseButton = {px, py, MouseButton::Left};
    tc->handleEvent(ev);
}

SRect localBarRect(TabControl* tc) {
    const SRect& tab0 = tc->getTabs()[0].tabRect;
    const SRect r = tc->getRect();
    switch (tc->getPosition()) {
        case TabPosition::Top:    return SRect(0, 0, r.width, tab0.height);
        case TabPosition::Bottom: return SRect(0, r.height - tab0.height, r.width, tab0.height);
        case TabPosition::Left:   return SRect(0, 0, tab0.width, r.height);
        case TabPosition::Right:  return SRect(r.width - tab0.width, 0, tab0.width, r.height);
    }
    return SRect();
}

SRect innerBandLocal(TabControl* tc) {
    SRect b = localBarRect(tc);
    switch (tc->getPosition()) {
        case TabPosition::Top:    return SRect(b.left, b.top + b.height - 5.0f, b.width, 5.0f);
        case TabPosition::Bottom: return SRect(b.left, b.top, b.width, 5.0f);
        case TabPosition::Left:   return SRect(b.left + b.width - 5.0f, b.top, 5.0f, b.height);
        case TabPosition::Right:  return SRect(b.left, b.top, 5.0f, b.height);
    }
    return SRect();
}

SRect outerStripLocal(TabControl* tc) {
    SRect b = localBarRect(tc);
    switch (tc->getPosition()) {
        case TabPosition::Top:    return SRect(b.left, b.top, b.width, 5.0f);
        case TabPosition::Bottom: return SRect(b.left, b.top + b.height - 5.0f, b.width, 5.0f);
        case TabPosition::Left:   return SRect(b.left, b.top, 5.0f, b.height);
        case TabPosition::Right:  return SRect(b.left + b.width - 5.0f, b.top, 5.0f, b.height);
    }
    return SRect();
}

const SColor kNorm(10, 20, 30, 255);
const SColor kHoverTrack(0, 200, 0, 255);
const SColor kSel(80, 90, 100, 255);
const SColor kThumb(255, 0, 0, 255);
const SColor kBandTrack(0, 200, 0, 255);

void applyTestPalette(TabControl* tc) {
    tc->setColorProperty(PropertyNames::kTabBackground, kNorm);
    tc->setColorProperty(PropertyNames::kTabHoverBackground, kHoverTrack);
    tc->setColorProperty(PropertyNames::kTabSelectedBackground, kSel);
    tc->setColorProperty(PropertyNames::kTabScrollbarThumbColor, kThumb);
}

shared_ptr<TabControl> g_palette, g_text, g_light, g_vis, g_scale2;
shared_ptr<TabControl> g_dirTop, g_dirBottom, g_dirLeft, g_dirRight;
bool g_done = false;

void setup() {
    // 默认暗色梯度（3 页、选中中间页；无溢出）
    g_palette = buildTabs(3, "Pal", 20, 20, 360, 110, TabPosition::Top);
    g_palette->setCurrentIndex(1);
    addToBench(g_palette);

    // 选中文字色像素探针
    g_text = buildTabs(2, "Txt", 20, 145, 260, 90, TabPosition::Top);
    g_text->setColorProperty(PropertyNames::kTabBackground, SColor(16, 16, 16, 255));
    g_text->setColorProperty(PropertyNames::kTabHoverBackground, SColor(30, 30, 30, 255));
    g_text->setColorProperty(PropertyNames::kTabSelectedBackground, SColor(32, 32, 32, 255));
    g_text->setColorProperty(PropertyNames::kSelectedText, SColor(255, 0, 255, 255));
    addToBench(g_text);

    // 亮色参考配色（显式配置）
    g_light = buildTabs(3, "Lgt", 20, 250, 360, 110, TabPosition::Top);
    g_light->setColorProperty(PropertyNames::kTabBackground, SColor(232, 236, 242, 255));        // #E8ECF2
    g_light->setColorProperty(PropertyNames::kTabHoverBackground, SColor(214, 221, 231, 255));   // #D6DDE7
    g_light->setColorProperty(PropertyNames::kTabSelectedBackground, SColor(22, 119, 255, 255)); // #1677FF
    g_light->setColorProperty(PropertyNames::kSelectedText, SColor(255, 255, 255, 255));
    g_light->setCurrentIndex(1);
    addToBench(g_light);

    // 显隐/交互测试（Top 溢出）
    g_vis = buildTabs(10, "ScrollTab", 430, 20, 260, 160, TabPosition::Top);
    applyTestPalette(g_vis.get());
    addToBench(g_vis);

    // 内缘四方向（均溢出）
    g_dirTop = buildTabs(8, "DirTab", 20, 390, 220, 80, TabPosition::Top);
    applyTestPalette(g_dirTop.get());
    addToBench(g_dirTop);
    g_dirBottom = buildTabs(8, "DirTab", 260, 390, 220, 80, TabPosition::Bottom);
    applyTestPalette(g_dirBottom.get());
    addToBench(g_dirBottom);
    g_dirLeft = buildTabs(8, "DirTab", 20, 490, 180, 120, TabPosition::Left);
    applyTestPalette(g_dirLeft.get());
    addToBench(g_dirLeft);
    g_dirRight = buildTabs(8, "DirTab", 220, 490, 180, 120, TabPosition::Right);
    applyTestPalette(g_dirRight.get());
    addToBench(g_dirRight);

    // 缩放 2x（内缘/命中按逻辑 px）
    g_scale2 = buildTabs(8, "ScaleTab", 500, 390, 200, 100, TabPosition::Top, 2.0f, 2.0f);
    applyTestPalette(g_scale2.get());
    addToBench(g_scale2);
}

uint32_t sampleTabBg(TabControl* tc, int idx) {
    SRect r = tc->getTabs()[idx].tabRect;
    return pixelAtLocal(tc, r.left + 4.0f, r.top + 4.0f);
}

void runLateRenameChecks() {
    // C ABI 新键/旧键
    UIControlHandle tab = UICornerstone_CreateTabControl(g_uiInstance, 760.f, 560.f, 300.f, 100.f, 1.f, 1.f);
    CHECK(tab != nullptr, "CABI CreateTabControl for rename probe");
    if (tab) {
        UICornerstone_TabAddPage(g_uiInstance, tab, "A");
        UIColor red{255, 0, 0, 255};
        UIColor out{0, 0, 0, 0};
        CHECK(UICornerstone_SetColor(g_uiInstance, tab, "tab-scrollbar-thumb-color", red) == 1,
              "CABI SetColor tab-scrollbar-thumb-color returns 1");
        CHECK(UICornerstone_GetColor(g_uiInstance, tab, "tab-scrollbar-thumb-color", &out) == 1 &&
              out.r == 255 && out.g == 0 && out.b == 0 && out.a == 255,
              "CABI GetColor tab-scrollbar-thumb-color reads back");
        UIColor green{0, 255, 0, 255};
        CHECK(UICornerstone_SetColor(g_uiInstance, tab, "tab-indicator-color", green) == 0,
              "CABI old key tab-indicator-color SetColor returns 0");
        CHECK(UICornerstone_GetColor(g_uiInstance, tab, "tab-indicator-color", &out) == 0,
              "CABI old key tab-indicator-color GetColor returns 0");
        out = {0, 0, 0, 0};
        UIColor still{0, 0, 0, 0};
        UICornerstone_GetColor(g_uiInstance, tab, "tab-scrollbar-thumb-color", &still);
        CHECK(still.r == 255 && still.g == 0 && still.b == 0,
              "CABI failed old-key SetColor does not alter new color");
    }

    // C++ 属性读写与旧键拒绝
    {
        SColor oldThumb;
        CHECK(g_vis->getColorProperty(PropertyNames::kTabScrollbarThumbColor, oldThumb) == 1 &&
              oldThumb.toHex(true) == "#FF0000FF", "C++ get tab-scrollbar-thumb-color");
        SColor custom(12, 34, 56, 255);
        CHECK(g_vis->setColorProperty(PropertyNames::kTabScrollbarThumbColor, custom) == 1,
              "C++ set tab-scrollbar-thumb-color");
        SColor got;
        CHECK(g_vis->getColorProperty(PropertyNames::kTabScrollbarThumbColor, got) == 1 &&
              got.toHex(true) == "#0C2238FF", "C++ new key reads back");
        CHECK(g_vis->setColorProperty("tab-indicator-color", SColor(1, 2, 3, 255)) == 0,
              "C++ old key setColorProperty returns 0");
        CHECK(g_vis->getColorProperty("tab-indicator-color", got) == 0,
              "C++ old key getColorProperty returns 0");
        g_vis->setColorProperty(PropertyNames::kTabScrollbarThumbColor, kThumb);
    }

    // JSON 解析：新键生效、旧键不生效（无别名）
    {
        const string newJson = R"({
          "controls":[{"type":"tab-control","id":"jsonNew","rect":[0,0,200,80],
            "tab-scrollbar-thumb-color":"#FF0000","tabs":[{"title":"A"}]}]})";
        LayoutParser parser;
        auto root = parser.parseLayout(newJson);
        auto* impl = root ? dynamic_cast<ControlImpl*>(root.get()) : nullptr;
        auto jtc = impl ? dynamic_pointer_cast<TabControl>(impl->getThis()) : nullptr;
        CHECK(jtc != nullptr, "JSON new key tab-control parsed");
        if (jtc) {
            SColor c;
            CHECK(jtc->getColorProperty(PropertyNames::kTabScrollbarThumbColor, c) == 1 &&
                  c.toHex(true) == "#FF0000FF", "JSON tab-scrollbar-thumb-color applied");
        }
        const string oldJson = R"({
          "controls":[{"type":"tab-control","id":"jsonOld","rect":[0,0,200,80],
            "tab-indicator-color":"#00FF00","tabs":[{"title":"A"}]}]})";
        LayoutParser parser2;
        auto root2 = parser2.parseLayout(oldJson);
        auto* impl2 = root2 ? dynamic_cast<ControlImpl*>(root2.get()) : nullptr;
        auto jtc2 = impl2 ? dynamic_pointer_cast<TabControl>(impl2->getThis()) : nullptr;
        CHECK(jtc2 != nullptr, "JSON old key ignored/parsed");
        if (jtc2) {
            SColor c;
            CHECK(jtc2->getColorProperty(PropertyNames::kTabScrollbarThumbColor, c) == 1 &&
                  c.toHex(true) == "#007ACCFF", "JSON old key tab-indicator-color not applied");
        }
    }
}

void checkPalettePixels() {
    // 默认暗色梯度：normal=tab0 / selected=tab1 / hover=tab2
    SRect r2 = g_palette->getTabs()[2].tabRect;
    sendLocal(g_palette.get(), EventType::MouseMove,
              r2.left + r2.width * 0.5f, r2.top + r2.height * 0.5f);
    redraw();
    uint32_t npx = sampleTabBg(g_palette.get(), 0);
    uint32_t spx = sampleTabBg(g_palette.get(), 1);
    uint32_t hpx = sampleTabBg(g_palette.get(), 2);
    CHECK(npx == packColor(SColor(37, 37, 42, 255)), "dark default normal bg #25252A");
    CHECK(hpx == packColor(SColor(47, 48, 56, 255)), "dark default hover bg #2F3038");
    CHECK(spx == packColor(SColor(61, 64, 80, 255)), "dark default selected bg #3D4050");
    CHECK(npx != hpx && hpx != spx && npx != spx, "dark normal/hover/selected pixels distinct");

    // 选中同时 hover：保持选中态优先
    SRect r1 = g_palette->getTabs()[1].tabRect;
    sendLocal(g_palette.get(), EventType::MouseMove,
              r1.left + r1.width * 0.5f, r1.top + r1.height * 0.5f);
    redraw();
    CHECK(sampleTabBg(g_palette.get(), 1) == packColor(SColor(61, 64, 80, 255)),
          "selected tab hovered keeps selected bg");

    // 无选中指示条：选中页签底/内缘均为选中背景，旧指示条默认色 #007ACC 不存在
    SRect rSel = g_palette->getTabs()[1].tabRect;
    uint32_t edgePx = pixelAtLocal(g_palette.get(), rSel.left + 5.0f, rSel.top + rSel.height - 2.0f);
    CHECK(edgePx == packColor(SColor(61, 64, 80, 255)), "no selected indicator strip on top tab");
    SRect bar = localBarRect(g_palette.get());
    CHECK(countColorInLocalRect(g_palette.get(), bar, SColor(0, 122, 204, 255)) == 0,
          "old indicator color absent from bar when no overflow");

    // 选中文字色像素（自定义 magenta）
    redraw();
    SRect textRect = g_text->getTabs()[0].tabRect;
    CHECK(countColorInLocalRect(g_text.get(), textRect, SColor(255, 0, 255, 255)) > 0,
          "selected-text pixel color applied on selected tab");

    // 亮色参考配色
    SRect lr2 = g_light->getTabs()[2].tabRect;
    sendLocal(g_light.get(), EventType::MouseMove,
              lr2.left + lr2.width * 0.5f, lr2.top + lr2.height * 0.5f);
    redraw();
    CHECK(sampleTabBg(g_light.get(), 0) == packColor(SColor(232, 236, 242, 255)),
          "light normal bg #E8ECF2");
    CHECK(sampleTabBg(g_light.get(), 2) == packColor(SColor(214, 221, 231, 255)),
          "light hover bg #D6DDE7");
    CHECK(sampleTabBg(g_light.get(), 1) == packColor(SColor(22, 119, 255, 255)),
          "light selected bg #1677FF");
    CHECK(sampleTabBg(g_light.get(), 0) != sampleTabBg(g_light.get(), 2) &&
          sampleTabBg(g_light.get(), 2) != sampleTabBg(g_light.get(), 1),
          "light normal/hover/selected pixels distinct");
    SRect lsel = g_light->getTabs()[1].tabRect;
    CHECK(countColorInLocalRect(g_light.get(), lsel, SColor(255, 255, 255, 255)) > 0,
          "light selected-text white pixel");
}

void checkVisibilityStateMachine() {
    auto* tc = g_vis.get();
    SRect bar = localBarRect(tc);
    SRect inner = innerBandLocal(tc);
    auto thumbCount = [&]() {
        return countColorInLocalRect(tc, bar, kThumb);
    };
    auto hoverBar = [&]() {
        sendLocal(tc, EventType::MouseMove, bar.left + bar.width * 0.5f, bar.top + bar.height * 0.5f);
    };
    auto hoverContent = [&]() {
        sendLocal(tc, EventType::MouseMove, bar.left + bar.width * 0.5f, bar.top + bar.height + 20.0f);
    };
    auto resetScrollStart = [&]() {
        for (int i = 0; i < 30; ++i)
            sendLocal(tc, EventType::MouseWheel, bar.left + 30.0f, bar.top + bar.height * 0.5f, 0.0f, 10.0f);
    };

    // 初始隐藏
    redraw();
    CHECK(thumbCount() == 0, "scrollbar hidden by default on overflow tab bar");

    // 整个页签条 hover 显示
    hoverBar();
    redraw();
    CHECK(thumbCount() > 0, "hover anywhere in tab bar shows scrollbar");

    // 移到内容区隐藏
    hoverContent();
    redraw();
    CHECK(thumbCount() == 0, "move pointer to content area hides scrollbar");

    // 重新 hover 后 MouseLeave 隐藏
    hoverBar();
    redraw();
    CHECK(thumbCount() > 0, "re-enter tab bar shows scrollbar");
    {
        auto ev = make_shared<Event>(EventType::MouseLeave);
        tc->handleEvent(ev);
        redraw();
        CHECK(thumbCount() == 0, "MouseLeave hides scrollbar");
    }
    // onMouseLeave（真实窗口 update 指针离开控件路径）同样隐藏
    hoverBar();
    redraw();
    CHECK(thumbCount() > 0, "re-enter before onMouseLeave shows scrollbar");
    tc->onMouseLeave(0.0f, 0.0f);
    redraw();
    CHECK(thumbCount() == 0, "onMouseLeave hides scrollbar");

    // 滚轮：无需事先 MouseMove，bar 内滚轮显示并滚动 48px（不切页/不 pressed/不改焦点）
    resetScrollStart();
    hoverContent();
    tc->setCurrentIndex(0);
    redraw();
    CHECK(thumbCount() == 0, "reset scroll + hover out hides scrollbar");
    SRect t0Before = tc->getTabs()[0].tabRect;
    int curBefore = tc->getCurrentIndex();
    bool wasFocused = tc->getFocused();
    sendLocal(tc, EventType::MouseWheel, bar.left + 40.0f, bar.top + bar.height * 0.5f, 0.0f, -1.0f);
    redraw();
    CHECK(thumbCount() > 0, "wheel inside bar shows scrollbar");
    CHECK(feq(tc->getTabs()[0].tabRect.left, t0Before.left - 48.0f, 0.1f), "wheel scrolls 48px");
    CHECK(tc->getCurrentIndex() == curBefore, "wheel does not switch tab");
    CHECK(tc->getFocused() == wasFocused, "wheel does not change focus");
    CHECK(tc->getState() != ControlState::Pressed, "wheel not pressed");
    hoverContent();
    redraw();
    CHECK(thumbCount() == 0, "leave after wheel hides scrollbar");

    // 拖动移出保持显示；MouseUp 在 bar 外隐藏
    resetScrollStart();
    hoverContent();
    redraw();
    SRect thumbLocal;
    {
        // 计算 scroll=0 的 thumb 中心（Top 内缘）
        float sum = 0.0f;
        for (const auto& tp : tc->getTabs()) sum += tp.tabRect.width;
        float contentExtent = 8.0f + sum;
        float viewportLen = bar.width;
        float trackLen = bar.width - 16.0f;
        float thumbLen = std::max(24.0f, std::min(trackLen, trackLen * viewportLen / contentExtent));
        thumbLocal = SRect(bar.left + 8.0f + thumbLen * 0.5f, bar.top + bar.height - 2.5f, 1.0f, 1.0f);
    }
    sendLocal(tc, EventType::MouseMove, thumbLocal.left, thumbLocal.top);
    sendLocal(tc, EventType::MouseDown, thumbLocal.left, thumbLocal.top);
    // 指针移到控件外/bar 外
    {
        SRect dr = tc->getDrawRect();
        sendLocalScreen(tc, EventType::MouseMove, dr.left + dr.width + 90.0f, dr.top + dr.height + 50.0f);
    }
    redraw();
    CHECK(thumbCount() > 0, "dragging keeps scrollbar visible outside bar/control");
    {
        auto ev = make_shared<Event>(EventType::MouseLeave);
        tc->handleEvent(ev);
        redraw();
        CHECK(thumbCount() > 0, "MouseLeave during drag keeps scrollbar visible");
    }
    {
        SRect dr = tc->getDrawRect();
        sendLocalScreen(tc, EventType::MouseMove, dr.left + dr.width + 90.0f, dr.top + dr.height + 50.0f);
        sendLocalScreen(tc, EventType::MouseUp, dr.left + dr.width + 90.0f, dr.top + dr.height + 50.0f);
    }
    redraw();
    CHECK(thumbCount() == 0, "MouseUp outside bar hides scrollbar");
    CHECK(tc->getCurrentIndex() == 0, "drag does not switch tab");
    CHECK(tc->getFocused() == wasFocused, "drag does not change focus");

    // 拖动松开在 bar 内：仍由 hover 显示
    resetScrollStart();
    hoverContent();
    redraw();
    sendLocal(tc, EventType::MouseMove, bar.left + 8.0f + 3.0f, bar.top + bar.height - 2.5f);
    sendLocal(tc, EventType::MouseDown, bar.left + 8.0f + 3.0f, bar.top + bar.height - 2.5f);
    sendLocal(tc, EventType::MouseMove, bar.left + 8.0f + 30.0f, bar.top + bar.height - 2.5f);
    sendLocal(tc, EventType::MouseUp, bar.left + 8.0f + 30.0f, bar.top + bar.height - 2.5f);
    redraw();
    CHECK(thumbCount() > 0, "MouseUp inside bar keeps scrollbar visible via hover");
    hoverContent();
    redraw();
    CHECK(thumbCount() == 0, "leave after inside release hides scrollbar");

    // 取消路径：FocusLost/隐藏/禁用/relayout 清拖动与 hover
    auto startDrag = [&]() {
        resetScrollStart();
        hoverContent();
        sendLocal(tc, EventType::MouseMove, bar.left + 8.0f + 3.0f, bar.top + bar.height - 2.5f);
        sendLocal(tc, EventType::MouseDown, bar.left + 8.0f + 3.0f, bar.top + bar.height - 2.5f);
        sendLocal(tc, EventType::MouseMove, bar.left + 8.0f + 25.0f, bar.top + bar.height - 2.5f);
    };
    startDrag();
    tc->cancelScrollDrag();
    redraw();
    CHECK(thumbCount() == 0, "cancelScrollDrag (FocusLost hook) hides scrollbar");
    startDrag();
    tc->setVisible(false);
    tc->setVisible(true);
    redraw();
    CHECK(thumbCount() == 0, "hide/show cancels drag and hides scrollbar");
    startDrag();
    tc->setEnable(false);
    tc->setEnable(true);
    redraw();
    CHECK(thumbCount() == 0, "disable/enable cancels drag and hides scrollbar");
    startDrag();
    tc->setTabText(0, "ScrollTab0x");
    redraw();
    CHECK(thumbCount() == 0, "relayout cancels drag and hides scrollbar");
}

void checkFivePixelBoundaryAndHiddenHit() {
    auto* tc = g_vis.get();
    SRect bar = localBarRect(tc);
    // reset scroll start + hide
    auto resetStartHidden = [&]() {
        for (int i = 0; i < 40; ++i)
            sendLocal(tc, EventType::MouseWheel, bar.left + 30.0f, bar.top + bar.height * 0.5f, 0.0f, 10.0f);
        sendLocal(tc, EventType::MouseMove, bar.left + 20.0f, bar.top + bar.height + 20.0f);
    };
    resetStartHidden();
    tc->setCurrentIndex(0);
    resetStartHidden();
    redraw();
    CHECK(countColorInLocalRect(tc, localBarRect(tc), kThumb) == 0, "hidden scrollbar before hit test");

    // 带内（隐藏时）点击轨道：优先于页签，翻页且不切页
    int cur0 = tc->getCurrentIndex();
    float trackRightX = bar.left + bar.width - 14.0f;
    float bandY = bar.top + bar.height - 2.5f;
    sendLocal(tc, EventType::MouseDown, trackRightX, bandY);
    sendLocal(tc, EventType::MouseUp, trackRightX, bandY);
    CHECK(tc->getCurrentIndex() == cur0, "hidden inner band track click does not switch tab");
    CHECK(tc->getTabs()[0].tabRect.left < 7.5f, "hidden inner band track click scrolls page");
    // 带外 1px（仍在页签内）点击页签 → 切换
    resetStartHidden();
    tc->setCurrentIndex(0);
    resetStartHidden();
    SRect t2 = tc->getTabs()[2].tabRect;
    sendLocal(tc, EventType::MouseDown, t2.left + t2.width * 0.5f, t2.top + t2.height - 6.0f);
    sendLocal(tc, EventType::MouseUp, t2.left + t2.width * 0.5f, t2.top + t2.height - 6.0f);
    CHECK(tc->getCurrentIndex() == 2, "1px outside 5px inner band hits tab normally");
    // 带内 5px 点击同一页签区域 → 被带优先消费且不切页
    resetStartHidden();
    tc->setCurrentIndex(0);
    resetStartHidden();
    t2 = tc->getTabs()[2].tabRect;
    sendLocal(tc, EventType::MouseDown, t2.left + t2.width * 0.5f, t2.top + t2.height - 2.0f);
    sendLocal(tc, EventType::MouseUp, t2.left + t2.width * 0.5f, t2.top + t2.height - 2.0f);
    CHECK(tc->getCurrentIndex() == 0, "inside 5px inner band consumes click over tab");
}

void checkFourDirectionsInnerEdge() {
    const SColor green = kBandTrack;
    const SColor red = kThumb;
    struct Ctx { shared_ptr<TabControl> tc; const char* name; };
    Ctx ctxs[] = {
        {g_dirTop, "Top"}, {g_dirBottom, "Bottom"},
        {g_dirLeft, "Left"}, {g_dirRight, "Right"}
    };
    for (auto& c : ctxs) {
        TabControl* tc = c.tc.get();
        SRect inner = innerBandLocal(tc);
        SRect outer = outerStripLocal(tc);
        redraw();
        int hiddenInner = countColorInLocalRect(tc, inner, red) + countColorInLocalRect(tc, inner, green);
        CHECK(hiddenInner == 0, (string(c.name) + " inner band hidden by default").c_str());
        // hover 内缘中心
        sendLocal(tc, EventType::MouseMove, inner.left + inner.width * 0.5f,
                  inner.top + inner.height * 0.5f);
        redraw();
        int innerRed = countColorInLocalRect(tc, inner, red);
        int innerGreen = countColorInLocalRect(tc, inner, green);
        int outerRed = countColorInLocalRect(tc, outer, red);
        int outerGreen = countColorInLocalRect(tc, outer, green);
        CHECK(innerRed > 0 && innerGreen > 0, (string(c.name) + " inner edge draws thumb+track").c_str());
        CHECK(outerRed == 0 && outerGreen == 0, (string(c.name) + " old outer edge clean").c_str());
        // 几何边界检查（内缘贴内容侧）
        SRect b = localBarRect(tc);
        switch (tc->getPosition()) {
            case TabPosition::Top:
                CHECK(feq(inner.top, b.top + b.height - 5.0f) && feq(inner.height, 5.0f), "Top inner band at bottom 5px"); break;
            case TabPosition::Bottom:
                CHECK(feq(inner.top, b.top) && feq(inner.height, 5.0f), "Bottom inner band at top 5px"); break;
            case TabPosition::Left:
                CHECK(feq(inner.left, b.left + b.width - 5.0f) && feq(inner.width, 5.0f), "Left inner band at right 5px"); break;
            case TabPosition::Right:
                CHECK(feq(inner.left, b.left) && feq(inner.width, 5.0f), "Right inner band at left 5px"); break;
        }
    }
}

void checkPressReleasePaths() {
    TabControl* tc = g_vis.get();
    SRect bar = localBarRect(tc);
    auto resetStart = [&]() {
        for (int i = 0; i < 40; ++i)
            sendLocal(tc, EventType::MouseWheel, bar.left + 30.0f, bar.top + bar.height * 0.5f, 0.0f, 10.0f);
        sendLocal(tc, EventType::MouseMove, bar.left + 20.0f, bar.top + bar.height + 20.0f);
    };
    // 1) 页签 MouseDown 后在 5px 内缘滚动条带内 MouseUp：必须复位 Pressed（检视修复）
    resetStart();
    tc->setCurrentIndex(0);
    resetStart();
    SRect t0 = tc->getTabs()[0].tabRect;
    sendLocal(tc, EventType::MouseDown, t0.left + t0.width * 0.5f, t0.top + 6.0f);
    CHECK(tc->getState() == ControlState::Pressed, "tab MouseDown enters Pressed");
    int cur = tc->getCurrentIndex();
    sendLocal(tc, EventType::MouseUp, bar.left + 100.0f, bar.top + bar.height - 2.5f);
    CHECK(tc->getState() != ControlState::Pressed, "MouseUp inside scrollbar band clears Pressed");
    CHECK(tc->getCurrentIndex() == cur, "band MouseUp does not switch tab");
    // 2) 页签 MouseDown 后在控件外 MouseUp：同样复位 Pressed
    resetStart();
    tc->setCurrentIndex(0);
    resetStart();
    t0 = tc->getTabs()[0].tabRect;
    sendLocal(tc, EventType::MouseDown, t0.left + t0.width * 0.5f, t0.top + 6.0f);
    CHECK(tc->getState() == ControlState::Pressed, "tab MouseDown enters Pressed (outside release probe)");
    SRect dr = tc->getDrawRect();
    sendLocalScreen(tc, EventType::MouseUp, dr.left - 40.0f, dr.top - 40.0f);
    CHECK(tc->getState() != ControlState::Pressed, "MouseUp outside control clears Pressed");
}

void checkScaleInner() {
    TabControl* tc = g_scale2.get();
    SRect bar = localBarRect(tc);
    SRect inner = innerBandLocal(tc);
    SRect outer = outerStripLocal(tc);
    // 逻辑内缘 5px -> 屏幕高度 10px（sy=2）
    CHECK(feq(tc->getDrawRect().width, 400.0f) && feq(tc->getDrawRect().height, 200.0f),
          "scale2 drawRect is 2x logical");
    sendLocal(tc, EventType::MouseMove, inner.left + inner.width * 0.5f,
              inner.top + inner.height * 0.5f);
    redraw();
    CHECK(countColorInLocalRect(tc, inner, kThumb) > 0 &&
          countColorInLocalRect(tc, inner, kBandTrack) > 0,
          "scale2 inner scrollbar drawn");
    CHECK(countColorInLocalRect(tc, outer, kThumb) == 0 &&
          countColorInLocalRect(tc, outer, kBandTrack) == 0,
          "scale2 old outer strip clean");
    // 逻辑坐标下 5px 命中带边界
    auto reset = [&]() {
        for (int i = 0; i < 20; ++i)
            sendLocal(tc, EventType::MouseWheel, bar.left + 20.0f, bar.top + bar.height * 0.5f, 0.0f, 10.0f);
        sendLocal(tc, EventType::MouseMove, bar.left + 20.0f, bar.top + bar.height + 20.0f);
    };
    reset();
    tc->setCurrentIndex(0);
    reset();
    SRect t1 = tc->getTabs()[1].tabRect;
    sendLocal(tc, EventType::MouseDown, t1.left + 10.0f, bar.top + bar.height - 6.0f);
    sendLocal(tc, EventType::MouseUp, t1.left + 10.0f, bar.top + bar.height - 6.0f);
    CHECK(tc->getCurrentIndex() == 1, "scale2 outside logical 5px band clicks tab");
    reset();
    tc->setCurrentIndex(0);
    reset();
    t1 = tc->getTabs()[1].tabRect;
    sendLocal(tc, EventType::MouseDown, t1.left + t1.width * 0.5f, bar.top + bar.height - 2.0f);
    sendLocal(tc, EventType::MouseUp, t1.left + t1.width * 0.5f, bar.top + bar.height - 2.0f);
    CHECK(tc->getCurrentIndex() == 0, "scale2 inside 5 logical px band consumes without switching");
}

void checkThemeNewKey() {
    // 仅验证新键可经主题通道生效、旧键不生效；放在全部像素断言之后，避免主题覆盖影响基线
    UIControlHandle tab = UICornerstone_CreateTabControl(g_uiInstance, 760.f, 690.f, 200.f, 80.f, 1.f, 1.f);
    UICornerstone_TabAddPage(g_uiInstance, tab, "A");
    const char* themeNew = R"({"styles":[{"selector":"tab-control","declarations":{"tab-scrollbar-thumb-color":"#00FF00"}}]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeNew) == 1, "ApplyTheme new key");
    UIColor out{0, 0, 0, 0};
    CHECK(UICornerstone_GetColor(g_uiInstance, tab, "tab-scrollbar-thumb-color", &out) == 1 &&
          out.r == 0 && out.g == 255 && out.b == 0, "theme new key applied to TabControl");
    const char* themeOld = R"({"styles":[{"selector":"tab-control","declarations":{"tab-indicator-color":"#0000FF"}}]})";
    UICornerstone_ApplyTheme(g_uiInstance, themeOld);
    UICornerstone_GetColor(g_uiInstance, tab, "tab-scrollbar-thumb-color", &out);
    CHECK(out.r == 0 && out.g == 255 && out.b == 0, "theme old key ignored");
}

void runChecks() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    checkPalettePixels();
    checkVisibilityStateMachine();
    checkFivePixelBoundaryAndHiddenHit();
    checkFourDirectionsInnerEdge();
    checkScaleInner();
    checkPressReleasePaths();
    runLateRenameChecks();
    checkThemeNewKey();
    printf("---- CR20261223003 style/scrollbar checks: pass=%d fail=%d ----\n", g_pass, g_fail);
}

} // namespace

class StyleScrollbarApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_tab_style_scrollbar");
        setup();
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(16, 18, 22));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (!g_done) {
            g_done = true;
            runChecks();
        }
        ++m_frames;
    }
    void onQuit() override {
        printf("---- CR20261223003 final pass=%d fail=%d ----\n", g_pass, g_fail);
    }
private:
    int m_frames = 0;
};

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<StyleScrollbarApp>(argc, argv);
}
