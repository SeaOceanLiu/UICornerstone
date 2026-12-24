// CR20261216001：组件实例整体缩放（D/R 双矩形、嵌套、运行期 API、HandleControl、
// 性能量化缓存、外部布局/普通容器语义、旧数据回退与生命周期）。
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "Actor.h"
#include "Bench.h"
#include "Button.h"
#include "ControlBase.h"
#include "EditBox.h"
#include "HandleControl.h"
#include "Label.h"
#include "Menu.h"
#include "Panel.h"
#include "PlatformUtils.h"
#include "PropertyNames.h"
#include "ResourceProvider.h"
#include "ScrollBar.h"
#include "ShadowRenderer.h"
#include "StateMachine.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "TextArea.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool feq(float a, float b, float eps = 0.02f) { return std::fabs(a - b) <= eps; }
bool req(const SRect& r, float l, float t, float w, float h, float eps = 0.02f) {
    return feq(r.left, l, eps) && feq(r.top, t, eps) &&
           feq(r.width, w, eps) && feq(r.height, h, eps);
}

Control* ctl(const char* id) {
    auto* h = UICornerstone_FindControl(g_uiInstance, id);
    return h ? static_cast<Control*>(h) : nullptr;
}
template <typename T>
T* asCtl(const char* id) { return dynamic_cast<T*>(ctl(id)); }

shared_ptr<Event> mouseEv(EventType type, float x, float y) {
    auto ev = make_shared<Event>(type);
    if (type == EventType::MouseMove) ev->mousePos = {x, y};
    else ev->mouseButton = {x, y, MouseButton::Left};
    return ev;
}

struct Pixels {
    int w = 0, h = 0;
    vector<unsigned char> data;
    bool valid() const { return w > 0 && h > 0 && !data.empty(); }
};
Pixels readRect(int x, int y, int w, int h) {
    Pixels p;
    p.w = w; p.h = h;
    if (w <= 0 || h <= 0) return p;
    p.data.assign(static_cast<size_t>(w) * h * 4, 0);
    auto* dev = BENCH->getRenderDevice();
    if (!dev) return p;
    dev->flush();
    dev->readPixels(p.data.data(), SRect(static_cast<float>(x), static_cast<float>(y),
                                        static_cast<float>(w), static_cast<float>(h)));
    return p;
}
struct RGB { int r = 0, g = 0, b = 0, a = 0; };
RGB pxAt(const Pixels& p, int x, int y) {
    RGB c;
    if (x < 0 || y < 0 || x >= p.w || y >= p.h) return c;
    const unsigned char* q = &p.data[(static_cast<size_t>(y) * p.w + x) * 4];
    c.r = q[0]; c.g = q[1]; c.b = q[2]; c.a = q[3];
    return c;
}
Pixels captureControlRegion(Control* c) {
    if (!c) return {};
    SRect dr = c->getDrawRect();
    int x = static_cast<int>(std::floor(dr.left)) - 1;
    int y = static_cast<int>(std::floor(dr.top)) - 1;
    int w = static_cast<int>(std::ceil(dr.width)) + 2;
    int h = static_cast<int>(std::ceil(dr.height)) + 2;
    return readRect(x, y, w, h);
}
Pixels captureExactDrawRect(Control* c) {
    if (!c) return {};
    SRect dr = c->getDrawRect();
    int x1 = static_cast<int>(std::ceil(dr.left - 0.001f));
    int y1 = static_cast<int>(std::ceil(dr.top - 0.001f));
    int x2 = static_cast<int>(std::floor(dr.left + dr.width + 0.001f));
    int y2 = static_cast<int>(std::floor(dr.top + dr.height + 0.001f));
    return readRect(x1, y1, x2 - x1, y2 - y1);
}

// CR16001-CR1：可切换 ResourceProvider 可见性，覆盖隐藏缩放时字体延迟加载/恢复。
class ScaleProbeTextArea : public TextArea {
public:
    using TextArea::TextArea;
    bool blockProvider = false;
    ResourceProvider* getResourceProvider() override {
        return blockProvider ? nullptr : ControlImpl::getResourceProvider();
    }
};

shared_ptr<ScaleProbeTextArea> g_hiddenArea;
shared_ptr<ScaleProbeTextArea> g_hiddenRef;
shared_ptr<ScaleProbeTextArea> g_delayedArea;

const char* kMainLayout = R"JSON({
  "components": {
    "Card": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 200, "h": 120 },
        "colors": {
          "background": { "normal": "#203040FF" },
          "border": { "normal": "#FF0000FF" }
        },
        "border-visible": true,
        "corner-radius": 10,
        "box-shadow": { "color": "#00FF0080", "offset-x": 0, "offset-y": 0, "blur": 8, "spread": 2 },
        "children": [
          { "type": "label", "id": "title", "rect": { "x": 10, "y": 8, "w": 120, "h": 28 },
            "caption": "Hi", "font": { "size": 16 },
            "colors": { "text": { "normal": "#FFFFFFFF" } } },
          { "type": "edit-box", "id": "edit", "rect": { "x": 10, "y": 44, "w": 120, "h": 30 },
            "font": { "size": 16 }, "placeholder": "ed", "border-visible": false,
            "colors": { "background": { "normal": "#101010FF" }, "text": { "normal": "#FFFFFFFF" } } },
          { "type": "button", "id": "btn", "rect": { "x": 140, "y": 44, "w": 50, "h": 30 },
            "caption": "OK", "font": { "size": 14 }, "border-visible": false,
            "colors": { "background": { "normal": "#405060FF" }, "text": { "normal": "#FFFFFFFF" } } },
          { "type": "panel", "id": "pctChild", "rect": { "x": "50%", "y": "50%", "w": "25%", "h": "25%" },
            "colors": { "background": { "normal": "#A0B0C0FF" } }, "border-visible": false }
        ]
      },
      "parts": {
        "root": { "id": "$root", "schema": "panel", "include": [ "colors", "border-visible", "box-shadow" ] },
        "title": { "id": "title", "schema": "label", "include": [ "caption", "colors", "font-size" ] },
        "edit": { "id": "edit", "schema": "edit-box", "include": [ "placeholder", "font-size", "border-visible" ] },
        "btn": { "id": "btn", "schema": "button", "include": [ "caption", "colors" ] }
      }
    },
    "ScaledCard": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 60, "h": 40 },
        "scale": { "x": 2, "y": 2 },
        "colors": { "background": { "normal": "#333333FF" } },
        "border-visible": false,
        "children": [
          { "type": "label", "id": "slabel", "rect": { "x": 10, "y": 10, "w": 20, "h": 10 },
            "caption": "S", "font": { "size": 10 },
            "colors": { "text": { "normal": "#FF00FFFF" } } }
        ]
      }
    },
    "Inner": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 100, "h": 80 },
        "colors": { "background": { "normal": "#224422FF" } },
        "border-visible": false,
        "children": [
          { "type": "label", "id": "inlabel", "rect": { "x": 10, "y": 10, "w": 40, "h": 20 },
            "caption": "Inner", "font": { "size": 10 },
            "colors": { "text": { "normal": "#FFFFFFFF" } } }
        ]
      },
      "parts": {
        "lab": { "id": "inlabel", "schema": "label", "include": [ "caption" ] }
      }
    },
    "Outer": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 200, "h": 200 },
        "colors": { "background": { "normal": "#442244FF" } },
        "border-visible": false,
        "children": [
          { "type": "Inner", "id": "innerInst", "rect": { "x": 20, "y": 20, "w": 150, "h": 120 } }
        ]
      },
      "parts": {
        "innerInst": { "id": "innerInst", "schema": "Inner" }
      }
    },
    "CornerCard": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 40, "h": 40 },
        "colors": { "background": { "normal": "#FF0000FF" } },
        "border-visible": false,
        "corner-radius": 10
      }
    },
    "BorderCard": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 20, "h": 20 },
        "colors": {
          "background": { "normal": "#000000FF" },
          "border": { "normal": "#00FF00FF" }
        },
        "border-visible": true,
        "corner-radius": 0
      }
    },
    "ClipCard": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 40, "h": 40 },
        "scale": { "x": 2, "y": 2 },
        "colors": { "background": { "normal": "#FF0000FF" } },
        "border-visible": false
      }
    }
  },
  "controls": [
    {
      "type": "panel", "id": "stage", "rect": { "x": 0, "y": 0, "w": 1400, "h": 900 },
      "transparent": true, "border-visible": false,
      "children": [
        { "type": "Card", "id": "card1", "rect": { "x": 480, "y": 20, "w": 200, "h": 120 },
          "parts": { "title": { "caption": "One" } } },
        { "type": "Card", "id": "card2", "rect": { "x": 20, "y": 20, "w": 400, "h": 240 },
          "parts": {
            "title": { "caption": "Two", "colors": { "text": { "normal": "#00FF00FF" } } },
            "edit": { "placeholder": "Q" },
            "btn": { "caption": "Go" }
          } },
        { "type": "Card", "id": "card3", "rect": { "x": 700, "y": 20, "w": 400, "h": 180 },
          "parts": {
            "root": { "colors": { "background": { "normal": "#334455FF" } }, "border-visible": false },
            "title": { "caption": "Three" }
          } },
        { "type": "Card", "id": "cardMove", "rect": { "x": 20, "y": 300, "w": 400, "h": 240 },
          "parts": { "title": { "caption": "Move" } } },
        { "type": "ScaledCard", "id": "t2inst", "rect": { "x": 20, "y": 580, "w": 60, "h": 40 } },
        { "type": "Outer", "id": "outer2", "rect": { "x": 480, "y": 420, "w": 400, "h": 400 },
          "parts": { "innerInst": { "parts": { "lab": { "caption": "NestedOK" } } } } },
        { "type": "CornerCard", "id": "corner1", "rect": { "x": 160, "y": 580, "w": 40, "h": 40 } },
        { "type": "CornerCard", "id": "corner2", "rect": { "x": 220, "y": 580, "w": 80, "h": 80 } },
        { "type": "BorderCard", "id": "border1", "rect": { "x": 320, "y": 580, "w": 20, "h": 20 } },
        { "type": "BorderCard", "id": "border2", "rect": { "x": 360, "y": 580, "w": 40, "h": 40 } },

        { "type": "label", "id": "perfLabel", "rect": { "x": 900, "y": 250, "w": 150, "h": 34 },
          "caption": "ScalePerf", "font": { "size": 20 },
          "colors": { "text": { "normal": "#FFFFFFFF" } } },
        { "type": "label", "id": "refLabel", "rect": { "x": 1150, "y": 250, "w": 150, "h": 34 },
          "caption": "ScalePerf", "font": { "size": 20 },
          "colors": { "text": { "normal": "#FFFFFFFF" } } },
        { "type": "edit-box", "id": "perfEdit", "rect": { "x": 900, "y": 292, "w": 150, "h": 34 },
          "placeholder": "ScalePerf", "font": { "size": 20 }, "border-visible": false,
          "colors": { "background": { "normal": "#101010FF" }, "text": { "normal": "#FFFFFFFF" } } },
        { "type": "edit-box", "id": "refEdit", "rect": { "x": 1150, "y": 292, "w": 150, "h": 34 },
          "placeholder": "ScalePerf", "font": { "size": 20 }, "border-visible": false,
          "colors": { "background": { "normal": "#101010FF" }, "text": { "normal": "#FFFFFFFF" } } },
        { "type": "text-area", "id": "perfArea", "rect": { "x": 900, "y": 340, "w": 150, "h": 90 },
          "text": "Hello wrap line long text 1234567890\nSecond line\nThird line",
          "word-wrap": true, "font": { "size": 16 }, "border-visible": false,
          "colors": { "background": { "normal": "#101010FF" }, "text": { "normal": "#FFFFFFFF" } } },
        { "type": "text-area", "id": "refArea", "rect": { "x": 1150, "y": 340, "w": 150, "h": 90 },
          "text": "Hello wrap line long text 1234567890\nSecond line\nThird line",
          "word-wrap": true, "font": { "size": 16 }, "border-visible": false,
          "colors": { "background": { "normal": "#101010FF" }, "text": { "normal": "#FFFFFFFF" } } },

        { "type": "panel", "id": "scaleHost", "rect": { "x": 900, "y": 560, "w": 200, "h": 150 },
          "transparent": true, "border-visible": false,
          "children": [
            { "type": "label", "id": "hostLabel", "rect": { "x": 10, "y": 10, "w": 120, "h": 24 },
              "caption": "Host", "font": { "size": 14 }, "colors": { "text": { "normal": "#FFFFFFFF" } } },
            { "type": "edit-box", "id": "hostEdit", "rect": { "x": 10, "y": 40, "w": 120, "h": 30 },
              "font": { "size": 14 }, "placeholder": "he", "border-visible": false,
              "colors": { "background": { "normal": "#101010FF" }, "text": { "normal": "#FFFFFFFF" } } },
            { "type": "button", "id": "hostBtn", "rect": { "x": 10, "y": 80, "w": 80, "h": 30 },
              "caption": "B", "font": { "size": 14 }, "border-visible": false,
              "colors": { "background": { "normal": "#405060FF" }, "text": { "normal": "#FFFFFFFF" } } }
          ] },
        { "type": "panel", "id": "clipHost", "rect": { "x": 900, "y": 740, "w": 100, "h": 100 },
          "transparent": true, "border-visible": false, "clip-children": true,
          "children": [
            { "type": "ClipCard", "id": "cc", "rect": { "x": 40, "y": 40, "w": 40, "h": 40 } }
          ] }
      ]
    }
  ]
})JSON";

float expectedFontPx(int base, float scale) {
    return static_cast<float>(std::max(1L, std::lround(base * scale)));
}

void runCoreGeometryAndParts() {
    // ── T1 1:1 ──
    Panel* c1 = asCtl<Panel>("card1");
    Label* c1Title = asCtl<Label>("card1__title");
    Panel* c1Pct = asCtl<Panel>("card1__pctChild");
    CHECK(c1 && c1Title && c1Pct, "T1 card1 controls present");
    if (!c1 || !c1Title || !c1Pct) return;
    CHECK(c1->isComponentRoot() && req(c1->getRect(), 480, 20, 200, 120) &&
          req(c1->getDrawRect(), 480, 20, 200, 120) &&
          req(c1->getLocalRect(), 480, 20, 200, 120) &&
          feq(c1->getComponentDesignW(), 200) && feq(c1->getComponentDesignH(), 120) &&
          feq(c1->getComponentDerivedScaleX(), 1) && feq(c1->getComponentDerivedScaleY(), 1),
          "T1 card1 D==R 1:1 metadata/rects");
    CHECK(feq(c1->getScaleXX(), 1) && feq(c1->getScaleYY(), 1) &&
          req(c1Title->getRect(), 10, 8, 120, 28) &&
          req(c1Title->getDrawRect(), 490, 28, 120, 28) &&
          c1Title->getLoadedFontPixelSizeForTest() == 16,
          "T1 child design/draw/font 1:1");
    CHECK(req(c1Pct->getRect(), 100, 60, 50, 30) &&
          req(c1Pct->getDrawRect(), 580, 80, 50, 30),
          "T1 internal percent child resolved against D");

    // ── T2 2x + rounds/borders/pixels + hit ──
    Panel* c2 = asCtl<Panel>("card2");
    Label* c2Title = asCtl<Label>("card2__title");
    EditBox* c2Edit = asCtl<EditBox>("card2__edit");
    Button* c2Btn = asCtl<Button>("card2__btn");
    Label* c2BtnCap = c2Btn ? c2Btn->getCaptionLabel().get() : nullptr;
    Panel* c2Pct = asCtl<Panel>("card2__pctChild");
    CHECK(c2 && c2Title && c2Edit && c2Btn && c2BtnCap && c2Pct, "T2 card2 controls present");
    if (!c2 || !c2Title || !c2Edit || !c2Btn || !c2BtnCap || !c2Pct) return;
    CHECK(c2->isComponentRoot() && req(c2->getRect(), 20, 20, 400, 240) &&
          req(c2->getDrawRect(), 20, 20, 400, 240) &&
          req(c2->getLocalRect(), 20, 20, 200, 120) &&
          req(c2->getContentRect(), 20, 20, 200, 120) &&
          req(c2->getContentDrawRect(), 20, 20, 400, 240) &&
          feq(c2->getComponentDerivedScaleX(), 2) && feq(c2->getComponentDerivedScaleY(), 2) &&
          feq(c2->getScaleXX(), 2) && feq(c2->getScaleYY(), 2),
          "T2 card2 root external R vs local/content D + derived 2x");
    CHECK(req(c2Title->getDrawRect(), 40, 36, 240, 56) &&
          feq(c2Title->getScaleXX(), 2) &&
          c2Title->getLoadedFontPixelSizeForTest() == 32,
          "T2 label draw/scale/font 2x");
    CHECK(req(c2Edit->getDrawRect(), 40, 108, 240, 60) &&
          feq(c2Edit->getScaleXX(), 2) &&
          c2Edit->getLoadedFontPixelSizeForTest() == 32,
          "T2 edit draw/scale/font 2x");
    CHECK(req(c2Btn->getDrawRect(), 300, 108, 100, 60) &&
          feq(c2Btn->getScaleXX(), 2) && feq(c2BtnCap->getScaleXX(), 2),
          "T2 button + caption label scale 2x");
    CHECK(req(c2Pct->getRect(), 100, 60, 50, 30) &&
          req(c2Pct->getDrawRect(), 220, 140, 100, 60),
          "T2 internal percent child still uses D and then scales visually");
    CHECK(c2->isContainsPoint(30, 30) && c2->isContainsPoint(419, 259) &&
          !c2->isContainsPoint(421, 259) && !c2->isContainsPoint(30, 261),
          "T2 hit test uses visual root R");
    // API GetRect returns external R
    float rx = 0, ry = 0, rw = 0, rh = 0;
    UICornerstone_GetRect(g_uiInstance,
        reinterpret_cast<UIControlHandle>(static_cast<Control*>(c2)), &rx, &ry, &rw, &rh);
    CHECK(feq(rx, 20) && feq(ry, 20) && feq(rw, 400) && feq(rh, 240),
          "T2 C ABI GetRect returns external R");
    // Cor/box-shadow property values (shadow logical value is consumed by renderer)
    float shadowBlur = 0, shadowSpread = 0;
    c2->getFloatProperty(PropertyNames::kBoxShadowRadius, shadowBlur);
    c2->getFloatProperty(PropertyNames::kBoxShadowSpread, shadowSpread);
    CHECK(feq(shadowBlur, 8) && feq(shadowSpread, 2),
          "T2 root box-shadow properties preserved under scale");

    // ── T3 non-uniform ──
    Panel* c3 = asCtl<Panel>("card3");
    Label* c3Title = asCtl<Label>("card3__title");
    CHECK(c3 && c3Title, "T3 card3 controls present");
    if (!c3 || !c3Title) return;
    CHECK(req(c3->getRect(), 700, 20, 400, 180) &&
          req(c3->getLocalRect(), 700, 20, 200, 120) &&
          feq(c3->getComponentDerivedScaleX(), 2) && feq(c3->getComponentDerivedScaleY(), 1.5f) &&
          feq(c3->getScaleXX(), 2) && feq(c3->getScaleYY(), 1.5f),
          "T3 non-uniform derived 2 x 1.5");
    CHECK(req(c3Title->getDrawRect(), 720, 32, 240, 42) &&
          feq(c3Title->getScaleXX(), 2) && feq(c3Title->getScaleYY(), 1.5f) &&
          c3Title->getLoadedFontPixelSizeForTest() == 32,
          "T3 child position/size/font uses X/Y composite");
    SColor c3Bg; bool c3HasBg = c3->getColorProperty(PropertyNames::kBackground, c3Bg);
    int c3BorderVisible = 1;
    c3->getBoolProperty(PropertyNames::kBorderVisible, c3BorderVisible);
    CHECK(c3HasBg && c3Bg.toHex(true) == "#334455FF" && c3BorderVisible == 0,
          "T3 $root part colors/border-visible applied under scaling");

    // ── T4 nested components ──
    Panel* outer = asCtl<Panel>("outer2");
    Panel* inner = asCtl<Panel>("outer2__innerInst");
    Label* innerLab = asCtl<Label>("outer2__innerInst__inlabel");
    CHECK(outer && inner && innerLab, "T4 outer/inner/label present");
    if (!outer || !inner || !innerLab) return;
    CHECK(req(outer->getRect(), 480, 420, 400, 400) && feq(outer->getScaleXX(), 2),
          "T4 outer root 2x");
    CHECK(inner->isComponentRoot() &&
          req(inner->getRect(), 20, 20, 150, 120) &&
          req(inner->getLocalRect(), 20, 20, 100, 80) &&
          feq(inner->getComponentDerivedScaleX(), 1.5f) &&
          feq(inner->getScaleXX(), 3) && feq(inner->getScaleYY(), 3),
          "T4 inner derived 1.5 x parent 2 = composite 3");
    CHECK(req(inner->getDrawRect(), 520, 460, 300, 240),
          "T4 inner visual R_out=150x120 * outer 2 = 300x240");
    CHECK(req(innerLab->getRect(), 10, 10, 40, 20) &&
          req(innerLab->getDrawRect(), 550, 490, 120, 60) &&
          feq(innerLab->getScaleXX(), 3) &&
          innerLab->getCaption() == "NestedOK" &&
          innerLab->getLoadedFontPixelSizeForTest() == 30,
          "T4 inner label visual 3x and nested part caption");

    // ── T5 template root own scale=2 ──
    Panel* t2 = asCtl<Panel>("t2inst");
    Label* t2Lab = asCtl<Label>("t2inst__slabel");
    CHECK(t2 && t2Lab, "T5 ScaledCard controls present");
    if (!t2 || !t2Lab) return;
    CHECK(t2->isComponentRoot() && req(t2->getRect(), 20, 580, 60, 40) &&
          req(t2->getLocalRect(), 20, 580, 60, 40) &&
          req(t2->getDrawRect(), 20, 580, 120, 80) &&
          feq(t2->getScaleXX(), 2) && feq(t2->getScaleYY(), 2) &&
          feq(t2->getLocalScaleX(), 2) && feq(t2->getLocalScaleY(), 2),
          "T5 t=2 external R vs visual R*2");
    CHECK(req(t2Lab->getDrawRect(), 40, 600, 40, 20) &&
          t2Lab->getLoadedFontPixelSizeForTest() == 20,
          "T5 child visual/content S=t*s_d=2");
    CHECK(t2->isContainsPoint(100, 640) && !t2->isContainsPoint(150, 700),
          "T5 hit test follows visual R*t (outside external R still hits)");

    // ── T7 parts under scale ──
    SColor titleC; bool titleHasC = c2Title->getColorProperty(PropertyNames::kText, titleC);
    CHECK(c2Title->getCaption() == "Two" && titleHasC && titleC.toHex(true) == "#00FF00FF" &&
          c2Edit->getPlaceholder() == "Q" && c2Btn->getCaption() == "Go",
          "T7 leaf parts colors/font/placeholder/caption under 2x");
}

void runPixelProbes() {
    // Corner radius min scaling: CornerCard radius 10 at 1x vs 20 at 2x.
    Pixels corner = readRect(160, 580, 200, 100);
    RGB c1Corner = pxAt(corner, 5, 5);             // corner1 local (5,5): inside r=10
    RGB c2Corner = pxAt(corner, 220 - 160 + 5, 5); // corner2 local (2.5,2.5) equivalent physical (5,5)
    RGB c2Inner = pxAt(corner, 220 - 160 + 25, 10);
    CHECK(c1Corner.r > 200 && c1Corner.g < 60 && c1Corner.b < 60,
          "T2 1x corner radius pixel inside red");
    CHECK(c2Corner.r < 100 && c2Inner.r > 200,
          "T2 2x corner radius scales to 20px (physical 5,5 outside, interior red)");

    // radius=0 square border lineWidth scaling: green border count across top edge.
    Pixels border = readRect(315, 577, 90, 50);
    int cnt1 = 0, cnt2 = 0;
    for (int y = 577; y <= 586; ++y) {
        RGB p1 = pxAt(border, 330 - 315, y - 577);
        RGB p2 = pxAt(border, 380 - 315, y - 577);
        if (p1.g > 180 && p1.r < 80 && p1.b < 80) ++cnt1;
        if (p2.g > 180 && p2.r < 80 && p2.b < 80) ++cnt2;
    }
    CHECK(cnt1 >= 1 && cnt2 >= 2 && cnt2 > cnt1,
          "T2 radius=0 border lineWidth scales (1px -> 2px, drawRoundRect radius=0 path)");

    // Shadow visible at 2x and not double-scaled; probe near top edge just outside root.
    Pixels shadow = readRect(20, 10, 400, 12);
    RGB stageRef = pxAt(readRect(900, 10, 4, 4), 0, 0);
    RGB s2 = pxAt(shadow, 200, 5);   // screen y=15, 5px outside card2 top (y=20)
    CHECK((s2.g > stageRef.g + 3) && s2.r < 30,
          "T2 2x box-shadow visible and green-tinted (single corner/blur scaling)");

    // T6 clip-children on ordinary panel clips component visual R*t.
    Pixels clip = readRect(900, 740, 120, 120);
    RGB inside = pxAt(clip, 50, 50);       // screen (950,790): inside visual & clip
    RGB clipped = pxAt(clip, 110, 110);    // screen (1010,850): inside visual, outside clip
    CHECK(inside.r > 200 && inside.g < 40 && inside.b < 40,
          "T6 clip-children clipHost shows component visual R*t inside clip");
    CHECK(clipped.r < 80 && clipped.g < 80 && clipped.b < 80,
          "T6 clip-children clips component visual R*t outside clip rect");
}

void runLifecycleAndApi() {
    // Root recreate: parts/scaling persist.
    Panel* c2 = asCtl<Panel>("card2");
    Label* c2Title = asCtl<Label>("card2__title");
    EditBox* c2Edit = asCtl<EditBox>("card2__edit");
    Button* c2Btn = asCtl<Button>("card2__btn");
    if (c2) {
        c2->setContext(c2->getContext());
        g_uiInstance->flushNestedPartReapply();
    }
    SColor titleC; bool titleHasC = c2Title && c2Title->getColorProperty(PropertyNames::kText, titleC);
    CHECK(c2 && c2Title && c2Edit && c2Btn &&
          req(c2->getRect(), 20, 20, 400, 240) && feq(c2->getScaleXX(), 2) &&
          req(c2Title->getDrawRect(), 40, 36, 240, 56) &&
          c2Title->getCaption() == "Two" && titleHasC && titleC.toHex(true) == "#00FF00FF" &&
          c2Edit->getPlaceholder() == "Q" && c2Btn->getCaption() == "Go" &&
          c2Title->getLoadedFontPixelSizeForTest() == 32,
          "T7 root recreate keeps scale + parts + font");

    // Nested root recreate.
    Panel* outer = asCtl<Panel>("outer2");
    Panel* inner = asCtl<Panel>("outer2__innerInst");
    Label* innerLab = asCtl<Label>("outer2__innerInst__inlabel");
    if (outer) {
        outer->setContext(outer->getContext());
        g_uiInstance->flushNestedPartReapply();
    }
    CHECK(inner && innerLab && feq(inner->getScaleXX(), 3) &&
          req(innerLab->getDrawRect(), 550, 490, 120, 60) &&
          innerLab->getCaption() == "NestedOK" &&
          innerLab->getLoadedFontPixelSizeForTest() == 30,
          "T7 nested root recreate preserves 3x + nested part");

    // Detach/reattach nested component inside scaled parent container.
    if (outer && inner) {
        auto* outerH = UICornerstone_FindControl(g_uiInstance, "outer2");
        auto* innerH = UICornerstone_FindControl(g_uiInstance, "outer2__innerInst");
        CHECK(UICornerstone_RemoveChild(g_uiInstance, outerH, innerH) == 1,
              "T7 nested inner RemoveChild ok");
        CHECK(feq(inner->getScaleXX(), 1.5f) && feq(innerLab->getScaleXX(), 1.5f) &&
              req(innerLab->getDrawRect(), 20 + 10 * 1.5f, 20 + 10 * 1.5f, 60, 30),
              "T7 detach drops outer parent scale (inner composite 1.5)");
        UICornerstone_AddChildControl(g_uiInstance, outerH, innerH);
        CHECK(inner->getParent() == outer, "T7 nested inner AddChild control ok");
        g_uiInstance->flushNestedPartReapply();
        CHECK(feq(inner->getScaleXX(), 3) && feq(innerLab->getScaleXX(), 3) &&
              req(innerLab->getDrawRect(), 550, 490, 120, 60) &&
              innerLab->getCaption() == "NestedOK",
              "T7 reattach restores parent scale 2 -> composite 3 + nested part");
    }

    // C ABI SetControlScale/GetControlScale semantics.
    Panel* c3 = asCtl<Panel>("card3");
    auto* c3H = UICornerstone_FindControl(g_uiInstance, "card3");
    float lx = -1, ly = -1;
    CHECK(UICornerstone_GetControlScale(g_uiInstance, c3H, &lx, &ly) == 1 &&
          feq(lx, 1) && feq(ly, 1),
          "T9 GetControlScale returns local t=1 (not derived R/D)");
    CHECK(UICornerstone_GetControlScale(g_uiInstance, c3H, nullptr, nullptr) == 1,
          "T9 GetControlScale allows null output pointers");
    CHECK(UICornerstone_GetControlScale(g_uiInstance, nullptr, &lx, &ly) == 0 &&
          UICornerstone_SetControlScale(g_uiInstance, nullptr, 1, 1) == 0,
          "T9 invalid handle API returns 0");
    {
        const bool prevDestroying = g_uiInstance->destroying;
        g_uiInstance->destroying = true;
        CHECK(UICornerstone_GetControlScale(g_uiInstance, c3H, &lx, &ly) == 0 &&
              UICornerstone_SetControlScale(g_uiInstance, c3H, 1, 1) == 0,
              "T9 destroying instance rejects Get/SetControlScale");
        g_uiInstance->destroying = prevDestroying;
    }
    const float nanv = std::numeric_limits<float>::quiet_NaN();
    const float infv = std::numeric_limits<float>::infinity();
    CHECK(UICornerstone_SetControlScale(g_uiInstance, c3H, nanv, 2) == 0 &&
          UICornerstone_SetControlScale(g_uiInstance, c3H, 1.5f, infv) == 0 &&
          UICornerstone_SetControlScale(g_uiInstance, c3H, 0.0f, 2) == 0 &&
          UICornerstone_SetControlScale(g_uiInstance, c3H, 1.5f, -1.0f) == 0,
          "T9 SetControlScale rejects NaN/Inf/0/negative atomically");
    UICornerstone_GetControlScale(g_uiInstance, c3H, &lx, &ly);
    CHECK(feq(lx, 1) && feq(ly, 1) && feq(c3->getScaleXX(), 2) && feq(c3->getScaleYY(), 1.5f),
          "T9 rejected calls leave both axes and composite unchanged");

    CHECK(UICornerstone_SetControlScale(g_uiInstance, c3H, 1.5f, 2.0f) == 1,
          "T9 SetControlScale card3 t=(1.5,2) ok");
    UICornerstone_GetControlScale(g_uiInstance, c3H, &lx, &ly);
    CHECK(feq(lx, 1.5f) && feq(ly, 2.0f) &&
          feq(c3->getScaleXX(), 1.5f * 2.0f) && feq(c3->getScaleYY(), 2.0f * 1.5f) &&
          req(c3->getRect(), 700, 20, 400, 180),
          "T9 component root t multiplies derived (2,1.5): composite (3,3)");
    Label* c3Title = asCtl<Label>("card3__title");
    CHECK(c3Title && feq(c3Title->getScaleXX(), 3) &&
          c3Title->getLoadedFontPixelSizeForTest() == 48,
          "T9 subtree label composite/font immediately refresh");
    CHECK(UICornerstone_SetControlScale(g_uiInstance, c3H, 1.0f, 1.0f) == 1,
          "T9 restore card3 t=1");
    CHECK(c3Title && feq(c3Title->getScaleXX(), 2) &&
          c3Title->getLoadedFontPixelSizeForTest() == 32,
          "T9 restore subtree label scale/font");

    // Ordinary control subtree runtime scaling.
    Panel* host = asCtl<Panel>("scaleHost");
    Label* hLab = asCtl<Label>("hostLabel");
    EditBox* hEdit = asCtl<EditBox>("hostEdit");
    Button* hBtn = asCtl<Button>("hostBtn");
    auto* hostH = UICornerstone_FindControl(g_uiInstance, "scaleHost");
    CHECK(host && hLab && hEdit && hBtn, "T9 scaleHost present");
    if (host && hLab && hEdit && hBtn) {
        auto actor = make_shared<Actor>(hBtn, 1.0f, 1.0f);
        hBtn->setNormalStateActor(actor);
        CHECK(UICornerstone_SetControlScale(g_uiInstance, hostH, 1.5f, 1.5f) == 1,
              "T9 SetControlScale ordinary parent 1.5x ok");
        Label* hBtnCap = hBtn->getCaptionLabel().get();
        CHECK(feq(hLab->getScaleXX(), 1.5f) &&
              hLab->getLoadedFontPixelSizeForTest() == 21 &&
              feq(hEdit->getScaleXX(), 1.5f) &&
              hEdit->getLoadedFontPixelSizeForTest() == 21 &&
              feq(hBtn->getScaleXX(), 1.5f) && hBtnCap && feq(hBtnCap->getScaleXX(), 1.5f) &&
              hBtnCap->getLoadedFontPixelSizeForTest() == 21 &&
              feq(actor->getScaleXX(), 1.5f) && feq(actor->getScaleYY(), 1.5f),
              "T9 ordinary subtree Label/EditBox/Button(caption+state Actor) scale+font refresh");
        UICornerstone_SetControlScale(g_uiInstance, hostH, 1.0f, 1.0f);
        CHECK(feq(hLab->getScaleXX(), 1.0f) && hLab->getLoadedFontPixelSizeForTest() == 14 &&
              feq(hEdit->getScaleXX(), 1.0f) && hEdit->getLoadedFontPixelSizeForTest() == 14 &&
              feq(actor->getScaleXX(), 1.0f) && feq(actor->getScaleYY(), 1.0f),
              "T9 ordinary subtree restore 1x");
    }

    // Only-position / equal-size root update skips subtree font refresh.
    Panel* cm = asCtl<Panel>("cardMove");
    Label* cmTitle = asCtl<Label>("cardMove__title");
    auto* cmH = UICornerstone_FindControl(g_uiInstance, "cardMove");
    if (cm && cmTitle) {
        int beforeLoads = cmTitle->getFontLoadCountForTest();
        UICornerstone_SetRect(g_uiInstance, cmH, 30, 310, 400, 240);
        CHECK(req(cm->getRect(), 30, 310, 400, 240) &&
              req(cm->getDrawRect(), 30, 310, 400, 240) &&
              feq(cm->getScaleXX(), 2) && feq(cm->getScaleYY(), 2) &&
              cmTitle->getFontLoadCountForTest() == beforeLoads,
              "T10 move-only leaf skips whole-subtree scale/font refresh");
        UICornerstone_SetRect(g_uiInstance, cmH, 30, 310, 400, 240);   // exact repeat
        CHECK(cmTitle->getFontLoadCountForTest() == beforeLoads,
              "T10 repeated identical SetRect no font reload");
        UICornerstone_SetRect(g_uiInstance, cmH, 20, 300, 400, 240);
    }

    // 2D -> D early-return regression on component root via SetRect.
    if (cm) {
        UICornerstone_SetRect(g_uiInstance, cmH, 20, 300, 200, 120);
        CHECK(req(cm->getRect(), 20, 300, 200, 120) &&
              req(cm->getDrawRect(), 20, 300, 200, 120) &&
              feq(cm->getScaleXX(), 1) && feq(cm->getScaleYY(), 1) &&
              req(cm->getLocalRect(), 20, 300, 200, 120),
              "T10 SetRect R=2D -> D takes effect (early-return fixed)");
        UICornerstone_SetRect(g_uiInstance, cmH, 20, 300, 400, 240);
        CHECK(req(cm->getRect(), 20, 300, 400, 240) && feq(cm->getScaleXX(), 2),
              "T10 restore cardMove to 2x D");
    }

    // ── T10 HandleControl ──
    auto* cardMoveH = UICornerstone_FindControl(g_uiInstance, "cardMove");
    auto* t2H = UICornerstone_FindControl(g_uiInstance, "t2inst");
    UIControlHandle handle = UICornerstone_CreateHandleControl(g_uiInstance, cardMoveH, 0, 0, 0, 0, 1, 1);
    UIControlHandle handleT2 = UICornerstone_CreateHandleControl(g_uiInstance, t2H, 0, 0, 0, 0, 1, 1);
    auto* hc = dynamic_cast<HandleControl*>(static_cast<Control*>(handle));
    auto* hcT2 = dynamic_cast<HandleControl*>(static_cast<Control*>(handleT2));
    CHECK(hc && hcT2, "T10 HandleControl created");
    if (hc && hcT2 && cm) {
        int ht = 0;
        CHECK(UICornerstone_HandleHitTest(g_uiInstance, handle, 420, 540, &ht) == 1 && ht == 6 &&
              UICornerstone_HandleHitTest(g_uiInstance, handle, 220, 420, &ht) == 1 && ht == 1,
              "T10 Normal target SE/Move hit test");
        hc->draw();
        CHECK(req(hc->getRect(), 16, 296, 408, 248),
              "T10 Normal target handle self rect = visual R + handles");
        // SE drag +80/+40 screen -> external R 480x280 (derived 2.4/2.333, visual 480x280)
        hc->handleEvent(mouseEv(EventType::MouseDown, 420, 540));
        hc->handleEvent(mouseEv(EventType::MouseMove, 420 + 80, 540 + 40));
        CHECK(req(cm->getRect(), 20, 300, 480, 280) &&
              req(cm->getDrawRect(), 20, 300, 480, 280) &&
              feq(cm->getComponentDerivedScaleX(), 2.4f) &&
              feq(cm->getComponentDerivedScaleY(), 280.0f / 120.0f),
              "T10 SE drag component root updates external R/derived");
        hc->handleEvent(mouseEv(EventType::MouseUp, 500, 580));
        // E drag +50 screen -> width 530
        UICornerstone_HandleHitTest(g_uiInstance, handle, 500, 580, &ht);
        hc->handleEvent(mouseEv(EventType::MouseDown, 500, 580));
        hc->handleEvent(mouseEv(EventType::MouseMove, 550, 580));
        CHECK(req(cm->getRect(), 20, 300, 530, 280) &&
              req(cm->getDrawRect(), 20, 300, 530, 280),
              "T10 E drag updates only external R width");
        hc->handleEvent(mouseEv(EventType::MouseUp, 550, 580));
        // NW drag +20/+10 -> left40 top310 width510 height270
        UICornerstone_HandleHitTest(g_uiInstance, handle, 20, 300, &ht);
        hc->handleEvent(mouseEv(EventType::MouseDown, 20, 300));
        hc->handleEvent(mouseEv(EventType::MouseMove, 40, 310));
        CHECK(req(cm->getRect(), 40, 310, 510, 270) &&
              req(cm->getDrawRect(), 40, 310, 510, 270),
              "T10 NW drag updates left/top and width/height external R");
        hc->handleEvent(mouseEv(EventType::MouseUp, 40, 310));

        // t=2 target: visual R*2 = (20,580,120,80); handle covers visual size.
        CHECK(UICornerstone_HandleHitTest(g_uiInstance, handleT2, 140, 660, &ht) == 1 && ht == 6,
              "T10 t=2 handle hit test follows visual R*2");
        hcT2->draw();
        CHECK(req(hcT2->getRect(), 16, 576, 128, 88),
              "T10 t=2 handle self rect inverse-mapped from target getDrawRect");
        // Drag t=2 SE +40/+20 screen: visible scale factor 2 -> external R 80x50.
        hcT2->handleEvent(mouseEv(EventType::MouseDown, 140, 660));
        hcT2->handleEvent(mouseEv(EventType::MouseMove, 180, 680));
        Panel* t2 = asCtl<Panel>("t2inst");
        CHECK(t2 && req(t2->getRect(), 20, 580, 80, 50) &&
              req(t2->getDrawRect(), 20, 580, 160, 100),
              "T10 t=2 drag updates external R and visual R*2 correctly");
        hcT2->handleEvent(mouseEv(EventType::MouseUp, 180, 680));
        CHECK(UICornerstone_HandleHitTest(g_uiInstance, handleT2, 180, 680, &ht) == 1 && ht == 6,
              "T10 t=2 release handle follows new visual bottom-right");
    }
}

void runPerformanceAndTextRefresh() {
    Label* perfLabel = asCtl<Label>("perfLabel");
    Label* refLabel = asCtl<Label>("refLabel");
    EditBox* perfEdit = asCtl<EditBox>("perfEdit");
    EditBox* refEdit = asCtl<EditBox>("refEdit");
    TextArea* perfArea = asCtl<TextArea>("perfArea");
    TextArea* refArea = asCtl<TextArea>("refArea");
    CHECK(perfLabel && refLabel && perfEdit && refEdit && perfArea && refArea,
          "T10 perf/ref controls present");
    if (!perfLabel || !refLabel || !perfEdit || !refEdit || !perfArea || !refArea) return;

    auto* hPerfLabel = UICornerstone_FindControl(g_uiInstance, "perfLabel");
    auto* hPerfEdit = UICornerstone_FindControl(g_uiInstance, "perfEdit");
    auto* hPerfArea = UICornerstone_FindControl(g_uiInstance, "perfArea");
    auto* hRefLabel = UICornerstone_FindControl(g_uiInstance, "refLabel");
    auto* hRefEdit = UICornerstone_FindControl(g_uiInstance, "refEdit");
    auto* hRefArea = UICornerstone_FindControl(g_uiInstance, "refArea");

    int labelLoadBefore = perfLabel->getFontLoadCountForTest();
    int editLoadBefore = perfEdit->getFontLoadCountForTest();
    int areaLoadBefore = perfArea->getFontLoadCountForTest();
    int areaLinesBefore = perfArea->getLineRebuildCountForTest();

    const int steps = 60;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 1; i <= steps; ++i) {
        const float s = 1.0f + 0.3f * static_cast<float>(i) / static_cast<float>(steps);
        UICornerstone_SetControlScale(g_uiInstance, hPerfLabel, s, s);
        UICornerstone_SetControlScale(g_uiInstance, hPerfEdit, s, s);
        UICornerstone_SetControlScale(g_uiInstance, hPerfArea, s, s);
    }
    const long long elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();
    printf("PERF: 60 steps (Label+EditBox+TextArea) elapsed=%lld ms\n", elapsedMs);
    CHECK(elapsedMs < 5000, "T10 60-step drag update duration below 5000ms");

    const int labelLoadDelta = perfLabel->getFontLoadCountForTest() - labelLoadBefore;
    const int editLoadDelta = perfEdit->getFontLoadCountForTest() - editLoadBefore;
    CHECK(labelLoadDelta <= 8 && labelLoadDelta > 0 &&
          perfLabel->getLoadedFontPixelSizeForTest() == static_cast<int>(expectedFontPx(20, 1.3f)),
          "T10 Label quantized font cache bounds reloads + final px");
    CHECK(editLoadDelta <= 8 && editLoadDelta > 0 &&
          perfEdit->getLoadedFontPixelSizeForTest() == static_cast<int>(expectedFontPx(20, 1.3f)),
          "T10 EditBox quantized font cache bounds reloads + final px");
    CHECK(perfArea->isScaleLayoutDirtyForTest() &&
          perfArea->getLineRebuildCountForTest() == areaLinesBefore,
          "T10 TextArea same-frame 60 SetScale defer line rebuild");

    BENCH->update();   // flush dirty TextArea/labels in one frame
    CHECK(!perfArea->isScaleLayoutDirtyForTest() &&
          perfArea->getLineRebuildCountForTest() == areaLinesBefore + 1,
          "T10 TextArea merges same-frame scale changes into single line rebuild");
    CHECK(perfArea->getLoadedFontPixelSizeForTest() == static_cast<int>(expectedFontPx(16, 1.3f)),
          "T10 TextArea final font px quantized");

    // Direct one-shot final scale on reference controls.
    UICornerstone_SetControlScale(g_uiInstance, hRefLabel, 1.3f, 1.3f);
    UICornerstone_SetControlScale(g_uiInstance, hRefEdit, 1.3f, 1.3f);
    UICornerstone_SetControlScale(g_uiInstance, hRefArea, 1.3f, 1.3f);
    BENCH->update();

    CHECK(perfLabel->getLoadedFontPixelSizeForTest() == refLabel->getLoadedFontPixelSizeForTest() &&
          perfLabel->getHotRect().width == refLabel->getHotRect().width &&
          perfLabel->getHotRect().height == refLabel->getHotRect().height &&
          perfLabel->getHotRect().left == refLabel->getHotRect().left &&
          perfLabel->getHotRect().top == refLabel->getHotRect().top,
          "T10 Label final metrics match one-shot scale");
    CHECK(perfEdit->getLoadedFontPixelSizeForTest() == refEdit->getLoadedFontPixelSizeForTest(),
          "T10 EditBox final font matches one-shot scale");
    CHECK(feq(perfArea->getLineHeight(), refArea->getLineHeight()) &&
          perfArea->getCursorLayoutLine(perfArea->getCursorPosition()) ==
          refArea->getCursorLayoutLine(refArea->getCursorPosition()) &&
          perfArea->getScrollX() == refArea->getScrollX() &&
          perfArea->getScrollY() == refArea->getScrollY(),
          "T10 TextArea line height/cursor layout/scroll match one-shot scale");
    // Compare scrollbar ranges/page sizes.
    auto bars = [](TextArea* a) {
        vector<ScrollBar*> out;
        for (auto& ch : a->getChildren()) if (auto* sb = dynamic_cast<ScrollBar*>(ch.get())) out.push_back(sb);
        return out;
    };
    auto pb = bars(perfArea), rb = bars(refArea);
    bool barsOk = (pb.size() == rb.size());
    for (size_t i = 0; barsOk && i < pb.size(); ++i) {
        barsOk = feq(pb[i]->getMaxValue(), rb[i]->getMaxValue(), 0.5f) &&
                  feq(pb[i]->getPageSize(), rb[i]->getPageSize(), 0.5f) &&
                  pb[i]->getVisible() == rb[i]->getVisible();
    }
    CHECK(barsOk, "T10 TextArea scrollbar ranges/states no drift vs one-shot");
}

const char* kLayoutB = R"JSON({
  "components": {
    "Item": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 100, "h": 50 },
        "colors": { "background": { "normal": "#112233FF" } },
        "border-visible": false,
        "children": [
          { "type": "label", "id": "ilab", "rect": { "x": "50%", "y": "20%", "w": "50%", "h": "40%" },
            "caption": "I", "font": { "size": 10 },
            "colors": { "text": { "normal": "#FFFFFFFF" } } }
        ]
      }
    },
    "ActorComp": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 80, "h": 40 },
        "colors": { "background": { "normal": "#222222FF" } },
        "border-visible": false,
        "children": [
          { "type": "image", "id": "img", "rect": { "x": 0, "y": 0, "w": 10, "h": 10 },
            "image": "assets/images/srcrect_split.bmp", "match-parent-rect": true,
            "scale-type": "stretch" }
        ]
      }
    },
    "MenuComp": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 200, "h": 80 },
        "colors": { "background": { "normal": "#222222FF" } },
        "border-visible": false,
        "children": [
          { "type": "menu-bar", "id": "mb", "rect": { "x": 0, "y": 0, "w": 200, "h": 20 } }
        ]
      }
    },
    "WithPlainContainer": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 200, "h": 100 },
        "colors": { "background": { "normal": "#223344FF" } },
        "border-visible": false,
        "children": [
          { "type": "panel", "id": "innerPlain", "rect": { "x": 10, "y": 10, "w": 100, "h": 50 },
            "colors": { "background": { "normal": "#445566FF" } }, "border-visible": false,
            "children": [
              { "type": "label", "id": "innerLabel", "rect": { "x": 0, "y": 0, "w": 30, "h": 10 },
                "caption": "P", "font": { "size": 10 },
                "colors": { "text": { "normal": "#FFFFFFFF" } } }
            ] }
        ]
      }
    }
  },
  "controls": [
    {
      "type": "panel", "id": "stageB", "rect": { "x": 0, "y": 0, "w": 1400, "h": 900 },
      "transparent": true, "border-visible": false,
      "children": [
        { "type": "panel", "id": "hflow", "rect": { "x": 10, "y": 10, "w": 300, "h": 80 },
          "transparent": true, "border-visible": false,
          "layout": { "type": "h-flow", "gap": 10, "padding": { "left": 0, "top": 0, "right": 0, "bottom": 0 } },
          "children": [
            { "type": "label", "id": "hfOrdFixed", "rect": { "x": 0, "y": 0, "w": 40, "h": 20 },
              "caption": "F", "font": { "size": 12 }, "margin": { "left": 0, "top": 0, "right": 0, "bottom": 0 },
              "colors": { "text": { "normal": "#FFFFFFFF" } } },
            { "type": "Item", "id": "hfCardFixed", "rect": { "x": 0, "y": 0, "w": 100, "h": 50 } },
            { "type": "Item", "id": "hfCardFlex", "rect": { "x": 0, "y": 0, "w": 100, "h": 50 }, "flow-weight": 1 }
          ] },
        { "type": "panel", "id": "vflow", "rect": { "x": 10, "y": 110, "w": 200, "h": 150 },
          "transparent": true, "border-visible": false,
          "layout": { "type": "v-flow", "gap": 10, "padding": { "left": 0, "top": 0, "right": 0, "bottom": 0 } },
          "children": [
            { "type": "label", "id": "vfOrdFixed", "rect": { "x": 0, "y": 0, "w": 40, "h": 20 },
              "caption": "V", "font": { "size": 12 }, "margin": { "left": 0, "top": 0, "right": 0, "bottom": 0 },
              "colors": { "text": { "normal": "#FFFFFFFF" } } },
            { "type": "Item", "id": "vfCardFixed", "rect": { "x": 0, "y": 0, "w": 100, "h": 50 } },
            { "type": "Item", "id": "vfCardFlex", "rect": { "x": 0, "y": 0, "w": 100, "h": 50 }, "flow-weight": 1 }
          ] },
        { "type": "panel", "id": "gridP", "rect": { "x": 10, "y": 280, "w": 400, "h": 160 },
          "transparent": true, "border-visible": false,
          "layout": { "type": "grid",
            "columns": [ "100px", "1fr" ], "rows": [ "1fr" ], "gap": 0,
            "padding": { "left": 0, "top": 0, "right": 0, "bottom": 0 } },
          "children": [
            { "type": "Item", "id": "gridFixed", "rect": { "x": 0, "y": 0, "w": 0, "h": 0 },
              "grid": { "row": 0, "col": 0 } },
            { "type": "Item", "id": "gridFlex", "rect": { "x": 0, "y": 0, "w": 0, "h": 0 },
              "grid": { "row": 0, "col": 1 } }
          ] },
        { "type": "panel", "id": "anchorP", "rect": { "x": 10, "y": 460, "w": 400, "h": 200 },
          "transparent": true, "border-visible": false,
          "layout": { "type": "anchor", "padding": { "left": 0, "top": 0, "right": 0, "bottom": 0 } },
          "children": [
            { "type": "Item", "id": "anchorFill", "rect": { "x": 0, "y": 0, "w": 100, "h": 50 }, "anchor": "fill" },
            { "type": "Item", "id": "anchorSX", "rect": { "x": 0, "y": 10, "w": 100, "h": 50 }, "anchor": "stretch-x" },
            { "type": "Item", "id": "anchorSY", "rect": { "x": 15, "y": 0, "w": 100, "h": 50 }, "anchor": "stretch-y" },
            { "type": "label", "id": "anchorTR", "rect": { "x": 0, "y": 0, "w": 80, "h": 30 },
              "anchor": "top-right", "caption": "TR", "font": { "size": 12 },
              "colors": { "text": { "normal": "#FFFFFFFF" } } },
            { "type": "label", "id": "anchorSparse", "rect": { "x": 25, "y": 25, "w": 30, "h": 20 },
              "caption": "S", "font": { "size": 12 },
              "colors": { "text": { "normal": "#FFFFFFFF" } } }
          ] },
        { "type": "panel", "id": "pctParent", "rect": { "x": 650, "y": 10, "w": 400, "h": 120 },
          "transparent": true, "border-visible": false,
          "children": [
            { "type": "Item", "id": "pctComp", "rect": { "x": "25%", "y": "50%", "w": "50%", "h": "25%" } }
          ] },
        { "type": "panel", "id": "plainAbs", "rect": { "x": 650, "y": 230, "w": 300, "h": 150 },
          "transparent": true, "border-visible": false,
          "children": [
            { "type": "label", "id": "plainA", "rect": { "x": 10, "y": 10, "w": 80, "h": 20 },
              "caption": "A", "font": { "size": 12 },
              "colors": { "text": { "normal": "#FFFFFFFF" } } },
            { "type": "label", "id": "plainPct", "rect": { "x": "50%", "y": "50%", "w": "25%", "h": "25%" },
              "caption": "P", "font": { "size": 12 },
              "colors": { "text": { "normal": "#FFFFFFFF" } } },
            { "type": "Item", "id": "plainComp", "rect": { "x": 20, "y": 80, "w": 100, "h": 50 } }
          ] },
        { "type": "WithPlainContainer", "id": "wpc2", "rect": { "x": 650, "y": 460, "w": 400, "h": 200 } },
        { "type": "ActorComp", "id": "actor2", "rect": { "x": 1060, "y": 460, "w": 160, "h": 80 } },
        { "type": "MenuComp", "id": "menu2", "rect": { "x": 650, "y": 670, "w": 400, "h": 160 } }
      ]
    }
  ]
})JSON";

void runLayoutBChecks() {
    // ── T6 h-flow/v-flow external R placement + own derived ──
    Panel* hfFixed = asCtl<Panel>("hfCardFixed");
    Panel* hfFlex = asCtl<Panel>("hfCardFlex");
    Label* hfLab = asCtl<Label>("hfCardFlex__ilab");
    Control* hfOrd = ctl("hfOrdFixed");
    CHECK(hfFixed && hfFlex && hfLab && hfOrd, "T6 flow controls present");
    if (hfFixed && hfFlex && hfLab && hfOrd) {
        CHECK(req(hfOrd->getRect(), 0, 0, 40, 80) && feq(hfOrd->getScaleXX(), 1) &&
              asCtl<Label>("hfOrdFixed")->getLoadedFontPixelSizeForTest() == 12,
              "T11 h-flow ordinary fixed width, font unchanged");
        CHECK(req(hfFixed->getRect(), 50, 0, 100, 80) &&
              feq(hfFixed->getComponentDerivedScaleX(), 1) &&
              feq(hfFixed->getComponentDerivedScaleY(), 1.6f) &&
              feq(hfFixed->getScaleYY(), 1.6f),
              "T6 h-flow fixed Item external R 100x80 -> derived 1x1.6");
        CHECK(req(hfFlex->getRect(), 160, 0, 140, 80) &&
              feq(hfFlex->getComponentDerivedScaleX(), 1.4f) &&
              feq(hfFlex->getComponentDerivedScaleY(), 1.6f) &&
              feq(hfFlex->getScaleXX(), 1.4f) && feq(hfFlex->getScaleYY(), 1.6f),
              "T6 h-flow flex Item external R 140x80 -> derived 1.4x1.6");
        CHECK(req(hfLab->getRect(), 50, 10, 50, 20) &&
              req(hfLab->getDrawRect(), 10 + 160 + 50 * 1.4f, 10 + 10 * 1.6f, 70, 32),
              "T6 flex component internal percent stays D-derived local rect");
    }
    Panel* vfFixed = asCtl<Panel>("vfCardFixed");
    Panel* vfFlex = asCtl<Panel>("vfCardFlex");
    Panel* gridFixed = asCtl<Panel>("gridFixed");
    Panel* gridFlex = asCtl<Panel>("gridFlex");
    CHECK(vfFixed && vfFlex && gridFixed && gridFlex, "T6 vflow/grid controls present");
    if (vfFixed && vfFlex) {
        CHECK(req(vfFixed->getRect(), 0, 30, 200, 50) &&
              feq(vfFixed->getComponentDerivedScaleX(), 2) &&
              feq(vfFixed->getComponentDerivedScaleY(), 1),
              "T6 v-flow fixed Item R 200x50 -> derived 2x1");
        CHECK(req(vfFlex->getRect(), 0, 90, 200, 60) &&
              feq(vfFlex->getComponentDerivedScaleX(), 2) &&
              feq(vfFlex->getComponentDerivedScaleY(), 1.2f),
              "T6 v-flow flex Item R 200x60 -> derived 2x1.2");
    }
    if (gridFixed && gridFlex) {
        CHECK(req(gridFixed->getRect(), 0, 0, 100, 160) &&
              req(gridFlex->getRect(), 100, 0, 300, 160) &&
              feq(gridFlex->getScaleXX(), 3) && feq(gridFlex->getScaleYY(), 3.2f),
              "T6 grid 100px/1fr external R assignment + derived");
    }

    // ── T6 anchor fill/stretch-x/stretch-y + normal/sparse + resize rederive ──
    Panel* anchorP = asCtl<Panel>("anchorP");
    Panel* aFill = asCtl<Panel>("anchorFill");
    Panel* aSX = asCtl<Panel>("anchorSX");
    Panel* aSY = asCtl<Panel>("anchorSY");
    Label* aTR = asCtl<Label>("anchorTR");
    Label* aSparse = asCtl<Label>("anchorSparse");
    CHECK(anchorP && aFill && aSX && aSY && aTR && aSparse, "T6 anchor controls present");
    if (anchorP && aFill && aSX && aSY && aTR && aSparse) {
        CHECK(req(aFill->getRect(), 0, 0, 400, 200) &&
              req(aSX->getRect(), 0, 10, 400, 50) &&
              req(aSY->getRect(), 15, 0, 100, 200),
              "T6 anchor fill/stretch-x/stretch-y initial R");
        CHECK(req(aTR->getRect(), 320, 0, 80, 30) && feq(aTR->getScaleXX(), 1) &&
              req(aSparse->getRect(), 25, 25, 30, 20) &&
              feq(aSparse->getScaleXX(), 1),
              "T6 anchor ordinary top-right fixed size + sparse unchanged");
        auto* anchorH = UICornerstone_FindControl(g_uiInstance, "anchorP");
        int trFontBefore = aTR->getFontLoadCountForTest();
        UICornerstone_SetRect(g_uiInstance, anchorH, 10, 460, 600, 300);
        CHECK(req(aFill->getRect(), 0, 0, 600, 300) &&
              feq(aFill->getComponentDerivedScaleX(), 6) && feq(aFill->getComponentDerivedScaleY(), 6) &&
              req(aSX->getRect(), 0, 10, 600, 50) &&
              feq(aSX->getComponentDerivedScaleX(), 6) && feq(aSX->getComponentDerivedScaleY(), 1) &&
              req(aSY->getRect(), 15, 0, 100, 300) &&
              feq(aSY->getComponentDerivedScaleX(), 1) && feq(aSY->getComponentDerivedScaleY(), 6),
              "T6 anchor parent resize rederives component R scale");
        CHECK(req(aTR->getRect(), 520, 0, 80, 30) && feq(aTR->getScaleXX(), 1) &&
              aTR->getFontLoadCountForTest() == trFontBefore &&
              req(aSparse->getRect(), 25, 25, 30, 20),
              "T6 anchor resize keeps ordinary top-right size/font/sparse rect");
    }

    // ── T6/T8 percent parent -> component external R + internal percent D ──
    Panel* pctParent = asCtl<Panel>("pctParent");
    Panel* pctComp = asCtl<Panel>("pctComp");
    Label* pctLab = asCtl<Label>("pctComp__ilab");
    CHECK(pctParent && pctComp && pctLab, "T6/T8 percent controls present");
    if (pctParent && pctComp && pctLab) {
        CHECK(req(pctComp->getRect(), 100, 60, 200, 30) &&
              feq(pctComp->getComponentDerivedScaleX(), 2) &&
              feq(pctComp->getComponentDerivedScaleY(), 0.6f) &&
              req(pctComp->getDrawRect(), 750, 70, 200, 30) &&
              req(pctLab->getRect(), 50, 10, 50, 20),
              "T6/T8 percent instance R resolved by parent, derived 2x0.6, internal percent D");
        auto* ppH = UICornerstone_FindControl(g_uiInstance, "pctParent");
        UICornerstone_SetRect(g_uiInstance, ppH, 650, 10, 600, 200);
        CHECK(req(pctComp->getRect(), 150, 100, 300, 50) &&
              feq(pctComp->getComponentDerivedScaleX(), 3) &&
              feq(pctComp->getComponentDerivedScaleY(), 1) &&
              req(pctComp->getDrawRect(), 800, 110, 300, 50) &&
              req(pctLab->getRect(), 50, 10, 50, 20),
              "T6/T8 parent resize re-resolves percent R (markers preserved) + internal D");
    }

    // ── T11 ordinary absolute container: no child scaling, percent reflow ──
    Panel* plainAbs = asCtl<Panel>("plainAbs");
    Label* plainA = asCtl<Label>("plainA");
    Label* plainPct = asCtl<Label>("plainPct");
    Panel* plainComp = asCtl<Panel>("plainComp");
    CHECK(plainAbs && plainA && plainPct && plainComp, "T11 plainAbs controls present");
    if (plainAbs && plainA && plainPct && plainComp) {
        int plainAFont = plainA->getFontLoadCountForTest();
        CHECK(req(plainA->getRect(), 10, 10, 80, 20) &&
              req(plainPct->getRect(), 150, 75, 75, 37.5f) &&
              req(plainComp->getRect(), 20, 80, 100, 50) &&
              feq(plainComp->getScaleXX(), 1),
              "T11 ordinary absolute initial rects + percent");
        auto* paH = UICornerstone_FindControl(g_uiInstance, "plainAbs");
        UICornerstone_SetRect(g_uiInstance, paH, 650, 230, 400, 200);
        CHECK(req(plainA->getRect(), 10, 10, 80, 20) &&
              feq(plainA->getScaleXX(), 1) && plainA->getLoadedFontPixelSizeForTest() == 12 &&
              plainA->getFontLoadCountForTest() == plainAFont &&
              req(plainPct->getRect(), 200, 100, 100, 50) &&
              feq(plainPct->getScaleXX(), 1) &&
              plainPct->getLoadedFontPixelSizeForTest() == 12 &&
              req(plainComp->getRect(), 20, 80, 100, 50) &&
              feq(plainComp->getScaleXX(), 1) && feq(plainComp->getScaleYY(), 1),
              "T11 ordinary panel resize: absolute child unchanged, percent recomputed, no font/line scale");
        UICornerstone_SetRect(g_uiInstance, paH, 720, 250, 400, 200);
        CHECK(req(plainA->getDrawRect(), 730, 260, 80, 20) &&
              req(plainPct->getDrawRect(), 920, 350, 100, 50) &&
              req(plainComp->getDrawRect(), 740, 330, 100, 50),
              "T11 moving ordinary container translates children (local rects unchanged)");
        CHECK(req(plainA->getRect(), 10, 10, 80, 20) &&
              req(plainPct->getRect(), 200, 100, 100, 50) &&
              req(plainComp->getRect(), 20, 80, 100, 50),
              "T11 local child rects stay after container move");
    }

    // ── T11 component template inner ordinary container scales visually, not re-layout ──
    Panel* wpc2 = asCtl<Panel>("wpc2");
    Panel* innerPlain = asCtl<Panel>("wpc2__innerPlain");
    Label* innerLabel = asCtl<Label>("wpc2__innerLabel");
    CHECK(wpc2 && innerPlain && innerLabel, "T11 inner ordinary container present");
    if (wpc2 && innerPlain && innerLabel) {
        CHECK(req(wpc2->getRect(), 650, 460, 400, 200) &&
              feq(wpc2->getScaleXX(), 2) &&
              req(innerPlain->getRect(), 10, 10, 100, 50) &&
              feq(innerPlain->getScaleXX(), 2) &&
              req(innerPlain->getDrawRect(), 650 + 20, 460 + 20, 200, 100) &&
              req(innerLabel->getRect(), 0, 0, 30, 10) &&
              req(innerLabel->getDrawRect(), 650 + 20, 460 + 20, 60, 20),
              "T11 template inner ordinary container uses D layout + outer composite visual 2x");
    }

    // ── T11 Actor match-parent-rect under 2x component root (no double scale) ──
    Panel* actorRoot = asCtl<Panel>("actor2");
    Actor* actor = asCtl<Actor>("actor2__img");
    CHECK(actorRoot && actor, "T11 ActorComp controls present");
    if (actorRoot && actor) {
        CHECK(req(actor->getRect(), 0, 0, 80, 40) &&
              req(actor->getDrawRect(), 1060, 460, 160, 80) &&
              feq(actor->getScaleXX(), 2) && feq(actor->getScaleYY(), 2),
              "T11 Actor match-parent-rect local D visual R (2x no double scale)");
        actorRoot->setContext(actorRoot->getContext());
        g_uiInstance->flushNestedPartReapply();
        CHECK(req(actor->getRect(), 0, 0, 80, 40) &&
              req(actor->getDrawRect(), 1060, 460, 160, 80),
              "T11 Actor match-parent-rect stays D after root recreate/load");
    }

    // ── T11 MenuBar parent width uses getLocalRect (D) not external R ──
    Panel* menuRoot = asCtl<Panel>("menu2");
    MenuBar* mb = asCtl<MenuBar>("menu2__mb");
    CHECK(menuRoot && mb, "T11 MenuComp/MenuBar present");
    if (menuRoot && mb) {
        auto* menuRootH = UICornerstone_FindControl(g_uiInstance, "menu2");
        mb->setManualPosition(false);
        CHECK(UICornerstone_SetControlScale(g_uiInstance, menuRootH, 1.1f, 1.1f) == 1,
              "T11 MenuBar trigger scale refresh via component root t");
        CHECK(req(mb->getRect(), 0, 0, 200, mb->getRect().height) &&
              feq(mb->getScaleXX(), 2.2f) && feq(mb->getScaleYY(), 2.2f),
              "T11 MenuBar width uses parent local design D=200 (not external R=400)");
    }
}

struct LegacyFallbackCase {
    const char* tag;
    const char* templateBody;
    const char* label;
};

void runLegacyFallbackGroup() {
    const LegacyFallbackCase cases[] = {
        { "missing", R"JSON("type":"panel","children":[{"type":"label","id":"t","rect":{"x":1,"y":2,"w":30,"h":10},"caption":"X","font":{"size":12}}])JSON",
          "T8 template root missing rect -> legacy fallback scale 1" },
        { "nonobj", R"JSON("type":"panel","rect":"oops","children":[{"type":"label","id":"t","rect":{"x":1,"y":2,"w":30,"h":10},"caption":"X","font":{"size":12}}])JSON",
          "T8 template root rect non-object -> legacy fallback scale 1" },
        { "wzero", R"JSON("type":"panel","rect":{"x":0,"y":0,"w":0,"h":50},"children":[{"type":"label","id":"t","rect":{"x":1,"y":2,"w":30,"h":10},"caption":"X","font":{"size":12}}])JSON",
          "T8 template root w<=0 -> legacy fallback scale 1" },
        { "hneg", R"JSON("type":"panel","rect":{"x":0,"y":0,"w":100,"h":-5},"children":[{"type":"label","id":"t","rect":{"x":1,"y":2,"w":30,"h":10},"caption":"X","font":{"size":12}}])JSON",
          "T8 template root h<0 -> legacy fallback scale 1" },
        { "wpct", R"JSON("type":"panel","rect":{"x":0,"y":0,"w":"50%","h":50},"children":[{"type":"label","id":"t","rect":{"x":1,"y":2,"w":30,"h":10},"caption":"X","font":{"size":12}}])JSON",
          "T8 template root w percent string -> legacy fallback scale 1" },
        { "wbad", R"JSON("type":"panel","rect":{"x":0,"y":0,"w":"bad","h":50},"children":[{"type":"label","id":"t","rect":{"x":1,"y":2,"w":30,"h":10},"caption":"X","font":{"size":12}}])JSON",
          "T8 template root w non-number -> legacy fallback scale 1" },
    };
    string json = "{\"components\":{";
    for (int i = 0; i < 6; ++i) {
        if (i) json += ",";
        json += "\"L" + to_string(i) + "\":{\"template\":{" + cases[i].templateBody + "}}";
    }
    json += "},\"controls\":[";
    for (int i = 0; i < 6; ++i) {
        if (i) json += ",";
        json += "{\"type\":\"L" + to_string(i) + "\",\"id\":\"la" + to_string(i) +
                "\",\"rect\":{\"x\":0,\"y\":10,\"w\":120,\"h\":60}}";
    }
    json += "]}";
    bool ok = UICornerstone_LoadLayout(g_uiInstance, json.c_str()) == 1;
    CHECK(ok, "T8 legacy fallback group layout load");
    if (!ok) return;
    for (int i = 0; i < 6; ++i) {
        string rid = "la" + to_string(i);
        string lid = rid + "__t";
        Control* root = ctl(rid.c_str());
        auto* impl = dynamic_cast<ControlImpl*>(root);
        Label* lab = asCtl<Label>(lid.c_str());
        CHECK(root && impl && !impl->isComponentRoot() &&
              req(root->getRect(), 0, 10, 120, 60) &&
              req(root->getDrawRect(), 0, 10, 120, 60) && feq(root->getScaleXX(), 1) &&
              lab && feq(lab->getScaleXX(), 1),
              cases[i].label);
    }
}

void runMixedEdgeGroup() {
    // non-panel Button/EditBox fallback + old xScale/yScale ignored + template t=2 preserved
    bool ok = UICornerstone_LoadLayout(g_uiInstance, R"JSON({
      "components":{
        "Btn":{"template":{"type":"button","rect":{"x":0,"y":0,"w":100,"h":40},"caption":"X"}},
        "Ed":{"template":{"type":"edit-box","rect":{"x":0,"y":0,"w":100,"h":40},"font":{"size":16}}},
        "C1":{"template":{"type":"panel","rect":{"x":15,"y":25,"w":100,"h":50},
          "children":[{"type":"label","id":"t","rect":{"x":10,"y":10,"w":40,"h":20},"caption":"T","font":{"size":10}}]}},
        "C2":{"template":{"type":"panel","rect":{"x":0,"y":0,"w":100,"h":50},"scale":{"x":2,"y":2},"children":[]}}
      },
      "controls":[
        {"type":"Btn","id":"btnA","rect":{"x":10,"y":20,"w":120,"h":60}},
        {"type":"Ed","id":"edA","rect":{"x":10,"y":20,"w":120,"h":60}},
        {"type":"C1","id":"c1","rect":{"x":0,"y":0,"w":200,"h":100},"xScale":3,"yScale":4,"scale":{"x":5,"y":6}},
        {"type":"C1","id":"c1b","rect":{"x":0,"y":0,"w":200,"h":100}},
        {"type":"C2","id":"c2a","rect":{"x":0,"y":0,"w":200,"h":100}},
        {"type":"C2","id":"c2b","rect":{"x":0,"y":0,"w":200,"h":100},"scale":{"x":5,"y":6}}
      ]})JSON") == 1;
    CHECK(ok, "T8 mixed edge group layout load");
    if (!ok) return;
    Button* b = asCtl<Button>("btnA");
    EditBox* e = asCtl<EditBox>("edA");
    Panel* c1 = asCtl<Panel>("c1");
    Label* c1Lab = asCtl<Label>("c1__t");
    Panel* c1b = asCtl<Panel>("c1b");
    Panel* c2a = asCtl<Panel>("c2a");
    Panel* c2b = asCtl<Panel>("c2b");
    bool okBtns = b && e && !dynamic_cast<ControlImpl*>(b)->isComponentRoot() &&
        !dynamic_cast<ControlImpl*>(e)->isComponentRoot() &&
        req(b->getRect(), 10, 20, 120, 60) && feq(b->getScaleXX(), 1) &&
        req(e->getRect(), 10, 20, 120, 60) && feq(e->getScaleXX(), 1) &&
        e->getLoadedFontPixelSizeForTest() == 16;
    CHECK(okBtns, "T8 non-panel Button/EditBox template root runtime legacy fallback");
    float lx = -1, ly = -1;
    UICornerstone_GetControlScale(g_uiInstance, UICornerstone_FindControl(g_uiInstance, "c1"), &lx, &ly);
    CHECK(c1 && c1Lab && feq(lx, 1) && feq(ly, 1) &&
          feq(c1->getScaleXX(), 2) && feq(c1->getScaleYY(), 2) &&
          req(c1->getRect(), 0, 0, 200, 100) &&
          req(c1Lab->getDrawRect(), 20, 20, 80, 40),
          "T8 old xScale/yScale + instance scale ignored (template t=1, derived 2)");
    CHECK(c1b && req(c1b->getRect(), 0, 0, 200, 100) && feq(c1b->getScaleXX(), 2),
          "T8 template root x/y 15/25 does not offset instance child design layout");
    float lx2 = -1, ly2 = -1;
    UICornerstone_GetControlScale(g_uiInstance, UICornerstone_FindControl(g_uiInstance, "c2a"), &lx2, &ly2);
    CHECK(c2a && c2b && feq(lx2, 2) && feq(ly2, 2) &&
          feq(c2a->getScaleXX(), 4) && feq(c2a->getScaleYY(), 4) &&
          feq(c2b->getScaleXX(), 4) && feq(c2b->getScaleYY(), 4),
          "T8 template t=2 preserved; instance scale does not override (S=t*s_d=4)");
}

struct ExternalRectCase {
    const char* id;
    const char* extraRect;
    float l, t, w, h, sx, sy;
    const char* label;
};

void runExternalRectGroup() {
    // C component D=100x50; all rect variants share one layout load (percent-zero fallback included).
    string json = R"JSON({"components":{"C":{"template":{"type":"panel","rect":{"x":0,"y":0,"w":100,"h":50},
        "children":[{"type":"label","id":"t","rect":{"x":10,"y":10,"w":40,"h":20},"caption":"T","font":{"size":10}}]}}},
        "controls":[)JSON";
    const string rectParts[] = {
        "",
        R"JSON("rect":[1,2,3])JSON",
        R"JSON("rect":{"w":200,"h":100})JSON",
        R"JSON("rect":{"x":10,"y":20,"w":200})JSON",
        R"JSON("rect":{"x":0,"y":0,"w":200,"h":-50})JSON",
        R"JSON("rect":{"x":-20,"y":-10,"w":200,"h":100})JSON",
        R"JSON("rect":{"x":true,"y":0,"w":200,"h":100})JSON",
        R"JSON("rect":{"x":0,"y":0,"w":"0%","h":50})JSON"
    };
    for (int i = 0; i < 8; ++i) {
        if (i) json += ",";
        json += string("{\"type\":\"C\",\"id\":\"er") + to_string(i) + "\"" +
                ((rectParts[i].empty()) ? string() : string(",") + rectParts[i]) + "}";
    }
    json += R"JSON(,{"type":"panel","id":"pzero","rect":{"x":0,"y":0,"w":0,"h":0},"transparent":true,"border-visible":false,
        "children":[{"type":"C","id":"cPctZero","rect":{"x":"50%","y":"50%","w":"50%","h":"50%"}}]}]})JSON";
    bool ok = UICornerstone_LoadLayout(g_uiInstance, json.c_str()) == 1;
    CHECK(ok, "T8 external rect edge group layout load");
    if (!ok) return;
    const ExternalRectCase cases[] = {
        { "er0", "", 0, 0, 100, 50, 1, 1, "T8 instance rect missing -> R=D" },
        { "er1", "", 0, 0, 100, 50, 1, 1, "T8 instance rect non-object -> R=D" },
        { "er2", "", 0, 0, 200, 100, 2, 2, "T8 instance rect missing x/y -> default 0 + scale 2" },
        { "er3", "", 0, 0, 100, 50, 1, 1, "T8 instance rect missing h -> fallback R=D" },
        { "er4", "", 0, 0, 100, 50, 1, 1, "T8 instance rect negative h -> fallback R=D" },
        { "er5", "", -20, -10, 200, 100, 2, 2, "T8 instance rect negative x/y allowed" },
        { "er6", "", 0, 0, 200, 100, 2, 2, "T8 instance rect non-number x ignored -> 0" },
        { "er7", "", 0, 0, 100, 50, 1, 1, "T8 instance rect percent 0% -> fallback R=D" }
    };
    for (const auto& c : cases) {
        Panel* root = asCtl<Panel>(c.id);
        string lid = string(c.id) + "__t";
        Label* lab = asCtl<Label>(lid.c_str());
        CHECK(root && lab && root->isComponentRoot() &&
              req(root->getRect(), c.l, c.t, c.w, c.h) &&
              feq(root->getComponentDerivedScaleX(), c.sx) &&
              feq(root->getComponentDerivedScaleY(), c.sy) &&
              std::isfinite(root->getScaleXX()) && std::isfinite(root->getScaleYY()),
              c.label);
    }
    Panel* pz = asCtl<Panel>("cPctZero");
    CHECK(pz && pz->isComponentRoot() && req(pz->getRect(), 0, 0, 100, 50) &&
          feq(pz->getScaleXX(), 1) && feq(pz->getScaleYY(), 1),
          "T8 percent instance R resolving to 0 falls back to design D");
}

void runReloadAndRuntimeChecks() {
    // T8 NaN runtime denominator protection + invalid design guard (C++ path)
    {
        Panel p(nullptr, SRect(0, 0, 100, 50));
        p.markAsComponentRoot(100, 50);
        p.applyComponentExternalRect(SRect(0, 0, std::numeric_limits<float>::quiet_NaN(), 50));
        CHECK(p.isComponentRoot() && std::isfinite(p.getScaleXX()) && std::isfinite(p.getScaleYY()) &&
              feq(p.getScaleXX(), 1) && feq(p.getScaleYY(), 1) &&
              feq(p.getLocalRect().width, 100) && feq(p.getLocalRect().height, 50),
              "T8 runtime NaN external R keeps finite derived fallback 1 + local D");
        p.applyComponentExternalRect(SRect(0, 0, 200, 100));
        CHECK(feq(p.getScaleXX(), 2) && feq(p.getScaleYY(), 2),
              "T8 runtime valid external R after invalid computes derived 2");
        Panel q(nullptr, SRect(0, 0, 100, 50));
        q.markAsComponentRoot(std::numeric_limits<float>::infinity(), 50);
        CHECK(!q.isComponentRoot(), "T8 markAsComponentRoot rejects invalid design size");
    }

    // T7 template D change reload: explicit R rederives; new instance default R=D
    {
        string first = R"JSON({"components":{"C":{"template":{"type":"panel","rect":{"x":0,"y":0,"w":100,"h":50},
            "children":[{"type":"label","id":"t","rect":{"x":10,"y":10,"w":40,"h":20},"caption":"T"}]}}},
            "controls":[{"type":"C","id":"c","rect":{"x":0,"y":0,"w":200,"h":100}}]})JSON";
        bool ok1 = UICornerstone_LoadLayout(g_uiInstance, first.c_str()) == 1;
        Panel* c1 = asCtl<Panel>("c");
        CHECK(ok1 && c1 && req(c1->getRect(), 0, 0, 200, 100) && feq(c1->getScaleXX(), 2),
              "T7 template D=100x50 instance R=200x100 -> s_d=2 before reload");
        string second = R"JSON({"components":{"C":{"template":{"type":"panel","rect":{"x":0,"y":0,"w":200,"h":100},
            "children":[{"type":"label","id":"t","rect":{"x":10,"y":10,"w":40,"h":20},"caption":"T"}]}}},
            "controls":[{"type":"C","id":"c","rect":{"x":0,"y":0,"w":200,"h":100}},
                        {"type":"C","id":"c2"}]})JSON";
        bool ok2 = UICornerstone_LoadLayout(g_uiInstance, second.c_str()) == 1;
        Panel* c = asCtl<Panel>("c");
        Panel* c2 = asCtl<Panel>("c2");
        CHECK(ok2 && c && c2 && req(c->getRect(), 0, 0, 200, 100) &&
              feq(c->getScaleXX(), 1) && feq(c->getScaleYY(), 1) &&
              req(c2->getRect(), 0, 0, 200, 100) && feq(c2->getScaleXX(), 1),
              "T7 template D reload keeps explicit R and rederives; missing instance R=D");
    }
}

void runCopyAssignmentCheck() {
    Panel src(nullptr, SRect(0, 0, 100, 50));
    src.markAsComponentRoot(100, 50);
    src.applyComponentExternalRect(SRect(10, 20, 200, 100));
    CHECK(src.isComponentRoot() && req(src.getRect(), 10, 20, 200, 100) &&
          req(src.getLocalRect(), 10, 20, 100, 50) &&
          feq(src.getScaleXX(), 2) && feq(src.getScaleYY(), 2),
          "T7 component root metadata source setup");
    Panel cp(src);
    CHECK(cp.isComponentRoot() && req(cp.getRect(), 10, 20, 200, 100) &&
          req(cp.getLocalRect(), 10, 20, 100, 50) &&
          feq(cp.getComponentDesignW(), 100) && feq(cp.getComponentDesignH(), 50) &&
          feq(cp.getComponentDerivedScaleX(), 2) && feq(cp.getComponentDerivedScaleY(), 2) &&
          feq(cp.getScaleXX(), 2) && feq(cp.getScaleYY(), 2),
          "T7 copy constructor preserves component root D/R metadata (empty parent)");
    Panel assigned(nullptr, SRect(0, 0, 10, 10));
    assigned = src;
    CHECK(assigned.isComponentRoot() && req(assigned.getRect(), 10, 20, 200, 100) &&
          req(assigned.getLocalRect(), 10, 20, 100, 50) &&
          feq(assigned.getComponentDesignW(), 100) && feq(assigned.getComponentDesignH(), 50) &&
          feq(assigned.getComponentDerivedScaleX(), 2) && feq(assigned.getComponentDerivedScaleY(), 2) &&
          feq(assigned.getScaleXX(), 2) && feq(assigned.getScaleYY(), 2),
          "T7 assignment preserves component root D/R metadata (empty parent)");
}

bool textAreaMetricsEqual(TextArea* a, TextArea* b) {
    if (!a || !b) return false;
    if (a->getLoadedFontPixelSizeForTest() != b->getLoadedFontPixelSizeForTest()) return false;
    if (!feq(a->getLineHeight(), b->getLineHeight(), 0.01f)) return false;
    if (a->getCursorLayoutLine(a->getCursorPosition()) != b->getCursorLayoutLine(b->getCursorPosition())) return false;
    if (a->getScrollX() != b->getScrollX() || a->getScrollY() != b->getScrollY()) return false;
    auto bars = [](TextArea* t) {
        vector<ScrollBar*> out;
        for (auto& ch : t->getChildren()) if (auto* sb = dynamic_cast<ScrollBar*>(ch.get())) out.push_back(sb);
        return out;
    };
    auto ab = bars(a), bb = bars(b);
    if (ab.size() != bb.size()) return false;
    for (size_t i = 0; i < ab.size(); ++i) {
        if (ab[i]->getVisible() != bb[i]->getVisible()) return false;
        if (!feq(ab[i]->getMaxValue(), bb[i]->getMaxValue(), 0.5f)) return false;
        if (!feq(ab[i]->getPageSize(), bb[i]->getPageSize(), 0.5f)) return false;
        if (!feq(ab[i]->getValue(), bb[i]->getValue(), 0.5f)) return false;
    }
    return true;
}

shared_ptr<ScaleProbeTextArea> makeScaleProbeArea(const SRect& rect, const string& text) {
    auto area = make_shared<ScaleProbeTextArea>(nullptr, rect);
    area->setFontSize(16);
    area->setWordWrap(true);
    area->setText(text);
    area->setNormalStateBGColor(SColor(0, 0, 0, 255));
    area->setBorderVisible(false);
    area->setTextNormalStateColor(SColor(255, 255, 255, 255));
    BENCH->addControl(area);
    area->create();
    area->setVisible(true);
    return area;
}

// CR16001-CR1：不可见 TextArea（word-wrap=true 长行多行）+ 缩放变化期间保留 dirty，
// 不得用旧字体重建；可见且新字号字体加载成功（含延迟 provider 恢复）后一次完整重建，
// 最终行缓存/滚动范围/光标布局/渲染像素与可见一次性缩放一致。
void runHiddenWordWrapTextAreaChecks() {
    const string longText =
        "0123456789abcdefghijklmnop\n"
        "ABCDEFGHIJKLMNOPQRSTUVWX\n"
        "Tail.";

    g_hiddenArea = makeScaleProbeArea(SRect(60, 680, 210, 130), longText);
    g_hiddenRef = makeScaleProbeArea(SRect(460, 680, 210, 130), longText);
    g_delayedArea = makeScaleProbeArea(SRect(860, 680, 210, 130), longText);
    g_hiddenArea->update();
    g_hiddenRef->update();
    g_delayedArea->update();   // 可见基线：字体 16px、行缓存建立
    CHECK(g_hiddenArea && g_hiddenRef && g_delayedArea &&
          g_hiddenArea->getLoadedFontPixelSizeForTest() == 16 &&
          g_hiddenArea->getLineRebuildCountForTest() > 0 &&
          !g_hiddenArea->isScaleLayoutDirtyForTest() &&
          !g_delayedArea->isScaleLayoutDirtyForTest(),
          "CR1 hidden TextArea baseline 16px visible layout");

    // 场景 A：隐藏 TextArea 缩放 → 多帧 update 不得误清 dirty / 误重建
    g_hiddenArea->setVisible(false);
    g_hiddenArea->setScale(1.5f, 1.5f);
    const int hiddenBaseLines = g_hiddenArea->getLineRebuildCountForTest();
    const int hiddenBaseLoads = g_hiddenArea->getFontLoadCountForTest();
    for (int i = 0; i < 3; ++i) g_hiddenArea->update();
    CHECK(g_hiddenArea->isScaleLayoutDirtyForTest() &&
          g_hiddenArea->getLineRebuildCountForTest() == hiddenBaseLines &&
          g_hiddenArea->getLoadedFontPixelSizeForTest() == 16 &&
          g_hiddenArea->getFontLoadCountForTest() == hiddenBaseLoads,
          "CR1 hidden TextArea multi-frame update preserves dirty/no old-font rebuild");
    g_hiddenArea->setVisible(true);
    g_hiddenArea->update();
    CHECK(!g_hiddenArea->isScaleLayoutDirtyForTest() &&
          g_hiddenArea->getLineRebuildCountForTest() == hiddenBaseLines + 1 &&
          g_hiddenArea->getLoadedFontPixelSizeForTest() == 24,
          "CR1 hidden TextArea reveal loads 24px font and rebuilds once");

    // 场景 B：隐藏/显示期间 provider 暂不可用（延迟加载）→ 恢复后一次性完整重建
    g_delayedArea->setVisible(false);
    g_delayedArea->blockProvider = true;
    g_delayedArea->setScale(1.5f, 1.5f);
    const int delayedBaseLines = g_delayedArea->getLineRebuildCountForTest();
    const int delayedBaseLoads = g_delayedArea->getFontLoadCountForTest();
    for (int i = 0; i < 3; ++i) g_delayedArea->update();
    CHECK(g_delayedArea->isScaleLayoutDirtyForTest() &&
          g_delayedArea->getLineRebuildCountForTest() == delayedBaseLines &&
          g_delayedArea->getLoadedFontPixelSizeForTest() == 16 &&
          g_delayedArea->getFontLoadCountForTest() == delayedBaseLoads,
          "CR1 delayed hidden TextArea preserves dirty/no rebuild");
    g_delayedArea->setVisible(true);
    for (int i = 0; i < 3; ++i) g_delayedArea->update();
    CHECK(g_delayedArea->isScaleLayoutDirtyForTest() &&
          g_delayedArea->getLineRebuildCountForTest() == delayedBaseLines &&
          g_delayedArea->getLoadedFontPixelSizeForTest() == 16 &&
          g_delayedArea->getFontLoadCountForTest() == delayedBaseLoads,
          "CR1 delayed provider visible keeps dirty/no old-font rebuild until font ready");
    g_delayedArea->blockProvider = false;
    g_delayedArea->update();
    CHECK(!g_delayedArea->isScaleLayoutDirtyForTest() &&
          g_delayedArea->getLineRebuildCountForTest() == delayedBaseLines + 1 &&
          g_delayedArea->getLoadedFontPixelSizeForTest() == 24 &&
          g_delayedArea->getFontLoadCountForTest() == delayedBaseLoads + 1,
          "CR1 provider recovery loads font and rebuilds once");

    // 可见一次性缩放参照
    g_hiddenRef->setScale(1.5f, 1.5f);
    g_hiddenRef->update();
    CHECK(textAreaMetricsEqual(g_hiddenArea.get(), g_hiddenRef.get()),
          "CR1 hidden-scaled TextArea metrics/scrollbars/cursor match visible one-shot");
    CHECK(textAreaMetricsEqual(g_delayedArea.get(), g_hiddenRef.get()),
          "CR1 delayed-font TextArea metrics/scrollbars/cursor match visible one-shot");
}

void runPerfPixelCompare() {
    Label* perfLabel = asCtl<Label>("perfLabel");
    Label* refLabel = asCtl<Label>("refLabel");
    EditBox* perfEdit = asCtl<EditBox>("perfEdit");
    EditBox* refEdit = asCtl<EditBox>("refEdit");
    Pixels pL = captureControlRegion(perfLabel);
    Pixels rL = captureControlRegion(refLabel);
    Pixels pE = captureControlRegion(perfEdit);
    Pixels rE = captureControlRegion(refEdit);
    Pixels pA = captureControlRegion(asCtl<TextArea>("perfArea"));
    Pixels rA = captureControlRegion(asCtl<TextArea>("refArea"));
    CHECK(pL.valid() && rL.valid() && pL.w == rL.w && pL.h == rL.h &&
          pL.data == rL.data,
          "T10 Label final rendered pixels equal one-shot scale");
    CHECK(pE.valid() && rE.valid() && pE.w == rE.w && pE.h == rE.h &&
          pE.data == rE.data,
          "T10 EditBox final rendered pixels equal one-shot scale");
    CHECK(pA.valid() && rA.valid() && pA.w == rA.w && pA.h == rA.h &&
          pA.data == rA.data,
          "T10 TextArea final rendered pixels equal one-shot scale");

    // CR16001-CR1：隐藏缩放/延迟加载恢复后的 TextArea 渲染像素与可见一次性缩放一致
    Pixels hiddenPx = captureExactDrawRect(g_hiddenArea.get());
    Pixels hiddenRefPx = captureExactDrawRect(g_hiddenRef.get());
    Pixels delayedPx = captureExactDrawRect(g_delayedArea.get());
    CHECK(hiddenPx.valid() && hiddenRefPx.valid() &&
          hiddenPx.w == hiddenRefPx.w && hiddenPx.h == hiddenRefPx.h &&
          hiddenPx.data == hiddenRefPx.data,
          "CR1 hidden-scaled TextArea rendered pixels equal visible one-shot");
    CHECK(delayedPx.valid() && hiddenRefPx.valid() &&
          delayedPx.w == hiddenRefPx.w && delayedPx.h == hiddenRefPx.h &&
          delayedPx.data == hiddenRefPx.data,
          "CR1 delayed-font TextArea rendered pixels equal visible one-shot");
}

} // namespace

class ComponentInstanceScaleApp : public AppCallbacks {
    int m_frame = 0;
    int m_phase = 0;
    bool m_done = false;
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_component_instance_scale");
        BENCH->setOnInitial([](shared_ptr<Bench>) {
            CHECK(UICornerstone_LoadLayout(g_uiInstance, kMainLayout) == 1,
                  "main component scale layout load");
        });
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
        ++m_frame;
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(10, 20, 30, 255));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (m_frame < 3 || m_done) return;
        switch (m_phase) {
        case 0:
            runCoreGeometryAndParts();
            runPixelProbes();
            runLifecycleAndApi();
            runPerformanceAndTextRefresh();
            runHiddenWordWrapTextAreaChecks();
            m_phase = 1;
            break;
        case 1:
            runPerfPixelCompare();
            CHECK(UICornerstone_LoadLayout(g_uiInstance, kLayoutB) == 1,
                  "external layout B load");
            BENCH->update();
            runLayoutBChecks();
            runLegacyFallbackGroup();
            runMixedEdgeGroup();
            runExternalRectGroup();
            runReloadAndRuntimeChecks();
            runCopyAssignmentCheck();
            printResult();
            m_done = true;
            break;
        default:
            break;
        }
    }
    void onQuit() override {}
    static void printResult() {
        printf("== CR20261216001 component instance scale: pass=%d fail=%d ==\n", g_pass, g_fail);
        fflush(stdout);
    }
};

int main(int argc, char* argv[]) {
    return TestRunMain<ComponentInstanceScaleApp>(argc, argv);
}
