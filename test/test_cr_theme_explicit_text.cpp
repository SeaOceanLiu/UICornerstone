// CR20261224002：主题显式覆盖排除 text 内容（CodeEditor span/编辑状态/显式文字色/多控件回归）
#define NOMINMAX
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "CodeEditor.h"
#include "ComboBox.h"
#include "EditBox.h"
#include "ProgressBar.h"
#include "TextArea.h"
#include "ThemeStyle.h"
#include "TestInstance.h"
#include "UICornerstoneAPI.h"

using namespace std;

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("PASS %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } fflush(stdout); } while (0)

bool g_done = false;
int g_frame = 0;
int g_ceChanged = 0;

shared_ptr<CodeEditor> g_ce;
UIControlHandle g_ceH = nullptr;
UIControlHandle g_ebH = nullptr;
UIControlHandle g_taH = nullptr;
UIControlHandle g_cbH = nullptr;
UIControlHandle g_pbH = nullptr;
UIControlHandle g_t4HashH = nullptr;
UIControlHandle g_t4RedH = nullptr;
UIControlHandle g_t4ExplicitH = nullptr;
UIControlHandle g_t11EditH = nullptr;
UIControlHandle g_t11CeH = nullptr;
bool g_t4Loaded = false;

EditBox* g_eb = nullptr;
TextArea* g_ta = nullptr;
ComboBox* g_cb = nullptr;
ProgressBar* g_pb = nullptr;

const char* kThemeT4 = R"JSON({
  "styles": [
    { "selector": "code-editor", "declarations": { "background": "#101820", "text-color": "#00E066" } }
  ]
})JSON";

const char* kThemeInherit = R"JSON({
  "styles": [
    { "selector": ".inherit-parent", "declarations": { "text-color": "#FFAA00" } }
  ]
})JSON";

const char* kTheme2 = R"JSON({
  "styles": [
    { "selector": "code-editor", "declarations": { "background": "#101820", "text-color": "#33CCFF" } },
    { "selector": "edit-box", "declarations": { "background": "#202020", "text-color": "#DDDDDD" } },
    { "selector": ".inherit-parent", "declarations": { "text-color": "#FFAA00" } },
    { "selector": ".nontext", "declarations": { "padding": "10 12", "font-family": "harmonyos-sans-sc-regular" } }
  ],
  "variants": {
    "dark": {
      "styles": [
        { "selector": "code-editor", "declarations": { "background": "#050A10", "text-color": "#33CCFF" } },
        { "selector": "edit-box", "declarations": { "background": "#101010" } }
      ]
    }
  },
  "media": [
    { "id": "compact", "query": { "max-width": 800 },
      "styles": [ { "selector": "code-editor", "declarations": { "background": "#203040" } } ] }
  ]
})JSON";

const char* kStyleDefs = R"JSON({
  "version": 1,
  "name": "theme-test",
  "styles": { "keyword": { "foreground": "#FF2020" } }
})JSON";

bool nearColorBytes(const SColor& c, int r, int g, int b) {
    return std::abs(static_cast<int>(c.redByte()) - r) <= 2 &&
           std::abs(static_cast<int>(c.greenByte()) - g) <= 2 &&
           std::abs(static_cast<int>(c.blueByte()) - b) <= 2;
}

UIColor colorOf(UIInstance inst, UIControlHandle h, const char* prop) {
    UIColor c{0, 0, 0, 0};
    UICornerstone_GetColor(inst, h, prop, &c);
    return c;
}

bool nearUIColor(const UIColor& c, int r, int g, int b) {
    return std::abs(static_cast<int>(c.r) - r) <= 2 &&
           std::abs(static_cast<int>(c.g) - g) <= 2 &&
           std::abs(static_cast<int>(c.b) - b) <= 2;
}

int countNearColorInRect(const SRect& rect, SColor target, int tol) {
    int x0 = (int)std::floor(rect.left);
    int y0 = (int)std::floor(rect.top);
    int x1 = (int)std::ceil(rect.left + rect.width);
    int y1 = (int)std::ceil(rect.top + rect.height);
    if (x1 <= x0 || y1 <= y0) return 0;
    vector<uint32_t> pixels((size_t)(x1 - x0) * (y1 - y0), 0);
    auto* rd = BENCH->getRenderDevice();
    rd->flush();
    rd->readPixels(pixels.data(), SRect((float)x0, (float)y0, (float)(x1 - x0), (float)(y1 - y0)));
    int count = 0;
    for (uint32_t p : pixels) {
        int r = p & 0xFF, g = (p >> 8) & 0xFF, b = (p >> 16) & 0xFF, a = (p >> 24) & 0xFF;
        if (std::abs(r - (int)target.redByte()) <= tol &&
            std::abs(g - (int)target.greenByte()) <= tol &&
            std::abs(b - (int)target.blueByte()) <= tol && a > 200) ++count;
    }
    return count;
}

void sendTextInput(Control* ctl, const char* text) {
    auto ev = make_shared<Event>(EventType::TextInput);
    strncpy_s(ev->textInput.text, sizeof(ev->textInput.text), text, _TRUNCATE);
    ctl->handleEvent(ev);
}

string textOf(UIControlHandle h) {
    char buf[512] = {0};
    int len = 0;
    if (!UICornerstone_GetString(g_uiInstance, h, "text", buf, (int)sizeof(buf), &len)) return "";
    return string(buf, (size_t)std::max(0, len));
}

void setup() {
    g_t4Loaded = UICornerstone_LoadLayout(g_uiInstance, R"JSON({
      "controls": [
        { "type": "code-editor", "id": "t4Hash", "rect": { "x": 40, "y": 460, "w": 260, "h": 80 }, "text": "#FF0000" },
        { "type": "code-editor", "id": "t4Red", "rect": { "x": 320, "y": 460, "w": 260, "h": 80 }, "text": "red" },
        { "type": "code-editor", "id": "t4Explicit", "rect": { "x": 600, "y": 460, "w": 260, "h": 80 },
          "text": "#112233", "colors": { "text": "#0000FF" } },
        { "type": "panel", "id": "t11Parent", "classes": ["inherit-parent"],
          "rect": { "x": 40, "y": 560, "w": 360, "h": 120 }, "children": [
            { "type": "edit-box", "id": "t11Edit", "rect": { "x": 10, "y": 10, "w": 160, "h": 32 } },
            { "type": "code-editor", "id": "t11Ce", "rect": { "x": 10, "y": 50, "w": 160, "h": 50 } }
          ] }
      ]
    })JSON") == 1;
    g_t4HashH = UICornerstone_FindControl(g_uiInstance, "t4Hash");
    g_t4RedH = UICornerstone_FindControl(g_uiInstance, "t4Red");
    g_t4ExplicitH = UICornerstone_FindControl(g_uiInstance, "t4Explicit");
    g_t11EditH = UICornerstone_FindControl(g_uiInstance, "t11Edit");
    g_t11CeH = UICornerstone_FindControl(g_uiInstance, "t11Ce");

    g_ce = make_shared<CodeEditor>(nullptr, SRect(40.0f, 40.0f, 560.0f, 220.0f), 1.0f, 1.0f);
    BENCH->addControl(g_ce);
    g_ce->create();
    g_ce->setVisible(true);
    g_ce->setFocused(true);
    g_ceH = reinterpret_cast<UIControlHandle>(static_cast<Control*>(g_ce.get()));
    g_ce->setOnTextChangedHandler([](shared_ptr<Control>, string) { ++g_ceChanged; });

    g_ebH = UICornerstone_CreateEditBox(g_uiInstance, 40.0f, 310.0f, 260.0f, 32.0f, 1.0f, 1.0f);
    g_taH = UICornerstone_CreateTextArea(g_uiInstance, 320.0f, 310.0f, 260.0f, 60.0f, 1.0f, 1.0f);
    g_cbH = UICornerstone_CreateComboBox(g_uiInstance, 40.0f, 380.0f, 260.0f, 32.0f, 1.0f, 1.0f);
    g_pbH = UICornerstone_CreateProgressBar(g_uiInstance, 320.0f, 380.0f, 260.0f, 32.0f, 1.0f, 1.0f);
    g_eb = dynamic_cast<EditBox*>(static_cast<Control*>(g_ebH));
    g_ta = dynamic_cast<TextArea*>(static_cast<Control*>(g_taH));
    g_cb = dynamic_cast<ComboBox*>(static_cast<Control*>(g_cbH));
    g_pb = dynamic_cast<ProgressBar*>(static_cast<Control*>(g_pbH));
    if (g_cb) g_cb->setEditable(true);
}

bool ceStateMatches(const string& text, int cursor, const string& selected, int sx, int sy) {
    return g_ce->getText() == text && g_ce->getCursorPosition() == cursor &&
           g_ce->getSelectedText() == selected && g_ce->hasSelection() == !selected.empty() &&
           g_ce->getScrollX() == sx && g_ce->getScrollY() == sy && g_ce->isFocused();
}

void runChecks() {
    CHECK(g_t4Loaded && g_t4HashH && g_t4RedH && g_t4ExplicitH && g_t11EditH && g_t11CeH,
          "setup layout controls");
    CHECK(g_ce && g_ebH && g_taH && g_cbH && g_pbH && g_eb && g_ta && g_cb && g_pb,
          "setup main controls");

    // ── T4：布局顶层 text 内容碰撞（颜色形内容不误采显式文字色） ──
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kThemeT4) == 1, "T4 ApplyTheme base");
    CHECK(textOf(g_t4HashH) == "#FF0000", "T4 layout text '#FF0000' content preserved");
    CHECK(textOf(g_t4RedH) == "red", "T4 layout text 'red' content preserved");
    CHECK(textOf(g_t4ExplicitH) == "#112233", "T4 layout text with explicit colors preserved");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_t4HashH, "text"), 0x00, 0xE0, 0x66),
          "T4 color-like content not captured as explicit color");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_t4RedH, "text"), 0x00, 0xE0, 0x66),
          "T4 named-color content not captured as explicit color");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_t4ExplicitH, "text"), 0x00, 0x00, 0xFF),
          "T4 colors.text explicit color preserved over content");

    // ── T11：父主题 text-color 继承（子控件 SetString("text") 不阻断继承） ──
    CHECK(UICornerstone_SetString(g_uiInstance, g_t11EditH, "text", "inheritEdit") == 1,
          "T11 child edit text set");
    CHECK(UICornerstone_SetString(g_uiInstance, g_t11CeH, "text", "inheritCe") == 1,
          "T11 child ce text set");
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kThemeInherit) == 1, "T11 apply inherit theme");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_t11EditH, "text"), 0xFF, 0xAA, 0x00),
          "T11 EditBox content does not block parent text-color inheritance");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_t11CeH, "text"), 0xFF, 0xAA, 0x00),
          "T11 CodeEditor content does not block parent text-color inheritance");
    UICornerstone_SetColor(g_uiInstance, g_t11EditH, "text", UIColor{0, 0, 255, 255});
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kThemeInherit) == 1, "T11 explicit child color reapply");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_t11EditH, "text"), 0x00, 0x00, 0xFF),
          "T11 explicit child text color still wins over parent inheritance");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_t11CeH, "text"), 0xFF, 0xAA, 0x00),
          "T11 sibling without explicit color keeps inheritance");

    // ── T1：CodeEditor ApplyTheme/variant/classes/ClearThemeOverrides 保持状态/span ──
    string big = "int alpha = 1; ";
    for (int i = 0; i < 60; ++i) big += "abcdefghij";
    big += "\n";
    for (int i = 1; i < 25; ++i) big += "int value" + to_string(i) + " = " + to_string(i) + ";\n";
    CHECK(UICornerstone_SetString(g_uiInstance, g_ceH, "text", big.c_str()) == 1,
          "T1 SetString text via C ABI");
    CHECK(UICornerstone_CodeEditorLoadStyleDefs(g_uiInstance, g_ceH, kStyleDefs) == 1,
          "T1 load style defs");
    const size_t line0End = big.find('\n');
    const size_t line1End = big.find('\n', line0End + 1);
    const size_t line2Off = line1End + 1;
    UICodeEditorStyleSpan span;
    span.start = static_cast<uint32_t>(line2Off); span.end = static_cast<uint32_t>(line2Off + 3);
    span.styleName = "keyword";
    span.foreground = {255, 32, 32, 255};
    CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, g_ceH, &span, 1) == 1,
          "T1 set style span");
    BENCH->draw();
    g_ce->setSelection(2, 6);
    g_ce->setScrollX(20);
    g_ce->setScrollY(30);
    g_ce->setFocused(true);
    const int t1Cursor = g_ce->getCursorPosition();
    const string t1Selected = g_ce->getSelectedText();
    const int t1Sx = g_ce->getScrollX();
    const int t1Sy = g_ce->getScrollY();
    CHECK(t1Selected.size() == 4 && t1Sx > 0 && t1Sy > 0, "T1 initial selection/scroll nonzero");
    const int t1Changed = g_ceChanged;
    g_ce->resetPerfCountersForTest();
    const auto pc1 = g_ce->getPerfCountersForTest();
    CHECK(pc1.styleSpanStored == 1 && pc1.layoutRebuildCount == 0 && pc1.textChangedEventCount == 0,
          "T1 baseline perf counters");
    BENCH->draw();
    CHECK(countNearColorInRect(SRect(40, 40, 560, 220), SColor(0xFF, 0x20, 0x20, 0xFF), 8) > 0,
          "T1 token span rendered before theme reapply");
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T1 ApplyTheme");
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy), "T1 ApplyTheme keeps CodeEditor state");
    CHECK(g_ce->getStyleSpanCountForTest() == 1 && g_ceChanged == t1Changed,
          "T1 ApplyTheme keeps spans/no text-changed");
    {
        const auto pc = g_ce->getPerfCountersForTest();
        CHECK(pc.layoutRebuildCount == 0 && pc.styleSpanStored == 1 && pc.textChangedEventCount == 0,
              "T1 ApplyTheme no text replay rebuild/clear");
        SColor tc; CHECK(g_ce->getColorProperty(PropertyNames::kText, tc) && nearColorBytes(tc, 0x33, 0xCC, 0xFF),
                         "T1 theme text-color applied");
        SColor bg; CHECK(g_ce->getColorProperty(PropertyNames::kBackground, bg) && nearColorBytes(bg, 0x10, 0x18, 0x20),
                         "T1 theme background applied");
    }
    BENCH->draw();
    CHECK(countNearColorInRect(SRect(40, 40, 560, 220), SColor(0xFF, 0x20, 0x20, 0xFF), 8) > 0,
          "T1 token span preserved after ApplyTheme");
    CHECK(UICornerstone_SetThemeVariant(g_uiInstance, "dark") == 1, "T1 SetThemeVariant dark");
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy) && g_ce->getStyleSpanCountForTest() == 1 &&
          g_ceChanged == t1Changed, "T1 variant keeps state/spans");
    {
        SColor bg; CHECK(g_ce->getColorProperty(PropertyNames::kBackground, bg) && nearColorBytes(bg, 0x05, 0x0A, 0x10),
                         "T1 variant background applied");
        const auto pc = g_ce->getPerfCountersForTest();
        CHECK(pc.layoutRebuildCount == 0 && pc.styleSpanStored == 1, "T1 variant no rebuild/clear");
    }
    CHECK(UICornerstone_SetString(g_uiInstance, g_ceH, "classes", "ceClass") == 1, "T1 SetString classes");
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy) && g_ce->getStyleSpanCountForTest() == 1 &&
          g_ceChanged == t1Changed, "T1 classes change keeps state/spans");
    CHECK(UICornerstone_ClearThemeOverrides(g_uiInstance, g_ceH) == 1, "T1 ClearThemeOverrides");
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy) && g_ce->getStyleSpanCountForTest() == 1 &&
          g_ceChanged == t1Changed, "T1 ClearThemeOverrides keeps state/spans");
    CHECK(UICornerstone_SetThemeVariant(g_uiInstance, "default") == 1, "T1 reset variant default");
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy) && g_ce->getStyleSpanCountForTest() == 1,
          "T1 reset variant keeps state/spans");

    // ── T2：响应式媒体/RefreshResponsiveTheme/SetViewport dirty ──
    CHECK(UICornerstone_RefreshResponsiveTheme(g_uiInstance, 700.0f, 700.0f) == 1, "T2 RefreshResponsive compact");
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy) && g_ce->getStyleSpanCountForTest() == 1 &&
          g_ceChanged == t1Changed, "T2 compact refresh keeps state/spans");
    {
        SColor bg; CHECK(g_ce->getColorProperty(PropertyNames::kBackground, bg) && nearColorBytes(bg, 0x20, 0x30, 0x40),
                         "T2 media compact background applied");
    }
    CHECK(UICornerstone_RefreshResponsiveTheme(g_uiInstance, 1200.0f, 700.0f) == 1, "T2 RefreshResponsive wide");
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy) && g_ce->getStyleSpanCountForTest() == 1 &&
          g_ceChanged == t1Changed, "T2 wide refresh keeps state/spans");
    {
        SColor bg; CHECK(g_ce->getColorProperty(PropertyNames::kBackground, bg) && nearColorBytes(bg, 0x10, 0x18, 0x20),
                         "T2 media exit restores base background");
    }
    UICornerstone_SetViewport(g_uiInstance, 0.0f, 0.0f, 900.0f, 700.0f);
    UICornerstone_Update(g_uiInstance, 1.0 / 60.0);
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy) && g_ce->getStyleSpanCountForTest() == 1 &&
          g_ceChanged == t1Changed, "T2 viewport dirty Update keeps state/spans");
    UICornerstone_SetViewport(g_uiInstance, 0.0f, 0.0f, 1400.0f, 900.0f);
    UICornerstone_Update(g_uiInstance, 1.0 / 60.0);
    CHECK(ceStateMatches(big, t1Cursor, t1Selected, t1Sx, t1Sy) && g_ce->getStyleSpanCountForTest() == 1,
          "T2 viewport restore keeps state/spans");

    // ── T3：用户编辑后主题重应用不回退文本/不清 span ──
    CHECK(UICornerstone_SetString(g_uiInstance, g_ceH, "text", "abc") == 1, "T3 SetString old text");
    g_ce->setScrollX(0);
    g_ce->setScrollY(0);
    {
        UICodeEditorStyleSpan sOld;
        sOld.start = 0; sOld.end = 3; sOld.styleName = "keyword"; sOld.foreground = {255, 32, 32, 255};
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, g_ceH, &sOld, 1) == 1, "T3 set old span");
    }
    const int t3ChangedBefore = g_ceChanged;
    sendTextInput(g_ce.get(), "X");
    CHECK(g_ce->getText() == "abcX" && g_ceChanged == t3ChangedBefore + 1 &&
          g_ce->getStyleSpanCountForTest() == 0, "T3 user TextInput edits and clears spans");
    {
        UICodeEditorStyleSpan sNew;
        sNew.start = 0; sNew.end = 4; sNew.styleName = "keyword"; sNew.foreground = {255, 32, 32, 255};
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, g_ceH, &sNew, 1) == 1,
              "T3 resubmit span after edit");
    }
    g_ce->setSelection(1, 2);
    const int t3Cursor = g_ce->getCursorPosition();
    const string t3Sel = g_ce->getSelectedText();
    g_ce->resetPerfCountersForTest();
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T3 ApplyTheme after user edit");
    CHECK(g_ce->getText() == "abcX" && g_ce->getStyleSpanCountForTest() == 1 &&
          g_ce->getCursorPosition() == t3Cursor && g_ce->getSelectedText() == t3Sel &&
          g_ceChanged == t3ChangedBefore + 1, "T3 theme reapply preserves user-edited text/spans/selection");
    {
        const auto pc = g_ce->getPerfCountersForTest();
        CHECK(pc.layoutRebuildCount == 0 && pc.styleSpanStored == 1 && pc.textChangedEventCount == 0,
              "T3 reapply no text replay counters");
    }
    BENCH->draw();
    CHECK(countNearColorInRect(SRect(40, 40, 560, 220), SColor(0xFF, 0x20, 0x20, 0xFF), 8) > 0,
          "T3 edited text span rendered after reapply");

    // ── T5：显式文字色保护（SetColor/SetStateColor 不被 SetString 覆盖） ──
    CHECK(UICornerstone_SetColor(g_uiInstance, g_ceH, "text", UIColor{255, 0, 0, 255}) == 1, "T5 SetColor text red");
    CHECK(UICornerstone_SetString(g_uiInstance, g_ceH, "text", "color content") == 1, "T5 SetString content after color");
    {
        UICodeEditorStyleSpan s;
        s.start = 0; s.end = 5; s.styleName = "keyword"; s.foreground = {255, 32, 32, 255};
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, g_ceH, &s, 1) == 1, "T5 span set");
    }
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T5 ApplyTheme");
    CHECK(textOf(g_ceH) == "color content" && g_ce->getStyleSpanCountForTest() == 1,
          "T5 content/span preserved");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_ceH, "text"), 0xFF, 0x00, 0x00),
          "T5 explicit SetColor text survives SetString + ApplyTheme");
    {
        UIStateColor st;
        st.normal = {0, 200, 0, 255};
        st.hover = {0, 200, 0, 255};
        st.pressed = {0, 200, 0, 255};
        st.disabled = {0, 200, 0, 255};
        CHECK(UICornerstone_SetStateColor(g_uiInstance, g_ceH, "text", st) == 1, "T5 SetStateColor text green");
    }
    CHECK(UICornerstone_SetString(g_uiInstance, g_ceH, "text", "state content") == 1, "T5 SetString after state color");
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T5 state color ApplyTheme");
    CHECK(textOf(g_ceH) == "state content", "T5 state color content preserved");
    CHECK(nearUIColor(colorOf(g_uiInstance, g_ceH, "text"), 0x00, 0xC8, 0x00),
          "T5 explicit SetStateColor text survives SetString + ApplyTheme");
    UICornerstone_ClearThemeOverrides(g_uiInstance, g_ceH);

    // ── T6：其它文本控件（前置状态变化确保能区分修复前失败） ──
    CHECK(UICornerstone_SetString(g_uiInstance, g_ebH, "text", "editOld") == 1, "T6 EditBox SetString");
    g_eb->setFocused(true);
    sendTextInput(g_eb, "X");
    g_eb->setSelection(1, 4);
    CHECK(g_eb->getText() == "editOldX" && g_eb->getSelectedText() == "dit",
          "T6 EditBox user edit/selection state");
    CHECK(UICornerstone_RefreshResponsiveTheme(g_uiInstance, 900.0f, 700.0f) == 1, "T6 RefreshResponsive EditBox");
    CHECK(g_eb->getText() == "editOldX" && g_eb->getSelectedText() == "dit" &&
          g_eb->getCursorPosition() == 4, "T6 EditBox text/cursor/selection preserved");

    CHECK(UICornerstone_SetString(g_uiInstance, g_taH, "text", "taOld\nline") == 1, "T6 TextArea SetString");
    g_ta->setFocused(true);
    sendTextInput(g_ta, "X");
    g_ta->setSelection(1, 4);
    CHECK(g_ta->getText() == "taOld\nlineX" && g_ta->getSelectedText() == "aOl",
          "T6 TextArea user edit/selection state");
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T6 ApplyTheme TextArea");
    CHECK(g_ta->getText() == "taOld\nlineX" && g_ta->getSelectedText() == "aOl" &&
          g_ta->getCursorPosition() == 4, "T6 TextArea text/cursor/selection preserved");

    CHECK(UICornerstone_SetString(g_uiInstance, g_cbH, "text", "comboOld") == 1, "T6 ComboBox SetString");
    g_cb->setFocused(true);
    sendTextInput(g_cb, "Z");
    CHECK(g_cb->getText() == "comboOldZ", "T6 ComboBox TextInput edit");
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T6 ApplyTheme ComboBox");
    CHECK(g_cb->getText() == "comboOldZ", "T6 ComboBox edited text preserved");

    CHECK(UICornerstone_SetString(g_uiInstance, g_pbH, "text", "pbOld") == 1, "T6 ProgressBar SetString text");
    CHECK(UICornerstone_SetEnum(g_uiInstance, g_pbH, "text-mode", "percent") == 1, "T6 ProgressBar text-mode percent");
    CHECK(g_pb->getTextMode() == ProgressBarTextMode::Percent, "T6 ProgressBar mode percent before apply");
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T6 ApplyTheme ProgressBar");
    CHECK(g_pb->getTextMode() == ProgressBarTextMode::Percent,
          "T6 ProgressBar custom mode not replayed back to custom");
    {
        const char* ct = nullptr;
        CHECK(g_pb->getStringProperty(PropertyNames::kCustomText, ct) && ct && string(ct) == "pbOld",
              "T6 ProgressBar custom text preserved");
    }

    // ── T7：非文本显式字符串仍受保护/回放（排除只针对 kTextContent） ──
    CHECK(UICornerstone_SetString(g_uiInstance, g_ebH, "content-padding", "3 5") == 1,
          "T7 explicit content-padding");
    CHECK(UICornerstone_SetString(g_uiInstance, g_ebH, "font", "maplemono-nf-cn-regular") == 1,
          "T7 explicit font");
    CHECK(UICornerstone_SetString(g_uiInstance, g_ebH, "classes", "nontext") == 1, "T7 nontext classes");
    CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T7 ApplyTheme");
    {
        float l = 0, t = 0, r = 0, b = 0;
        CHECK(UICornerstone_GetContentPadding(g_uiInstance, g_ebH, &l, &t, &r, &b) == 1 &&
              std::fabs(l - 5.0f) < 0.01f && std::fabs(t - 3.0f) < 0.01f &&
              std::fabs(r - 5.0f) < 0.01f && std::fabs(b - 3.0f) < 0.01f,
              "T7 explicit content-padding survives theme reapply");
        char fb[64] = {0}; int fn = 0;
        CHECK(UICornerstone_GetString(g_uiInstance, g_ebH, "font", fb, (int)sizeof(fb), &fn) == 1 &&
              string(fb) == "maplemono-nf-cn-regular", "T7 explicit font survives theme reapply");
    }

    // ── T8：记录门与防御性回放（仅内部 C++ 测试辅助） ──
    {
        auto* ceControl = static_cast<Control*>(g_ce.get());
        auto rt = g_uiInstance->themeRuntime;
        CHECK(rt != nullptr, "T8 themeRuntime available");
        if (rt) {
            rt->clearOverrides(ceControl);
            CHECK(UICornerstone_SetString(g_uiInstance, g_ceH, "text", "guard text") == 1, "T8 set guard text");
            UICodeEditorStyleSpan s;
            s.start = 0; s.end = 5; s.styleName = "keyword"; s.foreground = {255, 32, 32, 255};
            CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, g_ceH, &s, 1) == 1, "T8 guard span");
            rt->recordExplicitString(ceControl, "text", "stale");
            CHECK(!rt->hasExplicitForTest(ceControl, "text"), "T8 recordExplicitString rejects text content");
            rt->recordExplicitString(ceControl, "text", "#FF0000");
            CHECK(!rt->hasExplicitForTest(ceControl, "text"), "T8 recordExplicitString rejects color-like text content");
            rt->injectExplicitForTest(ceControl, "text", json("stale"));
            CHECK(rt->hasExplicitForTest(ceControl, "text"), "T8 injected legacy explicit item present");
            const int changedBefore = g_ceChanged;
            CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T8 ApplyTheme with legacy content item");
            CHECK(g_ce->getText() == "guard text" && g_ce->getStyleSpanCountForTest() == 1 &&
                  g_ceChanged == changedBefore, "T8 non-color legacy text item skipped by replay");
            rt->injectExplicitForTest(ceControl, "text", json("#00FF00"));
            CHECK(UICornerstone_ApplyTheme(g_uiInstance, kTheme2) == 1, "T8 ApplyTheme with injected text color");
            SColor tc;
            CHECK(g_ce->getColorProperty(PropertyNames::kText, tc) && nearColorBytes(tc, 0x00, 0xFF, 0x00),
                  "T8 color explicit item still replayed as text color");
            rt->clearOverrides(ceControl);
        }
    }

    // ── T9：程序化 CodeEditor::setText 契约回归 ──
    {
        UICodeEditorStyleSpan s9;
        s9.start = 0; s9.end = 4; s9.styleName = "keyword"; s9.foreground = {255, 32, 32, 255};
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, g_ceH, &s9, 1) == 1,
              "T9 prepare span");
        const int changedBefore = g_ceChanged;
        g_ce->setText("newProgrammatic");
        CHECK(g_ce->getText() == "newProgrammatic", "T9 setText updates text");
        CHECK(g_ce->getStyleSpanCountForTest() == 0, "T9 setText clears spans");
        CHECK(g_ce->getCursorPosition() == (int)strlen("newProgrammatic") && !g_ce->hasSelection(),
              "T9 setText cursor to end/clears selection");
        CHECK(g_ceChanged == changedBefore, "T9 setText does not fire text-changed");
        CHECK(g_ce->getStyleDefCountForTest() >= 1, "T9 setText keeps style defs");
    }

    printf("== CR20261224002 theme explicit text checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

void applyInitialRender() {
    GET_RENDERDEVICE->setDrawColor(SColor(20, 22, 28));
    GET_RENDERDEVICE->clear();
    BENCH->draw();
}

class ThemeExplicitTextApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_theme_explicit_text");
        setup();
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        applyInitialRender();
        if (g_frame == 3 && !g_done) {
            g_done = true;
            runChecks();
        }
    }
    void onQuit() override { g_ce.reset(); }
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<ThemeExplicitTextApp>(argc, argv);
}
