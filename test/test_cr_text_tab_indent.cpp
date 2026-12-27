// CR20261226002：TextArea/CodeEditor Tab/Shift+Tab 空格制表位缩进专项测试
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "Bench.h"
#include "TextArea.h"
#include "CodeEditor.h"
#include "AppCallbacks.h"
#include "TestUtils.h"
#include "TestInstance.h"
#include "PropertyNames.h"
#include "UICornerstoneAPI.h"
#include "../testing_scripts/code_editor_sample.h"

using namespace std;

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

shared_ptr<Event> textEv(const string& s) {
    auto ev = make_shared<Event>(EventType::TextInput);
    memset(ev->textInput.text, 0, sizeof(ev->textInput.text));
    const size_t n = min(s.size(), sizeof(ev->textInput.text) - 1);
    memcpy(ev->textInput.text, s.data(), n);
    return ev;
}
shared_ptr<Event> keyEv(KeyCode code, KeyMod mod = KeyMod::None) {
    auto ev = make_shared<Event>(EventType::KeyDown);
    ev->keyEvent.keycode = code;
    ev->keyEvent.mod = mod;
    ev->keyEvent.scancode = 0;
    ev->keyEvent.repeat = false;
    return ev;
}

class TestTextArea : public TextArea {
public:
    TestTextArea() : TextArea(nullptr, SRect(10, 10, 360, 180)) {}
    int selStart() const { return m_selectionStart; }
    int selEnd() const { return m_selectionEnd; }
    int cur() const { return m_cursorPosition; }
    void setSel(int s, int e, int c) { m_selectionStart = s; m_selectionEnd = e; m_cursorPosition = c; }
};
class TestCodeEditor : public CodeEditor {
public:
    TestCodeEditor() : CodeEditor(nullptr, SRect(400, 10, 360, 180)) {}
    int selStart() const { return m_selectionStart; }
    int selEnd() const { return m_selectionEnd; }
    int cur() const { return m_cursorPosition; }
};

void runTests() {
    // CR20261227001：UTF-8 字节样本（避免源码编码歧义）
    const string kZhong = "\xE4\xB8\xAD";              // 中
    const string kWen = "\xE6\x96\x87";                // 文
    const string kNi = "\xE4\xBD\xA0";                 // 你
    const string kKa = "\xE3\x81\x8B";                 // か
    const string kU3099 = "\xE3\x82\x99";              // U+3099 Mn(EAW W)
    const string kU302A = "\xE3\x80\xAA";              // U+302A Mn(EAW W)
    const string kU16FE4 = "\xF0\x96\xBF\xA4";         // U+16FE4 Mn(EAW W)
    const string kU00AD = "\xC2\xAD";                  // U+00AD Cf(页 0)
    const string kEmoji = "\xF0\x9F\x98\x80";          // 😀 U+1F600 W
    const string kThumb = "\xF0\x9F\x91\x8D";          // 👍 U+1F44D W
    const string kZWJ = "\xE2\x80\x8D";                // U+200D Cf
    const string kComb = "\xCC\x81";                   // U+0301 Mn
    const string kVS16 = "\xEF\xB8\x8F";               // U+FE0F Mn
    const string kHeart = "\xE2\x9D\xA4";              // ❤ U+2764 N
    const string kPlusMinus = "\xC2\xB1";              // ± U+00B1 A
    const string kHalfKata = "\xEF\xBD\xB1";           // ｱ U+FF71 H
    const string kFullComma = "\xEF\xBC\x8C";          // ， U+FF0C F
    const string kFullExcl = "\xEF\xBC\x81";           // ！ U+FF01 F
    const string kFullA = "\xEF\xBC\xA1";              // Ａ U+FF21 F
    const string kIdeoSpace = "\xE3\x80\x80";          // U+3000 F
    const string kHiraA = "\xE3\x81\x82";              // あ
    const string kKataA = "\xE3\x82\xA2";              // ア
    const string kHangulHan = "\xED\x95\x9C";          // 한
    const string kExtB = "\xF0\xA0\x80\x80";           // U+20000 W

    // ---- defaults / properties ----
    auto ta = make_shared<TestTextArea>();
    BENCH->addControl(ta);
    ta->create();
    ta->setFocused(true);
    CHECK(!ta->isTabIndent() && ta->getTabWidth() == 4, "TextArea default tab-indent=false/tab-width=4");
    CHECK(!ta->setTabWidth(0) && !ta->setTabWidth(17) && ta->getTabWidth() == 4, "TextArea invalid tab-width rejected");
    CHECK(ta->setTabWidth(1) && ta->setTabWidth(16) && ta->getTabWidth() == 16, "TextArea tab-width boundary 1/16");
    ta->setTabWidth(4);
    int b = 0;
    CHECK(ta->setBoolProperty("tab-indent", 1) == 1 && ta->getBoolProperty("tab-indent", b) == 1 && b == 1, "TextArea bool property tab-indent");
    CHECK(ta->setIntProperty("tab-width", 2) == 1 && ta->getIntProperty("tab-width", b) == 1 && b == 2, "TextArea int property tab-width");
    CHECK(ta->setIntProperty("tab-width", 0) == 0 && ta->getIntProperty("tab-width", b) == 1 && b == 2, "TextArea invalid int property keeps old");
    ta->setTabWidth(4);

    auto ce = make_shared<TestCodeEditor>();
    BENCH->addControl(ce);
    ce->create();
    ce->setFocused(true);
    CHECK(ce->isTabIndent() && ce->getTabWidth() == 4, "CodeEditor default tab-indent=true/tab-width=4");
    CHECK(ce->setBoolProperty("tab-indent", 0) == 1 && ce->getBoolProperty("tab-indent", b) == 1 && b == 0, "CodeEditor property tab-indent override");
    CHECK(ce->setBoolProperty("tab-indent", 1) == 1 && ce->getBoolProperty("tab-indent", b) == 1 && b == 1, "CodeEditor property tab-indent re-enable");
    CHECK(ce->setIntProperty("tab-width", 8) == 1 && ce->getIntProperty("tab-width", b) == 1 && b == 8, "CodeEditor property tab-width override");
    CHECK(ce->setIntProperty("tab-width", 17) == 0 && ce->getIntProperty("tab-width", b) == 1 && b == 8, "CodeEditor invalid tab-width keeps old");
    ce->setTabWidth(4);

    // ---- TextArea basic tab / undo / redo ----
    int changed = 0;
    ta->setOnTextChangedHandler([&](shared_ptr<Control>, string) { ++changed; });
    ta->setTabIndent(true);
    ta->setFocused(true);
    ta->setText("");
    changed = 0;
    ta->setSelection(0, 0);
    CHECK(ta->handleTabKey(false), "TextArea handleTabKey consumes");
    CHECK(ta->getText() == "    " && ta->cur() == 4 && ta->selStart() == 4 && ta->selEnd() == 4,
          "TextArea Tab at col0 inserts tab-width spaces");
    CHECK(changed == 1 && ta->getUndoDepthForTest() == 1, "TextArea Tab single callback/history step");
    CHECK(ta->undo() && ta->getText().empty() && ta->cur() == 0, "TextArea Tab undo");
    CHECK(changed == 2, "TextArea Tab undo callback");
    CHECK(ta->redo() && ta->getText() == "    ", "TextArea Tab redo");

    ta->setText("ab");
    ta->setSelection(2, 2);
    CHECK(ta->handleTabKey(false) && ta->getText() == "ab  " && ta->cur() == 4, "TextArea Tab aligns to next stop");
    ta->setText("\t");
    ta->setSelection(1, 1);
    CHECK(ta->handleTabKey(false) && ta->getText() == "\t    " && ta->cur() == 5, "TextArea existing tab advances tab stop");

    // ---- UTF-8 normalization ----
    ta->setText("\xE4\xBD\xA0"); // 你
    ta->setSelection(1, 2);
    CHECK(ta->cur() == 2, "TextArea setSelection cursor=end");
    CHECK(ta->handleTabKey(false), "TextArea Tab accepts internal UTF-8 offset");
    CHECK(ta->getText() == "\xE4\xBD\xA0  " && ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
          "TextArea Tab snaps internal codepoint offset to codepoint end and inserts spaces");
    CHECK(ta->undo() && ta->getText() == "\xE4\xBD\xA0" && ta->selStart() == 1 && ta->selEnd() == 2 && ta->cur() == 2,
          "TextArea Tab undo restores original raw three fields");
    ta->setText("\xE4\xBD\xA0");
    ta->setSelection(1, 2);
    int depthBefore = ta->getUndoDepthForTest();
    int changedBefore = changed;
    CHECK(ta->handleTabKey(true), "TextArea Shift+Tab no-hunk consumes");
    CHECK(ta->getText() == "\xE4\xBD\xA0" && ta->selStart() == 1 && ta->selEnd() == 2 && ta->cur() == 2,
          "TextArea Shift+Tab no-hunk does not write back normalized fields");
    CHECK(ta->getUndoDepthForTest() == depthBefore && changed == changedBefore, "TextArea Shift+Tab no-hunk no history/callback");

    // ---- single-line selection replace / same spaces no-op ----
    ta->setText("abcdef");
    ta->setSelection(1, 4);
    changed = 0;
    CHECK(ta->handleTabKey(false) && ta->getText() == "a   ef" && ta->cur() == 4 && ta->selStart() == 4 && ta->selEnd() == 4,
          "TextArea single-line selection Tab replaces selection and clears");
    CHECK(changed == 1 && ta->getUndoDepthForTest() == 1, "TextArea selection replace one callback/history");
    CHECK(ta->undo() && ta->getText() == "abcdef" && ta->selStart() == 1 && ta->selEnd() == 4 && ta->cur() == 4,
          "TextArea selection replace undo restores selection");
    ta->setText("a   b");
    ta->setSelection(1, 4);
    changed = 0;
    depthBefore = ta->getUndoDepthForTest();
    CHECK(ta->handleTabKey(false) && ta->getText() == "a   b", "TextArea same-space replacement keeps bytes");
    CHECK(ta->cur() == 4 && ta->selStart() == 4 && ta->selEnd() == 4, "TextArea same-space clears selection/moves cursor");
    CHECK(ta->getUndoDepthForTest() == depthBefore && changed == 0, "TextArea same-space no history/callback");

    // ---- multi-line Tab ----
    const string multiOrig = "a\n\t   code\n  x";
    const string multiExpected = "    a\n\t    code\n    x";
    ta->setText(multiOrig);
    ta->setSelection(0, (int)multiOrig.size());
    changed = 0;
    CHECK(ta->handleTabKey(false), "TextArea multi-line Tab consumes");
    CHECK(ta->getText() == multiExpected, "TextArea multi-line Tab wsEnd semantics");
    CHECK(ta->selStart() == 4 && ta->selEnd() == 21 && ta->cur() == 21, "TextArea multi-line Tab selection field mapping");
    CHECK(changed == 1 && ta->getUndoDepthForTest() == 1, "TextArea multi-line Tab one callback/history");
    CHECK(ta->undo() && ta->getText() == multiOrig && ta->selStart() == 0 && ta->selEnd() == (int)multiOrig.size(),
          "TextArea multi-line Tab undo restores text/selection");
    CHECK(ta->redo() && ta->getText() == multiExpected && ta->selStart() == 4 && ta->selEnd() == 21,
          "TextArea multi-line Tab redo restores text/selection");

    // ---- multi-line Shift+Tab / mixed leading whitespace ----
    const string shiftOrig = "    a\n\tb\n  c\nno";
    ta->setText(shiftOrig);
    ta->setSelection(0, (int)shiftOrig.size());
    CHECK(ta->handleTabKey(true), "TextArea multi-line Shift+Tab consumes");
    CHECK(ta->getText() == "a\nb\nc\nno", "TextArea multi-line Shift+Tab removes one indent level per line");
    CHECK(ta->undo() && ta->getText() == shiftOrig, "TextArea multi-line Shift+Tab undo");
    ta->setText("  \t");
    ta->setSelection(0, 0);
    CHECK(ta->handleTabKey(true) && ta->getText() == "\t", "TextArea Shift+Tab mixed space+tab removes leading spaces only");
    ta->setText("\t   ");
    ta->setSelection(0, 0);
    CHECK(ta->handleTabKey(true) && ta->getText() == "   ", "TextArea Shift+Tab tab+spaces removes one tab");
    ta->setText("  x");
    ta->setSelection(0, 0);
    CHECK(ta->handleTabKey(true) && ta->getText() == "x", "TextArea Shift+Tab removes <= tabWidth spaces");

    // ---- direct handleEvent Tab path ----
    ta->setTabIndent(true);
    ta->setText("ab");
    ta->setSelection(2, 2);
    CHECK(ta->handleEvent(keyEv(KeyCode::Tab)) == true && ta->getText() == "ab  ", "TextArea direct handleEvent Tab consumes");

    // ---- CodeEditor default Tab / incremental / undo ----
    ce->setFocused(true);
    ce->setText("ab");
    ce->setSelection(2, 2);
    ce->resetPerfCountersForTest();
    int ceChanged = 0;
    ce->setOnTextChanged([&](shared_ptr<Control>, string) { ++ceChanged; });
    CHECK(ce->handleTabKey(false), "CodeEditor Tab consumes by default");
    CHECK(ce->getText() == "ab  " && ce->cur() == 4, "CodeEditor Tab inserts spaces");
    auto perf = ce->getPerfCountersForTest();
    CHECK(perf.layoutRebuildCount == 0 && perf.textCopyCount == 0, "CodeEditor Tab uses incremental path");
    CHECK(perf.textChangedEventCount == 1 && ceChanged == 1, "CodeEditor Tab one text-changed");
    CHECK(ce->undo() && ce->getText() == "ab", "CodeEditor Tab undo");
    CHECK(ce->getPerfCountersForTest().textChangedEventCount == 2, "CodeEditor Tab undo counter +1");
    CHECK(ce->redo() && ce->getText() == "ab  ", "CodeEditor Tab redo");

    ce->setText(multiOrig);
    ce->setSelection(0, (int)multiOrig.size());
    ce->resetPerfCountersForTest();
    CHECK(ce->handleTabKey(false) && ce->getText() == multiExpected, "CodeEditor multi-line Tab matches TextArea semantics");
    CHECK(ce->getPerfCountersForTest().layoutRebuildCount == 0 && ce->getPerfCountersForTest().textCopyCount == 0,
          "CodeEditor multi-line Tab incremental");
    CHECK(ce->undo() && ce->getText() == multiOrig, "CodeEditor multi-line Tab undo");

    // CodeEditor direct handleEvent Tab
    ce->setText("x");
    ce->setSelection(1, 1);
    CHECK(ce->handleEvent(keyEv(KeyCode::Tab)) == true && ce->getText() == "x   ", "CodeEditor direct handleEvent Tab consumes");

    // CodeEditor tab-indent=false -> not consumed by handleTabKey/handleEvent
    ce->setTabIndent(false);
    ce->setText("x");
    ce->setFocusable(true);
    CHECK(ce->handleEvent(keyEv(KeyCode::Tab)) == false && ce->getText() == "x", "CodeEditor tab-indent=false Tab returns false");

    // ---- Bench root Tab interception path ----
    ta->setTabIndent(true);
    ta->setTabWidth(4);
    ta->setText("z");
    ta->setSelection(1, 1);
    GET_FOCUSMANAGER->focusControl(ta.get());
    ta->setFocused(true);
    CHECK(GET_FOCUSMANAGER->getCurrentFocused() == ta.get(), "Bench focus manager focuses TextArea");
    CHECK(BENCH->handleEvent(keyEv(KeyCode::Tab)) == true && ta->getText() == "z   ", "Bench root Tab consumed by TextArea tab-indent");
    CHECK(BENCH->handleEvent(keyEv(KeyCode::Tab, KeyMod::Ctrl)) == true && ta->getText() == "z   ", "Bench Ctrl+Tab not consumed as indent");

    // ---- C ABI property + ThemeStyle explicit priority ----
    {
        UIControlHandle taH = reinterpret_cast<UIControlHandle>(static_cast<Control*>(ta.get()));
        int v = 0;
        const char* theme = R"({"styles":[{"selector":"text-area","declarations":{"tab-indent":"1","tab-width":8}},{"selector":"code-editor","declarations":{"tab-indent":"true","tab-width":6}}]})";
        CHECK(UICornerstone_ApplyTheme(g_uiInstance, theme) == 1, "ApplyTheme tab declarations");
        CHECK(UICornerstone_GetBool(g_uiInstance, taH, "tab-indent", &v) == 1 && v == 1 &&
              UICornerstone_GetInt(g_uiInstance, taH, "tab-width", &v) == 1 && v == 8,
              "Theme sets tab-indent/tab-width when not explicit");
        CHECK(UICornerstone_SetBool(g_uiInstance, taH, "tab-indent", 0) == 1, "C ABI SetBool tab-indent");
        CHECK(UICornerstone_GetBool(g_uiInstance, taH, "tab-indent", &v) == 1 && v == 0, "C ABI GetBool tab-indent");
        CHECK(UICornerstone_SetInt(g_uiInstance, taH, "tab-width", 2) == 1, "C ABI SetInt tab-width");
        CHECK(UICornerstone_GetInt(g_uiInstance, taH, "tab-width", &v) == 1 && v == 2, "C ABI GetInt tab-width");
        CHECK(UICornerstone_SetInt(g_uiInstance, taH, "tab-width", 17) == 0, "C ABI SetInt invalid tab-width rejected");
        CHECK(UICornerstone_ApplyTheme(g_uiInstance, theme) == 1, "ApplyTheme reapply");
        CHECK(UICornerstone_GetBool(g_uiInstance, taH, "tab-indent", &v) == 1 && v == 0 &&
              UICornerstone_GetInt(g_uiInstance, taH, "tab-width", &v) == 1 && v == 2,
              "Theme keeps explicit tab-indent/tab-width");
        UIControlHandle ceH = reinterpret_cast<UIControlHandle>(static_cast<Control*>(ce.get()));
        CHECK(UICornerstone_SetInt(g_uiInstance, ceH, "tab-width", 5) == 1, "C ABI CodeEditor SetInt tab-width");
        CHECK(UICornerstone_GetInt(g_uiInstance, ceH, "tab-width", &v) == 1 && v == 5, "C ABI CodeEditor GetInt tab-width");
        CHECK(UICornerstone_ApplyTheme(g_uiInstance, theme) == 1, "ApplyTheme variant reapply");
        CHECK(UICornerstone_GetInt(g_uiInstance, ceH, "tab-width", &v) == 1 && v == 5, "Theme keeps explicit CodeEditor tab-width");
    }
    // ---- 边界：反向选区 / 空行多行 / UTF-8 码点内部选区 / 非法字节 ----
    {
        ta->setFocused(true);
        ta->setTabIndent(true);
        ta->setTabWidth(4);
        ta->setText("ab");
        ta->setSel(2, 0, 0);
        CHECK(ta->handleTabKey(false) && ta->getText() == "    " &&
              ta->selStart() == 4 && ta->selEnd() == 4 && ta->cur() == 4,
              "arrow reversed selection single-line Tab replaces and clears");
        ta->setText("a\n\nb");
        ta->setSelection(0, 4);
        CHECK(ta->handleTabKey(false) && ta->getText() == "    a\n    \n    b",
              "multi-line Tab adds indent to empty line too");
        CHECK(ta->undo() && ta->getText() == "a\n\nb", "multi-line empty line undo");
        ta->setText("\xE4\xBD\xA0" "a");
        ta->setSelection(1, 4);
        CHECK(ta->handleTabKey(false) && ta->getText() == "\xE4\xBD\xA0  " &&
              ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
              "UTF-8 internal selection snap replaces selection with tab spaces");
        CHECK(ta->undo() && ta->getText() == "\xE4\xBD\xA0" "a" &&
              ta->selStart() == 1 && ta->selEnd() == 4 && ta->cur() == 4,
              "UTF-8 internal selection undo restores raw cursor/selection");
        ta->setText("\xFF");
        ta->setSelection(1, 1);
        CHECK(ta->handleTabKey(false) && ta->getText() == "\xFF   " && ta->cur() == 4,
              "invalid UTF-8 byte counts as single column and is not split");
        ta->setText("  x");
        ta->setSel(0, 0, 0);
        CHECK(ta->handleTabKey(true) && ta->getText() == "x", "Shift+Tab single-line current line removes spaces");
    }

    // ---- CR20261227001：等宽显示列（CJK/全角/零宽/重叠组合记号/U+00AD/width 边界） ----
    {
        ta->setFocused(true);
        ta->setTabIndent(true);
        ta->setTabWidth(4);
        auto tabTa = [&](const string& input, int selS, int selE, int curPos, int width,
                         const string& expected, int expCur, const string& label) {
            ta->setTabIndent(true);
            ta->setTabWidth(width);
            ta->setText(input);
            ta->setSel(selS, selE, curPos);
            const bool consumed = ta->handleTabKey(false);
            CHECK(consumed, (label + " consumes").c_str());
            CHECK(ta->getText() == expected, (label + " text").c_str());
            CHECK(ta->selStart() == expCur && ta->selEnd() == expCur && ta->cur() == expCur,
                  (label + " cursor/selection").c_str());
        };
        // 基础宽字符/全角/假名/谚文/4 字节 CJK
        tabTa(kZhong, 3, 3, 3, 4, kZhong + "  ", 5, "T2 CJK 中");
        tabTa(kZhong + kWen, 6, 6, 6, 4, kZhong + kWen + "    ", 10, "T2 CJK 中文 at stop");
        tabTa(kZhong + "a", 4, 4, 4, 4, kZhong + "a ", 5, "T2 CJK 中a");
        tabTa("a" + kZhong, 4, 4, 4, 4, "a" + kZhong + " ", 5, "T2 CJK a中");
        tabTa(kFullComma, 3, 3, 3, 4, kFullComma + "  ", 5, "T2 fullwidth comma");
        tabTa(kFullExcl, 3, 3, 3, 4, kFullExcl + "  ", 5, "T2 fullwidth exclamation");
        tabTa(kFullA, 3, 3, 3, 4, kFullA + "  ", 5, "T2 fullwidth A");
        tabTa(kIdeoSpace, 3, 3, 3, 4, kIdeoSpace + "  ", 5, "T2 ideographic space U+3000");
        tabTa(kHiraA, 3, 3, 3, 4, kHiraA + "  ", 5, "T2 hiragana");
        tabTa(kKataA, 3, 3, 3, 4, kKataA + "  ", 5, "T2 katakana");
        tabTa(kHangulHan, 3, 3, 3, 4, kHangulHan + "  ", 5, "T2 hangul");
        tabTa(kExtB, 4, 4, 4, 4, kExtB + "  ", 6, "T2 4-byte CJK ExtB U+20000");
        // 混合已有 \t
        tabTa(kZhong + "\t", 4, 4, 4, 4, kZhong + "\t    ", 8, "T2 中+tab");
        tabTa("\t" + kZhong, 4, 4, 4, 4, "\t" + kZhong + "  ", 6, "T2 tab+中");
        tabTa("a\t" + kZhong, 5, 5, 5, 4, "a\t" + kZhong + "  ", 7, "T2 a+tab+中");
        tabTa(kZhong + "a\t", 5, 5, 5, 4, kZhong + "a\t    ", 9, "T2 中a+tab");
        // emoji/零宽/组合/歧义/半角
        tabTa(kEmoji, 4, 4, 4, 4, kEmoji + "  ", 6, "T2 emoji grimacing");
        tabTa(kEmoji + kZWJ + kThumb, 11, 11, 11, 4, kEmoji + kZWJ + kThumb + "    ", 15, "T2 emoji ZWJ sequence");
        tabTa("e" + kComb, 3, 3, 3, 4, "e" + kComb + "   ", 6, "T2 combining acute");
        tabTa(kHeart + kVS16, 6, 6, 6, 4, kHeart + kVS16 + "   ", 9, "T2 heart+VS16");
        tabTa(kPlusMinus, 2, 2, 2, 4, kPlusMinus + "   ", 5, "T2 ambiguous plus-minus");
        tabTa(kHalfKata, 3, 3, 3, 4, kHalfKata + "   ", 6, "T2 halfwidth katakana");
        tabTa(kZhong + kComb, 5, 5, 5, 4, kZhong + kComb + "  ", 7, "T2 中+combining");
        tabTa("e" + kComb + "a", 4, 4, 4, 4, "e" + kComb + "a  ", 6, "T2 e+combining+a");
        // 重叠组合记号（Mn 优先于 EAW W）与页 0 U+00AD
        tabTa(kU3099, 3, 3, 3, 4, kU3099 + "    ", 7, "T2 U+3099 zero priority");
        tabTa(kKa + kU3099, 6, 6, 6, 4, kKa + kU3099 + "  ", 8, "T2 か+U+3099");
        tabTa(kZhong + kU16FE4, 7, 7, 7, 4, kZhong + kU16FE4 + "  ", 9, "T2 中+U+16FE4");
        tabTa(kU302A, 3, 3, 3, 4, kU302A + "    ", 7, "T2 U+302A zero priority");
        tabTa(kU00AD, 2, 2, 2, 4, kU00AD + "    ", 6, "T2 U+00AD page0 zero");
        tabTa("a" + kU00AD, 3, 3, 3, 4, "a" + kU00AD + "   ", 6, "T2 a+U+00AD");
        // 非法/截断字节
        tabTa("\xFF", 1, 1, 1, 4, "\xFF   ", 4, "T2 invalid FF");
        tabTa("\x80", 1, 1, 1, 4, "\x80   ", 4, "T2 stray continuation 80");
        tabTa("\xE4", 1, 1, 1, 4, "\xE4   ", 4, "T2 truncated E4");
        tabTa("\xE4\xBD", 2, 2, 2, 4, "\xE4\xBD  ", 4, "T2 truncated E4 BD");
        tabTa(kZhong + "\xFF", 4, 4, 4, 4, kZhong + "\xFF ", 5, "T2 CJK+invalid byte");
        tabTa("\xF5", 1, 1, 1, 4, "\xF5   ", 4, "T2 invalid F5 lead");
        tabTa("\xC0\xAF", 2, 2, 2, 4, "\xC0\xAF  ", 4, "T2 overlong C0 AF bytes");
        tabTa("\xED\xA0\x80", 3, 3, 3, 4, "\xED\xA0\x80 ", 4, "T2 surrogate ED A0 80 bytes");
        // 宽度边界 1/16
        tabTa(kZhong, 3, 3, 3, 1, kZhong + " ", 4, "T2 width1 CJK");
        tabTa(kZhong, 3, 3, 3, 16, kZhong + string(14, ' '), 17, "T2 width16 CJK");
        ta->setTabWidth(4);

        // “你”码点内部光标/选区 undo 原始字段
        {
            ta->setTabIndent(true);
            ta->setTabWidth(4);
            ta->setText(kNi);
            ta->setSel(1, 1, 1);
            CHECK(ta->handleTabKey(false) && ta->getText() == kNi + "  " &&
                  ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
                  "T2 你 cursor offset1 Tab");
            CHECK(ta->undo() && ta->getText() == kNi &&
                  ta->selStart() == 1 && ta->selEnd() == 1 && ta->cur() == 1,
                  "T2 你 cursor offset1 undo restores 1,1,1");
            ta->setText(kNi);
            ta->setSel(2, 2, 2);
            CHECK(ta->handleTabKey(false) && ta->getText() == kNi + "  " &&
                  ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
                  "T2 你 cursor offset2 Tab");
            CHECK(ta->undo() && ta->getText() == kNi &&
                  ta->selStart() == 2 && ta->selEnd() == 2 && ta->cur() == 2,
                  "T2 你 cursor offset2 undo restores 2,2,2");
            ta->setText(kNi + "a");
            ta->setSelection(1, 4);
            CHECK(ta->handleTabKey(false) && ta->getText() == kNi + "  " &&
                  ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
                  "T2 你a selection Tab");
            CHECK(ta->undo() && ta->getText() == kNi + "a" &&
                  ta->selStart() == 1 && ta->selEnd() == 4 && ta->cur() == 4,
                  "T2 你a selection undo restores raw fields");
        }

        // T3 单行选区 CJK / 反向 / 同空格 / 长度变化 / 跨换行
        {
            ta->setTabIndent(true);
            ta->setTabWidth(4);
            ta->setText(kZhong + "x");
            ta->setSelection(3, 4);
            changed = 0;
            int d0 = ta->getUndoDepthForTest();
            CHECK(ta->handleTabKey(false) && ta->getText() == kZhong + "  " &&
                  ta->cur() == 5 && ta->selStart() == 5 && ta->selEnd() == 5,
                  "T3 CJK single-line selection replaces with 2 spaces");
            CHECK(changed == 1 && ta->getUndoDepthForTest() == d0 + 1,
                  "T3 CJK selection one callback/history step");
            CHECK(ta->undo() && ta->getText() == kZhong + "x" &&
                  ta->selStart() == 3 && ta->selEnd() == 4 && ta->cur() == 4,
                  "T3 CJK selection undo");
            CHECK(ta->redo() && ta->getText() == kZhong + "  " &&
                  ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
                  "T3 CJK selection redo");
            ta->setText(kZhong + "x");
            ta->setSel(4, 3, 3);
            CHECK(ta->handleTabKey(false) && ta->getText() == kZhong + "  " &&
                  ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
                  "T3 CJK reversed selection Tab");
            ta->setText(kZhong + "  ");
            ta->setSelection(3, 5);
            changed = 0;
            d0 = ta->getUndoDepthForTest();
            CHECK(ta->handleTabKey(false) && ta->getText() == kZhong + "  " &&
                  ta->cur() == 5 && ta->selStart() == 5 && ta->selEnd() == 5,
                  "T3 CJK same-space replacement keeps bytes/clears selection");
            CHECK(changed == 0 && ta->getUndoDepthForTest() == d0,
                  "T3 CJK same-space no history/callback");
            ta->setText(kZhong + " ");
            ta->setSelection(3, 4);
            changed = 0;
            d0 = ta->getUndoDepthForTest();
            CHECK(ta->handleTabKey(false) && ta->getText() == kZhong + "  " &&
                  ta->cur() == 5 && ta->selStart() == 5 && ta->selEnd() == 5,
                  "T3 CJK one-space selection replaces with 2 spaces");
            CHECK(changed == 1 && ta->getUndoDepthForTest() == d0 + 1,
                  "T3 CJK one-space one callback/history");
            ta->setText(kZhong + kWen);
            ta->setSelection(3, 6);
            CHECK(ta->handleTabKey(false) && ta->getText() == kZhong + "  " &&
                  ta->cur() == 5 && ta->selStart() == 5 && ta->selEnd() == 5,
                  "T3 CJK select 文 replaces with 2 spaces");
            ta->setText(kZhong + "x\ny");
            ta->setSelection(3, 5);
            CHECK(ta->handleTabKey(false) && ta->getText() == "    " + kZhong + "x\ny",
                  "T3 CJK selection crossing newline indents line0 only");
        }

        // T4 多行选区 CJK / ASCII 前导+宽字符 / U+3000 / 行内 tab
        {
            ta->setTabIndent(true);
            ta->setTabWidth(4);
            ta->setText(kZhong + "\n" + kWen);
            ta->setSelection(0, 7);
            changed = 0;
            int d0 = ta->getUndoDepthForTest();
            CHECK(ta->handleTabKey(false) && ta->getText() == "    " + kZhong + "\n    " + kWen,
                  "T4 CJK multi-line Tab");
            CHECK(ta->selStart() == 4 && ta->selEnd() == 15 && ta->cur() == 15,
                  "T4 CJK multi-line three fields mapping");
            CHECK(changed == 1 && ta->getUndoDepthForTest() == d0 + 1,
                  "T4 CJK multi-line one callback/history");
            CHECK(ta->undo() && ta->getText() == kZhong + "\n" + kWen &&
                  ta->selStart() == 0 && ta->selEnd() == 7 && ta->cur() == 7,
                  "T4 CJK multi-line undo restores text/fields");
            ta->setText("\t" + kZhong + "\n" + kZhong + kWen);
            ta->setSelection(0, 11);
            CHECK(ta->handleTabKey(false) && ta->getText() == "\t    " + kZhong + "\n    " + kZhong + kWen,
                  "T4 CJK multi-line mixed tab first line");
            ta->setText("  " + kZhong + kWen + "\nx");
            ta->setSelection(0, 10);
            CHECK(ta->handleTabKey(false) && ta->getText() == "    " + kZhong + kWen + "\n    x",
                  "T4 CJK multi-line ASCII leading spaces");
            ta->setText(kIdeoSpace + kZhong + "\nx");
            ta->setSelection(0, 8);
            CHECK(ta->handleTabKey(false) && ta->getText() == "    " + kIdeoSpace + kZhong + "\n    x",
                  "T4 fullwidth space is content not wsEnd");
            ta->setText(kZhong + "\t\nx");
            ta->setSelection(0, 6);
            CHECK(ta->handleTabKey(false) && ta->getText() == "    " + kZhong + "\t\n    x",
                  "T4 CJK line inserts at line start before inner tab");
        }

        // T5 Shift+Tab 不依赖列宽
        {
            ta->setTabIndent(true);
            ta->setTabWidth(4);
            ta->setText("    " + kZhong + kWen);
            ta->setSelection(0, 0);
            CHECK(ta->handleTabKey(true) && ta->getText() == kZhong + kWen,
                  "T5 CJK Shift+Tab removes leading spaces");
            ta->setText(kZhong + kWen);
            ta->setSel(0, 0, 0);
            changed = 0;
            int d0 = ta->getUndoDepthForTest();
            CHECK(ta->handleTabKey(true) && ta->getText() == kZhong + kWen &&
                  changed == 0 && ta->getUndoDepthForTest() == d0,
                  "T5 CJK no leading whitespace no-hunk consumes without edit");
        }

        // T8 CodeEditor 真实路径/CJK 增量/span 清空
        {
            ce->setTabIndent(true);
            ce->setTabWidth(4);
            ce->setFocused(true);
            auto tabCe = [&](const string& input, int selS, int selE, int width,
                             const string& expected, int expCur, const string& label) {
                ce->setTabIndent(true);
                ce->setTabWidth(width);
                ce->setText(input);
                ce->setSelection(selS, selE);
                const bool consumed = ce->handleTabKey(false);
                CHECK(consumed, (label + " consumes").c_str());
                CHECK(ce->getText() == expected, (label + " text").c_str());
                CHECK(ce->selStart() == expCur && ce->selEnd() == expCur && ce->cur() == expCur,
                      (label + " cursor/selection").c_str());
            };
            tabCe(kZhong, 3, 3, 4, kZhong + "  ", 5, "T8 CE CJK 中");
            tabCe(kZhong + kWen, 6, 6, 4, kZhong + kWen + "    ", 10, "T8 CE CJK 中文");
            tabCe(kZhong + "x", 3, 4, 4, kZhong + "  ", 5, "T8 CE CJK selection");
            tabCe(kZhong, 3, 3, 1, kZhong + " ", 4, "T8 CE width1 CJK");
            tabCe(kZhong, 3, 3, 16, kZhong + string(14, ' '), 17, "T8 CE width16 CJK");
            ce->setTabWidth(4);
            ce->setText(kZhong);
            ce->setSelection(3, 3);
            ce->resetPerfCountersForTest();
            int ceChanged = 0;
            ce->setOnTextChanged([&](shared_ptr<Control>, string) { ++ceChanged; });
            CHECK(ce->handleTabKey(false) && ce->getText() == kZhong + "  " && ce->cur() == 5,
                  "T8 CE CJK Tab text");
            auto perf = ce->getPerfCountersForTest();
            CHECK(perf.layoutRebuildCount == 0 && perf.textCopyCount == 0,
                  "T8 CE CJK Tab incremental counters");
            CHECK(ceChanged == 1 && perf.textChangedEventCount == 1,
                  "T8 CE CJK Tab one text-changed");
            CHECK(ce->undo() && ce->getText() == kZhong, "T8 CE CJK Tab undo");
            CHECK(ce->redo() && ce->getText() == kZhong + "  ", "T8 CE CJK Tab redo");
            // span 清空
            ce->setText(kZhong + "x");
            CHECK(ce->loadStyleDefs(R"({"version":1,"styles":{"k":{"foreground":"#00FF00"}}})") == 1,
                  "T8 CE CJK style defs load");
            CodeEditorStyleInput sp; sp.start = 0; sp.end = 3; sp.styleName = "k"; sp.foreground = SColor(0, 255, 0, 255);
            CHECK(ce->setStyleSpans(std::vector<CodeEditorStyleInput>{ sp }) == 1 &&
                  ce->getStyleSpanCountForTest() == 1, "T8 CE CJK span pre-Tab");
            ce->setSelection(3, 3);
            CHECK(ce->handleTabKey(false) && ce->getText() == kZhong + "  x" &&
                  ce->getStyleSpanCountForTest() == 0, "T8 CE CJK Tab clears spans");
            // 直接 handleEvent 与 Bench 根路径
            ce->setTabWidth(4);
            ce->setText(kZhong);
            ce->setSelection(3, 3);
            CHECK(ce->handleEvent(keyEv(KeyCode::Tab)) == true && ce->getText() == kZhong + "  ",
                  "T8 CE CJK direct handleEvent Tab");
            ce->setText(kZhong);
            ce->setSelection(3, 3);
            ce->setFocusable(true);
            GET_FOCUSMANAGER->focusControl(ce.get());
            ce->setFocused(true);
            CHECK(BENCH->handleEvent(keyEv(KeyCode::Tab)) == true && ce->getText() == kZhong + "  ",
                  "T8 CE CJK Bench root Tab");
        }

        // T9 word-wrap + CJK Tab 重建
        {
            ta->setFocused(true);
            ta->setTabIndent(true);
            ta->setTabWidth(4);
            ta->setWordWrap(true);
            ta->setText(kZhong + kWen);
            ta->setSelection(6, 6);
            int lr = ta->getLineRebuildCountForTest();
            CHECK(ta->handleTabKey(false) && ta->getText() == kZhong + kWen + "    " &&
                  ta->cur() == 10 && ta->getLineRebuildCountForTest() > lr,
                  "T9 CJK word-wrap Tab rebuilds lines");
            ta->setWordWrap(false);
        }

        // T10 中文 Tab 为独立撤销步，不与前后键入合并；undo/redo 三字段精确
        {
            ta->setFocused(true);
            ta->setTabIndent(true);
            ta->setTabWidth(4);
            ta->setText("");
            ta->setSelection(0, 0);
            CHECK(ta->handleEvent(textEv(kZhong)) && ta->getText() == kZhong && ta->cur() == 3,
                  "T10 typing CJK before Tab");
            CHECK(ta->handleTabKey(false) && ta->getText() == kZhong + "  " &&
                  ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
                  "T10 CJK Tab between typing");
            CHECK(ta->handleEvent(textEv("b")) && ta->getText() == kZhong + "  b" && ta->cur() == 6,
                  "T10 typing after CJK Tab");
            CHECK(ta->undo() && ta->getText() == kZhong + "  " &&
                  ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
                  "T10 undo typing after CJK Tab restores fields");
            CHECK(ta->undo() && ta->getText() == kZhong && ta->cur() == 3,
                  "T10 undo CJK Tab as own step");
            CHECK(ta->redo() && ta->getText() == kZhong + "  " &&
                  ta->selStart() == 5 && ta->selEnd() == 5 && ta->cur() == 5,
                  "T10 redo CJK Tab restores fields");
            CHECK(ta->redo() && ta->getText() == kZhong + "  b" && ta->cur() == 6,
                  "T10 redo typing after CJK Tab");
        }
        ta->setTabWidth(4);
        ta->setTabIndent(true);
        ce->setTabWidth(4);
        ce->setTabIndent(true);
    }

    // ---- Bench focus traversal boundary when tab-indent=false ----
    {
        ta->setTabIndent(false);
        ta->setText("ab");
        ta->setSelection(2, 2);
        GET_FOCUSMANAGER->focusControl(ta.get());
        ta->setFocused(true);
        CHECK(GET_FOCUSMANAGER->getCurrentFocused() == ta.get(), "Bench focus ta before traversal");
        BENCH->handleEvent(keyEv(KeyCode::Tab));
        CHECK(GET_FOCUSMANAGER->getCurrentFocused() != ta.get() && ta->getText() == "ab",
              "TextArea tab-indent=false leaves Tab to focus traversal");
        ce->setTabIndent(false);
        ce->setText("cd");
        ce->setFocusable(true);
        GET_FOCUSMANAGER->focusControl(ce.get());
        ce->setFocused(true);
        BENCH->handleEvent(keyEv(KeyCode::Tab));
        CHECK(GET_FOCUSMANAGER->getCurrentFocused() != ce.get() && ce->getText() == "cd",
              "CodeEditor explicit tab-indent=false leaves Tab to focus traversal");
        ce->setTabIndent(true);
        ta->setTabIndent(true);
    }

    // ---- Theme T14 negative / supported forms ----
    {
        auto fresh = make_shared<TestTextArea>();
        BENCH->addControl(fresh);
        fresh->create();
        fresh->setFocused(true);
        UIControlHandle freshH = reinterpret_cast<UIControlHandle>(static_cast<Control*>(fresh.get()));
        int bv = -1, iv = -1;
        CHECK(UICornerstone_ApplyTheme(g_uiInstance,
              R"({"styles":[{"selector":"text-area","declarations":{"tab-indent":1,"tab-width":2.5}}]})") == 1,
              "ApplyTheme bare numeric boolean / non-integer width");
        CHECK(UICornerstone_GetBool(g_uiInstance, freshH, "tab-indent", &bv) == 1 && bv == 0 &&
              UICornerstone_GetInt(g_uiInstance, freshH, "tab-width", &iv) == 1 && iv == 4,
              "bare numeric 1 not bool; 2.5 rejected keeps default");
        CHECK(UICornerstone_ApplyTheme(g_uiInstance,
              R"({"styles":[{"selector":"text-area","declarations":{"tab-indent":"0","tab-width":"abc"}}]})") == 1,
              "ApplyTheme string 0 / invalid width abc");
        CHECK(UICornerstone_GetBool(g_uiInstance, freshH, "tab-indent", &bv) == 1 && bv == 0 &&
              UICornerstone_GetInt(g_uiInstance, freshH, "tab-width", &iv) == 1 && iv == 4,
              "string 0 accepted; non-numeric width rejected keeps default");
        CHECK(UICornerstone_ApplyTheme(g_uiInstance,
              R"({"styles":[{"selector":"text-area","declarations":{"tab-indent":"true","tab-width":8}}]})") == 1,
              "ApplyTheme string true / width 8");
        CHECK(UICornerstone_GetBool(g_uiInstance, freshH, "tab-indent", &bv) == 1 && bv == 1 &&
              UICornerstone_GetInt(g_uiInstance, freshH, "tab-width", &iv) == 1 && iv == 8,
              "string true and valid integer width applied");
        CHECK(UICornerstone_ApplyTheme(g_uiInstance,
              R"({"styles":[{"selector":"text-area","declarations":{"tab-indent":"false","tab-width":17}}]})") == 1,
              "ApplyTheme string false / out-of-range width 17");
        CHECK(UICornerstone_GetBool(g_uiInstance, freshH, "tab-indent", &bv) == 1 && bv == 0 &&
              UICornerstone_GetInt(g_uiInstance, freshH, "tab-width", &iv) == 1 && iv == 8,
              "string false applied; out-of-range 17 rejected keeps 8");
    }

    // ---- T3/T4/T5 边界：含换行选区/末尾空行/混合前导/端点==wsEnd/三位置映射/Shift+Tab 规范化 ----
    {
        ta->setFocused(true);
        GET_FOCUSMANAGER->focusControl(ta.get());
        ta->setTabIndent(true);
        ta->setTabWidth(4);
        ta->setText("ab\ncd");
        ta->setSelection(0, 3);
        CHECK(ta->handleTabKey(false) && ta->getText() == "    ab\ncd",
              "T3 selection [0,3) with newline indents line0 only");
        CHECK(ta->undo() && ta->getText() == "ab\ncd" && ta->selStart() == 0 && ta->selEnd() == 3,
              "T3 selection with newline undo restores raw selection");
        ta->setText("ab\n");
        ta->setSelection(0, 3);
        CHECK(ta->handleTabKey(false) && ta->getText() == "    ab\n",
              "T3 ab\n [0,3) trailing empty line not indented");
        ta->setText("ab\n");
        ta->setSelection(1, 3);
        CHECK(ta->handleTabKey(false) && ta->getText() == "    ab\n",
              "T3 ab\n [1,3) only line0 indented");
        ta->setText("a\nb");
        ta->setSelection(1, 2);
        CHECK(ta->handleTabKey(false) && ta->getText() == "    a\nb" &&
              ta->selStart() == 5 && ta->selEnd() == 6 && ta->cur() == 6,
              "T3 newline-only selection maps three fields [5,6)/cursor6");
        ta->setText("ab\n");
        ta->setSelection(3, 3);
        CHECK(ta->handleTabKey(false) && ta->getText() == "ab\n    " && ta->cur() == 7,
              "T3 cursor in trailing empty line inserts spaces at end");
        ta->setText(" \t x\ny");
        ta->setSelection(0, 6);
        CHECK(ta->handleTabKey(false) && ta->getText() == " \t    x\n    y",
              "T4 mixed leading space+tab+space inserts 3 spaces at wsEnd");
        ta->setText("  a\n  b");
        ta->setSelection(2, 6);
        CHECK(ta->handleTabKey(false) && ta->getText() == "    a\n    b" &&
              ta->selStart() == 4 && ta->selEnd() == 10 && ta->cur() == 10,
              "T4 selectionLow==wsEnd excludes inserted spaces; selectionHigh==wsEnd includes");
        ta->setText(" \t code");
        ta->setSelection(0, 0);
        CHECK(ta->handleTabKey(true) && ta->getText() == "\t code",
              "T5 mixed leading space+tab removes only one leading space");
        ta->setText("    \xE4\xBD\xA0");
        ta->setSelection(5, 6);
        CHECK(ta->handleTabKey(true) && ta->getText() == "\xE4\xBD\xA0" &&
              ta->selStart() == 3 && ta->selEnd() == 3 && ta->cur() == 3,
              "T5 4-space + UTF-8 codepoint Shift+Tab normalizes internal offsets to end");
        ta->setText("\t   ");
        ta->setSelection(0, 0);
        CHECK(ta->handleTabKey(true) && ta->getText() == "   ",
              "T5 leading tab Shift+Tab removes one tab");
    }

    // ---- T10 合并组边界：Shift+Tab 无 hunk 消费并断开合并组 ----
    {
        ta->setText("");
        ta->setSelection(0, 0);
        ta->handleEvent(textEv("a"));
        CHECK(ta->getText() == "a" && ta->getUndoDepthForTest() == 1, "T10 typing before no-hunk Shift+Tab");
        CHECK(ta->handleTabKey(true), "T10 Shift+Tab no hunk consumed");
        ta->handleEvent(textEv("b"));
        CHECK(ta->getText() == "ab" && ta->getUndoDepthForTest() == 2,
              "T10 Shift+Tab no hunk breaks undo merge group");
    }

    // ---- T8 CodeEditor Tab 清空 span 并触发一次 text-changed ----
    {
        ce->setTabIndent(true);
        ce->setTabWidth(4);
        ce->setFocused(true);
        GET_FOCUSMANAGER->focusControl(ce.get());
        ce->setText("abc");
        CHECK(ce->loadStyleDefs(R"({"version":1,"styles":{"k":{"foreground":"#00FF00"}}})") == 1,
              "T8 CodeEditor load style defs before Tab");
        CodeEditorStyleInput sp; sp.start = 0; sp.end = 1; sp.styleName = "k"; sp.foreground = SColor(0, 255, 0, 255);
        CHECK(ce->setStyleSpans(std::vector<CodeEditorStyleInput>{ sp }) == 1 &&
              ce->getStyleSpanCountForTest() == 1, "T8 CodeEditor span pre-Tab");
        ce->setSelection(1, 1);
        ce->resetPerfCountersForTest();
        int tabCb = 0;
        ce->setOnTextChanged([&](shared_ptr<Control>, string) { ++tabCb; });
        CHECK(ce->handleTabKey(false) && ce->getText() == "a   bc" &&
              ce->getStyleSpanCountForTest() == 0 && tabCb == 1 &&
              ce->getPerfCountersForTest().textChangedEventCount == 1,
              "T8 CodeEditor Tab clears spans and fires single text-changed");
        CHECK(ce->undo() && ce->getText() == "abc" && ce->getStyleSpanCountForTest() == 0,
              "T8 CodeEditor Tab undo clears spans too");
        ce->setText("xyz");
        CodeEditorStyleInput sp2; sp2.start = 0; sp2.end = 1; sp2.styleName = "k"; sp2.foreground = SColor(0, 255, 0, 255);
        CHECK(ce->setStyleSpans(std::vector<CodeEditorStyleInput>{ sp2 }) == 1 &&
              ce->getStyleSpanCountForTest() == 1, "T8 CodeEditor span before callback re-submit");
        ce->setSelection(1, 1);
        int reSubCb = 0;
        ce->setOnTextChanged([&](shared_ptr<Control>, string) {
            ++reSubCb;
            CodeEditorStyleInput rsp; rsp.start = 0; rsp.end = 1; rsp.styleName = "k"; rsp.foreground = SColor(0, 0, 255, 255);
            ce->setStyleSpans(std::vector<CodeEditorStyleInput>{ rsp });
        });
        CHECK(ce->handleTabKey(false) && ce->getText() == "x   yz" && reSubCb == 1 &&
              ce->getStyleSpanCountForTest() == 1,
              "T8 CodeEditor Tab callback re-submits span without recursion");
    }

    // ---- T9 TextArea word-wrap 行重建计数与 Tab 组合 ----
    {
        ta->setFocused(true);
        GET_FOCUSMANAGER->focusControl(ta.get());
        ta->setTabIndent(true);
        ta->setTabWidth(4);
        ta->setWordWrap(true);
        ta->setText("a\nb\nc");
        ta->setSelection(0, 5);
        const int linesBefore = ta->getLineRebuildCountForTest();
        CHECK(ta->handleTabKey(false) && ta->getText() == "    a\n    b\n    c" &&
              ta->getLineRebuildCountForTest() > linesBefore,
              "T9 TextArea word-wrap Tab rebuilds lines correctly");
        ta->setWordWrap(false);
    }

    // ---- T14 主题变体/响应式保持显式；布局显式非法值不占位由 C ABI 测试覆盖 ----
    {
        const char* themeV = R"({"styles":[{"selector":"text-area","declarations":{"tab-indent":"0","tab-width":8}}],"variants":{"dark":{"styles":[{"selector":"text-area","declarations":{"tab-indent":"1","tab-width":9}}]}}})";
        CHECK(UICornerstone_ApplyTheme(g_uiInstance, themeV) == 1, "T14 ApplyTheme variant theme");
        CHECK(UICornerstone_SetThemeVariant(g_uiInstance, "dark") == 1, "T14 SetThemeVariant dark");
        CHECK(UICornerstone_RefreshResponsiveTheme(g_uiInstance, 1200.0f, 800.0f) == 1,
              "T14 RefreshResponsiveTheme");
        int bv = -1, iv = -1;
        UIControlHandle taH = reinterpret_cast<UIControlHandle>(static_cast<Control*>(ta.get()));
        CHECK(UICornerstone_GetBool(g_uiInstance, taH, "tab-indent", &bv) == 1 && bv == 0 &&
              UICornerstone_GetInt(g_uiInstance, taH, "tab-width", &iv) == 1 && iv == 2,
              "T14 explicit tab-indent/tab-width survive variant/refresh");
        UIControlHandle ceH = reinterpret_cast<UIControlHandle>(static_cast<Control*>(ce.get()));
        CHECK(UICornerstone_GetInt(g_uiInstance, ceH, "tab-width", &iv) == 1 && iv == 5,
              "T14 explicit CodeEditor tab-width survives variant/refresh");
        CHECK(UICornerstone_SetThemeVariant(g_uiInstance, "default") == 1, "T14 reset variant");
    }

    // ---- T12 性能/计数：20k 行多行 Tab/Shift+Tab（Release 目标 ≤100ms，条件验收记录） ----
    {
        using Clock = std::chrono::steady_clock;
        auto ms = [](Clock::time_point a, Clock::time_point b) {
            return std::chrono::duration<double, std::milli>(b - a).count();
        };
        // 预热一次短文本 Tab（懒加载字体/度量缓存），避免把首次字体初始化计入 20k 测量
        ce->setText("a");
        ce->setSelection(1, 1);
        ce->handleTabKey(false);
        const CodeEditorSample::Sample sample = CodeEditorSample::Generate(2 * 1024 * 1024, 20000, 8192);
        ce->setFocused(true);
        GET_FOCUSMANAGER->focusControl(ce.get());
        ce->setText(sample.text);
        ce->setTabWidth(4);
        ce->setTabIndent(true);
        ce->setSelection(0, (int)sample.text.size());
        ce->resetPerfCountersForTest();
        auto t0 = Clock::now();
        const bool tabOk = ce->handleTabKey(false);
        auto t1 = Clock::now();
        const int tabHunks = ce->getLastUndoHunkCountForTest();
        auto tabPerf = ce->getPerfCountersForTest();
        CHECK(tabOk && tabHunks == sample.lineCount, "T12 20k multi-line Tab hunk count == line count");
        CHECK(tabPerf.layoutRebuildCount == 0 && tabPerf.textCopyCount == 0,
              "T12 20k multi-line Tab no layout rebuild/text copy");
        printf("PERF 20k-lines multi-line Tab: %.2f ms (hunks=%d lines=%d)\n",
               ms(t0, t1), tabHunks, sample.lineCount);

        ce->setSelection(0, (int)ce->getText().size());
        ce->resetPerfCountersForTest();
        t0 = Clock::now();
        const bool shiftOk = ce->handleTabKey(true);
        t1 = Clock::now();
        const int shiftHunks = ce->getLastUndoHunkCountForTest();
        auto shiftPerf = ce->getPerfCountersForTest();
        CHECK(shiftOk && shiftHunks == sample.lineCount && ce->getText() == sample.text,
              "T12 20k multi-line Shift+Tab restores original text and hunk count");
        CHECK(shiftPerf.layoutRebuildCount == 0 && shiftPerf.textCopyCount == 0,
              "T12 20k multi-line Shift+Tab no layout rebuild/text copy");
        printf("PERF 20k-lines multi-line Shift+Tab: %.2f ms (hunks=%d lines=%d)\n",
               ms(t0, t1), shiftHunks, sample.lineCount);

        ce->resetPerfCountersForTest();
        t0 = Clock::now();
        const bool undoOk = ce->undo();
        t1 = Clock::now();
        printf("PERF 20k-lines multi-line undo: %.2f ms (ok=%d)\n", ms(t0, t1), undoOk ? 1 : 0);
        CHECK(undoOk && ce->getText().size() > sample.text.size(), "T12 20k multi-line undo restores indented text");
    }
    // ---- T12b CR20261227001 宽字符单行测量（10,000 个中=20,000 列，补 4 空格；不设硬门禁） ----
    {
        using Clock = std::chrono::steady_clock;
        auto ms = [](Clock::time_point a, Clock::time_point b) {
            return std::chrono::duration<double, std::milli>(b - a).count();
        };
        string big;
        big.reserve(kZhong.size() * 10000);
        for (int i = 0; i < 10000; ++i) big += kZhong;
        ce->setTabIndent(true);
        ce->setTabWidth(4);
        ce->setFocused(true);
        ce->setText(big);
        ce->setSelection((int)big.size(), (int)big.size());
        ce->resetPerfCountersForTest();
        auto t0 = Clock::now();
        const bool ok = ce->handleTabKey(false);
        auto t1 = Clock::now();
        CHECK(ok && ce->getText() == big + "    " && ce->cur() == (int)big.size() + 4,
              "T12b 10k CJK single-line Tab appends 4 spaces");
        printf("PERF 10k CJK single-line Tab: %.2f ms\n", ms(t0, t1));
        ce->undo();
        ce->setTabWidth(4);
        ce->setTabIndent(true);
    }
    printf("==== CR20261226002 pass=%d fail=%d ====\n", g_pass, g_fail);
}
} // namespace

class TabIndentApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_text_tab_indent");
        BENCH->setOnInitial([](shared_ptr<Bench>) { runTests(); });
        return true;
    }
    void onUpdate() override { BENCH->eventLoopEntry(); BENCH->update(); }
    void onQuit() override {}
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(40.0f/255.0f, 40.0f/255.0f, 40.0f/255.0f, 1.0f));
        GET_RENDERDEVICE->clear();
        BENCH->draw();
    }
};

int main(int argc, char* argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    return TestRunMain<TabIndentApp>(argc, argv);
}
