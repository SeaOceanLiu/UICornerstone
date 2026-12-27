// 由AI(MinMax V2.5)生成，可能不完整或有错误，请自行检查和修改
#define NOMINMAX
#include "EditBox.h"
#include <iostream>
#include "MainWindow.h"
#include "EventQueue.h"
#include "PropertyNames.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <climits>
#include <utility>

struct EditBox::HistoryState {
    std::deque<TextEditEntry> undoStack;
    std::vector<TextEditEntry> redoStack;
    int cursor = 0;
    int selectionStart = 0;
    int selectionEnd = 0;
    size_t textBytes = 0;
    uint64_t fingerprint = 0;
};

namespace {
uint64_t editUndoFingerprint(const std::string& text) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : text) { h ^= c; h *= 1099511628211ULL; }
    h ^= static_cast<uint64_t>(text.size());
    h *= 1099511628211ULL;
    return h;
}
int editStrictUtf8SeqLen(const std::string& text, size_t pos, size_t lineEnd) {
    const size_t size = std::min(text.size(), lineEnd);
    if (pos >= size) return 1;
    const unsigned char c = static_cast<unsigned char>(text[pos]);
    auto isCont = [&](size_t idx) -> bool {
        if (idx >= size) return false;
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
bool editIsSingleCodepoint(const std::string& text) {
    if (text.empty()) return false;
    if (text.size() == 1) return static_cast<unsigned char>(text[0]) < 0x80;
    const int len = editStrictUtf8SeqLen(text, 0, text.size());
    return len >= 2 && static_cast<size_t>(len) == text.size();
}
}
namespace {
int quantizedEditFontPixelSize(int baseSize, float scale) {
    if (!std::isfinite(scale) || scale <= 0.0f) return 1;
    const double px = static_cast<double>(baseSize) * static_cast<double>(scale);
    if (!std::isfinite(px) || px > 1000000.0) return 1;
    long long v = std::llround(px);
    if (v < 1) v = 1;
    return static_cast<int>(v);
}
}

size_t EditBox::entryBudgetFor(const TextEditEntry& e) {
    size_t b = kUndoEntryMetadataBytes;
    for (const auto& h : e.hunks) b += kUndoHunkMetadataBytes + h.removed.size() + h.inserted.size();
    return b;
}
size_t EditBox::stackBudgetFor(const std::deque<TextEditEntry>& a,
                               const std::vector<TextEditEntry>& b) {
    size_t total = 0;
    for (const auto& e : a) total += entryBudgetFor(e);
    for (const auto& e : b) total += entryBudgetFor(e);
    return total;
}
EditBox::EditSelectionState EditBox::clampSelectionFor(EditSelectionState st, int size) {
    if (size < 0) size = 0;
    st.cursor = std::max(0, std::min(st.cursor, size));
    st.selectionStart = std::max(0, std::min(st.selectionStart, size));
    st.selectionEnd = std::max(0, std::min(st.selectionEnd, size));
    return st;
}
EditBox::EditBox(Control *parent, SRect rect, float xScale, float yScale)
    : ControlImpl(parent, xScale, yScale)
    , m_cursorPosition(0)
    , m_selectionStart(0)
    , m_selectionEnd(0)
    , m_passwordMode(false)
    , m_passwordChar('*')
    , m_cursorBlinkTime(0)
    , m_cursorVisible(true)
    , m_shiftPressed(false)
    , m_ctrlPressed(false)
    , m_isDragging(false)
    , m_dragStartPosition(0)
    , m_textOffsetX(8.0f)
    , m_textOffsetY(0)
    , m_font(nullptr)
    , m_fontSize(16)
    , m_fontName(FontName::HarmonyOS_Sans_SC_Regular)
    , m_focusWatcherRegistered(false)
    , m_AlignmentMode(AlignmentMode::AM_MID_LEFT)
    , m_fontScaleDirty(false)
{
    m_ctlType = ControlType::EditBox;
    m_id = 0;
    m_visible = true;
    m_enable = true;
    m_isBorderVisible = true;
    m_isTransparent = false;
    m_state = ControlState::Normal;

    setRect(rect);

    m_margin = Margin(8.0f, 4.0f, 8.0f, 4.0f);

    setFocusable(true);

    if (GET_CONTEXT != nullptr) loadFontInternal();  // 两阶段：挂树后由 create() 加载
    updateTextOffset();

    InputBackend* ib = getInputBackend();
    if (ib) ib->startTextInput();
}

EditBox::~EditBox() {
}

void EditBox::create() {
    if (m_isCreated) return;
    if (GET_CONTEXT == nullptr) return;  // 未挂入实例上下文：延迟创建（字体依赖 context）

    ControlImpl::create();
    m_fontLoadPending = true;
    m_fontRetryBlocked = false;
    loadFontInternal();
    if (m_font) {
        m_fontLoadPending = false;
        m_fontRetryBlocked = false;
    } else if (getTextRenderer() && getResourceProvider()) {
        // provider 已就绪但加载失败：永久失败闸门，等待显式字体/尺寸变更再试
        m_fontLoadPending = false;
        m_fontRetryBlocked = true;
    }
    updateTextOffset();
    m_fontScaleDirty = false;
    // 激活文本输入：构造时可能无 context（未挂树）导致构造中的 startTextInput 未执行，
    // 挂树后 create() 由 setContext→recreate() 重跑，在此补齐
    InputBackend* ib = getInputBackend();
    if (ib) ib->startTextInput();
}

void EditBox::loadFontInternal() {
    if (GET_CONTEXT == nullptr) return;  // 两阶段：挂树后由 create() 加载
    ResourceProvider* provider = getResourceProvider();
    if (provider == nullptr) {
        printf("EditBox::loadFontInternal: No resource provider\n");
        return;
    }

    m_fontData = provider->readFile(ConstDef::fontFiles.at(m_fontName));
    if (m_fontData == nullptr || m_fontData->empty()) {
        printf("EditBox::loadFontInternal: Failed to load font\n");
        return;
    }

    int scaledFontSize = quantizedEditFontPixelSize(m_fontSize, getScaleXX());
    ++m_fontLoadCount;
    m_font = getTextRenderer()->loadFontFromMemoryWithText(m_fontData->data(), m_fontData->size(), scaledFontSize, m_text);
    m_loadedFontPixelSize = m_font ? scaledFontSize : -1;
    if (!m_font) {
        printf("Failed to load font for EditBox\n");
    }
}

int EditBox::getCurrentFontPixelSize() const {
    return quantizedEditFontPixelSize(m_fontSize, m_xxScale);
}

bool EditBox::isFontLoadedForCurrentScale() const {
    return m_font && m_loadedFontPixelSize == getCurrentFontPixelSize();
}

bool EditBox::ensureFontLoadedForCurrentScale() {
    const int wanted = getCurrentFontPixelSize();
    if (m_font && m_loadedFontPixelSize == wanted) {
        m_fontLoadPending = false;
        m_fontRetryBlocked = false;
        return true;
    }
    // 渲染器/provider 尚未就绪：保持 pending（不置失败闸门），资源就绪后重试
    if (GET_CONTEXT == nullptr || getTextRenderer() == nullptr || getResourceProvider() == nullptr) {
        m_fontLoadPending = true;
        m_fontRetryBlocked = false;
        return false;
    }
    if (m_fontRetryBlocked) {
        m_fontLoadPending = false;
        return false;
    }
    m_fontLoadPending = false;
    loadFontInternal();
    if (m_font && m_loadedFontPixelSize == wanted) {
        m_fontLoadPending = false;
        m_fontRetryBlocked = false;
        return true;
    }
    // provider 已就绪但加载失败：保留既有失败闸门，直到字体/字号变更或缩放刷新重置
    m_fontLoadPending = false;
    m_fontRetryBlocked = true;
    return false;
}

std::string EditBox::getDisplayText() const {
    if (m_passwordMode && !m_text.empty()) {
        return std::string(m_text.length(), m_passwordChar);
    }
    return m_text;
}

int EditBox::getUtf8CharLength(unsigned char c) {
    if ((c & 0x80) == 0) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

std::string EditBox::getUtf8Substr(const std::string& str, int startByte, int byteCount) const {
    if (startByte < 0 || startByte >= (int)str.length()) return "";
    if (byteCount <= 0) return "";

    while (startByte > 0 && (str[startByte] & 0xC0) == 0x80) {
        startByte--;
    }

    int endByte = startByte;
    int remaining = byteCount;
    while (remaining > 0 && endByte < (int)str.length()) {
        int charLen = getUtf8CharLength((unsigned char)str[endByte]);
        if (endByte + charLen > startByte + byteCount) break;
        endByte += charLen;
        remaining -= charLen;
    }

    return str.substr(startByte, endByte - startByte);
}

float EditBox::getTextWidth(const std::string& text) {
    if (!m_font || text.empty()) return 0;

    SSize size = getTextRenderer()->measureText(m_font.get(), text);
    return size.width;
}

int EditBox::getCursorFromPosition(float x) {
    std::string displayText = getDisplayText();
    float textX = m_textOffsetX;

    int bestOffset = 0;
    float bestDist = 99999.0f;

    for (int i = 0; i <= (int)displayText.length(); ) {
        std::string prefix = getUtf8Substr(displayText, 0, i);
        float charX = textX + getTextWidth(prefix);
        float dist = std::abs(x - charX);

        if (dist < bestDist) {
            bestDist = dist;
            bestOffset = i;
        }

        if (i >= (int)displayText.length()) break;

        int charLen = getUtf8CharLength((unsigned char)displayText[i]);
        i += charLen;
    }

    return bestOffset;
}

void EditBox::ensureTextOffset() {
    // 字体延迟加载：只在显式变更置 pending；provider 就绪后最多尝试一次，失败闸门阻止逐帧重试。
    if (!m_font && m_fontLoadPending && !m_fontRetryBlocked &&
        getTextRenderer() && getResourceProvider()) {
        loadFontInternal();
        if (m_font) {
            m_fontLoadPending = false;
            m_fontRetryBlocked = false;
        } else {
            m_fontLoadPending = false;
            m_fontRetryBlocked = true;
            fprintf(stderr, "EditBox: font load failed; retry blocked until font/size change\n");
        }
    }
    SRect dr = getContentDrawRect();
    float fh = (getTextRenderer() && getFont())
        ? (float)getTextRenderer()->getFontHeight(getFont())
        : m_fontSize * getScaleYY();
    if (fh != m_offsetFontHeight || dr.width != m_offsetDrawWidth ||
        dr.height != m_offsetDrawHeight || getFont() != m_offsetFont)
        updateTextOffset();
}

float EditBox::getCursorX(int cursorPos) {
    std::string displayText = getDisplayText();
    std::string prefix = getUtf8Substr(displayText, 0, cursorPos);
    return m_textOffsetX + getTextWidth(prefix);
}

void EditBox::updateTextOffset() {
    SRect rect = getRect();
    SRect drawRect = getContentDrawRect();
    float scaleX = getScaleXX();
    float scaleY = getScaleYY();
    float fontHeight = (getTextRenderer() && getFont())
        ? (float)getTextRenderer()->getFontHeight(getFont()) : m_fontSize * scaleY;
    m_textOffsetY = (drawRect.height - fontHeight) / 2.0f;
    // 垂直签名先写入，避免后续横向 early-return 导致签名不更新
    m_offsetFontHeight = fontHeight;
    m_offsetDrawWidth = drawRect.width;
    m_offsetDrawHeight = drawRect.height;
    m_offsetFont = getFont();

    float textWidth = getTextWidth(getDisplayText());
    float visibleWidth = drawRect.width - (m_margin.left + m_margin.right) * scaleX;
    float margin = m_margin.left * scaleX;

    if (textWidth <= visibleWidth) {
        m_textOffsetX = margin;
        return;
    }

    std::string textBeforeCursor = getUtf8Substr(getDisplayText(), 0, m_cursorPosition);
    float cursorPixelX = getTextWidth(textBeforeCursor);

    float minVisibleX = margin;
    float maxVisibleX = visibleWidth - margin;
    float cursorDisplayX = cursorPixelX + m_textOffsetX;

    if (cursorDisplayX >= minVisibleX && cursorDisplayX <= maxVisibleX) {
        return;
    }

    if (cursorDisplayX > maxVisibleX) {
        float targetOffset = cursorPixelX - maxVisibleX + margin;
        float maxOffset = textWidth - visibleWidth + margin;
        if (targetOffset > maxOffset) targetOffset = maxOffset;
        m_textOffsetX = margin - targetOffset;
    } else if (cursorDisplayX < minVisibleX) {
        m_textOffsetX = margin - cursorPixelX;
    }

    if (m_textOffsetX > margin) m_textOffsetX = margin;
    float minOffset = margin - (textWidth - visibleWidth);
    if (m_textOffsetX < minOffset) m_textOffsetX = minOffset;
}

void EditBox::insertText(const std::string& text) {
    commitInsertText(text, false);
}

void EditBox::deleteSelectedText() {
    if (!isUndoRedoAllowed()) return;
    if (!hasSelection()) return;
    int start = std::min(m_selectionStart, m_selectionEnd);
    int endVal = std::max(m_selectionStart, m_selectionEnd);
    TextEditHunk h;
    h.startBefore = start;
    h.startAfter = start;
    h.removed = m_text.substr(static_cast<size_t>(start), static_cast<size_t>(endVal - start));
    EditSelectionState after;
    after.cursor = after.selectionStart = after.selectionEnd = start;
    commitTextEdit({ h }, after, TextEditMergeKind::None, false);
}

void EditBox::clearUndoHistory() {
    m_undoStack.clear();
    m_redoStack.clear();
    m_undoBytes = 0;
    m_mergeOpen = false;
}

bool EditBox::isUndoRedoAllowed() const {
    return m_enable && m_visible && isUndoRedoAllowedByMode();
}

bool EditBox::canUndo() const {
    return isUndoRedoAllowed() && !m_undoStack.empty();
}

bool EditBox::canRedo() const {
    return isUndoRedoAllowed() && !m_redoStack.empty();
}

void EditBox::breakUndoMergeGroup() { m_mergeOpen = false; }

int EditBox::getStrictUtf8SeqLen(const std::string& text, size_t pos, size_t lineEnd) {
    return editStrictUtf8SeqLen(text, pos, lineEnd);
}

void EditBox::commitSelectionOnly(const EditSelectionState& after) {
    EditSelectionState st = clampSelectionFor(after, static_cast<int>(m_text.size()));
    m_cursorPosition = st.cursor;
    m_selectionStart = st.selectionStart;
    m_selectionEnd = st.selectionEnd;
    ensureSelectionVisible();
    breakUndoMergeGroup();
}

void EditBox::ensureSelectionVisible() { updateTextOffset(); }

void EditBox::notifyTextChangedOnce() {
    if (m_onTextChanged) m_onTextChanged(getThis(), m_text);
    fireCCallback(PropertyNames::kEventTextChanged, CCallbackData::String, m_text.c_str());
}

void EditBox::applyTextHunksToModel(const std::vector<TextEditHunk>& hunks, bool undo) {
    for (auto it = hunks.rbegin(); it != hunks.rend(); ++it) {
        const TextEditHunk& h = *it;
        if (undo) {
            const int start = h.startAfter;
            const int len = static_cast<int>(h.inserted.size());
            if (start < 0 || start > static_cast<int>(m_text.size()) ||
                start + len > static_cast<int>(m_text.size())) continue;
            m_text.replace(static_cast<size_t>(start), static_cast<size_t>(len), h.removed);
        } else {
            const int start = h.startBefore;
            const int len = static_cast<int>(h.removed.size());
            if (start < 0 || start > static_cast<int>(m_text.size()) ||
                start + len > static_cast<int>(m_text.size())) continue;
            m_text.replace(static_cast<size_t>(start), static_cast<size_t>(len), h.inserted);
        }
    }
    loadFontInternal();
    updateTextOffset();
}

bool EditBox::commitInsertText(const std::string& text, bool typing) {
    if (!isUndoRedoAllowed()) return false;
    const int size = static_cast<int>(m_text.size());
    const bool selected = hasSelection();
    int low = selected ? std::min(m_selectionStart, m_selectionEnd) : m_cursorPosition;
    int high = selected ? std::max(m_selectionStart, m_selectionEnd) : low;
    low = std::max(0, std::min(low, size));
    high = std::max(low, std::min(high, size));
    if (text.empty()) {
        if (typing || low == high) return false;
        TextEditHunk h;
        h.startBefore = low;
        h.startAfter = low;
        h.removed = m_text.substr(static_cast<size_t>(low), static_cast<size_t>(high - low));
        EditSelectionState after;
        after.cursor = after.selectionStart = after.selectionEnd = low;
        return commitTextEdit({ h }, after, TextEditMergeKind::None, false);
    }
    if (high > low) {
        const std::string selectedText = m_text.substr(static_cast<size_t>(low), static_cast<size_t>(high - low));
        if (selectedText == text) {
            EditSelectionState after;
            after.cursor = after.selectionStart = after.selectionEnd = low + static_cast<int>(text.size());
            commitSelectionOnly(after);
            return true;
        }
    }
    TextEditHunk h;
    h.startBefore = low;
    h.startAfter = low;
    if (high > low) h.removed = m_text.substr(static_cast<size_t>(low), static_cast<size_t>(high - low));
    h.inserted = text;
    EditSelectionState after;
    after.cursor = after.selectionStart = after.selectionEnd = low + static_cast<int>(text.size());
    TextEditMergeKind kind = TextEditMergeKind::None;
    bool mergeable = false;
    if (typing && high == low && editIsSingleCodepoint(text)) {
        kind = TextEditMergeKind::TypingInsert;
        mergeable = true;
    }
    return commitTextEdit({ h }, after, kind, mergeable);
}

bool EditBox::commitTextEdit(std::vector<TextEditHunk> hunks, const EditSelectionState& after,
                             TextEditMergeKind mergeKind, bool mergeable) {
    if (!isUndoRedoAllowed()) return false;
    if (hunks.empty()) return false;
    std::stable_sort(hunks.begin(), hunks.end(), [](const TextEditHunk& a, const TextEditHunk& b) {
        return a.startBefore < b.startBefore;
    });
    std::vector<TextEditHunk> filtered;
    int prevEnd = 0;
    const int sizeBefore = static_cast<int>(m_text.size());
    for (auto& h : hunks) {
        if (h.startBefore < 0 || h.startBefore > sizeBefore) return false;
        const int end = h.startBefore + static_cast<int>(h.removed.size());
        if (end < h.startBefore || end > sizeBefore) return false;
        if (h.startBefore < prevEnd) return false;
        if (m_text.compare(static_cast<size_t>(h.startBefore), h.removed.size(), h.removed) != 0) return false;
        prevEnd = end;
        if (h.removed == h.inserted) continue;
        filtered.push_back(std::move(h));
    }
    if (filtered.empty()) return false;
    int prefixDelta = 0;
    for (auto& h : filtered) {
        h.startAfter = h.startBefore + prefixDelta;
        prefixDelta += static_cast<int>(h.inserted.size()) - static_cast<int>(h.removed.size());
    }
    const EditSelectionState before{ m_cursorPosition, m_selectionStart, m_selectionEnd };
    applyTextHunksToModel(filtered, false);
    EditSelectionState afterClamped = clampSelectionFor(after, static_cast<int>(m_text.size()));
    m_cursorPosition = afterClamped.cursor;
    m_selectionStart = afterClamped.selectionStart;
    m_selectionEnd = afterClamped.selectionEnd;
    ensureSelectionVisible();

    TextEditEntry entry;
    entry.hunks = std::move(filtered);
    entry.before = before;
    entry.after = afterClamped;
    entry.mergeKind = mergeKind;
    entry.mergeable = mergeable;

    m_redoStack.clear();
    bool merged = false;
    if (mergeable && m_mergeOpen && mergeKind != TextEditMergeKind::None && !m_undoStack.empty()) {
        TextEditEntry& top = m_undoStack.back();
        const bool stateMatches = entry.before.cursor == top.after.cursor &&
                                  entry.before.selectionStart == top.after.selectionStart &&
                                  entry.before.selectionEnd == top.after.selectionEnd;
        if (stateMatches && top.mergeable && top.mergeKind == mergeKind &&
            top.hunks.size() == 1 && entry.hunks.size() == 1) {
            if (mergeKind == TextEditMergeKind::TypingInsert &&
                top.hunks[0].removed.empty() && !top.hunks[0].inserted.empty() &&
                entry.hunks[0].removed.empty() && !entry.hunks[0].inserted.empty() &&
                entry.hunks[0].startBefore == top.hunks[0].startBefore + static_cast<int>(top.hunks[0].inserted.size())) {
                top.hunks[0].inserted += entry.hunks[0].inserted;
                top.after = entry.after;
                merged = true;
            } else if (mergeKind == TextEditMergeKind::TypingBackspace &&
                       !top.hunks[0].removed.empty() && top.hunks[0].inserted.empty() &&
                       !entry.hunks[0].removed.empty() && entry.hunks[0].inserted.empty() &&
                       entry.hunks[0].startBefore + static_cast<int>(entry.hunks[0].removed.size()) == top.hunks[0].startBefore) {
                top.hunks[0].removed = entry.hunks[0].removed + top.hunks[0].removed;
                top.hunks[0].startBefore = entry.hunks[0].startBefore;
                top.hunks[0].startAfter = entry.hunks[0].startBefore;
                top.after = entry.after;
                merged = true;
            }
        }
    }
    if (!merged) {
        m_undoStack.push_back(std::move(entry));
        m_mergeOpen = mergeable && mergeKind != TextEditMergeKind::None;
    } else {
        m_mergeOpen = true;
    }
    m_undoBytes = stackBudgetFor(m_undoStack, m_redoStack);
    if (!m_undoStack.empty() && entryBudgetFor(m_undoStack.back()) > kUndoMaxBytes) {
        clearUndoHistory();
    } else {
        while (static_cast<int>(m_undoStack.size() + m_redoStack.size()) > kUndoMaxSteps ||
               m_undoBytes > kUndoMaxBytes) {
            if (m_undoStack.empty()) break;
            m_undoStack.pop_front();
            m_undoBytes = stackBudgetFor(m_undoStack, m_redoStack);
        }
        if (m_undoBytes > kUndoMaxBytes) clearUndoHistory();
    }
    notifyTextChangedOnce();
    return true;
}

bool EditBox::undo() {
    if (!isUndoRedoAllowed() || m_inUndoRedo || m_undoStack.empty()) return false;
    m_inUndoRedo = true;
    struct Guard { bool& v; ~Guard() { v = false; } } guard{ m_inUndoRedo };
    const TextEditEntry& top = m_undoStack.back();
    for (const auto& h : top.hunks) {
        const int pos = h.startAfter;
        if (pos < 0 || pos > static_cast<int>(m_text.size()) ||
            pos + static_cast<int>(h.inserted.size()) > static_cast<int>(m_text.size()) ||
            m_text.compare(static_cast<size_t>(pos), h.inserted.size(), h.inserted) != 0) {
            clearUndoHistory();
            return false;
        }
    }
    TextEditEntry entry = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    applyTextHunksToModel(entry.hunks, true);
    EditSelectionState st = clampSelectionFor(entry.before, static_cast<int>(m_text.size()));
    m_cursorPosition = st.cursor;
    m_selectionStart = st.selectionStart;
    m_selectionEnd = st.selectionEnd;
    ensureSelectionVisible();
    m_redoStack.push_back(std::move(entry));
    m_undoBytes = stackBudgetFor(m_undoStack, m_redoStack);
    m_mergeOpen = false;
    notifyTextChangedOnce();
    return true;
}

bool EditBox::redo() {
    if (!isUndoRedoAllowed() || m_inUndoRedo || m_redoStack.empty()) return false;
    m_inUndoRedo = true;
    struct Guard { bool& v; ~Guard() { v = false; } } guard{ m_inUndoRedo };
    const TextEditEntry& top = m_redoStack.back();
    for (const auto& h : top.hunks) {
        const int pos = h.startBefore;
        if (pos < 0 || pos > static_cast<int>(m_text.size()) ||
            pos + static_cast<int>(h.removed.size()) > static_cast<int>(m_text.size()) ||
            m_text.compare(static_cast<size_t>(pos), h.removed.size(), h.removed) != 0) {
            clearUndoHistory();
            return false;
        }
    }
    TextEditEntry entry = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    applyTextHunksToModel(entry.hunks, false);
    EditSelectionState st = clampSelectionFor(entry.after, static_cast<int>(m_text.size()));
    m_cursorPosition = st.cursor;
    m_selectionStart = st.selectionStart;
    m_selectionEnd = st.selectionEnd;
    ensureSelectionVisible();
    m_undoStack.push_back(std::move(entry));
    m_undoBytes = stackBudgetFor(m_undoStack, m_redoStack);
    m_mergeOpen = false;
    notifyTextChangedOnce();
    return true;
}

EditBox::HistoryStatePtr EditBox::saveHistoryState() const {
    auto state = std::make_shared<HistoryState>();
    state->undoStack = m_undoStack;
    state->redoStack = m_redoStack;
    state->cursor = m_cursorPosition;
    state->selectionStart = m_selectionStart;
    state->selectionEnd = m_selectionEnd;
    state->textBytes = m_text.size();
    state->fingerprint = editUndoFingerprint(m_text);
    return state;
}

bool EditBox::validateHistoryState(const HistoryState& state) const {
    if (state.textBytes != m_text.size() || state.textBytes > static_cast<size_t>(INT_MAX)) return false;
    if (state.undoStack.size() + state.redoStack.size() > static_cast<size_t>(kUndoMaxSteps)) return false;
    const int64_t currentSize = static_cast<int64_t>(state.textBytes);
    auto validSel = [](const EditSelectionState& st, int64_t size) -> bool {
        return st.cursor >= 0 && st.selectionStart >= 0 && st.selectionEnd >= 0 &&
               static_cast<int64_t>(st.cursor) <= size &&
               static_cast<int64_t>(st.selectionStart) <= size &&
               static_cast<int64_t>(st.selectionEnd) <= size;
    };
    if (!validSel(EditSelectionState{ state.cursor, state.selectionStart, state.selectionEnd }, currentSize))
        return false;
    size_t totalBudget = 0;
    // 每条目校验使用其自身 before-list/after-list 文本长度与选区边界；按栈链从当前文本尺寸推导
    auto validateEntry = [&](const TextEditEntry& e, int64_t beforeSize, int64_t afterSize) -> bool {
        if (e.mergeKind != TextEditMergeKind::None && e.mergeKind != TextEditMergeKind::TypingInsert &&
            e.mergeKind != TextEditMergeKind::TypingBackspace) return false;
        if (e.hunks.empty()) return false;
        if (beforeSize < 0 || beforeSize > static_cast<int64_t>(kUndoMaxBytes) + currentSize) return false;
        if (afterSize < 0 || afterSize > static_cast<int64_t>(kUndoMaxBytes) + currentSize) return false;
        int64_t prevEnd = 0;
        int64_t prevAfterEnd = 0;
        int64_t prefixDelta = 0;
        size_t bytes = kUndoEntryMetadataBytes;
        for (const TextEditHunk& h : e.hunks) {
            const int64_t removedLen = static_cast<int64_t>(h.removed.size());
            const int64_t insertedLen = static_cast<int64_t>(h.inserted.size());
            if (h.startBefore < 0 || h.startAfter < 0) return false;
            if (h.startBefore < prevEnd) return false;
            if (h.startBefore > INT_MAX - removedLen) return false;
            if (static_cast<int64_t>(h.startBefore) + removedLen > beforeSize) return false;
            if (static_cast<int64_t>(h.startAfter) != static_cast<int64_t>(h.startBefore) + prefixDelta) return false;
            if (h.startAfter > INT_MAX - insertedLen) return false;
            if (static_cast<int64_t>(h.startAfter) + insertedLen > afterSize) return false;
            if (h.startAfter < prevAfterEnd) return false;
            prevEnd = static_cast<int64_t>(h.startBefore) + removedLen;
            prevAfterEnd = static_cast<int64_t>(h.startAfter) + insertedLen;
            prefixDelta += insertedLen - removedLen;
            if (prefixDelta > INT_MAX || prefixDelta < -INT_MAX) return false;
            if (bytes > kUndoMaxBytes) return false;
            bytes += kUndoHunkMetadataBytes + h.removed.size() + h.inserted.size();
            if (bytes > kUndoMaxBytes) return false;
        }
        if (beforeSize + prefixDelta != afterSize) return false;
        totalBudget += bytes;
        if (totalBudget > kUndoMaxBytes) return false;
        return validSel(e.before, beforeSize) && validSel(e.after, afterSize);
    };
    // undo 栈：back 为最新条目，其 afterSize 对应当前文本；向前逐条推导 beforeSize/afterSize
    int64_t undoAfter = currentSize;
    for (auto it = state.undoStack.rbegin(); it != state.undoStack.rend(); ++it) {
        const TextEditEntry& e = *it;
        int64_t delta = 0;
        for (const TextEditHunk& h : e.hunks) delta += static_cast<int64_t>(h.inserted.size()) - static_cast<int64_t>(h.removed.size());
        if (delta > INT_MAX || delta < -INT_MAX) return false;
        const int64_t undoBefore = undoAfter - delta;
        if (undoBefore < 0) return false;
        if (!validateEntry(e, undoBefore, undoAfter)) return false;
        undoAfter = undoBefore;
    }
    // redo 栈：back 为下一次重做条目，其 beforeSize 对应当前文本；向前推导
    int64_t redoBefore = currentSize;
    for (auto it = state.redoStack.rbegin(); it != state.redoStack.rend(); ++it) {
        const TextEditEntry& e = *it;
        int64_t delta = 0;
        for (const TextEditHunk& h : e.hunks) delta += static_cast<int64_t>(h.inserted.size()) - static_cast<int64_t>(h.removed.size());
        if (delta > INT_MAX || delta < -INT_MAX) return false;
        const int64_t redoAfter = redoBefore + delta;
        if (redoAfter < 0) return false;
        if (!validateEntry(e, redoBefore, redoAfter)) return false;
        redoBefore = redoAfter;
    }
    return totalBudget <= kUndoMaxBytes;
}

bool EditBox::restoreHistoryState(const HistoryStatePtr& state) {
    if (!state) return false;
    if (state->textBytes != m_text.size() || state->fingerprint != editUndoFingerprint(m_text)) return false;
    if (!validateHistoryState(*state)) return false;
    m_undoStack = state->undoStack;
    m_redoStack = state->redoStack;
    m_undoBytes = stackBudgetFor(m_undoStack, m_redoStack);
    m_mergeOpen = false;
    const int size = static_cast<int>(m_text.size());
    m_cursorPosition = std::max(0, std::min(state->cursor, size));
    m_selectionStart = std::max(0, std::min(state->selectionStart, size));
    m_selectionEnd = std::max(0, std::min(state->selectionEnd, size));
    ensureSelectionVisible();
    return true;
}

bool EditBox::handleUndoRedoKey(const EventKey& key) {
    if (!isModSet(key.mod, KeyMod::Ctrl)) return false;
    if (isModSet(key.mod, KeyMod::Alt) || isModSet(key.mod, KeyMod::Gui)) return false;
    const bool shift = isModSet(key.mod, KeyMod::Shift);
    if (key.keycode == KeyCode::Z) {
        if (!isUndoRedoAllowed()) return false;
        if (shift) redo(); else undo();
        return true;
    }
    if (key.keycode == KeyCode::Y) {
        if (shift) return false;
        if (!isUndoRedoAllowed()) return false;
        redo();
        return true;
    }
    return false;
}

void EditBox::update(void) {
    if (!getEnable()) return;   // enable 守卫（同 Label/Panel；ComboBox/TextArea/NumericUpDown 继承受益）
    if (m_visible && (m_fontScaleDirty || m_fontLoadPending)) {
        m_fontScaleDirty = false;
        ensureFontLoadedForCurrentScale();
        updateTextOffset();
    }
    if (m_focused) {
        m_cursorBlinkTime += 16;
        if (m_cursorBlinkTime >= 500) {
            m_cursorVisible = !m_cursorVisible;
            m_cursorBlinkTime = 0;
        }
    }
    ControlImpl::update();   // P0-30：hover 检测 + 子控件递归（Panel 同款约定；原缺失致 EditBox 族 hover 不可达）
}

SColor EditBox::resolvePlaceholderColor() const {
    const SColor textColor = m_textColor.getNormal();
    const SColor defaultTextColor = ConstDef::DEFAULT_TEXT_NORMAL_COLOR;
    if (textColor.redByte() == defaultTextColor.redByte() &&
        textColor.greenByte() == defaultTextColor.greenByte() &&
        textColor.blueByte() == defaultTextColor.blueByte() &&
        textColor.alphaByte() == defaultTextColor.alphaByte()) {
        return ConstDef::DEFAULT_PLACEHOLDER_COLOR;
    }
    const int alphaByte = static_cast<int>(textColor.alphaByte());
    const int a = (alphaByte * ConstDef::PLACEHOLDER_ALPHA_PERCENT
                   + ConstDef::PLACEHOLDER_ALPHA_DENOMINATOR / 2)
                  / ConstDef::PLACEHOLDER_ALPHA_DENOMINATOR;
    return SColor(static_cast<int>(textColor.redByte()),
                  static_cast<int>(textColor.greenByte()),
                  static_cast<int>(textColor.blueByte()), a);
}

void EditBox::draw(void) {
    if (!m_visible) return;

    ControlImpl::beforeDraw();
    ensureTextOffset();

    SRect drawRect = getContentDrawRect();
    float fontHeight = (getTextRenderer() && getFont())
        ? (float)getTextRenderer()->getFontHeight(getFont()) : m_fontSize * getScaleYY();

    float scaleX = getScaleXX();
    float scaleY = getScaleYY();
    float marginX = m_margin.left * scaleX;
    float marginY = m_margin.top * scaleY;
    float marginRight = m_margin.right * scaleX;
    float marginBottom = m_margin.bottom * scaleY;
    SRect clipRect(drawRect.left + marginX, drawRect.top + marginY,
                   drawRect.width - marginX - marginRight, drawRect.height - marginY - marginBottom);
    GET_RENDERDEVICE->pushClipRect(clipRect);

    if (hasSelection() && m_focused) {
        int selStart = std::min(m_selectionStart, m_selectionEnd);
        int selEnd = std::max(m_selectionStart, m_selectionEnd);

        std::string displayText = getDisplayText();
        std::string prefixForStart = getUtf8Substr(displayText, 0, selStart);
        std::string prefixForEnd = getUtf8Substr(displayText, 0, selEnd);

        float startX = m_textOffsetX + getTextWidth(prefixForStart);
        float endX = m_textOffsetX + getTextWidth(prefixForEnd);

        SRect selRect(drawRect.left + startX, drawRect.top + m_textOffsetY,
                      endX - startX, fontHeight);
        GET_RENDERDEVICE->setDrawColor(SColor(100, 149, 237, 128));
        GET_RENDERDEVICE->fillRect(selRect);
    }

    if (!m_text.empty() && m_font) {
        SColor textColor = m_textColor.getNormal();
        getTextRenderer()->drawText(m_font.get(), getDisplayText(),
            drawRect.left + m_textOffsetX, drawRect.top + m_textOffsetY, textColor);
    } else if (!m_placeholderText.empty() && m_font) {
        SColor placeholderColor = resolvePlaceholderColor();
        getTextRenderer()->drawText(m_font.get(), m_placeholderText,
            drawRect.left + m_textOffsetX, drawRect.top + m_textOffsetY, placeholderColor);
    }

    GET_RENDERDEVICE->popClipRect();

    if (m_focused && m_cursorVisible && m_selectionStart == m_selectionEnd) {
        float cursorX = getCursorX(m_cursorPosition);

        SRect cursorRect(drawRect.left + cursorX, drawRect.top + m_textOffsetY,
                         2.0f, fontHeight);

        GET_RENDERDEVICE->setDrawColor(m_textColor.getNormal());
        GET_RENDERDEVICE->fillRect(cursorRect);
    }

    afterDraw();
}

bool EditBox::handleEvent(shared_ptr<Event> event) {
    if (!m_enable || !m_visible) return false;

    if (event->m_type == EventType::MouseDown && event->mouseButton.button == MouseButton::Left) {
        if (isContainsPoint(event->mouseButton.x, event->mouseButton.y)) {
            breakUndoMergeGroup();
            setFocused(true);

            int newCursor = getCursorFromPosition(event->mouseButton.x - getDrawRect().left);

            KeyMod mod = getInputBackend() ? getInputBackend()->getModState() : KeyMod::None;
            bool shiftPressed = isModSet(mod, KeyMod::Shift);

            if (shiftPressed) {
                m_selectionEnd = newCursor;
            } else {
                m_cursorPosition = newCursor;
                clearSelection();
            }

            m_cursorVisible = true;
            m_cursorBlinkTime = 0;
            m_isDragging = true;
            m_dragStartPosition = newCursor;
            updateTextOffset();
            applyPressState(true);   // P0-30：按下切态（EditBox 自处理点击不链基类）

            return true;
        } else {
            setFocused(false);
        }
    }

    if (event->m_type == EventType::MouseMove) {
        if (m_focused && m_isDragging) {
            breakUndoMergeGroup();
            int newCursor = getCursorFromPosition(event->mousePos.x - getDrawRect().left);

            int start = std::min(m_dragStartPosition, newCursor);
            int end = std::max(m_dragStartPosition, newCursor);
            m_selectionStart = start;
            m_selectionEnd = end;
            m_cursorPosition = newCursor;

            updateTextOffset();
            return true;
        }
    }

    if (event->m_type == EventType::MouseUp && event->mouseButton.button == MouseButton::Left) {
        m_isDragging = false;
    }

    if (event->m_type == EventType::TextInput) {
        if (m_focused && !m_readOnly) {   // P0-83：只读禁输入
            std::string data(event->textInput.text);
            std::string filtered;
            for (char c : data) {
                if (c == '\n' || c == '\r') continue;
                if (static_cast<unsigned char>(c) < 0x20 && c != '\t') continue;
                filtered += c;
            }
                if (m_passwordMode) {
                    std::string pwdFiltered;
                    for (char c : filtered) {
                        if ((unsigned char)c < 128 && c >= 32) {
                            pwdFiltered += c;
                        }
                    }
                    filtered = pwdFiltered;
                }
                if (!filtered.empty()) {
                    insertTextFromTyping(filtered);
                }
                return true;
        }
    }

    if (event->m_type == EventType::KeyDown) {
        if (!m_focused) return false;
        const auto& key = event->keyEvent;

        m_shiftPressed = isModSet(key.mod, KeyMod::Shift);
        m_ctrlPressed = isModSet(key.mod, KeyMod::Ctrl);

        if (handleUndoRedoKey(key)) return true;

        if (m_ctrlPressed) {
            if (key.keycode == KeyCode::A) {
                selectAll();
                return true;
            } else if (key.keycode == KeyCode::C) {
                copy();
                return true;
            } else if (key.keycode == KeyCode::V) {
                if (!m_readOnly) paste();   // P0-83
                return true;
            } else if (key.keycode == KeyCode::X) {
                if (!m_readOnly) cut();     // P0-83
                return true;
            }
        } else if (key.keycode == KeyCode::Backspace) {
            if (m_readOnly) return true;
            if (hasSelection()) {
                deleteSelectedText();
            } else if (m_cursorPosition > 0 && !m_text.empty()) {
                int charPos = m_cursorPosition - 1;
                while (charPos > 0 && (m_text[charPos] & 0xC0) == 0x80) {
                    charPos--;
                }
                int charLen = m_cursorPosition - charPos;
                if (charLen > 0) {
                    TextEditHunk h;
                    h.startBefore = charPos;
                    h.startAfter = charPos;
                    h.removed = m_text.substr(static_cast<size_t>(charPos), static_cast<size_t>(charLen));
                    EditSelectionState after;
                    after.cursor = after.selectionStart = after.selectionEnd = charPos;
                    TextEditMergeKind kind = TextEditMergeKind::None;
                    bool mergeable = false;
                    const int seq = editStrictUtf8SeqLen(m_text, static_cast<size_t>(charPos), m_text.size());
                    if ((charLen == 1 && static_cast<unsigned char>(m_text[charPos]) < 0x80) ||
                        (seq >= 2 && seq == charLen)) {
                        kind = TextEditMergeKind::TypingBackspace;
                        mergeable = true;
                    }
                    commitTextEdit({ h }, after, kind, mergeable);
                }
            }
            return true;
        } else if (key.keycode == KeyCode::Del) {
            if (m_readOnly) return true;
            if (hasSelection()) {
                deleteSelectedText();
            } else if (m_cursorPosition < (int)m_text.length()) {
                int charLen = editStrictUtf8SeqLen(m_text, static_cast<size_t>(m_cursorPosition), m_text.size());
                if (charLen < 1) charLen = 1;
                charLen = std::min(charLen, static_cast<int>(m_text.size()) - m_cursorPosition);
                if (charLen > 0) {
                    TextEditHunk h;
                    h.startBefore = m_cursorPosition;
                    h.startAfter = m_cursorPosition;
                    h.removed = m_text.substr(static_cast<size_t>(m_cursorPosition), static_cast<size_t>(charLen));
                    EditSelectionState after;
                    after.cursor = after.selectionStart = after.selectionEnd = m_cursorPosition;
                    commitTextEdit({ h }, after, TextEditMergeKind::None, false);
                }
            }
            return true;
        } else if (key.keycode == KeyCode::Left) {
            breakUndoMergeGroup();
            int newPos = m_cursorPosition;
            while (newPos > 0) {
                newPos--;
                if ((m_text[newPos] & 0xC0) != 0x80) break;
            }
            newPos = std::max(0, newPos);

            if (isModSet(key.mod, KeyMod::Shift)) {
                if (!hasSelection()) {
                    m_selectionStart = m_cursorPosition;
                }
                m_cursorPosition = newPos;
                m_selectionEnd = m_cursorPosition;
            } else {
                m_cursorPosition = newPos;
                clearSelection();
            }
            m_cursorVisible = true;
            m_cursorBlinkTime = 0;
            updateTextOffset();
            return true;
        } else if (key.keycode == KeyCode::Right) {
            breakUndoMergeGroup();
            int newPos = m_cursorPosition;
            while (newPos < (int)m_text.length()) {
                int charLen = getUtf8CharLength((unsigned char)m_text[newPos]);
                newPos += charLen;
                break;
            }
            newPos = std::min((int)m_text.length(), newPos);

            if (isModSet(key.mod, KeyMod::Shift)) {
                if (!hasSelection()) {
                    m_selectionStart = m_cursorPosition;
                }
                m_cursorPosition = newPos;
                m_selectionEnd = m_cursorPosition;
            } else {
                m_cursorPosition = newPos;
                clearSelection();
            }
            m_cursorVisible = true;
            m_cursorBlinkTime = 0;
            updateTextOffset();
            return true;
        } else if (key.keycode == KeyCode::Home) {
            breakUndoMergeGroup();
            m_cursorPosition = 0;
            clearSelection();
            m_cursorVisible = true;
            m_cursorBlinkTime = 0;
            updateTextOffset();
            return true;
        } else if (key.keycode == KeyCode::End) {
            breakUndoMergeGroup();
            int maxPos = (int)m_text.length();
            m_cursorPosition = maxPos;
            clearSelection();
            m_cursorVisible = true;
            m_cursorBlinkTime = 0;
            updateTextOffset();
            return true;
        } else if (key.keycode == KeyCode::Return || key.keycode == KeyCode::KPEnter) {
            if (m_onEnter) {
                m_onEnter(getThis());
            }
            fireCCallback(PropertyNames::kEventEnter, CCallbackData::None, nullptr);
            return true;
        }
    }

    if (event->m_type == EventType::KeyUp) {
        if (!m_focused) return false;
        const auto& key = event->keyEvent;

        if (key.keycode == KeyCode::LShift || key.keycode == KeyCode::RShift) {
            m_shiftPressed = false;
        } else if (key.keycode == KeyCode::LCtrl || key.keycode == KeyCode::RCtrl) {
            m_ctrlPressed = false;
        }
    }

    return false;
}

void EditBox::setRect(SRect rect) {
    ControlImpl::setRect(rect);
    updateTextOffset();
}

// 父链缩放变更时重建字体：字号随复合（loadFontInternal 用 getScaleXX），
// 避免 resize 后字号滞后（原仅在 create/setText 等时机加载）。
// 不可见控件延后到可见帧（update）再重建（TextArea 继承本路径，行高懒检测同步生效）。
void EditBox::refreshScaleWith(float parentXX, float parentYY){
    float oldScaleX = getScaleXX();
    float oldScaleY = getScaleYY();
    ControlImpl::refreshScaleWith(parentXX, parentYY);
    if (oldScaleX != getScaleXX() || oldScaleY != getScaleYY()) {
        const int newPx = quantizedEditFontPixelSize(m_fontSize, getScaleXX());
        const bool fontSamePx = (m_font && m_loadedFontPixelSize == newPx);
        if (ControlImpl::isDeferredRecreate()) {
            // 解析期延迟：由后续 create/update 按最终复合缩放加载字体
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
            updateTextOffset();
        } else {
            m_fontScaleDirty = true;
        }
    }
}

void EditBox::onMouseEnter(float x, float y) {
    m_mouseInside = true;
    ControlImpl::onMouseEnter(x, y);   // P0-30：EditBox 族（含 NUD/ComboBox/TextArea）获得 hover 态
}

void EditBox::onMouseLeave(float x, float y) {
    m_mouseInside = false;
    ControlImpl::onMouseLeave(x, y);
}

void EditBox::setText(const std::string& text) {
    clearUndoHistory();
    m_text = text;
    m_cursorPosition = (int)m_text.length();
    m_selectionStart = m_cursorPosition;
    m_selectionEnd = m_cursorPosition;
    loadFontInternal();
    updateTextOffset();
}

std::string EditBox::getText() const {
    return m_text;
}

void EditBox::setPlaceholder(const std::string& placeholder) {
    m_placeholderText = placeholder;
    updateTextOffset();
}

std::string EditBox::getPlaceholder() const {
    return m_placeholderText;
}

void EditBox::setPasswordMode(bool enable) {
    m_passwordMode = enable;
    updateTextOffset();
}

void EditBox::setPasswordChar(char c) {
    m_passwordChar = c;
}

void EditBox::selectAll() {
    breakUndoMergeGroup();
    m_selectionStart = 0;
    m_selectionEnd = (int)m_text.length();
    m_cursorPosition = m_selectionEnd;
    updateTextOffset();
}

void EditBox::setSelection(int start, int endVal) {
    breakUndoMergeGroup();
    m_selectionStart = std::max(0, start);
    m_selectionEnd = std::min((int)m_text.length(), endVal);
    m_cursorPosition = m_selectionEnd;
    updateTextOffset();
}

void EditBox::clearSelection() {
    breakUndoMergeGroup();
    m_selectionStart = m_cursorPosition;
    m_selectionEnd = m_cursorPosition;
}

std::string EditBox::getSelectedText() const {
    if (!hasSelection()) return "";

    int start = std::min(m_selectionStart, m_selectionEnd);
    int endVal = std::max(m_selectionStart, m_selectionEnd);

    return getUtf8Substr(m_text, start, endVal - start);
}

void EditBox::copy() {
    if (m_passwordMode) return;

    std::string selectedText = getSelectedText();
    if (!selectedText.empty()) {
        InputBackend* ib = getInputBackend();
        if (ib) ib->setClipboardText(selectedText);
    }
}

void EditBox::cut() {
    if (!isUndoRedoAllowed()) return;
    if (!hasSelection() || m_passwordMode) return;

    copy();
    deleteSelectedText();
}

void EditBox::paste() {
    if (!isUndoRedoAllowed()) return;
    InputBackend* ib = getInputBackend();
    if (!ib) return;
    std::string text = ib->getClipboardText();
    if (!text.empty()) {
        insertText(text);
    }
}

void EditBox::setReadOnly(bool ro) {
    if (m_readOnly == ro) return;
    m_readOnly = ro;
    breakUndoMergeGroup();
}

void EditBox::show(void) {
    if (!m_visible) breakUndoMergeGroup();
    ControlImpl::show();
}

void EditBox::hide(void) {
    if (m_visible) breakUndoMergeGroup();
    ControlImpl::hide();
}

void EditBox::setVisible(bool visible) {
    if (m_visible != visible) breakUndoMergeGroup();
    ControlImpl::setVisible(visible);
}

void EditBox::setEnable(bool enable) {
    if (m_enable != enable) breakUndoMergeGroup();
    ControlImpl::setEnable(enable);
}

void EditBox::setFont(FontName fontName) {
    if (fontName == m_fontName && (m_font || !m_isCreated)) return;
    m_fontName = fontName;
    m_fontLoadPending = true;
    m_fontRetryBlocked = false;
    loadFontInternal();
    if (m_font) m_fontLoadPending = false;
    updateTextOffset();
}

void EditBox::setFontSize(int size) {
    if (size == m_fontSize && (m_font || !m_isCreated)) return;
    m_fontSize = size;
    m_fontLoadPending = true;
    m_fontRetryBlocked = false;
    loadFontInternal();
    if (m_font) m_fontLoadPending = false;
    updateTextOffset();
}

void EditBox::setAlignmentMode(AlignmentMode mode) {
    if (m_AlignmentMode == mode) return;
    m_AlignmentMode = mode;
    updateTextOffset();
}

void EditBox::setOnTextChanged(OnTextChangedHandler handler) {
    m_onTextChanged = handler;
}

void EditBox::setOnEnter(OnEnterHandler handler) {
    m_onEnter = handler;
}

void EditBox::setFocused(bool focused, bool byKeyboard) {
    if (m_focused == focused) {
        if (focused) setFocusByKeyboard(byKeyboard);
        return;
    }
    breakUndoMergeGroup();

    if (focused) {
        if (!m_focusWatcherRegistered) {
            m_context->eventQueue->addBeforeEventHandlingWatcher(EventType::Custom, getThis());
            m_focusWatcherRegistered = true;
        }

        auto event = make_shared<Event>(EventType::Custom);
        event->customInt = static_cast<int>(EventName::ON_FOCUS);
        event->customPtr = this;
        m_context->eventQueue->pushEventIntoQueue(event);
    }

    ControlImpl::setFocused(focused, byKeyboard);
}

void EditBox::onFocusGained(bool byKeyboard) {
    breakUndoMergeGroup();
    m_cursorVisible = true;
    m_cursorBlinkTime = 0;
    updateTextOffset();
}

void EditBox::onFocusLost() {
    breakUndoMergeGroup();
    m_cursorVisible = false;
    clearSelection();
    updateTextOffset();
}

void EditBox::setMargin(const Margin& margin) {
    m_margin = margin;
    updateTextOffset();
}

void EditBox::setContentPadding(Margin padding) {
    ControlImpl::setContentPadding(padding);
    updateTextOffset();
}

bool EditBox::beforeEventHandlingWatcher(shared_ptr<Event> event) {
    if (event->m_type == EventType::Custom && event->customInt == static_cast<int>(EventName::ON_FOCUS) && m_focused) {
        if (event->customPtr != this) {
            setFocused(false);
        }
    }
    return false;
}

// ── Property system overrides ──
int EditBox::setBoolProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kPasswordMode) == 0) { setPasswordMode(value != 0); return 1; }
    if (strcmp(prop, PropertyNames::kReadOnly) == 0)     { setReadOnly(value != 0);     return 1; }   // P0-83
    return ControlImpl::setBoolProperty(prop, value);
}
int EditBox::setIntProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kFontSize) == 0) { setFontSize(value); return 1; }
    if (strcmp(prop, PropertyNames::kPasswordChar) == 0) { setPasswordChar(static_cast<char>(value)); return 1; }
    return ControlImpl::setIntProperty(prop, value);
}
int EditBox::setFloatProperty(const char* prop, float value) {
    if (strcmp(prop, PropertyNames::kFontSize) == 0) {
        // CR20261127001：字号为整数，Float 通道先做 INT 范围守卫再四舍五入
        const double d = static_cast<double>(value);
        if (!std::isfinite(d) || d < static_cast<double>(INT_MIN) || d > static_cast<double>(INT_MAX))
            return 0;
        setFontSize(static_cast<int>(std::lround(d)));
        return 1;
    }
    return ControlImpl::setFloatProperty(prop, value);
}
int EditBox::getFloatProperty(const char* prop, float& out) {
    if (strcmp(prop, PropertyNames::kFontSize) == 0) { out = static_cast<float>(m_fontSize); return 1; }
    return ControlImpl::getFloatProperty(prop, out);
}
int EditBox::setStringProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kTextContent) == 0)  { setText(value);      return 1; }
    if (strcmp(prop, PropertyNames::kPlaceholder) == 0)  { setPlaceholder(value); return 1; }
    return ControlImpl::setStringProperty(prop, value);
}
int EditBox::setEnumProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kAlign) == 0) {
        if (_stricmp(value, PropertyNames::kAlignLowerTopLeft) == 0)      { setAlignmentMode(AlignmentMode::AM_TOP_LEFT);      return 1; }
        if (_stricmp(value, PropertyNames::kAlignLowerMidLeft) == 0)      { setAlignmentMode(AlignmentMode::AM_MID_LEFT);      return 1; }
        if (_stricmp(value, PropertyNames::kAlignLowerBottomLeft) == 0)   { setAlignmentMode(AlignmentMode::AM_BOTTOM_LEFT);   return 1; }
        if (_stricmp(value, PropertyNames::kAlignLowerTopRight) == 0)     { setAlignmentMode(AlignmentMode::AM_TOP_RIGHT);     return 1; }
        if (_stricmp(value, PropertyNames::kAlignLowerMidRight) == 0)     { setAlignmentMode(AlignmentMode::AM_MID_RIGHT);     return 1; }
        if (_stricmp(value, PropertyNames::kAlignLowerBottomRight) == 0)  { setAlignmentMode(AlignmentMode::AM_BOTTOM_RIGHT);  return 1; }
        if (_stricmp(value, PropertyNames::kAlignLowerTopCenter) == 0)    { setAlignmentMode(AlignmentMode::AM_TOP_CENTER);    return 1; }
        if (_stricmp(value, PropertyNames::kAlignLowerCenter) == 0)        { setAlignmentMode(AlignmentMode::AM_CENTER);        return 1; }
        if (_stricmp(value, PropertyNames::kAlignLowerBottomCenter) == 0) { setAlignmentMode(AlignmentMode::AM_BOTTOM_CENTER); return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kFont) == 0) {
        setFont(FontNameFromString(value));
        return 1;
    }
    return ControlImpl::setEnumProperty(prop, value);
}
int EditBox::getBoolProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kReadOnly) == 0) { out = m_readOnly ? 1 : 0; return 1; }   // P0-83
    if (strcmp(prop, PropertyNames::kPasswordMode) == 0) { out = m_passwordMode ? 1 : 0; return 1; }
    return ControlImpl::getBoolProperty(prop, out);
}
int EditBox::getIntProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kFontSize) == 0) { out = m_fontSize; return 1; }
    if (strcmp(prop, PropertyNames::kPasswordChar) == 0) { out = static_cast<int>(m_passwordChar); return 1; }
    return ControlImpl::getIntProperty(prop, out);
}
int EditBox::getStringProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kTextContent) == 0)  { out = m_text.c_str();         return 1; }
    if (strcmp(prop, PropertyNames::kPlaceholder) == 0)  { out = m_placeholderText.c_str(); return 1; }
    return ControlImpl::getStringProperty(prop, out);
}
int EditBox::getEnumProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kAlign) == 0) {
        switch (m_AlignmentMode) {
            case AlignmentMode::AM_TOP_LEFT:      out = PropertyNames::kAlignLowerTopLeft;      break;
            case AlignmentMode::AM_MID_LEFT:      out = PropertyNames::kAlignLowerMidLeft;      break;
            case AlignmentMode::AM_BOTTOM_LEFT:   out = PropertyNames::kAlignLowerBottomLeft;   break;
            case AlignmentMode::AM_TOP_RIGHT:     out = PropertyNames::kAlignLowerTopRight;     break;
            case AlignmentMode::AM_MID_RIGHT:     out = PropertyNames::kAlignLowerMidRight;     break;
            case AlignmentMode::AM_BOTTOM_RIGHT:  out = PropertyNames::kAlignLowerBottomRight;  break;
            case AlignmentMode::AM_TOP_CENTER:    out = PropertyNames::kAlignLowerTopCenter;    break;
            case AlignmentMode::AM_CENTER:        out = PropertyNames::kAlignLowerCenter;        break;
            case AlignmentMode::AM_BOTTOM_CENTER: out = PropertyNames::kAlignLowerBottomCenter; break;
            default: out = PropertyNames::kAlignLowerMidLeft; break;
        }
        return 1;
    }
    if (strcmp(prop, PropertyNames::kFont) == 0) {
        out = FontNameToString(m_fontName);
        return 1;
    }
    return ControlImpl::getEnumProperty(prop, out);
}
int EditBox::setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) {
    if (strcmp(event, PropertyNames::kEventTextChanged) == 0 ||
        strcmp(event, PropertyNames::kEventEnter) == 0) {
        return ControlImpl::setCallbackProperty(event, cb, userData);
    }
    return ControlImpl::setCallbackProperty(event, cb, userData);
}

EditBoxBuilder::EditBoxBuilder(Control *parent, SRect rect, float xScale, float yScale)
    : m_editBox(make_shared<EditBox>(parent, rect, xScale, yScale))
{
}

EditBoxBuilder& EditBoxBuilder::setBackgroundStateColor(StateColor stateColor) {
    m_editBox->setBackgroundStateColor(stateColor);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setBorderStateColor(StateColor stateColor) {
    m_editBox->setBorderStateColor(stateColor);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setTextStateColor(StateColor stateColor) {
    m_editBox->setTextStateColor(stateColor);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setText(const std::string& text) {
    m_editBox->setText(text);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setPlaceholder(const std::string& placeholder) {
    m_editBox->setPlaceholder(placeholder);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setPasswordMode(bool enable) {
    m_editBox->setPasswordMode(enable);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setPasswordChar(char c) {
    m_editBox->setPasswordChar(c);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setFont(FontName fontName) {
    m_editBox->setFont(fontName);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setFontSize(int size) {
    m_editBox->setFontSize(size);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setAlignmentMode(AlignmentMode mode) {
    m_editBox->setAlignmentMode(mode);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setOnTextChanged(EditBox::OnTextChangedHandler handler) {
    m_editBox->setOnTextChanged(handler);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setOnEnter(EditBox::OnEnterHandler handler) {
    m_editBox->setOnEnter(handler);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setId(int id) {
    m_editBox->setId(id);
    return *this;
}

EditBoxBuilder& EditBoxBuilder::setTransparent(bool isTransparent) {
    m_editBox->setTransparent(isTransparent);
    return *this;
}

shared_ptr<EditBox> EditBoxBuilder::build(void) {
    m_editBox->create();
    return m_editBox;
}
