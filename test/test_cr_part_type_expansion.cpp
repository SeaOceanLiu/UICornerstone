// CR20261215001/15002：叶 part 类型扩展与 Button alignment。
#include <cstdio>
#include <memory>
#include <string>

#include "Button.h"
#include "Bench.h"
#include "ControlBase.h"
#include "PlatformUtils.h"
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

ControlImpl* ctl(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<ControlImpl*>(static_cast<Control*>(h)) : nullptr;
}

bool colorIs(ControlImpl* c, const char* prop, const char* expected) {
    SColor out(0, 0, 0, 0);
    return c && c->getColorProperty(prop, out) && hx(out) == expected;
}

string strOf(ControlImpl* c, const char* prop) {
    const char* out = nullptr;
    return (c && c->getStringProperty(prop, out) && out) ? string(out) : string();
}

string enumOf(ControlImpl* c, const char* prop) {
    const char* out = nullptr;
    return (c && c->getEnumProperty(prop, out) && out) ? string(out) : string();
}

bool boolOf(ControlImpl* c, const char* prop) {
    int v = 0;
    return c && c->getBoolProperty(prop, v) && v != 0;
}

int intOf(ControlImpl* c, const char* prop) {
    int v = 0;
    c ? (void)c->getIntProperty(prop, v) : (void)0;
    return v;
}

float floatOf(ControlImpl* c, const char* prop) {
    float v = 0.0f;
    c ? (void)c->getFloatProperty(prop, v) : (void)0;
    return v;
}

void runChecks() {
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "layouts/cr_part_type_expansion.json").c_str()) == 1,
          "P1 part type expansion layout load");

    auto* chk = ctl("t1__chk");
    auto* edit = ctl("t1__edit");
    auto* img = ctl("t1__img");
    auto* ani = ctl("t1__ani");
    auto* shp = ctl("t1__shp");
    auto* sld = ctl("t1__sld");
    auto* nud = ctl("t1__nud");
    auto* cmb = ctl("t1__cmb");
    auto* txt = ctl("t1__txt");
    auto* prg = ctl("t1__prg");
    auto* cp = ctl("t1__cp");
    auto* btn = dynamic_cast<Button*>(ctl("t1__btn"));
    auto* btnPlain = dynamic_cast<Button*>(ctl("t1__btnPlain"));
    CHECK(chk && edit && img && ani && shp && sld && nud && cmb && txt && prg && cp && btn && btnPlain,
          "P2 all 11 leaf types + buttons present");

    CHECK(strOf(chk, PropertyNames::kCaption) == "Check2" &&
          enumOf(chk, PropertyNames::kCheckState) == "checked" &&
          colorIs(chk, PropertyNames::kCheck, "#112233FF") &&
          colorIs(chk, PropertyNames::kBoxBorder, "#445566FF") &&
          enumOf(chk, PropertyNames::kCheckBoxStyle) == "cross" &&
          enumOf(chk, PropertyNames::kLayout) == "text-left" &&
          enumOf(chk, PropertyNames::kVerticalAlign) == "top" &&
          floatOf(chk, PropertyNames::kSizeRatio) > 1.19f &&
          colorIs(chk, PropertyNames::kBackground, "#101010FF"),
          "P3 check-box fields");

    CHECK(strOf(edit, PropertyNames::kTextContent) == "hello" &&
          boolOf(edit, PropertyNames::kPasswordMode) &&
          intOf(edit, PropertyNames::kPasswordChar) == '#' &&
          enumOf(edit, PropertyNames::kAlign) == "mid-right" &&
          colorIs(edit, PropertyNames::kText, "#EEEEEEFF") &&
          intOf(edit, PropertyNames::kFontSize) == 13,
          "P4 edit-box fields + password-char char");

    CHECK(intOf(img, PropertyNames::kAlpha) == 128 &&
          enumOf(img, PropertyNames::kScaleType) == "fit-center" &&
          boolOf(img, PropertyNames::kMatchParentRect) &&
          colorIs(img, PropertyNames::kBackground, "#121212FF"),
          "P5 image fields");
    CHECK(boolOf(ani, PropertyNames::kPlaying) == false &&
          colorIs(ani, PropertyNames::kBackground, "#131313FF"),
          "P6 animation fields");

    CHECK(enumOf(shp, PropertyNames::kShape) == "circle" &&
          colorIs(shp, PropertyNames::kFill, "#224466FF") &&
          colorIs(shp, PropertyNames::kStroke, "#335577FF") &&
          floatOf(shp, PropertyNames::kLineWidthProp) > 2.49f &&
          floatOf(shp, PropertyNames::kRingWidth) > 1.49f &&
          boolOf(shp, PropertyNames::kClipShape),
          "P7 shape fields");

    CHECK(floatOf(sld, PropertyNames::kValue) > 41.9f &&
          floatOf(sld, PropertyNames::kTickInterval) > 4.9f &&
          floatOf(sld, PropertyNames::kTickLength) > 7.9f &&
          floatOf(sld, PropertyNames::kTrackThickness) > 2.9f &&
          intOf(sld, PropertyNames::kLabelFontSize) == 14 &&
          enumOf(sld, PropertyNames::kThumbShape) == "circle" &&
          enumOf(sld, PropertyNames::kSliderStyle) == "vertical" &&
          colorIs(sld, PropertyNames::kTrack, "#556677FF") &&
          colorIs(sld, PropertyNames::kTick, "#AABBCCFF") &&
          colorIs(sld, PropertyNames::kThumbHover, "#99AABBFF") &&
          colorIs(sld, PropertyNames::kBorder, "#CCDDEEFF"),
          "P8 slider fields + runtimeKey/color strings");

    CHECK(floatOf(nud, PropertyNames::kValue) > 6.9f &&
          floatOf(nud, PropertyNames::kStep) > 1.9f &&
          intOf(nud, PropertyNames::kDecimals) == 2 &&
          floatOf(nud, PropertyNames::kButtonWidth) > 21.9f &&
          colorIs(nud, PropertyNames::kBackground, "#161616FF"),
          "P9 numeric-up-down fields");

    CHECK(strOf(cmb, PropertyNames::kTextContent) == "item" &&
          boolOf(cmb, PropertyNames::kEditable) &&
          intOf(cmb, PropertyNames::kSelectedIndex) == 0 &&
          floatOf(cmb, PropertyNames::kArrowWidth) > 17.9f &&
          intOf(cmb, PropertyNames::kMaxVisibleItems) == 6 &&
          enumOf(cmb, PropertyNames::kAlign) == "mid-left",
          "P10 combo-box fields");

    void* txtBar = nullptr;
    auto* txtBarImpl = (txt && txt->getPtrProperty(PropertyNames::kScrollBarProp, txtBar) && txtBar)
        ? dynamic_cast<ControlImpl*>(static_cast<Control*>(txtBar)) : nullptr;
    CHECK(strOf(txt, PropertyNames::kTextContent) == "multi" &&
          boolOf(txt, PropertyNames::kAutoScroll) &&
          boolOf(txt, PropertyNames::kWordWrap) &&
          intOf(txt, PropertyNames::kLineHeight) == 18 &&
          enumOf(txt, PropertyNames::kAlign) == "top-left" &&
          txtBarImpl && floatOf(txtBarImpl, PropertyNames::kThickness) > 15.9f,
          "P11 text-area fields + managed scrollbar default 16");

    SColor prgBg(0, 0, 0, 0), prgFg(0, 0, 0, 0);
    if (prg) {
        prg->getColorProperty(PropertyNames::kBackground, prgBg);
        prg->getColorProperty(PropertyNames::kProgress, prgFg);
    }
    CHECK(floatOf(prg, PropertyNames::kValue) > 59.9f &&
          enumOf(prg, PropertyNames::kTextMode) == "custom" &&
          strOf(prg, PropertyNames::kCustomText) == "Custom" &&
          colorIs(prg, PropertyNames::kBackground, "#181818FF") &&
          colorIs(prg, PropertyNames::kProgress, "#FF8800FF"),
          "P12 progress-bar fields + text-mode precedence");

    CHECK(strOf(cp, PropertyNames::kColor) == "#112233FF" &&
          intOf(cp, PropertyNames::kClosedFontSize) == 11 &&
          colorIs(cp, PropertyNames::kClosedText, "#ABCDEFFF") &&
          colorIs(cp, PropertyNames::kPopupBG, "#202020FF"),
          "P13 color-picker fields + runtimeKey closed-text");

    CHECK(btn && enumOf(btn, PropertyNames::kAlign) == "top-center",
          "P14 button explicit alignment");
    CHECK(btnPlain && enumOf(btnPlain, PropertyNames::kAlign) == "mid-right",
          "P15 button adopts caption-label alignment (B5)");

    // Button 空 caption 先设 alignment，再创建 caption 仍保持。
    if (btn) {
        btn->setCaption("");
        btn->setEnumProperty(PropertyNames::kAlign, "bottom-left");
        btn->setCaption("Later");
        CHECK(enumOf(btn, PropertyNames::kAlign) == "bottom-left",
              "P16 button alignment survives lazy caption creation");
    }

    // 根 recreate 后注册表字段仍生效。
    auto* root = ctl("t1");
    if (root) {
        root->setContext(root->getContext());
        g_uiInstance->flushNestedPartReapply();
        CHECK(colorIs(ctl("t1__sld"), PropertyNames::kTrack, "#556677FF") &&
              enumOf(ctl("t1__btn"), PropertyNames::kAlign) == "bottom-left",
              "P17 root recreate replays new-type/button fields");
    }

    // 主题晚应用保留新类型显式字段。
    CHECK(UICornerstone_ApplyTheme(
              g_uiInstance,
              "{\"styles\":[{\"selector\":\"*\",\"declarations\":"
              "{\"colors\":{\"background\":{\"normal\":\"#000000FF\"}}}}]}") == 1,
          "P18 runtime theme applied");
    CHECK(colorIs(ctl("t1__chk"), PropertyNames::kBackground, "#101010FF") &&
          colorIs(ctl("t1__sld"), PropertyNames::kTrack, "#556677FF"),
          "P19 late theme keeps explicit new-type fields");

    // Button 真正无 caption Label 的 lazy-create 路径。
    {
        auto lazy = make_shared<Button>(nullptr, SRect(10, 10, 100, 30));
        BENCH->addControl(lazy);
        lazy->create();
        CHECK(lazy->getCaptionLabel() == nullptr,
              "P20 button has no caption label before caption set");
        CHECK(lazy->setEnumProperty(PropertyNames::kAlign, "bottom-left") == 1,
              "P21 button alignment set before caption label");
        lazy->setCaption("Lazy");
        CHECK(lazy->getCaptionLabel() != nullptr &&
              enumOf(lazy.get(), PropertyNames::kAlign) == "bottom-left",
              "P22 button lazy caption adopts cached alignment");
    }

    // password-char 空串重置 * / image 互斥运行期整 part 预检 skip。
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "assets/cr_part_extra.json").c_str()) == 1,
          "P23 extra part layout loads");
    CHECK(ctl("x__e") && intOf(ctl("x__e"), PropertyNames::kPasswordChar) == '*',
          "P24 password-char empty resets to *");
    CHECK(ctl("x__i") && intOf(ctl("x__i"), PropertyNames::kAlpha) != 77,
          "P25 image conflict precheck skips whole part");

    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "assets/cr_part_conflict.json").c_str()) == 1,
          "P26 checkbox conflict layout loads without validator");
    CHECK(enumOf(ctl("a__chk"), PropertyNames::kCheckState) == "indeterminate",
          "P27 check-state wins over checked at runtime");

    printf("== CR20261215001/15002 part type expansion: pass=%d fail=%d ==\n",
           g_pass, g_fail);
    fflush(stdout);
}

class PartTypeExpansionApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_part_type_expansion");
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
    return TestRunMain<PartTypeExpansionApp>(argc, argv);
}
