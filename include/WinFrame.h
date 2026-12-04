// 由AI(DeepSeek V4 Flash)生成，可能不完整或有错误，请自行检查和修改
#ifndef WinFrameH
#define WinFrameH
#include <memory>
#include "Panel.h"
#include "Label.h"
#include "Button.h"
#include "GraphTool.h"
#include "ConstDef.h"
#include "Cursor.h"

using GraphTool::SColor;

class WinFrame : public Panel
{
    friend class WinFrameBuilder;

    static constexpr uint8_t kLeft   = 0x01;
    static constexpr uint8_t kRight  = 0x02;
    static constexpr uint8_t kTop    = 0x04;
    static constexpr uint8_t kBottom = 0x08;
    static constexpr float MIN_WIDTH   = 100.0f;
    static constexpr float MIN_HEIGHT  = 60.0f;

private:
    shared_ptr<Panel>  m_titleBar;
    shared_ptr<Label>  m_titleLabel;
    FontName m_fontName = FontName::HarmonyOS_Sans_SC_Regular;   // P032：标题字体名（读回）
    int      m_titleFontSize = 14;                               // P032：标题字号（读回）
    shared_ptr<Button> m_closeButton;
    shared_ptr<Panel>  m_clientPanel;
    string m_title;

    bool    m_dragging;
    SPoint  m_dragOffset;

    bool    m_resizing;
    uint8_t m_resizeFlags;
    SRect   m_startScreenRect;
    SRect   m_startLocalRect;
    SPoint  m_resizeStartMouse;

    float   m_edgeMargin;
    bool    m_resizable;
    uint8_t m_lastEdgeFlags;

    SColor m_winFrameBg;
    SColor m_winFrameBorderColor;
    SColor m_titleBarBg;
    SColor m_titleTextColor;
    SColor m_closedTextColor;
    bool   m_closeOnClickOutside;
    bool   m_closeOnEsc;
    bool   m_confirmVisible;
    float  m_closedFontSize;

    Cursor *m_cursorDefault;
    Cursor *m_cursorSizeWE;
    Cursor *m_cursorSizeNS;
    Cursor *m_cursorSizeNWSE;
    Cursor *m_cursorSizeNESW;

    void bringToFront();
    SPoint screenToLocal(float screenX, float screenY);
    void setResizeCursor(uint8_t flags);

public:
    WinFrame(Control* parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);
    ~WinFrame();

    void create(void) override;

    bool handleEvent(shared_ptr<Event> event) override;

    void onFocusScopeActivated() override;

    void show(void) override;
    void hide(void) override;
    void setRect(SRect rect) override;

    shared_ptr<Panel>  getTitleBar()    const { return m_titleBar; }
    shared_ptr<Label>  getTitleLabel()  const { return m_titleLabel; }
    shared_ptr<Button> getCloseButton() const { return m_closeButton; }
    shared_ptr<Panel>  getClientPanel() const { return m_clientPanel; }

    void setWinFrameBGColor(const SColor& color);
    void setWinFrameBorderColor(const SColor& color);
    void setTitleBarBGColor(const SColor& color);
    void setTitleTextColor(const SColor& color);
    // CR20261203004：关闭按钮背景四态（颜色别名 / 内嵌 fixture 共用）
    void setCloseButtonBackgroundStateColor(const StateColor& sc);

    void setEdgeMargin(float margin) { m_edgeMargin = margin; }
    float getEdgeMargin() const { return m_edgeMargin; }

    void setTitle(const string& title);
    // 状态联动：WinFrame 状态变化时同步内部标题 Label（Label::draw 按自身 state 取色；disabled 生效）
    void setState(ControlState state) override;
    string getTitle() const { return m_title; }
    void addToClient(shared_ptr<Control> control);

    void setResizable(bool resizable) { m_resizable = resizable; }
    bool isResizable() const { return m_resizable; }

    // ── Property system overrides ──
    void setBackgroundStateColor(StateColor stateColor) override;   // P032：bg 两态 → ClientPanel
    void setBorderStateColor(StateColor stateColor) override;       // P032：border 两态 → 整体窗框（基类存储）
    StateColor getBackgroundStateColor(void) override;              // 读回（从 ClientPanel 组装）
    int setColorProperty(const char* prop, SColor color) override;
    int setBoolProperty(const char* prop, int value) override;
    int setFloatProperty(const char* prop, float value) override;
    int setStringProperty(const char* prop, const char* value) override;
    int setEnumProperty(const char* prop, const char* value) override;   // P032：font 名
    int setIntProperty(const char* prop, int value) override;            // P032：font-size
    int getColorProperty(const char* prop, SColor& out) override;
    int getBoolProperty(const char* prop, int& out) override;
    int getFloatProperty(const char* prop, float& out) override;
    int getStringProperty(const char* prop, const char*& out) override;
    int getEnumProperty(const char* prop, const char*& out) override;
    int getIntProperty(const char* prop, int& out) override;
    int getPtrProperty(const char* prop, void*& out) override;
};

class WinFrameBuilder
{
private:
    shared_ptr<WinFrame> m_winFrame;
public:
    WinFrameBuilder(Control* parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);

    WinFrameBuilder& setWinFrameBGColor(const SColor& color);
    WinFrameBuilder& setWinFrameBorderColor(const SColor& color);
    WinFrameBuilder& setTitleBarBGColor(const SColor& color);
    WinFrameBuilder& setClientBGColor(const SColor& color);

    WinFrameBuilder& setTitle(const string& title);
    WinFrameBuilder& setTitleFont(FontName font);
    WinFrameBuilder& setTitleFontSize(int size);
    WinFrameBuilder& setTitleTextColor(const SColor& color);
    WinFrameBuilder& setTitleAlignment(AlignmentMode align);

    WinFrameBuilder& setEdgeMargin(float margin);
    WinFrameBuilder& setResizable(bool resizable);

    WinFrameBuilder& addToClient(shared_ptr<Control> control);

    using OnClickHandler = std::function<void(shared_ptr<Control>)>;
    WinFrameBuilder& setOnClose(OnClickHandler handler);

    shared_ptr<WinFrame> build(void);
};
#endif // WinFrameH
