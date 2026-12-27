// CR20261226001：EditBox 系文本 Undo/Redo 专项测试
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "Bench.h"
#include "EditBox.h"
#include "TextArea.h"
#include "CodeEditor.h"
#include "ComboBox.h"
#include "NumericUpDown.h"
#include "InlineEditBox.h"
#include "InputBackend.h"
#include "AppCallbacks.h"
#include "TestUtils.h"
#include "TestInstance.h"
#include "PropertyNames.h"
#include "UICornerstoneAPI.h"
#include "../testing_scripts/code_editor_sample.h"

using namespace std;

struct EditBoxTestAccess {
    static size_t expectedBytes(EditBox& e) {
        size_t b = 0;
        auto add = [&](const auto& stack) {
            for (const auto& entry : stack) {
                b += EditBox::kUndoEntryMetadataBytes;
                for (const auto& h : entry.hunks)
                    b += EditBox::kUndoHunkMetadataBytes + h.removed.size() + h.inserted.size();
            }
        };
        add(e.m_undoStack);
        add(e.m_redoStack);
        return b;
    }
    static int undoEntries(EditBox& e) { return static_cast<int>(e.m_undoStack.size()); }
    static int redoEntries(EditBox& e) { return static_cast<int>(e.m_redoStack.size()); }
    static bool mergeOpen(EditBox& e) { return e.m_mergeOpen; }
    static int lastHunkCount(EditBox& e) {
        return e.m_undoStack.empty() ? 0 : static_cast<int>(e.m_undoStack.back().hunks.size());
    }
    static int lastHunkStartBefore(EditBox& e, int i) {
        return e.m_undoStack.back().hunks[static_cast<size_t>(i)].startBefore;
    }
    static int lastHunkStartAfter(EditBox& e, int i) {
        return e.m_undoStack.back().hunks[static_cast<size_t>(i)].startAfter;
    }
    static int lastHunkRemovedSize(EditBox& e, int i) {
        return static_cast<int>(e.m_undoStack.back().hunks[static_cast<size_t>(i)].removed.size());
    }
    static int lastBeforeCursor(EditBox& e) { return e.m_undoStack.back().before.cursor; }
    static int lastBeforeStart(EditBox& e) { return e.m_undoStack.back().before.selectionStart; }
    static int lastBeforeEnd(EditBox& e) { return e.m_undoStack.back().before.selectionEnd; }
};

namespace {
int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { if (cond) { ++g_pass; printf("OK   %s\n", msg); } else { ++g_fail; printf("FAIL %s\n", msg); } } while (0)

class FakeClipboardInputBackend : public InputBackend {
public:
    std::string clip;
    void startTextInput() override {}
    void stopTextInput() override {}
    bool isTextInputActive() const override { return false; }
    void setClipboardText(const std::string& text) override { clip = text; }
    std::string getClipboardText() const override { return clip; }
    bool hasScreenKeyboard() const override { return false; }
    bool pollEvent(Event&) override { return false; }
    KeyMod getModState() override { return KeyMod::None; }
};

shared_ptr<Event> keyEv(KeyCode code, KeyMod mod = KeyMod::None) {
    auto ev = make_shared<Event>(EventType::KeyDown);
    ev->keyEvent.keycode = code;
    ev->keyEvent.mod = mod;
    ev->keyEvent.scancode = 0;
    ev->keyEvent.repeat = false;
    return ev;
}
shared_ptr<Event> textEv(const string& s) {
    auto ev = make_shared<Event>(EventType::TextInput);
    memset(ev->textInput.text, 0, sizeof(ev->textInput.text));
    const size_t n = min(s.size(), sizeof(ev->textInput.text) - 1);
    memcpy(ev->textInput.text, s.data(), n);
    return ev;
}

class TestEditBox : public EditBox {
public:
    TestEditBox() : EditBox(nullptr, SRect(10, 10, 240, 32)) {}
    using EditBox::insertText;
    int selStart() const { return m_selectionStart; }
    int selEnd() const { return m_selectionEnd; }
    int cur() const { return m_cursorPosition; }
};
class TestTextArea : public TextArea {
public:
    TestTextArea() : TextArea(nullptr, SRect(10, 60, 320, 160)) {}
    int selStart() const { return m_selectionStart; }
    int selEnd() const { return m_selectionEnd; }
    int cur() const { return m_cursorPosition; }
};
class TestCodeEditor : public CodeEditor {
public:
    TestCodeEditor() : CodeEditor(nullptr, SRect(350, 60, 320, 160)) {}
    int selStart() const { return m_selectionStart; }
    int selEnd() const { return m_selectionEnd; }
    int cur() const { return m_cursorPosition; }
};


void runTests() {
    // ---- EditBox: continuous typing merge / undo / redo ----
    auto eb = make_shared<TestEditBox>();
    BENCH->addControl(eb);
    eb->create();
    eb->setFocused(true);
    int changed = 0;
    eb->setOnTextChanged([&](shared_ptr<Control>, string) { ++changed; });
    eb->setText("");
    changed = 0;
    eb->handleEvent(textEv("a"));
    eb->handleEvent(textEv("b"));
    eb->handleEvent(textEv("c"));
    CHECK(eb->getText() == "abc", "EditBox typing text");
    CHECK(eb->getUndoDepthForTest() == 1, "EditBox continuous typing merged to 1 step");
    CHECK(changed == 3, "EditBox text-changed per typing transaction");
    CHECK(eb->canUndo() && !eb->canRedo(), "EditBox canUndo/canRedo after typing");
    CHECK(eb->undo(), "EditBox undo returns true");
    CHECK(eb->getText().empty() && eb->cur() == 0 && eb->selStart() == 0 && eb->selEnd() == 0,
          "EditBox undo restores text/cursor/selection");
    CHECK(changed == 4, "EditBox undo fires one text-changed");
    CHECK(eb->canRedo(), "EditBox canRedo after undo");
    CHECK(eb->redo(), "EditBox redo returns true");
    CHECK(eb->getText() == "abc" && eb->cur() == 3, "EditBox redo restores text/cursor");
    CHECK(changed == 5, "EditBox redo fires one text-changed");

    // ---- Backspace merge + undo cursor restore ----
    eb->setText("ab");
    eb->setSelection(2, 2);
    changed = 0;
    eb->handleEvent(keyEv(KeyCode::Backspace));
    eb->handleEvent(keyEv(KeyCode::Backspace));
    CHECK(eb->getText().empty(), "EditBox consecutive backspace deletes all");
    CHECK(eb->getUndoDepthForTest() == 1, "EditBox consecutive backspace merged to 1 step");
    CHECK(eb->undo(), "EditBox backspace undo");
    CHECK(eb->getText() == "ab" && eb->cur() == 2 && eb->selStart() == 2 && eb->selEnd() == 2,
          "EditBox backspace undo restores text and pre-merge cursor/selection");
    CHECK(eb->redo(), "EditBox backspace redo");
    CHECK(eb->getText().empty() && eb->cur() == 0, "EditBox backspace redo restores end state");

    // ---- Net-zero same-text selection replacement ----
    eb->setText("abc");
    eb->setSelection(0, 1);
    changed = 0;
    eb->handleEvent(textEv("a"));
    CHECK(eb->getText() == "abc", "EditBox net-zero same-text replacement keeps text");
    CHECK(eb->selStart() == 1 && eb->selEnd() == 1 && eb->cur() == 1, "EditBox net-zero clears selection and moves cursor");
    CHECK(eb->getUndoDepthForTest() == 0 && changed == 0, "EditBox net-zero produces no history/callback");

    // ---- Readonly / enabled / hidden gates ----
    eb->setText("xyz");
    eb->handleEvent(textEv("q"));
    CHECK(eb->getText() == "xyzq", "EditBox typing before readonly");
    eb->setReadOnly(true);
    CHECK(!eb->isUndoRedoAllowed() && !eb->canUndo(), "EditBox readonly disables undo queries");
    char before[8]; strncpy(before, eb->getText().c_str(), sizeof(before));
    eb->handleEvent(textEv("r"));
    CHECK(eb->getText() == "xyzq", "EditBox readonly rejects TextInput");
    auto z = keyEv(KeyCode::Z, KeyMod::Ctrl);
    CHECK(eb->handleEvent(z) == false, "EditBox readonly Ctrl+Z not consumed");
    CHECK(!eb->undo(), "EditBox readonly undo returns false");
    eb->setReadOnly(false);
    CHECK(eb->canUndo(), "EditBox history retained after readonly restored");
    eb->handleEvent(keyEv(KeyCode::Z, KeyMod::Ctrl));
    CHECK(eb->getText() == "xyz", "EditBox Ctrl+Z after editable restored");
    eb->setEnable(false);
    CHECK(!eb->isUndoRedoAllowed(), "EditBox disabled rejects undo mode");
    eb->setEnable(true);
    eb->setVisible(false);
    CHECK(!eb->isUndoRedoAllowed(), "EditBox hidden rejects undo mode");
    eb->setVisible(true);

    // ---- setText boundary / snapshot restore ----
    eb->setText("one");
    eb->handleEvent(textEv("!"));
    CHECK(eb->getText() == "one!", "EditBox edit before snapshot");
    auto snap = eb->saveHistoryState();
    CHECK(snap != nullptr, "EditBox snapshot non-null");
    eb->setText("two");
    CHECK(eb->getText() == "two" && !eb->canUndo() && eb->getUndoDepthForTest() == 0,
          "EditBox setText clears history");
    CHECK(!eb->restoreHistoryState(snap), "EditBox snapshot fingerprint mismatch rejected");
    CHECK(eb->getText() == "two" && !eb->canUndo(), "EditBox failed restore leaves state unchanged");
    eb->setText("one!");
    CHECK(eb->restoreHistoryState(snap), "EditBox snapshot restore success");
    CHECK(eb->canUndo(), "EditBox snapshot restores undo stack");
    CHECK(eb->undo() && eb->getText() == "one", "EditBox restored history undo works");

    // ---- Ctrl+Z/Y/Shift+Z and modifiers ----
    eb->setText("");
    eb->handleEvent(textEv("m"));
    eb->handleEvent(keyEv(KeyCode::Z, KeyMod::Ctrl));
    CHECK(eb->getText().empty(), "EditBox Ctrl+Z undo");
    eb->handleEvent(keyEv(KeyCode::Y, KeyMod::Ctrl));
    CHECK(eb->getText() == "m", "EditBox Ctrl+Y redo");
    eb->handleEvent(keyEv(KeyCode::Z, KeyMod::Ctrl));
    eb->handleEvent(keyEv(KeyCode::Z, static_cast<KeyMod>(static_cast<uint16_t>(KeyMod::Ctrl) | static_cast<uint16_t>(KeyMod::Shift))));
    CHECK(eb->getText() == "m", "EditBox Ctrl+Shift+Z redo");
    eb->handleEvent(keyEv(KeyCode::Z, KeyMod::Ctrl));
    auto zy = keyEv(KeyCode::Y, static_cast<KeyMod>(static_cast<uint16_t>(KeyMod::Ctrl) | static_cast<uint16_t>(KeyMod::Shift)));
    CHECK(eb->handleEvent(zy) == false, "EditBox Ctrl+Shift+Y not consumed");
    auto zalt = keyEv(KeyCode::Z, static_cast<KeyMod>(static_cast<uint16_t>(KeyMod::Ctrl) | static_cast<uint16_t>(KeyMod::Alt)));
    CHECK(eb->handleEvent(zalt) == false, "EditBox Alt+Ctrl+Z not consumed");


    // ---- TextArea paths ----
    auto ta = make_shared<TestTextArea>();
    BENCH->addControl(ta);
    ta->create();
    ta->setFocused(true);
    int taChanged = 0;
    ta->setOnTextChangedHandler([&](shared_ptr<Control>, string) { ++taChanged; });
    ta->setText("");
    taChanged = 0;
    ta->handleEvent(textEv("a"));
    ta->handleEvent(textEv("b"));
    CHECK(ta->getText() == "ab" && ta->getUndoDepthForTest() == 1, "TextArea typing merges");
    ta->setSelection(0, 1);
    taChanged = 0;
    ta->handleEvent(keyEv(KeyCode::Return));
    CHECK(ta->getText() == "a\nb", "TextArea Return inserts at cursor without replacing selection");
    CHECK(ta->selStart() == 0 && ta->selEnd() == 1, "TextArea Return preserves selection fields");
    CHECK(taChanged == 1, "TextArea Return fires one callback");
    CHECK(ta->undo() && ta->getText() == "ab", "TextArea Return undo");
    ta->setText("ab");
    ta->setSelection(0, 1);
    taChanged = 0;
    ta->insertTextAtCursor("Z");
    CHECK(ta->getText() == "aZb", "TextArea insertTextAtCursor inserts at cursor");
    CHECK(ta->cur() == 2 && ta->selStart() == 0 && ta->selEnd() == 1, "TextArea insertTextAtCursor preserves selection fields");
    CHECK(taChanged == 1 && ta->getUndoDepthForTest() == 1, "TextArea insertTextAtCursor one history/callback");
    ta->deleteSelectedText();
    CHECK(ta->getText() == "Zb" && taChanged == 2, "TextArea deleteSelectedText one callback");

    // ---- CodeEditor incremental paths ----
    auto ce = make_shared<TestCodeEditor>();
    BENCH->addControl(ce);
    ce->create();
    ce->setFocused(true);
    // single entry over budget clears history after edit (CodeEditor 跳过整篇测量，避免大文本字体测量阻塞)
    {
        ce->setFocused(true);
        ce->setReadOnly(false);
        ce->setEnable(true);
        ce->setVisible(true);
        ce->setText("");
        ce->clearUndoHistory();
        std::string huge(EditBox::kUndoMaxBytes + 16, 'x');
        for (size_t i = 100; i + 1 < huge.size(); i += 100) huge[i] = '\n';
        ce->insertText(huge);
        CHECK(ce->getUndoDepthForTest() == 0 && ce->getUndoHistoryBytesForTest() == 0 &&
              ce->getText().size() == huge.size(),
              "single over-budget entry clears history after edit");
        ce->setText("ok");
    }
    // ---- caps / budget (CodeEditor：updateTextOffset 空覆写避免 SFML 逐次整篇字体测量) ----
    {
        ce->setText("");
        ce->clearUndoHistory();
        for (int i = 0; i < 270; ++i) ce->insertText("x");
        CHECK(ce->getUndoDepthForTest() <= EditBox::kUndoMaxSteps, "EditBox undo steps capped at kUndoMaxSteps");
        CHECK(ce->getUndoDepthForTest() == EditBox::kUndoMaxSteps, "EditBox cap keeps max steps");
        CHECK(ce->getUndoHistoryBytesForTest() <= EditBox::kUndoMaxBytes, "EditBox history budget bounded");
        CHECK(ce->getUndoHistoryBytesForTest() > 0, "EditBox history budget non-zero");
        ce->clearUndoHistory();
        CHECK(ce->getUndoDepthForTest() == 0 && ce->getUndoHistoryBytesForTest() == 0, "EditBox clearUndoHistory resets stacks/bytes");
    }
    ce->setText("abc");
    ce->resetPerfCountersForTest();
    int ceChanged = 0;
    ce->setOnTextChanged([&](shared_ptr<Control>, string) { ++ceChanged; });
    ce->handleEvent(textEv("x"));
    ce->handleEvent(textEv("y"));
    CHECK(ce->getText() == "abcxy" && ce->getUndoDepthForTest() == 1, "CodeEditor typing merges");
    auto perf = ce->getPerfCountersForTest();
    CHECK(perf.layoutRebuildCount == 0 && perf.textCopyCount == 0, "CodeEditor typing uses incremental path");
    CHECK(perf.textChangedEventCount == 2 && ceChanged == 2, "CodeEditor text-changed counter per transaction");
    CHECK(ce->undo() && ce->getText() == "abc", "CodeEditor undo");
    perf = ce->getPerfCountersForTest();
    CHECK(perf.textChangedEventCount == 3, "CodeEditor undo increments text-changed counter once");
    CHECK(perf.layoutRebuildCount == 0 && perf.textCopyCount == 0, "CodeEditor undo incremental");
    CHECK(ce->redo() && ce->getText() == "abcxy", "CodeEditor redo");
    perf = ce->getPerfCountersForTest();
    CHECK(perf.textChangedEventCount == 4, "CodeEditor redo increments text-changed counter once");

    // CodeEditor Return selected newline net-zero
    ce->setText("a\nb");
    ce->setSelection(1, 2);
    ceChanged = 0;
    auto perfBefore = ce->getPerfCountersForTest();
    ce->handleEvent(keyEv(KeyCode::Return));
    CHECK(ce->getText() == "a\nb", "CodeEditor Return over selected newline keeps text");
    CHECK(ce->selStart() == 2 && ce->selEnd() == 2 && ce->cur() == 2, "CodeEditor net-zero Return clears selection to start+1");
    CHECK(ce->getUndoDepthForTest() == 0 && ceChanged == 0, "CodeEditor net-zero Return no history/callback");
    CHECK(ce->getPerfCountersForTest().textChangedEventCount == perfBefore.textChangedEventCount, "CodeEditor net-zero no counter");

    // CodeEditor backspace merge
    ce->setText("ab");
    ce->setSelection(2, 2);
    ce->handleEvent(keyEv(KeyCode::Backspace));
    ce->handleEvent(keyEv(KeyCode::Backspace));
    CHECK(ce->getText().empty() && ce->getUndoDepthForTest() == 1, "CodeEditor consecutive backspace merges");
    CHECK(ce->undo() && ce->getText() == "ab" && ce->cur() == 2, "CodeEditor backspace undo restores cursor");
    CHECK(ce->redo() && ce->getText().empty(), "CodeEditor backspace redo");

    // CodeEditor empty insertText early return (with selection must not delete)
    ce->setText("abc");
    ce->setSelection(0, 1);
    ce->insertText("");
    CHECK(ce->getText() == "abc" && ce->hasSelection(), "CodeEditor insertText empty early returns");

    // EditBox insertText("") boundary
    eb->setText("abc");
    eb->setSelection(1, 2);
    changed = 0;
    eb->insertText("");
    CHECK(eb->getText() == "ac" && !eb->hasSelection() && eb->cur() == 1 && changed == 1,
          "EditBox insertText empty deletes selection once");
    eb->setText("abc");
    changed = 0;
    eb->insertText("");
    CHECK(eb->getText() == "abc" && changed == 0, "EditBox insertText empty no selection no-op");

    // ---- ComboBox selection path clears history, read-only editable selection allowed ----
    auto cb = make_shared<ComboBox>(nullptr, SRect(10, 240, 200, 32));
    BENCH->addControl(cb);
    cb->create();
    cb->addItem("one", "1");
    cb->addItem("two", "2");
    cb->setEditable(true);
    cb->setFocused(true);
    cb->setText("");
    cb->handleEvent(textEv("o"));
    CHECK(cb->getText() == "o" && cb->getUndoDepthForTest() == 1, "ComboBox editable typing history");
    cb->setSelectedIndex(0);
    CHECK(cb->getText() == "one" && cb->getUndoDepthForTest() == 0, "ComboBox selectItem clears history");
    cb->setEditable(true);
    cb->setSelectedIndex(1);
    CHECK(cb->getText() == "two" && cb->getUndoDepthForTest() == 0, "ComboBox setSelectedIndex clears history");
    cb->setEditable(false);
    cb->setSelectedIndex(0);
    CHECK(cb->getText() == "one", "ComboBox non-editable selection works");

    // ---- NumericUpDown readonly own flag / setValue clears history ----
    auto nud = make_shared<NumericUpDown>(nullptr, SRect(10, 290, 160, 32));
    BENCH->addControl(nud);
    nud->create();
    nud->setFocused(true);
    nud->setValue(10);
    nud->setFocused(true);
    nud->handleEvent(textEv("5"));
    CHECK(nud->getUndoDepthForTest() == 1, "NUD typing enters history");
    nud->setReadOnly(true);
    CHECK(!nud->isUndoRedoAllowed() && !nud->canUndo(), "NUD own readonly disables undo");
    nud->setReadOnly(false);
    CHECK(nud->canUndo(), "NUD history retained after readonly");
    nud->setValue(20);
    CHECK(nud->getUndoDepthForTest() == 0, "NUD setValue clears history");

    // ---- C ABI: undo/redo/snapshot/focus info ----
    {
        UIControlHandle h = reinterpret_cast<UIControlHandle>(static_cast<Control*>(eb.get()));
        eb->setFocused(true);
        eb->setText("");
        eb->handleEvent(textEv("a"));
        eb->handleEvent(textEv("b"));
        CHECK(UICornerstone_EditBoxCanUndo(g_uiInstance, h) == 1, "C ABI EditBoxCanUndo=1");
        CHECK(UICornerstone_EditBoxUndo(g_uiInstance, h) == 1 && eb->getText().empty(), "C ABI EditBoxUndo works");
        CHECK(UICornerstone_EditBoxCanRedo(g_uiInstance, h) == 1, "C ABI EditBoxCanRedo=1");
        CHECK(UICornerstone_EditBoxRedo(g_uiInstance, h) == 1 && eb->getText() == "ab", "C ABI EditBoxRedo works");
        UIEditHistoryStateHandle st = UICornerstone_EditBoxSaveHistoryState(g_uiInstance, h);
        CHECK(st != nullptr, "C ABI SaveHistoryState non-null");
        CHECK(UICornerstone_EditBoxClearUndoHistory(g_uiInstance, h) == 1 && !eb->canUndo(), "C ABI ClearUndoHistory works");
        CHECK(UICornerstone_EditBoxRestoreHistoryState(g_uiInstance, h, st) == 1 && eb->canUndo(), "C ABI RestoreHistoryState works");
        UICornerstone_EditBoxDestroyHistoryState(st);
        UICornerstone_EditBoxDestroyHistoryState(nullptr);
        CHECK(UICornerstone_EditBoxUndo(g_uiInstance, nullptr) == 0, "C ABI invalid/null handle returns 0");
        GET_FOCUSMANAGER->focusControl(eb.get());
        UIEditFocusInfo fi{};
        CHECK(UICornerstone_GetFocusedEditInfo(g_uiInstance, &fi) == 1 && fi.control == h && fi.instance == g_uiInstance && fi.editable == 1,
              "C ABI GetFocusedEditInfo focused EditBox");
        CHECK(UICornerstone_GetFocusedEditInfo(g_uiInstance, nullptr) == 0, "C ABI GetFocusedEditInfo null out returns 0");
        eb->setReadOnly(true);
        UIEditFocusInfo fiRo{};
        CHECK(UICornerstone_GetFocusedEditInfo(g_uiInstance, &fiRo) == 1 && fiRo.control == h && fiRo.editable == 0,
              "C ABI GetFocusedEditInfo readonly keeps control editable=0");
        eb->setReadOnly(false);
    }
    // ---- merge break / redo clear / setEditable clear / selection callback order ----
    {
        eb->setFocused(true);
        eb->setReadOnly(false);
        eb->setEnable(true);
        eb->setVisible(true);
        eb->setText("");
        eb->handleEvent(textEv("a"));
        eb->handleEvent(textEv("b"));
        CHECK(eb->getUndoDepthForTest() == 1, "merge baseline depth 1");
        eb->handleEvent(keyEv(KeyCode::Left));
        eb->handleEvent(textEv("b"));
        CHECK(eb->getUndoDepthForTest() == 2, "arrow breaks typing merge");
        CHECK(eb->getText() == "abb", "arrow split typing text");
        CHECK(eb->undo() && eb->getText() == "ab", "arrow split undo last step");
        CHECK(eb->undo() && eb->getText().empty(), "arrow split undo first step");

        eb->setText("");
        eb->handleEvent(textEv("a"));
        CHECK(eb->undo() && eb->canRedo(), "undo enables redo");
        eb->handleEvent(textEv("z"));
        CHECK(eb->getText() == "z" && !eb->canRedo(), "new edit clears redo stack");
        CHECK(eb->getUndoDepthForTest() == 1, "new edit after undo depth 1");

        // snapshot independence
        eb->setText("s");
        eb->handleEvent(textEv("1"));
        auto snap1 = eb->saveHistoryState();
        eb->handleEvent(keyEv(KeyCode::Left));
        eb->handleEvent(keyEv(KeyCode::Right));
        eb->handleEvent(textEv("2"));
        auto snap2 = eb->saveHistoryState();
        CHECK(snap1 && snap2 && snap1 != snap2, "multiple snapshots independent");
        eb->setText("s12");
        CHECK(eb->restoreHistoryState(snap2) && eb->undo() && eb->getText() == "s1",
              "snapshot2 restores two-step history");
        eb->setText("s1");
        CHECK(eb->restoreHistoryState(snap1) && eb->undo() && eb->getText() == "s",
              "snapshot1 restores earlier history");

    }

    // ---- ComboBox selection callback sees cleared history; setEditable bidirectional clear ----
    {
        int depthInCb = -1;
        cb->setOnSelectionChanged([&](shared_ptr<ComboBox>, int, const string&) {
            depthInCb = cb->getUndoDepthForTest();
        });
        cb->setEditable(true);
        cb->setFocused(true);
        cb->setText("");
        cb->handleEvent(textEv("o"));
        CHECK(cb->getUndoDepthForTest() == 1, "ComboBox editable typing creates history before selection");
        depthInCb = -1;
        cb->setSelectedIndex(1);
        CHECK(depthInCb == 0 && cb->getUndoDepthForTest() == 0,
              "ComboBox setSelectedIndex clears history before selection callback");
        cb->setEditable(false);
        CHECK(cb->getUndoDepthForTest() == 0, "ComboBox setEditable(false) clears history");
        cb->setEditable(true);
        cb->setText("");
        cb->handleEvent(textEv("t"));
        CHECK(cb->getUndoDepthForTest() == 1, "ComboBox typing history again");
        cb->setEditable(false);
        cb->setEditable(true);
        CHECK(cb->getUndoDepthForTest() == 0, "ComboBox setEditable true/false both clear history");
    }

    // ---- CodeEditor style spans cleared by edit / undo / redo ----
    {
        ce->setFocused(true);
        ce->setText("abc");
        CHECK(ce->loadStyleDefs(R"({"version":1,"styles":{"k":{"foreground":"#FF0000"}}})") == 1,
              "CodeEditor load style defs for span clear");
        CodeEditorStyleInput sp;
        sp.start = 0; sp.end = 1; sp.styleName = "k"; sp.foreground = SColor(255, 0, 0, 255);
        CHECK(ce->setStyleSpans(std::vector<CodeEditorStyleInput>{ sp }) == 1,
              "CodeEditor set span before edit");
        CHECK(ce->getStyleSpanCountForTest() == 1, "CodeEditor span pre-edit");
        ce->handleEvent(textEv("x"));
        CHECK(ce->getStyleSpanCountForTest() == 0, "CodeEditor edit clears spans");
        CHECK(ce->undo() && ce->getStyleSpanCountForTest() == 0, "CodeEditor undo clears spans");
        CHECK(ce->redo() && ce->getStyleSpanCountForTest() == 0, "CodeEditor redo clears spans");
    }

    // ---- T2/T3/T6/T7/T8 补充：预算闭包、净零、UTF-8、剪贴板、禁用/隐藏、断组、派生、回调重入 ----
    {
        // T6/T2 预算闭包 + 单 hunk startAfter==startBefore + 合并组首 before 保持
        eb->setFocused(true);
        eb->setReadOnly(false);
        eb->setEnable(true);
        eb->setVisible(true);
        eb->setText("");
        eb->clearUndoHistory();
        CHECK(EditBoxTestAccess::expectedBytes(*static_cast<EditBox*>(eb.get())) == 0 &&
              eb->getUndoHistoryBytesForTest() == 0, "T6 empty history budget 0");
        changed = 0;
        eb->handleEvent(textEv("a"));
        eb->handleEvent(textEv("b"));
        eb->handleEvent(textEv("c"));
        CHECK(eb->getText() == "abc" && eb->getUndoDepthForTest() == 1 &&
              EditBoxTestAccess::lastBeforeCursor(*static_cast<EditBox*>(eb.get())) == 0 &&
              EditBoxTestAccess::lastBeforeStart(*static_cast<EditBox*>(eb.get())) == 0 &&
              EditBoxTestAccess::lastBeforeEnd(*static_cast<EditBox*>(eb.get())) == 0,
              "T1/T6 merged typing keeps entry.before at group start");
        CHECK(eb->getUndoHistoryBytesForTest() ==
              EditBoxTestAccess::expectedBytes(*static_cast<EditBox*>(eb.get())),
              "T6 budget equals stack formula after merged typing");
        eb->insertText("Z");
        CHECK(eb->getUndoDepthForTest() == 2 &&
              EditBoxTestAccess::lastHunkStartAfter(*static_cast<EditBox*>(eb.get()), 0) ==
              EditBoxTestAccess::lastHunkStartBefore(*static_cast<EditBox*>(eb.get()), 0) &&
              eb->getUndoHistoryBytesForTest() ==
              EditBoxTestAccess::expectedBytes(*static_cast<EditBox*>(eb.get())),
              "T6 single hunk startAfter==startBefore and budget closure after insertText");
        eb->undo();
        CHECK(eb->getUndoHistoryBytesForTest() ==
              EditBoxTestAccess::expectedBytes(*static_cast<EditBox*>(eb.get())),
              "T6 budget closes after undo moves entry to redo");
        eb->handleEvent(textEv("q"));
        CHECK(eb->getRedoDepthForTest() == 0 && eb->getText() == "abcq" &&
              eb->getUndoHistoryBytesForTest() ==
              EditBoxTestAccess::expectedBytes(*static_cast<EditBox*>(eb.get())),
              "T6 new edit clears redo and budget closes");

        // T2 多码点 TextInput 单步 / UTF-8 多字节删除 / Cut-Paste / 读只读剪贴板不变
        eb->setText("");
        changed = 0;
        eb->handleEvent(textEv("ab"));
        CHECK(eb->getText() == "ab" && eb->getUndoDepthForTest() == 1 && changed == 1,
              "T2 multi-codepoint TextInput is single step");
        eb->handleEvent(textEv("c"));
        CHECK(eb->getText() == "abc" && eb->getUndoDepthForTest() == 2,
              "T2 multi-codepoint TextInput does not merge with following typing");
        eb->setText(std::string("\xE4\xBD\xA0") + "a");
        eb->setSelection(0, 3);
        changed = 0;
        eb->deleteSelectedText();
        CHECK(eb->getText() == "a" && changed == 1 && eb->getUndoDepthForTest() == 1,
              "T2 delete selection removes full UTF-8 codepoint as one step");
        eb->insertText("\xE4\xBD\xA0");
        CHECK(eb->getText() == "\xE4\xBD\xA0" "a" && eb->getUndoDepthForTest() == 2,
              "T2 insert UTF-8 text pushes one step");
        {
            FakeClipboardInputBackend fakeIb;
            InputBackend* origIb = eb->getInputBackend();
            eb->setInputBackend(&fakeIb);
            eb->setReadOnly(false);
            eb->setEnable(true);
            eb->setVisible(true);
            fakeIb.setClipboardText("PASTE");
            eb->setText("ab");
            eb->setSelection(0, 1);
            changed = 0;
            eb->paste();
            CHECK(eb->getText() == "PASTEb" && changed == 1 && eb->getUndoDepthForTest() == 1,
                  "T2 paste multi-char replaces selection as single step");
            eb->setSelection(0, 5);
            fakeIb.setClipboardText("");
            eb->cut();
            CHECK(eb->getText() == "b" && fakeIb.getClipboardText() == "PASTE" && eb->getUndoDepthForTest() == 2,
                  "T2 cut removes selection, writes clipboard, one step");
            eb->setReadOnly(true);
            eb->setSelection(0, 1);
            fakeIb.setClipboardText("KEEP");
            changed = 0;
            eb->cut();
            CHECK(eb->getText() == "b" && fakeIb.getClipboardText() == "KEEP" && changed == 0,
                  "T3 readonly cut keeps text/clipboard/callback");
            eb->setReadOnly(false);
            eb->setInputBackend(origIb);
        }

        // T2/T4 净零同文本选区覆盖（保留 redo、无历史/回调、断合并组）
        eb->setText("abc");
        eb->handleEvent(textEv("x"));
        CHECK(eb->undo() && eb->getText() == "abc" && eb->getRedoDepthForTest() == 1,
              "T2 prepare redo for net-zero check");
        eb->setSelection(0, 2);
        changed = 0;
        eb->handleEvent(textEv("ab"));
        CHECK(eb->getText() == "abc" && eb->selStart() == 2 && eb->selEnd() == 2 && eb->cur() == 2 &&
              changed == 0 && eb->getUndoDepthForTest() == 0 && eb->getRedoDepthForTest() == 1,
              "T2 same-text selection replacement converges without history/callback preserving redo");
        ta->setFocused(true);
        ta->setReadOnly(false);
        ta->setEnable(true);
        ta->setVisible(true);
        ta->setText("ab");
        ta->setSelection(0, 2);
        int taChanged2 = 0;
        ta->setOnTextChangedHandler([&](shared_ptr<Control>, string) { ++taChanged2; });
        ta->handleEvent(textEv("ab"));
        CHECK(ta->getText() == "ab" && ta->cur() == 2 && taChanged2 == 0 && ta->getUndoDepthForTest() == 0,
              "T4 TextArea same-text selection replacement is net-zero");
        // TextArea insertText("") boundary
        ta->setText("abc");
        ta->setSelection(1, 2);
        taChanged2 = 0;
        ta->insertText("");
        CHECK(ta->getText() == "ac" && taChanged2 == 1 && ta->getUndoDepthForTest() == 1,
              "T4 TextArea insertText empty deletes selection once");
        ta->setText("abc");
        taChanged2 = 0;
        ta->insertText("");
        CHECK(ta->getText() == "abc" && taChanged2 == 0 && ta->getUndoDepthForTest() == 0,
              "T4 TextArea insertText empty no selection no-op");

        // T2/T6 多 hunk startAfter 前缀和（TextArea 多行 Tab）
        ta->setText("a\nb\nc");
        ta->setSelection(0, 5);
        ta->setTabIndent(true);
        ta->setTabWidth(4);
        ta->handleTabKey(false);
        CHECK(EditBoxTestAccess::lastHunkCount(*static_cast<EditBox*>(ta.get())) == 3 &&
              EditBoxTestAccess::lastHunkStartBefore(*static_cast<EditBox*>(ta.get()), 0) == 0 &&
              EditBoxTestAccess::lastHunkStartAfter(*static_cast<EditBox*>(ta.get()), 0) == 0 &&
              EditBoxTestAccess::lastHunkStartBefore(*static_cast<EditBox*>(ta.get()), 1) == 2 &&
              EditBoxTestAccess::lastHunkStartAfter(*static_cast<EditBox*>(ta.get()), 1) == 6 &&
              EditBoxTestAccess::lastHunkStartBefore(*static_cast<EditBox*>(ta.get()), 2) == 4 &&
              EditBoxTestAccess::lastHunkStartAfter(*static_cast<EditBox*>(ta.get()), 2) == 12,
              "T2 multi-hunk startAfter prefix sum offsets");

        // T3 禁用/隐藏真实编辑拒绝 + setEnable/setVisible/setReadOnly 同值不断组/变化断组
        eb->setReadOnly(false);
        eb->setEnable(true);
        eb->setVisible(true);
        eb->setText("");
        eb->setFocused(true);
        eb->handleEvent(textEv("a"));
        int depthPhase = eb->getUndoDepthForTest();
        eb->setEnable(true);
        eb->handleEvent(textEv("b"));
        CHECK(eb->getText() == "ab" && eb->getUndoDepthForTest() == depthPhase,
              "T8 same-value setEnable keeps merge group");
        eb->setEnable(false);
        changed = 0;
        const std::string textBeforeDis = eb->getText();
        eb->handleEvent(textEv("z"));
        eb->insertText("z");
        eb->deleteSelectedText();
        CHECK(eb->getText() == textBeforeDis && changed == 0 &&
              !eb->isUndoRedoAllowed() && !eb->undo(),
              "T3 disabled EditBox rejects edits/undo without side effects");
        eb->setEnable(true);
        eb->handleEvent(textEv("c"));
        CHECK(eb->getUndoDepthForTest() == depthPhase + 1,
              "T8 setEnable change breaks merge group");
        eb->setVisible(false);
        const std::string textBeforeHid = eb->getText();
        changed = 0;
        eb->handleEvent(textEv("z"));
        eb->insertText("z");
        CHECK(eb->getText() == textBeforeHid && changed == 0 && !eb->isUndoRedoAllowed(),
              "T3 hidden EditBox rejects edits without side effects");
        eb->setVisible(true);
        // setVisible / setReadOnly same-value no break, actual change breaks
        eb->setReadOnly(false);
        eb->setEnable(true);
        eb->setVisible(true);
        eb->setText("");
        eb->setFocused(true);
        eb->handleEvent(textEv("a"));
        eb->setVisible(true);
        eb->handleEvent(textEv("b"));
        CHECK(eb->getText() == "ab" && eb->getUndoDepthForTest() == 1,
              "T8 same-value setVisible keeps merge group");
        eb->setVisible(false);
        eb->setVisible(true);
        eb->handleEvent(textEv("c"));
        CHECK(eb->getText() == "abc" && eb->getUndoDepthForTest() == 2,
              "T8 setVisible change breaks merge group");
        eb->setReadOnly(false);
        eb->handleEvent(textEv("d"));
        CHECK(eb->getText() == "abcd" && eb->getUndoDepthForTest() == 2,
              "T8 same-value setReadOnly keeps merge group");
        eb->setReadOnly(true);
        eb->setReadOnly(false);
        eb->handleEvent(textEv("e"));
        CHECK(eb->getText() == "abcde" && eb->getUndoDepthForTest() == 3,
              "T8 setReadOnly change breaks merge group");
        // readonly EditBox Return keeps existing onEnter callback (no text change)
        int enterCalls = 0;
        eb->setOnEnter([&](shared_ptr<Control>) { ++enterCalls; });
        eb->setReadOnly(true);
        eb->handleEvent(keyEv(KeyCode::Return));
        CHECK(enterCalls == 1 && eb->getText() == "abcde",
              "T3 readonly EditBox Return still fires onEnter without text change");
        eb->setReadOnly(false);

        // T7 快照预算/mergeOpen 重置/只读 save/restore
        eb->setText("one");
        eb->handleEvent(textEv("!"));
        auto snap7 = eb->saveHistoryState();
        CHECK(snap7 != nullptr && eb->getUndoHistoryBytesForTest() ==
              EditBoxTestAccess::expectedBytes(*static_cast<EditBox*>(eb.get())),
              "T7 snapshot created with budget formula");
        eb->setText("one!");
        eb->setReadOnly(true);
        CHECK(eb->restoreHistoryState(snap7) && eb->getUndoHistoryBytesForTest() ==
              EditBoxTestAccess::expectedBytes(*static_cast<EditBox*>(eb.get())) &&
              !EditBoxTestAccess::mergeOpen(*static_cast<EditBox*>(eb.get())),
              "T7 readonly restore succeeds, budget closes, mergeOpen reset");
        CHECK(!eb->canUndo() && !eb->undo(), "T7 readonly restore keeps undo denied");
        eb->setReadOnly(false);
        changed = 0;
        CHECK(eb->handleEvent(textEv("?")) && changed == 1 && eb->getUndoDepthForTest() == 2,
              "T7 typing after restore does not merge into restored entry");
        eb->setText("two");
        const size_t bytesBeforeFail = eb->getUndoHistoryBytesForTest();
        CHECK(!eb->restoreHistoryState(snap7) && eb->getUndoHistoryBytesForTest() == bytesBeforeFail &&
              !EditBoxTestAccess::mergeOpen(*static_cast<EditBox*>(eb.get())),
              "T7 fingerprint mismatch restore leaves bytes/budget unchanged");

        // T7 缩短/删除/撤销到空的合法历史快照恢复（历史坐标可大于当前文本）
        eb->setReadOnly(false);
        eb->setEnable(true);
        eb->setVisible(true);
        eb->setFocused(true);
        eb->setText("ab");
        eb->setSelection(2, 2);
        eb->handleEvent(keyEv(KeyCode::Backspace));
        CHECK(eb->getText() == "a" && eb->getUndoDepthForTest() == 1, "T7 prepare end-delete snapshot");
        auto snapDel = eb->saveHistoryState();
        eb->setText("a");
        CHECK(snapDel && eb->restoreHistoryState(snapDel) && eb->undo() && eb->getText() == "ab",
              "T7 end-delete snapshot restores and undo works");
        eb->setText("abcd");
        eb->setSelection(0, 4);
        eb->insertText("x");
        CHECK(eb->getText() == "x", "T7 prepare shrink-replace snapshot");
        auto snapShrink = eb->saveHistoryState();
        eb->setText("x");
        CHECK(snapShrink && eb->restoreHistoryState(snapShrink) && eb->undo() && eb->getText() == "abcd",
              "T7 shrink-replace snapshot restores and undo works");
        eb->setText("ab");
        eb->setSelection(0, 2);
        eb->deleteSelectedText();
        CHECK(eb->getText().empty(), "T7 prepare delete-to-empty snapshot");
        auto snapEmpty = eb->saveHistoryState();
        eb->setText("");
        CHECK(snapEmpty && eb->restoreHistoryState(snapEmpty) && eb->undo() && eb->getText() == "ab",
              "T7 delete-to-empty snapshot restores and undo works");
        ta->setFocused(true);
        ta->setTabIndent(true);
        ta->setTabWidth(4);
        ta->setText("    a\n    b");
        ta->setSelection(0, 11);
        CHECK(ta->handleTabKey(true) && ta->getText() == "a\nb", "T7 prepare multi-line Shift+Tab shrink snapshot");
        auto snapTa = ta->saveHistoryState();
        ta->setText("a\nb");
        CHECK(snapTa && ta->restoreHistoryState(snapTa) &&
              ta->undo() && ta->getText() == "    a\n    b",
              "T7 multi-line Shift+Tab shrink snapshot restores and undo works");

        // T12 回调内重入：编辑回调内 clearUndoHistory/setText；undo/redo 回调内重入与重入 undo/redo 返回 false
        {
            auto re = make_shared<TestEditBox>();
            BENCH->addControl(re);
            re->create();
            re->setFocused(true);
            re->setText("");
            int mode = 0;
            int calls = 0;
            re->setOnTextChanged([&](shared_ptr<Control>, string) {
                ++calls;
                if (mode == 1) {
                    re->clearUndoHistory();
                } else if (mode == 2) {
                    re->setText("reset");
                } else if (mode == 3) {
                    const bool ru = re->undo();
                    const bool rr = re->redo();
                    re->setText("fromcb");
                    CHECK(!ru && !rr, "T12 callback inner undo/redo returns false");
                } else if (mode == 4) {
                    re->clearUndoHistory();
                    const bool rr = re->redo();
                    CHECK(!rr, "T12 redo callback inner redo returns false");
                }
            });
            mode = 1;
            re->handleEvent(textEv("a"));
            CHECK(re->getText() == "a" && re->getUndoDepthForTest() == 0 && !re->canUndo(),
                  "T12 edit callback clearUndoHistory result preserved");
            re->setText("");
            mode = 2;
            re->handleEvent(textEv("b"));
            CHECK(re->getText() == "reset" && re->getUndoDepthForTest() == 0,
                  "T12 edit callback setText result preserved");
            re->setText("");
            mode = 0;
            re->handleEvent(textEv("x"));
            mode = 3;
            re->undo();
            CHECK(re->getText() == "fromcb" && re->getUndoDepthForTest() == 0 &&
                  re->getRedoDepthForTest() == 0,
                  "T12 undo callback setText/clear history not overwritten by old entry");
            re->setText("");
            mode = 0;
            re->handleEvent(textEv("y"));
            re->undo();
            mode = 4;
            re->redo();
            CHECK(re->getText() == "y" && re->getUndoDepthForTest() == 0 &&
                  re->getRedoDepthForTest() == 0,
                  "T12 redo callback clearUndoHistory result preserved");
        }

        // T8 ComboBox 选项路径 / 只读模式 / restorePreviousSelection / NUD / InlineEditBox
        {
            auto cb2 = make_shared<ComboBox>(nullptr, SRect(10, 250, 200, 32));
            BENCH->addControl(cb2);
            cb2->create();
            cb2->addItem("one", "1");
            cb2->addItem("two", "2");
            int selCalls = 0;
            cb2->setOnSelectionChanged([&](shared_ptr<ComboBox>, int, const string&) { ++selCalls; });
            cb2->setSelectedIndex(0);
            cb2->setEditable(true);
            cb2->setFocused(true);
            cb2->setText("");
            cb2->handleEvent(textEv("o"));
            CHECK(cb2->getText() == "o" && cb2->getUndoDepthForTest() == 1, "T8 ComboBox editable typing history");
            cb2->setReadOnly(true);
            cb2->setSelection(0, 1);
            cb2->handleEvent(textEv("q"));
            cb2->handleEvent(keyEv(KeyCode::Backspace));
            CHECK(cb2->getText() == "o" && cb2->getUndoDepthForTest() == 1,
                  "T8 editable readonly ComboBox rejects free text edits");
            const int selBefore = selCalls;
            cb2->setSelectedIndex(1);
            CHECK(cb2->getText() == "two" && cb2->getUndoDepthForTest() == 0 && selCalls == selBefore + 1,
                  "T8 editable readonly ComboBox selection path allowed and clears history");
            cb2->setReadOnly(false);
            cb2->setEditable(false);
            cb2->setSelectedIndex(0);
            cb2->setText("");
            GET_FOCUSMANAGER->focusControl(cb2.get());
            cb2->setFocused(true);
            {
                UIEditFocusInfo fiCb{};
                CHECK(UICornerstone_GetFocusedEditInfo(g_uiInstance, &fiCb) == 1 &&
                      fiCb.control == reinterpret_cast<UIControlHandle>(static_cast<Control*>(cb2.get())) &&
                      fiCb.instance == g_uiInstance && fiCb.editable == 0,
                      "T9 GetFocusedEditInfo non-editable ComboBox editable=0");
            }
            cb2->openPopupForTest();
            int selRestore = selCalls;
            cb2->setText("xx");
            auto clickEv = make_shared<Event>(EventType::MouseDown);
            clickEv->mouseButton.x = 20.0f;
            clickEv->mouseButton.y = 260.0f;
            clickEv->mouseButton.button = MouseButton::Left;
            cb2->handleEvent(clickEv);   // open popup -> toggle closes Cancelled -> restorePreviousSelection (non-editable)
            CHECK(cb2->getText() == "one" && cb2->getUndoDepthForTest() == 0 && selCalls == selRestore,
                  "T8 non-editable restorePreviousSelection restores text/clears history/no callback");
        }
        {
            auto nud2 = make_shared<NumericUpDown>(nullptr, SRect(10, 290, 160, 32));
            BENCH->addControl(nud2);
            nud2->create();
            nud2->setFocused(true);
            nud2->setValue(10);
            int valCalls = 0;
            nud2->setOnValueChanged([&](shared_ptr<NumericUpDown>, double) { ++valCalls; });
            nud2->handleEvent(textEv("2"));
            CHECK(nud2->getUndoDepthForTest() == 1, "T8 NUD typing history");
            const int vcBefore = valCalls;
            nud2->handleEvent(keyEv(KeyCode::Return));
            CHECK(nud2->getUndoDepthForTest() == 0, "T8 NUD Return commit clears history");
            (void)vcBefore;
            nud2->setReadOnly(true);
            GET_FOCUSMANAGER->focusControl(nud2.get());
            nud2->setFocused(true);
            {
                UIEditFocusInfo fiNud{};
                CHECK(UICornerstone_GetFocusedEditInfo(g_uiInstance, &fiNud) == 1 &&
                      fiNud.control == reinterpret_cast<UIControlHandle>(static_cast<Control*>(nud2.get())) &&
                      fiNud.editable == 0,
                      "T9 GetFocusedEditInfo readonly NUD editable=0 keeps control");
            }
            nud2->setValue(7);
            nud2->stepValue(1);
            CHECK(nud2->getValue() == 8 && nud2->getUndoDepthForTest() == 0,
                  "T8 readonly NUD programmatic setValue/stepValue allowed and clears history");
            nud2->setReadOnly(false);
            {
                UIEditFocusInfo fiNud2{};
                CHECK(UICornerstone_GetFocusedEditInfo(g_uiInstance, &fiNud2) == 1 &&
                      fiNud2.control == reinterpret_cast<UIControlHandle>(static_cast<Control*>(nud2.get())) &&
                      fiNud2.editable == 1,
                      "T9 GetFocusedEditInfo editable NUD editable=1");
            }
        }
        {
            auto inl = make_shared<InlineEditBox>(nullptr, SRect(10, 330, 200, 30));
            BENCH->addControl(inl);
            inl->create();
            inl->setFocused(true);
            inl->setText("");
            int commitCalls = 0;
            inl->setCommitHandler([&](const string&) { ++commitCalls; });
            inl->setEditActive(true);
            inl->handleEvent(textEv("a"));
            inl->handleEvent(textEv("b"));
            CHECK(inl->getText() == "ab" && inl->getUndoDepthForTest() == 1,
                  "T8 InlineEditBox typing merged history");
            GET_FOCUSMANAGER->focusControl(inl.get());
            inl->setFocused(true);
            {
                UIEditFocusInfo fiInl{};
                CHECK(UICornerstone_GetFocusedEditInfo(g_uiInstance, &fiInl) == 1 &&
                      fiInl.control == reinterpret_cast<UIControlHandle>(static_cast<Control*>(inl.get())) &&
                      fiInl.editable == 1,
                      "T9 GetFocusedEditInfo InlineEditBox editable=1");
            }
            inl->setEditActive(true);
            CHECK(inl->getUndoDepthForTest() == 1, "T8 InlineEditBox setEditActive keeps history");
            CHECK(inl->commitEditOnTab() && commitCalls == 1,
                  "T8 InlineEditBox Tab commit callback preserved");
        }
    }
    // ---- T13 CodeEditor 2MB / 20k 行单字符输入 / undo / redo 性能（Release 门禁；Debug 仅功能/计数） ----
    {
        using Clock = std::chrono::steady_clock;
        auto elapsedMs = [](Clock::time_point a, Clock::time_point b) {
            return std::chrono::duration<double, std::milli>(b - a).count();
        };
        auto p95Of = [](std::vector<double> v) {
            std::sort(v.begin(), v.end());
            const int idx = std::min(static_cast<int>(v.size()) - 1,
                                     static_cast<int>(std::ceil(0.95 * static_cast<double>(v.size()))) - 1);
            return v[static_cast<size_t>(idx)];
        };
        auto medianOf = [](std::vector<double> v) {
            std::sort(v.begin(), v.end());
            const size_t n = v.size();
            return (n % 2 == 1) ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) * 0.5;
        };
        auto big = make_shared<TestCodeEditor>();
        BENCH->addControl(big);
        big->create();
        big->setFocused(true);
        // 预热字体/度量/行高
        big->setText("warm");
        big->setSelection(4, 4);
        big->handleEvent(textEv("x"));
        big->undo();
        big->redo();
        const CodeEditorSample::Sample sample = CodeEditorSample::Generate(2 * 1024 * 1024, 20000, 8192);
        big->setText(sample.text);
        const int insertPos = static_cast<int>(sample.text.size() / 2);
        big->setSelection(insertPos, insertPos);
        CHECK(big->loadStyleDefs(R"({"version":1,"styles":{"k":{"foreground":"#FF0000"}}})") == 1,
              "T13 CodeEditor 2MB loadStyleDefs");
        CodeEditorStyleInput t13Span;
        t13Span.start = 0; t13Span.end = 4; t13Span.styleName = "k"; t13Span.foreground = SColor(255, 0, 0, 255);
        CHECK(big->setStyleSpans(std::vector<CodeEditorStyleInput>{ t13Span }) == 1 &&
              big->getStyleSpanCountForTest() == 1, "T13 CodeEditor 2MB initial span");
        int bigChanged = 0;
        big->setOnTextChanged([&](shared_ptr<Control>, string) { ++bigChanged; });
        big->resetPerfCountersForTest();
        const int kSamples = 24;
        std::vector<double> editMs, undoMs, redoMs;
        editMs.reserve(kSamples); undoMs.reserve(kSamples); redoMs.reserve(kSamples);
        bool spanCleared = false;
        for (int i = 0; i < kSamples; ++i) {
            auto t0 = Clock::now();
            big->handleEvent(textEv("x"));
            auto t1 = Clock::now();
            editMs.push_back(elapsedMs(t0, t1));
            if (i == 0) spanCleared = (big->getStyleSpanCountForTest() == 0);
            t0 = Clock::now();
            const bool undoOk = big->undo();
            t1 = Clock::now();
            undoMs.push_back(elapsedMs(t0, t1));
            t0 = Clock::now();
            const bool redoOk = big->redo();
            t1 = Clock::now();
            redoMs.push_back(elapsedMs(t0, t1));
            if (!undoOk || !redoOk) { CHECK(false, "T13 CodeEditor 2MB undo/redo ok"); break; }
        }
        CHECK(spanCleared, "T13 CodeEditor 2MB first edit clears span");
        CHECK(bigChanged == kSamples * 3, "T13 CodeEditor 2MB text-changed callback each op");
        auto perf13 = big->getPerfCountersForTest();
        CHECK(perf13.layoutRebuildCount == 0 && perf13.textCopyCount == 0,
              "T13 CodeEditor 2MB no layout rebuild/text copy");
        CHECK(perf13.textChangedEventCount == kSamples * 3,
              "T13 CodeEditor 2MB textChangedEventCount per op");
        std::string expected13 = sample.text.substr(0, static_cast<size_t>(insertPos)) +
                                 string(static_cast<size_t>(kSamples), 'x') +
                                 sample.text.substr(static_cast<size_t>(insertPos));
        CHECK(big->getText() == expected13 && big->getCursorPosition() == insertPos + kSamples &&
              !big->hasSelection(), "T13 CodeEditor 2MB final text/cursor/selection");
        const double eMed = medianOf(editMs), eP95 = p95Of(editMs);
        const double uMed = medianOf(undoMs), uP95 = p95Of(undoMs);
        const double rMed = medianOf(redoMs), rP95 = p95Of(redoMs);
        const double eMax = *std::max_element(editMs.begin(), editMs.end());
        const double uMax = *std::max_element(undoMs.begin(), undoMs.end());
        const double rMax = *std::max_element(redoMs.begin(), redoMs.end());
        printf("PERF CR26001 T13 edit: cold=%.2fms median=%.2fms p95=%.2fms max=%.2fms samples=%d\n",
               editMs[0], eMed, eP95, eMax, kSamples);
        printf("PERF CR26001 T13 undo: cold=%.2fms median=%.2fms p95=%.2fms max=%.2fms samples=%d\n",
               undoMs[0], uMed, uP95, uMax, kSamples);
        printf("PERF CR26001 T13 redo: cold=%.2fms median=%.2fms p95=%.2fms max=%.2fms samples=%d\n",
               redoMs[0], rMed, rP95, rMax, kSamples);
#if defined(NDEBUG) && defined(UICORNERSTONE_PERF_REFERENCE)
        CHECK(eMed <= 5.0 && eP95 <= 16.7 && uMed <= 5.0 && uP95 <= 16.7 &&
              rMed <= 5.0 && rP95 <= 16.7,
              "T13 CodeEditor 2MB Release reference med<=5ms p95<=16.7ms");
#else
        CHECK(eMed > 0.0 && uMed > 0.0 && rMed > 0.0, "T13 CodeEditor 2MB timing recorded (non-reference/Debug)");
#endif
    }
    printf("==== CR20261226001 pass=%d fail=%d ====\n", g_pass, g_fail);
    (void)before;
}
} // namespace

class UndoRedoApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_edit_undo_redo");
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
    return TestRunMain<UndoRedoApp>(argc, argv);
}
