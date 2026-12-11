# CR20261208001 设计 v1 评审意见

> 评审对象：`D:/GitSpace/UIControls/design/CR20261208001_Splitter_MovedFrequency_Design.md` v1（2026-12-08）
> 结论：**未通过（需修订 v2 后复核）**
> 关联：CR20261205001、CR20261206001、CR20261206002

## 1. 核对通过项

- 目标正确：Manual linked / FlowEngine / Handle 拖动中统一“实际 ratio 变化即 moved”，Priority 0；不新增 ABI/事件。
- 方案 A 合理：保留 Flow/Handle 实时行为，Manual linked 对齐；方案 B/C/D 的取舍说明正确。
- 模式表格、文档更新范围（splitter.html/events-focus.html/Splitter_Design.md）、F1~F10 总体方向正确。
- 程序化 `setSplitRatio` 保持现有模式语义（Manual apply/handle 读回 + moved；Flow/Priority 只读回）与 CR5001/6001 一致。
- `emitMovedIfChanged` 作为统一发射点、epsilon 去重的思路正确（实现细节见下）。

## 2. 阻断项（v2 必须解决）

### B1. `m_splitRatio` 不能同时充当“当前 ratio”和“最后发射值”

设计 §4.1 写 `m_splitRatio = 最后一次实际发射的 ratio`，但 §4.7 又要求 Flow/Priority 的 `setSplitRatio` “只更新 ratio 读回、不 moved”，Manual 无效 groupEdge/半链接也走“只读回、不 moved”。这些路径必然修改 `m_splitRatio`（否则 `GetFloat("ratio")` 读回不对），于是“最后发射值”不变量被破坏。

需要明确二者分离，或在设计中给出等价且可验证的状态机。建议：

- `m_splitRatio` 继续表示**当前 ratio 读回**（`GetFloat("ratio")`、`applySplitRatio` 使用）；
- 新增 `m_lastDragRatio`（或 `m_lastEmittedRatio`）只用于拖拽去重；
- `startDrag` 时把 baseline 设为当前 `m_splitRatio`；每次 emit 同时更新 baseline；
- `endDrag` 的 candidate 与 baseline 比较，相同不重复；
- Flow/Priority/半链接的只读回 setter 只改 `m_splitRatio`，不污染拖拽 baseline。

这样也能覆盖“程序化 setter 改了 ratio 但未 moved，随后开始拖拽”的场景，避免首个 MouseMove 误触发或漏触发。

### B2. `setSplitRatio` 复用 helper 的比较时序要写清

当前实现先 `m_splitRatio = clamp(ratio)`，再 `applySplitRatio`，再用 `oldRatio` 比较实际值。若 v2 在 `setSplitRatio` 内直接 `emitMovedIfChanged(actual)`，但 `m_splitRatio` 已被改成请求值，会出现误触发。

示例：当前实际 ratio=0.5，`setSplitRatio(0.7)` 因 min clamp 实际仍为 0.5；若先把 m_splitRatio 置 0.7，再 emit(0.5)，helper 会认为 0.5≠0.7 而误发一次。

需在 §4.1/§4.6 给出精确时序（保留 old/current、先算 actual 再与 baseline 比较），并补“请求值被 min/groupEdge clamp 回原值时不 moved”的测试。

### B3. 半链接（单侧 linked）拖拽语义缺失

CR20261206001 约定“单侧 linked 为半链接，不 apply / 不 moved”；但当前 `Splitter::updateDrag` 的 `!hasBoth || !linkedLayout` 分支同时覆盖：
- 无 linked 手柄（应 moved）；
- 半链接（按 CR6001 应不 moved）。

v1 的 §4.3 只写“Handle（无 linked）”，没有区分半链接；若直接把该分支替换为 helper，半链接拖拽会随 MouseMove 触发 moved，违背 CR6001/本 CR“不改变既有语义”的声明。

请明确并补 F11/F12：
- 半链接拖拽是否移动自身？是否只读回 ratio？是否 0 moved？至少与 CR6001 一致；
- 用显式 `!m_first && !m_second` 区分手柄与半链接，不能沿用 `!hasBoth`。

### B4. F6 用 “MouseUp 位置差” 构造松开补发不成立

`endDrag()` 的 candidate 从最终 `m_rect`/span 计算，不使用 MouseUp 坐标；正常轨迹下最后一次 MouseMove 已经 emit，MouseUp 位置不会产生新的 ratio。F6 无法验证“最终值不同补一次”。

请改为可构造场景，例如：
- 最后一次 MouseMove 后直接改 first/second/splitter 的 live rect（模拟外部布局变化）再 MouseUp；
- 或直接验证 `endDrag` 在 baseline 与最终 candidate 不同时的补发（提供测试入口/构造 helper）。
如果该分支在正常拖拽中不可达，也要在文档说明它是防御路径，并明确测试方式。

## 3. 实施注意（非阻断，但建议 v2 写清）

1. **F1~F3 次数一致要固定夹具**：Manual 用 first/span，Handle/Flow 用 center/inner，厚度/可用跨度口径不同；请给出同一 parent/初始 ratio/4 次步长的具体数值夹具，确保每步在三种模式下都超过 epsilon，否则“次数一致”会因 clamp/舍入而不稳定。
2. **handler 重入**：Manual linked 首次在拖动中回调，handler 可能 `SetFloat("ratio")`/`SetRect`；请补一条重入用例（不递归、最终几何/ratio 一致）。Flow/Handle 已有实时回调，但本次不要把重入风险扩大到 Manual。
3. **epsilon**：1e-6 对常规 span 足够；请在测试中使用远大于 epsilon 的步长，并说明“实际变化”按 helper epsilon 判定。
4. **ratio 数值**：§4.8 明确只统一频率、不统一数值，可以接受；文档需避免让用户误以为三模式同轨迹得到完全相同的 ratio。
5. **F9 导出链路**：C++/C ABI 都断言 ctl 非空、多次回调、松开不重复；建议同时覆盖 `GetMovedPosition()`。
6. **Priority**：保持 0 moved；F4 直接断言几何不变。

## 4. 结论

v1 方向正确，但 B1/B2/B3 是实现级正确性缺口，B4 是测试不可构造；需 v2 明确状态机、半链接规则和 `setSplitRatio` 时序后复核。复核通过前不进入实施。
