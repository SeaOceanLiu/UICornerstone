// ============================================================================
// test_cr_listview_header_clip.cpp -- CR20261229002 ListView 表头/数据裁剪像素探针
// ============================================================================
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "EventTypes.h"
#include "ListView.h"
#include "Panel.h"
#include "RenderDevice.h"
#include "Shape.h"
#include "Label.h"
#include "Tooltip.h"
#include "UIContext.h"
#include "UICornerstoneAPI.h"
#include "PropertyNames.h"
#include "TestInstance.h"
#include "TestUtils.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; TestUtil::log("OK   %s", msg); } \
         else      { ++g_fail; TestUtil::log("FAIL %s", msg); } } while (0)

const SColor kHeaderBg(200, 30, 30, 255);
const SColor kRowBg(30, 180, 70, 255);
const SColor kSelectedBg(40, 80, 220, 255);
const SColor kHoverBg(20, 200, 210, 255);
const SColor kRowText(210, 40, 210, 255);
const SColor kGridColor(55, 55, 62, 255);

uint32_t packColor(SColor c) {
    return (uint32_t(c.alphaByte()) << 24) | (uint32_t(c.blueByte()) << 16) |
           (uint32_t(c.greenByte()) << 8) | uint32_t(c.redByte());
}

shared_ptr<ListView> g_lv;
shared_ptr<Panel> g_host;
shared_ptr<Shape> g_rowShape;
shared_ptr<Shape> g_colIcon;
shared_ptr<Label> g_tipLabel;
vector<uint32_t> g_pixels;
int g_pw = 0, g_ph = 0;
int g_phase = 0;
bool g_done = false;

constexpr int kPhaseCount = 13;
constexpr float kListW = 260.0f;
constexpr float kListH = 160.0f;

void wheelScroll(float sy) {
    SRect dr = g_lv->getDrawRect();
    UIEvent ue;
    memset(&ue, 0, sizeof(ue));
    ue.type = UI_EVENT_MOUSE_WHEEL;
    *reinterpret_cast<float*>(ue.data) = sy;
    *reinterpret_cast<float*>(ue.data + 4) = dr.left + 30.0f;
    *reinterpret_cast<float*>(ue.data + 8) = dr.top + 60.0f;
    UICornerstone_PushUIEvent(g_uiInstance, &ue);
    UICornerstone_ProcessEvents(g_uiInstance);
    BENCH->eventLoopEntry();
}

void hoverRowAt(float localX, float localY) {
    SRect dr = g_lv->getDrawRect();
    auto ev = make_shared<Event>(EventType::MouseMove);
    ev->mousePos = { dr.left + localX, dr.top + localY };
    g_lv->handleEvent(ev);
    BENCH->update();
}

void resetBase() {
    g_lv->setScale(1.0f, 1.0f);
    g_lv->setRect(SRect(20.0f, 20.0f, kListW, kListH));
    g_lv->setMode(ListView::Mode::Multi);
    g_lv->setRowHeight(24.0f);
    g_lv->setHeaderHeight(26.0f);
    g_lv->setGridlines(false);
    g_lv->setHorizontalGridlines(false);
    g_lv->setHoverHighlight(true);
    g_lv->setSelectedRow(-1);
    g_lv->setColumnWidth(0, 100.0f);
    g_lv->setColumnWidth(1, 100.0f);
    g_lv->setColumnTitle(0, "");
    g_lv->setColumnTitle(1, "");
    g_lv->setColumnLeadingControl(0, nullptr);
    g_lv->setColumnLeadingControl(1, nullptr);
    for (int i = 0; i < g_lv->getRowCount(); ++i) {
        g_lv->setRowLeadingControl(i, nullptr);
        auto& row = g_lv->getRow(i);
        row.hasStyle = true;
        row.style.bgColor = StateColor(kRowBg, kRowBg, kRowBg, kRowBg);
        row.style.textColor = StateColor(kRowText, kRowText, kRowText, kRowText);
        row.style.borderVisible = false;
        row.style.shadowEnabled = false;
        row.style.disabled = false;
    }
    g_lv->setColorProperty(PropertyNames::kHeaderBackground, kHeaderBg);
    g_lv->setColorProperty(PropertyNames::kHeaderText, SColor(250, 250, 250, 255));
    g_lv->setColorProperty(PropertyNames::kTreeSelected, kSelectedBg);
    g_lv->setColorProperty(PropertyNames::kTreeHover, kHoverBg);
    wheelScroll(100.0f);   // clamp to top (offset=0)
}

void grab() {
    SRect dr = g_lv->getDrawRect();
    g_pw = (int)std::lround(dr.width);
    g_ph = (int)std::lround(dr.height);
    g_pixels.assign((size_t)g_pw * (size_t)g_ph, 0);
    RenderDevice* rd = BENCH->getRenderDevice();
    if (!rd || g_pw <= 0 || g_ph <= 0) return;
    rd->flush();
    rd->readPixels(g_pixels.data(), SRect(dr.left, dr.top, (float)g_pw, (float)g_ph));
}

uint32_t px(int x, int y) {
    if (x < 0 || y < 0 || x >= g_pw || y >= g_ph) return 0;
    return g_pixels[(size_t)y * (size_t)g_pw + (size_t)x];
}

bool headerHasColor(uint32_t color, int xMax, int y0, int y1) {
    for (int y = y0; y < y1; ++y)
        for (int x = 0; x < xMax; ++x)
            if (px(x, y) == color) return true;
    return false;
}

// 分隔线预期位于右缘 x=width-1；±2px 搜索适配三后端 1px 线栅格化/坐标取整差异
int findDividerX(int expected, int y, uint32_t lineColor) {
    for (int dx = 0; dx <= 2; ++dx) {
        if (px(expected + dx, y) == lineColor) return expected + dx;
        if (px(expected - dx, y) == lineColor) return expected - dx;
    }
    return expected;
}

void preparePhase(int p) {
    resetBase();
    switch (p) {
        case 0:   // 26px + 0.5 行滚动 + 网格/选中/跨边界
            g_lv->setGridlines(true);
            g_lv->setHorizontalGridlines(true);
            wheelScroll(-0.5f);   // 36px
            break;
        case 1: { // 26px 正向滚动与 0 向上 clamp
            wheelScroll(-1.0f);   // 72
            wheelScroll(+0.5f);   // 36
            break;
        }
        case 2: { // 26px 选中/hover 跨表头边界（无行样式）
            for (int i = 0; i < g_lv->getRowCount(); ++i) g_lv->getRow(i).hasStyle = false;
            g_lv->setSelectedRow(0);
            wheelScroll(-0.5f);
            hoverRowAt(20.0f, 30.0f);   // row1 hover
            break;
        }
        case 3:   // 1px 表头（标题/槽跳过、分隔线满高）
            g_lv->setHeaderHeight(1.0f);
            g_lv->setColumnTitle(0, "TITLE");
            g_lv->setColumnTitle(1, "TITLE2");
            wheelScroll(-0.5f);
            break;
        case 4:   // 0px 无表头：数据从 y=0，命中 y=0 为 row0
            g_lv->setHeaderHeight(0.0f);
            g_lv->getRow(0).hasStyle = false;
            g_lv->setSelectedRow(0);
            break;
        case 5:   // 行子控件跨表头边界裁剪
            g_lv->setRowLeadingControl(0, g_rowShape);
            wheelScroll(-0.25f);   // 18px
            break;
        case 6:   // xScale=yScale=2：表头 52px，数据从 52px
            g_lv->setRect(SRect(20.0f, 20.0f, 130.0f, 80.0f));
            g_lv->setScale(2.0f, 2.0f);
            break;
        case 7:   // 非等比缩放：列头标题起点按 sx 对齐（不与槽重叠）
            g_lv->setRect(SRect(20.0f, 20.0f, 130.0f, kListH));
            g_lv->setScale(2.0f, 1.0f);
            g_lv->setHeaderHeight(52.0f);
            g_lv->setColumnLeadingControl(0, g_colIcon);
            g_lv->setColumnTitle(0, "I");
            g_lv->setColumnTitle(1, "");
            break;
        case 8:   // tooltip：行子控件候选按 dataClip 裁剪（Debug）
            g_lv->setRowLeadingControl(0, g_tipLabel);
            g_lv->setColumnTitle(0, "");
            g_lv->setColumnTitle(1, "");
            g_lv->setColumnWidth(0, 100.0f);
            g_lv->setColumnWidth(1, 100.0f);
            wheelScroll(-0.25f);
            UICornerstone_Debug_SetMousePosition(g_uiInstance, g_lv->getDrawRect().left + 10.0f,
                                                  g_lv->getDrawRect().top + 18.0f);
            break;
        case 9:   // tooltip：列头截断候选按 headerClip 登记（Debug）
            g_lv->setColumnWidth(0, 60.0f);
            g_lv->setColumnTitle(0, "Very Long Header Title For Tooltip");
            UICornerstone_Debug_SetMousePosition(g_uiInstance, g_lv->getDrawRect().left + 10.0f,
                                                  g_lv->getDrawRect().top + 10.0f);
            break;
        case 10:  // header-height > 控件高：表头裁剪到控件高、数据区不显示
            g_lv->setHeaderHeight(300.0f);
            break;
        case 11:  // 正向滚动从 0 clamp 为 0（选中首行保持可见）
            g_lv->getRow(0).hasStyle = false;
            g_lv->setSelectedRow(0);
            wheelScroll(+0.5f);
            break;
        case 12:  // 末行越界 clamp 到 vMax（12*24 - (160-26) = 154）
            wheelScroll(-4.0f);
            break;
        default: break;
    }
}

void verifyPhase(int p) {
    grab();
    CHECK(g_pw > 0 && g_ph > 0, "CR29002 pixel buffer captured");
    if (g_pw <= 0 || g_ph <= 0) return;
    const uint32_t red = packColor(kHeaderBg);
    const uint32_t green = packColor(kRowBg);
    const uint32_t blue = packColor(kSelectedBg);
    const uint32_t cyan = packColor(kHoverBg);
    const uint32_t magenta = packColor(kRowText);
    const uint32_t grid = packColor(kGridColor);
    switch (p) {
        case 0: {
            CHECK(px(10, 0) == red && px(10, 25) == red, "CR29002 26px header background at top/bottom");
            const int divX0 = findDividerX(99, 10, grid);
            CHECK(px(divX0, 2) == grid && px(divX0, 23) == grid,
                  "CR29002 26px divider interior uses gridline color");
            CHECK(!headerHasColor(green, 199, 0, 26) &&
                  !headerHasColor(blue, 199, 0, 26) &&
                  !headerHasColor(cyan, 199, 0, 26) &&
                  !headerHasColor(magenta, 199, 0, 26),
                  "CR29002 26px header has no row/selected/hover/text pixels");
            CHECK(px(divX0, 0) == red && px(divX0, 1) == red && px(divX0, 25) == red,
                  "CR29002 26px divider x top/bottom are header background");
            CHECK(px(90, 26) == green, "CR29002 26px data begins at y=26");
            break;
        }
        case 1:
            CHECK(px(90, 26) == green && px(90, 0) == red &&
                  g_lv->hitTestRow(26.0f) == 1 && g_lv->hitTestRow(37.0f) == 1 &&
                  g_lv->hitTestRow(38.0f) == 2,
                  "CR29002 positive wheel scroll +0.5 returns 36px/hitTest boundaries and header clean");
            break;
        case 2:
            CHECK(!headerHasColor(blue, 199, 0, 26) &&
                  !headerHasColor(cyan, 199, 0, 26) &&
                  !headerHasColor(green, 199, 0, 26),
                  "CR29002 selected/hover crossing boundary clipped out of header");
            CHECK(px(90, 28) == cyan, "CR29002 hover row visible in dataClip");
            break;
        case 3: {
            CHECK(px(10, 0) == red || px(10, 0) == grid, "CR29002 1px header pixel is header band");
            CHECK(!headerHasColor(green, 199, 0, 1) &&
                  !headerHasColor(magenta, 199, 0, 1),
                  "CR29002 1px header has no row/text leakage");
            bool hasWhite = false;
            for (int x = 0; x < 199; ++x) {
                uint32_t c = px(x, 0);
                int r = c & 0xFF, g = (c >> 8) & 0xFF, b = (c >> 16) & 0xFF;
                if (r > 200 && g > 200 && b > 200) hasWhite = true;
            }
            CHECK(!hasWhite, "CR29002 1px header skips title pixels");
            bool divOk[2] = {false, false};
            bool divNoData = true;
            for (int bi = 0; bi < 2; ++bi) {
                const int base = (bi == 0) ? 99 : 199;
                for (int x = base - 1; x <= base + 1; ++x) {
                    uint32_t c = px(x, 0);
                    if (c == green || c == blue || c == cyan || c == magenta) divNoData = false;
                    if (c == grid) divOk[bi] = true;
                }
            }
            CHECK(divNoData, "CR29002 1px divider x columns contain no data colors");
            CHECK(divOk[0] && divOk[1], "CR29002 1px divider draws grid within header band");
            CHECK(px(90, 1) == green, "CR29002 1px data begins at y=1");
            break;
        }
        case 4:
            CHECK(px(90, 0) == blue, "CR29002 0 header data row at y=0");
            CHECK(px(99, 0) != grid, "CR29002 0 header no divider line at y=0");
            CHECK(g_lv->hitTestRow(0.0f) == 0, "CR29002 0 header hitTestRow(0)==0");
            wheelScroll(-0.5f);
            BENCH->draw();
            grab();
            CHECK(px(90, 0) == green, "CR29002 0 header wheel-scroll still draws data from y=0");
            break;
        case 5:
            CHECK(px(10, 18) == red && px(10, 25) == red,
                  "CR29002 row child clipped out of header region");
            CHECK(px(10, 26) == packColor(SColor(40, 120, 240, 255)),
                  "CR29002 row child visible only in dataClip");
            break;
        case 6: {
            CHECK(px(10, 51) == red && px(10, 52) == green,
                  "CR29002 scale 2x header 52px/data starts 52px");
            const int divX6 = findDividerX(199, 20, grid);
            CHECK(px(divX6, 20) == grid, "CR29002 scale 2x header divider scaled");
            break;
        }
        case 7: {
            // 非等比缩放：蓝色槽右缘约 x=100；白色标题起点应在槽右侧
            bool titleToRight = false;
            for (int y = 0; y < 52 && !titleToRight; ++y) {
                for (int x = 104; x < 199; ++x) {
                    uint32_t c = px(x, y);
                    int r = c & 0xFF, g = (c >> 8) & 0xFF, b = (c >> 16) & 0xFF;
                    if (r > 180 && g > 180 && b > 180) { titleToRight = true; break; }
                }
            }
            CHECK(titleToRight, "CR29002 non-uniform scale title starts right of icon slot");
            CHECK(px(20, 20) == packColor(SColor(40, 120, 240, 255)),
                  "CR29002 non-uniform scale icon slot pixel visible");
            break;
        }
        case 10:
            CHECK(px(10, 0) == red && px(10, g_ph - 1) == red,
                  "CR29002 header taller than control clips to control height");
            CHECK(!headerHasColor(green, 199, 0, g_ph) &&
                  !headerHasColor(blue, 199, 0, g_ph) &&
                  !headerHasColor(cyan, 199, 0, g_ph) &&
                  !headerHasColor(magenta, 199, 0, g_ph),
                  "CR29002 header taller than control leaks no data pixels");
            CHECK(g_lv->hitTestRow(50.0f) == -1,
                  "CR29002 header taller than control hitTestRow negative");
            break;
        case 11:
            CHECK(px(90, 25) == red && px(90, 26) == blue,
                  "CR29002 positive wheel at top clamps to 0");
            CHECK(g_lv->hitTestRow(26.0f) == 0,
                  "CR29002 positive wheel top clamp hitTestRow 0");
            break;
        case 12:
            CHECK(px(90, 25) == red && px(90, 26) == green && px(90, g_ph - 1) == green,
                  "CR29002 bottom scroll clamp fills dataClip below header");
            CHECK(g_lv->hitTestRow(26.0f) == 6 && g_lv->hitTestRow(39.0f) == 6 &&
                  g_lv->hitTestRow(40.0f) == 7,
                  "CR29002 bottom scroll clamps to vMax (154px)");
            break;
#ifdef _DEBUG
        case 8: {
            auto* tip = g_uiInstance ? g_uiInstance->tooltip.get() : nullptr;
            CHECK(tip != nullptr, "CR29002 tooltip manager exists");
            if (tip) {
                CHECK(!tip->isVisible(), "CR29002 row child tooltip suppressed when pointer in header");
                UICornerstone_Debug_SetMousePosition(g_uiInstance, g_lv->getDrawRect().left + 10.0f,
                                                      g_lv->getDrawRect().top + 27.0f);
                BENCH->draw();
                CHECK(tip->isVisible() && tip->getVisibleText() == "rowtip",
                      "CR29002 row child tooltip visible when pointer in dataClip");
            }
            break;
        }
        case 9: {
            auto* tip = g_uiInstance ? g_uiInstance->tooltip.get() : nullptr;
            if (tip) {
                CHECK(tip->isVisible() &&
                      tip->getVisibleText().find("Very Long Header") != string::npos,
                      "CR29002 header truncated title tooltip visible in headerClip");
                UICornerstone_Debug_SetMousePosition(g_uiInstance, g_lv->getDrawRect().left + 150.0f,
                                                      g_lv->getDrawRect().top + 40.0f);
                BENCH->draw();
                CHECK(!tip->isVisible(), "CR29002 header tooltip hidden outside headerClip");
            }
            break;
        }
#endif
        default: break;
    }
}

void setup() {
    UICornerstone_SetTooltipDelay(g_uiInstance, 0);
    UICornerstone_SetTooltipMaxWidth(g_uiInstance, 240.0f);
    g_host = make_shared<Panel>(nullptr, SRect(0, 0, 1400, 900));
    g_host->setContext(g_uiInstance);
    BENCH->addControl(g_host);
    g_lv = make_shared<ListView>(nullptr, SRect(20.0f, 20.0f, kListW, kListH));
    g_lv->addColumn("", 100.0f);
    g_lv->addColumn("", 100.0f);
    for (int i = 0; i < 12; ++i) g_lv->addRow("r" + std::to_string(i), {"MMMMM", "MMMMM"});
    g_host->addControl(g_lv);
    g_lv->setContext(g_uiInstance);
    g_lv->create();

    g_rowShape = make_shared<Shape>(nullptr, SRect(0, 0, 12, 12));
    g_rowShape->setShape(ShapeType::FilledRect);
    g_rowShape->setFillColor(SColor(40, 120, 240, 255));

    g_colIcon = make_shared<Shape>(nullptr, SRect(0, 0, 12, 12));
    g_colIcon->setShape(ShapeType::FilledRect);
    g_colIcon->setFillColor(SColor(40, 120, 240, 255));

    g_tipLabel = make_shared<Label>(nullptr, SRect(0, 0, 20, 12));
    g_tipLabel->setCaption("");
    g_tipLabel->setStringProperty(PropertyNames::kTooltip, "rowtip");
}
} // namespace

class HeaderClipApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_listview_header_clip");
        setup();
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
    }
    void onRender() override {
        RenderDevice* rd = GET_RENDERDEVICE;
        if (!rd) return;
        if (!g_done) {
            preparePhase(g_phase);
            rd->setDrawColor(SColor(15, 15, 18, 255));
            rd->clear();
            BENCH->draw();
            verifyPhase(g_phase);
            ++g_phase;
            if (g_phase >= kPhaseCount) {
                g_done = true;
                TestUtil::log("---- CR20261229002 pixel probe: pass=%d fail=%d ----", g_pass, g_fail);
                UIEvent ue; memset(&ue, 0, sizeof(ue)); ue.type = UI_EVENT_WINDOW_CLOSE;
                UICornerstone_PushUIEvent(g_uiInstance, &ue);
            }
        } else {
            rd->setDrawColor(SColor(15, 15, 18, 255));
            rd->clear();
            BENCH->draw();
        }
    }
    void onQuit() override { TestUtil::log("CR20261229002 pixel probe quit"); }
};

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<HeaderClipApp>(argc, argv);
}
