// CR20261224001：code-editor 专项测试（样式定义/span、gutter/当前行、只读/IME、计数/缓存/C ABI）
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
#include "PartTypeRegistry.h"
#include "PlatformUtils.h"
#include "Theme.h"
#include "TestInstance.h"
#include "TestUtils.h"
#include "UICornerstoneAPI.h"
#include "../testing_scripts/code_editor_sample.h"

using namespace std;

namespace {

int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) \
    do { if (cond) { ++g_pass; printf("PASS %s\n", msg); } \
         else { ++g_fail; printf("FAIL %s\n", msg); } fflush(stdout); } while (0)

bool g_done = false;
int g_frame = 0;

class TestCodeEditor : public CodeEditor {
public:
    using CodeEditor::CodeEditor;
    void setCursorForTest(int pos) { m_cursorPosition = pos; clearSelection(); }
    void setSelectionForTest(int s, int e) { setSelection(s, e); }
    int cursorPos() const { return m_cursorPosition; }
};

shared_ptr<TestCodeEditor> g_editor;

uint32_t packColor(SColor c) {
    return (uint32_t(c.alphaByte()) << 24) | (uint32_t(c.blueByte()) << 16) |
           (uint32_t(c.greenByte()) << 8) | uint32_t(c.redByte());
}

uint32_t pixelAt(float x, float y) {
    auto* rd = BENCH->getRenderDevice();
    rd->flush();
    uint32_t p = 0;
    rd->readPixels(&p, SRect(x, y, 1.0f, 1.0f));
    return p;
}

int countColorInRect(const SRect& rect, SColor color) {
    int x0 = (int)std::floor(rect.left);
    int y0 = (int)std::floor(rect.top);
    int x1 = (int)std::ceil(rect.left + rect.width);
    int y1 = (int)std::ceil(rect.top + rect.height);
    if (x1 <= x0 || y1 <= y0) return 0;
    vector<uint32_t> pixels((size_t)(x1 - x0) * (y1 - y0), 0);
    auto* rd = BENCH->getRenderDevice();
    rd->flush();
    rd->readPixels(pixels.data(), SRect((float)x0, (float)y0, (float)(x1 - x0), (float)(y1 - y0)));
    const uint32_t packed = packColor(color);
    int count = 0;
    for (uint32_t p : pixels) if (p == packed) ++count;
    return count;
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

bool sendKey(KeyCode key, KeyMod mod = KeyMod::None) {
    auto ev = make_shared<Event>(EventType::KeyDown);
    ev->keyEvent.keycode = key;
    ev->keyEvent.mod = mod;
    return g_editor->handleEvent(ev);
}

void sendText(const char* text) {
    auto ev = make_shared<Event>(EventType::TextInput);
    strncpy_s(ev->textInput.text, sizeof(ev->textInput.text), text, _TRUNCATE);
    g_editor->handleEvent(ev);
}

const char* kCppStyleJson = R"JSON({
  "version": 1,
  "name": "cpp-dark",
  "styles": {
    "keyword": { "foreground": "#569CD6" },
    "comment": { "foreground": "#6A9955" },
    "string":  { "foreground": "#CE9178" }
  }
})JSON";

void redrawEditor() {
    BENCH->draw();
}

void runChecks() {
    // ── 1. 默认属性/类型 ──
    {
        const char* ctlType = nullptr;
        CHECK(g_editor->getStringProperty("control-type", ctlType) == 1 && ctlType &&
              strcmp(ctlType, "code-editor") == 0, "T1 control-type=code-editor");
        int iVal = 0; float fVal = 0.0f; SColor cVal;
        CHECK(g_editor->getBoolProperty(PropertyNames::kShowLineNumbers, iVal) && iVal == 1,
              "T1 show-line-numbers default true");
        CHECK(g_editor->getBoolProperty(PropertyNames::kCurrentLineHighlight, iVal) && iVal == 1,
              "T1 current-line-highlight default true");
        CHECK(g_editor->getFloatProperty(PropertyNames::kGutterWidth, fVal) && fVal == 0.0f,
              "T1 gutter-width default 0");
        CHECK(g_editor->getFloatProperty(PropertyNames::kGutterMinWidth, fVal) && fVal == 48.0f,
              "T1 gutter-min-width default 48");
        CHECK(g_editor->getFloatProperty(PropertyNames::kGutterPadding, fVal) && fVal == 8.0f,
              "T1 gutter-padding default 8");
        CHECK(g_editor->getFloatProperty(PropertyNames::kGutterBorderWidth, fVal) && fVal == 1.0f,
              "T1 gutter-border-width default 1");
        CHECK(g_editor->getColorProperty(PropertyNames::kGutterBackground, cVal) &&
              cVal.redByte() == 0x1B && cVal.greenByte() == 0x1F && cVal.blueByte() == 0x27,
              "T1 gutter-background default #1B1F27");
        CHECK(g_editor->getColorProperty(PropertyNames::kGutterTextColor, cVal) &&
              cVal.redByte() == 0x9A && cVal.greenByte() == 0xA7 && cVal.blueByte() == 0xB8,
              "T1 gutter-text-color default #9AA7B8");
        CHECK(g_editor->getColorProperty(PropertyNames::kSelectionBackground, cVal) &&
              cVal.redByte() == 0x2A && cVal.greenByte() == 0x4A && cVal.blueByte() == 0x7A,
              "T1 selection-background default #2A4A7A");
        CHECK(g_editor->getColorProperty(PropertyNames::kCurrentLineBackground, cVal) &&
              cVal.redByte() == 0x21 && cVal.greenByte() == 0x2B && cVal.blueByte() == 0x3A,
              "T1 current-line-background default #212B3A");
        CHECK(g_editor->getColorProperty(PropertyNames::kBackground, cVal) &&
              cVal.redByte() == 0x17 && cVal.greenByte() == 0x1B && cVal.blueByte() == 0x22,
              "T1 editor background default #171B22");
        CHECK(g_editor->getColorProperty(PropertyNames::kText, cVal) &&
              cVal.redByte() == 0xDC && cVal.greenByte() == 0xE5 && cVal.blueByte() == 0xF2,
              "T1 editor text default #DCE5F2");
    }

    // ── 2. 可加载样式定义 ──
    {
        g_editor->resetPerfCountersForTest();
        CHECK(g_editor->loadStyleDefs(kCppStyleJson) == 1, "T2 load valid style defs");
        CHECK(g_editor->getStyleDefCountForTest() == 3, "T2 style def count=3");
        CHECK(g_editor->getPerfCountersForTest().styleDefLoadCount == 1, "T2 styleDefLoadCount=1");
        CHECK(g_editor->loadStyleDefs("not json") == 0 && g_editor->getStyleDefCountForTest() == 3,
              "T2 invalid JSON atomic keep defs");
        CHECK(g_editor->loadStyleDefs(R"({"version":1,"styles":{"a":{"foreground":"#FF0000"}},"extra":1})") == 0,
              "T2 unknown top field rejected");
        CHECK(g_editor->loadStyleDefs(R"({"version":2,"styles":{}})") == 0, "T2 wrong version rejected");
        CHECK(g_editor->loadStyleDefs(R"({"version":1,"styles":{"bad name":"#fff"}})") == 0,
              "T2 bad style name rejected");
        CHECK(g_editor->loadStyleDefs(R"({"version":1,"styles":{"k":{"foreground":"#FF0000","bold":true}}})") == 0,
              "T2 unknown style field rejected");
        CHECK(g_editor->loadStyleDefs(R"({"version":1,"styles":{"k":{"foreground":"#12345"}}})") == 0,
              "T2 bad color rejected");
        CHECK(g_editor->loadStyleDefs(R"({"version":1,"styles":{"k":{"background":"#112233"}}})") == 0,
              "T2 missing foreground rejected");
        string tooMany = R"({"version":1,"styles":{)";
        for (int i = 0; i < 1025; ++i) {
            if (i) tooMany += ",";
            tooMany += "\"s" + to_string(i) + "\":{\"foreground\":\"#112233\"}";
        }
        tooMany += "}}";
        CHECK(g_editor->loadStyleDefs(tooMany) == 0 && g_editor->getStyleDefCountForTest() == 3,
              "T2 >1024 styles rejected atomically");
        string tooBig = R"({"version":1,"name":")" + string(1024 * 1024, 'x') + R"(","styles":{}})";
        CHECK(g_editor->loadStyleDefs(tooBig) == 0, "T2 >1MiB JSON rejected");
    }

    // ── 3. 文本基础/计数/清空样式 ──
    {
        g_editor->setBackendTextCacheEnabledForTest(false);
        g_editor->setText("line0\nline1\nline2");
        CHECK(g_editor->getTotalLines() == 3, "T3 total lines=3");
        g_editor->resetPerfCountersForTest();
        g_editor->setText("aaa\nbbb\nccc");
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.layoutRebuildCount == 1 && pc.lineIndexTouchedLines == 3,
                  "T3 setText full rebuild once, touched=N=3");
            CHECK(pc.measuredLineWidthCount == 0, "T3 setText no line width pre-measure");
            CHECK(pc.styleSpanStored == 0, "T3 setText clears spans");
            CHECK(pc.textCopyCount <= 1, "T3 setText copies at most once");
            CHECK(pc.textChangedEventCount == 0, "T3 setText no text-changed");
        }
        // 单字符插入（中间行）
        g_editor->setCursorForTest(5);
        g_editor->resetPerfCountersForTest();
        sendText("Z");
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(g_editor->getText() == "aaa\nbZbb\nccc", "T3 single char insert text");
            CHECK(pc.layoutRebuildCount == 0, "T3 insert no full line rebuild");
            CHECK(pc.lineIndexTouchedLines <= 2, "T3 insert touched <=2 lines");
            CHECK(pc.styleSpanStored == 0, "T3 insert clears spans");
            CHECK(pc.textChangedEventCount == 1, "T3 insert fires text-changed once");
            CHECK(pc.textCopyCount == 0, "T3 insert no whole text copy");
        }
        // 回车换行
        g_editor->setCursorForTest(6);
        g_editor->resetPerfCountersForTest();
        sendKey(KeyCode::Return);
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(g_editor->getTotalLines() == 4, "T3 return adds a line");
            CHECK(pc.layoutRebuildCount == 0, "T3 return no full rebuild");
            CHECK(pc.lineIndexTouchedLines <= 3, "T3 return touched <=3 lines");
            CHECK(pc.textChangedEventCount == 1, "T3 return fires text-changed once");
        }
        // 反向删除换行（当前光标在 newline 后行首；Backspace 删除前一换行）
        g_editor->resetPerfCountersForTest();
        sendKey(KeyCode::Backspace);
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(g_editor->getTotalLines() == 3, "T3 backspace merges line");
            CHECK(pc.layoutRebuildCount == 0 && pc.lineIndexTouchedLines <= 3,
                  "T3 backspace no full rebuild, touched<=3");
            CHECK(pc.textChangedEventCount == 1, "T3 backspace fires text-changed once");
        }
        // 空行/尾随换行边界
        g_editor->setText("a\n");
        CHECK(g_editor->getTotalLines() == 2, "T3 trailing newline creates empty line");
        g_editor->setText("");
        CHECK(g_editor->getTotalLines() == 1, "T3 empty text one line");
        CHECK(g_editor->getCursorLayoutLine(0) == 0, "T3 empty cursor line 0");
    }

    // ── 4. 样式 span 规范化/原子/UTF-8/文本变更清空 ──
    {
        g_editor->setText("中abc\ndef");
        g_editor->resetPerfCountersForTest();
        CodeEditorStyleInput spans[5];
        spans[0] = {0, 10, "keyword", SColor(1, 2, 3, 255)};
        spans[1] = {3, 6, "comment", SColor(4, 5, 6, 255)};
        spans[2] = {5, 8, "string", SColor(7, 8, 9, 255)};
        CHECK(g_editor->setStyleSpans(spans, 3) == 1, "T4 set unordered/overlap spans ok");
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.styleNormalizeCount == 1 && pc.styleSortCount == 1, "T4 unordered uses sort path");
            CHECK(pc.layoutRebuildCount == 0 && pc.textChangedEventCount == 0, "T4 spans no layout/event");
            CHECK(g_editor->getText() == "中abc\ndef", "T4 spans keep text");
        }
        // 有序/不重叠快路径
        g_editor->resetPerfCountersForTest();
        CodeEditorStyleInput ordered[2];
        ordered[0] = {0, 3, "keyword", SColor(1, 2, 3, 255)};
        ordered[1] = {3, 6, "comment", SColor(4, 5, 6, 255)};
        CHECK(g_editor->setStyleSpans(ordered, 2) == 1, "T4 ordered spans ok");
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.styleNormalizeCount == 1 && pc.styleSortCount == 0, "T4 ordered linear path");
            CHECK(pc.styleSpanStored == 2, "T4 stored 2 spans");
            CHECK(pc.measuredLineWidthCount == 0 && pc.layoutRebuildCount == 0,
                  "T4 span set no measure/rebuild");
        }
        // UTF-8 码点边界扩展：起始/结束落在“中”(3字节)内部 → 扩展为整码点 [0,3)
        CodeEditorStyleInput utf8Span{1, 2, nullptr, SColor(255, 0, 0, 255)};
        CHECK(g_editor->setStyleSpans(&utf8Span, 1) == 1 && g_editor->getStyleSpanCountForTest() == 1,
              "T4 UTF-8 boundary span accepted");
        // 未知 styleName 原子失败保留旧 span
        CodeEditorStyleInput badSpan{0, 3, "no-such-style", SColor(0, 0, 0, 255)};
        CHECK(g_editor->setStyleSpans(&badSpan, 1) == 0 && g_editor->getStyleSpanCountForTest() == 1,
              "T4 unknown styleName atomic fail");
        // 非法 count / NULL
        CHECK(g_editor->setStyleSpans(nullptr, -1) == 0 && g_editor->setStyleSpans(nullptr, 1) == 0,
              "T4 negative/NULL span params rejected");
        // count=0 清空
        CHECK(g_editor->setStyleSpans(nullptr, 0) == 1 && g_editor->getStyleSpanCountForTest() == 0,
              "T4 count=0 clears spans");
        // 定义移除后命名 span 仍保留并回退保存的 foreground
        CHECK(g_editor->loadStyleDefs(kCppStyleJson) == 1, "T4 reload defs");
        CHECK(g_editor->setStyleSpans(ordered, 2) == 1, "T4 set named spans");
        CHECK(g_editor->loadStyleDefs(R"({"version":1,"styles":{}})") == 1,
              "T4 empty styles clears defs");
        CHECK(g_editor->getStyleDefCountForTest() == 0 && g_editor->getStyleSpanCountForTest() == 2,
              "T4 clearing defs keeps spans");
        // 文本编辑清空 span 但保留定义表
        CHECK(g_editor->loadStyleDefs(kCppStyleJson) == 1, "T4 reload defs again");
        CHECK(g_editor->setStyleSpans(ordered, 2) == 1, "T4 re-set spans");
        g_editor->setCursorForTest(0);
        g_editor->resetPerfCountersForTest();
        sendText("X");
        CHECK(g_editor->getStyleSpanCountForTest() == 0 && g_editor->getStyleDefCountForTest() == 3,
              "T4 text input clears spans, keeps defs");
    }

    // ── 5. 只读/IME/剪贴板/焦点 ──
    {
        g_editor->setText("readonly\ntext");
        g_editor->setReadOnly(true);
        g_editor->setCursorForTest(2);
        g_editor->resetPerfCountersForTest();
        sendText("abc");
        sendKey(KeyCode::Return);
        sendKey(KeyCode::Backspace);
        sendKey(KeyCode::Del);
        if (auto* ib = g_editor->getInputBackend()) ib->setClipboardText("paste");
        sendKey(KeyCode::V, KeyMod::Ctrl);
        sendKey(KeyCode::X, KeyMod::Ctrl);
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(g_editor->getText() == "readonly\ntext", "T5 read-only blocks all edit entries");
            CHECK(pc.textChangedEventCount == 0 && pc.layoutRebuildCount == 0,
                  "T5 read-only no changed event/rebuild");
        }
        g_editor->setReadOnly(false);
        // IME/TextInput 提交：单次 changed、清 span、行索引增量
        g_editor->setCursorForTest(2);
        CodeEditorStyleInput span{0, 3, nullptr, SColor(1, 2, 3, 255)};
        g_editor->setStyleSpans(&span, 1);
        g_editor->resetPerfCountersForTest();
        sendText("中");
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(g_editor->getText() == "re中adonly\ntext", "T5 IME text input inserts UTF-8");
            CHECK(pc.textChangedEventCount == 1 && pc.styleSpanStored == 0,
                  "T5 IME commit changed once and clears span");
            CHECK(pc.layoutRebuildCount == 0 && pc.lineIndexTouchedLines <= 2,
                  "T5 IME incremental line index");
        }
        // 焦点切换：失焦隐藏当前行高亮/光标，不改变文本
        g_editor->setText("focus-line\nsecond");
        g_editor->setFocused(true);
        bool focusedBefore = g_editor->isFocused();
        g_editor->setFocused(false);
        CHECK(focusedBefore && !g_editor->isFocused(), "T5 focus toggle");
        CHECK(g_editor->getText() == "focus-line\nsecond", "T5 focus change keeps text");
        g_editor->setFocused(true);
    }

    // ── 6. 绘制/像素（gutter/当前行/选区/样式） ──
    {
        g_editor->setReadOnly(false);
        g_editor->setShowLineNumbers(true);
        g_editor->setCurrentLineHighlight(true);
        g_editor->setGutterWidth(0);
        g_editor->setGutterMinWidth(48);
        g_editor->setGutterPadding(8);
        g_editor->setGutterBorderWidth(1);
        g_editor->setText("a   b\nsecond\nthird");
        g_editor->loadStyleDefs(kCppStyleJson);
        CodeEditorStyleInput sp{0, 1, "keyword", SColor(1, 2, 3, 255)};
        g_editor->setStyleSpans(&sp, 1);
        g_editor->setFocused(true);
        g_editor->setCursorForTest((int)strlen("a   b\n"));   // line 1
        redrawEditor();
        const SRect dr = g_editor->getDrawRect();
        const int lh = g_editor->getLineHeight();
        const float marginLeft = 8.0f, marginTop = 4.0f;
        const float effectiveGutter = g_editor->getEffectiveGutterWidthForTest();
        const float textLeft = dr.left + marginLeft + effectiveGutter;
        const float textTop = dr.top + marginTop;
        // gutter 背景
        const uint32_t gutPx = pixelAt(dr.left + 3.0f, dr.top + dr.height * 0.5f);
        CHECK(gutPx == packColor(SColor(0x1B, 0x1F, 0x27, 0xFF)), "T6 gutter background pixel");
        // 检视修复：gutter 背景/边线裁剪到文本视口 [margin.top, textBottom]；上下 margin 显示编辑区背景
        g_editor->setMargin(Margin(8.0f, 6.0f, 8.0f, 6.0f));
        g_editor->setText("margin-gutter\nsecond");
        g_editor->setCursorForTest(0);
        redrawEditor();
        const SRect drMargin = g_editor->getDrawRect();
        CHECK(pixelAt(drMargin.left + 3.0f, drMargin.top + 2.0f) ==
              packColor(SColor(0x17, 0x1B, 0x22, 0xFF)),
              "T6 gutter clipped at top margin (editor bg visible)");
        CHECK(pixelAt(drMargin.left + 3.0f, drMargin.top + 10.0f) ==
              packColor(SColor(0x1B, 0x1F, 0x27, 0xFF)),
              "T6 gutter background inside text viewport");
        g_editor->setMargin(Margin(8.0f, 4.0f, 8.0f, 4.0f));
        g_editor->setText("a   b\nsecond\nthird");
        g_editor->loadStyleDefs(kCppStyleJson);
        CodeEditorStyleInput spRestore{0, 1, "keyword", SColor(1, 2, 3, 255)};
        g_editor->setStyleSpans(&spRestore, 1);
        g_editor->setFocused(true);
        g_editor->setCursorForTest((int)strlen("a   b\n"));
        redrawEditor();
        // 当前行高亮（line1 右侧空白）
        const float hlY = textTop + (float)lh * 1.5f;
        const uint32_t hlPx = pixelAt(dr.left + dr.width - 20.0f, hlY);
        CHECK(hlPx == packColor(SColor(0x21, 0x2B, 0x3A, 0xFF)), "T6 current line highlight pixel");
        // 失焦后当前行高亮隐藏（背景恢复控件背景）
        g_editor->setFocused(false);
        redrawEditor();
        const uint32_t noHlPx = pixelAt(dr.left + dr.width - 20.0f, hlY);
        CHECK(noHlPx == packColor(SColor(0x17, 0x1B, 0x22, 0xFF)), "T6 unfocused hides current line highlight");
        g_editor->setFocused(true);
        // 选区背景（覆盖当前行；选中 line1 的空格来露出底色）
        g_editor->setText("a   b\ns   d");
        g_editor->setSelectionForTest(7, 10);   // line1 的三个空格
        g_editor->setCursorForTest(7);
        g_editor->setSelectionForTest(7, 10);
        redrawEditor();
        SRect selRect(textLeft + 2.0f, textTop + (float)lh * 1.0f + 2.0f,
                      (float)lh * 4.0f, (float)lh - 4.0f);
        int selPixels = countColorInRect(selRect, SColor(0x2A, 0x4A, 0x7A, 0xFF));
        CHECK(selPixels > 0, "T6 selection background overrides current line");
        // 关键字红色样式像素（样式定义 #569CD6 → B=0xD6 较高；改为红色断言更直接）
        CHECK(g_editor->loadStyleDefs(R"({"version":1,"styles":{"keyword":{"foreground":"#FF0000"}}})") == 1,
              "T6 red style def loaded");
        g_editor->setText("KEY\nplain");
        CodeEditorStyleInput redSpan{0, 3, "keyword", SColor(0, 0, 255, 255)};
        g_editor->setStyleSpans(&redSpan, 1);
        g_editor->setCursorForTest(0);
        g_editor->setFocused(false);   // 失焦避免当前行/光标影响，仍绘制文本
        redrawEditor();
        SRect textRect(textLeft, textTop, 160.0f, (float)lh);
        int redPixels = countNearColorInRect(textRect, SColor(255, 0, 0, 255), 110);
        CHECK(redPixels > 0, "T6 named style red token pixels");
        // 行号隐藏：gutter 区域恢复控件背景
        g_editor->setShowLineNumbers(false);
        redrawEditor();
        const uint32_t hiddenGutterPx = pixelAt(dr.left + 3.0f, dr.top + dr.height * 0.5f);
        CHECK(hiddenGutterPx == packColor(SColor(0x17, 0x1B, 0x22, 0xFF)),
              "T6 hide line numbers removes gutter");
        g_editor->setShowLineNumbers(true);
        g_editor->setFocused(true);
        // 行数跨位数刷新 gutter 宽度（9→10 行）
        string nine = "1\n2\n3\n4\n5\n6\n7\n8\n9";
        g_editor->setText(nine);
        g_editor->resetPerfCountersForTest();
        g_editor->setCursorForTest((int)g_editor->getText().size());
        sendKey(KeyCode::End);
        sendKey(KeyCode::Return);
        CHECK(g_editor->getTotalLines() == 10, "T6 9->10 lines");
        CHECK(g_editor->getPerfCountersForTest().gutterWidthUpdateCount >= 1,
              "T6 gutter width refresh on digit count change");
    }

    // ── 7. 性能确定性计数（2MB / 20000 行 / 50000 span + 可视区绘制 + 缓存） ──
    {
        g_editor->setFocused(true);
        g_editor->setBackendTextCacheEnabledForTest(false);
        g_editor->setShowLineNumbers(true);
        // 与基准共用确定性 xorshift64 样本生成器：2MiB / 20000 行 / 8KB 单行
        const CodeEditorSample::Sample sample = CodeEditorSample::Generate(2 * 1024 * 1024, 20000, 8192);
        const string& big = sample.text;
        g_editor->resetPerfCountersForTest();
        g_editor->setText(big);
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(g_editor->getTotalLines() == 20000, "T7 main sample 20000 lines");
            CHECK(pc.layoutRebuildCount == 1, "T7 setText layoutRebuildCount=1");
            CHECK(pc.lineIndexTouchedLines == 20000, "T7 setText touchedLines=N=20000");
            CHECK(pc.measuredLineWidthCount == 0, "T7 setText lazy width no measure");
            CHECK(pc.styleSpanStored == 0, "T7 setText spans cleared");
            CHECK(pc.textCopyCount <= 1, "T7 setText copy <=1");
        }
        // 有序 50000 span 快路径
        const auto rawSpans = CodeEditorSample::GenerateOrderedSpans(big.size(), 50000);
        vector<CodeEditorStyleInput> many;
        many.reserve(rawSpans.size());
        for (const auto& s : rawSpans) {
            many.push_back({s.first, s.second, nullptr, SColor(200, 100, 50, 255)});
        }
        g_editor->resetPerfCountersForTest();
        CHECK(g_editor->setStyleSpans(many.data(), (int)many.size()) == 1, "T7 set 50000 ordered spans ok");
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.styleNormalizeCount == 1 && pc.styleSortCount == 0,
                  "T7 ordered 50000 spans linear path");
            CHECK(pc.styleSpanStored <= 50000 && pc.styleSpanStored >= 40000,
                  "T7 styleSpanStored <= 50000");
            CHECK(pc.layoutRebuildCount == 0 && pc.measuredLineWidthCount == 0 &&
                  pc.textChangedEventCount == 0, "T7 spans no layout/measure/event");
        }
        // 单帧绘制：仅可视行 / 相交 span，不遍历全部
        redrawEditor();
        {
            const auto pc = g_editor->getPerfCountersForTest();
            const SRect dr = g_editor->getDrawRect();
            const float marginTop = 4.0f;
            const int lh = g_editor->getLineHeight();
            const int visibleBound = (int)std::ceil((dr.height - marginTop * 2.0f) / lh) + 1;
            CHECK(pc.visibleLineDrawCount > 0 && pc.visibleLineDrawCount <= visibleBound,
                  "T7 draw only visible lines (<=ceil(H/lh)+1)");
            CHECK(pc.visibleStyleSpanVisited > 0 && pc.visibleStyleSpanVisited < 2000,
                  "T7 draw visits only visible intersecting spans");
            CHECK(pc.styleLookupBinaryCount > 0 && pc.styleLookupBinaryCount < 100000,
                  "T7 style lookup logarithmic/visible bound");
            CHECK(pc.textCopyCount == 0, "T7 draw no whole text copy");
            CHECK(pc.measuredLineWidthCount <= 50, "T7 draw measures only visible lines lazily");
        }
        // 单行编辑（中部：定位第 12000 行起点 + 偏移）
        const int midLine = 12000;
        int offset = 0;
        int curLine = 0;
        for (size_t i = 0; i < big.size(); ++i) {
            if (curLine == midLine) { offset = (int)i; break; }
            if (big[i] == '\n') ++curLine;
        }
        offset += 5;
        g_editor->setCursorForTest(offset);
        // 滚动到中部使该行可见
        g_editor->setIntProperty(PropertyNames::kScrollY, midLine * g_editor->getLineHeight());
        redrawEditor();
        g_editor->resetPerfCountersForTest();
        sendText("Q");
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.layoutRebuildCount == 0, "T7 single edit no full rebuild");
            CHECK(pc.lineIndexTouchedLines <= 2, "T7 single edit touched <=2 lines");
            CHECK(pc.textChangedEventCount == 1 && pc.styleSpanStored == 0, "T7 edit changed once & clears spans");
            CHECK(pc.textCopyCount == 0, "T7 edit no whole copy");
        }
        redrawEditor();
        CHECK(g_editor->getPerfCountersForTest().measuredLineWidthCount <= 2,
              "T7 redraw after edit measures only dirty/visible line");
    }

    // ── 8. 后端文本对象缓存（测试开关开/关 + 失效/隐藏清理） ──
    {
        g_editor->setText("cache-line-one\ncache-line-two");
        g_editor->setCursorForTest(0);
        g_editor->setBackendTextCacheEnabledForTest(true);
        redrawEditor();   // 预热缓存
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.backendTextCacheEntries > 0 && pc.backendTextCreateCount > 0,
                  "T8 cache prewarm creates entries");
        }
        g_editor->resetPerfCountersForTest();
        for (int i = 0; i < 5; ++i) redrawEditor();
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.backendTextCreateCount == 0, "T8 cached frames create=0");
            CHECK(pc.backendTextDestroyCount == 0, "T8 cached frames destroy=0");
            CHECK(pc.backendTextCacheEntries > 0, "T8 cache entries retained");
        }
        // 文本编辑立即清空缓存并销毁
        const int entriesBefore = (int)g_editor->getPerfCountersForTest().backendTextCacheEntries;
        g_editor->setCursorForTest(0);
        sendText("X");
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.backendTextCacheEntries == 0, "T8 text edit clears cache");
            CHECK(pc.backendTextDestroyCount == entriesBefore, "T8 edit destroys all cached objects");
        }
        redrawEditor();
        CHECK(g_editor->getPerfCountersForTest().backendTextCacheEntries > 0, "T8 cache rebuilt after draw");
        // 隐藏清空
        g_editor->setVisible(false);
        {
            const auto pc = g_editor->getPerfCountersForTest();
            CHECK(pc.backendTextCacheEntries == 0, "T8 hide clears cache");
        }
        g_editor->setVisible(true);
        redrawEditor();
        // 关闭缓存 → 清空缓存且不再创建
        g_editor->setBackendTextCacheEnabledForTest(false);
        CHECK(g_editor->getPerfCountersForTest().backendTextCacheEntries == 0,
              "T8 disabling cache clears entries");
        g_editor->resetPerfCountersForTest();
        redrawEditor();
        CHECK(g_editor->getPerfCountersForTest().backendTextCreateCount == 0,
              "T8 cache disabled draw creates no backend objects");
    }

    // ── 9. C ABI（创建/类型/样式定义/span 原子错误/属性） ──
    {
        UIControlHandle ce = UICornerstone_CreateCodeEditor(g_uiInstance, 640, 40, 260, 120, 1.0f, 1.0f);
        CHECK(ce != nullptr, "T9 C ABI CreateCodeEditor");
        char typeBuf[64] = {0};
        CHECK(UICornerstone_GetControlType(g_uiInstance, ce, typeBuf, sizeof(typeBuf)) == 1 &&
              strcmp(typeBuf, "code-editor") == 0, "T9 GetControlType=code-editor");
        CHECK(UICornerstone_SetBool(g_uiInstance, ce, "show-line-numbers", 0) == 1, "T9 SetBool show-line-numbers");
        int b = 1;
        CHECK(UICornerstone_GetBool(g_uiInstance, ce, "show-line-numbers", &b) == 1 && b == 0,
              "T9 GetBool show-line-numbers");
        CHECK(UICornerstone_SetFloat(g_uiInstance, ce, "gutter-width", 64.0f) == 1, "T9 SetFloat gutter-width");
        float f = 0;
        CHECK(UICornerstone_GetFloat(g_uiInstance, ce, "gutter-width", &f) == 1 && std::fabs(f - 64.0f) < 0.01f,
              "T9 GetFloat gutter-width");
        UIColor col = {0x11, 0x22, 0x33, 0xFF};
        CHECK(UICornerstone_SetColor(g_uiInstance, ce, "gutter-background", col) == 1, "T9 SetColor gutter-background");
        UIColor outCol = {0, 0, 0, 0};
        CHECK(UICornerstone_GetColor(g_uiInstance, ce, "gutter-background", &outCol) == 1 &&
              outCol.r == 0x11 && outCol.g == 0x22 && outCol.b == 0x33, "T9 GetColor gutter-background");
        CHECK(UICornerstone_SetString(g_uiInstance, ce, "text", "hello\nworld") == 1, "T9 SetString text");
        char textBuf[64] = {0};
        int textLen = 0;
        CHECK(UICornerstone_GetString(g_uiInstance, ce, "text", textBuf, sizeof(textBuf), &textLen) == 1 &&
              strcmp(textBuf, "hello\nworld") == 0 && textLen == 11, "T9 GetString text");
        CHECK(UICornerstone_CodeEditorLoadStyleDefs(g_uiInstance, ce, kCppStyleJson) == 1,
              "T9 LoadStyleDefs valid");
        CHECK(UICornerstone_CodeEditorLoadStyleDefs(g_uiInstance, ce, "{bad") == 0,
              "T9 LoadStyleDefs invalid");
        CHECK(UICornerstone_CodeEditorLoadStyleDefs(g_uiInstance, ce, nullptr) == 0,
              "T9 LoadStyleDefs NULL");
        UICodeEditorStyleSpan spans[2];
        spans[0] = {0, 5, "keyword", {255, 255, 255, 255}};
        spans[1] = {2, 8, nullptr, {10, 20, 30, 255}};
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, ce, spans, 2) == 1,
              "T9 SetStyleSpans valid");
        UICodeEditorStyleSpan badUnknown = {0, 2, "unknown", {255, 255, 255, 255}};
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, ce, &badUnknown, 1) == 0,
              "T9 SetStyleSpans unknown style rejected");
        auto* ceImpl = dynamic_cast<CodeEditor*>(static_cast<Control*>(ce));
        CHECK(ceImpl && ceImpl->getStyleSpanCountForTest() == 2, "T9 failed span set atomic keeps old spans");
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, ce, nullptr, -1) == 0,
              "T9 SetStyleSpans count<0 rejected");
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, ce, nullptr, 1) == 0,
              "T9 SetStyleSpans NULL spans rejected");
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, ce, nullptr, 0) == 1,
              "T9 SetStyleSpans count=0 clears");
        CHECK(ceImpl && ceImpl->getStyleSpanCountForTest() == 0, "T9 count=0 spans empty");
        // 错误类型句柄
        UIControlHandle ta = UICornerstone_CreateTextArea(g_uiInstance, 920, 40, 120, 80, 1.0f, 1.0f);
        CHECK(ta != nullptr && UICornerstone_CodeEditorLoadStyleDefs(g_uiInstance, ta, kCppStyleJson) == 0,
              "T9 wrong control type rejected");
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, ta, spans, 2) == 0,
              "T9 wrong control type spans rejected");
        CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, nullptr, spans, 2) == 0 &&
              UICornerstone_CodeEditorLoadStyleDefs(g_uiInstance, nullptr, kCppStyleJson) == 0,
              "T9 NULL handle rejected");
    }

    // ── 10. 滚动位置在普通重绘后保持（光标不在视口时不强行拉回） ──
    {
        g_editor->setShowLineNumbers(true);
        string manyLines;
        for (int i = 0; i < 60; ++i) {
            if (i) manyLines += '\n';
            manyLines += "line-" + to_string(i);
        }
        g_editor->setText(manyLines);
        g_editor->setCursorForTest(0);
        redrawEditor();
        g_editor->setIntProperty(PropertyNames::kScrollY, 44);
        redrawEditor();
        CHECK(g_editor->getScrollY() == 44, "T10 vertical scroll persists across redraw");

        string longLine(300, 'x');
        longLine += "\nsecond";
        g_editor->setText(longLine);
        g_editor->setCursorForTest(0);
        redrawEditor();
        g_editor->setIntProperty(PropertyNames::kScrollX, 40);
        redrawEditor();
        CHECK(g_editor->getScrollX() == 40, "T10 horizontal scroll persists across redraw");
        g_editor->setIntProperty(PropertyNames::kScrollX, 0);

        // 缩放功能：2x 复合缩放后 drawRect/字号/gutter 按缩放绘制，恢复 1x
        g_editor->setText("scaled\ntext");
        g_editor->setCursorForTest(0);
        g_editor->setScaleX(2.0f);
        g_editor->setScaleY(2.0f);
        g_editor->update();
        redrawEditor();
        const SRect drScaled = g_editor->getDrawRect();
        CHECK(std::fabs(g_editor->getScaleXX() - 2.0f) < 0.01f &&
              std::fabs(g_editor->getScaleYY() - 2.0f) < 0.01f,
              "T10 scale 2x applied");
        CHECK(std::fabs(drScaled.width - 1120.0f) < 2.0f, "T10 scale 2x drawRect width");
        const uint32_t scaledGutterPx = pixelAt(drScaled.left + 10.0f, drScaled.top + 10.0f);
        CHECK(scaledGutterPx == packColor(SColor(0x1B, 0x1F, 0x27, 0xFF)),
              "T10 scale 2x gutter background pixel");
        g_editor->setScaleX(1.0f);
        g_editor->setScaleY(1.0f);
        g_editor->update();
        redrawEditor();
    }

    // ── 11. 旧 EditBox Del 只读修复回归 ──
    {
        auto eb = make_shared<EditBox>(nullptr, SRect(640, 200, 160, 40));
        BENCH->addControl(eb);
        eb->create();
        eb->setText("abc");
        eb->setReadOnly(true);
        eb->setFocused(true);
        auto ev = make_shared<Event>(EventType::KeyDown);
        ev->keyEvent.keycode = KeyCode::Del;
        eb->handleEvent(ev);
        CHECK(eb->getText() == "abc", "T10 EditBox read-only Del does not delete");
    }

    // ── 12. JSON 解析/属性/part-types 注册 ──
    {
        const char* layoutJson = R"JSON({
          "controls": [{
            "type": "code-editor",
            "id": "crCodeEdLayout",
            "rect": { "x": 20, "y": 300, "w": 420, "h": 180 },
            "text": "int main() {\n    return 0;\n}",
            "read-only": true,
            "show-line-numbers": false,
            "current-line-highlight": false,
            "gutter-width": 64,
            "gutter-min-width": 40,
            "gutter-padding": 6,
            "gutter-border-width": 2,
            "gutter-background": "#112233",
            "gutter-text-color": "#445566",
            "gutter-border-color": "#778899",
            "current-line-background": "#AABBCC",
            "selection-background": "#DDEEFF",
            "line-height": 22,
            "scroll-bar": { "thickness": 10 },
            "font-size": 18,
            "colors": { "background": "#010203", "border": "#040506", "text": "#070809" }
          }]
        })JSON";
        CHECK(UICornerstone_LoadLayout(g_uiInstance, layoutJson) == 1, "T11 LoadLayout code-editor");
        auto* ceLayout = dynamic_cast<CodeEditor*>(static_cast<Control*>(
            UICornerstone_FindControl(g_uiInstance, "crCodeEdLayout")));
        CHECK(ceLayout != nullptr, "T11 layout creates CodeEditor control");
        if (ceLayout) {
            int iv = 0; float fv = 0.0f; SColor cv; const char* sv = nullptr;
            CHECK(ceLayout->getStringProperty("text", sv) == 1 && sv &&
                  strcmp(sv, "int main() {\n    return 0;\n}") == 0, "T11 layout text applied");
            CHECK(ceLayout->getBoolProperty(PropertyNames::kReadOnly, iv) && iv == 1, "T11 layout read-only");
            CHECK(ceLayout->getBoolProperty(PropertyNames::kShowLineNumbers, iv) && iv == 0,
                  "T11 layout show-line-numbers");
            CHECK(ceLayout->getBoolProperty(PropertyNames::kCurrentLineHighlight, iv) && iv == 0,
                  "T11 layout current-line-highlight");
            CHECK(ceLayout->getFloatProperty(PropertyNames::kGutterWidth, fv) && std::fabs(fv - 64.0f) < 0.01f,
                  "T11 layout gutter-width");
            CHECK(ceLayout->getFloatProperty(PropertyNames::kGutterMinWidth, fv) && std::fabs(fv - 40.0f) < 0.01f,
                  "T11 layout gutter-min-width");
            CHECK(ceLayout->getIntProperty(PropertyNames::kLineHeight, iv) && iv == 22, "T11 layout line-height");
            void* layoutBar = nullptr;
            float barThickness = 0.0f;
            auto* layoutBarImpl = (ceLayout->getPtrProperty(PropertyNames::kScrollBarProp, layoutBar) && layoutBar)
                ? dynamic_cast<ControlImpl*>(static_cast<Control*>(layoutBar)) : nullptr;
            CHECK(layoutBarImpl &&
                  layoutBarImpl->getFloatProperty(PropertyNames::kThickness, barThickness) &&
                  std::fabs(barThickness - 10.0f) < 0.01f,
                  "T11 layout embedded scroll-bar.thickness");
            CHECK(ceLayout->getColorProperty(PropertyNames::kGutterBackground, cv) &&
                  cv.redByte() == 0x11 && cv.greenByte() == 0x22 && cv.blueByte() == 0x33,
                  "T11 layout gutter-background");
            CHECK(ceLayout->getColorProperty(PropertyNames::kSelectionBackground, cv) &&
                  cv.redByte() == 0xDD && cv.greenByte() == 0xEE && cv.blueByte() == 0xFF,
                  "T11 layout selection-background");
            CHECK(ceLayout->getColorProperty(PropertyNames::kBackground, cv) &&
                  cv.redByte() == 0x01 && cv.greenByte() == 0x02 && cv.blueByte() == 0x03,
                  "T11 layout colors.background");
        }
        // part-types 注册表
        const PartTypeSpec* spec = PartTypeRegistry::find("code-editor");
        CHECK(spec != nullptr && spec->controlType == ControlType::CodeEditor &&
              !spec->root && spec->child && spec->propertyMap,
              "T11 part-types code-editor leaf target");
        CHECK(spec && PartTypeRegistry::hasField(*spec, "gutter-width") &&
              PartTypeRegistry::hasField(*spec, "selection-background") &&
              PartTypeRegistry::hasField(*spec, "show-line-numbers") &&
              !PartTypeRegistry::hasField(*spec, "word-wrap") &&
              !PartTypeRegistry::hasField(*spec, "placeholder"),
              "T11 part-types code-editor static fields (no runtime style spans)");
        CHECK(PartTypeRegistry::controlTypeForSchema("code-editor") == ControlType::CodeEditor,
              "T11 part-types controlTypeForSchema");
        std::string ptErr;
        CHECK(PartTypeRegistry::selfCheck(&ptErr), "T11 PartTypeRegistry selfCheck");
        Theme theme;
        CHECK(theme.getFontName(PropertyNames::kThemeCatCodeEditor) == FontName::MapleMono_NF_CN_Regular &&
              theme.getFontSize(PropertyNames::kThemeCatCodeEditor) == 16,
              "T11 Theme code-editor fallback mono/16");
    }

    printf("== CR20261224001 code-editor checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

void setup() {
    g_editor = make_shared<TestCodeEditor>(nullptr, SRect(40.0f, 40.0f, 560.0f, 220.0f), 1.0f, 1.0f);
    BENCH->addControl(g_editor);
    g_editor->create();
    g_editor->setVisible(true);
    g_editor->setFocused(true);
}

class CodeEditorApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_code_editor");
        setup();
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); ++g_frame; }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(20, 22, 28));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
        if (g_frame == 3 && !g_done) {
            g_done = true;
            runChecks();
        }
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<CodeEditorApp>(argc, argv);
}
