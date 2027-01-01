// 由AI(MinMax V2.5)生成，可能不完整或有错误，请自行检查和修改
#ifndef TextAreaH
#define TextAreaH

#include <vector>
#include <float.h>
#include "EditBox.h"
#include "ScrollBar.h"

class TextArea: public EditBox {
    friend class TextAreaBuilder;
    friend struct TextAreaTestAccess;
public:
    static constexpr int kDefaultTabWidth = 4;
    static constexpr int kMinTabWidth = 1;
    static constexpr int kMaxTabWidth = 16;
protected:
    bool m_tabIndent = false;
    int  m_tabWidth = kDefaultTabWidth;
    bool applyTabIndent(bool shiftPressed);
    std::vector<std::string> m_lines;
    std::vector<int> m_lineStartPositions;
    std::vector<int> m_linePixelWidths;
    int m_scrollY;
    int m_scrollX;
    bool m_wordWrap;
    int m_lineHeight;
    shared_ptr<ScrollBar> m_vScrollBar;
    shared_ptr<ScrollBar> m_hScrollBar;
    bool m_autoScroll;
    bool m_updatingScrollBar;
    bool m_lineHeightCustom;
    Font* m_lastFontForLineHeight;

    // CR20261230002 D4 + CR20261231001：受管内建滚动条厚度状态与圆角内缩缓存
    static constexpr float kDefaultScrollbarThickness = 16.0f;
    static constexpr float kMinScrollbarThickness = 1.0f;
    float m_scrollbarThicknessExplicit = kDefaultScrollbarThickness;
    bool  m_scrollbarThicknessExplicitSet = false;
    float m_scrollbarThicknessTheme = kDefaultScrollbarThickness;
    bool  m_scrollbarThicknessThemeSet = false;
    float m_lastInsetX = -1.0f;
    float m_lastInsetY = -1.0f;
    void applyScrollbarThickness(float v, bool fromTheme);
    float getStoredScrollbarThickness() const;
    float getEffectiveScrollbarThickness();
    void computeCornerInsets(float& insetX, float& insetY);
    void syncCornerScrollBarInsets();
    void recomputeScrollBars();

    std::string m_lastTextForRebuild;
    // CR20261216001：缩放后的行缓存/滚动条合并刷新（每帧最多一次）与测试计数
    bool m_scaleLayoutDirty = false;
    int m_lineRebuildCount = 0;

protected:
    virtual void rebuildLines();
    void applyTextHunksToModel(const std::vector<TextEditHunk>& hunks, bool undo) override;
    void ensureSelectionVisible() override;
    void flushScaleLayout();
    void refreshLineHeightFromFont();
    virtual void updateVScrollBar();
    virtual void updateHScrollBar();
    virtual void ensureCursorHorizontalVisible();
    virtual void ensureCursorVisible();
    virtual int getVisibleLines();
    virtual int getTotalLines() const { return static_cast<int>(m_lines.size()); }
    virtual int getMaxLinePixelWidth();
    virtual float getCharWidth(const std::string& text, int byteIndex);
    virtual int getLinePixelWidth(const std::string& line);
    virtual int getByteIndexFromPixelX(const std::string& text, float pixelX);

public:
    TextArea(Control *parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);
    // CR20261203002：按字节位置计算光标布局行（公开只读；draw/滚动共用）
    virtual int getCursorLayoutLine(int cursorByteIndex, int* byteIndexInLine = nullptr) const;
    void update(void) override;
    void draw(void) override;
    bool handleEvent(shared_ptr<Event> event) override;
    void setRect(SRect rect) override;
    void refreshScaleWith(float parentXX, float parentYY) override;
    int getLineRebuildCountForTest() const { return m_lineRebuildCount; }
    bool isScaleLayoutDirtyForTest() const { return m_scaleLayoutDirty; }

    void setText(const std::string& text) override;
    void insertTextAtCursor(const std::string& text);
    void insertText(const std::string& text) override;
    void deleteSelectedText() override;
    void setTabIndent(bool enable);
    bool isTabIndent() const { return m_tabIndent; }
    bool setTabWidth(int width);
    int  getTabWidth() const { return m_tabWidth; }
    bool handleTabKey(bool shiftPressed) override;

    virtual void setScrollY(int y);
    int getScrollY() const { return m_scrollY; }
    virtual void setScrollX(int x);
    int getScrollX() const { return m_scrollX; }
    void scrollToBottom();
    void setWordWrap(bool enable);
    bool isWordWrap() const { return m_wordWrap; }
    void setAutoScroll(bool enable);
    bool isAutoScroll() const { return m_autoScroll; }
    void setLineHeight(int height);
    int getLineHeight() const { return m_lineHeight; }

    void setOnTextChangedHandler(OnTextChangedHandler handler);

    // ── Property system overrides ──
    int setBoolProperty(const char* prop, int value) override;
    int setIntProperty(const char* prop, int value) override;
    int setFloatProperty(const char* prop, float value) override;
    int getPtrProperty(const char* prop, void*& out) override;
    int getBoolProperty(const char* prop, int& out) override;
    int getIntProperty(const char* prop, int& out) override;
    int getFloatProperty(const char* prop, float& out) override;
    int setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) override;
};

class TextAreaBuilder {
private:
    shared_ptr<TextArea> m_textArea;
public:
    TextAreaBuilder(Control *parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);

    TextAreaBuilder& setBackgroundStateColor(StateColor stateColor);
    TextAreaBuilder& setBorderStateColor(StateColor stateColor);
    TextAreaBuilder& setTextStateColor(StateColor stateColor);

    TextAreaBuilder& setText(const std::string& text);
    TextAreaBuilder& setPlaceholder(const std::string& placeholder);
    TextAreaBuilder& setPasswordMode(bool enable);
    TextAreaBuilder& setPasswordChar(char c);
    TextAreaBuilder& setFont(FontName fontName);
    TextAreaBuilder& setFontSize(int size);
    TextAreaBuilder& setWordWrap(bool enable);
    TextAreaBuilder& setLineHeight(int height);
    TextAreaBuilder& setOnTextChanged(TextArea::OnTextChangedHandler handler);
    TextAreaBuilder& setOnEnter(EditBox::OnEnterHandler handler);
    TextAreaBuilder& setId(int id);
    TextAreaBuilder& setTransparent(bool isTransparent);

    shared_ptr<TextArea> build(void);
};

#endif
