# CR20261121001 统一声明式槽控件（标准加载器）— 引擎评审意见

> 评审对象：设计器 `design/12_槽控件标准加载器设计.md`（v1）、`design/13_标准加载器兼容性缺口.md`（v1）、CR20261121001
> 评审日期：2026-11-24
> 评审方：引擎
> 结论：**有条件通过**（方向正确；实施前须闭合 B1~B6）

## 一、已核对成立（引擎源码核对）

| 项 | 结论 | 依据 |
|---|---|---|
| runtime 槽能力齐备 | ✅ 5 宿主 setter 全部存在，CR"复用现有 runtime setter"成立 | TreeView：`leadingControl`/`editorControl`/`editorWidth`/`editorGap`/`editorAlign`/`setNodeRowHeight`（`TreeView.h:28-35/273`）；ListView：行/列/cell（`ListView.h:64/83/85/124-156`）；Tab：`setTabLeadingControl`（`TabControl.h:45`）；Status：`setStatusItemLeadingControl`（`StatusBar.h:66`）；Menu：`LeadingControlSlot`（`Menu.h:127-129`） |
| 对齐字符串 | ✅ `"mid-left"` 等 9 值有效 | `PropertyNames.h:915-923`；`parseAlignment` `LayoutParser.cpp:4094-4112` |
| 原生字段方案 | ✅ 正确（不采用 `x-designer-slots`） | 与 `JSON_Schema_Design.md` 原则一致 |
| 缺口 G1/G4/G6/G7 | ✅ 与引擎现状一致（`context-menu-id` 不存在；内嵌 `contextMenu` 已有） | `LayoutParser.cpp:2834-2927`、`ControlBase` 右键链路 |
| "已确认原生支持"列表 | ✅ 准确（Tree/Menu leading、ListView cellControls、components、viewport.id、resourceProviders、theme、Shape primitives/clip、caption-label、box-shadow） | — |
| 递归深度/重复 warning/失败跳过方向 | ✅ 合理 | — |

## 二、阻塞项（实施前须闭合）

### B1 ListView 列/行 `icon` 现状表述错误（设计 3.1/6.2、缺口 G2）

- 设计称"columns[].icon（仅资源串）""`icon` 保留资源串兼容"——**实际 LayoutParser 显式跳过**列 icon（`LayoutParser.cpp:726-727`）与行 icon（`:811-812`），warning "deferred"，**从未生效**。
- 修正要求：
  - 设计/CR 改为"ListView 列/行 `icon` 为 deferred（解析跳过、无视觉）；`leadingControl` 是本宿主首个图标机制，不存在'与 icon 兼容/回退'问题"；
  - schema `list-view.columns[].icon` 当前允许但引擎跳过（`columns` 为 `additionalProperties:false` 显式定义）——需明确：保留字段并 warning，或标注 deprecated；
  - 导出时列/行 icon 资源串可迁移为 `leadingControl: {type:"image", image:路径}`（设计器侧动作）。

### B2 TabControl / StatusBar 槽控件仅展示：无事件/焦点/父缩放继承（设计 4.2/5.1）

- 引擎实现：Tab/Status 的 `leadingControl` **未挂宿主子树**，走 `setRect(绝对坐标) + draw()`（`TabControl.cpp:301-308`、`StatusBar.cpp:306-316`，注释明确"未挂子树 → 无父复合"）。
- 影响：
  - 槽控件**不接收事件/焦点**——Button/CheckBox/NumericUpDown 等交互控件在这两个宿主上**不可用**；设计"任意控件 + 可带 events"不成立；
  - 父复合缩放不继承——槽控件需 LayoutParser 显式注入 scale（或宿主绘制时换算），验收必须覆盖缩放场景。
- 修正要求（按宿主能力矩阵写入设计）：
  | 宿主 | 槽位 | 挂树 | 可交互 | 缩放继承 |
  |---|---|---|---|---|
  | TreeView | leading / editor | ✅（`syncRowControls`） | ✅（leading 按坐标派发；editor 派发已由 CR20261119001 修复） | ✅ 父复合 |
  | ListView | 行/列/cell leading | ✅（`syncChildControls` addControl） | ✅ | ✅ |
  | Menu | item leading | ✅（LeadingControlSlot） | ✅（随菜单项） | ✅ |
  | **TabControl** | tab leading | ❌ 仅 draw | **❌ 仅展示** | **需显式注入** |
  | **StatusBar** | item leading | ❌ 仅 draw | **❌ 仅展示** | **需显式注入** |
- 建议：一期明确"Tab/Status 槽 = 展示型控件（Image/Label 等）"；交互能力若需要，另立"Tab/Status leading 挂树化"后续项。

### B3 所有权语义表述需按宿主现状修正（设计 5.2）

- 设计称"runtime setter 保持借用语义"——**不准确**，现状分两类：
  - TreeView `setNodeEditorControl`：CABI 传参用空 deleter（`TreeView.cpp:1215` 借用）；C++ shared_ptr 存 TreeNode（拥有）；
  - ListView `setRow/ColumnLeadingControl`/`setCellControl`：存 shared_ptr 并 `addControl` 挂树（`ListView.cpp:345-382/1715-1727` + `syncChildControls:218-234`）——**宿主接管**；
  - Tab/Status/Menu：存 shared_ptr（Menu 经 `LeadingControlSlot`）。
- 修正要求：设计写明"**LayoutParser 以 C++ shared_ptr setter 注入（宿主拥有、随目标删除销毁）；CABI 借用包装维持现状**"，并给出上述所有权矩阵，避免实现按错误前提选路径（若误走 CABI 空 deleter 路径，声明式槽控件会立即析构）。

### B4 JSON 键映射与现有键区分（设计 6.1）

- TreeView 现有节点 leading 对齐键为 **`alignment`**（`LayoutParser.cpp:2690`，对应 `node->leadingAlign`）；设计新增 `editorAlign` 两键并存——必须在 schema/文档/示例中写明"`alignment`=leading 对齐，`editorAlign`=编辑器对齐"，避免用户混淆。
- 需在 CR 中补四层映射矩阵（JSON 键 ↔ CABI 属性键 ↔ C++ setter），现有 CABI 键参考：`item-editor-gap`/`item-editor-align`/`item-row-height`（`PropertyNames.h:327-329`）；同时明确"声明式字段仅 JSON；运行时修改走现有 setter/CABI 专用函数"，避免新增不必要的属性键。
- 节点级 `rowHeight` 为新增 JSON（现只有树级 `row-height`；runtime `setNodeRowHeight` 已有），需进 schema 与示例。

### B5 schema 既有不一致需在本 CR 一并处理

| 现状 | 问题 | 处理建议 |
|---|---|---|
| `list-view.columns[].icon` schema 允许（`additionalProperties:false`） | 解析器 deferred 跳过 | 标注 deferred 或保留 + 导出迁移（见 B1） |
| `status-bar.items[].icon` 解析支持（`LayoutParser.cpp:1615` → leadingControl） | schema items 未声明 icon（`additionalProperties` 未设，不报错但生成器/补全不可见） | 补 schema 声明 + 新增 `leadingControl` |
| `tree-view.items` / `list-view.rows` / `menu-bar.menus` / `tab-control.tabs` | items 为宽松定义（无 properties） | 本 CR 新增字段需明确"收紧为显式 properties"或维持宽松；收紧须跑 `validate_layout --strict` 存量布局回归 |
| `list-view.rows` 无 `leadingControl`；`tab-control.tabs` 无 icon 定义 | 新增字段落 schema 的落点 | 按设计 6.2/6.4 补齐 |

### B6 递归深度保护为新增实现（设计 5.1）

- LayoutParser 现状**无**嵌套控件解析深度计数（grep 无 depth/递归上限）——"深度上限 8"需在本 CR 实现：槽解析入口计数、超限 `logWarn` 跳过；计数器需随嵌套槽（TreeView editor 内含 TreeView 等）传播。
- 建议同时覆盖：槽内 `components` 实例、内嵌 `caption-label` 等既有递归路径的深度语义（避免只保护槽路径）。

## 三、非阻塞建议

- **N1**：设计术语"Menu"对应 JSON `menu-bar`（schema def 为 `menu-bar`，`menus[].items[].leadingControl` 已支持）——文档/CR 统一写 `menu-bar`，避免实现找错 def。
- **N2**：Tab/Status 槽控件缩放注入建议由 LayoutParser 统一处理（宿主绘制已按 `getScaleXX` 换算，槽控件自身 scale 需同步），纳入缩放验收。
- **N3**：G4 另立 CR 时补充边界：`context-menu-id` 解析时序（目标先于/后于菜单创建 → 延迟绑定阶段）、id 缺失 warning、同一菜单多目标共享、菜单销毁解绑、与内嵌 `contextMenu` 对象共存优先级。
- **N4**：CR 中"设计器侧"条目（能力注册表/行式编辑器改造）建议标注为非引擎 closed 条件；引擎「引擎」项 closed 以引擎字段/解析/schema/测试为准。
- **N5**：`status-bar` 已有 `items[].icon` → leadingControl（Actor）路径；新增 `leadingControl` 与 icon 并存时建议"leadingControl 优先 + warning"，与设计 9 一致。

## 四、缺口文档核对（design/13）

| 项 | 评审 |
|---|---|
| G1 | ✅ 准确 |
| G2 | ⚠️ 需修正：ListView 列/行 icon 实际为 deferred（解析跳过），非"仅资源串已支持" |
| G3 | ✅ 准确（Tab icon 已支持资源串；Status icon 解析支持但 schema 未声明——见 B5） |
| G4 | ✅ 准确（`context-menu-id` 不存在；内嵌 `contextMenu` 已有）；建议按 N3 补边界后另立 CR |
| G5/G6/G7 | ✅ 设计器侧问题描述准确；不阻塞引擎项 |
| G8 | ✅ 原则正确（不采用私有扩展） |
| "已确认原生支持" | ✅ 均准确；建议补"StatusBar icon 解析支持但 schema 未声明"注解 |

## 五、验收建议（引擎侧）

1. schema：新增字段全部声明；`validate_layout --strict` 对存量 `layouts/` + 新增样本通过；收紧段（若采用）单独回归；
2. LayoutParser：5 宿主槽控件创建/几何/裁剪/滚动正确；`id` 可 `FindControl`；递归深度 8 超限 warning 跳过；
3. 生命周期：删除宿主/节点/行/列/页签/段后无泄漏/无悬垂（ASan 或句柄自检）；
4. 语义：`leadingControl` 优先于 `icon`；重复槽 warning；非法类型跳过；CABI 借用语义不回归；
5. 能力矩阵：Tab/Status 槽确认为"仅展示"（交互控件点击不生效为预期）；缩放场景视觉正确；
6. 三后端（SDL3/SFML/raylib）+ 旧布局（无新字段/仅 icon）回归。

## 六、结论

方向与范围（G1~G3）通过；**B1~B6 为实施前阻塞项**（主要是现状表述修正、能力矩阵、所有权注入路径、schema 一致性、深度保护）。G4/G5 按计划另立 CR（G5 属设计器侧）。修订 v2 后复核。
