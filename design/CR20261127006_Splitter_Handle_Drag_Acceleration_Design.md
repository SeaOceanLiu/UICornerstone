# CR20261127006 设计：Splitter 手柄模式拖动加速（累计位移重复累加）

> 状态：**v2 已实施并交付（2026-11-28）· 引擎 closed**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261127006（设计器 open / 引擎 closed）
> 类型：bug（拖动坐标基准错误）
> 评审：`CornerstoneDesigner/Temp/CR20261127006_设计评审意见_2026-11-27.md`（方案 A 通过；补 T13~T15 与文档契约）
> 复现：设计器属性面板标签列分界使用 Splitter 手柄模式，拖动约 2 倍且随 MouseMove 数增加
> 边界：本文档只做引擎设计；设计器侧移除 `DragPropSplitter` 临时补偿由设计器会话完成。

## 1. 问题与根因

### 1.1 现象

- 无 linked 面板、父容器无布局引擎时，Splitter 进入“手柄模式”：拖动自身矩形并上报 `ratio`，布局由应用侧维护（`design/Splitter_Design.md` §8.9）。
- 设计器属性面板标签列分界使用该模式：实际拖动时分割条比鼠标快，约 2 倍，并随鼠标事件数增加而加剧。
- 设计器临时规避：不使用 `moved` 的 ratio，改为 App 每帧轮询鼠标位置，按“起点 + 当前鼠标 − 起点鼠标”换算；已 1:1 跟手。

### 1.2 根因（源码证据）

| 项 | 现状 | 依据 |
|---|---|---|
| 拖拽起点记录 | `startDrag` 已记录 `m_dragStartLocalPos = m_orientation ? m_rect.left : m_rect.top` | `src/Splitter.cpp:374-388` |
| 位移计算 | `delta = mapViewportToCanvas(mousePos) - mapViewportToCanvas(m_dragStartMousePos)`，为**从按下点起的累计位移** | `src/Splitter.cpp:393-401` |
| 手柄模式应用 | `m_rect.left = clamp(m_rect.left + delta, ...)` / `m_rect.top += delta`——把累计位移反复加到**当前**位置 | `src/Splitter.cpp:413-422` |
| linked 自动模式 | `rawNewPos = m_dragStartLocalPos + delta`，基于起点（正确） | `src/Splitter.cpp:443` 起 |
| 引擎模式 | `m_dragStartSegW + deltaLogic`，基于起点（正确） | `src/Splitter.cpp:283`、`:291`、`:298` |

数学表达：按下位置 `L0`，第 `i` 次 MouseMove 的累计位移 `d_i`（`d_i = Σ step`）。

- 正确：`L_i = L0 + d_i`；
- 现状：`L_i = L_{i-1} + d_i = L0 + d_1 + ... + d_i`，呈二次累加；
- 单次 MouseMove（现有测试）时 `d_1` 正确，因此 `testSplitterHandleMode` 的单步用例未能暴露。

### 1.3 次生确认

- `updateEngineDrag` 已使用“起始段宽 + 累计 delta”，无同类问题。
- linked 自动模式已使用 `m_dragStartLocalPos + delta`，无同类问题。
- 仅手柄模式分支不一致；修复不应改变 linked/引擎模式。

## 2. 目标与非目标

### 2.1 目标

1. 手柄模式拖动 1:1 跟随鼠标；多次 MouseMove、快/慢拖动结果一致。
2. 水平/垂直方向均正确；缩放/DPI/视口缩放下仍 1:1。
3. 父容器边界钳制正确（左/上 0，右/下 `parentSize - thickness`）。
4. `onSplitterMoved`/`moved` 事件 ratio 正确（中心点 / 父宽高）。
5. linked 自动模式、引擎模式、键盘/双击行为不回归。
6. 三后端一致；不新增属性/API/schema。

### 2.2 非目标

- 不改变手柄模式“仅移动自身 + 应用侧布局”的契约。
- 不改变最小尺寸/minFirst/minSecond 语义（手柄模式无 linked 面板，仍按父边界钳制）。
- 不重新设计双击复位/键盘步进（本 CR 只保证不因修复被破坏）。
- 不改变 `mapViewportToCanvas` 的缩放换算策略。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | 手柄模式改为 `m_rect.left/top = clamp(m_dragStartLocalPos + delta, ...)` | 与 linked 模式一致；以起点为基准，天然免疫事件数/丢帧；改动最小 | 无 | **推荐** |
| B | 记录上一次鼠标位置，每次用增量 `lastPos` | 也能 1:1 | 多一次状态；丢失/合并事件时累积误差；与 linked 语义不一致 | 不采用 |
| C | 由应用侧继续补偿 | 引擎零改动 | CR 明确要求引擎修复；所有宿主需重复规避 | 不采用 |

**决策：A。**

## 4. 详细设计

### 4.1 修改点

`src/Splitter.cpp` 手柄模式分支：

```cpp
// 手柄模式（无 linked）：仅移动自身并上报 ratio，布局由应用侧维护
if (!m_first || !m_second) {
    Control* p = getParent();
    if (!p) return;
    SRect pr = p->getRect();
    if (m_orientation) {
        float inner = pr.width - m_thickness;
        m_rect.left = std::clamp(m_dragStartLocalPos + delta, 0.0f, std::max(0.0f, inner));
    } else {
        float inner = pr.height - m_thickness;
        m_rect.top = std::clamp(m_dragStartLocalPos + delta, 0.0f, std::max(0.0f, inner));
    }
    m_lastRect = SRect();   // 保持现有“强制后续 setRect 不早退”语义
    float inner = m_orientation ? pr.width : pr.height;
    if (inner > 0.0f) {
        float center = m_orientation ? (m_rect.left + m_thickness * 0.5f)
                                     : (m_rect.top + m_thickness * 0.5f);
        float r = std::clamp(center / inner, 0.0f, 1.0f);
        if (r != m_splitRatio) {
            m_splitRatio = r;
            if (m_onSplitterMoved)
                m_onSplitterMoved(std::static_pointer_cast<Splitter>(shared_from_this()), r);
            fireCCallback(PropertyNames::kEventMoved, CCallbackData::Float, &m_splitRatio);
        }
    }
    return;
}
```

关键点：

- `delta` 仍由 `mapViewportToCanvas` 差值计算（含控件/视口缩放全链），不改为屏幕像素差。
- 基准固定为 `m_dragStartLocalPos`（`startDrag` 已记录），不能使用当前 `m_rect.left/top`。
- clamp 仍以父容器逻辑尺寸和 `m_thickness` 计算；`std::max(0.0f, inner)` 防御父容器小于厚度。
- `m_lastRect = SRect()` 保留：现有代码用它强制后续 `setRect` 不因相等而早退；可另加注释说明，不改变行为。

### 4.2 坐标系与缩放

- `mapViewportToCanvas` 基于当前 `getDrawRect()` 和复合缩放做逆变换；`curLocal - startLocal` 就是逻辑位移（屏幕位移 ÷ 复合缩放）。
- `m_dragStartLocalPos` 是父局部逻辑坐标；`m_rect.left/top` 同口径。
- 因此 `startLocal + delta` 在任意缩放（zoom/fit/stretch/DPI）下都等价于屏幕 1:1：
  - 屏幕移动 `Δscreen` → 逻辑 `Δscreen / scale`；
  - Splitter 绘制位置 = `(startLocal + Δscreen/scale) * scale + parentOrigin`；
  - 屏幕位置变化 = `Δscreen`。
- 不引入 `m_dragStartScreenPos`（现有字段未使用）；本 CR 不新增字段。

### 4.3 事件流

- `handleEvent` 的 MouseMove 与 `beforeEventHandlingWatcher` 的 MouseMove 都调用 `updateDrag`；修复位于 `updateDrag` 内部，两条路径同时生效。
- `MouseUp` 调 `endDrag`，不改位置；修复不影响收尾。
- 多次 MouseMove、事件合并/丢失：因为始终基于起点与最新鼠标位置，结果仍 1:1（不会累积误差）。
- 双击/键盘：`handleDoubleClick`、`handleKeyEvent` 不走该分支；回归确认不被破坏。手柄模式双击仍只更新 `m_splitRatio` 并通知应用，Splitter 自身矩形由应用按 ratio 维护（本 CR 不改变该契约）。双击不会把 `m_dragging` 置 true；`moved` 仅因 ratio 变化触发一次。
- **应用侧 SetRect 契约（v2 评审 T13）**：拖拽期间应用可每帧把 Splitter `SetRect` 到与 ratio 一致的位置；下一次 MouseMove 仍以 `m_dragStartLocalPos + delta` 为唯一基准，不读取当前 `m_rect`。若应用写入与引擎计算有亚像素差异，下一次 Move 会回到基准结果，可能产生极小校正；测试要求不出现可见抖动。
- 应用**不应**在拖拽中把 Splitter 移到与 ratio 不一致的位置（会与基准冲突）；设计器 `syncPropSplitter` 只做幂等校准。

### 4.4 边界与 ratio

- 水平：`m_rect.left ∈ [0, parent.width - thickness]`；垂直：`top ∈ [0, parent.height - thickness]`。
- ratio 仍为 `(m_rect.left + thickness/2) / parent.width`（水平）或 `top` 对应（垂直），clamp 0..1。
- 只有 ratio 变化才触发 `onSplitterMoved` / `moved` 回调（保持现有去重）。
- 触顶/触底时继续 MouseMove 不重复发相同 ratio。

## 5. 兼容性与风险

| 项 | 影响 | 处理 |
|---|---|---|
| 手柄模式位置 | 从二次累加改为起点 + 累计位移 | 目标修复；T1~T4 |
| linked 模式 | 不进入手柄分支；保持 `m_dragStartLocalPos + delta` | 回归 T8 |
| 引擎模式 | `updateEngineDrag` 不改 | 回归 T9 |
| 缩放/DPI | delta 已是逻辑位移 | T6 |
| 钳制 | 只改基准，不改 clamp 公式 | T5 |
| 双击/键盘 | 不走分支 | T10 |
| `m_lastRect` | 仍强制失效 | 保持；仅加注释 |
| 旧测试单步 | 仍通过 | T1 |

主要风险：若应用在拖拽期间**外部改变** Splitter 的 `m_rect`（如父布局重排），起点基准会覆盖外部变更。手柄模式契约是“应用只维护两侧布局、不移动 Splitter 自身”；若需要支持父布局在拖拽中移动 Splitter，应另立 CR（记录拖拽起点屏幕/父坐标并换算）。本 CR 不扩展。

## 6. 测试计划

扩展 `test_splitter` 并新增 `test_cr_splitter_handle_drag.cpp`（三后端）。

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 单次 MouseMove +100（现有 `testSplitterHandleMode`） | 300→400，ratio≈0.5；保持通过 |
| T2 | 10 次 MouseMove，每次 +10（累计 +100） | 最终 400；**修复前会到 ~792（clamp）** |
| T3 | 1 次 +100 vs 10 次 +10 vs 100 次 +1 | 三组最终位置一致（1:1，无事件数加速） |
| T4 | 往返：+100 后 -100 | 回到起点；ratio 回到原值 |
| T5 | 左/右/上/下越界拖动 | clamp 在 `[0, parent-thickness]`；不出现负值/越界；ratio 0..1 |
| T6 | 2x/DPI/视口缩放下拖 +100 屏幕像素 | Splitter 屏幕位置跟手 +100；逻辑位移 = 100/scale |
| T7 | 垂直方向多次 MouseMove | 同 T2/T3（top 1:1） |
| T8 | linked 自动模式拖拽 | 不加速；first/second rect 仍按起点基准 |
| T9 | 引擎模式（HFlow/VFlow）多次 MouseMove | `updateEngineDrag` 行为不变；A/B/C 宽度与 ratio 正确 |
| T10 | 双击复位/键盘方向键 | 不因修复改变；ratio/位置符合既有语义 |
| T11 | 真实事件泵路径：push MouseDown/Move.../Up 经 `Bench::eventLoopEntry` | 与直接 handleEvent 一致；watcher 分支不加速 |
| T12 | 三后端全量 | 本测试通过；`run_regression.sh` 无 FAILED |
| T13 | 拖拽中应用侧每帧 `SetRect` 到与 ratio 一致位置 | 下一次 MouseMove 仍按起点+delta 1:1；亚像素差异不抖动（设计器真实路径） |
| T14 | 按下未移动直接抬起 | 位置/ratio 不变；无 moved（或 ratio 相同不发） |
| T15 | 快速事件合并 vs 逐像素慢速 | 最终位置一致；不因子步数加速 |

- 断言用逻辑坐标 `getRect()` 与屏幕 `getDrawRect()` 两种口径；缩放用例按屏幕位移断言。
- 现有 `test_splitter` 的引擎/linked/JSON 用例全部回归。

## 7. 文档与交付计划

1. `design/Splitter_Design.md` §8.9：明确公式 `L = clamp(startLocal + delta)`；补充“应用拖拽期间只维护两侧布局，不移动 Splitter 自身（或只做与 ratio 一致的幂等校准）”与单步测试盲区说明。
2. `docs/controls/splitter.html`：如有“手柄模式拖动/比例”说明，补充 1:1 跟手、父边界钳制、应用侧 SetRect 契约；无视觉属性变化，不新增截图。
3. `README.md`：测试清单增加 `test_cr_splitter_handle_drag`（或注明扩展 `test_splitter`）。
4. `design/API_Mapping_Table.md`：无新增 API/属性，无需新增行；检查现有 Splitter 行描述。
5. 无 schema/PropertyName/Binding 变更；`validate_layout --strict` 仍须 PASS。
6. 交付：三后端 Debug/Release、全量回归、Release DLL SHA256、`release/` → `subModules/UICornerstone`。
7. 设计器侧：引擎交付后删除 `CanvasPane::DragPropSplitter` 的鼠标轮询补偿，恢复直接使用 `moved` ratio，并做属性面板分界回归。

## 8. 评审结论（v2）

1. 方案 A（起点基准）通过；不保留方案 B 作为回退。
2. 拖拽期间应用可 `SetRect` 到与 ratio 一致的位置；引擎仍以 `m_dragStartLocalPos + delta` 为唯一基准。T13 覆盖。
3. `m_dragStartScreenPos`/`m_dragStartRatio` 保持不动，符合 bugfix 范围。
4. 手柄模式双击/键盘仍只更新 ratio、不移动自身；`moved` 仅在 ratio 变化时触发一次，且不把 `m_dragging` 置 true。设计器侧忽略非拖动 moved。
5. 测试：保留现有 `testSplitterHandleMode` 单步用例，新增多次移动断言；独立 `test_cr_splitter_handle_drag` 便于三后端定位；补 T13~T15。
6. 文档：§8.9 明确公式与应用侧 SetRect 契约；用户手册补 1:1/父边界钳制。

## 9. 实施与验证

- 实现：手柄模式改为 `m_rect.left/top = clamp(m_dragStartLocalPos + delta, 0, parentSize - thickness)`；linked/引擎模式不变。
- 测试：新增 `test_cr_splitter_handle_drag`（单步/10×10/100×1、往返、边界、2x 缩放、垂直、应用 SetRect、按下未移动、三后端）；现有 `testSplitterHandleMode` 保留。
- 验证：SDL3/SFML/raylib 各 **12/12**；`test_splitter` 通过；SDL3 全量无 FAILED。
- 文档：`design/Splitter_Design.md` §8.9 公式/契约、`docs/controls/splitter.html` 已更新；无 schema/API 变更。
- 交付：Release DLL SHA256 `d5835b285f1f12bda16acd64c84380887b5f3c3317d554fd43171bbcb7ee63e1`；已同步 `release/` 与 `subModules/UICornerstone`。

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-27 | 初版：根因（手柄模式 `m_rect += 累计 delta`）；方案 A/B/C，推荐 A；修改点、缩放/事件流/边界分析；测试 T1~T12；文档/交付计划 |
| v2 | 2026-11-27 | 设计通过：补 T13（拖拽中应用 SetRect）、T14（按下不动抬起）、T15（快慢/合并事件一致）；明确 §8.9 `L=clamp(startLocal+delta)` 与应用侧幂等校准契约；双击 moved 仅一次 |
| v2 实施 | 2026-11-28 | 手柄模式起点基准修复；三后端 12/12、全量回归/文档/Release 交付 |
