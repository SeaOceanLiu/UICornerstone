// CR20261214003/14004：组件模板根 $root 与 Panel 叶 part。
#include <cstdio>
#include <memory>
#include <string>

#include "Button.h"
#include "Panel.h"
#include "PartTypeRegistry.h"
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

Panel* panel(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<Panel*>(static_cast<Control*>(h)) : nullptr;
}

Button* button(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<Button*>(static_cast<Control*>(h)) : nullptr;
}

SColor colorOf(Panel* p, const char* prop) {
    SColor c(0, 0, 0, 0);
    if (p) p->getColorProperty(prop, c);
    return c;
}

float floatOf(Panel* p, const char* prop) {
    float v = 0.0f;
    if (p) p->getFloatProperty(prop, v);
    return v;
}

bool borderVisible(Panel* p) {
    int v = 0;
    return p && p->getBoolProperty(PropertyNames::kBorderVisible, v) && v != 0;
}

void runChecks() {
    CHECK(UICornerstone_LoadLayoutFromFile(
              g_uiInstance,
              (Platform::GetBasePath() + "layouts/cr_component_root_panel.json").c_str()) == 1,
          "R1 root/panel part layout load");

    {
        std::string perr;
        CHECK(PartTypeRegistry::selfCheck(&perr),
              "R1b part-types registry self-check");
        const PartTypeSpec* panelSpec = PartTypeRegistry::find("panel");
        CHECK(panelSpec && panelSpec->root && panelSpec->child &&
              PartTypeRegistry::hasField(*panelSpec, "box-shadow") &&
              PartTypeRegistry::hasField(*panelSpec, "colors"),
              "R1c registry panel spec root/child/fields");
    }

    Panel* a1 = panel("a1");
    Panel* a1bg = panel("a1__bg");
    Button* a1btn = button("a1__btn");
    Panel* a2 = panel("a2");
    Panel* a2bg = panel("a2__bg");
    Panel* b1A = panel("b1__inst_A");
    Panel* b1Abg = panel("b1__inst_A__bg");
    CHECK(a1 && a1bg && a1btn && a2 && a2bg && b1A && b1Abg,
          "R2 root/panel targets present");
    if (!a1 || !a1bg || !a1btn || !a2 || !a2bg || !b1A || !b1Abg) return;

    CHECK(hx(colorOf(a1, PropertyNames::kBackground)) == "#112233FF" &&
          hx(colorOf(a1, PropertyNames::kStateHover)) == "#AABBCCFF" &&
          hx(colorOf(a1, PropertyNames::kStatePressed)) == "#DDEEFFFF" &&
          hx(colorOf(a1, PropertyNames::kStateDisabled)) == "#010203FF" &&
          borderVisible(a1),
          "R3 root panel four-state colors + border");
    CHECK(hx(colorOf(a1, PropertyNames::kBoxShadowColor)) == "#123456FF" &&
          floatOf(a1, PropertyNames::kBoxShadowOffsetX) == 2.0f &&
          floatOf(a1, PropertyNames::kBoxShadowOffsetY) == 3.0f &&
          floatOf(a1, PropertyNames::kBoxShadowRadius) == 4.0f &&
          floatOf(a1, PropertyNames::kBoxShadowSpread) == 1.0f,
          "R4 root panel box-shadow applied");

    CHECK(hx(colorOf(a1bg, PropertyNames::kBackground)) == "#445566FF" &&
          hx(colorOf(a1bg, PropertyNames::kStateHover)) == "#445566FF" &&
          borderVisible(a1bg),
          "R5 child panel colors.background.normal only + hover fallback + border");
    CHECK(hx(colorOf(a1bg, PropertyNames::kBoxShadowColor)) != "#999999FF" &&
          hx(colorOf(a1bg, PropertyNames::kBoxShadowColorHover)) == "#00FF00FF",
          "R6 child panel box-shadow.hover only applied");
    CHECK(hx(a1btn->getBackgroundStateColor().getNormal()) == "#7788AAFF",
          "R7 direct child button part applied");

    CHECK(hx(colorOf(a2, PropertyNames::kBackground)) == "#222222FF" &&
          hx(colorOf(a2, PropertyNames::kBoxShadowColor)) == "#654321FF" &&
          hx(colorOf(a2bg, PropertyNames::kBackground)) == "#99AABBFF",
          "R8 second instance isolation");
    CHECK(hx(colorOf(a1, PropertyNames::kBackground)) == "#112233FF",
          "R9 first instance unaffected by second");

    CHECK(hx(colorOf(b1A, PropertyNames::kBackground)) == "#556677FF" &&
          borderVisible(b1A) &&
          hx(colorOf(b1Abg, PropertyNames::kBackground)) == "#AABBCCFF",
          "R10 B->A nested root part + child panel part");

    // 根 recreate / detach-reattach / id reindex
    a1->setContext(a1->getContext());
    g_uiInstance->flushNestedPartReapply();
    CHECK(hx(colorOf(a1, PropertyNames::kBackground)) == "#112233FF" &&
          hx(colorOf(a1bg, PropertyNames::kBackground)) == "#445566FF" &&
          hx(a1btn->getBackgroundStateColor().getNormal()) == "#7788AAFF",
          "R11 root recreate replays root/child parts");

    auto* host = dynamic_cast<Panel*>(static_cast<Control*>(
        UICornerstone_FindControl(g_uiInstance, "host")));
    if (host) {
        shared_ptr<Control> holder;
        for (const auto& child : host->getChildren())
            if (child.get() == static_cast<Control*>(a1)) { holder = child; break; }
        if (holder) {
            host->removeControl(holder);
            g_uiInstance->flushNestedPartReapply();
            host->addControl(holder);
            g_uiInstance->flushNestedPartReapply();
            CHECK(hx(colorOf(a1, PropertyNames::kBackground)) == "#112233FF" &&
                  hx(colorOf(a1bg, PropertyNames::kBackground)) == "#445566FF",
                  "R12 root detach/reattach replays root/child parts");
        }
    }

    UICornerstone_SetControlId(g_uiInstance,
                               reinterpret_cast<UIControlHandle>(static_cast<Control*>(a1)),
                               "a1_renamed");
    a1->setColorProperty(PropertyNames::kBackground, SColor(0, 0, 0, 255));
    g_uiInstance->flushNestedPartReapply();
    CHECK(UICornerstone_FindControl(g_uiInstance, "a1_renamed") ==
              reinterpret_cast<UIControlHandle>(static_cast<Control*>(a1)),
          "R13 root id renamed and reindexed");
    CHECK(hx(colorOf(a1, PropertyNames::kBackground)) == "#112233FF" &&
          hx(colorOf(a1, PropertyNames::kBoxShadowColor)) == "#123456FF",
          "R14 root id rename reindex replays root part");

    // 运行期防护（LoadLayout 可能先于 validator）：warn + skip，不崩溃。
    CHECK(UICornerstone_LoadLayout(g_uiInstance,
              R"JSON({"components":{"A":{"template":{"type":"panel","rect":{"x":0,"y":0,"w":100,"h":80}},
              "parts":{"root":{"id":"$root","schema":"panel","include":["colors"]}}}},
              "controls":[{"type":"A","id":"a","rect":{"x":0,"y":0,"w":100,"h":80},
              "parts":{"root":{"parts":{}}}}]})JSON") == 1,
          "R15 root part value contains parts: load does not crash");
    Panel* badRoot = panel("a");
    CHECK(badRoot && hx(colorOf(badRoot, PropertyNames::kBackground)) != "#112233FF",
          "R16 root part value contains parts: skipped");

    CHECK(UICornerstone_LoadLayout(g_uiInstance,
              R"JSON({"components":{"A":{"template":{"type":"panel","rect":{"x":0,"y":0,"w":100,"h":80}},
              "parts":{"root":{"id":"$root","schema":"button","include":["colors"]}}}},
              "controls":[{"type":"A","id":"a","rect":{"x":0,"y":0,"w":100,"h":80},
              "parts":{"root":{"colors":{"background":{"normal":"#112233FF"}}}}}]})JSON") == 1,
          "R17 root non-panel schema: load does not crash");
    badRoot = panel("a");
    CHECK(badRoot && hx(colorOf(badRoot, PropertyNames::kBackground)) != "#112233FF",
          "R18 root non-panel schema: skipped");

    CHECK(UICornerstone_LoadLayout(g_uiInstance,
              R"JSON({"components":{"A":{"template":{"type":"button","rect":{"x":0,"y":0,"w":100,"h":40},"caption":"X"},
              "parts":{"root":{"id":"$root","schema":"panel","include":["colors"]}}}},
              "controls":[{"type":"A","id":"a","rect":{"x":0,"y":0,"w":100,"h":40},
              "parts":{"root":{"colors":{"background":{"normal":"#112233FF"}}}}}]})JSON") == 1,
          "R19 template root non-panel: load does not crash");
    CHECK(UICornerstone_FindControl(g_uiInstance, "a") != nullptr,
          "R20 template root non-panel: skipped without crash");

    CHECK(UICornerstone_LoadLayout(g_uiInstance,
              R"JSON({"controls":[{"type":"panel","id":"$root","rect":{"x":0,"y":0,"w":100,"h":80}}]})JSON") == 1,
          "R21 ordinary canvas id $root stays compatible");
    CHECK(UICornerstone_FindControl(g_uiInstance, "$root") != nullptr,
          "R22 ordinary canvas id $root found");

    printf("== CR20261214003 component root/panel parts: pass=%d fail=%d ==\n",
           g_pass, g_fail);
    fflush(stdout);
}

class ComponentRootPanelApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_component_root_panel");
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
    return TestRunMain<ComponentRootPanelApp>(argc, argv);
}
