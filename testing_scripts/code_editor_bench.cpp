// CR20261224001：CodeEditor 性能基准（Release 参考；输出 Temp/CR20261224001_CodeEditor_Perf.md）
#define NOMINMAX
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <numeric>
#include <string>
#include <vector>

#include "Bench.h"
#include "CodeEditor.h"
#include "TextArea.h"
#include "UICornerstoneAPI.h"
#include "TestInstance.h"
#include "code_editor_sample.h"

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#endif

using namespace std;

namespace {

using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

struct Stats {
    double median = 0.0;
    double p95 = 0.0;
    double minV = 0.0;
    double maxV = 0.0;
    double avg = 0.0;
};

Stats summarize(vector<double> values) {
    Stats s;
    if (values.empty()) return s;
    sort(values.begin(), values.end());
    s.minV = values.front();
    s.maxV = values.back();
    s.median = values[values.size() / 2];
    const size_t p95Index = std::min(values.size() - 1, static_cast<size_t>(values.size() * 95 / 100));
    s.p95 = values[p95Index];
    double sum = 0.0;
    for (double v : values) sum += v;
    s.avg = sum / static_cast<double>(values.size());
    return s;
}

double workingSetMiB() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    }
#endif
    return 0.0;
}

class BenchEditor : public CodeEditor {
public:
    using CodeEditor::CodeEditor;
    void setCursorForTest(int pos) { m_cursorPosition = pos; clearSelection(); }
};

class BaselineTextArea : public TextArea {
public:
    using TextArea::TextArea;
    void benchRebuildFull() { rebuildLines(); }
    void benchSetRawText(const std::string& text) { m_text = text; }
};

shared_ptr<BenchEditor> g_editor;
bool g_done = false;
int g_frame = 0;

void sendText(const char* text) {
    auto ev = make_shared<Event>(EventType::TextInput);
    strncpy_s(ev->textInput.text, sizeof(ev->textInput.text), text, _TRUNCATE);
    g_editor->handleEvent(ev);
}

void sendBackspace() {
    auto ev = make_shared<Event>(EventType::KeyDown);
    ev->keyEvent.keycode = KeyCode::Backspace;
    g_editor->handleEvent(ev);
}

void drawFlush(Control* ctl) {
    ctl->draw();
    if (auto* rd = BENCH->getRenderDevice()) rd->flush();
}

int byteOffsetOfLine(const string& text, int targetLine) {
    int line = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (line == targetLine) return static_cast<int>(i);
        if (text[i] == '\n') ++line;
    }
    return static_cast<int>(text.size());
}

string buildStyleJson(int styleCount, size_t targetBytes) {
    string styles = "{";
    for (int i = 0; i < styleCount; ++i) {
        if (i) styles += ',';
        styles += "\"s" + to_string(i) + "\":{\"foreground\":\"#569CD6\"}";
    }
    styles += "}";
    const string prefix = R"({"version":1,"name":")";
    const string middle = R"(","styles":)";
    const size_t overhead = prefix.size() + middle.size() + styles.size() + 1;
    string json = prefix;
    if (targetBytes > overhead) json.append(targetBytes - overhead, 'n');
    json += middle;
    json += styles;
    json += "}";
    return json;
}

void writeReport(const string& markdown) {
    const string path = "Temp/CR20261224001_CodeEditor_Perf.md";
    ofstream out(path, ios::binary);
    if (out) {
        out << markdown;
        printf("[bench] report written: %s\n", path.c_str());
    } else {
        printf("[bench] cannot write %s; printing report:\n%s\n", path.c_str(), markdown.c_str());
    }
}

void runBenchmark() {
    auto* rd = BENCH->getRenderDevice();
    if (!rd) return;

    const auto sample = CodeEditorSample::Generate(2 * 1024 * 1024, 20000, 8192);
    printf("[bench] sample bytes=%zu lines=%d longLine=%d bytes\n",
           sample.text.size(), sample.lineCount, sample.longLineBytes);

    g_editor->setText("");
    g_editor->setLineHeight(22);
    g_editor->setFocused(true);
    g_editor->update();
    drawFlush(g_editor.get());
    drawFlush(g_editor.get());

    // 基准自身测试数据（放到内存基线前分配，避免计入编辑器工作集增量）
    vector<CodeEditorStyleInput> orderedSpans;
    orderedSpans.reserve(50000);
    const auto rawSpans = CodeEditorSample::GenerateOrderedSpans(sample.text.size(), 50000);
    for (const auto& s : rawSpans) {
        CodeEditorStyleInput in;
        in.start = s.first; in.end = s.second; in.styleName = nullptr;
        in.foreground = SColor(0xCE, 0x91, 0x78, 255);
        orderedSpans.push_back(in);
    }
    vector<CodeEditorStyleInput> unorderedSpans;
    unorderedSpans.reserve(rawSpans.size());
    for (size_t i = 0; i < rawSpans.size(); ++i) {
        const auto& s = rawSpans[(i * 7919) % rawSpans.size()];
        CodeEditorStyleInput in;
        in.start = s.first; in.end = s.second; in.styleName = nullptr;
        in.foreground = SColor(0x56, 0x9C, 0xD6, 255);
        unorderedSpans.push_back(in);
    }
    const string styleJson = buildStyleJson(1024, 1024 * 1024 - 64);

    // 内存基线（字体/渲染后端已预热，空编辑器）
    printf("[bench] stage: setText/memory\n"); fflush(stdout);
    const double memBaseline = workingSetMiB();

    // 内存增量（主样本 + 50000 有序 span + 1024 样式定义）
    g_editor->setText(sample.text);
    g_editor->setStyleSpans(orderedSpans.data(), static_cast<int>(orderedSpans.size()));
    g_editor->loadStyleDefs(styleJson);
    g_editor->setCursorForTest(0);
    drawFlush(g_editor.get());
    const double memLoaded = workingSetMiB();
    const double memDelta = std::max(0.0, memLoaded - memBaseline);
    g_editor->resetPerfCountersForTest();

    // 主样本 setText
    vector<double> setTextTimes;
    CodeEditorPerfCounters setTextCounters;
    for (int i = 0; i < 10; ++i) {
        g_editor->resetPerfCountersForTest();
        auto t0 = Clock::now();
        g_editor->setText(sample.text);
        setTextTimes.push_back(msSince(t0));
        setTextCounters = g_editor->getPerfCountersForTest();
    }
    const Stats setTextStats = summarize(setTextTimes);

    printf("[bench] stage: style spans\n"); fflush(stdout);
    // SetStyleSpans 有序 50000
    vector<double> orderedSpanTimes;
    CodeEditorPerfCounters orderedSpanCounters;
    for (int i = 0; i < 10; ++i) {
        g_editor->resetPerfCountersForTest();
        auto t0 = Clock::now();
        g_editor->setStyleSpans(orderedSpans.data(), static_cast<int>(orderedSpans.size()));
        orderedSpanTimes.push_back(msSince(t0));
        orderedSpanCounters = g_editor->getPerfCountersForTest();
    }
    const Stats orderedSpanStats = summarize(orderedSpanTimes);

    // SetStyleSpans 乱序/重叠最坏（3 次）
    vector<double> unorderedSpanTimes;
    CodeEditorPerfCounters unorderedSpanCounters;
    for (int i = 0; i < 3; ++i) {
        g_editor->resetPerfCountersForTest();
        auto t0 = Clock::now();
        g_editor->setStyleSpans(unorderedSpans.data(), static_cast<int>(unorderedSpans.size()));
        unorderedSpanTimes.push_back(msSince(t0));
        unorderedSpanCounters = g_editor->getPerfCountersForTest();
    }
    const Stats unorderedSpanStats = summarize(unorderedSpanTimes);
    // 恢复有序 spans 用于绘制基准
    g_editor->setStyleSpans(orderedSpans.data(), static_cast<int>(orderedSpans.size()));

    printf("[bench] stage: load defs\n"); fflush(stdout);
    // LoadStyleDefs（近 1MiB / 1024 样式）
    vector<double> loadDefsTimes;
    CodeEditorPerfCounters loadDefsCounters;
    for (int i = 0; i < 5; ++i) {
        g_editor->resetPerfCountersForTest();
        auto t0 = Clock::now();
        const int ok = g_editor->loadStyleDefs(styleJson);
        loadDefsTimes.push_back(msSince(t0));
        loadDefsCounters = g_editor->getPerfCountersForTest();
        if (!ok) { printf("[bench] WARN LoadStyleDefs 1MiB failed\n"); break; }
    }
    const Stats loadDefsStats = summarize(loadDefsTimes);

    printf("[bench] stage: edit\n"); fflush(stdout);
    // 单行输入/删除（主样本中部）
    const int midLine = 12000;
    const int midLinePos = byteOffsetOfLine(sample.text, midLine) + 5;
    g_editor->setText(sample.text);
    g_editor->setStyleSpans(orderedSpans.data(), static_cast<int>(orderedSpans.size()));
    g_editor->setCursorForTest(midLinePos);
    g_editor->setIntProperty(PropertyNames::kScrollY, midLine * 22);
    drawFlush(g_editor.get());
    for (int i = 0; i < 10; ++i) { sendText("x"); sendBackspace(); }
    vector<double> insertTimes, deleteTimes;
    CodeEditorPerfCounters insertCounters, deleteCounters;
    for (int i = 0; i < 50; ++i) {
        g_editor->resetPerfCountersForTest();
        auto t0 = Clock::now();
        sendText("x");
        insertTimes.push_back(msSince(t0));
        insertCounters = g_editor->getPerfCountersForTest();
        g_editor->resetPerfCountersForTest();
        t0 = Clock::now();
        sendBackspace();
        deleteTimes.push_back(msSince(t0));
        deleteCounters = g_editor->getPerfCountersForTest();
    }
    const Stats insertStats = summarize(insertTimes);
    const Stats deleteStats = summarize(deleteTimes);

    printf("[bench] stage: draw scenarios\n"); fflush(stdout);
    // 绘制/滚动/长行/缩放：分别记录 cache off/on
    struct DrawScenario {
        bool cache = false;
        Stats draw;
        Stats scroll;
        Stats longLine;
        Stats zoom15;
        Stats zoom2;
        CodeEditorPerfCounters drawCounters;
        CodeEditorPerfCounters scrollCounters;
        CodeEditorPerfCounters longCounters;
    };
    DrawScenario scenarios[2];
    for (int mode = 0; mode < 2; ++mode) {
        DrawScenario& sc = scenarios[mode];
        sc.cache = (mode == 1);
        g_editor->setBackendTextCacheEnabledForTest(sc.cache);
        g_editor->setScaleX(1.0f);
        g_editor->setScaleY(1.0f);
        g_editor->setText(sample.text);
        const int spanSetOk = g_editor->setStyleSpans(orderedSpans.data(), static_cast<int>(orderedSpans.size()));
        (void)spanSetOk;
        g_editor->setCursorForTest(0);
        g_editor->setIntProperty(PropertyNames::kScrollY, 0);
        g_editor->setIntProperty(PropertyNames::kScrollX, 0);
        g_editor->update();
        for (int i = 0; i < 5; ++i) drawFlush(g_editor.get());

        // 主样本单帧绘制（顶部可视 50 行左右）
        vector<double> times;
        g_editor->resetPerfCountersForTest();
        for (int i = 0; i < 60; ++i) {
            auto t0 = Clock::now();
            drawFlush(g_editor.get());
            times.push_back(msSince(t0));
        }
        sc.draw = summarize(times);
        sc.drawCounters = g_editor->getPerfCountersForTest();

        // 连续滚动 100 步
        g_editor->setIntProperty(PropertyNames::kScrollY, 0);
        drawFlush(g_editor.get());
        times.clear();
        g_editor->resetPerfCountersForTest();
        int maxScrollY = 0;
        if (auto* ce = dynamic_cast<CodeEditor*>(g_editor.get())) {
            (void)ce;
        }
        for (int i = 0; i < 100; ++i) {
            const int target = i * g_editor->getLineHeight();
            g_editor->setIntProperty(PropertyNames::kScrollY, target);
            auto t0 = Clock::now();
            drawFlush(g_editor.get());
            times.push_back(msSince(t0));
        }
        (void)maxScrollY;
        sc.scroll = summarize(times);
        sc.scrollCounters = g_editor->getPerfCountersForTest();

        // 8KB 长行横向滚动（可见段）
        const int longLine = sample.longLineIndex;
        g_editor->setIntProperty(PropertyNames::kScrollY, longLine * g_editor->getLineHeight());
        g_editor->setIntProperty(PropertyNames::kScrollX, 0);
        drawFlush(g_editor.get());
        drawFlush(g_editor.get());
        times.clear();
        g_editor->resetPerfCountersForTest();
        for (int i = 0; i < 60; ++i) {
            g_editor->setIntProperty(PropertyNames::kScrollX, i * 24);
            auto t0 = Clock::now();
            drawFlush(g_editor.get());
            times.push_back(msSince(t0));
        }
        sc.longLine = summarize(times);
        sc.longCounters = g_editor->getPerfCountersForTest();

        // 缩放 1.5x / 2x 绘制（主样本可见区）
        g_editor->setIntProperty(PropertyNames::kScrollX, 0);
        g_editor->setIntProperty(PropertyNames::kScrollY, 0);
        for (auto scalePair : {std::make_pair(1.5f, &sc.zoom15), std::make_pair(2.0f, &sc.zoom2)}) {
            g_editor->setScaleX(scalePair.first);
            g_editor->setScaleY(scalePair.first);
            g_editor->update();
            for (int i = 0; i < 3; ++i) drawFlush(g_editor.get());
            times.clear();
            for (int i = 0; i < 30; ++i) {
                auto t0 = Clock::now();
                drawFlush(g_editor.get());
                times.push_back(msSince(t0));
            }
            *scalePair.second = summarize(times);
        }
        g_editor->setScaleX(1.0f);
        g_editor->setScaleY(1.0f);
    }
    g_editor->setBackendTextCacheEnabledForTest(false);

    printf("[bench] stage: baseline TextArea\n"); fflush(stdout);
    // 基线对照：现有 TextArea 同主样本（word-wrap=false）
    // 注：TextArea::setText 的 updateHScrollBar 会对全部 2 万行逐行 measureText（SDL3 下极慢），
    // 基线计时采用其全量行布局重建 rebuildLines()（全量行分割/行起点数组）与可见区绘制；记录重建次数。
    double baselineSetTextMs = 0.0;
    int baselineRebuilds = 0;
    double baselineDrawMs = 0.0;
    {
        auto ta = make_shared<BaselineTextArea>(nullptr, SRect(40, 40, 1100, 720));
        ta->setLineHeight(22);
        ta->setWordWrap(false);
        BENCH->addControl(ta);
        ta->create();
        ta->setVisible(true);
        ta->benchSetRawText(sample.text);
        const int before = ta->getLineRebuildCountForTest();
        auto t0 = Clock::now();
        ta->benchRebuildFull();
        baselineSetTextMs = msSince(t0);
        baselineRebuilds = ta->getLineRebuildCountForTest() - before;
        drawFlush(ta.get());
        vector<double> times;
        for (int i = 0; i < 30; ++i) {
            auto dt0 = Clock::now();
            drawFlush(ta.get());
            times.push_back(msSince(dt0));
        }
        baselineDrawMs = summarize(times).median;
        ta->setVisible(false);
    }

    // ── 报告 ──
    auto fmt = [](double v) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%.3f", v);
        return string(buf);
    };
    string md;
    md += "# CR20261224001 CodeEditor 性能基准报告（Temp）\n\n";
    md += "- 生成方式：`testing_scripts/code_editor_bench.cpp`（Release，输出到 `Temp/CR20261224001_CodeEditor_Perf.md`，不入库）\n";
    md += string("- 构建配置：") +
#ifdef NDEBUG
          "Release"
#else
          "Debug（仅功能/计数，性能目标以 Release 为准）"
#endif
          + "\n";
#ifdef _WIN32
    {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        MEMORYSTATUSEX ms{};
        ms.dwLength = sizeof(ms);
        GlobalMemoryStatusEx(&ms);
        char envBuf[512] = {0};
        GetEnvironmentVariableA("PROCESSOR_IDENTIFIER", envBuf, sizeof(envBuf));
        md += string("- 环境：CPU=`") + (envBuf[0] ? envBuf : "unknown") + "`；逻辑核数=" +
              to_string(si.dwNumberOfProcessors) + "；内存=" +
              to_string(static_cast<double>(ms.ullTotalPhys) / (1024.0 * 1024.0 * 1024.0)).substr(0, 5) +
              " GiB；编译器=`_MSC_VER=" + to_string(_MSC_VER) + "`；OS=Windows\n";
    }
#endif
    md += "- 样本：2MiB / 20000 行 / 单行 8KB / 50,000 有序 span（确定性 xorshift64 生成器）\n";
    md += string("- 主样本文本字节=") + to_string(sample.text.size()) + "；行数=" +
          to_string(sample.lineCount) + "；长行索引=" + to_string(sample.longLineIndex) +
          "；长行字节=" + to_string(sample.longLineBytes) + "\n";
    md += "- 内存基线（空编辑器预热后工作集）=" + fmt(memBaseline) + " MiB；装载样本+50k span+1024 样式定义后=" +
          fmt(memLoaded) + " MiB；增量=" + fmt(memDelta) + " MiB（目标 ≤12MiB；基准自身测试数据已在基线前分配不计入）\n";
    md += "- 结构估算：文本 2.00 MiB；行索引≈0.17 MiB（20000 行×(len+width+valid)+块）；span≈1.53 MiB（50k×32B）；样式定义≈0.05 MiB（1024×名称/颜色）；合计≈3.8 MiB（不含文本字符串容量与分配器开销）\n";
    md += "\n| 场景 | median(ms) | p95(ms) | min(ms) | max(ms) | avg(ms) | 计数/断言 | 目标(Release 参考) |\n";
    md += "|---|---:|---:|---:|---:|---:|---|---|\n";
    auto row = [&](const string& name, const Stats& st, const string& cnt, const string& target) {
        md += "| " + name + " | " + fmt(st.median) + " | " + fmt(st.p95) + " | " + fmt(st.minV) + " | " +
              fmt(st.maxV) + " | " + fmt(st.avg) + " | " + cnt + " | " + target + " |\n";
    };
    row("主样本 setText（2MiB/20k 行）", setTextStats,
        "layoutRebuild=" + to_string(setTextCounters.layoutRebuildCount) +
        ", touchedLines=" + to_string(setTextCounters.lineIndexTouchedLines) +
        ", measuredWidth=" + to_string(setTextCounters.measuredLineWidthCount) +
        ", textCopy=" + to_string(setTextCounters.textCopyCount),
        "≤50ms");
    row("单行输入（主样本中部）", insertStats,
        "layoutRebuild=" + to_string(insertCounters.layoutRebuildCount) +
        ", touched=" + to_string(insertCounters.lineIndexTouchedLines) +
        ", changed=" + to_string(insertCounters.textChangedEventCount) +
        ", textCopy=" + to_string(insertCounters.textCopyCount),
        "≤5ms");
    row("单行删除（退格，主样本中部）", deleteStats,
        "layoutRebuild=" + to_string(deleteCounters.layoutRebuildCount) +
        ", touched=" + to_string(deleteCounters.lineIndexTouchedLines) +
        ", changed=" + to_string(deleteCounters.textChangedEventCount) +
        ", textCopy=" + to_string(deleteCounters.textCopyCount),
        "≤5ms");
    row("SetStyleSpans 50000 有序 span", orderedSpanStats,
        "normalize=" + to_string(orderedSpanCounters.styleNormalizeCount) +
        ", sort=" + to_string(orderedSpanCounters.styleSortCount) +
        ", stored=" + to_string(orderedSpanCounters.styleSpanStored) +
        ", layoutRebuild=" + to_string(orderedSpanCounters.layoutRebuildCount),
        "≤16.7ms");
    row("SetStyleSpans 50000 乱序/重叠最坏", unorderedSpanStats,
        "normalize=" + to_string(unorderedSpanCounters.styleNormalizeCount) +
        ", sort=" + to_string(unorderedSpanCounters.styleSortCount) +
        ", stored=" + to_string(unorderedSpanCounters.styleSpanStored),
        "≤50ms（单列）");
    row("LoadStyleDefs 近 1MiB/1024 样式", loadDefsStats,
        "defLoad=" + to_string(loadDefsCounters.styleDefLoadCount),
        "≤50ms");
    for (int mode = 0; mode < 2; ++mode) {
        const DrawScenario& sc = scenarios[mode];
        const string suffix = sc.cache ? "（后端文本对象缓存开）" : "（后端文本对象缓存关）";
        row("单帧绘制" + suffix, sc.draw,
            "visibleLines=" + to_string(sc.drawCounters.visibleLineDrawCount / 60) + "/帧, visited=" +
            to_string(sc.drawCounters.visibleStyleSpanVisited / 60) + "/帧, creates=" +
            to_string(sc.drawCounters.backendTextCreateCount) + ", cacheEntries=" +
            to_string(sc.drawCounters.backendTextCacheEntries),
            "≤16.7ms");
        row("连续滚动 100 步" + suffix, sc.scroll,
            "layoutRebuild=" + to_string(sc.scrollCounters.layoutRebuildCount) +
            ", measuredWidth=" + to_string(sc.scrollCounters.measuredLineWidthCount),
            "avg≤16.7ms, p95≤33.3ms");
        row("8KB 长行横向滚动 60 步" + suffix, sc.longLine,
            "measuredWidth=" + to_string(sc.longCounters.measuredLineWidthCount),
            "≤16.7ms");
        row("缩放 1.5x 绘制" + suffix, sc.zoom15, "—", "≤16.7ms");
        row("缩放 2x 绘制" + suffix, sc.zoom2, "—", "≤33.3ms");
    }
    row("基线对照：TextArea 同主样本全量 rebuildLines()", Stats{baselineSetTextMs, baselineSetTextMs, baselineSetTextMs, baselineSetTextMs, baselineSetTextMs},
        "lineRebuilds=" + to_string(baselineRebuilds) + "（未含其 updateHScrollBar 逐行全量测量）", "仅记录对照");
    row("基线对照：TextArea 可见区绘制 median", Stats{baselineDrawMs, baselineDrawMs, baselineDrawMs, baselineDrawMs, baselineDrawMs},
        "—", "仅记录对照");
    md += "\n注：测量为 CPU 提交+flush 时间（参考机 Release；不含 Present/合成器等待）；循环计数在 60 帧/100 步上累计，表格列出累计值（绘制帧计数按 /60 折算单帧）。\n";
    md += "默认策略：`CodeEditor` 后端文本对象缓存默认**开启**（按 M4 基准：关闭时单帧绘制 p95 / 连续滚动 avg 存在超目标抖动，开启时均达标；C++ 测试开关 `setBackendTextCacheEnabledForTest(bool)` 可强制开/关验证两路径与确定性清理）。\n";
    writeReport(md);
    printf("[bench] done: setText=%.3fms orderedSpans=%.3fms draw(off)=%.3fms draw(on)=%.3fms memDelta=%.2fMiB\n",
           setTextStats.median, orderedSpanStats.median, scenarios[0].draw.median, scenarios[1].draw.median, memDelta);
    fflush(stdout);
}

class BenchApp : public AppCallbacks {
public:
    bool onInit() override {
        setvbuf(stdout, nullptr, _IONBF, 0);
        MAINWIN->setTitle("code_editor_bench");
        g_editor = make_shared<BenchEditor>(nullptr, SRect(40.0f, 40.0f, 1100.0f, 720.0f), 1.0f, 1.0f);
        BENCH->addControl(g_editor);
        g_editor->create();
        g_editor->setVisible(true);
        g_editor->setFocused(true);
        return true;
    }
    void onUpdate() override {
        BENCH->eventLoopEntry();
        BENCH->update();
        ++g_frame;
    }
    void onRender() override {
        GET_RENDERDEVICE->setDrawColor(SColor(20, 22, 28));
        GET_RENDERDEVICE->clear();
        if (!g_done) {
            g_done = true;
            runBenchmark();
            UIEvent ev;
            memset(&ev, 0, sizeof(ev));
            ev.type = UI_EVENT_WINDOW_CLOSE;
            UICornerstone_PushUIEvent(g_uiInstance, &ev);
        }
        BENCH->draw();
    }
    void onQuit() override {}
};

} // namespace

int main(int argc, char* argv[]) {
    return TestRunMain<BenchApp>(argc, argv);
}
