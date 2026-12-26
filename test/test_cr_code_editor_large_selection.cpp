// CR20261225001：CodeEditor 大文本程序化选区/光标/Ctrl+A/继承属性入口快速路径与回归专项测试
#define NOMINMAX
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Bench.h"
#include "CodeEditor.h"
#include "ComboBox.h"
#include "EditBox.h"
#include "InlineEditBox.h"
#include "NumericUpDown.h"
#include "PropertyNames.h"
#include "ScrollBar.h"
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
double g_limitMs = 500.0;

constexpr int kSampleBytes = 161097;
constexpr int kSampleLines = 2524;
constexpr int kLongLineBytes = 240;
const char* kStyleDefs = R"JSON({"version":1,"name":"cr25001","styles":{"keyword":{"foreground":"#DCE5F2"}}})JSON";

class TestCodeEditor : public CodeEditor {
public:
    using CodeEditor::CodeEditor;
    shared_ptr<ScrollBar> hScrollBarForTest() const { return m_hScrollBar; }
    shared_ptr<ScrollBar> vScrollBarForTest() const { return m_vScrollBar; }
};

shared_ptr<TestCodeEditor> g_ce;
UIControlHandle g_ceH = nullptr;
UIControlHandle g_editH = nullptr;
UIControlHandle g_textAreaH = nullptr;
UIControlHandle g_comboH = nullptr;
UIControlHandle g_nudH = nullptr;
shared_ptr<InlineEditBox> g_inline;

struct PerfRecord {
    string name;
    vector<double> ms;
    double cold = 0.0;
    double median = 0.0;
    double max = 0.0;
};

vector<PerfRecord> g_perf;

struct StableBaseline {
    string text;
    string selected;
    int cursor = 0;
    int sx = 0;
    int sy = 0;
    bool focused = false;
    bool readOnly = false;
    int spanCount = 0;
    int changedCount = 0;
    int64_t layoutRebuildCount = 0;
    int64_t textChangedEventCount = 0;
};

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

string buildLargeSample() {
    vector<string> lines(kSampleLines);
    string longLine;
    const string longPattern = "longline0123456789";
    while ((int)longLine.size() < kLongLineBytes) longLine += longPattern;
    longLine.resize(kLongLineBytes);
    lines[0] = longLine;

    vector<string> bases(kSampleLines);
    int baseTotal = 0;
    char buf[64];
    for (int i = 1; i < kSampleLines; ++i) {
        snprintf(buf, sizeof(buf), "L%04d value = %04d;", i, i);
        bases[i] = buf;
        baseTotal += (int)bases[i].size();
    }
    int remaining = kSampleBytes - kLongLineBytes - baseTotal - (kSampleLines - 1);
    if (remaining < 0) return string();
    const int n = kSampleLines - 1;
    const int addEach = remaining / n;
    const int extra = remaining % n;
    for (int i = 1; i < kSampleLines; ++i) {
        const int add = addEach + ((i - 1) < extra ? 1 : 0);
        bases[i].append(static_cast<size_t>(add), static_cast<char>('a' + (i % 26)));
        lines[i] = bases[i];
    }
    string result;
    result.reserve(static_cast<size_t>(kSampleBytes));
    for (int i = 0; i < kSampleLines; ++i) {
        if (i) result.push_back('\n');
        result += lines[i];
    }
    return result;
}

int lineStartOffset(const string& text, int targetLine) {
    int line = 0;
    size_t pos = 0;
    while (line < targetLine) {
        size_t nl = text.find('\n', pos);
        if (nl == string::npos) return (int)text.size();
        pos = nl + 1;
        ++line;
    }
    return (int)pos;
}

StableBaseline captureBaseline(bool includeSelection = true) {
    StableBaseline b;
    b.text = g_ce->getText();
    if (includeSelection) {
        b.selected = g_ce->getSelectedText();
        b.cursor = g_ce->getCursorPosition();
    }
    b.sx = g_ce->getScrollX();
    b.sy = g_ce->getScrollY();
    b.focused = g_ce->isFocused();
    b.readOnly = g_ce->isReadOnly();
    b.spanCount = g_ce->getStyleSpanCountForTest();
    b.changedCount = g_ceChanged;
    const auto pc = g_ce->getPerfCountersForTest();
    b.layoutRebuildCount = pc.layoutRebuildCount;
    b.textChangedEventCount = pc.textChangedEventCount;
    return b;
}

bool stableNonSelectionUnchanged(const StableBaseline& b) {
    const auto pc = g_ce->getPerfCountersForTest();
    return g_ce->getText() == b.text &&
           g_ce->getScrollX() == b.sx && g_ce->getScrollY() == b.sy &&
           g_ce->isFocused() == b.focused && g_ce->isReadOnly() == b.readOnly &&
           g_ce->getStyleSpanCountForTest() == b.spanCount &&
           g_ceChanged == b.changedCount &&
           pc.layoutRebuildCount == b.layoutRebuildCount &&
           pc.textChangedEventCount == b.textChangedEventCount;
}

bool stableFullUnchanged(const StableBaseline& b) {
    return stableNonSelectionUnchanged(b) &&
           g_ce->getCursorPosition() == b.cursor &&
           g_ce->getSelectedText() == b.selected &&
           g_ce->hasSelection() == !b.selected.empty();
}

template <typename Setup, typename Op, typename Verify>
void timedOperation(const string& name, Setup setup, Op op, Verify verify) {
    PerfRecord rec;
    rec.name = name;
    bool allOk = true;
    for (int i = 0; i < 4; ++i) {
        setup(i);
        auto t0 = chrono::steady_clock::now();
        auto ret = op();
        auto t1 = chrono::steady_clock::now();
        rec.ms.push_back(chrono::duration<double, milli>(t1 - t0).count());
        if (!verify(ret, i)) {
            allOk = false;
            printf("[VERIFY-FAIL] %s iter=%d\n", name.c_str(), i);
            fflush(stdout);
        }
    }
    rec.cold = rec.ms[0];
    vector<double> sorted = rec.ms;
    sort(sorted.begin(), sorted.end());
    rec.median = (sorted[1] + sorted[2]) * 0.5;
    rec.max = sorted.back();
    g_perf.push_back(rec);
    printf("[PERF] %s: cold=%.4f ms median=%.4f ms max=%.4f ms samples=[%.4f, %.4f, %.4f, %.4f]\n",
           name.c_str(), rec.cold, rec.median, rec.max,
           rec.ms[0], rec.ms[1], rec.ms[2], rec.ms[3]);
    fflush(stdout);
    string msg = name + " functional/state verify";
    CHECK(allOk, msg.c_str());
}

bool hScrollRangeReady() {
    auto hsb = g_ce->hScrollBarForTest();
    return hsb && hsb->getVisible() && hsb->getMaxValue() > hsb->getMinValue();
}

void setup() {
    g_ce = make_shared<TestCodeEditor>(nullptr, SRect(40.0f, 40.0f, 560.0f, 220.0f), 1.0f, 1.0f);
    BENCH->addControl(g_ce);
    g_ce->create();
    g_ce->setVisible(true);
    g_ce->setFocused(true);
    g_ceH = reinterpret_cast<UIControlHandle>(static_cast<Control*>(g_ce.get()));
    g_ce->setOnTextChangedHandler([](shared_ptr<Control>, string) { ++g_ceChanged; });
    const string sample = buildLargeSample();
    g_ce->setText(sample);

    g_editH = UICornerstone_CreateEditBox(g_uiInstance, 20.0f, 300.0f, 180.0f, 30.0f, 1.0f, 1.0f);
    g_textAreaH = UICornerstone_CreateTextArea(g_uiInstance, 220.0f, 300.0f, 180.0f, 60.0f, 1.0f, 1.0f);
    g_comboH = UICornerstone_CreateComboBox(g_uiInstance, 420.0f, 300.0f, 180.0f, 30.0f, 1.0f, 1.0f);
    g_nudH = UICornerstone_CreateNumericUpDown(g_uiInstance, 620.0f, 300.0f, 120.0f, 30.0f, 1.0f, 1.0f);
    g_inline = make_shared<InlineEditBox>(nullptr, SRect(20.0f, 380.0f, 180.0f, 30.0f), 1.0f, 1.0f);
}

void runChecks() {
#if defined(NDEBUG)
    const char* buildName = "Release";
    g_limitMs = 100.0;
#else
    const char* buildName = "Debug";
    g_limitMs = 500.0;
#endif
    const string sample = buildLargeSample();
    const int sampleLen = (int)sample.size();
    const int mid = lineStartOffset(sample, 1262) + 5;
    const string midSelected = sample.substr(static_cast<size_t>(mid), 8);

    // ── T1：样本准备/字体就绪 ──
    CHECK(sample.size() == (size_t)kSampleBytes && sampleLen == kSampleBytes,
          "T1 sample bytes == 161097");
    int newlineCount = (int)std::count(sample.begin(), sample.end(), '\n');
    CHECK(newlineCount + 1 == kSampleLines, "T1 sample lines == 2524");
    CHECK((int)sample.find('\n') == kLongLineBytes && kLongLineBytes > 200,
          "T1 long line (>200 bytes) placed on first screen");
    CHECK(g_ce->getText().size() == (size_t)kSampleBytes && g_ce->getTotalLines() == kSampleLines,
          "T1 editor text size and line count");
    CHECK(g_ce->getFont() != nullptr && g_ce->getLoadedFontPixelSizeForTest() >= 0,
          "T1 font loaded for accurate timing");
    CHECK(g_ceChanged == 0, "T1 setup setText fires no text-changed");
    printf("[PERF] sample: bytes=%d lines=%d long_line_bytes=%d font_ready=%d loaded_font_px=%d build=%s threshold_ms=%.1f\n",
           (int)sample.size(), g_ce->getTotalLines(), kLongLineBytes,
           g_ce->getFont() != nullptr ? 1 : 0, g_ce->getLoadedFontPixelSizeForTest(),
           buildName, g_limitMs);
    fflush(stdout);

    // 绘制一次让首屏长行完成测量并更新水平滚动条范围
    BENCH->draw();
    CHECK(hScrollRangeReady(), "T2 baseline horizontal scrollbar visible with range > 0");
    CHECK(g_ce->loadStyleDefs(kStyleDefs) == 1, "T2 load style defs");
    UICodeEditorStyleSpan span;
    span.start = 0; span.end = 5; span.styleName = "keyword"; span.foreground = {220, 229, 242, 255};
    CHECK(UICornerstone_CodeEditorSetStyleSpans(g_uiInstance, g_ceH, &span, 1) == 1 &&
          g_ce->getStyleSpanCountForTest() == 1, "T2 one style span committed");
    g_ce->setSelection(0, 0);
    g_ce->setFocused(true);
    g_ce->setReadOnly(false);
    auto hsb = g_ce->hScrollBarForTest();
    const int maxX = (int)std::floor(hsb->getMaxValue());
    CHECK(maxX >= 1, "T2 horizontal scroll max >= 1 pixel");
    const int targetScrollX = std::min(40, maxX);
    g_ce->setScrollX(targetScrollX);
    g_ce->setScrollY(60);
    CHECK(g_ce->getScrollX() == targetScrollX && g_ce->getScrollX() > 0 &&
          g_ce->getScrollY() > 0, "T2 nonzero scrollX/scrollY snapshot established");
    g_ce->resetPerfCountersForTest();
    const StableBaseline base = captureBaseline(false);
    CHECK(base.spanCount == 1 && base.changedCount == 0 && base.sx > 0 && base.sy > 0,
          "T2 baseline counters/span/scroll ready");

    // ── T2：C ABI / C++ setSelection 大文本 ──
    {
        struct Target { const char* label; int start; int end; int cursor; bool hasSel; string selected; };
        const Target targets[3] = {
            {"0", 0, 0, 0, false, string()},
            {"mid", mid, mid + 8, mid + 8, true, midSelected},
            {"end", sampleLen, sampleLen, sampleLen, false, string()}
        };
        for (const auto& t : targets) {
            string name = string("T2 C ABI EditBoxSetSelection ") + t.label;
            timedOperation(name,
                [](int) {},
                [&t]() -> int {
                    return UICornerstone_EditBoxSetSelection(g_uiInstance, g_ceH, t.start, t.end);
                },
                [&t, &base](int ret, int) -> bool {
                    return ret == 1 &&
                           g_ce->getCursorPosition() == t.cursor &&
                           g_ce->getSelectedText() == t.selected &&
                           g_ce->hasSelection() == t.hasSel &&
                           UICornerstone_EditBoxGetCursorPosition(g_uiInstance, g_ceH) == t.cursor &&
                           UICornerstone_EditBoxHasSelection(g_uiInstance, g_ceH) == (t.hasSel ? 1 : 0) &&
                           stableNonSelectionUnchanged(base);
                });
        }
        for (const auto& t : targets) {
            string name = string("T2 C++ setSelection ") + t.label;
            timedOperation(name,
                [](int) {},
                [&t]() -> int {
                    g_ce->setSelection(t.start, t.end);
                    return 1;
                },
                [&t, &base](int ret, int) -> bool {
                    return ret == 1 &&
                           g_ce->getCursorPosition() == t.cursor &&
                           g_ce->getSelectedText() == t.selected &&
                           g_ce->hasSelection() == t.hasSel &&
                           stableNonSelectionUnchanged(base);
                });
        }
    }

    // ── T3：C ABI SelectAll / ClearSelection ──
    {
        timedOperation("T3 C ABI EditBoxSelectAll",
            [](int) {},
            []() -> int {
                return UICornerstone_EditBoxSelectAll(g_uiInstance, g_ceH);
            },
            [&sample, &base](int ret, int) -> bool {
                return ret == 1 &&
                       g_ce->hasSelection() &&
                       g_ce->getCursorPosition() == (int)sample.size() &&
                       g_ce->getSelectedText() == sample &&
                       UICornerstone_EditBoxHasSelection(g_uiInstance, g_ceH) == 1 &&
                       UICornerstone_EditBoxGetCursorPosition(g_uiInstance, g_ceH) == (int)sample.size() &&
                       stableNonSelectionUnchanged(base);
            });
        timedOperation("T3 C ABI EditBoxClearSelection",
            [](int) { g_ce->selectAll(); },
            []() -> int {
                return UICornerstone_EditBoxClearSelection(g_uiInstance, g_ceH);
            },
            [&sample, &base](int ret, int) -> bool {
                return ret == 1 &&
                       !g_ce->hasSelection() &&
                       g_ce->getCursorPosition() == (int)sample.size() &&
                       g_ce->getSelectedText().empty() &&
                       UICornerstone_EditBoxHasSelection(g_uiInstance, g_ceH) == 0 &&
                       UICornerstone_EditBoxGetCursorPosition(g_uiInstance, g_ceH) == (int)sample.size() &&
                       stableNonSelectionUnchanged(base);
            });
    }

    // ── T4：CodeEditor::handleEvent Ctrl+A（正常与只读） ──
    {
        g_ce->setVisible(true);
        g_ce->setEnable(true);
        g_ce->setReadOnly(false);
        g_ce->setFocused(true);
        g_ce->clearSelection();
        g_ce->setSelection(mid, mid + 8);
        g_ce->setScrollX(targetScrollX);
        g_ce->setScrollY(60);
        g_ce->resetPerfCountersForTest();
        const StableBaseline t4Base = captureBaseline(true);
        CHECK(t4Base.spanCount == 1 && t4Base.sx > 0 && t4Base.sy > 0 && !t4Base.readOnly,
              "T4 baseline restored (readOnly=false, nonzero scroll, focused, span=1)");

        auto ctrlA = make_shared<Event>(EventType::KeyDown);
        ctrlA->keyEvent.keycode = KeyCode::A;
        ctrlA->keyEvent.mod = KeyMod::Ctrl;

        timedOperation("T4 handleEvent Ctrl+A editable",
            [](int) { g_ce->clearSelection(); },
            [&ctrlA]() -> int { return g_ce->handleEvent(ctrlA) ? 1 : 0; },
            [&sample, &t4Base](int ret, int) -> bool {
                return ret == 1 && g_ce->hasSelection() &&
                       g_ce->getCursorPosition() == (int)sample.size() &&
                       g_ce->getSelectedText() == sample &&
                       stableNonSelectionUnchanged(t4Base);
            });

        g_ce->setReadOnly(true);
        timedOperation("T4 handleEvent Ctrl+A read-only",
            [](int) { g_ce->clearSelection(); },
            [&ctrlA]() -> int { return g_ce->handleEvent(ctrlA) ? 1 : 0; },
            [&sample, &t4Base](int ret, int) -> bool {
                const auto pc = g_ce->getPerfCountersForTest();
                return ret == 1 && g_ce->isReadOnly() && g_ce->hasSelection() &&
                       g_ce->getCursorPosition() == (int)sample.size() &&
                       g_ce->getSelectedText() == sample &&
                       g_ce->getText() == t4Base.text &&
                       g_ce->getScrollX() == t4Base.sx && g_ce->getScrollY() == t4Base.sy &&
                       g_ce->isFocused() && g_ce->getStyleSpanCountForTest() == t4Base.spanCount &&
                       g_ceChanged == t4Base.changedCount &&
                       pc.layoutRebuildCount == t4Base.layoutRebuildCount &&
                       pc.textChangedEventCount == t4Base.textChangedEventCount;
            });

        auto input = make_shared<Event>(EventType::TextInput);
        strncpy_s(input->textInput.text, sizeof(input->textInput.text), "X", _TRUNCATE);
        const bool inputHandled = g_ce->handleEvent(input);
        CHECK(!inputHandled && g_ce->isReadOnly() &&
              g_ce->getText() == sample &&
              g_ce->getCursorPosition() == sampleLen &&
              g_ce->getSelectedText() == sample &&
              g_ce->hasSelection(),
              "T4 read-only focused TextInput rejected without edit/selection loss");

        // 显式恢复状态基线再进入 T5/T6
        g_ce->setReadOnly(false);
        g_ce->setVisible(true);
        g_ce->setEnable(true);
        g_ce->setFocused(true);
        g_ce->clearSelection();
        g_ce->setSelection(mid, mid + 8);
        g_ce->setScrollX(targetScrollX);
        g_ce->setScrollY(60);
        g_ce->resetPerfCountersForTest();
        const StableBaseline t5Base = captureBaseline(true);
        CHECK(!t5Base.readOnly && t5Base.cursor == mid + 8 && t5Base.selected == midSelected &&
              t5Base.sx > 0 && t5Base.sy > 0 && t5Base.focused && t5Base.spanCount == 1,
              "T4 post-state restored and T5 baseline rebuilt");

        // ── T5：CodeEditor 继承属性入口（运行时；非 schema 键） ──
        const AlignmentMode prev = g_ce->getAlignmentMode();
        CHECK(!g_ce->isPasswordMode() && prev != AlignmentMode::AM_CENTER &&
              g_ce->getPlaceholder().empty(), "T5 runtime inherited property initial state");

        timedOperation("T5 C++ setPasswordMode(true)",
            [](int) { g_ce->setPasswordMode(false); },
            []() -> int { g_ce->setPasswordMode(true); return 1; },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && g_ce->isPasswordMode() && stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C++ setPasswordMode(false)",
            [](int) { g_ce->setPasswordMode(true); },
            []() -> int { g_ce->setPasswordMode(false); return 1; },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && !g_ce->isPasswordMode() && stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C ABI SetBool(password-mode,1)",
            [](int) { UICornerstone_SetBool(g_uiInstance, g_ceH, "password-mode", 0); },
            []() -> int { return UICornerstone_SetBool(g_uiInstance, g_ceH, "password-mode", 1); },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && g_ce->isPasswordMode() && stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C ABI SetBool(password-mode,0)",
            [](int) { UICornerstone_SetBool(g_uiInstance, g_ceH, "password-mode", 1); },
            []() -> int { return UICornerstone_SetBool(g_uiInstance, g_ceH, "password-mode", 0); },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && !g_ce->isPasswordMode() && stableFullUnchanged(t5Base);
            });

        timedOperation("T5 C++ setAlignmentMode(AM_CENTER)",
            [prev](int) { g_ce->setAlignmentMode(prev); },
            []() -> int { g_ce->setAlignmentMode(AlignmentMode::AM_CENTER); return 1; },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && g_ce->getAlignmentMode() == AlignmentMode::AM_CENTER &&
                       stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C++ setAlignmentMode(prev)",
            [](int) { g_ce->setAlignmentMode(AlignmentMode::AM_CENTER); },
            [prev]() -> int { g_ce->setAlignmentMode(prev); return 1; },
            [&t5Base, prev](int ret, int) -> bool {
                return ret == 1 && g_ce->getAlignmentMode() == prev && stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C ABI SetEnum(align,kAlignLowerCenter)",
            [prev](int) { UICornerstone_SetEnum(g_uiInstance, g_ceH, "align", alignmentModeToString(prev)); },
            []() -> int { return UICornerstone_SetEnum(g_uiInstance, g_ceH, "align", PropertyNames::kAlignLowerCenter); },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && g_ce->getAlignmentMode() == AlignmentMode::AM_CENTER &&
                       stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C ABI SetEnum(align,prev)",
            [](int) { UICornerstone_SetEnum(g_uiInstance, g_ceH, "align", PropertyNames::kAlignLowerCenter); },
            [prev]() -> int { return UICornerstone_SetEnum(g_uiInstance, g_ceH, "align", alignmentModeToString(prev)); },
            [&t5Base, prev](int ret, int) -> bool {
                return ret == 1 && g_ce->getAlignmentMode() == prev && stableFullUnchanged(t5Base);
            });

        timedOperation("T5 C++ setPlaceholder(\"large\")",
            [](int) { g_ce->setPlaceholder(""); },
            []() -> int { g_ce->setPlaceholder("large"); return 1; },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && g_ce->getPlaceholder() == "large" && stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C++ setPlaceholder(\"\")",
            [](int) { g_ce->setPlaceholder("large"); },
            []() -> int { g_ce->setPlaceholder(""); return 1; },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && g_ce->getPlaceholder().empty() && stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C ABI SetString(placeholder,\"large\")",
            [](int) { UICornerstone_SetString(g_uiInstance, g_ceH, "placeholder", ""); },
            []() -> int { return UICornerstone_SetString(g_uiInstance, g_ceH, "placeholder", "large"); },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && g_ce->getPlaceholder() == "large" && stableFullUnchanged(t5Base);
            });
        timedOperation("T5 C ABI SetString(placeholder,\"\")",
            [](int) { UICornerstone_SetString(g_uiInstance, g_ceH, "placeholder", "large"); },
            []() -> int { return UICornerstone_SetString(g_uiInstance, g_ceH, "placeholder", ""); },
            [&t5Base](int ret, int) -> bool {
                return ret == 1 && g_ce->getPlaceholder().empty() && stableFullUnchanged(t5Base);
            });

        CHECK(!g_ce->isPasswordMode() && g_ce->getAlignmentMode() == prev &&
              g_ce->getPlaceholder().empty() && stableFullUnchanged(t5Base),
              "T5 all inherited runtime entries restored and stable baseline preserved");
    }

    // ── T6：C++ 直接调用与小型文本回归（含固定颜色/可视行像素断言，位于计时外） ──
    {
        g_ce->setReadOnly(false);
        g_ce->setVisible(true);
        g_ce->setEnable(true);
        g_ce->setFocused(true);
        g_ce->setText("hello\nworld");
        g_ce->resetPerfCountersForTest();
        g_ce->setSelection(1, 3);
        {
            const auto pc = g_ce->getPerfCountersForTest();
            CHECK(g_ce->getSelectedText() == "el" && g_ce->getCursorPosition() == 3 &&
                  g_ce->hasSelection() && g_ce->getText() == "hello\nworld" &&
                  pc.layoutRebuildCount == 0 && pc.textChangedEventCount == 0 && g_ceChanged == 0,
                  "T6 C++ setSelection small text state/counters");
        }
        g_ce->selectAll();
        {
            const auto pc = g_ce->getPerfCountersForTest();
            CHECK(g_ce->getSelectedText() == "hello\nworld" && g_ce->getCursorPosition() == 11 &&
                  g_ce->hasSelection() && pc.layoutRebuildCount == 0 &&
                  pc.textChangedEventCount == 0 && g_ceChanged == 0,
                  "T6 C++ selectAll small text state/counters");
        }
        g_ce->clearSelection();
        {
            const auto pc = g_ce->getPerfCountersForTest();
            CHECK(!g_ce->hasSelection() && g_ce->getCursorPosition() == 11 &&
                  g_ce->getText() == "hello\nworld" && pc.layoutRebuildCount == 0 &&
                  pc.textChangedEventCount == 0 && g_ceChanged == 0,
                  "T6 C++ clearSelection small text state/counters");
        }

        auto ctrlA = make_shared<Event>(EventType::KeyDown);
        ctrlA->keyEvent.keycode = KeyCode::A;
        ctrlA->keyEvent.mod = KeyMod::Ctrl;
        g_ce->clearSelection();
        const bool editableA = g_ce->handleEvent(ctrlA);
        CHECK(editableA && g_ce->hasSelection() && g_ce->getSelectedText() == "hello\nworld" &&
              g_ce->getCursorPosition() == 11, "T6 Ctrl+A editable small text");
        g_ce->setReadOnly(true);
        g_ce->clearSelection();
        const bool readOnlyA = g_ce->handleEvent(ctrlA);
        auto input = make_shared<Event>(EventType::TextInput);
        strncpy_s(input->textInput.text, sizeof(input->textInput.text), "X", _TRUNCATE);
        const bool readOnlyInput = g_ce->handleEvent(input);
        CHECK(readOnlyA && !readOnlyInput && g_ce->hasSelection() &&
              g_ce->getSelectedText() == "hello\nworld" && g_ce->getText() == "hello\nworld" &&
              g_ce->getCursorPosition() == 11 && g_ceChanged == 0,
              "T6 Ctrl+A/TextInput read-only small text");
        g_ce->setReadOnly(false);

        // 像素：固定可视行/固定颜色；先 draw/flush 再读回，与三后端字形抗锯齿无关
        g_ce->setMargin(Margin(8.0f, 4.0f, 8.0f, 4.0f));
        g_ce->setShowLineNumbers(true);
        g_ce->setCurrentLineHighlight(true);
        g_ce->setCurrentLineBackground(SColor(0x21, 0x2B, 0x3A, 0xFF));
        g_ce->setSelectionBackground(SColor(0x2A, 0x4A, 0x7A, 0xFF));
        g_ce->setText("a   b\ns   d");
        g_ce->setFocused(true);
        g_ce->setSelection(7, 10);   // line1 的三个空格
        BENCH->draw();
        const SRect dr = g_ce->getDrawRect();
        const int lh = g_ce->getLineHeight();
        const float marginLeft = 8.0f, marginTop = 4.0f;
        const float effectiveGutter = g_ce->getEffectiveGutterWidthForTest();
        const float textLeft = dr.left + marginLeft + effectiveGutter;
        const float textTop = dr.top + marginTop;
        const float hlY = textTop + (float)lh * 1.5f;
        const uint32_t hlPx = pixelAt(dr.left + dr.width - 20.0f, hlY);
        CHECK(hlPx == packColor(SColor(0x21, 0x2B, 0x3A, 0xFF)),
              "T6 current line highlight pixel fixed color/visible line");
        const SRect selRect(textLeft + 2.0f, textTop + (float)lh * 1.0f + 2.0f,
                            (float)lh * 4.0f, (float)lh - 4.0f);
        const int selPixels = countColorInRect(selRect, SColor(0x2A, 0x4A, 0x7A, 0xFF));
        CHECK(selPixels > 0, "T6 selection background pixel fixed color/visible blank chars");
    }

    // ── T7：其它 EditBox 派生控件默认路径回归 ──
    {
        auto checkDerived = [](EditBox* eb, const string& name) -> bool {
            if (!eb) return false;
            eb->setText("abcdef");
            eb->setSelection(1, 4);
            bool ok = eb->getText() == "abcdef" && eb->hasSelection() &&
                      eb->getCursorPosition() == 4 && eb->getSelectedText() == "bcd";
            eb->selectAll();
            ok = ok && eb->hasSelection() && eb->getCursorPosition() == 6 &&
                 eb->getSelectedText() == "abcdef";
            eb->clearSelection();
            ok = ok && !eb->hasSelection() && eb->getCursorPosition() == 6 &&
                 eb->getText() == "abcdef";
            return ok;
        };
        struct DerivedCase { EditBox* eb; const char* name; };
        auto* eb = dynamic_cast<EditBox*>(static_cast<Control*>(g_editH));
        auto* ta = dynamic_cast<EditBox*>(static_cast<Control*>(g_textAreaH));
        auto* cb = dynamic_cast<EditBox*>(static_cast<Control*>(g_comboH));
        auto* nud = dynamic_cast<EditBox*>(static_cast<Control*>(g_nudH));
        const DerivedCase cases[] = {
            {eb, "EditBox"}, {g_inline.get(), "InlineEditBox"}, {ta, "TextArea"},
            {cb, "ComboBox"}, {nud, "NumericUpDown"}
        };
        for (const auto& c : cases) {
            const bool ok = checkDerived(c.eb, c.name);
            string msg = string("T7 ") + c.name + " selection/selectAll/clearSelection default path";
            CHECK(ok, msg.c_str());
        }
    }

    // ── T8：计时报告与硬门禁 ──
    {
        CHECK(!g_perf.empty(), "T8 timing records collected");
        double worst = 0.0;
        for (const auto& rec : g_perf) {
            worst = std::max(worst, rec.max);
            string msg = string("T8 ") + buildName + " max <= " +
                         (g_limitMs <= 100.0 ? "100ms" : "500ms") + ": " + rec.name;
            CHECK(rec.max <= g_limitMs, msg.c_str());
        }
        printf("[PERF] summary: ops=%d worst_max=%.4f ms limit=%.1f ms build=%s\n",
               (int)g_perf.size(), worst, g_limitMs, buildName);
        fflush(stdout);
    }

    printf("== CR20261225001 large selection checks: pass=%d fail=%d ==\n", g_pass, g_fail);
}

class LargeSelectionApp : public AppCallbacks {
public:
    bool onInit() override {
        MAINWIN->setTitle("test_cr_code_editor_large_selection");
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
    void onQuit() override { g_ce.reset(); g_inline.reset(); }
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<LargeSelectionApp>(argc, argv);
}
