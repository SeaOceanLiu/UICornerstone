# UICornerstone 配合修改清单（2026-11）

> **用途**：设计器 → 引擎的当月新需求/缺陷提交清单。
> **归档规则（2026-11-01 起）**：每月新需求单独成档，命名 `UICornerstone_配合修改清单_<YYYY-MM>.md`。
> **编号规则**：`CR<YYYYMMDD><NNN>`，当日序号从 `001` 开始，最大 `999`；例：`CR20261101001`。
> **状态规则**：提交后设计器/引擎两项均保持 `open`；**设计器只能修改「设计器」项、引擎只能修改「引擎」项**，各自验证通过后才置 `closed`，不得代改对方项。
> **历史**：P0-108/P0-109/P0-110 交付记录见 `Temp/UICornerstone_配合修改清单_第三批.md`。
> **详细设计**：ListView/TreeView 就地编辑与列宽拖拽手势见 `Temp/引擎ListView_TreeView编辑模式_设计建议.md`。
> **编号映射**：原 P0-111 → `CR20261101001`，原 P0-112 → `CR20261101002`，原 P0-113 → `CR20261101003`。

## CR20261101001 ListView 单元格双击编辑——引擎清单

### 现状
ListView 单元格仅文本渲染，没有提供控件内编辑的机制，宿主可能需自行在单元格屏幕位置叠 EditBox 来模拟控件内编辑；滚动、列宽变化、行重排或数据刷新时容易错位或残留。

### CR类型：requirement

### 修订记录

#### 2026-11-01 初次提交CR

**建议引擎提供**：①属性/API `editable-columns`（列索引集合或 bool）；②双击单元格 → 引擎在单元格 rect 上创建内部 EditBox（覆盖层，非单元格子控件），预填当前文本；③提交：Enter/失焦（可配置）；取消：Esc；④滚动/列宽变化/行重排/数据刷新时立即提交或取消并销毁覆盖层（避免错位 ✗）；⑤事件 `cell-edit-begin`/`cell-edited`/`cell-edit-cancel`（载荷 row-id、column、text）；⑥可配置只读列/校验回调（可选）。**验收**：双击编辑、Enter/失焦提交、Esc 取消、滚动不残留、事件 payload 正确、C ABI/binding 可用 ✓。设计器事件页为自定义行，不依赖此项；通用 ListView 单元格编辑接入引擎 ✓。

#### 2026-11-01 补充建议：属性、事件前后值、API 与生命周期

**属性/API**：
- `cell-editing`（bool，默认 false）+ `editable-columns`（逗号串；空=全部）；
- 双击可编辑单元格 → 覆盖 EditBox，预填当前文本；
- Enter/失焦提交、Esc 取消；
- 滚动、列宽变化、行增删移、排序、清空、刷新 → **取消并销毁**；
- 程序化 `BeginEditCell/CommitEdit/CancelEdit/IsEditing`。

**事件**（载荷复用 `GridPayload{row,col}`）：
- `cell-edit-begin`：仅 `oldText`；
- `cell-edited`：`oldText` + `newText`；
- `cell-edit-cancel`：仅 `oldText`。

**前后值双通道**：
1. `GridPayload` 追加 `oldText/newText`（C 字符串，仅回调期间有效，宿主须拷贝；绑定层加 `GetEditOldText/GetEditNewText`）；
2. 只读属性 `edit-old-text`/`edit-new-text`（begin/cancel 时 `edit-new-text` 为空）。

**验收**：双击编辑；Enter/失焦提交；Esc 取消；滚动/刷新不残留；begin/cancel 仅 old、edited old+new；C ABI/binding/schema/文档同步；版本不匹配时功能禁用/安全失败（不做回退）。

**待引擎确认**：Q1 全选策略、Q2 滚动取消、Q4 双击/单击/拖拽顺序、Q5 校验钩子、Q6 Tab/方向键、Q7 部分可见、Q8 前后值载荷形式。**Q3 只读语义已确认（见下）。**

**详细设计**：`Temp/引擎ListView_TreeView编辑模式_设计建议.md`。

#### 2026-11-01 只读语义确认（用户要求）
- ListView 只读行/列仍可进入编辑；覆盖 EditBox 只读（可选中/复制，不可改文本）。
- 命中只读项仍发 `cell-edit-begin`（`readOnly=1`）；Enter/失焦统一按 `cell-edit-cancel`（不写回、无 `cell-edited`）；Esc/生命周期取消同样 cancel。
- 新增 `read-only-columns`/`read-only-row-ids`；schema/文档/C ABI/Binding 同步。
- 该项为用户确认需求，CR 状态维持 open，待引擎实现后验证。

#### 2026-11-01 设计复核：修订稿通过（设计层面）
- B1/B2/B3 已闭环；R2 版本配套政策已由设计器同步；R4 Tab 语义确认。
- Tab=失焦提交 + Bench 焦点切换；只读语义已由用户确认。
- 版本政策：DLL/Binding/宿主同批配套；旧 DLL/旧宿主不混用；功能不可用时提示/禁用，不做回退。
- 状态维持 open，待引擎实施与双方验证。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261101002 TreeView 节点标签双击编辑——引擎清单

### 现状
TreeView 节点标签仅文本渲染，没有提供控件内编辑的机制，宿主无法就地编辑；滚动、展开/折叠、节点重排或数据刷新时自行叠加 EditBox 容易错位或残留。

### CR类型：requirement

### 修订记录

#### 2026-11-01 初次提交CR

与 CR20261101001 同类：①属性/API `editable-labels`；②双击节点标签 → 引擎在节点文本位置创建内部 EditBox 覆盖层（预填标签）；③Enter/失焦提交，Esc 取消；④滚动/展开/折叠/节点重排/数据刷新时提交或取消并销毁覆盖层；⑤事件 `node-edit-begin`/`node-edited`/`node-edit-cancel`（载荷 node-id、text）；⑥可选只读/校验。**验收**：双击编辑、Enter/失焦提交、Esc 取消、滚动/展开不残留、事件 payload 正确、C ABI/binding 可用 ✓。

#### 2026-11-01 补充建议：属性、事件前后值、API 与生命周期

**属性/API**：
- `label-editing`（bool，默认 false）；
- 双击节点标签 → 覆盖 EditBox，预填当前 label；
- Enter/失焦提交、Esc 取消；
- 滚动、展开/折叠、节点增删移、刷新 → **取消并销毁**；
- 程序化 `BeginEditNode/CommitEdit/CancelEdit/IsEditing`。

**事件**（载荷复用 `TreeNodePayload{id}`）：
- `node-edit-begin`：仅 `oldText`；
- `node-edited`：`oldText` + `newText`；
- `node-edit-cancel`：仅 `oldText`。

**前后值双通道**：
1. `TreeNodePayload` 追加 `oldText/newText`（C 字符串，仅回调期间有效，宿主须拷贝；绑定层加 `GetEditOldText/GetEditNewText`）；
2. 只读属性 `edit-old-text`/`edit-new-text`（begin/cancel 时 `edit-new-text` 为空）。

**验收**：双击编辑；Enter/失焦提交；Esc 取消；滚动/展开/刷新不残留；begin/cancel 仅 old、edited old+new；C ABI/binding/schema/文档同步；版本不匹配时功能禁用/安全失败（不做回退）。

**待引擎确认**：与 CR20261101001 的 Q1/Q2/Q4~Q8 同口径；Q3 只读语义已确认（见下）；补充节点展开/折叠期间编辑的取消时机。

**详细设计**：`Temp/引擎ListView_TreeView编辑模式_设计建议.md`。

#### 2026-11-01 只读语义确认（用户要求）
- TreeView 只读节点仍可进入编辑；覆盖 EditBox 只读（可选中/复制，不可改 label）。
- 命中只读节点仍发 `node-edit-begin`（`readOnly=1`）；Enter/失焦统一按 `node-edit-cancel`（不写回、无 `node-edited`）；Esc/生命周期取消同样 cancel。
- 新增 `read-only-ids`；schema/文档/C ABI/Binding 同步。
- 该项为用户确认需求，CR 状态维持 open，待引擎实现后验证。

#### 2026-11-01 设计复核：修订稿通过（设计层面）
- B1/B2/B3 已闭环；R3 空 id 语义、R6 横向完整可见已定稿；R2 版本配套政策已由设计器同步。
- Tab=失焦提交 + Bench 焦点切换；只读语义已由用户确认。
- 版本政策：DLL/Binding/宿主同批配套；旧 DLL/旧宿主不混用；功能不可用时提示/禁用，不做回退。
- 状态维持 open，待引擎实施与双方验证。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261101003 ListView 列宽拖拽（设计态 API + 运行时体验）——引擎清单

### 现状
ListView multi 视图运行时已支持拖拽列头分隔线调整列宽（`setColumnWidth` + `min-column-width` 钳制）；但设计画布拦截鼠标，运行时拖拽在设计态不可用。用户要求由引擎拥有设计态手势，设计器不重复命中/宽度计算。

### CR类型：requirement

### 修订记录

#### 2026-11-01 初次提交CR

**建议引擎提供**：
- `int ListViewHitTestColumnDivider(instance, lv, float localX, float localY)`：multi 表头区、4px 半宽；返回列索引或 -1；与运行时同一判定；
- `bool ListViewBeginColumnResize(instance, lv, int col, float localX)`：记录 oldWidth；
- `float ListViewUpdateColumnResize(instance, lv, float localX)`：引擎计算/钳制/relayout，返回当前宽度；
- `bool ListViewEndColumnResize(instance, lv, int commit)`：commit=1 保留；0 恢复 oldWidth；
- `bool ListViewCancelColumnResize(instance, lv)`：恢复 oldWidth。

#### 2026-11-01 补充建议：事件、约束与验收

**事件**：`column-resize-begin/changed/ended`；`begin` 仅 `col/oldWidth`，`changed/ended` 带 `col/oldWidth/newWidth`，`ended` 另带 `canceled`。设计器在 `ended` 同步一次撤销。

**约束**：
- 设计态只处理表头分隔线，不触发行选择/排序/单元格编辑；
- 宽度写回/钳制/relayout 由引擎；设计器只持久化 model、刷新属性面板、记一次撤销；
- 与预览运行时宽度/钳制/视觉一致；取消恢复原宽；
- 版本不匹配（缺入口）→ Binding 返回 -1/false，设计器提示/禁用功能，不回退属性面板。

**验收**：设计画布拖拽列头分隔线与运行时一致；取消恢复；不产生选择/排序副作用；头文件/schema/文档/binding 同步；Auto 测试覆盖命中、begin/update/end、cancel、min clamp。

#### 2026-11-01 设计复核：修订稿通过（设计层面）
- B1/B2/B3 已闭环；R1 内部写宽路径、R5 隐藏/禁用/未 create 前置校验已定稿；R2 版本配套政策已由设计器同步；R4 A 方案确认。
- A 方案=引擎拥有命中/宽度/session，设计器转发指针并持久化模型。
- 版本政策：DLL/Binding/宿主同批配套；旧 DLL/旧宿主不混用；功能不可用时提示/禁用，不做回退。
- 状态维持 open，待引擎实施与双方验证。

#### 2026-11-01 合并 CR20261101005：运行时列宽拖拽可发现性

原 CR20261101005 与 CR003 同属 ListView 列宽拖拽，现合并为 CR003 的运行时体验修订，CR005 不再单列。

**现状**：运行时及 `ListViewHitTestColumnDivider` 只认列头分隔线 ±4px，且无 resize 光标；`lvResource` 宽 240，最后列分隔线在右边界/滚动条附近，拖动表头正文会排序而不是改宽，用户表现为“无法拖动列宽”。

**补充要求**：
- 命中区从 ±4px 扩大到 **±6~8px**（仅表头；分隔线优先于排序）；
- 分隔线命中区 hover 时**必须**使用 `SystemCursorType::EW_Resize`（左右双箭头）；拖动期间保持，离开/结束/隐藏/禁用/销毁恢复默认；
- 光标由引擎统一管理，设计器/宿主不自行设置；复用引擎 Cursor 工厂，避免每帧创建/销毁；
- 最后一列分隔线在右边界/滚动条附近仍可命中（必要时保留内缩可拖区）；
- 运行时与 `ListViewHitTestColumnDivider`/CR003 设计态 API 使用同一命中区与光标规则；表头正文排序不受影响。

**验收补充**：
- `lvResource` 名称/路径列及最后一列均可拖宽；
- hover 分隔线显示左右双箭头，离开/结束恢复，拖动中不闪烁；
- 不误触发表头排序；API 与运行时命中一致；
- 回归：表头正文排序、滚轮、行选择、单元格编辑不受影响。

**待引擎确认**：命中半宽 6/8px、最后一列/滚动条边缘方案、SDL3 cursor 工厂（其他后端缺失时保留默认并在文档注明）。

#### 2026-11-01 设计复核：修订稿暂不通过
- 8px 与最后一列方向认可；但文档仍混用 4px/8px，最后一列完全不可见时缺少交集判断。
- `HitTestColumnDivider` 是否改变光标在 §7.2/§7.3 矛盾；需明确副作用/生命周期/窗口失焦恢复。
- 详见 `Temp/CR20261101003-004_设计复核_2026-11-01.md`。

#### 2026-11-01 二次复核：CR003 通过（文档小修）
- 8px、最后一列交集、HitTest 纯查询 + 显式 `SetColumnResizeCursor`、光标生命周期均已定稿；
- 小修：文档 API 计数 5 改为 6、`SetColumnResizeCursor` 失败语义、测试基线统一；不影响实施。

#### 2026-11-01 三次复核：CR003 接近通过（光标恢复语义待修）
- 8px、最后一列、纯查询 HitTest、显式光标 API、文档/测试已修；
- 阻塞：`SetColumnResizeCursor(0)` 在隐藏/禁用时被拒绝且不恢复默认，会导致 EW 光标卡死；`active=0` 应始终恢复默认，仅 `active=1` 受隐藏/禁用约束。

#### 2026-11-01 四次复核：设计通过
- `SetColumnResizeCursor(0)` 隐藏/禁用也恢复默认；`active=1` 才受隐藏/禁用/未 create 约束；
- 8px、最后一列、纯查询 HitTest、光标生命周期、文档/测试均通过，可实施。

#### 2026-11-01 联测缺陷：全局 EW 光标被非当前 ListView 重置
- 现象：设计器同时存在 `lvResource` 与事件页 ListView；hover 分隔线时 EW 光标一闪而过，拖动不稳定。
- 根因（引擎）：`ListView::setVisible(false)`/`setEnable(false)` 无条件调用 `setColumnResizeCursor(false)`；隐藏的另一 ListView（如未激活 Tab 页）会把当前 ListView 的全局 EW 光标恢复默认。`FocusLost/MouseLeave` 也存在同类“非 owner 重置”。
- 要求：只有当前 EW owner（`m_overDivider`/`m_dragCol>=0`/`m_apiResizeActive` 等等价状态）在隐藏/禁用/失焦/离开/销毁时才恢复默认；非 owner 的隐藏/销毁 ListView 不得触碰全局光标。`~ListView` 同样不得无条件 `Cursor::setCurrent(default)`。
- 联测补充：splitter 有时无 resize 光标但仍可拖动，同一根因——其他 ListView 隐藏/销毁把全局光标重置；需由引擎统一 owner 仲裁。
- **owner 仲裁仍不完整（2026-11-02 复核）**：`Cursor::setCurrent` 会把 `g_currentOwner` 清空；`Label`、`Slider`、`HandleControl`、`WinFrame` 仍在用 `Cursor::setCurrent`（含 createSystem），即使 ListView/Splitter 已改用 owner API，也会被这些控件的 MouseMove/MouseLeave 清掉。要求所有 cursor 写入统一走 `setCurrentWithOwner`/`restoreDefault`，或引入全局 hover-cursor 仲裁；否则 splitter/ListView 光标仍会闪/丢。
- 验收：两个 ListView，A hover 分隔线显示 EW；隐藏/切换 B 时 EW 保持；离开 A 恢复；A 隐藏/禁用恢复；非 owner FocusLost/MouseLeave 不影响。
- 状态：CR003 保持 open；此条为实现缺陷修订，不另开 CR。

#### 2026-11-02 引擎交付：全控件 cursor owner 迁移
- 新版引擎已把 Label/Slider/HandleControl/WinFrame 等 cursor 写入统一迁移到 `setCurrentWithOwner`/`restoreDefault`；非 owner 控件不再清空全局 owner。
- 交付验证：Debug/Release 构建通过；`auto=2` 272/0；`auto=3` 通过；`strict` PASS。
- 设计器侧 `lvResource` 可拖、事件页操作按钮已接；cursor/splitter 待用户人工复测。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261101004 ListView 通用单元格控件（cell control）——引擎清单

### 现状
ListView 内部已有稀疏的 `cellControls` 与 leadingControl 定位机制，但 C ABI/Binding 只暴露图标槽定位（`ListViewSetCellLeadingControl`），没有通用的单元格控件 API。设计器事件面板目前只能使用自定义 Panel 行；每行“代码/删除”按钮无法放入 ListView 单元格，导致事件面板无法迁移到 ListView。

### CR类型：requirement

### 修订记录

#### 2026-11-01 初次提交CR

**建议引擎提供（通用 per-cell control，而非 action-column 专用）**：
- `ListViewSetCellControl(instance, lv, row, col, UIControlHandle ctl, int layout)`；
- `ListViewClearCellControl(instance, lv, row, col)`；
- `ListViewGetCellControl(instance, lv, row, col)`（可选，便于宿主判断）；
- `layout` 至少支持 `FILL`（单元格内容区，按 cell padding 内缩）和 `LEADING`（现有图标槽）；默认 `FILL`；
- 每个单元格一个控件；复合操作可用一个 Panel 内含多个按钮，避免引擎做 action-column 特例；
- 所有权：调用后引擎接管控件（挂为 ListView 子控件）；宿主不得再 Destroy；Clear/行删除/列删除/清空/ListView 销毁时由引擎移除并销毁；
- 生命周期：滚动、列宽变化、行排序/移动/增删、列增删、隐藏/禁用/销毁时保持定位正确或安全移除；不残留、不越界；
- 事件/焦点：单元格控件消费自己的鼠标/键盘事件；未消费时 ListView 行选择/`item-click` 照旧；单元格控件可聚焦，Tab/焦点规则明确；
- 本期运行时 API 即可，不强制新增 JSON 声明；后续可按需补 JSON。

**验收**：
- 设计器事件面板可用 ListView 呈现“控件/事件/handler/操作”四列；操作列放入一个含“代码/删除”按钮的 Panel，绑定增删、滚动、行列变化、复制/查看均正常；
- 按钮点击命中正确；不触发行选择或触发可预期；无悬垂句柄/泄漏；
- FILL 布局覆盖整个单元格内容区；LEADING 保持现有图标槽行为；
- C ABI/Binding 同步，测试覆盖行/列变更、滚动、销毁、焦点/点击。

**待引擎确认**：
- 所有权/销毁语义（引擎接管 vs 宿主保留）；
- FILL 的 padding/对齐规则；
- 行排序/移动时 cell control 跟随策略；
- 是否同时适用于 TreeView（后续可复用同一 cell-control 抽象）；
- 是否需要“多个控件/单元格”或 JSON 声明（当前建议先单控件 + Panel 组合）。

#### 2026-11-01 设计复核：初稿暂不通过
- 通用 cell-control/引擎所有权/FILL 2/1/仅完整可见方向认可。
- 需补齐：Binding 代理在 Set/Clear/Get/替换/删除后的生命周期；已有父容器/焦点清理；MouseDown/Up/Wheel/双击/拖拽的精确派发顺序；完整可见边界与编辑屏蔽；对应测试。
- 详见 `Temp/CR20261101003-004_设计复核_2026-11-01.md`。

#### 2026-11-01 二次复核：CR004 暂不通过
- 阻塞：§4.5 误述“父到子”分发；源码 `ControlImpl::handleEvent` 实际子控件先，按文档会在 ListView 内双重派发；
- 阻塞：Binding 代理 `IsValid()==false` 无法由 shared_ptr 自动保证，且与 Clear“只摘树”矛盾；
- 文档末尾有孤立的三引号、缺修订记录标题；
- 详见 `Temp/CR20261101003-004_复核2_2026-11-01.md`。

#### 2026-11-01 三次复核：CR004 暂不通过（事件捕获）
- 借用语义、FILL 2/1、仅完整可见、文档格式已通过；
- 阻塞：`ControlImpl::handleEvent` 只返回 bool，ListView 无法获知哪个子控件消费，无法记录 captured；
- 阻塞：§4.5 先调 `ControlImpl::handleEvent` 与 MouseUp/Move “captured 优先”矛盾，需定稿 captured 先派发、再其它子控件/自身，并防双重派发；
- 补 captured 移出/隐藏/删除测试；详见 `Temp/CR20261101003-004_复核3_2026-11-01.md`。

#### 2026-11-01 四次复核：设计通过
- `dispatchToChild` + captured 机制解决消费子控件识别与同/异指针 MouseUp/Move 顺序；
- 借用语义、FILL 2/1、仅完整可见、LEADING 兼容、FILL 编辑屏蔽、测试均通过；
- 实施注意：ListView 不再二次调用 `ControlImpl::handleEvent`，Panel 真正接入 helper，所有移除/隐藏/失焦清理 captured。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261102001 主题样式表（CSS-like style sheet / 类与角色）——引擎清单

> 2026-11-11 设计器侧确认关闭；引擎列待引擎方同步。

### 现状
引擎 `theme` 仅支持按**控件类型**的 `fonts` / `colors`（button/label/…），不支持“确认按钮/取消按钮”这类**语义样式组**；控件无法声明所属角色，导出后也不能运行时切换角色风格。设计器当前只有 JSON 编辑，没有主题 UI，也不能把一组控件批量分配到同一角色。

### CR类型：requirement

### 修订记录

#### 2026-11-02 初次提交CR

**目标**：支持用户定义任意命名的主题角色/样式组，并把控件（可按选择集批量）分配到角色；导出后仍可按主题变体切换角色风格。角色覆盖：字体、颜色四态（文字/背景/边框/文字阴影）、阴影（颜色/偏移/半径）、圆角、内边距/间距等常见视觉属性。

**建议模型**：
```json
"theme": {
  "roles": {
    "confirm": {
      "base": "button",
      "font": { "name": "HarmonyOS_Sans_SC_Regular", "size": 18, "style": "normal" },
      "colors": {
        "background": { "normal": "#2D7FF9FF", "hover": "#4A90D9FF", "pressed": "#1F6FE0FF", "disabled": "#3A3A3AFF" },
        "text": { "normal": "#FFFFFFFF" },
        "border": { "normal": "#2D7FF9FF" }
      },
      "shadow": { "color": "#00000080", "offset-x": 0, "offset-y": 2, "radius": 6 },
      "corner-radius": 6,
      "padding": { "left": 12, "top": 6, "right": 12, "bottom": 6 }
    },
    "cancel": { "...": "..." }
  }
}
```
- 控件声明 `"theme-role": "confirm"`；角色可按控件类型限定（`base`）或跨类型通用；
- 优先级：**控件显式属性 > theme-role > 控件类型默认 > 全局 theme 默认 > 引擎内置默认**；
- 角色属性只覆盖其声明的键；未声明键继续回退；
- 角色可继承（`base-role`，可选），并支持主题变体（见下）。

**运行时切换**：
- 支持主题变体：`theme.variants` 下按变体覆盖角色样式；提供 C ABI/Binding：`SetThemeVariant(instance, name)` / `GetThemeVariant` / `ReloadTheme`（或等价 API）；
- 切换时只刷新角色派生属性，保留控件显式覆盖；重新应用不应触发布局抖动/焦点丢失；
- 若引擎更倾向直接 API `SetRoleStyle`/`ApplyTheme`，请在设计中定稿；但必须支持导出后运行时切换组风格。

**设计器 UI（配套）**：
- 主题管理器：角色列表（新增/复制/删除/重命名）、base 类型、字体、颜色四态、阴影/圆角/间距表单；
- 选中控件属性面板增加“主题角色”下拉（多选批量赋值），并可清空；
- 主题变体切换下拉；预览/导出保持一致。

**验收**：
- 定义 confirm/cancel 两组，分别赋给多个按钮；字体/四态色/阴影/圆角/间距正确；
- 运行时切换主题变体，两类按钮同步变化，显式覆盖的控件不受影响；
- 保存/打开/导出/导入/预览全链；非法角色/变体/属性失败语义；
- C ABI/Binding/schema/文档/测试同步。

**待引擎确认**：
- 角色是否按控件类型限定；跨类型角色的属性适用范围；
- 变体 vs 直接 SetRoleStyle 的 API 形态；
- 显式覆盖与角色派生属性的判定方式（建议稀疏覆盖位）；
- 圆角/间距的引擎支持范围（按钮/复选框/面板等）；
- 角色继承与循环检测。

#### 2026-11-02 设计方向调整：CSS-like 样式表

语义角色不足以表达“确认/取消”等组合与状态；改为 **CSS-like 样式表 + 类选择器**，底层可层叠，设计器 UI 提供可视化规则编辑与类分配。

**建议 JSON（引擎解析，设计器/导出一致）**：
```json
"theme": {
  "variables": { "--primary": "#2D7FF9FF", "--danger": "#E06060FF" },
  "styles": [
    { "selector": "button", "declarations": { "font-size": 16 } },
    { "selector": ".confirm",
      "declarations": { "background": "var(--primary)", "font-size": 18,
                        "border-radius": 6, "padding": "6 12" } },
    { "selector": ".confirm:hover", "declarations": { "background": "#4A90D9FF" } },
    { "selector": ".cancel", "declarations": { "background": "#3A3A3AFF" } },
    { "selector": "#btnOk:disabled", "declarations": { "background": "#3A3A3AFF" } }
  ]
}
```
- 控件声明 `"classes": ["confirm"]`（或 `"style-class"` 字符串/数组）；保留 `theme-role` 作为 `classes` 的兼容别名。
- 选择器子集（本批）：类型、`.class`、`#id`、复合、状态 `:hover/:pressed/:disabled/:selected`；后代/子选择器、属性选择器、`!important` 暂不做（后续另议）。
- 声明属性：`font-family/font-size/font-style`、`text-color/background/border-color/text-shadow`（含状态由伪类表达）、`border-radius`、`padding`、`shadow-offset-x/y`、`opacity` 等；映射到引擎既有属性。
- 变量：`variables` + `var(--name)`（仅颜色/数值/长度，暂不做 calc）；未知变量→回退/警告。
- 层叠与优先级：控件显式属性（inline） > #id > .class > 类型；同优先级按 source order；状态规则高于无状态同选择器；字体继承沿用引擎父链。
- 运行时：`SetThemeVariant`/`ApplyTheme` 重新解析/重算样式，仅刷新样式派生属性，保留控件显式覆盖；提供 C ABI + Binding。
- 设计器 UI：主题管理器提供规则列表（选择器 + 可视化属性表单：颜色四态、字体、圆角、间距、阴影），类分配给选中控件（多选批量），变量/变体管理；高级用户可切到 CSS-like 文本编辑。**不要求用户手写 CSS**。

**验收**：`.confirm`/`.cancel` 赋给不同按钮；`:hover/:disabled` 正确；变量改为新主色后两类组同步；运行时切换变体；显式覆盖不被覆盖；保存/打开/导出/导入/预览全链。

**待引擎确认**：选择器子集、状态优先级、变量/长度语法、类字段名、变体/重载 API、与显式覆盖的判定。

#### 2026-11-02 设计评审：暂不通过
- B1 `ThemeStyleState` 把所有 set* 当显式会误锁内部/主题派生；需区分 JSON/公开 API/主题/内部同步来源。
- B2 公共控件与内部辅助控件无判定机制；需 theme-eligible/internal 标记，避免误染。
- B3 阴影仅 text-shadow/offset，未见 box shadow 颜色/半径；需收窄或补实现。
- B4 padding 仅 Label/Button/CheckBox；需确认是否满足“间距”需求。
- 版本门禁 CR 与设计冲突；还需 classes 变更/继承/显式覆盖测试。
- 详见 `Temp/CR20261102001_设计评审_2026-11-02.md`。

#### 2026-11-02 版本门禁撤销（用户确认）
- 当前未正式发布，V1 直接支持 CSS-like 新语法；取消 `theme.version`/`theme.features` 要求，旧主题无需版本字段。
- 旧主题/旧布局行为不变；旧引擎 + 新主题仍不承诺（同批配套），但引擎内部对未知字段忽略并诊断。
- 评审中“版本门禁冲突”关闭，不作为阻塞项。

#### 2026-11-02 复核：修订稿有条件通过
- B1 显式来源三分 + ClearThemeOverrides、B2 theme-eligible、B3 box-shadow、B4 padding（Label/Button/CheckBox）通过；V1 无版本门禁确认。
- 实施前补 R1：ApplyTheme 替换主题后必须按新主题重建 baseline，再应用 CSS；SetThemeVariant 同理。
- 补 theme-eligible 内部子树/用户 cell/leading 边界、非支持 padding 诊断、classes/box-shadow 回归测试。
- 详见 `Temp/CR20261102001_复核_2026-11-02.md`。

#### 2026-11-02 设计复核：通过（文档小修）
- R1 baseline、显式来源、theme-eligible、box-shadow、CR2002 padding 委托、V1 无版本门禁均通过。
- 小修：测试 5/8d 的旧 “padding 仅支持控件” 改为 CR2002 交付后通用；§10 Q4 标注已转 CR2002。

#### 2026-11-02 二次复核：通过（文档小修）
- content-padding 基座/委托/测试已对齐；仅需把 `ThemeStyleState` 的 `padding` 位改名为 `content-padding` 位，§10 Q4 标为已确认。

### CR状态
#### 设计器：closed（2026-11-11 用户确认）
#### 引擎：closed（2026-11-11 按引擎确认同步）
#### 2026-11-02 兼容性补充：增量可选、版本标记、旧引擎行为

- **旧布局/旧主题不受影响**：未使用 `classes`/`.class`/后代/属性选择器/`!important` 的现有布局，在新引擎中解析与视觉必须保持现状；类型/类/ID/状态与显式属性的既有优先级不变。
- **新能力全部 opt-in**：没有对应规则/类时零影响；后代选择器、属性选择器、`!important` 仅在被使用时参与匹配。
- **已发布应用**：继续使用原引擎/资源即可；只有新项目使用这些语法时才要求配套新版引擎（沿用“DLL/Binding/宿主同批”政策）。
- **旧引擎 + 新主题**：视为版本不匹配；旧引擎应忽略未知规则/字段并给出诊断，**不崩溃、不覆盖控件显式样式**；不承诺旧引擎支持新选择器。
- **无版本门禁（2026-11-02 用户确认）**：当前尚未正式发布，V1 直接支持 CSS-like 语法；不要求 `theme.version`/`theme.features`。旧主题仍按 fonts/colors 解析；若未来出现版本字段，仅作为前向元数据忽略。
- **新控件字段**（如 `classes`）只在新项目使用；旧布局不产生该字段。新主题/新布局在旧 schema 下可能严格校验失败，属于版本不匹配，需升级引擎/schema。
- **验收补充**：旧主题回归（无新语法→视觉/显式覆盖不变）；旧引擎加载新主题不崩溃并告警；新引擎加载 v1 主题行为不变；含后代/属性/`!important` 的主题仅在声明版本/特性时启用。
- **实现约束**：`!important` 不得改变默认层叠；仅作为显式 opt-in 覆盖；新增选择器必须保证同优先级 source order 与状态优先级不漂移。

### CR状态
#### 设计器：closed（2026-11-11 用户确认）
#### 引擎：closed（2026-11-11 按引擎确认同步）
### CR状态
#### 设计器：closed（2026-11-11 用户确认）
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261102002 通用控件内边距（generic padding）——引擎清单

> 2026-11-11 设计器侧确认关闭；引擎列待引擎方同步。

### 现状
引擎目前只有**容器布局 padding**（HFlow/VFlow/Grid/Anchor 的 Margin）和 Dialog/ColorPicker 的局部 padding；没有面向所有控件的通用内容内边距。CR20261102001 本批仅支持 Label/Button/CheckBox 的文本内缩，Panel/List/Tree/Tab/EditBox/ComboBox/NumericUpDown 等无法统一设置 `padding`。

### CR类型：requirement

### 修订记录

#### 2026-11-02 初次提交CR

**目标**：为全部公开控件提供通用 `padding`（Margin：left/top/right/bottom），使主题 CSS `padding`、控件 JSON `padding`、C ABI/Binding `SetPadding` 使用同一语义。

**建议语义**：
- `ControlImpl` 新增通用 `padding` 属性（默认 0，旧布局零变化）；
- **contentRect = drawRect 内缩 padding（并扣除 border，如适用）**；控件文本/图像/内容按 contentRect 排布或裁剪；
- **容器类**：padding 作为布局子控件的内边距；与现有 `layout.padding` 统一/避免叠加（建议控件级 padding 为外层，layout.padding 为内层，或明确单一来源）；
- **文本类**：Label/Button/CheckBox/EditBox/TextArea/ComboBox/NumericUpDown 等文本在 contentRect 内排布；
- **ListView/TreeView**：padding 作用于整体内容区（含表头/行/节点区域），行/列内部 padding 不作为本批；
- **TabControl**：作用于页内容区；页签条 padding 另议；
- **Image/Actor/Shape**：默认不改绘制内容；如需内缩需明确裁剪/缩放语义；
- **裁剪/命中**：内容裁剪到 contentRect，控件自身命中范围不变；子控件/滚动条不得越界；
- **最小尺寸**：padding 不得超过控件尺寸；异步/运行时设置时钳制，必要时诊断；
- **CSS-like 主题**：`padding: 6` / `"6 12"` / `"t r b l"` 映射到通用属性（CR20261102001 的 padding 限制在新 CR 交付后解除）；
- **优先级**：控件显式 padding > 主题规则；状态伪类不适用 padding。

**API/JSON**：
- JSON `"padding": {"left":..., "top":..., "right":..., "bottom":...}` 或数字/字符串简写；
- C ABI `SetPadding/GetPadding`（或通用 SetString 解析）；Binding 同步；
- schema/文档/测试同步。

**验收**：
- 对 Button/Label/EditBox/ComboBox/NumericUpDown/Panel/ListView/TreeView/TabControl 等分别设置 padding，文本/内容/子控件位置正确；
- 旧布局默认 0 无回归；padding 过大/负值失败或钳制；
- 主题 CSS 与显式属性一致；运行时修改不破布局/焦点；
- 容器 padding 与 layout.padding 不重复叠加；滚动/裁剪/命中正常。

**待引擎确认**：
- 控件级 padding 与现有布局 padding 的合成顺序；
- ListView/TreeView 是整体内容区还是行/单元格级；
- Image/Actor/Shape 是否支持；
- 负值/超尺寸策略；
- 是否与 border 盒模型（content-box/border-box）对齐。

#### 2026-11-02 设计评审：暂不通过
- 阻塞：通用 `padding`（四边/对象）与既有 Dialog `padding`（float、kPadding）同键冲突；schema/SetFloat/SetString/旧 JSON 兼容均未定稿。
- 建议改用 `content-padding`（CSS 仍映射 padding），或 Dialog `dialog-padding` + 兼容别名；需补绝对布局 contentRect、Label margin 叠加、ListView/TreeView hit padding 回归。
- 详见 `Temp/CR20261102001-003_设计复核_2026-11-02.md`。

#### 2026-11-02 二次复核：通过（文档小修）
- `content-padding` 与 Dialog 旧 `padding` 隔离，旧行为零变化；Q9 双 padding 并存语义明确。
- 小修：“Dashboard 新键”改为通用新键；补 Dialog 双 padding 回归；API 名称固定 SetContentPadding/GetContentPadding。

### CR状态
#### 设计器：closed（2026-11-11 用户确认）
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261102003 响应式主题（media queries / 响应式变量）——引擎清单

> 2026-11-11 设计器侧确认关闭；引擎列待引擎方同步。

### 现状
CSS-like 主题目前是静态样式表：规则随主题变体切换，但不会根据窗口尺寸、方向、DPI/缩放等条件重新匹配；没有 `@media` / media condition 语法，也没有“主题随窗口变化自动重算”的机制。设计器预览/导出应用在不同窗口尺寸下无法使用同一套响应式主题。

### CR类型：requirement

### 修订记录

#### 2026-11-02 初次提交CR

**目标**：主题支持响应式条件（媒体查询），在窗口尺寸/方向/缩放变化时自动重新计算并应用样式；覆盖主题变量、样式规则和主题变体，且不覆盖控件显式属性。

**建议语法（V1）**：
```json
"theme": {
  "variables": { "--gap": 8 },
  "styles": [
    { "selector": ".card", "declarations": { "padding": "var(--gap)" } }
  ],
  "media": [
    {
      "query": "(min-width: 800px) and (max-width: 1199px)",
      "variables": { "--gap": 12 },
      "styles": [
        { "selector": ".card", "declarations": { "padding": "var(--gap)" } }
      ]
    },
    {
      "query": "(orientation: landscape)",
      "styles": [ { "selector": ".toolbar", "declarations": { "font-size": 14 } } ]
    }
  ]
}
```
- V1 支持媒体特性：`min-width/max-width/min-height/max-height`、`orientation: portrait|landscape`、`min-scale/max-scale`（或 `min-resolution`，映射实例 DPI/视口缩放）；`and` 组合；`not`/逗号 `or` 暂不做；
- 媒体条件基于**实际视口/窗口像素**（预览/导出应用），不是设计画布逻辑尺寸；设计器需明确设计时预览使用哪个尺寸；
- 媒体块的 `variables` 在基变量上覆盖；`styles` 追加到基样式之后；媒体匹配时按“基主题 → 媒体变量/规则 → 变体”顺序重算；
- 媒体规则与普通规则：先匹配选择器/特异性/source order，再应用所有**当前命中媒体块**；不改变选择器特异性；
- 显式控件属性仍最高；主题媒体重算不得覆盖；
- 变体与媒体可叠加：基主题媒体 + 当前变体媒体；两者冲突时变体后应用（source order），需明确。

**运行时**：
- 监听窗口 resize / 视口缩放 / DPI 变化，重新评估媒体条件并应用（合并到帧末/下一帧，避免每帧重算/抖动）；
- 仅在命中媒体集合或变量变化时重算；保留 rect/焦点/滚动位置，不重建布局；
- 提供 C ABI/Binding：`ApplyTheme`（解析 media）、`SetThemeVariant`、可选 `GetActiveMedia`/`GetResponsiveThemeState`；必要时 `RefreshResponsiveTheme`；
- 主题切换、变体切换、`classes` 变更、运行时 Set* 均与媒体重算正确交互；
- 旧主题/无 media 时零行为变化；旧引擎忽略 media 并诊断，不崩溃。

**设计器 UI（配套）**：
- 主题管理器支持媒体条件列表、断点预设（如 640/800/1200）、变量/规则编辑；
- 预览窗口尺寸变化可触发；设计画布需明确“按设计尺寸/按窗口”；
- 规则列表显示当前生效媒体，避免用户误判。

**验收**：
- 同一主题在窄/宽窗口、横/竖方向、不同缩放档下应用不同变量/样式；
- resize 后样式重新计算，显式覆盖不变，焦点/布局稳定，无逐帧抖动；
- 变体 + 媒体组合；旧主题零回归；非法 query/变量诊断不崩；
- 保存/打开/导出/导入/预览全链；C ABI/Binding/schema/文档/测试同步。

**待引擎确认**：
- V1 媒体特性集合/单位（px 逻辑像素、scale）；
- 是否支持容器查询（container queries）后续版本；
- 媒体 + 变体的精确优先级/合成；
- resize 重算的节流/事件模型；
- 设计器设计尺寸与运行时窗口尺寸的口径。

#### 2026-11-02 补充：Splitter/容器尺寸变化与查询上下文

- **必须触发重算**：Splitter 拖动改变分栏比例、容器/面板布局重排、anchor reflow、控件/容器 rect 变化、窗口 resize、DPI/视口缩放变化，都要重新评估响应式主题；可在帧末/下一帧合并一次，避免拖动中每帧抖动。
- **查询上下文**：
  - `@media` 继续针对实际视口/窗口；
  - Splitter 改变的是**容器可用尺寸**而不是窗口尺寸，因此还需要**容器查询**（`@container`，或等价的 `container-width/height` 条件）作用于最近的布局容器/父容器；否则“重算”不会产生样式变化；
  - V1 至少支持 Splitter 所在的直接容器/面板宽度/高度查询；嵌套容器和更深层祖先作为后续扩展。
- **合成/优先级**：普通规则 → 视口媒体 → 容器查询 → 当前变体（同选择器/同特异性按 source order）；显式控件属性仍最高。
- **Splitter 拖动期间**：建议实时预览但节流；释放时确保一次最终重算。重算不得重建布局/丢焦点/改变滚动位置。
- **设计器**：预览/设计画布的 Splitter 调整均触发；主题管理器显示当前命中的视口/容器条件。
- **验收补充**：拖 Splitter 让面板跨越 640/800/1200 等断点时，内部控件样式切换；窗口 resize 与 Splitter 同时变化时只应用最终组合；嵌套容器行为待确认。
- **待引擎确认**：`@container` 语法/查询上下文、嵌套容器、Splitter 连续拖动的节流策略。

#### 2026-11-02 设计复核：通过（条件）
- media/container、Splitter 触发、dirty 合并、循环防护、API、旧主题兼容通过。
- 条件：依赖 CR2002 最终 `padding` key/contentRect；确认变体/媒体层顺序；补 Splitter 实际拖动与嵌套容器测试。

#### 2026-11-02 二次复核：通过（文档小修）
- media/container、Splitter 触发、dirty、循环防护、变体层序通过；依赖 content-padding/contentRect。
- 小修：§4.7 API 表的 SetPadding/GetPadding 改为 SetContentPadding/GetContentPadding；补 Splitter 连续拖动/嵌套容器实测。

### CR状态
#### 设计器：closed（2026-11-11 用户确认）
#### 引擎：closed（2026-11-11 按引擎确认同步）
### CR状态
#### 设计器：closed（2026-11-11 用户确认）
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261105001 启动性能：LoadLayout / ApplyTheme 耗时与初始化资源日志

### 现状
CornerstoneDesigner 当前启动到首帧约 10.7s（Debug/Release 相近）。测量拆解：
- 主实例 `UICornerstone::Create`：约 0.2–0.5s；期间引擎打印两次 `Loading resources...` / `Loading finished, waiting user starting game...`。
- 主布局 `LoadLayoutFromFile(main_layout.json)`：约 5.8–6.8s。
- 设计器主题 `ApplyTheme(designer_theme.json)`：约 4–5s；将主题临时改为空对象后仍约 5.5s，说明耗时主要来自引擎应用/遍历路径，而不是主题 JSON 内容。
- 两条 Loading 日志不是设计器重复加载布局，也不是日志本身导致慢；重点是布局解析与主题应用。

### CR类型：bug

### 修订记录

#### 2026-11-05 初次提交CR

**建议引擎提供/优化**：
- `ApplyTheme` 空规则/空主题快速路径：无可应用规则时直接返回，避免全量遍历/重建；非空主题尽量一次遍历完成，避免逐控件重复查询。
- `LoadLayout` 性能分析：1920×1080 主布局解析 + 控件创建 + 首次 reflow 分阶段计时；减少重复 schema/属性查找和不必要的布局计算。可在 Release 下保留轻量可关闭的诊断计时。
- 初始化资源日志：确认主实例创建阶段为何出现两次资源加载；若为正常两阶段初始化，请在日志中加阶段前缀区分，避免宿主误判为重复加载；若为重复加载，消除重复。
- 设计器侧当前保持自动应用（用户选择），因此本 CR 不要求设计器改行为；引擎优化后设计器直接受益。

**接口**：不新增公开 API；现有 `LoadLayout`/`ApplyTheme` 行为保持不变。可选诊断 API/日志字段由引擎决定。

**测试**：
- 以 `layouts/main_layout.json` + `layouts/designer_theme.json` 在 Debug/Release 测量：主实例创建、LoadLayout、ApplyTheme、首帧各阶段耗时；目标为启动总耗时显著下降，首帧可交互。
- 空主题、空布局、单控件布局基线；主题规则数量递增（0/10/100/1000）对比；旧主题/旧布局零回归。
- 验证 `auto=2`（含 272 项 IO 自测）、`auto=3`、`validate_layout --strict`；两条初始化日志语义明确，不出现宿主误判。

#### 2026-11-05 设计评审：有条件通过

- 评审对象：`design/CR20261105001_StartupPerformance_Design.md`；评审意见见 `Temp/CR20261105001_StartupPerformance_Design_评审意见.md`。
- 结论：分析方向正确，P0/P1 分层合理；但 P0 3.1.3 不能直接跳过 themeRuntime/显式采集，否则设计器 `LoadLayout → ApplyTheme` 会丢失显式颜色/字体；空主题语义、popup/menu 覆盖、有效主题数据判定需先闭合。
- 放行条件：保留 runtime/显式采集（或先实现等价稀疏存储），明确 `ApplyTheme({})` 语义，补 popup/menu 与“无主题布局后 ApplyTheme”回归，并先做阶段计时再承诺 LoadLayout 收益。

#### 2026-11-05 修订版二次评审：有条件通过

- 评审对象：修订版 `design/CR20261105001_StartupPerformance_Design.md`；意见见 `Temp/CR20261105001_StartupPerformance_Design_评审意见_v2.md`。
- 已闭合：B1 保留 runtime/显式采集；B3 多根 popup/menu；B4 有效主题数据判定。
- 仍阻塞：B2 空主题 baseline 只引用 CR20261102001 设计，但当前源码未发现 ThemeStyleState/themeBaseline 实现，缺数据结构、生命周期、属性和性能预算；建议本 CR 将空主题定义为无操作，或另立 baseline CR。B5 多根容器条件不能共享单个 `m_activeMedia`，需 per-root active 状态并定义 `GetActiveMedia` 多根语义。
- 待补：阶段计时后替换 LoadLayout 估算；补 per-root container、legacy/CSS 旧主题、空主题双路径测试。

#### 2026-11-05 三次评审：有条件通过

- 评审对象：三次修订版 `design/CR20261105001_StartupPerformance_Design.md`；意见见 `Temp/CR20261105001_StartupPerformance_Design_评审意见_v3.md`。
- 已闭合：B1 保留 runtime/采集；B2 空主题 no-op；B3/B4 多根应用与有效数据判定；B5 已给出 per-root ActiveConditions 方向。
- 实施前条件：空主题判定必须在 setTheme 前，no-op 时保留旧 themeRawJson/variant/active；所有重应用入口（ApplyTheme/SetThemeVariant/RefreshResponsiveTheme/Update/ClearThemeOverrides/classes）使用 per-root 条件；定义 GetActiveMedia 格式；补增量加载、variant 响应式、全部显式采集键与阶段计时测试。

#### 2026-11-05 四次评审：通过

- 评审对象：四次修订版；意见见 `Temp/CR20261105001_StartupPerformance_Design_评审意见_v4.md`。
- 结论：通过；B1~B5 已闭合，可进入 P0 实施。
- 实施前文字修正：§3.1.3 与 §3.1.5 对 `themeRawJson` no-op 语义矛盾，统一为 no-op 保留旧值；明确 `LoadLayout` 为整树替换或增量语义，建议直接选整树替换。

#### 2026-11-05 同步验证

- 同步 DLL：`UICornerstone.dll` SHA256 `d83ce0b689a87f73d8b656ce54a031cea08df0fc5a14487b3e1e7fc141c6d3e9`（Debug/Release 均已复制）。
- 构建/回归：Debug/Release `auto=2` 272/0、Debug `auto=3` REPORT-OK、`validate_layout --strict` PASS；引擎 `test_cr_theme` RESULT OK。
- Release 启动实测（临时探针，已移除）：主实例 305ms、LoadLayout 3.9s、最近菜单 4.08s、ApplyTheme 0.90s、首帧前约 5.0s；空 `designer_theme.json` no-op 时约 3.83s。相较基线约 10.7s 明显改善。
- 未闭合实现项：`UICornerstoneAPI.cpp:3688` 的 classes/theme-role 变更仍调用 `applyControl(c)`（`ThemeStyle.cpp:616` 使用 `m_benchActive`），popup/menu 控制未按 per-root 条件重算；`hasResponsiveData` 当前未被 `applyThemeAllRoots` 使用，设计中的无响应式跳过尚未落地。
- 子模块：目录当前未初始化（`git submodule status` 为 `-dbef739`），DLL 已同步但无新子模块提交/父仓 gitlink 更新。

#### 2026-11-05 二次同步验证（f48f）

- 同步 DLL：`UICornerstone.dll` SHA256 `f48fcf553a3d5ae2a5ea6b84efbbcce13116bb45cbcd725234256f14ead59830`（Debug/Release 均已复制）。
- 已确认修复：classes/theme-role 走 `applyThemeControlInRoot`；`applyThemeAllRoots` 在无响应式数据时跳过条件扫描；空主题 no-op / 显式覆盖 / per-root container 行为由 `test_cr_theme` 覆盖。
- 回归：Debug/Release `auto=2` 272/0、Debug `auto=3` REPORT-OK、`validate_layout --strict` PASS；引擎 `test_cr_theme` RESULT OK。
- Release 启动实测（临时探针已移除）：主实例 225ms、LoadLayout 3.81s、最近菜单 4.01s、ApplyTheme 0.91s、首帧前约 4.92s。
- 子模块仍为 `-dbef739` 未初始化，DLL 同步尚无新子模块提交/父仓 gitlink 更新。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261105002 控件构造与主题显式回放重复资源重建性能优化

### 现状

CR20261105001 落地后设计器 Release 启动约 4.92s：
- `LoadLayout(main_layout.json)`：约 3.81s；
- `ApplyTheme(designer_theme.json)`：约 0.91s；
- JSON 解析已不是瓶颈：LayoutParser JSON 约 1.3ms，主题 JSON 解析 + `setTheme` <1ms。

临时插桩分析（`Temp/CR20261105001_启动性能分析.md`）：
- `LoadLayout`：控件树解析/构造约 2.9–3.2s，字体继承约 0.20s；Label 样本约 40–54ms（构造约 10ms、旧主题字体/颜色约 10ms、通用属性约 10–21ms、caption/布局约 10–12ms）；Button 约 20–22ms，Combo/TextArea 约 80ms。
- `ApplyTheme`：base 规则应用约 0.76–0.80s；其中 CSS `applyValue` 接近 0ms，**`replayExplicit` 占绝大部分**；Label 约 9.7ms、Button 约 9.5ms、Combo/Edit 约 19ms、MenuBar 约 50ms。`main_layout.json` 中显式 `font {name,size}` 被重复回放。
- `Label::setFont`/`setFontSize`/`setCaption` 等 setter 会调用 `recreate()`；布局解析和显式回放过程中同一控件被多次重建，字体资源反复释放/加载。

结论：当前 4.92s 主要不是 JSON 解析，而是**控件构造/属性写入阶段重复 create/字体资源重建**。JSON 预编译不能解决该问题；本 CR 聚焦资源生命周期与批量应用。

### CR类型：requirement

### 修订记录

#### 2026-11-05 初次提交CR

**建议引擎优化**：

1. **解析/主题应用批处理**：为 LayoutParser 与 ApplyTheme 增加内部批量作用域（例如 `BeginBatch/EndBatch` 或 RAII），期间合并 `recreate()`、字体释放、reflow 和文本布局；一次遍历结束后统一刷新。
2. **setter 去重**：`setFont`/`setFontSize`/`setCaption`/颜色/`content-padding` 等值未变化时直接返回；不要无条件 `releaseFont()`/`recreate()`。
3. **`replayExplicit` 跳过等值写入**：回放前读取当前值，显式值与运行时相同则跳过；尤其 font/font-size/content-padding，避免 ApplyTheme 每次重新触发字体重建。
4. **字体/文本资源缓存**：按 FontName + size + style + renderer 共享字体句柄或字形缓存；同字体控件不重复加载；控件销毁时仅释放引用。
5. **LayoutParser 两阶段化**（如可行）：先构造控件/解析属性，再统一 `create()`/reflow；避免构造、默认主题、通用属性、显式属性各自触发一次重建。
6. **可选诊断**：保留默认关闭的阶段计时（已有 CR20261105001 诊断可复用），报告 parse/tree/inherit/theme/replay 分项；不改变公开 API。

**不建议**：为当前 148 控件、145KB 布局做 JSON 预编译/二进制布局缓存；JSON 解析约 1.3ms，收益可忽略。若未来布局规模增长，另行评估编译缓存。

**接口**：不新增公开 API；批量作用域、去重、字体缓存均为引擎内部实现。诊断可沿用日志/环境变量。

**测试/验收**：
- 同一 Release、同一 `main_layout.json`/`designer_theme.json` 复测：建议目标 `LoadLayout` ≤2.8s、`ApplyTheme` ≤0.4s、启动到首帧 ≤3.5s；若达不到需给出分项数据及后续方案。
- 显式字体/颜色/padding 仍优先于主题；空主题 no-op、变体、media/container、popup/menu 行为零回归。
- 字体资源缓存不得泄漏；控件重复销毁/重建、切换项目、预览窗口、多次 ApplyTheme 均稳定。
- 回归：Debug/Release `auto=2`（272/0）、`auto=3`、`validate_layout --strict`、`test_cr_theme`；启动耗时不以单次抖动判定。

#### 2026-11-05 设计评审：有条件通过

- 评审对象：`design/CR20261105002_ResourceRebuild_Design.md`；意见见 `Temp/CR20261105002_ResourceRebuild_Design_评审意见.md`。
- 方向认可：等值短路、批处理、字体复用、两阶段创建顺序合理；TextRenderer 已有字体缓存。
- 实施前必须补齐：B1 batch 覆盖 LayoutParser 直接 `create()`；B2 等值短路检查资源有效性（字体未加载/内部 caption 未建）；B3 `EditText::setText` 相同文本仍需保留光标/选区语义；B4 显式回放比较基于最终值、getter 不可用时不跳过、保留最终回调。
- 建议补 ClearThemeOverrides/classes 的 batch 入口、父→子 flush 顺序、异常/batch 嵌套和完整验收矩阵。

#### 2026-11-05 修订版二次复核：有条件通过

- 评审对象：修订版 `design/CR20261105002_ResourceRebuild_Design.md`；意见见 `Temp/CR20261105002_ResourceRebuild_Design_复核意见_v2.md`。
- 已闭合：B1 直接 create 纳入 batch；B2 资源有效性；B3 SetText 光标/选区；B4 最终值/四态比较/回调；batch 范围和父→子 flush 已补。
- 实施前仍需：B5 所有 parse create/内部复合控件/setRect/reflow 的入口清单；B6 flush 最终一致性、回调自激/回到原值、create 失败；B7 getter/规范化比较（font/padding/四态颜色/font-style）。
- 建议 equal-skip 默认“不确定就写入”，并报告 equal-skip 命中数与 create/recreate 次数。

#### 2026-11-05 修订版 v2 三次复核：通过

- 评审对象：修订版 v2 `design/CR20261105002_ResourceRebuild_Design.md`；意见见 `Temp/CR20261105002_ResourceRebuild_Design_复核意见_v3.md`。
- B5/B6/B7 已补齐；同意进入 P0 实施。
- 实施约束：B5 两个方案（parser 删除 create / batch pending）必须选定一个并固定，建议统一 batch pending；B6 create 失败重试的触发条件与销毁清理要落实；B7 equal-skip 必须有明确 getter + 规范化，不确定则写入。

#### 2026-11-06 同步验证：通过（性能目标达成）

- 同步 DLL：`UICornerstone.dll` SHA256 `ad2a4945c6c59cb7444924e082c535e2f6c1ca5617aff8d029bc68dce244ee69`。
- Release 启动实测：主实例 414ms、LoadLayout 约 2.44s、ApplyTheme 约 0.067s、首帧前约 3.11s（目标 LoadLayout ≤2.8s、ApplyTheme ≤0.4s、启动 ≤3.5s，均达成）。
- 回归：Debug/Release `auto=2` 272/0、Debug `auto=3` REPORT-OK、`validate_layout --strict` PASS、引擎 `test_cr_theme` OK。
- 说明：源码中已见 `explicitValueMatches` 等值回放/字体等值短路；未检索到显式 `LayoutBuildBatch/ThemeApplyBatch` 符号，性能目标仍达成。若 batch 未实施，建议引擎在交付说明中注明实际采用方案。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261105003 窗口可见性 API：创建期隐藏与运行期显示/隐藏

### 现状

设计器启动 Launcher 需要主窗口在 ready 前隐藏：

- 当前 `UICornerstone_GetNativeWindowHandle()` 仅在 SDL3 后端直接返回 `SDL_Window*`；SFML/raylib 不是 SDL_Window，不能作为跨后端契约。
- 引擎没有创建期隐藏标志；宿主只能在 `Create` 后调用 `SDL_HideWindow`，可能出现一帧窗口闪烁、抢 Launcher 焦点。
- 引擎没有通用的 `SetWindowVisible`；非 SDL3 后端无法在不重建实例的情况下显示/隐藏窗口。

设计文档：`design/09_启动Launcher设计.md`（v0.2）；引擎评审：`requirements/09_启动Launcher设计_引擎评审_2026-11-05.md`。

### CR类型：requirement

### 修订记录

#### 2026-11-05 初次提交CR

**建议引擎提供**：

1. `UIWindowFlags::Hidden`（对齐 SDL_WINDOW_HIDDEN；SFML/raylib 按后端能力实现或明确返回不支持），用于 `Create` 时直接隐藏窗口，避免首帧闪烁和焦点抢占。
2. `UICornerstone_SetWindowVisible(UIInstance instance, int visible)`：
   - 1=显示，0=隐藏；成功 1 / 失败 0；
   - 不重建实例/后端/控件，不改变焦点以外的布局；
   - headless/无窗口实例返回 0；
   - SDL3/SFML/raylib 各自实现，无法实现时返回 0 并诊断。
3. Binding：`UICornerstone::SetWindowVisible(bool)`（或等价封装），并在头文件/手册标注 backend 限制。
4. 可选：`GetWindowVisible` 查询，便于启动流程断言。

**接口**：新增窗口标志与 C ABI/Binding API；不改变现有 `Create`/`Show` 语义；旧代码不传 Hidden 时行为不变。

**测试/验收**：
- `Create(WithWindowFlags(Hidden))` 首帧不可见，无闪烁/抢焦点；
- `SetWindowVisible(0/1)` 显示/隐藏往返，控件、焦点、布局、主题状态保持；
- SDL3 全链路；SFML/raylib 按实现返回结果并诊断；
- headless 返回 0；非法实例不崩；
- Launcher ready 前隐藏、ready 后显示；Designer 直接启动（不传 Hidden）行为不变；
- Binding/API/文档/schema 同步；回归 `auto=2`、`auto=3`、`validate_layout --strict`。

#### 2026-11-05 设计评审：有条件通过

- 评审对象：`design/CR20261105003_WindowVisibility_Design.md`；意见见 `Temp/CR20261105003_WindowVisibility_Design_评审意见.md`。
- 方向认可：Hidden + SetWindowVisible/GetWindowVisible、三后端差异、headless/旧 DLL 降级、Launcher 集成均已覆盖。
- 实施前必须补：B1 子视口（`owner != nullptr`/`ownsBackend=false`）禁止操作，否则会隐藏主窗口；B2 GetWindowVisible 本地/OS 语义；B3 各后端 Hidden 首帧/全局窗口约束；B4 Launcher 新 API 不可用时降级不得隐藏残留。
- 补 owner/子视口、headless、SFML/raylib、Launcher ready 无闪烁验收后放行。

#### 2026-11-05 修订版二次复核：有条件通过

- 评审对象：修订版 `design/CR20261105003_WindowVisibility_Design.md`；意见见 `Temp/CR20261105003_WindowVisibility_Design_复核意见_v2.md`。
- B1 子视口保护、B2 GetWindowVisible 本地语义、B3 三后端细节、B4 Launcher 降级已闭合，设计主体通过。
- 实现前确认：raylib `SetWindowState/HideWindow` 实际隐藏能力；`SetWindowVisible` 幂等；`GetWindowVisible` 空指针；headless/子视口组合边界；SFML 首帧闪烁记录；旧 DLL 诊断只一次。

#### 2026-11-05 修订版 v2 三次复核：通过

- 评审对象：修订版 v2；意见见 `Temp/CR20261105003_WindowVisibility_Design_复核意见_v3.md`。
- B1~B4 已闭合；子视口/共享实例、本地可见性、幂等/空指针、三后端和 Launcher 降级均明确。
- 实施注意：raylib 运行期隐藏能力实测；SFML 首帧闪烁；§5 测试编号重复；Create 复用窗口的 Hidden 行为；失败诊断/非法实例。

#### 2026-11-06 同步验证：通过

- 同步 DLL：`ad2a4945c6c59cb7444924e082c535e2f6c1ca5617aff8d029bc68dce244ee69`（Debug/Release 已复制）。
- 绑定探针：`Create(UIWindowFlags::Hidden)` 初始可见性 0；`SetWindowVisible(true/false)` 均返回 1 且状态正确；子视口 `SetWindowVisible` 返回 0。
- 源码确认 `Set/GetWindowVisible` 仅允许 `owner==nullptr && ownsBackend==true`；SDL3 实现使用 SDL_HideWindow/ShowWindow；raylib 使用 Set/ClearWindowState；SFML setVisible。
- 回归：Debug/Release `auto=2` 272/0、Debug `auto=3` REPORT-OK、strict PASS、`test_cr_theme` OK。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261105004 跨平台窗口外观 API：Borderless + AlwaysOnTop

### 现状

Launcher 需要无标题栏/关闭按钮并保持置顶：

- 当前 SDL3 `GetNativeWindowHandle()` 返回的 `SDL_Window*` 归属引擎后端上下文；宿主 Launcher 再动态加载一份 SDL3 时，`SDL_GetWindowFlags` 返回 0，`SDL_SetWindowBordered/SDL_SetWindowAlwaysOnTop` 失败。
- 引擎已有 `UIWindowFlags::Hidden` / `SetWindowVisible`（CR20261105003），但没有创建期无边框和运行期置顶能力。
- 当前 Launcher 使用 Win32 `EnumWindows/SetWindowLongPtr/SetWindowPos` 临时兜底，不能作为跨平台接口。

### CR类型：requirement

### 修订记录

#### 2026-11-06 初次提交CR

**建议引擎提供**：

1. `UIWindowFlags::Borderless`（对齐 `SDL_WINDOW_BORDERLESS`，值 `0x10`）：
   - 创建期无标题栏与关闭按钮；
   - SDL3/SFML/raylib 各自映射；无法创建期实现的后端返回/诊断明确降级。
2. `UICornerstone_SetWindowAlwaysOnTop(UIInstance, int onTop)`：
   - 运行期置顶/取消置顶；成功 1/失败 0；
   - 幂等；仅 owner 独立窗口允许，子视口/headless 返回 0；
   - 不重建实例/控件，不改变布局/焦点字段。
3. 可选 `UICornerstone_GetWindowAlwaysOnTop(UIInstance, int*)`，语义同 `GetWindowVisible`，返回引擎本地状态。
4. Binding：`UIWindowFlags::Borderless`、`SetWindowAlwaysOnTop(bool)`、可选 `IsWindowAlwaysOnTop()`。
5. 保持现有 `Hidden/SetWindowVisible` 语义与后端能力约定；不要求宿主直接使用 native handle。

**接口约束**：

- 不新增平台头文件依赖；C ABI/Binding 由引擎封装。
- 后端不支持时返回 0 并诊断，禁止假成功；旧 DLL 缺入口时 Binding 返回 false、诊断一次。
- `SetWindowAlwaysOnTop` 只影响窗口层级，不改变窗口尺寸/位置/缩放/控件树/主题。
- 线程：与现有 UI 帧循环同线程。

**测试/验收**：
- `Create(WithWindowFlags(Borderless))`：无标题栏/关闭按钮，首帧无边框闪烁；控件树/布局/主题正常。
- `SetWindowAlwaysOnTop(1/0)`：置顶往返、幂等；不影响子视口/headless；非法实例不崩。
- SDL3 全链路；SFML/raylib 按后端能力实现或明确返回 0；文档标注能力矩阵。
- Launcher 去掉 Win32 窗口样式兜底后，ready 前隐藏、ready 后显示、无标题栏、置顶、ready/失败/超时行为不变。
- Binding/API/手册/schema 同步；回归 `auto=2`、`auto=3`、`validate_layout --strict`、`test_cr_theme`。

#### 2026-11-06 设计评审：有条件通过

- 评审对象：`design/CR20261105004_WindowAppearance_Design.md`；意见见 `Temp/CR20261105004_WindowAppearance_Design_评审意见.md`。
- 已认可：Borderless/AlwaysOnTop、子视口拒绝、SFML 不支持返回 0、raylib headless。
- 阻塞：B1 缺 `SetWindowForeground/RaiseWindow`，无法完全移除 Win32 前台激活；B2 Borderless 未承诺无系统阴影，当前仍依赖 DWM/SetWindowRgn；B3 `UIBackendCallbacks` 追加函数缺 structSize/版本，旧 backend DLL ABI 不安全；B4 三后端运行期探针未做。
- 建议：B1/B2 并入 CR05004；进程启动继续归 LauncherPlatform。

#### 2026-11-06 修订版二次复核：有条件通过

- 评审对象：修订版；意见见 `Temp/CR20261105004_WindowAppearance_Design_复核意见_v2.md`。
- B1 前台激活、B2 阴影边界、B4 运行期探针已闭合。
- B3 仍矛盾：旧核心 `BackendManager.cpp` 拒绝 `version != 1`，新后端 DLL(version=2)+旧核心不会“忽略”，会直接失败。需改为明确不支持并安全失败，或设计新的版本配套机制；新核心+旧 DLL 版本>=2 读取规则需测试。
- 其它：Launcher 的 CreateProcess/PID/进度仍归 LauncherPlatform；Windows DWM 阴影仍由平台层处理。

#### 2026-11-06 三次复核：有条件通过

- 评审对象：修订版 v2；意见见 `Temp/CR20261105004_WindowAppearance_Design_复核意见_v3.md`。
- B2/B3/B4 已闭合；新 core 接受 version 1/2、旧 core 安全失败、探针门禁明确。
- 剩余阻塞：`UIBackendCallbacks` v2 未列 `setWindowForeground`，插件/`CallbackWindow` 无法实现前台激活；需追加字段、CallbackWindow 转发、v1/v2 读取门禁与测试。
- B2 不承诺去除 DWM 阴影；Launcher 平台层仍保留；进程启动仍归 LauncherPlatform。

#### 2026-11-06 修订版 v3 四次复核：通过

- 评审对象：修订版 v3；意见见 `Temp/CR20261105004_WindowAppearance_Design_复核意见_v4.md`。
- B1 回调表 foreground 已补；B2/B3/B4 已闭合；结论通过。
- 剩余文字修正：§8 B3 响应行仍写“新 DLL/旧核心忽略”，应统一为“安全失败”。
- 实施门禁：三后端运行期探针先做；`BackendManager` 接受 version 1/2；CallbackWindow v1/v2 门禁；Windows DWM 阴影与进程启动仍归 LauncherPlatform。

#### 2026-11-08 同步验证：通过

- 同步 DLL：`UICornerstone.dll` SHA256 `3a53d466b01f2c6433b5d0b8cd2b2d8e382d3fa9978391240301f342ab12c35f`（Debug/Release 已复制）。
- 引擎测试：`test_window_visibility` 全部 OK（hidden/show、AlwaysOnTop、Get、Foreground、子视口拒绝、Borderless+Hidden）；`test_window` 9/9；`test_cr_theme` OK。
- Designer 回归：Debug/Release `auto=2` 272/0、Debug `auto=3` REPORT-OK、strict PASS。
- Launcher：仍使用 Win32 `CreateProcessW` + 平台阴影/进程层；CR05004 的 Borderless/AlwaysOnTop/Foreground 已具备，后续可移除窗口样式/置顶/前台 Win32 兜底。
- 子模块仍为 `-cd9038b` 未初始化，DLL 已同步但无新 gitlink。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261108001 启动器剩余 Win32 能力封装：窗口阴影 + 宿主进程/路径

### 现状

CR20261105003 已封装窗口 Hidden/SetWindowVisible；CR20261105004 已封装 Borderless/AlwaysOnTop/Foreground。Launcher 仍直接使用以下 Windows API：

- 窗口阴影/装饰：`EnumWindows`、`SetWindowLongPtr`、`GetClassLongPtr`、`CS_DROPSHADOW`、`SetWindowRgn`、`DwmSetWindowAttribute`、`DwmExtendFrameIntoClientArea`；
- 前台/窗口查找：`GetWindowThreadProcessId`、`IsWindowVisible`、`ShowWindow`、`SetWindowPos`、`SetForegroundWindow`、`SetActiveWindow`、`BringWindowToTop`（CR05004 只能移除其中一部分）；
- 进程：`CreateProcessW`、`PROCESS_INFORMATION`、`CREATE_NO_WINDOW`、`WaitForSingleObject`、`TerminateProcess`、`CloseHandle`、Toolhelp32 `Process32First/Next`；
- 路径/错误：`GetModuleFileNameW`、`MultiByteToWideChar`、`MessageBoxW`。

其中 CR05004 明确不承诺无 DWM 阴影，因此 Windows 阴影代码仍留在 LauncherPlatform；进程启动也不是 UI 引擎职责。

### CR类型：requirement

### 修订记录

#### 2026-11-08 初次提交CR

**建议引擎分两部分处理**：

**A. 窗口阴影/非客户区能力（建议纳入窗口 API）**

1. `UIWindowFlags::NoShadow`（或 `Borderless` 的附加语义）：
   - Windows 下由引擎统一处理 `CS_DROPSHADOW`/DWM/窗口 region，宿主不再直接碰 DWM；
   - SDL3 实现跨平台可用；SFML/raylib 不支持时返回/诊断明确；
   - 与 Borderless/Hidden 组合：创建期无标题栏、无关闭按钮、无系统阴影；
   - 若无法跨后端统一，至少提供 `SetWindowShadowEnabled(bool)` 并在能力矩阵标注平台限制。
2. 保持 CR05004 的 Borderless/AlwaysOnTop/Foreground；Launcher 不再直接调用 DWM/EnumWindows/SetWindowLongPtr。

**B. 宿主进程/路径能力（建议由独立 Host/Platform 模块或引擎可选工具提供）**

3. 进程启动/等待/终止：
   - 输入 exe、args、workdir、stdout/file progress 选项；
   - 返回 PID/进程句柄；支持 wait/kill/close；
   - 跨平台实现（Win32 CreateProcess / POSIX spawn / SDL3 Process）；
   - 宿主不直接使用 `CreateProcessW`/`PROCESS_INFORMATION`/Toolhelp32。
4. 可执行文件目录/当前模块路径与 UTF-8 转换：
   - 提供宿主可用的 `GetExecutableDirectory`/`GetBasePath`（或明确推荐使用 SDL3 API）；
   - 错误提示 UI 由 Launcher 自己的 loading UI 承担，不要求引擎封装 MessageBoxW。
5. 若不希望 UI 引擎承担进程生命周期，请在设计中明确“进程/路径归 LauncherPlatform，不由引擎提供”，避免后续再按本 CR 追问。

**接口约束**：
- 不改变现有 `Create/Show/SetWindow*` 语义；旧宿主 flags=0 行为不变。
- 旧 DLL 缺新增入口时 Binding 返回 false/诊断一次。
- 线程：与现有 UI 帧循环同线程；进程回调不阻塞 UI 线程。
- 窗口阴影能力若仅 Windows 支持，必须标注 backend/平台矩阵，不假成功。

**测试/验收**：
- SDL3 Borderless+Hidden+NoShadow（如实现）：首帧无标题栏/关闭按钮/系统阴影；Show/Hide 往返；控件/布局/主题/焦点字段不变。
- Launcher 去掉 Win32 `EnumWindows/SetWindowLongPtr/SetWindowPos/DWM` 后，ready 前隐藏、ready 后显示、无标题栏、置顶/前台、失败/超时行为不变。
- 进程 API：启动、PID 正确、wait/exit code、kill、stdout/文件进度、超时/失败；路径含空格/中文；多次启动稳定。
- SFML/raylib/headless 按能力返回；旧 DLL 降级；静态/插件模式一致。
- 回归 `test_window_visibility`、`test_window`、`auto=2`、`auto=3`、strict、`test_cr_theme`。

#### 2026-11-08 设计评审：有条件通过

- 评审对象：`design/CR20261108001_LauncherRemainingWin32_Design.md`；意见见 `Temp/CR20261108001_LauncherRemainingWin32_Design_评审意见.md`。
- A（NoShadow）：方向认可；需补 best-effort 验收口径、首次显示前完成 DWM/region 处理、所有 backend/callback 路径 mask 0x08000000。
- B（进程/路径/MessageBoxW）：同意不纳入 UI 引擎，继续由 LauncherPlatform 负责；本 CR 不能宣称完全去除 Win32。
- 结论：补 B1~B3 后可实施。

#### 2026-11-08 修订版复核：有条件通过

- 评审对象：修订版设计；意见见 `Temp/CR20261108001_LauncherRemainingWin32_Design_复核意见_v2.md`。
- 前次 B1~B4 已闭合；新增 B5（NoShadow 未带 Hidden 时可能已显示，建议内部隐藏创建或明确仅支持 Hidden）、B6（核心保留 NoShadow 给 backend，只在原生 API 前 mask）、B7（HWND 获取失败安全降级）。
- 补 B5~B7 后可实施；进程/路径边界维持不纳入引擎。

#### 2026-11-08 修订版 v2 复核：有条件通过

- 评审对象：修订版 v2；意见见 `Temp/CR20261108001_LauncherRemainingWin32_Design_复核意见_v3.md`。
- B5/B6/B7 已闭合；剩余 B8（硬性验收“首帧无可见阴影”与 best-effort 冲突，需改为“显示前已处理 + 记录平台限制”）及 B9（内部隐藏创建后的可见状态一致性）。
- 补 B8、确认 B9 后可实施；进程/路径仍归 LauncherPlatform。

#### 2026-11-08 修订版 v3 设计复核：通过

- 评审对象：修订版 v3；意见见 `Temp/CR20261108001_LauncherRemainingWin32_Design_复核意见_v4.md`。
- B1~B9 已闭合；设计阶段通过。
- 实施后仍需验证：NoShadow 到 backend、原生 flags mask、两条首帧路径、HWND 失败降级、旧 flags=0 回归。
- 进程/路径/错误 UI 仍归 LauncherPlatform。

#### 2026-11-08 实施验证：设计器集成完成

- 同步 DLL：`UICornerstone.dll` SHA256 `69f71b818af31c26eeafcd56c9d72f846205f3525f8fa9910be20eec8b2798b5`（subModules/Debug/Release 一致）。
- 引擎测试（release DLL）：`test_window_visibility` RESULT OK（含 borderless+hidden+no-shadow、borderless+no-shadow 可见、HWND 初始）；`test_window` 9/9。
- Designer 回归：Debug/Release `auto=2` 完成；Debug `auto=3` REPORT-OK；strict PASS。
- Launcher 集成：`Borderless|Hidden|NoShadow` + `SetWindowAlwaysOnTop/SetWindowForeground`；移除 Launcher 的 DWM/EnumWindows/SetWindowLongPtr/SetWindowRgn 兜底；ready 后不再枚举/抢占子窗口；`launcher.log` 记录 `ready: pid=...`。
- 仍保留 LauncherPlatform：`CreateProcessW`/Toolhelp/路径转换/错误 MessageBoxW；符合设计 B 边界。
- 子模块仍未初始化（`-cd9038b`），新 DLL 无 release commit/gitlink；当前改动未提交。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261109001 Launcher 任务栏隐藏：引擎窗口 Utility 标志

### 现状

Launcher 已使用 `UIWindowFlags::Borderless | Hidden | NoShadow`，并通过 `SetWindowAlwaysOnTop/SetWindowForeground` 管理窗口外观；原先用于隐藏任务栏/Alt+Tab 的 Win32 `WS_EX_TOOLWINDOW` 已随 CR20261108001 的窗口样式清理移除。

当前引擎没有 Utility/SkipTaskbar 能力，Launcher 会重新出现在任务栏和窗口列表；若继续用 Win32 需重新引入 `SetWindowLongPtrW(WS_EX_TOOLWINDOW)`，与“窗口外观由引擎封装”的方向冲突。

SDL3 已提供原生 `SDL_WINDOW_UTILITY`（0x00020000），语义为“utility window，不显示在任务栏和窗口列表”；引擎只需暴露该标志并透传，Windows 下 SDL3 通常会应用 `WS_EX_TOOLWINDOW` 等价效果。**实现可行性较高，主要风险在非 SDL3 后端和平台差异。**

### CR类型：requirement

### 修订记录

#### 2026-11-09 初次提交CR

**目标**：

- 新增应用层窗口标志 `UIWindowFlags::Utility`（`UICORN_WINDOW_FLAG_UTILITY = 0x00020000`，与 `SDL_WINDOW_UTILITY` 对齐）；
- Launcher 使用 `Utility | Borderless | Hidden | NoShadow`，不在任务栏/窗口列表显示，仍可显示、置顶、前台、无标题栏/阴影；
- 不引入新的运行期 API，不改 BackendCallbacks 版本；旧宿主 flags=0 行为不变。

**接口/实现建议**：

1. `UICornerstoneAPI.h` 增加 `#define UICORN_WINDOW_FLAG_UTILITY 0x00020000u /* SDL_WINDOW_UTILITY */`；`Window.h`/Binding 暴露 `UIWindowFlags::Utility`。
2. SDL3 backend 将 Utility 原样传给 `SDL_CreateWindowAndRenderer`；仅创建期消费，不新增 SetUtility。
3. SFML/raylib：无对应跨平台能力，**mask 后忽略并诊断一次**，不得透传未知位；headless 无意义。
4. CallbackWindow/BackendCallbacks 路径保留 Utility 位给新 backend；旧 backend 忽略未知位不崩溃；核心不得在进入 backend 前把 Utility 剥掉（与 CR20261108001 的 NoShadow 处理一致）。
5. `NoShadow` 仍在首次显示前处理；`Utility` 与 `Borderless | Hidden | NoShadow` 组合必须可用；`SetWindowAlwaysOnTop/SetWindowForeground` 对 Utility 窗口继续有效。
6. 文档/能力矩阵标注：SDL3 Windows 实际支持；SDL3 其他平台按 SDL3 语义；SFML/raylib 不支持；不承诺跨后端一致。

**测试/验收**：

- Windows SDL3：`Utility | Borderless | Hidden | NoShadow` 创建；任务栏和 Alt+Tab 不出现 Launcher；窗口显示/隐藏、置顶、前台、无标题栏/阴影、焦点/控件布局正常。
- `Utility | Borderless | NoShadow`（无 Hidden）内部隐藏处理后再显示，首帧无标题栏/关闭按钮；NoShadow 仍 best-effort。
- SFML/raylib/headless：Utility 诊断忽略、窗口正常创建、不崩溃；原生 flags 不含 0x00020000。
- 旧 flags=0 行为不变；静态/插件模式；回归 `test_window_visibility`、`test_window`、`auto=2`、`auto=3`、strict、`test_cr_theme`。
- Launcher `auto=2` ready 后退出，任务栏无残留图标；失败/超时/取消路径不回归。

**边界**：

- 本 CR 只增加窗口 Utility/SkipTaskbar 能力；进程启动/路径/错误 UI 仍归 LauncherPlatform（CR20261108001 B 已明确）。
- 若 SDL3 Windows 的 Utility 仍出现在任务栏，需在设计中明确 fallback（例如 backend 内部应用 `WS_EX_TOOLWINDOW`），但不得让 Launcher 重新直接调用 Win32。

#### 2026-11-09 设计评审：有条件通过

- 评审对象：`design/CR20261109001_LauncherUtility_Design.md`；意见见 `Temp/CR20261109001_LauncherUtility_Design_评审意见.md`。
- 方向认可：SDL3 `SDL_WINDOW_UTILITY` + Windows backend fallback，SFML/raylib mask 诊断。
- 需补 B1：Utility 不带 Hidden/NoShadow 时可能先出现在任务栏，应内部隐藏创建后再显示，或明确仅支持 Hidden。
- 需补 B2：fallback 在首次显示前、SetWindowLongPtr 后 SWP_FRAMECHANGED、HWND/style 失败安全、与 NoShadow 顺序固定。
- B3/B4：Utility 原生 flags/mask 验证、任务栏/Alt+Tab 验收记录。

#### 2026-11-09 修订版 v1 设计复核：通过

- 评审对象：修订版 v1；意见见 `Temp/CR20261109001_LauncherUtility_Design_复核意见_v2.md`。
- B1~B4 已闭合；设计阶段通过。
- 实施后验证：Utility 原生 flags/mask、三条首帧路径、任务栏/Alt+Tab/Win+Tab、EXSTYLE 幂等 fallback、Show/Hide/AlwaysOnTop/Foreground 与回归。
- 进程/路径仍归 LauncherPlatform。

#### 2026-11-09 Utility 联调：部分通过，发现 binding 交付缺口

- 同步 DLL：`UICornerstone.dll` SHA256 `e805073f8e2e5979256100d92c640f84dcc7b0e40c7701effc20e22d67c2bcf3`（subModules/Debug/Release 一致）。
- 引擎测试（release DLL）：`test_window_visibility` Utility/borderless/no-shadow 组合 7 项 OK；`test_window` 9/9。
- 实测 EXSTYLE：Utility 窗口 `WS_EX_TOOLWINDOW=True`、`WS_EX_APPWINDOW=False`（测试程序与 Launcher 窗口均为 0x188）；确认 `WS_EX_TOOLWINDOW` fallback/原生生效。
- Designer：Debug/Release auto=2、auto=3 REPORT-OK、strict PASS；Launcher auto=2 ready。
- **缺口**：`subModules/UICornerstone/binding/include/UICornerstone.h` 未暴露 `UIWindowFlags::Utility`，只有 `UICORN_WINDOW_FLAG_UTILITY` C 宏；Launcher 暂用 C 宏。请引擎补 enum 并重发 binding 头；补前设计器侧保持 open。
- 任务栏/Alt+Tab 的最终人工验收待 binding 头修复后复测。

#### 2026-11-09 binding 缺口修复后复测：设计器联调通过

- `subModules/UICornerstone/binding/include/UICornerstone.h` 已含 `UIWindowFlags::Utility`；Launcher 已改回命名枚举，DLL hash 仍为 `e805073f…`。
- Debug/Release 编译通过；`test_window_visibility` RESULT OK（Utility 相关组合全部通过）。
- Launcher 窗口 EXSTYLE 实测 `0x188`：`WS_EX_TOOLWINDOW=True`、`WS_EX_APPWINDOW=False`；任务栏/窗口列表隐藏机制生效。
- Designer 回归沿用本轮：auto=2、auto=3 REPORT-OK、strict PASS。
- 设计器侧联调完成，置 `closed`；引擎侧保持 open，待引擎侧关闭及最终人工 Alt+Tab 复核。
- **2026-11-09 人工复核：通过**。Launcher 不显示任务栏图标，Alt+Tab 不出现；显示/置顶/前台/无标题栏/无阴影正常。设计器侧维持 `closed`；引擎侧仍为 `open`，待引擎确认后自行置 `closed`。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261109002 StatusBar 段 onClick handler 未绑定（空 lambda）

### 现状

设计器已支持 status-bar items 结构化编辑，引擎 `LayoutParser::parseStatusBar` 也读取 item 的 `onClick`：

```cpp
// D:/GitSpace/UIControls/src/LayoutParser.cpp:1663 附近
if (ij.contains(PropertyNames::kJsonOnClick) && ...is_string()) {
    string action = ...;
    bar->setStatusItemOnClick(id, [action](shared_ptr<StatusItem>){}); // 空回调
}
```

结果：`items[].onClick` 的 action 名被读取后丢弃，`StatusItem::onClick` 永远不会调用宿主 handler；点击状态栏段无任何效果。这是实现缺陷，不是设计器侧可绕过的问题。

### CR类型：bug

### 修订记录

#### 2026-11-09 初次提交CR

**修复建议**：

- 与 MenuItem/ListItem 事件相同：在 `m_handlers` 中按 action 查 handler；找不到时 `logMissingHandler` 诊断，找到后绑定：
  `setStatusItemOnClick(id, [handler](shared_ptr<StatusItem>){ handler(nullptr); })`；
- 不需要新增 C ABI/Binding/LayoutParser API；
- 保持旧行为：无 `onClick` / 未注册 handler 时不崩溃，仅诊断；
- 设计器后续将提供 status-bar item 事件树（`items[].events.onClick`），引擎先修复绑定。

**测试/验收**：

- `layouts/test_layout.json` 或新增测试布局含 status-bar item `onClick`，注册对应 action，点击段触发一次；
- 缺 handler 时日志诊断且不崩溃；
- 多段、右侧段、分隔/普通 item 均正常；
- 回归 `validate_layout --strict`、现有 StatusBar 字体/颜色/悬停测试。

#### 2026-11-09 设计评审：有条件通过

- 评审对象：`design/CR20261109002_StatusBarItemClick_Design.md`；意见见 `Temp/CR20261109002_StatusBarItemClick_Design_评审意见.md`。
- 方向认可：复用 m_handlers、events.onClick 优先、缺 handler 诊断、菜单优先。
- 需修正：`status-item-click` 仅在无 menu 段触发（有 menu 只开菜单）；测试补 menu/缺 handler/双键优先级。
- 修正后可实施。

#### 2026-11-09 v1 设计复核：通过

- 评审对象：`design/CR20261109002_StatusBarItemClick_Design.md` v1；意见见 `Temp/CR20261109002_StatusBarItemClick_Design_复核意见_v2.md`。
- B1/B2 已闭合；status-item-click 语义、双键优先级/缺 handler/有 menu 测试已修正。
- 设计阶段通过，待实施。

#### 2026-11-10 设计器侧联调完成

- StatusBar item 事件绑定已接入设计器：扁平 item 事件树、events.onClick、代码/删除、唯一性、EventBinding/导出；DLL `dab958f…` 已同步。
- 设计器侧 `closed`；引擎侧保持 open（待引擎确认关闭）。
### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261109003 ContextMenu JSON items / events.onClick 支持

### 现状

- `ContextMenu` 目前是独立 `context-menu` 控件，引擎 C ABI 已提供 `CreateContextMenu`、`ContextMenuAddItemEx`、`AddSeparator`、`Show/Close`，条目可通过 `SetCallback(item,"click")` 绑定（设计器右键菜单即走此路径）。
- 但 JSON 解析 `LayoutParser::parseContextMenu` 只创建隐藏菜单，**不解析 items**；schema 的 `context-menu` 也没有 items 字段。
- 因此设计器无法把 ContextMenu 的菜单项像 MenuBar 一样保存到布局/事件页，也无法由引擎在 LoadLayout 时自动创建并绑定条目事件。

### CR类型：requirement

### 修订记录

#### 2026-11-09 初次提交CR

**目标**：让 ContextMenu 支持声明式 items 和 `events.onClick`，与 MenuBar 的菜单项事件模型一致。

**建议 JSON**：

```json
{
  "type": "context-menu",
  "id": "ctxMain",
  "items": [
    { "caption": "删除", "shortcut": "Del", "events": { "onClick": "onCtxDelete" } },
    { "type": "separator" },
    { "caption": "属性", "events": { "onClick": "onCtxProps" } }
  ]
}
```

**引擎实现**：

1. `parseContextMenu` 读取 `items[]`，逐项调用现有 `ContextMenuAddItemEx` / `AddSeparator`；
2. V1 支持 caption/shortcut/separator 与 `events.onClick`；子菜单/嵌套 items 由引擎按 ContextMenu 能力决定，如不支持明确诊断；
3. handler 通过 `m_handlers` 查表绑定（与 MenuItem 一致）；未注册仅诊断；
4. schema `context-menu` 增加 items 定义、`docs/controls/context-menu` 或菜单文档补示例；
5. 不新增 C ABI：复用 `ContextMenuAddItemEx` + `SetCallback` / 现有内部绑定。

**设计器侧（后续）**：

- ContextMenu 属性面板增加 items 结构化编辑（caption/shortcut/separator）；
- 事件页复用“item 路径 + onClick”模式（与 MenuBar 菜单树同构）；
- 导出/保存 events，宿主 `RegisterAction` 绑定。

**测试/验收**：

- 无 items 的旧 ContextMenu 行为不变；
- items 创建顺序/分隔符正确；点击触发对应 handler 一次；
- 缺 handler 诊断、不崩溃；
- schema `validate_layout --strict` 通过；
- 现有代码创建的右键菜单（工具栏/控件树）不回归。

#### 2026-11-09 设计评审：有条件通过

- 评审对象：`design/CR20261109003_ContextMenuItems_Design.md`；意见见 `Temp/CR20261109003_ContextMenuItems_Design_评审意见.md`。
- 方向认可：方案 A、V1 caption/shortcut/separator/events、addItem 自动关闭复用、缺 handler 诊断。
- 需补：handler 只执行一次/关闭测试；明确是否兼容 onClick 别名；嵌套叶子降级测试；schema/文档收紧。
- 三问：嵌套 V1 接受；建议兼容 onClick；icon/leading V1 不做接受。

#### 2026-11-09 v1 设计复核：通过

- 评审对象：`design/CR20261109003_ContextMenuItems_Design.md` v1；意见见 `Temp/CR20261109003_ContextMenuItems_Design_复核意见_v2.md`。
- B1~B4 已闭合；handler 单次/异常关闭、onClick 兼容、嵌套降级、schema 收紧已补。
- 非阻塞：统一 schema“互斥/不强制”文字；设计阶段通过，待实施。

#### 2026-11-10 设计器侧联调完成

- ContextMenu item 事件绑定已接入设计器：扁平 item 事件树、events.onClick、代码/删除、唯一性、EventBinding/导出；DLL `dab958f…` 已同步。
- 设计器侧 `closed`；引擎侧保持 open（待引擎确认关闭）。
### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261110001 EditBox 初始 placeholder/文本垂直偏移未刷新（聚焦后才居中）

### 现状

设计器工具箱搜索框 `edToolSearch`（EditBox）初始显示 placeholder 时文字偏低并被裁切；鼠标点入、获得焦点后 placeholder 又正常居中。

根因在引擎 `EditBox`：

- `EditBox::updateTextOffset()` 用 `(drawRect.height - fontHeight) / 2` 计算 `m_textOffsetY`；
- 初始阶段字体尚未加载/主题字号尚未应用时，`fontHeight` 回退为 `m_fontSize * scaleY`；
- 之后字体/主题生效，但 `m_textOffsetY` 没有重新计算，直到 `onFocusGained()` 再次调用 `updateTextOffset()` 才恢复正确。

设计器已临时在 `applyDesignerTheme()` 后对 `edToolSearch` 做一次同 rect `SetRect` 强制刷新；但这只修一个控件，其它 EditBox（ComboBox/NumericUpDown 内部编辑框、对话框输入框等）同样存在潜在问题。

### CR类型：bug

### 修订记录

#### 2026-11-10 初次提交CR

**建议引擎修正**：

1. 在字体加载、主题字号/字体应用、布局 rect 完成后保证 `updateTextOffset()` 被调用；重点是“字体从 fallback 变为实际字体”后刷新；
2. `EditBox::draw()` 前可增加一次轻量校验：若当前 `fontHeight`/`drawRect` 与上次计算不一致，重算 `m_textOffsetY`（避免逐帧重算，可缓存签名）；
3. `setPlaceholder()` 也应调用 `updateTextOffset()`，避免 placeholder 单独变化时使用旧偏移；
4. 不改变输入/光标/选择/密码模式语义，不新增公共 API。

**测试/验收**：

- 新建 EditBox（placeholder、无文本）在首次 `create`/主题应用后不聚焦即垂直居中，无裁切；
- 设置 18/20 等字号、主题在创建后应用、布局 resize/锚定后 placeholder 仍居中；
- 获得焦点/失焦往返不跳位；ComboBox/NumericUpDown 内部 EditBox 同样通过；
- 回归 EditBox/ComboBox/NumericUpDown/TextArea 测试与 `auto=2`/`auto=3`/strict。

#### 2026-11-10 同步验证

- DLL `a227d811…` 已同步 Debug/Release/子模块。
- **引擎侧反馈：CR10001 根修仍未实施**；当前只有设计器 `edToolSearch` 同 rect `SetRect` 兜底。

#### 2026-11-10 设计器验收通过（用户人工）

- 用户人工视觉测试：在现有设计器兜底下 EditBox 初始显示正常。
- 该验收仅关闭设计器侧规避结果；不表示引擎根修完成。

#### 2026-11-10 设计评审：有条件通过

- 评审对象：`D:/GitSpace/UIControls/design/CR20261110001_EditBoxOffset_Design.md`；意见见 `Temp/CR20261110001_EditBoxOffset_Design_评审意见.md`。
- 方案 A 方向通过；需先补：B1 基线必失败的最小复现/根因证据；B2 `ensureTextOffset` 签名纳入 width/font 指针；B3 字体延迟加载/失败重试场景；B4 TextArea draw 覆盖回归；B5 验收矩阵。
- 当前不建议直接合入，待设计修订后复核。

#### 2026-11-10 修订版 v1 复核：有条件通过

- 复核对象：`design/CR20261110001_EditBoxOffset_Design.md` v1；意见见 `Temp/CR20261110001_EditBoxOffset_Design_复核意见_v1.md`。
- B2/B4/B5 已闭合；B1 方向已补但需实际测得 offset/期望值记录；B3 发现重试语义冲突（“最多一次” vs “下一绘制周期再试”），需明确失败闸门与永久失败测试；R3 补 ensure 调用/属性虚调用/签名写入说明。
- 当前待修订，不实施。

#### 2026-11-10 修订版 v2 复核：通过

- 复核对象：`design/CR20261110001_EditBoxOffset_Design.md` v2；意见见 `Temp/CR20261110001_EditBoxOffset_Design_复核意见_v2.md`。
- R1~R3 已闭合：失败闸门/实际基线/签名与虚调用说明完整。
- 实施注意：create 成功加载后清 pending；永久失败日志只记一次；交付后移除 SetRect 兜底并跑完整回归。

#### 2026-11-10 移除设计器兜底实机观察

- 已删除 `src/App.cpp` 中 `edToolSearch` 同 rect `SetRect` 兜底并重新构建。
- 当前 DLL 仅 `a227d811…`；核读引擎源码：`EditBox::setPlaceholder()` 仍未调用 `updateTextOffset()`，绘制前也无字体/主题签名刷新，CR10001 根修确实未实施。
- 设计器已用当前 DLL 启动实机观察，结果待用户确认。

#### 2026-11-10 引擎交付验证

- 子模块 DLL `781df810666503543d4f1890eb050813348b18c56b83316b5f72952ee26cea98` 已同步；Designer Debug/Release 重新构建并加载该 DLL。
- 设计器兜底已移除；当前 781 DLL 下工具箱搜索框 placeholder 实测居中，旧 `a227d811…` 截图仍偏低。
- `test_editbox_offset` 引擎测试 PASS；`auto=2` 297/0、`auto=3` REPORT-OK、strict PASS。
- 设计器侧验收通过；引擎侧状态待引擎方关闭。

#### 2026-11-10 a3fcef00 DLL 复验

- 子模块/Release DLL `a3fcef001c36975f14c6c75c513fa3e65a3f1e50a71f11e3b27a028f815f7c70`，UIBackend `2910e0c6…`；Designer Debug/Release 重建并加载。
- 由用户确认引擎/设计器联调通过；设计器侧兜底已移除，a3fc 下搜索框 placeholder 视觉居中。
- `auto=2` 297/0、`auto=3` REPORT-OK、strict PASS。
- 引擎清单 CR10001 已更新为 closed（2026-11-11 同步）；设计器清单按引擎确认同步引擎列，不重新判定。

### CR状态
#### 设计器：closed（a3fc DLL 视觉/引擎测试通过）
#### 引擎：closed（2026-11-11 按引擎清单同步；Release a3fcef00…）

## CR20261110002 StatusBar events.onClick 在导出运行时未执行

### 现状

项目 `Temp/First Project.csd` 的 `status_1.items[].events.onClick` 已正确导出到 `layout.json`；导出 C++ 的 `main.cpp` 也在 `LoadLayout` 前注册了对应 action。运行时点击状态栏可以触发 C ABI `status-item-click`（探针输出 idx=0/1），但 `events.c` 的 action 回调不执行，说明点击命中正常，问题在 LayoutParser 的 StatusBar action 绑定链。

已核对：

- `LayoutParser::parseStatusBar` 源码含 `events.onClick` / `onClick` 解析与 `m_handlers` 查找；
- 导出 DLL 为 `dab958f…`；
- C ABI `status-item-click` 正常，`StatusItem::onClick` 未执行。

请引擎排查：

1. 发布 DLL 是否确实包含 CR20261109002 的 StatusBar action 绑定代码（源码存在但需确认构建产物）；
2. `parseStatusBar` 设置 `setStatusItemOnClick(id, ...)` 时，id 是否与最终 `StatusBar` 项 id 一致；
3. `parseEvents(bar,j)` 或后续 StatusBar 初始化是否覆盖/清空 item.onClick；
4. handler 名称注册表与 item action 名称是否匹配（可打印 log）。

**最小复现**：

- `Temp/First Project.csd`
- 导出 `D:/Temp/FirstProjectCpp`（layout.json + main.cpp + events.c）
- 点击状态栏 Sector1/Sector2：`status-item-click idx=0/1` 有输出，`events.c` printf 无输出。

### CR类型：bug

### 修订记录

#### 2026-11-10 初次提交CR

- 证据来自导出 C++ 工程与 C ABI 探针；设计器 layout/events/main 均正确。
- 需要引擎确认为何 StatusBar item action 未绑定/未执行。


#### 2026-11-10 根因补充：null ctl 被 Binding thunk 丢弃

进一步核对：导出 `layout.json`、`events.c`、`main.cpp` 均正常；C ABI `status-item-click` 已触发，但 action 不执行。

根因链路：

- `LayoutParser` 的 StatusBar/ContextMenu item action 均按设计调用 `handler(nullptr)`；
- C++ Binding `UICornerstone::RegisterAction` 的 thunk 当前有：
  `if (!ctl || !t) return;`
- 因此 action thunk 在调用 `events.c` 的 handler 前直接返回；C ABI 探针不受影响。

同样影响 ContextMenu item action（parser 也传 nullptr），所以右键菜单项点击也无 `events.c` printf。

建议修复（二选一）：

1. LayoutParser 传非空 Control：
   - StatusBar：把 `bar`（StatusBar 是 Control）传给 handler；
   - ContextMenu：把 `item`（MenuItem 是 Control）或 ContextMenu 控件传给 handler；
2. 或修改 Binding thunk：`ctl==nullptr` 时仍调用 `t->cb(Control())`（空 Control），不直接 return；同时保持 C ABI/Menu 现有语义兼容。

验收：

- StatusBar item action 在导出 C++ 中执行；
- ContextMenu item action 在右键菜单点击后执行；
- 现有 MenuBar/Button action 不回归；
- C ABI status-item-click 行为不变。

#### 2026-11-10 设计评审：通过

- 评审对象：`design/CR20261110002_NullActionSender_Design.md`；意见见 `Temp/CR20261110002_NullActionSender_Design_评审意见.md`。
- 方案 A（Binding thunk 允许 null sender）通过；补文档 invalid Control/测试后实施。

#### 2026-11-10 同步验证

- Binding thunk 已允许 null sender，StatusBar/ContextMenu item action 可执行。
- DLL `a227d811…` 已同步；Designer auto=2 297/0、auto=3、strict PASS。
- 设计器需重新导出 First Project 验证 status/context；设计器侧关闭。

#### 2026-11-10 设计器验收通过（用户人工）

- 用户已在 `First Project.csd` 项目中测试通过（StatusBar/ContextMenu action 走 null sender 路径正常）。
- 设计器侧验收完成；引擎状态由引擎方维护，待引擎确认关闭。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261110003 Button 右键 context-menu 被 Button::handleEvent 吞掉

### 现状

导出工程已正确执行目标绑定：

```cpp
auto t = ui->FindControl("testBtn");
auto m = ui->FindControl("ctx_6");
t.SetPtr("context-menu", m.Handle());
```

但右键 `testBtn` 不弹出 ContextMenu。

根因在引擎 `Button::handleEvent`：

- 右键 MouseDown 命中 `drawRect` 后，Button 走通用分支并在末尾 `return true`；
- **没有先调用 `ControlImpl::handleEvent`**，因此 `ControlImpl` 中的 `m_contextMenu` 右键处理永远不执行；
- Label 和 Panel 等控件会先调用 `ControlImpl::handleEvent`，所以同一 ContextMenu 绑定到 Label/Panel 可以弹出。

### CR类型：bug

### 修订记录

#### 2026-11-10 初次提交CR

**建议修复**：

- `Button::handleEvent` 入口先调用 `ControlImpl::handleEvent(event)`（或至少对 `MouseDown Right + m_contextMenu` 做同样处理），再进入 Button 自己的左键状态机；
- 不改变 Button 左键/键盘/Finger 语义；
- ContextMenu 打开后 `isPopupVisible` 防重复。

**测试/验收**：

- Button 绑定 ContextMenu：右键弹出、左键仍触发 onClick；
- 未绑定 ContextMenu 的 Button 右键不应改变状态/触发 click；
- Label/Panel/StatusBar 目标不回归；
- 导出 C++ `testBtn` 目标实测通过。

#### 2026-11-10 设计评审：有条件通过

- 评审对象：`design/CR20261110003_ContextMenuRightClick_Design.md`；意见见 `Temp/CR20261110003_ContextMenuRightClick_Design_评审意见.md`。
- 方案 A 方向通过；需明确父子同时绑定的优先级（设计文字冲突）、防重复 show、未绑定/全控件矩阵；修正后实施。

#### 2026-11-10 修订版 v1 复核：通过

- 评审对象：`design/CR20261110003_ContextMenuRightClick_Design.md` v1；意见见 `Temp/CR20261110003_ContextMenuRightClick_Design_复核意见_v2.md`。
- B1~B4 已闭合：子优先/父兜底、tryDispatch 不重复、未绑定语义、全控件矩阵。
- 设计阶段通过，待实施。

#### 2026-11-10 同步验证

- ControlImpl `tryOpenContextMenu` + `tryDispatchContextMenuToChild` 已合入（子菜单优先/父兜底）。
- DLL `a227d811…` 已同步；Designer auto=2 297/0、auto=3、strict PASS。
- 设计器侧目标绑定已实现；重新导出后验证 Button/Panel 右键；设计器侧关闭。

#### 2026-11-10 设计器验收通过（用户人工）

- 用户已在 `First Project.csd` 中将目标绑定改为 `testBtn`，右键菜单验收通过。
- 设计器侧验收完成；引擎状态由引擎方维护，待引擎确认关闭。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎确认同步）

## CR20261110004 LuotiAni 等纯显示控件绑定 ContextMenu 后右键不弹出

### 现状

Designer 已将 ContextMenu 目标正确绑定到动画控件：

```cpp
auto t = ui->FindControl("ani_1");
auto m = ui->FindControl("ctx_6");
t.SetPtr("context-menu", m.Handle());
```

导出工程和 Designer 预览中，右键 `ani_1` 均不弹出 ContextMenu。

根因在引擎：

- `LuotiAni::isContainsPoint()` 恒返回 `false`（纯显示控件不参与事件命中）；
- `ControlImpl::tryOpenContextMenu()` 用 `isContainsPoint(mx, my)` 判断是否命中，因此动画控件永远不会进入右键菜单分支；
- `Actor::isContainsPoint()`、`HandleControl::isContainsPoint()` 同样恒为 `false`，存在同类问题。

### CR类型：bug

### 修订记录

#### 2026-11-10 初次提交CR

**建议修复**：

- ContextMenu 命中判定不要复用普通事件命中的 `isContainsPoint()`；`ControlImpl::tryOpenContextMenu()` 改用 `getDrawRect().contains(mx, my)`（或新增独立的 context-menu hit-test 入口，默认沿用 `isContainsPoint`，仅在 ContextMenu 分支使用几何范围）；
- 保持 `getVisible()` / `getEnable()` 守卫；
- 不改变 LuotiAni/Actor/HandleControl 的普通事件“不参与命中”语义，只修复右键 ContextMenu 目标路径；
- 子控件菜单优先、父菜单兜底的既有逻辑不变。

**测试/验收**：

- `ani_1` 绑定 ContextMenu 后右键弹出，菜单项 action 正常；
- 动画控件左键、普通右键（未绑定菜单）行为不变；
- Button/Label/Panel/Bench 目标 ContextMenu 不回归；
- 嵌套 Panel 内的 Animation 右键可弹出；
- 导出 C++/C 工程实测通过。

#### 2026-11-10 设计评审：有条件通过

- 评审对象：`D:/GitSpace/UIControls/design/CR20261110004_DisplayContextMenu_Design.md`；意见见 `Temp/CR20261110004_DisplayContextMenu_Design_评审意见.md`。
- 方案 A 的独立几何命中方向通过；需先闭合：B1 HandleControl 范围（V1 建议仅 LuotiAni/Actor）；B2 `isContextMenuHit` 的 protected virtual/零矩形语义；B3 遮挡语义测试；B4 普通事件不回归断言；B5/B6 导出与文档。
- 当前不建议直接合入，待设计修订后复核。

#### 2026-11-10 修订版 v1 复核：有条件通过

- 复核对象：`design/CR20261110004_DisplayContextMenu_Design.md` v1；意见见 `Temp/CR20261110004_DisplayContextMenu_Design_复核意见_v1.md`。
- B1~B6 已基本闭合；阻塞项：HandleControl 虽声明不纳入，但默认 `ControlImpl::isContextMenuHit` 仍会让其可命中，必须显式 override false 或禁止绑定；R2 分开 Image 回归语义；R3 补“未绑定不阻挡下层”的断言。
- 当前待修订，不实施。

#### 2026-11-10 修订版 v2 复核：通过

- 复核对象：`design/CR20261110004_DisplayContextMenu_Design.md` v2；意见见 `Temp/CR20261110004_DisplayContextMenu_Design_复核意见_v2.md`。
- R1~R3 已闭合：HandleControl 显式 false、Image 范围拆分、遮挡/来源断言完整。
- 实施注意： override 必须落地；导出实测 action；动画播放与普通事件不回归。

#### 2026-11-10 引擎交付验证

- 子模块 DLL `781df810666503543d4f1890eb050813348b18c56b83316b5f72952ee26cea98` 已同步；Debug/Release 重新构建。
- C ABI 动态加载实测：`ani_1` 右键打开 ContextMenu、菜单项 action 执行均 PASS（Temp/engine_release_verify `abi_animation_menu`）。
- 引擎 `test_cr_contextmenu_dispatch` PASS：LuotiAni/Actor 打开、HandleControl 保持不弹、Button/Label/Panel 回归。
- **实现与 v2 设计偏差**：`ControlImpl::isContextMenuHit` 当前为 public virtual，v2 要求 protected virtual；功能不受影响，但请引擎确认/改回 protected 或更新 ABI 说明。
- 设计器侧验收通过；引擎侧状态待引擎方关闭。

#### 2026-11-10 a3fcef00 DLL 复验

- 子模块/Release DLL `a3fcef001c36975f14c6c75c513fa3e65a3f1e50a71f11e3b27a028f815f7c70`，UIBackend `2910e0c6…`；Designer Debug/Release 重建并加载。
- 源码核对：`ControlImpl::isContextMenuHit` 已为 protected virtual，`HandleControl::isContextMenuHit` 为 protected override 且返回 false；此前 public 偏差已修正。
- C ABI 动态加载 a3fc 实测：`ani_1` 右键菜单打开、菜单项 action 执行均 PASS。
- `auto=2` 297/0、`auto=3` REPORT-OK、strict PASS。
- 引擎清单 CR10004 已由引擎侧 closed（2026-11-11 同步）；设计器清单同步引擎列，不重新判定。

### CR状态
#### 设计器：closed
#### 引擎：closed（2026-11-11 按引擎清单同步；Release a3fcef00…）

## CR20261111001 Splitter 移出后鼠标仍保持双向缩放光标

### 现状

设计器主布局的 Splitter：鼠标从左侧进入 Splitter 后，光标变为左右双向箭头；继续向右移出 Splitter，进入右侧面板后光标仍保持双向箭头。

预期：离开 Splitter 的命中区域后，应恢复默认箭头；再次进入 Splitter 才重新显示双向箭头。

根因在引擎 `Splitter`：

- `Splitter::handleEvent()` 只在收到 `MouseMove` 且 `isContainsPoint()` 命中自身时调用 `updateCursor(true)`；鼠标移出后，父 Panel 的命中派发不再把 `MouseMove` 发给 Splitter；
- `ControlImpl::update()` 的 hover 检测会把 `m_mouseInside` 置 false 并调用虚函数 `onMouseLeave()`，但 `Splitter` 没有覆写 `onMouseLeave()`，因此没有调用 `Cursor::restoreDefault()`；
- 拖拽结束路径 `endDrag()` 也未在指针位于 Splitter 外部时恢复光标，拖到外面松开同样会残留。

### CR类型：bug

### 修订记录

#### 2026-11-11 初次提交CR

**建议修复**：

1. 在 `Splitter` 覆写 `onMouseLeave()`：
   ```cpp
   void Splitter::onMouseLeave(float x, float y) {
       ControlImpl::onMouseLeave(x, y);
       m_hovered = false;
       Cursor::restoreDefault(getThis().get());
   }
   ```
2. 可同时覆写 `onMouseEnter()`，在进入时调用 `ensureCursors()`/`updateCursor(true)`，不依赖首帧 MouseMove；
3. `endDrag()` 中按最终鼠标位置调用 `updateCursor(isContainsPoint(...))`，或指针在外部时 `restoreDefault`，避免拖拽释放后残留；
4. 仅恢复 Splitter 自己拥有的光标，保留 `Cursor` owner 仲裁，不影响其它控件光标。

**测试/验收**：

- 鼠标从 Splitter 左右两侧移入 → 双向箭头；移出 → 默认箭头；
- 从一侧穿过 Splitter 到另一侧，离开后不残留；
- 按住拖拽到 Splitter 外释放 → 光标恢复；
- 两个 Splitter/其它自定义光标控件相邻时不互相覆盖；
- `test_splitter`、设计器主布局 splitter1/splitter2 手工回归。

#### 2026-11-11 设计评审：通过（附实施注意）

- 评审对象：`design/CR20261111001_SplitterCursor_Design.md`；意见见 `Temp/CR20261111001_SplitterCursor_Design_评审意见.md`。
- 方案正确：onMouseEnter/onMouseLeave + endDrag 最终坐标 + owner 仲裁。
- 实施注意：N1 测试必须覆盖 `ControlImpl::update()` 的 hover 路径并用 `getCurrentOwner()` 断言；N2 明确 disabled/hidden 时 owner 清理（纳入本 CR 或记录为剩余风险）；N3 endDrag 所有早退路径先收尾；N4 补穿过/外部释放/快速进出测试。

#### 2026-11-11 引擎交付与联调验证

- 子模块/Release DLL `94bf92b9de3aa0b6fcdbea85ec202e0311e62566bcf3d6432c1beb3482419421`，UIBackend `43e5bc22…`；Designer Debug/Release 重建并加载新 DLL。
- 源码核对：`Splitter` 已覆写 `onMouseEnter/onMouseLeave`、`setVisible/setEnable` owner 清理；`endDrag(x,y)` 在 linked/engine 早退路径前收尾。
- 引擎 `test_cr_splitter_cursor` PASS：进入/离开/重新进入、外部拖拽释放、禁用/隐藏 owner 清理全部 OK。
- Designer `auto=2` 297/0、`auto=3` REPORT-OK、strict PASS；设计器侧联调通过。
- 引擎清单已按联调结果关闭（Release `94bf92b9…`）；本清单引擎状态同步 closed。

### CR状态
#### 设计器：closed（引擎控件问题，设计器侧无可行兜底）
#### 引擎：closed（2026-11-11 按引擎清单同步；Release 94bf92b9…）


## CR20261112001 通用 box-shadow rect 柔光阴影（预烘焙缓存 / Label 文字阴影 / Shape 边界）

### 现状

CR20261102001 已为通用控件引入 `box-shadow` 字段，并已接通 JSON、主题与基础属性：

- JSON：`box-shadow: { color, offset-x, offset-y, blur, spread }`；
- 主题键：`box-shadow`（同时保留 `box-shadow-color` / `box-shadow-offset-x/y` / `box-shadow-radius` / `box-shadow-spread`）；
- 数据：`ControlImpl` 保存 `m_boxShadowColor` / `m_boxShadowOffsetX` / `m_boxShadowOffsetY` / `m_boxShadowRadius` / `m_boxShadowSpread`；
- 渲染：`ControlImpl::drawBackground()` 当前仅按偏移/扩散绘制**一层半透明圆角矩形**，`blur` 只参与圆角半径扩展，没有真正的高斯柔化，边缘是硬边；
- 菜单面板另走 `MenuPanel::drawShadow()` / `GraphTool::drawShadow()` 的独立近似路径，未与通用控件共享纹理或缓存；
- Label 的 `shadow` / `text-shadow` 当前是按偏移重绘一遍字形（硬阴影），没有文字轮廓柔光；
- Shape 没有独立的轮廓阴影入口；若套用通用 `box-shadow`，只能按控件包围盒近似，无法表达轮廓发光。

用户要求的是控件外围的**柔光阴影**，不是加粗的实体圆角矩形。现有实现还存在每个控件每帧重复绘制、无共享缓存的问题。

### CR类型：requirement

### 修订记录

#### 2026-11-12 初次提交CR

**关联**：CR20261102001 已提供 `box-shadow` 字段、主题解析和基础属性；本 CR 不改变已有字段名，升级其渲染语义，补齐 Label/Shape 的边界和菜单共享缓存。旧布局/旧主题未声明阴影时行为不变。

**目标**：

- 通用控件、菜单/弹层：控件矩形外围的柔光阴影（outer glow），支持偏移、模糊、扩散、圆角和透明色；
- 阴影必须在背景外侧绘制，不覆盖控件内容，不影响命中测试；
- 使用预烘焙纹理缓存与 9-slice/共享复用，禁止每帧重复做模糊；
- Label 的文字阴影必须基于字形覆盖，不能用矩形阴影冒充文字轮廓；
- Shape V1 只支持包围盒矩形阴影；轮廓发光作为 V2 独立 opt-in，V1 不默认启用。

**一、通用控件与菜单：rect 柔光阴影**

**JSON/属性接口（兼容现有键）**：

```json
{
  "box-shadow": {
    "color": "#00000066",
    "offset-x": 0,
    "offset-y": 8,
    "blur": 24,
    "spread": 0
  }
}
```

- `blur`：真实柔化半径；`0` 表示硬边（保留明确可控的硬阴影）；建议使用高斯近似，边缘 alpha 从阴影主体向外平滑衰减；
- `spread`：模糊前向外扩张的实体范围；负值是否支持请引擎明确；若不支持负值，schema 限制为 `>= 0`；
- `offset-x/y`：阴影整体偏移，阴影包围盒允许超出控件矩形；
- 颜色 alpha=0 等价关闭；阴影不参与事件命中、布局和内容裁剪；
- 现有 `box-shadow-color` / `box-shadow-offset-x/y` / `box-shadow-radius` / `box-shadow-spread` 保持可读写；`box-shadow` 对象与拆散键的优先级沿用现有 CR20261102001 规则；
- 圆角跟随 `corner-radius`；非矩形 Shape 的 V1 行为见第三节，不在通用路径中猜测轮廓。

**缓存与 9-slice**：

1. 将阴影预烘焙为 RGBA 纹理；每帧只做一次带偏移的纹理绘制，不按 `blur` 层数循环 `drawRoundRect`。
2. 缓存键至少包含：逻辑尺寸/设备像素尺寸、`corner-radius`、`blur`、`spread`、颜色（含 alpha）、状态/主题版本、渲染缩放/DPI、渲染器/纹理格式。偏移建议在绘制阶段应用，不进入纹理键；若实现把偏移烘进纹理，则键必须包含偏移。
3. 对矩形阴影使用 9-slice：角区尺寸应覆盖 `corner-radius + blur + spread` 的扩展范围；中心/边拉伸，避免为每个控件尺寸生成整张大纹理。尺寸小于 9-slice 角区总和时回退精确尺寸缓存。
4. 同一渲染上下文内共享缓存：相同键返回同一纹理（引用计数或 LRU），不同控件不重复烘焙；跨窗口按各自 `RenderDevice` 隔离。
5. 缓存失效至少覆盖：
   - 控件尺寸、圆角、`blur`、`spread`、颜色/alpha、显式阴影属性变化；
   - 主题应用/切换、CSS 类/角色/变体变化导致阴影声明变化；
   - DPI/窗口缩放、渲染器重建、纹理设备丢失；
   - 菜单/弹层的面板尺寸或主题阴影参数变化。
6. 设定缓存内存上限（实现可按实例/窗口配置，建议先以 32 MB 为上限并 LRU 淘汰）；超限或纹理尺寸超过后端上限时回退到较小的 9-slice 或逐帧程序化路径，不得崩溃。
7. 菜单/弹层：保留 `MenuPanel` 的阴影参数语义，但优先复用同一柔光缓存/9-slice 实现；不得因菜单自绘单独保留一套重复的每帧阴影循环。菜单阴影的遮罩/裁剪、弹出动画和点击外部关闭不受影响。

**绘制顺序/边界**：

- 阴影在背景之前绘制，位于控件矩形外围；父容器已有 clip 语义时仍受父级裁剪；
- 不扩大控件布局 rect，不改变 `getDrawRect()` 的命中范围；
- 半透明、圆角、相邻控件重叠时按正常 alpha 合成；不绘制到控件内容之上；
- 阴影纹理的留白必须足够覆盖 `max(|offset|) + blur + spread`，避免边缘被裁断。

**二、Label：text-shadow 文字柔光**

Label 的文字阴影必须基于字形覆盖，不得用 `box-shadow` 或背景矩形模拟文字轮廓：

- 保留现有 `text-shadow`（颜色）与 `shadow-offset-x/y` 兼容语义；新增文字柔化参数（建议 `text-shadow-blur`，可选 `text-shadow-spread`），或在不破坏兼容性的前提下支持对象形式；具体字段名请在实现设计阶段确认；
- `blur=0` 时保持现有硬偏移文字阴影；`blur>0` 时先按字形 alpha mask 做柔化，再绘制正文，避免出现矩形光晕；
- 支持多行、换行、对齐、省略/裁切后的可见字形；阴影不应越过 Label 的内容裁剪边界（除非明确 opt-in）；
- 文字阴影缓存键至少包含：文本内容、字体/字号、字形覆盖、文字色/阴影色、偏移、模糊/扩散、状态、DPI/缩放；文本、字体或主题变化必须失效；
- 相同文本/样式的 Label 可共享预烘焙字形阴影纹理；动态文本修改后不得复用旧纹理；
- Label 上显式声明的 `box-shadow` 仍然只表示矩形外阴影，不能替代 `text-shadow`；两者同时存在时分别绘制，顺序为矩形阴影 → 文字柔光 → 正文。

**三、Shape：V1 包围盒，V2 轮廓独立 opt-in**

- **V1（本 CR 必须支持）**：Shape 的 `box-shadow` 以 Shape 的包围盒 rect 为准绘制外围柔光；可使用同一通用阴影缓存；不尝试沿点集/轮廓生成发光，避免 V1 语义不清。
- **V2（独立 opt-in，后续实现）**：如提供轮廓发光，使用独立键（建议 `shape-glow` / `contour-glow`，含 `enabled`、`color`、`width`、`blur` 等），默认关闭；不得让 V1 的 `box-shadow` 自动变成轮廓发光。V2 的轮廓 alpha mask、点集变化/尺寸变化回退、缓存键和性能另立 CR/设计评审。
- Shape 的 V1 阴影不得被误认为轮廓阴影；文档/schema 明确“V1 bbox only”。

**四、兼容性、接口与文档**

- 旧布局/旧主题：未声明 `box-shadow` 的控件视觉不变；未声明 `text-shadow-blur` 的 Label 保持硬阴影；未声明 `shape-glow` 的 Shape 不产生轮廓发光；
- `box-shadow` 现有字段继续可用；schema 补充新增字段、类型和范围，C ABI/Binding 属性名/读写保持同步；
- 主题：`box-shadow`、`text-shadow-blur` 等新声明应参与现有主题匹配和状态优先级；主题切换后缓存必须清空/重建；
- 版本策略沿用现有“DLL/Binding/宿主同批配套”，不引入新的版本门禁；未知字段忽略并诊断，不崩溃；
- 更新引擎文档（属性、主题、schema）和设计器后续接入说明；设计器 schema/属性面板在引擎交付后同步。

**测试/验收**：

1. 通用控件：`blur=0` 硬边、`blur>0` 边缘 alpha 平滑衰减；偏移、spread、圆角、半透明色正确；阴影不覆盖内容、不扩大命中区域；
2. 缓存：相同 key 命中共享纹理；尺寸/圆角/颜色/blur/spread/主题/DPI 变化后新纹理正确；LRU 上限不崩溃；同一帧内无重复烘焙；
3. 9-slice：大尺寸矩形无接缝/角部断裂；小于角区总和的控件回退正确；菜单/弹层阴影无回归；
4. Label：文字柔光只跟随字形，无矩形光晕；多行/对齐/裁切/空文本/动态改文本正确；`blur=0` 保持旧硬阴影；
5. Shape：V1 只显示 bbox 阴影；未启用 V2 时无轮廓发光；V2 键即使被解析也不得在 V1 改变外观（如暂不支持则诊断）；
6. 旧布局/旧主题回归；C ABI/Binding/schema/文档同步；设计器侧接入后 `auto=2`、`auto=3`、strict 通过；
7. 性能：大量控件/滚动/动画播放时无每帧模糊分配和明显卡顿；缓存命中时阴影绘制成本与普通纹理绘制同量级。

**待引擎确认**：

- Q1：`text-shadow-blur` 采用独立键还是兼容对象形式；
- Q2：`blur` 的精确核/近似方式与最大半径限制；
- Q3：缓存上限、纹理格式、9-slice 角区尺寸的计算口径；
- Q4：MenuPanel 是否直接复用通用 ShadowCache，还是保留专用入口但共享底层实现；
- Q5：V2 `shape-glow` 的字段名与是否单独立 CR。

#### 2026-11-12 设计评审：有条件通过
- 评审对象：`design/CR20261112001_SoftShadow_Design.md`；意见见 `Temp/CR20261112001_SoftShadow_Design_评审意见.md`。
- 方向与缓存架构成立：预烘焙 + 共享缓存 + 9-slice、Label 独立字形柔光、Shape V1 bbox/V2 opt-in 均符合需求。
- 实施前必须闭合 B1：RGBA8888 直通 alpha 与“预乘/染色”描述矛盾，需明确 straight/premultiplied 及跨后端混合；
- B2：MenuPanel `shadow-radius=0` 现有语义是关闭投影，映射为 blur 后不得变成硬阴影；
- B3：9-slice 的模糊尾部留白、双线性接缝、极小/胶囊形控件角半径回退未定义；
- B4：Label 字形阴影纹理范围、逐行/整段、裁切、8 层 fallback 质量与独立缓存预算未闭合；
- B5：MenuBar 自定义 draw 未走 `beforeDraw()`，需明确是否纳入“菜单”范围，否则应声明不支持；
- 待引擎修订设计 v1 后复核；CR 状态保持 open。

#### 2026-11-12 修订版 v1 复核：有条件通过
- 复核对象：`design/CR20261112001_SoftShadow_Design.md` v1；意见见 `Temp/CR20261112001_SoftShadow_Design_复核意见_v1.md`。
- B1/B2/B4/B5 及 R1~R7 基本闭合：straight alpha、Menu `shadow-radius<=0` 关闭、逐行 Label glyph mask、MenuBar 支持矩阵、单位/预算/失效策略均已补充。
- 仍需闭合 C1：三次 box blur 的半径公式与方差不匹配（当前公式会过模糊），且 `blur=0` 被 `max(1,...)` 强制柔化，必须保留硬边路径；
- C2：MenuPanel 的 shadow corner radius（现有 `PANEL_RADIUS=5`）未映射；通用 `box-shadow` 与 legacy `shadow-radius` 的优先级未定义；“8 默认与旧菜单一致”与真实柔光视觉不可字面成立，需定义可接受基线/视觉升级说明；
- C3：support/inset 的逻辑像素与设备像素换算顺序需固定，9-slice gutter/双线性采样边界需写成实施约束；
- 待引擎修订 v2 后复核；CR 状态保持 open。

#### 2026-11-12 修订版 v2 复核：通过（设计阶段）
- 复核对象：`design/CR20261112001_SoftShadow_Design.md` v2；意见见 `Temp/CR20261112001_SoftShadow_Design_复核意见_v2.md`。
- C1~C3 已闭合：Gaussian/硬边路径与 box blur 半径修正；MenuPanel 圆角、legacy/通用 box-shadow 优先级、0 关闭及视觉基线；逻辑/设备单位、gutter、9-slice 边界与精确回退。
- N1~N5 已补充；设计层面通过，可进入实现。
- 非阻塞实施约束：straight-alpha 透明 gutter 的 RGB 填充、Label text-shadow offset/blur 进入 cache key、Gaussian/box support 口径区分、MenuBar 默认/显式优先级回归、不支持控件的 schema/属性面板诊断。
- 待引擎实现交付后由双方验证；CR 状态保持 open。

#### 2026-11-13 引擎交付与设计器联调
- 引擎 DLL `100a59967720aff7588d33482bca764c8ae71cfc79e45601a08f1c90b1e717bb`、UIBackend `d5eacd43…` 已同步到 `subModules/UICornerstone`；Designer Debug/Release 重建加载。
- schema 已含 `text-shadow-blur`；box-shadow/Label/Shape 新渲染随引擎交付生效。
- 动态属性面板新增“阴影”组的 5 条独立行（box-shadow.color/offset-x/offset-y/blur/spread）与 `text-shadow-blur` 字体阴影组行；不再要求用户手输字段名；增加动态行存在性回归。
- 设计器 `auto=2` 312/0、`auto=3` REPORT-OK、strict PASS；Release 包 auto=2 312/0、auto=3 REPORT-OK。
- 设计器侧无额外代码兜底；CR12001 设计器验收通过。

#### 2026-11-17 设计器最终视觉验证
- 用户确认柔光阴影视觉验证通过：通用控件 `box-shadow`（normal 与状态阴影）、Label 文字柔光、Shape 包围盒阴影均符合预期；白底四态截图 `docs/assets/screenshots/13-box-shadow-states.png` 与 Shape 包围盒示意图 `14-shape-bbox-shadow.png` 已复核。
- 设计器侧维持 `closed`；引擎项由引擎维护。

### CR状态
#### 设计器：closed（2026-11-13 设计器侧联调通过）
#### 引擎：closed（2026-11-13 交付并验证：box-shadow 柔光/状态/9-slice）


## CR20261112002 ContextMenu 外框尺寸随 MenuPanel 自动同步（设计态）

### 现状

设计器在画布上放置 ContextMenu 后填写两条 items，初始外框为 `140×80`；引擎内部 `MenuPanel::recalculateSize()` 会按菜单项内容重算为实际尺寸（实测约 `170×85`），但 `ContextMenu` 的外框 `m_rect` 仍保持 `140×80`。

结果是：

- 设计器选择手柄/外框按 `140×80` 绘制，而可见菜单背景按 `170×85` 绘制；
- 鼠标选中、取消选中、再次选中时，表现为菜单“变宽/变窄”；
- 设计器侧只能用临时 MenuPanel 测量或调用运行时 `ContextMenuShow` 做 workaround，既绕开引擎不变量，也存在移动后重建回旧坐标的风险（现已用临时测量规避）。

根因属于引擎内部状态不一致：ContextMenu 的内容面板尺寸变化后，外框 rect 没有同步；`ContextMenuShow()` 虽然会在运行时重新计算并设置外框，但它带有弹出/定位/生命周期副作用，不适合设计态测量或普通 items 变更。

### CR类型：requirement

### 修订记录

#### 2026-11-12 初次提交CR

**建议引擎能力**：

1. 在 ContextMenu 内部维护“外框 = MenuPanel 内容尺寸”的不变量。items 增删、separator、字体/字号、主题、缩放等导致 MenuPanel `recalculateSize()` 后，自动同步 ContextMenu 外框宽高。
2. 同步只更新 `width/height`，**保持当前 `x/y` 不变**；不得调用 `show()`，不得改变可见性、焦点、watcher、锚定模式或位置钳制。
3. 提供最小可观测/可控入口（名称可引擎决定）：
   - C++：`ContextMenu::syncSize()` / `getMenuPanelRect()`；
   - C ABI：可选 `UICornerstone_ContextMenuSyncSize(inst, menu)` 或只做自动同步+读取外框；
   - Binding：若引擎只自动同步，设计器无需新增调用。
4. 设计态（未 show、visible 由宿主控制）和运行态均生效；旧布局未声明 items 时外框保持现有 `rect`，不出现 0 尺寸。
5. LayoutParser 解析 `type:"context-menu"` 的 items 后也同步外框，保证打开工程/导出/预览尺寸一致。
6. 设计器接入后移除临时 `measureContextMenuPanel` 与 `ContextMenuShow` 测量 workaround；items 重建前仍应从引擎当前外框回写模型位置，避免宿主模型滞后。

**验收**：

- 创建 `ContextMenu(500,500,140,80)` → 添加两条 items（含/不含 shortcut）→ 外框 w/h 等于 MenuPanel 实际尺寸，x/y 仍为 500,500；
- 选中/取消选中/重新选中时尺寸不变，无“变宽/变窄”；
- 移动菜单到新 x/y → 添加/删除 item → 位置保持，不被重置；
- separator、字体/字号、主题/DPI 变化后尺寸正确；
- 隐藏 context menu 与 visible 设计态均可用，不触发 `show`/watcher/焦点；
- C ABI/Binding/schema/文档同步；旧布局回归；
- 设计器侧 items 编辑、保存/打开、预览、`auto=2`/`auto=3`/strict 通过。

**相关设计器现状**：

- `src/CanvasPane.cpp` 当前用临时 MenuPanel 测量内容尺寸，并在 `syncContextMenuItems()` 销毁重建前从引擎当前外框回写模型；
- 该 workaround 仅用于稳定设计态选择框，非最终归属；引擎交付后应删除测量实现。

#### 2026-11-12 设计评审：有条件通过
- 评审对象：`design/CR20261112002_Design.md`；意见见 `Temp/CR20261112002_Design_评审意见.md`。
- 回调同步/静默更新/空 items 保持 rect/API 矩阵方向正确；须闭合 B1~B4：
- B1：`parseContextMenu` 不解析 rect，加载/保存后 x/y 可能丢失，与“x/y 永不改变/保存打开验收”冲突；
- B2：MenuPanel 回调裸 `this` 生命周期、析构解绑、回调重入及直接改 `m_rect` 绕过 Panel/resized 的语义未定义；
- B3：`syncSize()` 在 `create()` 前调用无法解决字体首遍兜底估算，需明确 create 后同步/回调时序；
- B4：空 items、首次添加、删除全部、再次添加、手动 setRect 的状态矩阵与 `syncSize` 空菜单语义未闭合。
- 非阻塞项：局部坐标/返回值/旧 DLL 安全失败/MenuBar 回归/手册位置语义；待引擎修订 v1 后复核，CR 保持 open。

#### 2026-11-12 修订版 v2 复核：有条件通过
- 复核对象：`design/CR20261112002_Design.md` v2；意见见 `Temp/CR20261112002_Design_复核意见_v2.md`。
- B1/B3/B4 及 N1~N6 已闭合：rect 持久化+schema、create 后 syncSize、S1~S9 状态矩阵、局部坐标/返回值/旧 DLL/MenuBar/手册语义。
- 仍阻塞 B2-1：`ContextMenu` 构造函数中不能通过 `getThis()` 建立 weak_ptr 回调（shared 所有者尚未建立）；`CreateContextMenu` 或 `addItem` 早于 create 时自动路径也会失效。
- 需明确 `ensureSizeCallback()` 懒注册或工厂/创建路径后置注册，并补“make_shared 后立即 addItem、不经过 create”测试；修订后即可实施。
- CR 保持 open。

#### 2026-11-12 修订版 v3 复核：通过（设计阶段）
- 复核对象：`design/CR20261112002_Design.md` v3；意见见 `Temp/CR20261112002_Design_复核意见_v3.md`。
- B2-1 已闭合：构造期不注册，`ensureSizeCallback()` 懒注册覆盖 addItem/addSeparator/show/syncSize/create/setRect；weak 生命周期、析构解绑、受控 `ControlImpl::resized`、S1~S9、B1 rect、B3 create 后 sync、N1~N6 全部闭合。
- 设计层面通过，可进入实现；实施后设计器移除临时 MenuPanel 测量 workaround，并按 §6/§11 联调。CR 状态保持 open。

#### 2026-11-13 引擎交付与设计器联调
- 引擎 DLL `100a59967720aff7588d33482bca764c8ae71cfc79e45601a08f1c90b1e717bb`、UIBackend `d5eacd43…` 已同步；Designer 移除临时 MenuPanel 测量 workaround，改用 `ContextMenuSyncSize` + 引擎外框回写模型。
- 引擎 ContextMenu 外框自动尺寸已接入；移动后重建位置由设计器保留（另见 Popup Centered 兼容兜底）。
- 设计器 `auto=2` 310/0（含 ContextMenu 初始位置/移动/重建回归）、`auto=3` REPORT-OK、strict PASS；Release 包 auto=2 310/0。
- 设计器侧联调通过；引擎 ContextMenu Popup 默认 Centered 仍会覆盖设计态 x/y，需引擎侧修复（设计器已临时在创建/重建后恢复绝对位置）。

### CR状态
#### 设计器：closed（2026-11-13 设计器侧联调通过）
#### 引擎：closed（2026-11-13 交付并验证：ContextMenu 外框随 MenuPanel 同步）


## CR20261113001 ContextMenu 设计态坐标被 Popup 默认 Centered 重置

### 现状

CR20261112002 已让 ContextMenu 外框随 MenuPanel 内容尺寸自动同步，但联调发现位置仍会回退：

- `ContextMenu` 继承 `Popup`，而 `Popup` 的默认 `m_anchorMode = AnchorMode::Centered`（`Dialog.h:38`）；
- `ContextMenu::setRect()` 仅调用 `Panel::setRect()`（`ContextMenu.cpp:135-142`），没有像 `Popup::setRect()` 那样把锚定模式改为 Absolute；
- 设计器创建/重建 ContextMenu 后设置 `visible=1`，触发 `Popup::open()` → `computeTargetRect()` 按 Centered 计算，覆盖设计态 x/y（例如从 `509,407.5` 回到视口居中位置）；
- 设计器侧已在 ContextMenu 创建/items 重建后再次 `SetRect` 恢复模型 x/y 作为临时兜底，但引擎初始化语义仍不正确。

该问题与 CR20261112002 的尺寸同步不是同一问题：尺寸同步只改 w/h，位置回退来自 Popup 打开模式。

### CR类型：bug

### 修订记录

#### 2026-11-13 初次提交CR

**建议修复**：

1. `ContextMenu` 的定位语义明确为 **Absolute**：构造/创建时设置 `m_anchorMode = AnchorMode::Absolute`，或让 `ContextMenu::setRect()` 采用 `Popup::setRect()` 的绝对语义（同时保持 `MenuPanel` 尺寸传播/CR12002 同步）。
2. 设计态 `setVisible(true)` 不应按视口居中重写 ContextMenu 的 x/y；运行时 `show(x,y)` 仍按原逻辑做视口钳制（钳制只影响 show 计算，不回写设计态位置）。
3. 旧布局/旧调用行为保持：没有显式位置时仍使用默认/SetRect 值；不要改变 `show()` 的弹出定位。
4. 设计器 workaround 可在引擎修复后移除；当前不能仅依赖 `SetRect` 创建，因为 visible=1 的 Popup::open 会再次覆盖。

**测试/验收**：

- 创建 ContextMenu 并 `setVisible(true)`：x/y 等于 setRect 值，不发生视口居中；
- 移动 ContextMenu → items 增删/重建 → 取消/重新选择/切页：x/y 保持；
- `show(x,y)` 的视口钳制仍正确；`close`/再次 `show` 正常；
- C ABI/Binding、设计器保存/打开、auto=2/auto=3/strict 回归；
- 现有 CR20261112002 尺寸同步测试不回归。

**设计器现状**：

- 已在 `createViewportControl` 与 `syncContextMenuItems` 的可见/重建路径后按模型 x/y 调用 `SetRect` 临时恢复；
- 该兜底依赖调用顺序，建议引擎交付后删除并回归。

#### 2026-11-16 引擎设计评审（设计器侧）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261113001_ContextMenu_Position_Design.md`；
- 结论：**有条件通过**。根因与主方案成立，实施前需补齐以下事项：
  - C1：明确 `ContextMenu` 的 `setCentered()`/`setAnchored()` 语义，避免破坏“永远 Absolute”不变量；建议重写为不改变定位模式并加测试。
  - C2：确认“无 rect 时 visible=1 保持 (0,0,10,10)”是有意的行为变化，并在文档/测试中标注。
  - C3：补 C ABI `SetRect` + `SetVisible`、缩放实例、非空 parent 的位置测试。
  - C4：补“设计态 visible=1 后调用 show(x,y)”边界测试。
  - C5：新增测试文件需注册到 `test/CMakeLists.txt`，并确认 layouts 资源复制规则。
  - C6：补重复 open/close 不递归、不抖动的回归。
- 详细意见：`Temp/CR20261113001_Design_评审意见.md`。

#### 2026-11-16 引擎设计 v1 复核（设计器侧）

- 复核对象：`CR20261113001_ContextMenu_Position_Design.md` v1；
- 结论：**有条件通过**；C1、C3~C6 已补齐，C2 实现路径需修正：
  - V1-1：无显式 rect 时“保持 Centered”只在第一次 open 成立。`Popup::open()` 调用虚 `setRect()`，ContextMenu::setRect 会把模式置为 Absolute；需增加 open 专用 apply 路径或显式 rect 标志，并修正 §2.1 与 §3.1 的文档矛盾。另：`UICornerstone_CreateContextMenu` 创建时总会 `setRect`，C ABI 不存在“默认居中”场景，C2 的兼容理由需修正。
  - V1-2：`Popup::setCentered/setAnchored` 改 virtual 会改变 C++ vtable/ABI；需明确同批重编译或改用不改变 vtable 的方案。
  - V1-3：测试计划中的 `UICornerstone_SetVisible` 不存在，应改用 `UICornerstone_SetBool(..., "visible", 1)`。
  - V1-4：P1 需覆盖无显式 rect 的重复 open/close / resize 后再次 open，避免只测首次居中。
  - V1-5/V1-6：明确 `warnOnce` 落地方式、测试注册与 layouts 复制条件。
- 详细意见：`Temp/CR20261113001_Design_评审意见_v1.md`。

#### 2026-11-16 引擎设计 v2 复核（设计器侧）

- 复核对象：`CR20261113001_ContextMenu_Position_Design.md` v2；
- 结论：**有条件通过**；V1-1 已正确修复，剩余无 rect 首次直接 `visible=1` 路径的尺寸同步问题：
  - V2-1：`ContextMenu::applyOpenRect` 无 rect 分支缺 `ensureSizeCallback()`；直接 `make_shared<ContextMenu> + addItem + visible=1` 可能只居中、外框仍为默认尺寸。需补 ensure 并断言外框 w/h 等于 MenuPanel 内容。
  - V2-2：无 rect 分支用 `ControlImpl::setRect` 绕过 Panel 语义；建议改 `Panel::setRect`（不会改变锚定模式）。
  - V2-3：确认直接 visible 时 MenuPanel 未 create 是否可正确测量；必要时补 create 或明确调用前置。
  - V2-4：§3.1 第一句仍写“保留 C ABI/旧调用”，应改为仅 C++/JSON 无 rect；C ABI 创建总会 setRect。
  - V2-5：确认 `Platform::Log` include 和 static log 去重方式。
- 详细意见：`Temp/CR20261113001_Design_评审意见_v2.md`。

#### 2026-11-16 引擎设计 v3 复核（设计器侧）

- 复核对象：`CR20261113001_ContextMenu_Position_Design.md` v3；
- 结论：**通过（设计阶段）**。V1/V2 全部意见已覆盖：`applyOpenRect` + `ensureSizeCallback`、`Panel::setRect`、MenuPanel create 时序、C ABI SetBool、P1 重复 open/resize、C++ ABI 和诊断落地。
- 实施注意（非阻塞）：`m_hasExplicitRect` 初始化；create/重算改变尺寸后以最终尺寸校验居中；直接 visible 的 MenuPanel create 前置；`PlatformUtils.h` 可见性；外框尺寸断言。
- 详细意见：`Temp/CR20261113001_Design_评审意见_v3.md`。

#### 2026-11-16 引擎实施交付与设计器联调（设计器侧）

- 引擎交付：`include/Dialog.h` / `src/Dialog.cpp` 增加 `applyOpenRect` 与 virtual `setCentered/setAnchored`；`ContextMenu` 增加 `m_hasExplicitRect`、`applyOpenRect`、`ensureSizeCallback`、no-op 诊断；新增 `test_cr_contextmenu_position`。
- 设计器代码检视：重点检查 `Popup::open` → `applyOpenRect`、`ContextMenu::setRect`、`ContextMenu::applyOpenRect`、`m_hasExplicitRect`、`Panel::setRect` 与 `ensureSizeCallback` 时序；未发现阻塞性问题。
- 设计器实施：移除 `createViewportControl("tCtx")` 的 `SetRect` 兜底；移除 `syncContextMenuItems` 重建后的 `SetRect` 恢复位置；只保留内容尺寸回写。
- 验证：Debug 构建通过；`auto=2` 312/0；`auto=3` REPORT-OK；strict PASS；Release 包 auto=2 312/0、auto=3 REPORT-OK；引擎 `test_cr_contextmenu_position` SDL3/SFML/raylib 44/44。
- 引擎镜像 `requirements/UICornerstone_配合修改清单_2026-11.md` 中 CR13001「引擎」已 closed；本清单「引擎」项由引擎侧维护，设计器不代改。

#### 2026-11-16 设计器视觉验证通过

- 设计器侧视觉验证通过；CR13001 设计器项保持 `closed`。
- 已转引擎关闭「引擎」项；本清单不代改引擎状态。

### CR状态
#### 设计器：closed（2026-11-16 引擎交付后移除临时 SetRect，联调通过）
#### 引擎：closed（2026-11-16 交付并验证：设计态坐标不被 Centered 重置）


## CR20261116001 通用内嵌控件 Schema 指引与递归属性行

### 现状

设计器属性面板目前只对顶层标量做 Schema 驱动生成；Button/CheckBox 内嵌 Label 只有 `GetPtr("caption-label")` 运行时句柄，schema 未描述内嵌关系，CheckBox 也未声明 `caption-label`，导致无法通用递归、strict 导出受限、Label 专有字段缺少持久化契约。

### CR类型：requirement

### 修订记录

#### 2026-11-16 引擎评审通过并转正式 CR

- 设计文档：`design/11_级构型JSON属性动态行设计.md` v1.0。
- 引擎评审结论：通过（设计阶段）；正式编号 `CR20261116001`。
- 正式 CR 镜像：`D:/GitSpace/UIControls/requirements/UICornerstone_配合修改清单_2026-11.md`。
- V1 首批：Button/CheckBox `caption-label` → `label`，`owned=true`/`serializable=true`；WinFrame `title-label` 暂缓 V1.5；Dialog/ComboBox/TreeView/Splitter/MenuItem 等排除。
- 引擎改动：schema 增加 `x-embedded-control`；抽取公共 `parseEmbeddedLabel`；补 `line-height`/`line-spacing-ratio`/`shadow.blur` 解析；无新增 C ABI/Binding。
- 设计器改动：通用对象递归行（`box-shadow`/`margin`）、懒加载 `SchemaRowPlan`、`GetPtr` handle adapter、`hostForwarded`/`exclude`/`propertyMap` 去重；V1 启用 Button/CheckBox。
- 规范键：`caption-label.shadow.blur` 为内嵌柔光唯一入口，运行时写 `text-shadow-blur`；顶层 `text-shadow-blur` 仅 standalone Label 兼容别名并在内嵌组 `exclude`。

#### 2026-11-18 引擎设计 v1 评审（设计器侧）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261116001_Embedded_Control_Schema_Design.md` v1；详细意见见 `Temp/CR20261116001_Embedded_Control_Design_评审意见.md`。
- 结论：**有条件通过**；`x-embedded-control` 契约、开放对象策略、Button/CheckBox 共用 `$defs.label`、无新增 C ABI 与设计器 `design/11` v1.0 对齐。
- 阻塞项：
  - **B1**：`CheckBox::adjustSpaceAssignment()` 无条件设置 `AM_MID_LEFT/RIGHT`，会覆盖 `caption-label.alignment`；需按 `m_captionAlignValid` 门控，或明确 CheckBox V1 不支持 alignment。
  - **B2**：`CheckBox::createCaption()` 硬编码字体名，设计缺少 `m_captionFontName`；`caption-label.font.name` 在 recreate 后丢失；需补字段/快照，或明确仅 Button 支持并补 CheckBox 宿主 `font` 解析。
- 需明确规则/补测试：
  - **B3**：顶层宿主键与 `caption-label` 对 `caption`/`colors`/`alignment`/`font` 的优先级未定义；建议统一“内嵌显式值覆盖顶层”，补 E10。
  - **B4**：`shadow.blur>0` 但 `shadow.enabled=false`/阴影色透明时不可见；需明确引擎/设计器由谁自动启用并补 E11。
- 非阻塞：`font.style` UI 路径、开放对象内嵌键诊断、CheckBox 宿主字段回读、单一解析器、persist/serializable 注释、文档支持键表一致性。
- 设计器侧待引擎交付后按 `design/11` v1.0 实施递归行；CR 设计器项保持 open。

#### 2026-11-18 引擎设计 v2 确认（设计器侧）

- 已复核 `CR20261116001_Embedded_Control_Schema_Design.md` v2：B1（CheckBox alignment 显式优先）、B2（`m_captionFontName`/`m_captionFontStyle` 宿主快照 + `parseCheckBox` 补 `font.name`）、B3（inner wins）、B4（引擎字面语义 + 设计器内嵌行负责自动启用）均按评审意见闭合；E10~E14 已补。
- **确认可进入实施**，附两处实现修正：
  - `Label` 没有 `getFontName()` 公共方法；`captureCaptionState()` 读字体名请用 `getStringProperty(PropertyNames::kFont)` + `parseFontName`，或先补 `Label` getter，避免设计引用不存在的接口。
  - `captureCaptionState()` 不应在每次 `recreate()` 都置 `m_captionAlignValid=true`，否则 `TextLeft/TextRight` 的默认对齐会在首次重建后被冻结；建议仅在“显式写对齐”或“读回值不同于当前 layout 默认值”时置位。
- 设计器侧实现时：内嵌 `shadow.blur` 行在未启用阴影时同步写宿主 `shadow.enabled=true`（并与 standalone Label 一样补默认阴影色）；`font.style` 按 N1 标注为仅 JSON/高级用户可用。
- 设计器/引擎项均保持 open，待引擎实施交付后联调。

#### 2026-11-19 引擎实施与设计器联调

- 引擎交付：DLL SHA256 `ea8c92cae0240ebfd2e429e4f6ee3f9a083f3d9665505df1624d74745ace9438`；schema（button/check-box `caption-label` + `x-embedded-control`）、parser、CheckBox 宿主快照、`Label::getFontName`、alignment 门控均已交付；`test_cr_embedded_label` 三后端 50/50。
- 设计器实现通用 `x-embedded-control` 递归行：
  - Button/CheckBox 新增“内嵌文本”组（默认折叠，展开时才解析 `$defs.label`）；
  - `hostForwarded`/`exclude`/`propertyMap` 去重：生成 `alignment`、`line-height`、`line-spacing-ratio`、`shadow.blur`、`border-visible`；
  - `GetPtr("caption-label")` 读写内嵌 Label；模型持久化到 `caption-label.<path>`；`shadow.blur>0` 自动启用宿主/内嵌阴影并补默认色；
  - `applyModelToEngine` 回放 `caption-label`（打开/撤销重建路径）；save/open 回归；
  - auto=2 363/0、auto=3 REPORT-OK、strict PASS；Release 363/0。
- **联调发现（引擎需修复）**：CheckBox 直写 `GetPtr("caption-label")->SetEnum("align", ...)` 后，Label 的 onPropertyChanged 回调立即调用 `CheckBox::adjustSpaceAssignment()`；由于 `m_captionAlignValid` 仍为 false，对齐被重置为 layout 默认 `mid-left`。v2 的 `m_captionAlignValid` 只在 parser/capture 路径置位，未覆盖设计器直写。设计器测试暂只断言 line-height/blur/recreate（alignment 行仍生成），待引擎修复后恢复 alignment 断言。
  - 建议修复：在 caption 的 onPropertyChanged（或 `adjustSpaceAssignment`）中，若 Label 当前对齐不同于 layout 默认且 `m_captionAlignValid==false`，视为显式设置并置 valid；或提供宿主级 alignment setter，设计器改走该通道。
- 设计器项保持 open；引擎项建议 reopen 修复后重新交付（本地引擎项由引擎维护）。

#### 2026-11-19 引擎修复与最终联调

- 引擎修复：新增 `CheckBox::syncCaptionAlignmentFromLabel()`，在 caption onPropertyChanged 开头与 `adjustSpaceAssignment()` 入口同步“Label 当前对齐 ≠ layout 默认”为显式 `m_captionAlignValid`；设计器继续走 `GetPtr` 直写，无需宿主通道。
- 引擎交付：DLL SHA256 `59e222ed90247a3234c8b2989f4ad616184620bc6cdf00d9697392cb79808ad6`；`test_cr_embedded_label` 新增 E15（直写 align 立即读回 + setRect recreate 保持），三后端 53/53；全量回归仅 4 项历史失败；strict 通过。
- 设计器恢复 CheckBox alignment 断言并补保存/打开回归：
  - 直写 `bottom-right` 立即读回正确；`setRect` recreate 后保持；
  - save/open 后内嵌 Label `align`/`line-height` 保持；
  - auto=2 **364/0**、auto=3 REPORT-OK、strict PASS；Release 364/0、auto=3 REPORT-OK。
- 设计器侧关闭；引擎项由引擎维护（引擎镜像已 closed）。
- 同步提示：submodule 的 `.git` 是 gitdir 指针**文件**，`/XD` 只排除目录；`robocopy /MIR` 需用 `/XF .git README.md LICENSE`（或 `/XD` 绝对路径 + `/XF .git`）。

### CR状态
#### 设计器：closed（2026-11-19 最终联调通过）
#### 引擎：closed（2026-11-19 交付并验证：内嵌控件 schema/递归属性）


## CR20261116002 柔光阴影声明式状态与主题 :hover 原生支持

### 现状

`box-shadow` 目前是静态属性：JSON/主题只提供 normal 规格（`color`/`offset-x`/`offset-y`/`blur`/`spread`），没有内建的 `box-shadow.hover` / `box-shadow.pressed` 状态。应用层只能在 `onMouseEnter/onMouseLeave` 等事件里手动改 `box-shadow-color`/`box-shadow-radius`；引擎测试里的 `HoverShadowPanel` 就是这种 workaround。

主题系统虽然支持 `:hover`/`:pressed`/`:disabled` 选择器，但 `box-shadow` 对象没有状态通道；主题 `:hover` 里的 `box-shadow` 不会按状态生效。设计器也无法在属性面板中直接编辑 hover/pressed 阴影。

### CR类型：requirement

### 修订记录

#### 2026-11-16 初次提交CR

**目标**：

1. 为 `box-shadow` 增加声明式状态规格，至少支持 normal / hover / pressed / disabled；
2. 主题 `:hover` / `:pressed` / `:disabled` 选择器可以直接覆盖 `box-shadow`；
3. 保持现有静态 `box-shadow` 和拆散键（`box-shadow-color` 等）完全兼容；
4. 状态阴影不改变布局、命中、内容裁剪和现有绘制顺序；
5. 状态变化触发重绘，阴影缓存键包含生效状态规格；
6. 设计器后续可按 schema 生成 `box-shadow.hover.*` 等嵌套行，不需要新 C ABI。

**建议 JSON 语法（方案 A，推荐）**：

```json
"box-shadow": {
  "color": "#00000033",
  "offset-x": 0,
  "offset-y": 6,
  "blur": 12,
  "spread": 0,
  "hover": {
    "color": "#00000055",
    "offset-y": 10,
    "blur": 20
  },
  "pressed": {
    "color": "#00000066",
    "blur": 24
  },
  "disabled": {
    "color": "#00000022",
    "blur": 6
  }
}
```

规则：

- 顶层字段 = normal 规格；`hover`/`pressed`/`disabled` 是部分覆盖，缺省字段继承 normal；
- 状态对象中出现 `color` 且 alpha=0 表示该状态明确关闭阴影（不能简单当作“未设置”而回退 normal）；
- 空状态对象等价于全部继承 normal；
- 状态对象只接受 base 五字段；未知键在 strict 模式下报错/诊断；
- `blur` 0~64、`spread>=0`、offset 可为负，沿用 CR20261112001 边界；
- 方案 B（备选）：独立 `hover-box-shadow` / `pressed-box-shadow` / `disabled-box-shadow` 对象键；不如方案 A 紧凑，且主题状态映射更分散，建议仅在属性系统无法承载嵌套对象时采用。

**主题语法**：

```json
{
  "selector": "button.primary:hover",
  "declarations": {
    "box-shadow": {
      "color": "#00000055",
      "offset-y": 10,
      "blur": 20
    }
  }
}
```

- 主题规则的状态（`:hover` / `:pressed` / `:disabled`；`:selected` 建议沿用现有 selected→pressed 映射）应把 `box-shadow` 声明写入对应状态，而不是 normal；
- 主题状态对象同样按“出现字段覆盖、缺省继承 normal”处理；
- 正常选择器中的 `box-shadow` 仍可包含嵌套状态键，与 JSON 语义一致；
- 状态选择器里的对象若再出现嵌套 `hover` 等键，V1 建议忽略或诊断，避免“状态套状态”歧义；
- 主题 `:hover` 的 `box-shadow` 与显式 JSON 状态冲突时，优先级沿用现有 explicit/theme 规则：显式 JSON 状态 > 主题状态 > 显式 JSON normal > 主题 normal；请引擎按现有 `colors/text` 的 explicit 机制确认并实现，不得让 normal 覆盖 current state。

**运行时属性/接口（建议）**：

- 现有普通键继续表示 normal：`box-shadow-color`、`box-shadow-offset-x`、`box-shadow-offset-y`、`box-shadow-radius`、`box-shadow-spread`；
- 状态键建议沿用现有颜色状态后缀风格：
  - `box-shadow-color.hover` / `.pressed` / `.disabled`
  - `box-shadow-offset-x.hover` / `.pressed` / `.disabled`
  - `box-shadow-offset-y.hover` / `.pressed` / `.disabled`
  - `box-shadow-radius.hover` / `.pressed` / `.disabled`
  - `box-shadow-spread.hover` / `.pressed` / `.disabled`
- `Get*` 对状态键返回“生效状态值”（未设置时回退 normal），或在文档中明确返回显式/生效语义；
- `Set*` 状态键只写该状态，不改变 normal；alpha=0 保留显式关闭语义；
- 不新增 C ABI / Binding 函数；若属性系统无法直接承载 `.hover` 状态键，可由引擎选择 `box-shadow.hover` 对象字符串通道，但需在 CR 中明确。

**状态选择与渲染**：

- 当前 `ControlState` 为 normal/hover/pressed/disabled；选择规则：disabled > pressed > hover > normal；
- 使用对应状态规格；状态规格缺省字段回退 normal；normal 也缺省时行为同旧版（无阴影/alpha=0 不绘制）；
- 状态切换只触发重绘，不改变 rect、命中、布局、内容裁剪；
- 绘制顺序保持 CR20261112001：阴影在背景外/内容下，不覆盖正文；
- 阴影缓存键至少包含生效状态的 color/offset/blur/spread、corner-radius、尺寸/DPI/主题版本；offset 若在绘制阶段应用可不入纹理键，但状态名/生效规格必须参与缓存失效；
- 主题切换、`:hover` 状态切换、显式状态属性变化必须使相关缓存失效。

**兼容性**：

- 未声明状态键的布局/主题视觉不变；
- 现有 `box-shadow` 普通对象和拆散键继续表示 normal；
- 现有应用在 hover 事件里手动改 normal 属性的做法仍可用；若同时声明状态规格，状态规格优先（避免两套机制互相覆盖，需在文档说明）；
- 旧主题 `:hover` 中的 `box-shadow` 之前不生效；升级后开始生效，属于新增能力，不视为破坏；
- `text-shadow` 状态不在本 CR 范围，另行评估。

**设计器配合（后续）**：

- schema 增加状态字段后，属性面板按 `box-shadow.hover.*` / `.pressed.*` / `.disabled.*` 生成嵌套行；默认折叠；
- 主题编辑器/主题预览能显示状态阴影；
- 设计器不需要新增 C ABI；沿用现有属性读写和阴影组动态行。

**测试/验收**：

1. JSON normal 静态阴影与旧版完全一致；`hover`/`pressed`/`disabled` 切换后颜色/偏移/blur/spread 正确；
2. 状态对象部分字段继承 normal；仅写 `hover.blur` 时颜色/偏移仍来自 normal；
3. 状态 `color` alpha=0 明确关闭该状态阴影；normal alpha=0 但 hover 有值时 hover 可见；
4. 主题 normal、`:hover`、`:pressed`、`:disabled` 的 `box-shadow` 正确落到对应状态；`:selected` 映射符合现有规则；
5. 显式 JSON 状态与主题状态优先级符合约定；normal 不会覆盖当前状态；
6. 状态切换只重绘，不改变布局/命中；缓存按状态失效，无错误复用；
7. 主题切换/DPI/尺寸/圆角变化后阴影正确重建；CR20261112001 的柔光/9-slice/Shape/Label 行为不回归；
8. C ABI/Binding 通过现有 Set*/Get* 读写状态键；schema strict 通过；
9. 设计器 `auto=2/3`、strict 回归；旧布局/旧主题视觉不变。

**待引擎确认**：

- Q1：采用方案 A（嵌套 hover/pressed/disabled）还是方案 B（独立 `hover-box-shadow` 键）？
- Q2：V1 状态集合是否只做 hover/pressed/disabled；focus/selected 是否纳入？
- Q3：状态对象“部分继承 normal”与 alpha=0 显式关闭语义是否接受？
- Q4：主题 `:hover` 的 `box-shadow` 采用“选择器状态 → 对应状态”还是要求主题显式写 `box-shadow.hover`？
- Q5：运行时状态键采用 `.hover` 后缀，还是 `box-shadow.hover` 对象字符串；Get 返回显式值还是生效值？
- Q6：缓存键是否需要包含状态名/完整生效规格；主题状态切换的失效入口放在 ThemeRuntime 还是 ControlImpl？
- Q7：`text-shadow` 是否同步纳入状态扩展，还是另立 CR？

#### 2026-11-16 引擎设计评审（设计器侧）

- 评审对象：`design/CR20261116002_Shadow_State_Design.md` v1；结论：**有条件通过**。
- 必闭项：
  - B1：主题切换时清理旧主题写入的 `m_boxShadowState` 状态槽，再由显式 replay 恢复 JSON/运行期状态；否则切主题后旧 hover/pressed/disabled 阴影残留。
  - B2：普通规则内嵌 `hover` 与 `:hover` 的 `box-shadow.hover` 同时存在时，`merged` unordered_map 顺序不确定；需固定“状态选择器胜出”或禁止主题普通规则内嵌状态。
  - B3：`box-shadow.hover` 对象与 `box-shadow-color.hover` 拆散键冲突时需定义优先级。
  - B4：明确 MenuPanel/MenuItem/MenuBar/HandleControl 是否支持状态阴影；MenuPanel 当前自定义 draw 只读 normal 字段，不能静默无效。
  - B5：`explicitValueMatches` 对状态键需检查状态槽 `*Set`，状态未设置时强制 replay，避免显式值等于 normal 被跳过。
- 建议：B6 明确 Get 生效值与“是否显式设置”的查询限制；B7 补缓存相同/不同规格测试；B8 确认 `:selected` 语义。
- 详细意见：`Temp/CR20261116002_Shadow_State_Design_评审意见.md`。

#### 2026-11-16 引擎设计 v2 复核（设计器侧）

- 复核对象：`CR20261116002_Shadow_State_Design.md` v2；结论：**有条件通过**。
- B1~B8 已补齐；仍需：
  - B9：B1 只清状态槽，normal 槽仍可能残留旧主题阴影；需明确既有语义或纳入清理，并补“B 无 normal/部分 normal”测试。
  - B1a：`m_themeShadowStateMask` 需在 `clearOverrides`、控件销毁/移除、空主题、theme-eligible=false 时正确清理；清理遍历与主题应用遍历分离。
  - B4a：支持矩阵遗漏 ContextMenu/Popup/Dialog；ContextMenu 自定义 draw 不画 box-shadow，状态键不能静默无效。
  - B10：`ThemeRuntime` 新增 `m_themeShadowStateMask` 也改变公开头中的 C++ 类布局/ABI，需纳入同批重编译说明。
- 建议：B11 部分 normal 主题切换测试、B12 明确掩码是否含 normal、B13 同类别 specificity/order 测试。
- 详细意见：`Temp/CR20261116002_Shadow_State_Design_评审意见_v2.md`。

#### 2026-11-16 引擎设计 v3 复核（设计器侧）

- 复核对象：`CR20261116002_Shadow_State_Design.md` v3；结论：**通过（设计阶段）**。
- B9/B1a/B4a/B10 已闭合；掩码移入 `ControlImpl`，`ThemeRuntime` 不新增成员；支持矩阵补 Popup/ConfirmPopup/Dialog/ContextMenu。
- 接受 B1a 空主题 no-op 调整：`ApplyTheme("{}")` 不清理状态槽，文档需明确“空主题 no-op ≠ 清空阴影”；建议补 S13a/S13b。
- 接受 B9 normal 累积语义：主题 B 未声明 normal 字段保留 A 值，与既有 background/text/padding 行为一致；S13 补“B 无 normal/部分 normal”。
- 非阻塞：支持矩阵 Dialog 重复、影响面表 B10 重复、ContextMenu 状态键诊断、ThemeRuntime 掩码归属确认。
- 详细意见：`Temp/CR20261116002_Shadow_State_Design_评审意见_v3.md`。

#### 2026-11-16 引擎设计 v4 复核（设计器侧）

- 复核对象：`CR20261116002_Shadow_State_Design.md` v4；结论：**通过（设计阶段）**。
- 已确认：
  - B1a 空主题 no-op 语义与 S13a；
  - B9 normal 累积语义，S13 覆盖无 normal/部分 normal；
  - S13b 显式 alpha=0 清空、S13c ClearThemeOverrides 掩码；
  - 支持矩阵删除 Dialog 重复行，ContextMenu normal/状态键均诊断；
  - 掩码最终放 `ControlImpl`，`ThemeRuntime` 不新增成员，B10 ABI 说明合并。
- 设计阶段通过，CR 保持 open，等待引擎实施与设计器联调。
- 复核结论：接受 v4；后续按引擎交付验证 S13a/S13b/S13c、S19 与设计器 schema/属性面板接入。

#### 2026-11-16 引擎实施代码 Review（设计器侧）

- 评审范围：CR20261116002 引擎实施（ControlBase/LayoutParser/ThemeStyle/Menu/ContextMenu/HandleControl/PropertyNames）。
- 结论：**发现 2 个待确认/修复问题，设计器侧实施暂缓**。
  - CR16002-CR1：`MenuPanel::drawShadow` 用 `hasAnyBoxShadowField()`（含状态字段）判断通用/legacy，却只读 normal 字段，未走 `resolveBoxShadowSpec()`；主题 `menu-panel:hover` 或全局 `*:hover` 状态阴影会让 MenuPanel 的 normal 视觉改变。
  - CR16002-CR2：`ThemeRuntime::clearOverrides` 清空掩码 + 全部状态槽，与设计 v4/S13c “clearOverrides 不清掩码”不一致；状态槽同时承载主题/显式值，需要引擎决定更新设计或增加显式来源跟踪。
- 详细问题：`Temp/CR20261116002_CodeReview问题列表.md`。

#### 2026-11-16 引擎修复与设计器侧实施（设计器侧）

- 引擎 DLL `99ade5ea…cfed` 已同步；CR1（MenuPanel 只看 normal + 状态键诊断）与 CR2（clearOverrides 清状态槽/掩码并同步设计 v6/S13c）复核接受。
- 引擎 `test_cr_shadow_state` SDL3/SFML/raylib 均 65/65。
- 设计器侧实现：
  - `box-shadow` 下新增 hover/pressed/disabled 三个折叠子组，每态 5 行（color/offset-x/offset-y/blur/spread），显示路径 `box-shadow.<state>.*`；
  - 状态行读写引擎状态键，未设置字段读取生效 normal；数值字段在状态色 alpha=0 且未显式写色时补 `#00000066`；
  - `applyModelToEngine` 回放 `box-shadow.<state>` 对象；
  - 子组默认折叠，组标题缩进；auto=2 增加状态行/引擎应用/save-open 回归。
- 验证：Debug/Release 构建通过；`auto=2` 317/0；`auto=3` REPORT-OK；strict PASS；Release auto=2 317/0、auto=3 REPORT-OK。
- CR 设计器项保持 open，待视觉验证后关闭。

#### 2026-11-16 手册示例/截图核实

- `docs/theme.html` 已有 CR20261116002 状态阴影示例与四态截图 `assets/controls/box-shadow-states.png`；
- `docs/appendix/properties.html` 已含 15 个状态键、Get 生效值和控件支持矩阵；
- 子模块与引擎源 docs 截图 SHA256 一致，无需补充；
- 视觉初检通过，待最终确认后关闭设计器项。

#### 2026-11-17 设计器用户手册补充

- `docs/09-properties.html`：新增“轮廓阴影”分组与状态子组说明；
- `docs/15/17/19/25/26` 与附录 B/D：补充状态阴影语法、优先级、示例和排错；
- 新增 `docs/assets/screenshots/13-box-shadow-states.png` 四态截图；
- 本地链接/图片引用检查通过。

#### 2026-11-17 白底截图修正

- 原四态截图深色背景对比不足，已重新生成为白色背景；
- `docs/19-theme-declarations.html` normal 示例补白色背景与对比提示；
- `docs/25-theme-example.html` 完整示例改为浅色基底，dark 变体补齐文字/线条变量；
- JSON/本地引用检查通过。

#### 2026-11-17 Shape 柔光阴影说明补充

- `docs/12-controls-media.html` 新增 17.3.3：Shape 支持通用 `box-shadow`，但 V1 只按包围盒绘制，不沿点集/圆/椭圆轮廓发光；
- 新增白底示意图 `docs/assets/screenshots/14-shape-bbox-shadow.png`；
- `docs/09-properties.html`、`docs/19-theme-declarations.html`、`docs/appendix-d-theme.html` 同步边界说明；
- 本地引用检查通过。

#### 2026-11-17 Shape 图形类型下拉修复

- 根因：动态行通用循环只处理 string/number/integer/boolean，schema inline `enum` 被跳过；Shape 的 `shape` 属性没有下拉。
- 修复：新增通用枚举行（ComboBox），写回模型/引擎并进入撤销栈；Shape “图形类型”可选择 rect/filled-rect/round-rect/circle/ellipse/polyline/polygon。
- 新增 auto=2 回归；auto=2 319/0、auto=3 REPORT-OK、strict PASS、Release 319/0。
- 同步修正 Shape 包围盒示意图：白底、阴影仅围绕包围盒外缘。

#### 2026-11-17 Shape 属性适用性过滤与多图元编辑

- 用户反馈“图形类型能画，但线宽/半径/颜色改了没效果”。复核结论：引擎 setter 与绘制均正常，实际是**按图形类型的适用性不同**：
  - `radius` 仅 `round-rect`；
  - `ring-width` 仅 `circle`/`ellipse`（>0 时填充变环带）；
  - `filled-rect` 无描边/线宽；
  - `polyline` 无填充；
  - `points` 仅 `polyline`/`polygon`（分别 ≥2/≥3 点）。
- 属性面板按当前图形类型过滤不生效的行，并在“图形类型”下拉下方显示当前类型生效属性；切换类型延迟重建行（行集签名纳入图形类型，切换不同 Shape 也会重建）。
- 新增“多图元”分组（结构化列表编辑，替代 JSON 行）：
  - Shape 的“多图元”分组排在“轮廓阴影”之前（更常用）；“＋ 添加图元”/“删除”维护 `primitives` 数组；每个图元一组字段控件：形状下拉、X/Y/宽/高、填充色、描边色、线宽、圆角半径、环带宽度、顶点；
  - 字段按该图元形状过滤（round-rect 才有半径、circle/ellipse 才有环宽、polyline/polygon 才有点集）；
  - 点集使用行式文本（一行一点 `x,y`）；所有编辑即时写模型/引擎并 commitUndo；
  - 每个图元标题可单独收起/展开（只保留标题/删除行），并提供“收起全部图元 / 展开全部图元”；“多图元”分组默认收起；
  - 分组/图元标题使用 `[+]/[-]` 前缀（引擎默认字体缺少 ▸/▾ 字形，箭头不显示）；
  - 添加/删除/切换图元形状后延迟重建行（删除后重置折叠状态，避免序号错位）；行集签名包含图元数据，切换选中即显示正确值；
  - `applyModelToEngine` 回放 primitives（撤销/打开/重建路径）；同时补 syncShapePoints（单图元点集回放）；
  - `primitives` 非空时提示“顶层图形属性被 primitives 替代”；图元/点集超出控件 rect 时显示橙色溢出警告（当前引擎不裁剪，见 CR20261117001）；保存/打开 JSON 往返保留多图元。
- 独立颜色行（fill/stroke 等）写回后调用 commitUndo，颜色编辑可撤销并标记未保存。
- 回归：auto=2 新增类型适用性（round-rect/circle/polyline 行集）、多图元结构化增删/字段写模型/按类型行集/引擎同步/模型回放/save-open 保留；348/0。
- 验证：Debug `auto=2` 348/0、`auto=3` REPORT-OK、strict PASS；Release `auto=2` 348/0、`auto=3` REPORT-OK。
- 新增引擎 CR `CR20261117001`：Shape 图元绘制裁剪到控件 rect（默认建议裁剪，box-shadow 不受影响）。
- 文档：`docs/09-properties.html` 补适用性/多图元说明；`docs/12-controls-media.html` 17.3.1 生效属性表、17.3.2 多图元用法与自检项。

#### 2026-11-17 设计器最终视觉验证通过
- 用户确认柔光阴影视觉验证通过：`box-shadow` normal / hover / pressed / disabled 四态、状态字段部分覆盖与继承、alpha=0 显式关闭、Shape V1 包围盒阴影均符合预期；
- 四态白底截图与 Shape 包围盒示意图复核通过；属性面板状态子组、JSON/主题示例与文档说明一致；
- 设计器侧关闭；引擎项由引擎维护。

### CR状态
#### 设计器：closed（2026-11-17 视觉验证通过）
#### 引擎：closed（2026-11-17 交付并验证：柔光阴影状态 + 主题 :hover）

## CR20261117001 Shape 图元绘制裁剪到控件 rect

### 现状

Shape 的单图元绘制（rect/round-rect/circle/ellipse/polyline/polygon 的 fill/stroke/line-width/points）以及多图元 `primitives`，都按“控件左上角 + 图元局部坐标”直接绘制，没有对控件 `getDrawRect()` 做裁剪。图元 `rect`/`points` 超出控件范围时，内容会画到 Shape 之外，覆盖相邻控件，破坏布局隔离。

设计器侧已遇到实际场景：多图元组合图形（例如在 150×130 的 Shape 中放一个 `rect:[10,50,130,75]` 的 round-rect，加上点集到 y=52 的 polygon）中，图元坐标容易超出；目前只能靠人工把坐标收进 rect，既麻烦也容易误伤其他控件。`RenderDevice` 已提供 `pushClipRect/popClipRect`（GraphTool/RenderDevice 均有），引擎侧实现成本低。

### CR类型：requirement

### 修订记录

#### 2026-11-17 初次提交CR

**需求**：Shape 的图元绘制应支持裁剪到控件矩形，避免图元溢出影响其它控件。

**建议语义**：

1. 对 Shape 的**自身图元绘制**（单图元 fill/stroke/points，以及 `primitives[]` 的全部图元）统一裁剪到 `getDrawRect()`；
2. `box-shadow` 仍绘制在控件外侧，**不受**该裁剪影响（保持 CR20261112001 语义）；
3. 控件背景色/边框/焦点环绘制不受影响（本来就在 rect 内；边框按现有语义）；
4. 命中/选中/布局仍以控件 rect 为准（现状不变，裁剪只影响绘制）；
5. 嵌套容器已有 `clip-children` 时，Shape 裁剪应与父容器裁剪**求交集**（`pushClipRect` 的既有语义）；
6. 裁剪边界建议按绘制矩形（含 xScale/yScale 缩放）计算，边缘允许 1px 抗锯齿余量或直接硬裁，由引擎按后端一致性决定。

**属性/接口建议**：

- 推荐新增 Shape 布尔属性 `clip`（或 `clip-shape`），**默认 true**：设计器与用户预期一致，历史布局中溢出图元本来就会干扰其他控件，默认裁剪属于缺陷修复；
- 若引擎担心兼容性，也可默认 false + 属性 opt-in，但需在 CR 回复中明确，设计器会同步 schema/属性面板并在文档中标注默认值；
- 不新增 C ABI/Binding 函数；属性经现有 `SetBool/GetBool` 通道，布局 JSON 键与 schema 同步；
- 若采用“始终裁剪、不提供属性”，也请明确，设计器侧不需要属性面板行。

**测试建议**：

- 单图元：rect/round-rect/circle/ellipse 的 fill/stroke 部分越界（负 x/y、超出宽高）只绘制 rect 内部分；
- 点集：polyline/polygon 的 points 越界被裁剪；全部越界时不绘制；
- 多图元：`primitives` 中部分图元越界，只裁剪越界图元，其他图元不受影响；
- `box-shadow`：存在越界图元时阴影仍按包围盒在控件外侧可见；
- `clip=false`（如采用属性方案）时保持现有溢出绘制；
- 父容器 `clip-children` + Shape 裁剪的嵌套交集；
- SDL3/SFML/raylib 三后端像素/截图一致性。

**设计器侧配套（待引擎交付后）**：

- 若新增 `clip` 属性：schema 自动生成属性行，无需专用 UI；默认值按引擎交付同步；
- 用户手册补充“图元超出 rect 时默认裁剪”的说明与自检项；
- 多图元结构化编辑器仍允许坐标超出 rect（由引擎裁剪），不强制修改数据。

#### 2026-11-18 引擎设计 v1 评审（设计器侧）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261117001_Shape_Clip_Design.md` v1；详细意见见 `Temp/CR20261117001_Shape_Clip_Design_评审意见.md`。
- 结论：**通过（设计阶段）**，无阻塞。裁剪范围（单图元 + primitives）、`clip` 默认 true / `clip=false` 兼容、`beforeDraw/afterDraw` 顺序、父 `clip-children` 交集、命中/布局不变均与 CR 验收一致。
- 非阻塞建议：
  - 补“父容器偏移 + Shape 缩放”组合裁剪用例；C10 增加“有意越界旧布局 + clip=false”像素回归。
  - 设计器联调项写入设计：更新 `docs/12` 的“当前引擎不裁剪”提示与橙色溢出警告、schema 自动生成 `clip` 行、auto=2 增加 `clip` 开关/保存打开回归。
  - `clip` 键注释说明与 `clip-children` 的区别及未来通用 `clip` 的兼容边界；文档注明边界描边可能被硬裁切。
- CR 设计器项保持 open，待引擎交付后联调。

#### 2026-11-18 引擎交付与设计器联调

- 引擎交付：`UICornerstone.dll` SHA256 `7fcbce6ebe8b7056da98c42e0e72bbd3a0116727730878f5de782df6b15aa568`；已同步 `subModules/UICornerstone`。
- 引擎验证：`test_cr_shape_clip` 三后端 19/19、`test_shape` 17/17、SDL3 全量回归仅 4 项历史失败、`validate_layout --strict` 通过；设计 v2 已吸收 N1~N5 并补 C11~C13。
- 设计器侧：
  - schema 自动生成 Shape `clip` 布尔行；通用布尔行读回、引擎 `GetBool("clip")` 与模型同步；
  - 保存/打开回归：`clip=false` 持久化并在引擎生效；
  - 多图元溢出提示改为按 `clip` 状态显示“超出部分会被裁剪”或“clip=false，会画到控件外”；
  - `docs/09`、`docs/12` 更新 `clip` 默认 true / `clip=false` 兼容说明；
  - auto=2 353/0、auto=3 REPORT-OK、strict PASS；Release 353/0、auto=3 REPORT-OK。
- 子模块同步注意：`robocopy /MIR` 会删除 `.git`/`README.md`/`LICENSE`；本次已恢复，后续建议加 `/XD .git /XF README.md LICENSE`。
- 设计器侧关闭；引擎项由引擎维护（引擎已 closed）。

### CR状态
#### 设计器：closed（2026-11-18 引擎交付联调通过）
#### 引擎：closed（2026-11-18 交付并验证：Shape 图元裁剪到 rect）

## CR20261117002 TreeView 行内编辑器控件（属性面板动态行迁移）

### 现状

设计器属性面板的动态行区域目前是“扁平行池 + 手工绝对布局”：

- 每行 = Label + 编辑控件（EditBox / NumericUpDown / ComboBox / ColorPicker / CheckBox / Button / TextArea），由设计器按 schema 生成；
- 行高固定或按控件类型硬编码（普通行 26、TextArea 80/120），y 坐标手工累加；
- 滚动靠“行控件整体平移 + 手动隐藏越界行 + propDynamic 的 clip-children”模拟；
- 分组只是视觉上的标题按钮，不是真正的层级；多图元/页签等嵌套数据只能再做一层“假分组 + 展开状态集合”；
- 行控件跨控件复用（行池），程序化回填值会触发真实 change 回调，需全局 `m_propSync` 静默开关兜底；
- 动态增删行（例如多图元“添加图元”）必须整段重建行集，容易丢失焦点/滚动位置，代码量很大。

本次 Shape 多图元编辑器已经暴露了这些问题：每个图元带一组字段后，面板非常长，只能再加“逐图元收起 / 收起全部”这类手工折叠；视觉上也不像树，难以阅读层级。

引擎 TreeView 已有节点 `leadingControl`（行前置控件）和 `row-height`（全局行高），但没有“行尾/行内编辑控件槽”，也没有逐节点行高，无法直接承载属性编辑器。

### CR类型：requirement

### 修订记录

#### 2026-11-17 初次提交CR

**目标**：

1. TreeView 节点支持一个**行内编辑器控件槽**（trailing/editor control），用于放属性编辑控件；
2. 节点标签保持左侧列（列宽可配置），编辑器槽占剩余宽度，行列对齐；
3. 节点支持**逐节点行高**（0 = 继承树级），以容纳 TextArea（点集/items/menus 等多行编辑）；
4. 支持动态增删节点/编辑器时不丢失其他行的控件状态、焦点和滚动位置；
5. 滚动、展开/折叠、窗口缩放时编辑器控件跟随行矩形，且被树内容区裁剪；
6. 点击编辑器控件不触发行选中/展开/折叠（事件优先路由给编辑器）；
7. 不破坏现有 TreeView JSON/属性/leadingControl 语义。

**建议方案（A，推荐）：节点增加 trailing/editor 控件槽 + 逐节点行高**

- `TreeNode` 增加：
  - `std::shared_ptr<Control> editorControl;`（行内编辑控件；与 leadingControl 同生命周期语义，树只挂接不拥有）
  - `float editorWidth = 0.f;`（0 = 占满剩余宽度；>0 = 固定宽，右对齐/左对齐由 `editorAlign` 决定）
  - `float editorGap = 6.f;`
  - `AlignmentMode editorAlign = AlignmentMode::AM_MID_LEFT;`
  - `float rowHeight = 0.f;`（0 = 继承树级 `row-height`）
- TreeView 级增加：
  - `labelWidth`（标签列宽；0 = 自适应内容/沿用现行为）
  - 现有 `row-height` 作为缺省行高；
- 布局（相对内容区，已扣滚动条）：
  - `x = indent*depth + arrowW + leading占位 + labelWidth + gap`
  - 编辑器 `y = 行顶 + (行高 - 控件高)/2`，高度取控件自身高度并钳制到行高；
- 行高参与 `rebuildFlatRows`、滚动范围、`ensureSelectedVisible`、命中测试、行矩形查询；
- 编辑器控件纳入 `m_rowControls`，绘制排除/挂摘逻辑与 leadingControl 一致；
- 节点删除/树清空时先摘除编辑器（不销毁，由宿主管理）；
- 若 `editorControl` 为空，行为与现状完全一致（兼容）。

**属性/接口建议**：

- C ABI：
  - `UICornerstone_TreeViewSetNodeEditorControl(instance, tree, id, UIControlHandle editor)`（NULL = 解除）
  - `UICornerstone_TreeViewSetNodeEditorLayout(instance, tree, id, float width, float gap)`
  - `UICornerstone_TreeViewSetNodeRowHeight(instance, tree, id, float height)`（0 = 继承）
  - `UICornerstone_TreeViewSetLabelWidth(instance, tree, float width)`（或属性 `label-width`）
  - `UICornerstone_TreeViewGetNodeRect(instance, tree, id, float* x, float* y, float* w, float* h)`（含滚动偏移后的内容区坐标；便于宿主定位/调试）
- 属性系统别名（与 leadingControl 同风格）：
  - `item-editor-control`（SetPtr/GetPtr，配合 `item-id`）
  - `item-editor-width`、`item-editor-gap`、`item-row-height`
  - `label-width`（树级）
- C++ Binding 对应封装（`TreeViewSetNodeEditorControl` 等）；
- JSON/schema：设计器属性面板的编辑器控件由宿主运行时创建，**不需要**持久化到布局；如需复用 `leadingControl` 的 JSON 描述方式，可后续再加，V1 不要求。

**事件/焦点**：

- 鼠标按下命中 `editorControl` 时，事件路由给编辑器，不改变树选中行/展开状态（leadingControl 已有类似逻辑，可复用）；
- 编辑器获得焦点时，树不抢焦点；Tab 顺序由宿主管理；
- 节点被折叠/滚出视口时编辑器隐藏，展开/滚回时恢复；不得销毁；
- 编辑过程中删除节点/清空树：先触发编辑器的失焦/取消语义（或由宿主在删除前处理），不得悬挂。

**测试建议**：

- 单节点：设置 editorControl 后按行矩形对齐；点击编辑器不选中行；滚动后跟随；
- 行高：普通行 26、TextArea 行 80 混排，滚动范围/命中/`ensureSelectedVisible` 正确；
- 层级：3 层节点（组 → 子组 → 字段）展开/折叠后编辑器位置正确；
- 动态：展开状态下插入/删除节点，其他行编辑器不重建、焦点不丢；
- 多实例：两个 TreeView 各自的编辑器互不串扰；
- 兼容：未设置 editorControl 时截图/行为与现状一致；
- SDL3/SFML/raylib 三后端一致。

**方案 B（备选）：宿主行绘制回调**

- TreeView 暴露 `onRowDraw(node, rowRect)`，宿主自行绘制/定位控件；
- 灵活但宿主需处理裁剪、滚动、命中，复杂度高，不推荐 V1。

**方案 C（不推荐）：独立 PropertyGrid 控件**

- 引擎直接实现 schema 驱动属性表格（分组/行/编辑器/校验）；
- 与设计器 schema 强耦合、范围过大，建议后续再评估。

**设计器侧配套（引擎交付后）**：

- 用 TreeView 替换 `m_propDynamic` 行池：分组/字段/Shape 多图元/页签页等改为真实节点层级；
- 每个字段节点挂一个编辑器控件（复用现有创建/回调逻辑），滚动与折叠交给 TreeView；
- 逐节点行高承载 TextArea 行（点集、items、menus、primitives 点集）；
- 保留现有 auto=2 回归（300+ 项）作为迁移验收；分阶段迁移：简单字段 → 分组 → Shape 多图元 → 复杂文本行；
- 若引擎选择方案 B/C，请先在设计器侧做小范围原型再决定。

#### 2026-11-19 引擎设计 v1 评审（设计器侧）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261117002_TreeView_InlineEditor_Design.md` v1；详细意见见 `Temp/CR20261117002_TreeView_InlineEditor_Design_评审意见.md`。
- 结论：**有条件通过**。逐行几何、编辑器槽、生命周期、6 个 C ABI 与 T1~T14 总体可行。
- 阻塞项：
  - **B1**：§3.2 用 `upper_bound(m_rowTops, m_scrollOffset)` 取首个可见行会跳过“offset 恰在行顶/行内”的当前行；应回退一行或改 `lower_bound` 包含判断，命中测试同样处理。
  - **B2**：`editor x = labelX + labelWidth + gap`，而 `labelX` 含 `depth*indent + arrow + leading`；分组/字段跨层级时编辑器列会右移错位，与“行列对齐”目标冲突。建议 `labelWidth` 改为从内容区左边的全局列宽，或新增 `labelColumnX`/`editorColumnX`；否则属性面板无法形成统一编辑列。
- 需明确/补测试：
  - **B3**：`editorControl` 写“借用”但字段是 `shared_ptr`；需沿用 leadingControl 的非拥有包装（或 weak/裸指针），明确宿主销毁前解绑、`cloneNode` 不复制、删除只摘除。
  - **B4**：编辑器获焦后键盘事件（上下/Home/End/Delete/Enter）必须先给编辑器，TreeView 不得抢走；补 T15。
  - **B5**：§3.4 说收集 `flatRows`，与“滚出视口摘除/数量与可见行相关”矛盾；明确“可见行挂接”或“全部展开行挂接”，并定义编辑中滚出/折叠的焦点与文本状态；补 T16。
- 非阻塞：`GetNodeRect` 对折叠/滚出/非法 id/缩放语义；`editorAlign` 字符串/9 值映射；宽度/高度 0/负值钳制；行几何失效表；同控件多节点首次挂接顺序；子控件防双绘；编辑器失焦提交/IME。
- 对“待评审确认”5 点：1）`labelWidth=0` 自适应同意，固定列需先解决 B2；2）硬裁剪同意并文档注明；3）编辑器不进 JSON 同意，`label-width` 进 schema、`item-editor-*`/`item-row-height` 明确运行时；4）`editorWidth=0` 占满/align 仅水平同意，需定义 align 映射；5）6 个 C ABI 同意，补返回/失败语义。
- 修正 B1/B2 并明确 B3~B5 后，设计阶段通过；CR 设计器项保持 open，待引擎实施交付后迁移属性面板。

#### 2026-11-19 引擎设计 v2 复核（设计器侧）

- 复核对象：设计 v2；详细意见见 `Temp/CR20261117002_TreeView_InlineEditor_Design_评审意见.md` §8。
- **B1~B5 已闭合**：
  - B1 首行 upper_bound 回退 + slot 包含判断，offset=0/行内/行尾 spacing 明确；
  - B2 labelWidth 改为全局列，跨层级编辑器对齐；
  - B3 借用/no-op deleter/clone/解绑/删除语义明确；
  - B4 编辑器焦点键盘优先；B5 全部展开行挂接、滚出仅裁剪、折叠焦点回树；
  - §3.8 失效表、GetNodeRect 边界、负值钳制、T15~T20 已补。
- **B6（需修正/确认）**：§3.2 绘制公式 `y = cr.top + m_rowTops - m_scrollOffset` 缺少 `scaleY`；按逻辑坐标口径应为 `cr.top + (m_rowTops - m_scrollOffset) * scaleY`，否则 1.5×/2× 下绘制/命中/T13 偏移；GetNodeRect 的 contentLeft/editorX 也需明确逻辑/设备口径。
- 非阻塞：N1 全局列与深缩进/leading 重叠边界（建议最小列宽或 editorColumnX）；N2 SetNodeEditorAlign 注释 3 值 vs 9 值统一；N3 性能文案“可见行”应为“展开行”；N4 “editorWidth=0 占满”与“宽度为 0 用原宽”矛盾；N5 GetNodeRect 槽/行高措辞与 NULL 输出；N6 失效表补 moveNode/setItems/空树/字体；N7 横向滚动下固定列语义。
- 建议补 T21 深缩进/leading 不重叠、T22 横向滚动、T23 缩放绘制/命中/GetNodeRect 一致性。
- 结论：v2 整体可实施；修正/确认 B6 与 N1/N4 后设计阶段通过。CR 设计器项保持 open。

#### 2026-11-19 引擎设计 v3 复核（设计器侧）

- 复核对象：设计 v3；详细意见见 `Temp/CR20261117002_TreeView_InlineEditor_Design_评审意见.md` §9。
- **B6/N2/N3/N5/N6/N7 已闭合**：逻辑/设备坐标与 scaleY/scaleX、9 值 align、性能文案、GetNodeRect 边界、失效表、横向滚动。
- **B7（需修正）**：N1 的 `editorColumnX = max(m_labelWidth, maxLabelStart) + gap` + 标签裁剪 `[0, maxLabelWidth, maxLabelStart)`，当 `maxLabelStart > m_labelWidth` 时最深行 `labelX == maxLabelStart`，标签宽度为 0（不可见）。建议把 `labelWidth` 定义为标签文本列宽：`editorColumnX = maxLabelStart + m_labelWidth + gap`；或加最小文本宽。T21 需断言最深行标签可见。
- **N4 残留**：§3.3 仍写“宽度为 0 时使用控件原宽”，与“editorWidth=0 占满可用宽”矛盾，需删除/改写。
- 非阻塞：SetNodeLeadingControl/leading 尺寸变化后重算列；maxLabelStart 用内容逻辑坐标（不含 hScroll）；labelWidth=0/固定列切换时重置 editor rect。
- 结论：v3 基本通过；修正 B7 与 N4 后设计阶段通过。CR 设计器项保持 open。

#### 2026-11-19 引擎设计 v4 复核（设计器侧）

- 复核对象：设计 v4；详细意见见 `Temp/CR20261117002_TreeView_InlineEditor_Design_评审意见.md` §10。
- **B7 已闭合**：`labelWidth` 改为标签文本列宽；`editorColumnX = maxLabelStart + labelWidth + gap`；标签裁剪 `[0, maxLabelStart + labelWidth)`；最深行仍有完整文本空间；T21 补最深行标签非零可见。
- **N4 已闭合**：删除“宽度为 0 用原宽”，统一 `editorWidth=0` 占满可用宽、控件高<=0 回退行高。
- N8~N10 已处理：leading 变化重算列、`maxLabelStart` 不含 hScroll、labelWidth=0↔固定列切换重置 editor rect。
- 非阻塞文档：`m_labelWidth` 注释/schema 描述改“标签文本列宽”；浅层行标签额外空间策略；`viewH` 逻辑高度/`m_contentHeight` 注释；`labelColumnRect` 设备坐标转换。
- 结论：**设计阶段通过**，B1~B7 全部关闭，T1~T23 覆盖充分；引擎可按 §9 实施。CR 设计器项保持 open，待交付后迁移属性面板。

#### 2026-11-19 引擎实施代码 Review（设计器侧）

- 交付核对：DLL `75eccd80a3c908454b797e763a4b6a6427c8e146c0300bfad8c30e8e44338502`；schema/6 个 C ABI/Binding/属性别名已落地；`test_cr_treeview_editor` 三后端 22/22、`test_treeview` Enhanced/JSON/Scale2x 通过、strict 通过。
- 实现总体符合 v4（逐行几何、upper_bound 回退、全局列、B7 文本列宽、B6 scale、全展开行挂接、点击编辑器不选中、GetNodeRect 逻辑坐标）。
- 代码 Review 发现：
  - **B8（hScroll）**：`draw()` 标签裁剪 `clipW = (maxLabelStart + labelWidth)*scaleX` 未扣 `m_hScrollOffset*scaleX`；`nodeLabelRect` 的 `colEnd` 同样未扣。横向滚动 + 长标签时标签可越过列、盖住编辑器，双击矩形偏宽。
  - **B9（列失效）**：`setPtrProperty(kTreeItemLeadingControl)` 只 `syncRowControls()`，`setFont/setFontSize/setArrowGap` 未重建 metrics；`m_maxLabelStart/editorColumnX` 可能过期。
  - **B10**：PageUp/PageDown 仍用 `m_frameDrawRect.height / getStride()`，逐节点行高下翻页错误。
  - **B11**：行背景/选中/hover 用 `rowHeights` 而非 slot，点击行尾 spacing 会选中上一行但无背景高亮。
- 建议补 T24 hScroll 标签裁剪、T25 leading/font/arrowGap 列重算、T26 混合行高翻页、T27 slot 背景。
- 结论：接口/几何骨架可用；建议修复 B8/B9（属性面板可能出现横向滚动/leading 控件），B10/B11 影响交互/视觉。修复后再开始属性面板迁移；CR 设计器项保持 open。

#### 2026-11-19 引擎 B8~B11 修复交付与设计器属性面板迁移联调（设计器侧）

- 交付核对：DLL `80d5f99fc242a5e1a00cbee04fbd47b39ec3f3486c48493b20454ff78000f705`；B8 hScroll 标签裁剪、B9 leading/font/arrowGap 列重建、B10 PageUp/Down 逐行高、B11 行尾 spacing 背景槽高；`test_cr_treeview_editor` SDL3/SFML/raylib 25/25、`test_treeview` 全通过、SDL3 全量回归仅 4 项历史失败、strict PASS。
- 设计器迁移：`m_propTree`（TreeView）+ `ensurePropTree/buildPropertyTree/setPropTreeMode`；普通控件属性行映射为组节点（`pg:`）/图元节点（`pp:`）/字段节点（`pr:`），旧行控件作为 `editorControl` 挂接；`label-width=130`、`row-height=26`、`indent-width=12`，TextArea 行高按控件高度；bench/组件模板保留平铺行。
- 折叠性能：折叠组/图元只建标题节点 + 占位子节点；展开/折叠事件更新 `m_collapsedGroups/m_collapsedPrims` 并延迟 `m_pendingPropRowsRebuild` 重建；建树时统一展开再按状态收起（避免 addChild 自动展开）。修复迁移后 auto=3 自测放置样例 9.4s 超时问题：Debug auto=3 可在 8 秒内到达报告帧并 `REPORT-OK`。
- 回归：Debug auto=2 **372/0**、auto=3 `REPORT-OK`、strict PASS；Release auto=2 **372/0**、auto=3 `REPORT-OK`。新增回归：属性 TreeView 可见、组节点存在、平铺滚动条隐藏、组折叠删行/展开重建、Shape 图元树行与图元折叠/展开。视觉截图：`Temp/prop_tree_expanded.png`、`Temp/prop_tree_collapsed.png`（分组展开/收起、编辑列对齐）。
- 结论：CR20261117002 设计器侧迁移完成，设计器项置 closed；引擎项由引擎维护。

#### 2026-11-19 设计器响应引擎代码检视 P1/P2（属性面板 TreeView）

- 检视来源：引擎 `requirements/CR20261117002_Designer_PropertyTree_CodeReview.md`（引擎仓库，设计器侧只读）。
- **P1-1 双父/模式切换父链**：`attachPropTreeEditor` 挂树前先 `m_propDynamic.AddChild(editor)`（C ABI 自动从旧父/树摘除）再 `RemoveChild`，保证单父后再交给 TreeView 借用；`setPropTreeMode(false)` 按 `m_treeAttachedHandles` 统一重挂回 `m_propDynamic` 并恢复 CheckBox caption；`m_propTree` 本身经 C ABI `AddChild` 从 bench 摘除，无双父。离开树模式时清空树节点，避免隐藏树残留编辑器。
- **P1-2 惰性折叠**：确认 `rebuildDynamicRows` 在树模式下对折叠组/图元直接跳过字段行与编辑器创建（`m_collapsedGroups`/`m_collapsedPrims` 判断）；新增回归 `nud:font-size`、`emb:enum:caption-label:alignment` 在首次选中 Button 时不入行池。折叠组/图元仅建标题 + `ph:` 占位。
- **P2-1 展开/折叠焦点/滚动**：新增 `m_treeDeltas` 增量路径：展开/折叠回调记录 `pg:`/`pp:` 节点，`processPendingPropRowsRebuild` 只对该子树 `RemoveNode/AddNode`，不 `TreeViewClearItems`；增量重建跳过 `m_rowRefreshers`，保留其他编辑器焦点/未提交文本；新增回归断言折叠走增量（`m_propTreeIdSeq` 递增）。
- **P2-2 窄面板列宽**：新增 `propTreeLabelWidth(boxW)`（45%、90~190（18 号字）、窄面板给编辑列留 88px，最低标签 48）；`syncDynamicWidth`/`setPropTreeMode` 动态更新 `label-width`；新增回归 180→<190 且≥90、600→190。
- **P2-3 CheckBox caption**：`attachPropTreeEditor` 清空 caption 前按 handle 备份；离开树模式统一恢复；新增回归树模式 caption 为空、切 bench 后恢复为 `playing`。
- 非阻塞：`emitPropertyTreeSpec` 对未入行池行做一次性诊断；组父节点按现有组顺序创建（“轮廓阴影”先于子组）；占位 `ph:` 在 expand 回调同帧 tick 内被增量替换，不产生可见闪烁；`SetNodeRowHeight` 仅在非默认行高调用。
- 回归：Debug auto=2 **381/0**、auto=3 `REPORT-OK`、strict PASS；Release auto=2 **381/0**、auto=3 `REPORT-OK`。视觉：`Temp/prop_tree_delta_expanded.png`、`Temp/prop_tree_delta_collapsed.png`（增量子树展开/收起、编辑列对齐、无占位行）。
- 结论：引擎检视 P1-1/P1-2 已修复，P2-1/P2-2/P2-3 同步处理；设计器项维持 closed。

#### 2026-11-19 复核残留处理 + 动态行 18 号字

- **残留 1**：新增 `pruneTreeEditorSets(attachedNow)`；全量建树和增量子树更新完成后，把不再挂在树上的编辑器立即重挂回 `m_propDynamic` 并恢复 caption，同时裁掉旧句柄/备份，避免 `m_treeAttachedHandles`/`m_treeCaptionBackup` 长期累积。
- **残留 2**：`setPropTreeMode(false)` 先按备份恢复，再按行池键 `poolCheckboxCaption(kind)`（`chk:`/`chkshadow:`/`emb:chk:`）兜底重建 CheckBox caption，覆盖树模式期间被其他路径复用的情况。
- **残留 3**：新增“树模式 → bench → 组件实例 → 普通控件 → 再次切换”连续切换回归：检查树可见性、编辑器句柄集在平铺/组件模式清空、回到普通控件后重新挂接且数量稳定。
- **动态行 18 号字**：`kPropLblFont=18`、`kPropLblH=26`；TreeView `font-size=18`；`takePoolRow` 对动态行控件统一设置 18 号字；TextArea/items 行高相应调整为 98/120；标签列宽改为 90~190；`docs/09` 补充说明。视觉：`Temp/prop_tree_font18b.png`。
- 回归：Debug auto=2 **395/0**、auto=3 `REPORT-OK`、strict PASS；Release auto=2 **395/0**（首次运行 P110 偶发失败，连续两次重跑 395/0）、auto=3 `REPORT-OK`。
- 结论：引擎复核残留项已处理，动态行字号统一为 18；设计器项维持 closed。
- 2026-11-19 后续（CR20261119001）：视觉验证发现单父下 TreeView 编辑器点击丢失（引擎 MouseDown 命中 editorControl 后 return false，未派发子控件）；设计器临时恢复双父兼容层并新增点击回归。2026-11-20 引擎交付 DLL 937bbe6… 修复 TreeView 内部派发；设计器已移除双父兼容层、恢复单父，点击回归通过。增量子树 `attachedNow` 改为实际成功挂接集合，离树编辑器显式隐藏。

### CR状态
#### 设计器：closed（2026-11-19 属性面板 TreeView 迁移联调通过）
#### 引擎：closed（2026-11-19 交付并验证：TreeView 行内编辑器控件）

## CR20261119001 TreeView 行内编辑器点击事件未派发给编辑器

### 现状

设计器属性面板 TreeView 行编辑器在“编辑器只挂 TreeView（单父）”时无法点击/输入；控件能正常绘制，但鼠标事件不生效。

根因（引擎代码）：

- `TreeView::handleEvent` 的 MouseDown 分支命中 `node->editorControl` 后直接 `return false;`，不再调用 `ControlImpl::handleEvent(event)` / `dispatchToChild(event)`。
- 编辑器是 TreeView 的子控件，TreeView 返回 false 后事件回到父容器 `propDynamic`；父容器只能派发给自己的 children，无法转交给 TreeView 的子控件，导致编辑器收不到 MouseDown。
- 设计器此前将编辑器同时保留在 `propDynamic` children（双父）时，父容器可按坐标命中编辑器并派发，因此问题被掩盖；CR20261117002 单父修复后暴露。

### CR类型：bug

### 修订记录

#### 2026-11-19 设计器联调发现

- 复现：普通控件属性树展开“常规”，点击 CheckBox 不切换、点击 EditBox 不聚焦；程序化设置正常。
- 建议修复：MouseDown 命中 `editorControl` 时改为
  `ControlImpl::handleEvent(event); return true;`（或 `dispatchToChild(event)` 并消费），保证：
  - 编辑器收到 MouseDown/MouseUp；
  - 不改变树选中行/展开状态；
  - 不影响编辑器外区域的行选中。
- 建议补 T28：点击编辑器 CheckBox 切换、EditBox 获得焦点、树选中行保持不变。
- 设计器临时措施：恢复“编辑器同时保留在 `propDynamic` children”的双父兼容层，并新增 auto=2 点击回归（CheckBox 切换/恢复、EditBox 聚焦、树行不选中）；Debug auto=2 399/0、auto=3 REPORT-OK、Release 399/0、auto=3 REPORT-OK、strict PASS。
- 待引擎修复 DLL 交付后，设计器移除双父兼容层，恢复单父并复跑点击回归。

#### 2026-11-20 设计/代码评审与单父回归

- 评审对象：引擎 `design/CR20261119001_TreeView_Editor_Click_Design.md` v1（事后补记）与 `src/TreeView.cpp`、T28；详细意见见 `Temp/CR20261119001_TreeView_Editor_Click_Design_评审意见.md`。
- 结论：**通过（无阻塞）**。§4.1 编辑器命中 `ControlImpl::handleEvent + return true`、§4.2 leading `selectNode + handleEvent + return true` 与代码一致；影响面仅 handleEvent，无 ABI/schema/布局变化。
- 非阻塞建议：
  - T28 补 leading 点击、编辑器外行点击、禁用/隐藏编辑器、滚动/滚出视口（T29）覆盖；当前 T28 仅 CheckBox 切换/选中不变/EditBox 聚焦。
  - §4.3 “编辑器优先于箭头”与代码先判箭头不一致；需文档或代码统一。
  - MouseUp 分支 `m_pressedRow = -1;` 重复一次，建议清理。
  - 滚出视口编辑器 rect 可能保留旧值，`isContainsPoint`/covered 存在误命中风险；建议 T29 验证或对非 flatRows 重置 rect。
  - T28 编辑器仍先挂 BENCH 再挂 TreeView（双父），未覆盖单父；设计器 auto=2 单父点击回归已覆盖。
- 交付核对：DLL `937bbe6bc3382e0c93217b193359d5882b59db708a7bc5c3799b140f1d69cb65`，设计器 Debug/Release 已同步。
- 设计器单父恢复：移除双父兼容层；`attachPropTreeEditor` 先回 `propDynamic` 再 `RemoveChild` 后交给 TreeView；离开树模式/裁剪时重挂回 `propDynamic` 并恢复 caption；`prune` 显式隐藏。
- 回归：Debug auto=2 **399/0**、auto=3 `REPORT-OK`、strict PASS；Release auto=2 **399/0**、auto=3 `REPORT-OK`；点击回归（CheckBox 切换/恢复、EditBox 聚焦、树行不选中）全部通过。
- 结论：CR20261119001 设计器项 closed；引擎项由引擎维护（镜像已 closed）。

#### 2026-11-20 引擎修订复核（v2）

- 已闭合评审项：
  - 编辑器命中已提前到 `m_pressedRow`/箭头判断之前，与 §4.3 一致；
  - T28 夹具移除编辑器先挂 BENCH 的双父做法，真实覆盖 TreeView 单父；
  - T28 增加“编辑器外行点击仍选中”；
  - MouseUp `m_pressedRow` 重复已清理；
  - 引擎 `test_cr_treeview_editor` 三后端 **29/29**，`test_treeview`、SDL3 全量回归、strict 通过。
- 最终交付：DLL `102c260f24e5dc2867dfeabc5a52c0055eda79c232f7f98f829ef982b3d4d69e`，已同步子模块；设计器 Debug/Release 已同步。
- 设计器复验：单父点击回归通过；Debug auto=2 **399/0**、auto=3 `REPORT-OK`、strict PASS；Release auto=2 **399/0**、auto=3 `REPORT-OK`。
- 剩余非阻塞：T28 未单列 leading/禁用/滚动（设计器覆盖普通点击；T29 可后续补强）；leading 仍按坐标派发全部子控件（文档已注明）；测试文件末尾 `printf` 重复一次（仅测试输出）。
- 结论：设计/代码复审通过，CR20261119001 关闭。

### CR状态
#### 设计器：closed（2026-11-20 单父点击回归通过）
#### 引擎：closed（2026-11-20 交付并验证：编辑器点击派发回归）

## CR20261121001 统一声明式槽控件（标准加载器）

### 现状

- TreeView `editorControl`、ListView 行/列 leading、Tab/StatusBar 任意 leading 目前只有 runtime API，未进入声明式布局 JSON。
- 其他项目用标准 `LayoutParser` 加载设计器导出的布局时，这些槽控件不会生成；`icon` 只能表达资源串，不能表达任意控件。
- 设计器若用私有 `x-designer-slots` 承载运行时 UI，其他项目不实现该扩展就会丢 UI。

### CR类型：requirement

### 修订记录

#### 2026-11-21 初次设计（v1，已被 2026-11-24 v2 修订）

- 设计文档：`design/12_槽控件标准加载器设计.md`；兼容性缺口：`design/13_标准加载器兼容性缺口.md`。
- 目标：槽控件写入标准 JSON，标准加载器可直接创建/显示，不依赖设计器运行时；不包含 trailingControl 与 ContextMenu V1。
- 引擎侧要求（v2 修正后）：
  1. tree-view `items[]` 新增 `editorControl`、`editorWidth`、`editorGap`、`editorAlign`、`rowHeight`；`leadingControl` 保持，`alignment` 仅表示 leading。
  2. list-view `rows[]`/`columns[]` 新增 `leadingControl`；`columns[].icon` 当前为 deferred（解析跳过），不是兼容回退；导出时迁移为 `leadingControl` 图片；`cellControls` 保持。
  3. tab-control/status-bar `tabs[]`/`items[]` 新增 `leadingControl`；icon 资源串可回退；**Tab/Status 均挂树可交互**（`addControl`，普通控件级任意事件/焦点/键盘）；Tab 槽命中抑制页签切换，Status 槽命中抑制段 onClick/菜单；交互标记统一为 `bool leadingInteractive`（parser true / CABI false）。CABI legacy 槽事件照常派发但不抑制宿主行为（点击会同时触发页签切换/段点击，手册注明）。缩放/命中统一走 `getDrawRect`（宿主 scale × 槽 scale），`setRect` 只传局部逻辑尺寸。status-bar `icon` 解析已支持但 schema 未声明，本 CR 补声明。
  4. 所有权：LayoutParser 直接写 `TreeNode` public 字段或使用 C++ `shared_ptr` setter 注入；声明式槽控件由宿主拥有。tree-view editor **不新增 setter/重载**（`editorControl`/`editorWidth`/`editorGap`/`editorAlign`/`rowHeight` 直接写字段）；list-view 行/列/cell、menu-bar 使用现有 shared_ptr setter；tab/status 需 `addControl`/`removeControl` 挂树并管理 capture/focus。CABI 借用语义不变。
  5. 槽控件 JSON 复用普通控件工厂/属性/事件；id 可选并注册；递归深度默认上限 8、可配置 1..64（根 JSON `max-nest-depth` > setter > 默认）；重复槽/非法类型 warning 后跳过。
  6. `icon`/`leadingControl` 并存：Tab/Status `leadingControl` 优先 + warning；ListView 无 icon 回退。
  7. 不新增 C ABI；parser 内部使用 C++ setter/布局函数；如需新增辅助函数，保持 ABI/类布局不变。
- 测试要求：schema/存量 strict；5 宿主槽创建/几何/裁剪/滚动/id；所有权/删除/重复 id/深度；TreeView editor 行高/列宽（直接字段）；ListView 行/列；Tab/Status 挂树事件/焦点/键盘/页签切换与段点击抑制；CABI legacy 事件派发但不抑制；缩放/命中：1.5×/2×、槽 `scale=1/1.5/2`、`getDrawRect` 映射、文字偏移、旧 icon 回归；三后端；旧布局回归。
- 设计器侧：能力注册表 + “槽控件”组；导出原生字段，不使用 `x-designer-slots` 作为运行时数据源；item 行式编辑器改结构化/read-modify-write；补标准加载端到端验收。
- 关联缺口：G1~G3 本 CR；G4 ContextMenu 目标绑定、G5 item 编辑器字段保留、G6 事件 sidecar、G7 标题见 `design/13_标准加载器兼容性缺口.md`，另立 CR/任务。
- 状态：设计器 open（v1 待评审）；引擎 open。

#### 2026-11-24 评审修订 v2（B1~B6/N1~N5）

- 评审：引擎 `CR20261121001_评审意见_2026-11-24.md`，结论有条件通过；B1~B6 已按下列修订：
  - **B1**：ListView 行/列 `icon` 实际为 deferred（LayoutParser 显式跳过，`columns[].icon` schema 允许但无视觉）；设计/缺口文档改为“无 icon 回退，`leadingControl` 是首个图标机制”；icon 标 deprecated，导出迁移为 `leadingControl` 图片。
  - **B2**：补宿主能力矩阵；tab-control/status-bar leading **仅展示**（未挂子树，无事件/焦点/父缩放继承），设计器限制为展示型控件并警告；交互需求另立“leading 挂树化”CR。（2026-11-25 用户更正：Tab/Status 均挂树接收任意事件）
  - **B3**：补所有权矩阵；LayoutParser 以 C++ shared_ptr setter 注入，声明式槽由宿主拥有；tree-view editor 新增 parser-only shared_ptr 重载（2026-11-25 D1 修订：改为直接写 public 字段，不新增重载）；CABI 借用语义保持。禁止走 CABI 空 deleter 路径。
  - **B4**：补 JSON↔CABI↔C++ 四层映射；明确 `alignment`=leading、`editorAlign`=editor；`rowHeight` 为新增节点 JSON；运行时仍走现有 setter/CABI。
  - **B5**：schema 策略明确——tree-view.items/list-view.rows/menu-bar.menus/tab-control.tabs 维持宽松、新增显式 properties 不收紧；list-view.columns 保持 closed，新增 leadingControl、icon 标 deprecated；status-bar.items 补 icon 声明 + leadingControl；存量 strict 回归。
  - **B6**：递归深度默认 8、可配置 1..64（根 JSON `max-nest-depth` > setter > 默认）为新增实现，LayoutParser 增加 RAII 深度计数，覆盖槽、components、内嵌控件 children 等创建控件树的路径；caption-label 为属性对象不占深度；超限 warning 跳过。
- **N1**：文档/CR 统一使用 `menu-bar`。
- **N2**：Tab/Status 槽缩放由 LayoutParser 注入/宿主同步，纳入 1.5×/2× 验收。（已由 2026-11-25 用户更正：缩放/命中走 `getDrawRect`，宿主 scale × 槽 scale，见下）
- **N3**：G4 ContextMenu 另立 CR，补解析时序/缺失 id/多目标/销毁解绑/与内嵌 contextMenu 优先级边界。
- **N4**：设计器侧能力注册表/行式编辑器改造不作为引擎 closed 条件；引擎以字段/解析/schema/测试为准。
- **N5**：status-bar `icon` 与 `leadingControl` 并存时 leading 优先 + warning。
- 文档已更新为 v2：`design/12_槽控件标准加载器设计.md`、`design/13_标准加载器兼容性缺口.md`。
- 结论：设计器侧 v2 已提交复核；CR 保持 open，待引擎复核。

#### 2026-11-24 引擎复核通过（v2.1）

- 复核意见：引擎 `CR20261121001_复核意见_v2_2026-11-24.md`；结论 **通过**，B1~B6/N1~N5 全部闭合。
- 技术可行性确认：TreeView editor parser-only shared_ptr 重载不改变类布局/vtable（2026-11-25 D1 修订：改为直接写 public 字段，不新增重载）；ListView/Tab/Status/Menu setter 现签名即 shared_ptr；禁止 CABI 空 deleter 约束正确。
- N-a：设计 6.4/6.5 示例已注明“迁移/新建后仅保留 leadingControl”；N-b：宽松 items 新字段补“仅文档/生成器声明，运行时 LayoutParser warning 兜底”。
- 后续：引擎按 schema + LayoutParser（深度/所有权/visual-only 缩放）→ 测试 → 文档实施；设计器侧能力注册表/行式编辑器/端到端联调独立验证，不作为引擎 closed 条件。
- CR 设计器项保持 open 待实施/联调；引擎项待实施验证后置 closed。

#### 2026-11-24 引擎实施设计评审（设计器侧）

- 状态：历史评审记录；S1~S4 已由 2026-11-25 引擎设计 v2 修订闭合，见下。
- 评审对象：引擎 `design/CR20261121001_Declarative_Slot_Controls_Design.md`；结论 **有条件通过**，S1/S2/S3/S4 为实施前阻塞项。
- **S1** Tab/Status 槽要求：用户已明确要“和普通控件一样接收任意事件”，不是 mouse-only。仅手动转发鼠标无法覆盖焦点/键盘/IME/滚轮/右键等；需 `addControl` 挂宿主树，`handleEvent` 先派发子控件，焦点/键盘走 FocusManager；声明式槽命中抑制页签切换/段 onClick/菜单（不依赖 handleEvent 返回值）；删除/替换清 capture/focus；旧 icon 不吞。
- **S2** 坐标/缩放/命中契约更正：`setRect` 只传局部逻辑尺寸；最终位置/尺寸由 `getDrawRect` 叠加宿主 scale × 槽 scale（Tab/Status 均 `addControl` 父复合）；绘制/命中/手动转发统一用 `getDrawRect`；页签/段宽度与文字偏移按实际显示宽；旧 icon 保持原缩放并回归。
- **S3** `max-nest-depth` 成员需在解析入口保存/恢复，避免单次覆盖泄漏到下一次；补优先级回归；非法类型/越界 warning；设计器 v2.6/CR 已同步为默认 8、可配置 1..64（JSON > setter > 默认）。
- **S4** ListView 行/列 leading 替换、`removeColumn`、`setColumns` 未摘除旧 attached 控件（仅 removeRow 正确），也未清理 capture/focus；需统一 detach，补删除列/重建/替换测试。
- **S5（已闭合）**：引擎 v2 修订为不新增重载——`TreeNode` 字段 public，parser 直接赋值即拥有，`syncRowControls` 自动挂树；CABI 借用不变。S5 的重载命名/歧义问题消除。
- **S6** caption-label 为属性对象不占深度，设计器 `design/12` 已同步修正为 v2.6；**S7** Tab 槽事件/页签切换抑制；**S8** 测试补强（Tab/Status 挂树事件/焦点/键盘/页签切换与段点击抑制、TreeView 折叠展开、id/深度/缩放/列生命周期）。
- 评审意见：`Temp/CR20261121001_Declarative_Slot_Controls_Design_评审意见.md`。
- 后续：引擎已按 S1~S4 修订（2026-11-25 设计评审闭环）；S5/S6 已同步；CR 状态不变（设计器 open / 引擎 open）。

#### 2026-11-25 用户更正：Tab/Status 任意事件/挂树与缩放/命中契约

- **Tab/Status**：槽控件要像普通控件一样接收任意事件，不是 mouse-only。用 `addControl` 挂入宿主子树，rect 用宿主局部坐标；绘制由 `ControlImpl::draw`（移除手动槽绘制），事件走 `dispatchToChild`，焦点/键盘走 FocusManager；Tab 槽命中抑制页签切换，Status 抑制段 onClick/菜单（不依赖 handleEvent 返回值）；删除/替换清 capture/focus。
- **缩放**：`setRect` 只传局部逻辑尺寸；最终位置/尺寸由 `getDrawRect` 叠加宿主 scale × 槽 scale（Tab/Status 均 `addControl` 父复合自动叠加，无需手写 `refreshScaleWith` override）。槽 `scale` 复用普通控件字段，默认 1。保留父复合 scale，去掉 `setRect` 尺寸里的 `sx/sy`，二者只做一处叠加。
- **命中**：Tab/Status 走标准 `dispatchToChild`/`isContainsPoint`；任何手动转发必须使用同一 `getDrawRect` 映射，不能直接拿宿主坐标或未缩放 rect。
- **布局**：页签/段宽度与文字偏移按槽实际显示宽（`getDrawRect().width` 或逻辑宽 × effective scale），不能再用 `fontSize * ratio * sx` 估算。
- **兼容**：旧 icon 保持原缩放与页签切换/段点击行为；交互标记统一 `leadingInteractive`（CABI false/parser true）；CABI legacy 交互槽事件派发但不抑制（双行为）手册注明；旧布局回归。
- 测试：1.5×/2×、槽 `scale=1/1.5/2`、Tab/Status `addControl`、点击命中、页签切换/段点击抑制、文字偏移、焦点/键盘、Tab/Status 删除/替换、旧 icon 回归。
- 评审意见：`Temp/CR20261121001_Declarative_Slot_Controls_Design_评审意见.md`（2026-11-25 修订版）。

#### 2026-11-25 D1/D2 同步（设计器侧）

- **引擎设计 v2**：已按 S1~S8 修订（挂树任意事件、`getDrawRect` 缩放/命中、深度单次覆盖、ListView 生命周期、直接字段、测试 19 项）；设计器复核通过。
- **D1 TreeView editor 注入路径**：同步为 parser 直接写 `TreeNode` public 字段（`editorControl`/`editorWidth`/`editorGap`/`editorAlign`/`rowHeight`），不新增 setter/重载；`syncRowControls` 自动挂树；CABI 借用不变。设计 12 §5.2/§6.1/风险表、设计 13、评审 S5 已更新。
- **D2 交互标记**：统一为单一 `bool leadingInteractive`（`TabPage`/`StatusItem`），移除 `leadingFromIcon` 双字段；声明式 parser `true`，CABI legacy `false`。明确 CABI legacy 槽“事件照常派发但不抑制宿主行为”（点击会同时触发页签切换/段点击），设计 12/13 与手册计划已注明。
- **N1**：设计 12 §5.3 补非法类型/越界值 warning 忽略、不 clamp。
- **N2**：ListView 生命周期为引擎实现层修复，设计器文档不展开。
- **N3**：设计 12 §7 加载流程改为“挂树后父复合自动继承上下文/缩放（`getDrawRect`）”。
- 结论：D1/D2 已闭环；设计器侧设计完成，待引擎实施/联调；CR 保持 open。

#### 2026-11-25 设计评审闭环

- 引擎设计 v2 核对通过：S1~S8 全部闭合（挂树任意事件、`getDrawRect` 缩放/命中、深度单次覆盖、ListView 生命周期、直接字段、测试 19 项）。
- 设计器 v2.6 核对通过：D1（直接字段，不新增 setter/重载）、D2（单一 `leadingInteractive` + CABI legacy 语义）、N1（非法深度 warning 忽略不 clamp）、N3（挂树父复合继承）全部落地；N2 确认为引擎实现层。
- 无剩余阻塞项，可进入实施。
- CR 状态不变：设计器 open（设计评审闭环，待实施/联调）；引擎 open（待实施验证）。

#### 2026-11-25 引擎实施交付代码检视

- 检视文档：`Temp/CR20261121001_引擎实施代码检视_2026-11-25.md`。
- 已核对：槽解析/深度、TreeView 直接字段、ListView detach、Tab/Status 挂树与抑制、schema/docs/README、DLL SHA `a3853875…ae97`；设计器 auto=2 432/0、auto=3 REPORT-OK、主布局 strict PASS。
- **P0**：Tab/Status 槽宽度与文字偏移把 `getScaleXX()`（已是宿主×槽）放进本地坐标后再乘 `sx`，1.5×/2× 下图标/文字/命中重复放大；旧 icon 回归。需统一坐标域并补缩放测试。
- **P0/P1**：Tab/Status 槽预派发使用 `ControlImpl::handleEvent`，interactive 子控件不消费时会给宿主置 Pressed 且 MouseUp 跳过复位；legacy 路径末尾再次基类派发，MouseMove/Up/Wheel 双派发（Button 双 click、CheckBox 双切换）。需改 `dispatchToChild` + 单次派发/宿主 press 复位。
- **P1**：`setStatusItemLeadingControl`/`setTabLeadingControl` 替换时未复位 `leadingInteractive=false`，CABI legacy 替换声明式槽会误抑制。
- **P1**：`list-view.columns` schema 为 closed 但缺 `leadingControl`；strict 工具未报是校验器宽松，生成器/外部校验会拒绝。
- **P1**：`test_cr_slot_controls` 仅 4 宿主（无 menu）、无 Status 点击、无 1.5×/2×、无 legacy、无深度恢复/非法值、删除列未断言槽析构；20/20 不足以证明 S1~S3。
- **P1 交付**：引擎工作区源码/测试/样例未提交（`test_cr_slot_controls.cpp`、`layouts/cr_slot_controls.json` untracked；子模块 dirty），干净 checkout 不可复现。（已由引擎 commit `fa74a70`/`86780b9` 与设计器子模块提交 `d5095b0`/`ba884cb` 修复）
- 结论：引擎实现主体通过，但建议先修 P0/P1 并提交源码/测试/样例后再联调闭环；设计器侧暂不把当前交付标记为联调完成。

#### 2026-11-25 引擎修复复核

- 复核文档：`Temp/CR20261121001_引擎实施修复复核_2026-11-25.md`；引擎 commit `fa74a70` + `86780b9` + `9e80915` + `a37d730` + `0089b05`，DLL SHA `26a4f931…dcbb`；测试 79/79。
- P0 重复缩放：`slotOwnScaleX()` 修复，1.5×/2× + 槽 1×/2× 宽度/命中通过。
- P0/P1 预派发/双派发：`dispatchToChild` + `slotDispatched` + MouseUp press 复位；legacy 单次派发通过。
- P1 `leadingInteractive` 替换复位、`list-view.columns` schema 已修。
- `test_cr_slot_controls` 扩展至 73 项（Pressed/文字 x/caption-label 补测），SDL3 复跑 73/73；设计器 auto=2 432/0、auto=3 REPORT-OK、主布局/样本/导出 golden strict PASS。
- 非阻塞补测已完成（Pressed/文字 x/caption-label/Menu 点击）；release 子模块已在设计器侧提交并更新指针。
- 结论：设计器检视 P0/P1 已闭合，**同意进入设计器联调复核**。

#### 2026-11-25 最新引擎代码检视（基线/范围）

- 检视文档：`Temp/CR20261121001_最新引擎检视_2026-11-25.md`。
- 代码 HEAD `0089b05`（DLL 26a4…）；设计器子模块已同步 release `20924d7`、父仓指针 `8c4bc8f`；`layouts/cr_slot_controls.json` 已采用最新 5 宿主样本。
- 最新代码未发现新 P0/P1；范围增量（独立 context-menu leading、cellControls layout fill、checked 别名、FocusManager 修复）已由用户确认按引擎改动执行。
- 结论：基线/范围已锁定，**开始第二批设计器 UI**（能力注册表、槽属性面板、创建/编辑/删除、预览、手册）。
- 第二批第一版已落地：编辑菜单“槽控件…”、目标/槽位能力枚举、槽 JSON 编辑（TextEditorDialog）、清空槽、撤销，用户手册 10.10；auto=2 433/0、auto=3 REPORT-OK、strict PASS。

#### 2026-12-01 用户视觉验收（关闭）

- 用户确认 CR20261121001 视觉验证通过；设计器侧关闭。
- 引擎项按引擎清单维护，本清单不代改。

### CR状态
#### 设计器：closed（2026-12-01 用户视觉验收通过）
#### 引擎：closed（2026-12-01 修复复核 79/79 + 设计器视觉验收通过）

> 注：引擎方通知引擎项已置 closed；设计器代码检视发现 P0/P1，建议引擎补丁/复核后再闭环；引擎状态以引擎方最终维护为准。

## CR20261126001 ContextMenu 条目 leadingControl 运行期 C ABI（画布直显配套）

### 现状

- CR20261121001 已让 `LayoutParser` 支持 `context-menu.items[].leadingControl/leadingGap`；设计器预览/导出布局可见。
- 运行期 API 只有 `UICornerstone_ContextMenuAddItemEx` 返回 `MenuItem` 句柄；`MenuItem` 未实现 `setPtrProperty("item-leading-control")`，`ContextMenu` 也未暴露内部 `MenuPanel` 句柄。
- 设计器第三批“画布直显槽控件”已用现有 ABI/通用属性覆盖 tree-view、list-view、tab-control、status-bar、menu-bar；独立 `context-menu` 因内部面板句柄不可达，只能继续用预览验证。
- MenuBar 可经 `MenuPanel` 的 `item-id` + `item-leading-control` 通用属性挂载，不需要新 ABI；ContextMenu 无法复用该路径。

### CR类型：requirement

### 修订记录

#### 2026-11-26 设计器第三批画布直显配套

- 需求：为独立 `context-menu` 条目提供运行期挂载/解除 `leadingControl` 的 C ABI；建议以下任一形态：
  1. `UICornerstone_ContextMenuSetItemLeadingControl(UIInstance, UIControlHandle menu, int index, UIControlHandle leading)`：`index` 为条目序号（含 separator 口径需明确），返回 1/0；`leading=NULL` 解除。
  2. `UICornerstone_MenuItemSetLeadingControl(UIInstance, UIControlHandle item, UIControlHandle leading)`：`item` 为 `ContextMenuAddItemEx`/MenuBar 返回的 `MenuItem` 句柄；`leading=NULL` 解除。该形态也可同时简化 MenuBar 条目槽。
- 语义与 CR20261121001 对齐：声明式槽由宿主拥有；CABI 借用语义（调用方保证生命周期），替换/NULL 解除时摘树并清 capture/focus；挂载后重算菜单面板尺寸。
- 可选补充：`UICornerstone_MenuItemSetLeadingGap` 或通用 `leading-gap` 运行期属性，便于画布/运行期调整间距。
- 测试要求：挂载/替换/解除、越界/空句柄、菜单尺寸重算、点击命中、销毁菜单后不悬挂、CABI 借用生命周期、预览/导出回归。
- 设计器侧：ABI 到位后第三批画布直显补齐 ContextMenu；当前其余 5 宿主已实现画布直显。

#### 2026-11-26 引擎设计评审（设计器侧，有条件通过）

- 评审对象：引擎 `design/CR20261126001_ContextMenu_MenuItem_LeadingControl_Design.md` v1；评审意见：`Temp/CR20261126001_设计评审意见_2026-11-26.md`。
- 结论：**有条件通过**。同意 MenuItem 级 ABI + 通用属性、不新增 ContextMenu 索引入口；设计器 ghost 先从 bench 摘除再挂载，符合“已挂父返回 0”约定。
- 阻塞项：
  - **B1 统一校验入口/实例校验分层**：`SetPtr`/`item-leading-control` 路径当前可绕过实例/父/环校验；需把结构校验放进 `MenuItem` 共用 helper，CABI/属性路径做实例校验，Parser 路径可跳过实例校验（parse 阶段上下文未就绪）。
  - **B2 失败原子性/返回值/detach 守卫**：替换先校验新槽再 detach 旧槽；`setLeadingControl/setLeadingGap` 返回 bool；同指针仅在已挂载时幂等；`LeadingControlSlot::detachFrom` 仅在 parent==host 时 `setParent(nullptr)`。
- 建议项：B3 槽子树焦点清理；B4 设计文档表述修正（`~MenuItem`/`setFloatProperty` 已存在、`LeadingControlSlot::detachFrom` 仅 MenuItem 使用）；B5 补 gap/separator/同指针/parser 槽替换/属性对称等测试；B6 gap 6 默认与 max-gap 语义注记。
- 设计器侧状态：等待引擎按 B1/B2 修订并实施；交付后按评审意见第 5 节接入 ContextMenu 画布直显。

#### 2026-11-26 引擎设计 v2 复核（设计器侧，有条件通过）

- 复核对象：引擎设计 v2（`trySetLeadingControl`/`UIContext::ownsControl`/分层校验/B2 原子性/B3 焦点/B4~B6 补齐）。
- 已闭环：B1 统一入口与实例分层；B3 焦点子树；B4 文档/声明修正；B5 测试补充；B6 gap/maxGap 注记；B2 的 bool 返回、先校验后 detach、same+isAttached 幂等、attachTo bool、detachFrom parent 守卫。
- **剩余阻塞 B2-R1**：设计 §5.2.1 伪代码在 detach 旧槽后才 `attachTo`；attach 失败时仅清新槽，旧槽已丢失。需补回滚（恢复 old + attachTo）或证明/断言 attach 后不可能失败，并确保 detachFrom 在任何路径都把 `m_attached` 复位。
- **剩余阻塞 B1-R2**：`MenuPanel::setFloatProperty` 的 gap 分支仍 `item->setLeadingGap(value)` 后无条件 `recalculateSize + return 1`；非法 gap 会与 C ABI 返回 0 不一致。应改走 `item->setFloatProperty`/`trySetLeadingGap`，成功才 recalc；`MenuPanel::setPtrProperty` 也需返回 item 结果且失败不 recalc。
- 非阻塞建议：未挂面板 MenuItem 的属性路径 `getContext()==nullptr` 跳过实例校验（P2，明确受信路径或 SetPtr 特判）；`destroying` 期间跳过 focus 回调（P2）；`trySetLeadingGap` 新建 gap-only leading 时需 notify（否则 maxGap 变化不刷新，P2）；raw/shared_ptr 重载 nullptr 歧义（P3）。
- 结论：v2 总体通过，B2-R1/B1-R2 补齐后即可实施；设计器仍等待 Release 后接入。

#### 2026-11-26 引擎设计 v3 复核（设计器侧，有条件通过）

- 复核对象：v3（B2-R1 rollback/detach 状态复位、B1-R2 MenuPanel 返回值、B1-R1 SetPtr value 校验、B3-R1 destroying 跳过 focus、B6-R1 新建 leading 必 notify、B2-R2 借用重载改名）。
- 已闭环：B1-R2、B1-R1、B3-R1、B6-R1、B2-R2；B2-R1 的 rollback 已按意见补充。
- **剩余阻塞 B2-R1a**：`detachFrom` 仍以 `m_attached` 作为 `removeControl` 条件；`m_attached=false + parent==host` 的脏状态下不会摘除旧槽，随后替换会留下悬垂/残留子项。改为以 `m_control->getParent()==host` 为唯一判据，`m_attached` 只做缓存；`attachTo` 在 parent==host 时直接置 true。补 T23 构造该脏状态。
- 非阻塞：`SetPtr(item-leading-control)` 的 value 校验同时影响 TreeView，需补 TreeView 同实例/跨实例/已挂父回归；rollback 不恢复焦点（异常路径，注明即可）。
- 结论：v3 仅剩 B2-R1a，修正后即可复核通过并实施；设计器等待 Release 后接入。

#### 2026-11-26 引擎设计 v3.1 复核（设计器侧，通过）

- 复核对象：v3.1（B2-R1a detach parent 判据、attachTo parent==host 幂等、T23 dirty state、T24 TreeView 回归、T25 rollback 焦点注记）。
- 已闭环：B2-R1a 改为以 `m_control->getParent()==host` 为唯一摘除判据，`m_attached` 仅缓存；parent 为空/不匹配也复位；`attachTo` parent==host 直接置 true；T23 通过 `CR26001TestAccess` 构造 dirty state。
- 非阻塞实施注意：focus 清理应与 parent 判据解耦（§6.4 语义，补 parent=null/dirty 焦点测试）；T23b rollback 保持防御/代码审查；设计器接入确认 `detachedControls` 的 ownsControl 与 MenuBar `panel.SetPtr` 同实例路径；`item-leading-control` value 预校验覆盖 TreeView/MenuPanel/MenuItem 三处。
- 结论：**设计复核通过**；引擎可按 §10 实施（仍需用户明确实施指示），设计器等待 Release 后接入 ContextMenu 画布直显。

#### 2026-11-26 引擎 v3.1 实施/Release 与设计器接入

- 引擎交付：新增 `UICornerstone_MenuItemSetLeadingControl/MenuItemSetLeadingGap` + Binding `MenuItemSetLeadingControl/MenuItemSetLeadingGap`；`test_cr_menu_item_leading` 三后端 71/71，`test_contextmenu` 19/19、`test_menu_cabi` PASSED；Release DLL SHA256 `afdbd7f2…1942eb`；设计器子模块已同步该 Release（工作区未提交）。
- 设计器接入：
  - `SlotGhostKind::ContextItem`：`syncContextMenuItems` 对每个 `ContextMenuAddItemEx` 条目调用 `MenuItemSetLeadingControl(mi, &ghost)`，并应用 `leadingGap`；清空/重建前 `MenuItemSetLeadingControl(mi, nullptr)` 后销毁 ghost。
  - `refreshSlotGhosts` 对 `context-menu` 重建菜单，使槽 JSON 编辑/清空即时反映到画布。
  - MenuBar 条目 `leadingGap` 同步用 `MenuItemSetLeadingGap` 应用（此前未落地）。
- 验证：设计器 Debug 构建零警告；`ctx_slot_probe` 载入画布后 `slotCtx x2`（checkbox + label，gap=10），截图 `Temp/ctx_slot_canvas.png`；auto=2 450/0、auto=3 REPORT-OK、主布局/5 宿主 strict PASS；build DLL 与子模块 SHA 一致。
- 完整属性面板（2026-11-26）：槽对话框新增“新建/替换槽…”（类型下拉）与“属性面板…”将槽控件作为临时属性对象接入右侧 schema 全量动态行，commit 前回写宿主槽 JSON；新增“槽位参数”组（tree editorWidth/Gap/Align/RowHeight、menu/context leadingGap、list cell layout）；临时对象不入 m_items/树/导出，结束/关闭恢复宿主；槽对话框加入 overlay guard，槽属性编辑只在画布 inVp 内点击结束，属性面板点击不再误结束；开始编辑自动切到右侧“属性”页；隐藏槽对话框时抑制 close 回调，槽位参数组前移顶部；ListView 增加“行/列(0起)+新建单元格槽…”入口；目标标签以 0 起下标为准：`[行] #0`/`[单元格] #0/c0`/`[列] c0`（宿主行 id 不同则括号附带），新建行 id 统一 `r0`、`r1`…（旧 id 保留）。槽事件走右侧事件页（槽控件作为临时对象可直接选事件、绑定/解绑、编辑 handler 代码，导出 events.c/events.h/main.c 包含槽 handler）；JSON 入口保留给类型切换与未覆盖高级键。auto=2 461/0 含槽事件/事件面板/快捷按钮/拖动等自测。
- UX 修补（2026-11-26，用户六项反馈）：
  - 行/列/单元格编号统一 0 起：目标标签 `[行] #0`、`[单元格] #0/c0`、`[列] c0`；自动行 id `r0`、`r1`…，旧布局 id 原样保留（标签括号附带）。
  - 槽配置窗由 Dialog 改为 Popup（无内建确认/取消按钮），只保留自定义“关闭”；按钮设置 normal/hover/pressed/disabled 四态背景、边框、文字色。
  - 标题条可拖动：`DragSlotDialog` 由 App 主循环泵调用，位置限制在窗口客户区内。
  - 槽属性编辑时右侧“事件”页可用（`findModel/placedById` 已覆盖临时槽对象）；`collectEventBindings` 递归收集槽 events，`isHandlerNameUnique` 纳入槽 events。
  - 属性面板“重置默认值”上方新增“槽控件…”快捷按钮（`propSlots`），选中槽宿主时自动启用。
  - 验证：auto=2 461/0（新增快捷按钮、Popup 无内建按钮、拖动/可见性、事件面板刷新等）、auto=3 REPORT-OK、strict PASS；未 commit/push。
- 第二轮 UX 修补（2026-11-27，用户七项反馈）：
  - ListView 标签固定为 `[列] c0 · leadingControl`、`[行] r0 · leadingControl`、`[单元格] r0/c0 · cellControls`，不再显示旧宿主行 id。
  - “关闭”移到弹窗右下角；删除标题条，整个空白区域可拖动（仅排除下拉框/按钮/数字框）。
  - 槽配置窗标签/按钮/数字框统一 18 号，行高 36px，标签列/字段列/按钮行边界对齐（ComboBox 字号受 CR20261127001 限制）。
  - “背景色”“边框色”分组默认展开，按钮颜色 swatch 打开即可见；取色程序化回填增加 `m_propSync` 守卫，避免污染撤销栈。
  - 事件面板上下文变化（槽临时对象 ↔ 普通控件 ↔ 菜单项）时自动清空旧 handler 并生成建议名。
  - 验证：auto=2 468/0、auto=3 REPORT-OK、strict PASS；未 commit/push。
- 第三轮 UX 收口（2026-11-27，用户第二轮反馈）：
  - 属性分组恢复默认收起；展开“背景色/边框色”时才创建动态行并刷新取色器 swatch（自测：收起无颜色行，展开后 8 个 swatch 挂树可见）。
  - 行/列 NUD 宽度统一 200，与“新建类型”下拉同宽。
  - 合并“新建/替换槽…”与“新建单元格槽…”为单一按钮；新增“槽位类型”下拉（leadingControl/editorControl/cellControls），cellControls 用行/列定位，统一按钮按类型写入。
  - “编辑 JSON… / 修改属性… / 清空槽”移至与“关闭”同一行，关闭保持右下角；“属性面板…”改名“修改属性…”。
  - 验证：auto=2 476/0、auto=3 REPORT-OK、strict PASS；未 commit/push。
- CR 状态：设计器 open（实现/自动验证通过，待用户最终视觉验收）；引擎 closed（以引擎清单为准）。

#### 2026-12-01 用户视觉验收（关闭）

- 用户确认 CR20261126001 视觉验证通过；设计器侧关闭。
- 引擎项按引擎清单维护，本清单不代改。

### CR状态

#### 设计器：closed（2026-12-01 用户视觉验收通过）
#### 引擎：closed（2026-11-26 交付并验证：MenuItem leadingControl；设计器视觉验收由设计器项跟踪）

> 注：引擎侧已通知 CR20261126001 引擎项置 closed；本设计器镜像的「引擎」状态行按协作规则不代改，以引擎清单为准。

## CR20261126002 Tab/Status 槽 leadingInteractive 运行期 C ABI

### 现状

- CR20261121001 的声明式解析会给 Tab/Status 槽设 `leadingInteractive=true`，命中槽时抑制页签切换/段点击。
- 运行期 `TabSetTabLeadingControl` / `StatusBarSetItemIcon` 固定把新槽置 `leadingInteractive=false`；没有 C ABI 可改为 true。
- 设计器第三批画布直显用这两个 CABI 挂声明式 ghost，因此在画布中点击交互槽仍是 legacy 双行为（可能同时切换页签/触发段点击），与预览/导出运行时的声明式行为不一致。

### CR类型：requirement

### 修订记录

#### 2026-11-26 设计器画布直显配套

- 申请运行期标记 ABI（二选一）：
  1. `UICornerstone_TabSetTabLeadingInteractive(UIInstance, UIControlHandle tab, int index, int interactive)` + `UICornerstone_StatusBarSetItemLeadingInteractive(UIInstance, UIControlHandle bar, const char* id, int interactive)`；
  2. 或在 Tab/Status 上支持通用布尔属性 `leading-interactive`（目标槽由现有 `item-id`/索引定位）。
- 语义：`1` = 声明式抑制（Tab 命中不切页、Status 命中不触发段 onClick/菜单）；`0` = legacy（事件照常派发，宿主行为也触发）。替换/删除槽时按现有规则复位。
- 测试：设置/复位、Tab 槽点击不切页、Status 槽点击不触发段事件、CABI legacy 回归、预览/导出一致。
- 设计器侧：ABI 到位后画布 ghost 对声明式槽设 `interactive=1`；当前行为记录为“画布 ghost 为 legacy 交互”，不影响视觉验证。

#### 2026-12-01 视觉验收通过；因引擎 ABI 未交付重新打开

- 用户确认视觉验证通过。
- 复核发现引擎公开 ABI 尚无 `leadingInteractive` setter/属性：内部仅 `LayoutParser` 对声明式槽置 true，C ABI 仍只有 `TabSetTabLeadingControl`；设计器画布 ghost 仍是 legacy 交互，无法验证“Tab 槽点击不切页 / StatusBar 槽点击不触发段事件”。
- 设计器侧改回 **open（视觉验收通过，待引擎 leadingInteractive ABI）**；ABI 交付后设置 ghost `interactive=1` 并回归，再关闭。
- 引擎项按引擎清单维护，本清单不代改。

#### 2026-12-01 设计评审（v1，有条件通过）

- 评审文档：`Temp/CR20261126002_LeadingInteractive_ABI_Design_评审意见_2026-12-01.md`。
- 方案 A（Tab/Status 专用 setter + Binding）方向正确；仅已挂载槽可设置、CABI 默认 false、替换复位、无 schema 变更均合理。
- 阻塞 B1：设计示例 `v->getTabLeadingControl(index)` 不存在；`TabControl` 只有 `getTabs()`/`TabPage::leadingControl`，需改用 `getTabs()[index].leadingControl` 或新增只读访问器。
- 阻塞 B2：`tabControlOf`/`statusBarOf` 仍走 `validateControl`，Debug 对错误实例/失效句柄 `assert(false)`；T6“错误实例返回 0”会先断言。建议新 ABI 入口改用无断言 `ownsControl`，或调整 T6 口径。
- 非阻塞：先挂槽再设 interactive；Tab 换序后按新索引重设；Status 空/重复 id；无 getter 用行为断言；Binding 缺函数降级。
- 设计器状态：**open（待引擎 ABI；设计评审有条件通过）**。

#### 2026-12-01 设计复核（v2，有条件通过）

- 复核文档：`Temp/CR20261126002_LeadingInteractive_ABI_Design_复核意见_v2_2026-12-01.md`。
- B1 闭合：改用 `getTabs()[index].leadingControl`，不新增访问器。
- B2 闭合：`tabControlOfNoAssert`/`statusBarOfNoAssert` 用无断言 `ownsControl` + `dynamic_cast`；T6 错误实例不触发 Debug 断言。
- 新增 B3（测试口径）：T6“重复 id 返回 0”与现有 `StatusBar::getStatusItem` 首匹配语义冲突（重复 id 时 setter 会返回 1）。建议保持首匹配并改 T6/文档，或显式拒绝重复 id；推荐首匹配。
- 非阻塞：先挂槽再设；Tab 换序后按新索引重设；T6 补 id 不存在/槽未挂载/空句柄；无 getter 用行为断言；Binding 缺函数降级测试。
- 设计器状态：**open（待引擎 ABI；v2 设计复核有条件通过）**。

#### 2026-12-01 设计复核（v3，通过）

- 复核文档：`Temp/CR20261126002_LeadingInteractive_ABI_Design_复核意见_v3_2026-12-01.md`。
- B3 闭合：Status 保持 `getStatusItem(id)` 首匹配语义；重复 id 返回 1、仅第一个匹配项设置；T6b 覆盖，文档建议唯一 id。
- B1/B2 保持：`getTabs()[index].leadingControl`；无断言 `ownsControl` 入口；属性 API 契约不变。
- 非阻塞：T9 Binding 缺函数降级以代码审查确认；T6b 可补第二项未设置断言；测试编号排序。
- 设计器状态：**open（2026-12-01 v3 复核通过，待引擎 ABI 交付）**。

#### 2026-12-01 实施联调（设计器）

- 子模块已同步引擎交付：`UICornerstone.dll` SHA `da122b66…`，`UICornerstoneAPI.h` 含两个新 ABI；Debug 构建零错误/零警告。
- 画布 ghost 挂载后调用 `TabSetTabLeadingInteractive(host, index, true)` / `StatusBarSetItemLeadingInteractive(host, itemId, true)`；替换/删除槽走原有复位规则，重新挂载后重新设置。
- `auto=2` **548/0**、`auto=3` REPORT-OK；槽 ghost 刷新日志无 `leading-interactive set failed`。
- 引擎验证：`test_cr_leading_interactive` 22/22、全量 87 OK / 0 FAILED、Schema strict PASS。
- 设计器状态：**closed（2026-12-01 ABI 接入/回归通过，548/0）**。

### CR状态

#### 设计器：closed（2026-12-01 ABI 接入/回归通过，548/0）
#### 引擎：closed（2026-12-01 实施并验证：Tab/Status leadingInteractive ABI；测试 22/22）

## CR20261127001 ComboBox 通用 font-size 通过 C ABI 设置无效

### 现状

- 设计器槽配置窗要求所有控件统一 18 号字；对 `CreateComboBox` 创建的三个下拉框执行 `SetInt("font-size", 18)` 后 `GetInt("font-size")` 仍返回 0，闭合文本保持默认 16。
- 根因（引擎源码）：`ComboBox::setIntProperty/getIntProperty` 只处理 `max-visible-items`/`selected-index`，其余直接转 `ControlImpl`，未链到父类 `EditBox`；`EditBox::setIntProperty` 才处理 `kFontSize`。`setFloatProperty` 同样绕过 `EditBox`。
- 设计器无法通过 C ABI/主题规则绕过（主题 direct rule 也走 `setIntProperty`）。

### CR类型：bug

### 修订记录

#### 2026-11-27 设计器反馈

- 建议：`ComboBox::setIntProperty/getIntProperty` 未命中自有键时链到 `EditBox`（或直接处理 `kFontSize`）；`setFloatProperty` 同理补链，确保 `font-size` 与 JSON `font-size`、LayoutParser `combo->setFontSize` 行为一致。
- 接口：沿用通用 `UICornerstone_SetInt(inst, combo, "font-size", 18)`，不新增专用 ABI。
- 测试：创建 ComboBox → `SetInt("font-size",18)` → `GetInt` 返回 18；闭合文本与下拉项均按 18 渲染；三后端回归。
- 设计器临时处理：其余槽配置控件统一 18；三个 ComboBox 已调用设置但引擎当前忽略，待修复后自动生效。

#### 2026-11-27 设计器评审

- 评审对象：引擎 `design/CR20261127001_ComboBox_FontSize_Property_Design.md`（v1）。
- 结论：**通过（附实施建议）**；方案 B 正确。
- 实施建议：① Float 通道除 `isfinite` 外增加 int 范围守卫，防 `lround` 溢出；② 明确 bool/string 通道是否同批回退 `EditBox`（当前仍直落 `ControlImpl`，与“回退父类”根因不一致）；③ 增加交叉读回、字体 pending、主题 direct rule 回归。
- 详见 `Temp/CR20261127001_CR20261127002_设计评审意见_2026-11-27.md`。
- 设计器项保持 open，等待引擎实施。

#### 2026-11-27 设计器复核（v2）

- v2 已纳入 Float INT 范围守卫、bool/string 通道同批回退、交叉读回/字体 pending/主题测试；设计器评审通过，同意实施。
- 实施后设计器把三个 ComboBox 纳入 18 号字体断言。

#### 2026-11-27 引擎交付 / 设计器接入

- 引擎实施：`EditBox` 新增 `font-size` Float 别名（INT 范围守卫 + lround）；ComboBox int/float/bool/string 未命中回退 `EditBox`；`test_cr_combobox_fontsize` 三后端 20/20；全量 SDL3 回归通过；Release DLL SHA256 `bbcaf2ce0b683f0dfa7747d69feef6f1ddfe046464ddabfe9e4c9e0ac7c9ebd4`；`subModules/UICornerstone` 已同步。
- 设计器接入：`auto=2` 字体断言已纳入 `slotTargetCombo/slotKindCombo/slotTypeCombo`，三个下拉框 `GetInt("font-size")==18` 通过；`auto=2` 480/0、`auto=3 REPORT-OK`、strict PASS。
- 设计器项：`closed`（自动验证通过；如需视觉复核可回退 open）。

### CR状态

#### 设计器：closed（已接入；三个 ComboBox 18 号断言通过）
#### 引擎：closed（2026-11-27 交付并验证：ComboBox font-size 回退 EditBox；测试 20/20）
> 注：引擎侧已通知 CR20261127001 closed（Release `bbcaf2ce…`）；镜像引擎状态行按协作规则不代改，以引擎清单为准。

## CR20261127002 Popup/Dialog 空白区鼠标事件未吸收（穿透到宿主轮询/下层）

### 现状

- `Popup::handleEvent` 对 MouseDown/MouseUp/Move 走 `Panel::handleEvent -> ControlImpl::handleEvent`；仅子控件消费时返回 true，弹窗空白区返回 false。Popup 自身没有“命中即吸收”的逻辑。
- 同一父节点内的兄弟控件有 `dispatchToChild` 遮挡判断，通常能挡住下层引擎控件；但以下路径仍会看到事件：
  - 宿主/设计器用原始鼠标轮询（SDL）驱动拖窗、画布平移/框选，绕过引擎 consumed 标志；
  - 独立子视口/其他事件队列（`TopControl::eventLoopEntry` 回退 owner）与弹窗不在同一兄弟链时；
  - ComboBox 等内部浮层的滚动条/列表操作，宿主仍轮询到同一次按下。
- 设计器实测：槽配置 Popup 空白区可拖动；拖动“新建类型”ComboBox 下拉滚动条时，槽配置窗跟着移动。设计器已临时按 ComboBox 下拉滚动条区域排除拖动，但属于宿主侧启发式。

### CR类型：bug

### 修订记录

#### 2026-11-27 设计器反馈

- 建议：`Popup::handleEvent` 在子控件未消费后，对位置命中弹窗 rect 的 `MouseDown/MouseUp/MouseMove/MouseWheel` 返回 true（吸收），避免下层控件/owner 回退继续处理；`ConfirmPopup/Dialog` 继承即可。
- 外部点击关闭语义不变：`beforeEventHandlingWatcher` 先处理 outside-click；弹窗外部事件仍不吸收，可继续派发/关闭其他浮层。
- 如需透明浮层穿透，增加显式属性（如 `mouse-through` / `modal=false`），默认 false（吸收）。
- 可选：提供 `isPointInVisiblePopup(x,y)` / `getTopPopupAt` 查询，供宿主原始轮询判断；或在文档中给出“宿主自行按可见 Popup rect 屏蔽轮询”的约定。
- 测试：弹窗空白区 MouseDown/Up/Move/Wheel 不触发下层 Button/Canvas；子控件点击正常；outside-click 关闭仍生效且不吞外部点击；ComboBox 下拉滚动条拖动不影响宿主窗口；三后端回归。
- 设计器临时处理：槽配置窗拖动排除 ComboBox 下拉滚动条区域；App 自有 Dialog 打开时通过 `SetExternalOverlay` 阻断画布轮询。

#### 2026-11-27 设计器评审

- 评审对象：引擎 `design/CR20261127002_Popup_Blank_Area_Event_Absorb_Design.md`（v1）。
- 结论：**方向通过，需修订后实施**。
- 阻塞项：① MouseWheel 分支直接 `ControlImpl::dispatchToChild` 会绕过 `Panel` 及 Popup 自身 `mouse-wheel` 回调，应统一先 `Panel::handleEvent` 再空白吸收；② `IsPointInVisiblePopup` 仅查 `instance->bench`，未覆盖画布子视口实例，需递归查询或明确逐实例调用；③ 未纳入 FingerDown/Up/Motion；④ 查询包含 MenuPanel 但吸收不包含，建议命名 `IsPointInVisibleOverlay` 并统一文档/缺口。
- 建议补：捕获内拖出浮层语义、底层 hover 清理、透明浮层/`mouse-through` 审计，以及 Popup wheel 回调、跨边界拖动、子视口查询测试。
- 详见 `Temp/CR20261127001_CR20261127002_设计评审意见_2026-11-27.md`。
- 设计器项保持 open；引擎修订后再实施。

#### 2026-11-27 设计器复核（v2）

- 结论：**v2 设计复核通过，同意引擎按 v2 实施。**
- 已核销：Wheel 统一走 Panel（保留 Popup 自身回调）；查询递归子视口；FingerDown/Up/Motion 纳入；查询仅 Popup 族、MenuPanel 明确为已知缺口。
- 实施注意（不阻塞开工）：① Finger 外部点击关闭需补充或明确不支持；② T17 底层 hover 需落成明确通过/失败标准；③ 子视口查询需加可见性/裁剪守卫；④ 确认 `m_absorbGesture` 在失焦/外部 Down/隐藏时复位。
- 设计器接入：引擎 Release 后，SDL 原始轮询前调用 `IsPointInVisiblePopup`（主实例+画布子视口），命中则跳过画布平移/框选；槽窗自身的 ComboBox 滚动条区域保留窄几何排除（布尔查询包含槽窗自身，无法区分内部下拉）；保留 App Dialog 的 `SetExternalOverlay`。
- 详见评审意见文档“CR20261127002 v2 复核”节。

#### 2026-11-27 引擎交付 / 设计器接入

- 引擎实施：Popup 空白区吸收 Mouse/Finger；Wheel 统一走 Panel；`m_absorbGesture` 跨边界捕获并在 close/setVisible(false)/FocusLost/外部 Down 复位；`beforeEventHandlingWatcher` 支持 Finger 外部关闭；新增递归子视口的 `UICornerstone_IsPointInVisiblePopup`（仅 Popup 族，MenuPanel 排除）；`test_cr_popup_absorb` 三后端 22/22；全量 SDL3 回归通过；Release DLL SHA256 `bbcaf2ce0b683f0dfa7747d69feef6f1ddfe046464ddabfe9e4c9e0ac7c9ebd4`；`subModules/UICornerstone` 已同步。
- 设计器接入：`CanvasPane::pointInAnyVisiblePopup` 同时查询主实例与画布子视口；`tickInput` 的画布平移与选择/拖动在命中可见 Popup 时跳过。槽配置窗自身的 ComboBox 滚动条区域仍保留窄几何排除（布尔查询包含槽窗自身，无法区分内部下拉）；App 自有 Dialog 继续 `SetExternalOverlay`。`auto=2` 480/0（含 Popup 查询命中/外部 miss 断言）、`auto=3 REPORT-OK`、strict PASS。
- 设计器项：`closed`（自动验证通过；如需视觉复核可回退 open）。

### CR状态

#### 设计器：closed（已接入可见 Popup 查询与画布轮询守卫）
#### 引擎：closed（2026-11-27 交付并验证：Popup 空白区吸收 + IsPointInVisiblePopup；测试 22/22）
> 注：引擎侧已通知 CR20261127002 closed（Release `bbcaf2ce…`）；镜像引擎状态行按协作规则不代改，以引擎清单为准。

## CR20261127003 Button 空 caption 不创建内嵌 caption-label

### 现状

- 引擎 `Button::createCaption` 仅在 `m_captionText.length() > 0` 时创建内嵌 `Label`；空 caption Button 的 `m_caption` 为 null。
- 结果：`GetPtr("caption-label")` 返回 null；设计器属性面板“内嵌文本”组只能显示“文本为空：内嵌 Label 尚未创建 / 字体请用上方字体及阴影组”，无法配置内嵌 Label 的 alignment/line-height 等。
- 设计器实测：`Temp/slot_canvas_probe.csd` 的 ListView 第二行 cellControl Button（caption 为空）复现；同文件第一行 `cellCtl`（caption“编辑”）正常。
- `LayoutParser` 可在 `caption-label` JSON 路径通过 `setCaptionLabel` 建立 Label，但 C ABI/设计器运行期空 caption Button 无法创建。

### CR类型：bug（运行期空 caption Button 缺少内嵌 Label）

### 修订记录

#### 2026-11-27 设计器反馈

- 建议：Button 始终创建 caption Label（允许空文本），或提供 `GetPtr("caption-label")` 懒创建/`SetCaptionLabel` 等 C ABI；确保 `setCaption("")` 不清除已有 Label，序列化/重建/主题/命中/布局回归。
- 测试：空 caption Button → `GetPtr("caption-label")` 有效；设置 alignment/font-size 后读回；再设 caption 文本显示正确；JSON caption-label + 空 caption 往返；三后端。
- 设计器临时处理：空 caption 时内嵌组显示明确提示，字体暂用宿主“字体及阴影”组。

#### 2026-11-27 引擎设计输出

- 设计文档：`design/CR20261127003_Button_Empty_Caption_Label_Design.md`（v1，待评审）。
- 推荐方案 B：`GetPtr("caption-label")` 懒创建 + 已有 Label 复用；`setCaption("")` 只清文本不销毁；统一 `captionRect()`；parser 补顶层 caption/font/font-size/colors 回退与转发；T1~T15。
- 状态：设计待评审，未实施。

#### 2026-11-27 设计器评审

- 结论：**设计通过，同意引擎按方案 B 实施**。
- 认可：懒创建/句柄复用、空串保留 Label、实时 caption 读回、content-padding 统一、JSON 回退/inner wins、parser 宿主 font/font-size/colors 同批转发。
- 实施注意：① `GetPtr` 首次有创建副作用，需文档明确并审计内部遍历；② 设计器槽 ghost `applySlotGhostProps` 需补 `caption-label` 嵌套字段回放及 T20 槽往返自测（不阻塞引擎实施）；③ content-padding 变更需截图/T8 回归；④ 空文本 `getCaptionRect` 零矩形；⑤ 顶层 `alignment` 缺口不纳入本 CR，另立 CR。
- 详见 `Temp/CR20261127003_设计评审意见_2026-11-27.md`。
- 设计器项保持 open，等待引擎实施。

#### 2026-11-27 引擎交付 / 设计器接入

- 引擎实施：GetPtr caption-label 懒创建、setCaption 复用/空串保留、captionRect、getCaptionRect 零矩形、parser caption/font/font-size/colors 回退与转发；`test_cr_button_empty_caption` 三后端 86/86；SDL3 全量回归无 FAILED；strict PASS；Release DLL SHA256 `d43cd357627245600935d0a3e44015655ba57876654e014bd48b368d9de5f55d`；`subModules/UICornerstone` 已同步。
- 设计器接入：新增 `applyCaptionLabelProps`，普通控件（既有路径）与槽 ghost（`applySlotGhostProps`）统一回放 `caption-label` 嵌套字段（caption/font/alignment/line-height/shadow/colors），空 caption 由 GetPtr 懒创建 Label；移除“文本为空：内嵌 Label 尚未创建”的临时降级提示；自测覆盖空 caption 槽 Button 的嵌套配置回放、宿主 JSON 同步、强制 ghost 重建后字号保持（T20 设计器侧）。
- 验证：`auto=2` 497/0、`auto=3 REPORT-OK`、strict PASS；未 commit/push。
- 设计器项：`closed`（自动验证通过；如需视觉复核可回退 open）。

### CR状态

#### 设计器：closed（空 caption 内嵌组 + 槽 ghost 回放已接入）
#### 引擎：closed（2026-11-27 交付并验证：Button 空 caption 懒创建；测试 86/86）
> 注：引擎侧已通知 CR20261127003 closed（Release `d43cd357…f55d`）；镜像引擎状态行按协作规则不代改，以引擎清单为准。

## CR20261127004 通用截断文本悬停提示（TreeView/ListView/ComboBox 等）

### 现状

- 引擎已有 `truncateText`（Utility.h）用于宽度不足时尾部省略，但截断后没有统一的“悬停显示完整内容”机制。
- 设计器属性树使用 TreeView；标签列虽已扩容/缩短说明，仍可能裁切。ListView 单元格/列头、ComboBox 闭合文本/下拉项、TreeView 节点、Tab/Status/Menu/Button/Label 等也存在同类问题。
- 设计器侧做浮层/状态栏提示需要自行命中行/单元格并维护坐标/生命周期，且 ListView/ComboBox 的截断发生在引擎绘制内部，宿主无法可靠还原“哪一项被截断”。
- 结论：应在引擎层提供统一文本悬停提示，而不是各宿主分别实现。

### CR类型：requirement

### 修订记录

#### 2026-11-27 设计器反馈

- 需求：控件文本因宽度不足被截断（绘制时产生省略号/裁剪）时，鼠标悬停显示完整文本；未截断不显示。
- 覆盖范围建议：
  - TreeView 节点标签；
  - ListView 单元格文本 + 列头文本；
  - ComboBox 闭合态文本 + 下拉列表项；
  - TabControl 页签标题；
  - StatusBar 段文本；
  - MenuBar/MenuItem 菜单项文本；
  - Button/CheckBox 内嵌 caption、Label 截断文本。
  - TextArea/EditBox 连续文本滚动/光标输入不纳入“截断提示”（另有滚动语义）。
- 交互/视觉建议：
  - 单一实例级浮层，延迟约 400~600ms 后显示，移出/滚动/点击/窗口失焦立即隐藏；
  - 浮层不参与命中/焦点，不阻断鼠标事件；
  - 最大宽度、自动换行、窗口边缘自动翻转/钳制；
  - 跟随主题背景/边框/文字色/字号/缩放；
  - 同一时刻只显示一个提示；嵌套 Popup/Menu/子视口各自正确归属。
- 配置建议（二选一，由引擎设计确定）：
  1. 默认自动：所有截断文本自动提示，无新增 API；
  2. 通用属性 `hover-tooltip`（默认 true）+ 可选 `tooltip-delay`，schema/PropertyNames/Binding 同步。
  - 若采用默认自动，也建议提供总开关，便于宿主统一关闭。
- 不接受“仅设计器在属性树外层自绘”作为最终方案：ListView/ComboBox 等内部截断项无法可靠获取；可作为引擎交付前的临时替代。
- 测试：ListView 单元格/列头、ComboBox 闭合/下拉项、TreeView 节点、Tab/Status/Menu/Button/Label 截断；未截断不弹；延迟/隐藏/滚动/缩放/DPI/多实例；浮层不拦截点击；三后端回归。
- 设计器侧：引擎交付后移除当前自适应宽度/拆行提示的过度补丁，属性树使用统一悬停提示。

### 方案边界（设计器补充）

本 CR **只覆盖“悬停完整名称”**，不包含换行和可调整列宽：

- **换行**：会改变 TreeView 行高、编辑器垂直对齐、滚动/命中，且 ListView 单元格/ComboBox 下拉项是否允许变高需单独定义；建议另立 TreeView `label-wrap` CR，先只让属性树 opt-in，避免影响全部控件。
- **可调整宽度**：ListView 列宽已有交互；TreeView 标签列没有拖拽分界，需要单独设计 splitter/拖动命中；可先作为设计器属性面板功能实现，不必和引擎悬停提示绑定。设计器已具备 `PropertyNames::kLabelWidth`，只需在属性面板加拖动分界。
- 当前顺序建议：先交付统一悬停（跨控件），再评估 TreeView 属性标签换行；可调宽度作为可选的属性面板交互。

#### 2026-11-27 设计器评审（v1）

- 评审意见：`Temp/CR20261127004_CR20261127005_设计评审意见_2026-11-27.md`。
- 结论：v1 方案通过；默认开启 + 实例总开关可接受；绘制期候选 + 非树 overlay 可接受。
- 需 v2 明确：occluder 收敛为浮层/顶层遮挡（避免半透明/圆角误压制）；`enable-expand=true` 不要仅按测量宽登记（会误报可见文本）；按住拖动期间抑制提示；wrap 完整换行时不提示。
- 覆盖优先级：TreeView 必须；ListView/ComboBox/Button/Label 次之；Tab/Status/Menu 可后补。

#### 2026-11-28 设计器接入

- 引擎 Release DLL `d5835b285f1f12bda16acd64c84380887b5f3c3317d554fd43171bbcb7ee63e1`，subModules/release/build 三方 SHA256 一致。
- Tooltip 默认开启，设计器未额外调用 `SetTooltipEnabled`；属性树长标签换行截断后可直接悬停看全，画布/槽配置窗沿用引擎浮层遮挡与点击隐藏。
- 验证：`auto=2` 505/0、`auto=3` REPORT-OK、`validate_layout --strict` PASS。

### CR状态

#### 设计器：closed（2026-11-28 引擎交付并接入；Tooltip 默认开启可用）
#### 引擎：closed（2026-11-27 交付并验证：截断文本 Tooltip；测试 19/19）

## CR20261127005 TreeView 节点标签可选换行（label-wrap）

### 现状

- TreeView 节点标签为单行绘制，超出标签列宽时被裁剪；属性树中的长字段（如 `background.normal（表达式）`、结构化输入格式说明）无法完整显示。
- CR20261127004 只提供悬停完整名称，静止状态下仍不可读；设计器侧靠人工拆成多条短标签，无法适配窗口宽度变化，也会破坏“标签-编辑器”一一配对。
- 换行会影响行高、编辑器垂直对齐、滚动与命中，属于 TreeView 布局语义变更，需要引擎统一实现。

### CR类型：requirement

### 修订记录

#### 2026-11-27 设计器反馈

- 需求：TreeView 增加可选属性 `label-wrap`（默认 false）；开启后节点标签按标签列可用宽度自动换行。
- 行高：按实际行数 × 行高计算，节点行高可变；展开箭头、leading 槽、层级缩进按首行对齐。
- 编辑器：行内编辑器垂直居中于整行高度，命中区域覆盖整行。
- 与现有能力的关系：
  - 换行可用宽度 = `label-width` − 层级缩进 − leading 槽；
  - 开启 wrap 时建议禁用横向滚动，或明确横向滚动优先级；
  - 折叠/展开、滚动、选中、hover、键盘导航不受影响。
- 范围：先只对 TreeView 生效；ListView 单元格/ComboBox 下拉项是否支持变高另行评估，不在本 CR。
- 性能：仅对可见行做换行测量；按“标签文本 + 可用宽度”缓存，列宽/缩放变化时失效。
- 测试：中英文混排、超长单词、无空格 CJK、窗口缩放、列宽变化、展开折叠、滚动、编辑器对齐、行命中、DPI/缩放、三后端回归。
- 设计器侧：属性树开启 `label-wrap` 后，移除当前“格式说明拆成多条短标签”的临时写法，恢复单条完整说明；悬停提示（CR20261127004）保留作为超长兜底。

#### 2026-11-27 设计器评审（v1）

- 评审意见：`Temp/CR20261127004_CR20261127005_设计评审意见_2026-11-27.md`。
- 结论：v1 方案通过；可用宽采用 `columnRight - labelX`（保留现有全局列语义）；默认 `false`；横向滚动不强制禁用。
- 需 v2 明确：建议 v1 增加可选 `label-wrap-max-lines`（默认 0；设计器设 3，超限省略号 + CR004 兜底）；补“连续修改 label-width”性能基准（500 行 × 100 次）；`lineGap/VPad` 建议 3；缓存失效补 content-padding/主题字号/DPI。

#### 2026-11-28 设计器接入

- 属性树启用 `label-wrap=true`、`label-wrap-max-lines=3`；超 3 行末行省略，完整文本由 CR20261127004 Tooltip 兜底。
- 移除结构化输入的“拆行提示”临时写法，恢复单条完整格式说明（columns/rows/items/menus/tabs/points）。
- 自动标签列宽上限从 300 收窄到 240，给编辑列保留可用宽度；长标签靠换行而不是继续挤占编辑列。
- 引擎 Release 包 `binding/PropertyNames.h` 缺少 `kLabelWrap`/`kLabelWrapMaxLines`，设计器暂用字符串字面量，另见 CR20261128001。
- 验证：`auto=2` 505/0、`auto=3` REPORT-OK、`validate_layout --strict` PASS。

### CR状态

#### 设计器：closed（2026-11-28 已启用 wrap + max-lines=3，拆行临时写法已移除）
#### 引擎：closed（2026-11-27 交付并验证：TreeView label-wrap；测试 21/21）

## CR20261127006 Splitter 手柄模式拖动加速（累计位移重复累加）

### 现状

- 设计器属性面板标签列分界复用 `Splitter` 的“手柄模式”（无 linked 面板，拖动自身并上报 ratio）。
- 实际拖动时分割条明显比鼠标快（约 2 倍且随事件数增加）。
- 原因（`src/Splitter.cpp updateDrag` 手柄模式分支）：
  - `delta = mapViewportToCanvas(mousePos) - mapViewportToCanvas(m_dragStartMousePos)` 是**从按下点起的累计位移**；
  - 但每收到一次 `MouseMove` 都执行 `m_rect.left += delta`（`+=` 累计量），位移被重复叠加，呈二次加速。
  - linked/引擎模式使用 `m_dragStartLocalPos + delta`，语义正确；仅手柄模式分支不一致。
- 设计器临时规避：不使用 moved 的 ratio 直接改列宽，改为 App 每帧轮询鼠标位置、按 `起点 + (当前鼠标 − 起点鼠标)` 换算（1:1）。规避代码在 `CanvasPane::DragPropSplitter`。

### CR类型：bug

### 修订记录

#### 2026-11-27 设计器反馈

- 建议修复（任选其一，倾向 1）：
  1. 手柄模式与 linked 模式一致：记录 `m_dragStartLocalPos`，用 `m_rect.left = clamp(m_dragStartLocalPos + delta, ...)`；
  2. 或记录上一次鼠标位置，改用每次 MouseMove 的增量 `lastPos`。
- 同步检查 `updateEngineDrag` 是否也存在同类累计量重复累加（当前看是 `m_dragStartSegW + deltaLogic`，应为正确）。
- 测试建议：手柄模式按住拖动 N 次 MouseMove，分割条 1:1 跟随鼠标；快速/慢速拖动、缩放/DPI、触顶钳制、双击复位；linked 模式回归不加速。
- 设计器侧：引擎修复并交付后，删除 `DragPropSplitter` 补偿逻辑，恢复直接用 `moved` ratio。

#### 2026-11-27 设计器实测

- 采用 App 每帧鼠标位移换算后，拖动已 1:1 跟手；用户实测确认手感可接受，设计器保留当前规避实现。
- 该规避仅影响属性面板标签列分界，不修改引擎；引擎按本 CR 分析/修复后，设计器再做移除与回归。
- 设计器状态继续保持 open，等待引擎结论。

#### 2026-11-27 设计器评审（v1）

- 评审意见：`Temp/CR20261127006_设计评审意见_2026-11-27.md`。
- 结论：v1 设计通过，同意方案 A（手柄模式 `m_dragStartLocalPos + delta`）；无需方案 B 回退。
- 建议补充：T13 拖拽中应用侧 `SetRect` 后继续拖动仍 1:1；T14 按下未移动抬起位置不变；T15 快速/慢速/事件合并结果一致。
- 文档：`Splitter_Design.md` §8.9 明确公式与“拖拽中不要移动 Splitter 自身”契约。
- 设计器后续：引擎交付后删除 `DragPropSplitter` 补偿，改为直接消费 `moved` ratio；双击/键盘的非拖动 `moved` 由设计器侧忽略。

#### 2026-11-28 设计器接入

- 删除 `CanvasPane::DragPropSplitter` 与 App 每帧鼠标轮询补偿。
- 分界 `moved` 直接读取 Splitter rect 计算列宽；双击/方向键只改 ratio、不移动 rect，设计器检测 rect 未变化后忽略，避免分界被意外改宽。
- 验证：`auto=2` 505/0（含非拖动 moved 忽略、rect +40 → 列宽 +40 断言）、`auto=3` REPORT-OK、strict PASS。

### CR状态

#### 设计器：closed（2026-11-28 已删除补偿，改为直接消费 moved rect）
#### 引擎：closed（2026-11-27 交付并验证：Splitter 手柄固定起点；测试 12/12）

## CR20261128001 release/binding PropertyNames.h 未同步 label-wrap 常量

### 现状

- 引擎 `include/PropertyNames.h` 与 `tools/PropertyNames.h` 已包含 `kLabelWrap` / `kLabelWrapMaxLines`（670 键）。
- 但 `release/binding/include/PropertyNames.h` 仍为 2026-11-25 版本（667 键），缺少上述两个常量；`release/binding/include/UICornerstone.h` / `UICornerstoneAPI.h` 已更新。
- `subModules/UICornerstone/binding/include/PropertyNames.h` 同步后同样缺失。设计器 CMake 使用该副本，编译期拿不到常量；本次接入暂用字符串字面量 `"label-wrap"` / `"label-wrap-max-lines"`。
- 影响：其它宿主使用 Binding 常量访问新属性时编译失败；`PropertyNames` 与引擎实际支持属性不一致。

### CR类型：bug

### 修订记录

#### 2026-11-28 设计器反馈

- 建议 Release 打包流程把生成的 `PropertyNames.h` 同步到 `release/binding/include/`，并随 `release/` 同步到设计器 `subModules/UICornerstone/binding/include/`。
- 建议打包检查：对比 `tools/PropertyNames.h` 与 `binding/PropertyNames.h` 的键集/键数，缺失即失败；本次可作为首个回归用例。
- 设计器在引擎补包后把字面量替换为 `PropertyNames::kLabelWrap` / `kLabelWrapMaxLines`，并重跑编译与自测。
- 当前不影响功能（引擎按字符串识别属性），仅影响 Binding 常量完整性与其它宿主接入。

#### 2026-11-28 设计器评审（v1）

- 评审意见：`Temp/CR20261128001_CR20261128002_设计评审意见_2026-11-28.md`。
- 结论：方案 B 通过；接受实际缺 4 个常量（新增 `kThemeCatTooltip`、`kTooltipThemeClass`）。
- 建议：检查脚本默认覆盖引擎仓库 `include`/`tools`/`release`，`subModules` 用可选参数；编译探针必须使用 `release/binding/include`；发布清单在子模块同步后再跑一次。
- 设计器待交付后替换字面量并重编译。

#### 2026-11-29 设计器接入

- 引擎 Release DLL `2a663a40f1464af12b3e2cfab7734d450d4872e27c3b64dbc19ea9ff7fb576f7`，release/subModules/build 三方 SHA256 一致。
- `release/binding/include/PropertyNames.h` 与 `tools/` 已补齐 4 个常量（774 个 `PROP_CONSTEXPR`，validator 键集 672）；设计器已把 `"label-wrap"` / `"label-wrap-max-lines"` 字面量替换为 `PropertyNames::kLabelWrap` / `kLabelWrapMaxLines`。
- 发布头文件检查脚本默认/子模块均 PASS（引擎侧执行）。
- 验证：`auto=2` 505/0、`auto=3` REPORT-OK、`validate_layout --strict` PASS。

### CR状态

#### 设计器：closed（2026-11-29 常量替换完成并重编译通过）
#### 引擎：closed（2026-11-28 交付并验证：release 头文件同步 + 检查脚本）

## CR20261128002 TreeView label-wrap 上下留白/行间距可调

### 现状

- `label-wrap` 行高公式（`src/TreeView.cpp rebuildRowMetrics`）：
  `h = max(baseH, n*lineHeight + (n-1)*3 + 2*3)`。
- 其中上下留白 `ConstDef::TREEVIEW_LABEL_VPAD = 3`、行间距 `ConstDef::TREEVIEW_LABEL_LINE_GAP = 3` 都是**编译期常量**，没有 schema/PropertyNames/API 可调。
- 字体 `getFontHeight` 本身已含 leading；再叠加 VPAD 后，属性树 2~3 行标签的上下留白偏大。
- 设计器只能改 `label-wrap-max-lines`（内容行数），无法只收紧上下 margin；减小字号会影响可读性，不可取。

### CR类型：requirement

### 修订记录

#### 2026-11-28 设计器反馈

- 需求：TreeView 增加两个可选 float 属性：
  - `label-wrap-pad-y`（默认 3，>=0）：仅控制换行文本块上下留白；
  - `label-wrap-line-gap`（默认 3，>=0）：仅控制换行行间距。
- 若引擎希望控制范围，至少把 `TREEVIEW_LABEL_VPAD` 从 3 降到 1（wrap 是 opt-in 新能力，影响面小）；设计器接受“仅改常量”的快速方案。
- 语义要求：
  - 只影响 `label-wrap=true` 的文本块行高；
  - 不影响单行行高、编辑器整行居中、命中/滚动/`GetNodeRect`；
  - 与 `label-wrap-max-lines`、Tooltip 兜底协同不变。
- 建议默认：`pad-y=1`、`line-gap=2`，设计器属性树会显式设置这两值。
- 测试：1/2/3 行标签的上下留白与行距；单行回归；编辑器居中；max-lines 省略；缩放/DPI；三后端。
- 设计器侧：引擎交付后设置 `label-wrap-pad-y=1`、`label-wrap-line-gap=2`，重跑界面观感与 `auto=2` / `auto=3` / strict。

#### 2026-11-28 设计器评审（v1）

- 评审意见：`Temp/CR20261128001_CR20261128002_设计评审意见_2026-11-28.md`。
- 结论：方案 B 通过；属性命名、默认 3/3、0..256、缓存/绘制/编辑器协同基本认可。
- **采纳前提**：`n=1` 时不叠加 `2*pad-y`，否则开启 wrap 后所有单行也变高（`26 → 31`）；公式改为 `padTerm = (n>1) ? 2*padY : 0`。
- 建议：范围收敛到 0..64/0..128；默认值引用 `ConstDef` 常量；明确 `nodeLabelRect` 与 Tooltip 候选是否含 pad，避免两处不一致；补单行/多行/NaN 测试。

#### 2026-11-29 设计器接入

- 引擎已按采纳前提实现：单行（n=1）不叠加 `2*pad-y`；多行才应用；`nodeLabelRect` 含 pad，Tooltip 候选仅文本块；范围 0..128，NaN/Inf 拒绝。
- 属性树设置 `label-wrap-pad-y=1`、`label-wrap-line-gap=2`；单行行高回到 26px，2/3 行标签明显收紧且内容完整。
- 观感复调：结构化多行编辑框高度 `kPropItemsH` 120→84（约 3 行），3 行 `columns` 提示不再被 120px 编辑行上下撑开；提示与编辑框贴合。
- 自测补充属性值断言；`auto=2` 505/0、`auto=3` REPORT-OK、`validate_layout --strict` PASS。

### CR状态

#### 设计器：closed（2026-11-29 属性树设 pad-y=1 / line-gap=2，单行 26px 与多行观感已回归）
#### 引擎：closed（2026-11-29 交付并验证：label-wrap pad-y/line-gap；测试 39/39）

## CR20261129001 Tooltip 被 Canvas 子视口遮挡（绘制顺序）

### 现状

- 属性面板 TreeView 的长标签（如 ListView `columns` 3 行提示）悬停时，Tooltip 在靠近窗口右侧会向左翻转，覆盖到 Canvas 区域。
- 实际显示时，Tooltip 落到 Canvas 上的部分被 Canvas 内容盖住/截断，只剩属性面板内的部分可见。
- 根因不是候选/遮挡判断，而是**最终合成顺序**：
  - `TooltipManager::endFrame()` 在 `Bench::draw()` 末尾直接 `m_overlay->draw()`；
  - 设计器 Canvas 是独立的子 `UICornerstone` 视口；
  - `App::run` 渲染顺序为：`m_ui->Render()` → `m_canvas->RenderViewport()` → `m_ui->RenderOverlays()` → `Present()`；
  - 主 UI 的 Tooltip 在 `Render` 阶段已画完，随后 Canvas 视口覆盖其区域；`RenderOverlays` 不包含 Tooltip。
- Tooltip 宽度默认 420，属性面板靠近右缘，鼠标在标签列时很容易触发左翻，因此现象稳定复现。

### CR类型：bug

### 修订记录

#### 2026-11-29 设计器反馈

- 复现：打开 `Temp/slot_canvas_probe.csd`，选中 ListView，展开“常规”，悬停 `columns（...）` 提示，Tooltip 左翻覆盖 Canvas 后被盖。
- 期望：Tooltip 是所有控件、Popup/Menu、子视口之上的**最终浮层**，不应被子视口覆盖；也不应拦截鼠标。
- 建议方案（任选其一，倾向 1）：
  1. 把 TooltipOverlay 绘制从 `Bench::draw()` 移到顶层 overlay 阶段（`RenderOverlays`），或新增 `UICornerstone_RenderTooltips(instance)`，由宿主在 `RenderViewport()` 之后、`Present()` 之前调用；Binding 同步；
  2. 或让 `RenderOverlays()` 统一绘制 Tooltip（需确保只画当前实例/活动视口的管理器）。
- 约束：
  - 仍裁剪到实例视口；
  - 子视口归属/激活逻辑不变（owner 在 `activeViewport` 时不自绘）；
  - 不参与命中/焦点，不拦截点击；
  - Popup/Menu/Dialog 之上显示；
  - 缩放/DPI、右/下边缘翻转继续正确。
- 不推荐把“缩小 maxWidth / 强制右侧”作为最终修复：只是降低左翻概率，窄提示仍不可读。
- 测试：属性面板右缘 Tooltip 跨 Canvas、子视口激活/非激活、Popup/Menu 打开、窗口缩放/DPI、三后端回归。

#### 2026-11-29 设计器评审（v1，有条件通过）

- 评审意见：`Temp/CR20261129001-003_设计评审意见_2026-11-29.md`（第 3 节）。
- 结论：方案 C（`RenderOverlays` 统一补画 + 单视口兼容）通过；设计器帧序零改动（已核实 `App.cpp:702-705`、自带测试 1881-1884、预览 1405）。
- 阻塞项 A1：`renderTooltipsRecursive` 需「本帧已决策」门控（`m_decidedThisFrame`，`beginFrame` 清、`endFrame` 置位、`drawOverlay` 校验），避免宿主未 Render 某子视口时被补画陈旧 Tooltip；`Bench::draw` 不可见早退同样处理（或递归前判断 bench 可见）。
- 建议 A2：`force` 仅在本帧已在 `Render` 内画过时判定；交集建议用子树并集；半透明 Popup 重画的一次叠加可接受并写入文档/测试。
- 设计器状态：等待引擎修订并实施；交付后验收「属性面板右缘提示跨 Canvas 完整可见」。

#### 2026-11-29 设计器复核（v2，A1 未达成，需再修订）

- 复核意见：`Temp/CR20261129001-003_设计复核意见_v2_2026-11-29.md`（第 2 节）。
- A2：通过（force 仅兼容路径本帧已画 + 子树并集；一次叠加口径已补）。
- A1 未达成：`drawTick` 在各实例 `Bench::draw` 自增，与 `m_decidedTick` 同步停留——子视口本帧未渲染时二者仍相等，`drawOverlay` 仍会补画陈旧浮层，T13 会失败；§9.1 的结论不成立。
- 修正建议：改为**根级帧号**，在根实例 `UICornerstone_Present` 推进并同步整棵树（设计器主循环 705 / 预览 1436 / 自测 1884 均每帧 Present）；或等价的 overlay 末尾失效机制。修正 §9.1 与 §4.5 兼容矩阵后仅需复核 A1。
- 设计器状态：等待 29001 v3（仅 A1 修正）；29002/29003 可按 v2 并行推进。

#### 2026-11-29 设计器复核（v3，A1 通过）

- 单点复核意见：`Temp/CR20261129001-003_设计复核意见_v3_2026-11-29.md`（第 2 节）。
- A1 通过：根级帧号 `rootFrame` 由根实例 `UICornerstone_Present` 每帧推进并 `syncRootFrame` 同步整棵树；`m_decidedFrame` 与根帧号比较——未渲染子视口/仅 overlay 调用均停上一帧 → 跳过；T13 已补像素断言；§4.5 新增“只调 RenderOverlays（每帧 Present）”行；A2 语义保持。
- 已核实设计器三处渲染路径均每帧 `Present`（主循环 705 / 预览 1436 / 自测 1884），预览为独立根，多窗口/交错泵送安全。
- 非阻塞小项：§4.1 类声明 `m_decidedTick/m_drawnTick` 与正文 `m_decidedFrame/m_drawnFrame` 需统一；`UICornerstone_Present` 注释补“仅根实例推进帧号、宿主须每帧 Present”契约；`syncRootFrame` 建议跳过 destroying。
- 设计器状态：v3 通过；三篇门禁全部通过，等待实施。

#### 2026-11-29 设计器联调

- 子模块已同步引擎交付（UICornerstone.dll 与 `release/` SHA256 一致；`UICornerstoneAPI.h`/`PropertyNames.h`/schema 与 release 逐字节一致）。
- 设计器 Debug 构建通过（零错误/零警告）；`auto=2` **513/0**（含新增 tooltip 行探针）、`auto=3` **REPORT-OK**；帧序未改（Clear → Render → 子视口 → RenderOverlays → Present）。
- 跨 Canvas 合成由引擎 T3/T13 像素测试覆盖；设计器主题新增 `label.tooltip` 规则后无回归。
- 设计器状态：**closed（联调通过）**。

### CR状态

#### 设计器：closed（2026-11-29 联调通过：构建/513 项自测/预览报告全绿）
#### 引擎：closed（2026-11-29 实施并验证；设计器联调通过）

- 已实施根级帧号门控（`Present` 推进 + 实例树同步）、`RenderOverlays` 补画/force/子视口递归、隐藏早退；测试 `test_cr_tooltip_cr2900x` R1~R6 通过；全量回归 82 OK。
- 设计文档：`design/CR20261129001_Tooltip_SubViewport_Compositing_Design.md`（v4 定稿）。

- 按 v2 复核 R1 改根级帧号：`UICornerstone_Present(root)` 每帧推进 `rootFrame` 并递归同步实例树；`endFrame` 记录 `m_decidedFrame`，`drawOverlay` 与根帧号比较（废弃 `Bench::draw` 自增的 `drawTick`）；`overlaySubtreeRect` 跳过不可见子树；T13 增加像素断言；§4.5 增“只调 RenderOverlays”行。
- 设计文档：`design/CR20261129001_Tooltip_SubViewport_Compositing_Design.md`（v3，待单点复核 A1）。

## CR20261129002 Tooltip 主题 padding 与尺寸计算不一致

### 现状

- `TooltipManager::showOverlay` 用常量计算文本区与盒子尺寸：
  - `maxTextW = maxWidth - 2*ConstDef::TOOLTIP_PADDING_X`；
  - `boxW = textW + 2*ConstDef::TOOLTIP_PADDING_X`；
  - `boxH = blockH + 2*ConstDef::TOOLTIP_PADDING_Y`。
- TooltipOverlay 是 Label，主题 `.tooltip` 的 `padding` 会映射到 `content-padding`，实际文本内容区随之变化；
- 但盒子尺寸/换行宽度仍按常量 8/6 计算。主题 padding 与其不一致时，可能出现文字超出内容区被裁、或盒子内空白过大。
- `docs/theme.html` 当前写“可配置 padding”，实际不安全。

### CR类型：bug

### 修订记录

#### 2026-11-29 设计器反馈

- 需求/建议：
  1. `showOverlay` 在 `applyControl` 后读取 overlay 的实际 content-padding（左右/上下），用它重算 `maxTextW/boxW/boxH`；或
  2. 明确 Tooltip 的 padding 固定为 `ConstDef` 值，主题 `padding` 不生效，并从文档移除该声明。
- 另：font-size/font-family 已按实际字体测量，安全；background/text-color/border-color/corner-radius 无布局影响。
- 测试：padding=0、较大值（如 16/12）、多行、右/下边缘翻转、缩放/DPI、三后端。
- 设计器侧：引擎明确前，设计器主题不会设置 `.tooltip` 的 padding，只配置颜色/字号/圆角。

#### 2026-11-29 设计器评审（v1，有条件通过）

- 评审意见：`Temp/CR20261129001-003_设计评审意见_2026-11-29.md`（第 4 节）。
- 结论：方案 C（默认 8/6 放入 `content-padding`、尺寸读实际 padding）通过；默认视觉不变。
- 阻塞项 B1（文档错误）：设计写「2 值语义为水平 v[0]、垂直 v[1]」，实测相反——`ControlBase` 的 2 值为 CSS `"v h"`（上下= v[0]，左右= v[1]）；设计器主题编辑器与 `designer_theme.json` 均按此顺序读写，必须改回，否则会翻转既有主题 padding。
- 阻塞项 B2（功能缺口）：主题声明的对象形式 padding 当前被静默忽略（`collectDecls` `dump()` → `applyValue` `splitFloatList` 解析失败）；请实现对象归一化（推荐）或明确 v1 不支持并删除文档承诺。
- 关联建议 B3：`captureExplicitFromJson` 对象序列化为 `"l t r b"`，与 4 值解析 CSS `"t r b l"` 不一致，replay 时布局对象 padding 会被置换；建议同批修复并补回归（设计器布局当前写字符串，不阻塞本 CR）。
- 建议 B4：设计器主题编辑实时预览，建议 v1 实现显示中重排检测；若延后必须文档写明「下次悬停生效」。
- 设计器状态：等待引擎修订/实施；主题的 `.tooltip` 配置在交付后新增（当前设计器主题尚无该配置）。

#### 2026-11-29 设计器复核（v2，通过）

- 复核意见：`Temp/CR20261129001-003_设计复核意见_v2_2026-11-29.md`（第 3 节）。
- 结论：B1（`"v h"` = 上下 左右）、B2（对象在 `collectDecls` 归一化）、B3（capture 改 CSS 顺序）、B4（显示中重排纳入 v1）、钳制/8px/3 值忽略均采纳，**通过**。
- 文档修正（不阻塞实施）：① §4.4 残留“`maxTextW<1` 按 1px 换行”，应统一为 8px 下限；② §6 T3“`padding:16 12` = 水平16/垂直12”与 B1 冲突，应改为“上下16/左右12”或将值改为 `"12 16"`；③ 钳制需写清单边与总和约束的顺序（先按比例缩到 `padL+padR = maxWidth-8`）。
- 建议：B3 改 capture 顺序后，`explicitValueMatches` 的 4 值比较两侧顺序不一致会恒重放（无害），建议统一顺序或注明；对象部分键缺省按 0 的语义请写明。
- 设计器状态：v2 通过，等待实施；主题 `.tooltip` 配置在交付后新增。

#### 2026-11-29 设计器复核（v3，修正确认）

- 复核意见：`Temp/CR20261129001-003_设计复核意见_v3_2026-11-29.md`（第 3 节）。
- 确认 v2 复核 3 处修正全部落实：§4.4 文本区下限 8px（删除 1px 残留）；T3 改 `"12 16"`（垂直 12、水平 16）；钳制按“单边 → 总和比例 → 文本区”顺序。
- 补充落实：`explicitValueMatches` 4 值比较前统一 CSS 顺序；对象部分键缺省按 0 + T14。
- 非阻塞小项：§9.6 两项“待复核确认”可改为“已确认”；T6“文本区不为负”建议改为“文本区 ≥ 8px”。
- 设计器状态：v3 通过，等待实施（可与 29001/29003 同批）。

#### 2026-11-29 设计器联调

- 设计器主题新增 `label.tooltip`：背景/文字/边框/圆角 + `padding: "6 8"`（`"v h"` = 上下 6、左右 8，与引擎默认一致，验证主题 padding 通道）。
- 构建/自测同 29001（`auto=2` 513/0、`auto=3` REPORT-OK）；尺寸/对象/非法值路径由引擎 P1~P10 覆盖。
- Tooltip 样式维持“仅主题”通道（`label.tooltip`），不新增专用面板/实例样式 API；用户手册补充最小配置示例与作用域说明（`docs/09-properties.html`），并在主题章节新增 19.6「Tooltip 样式案例」与 19.7「用主题管理器配置 Tooltip（界面操作）」（`docs/19-theme-declarations.html`，含设置界面与预览效果截图 `theme-tooltip-manager.png` / `theme-tooltip-effect.png`）。
- 主题管理器修正：内边距读写同时识别 `content-padding` 与等价别名 `padding`（此前只认 `content-padding`，打开 `padding` 规则显示 0、应用会丢失），并保留规则原有键名；17 主题管理器页补 19.7 交叉链接。
- 主题管理器修正（续，用户反馈“按 19.7 设置不生效 / 颜色无法设置 / 左内边距不更新”）：
- ①交互改为显式更新：选中规则回填字段；修改后必须点“更新规则”才写入该规则，未点则切换/应用均不写入（防误改）；未选中规则时点“更新规则”按当前选择器自动建规则。
- ②对话框关闭“点外关闭/ESC 关闭”：主题管理器由 `CreateDialog` 打开（Popup 带 outside-click watcher），此前取色器弹窗内的点击会被当作对话框外点击，把管理器关掉；现恢复 ColorPicker 正常使用。
- ②b 颜色写回根因：ColorPicker 的颜色**没有属性读回通道**（`getColorProperty(kColor)` 不支持），主题管理器此前用 `GetString(kColor)` 读到空串，更新时把颜色当“未设置”擦除。现改为在 `color-changed` 载荷中缓存当前颜色文本（`m_colorValue[4]`），更新时写缓存值。
- ③打开时规则列表**不缺省选中**任何规则（`RefreshRules` 不再自动选 0），点选后字段才回填。
- ④内边距数字框读取改为“优先读当前输入文本，未提交也生效”，并加 `[Theme] rule padding 上/右/下/左` 诊断日志，便于定位“左”值问题。
- ⑤主题管理器新增“阴影偏移 X/Y + 柔光”数字行（写 `shadow-offset-x`/`shadow-offset-y`/`text-shadow-blur`，三者全 0 时不写声明）；配合“文字阴影”颜色可看到阴影效果。
- ⑥项目主题变更时预览实例即时 `ApplyTheme`（此前已打开预览不刷新，应用后看不到效果）。
- ⑦新增 CR20261130001：ColorPicker 当前颜色缺少属性读回通道（`getColorProperty("color")` 未实现、`GetString("color")` 为空）；设计器暂以 `color-changed` 缓存规避，建议引擎补通用属性读回。
- 手册 19.7 步骤与截图已按新交互更新（打开不选中、取色器、更新规则）。
- 设计器状态：**closed（联调通过）**。

### CR状态

#### 设计器：closed（2026-11-29 联调通过：主题 `label.tooltip` 接入，513/0）
#### 引擎：closed（2026-11-29 实施并验证；设计器联调通过）

- 已实施 content-padding 尺寸路径、对象 padding 归一化、capture 顺序、`explicitValueMatches` Margin 比较、主题代际重排；测试 P1~P10 通过；Schema strict PASS。
- 设计文档：`design/CR20261129002_Tooltip_Theme_Padding_Size_Design.md`（v4 定稿）。

- v2 复核通过；按复核意见完成文档 v3 修正：文本区下限统一 8px；T3 值改 `"12 16"`；钳制按序（单边→总和比例→文本区）；`explicitValueMatches` 比较顺序统一 + 对象部分键语义/T14。
- 设计文档：`design/CR20261129002_Tooltip_Theme_Padding_Size_Design.md`（v3）。按门禁等待三篇全部通过后一起实施。

## CR20261129003 控件级显式 Tooltip 属性

### 现状

- CR20261127004 只实现“文本被截断时自动提示完整文本”，提示内容固定为被裁剪的原文。
- 用户布局还需要给按钮、图标、控件加**自定义帮助文本**：内容可以与 caption 不同，且不要求文本被截断。
- 当前只有实例级开关/延迟/最大宽度，没有逐控件提示文本。
- 独立 Tooltip 控件不适合：Tooltip 不参与布局/命中/焦点，需要顶层 overlay、延迟、遮挡、边缘翻转；做成普通控件会造成“树内控件 + 树外浮层”的双重身份。

### CR类型：requirement

### 修订记录

#### 2026-11-29 设计器反馈

- 采用方案 B：新增**通用控件属性** `tooltip`（string，默认空），复用现有 `TooltipManager`/overlay；**不新增独立布局控件**。
- 语义：
  - `tooltip` 非空 → 鼠标悬停该控件时显示该文本，与文本是否截断无关；
  - `tooltip` 为空 → 保持 CR20261127004 的自动截断提示；
  - 同一控件同时存在显式提示与自动截断提示时，**显式提示优先**；
  - 子控件/内部 item（TreeView 行、ListView 单元格等）的提示优先于父控件显式提示（最深命中优先）；
  - 不参与布局、命中、焦点，不拦截鼠标；
  - 复用实例 `delay`/`maxWidth`、主题 `.tooltip`、Popup/Menu 遮挡、边缘翻转、缩放/DPI；
  - v1 只支持纯文本；不支持富文本/图片/可交互内容。
- 属性/ABI：
  - `PropertyNames` 新增 `kTooltip = "tooltip"`（若与主题 `.tooltip` 类名不冲突，命名可按引擎规范调整）；
  - 沿用通用 `SetString/GetString`，不新增专用 ABI；
  - schema 作为通用控件属性（或按类型白名单，由引擎设计）；
  - Binding/手册同步。
- 设计器：属性面板增加“提示文本”字段（单行），仅对支持控件显示；不作为工具箱条目。
- 待引擎明确：
  1. 显式/自动优先级的实现（建议候选增加 priority，或设置显式后抑制该控件的自动候选）；
  2. 容器控件（Panel/TreeView/ListView 等）是否支持控件级提示，还是仅叶子控件生效；
  3. 是否需要逐控件 `tooltip-delay`/`tooltip-placement`（v1 可只用实例 delay + 自动定位）。
- 测试：有/无截断、显式与自动优先级、子控件覆盖、空串、主题、Popup/Menu 遮挡、边缘翻转、缩放/DPI、三后端。
- 实施顺序：可与 CR20261129001（子视口遮挡）、CR20261129002（主题 padding）一并设计/修复；不阻塞两者先行交付。

#### 2026-11-29 设计器补充：显示前回调（Provider）

- 需求：Tooltip 不应只显示固定内容；在**即将显示前**触发用户回调，允许查询业务数据后补充、替换或抑制提示文本。
- 建议实例级 API（v1）：
  - C ABI：`UICornerstone_SetTooltipProvider(inst, callback, userData)`；
  - Binding：`SetTooltipProvider(std::function<TooltipProviderResult(const TooltipContext&)>)`；
  - 不做逐控件注册；回调参数带控件句柄/候选 key，可在内部按控件分发。
- 回调输入：
  - `UIControlHandle control`；
  - 稳定候选 key（`row:<id>`、`cell:<r>:<c>`、`tab:<i>` 等）；
  - 默认文本（自动截断的完整文本，或 `tooltip` 属性文本）；
  - 鼠标位置（可选，便于按区域返回不同内容）。
- 回调输出（三态）：
  - `KeepDefault`：使用默认文本；
  - `Replace(text)`：替换为回调返回的文本；
  - `Suppress`：本次不显示。
- C ABI 文本返回建议：
  ```c
  // 返回 -1=抑制，0=保持默认，>0=替换文本长度；
  // out 按 snprintf 语义写入，超长返回所需长度，不破坏 UTF-8。
  int (*provider)(void* user, UIControlHandle ctl, const char* key,
                  const char* defaultText, char* out, int cap);
  ```
- 时机：
  - 在 hover delay 到达、候选已选中、overlay 尺寸计算/绘制之前调用一次；
  - 不做每帧调用；若 provider 的数据在显示期间变化，宿主可 `DismissTooltip` 后重新悬停触发，或后续再评估刷新机制。
- 优先级：
  - `Suppress` > `Replace` > 静态 `tooltip` > 自动截断默认文本；
  - provider 收到默认文本，可选择追加/替换；空文本 + `Replace` 视为抑制。
- 约束：
  - 回调在 UI 线程执行，必须只读查询，不得修改控件树/布局/主题，避免在绘制期重入；
  - 返回文本按 `maxWidth` 换行，UTF-8 安全；
  - 仍复用实例 delay/maxWidth、主题 `.tooltip`、遮挡/边缘翻转；
  - 子视口/多实例各自 provider 独立。
- 测试：Keep/Replace/Suppress、静态 `tooltip` 与自动截断默认文本、`row/cell` key、UTF-8 截断、回调内查询数据、显示期间 Dismiss、延迟/缩放/三后端。

#### 2026-11-29 设计器评审（v1，有条件通过）

- 评审意见：`Temp/CR20261129001-003_设计评审意见_2026-11-29.md`（第 5 节）。
- 结论：方案 B（通用属性 `tooltip` + 实例级 Provider）通过；设计器 `ControlModel.extended` 可 round-trip，无导出格式破坏。
- 阻塞项 C1：**按清单全量实施，不再由引擎自行裁剪**——详见评审意见 5.2：支持属性的控件 = 设计器可放置的 26 类（5.2.1）；内部 caption 宿主 = Button / CheckBox / ColorPicker / Slider / WinFrame / ProgressBar（5.2.2）；自定义登记点 = MenuBar / ContextMenu（5.2.4）；内部控件（TooltipOverlay/DragGhost/HandleControl/ComboBoxListPanel/MenuPanel/MenuItem 等）不暴露属性（5.2.5）。设计原文只列 Button/CheckBox/ComboBox 且保留「可只在基类覆盖」的开放式表述，需删除并逐项实施。
- 阻塞项 C2：Provider 调用必须放在全部可见性门控（enabled/pointerDown/dismissed/delay/occluder）之后；重入策略需写死（建议设置/销毁类拒绝，Dismiss 延迟生效）；设置/解绑时 hide + 清 token。
- 阻塞项 C3：`ThemeStyle::applyValue` 的通用兜底会让主题声明 `tooltip` 隐式生效，而 capture 白名单不捕获，行为不一致；建议主题忽略该键（或明确支持并纳入 capture/replay）。
- 阻塞项 C4：`MenuEntry` 无 id（`Menu.h:372`），`item:<itemId>` 不可直接实现；请新增 itemId 或明确 caption/index 回退。`StatusItem.id` 已存在，ListView cell 用 rowId 需保留 index 回退。
- 设计器状态：等待引擎修订/实施；交付后增加属性面板「提示文本」通用字段（容器/叶子均显示），Provider v1 不接。

#### 2026-11-29 设计器复核（v2，通过）

- 复核意见：`Temp/CR20261129001-003_设计复核意见_v2_2026-11-29.md`（第 4 节）。
- 结论：C1 控件清单（26 类属性范围、内部 caption 全量、MenuBar/ContextMenu 登记点、内部控件排除）与 v1 评审 5.2 一致；C3（主题忽略 `tooltip`）、C4（`menu:<i>`/`item:<i>`、StatusBar id 回退、cell 保持 rowIndex）接受；Provider 门控/重入定案接受，**通过**。
- 口径修正（实施前落实）：① §4.3.2 门控“控件启用”与 §4.2.3/§4.6“disabled 仍显示”矛盾，应为实例 Tooltip 总开关 `m_enabled`；② §4.3.5 残留“返回失败或延迟生效（评审点）”，与 §4.3.2/§9.2 定案统一；③ Dismiss pending 需“回调返回后立即应用、本帧不显示”，避免一帧闪烁。
- 建议：由 `MenuPanel::draw` 统一注册 `item:<i>`（MenuItem 无索引）；ProgressBar 是否归宿主在实施前定论；T19 补 disabled 仍调用 Provider 断言。
- 设计器状态：v2 通过，等待实施（可与 29001 A1 修正并行）。

#### 2026-11-29 设计器复核（v3，口径确认）

- 复核意见：`Temp/CR20261129001-003_设计复核意见_v3_2026-11-29.md`（第 4 节）。
- 确认 v2 复核口径修正全部落实：门控首项为实例 Tooltip 总开关 `m_enabled`（disabled 仍显示）；§4.3.5 重入改为定案；Dismiss pending 回调返回后立即应用且本帧不显示；`MenuPanel::draw` 统一注册 `item:<i>`；ProgressBar 定论归宿主；T19 补 disabled 断言。
- 非阻塞小项：§4.2.1 MenuPanel 行措辞与 §4.4 统一（以“统一注册 `item:<i>`”为准）；§9.6 两项待确认可改为“已确认”。
- 设计器状态：v3 通过，等待实施（三篇门禁全部通过）。

#### 2026-11-29 设计器联调

- 属性面板新增「提示文本（悬停）」单行行：schema 通用键 `tooltip` 驱动，26 类可放置控件自动覆盖（容器/叶子一致；空串回退自动截断提示）。
- 写回走 `writeStringPropTo`（引擎 `SetString("tooltip")` + 模型 `extended` + 撤销合并）；保存 JSON 携带 `tooltip`；加载经 `applyModelToEngine` 通用 extended 分支回放。
- 自测新增 8 项（行构建/引擎属性/模型持久化/保存携带/编辑器回填/清空回退等）；`auto=2` **513/0**。
- Provider v1 未接入（边界缺陷由 CR20261129004 跟踪）。
- 设计器状态：**closed（联调通过）**。

### CR状态

#### 设计器：closed（2026-11-29 联调通过：属性行 + 8 项探针，513/0）
#### 引擎：closed（2026-11-29 实施并验证；设计器联调通过）

- 已实施 `tooltip` 通用属性/内部 caption 归宿主/自定义登记点/`item:<i>`/Provider（门控/重入/缓存）/主题忽略键/JSON+schema+手册；测试 A1~D3 通过； Release 头文件与子模块已同步。
- 设计文档：`design/CR20261129003_Control_Tooltip_Property_Provider_Design.md`（v4 定稿）。

- v2 复核通过；按复核意见完成文档 v3 口径修正：门控首项改为实例总开关 `m_enabled`（disabled 控件仍显示）；§4.3.5 重入定案；Dismiss pending 本帧不显示；`MenuPanel::draw` 统一注册 `item:<i>`；ProgressBar 定论归宿主；T19 补 disabled 断言。
- 设计文档：`design/CR20261129003_Control_Tooltip_Property_Provider_Design.md`（v3）。按门禁等待三篇全部通过后一起实施。

## CR20261129004 Tooltip Provider 延迟 Dismiss 与缓存复位缺陷

### 现状

CR20261129003 已交付并通过引擎自测（38/38），设计器代码检视发现两处 Provider 边界行为与设计不符（`src/Tooltip.cpp` 当前实现）：

1. **延迟 Dismiss 丢失 `dismissedKey`**
   - 路径：Provider 回调内调用 `UICornerstone_DismissTooltip` → `TooltipManager::dismiss()` 在 `m_inProvider` 时仅置 `m_pendingDismiss` 并返回（未写 `m_dismissedKey`）；`endFrame` 在 Provider 返回后执行 `hideOverlay()` 并返回。
   - 后果：本帧隐藏（与设计一致），但**下一帧**同候选仍处于激活态（`m_dismissedKey` 为空、延迟已过、token 未变），`showOverlay` 立即再次显示——Dismiss 实际只生效一帧，与“Dismiss 后需离开再进入才重新显示”的既有语义不符。
   - 复现：Provider 返回 0 的同时调用 Dismiss，观察下一帧 Tooltip 重新出现。现有测试 D3 仅断言“本帧隐藏”，未覆盖下一帧。

2. **Provider 缓存未在候选离出时复位**
   - 路径：`endFrame` 中 `candidateAllowed()` 失败（候选移出/遮挡）或候选切换时，仅清理 `m_activeKey/m_dismissedKey`，未清理 `m_providerToken/m_providerAction/m_providerText`。
   - 后果：移出后再次悬停**同一候选（key/rect/text 相同）**时 token 相等，Provider 不再调用：
     - 返回 Suppress 的候选在移出/重新进入后仍永久隐藏（设计为“抑制保持到候选变化/移出”）；
     - 返回 Replace 的候选显示首次查询的旧文本（业务数据可能已变化）；
     - `DismissTooltip` + 移出 + 重新进入后也不会重新调用 Provider（设计 4.3.2“同一候选需离开再进入才重新调用”）。
   - 现有测试 B3 只验证“同候选同帧重复 draw 不重复调用”，未覆盖移出/重新进入。

3. **（文档小项，非阻塞）** 设计 v4 §4.3.6 仍写 Binding `struct TooltipResult { action; text; }` + `std::function<TooltipResult(const TooltipContext&)>`；实际交付为 `enum class TooltipResult { Keep, Replace, Suppress }` + `std::function<TooltipResult(const TooltipContext&, std::string& out)>`。手册/头文件与实现一致，请把设计文档同步为最终 API。

4. **（边界小项，非阻塞）** 极端 padding 钳制只作用于浮层盒子计算；`TooltipOverlay` 的 Label 文本排版仍使用主题原始 `content-padding`。当 padding 超过钳制上限（>256 或左右之和 > maxWidth-8）时，盒子按钳制值、文本按原始值，文本可能被裁或偏移异常；建议 `showOverlay` 同时把钳制后的 padding 设置到 overlay（或文档明确该极端值不保证可读）。

### CR类型：bug

### 修订记录

#### 2026-11-29 设计器检视（代码）

- 检视对象：引擎 CR20261129001~003 实施代码（`src/Tooltip.cpp`、`UICornerstoneAPI.cpp`、`ThemeStyle.cpp`、`ControlBase.cpp`、内部 caption 宿主、MenuBar/ContextMenu/MenuPanel 登记等）。
- 除上述 2 个 Provider 边界缺陷外，三篇实施与设计一致：
  - 29001：根级帧号 `rootFrame` + Present 推进 + syncRootFrame、drawOverlay 门控/去重、RenderOverlays owner+子视口补画、隐藏早退清浮层；
  - 29002：默认 8/6 入 content-padding、读取实际 padding、按序钳制、对象归一化、capture CSS 顺序、explicitValueMatches 直比 Margin、主题代际重排；
  - 29003：`tooltip` 属性、beforeDraw 登记、内部 caption 宿主（Button/CheckBox/ColorPicker/Slider/WinFrame/ProgressBar）、MenuBar/ContextMenu 显式登记、MenuPanel `item:<i>`、主题忽略 `tooltip` 键、Provider 门控/重入/缓存主体逻辑。
- 设计器侧影响：Provider 未接入 v1，本缺陷不阻塞 29001/29002/29003 联调；引擎修复后设计器再接入 Provider。
- 建议测试补充：
  - Provider 内 Dismiss → 下一帧仍隐藏、离开再进入才恢复；
  - Provider 返回 Suppress/Replace → 移出 → 重新进入 → Provider 再次调用（计数 +1）；
  - Suppress 后同帧重复 draw 不重复调用（既有 B3 保持）。

#### 2026-11-30 设计评审（v1，通过）

- 评审意见：`Temp/CR20261130001-002_CR20261129004_设计评审意见_2026-11-30.md`（第 4 节）。
- 结论：A1（pending dismiss 记录 key、回调返回后写 dismissedKey）、A2（无候选/切换清 Provider 缓存）、A3（钳制 padding 回写 overlay、盒子与排版同源）、A4（Binding API 文档同步）方向正确，**通过**。
- 实现注意：`setContentPadding` 在 caption/rect 前调用；`m_lastPadding` 记录钳制值；确认首次进入/切换不会同帧二次调用 Provider；T1 断言“下一帧仍隐藏 + 离开再进入重新调用”，T6/T7 断言 overlay 实际 padding。
- 设计器状态：等待引擎实施；Provider 接入 v1 在交付后评估。

#### 2026-11-30 设计复核（v2，通过）

- 复核意见：`Temp/CR20261130001-002_CR20261129004_设计复核意见_v2_2026-11-30.md`（第 3 节）。
- 确认 §4.5 实施注意（setContentPadding 顺序、m_lastPadding 记录钳制值、缓存清理无副作用、pending dismiss 同帧切换）与 T1/T6/T7 断言口径已补；**通过**，可实施。

#### 2026-11-30 设计器联调

- 子模块已同步引擎交付（`UICornerstone.dll` 与 `release/` SHA256 一致）；设计器构建通过。
- 设计器 v1 未接入 Provider，本 CR 无设计器代码变更；引擎专项 49/49、全量回归 84 OK。
- 设计器状态：**closed（设计/实施复核通过；Provider 接入按后续需求评估）**。

#### 2026-11-30 设计器接入（事件面板 Tooltip 回调）

- 事件面板事件类型新增 `onTooltip（提示回调）`：每个控件绑定一个 handler（`metadata.tooltipCallbacks`，支持撤销/重做、保存/打开、控件改名跟随、删除清理）。
- 生成接口：`const char* handler(UIControlHandle ctl, const char* key, const char* defaultText)`；返回 `NULL`=保持默认、`""`=隐藏、其它=替换文本。回调内可用 `ctl` 查询控件/业务状态，用 `key` 区分 ListView header/行/列、TreeView 节点等位置。
- 导出 C 工程在 main 中按 `GetControlId` 分派到各控件 handler，C++ 工程用 Binding `SetTooltipProvider` 分派；两种导出工程均在 Temp 内完成 Release 编译与 `--frames 5` 启动验证。
- 设计器自测新增绑定/命名唯一/生成签名/宿主分派/工程往返/代码编辑器检查；`auto=2` **544/0**、`auto=3` REPORT-OK；手册 `10-events.html` 11.8 改为 Tooltip 回调（含截图）。
- 设计器预览不执行用户 C/C++ 回调代码；回调效果以导出 Debug 程序验证。
- 设计器状态：**closed（Tooltip 回调已接入并验证）**。

### CR状态

#### 设计器：closed（2026-11-30 Tooltip 回调已接入：生成代码 + 导出分派，544/0）
#### 引擎：closed（2026-11-30 实施并验证：Provider 延迟 Dismiss/缓存复位/padding 回写；测试 49/49）

## CR20261130001 ColorPicker 当前颜色缺少属性读回通道

### 现状

- `ColorPicker` 支持 `SetString("color", hex)`（以及 `CreateColorPicker` 初始色），但 `getColorProperty("color")` 未实现、`getStringProperty("color")` 返回 0/空；C ABI/Binding 也没有读取当前颜色的接口。
- 宿主（设计器主题管理器）只能通过 `color-changed` 事件缓存颜色；初始/程序化设置后无法读回，容易产生“设置不生效/颜色丢失”（本次已用事件缓存规避，但 API 缺口仍在）。
- 影响：任何需要读回取色器当前值的宿主（主题编辑器、运行时取色面板、序列化工具）。

### CR类型：requirement

### 修订记录

#### 2026-11-30 设计器反馈

- 建议（任一，优先 1/2）：
  1. `ColorPicker::getColorProperty` 支持 `PropertyNames::kColor`，返回 `m_color`；
  2. 或 `getStringProperty` 支持 `"color"`，返回 `m_color.toHex(true)`（8 位），与 `SetString("color")` 对称；
  3. 必要时提供专用 C ABI/Binding（如 `UICornerstone_ColorPickerGetColor`），但优先复用通用属性通道，避免 ABI 膨胀。
- 要求：`SetString("color", hex)` 写入后 `GetString/GetColor` 读回一致；6/8 位 hex 归一（补 FF）；alpha 保留；**程序化设置不触发 color-changed**（仅用户确认取色时触发）。
- 测试：创建/设置/取色/读回；6/8 位；alpha；非法值；C ABI + Binding + 设计器主题管理器。

#### 2026-11-30 设计评审（v1，通过）

- 评审意见：`Temp/CR20261130001-002_CR20261129004_设计评审意见_2026-11-30.md`（第 2 节）。
- 结论：通用属性读回（`GetColor`/`GetString("color")`）+ `SetColor("color")` 对称，无需新增 ABI；读“当前色”、程序化不发 `color-changed`，**通过**。
- 建议：非法 hex 返回 0 的行为变化需确认调用方不视为致命并写入手册；短 hex（`SColor::fromHex` 实际 1..8 位补零/截断）与设计“6/8 位”口径统一；补充 C ABI `GetString` 缓冲不足、Binding 探针、表达式模式读回测试。
- 设计器状态：等待实施；交付后主题管理器改为直接读回，移除事件缓存规避。

#### 2026-11-30 设计复核（v2，通过）

- 复核意见：`Temp/CR20261130001-002_CR20261129004_设计复核意见_v2_2026-11-30.md`（第 2 节）。
- 确认短 hex 口径统一为 1..8 位、非法值返回 0（宿主视为无变化）、`color`=当前显示色、T9~T11 已补；**通过**，可实施。
- 设计器状态：等待实施；交付后主题管理器改为 `GetString("color")` 直接读回，移除 `color-changed` 缓存规避。

#### 2026-11-30 设计器联调

- 主题管理器颜色写回改为 `ColorPicker.GetString("color")` 直接读回（`color-changed` 缓存仅作旧引擎兜底）；`SetString` 6 位归一/alpha/非法值行为与引擎一致。
- 自测新增 4 项 ColorPicker 读回探针；`auto=2` **517/0**、`auto=3` REPORT-OK。
- 设计器状态：**closed（联调通过）**。

### CR状态

#### 设计器：closed（2026-11-30 联调通过：主题管理器直读 color，517/0）
#### 引擎：closed（2026-11-30 实施并验证：color 读回/SetColor 对称/非法值 0；测试 17/17）

## CR20261130002 主题无法启用 Label 文字阴影（布尔声明未走 setBoolProperty）

### 现状

- 主题规则可写 `text-shadow` 颜色、`shadow-offset-x/y`、`text-shadow-blur`，但 `Label::draw` 仍要求 `m_shadowEnabled`（`shadow` bool）才绘制阴影。
- 主题声明 `shadow: true` 在 `ThemeStyleSheet::collectDecls` 被转为字符串 `"1"`；`ThemeRuntime::applyValue` 的数值分支只尝试 `setFloatProperty` / `setIntProperty`，**没有尝试 `setBoolProperty`**，因此 `shadow` 不生效。
- 与 `docs/theme.html` “`text-shadow` 颜色 alpha>0 即启用”的说明不一致；所有主题布尔声明都有此问题（不止 shadow）。
- 设计器已在主题管理器加入“文字阴影启用”勾选并写 `shadow`（普通 label / `.tooltip` 规则均可），待引擎修复后生效。

### CR类型：bug

### 修订记录

#### 2026-11-30 设计器反馈

- 建议（任一，优先 1）：
  1. `ThemeRuntime::applyValue` 对 `"0"/"1"/"true"/"false"` 先尝试 `setBoolProperty`（可仅对已知布尔键，避免影响数值键）；
  2. 或 `Label` 在 `text-shadow` 颜色 alpha>0 时自动 `setShadow(true)`（与文档承诺一致）。
- 测试：`.tooltip { shadow: true, text-shadow: #00000080, shadow-offset-x: 1, shadow-offset-y: 1, text-shadow-blur: 2 }` 与普通 `label` 规则在预览/导出中可见阴影；bool 键不误伤 font-size 等数值键。

#### 2026-11-30 设计评审（v1，有条件通过）

- 评审意见：`Temp/CR20261130001-002_CR20261129004_设计评审意见_2026-11-30.md`（第 3 节）。
- 结论：方案 A（`Decl.isBool` + bool 优先 + 已知布尔键白名单）正确，**有条件通过**。
- 阻塞项：设计 4.3 采集**所有**顶层布尔显式值并每次主题 apply 回放；`playing` 是顶层布尔，`LuotiAni::setBoolProperty("playing",1)` 每次都 `play()` 并**帧复位重播**（`LuotiAni.cpp:933`）→ 切换主题/实时 ApplyTheme 会重启所有动画。请改为白名单采集（主题相关无副作用 bool）或至少排除 `playing`/有副作用 setter（`reorderable/draggable/droppable` 也要评估）。
- 建议：`"0"/"1"` 白名单扩充或文档写明只推荐 `true/false`；`isBool` 在 variant/media/状态合并中保真需测；isBool 失败直接 return 的语义写明；状态内 `shadow` 是否允许需明确；Release Notes 说明“alpha>0 自动启用”改为显式 `shadow`。
- 设计器状态：等待引擎修正 explicit 布尔采集范围后实施；主题管理器“启用”勾选已就绪。

#### 2026-11-30 设计复核（v2，通过）

- 复核意见：`Temp/CR20261130001-002_CR20261129004_设计复核意见_v2_2026-11-30.md`（第 4 节）。
- 阻塞项解除：explicit 布尔采集改为白名单（shadow/border-visible/clip/clip-children/transparent/read-only/word-wrap/auto-scroll/visible/enabled），排除 `playing`/`draggable`/`droppable`/`reorderable`/`allow-expression` 等副作用键；T9/T10/T11/T7 已补；**通过**。
- 非阻塞建议：①状态内 `shadow` 为持久布尔，`:hover` 生效后不会自动关闭——建议与 text-shadow blur/offset 一致“状态内忽略并诊断”，或文档写明粘滞语义并让 T10 断言；②布局 `shadow` 对象形式的 `enabled` 未纳入 explicit（仅 offset），主题 `shadow:true` 可能覆盖显式 `enabled:false`，建议补采集或文档说明。
- 设计器状态：等待实施；上述两条建议在实施中处理（不阻塞）。

#### 2026-11-30 设计器联调

- 主题管理器“文字阴影启用”勾选写 `shadow: true`；引擎已支持主题布尔声明（JSON bool 优先、状态内布尔忽略并诊断、对象 `shadow.enabled` 显式采集）。
- 普通 label / `.tooltip` 规则均可启用文字阴影；偏移/柔光字段与颜色配合生效；主题管理器“启用”勾选现已实际生效。
- `auto=2` **517/0**、`auto=3` REPORT-OK；引擎专项 `test_cr_theme_bool` 16/16。
- 设计器状态：**closed（联调通过）**。

### CR状态

#### 设计器：closed（2026-11-30 联调通过：shadow 勾选生效）
#### 引擎：closed（2026-11-30 实施并验证：主题布尔声明/显式白名单/状态忽略；测试 16/16）

## CR20261130003 Button/CheckBox 主题 text-shadow-blur 未转发到内部 caption

### 现状

- 主题 `button` / `check-box` 规则中的 `shadow`（bool）、`text-shadow`（颜色）、`shadow-offset-x/y` 会转发到内部 caption Label（Button.cpp/CheckBox.cpp 的 setTextShadowEnable/StateColor/Offset），因此主题可以让按钮文字有硬阴影。
- 但 `text-shadow-blur`（CR20261112001 的 Label 字形柔光）没有转发：`Button`/`CheckBox` 的 `setFloatProperty("text-shadow-blur")` 落到基类，内部 caption 的柔光仍为 0；主题规则写 `text-shadow-blur` 对按钮/复选框文字无效。
- 设计器属性面板的“内嵌文本 → shadow.blur”可以逐控件设置（直接操作 caption Label），但无法通过主题统一配置；用户需要主题级柔光。

### CR类型：requirement

### 修订记录

#### 2026-11-30 设计器反馈

- 建议：`Button`/`CheckBox`（以及其它带内部 caption Label 的复合控件，如有）在 `setFloatProperty(PropertyNames::kTextShadowBlur)` 中转发到 caption，并像 `shadow-offset-x/y` 一样在宿主字段保存，`recreate()`/重建 caption 后恢复。
- 要求：主题 `.button { shadow: true, text-shadow: #00000080, shadow-offset-x: 1, shadow-offset-y: 1, text-shadow-blur: 2 }` 与 `check-box` 规则在预览/导出中可见柔光；`GetFloatProperty("text-shadow-blur")` 读回一致；无柔光时默认 0，不影响既有硬阴影。
- 测试：主题 button/check-box 柔光像素、JSON `text-shadow-blur` 设置、recreate 保留、属性面板读回、三后端。

#### 2026-11-30 设计评审（有条件通过）

- 评审文档：`Temp/CR20261130003_CR20261130004_设计评审意见_2026-11-30.md`（第 1 节）。
- 结论：宿主字段 + set/get + 重建恢复方向正确，**有条件通过**。
- 阻塞 B1：Button 的 `caption-label.shadow.blur` 在 `LayoutParser.cpp:1228` 直接写 Label，未更新宿主 `m_textShadowBlur`；重建 caption 后内嵌值被顶层值覆盖。建议改走 `Button::setFloatProperty` 或在 `setCaptionLabel` 回填，并补“内嵌 blur + 重建”测试。
- 阻塞 B2：ProgressBar/Slider/ColorPicker 仅补 blur 宿主字段，但 shadow/offset 仍依赖内部 Label 已存在；Slider/ColorPicker 的 JSON 在 `create()` 前应用、ProgressBar 文本模式切换、Slider 隐藏 value label、ColorPicker `recreateClosedState` 等场景会丢 shadow/offset，导致 blur 恢复但不可见。建议三类同时宿主持久化 shadow+offset+blur，或收窄范围并明确测试口径。
- 非阻塞：宿主 blur 与 Label 一样钳制 0..64；明确宿主读回与 `caption-label` 直写的优先级；T5 扩展到五类控件的懒建/重建路径。
- 设计器状态：**open（设计评审有条件通过，待引擎修订/实施）**。

#### 2026-12-01 设计复核（v2，通过）

- 复核文档：`Temp/CR20261130003_CR20261130004_设计复核意见_v2_2026-12-01.md`（第 1 节）。
- B1 闭合：caption-label blur 对 Button/CheckBox 改走宿主通道，内嵌后写胜出；T8 覆盖内嵌 5 + 重建、顶层 2 vs 内嵌 5。
- B2 闭合：ProgressBar/Slider/ColorPicker 的 shadow + offset + blur 全部宿主持久化；T5/T9 覆盖五类懒建/重建与 create 前 JSON。
- 非阻塞：§5 “直写 Label 仍最后生效”措辞建议改为“运行时直写仅当前 Label 生效，重建按宿主字段”；T3 可补一条三类主题测试；测试编号排序。
- 设计器状态：**open（设计复核通过，待引擎实施）**。

#### 2026-12-01 设计复核（v3，有条件通过）

- 复核文档：`Temp/CR20261130003_CR20261130004_设计复核意见_v3_2026-12-01.md`（第 1 节）。
- B1/B2/T8/T9 闭合：内嵌 caption blur 走宿主、三类 shadow/offset/blur 宿主持久化、§5 直写/重建措辞、T3b 覆盖三类主题。
- 阻塞（测试口径）：T3/T3b 使用 `.button` / `.check-box` / `.progress-bar` / `.slider` / `.color-picker`；按当前 `ThemeStyle` 语法，`.` 前缀是 class 选择器，不是 type。控件默认无同名 class 时规则不命中，测试会空跑。请改为 `button` / `check-box` / `progress-bar` / `slider` / `color-picker`，或给测试控件显式加同名 class。
- 非阻塞：ColorPicker 无 closed-label getter，T3b“内部 Label 三者生效”需用宿主属性+截图或测试访问器；T3b 编号/顺序；T2 前置状态重置。
- 设计器状态：**open（v3 复核有条件通过：T3/T3b 选择器待修正）**。

#### 2026-12-01 设计复核（v4，通过）

- 复核文档：`Temp/CR20261130003_CR20261130004_设计复核意见_v4_2026-12-01.md`（第 1 节）。
- v3 测试阻塞项闭合：T3/T4 改用 type 选择器 `button`/`check-box`/`progress-bar`/`slider`/`color-picker`，与 `ThemeStyle` 解析一致；T2 前置重置；T4 ColorPicker 用宿主属性+截图（测试内 dynamic_cast，不新增公开 API）；T1~T10 编号。
- B1/B2、§5 措辞、宿主持久化、0..64 钳制保持通过。
- 非阻塞：ColorPicker 测试内私有成员需 friend/accessor（或用截图）；用例间显式重置状态。
- 设计器状态：**open（2026-12-01 v4 复核通过，待实施）**。

#### 2026-12-01 实施联调（设计器）

- 子模块已同步引擎交付：`UICornerstone.dll` SHA `71b8e1bd…`，API/PropertyNames/schema/theme 与 `release/` 逐字节一致；Debug 构建零错误/零警告。
- 移除销毁前 `SetControlId(ctl,"")` 规避（`clearCanvas`/删除/右键菜单重建路径），保留改 id 时的“清旧 + 注册新”；`auto=2` 连跑 5 次 **548/0**、`auto=3` REPORT-OK。
- 新增 Button 宿主/caption 柔光探针：宿主 `GetFloat=2`、`caption-label` 同步 2、100 钳制为 64（引擎 CR20261130003 行为）。
- 主题管理器既有 `text-shadow-blur` 字段已可用；手册 19.7 更新为五类控件已支持，并注明规则选择器用 type（`button`/`check-box`，`.button` 是 class）。
- 引擎验证：`test_cr_caption_blur` 24/24、全量 86 OK / 0 FAILED、Schema strict PASS、Release 头文件 PASS。
- 设计器状态：**closed（2026-12-01 实施联调通过，548/0）**。

### CR状态

#### 设计器：closed（2026-12-01 实施联调通过，548/0）
#### 引擎：closed（2026-12-01 实施并验证：五类 caption shadow/offset/blur 宿主持久化；测试 24/24）

## CR20261130004 DestroyControl 未清理 controlsById，地址复用后 GetControlId 返回旧 id

### 现状

- `UICornerstone_DestroyControl` 只把控件从父容器摘除，未清理 `instance->controlsById` 中指向该句柄的条目。
- 之后新建控件若复用了同一堆地址，`UICornerstone_GetControlId` 遍历 `controlsById` 时会先命中残留的旧条目，返回旧 id（例如新控件应为 `btn_40`，实际返回 `btn_1`）。
- 设计器在 `auto=2` 的重复“新建工程 → 放置控件”中出现偶发失败（5 次中 1 次）；该问题也会影响宿主按控件 id 做业务映射（包括本次提示 Provider 的控件 id 匹配）。

### CR类型：bug

### 修订记录

#### 2026-11-30 设计器测试

- 复现：连续 `NewProject()` + 放置控件；`Control::GetId()` 偶发返回旧 id，`GetString("id")` 为空；确认 `controlsById` 中存在旧句柄残留。
- 设计器临时规避：销毁前先 `SetControlId(ctl, "")` 清空该控件的 id（`clearCanvas`、删除选中、右键菜单重建路径）；`auto=2` 连跑 5 次 **541/0** 稳定；Tooltip 回调接入后 **544/0**。
- 建议：`DestroyControl` 中删除所有 `controlsById` 中 `second == ctl` 的条目；补测试：销毁 A 后创建 B、`GetId(B)` 不应返回 A；1000 次 create/destroy 地址复用；三后端。
- 设计器状态：**closed（已临时清 id 规避；等待引擎根因修复后可移除规避）**。

#### 2026-11-30 设计评审（有条件通过）

- 评审文档：`Temp/CR20261130003_CR20261130004_设计评审意见_2026-11-30.md`（第 2 节）。
- 结论：根因与按句柄清理方案正确，**有条件通过**。
- 阻塞 B1：`DestroyControl` 只清当前句柄；销毁父控件时子控件随父析构但不经过 `DestroyControl`，子句柄的 `controlsById` 条目仍残留，地址复用后同样串号。建议摘除后按 `validateControl` 剪除失效句柄（保留保活池/外部持有的子控件 id），或递归清理时按实际销毁所有权判断；补“父带子销毁 → 新建复用地址”测试（T3b）及保活子控件 id 保留用例。
- 阻塞 B2：设计 §1 明确 `GetString("id")` 仍为空，但 T1 断言 `GetString(B,"id")=="b"`；当前 `SetControlId` 只更新 `controlsById`，不写 `m_jsonId`。修正 T1 或另立 CR 明确 `SetControlId` 是否同步 `jsonId`。
- 非阻塞：清理时机放在 `shared_from_this` 成功后更稳；1000 次循环不保证地址复用，建议补显式同尺寸销毁/创建；补重复销毁/无效句柄/已随父销毁子句柄的幂等测试；C ABI 注释说明 DestroyControl 清理子树 id、RemoveChild 保留。
- 设计器状态：**closed（销毁前清 id 规避保留；待引擎修复后可移除）**。

#### 2026-12-01 设计复核（v2，有条件通过）

- 复核文档：`Temp/CR20261130003_CR20261130004_设计复核意见_v2_2026-12-01.md`（第 2 节）。
- B1 闭合：销毁后按 `ownsControl` 剪除不再归属实例的句柄，覆盖父带子销毁子树；T3b/T3c 覆盖地址复用与保活子控件。
- B2 闭合：T1 仅断言 `GetControlId(B)=="b"`，`GetString("id")` 按 `m_jsonId` 现状为空。
- 新增阻塞 B3：`UICornerstone_GetControlId`/`DestroyControl` 仍走 `validateControl`，Debug 下对失效句柄 `assert(false)`；T3b/T3c/T7 对旧/无效句柄的查询/销毁会先断言，与目标 2 冲突。建议 `GetControlId` 改用无断言 `ownsControl`，`DestroyControl` 对无效/重复句柄安全 no-op，或明确测试口径。
- 非阻塞：归属定义/外部 shared_ptr 边界注释；T2 同时断言 map size；析构回调期间 id 可见性说明。
- 设计器状态：**closed（清 id 规避保留；待引擎修订 B3 后实施）**。

#### 2026-12-01 设计复核（v3，通过）

- 复核文档：`Temp/CR20261130003_CR20261130004_设计复核意见_v3_2026-12-01.md`（第 2 节）。
- B3 闭合：`GetControlId`/`DestroyControl` 入口改用无断言 `ownsControl`，失效句柄返回空串/安全 no-op，T3b/T3c/T7 可在 Debug 执行；属性读写仍保留 `validateControl` 契约。
- 非阻塞：T3b 的旧句柄空断言必须在地址复用前执行（复用后按新句柄语义返回新 id）；T7 同理；T2 的 map size 断言需明确循环不进入 handle/detached 池；C ABI 注释区分无断言入口与属性报警路径。
- 设计器状态：**closed（清 id 规避保留；v3 复核通过，待引擎实施）**。

#### 2026-12-01 设计复核（v4，通过）

- 复核文档：`Temp/CR20261130003_CR20261130004_设计复核意见_v4_2026-12-01.md`（第 2 节）。
- B3 闭合：`GetControlId`/`DestroyControl` 入口改用无断言 `ownsControl`；失效/重复/已随父销毁句柄返回空串/安全 no-op；属性 API 保留 `validateControl` 契约。
- T3b/T7 已注明旧句柄空断言必须在地址复用前执行；复用后按新句柄语义。
- 非阻塞：T2 map size 断言需明确不进入 handle/detached 池；C ABI 注释区分无断言入口与属性报警。
- 设计器状态：**closed（清 id 规避保留；v4 复核通过，待实施，544/0）**。

#### 2026-12-01 实施联调（设计器）

- 子模块同步引擎交付（DLL SHA `71b8e1bd…`，头文件/schema 与 release 一致）；Debug 构建零警告。
- 移除销毁前清 id 规避后，连续 5 次 `auto=2` **548/0**、`auto=3` REPORT-OK；`GetControlId` id 复用回归不再需要宿主侧规避。
- 引擎验证：`test_cr_destroy_id` 11/11（旧句柄空、新 id、1000 次 map 不增长、父带子、保活池、改 id、幂等）。
- 设计器状态：**closed（2026-12-01 实施联调通过，548/0）**。

### CR状态

#### 设计器：closed（2026-12-01 实施联调通过，548/0）
#### 引擎：closed（2026-12-01 实施并验证：DestroyControl 子树 id 剪除 + GetControlId 无断言；测试 11/11）
