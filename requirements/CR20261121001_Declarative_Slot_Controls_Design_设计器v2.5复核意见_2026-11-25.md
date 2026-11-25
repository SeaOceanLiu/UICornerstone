# CR20261121001 设计器 v2.5 设计文档 — 引擎复核意见

> 复核对象：设计器 `design/12_槽控件标准加载器设计.md` v2.5、`design/13_标准加载器兼容性缺口.md` v2.4、CR20261121001
> 复核日期：2026-11-25
> 复核方：引擎
> 结论：**有条件通过**（D1/D2 需同步；其余通过）

## 一、已核对通过

| 项 | 结论 |
|---|---|
| 能力矩阵（Tab/Status 挂树任意事件） | ✅ 与用户确认及引擎设计 v2 §3.6 一致（`addControl` + 局部 rect + `ControlImpl::draw` + 标准事件/焦点） |
| S2 坐标/缩放契约 | ✅ 与引擎核对一致：`getDrawRect` 唯一来源（`ControlBase.cpp:910-921`）、`setRect` 只传局部逻辑尺寸、effective = 宿主 × 槽、宽度/文字偏移按显示宽；旧 icon 回归 |
| 深度可配置 | ✅ 默认 8、1..64、根 JSON 单次 > setter > 默认；`caption-label` 不占深度（S6 同步） |
| 所有权（总方向） | ✅ 宿主拥有 + shared_ptr 注入；禁止 CABI 空 deleter |
| G2/G3 缺口修正 | ✅ ListView icon deferred、Tab/Status 现状/目标描述准确 |
| ListView 行/列 leading、menu-bar 无变更 | ✅ 与引擎设计一致 |
| 抑制语义（声明式抑制 / 旧 icon 不抑制） | ✅ 方向一致（细节见 D2） |

## 二、需同步项（D1/D2）

### D1 TreeView editor 注入路径：设计器文档仍写"新增 parser-only shared_ptr setter"，引擎已修订为**解析器直接赋值 TreeNode 字段**

- 引擎 v2 设计（决策点 2 修订）：`TreeNode::editorControl/editorWidth/editorGap/editorAlign/rowHeight` 均为 **public 成员**（`TreeView.h:24-45`），LayoutParser 直接赋值即拥有；`setItems` 后 `syncRowControls` 自动挂树。**不新增任何 setter 重载**——S5 提出的"借用/拥有同名 API 语义混淆"问题由此消除，CABI `setNodeEditorControl(id, Control*)` 借用语义完全不变。
- 请设计器同步 `12` §5.2 所有权矩阵与 §6.1：
  - "声明式注入路径"改为"解析器直接赋值 `TreeNode` 字段（public）"；
  - 删除"必须新增 shared_ptr 重载/parser-only setter"表述及风险表中的对应项。
- 若设计器坚持封装（新增 parser-only setter），需在复核中说明理由；引擎当前结论为该方案无必要且引入 API 分裂。

### D2 交互来源标记命名需统一为单一 `leadingInteractive`；并明确 CABI legacy 槽的"事件派发但不抑制"语义

- 设计器 v2.5 同时出现 `leadingFromIcon` 与 `leadingInteractive`（`12:56/199-200/219-220`），语义含糊。引擎建议（决策点 6）：
  - **唯一字段 `bool leadingInteractive`**（`TabPage`/`StatusItem`）：声明式槽 = `true`（命中抑制宿主行为）；CABI runtime setter = `false`（legacy）；
  - `leadingFromIcon` 不作为独立字段（来源仅决定该标记的初值；未来如需来源可加 enum，不阻塞）。
- 请设计器文档统一术语，并明确 legacy 语义：**CABI 槽挂树后事件照常派发，但不抑制宿主行为**——点击 CABI 槽会同时触发页签切换/段 onClick（旧 icon 是 Actor 无交互，无回归；新 CABI 交互槽存在双重行为，文档需注明；如需抑制需后续标记 API）。
- 该语义同时写入引擎设计 §3.6 与手册计划。

## 三、非阻塞建议

- **N1**：设计器 `12` §5.3 深度仅写"可配置 1..64"；建议补"根级/`setMaxParseDepth` 非法值 warning 忽略（不静默 clamp）"，与引擎 S3 实现一致。
- **N2**：ListView 行/列槽生命周期（S4）为实现层修复，设计器文档无需展开；引擎设计 §3.5 已列 `detachSlotControl` 统一摘除点（覆盖/removeColumn/setColumns），测试 17 覆盖。
- **N3**：设计器 §7 加载流程"注入宿主实例上下文/缩放"建议改为"挂树后由父复合自动继承（`getDrawRect`）"，与 v2.5 §5.1 一致，避免误导实现层手写缩放。

## 四、结论

设计器 v2.5 方向与 S1/S2/S3/S4/S6 修订**通过**；D1（TreeView editor 注入路径）与 D2（交互标记命名/legacy 语义）需同步后闭环。引擎设计 `design/CR20261121001_Declarative_Slot_Controls_Design.md` v2 已按 S1~S8 修订（含挂树化、getDrawRect 契约、深度单次覆盖、ListView 生命周期、测试补强），待设计器复核后进入实施。
