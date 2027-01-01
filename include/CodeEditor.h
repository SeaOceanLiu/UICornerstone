#ifndef CodeEditorH
#define CodeEditorH

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "TextArea.h"

// CR20261224001：独立 code-editor 控件（受控继承 TextArea，固定不换行）
struct CodeEditorStyleInput {
    uint32_t start = 0;
    uint32_t end = 0;
    const char* styleName = nullptr;   // 非空=命名样式；空/NULL=直接用 foreground
    SColor foreground;
};

struct CodeEditorPerfCounters {
    int64_t layoutRebuildCount = 0;
    int64_t lineIndexIncrementalCount = 0;
    int64_t lineIndexTouchedLines = 0;
    int64_t measuredLineWidthCount = 0;
    int64_t styleNormalizeCount = 0;
    int64_t styleSortCount = 0;
    int64_t styleSpanStored = 0;
    int64_t styleDefLoadCount = 0;
    int64_t visibleLineDrawCount = 0;
    int64_t visibleStyleSpanVisited = 0;
    int64_t styleLookupBinaryCount = 0;
    int64_t textChangedEventCount = 0;
    int64_t textCopyCount = 0;
    int64_t gutterWidthUpdateCount = 0;
    int64_t backendTextCreateCount = 0;
    int64_t backendTextDestroyCount = 0;
    int64_t backendTextCacheEntries = 0;
};

class CodeEditor : public TextArea {
    friend struct CodeEditorTestAccess;
public:
    // 样式上限常量（设计 §4.1/§4.2/§6.1.6）
    static constexpr int kMaxStyleDefs = 1024;
    static constexpr int kMaxStyleDefsJsonBytes = 1024 * 1024;
    static constexpr int kMaxStyleSpanCount = 200000;
    static constexpr int kMaxStyleNameLength = 64;
    static constexpr int kBackendTextCacheMaxEntries = 512;
    static constexpr int kStyleDefVersion = 1;

    // 默认属性/配色（设计 §5.1）
    static constexpr float kDefaultGutterWidth = 0.0f;
    static constexpr float kDefaultGutterMinWidth = 48.0f;
    static constexpr float kDefaultGutterPadding = 8.0f;
    static constexpr float kDefaultGutterBorderWidth = 1.0f;
    static constexpr int kDefaultLineHeight = 20;
    static constexpr float kCursorWidthLogical = 2.0f;

protected:
    struct StyleSpan {
        uint32_t start = 0;
        uint32_t end = 0;
        int32_t nameId = -1;
        SColor foreground;
    };
    struct LineBlock {
        std::vector<int> lens;            // 每行字节长度（不含 '\n'）
        std::vector<int> widths;          // 逻辑像素宽缓存
        std::vector<uint8_t> widthValid;
        int totalBytes = 0;
    };
    static constexpr int kLineBlockMaxLines = 256;

    // 行索引（分块 + 行内前缀，插入/删除仅触碰受影响行）
    std::vector<LineBlock> m_ceBlocks;
    std::vector<int> m_ceBlockStartLine;
    std::vector<int> m_ceBlockStartByte;
    int m_ceLineCount = 0;

    // 样式定义/区间
    std::unordered_map<std::string, SColor> m_styleDefs;
    std::unordered_map<std::string, int32_t> m_styleNameIds;
    std::vector<std::string> m_styleNameById;
    std::vector<StyleSpan> m_styleSpans;

    // 属性
    bool m_showLineNumbers = true;
    bool m_currentLineHighlight = true;
    float m_gutterWidthProperty = kDefaultGutterWidth;
    float m_gutterMinWidth = kDefaultGutterMinWidth;
    float m_gutterPadding = kDefaultGutterPadding;
    float m_gutterBorderWidth = kDefaultGutterBorderWidth;
    SColor m_gutterBackground;
    SColor m_gutterTextColor;
    SColor m_gutterBorderColor;
    SColor m_currentLineBackground;
    SColor m_selectionBackground;

    // 缓存/脏状态
    float m_ceEffectiveGutterWidth = kDefaultGutterMinWidth + kDefaultGutterBorderWidth;
    int m_ceMaxMeasuredWidth = 0;
    bool m_ceMaxMeasuredWidthDirty = false;
    bool m_ceLayoutDirty = false;
    bool m_ceFontLayoutDirty = false;
    Font* m_ceMeasuredFont = nullptr;
    int m_ceMeasuredFontPx = -1;
    int m_ceLastHScrollMaxWidth = -1;
    int m_ceGutterDigitCount = 1;
    float m_ceCellWidthCache = 0.0f;
    bool m_ceCellWidthValid = false;
    Font* m_ceCellWidthFont = nullptr;
    int m_ceCellWidthFontPx = -1;

    // 性能计数
    CodeEditorPerfCounters m_cePerf;

    // 后端文本对象缓存（§6.1.6）
    struct BackendTextKey {
        const void* font = nullptr;
        int pixelSize = 0;
        std::string text;
        bool operator==(const BackendTextKey& o) const {
            return font == o.font && pixelSize == o.pixelSize && text == o.text;
        }
    };
    struct BackendTextKeyHash {
        size_t operator()(const BackendTextKey& k) const {
            size_t h = std::hash<std::string>{}(k.text);
            h ^= std::hash<const void*>{}(k.font) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
            h ^= static_cast<size_t>(k.pixelSize) * 0x9e3779b9u + (h << 3);
            return h;
        }
    };
    struct BackendTextEntry {
        void* handle = nullptr;
        TextRenderer* renderer = nullptr;
        uint64_t lastUse = 0;
    };
    std::unordered_map<BackendTextKey, BackendTextEntry, BackendTextKeyHash> m_backendTextCache;
    uint64_t m_backendTextClock = 0;
    bool m_backendTextCacheEnabled = true;   // M4 Release 基准：缓存路径 p95/avg 达标，默认开启；测试开关可强制关

    // ── 行索引 ──
    void ceRebuildLineIndexFull(bool countTouched);
    void ceRecomputeBlockOffsetsFrom(int blockIndex);
    int ceFindBlockForLine(int line, int* localIndexOut = nullptr) const;
    int ceFindBlockForByte(int pos) const;
    int ceLineStart(int line) const;
    int ceLineLength(int line) const;
    void ceLineColFromOffset(int offset, int& line, int& col) const;
    int ceOffsetFromLineCol(int line, int col) const;
    void ceSetLineLength(int line, int newLength);
    void ceEraseLinesAt(int line, int count);
    void ceInsertLinesAfter(int line, const std::vector<int>& newLens);
    void ceInvalidateLineWidth(int line);
    void ceInvalidateAllLineWidths();
    void ceEraseRangeFromIndex(int start, int removedLen);
    void ceInsertRangeIntoIndex(int start, const std::string& inserted);

    // ── 文本变更 ──
    void applyTextHunksToModel(const std::vector<TextEditHunk>& hunks, bool undo) override;
    void notifyTextChangedOnce() override;
    void ceApplyTextReplace(int start, int removedLen, const std::string& inserted);
    void ceClearStyleSpansForTextChange();
    void ceNotifyTextChanged();
    void ceMoveCursor(int newPos, bool shiftPressed);
    // CR20261225001：CodeEditor 自管行索引/视口/滚动，跳过 EditBox 整篇文本偏移测量
    void updateTextOffset() override;

    // ── 宽度/测量 ──
    float ceMeasureTextLogical(const char* data, size_t len);
    float ceMeasureTextLogical(const std::string& text);
    float ceMeasurePrefixLogical(int line, int col);
    bool ceEnsureLineWidth(int line);
    int ceGetMaxMeasuredWidth();
    float ceCellWidthLogical();
    float ceSegmentWidthLogical(const char* data, size_t len);
    bool ceIsAsciiSimple(const char* data, size_t len) const;
    bool ceIsMonospaceShortcutFont() const;

    // ── gutter/几何/滚动 ──
    void ceRefreshGutterMetrics(bool countChange = true);
    void ceFlushLayoutDirty();
    void ceRecomputeScrollBars();
    struct CeViewport {
        float drawLeft = 0.0f, drawTop = 0.0f;
        float scaleX = 1.0f, scaleY = 1.0f;
        float marginLeftPx = 0.0f, marginTopPx = 0.0f;
        float marginRightPx = 0.0f, marginBottomPx = 0.0f;
        float gutterPx = 0.0f;
        float textLeftPx = 0.0f, textTopPx = 0.0f, textRightPx = 0.0f, textBottomPx = 0.0f;
        float viewWidthPx = 0.0f, viewHeightPx = 0.0f;
        float lineHeightPx = 1.0f;
        float vScrollPx = 0.0f, hScrollPx = 0.0f;
    };
    CeViewport ceComputeViewport() const;
    int ceVisibleStartLine(const CeViewport& vp) const;
    int ceVisibleEndLine(const CeViewport& vp) const;
    float ceLineTopDevice(int line, const CeViewport& vp) const;
    void ceHitTestText(float mouseX, float mouseY, int& outLine, int& outByteInLine);

    // ── 绘制 ──
    void ceDrawGutter(const CeViewport& vp, int startLine, int endLine);
    void ceDrawTextRuns(int line, int startLineByte, int lineLen, const CeViewport& vp, float xLogicalBase, SColor baseColor);
    int ceResolveSpanColor(const StyleSpan& span, SColor baseColor, SColor& outColor) const;
    void ceDrawSegment(const char* data, size_t len, float xLogical, float yDevice, SColor color, const CeViewport& vp);
    int ceFindFirstStyleSpanForLine(uint32_t lineStart, uint32_t lineEnd, size_t& spanIndex);
    void ceDrawCursor(const CeViewport& vp, int startLine, int endLine);

    // ── 后端文本缓存 ──
    void* ceAcquireBackendText(const std::string& text);
    void ceClearBackendTextCache();
    void ceDrawString(const char* data, size_t len, float x, float y, SColor color);
    void ceDrawStringCached(const std::string& text, float x, float y, SColor color);

    // ── 样式 ──
    static bool ceValidateStyleName(const std::string& name);
    static bool ceParseHexColorStrict(const std::string& text, SColor& out);
    static int ceUtf8SeqLen(const std::string& text, size_t pos);
    static uint32_t ceExpandUtf8Start(const std::string& text, uint32_t pos);
    static uint32_t ceExpandUtf8End(const std::string& text, uint32_t pos);
    int32_t ceInternStyleName(const std::string& name);

public:
    CodeEditor(Control* parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);
    ~CodeEditor() override;

    // 覆盖入口
    void create(void) override;
    void update(void) override;
    void draw(void) override;
    bool handleEvent(shared_ptr<Event> event) override;
    void setRect(SRect rect) override;
    void refreshScaleWith(float parentXX, float parentYY) override;
    void setVisible(bool visible) override;
    void hide(void) override;
    void setText(const std::string& text) override;
    void insertText(const std::string& text) override;
    void deleteSelectedText() override;
    void paste() override;
    void setFont(FontName fontName) override;
    void setFontSize(int size) override;
    void setMargin(Margin margin) override;
    void setContentPadding(Margin padding) override;
    void onFocusGained(bool byKeyboard) override;
    void onFocusLost() override;
    int getCursorLayoutLine(int cursorByteIndex, int* byteIndexInLine = nullptr) const override;

    // 只读/颜色/字体属性 API（继承 EditBox/TextArea 部分）
    void setShowLineNumbers(bool show);
    bool isShowLineNumbers() const { return m_showLineNumbers; }
    void setGutterWidth(float width);
    float getGutterWidth() const { return m_gutterWidthProperty; }
    void setGutterMinWidth(float width);
    float getGutterMinWidth() const { return m_gutterMinWidth; }
    void setGutterPadding(float padding);
    float getGutterPadding() const { return m_gutterPadding; }
    void setGutterBorderWidth(float width);
    float getGutterBorderWidth() const { return m_gutterBorderWidth; }
    void setCurrentLineHighlight(bool enable);
    bool isCurrentLineHighlight() const { return m_currentLineHighlight; }
    void setGutterBackground(SColor color);
    SColor getGutterBackground() const { return m_gutterBackground; }
    void setGutterTextColor(SColor color);
    SColor getGutterTextColor() const { return m_gutterTextColor; }
    void setGutterBorderColor(SColor color);
    SColor getGutterBorderColor() const { return m_gutterBorderColor; }
    void setCurrentLineBackground(SColor color);
    SColor getCurrentLineBackground() const { return m_currentLineBackground; }
    void setSelectionBackground(SColor color);
    SColor getSelectionBackground() const { return m_selectionBackground; }

    // 可加载样式定义与样式区间（运行时 API，不进布局 JSON）
    int loadStyleDefs(const std::string& json);
    int setStyleSpans(const CodeEditorStyleInput* spans, int count);
    int setStyleSpans(const std::vector<CodeEditorStyleInput>& spans);
    int getStyleDefCountForTest() const { return static_cast<int>(m_styleDefs.size()); }
    int getStyleSpanCountForTest() const { return static_cast<int>(m_styleSpans.size()); }

    // 测试钩子
    CodeEditorPerfCounters getPerfCountersForTest() const { return m_cePerf; }
    void resetPerfCountersForTest();
    float getEffectiveGutterWidthForTest() const { return m_ceEffectiveGutterWidth; }
    void setBackendTextCacheEnabledForTest(bool enabled);
    bool getBackendTextCacheEnabledForTest() const { return m_backendTextCacheEnabled; }

    // 滚动条/绘制钩子覆盖
    void updateVScrollBar() override;
    void updateHScrollBar() override;
    void ensureCursorVisible() override;
    void ensureCursorHorizontalVisible() override;
    void rebuildLines() override;
    int getTotalLines() const override { return m_ceLineCount; }
    int getMaxLinePixelWidth() override;

    // 属性系统覆盖
    int setColorProperty(const char* prop, SColor color) override;
    int getColorProperty(const char* prop, SColor& out) override;
    int setBoolProperty(const char* prop, int value) override;
    int getBoolProperty(const char* prop, int& out) override;
    int setFloatProperty(const char* prop, float value) override;
    int getFloatProperty(const char* prop, float& out) override;
    int setIntProperty(const char* prop, int value) override;
    int getIntProperty(const char* prop, int& out) override;
};

#endif
