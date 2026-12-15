// CR20261211002：Dialog/ConfirmPopup confirm-button/cancel-button part
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
#include "Dialog.h"
#include "Label.h"
#include "PlatformUtils.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool g_done = false;
int g_frame = 0;

string hx(const SColor& c) { return c.toHex(true); }

ConfirmPopup* cp(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<ConfirmPopup*>(static_cast<Control*>(h)) : nullptr;
}
Dialog* dlg(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<Dialog*>(static_cast<Control*>(h)) : nullptr;
}

const char* kLayout = R"({"controls":[
 {"type":"confirm-popup","id":"cpD","rect":{"x":20,"y":20,"w":320,"h":180},
  "confirm-button":{"text":"OK","rect":{"x":20,"y":130,"w":90,"h":26},
    "colors":{"background":{"normal":"#112233FF","hover":"#223344FF","pressed":"#334455FF","disabled":"#445566FF"},
              "text":{"normal":"#FFEE00FF"}},
    "font":{"name":"maplemono-nf-cn-regular","size":18,"style":["bold","italic"]},
    "border-visible":false}},
 {"type":"dialog","id":"dlgD","rect":{"x":380,"y":20,"w":320,"h":180},
  "confirm-button":{"text":"Yes","rect":{"x":200,"y":130,"w":90,"h":26},
    "colors":{"background":{"normal":"#AA0000FF"},"text":{"normal":"#FFFFFF00"}}},
  "cancel-button":{"text":"No","rect":{"x":100,"y":130,"w":90,"h":26},
    "colors":{"background":{"normal":"#00AA00FF"},"text":{"normal":"#000000FF"}}}}
]})";

void runChecks() {
    CHECK(UICornerstone_LoadLayout(g_uiInstance, kLayout) == 1, "D1 load dialog fixtures");

    ConfirmPopup* p = cp("cpD");
    CHECK(p != nullptr, "D1b ConfirmPopup found");
    if (p) {
        auto b = p->getConfirmButton();
        CHECK(b != nullptr, "D1c confirm-button exists");
        if (b) {
            auto bg = b->getBackgroundStateColor();
            CHECK(hx(bg.getNormal()) == "#112233FF" && hx(bg.getHover()) == "#223344FF" &&
                  hx(bg.getPressed()) == "#334455FF" && hx(bg.getDisabled()) == "#445566FF",
                  "D1d ConfirmPopup colors");
            CHECK(b->getCaption() == "OK", "D1e ConfirmPopup text");
            CHECK(b->getCaptionSize() == 18, "D1f ConfirmPopup font-size");
            CHECK(b->getCaptionLabel() && b->getCaptionLabel()->GetFontStyle() == 3,
                  "D1g Button font.style bits");
            CHECK(!b->getBorderVisible(), "D1h border-visible");
            CHECK(b->getRect().left == 20 && b->getRect().top == 130 &&
                  b->getRect().width == 90 && b->getRect().height == 26,
                  "D1i rect applied");
        }
        void* cancel = nullptr;
        CHECK(UICornerstone_GetPtr(g_uiInstance, static_cast<Control*>(p), "cancel-button", &cancel) == 0,
              "D1j ConfirmPopup has no cancel-button");
    }

    Dialog* d = dlg("dlgD");
    CHECK(d != nullptr, "D2 Dialog found");
    if (d) {
        auto cb = d->getConfirmButton();
        auto xb = d->getCancelButton();
        CHECK(cb && xb, "D2b both buttons");
        if (cb && xb) {
            CHECK(hx(cb->getBackgroundStateColor().getNormal()) == "#AA0000FF",
                  "D2c confirm color");
            CHECK(hx(xb->getBackgroundStateColor().getNormal()) == "#00AA00FF",
                  "D2d cancel color");
            CHECK(cb->getRect().left == 200 && xb->getRect().left == 100,
                  "D2e explicit rects before open");
        }
        d->open();
        if (cb) CHECK(cb->getRect().left == 200 && cb->getRect().top == 130,
                      "D2f confirm rect survives open/layout");
        if (xb) CHECK(xb->getRect().left == 100 && xb->getRect().top == 130,
                      "D2g cancel rect survives open/layout");
        d->recreateButtons();
        cb = d->getConfirmButton();
        xb = d->getCancelButton();
        if (cb) CHECK(cb->getRect().left == 200 && hx(cb->getBackgroundStateColor().getNormal()) == "#AA0000FF",
                      "D2h confirm survives recreateButtons");
        if (xb) CHECK(xb->getRect().left == 100 && hx(xb->getBackgroundStateColor().getNormal()) == "#00AA00FF",
                      "D2i cancel survives recreateButtons");
        // D4：ColorPicker 的 removeAllControls()+recreateButtons() 路径
        d->removeAllControls();
        d->recreateButtons();
        cb = d->getConfirmButton();
        xb = d->getCancelButton();
        if (cb) CHECK(cb->getRect().left == 200 && hx(cb->getBackgroundStateColor().getNormal()) == "#AA0000FF",
                      "D4 confirm survives removeAllControls/recreateButtons");
        if (xb) CHECK(xb->getRect().left == 100 && hx(xb->getBackgroundStateColor().getNormal()) == "#00AA00FF",
                      "D4b cancel survives removeAllControls/recreateButtons");
        CHECK(UICornerstone_ApplyTheme(g_uiInstance,
            R"({"styles":[{"selector":"button","declarations":{"background":"#010203FF"}}]})") == 1,
            "D5 theme apply");
        if (cb) CHECK(hx(cb->getBackgroundStateColor().getNormal()) == "#AA0000FF",
                      "D5b embedded confirm color survives late theme");
    }

    // D3：confirm-button.visible=false 时保留配置，显示后回放
    const char* hidden = R"({"controls":[{"type":"dialog","id":"dlgHide","rect":{"x":20,"y":20,"w":300,"h":180},
        "confirm-button":{"text":"OK","visible":false,
          "colors":{"background":{"normal":"#123456FF"}},
          "rect":{"x":12,"y":88,"w":70,"h":24}}}]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, hidden) == 1, "D3 load hidden confirm");
    Dialog* hd = dlg("dlgHide");
    CHECK(hd != nullptr, "D3b hidden dialog");
    if (hd) {
        CHECK(hd->getConfirmButton() == nullptr, "D3c hidden target absent");
        hd->setConfirmButtonVisible(true);
        auto hb = hd->getConfirmButton();
        CHECK(hb != nullptr, "D3d target created on show");
        if (hb) {
            CHECK(hx(hb->getBackgroundStateColor().getNormal()) == "#123456FF",
                  "D3e colors replayed after show");
            CHECK(hb->getRect().left == 12 && hb->getRect().top == 88,
                  "D3f rect replayed after show");
        }
    }

    // D7：dialogs 数组路径
    const char* dialogsJson = R"({"controls":[{"type":"panel","id":"rootD","rect":{"x":0,"y":0,"w":400,"h":300}}],
        "dialogs":[{"type":"dialog","id":"dlgArr","rect":{"x":20,"y":20,"w":300,"h":180},
        "confirm-button":{"colors":{"background":{"normal":"#ABCDEFFF"}}}}]})";
    CHECK(UICornerstone_LoadLayout(g_uiInstance, dialogsJson) == 1, "D7 load dialogs array");
    Dialog* da = dlg("dlgArr");
    CHECK(da != nullptr, "D7b dialogs array dialog");
    if (da && da->getConfirmButton())
        CHECK(hx(da->getConfirmButton()->getBackgroundStateColor().getNormal()) == "#ABCDEFFF",
              "D7c dialogs array part applied");

    printf("== CR20261211002 embedded dialog: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class EmbeddedDialogApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_embedded_dialog"); return true; }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(30, 30, 34));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 3 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<EmbeddedDialogApp>(argc, argv);
}
