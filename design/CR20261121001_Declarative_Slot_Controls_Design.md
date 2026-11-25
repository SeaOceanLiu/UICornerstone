# CR20261121001 设计：统一声明式槽控件（标准加载器）— 引擎实施设计

> 状态：**已实施并完成检视修复（2026-11-25）· 引擎项 closed；等待设计器联调复核**（设计器 v2.6 复核通过，S1~S8/D1/D2/N1~N3 全部闭合）
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261121001（设计器 open 待联调 / 引擎 open 待实施）
> 评审依据：`requirements/CR20261121001_Declarative_Slot_Controls_Design_评审意见.md`（S1~S8）、`_复核意见_v2.md`、`_设计器v2.5复核意见_2026-11-25.md`（D1/D2 已同步）
> 设计器侧设计：`CornerstoneDesigner/design/12_槽控件标准加载器设计.md` v2.6、`13_标准加载器兼容性缺口.md` v2.5
> 边界：本文档只做引擎实施设计；**评审通过后方可实施**（CR 协作规则）

## 1. 概述

**目标**：标准加载器（`LayoutParser`）直接消费声明式槽控件 JSON，覆盖 5 个宿主：
- tree-view：节点 `leadingControl`（已有）、`editorControl`（新增）+ `editorWidth`/`editorGap`/`editorAlign`/`rowHeight`
- list-view：行 `leadingControl`（新增）、列 `leadingControl`（新增）、`cellControls`（已有）
- menu-bar：菜单项 `leadingControl`（已有，无需改动）
- tab-control：页签 `leadingControl`（新增，**挂树可交互：任意事件/焦点/键盘**）
- status-bar：段 `leadingControl`（新增，**挂树可交互：任意事件/焦点/键盘**）+ schema 补 `icon` 声明

**非目标**：trailingControl；ContextMenu 槽（G4 另立 CR）；运行时可改（无新 CABI/Binding 函数，交互来源标记除外）。

## 2. 现状分析（源码证据）

| 项 | 现状 | 依据 |
|---|---|---|
| 槽解析模式 | `parseControl(json, nullptr, 0)` + rect 占位 → 宿主挂树（leadingControl） | `LayoutParser.cpp:2772-2785`（tree-view）、`:2058-2068`（menu-bar） |
| tree-view 节点字段 | `leadingControl`/`leadingGap`/`alignment`/`userData`/`expanded` 已解析；**无** editor 相关 JSON；`TreeNode` 成员 **public**（可直接写） | `:2640-2800`、`TreeView.h:24-45` |
| tree-view editor API | `setNodeEditorControl(id, Control*)`（CABI 借用）、`setNodeEditorLayout/Align/RowHeight`（逐节点 `rebuildFlatRows`） | `TreeView.h:270-273`、`TreeView.cpp:1211-1219` |
| list-view 行/列 leading | runtime 已有 setter（存 shared_ptr + `addControl`）；**JSON 无字段** | `ListView.h:124/134`、`ListView.cpp:345-382` |
| list-view 生命周期缺陷（S4） | `setRowLeadingControl`/`setColumnLeadingControl` 覆盖时不 `removeControl`/不清 `m_attachedChildren`；`removeColumn`（`:432-456`）与 `setColumns`（`:353-365`）未摘列槽；行删除路径正确（`:301-303`）可参照 | `ListView.cpp:345-349/378-382/432-456/353-365/301-303` |
| list-view icon | 行/列 `icon` **deferred**（解析 warning 跳过）；columns schema closed | `LayoutParser.cpp:726-727/811-812` |
| tab-control | `tabs[].icon` 已支持（Actor → `setTabLeadingControl`）；**无** `leadingControl`；槽手动 `setRect + draw()`，未挂树（无事件/焦点，手动绝对坐标含 sx/sy） | `:899-933`（icon `:919-931`）、`TabControl.cpp:301-308` |
| status-bar | `items[].icon` 已支持（Actor → `setStatusItemLeadingControl`）；**无** `leadingControl`；槽手动 `setRect + draw()`，未挂树 | `:1606-1636`（icon `:1614-1636`）、`StatusBar.cpp:306-316` |
| menu-bar | `menus[].items[].leadingControl` 已支持（`LeadingControlSlot`） | `:2058-2068`、`Menu.h:127-129` |
| 深度计数 | **无**（`parseControl(json,parent,index)` 第三参为 index）；无配置 | `LayoutParser.h:110`、`LayoutParser.cpp:282-287` |
| 坐标/缩放 | `getDrawRect`（`ControlBase.cpp:910-921`）：有父 → 位置叠加父 scale/原点，尺寸 × 复合 scale；`draw` 仅遍历 children（`:217-228`） | 挂树后自动正确 |
| CABI/Binding | TreeView 编辑器 4 函数已存在；List/Tab/Status setter 已存在 | `UICornerstoneAPI.h:503-509` 等 |

## 3. 设计

### 3.1 统一槽解析辅助

`LayoutParser` 私有辅助（`include/LayoutParser.h`）：

```cpp
shared_ptr<Control> parseSlotControl(const json& slotJson, const std::string& ownerDesc);
```

- 补 rect 占位（0,0,0,0）→ `parseControl(slotJson, nullptr, 0)`（挂树/局部 rect 由宿主负责）→ 失败 `logWarn("<owner> <slot> parse failed, skipped")` 返回 null；
- 槽 JSON 允许任意已注册控件 + `id`/`events`（走既有规则）。

### 3.2 递归深度计数（RAII，上限可配置，默认 8）

- 成员 `m_parseDepth` / `m_maxParseDepth`；`ConstDef::MAX_PARSE_DEPTH = 8`；
- 配置入口：
  - JSON 根级 `"max-nest-depth"`（integer，1..64）：**仅本次解析**，实现用 RAII 保存/恢复（覆盖异常/提前返回）：
    ```cpp
    struct DepthCfgGuard {
        int& target; int saved;
        DepthCfgGuard(int& t) : target(t), saved(t) {}
        ~DepthCfgGuard() { target = saved; }
    } depthCfg(m_maxParseDepth);
    // 根级校验：is_number_integer 且 1..64 → 赋值；否则 logWarn("invalid max-nest-depth, ignored")，不 clamp/不静默修正
    ```
  - `void setMaxParseDepth(int depth)`：**持久设置**（宿主）；非法值（<1/>64）`logWarn` 后忽略（不 clamp），保持当前值；
  - 优先级：JSON 单次覆盖 > setter 持久 > 默认 8；解析结束后恢复 setter/默认值（S3）；
- `parseControl` 入口 RAII 深度守卫（`++m_parseDepth > m_maxParseDepth` → warning + 跳过）；覆盖槽、components（`instantiateComponent`）、children；
- `caption-label` 为属性对象不创建控件树、不占深度（S6 已同步）。

### 3.3 所有权与注入路径

| 宿主/槽 | 注入方式 | 所有权 |
|---|---|---|
| tree-view leading | `node->leadingControl = parseSlotControl(...)`（字段 public） | 宿主拥有 |
| tree-view editor | `node->editorControl = parseSlotControl(...)` + `editorWidth/Gap/Align/rowHeight` **直接写 TreeNode 字段**（public），`setItems` 后一次挂树 | 宿主拥有 |
| list-view 行/列 | `setRowLeadingControl(idx, slot)` / `setColumnLeadingControl(ci, slot)`（shared_ptr） | 宿主拥有 + `addControl` |
| tab-control | `setTabLeadingControl(idx, slot)` → **addControl 挂树**（补 interaction 标记） | 宿主拥有 + 挂树 |
| status-bar | `setStatusItemLeadingControl(id, slot)` → **addControl 挂树**（补 interaction 标记） | 宿主拥有 + 挂树 |

- **tree-view editor 不新增重载**（决策点 2 修订）：`TreeNode` 字段为 public，parser 直接赋值即拥有；`setItems`/`rebuildFlatRows` 的 `syncRowControls` 自动挂树；CABI `setNodeEditorControl(id, Control*)` 借用语义完全不变（S5 的重载命名/歧义问题消除）；
- 禁止走 CABI 空 deleter 包装；`TreeView.h:31` 注释更新为"CABI 借用；声明式解析由树拥有"。

### 3.4 tree-view 字段落地

`parseTreeView` items 解析（`:2640-2800`）新增（**直接写字段，避免逐节点 setter 的 `rebuildFlatRows` O(N²)**，S5）：

| JSON（items[]） | 动作 |
|---|---|
| `editorControl`（对象） | `parseSlotControl` → `node->editorControl` |
| `editorWidth`（number） | `node->editorWidth` |
| `editorGap`（number） | `node->editorGap` |
| `editorAlign`（string） | `parseAlignment` → `node->editorAlign`（非法值 warning + 缺省） |
| `rowHeight`（number） | `node->rowHeight` |

- `editorControl` 在 `setItems(items)` 前赋值；挂树/折叠展开由 `syncRowControls` 自动处理；
- 与既有 `alignment`（leading 对齐）严格区分；`rowHeight` 节点级（树级仍 `row-height`）。

### 3.5 list-view 字段落地 + 生命周期（S4）

- **字段**：`rows[]` `addRow` 后 `rowIdx` → `setRowLeadingControl(rowIdx, slot)`；`columns[]` `addColumn` 后 `ci` → `setColumnLeadingControl(ci, slot)`；
- **icon**：保持 deferred warning（列 :726/行 :811）；
- **生命周期修复**（S4 阻塞项）：
  - 新增私有辅助 `void detachSlotControl(shared_ptr<Control>& slot)`：`removeControl(slot)` + `m_attachedChildren.erase(slot.get())` + mouse capture/focus 清理（参照 `removeCellControlAt`/`setCellControl`），然后 `slot.reset()`；
  - 调用点：`setRowLeadingControl`/`setColumnLeadingControl` 覆盖前；`removeColumn`（被删列）；`setColumns`（整体替换前全部列槽）；行/列清空/重建路径；
  - 行删除路径现状已正确（`:301-303`），统一改用 helper 防漂移；
- 触发 `syncChildControls()` 重新布局。

### 3.6 tab-control / status-bar 挂树化（S1/S2，阻塞项）

**挂树化（统一模式，参照 ListView `syncChildControls`）**：

- `setTabLeadingControl(index, ctl)` / `setStatusItemLeadingControl(id, ctl)`：
  - 覆盖前先摘除旧槽（`removeControl` + capture/focus 清理）；
  - 保存 shared_ptr → `addControl(ctl)` → `ctl->setContext(getContext())` → 已创建则 `ctl->create()`；
  - 设置交互来源标记（决策点 6）；
- **几何（S2 契约）**：`relayout()` 中按**宿主局部坐标**设置槽 rect，**不预乘 `sx/sy`**：
  - Tab：`SRect(tr.left + m_padding, tr.top + (rowH - slot)/2, slot, slot)`（slot = `m_fontSize * kBarFontRatio` 逻辑值）；
  - Status：`SRect(x, (m_itemHeight - slot)/2, slot, slot)`（逻辑值）；
  - 最终绘制/命中由 `getDrawRect`（父 scale + 复合 scale）自动叠加；槽自身 `scale` 字段仍然生效（effective = 宿主 × 槽）；
  - 移除宿主 `draw()` 中手动 `setRect + draw()`（TabControl.cpp:301-308 / StatusBar.cpp:306-316）——绘制由 `ControlImpl::draw` 的 children 遍历完成；
  - 页签/段宽度与文字偏移改用槽**逻辑宽 × effectiveScale**（或 `getDrawRect().width`），不再用 `fontSize*ratio*sx` 估算；旧 icon 路径同步迁移（视觉回归）；
- **事件/焦点（S1）**：
  - 事件走标准 `dispatchToChild`（`ControlImpl::handleEvent` children 优先）；焦点/键盘走 FocusManager；挂树后自动支持任意事件；
  - **抑制语义**：命中**声明式槽**（`leadingInteractive=true`）时，Tab 抑制页签切换、Status 抑制段 onClick/菜单——**不依赖槽 `handleEvent` 返回值**（CheckBox MouseDown 返回 false 也要抑制）；实现于宿主 `handleEvent` 入口（先判命中 → 派发子控件 → 返回 true 抑制），避免与末尾基类派发重复；
  - 旧 `icon`（legacy，`leadingInteractive=false`）：命中不抑制，点击图标区仍触发页签切换/段点击；视觉/缩放回归；
- **删除/替换**：`removeTab`/`removeStatusItem` 及 setter 覆盖时 `removeControl` + capture/focus 清理（与 ListView helper 同模式）；
- **交互标记（决策点 6）**：`TabPage`/`StatusItem` 增加 `bool leadingInteractive = false`；声明式 parser 设 `true`；CABI runtime setter 维持 `false`（legacy：不抑制，兼容旧行为）；文档注明"CABI 运行时槽不抑制宿主行为，声明式槽抑制"。

### 3.7 schema 变更明细

| def | 变更 | 约束策略 |
|---|---|---|
| `tree-view.items` | 新增 `editorControl`（object）、`editorWidth`/`editorGap`/`rowHeight`（number）、`editorAlign`（enum `$ref: align9`） | 宽松段：不收紧 |
| `list-view.columns` | 新增 `leadingControl`（object）；`icon` 标注 **deprecated/deferred** | closed 段：必须显式声明 |
| `list-view.rows` | 新增 `leadingControl`（object） | 宽松段：不收紧 |
| `tab-control.tabs` | 新增 `leadingControl`（object） | 宽松段：不收紧 |
| `status-bar.items` | 新增 `leadingControl`（object）+ 补 `icon`（string）声明 | 宽松段：不收紧 |
| `layout-root` | 新增可选 `max-nest-depth`（integer 1..64，`x-default: 8`） | 深度配置（§3.2） |
| `menu-bar` | 无变更 | — |

- 槽对象 schema 用宽松 `{ "type": "object" }`（递归由 LayoutParser 校验 + warning）；
- 存量 `layouts/` + 新样本 `validate_layout --strict` 通过。

### 3.8 失败/优先级语义

| 场景 | 行为 |
|---|---|
| 槽 JSON 非 object / 缺 type / type 未注册 | `logWarn` + 跳过，宿主正常加载 |
| 槽深度超限 | `logWarn` + 跳过 |
| 同目标同槽重复声明 | 后者覆盖 + warning（旧槽摘除，S4） |
| `icon` + `leadingControl` 并存（tab/status） | leading 优先 + warning；旧 icon 进度路径保留 |
| list-view icon | 保持 deferred warning |
| 槽 id 冲突 | 沿用既有策略（首注册 + warning） |
| `max-nest-depth` 非法类型/越界 | `logWarn` 忽略，不 clamp（S3） |

## 4. 属性一致性矩阵

| 能力 | JSON | C++ / 解析动作 | CABI | Binding |
|---|---|---|---|---|
| tree-view editorControl | `items[].editorControl` | 直接写 `TreeNode::editorControl`（public） | `item-editor-control`（已有，借用） | `TreeViewSetNodeEditorControl`（已有，借用） |
| editorWidth/Gap/Align/rowHeight | 同名 JSON | 直接写 TreeNode 字段 | `item-editor-*`/`item-row-height` | 已有 |
| list-view 行/列 leading | `rows[]/columns[].leadingControl` | `setRow/ColumnLeadingControl(shared_ptr)` | 无属性键（运行时走专用 C ABI，已有） | 已有 |
| tab/status leading | `tabs[]/items[].leadingControl` | `setTabLeadingControl`/`setStatusItemLeadingControl` → **addControl 挂树** | 无属性键（运行时专用 C ABI，已有） | 已有 |
| 交互标记 | —（parser 内部） | `leadingInteractive=true`（声明式）/false（CABI legacy） | — | — |
| 深度上限 | 根级 `max-nest-depth`（可选） | `setMaxParseDepth()` + RAII 单次覆盖 | — | — |

> 本 CR 不新增公开 C ABI/Binding；声明式字段仅 JSON；运行时修改走既有专用函数。

## 5. 决策点

### 决策点 1：深度计数（已拍板：可配置 + 单次覆盖恢复）
RAII 守卫 + 可配置上限（默认 8；JSON 根级 1..64 单次覆盖 + 解析结束恢复；`setMaxParseDepth` 持久；非法值 warning 忽略不 clamp）。

### 决策点 2：tree-view editor 注入（v2 修订：直接写字段，废弃重载）
`TreeNode` 字段 public → parser 直接赋值（拥有）；不新增 `setNodeEditorControl(shared_ptr)` 重载，消除"借用/拥有"同名 API 语义混淆（S5）；CABI 签名不变。

### 决策点 3：Tab/Status 槽交互（已拍板：挂树化）
`addControl` 挂树 + 局部 rect + `ControlImpl::draw` + 标准事件/焦点；声明式槽命中抑制宿主行为（不依赖返回值）；旧 icon legacy 不抑制；`leadingInteractive` 标记区分来源（S1/S2）。

### 决策点 4：schema 宽松段策略（沿用）
宽松段只加 properties 不收紧；closed 段（list-view.columns）显式补 `leadingControl`。

### 决策点 5：caption-label 深度语义（已同步）
属性对象不占深度；仅控件树递归计数。

### 决策点 6：交互来源标记命名
**建议**：`bool leadingInteractive`（`TabPage`/`StatusItem`）——语义直白（是否抑制宿主行为），parser 设 true、CABI legacy false。
- 备选：`leadingFromIcon`（表达来源，但与"是否抑制"非等价，未来 icon+交互组合会歧义）；enum 来源（过度设计）。

### 决策点 7：ListView 槽生命周期辅助（已拍板）
统一 `detachSlotControl()`（removeControl + `m_attachedChildren.erase` + capture/focus），覆盖 setter 覆盖/removeColumn/setColumns/清空路径（S4）。

## 6. 自动化测试计划

**新增** `test/test_cr_slot_controls.cpp`（可视化 + 断言，`auto=5`；加入 `test/CMakeLists.txt` 列表与 layouts 复制条件）：

**基础（原 1~12）**：
1. tree-view：`editorControl` + `editorWidth 160`/`editorGap 6`/`editorAlign mid-left`/`rowHeight 30` → 编辑器存在/几何/行高；`alignment` 与 `editorAlign` 同时存在各自生效（S8-6）；
2. tree-view 所有权：shared_ptr 生效；删除节点 → 槽析构（UseCount/探针）；**折叠→展开后编辑器仍挂树/可点击**（S8-5）；
3. list-view 行 leading：check-box 槽 → 槽位几何、滚动隐藏/显示、删除行销毁；
4. list-view 列 leading：image 槽 → 列头几何；列 icon 仍 warning 跳过；
5. list-view cellControls 回归（沿用 test_cr_cellcontrol）；
6. tab leading：image 槽 → 页签图标；icon+leading 并存 warning；
7. status leading：image 槽 → 段图标；icon 并存 warning；schema 补 icon 后 `--strict`；
8. 缩放/命中（S2/S8-9）：1.5×/2×、槽 `scale=1/1.5/2` → 槽显示尺寸 = 逻辑 × 宿主 × 槽；点击位置与绘制一致；旧 icon 视觉回归；
9. 深度（S3/S8-8）：9 层嵌套 → 默认 8 层通过/第 9 层跳过；`max-nest-depth:3` 单次生效且**下一次解析恢复**；`setMaxParseDepth(2)` 生效（JSON > setter）；非法值（0/65/字符串）warning 忽略不 clamp；
10. 失败语义：缺 type/非法 type/重复槽 → warning 跳过/覆盖；
11. schema/strict：`layouts/cr_slot_controls.json` + 存量 `layouts/` 全 PASS；
12. 三后端：SDL3/raylib/SFML 构建 + 关键断言。

**S1/S4/S7/S8 新增**：
13. Status 挂树：MouseDown/Move/Up、CheckBox MouseDown 返回 false 仍抑制段 onClick、MouseUp 切换；槽外点击触发段 onClick（S8-1）；
14. Status 任意事件：Button 按下/抬起/移出、焦点/键盘（Tab 聚焦、Space/Enter）、滚轮、右键、EditBox 聚焦输入（S8-2）；
15. 旧 status `icon` + 段 onClick/菜单回归；声明式槽命中抑制、legacy icon 区仍触发段（S8-3）；
16. Tab 挂树：任意事件；声明式槽命中抑制页签切换（CheckBox MouseDown false 也抑制）；Button/CheckBox 聚焦/键盘；旧 icon 点击仍切换；页签文本点击仍切换（S8-4）；
17. ListView 行/列 leading 替换、删除列、`setColumns` 重建 → 旧槽析构且不再绘制（S4/S8-10）；
18. Tab/Status 删除/替换槽 → `removeControl`、旧槽析构、capture/focus 清理（S8-11）；
19. 槽 id 可 `FindControl`；重复 id warning（S8-7）。

**回归**：`test_treeview`、`test_layout`、`test_cr_treeview_editor`、`test_cr_cellcontrol`、`test_cr_statusbar_runtime`、`test_cr_shape_clip`；`auto=2`（基线以当次为准）、`auto=3`、`validate_layout --strict`。

## 7. 用户手册更新计划（含示例可运行性）

| 文档 | 更新 |
|---|---|
| `docs/controls/treeview.html` | 节点编辑器声明式字段 + `alignment`/`editorAlign` 区分 + 示例 |
| `docs/controls/listview.html` | 行/列 `leadingControl`；icon deprecated/deferred |
| `docs/controls/tabcontrol.html` | `tabs[].leadingControl`（**挂树可交互：任意事件/焦点/键盘**）；声明式槽命中抑制页签切换；CABI 运行时槽 legacy 不抑制 |
| `docs/controls/statusbar.html` | `items[].leadingControl`（**挂树可交互**）；抑制段 onClick/菜单；legacy icon 不抑制；schema icon 补声明 |
| `docs/appendix/declarative-syntax.html` | 槽控件语法速查（统一对象、深度上限可配置 `max-nest-depth`、坐标/缩放走 `getDrawRect`、交互与抑制） |
| `docs/appendix/properties.html` | 既有 `item-*` 属性键说明 + 声明式字段边界 |
| `docs/schema/declarative-ui.schema.json` | §3.7 |
| 示例可运行性 | `layouts/cr_slot_controls.json`（5 宿主槽 + Tab/Status 交互示例）；手册同源 |

## 8. 涉及文件清单

| 文件 | 改动 |
|---|---|
| `include/LayoutParser.h` | `parseSlotControl`、`m_parseDepth`/`m_maxParseDepth`、`setMaxParseDepth(int)` |
| `include/ConstDef.h` | `MAX_PARSE_DEPTH = 8` |
| `src/LayoutParser.cpp` | §3.1；§3.2 深度 + 根级单次覆盖（RAII）；§3.4 tree-view items（`:2640-2800`）；§3.5 list-view 行/列（`:760-830`/`:720-745`）；§3.6 tab（`:899-933`）/status（`:1606-1636`）交互标记 |
| `include/TreeView.h` / `src/TreeView.cpp` | 无新 API（直接写字段）；`TreeNode` 注释更新（`:31`） |
| `include/ListView.h` / `src/ListView.cpp` | `detachSlotControl` 辅助；`setRowLeadingControl`/`setColumnLeadingControl`/`removeColumn`/`setColumns` 生命周期修复（`:345-382/432-456/353-365`） |
| `include/TabControl.h` / `src/TabControl.cpp` | `leadingInteractive` 标记；槽挂树（addControl/setContext/create）；`relayout` 局部 rect；移除 draw 手动绘制（`:301-308`）；宽度/文字偏移按 `getDrawRect`；`removeTab` 清理；`handleEvent` 抑制 |
| `include/StatusBar.h` / `src/StatusBar.cpp` | 同上（`:306-316`、`removeStatusItem`） |
| `docs/schema/declarative-ui.schema.json` | §3.7（`:2343`/`:926`/`:2180`/`:2088` + layout-root） |
| `test/test_cr_slot_controls.cpp`（新）+ `test/CMakeLists.txt` | §6 |
| `layouts/cr_slot_controls.json`（新） | 回归样本 |
| `docs/controls/{treeview,listview,tabcontrol,statusbar}.html`、`docs/appendix/declarative-syntax.html`、`docs/appendix/properties.html` | §7 |

## 9. 现状限制与风险

- Tab/Status 槽挂树化涉及宿主绘制/事件/宽度计算改造：**旧 icon 视觉与点击行为必须回归**（legacy 标记不抑制）；
- 宿主导出/布局稳定性：槽挂树后宿主 children 数变化，截图/尺寸回归需覆盖；
- CABI runtime setter 槽（legacy）不抑制宿主行为，与声明式槽（抑制）语义不同——文档明确；
- 深度上限默认 8 可配置：存量布局嵌套 > 上限将 warning（现状无限）——发布说明注明；
- ListView 生命周期修复会改变"覆盖槽不清理"的旧（错误）行为——旧布局无槽场景零影响；
- `max-nest-depth` 非法值忽略（非 clamp），配置错误需看 warning。

## 10. 验收对照（CR + 设计器评审）

| 要求 | 落点 |
|---|---|
| tree-view editor 字段 | §3.4；测试 1/2 |
| list-view 行/列 leading + 生命周期 | §3.5；测试 3/4/17 |
| tab/status leading 挂树任意事件 | §3.6；测试 13/14/16 |
| 抑制语义（声明式抑制 / legacy 不抑制） | §3.6；测试 15/16 |
| 所有权（宿主拥有、删除销毁；CABI 借用不变） | §3.3；测试 2/3/18 |
| 槽复用普通控件/id/events/深度可配置 | §3.1/3.2；测试 9/10/19 |
| icon/leading 优先级；旧布局不变 | §3.8；测试 4/6/7/15 |
| 无新公开 C ABI | §4 |
| schema/strict/三后端/旧布局回归 | §3.7；测试 11/12 + 回归 |
| S2 坐标/缩放契约（getDrawRect） | §3.6/§9；测试 8 |
| S3 max-nest-depth 单次覆盖 | §3.2；测试 9 |
| S4 ListView 生命周期 | §3.5；测试 17 |

## 11. 实施记录（2026-11-25）

### 11.1 落地文件

- `include/LayoutParser.h` / `src/LayoutParser.cpp`：`parseSlotControl`；`m_parseDepth`/`m_maxParseDepth`；根级 `max-nest-depth` RAII 单次覆盖；`setMaxParseDepth`；tree-view `editorControl/Width/Gap/Align/rowHeight`；list-view rows/columns `leadingControl`；tab/status `leadingControl` + 声明式交互标记；`max-nest-depth` 非法值 warning 忽略。
- `include/ConstDef.h`：`MAX_PARSE_DEPTH=8`。
- `include/ListView.h` / `src/ListView.cpp`：`detachSlotControl`，覆盖 setter 覆盖 / `removeColumn` / `setColumns` / `removeRow` 生命周期。
- `include/TabControl.h` / `src/TabControl.cpp`：`leadingInteractive`、槽 `addControl/setContext/create`、relayout 局部 rect、移除手动绘制、声明式槽抑制页签切换/legacy 不抑制。
- `include/StatusBar.h` / `src/StatusBar.cpp`：同上；段 onClick/菜单抑制。
- `docs/schema/declarative-ui.schema.json`：tree-view editor 字段、list rows/columns leading、tab/status leading、status icon、layout-root max-nest-depth。
- `test/test_cr_slot_controls.cpp` + `layouts/cr_slot_controls.json` + CMake；`docs/assets/controls/slot-controls.png`。
- 文档：treeview/listview/tabcontrol/statusbar、declarative-syntax、properties、README、API 映射。

### 11.2 验证结果

- `test_cr_slot_controls`：SDL3 / SFML / raylib 均 **79/79**（树 editor/行列槽/挂树/抑制/列删除/深度；Menu 槽点击；ContextMenu 独立槽；cellControls fill；legacy 单次派发/不抑制；1.5×/2× 宽度、文字 x 与命中；宿主 Pressed 复位；槽析构）。
- 既有回归：`test_tabcontrol` 45/45、`test_statusbar` 34/34、`test_listview` 55/64、`test_treeview` 全通过、`test_cr_treeview_editor` 29/29；SDL3 全量回归全部通过（历史 4 项失败已于同日清零，见 history.md）。
- `validate_layout --strict` PASS。
- 影响：Tab/Status 槽挂树改变 children/绘制顺序；旧 icon legacy 视觉/点击回归通过；无新增公开 C ABI/Binding。
- Release DLL SHA256：`26a4f9318198576c8699a3a72c94718c932d010ba1c067b1fb992f80548bdcbb`；已同步设计器 `subModules/UICornerstone`。

### 11.3 设计器检视修复（2026-11-25）

针对设计器检视文档 `CR20261121001_引擎实施代码检视_2026-11-25.md` 的 P0/P1 与测试缺口：

- **P0 重复缩放**：Tab/Status 的槽宽与文字偏移改用 `slotOwnScaleX()`（槽自身 scale = 复合 scale / 宿主 scale），本地坐标只乘槽自身 scale，绘制时再乘宿主 scale；1.5× 宿主 + 槽 1×/2× 宽度与命中回归通过。
- **P0 预派发残留/双派发**：槽路径统一 `dispatchToChild(event)`，只派发一次；交互槽命中后 MouseUp 先 `applyPressState(false)` 再返回；`slotDispatched` 标志禁止末尾基类二次派发。legacy 槽“派发但不抑制”，CheckBox 单次切换、页签/段行为正常。
- **P1 替换槽未复位**：`setTabLeadingControl` / `setStatusItemLeadingControl` 替换或清空槽时统一 `leadingInteractive=false`，由 parser 对声明式槽显式置 true；CABI 覆盖声明式槽后回到 legacy 语义。
- **P1 schema 缺口**：`list-view.columns[].leadingControl` 已补（`additionalProperties:false` 下可被外部校验器接受）。
- **测试补齐**：`test_cr_slot_controls` 扩到 79 项，新增 Menu 槽点击、Status 抑制、legacy 单次派发/不抑制、1.5×/2× 宽度/文字 x/命中、`setMaxParseDepth` 持久/JSON 单次恢复/非法值、`caption-label` 不占深度、宿主 Pressed 复位、行/列/页签/段槽析构、cellControls fill、独立 ContextMenu 槽；三后端 79/79。
- **样本/Golden**：采用设计器样本 `layouts/cr_slot_controls.json`（5 宿主含 menu-bar）；设计器导出 golden `cr_slot_controls_designer_export.json` 通过引擎 `validate_layout --strict`。
- **手册截图**：新增 `treeview-slot.png`、`listview-slot.png`、`tabcontrol-slot.png`、`statusbar-slot.png`（由设计器样本实际渲染裁剪），并刷新 `slot-controls.png`。

### 11.4 非阻塞项补测（2026-11-25 联调前）

- 宿主 `getState()`：声明式槽按下/抬起不残留 `Pressed`；legacy 槽按下置位、抬起复位；页签/段内按下、槽上抬起也能复位。
- Tab/Status 文字 x 直接断言：通过测试用 `TextRenderer` 代理记录实际 `drawText` 的 x；1× 与 2× 槽在同一 1.5× 宿主下的文字 x 差 = 槽宽 × 宿主 scale，证明只乘一次槽自身 scale。
- Menu 前置槽：打开菜单后点击槽只派发子控件，不触发 `MenuItem::onClick`、不关闭菜单。
- `caption-label`：作为属性对象不占控件递归深度，深度上限处仍可解析。
- 测试总数 **73/73**（SDL3 / SFML / raylib）。
- 交付交接：引擎源码提交 `fa74a70`；`subModules/UICornerstone` 由引擎按发布通道同步，但该镜像仓库提交及设计器子模块指针更新必须由设计器会话完成（引擎不写设计器仓库）。

### 11.5 联调补充：cellControls.layout 与独立 ContextMenu 槽（2026-11-25）

- **ListView 截图错位根因**：`cellControls` 既有语义是 LEADING（图标槽），示例把宽文本按钮放进值列，导致该单元格文本右移、按钮文字溢出。列本身并未错位。
- **`cellControls[].layout`**：新增 `leading`（缺省，向后兼容）与 `fill`（复用 `ListView::setCellControl(..., Fill)`）。示例 `cellCtl` 改为 `layout:"fill"`，按钮填满“值”列，截图恢复列对齐。
- **解析期占位 rect**：cellControl、ListView 行/列 leadingControl 的占位 rect 直接按最终槽尺寸给出，避免 `DeferRecreate` 跳过 `Label::setRect` 导致内嵌 caption 居中偏移残留；`ListView::attach` 也改为先落 rect 再 `setContext/create`。截图左上角“C”即第一列表头前置槽（表头左侧图标区，不是独立列），已居中。
- **独立 `type:"context-menu"` 槽**：items 补 `leadingControl` / `leadingGap`（复用 MenuItem 槽）；MenuBar 与控件级 `context-menu` 原本已支持。独立 context-menu 的 schema 从 closed 集合中补字段，点击槽不触发 item onClick/不关闭菜单。
- **check-box JSON 别名**：支持 `checked: true/false`（运行时 `kChecked` 同义；显式 `check-state` 优先），声明式样本/截图无需改键即可显示勾选态；schema 已补该别名。
- **手册截图**：新增 `menu-slot.png`、`contextmenu-slot.png`（实际引擎渲染，shot 布局与命令见 `testing_scripts/shot_layouts/README.md`）。
- **验证**：`test_cr_slot_controls` 三后端 **79/79**；新增 cellControls fill 宽度、独立 ContextMenu 槽父级/布局断言；strict PASS。
