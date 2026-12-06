# CR20261205001 设计 v1 评审意见

> 评审对象：`D:/GitSpace/UIControls/design/CR20261205001_Splitter_Linked_GroupBoundary_Design.md` v1（2026-12-05）
> 关联讨论：`Temp/CR20261205001_Splitter_Linked_GroupBoundary_设计讨论.md`
> 结论：**通过（附 3 条实施前澄清 + 补测）**

## 1. 核对通过项

- **groupEdge 方向正确**：`min(parentEdge, max(firstEdge, secondEdge))` 在正常不重叠布局下等于 second 原右/下边界；`span=groupEdge-origin-thickness`，apply 后 second.right/bottom=groupEdge；不再强制 parent 边缘。
- **模式划分正确**：Manual（无布局/root anchor 无组内 anchor/三成员同跨轴-only + 跨轴 offset 同）、FlowEngine（h/v-flow）、LayoutPriority（其他 anchor/grid/未知）；组级判定，避免半布局。
- **anchor 扩展正确**：`stretch-x`（X/width 填满，Y/height 不变）与 `stretch-y`（Y/height 填满，X/width 不变）的 axis 映射与竖/横条兼容性正确；schema 14→16、设计器数组 14→16。
- **路径复用完整**：apply/ratio 反算/updateDrag/endDrag/key/orientation 统一 groupEdge；Priority 不 apply/不 union；Flow 保留 updateEngineDrag。
- **测试覆盖方向正确**：T9/T10 改为显式 second 到 parent 边缘；T16/T17 覆盖留白；G13/G14 覆盖跨轴-only；G19/G20 覆盖 schema/保存重开。

## 2. 实施前必须明确

### 2.1 设计器如何获得 LinkedLayoutMode（阻断实施）

设计把 `getLinkedLayoutMode()` 定义为 C++ 公开只读查询，不新增 CABI；但设计器是 C ABI/Binding 客户端，**无法调用 C++ 方法**。§4.7 只说“由模型判定”，没有给出可执行的查询契约，容易出现引擎与设计器判定分叉。

要求二选一：

- **推荐**：把模式暴露为只读属性（例如 `linked-layout-mode`，`GetEnum/GetString`），不新增 C ABI 函数，设计器可直接读取并显示提示；或
- 在设计文档中给出设计器可执行的完整判定表（parent layout + 组内 anchor + offset + orientation），并补引擎/设计器的同矩阵测试（G4~G7、G13~G18）。

同时：设计器当前 v3.66 的 `normalizeSplitterUnionGeometry` 只跳过 flow，未按 LayoutPriority 拦截；实施时必须按模式 gate，否则会在 anchor 不兼容时继续 host union。

### 2.2 LayoutPriority 的 ratio/事件语义

设计写“setSplitRatio 只 ratio/事件，不改几何”。需要明确：

- LayoutPriority 下 `moved` 事件是否仍触发？若触发，用户会收到“moved”但几何未变，容易误解；建议 Priority 下只更新 ratio 读回、不触发 moved（或使用独立只读状态）。
- FlowEngine 下 setSplitRatio 的事件行为是否保持 v7；
- G4~G7 增加断言：`GetRatio` 是否变化、`moved` 计数、first/second rect 不变。

### 2.3 groupEdge 的边界语义

- 公式用 `max(firstEdge, secondEdge)`，与“second 原右/下边界即组边界”的表述不完全一致。正常不重叠时相同；若 first.right > second.right（重叠/外部移动），groupEdge 会被 first 拉大。请明确：是取 secondEdge（second 原边界优先），还是取 union（max）；建议补一条重叠/异常用例。
- `groupEdge < thickness` 或 `origin+thickness > groupEdge` 时，设计说“按 v7 安全降级”，但 span=0 时 second.left=origin+thickness 可能大于 groupEdge，`second.right=groupEdge` 不再成立。请明确无效布局（不承诺 second 边界）或 clamp origin/second。
- 外部移动 second 的“下一次操作采样”需要补 G23：外部改 second.right/left 后，下一次 apply/drag/key 使用新 groupEdge，不缓存旧值。

## 3. 建议补测

| 编号 | 场景 | 期望 |
|---|---|---|
| G23 | 外部移动/缩放 second 后再 apply/drag/key | 使用新 groupEdge；不缓存旧值 |
| G24 | groupEdge < thickness / origin+thickness > groupEdge | 不崩溃；明确 second 边界是否不承诺或 clamp |
| G25 | anchor 仅 offset、无有效 anchor | `getChildAnchorProps` false；root anchor 下仍 Manual |
| G26 | Priority→Manual（如 stretch-y 横条切竖条） | 重新判定 Manual 后下一次操作 apply；不遗留 pending |
| G27 | LayoutPriority 下 setSplitRatio/键盘/拖拽 | geometry 不变；ratio/事件语义按 2.2 断言 |
| G28 | 设计器模式判定与引擎矩阵逐项一致 | G4~G7/G13~G18 同结果；提示正确 |

## 4. 其他注意

- §4.4 `normalizeOrientationUnion` 写“cross-axis 按 left/right 裁剪、Y 同理”；实现时竖条必须用 top/bottom，横条用 left/right，避免把 axis/cross 写反；建议在测试中显式断言。
- 方向切换 Manual→Priority 与 Priority→Manual 都要覆盖（G18 只覆盖一个方向）。
- `getLinkedLayoutMode()` 每次动态判定，`getChildAnchorProps` 的 sparse 语义（仅 offset 不算 anchor）需在测试中确认。
- `setOrientation` 在 Priority 下只改方向/厚度；若之后 anchor 变为兼容，下一次操作应能回到 Manual，不要缓存旧模式。
- 设计器 anchor 数组/标签/schema 14→16 需要与引擎 schema 同步；当前设计器仍 14 项。

## 5. 结论

v1 的核心设计通过：组边界、模式划分、anchor 扩展与测试矩阵方向正确。实施前请先明确 2.1（设计器模式查询）、2.2（Priority ratio/事件）和 2.3（groupEdge 边界），并补 G23~G28；其余为测试/文案注意项。完成上述澄清后可进入实现。

## 6. v2 复核（2026-12-05）：通过（附实施注意）

复核对象：`design/CR20261205001_Splitter_Linked_GroupBoundary_Design.md` v2。

### 6.1 v1 关注点核对

- **模式查询**：v2 新增只读枚举属性 `linked-layout-mode`（manual/flow/priority），设计器 GetEnum 读取并按模式 gate；不新增 C ABI，满足 2.1。`setEnumProperty` 返回 0，未写入 schema，属性只读。
- **Priority/Flow ratio 语义**：v2 明确 Priority/Flow 的 `setSplitRatio` 只更新 ratio 读回、不触发 moved/几何；Manual 实际 ratio 变化才 moved；无效退化只读 ratio、不 moved。G4~G8/G27 覆盖，满足 2.2。
- **groupEdge**：v2 明确正常不重叠=secondEdge、重叠=union（max）；`groupEdge<thickness` 无效不 apply、不承诺 second 边界；`origin+thickness>groupEdge` clamp origin 后 second.right=groupEdge；G23/G24 覆盖。
- **cross-axis**：v2 明确竖条 Y（top/bottom）、横条 X（left/right），G10 双向。
- **补测**：G23~G28 已列；探针 P1~P3 记录了 v7 基线（P1 1280、P2 1280、P3 50），符合预期问题复现。

### 6.2 实施注意（非阻塞）

1. **设计器 invalid groupEdge**：`normalizeSplitterUnionGeometry` 只按 mode=manual gate 还不够；`groupEdge<thickness` 时引擎 apply no-op，但设计器 host union 仍可能改 Splitter 跨轴。请让设计器同时检查 groupEdge 有效性，G24 增加设计器项。
2. **align/link 回放 gate**：§4.7 已要求“链接回放、拖拽 helper 按 mode gate”；实施时确保 `alignSplitterLinkedLayout`、链接行 `SetPtr` 前后的对齐也 gate，Priority 下不写 second/splitter 的 linked rect（G28）。
3. **orientation 无效退化**：`normalizeOrientationUnion` 在 groupEdge<thickness 或 mode=Priority 时应早退；G24 补“退化+方向切换”不做几何变更。
4. **P2/G23 的 union 语义**：外部 second.right=900 时，若 firstEdge>900，groupEdge=max 会>900；G23 应明确夹具 first.right<900 或断言 union 值，不要固定写 900。
5. **linked-layout-mode 采样时机**：链接未 attach 时 mode 可能因 splitter 自身 anchor 返回 priority；设计器 UI/链接回放应在 attach 后重新 GetEnum；G28 覆盖顺序。
6. **Flow/Priority ratio 事件回归**：确认既有调用方/测试不再依赖 `setSplitRatio` 触发 moved；G8/G27 断言。
7. **设计器 anchor 数组 14→16**：`kAnchorValues`、标签、schema/parser/严格校验同步；G19/G28。

### 6.3 结论

v2 **通过复核**：v1 的 2.1/2.2/2.3 已澄清，组边界/anchor 扩展/模式矩阵方向正确。6.2 为实施注意（非阻塞）；建议在实现时补设计器 G24/G28 与 P2 夹具说明，然后启动 anchor 扩展与组边界实施。
