# Splitter 分割条控件设计文档

## 1. 概述

Splitter（分割条）是一种允许用户通过**拖拽分割条**来调整两侧 sibling 控件尺寸的 UI 控件，类似于 WinForms 的 `SplitContainer`。支持水平/垂直方向、最小尺寸限制、视觉反馈、键盘调整、双击恢复等功能。

### 1.1 视觉结构

#### 1.1.1 水平分割（纵向分栏）

<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 360 160" width="360" height="160">
  <defs>
    <linearGradient id="bg1" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stop-color="#2D2D2D"/><stop offset="100%" stop-color="#222"/></linearGradient>
  </defs>
  <!-- 父容器 -->
  <rect x="0" y="0" width="360" height="140" rx="4" fill="#1A1A1A" stroke="#555" stroke-width="1"/>
  <text x="10" y="16" font-family="Arial,sans-serif" font-size="9" fill="#888">Parent Panel</text>
  <!-- Left Panel -->
  <rect x="6" y="24" width="120" height="110" rx="3" fill="url(#bg1)" stroke="#555" stroke-width="0.8"/>
  <text x="50" y="80" font-family="Arial,sans-serif" font-size="10" fill="#888" text-anchor="middle">Left Panel</text>
  <text x="50" y="94" font-family="Consolas,monospace" font-size="9" fill="#666" text-anchor="middle">(160px)</text>
  <!-- Splitter bar -->
  <rect x="130" y="24" width="6" height="110" rx="1" fill="#808080"/>
  <line x1="131" y1="60" x2="135" y2="60" stroke="#999" stroke-width="0.8"/>
  <line x1="131" y1="65" x2="135" y2="65" stroke="#999" stroke-width="0.8"/>
  <line x1="131" y1="70" x2="135" y2="70" stroke="#999" stroke-width="0.8"/>
  <!-- Right Panel -->
  <rect x="140" y="24" width="214" height="110" rx="3" fill="url(#bg1)" stroke="#555" stroke-width="0.8"/>
  <text x="230" y="80" font-family="Arial,sans-serif" font-size="10" fill="#888" text-anchor="middle">Right Panel</text>
  <text x="230" y="94" font-family="Consolas,monospace" font-size="9" fill="#666" text-anchor="middle">(360px)</text>
  <!-- 标注 -->
  <line x1="133" y1="140" x2="133" y2="150" stroke="#888" stroke-width="0.5" stroke-dasharray="2,2"/>
  <text x="133" y="158" font-family="Arial,sans-serif" font-size="9" fill="#888" text-anchor="middle">Splitter (6px)</text>
</svg>

#### 1.1.2 垂直分割（横向分行）

<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 260 200" width="260" height="200">
  <defs>
    <linearGradient id="bg2" x1="0" y1="0" x2="0" y2="1"><stop offset="0%" stop-color="#2D2D2D"/><stop offset="100%" stop-color="#222"/></linearGradient>
  </defs>
  <!-- 父容器 -->
  <rect x="0" y="0" width="260" height="190" rx="4" fill="#1A1A1A" stroke="#555" stroke-width="1"/>
  <text x="10" y="16" font-family="Arial,sans-serif" font-size="9" fill="#888">Parent Panel</text>
  <!-- Top Panel -->
  <rect x="6" y="24" width="248" height="80" rx="3" fill="url(#bg2)" stroke="#555" stroke-width="0.8"/>
  <text x="130" y="65" font-family="Arial,sans-serif" font-size="10" fill="#888" text-anchor="middle">Top Panel</text>
  <!-- Splitter bar (horizontal) -->
  <rect x="6" y="108" width="248" height="6" rx="1" fill="#808080"/>
  <line x1="60" y1="109" x2="60" y2="113" stroke="#999" stroke-width="0.8"/>
  <line x1="130" y1="109" x2="130" y2="113" stroke="#999" stroke-width="0.8"/>
  <line x1="200" y1="109" x2="200" y2="113" stroke="#999" stroke-width="0.8"/>
  <!-- Bottom Panel -->
  <rect x="6" y="118" width="248" height="66" rx="3" fill="url(#bg2)" stroke="#555" stroke-width="0.8"/>
  <text x="130" y="152" font-family="Arial,sans-serif" font-size="10" fill="#888" text-anchor="middle">Bottom Panel</text>
  <!-- 标注 -->
  <line x1="130" y1="176" x2="130" y2="184" stroke="#888" stroke-width="0.5" stroke-dasharray="2,2"/>
  <text x="130" y="196" font-family="Arial,sans-serif" font-size="9" fill="#888" text-anchor="middle">Splitter (6px)</text>
</svg>

#### 1.1.3 状态变化

<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 540 140" width="540" height="140">
  <rect x="0" y="0" width="540" height="130" rx="4" fill="#1A1A1A" stroke="#555" stroke-width="1"/>
  <text x="10" y="16" font-family="Arial,sans-serif" font-size="9" fill="#888">Normal / Hover / Drag</text>
  <!-- Normal -->
  <rect x="16" y="28" width="100" height="80" rx="3" fill="#2D2D2D" stroke="#555" stroke-width="0.8"/>
  <rect x="120" y="28" width="6" height="80" rx="1" fill="#808080"/>
  <text x="123" y="88" font-family="Arial,sans-serif" font-size="8" fill="#AAA" text-anchor="middle">N</text>
  <rect x="130" y="28" width="56" height="80" rx="3" fill="#2D2D2D" stroke="#555" stroke-width="0.8"/>
  <text x="75" y="120" font-family="Arial,sans-serif" font-size="9" fill="#888" text-anchor="middle">Normal #808080</text>
  <!-- Hover -->
  <rect x="206" y="28" width="100" height="80" rx="3" fill="#2D2D2D" stroke="#555" stroke-width="0.8"/>
  <rect x="310" y="28" width="6" height="80" rx="1" fill="#4A90D9"/>
  <text x="313" y="88" font-family="Arial,sans-serif" font-size="8" fill="#FFF" text-anchor="middle">H</text>
  <rect x="320" y="28" width="56" height="80" rx="3" fill="#2D2D2D" stroke="#555" stroke-width="0.8"/>
  <text x="270" y="120" font-family="Arial,sans-serif" font-size="9" fill="#4A90D9" text-anchor="middle">Hover #4A90D9</text>
  <!-- Drag -->
  <rect x="396" y="28" width="100" height="80" rx="3" fill="#2D2D2D" stroke="#555" stroke-width="0.8"/>
  <rect x="500" y="28" width="6" height="80" rx="1" fill="#3A80C9"/>
  <text x="503" y="88" font-family="Arial,sans-serif" font-size="8" fill="#FFF" text-anchor="middle">D</text>
  <rect x="510" y="28" width="16" height="80" rx="3" fill="#2D2D2D" stroke="#555" stroke-width="0.8"/>
  <text x="465" y="120" font-family="Arial,sans-serif" font-size="9" fill="#3A80C9" text-anchor="middle">Dragging #3A80C9</text>
</svg>

## 2. 功能规格

### 2.1 核心功能

| 编号 | 功能 | 优先级 | 说明 |
|------|------|--------|------|
| F1 | 拖拽分割 | P0 | 鼠标拖拽分割条，改变两侧控件的宽度/高度 |
| F2 | 方向支持 | P0 | 水平分割（纵向分栏）和垂直分割（横向分行） |
| F3 | 最小尺寸限制 | P0 | 两侧控件不被拖拽到小于最小宽度/高度 |
| F4 | 视觉反馈 | P0 | hover/dragging 变色 + 光标样式变化 |
| F5 | 键盘调整 | P1 | 方向键 5px 步进，Shift+方向 1px 微调 |
| F6 | 双击恢复 | P1 | 双击分割条恢复 50/50 比例 |
| F7 | 焦点管理 | P1 | Tab 聚焦后显示焦点环 |
| F8 | 事件回调 | P0 | onSplitterMoved 拖动中实际 ratio 变化触发；松开同值不重复 |
| F9 | JSON 布局 | P0 | `type: "Splitter"` 解析 |

### 2.2 交互行为

| 触发 | 行为 |
|------|------|
| 鼠标进入分割条 | 变色 + 光标切换为 EW/NS 箭头 |
| 鼠标按下拖拽 | 跟随鼠标移动，实时调整两侧控件 rect |
| 拖拽中/释放 | 实际 ratio 变化触发 onSplitterMoved(ratio)；松开同值不重复 |
| 拖拽超出边界 | 停在 minFirst/minSecond 极限位置 |
| 双击分割条 | 恢复 splitRatio = 0.5 |
| Tab 聚焦 | 显示 3 层焦点环 |
| ← / →（水平模式） | first 宽度 -= 5px / += 5px |
| ↑ / ↓（垂直模式） | first 高度 -= 5px / += 5px |
| Shift + 方向 | 1px 微调 |
| Home | 恢复 50/50 |
| 焦点丢失 | 停止键盘模式 |

## 3. 类设计

### 3.1 Splitter 类

```cpp
#ifndef SplitterH
#define SplitterH

#include <functional>
#include "SColor.h"
#include "ControlBase.h"
#include "Cursor.h"

class Splitter : public ControlImpl {
    friend class SplitterBuilder;
public:
    using OnSplitterMovedHandler =
        std::function<void(shared_ptr<Splitter>, float ratio)>;

private:
    // ── 方向 ──
    bool m_orientation;   // true = 水平分割（纵向分栏）, false = 垂直分割（横向分行）

    // ── 关联控件（HandleControl 模式：weak_ptr 校验 + 裸指针高频访问）──
    weak_ptr<Control> m_firstWeak;
    weak_ptr<Control> m_secondWeak;
    Control* m_first;
    Control* m_second;

    // ── 配置 ──
    float m_thickness;       // 分割条宽/高（默认 ConstDef::SPLITTER_THICKNESS_*）
    float m_minFirst;
    float m_minSecond;

    // ── 分割比例 ──
    float m_splitRatio;      // 0.0~1.0, first 占比

    // ── 拖拽状态 ──
    bool   m_dragging;
    bool   m_dragWatcherRegistered;  // watcher 是否已注册（首次拖拽注册后永久保留）
    float m_dragStartRatio;
    SPoint m_dragStartMousePos;      // 屏幕坐标（鼠标起始位置）
    float m_dragStartScreenPos;      // Splitter 起始屏幕位置（x 或 y，缩放宽/高）
    float m_dragStartLocalPos;      // Splitter 起始局部位置（x 或 y，未缩放）

    // ── 双击检测 ──
    uint64_t m_lastClickTime;

    // ── 视觉 ──
    SColor m_colorNormal;
    SColor m_colorHover;
    SColor m_colorDrag;
    bool   m_hovered;

    // ── 光标缓存 ──
    Cursor* m_cursorResize;
    Cursor* m_cursorDefault;

    // ── 脏矩形 ──
    SRect m_lastRect;

    // ── 回调 ──
    OnSplitterMovedHandler m_onSplitterMoved;

public:
    Splitter(Control* parent, const SRect& rect,
             float xScale = 1.0f, float yScale = 1.0f);
    ~Splitter() override;

    void create() override;
    void draw() override;
    bool handleEvent(shared_ptr<Event> event) override;
    void setRect(SRect rect) override;

    // ── 方向 ──
    void  setOrientation(bool horizontal);
    bool  isHorizontal() const { return m_orientation; }

    // ── 关联控件 ──
    void  setLinkedControls(shared_ptr<Control> first, shared_ptr<Control> second);
    Control* getFirstControl() const { return m_first; }
    Control* getSecondControl() const { return m_second; }
    void  clearLinkedControls();

    // ── 配置 ──
    void  setMinSize(float firstMin, float secondMin);
    float getMinFirst() const { return m_minFirst; }
    float getMinSecond() const { return m_minSecond; }

    void  setThickness(float px);
    float getThickness() const { return m_thickness; }

    // ── 分割比例 ──
    void  setSplitRatio(float ratio);
    float getSplitRatio() const { return m_splitRatio; }

    // ── 视觉 ──
    void  setColor(SColor normal, SColor hover, SColor drag);
    SColor getColorNormal() const { return m_colorNormal; }
    SColor getColorHover() const { return m_colorHover; }
    SColor getColorDrag() const { return m_colorDrag; }

    // ── 事件 ──
    void setOnSplitterMoved(OnSplitterMovedHandler handler);

private:
    // ── 生命周期校验 ──
    bool ensureControls();

    // ── 拖拽 ──
    void startDrag(const SPoint& mousePos);
    void updateDrag(const SPoint& mousePos);
    void endDrag();

    // ── 键盘 ──
    void handleKeyEvent(shared_ptr<Event> event);

    // ── 辅助 ──
    void applySplitRatio(float ratio);
    void handleDoubleClick();

    // ── 光标 ──
    void ensureCursors();
    void cleanupCursors();
    void updateCursor(bool inside);
};
```

### 3.2 SplitterBuilder 类

```cpp
class SplitterBuilder {
private:
    shared_ptr<Splitter> m_splitter;
public:
    SplitterBuilder(Control* parent, const SRect& rect,
                    float xScale = 1.0f, float yScale = 1.0f);

    SplitterBuilder& setOrientation(bool horizontal);
    SplitterBuilder& setLinkedControls(shared_ptr<Control> first, shared_ptr<Control> second);
    SplitterBuilder& setMinSize(float firstMin, float secondMin);
    SplitterBuilder& setThickness(float px);
    SplitterBuilder& setSplitRatio(float ratio);
    SplitterBuilder& setColor(SColor normal, SColor hover, SColor drag);
    SplitterBuilder& setOnSplitterMoved(Splitter::OnSplitterMovedHandler handler);
    SplitterBuilder& setBackgroundStateColor(StateColor sc);
    SplitterBuilder& setBorderStateColor(StateColor sc);
    SplitterBuilder& setId(int id);

    shared_ptr<Splitter> build();
};
```

## 4. 交互逻辑

### 4.1 事件路由

```mermaid
flowchart TD
    Event["Event"] --> MouseDown["MouseDown"]
    Event --> MouseMove["MouseMove"]
    Event --> MouseUp["MouseUp"]
    Event --> KeyDown["KeyDown"]

    subgraph Watcher["BeforeEventHandlingWatcher (拖拽中)"]
        W_MouseMove["MouseMove → updateDrag() + setCursor"]
        W_MouseUp["MouseUp → endDrag() → consumed"]
        W_MouseDown["MouseDown → endDrag() → consumed"]
    end

    MouseDown --> DoubleClick{"两次点击 < 300ms?"}
    DoubleClick -->|Yes| Reset["setSplitRatio(0.5)"]
    DoubleClick -->|No| Hit{"命中分割条?"}
    Hit -->|Yes| StartDrag["startDrag() → 注册 watcher"]
    Hit -->|No| Pass["交父类/其他"]

    MouseMove -->|已注册 watcher| W_MouseMove
    MouseMove -->|空闲| Hover{"命中分割条?"}
    Hover -->|Yes| ShowHover["变色 + 变光标"]
    Hover -->|No| ClearHover["恢复默认"]

    MouseUp -->|已注册 watcher| W_MouseUp
    MouseDown -->|已注册 watcher| W_MouseDown

    KeyDown -->|方向键| Step["stepRatio(±5px)"]
    KeyDown -->|Shift+方向| FineStep["stepRatio(±1px)"]
    KeyDown -->|Home| Reset
```

### 4.2 生命周期校验

```cpp
bool Splitter::ensureControls() {
    auto f = m_firstWeak.lock();
    auto s = m_secondWeak.lock();
    if (!f || f.get() != m_first) m_first = nullptr;
    if (!s || s.get() != m_second) m_second = nullptr;
    return m_first && m_second;
}
```

通过 `weak_ptr::lock()` 校验关联控件存活状态。不修改可见性——由外部管理生命周期。

### 4.3 坐标计算

#### 4.3.1 水平分割（纵向分栏）

```
groupEdge   = min(parent.width, max(first.right, second.right))
origin      = clamp(first.left, 0, groupEdge - thickness)
span        = max(0, groupEdge - origin - thickness)
firstWidth  = clamp(span * ratio, minFirst, max(minFirst, span - minSecond))
secondWidth = span - firstWidth

first.setRect({ origin, first.top, firstWidth, first.height })
second.setRect({ origin + firstWidth + thickness, second.top, secondWidth, second.height })
```

`groupEdge` 是 first/second 的 union 边界；正常不重叠时等于 second 原右边界，超过 parent 时 clamp parent。

#### 4.3.2 垂直分割（横向分行）

```
groupEdge   = min(parent.height, max(first.bottom, second.bottom))
origin      = clamp(first.top, 0, groupEdge - thickness)
span        = max(0, groupEdge - origin - thickness)
firstHeight = clamp(span * ratio, minFirst, max(minFirst, span - minSecond))
secondHeight = span - firstHeight

first.setRect({ first.left, origin, first.width, firstHeight })
second.setRect({ first.left, origin + firstHeight + thickness, second.width, secondHeight })
```

#### 4.3.3 分割比例计算

```cpp
bool Splitter::computeAvailableSpan(float& origin, float& span,
                                    float& minFirst, float& minSecond) {
    if (getLinkedLayoutMode() != LinkedLayoutMode::Manual) return false;
    Control* p = getParent();
    if (!p || !m_first || !m_second) return false;
    if (m_first->getParent() != p || m_second->getParent() != p) return false;

    const SRect fr = m_first->getRect();
    const SRect sr = m_second->getRect();
    const float parentSize = m_orientation ? p->getRect().width : p->getRect().height;
    const float firstEdge = m_orientation ? fr.left + fr.width : fr.top + fr.height;
    const float secondEdge = m_orientation ? sr.left + sr.width : sr.top + sr.height;
    const float groupEdge = std::max(0.0f,
        std::min(parentSize, std::max(firstEdge, secondEdge)));
    if (groupEdge < m_thickness) return false;

    const float maxOrigin = std::max(0.0f, groupEdge - m_thickness);
    origin = std::clamp(m_orientation ? fr.left : fr.top, 0.0f, maxOrigin);
    span = std::max(0.0f, groupEdge - origin - m_thickness);
    minFirst = std::clamp(m_minFirst, 0.0f, span);
    minSecond = std::clamp(m_minSecond, 0.0f, span - minFirst);
    return true;
}

void Splitter::applySplitRatio(float ratio) {
    float origin, span, minFirst, minSecond;
    if (!computeAvailableSpan(origin, span, minFirst, minSecond)) return;

    const float r = std::clamp(ratio, 0.0f, 1.0f);
    const float hi = std::max(minFirst, span - minSecond);
    const float firstSize = std::clamp(span * r, minFirst, hi);
    const float secondSize = span - firstSize;

    if (m_orientation) {   // 竖条：跨轴 Y，axis X
        SRect fr = m_first->getRect(), sr = m_second->getRect();
        fr.top = sr.top = m_rect.top;
        fr.height = sr.height = m_rect.height;
        m_first->setRect({origin, fr.top, firstSize, fr.height});
        m_second->setRect({origin + firstSize + m_thickness, sr.top, secondSize, sr.height});
        m_rect.left = origin + firstSize;
    } else {               // 横条：跨轴 X，axis Y
        SRect fr = m_first->getRect(), sr = m_second->getRect();
        fr.left = sr.left = m_rect.left;
        fr.width = sr.width = m_rect.width;
        m_first->setRect({fr.left, origin, fr.width, firstSize});
        m_second->setRect({sr.left, origin + firstSize + m_thickness, sr.width, secondSize});
        m_rect.top = origin + firstSize;
    }
    m_lastRect = m_rect;
}
```

所有计算均在**父局部逻辑坐标**完成，不再使用 `getDrawRect()`/scale；`groupEdge` 不缓存，每次从 first/second 当前 rect 采样，外部移动/缩放 second 后下一次操作生效。

### 4.4 拖拽处理

```cpp
void Splitter::updateDrag(const SPoint& mousePos) {
    if (!m_dragging) return;
    Control* p = getParent();
    if (!p) return;
    float ps = m_orientation ? p->getScaleXX() : p->getScaleYY();
    if (ps <= 0.0f) ps = 1.0f;
    float delta = m_orientation
        ? (mousePos.x - m_dragStartMousePos.x) / ps
        : (mousePos.y - m_dragStartMousePos.y) / ps;

    const LinkedLayoutMode mode = getLinkedLayoutMode();
    if (mode == LinkedLayoutMode::FlowEngine) { updateEngineDrag(delta); return; }
    if (mode == LinkedLayoutMode::LayoutPriority) return;   // 布局优先，不改 linked 几何

    float origin, span, minF, minS;
    const bool hasBoth = (m_first && m_second);
    const bool linkedLayout = hasBoth && computeAvailableSpan(origin, span, minF, minS);
    if (hasBoth && !linkedLayout && p &&
        m_first->getParent() == p && m_second->getParent() == p) return; // 无效 groupEdge
    if (!hasBoth || !linkedLayout) {
        // 手柄模式 / 非兄弟：只移动自身并上报 ratio（F2 跨视口续拖）
        SRect pr = p->getRect();
        float inner = m_orientation ? (pr.width - m_thickness) : (pr.height - m_thickness);
        if (m_orientation)
            m_rect.left = std::clamp(m_dragStartLocalPos + delta, 0.0f, std::max(0.0f, inner));
        else
            m_rect.top = std::clamp(m_dragStartLocalPos + delta, 0.0f, std::max(0.0f, inner));
        m_lastRect = SRect();
        return;
    }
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
}

void Splitter::endDrag(float x, float y) {
    if (!m_dragging) return;
    m_dragging = false;
    auto finishCursor = [&]() { m_hovered = isContainsPoint(x, y); updateCursor(m_hovered); };
    const LinkedLayoutMode mode = getLinkedLayoutMode();
    if (mode == LinkedLayoutMode::FlowEngine ||
        mode == LinkedLayoutMode::LayoutPriority) { finishCursor(); return; }
    if (!m_first || !m_second) { finishCursor(); return; }

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) { finishCursor(); return; }
    float firstSize = m_orientation ? (m_rect.left - origin) : (m_rect.top - origin);
    firstSize = std::clamp(firstSize, minF, std::max(minF, span - minS));
    const float candidate = (span > 0.0f)
        ? std::clamp(firstSize / span, 0.0f, 1.0f) : m_splitRatio;
    setSplitRatio(candidate);   // 复用 apply + 实际 ratio 反算
    finishCursor();
}
```

**设计要点**：

- delta 用“屏幕位移 ÷ 父复合 scale”得到父局部逻辑位移；Splitter 自身 scale 只影响绘制；
- `Manual` 使用 `computeAvailableSpan` 的组边界；FlowEngine 走 `updateEngineDrag`；LayoutPriority 不改 linked 几何；
- 无效 `groupEdge`（`groupEdge < thickness`）不降级手柄移动，保持布局稳定；
- CR20261208001：拖动中每次实际 ratio 变化即 moved；endDrag 用 first/second 几何 candidate 补发不同值，同值不重复；
- watcher 首次拖拽注册后永久保留，不拖拽时直接返回，避免递归锁问题。

### 4.5 键盘处理

```cpp
void Splitter::handleKeyEvent(shared_ptr<Event> event) {
    if (getLinkedLayoutMode() != LinkedLayoutMode::Manual) return;
    if (!m_first || !m_second) return;

    float step = ConstDef::SPLITTER_KEY_STEP;
    if (isModSet(event->keyEvent.mod, KeyMod::Shift))
        step = ConstDef::SPLITTER_KEY_FINE_STEP;

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS) || span <= 0.0f) return;
    const float ratioStep = step / span;

    switch (event->keyEvent.keycode) {
        case KeyCode::Left:  if (m_orientation) setSplitRatio(m_splitRatio - ratioStep); break;
        case KeyCode::Right: if (m_orientation) setSplitRatio(m_splitRatio + ratioStep); break;
        case KeyCode::Up:    if (!m_orientation) setSplitRatio(m_splitRatio - ratioStep); break;
        case KeyCode::Down:  if (!m_orientation) setSplitRatio(m_splitRatio + ratioStep); break;
        case KeyCode::Home:  setSplitRatio(0.5f); break;
        default: break;
    }
}
```

键盘只在 Manual 生效；span 使用组边界/父局部坐标，FlowEngine/LayoutPriority 不改 linked 几何。

### 4.6 双击检测

```cpp
void Splitter::handleDoubleClick() {
    uint64_t now = Platform::GetTicks();
    if (now - m_lastClickTime < 300) {
        setSplitRatio(0.5f);   // 双击 → 恢复 50/50
        m_lastClickTime = 0;
    } else {
        m_lastClickTime = now;
    }
}
```

## 5. 渲染设计

### 5.1 绘制顺序

```cpp
void Splitter::draw() {
    if (!m_visible) return;
    auto* dev = getRenderDevice();
    if (!dev) return;

    SRect dr = getDrawRect();
    drawBackground(&dr);
    drawBorder(&dr);

    // 分割条填充
    SColor barColor = m_dragging ? m_colorDrag
                     : m_hovered  ? m_colorHover
                                  : m_colorNormal;

    // 水平分割：纵向分栏 → 分割条垂直方向，宽度 m_thickness，高度充满
    // 垂直分割：横向分行 → 分割条水平方向，高度 m_thickness，宽度充满
    dev->setDrawColor(barColor);
    if (m_orientation) {
        // 纵向分栏：竖条
        float cx = dr.left + dr.width / 2.0f;
        dev->fillRect({cx - m_thickness / 2.0f, dr.top, m_thickness, dr.height});
    } else {
        // 横向分行：横条
        float cy = dr.top + dr.height / 2.0f;
        dev->fillRect({dr.left, cy - m_thickness / 2.0f, dr.width, m_thickness});
    }

    // 拖拽指示线（分割条中间加两条细线，表示可拖拽）
    dev->setDrawColor(SColor(220, 220, 220, 200));
    if (m_orientation) {
        // 竖线 → 中间画 3 条短横线
        float cx = dr.left + dr.width / 2.0f;
        float mid = dr.top + dr.height / 2.0f;
        float gap = 5.0f;
        for (int i = -1; i <= 1; i++) {
            dev->drawLine(cx - 4, mid + i * gap, cx + 4, mid + i * gap);
        }
    } else {
        // 横线 → 中间画 3 条短竖线
        float cy = dr.top + dr.height / 2.0f;
        float mid = dr.left + dr.width / 2.0f;
        float gap = 5.0f;
        for (int i = -1; i <= 1; i++) {
            dev->drawLine(mid + i * gap, cy - 4, mid + i * gap, cy + 4);
        }
    }

    afterDraw();  // 焦点环
}
```

### 5.2 分割条自身定位

Splitter 的 `m_rect` 由 LayoutParser 或父容器根据 linked panels 的位置计算。通常 Splitter 的 rect 在 JSON 中不直接指定，而是由 `first-linked` + `second-linked` 的边界推导。

```cpp
void Splitter::setRect(SRect rect) {
    if (rect == m_lastRect) return;
    m_lastRect = rect;
    ControlImpl::setRect(rect);
}
```

## 6. 默认常量（ConstDef.h/.cpp）

```cpp
// ── Splitter ──
static const float SPLITTER_THICKNESS_H          = 4.0f;   // 水平分割（纵向分栏）默认厚度
static const float SPLITTER_THICKNESS_V          = 6.0f;   // 垂直分割（横向分行）默认厚度
static const float SPLITTER_MIN_SIZE_DEFAULT     = 20.0f;  // 默认最小尺寸
static const SColor SPLITTER_COLOR_NORMAL(128, 128, 128, 255);   // #808080
static const SColor SPLITTER_COLOR_HOVER(74, 144, 217, 255);     // #4A90D9
static const SColor SPLITTER_COLOR_DRAG(58, 128, 201, 255);      // #3A80C9
static const int    SPLITTER_DOUBLE_CLICK_MS     = 300;    // 双击判定间隔
static const float  SPLITTER_KEYBOARD_STEP       = 5.0f;   // 键盘步进像素
```

## 7. JSON 布局支持

### 7.1 LayoutParser 注册

```cpp
else if (type == "Splitter") {
    result = parseSplitter(j, parent);
}
```

### 7.2 parseSplitter 实现

```cpp
shared_ptr<Splitter> LayoutParser::parseSplitter(const json& j, Control* parent) {
    // Splitter 的 rect 由 first-linked/second-linked 推导
    // 也可以由 JSON 的 rect 显式指定（覆盖）
    SRect rect = {0, 0, 10, 10};
    if (j.contains("rect")) rect = parseRect(j["rect"]);

    auto splitter = make_shared<Splitter>(parent, rect);

    m_theme.applyCommonColors(splitter, "splitter");
    parseCommonProperties(splitter, j);

    // 方向
    if (j.contains("orientation")) {
        string orient = j["orientation"].get<string>();
        splitter->setOrientation(orient == "vertical");
    }

    // 关联控件（必须在 parseChildren 时已解析）
    if (j.contains("first-linked") && j.contains("second-linked")) {
        string firstId = j["first-linked"].get<string>();
        string secondId = j["second-linked"].get<string>();
        auto first = findControlById(firstId);
        auto second = findControlById(secondId);
        if (first && second) {
            splitter->setLinkedControls(first, second);
            // 自动计算 Splitter 的 rect
            SRect fr = first->getRect();
            SRect sr = second->getRect();
            if (splitter->isHorizontal()) {
                splitter->setRect({fr.left + fr.width, fr.top,
                                   splitter->getThickness(), fr.height});
            } else {
                splitter->setRect({fr.left, fr.top + fr.height,
                                   fr.width, splitter->getThickness()});
            }
        }
    }

    // 最小尺寸
    if (j.contains("first-min"))
        splitter->setMinSize(j["first-min"].get<float>(), splitter->getMinSecond());
    if (j.contains("second-min"))
        splitter->setMinSize(splitter->getMinFirst(), j["second-min"].get<float>());

    // 厚度
    if (j.contains("thickness"))
        splitter->setThickness(j["thickness"].get<float>());

    // 比例
    if (j.contains("ratio"))
        splitter->setSplitRatio(j["ratio"].get<float>());

    parseEvents(splitter, j);

    if (j.contains("id") && j["id"].is_string())
        m_controlsById[j["id"].get<string>()] = splitter;

    splitter->create();
    return splitter;
}
```

### 7.3 事件映射

```cpp
// Splitter: onSplitterMoved
if (auto sp = dynamic_pointer_cast<Splitter>(ctrl)) {
    if (events.contains("onSplitterMoved") && events["onSplitterMoved"].is_string()) {
        string handlerName = events["onSplitterMoved"].get<string>();
        auto it = m_handlers.find(handlerName);
        if (it != m_handlers.end()) {
            auto handler = it->second;
            sp->setOnSplitterMoved([handler](shared_ptr<Splitter>, float) {
                handler(nullptr);
            });
        }
    }
}
```

### 7.4 JSON 示例

```json
{
    "type": "panel",
    "id": "mainArea",
    "rect": { "x": 0, "y": 24, "w": 1200, "h": 776 },
    "children": [
        {
            "type": "panel",
            "id": "leftPanel",
            "rect": { "x": 0, "y": 0, "w": 200, "h": 776 }
        },
        {
            "type": "splitter",
            "id": "split1",
            "orientation": "vertical",
            "first-linked": "leftPanel",
            "second-linked": "rightPanel",
            "first-min": 150,
            "second-min": 300,
            "thickness": 6,
            "ratio": 0.21,
            "events": { "onSplitterMoved": "onSplitChanged" }
        },
        {
            "type": "panel",
            "id": "rightPanel",
            "rect": { "x": 206, "y": 0, "w": 994, "h": 776 }
        }
    ]
}
```

**注意事项**：Splitter 必须在 JSON children 中排在 first/second 面板 **之后**，因为 `parseChildren` 按顺序解析，Splitter 需要引用已解析的控件 ID。CR20261205001 起 linked 组边界取 second 原右/下边界（union 且不超过 parent），不再强制 parent 边缘；有布局时按 `linked-layout-mode` 走 FlowEngine/LayoutPriority。

## 8. C ABI（UICornerstoneAPI.h/.cpp）

> **修订注记（2026-08-05）**：本节为早期设计快照，**仅作历史参考**。下述旧导出已随演进移除/迁移：工厂函数现带 `UIInstance` 首参；`SetSplitterLinkedControls`（`SetPtr(inst, ctl, "first-linked"/"second-linked", handle)`）、`SetSplitterMinSize`（`SetFloat(inst, ctl, "first-min"/"second-min", v)`）、`SetSplitterRatio`/`GetSplitterRatio`（`SetFloat(inst, ctl, "ratio", v)`/`GetFloat`）、`SetSplitterColor`（`SetColor`/`SetStateColor`）、`SetOnSplitterMoved`（`SetCallback(inst, ctl, "position-changed", cb, user)`）等专用导出由统一属性系统 API 替代。**当前 API 以 `include/UICornerstoneAPI.h` 为准**；现成可运行示例见 `test/test_splitter_cabi.cpp`。

### 8.1 工厂函数

```c
UIControlHandle UICornerstone_CreateSplitter(float x, float y, float w, float h, int orientation);
```

### 8.2 配置函数

Splitter 运行期统一走通用属性通道，不再提供专用 `UICornerstone_SetSplitter*` 函数：

```c
// 关联/清空
UICornerstone_SetPtr(inst, sp, "first-linked", first);
UICornerstone_SetPtr(inst, sp, "second-linked", second);
UICornerstone_SetPtr(inst, sp, "second-linked", NULL);   // CR20261203007

// 配置
UICornerstone_SetEnum(inst, sp, "orientation", "vertical"); // vertical/horizontal
UICornerstone_SetFloat(inst, sp, "thickness", 6.0f);
UICornerstone_SetFloat(inst, sp, "ratio", 0.5f);
UICornerstone_SetFloat(inst, sp, "first-min", 20.0f);
UICornerstone_SetFloat(inst, sp, "second-min", 20.0f);

// CR20261205001：只读布局模式
char mode[16];
UICornerstone_GetEnum(inst, sp, "linked-layout-mode", mode, sizeof(mode));
// manual / flow / priority
```

`linked-layout-mode` 为只读；`SetEnum` 该键返回 0。C++ Binding 使用同名 `SetPtr/SetEnum/GetEnum/SetFloat`。

### 8.3 事件回调

通过通用回调属性绑定 `moved`（`onSplitterMoved` 等价）：

```c
UICornerstone_SetCallback(inst, sp, "moved", cb, userData);
```

回调参数为 ratio（0~1）。Manual 下实际 ratio 变化才触发；LayoutPriority 下 `setSplitRatio` 只更新读回、不触发；FlowEngine 拖拽实际权重变化时触发。

CR20261206002：导出工程的 C ABI handler 通过 `ctl` 读 `GetFloat("ratio")`（ctl 为实际 Splitter，非空）；C++ Binding 用 `Event::GetMovedPosition()`。StatusBar StatusItem 的 `ctl` 仍为 `nullptr`（非 Control）。

## 9. 测试方案

### 9.1 测试矩阵

| 类别 | 测试项 | 优先级 | 方法 |
|------|--------|--------|------|
| 拖拽 | 水平拖拽 50px | P0 | 注入 MouseDown/Move/Up |
| 拖拽 | 垂直拖拽 50px | P0 | 注入 MouseDown/Move/Up |
| 拖拽 | 拖拽到边界 | P0 | 验证停在 minFirst |
| 视觉 | hover 颜色 | P1 | 注入 MouseMove 到分割条 |
| 视觉 | dragging 颜色 | P1 | 注入 MouseDown 后检查颜色 |
| 光标 | hover 时光标切换 | P1 | 视觉确认 |
| 键盘 | 方向键 5px | P1 | 注入 KeyDown |
| 键盘 | Shift+方向 1px | P1 | 注入 KeyDown + Shift |
| 键盘 | Home 恢复 50/50 | P1 | 注入 KeyDown Home |
| 双击 | 快速点击两次 | P1 | 两次 MouseDown < 300ms |
| 事件 | onSplitterMoved | P0 | 拖动中实际 ratio 变化触发（Manual/Flow/Handle）；Priority 0；松开同值不重复 |
| 边界 | 单侧失效 | P1 | 移除一侧 panel 后拖拽不崩溃 |
| JSON | 全参数 | P0 | 解析正确 |
| JSON | 缺省参数 | P0 | 默认值正确 |

### 9.2 测试用例（test_splitter.cpp）

```cpp
// 布局：父 Panel(500x400) + 左 Panel(200x400) + Splitter(6x400) + 右 Panel(294x400)

// Test 1: 水平拖拽 50px
g_splitter->setSplitRatio(0.4f);
auto down = make_shared<Event>(EventType::MouseDown);
down->mouseButton = {splitterCenter, splitterMid, MouseButton::Left};
g_splitter->handleEvent(down);

auto move = make_shared<Event>(EventType::MouseMove);
move->mousePos = {splitterCenter + 50, splitterMid};
g_splitter->handleEvent(move);

auto up = make_shared<Event>(EventType::MouseUp);
up->mouseButton = {splitterCenter + 50, splitterMid, MouseButton::Left};
g_splitter->handleEvent(up);

// 验证：first 宽度增加 50px
assert(first->getRect().width == 250.0f);
```

### 9.3 2x 缩放测试

在 test_splitter.cpp 中添加一个 2x 缩放的 Splitter 测试组：

```cpp
// ── 2x 缩放测试组 ──
// 布局：父 Panel(500x400) + 左 Panel(200x400) + Splitter(6x400) + 右 Panel(294x400)
// 所有控件以 2.0f 缩放创建

shared_ptr<Panel> g_parent2x;
shared_ptr<Panel> g_first2x;
shared_ptr<Splitter> g_splitter2x;
shared_ptr<Panel> g_second2x;

// 创建代码：
g_parent2x = make_shared<Panel>(BENCH, SRect(50, 850, 500, 400), 2.0f, 2.0f);
// ... addControl / setLinkedControls ...

// 验证 1：2x 下厚度缩放
// m_thickness=6, sx=2.0 → 渲染宽度 = 12px
SRect dr = g_splitter2x->getDrawRect();
assert(dr.width == 12.0f || dr.height == 12.0f);  // 取决于方向

// 验证 2：2x 下拖拽 25px（屏幕坐标）
// 实际物理拖拽 25px → 未缩放等效 12.5px
float ratioBefore = g_splitter2x->getSplitRatio();
auto down2 = make_shared<Event>(EventType::MouseDown);
down2->mouseButton = {splitterCenter2x, splitterMid2x, MouseButton::Left};
g_splitter2x->handleEvent(down2);

auto move2 = make_shared<Event>(EventType::MouseMove);
move2->mousePos = {splitterCenter2x + 50, splitterMid2x};  // 屏幕坐标 50px
g_splitter2x->handleEvent(move2);

auto up2 = make_shared<Event>(EventType::MouseUp);
up2->mouseButton = {splitterCenter2x + 50, splitterMid2x, MouseButton::Left};
g_splitter2x->handleEvent(up2);

// 验证：面板尺寸变化应为 50px / 2.0 = 25px（未缩放相对坐标）
float ratioAfter = g_splitter2x->getSplitRatio();
float firstDelta = g_first2x->getRect().width - 200.0f;
assert(fabs(firstDelta - 25.0f) < 0.5f);
```

**缩放敏感点**：

| 要素 | 缩放处理 | 说明 |
|------|---------|------|
| `m_thickness` | 父局部逻辑单位，渲染时乘自身/父 scale | 布局计算不乘 scale |
| 鼠标偏移 | 屏幕位移 ÷ 父复合 scale | 得到父局部逻辑 delta；Splitter 自身 scale 只影响绘制 |
| linked panel rect | 父局部逻辑坐标 | apply/drag 在局部域计算，不 `/ sx` |
| 最小尺寸 | 父局部逻辑单位 | `m_minFirst/m_minSecond` 与 `m_rect` 同域 |

### 9.4 C ABI 测试（test_splitter_cabi.cpp）

参照 `test_combobox_cabi.cpp` / `test_numericupdown_cabi.cpp` 的模式，创建独立的 fromsource C ABI 测试。

**文件**：`test/test_splitter_cabi.cpp`

**JSON 布局**：

```json
{
    "type": "panel",
    "id": "rootPanel",
    "rect": { "x": 0, "y": 0, "w": 600, "h": 400 },
    "colors": { "background": { "normal": "#282828FF" } },
    "children": [
        {
            "type": "panel",
            "id": "leftPanel",
            "rect": { "x": 10, "y": 10, "w": 200, "h": 380 },
            "colors": { "background": { "normal": "#2D2D2DFF" } },
            "children": [
                {
                    "id": "lblLeft",
                    "type": "label",
                    "rect": { "x": 10, "y": 10, "w": 180, "h": 24 },
                    "caption": "Left Panel (drag to resize)",
                    "fontSize": 12,
                    "textColor": [180, 180, 180]
                }
            ]
        },
        {
            "type": "splitter",
            "id": "splitter1",
            "orientation": "vertical",
            "first-linked": "leftPanel",
            "second-linked": "rightPanel",
            "first-min": 100,
            "second-min": 100,
            "thickness": 6,
            "ratio": 0.3,
            "events": { "onSplitterMoved": "onSplitterMoved" }
        },
        {
            "type": "panel",
            "id": "rightPanel",
            "rect": { "x": 216, "y": 10, "w": 374, "h": 380 },
            "colors": { "background": { "normal": "#2D2D2DFF" } },
            "children": [
                {
                    "id": "lblRight",
                    "type": "label",
                    "rect": { "x": 10, "y": 10, "w": 354, "h": 24 },
                    "caption": "Right Panel",
                    "fontSize": 12,
                    "textColor": [180, 180, 180]
                }
            ]
        }
    ]
}
```

**测试内容**：

| 验证项 | 方法 | 通过标准 |
|--------|------|---------|
| JSON 解析 | `uiLoadLayout` | 返回 true，3 个控件（2 Panel + 1 Splitter）创建成功 |
| 初始比例 | `uiFindControl("splitter1")` → 读 ratio | 初始 ratio = 0.3 |
| C ABI setter | `uiSetSplitterRatio(ctl, 0.5)` → `uiGetSplitterRatio(ctl)` | 返回 0.5 |
| 回调 | `uiSetOnSplitterMoved` | 拖拽后回调触发 |
| C ABI 厚度 | `uiSetSplitterThickness(ctl, 8)` | 视觉验证 |
| C ABI 最小尺寸 | `uiSetSplitterMinSize(ctl, 50, 200)` | 拖拽边界验证 |

**C ABI 函数列表**：

```c
UIControlHandle UICornerstone_CreateSplitter(float x, float y, float w, float h, int orientation);
void   UICornerstone_SetSplitterLinkedControls(UIControlHandle ctl, UIControlHandle first, UIControlHandle second);
void   UICornerstone_SetSplitterMinSize(UIControlHandle ctl, float firstMin, float secondMin);
void   UICornerstone_SetSplitterThickness(UIControlHandle ctl, float thickness);
void   UICornerstone_SetSplitterRatio(UIControlHandle ctl, float ratio);
float  UICornerstone_GetSplitterRatio(UIControlHandle ctl);
void   UICornerstone_SetSplitterColor(UIControlHandle ctl, const char* normalHex, const char* hoverHex, const char* dragHex);
void   UICornerstone_SetOnSplitterMoved(UIControlHandle ctl, void (*cb)(void*, float), void* userData);
```

## 10. 文件清单与实现阶段

### 10.1 文件清单

| 文件 | 状态 | 内容 | 预估行数 |
|------|------|------|----------|
| `include/Splitter.h` | 新建 | 类声明 + Builder | +130 |
| `src/Splitter.cpp` | 新建 | 完整实现（拖拽/键盘/绘制） | +350 |
| `include/ConstDef.h` | 修改 | SPLITTER_* 常量 | +10 |
| `src/ConstDef.cpp` | 修改 | 常量定义 | +10 |
| `include/LayoutParser.h` | 修改 | parseSplitter 声明 | +1 |
| `src/LayoutParser.cpp` | 修改 | parseSplitter + parseEvents | +70 |
| `include/UICornerstoneAPI.h` | 修改 | C ABI 函数声明 | +10 |
| `src/UICornerstoneAPI.cpp` | 修改 | C ABI 实现 | +50 |
| `test/test_splitter.cpp` | 新建 | 标准 C++ 测试（含 2x 测试组） | +250 |
| `test/test_splitter_cabi.cpp` | 新建 | 独立 fromsource C ABI 测试（JSON 布局） | +200 |
| `test/test_fromsource_cabi.cpp` | 修改 | 追加 Splitter 集成（最小集成） | +15 |
| `test/CMakeLists.txt` | 修改 | 注册 test_splitter + test_splitter_cabi | +2 |
| `CMakeLists.txt` | 修改 | 添加 src/Splitter.cpp | +1 |
| `design/Splitter_Design.md` | 新建 | 本文档 | — |

**总计**：约 **1098 行**

### 10.2 实现阶段

| 阶段 | 内容 | 文件 | 预估 |
|------|------|------|------|
| 1 | 头文件 + 基础类结构 | `include/Splitter.h` | 1h |
| 2 | 构造/析构 + create + setRect | `src/Splitter.cpp` | 1h |
| 3 | 拖拽逻辑（startDrag/updateDrag/endDrag） | `src/Splitter.cpp` | 2h |
| 4 | 绘制 + 颜色状态 + 指示线 | `src/Splitter.cpp` | 1h |
| 5 | 键盘 + 双击 + 焦点 | `src/Splitter.cpp` | 1h |
| 6 | ConstDef + LayoutParser + C ABI | 多方 | 2h |
| 7 | test_splitter.cpp（含 2x 测试） | `test/test_splitter.cpp` | 2h |
| 8 | test_splitter_cabi.cpp | `test/test_splitter_cabi.cpp` | 1.5h |
| 9 | test_fromsource_cabi.cpp 追加集成 | `test/test_fromsource_cabi.cpp` | 0.5h |
| 10 | SDL3 编译 + 调试 | — | 1h |
| 11 | SFML/Raylib 编译 | — | 1h |

**总计**：约 **14h**

## 11. 边界与约束

| 约束 | 说明 |
|------|------|
| 两侧控件必须是 sibling | Splitter 和 linked controls 必须在同一个父容器下 |
| 不支持 HandleControl 类控件 | 其 `getDrawRect` 返回的是目标的 rect，无法正确定位 |
| 不参与百分比布局 | Splitter 使用固定像素的 `m_thickness`，按像素计算 |
| 单次只能有一个 Splitter 被拖拽 | 每个 Splitter 有独立的 `m_dragging` 状态 |
| 窗口缩放后比例保持 | `setRect` 中调用 `applySplitRatio(m_splitRatio)` 重新计算 |
| 焦点环不可与拖拽同时存在 | 拖拽时 `setFocused(false)` 隐藏焦点环 |

## 12. 关键实现注意事项

### 12.1 坐标计算一致性

```
m_rect              ── 未缩放，控件相对坐标
getDrawRect()       ── 已缩放，绝对屏幕坐标
鼠标事件坐标        ── 绝对屏幕坐标
linkedControls rect ── 未缩放相对坐标（传递给 setRect 的值）
像素到比例转换      ── delta / total (total 为父容器可用尺寸，已缩放)
```

### 12.2 weak_ptr + 裸指针生命周期（HandleControl 模式）

```
setLinkedControls(first, second):
    m_firstWeak = first         // weak_ptr 持有
    m_first = first.get()       // 裸指针高频访问

handleEvent 入口:
    if (m_firstWeak.expired())  // 校验存活
        m_first = nullptr
    if (!m_first) return false  // 跳过

draw() / updateDrag():
    // 直接用 m_first->setRect()，无 lock 开销
```

### 12.3 最小尺寸与比例约束

```cpp
void Splitter::setSplitRatio(float ratio) {
    const float oldRatio = m_splitRatio;
    m_splitRatio = std::clamp(ratio, 0.0f, 1.0f);
    bool fireMoved = false;

    if (getLinkedLayoutMode() == LinkedLayoutMode::Manual && m_first && m_second) {
        float origin, span, minF, minS;
        if (computeAvailableSpan(origin, span, minF, minS)) {
            applySplitRatio(m_splitRatio);
            if (computeAvailableSpan(origin, span, minF, minS) && span > 0.0f) {
                float actual = m_orientation ? m_first->getRect().width
                                             : m_first->getRect().height;
                m_splitRatio = std::clamp(actual / span, 0.0f, 1.0f);
                fireMoved = (m_splitRatio != oldRatio);
            }
        }
    }
    // FlowEngine / LayoutPriority / 无效退化：只更新 ratio 读回，不改几何、不 moved
    if (fireMoved) {
        if (m_onSplitterMoved)
            m_onSplitterMoved(std::static_pointer_cast<Splitter>(shared_from_this()), m_splitRatio);
        fireCCallback(PropertyNames::kEventMoved, CCallbackData::Float, &m_splitRatio);
    }
}
```

Manual 下先 apply 再按组边界 `span` 反算实际比例；min clamp 后读回真实值。FlowEngine/LayoutPriority 或无效 `groupEdge` 只更新 ratio 读回，不触发 moved，避免“moved 但没动”。

### 12.4 父容器 resize 后的恢复

当父容器 `setRect` 被调用时，需要触发所有 Splitter 重新计算。可以在父 Panel 的 `setRect` 中遍历子控件，对 Splitter 调用 `applySplitRatio`：

```cpp
// Panel::setRect
void Panel::setRect(SRect rect) {
    ControlImpl::setRect(rect);
    // 通知所有 Splitter 子控件重新计算布局
    for (auto& child : m_children) {
        if (auto sp = dynamic_pointer_cast<Splitter>(child)) {
            sp->applySplitRatio(sp->getSplitRatio());
        }
    }
}
```

### 12.5 Z-order

Splitter 应在两侧控件的 **中间**。父容器的 children 顺序应为：
1. First panel
2. Splitter
3. Second panel

这样 Splitter 的绘制不会覆盖两侧控件的边框。

---

**文档版本**：v1.0
**编写日期**：2026-07-20

---

## 8. 设计与布局引擎的彻底融合（Splitter × Flow 引擎）

### 8.1 问题回顾（CornerstoneDesigner 场景，2026-08）

1. **JSON splitter 卡死**：splitter 位于 flow 容器且 JSON 关联 first/second 时，引擎 reflow
   写 splitter 宽 → `setRect → applySplitRatio → 面板 setRect → Panel::setRect → reflowChildren`
   → 引擎再写 splitter（`m_lastRect` 被 `applySplitRatio` 清空 → 防重失效）→ 递归环直至栈溢出/假死。
2. **多 splitter 共享面板冲突**：`applySplitRatio` 假定 first+second 独占父容器
   （`total=父宽-thick`，second=剩余全宽）；三栏（left|sp1|middle|sp2|right）时 sp1/sp2
   各自改写 middle → 后执行者胜且位置链错乱。

### 8.2 设计原则

- **引擎统一管理结构，Splitter 不做布局**：Splitter 位于有布局引擎的父容器时成为引擎
  **一等元素**（分段模型）；拖拽只更新"前段权重"并请引擎重排，splitter/面板 rect 全部由引擎计算。
- **引擎外 Manual linked**：absolute/无布局、anchor 组内无 anchor、三成员同跨轴-only 时按组边界联动；GroupEdge 为 first/second union，不强制 parent 边缘。
- **防重入防护**：linked 模式的 `applySplitRatio` 增 `m_applyingRatio` 守卫（修复卡死，双保险）。

### 8.3 引擎分段模型（H/V flow 共用）

`HFlowLayout::apply`/`VFlowLayout::apply` 扫描 children，检测到 Splitter 控件
（`m_ctlType == ControlType::Splitter`）→ 走分段路径：

1. children 序列展开为"段"串（如 `segA, sp1, segB, sp2, segC`）；不连续 splitter 的
   连续 children 归入同段（单段退化为原算法）。
2. **首轮扫描**：fixedWidth = Σ(非 splitter 固定 children 宽)+Σ(splitter thickness)；
   totalFlex = Σ(段内 children flexWeight)；`flexUnit = max(0, 内宽-fixed-gap)/totalFlex`。
3. **顺序填充**（cursor 累加）：段内 children 与原算法一致（弹性段宽=flexUnit×段tam）——
   段宽即该段内流式累计（单 child 段 = 该 child 宽；多 child 段按段内规则）；
   **splitter rect 由引擎写入**：位于该分界线上（左缘 = 前面累计 + gap（splitter 前后 gap 并入
   thickness）、厚度 = m_thickness、另一轴 = 内高/内宽）。
4. **链式累计自然成立**：sp2 位置 = segA+sp1+segB 累计 → 多 splitter/共享面板场景正确。
5. `m_gap` 语义：splitter 与相邻段之间的 gap = 0（splitter 本身就是分隔），其余元素 gap 保持不变。

### 8.4 拖拽（引擎模式）

- `updateDrag`：delta = 屏幕位移 ÷ 父复合 scale（父局部逻辑坐标；Splitter 自身 scale 只影响绘制）→ 两式语义（见 8.3 尾部）：
  - 前段固定 → `updateEngineDrag` 以**固定基准** `target = 拖拽起始前段宽 + 累计 delta`
    （拖拽起始宽在 startDrag 时记录；**禁止**以"当前已含 delta 的宽"+累计 delta 计算，
    否则每帧双重累加造成超动滚雪球——user 实测 5.7× 超动问题源头）；
  - 前段弹性 & 后段固定 → `targetRear = 拖拽起始后段宽 - 累计 delta`（同理）；
  - 双弹性 → 前段锁定（起始宽+delta）。
  每次 update 后调用父 Panel::reflowChildren() → 链式重排（后续段自动补偿）。
- Splitter 自身 `m_rect` 不再在拖拽中自行设置（由引擎写，reflow 后即前段右缘）。
- `onSplitterMoved(splitter, ratio)`：ratio = 该 splitter 位置 /（前段端到 splitter）相对
  内宽占比（前段宽累计 ÷ 容器内宽），与 linked 模式的 ratio 语义兼容（0..1）。
- **CR20261208001 频率**：Flow 每次实际 ratio 变化 emit（可能多次）；Manual linked 同样实时 emit；Handle 同样；Priority 不 emit；程序化 setSplitRatio 仍按模式（Manual 实际变化、Flow/Priority 只读回）。

### 8.5 linked 自动模式（引擎外）保留与防护

- **Manual 模式**（absolute/无布局、anchor 组内无 anchor、三成员同跨轴-only）→ 按组边界自动布局；second.right/bottom 保持 second 原边界（不超过 parent）。
- **FlowEngine**（h/v-flow）→ 权重/分段拖拽；**LayoutPriority**（其他 anchor/grid）→ linked 自动拉伸禁用。
- `applySplitRatio` 首行 guard：`if (m_applyingRatio) return;` 设置时见 8.6 —— 只影响引擎模式。
- JSON 中同时提供 `first-linked/second-linked` + splitter 在 flow 容器 → `first/second` 仅作
  **只读参考**（供应用取面板 id/宽度），引擎模式不自动写（8.3 接管）。

### 8.6 防重入 guard

```cpp
void Splitter::applySplitRatio(float ratio) {
    if (m_applyingRatio) return;   // 重入保护（引擎 reflow 写回时）
    m_applyingRatio = true;
    ... // 既有实现
    m_applyingRatio = false;
}
```

### 8.7 兼容性边界

| 项 | 行为 |
|---|---|
| JSON 字段 | 无新增；splitter 在 flow children 即自动引擎模式（flowWeight 语义沿用） |
| API | `setLinkedControls` 仅 Manual 触发 linked apply；Flow 只保存引用；Priority 只保存引用。`setSplitRatio`：Manual apply+实际变化 moved；Flow/Priority 只更新 ratio 读回、不 moved |
| 既有 test_splitter | 引擎外路径不改，全部保留 |
| 性能 | 拖拽每帧一次 reflow（原代码同样 setRect 面板），数量级相同 |

### 8.8 测试与验收（test_splitter 扩展，三后端）

- 引擎模式：h-flow `[A(fw0,200) | sp1 | B(fw1) | sp2 | C(fw0,240)]` → 断言 A/B/C/sp1/sp2 rect
  链式正确；resize 容器后自动重排且链式保持。
- 拖拽模拟：向 sp1 发起 MouseDown/Move/Up（watcher 路径）→ B 宽变化（sp1 前段 + A 固定 →
  fw 转换）且 sp2 位置随链更新；onSplitterMoved ratio ∈[0,1] 且回调计数。
- v-flow 纵向：`[top | spv | bottom(fw1)]` 高度链式。
- JSON 解析用例（loadLayout 后 splitter 布局生效，不再卡死）。
- linked 自动模式（引擎外）：防重入 guard 后原用例（setRect 往返）不再死循环。
- CR20261205001：`test_cr_splitter_group_boundary` 覆盖组边界/外部 second 采样/退化/Priority/anchor stretch；CR3008 方向/统一跨度/显式 thickness；全量回归 96 OK。
### 8.9 手柄模式（无 linked、无引擎容器）

- Splitter 无 linked 面板时仍可作为"纯手柄"工作：无引擎容器 + 无 linked →
  拖拽仅移动自身矩形（clamp 在父容器范围内）+ 上报 `onSplitterMoved` ratio；
  布局由应用侧维护（CornerstoneDesigner 早期绕行方案的**正式支持**）。
- 三类模式互斥优先级（CR20261205001 更新）：**FlowEngine**（父 h-flow/v-flow）> **Manual**（absolute/无布局、anchor 组内无 anchor、三成员同跨轴-only）> **LayoutPriority**（其他 anchor/grid）；无 linked 时走手柄模式。所有模式拖拽均 1:1 跟手（delta 为“屏幕位移 ÷ 父复合 scale”的父局部逻辑位移，含根/视口缩放全链）。
- **CR20261127006 手柄模式公式**：`L = clamp(m_dragStartLocalPos + delta, 0, parentSize - thickness)`；
  `delta` 为从按下点起的累计逻辑位移。不得写成 `m_rect.left += delta`（累计量重复累加，
  会随 MouseMove 次数二次加速）。应用侧拖拽期间只维护两侧布局；若同步 Splitter 位置，
  必须与 ratio 一致（幂等校准），不要移动到冲突位置。
- **跟手换算修复（CR20261203008）**：`updateDrag` 的 delta 使用“屏幕位移 ÷ 父复合 scale”，
  Splitter 自身 scale 只影响绘制；非兄弟/链接未 attach 时降级手柄模式（F2）。

### 8.10 CR20261205001 组边界与布局参与模式

- **组边界**：`groupEdge = min(parentEdge, max(firstEdge, secondEdge))`；正常不重叠时等于 second 原右/下边界，apply 后 `second.right/bottom=groupEdge`，不再强制 parent 边缘；`groupEdge` 每次采样，不缓存。
- **模式**：`LinkedLayoutMode { Manual, FlowEngine, LayoutPriority }`；`getLinkedLayoutMode()` 动态读取 parent layout 与组内 anchor。
- **只读属性**：`linked-layout-mode` → `manual|flow|priority`（GetEnum；SetEnum 返回 0）。
- **anchor 扩展**：`stretch-x`（X/width 填满、Y/height 不变）用于横条跨轴；`stretch-y`（Y/height 填满、X/width 不变）用于竖条跨轴；schema 14→16。
- **模式行为**：Manual 组边界 linked；FlowEngine 保留 `updateEngineDrag`；LayoutPriority 禁用 linked 自动拉伸，`setSplitRatio` 只更新 ratio 读回、不 moved。
- **退化**：`groupEdge < thickness` 不 apply/不改几何；`origin+thickness>groupEdge` clamp origin 后 second.right=groupEdge。
- **测试**：`test_cr_splitter_group_boundary` 47/47、CR3008 73/73、全量回归 96 OK。

**文档版本**：v1.1（2026-08-28；CR20261205001 章节 2026-12-06 刷新）
