// CR20261211003：组件实例 parts（ComponentPart v3）
#include <cstdio>
#include <memory>
#include <string>

#include "Bench.h"
#include "Button.h"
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

Label* label(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<Label*>(static_cast<Control*>(h)) : nullptr;
}
Button* button(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<Button*>(static_cast<Control*>(h)) : nullptr;
}

const char* kLayout = R"({
 "components": {
  "Card": {
   "props": { "title": { "type": "string", "default": "Default" } },
   "parts": {
    "title": { "id": "titleLabel", "schema": "label",
               "include": ["caption", "colors", "font", "font-size"] },
    "ok": { "id": "okBtn", "schema": "button",
            "include": ["caption", "colors"], "exclude": ["rect"] }
   },
   "template": {
    "type": "panel", "rect": { "x": 0, "y": 0, "w": 240, "h": 100 },
    "children": [
     { "type": "label", "id": "titleLabel", "rect": { "x": 10, "y": 8, "w": 220, "h": 28 },
       "caption": "{{title}}" },
     { "type": "button", "id": "okBtn", "rect": { "x": 150, "y": 60, "w": 80, "h": 28 },
       "caption": "OK" }
    ]
   }
  }
 },
 "controls": [
  { "type": "Card", "id": "card1", "rect": { "x": 20, "y": 20, "w": 240, "h": 100 },
    "title": "One",
    "parts": {
      "title": { "caption": "Hello", "colors": { "text": { "normal": "#112233FF" } }, "font": { "size": 18 } },
      "ok": { "colors": { "background": { "normal": "#445566FF" } } }
    } },
  { "type": "Card", "id": "card2", "rect": { "x": 280, "y": 20, "w": 240, "h": 100 },
    "title": "Two",
    "parts": {
      "title": { "caption": "World", "colors": { "text": { "normal": "#AABBCCFF" } }, "font": { "size": 20 } },
      "ok": {}
    } }
 ]
})";

void runChecks() {
    int loadRc = UICornerstone_LoadLayout(g_uiInstance, kLayout);
    CHECK(loadRc == 1, "C1 load component parts");
    Label* t1 = label("card1__titleLabel");
    Button* b1 = button("card1__okBtn");
    Label* t2 = label("card2__titleLabel");
    Button* b2 = button("card2__okBtn");
    CHECK(t1 && b1 && t2 && b2, "C1b instance child targets");
    if (t1) {
        CHECK(t1->getCaption() == "Hello", "C1c title caption override");
        SColor c;
        CHECK(t1->getColorProperty(PropertyNames::kText, c) && hx(c) == "#112233FF",
              "C1d title color override");
        CHECK(t1->getFontSize() == 18, "C1e title font-size override");
    }
    if (b1) {
        CHECK(hx(b1->getBackgroundStateColor().getNormal()) == "#445566FF",
              "C1f ok button color override");
    }
    if (t2) {
        CHECK(t2->getCaption() == "World", "C2 second instance caption");
        SColor c;
        CHECK(t2->getColorProperty(PropertyNames::kText, c) && hx(c) == "#AABBCCFF",
              "C2b second instance isolated color");
        CHECK(t2->getFontSize() == 20, "C2c second instance font-size override");
    }
    if (b2) {
        CHECK(b2->getCaption() == "OK", "C6 empty part value is no-op");
    }

    // C4：实例根 recreate 后回放
    auto* root = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "card1"));
    CHECK(root != nullptr, "C4 root found");
    if (root) {
        root->setContext(root->getContext());
        Label* t1b = label("card1__titleLabel");
        Button* b1b = button("card1__okBtn");
        if (t1b) CHECK(t1b->getCaption() == "Hello" && t1b->getFontSize() == 18,
                       "C4b title survives root recreate");
        if (b1b) CHECK(hx(b1b->getBackgroundStateColor().getNormal()) == "#445566FF",
                       "C4c button survives root recreate");
    }

    printf("== CR20261211003 component parts: pass=%d fail=%d ==\n", g_pass, g_fail);
    fflush(stdout);
}

class ComponentPartsApp : public AppCallbacks {
public:
    bool onInit() override { MAINWIN->setTitle("test_cr_component_parts"); return true; }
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
    return TestRunMain<ComponentPartsApp>(argc, argv);
}
