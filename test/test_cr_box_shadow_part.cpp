// CR20261214002：组件部件 box-shadow 对象运行期应用。
#include <cstdio>
#include <memory>
#include <string>

#include "Button.h"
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

Button* button(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<Button*>(static_cast<Control*>(h)) : nullptr;
}

SColor colorOf(Button* b, const char* prop) {
    SColor c(0, 0, 0, 0);
    if (b) b->getColorProperty(prop, c);
    return c;
}

float floatOf(Button* b, const char* prop) {
    float v = 0.0f;
    if (b) b->getFloatProperty(prop, v);
    return v;
}

void runChecks() {
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "layouts/cr_component_box_shadow.json").c_str()) == 1,
          "B1 box-shadow part layout load");

    Button* all = button("box__all");
    Button* colorOnly = button("box__colorOnly");
    Button* exHover = button("box__exHover");
    Button* none = button("box__none");
    CHECK(all && colorOnly && exHover && none, "B2 box-shadow part targets present");
    if (!all || !colorOnly || !exHover || !none) return;

    CHECK(hx(colorOf(all, PropertyNames::kBoxShadowColor)) == "#112233FF" &&
          floatOf(all, PropertyNames::kBoxShadowOffsetX) == 2.0f &&
          floatOf(all, PropertyNames::kBoxShadowOffsetY) == 3.0f &&
          floatOf(all, PropertyNames::kBoxShadowRadius) == 4.0f &&
          floatOf(all, PropertyNames::kBoxShadowSpread) == 1.0f,
          "B3 normal box-shadow five fields applied");
    CHECK(hx(colorOf(all, PropertyNames::kBoxShadowColorHover)) == "#AABBCCFF" &&
          hx(colorOf(all, PropertyNames::kBoxShadowColorPressed)) == "#DDEEFFFF" &&
          hx(colorOf(all, PropertyNames::kBoxShadowColorDisabled)) == "#010203FF",
          "B4 box-shadow three-state colors applied");
    CHECK(floatOf(all, PropertyNames::kBoxShadowOffsetXHover) == 2.0f,
          "B5 hover missing field falls back to normal");

    CHECK(hx(colorOf(colorOnly, PropertyNames::kBoxShadowColor)) == "#445566FF",
          "B6 include box-shadow.color applies color");
    CHECK(floatOf(colorOnly, PropertyNames::kBoxShadowOffsetX) == 0.0f &&
          floatOf(colorOnly, PropertyNames::kBoxShadowOffsetY) == 0.0f &&
          floatOf(colorOnly, PropertyNames::kBoxShadowRadius) == 0.0f &&
          floatOf(colorOnly, PropertyNames::kBoxShadowSpread) == 0.0f,
          "B7 include box-shadow.color skips other fields");

    CHECK(hx(colorOf(exHover, PropertyNames::kBoxShadowColor)) == "#778899FF" &&
          floatOf(exHover, PropertyNames::kBoxShadowOffsetX) == 3.0f,
          "B8 exclude box-shadow.hover keeps normal fields");
    CHECK(hx(colorOf(exHover, PropertyNames::kBoxShadowColorHover)) == "#778899FF",
          "B9 exclude box-shadow.hover skips hover and falls back normal");
    CHECK(hx(colorOf(exHover, PropertyNames::kBoxShadowColorPressed)) == "#00FF00FF",
          "B10 exclude box-shadow.hover keeps pressed");

    CHECK(hx(colorOf(none, PropertyNames::kBoxShadowColor)) != "#999999FF" &&
          floatOf(none, PropertyNames::kBoxShadowOffsetX) != 5.0f,
          "B11 no allowed box-shadow path silently skips object");

    for (int i = 0; i < 3; ++i) g_uiInstance->flushNestedPartReapply();
    CHECK(hx(colorOf(all, PropertyNames::kBoxShadowColor)) == "#112233FF" &&
          floatOf(all, PropertyNames::kBoxShadowOffsetX) == 2.0f,
          "B12 repeated flush keeps box-shadow stable");

    CHECK(UICornerstone_ApplyTheme(
              g_uiInstance,
              "{\"styles\":[{\"selector\":\"button\",\"declarations\":"
              "{\"box-shadow\":{\"color\":\"#FF00FFFF\",\"offset-x\":9}}}]}") == 1,
          "B13 runtime theme applied");
    CHECK(hx(colorOf(all, PropertyNames::kBoxShadowColor)) == "#112233FF" &&
          floatOf(all, PropertyNames::kBoxShadowOffsetX) == 2.0f,
          "B14 late theme does not override explicit box-shadow part");

    printf("== CR20261214002 component box-shadow: pass=%d fail=%d ==\n",
           g_pass, g_fail);
    fflush(stdout);
}

class ComponentBoxShadowApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_box_shadow_part");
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
    return TestRunMain<ComponentBoxShadowApp>(argc, argv);
}
