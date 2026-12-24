// ============================================================================
// TabControl.h -- 选项卡控件（四方向页签条 + 内容区，一体自绘）
// 设计：design/TabControl_Analysis.md（决策点 1-8 已拍板）
// ============================================================================
#pragma once

#include "ControlBase.h"
#include <functional>

enum class TabPosition {
    Top,     // 缺省：页签条在上
    Bottom,  // 页签条在下
    Left,    // 页签条在左（竖排堆叠，文字不旋转）
    Right    // 页签条在右
};

struct TabPage {
    std::string title;
    std::shared_ptr<Control> page;            // 页面控件（任意 Control）
    std::shared_ptr<Control> leadingControl;  // 可选：页签图标/槽控件（宿主拥有，挂树）
    bool leadingInteractive = false;          // CR20261121001：声明式槽=true（命中抑制页签切换）；CABI legacy=false
    std::shared_ptr<Control> trailingControl; // CR20261223001：末尾槽（宿主拥有，挂树）
    bool trailingInteractive = false;         // 声明式槽=true（命中抑制页签切换）；CABI legacy=false
    SRect tabRect;                            // 当前视觉局部矩形（应用滚动偏移；无溢出与旧版一致）
};

class TabControl : public ControlImpl {
    friend class TabControlBuilder;
public:
    using OnTabChange = std::function<void(std::shared_ptr<TabControl>, int index)>;

    TabControl(Control* parent, const SRect& rect, float xScale = 1.0f, float yScale = 1.0f);

    // ── 数据操作 ──
    int  addTab(const std::string& title, std::shared_ptr<Control> page);
    void insertTab(int index, const std::string& title, std::shared_ptr<Control> page);
    void removeTab(int index);
    // P0-91：页序调整（完整 TabPage 迁移；currentIndex 重映射）；越界/同位返回 false
    bool moveTab(int from, int to);
    int  getTabCount() const { return static_cast<int>(m_tabs.size()); }
    const std::vector<TabPage>& getTabs() const { return m_tabs; }

    void setCurrentIndex(int index);
    int  getCurrentIndex() const { return m_currentIndex; }

    void setTabText(int index, const std::string& title);
    void setTabPage(int index, std::shared_ptr<Control> page);
    void setTabLeadingControl(int index, std::shared_ptr<Control> ctl);
    void setTabLeadingInteractive(int index, bool interactive);
    void setTabTrailingControl(int index, std::shared_ptr<Control> ctl);
    void setTabTrailingInteractive(int index, bool interactive);

    // ── 外观 ──
    void setPosition(TabPosition pos);
    TabPosition getPosition() const { return m_position; }
    void setFontSize(float px);
    float getFontSize() const { return m_fontSize; }

    void setOnTabChange(OnTabChange cb) { m_onTabChange = std::move(cb); }

    // CR20261223001：窗口失焦通知/隐藏/禁用时取消滚动条拖动
    void cancelScrollDrag();
    void onMouseLeave(float x, float y) override;

    // ── 引擎接口 ──
    void draw(void) override;
    bool handleEvent(std::shared_ptr<Event> event) override;
    void setRect(SRect rect) override;
    void setVisible(bool visible) override;
    void setEnable(bool enable) override;

    // ── 属性系统 ──
    int setStateColorProperty(const char* prop, StateColor stateColor) override;   // P032：page-background
    int getStateColorProperty(const char* prop, StateColor& out) override;
    void setTextStateColor(StateColor stateColor) override;      // P0-26：文本四态
    void setTextShadowStateColor(StateColor stateColor) override;  // P0-26：阴影色四态
    int setColorProperty(const char* prop, SColor color) override;   // P0-26：text 族 + selected-text
    int getColorProperty(const char* prop, SColor& out) override;
    int setBoolProperty(const char* prop, int value) override;       // P0-26：shadow
    int getBoolProperty(const char* prop, int& out) override;
    int setEnumProperty(const char* prop, const char* value) override;
    int getEnumProperty(const char* prop, const char*& out) override;
    int setIntProperty(const char* prop, int value) override;
    int getIntProperty(const char* prop, int& out) override;
    int setFloatProperty(const char* prop, float value) override;
    int getFloatProperty(const char* prop, float& out) override;

private:
    void relayout();
    void relayoutInternal();
    void ensureFont();
    int  hitTestTab(float x, float y) const;   // 命中页签索引；-1 未命中（绝对坐标）
    void applyCurrentPage();          // show/hide + setRect 内容区
    void drawTabBar();
    void drawScrollBar();

    // CR20261223001：页签溢出滚动
    bool  isHorizontalTabs() const { return m_position == TabPosition::Top || m_position == TabPosition::Bottom; }
    bool  hasScrollBar() const;
    bool  isScrollBarVisible() const;   // CR20261223003：默认隐藏，仅 bar hover / 拖动时显示
    bool  screenToLocal(float px, float py, float& lx, float& ly) const;
    bool  pointInTabBar(float lx, float ly) const;
    bool  pointInRect(const SRect& r, float x, float y) const;
    SRect scrollBarBandRect() const;
    bool  isSlotChild(const Control* c) const;
    void  rebuildScrollVisualGeometry();
    void  updateScrollTrackGeometry();
    void  ensureCurrentTabVisible();
    void  applyTabScroll(float newScroll);

    std::vector<TabPage> m_tabs;
    StateColor m_pageBackground{StateColor::Type::Background};   // P032：页背景四态（转发所有页）
    int m_currentIndex = -1;
    TabPosition m_position = TabPosition::Top;
    float m_fontSize = 13.0f;
    FontName m_fontName = FontName::HarmonyOS_Sans_SC_Regular;   // P0-26：字体名可配
    StateColor m_textColor;                                       // P0-26：页签文字四态（ctor 设 normal 缺省）
    SColor m_selectedTextColor{235, 235, 235};                    // P0-26：选中页签文字色（selected-text）
    StateColor m_textShadowColor;                                 // P0-26：阴影色（四态）
    bool   m_shadowEnabled = false;
    SPoint m_shadowOffset{1, 1};
    float m_padding = 8.0f;
    int m_hoveredTab = -1;
    // P0-90：页签条配色（ctor 初始化为原硬编码常量）
    SColor m_normTabColor;
    SColor m_hoverTabColor;
    SColor m_selTabColor;
    SColor m_scrollbarThumbColor;   // CR20261223003：滚动条滑块色（原选中指示条色键硬改名）
    SColor m_contentBgColor;
    SRect m_contentRect;              // 内容区（相对控件原点）
    OnTabChange m_onTabChange;
    SharedFont m_font;

    // CR20261223001：页签溢出滚动状态（逻辑局部坐标）
    float m_tabScroll = 0.0f;
    float m_maxTabScroll = 0.0f;
    SRect m_tabBarRect;
    SRect m_scrollTrackRect;
    SRect m_scrollThumbRect;
    bool  m_scrollDragging = false;
    float m_scrollDragOffset = 0.0f;
    bool  m_tabBarHovered = false;       // CR20261223003：整个页签条 hover / 滚轮进入即显示滚动条
    std::vector<float> m_tabContentPos;    // 未滚动内容坐标（横排=X / 竖排=Y）
    std::vector<float> m_tabContentSize;   // 页签沿滚动轴尺寸（横排=宽 / 竖排=高）
    bool  m_inScrollLayout = false;
    bool  m_scrollLayoutPending = false;
};

// ── 声明式 Builder（LabelBuilder 同款惯例）──
class TabControlBuilder {
private:
    std::shared_ptr<TabControl> m_tc;
public:
    TabControlBuilder(Control* parent, SRect rect, float xScale = 1.0f, float yScale = 1.0f);
    TabControlBuilder& setPosition(TabPosition pos);
    TabControlBuilder& setFontSize(float px);
    TabControlBuilder& addTab(const std::string& title, std::shared_ptr<Control> page);
    TabControlBuilder& setCurrentIndex(int index);
    TabControlBuilder& setOnTabChange(TabControl::OnTabChange cb);
    std::shared_ptr<TabControl> build(void);
};
