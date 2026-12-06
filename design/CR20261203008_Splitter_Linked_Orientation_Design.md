# CR20261203008 设计：Splitter linked 模式 orientation/live rect 不一致

> 状态：**v7 定稿：复核通过并实施（2026-12-05）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261203008（设计器 open / 引擎 open）
> 类型：bug（运行期属性缺口 + linked 几何 + 拖拽/键盘路径）
> 关联：CR20261203007（清空 linked）、CR20261111001（linked/engine 模式与光标）
> 评审输入：`Temp/CR20261203008_Splitter_Linked_Orientation_Design_评审意见.md` v6 复核（未通过；显式 thickness/链接顺序/T4 措辞待修正）
> 边界：本文档只做引擎分析/设计；v7 评审通过并收到实施指示后才改源码。设计器侧配合项在 CR 内由设计器实施。

## 1. 问题与根因

设计器 `Splitter testing.csd`：`orientation:"vertical"` + `first-linked:"panel_1"` + `second-linked:"panel_2"`：

- 预览（LayoutParser 重新推导 Splitter rect）正常；
- 设计画布重开后，`panel_2` 可对齐到 `panel_1` 右侧，但 Splitter 自身仍停在旧 y；点击面板后又被 Splitter 旧 y 拉回；
- 运行时 `SetEnum("orientation","vertical")` 不被支持（引擎只有 `horizontal` bool）；
- linked 模式对 live Splitter `SetRect(..., y=first.y, ...)` 后 `GetRect()` 仍返回旧 y；
- v2 实现后又发现：first 有非零 x/y 偏移时，second 右/下边界超出父容器。

源码核实（v2 已修复项不再重复）：

1. `Splitter::setBoolProperty("horizontal")` 存在，`setEnumProperty("orientation")` 原先不存在（v2 已补）；
2. `applySplitRatio` 原先只沿分割轴更新，**不维护跨轴几何**（v2 已补跨轴归一）；
3. `setRect` 的 `m_lastRect` 早退与 `applySplitRatio` 清空缓存交错（v2 已补立即生效/同步缓存）；
4. **v7 需要解决的根因（v3/v4/v5/v6 复核指出）**：可用跨度与拖拽路径不统一：
   - `applySplitRatio` 使用 `p->getDrawRect()`（全局物理域）+ `getScaleXX()`，与 `first->getRect()`（父局部逻辑域）混用；
   - `updateDrag` linked 分支自行计算：`maxL = drawRect.width/scale - minSecond - thickness + firstLeft`，并令 `second.width = drawRect.width/scale - thickness - (m_rect.left - firstLeft)`，代入后 `second.right = parentW + firstLeft`；
   - `endDrag` 用 `parentTotal = drawRect.width/scale - thickness`、`secondSize = parentTotal - firstSize`；
   - `handleKeyEvent` 用 `total = drawRect.width/scale - thickness` 计算 `ratioStep`；
   - `setSplitRatio` 用同一旧跨度反算实际 ratio；
5. 当 `avail < minFirst + minSecond` 时，`std::clamp(lo, hi)` 的 `lo > hi` 是未定义行为。

v4 复核（2026-12-05）核心通过，但指出两个实施前修正点（T14/T4）和三个非阻塞注意：

6. **T14 ratio 时序**：`updateDrag` 只更新 `m_rect`/first/second，不同步 `m_splitRatio`；MouseMove 期间 `GetFloat("ratio")` 仍是拖拽起点值，不能在拖动过程中断言 ratio 与实际一致；
7. **T4 orientation 跨轴**：仅调用 `SetEnum("orientation")` 时，`applySplitRatio` 仍取旧 `m_rect` 的跨轴（竖条 6×397 切横条后会按 6px 宽重排），first/second 跨轴尺寸和命中厚度会错；
8. 非阻塞注意：`updateDrag` 的 `delta` 除的是 Splitter 复合 scale（仅自身 scale=1 时等于父局部位移）；`span=0` 时 ratio 语义未明确；`origin > parentSize - thickness` 时 second.left 仍可能越界。

v5 复核（2026-12-05）未通过：T14/delta/origin/span=0 已通过，但 orientation 归一仍会缩小组：

9. **cross-axis 取 first 是旧方向的分割份额**：竖条时 `first.width` 只是左栏宽度；切横条后新跨轴 X 的整组宽度应为 `max(first.right,second.right) - min(first.left,second.left)`，约 `first.width + thickness + second.width`。v5 用 `first.width` 会把横条组缩到 80..718（parent 1280 时空出 562px）；反向横→竖用 `first.height` 同样缩掉高度。必须改为 **union**（或明确 parent 契约）；
10. **设计器 `alignSplitterLinkedLayout` 会覆盖引擎归一**：它同样 first-based，且只更新 splitter/second、不更新 first；方向行在 `SetBool` 后调用它，会用 first 份额 `SetRect` 覆盖引擎 union。必须改为“方向变更后不调用 align，由引擎 union 归一后从 live 回写模型”，或把 align 改成 union 并同步 first/second/splitter；
11. **T12b 绘制位置期望错误**：`getDrawRect().left = m_rect.left * parentScale + parentDraw.left`，Splitter 自身 scale 只放大宽高；parent scale=1、own scale=2、+100 时绘制位置只 +100，绘制宽度为 2×thickness，不是 +200。

非阻塞：`setOrientation` 在 `changed == false` 时仍重置自定义 thickness；`parentSize < thickness` 仍为无效退化；T4 命中测试需同时断言 axis 厚度与 union 跨轴长度。

结论：v6 必须把 orientation 归一改为 **union**，并明确设计器方向路径不再调用 first-based `alignSplitterLinkedLayout`；v6 同时修正 T12b 期望、`changed==false` 保留 thickness、T4 组尺寸/命中断言。T14/delta/origin/span=0 保持 v5。

v6 复核（2026-12-05）未通过：union、T12b、T4c(false) 已通过，但仍有三个阻断：

12. **changed==true 仍重置显式 thickness**：v6 只在 `changed==false` 早退；实际方向切换仍执行 `m_thickness = H/V` 默认。`Splitter testing.csd` 显式 `thickness=6`，横→竖会变成 `H=4`，union/axis/sync 把 Splitter rect 改成 4，而模型 `extended["thickness"]=6`，编辑器与预览/导出不一致；T4c 只测 `changed==false` 测不到；
13. **§4.11 SetBool → applyLink 不能保证 union 使用新链接**：方向变化时若 first/second 尚未 attach（新建/重建或同帧换方向+链接），`setOrientation` 在 `!m_first||!m_second` 返回，union 不发生；随后 applyLink 才挂链接，`setSecondControl` 按旧 `m_rect` apply，末尾 sync 写回旧跨轴；
14. **T4 措辞**：“切换前后组宽/组高保持”应为“**新跨轴组尺寸保持**”；轴向会按 parent available span 重算（竖条 1200×397 → 横条 1200×556），不能同时断言两个方向都保持。

结论：v7 必须补 **显式 thickness 标记**（`m_thicknessExplicit`）、用 **`m_orientationPending`** 解决链接未齐时的 union（设计器当前 SetBool→applyLink 顺序即可），并修正 T4 措辞；补 T4d（changed=true 保留 9）与 T4e（链接为空 + 同帧方向+链接）。

## 2. 目标与非目标

**目标**

1. 运行期支持 `orientation` enum：`vertical`/`horizontal`，与 JSON/parser 语义一致；`horizontal` bool 保留兼容（v2 已实现，v7 保持）；
2. linked 模式下 `setRect`/`applySplitRatio` 维护跨轴几何（v2 已实现，v7 保持）：
   - 竖条（m_orientation=true）：Splitter 与 first 同 top/height；second 在右侧，top/height 同 first；
   - 横条（false）：Splitter 与 first 同 left/width；second 在下方，left/width 同 first；
3. **统一可用跨度**：新增 `computeAvailableSpan()`，以父局部逻辑坐标返回 `origin/span/minFirst/minSecond`；
4. **所有 linked 路径复用**：`applySplitRatio`、`setSplitRatio` 反算、`updateDrag`、`endDrag`、`handleKeyEvent` 不再自行用 `getDrawRect()` 算跨度；
5. **安全 min 分配**：`span < minFirst + minSecond` 时降级为“第一侧优先保留 min，第二侧取剩余（可为 0）”，任何路径不出现 `lo > hi`；
6. **orientation 跨轴 union 归一**：`setOrientation` 在 linked 模式下先把 Splitter rect 的 cross-axis 设为 first/second 的 **union**（横条取 X 的 min-left/max-right，竖条取 Y 的 min-top/max-bottom），axis 尺寸为 `m_thickness`，再 apply；**只保证新跨轴组尺寸保持**（竖→横保组宽，横→竖保组高），轴向按 parent available span 重算；
7. **显式 thickness 保持**：新增 `m_thicknessExplicit`；`setThickness`/`SetFloat("thickness")` 置 true，`setOrientation` 仅在未显式时使用 H/V 默认，方向切换不丢模型 thickness；
8. **链接顺序无关**：新增 `m_orientationPending`；方向变化时 first/second 未齐则置 pending，`setFirstControl`/`setSecondControl`/`setLinkedControls` attach 后先 union 再 apply；设计器当前 `SetBool → applyLink` 顺序即可成立；方向变更后不再调用 first-based `alignSplitterLinkedLayout`，由 `syncModelsFromEngine()` 回写；详见 §4.11；
9. **拖拽 delta 用父 scale**：`updateDrag` 的屏幕位移除以父容器复合 scale 得到父局部逻辑 delta；Splitter 自身 scale 只影响绘制，不再影响拖拽换算；
10. **边界语义明确**：
   - `origin` 先夹取到 `[0, max(0, parentSize - thickness)]`，避免 `origin > parentSize - thickness` 时 second 越界；
   - `span == 0` 时 `m_splitRatio` 保持请求值（0..1），first/second 尺寸为 0，不除零；
11. `setOrientation` 在 `changed == false` 时直接返回，保留自定义 thickness/几何；
12. 设置 Splitter rect 后 `GetRect()` 立即反映，不被 `m_lastRect`/旧布局覆盖；
13. JSON 解析、无 linked 手柄模式、h-flow/v-flow 引擎模式不回归。

**非目标**

- 不改变 `horizontal` bool 的历史含义；
- 不改变引擎布局容器（isEngineManaged）模式；引擎模式仍走 `updateEngineDrag` 权重；
- 不增加 C ABI/Binding 函数（走通用属性 `SetEnum/GetEnum`）；
- 引擎仓库不改设计器源码；设计器侧方向路径按 §4.11 的配合项在 CR 内实施。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 新增 `computeAvailableSpan()`，统一局部域跨度 + 安全 min + 所有路径复用 | 一次修坐标域/拖拽/键盘/UB；局部 | **采用** |
| B. 只改 `applySplitRatio` | T9 `SetFloat(ratio)` 会过，但真实拖拽/键盘仍越界 | 不满足评审 |
| C. 只把 v3 的 `getDrawRect().right()` 改成 `getRect().width` | 修了 apply，拖拽/键盘仍是旧公式 | 不满足评审 |
| D. 要求 first/second 必须从父容器原点开始，设计器归一化 | 把约束推给宿主，外部布局仍会越界 | 不采用 |

## 4. 详细设计

### 4.1 orientation enum（v2 已实现，v7 保持）

```cpp
int Splitter::setEnumProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kOrientation) == 0) {
        if (!value) return 0;
        if (strcmp(value, PropertyNames::kOrientVertical) == 0)   { setOrientation(true);  return 1; }
        if (strcmp(value, PropertyNames::kOrientHorizontal) == 0) { setOrientation(false); return 1; }
        return 0;
    }
    return ControlImpl::setEnumProperty(prop, value);
}
int Splitter::getEnumProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kOrientation) == 0) {
        out = m_orientation ? PropertyNames::kOrientVertical : PropertyNames::kOrientHorizontal;
        return 1;
    }
    return ControlImpl::getEnumProperty(prop, out);
}
```

语义（设计器已确认并修正映射）：

- `m_orientation = true`：竖条 / 左右分栏 / JSON `orientation:"vertical"` / `horizontal:true`；
- `m_orientation = false`：横条 / 上下分行 / JSON `orientation:"horizontal"` / `horizontal:false`；
- `setBoolProperty("horizontal", v)` → `setOrientation(v != 0)`，两者读写同一状态。

### 4.1.1 setOrientation 跨轴 union 归一 + pending

仅调用 `SetEnum/SetBool` 时，`m_rect` 还是旧方向的形状（例如竖条 `6×397`），直接 apply 会把旧厚度当成新方向的跨轴尺寸。linked 模式下先用 first/second 的 **union** 归一 Splitter rect，再 apply；若方向变化时链接尚未 attach，则置 pending，等 second attach 后先 union 再 apply：

```cpp
// Splitter.h
bool m_thicknessExplicit = false;
bool m_orientationPending = false;   // SetEnum 时链接未齐，等 attach 后 union

void Splitter::setThickness(float px) {
    m_thickness = px;
    m_thicknessExplicit = true;      // SetFloat("thickness")/Builder 均走这里
}

void Splitter::normalizeOrientationUnion() {
    const SRect fr = m_first->getRect();
    const SRect sr = m_second->getRect();
    if (m_orientation) {             // 竖条：Y 为 cross-axis，X 为 axis
        const float top = std::min(fr.top, sr.top);
        const float bottom = std::max(fr.top + fr.height, sr.top + sr.height);
        m_rect.top = top;
        m_rect.height = std::max(0.0f, bottom - top);   // union 高度
        m_rect.width = m_thickness;
    } else {                         // 横条：X 为 cross-axis，Y 为 axis
        const float left = std::min(fr.left, sr.left);
        const float right = std::max(fr.left + fr.width, sr.left + sr.width);
        m_rect.left = left;
        m_rect.width = std::max(0.0f, right - left);    // union 宽度
        m_rect.height = m_thickness;
    }
    m_lastRect = m_rect;
}

bool Splitter::consumePendingOrientation() {
    if (!m_orientationPending) return false;
    Control* p = getParent();
    if (!p || !m_first || !m_second || isEngineManaged()) return false;
    if (m_first->getParent() != p || m_second->getParent() != p) return false;
    m_orientationPending = false;
    normalizeOrientationUnion();
    applySplitRatio(m_splitRatio);
    return true;
}

void Splitter::setOrientation(bool horizontal) {
    const bool changed = (m_orientation != horizontal);
    if (!changed) return;            // 保留自定义 thickness/几何
    m_orientation = horizontal;
    if (!m_thicknessExplicit)        // 显式 thickness 不被方向切换重置
        m_thickness = horizontal ? ConstDef::SPLITTER_THICKNESS_H
                                 : ConstDef::SPLITTER_THICKNESS_V;
    if (isEngineManaged()) { m_orientationPending = false; return; }

    Control* p = getParent();
    if (m_first && m_second && p &&
        m_first->getParent() == p && m_second->getParent() == p) {
        m_orientationPending = false;
        normalizeOrientationUnion();
        applySplitRatio(m_splitRatio);
    } else {
        m_orientationPending = true; // 链接未齐：等 attach 后 union
    }
}

void Splitter::setFirstControl(shared_ptr<Control> first) {
    m_firstWeak = first; m_first = first.get();
    consumePendingOrientation();
}

void Splitter::setSecondControl(shared_ptr<Control> second) {
    m_secondWeak = second; m_second = second.get();
    if (!consumePendingOrientation() && m_first && m_second)
        applySplitRatio(m_splitRatio);
}

void Splitter::setLinkedControls(shared_ptr<Control> first, shared_ptr<Control> second) {
    m_firstWeak = first; m_secondWeak = second;
    m_first = first.get(); m_second = second.get();
    if (!consumePendingOrientation())
        applySplitRatio(m_splitRatio);
}
```

说明：

- **显式 thickness**：`m_thicknessExplicit=false` 时方向切换才使用默认（`m_orientation=true`→`SPLITTER_THICKNESS_H=4`，`false`→`SPLITTER_THICKNESS_V=6`）；`setThickness`/`SetFloat("thickness")`/`SplitterBuilder::setThickness` 置 true（Builder 改为调用 `setThickness`，不再直接写 `m_thickness`），`Splitter testing.csd` 的 `thickness=6` 横→竖仍为 6；T4d 覆盖；
- **pending 解决链接顺序**：`SetEnum` 时 first/second 未齐 → 只改方向/thickness 并置 `m_orientationPending`；`setFirstControl`/`setSecondControl`/`setLinkedControls` attach 后 `consumePendingOrientation()` 先 union 再 apply。因此设计器当前 `SetBool → applyLink` 顺序即可保证 union 使用新面板；T4e 覆盖；
- **union 语义**：竖条→横条时新组宽 = `max(first.right, second.right) - min(first.left, second.left)`，相邻布局下约 `first.width + thickness + second.width`；例 `first 80..718、second 724..1280` 归一为 `left=80, width=1200`，而不是 v6 的 `width=638`；横条→竖条同理保留组高；
- **新跨轴尺寸保持，轴向重算**：竖条 1200×397 → 横条 1200×554（parentH=720、first.top=160、thickness=6；轴向由 parent available span/ratio 重算），因此只说“新跨轴组尺寸保持”，不说两个方向都保持；
- axis 位置（竖条的 `left`、横条的 `top`）仍由 `applySplitRatio` 按 span/ratio 计算；
- union 基于 first/second 当前 live rect；超出 parent 属无效布局（本设计不裁剪 union，以保证组尺寸不被二次缩小）；
- `changed == false` 直接返回，不再重置 thickness/几何；
- 无 linked / 非兄弟 / 引擎模式：只改方向和厚度，不归一 rect；`pending` 在链接 attach 且同父时消费；
- pending 期间 `setRect` 只更新 Splitter 自身 rect；链接 attach 后的 union 仍以 first/second 为准，调用方若要显式跨轴应在消费后 `SetRect`；
- **设计器方向路径不得再调用 first-based `alignSplitterLinkedLayout`**；方向+链接同帧可由引擎 pending 处理，详见 §4.11。

### 4.2 坐标域契约

**统一使用父局部逻辑坐标**：

- `p->getRect().width/height`：父容器局部逻辑尺寸；
- `first->getRect().left/top/width/height`、`second->getRect()`、Splitter 自身 `m_rect`：同一父局部逻辑域；
- `m_thickness`、`m_minFirst`、`m_minSecond` 均按父局部逻辑单位参与计算，**不再乘 `getScaleXX/YY()`**；
- 布局计算中**不使用** `getDrawRect()` 的绝对坐标，也不做“全局域 - 局部域”的混合运算；
- 拖拽 delta：屏幕位移 ÷ **父容器复合 scale** 得到父局部逻辑位移；Splitter 自身 scale 只影响自身绘制，不参与 delta 换算（T12b 覆盖自身 scale≠1）。

linked 契约：first/second 必须与 Splitter 同父（Parser/设计器均按该方式链接）。helper 对非兄弟返回 `false`：apply/键盘不做跨父布局；拖拽降级为手柄模式（只移动 Splitter 并上报 ratio，保持 F2 跨视口续拖行为）。这样不会因 `getRect()` 与 `getDrawRect()` 混用而越界，也不引入跨父尺寸换算。

### 4.3 统一跨度 helper

`Splitter.h` 新增私有声明：

```cpp
bool computeAvailableSpan(float& origin, float& span,
                          float& minFirst, float& minSecond);
```

实现（`Splitter.cpp`）：

```cpp
bool Splitter::computeAvailableSpan(float& origin, float& span,
                                    float& minFirst, float& minSecond) {
    Control* p = getParent();
    if (!p || !m_first || !m_second) return false;
    if (m_first->getParent() != p || m_second->getParent() != p) return false;

    // first 起点与 parent 尺寸同为父局部逻辑单位
    float rawOrigin = m_orientation ? m_first->getRect().left : m_first->getRect().top;
    const float parentSize = m_orientation ? p->getRect().width
                                           : p->getRect().height;
    // 无效 first 偏移（<0 或 > parentSize-thickness）夹取到父内，保证 second 不越界；
    // parentSize < thickness 属无效退化布局（span=0，尺寸 0）。
    const float maxOrigin = std::max(0.0f, parentSize - m_thickness);
    origin = std::clamp(rawOrigin, 0.0f, maxOrigin);
    span = std::max(0.0f, parentSize - origin - m_thickness);

    // 安全 min：第一侧优先保留，第二侧取剩余（可为 0）；保证 minFirst + minSecond <= span
    minFirst = std::clamp(m_minFirst, 0.0f, span);
    minSecond = std::clamp(m_minSecond, 0.0f, span - minFirst);
    return true;
}
```

不变式：

- `origin = clamp(first.left/top, 0, max(0, parentSize - m_thickness))`；
- 竖条：`first.left = origin`，`second.left = origin + firstSize + m_thickness`，`second.right = parent.width`（`parentSize >= m_thickness` 时）；
- 横条：`first.top = origin`，`second.top = origin + firstSize + m_thickness`，`second.bottom = parent.height`（`parentSize >= m_thickness` 时）；
- `span >= 0`，`minFirst >= 0`，`minSecond >= 0`，`minFirst + minSecond <= span`；
- `span == 0` 时两侧尺寸均为 0，不崩溃；`m_splitRatio` 保持请求值（见 §4.5）；
- `parentSize < m_thickness` 为无效退化布局：span=0、尺寸 0，不承诺 second 边界（不属正常 linked 场景）。

### 4.4 applySplitRatio

```cpp
void Splitter::applySplitRatio(float ratio) {
    if (m_applyingRatio) return;
    m_applyingRatio = true;

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) {
        m_applyingRatio = false;
        return;
    }

    const float r = std::clamp(ratio, 0.0f, 1.0f);
    // minF + minS <= span；上界再取 max 防御浮点舍入，保证 lo <= hi，无 UB
    const float hi = std::max(minF, span - minS);
    const float firstSize  = std::clamp(span * r, minF, hi);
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
```

要点：

- `firstSize + m_thickness + secondSize == span + m_thickness`，second 右/下边界恰好落在父边界；
- 不再除以 scale；first/second 的尺寸就是父局部逻辑尺寸；
- `m_applyingRatio` 在 helper 失败时也复位。

### 4.5 setSplitRatio 反算

```cpp
void Splitter::setSplitRatio(float ratio) {
    float oldRatio = m_splitRatio;
    m_splitRatio = std::clamp(ratio, 0.0f, 1.0f);
    if (m_first && m_second) {
        applySplitRatio(m_splitRatio);

        float origin, span, minF, minS;
        if (computeAvailableSpan(origin, span, minF, minS) && span > 0.0f) {
            float actual = m_orientation ? m_first->getRect().width
                                         : m_first->getRect().height;
            m_splitRatio = std::clamp(actual / span, 0.0f, 1.0f);
        }
    }
    if (m_splitRatio != oldRatio) {
        if (m_onSplitterMoved)
            m_onSplitterMoved(std::static_pointer_cast<Splitter>(shared_from_this()), m_splitRatio);
        fireCCallback(PropertyNames::kEventMoved, CCallbackData::Float, &m_splitRatio);
    }
}
```

- 反算使用同一 `span`，不再用 `drawRect/scale - thickness`；
- min 降级导致实际比例偏离请求值时，`m_splitRatio` 反映真实布局；
- `span == 0` 时无法从几何反算 ratio：`m_splitRatio` **保持请求值**（0..1），first/second 尺寸为 0；父容器恢复可用跨度后，下一次 apply 仍按该请求值布局。

### 4.6 updateDrag（linked 分支）

```cpp
Control* p = getParent();
if (!p) return;
float ps = m_orientation ? p->getScaleXX() : p->getScaleYY();
if (ps <= 0.0f) ps = 1.0f;
float delta = m_orientation
    ? (mousePos.x - m_dragStartMousePos.x) / ps
    : (mousePos.y - m_dragStartMousePos.y) / ps;

float origin, span, minF, minS;
if (!m_first || !m_second ||
    !computeAvailableSpan(origin, span, minF, minS)) {
    // 手柄模式 / 链接未同父：沿用现有手柄分支，移动自身 + 上报 ratio（F2 跨视口续拖）
    moveHandleOnly(delta);
    return;
}
if (span <= 0.0f) return;

float newPos = std::clamp(m_dragStartLocalPos + delta,
                          origin + minF,
                          origin + std::max(minF, span - minS));   // lo <= hi
float firstSize  = newPos - origin;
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
```

- `delta` 由“鼠标屏幕位移 ÷ 父容器复合 scale”得到，不再用 `mapViewportToCanvas`（后者除的是 Splitter 复合 scale，自身 scale≠1 时会偏小/偏大）；
- 该 delta 计算位于 `updateDrag` 顶部，引擎/手柄/linked 三种模式共用；`m_dragStartMousePos` 与 `mousePos` 都是视口/绘制坐标，差值即物理位移，除以父 scale 得父局部逻辑位移；
- **`updateDrag` 只更新 `m_rect`/first/second，不更新 `m_splitRatio`**；MouseMove 期间 `GetFloat("ratio")` 保持拖拽起点值，`moved` 只在 `endDrag` 触发（T14 时序契约）；
- 不再出现 `parentW + firstLeft`；
- 拖拽过程跨轴与 apply 一致（竖条 top/height、横条 left/width 取 Splitter rect）；
- 链接未 attach / 非兄弟时降级手柄模式（只移动 Splitter、上报 ratio），保持 `test_multiviewport` F2 跨视口续拖；apply/键盘仍不做跨父布局。

### 4.7 endDrag

```cpp
if (!m_first || !m_second) { finishCursor(); return; }

float origin, span, minF, minS;
if (!computeAvailableSpan(origin, span, minF, minS)) { finishCursor(); return; }

float firstSize = m_orientation ? (m_rect.left - origin)
                                : (m_rect.top  - origin);
firstSize = std::clamp(firstSize, minF, std::max(minF, span - minS));

float candidate = (span > 0.0f) ? std::clamp(firstSize / span, 0.0f, 1.0f)
                                : m_splitRatio;
setSplitRatio(candidate);   // 复用 apply + 实际 ratio 反算；moved 事件仍只在此触发
finishCursor();
```

- 删除 `parentTotal = drawRect/scale - thickness` 与独立的 `secondSize` 计算；
- 释放后几何与拖拽/apply 完全一致，设计器 `syncModelsFromEngine()` 不会拿到超宽值。

### 4.8 handleKeyEvent

```cpp
float origin, span, minF, minS;
if (!computeAvailableSpan(origin, span, minF, minS) || span <= 0.0f) return;
float ratioStep = step / span;   // step 已是局部逻辑单位
```

- Left/Right/Up/Down/Home 继续调用 `setSplitRatio`；
- min 限制由 `applySplitRatio` 统一处理，不再手算上下界。

### 4.9 setRect / 跨轴

```cpp
void Splitter::setRect(SRect rect) {
    if (rect == m_lastRect && !(m_first && m_second)) return;
    ControlImpl::setRect(rect);
    m_lastRect = rect;
    if (!isEngineManaged() && m_first && m_second) applySplitRatio(m_splitRatio);
}
```

- linked 模式下即使 rect 与缓存相同也重新归一跨轴；
- `m_applyingRatio` 防递归；`applySplitRatio` 结束后 `m_lastRect = m_rect`；
- 设计器 `SetRect(..., y=first.y, ...)` 后 `m_rect.top` 立即生效，apply 统一 first/second 跨轴并只改分割轴坐标。

### 4.10 与 JSON/引擎模式

- Parser 已按 orientation + first/second 推导 Splitter rect，本 CR 不改；
- `isEngineManaged()`（父 Panel 有 layoutEngine）仍走 `updateEngineDrag` 权重，不调用 `computeAvailableSpan`；
- 无 linked 时 `setRect` 只更新自身 rect，手柄模式不受影响；
- `setOrientation` 变更时 linked 模式先按 union 归一 Splitter rect（§4.1.1）再 apply；设计器方向路径不再调用 first-based align（§4.11）。

### 4.11 设计器侧配合（CR 内，设计器实施）

引擎 union 归一后，设计器必须避免再用 first-based `alignSplitterLinkedLayout` 覆盖：

1. **方向属性行**（`splitterOrient` 分支）：循环内 `SetBool(kHorizontal, ...)` 并更新模型 `extended["orientation"]`，**不再调用 `alignSplitterLinkedLayout(id)`**；循环结束后统一 `syncModelsFromEngine()`（或定向回写 first/second/splitter 三个模型 rect）；
2. **`applyModelToEngine`**：在 `SetBool` 前读旧 `kHorizontal` 判断 orientation 是否变化；若变化，**保持现有 `SetBool → applyLink` 顺序**（引擎 `m_orientationPending` 会在 second attach 后先 union 再 apply），末尾 `syncModelsFromEngine()`；整个方向变化分支**不调用 `alignSplitterLinkedLayout`**；若未变化，保留现有链接对齐路径；
3. **链接为空 + 同帧改方向+链接**：T4e 按“链接为空 → SetEnum（pending）→ SetPtr first/second”顺序验证；设计器自测同样覆盖该顺序，避免 `setOrientation` 早退后由 `setSecondControl` 用旧 m_rect apply；
4. **其他 align 调用**（链接选择行、SetPtr 后、拖拽收尾等）保持不变：这些是“以 first 为锚点”的链接对齐，不是方向切换；
5. **理由**：`alignSplitterLinkedLayout` 是 first-based（splitter/second 取 first 的份额），会把引擎 union 组宽/组高覆盖回 first 份额；方向路径必须让引擎 union 结果成为模型/画布最终值；
6. 设计器自测补两条：①竖条 first 80..718、second 724..1280、parent 1280，方向行切横条后 group 仍为 80..1280，`syncModelsFromEngine` 后 first/second/splitter 模型 rect 与 live 一致；②链接为空时同帧方向+链接（SetBool→SetPtr），union 基于新面板。
7. **旧链接被替换 + 同帧方向**：若旧 first/second 已齐，`setOrientation` 会直接 union 旧面板；设计器应先 `SetPtr` 新面板再 `SetBool`（替换链接与方向同帧时），或在替换后再次触发 `SetEnum/SetRect`。实际方向行/链接行分开操作，风险低；T4e 只覆盖“链接为空”场景。

## 5. 测试计划

新增/扩展 `test_cr_splitter_linked_orientation.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | `SetEnum("orientation","vertical")` | GetEnum 返回 vertical；等价 `SetBool("horizontal",1)` |
| T2 | vertical linked：SetRect(y=first.y) | GetRect y 立即生效；first/second top/height 与 Splitter 一致；second 在右侧 |
| T3 | horizontal linked：SetRect(x=first.x) | GetRect x 生效；left/width 一致；second 在下方 |
| T4 | `SetEnum` 单独切换（不 SetRect） | 新方向 axis 尺寸 == `getThickness()`；cross-axis 为 first/second union；**新跨轴组尺寸保持**（竖→横只保组宽，横→竖只保组高；轴向按 parent span 重算）；first/second 跨轴一致；命中 axis 厚度与 union 长度；随后 `SetRect` 仍可覆盖跨轴 |
| T4c | 同方向 `SetEnum` + 自定义 thickness | `changed==false`；`getThickness()` 保持自定义值，不被重置 |
| T4d | 自定义 thickness + 切换方向 | `setThickness(9)` 后 `SetEnum` 反向（changed=true）；`getThickness()==9`，且 splitter axis 尺寸==9（不再被 H/V 默认覆盖） |
| T4e | 链接为空 + 同帧方向+链接（SetEnum→attach） | 先 `SetEnum(horizontal)` 置 pending，再 `SetPtr(first/second)` attach；second attach 时先 union 再 apply；组宽保持；不出现旧 m_rect 跨轴 |
| T5 | 设置比例 | 只改轴尺寸；跨轴保持；moved 事件一次 |
| T6 | 无 linked / flow 容器 | 不自动联动；引擎模式不回归 |
| T7 | JSON 解析 `orientation:"vertical"` | 与运行期 enum 同语义；strict PASS |
| T8 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED |
| T9 | 竖条非零偏移：first.x=80、parent 1280×400、thickness=6、ratio=0.5 | first.width=597、second.width=597、second.right=1280；不超出父容器 |
| T10 | 横条非零偏移：first.y=60、parent 800×800、thickness=6、ratio=0.5 | first.height=367、second.height=367、second.bottom=800 |
| T11 | 父容器非零偏移：root 内 parent at (80,60)，first.x=40、first.y=20（横/竖各一组） | second 右/下边界等于 parent 右/下边界；用 `getDrawRect()` 校验全局也等于 parent draw 边界 |
| T12 | scale=2：parent 局部 640×400、scale=2，first.x=40、thickness=6；设置 ratio 后真实拖拽 +100 屏幕像素 | 屏幕位移换算为 +50 逻辑；second.right 始终=640（局部）/1280（绘制）；不越界 |
| T12b | Splitter 自身 scale=2、parent scale=1；真实拖拽 +100 屏幕像素 | delta 用父 scale（=1），splitter 局部位置 +100、绘制位置也 +100；绘制宽度=2×局部宽度（2×thickness）；second.right 始终=parent.width；不越界 |
| T13 | min 超跨度：span=194、minFirst=minSecond=120 | first=120、second=74、second.right=200；不崩溃、不出现负宽；span=44 时 first=44、second=0 |
| T13b | `span=0`：parent.width=thickness，请求 ratio=0.75 | first/second 尺寸=0；`GetFloat("ratio")==0.75`；不除零、不崩溃 |
| T13c | origin 越界：parent.width=200、first.x=250、thickness=6 | origin 夹取到 194；span=0；first.left=194、second.left=200、宽度 0；second.right=200，不越界 |
| T14a | 真实鼠标拖拽：first.x=80、parent 1280、thickness=6；MouseDown→Move(+25/+50)→MouseUp | Move 期间 geometry 逐步更新、`GetFloat("ratio")` 保持起点值、moved 计数=0；MouseUp 后 ratio==first.width/span、moved 计数=1；second.right 始终=1280 |
| T14b | 键盘：T14a 后 Right/Left（5）、Shift+Right（1） | 每次 KeyDown 后 ratio 立即==first.width/span、moved 计数递增；second.right 始终=1280 |
| T15 | 回归 | `test_cr_splitter_handle_drag` 12/12、`test_cr_splitter_clear_links` 10/10、`test_multiviewport` F2 跨视口续拖、全量回归无 FAILED |

补充：

- T11/T12 同时断言 `second->getDrawRect().left + width <= parent->getDrawRect().left + parent->getDrawRect().width + 1e-3`，覆盖“全局域 - 局部域”混用；
- **T4 契约（union）**：先只 `SetEnum`（不 SetRect），验证 §4.1.1 的引擎 union 归一：
  - 竖→横前记录 `gL=min(first.left,second.left)`、`gR=max(first.right,second.right)`、`gW=gR-gL`；切换后断言 `splitter.left==gL`、`splitter.width==gW`、`splitter.height==getThickness()`，first/second 的 `left/width` 也等于 `gL/gW`，即**新跨轴（X）组宽保持**。夹具可用 `first.x=80、parent.width=1280、thickness=6、ratio=638/1194` 得到 first 80..718、second 724..1280（或任意 group=80..1280 的分布），断言 `gW==1200`，不是 638；轴向高度按 parent available span 重算（例 parentH=720、first.top=160、thickness=6 → 1200×554），不断言组高保持；
  - 横→竖前记录 `gT=min(first.top,second.top)`、`gB=max(first.bottom,second.bottom)`、`gH=gB-gT`；切换后断言 `splitter.top==gT`、`splitter.height==gH`、`splitter.width==getThickness()`，first/second 的 `top/height` 也等于 `gT/gH`，即**新跨轴（Y）组高保持**；轴向宽度按 parent span 重算，不断言组宽保持；
  - 命中测试同时断言 axis 厚度与 union 跨轴长度：条中心 `isContainsPoint` 为 true；沿 axis 向外 1px 为 false；沿 cross-axis 超出 `gL/gR`（或 `gT/gB`）为 false；
  - 再用 `SetRect` 覆盖跨轴，验证宿主显式 rect 优先级；设计器方向行不再调用 first-based align，见 §4.11；
- **T4c**：先 `setThickness(9)`，再对当前方向调用 `SetEnum`（`changed==false`）；断言 `getThickness()==9`，验证 v5 的“同方向重置 thickness”已修；
- **T4d**：先 `setThickness(9)`，再切到相反方向（`changed==true`）；断言 `getThickness()==9`，且 Splitter axis 尺寸（横条 height / 竖条 width）==9；验证 `m_thicknessExplicit`，避免 `Splitter testing.csd` 的 6 被 H/V 默认覆盖；
- **T4e**：创建 Splitter 时 first/second 为空；先 `SetEnum("orientation","horizontal")`（置 pending），再 `SetPtr(first/second)` attach，second attach 时 union+apply；断言 union 基于新面板的 group width（80..1280/1200），不出现旧 `m_rect` 跨轴；对应 §4.11 的 `SetBool→SetPtr` 顺序；
- **T14 时序契约**：`updateDrag` 不同步 `m_splitRatio`，因此 MouseMove 期间只断言 geometry 与 `second.right`，并断言 ratio 仍为起点值、moved 未触发；MouseUp 后才断言 ratio==first.width/span、moved 触发一次；键盘每个 KeyDown 走 `setSplitRatio`，ratio 立即更新，可在每次按键后断言；
- T14a 的鼠标事件使用 `handleEvent(MouseDown/Move/Up)` 走真实 `updateDrag/endDrag`，不只调用 `setSplitRatio`；
- 键盘事件通过 `setFocused(true)` + `KeyDown` 走 `handleKeyEvent`；
- T12b 的 `Handle` 用 `Splitter(parent, rect, 2.0f, 2.0f)` 构造，父容器 scale=1；拖拽后断言局部位置 +100、绘制位置 +100（`getDrawRect().left` 只受 parent scale 影响）、绘制宽度=2×局部宽度（`m_rect.width`/thickness）；旧 v5 的“绘制 +200”错误期望已修正。

## 6. 风险与处理

| 风险 | 处理 |
|---|---|
| 坐标域再次混用 | 统一 helper 只返回父局部逻辑量；布局路径禁止 `getDrawRect()` 绝对坐标；T11/T12 覆盖 |
| 拖拽/键盘漏改 | `updateDrag`/`endDrag`/`handleKeyEvent` 全部调用 helper；T14a/T14b 走真实事件 |
| `avail < minFirst + minSecond` UB | helper 先安全收缩 min；第二侧可为 0；T13 覆盖 |
| 零跨度/零父尺寸 | `span = max(0, ...)`；`span <= 0` 时 apply 产出 0 宽，不除零、不崩溃；ratio 保持请求值（T13b） |
| origin 越界 | helper 将 origin 夹取到 `[0, parentSize-thickness]`；first 被归一进父内，second 不越界（T13c） |
| orientation 切换仍用旧 m_rect | `setOrientation` 先按新方向 union 归一 axis/cross-axis（横条 X union、竖条 Y union），再 apply；只保证新跨轴组尺寸，轴向按 span 重算；T4 单独 `SetEnum` 覆盖 |
| cross-axis 用 first 份额导致组缩小 | 明确改为 first/second union；T4 夹具 80..718 + 724..1280 断言组宽 1200，不是 638 |
| 显式 thickness 被方向切换重置 | 新增 `m_thicknessExplicit`；`setThickness`/Builder/SetFloat 置 true，方向切换仅在未显式时用 H/V 默认；T4d 断言 9 保留 |
| 链接为空 + 同帧换方向+链接 | 新增 `m_orientationPending`：SetEnum 时链接未齐只置 pending，`setSecondControl`/`setLinkedControls` attach 后先 union 再 apply；T4e 覆盖 `SetBool→SetPtr` 顺序 |
| 设计器 first-based align 覆盖 union | 方向路径不再调用 `alignSplitterLinkedLayout`；引擎 union 后 `syncModelsFromEngine()` 回写三个模型（§4.11）；T4 覆盖引擎侧，设计器自测覆盖方向行 |
| delta 被 Splitter 自身 scale 影响 | delta 改为除以父复合 scale；Splitter 自身 scale 只影响绘制；T12b 覆盖 |
| first/second 非兄弟/未 attach | helper 返回 false：apply/键盘不做跨父布局；拖拽降级手柄模式（移动自身 + ratio），保持 F2 跨视口续拖；正常同父路径不受影响 |
| 释放后事件重复 | `endDrag` 委托 `setSplitRatio`，沿用“ratio 变化才触发 moved”；T14a 断言 Move 期间 moved=0 |
| 旧 linked 视觉变化 | first 偏移场景本来就是越界 bug；正常 from-origin 布局结果不变；回归测试 |
| 引擎模式被误联动 | `isEngineManaged()` 早退保持，`updateEngineDrag` 不动 |

## 7. 评审关注点

1. **显式 thickness（v6 复核阻断）**：新增 `m_thicknessExplicit`；`setThickness`/Builder/`SetFloat("thickness")` 置 true，`setOrientation` 仅在未显式时用 H/V 默认；T4d 断言 `thickness=9` 切换后仍为 9 且 axis=9；
2. **方向+链接顺序（v6 复核阻断）**：新增 `m_orientationPending`：SetEnum 时链接未齐只置 pending，`setSecondControl`/`setLinkedControls` attach 后先 union 再 apply；设计器当前 `SetBool → applyLink` 顺序即可，T4e 覆盖；§4.11 已同步；
3. **T4 措辞（v6 复核）**：只承诺“新跨轴组尺寸保持”（竖→横保组宽、横→竖保组高）；轴向按 parent available span 重算，不能同时断言组宽/组高都不变；
4. **v6 已通过项保持**：orientation union、T12b（位置 +100/宽度 2×）、T4c（changed=false 保留 thickness）不变；
5. **v5 已通过项保持**：T14 时序、delta 父 scale、origin 夹取、span=0 ratio 语义不变。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-04 | 初版：orientation enum + linked 跨轴归一 + setRect 立即生效；指出验收文字与现有语义冲突；测试 T1~T8；待评审 |
| v2 | 2026-12-04 | 复核通过（设计器确认 vertical=竖条=horizontal:true）；实施 enum/跨轴/setRect/m_lastRect；测试 17/17 |
| v3 | 2026-12-05 | 追加非零 first 偏移：可用跨度改为 `parent.right/bottom - first.left/top - thickness`；补 T9/T10；待复核 |
| v4 | 2026-12-05 | v3 复核未通过：统一父局部逻辑坐标；新增 `computeAvailableSpan()` 并让 apply/ratio/拖拽/键盘全部复用；安全 min 降级；补 T11~T14（父偏移、scale=2、min 超跨度、真实拖拽/键盘）；待复核 |
| v5 | 2026-12-05 | v4 复核核心通过；实施前修正：①T14 改为 MouseUp/键盘后断言 ratio，MouseMove 期间保持起点值且 moved=0；②`setOrientation` 先归一 Splitter rect（axis=thickness，cross-axis 取 first）再 apply，T4 补 SetEnum 单独/SetRect 覆盖/命中断言；非阻塞项：delta 改用父 scale、origin 夹取、span=0 ratio 保持请求值，补 T12b/T13b/T13c；待复核 |
| v6 | 2026-12-05 | v5 复核未通过：①orientation cross-axis 改为 first/second **union**（组宽/组高保持；例 80..718+724..1280→80..1280/1200），T4 补组尺寸与命中；②设计器方向路径不再调用 first-based `alignSplitterLinkedLayout`，改为引擎 union 后 `syncModelsFromEngine()` 回写三个模型（§4.11）；③T12b 绘制位置期望修正为 +100、绘制宽度 2×；④`changed==false` 保留自定义 thickness（T4c）。v5 的 T14/delta/origin/span=0 保持 |
| v7 | 2026-12-05 | 复核通过并实施：①`m_thicknessExplicit`（changed=true 保留显式 thickness，T4d）；②`m_orientationPending`（SetEnum 链接未齐时 pending，attach 后先 union 再 apply；T4e；链接先于 parent 时 setParent 补 consume，T4g）；③T4 措辞改为“新跨轴组尺寸保持”；④统一跨度/拖拽/键盘/endDrag 复用 helper；非兄弟拖拽降级手柄模式（F2）。测试 73/73；全量回归 94 OK / 0 FAILED |
