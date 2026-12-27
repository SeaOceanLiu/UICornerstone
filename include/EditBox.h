// 由AI(MinMax V2.5)生成，可能不完整或有错误，请自行检查和修改
#ifndef EditBoxH
#define EditBoxH

#include <string>
#include "ConstDef.h"
#include "ControlBase.h"
#include "Label.h"
#include "Utility.h"
#include "Font.h"
#include "EventTypes.h"
#include <vector>
#include <deque>
#include <memory>
#include <cstdint>

class EditBox: public ControlImpl {
    friend class EditBoxBuilder;
public:
    using OnTextChangedHandler = std::function<void (shared_ptr<Control>, std::string)>;
    using OnEnterHandler = std::function<void (shared_ptr<Control>)>;

    static constexpr int    kUndoMaxSteps = 256;
    static constexpr size_t kUndoMaxBytes = 8u * 1024u * 1024u;
    static constexpr size_t kUndoHunkMetadataBytes = 64;
    static constexpr size_t kUndoEntryMetadataBytes = 64;

    // CR20261226001：历史快照对外不透明（字段定义仅在 EditBox.cpp）
    struct HistoryState;
    using HistoryStatePtr = std::shared_ptr<const HistoryState>;

    bool canUndo() const;
    bool canRedo() const;
    bool undo();
    bool redo();
    void clearUndoHistory();
    bool isUndoRedoAllowed() const;
    HistoryStatePtr saveHistoryState() const;
    bool restoreHistoryState(const HistoryStatePtr& state);

    int getUndoDepthForTest() const { return static_cast<int>(m_undoStack.size()); }
    int getRedoDepthForTest() const { return static_cast<int>(m_redoStack.size()); }
    int getLastUndoHunkCountForTest() const {
        return m_undoStack.empty() ? 0 : static_cast<int>(m_undoStack.back().hunks.size());
    }
    size_t getUndoHistoryBytesForTest() const { return m_undoBytes; }
    friend struct EditBoxTestAccess;
protected:
    struct TextEditHunk {
        int startBefore = 0;
        int startAfter = 0;
        std::string removed;
        std::string inserted;
    };
    struct EditSelectionState { int cursor = 0; int selectionStart = 0; int selectionEnd = 0; };
    enum class TextEditMergeKind : uint8_t { None, TypingInsert, TypingBackspace };
    struct TextEditEntry {
        std::vector<TextEditHunk> hunks;
        EditSelectionState before;
        EditSelectionState after;
        TextEditMergeKind mergeKind = TextEditMergeKind::None;
        bool mergeable = false;
    };
    static size_t entryBudgetFor(const TextEditEntry& e);
    static size_t stackBudgetFor(const std::deque<TextEditEntry>& a, const std::vector<TextEditEntry>& b);
    static EditSelectionState clampSelectionFor(EditSelectionState st, int size);
    bool validateHistoryState(const HistoryState& state) const;

    std::string m_text;
    std::string m_placeholderText;
    int m_cursorPosition;
    int m_selectionStart;
    int m_selectionEnd;
    bool m_passwordMode;
    bool m_readOnly = false;   // P0-83：只读（禁编辑/插入；保留选择/复制/滚动/光标/焦点）
    char m_passwordChar;
    int32_t m_cursorBlinkTime;
    bool m_cursorVisible;
    bool m_shiftPressed;
    bool m_ctrlPressed;
    bool m_isDragging;
    int m_dragStartPosition;

    float m_textOffsetX;
    float m_textOffsetY;

    Margin m_margin;

    SharedFont m_font;
    shared_ptr<vector<char>> m_fontData;
    int m_fontSize;
    FontName m_fontName;
    // CR20261110001：文本偏移签名与字体延迟加载闸门
    float m_offsetFontHeight = -1.0f;
    float m_offsetDrawWidth = -1.0f;
    float m_offsetDrawHeight = -1.0f;
    Font* m_offsetFont = nullptr;
    bool m_fontLoadPending = false;
    bool m_fontRetryBlocked = false;

    OnTextChangedHandler m_onTextChanged;
    OnEnterHandler m_onEnter;
    bool m_focusWatcherRegistered;
    AlignmentMode m_AlignmentMode;
    bool m_fontScaleDirty;
    int m_loadedFontPixelSize = -1;   // CR20261216001：已加载字体像素字号（量化缓存）
    int m_fontLoadCount = 0;          // CR20261216001：字体实际加载次数（测试/性能断言）

protected:
    std::deque<TextEditEntry> m_undoStack;
    std::vector<TextEditEntry> m_redoStack;
    size_t m_undoBytes = 0;
    bool m_mergeOpen = false;
    bool m_inUndoRedo = false;

    virtual bool isUndoRedoAllowedByMode() const { return !m_readOnly; }
    virtual void applyTextHunksToModel(const std::vector<TextEditHunk>& hunks, bool undo);
    virtual void ensureSelectionVisible();
    virtual void notifyTextChangedOnce();
    bool commitTextEdit(std::vector<TextEditHunk> hunks,
                        const EditSelectionState& after,
                        TextEditMergeKind mergeKind = TextEditMergeKind::None,
                        bool mergeable = false);
    void commitSelectionOnly(const EditSelectionState& after);
    bool commitInsertText(const std::string& text, bool typing);
    void insertTextFromTyping(const std::string& text) { commitInsertText(text, true); }
    void breakUndoMergeGroup();
    bool handleUndoRedoKey(const EventKey& key);
    static int getStrictUtf8SeqLen(const std::string& text, size_t pos, size_t lineEnd = static_cast<size_t>(-1));

    void loadFontInternal();
    // CR16001-CR1：当前复合缩放对应的量化字号/字体就绪检查与延迟重试
    int getCurrentFontPixelSize() const;
    bool isFontLoadedForCurrentScale() const;
    bool ensureFontLoadedForCurrentScale();
    std::string getDisplayText() const;
    float getTextWidth(const std::string& text);
    int getCursorFromPosition(float x);
    float getCursorX(int cursorPos);
    std::string getUtf8Substr(const std::string& str, int start, int length) const;
    virtual void updateTextOffset();   // CR20261225001：允许派生控件跳过基类整篇文本测量
    void ensureTextOffset();
    SColor resolvePlaceholderColor() const;   // CR20261215003：无副作用，仅读取 m_textColor
    virtual void insertText(const std::string& text);
    static int getUtf8CharLength(unsigned char c);

public:
    EditBox(Control *parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);
    ~EditBox();
    void create(void) override;  // 两阶段创建：挂树后加载字体
    void update(void) override;
    void draw(void) override;
    bool handleEvent(shared_ptr<Event> event) override;
    void show(void) override;
    void hide(void) override;
    void setVisible(bool visible) override;
    void setEnable(bool enable) override;
    bool beforeEventHandlingWatcher(shared_ptr<Event> event) override;
    void setRect(SRect rect) override;
    void refreshScaleWith(float parentXX, float parentYY) override;


    void onMouseEnter(float x, float y) override;
    void onMouseLeave(float x, float y) override;

    virtual void setText(const std::string& text);
    std::string getText() const;
    int getCursorPosition() const { return m_cursorPosition; }
    void setPlaceholder(const std::string& placeholder);
    std::string getPlaceholder() const;

    void setPasswordMode(bool enable);
    bool isPasswordMode() const { return m_passwordMode; }
    // P0-83：只读（只读≠禁用——选择/复制/滚动/光标/焦点保留）
    void setReadOnly(bool ro);
    bool isReadOnly() const { return m_readOnly; }
    void setPasswordChar(char c);

    void selectAll();
    void setSelection(int start, int end);
    void clearSelection();
    std::string getSelectedText() const;
    bool hasSelection() const { return m_selectionStart != m_selectionEnd; }

    virtual void copy();
    virtual void cut();
    virtual void paste();
    virtual void deleteSelectedText();

    virtual void setFont(FontName fontName);
    virtual void setFontSize(int size);
    Font* getFont() const { return m_font.get(); }
    int getLoadedFontPixelSizeForTest() const { return m_loadedFontPixelSize; }
    int getFontLoadCountForTest() const { return m_fontLoadCount; }

    void setAlignmentMode(AlignmentMode mode);
    AlignmentMode getAlignmentMode() const { return m_AlignmentMode; }

    void setOnTextChanged(OnTextChangedHandler handler);
    void setOnEnter(OnEnterHandler handler);

    void setFocused(bool focused, bool byKeyboard = false) override;
    void onFocusGained(bool byKeyboard) override;
    void onFocusLost() override;
    bool isFocused() const { return getFocused(); }

    void setMargin(const Margin& margin);
    void setContentPadding(Margin padding) override;
    Margin getMargin() const { return m_margin; }

    // ── Property system overrides ──
    int setBoolProperty(const char* prop, int value) override;
    int setIntProperty(const char* prop, int value) override;
    int setFloatProperty(const char* prop, float value) override;   // CR20261127001：font-size Float 别名
    int setStringProperty(const char* prop, const char* value) override;
    int setEnumProperty(const char* prop, const char* value) override;
    int getBoolProperty(const char* prop, int& out) override;
    int getIntProperty(const char* prop, int& out) override;
    int getFloatProperty(const char* prop, float& out) override;    // CR20261127001
    int getStringProperty(const char* prop, const char*& out) override;
    int getEnumProperty(const char* prop, const char*& out) override;
    int setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) override;
};

class EditBoxBuilder {
private:
    shared_ptr<EditBox> m_editBox;
public:
    EditBoxBuilder(Control *parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);

    EditBoxBuilder& setBackgroundStateColor(StateColor stateColor);
    EditBoxBuilder& setBorderStateColor(StateColor stateColor);
    EditBoxBuilder& setTextStateColor(StateColor stateColor);

    EditBoxBuilder& setText(const std::string& text);
    EditBoxBuilder& setPlaceholder(const std::string& placeholder);
    EditBoxBuilder& setPasswordMode(bool enable);
    EditBoxBuilder& setPasswordChar(char c);
    EditBoxBuilder& setFont(FontName fontName);
    EditBoxBuilder& setFontSize(int size);
    EditBoxBuilder& setAlignmentMode(AlignmentMode mode);
    EditBoxBuilder& setOnTextChanged(EditBox::OnTextChangedHandler handler);
    EditBoxBuilder& setOnEnter(EditBox::OnEnterHandler handler);
    EditBoxBuilder& setId(int id);
    EditBoxBuilder& setTransparent(bool isTransparent);

    shared_ptr<EditBox> build(void);
};

#endif
