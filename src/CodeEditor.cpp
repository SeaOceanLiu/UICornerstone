// CR20261224001：code-editor 控件实现（样式定义/span、gutter/当前行、增量行索引、可视区绘制）
#define NOMINMAX
#include "CodeEditor.h"
#include "MainWindow.h"
#include "InputBackend.h"
#include "ResourceProvider.h"
#include "PropertyNames.h"
#include "nlohmann/json.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace {

constexpr int kCursorBlinkToggleMs = 500;
constexpr int kFrameDeltaMs = 16;
constexpr float kScrollWheelLines = 3.0f;
constexpr float kDefaultScrollBarThickness = 16.0f;
constexpr int kShortcutMinRunLength = 1;

const SColor kDefaultEditorBackground(0x17, 0x1B, 0x22, 0xFF);
const SColor kDefaultEditorText(0xDC, 0xE5, 0xF2, 0xFF);
const SColor kDefaultEditorBorder(0x3C, 0x46, 0x55, 0xFF);
const SColor kDefaultGutterBackground(0x1B, 0x1F, 0x27, 0xFF);
const SColor kDefaultGutterText(0x9A, 0xA7, 0xB8, 0xFF);
const SColor kDefaultGutterBorder(0x3C, 0x46, 0x55, 0xFF);
const SColor kDefaultCurrentLineBackground(0x21, 0x2B, 0x3A, 0xFF);
const SColor kDefaultSelectionBackground(0x2A, 0x4A, 0x7A, 0xFF);

inline int clampInt(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float clampFloat(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline int decimalDigits(int value) {
    if (value < 1) value = 1;
    int digits = 1;
    while (value >= 10) {
        value /= 10;
        ++digits;
    }
    return digits;
}

} // namespace

// ============================================================
// 构造/销毁/创建
// ============================================================

CodeEditor::CodeEditor(Control* parent, SRect rect, float xScale, float yScale)
    : TextArea(parent, rect, xScale, yScale)
{
    m_ctlType = ControlType::CodeEditor;
    {
        auto swapBarClass = [](const shared_ptr<ScrollBar>& bar) {
            if (!bar) return;
            auto classes = bar->getThemeClasses();
            bool changed = false;
            for (auto& cls : classes) {
                if (cls == ScrollBarThemeClass::kTextArea) { cls = ScrollBarThemeClass::kCodeEditor; changed = true; }
            }
            if (changed) bar->setThemeClasses(classes);
        };
        swapBarClass(m_vScrollBar);
        swapBarClass(m_hScrollBar);
    }
    m_fontName = FontName::MapleMono_NF_CN_Regular;
    m_fontSize = 16;
    m_lineHeight = kDefaultLineHeight;
    m_lineHeightCustom = false;
    m_wordWrap = false;
    m_autoScroll = false;
    m_margin = Margin(8.0f, 4.0f, 8.0f, 4.0f);
    m_tabIndent = true;
    m_tabWidth = kDefaultTabWidth;

    // 暗色默认配色（仅 normal；其余态按 StateColor 回退 normal）
    m_bgColor.setNormal(kDefaultEditorBackground);
    m_textColor.setNormal(kDefaultEditorText);
    m_borderColor.setNormal(kDefaultEditorBorder);
    m_gutterBackground = kDefaultGutterBackground;
    m_gutterTextColor = kDefaultGutterText;
    m_gutterBorderColor = kDefaultGutterBorder;
    m_currentLineBackground = kDefaultCurrentLineBackground;
    m_selectionBackground = kDefaultSelectionBackground;

    // 基类 EditBox 构造期间按旧字体名加载过字库，这里按默认等宽字体重载
    m_font.reset();
    m_loadedFontPixelSize = -1;
    m_fontLoadPending = true;
    m_fontRetryBlocked = false;
    if (GET_CONTEXT != nullptr) loadFontInternal();
    if (m_font) {
        m_fontLoadPending = false;
        m_fontRetryBlocked = false;
        m_ceMeasuredFont = getFont();
        m_ceMeasuredFontPx = m_loadedFontPixelSize;
    }

    ceRebuildLineIndexFull(false);
    m_ceEffectiveGutterWidth = kDefaultGutterMinWidth + kDefaultGutterBorderWidth;
    ceRefreshGutterMetrics(false);
}

CodeEditor::~CodeEditor() {
    ceClearBackendTextCache();
}

void CodeEditor::create(void) {
    if (m_isCreated) return;
    if (GET_CONTEXT == nullptr) return;

    ControlImpl::create();
    m_fontLoadPending = true;
    m_fontRetryBlocked = false;
    loadFontInternal();
    if (m_font) {
        m_fontLoadPending = false;
        m_fontRetryBlocked = false;
    } else if (getTextRenderer() && getResourceProvider()) {
        m_fontLoadPending = false;
        m_fontRetryBlocked = true;
    }
    m_fontScaleDirty = false;
    m_ceLayoutDirty = true;
    m_ceFontLayoutDirty = true;
    InputBackend* ib = getInputBackend();
    if (ib) ib->startTextInput();
    applyEmbeddedConfigs();   // CR20261230002：create 后回放内嵌滚动条部件
}

// ============================================================
// 行索引（分块行长度 + 块前缀）
// ============================================================

void CodeEditor::ceRecomputeBlockOffsetsFrom(int blockIndex) {
    const int count = static_cast<int>(m_ceBlocks.size());
    m_ceBlockStartLine.resize(count);
    m_ceBlockStartByte.resize(count);
    if (blockIndex < 0) blockIndex = 0;
    for (int i = blockIndex; i < count; ++i) {
        if (i == 0) {
            m_ceBlockStartLine[i] = 0;
            m_ceBlockStartByte[i] = 0;
        } else {
            const LineBlock& prev = m_ceBlocks[i - 1];
            m_ceBlockStartLine[i] = m_ceBlockStartLine[i - 1] + static_cast<int>(prev.lens.size());
            m_ceBlockStartByte[i] = m_ceBlockStartByte[i - 1] + prev.totalBytes
                                    + static_cast<int>(prev.lens.size());
        }
    }
}

int CodeEditor::ceFindBlockForLine(int line, int* localIndexOut) const {
    if (m_ceBlocks.empty()) {
        if (localIndexOut) *localIndexOut = 0;
        return 0;
    }
    const int total = m_ceLineCount;
    if (line < 0) line = 0;
    if (line >= total) line = total - 1;
    auto it = std::upper_bound(m_ceBlockStartLine.begin(), m_ceBlockStartLine.end(), line);
    int block = static_cast<int>(it - m_ceBlockStartLine.begin()) - 1;
    if (block < 0) block = 0;
    if (block >= static_cast<int>(m_ceBlocks.size())) block = static_cast<int>(m_ceBlocks.size()) - 1;
    if (localIndexOut) *localIndexOut = line - m_ceBlockStartLine[block];
    return block;
}

int CodeEditor::ceFindBlockForByte(int pos) const {
    if (m_ceBlocks.empty()) return 0;
    if (pos < 0) pos = 0;
    auto it = std::upper_bound(m_ceBlockStartByte.begin(), m_ceBlockStartByte.end(), pos);
    int block = static_cast<int>(it - m_ceBlockStartByte.begin()) - 1;
    if (block < 0) block = 0;
    if (block >= static_cast<int>(m_ceBlocks.size())) block = static_cast<int>(m_ceBlocks.size()) - 1;
    return block;
}

int CodeEditor::ceLineStart(int line) const {
    int local = 0;
    const int block = ceFindBlockForLine(line, &local);
    if (block >= static_cast<int>(m_ceBlocks.size())) return 0;
    const LineBlock& blk = m_ceBlocks[block];
    int offset = m_ceBlockStartByte[block];
    const int safeLocal = std::min(local, static_cast<int>(blk.lens.size()) - 1);
    for (int i = 0; i < safeLocal; ++i) offset += blk.lens[i] + 1;
    return offset;
}

int CodeEditor::ceLineLength(int line) const {
    int local = 0;
    const int block = ceFindBlockForLine(line, &local);
    if (block >= static_cast<int>(m_ceBlocks.size())) return 0;
    const LineBlock& blk = m_ceBlocks[block];
    if (local < 0 || local >= static_cast<int>(blk.lens.size())) return 0;
    return blk.lens[local];
}

void CodeEditor::ceLineColFromOffset(int offset, int& line, int& col) const {
    if (m_ceBlocks.empty()) {
        line = 0;
        col = 0;
        return;
    }
    const int totalBytes = m_ceBlockStartByte.back() + m_ceBlocks.back().totalBytes
                           + std::max(0, static_cast<int>(m_ceBlocks.back().lens.size()) - 1);
    if (offset < 0) offset = 0;
    if (offset > totalBytes) offset = totalBytes;
    const int block = ceFindBlockForByte(offset);
    const LineBlock& blk = m_ceBlocks[block];
    const int startLine = m_ceBlockStartLine[block];
    int cur = m_ceBlockStartByte[block];
    for (int i = 0; i < static_cast<int>(blk.lens.size()); ++i) {
        const int len = blk.lens[i];
        if (offset <= cur + len) {
            line = startLine + i;
            col = offset - cur;
            return;
        }
        cur += len + 1;
    }
    line = startLine + static_cast<int>(blk.lens.size()) - 1;
    col = blk.lens.empty() ? 0 : blk.lens.back();
}

int CodeEditor::ceOffsetFromLineCol(int line, int col) const {
    if (m_ceBlocks.empty()) return 0;
    if (line < 0) line = 0;
    if (line >= m_ceLineCount) line = m_ceLineCount - 1;
    const int len = ceLineLength(line);
    if (col < 0) col = 0;
    if (col > len) col = len;
    return ceLineStart(line) + col;
}

void CodeEditor::ceSetLineLength(int line, int newLength) {
    if (newLength < 0) newLength = 0;
    int local = 0;
    const int block = ceFindBlockForLine(line, &local);
    LineBlock& blk = m_ceBlocks[block];
    if (local < 0 || local >= static_cast<int>(blk.lens.size())) return;
    const int oldLength = blk.lens[local];
    if (blk.widthValid[local]) {
        if (blk.widths[local] >= m_ceMaxMeasuredWidth) m_ceMaxMeasuredWidthDirty = true;
    }
    blk.totalBytes += newLength - oldLength;
    blk.lens[local] = newLength;
    blk.widths[local] = 0;
    blk.widthValid[local] = 0;
    ceRecomputeBlockOffsetsFrom(block);
}

void CodeEditor::ceEraseLinesAt(int line, int count) {
    if (count <= 0 || m_ceBlocks.empty()) return;
    if (line < 0) line = 0;
    if (line >= m_ceLineCount) return;
    const int lineEnd = std::min(line + count, m_ceLineCount);
    for (int b = static_cast<int>(m_ceBlocks.size()) - 1; b >= 0; --b) {
        const int blkStart = m_ceBlockStartLine[b];
        const int blkCount = static_cast<int>(m_ceBlocks[b].lens.size());
        const int blkEnd = blkStart + blkCount;
        const int overlapStart = std::max(line, blkStart);
        const int overlapEnd = std::min(lineEnd, blkEnd);
        if (overlapStart >= overlapEnd) continue;
        const int localStart = overlapStart - blkStart;
        const int localEnd = overlapEnd - blkStart;
        LineBlock& blk = m_ceBlocks[b];
        int removeBytes = 0;
        for (int i = localStart; i < localEnd; ++i) removeBytes += blk.lens[i];
        blk.totalBytes -= removeBytes;
        blk.lens.erase(blk.lens.begin() + localStart, blk.lens.begin() + localEnd);
        blk.widths.erase(blk.widths.begin() + localStart, blk.widths.begin() + localEnd);
        blk.widthValid.erase(blk.widthValid.begin() + localStart, blk.widthValid.begin() + localEnd);
    }
    for (int b = static_cast<int>(m_ceBlocks.size()) - 1; b >= 0; --b) {
        if (m_ceBlocks[b].lens.empty() && m_ceBlocks.size() > 1) {
            m_ceBlocks.erase(m_ceBlocks.begin() + b);
        }
    }
    if (m_ceBlocks.empty()) {
        LineBlock blk;
        blk.lens.push_back(0);
        blk.widths.push_back(0);
        blk.widthValid.push_back(0);
        m_ceBlocks.push_back(std::move(blk));
    }
    m_ceLineCount -= (lineEnd - line);
    if (m_ceLineCount < 1) m_ceLineCount = 1;
    m_ceMaxMeasuredWidthDirty = true;
    ceRecomputeBlockOffsetsFrom(0);
}

void CodeEditor::ceInsertLinesAfter(int line, const std::vector<int>& newLens) {
    if (newLens.empty() || m_ceBlocks.empty()) return;
    if (line < 0) line = 0;
    if (line >= m_ceLineCount) line = m_ceLineCount - 1;
    int local = 0;
    int block = ceFindBlockForLine(line, &local);
    {
        LineBlock& blk = m_ceBlocks[block];
        const int insertPos = std::min(local + 1, static_cast<int>(blk.lens.size()));
        long long addBytes = 0;
        for (int len : newLens) addBytes += len;
        blk.lens.insert(blk.lens.begin() + insertPos, newLens.begin(), newLens.end());
        blk.widths.insert(blk.widths.begin() + insertPos, newLens.size(), 0);
        blk.widthValid.insert(blk.widthValid.begin() + insertPos, newLens.size(), 0);
        blk.totalBytes += static_cast<int>(addBytes);
    }
    m_ceLineCount += static_cast<int>(newLens.size());

    int i = block;
    while (i < static_cast<int>(m_ceBlocks.size())) {
        if (static_cast<int>(m_ceBlocks[i].lens.size()) > kLineBlockMaxLines) {
            LineBlock& left = m_ceBlocks[i];
            const int size = static_cast<int>(left.lens.size());
            const int mid = size / 2;
            LineBlock right;
            right.lens.assign(left.lens.begin() + mid, left.lens.end());
            right.widths.assign(left.widths.begin() + mid, left.widths.end());
            right.widthValid.assign(left.widthValid.begin() + mid, left.widthValid.end());
            int rightBytes = 0;
            for (int len : right.lens) rightBytes += len;
            right.totalBytes = rightBytes;
            left.totalBytes -= rightBytes;
            left.lens.erase(left.lens.begin() + mid, left.lens.end());
            left.widths.erase(left.widths.begin() + mid, left.widths.end());
            left.widthValid.erase(left.widthValid.begin() + mid, left.widthValid.end());
            m_ceBlocks.insert(m_ceBlocks.begin() + i + 1, std::move(right));
        } else {
            ++i;
        }
    }
    ceRecomputeBlockOffsetsFrom(block);
}

void CodeEditor::ceRebuildLineIndexFull(bool countTouched) {
    m_ceBlocks.clear();
    m_ceLineCount = 0;
    LineBlock current;
    auto pushLine = [&](int len) {
        if (static_cast<int>(current.lens.size()) >= kLineBlockMaxLines) {
            m_ceBlocks.push_back(std::move(current));
            current = LineBlock();
        }
        current.lens.push_back(len);
        current.widths.push_back(0);
        current.widthValid.push_back(0);
        current.totalBytes += len;
        ++m_ceLineCount;
    };
    int lineLen = 0;
    for (char ch : m_text) {
        if (ch == '\n') {
            pushLine(lineLen);
            lineLen = 0;
        } else {
            ++lineLen;
        }
    }
    pushLine(lineLen);
    if (!current.lens.empty()) m_ceBlocks.push_back(std::move(current));
    if (m_ceBlocks.empty()) {
        LineBlock blk;
        blk.lens.push_back(0);
        blk.widths.push_back(0);
        blk.widthValid.push_back(0);
        m_ceBlocks.push_back(std::move(blk));
        m_ceLineCount = 1;
    }
    ceRecomputeBlockOffsetsFrom(0);
    m_ceMaxMeasuredWidth = 0;
    m_ceMaxMeasuredWidthDirty = false;
    if (countTouched) {
        ++m_cePerf.layoutRebuildCount;
        m_cePerf.lineIndexTouchedLines += m_ceLineCount;
    }
}

void CodeEditor::ceEraseRangeFromIndex(int start, int removedLen) {
    if (removedLen <= 0) return;
    const int size = static_cast<int>(m_text.size());
    const int s = clampInt(start, 0, size);
    const int e = clampInt(start + removedLen, s, size);
    if (e <= s) return;
    int ls = 0, cs = 0, le = 0, ce = 0;
    ceLineColFromOffset(s, ls, cs);
    ceLineColFromOffset(e, le, ce);
    int touched = 0;
    if (le == ls) {
        const int oldLen = ceLineLength(ls);
        ceSetLineLength(ls, std::max(0, oldLen - (e - s)));
        touched = 1;
    } else {
        const int endLineLen = ceLineLength(le);
        const int suffix = std::max(0, endLineLen - ce);
        const int newLen = cs + suffix;
        ceEraseLinesAt(ls + 1, le - ls);
        ceSetLineLength(ls, newLen);
        touched = le - ls + 1;
    }
    m_cePerf.lineIndexTouchedLines += touched;
}

void CodeEditor::ceInsertRangeIntoIndex(int start, const std::string& inserted) {
    if (inserted.empty()) return;
    const int remainingSize = static_cast<int>(m_text.size()) - static_cast<int>(inserted.size());
    const int pos = clampInt(start, 0, std::max(0, remainingSize));
    int line = 0, col = 0;
    ceLineColFromOffset(pos, line, col);
    const int oldLen = ceLineLength(line);
    const int suffix = std::max(0, oldLen - col);

    std::vector<int> segments;
    int segLen = 0;
    for (char ch : inserted) {
        if (ch == '\n') {
            segments.push_back(segLen);
            segLen = 0;
        } else {
            ++segLen;
        }
    }
    segments.push_back(segLen);
    const int newlineCount = static_cast<int>(segments.size()) - 1;
    int touched = 0;
    if (newlineCount == 0) {
        ceSetLineLength(line, oldLen + static_cast<int>(inserted.size()));
        touched = 1;
    } else {
        std::vector<int> newLens;
        newLens.reserve(newlineCount);
        for (int i = 1; i < newlineCount; ++i) newLens.push_back(segments[i]);
        newLens.push_back(segments[newlineCount] + suffix);
        ceSetLineLength(line, col + segments[0]);
        ceInsertLinesAfter(line, newLens);
        touched = 1 + newlineCount;
    }
    m_cePerf.lineIndexTouchedLines += touched;
}

// ============================================================
// 文本变更/回调
// ============================================================

void CodeEditor::ceClearStyleSpansForTextChange() {
    m_styleSpans.clear();
    m_cePerf.styleSpanStored = 0;
    ceClearBackendTextCache();
}

void CodeEditor::ceNotifyTextChanged() {
    ++m_cePerf.textChangedEventCount;
    if (m_onTextChanged) m_onTextChanged(getThis(), m_text);
    fireCCallback(PropertyNames::kEventTextChanged, CCallbackData::String, m_text.c_str());
}

void CodeEditor::notifyTextChangedOnce() {
    ceNotifyTextChanged();
}

void CodeEditor::applyTextHunksToModel(const std::vector<TextEditHunk>& hunks, bool undo) {
    // CR20261226002 §3.2.4：多 hunk 且不跨行（Tab/Shift+Tab）走批处理：一次构建新文本、
    // 一次批量更新受影响行长/清 span/刷新 gutter，避免 20k 行 N 次 m_text.replace 的 O(N×文本) 搬移；
    // 不触发全量 line-index 重建（layoutRebuildCount 保持 0）也不调用 setText/textCopy。
    bool batchable = hunks.size() > 1;
    if (batchable) {
        for (const TextEditHunk& h : hunks) {
            if (h.inserted.find('\n') != std::string::npos ||
                h.removed.find('\n') != std::string::npos) {
                batchable = false;
                break;
            }
        }
    }
    if (batchable) {
        const size_t oldSize = m_text.size();
        size_t newSize = oldSize;
        for (const TextEditHunk& h : hunks) {
            if (undo) newSize = newSize - h.inserted.size() + h.removed.size();
            else newSize = newSize - h.removed.size() + h.inserted.size();
        }
        std::string newText;
        newText.reserve(newSize);
        int prev = 0;
        if (!undo) {
            for (const TextEditHunk& h : hunks) {
                const int s = clampInt(h.startBefore, prev, static_cast<int>(oldSize));
                newText.append(m_text, static_cast<size_t>(prev), static_cast<size_t>(s - prev));
                newText.append(h.inserted);
                prev = clampInt(s + static_cast<int>(h.removed.size()), s, static_cast<int>(oldSize));
            }
            newText.append(m_text, static_cast<size_t>(prev), oldSize - static_cast<size_t>(prev));

            // 行索引仍对应操作前文本；逆序定位（未变更前）收集每行长度增量后统一写回
            std::vector<std::pair<int, int>> changes;
            changes.reserve(hunks.size());
            for (auto it = hunks.rbegin(); it != hunks.rend(); ++it) {
                const TextEditHunk& h = *it;
                int line = 0, col = 0;
                ceLineColFromOffset(h.startBefore, line, col);
                const int delta = static_cast<int>(h.inserted.size()) - static_cast<int>(h.removed.size());
                changes.emplace_back(line, delta);
            }
            for (const auto& c : changes) {
                ceSetLineLength(c.first, std::max(0, ceLineLength(c.first) + c.second));
            }
            m_cePerf.lineIndexTouchedLines += static_cast<int64_t>(changes.size());
            m_cePerf.lineIndexIncrementalCount += static_cast<int64_t>(changes.size());
        } else {
            for (const TextEditHunk& h : hunks) {
                const int s = clampInt(h.startAfter, prev, static_cast<int>(oldSize));
                newText.append(m_text, static_cast<size_t>(prev), static_cast<size_t>(s - prev));
                newText.append(h.removed);
                prev = clampInt(s + static_cast<int>(h.inserted.size()), s, static_cast<int>(oldSize));
            }
            newText.append(m_text, static_cast<size_t>(prev), oldSize - static_cast<size_t>(prev));

            std::vector<std::pair<int, int>> changes;
            changes.reserve(hunks.size());
            for (auto it = hunks.rbegin(); it != hunks.rend(); ++it) {
                const TextEditHunk& h = *it;
                int line = 0, col = 0;
                ceLineColFromOffset(h.startAfter, line, col);
                const int delta = static_cast<int>(h.removed.size()) - static_cast<int>(h.inserted.size());
                changes.emplace_back(line, delta);
            }
            for (const auto& c : changes) {
                ceSetLineLength(c.first, std::max(0, ceLineLength(c.first) + c.second));
            }
            m_cePerf.lineIndexTouchedLines += static_cast<int64_t>(changes.size());
            m_cePerf.lineIndexIncrementalCount += static_cast<int64_t>(changes.size());
        }
        m_text.swap(newText);
        ceClearStyleSpansForTextChange();
        ceRefreshGutterMetrics(true);
        updateVScrollBar();
        updateHScrollBar();
        return;
    }
    for (auto it = hunks.rbegin(); it != hunks.rend(); ++it) {
        const TextEditHunk& h = *it;
        if (undo) {
            ceApplyTextReplace(h.startAfter, static_cast<int>(h.inserted.size()), h.removed);
        } else {
            ceApplyTextReplace(h.startBefore, static_cast<int>(h.removed.size()), h.inserted);
        }
    }
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::ceApplyTextReplace(int start, int removedLen, const std::string& inserted) {
    if (removedLen <= 0 && inserted.empty()) return;
    const int size = static_cast<int>(m_text.size());
    start = clampInt(start, 0, size);
    removedLen = clampInt(removedLen, 0, size - start);
    if (removedLen > 0) ceEraseRangeFromIndex(start, removedLen);
    m_text.replace(static_cast<size_t>(start), static_cast<size_t>(removedLen), inserted);
    if (!inserted.empty()) ceInsertRangeIntoIndex(start, inserted);
    ++m_cePerf.lineIndexIncrementalCount;
    ceClearStyleSpansForTextChange();
    ceRefreshGutterMetrics(true);
}

void CodeEditor::ceMoveCursor(int newPos, bool shiftPressed) {
    newPos = clampInt(newPos, 0, static_cast<int>(m_text.size()));
    const int oldPos = m_cursorPosition;
    if (shiftPressed) {
        if (!hasSelection()) m_selectionStart = oldPos;
        m_cursorPosition = newPos;
        m_selectionEnd = newPos;
    } else {
        m_cursorPosition = newPos;
        clearSelection();
    }
    m_cursorVisible = true;
    m_cursorBlinkTime = 0;
}

// CR20261225001：CodeEditor 使用独立行索引/视口与 m_scrollX/m_scrollY，
// 不读取 EditBox::m_textOffsetX/Y 及 m_offset* 签名；跳过基类整篇文本 measureText。
void CodeEditor::updateTextOffset() {
}

void CodeEditor::setText(const std::string& text) {
    clearUndoHistory();
    if (!text.empty()) ++m_cePerf.textCopyCount;
    m_text = text;
    m_cursorPosition = static_cast<int>(m_text.size());
    m_selectionStart = m_cursorPosition;
    m_selectionEnd = m_cursorPosition;
    m_styleSpans.clear();
    m_cePerf.styleSpanStored = 0;
    ceClearBackendTextCache();
    ceRebuildLineIndexFull(true);
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::insertText(const std::string& text) {
    if (text.empty()) return;
    commitInsertText(text, false);
}

void CodeEditor::deleteSelectedText() {
    EditBox::deleteSelectedText();
}

void CodeEditor::paste() {
    if (!isUndoRedoAllowed()) return;
    InputBackend* ib = getInputBackend();
    if (!ib) return;
    const std::string raw = ib->getClipboardText();
    if (raw.empty()) return;
    std::string filtered;
    filtered.reserve(raw.size());
    for (char c : raw) {
        if (c == '\r') continue;
        if (static_cast<unsigned char>(c) < 0x20 && c != '\n' && c != '\t') continue;
        filtered += c;
    }
    if (!filtered.empty()) insertText(filtered);
}

// ============================================================
// 样式定义/区间
// ============================================================

bool CodeEditor::ceValidateStyleName(const std::string& name) {
    if (name.empty() || name.size() > static_cast<size_t>(kMaxStyleNameLength)) return false;
    for (char c : name) {
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
        if (!ok) return false;
    }
    return true;
}

bool CodeEditor::ceParseHexColorStrict(const std::string& text, SColor& out) {
    if (text.size() != 7 && text.size() != 9) return false;
    if (text[0] != '#') return false;
    auto hexVal = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    const int pairs = (text.size() == 7) ? 3 : 4;
    int values[4] = {0, 0, 0, 255};
    for (int i = 0; i < pairs; ++i) {
        const int hi = hexVal(text[1 + i * 2]);
        const int lo = hexVal(text[2 + i * 2]);
        if (hi < 0 || lo < 0) return false;
        values[i] = (hi << 4) | lo;
    }
    out = SColor(values[0], values[1], values[2], pairs == 4 ? values[3] : 255);
    return true;
}

int CodeEditor::ceUtf8SeqLen(const std::string& text, size_t pos) {
    if (pos >= text.size()) return 1;
    const unsigned char c = static_cast<unsigned char>(text[pos]);
    auto isCont = [&](size_t idx) -> bool {
        if (idx >= text.size()) return false;
        return (static_cast<unsigned char>(text[idx]) & 0xC0) == 0x80;
    };
    if (c < 0x80) return 1;
    if (c >= 0xC2 && c <= 0xDF) return isCont(pos + 1) ? 2 : 1;
    if (c >= 0xE0 && c <= 0xEF) {
        if (!isCont(pos + 1) || !isCont(pos + 2)) return 1;
        const unsigned char c1 = static_cast<unsigned char>(text[pos + 1]);
        if (c == 0xE0 && c1 < 0xA0) return 1;
        if (c == 0xED && c1 >= 0xA0) return 1;
        return 3;
    }
    if (c >= 0xF0 && c <= 0xF4) {
        if (!isCont(pos + 1) || !isCont(pos + 2) || !isCont(pos + 3)) return 1;
        const unsigned char c1 = static_cast<unsigned char>(text[pos + 1]);
        if (c == 0xF0 && c1 < 0x90) return 1;
        if (c == 0xF4 && c1 >= 0x90) return 1;
        return 4;
    }
    return 1;
}

uint32_t CodeEditor::ceExpandUtf8Start(const std::string& text, uint32_t pos) {
    const uint32_t size = static_cast<uint32_t>(text.size());
    if (pos > size) pos = size;
    if (pos == 0) return 0;
    const uint32_t from = pos > 3 ? pos - 3 : 0;
    for (uint32_t p = pos; p > from; ) {
        --p;
        const int len = ceUtf8SeqLen(text, p);
        if (len > 1 && p < pos && pos < p + static_cast<uint32_t>(len)) return p;
    }
    return pos;
}

uint32_t CodeEditor::ceExpandUtf8End(const std::string& text, uint32_t pos) {
    const uint32_t size = static_cast<uint32_t>(text.size());
    if (pos >= size) return size;
    if (pos == 0) return 0;
    const uint32_t from = pos > 3 ? pos - 3 : 0;
    for (uint32_t p = pos; p > from; ) {
        --p;
        const int len = ceUtf8SeqLen(text, p);
        if (len > 1 && p < pos && pos < p + static_cast<uint32_t>(len)) {
            return std::min<uint32_t>(p + static_cast<uint32_t>(len), size);
        }
    }
    return pos;
}

int32_t CodeEditor::ceInternStyleName(const std::string& name) {
    auto it = m_styleNameIds.find(name);
    if (it != m_styleNameIds.end()) return it->second;
    const int32_t id = static_cast<int32_t>(m_styleNameById.size());
    m_styleNameById.push_back(name);
    m_styleNameIds.emplace(name, id);
    return id;
}

int CodeEditor::loadStyleDefs(const std::string& jsonText) {
    if (jsonText.size() > static_cast<size_t>(kMaxStyleDefsJsonBytes)) return 0;
    nlohmann::json j = nlohmann::json::parse(jsonText, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return 0;
    for (auto it = j.begin(); it != j.end(); ++it) {
        const std::string key = it.key();
        if (key != "version" && key != "name" && key != "styles") return 0;
    }
    auto versionIt = j.find("version");
    if (versionIt == j.end() || !versionIt->is_number_integer()) return 0;
    if (versionIt->get<long long>() != kStyleDefVersion) return 0;
    auto nameIt = j.find("name");
    if (nameIt != j.end() && !nameIt->is_string()) return 0;
    auto stylesIt = j.find("styles");
    if (stylesIt == j.end() || !stylesIt->is_object()) return 0;
    const auto& styles = *stylesIt;
    if (static_cast<int>(styles.size()) > kMaxStyleDefs) return 0;

    std::unordered_map<std::string, SColor> defs;
    defs.reserve(styles.size() * 2 + 1);
    for (auto it = styles.begin(); it != styles.end(); ++it) {
        const std::string styleName = it.key();
        if (!ceValidateStyleName(styleName)) return 0;
        const auto& value = it.value();
        if (!value.is_object() || value.size() != 1) return 0;
        auto fgIt = value.find("foreground");
        if (fgIt == value.end() || !fgIt->is_string()) return 0;
        SColor color;
        if (!ceParseHexColorStrict(fgIt->get<std::string>(), color)) return 0;
        defs.emplace(styleName, color);
    }
    m_styleDefs.swap(defs);
    ++m_cePerf.styleDefLoadCount;
    return 1;
}

int CodeEditor::setStyleSpans(const CodeEditorStyleInput* spans, int count) {
    if (count < 0 || count > kMaxStyleSpanCount) return 0;
    if (count > 0 && spans == nullptr) return 0;
    if (count == 0) {
        m_styleSpans.clear();
        m_cePerf.styleSpanStored = 0;
        ceClearBackendTextCache();
        return 1;
    }
    // 先整次校验命名样式存在性（保持原子失败）
    for (int i = 0; i < count; ++i) {
        if (spans[i].styleName && spans[i].styleName[0] != '\0') {
            if (m_styleDefs.find(std::string(spans[i].styleName)) == m_styleDefs.end()) return 0;
        }
    }

    struct NormalizedInput {
        uint32_t start = 0;
        uint32_t end = 0;
        int32_t nameId = -1;
        SColor foreground;
    };
    std::vector<NormalizedInput> normalized;
    normalized.reserve(count);
    const uint32_t textSize = static_cast<uint32_t>(m_text.size());
    bool ordered = true;
    uint32_t prevEnd = 0;
    bool hasPrev = false;
    for (int i = 0; i < count; ++i) {
        const CodeEditorStyleInput& in = spans[i];
        NormalizedInput item;
        if (in.styleName && in.styleName[0] != '\0') {
            item.nameId = ceInternStyleName(std::string(in.styleName));
        }
        item.foreground = in.foreground;
        uint32_t start = std::min(in.start, textSize);
        uint32_t end = std::min(in.end, textSize);
        start = ceExpandUtf8Start(m_text, start);
        end = ceExpandUtf8End(m_text, end);
        if (start > textSize) start = textSize;
        if (end > textSize) end = textSize;
        if (start >= end) continue;
        item.start = start;
        item.end = end;
        if (hasPrev && start < prevEnd) ordered = false;
        prevEnd = end;
        hasPrev = true;
        normalized.push_back(item);
    }

    std::vector<StyleSpan> result;
    if (ordered) {
        result.reserve(normalized.size());
        for (const auto& item : normalized) {
            if (!result.empty() && result.back().nameId == item.nameId &&
                result.back().foreground.redByte() == item.foreground.redByte() &&
                result.back().foreground.greenByte() == item.foreground.greenByte() &&
                result.back().foreground.blueByte() == item.foreground.blueByte() &&
                result.back().foreground.alphaByte() == item.foreground.alphaByte() &&
                result.back().end == item.start) {
                result.back().end = item.end;
            } else {
                StyleSpan span;
                span.start = item.start;
                span.end = item.end;
                span.nameId = item.nameId;
                span.foreground = item.foreground;
                result.push_back(span);
            }
        }
    } else {
        ++m_cePerf.styleSortCount;
        struct Event {
            uint32_t pos;
            int index;
            bool start;
        };
        std::vector<Event> events;
        events.reserve(normalized.size() * 2);
        for (int i = 0; i < static_cast<int>(normalized.size()); ++i) {
            events.push_back({normalized[i].start, i, true});
            events.push_back({normalized[i].end, i, false});
        }
        std::sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
            if (a.pos != b.pos) return a.pos < b.pos;
            if (a.start != b.start) return !a.start;   // 同位置先处理结束
            return a.index < b.index;
        });
        std::vector<int> activeHeap;
        std::vector<uint8_t> active(normalized.size(), 0);
        size_t i = 0;
        uint32_t prevPos = 0;
        bool hasPrevPos = false;
        auto cleanHeap = [&]() {
            while (!activeHeap.empty() && !active[activeHeap.front()]) {
                std::pop_heap(activeHeap.begin(), activeHeap.end());
                activeHeap.pop_back();
            }
        };
        auto appendSegment = [&](uint32_t start, uint32_t end, int idx) {
            if (start >= end) return;
            const auto& src = normalized[idx];
            if (!result.empty() && result.back().nameId == src.nameId &&
                result.back().foreground.redByte() == src.foreground.redByte() &&
                result.back().foreground.greenByte() == src.foreground.greenByte() &&
                result.back().foreground.blueByte() == src.foreground.blueByte() &&
                result.back().foreground.alphaByte() == src.foreground.alphaByte() &&
                result.back().end == start) {
                result.back().end = end;
                return;
            }
            StyleSpan span;
            span.start = start;
            span.end = end;
            span.nameId = src.nameId;
            span.foreground = src.foreground;
            result.push_back(span);
        };
        while (i < events.size()) {
            const uint32_t pos = events[i].pos;
            if (hasPrevPos && pos > prevPos) {
                cleanHeap();
                if (!activeHeap.empty()) appendSegment(prevPos, pos, activeHeap.front());
            }
            while (i < events.size() && events[i].pos == pos) {
                const Event& ev = events[i];
                if (ev.start) {
                    active[ev.index] = 1;
                    activeHeap.push_back(ev.index);
                    std::push_heap(activeHeap.begin(), activeHeap.end());
                } else {
                    active[ev.index] = 0;
                }
                ++i;
            }
            cleanHeap();
            prevPos = pos;
            hasPrevPos = true;
        }
    }

    m_styleSpans.swap(result);
    m_cePerf.styleSpanStored = static_cast<int64_t>(m_styleSpans.size());
    ++m_cePerf.styleNormalizeCount;
    ceClearBackendTextCache();
    return 1;
}

int CodeEditor::setStyleSpans(const std::vector<CodeEditorStyleInput>& spans) {
    return setStyleSpans(spans.data(), static_cast<int>(spans.size()));
}

int CodeEditor::ceResolveSpanColor(const StyleSpan& span, SColor baseColor, SColor& outColor) const {
    (void)baseColor;
    if (span.nameId >= 0 && span.nameId < static_cast<int32_t>(m_styleNameById.size())) {
        const std::string& name = m_styleNameById[static_cast<size_t>(span.nameId)];
        auto it = m_styleDefs.find(name);
        if (it != m_styleDefs.end()) {
            outColor = it->second;
            return it->second.alphaByte() != 0 ? 1 : 0;
        }
        outColor = span.foreground;
        return span.foreground.alphaByte() != 0 ? 1 : 0;
    }
    outColor = span.foreground;
    return span.foreground.alphaByte() != 0 ? 1 : 0;
}

int CodeEditor::ceFindFirstStyleSpanForLine(uint32_t lineStart, uint32_t lineEnd, size_t& spanIndex) {
    const size_t n = m_styleSpans.size();
    if (n == 0) {
        spanIndex = 0;
        return 0;
    }
    size_t lo = 0, hi = n;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        ++m_cePerf.styleLookupBinaryCount;
        if (m_styleSpans[mid].end <= lineStart) lo = mid + 1;
        else hi = mid;
    }
    spanIndex = lo;
    return (lo < n && m_styleSpans[lo].start < lineEnd) ? 1 : 0;
}

// ============================================================
// 测量/宽度缓存/gutter
// ============================================================

bool CodeEditor::ceIsAsciiSimple(const char* data, size_t len) const {
    if (!data || len == 0) return false;
    for (size_t i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(data[i]);
        if (c < 0x20 || c > 0x7E) return false;
    }
    return true;
}

bool CodeEditor::ceIsMonospaceShortcutFont() const {
    return m_fontName == FontName::MapleMono_NF_CN_Regular;
}

float CodeEditor::ceCellWidthLogical() {
    if (m_ceCellWidthValid && m_ceCellWidthFont == getFont() && m_ceCellWidthFontPx == m_loadedFontPixelSize) {
        return m_ceCellWidthCache;
    }
    TextRenderer* renderer = getTextRenderer();
    Font* font = getFont();
    if (!renderer || !font) return 0.0f;
    static const std::string sample(16, '0');
    const SSize size = renderer->measureText(font, sample);
    float scaleX = getScaleXX();
    if (scaleX <= 0.0f) scaleX = 1.0f;
    m_ceCellWidthCache = (size.width / static_cast<float>(sample.size())) / scaleX;
    m_ceCellWidthValid = true;
    m_ceCellWidthFont = font;
    m_ceCellWidthFontPx = m_loadedFontPixelSize;
    return m_ceCellWidthCache;
}

float CodeEditor::ceMeasureTextLogical(const char* data, size_t len) {
    if (!data || len == 0) return 0.0f;
    if (!getTextRenderer() || !getFont()) return 0.0f;
    return ceMeasureTextLogical(std::string(data, len));
}

float CodeEditor::ceMeasureTextLogical(const std::string& text) {
    if (text.empty() || !getTextRenderer() || !getFont()) return 0.0f;
    TextRenderer* renderer = getTextRenderer();
    SSize size;
    if (m_backendTextCacheEnabled) {
        void* obj = ceAcquireBackendText(text);
        if (obj) size = renderer->measureText(obj);
        else size = renderer->measureText(getFont(), text);
    } else {
        size = renderer->measureText(getFont(), text);
    }
    float scaleX = getScaleXX();
    if (scaleX <= 0.0f) scaleX = 1.0f;
    return size.width / scaleX;
}

float CodeEditor::ceSegmentWidthLogical(const char* data, size_t len) {
    if (!data || len == 0) return 0.0f;
    if (ceIsMonospaceShortcutFont() && ceIsAsciiSimple(data, len)) {
        const float cell = ceCellWidthLogical();
        if (cell > 0.0f) return cell * static_cast<float>(len);
    }
    return ceMeasureTextLogical(data, len);
}

float CodeEditor::ceMeasurePrefixLogical(int line, int col) {
    const int len = ceLineLength(line);
    if (col < 0) col = 0;
    if (col > len) col = len;
    if (col == 0 || len == 0) return 0.0f;
    const int start = ceLineStart(line);
    const char* data = m_text.data() + start;
    if (col == len) {
        int local = 0;
        const int block = ceFindBlockForLine(line, &local);
        if (block < static_cast<int>(m_ceBlocks.size())) {
            const LineBlock& blk = m_ceBlocks[block];
            if (local >= 0 && local < static_cast<int>(blk.lens.size()) && blk.widthValid[local]) {
                return static_cast<float>(blk.widths[local]);
            }
        }
    }
    if (ceIsMonospaceShortcutFont() && ceIsAsciiSimple(data, static_cast<size_t>(col))) {
        const float cell = ceCellWidthLogical();
        if (cell > 0.0f) return cell * static_cast<float>(col);
    }
    return ceMeasureTextLogical(data, static_cast<size_t>(col));
}

bool CodeEditor::ceEnsureLineWidth(int line) {
    int local = 0;
    const int block = ceFindBlockForLine(line, &local);
    if (block >= static_cast<int>(m_ceBlocks.size())) return false;
    LineBlock& blk = m_ceBlocks[block];
    if (local < 0 || local >= static_cast<int>(blk.lens.size())) return false;
    if (blk.widthValid[local]) return true;
    const int len = blk.lens[local];
    int width = 0;
    if (len > 0) {
        const int start = ceLineStart(line);
        float logical = 0.0f;
        if (getTextRenderer() && getFont()) {
            const std::string text(m_text.data() + start, static_cast<size_t>(len));
            const SSize sz = getTextRenderer()->measureText(getFont(), text);
            float scaleX = getScaleXX();
            if (scaleX <= 0.0f) scaleX = 1.0f;
            logical = sz.width / scaleX;
        }
        width = static_cast<int>(std::lround(logical));
        ++m_cePerf.measuredLineWidthCount;
    }
    // 取块/本地索引可能已被测量过程（无）改变，这里重新定位
    local = 0;
    const int b2 = ceFindBlockForLine(line, &local);
    LineBlock& blk2 = m_ceBlocks[b2];
    blk2.widths[local] = width;
    blk2.widthValid[local] = 1;
    if (width > m_ceMaxMeasuredWidth) m_ceMaxMeasuredWidth = width;
    return true;
}

int CodeEditor::ceGetMaxMeasuredWidth() {
    if (!m_ceMaxMeasuredWidthDirty) return m_ceMaxMeasuredWidth;
    int maxWidth = 0;
    for (const auto& blk : m_ceBlocks) {
        for (size_t i = 0; i < blk.lens.size(); ++i) {
            if (blk.widthValid[i] && blk.widths[i] > maxWidth) maxWidth = blk.widths[i];
        }
    }
    m_ceMaxMeasuredWidth = maxWidth;
    m_ceMaxMeasuredWidthDirty = false;
    return m_ceMaxMeasuredWidth;
}

void CodeEditor::ceInvalidateLineWidth(int line) {
    int local = 0;
    const int block = ceFindBlockForLine(line, &local);
    LineBlock& blk = m_ceBlocks[block];
    if (local < 0 || local >= static_cast<int>(blk.lens.size())) return;
    if (blk.widthValid[local] && blk.widths[local] >= m_ceMaxMeasuredWidth) {
        m_ceMaxMeasuredWidthDirty = true;
    }
    blk.widths[local] = 0;
    blk.widthValid[local] = 0;
}

void CodeEditor::ceInvalidateAllLineWidths() {
    for (auto& blk : m_ceBlocks) {
        std::fill(blk.widths.begin(), blk.widths.end(), 0);
        std::fill(blk.widthValid.begin(), blk.widthValid.end(), static_cast<uint8_t>(0));
    }
    m_ceMaxMeasuredWidth = 0;
    m_ceMaxMeasuredWidthDirty = false;
    m_ceCellWidthValid = false;
    m_ceLastHScrollMaxWidth = -1;
}

void CodeEditor::ceRefreshGutterMetrics(bool countChange) {
    float desired = 0.0f;
    const int digits = decimalDigits(m_ceLineCount);
    if (m_showLineNumbers) {
        if (m_gutterWidthProperty > 0.0f) {
            desired = m_gutterWidthProperty;
        } else {
            float digitsWidth = 0.0f;
            if (getFont() && getTextRenderer()) {
                const std::string sample(static_cast<size_t>(digits), '0');
                const SSize size = getTextRenderer()->measureText(getFont(), sample);
                float scaleX = getScaleXX();
                if (scaleX <= 0.0f) scaleX = 1.0f;
                digitsWidth = size.width / scaleX;
            }
            desired = std::max(m_gutterMinWidth, digitsWidth + 2.0f * m_gutterPadding) + m_gutterBorderWidth;
        }
        if (desired < 0.0f) desired = 0.0f;
    }
    const bool digitChanged = digits != m_ceGutterDigitCount;
    m_ceGutterDigitCount = digits;
    if (desired != m_ceEffectiveGutterWidth) {
        m_ceEffectiveGutterWidth = desired;
        if (countChange) ++m_cePerf.gutterWidthUpdateCount;
    } else if (countChange && digitChanged) {
        ++m_cePerf.gutterWidthUpdateCount;
    }
}

void CodeEditor::ceFlushLayoutDirty() {
    if (!m_visible) return;
    if (ControlImpl::isDeferredRecreate()) return;
    const bool fontChanged = (getFont() != m_ceMeasuredFont) || (m_loadedFontPixelSize != m_ceMeasuredFontPx);
    const bool heightNeeded = fontChanged || (getFont() != m_lastFontForLineHeight);
    if (!m_scaleLayoutDirty && !m_ceFontLayoutDirty && !m_ceLayoutDirty && !heightNeeded) return;
    if (!isFontLoadedForCurrentScale()) return;
    m_scaleLayoutDirty = false;
    m_ceFontLayoutDirty = false;
    m_ceLayoutDirty = false;
    if (heightNeeded) refreshLineHeightFromFont();
    if (fontChanged) {
        ceInvalidateAllLineWidths();
        ceClearBackendTextCache();
    }
    m_ceMeasuredFont = getFont();
    m_ceMeasuredFontPx = m_loadedFontPixelSize;
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
    ensureCursorVisible();
}

void CodeEditor::setShowLineNumbers(bool show) {
    if (m_showLineNumbers == show) return;
    m_showLineNumbers = show;
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setGutterWidth(float width) {
    if (!std::isfinite(width) || width < 0.0f) width = 0.0f;
    if (m_gutterWidthProperty == width) return;
    m_gutterWidthProperty = width;
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setGutterMinWidth(float width) {
    if (!std::isfinite(width) || width < 0.0f) width = 0.0f;
    if (m_gutterMinWidth == width) return;
    m_gutterMinWidth = width;
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setGutterPadding(float padding) {
    if (!std::isfinite(padding) || padding < 0.0f) padding = 0.0f;
    if (m_gutterPadding == padding) return;
    m_gutterPadding = padding;
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setGutterBorderWidth(float width) {
    if (!std::isfinite(width) || width < 0.0f) width = 0.0f;
    if (m_gutterBorderWidth == width) return;
    m_gutterBorderWidth = width;
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setCurrentLineHighlight(bool enable) {
    m_currentLineHighlight = enable;
}

void CodeEditor::setGutterBackground(SColor color) { m_gutterBackground = color; }
void CodeEditor::setGutterTextColor(SColor color) { m_gutterTextColor = color; }
void CodeEditor::setGutterBorderColor(SColor color) { m_gutterBorderColor = color; }
void CodeEditor::setCurrentLineBackground(SColor color) { m_currentLineBackground = color; }
void CodeEditor::setSelectionBackground(SColor color) { m_selectionBackground = color; }

// ============================================================
// 字体/缩放/布局
// ============================================================

void CodeEditor::setFont(FontName fontName) {
    if (fontName == m_fontName && (m_font || !m_isCreated)) return;
    m_fontName = fontName;
    m_fontLoadPending = true;
    m_fontRetryBlocked = false;
    loadFontInternal();
    if (m_font) m_fontLoadPending = false;
    m_ceFontLayoutDirty = true;
    m_ceLayoutDirty = true;
    m_ceCellWidthValid = false;
    ceClearBackendTextCache();
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setFontSize(int size) {
    if (size == m_fontSize && (m_font || !m_isCreated)) return;
    m_fontSize = size;
    m_fontLoadPending = true;
    m_fontRetryBlocked = false;
    loadFontInternal();
    if (m_font) m_fontLoadPending = false;
    m_ceFontLayoutDirty = true;
    m_ceLayoutDirty = true;
    m_ceCellWidthValid = false;
    ceClearBackendTextCache();
    ceRefreshGutterMetrics(true);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setMargin(Margin margin) {
    m_margin = margin;
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setContentPadding(Margin padding) {
    ControlImpl::setContentPadding(padding);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::setRect(SRect rect) {
    ControlImpl::setRect(rect);
    ceRefreshGutterMetrics(false);
    updateVScrollBar();
    updateHScrollBar();
}

void CodeEditor::refreshScaleWith(float parentXX, float parentYY) {
    const float oldX = getScaleXX();
    const float oldY = getScaleYY();
    ControlImpl::refreshScaleWith(parentXX, parentYY);
    if (oldX == getScaleXX() && oldY == getScaleYY()) return;

    m_scaleLayoutDirty = true;
    m_ceLayoutDirty = true;
    const int newPx = getCurrentFontPixelSize();
    const bool fontSamePx = (m_font && m_loadedFontPixelSize == newPx);
    if (ControlImpl::isDeferredRecreate()) {
        if (!fontSamePx) {
            m_font.reset();
            m_loadedFontPixelSize = -1;
        }
        m_fontLoadPending = true;
        m_fontRetryBlocked = false;
        m_fontScaleDirty = true;
        return;
    }
    m_fontLoadPending = true;
    m_fontRetryBlocked = false;
    if (m_visible) {
        m_fontScaleDirty = false;
        if (!fontSamePx) ensureFontLoadedForCurrentScale();
        else m_fontLoadPending = false;
        m_ceLayoutDirty = true;
        m_ceCellWidthValid = false;
        ceClearBackendTextCache();
    } else {
        m_fontScaleDirty = true;
    }
}

void CodeEditor::update(void) {
    if (!getEnable()) return;
    if (m_focused) {
        m_cursorBlinkTime += kFrameDeltaMs;
        if (m_cursorBlinkTime >= kCursorBlinkToggleMs) {
            m_cursorVisible = !m_cursorVisible;
            m_cursorBlinkTime = 0;
        }
    }
    if (m_visible && (m_fontScaleDirty || m_fontLoadPending)) {
        m_fontScaleDirty = false;
        ensureFontLoadedForCurrentScale();
    }
    if (m_ceLayoutDirty || m_ceFontLayoutDirty || m_scaleLayoutDirty ||
        (getFont() != nullptr && getFont() != m_lastFontForLineHeight)) {
        ceFlushLayoutDirty();
    }
    syncCornerScrollBarInsets();
    ControlImpl::update();
}

void CodeEditor::hide(void) {
    if (m_visible) { breakUndoMergeGroup(); ceClearBackendTextCache(); }
    m_isDragging = false;
    ControlImpl::hide();
}

void CodeEditor::setVisible(bool visible) {
    if (m_visible != visible) breakUndoMergeGroup();
    if (!visible && m_visible) {
        ceClearBackendTextCache();
        m_isDragging = false;
    }
    ControlImpl::setVisible(visible);
}

void CodeEditor::onFocusGained(bool byKeyboard) {
    (void)byKeyboard;
    breakUndoMergeGroup();
    m_cursorVisible = true;
    m_cursorBlinkTime = 0;
}

void CodeEditor::onFocusLost() {
    breakUndoMergeGroup();
    m_cursorVisible = false;
    clearSelection();
}

// ============================================================
// 后端文本对象缓存
// ============================================================

void* CodeEditor::ceAcquireBackendText(const std::string& text) {
    if (!getTextRenderer() || !getFont()) return nullptr;
    BackendTextKey key;
    key.font = getFont();
    key.pixelSize = m_loadedFontPixelSize;
    key.text = text;
    auto it = m_backendTextCache.find(key);
    if (it != m_backendTextCache.end()) {
        it->second.lastUse = ++m_backendTextClock;
        return it->second.handle;
    }
    if (static_cast<int>(m_backendTextCache.size()) >= kBackendTextCacheMaxEntries) {
        auto evict = m_backendTextCache.begin();
        for (auto candidate = m_backendTextCache.begin(); candidate != m_backendTextCache.end(); ++candidate) {
            if (candidate->second.lastUse < evict->second.lastUse) evict = candidate;
        }
        if (evict->second.handle && evict->second.renderer) {
            evict->second.renderer->destroyText(evict->second.handle);
            ++m_cePerf.backendTextDestroyCount;
        }
        m_backendTextCache.erase(evict);
    }
    TextRenderer* renderer = getTextRenderer();
    void* obj = renderer->createText(getFont(), text);
    if (!obj) return nullptr;
    ++m_cePerf.backendTextCreateCount;
    BackendTextEntry entry;
    entry.handle = obj;
    entry.renderer = renderer;
    entry.lastUse = ++m_backendTextClock;
    m_backendTextCache.emplace(std::move(key), entry);
    m_cePerf.backendTextCacheEntries = static_cast<int64_t>(m_backendTextCache.size());
    return obj;
}

void CodeEditor::ceClearBackendTextCache() {
    for (auto& kv : m_backendTextCache) {
        if (kv.second.handle && kv.second.renderer) {
            kv.second.renderer->destroyText(kv.second.handle);
            ++m_cePerf.backendTextDestroyCount;
        }
    }
    m_backendTextCache.clear();
    m_backendTextClock = 0;
    m_cePerf.backendTextCacheEntries = 0;
}

void CodeEditor::setBackendTextCacheEnabledForTest(bool enabled) {
    if (m_backendTextCacheEnabled == enabled) return;
    if (!enabled) ceClearBackendTextCache();
    m_backendTextCacheEnabled = enabled;
}

void CodeEditor::ceDrawString(const char* data, size_t len, float x, float y, SColor color) {
    if (!data || len == 0 || color.alphaByte() == 0) return;
    std::string text(data, len);
    ceDrawStringCached(text, x, y, color);
}

void CodeEditor::ceDrawStringCached(const std::string& text, float x, float y, SColor color) {
    if (text.empty() || !getTextRenderer() || !getFont() || color.alphaByte() == 0) return;
    if (m_backendTextCacheEnabled) {
        void* obj = ceAcquireBackendText(text);
        if (obj) {
            getTextRenderer()->drawText(obj, x, y, color);
            return;
        }
    }
    getTextRenderer()->drawText(getFont(), text, x, y, color);
}

// ============================================================
// 几何/命中/滚动条
// ============================================================

CodeEditor::CeViewport CodeEditor::ceComputeViewport() const {
    CeViewport vp;
    const SRect drawRect = const_cast<CodeEditor*>(this)->getDrawRect();
    const Margin margin = const_cast<CodeEditor*>(this)->getMargin();
    vp.drawLeft = drawRect.left;
    vp.drawTop = drawRect.top;
    vp.scaleX = const_cast<CodeEditor*>(this)->getScaleXX();
    vp.scaleY = const_cast<CodeEditor*>(this)->getScaleYY();
    if (vp.scaleX <= 0.0f) vp.scaleX = 1.0f;
    if (vp.scaleY <= 0.0f) vp.scaleY = 1.0f;
    vp.marginLeftPx = margin.left * vp.scaleX;
    vp.marginTopPx = margin.top * vp.scaleY;
    vp.marginRightPx = margin.right * vp.scaleX;
    vp.marginBottomPx = margin.bottom * vp.scaleY;
    const bool vVisible = m_vScrollBar && m_vScrollBar->getVisible();
    const bool hVisible = m_hScrollBar && m_hScrollBar->getVisible();
    const float vThick = m_vScrollBar ? m_vScrollBar->getThickness() : kDefaultScrollBarThickness;
    const float hThick = m_hScrollBar ? m_hScrollBar->getThickness() : kDefaultScrollBarThickness;
    vp.vScrollPx = vVisible ? vThick * vp.scaleX : 0.0f;
    vp.hScrollPx = hVisible ? hThick * vp.scaleY : 0.0f;
    const float gutterLogical = m_showLineNumbers ? m_ceEffectiveGutterWidth : 0.0f;
    vp.gutterPx = gutterLogical * vp.scaleX;
    vp.textLeftPx = drawRect.left + (margin.left + gutterLogical) * vp.scaleX;
    vp.textTopPx = drawRect.top + margin.top * vp.scaleY;
    vp.textRightPx = drawRect.left + drawRect.width - margin.right * vp.scaleX - vp.vScrollPx;
    vp.textBottomPx = drawRect.top + drawRect.height - margin.bottom * vp.scaleY - vp.hScrollPx;
    if (vp.textRightPx < vp.textLeftPx) vp.textRightPx = vp.textLeftPx;
    if (vp.textBottomPx < vp.textTopPx) vp.textBottomPx = vp.textTopPx;
    vp.viewWidthPx = vp.textRightPx - vp.textLeftPx;
    vp.viewHeightPx = vp.textBottomPx - vp.textTopPx;
    vp.lineHeightPx = static_cast<float>(std::max(1, m_lineHeight)) * vp.scaleY;
    return vp;
}

int CodeEditor::ceVisibleStartLine(const CeViewport& vp) const {
    (void)vp;
    if (m_lineHeight <= 0 || m_ceLineCount <= 0) return 0;
    int start = m_scrollY / m_lineHeight;
    if (start < 0) start = 0;
    if (start >= m_ceLineCount) start = m_ceLineCount - 1;
    return start;
}

int CodeEditor::ceVisibleEndLine(const CeViewport& vp) const {
    if (m_lineHeight <= 0 || m_ceLineCount <= 0) return 0;
    const int start = ceVisibleStartLine(vp);
    const float scaleY = vp.scaleY > 0.0f ? vp.scaleY : 1.0f;
    const float viewHLogical = vp.viewHeightPx / scaleY;
    if (viewHLogical <= 0.0f) return start;
    const float endPos = static_cast<float>(m_scrollY) + viewHLogical;
    int end = static_cast<int>(std::floor(endPos / static_cast<float>(m_lineHeight))) + 1;
    if (end <= start) end = start + 1;
    if (end > m_ceLineCount) end = m_ceLineCount;
    return end;
}

float CodeEditor::ceLineTopDevice(int line, const CeViewport& vp) const {
    return vp.textTopPx + (static_cast<float>(line * m_lineHeight - m_scrollY)) * vp.scaleY;
}

void CodeEditor::ceHitTestText(float mouseX, float mouseY, int& outLine, int& outByteInLine) {
    const CeViewport vp = ceComputeViewport();
    const float relYLogical = (mouseY - vp.textTopPx) / vp.scaleY + static_cast<float>(m_scrollY);
    // relYLogical 是逻辑像素，行高为逻辑 m_lineHeight
    int line = static_cast<int>(std::floor(relYLogical / static_cast<float>(std::max(1, m_lineHeight))));
    line = clampInt(line, 0, std::max(0, m_ceLineCount - 1));
    const int len = ceLineLength(line);
    const float relXLogical = (mouseX - vp.textLeftPx) / vp.scaleX + static_cast<float>(m_scrollX);
    int col = 0;
    if (len > 0 && relXLogical > 0.0f) {
        const int start = ceLineStart(line);
        const char* data = m_text.data() + start;
        if (ceIsMonospaceShortcutFont() && ceIsAsciiSimple(data, static_cast<size_t>(len))) {
            const float cell = ceCellWidthLogical();
            if (cell > 0.0f) {
                col = static_cast<int>(std::floor((relXLogical + cell * 0.5f) / cell));
                col = clampInt(col, 0, len);
            }
        } else {
            float x = 0.0f;
            int bytePos = 0;
            while (bytePos < len) {
                const int charLen = std::min(ceUtf8SeqLen(m_text, static_cast<size_t>(start + bytePos)), len - bytePos);
                const float charWidth = ceMeasureTextLogical(data + bytePos, static_cast<size_t>(charLen));
                if (relXLogical < x + charWidth * 0.5f) {
                    col = bytePos;
                    break;
                }
                x += charWidth;
                bytePos += charLen;
                col = bytePos;
            }
        }
    }
    outLine = line;
    outByteInLine = col;
}

void CodeEditor::ceRecomputeScrollBars() {
    if (!m_vScrollBar || !m_hScrollBar) return;
    const SRect rect = getRect();
    if (rect.width <= 0.0f || rect.height <= 0.0f) return;

    const float sb = getEffectiveScrollbarThickness();
    m_vScrollBar->setThickness(sb);
    m_hScrollBar->setThickness(sb);
    float insetX = 0.0f, insetY = 0.0f;
    computeCornerInsets(insetX, insetY);
    m_lastInsetX = insetX;
    m_lastInsetY = insetY;

    const Margin margin = getMargin();
    const float gutterLogical = m_showLineNumbers ? m_ceEffectiveGutterWidth : 0.0f;
    const float totalHeight = static_cast<float>(m_ceLineCount) * static_cast<float>(m_lineHeight);
    const int maxLineWidth = ceGetMaxMeasuredWidth();
    m_ceLastHScrollMaxWidth = maxLineWidth;
    const float cursorWidth = kCursorWidthLogical;

    auto availableHeightFor = [&](bool hVis) {
        float ah = rect.height - margin.top - margin.bottom - (hVis ? sb : 0.0f);
        if (ah < 0.0f) ah = 0.0f;
        return ah;
    };
    auto needV = [&](bool hVis) {
        const float ah = availableHeightFor(hVis);
        return ah > 0.0f && totalHeight > ah;
    };
    auto availableWidthFor = [&](bool vVis) {
        float aw = rect.width - margin.left - margin.right - gutterLogical - (vVis ? sb : 0.0f);
        if (aw < 0.0f) aw = 0.0f;
        return aw;
    };
    auto needH = [&](bool vVis) {
        const float aw = availableWidthFor(vVis);
        return aw > 0.0f && (static_cast<float>(maxLineWidth) + cursorWidth > aw);
    };
    auto vRectFor = [&](bool hVis) {
        const float vLeft = rect.width - margin.right - sb;
        const float baseTop = margin.top;
        const float baseBottom = rect.height - margin.bottom - (hVis ? sb : 0.0f);
        const float top = std::max(baseTop, insetY);
        const float bottom = std::min(baseBottom, rect.height - insetY);
        const float h = std::max(0.0f, bottom - top);
        return SRect(vLeft, top, sb, h);
    };
    auto hRectFor = [&](bool vVis) {
        const float baseLeft = margin.left + gutterLogical;
        const float baseRight = rect.width - margin.right - (vVis ? sb : 0.0f);
        const float left = std::max(baseLeft, insetX);
        const float right = std::min(baseRight, rect.width - insetX);
        const float w = std::max(0.0f, right - left);
        const float hTop = rect.height - margin.bottom - sb;
        return SRect(left, hTop, w, sb);
    };

    bool vVis = m_vScrollBar->getVisible();
    bool hVis = m_hScrollBar->getVisible();
    for (int i = 0; i < 4; ++i) {
        const bool nv = needV(hVis);
        const bool nh = needH(nv);
        if (nv == vVis && nh == hVis) break;
        vVis = nv;
        hVis = nh;
    }
    bool vCornerHidden = false;
    bool hCornerHidden = false;
    if (vVis && vRectFor(hVis).height <= 0.0f) { vVis = false; vCornerHidden = true; }
    if (hVis && hRectFor(vVis).width <= 0.0f) { hVis = false; hCornerHidden = true; }
    if (vCornerHidden) {
        hVis = needH(false) && hRectFor(false).width > 0.0f;
    }
    if (hCornerHidden && !vCornerHidden) {
        vVis = needV(false) && vRectFor(false).height > 0.0f;
    }

    if (vVis) {
        const float availableHeight = availableHeightFor(hVis);
        const float maxScroll = totalHeight - availableHeight;
        if (static_cast<float>(m_scrollY) > maxScroll)
            m_scrollY = static_cast<int>(std::floor(maxScroll));
        if (m_scrollY < 0) m_scrollY = 0;
        m_vScrollBar->setVisible(true);
        m_vScrollBar->setRange(0.0f, maxScroll);
        m_vScrollBar->setPageSize(availableHeight);
        m_updatingScrollBar = true;
        m_vScrollBar->setValue(static_cast<float>(m_scrollY));
        m_updatingScrollBar = false;
    } else {
        m_vScrollBar->setVisible(false);
        m_scrollY = 0;
    }

    if (hVis) {
        const float availableWidth = availableWidthFor(vVis);
        float range = static_cast<float>(maxLineWidth) + cursorWidth - availableWidth;
        if (range < 0.0f) range = 0.0f;
        if (static_cast<float>(m_scrollX) > range)
            m_scrollX = static_cast<int>(std::floor(range));
        if (m_scrollX < 0) m_scrollX = 0;
        m_hScrollBar->setVisible(true);
        m_hScrollBar->setRange(0.0f, range);
        m_hScrollBar->setPageSize(availableWidth);
        m_updatingScrollBar = true;
        m_hScrollBar->setValue(static_cast<float>(m_scrollX));
        m_updatingScrollBar = false;
    } else {
        m_hScrollBar->setVisible(false);
        m_scrollX = 0;
    }

    m_vScrollBar->setRect(vRectFor(hVis));
    m_hScrollBar->setRect(hRectFor(vVis));
}

void CodeEditor::updateVScrollBar() {
    ceRecomputeScrollBars();
}

void CodeEditor::updateHScrollBar() {
    ceRecomputeScrollBars();
}

void CodeEditor::ensureCursorVisible() {
    if (m_lineHeight <= 0) return;
    const SRect rect = getRect();
    if (rect.height <= 0.0f) return;
    const Margin margin = getMargin();
    const bool hVisible = m_hScrollBar && m_hScrollBar->getVisible();
    const float hThickness = m_hScrollBar ? m_hScrollBar->getThickness() : kDefaultScrollBarThickness;
    float availableHeight = rect.height - margin.top - margin.bottom - (hVisible ? hThickness : 0.0f);
    if (availableHeight <= 0.0f) return;
    const float totalHeight = static_cast<float>(m_ceLineCount) * static_cast<float>(m_lineHeight);
    const float maxScroll = std::max(0.0f, totalHeight - availableHeight);
    if (static_cast<float>(m_scrollY) > maxScroll) m_scrollY = static_cast<int>(std::floor(maxScroll));
    const int cursorLine = getCursorLayoutLine(m_cursorPosition);
    const float cursorTop = static_cast<float>(cursorLine) * static_cast<float>(m_lineHeight);
    if (cursorTop < static_cast<float>(m_scrollY)) {
        m_scrollY = static_cast<int>(std::floor(cursorTop));
    } else if (cursorTop + static_cast<float>(m_lineHeight) > static_cast<float>(m_scrollY) + availableHeight) {
        m_scrollY = static_cast<int>(std::ceil(cursorTop + static_cast<float>(m_lineHeight) - availableHeight));
    }
    if (static_cast<float>(m_scrollY) > maxScroll) m_scrollY = static_cast<int>(std::floor(maxScroll));
    if (m_scrollY < 0) m_scrollY = 0;
    if (m_vScrollBar) {
        m_updatingScrollBar = true;
        m_vScrollBar->setValue(static_cast<float>(m_scrollY));
        m_updatingScrollBar = false;
    }
}

void CodeEditor::ensureCursorHorizontalVisible() {
    if (!m_hScrollBar || m_lineHeight <= 0) return;
    const SRect rect = getRect();
    if (rect.width <= 0.0f) return;
    const Margin margin = getMargin();
    const float gutterLogical = m_showLineNumbers ? m_ceEffectiveGutterWidth : 0.0f;
    const bool vVisible = m_vScrollBar && m_vScrollBar->getVisible();
    const float vThickness = m_vScrollBar ? m_vScrollBar->getThickness() : kDefaultScrollBarThickness;
    const float availableWidth = rect.width - margin.left - margin.right - gutterLogical - (vVisible ? vThickness : 0.0f);
    if (availableWidth <= 0.0f) return;

    int col = 0;
    const int line = getCursorLayoutLine(m_cursorPosition, &col);
    ceEnsureLineWidth(line);
    if (ceGetMaxMeasuredWidth() != m_ceLastHScrollMaxWidth) updateHScrollBar();
    const float prefix = ceMeasurePrefixLogical(line, col);
    const float maxScroll = std::max(0.0f, m_hScrollBar->getMaxValue());
    float target = static_cast<float>(m_scrollX);
    if (prefix + kCursorWidthLogical > target + availableWidth) {
        target = prefix + kCursorWidthLogical - availableWidth;
    } else if (prefix < target) {
        target = prefix;
    }
    if (target > maxScroll) target = maxScroll;
    if (target < 0.0f) target = 0.0f;
    const int newScroll = static_cast<int>(std::floor(target));
    if (newScroll != m_scrollX) setScrollX(newScroll);
}

void CodeEditor::rebuildLines() {
    if (m_ceBlocks.empty()) ceRebuildLineIndexFull(false);
}

int CodeEditor::getMaxLinePixelWidth() {
    return ceGetMaxMeasuredWidth();
}

int CodeEditor::getCursorLayoutLine(int cursorByteIndex, int* byteIndexInLine) const {
    int line = 0, col = 0;
    ceLineColFromOffset(cursorByteIndex, line, col);
    if (byteIndexInLine) *byteIndexInLine = col;
    return line;
}

// ============================================================
// 绘制
// ============================================================

void CodeEditor::ceDrawSegment(const char* data, size_t len, float xLogical, float yDevice, SColor color, const CeViewport& vp) {
    if (!data || len == 0 || color.alphaByte() == 0 || !getTextRenderer() || !getFont()) return;
    const bool ascii = ceIsAsciiSimple(data, len);
    const bool mono = ceIsMonospaceShortcutFont();
    float width = 0.0f;
    if (ascii && mono) {
        const float cell = ceCellWidthLogical();
        if (cell > 0.0f) width = cell * static_cast<float>(len);
    }
    if (width <= 0.0f) width = ceMeasureTextLogical(data, len);
    const float scaleX = vp.scaleX > 0.0f ? vp.scaleX : 1.0f;
    const float devX = vp.textLeftPx + (xLogical - static_cast<float>(m_scrollX)) * scaleX;
    const float devRight = devX + width * scaleX;
    if (devRight <= vp.textLeftPx || devX >= vp.textRightPx) return;
    if (ascii && mono && (devX < vp.textLeftPx || devRight > vp.textRightPx)) {
        const float cell = ceCellWidthLogical();
        if (cell > 0.0f) {
            const float visLeft = (vp.textLeftPx - devX) / scaleX;
            const float visRight = (vp.textRightPx - devX) / scaleX;
            int startIdx = static_cast<int>(std::floor(visLeft / cell));
            int endIdx = static_cast<int>(std::ceil(visRight / cell));
            startIdx = clampInt(startIdx, 0, static_cast<int>(len));
            endIdx = clampInt(endIdx, 0, static_cast<int>(len));
            if (endIdx <= startIdx) return;
            const float subX = devX + static_cast<float>(startIdx) * cell * scaleX;
            ceDrawString(data + startIdx, static_cast<size_t>(endIdx - startIdx), subX, yDevice, color);
            return;
        }
    }
    ceDrawString(data, len, devX, yDevice, color);
}

void CodeEditor::ceDrawTextRuns(int line, int lineStartByte, int lineLen, const CeViewport& vp, float xLogicalBase, SColor baseColor) {
    if (lineLen <= 0) return;
    const uint32_t lineStart = static_cast<uint32_t>(lineStartByte);
    const uint32_t lineEnd = static_cast<uint32_t>(lineStartByte + lineLen);
    const float y = ceLineTopDevice(line, vp);
    float x = xLogicalBase;
    size_t idx = 0;
    const bool hasSpan = ceFindFirstStyleSpanForLine(lineStart, lineEnd, idx) != 0;
    if (!hasSpan) {
        ceDrawSegment(m_text.data() + lineStartByte, static_cast<size_t>(lineLen), x, y, baseColor, vp);
        return;
    }
    uint32_t cur = lineStart;
    while (idx < m_styleSpans.size()) {
        const StyleSpan& span = m_styleSpans[idx];
        if (span.start >= lineEnd) break;
        if (span.end <= cur) {
            ++idx;
            continue;
        }
        ++m_cePerf.visibleStyleSpanVisited;
        const uint32_t segStart = std::max(span.start, std::max(cur, lineStart));
        if (segStart > cur) {
            const uint32_t gapLen = segStart - cur;
            ceDrawSegment(m_text.data() + cur, gapLen, x, y, baseColor, vp);
            x += ceSegmentWidthLogical(m_text.data() + cur, gapLen);
            cur = segStart;
        }
        const uint32_t segEnd = std::min(span.end, lineEnd);
        if (segEnd > cur) {
            SColor color;
            const int shouldDraw = ceResolveSpanColor(span, baseColor, color);
            if (shouldDraw != 0) {
                ceDrawSegment(m_text.data() + cur, segEnd - cur, x, y, color, vp);
            }
            x += ceSegmentWidthLogical(m_text.data() + cur, segEnd - cur);
            cur = segEnd;
        }
        if (span.end <= lineEnd) ++idx;
        else break;
    }
    if (cur < lineEnd) {
        const uint32_t gapLen = lineEnd - cur;
        ceDrawSegment(m_text.data() + cur, gapLen, x, y, baseColor, vp);
    }
}

void CodeEditor::ceDrawGutter(const CeViewport& vp, int startLine, int endLine) {
    if (!m_showLineNumbers || vp.gutterPx <= 0.0f || !getRenderDevice()) return;
    if (vp.viewHeightPx <= 0.0f) return;   // CR20261224001 检视：gutter 背景/边线/行号裁剪到文本视口 [textTop, textBottom]
    const SRect drawRect = getDrawRect();
    RenderDevice* rd = getRenderDevice();
    rd->setDrawColor(m_gutterBackground);
    rd->fillRect(SRect(drawRect.left, vp.textTopPx, vp.gutterPx, vp.viewHeightPx));

    if (getFont() && getTextRenderer()) {
        rd->pushClipRect(SRect(drawRect.left, vp.textTopPx, vp.gutterPx, vp.viewHeightPx));
        for (int i = startLine; i < endLine; ++i) {
            const std::string number = std::to_string(i + 1);
            float numWidth = 0.0f;
            if (ceIsMonospaceShortcutFont()) {
                const float cell = ceCellWidthLogical();
                if (cell > 0.0f) numWidth = cell * static_cast<float>(number.size());
            }
            if (numWidth <= 0.0f) numWidth = ceMeasureTextLogical(number.data(), number.size());
            const float xLogical = m_ceEffectiveGutterWidth - m_gutterPadding - numWidth;
            const float x = drawRect.left + xLogical * vp.scaleX;
            const float y = ceLineTopDevice(i, vp);
            ceDrawStringCached(number, x, y, m_gutterTextColor);
        }
        rd->popClipRect();
    }

    const float borderPx = m_gutterBorderWidth * vp.scaleX;
    if (borderPx > 0.0f) {
        rd->setDrawColor(m_gutterBorderColor);
        rd->fillRect(SRect(drawRect.left + vp.gutterPx - borderPx, vp.textTopPx, borderPx, vp.viewHeightPx));
    }
}

void CodeEditor::ceDrawCursor(const CeViewport& vp, int startLine, int endLine) {
    if (!m_focused || !m_cursorVisible) return;
    int col = 0;
    const int line = getCursorLayoutLine(m_cursorPosition, &col);
    if (line < startLine || line >= endLine) return;
    const float prefix = ceMeasurePrefixLogical(line, col);
    const float x = vp.textLeftPx + (prefix - static_cast<float>(m_scrollX)) * vp.scaleX;
    const float y = ceLineTopDevice(line, vp);
    float height = vp.lineHeightPx;
    if (getTextRenderer() && getFont()) {
        const int fh = getTextRenderer()->getFontHeight(getFont());
        if (fh > 0) height = static_cast<float>(fh);
    }
    RenderDevice* rd = getRenderDevice();
    if (!rd) return;
    rd->setDrawColor(m_textColor.getNormal());
    rd->fillRect(SRect(x, y, kCursorWidthLogical * vp.scaleX, height));
}

void CodeEditor::draw(void) {
    if (!m_visible) return;
    ceFlushLayoutDirty();
    syncCornerScrollBarInsets();
    ControlImpl::beforeDraw();
    RenderDevice* rd = getRenderDevice();
    if (!rd) return;
    const SRect drawRect = getDrawRect();
    if (drawRect.width <= 0.0f || drawRect.height <= 0.0f || m_lineHeight <= 0) {
        afterDraw();
        return;
    }
    CeViewport vp = ceComputeViewport();
    int startLine = ceVisibleStartLine(vp);
    int endLine = ceVisibleEndLine(vp);
    for (int i = startLine; i < endLine; ++i) ceEnsureLineWidth(i);
    const int maxWidth = ceGetMaxMeasuredWidth();
    if (maxWidth != m_ceLastHScrollMaxWidth) {
        updateHScrollBar();
        vp = ceComputeViewport();
        startLine = ceVisibleStartLine(vp);
        endLine = ceVisibleEndLine(vp);
        for (int i = startLine; i < endLine; ++i) ceEnsureLineWidth(i);
    }

    const SColor baseTextColor = m_textColor.getNormal();
    const float textOriginX = vp.textLeftPx - static_cast<float>(m_scrollX) * vp.scaleX;

    if (vp.viewWidthPx > 0.0f && vp.viewHeightPx > 0.0f) {
        rd->pushClipRect(SRect(vp.textLeftPx, vp.textTopPx, vp.viewWidthPx, vp.viewHeightPx));

        // 当前行高亮（聚焦且可见）
        if (m_focused && m_currentLineHighlight && m_currentLineBackground.alphaByte() != 0) {
            const int cursorLine = getCursorLayoutLine(m_cursorPosition);
            if (cursorLine >= startLine && cursorLine < endLine) {
                rd->setDrawColor(m_currentLineBackground);
                rd->fillRect(SRect(vp.textLeftPx, ceLineTopDevice(cursorLine, vp), vp.viewWidthPx, vp.lineHeightPx));
            }
        }

        // 选区背景
        if (!m_passwordMode && hasSelection()) {
            const int selStart = std::min(m_selectionStart, m_selectionEnd);
            const int selEnd = std::max(m_selectionStart, m_selectionEnd);
            if (selStart < selEnd) {
                for (int i = startLine; i < endLine; ++i) {
                    const int lstart = ceLineStart(i);
                    const int llen = ceLineLength(i);
                    const int lend = lstart + llen;
                    if (selEnd <= lstart || selStart >= lend || llen <= 0) continue;
                    const int a = std::max(selStart, lstart) - lstart;
                    const int b = std::min(selEnd, lend) - lstart;
                    if (a >= b) continue;
                    const float xa = ceMeasurePrefixLogical(i, a);
                    const float xb = ceMeasurePrefixLogical(i, b);
                    const float y = ceLineTopDevice(i, vp);
                    const float devXa = vp.textLeftPx + (xa - static_cast<float>(m_scrollX)) * vp.scaleX;
                    const float devXb = vp.textLeftPx + (xb - static_cast<float>(m_scrollX)) * vp.scaleX;
                    rd->setDrawColor(m_selectionBackground);
                    rd->fillRect(SRect(devXa, y, devXb - devXa, vp.lineHeightPx));
                }
            }
        }

        // token 文本
        for (int i = startLine; i < endLine; ++i) {
            ++m_cePerf.visibleLineDrawCount;
            const int llen = ceLineLength(i);
            if (llen <= 0) continue;
            const int lstart = ceLineStart(i);
            const float y = ceLineTopDevice(i, vp);
            if (m_passwordMode) {
                const std::string stars(static_cast<size_t>(llen), '*');
                ceDrawStringCached(stars, textOriginX, y, baseTextColor);
                continue;
            }
            ceDrawTextRuns(i, lstart, llen, vp, 0.0f, baseTextColor);
        }

        // 光标
        ceDrawCursor(vp, startLine, endLine);
        rd->popClipRect();
    }

    // gutter 背景/行号/边线
    ceDrawGutter(vp, startLine, endLine);

    // 滚动条
    if (m_hScrollBar && m_hScrollBar->getVisible()) m_hScrollBar->draw();
    if (m_vScrollBar && m_vScrollBar->getVisible()) {
        m_updatingScrollBar = true;
        m_vScrollBar->setValue(static_cast<float>(m_scrollY));
        m_updatingScrollBar = false;
        m_vScrollBar->draw();
    }

    afterDraw();
}

// ============================================================
// 事件处理（编辑/选区/IME/只读/滚动/焦点）
// ============================================================

bool CodeEditor::handleEvent(shared_ptr<Event> event) {
    if (!m_enable || !m_visible) return false;

    if (event->m_type == EventType::TextInput) {
        if (m_focused && !isReadOnly()) {
            std::string text(event->textInput.text);
            std::string filtered;
            filtered.reserve(text.size());
            for (char c : text) {
                if (c == '\r' || c == '\n') continue;
                if (static_cast<unsigned char>(c) < 0x20 && c != '\t') continue;
                filtered += c;
            }
            if (!filtered.empty()) {
                insertTextFromTyping(filtered);
            }
            ensureSelectionVisible();
            return true;
        }
        return false;
    }

    if (event->m_type == EventType::KeyDown && !m_focused) return false;

    const auto isMouseEvent = [&]() {
        return event->m_type == EventType::MouseDown || event->m_type == EventType::MouseUp ||
               event->m_type == EventType::MouseMove;
    };
    const auto mousePos = [&]() -> SPoint {
        switch (event->m_type) {
            case EventType::MouseMove: return SPoint(event->mousePos.x, event->mousePos.y);
            default: return SPoint(event->mouseButton.x, event->mouseButton.y);
        }
    };

    if (isMouseEvent()) {
        const SPoint pos = mousePos();
        if (m_vScrollBar && m_vScrollBar->getVisible()) {
            if (m_vScrollBar->isDragging() || m_vScrollBar->isContainsPoint(pos.x, pos.y)) {
                if (m_vScrollBar->handleEvent(event)) { breakUndoMergeGroup(); return true; }
            }
        }
        if (m_hScrollBar && m_hScrollBar->getVisible()) {
            if (m_hScrollBar->isDragging() || m_hScrollBar->isContainsPoint(pos.x, pos.y)) {
                if (m_hScrollBar->handleEvent(event)) { breakUndoMergeGroup(); return true; }
            }
        }
    }

    if (event->m_type == EventType::MouseDown && event->mouseButton.button == MouseButton::Left) {
        if (isContainsPoint(event->mouseButton.x, event->mouseButton.y)) {
            breakUndoMergeGroup();
            setFocused(true);
            const CeViewport vp = ceComputeViewport();
            const SRect drawRect = getDrawRect();
            const bool inGutter = m_showLineNumbers && vp.gutterPx > 0.0f &&
                event->mouseButton.x >= drawRect.left && event->mouseButton.x < drawRect.left + vp.gutterPx;
            if (inGutter) {
                m_isDragging = false;
                return true;
            }
            int line = 0, byteInLine = 0;
            ceHitTestText(event->mouseButton.x, event->mouseButton.y, line, byteInLine);
            const int targetPos = ceOffsetFromLineCol(line, byteInLine);
            KeyMod mod = getInputBackend() ? getInputBackend()->getModState() : KeyMod::None;
            const bool shiftPressed = isModSet(mod, KeyMod::Shift);
            if (shiftPressed) {
                if (!hasSelection()) m_selectionStart = m_cursorPosition;
                m_cursorPosition = targetPos;
                m_selectionEnd = targetPos;
            } else {
                m_cursorPosition = targetPos;
                clearSelection();
            }
            m_cursorVisible = true;
            m_cursorBlinkTime = 0;
            m_isDragging = true;
            m_dragStartPosition = targetPos;
            ensureCursorVisible();
            return true;
        }
        setFocused(false);
        return false;
    }

    if (event->m_type == EventType::MouseWheel) {
        if (!isContainsPoint(event->mouseWheel.x, event->mouseWheel.y)) return false;
        if (!m_vScrollBar || !m_vScrollBar->getVisible()) return false;
        const int scrollAmount = static_cast<int>(event->mouseWheel.scrollY * m_lineHeight * kScrollWheelLines);
        setScrollY(m_scrollY - scrollAmount);
        return true;
    }

    if (event->m_type == EventType::MouseMove) {
        if (m_focused && m_isDragging) {
            breakUndoMergeGroup();
            int line = 0, byteInLine = 0;
            ceHitTestText(event->mousePos.x, event->mousePos.y, line, byteInLine);
            const int targetPos = ceOffsetFromLineCol(line, byteInLine);
            m_cursorPosition = targetPos;
            m_selectionStart = m_dragStartPosition;
            m_selectionEnd = targetPos;
            if (m_selectionEnd < m_selectionStart) std::swap(m_selectionStart, m_selectionEnd);
            ensureCursorVisible();
            ensureCursorHorizontalVisible();
            return true;
        }
        return false;
    }

    if (event->m_type == EventType::MouseUp && event->mouseButton.button == MouseButton::Left) {
        m_isDragging = false;
        return false;
    }

    if (event->m_type == EventType::KeyDown) {
        const auto& key = event->keyEvent;
        const bool ctrlPressed = isModSet(key.mod, KeyMod::Ctrl);
        const bool shiftPressed = isModSet(key.mod, KeyMod::Shift);

        if (handleUndoRedoKey(key)) return true;

        if (ctrlPressed) {
            switch (key.keycode) {
                case KeyCode::A:
                    selectAll();
                    return true;
                case KeyCode::C:
                    copy();
                    return true;
                case KeyCode::V:
                    if (isReadOnly()) return true;
                    paste();
                    ensureCursorVisible();
                    ensureCursorHorizontalVisible();
                    return true;
                case KeyCode::X:
                    if (isReadOnly()) return true;
                    cut();
                    updateVScrollBar();
                    updateHScrollBar();
                    ensureCursorVisible();
                    ensureCursorHorizontalVisible();
                    return true;
                default:
                    break;
            }
        }

        if (key.keycode == KeyCode::Return || key.keycode == KeyCode::KPEnter) {
            if (!isUndoRedoAllowed()) return true;
            int start = m_cursorPosition;
            int removed = 0;
            if (hasSelection()) {
                start = std::min(m_selectionStart, m_selectionEnd);
                removed = std::max(m_selectionStart, m_selectionEnd) - start;
            }
            EditSelectionState after;
            after.cursor = after.selectionStart = after.selectionEnd = start + 1;
            if (removed == 1 && start >= 0 && start < static_cast<int>(m_text.size()) && m_text[start] == '\n') {
                commitSelectionOnly(after);
                return true;
            }
            TextEditHunk h;
            h.startBefore = start;
            h.startAfter = start;
            if (removed > 0) h.removed = m_text.substr(static_cast<size_t>(start), static_cast<size_t>(removed));
            h.inserted = "\n";
            commitTextEdit({ h }, after, TextEditMergeKind::None, false);
            return true;
        }

        if (key.keycode == KeyCode::Backspace) {
            if (isReadOnly()) return true;
            if (hasSelection()) {
                deleteSelectedText();
                return true;
            }
            if (m_cursorPosition <= 0) return true;
            int prevPos = m_cursorPosition - 1;
            const unsigned char c = static_cast<unsigned char>(m_text[prevPos]);
            if ((c & 0xC0) == 0x80) {
                bool foundLead = false;
                const int from = std::max(0, m_cursorPosition - 4);
                for (int p = m_cursorPosition - 2; p >= from; --p) {
                    const int len = ceUtf8SeqLen(m_text, static_cast<size_t>(p));
                    if (len > 1 && p + len == m_cursorPosition) {
                        prevPos = p;
                        foundLead = true;
                        break;
                    }
                }
                if (!foundLead) prevPos = m_cursorPosition - 1;
            }
            const int removedLen = m_cursorPosition - prevPos;
            EditSelectionState after;
            after.cursor = after.selectionStart = after.selectionEnd = prevPos;
            TextEditHunk h;
            h.startBefore = prevPos;
            h.startAfter = prevPos;
            h.removed = m_text.substr(static_cast<size_t>(prevPos), static_cast<size_t>(removedLen));
            TextEditMergeKind kind = TextEditMergeKind::None;
            bool mergeable = false;
            const int seq = ceUtf8SeqLen(m_text, static_cast<size_t>(prevPos));
            if ((removedLen == 1 && static_cast<unsigned char>(m_text[prevPos]) < 0x80) ||
                (seq >= 2 && seq == removedLen)) {
                kind = TextEditMergeKind::TypingBackspace;
                mergeable = true;
            }
            commitTextEdit({ h }, after, kind, mergeable);
            return true;
        }

        if (key.keycode == KeyCode::Del) {
            if (isReadOnly()) return true;
            if (hasSelection()) {
                deleteSelectedText();
                return true;
            }
            if (m_cursorPosition >= static_cast<int>(m_text.size())) return true;
            int charLen = ceUtf8SeqLen(m_text, static_cast<size_t>(m_cursorPosition));
            charLen = std::max(1, std::min(charLen, static_cast<int>(m_text.size()) - m_cursorPosition));
            TextEditHunk h;
            h.startBefore = m_cursorPosition;
            h.startAfter = m_cursorPosition;
            h.removed = m_text.substr(static_cast<size_t>(m_cursorPosition), static_cast<size_t>(charLen));
            EditSelectionState after;
            after.cursor = after.selectionStart = after.selectionEnd = m_cursorPosition;
            commitTextEdit({ h }, after, TextEditMergeKind::None, false);
            return true;
        }

        if (key.keycode == KeyCode::Left || key.keycode == KeyCode::Right ||
            key.keycode == KeyCode::Up || key.keycode == KeyCode::Down ||
            key.keycode == KeyCode::Home || key.keycode == KeyCode::End ||
            key.keycode == KeyCode::PageUp || key.keycode == KeyCode::PageDown) {
            breakUndoMergeGroup();
            const int oldPos = m_cursorPosition;
            int newPos = oldPos;
            int line = 0, col = 0;
            ceLineColFromOffset(oldPos, line, col);
            auto pixelXFor = [&](int targetLine, int targetCol) -> int {
                if (targetCol <= 0) return 0;
                const int len = ceLineLength(targetLine);
                const int c = std::min(targetCol, len);
                if (c <= 0) return 0;
                const int start = ceLineStart(targetLine);
                if (ceIsMonospaceShortcutFont() && ceIsAsciiSimple(m_text.data() + start, static_cast<size_t>(len))) {
                    const float cell = ceCellWidthLogical();
                    return static_cast<int>(std::lround(c * cell));
                }
                return static_cast<int>(std::lround(ceMeasureTextLogical(m_text.data() + start, static_cast<size_t>(c))));
            };
            auto byteIndexForX = [&](int targetLine, int pixelX) -> int {
                const int len = ceLineLength(targetLine);
                if (len <= 0) return 0;
                const int start = ceLineStart(targetLine);
                if (ceIsMonospaceShortcutFont() && ceIsAsciiSimple(m_text.data() + start, static_cast<size_t>(len))) {
                    const float cell = ceCellWidthLogical();
                    if (cell > 0.0f) {
                        int idx = static_cast<int>(std::lround(static_cast<float>(pixelX) / cell));
                        return clampInt(idx, 0, len);
                    }
                }
                float x = 0.0f;
                int bytePos = 0;
                while (bytePos < len) {
                    const int charLen = std::min(ceUtf8SeqLen(m_text, static_cast<size_t>(start + bytePos)), len - bytePos);
                    const float charW = ceMeasureTextLogical(m_text.data() + start + bytePos, static_cast<size_t>(charLen));
                    if (static_cast<float>(pixelX) < x + charW * 0.5f) return bytePos;
                    x += charW;
                    bytePos += charLen;
                }
                return len;
            };

            switch (key.keycode) {
                case KeyCode::Left: {
                    if (oldPos <= 0) return true;
                    int p = oldPos - 1;
                    const unsigned char c = static_cast<unsigned char>(m_text[p]);
                    if ((c & 0xC0) == 0x80) {
                        bool foundLead = false;
                        const int from = std::max(0, oldPos - 4);
                        for (int candidate = oldPos - 2; candidate >= from; --candidate) {
                            const int len = ceUtf8SeqLen(m_text, static_cast<size_t>(candidate));
                            if (len > 1 && candidate + len == oldPos) {
                                p = candidate;
                                foundLead = true;
                                break;
                            }
                        }
                        if (!foundLead) p = oldPos - 1;
                    }
                    newPos = p;
                    break;
                }
                case KeyCode::Right: {
                    if (oldPos >= static_cast<int>(m_text.size())) return true;
                    const int len = ceUtf8SeqLen(m_text, static_cast<size_t>(oldPos));
                    newPos = std::min(static_cast<int>(m_text.size()), oldPos + std::max(1, len));
                    break;
                }
                case KeyCode::Up:
                case KeyCode::Down:
                case KeyCode::PageUp:
                case KeyCode::PageDown: {
                    int delta = (key.keycode == KeyCode::Up) ? -1 : 1;
                    if (key.keycode == KeyCode::PageUp || key.keycode == KeyCode::PageDown) {
                        const CeViewport vp = ceComputeViewport();
                        const float viewHLogical = vp.viewHeightPx / (vp.scaleY > 0.0f ? vp.scaleY : 1.0f);
                        int linesPerPage = static_cast<int>(viewHLogical / static_cast<float>(std::max(1, m_lineHeight)));
                        if (linesPerPage < 1) linesPerPage = 1;
                        delta = (key.keycode == KeyCode::PageUp ? -linesPerPage : linesPerPage);
                    }
                    const int targetLine = clampInt(line + delta, 0, std::max(0, m_ceLineCount - 1));
                    if (targetLine == line) return true;
                    const int pixelX = pixelXFor(line, col);
                    const int targetCol = byteIndexForX(targetLine, pixelX);
                    newPos = ceOffsetFromLineCol(targetLine, targetCol);
                    break;
                }
                case KeyCode::Home:
                    newPos = ceLineStart(line);
                    break;
                case KeyCode::End:
                    newPos = ceLineStart(line) + ceLineLength(line);
                    break;
                default:
                    break;
            }
            ceMoveCursor(newPos, shiftPressed);
            ensureCursorVisible();
            ensureCursorHorizontalVisible();
            return true;
        }

        if (key.keycode == KeyCode::Tab && !ctrlPressed) {
            if (handleTabKey(shiftPressed)) return true;
        }
        // Tab/未处理键返回 false（保留焦点遍历）
        return false;
    }

    return false;
}

// ============================================================
// 属性系统
// ============================================================

int CodeEditor::setColorProperty(const char* prop, SColor color) {
    if (!prop) return 0;
    if (strcmp(prop, PropertyNames::kGutterBackground) == 0) { setGutterBackground(color); return 1; }
    if (strcmp(prop, PropertyNames::kGutterTextColor) == 0) { setGutterTextColor(color); return 1; }
    if (strcmp(prop, PropertyNames::kGutterBorderColor) == 0) { setGutterBorderColor(color); return 1; }
    if (strcmp(prop, PropertyNames::kCurrentLineBackground) == 0) { setCurrentLineBackground(color); return 1; }
    if (strcmp(prop, PropertyNames::kSelectionBackground) == 0) { setSelectionBackground(color); return 1; }
    return ControlImpl::setColorProperty(prop, color);
}

int CodeEditor::getColorProperty(const char* prop, SColor& out) {
    if (!prop) return 0;
    if (strcmp(prop, PropertyNames::kGutterBackground) == 0) { out = m_gutterBackground; return 1; }
    if (strcmp(prop, PropertyNames::kGutterTextColor) == 0) { out = m_gutterTextColor; return 1; }
    if (strcmp(prop, PropertyNames::kGutterBorderColor) == 0) { out = m_gutterBorderColor; return 1; }
    if (strcmp(prop, PropertyNames::kCurrentLineBackground) == 0) { out = m_currentLineBackground; return 1; }
    if (strcmp(prop, PropertyNames::kSelectionBackground) == 0) { out = m_selectionBackground; return 1; }
    return ControlImpl::getColorProperty(prop, out);
}

int CodeEditor::setBoolProperty(const char* prop, int value) {
    if (!prop) return 0;
    if (strcmp(prop, PropertyNames::kShowLineNumbers) == 0) { setShowLineNumbers(value != 0); return 1; }
    if (strcmp(prop, PropertyNames::kCurrentLineHighlight) == 0) { setCurrentLineHighlight(value != 0); return 1; }
    if (strcmp(prop, PropertyNames::kTabIndent) == 0) { setTabIndent(value != 0); return 1; }
    return EditBox::setBoolProperty(prop, value);
}

int CodeEditor::getBoolProperty(const char* prop, int& out) {
    if (!prop) return 0;
    if (strcmp(prop, PropertyNames::kShowLineNumbers) == 0) { out = m_showLineNumbers ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kCurrentLineHighlight) == 0) { out = m_currentLineHighlight ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kTabIndent) == 0) { out = m_tabIndent ? 1 : 0; return 1; }
    return EditBox::getBoolProperty(prop, out);
}

int CodeEditor::setFloatProperty(const char* prop, float value) {
    if (!prop) return 0;
    if (strcmp(prop, PropertyNames::kGutterWidth) == 0) { setGutterWidth(value); return 1; }
    if (strcmp(prop, PropertyNames::kGutterMinWidth) == 0) { setGutterMinWidth(value); return 1; }
    if (strcmp(prop, PropertyNames::kGutterPadding) == 0) { setGutterPadding(value); return 1; }
    if (strcmp(prop, PropertyNames::kGutterBorderWidth) == 0) { setGutterBorderWidth(value); return 1; }
    if (strcmp(prop, PropertyNames::kLineHeight) == 0) {
        const double d = static_cast<double>(value);
        if (!std::isfinite(d) || d < 1.0 || d > static_cast<double>(INT_MAX)) return 0;
        setLineHeight(static_cast<int>(std::lround(d)));
        return 1;
    }
    if (strcmp(prop, PropertyNames::kCornerRadius) == 0) {
        const int ok = EditBox::setFloatProperty(prop, value);
        if (ok) {
            updateVScrollBar();
            updateHScrollBar();
        }
        return ok;
    }
    return EditBox::setFloatProperty(prop, value);
}

int CodeEditor::getFloatProperty(const char* prop, float& out) {
    if (!prop) return 0;
    if (strcmp(prop, PropertyNames::kGutterWidth) == 0) { out = m_gutterWidthProperty; return 1; }
    if (strcmp(prop, PropertyNames::kGutterMinWidth) == 0) { out = m_gutterMinWidth; return 1; }
    if (strcmp(prop, PropertyNames::kGutterPadding) == 0) { out = m_gutterPadding; return 1; }
    if (strcmp(prop, PropertyNames::kGutterBorderWidth) == 0) { out = m_gutterBorderWidth; return 1; }
    if (strcmp(prop, PropertyNames::kLineHeight) == 0) { out = static_cast<float>(m_lineHeight); return 1; }
    return EditBox::getFloatProperty(prop, out);
}

int CodeEditor::setIntProperty(const char* prop, int value) {
    if (!prop) return 0;
    if (strcmp(prop, PropertyNames::kLineHeight) == 0) {
        if (value < 1) return 0;
        setLineHeight(value);
        return 1;
    }
    if (strcmp(prop, PropertyNames::kScrollX) == 0) { setScrollX(value); return 1; }
    if (strcmp(prop, PropertyNames::kScrollY) == 0) { setScrollY(value); return 1; }
    if (strcmp(prop, PropertyNames::kTabWidth) == 0) { return setTabWidth(value) ? 1 : 0; }
    return EditBox::setIntProperty(prop, value);
}

int CodeEditor::getIntProperty(const char* prop, int& out) {
    if (!prop) return 0;
    if (strcmp(prop, PropertyNames::kLineHeight) == 0) { out = m_lineHeight; return 1; }
    if (strcmp(prop, PropertyNames::kScrollX) == 0) { out = m_scrollX; return 1; }
    if (strcmp(prop, PropertyNames::kScrollY) == 0) { out = m_scrollY; return 1; }
    if (strcmp(prop, PropertyNames::kTabWidth) == 0) { out = m_tabWidth; return 1; }
    return EditBox::getIntProperty(prop, out);
}

// ============================================================
// 测试计数
// ============================================================

void CodeEditor::resetPerfCountersForTest() {
    const int64_t stored = static_cast<int64_t>(m_styleSpans.size());
    const int64_t entries = static_cast<int64_t>(m_backendTextCache.size());
    m_cePerf = CodeEditorPerfCounters();
    m_cePerf.styleSpanStored = stored;
    m_cePerf.backendTextCacheEntries = entries;
}
