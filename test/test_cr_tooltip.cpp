// CR20261127004：实例级截断文本 Tooltip（TreeView/Label + 总开关）
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Label.h"
#include "ListView.h"
#include "Dialog.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "Tooltip.h"
#include "TreeView.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;
shared_ptr<TreeView> g_tree;
shared_ptr<Label> g_label;
shared_ptr<Label> g_expandLabel;
shared_ptr<ListView> g_list;
shared_ptr<Popup> g_popup;

void setup() {
    UICornerstone_SetTooltipDelay(g_uiInstance, 0);
    UICornerstone_SetTooltipMaxWidth(g_uiInstance, 200.0f);

    g_tree = make_shared<TreeView>(nullptr, SRect(20, 20, 320, 240));
    g_tree->setRowHeight(24.0f);
    g_tree->setLabelWidth(100.0f);
    g_tree->setIndentWidth(12.0f);
    g_tree->setFontSize(18);
    g_tree->setItems({makeNode("long", "这是一个很长很长的树节点标签，应该被裁切并显示 Tooltip。", true)});
    BENCH->addControl(g_tree);
    g_tree->create();
    g_tree->setLabelWidth(100.0f);

    g_label = make_shared<Label>(nullptr, SRect(20, 280, 100, 24));
    g_label->setFontSize(18);
    g_label->setEnableExpand(false);
    g_label->setCaption("这是一个很长很长、会被截断的独立 Label 文本。");
    BENCH->addControl(g_label);
    g_label->create();

    g_expandLabel = make_shared<Label>(nullptr, SRect(20, 310, 100, 24));
    g_expandLabel->setFontSize(18);
    g_expandLabel->setCaption("这是一个很长很长、但 expand=true 会完整溢出的 Label。");
    BENCH->addControl(g_expandLabel);
    g_expandLabel->create();

    g_list = make_shared<ListView>(nullptr, SRect(20, 350, 320, 120));
    g_list->setRowHeight(24.0f);
    g_list->setHeaderHeight(24.0f);
    g_list->setColumns({{"这是一个很长很长很长的列头标题，用于验证列头截断提示", 60.0f, false, nullptr, {}}});
    g_list->addRow("lr", {"这是一个很长很长很长的单元格文本，用于验证单元格截断提示"});
    BENCH->addControl(g_list);
    g_list->create();
}

void runChecks() {
    auto* tip = g_uiInstance ? g_uiInstance->tooltip.get() : nullptr;
    CHECK(tip != nullptr, "tooltip manager exists");
    if (!tip) return;

#ifdef _DEBUG
    // 鼠标悬停 TreeView 长标签：delay=0，draw 后应显示
    SRect tr = g_tree->getDrawRect();
    UICornerstone_Debug_SetMousePosition(g_uiInstance, tr.left + 24.0f, tr.top + 10.0f);
    BENCH->draw();
    CHECK(tip->isVisible(), "TreeView truncated label shows tooltip");
    CHECK(tip->getVisibleText().find("很长") != string::npos, "tooltip text is full label");
    CHECK(tip->getOverlayRect().width > 0.0f && tip->getOverlayRect().height > 0.0f,
          "tooltip overlay has size");

    // 关闭总开关
    CHECK(UICornerstone_SetTooltipEnabled(g_uiInstance, 0) == 1, "SetTooltipEnabled 0");
    BENCH->draw();
    CHECK(!tip->isVisible(), "disabled tooltip hidden");
    int en = -1;
    CHECK(UICornerstone_GetTooltipEnabled(g_uiInstance, &en) == 1 && en == 0,
          "GetTooltipEnabled 0");
    CHECK(UICornerstone_SetTooltipEnabled(g_uiInstance, 1) == 1, "SetTooltipEnabled 1");

    // 独立 Label（expand=false）截断提示
    SRect lr = g_label->getDrawRect();
    UICornerstone_Debug_SetMousePosition(g_uiInstance, lr.left + 10.0f, lr.top + 10.0f);
    BENCH->draw();
    CHECK(tip->isVisible(), "Label expand=false truncated shows tooltip");
    CHECK(tip->getVisibleText().find("独立") != string::npos, "Label tooltip full text");

    // expand=true 且无祖先裁剪：不登记（评审问题 3）
    SRect er = g_expandLabel->getDrawRect();
    UICornerstone_Debug_SetMousePosition(g_uiInstance, er.left + 10.0f, er.top + 10.0f);
    BENCH->draw();
    CHECK(!tip->isVisible(), "expand=true overflow does not show tooltip");

    // ListView 单元格截断
    SRect listRect = g_list->getDrawRect();
    UICornerstone_Debug_SetMousePosition(g_uiInstance, listRect.left + 16.0f, listRect.top + 24.0f + 12.0f);
    BENCH->draw();
    CHECK(tip->isVisible() && tip->getVisibleText().find("单元格") != string::npos,
          "ListView cell truncation shows tooltip");

    // Popup 空白区遮挡：弹层覆盖后，下层 TreeView 不弹
    g_popup = make_shared<Popup>(nullptr, SRect(0, 0, 500, 500));
    g_popup->setContext(g_uiInstance);
    g_popup->setNormalStateBGColor(SColor(60, 60, 65, 255));
    g_popup->setAbsolute(SRect(0, 0, 500, 500));
    g_popup->create();
    g_popup->open();
    UICornerstone_Debug_SetMousePosition(g_uiInstance, tr.left + 24.0f, tr.top + 10.0f);
    BENCH->draw();
    CHECK(!tip->isVisible(), "popup blank area occludes lower tooltip");
    g_popup->close();

#endif

    // 非截断文本不弹：鼠标移到空区域
    UICornerstone_Debug_SetMousePosition(g_uiInstance, 5.0f, 5.0f);
    BENCH->draw();
    CHECK(!tip->isVisible(), "no tooltip when mouse leaves");

    // 配置读回/非法值
    int delay = -1;
    CHECK(UICornerstone_GetTooltipDelay(g_uiInstance, &delay) == 1 && delay == 0, "delay readback");
    CHECK(UICornerstone_SetTooltipDelay(g_uiInstance, -1) == 0, "negative delay rejected");
    float mw = 0;
    CHECK(UICornerstone_GetTooltipMaxWidth(g_uiInstance, &mw) == 1 && std::fabs(mw - 200.0f) < 0.01f,
          "max width readback");
    CHECK(UICornerstone_SetTooltipMaxWidth(g_uiInstance, 10.0f) == 0, "small max width rejected");
    CHECK(UICornerstone_DismissTooltip(g_uiInstance) == 1, "DismissTooltip accepted");

    printf("---- CR20261127004 tooltip: pass=%d fail=%d ----\n", g_pass, g_fail);
}
} // namespace

class TooltipApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_tooltip");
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

int main(int argc, char* argv[]) {
    return TestRunMain<TooltipApp>(argc, argv);
}
