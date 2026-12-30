#include "ControlBase.h"
namespace {
std::unordered_set<const Control*>& liveControls() {
    static auto* s = new std::unordered_set<const Control*>();
    return *s;
}
bool isAttachedChildControl(const vector<shared_ptr<Control>>& children, const Control* target) {
    for (const auto& c : children) {
        if (c && c.get() == target) return true;
    }
    return false;
}
shared_ptr<ControlImpl> holdControlForDispatch(Control* target) {
    if (!target) return nullptr;
    if (auto* impl = dynamic_cast<ControlImpl*>(target)) {
        try { return impl->shared_from_this(); }
        catch (const std::bad_weak_ptr&) {}
    }
    return nullptr;
}
}
bool ControlImpl::isLive(const Control* ctl) {
    return ctl && liveControls().count(ctl) != 0;
}

namespace { thread_local int s_deferRecreateDepth = 0; }
void ControlImpl::beginDeferredRecreate() { ++s_deferRecreateDepth; }
void ControlImpl::endDeferredRecreate() { if (s_deferRecreateDepth > 0) --s_deferRecreateDepth; }
bool ControlImpl::isDeferredRecreate() { return s_deferRecreateDepth > 0; }
#include "DragDrop.h"
#include "ContextMenu.h"
#include "Tooltip.h"
#include "UIContext.h"
#include "UICornerstoneAPI.h"
#include "PlatformUtils.h"
#include "MainWindow.h"
#include "PropertyNames.h"
#include "Bench.h"
#include "ShadowRenderer.h"
#include <cstring>
#include <cmath>
namespace {
bool componentRectEqual(const SRect& a, const SRect& b) {
    return a.left == b.left && a.top == b.top && a.width == b.width && a.height == b.height &&
           a.leftIsPct == b.leftIsPct && a.topIsPct == b.topIsPct &&
           a.widthIsPct == b.widthIsPct && a.heightIsPct == b.heightIsPct &&
           a.leftPct == b.leftPct && a.topPct == b.topPct &&
           a.widthPct == b.widthPct && a.heightPct == b.heightPct;
}
}
ControlImpl::ControlImpl(Control *parent, float xScale, float yScale):
    // m_weakThis(this),
    // m_sharedThis(nullptr),
    m_isCreated(false),
    m_isTransparent(false),
    m_isBorderVisible(false),
    m_state(ControlState::Normal),
    m_id(INT_MAX),
    m_parent(parent),
    m_enable(true),
    m_visible(false),
    m_xScale(xScale),
    m_yScale(yScale),
    m_xxScale(parent==nullptr?xScale:xScale*parent->getScaleXX()),
    m_yyScale(parent==nullptr?yScale:yScale*parent->getScaleYY()),

    m_bgColor(StateColor()),
    m_borderColor(StateColor(StateColor::Type::Border)),
    m_textColor(StateColor(StateColor::Type::Text)),
    m_textShadowColor(StateColor(StateColor::Type::TextShadow)),

    m_surface(nullptr),
    m_renderDevice(nullptr),
    m_textRenderer(nullptr),
    m_inputBackend(nullptr),
    m_resourceProvider(nullptr),
    m_texture(nullptr),
    m_rect({0, 0, 0, 0}),
    m_mouseInside(false)
{
    liveControls().insert(this);
    // 构造时从父控件继承实例上下文：浮层控件（Dialog/Popup 等）以 parent 构造但
    // 不在父的 children 中，无 setContext 传播路径，必须在此继承，否则 open() 时
    // BENCH/GET_CONTEXT 为 null
    if (parent != nullptr && m_context == nullptr) {
        m_context = parent->getContext();
    }
    m_eventQueueInstance = m_context ? m_context->eventQueue : nullptr;
    // if (m_parent != nullptr){
        inheritRenderer();
    // }
}

ControlImpl::ControlImpl(const ControlImpl &other):
    m_isCreated(other.m_isCreated),
    m_isTransparent(other.m_isTransparent),
    m_isBorderVisible(other.m_isBorderVisible),
    m_state(other.m_state),
    m_id(other.m_id),
    m_parent(nullptr),
    m_enable(other.m_enable),
    m_visible(other.m_visible),
    m_xScale(other.m_xScale),
    m_yScale(other.m_yScale),
    m_xxScale(other.m_xScale),
    m_yyScale(other.m_yScale),
    m_isComponentRoot(other.m_isComponentRoot),
    m_componentDesignW(other.m_componentDesignW),
    m_componentDesignH(other.m_componentDesignH),
    m_componentDerivedScaleX(other.m_componentDerivedScaleX),
    m_componentDerivedScaleY(other.m_componentDerivedScaleY),
    m_componentExternalRect(other.m_componentExternalRect),

    m_bgColor(other.m_bgColor),
    m_borderColor(other.m_borderColor),
    m_textColor(other.m_textColor),

    m_renderDevice(other.m_renderDevice),
    m_surface(other.m_surface),
    m_texture(other.m_texture),
    m_rect(other.m_rect),
    m_mouseInside(other.m_mouseInside)
{
    liveControls().insert(this);
    m_eventQueueInstance = other.m_eventQueueInstance;
    // CR20261216001：复制后不继承父链，按空父缩放刷新（含组件根 derived）
    m_xxScale = m_xScale * (m_isComponentRoot ? m_componentDerivedScaleX : 1.0f);
    m_yyScale = m_yScale * (m_isComponentRoot ? m_componentDerivedScaleY : 1.0f);

    for(const auto& child : other.m_children){
        // shared_ptr<ControlImpl> newChild = make_shared<ControlImpl>(&child); // Todo: 这里需要深拷贝
        // addControl(newChild);
    }

}
ControlImpl& ControlImpl::operator=(const ControlImpl &other){
    if (this == &other) return *this;
    m_isCreated = other.m_isCreated;
    m_isTransparent = other.m_isTransparent;
    m_isBorderVisible = other.m_isBorderVisible;
    m_state = other.m_state;
    m_id = other.m_id;
    m_parent = nullptr;   // CR20261216001：复制后不继承父链
    m_enable = other.m_enable;
    m_visible = other.m_visible;
    m_xScale = other.m_xScale;
    m_yScale = other.m_yScale;
    m_isComponentRoot = other.m_isComponentRoot;
    m_componentDesignW = other.m_componentDesignW;
    m_componentDesignH = other.m_componentDesignH;
    m_componentDerivedScaleX = other.m_componentDerivedScaleX;
    m_componentDerivedScaleY = other.m_componentDerivedScaleY;
    m_componentExternalRect = other.m_componentExternalRect;
    // 按空父缩放刷新（含组件根 derived）
    m_xxScale = m_xScale * (m_isComponentRoot ? m_componentDerivedScaleX : 1.0f);
    m_yyScale = m_yScale * (m_isComponentRoot ? m_componentDerivedScaleY : 1.0f);
    m_renderDevice = other.m_renderDevice;
    m_surface = other.m_surface;
    m_texture = other.m_texture;
    m_rect = other.m_rect;
    m_mouseInside = other.m_mouseInside;
    m_contextMenuRef.reset();   // CR20261211005：弱绑定不随赋值共享，保持空
    m_eventQueueInstance = other.m_eventQueueInstance;

    for(const auto& child : other.m_children){
        // shared_ptr<ControlImpl>  newChild = make_shared<ControlImpl>(child); // 这里需要深拷贝
        // addControl(newChild);
    }

    return *this;
}

void ControlImpl::setContext(UIContext* ctx) {
    Control::setContext(ctx);
    if (ctx) {
        // 补注册焦点：两阶段创建期间 setFocusable(true) 时 context 为空，
        // FocusManager::registerControl 未执行，Tab 遍历不到该控件
        if (m_focusable && ctx->focusManager)
            ctx->focusManager->registerControl(this);
        // 自身两阶段创建：Builder::build 在 context 未就绪时可能已提前 create（m_isCreated=true），
        // 故此处无条件 recreate，由各派生 create 内部的 GET_CONTEXT 守卫决定是否真正补建
        recreate();
    }
    // 递归传播：子控件以 null context 创建（两阶段），挂树后统一重建
    for (auto& child : m_children) {
        child->setContext(ctx);
        if (ctx) {
            auto impl = dynamic_pointer_cast<ControlImpl>(child);
            if (impl) impl->recreate();
        }
    }
}

void ControlImpl::recreate(void) {
    if(!m_isCreated) {
        // 两阶段创建：此前因无实例上下文被守卫延迟，现在 context 就绪，直接创建
        create();
        return;
    }
    m_isCreated = false;
    // 虚调用：派生类的 create override（Button 状态 Actor、EditBox 字体、
    // CheckBox caption 等）在首次 create 时因 context 未就绪被守卫延迟，
    // 挂树后需重跑补建
    create();
}

void ControlImpl::create(void){
    if(!m_isCreated) {
        m_isCreated = true;
        setVisible(true);
        if (UIContext::isActive(m_context)) m_context->onControlCreated(this);
    }
}

void ControlImpl::applyEmbeddedConfigs() {
    // CR20261203005：宿主 create() 末尾调用；context 无效时直接跳过。
    if (m_context && UIContext::isActive(m_context))
        m_context->applyEmbeddedConfigs(this);
}

void ControlImpl::update(void){
    if(!getEnable()) return;

    // 检测鼠标进入/退出状态
    if (getVisible() && getEnable()) {
        // 获取当前鼠标位置；窗口不可用或鼠标不在本窗口内（多实例时
        // getMousePosition 返回 false）→ 视为不在任何控件上，清除 hover。
        // Debug 鼠标注入（_DEBUG，无人值守测试）：用注入坐标替代真实鼠标。
        float mouseX = 0, mouseY = 0;
        bool hasMouse = false;
        if (m_context && m_context->window) {
            if (m_context->debugMouseOverride) {
                hasMouse = true;
                mouseX = m_context->debugMouseX;
                mouseY = m_context->debugMouseY;
            } else {
                hasMouse = m_context->window->getMousePosition(mouseX, mouseY);
            }
        }

        SRect drawRect = getDrawRect();
        bool isInside = hasMouse && drawRect.contains(mouseX, mouseY);

        // 检测鼠标进入/退出状态变化
        if (isInside && !m_mouseInside) {
            // 鼠标进入控件区域
            m_mouseInside = true;
            // 转换为控件内坐标系
            float localX = mouseX - drawRect.left;
            float localY = mouseY - drawRect.top;
            onMouseEnter(localX, localY);
        } else if (!isInside && m_mouseInside) {
            // 鼠标退出控件区域
            m_mouseInside = false;
            // 转换为控件内坐标系
            float localX = mouseX - drawRect.left;
            float localY = mouseY - drawRect.top;
            onMouseLeave(localX, localY);
        }
    }

    for (auto& child : m_children){
        child->update();
    }
}

void ControlImpl::draw(void){
    if (!getVisible()) return;

    inheritRenderer();

    // draw the control
    // ...
    // draw the children
    for (auto& child : m_children){
        child->draw();
    }
}
void ControlImpl::beforeDraw() {
    if (!getVisible()) return;

    m_frameDrawRect = getDrawRect();
    m_frameDrawRectValid = true;
    registerTooltipCandidate();          // CR20261129003：显式 tooltip 候选（绘制序登记）
    drawBackground(&m_frameDrawRect);
}

void ControlImpl::registerTooltipCandidate() {
    if (!m_context || !m_context->tooltip || !hasTooltip()) return;
    m_context->tooltip->addCandidate(this, PropertyNames::kTooltip, m_tooltipText, getDrawRect());
}

void ControlImpl::afterDraw() {
    if (!getVisible()) return;

    drawBorder(&m_frameDrawRect);
    drawFocusRing();
    m_frameDrawRectValid = false;
}
void ControlImpl::drawBackground(const SRect *pDrawRect){
    SRect drawRect;

    if (pDrawRect == nullptr){
        drawRect = getDrawRect();
    } else {
        drawRect = *pDrawRect;
    }

    // CR20261112001：阴影在背景外侧绘制——透明控件（Label/Shape/ListView 等）
    // 显式声明 box-shadow 时同样生效；不改变布局/命中。
    drawBoxShadowForRect(drawRect);

    if(!getTransparent()) {
        // 背景色
        SColor bgColor;
        switch (m_state){
            case ControlState::Disabled:
                bgColor = m_bgColor.getDisabled();
                break;
            case ControlState::Hover:
                bgColor = m_bgColor.getHover();
                break;
            case ControlState::Pressed:
                bgColor = m_bgColor.getPressed();
                break;
            case ControlState::Normal:
            default:
                bgColor = m_bgColor.getNormal();
                break;
        }
        // CR20261216001：圆角按复合缩放 min 口径（scale=1 与原值一致）
        const float minS = std::min(getScaleXX(), getScaleYY());
        const float radiusPx = m_cornerRadius * minS;
        if (radiusPx > 0.0f) {
            getRenderDevice()->drawRoundRect(drawRect, radiusPx, bgColor, SColor(0,0,0,0), 0.0f);
        } else {
            getRenderDevice()->setDrawColor(bgColor);
            getRenderDevice()->fillRect(drawRect);
        }
    }
}

// CR20261116002：状态键解析（box-shadow-*.state）
int ControlImpl::boxShadowStateIndex(ControlState state) {
    switch (state) {
        case ControlState::Hover:    return 0;
        case ControlState::Pressed:  return 1;
        case ControlState::Disabled: return 2;
        default:                     return -1;
    }
}

bool ControlImpl::parseBoxShadowStateKey(const char* prop, int& stateIdx, int& fieldIdx) {
    if (!prop) return false;
    static const char* kColor[3]    = {PropertyNames::kBoxShadowColorHover, PropertyNames::kBoxShadowColorPressed, PropertyNames::kBoxShadowColorDisabled};
    static const char* kOffsetX[3]  = {PropertyNames::kBoxShadowOffsetXHover, PropertyNames::kBoxShadowOffsetXPressed, PropertyNames::kBoxShadowOffsetXDisabled};
    static const char* kOffsetY[3]  = {PropertyNames::kBoxShadowOffsetYHover, PropertyNames::kBoxShadowOffsetYPressed, PropertyNames::kBoxShadowOffsetYDisabled};
    static const char* kRadius[3]   = {PropertyNames::kBoxShadowRadiusHover, PropertyNames::kBoxShadowRadiusPressed, PropertyNames::kBoxShadowRadiusDisabled};
    static const char* kSpread[3]   = {PropertyNames::kBoxShadowSpreadHover, PropertyNames::kBoxShadowSpreadPressed, PropertyNames::kBoxShadowSpreadDisabled};
    for (int s = 0; s < 3; ++s) {
        if (strcmp(prop, kColor[s]) == 0)   { stateIdx = s; fieldIdx = 0; return true; }
        if (strcmp(prop, kOffsetX[s]) == 0) { stateIdx = s; fieldIdx = 1; return true; }
        if (strcmp(prop, kOffsetY[s]) == 0) { stateIdx = s; fieldIdx = 2; return true; }
        if (strcmp(prop, kRadius[s]) == 0)  { stateIdx = s; fieldIdx = 3; return true; }
        if (strcmp(prop, kSpread[s]) == 0)  { stateIdx = s; fieldIdx = 4; return true; }
    }
    return false;
}

bool ControlImpl::isBoxShadowStateSet(int stateIdx, int fieldIdx) const {
    if (stateIdx < 0 || stateIdx > 2 || fieldIdx < 0 || fieldIdx > 4) return false;
    return (m_boxShadowState[stateIdx].setMask & (1u << fieldIdx)) != 0;
}

bool ControlImpl::hasExplicitNormalBoxShadowField() const {
    return m_boxShadowColorSet || m_boxShadowOffsetXSet || m_boxShadowOffsetYSet ||
           m_boxShadowRadiusSet || m_boxShadowSpreadSet;
}

bool ControlImpl::hasAnyBoxShadowField() const {
    if (m_boxShadowColorSet || m_boxShadowOffsetXSet || m_boxShadowOffsetYSet ||
        m_boxShadowRadiusSet || m_boxShadowSpreadSet) return true;
    for (int i = 0; i < 3; ++i) if (m_boxShadowState[i].setMask != 0) return true;
    return false;
}

SColor ControlImpl::getEffectiveBoxShadowColor(int stateIdx) const {
    if (stateIdx >= 0 && stateIdx <= 2 && isBoxShadowStateSet(stateIdx, 0)) return m_boxShadowState[stateIdx].color;
    return m_boxShadowColor;
}

float ControlImpl::getEffectiveBoxShadowFloat(int stateIdx, int fieldIdx) const {
    if (stateIdx >= 0 && stateIdx <= 2 && isBoxShadowStateSet(stateIdx, fieldIdx)) {
        const BoxShadowStateValues& s = m_boxShadowState[stateIdx];
        switch (fieldIdx) {
            case 1: return s.offsetX;
            case 2: return s.offsetY;
            case 3: return s.radius;
            case 4: return s.spread;
            default: break;
        }
    }
    switch (fieldIdx) {
        case 1: return m_boxShadowOffsetX;
        case 2: return m_boxShadowOffsetY;
        case 3: return m_boxShadowRadius;
        case 4: return m_boxShadowSpread;
        default: return 0.0f;
    }
}

void ControlImpl::clearThemeBoxShadowStates(uint32_t bits) {
    for (int s = 0; s < 3; ++s) {
        for (int f = 0; f < 5; ++f) {
            uint32_t bit = boxShadowStateBit(s, f);
            if ((bits & bit) == 0) continue;
            m_boxShadowState[s].setMask &= (unsigned char)~(1u << f);
            if (f == 0) m_boxShadowState[s].color = SColor(0,0,0,0);
            else if (f == 1) m_boxShadowState[s].offsetX = 0.0f;
            else if (f == 2) m_boxShadowState[s].offsetY = 0.0f;
            else if (f == 3) m_boxShadowState[s].radius = 0.0f;
            else if (f == 4) m_boxShadowState[s].spread = 0.0f;
        }
    }
}

void ControlImpl::resolveBoxShadowSpec(ShadowRenderer::ShadowSpec& spec) const {
    const int idx = boxShadowStateIndex(m_state);
    spec.enabled = true;
    spec.color = getEffectiveBoxShadowColor(idx);
    spec.offsetX = getEffectiveBoxShadowFloat(idx, 1);
    spec.offsetY = getEffectiveBoxShadowFloat(idx, 2);
    spec.blur = getEffectiveBoxShadowFloat(idx, 3);
    spec.spread = getEffectiveBoxShadowFloat(idx, 4);
    // CR20261216001：保持逻辑值，由 ShadowRenderer 内部按复合缩放 min 口径统一换算。
    spec.cornerRadius = m_cornerRadius;
}

void ControlImpl::drawBoxShadowForRect(const SRect& drawRect) {
    if (drawRect.width <= 0.0f || drawRect.height <= 0.0f) return;
    ShadowRenderer::ShadowSpec spec;
    resolveBoxShadowSpec(spec);
    if (spec.color.alpha() <= 0.0f) return;
    RenderDevice* device = getRenderDevice();
    if (device == nullptr) return;
    ShadowRenderer::ShadowCache* cache = ShadowRenderer::getCache(m_context);
    if (cache == nullptr) return;
    cache->drawRectShadow(device, spec, drawRect, getScaleXX(), getScaleYY());
}

void ControlImpl::drawBorder(const SRect *pDrawRect){
    SRect drawRect;

    if(getBorderVisible()) {
        if (pDrawRect == nullptr){
            drawRect = getDrawRect();
        } else {
            drawRect = *pDrawRect;
        }

        SColor borderColor;
        switch (m_state){
            case ControlState::Disabled:
                borderColor = m_borderColor.getDisabled();
                break;
            case ControlState::Hover:
                borderColor = m_borderColor.getHover();
                break;
            case ControlState::Pressed:
                borderColor = m_borderColor.getPressed();
                break;
            case ControlState::Normal:
            default:
                borderColor = m_borderColor.getNormal();
                break;
        }
        // CR20261216001：圆角与边框线宽按复合缩放 min 口径；scale=1 保持原路径/原视觉；
        // radius==0 方形边框在 minS>1 时走 drawRoundRect(radius=0, lineWidth>1) 的 ringBand 描边。
        const float minS = std::min(getScaleXX(), getScaleYY());
        const float radiusPx = m_cornerRadius * minS;
        const float borderPx = std::max(1.0f, minS);
        if (radiusPx > 0.0f) {
            getRenderDevice()->drawRoundRect(drawRect, radiusPx, SColor(0,0,0,0), borderColor, borderPx);
        } else if (borderPx > 1.0f) {
            getRenderDevice()->drawRoundRect(drawRect, 0.0f, SColor(0,0,0,0), borderColor, borderPx);
        } else {
            getRenderDevice()->setDrawColor(borderColor);
            getRenderDevice()->drawRect(drawRect);
        }
    }
}

void ControlImpl::resized(SRect newRect){
    if (m_isComponentRoot) {
        SRect r = m_componentExternalRect;
        r.width = newRect.width;
        r.height = newRect.height;
        if (!componentRectEqual(r, m_componentExternalRect)) applyComponentExternalRect(r);
        return;
    }
    m_rect.width = newRect.width;
    m_rect.height = newRect.height;
}
void ControlImpl::moved(SRect newRect){
    if (m_isComponentRoot) {
        SRect r = m_componentExternalRect;
        r.left = newRect.left;
        r.top = newRect.top;
        if (!componentRectEqual(r, m_componentExternalRect)) applyComponentExternalRect(r);
        return;
    }
    m_rect.left = newRect.left;
    m_rect.top = newRect.top;
}
void ControlImpl::clearMouseCapture(bool resetState) {
    if (!m_capturedChild) return;
    if (resetState && m_capturedChild->getVisible() && m_capturedChild->getEnable())
        m_capturedChild->setState(ControlState::Normal);
    m_capturedChild = nullptr;
}

bool ControlImpl::isContextMenuHit(float x, float y) {
    SRect dr = getDrawRect();
    if (dr.width <= 0.0f || dr.height <= 0.0f) return false;
    return dr.contains(x, y);
}

// CR20261110003：右键 context-menu 统一尝试。返回 true 表示已打开/已显示并消费。
bool ControlImpl::tryOpenContextMenu(const shared_ptr<Event>& event) {
    auto menu = getContextMenu();
    if (!menu || !event) return false;
    if (event->m_type != EventType::MouseDown || event->mouseButton.button != MouseButton::Right)
        return false;
    if (!getVisible() || !getEnable()) return false;
    float mx = event->mouseButton.x, my = event->mouseButton.y;
    if (!isContextMenuHit(mx, my)) return false;
    if (menu->isPopupVisible()) return true;   // 已显示：消费但不重复 show/close
    menu->show(mx, my);
    return true;
}

// 只尝试子控件菜单，不调用子控件完整 handleEvent；遮挡/逆序与 dispatchToChild 一致。
bool ControlImpl::tryDispatchContextMenuToChild(const shared_ptr<Event>& event) {
    if (!event || !getVisible() || !getEnable()) return false;
    if (event->m_type != EventType::MouseDown || event->mouseButton.button != MouseButton::Right)
        return false;

    const float mx = event->mouseButton.x, my = event->mouseButton.y;
    auto childrenCopy = m_children;
    for (auto it = childrenCopy.rbegin(); it != childrenCopy.rend(); ++it) {
        if (!(*it)->getVisible() || !(*it)->getEnable()) continue;
        bool covered = false;
        for (auto coverIt = childrenCopy.rbegin(); coverIt != it; ++coverIt) {
            if ((*coverIt)->getVisible() && (*coverIt)->getEnable() && (*coverIt)->isContainsPoint(mx, my)) {
                covered = true;
                break;
            }
        }
        if (covered) continue;
        if (auto* impl = dynamic_cast<ControlImpl*>(it->get())) {
            // 孙控件菜单优先于当前子控件自身菜单（真正的“子控件优先”）。
            if (impl->tryDispatchContextMenuToChild(event)) return true;
            if (impl->tryOpenContextMenu(event)) return true;
        }
    }
    return false;
}

// P0-114/CR004：逆序派发子控件；MouseDown 消费时记录 captured；Up/Move 优先派发 captured。
// CR20261223001：onlyChild 非空时定向派发该子控件（TabControl 槽命中确定性优先）。
bool ControlImpl::dispatchToChild(shared_ptr<Event> event, Control** consumedChild, Control* onlyChild) {
    if (consumedChild) *consumedChild = nullptr;
    if (!event) return false;
    if (!getVisible() || !getEnable()) return false;

    // CR20261223001：定向派发（仍维护捕获/抬起清理，避免与其它槽重复派发）
    if (onlyChild) {
        const EventType oet = event->m_type;
        const bool oDown = (oet == EventType::MouseDown || oet == EventType::FingerDown);
        const bool oUp   = (oet == EventType::MouseUp || oet == EventType::FingerUp);
        if (oDown) clearMouseCapture(true);
        if (!onlyChild->getVisible() || !onlyChild->getEnable()) {
            if (oUp) clearMouseCapture(false);
            return false;
        }
        // CR20261229001：派发期保活目标；返回后仅当仍附着才写回捕获/consumed
        const bool attachedBefore = isAttachedChildControl(m_children, onlyChild);
        auto hold = holdControlForDispatch(onlyChild);
        bool consumed = onlyChild->handleEvent(event);
        const bool attachedAfter = isAttachedChildControl(m_children, onlyChild);
        if (consumed) {
            if (attachedBefore && attachedAfter) {
                if (oDown) m_capturedChild = onlyChild;
                if (consumedChild) *consumedChild = onlyChild;
            }
        }
        if (oUp) clearMouseCapture(false);
        return consumed;
    }

    // CR20261110003：右键先尝试子控件菜单（覆盖直接调用 dispatchToChild 的派生控件）
    if (event->m_type == EventType::MouseDown && event->mouseButton.button == MouseButton::Right) {
        if (tryDispatchContextMenuToChild(event)) {
            if (consumedChild) *consumedChild = nullptr;
            return true;
        }
    }

    const EventType et = event->m_type;
    const bool isDown = (et == EventType::MouseDown || et == EventType::FingerDown);
    const bool isUp   = (et == EventType::MouseUp || et == EventType::FingerUp);
    const bool isMove = (et == EventType::MouseMove || et == EventType::FingerMotion);

    if (isDown) clearMouseCapture(true);

    Control* cap = m_capturedChild;
    if ((isUp || isMove) && cap) {
        if (!cap->getVisible() || !cap->getEnable()) {
            clearMouseCapture(true);
            cap = nullptr;
        } else {
            // CR20261229001：captured 目标派发期保活；返回后若已摘除则不写回 consumed/捕获
            auto capHold = holdControlForDispatch(cap);
            bool consumed = cap->handleEvent(event);
            const bool capAttached = isAttachedChildControl(m_children, cap);
            if (consumed) {
                if (consumedChild && capAttached) *consumedChild = cap;
                if (isUp) clearMouseCapture(false);
                return true;
            }
            if (isUp) clearMouseCapture(false);
        }
    }

    float mx = 0.f, my = 0.f;
    bool hasPos = false;
    if (et == EventType::MouseMove || et == EventType::FingerMotion) {
        mx = event->mousePos.x; my = event->mousePos.y; hasPos = true;
    } else if (et == EventType::MouseDown || et == EventType::MouseUp) {
        mx = event->mouseButton.x; my = event->mouseButton.y; hasPos = true;
    } else if (et == EventType::FingerDown || et == EventType::FingerUp) {
        mx = event->mousePos.x; my = event->mousePos.y; hasPos = true;
    } else if (et == EventType::MouseWheel) {
        mx = event->mouseWheel.x; my = event->mouseWheel.y; hasPos = true;
    }

    auto childrenCopy = m_children;
    for (auto it = childrenCopy.rbegin(); it != childrenCopy.rend(); ++it) {
        if (cap && it->get() == cap) continue;   // captured 已优先派发，避免双重派发
        if (hasPos) {
            bool covered = false;
            for (auto coverIt = childrenCopy.rbegin(); coverIt != it; ++coverIt) {
                if ((*coverIt)->getVisible() && (*coverIt)->isContainsPoint(mx, my)) {
                    covered = true;
                    break;
                }
            }
            if (covered) continue;
        }
        auto child = *it;
        if (child->handleEvent(event)) {
            // CR20261229001：回调内可能自毁并摘除；仅当仍附着才写回捕获/consumed
            const bool attached = isAttachedChildControl(m_children, child.get());
            if (isDown && attached) m_capturedChild = child.get();
            if (consumedChild && attached) *consumedChild = child.get();
            return true;
        }
    }
    if (isUp) clearMouseCapture(false);
    return false;
}

//事件处理，返回值表示是否处理了该事件，true表示处理了，false表示未处理
bool ControlImpl::handleEvent(shared_ptr<Event> event){
    // CR20261110003：右键按“子控件菜单优先、父菜单兜底”统一处理。
    if (event && event->m_type == EventType::MouseDown && event->mouseButton.button == MouseButton::Right) {
        if (tryDispatchContextMenuToChild(event)) return true;
        if (tryOpenContextMenu(event)) return true;
    }
    // 检查当前控件是否可见且启用
    if (getVisible() && getEnable()){
        // 提取事件坐标（仅对有位置的事件做遮挡检测）
        float mx = 0, my = 0;
        bool hasPos = false;
        if (event->m_type == EventType::MouseMove) {
            mx = event->mousePos.x; my = event->mousePos.y; hasPos = true;
        } else if (event->m_type == EventType::MouseDown || event->m_type == EventType::MouseUp) {
            mx = event->mouseButton.x; my = event->mouseButton.y; hasPos = true;
        } else if (event->m_type == EventType::MouseWheel) {
            mx = event->mouseWheel.x; my = event->mouseWheel.y; hasPos = true;
        } else if (event->m_type == EventType::FingerDown || event->m_type == EventType::FingerUp || event->m_type == EventType::FingerMotion) {
            mx = event->mousePos.x; my = event->mousePos.y; hasPos = true;
        }

        // P0-114/CR004：子控件派发（含 captured 捕获）
        if (dispatchToChild(event)) return true;

        // P0-30：自身命中（子控件未消费）——按下/抬起切态（不消费事件，保持既有分发语义）
        if (hasPos && (event->m_type == EventType::MouseDown || event->m_type == EventType::MouseUp) &&
            isContainsPoint(mx, my)) {
            applyPressState(event->m_type == EventType::MouseDown);
        }
    }
    return false;
}

void ControlImpl::applyPressState(bool mouseDown){
    if (!getEnable() || !getVisible()) return;
    if (mouseDown) {
        if (m_state != ControlState::Pressed) setState(ControlState::Pressed);
    } else if (m_state == ControlState::Pressed) {
        setState(ControlState::Hover);   // 抬起恢复 hover（鼠标仍在内）
    }
}

bool ControlImpl::beforeEventHandlingWatcher(shared_ptr<Event> event){
    return false;
}

bool ControlImpl::afterEventHandlingWatcher(shared_ptr<Event> event){
    return false;
}

static void AddControlSetRenderDevice(Control* child, RenderDevice* rd) {
    // 经 dynamic_cast 将任意 Control* 位模式规范化为 ControlImpl* 后限定调用：
    // 虚调用 setRenderDevice 依赖 Control* 位模式的正确性（虚基子对象地址），
    // 若调用方传入未调整位模式（如 CABI void* 直传派生类指针）会错位崩溃；
    // 全部 Control 子类均为 ControlImpl 且 setRenderDevice 无派生 override，行为等价
    if (auto impl = dynamic_cast<ControlImpl*>(child)) {
        impl->ControlImpl::setRenderDevice(rd);
    }
}

void ControlImpl::addControl(shared_ptr<Control> child){
    if (child == nullptr) return;

    // 如果控件已经存在，则直接返回
    if (std::find(m_children.begin(), m_children.end(), child) != m_children.end()){
        return;
    }
    // 继承父控件上下文（同时同步 m_eventQueueInstance）
    if (!child->getContext()) {
        child->setContext(m_context);
    }
    m_children.push_back(child);

    child->setParent(this);
    // 两阶段创建：父未挂树（m_context 无 render device）时不传播（避免触发
    // getRenderDevice 错误日志与空值缓存），由 getRenderDevice() 在 context
    // 就绪后经 parent 链重查
    if (m_context && m_context->renderDevice) {
        AddControlSetRenderDevice(child.get(), m_context->renderDevice);
    }
    if (UIContext::isActive(m_context)) m_context->onControlAttached(child.get());
    stabilizeTopmostChildren();
}

void ControlImpl::stabilizeTopmostChildren() {
    // 收集所有 alwaysOnTop 子控件，移至末尾以保持 Z-order 顶层
    vector<shared_ptr<Control>> topmost;
    for (auto it = m_children.begin(); it != m_children.end(); ) {
        auto* impl = dynamic_cast<ControlImpl*>(it->get());
        if (impl && impl->m_alwaysOnTop) {
            topmost.push_back(std::move(*it));
            it = m_children.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& child : topmost)
        m_children.push_back(std::move(child));
}

void ControlImpl::removeControl(shared_ptr<Control> child){
    if (child && m_capturedChild == child.get()) clearMouseCapture(true);
    m_children.erase(std::remove(m_children.begin(), m_children.end(), child), m_children.end());
    if (child && UIContext::isActive(m_context)) m_context->onControlDetached(child.get());
}
// 只调用setParent的话，是不会添加到父控件的children中的，用于自行控制绘制逻辑和事件处理逻辑
// 如果要自动绘制和处理事件，需要调用addControl
//
// override 注意：
// - 可以加 if (m_parent == parent) return 阻止重复 setParent 触发的 recreate，
//   但仍需调用 ControlImpl::setParent(parent) 以确保 Renderer 继承等更新
//   （缩放传播由 updateChildScale() 处理，不走 setParent 路径）
// - 示例如 Label::setParent
void ControlImpl::setParent(Control *parent){
    m_parent = parent;
    // 继承父控件的实例上下文：非 children 挂载（如按钮的状态 Actor）无法经 setContext 传播，
    // 需在 setParent 时补齐，否则两阶段加载永远得不到触发时机
    if (parent != nullptr && m_context == nullptr) {
        m_context = parent->getContext();
    }
    inheritRenderer();
    const float parentXX = parent ? parent->getScaleXX() : 1.0f;
    const float parentYY = parent ? parent->getScaleYY() : 1.0f;
    // CR20261216001：统一刷新自身（含组件根 derived）与整棵子树复合缩放；
    // 解析期由 DeferRecreate 守卫避免字体重建，运行期 detach/reattach 按新父链重算。
    refreshScaleWith(parentXX, parentYY);
}

Control* ControlImpl::getParent(void){
    return m_parent;
}

float ControlImpl::getScaleXX(void){
    return m_xxScale;
}
float ControlImpl::getScaleYY(void){
    return m_yyScale;
}
void ControlImpl::setScaleX(float xScale){
    if (m_xScale == xScale) return;
    m_xScale = xScale;
    const float parentXX = m_parent ? m_parent->getScaleXX() : 1.0f;
    const float parentYY = m_parent ? m_parent->getScaleYY() : 1.0f;
    refreshScaleWith(parentXX, parentYY);
}
void ControlImpl::setScaleY(float yScale){
    if (m_yScale == yScale) return;
    m_yScale = yScale;
    const float parentXX = m_parent ? m_parent->getScaleXX() : 1.0f;
    const float parentYY = m_parent ? m_parent->getScaleYY() : 1.0f;
    refreshScaleWith(parentXX, parentYY);
}
void ControlImpl::setScale(float xScale, float yScale){
    if (m_xScale == xScale && m_yScale == yScale) return;
    m_xScale = xScale;
    m_yScale = yScale;
    const float parentXX = m_parent ? m_parent->getScaleXX() : 1.0f;
    const float parentYY = m_parent ? m_parent->getScaleYY() : 1.0f;
    refreshScaleWith(parentXX, parentYY);
}

// 父链缩放变更后的子树复合缩放刷新：刷新自身快照 → 递归树内子树。
// 非树成员子控件（如 Button 的状态 Actor）由各自覆写收口。
void ControlImpl::refreshScaleWith(float parentXX, float parentYY){
    const float derivedX = m_isComponentRoot ? m_componentDerivedScaleX : 1.0f;
    const float derivedY = m_isComponentRoot ? m_componentDerivedScaleY : 1.0f;
    const float newXX = m_xScale * derivedX * parentXX;
    const float newYY = m_yScale * derivedY * parentYY;
    // P1-3：自身复合缩放未变化则子树亦无变化，跳过整棵递归（等值/仅位置更新零开销）
    if (m_xxScale == newXX && m_yyScale == newYY) return;
    m_xxScale = newXX;
    m_yyScale = newYY;
    for (auto& child : m_children){
        child->refreshScaleWith(m_xxScale, m_yyScale);
    }
}

// 注：override 时建议在最前面加 if (m_rect == rect) return;
// 以防止不必要的 recreate() cascade（参见 CheckBox::setRect, Label::setRect）
void ControlImpl::setRect(SRect rect){
    if (m_isComponentRoot) {
        // CR20261216001：组件根 put 外部 R，先于任何 m_rect==rect 早退处理；本地设计 w/h 保持 D
        if (componentRectEqual(m_componentExternalRect, rect)) return;
        applyComponentExternalRect(rect);
        return;
    }
    if (m_rect == rect) return;
    m_rect = rect;
}

SRect ControlImpl::getRect(void){
    if (m_isComponentRoot) return m_componentExternalRect;
    return m_rect;
}

void ControlImpl::markAsComponentRoot(float designW, float designH) {
    if (!std::isfinite(designW) || !std::isfinite(designH) || designW <= 0.0f || designH <= 0.0f)
        return;
    m_isComponentRoot = true;
    m_componentDesignW = designW;
    m_componentDesignH = designH;
    m_rect.width = designW;
    m_rect.height = designH;
    m_componentDerivedScaleX = 1.0f;
    m_componentDerivedScaleY = 1.0f;
    SRect external = m_rect;
    external.width = designW;
    external.height = designH;
    external.widthIsPct = false;
    external.heightIsPct = false;
    external.widthPct = 0.0f;
    external.heightPct = 0.0f;
    applyComponentExternalRect(external);
    const float parentXX = m_parent ? m_parent->getScaleXX() : 1.0f;
    const float parentYY = m_parent ? m_parent->getScaleYY() : 1.0f;
    refreshScaleWith(parentXX, parentYY);
}

void ControlImpl::applyComponentExternalRect(const SRect& rect) {
    if (!m_isComponentRoot) return;
    const float oldDerivedX = m_componentDerivedScaleX;
    const float oldDerivedY = m_componentDerivedScaleY;
    m_componentExternalRect = rect;
    // 本地设计坐标系：左上跟随外部位置，w/h 保持设计 D
    m_rect.left = rect.left;
    m_rect.top = rect.top;
    m_rect.width = m_componentDesignW;
    m_rect.height = m_componentDesignH;
    float dx = 1.0f, dy = 1.0f;
    if (std::isfinite(rect.width) && rect.width > 0.0f)
        dx = rect.width / m_componentDesignW;
    if (std::isfinite(rect.height) && rect.height > 0.0f)
        dy = rect.height / m_componentDesignH;
    m_componentDerivedScaleX = dx;
    m_componentDerivedScaleY = dy;
    if (oldDerivedX != dx || oldDerivedY != dy) {
        const float parentXX = m_parent ? m_parent->getScaleXX() : 1.0f;
        const float parentYY = m_parent ? m_parent->getScaleYY() : 1.0f;
        refreshScaleWith(parentXX, parentYY);
    }
}

float ControlImpl::getRectScaleXX(void) {
    if (!m_isComponentRoot) return getScaleXX();
    const float d = m_componentDerivedScaleX > 0.0f ? m_componentDerivedScaleX : 1.0f;
    return getScaleXX() / d;
}
float ControlImpl::getRectScaleYY(void) {
    if (!m_isComponentRoot) return getScaleYY();
    const float d = m_componentDerivedScaleY > 0.0f ? m_componentDerivedScaleY : 1.0f;
    return getScaleYY() / d;
}
void ControlImpl::setMargin(Margin margin){
    m_margin = margin;

    recreate();
}
Margin ControlImpl::getMargin(void) const{
    return m_margin;
}
void ControlImpl::setContentPadding(Margin padding) {
    m_contentPadding.left = padding.left > 0.0f ? padding.left : 0.0f;
    m_contentPadding.top = padding.top > 0.0f ? padding.top : 0.0f;
    m_contentPadding.right = padding.right > 0.0f ? padding.right : 0.0f;
    m_contentPadding.bottom = padding.bottom > 0.0f ? padding.bottom : 0.0f;
}

SRect ControlImpl::getContentRect(void) {
    SRect r = m_rect;   // CR20261216001：本地设计矩形（组件根为 D；普通控件同 getRect）
    float w = r.width - m_contentPadding.left - m_contentPadding.right;
    float h = r.height - m_contentPadding.top - m_contentPadding.bottom;
    if (w < 0.0f) w = 0.0f;
    if (h < 0.0f) h = 0.0f;
    return SRect{ r.left + m_contentPadding.left, r.top + m_contentPadding.top, w, h };
}

SRect ControlImpl::getContentDrawRect(void) {
    SRect r = getDrawRect();
    float sx = getScaleXX(), sy = getScaleYY();
    float l = m_contentPadding.left * sx, tp = m_contentPadding.top * sy;
    float rr = m_contentPadding.right * sx, b = m_contentPadding.bottom * sy;
    float w = r.width - l - rr, h = r.height - tp - b;
    if (w < 0.0f) w = 0.0f;
    if (h < 0.0f) h = 0.0f;
    return SRect{ r.left + l, r.top + tp, w, h };
}

SRect ControlImpl::getMarginedRect(void) {
    Margin margin = getMargin();
    SRect marginRect = {
        margin.left + m_contentPadding.left,
        margin.top + m_contentPadding.top,
        m_rect.width - margin.left - margin.right - m_contentPadding.left - m_contentPadding.right,
        m_rect.height - margin.top - margin.bottom - m_contentPadding.top - m_contentPadding.bottom
    };
    return marginRect.normalize();
}

void ControlImpl::show(void){
    m_visible = true;
}

void ControlImpl::hide(void){
    m_visible = false;
}

void ControlImpl::setVisible(bool visible) {
    m_visible = visible;
}

bool ControlImpl::getVisible(void){
    return m_visible;
}

void ControlImpl::setEnable(bool enable){
    m_enable = enable;
    setState(enable ? ControlState::Normal : ControlState::Disabled);
}
bool ControlImpl::getEnable(void){
    return m_enable;
}
void ControlImpl::setContextMenu(shared_ptr<class ContextMenu> menu) {
    m_contextMenu = menu;
    m_contextMenuRef.reset();
}
void ControlImpl::setContextMenuRef(const weak_ptr<class ContextMenu>& menu) {
    m_contextMenu.reset();
    m_contextMenuRef = menu;
}
void ControlImpl::clearContextMenuBinding() {
    m_contextMenu.reset();
    m_contextMenuRef.reset();
}
shared_ptr<ContextMenu> ControlImpl::getContextMenu() const {
    shared_ptr<ContextMenu> menu = m_contextMenu ? m_contextMenu : m_contextMenuRef.lock();
    if (!menu || !menu->isBindingValid()) return nullptr;
    return menu;
}

shared_ptr<Control> ControlImpl::getThis(void){
    return shared_from_this();
}

RenderDevice* ControlImpl::getRenderDevice(void) {
    if (m_renderDevice != nullptr) {
        return m_renderDevice;
    }
    if (m_parent != nullptr) {
        m_renderDevice = m_parent->getRenderDevice();
        return m_renderDevice;
    }
    // 不缓存 null：两阶段创建下 context 可能尚未就绪，后续可重查
    if (!UIContext::isActive(m_context)) return nullptr;
    auto rd = m_context->renderDevice;
    if (rd == nullptr) {
        Platform::Log("ControlImpl::getRenderDevice: No render device found! [%s ctx=%p]", typeid(*this).name(), (void*)m_context);
        return nullptr;
    }
    m_renderDevice = rd;
    return m_renderDevice;
}

void ControlImpl::setRenderDevice(RenderDevice* device) {
    // 无早退：即使自身 m_renderDevice 已为目标设备，仍须向子控件传播
    // （rootPanel 先经 getRenderDevice 缓存设备后，子控件可能从未收到过设备）
    m_renderDevice = device;
    for (auto& child : m_children){
        child->setRenderDevice(device);
    }
}

TextRenderer* ControlImpl::getTextRenderer(void) {
    if (m_textRenderer != nullptr) {
        return m_textRenderer;
    }
    if (m_parent != nullptr) {
        m_textRenderer = m_parent->getTextRenderer();
        return m_textRenderer;
    }
    // 不缓存 null：context 可能尚未就绪（两阶段创建），后续可重查
    if (!UIContext::isActive(m_context)) return nullptr;
    m_textRenderer = m_context->textRenderer;
    if (m_textRenderer == nullptr) {
        Platform::Log("ControlImpl::getTextRenderer: No text renderer found!");
        return nullptr;
    }
    return m_textRenderer;
}

void ControlImpl::setTextRenderer(TextRenderer* renderer) {
    if (m_textRenderer == renderer) return;

    m_textRenderer = renderer;
    for (auto& child : m_children){
        child->setTextRenderer(renderer);
    }
}

InputBackend* ControlImpl::getInputBackend(void) {
    if (m_inputBackend != nullptr) {
        return m_inputBackend;
    }
    if (m_parent != nullptr) {
        m_inputBackend = m_parent->getInputBackend();
        return m_inputBackend;
    }
    // 不缓存 null：context 可能尚未就绪（两阶段创建），后续可重查
    if (!UIContext::isActive(m_context)) return nullptr;
    m_inputBackend = m_context->inputBackend;
    if (m_inputBackend == nullptr) {
        Platform::Log("ControlImpl::getInputBackend: No input backend found!");
        return nullptr;
    }
    return m_inputBackend;
}

void ControlImpl::setInputBackend(InputBackend* backend) {
    if (m_inputBackend == backend) return;

    m_inputBackend = backend;
    for (auto& child : m_children){
        child->setInputBackend(backend);
    }
}

ResourceProvider* ControlImpl::getResourceProvider(void) {
    if (m_resourceProvider != nullptr) {
        return m_resourceProvider;
    }
    if (m_parent != nullptr) {
        m_resourceProvider = m_parent->getResourceProvider();
        return m_resourceProvider;
    }
    // 不缓存 null：context 可能尚未就绪（两阶段创建），后续可重查
    if (!UIContext::isActive(m_context)) return nullptr;
    m_resourceProvider = m_context->resourceProvider;
    return m_resourceProvider;
}

void ControlImpl::setResourceProvider(ResourceProvider* provider) {
    if (m_resourceProvider == provider) return;

    m_resourceProvider = provider;
    for (auto& child : m_children){
        child->setResourceProvider(provider);
    }
}

SRect ControlImpl::getDrawRect(void){
    Control *parent = getParent();
    SRect parentDrawRect;
    if (parent != nullptr){
        parentDrawRect = parent->getDrawRect();
        return {m_rect.left * parent->getScaleXX() + parentDrawRect.left,
            m_rect.top * parent->getScaleYY() + parentDrawRect.top,
            m_rect.width * getScaleXX(),
            m_rect.height * getScaleYY()};
    }
    return {m_rect.left, m_rect.top, m_rect.width * getScaleXX(), m_rect.height * getScaleYY()};
}

SRect ControlImpl::mapToDrawRect(SRect rect){
    SRect drawRect = m_frameDrawRectValid ? m_frameDrawRect : getDrawRect();
    return {rect.left * getScaleXX() + drawRect.left,
        rect.top * getScaleYY() + drawRect.top,
        rect.width * getScaleXX(),
        rect.height * getScaleYY()};
}
SPoint ControlImpl::mapToDrawPoint(SPoint point){
    SRect drawRect = m_frameDrawRectValid ? m_frameDrawRect : getDrawRect();
    return {point.x * getScaleXX() + drawRect.left,
        point.y * getScaleYY() + drawRect.top};
}
// mapToDrawPoint 逆变换：视口（窗口）坐标 → 画布（局部）坐标
SPoint ControlImpl::mapViewportToCanvas(SPoint point){
    SRect drawRect = m_frameDrawRectValid ? m_frameDrawRect : getDrawRect();
    float sx = getScaleXX();
    float sy = getScaleYY();
    return {(sx != 0.0f) ? (point.x - drawRect.left) / sx : 0.0f,
        (sy != 0.0f) ? (point.y - drawRect.top) / sy : 0.0f};
}
bool ControlImpl::isContainsPoint(float x, float y){
    SRect drawRect = getDrawRect();
    return drawRect.contains(x, y);
}

void ControlImpl::onMouseEnter(float x, float y){
    // P0-30：默认切 Hover（enabled 且非按下/禁用；子类可重写并调用基类）
    if (getEnable() && getVisible() &&
        m_state != ControlState::Pressed && m_state != ControlState::Disabled) {
        setState(ControlState::Hover);
    }
}

void ControlImpl::onMouseLeave(float x, float y){
    // P0-30：离开恢复 Normal/Disabled（按下态在抬起时由 applyPressState 恢复）
    if (m_state == ControlState::Hover || m_state == ControlState::Pressed) {
        setState(getEnable() ? ControlState::Normal : ControlState::Disabled);
    }
}

void ControlImpl::setTransparent(bool isTransparent){
    m_isTransparent = isTransparent;
}

void ControlImpl::setState(ControlState state){
    m_state = state;
}

void ControlImpl::setBackgroundStateColor(StateColor stateColor){
    m_bgColor = stateColor;
    setTransparent(false);   // P0-27a：显式设背景色 → 取消透明（Shape 同款语义推广到全部控件）
}
void ControlImpl::setBorderStateColor(StateColor stateColor){
    m_borderColor = stateColor;
    setBorderVisible(true);
}
void ControlImpl::setTextStateColor(StateColor stateColor){
    m_textColor = stateColor;
}
void ControlImpl::setTextShadowStateColor(StateColor stateColor){
    m_textShadowColor = stateColor;
}
StateColor ControlImpl::getBackgroundStateColor(void){
    return m_bgColor;
}
StateColor ControlImpl::getBorderStateColor(void){
    return m_borderColor;
}
StateColor ControlImpl::getTextStateColor(void){
    return m_textColor;
}
StateColor ControlImpl::getTextShadowStateColor(void){
    return m_textShadowColor;
}

void ControlImpl::setNormalStateBGColor(SColor color){
    m_bgColor.setNormal(color);
    if (color.alpha() > 0) setTransparent(false);   // P0-27a
}
void ControlImpl::setHoverStateBGColor(SColor color){
    m_bgColor.setHover(color);
    if (color.alpha() > 0) setTransparent(false);
}
void ControlImpl::setPressedStateBGColor(SColor color){
    m_bgColor.setPressed(color);
    if (color.alpha() > 0) setTransparent(false);
}
void ControlImpl::setDisabledStateBGColor(SColor color){
    m_bgColor.setDisabled(color);
    if (color.alpha() > 0) setTransparent(false);
}
void ControlImpl::setNormalStateBDColor(SColor color){
    m_borderColor.setNormal(color);
    setBorderVisible(true);   // P0-43：单态设色即显示（对齐对象路径 "设色即显示" 语义）
}
void ControlImpl::setHoverStateBDColor(SColor color){
    m_borderColor.setHover(color);
    setBorderVisible(true);   // P0-43
}
void ControlImpl::setPressedStateBDColor(SColor color){
    m_borderColor.setPressed(color);
    setBorderVisible(true);   // P0-43
}
void ControlImpl::setDisabledStateBDColor(SColor color){
    m_borderColor.setDisabled(color);
    setBorderVisible(true);   // P0-43
}
void ControlImpl::setTextNormalStateColor(SColor color){
    m_textColor.setNormal(color);
}
void ControlImpl::setTextHoverStateColor(SColor color){
    m_textColor.setHover(color);
}
void ControlImpl::setTextPressedStateColor(SColor color){
    m_textColor.setPressed(color);
}
void ControlImpl::setTextDisabledStateColor(SColor color){
    m_textColor.setDisabled(color);
}
void ControlImpl::setTextShadowNormalStateColor(SColor color){
    m_textShadowColor.setNormal(color);
}
void ControlImpl::setTextShadowHoverStateColor(SColor color){
    m_textShadowColor.setHover(color);
}
void ControlImpl::setTextShadowPressedStateColor(SColor color){
    m_textShadowColor.setPressed(color);
}
void ControlImpl::setTextShadowDisabledStateColor(SColor color){
    m_textShadowColor.setDisabled(color);
}

void ControlImpl::setBorderVisible(bool isVisible){
    m_isBorderVisible = isVisible;
}
bool ControlImpl::getBorderVisible(void){
    return m_isBorderVisible;
}

void ControlImpl::triggerEvent(shared_ptr<Event> event){
    m_eventQueueInstance->pushEventIntoQueue(event);
}

ControlImpl::~ControlImpl() {
    liveControls().erase(this);
    // 静态/全局残留控件在进程退出阶段析构时 m_context 可能已随
    // DestroyInstance 释放（悬垂），必须经 isActive 确认实例存活后再访问。
    if (UIContext::isActive(m_context)) {
        m_context->onControlDestroyed(this);      // CR20261213002
        m_context->removeEmbeddedConfigs(this);   // CR20261203005
    }
    if (m_focusable && UIContext::isActive(m_context)) {
        FocusManager* fm = m_context->focusManager;
        if (fm) fm->unregisterControl(this);
    }
}

void ControlImpl::setFocused(bool focused, bool byKeyboard) {
    if (m_focused == focused) {
        // CR20261223002：已聚焦再次设置时刷新来源标记（不重复触发 onFocusGained）
        if (focused) m_focusByKeyboard = byKeyboard;
        return;
    }
    m_focused = focused;
    m_focusByKeyboard = byKeyboard && focused;
    if (focused) {
        onFocusGained(byKeyboard);
    } else {
        onFocusLost();
    }
    FocusManager* fm = m_context ? m_context->focusManager : nullptr;
    if (fm) fm->notifyControlFocused(this, byKeyboard);
}

void ControlImpl::setFocusBoundary(bool boundary) {
    if (m_isFocusBoundary == boundary) return;
    m_isFocusBoundary = boundary;
    // 与 setFocusable 同款：context 就绪时同步注册/注销边界表（Ctrl+Tab 作用域轮转依据）
    FocusManager* fm = m_context ? m_context->focusManager : nullptr;
    if (fm) {
        if (boundary) fm->registerBoundary(this);
        else          fm->unregisterBoundary(this);
    }
}

void ControlImpl::setFocusable(bool focusable) {
    if (m_focusable == focusable) return;
    m_focusable = focusable;
    FocusManager* fm = m_context ? m_context->focusManager : nullptr;
    if (fm) {
        if (focusable)
            fm->registerControl(this);
        else
            fm->unregisterControl(this);
    }
}

void ControlImpl::setTabIndex(int index) {
    if (m_tabIndex == index) return;
    m_tabIndex = index;
}

void ControlImpl::onFocusGained(bool byKeyboard) {
}

void ControlImpl::onFocusLost() {
}

void ControlImpl::onFocusScopeActivated() {
}

void ControlImpl::drawFocusRing() {
    if (!m_focused || !m_showFocusRing || !m_enable || !m_visible) return;
    if (!m_focusRingAlwaysVisible && !m_focusByKeyboard) return;
    if (!m_frameDrawRectValid) return;

    SRect dr = m_frameDrawRect;
    auto* rd = getRenderDevice();
    if (!rd) return;

    if (m_focusRingStyle == FocusRingStyle::Solid) {
        // 3-layer ring: black outer (contrast on light bg), white middle (contrast on dark bg), color accent inner
        rd->setDrawColor(SColor(0, 0, 0, 150));
        rd->drawRect({dr.left, dr.top, dr.width, dr.height});
        rd->setDrawColor(SColor(255, 255, 255, 150));
        rd->drawRect({dr.left + 1, dr.top + 1, dr.width - 2, dr.height - 2});
        rd->setDrawColor(m_focusRingColor);
        rd->drawRect({dr.left + 2, dr.top + 2, dr.width - 4, dr.height - 4});
    } else {
        float dashLen = 6.0f;
        float gapLen = 4.0f;

        for (int pass = 0; pass < 3; pass++) {
            float inset = (float)(pass + 1);
            SColor c;
            switch (pass) {
                case 0: c = SColor(0, 0, 0, 150); break;
                case 1: c = SColor(255, 255, 255, 150); break;
                default: c = m_focusRingColor; break;
            }
            rd->setDrawColor(c);

            float left = dr.left + inset;
            float top = dr.top + inset;
            float right = dr.left + dr.width - inset;
            float bottom = dr.top + dr.height - inset;

            // Top edge
            for (float x = left; x < right; x += dashLen + gapLen) {
                float endX = std::min(x + dashLen, right);
                rd->drawLine(x, top, endX, top);
            }
            // Bottom edge
            for (float x = left; x < right; x += dashLen + gapLen) {
                float endX = std::min(x + dashLen, right);
                rd->drawLine(x, bottom, endX, bottom);
            }
            // Left edge
            for (float y = top; y < bottom; y += dashLen + gapLen) {
                float endY = std::min(y + dashLen, bottom);
                rd->drawLine(left, y, left, endY);
            }
            // Right edge
            for (float y = top; y < bottom; y += dashLen + gapLen) {
                float endY = std::min(y + dashLen, bottom);
                rd->drawLine(right, y, right, endY);
            }
        }
    }
}

void ControlImpl::inheritRenderer(void) {
    if (m_renderDevice == nullptr) {
        m_renderDevice = GET_RENDERDEVICE;
    }
    if (m_textRenderer == nullptr) {
        m_textRenderer = GET_CONTEXT ? GET_CONTEXT->textRenderer : nullptr;
    }
    if (m_inputBackend == nullptr) {
        m_inputBackend = GET_CONTEXT ? GET_CONTEXT->inputBackend : nullptr;
    }
    if (m_resourceProvider == nullptr) {
        m_resourceProvider = GET_CONTEXT ? GET_CONTEXT->resourceProvider : nullptr;
    }
}

// ── Property system ──
int ControlImpl::setColorProperty(const char* prop, SColor color) {
    // CR20261116002：状态阴影颜色（生效值读取仍回退 normal）
    { int si = -1, fi = -1; if (parseBoxShadowStateKey(prop, si, fi) && fi == 0) {
        m_boxShadowState[si].color = color;
        m_boxShadowState[si].setMask |= 1u;
        return 1;
    } }
    // P0-94：拖拽视觉主题色
    if (strcmp(prop, PropertyNames::kBoxShadowColor) == 0)       { m_boxShadowColor = color; m_boxShadowColorSet = true; return 1; }
    if (strcmp(prop, PropertyNames::kDragGhostBackground) == 0) { m_dragGhostBg = color;   return 1; }
    if (strcmp(prop, PropertyNames::kDragGhostText) == 0)       { m_dragGhostText = color; return 1; }
    if (strcmp(prop, PropertyNames::kDragIndicatorColor) == 0)  { m_dragIndicator = color; return 1; }
    if (strcmp(prop, PropertyNames::kBackground) == 0)           { setNormalStateBGColor(color);   return 1; }
    if (strcmp(prop, PropertyNames::kStateHover) == 0)          { setHoverStateBGColor(color);    return 1; }
    if (strcmp(prop, PropertyNames::kStatePressed) == 0)        { setPressedStateBGColor(color);  return 1; }
    if (strcmp(prop, PropertyNames::kStateDisabled) == 0)       { setDisabledStateBGColor(color); return 1; }
    if (strcmp(prop, PropertyNames::kBorder) == 0)               { setNormalStateBDColor(color);   return 1; }
    if (strcmp(prop, PropertyNames::kBorderHover) == 0)         { setHoverStateBDColor(color);    return 1; }
    if (strcmp(prop, PropertyNames::kBorderPressed) == 0)       { setPressedStateBDColor(color);  return 1; }
    if (strcmp(prop, PropertyNames::kBorderDisabled) == 0)      { setDisabledStateBDColor(color); return 1; }
    if (strcmp(prop, PropertyNames::kText) == 0)                 { setTextNormalStateColor(color); return 1; }
    if (strcmp(prop, PropertyNames::kTextHover) == 0)           { setTextHoverStateColor(color);  return 1; }
    if (strcmp(prop, PropertyNames::kTextPressed) == 0)         { setTextPressedStateColor(color);return 1; }
    if (strcmp(prop, PropertyNames::kTextDisabled) == 0)        { setTextDisabledStateColor(color);return 1; }
    if (strcmp(prop, PropertyNames::kTextShadow) == 0)          { setTextShadowNormalStateColor(color);return 1; }
    if (strcmp(prop, PropertyNames::kTextShadowHover) == 0)    { setTextShadowHoverStateColor(color);return 1; }
    if (strcmp(prop, PropertyNames::kTextShadowPressed) == 0)  { setTextShadowPressedStateColor(color);return 1; }
    if (strcmp(prop, PropertyNames::kTextShadowDisabled) == 0) { setTextShadowDisabledStateColor(color);return 1; }
    if (strcmp(prop, PropertyNames::kFocusRingColor) == 0)     { setFocusRingColor(color); return 1; }
    return 0;
}

int ControlImpl::setStateColorProperty(const char* prop, StateColor sc) {
    if (strcmp(prop, PropertyNames::kBackground) == 0)  { setBackgroundStateColor(sc); return 1; }
    if (strcmp(prop, PropertyNames::kBorder) == 0)      { setBorderStateColor(sc);     return 1; }
    if (strcmp(prop, PropertyNames::kText) == 0)        { setTextStateColor(sc);       return 1; }
    if (strcmp(prop, PropertyNames::kTextShadow) == 0)  { setTextShadowStateColor(sc); return 1; }
    return 0;
}

int ControlImpl::setIntProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kTabIndex) == 0)  { setTabIndex(value); return 1; }
    return 0;
}

int ControlImpl::setFloatProperty(const char* prop, float value) {
    if (strcmp(prop, PropertyNames::kContentPadding) == 0) { setContentPadding(Margin{value, value, value, value}); return 1; }
    if (strcmp(prop, PropertyNames::kPadding) == 0) { setContentPadding(Margin{value, value, value, value}); return 1; }
    if (strcmp(prop, PropertyNames::kCornerRadius) == 0) { setCornerRadius(value); return 1; }
    if (strcmp(prop, PropertyNames::kBoxShadowOffsetX) == 0) { m_boxShadowOffsetX = value; m_boxShadowOffsetXSet = true; return 1; }
    if (strcmp(prop, PropertyNames::kBoxShadowOffsetY) == 0) { m_boxShadowOffsetY = value; m_boxShadowOffsetYSet = true; return 1; }
    if (strcmp(prop, PropertyNames::kBoxShadowRadius) == 0) { m_boxShadowRadius = value; m_boxShadowRadiusSet = true; return 1; }
    if (strcmp(prop, PropertyNames::kBoxShadowSpread) == 0) { m_boxShadowSpread = value; m_boxShadowSpreadSet = true; return 1; }
    // CR20261116002：状态阴影 offset/blur/spread
    { int si = -1, fi = -1; if (parseBoxShadowStateKey(prop, si, fi) && fi >= 1) {
        BoxShadowStateValues& s = m_boxShadowState[si];
        switch (fi) {
            case 1: s.offsetX = value; break;
            case 2: s.offsetY = value; break;
            case 3: s.radius = value; break;
            case 4: s.spread = value; break;
            default: return 0;
        }
        s.setMask |= (unsigned char)(1u << fi);
        return 1;
    } }
    if (strcmp(prop, PropertyNames::kDragThreshold) == 0) { m_dragThreshold = (value > 0.0f) ? value : 4.0f; return 1; }   // P0-94
    if (strcmp(prop, PropertyNames::kMarginLeft) == 0)   { Margin m = getMargin(); m.left = value; setMargin(m); return 1; }
    if (strcmp(prop, PropertyNames::kMarginTop) == 0)    { Margin m = getMargin(); m.top = value; setMargin(m); return 1; }
    if (strcmp(prop, PropertyNames::kMarginRight) == 0)  { Margin m = getMargin(); m.right = value; setMargin(m); return 1; }
    if (strcmp(prop, PropertyNames::kMarginBottom) == 0) { Margin m = getMargin(); m.bottom = value; setMargin(m); return 1; }
    return 0;
}

int ControlImpl::setStringProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kFont) == 0) {   // P0-46：font 字体名 string 通道 → Enum 通道别名（全控件受益）
        return setEnumProperty(prop, value);
    }
    if (strcmp(prop, PropertyNames::kTooltip) == 0) {   // CR20261129003：控件级显式提示
        m_tooltipText = value ? value : "";
        return 1;
    }
    if (strcmp(prop, PropertyNames::kContentPadding) == 0 || strcmp(prop, PropertyNames::kPadding) == 0) {
        float v[4] = {0,0,0,0}; int n = 0; const char* p = value;
        while (*p && n < 4) { while (*p == ' ' || *p == ',') ++p; if (!*p) break;
            char* end = nullptr; float f = strtof(p, &end); if (end == p) return 0;
            v[n++] = f > 0.0f ? f : 0.0f; p = end; }
        if (n == 1) setContentPadding(Margin{v[0],v[0],v[0],v[0]});
        else if (n == 2) setContentPadding(Margin{v[1],v[0],v[1],v[0]});
        else if (n == 4) setContentPadding(Margin{v[3],v[0],v[1],v[2]});
        else return 0;
        return 1;
    }
    if (strcmp(prop, PropertyNames::kClasses) == 0 || strcmp(prop, PropertyNames::kThemeRole) == 0) {
        std::vector<std::string> out; std::string s(value ? value : ""), cur;
        for (char c : s) { if (c == ' ' || c == ',' || c == '	') { if (!cur.empty()) { out.push_back(cur); cur.clear(); } } else cur += c; }
        if (!cur.empty()) out.push_back(cur);
        m_themeClasses = out; return 1;
    }
    return 0;
}

int ControlImpl::setBoolProperty(const char* prop, int value) {
    bool b = value != 0;
    if (strcmp(prop, PropertyNames::kThemeEligible) == 0) { m_themeEligible = b; return 1; }
    // P0-94：拖拽标志
    if (strcmp(prop, PropertyNames::kDraggable) == 0)       { m_draggable = b;    return 1; }
    if (strcmp(prop, PropertyNames::kDroppable) == 0)       { m_droppable = b;    return 1; }
    if (strcmp(prop, PropertyNames::kReorderable) == 0)     { m_reorderable = b;  return 1; }
    if (strcmp(prop, PropertyNames::kDragVisual) == 0)      { m_dragVisual = b;   return 1; }
    if (strcmp(prop, PropertyNames::kDragAccept) == 0)      { DragSetAccept(this, b); return 1; }
    if (strcmp(prop, PropertyNames::kVisible) == 0)         { setVisible(b); return 1; }
    if (strcmp(prop, PropertyNames::kEnabled) == 0)         { setEnable(b);  return 1; }
    if (strcmp(prop, PropertyNames::kTransparent) == 0)     { setTransparent(b); return 1; }
    if (strcmp(prop, PropertyNames::kBorderVisible) == 0)  { setBorderVisible(b); return 1; }
    if (strcmp(prop, PropertyNames::kFocusable) == 0)       { setFocusable(b); return 1; }
    if (strcmp(prop, PropertyNames::kShowFocusRing) == 0)   { setShowFocusRing(b); return 1; }
    if (strcmp(prop, PropertyNames::kFocusRingAlwaysVisible) == 0) { setFocusRingAlwaysVisible(b); return 1; }
    if (strcmp(prop, PropertyNames::kFocusBoundary) == 0)   { setFocusBoundary(b); return 1; }
    if (strcmp(prop, PropertyNames::kAlwaysOnTop) == 0)     { setAlwaysOnTop(b); return 1; }
    return 0;
}

int ControlImpl::setEnumProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kState) == 0) {
        if (strcmp(value, PropertyNames::kStateKeyNormal) == 0)   { setState(ControlState::Normal);   return 1; }
        if (strcmp(value, PropertyNames::kStateKeyHover) == 0)    { setState(ControlState::Hover);    return 1; }
        if (strcmp(value, PropertyNames::kStateKeyPressed) == 0)  { setState(ControlState::Pressed);  return 1; }
        if (strcmp(value, PropertyNames::kStateKeyDisabled) == 0) { setState(ControlState::Disabled); return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kFocusRingStyle) == 0) {
        if (strcmp(value, PropertyNames::kFocusRingSolid) == 0)  { setFocusRingStyle(FocusRingStyle::Solid);  return 1; }
        if (strcmp(value, PropertyNames::kFocusRingDashed) == 0) { setFocusRingStyle(FocusRingStyle::Dashed); return 1; }
        return 0;
    }
    return 0;
}

int ControlImpl::setPtrProperty(const char* prop, void* value) {
    if (prop && strcmp(prop, PropertyNames::kPropContextMenu) == 0) {
        if (!value) { clearContextMenuBinding(); return 1; }
        auto* cm = dynamic_cast<ContextMenu*>(reinterpret_cast<Control*>(value));
        if (cm) {
            setContextMenu(std::dynamic_pointer_cast<ContextMenu>(cm->getThis()));
            return 1;
        }
        return 0;
    }
    return 0;
}

int ControlImpl::getPtrProperty(const char* prop, void*& out) {
    return 0;
}

int ControlImpl::setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) {
    if (!event) return 0;
    // P0-86：cb == nullptr = 解绑（erase；原 return 0 语义无调用方依赖）
    if (!cb) {
        m_cCallbacks.erase(event);
        return 1;
    }
    m_cCallbacks[event] = {cb, userData};
    return 1;
}

void ControlImpl::clearAllCallbacks() {
    m_cCallbacks.clear();
}

void ControlImpl::fireCCallback(const char* eventName, CCallbackData data, const void* ptr) {
    auto it = m_cCallbacks.find(eventName);
    if (it == m_cCallbacks.end() || !it->second.cb) return;
    UIEventData evt;
    memset(&evt, 0, sizeof(evt));
    evt.eventName = eventName;
    switch (data) {
    case CCallbackData::Int:       if (ptr) evt.data.intVal = *static_cast<const int*>(ptr); break;
    case CCallbackData::Float:     if (ptr) evt.data.floatVal = *static_cast<const float*>(ptr); break;
    case CCallbackData::String:    if (ptr) evt.data.strVal = static_cast<const char*>(ptr); break;
    case CCallbackData::Ptr:       if (ptr) evt.data.ptrVal = const_cast<void*>(ptr); break;
    case CCallbackData::Selection: if (ptr) { auto* s = static_cast<const SelectionPayload*>(ptr); evt.data.selection = {s->idx, s->val}; } break;
    case CCallbackData::TreeNode:  if (ptr) { auto* t = static_cast<const TreeNodePayload*>(ptr); evt.data.treeNode = {t->id, t->userData, t->oldText, t->newText, t->readOnly}; } break;
    case CCallbackData::Color:     if (ptr) { auto* c = static_cast<const ColorPayload*>(ptr); evt.data.color = {c->r, c->g, c->b, c->a}; } break;
    case CCallbackData::Grid:      if (ptr) { auto* g = static_cast<const GridPayload*>(ptr); evt.data.grid = {g->row, g->col, g->asc, g->oldText, g->newText, g->readOnly}; } break;
    case CCallbackData::Resize:    if (ptr) { auto* r = static_cast<const ResizePayload*>(ptr); evt.data.resize = {r->col, r->oldWidth, r->newWidth, r->canceled}; } break;
    case CCallbackData::Drag:      if (ptr) {   // P0-94
        auto* b = static_cast<const DragEventBundle*>(ptr);
        evt.data.drag.payload.kind = b->kind;
        evt.data.drag.payload.id = b->id;
        evt.data.drag.payload.index = b->index;
        evt.data.drag.payload.text = b->text;
        evt.data.drag.payload.userData = b->userData;
        evt.data.drag.payload.source = reinterpret_cast<UIControlHandle>(b->source);
        evt.data.drag.hint.kind = b->hintKind;
        evt.data.drag.hint.index = b->hintIndex;
        evt.data.drag.hint.targetId = b->hintTargetId;
        evt.data.drag.dropped = b->dropped;
    } break;
    default: break;
    }
    // P0-94 修复：ControlImpl 虚拟继承 Control（子对象地址不同）——句柄统一为 Control* 子对象
    it->second.cb(reinterpret_cast<UIControlHandle>(static_cast<Control*>(this)), &evt, it->second.userData);
}

int ControlImpl::getColorProperty(const char* prop, SColor& out) {
    // CR20261116002：状态键返回生效值（未设置回退 normal）
    { int si = -1, fi = -1; if (parseBoxShadowStateKey(prop, si, fi) && fi == 0) { out = getEffectiveBoxShadowColor(si); return 1; } }
    if (strcmp(prop, PropertyNames::kBoxShadowColor) == 0) { out = m_boxShadowColor; return 1; }
    // P0-94：拖拽视觉主题色
    if (strcmp(prop, PropertyNames::kDragGhostBackground) == 0) { out = m_dragGhostBg;   return 1; }
    if (strcmp(prop, PropertyNames::kDragGhostText) == 0)       { out = m_dragGhostText; return 1; }
    if (strcmp(prop, PropertyNames::kDragIndicatorColor) == 0)  { out = m_dragIndicator; return 1; }
    StateColor bg = getBackgroundStateColor();
    StateColor bd = getBorderStateColor();
    StateColor txt = getTextStateColor();
    StateColor shd = getTextShadowStateColor();
    if (strcmp(prop, PropertyNames::kBackground) == 0)          { out = bg.getNormal();  return 1; }
    if (strcmp(prop, PropertyNames::kStateHover) == 0)    { out = bg.getHover();   return 1; }
    if (strcmp(prop, PropertyNames::kStatePressed) == 0)  { out = bg.getPressed(); return 1; }
    if (strcmp(prop, PropertyNames::kStateDisabled) == 0) { out = bg.getDisabled();return 1; }
    if (strcmp(prop, PropertyNames::kBorder) == 0)              { out = bd.getNormal();  return 1; }
    if (strcmp(prop, PropertyNames::kBorderHover) == 0)        { out = bd.getHover();   return 1; }
    if (strcmp(prop, PropertyNames::kBorderPressed) == 0)      { out = bd.getPressed(); return 1; }
    if (strcmp(prop, PropertyNames::kBorderDisabled) == 0)     { out = bd.getDisabled();return 1; }
    if (strcmp(prop, PropertyNames::kText) == 0)                { out = txt.getNormal();  return 1; }
    if (strcmp(prop, PropertyNames::kTextHover) == 0)          { out = txt.getHover();   return 1; }
    if (strcmp(prop, PropertyNames::kTextPressed) == 0)        { out = txt.getPressed(); return 1; }
    if (strcmp(prop, PropertyNames::kTextDisabled) == 0)       { out = txt.getDisabled();return 1; }
    if (strcmp(prop, PropertyNames::kTextShadow) == 0)         { out = shd.getNormal();  return 1; }
    // P0-49：text-shadow per-state 读回补齐（与 background/border/text 三组四态口径一致）
    if (strcmp(prop, PropertyNames::kTextShadowHover) == 0)    { out = shd.getHover();    return 1; }
    if (strcmp(prop, PropertyNames::kTextShadowPressed) == 0)  { out = shd.getPressed();  return 1; }
    if (strcmp(prop, PropertyNames::kTextShadowDisabled) == 0) { out = shd.getDisabled(); return 1; }
    if (strcmp(prop, PropertyNames::kFocusRingColor) == 0)     { out = getFocusRingColor(); return 1; }
    return 0;
}

int ControlImpl::getStateColorProperty(const char* prop, StateColor& out) {
    if (strcmp(prop, PropertyNames::kBackground) == 0) { out = getBackgroundStateColor(); return 1; }
    if (strcmp(prop, PropertyNames::kBorder) == 0)     { out = getBorderStateColor();     return 1; }
    if (strcmp(prop, PropertyNames::kText) == 0)       { out = getTextStateColor();       return 1; }
    if (strcmp(prop, PropertyNames::kTextShadow) == 0){ out = getTextShadowStateColor(); return 1; }
    return 0;
}

int ControlImpl::getBoolProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kThemeEligible) == 0) { out = m_themeEligible ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kDraggable) == 0)   { out = m_draggable ? 1 : 0;   return 1; }   // P0-94
    if (strcmp(prop, PropertyNames::kDroppable) == 0)   { out = m_droppable ? 1 : 0;   return 1; }
    if (strcmp(prop, PropertyNames::kReorderable) == 0) { out = m_reorderable ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kDragVisual) == 0)  { out = m_dragVisual ? 1 : 0;  return 1; }
    if (strcmp(prop, PropertyNames::kDragActive) == 0)  { out = DragQueryActive(this) ? 1 : 0; return 1; }   // 只读
    if (strcmp(prop, PropertyNames::kVisible) == 0)         { out = getVisible() ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kEnabled) == 0)         { out = getEnable()  ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kTransparent) == 0)     { out = getTransparent() ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kBorderVisible) == 0)  { out = getBorderVisible() ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kFocusable) == 0)       { out = isFocusable() ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kShowFocusRing) == 0)   { out = getShowFocusRing() ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kFocusRingAlwaysVisible) == 0) { out = getFocusRingAlwaysVisible() ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kFocusBoundary) == 0)   { out = isFocusBoundary() ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kAlwaysOnTop) == 0)     { out = isAlwaysOnTop() ? 1 : 0; return 1; }
    return 0;
}

int ControlImpl::getIntProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kTabIndex) == 0)  { out = getTabIndex(); return 1; }
    return 0;
}

int ControlImpl::getFloatProperty(const char* prop, float& out) {
    if (strcmp(prop, PropertyNames::kContentPadding) == 0 || strcmp(prop, PropertyNames::kPadding) == 0) { out = m_contentPadding.left; return 1; }
    if (strcmp(prop, PropertyNames::kCornerRadius) == 0) { out = m_cornerRadius; return 1; }
    if (strcmp(prop, PropertyNames::kBoxShadowOffsetX) == 0) { out = m_boxShadowOffsetX; return 1; }
    if (strcmp(prop, PropertyNames::kBoxShadowOffsetY) == 0) { out = m_boxShadowOffsetY; return 1; }
    if (strcmp(prop, PropertyNames::kBoxShadowRadius) == 0) { out = m_boxShadowRadius; return 1; }
    if (strcmp(prop, PropertyNames::kBoxShadowSpread) == 0) { out = m_boxShadowSpread; return 1; }
    // CR20261116002：状态键返回生效值（未设置回退 normal）
    { int si = -1, fi = -1; if (parseBoxShadowStateKey(prop, si, fi) && fi >= 1) { out = getEffectiveBoxShadowFloat(si, fi); return 1; } }
    if (strcmp(prop, PropertyNames::kDragThreshold) == 0) { out = m_dragThreshold; return 1; }   // P0-94
    if (strcmp(prop, PropertyNames::kMarginLeft) == 0)   { out = getMargin().left; return 1; }
    if (strcmp(prop, PropertyNames::kMarginTop) == 0)    { out = getMargin().top; return 1; }
    if (strcmp(prop, PropertyNames::kMarginRight) == 0)  { out = getMargin().right; return 1; }
    if (strcmp(prop, PropertyNames::kMarginBottom) == 0) { out = getMargin().bottom; return 1; }
    return 0;
}

int ControlImpl::getStringProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kFont) == 0) {   // P0-46：string 通道读回枚举名（FontNameToString 返回静态串）
        const char* s = nullptr;
        if (getEnumProperty(prop, s)) { out = s; return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kContentPadding) == 0) {
        static thread_local std::string s;
        char buf[128]; snprintf(buf, sizeof(buf), "%g %g %g %g", m_contentPadding.left, m_contentPadding.top, m_contentPadding.right, m_contentPadding.bottom);
        s = buf; out = s.c_str(); return 1;
    }
    if (strcmp(prop, PropertyNames::kId) == 0) { out = m_jsonId.c_str(); return 1; }
    if (strcmp(prop, PropertyNames::kTooltip) == 0) {
        static thread_local std::string s;
        s = m_tooltipText; out = s.c_str(); return 1;
    }
    if (strcmp(prop, PropertyNames::kClasses) == 0) {
        static thread_local std::string s;
        s.clear(); for (size_t i = 0; i < m_themeClasses.size(); ++i) { if (i) s += ' '; s += m_themeClasses[i]; }
        out = s.c_str(); return 1;
    }
    if (strcmp(prop, PropertyNames::kControlType) == 0) {
        switch (getControlType()) {
        case ControlType::Label:         out = PropertyNames::kControlTypeLabel; return 1;
        case ControlType::Button:        out = PropertyNames::kControlTypeButton; return 1;
        case ControlType::EditBox:       out = PropertyNames::kControlTypeEditBox; return 1;
        case ControlType::ComboBox:      out = PropertyNames::kControlTypeComboBox; return 1;
        case ControlType::TextArea:      out = PropertyNames::kControlTypeTextArea; return 1;
        case ControlType::CheckBox:      out = PropertyNames::kControlTypeCheckBox; return 1;
        case ControlType::ProgressBar:   out = PropertyNames::kControlTypeProgressBar; return 1;
        case ControlType::Slider:        out = PropertyNames::kControlTypeSlider; return 1;
        case ControlType::ScrollBar:     out = PropertyNames::kControlTypeScrollBar; return 1;
        case ControlType::Panel:         out = PropertyNames::kControlTypePanel; return 1;
        case ControlType::WinFrame:      out = PropertyNames::kControlTypeWinFrame; return 1;
        case ControlType::ColorPicker:   out = PropertyNames::kControlTypeColorPicker; return 1;
        case ControlType::Splitter:      out = PropertyNames::kControlTypeSplitter; return 1;
        case ControlType::TreeView:      out = PropertyNames::kControlTypeTreeView; return 1;
        case ControlType::NumericUpDown: out = PropertyNames::kControlTypeNumericUpDown; return 1;
        case ControlType::Popup:         out = PropertyNames::kControlTypePopup; return 1;
        case ControlType::ConfirmPopup:  out = PropertyNames::kControlTypeConfirmPopup; return 1;
        case ControlType::Dialog:        out = PropertyNames::kControlTypeDialog; return 1;
        case ControlType::MenuItem:      out = PropertyNames::kControlTypeMenuItem; return 1;
        case ControlType::MenuPanel:     out = PropertyNames::kControlTypeMenuPanel; return 1;
        case ControlType::MenuBar:       out = PropertyNames::kControlTypeMenuBar; return 1;
        case ControlType::Image:         out = PropertyNames::kControlTypeImage; return 1;
        case ControlType::Animation:     out = PropertyNames::kControlTypeAnimation; return 1;
        case ControlType::HandleControl: out = PropertyNames::kControlTypeHandleControl; return 1;
        case ControlType::Shape:         out = PropertyNames::kControlTypeShape; return 1;
        case ControlType::ListView:      out = PropertyNames::kControlTypeListView; return 1;
        case ControlType::StatusBar:     out = PropertyNames::kControlTypeStatusBar; return 1;
        case ControlType::TabControl:    out = PropertyNames::kControlTypeTabControl; return 1;
        case ControlType::CodeEditor:    out = PropertyNames::kControlTypeCodeEditor; return 1;
        default: return 0;
        }
    }
    return 0;
}

int ControlImpl::getEnumProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kState) == 0) {
        switch (getState()) {
        case ControlState::Normal:   out = PropertyNames::kStateKeyNormal;   return 1;
        case ControlState::Hover:    out = PropertyNames::kStateKeyHover;    return 1;
        case ControlState::Pressed:  out = PropertyNames::kStateKeyPressed;  return 1;
        case ControlState::Disabled: out = PropertyNames::kStateKeyDisabled; return 1;
        }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kFocusRingStyle) == 0) {
        switch (getFocusRingStyle()) {
        case FocusRingStyle::Solid:  out = PropertyNames::kFocusRingSolid;  return 1;
        case FocusRingStyle::Dashed: out = PropertyNames::kFocusRingDashed; return 1;
        }
        return 0;
    }
    return 0;
}

// ── TopControl::eventLoopEntry（事件循环 + 子视口回退）──
// 子视口内未消费的事件（空白区/未命中的 MouseDown 等）转发 owner 树处理：
// 覆盖画布的子视口下，owner 的 splitter 等控件仍可拖拽（CornerstoneDesigner 场景）。
// 回退须先补跑 owner 队列的 before/after watchers——Splitter 的续拖（updateDrag/
// endDrag）注册在 owner 队列的 watcher 上；视口队列的 watcher 跑过 ≠ owner 队列
// 的跑过。owner 消费（watcher 或 handleEvent）后不再二次分发。
void TopControl::eventLoopEntry(void){
    if (!m_eventQueueInstance) return;
    int evCount = 0;
    shared_ptr<Event> eventInQueue = m_eventQueueInstance->popEventFromQueue();
    while(eventInQueue != nullptr){
        evCount++;
        // CR20261223002：事件级、分发期派生焦点来源（指针按下隐藏旧环；键盘白名单标记键盘来源；结束即清）
        FocusManager::EventDispatchScope sourceScope(m_context, *eventInQueue);
        if (m_context && m_context->tooltip)
            m_context->tooltip->onEvent(*eventInQueue);
        if (eventInQueue->m_type == EventType::DropFile) {
            // P0-100：内部队列拖放（OS 文件/文本）→ 实例级回调（不经控件树分发）
            DispatchDropFileEvent(m_context, *eventInQueue);
            eventInQueue = m_eventQueueInstance->popEventFromQueue();
            continue;
        }
        bool consumed = DragPreHandleEvent(m_context, *eventInQueue);   // P0-94：拖拽前置（拖动期消费 Move/Up/Esc）
        if (!consumed) {
            consumed = m_eventQueueInstance->notifyBeforeEventHandlingWatchers(eventInQueue);
        }
        if (!consumed) {
            consumed = handleEvent(eventInQueue);
        }
        m_eventQueueInstance->notifyAfterEventHandlingWatchers(eventInQueue);
        if (!consumed && m_context && m_context->owner
            && m_context->owner->bench) {
            EventQueue* ownerQueue = m_context->owner->eventQueue;
            bool ownerConsumed = ownerQueue
                && ownerQueue->notifyBeforeEventHandlingWatchers(eventInQueue);
            if (!ownerConsumed) {
                m_context->owner->bench->handleEvent(eventInQueue);
            }
            if (ownerQueue) {
                ownerQueue->notifyAfterEventHandlingWatchers(eventInQueue);
            }
        }
        eventInQueue = m_eventQueueInstance->popEventFromQueue();
    }
}
