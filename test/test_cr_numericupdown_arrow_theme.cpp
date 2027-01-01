// CR20261230001：NumericUpDown 显式 7 色箭头主题、严格颜色解析与显式优先
#define NOMINMAX
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Bench.h"
#include "ConstDef.h"
#include "ControlBase.h"
#include "NumericUpDown.h"
#include "PropertyNames.h"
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

ControlImpl* ctl(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? dynamic_cast<ControlImpl*>(static_cast<Control*>(h)) : nullptr;
}

bool colorIs(ControlImpl* c, const char* prop, const char* expected) {
    SColor out;
    return c && c->getColorProperty(prop, out) && hx(out) == expected;
}

uint32_t readPixel(int x, int y) {
    auto* dev = BENCH ? BENCH->getRenderDevice() : nullptr;
    if (!dev) return 0u;
    dev->flush();
    uint32_t px = 0u;
    dev->readPixels(&px, SRect((float)x, (float)y, 1.0f, 1.0f));
    return px;
}

void runChecks() {
    ControlImpl* a = ctl("nudA");
    ControlImpl* b = ctl("nudB");
    ControlImpl* c = ctl("nudC");
    CHECK(a && b && c, "nud controls found");

    CHECK(colorIs(a, PropertyNames::kArrow, "#FF0000FF") &&
          colorIs(a, PropertyNames::kArrowHover, "#00FF00FF") &&
          colorIs(a, PropertyNames::kArrowPressed, "#0000FF80") &&
          colorIs(a, PropertyNames::kArrowBg, "#111213FF") &&
          colorIs(a, PropertyNames::kArrowBgHover, "#141E28FF") &&
          colorIs(a, PropertyNames::kArrowBgPressed, "#222324FF") &&
          colorIs(a, PropertyNames::kArrowSeparator, "#333435FF"),
          "nudA strict colors #RGB/#RRGGBB/#RRGGBBAA/object");
    CHECK(colorIs(b, PropertyNames::kArrow, "#B4B4B4FF") &&
          colorIs(b, PropertyNames::kArrowHover, "#FFFFFFFF") &&
          colorIs(b, PropertyNames::kArrowPressed, "#DCDCDCFF") &&
          colorIs(b, PropertyNames::kArrowBg, "#373737FF") &&
          colorIs(b, PropertyNames::kArrowSeparator, "#282828FF"),
          "nudB rejects #RGBA / bad object / bad string keeps defaults");

    // Builder setArrowStyleColors
    auto built = NumericUpDownBuilder(nullptr, SRect(300, 300, 140, 28))
        .setArrowStyleColors(SColor(1, 2, 3, 255), SColor(4, 5, 6, 255),
                             SColor(7, 8, 9, 255), SColor(10, 11, 12, 255))
        .build();
    CHECK(built && colorIs(built.get(), PropertyNames::kArrowBg, "#010203FF") &&
          colorIs(built.get(), PropertyNames::kArrowBgHover, "#040506FF") &&
          colorIs(built.get(), PropertyNames::kArrowBgPressed, "#070809FF") &&
          colorIs(built.get(), PropertyNames::kArrowSeparator, "#0A0B0CFF"),
          "Builder setArrowStyleColors");

    const char* theme = R"({"styles":[{"selector":"numeric-up-down","declarations":{
        "arrow":"#ABCDEF","arrow-hover":"#010203","arrow-pressed":"#040506",
        "arrow-bg":"#102030","arrow-bg-hover":"#405060","arrow-bg-pressed":"#708090",
        "arrow-separator":"#A0B0C0"}}]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, theme) == 1, "apply numeric-up-down arrow theme");
    CHECK(colorIs(a, PropertyNames::kArrow, "#FF0000FF") &&
          colorIs(a, PropertyNames::kArrowHover, "#00FF00FF") &&
          colorIs(a, PropertyNames::kArrowBg, "#111213FF") &&
          colorIs(a, PropertyNames::kArrowSeparator, "#333435FF"),
          "nudA JSON explicit colors survive theme");
    CHECK(colorIs(c, PropertyNames::kArrow, "#ABCDEFFF") &&
          colorIs(c, PropertyNames::kArrowHover, "#010203FF") &&
          colorIs(c, PropertyNames::kArrowPressed, "#040506FF") &&
          colorIs(c, PropertyNames::kArrowBg, "#102030FF") &&
          colorIs(c, PropertyNames::kArrowBgHover, "#405060FF") &&
          colorIs(c, PropertyNames::kArrowBgPressed, "#708090FF") &&
          colorIs(c, PropertyNames::kArrowSeparator, "#A0B0C0FF"),
          "nudC inherits all 7 theme arrow colors");
    CHECK(colorIs(b, PropertyNames::kArrow, "#ABCDEFFF"),
          "invalid layout color does not become explicit; theme applies");

    // C ABI SetColor explicit survives switch
    UIControlHandle ch = UICornerstone_FindControl(g_uiInstance, "nudC");
    UIColor col{10, 20, 30, 255};
    CHECK(UICornerstone_SetColor(g_uiInstance, ch, "arrow-bg", col) == 1, "C ABI set arrow-bg");
    const char* theme2 = R"({"styles":[{"selector":"numeric-up-down","declarations":{"arrow-bg":"#FF00FF"}}]})";
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, theme2) == 1, "apply theme2");
    CHECK(colorIs(c, PropertyNames::kArrowBg, "#0A141EFF"), "C ABI explicit arrow-bg survives theme switch");

    // 状态/像素覆盖：悬停上箭头 ⇒ 箭头区背景切 hover 色；禁用 ⇒ 回退显式 arrow-bg 基线
    if (a) {
        a->draw();
        const uint32_t basePx = readPixel(157, 25);
        CHECK(basePx == 0xFF131211u, "nudA arrow-bg pixel baseline #111213");
        auto mv = make_shared<Event>(EventType::MouseMove);
        mv->mousePos.x = 167.0f; mv->mousePos.y = 24.0f;
        a->handleEvent(mv);
        a->draw();
        const uint32_t hoverPx = readPixel(157, 25);
        CHECK(hoverPx == 0xFF281E14u, "nudA arrow-bg hover pixel #141E28");
        a->setEnable(false);
        a->draw();
        const uint32_t disPx = readPixel(157, 25);
        CHECK(disPx == 0xFF131211u, "nudA disabled arrow-bg pixel falls back #111213");
        a->setEnable(true);
    }

    printf("== CR20261230001 numeric arrow theme checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class NudArrowApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_numericupdown_arrow_theme");
        const char* layout = R"({"controls":[
          {"type":"numeric-up-down","id":"nudA","rect":{"x":20,"y":20,"w":160,"h":30},
           "value":5,"step":1,"button-width":26,
           "arrow":"#F00","arrow-hover":"#00FF00","arrow-pressed":"#0000FF80",
           "arrow-bg":"#111213","arrow-bg-hover":{"r":20,"g":30,"b":40,"a":255},
           "arrow-bg-pressed":"#222324","arrow-separator":"#333435"},
          {"type":"numeric-up-down","id":"nudB","rect":{"x":20,"y":70,"w":160,"h":30},
           "value":5,"step":1,"button-width":26,
           "arrow":"#0F08","arrow-bg":"bogus","arrow-hover":{"r":10,"g":20}},
          {"type":"numeric-up-down","id":"nudC","rect":{"x":20,"y":120,"w":160,"h":30},
           "value":5,"step":1,"button-width":26}
        ]})";
        if (UICornerstone_LoadLayout(g_uiInstance, layout) != 1)
            printf("FAIL load nud arrow layout\n");
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(16, 18, 22));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        ++g_frame;
        if (g_frame == 3 && !g_done) { g_done = true; runChecks(); }
    }
    void onQuit() override {
        printf("---- CR20261230001 final pass=%d fail=%d ----\n", g_pass, g_fail);
    }
};

} // namespace

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<NudArrowApp>(argc, argv);
}
