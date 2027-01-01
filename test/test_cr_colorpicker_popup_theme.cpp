// CR20261230003：ColorPicker 弹窗首次打开/重建/主题切换自动着色 + popup-bg 优先级
#define NOMINMAX
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "ColorPicker.h"
#include "ControlBase.h"
#include "Dialog.h"
#include "EditBox.h"
#include "Label.h"
#include "PropertyNames.h"
#include "Slider.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

struct ColorPickerTestAccess {
    static shared_ptr<Dialog> dialog(ColorPicker* cp) { return cp ? cp->m_dialog : nullptr; }
    static shared_ptr<EditBox> hex(ColorPicker* cp) { return cp ? cp->m_hexInput : nullptr; }
    static shared_ptr<Slider> sliderR(ColorPicker* cp) { return cp ? cp->m_sliderR : nullptr; }
    static shared_ptr<Control> preview(ColorPicker* cp) { return cp ? cp->m_previewSwatch : nullptr; }
    static void open(ColorPicker* cp) { if (cp) cp->openPopup(false); }
    static void close(ColorPicker* cp) { if (cp) cp->closePopup(false); }
};

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

string hx(const SColor& c) { return c.toHex(true); }

bool colorIs(Control* c, const char* prop, const char* expected) {
    if (!c) return false;
    SColor out;
    return c->getColorProperty(prop, out) && hx(out) == expected;
}

ColorPicker* cpById(const char* id) {
    return dynamic_cast<ColorPicker*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, id)));
}

int labelCountWithColor(Dialog* dlg, const char* expected) {
    int count = 0;
    if (!dlg) return 0;
    for (auto& ch : dlg->getChildren()) {
        if (auto* lbl = dynamic_cast<Label*>(ch.get())) {
            SColor c;
            if (lbl->getColorProperty(PropertyNames::kText, c) && hx(c) == expected) ++count;
        }
    }
    return count;
}

bool anyLabelDefaultGray(Dialog* dlg) {
    if (!dlg) return false;
    for (auto& ch : dlg->getChildren()) {
        if (auto* lbl = dynamic_cast<Label*>(ch.get())) {
            SColor c;
            if (lbl->getColorProperty(PropertyNames::kText, c) && hx(c) == "#DBDBDBFF") return true;
        }
    }
    return false;
}

bool assetPresetCellsIneligible(Dialog* dlg) {
    if (!dlg) return false;
    int presetCount = 0;
    for (auto& ch : dlg->getChildren()) {
        auto* impl = dynamic_cast<ControlImpl*>(ch.get());
        if (!impl) continue;
        if (dynamic_cast<Label*>(ch.get()) || dynamic_cast<EditBox*>(ch.get()) ||
            dynamic_cast<Slider*>(ch.get()) || dynamic_cast<Button*>(ch.get()) ||
            dynamic_cast<Panel*>(ch.get())) {
            // Panel children: preview swatch / closed swatch are not in dialog children except preview
            if (dynamic_cast<Panel*>(ch.get()) && !dynamic_cast<Button*>(ch.get())) {
                if (impl->isThemeEligible()) return false;   // preview swatch must be theme-ineligible
            }
            continue;
        }
        // PresetCell (private nested ControlImpl)
        ++presetCount;
        if (impl->isThemeEligible()) return false;
    }
    return presetCount > 0;
}

void runChecks() {
    const char* layout = R"({"controls":[
      {"type":"color-picker","id":"cpFallback","rect":{"x":20,"y":20,"w":160,"h":28}},
      {"type":"color-picker","id":"cpMain","rect":{"x":20,"y":60,"w":160,"h":28}},
      {"type":"color-picker","id":"cpExplicitStr","rect":{"x":20,"y":100,"w":160,"h":28},"popup-bg":"#123456FF"},
      {"type":"color-picker","id":"cpExplicitObj","rect":{"x":20,"y":140,"w":160,"h":28},"popup-bg":{"r":18,"g":52,"b":86,"a":255}}
    ]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, layout) == 1, "load color-picker layout");
    ColorPicker* fallback = cpById("cpFallback");
    ColorPicker* main = cpById("cpMain");
    ColorPicker* expStr = cpById("cpExplicitStr");
    ColorPicker* expObj = cpById("cpExplicitObj");
    CHECK(fallback && main && expStr && expObj, "all color pickers present");

    // T1: no theme fallback: original Slider dark track + default labels
    if (fallback) {
        ColorPickerTestAccess::open(fallback);
        auto dlg = ColorPickerTestAccess::dialog(fallback);
        auto sr = ColorPickerTestAccess::sliderR(fallback);
        CHECK(dlg && dlg->getVisible(), "fallback popup opened");
        CHECK(sr && hx(sr->getTrackColor()) == "#2D2D30FF", "no-theme slider dark track fallback retained");
        CHECK(anyLabelDefaultGray(dlg.get()), "no-theme labels keep default gray");
        ColorPickerTestAccess::close(fallback);
    }

    const char* themeA = R"({"styles":[
      {"selector":"dialog","declarations":{"background":"#FAFAFA","border-color":"#112233"}},
      {"selector":"button","declarations":{"background":"#DDEEFF","border-color":"#223344","text-color":"#112233"}},
      {"selector":"edit-box","declarations":{"background":"#FFFFFF","border-color":"#445566","text-color":"#112233"}},
      {"selector":"label","declarations":{"text-color":"#123456"}},
      {"selector":"slider","declarations":{"track":"#ABCDEF","track-fill":"#778899","thumb":"#AA0011","thumb-border":"#00AA22","label":"#334455"}},
      {"selector":"color-picker","declarations":{"popup-bg":"#E0E0E0"}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeA) == 1, "apply theme A");
    // T2: light theme first open
    if (main) {
        ColorPickerTestAccess::open(main);
        auto dlg = ColorPickerTestAccess::dialog(main);
        auto hex = ColorPickerTestAccess::hex(main);
        auto sr = ColorPickerTestAccess::sliderR(main);
        CHECK(dlg && dlg->getVisible(), "main popup opened");
        CHECK(dlg && colorIs(dlg.get(), PropertyNames::kBackground, "#E0E0E0FF"),
              "theme popup-bg overrides dialog background on first open");
        CHECK(dlg && colorIs(dlg->getConfirmButton().get(), PropertyNames::kBackground, "#DDEEFFFF") &&
              colorIs(dlg->getCancelButton().get(), PropertyNames::kBackground, "#DDEEFFFF"),
              "popup buttons themed on first open");
        CHECK(hex && colorIs(hex.get(), PropertyNames::kBackground, "#FFFFFFFF") &&
              colorIs(hex.get(), PropertyNames::kBorder, "#445566FF") &&
              colorIs(hex.get(), PropertyNames::kText, "#112233FF"),
              "hex edit-box themed on first open");
        CHECK(labelCountWithColor(dlg.get(), "#123456FF") >= 5 && !anyLabelDefaultGray(dlg.get()),
              "popup labels use label theme color (no default gray)");
        CHECK(sr && hx(sr->getTrackColor()) == "#ABCDEFFF" &&
              hx(sr->getTrackFillColor()) == "#778899FF" &&
              hx(sr->getThumbColor()) == "#AA0011FF" &&
              hx(sr->getThumbBorderColor()) == "#00AA22FF",
              "popup sliders themed (track/fill/thumb/border)");
        CHECK(assetPresetCellsIneligible(dlg.get()), "preset cells and preview swatch are theme-ineligible");
        ColorPickerTestAccess::close(main);
    }

    // T3: cached popup switch theme while closed -> reopen updates
    const char* themeB = R"({"styles":[
      {"selector":"dialog","declarations":{"background":"#202020","border-color":"#010203"}},
      {"selector":"button","declarations":{"background":"#334455","text-color":"#F0F0F0"}},
      {"selector":"edit-box","declarations":{"background":"#111111","border-color":"#222222","text-color":"#EEEEEE"}},
      {"selector":"label","declarations":{"text-color":"#00FF00"}},
      {"selector":"slider","declarations":{"track":"#010101","track-fill":"#020202","thumb":"#030303","thumb-border":"#040404"}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeB) == 1, "apply theme B");
    if (main) {
        ColorPickerTestAccess::open(main);
        auto dlg = ColorPickerTestAccess::dialog(main);
        auto hex = ColorPickerTestAccess::hex(main);
        auto sr = ColorPickerTestAccess::sliderR(main);
        // main previously had popup-bg from theme A -> retained per design accepted semantics
        CHECK(dlg && colorIs(dlg.get(), PropertyNames::kBackground, "#E0E0E0FF"),
              "previously declared theme popup-bg retained when theme B omits it");
        CHECK(dlg && colorIs(dlg->getConfirmButton().get(), PropertyNames::kBackground, "#334455FF"),
              "cached popup reopens with theme B button");
        CHECK(hex && colorIs(hex.get(), PropertyNames::kBackground, "#111111FF"),
              "cached popup reopens with theme B edit-box");
        CHECK(labelCountWithColor(dlg.get(), "#00FF00FF") >= 5, "cached popup reopens with theme B labels");
        CHECK(sr && hx(sr->getTrackColor()) == "#010101FF" && hx(sr->getThumbColor()) == "#030303FF",
              "cached popup reopens with theme B sliders");
        ColorPickerTestAccess::close(main);
    }

    // T4: dialog-only background for fresh picker (no popup-bg flag) created after theme B
    auto dialogOnlySp = make_shared<ColorPicker>(nullptr, SRect(20, 180, 160, 28));
    BENCH->addControl(dialogOnlySp);
    dialogOnlySp->create();
    {
        ColorPickerTestAccess::open(dialogOnlySp.get());
        auto dlg = ColorPickerTestAccess::dialog(dialogOnlySp.get());
        CHECK(dlg && colorIs(dlg.get(), PropertyNames::kBackground, "#202020FF"),
              "dialog-only theme background used when no popup-bg");
        const char* themeE1 = R"({"styles":[{"selector":"dialog","declarations":{"background":"#101010"}}]})";
        CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeE1) == 1, "open-state dialog-only theme switch");
        CHECK(dlg && colorIs(dlg.get(), PropertyNames::kBackground, "#101010FF"),
              "open-state dialog-only background updates");
        ColorPickerTestAccess::close(dialogOnlySp.get());
    }

    // T5: explicit popup-bg string/object wins over theme popup-bg + dialog bg (closed & open theme switch)
    const char* themeC = R"({"styles":[
      {"selector":"dialog","declarations":{"background":"#FAFAFA","border-color":"#112233"}},
      {"selector":"button","declarations":{"background":"#DDEEFF","text-color":"#112233"}},
      {"selector":"edit-box","declarations":{"background":"#FFFFFF","border-color":"#445566","text-color":"#112233"}},
      {"selector":"label","declarations":{"text-color":"#123456"}},
      {"selector":"color-picker","declarations":{"popup-bg":"#ABCDEF"}}
    ]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeC) == 1, "apply theme C");
    if (expStr) {
        ColorPickerTestAccess::open(expStr);
        auto dlg = ColorPickerTestAccess::dialog(expStr);
        CHECK(dlg && colorIs(dlg.get(), PropertyNames::kBackground, "#123456FF"),
              "layout explicit popup-bg string wins over theme");
        ColorPickerTestAccess::close(expStr);
    }
    if (expObj) {
        ColorPickerTestAccess::open(expObj);
        auto dlg = ColorPickerTestAccess::dialog(expObj);
        CHECK(dlg && colorIs(dlg.get(), PropertyNames::kBackground, "#123456FF"),
              "layout explicit popup-bg object wins over theme");
        ColorPickerTestAccess::close(expObj);
    }
    // 主题-only popup-bg（无显式）：dialogOnly 控件在 themeC 下取 popup-bg
    {
        ColorPickerTestAccess::open(dialogOnlySp.get());
        auto dlgT = ColorPickerTestAccess::dialog(dialogOnlySp.get());
        CHECK(dlgT && colorIs(dlgT.get(), PropertyNames::kBackground, "#ABCDEFFF"),
              "theme-only popup-bg used when no explicit popup-bg");
        ColorPickerTestAccess::close(dialogOnlySp.get());
    }
    // Open-state theme switch with explicit popup-bg + dialog background
    if (expStr) {
        ColorPickerTestAccess::open(expStr);
        const char* themeD = R"({"styles":[
          {"selector":"dialog","declarations":{"background":"#222222"}},
          {"selector":"color-picker","declarations":{"popup-bg":"#333333"}},
          {"selector":"button","declarations":{"background":"#AABBCC"}},
          {"selector":"edit-box","declarations":{"background":"#010203"}},
          {"selector":"label","declarations":{"text-color":"#654321"}}
        ]})";
        CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeD) == 1, "open-state apply theme D");
        auto dlg = ColorPickerTestAccess::dialog(expStr);
        CHECK(dlg && colorIs(dlg.get(), PropertyNames::kBackground, "#123456FF"),
              "open-state theme switch keeps internal explicit popup-bg");
        CHECK(dlg && colorIs(dlg->getConfirmButton().get(), PropertyNames::kBackground, "#AABBCCFF"),
              "open-state theme switch updates dialog children");
        // T6: recreatePopupContent after setPresetLayout still themed
        if (expStr) expStr->setPresetLayout(2, 2);
        auto dlg2 = ColorPickerTestAccess::dialog(expStr);
        auto hex = ColorPickerTestAccess::hex(expStr);
        CHECK(dlg2 && colorIs(dlg2.get(), PropertyNames::kBackground, "#123456FF") &&
              colorIs(hex.get(), PropertyNames::kBackground, "#010203FF") &&
              labelCountWithColor(dlg2.get(), "#654321FF") >= 5,
              "recreated popup content remains themed and explicit popup-bg kept");
        ColorPickerTestAccess::close(expStr);
    }

    printf("== CR20261230003 colorpicker popup theme checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class CpThemeApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_colorpicker_popup_theme"); return true; }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(16, 18, 22));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        ++g_frame;
        if (g_frame == 3 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {
        printf("---- CR20261230003 final pass=%d fail=%d ----\n", g_pass, g_fail);
    }
};

} // namespace

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<CpThemeApp>(argc, argv);
}
