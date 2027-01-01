// CR20261231001 + CR20261230002 D4：TextArea/CodeEditor 大圆角滚动条内缩、受管厚度与 GetPtr
#define NOMINMAX
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>

#include "Bench.h"
#include "CodeEditor.h"
#include "ControlBase.h"
#include "PropertyNames.h"
#include "ScrollBar.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "TextArea.h"
#include "UICornerstoneAPI.h"

using namespace std;

struct TextAreaTestAccess {
    static shared_ptr<ScrollBar> v(TextArea* t) { return t ? t->m_vScrollBar : nullptr; }
    static shared_ptr<ScrollBar> h(TextArea* t) { return t ? t->m_hScrollBar : nullptr; }
    static float eff(TextArea* t) { return t ? t->getEffectiveScrollbarThickness() : 0.0f; }
    static void insets(TextArea* t, float& x, float& y) { x = y = 0.0f; if (t) t->computeCornerInsets(x, y); }
};

struct CodeEditorTestAccess {
    static shared_ptr<ScrollBar> v(CodeEditor* c) { return TextAreaTestAccess::v(static_cast<TextArea*>(c)); }
    static shared_ptr<ScrollBar> h(CodeEditor* c) { return TextAreaTestAccess::h(static_cast<TextArea*>(c)); }
    static float eff(CodeEditor* c) { return TextAreaTestAccess::eff(static_cast<TextArea*>(c)); }
};

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

bool feq(float a, float b, float eps = 0.05f) { return std::fabs(a - b) <= eps; }

uint32_t readPixel(int x, int y) {
    auto* dev = BENCH ? BENCH->getRenderDevice() : nullptr;
    if (!dev) return 0u;
    dev->flush();
    uint32_t px = 0u;
    dev->readPixels(&px, SRect((float)x, (float)y, 1.0f, 1.0f));
    return px;
}

bool g_done = false;
int g_frame = 0;

Control* findCtl(const char* id) {
    return static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, id));
}

void runChecks() {
    auto* ta = dynamic_cast<TextArea*>(findCtl("taCorner"));
    auto* ce = dynamic_cast<CodeEditor*>(findCtl("ceCorner"));
    auto* taTheme = dynamic_cast<TextArea*>(findCtl("taTheme"));
    auto* taScaled = dynamic_cast<TextArea*>(findCtl("taScaled"));
    CHECK(ta && ce && taTheme && taScaled, "controls found");
    if (taScaled) {
        float six = 0.0f, siy = 0.0f;
        TextAreaTestAccess::insets(taScaled, six, siy);
        CHECK(feq(six, 16.0f) && feq(siy, 24.0f),
              "non-uniform scale x1.5/y1.0 insetX=16 insetY=24");
    }

    // 像素探针：圆角外角区无 track/thumb 红色，圆角内滚动条区域存在红色
    {
        const uint32_t red = 0xFF0000FFu;
        CHECK(readPixel(12, 12) != red, "textarea top-left rounded corner has no scrollbar pixel");
        CHECK(readPixel(221, 70) == red, "textarea vertical bar pixels inside rounded area are red");
        CHECK(readPixel(252, 12) != red, "code-editor top-left rounded corner has no scrollbar pixel");
        CHECK(readPixel(458, 70) == red, "code-editor vertical bar pixels inside rounded area are red");
        CHECK(readPixel(100, 120) == red, "textarea horizontal bar pixels inside rounded area are red");
        CHECK(readPixel(225, 15) != red, "textarea top-right rounded corner has no scrollbar pixel");
        CHECK(readPixel(15, 125) != red, "textarea bottom-left rounded corner has no scrollbar pixel");
        CHECK(readPixel(225, 125) != red, "textarea bottom-right rounded corner has no scrollbar pixel");
    }

    if (ta) {
        auto v = TextAreaTestAccess::v(ta);
        auto h = TextAreaTestAccess::h(ta);
        CHECK(v && h, "textarea bars exist");
        if (v && h) {
            float ix = 0, iy = 0;
            TextAreaTestAccess::insets(ta, ix, iy);
            CHECK(feq(ix, 28.0f) && feq(iy, 28.0f), "textarea corner-radius 28 insets 28");
            CHECK(feq(TextAreaTestAccess::eff(ta), 16.0f), "textarea effective thickness 16");
            CHECK(v->getVisible() && h->getVisible(), "textarea both scrollbars visible");
            SRect vr = v->getRect();
            SRect hr = h->getRect();
            CHECK(feq(vr.left, 204.0f) && feq(vr.width, 16.0f) &&
                  feq(vr.top, 28.0f) && feq(vr.top + vr.height, 92.0f),
                  "textarea vertical bar inset 28 (204,28,16,64)");
            CHECK(feq(hr.left, 28.0f) && feq(hr.top, 104.0f) &&
                  feq(hr.width, 164.0f) && feq(hr.height, 16.0f),
                  "textarea horizontal bar inset 28 (28,104,164,16)");
            CHECK(feq(v->getThickness(), 16.0f) && feq(h->getThickness(), 16.0f),
                  "textarea bar thickness == effective 16");

            // corner-radius=0 baseline
            CHECK(ta->setFloatProperty(PropertyNames::kCornerRadius, 0.0f) == 1, "set corner-radius 0");
            vr = v->getRect(); hr = h->getRect();
            CHECK(feq(vr.left, 204.0f) && feq(vr.top, 0.0f) && feq(vr.height, 104.0f) &&
                  feq(hr.left, 0.0f) && feq(hr.top, 104.0f) && feq(hr.width, 204.0f),
                  "corner-radius 0 baseline rects");

            // direct non-virtual setCornerRadius lazy sync
            static_cast<ControlImpl*>(ta)->setCornerRadius(24.0f);
            ta->update();
            vr = v->getRect();
            CHECK(feq(vr.top, 24.0f) && feq(vr.top + vr.height, 96.0f),
                  "direct setCornerRadius(24) synced after update()");

            // negative / NaN clamp to 0
            CHECK(ta->setFloatProperty(PropertyNames::kCornerRadius, -5.0f) == 1, "set negative corner-radius");
            float cr = 1.0f;
            CHECK(ta->getFloatProperty(PropertyNames::kCornerRadius, cr) && feq(cr, 0.0f),
                  "negative corner-radius clamps 0");
            CHECK(ta->setFloatProperty(PropertyNames::kCornerRadius, std::numeric_limits<float>::quiet_NaN()) == 1 &&
                  ta->getFloatProperty(PropertyNames::kCornerRadius, cr) && feq(cr, 0.0f),
                  "NaN corner-radius clamps 0");

            // extreme radius hides vertical bar, no negative rect
            CHECK(ta->setFloatProperty(PropertyNames::kCornerRadius, 100.0f) == 1, "set extreme corner-radius 100");
            CHECK(!v->getVisible(), "extreme radius hides vertical scrollbar");
            vr = v->getRect(); hr = h->getRect();
            CHECK(vr.height >= 0.0f && hr.width >= 0.0f && hr.height >= 0.0f,
                  "extreme radius rects non-negative");
            CHECK(ta->getScrollY() == 0, "extreme radius resets scrollY");
            CHECK(ta->setFloatProperty(PropertyNames::kCornerRadius, 24.0f) == 1, "restore corner-radius 24");
            CHECK(v->getVisible(), "vertical scrollbar visible again after radius restore");

            // GetPtr thickness + explicit survives theme + corner combination
            void* barPtr = nullptr;
            CHECK(ta->getPtrProperty(PropertyNames::kScrollBarProp, barPtr) == 1 && barPtr != nullptr,
                  "textarea GetPtr scroll-bar");
            auto* bar = barPtr ? dynamic_cast<ControlImpl*>(static_cast<Control*>(barPtr)) : nullptr;
            CHECK(bar != nullptr, "textarea scroll-bar pointer valid");
            if (bar) {
                UIControlHandle barHandle = reinterpret_cast<UIControlHandle>(static_cast<Control*>(bar));
                CHECK(UICornerstone_SetFloat(g_uiInstance, barHandle, "thickness", 8.0f) == 1, "GetPtr SetFloat thickness 8");
                CHECK(feq(TextAreaTestAccess::eff(ta), 8.0f), "textarea effective thickness 8");
                vr = v->getRect();
                CHECK(feq(vr.left, 212.0f) && feq(vr.width, 8.0f) && feq(vr.top, 24.0f),
                      "vertical bar thickness 8 + inset 24 rect");
                CHECK(bar->setFloatProperty(PropertyNames::kThickness, 0.0f) == 0 &&
                      bar->setFloatProperty(PropertyNames::kThickness, std::numeric_limits<float>::infinity()) == 0,
                      "invalid thickness ignored");
                CHECK(feq(TextAreaTestAccess::eff(ta), 8.0f), "thickness remains 8 after invalid");
                float dummy = 0.0f;
                CHECK(bar->getFloatProperty("scrollbar-thickness", dummy) == 0 &&
                      bar->setFloatProperty("scrollbar-thickness", 4.0f) == 0 &&
                      ta->getFloatProperty("scrollbar-thickness", dummy) == 0,
                      "scrollbar-thickness key removed for bar/host");
            }
            const char* theme = R"({"styles":[
                {"selector":"scroll-bar","declarations":{"thickness":"14"}},
                {"selector":"scroll-bar.textarea-scrollbar","declarations":{"thickness":"6"}}
            ]})";
            CHECK(UICornerstone_ApplyTheme(g_uiInstance, theme) == 1, "apply scrollbar theme");
            CHECK(feq(TextAreaTestAccess::eff(ta), 8.0f), "explicit textarea thickness 8 survives theme class");
            vr = v->getRect();
            CHECK(feq(vr.width, 8.0f) && feq(vr.top, 24.0f), "rect reflects explicit thickness after theme");
        }
    }

    if (ce) {
        auto v = CodeEditorTestAccess::v(ce);
        auto h = CodeEditorTestAccess::h(ce);
        CHECK(v && h, "code-editor bars exist");
        if (v && h) {
            float eff = CodeEditorTestAccess::eff(ce);
            CHECK(feq(eff, 8.0f), "code-editor effective thickness 8");
            SRect vr = v->getRect();
            SRect hr = h->getRect();
            CHECK(v->getVisible(), "code-editor vertical bar visible");
            CHECK(feq(vr.width, 8.0f) && feq(vr.top, 24.0f) && vr.top + vr.height <= 96.0f + 0.05f,
                  "code-editor vertical bar inset top 24");
            CHECK(feq(vr.left, 220.0f - 8.0f - 8.0f), "code-editor vertical bar respects right margin");
            CHECK(feq(hr.height, 8.0f) && hr.top >= 0.0f, "code-editor horizontal bar height 8");
            if (h->getVisible()) {
                CHECK(hr.left >= 24.0f - 0.05f && hr.left + hr.width <= 196.05f,
                      "code-editor horizontal bar inset 24 and right margin");
            }
            CHECK(feq(v->getThickness(), 8.0f), "code-editor bar thickness 8");
            CHECK(ce->setFloatProperty(PropertyNames::kCornerRadius, 0.0f) == 1, "code-editor corner-radius 0");
            CHECK(feq(v->getRect().top, 4.0f), "code-editor corner 0 top returns margin.top 4");
            CHECK(ce->setFloatProperty(PropertyNames::kCornerRadius, 24.0f) == 1, "code-editor restore corner 24");
            void* barPtr = nullptr;
            CHECK(ce->getPtrProperty(PropertyNames::kScrollBarProp, barPtr) == 1 && barPtr != nullptr,
                  "code-editor GetPtr scroll-bar");
        }
    }

    if (taTheme) {
        auto v = TextAreaTestAccess::v(taTheme);
        CHECK(v != nullptr, "theme textarea bar exists");
        const char* theme = R"({"styles":[{"selector":"text-area","declarations":{"border-radius":"16"}}]})";
        CHECK(UICornerstone_ApplyTheme(g_uiInstance, theme) == 1, "apply text-area corner theme");
        if (v) CHECK(feq(v->getRect().top, 16.0f), "theme border-radius 16 insets textarea bar");
    }

    printf("== CR20261231001 corner/scrollbar checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class CornerScrollApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_editor_corner_scrollbar");
        string longLine = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        string text = longLine;
        for (int i = 0; i < 24; ++i) text += "\nline-" + std::to_string(i);
        const char* layout = R"({"controls":[
          {"type":"text-area","id":"taCorner","rect":{"x":10,"y":10,"w":220,"h":120},
           "corner-radius":28,"word-wrap":false,"line-height":18,"text":"__TEXT__",
           "colors":{"background":"#FFFFFFFF","border":"#000000FF"},
           "scroll-bar":{"thickness":16,"track":"#FF0000FF","thumb":"#FF0000FF","thumb-hover":"#FF0000FF","thumb-pressed":"#FF0000FF"},
           "h-scroll-bar":{"track":"#FF0000FF","thumb":"#FF0000FF","thumb-hover":"#FF0000FF","thumb-pressed":"#FF0000FF"}},
          {"type":"code-editor","id":"ceCorner","rect":{"x":250,"y":10,"w":220,"h":120},
           "corner-radius":24,"line-height":18,"text":"__TEXT__",
           "scroll-bar":{"thickness":8,"track":"#FF0000FF","thumb":"#FF0000FF","thumb-hover":"#FF0000FF","thumb-pressed":"#FF0000FF"}},
          {"type":"text-area","id":"taTheme","rect":{"x":10,"y":150,"w":220,"h":120},
           "word-wrap":false,"line-height":18,"text":"__TEXT__"},
          {"type":"text-area","id":"taScaled","rect":{"x":300,"y":150,"w":200,"h":100},
           "scale":{"x":1.5,"y":1.0},"corner-radius":24,"word-wrap":false,"line-height":18,"text":"__TEXT__"}
        ]})";
        string json = layout;
        // 将换行/长文本作为合法 JSON 字符串填入（简单替换为转义 \n）
        string escaped;
        for (char ch : text) {
            if (ch == '\n') escaped += "\\n"; else escaped.push_back(ch);
        }
        size_t pos = 0;
        while ((pos = json.find("__TEXT__", pos)) != string::npos) {
            json.replace(pos, 8, escaped);
            pos += escaped.size();
        }
        if (UICornerstone_LoadLayout(g_uiInstance, json.c_str()) != 1)
            printf("FAIL load corner layout\n");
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
        printf("---- CR20261231001 final pass=%d fail=%d ----\n", g_pass, g_fail);
    }
};

} // namespace

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<CornerScrollApp>(argc, argv);
}
