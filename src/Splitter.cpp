#define NOMINMAX
#include "Splitter.h"
#include "Window.h"
#include "LayoutEngine.h"
#include "Panel.h"
#include "GraphTool.h"
#include "PropertyNames.h"
#include "PlatformUtils.h"
#include "EventQueue.h"
#include <algorithm>
#include <cmath>

Splitter::Splitter(Control* parent, const SRect& rect,
                   float xScale, float yScale)
    : ControlImpl(parent, xScale, yScale)
    , m_orientation(true)
    , m_first(nullptr), m_second(nullptr)
    , m_thickness(ConstDef::SPLITTER_THICKNESS_H)
    , m_minFirst(ConstDef::SPLITTER_MIN_SIZE_DEFAULT), m_minSecond(ConstDef::SPLITTER_MIN_SIZE_DEFAULT)
    , m_splitRatio(0.5f)
    , m_dragging(false)
    , m_dragWatcherRegistered(false)
    , m_dragStartRatio(0.5f)
, m_dragStartMousePos{0,0}
    , m_dragStartScreenPos(0.0f)
    , m_dragStartLocalPos(0.0f)
    , m_lastClickTime(0)
    , m_colorNormal(ConstDef::SPLITTER_COLOR_NORMAL)
    , m_colorHover(ConstDef::SPLITTER_COLOR_HOVER)
    , m_colorDrag(ConstDef::SPLITTER_COLOR_DRAG)
    , m_colorDisabled(ConstDef::SPLITTER_COLOR_NORMAL)
    , m_lineNormalSet(false)
    , m_lineHoverSet(false)
    , m_hovered(false)
    , m_cursorResize(nullptr), m_cursorDefault(nullptr)
    , m_lastRect()
    , m_onSplitterMoved(nullptr)
{
    m_ctlType = ControlType::Splitter;
    m_rect = rect;
    setFocusable(true);
}

Splitter::~Splitter() {
    cleanupCursors();
}

void Splitter::create() {
    if (m_isCreated) return;
    if (GET_CONTEXT == nullptr) return;  // 未挂入实例上下文：延迟创建
    ControlImpl::create();
    m_focusable = false;  // 强制 FocusManager 重新注册
    setFocusable(true);
    m_isCreated = true;
}

void Splitter::setParent(Control* parent) {
    ControlImpl::setParent(parent);
    // CR20261203008：链接先于 parent 挂载时，pending union 在挂父后补一次
    consumePendingOrientation();
}

void Splitter::draw() {
    if (!m_visible) return;
    auto* dev = getRenderDevice();
    if (!dev) return;

    beforeDraw();  // sets m_frameDrawRect, m_frameDrawRectValid=true, draws background

    // P0-42：把手线色 = 通用组（colors.background 三态）驱动，line* 专用键优先；disabled 独立
    SColor lineColor = m_colorNormal;
    if (!m_enable)       lineColor = m_colorDisabled;
    else if (m_dragging) lineColor = m_colorDrag;
    else if (m_hovered)  lineColor = m_colorHover;
    dev->setDrawColor(lineColor);
    dev->fillRect(m_frameDrawRect);

    afterDraw();  // draws border, draws focus ring
}

bool Splitter::handleEvent(shared_ptr<Event> event) {
    if (!m_enable || !m_visible) return false;
    // 三模式均可拖拽：
    // - linked 自动模式（引擎外）：需 linked 面板存活（ensureControls）
    // - 引擎模式（布局引擎容器内）/ 手柄模式（无 linked）：无面板也可拖
    //   （手柄模式：拖动自身 + 上报 ratio，布局由应用侧维护——见 Splitter_Design §8.9）
    bool hasLinked = (m_first || m_second);
    if (!m_dragging && getLinkedLayoutMode() == LinkedLayoutMode::Manual &&
        hasLinked && !ensureControls()) return false;

    if (m_dragging) {
        if (event->m_type == EventType::MouseMove) {
            updateDrag({event->mousePos.x, event->mousePos.y});
            return true;
        }
        if (event->m_type == EventType::MouseUp) {
            endDrag(event->mouseButton.x, event->mouseButton.y);
            return true;
        }
        return false;
    }

    if (event->m_type == EventType::MouseDown &&
        event->mouseButton.button == MouseButton::Left) {
        if (isContainsPoint(event->mouseButton.x, event->mouseButton.y)) {
            handleDoubleClick();
            startDrag({event->mouseButton.x, event->mouseButton.y});
            return true;
        }
    }

    if (event->m_type == EventType::MouseMove) {
        bool inside = isContainsPoint(event->mousePos.x, event->mousePos.y);
        if (inside != m_hovered) { m_hovered = inside; }
        updateCursor(inside);
    }
    if (event->m_type == EventType::KeyDown && getFocused()) {
        handleKeyEvent(event);
        return true;
    }
    return false;
}

void Splitter::setVisible(bool visible) {
    ControlImpl::setVisible(visible);
    if (!visible) {
        m_hovered = false;
        m_mouseInside = false;
        Cursor::restoreDefault(getThis().get());   // disabled/hidden 清理 owner
    }
}

void Splitter::setEnable(bool enable) {
    ControlImpl::setEnable(enable);
    if (!enable) {
        m_hovered = false;
        m_mouseInside = false;
        Cursor::restoreDefault(getThis().get());
    }
}

void Splitter::onMouseEnter(float x, float y) {
    ControlImpl::onMouseEnter(x, y);
    if (m_enable && m_visible && !m_dragging) {
        m_hovered = true;
        updateCursor(true);
    }
}

void Splitter::onMouseLeave(float x, float y) {
    ControlImpl::onMouseLeave(x, y);
    m_hovered = false;
    if (!m_dragging) {
        Cursor::restoreDefault(getThis().get());   // owner 仲裁
    }
}

void Splitter::setRect(SRect rect) {
    // CR20261203008：linked 模式即使 rect 与缓存相同也需重新归一跨轴（外部可能改了
    // first/second 几何）；无 linked 时沿用早退以抑制递归。
    if (rect == m_lastRect && !(m_first && m_second)) return;
    ControlImpl::setRect(rect);
    m_lastRect = rect;
    // 引擎/布局模式由各自逻辑处理；仅 Manual 做 linked 自动布局
    if (getLinkedLayoutMode() == LinkedLayoutMode::Manual && m_first && m_second)
        applySplitRatio(m_splitRatio);
}

void Splitter::setOrientation(bool horizontal) {
    const bool changed = (m_orientation != horizontal);
    if (!changed) return;   // CR20261203008：保留自定义 thickness/几何
    m_orientation = horizontal;
    if (!m_thicknessExplicit)
        m_thickness = horizontal ? ConstDef::SPLITTER_THICKNESS_H
                                 : ConstDef::SPLITTER_THICKNESS_V;

    const LinkedLayoutMode mode = getLinkedLayoutMode();
    if (mode != LinkedLayoutMode::Manual) {
        // 布局优先：不 union/不改几何；链接未齐时保留 pending 等 attach 后判定
        m_orientationPending = !(m_first && m_second);
        m_orientationDirty = false;
        return;
    }

    Control* p = getParent();
    if (!(m_first && m_second && p &&
          m_first->getParent() == p && m_second->getParent() == p)) {
        m_orientationPending = true;   // 链接未齐：attach 后 union
        m_orientationDirty = false;
        return;
    }

    // CR20261206001：先校验新方向 groupEdge；无效不 union、不改跨轴
    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) {
        m_orientationPending = false;
        m_orientationDirty = true;     // 待 groupEdge 恢复后下一次 apply 归一
        return;
    }

    m_orientationPending = false;
    m_orientationDirty = false;
    normalizeOrientationUnion();
    applySplitRatio(m_splitRatio);
}

void Splitter::setLinkedControls(shared_ptr<Control> first, shared_ptr<Control> second) {
    m_firstWeak = first; m_secondWeak = second;
    m_first = first.get(); m_second = second.get();
    if (!consumePendingOrientation() &&
        getLinkedLayoutMode() == LinkedLayoutMode::Manual)
        applySplitRatio(m_splitRatio);
}

void Splitter::clearLinkedControls() {
    m_firstWeak.reset(); m_secondWeak.reset();
    m_first = nullptr; m_second = nullptr;
}

void Splitter::setFirstControl(shared_ptr<Control> first) {
    m_firstWeak = first; m_first = first.get();
    consumePendingOrientation();
}

void Splitter::setSecondControl(shared_ptr<Control> second) {
    m_secondWeak = second; m_second = second.get();
    if (!consumePendingOrientation() &&
        getLinkedLayoutMode() == LinkedLayoutMode::Manual &&
        m_first && m_second)
        applySplitRatio(m_splitRatio);
}

void Splitter::setMinSize(float a, float b) { m_minFirst = a; m_minSecond = b; }
void Splitter::setThickness(float px) {
    m_thickness = px;
    m_thicknessExplicit = true;   // CR20261203008：显式 thickness 不随方向切换重置
}

void Splitter::emitMoved(float ratio) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);

    // 读回始终同步当前实际 ratio
    m_splitRatio = ratio;

    // 所有实际发射路径都推进 baseline；同值不重复
    if (std::fabs(ratio - m_lastDragRatio) < 1e-6f) return;
    m_lastDragRatio = ratio;

    if (m_onSplitterMoved)
        m_onSplitterMoved(std::static_pointer_cast<Splitter>(shared_from_this()), m_splitRatio);
    fireCCallback(PropertyNames::kEventMoved, CCallbackData::Float, &m_splitRatio);
}

void Splitter::setSplitRatio(float ratio) {
    const float oldRatio = m_splitRatio;
    const float requested = std::clamp(ratio, 0.0f, 1.0f);

    if (getLinkedLayoutMode() == LinkedLayoutMode::Manual) {
        if (m_first && m_second) {
            float origin, span, minF, minS;
            if (computeAvailableSpan(origin, span, minF, minS)) {
                applySplitRatio(requested);   // 不提前写 m_splitRatio
                if (computeAvailableSpan(origin, span, minF, minS) && span > 0.0f) {
                    const float actual = m_orientation ? m_first->getRect().width
                                                       : m_first->getRect().height;
                    const float actualRatio = std::clamp(actual / span, 0.0f, 1.0f);
                    if (std::fabs(actualRatio - oldRatio) >= 1e-6f)
                        emitMoved(actualRatio);
                    else
                        m_splitRatio = actualRatio;
                } else {
                    // 第二次 compute 失败：读回回退请求值，不 moved
                    m_splitRatio = requested;
                }
            } else {
                m_splitRatio = requested;   // 无效退化：只读回，不 moved
            }
        } else if (!m_first && !m_second) {
            m_splitRatio = requested;       // 手柄：读回
            if (std::fabs(requested - oldRatio) >= 1e-6f)
                emitMoved(requested);
        } else {
            m_splitRatio = requested;       // 半链接：只读回，不 moved
        }
    } else {
        m_splitRatio = requested;           // Flow/Priority：只读回，不 moved
    }
}

void Splitter::setColor(SColor n, SColor h, SColor d) { m_colorNormal = n; m_colorHover = h; m_colorDrag = d; }
void Splitter::setOnSplitterMoved(OnSplitterMovedHandler h) { m_onSplitterMoved = h; }

// ── Private ──

Splitter::LinkedLayoutMode Splitter::getLinkedLayoutMode() {
    auto* p = dynamic_cast<Panel*>(getParent());
    if (!p || !p->getLayoutEngine()) return LinkedLayoutMode::Manual;

    const std::string type = p->getLayoutEngine()->getType();
    if (type == PropertyNames::kLayoutTypeHFlow ||
        type == PropertyNames::kLayoutTypeVFlow) {
        return LinkedLayoutMode::FlowEngine;
    }
    if (type != PropertyNames::kLayoutTypeAnchor)
        return LinkedLayoutMode::LayoutPriority;   // grid/未知

    AnchorInfo a, b, s;
    const bool ha = m_first && p->getChildAnchorProps(m_first, a);
    const bool hb = m_second && p->getChildAnchorProps(m_second, b);
    const bool hs = p->getChildAnchorProps(this, s);
    if (!ha && !hb && !hs) return LinkedLayoutMode::Manual;  // 根 anchor 服务其它控件

    if (!(ha && hb && hs)) return LinkedLayoutMode::LayoutPriority;

    const char* need = m_orientation ? PropertyNames::kJsonAnchorStretchY
                                     : PropertyNames::kJsonAnchorStretchX;
    if (a.anchor != need || b.anchor != need || s.anchor != need)
        return LinkedLayoutMode::LayoutPriority;

    const auto same = [](float x, float y) { return std::fabs(x - y) < 1e-4f; };
    if (m_orientation) {
        if (!same(a.offset.top, b.offset.top) || !same(a.offset.bottom, b.offset.bottom) ||
            !same(a.offset.top, s.offset.top) || !same(a.offset.bottom, s.offset.bottom))
            return LinkedLayoutMode::LayoutPriority;
    } else {
        if (!same(a.offset.left, b.offset.left) || !same(a.offset.right, b.offset.right) ||
            !same(a.offset.left, s.offset.left) || !same(a.offset.right, s.offset.right))
            return LinkedLayoutMode::LayoutPriority;
    }
    return LinkedLayoutMode::Manual;
}

void Splitter::updateEngineDrag(float deltaLogic) {
    auto* pctl = dynamic_cast<Panel*>(getParent());
    if (!pctl || !pctl->getLayoutEngine()) return;

    static bool tempDiag = false;
    (void)tempDiag;

    auto& kids = pctl->getChildren();
    int idx = -1;
    for (size_t i = 0; i < kids.size(); ++i)
        if (kids[i].get() == this) { idx = (int)i; break; }
    if (idx <= 0) return;

    // 前段/后段边界：本 splitter 前后连续非 splitter 元素群（典型 = 各一面板）
    int prevStart = idx - 1;
    while (prevStart >= 0 && kids[prevStart]->getControlType() == ControlType::Splitter) --prevStart;
    if (prevStart < 0) return;
    auto& prevEl = kids[prevStart];
    float prevFw = pctl->getChildFlowWeight(prevEl.get());
    SRect pr = prevEl->getRect();
    float segW = m_orientation ? pr.width : pr.height;

    // 后段总宽（下一 splitter 之前所有非 splitter 元素宽；典型 = 一面板）
    int rearEnd = idx + 1;
    while (rearEnd < (int)kids.size() && kids[rearEnd]->getControlType() != ControlType::Splitter) ++rearEnd;
    if (rearEnd <= idx + 1) return;
    auto& rearEl = kids[idx + 1];
    SRect rr = rearEl->getRect();
    float rearW = m_orientation ? rr.width : rr.height;
    float rearFw = pctl->getChildFlowWeight(rearEl.get());
    float totalSpan = segW + rearW;

    // 首帧：锁定拖拽起始的前段/后段宽（后续帧一律基于它累加）
    if (m_dragStartSegW < 0.0f) {
        m_dragStartSegW = segW;
        m_dragStartRearW = rearW;
    }

    // 其余段固定项（前段/后段之外，fw<=0 且非 splitter 的宽）
    float fixedOthers = 0.0f;
    for (int j = 0; j < (int)kids.size(); ++j) {
        if (j == prevStart || (j > idx && j < rearEnd)) continue;
        auto& k = kids[j];
        if (k->getControlType() == ControlType::Splitter) continue;
        if (pctl->getChildFlowWeight(k.get()) > 0.0f) continue;
        SRect r2 = k->getRect();
        fixedOthers += m_orientation ? r2.width : r2.height;
    }
    float containerInner = m_orientation ? pctl->getLocalRect().width : pctl->getLocalRect().height;
    float splitterThick = getThickness();
    float maxByFixed = containerInner - fixedOthers - splitterThick;

    // 两式拖拽语义（CornerstoneDesigner 布局：左右固定 + 中间弹性）：
    // 1) 前段固定 → 修改前段固定宽（左边界拖动）
    // 2) 前段弹性 & 后段固定 → 修改后段固定宽（右边界拖动），前段弹性自动补偿
    // 3) 双弹性段 → 降级：前段锁定为固定宽（基础保护）
    if (prevFw <= 0.0f) {
        // 固定基准：起点宽 + 累计 delta（而非"当前宽+累计 delta"——避免双重累加）
        float target = std::clamp(m_dragStartSegW + deltaLogic, m_minFirst,
            std::min(totalSpan - m_minSecond, maxByFixed - m_minSecond));
        if (m_orientation)
            prevEl->setRect(SRect(pr.left, pr.top, target, pr.height));
        else
            prevEl->setRect(SRect(pr.left, pr.top, pr.width, target));
    } else if (rearFw <= 0.0f) {
        // 后段固定：拖动边界 → 后段宽 = span - (前段宽+delta)
        float targetRear = std::clamp(m_dragStartRearW - deltaLogic, m_minSecond,
            std::max(m_minSecond, totalSpan - m_minFirst));
        if (m_orientation)
            rearEl->setRect(SRect(rr.left, rr.top, targetRear, rr.height));
        else
            rearEl->setRect(SRect(rr.left, rr.top, rr.width, targetRear));
    } else {
        float target = std::clamp(m_dragStartSegW + deltaLogic, m_minFirst, totalSpan - m_minSecond);
        pctl->setChildFlowProps(prevEl.get(), FlowItemProps{0.0f});
        if (m_orientation)
            prevEl->setRect(SRect(pr.left, pr.top, target, pr.height));
        else
            prevEl->setRect(SRect(pr.left, pr.top, pr.width, target));
    }
    pctl->reflowChildren();

    // ratio 回调：splitter 中线 / 容器内宽（逻辑坐标）
    Control* p = getParent();
    float inner = p ? (m_orientation ? p->getLocalRect().width : p->getLocalRect().height) : 0.0f;
    if (inner > 0.0f) {
        SRect sr = getRect();
        float center = m_orientation ? (sr.left + m_thickness * 0.5f) : (sr.top + m_thickness * 0.5f);
        emitMoved(std::clamp(center / inner, 0.0f, 1.0f));
    }
}

bool Splitter::ensureControls() {
    auto f = m_firstWeak.lock();
    auto s = m_secondWeak.lock();
    if (!f || f.get() != m_first) m_first = nullptr;
    if (!s || s.get() != m_second) m_second = nullptr;
    return m_first && m_second;
}

bool Splitter::computeAvailableSpan(float& origin, float& span,
                                    float& minFirst, float& minSecond) {
    if (getLinkedLayoutMode() != LinkedLayoutMode::Manual) return false;
    Control* p = getParent();
    if (!p || !m_first || !m_second) return false;
    if (m_first->getParent() != p || m_second->getParent() != p) return false;

    const SRect fr = m_first->getRect();
    const SRect sr = m_second->getRect();
    const float parentSize = m_orientation ? p->getLocalRect().width
                                           : p->getLocalRect().height;
    const float firstEdge = m_orientation ? fr.left + fr.width : fr.top + fr.height;
    const float secondEdge = m_orientation ? sr.left + sr.width : sr.top + sr.height;

    // CR20261205001：组边界 = first/second union，且不超过 parent；
    // 正常不重叠时等于 second 原右/下边界，重叠/异常时保留右侧成员。
    const float groupEdge = std::max(0.0f,
        std::min(parentSize, std::max(firstEdge, secondEdge)));
    if (groupEdge < m_thickness) return false;   // 无效退化：不 apply/不改几何

    const float maxOrigin = std::max(0.0f, groupEdge - m_thickness);
    origin = std::clamp(m_orientation ? fr.left : fr.top, 0.0f, maxOrigin);
    span = std::max(0.0f, groupEdge - origin - m_thickness);

    minFirst = std::clamp(m_minFirst, 0.0f, span);
    minSecond = std::clamp(m_minSecond, 0.0f, span - minFirst);
    return true;
}

void Splitter::normalizeOrientationUnion() {
    if (!m_first || !m_second) return;
    Control* p = getParent();
    if (!p) return;
    const SRect fr = m_first->getRect();
    const SRect sr = m_second->getRect();

    if (m_orientation) {          // 竖条：Y 为 cross-axis，X 为 axis
        const float top = std::max(0.0f, std::min(fr.top, sr.top));
        const float bottom = std::min(p->getLocalRect().height,
            std::max(fr.top + fr.height, sr.top + sr.height));
        m_rect.top = top;
        m_rect.height = std::max(0.0f, bottom - top);
        m_rect.width = m_thickness;
    } else {                      // 横条：X 为 cross-axis，Y 为 axis
        const float left = std::max(0.0f, std::min(fr.left, sr.left));
        const float right = std::min(p->getLocalRect().width,
            std::max(fr.left + fr.width, sr.left + sr.width));
        m_rect.left = left;
        m_rect.width = std::max(0.0f, right - left);
        m_rect.height = m_thickness;
    }
    m_lastRect = m_rect;
}

bool Splitter::consumePendingOrientation() {
    if (!m_orientationPending) return false;
    Control* p = getParent();
    if (!p || !m_first || !m_second) return false;
    if (getLinkedLayoutMode() != LinkedLayoutMode::Manual) {
        m_orientationPending = false;   // 布局优先：丢弃 pending
        m_orientationDirty = false;
        return false;
    }
    if (m_first->getParent() != p || m_second->getParent() != p) return false; // 保留 pending

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) {
        // 同父但 groupEdge 无效：消费 pending，待恢复后由 apply 归一
        m_orientationPending = false;
        m_orientationDirty = true;
        return true;
    }

    m_orientationPending = false;
    m_orientationDirty = false;
    normalizeOrientationUnion();
    applySplitRatio(m_splitRatio);
    return true;
}

void Splitter::recoverOrientationDirty() {
    if (!m_orientationDirty) return;
    if (getLinkedLayoutMode() != LinkedLayoutMode::Manual) {
        m_orientationDirty = false;
        return;
    }
    Control* p = getParent();
    if (!p || !m_first || !m_second) return;
    if (m_first->getParent() != p || m_second->getParent() != p) return;

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) return; // 仍无效：保持 dirty

    m_orientationDirty = false;
    normalizeOrientationUnion();
}

void Splitter::applySplitRatio(float ratio) {
    // 重入保护：引擎 reflow 写回 first/second rect 时防止递归死循环
    if (m_applyingRatio) return;
    recoverOrientationDirty();
    m_applyingRatio = true;

    float origin, span, minFirst, minSecond;
    if (!computeAvailableSpan(origin, span, minFirst, minSecond)) {
        m_applyingRatio = false;
        return;
    }

    const float r = std::clamp(ratio, 0.0f, 1.0f);
    // minFirst + minSecond <= span；上界再取 max 防御浮点舍入，保证 lo <= hi
    const float hi = std::max(minFirst, span - minSecond);
    const float firstSize = std::clamp(span * r, minFirst, hi);
    const float secondSize = span - firstSize;

    if (m_orientation) {   // 竖条：左右分栏；跨轴 top/height 以 Splitter 为准
        SRect fr = m_first->getRect(), sr = m_second->getRect();
        fr.top = sr.top = m_rect.top;
        fr.height = sr.height = m_rect.height;
        m_first->setRect({origin, fr.top, firstSize, fr.height});
        m_second->setRect({origin + firstSize + m_thickness, sr.top, secondSize, sr.height});
        m_rect.left = origin + firstSize;
    } else {               // 横条：上下分行；跨轴 left/width 以 Splitter 为准
        SRect fr = m_first->getRect(), sr = m_second->getRect();
        fr.left = sr.left = m_rect.left;
        fr.width = sr.width = m_rect.width;
        m_first->setRect({fr.left, origin, fr.width, firstSize});
        m_second->setRect({sr.left, origin + firstSize + m_thickness, sr.width, secondSize});
        m_rect.top = origin + firstSize;
    }
    m_lastRect = m_rect;
    m_applyingRatio = false;
}

void Splitter::startDrag(const SPoint& mousePos) {
    m_dragging = true;
    if (!m_dragWatcherRegistered) {
        EventQueue* eq = m_context->eventQueue;
        eq->addBeforeEventHandlingWatcher(EventType::MouseDown, getThis());
        eq->addBeforeEventHandlingWatcher(EventType::MouseMove, getThis());
        eq->addBeforeEventHandlingWatcher(EventType::MouseUp, getThis());
        m_dragWatcherRegistered = true;
    }
    ensureCursors();
    if (m_cursorResize) Cursor::setCurrentWithOwner(m_cursorResize, getThis().get());
    m_dragStartMousePos = mousePos;
    m_dragStartRatio = m_splitRatio;
    m_lastDragRatio = m_splitRatio;   // CR20261208001：本次拖拽去重基准
    m_dragStartLocalPos = m_orientation ? m_rect.left : m_rect.top;
    // 引擎模式：记录"前段/后段"拖拽起始宽——目标 = 起点宽 + 累计 delta（固定基准，
    // 防止每帧以"已含 delta 的当前宽"再叠加累计 delta 造成双重累加（超动 bug）
    m_dragStartSegW = -1.0f;   // -1 = 未初始化（updateEngineDrag 首帧填充）
}

void Splitter::updateDrag(const SPoint& mousePos) {
    if (!m_dragging) return;

    Control* p = getParent();
    if (!p) return;
    // CR20261203008：屏幕位移 ÷ 父复合 scale = 父局部逻辑位移；
    // Splitter 自身 scale 只影响绘制，不参与 delta 换算。
    float ps = m_orientation ? p->getScaleXX() : p->getScaleYY();
    if (ps <= 0.0f) ps = 1.0f;
    float delta = m_orientation
        ? (mousePos.x - m_dragStartMousePos.x) / ps
        : (mousePos.y - m_dragStartMousePos.y) / ps;

    // CR20261205001：组级布局模式
    const LinkedLayoutMode mode = getLinkedLayoutMode();
    if (mode == LinkedLayoutMode::FlowEngine) {
        updateEngineDrag(delta);
        return;
    }
    if (mode == LinkedLayoutMode::LayoutPriority) {
        return;   // 布局优先：linked 自动拉伸禁用
    }
    recoverOrientationDirty();   // 无效方向切换恢复后，下一次拖拽先归一跨轴

    const bool hasFirst = (m_first != nullptr);
    const bool hasSecond = (m_second != nullptr);

    // CR20261206001/08001：半链接不 apply/不改几何/不 moved
    if (hasFirst != hasSecond) return;

    // 手柄模式（明确双侧都无 linked，或 linked 面板未同父 attach）：
    // 仅移动自身并上报 ratio，布局由应用侧（onSplitterMoved）维护。
    // F2 跨视口用例依赖该降级路径。
    const bool siblings = hasFirst && hasSecond && p &&
        m_first->getParent() == p && m_second->getParent() == p;
    if ((!hasFirst && !hasSecond) || (hasFirst && hasSecond && !siblings)) {
        SRect pr = p->getLocalRect();
        if (m_orientation) {
            float inner = pr.width - m_thickness;
            // CR20261127006：delta 是从按下点起的累计位移，必须以拖拽起点为基准，
            // 不能叠加到当前 m_rect（否则二次累加、拖动加速）。
            m_rect.left = std::clamp(m_dragStartLocalPos + delta, 0.0f, std::max(0.0f, inner));
        } else {
            float inner = pr.height - m_thickness;
            m_rect.top = std::clamp(m_dragStartLocalPos + delta, 0.0f, std::max(0.0f, inner));
        }
        m_lastRect = SRect();
        float inner = m_orientation ? pr.width : pr.height;
        if (inner > 0.0f) {
            float center = m_orientation ? (m_rect.left + m_thickness * 0.5f)
                                         : (m_rect.top + m_thickness * 0.5f);
            emitMoved(std::clamp(center / inner, 0.0f, 1.0f));
        }
        return;
    }

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) return; // 无效 groupEdge：不改几何/不 moved
    if (span <= 0.0f) return;

    float newPos = std::clamp(m_dragStartLocalPos + delta,
                              origin + minF,
                              origin + std::max(minF, span - minS));
    float firstSize = newPos - origin;
    float secondSize = span - firstSize;

    if (m_orientation) {
        m_rect.left = newPos;
        m_first->setRect({origin, m_rect.top, firstSize, m_rect.height});
        m_second->setRect({newPos + m_thickness, m_rect.top, secondSize, m_rect.height});
    } else {
        m_rect.top = newPos;
        m_first->setRect({m_rect.left, origin, m_rect.width, firstSize});
        m_second->setRect({m_rect.left, newPos + m_thickness, m_rect.width, secondSize});
    }
    m_lastRect = SRect();

    if (span > 0.0f) {
        const float actual = m_orientation ? m_first->getRect().width
                                           : m_first->getRect().height;
        emitMoved(actual / span);
    }
}

void Splitter::endDrag(float x, float y) {
    if (!m_dragging) return;
    m_dragging = false;
    auto finishCursor = [&]() {
        const bool inside = isContainsPoint(x, y);
        m_hovered = inside;
        updateCursor(inside);
    };
    const LinkedLayoutMode mode = getLinkedLayoutMode();
    if (mode == LinkedLayoutMode::FlowEngine ||
        mode == LinkedLayoutMode::LayoutPriority) {
        finishCursor();
        return;
    }
    if (!m_first || !m_second) { finishCursor(); return; }

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) { finishCursor(); return; }

    // CR20261208001：最终 candidate 取 first/second 几何口径
    const float firstSize = m_orientation ? m_first->getRect().width
                                          : m_first->getRect().height;
    const float candidate = (span > 0.0f)
        ? std::clamp(firstSize / span, 0.0f, 1.0f)
        : m_splitRatio;
    emitMoved(candidate);   // 同值不重复；外部几何使最终值不同时补一次

    // 不在此处 removeBeforeEventHandlingWatcher：
    // endDrag() 可能从 beforeEventHandlingWatcher 内部调用，
    // 此时 EventQueue 已持有 m_mtxForBeforeEventHandlingWatcher，递归 lock → UB。
    // 不拖拽时 watcher 检查 m_dragging 直接返回 false，是安全的。
    // std::weak_ptr 在 EventQueue 内部确保 watcher 不延长控件生命周期，
    // 避免静态析构顺序问题。

    finishCursor();
}

bool Splitter::beforeEventHandlingWatcher(shared_ptr<Event> event) {
    if (!m_dragging) return false;
    if (event->m_type == EventType::MouseMove) {
        ensureCursors();
        if (m_cursorResize) Cursor::setCurrentWithOwner(m_cursorResize, getThis().get());
        updateDrag({event->mousePos.x, event->mousePos.y});
        return true;
    }
    if (event->m_type == EventType::MouseUp) {
        endDrag(event->mouseButton.x, event->mouseButton.y);
        return true;
    }
    if (event->m_type == EventType::MouseDown) {
        endDrag(event->mouseButton.x, event->mouseButton.y);
        return true;
    }
    return false;
}

void Splitter::handleKeyEvent(shared_ptr<Event> event) {
    if (getLinkedLayoutMode() != LinkedLayoutMode::Manual) return;
    if (!m_first || !m_second) return;
    float step = ConstDef::SPLITTER_KEY_STEP;
    if (isModSet(event->keyEvent.mod, KeyMod::Shift)) step = ConstDef::SPLITTER_KEY_FINE_STEP;

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS) || span <= 0.0f) return;
    float ratioStep = step / span;

    switch (event->keyEvent.keycode) {
        case KeyCode::Left:  if (m_orientation) setSplitRatio(m_splitRatio - ratioStep); break;
        case KeyCode::Right: if (m_orientation) setSplitRatio(m_splitRatio + ratioStep); break;
        case KeyCode::Up:    if (!m_orientation) setSplitRatio(m_splitRatio - ratioStep); break;
        case KeyCode::Down:  if (!m_orientation) setSplitRatio(m_splitRatio + ratioStep); break;
        case KeyCode::Home:  setSplitRatio(0.5f); break;
        default: break;
    }
}

void Splitter::handleDoubleClick() {
    uint64_t now = Platform::GetTicks();
    if (m_lastClickTime > 0 && now - m_lastClickTime < ConstDef::SPLITTER_DOUBLE_CLICK_MS) {
        setSplitRatio(0.5f);
        m_lastClickTime = 0;
    } else {
        m_lastClickTime = now;
    }
}

void Splitter::ensureCursors() {
    if (!m_cursorResize)
        m_cursorResize = Cursor::createSystem(
            m_orientation ? SystemCursorType::EW_Resize : SystemCursorType::NS_Resize);
}

void Splitter::cleanupCursors() {
    delete m_cursorResize; m_cursorResize = nullptr;
    m_cursorDefault = nullptr;  // Cursor::getDefault() returns a static/backend-owned cursor, do not delete
}

void Splitter::updateCursor(bool inside) {
    if (inside) { ensureCursors(); if (m_cursorResize) Cursor::setCurrentWithOwner(m_cursorResize, getThis().get()); }
    else { Cursor::restoreDefault(getThis().get()); }   // owner 仲裁：不覆盖其它控件光标
}

// ── Property system overrides ──

int Splitter::setColorProperty(const char* prop, SColor color) {
    if (strcmp(prop, PropertyNames::kLine) == 0)      { m_colorNormal = color; m_lineNormalSet = true; return 1; }
    if (strcmp(prop, PropertyNames::kLineHover) == 0)  { m_colorHover  = color; m_lineHoverSet  = true; return 1; }
    if (strcmp(prop, PropertyNames::kLineDrag) == 0)   { m_colorDrag   = color; return 1; }
    // P0-42：通用组（colors.background 三态）驱动把手线色；Set 顺序无关（line* 专用键优先）
    if (strcmp(prop, PropertyNames::kBackground) == 0)    { if (!m_lineNormalSet) m_colorNormal = color; return 1; }
    if (strcmp(prop, PropertyNames::kStateHover) == 0)    { if (!m_lineHoverSet)  m_colorHover  = color; return 1; }
    if (strcmp(prop, PropertyNames::kStateDisabled) == 0) { m_colorDisabled = color; return 1; }
    return ControlImpl::setColorProperty(prop, color);
}

// P0-42：colors.background 对象路径（normal/hover/disabled 三态）→ 把手线色
void Splitter::setBackgroundStateColor(StateColor stateColor) {
    if (!m_lineNormalSet) m_colorNormal = stateColor.getNormal();
    if (!m_lineHoverSet)  m_colorHover  = stateColor.getHover();
    m_colorDisabled = stateColor.getDisabled();
}
StateColor Splitter::getBackgroundStateColor(void) {
    // 读回 = 有效线色（pressed 取 hover 语义）
    return StateColor(m_colorNormal, m_colorHover, m_colorHover, m_colorDisabled);
}

int Splitter::setFloatProperty(const char* prop, float value) {
    if (strcmp(prop, PropertyNames::kRatio) == 0)     { setSplitRatio(value); return 1; }
    if (strcmp(prop, PropertyNames::kThickness) == 0) { setThickness(value);  return 1; }
    if (strcmp(prop, PropertyNames::kEdgeMargin) == 0){ m_minFirst = value; m_minSecond = value; return 1; }
    if (strcmp(prop, PropertyNames::kFirstMin) == 0)  { m_minFirst = value; return 1; }
    if (strcmp(prop, PropertyNames::kSecondMin) == 0) { m_minSecond = value; return 1; }
    return ControlImpl::setFloatProperty(prop, value);
}

int Splitter::getColorProperty(const char* prop, SColor& out) {
    if (strcmp(prop, PropertyNames::kLine) == 0)      { out = m_colorNormal; return 1; }
    if (strcmp(prop, PropertyNames::kLineHover) == 0)  { out = m_colorHover;  return 1; }
    if (strcmp(prop, PropertyNames::kLineDrag) == 0)   { out = m_colorDrag;   return 1; }
    return ControlImpl::getColorProperty(prop, out);
}

int Splitter::getFloatProperty(const char* prop, float& out) {
    if (strcmp(prop, PropertyNames::kValue) == 0)    { out = m_splitRatio; return 1; }
    if (strcmp(prop, PropertyNames::kRatio) == 0)    { out = m_splitRatio; return 1; }
    if (strcmp(prop, PropertyNames::kRangeMin) == 0) { out = m_minFirst;   return 1; }
    if (strcmp(prop, PropertyNames::kRangeMax) == 0) { out = m_minSecond;  return 1; }
    if (strcmp(prop, PropertyNames::kFirstMin) == 0) { out = m_minFirst;   return 1; }
    if (strcmp(prop, PropertyNames::kSecondMin) == 0){ out = m_minSecond;  return 1; }
    if (strcmp(prop, PropertyNames::kThickness) == 0){ out = m_thickness;  return 1; }
    if (strcmp(prop, PropertyNames::kEdgeMargin) == 0){ out = m_minFirst;  return 1; }
    return ControlImpl::getFloatProperty(prop, out);
}

int Splitter::setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) {
    if (strcmp(event, PropertyNames::kEventMoved) == 0 ||
        strcmp(event, PropertyNames::kEventPositionChanged) == 0) {
        return ControlImpl::setCallbackProperty(PropertyNames::kEventMoved, cb, userData);
    }
    return ControlImpl::setCallbackProperty(event, cb, userData);
}

int Splitter::setEnumProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kLinkedLayoutMode) == 0)
        return 0;   // CR20261205001：只读
    if (strcmp(prop, PropertyNames::kOrientation) == 0) {   // CR20261203008
        if (!value) return 0;
        if (strcmp(value, PropertyNames::kOrientVertical) == 0)   { setOrientation(true);  return 1; }
        if (strcmp(value, PropertyNames::kOrientHorizontal) == 0) { setOrientation(false); return 1; }
        return 0;
    }
    return ControlImpl::setEnumProperty(prop, value);
}
int Splitter::getEnumProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kLinkedLayoutMode) == 0) {   // CR20261205001
        switch (getLinkedLayoutMode()) {
            case LinkedLayoutMode::Manual:       out = PropertyNames::kLinkedLayoutManual; break;
            case LinkedLayoutMode::FlowEngine:   out = PropertyNames::kLinkedLayoutFlow; break;
            default:                              out = PropertyNames::kLinkedLayoutPriority; break;
        }
        return 1;
    }
    if (strcmp(prop, PropertyNames::kOrientation) == 0) {
        out = m_orientation ? PropertyNames::kOrientVertical : PropertyNames::kOrientHorizontal;
        return 1;
    }
    return ControlImpl::getEnumProperty(prop, out);
}

int Splitter::setBoolProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kHorizontal) == 0) { setOrientation(value != 0); return 1; }
    return ControlImpl::setBoolProperty(prop, value);
}
int Splitter::getBoolProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kHorizontal) == 0) { out = m_orientation ? 1 : 0; return 1; }
    return ControlImpl::getBoolProperty(prop, out);
}

int Splitter::setPtrProperty(const char* prop, void* value) {
    if (strcmp(prop, PropertyNames::kFirstLinked) == 0) {
        if (!value) {   // CR20261203007：null 明确清空
            m_firstWeak.reset(); m_first = nullptr; return 1;
        }
        auto* impl = dynamic_cast<ControlImpl*>(static_cast<Control*>(value));
        if (!impl) return 0;
        setFirstControl(impl->shared_from_this());
        return 1;
    }
    if (strcmp(prop, PropertyNames::kSecondLinked) == 0) {
        if (!value) {
            m_secondWeak.reset(); m_second = nullptr; return 1;
        }
        auto* impl = dynamic_cast<ControlImpl*>(static_cast<Control*>(value));
        if (!impl) return 0;
        setSecondControl(impl->shared_from_this());
        return 1;
    }
    return ControlImpl::setPtrProperty(prop, value);
}

int Splitter::getPtrProperty(const char* prop, void*& out) {
    if (strcmp(prop, PropertyNames::kFirstLinked) == 0) {
        out = static_cast<void*>(m_first);
        return m_first ? 1 : 0;
    }
    if (strcmp(prop, PropertyNames::kSecondLinked) == 0) {
        out = static_cast<void*>(m_second);
        return m_second ? 1 : 0;
    }
    return ControlImpl::getPtrProperty(prop, out);
}

// ── Builder ──

SplitterBuilder::SplitterBuilder(Control* parent, const SRect& rect, float xScale, float yScale)
    : m_splitter(make_shared<Splitter>(parent, rect, xScale, yScale)) {}

SplitterBuilder& SplitterBuilder::setOrientation(bool h) { m_splitter->m_orientation = h; return *this; }
SplitterBuilder& SplitterBuilder::setLinkedControls(shared_ptr<Control> f, shared_ptr<Control> s) { m_splitter->setLinkedControls(f, s); return *this; }
SplitterBuilder& SplitterBuilder::setMinSize(float a, float b) { m_splitter->m_minFirst = a; m_splitter->m_minSecond = b; return *this; }
SplitterBuilder& SplitterBuilder::setThickness(float px) { m_splitter->setThickness(px); return *this; }
SplitterBuilder& SplitterBuilder::setSplitRatio(float r) { m_splitter->m_splitRatio = r; return *this; }
SplitterBuilder& SplitterBuilder::setColor(SColor n, SColor h, SColor d) { m_splitter->m_colorNormal = n; m_splitter->m_colorHover = h; m_splitter->m_colorDrag = d; return *this; }
SplitterBuilder& SplitterBuilder::setOnSplitterMoved(Splitter::OnSplitterMovedHandler cb) { m_splitter->m_onSplitterMoved = cb; return *this; }
SplitterBuilder& SplitterBuilder::setBackgroundStateColor(StateColor sc) { m_splitter->setBackgroundStateColor(sc); return *this; }
SplitterBuilder& SplitterBuilder::setBorderStateColor(StateColor sc) { m_splitter->setBorderStateColor(sc); return *this; }
SplitterBuilder& SplitterBuilder::setId(int id) { m_splitter->setId(id); return *this; }

shared_ptr<Splitter> SplitterBuilder::build() { m_splitter->create(); return m_splitter; }
