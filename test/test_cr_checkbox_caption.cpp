// CR20261212001：CheckBox 解析期 caption 可见性与 caption-label 字体优先级
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "CheckBox.h"
#include "Label.h"
#include "PlatformUtils.h"
#include "PropertyNames.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {

int g_pass = 0;
int g_fail = 0;

#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

string hx(const SColor& c) { return c.toHex(true); }

CheckBox* checkBox(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<CheckBox*>(static_cast<Control*>(h)) : nullptr;
}

Label* captionOf(CheckBox* cb) {
    return cb ? cb->getCaption().get() : nullptr;
}

bool captionVisible(CheckBox* cb) {
    Label* cap = captionOf(cb);
    return cap && cap->isCreated() && cap->getVisible();
}

void runChecks() {
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "layouts/cr_checkbox_caption.json").c_str()) == 1,
          "C1 load checkbox caption layout");

    CheckBox* repro = checkBox("cbRepro");
    Label* cap = captionOf(repro);
    CHECK(repro && cap, "C2 caption handle present");
    CHECK(captionVisible(repro), "C3 caption created and visible");
    if (repro && cap) {
        CHECK(cap->getCaption() == u8"复选框", "C4 caption text");
        CHECK(cap->getFontSize() > 0 && cap->getFontSize() == (int)repro->getCaptionSize(),
              "C4b caption font-size");
        SColor c;
        CHECK(cap->getColorProperty(PropertyNames::kText, c) && hx(c) == "#333333FF",
              "C5 caption text color");
        CHECK(cap->getLineHeight() > 0, "C6 caption line-height positive");
        CHECK(cap->getHotRect().width > 0.0f, "C6b caption hot rect positive");
    }

    CheckBox* empty = checkBox("cbEmpty");
    Label* emptyCap = captionOf(empty);
    CHECK(empty && emptyCap && emptyCap->getCaption().empty(), "C7 empty caption text");
    CHECK(emptyCap && emptyCap->getLineHeight() > 0, "C7b empty caption line-height positive");
    if (emptyCap) {
        CHECK(emptyCap->getVisible() == true, "C7c empty caption built like normal create");
    }

    CheckBox* checked = checkBox("cbChecked");
    Label* checkedCap = captionOf(checked);
    CHECK(checked && checked->getCheckState() == CheckState::Checked, "C8 checked state");
    if (checkedCap) {
        SColor c;
        CHECK(checkedCap->getColorProperty(PropertyNames::kText, c) && hx(c) == "#445566FF",
              "C8b checked caption color");
    }

    CheckBox* emb = checkBox("cbEmbedded");
    Label* embCap = captionOf(emb);
    CHECK(embCap && embCap->getCaption() == "InnerCb", "C9 caption-label inner caption");
    if (embCap) {
        CHECK(embCap->getFontName() == FontName::MapleMono_NF_CN_Regular,
              "C9b caption-label inner font.name");
        CHECK(embCap->getFontSize() == 18, "C9c caption-label inner font.size");
        SColor c;
        CHECK(embCap->getColorProperty(PropertyNames::kText, c) && hx(c) == "#0000FFFF",
              "C9d caption-label inner color");
    }

    CheckBox* prioSize = checkBox("cbPrioritySize");
    Label* prioSizeCap = captionOf(prioSize);
    CHECK(prioSizeCap && prioSizeCap->getFontSize() == 18,
          "C9e top-level font-size vs inner font.size inner wins");
    CHECK(captionVisible(prioSize), "C9f priority-size caption visible");

    CheckBox* prioName = checkBox("cbPriorityName");
    Label* prioNameCap = captionOf(prioName);
    CHECK(prioNameCap && prioNameCap->getFontName() == FontName::HarmonyOS_Sans_SC_Regular,
          "C9g top-level font.name vs inner font.name inner wins");

    CheckBox* parentInherit = checkBox("cbParentInherit");
    Label* parentCap = captionOf(parentInherit);
    CHECK(parentCap && parentCap->getFontSize() == 18,
          "C9h parent font-size inheritance + inner font.size inner wins");
    CHECK(captionVisible(parentInherit), "C9i parent-inherit caption visible");

    CheckBox* hidden = checkBox("cbHidden");
    CHECK(hidden && hidden->getVisible() == false, "C11 visible:false host preserved");

    CheckBox* tail = checkBox("cbTailPriority");
    Label* tailCap = captionOf(tail);
    CHECK(tailCap && tailCap->getFontSize() == 18,
          "C12a last-root inner font.size wins");
    CHECK(captionVisible(tail), "C12a last-root caption visible");

    // C10：根控件 recreate 后 caption 仍可见，内嵌字体仍保持
    auto* rootMain = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "rootMain"));
    auto* rootTail = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "rootTail"));
    CHECK(rootMain && rootTail, "C10 roots found");
    if (rootMain) rootMain->setContext(rootMain->getContext());
    if (rootTail) rootTail->setContext(rootTail->getContext());
    CHECK(captionVisible(repro), "C10b caption visible after root recreate");
    Label* prioAfter = captionOf(prioSize);
    CHECK(prioAfter && prioAfter->getFontSize() == 18,
          "C10c inner font survives root recreate");
    Label* parentAfter = captionOf(parentInherit);
    CHECK(parentAfter && parentAfter->getFontSize() == 18,
          "C10d parent-inherit inner font survives root recreate");

    // C13：以正常创建的同 layout CheckBox 为对齐基线，不硬编码 TextLeft 概念值。
    auto baseLeft = make_shared<CheckBox>(nullptr, SRect(600, 220, 160, 30));
    baseLeft->setLayout(CheckBoxLayout::TextLeft);
    BENCH->addControl(baseLeft);
    auto baseRight = make_shared<CheckBox>(nullptr, SRect(600, 260, 160, 30));
    baseRight->setLayout(CheckBoxLayout::TextRight);
    BENCH->addControl(baseRight);

    Label* baseLeftCap = captionOf(baseLeft.get());
    Label* baseRightCap = captionOf(baseRight.get());
    Label* leftCap = captionOf(checkBox("cbTextLeft"));
    Label* rightCap = captionOf(checkBox("cbTextRight"));
    CHECK(baseLeftCap && leftCap &&
          leftCap->getAlignmentMode() == baseLeftCap->getAlignmentMode(),
          "C13 TextLeft alignment matches normal-create baseline");
    CHECK(baseRightCap && rightCap &&
          rightCap->getAlignmentMode() == baseRightCap->getAlignmentMode(),
          "C13b TextRight alignment matches normal-create baseline");

    Label* explicitCap = captionOf(checkBox("cbAlignExplicit"));
    CHECK(explicitCap && explicitCap->getAlignmentMode() == AlignmentMode::AM_CENTER,
          "C13c explicit caption-label alignment preserved");

    printf("== CR20261212001 checkbox caption: pass=%d fail=%d ==\n", g_pass, g_fail);
    fflush(stdout);
}

class CheckBoxCaptionApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_checkbox_caption");
        BENCH->setOnInitial([](shared_ptr<Bench>) { runChecks(); });
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<CheckBoxCaptionApp>(argc, argv);
}
