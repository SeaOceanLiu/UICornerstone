// CR20261215003：EditBox/TextArea placeholder 颜色跟随 colors.text（alpha 55%，默认灰回落）
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "ComboBox.h"
#include "ConstDef.h"
#include "EditBox.h"
#include "NumericUpDown.h"
#include "PlatformUtils.h"
#include "PropertyNames.h"
#include "ScrollBar.h"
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

class TestEditBox : public EditBox {
public:
    using EditBox::EditBox;
    using EditBox::resolvePlaceholderColor;
};

class TestTextArea : public TextArea {
public:
    using TextArea::TextArea;
    using EditBox::resolvePlaceholderColor;
};

shared_ptr<TestEditBox> g_editDefault;
shared_ptr<TestEditBox> g_editRed;
shared_ptr<TestEditBox> g_editHidden;
shared_ptr<TestTextArea> g_area;
shared_ptr<TestTextArea> g_areaSplit;
shared_ptr<TestTextArea> g_areaClip;
shared_ptr<TestTextArea> g_areaScaled;
shared_ptr<ComboBox> g_combo;

int g_phase = 0;
bool g_done = false;
int g_frame = 0;

const char* kPartsLayout = R"JSON({
  "components": {
    "PH": {
      "template": {
        "type": "panel",
        "rect": { "x": 0, "y": 0, "w": 560, "h": 280 },
        "colors": { "background": { "normal": "#202020FF" } },
        "children": [
          { "type": "edit-box", "id": "ep", "rect": { "x": 20, "y": 20, "w": 220, "h": 44 },
            "placeholder": "tpl", "font": { "size": 24 },
            "colors": { "background": { "normal": "#000000FF" }, "text": { "normal": "#DBDBDBFF" } },
            "border-visible": false },
          { "type": "text-area", "id": "tp", "rect": { "x": 20, "y": 80, "w": 220, "h": 160 },
            "placeholder": "tpl\narea", "font": { "size": 22 }, "line-height": 36,
            "colors": { "background": { "normal": "#000000FF" } }, "border-visible": false },
          { "type": "combo-box", "id": "cp", "rect": { "x": 280, "y": 20, "w": 220, "h": 44 },
            "placeholder": "tpl combo", "font": { "size": 24 },
            "colors": { "background": { "normal": "#000000FF" } }, "border-visible": false,
            "items": [ { "label": "a", "value": "a" } ] }
        ]
      },
      "parts": {
        "ep": { "id": "ep", "schema": "edit-box", "include": ["placeholder", "colors", "font-size", "border-visible"] },
        "tp": { "id": "tp", "schema": "text-area", "include": ["placeholder", "colors", "font-size", "line-height", "border-visible"] },
        "cp": { "id": "cp", "schema": "combo-box", "include": ["placeholder", "colors", "font-size", "border-visible"] }
      }
    }
  },
  "controls": [
    { "type": "PH", "id": "pc", "rect": { "x": 700, "y": 350, "w": 560, "h": 280 },
      "parts": {
        "ep": { "placeholder": "WWWW",
                "colors": { "background": { "normal": "#000000FF" }, "text": { "normal": "#FF0000FF" } },
                "font-size": 24, "border-visible": false },
        "tp": { "placeholder": "WWWW\nWWWW",
                "colors": { "background": { "normal": "#000000FF" }, "text": { "normal": "#00FF00FF" } },
                "font-size": 22, "line-height": 36, "border-visible": false },
        "cp": { "placeholder": "WWWW",
                "colors": { "background": { "normal": "#000000FF" }, "text": { "normal": "#0000FFFF" } },
                "font-size": 24, "border-visible": false }
      } },
    { "type": "edit-box", "id": "plainExp", "rect": { "x": 700, "y": 300, "w": 220, "h": 40 },
      "placeholder": "WWWW", "font": { "size": 24 },
      "colors": { "background": { "normal": "#000000FF" }, "text": { "normal": "#FFAA00FF" } },
      "border-visible": false }
  ]
})JSON";

struct Peak {
    int r = 0, g = 0, b = 0, a = 0;
};

Peak scanPixels(int x, int y, int w, int h) {
    Peak p;
    if (w <= 0 || h <= 0 || x < 0 || y < 0) return p;
    vector<unsigned char> buf(static_cast<size_t>(w) * h * 4, 0);
    auto* dev = BENCH->getRenderDevice();
    if (!dev) return p;
    dev->flush();
    dev->readPixels(buf.data(), SRect((float)x, (float)y, (float)w, (float)h));
    for (int i = 0; i < w * h; ++i) {
        const unsigned char* q = &buf[static_cast<size_t>(i) * 4];
        p.r = max(p.r, (int)q[0]);
        p.g = max(p.g, (int)q[1]);
        p.b = max(p.b, (int)q[2]);
        p.a = max(p.a, (int)q[3]);
    }
    return p;
}

Peak scanControlInner(Control* c, int insetX = 4, int insetY = 4) {
    if (!c) return Peak{};
    SRect dr = c->getDrawRect();
    return scanPixels((int)dr.left + insetX, (int)dr.top + insetY,
                      (int)dr.width - insetX * 2, (int)dr.height - insetY * 2);
}

Peak scanControlLeft(Control* c, int widthPx, int insetY = 4) {
    if (!c) return Peak{};
    SRect dr = c->getDrawRect();
    return scanPixels((int)dr.left + 4, (int)dr.top + insetY,
                      min(widthPx, (int)dr.width - 8), (int)dr.height - insetY * 2);
}

// 扫描 TextArea 某一行文本带（相对行起点 relTop，高 relHeight 本地像素，随缩放）
Peak scanAreaBand(Control* c, int lineIndex, int lineHeight, float relTop, float relHeight,
                  float rightInsetLocal = 0.0f) {
    if (!c) return Peak{};
    SRect dr = c->getDrawRect();
    float sx = c->getScaleXX();
    float sy = c->getScaleYY();
    Margin m = c->getMargin();
    int x = (int)std::lround(dr.left + m.left * sx);
    int y = (int)std::lround(dr.top + m.top * sy + lineIndex * lineHeight * sy + relTop * sy);
    int w = (int)std::lround(dr.width - (m.left + m.right) * sx - rightInsetLocal * sx);
    int h = (int)std::lround(relHeight * sy);
    return scanPixels(x, y, w, h);
}

string hx(const SColor& c) { return c.toHex(true); }

bool anyScrollBarVisible(TextArea* area) {
    if (!area) return false;
    for (auto& ch : area->getChildren()) {
        auto* sb = dynamic_cast<ScrollBar*>(ch.get());
        if (sb && sb->getVisible()) return true;
    }
    return false;
}

void setTestColors(EditBox* c, SColor color) {
    if (c) c->setTextNormalStateColor(color);
}

void setup() {
    g_editDefault = make_shared<TestEditBox>(nullptr, SRect(20, 20, 220, 44));
    g_editDefault->setFontSize(28);
    g_editDefault->setNormalStateBGColor(SColor(0, 0, 0, 255));
    g_editDefault->setBorderVisible(false);
    g_editDefault->setPlaceholder("WWWW");
    BENCH->addControl(g_editDefault);
    g_editDefault->create();

    g_editRed = make_shared<TestEditBox>(nullptr, SRect(20, 74, 220, 44));
    g_editRed->setFontSize(28);
    g_editRed->setNormalStateBGColor(SColor(0, 0, 0, 255));
    g_editRed->setBorderVisible(false);
    g_editRed->setPlaceholder("WWWW");
    g_editRed->setTextNormalStateColor(SColor(255, 0, 0, 255));
    BENCH->addControl(g_editRed);
    g_editRed->create();

    g_editHidden = make_shared<TestEditBox>(nullptr, SRect(20, 128, 220, 44));
    g_editHidden->setFontSize(28);
    g_editHidden->setNormalStateBGColor(SColor(0, 0, 0, 255));
    g_editHidden->setBorderVisible(false);
    g_editHidden->setPlaceholder("WWWW");
    g_editHidden->setText(" ");
    g_editHidden->setTextNormalStateColor(SColor(255, 0, 0, 255));
    BENCH->addControl(g_editHidden);
    g_editHidden->create();

    g_area = make_shared<TestTextArea>(nullptr, SRect(280, 20, 260, 160));
    g_area->setFontSize(22);
    g_area->setLineHeight(40);
    g_area->setNormalStateBGColor(SColor(0, 0, 0, 255));
    g_area->setBorderVisible(false);
    g_area->setPlaceholder("AAAA\nBBBB");
    g_area->setTextNormalStateColor(SColor(0, 255, 0, 255));
    BENCH->addControl(g_area);
    g_area->create();

    g_areaSplit = make_shared<TestTextArea>(nullptr, SRect(560, 20, 300, 220));
    g_areaSplit->setFontSize(18);
    g_areaSplit->setLineHeight(30);
    g_areaSplit->setNormalStateBGColor(SColor(0, 0, 0, 255));
    g_areaSplit->setBorderVisible(false);
    g_areaSplit->setPlaceholder("AAAA\r\nBBBB\n\nCCCC\n");
    g_areaSplit->setTextNormalStateColor(SColor(255, 255, 255, 255));
    BENCH->addControl(g_areaSplit);
    g_areaSplit->create();

    g_areaClip = make_shared<TestTextArea>(nullptr, SRect(280, 210, 140, 100));
    g_areaClip->setFontSize(24);
    g_areaClip->setLineHeight(30);
    g_areaClip->setWordWrap(true);
    g_areaClip->setNormalStateBGColor(SColor(0, 0, 0, 255));
    g_areaClip->setBorderVisible(false);
    g_areaClip->setPlaceholder("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWW");
    g_areaClip->setTextNormalStateColor(SColor(255, 0, 0, 255));
    BENCH->addControl(g_areaClip);
    g_areaClip->create();

    g_areaScaled = make_shared<TestTextArea>(nullptr, SRect(880, 20, 220, 160), 1.5f, 1.5f);
    g_areaScaled->setFontSize(18);
    g_areaScaled->setLineHeight(40);
    g_areaScaled->setMargin(Margin(16, 10, 8, 4));
    g_areaScaled->setNormalStateBGColor(SColor(0, 0, 0, 255));
    g_areaScaled->setBorderVisible(false);
    g_areaScaled->setPlaceholder("AAA\nBBB");
    g_areaScaled->setTextNormalStateColor(SColor(255, 255, 0, 255));
    BENCH->addControl(g_areaScaled);
    g_areaScaled->create();

    g_combo = make_shared<ComboBox>(nullptr, SRect(20, 190, 220, 44));
    g_combo->setFontSize(24);
    g_combo->setNormalStateBGColor(SColor(0, 0, 0, 255));
    g_combo->setBorderVisible(false);
    g_combo->setPlaceholder("WWWW");
    g_combo->setTextNormalStateColor(SColor(255, 0, 0, 255));
    BENCH->addControl(g_combo);
    g_combo->create();

    auto nud = make_shared<NumericUpDown>(nullptr, SRect(20, 250, 220, 44));
    nud->setNormalStateBGColor(SColor(0, 0, 0, 255));
    nud->setBorderVisible(false);
    nud->setFontSize(24);
    nud->setPlaceholder("WWWW");
    nud->setTextNormalStateColor(SColor(255, 0, 0, 255));
    BENCH->addControl(nud);
    nud->create();
    nud->setText("");
    nud->setPlaceholder("WWWW");

    CHECK(UICornerstone_LoadLayout(g_uiInstance, kPartsLayout) == 1, "C1 load component parts layout");
}

void runHelperChecks() {
    CHECK(ConstDef::DEFAULT_PLACEHOLDER_COLOR.toHex(true) == "#808080FF", "H1 default placeholder constant");
    CHECK(ConstDef::PLACEHOLDER_ALPHA_PERCENT == 55 && ConstDef::PLACEHOLDER_ALPHA_DENOMINATOR == 100,
          "H1b alpha constants");

    CHECK(hx(g_editDefault->resolvePlaceholderColor()) == "#808080FF",
          "H2 default text color -> default gray #808080FF");
    CHECK(hx(g_editDefault->resolvePlaceholderColor()).size() == 9, "H2b helper returns color");

    struct Case { int r, g, b, a; const char* expected; const char* name; };
    const Case cases[] = {
        {255, 255, 255, 0, "#FFFFFF00", "H3 alpha 0 transparent (no clamp)"},
        {255, 255, 255, 1, "#FFFFFF01", "H4 alpha 1 -> 1"},
        {255, 0, 0, 128, "#FF000046", "H5 alpha 128 -> 70 (0x46)"},
        {255, 0, 0, 129, "#FF000047", "H6 alpha 129 -> 71 (0x47)"},
        {219, 219, 219, 254, "#DBDBDB8C", "H7 alpha 254 -> 140 (0x8C)"},
        {0, 0, 0, 255, "#0000008C", "H8 alpha 255 -> 140 (0x8C) black"},
    };
    for (const auto& tc : cases) {
        SColor in(tc.r, tc.g, tc.b, tc.a);
        setTestColors(g_editRed.get(), in);
        CHECK(hx(g_editRed->resolvePlaceholderColor()) == tc.expected, tc.name);
        SColor back;
        CHECK(g_editRed->getColorProperty(PropertyNames::kText, back) && hx(back) == hx(in),
              (string(tc.name) + " helper no side effect").c_str());
    }

    setTestColors(g_editRed.get(), SColor(255, 255, 255, 255));
    CHECK(hx(g_editRed->resolvePlaceholderColor()) == "#FFFFFF8C", "H9 #FFFFFFFF -> #FFFFFF8C");

    setTestColors(g_editRed.get(), SColor(219, 219, 219, 255));
    CHECK(hx(g_editRed->resolvePlaceholderColor()) == "#808080FF",
          "H10 explicit #DBDBDBFF falls back to default gray");
    setTestColors(g_editRed.get(), SColor(219, 219, 219, 254));
    CHECK(hx(g_editRed->resolvePlaceholderColor()) == "#DBDBDB8C",
          "H11 explicit #DBDBDBFE not default -> #DBDBDB8C");

    setTestColors(g_editRed.get(), SColor(255, 0, 0, 255));
    CHECK(hx(g_editRed->resolvePlaceholderColor()) == "#FF00008C", "H12 reset red -> #FF00008C");

    // TextArea 共用 helper
    CHECK(hx(g_area->resolvePlaceholderColor()) == "#00FF008C", "H13 TextArea shares placeholder helper");
    CHECK(g_area->getScrollX() == 0 && g_area->getScrollY() == 0,
          "H14 placeholder does not affect TextArea scroll offsets");
    CHECK(!anyScrollBarVisible(g_area.get()) && !anyScrollBarVisible(g_areaSplit.get()),
          "H15 TextArea placeholder does not show scrollbars");

    // 部件链路读回
    auto* ep = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__ep")));
    auto* tp = dynamic_cast<TextArea*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__tp")));
    auto* cp = dynamic_cast<ComboBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__cp")));
    CHECK(ep && tp && cp, "H16 edit-box/text-area/combo-box leaf parts found");
    if (ep) {
        SColor c;
        CHECK(ep->getColorProperty(PropertyNames::kText, c) && hx(c) == "#FF0000FF", "H17 edit-box part text color");
        CHECK(ep->getPlaceholder() == "WWWW", "H17b edit-box part placeholder");
    }
    if (tp) {
        SColor c;
        CHECK(tp->getColorProperty(PropertyNames::kText, c) && hx(c) == "#00FF00FF", "H18 text-area part text color");
        CHECK(tp->getPlaceholder() == "WWWW\nWWWW", "H18b text-area part multiline placeholder");
    }
    if (cp) {
        SColor c;
        CHECK(cp->getColorProperty(PropertyNames::kText, c) && hx(c) == "#0000FFFF", "H19 combo-box part text color");
        CHECK(cp->getPlaceholder() == "WWWW", "H19b combo-box part placeholder");
    }
}

void runInitialPixelChecks() {
    // 默认正文色 -> 默认灰 #808080FF（opaque 128）
    {
        Peak p = scanControlInner(g_editDefault.get());
        CHECK(p.r >= 85 && p.r <= 170 && abs(p.r - p.g) <= 8 && abs(p.g - p.b) <= 8 && p.a >= 250,
              "P1 default EditBox placeholder gray ~128");
    }
    // 显式红色正文 -> placeholder #FF00008C 与黑底混合约 140
    {
        Peak p = scanControlInner(g_editRed.get());
        CHECK(p.r >= 70 && p.r <= 180 && p.g <= 20 && p.b <= 20,
              "P2 explicit red placeholder alpha 55% ~140");
    }
    // 非空 text（空格）时不绘制 placeholder
    {
        Peak p = scanControlInner(g_editHidden.get());
        CHECK(p.r <= 12 && p.g <= 12 && p.b <= 12,
              "P3 non-empty text suppresses EditBox placeholder");
    }
    // TextArea 多行 placeholder 绿色
    {
        Peak p0 = scanAreaBand(g_area.get(), 0, 40, 4, 22);
        Peak p1 = scanAreaBand(g_area.get(), 1, 40, 4, 22);
        CHECK(p0.g >= 70 && p0.g <= 180 && p0.r <= 20 && p0.b <= 20,
              "P4 TextArea multiline placeholder line 0");
        CHECK(p1.g >= 70 && p1.g <= 180 && p1.r <= 20 && p1.b <= 20,
              "P5 TextArea multiline placeholder line 1");
    }
    // \r\n / 空行 / 末尾换行拆分
    {
        Peak p0 = scanAreaBand(g_areaSplit.get(), 0, 30, 4, 20);
        Peak p1 = scanAreaBand(g_areaSplit.get(), 1, 30, 4, 20);
        Peak p2 = scanAreaBand(g_areaSplit.get(), 2, 30, 4, 20);
        Peak p3 = scanAreaBand(g_areaSplit.get(), 3, 30, 4, 20);
        Peak p4 = scanAreaBand(g_areaSplit.get(), 4, 30, 4, 20);
        CHECK(p0.r >= 70 && p0.g >= 70 && p0.b >= 70, "P6 CRLF line 0 drawn");
        CHECK(p1.r >= 70 && p1.g >= 70 && p1.b >= 70, "P7 CRLF line 1 drawn (\\r stripped)");
        CHECK(p2.r <= 12 && p2.g <= 12 && p2.b <= 12, "P8 empty line occupies blank band");
        CHECK(p3.r >= 70 && p3.g >= 70 && p3.b >= 70, "P9 line after empty line drawn");
        CHECK(p4.r <= 12 && p4.g <= 12 && p4.b <= 12, "P10 trailing newline empty line drawn blank");
    }
    // 不 word-wrap + clip
    {
        Peak p0 = scanAreaBand(g_areaClip.get(), 0, 30, 4, 22);
        Peak p1 = scanAreaBand(g_areaClip.get(), 1, 30, 4, 22);
        SRect dr = g_areaClip->getDrawRect();
        Peak outside = scanPixels((int)dr.left + (int)dr.width + 8, (int)dr.top + 20, 20, 40);
        CHECK(p0.r >= 70 && p0.r <= 180 && p0.g <= 20 && p0.b <= 20,
              "P11 long placeholder line drawn inside clip");
        CHECK(p1.r <= 12 && p1.g <= 12 && p1.b <= 12,
              "P12 placeholder not word-wrapped despite word-wrap=true");
        CHECK(outside.r <= 16 && outside.g <= 26 && outside.b <= 36,
              "P13 long placeholder clipped to TextArea clipRect");
        CHECK(!anyScrollBarVisible(g_areaClip.get()) && g_areaClip->getScrollX() == 0,
              "P13b long placeholder does not enable TextArea scrollbars");
    }
    // 缩放 + margin
    {
        Peak p0 = scanAreaBand(g_areaScaled.get(), 0, 40, 4, 20);
        Peak p1 = scanAreaBand(g_areaScaled.get(), 1, 40, 4, 20);
        SRect dr = g_areaScaled->getDrawRect();
        Peak topGap = scanPixels((int)dr.left + 4, (int)dr.top + 1, (int)dr.width - 8, 10);
        CHECK(p0.r >= 70 && p0.g >= 70 && p0.b <= 20,
              "P14 scaled TextArea placeholder line 0 yellow");
        CHECK(p1.r >= 70 && p1.g >= 70 && p1.b <= 20,
              "P15 scaled TextArea placeholder line 1 uses scale line height");
        CHECK(topGap.r <= 12 && topGap.g <= 12 && topGap.b <= 12,
              "P16 scaled TextArea margin top respected");
    }
    // ComboBox / NumericUpDown
    {
        Peak pc = scanControlLeft(g_combo.get(), 150);
        CHECK(pc.r >= 70 && pc.r <= 180 && pc.g <= 20 && pc.b <= 20,
              "P17 ComboBox placeholder follows colors.text");
        // NumericUpDown：按类型查找直接子控件
        Control* nudCtl = nullptr;
        for (auto& ch : BENCH->getChildren()) {
            if (dynamic_cast<NumericUpDown*>(ch.get())) { nudCtl = ch.get(); break; }
        }
        Peak pn = scanControlLeft(nudCtl, 120);
        CHECK(nudCtl && pn.r >= 70 && pn.r <= 180 && pn.g <= 20 && pn.b <= 20,
              "P18 NumericUpDown setText(\"\") placeholder follows colors.text");
    }
    // 叶 part 渲染链路
    {
        auto* ep = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__ep")));
        auto* tp = dynamic_cast<TextArea*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__tp")));
        auto* cp = dynamic_cast<ComboBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__cp")));
        auto* plain = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "plainExp")));
        Peak pe = scanControlInner(ep, 3, 3);
        CHECK(pe.r >= 70 && pe.r <= 180 && pe.g <= 20 && pe.b <= 20,
              "P19 edit-box leaf part placeholder rendered red");
        Peak pt0 = scanAreaBand(tp, 0, 36, 4, 24);
        Peak pt1 = scanAreaBand(tp, 1, 36, 4, 24);
        CHECK(pt0.g >= 70 && pt0.g <= 180 && pt0.r <= 20 && pt0.b <= 20,
              "P20 text-area leaf part placeholder line 0 green");
        CHECK(pt1.g >= 70 && pt1.g <= 180 && pt1.r <= 20 && pt1.b <= 20,
              "P21 text-area leaf part placeholder line 1 green");
        Peak pcp = scanControlLeft(cp, 140);
        CHECK(pcp.b >= 70 && pcp.b <= 180 && pcp.r <= 20 && pcp.g <= 20,
              "P22 combo-box leaf part placeholder blue");
        Peak pp = scanControlInner(plain, 3, 3);
        CHECK(pp.r >= 70 && pp.r <= 180 && pp.g >= 40 && pp.g <= 135 && pp.b <= 20,
              "P23 plain explicit colors.text #FFAA00 placeholder rendered #FFAA008C");
    }
}

void runTextSwitchChecks() {
    // 非空输入文本：正文不透明红色
    Peak p = scanControlInner(g_editRed.get());
    CHECK(p.r >= 200 && p.g <= 20 && p.b <= 20,
          "R1 non-empty text drawn opaque (placeholder hidden)");
    // 聚焦 TextArea 光标覆盖在 placeholder 上，且不影响其它行 placeholder
    SRect dr = g_area->getDrawRect();
    Margin m = g_area->getMargin();
    Peak cursorPx = scanPixels((int)std::lround(dr.left + m.left) + 1,
                              (int)std::lround(dr.top + m.top) + 8, 2, 6);
    CHECK(cursorPx.g >= 200 && cursorPx.r <= 30 && cursorPx.b <= 30,
          "R2 focused TextArea cursor overlays placeholder");
    Peak line1 = scanAreaBand(g_area.get(), 1, 40, 4, 22);
    CHECK(line1.g >= 70 && line1.g <= 180 && line1.r <= 20 && line1.b <= 20,
          "R2b focused TextArea placeholder stays visible");
    g_area->setFocused(false);

    // 运行时清空恢复 placeholder 与非空隐藏
    g_editRed->setText("");
    g_area->setText(" ");
}

void runRestoreAndColorChange() {
    Peak p = scanControlInner(g_editRed.get());
    CHECK(p.r >= 70 && p.r <= 180 && p.g <= 20 && p.b <= 20,
          "R3 clearing text restores placeholder");
    Peak emptyArea = scanAreaBand(g_area.get(), 1, 40, 4, 22);
    CHECK(emptyArea.g <= 12 && emptyArea.r <= 12 && emptyArea.b <= 12,
          "R4 non-empty TextArea text suppresses placeholder");
    g_area->setText("");

    // 运行时属性修改 colors.text 实时生效（无需 recreate）
    setTestColors(g_editRed.get(), SColor(0, 0, 255, 255));
    CHECK(hx(g_editRed->resolvePlaceholderColor()) == "#0000FF8C",
          "R5 runtime colors.text update reflected immediately");
}

void runBluePixelCheck() {
    Peak p = scanControlInner(g_editRed.get());
    CHECK(p.b >= 70 && p.b <= 180 && p.r <= 20 && p.g <= 20,
          "R6 runtime blue placeholder rendered alpha 55%");
}

void applyTheme(const char* json) {
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, json) == 1, "T0 ApplyTheme");
}

void runThemeAppliedChecks() {
    // 直接控件跟随主题非默认正文色
    SColor c;
    CHECK(g_editRed->getColorProperty(PropertyNames::kText, c) && hx(c) == "#FFFF00FF",
          "T1 edit-box CSS type selector text-color applied");
    CHECK(hx(g_editRed->resolvePlaceholderColor()) == "#FFFF008C",
          "T1b theme edit-box placeholder follows yellow");
    CHECK(g_area->getColorProperty(PropertyNames::kText, c) && hx(c) == "#FF00FFFF",
          "T2 text-area CSS type selector text-color applied");
    CHECK(hx(g_area->resolvePlaceholderColor()) == "#FF00FF8C",
          "T2b theme text-area placeholder follows magenta");
    CHECK(g_combo->getColorProperty(PropertyNames::kText, c) && hx(c) == "#00FFFFFF",
          "T3 combo-box CSS type selector text-color applied");

    Peak pe = scanControlInner(g_editRed.get());
    CHECK(pe.r >= 70 && pe.r <= 180 && pe.g >= 70 && pe.g <= 180 && pe.b <= 20,
          "T4 theme yellow placeholder rendered alpha 55%");

    // 显式 colors.text 经晚应用主题后仍保留（普通布局 + edit-box/text-area/combo-box 叶 part）
    auto* ep = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__ep")));
    auto* tp = dynamic_cast<TextArea*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__tp")));
    auto* cp = dynamic_cast<ComboBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__cp")));
    auto* plain = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "plainExp")));
    CHECK(ep && ep->getColorProperty(PropertyNames::kText, c) && hx(c) == "#FF0000FF",
          "T5 edit-box part explicit text color preserved after theme");
    CHECK(tp && tp->getColorProperty(PropertyNames::kText, c) && hx(c) == "#00FF00FF",
          "T6 text-area part explicit text color preserved after theme");
    CHECK(cp && cp->getColorProperty(PropertyNames::kText, c) && hx(c) == "#0000FFFF",
          "T7 combo-box part explicit text color preserved after theme");
    CHECK(plain && plain->getColorProperty(PropertyNames::kText, c) && hx(c) == "#FFAA00FF",
          "T8 plain explicit text color preserved after theme");

    Peak pEp = scanControlInner(ep, 3, 3);
    CHECK(pEp.r >= 70 && pEp.r <= 180 && pEp.g <= 20 && pEp.b <= 20,
          "T9 edit-box part placeholder still red after late theme");
    Peak pTp0 = scanAreaBand(tp, 0, 36, 4, 24);
    Peak pTp1 = scanAreaBand(tp, 1, 36, 4, 24);
    CHECK(pTp0.g >= 70 && pTp0.g <= 180 && pTp0.r <= 20 && pTp0.b <= 20 &&
          pTp1.g >= 70 && pTp1.g <= 180 && pTp1.r <= 20 && pTp1.b <= 20,
          "T10 text-area part placeholder still multiline green after late theme");
    Peak pCp = scanControlLeft(cp, 140);
    CHECK(pCp.b >= 70 && pCp.b <= 180 && pCp.r <= 20 && pCp.g <= 20,
          "T11 combo-box part placeholder still blue after late theme");
    Peak pPlain = scanControlInner(plain, 3, 3);
    CHECK(pPlain.r >= 70 && pPlain.r <= 180 && pPlain.g >= 40 && pPlain.g <= 135 && pPlain.b <= 20,
          "T12 plain explicit placeholder preserved after late theme");
}

void runThemeDefaultFallback() {
    SColor c;
    CHECK(g_editRed->getColorProperty(PropertyNames::kText, c) && hx(c) == "#DBDBDBFF",
          "T13 theme sets text color to default value");
    CHECK(hx(g_editRed->resolvePlaceholderColor()) == "#808080FF",
          "T13b theme #DBDBDBFF falls back to default gray");
    Peak p = scanControlInner(g_editRed.get());
    CHECK(p.r >= 85 && p.r <= 170 && abs(p.r - p.g) <= 8 && abs(p.g - p.b) <= 8,
          "T14 theme default-value fallback gray rendered");

    // 显式色仍受保护
    auto* ep = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__ep")));
    SColor c2;
    CHECK(ep && ep->getColorProperty(PropertyNames::kText, c2) && hx(c2) == "#FF0000FF",
          "T15 explicit part color still preserved after second theme");
    CHECK(g_editDefault->resolvePlaceholderColor().toHex(true) == "#808080FF",
          "T16 default EditBox stays default gray");
}

void runRootRecreateCheck() {
    auto* root = static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc"));
    CHECK(root != nullptr, "RC1 component root found");
    if (root) {
        root->setContext(root->getContext());
        g_uiInstance->flushNestedPartReapply();
    }
    auto* ep = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__ep")));
    auto* tp = dynamic_cast<TextArea*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__tp")));
    auto* cp = dynamic_cast<ComboBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__cp")));
    SColor c;
    CHECK(ep && ep->getColorProperty(PropertyNames::kText, c) && hx(c) == "#FF0000FF" &&
          ep->getPlaceholder() == "WWWW",
          "RC2 edit-box part survives root recreate");
    CHECK(tp && tp->getColorProperty(PropertyNames::kText, c) && hx(c) == "#00FF00FF" &&
          tp->getPlaceholder() == "WWWW\nWWWW",
          "RC3 text-area part survives root recreate");
    CHECK(cp && cp->getColorProperty(PropertyNames::kText, c) && hx(c) == "#0000FFFF" &&
          cp->getPlaceholder() == "WWWW",
          "RC4 combo-box part survives root recreate");
}

void runPostRecreatePixelCheck() {
    auto* ep = dynamic_cast<EditBox*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__ep")));
    auto* tp = dynamic_cast<TextArea*>(static_cast<Control*>(UICornerstone_FindControl(g_uiInstance, "pc__tp")));
    Peak pEp = scanControlInner(ep, 3, 3);
    CHECK(pEp.r >= 70 && pEp.r <= 180 && pEp.g <= 20 && pEp.b <= 20,
          "RC5 edit-box part placeholder rendered after recreate");
    // root setContext 会递归 recreate 子滚动条（既有行为）；像素带右侧留出滚动条宽度，
    // 避免把滚动条色误判为 placeholder；placeholder 颜色本身已由 RC3 与独立控件像素覆盖。
    Peak pTp0 = scanAreaBand(tp, 0, 36, 4, 24, 20.0f);
    Peak pTp1 = scanAreaBand(tp, 1, 36, 4, 24, 20.0f);
    CHECK(pTp0.g >= 70 && pTp0.g <= 180 && pTp0.r <= 20 && pTp0.b <= 20 &&
          pTp1.g >= 70 && pTp1.g <= 180 && pTp1.r <= 20 && pTp1.b <= 20,
          "RC6 text-area part placeholder rendered after recreate");
}

void printResult() {
    printf("== CR20261215003 placeholder color: pass=%d fail=%d ==\n", g_pass, g_fail);
    fflush(stdout);
}

} // namespace

class PlaceholderColorApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_placeholder_color");
        BENCH->setOnInitial([](shared_ptr<Bench>) { setup(); });
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
        ++g_frame;
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(10, 20, 30, 255));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame < 3 || g_done) return;

        switch (g_phase) {
        case 0:
            runHelperChecks();
            g_phase = 1;
            break;
        case 1:
            runInitialPixelChecks();
            g_area->setFocused(true);
            g_editRed->setText("WWWW");
            g_phase = 2;
            break;
        case 2:
            runTextSwitchChecks();
            g_phase = 3;
            break;
        case 3:
            runRestoreAndColorChange();
            g_phase = 4;
            break;
        case 4:
            runBluePixelCheck();
            applyTheme(R"({"styles":[
                {"selector":"edit-box","declarations":{"text-color":"#FFFF00FF"}},
                {"selector":"text-area","declarations":{"text-color":"#FF00FFFF"}},
                {"selector":"combo-box","declarations":{"text-color":"#00FFFFFF"}}
            ]})");
            g_phase = 5;
            break;
        case 5:
            runThemeAppliedChecks();
            applyTheme(R"({"styles":[
                {"selector":"edit-box","declarations":{"text-color":"#DBDBDBFF"}}
            ]})");
            g_phase = 6;
            break;
        case 6:
            runThemeDefaultFallback();
            runRootRecreateCheck();
            g_phase = 7;
            break;
        case 7:
            runPostRecreatePixelCheck();
            printResult();
            g_done = true;
            break;
        default:
            break;
        }
    }
    void onQuit() override {}
};

int main(int argc, char* argv[]) {
    return TestRunMain<PlaceholderColorApp>(argc, argv);
}
