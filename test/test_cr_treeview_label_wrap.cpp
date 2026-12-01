// CR20261127005：TreeView label-wrap / label-wrap-max-lines / 行高与编辑器
#include <cmath>
#include <cstdio>
#include <memory>
#include <limits>
#include <string>

#include "Bench.h"
#include "EditBox.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "TreeView.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;
shared_ptr<EditBox> g_editor;   // 借用编辑器须活过 TreeView 检查

shared_ptr<TreeNode> node(const string& id, const string& label) {
    return makeNode(id, label, true);
}

void runChecks() {
    // T1：wrap 关闭，行高保持基础值
    auto tv = make_shared<TreeView>(nullptr, SRect(20, 20, 360, 300));
    tv->setRowHeight(24.0f);
    tv->setLabelWidth(100.0f);
    tv->setIndentWidth(12.0f);
    tv->setFontSize(18);
    const string longLabel = "这是一个很长的节点标签，用于验证自动换行和行高计算。"
                             "这里再补充一段更长的说明文字，确保在较窄标签列下超过三行。"
                             "第三段继续延长，覆盖不同后端的字体度量差异。";
    tv->setItems({node("n1", "短标签"), node("n2", longLabel)});
    BENCH->addControl(tv);
    tv->create();
    tv->setLabelWidth(100.0f);   // 字体就绪后重算
    SRect r1{}, r2{};
    CHECK(tv->getNodeRect("n1", r1) && tv->getNodeRect("n2", r2), "T1 getNodeRect");
    CHECK(std::fabs(r1.height - 24.0f) < 0.01f && std::fabs(r2.height - 24.0f) < 0.01f,
          "T1 wrap=false keeps base row height");

    // T2/T4：wrap 开启，长标签行高增长；固定列
    tv->setLabelWrap(true);
    tv->setLabelWidth(100.0f);
    CHECK(tv->getNodeRect("n2", r2), "T2 getNodeRect wrapped");
    CHECK(r2.height > 24.0f, "T2 long label grows row height");
    CHECK(tv->getLabelWrap() && tv->getLabelWrapMaxLines() == 0, "T2 defaults wrap/maxLines");
    SRect shortWrap{};
    CHECK(tv->getNodeRect("n1", shortWrap), "T2 single-line getNodeRect");
    CHECK(std::fabs(shortWrap.height - 24.0f) < 0.01f,
          "T2 single-line wrap does not add pad");

    // T3：列宽增大后行高不增（重新换行）
    float h100 = r2.height;
    tv->setLabelWidth(180.0f);
    CHECK(tv->getNodeRect("n2", r2), "T3 getNodeRect width=180");
    CHECK(r2.height <= h100 + 0.01f, "T3 wider label column does not increase row height");
    CHECK(r2.height > 24.0f, "T3 long label still wraps at 180");

    // T17：max-lines 上限
    tv->setLabelWidth(100.0f);
    tv->setLabelWrapMaxLines(3);
    CHECK(tv->getLabelWrapMaxLines() == 3, "T17 set maxLines 3");
    SRect rMax{};
    CHECK(tv->getNodeRect("n2", rMax), "T17 getNodeRect maxLines");
    CHECK(rMax.height < h100 - 0.01f, "T17 maxLines=3 caps row height");
    tv->setLabelWrapMaxLines(0);
    CHECK(tv->getLabelWrapMaxLines() == 0, "T17 maxLines reset 0");

    // T2b：pad/gap 多行公式与单行不变
    tv->setLabelWrapMaxLines(2);
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapPadY, 0.0f) == 1, "T2b pad 0");
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapLineGap, 0.0f) == 1, "T2b gap 0");
    SRect h0{};
    CHECK(tv->getNodeRect("n2", h0), "T2b getNodeRect h0");
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapPadY, 3.0f) == 1, "T2b pad 3");
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapLineGap, 3.0f) == 1, "T2b gap 3");
    SRect h3{};
    CHECK(tv->getNodeRect("n2", h3), "T2b getNodeRect h3");
    CHECK(std::fabs((h3.height - h0.height) - 9.0f) < 0.01f,
          "T2b 2-line pad/gap formula delta = 9");
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapPadY, 1.0f) == 1, "T2b pad 1");
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapLineGap, 2.0f) == 1, "T2b gap 2");
    SRect h12{};
    CHECK(tv->getNodeRect("n2", h12), "T2b getNodeRect h12");
    CHECK(std::fabs((h12.height - h0.height) - 4.0f) < 0.01f,
          "T2b 2-line pad1/gap2 formula delta = 4");
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapPadY,
          std::numeric_limits<float>::quiet_NaN()) == 0, "T2b NaN rejected");
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapLineGap,
          std::numeric_limits<float>::infinity()) == 0, "T2b Inf rejected");
    float padOld = 0; tv->getFloatProperty(PropertyNames::kLabelWrapPadY, padOld);
    CHECK(std::fabs(padOld - 1.0f) < 0.01f, "T2b rejected values keep old pad");
    CHECK(tv->setFloatProperty(PropertyNames::kLabelWrapPadY, -5.0f) == 1, "T2b negative pad accepted");
    tv->getFloatProperty(PropertyNames::kLabelWrapPadY, padOld);
    CHECK(std::fabs(padOld) < 0.01f, "T2b negative pad clamps to 0");
    tv->setLabelWrapMaxLines(0);

    // T8：label-width=0 跟随控件宽；resize 后重算
    tv->setLabelWidth(0.0f);
    SRect beforeR{};
    CHECK(tv->getNodeRect("n2", beforeR), "T8 getNodeRect auto width");
    tv->setRect(SRect(20, 20, 240, 300));
    SRect afterR{};
    CHECK(tv->getNodeRect("n2", afterR), "T8 getNodeRect after resize");
    CHECK(afterR.height >= beforeR.height - 0.01f ||
          afterR.height > 24.0f, "T8 resize keeps wrap metrics valid");

    // T9：编辑器整行垂直居中
    g_editor = make_shared<EditBox>(nullptr, SRect(0, 0, 120, 24));
    tv->setNodeEditorControl("n2", g_editor.get());
    tv->setNodeEditorLayout("n2", 120.0f, 6.0f);
    tv->setLabelWidth(140.0f);
    tv->draw();   // layoutRowEditor
    SRect rr{};
    SRect er = g_editor->getRect();
    CHECK(tv->getNodeRect("n2", rr), "T9 getNodeRect editor row");
    CHECK(std::fabs((er.top + er.height * 0.5f) - (rr.top + rr.height * 0.5f)) < 1.0f,
          "T9 editor vertically centered in full row");

    // T16：C ABI 属性通道
    CHECK(tv->setBoolProperty(PropertyNames::kLabelWrap, 0) == 1, "T16 SetBool label-wrap");
    int bv = -1;
    CHECK(tv->getBoolProperty(PropertyNames::kLabelWrap, bv) == 1 && bv == 0,
          "T16 GetBool label-wrap");
    CHECK(tv->setIntProperty(PropertyNames::kLabelWrapMaxLines, 4) == 1, "T16 SetInt max-lines");
    int iv = -1;
    CHECK(tv->getIntProperty(PropertyNames::kLabelWrapMaxLines, iv) == 1 && iv == 4,
          "T16 GetInt max-lines");

    printf("---- CR20261127005 treeview label wrap: pass=%d fail=%d ----\n", g_pass, g_fail);
}
} // namespace

class TreeViewWrapApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_treeview_label_wrap");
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
    return TestRunMain<TreeViewWrapApp>(argc, argv);
}
