#ifndef LabelH
#define LabelH

#include <unordered_map>
#include <string>
#include <vector>
#include <functional>
#include "ConstDef.h"
#include "ControlBase.h"
#include "Font.h"
#include "Cursor.h"

enum class LabelState {
    Normal,
    Hover,
    Pressed
};

enum class AlignmentMode: int{
    AM_TOP_LEFT,
    AM_MID_LEFT,
    AM_BOTTOM_LEFT,

    AM_TOP_RIGHT,
    AM_MID_RIGHT,
    AM_BOTTOM_RIGHT,

    AM_TOP_CENTER,
    AM_CENTER,
    AM_BOTTOM_CENTER
};

enum class LabelDirection: int{
    LD_LEFT_TO_RIGHT = 4,
    LD_RIGHT_TO_LEFT,
    LD_TOP_TO_BOTTOM,
    LD_BOTTOM_TO_TOP
};

// CR20261215002：9 宫格 alignment 解析/格式化共用 helper（大小写不敏感）。
bool parseAlignmentMode(const char* value, AlignmentMode& out);
const char* alignmentModeToString(AlignmentMode mode);

class Label: public ControlImpl {
    friend class LabelBuilder;
    using OnClickHandler = std::function<void (shared_ptr<Label>)>;
    using OnPropertyChangedHandler = std::function<void (shared_ptr<Label>)>;
private:
    SharedFont m_font;
    shared_ptr<vector<char>> m_fontData;
    SPoint m_translatedPos;
    Cursor *m_hoverCursor;
    Cursor *m_defaultCursor;

    SPoint m_shadowOffset;
    float m_textShadowBlur = 0.0f;   // CR20261112001：字形柔光（0=旧硬阴影）
    AlignmentMode m_AlignmentMode;
    int m_fontSize;
    string m_caption;
    bool m_shadowEnabled;
    bool m_fontScaleDirty;
    int m_loadedFontPixelSize = -1;   // CR20261216001：已加载字体的像素字号（量化缓存）
    int m_fontLoadCount = 0;          // CR20261216001：字体实际加载次数（测试/性能断言）
    FontName m_fontName;
    fs::path m_fontFile;
    std::string m_fontResourceId;   // font-resource 内存字体引用：parse 阶段记忆，create() 补读
    int m_fontStyle;
    SRect m_hotRect;

    OnClickHandler m_onClick;
    OnPropertyChangedHandler m_onPropertyChanged;

    std::vector<std::string> m_lines;
    std::vector<SPoint> m_lineOffsets;
    int m_defaultLineHeight;
    int m_lineHeight;
    bool m_enableExpand;
    bool m_clickable;
    bool m_textTruncated = false;   // CR20261127004：本帧发生宽度截断（expand=false）
    bool m_mousePressed = false;   // 本次按下命中（ControlImpl 先切态，不能再用 m_state 判定点击）
    SRect m_originalRect;
    bool m_debugDraw;
    float m_defaultLineSpacingRatio;
    int m_lineSpacing;

    int m_reentryCounter;

    std::vector<void*> m_cachedTexts;

private:
    void recreate() override;
    void releaseFont(void);
    void releaseTexts(void);
    void loadFromFile(void);
    void loadFromFile(fs::path filePath);   // 任意字体文件路径（font-file 属性）→ 走 provider 查询
    void loadFromResource(string resourceId);
    void createMultilineText(void);
    void rebuildTextCachesOnly(void);   // CR20261216001：字号像素不变时轻量重建文本布局/缓存
    void computeLineOffsets(void);
    void truncateLine(string& line, float maxWidth);
    SSize getTextSize(const string& text);
    float getStringWidth(const string& text);

public:
    Label(Control *parent, SRect rect, float xScale=1.0f, float yScale=1.0f);
    ~Label(void);
    void setContentPadding(Margin padding) override;   // CR20261129002：主题 padding 映射到文本内边距
    // CR20261212001：解析期 DeferRecreate 结束后重建文本/字体缓存（仅内部复合控件调用）。
    void rebuildAfterDeferredParse();
    void create(void) override;
    void update(void) override;
    void draw(void) override;
    bool handleEvent(shared_ptr<Event> event) override;
    void setRect(SRect rect) override;
    void setParent(Control *parent) override;
    void refreshScaleWith(float parentXX, float parentYY) override;
    SRect getHotRect(void);

    SharedFont getFont() const { return m_font; }
    void setCaption(string caption);
    string getCaption(void) const;
    void setFont(FontName fontName);
    void setAlignmentMode(AlignmentMode Alignment);
    AlignmentMode getAlignmentMode(void) const;
    void setMargin(Margin margin) override;
    void setFontSize(int fontSize);
    int getFontSize(void) const { return m_fontSize; }
    int getLoadedFontPixelSizeForTest() const { return m_loadedFontPixelSize; }
    int getFontLoadCountForTest() const { return m_fontLoadCount; }
    FontName getFontName(void) const { return m_fontName; }   // CR20261116001：CheckBox 快照回读
    void setShadow(bool enabled);
    void setShadowOffset(SPoint offset);
    // 阴影状态读取（#12：宿主属性转发读；单一事实来源 = Label 自身）
    bool isShadowEnabled() const { return m_shadowEnabled; }
    SPoint getShadowOffset() const { return m_shadowOffset; }
    void setOnClick(OnClickHandler handler);
    void setOnPropertyChanged(OnPropertyChangedHandler handler);

    void setLineHeight(int height);
    int getLineHeight() const;

    void setLineSpacingRatio(float spacingRatio);
    float getLineSpacingRatio() const { return m_defaultLineSpacingRatio; }

    void setDebugDraw(bool enabled);
    bool getDebugDraw() const { return m_debugDraw; }

    void setEnableExpand(bool enable);
    bool getEnableExpand() const;

    void setClickable(bool clickable);

    void SetFontStyle(int fontStyle);
    int  GetFontStyle() const { return m_fontStyle; }

    // ── Property system overrides ──
    int setBoolProperty(const char* prop, int value) override;
    int setIntProperty(const char* prop, int value) override;
    int setFloatProperty(const char* prop, float value) override;
    int setStringProperty(const char* prop, const char* value) override;
    int setEnumProperty(const char* prop, const char* value) override;
    int getBoolProperty(const char* prop, int& out) override;
    int getIntProperty(const char* prop, int& out) override;
    int getFloatProperty(const char* prop, float& out) override;
    int getStringProperty(const char* prop, const char*& out) override;
    int getEnumProperty(const char* prop, const char*& out) override;
    int setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) override;
};

class LabelBuilder {
private:
    shared_ptr<Label> m_label;
public:
    LabelBuilder(Control *parent, SRect rect, float xScale=1.0f, float yScale=1.0f);
    LabelBuilder& setTextStateColor(StateColor stateColor);
    LabelBuilder& setTextShadowStateColor(StateColor stateColor);
    LabelBuilder& setCaption(string caption);
    LabelBuilder& setFont(FontName fontName);
    LabelBuilder& setAlignmentMode(AlignmentMode Alignment);
    LabelBuilder& setFontSize(int fontSize);
    LabelBuilder& setMargin(Margin margin);
    LabelBuilder& setShadow(bool enabled);
    LabelBuilder& setShadowOffset(SPoint offset);
    LabelBuilder& setOnClick(Label::OnClickHandler handler);
    LabelBuilder& setOnPropertyChanged(Label::OnPropertyChangedHandler handler);
    LabelBuilder& setId(int id);

    LabelBuilder& setLineHeight(int height);

    LabelBuilder& setEnableExpand(bool enable);

    LabelBuilder& setClickable(bool clickable);

    LabelBuilder& setBorderStateColor(StateColor stateColor);

    LabelBuilder& setDebugDraw(bool enabled);

    LabelBuilder& SetFontStyle(int fontStyle);

    shared_ptr<Label> build(void);
};
#endif  // LabelH