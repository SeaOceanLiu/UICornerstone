#include "HandleControl.h"
#include "Cursor.h"
#include "PropertyNames.h"
#include "PlatformUtils.h"
#include <algorithm>

HandleControl::HandleControl()
    : ControlImpl(nullptr)
{
    m_ctlType = ControlType::HandleControl;
    m_visible = true;
}

HandleControl::~HandleControl() {
    Cursor::restoreDefault(static_cast<Control*>(this));
    m_target = nullptr;
    m_targetWeak.reset();
    m_targetShared.reset();
    m_resizing = false;
    m_dragging = false;
    m_activeHandle = HandleType::None;
    setAlwaysOnTop(false);
    // 不调用 detach()：析构时 shared_from_this() 无效，
    // 父容器的 m_children 析构或显式 removeControl 会自动清理 vector
    cleanupCursors();
}

void HandleControl::setTarget(shared_ptr<Control> target)
{
    if (m_target) detach();
    m_target = target.get();
    m_targetWeak = target;
    m_targetShared.reset();
    m_resizing = false;
    m_dragging = false;
    m_activeHandle = HandleType::None;

    Control* parent = target->getParent();
    if (parent) {
        m_attachParentRaw = parent;
        try { m_attachParent = parent->getThis(); } catch (...) { m_attachParent.reset(); }
        parent->addControl(shared_from_this());
        setAlwaysOnTop(true);
        setVisible(true);
    }
}

int HandleControl::setColorProperty(const char* prop, SColor color) {
    int ok = ControlImpl::setColorProperty(prop, color);
    int si = -1, fi = -1;
    bool shadowKey = strcmp(prop, PropertyNames::kBoxShadowColor) == 0 ||
                     (ControlImpl::parseBoxShadowStateKey(prop, si, fi) && fi == 0);
    if (ok && shadowKey) {
        static bool logged = false;
        if (!logged) { Platform::Log("HandleControl: box-shadow is not supported in V1 (value stored, not drawn)"); logged = true; }
    }
    return ok;
}
int HandleControl::setFloatProperty(const char* prop, float value) {
    int ok = ControlImpl::setFloatProperty(prop, value);
    int si = -1, fi = -1;
    bool shadowKey = strcmp(prop, PropertyNames::kBoxShadowOffsetX) == 0 ||
                     strcmp(prop, PropertyNames::kBoxShadowOffsetY) == 0 ||
                     strcmp(prop, PropertyNames::kBoxShadowRadius) == 0 ||
                     strcmp(prop, PropertyNames::kBoxShadowSpread) == 0 ||
                     (ControlImpl::parseBoxShadowStateKey(prop, si, fi) && fi >= 1);
    if (ok && shadowKey) {
        static bool logged = false;
        if (!logged) { Platform::Log("HandleControl: box-shadow is not supported in V1 (value stored, not drawn)"); logged = true; }
    }
    return ok;
}

void HandleControl::setTarget(Control* target)
{    if (!target) { detach(); return; }
    if (m_target == target) return;   // 幂等：重复附加同一目标快速返回
    if (m_target) detach();
    m_target = target;
    m_targetWeak.reset();
    // no-op deleter：仅作为目标存活标记（真实生命周期由 BENCH/调用方管理）
    m_targetShared = std::shared_ptr<Control>(target, [](Control*) {});
    m_resizing = false;
    m_dragging = false;
    m_activeHandle = HandleType::None;

    Control* parent = target->getParent();
    if (parent) {
        m_attachParentRaw = parent;
        try { m_attachParent = parent->getThis(); } catch (...) { m_attachParent.reset(); }
        parent->addControl(shared_from_this());
        setAlwaysOnTop(true);
        setVisible(true);
    }
}

void HandleControl::detach()
{
    m_target = nullptr;
    m_targetWeak.reset();
    m_targetShared.reset();
    m_resizing = false;
    m_dragging = false;
    m_activeHandle = HandleType::None;
    setAlwaysOnTop(false);
    Cursor::restoreDefault(getThis().get());

    // 目标父容器可能已随 tab 页/容器销毁；弱引用失效时禁止访问悬垂 getParent()。
    if (auto parent = m_attachParent.lock()) {
        parent->removeControl(shared_from_this());
    } else if (m_attachParentRaw && ControlImpl::isLive(m_attachParentRaw)) {
        m_attachParentRaw->removeControl(shared_from_this());
    } else {
        // 父容器已随目标/tab 页销毁；仅断开裸指针，禁止再访问悬垂 parent。
        m_parent = nullptr;
    }
    m_attachParent.reset();
    m_attachParentRaw = nullptr;
}

void HandleControl::ensureCursors()
{
    if (!m_cursorDefault) m_cursorDefault = Cursor::createSystem(SystemCursorType::Default);
    if (!m_cursorMove)    m_cursorMove    = Cursor::createSystem(SystemCursorType::Move);
    if (!m_cursorWE)      m_cursorWE      = Cursor::createSystem(SystemCursorType::EW_Resize);
    if (!m_cursorNS)      m_cursorNS      = Cursor::createSystem(SystemCursorType::NS_Resize);
    if (!m_cursorNWSE)    m_cursorNWSE    = Cursor::createSystem(SystemCursorType::NWSE_Resize);
    if (!m_cursorNESW)    m_cursorNESW    = Cursor::createSystem(SystemCursorType::NESW_Resize);
}

void HandleControl::cleanupCursors()
{
    delete m_cursorDefault; m_cursorDefault = nullptr;
    delete m_cursorMove;    m_cursorMove    = nullptr;
    delete m_cursorWE;      m_cursorWE      = nullptr;
    delete m_cursorNS;      m_cursorNS      = nullptr;
    delete m_cursorNWSE;    m_cursorNWSE    = nullptr;
    delete m_cursorNESW;    m_cursorNESW    = nullptr;
}

// ── 坐标转换 ──

SRect HandleControl::targetToScreen()
{
    if (!m_target) return SRect();
    return m_target->getDrawRect();
}

SPoint HandleControl::screenToTargetLocal(float sx, float sy)
{
    if (!m_target || !m_target->getParent())
        return SPoint(sx, sy);

    Control* parent = m_target->getParent();
    SRect parentDraw = parent->getDrawRect();
    float scaleX = parent->getScaleXX();
    float scaleY = parent->getScaleYY();

    return SPoint(
        (sx - parentDraw.left) / scaleX,
        (sy - parentDraw.top)  / scaleY
    );
}

// ── 手柄区域管理 ──

void HandleControl::updateHandleAreas(const SRect& targetScreen)
{
    m_handleAreaCount = 0;
    float h = m_handleSize / 2.0f;
    float l = targetScreen.left, t = targetScreen.top;
    float r = targetScreen.left + targetScreen.width;
    float b = targetScreen.top  + targetScreen.height;
    float cx = l + targetScreen.width  / 2;
    float cy = t + targetScreen.height / 2;

    auto addHandle = [&](HandleType type, float x, float y) {
        m_handleAreas[m_handleAreaCount].rect =
            SRect(x - h, y - h, m_handleSize, m_handleSize);
        m_handleAreas[m_handleAreaCount].type = type;
        m_handleAreaCount++;
    };

    if (m_showCornerHandles) {
        addHandle(HandleType::NW, l,  t);
        addHandle(HandleType::NE, r,  t);
        addHandle(HandleType::SE, r,  b);
        addHandle(HandleType::SW, l,  b);
    }
    if (m_showEdgeHandles) {
        addHandle(HandleType::N,  cx, t);
        addHandle(HandleType::E,  r,  cy);
        addHandle(HandleType::S,  cx, b);
        addHandle(HandleType::W,  l,  cy);
    }
    if (m_showMoveHandle)
        addHandle(HandleType::Move, cx, cy);
}

HandleControl::HandleType HandleControl::hitTestHandle(float mx, float my)
{
    for (int i = 0; i < m_handleAreaCount; i++) {
        if (m_handleAreas[i].rect.contains(mx, my))
            return m_handleAreas[i].type;
    }
    return HandleType::None;
}

// ── 缩放操作 ──

void HandleControl::startResize(HandleType type, const SPoint& mousePos)
{
    m_resizing = true;
    m_activeHandle = type;
    m_startTargetRect = m_target->getRect();
    m_startScreenRect = m_target->getDrawRect();
    m_startMousePos = mousePos;
}

void HandleControl::updateResize(const SPoint& mousePos)
{
    float dx = mousePos.x - m_startMousePos.x;
    float dy = mousePos.y - m_startMousePos.y;

    SRect newScreen = m_startScreenRect;

    switch (m_activeHandle) {
    case HandleType::SE:
        newScreen.width  += dx;
        newScreen.height += dy;
        break;
    case HandleType::NW:
        newScreen.left   += dx;
        newScreen.top    += dy;
        newScreen.width  -= dx;
        newScreen.height -= dy;
        break;
    case HandleType::NE:
        newScreen.top    += dy;
        newScreen.width  += dx;
        newScreen.height -= dy;
        break;
    case HandleType::SW:
        newScreen.left   += dx;
        newScreen.width  -= dx;
        newScreen.height += dy;
        break;
    case HandleType::N:
        newScreen.top    += dy;
        newScreen.height -= dy;
        break;
    case HandleType::S:
        newScreen.height += dy;
        break;
    case HandleType::E:
        newScreen.width  += dx;
        break;
    case HandleType::W:
        newScreen.left   += dx;
        newScreen.width  -= dx;
        break;
    default:
        return;
    }

    // 最小尺寸约束
    if (newScreen.width < m_minWidth) {
        if (m_activeHandle == HandleType::NW || m_activeHandle == HandleType::W || m_activeHandle == HandleType::SW)
            newScreen.left = m_startScreenRect.right() - m_minWidth;
        newScreen.width = m_minWidth;
    }
    if (newScreen.height < m_minHeight) {
        if (m_activeHandle == HandleType::NW || m_activeHandle == HandleType::N || m_activeHandle == HandleType::NE)
            newScreen.top = m_startScreenRect.bottom() - m_minHeight;
        newScreen.height = m_minHeight;
    }

    // 屏幕坐标 → 局部坐标（CR20261216001：组件根目标用 getRectScale 排除 R/D 派生，
    // 得到外部 R 尺寸；普通控件等价原 getScaleXX/YY）
    Control* parent = m_target->getParent();
    SRect parentDraw = parent->getDrawRect();
    float scaleX = parent->getScaleXX();
    float scaleY = parent->getScaleYY();
    float targetScaleX = m_target->getRectScaleXX();
    float targetScaleY = m_target->getRectScaleYY();

    float localLeft   = (newScreen.left - parentDraw.left) / scaleX;
    float localTop    = (newScreen.top  - parentDraw.top)  / scaleY;
    float localWidth  = newScreen.width  / targetScaleX;
    float localHeight = newScreen.height / targetScaleY;

    SRect newLocal(localLeft, localTop, localWidth, localHeight);
    if (m_rectFilter) {
        float io[4] = {newLocal.left, newLocal.top, newLocal.width, newLocal.height};
        int r = m_rectFilter(static_cast<void*>(m_target), &io[0], &io[1], &io[2], &io[3], m_rectFilterUser);
        if (r == 1) newLocal = SRect(io[0], io[1], io[2], io[3]);
    }
    m_target->setRect(newLocal);
}

void HandleControl::endResize()
{
    m_resizing = false;
    m_activeHandle = HandleType::None;
    setResizeCursor(HandleType::None);
}

// ── 移动操作 ──

void HandleControl::startDrag(const SPoint& mousePos)
{
    m_dragging = true;
    m_activeHandle = HandleType::Move;
    m_startTargetRect = m_target->getRect();
    m_startScreenRect = m_target->getDrawRect();
    m_startMousePos = mousePos;
}

void HandleControl::updateDrag(const SPoint& mousePos)
{
    float dx = mousePos.x - m_startMousePos.x;
    float dy = mousePos.y - m_startMousePos.y;

    Control* parent = m_target->getParent();
    SRect parentDraw = parent->getDrawRect();
    float scaleX = parent->getScaleXX();
    float scaleY = parent->getScaleYY();

    float newLeft = (m_startScreenRect.left + dx - parentDraw.left) / scaleX;
    float newTop  = (m_startScreenRect.top  + dy - parentDraw.top)  / scaleY;

    SRect newRect(newLeft, newTop, m_startTargetRect.width, m_startTargetRect.height);
    if (m_rectFilter) {
        float io[4] = {newRect.left, newRect.top, newRect.width, newRect.height};
        if (m_rectFilter(static_cast<void*>(m_target), &io[0], &io[1], &io[2], &io[3], m_rectFilterUser) == 1) {
            newRect = SRect(io[0], io[1], io[2], io[3]);
        }
    }
    m_target->setRect(newRect);
}

void HandleControl::endDrag()
{
    m_dragging = false;
    m_activeHandle = HandleType::None;
    setResizeCursor(HandleType::None);
}

// ── 光标反馈 ──

void HandleControl::setResizeCursor(HandleType type)
{
    ensureCursors();
    Cursor* c = nullptr;
    switch (type) {
    case HandleType::Move: c = m_cursorMove; break;
    case HandleType::NW:
    case HandleType::SE:   c = m_cursorNWSE; break;
    case HandleType::NE:
    case HandleType::SW:   c = m_cursorNESW; break;
    case HandleType::N:
    case HandleType::S:    c = m_cursorNS; break;
    case HandleType::E:
    case HandleType::W:    c = m_cursorWE; break;
    default:               c = m_cursorDefault; break;
    }
    // Delegate to backend — each backend's setCurrent updates its internal
    // cursor state, ensuring the wndproc (SDL3 DefWindowProc / SFML wndproc
    // / GLFW wndproc) restores the correct cursor on WM_SETCURSOR.
    if (c) {
        if (c == m_cursorDefault) Cursor::restoreDefault(getThis().get());
        else Cursor::setCurrentWithOwner(c, getThis().get());
    }
}

// ── 事件处理 ──

bool HandleControl::handleEvent(shared_ptr<Event> event)
{
    if (!m_enable || !m_visible) return false;   // enable/visible 守卫
    // 目标已过期（C++ 路径 weak 检测；C ABI 路径 weak 为空但 m_targetShared 非空，不误判）
    if (m_targetWeak.expired() && !m_targetShared) {
        m_target = nullptr;
        m_targetWeak.reset();
        setVisible(false);
        return false;
    }
    if (!m_target) return false;

    // 处理拖拽中的鼠标事件
    if (m_resizing) {
        if (event->m_type == EventType::MouseMove) {
            setResizeCursor(m_activeHandle);
            updateResize(SPoint(event->mousePos.x, event->mousePos.y));
            return true;
        }
        if (event->m_type == EventType::MouseUp) {
            endResize();
            // Mouse may still be on a handle after release — keep handle cursor
            SRect targetScreen = m_target->getDrawRect();
            updateHandleAreas(targetScreen);
            HandleType ht = hitTestHandle(event->mouseButton.x, event->mouseButton.y);
            setResizeCursor(ht);
            return true;
        }
        return false;
    }

    if (m_dragging) {
        if (event->m_type == EventType::MouseMove) {
            setResizeCursor(HandleType::Move);
            updateDrag(SPoint(event->mousePos.x, event->mousePos.y));
            return true;
        }
        if (event->m_type == EventType::MouseUp) {
            endDrag();
            // Mouse may still be on a handle after release — keep handle cursor
            SRect targetScreen = m_target->getDrawRect();
            updateHandleAreas(targetScreen);
            HandleType ht = hitTestHandle(event->mouseButton.x, event->mouseButton.y);
            setResizeCursor(ht);
            return true;
        }
        return false;
    }

    // 非拖拽状态：仅处理命中手柄的事件
    if (event->m_type == EventType::MouseDown && event->mouseButton.button == MouseButton::Left) {
        SPoint mp(event->mouseButton.x, event->mouseButton.y);
        HandleType ht = hitTestHandle(mp.x, mp.y);
        if (ht != HandleType::None) {
            if (ht == HandleType::Move)
                startDrag(mp);
            else
                startResize(ht, mp);
            setResizeCursor(ht);
            return true;
        }
        return false;
    }

    // 悬停时光标反馈（在 handleEvent 中实时更新手柄区域，不依赖 draw 顺序）
    if (event->m_type == EventType::MouseMove) {
        SRect targetScreen = m_target->getDrawRect();
        updateHandleAreas(targetScreen);
        HandleType ht = hitTestHandle(event->mousePos.x, event->mousePos.y);
        setResizeCursor(ht);
        // 命中手柄时 return true 阻止事件继续传播，
        // 避免后续兄弟控件（EditBox 等）的 MouseMove 覆盖光标
        if (ht != HandleType::None) return true;
    }

    return false;
}

// ── 绘制 ──

void HandleControl::draw()
{
    if (!m_visible) return;   // 可见性守卫
    if (m_targetWeak.expired() && !m_targetShared) {
        m_target = nullptr;
        m_targetWeak.reset();
        setVisible(false);
        return;
    }
    if (!m_target || !m_target->getVisible()) {
        return;
    }

    // 获取目标控件屏幕坐标（视觉 R×t）；自身占位由目标视觉矩形逆映射到父局部坐标，
    // CR20261216001 P1-2：t != 1 时也覆盖视觉 R×t + 手柄区。
    SRect targetScreen = m_target->getDrawRect();
    float halfHandle = m_handleSize / 2.0f;
    Control* parent = m_target->getParent();
    SRect parentDraw = parent ? parent->getDrawRect() : SRect(0, 0, 0, 0);
    float psx = parent ? parent->getScaleXX() : 1.0f;
    float psy = parent ? parent->getScaleYY() : 1.0f;
    if (psx == 0.0f) psx = 1.0f;
    if (psy == 0.0f) psy = 1.0f;
    const float selfLeft = (targetScreen.left - halfHandle - parentDraw.left) / psx;
    const float selfTop  = (targetScreen.top  - halfHandle - parentDraw.top)  / psy;
    const float selfW    = (targetScreen.width  + m_handleSize) / psx;
    const float selfH    = (targetScreen.height + m_handleSize) / psy;
    setRect(SRect(selfLeft, selfTop, selfW, selfH));
    updateHandleAreas(targetScreen);

    GraphTool::DrawingContext ctx(getRenderDevice());

    // 虚线选择框
    if (m_showSelectionBox)
        drawSelectionBox(targetScreen);

    // 手柄方块（8 个边角/边中点 — 排除 Move，由 drawMoveHandle 单独绘制）
    for (int i = 0; i < m_handleAreaCount; i++) {
        if (m_handleAreas[i].type == HandleType::Move) continue;
        bool active = (m_resizing && m_handleAreas[i].type == m_activeHandle);
        drawHandle(m_handleAreas[i].rect, m_handleAreas[i].type, active);
    }

    // 中心十字移动指示器（绘制在移动手柄方块之上）
    if (m_showMoveHandle)
        drawMoveHandle(targetScreen);
}

// ── 绘制辅助方法 ──

void HandleControl::drawSelectionBox(const SRect& targetScreen)
{
    GraphTool::DrawingContext ctx(getRenderDevice());
    ctx.setPen(GraphTool::SPen(m_selectionColor, 1.5f, GraphTool::PenStyle::Dash));

    float l = targetScreen.left, t = targetScreen.top;
    float r = targetScreen.left + targetScreen.width;
    float b = targetScreen.top  + targetScreen.height;

    ctx.drawLine(l, t, r, t);
    ctx.drawLine(r, t, r, b);
    ctx.drawLine(r, b, l, b);
    ctx.drawLine(l, b, l, t);
}

void HandleControl::drawHandle(const SRect& rect, HandleType type, bool active)
{
    (void)type;
    GraphTool::DrawingContext ctx(getRenderDevice());

    SColor fill = active ? m_activeFill : m_handleFill;

    ctx.setPen(GraphTool::SPen(fill, 0));
    ctx.setBrush(GraphTool::SBrush(fill));
    ctx.drawRect(rect, true);

    ctx.setPen(GraphTool::SPen(m_handleBorder, 1.0f));
    ctx.setBrush(GraphTool::SBrush::NoBrush());
    ctx.drawRect(rect, false);
}

void HandleControl::drawMoveHandle(const SRect& targetScreen)
{
    float cx = targetScreen.left + targetScreen.width  / 2;
    float cy = targetScreen.top  + targetScreen.height / 2;
    float s = m_handleSize;

    GraphTool::DrawingContext ctx(getRenderDevice());

    // 白底蓝边十字：蓝线比白线两端各多 1px，完全包裹白色
    ctx.setPen(GraphTool::SPen(m_handleBorder, 5.0f));
    ctx.drawLine(cx,     cy - s - 1, cx,     cy + s + 1);
    ctx.drawLine(cx - s - 1, cy,     cx + s + 1, cy);

    ctx.setPen(GraphTool::SPen(m_handleFill, 3.0f));
    ctx.drawLine(cx,     cy - s, cx,     cy + s);
    ctx.drawLine(cx - s, cy,     cx + s, cy);
}

// ── HandleControlBuilder ──

HandleControlBuilder::HandleControlBuilder()
    : m_handle(make_shared<HandleControl>())
{
    m_handle->create();
}

HandleControlBuilder& HandleControlBuilder::setTarget(shared_ptr<Control> target) {
    m_handle->setTarget(target);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setHandleSize(float size) {
    m_handle->setHandleSize(size);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setMinSize(float w, float h) {
    m_handle->setMinSize(w, h);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setHandleColor(SColor fill, SColor border) {
    m_handle->setHandleColor(fill, border);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setActiveColor(SColor color) {
    m_handle->setActiveColor(color);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setSelectionColor(SColor color) {
    m_handle->setSelectionColor(color);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setCornerHandlesVisible(bool show) {
    m_handle->setCornerHandlesVisible(show);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setEdgeHandlesVisible(bool show) {
    m_handle->setEdgeHandlesVisible(show);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setMoveHandleVisible(bool show) {
    m_handle->setMoveHandleVisible(show);
    return *this;
}

HandleControlBuilder& HandleControlBuilder::setSelectionBoxVisible(bool show) {
    m_handle->setSelectionBoxVisible(show);
    return *this;
}

shared_ptr<HandleControl> HandleControlBuilder::build() {
    return m_handle;
}
