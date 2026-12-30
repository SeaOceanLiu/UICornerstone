#ifndef ControlBaseH
#define ControlBaseH
#include <memory>
#include <vector>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include "SColor.h"
#include "ConstDef.h"
#include "PropertyNames.h"
#include "UIContext.h"
#include "Utility.h"
#include "EventQueue.h"
#include "TextRenderer.h"
#include "InputBackend.h"
#include "ResourceProvider.h"
#include "FocusManager.h"
#include "RenderDevice.h"

using namespace std;

enum class ControlState {
    Disabled,
    Normal,
    Hover,
    Pressed
};
// CR20261116002：box-shadow 状态规格（前向声明；完整定义在 ShadowRenderer.h）
namespace ShadowRenderer { struct ShadowSpec; }
class StateColor{
protected:
    SColor normal;
    SColor hover;
    SColor pressed;
    SColor disabled;
public:
    enum class Type{
        Background,
        Border,
        Text,
        TextShadow
    };
    // P0-106：显式设置标记（bit0=hover / bit1=pressed / bit2=disabled）。
    // 未显式设置的态在 getter 中解析为该组"当前 normal"（动态跟随 setNormal）。
    unsigned char stateFlags = 0;
    StateColor(SColor n, SColor h, SColor a, SColor d):normal(n), hover(h), pressed(a), disabled(d), stateFlags(7){}
    StateColor(StateColor::Type colorType=StateColor::Type::Background):
        normal(colorType == StateColor::Type::Background ? ConstDef::DEFAULT_NORMAL_COLOR :
                colorType == StateColor::Type::Border ? ConstDef::DEFAULT_BORDER_NORMAL_COLOR :
                colorType == StateColor::Type::Text ? ConstDef::DEFAULT_TEXT_NORMAL_COLOR :
                    ConstDef::DEFAULT_TEXT_SHADOW_NORMAL_COLOR),
        // P0-106：未显式设置 hover/pressed/disabled → 解析时回退"当前 normal"（动态跟随；
        // setNormal 后未设态自动生效）。历史缺省观感由主题/布局显式设色接管。
        hover(normal), pressed(normal), disabled(normal)
    {}
    // 赋值构造函数
    StateColor(const StateColor& p):normal(p.normal), hover(p.hover), pressed(p.pressed), disabled(p.disabled), stateFlags(p.stateFlags){}
    StateColor(const StateColor&& p):normal(p.normal), hover(p.hover), pressed(p.pressed), disabled(p.disabled), stateFlags(p.stateFlags){}
    StateColor& operator=(const StateColor& p){
        normal = p.normal;
        hover = p.hover;
        pressed = p.pressed;
        disabled = p.disabled;
        stateFlags = p.stateFlags;
        return *this;
    }
    StateColor& operator=(const StateColor&& p){
        normal = p.normal;
        hover = p.hover;
        pressed = p.pressed;
        disabled = p.disabled;
        stateFlags = p.stateFlags;
        return *this;
    }

    StateColor& setNormal(SColor color){
        normal = color;
        return *this;
    }
    SColor getNormal(void) const {
        return normal;
    }
    StateColor& setHover(SColor color){
        hover = color;
        stateFlags |= 1;   // P0-106：显式设置
        return *this;
    }
    SColor getHover(void){
        return (stateFlags & 1) ? hover : normal;   // 未显式设置 → 回退当前 normal（动态）
    }
    StateColor& setPressed(SColor color){
        pressed = color;
        stateFlags |= 2;
        return *this;
    }
    SColor getPressed(void){
        return (stateFlags & 2) ? pressed : normal;
    }
    StateColor& setDisabled(SColor color){
        disabled = color;
        stateFlags |= 4;
        return *this;
    }
    SColor getDisabled(void){
        return (stateFlags & 4) ? disabled : normal;
    }
    // P0-106：清除显式位（供"两态声明"等场景——pressed/disabled 回退 normal 且不置位）
    StateColor& clearHover(){    stateFlags &= (unsigned char)~1; hover = normal;    return *this; }
    StateColor& clearPressed(){  stateFlags &= (unsigned char)~2; pressed = normal;  return *this; }
    StateColor& clearDisabled(){ stateFlags &= (unsigned char)~4; disabled = normal; return *this; }
    StateColor& set(StateColor::Type type, SColor color){
        switch (type)
        {
        case StateColor::Type::Background:
            normal = color;
            break;
        case StateColor::Type::Border:
            normal = color;
            break;
        case StateColor::Type::Text:
            normal = color;
            break;
        default:
            break;
        }
        return *this;
    }
    SColor get(StateColor::Type type){
        switch (type)
        {
        case StateColor::Type::Background:
            return normal;
        case StateColor::Type::Border:
            return normal;
        case StateColor::Type::Text:
            return normal;
        default:
            return normal;
        }
    }
};

// 控件类型枚举：子类构造函数设置 m_type，基类 getControlType() 返回。
// 与 JSON "type" 值一一对应（小写 kebab-case），需字符串时经枚举转常量。
enum class ControlType {
    None,
    Label, Button, EditBox, ComboBox, TextArea, CheckBox,
    ProgressBar, Slider, ScrollBar, Panel, WinFrame, ColorPicker,
    Splitter, TreeView, NumericUpDown, Popup, ConfirmPopup, Dialog,
    MenuItem, MenuPanel, MenuBar, Image, Animation, HandleControl, Shape,
    ListView, StatusBar, TabControl, CodeEditor
};

class Control{
protected:
    // 事件队列
    EventQueue *m_eventQueueInstance = nullptr;
    // 所属实例上下文（多实例：每个控件指向自己的 UIContext）
    UIContext* m_context = nullptr;

    virtual void recreate() = 0; //重新创建控件，主要用于在一些属性改变时需要重新创建控件的情况，比如大小改变，位置改变等

public:
    explicit Control(UIContext* ctx = nullptr) : m_context(ctx) {}
    virtual ~Control() = default;

    UIContext* getContext() const { return m_context; }
    // 同步 m_eventQueueInstance：事件投递必须指向所属实例的队列。
    // 多实例两阶段创建：控件先以 null context 创建（字体等延迟加载），
    // 挂入控件树（addControl/setContext）后由 ControlImpl::setContext
    // 传播 context 并触发 recreate() 重建资源。
    virtual void setContext(UIContext* ctx) {
        m_context = ctx;
        m_eventQueueInstance = ctx ? ctx->eventQueue : nullptr;
    }

    // === Focus API ===
    virtual void setFocused(bool focused, bool byKeyboard = false) = 0;
    virtual void setFocusByKeyboard(bool byKeyboard) = 0;   // CR20261223002：已聚焦控件刷新来源（不触发回调）
    virtual bool getFocused() const = 0;
    virtual bool isMouseInside() const = 0;
    virtual bool isFocusable() const = 0;
    virtual int  getTabIndex() const = 0;
    virtual void setTabIndex(int index) = 0;
    virtual void setFocusable(bool focusable) = 0;
    virtual void onFocusGained(bool byKeyboard) = 0;
    virtual void onFocusLost() = 0;
    virtual void onFocusScopeActivated() = 0;  // 键盘切换（CTRL+Tab）将焦点 scope 激活时调用，如 WinFrame 提升到顶层
    virtual void setShowFocusRing(bool show) = 0;
    virtual void setFocusRingAlwaysVisible(bool always) = 0;
    virtual void setFocusRingColor(SColor color) = 0;
    virtual void setFocusRingStyle(FocusRingStyle style) = 0;
    virtual bool getShowFocusRing() const = 0;
    virtual bool getFocusRingAlwaysVisible() const = 0;
    virtual SColor getFocusRingColor() const = 0;
    virtual FocusRingStyle getFocusRingStyle() const = 0;
    virtual bool isFocusBoundary() const = 0;
    virtual void setFocusBoundary(bool boundary) = 0;

    virtual void create(void) = 0;  // 初始创建控件，缺省情况下只有初始创建控件后，才能显示和处理事件
    virtual void setId(int id) = 0;
    virtual int getId(void) const = 0;
    virtual void update(void) = 0;
    virtual void beforeDraw() = 0;
    virtual void afterDraw() = 0;
    virtual void draw(void) = 0;
    virtual void resized(SRect newRect) = 0;
    virtual void moved(SRect newRect) = 0;
    virtual bool handleEvent(shared_ptr<Event> event) = 0;  //事件处理，返回值表示是否处理了该事件，true表示处理了，false表示未处理
    virtual bool beforeEventHandlingWatcher(shared_ptr<Event> event) = 0;  //事件通知，返回值表示是否吃掉该事件，true表示吃掉，即不再传递给后续控件，false表示未吃掉
    virtual bool afterEventHandlingWatcher(shared_ptr<Event> event) = 0;  //事件通知，返回值表示是否吃掉该事件，true表示吃掉，即不再传递给后续控件，false表示未吃掉
    // virtual shared_ptr<Control> addControl(shared_ptr<Control> child) = 0;
    virtual void addControl(shared_ptr<Control> child) = 0;
    virtual void removeControl(shared_ptr<Control> child) = 0;
    virtual void setParent(Control *parent) = 0;
    virtual Control* getParent(void) = 0;
    virtual void setRect(SRect rect) = 0;
    virtual SRect getRect(void) = 0;
    // 本地设计矩形（组件实例根外部 getRect() 为 R、本地设计矩形为 D；普通控件二者相同）。
    // 供父链内部布局读取（如 Actor match-parent-rect / MenuBar 父宽），跨 Control* 可访问。
    virtual SRect getLocalRect(void) = 0;
    // 外部矩形到视觉尺寸的换算系数（普通控件=getScaleXX；组件实例根排除 R/D 派生缩放）。
    virtual float getRectScaleXX(void) = 0;
    virtual float getRectScaleYY(void) = 0;
    virtual float getScaleXX(void) = 0;
    virtual float getScaleYY(void) = 0;
    virtual void setScaleX(float xScale=1.0f) = 0;
    virtual void setScaleY(float yScale=1.0f) = 0;
    // 父链缩放变更后整棵子树复合缩放刷新（child 视角，虚分派到被刷新的节点，
    // 非树成员子控件经覆写收口）。parentXX/YY = 父当前复合值。
    virtual void refreshScaleWith(float parentXX, float parentYY) {}
    virtual void show(void) = 0;
    virtual void hide(void) = 0;
    virtual void setVisible(bool visible) = 0;
    virtual bool getVisible(void) = 0;
    virtual void setEnable(bool enable) = 0;
    virtual bool getEnable(void) = 0;
    virtual RenderDevice* getRenderDevice(void) = 0;
    virtual void setRenderDevice(RenderDevice* device) = 0;
    virtual TextRenderer* getTextRenderer(void) = 0;
    virtual void setTextRenderer(TextRenderer* renderer) = 0;
    virtual InputBackend* getInputBackend(void) = 0;
    virtual void setInputBackend(InputBackend* backend) = 0;
    virtual ResourceProvider* getResourceProvider(void) = 0;
    virtual void setResourceProvider(ResourceProvider* provider) = 0;
    virtual shared_ptr<Control> getThis(void) = 0;
    virtual SRect getDrawRect(void) = 0;
    virtual SRect mapToDrawRect(SRect rect) = 0;
    virtual SPoint mapToDrawPoint(SPoint point) = 0;
    virtual SPoint mapViewportToCanvas(SPoint point) = 0;
    virtual bool isContainsPoint(float x, float y) = 0; //判断点是否在控件内

    // 鼠标进入/退出回调函数
    virtual void onMouseEnter(float x, float y) = 0;
    virtual void onMouseLeave(float x, float y) = 0;

    virtual void setTransparent(bool isTransparent) = 0; //设置控件背景是否透明
    virtual bool getTransparent(void) = 0;
    virtual void setState(ControlState state) = 0;  //设置控件相关状态，需要控件自行处理状态变化
    virtual ControlState getState(void) = 0;  //获取控件相关状态
    // 状态相关设置接口
    virtual void setBackgroundStateColor(StateColor stateColor) = 0;
    virtual void setBorderStateColor(StateColor stateColor) = 0;
    virtual void setTextStateColor(StateColor stateColor) = 0;
    virtual void setTextShadowStateColor(StateColor stateColor) = 0;
    virtual StateColor getBackgroundStateColor(void) = 0;
    virtual StateColor getBorderStateColor(void) = 0;
    virtual StateColor getTextStateColor(void) = 0;
    virtual StateColor getTextShadowStateColor(void) = 0;

    virtual void setNormalStateBGColor(SColor color) = 0;
    virtual void setHoverStateBGColor(SColor color) = 0;
    virtual void setPressedStateBGColor(SColor color) = 0;
    virtual void setDisabledStateBGColor(SColor color) = 0;
    virtual void setNormalStateBDColor(SColor color) = 0;
    virtual void setHoverStateBDColor(SColor color) = 0;
    virtual void setPressedStateBDColor(SColor color) = 0;
    virtual void setDisabledStateBDColor(SColor color) = 0;
    virtual void setTextNormalStateColor(SColor color) = 0;
    virtual void setTextHoverStateColor(SColor color) = 0;
    virtual void setTextPressedStateColor(SColor color) = 0;
    virtual void setTextDisabledStateColor(SColor color) = 0;
    virtual void setTextShadowNormalStateColor(SColor color) = 0;
    virtual void setTextShadowHoverStateColor(SColor color) = 0;
    virtual void setTextShadowPressedStateColor(SColor color) = 0;
    virtual void setTextShadowDisabledStateColor(SColor color) = 0;

    virtual SColor getBGColor(void) = 0;
    virtual SColor getBorderColor(void) = 0;
    virtual void setBorderVisible(bool isVisible) = 0;
    virtual bool getBorderVisible(void) = 0;
    virtual Margin getMargin(void) const = 0;

    // ── Property system (string-based, multi-type) ──
    virtual int setColorProperty(const char* prop, SColor color) { return 0; }
    virtual int setStateColorProperty(const char* prop, StateColor stateColor) { return 0; }
    virtual int setBoolProperty(const char* prop, int value) { return 0; }
    virtual int setIntProperty(const char* prop, int value) { return 0; }
    virtual int setFloatProperty(const char* prop, float value) { return 0; }
    virtual int setStringProperty(const char* prop, const char* value) { return 0; }
    virtual int setEnumProperty(const char* prop, const char* value) { return 0; }
    virtual int setPtrProperty(const char* prop, void* value) { return 0; }

    // ── Getter Property system ──
    virtual int getColorProperty(const char* prop, SColor& out) { return 0; }
    virtual int getStateColorProperty(const char* prop, StateColor& out) { return 0; }
    virtual int getBoolProperty(const char* prop, int& out) { return 0; }
    virtual int getIntProperty(const char* prop, int& out) { return 0; }
    virtual int getFloatProperty(const char* prop, float& out) { return 0; }
    virtual int getStringProperty(const char* prop, const char*& out) { return 0; }
    virtual int getEnumProperty(const char* prop, const char*& out) { return 0; }
    virtual int getPtrProperty(const char* prop, void*& out) { return 0; }

    // ── 控件类型（枚举，构造时由子类设置；需字符串时经枚举转常量）──
    ControlType getControlType() const { return m_ctlType; }

protected:
    ControlType m_ctlType = ControlType::None;

public:
    // ── Callback system ──
    // event: event name (e.g. "click", "value-changed"), not "on" prefixed
    virtual int setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) { return 0; }
};

class ControlImpl: virtual public Control, public enable_shared_from_this<ControlImpl>{
protected:
    bool m_isCreated;
    int m_id;
    shared_ptr<class ContextMenu> m_contextMenu;   // 右键上下文菜单（决策点 2-B；内嵌/SetPtr 强持有）
    weak_ptr<class ContextMenu> m_contextMenuRef;  // CR20261211005：context-menu-id 延迟弱绑定（布局池持有）
    Control* m_capturedChild = nullptr;           // P0-114：MouseDown 消费子控件（Up/Move 优先）
    bool m_visible;
    bool m_enable;
    float m_xScale;
    float m_yScale;
    float m_xxScale;
    float m_yyScale;

    // CR20261216001：组件实例根双矩形（外部 R / 本地设计 D）与派生缩放 s_d = R/D
    bool m_isComponentRoot = false;
    float m_componentDesignW = 0.0f;
    float m_componentDesignH = 0.0f;
    float m_componentDerivedScaleX = 1.0f;
    float m_componentDerivedScaleY = 1.0f;
    SRect m_componentExternalRect{0, 0, 0, 0};
    bool m_componentPctFallbackWarned = false;   // CR16001-CR1：非法百分比 R 回退诊断一次

    StateColor m_bgColor; //背景颜色
    StateColor m_borderColor; //边框颜色
    StateColor m_textColor; //文字颜色
    StateColor m_textShadowColor; //文字阴影颜色

    SharedSurface m_surface;
    RenderDevice *m_renderDevice;
    TextRenderer *m_textRenderer;
    InputBackend *m_inputBackend;
    ResourceProvider *m_resourceProvider;
    SharedTexture m_texture;

    SRect m_rect;
    Margin m_margin;
    Margin m_contentPadding{0.0f, 0.0f, 0.0f, 0.0f};
    float m_cornerRadius = 0.0f;
    SColor m_boxShadowColor{0,0,0,0};
    float m_boxShadowOffsetX = 0.0f;
    float m_boxShadowOffsetY = 0.0f;
    float m_boxShadowRadius = 0.0f;
    float m_boxShadowSpread = 0.0f;
    // CR20261112001：字段级显式标志（Menu 优先级/主题覆盖判定）
    bool m_boxShadowColorSet = false;
    bool m_boxShadowOffsetXSet = false;
    bool m_boxShadowOffsetYSet = false;
    bool m_boxShadowRadiusSet = false;
    bool m_boxShadowSpreadSet = false;
    // CR20261116002：hover/pressed/disabled 状态规格（按字段部分覆盖 normal）
    struct BoxShadowStateValues {
        SColor color{0,0,0,0};
        float offsetX = 0.0f;
        float offsetY = 0.0f;
        float radius = 0.0f;
        float spread = 0.0f;
        unsigned char setMask = 0;   // bit0=color / 1=offset-x / 2=offset-y / 3=radius / 4=spread
    };
    BoxShadowStateValues m_boxShadowState[3];   // Hover / Pressed / Disabled
    uint32_t m_boxShadowThemeStateMask = 0;     // 主题写入位（3 状态 × 5 字段）
    std::vector<std::string> m_themeClasses;
    std::string m_themeCategory;
    std::string m_jsonId;
    std::string m_lastRegisteredId;          // CR20261213002：空 id 后恢复/改名的重索引依据
    std::string m_tooltipText;              // CR20261129003：显式提示文本（属性 "tooltip"）
    Control* m_tooltipHost = nullptr;       // 内部 caption Label 归宿主（CR20261129003）
    bool m_themeEligible = true;
    Control *m_parent;
    vector<shared_ptr<Control>> m_children; //子控件

    bool m_isTransparent;
    // P0-94：拖拽标志（通用布尔属性，经 setBoolProperty 直达）
    bool m_draggable = false;
    bool m_droppable = false;
    bool m_reorderable = false;
    bool m_dragVisual = true;
    float m_dragThreshold = 4.0f;
    SColor m_dragGhostBg{40, 40, 46, 220};      // P0-94：默认视觉主题色（可经属性覆写）
    SColor m_dragGhostText{235, 235, 235};
    SColor m_dragIndicator{0, 122, 204};
    bool m_isBorderVisible;
    bool m_alwaysOnTop = false;
    ControlState m_state;
    // 鼠标进入/退出状态跟踪
    bool m_mouseInside;

    SRect m_frameDrawRect;
    bool m_frameDrawRectValid = false;

    // === Focus state ===
    bool m_focused = false;
    bool m_focusable = false;
    int  m_tabIndex = -1;
    bool m_focusByKeyboard = false;

    // === Focus ring config ===
    bool m_showFocusRing = true;
    bool m_focusRingAlwaysVisible = false;   // CR20261223002：默认仅键盘来源显示焦点环
    SColor m_focusRingColor{66, 133, 244, 255};
    FocusRingStyle m_focusRingStyle = FocusRingStyle::Solid;

    // === Focus scope ===
    bool m_isFocusBoundary = false;

    void recreate(void) override; //重新创建控件，主要用于在一些属性改变时需要重新创建控件的情况，比如大小改变，位置改变等
    // CR20261203005：宿主 create() 末尾回放内嵌部件配置；薄委托，不持 json。
    void applyEmbeddedConfigs();
    // 保持 alwaysOnTop 子控件在 children 末尾
    void stabilizeTopmostChildren();
    // 直接更新子控件的复合缩放值，避免通过 setParent(this) 传播缩放（setParent 会触发
    // inheritRenderer 等不必要开销，且与 Label::setParent 的脏-父检查冲突）
    void updateChildScale(Control* child) const {
        if (child) child->refreshScaleWith(m_xxScale, m_yyScale);
    }
public:
    // CR20261216001：组件实例根（首版仅 Panel 模板根）标记与外部矩形 R 应用
    void markAsComponentRoot(float designW, float designH);
    bool isComponentRoot() const { return m_isComponentRoot; }
    float getComponentDesignW() const { return m_componentDesignW; }
    float getComponentDesignH() const { return m_componentDesignH; }
    float getComponentDerivedScaleX() const { return m_componentDerivedScaleX; }
    float getComponentDerivedScaleY() const { return m_componentDerivedScaleY; }
    void applyComponentExternalRect(const SRect& rect);
    // 首次非法百分比 R 回退返回 true（供调用方记录一次诊断，避免高频重排刷日志）
    bool markComponentPctFallbackWarned() {
        if (m_componentPctFallbackWarned) return false;
        m_componentPctFallbackWarned = true;
        return true;
    }
    // ── 字体上下文（JSON 字体声明 + 父链继承；LayoutParser 使用）──
    void setFontContext(FontName name, float size, bool isExplicit, bool nameExplicit) {
        m_fontContextName = name; m_fontContextSize = size;
        m_fontContextExplicit = isExplicit; m_fontContextNameExplicit = nameExplicit;
    }
    FontName getFontContextName() const { return m_fontContextName; }
    float getFontContextSize() const { return m_fontContextSize; }
    bool hasExplicitFont() const { return m_fontContextExplicit; }
    bool hasExplicitFontName() const { return m_fontContextNameExplicit; }
    FontName m_fontContextName = FontName::HarmonyOS_Sans_SC_Regular;
    float m_fontContextSize = 0.0f;         // 0 = 未声明
    bool m_fontContextExplicit = false;
    bool m_fontContextNameExplicit = false; // font.name 是否显式声明（仅显式时覆盖子默认字体名）

    ControlImpl(Control *parent, float xScale=1.0f, float yScale=1.0f);
    ControlImpl(const ControlImpl& other);
    ~ControlImpl();
    void create(void) override;  // 初始创建控件，缺省情况下只有初始创建控件后，才能显示和处理事件
    void setContext(UIContext* ctx) override;  // 传播 context 至子树并触发延迟重建
    bool isCreated(void) const { return m_isCreated; }

    // === Focus API ===
    void setFocused(bool focused, bool byKeyboard = false) override;
    void setFocusByKeyboard(bool byKeyboard) override { if (m_focused) m_focusByKeyboard = byKeyboard; }
    bool getFocused() const override { return m_focused; }
    bool isMouseInside() const override { return m_mouseInside; }
    bool isFocusable() const override { return m_focusable; }
    int  getTabIndex() const override { return m_tabIndex; }
    void setTabIndex(int index) override;
    void setFocusable(bool focusable) override;
    void onFocusGained(bool byKeyboard) override;
    void onFocusLost() override;
    void onFocusScopeActivated() override;
    void setShowFocusRing(bool show) override { m_showFocusRing = show; }
    void setFocusRingAlwaysVisible(bool always) override { m_focusRingAlwaysVisible = always; }
    void setFocusRingColor(SColor color) override { m_focusRingColor = color; }
    void setFocusRingStyle(FocusRingStyle style) override { m_focusRingStyle = style; }
    bool getShowFocusRing() const override { return m_showFocusRing; }
    bool getFocusRingAlwaysVisible() const override { return m_focusRingAlwaysVisible; }
    SColor getFocusRingColor() const override { return m_focusRingColor; }
    FocusRingStyle getFocusRingStyle() const override { return m_focusRingStyle; }
    bool isFocusBoundary() const override { return m_isFocusBoundary; }
    void setFocusBoundary(bool boundary) override;
    void drawFocusRing();

    void setId(int id) override { m_id = id; }
    int getId(void) const override { return m_id; }
    ControlImpl& operator=(const ControlImpl& other);
    void update(void) override;
    void beforeDraw() override;
    void afterDraw() override;
    void draw(void) override;
    void resized(SRect newRect) override;
    void moved(SRect newRect) override;
    bool handleEvent(shared_ptr<Event> event) override;
    virtual bool handleTabKey(bool shiftPressed) { (void)shiftPressed; return false; }   // CR20261226002：Tab/Shift+Tab 控件内消费入口（默认不消费）
    virtual bool commitEditOnTab() { return false; }   // P0-111/112：Tab 焦点遍历前提交就地编辑
    // CR20261110003：右键 context-menu 统一尝试（子控件优先、父兜底）
    bool tryOpenContextMenu(const shared_ptr<Event>& event);
    // CR20261110004：context-menu 专用命中（默认 drawRect；纯显示控件可 override；protected 内部接口）
protected:
    virtual bool isContextMenuHit(float x, float y);
public:
    bool tryDispatchContextMenuToChild(const shared_ptr<Event>& event);
    // P0-114/CR004：通用子控件派发 + 鼠标捕获（子控件消费 MouseDown 后，Up/Move 优先派发给它）
    bool dispatchToChild(shared_ptr<Event> event, Control** consumedChild = nullptr, Control* onlyChild = nullptr);
    void clearMouseCapture(bool resetState = true);
    Control* getMouseCapturedChild() const { return m_capturedChild; }
    bool beforeEventHandlingWatcher(shared_ptr<Event> event) override;
    bool afterEventHandlingWatcher(shared_ptr<Event> event) override;
    void addControl(shared_ptr<Control> child) override;
    void removeControl(shared_ptr<Control> child) override;
    void setParent(Control *parent) override;
    Control* getParent(void) override;
    float getScaleXX(void) override;
    float getScaleYY(void) override;
    void setScaleX(float xScale=1.0f) override;
    void setScaleY(float yScale=1.0f) override;
    // CR20261216001：两轴合并写入（一次整树缩放刷新；C ABI SetControlScale 原子语义）
    virtual void setScale(float xScale, float yScale);
    // 本地缩放（不含父级与 R/D 派生；C ABI GetControlScale 返回该值）
    float getLocalScaleX(void) const { return m_xScale; }
    float getLocalScaleY(void) const { return m_yScale; }
    void refreshScaleWith(float parentXX, float parentYY) override;
    void setRect(SRect rect) override;
    vector<shared_ptr<Control>>& getChildren() { return m_children; }
    void setLeft(float left){
        setRect(SRect{left, getRect().top, getRect().width, getRect().height});
    }
    void setTop(float top){
        setRect(SRect{getRect().left, top, getRect().width, getRect().height});
    }
    void setWidth(float width){
        setRect(SRect{getRect().left, getRect().top, width, getRect().height});
    }
    void setHeight(float height){
        setRect(SRect{getRect().left, getRect().top, getRect().width, height});
    }
    void moveTo(float left, float top){
        setRect(SRect{left, top, getRect().width, getRect().height});
    }
    void resizeTo(float width, float height){
        setRect(SRect{getRect().left, getRect().top, width, height});
    }
    SRect getRect(void) override;
    SRect getLocalRect(void) override { return m_rect; }
    float getRectScaleXX(void) override;
    float getRectScaleYY(void) override;
    SRect getMarginedRect(void);
    virtual void setMargin(Margin margin);
    Margin getMargin(void) const override;
    // CR20261102002：通用内容内边距（content-padding，逻辑坐标）
    virtual void setContentPadding(Margin padding);
    Margin getContentPadding(void) const { return m_contentPadding; }
    SRect getContentRect(void);
    SRect getContentDrawRect(void);
    void setCornerRadius(float radius) { m_cornerRadius = radius > 0.0f ? radius : 0.0f; }
    float getCornerRadius(void) const { return m_cornerRadius; }
    // CR20261102001：CSS-like 主题状态（classes/显式覆盖/旧主题类别）
    void setThemeClasses(const std::vector<std::string>& classes) { m_themeClasses = classes; }
    const std::vector<std::string>& getThemeClasses(void) const { return m_themeClasses; }
    void setThemeEligible(bool v) { m_themeEligible = v; }
    bool isThemeEligible(void) const { return m_themeEligible; }
    void setThemeCategory(const std::string& c) { m_themeCategory = c; }
    void setJsonId(const std::string& id) { m_jsonId = id; }
    const std::string& getJsonId(void) const { return m_jsonId; }
    void setLastRegisteredId(const std::string& id) { m_lastRegisteredId = id; }
    const std::string& getLastRegisteredId(void) const { return m_lastRegisteredId; }
    // CR20261129003：控件级显式 Tooltip（属性键 "tooltip"；与 .tooltip 主题类命名空间不同）
    bool hasTooltip(void) const { return !m_tooltipText.empty(); }
    const std::string& getTooltipText(void) const { return m_tooltipText; }
    void setTooltipHost(Control* host) { m_tooltipHost = host; }
    void registerTooltipCandidate(void);   // 自定义绘制控件（MenuBar/ContextMenu）显式登记
    const std::string& getThemeCategory(void) const { return m_themeCategory; }
    void show(void) override;
    void hide(void) override;
    void setVisible(bool visible) override;
    bool getVisible(void) override;
    void setEnable(bool enable) override;
    bool getEnable(void) override;
    void setContextMenu(shared_ptr<class ContextMenu> menu);
    void setContextMenuRef(const weak_ptr<class ContextMenu>& menu);
    void clearContextMenuBinding();
    shared_ptr<class ContextMenu> getContextMenu() const;
    shared_ptr<class ContextMenu> getOwnedContextMenu() const { return m_contextMenu; }
    RenderDevice* getRenderDevice(void) override;
    void setRenderDevice(RenderDevice* device) override;
    TextRenderer* getTextRenderer(void) override;
    // P0-94：拖拽标志只读访问（管理器/渲染使用）
    bool isDraggable() const { return m_draggable; }
    bool isDroppable() const { return m_droppable; }
    bool isReorderable() const { return m_reorderable; }
    bool dragVisualEnabled() const { return m_dragVisual; }
    float dragThresholdValue() const { return m_dragThreshold; }
    void setTextRenderer(TextRenderer* renderer) override;
    InputBackend* getInputBackend(void) override;
    void setInputBackend(InputBackend* backend) override;
    ResourceProvider* getResourceProvider(void) override;
    void setResourceProvider(ResourceProvider* provider) override;
    shared_ptr<Control> getThis(void) override;
    SRect getDrawRect(void) override;
    SRect mapToDrawRect(SRect rect) override;
    SPoint mapToDrawPoint(SPoint point) override;
    SPoint mapViewportToCanvas(SPoint point) override;
    bool isContainsPoint(float x, float y) override;
    void onMouseEnter(float x, float y) override;
    void onMouseLeave(float x, float y) override;
    void setTransparent(bool isTransparent) override;
    bool getTransparent(void) override { return m_isTransparent; }
    void setState(ControlState state) override;

    // 始终置顶标志——拥有此标志的子控件将自动保持在 children 末尾（最后绘制、最先接收事件）
    void setAlwaysOnTop(bool on) { m_alwaysOnTop = on; }
    bool isAlwaysOnTop() const { return m_alwaysOnTop; }
    ControlState getState(void) override { return m_state; }

    // 状态相关设置接口
    void setBackgroundStateColor(StateColor stateColor) override;
    void setBorderStateColor(StateColor stateColor) override;
    void setTextStateColor(StateColor stateColor) override;
    void setTextShadowStateColor(StateColor stateColor) override;
    StateColor getBackgroundStateColor(void) override;
    StateColor getBorderStateColor(void) override;
    StateColor getTextStateColor(void) override;
    StateColor getTextShadowStateColor(void) override;

    void setNormalStateBGColor(SColor color) override;
    void setHoverStateBGColor(SColor color) override;
    void setPressedStateBGColor(SColor color) override;
    void setDisabledStateBGColor(SColor color) override;
    void setNormalStateBDColor(SColor color) override;
    void setHoverStateBDColor(SColor color) override;
    void setPressedStateBDColor(SColor color) override;
    void setDisabledStateBDColor(SColor color) override;
    void setTextNormalStateColor(SColor color) override;
    void setTextHoverStateColor(SColor color) override;
    void setTextPressedStateColor(SColor color) override;
    void setTextDisabledStateColor(SColor color) override;
    void setTextShadowNormalStateColor(SColor color) override;
    void setTextShadowHoverStateColor(SColor color) override;
    void setTextShadowPressedStateColor(SColor color) override;
    void setTextShadowDisabledStateColor(SColor color) override;

    // ── Property system overrides ──
    int setColorProperty(const char* prop, SColor color) override;
    int setStateColorProperty(const char* prop, StateColor stateColor) override;
    int setBoolProperty(const char* prop, int value) override;
    int setIntProperty(const char* prop, int value) override;
    int setFloatProperty(const char* prop, float value) override;
    int setStringProperty(const char* prop, const char* value) override;
    int setEnumProperty(const char* prop, const char* value) override;
    int setPtrProperty(const char* prop, void* value) override;
    int setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) override;
    // CR20261229001：DestroyControl 清理目标全部 C 回调表（防止派发栈保活期间悬空 userData）
    void clearAllCallbacks();

    struct SelectionPayload { int idx; const char* val; };
    struct TreeNodePayload { const char* id; void* userData; const char* oldText = nullptr; const char* newText = nullptr; int readOnly = 0; };
    struct ColorPayload { uint8_t r,g,b,a; };
    struct GridPayload { int row; int col; int asc; const char* oldText = nullptr; const char* newText = nullptr; int readOnly = 0; };
    struct ResizePayload { int col; float oldWidth; float newWidth; int canceled; };
    enum class CCallbackData { None, Int, Float, String, Selection, Ptr, TreeNode, Color, Grid, Drag, Resize };
    // P0-94：拖拽事件载荷束（fireCCallback(CallbackData::Drag, &bundle)）
    struct DragEventBundle {
        int kind = 0;
        const char* id = "";
        int index = -1;
        const char* text = "";
        void* userData = nullptr;
        void* source = nullptr;
        int hintKind = 0;
        int hintIndex = -1;
        const char* hintTargetId = "";
        int dropped = 0;
    };

    // 从子控件事件处理器中触发 C ABI 回调
    // eventName: PropertyNames 中的事件常量
    // data: 指向数据的指针（int*/float*/SelectionPayload*）
    void fireCCallback(const char* eventName, CCallbackData data, const void* ptr);
    // 回调订阅查询（滚轮等事件消费门控：无订阅者时应透传而非空转消费）
    bool hasCallback(const char* eventName) const { return m_cCallbacks.count(eventName) > 0; }
    // 按下/抬起切态（P0-30：子控件未消费时由 handleEvent 自身命中路径调用；EditBox 族显式调用）
    void applyPressState(bool mouseDown);
    // 状态色解析（P0-26：统一各控件状态取色分支）
    static SColor resolveStateColor(StateColor& sc, ControlState state) {
        switch (state) {
            case ControlState::Disabled: return sc.getDisabled();
            case ControlState::Hover:    return sc.getHover();
            case ControlState::Pressed:  return sc.getPressed();
            default:                     return sc.getNormal();
        }
    }
    // 文本/文本阴影色族键判定（P0-26：内部文本控件转发过滤）
    static bool isLive(const Control* ctl);
    static void beginDeferredRecreate();
    static void endDeferredRecreate();
    static bool isDeferredRecreate();
    static bool isTextColorFamilyKey(const char* prop) {
        return strcmp(prop, PropertyNames::kText) == 0 ||
               strcmp(prop, PropertyNames::kTextHover) == 0 ||
               strcmp(prop, PropertyNames::kTextPressed) == 0 ||
               strcmp(prop, PropertyNames::kTextDisabled) == 0 ||
               strcmp(prop, PropertyNames::kTextShadow) == 0 ||
               strcmp(prop, PropertyNames::kTextShadowHover) == 0 ||
               strcmp(prop, PropertyNames::kTextShadowPressed) == 0 ||
               strcmp(prop, PropertyNames::kTextShadowDisabled) == 0;
    }

    int getColorProperty(const char* prop, SColor& out) override;
    int getStateColorProperty(const char* prop, StateColor& out) override;
    int getBoolProperty(const char* prop, int& out) override;
    int getIntProperty(const char* prop, int& out) override;
    int getFloatProperty(const char* prop, float& out) override;
    int getStringProperty(const char* prop, const char*& out) override;
    int getEnumProperty(const char* prop, const char*& out) override;
    int getPtrProperty(const char* prop, void*& out) override;

    // 根据控件状态绘制背景
    void drawBackground(const SRect *pDrawRect);
    // CR20261112001：按通用 box-shadow 字段绘制 rect 柔光阴影（透明控件同样生效）
    void drawBoxShadowForRect(const SRect& drawRect);
    // CR20261116002：按当前 ControlState 解析生效规格（状态字段回退 normal）
    void resolveBoxShadowSpec(ShadowRenderer::ShadowSpec& out) const;
    // CR20261116002：状态索引/位工具（0=hover,1=pressed,2=disabled；字段 0=color,1=x,2=y,3=radius,4=spread）
    static int boxShadowStateIndex(ControlState state);
    static uint32_t boxShadowStateBit(int stateIdx, int fieldIdx) { return 1u << (stateIdx * 5 + fieldIdx); }
    static bool parseBoxShadowStateKey(const char* prop, int& stateIdx, int& fieldIdx);
    bool hasAnyBoxShadowField() const;                       // normal/状态任一字段已设置
    bool hasExplicitNormalBoxShadowField() const;            // 仅 normal 五字段（MenuPanel legacy/generic 判定）
    bool isBoxShadowStateSet(int stateIdx, int fieldIdx) const;
    SColor getEffectiveBoxShadowColor(int stateIdx) const;   // stateIdx<0 → normal
    float getEffectiveBoxShadowFloat(int stateIdx, int fieldIdx) const;
    // 主题状态掩码生命周期（内部；无 C ABI）
    void markBoxShadowThemeState(uint32_t bits) { m_boxShadowThemeStateMask |= bits; }
    uint32_t takeBoxShadowThemeMask() { uint32_t m = m_boxShadowThemeStateMask; m_boxShadowThemeStateMask = 0; return m; }
    void clearThemeBoxShadowStates(uint32_t bits);
    // 根据控件状态绘制边框
    void drawBorder(const SRect *pDrawRect);

    SColor getBGColor(void) override { return m_bgColor.getNormal(); }
    SColor getBorderColor(void) override { return m_borderColor.getNormal(); }
    void setBorderVisible(bool isVisible) override;
    bool getBorderVisible(void) override;

    void triggerEvent(shared_ptr<Event> event);
    void inheritRenderer(void);

    // ── C ABI 回调存储 ──
    struct CCallbackEntry {
        void (*cb)(void*, const void*, void*);
        void* userData;
    };
    std::unordered_map<std::string, CCallbackEntry> m_cCallbacks;
};

/*主界面需要继承该类，以支持事件列队的处理入口eventLoopEntry*/
class TopControl: virtual public Control{
public:
    TopControl(UIContext* ctx = nullptr): Control(ctx){
        m_eventQueueInstance = ctx ? ctx->eventQueue : nullptr;
    }
    void eventLoopEntry(void);
};

// ============================================================
// 上下文宏：在 Control 派生类成员函数内展开（引用 m_context）。
// null 保护：控件在挂入控件树（addControl/setContext）之前 m_context
// 可能为 nullptr，宏返回 nullptr 而非解引用崩溃。
// 注意：不能命名为 CONTEXT——winnt.h 在 AMD64 下定义 #define CONTEXT
// CONTEXT_AMD64，同名宏会导致 Windows SDK 头文件解析崩溃。
// ============================================================
#define GET_CONTEXT (m_context)
#define BENCH (GET_CONTEXT ? (GET_CONTEXT)->bench : nullptr)
#define MAINWIN (GET_CONTEXT ? (GET_CONTEXT)->mainWindow : nullptr)
#define GET_RENDERDEVICE (GET_CONTEXT ? (GET_CONTEXT)->renderDevice : nullptr)
#define GET_TEXTRENDERER (GET_CONTEXT ? (GET_CONTEXT)->textRenderer : nullptr)
#define GET_INPUTBACKEND (GET_CONTEXT ? (GET_CONTEXT)->inputBackend : nullptr)
#define GET_RESOURCEPROVIDER (GET_CONTEXT ? (GET_CONTEXT)->resourceProvider : nullptr)
#define GET_FOCUSMANAGER (GET_CONTEXT ? (GET_CONTEXT)->focusManager : nullptr)
#endif  // ControlBaseH
