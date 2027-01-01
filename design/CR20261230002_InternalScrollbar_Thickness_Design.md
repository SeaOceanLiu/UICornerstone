# CR20261230002 设计：内建滚动条厚度统一内嵌控件化（TreeView / ListView / ComboBox / TextArea / CodeEditor）与全量内嵌控件审计

> 状态：**设计 v2.5（2026-12-31；按设计器评审意见及补充决策修订：仅采用方案 B + D7 纳入设计 14 内嵌部件；D4 纳入 TextArea/CodeEditor；彻底移除宿主 `scrollbar-thickness`（含 TextArea/CodeEditor 与独立 ScrollBar 的 `scrollbar-thickness` 分支）及 `kScrollbarThickness`/`kJsonScrollBarThickness` 2 个 PropertyNames 常量；本批最终 PropertyNames 805；新增全量内嵌控件审计；设计器评审后第 3 轮独立文档检视通过（无问题）；设计器快速确认复核通过（无阻塞）；用户批准实施；2027-01-01 引擎完成实施/测试/文档/schema/发布/子模块同步；独立代码检视第 3 轮通过（无问题）；设计器代码检视发现 CR20261230002 B1（ListView 滚轮范围）已修复并补回归测试（embedded 77/77、menu 38/38），非阻塞建议已处置；第 4 轮独立代码检视通过（无阻塞），2 项文档措辞/编号建议已修正；第 5 轮独立代码检视通过（无问题）；引擎项 closed；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过），设计器项 closed）**
> 需求基线：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261230002（2026-12-30）；设计器评审意见 `Temp/CR20261230001-004_31001_设计评审意见.md`（2026-12-31，含第八/九节补充决策）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261230002
> 类型：requirement（内建滚动条厚度统一经内嵌受管 `ScrollBar` 配置；不新增 C ABI/Binding 函数形态、不新增 `PropertyNames` 键，**移除现有 `kScrollbarThickness`/`kJsonScrollBarThickness` 2 键**；本批与 CR30001 合并后 PropertyNames 最终 805）
> 约束：仅修改引擎仓库相关 `src/`/`include/`/`docs/schema/`/`docs/`/`design/`/测试/布局/截图/release；设计器仓库严格只读（发布交付仅按既有通道同步 `release/` 到 `subModules/UICornerstone/`）；未经明确指示不 `git add/commit/push`。

## 1. 背景与需求要点

### 1.1 设计器现象

设计器亮色主题验收要求统一并调小设计器内所有滚动条厚度（画布/属性动态条 12px、CodeEditor 12px、TextArea 16px、左侧 TreeView 16px、ListView 14px、ComboBox 下拉 16px），不一致且动态行/侧栏占位偏厚。设计器已把自建滚动条统一为 8px，并对主界面 TreeView 采用“内建条同背景色遮罩 + 叠加 8px 细条”的临时兜底；ListView/ComboBox 内建条仍为引擎固定宽度，需引擎根修后去除兜底。

### 1.2 CR 需求要点（设计器原始提出）

1. 为 `TreeView`/`ListView`/`ComboBox` 提供可配置的内建滚动条厚度（原建议 `scrollbar-thickness` Float；布局预留、滚动条 rect、文本/内容裁剪、命中/滚轮/拖动全部按该厚度计算）；
2. 允许主题 `scroll-bar` 声明的 `thickness` 作用于内建滚动条；主题切换/缩放/重建/弹出下拉后保持，不每帧重置回常量；
3. 补滚动条宽度单测/像素探针（默认值兼容、8px 下内容预留/绘制/命中/滚动范围正确、暗/亮主题与三后端不回归）；
4. 验收：三控件可在布局/属性中统一设 8px 并保持，视觉条宽与内容预留一致；设计器同步后移除 TreeView 遮罩/叠加兜底并统一全部滚动条厚度。

### 1.3 首次评审后决定（保留历史，已由 §1.4 取代）

- 原方案 A（宿主 `scrollbar-thickness` 属性）、B（GetPtr + 设计 14 内嵌部件）、C（双入口 + D7）对比结论：方案 B 经核对可复用设计 14 通用内嵌控件机制提供布局 JSON 声明式配置；方案 C 推荐。
- 上述 A/C 及“保留宿主 `scrollbar-thickness`”方向已被 §1.4 设计器第二轮补充意见取代，本文档按 §1.4 执行。

### 1.4 设计器评审最终决策（2026-12-31，v2.5 修订依据）

按设计器 `Temp/CR20261230001-004_31001_设计评审意见.md` 第八、九节及用户最终确认，本次采用如下最终方向（取代前文 A/C 与宿主属性兼容保留项）：

- **只采用方案 B + D7（设计 14 内嵌部件为必选组成）**：放弃方案 A/C 的宿主顶层 `scrollbar-thickness` 属性（TreeView/ListView/ComboBox 不新增宿主 Float 属性/schema 顶层字段/C ABI 宿主 `SetFloat` 入口）；布局 JSON 统一在宿主节点内用 `x-embedded-control` 命名部件对象声明：
  - TreeView/ListView：`"scroll-bar": { "thickness": 8, "track": ..., "thumb": ... }`、`"h-scroll-bar": { "track": ..., ... }`（横条不含厚度字段）；
  - ComboBox：`"list-scroll-bar": { "thickness": 8, ... }`；
  - TextArea/CodeEditor：`"scroll-bar"` / `"h-scroll-bar"`（D4 纳入）。
- **D4 纳入 TextArea/CodeEditor**：暴露 `scroll-bar`/`h-scroll-bar` GetPtr + 受管滚动条 + 内嵌部件声明；**同时彻底移除 TextArea/CodeEditor 既有宿主 `scrollbar-thickness`**（顶层属性公开方法/JSON/schema/C ABI/主题采集）。
- **彻底去掉宿主 `scrollbar-thickness` 全范围**：`include/PropertyNames.h` 移除 `kScrollbarThickness` 与 `kJsonScrollBarThickness` 两个同字符串常量（当前 803；本 CR -2 = 801；与 CR30001 +4 同批后最终 **805**）；TextArea/CodeEditor 移除公开 `setScrollBarThickness(float)`/`getScrollBarThickness()` 宿主属性入口（或降为 private/protected 内部状态辅助，不入公共头/属性表——本设计取**移除公开声明，仅保留私有内部辅助**）；`setFloatProperty/getFloatProperty("scrollbar-thickness")` 不再处理；`LayoutParser.cpp` 移除 TextArea/CodeEditor 顶层解析；`ThemeStyle.cpp` 数值显式采集列表移除该键；`part-types.json`/`declarative-ui.schema.json` 的 text-area/code-editor 顶层字段移除；独立 `ScrollBar` 的运行时 `scrollbar-thickness` 分支一并移除（独立条仅保留 `thickness` 外观厚度=rect 短边语义；受管内建条也仅用 `thickness`）。
- **受管滚动条唯一厚度入口**：`bar->SetFloat("thickness", v)`（GetPtr）与内嵌对象 `"thickness": v`；**不提供 `scrollbar-thickness` 别名**（`part-scroll-bar` 的 schema/part-types/include/propertyMap 均只列 `thickness` + 4 色）；宿主顶层 `scrollbar-thickness` 严格校验直接拒绝并提示改用内嵌 `scroll-bar.thickness`。
- **旧工程/旧布局兼容策略**：设计器/引擎均**不增加运行期迁移逻辑**、不保留宿主 `scrollbar-thickness` 兼容分支；strict 校验直接拒绝宿主 `scrollbar-thickness` 并提示迁移；上线/联调前由设计器一次性脚本 `Temp/migrate_scrollbar_thickness.py` 扫描本地 `.csd`（可选布局 JSON），把 TextArea/CodeEditor 顶层 `scrollbar-thickness` 迁移为节点内 `scroll-bar.thickness`（保留已有 `scroll-bar` 其它字段，已有冲突时报告跳过）；设计器运行时代码按新接口更新（独立条改 `thickness`，T/E 改内嵌部件声明；更新 `CanvasPane.cpp` 8 处旧调用与 auto=2 断言）。
- **D1–D7 最终决策**：D1 = 方案 B + D7（D4 纳入；不做 A/C 宿主属性）；D2 = ListView 默认厚度保留 14；D3 = 独立 `ScrollBar` 仅保留 `thickness`（外观=rect 短边），移除 `scrollbar-thickness` 键/分支（第九节彻底去掉宿主属性，取代“维持现状含旧分支”）；D4 = 纳入 TextArea/CodeEditor；D5 = 显式（embedded/GetPtr）> 主题槽，主题未声明不重置；D6 = 主题 class `treeview-scrollbar`/`listview-scrollbar`/`combobox-scrollbar`/`textarea-scrollbar`/`codeeditor-scrollbar`；D7 = 必选（含设计器通用内嵌部件行支持 `$ref:#/$defs/color` 颜色字段与过滤 `part-scroll-bar` 出组件部件目录）。
- **全量内嵌控件审计**：按评审要求新增 §2.5，覆盖全部内部 Button/Label/EditBox/Slider/Panel 等部件及归属 CR；不遗漏 ColorPicker 等缺口。

## 2. 全量滚动条相关控件审计（只读源码核对，2026-12-31）

### 2.1 全局检索结论

引擎内“滚动条”实现分为两类：
1. 通用 `ScrollBar`（`src/ScrollBar.cpp`、`include/ScrollBar.h`）及使用它的控件：独立 `ScrollBar`、`TreeView`、`ListView`、`ComboBox`、`TextArea`、`CodeEditor`；
2. `TabControl` 的**自绘悬浮溢出滚动条**（不使用 `ScrollBar` 控件实例，固定逻辑厚度 5px，仅页签条溢出且悬停/拖动时显示）。

其余控件（Panel/Label/Button/EditBox 文本输入区自身、Slider、ProgressBar、Splitter、ColorPicker 滑块、MenuPanel 等）不持有滚动条；`Slider::track-thickness`、`Splitter::thickness` 为各自部件厚度，不属于滚动条。设计器自建画布/属性动态条不是引擎控件，不在引擎改动范围。

### 2.2 逐控件审计表

| 控件/实例 | 创建与持有 | 当前厚度来源 | rect/布局更新 | 布局预留/裁剪/命中耦合 | 主题与属性通道 | GetPtr 句柄 | 当前缺陷/本次处理 |
|---|---|---|---|---|---|---|---|
| **独立 ScrollBar** | `ScrollBarBuilder`/`make_shared<ScrollBar>`（`LayoutParser.cpp:3321-3379`、`UICornerstoneAPI.cpp:3747-3755`） | `m_thickness` 默认 16 仅用于 `m_minThumbLength`；`thickness` 属性=改 rect 短边（`ScrollBar.cpp:426-434`）；`scrollbar-thickness` 属性当前仅改 `m_thickness`（`428,461`） | `setRect` 计算 track/thumb；`draw` 按 getDrawRect；无宿主覆盖 | 自身 rect 即全部布局；hit/drag 用自身 rect | 主题 `scroll-bar` 可作用（track/thumb*/thickness）；JSON schema 只有 `thickness` | 自身句柄即控件 | **本次移除 `scrollbar-thickness` 分支/常量**；保留 `thickness` 语义（外观=rect 短边）；`setThickness` 内部保留；文档/测试更新 |
| **TreeView 内建竖/横条** | `create()` 创建 `m_scrollBar`/`m_hScrollBar` 并 `addControl`（`TreeView.cpp:80-113`）；`draw()` 入口 `updateScrollBar()` 重算（`:455`） | 硬编码 `ConstDef::SCROLLBAR_WIDTH=16`（多处，见本表/§2.2 审计） | `updateScrollBar()` 双 pass 互斥布局（`:1416-1469`）；`draw()` 每帧调用覆盖外部 rect | 内容裁剪 `cr.width-=vSb/height-=hSb`（`:459-465`）；`hitTestRowInContent`/`calcContentWidth`/`getNodeRect`/`nodeLabelRect`/`ensureRowVisible`/行外命中均用常量 | 颜色可被 `scroll-bar` 主题应用到子 bar；原无宿主 `scrollbar-thickness`；主题 `scroll-bar { thickness }` 被常量覆盖 | **已有** `scroll-bar`/`h-scroll-bar`（`TreeView.cpp:1685-1686`） | 本次全部替换为 `getEffectiveScrollbarThickness()`；内嵌受管 + 设计 14 部件；主题 class `treeview-scrollbar` |
| **ListView 内建竖/横条** | `create()` 创建 `m_scrollBarV`/`m_scrollBarH` 并 `addControl`（`ListView.cpp:110-145`） | 硬编码 `kScrollbarW=14.0f`（`ListView.cpp:32`） | `updateScrollBars()` 只更 range/page/visibility/value（`:174-196`），**不更新 rect**；`rebuildLayout()`（`:198-216`）也不重设 | 内容区/表头/dataClip 未扣滚动条宽；`cellFullyVisible`（`:1574-1577`）与列宽命中（`:1652-1653`）扣常量 | 颜色可被主题；无 `scrollbar-thickness`；`updateScrollBars` 不覆盖 rect 与裁剪/命中不同步 | **无**滚动条 Ptr 键 | 本次 `getPtrProperty` 新增 `scroll-bar`/`h-scroll-bar`；默认保持 14；按定稿双 pass 互斥布局/裁剪/命中/rect 每次更新；内嵌受管 + 设计 14 部件；主题 class `listview-scrollbar` |
| **ComboBox 下拉竖条** | `create()` 创建 `m_popup` + `m_listPanel` + `m_scrollBar`（`ComboBox.cpp:50-100`）；popup 首次 `open()` 才挂 bench | 硬编码 `SCROLLBAR_WIDTH=16`（`:86-88,478-502,504-521`；`ComboBox.h:102`；文本裁剪 `:868-872`） | `openPopup()` 调 `rebuildPopupContent()` 重设 rect；`updateScrollBar()` 只更范围/可见 | 列表宽/bar 宽/文本双扣（保持现状） | 颜色仅 popup 挂 bench 后可可达；关闭期切主题不更新；原无 `scrollbar-thickness` | **已有** `list-scroll-bar`（`ComboBox.cpp:1102`） | 本次厚度动态 + 内嵌受管 + 设计 14 部件；修复首次打开前 `ownsControl` 弱引用归属；`applySubtree` 弹窗主题缓存戳；主题 class `combobox-scrollbar` |
| **TextArea 内建竖/横条** | 构造函数创建 `m_vScrollBar`/`m_hScrollBar`，`addControl`（`TextArea.cpp:24-65`） | 无独立成员；公开 `setScrollBarThickness`/`getScrollBarThickness`（`:1746-1763`）；JSON/C ABI 属性 `scrollbar-thickness`（`TextArea.cpp:1783,1800`；`LayoutParser.cpp:2477-2478`；`ThemeStyle.cpp:870`） | `updateVScrollBar()`/`updateHScrollBar()`（`:238-380`）按 `getThickness()` 设 rect；CR31001 补圆角内缩 | 文本可用区/裁剪/光标/滚动范围使用 thickness 预留；hit/drag 用 bar rect | 主题 `scroll-bar` 颜色可到子 bar；`scrollbar-thickness` 间接副作用；无 GetPtr | **现状无** `getPtrProperty`（设计器实测返回 0） | **本次（D4）**：移除宿主 `scrollbar-thickness`（公开方法/JSON/schema/C ABI/主题采集/常量）；暴露 `scroll-bar`/`h-scroll-bar` GetPtr；受管内嵌部件（`thickness`+4色）；`updateV/H` 与 CR31001 圆角流程合并；主题 class `textarea-scrollbar` |
| **CodeEditor 内建竖/横条** | 继承 TextArea 构造/属性；`updateVScrollBar()/updateHScrollBar()` 覆写（`CodeEditor.cpp:1518-1591`） | 同 TextArea（`CodeEditor.cpp:2302-2304,2316`；`LayoutParser.cpp:2553-2554`；`ThemeStyle.cpp:870`）；默认 `kDefaultScrollBarThickness=16`（`:22`） | 覆写 rect 考虑 `margin`/gutter；CR31001 补圆角内缩 | 文本视口/gutter/光标/命中/范围按 thickness 扣减 | 同 TextArea；无 GetPtr | **现状无** | 同 TextArea（D4 纳入）；含 margin/gutter 与 CR31001 圆角 max/min 合并；主题 class `codeeditor-scrollbar` |
| **TabControl 自绘悬浮滚动条** | 非 `ScrollBar` 实例；`TabControl.cpp` 内部几何 | 硬编码 `kTabScrollBarThickness=5.0f`（`TabControl.cpp:31-33`）；仅溢出 hover/drag 显示，不占布局 | 随页签栏 relayout 重建 | 5px 命中带优先；不预留布局 | 颜色 `tab-hover-background`/`tab-scrollbar-thumb-color`；与 `scroll-bar` 无关 | 无 | 非本次对象；CR20261223001/23003 契约保持；若未来统一另立项 |
| **设计器自建滚动条（非引擎）** | 画布/属性动态条等 | 设计器已统一 8px | - | - | - | - | 不在引擎仓库范围；引擎交付后设计器移除 TreeView 遮罩叠加兜底 |

### 2.3 审计小结（v2.5）

- 本次统一处理 **TreeView / ListView / ComboBox / TextArea / CodeEditor** 五个宿主的内建 `ScrollBar`（全部走内嵌受管 + GetPtr + 设计 14 部件声明）；独立 `ScrollBar` 仅保留 `thickness` 并移除 `scrollbar-thickness` 分支；TabControl 自绘条不变。
- **彻底移除宿主 `scrollbar-thickness`**：TreeView/ListView/ComboBox 不新增；TextArea/CodeEditor 既有实现/公开方法/JSON/schema/C ABI/主题采集全部移除；独立 ScrollBar 分支移除；`PropertyNames` 移除 `kScrollbarThickness`/`kJsonScrollBarThickness` 2 键（本批最终 805）。
- 内建条必须由宿主统一管理厚度与布局（受管回调重排）；不能仅靠改 `ScrollBar` 自身 rect。

### 2.4 设计 14 通用内嵌控件机制现状核对（v2.5 更新）

- **已实现机制**：`include/EmbeddedConfig.h`（`EmbeddedConfig`/`EmbeddedConfigStore`/`makeEmbeddedConfig`/`makeComponentPartConfig`/`EmbeddedDescriptorView`/`embeddedDescriptorSnapshot`）；`src/EmbeddedConfig.cpp` 静态 descriptor 表、通用 applier（`include/exclude/hostForwarded/propertyMap`、标量/颜色/字体/阴影/box-shadow/rect、`ThemeRuntime::recordExplicit*`）；`UIContext::registerEmbeddedConfig/applyEmbeddedConfigs/applyEmbeddedConfigTo`；`LayoutParser.cpp` 内 `static registerEmbeddedParts`（文件内静态自由函数）+ `ControlImpl::applyEmbeddedConfigs` 回放；`tools/LayoutValidator.cpp` 支持 `x-embedded-control` 元校验/part 递归校验/include 允许集；`docs/schema/part-types.json` + `PartTypeRegistry`。
- **当前 fixture 范围**：`src/EmbeddedConfig.cpp` descriptor 仅 WinFrame `title-label`/`close-button`、ConfirmPopup `confirm-button`、Dialog `confirm-button`/`cancel-button`（共 5）；Button/CheckBox `caption-label` 为 V1 路径（无 M2 descriptor）；`test/test_cr_embedded_v2.cpp` 的 `checkRegistrySchema()` 现为**单向**遍历 descriptor 快照核对 schema `x-embedded-control` 的 `schema/persist/lazy/include/exclude/hostForwarded/propertyMap`（不校验 `owned/serializable/handle/id` 与反向）。
- **当前缺口（本次补齐）**：`part-types.json` 无 `part-scroll-bar`，`PartTypeRegistry::controlTypeFromName` 无 `"ScrollBar"` 映射，`part-types.schema.json` 未声明 `controlType` 字段；五个宿主的滚动条无内嵌 descriptor/注解/parser 注册；ListView/T/E 无 GetPtr；ComboBox 首次打开前归属边缘；`ThemeRuntime::applySubtree`/`isApplyingThemeRule`/`setInternalExplicitColor`/`eraseExplicit`/`forEachThemeChild` 待统一实现（与 CR30003/CR30004 共享）。本次需新增 9 个滚动条 descriptor（TreeView 2、ListView 2、ComboBox 1、TextArea 2、CodeEditor 2），并移除 TextArea/CodeEditor 顶层旧字段/旧键。
- **现有 `x-embedded-control.schema` 命名**：Dialog/ConfirmPopup/WinFrame 使用控制 def 名 `label`/`button`；本次新增 part 专用 `$defs/part-scroll-bar`（详见 §5.4）；本批不重命名既有 `label`/`button`（避免既有 schema/descriptor/设计器兼容性风险）；统一命名/迁移登记后续 CR。

### 2.5 全量内嵌控件审计（2026-12-31，评审要求，覆盖全部宿主的内部部件）

| 宿主 | 内部控件（类型） | M2 descriptor | V1 schema `x-embedded-control` | GetPtr | 主题规则 | 显式部件对象 | 本批结论/归属 CR |
|---|---|---|---|---|---|---|---|
| **Button** | `caption-label`（Label） | 无 | 有（V1，schema `label`） | 有（`caption-label`） | `label` 规则经 V1 caption 应用 | V1（V1 配置对象） | 已有 V1 内嵌配置；**本批保持 V1，不迁移 M2/不统一**（保 79/79 基线/CheckBox 快照/设计器行）；M2/V1 双轨登记，未来迁移另立 CR；`checkRegistrySchema` 列 V1 例外清单 |
| **CheckBox** | `caption-label`（Label） | 无 | 有（V1，schema `label`） | 有（`caption-label`） | `label` 规则经 V1 caption 应用 | V1（V1 配置对象） | 同 Button：本批保持 V1，不迁 M2；双轨说明/后续 CR |
| **Dialog** | `confirm-button`、`cancel-button`（Button） | 有（2 项） | 有（M2 注解，schema `button`） | 有 | `button`/状态规则；显式优先测试 | 有（M2） | 既有 M2 fixture；本批保持并纳入双向/required snapshot 与共用 validator/designer 行机制 |
| **ConfirmPopup** | `confirm-button`（Button） | 有（1 项） | 有（M2 注解） | 有 | `button`/状态 | 有（M2） | 既有 M2 fixture；保持并纳入 snapshot；无 cancel-button |
| **WinFrame** | `title-label`（Label）、`close-button`（Button） | 有（2 项） | 有（M2 注解，schema `label`/`button`） | 有 | `label`/`button` + host 转发；显式优先 | 有（M2） | 既有 M2 fixture；保持并纳入 snapshot；核对 hostForwarded 与主题显式优先 |
| **WinFrame** | `title-bar`/`client-panel`（Panel） | 无 | 无 | 有（仅句柄） | 宿主属性 `win-frame-*`/`title-bar-bg` 等控制 | 无 | 本批不纳入内嵌部件（宿主属性已覆盖）；审计表列明，后续需求另立 CR |
| **ComboBox** | `list-scroll-bar`（ScrollBar） | **本批新增（1 项）** | **本批新增**（`part-scroll-bar`） | 已有（`list-scroll-bar`；修复首次打开前归属） | `scroll-bar`/`scroll-bar.combobox-scrollbar`（本批受管） | **本批新增**（仅 `thickness`+4色） | **纳入本 CR**；默认 16、单键 `thickness`、5 宿主之一；strict 正负例 |
| **ComboBox** | `list-panel`（ComboBoxListPanel） | 无 | 无 | 有（`list-panel`） | 宿主 `list-bg`/`list-border`（combo-box 规则转发） | 无 | 本批不纳入内嵌部件（自定义类型无 part 类型映射；宿主属性覆盖）；审计表列明，后续 CR |
| **TreeView** | `scroll-bar`、`h-scroll-bar`（ScrollBar） | **本批新增（2 项）** | **本批新增** | 有（原有两个键） | `scroll-bar`/`scroll-bar.treeview-scrollbar`（本批受管） | **本批新增**（主条 `thickness`+4色；横条 4色） | **纳入本 CR**；默认 16、双 pass 布局、8px；无宿主顶层 `scrollbar-thickness` |
| **ListView** | `scroll-bar`、`h-scroll-bar`（ScrollBar） | **本批新增（2 项）** | **本批新增** | **本批新增**（2 键） | `scroll-bar`/`scroll-bar.listview-scrollbar`（本批受管） | **本批新增**（主条 `thickness`+4色；横条 4色） | **纳入本 CR**；默认 14；双 pass 互斥布局/裁剪/rect 修复；无宿主顶层属性 |
| **TextArea** | `scroll-bar`、`h-scroll-bar`（ScrollBar） | **本批新增（2 项）** | **本批新增** | **本批新增**（2 键） | `scroll-bar`/`scroll-bar.textarea-scrollbar`（本批受管；原宿主属性移除） | **本批新增**（主条 `thickness`+4色；横条 4色） | **纳入本 CR D4**；默认 16；移除宿主 `scrollbar-thickness`/公开方法/解析/schema/part-types/采集；与 CR31001 合并 updateV/H 圆角流程 |
| **CodeEditor** | `scroll-bar`、`h-scroll-bar`（ScrollBar） | **本批新增（2 项）** | **本批新增** | **本批新增**（2 键，继承） | `scroll-bar`/`scroll-bar.codeeditor-scrollbar`（本批受管；原宿主属性移除） | **本批新增**（主条 `thickness`+4色；横条 4色） | **纳入本 CR D4**；默认 16；margin/gutter + CR31001；移除宿主旧属性；同 TextArea |
| **ColorPicker** | 弹窗内 `confirm-button`/`cancel-button`（Button）、`hex-input`（EditBox）、`#`/`R/G/B/A` Label、`preview-swatch`/`preset`（Panel/PresetCell）、4×`Slider`；关闭态 swatch/Label | 无 | 无 | 无 | `label`/`button`/`edit-box`/`slider`/`dialog`（CR30003 惰性构建/重建/切换主题） | 无 | **最大缺口，本批不纳入逐实例内嵌部件**：CR30003 先保证自动主题可达；范围大（懒构建/重建/句柄生命周期/descriptor 回放/设计器行）→ 登记后续独立 CR（建议编号待立项）；用户手册/CR30003 §9 注明“仅主题、不支持显式部件” |
| **Slider** | `m_valueLabel`（Label，`themeEligible=false`） | 无 | 无 | 无 | `slider` 规则的 `label` 经 Slider 转发同步；Label 本体不主题遍历 | 无 | 本批不纳入（宿主 `label`/字体/`label-format` 属性完整控制）；文档说明 |
| **ProgressBar** | `m_textLabel`（Label，`themeEligible=false`） | 无 | 无 | 无 | 宿主字体/文本色/对齐属性控制 | 无 | 本批不纳入（宿主属性完整控制）；文档说明 |
| **MenuBar / MenuPanel / MenuItem** | 逻辑 items/子菜单（MenuPanel/MenuItem）、`leadingControl`（可插入子控件） | 无 | 无 | 有（item-leading 相关既有 GetPtr） | CR30004 菜单感知遍历/递归传播覆盖；leadingControl 主题可达 | 无 | 非设计 14 宿主内嵌部件，不纳入；由 CR30004 主题体系负责（leadingControl 主题可达性见 CR30004 §4.1） |
| **NumericUpDown** | 无（箭头自绘） | 无 | 无 | 无（无内部部件） | 7 色显式属性主题化（CR30001） | 无（无内部部件） | 不属内嵌审计；归属 CR30001 |
| **TabControl** | 无内部控件（页签自绘；leading/trailing 为宿主提供控件） | 无 | 无 | 无 | 自绘页签颜色（CR20261223003）；5px 自绘滚动条独立 | 无 | 注明自绘；5px 自绘滚动条不在 CR30002 审计目标 |
| **Splitter** | linked controls（宿主控件引用） | 无 | 无 | 有（linked 只读指针） | 无（非视觉内部件） | 无 | 不纳入（参考指针非内部样式控件）；审计表列明 |

审计结论补充：

- **命名/注册**：现有 M2 fixture 保留 `label`/`button` schema 名；新增 `part-scroll-bar` 为 part 专用 `$defs`（避免污染独立 `$defs/scroll-bar`），注册到 `part-types.json` 与 `PartTypeRegistry`（`ScrollBar` 映射）；`checkRegistrySchema()` 扩展为双向/required 检查（M2 descriptors ↔ schema annotations），V1 `caption-label` 另列例外清单不进 M2 snapshot；设计器按 `x-embedded-control` 通用行支持（含 `$ref:#/$defs/color` 字段）并过滤 `part-scroll-bar` 不出现在组件部件字段/类型目录（`child:true` 副作用见 §5.4）。
- **Button/CheckBox `caption-label`**：保留 V1 不迁移，M2 generic applier 不接管；后续若统一另立 CR（避免与现有 `LabelBuilder`/CheckBox 快照/79/79 基线冲突）。
- **ColorPicker**：本批仅主题（CR30003）；内部逐实例部件留作后续独立 CR，已在审计表、CR30003 §3.2/§9 与用户手册说明，不遗漏。

## 3. 目标与非目标

### 3.1 目标

- TreeView/ListView/ComboBox/TextArea/CodeEditor 五个宿主的内建滚动条厚度统一经内嵌受管 `ScrollBar` 配置（默认 TreeView 16、ListView 14、ComboBox 16、TextArea/CodeEditor 16；保留旧默认零回归）；
- 布局 JSON 通过设计 14 `x-embedded-control` 命名部件对象（`scroll-bar`/`h-scroll-bar`/`list-scroll-bar`）声明 `thickness` 与颜色；严格校验（`validate_layout --strict`）校验；旧宿主 `scrollbar-thickness` 严格拒绝并提示迁移；
- GetPtr 暴露全部五宿主内建条（TreeView/ComboBox 现有键；ListView/TextArea/CodeEditor 新增 `scroll-bar`/`h-scroll-bar`）；GetPtr `SetFloat("thickness")/GetFloat("thickness")` + `SetColor(track/thumb*)` 与 embedded 部件显式值一致；主题 `scroll-bar { thickness/颜色 }` 及 D6 class 生效；显式（embedded/GetPtr）> 主题槽；主题重放后保持；
- 移除宿主 `scrollbar-thickness`：`PropertyNames` 删除 `kScrollbarThickness`/`kJsonScrollBarThickness`（本批最终 805）；TextArea/CodeEditor 移除公开 `setScrollBarThickness/getScrollBarThickness` 与属性/解析/schema/part-types/主题采集；独立 ScrollBar 移除 `scrollbar-thickness` 分支，仅保留 `thickness`；`part-scroll-bar` 字段仅 `thickness` + 4 色；
- 与 CR31001 合并 TextArea/CodeEditor `updateV/H` 圆角/厚度流程（有效厚度 `sb=getEffectiveScrollbarThickness()` → 圆角 inset → 隐藏/重算 → setRect/setThickness；`applyScrollbarThickness` 触发 updateV/H；`syncCornerScrollBarInsets` 使用有效厚度）；测试/像素覆盖五控件、三后端六组合、旧布局严格拒绝提示与迁移脚本说明；
- 新增全量内嵌控件审计表（§2.5）并明确 Button/CheckBox V1、ColorPicker 等边界；设计器侧部件行/过滤/迁移脚本协同。

### 3.2 非目标

- 不新增 C ABI/Binding 函数形态；不新增 `PropertyNames` 键；**本 CR 主动移除 2 个旧键**（`kScrollbarThickness`/`kJsonScrollBarThickness`）并移除 TextArea/CodeEditor 公开厚度方法/宿主属性入口（破坏性变更按设计器最终决策执行；提供一次性迁移脚本与严格拒绝提示，不保留运行期兼容分支）；
- 不改 `TabControl` 自绘滚动条/5px 悬浮条；不改 ColorPicker 内部逐实例内嵌部件（本批仅主题，后续 CR）；不迁移 Button/CheckBox `caption-label` V1 路径；不新增 WinFrame title-bar/client-panel/ComboBox list-panel/Slider/ProgressBar 的内嵌部件（审计表说明）；
- 不改变独立 `ScrollBar` 的 `thickness` 外观语义（仅移除 `scrollbar-thickness` 别名/分支）；不重命名现有 `x-embedded-control` 的 `label`/`button` schema；
- 不改变设计 14 M2 所有权/回放契约（复用 `ownership:"host"`、`apply:"after-create"`、`owned:true`、`lazy:true`、`serializable:true`）；不扩展任意外壳/子树路径；不引入运行期旧布局迁移逻辑；
- 不修改设计器仓库（schema 注解供读取；设计器部件行/过滤/迁移脚本/设计 14 文档更新由设计器会话协同）。

## 4. 最终方案：方案 B + D7 + D4（取消宿主属性）

### 4.1 方案选择与不采用项

- 采用**方案 B（GetPtr 内嵌受管滚动条）+ 设计 14 通用内嵌部件声明式配置（D7 必选）+ D4 纳入 TextArea/CodeEditor**；
- 不采用方案 A/C 的宿主顶层 `scrollbar-thickness` 属性/JSON 顶层字段/主题控件规则/C ABI 宿主 `SetFloat`；不采用任何宿主 `scrollbar-thickness` 兼容入口（TextArea/CodeEditor 既有入口同步移除）；不采用 `part-scroll-bar` 的双厚度别名（仅 `thickness`）；
- 原“方案 C + D7 顶层宿主属性 vs embedded 重放反转”阻塞因取消全部宿主顶层属性而**消除**（不再存在顶层宿主显式键与 bar 显式键在 `replayExplicit` 的父子竞争）；TextArea/CodeEditor 既有宿主顶层也已移除，同样无冲突。只需保证 `part-scroll-bar` 单一规范键 `thickness`。

### 4.2 布局 JSON 声明式语法（唯一入口：宿主节点内嵌部件对象）

示例：

```json
{ "type": "tree-view", "rect": {"x":0,"y":0,"w":240,"h":320},
  "scroll-bar": { "thickness": 8, "track": "#1F242CFF", "thumb": "#6B7686FF",
                  "thumb-hover": "#8FA3BCFF", "thumb-pressed": "#4C8DFFFF" },
  "h-scroll-bar": { "track": "#1F242CFF", "thumb": "#6B7686FF" } }
```

- TreeView/ListView：`"scroll-bar"`（主/竖条，`thickness` + 4 色）、`"h-scroll-bar"`（横条，仅 4 色）；
- ComboBox：`"list-scroll-bar"`（`thickness` + 4 色）；
- TextArea/CodeEditor：`"scroll-bar"`（主/竖条，`thickness` + 4 色）、`"h-scroll-bar"`（仅 4 色）；
- 允许字段固定：主句柄 `include:["thickness","track","thumb","thumb-hover","thumb-pressed"]`；横条 `include:["track","thumb","thumb-hover","thumb-pressed"]`；**无 `scrollbar-thickness` 别名**；`rect`/`visible`/`orientation`/`value`/`range`/`page-size`/`step-size`/`events`/`classes`/`enabled`/`type`/`id` 等 exclude；宿主节点顶层 `scrollbar-thickness` 字段不存在（schema `additionalProperties:false` + validator 专项错误提示“已移除，请改用内嵌 scroll-bar.thickness”；运行期 LayoutParser 不解析该键，容错加载忽略并警告）；
- TextArea/CodeEditor 宿主节点同时移除顶层 `scrollbar-thickness`；旧布局需由一次性迁移脚本转换为 `"scroll-bar": {"thickness": ...}`（保留已有 `scroll-bar` 其它字段，冲突报告跳过），引擎/设计器运行时不做迁移；
- strict validator 复用 `validateEmbeddedDescriptor`/`validateEmbeddedPart` 校验 part 对象字段/类型/include；新增正负例 layout/ctest。

### 4.3 主题、GetPtr、设计器部件行与入口

- **主题**：`scroll-bar { thickness: 8 }` 作用于全部内建条（经受管回调宿主）；按宿主类型用 D6 class（`scroll-bar.treeview-scrollbar`/`scroll-bar.listview-scrollbar`/`scroll-bar.combobox-scrollbar`/`scroll-bar.textarea-scrollbar`/`scroll-bar.codeeditor-scrollbar`）；**不再提供 `tree-view/list-view/combo-box { scrollbar-thickness }` 控件主题规则入口**；主题 `scrollbar-thickness` 键随常量移除不再被识别（未知/无效）；主题切换经 `recordExplicit*`/`replayExplicit` 保留显式 embedded/GetPtr 值；
- **GetPtr**：TreeView（现有 `scroll-bar`/`h-scroll-bar`）、ComboBox（现有 `list-scroll-bar`）、ListView（新增 `scroll-bar`/`h-scroll-bar`）、TextArea/CodeEditor（新增 `scroll-bar`/`h-scroll-bar`）；对 bar 调用 `SetFloat("thickness", 8)` 回调宿主重排；`SetColor("track"/"thumb"/"thumb-hover"/"thumb-pressed", ...)` 直写并显式记录；`getFloatProperty("thickness")` 返回生效厚度；无 `scrollbar-thickness` 键；
- **设计器属性面板**：按设计 14 §3.5 依 `x-embedded-control` 自动生成“内嵌滚动条”部件行（主条厚度+4 色、横条 4 色；颜色字段需设计器通用内嵌行支持 `$ref:#/$defs/color`）；持久化到宿主 `extended[persist]` 并导出为同对象；`part-scroll-bar` 不出现在组件部件字段/类型目录（设计器按 schema 过滤；见 §5.4）；T/E 属性面板不出现顶层 `scrollbar-thickness` 重复行（该属性已移除）；CR 验收改为“布局内嵌部件/属性面板部件行/GetPtr/主题”；
- **兼容/迁移**：旧宿主 `scrollbar-thickness` 严格拒绝并提示改用 `scroll-bar.thickness`；设计器一次性脚本 `Temp/migrate_scrollbar_thickness.py` 负责本地 `.csd` 扫描迁移（不进入引擎/设计器运行时）；文档明确破坏性变更与迁移步骤。

### 4.4 优先级与边界（定稿）

- 显式值（布局 embedded 对象 `thickness`/颜色、GetPtr `SetFloat("thickness")`/`SetColor`，后写覆盖前写）> 主题规则槽（`scroll-bar { thickness }` / class 规则）；主题未声明不重置上次主题槽值（沿用 ThemeRuntime 语义）；
- 宿主内无顶层 `scrollbar-thickness` 显式键，因此不存在“顶层宿主 vs embedded”父/子重放竞争；embedded/GetPtr 显式记录在 bar（`m_explicit[bar]["thickness"]`/颜色），主题 `replayExplicit(bar)` 时 `fromTheme=false` 经受管回调写宿主显式槽，主题规则期间 `isApplyingThemeRule()==true` 写主题槽；`ApplyTheme`/`SetThemeVariant`/`RefreshResponsiveTheme` 后生效值保持显式；
- 横条 `h-scroll-bar` 不含厚度字段，宿主厚度统一由主句柄 `scroll-bar`/`list-scroll-bar` 声明；多 part 不同厚度不出现；`thickness` 非法（NaN/Inf/<=0）忽略保持旧值、下限 `kMinScrollbarThickness=1.0f`；生效值 clamp 到控件短边；
- 独立 `ScrollBar`：只支持 `thickness`（外观=rect 短边，JSON `parseScrollBar`/`setFloatProperty("thickness")` 既有语义保持）；`scrollbar-thickness` 键/分支/文档移除；
- TextArea/CodeEditor：嵌入 `scroll-bar.thickness`/GetPtr 写受管厚度；`updateV/H` 合并 CR31001 圆角流程；主题 `scroll-bar` 及 class；无宿主顶层属性；公开 `setScrollBarThickness/getScrollBarThickness` 移除；
- ComboBox：首次打开前 `m_scrollBar` 经 C++ 路径可解析应用；外部 GetPtr 归属用弱引用登记修复；popup 主题缓存戳+`applySubtree`；打开/重建保持显式值；
- 严格拒绝：宿主 `scrollbar-thickness`（所有控件/独立条）与 part 内 `scrollbar-thickness`、横条 `thickness`、未知字段均由 strict 拒绝；validator 对宿主旧键给出迁移提示（非 strict 运行期忽略并 warn）。

### 4.5 设计器评审 D1–D7 决策落地

| 决策 | 设计器最终决定 | 设计落地 |
|---|---|---|
| D1 | 方案 B + D7（不做 A/C 宿主属性） | §4.1–4.4、§5.4；无宿主顶层属性/额外 C ABI 入口 |
| D2 | ListView 默认 14 | `getEffectiveScrollbarThickness` 默认 14；8px 由 embedded/theme 显式 |
| D3 | 独立 ScrollBar 仅保留 `thickness`（移除 `scrollbar-thickness` 分支/常量） | §5.5；`PropertyNames` 移除 2 键 |
| D4 | 纳入 TextArea/CodeEditor | §5.1/5.2/5.5/5.6；GetPtr/embedded/移除旧宿主属性/主题 class |
| D5 | 显式（embedded/GetPtr）> 主题槽；主题未声明不重置 | §5.2；无顶层宿主显式键冲突 |
| D6 | 主题 class 同意（含 T/E 两 class） | `ScrollBarThemeClasses` 常量；§5.2 |
| D7 | 必选纳入设计 14 fixture + 设计器行/过滤 | §5.4、§2.5、设计器协同说明 |

## 5. 方案实施要点

### 5.1 宿主厚度内部状态与布局（无宿主属性入口）

- 五宿主新增内部厚度状态（不暴露宿主 `scrollbar-thickness` 属性/公开 setter/getter）：TreeView 默认 16、ListView 默认 14、ComboBox 默认 16、TextArea/CodeEditor 默认 16；私有 `applyScrollbarThickness(float v, bool fromTheme)` 写入显式/主题双槽（显式：embedded/GetPtr；主题：主题规则）；`getEffectiveScrollbarThickness()` = `clamp(有效槽值, kMinScrollbarThickness=1.0f, max(1.0f, min(m_rect.width,m_rect.height)))` 作为布局/rect/裁剪/命中/bar thickness 的唯一 `sb`；非法（NaN/Inf/<=0）忽略并保持旧值（返回失败）；内部测试/friend 可读存储值/槽状态（不新增公共 API）；`PropertyNames::kScrollbarThickness`/`kJsonScrollBarThickness` 已移除；
- **TreeView**：全部 `ConstDef::SCROLLBAR_WIDTH` 替换为 `sb=getEffectiveScrollbarThickness()`（创建/布局/裁剪/`calcContentWidth`/`getNodeRect`/`nodeLabelRect`/`hitTestRowInContent`/`ensureRowVisible`/行命中/滚动条 rect）；`updateScrollBar()` 双 pass 互斥保留，rect/pageSize/range 用同一 `sb`；厚度变化 `updateScrollBar()`+重绘；
- **ListView（定稿口径）**：默认 `sb=14`；`kScrollbarW` 全替换为 `sb`；双 pass 互斥：
  1) `dataY=(multi?m_headerHeight:0)`、`dataHFull=max(0,viewH-dataY)`；`vVis/hVis` 迭代固定点：`hVis=totalContentWidth()>max(0,viewW-(vVis?sb:0))`、`vVis=rowCount*rowHeight>max(0,dataHFull-(hVis?sb:0))`；
  2) `vAreaH=max(0,dataHFull-(hVis?sb:0))`、`hAreaW=max(0,viewW-(vVis?sb:0))`；
  3) `rangeV=max(0,rowCount*rowHeight-vAreaH)`、`pageSizeV=vAreaH`；`rangeH=max(0,totalContentWidth()-hAreaW)`、`pageSizeH=hAreaW`；
  4) rect 每次 `updateScrollBars()/rebuildLayout()/resize/厚度变更` 重设：竖 `{viewW-sb,0,sb,max(0,viewH-(hVis?sb:0))}`、横 `{0,viewH-sb,max(0,viewW-(vVis?sb:0)),sb}`；隐藏条仍更新 rect 不绘制/不命中；
  5) `headerClip=[ox,oy,dr.width-(vVis?sb*sx:0),headerScreenH]`、`dataClip=[ox,oy+headerScreenH,dr.width-(vVis?sb*sx:0),max(0,dr.height-headerScreenH-(hVis?sb*sy:0))]`；表头/数据/网格/行子控件/编辑框均在裁剪内绘制；
  6) `cellFullyVisible` 用 `availW=viewW-(vVis?sb:0)`/`availH=viewH-(hVis?sb:0)`；`hitTestColumnDivider` `contentRight=viewW-(vVis?sb:0)`；`ensureRowVisible()` 用 `vAreaH`；滚轮直接取 `m_scrollBarV/H->getMaxValue()`（与 `rangeV/rangeH` 同一口径，双条同显扣除对向有效厚度 `sb`）；行子控件可见性同口径：越出数据视口或与右/下滚动条带相交时整体隐藏（对滚动条带非裁剪），不参与命中交互；跨表头边界项由数据区裁剪显示；
  7) 单条滚动条默认 14px 的 rect 与旧版相同（补齐 resize 后 rect 更新）；双条同显改互斥布局/视口扣对向厚度/范围页大小调整（必要修正，更新既有基线测试）；
- **ComboBox**：`getScrollBarWidth()` 返回 `sb`；create/rebuildPopupContent/文本裁剪用 `sb`；`updateScrollBar()` 保持范围/可见/值；打开/重建按新厚度布局；list panel 宽度/bar 宽/文本双扣保持默认行为只变量化；不重建 bar；
- 所有内建 `ScrollBar` 宿主同步 `setThickness(sb)`，宿主每次布局使用 `sb`，不重建对象（句柄稳定）；
- **TextArea/CodeEditor**：默认 `sb=16`；`updateVScrollBar()/updateHScrollBar()` 与 CR31001 统一流程：`sb=getEffectiveScrollbarThickness()` → 基底线（TextArea 外矩形无 margin；CodeEditor margin/gutter）→ CR31001 圆角 `R/scaleX, R/scaleY` 内缩 → 长度/可见性（长度<=0 或厚度<=0 隐藏并清偏移/重算对向条，单调隐藏不重显到越角）→ `setRect` + `setThickness(sb)`；文本可用区/裁剪/光标/gutter/滚动范围仍按有效厚度预留；`applyScrollbarThickness` 触发 updateV/H；CR31001 `setFloatProperty(kCornerRadius)` 刷新与 `syncCornerScrollBarInsets` 使用当前有效厚度；`flushScaleLayout`/`ceFlushLayoutDirty` 后统一 sync；具体几何细节见 CR31001 v1.6 文档。

### 5.2 内建 `ScrollBar` embedded 受管模式、显式/主题双槽与句柄

- `include/ScrollBar.h`/`src/ScrollBar.cpp` 新增私有 `bool m_ownerManaged=false; std::function<void(float,bool fromTheme)> m_onThicknessRequest;` 及 `setOwnerManaged(bool)`/`setOnThicknessRequest(...)`；不改 C ABI/Binding 函数形态；
- **生效属性（唯一厚度键 `thickness`）**：
  - 非受管（独立 `ScrollBar`）：保持现状 `thickness` 改 rect 短边（JSON/属性）；`setThickness` 内部最小滑块长；**移除 `scrollbar-thickness` 分支**（`setFloatProperty/getFloatProperty` 不再识别该键；常量已删）；
  - 受管（内建条）：`setFloatProperty("thickness", v)` 不直接改 rect：非法忽略返回 0；`fromTheme = ctx && ctx->themeRuntime && ctx->themeRuntime->isApplyingThemeRule()`；调用 `m_onThicknessRequest(v, fromTheme)` → 宿主 `applyScrollbarThickness(v, fromTheme)` 更新对应槽并重排；同步两条 bar 的 `setThickness(sb)` + rect；`getFloatProperty("thickness")` 返回 rect 短边（生效值 `sb`）；宿主内部存储值/生效值定义遵循 §5.1；不再支持 `getFloatProperty("scrollbar-thickness")`；
  - 颜色 `track`/`thumb`/`thumb-hover`/`thumb-pressed` 直接写入并记录显式（`recordExplicitColor`）；独立条同样颜色直写；
  - 受管回调/主题显式双槽：
    1) 宿主持有显式槽（`ExplicitSet/Explicit`）与主题槽（`ThemeSet/Theme`）；`applyScrollbarThickness(v, fromTheme)` 校验合法后写对应槽，若生效厚度变化同步 bar thickness/rect 并重排；显式槽 > 主题槽；主题未声明不重置主题槽；
    2) `ThemeRuntime::isApplyingThemeRule()`（内部计数/RAII：仅 `applyOne` 应用规则声明 `applyValue` 期间 true，`replayExplicit` 期间 false；`applyAll`/`applySubtree`/`applyControl` 共用）；
    3) 显式来源：布局 embedded 部件应用（`applyObject`→`setFloatProperty("thickness",v)`，外层非主题规则）、GetPtr `SetFloat("thickness")`/`SetColor`（非主题规则）→ 显式槽；主题 `scroll-bar { thickness }` / class 规则 → 主题槽；`replayExplicit` 在规则之后重放 bar 显式 `thickness`/颜色（`fromTheme=false`）→ 显式槽，故 `ApplyTheme`/`SetThemeVariant`/`RefreshResponsiveTheme` 后显式保持；**无宿主顶层 `scrollbar-thickness` 显式键，无父子重放反转**；
    4) embedded 部件应用由 `applyObject` 记录 `recordExplicitNumber(ctx, bar, "thickness", v)` + `recordExplicitColor`；无 `scrollbar-thickness` 字段/记录；主题应用期间不调用 `applyEmbeddedConfigs`，回放显式从 bar 经回调 `fromTheme=false` 写入显式槽；
- **句柄暴露与归属**：
  - TreeView 现有 `scroll-bar`/`h-scroll-bar` 保留；ListView 新增 `getPtrProperty` `scroll-bar`（`m_scrollBarV`）/`h-scroll-bar`（`m_scrollBarH`）；ComboBox 现有 `list-scroll-bar` 保留并修复首次打开前 `ownsControl`：create 后将 `m_popup`/`m_scrollBar` 以弱引用登记到实例归属集合（`UIContext` 内部弱引用列表或等价，查询时检查 `weak_ptr::lock()==target`，控件销毁自动失效，不延长生命周期；不暴露公共行为）；TextArea/CodeEditor 新增 `getPtrProperty` 暴露 `scroll-bar`（`m_vScrollBar`）/`h-scroll-bar`（`m_hScrollBar`），两内建条构造时已 `addControl` 属宿主子树，`ownsControl` 自然为 true（无需额外补丁）；句柄借用生命周期与宿主一致、不重建对象；
  - 受管设置：各宿主在创建/构造内建条后 `setOwnerManaged(true)` + `setOnThicknessRequest` 回调到宿主 `applyScrollbarThickness(v, fromTheme)`；TextArea/CodeEditor 构造函数即可设置；
  - 主题 class（D6）：创建内建条时附加常量 class：`ScrollBarThemeClasses::TreeView="treeview-scrollbar"`、`ListView="listview-scrollbar"`、`ComboBox="combobox-scrollbar"`、`TextArea="textarea-scrollbar"`、`CodeEditor="codeeditor-scrollbar"`（内部共享头/匿名命名空间常量，禁止裸字面量）；独立 `ScrollBar` 不加 class，保持 `scroll-bar` 通配兼容；主题写 `scroll-bar.treeview-scrollbar { ... }` 等可区分宿主类型；
- **ComboBox 弹窗主题与厚度**：缓存戳（runtime 指针、`generation()`、`getActiveMedia()`、`getVariant()`、applied）；`openPopup()` 在 `rebuildPopupContent()` 前首次/缓存戳变化调用 `ThemeRuntime::applySubtree(m_popup.get())`，顺序先 `applySubtree` 再 `rebuildPopupContent()`；`RefreshResponsiveTheme` 不递增 generation（`ThemeStyle.cpp:1134-1143`），必须比较 activeMedia/runtime；关闭期切主题打开后重同步；打开期切主题由 bench 遍历（含显式 replay）覆盖；`rebuildPopupContent` 用 `sb` 重设 rect；
- **严格拒绝与提示**：`tools/LayoutValidator.cpp` / schema：移除五宿主与 `part-scroll-bar` 的 `scrollbar-thickness` 字段；对 `scrollbar-thickness` 在五宿主顶层或内嵌 part 中出现时 strict 报错并提示“scrollbar-thickness 已移除，请改用内嵌 scroll-bar.thickness（或 GetPtr SetFloat("thickness")）”；独立 `scroll-bar` 的 `scrollbar-thickness` 也 strict 拒绝；运行期 `LayoutParser` 不解析/不处理该键（非 strict 忽略并 warn 一次）；测试正负例覆盖。

### 5.3 共享 ThemeRuntime 能力（与 CR30003/30004 统一）

- 同一份 `src/ThemeStyle.cpp` 实现：`applySubtree(Control*)`/`applySubtree(Control*, active)`、`isApplyingThemeRule()`、`setInternalExplicitColor`/`eraseExplicit`、菜单感知 `forEachThemeChild`；统一 visited 去重、`clearThemeShadowStates`、CSS 集合隔离/保存恢复、`applyOne`/`replayExplicit` 顺序、active 条件；CR30002/30003/30004 不各自复制不同实现；
- `applySet` 父先子后顺序保持不变；本 CR 不再依赖“控件规则 vs scroll-bar 规则”冲突顺序（无 `tree-view { scrollbar-thickness }` 控件主题入口）；主题 `scroll-bar` 规则通过 bar 受管回调生效；`applySubtree` 用于 ComboBox popup 首开/切主题；`isApplyingThemeRule` 供受管回调区分 explicit/theme；
- 显式重放：`replayExplicit(bar)` 重放 embedded/GetPtr 的 `thickness`/颜色时 `fromTheme=false` 写宿主显式槽；无宿主顶层显式键，无重放反转。

### 5.4 设计 14 内嵌部件实现要点（D7 必选）

1. **Part 类型与字段注册表** `docs/schema/part-types.json`：
   - 新增 `"schema":"part-scroll-bar"`、`"controlType":"ScrollBar"`、`root:false`、**`child:true`**（`PartTypeRegistry::parseRegistry` 硬校验非 root 必须 child；`child:true` 使该 schema 在注册表层面对组件模板直接子 part 可见——`ComponentValidation.cpp`/`LayoutParser.cpp`/`ComponentPackageStore.cpp` 及设计器 `CanvasPane` 按 child 过滤；因 `part-scroll-bar` 与控件 token `scroll-bar` 不同正常不命中；**设计器侧按 schema 过滤 `part-scroll-bar` 不出现在组件部件字段/类型目录**；引擎如需彻底禁止另立规则，本 CR 不改 M2 契约）、`propertyMap:true`；fields **仅** `thickness`（`type:"number"`）、`track`/`thumb`/`thumb-hover`/`thumb-pressed`（`typeRef:"#/$defs/color"`）；**无 `scrollbar-thickness`**；
   - 从 `part-types.json` 的 `text-area`/`code-editor` 叶字段中移除 `scrollbar-thickness`（保留其余字段）；`tools` 构建目录同步最新表；`src/PartTypeRegistry.cpp` `controlTypeFromName` 增加 `ScrollBar` 映射；`docs/schema/part-types.schema.json` 补 `controlType` 属性/约束（含 `ScrollBar`）并对齐 required/additionalProperties；CMake 重新 configure 生成 `PartTypeRegistryData.generated.h`；`PartTypeRegistry::selfCheck()` 通过。
2. **Schema 注解** `docs/schema/declarative-ui.schema.json`：
   - 新增 `$defs/part-scroll-bar`：`type:"object"`，`properties`：`thickness` number `minimum:1`（与 §5.1 `kMinScrollbarThickness=1.0f` 一致），`track`/`thumb`/`thumb-hover`/`thumb-pressed` `$ref:"#/$defs/color"`；`additionalProperties:false`；专用 part def 避免污染独立 `$defs/scroll-bar`（后者含 `type` const/`common`/`colors-bg`、无顶层 track/thumb）；命名沿用 part 专用 def 约定（不宣称沿用既有引擎 `label`/`button` 复用命名；既有 fixture 不改名）；
   - 宿主 schema：
     - `tree-view`/`list-view`：新增 `scroll-bar`/`h-scroll-bar` object 字段；
     - `combo-box`：新增 `list-scroll-bar`；
     - `text-area`/`code-editor`：新增 `scroll-bar`/`h-scroll-bar`，并**移除顶层 `scrollbar-thickness` 字段**（原 `minimum` 字段删除）；
     - 每个字段 `x-embedded-control`：`schema:"part-scroll-bar"`、`handle`/`persist`=键名、`group:"内嵌滚动条"`、`ownership:"host"`、`apply:"after-create"`、`lazy:true`、`owned:true`、`serializable:true`；主句柄（`scroll-bar`/`list-scroll-bar`）`include:["thickness","track","thumb","thumb-hover","thumb-pressed"]`；`h-scroll-bar` `include:["track","thumb","thumb-hover","thumb-pressed"]`（无 thickness）；`exclude` 显式列 `events`/`rect`/`visible`/`orientation`/`value`/`range`/`page-size`/`step-size`/`enabled`/`type`/`id`/`classes`/`scrollbar-thickness`；`hostForwarded:[]`、`propertyMap:{}`；数组顺序与 C++ descriptor 完全一致；
     - 宿主 `additionalProperties:false` 需列新部件字段；TextArea/CodeEditor 顶层 `scrollbar-thickness` 从 schema 删除；独立 `scroll-bar` schema 不新增 `scrollbar-thickness`（仅 `thickness`）；
   - Validator：`validateEmbeddedDescriptor`/`validateEmbeddedPart` 校验 `$defs/part-scroll-bar` 字段/类型/include/未知字段；新增对宿主/part/独立条出现 `scrollbar-thickness` 的 strict 专项错误+迁移提示；新增正例 layout（五宿主 embedded 部件，含竖/横/ComboBox/T/E）与负例（宿主顶层 scrollbar-thickness、part 内 scrollbar-thickness、h-scroll-bar.thickness、thickness 类型错/0、未列入 include 的 rect/orientation/value、未知字段、颜色非法）并注册 tools ctest。
3. **C++ descriptor registry** `src/EmbeddedConfig.cpp`：
   - `descriptors()` 静态表新增：TreeView `scroll-bar`/`h-scroll-bar`、ListView `scroll-bar`/`h-scroll-bar`、ComboBox `list-scroll-bar`、TextArea `scroll-bar`/`h-scroll-bar`、CodeEditor `scroll-bar`/`h-scroll-bar`（共 9 项；与既有 5 项合计 14）；每项 `schema="part-scroll-bar"`、`persist=key`、`include/exclude/hostForwarded/propertyMap/lazy` 与 schema 注解一致（顺序一致，无 scrollbar-thickness）；`hostName()` 补充 `tree-view`/`list-view`/`combo-box`/`text-area`/`code-editor`；
   - 通用 `applyObject` 已支持数字标量（`thickness` → `setFloatProperty` + `recordExplicitNumber`）与 `typeRef:"#/$defs/color"` 颜色（`track` 等 → `setColorProperty` + `recordExplicitColor`）；只需 `thickness` 单一规范键，无别名歧义；
   - `test/test_cr_embedded_v2.cpp` `checkRegistrySchema()` 扩展：现有单向核对 + 反向/required 检查（M2 descriptors ↔ schema 注解；V1 `caption-label` 列例外清单不混入 M2 snapshot）；`embeddedDescriptorSnapshot` 覆盖新 9 项；如有旧数量断言同步更新。
4. **Parser 注册与回放** `src/LayoutParser.cpp`：
   - `parseTreeView`/`parseListView`/`parseComboBox`/`parseTextArea`/`parseCodeEditor` 在宿主字段解析后、`create()` 前调用文件内静态 `registerEmbeddedParts(host, j, ControlType::..., {keys})`；各宿主 `create()` 末尾（bars 创建/addControl 后）调用 `applyEmbeddedConfigs()`；LayoutParser create 后按 Dialog 模式补 `UIContext::applyEmbeddedConfigs(host)` 兜底；TextArea/CodeEditor 内建条在构造函数中已创建/addControl，仍以 create 后回放兜底；ComboBox `create()` 内创建 `m_scrollBar` 挂 `m_popup`（未挂 bench 也可由 `getPtrProperty("list-scroll-bar")` 解析）；打开/重建不重建 bar，`applySubtree+replayExplicit` 保持显式；若未来重建 bar 再回放；
   - 移除 `parseTextArea`/`parseCodeEditor` 中 `scrollbar-thickness` 解析（原 `LayoutParser.cpp:2477-2478`/`:2553-2554`）；Tree/List/Combo 本无顶层解析；宿主不解析 `scrollbar-thickness`；不把内嵌对象当顶层属性；`captureExplicitFromJson` 不采集已删除的数值键（`ThemeStyle.cpp:870` 移除 `kJsonScrollBarThickness`）；
5. **主题显式保留与弹窗**：`applyObject` 在 bar 上记录显式 `thickness`/颜色；主题晚应用/变体/媒体刷新经 `replayExplicit(bar)` 以 `fromTheme=false` 回调宿主显式槽；ComboBox 关闭态切主题再打开先 `applySubtree`（重放显式）再 `rebuildPopupContent()`；T/E 同理无弹窗；
6. **设计器协同（只读，设计器会话实施）**：通用内嵌部件行支持 `$ref:#/$defs/color` 颜色字段；持久化/导出单对象；过滤 `part-scroll-bar` 出组件部件字段/类型目录；T/E 属性面板不再显示宿主 `scrollbar-thickness` 行（已移除）；更新 `CanvasPane.cpp` 8 处旧 `kScrollbarThickness` 调用与 auto=2 断言；运行期 `Temp/migrate_scrollbar_thickness.py` 一次性迁移旧 `.csd`；更新设计 14 文档 fixture 清单与验收。

### 5.5 宿主 `scrollbar-thickness` 移除与 PropertyNames 805 实施清单

- `include/PropertyNames.h`：删除 `kScrollbarThickness`（原 `:200`）与 `kJsonScrollBarThickness`（原 `:675`）两同字符串常量；核心头计数 803→801；本批叠加 CR30001 新增 4 键 → **最终 805**（若 CR30002 单独实施为 801）；`check_release_headers.py` 以核心头为基准同步/比对，输出 `count=805`（本批）并 PASS；release 头/绑定头/tools 头/submodule include 同步；
- `src/ScrollBar.cpp` / `include/ScrollBar.h`：移除 `scrollbar-thickness` 的 setFloat/getFloat 分支（`ScrollBar.cpp:428,461`）及常量引用；保留 `thickness`（独立条=rect 短边；受管条回调宿主）与 `setThickness` 内部使用；`parseScrollBar` 既有 `thickness` 解析保持；
- `TextArea`/`CodeEditor`：
  - `src/TextArea.cpp`/`include/TextArea.h`、`src/CodeEditor.cpp`/`include/CodeEditor.h`：移除公开 `setScrollBarThickness(float)`/`getScrollBarThickness()` 声明与实现（公开头不再暴露；改为私有/protected `applyScrollbarThickness(float,bool)`/`getEffectiveScrollbarThickness()`/`m_scrollbarThickness` 内部状态，不进入属性表/公共 API；测试经 friend/受管回调访问）；移除 `setFloatProperty`/`getFloatProperty` 的 `kScrollbarThickness` 分支（`TextArea.cpp:1783,1800`、`CodeEditor.cpp:2302-2304,2316`）；新增 `getPtrProperty` 暴露 `scroll-bar`/`h-scroll-bar`；内建条 `setOwnerManaged(true)` + 回调；`updateV/H` 按 §5.1/CR31001 合并；`CodeEditor::setFloatProperty` 保留 `kCornerRadius` 等既有链路、不丢分支；
  - `src/LayoutParser.cpp`：移除 TextArea/CodeEditor 顶层 `scrollbar-thickness` 解析（`2477-2478`、`2553-2554`）；注册 embedded parts；
  - `src/ThemeStyle.cpp`：移除 `captureExplicitFromJson` numericKeys 的 `kJsonScrollBarThickness`（`:870`）；不再有宿主 `scrollbar-thickness` 主题控件规则/采集；主题 `scroll-bar { thickness }` 经回调；
  - `docs/schema/declarative-ui.schema.json`：移除 `text-area`/`code-editor` 顶层 `scrollbar-thickness` 字段（原 `:501` 等）并加入 `x-embedded-control` 部件字段；`part-types.json` 移除 `text-area`/`code-editor` 的 `scrollbar-thickness` 字段（原 `:663,762`）并新增 `part-scroll-bar`（仅 `thickness` + 4 色）；`part-types.schema.json` 补 `controlType` 约束；
- 文档/设计/布局/测试全量同步（grep `kScrollbarThickness`/`kJsonScrollBarThickness`/`scrollbar-thickness` 清零宿主用法）：`docs/controls/{scrollbar,treeview,listview,combobox,textarea,code-editor}.html`、`docs/appendix/{properties,declarative-syntax,code-editor}.html`、`design/API_Mapping_Table.md`、`design/CABI_Property_Design.md`、`design/CR20261224001_CodeEditor_Design.md`、`design/CR20261215001_LeafPartTypeExpansion_Design.md`、`design/CR20261230001~31001` 相关设计文档（本批 5 份已同步）、`layouts/` 与 `docs/assets/controls/layouts/` 下旧 `scrollbar-thickness` 布局（改为内嵌 `scroll-bar.thickness` 或按需重生成截图）、测试 `test/test_cr_code_editor.cpp`（`scrollbar-thickness` 布局断言改内嵌 `scroll-bar.thickness`/GetPtr）、`test_cr_part_type_expansion.cpp`（原 `kScrollbarThickness` 断言改受管/内嵌）及所有编译/运行调用点；
- strict 拒绝/迁移：validator 对旧键报错带提示；迁移脚本 `Temp/migrate_scrollbar_thickness.py`（设计器侧一次性，扫描 `.csd`/可选布局 JSON，把 T/E 顶层 `scrollbar-thickness` 转为 `scroll-bar.thickness`，保留已有 `scroll-bar` 其它字段，冲突报告跳过；无运行期迁移逻辑）；CodeEditor/TextArea 旧方法的代码调用方按新 GetPtr/embedded 接口更新（设计器 8 处调用点、测试、示例）；文档写明破坏性变更与迁移步骤。

### 5.6 独立 ScrollBar 语义与 CR31001 协同

- **独立 `ScrollBar`**：仅保留 `thickness` 外观厚度（`setFloatProperty("thickness")` 改 rect 短边；JSON `thickness` 解析既有行为；`getFloatProperty("thickness")` 读 rect 短边）；移除 `scrollbar-thickness` 键/分支/常量；`setThickness` 仍作为内部最小滑块长同步（受管宿主调用）；文档明确不再有最小滑块长别名，如需统一另立 CR；
- **CR31001 协同（TextArea/CodeEditor）**：
  - GetPtr：两宿主 `getPtrProperty` 暴露 `scroll-bar`/`h-scroll-bar`（条在构造函数已 `addControl`，`ownsControl` 自然真）；受管回调 `applyScrollbarThickness(v,fromTheme)` 更新槽后触发 `updateVScrollBar(); updateHScrollBar();` 重算圆角内缩 rect；
  - `updateV/H` 统一流程：`sb=getEffectiveScrollbarThickness()` → 基底线（TextArea 外矩形；CodeEditor margin/gutter）→ CR31001 `R/scaleX`/`R/scaleY` 圆角内缩 → 长度/可见性（长度<=0 或厚度<=0 隐藏并清对应偏移、重算另一条，单调隐藏；厚度/主题更新不得把因圆角长度隐藏的条重新显示到越角位置，下一次外部触发按当前圆角重新评估）→ `setRect` + `setThickness(sb)`；文本裁剪/光标/gutter/滚动范围仍按有效厚度预留；
  - `setFloatProperty` 合并：TextArea/CodeEditor 不再拦截 `kScrollbarThickness`（已删除）；继续拦截 `kCornerRadius` 立即 `updateV/H`（负值/0/NaN 按基类 clamp 0）；`CodeEditor::setFloatProperty` 注意 EditBox 调用链不丢 `kCornerRadius` 分支；`LayoutParser::parseCommonProperties` corner-radius 走 `setFloatProperty(kCornerRadius)`；`syncCornerScrollBarInsets()` 在 `flushScaleLayout()`/`ceFlushLayoutDirty()` 之后、更新/绘制前调用且使用当前有效厚度；
  - schema/part-types/设计 14：T/E 宿主新增 `x-embedded-control` 部件对象（`part-scroll-bar`），保留/移除顶层旧字段按 §5.4；主题 class 加 `textarea-scrollbar`/`codeeditor-scrollbar`；无主题默认 16；测试合并几何/embedded/GetPtr/圆角 16/24/28。

## 6. 影响范围与代码改动清单（按最终方案 B+D7+D4）

| 文件 | 改动 |
|---|---|
| `include/PropertyNames.h` | **移除** `kScrollbarThickness`、`kJsonScrollBarThickness`（803→801；本批 +CR30001 4 键=805） |
| `include/ScrollBar.h` / `src/ScrollBar.cpp` | 受管模式/厚度回调；移除 `scrollbar-thickness` 分支；仅保留 `thickness`；颜色显式记录；独立条语义保持（除移除别名） |
| `include/TreeView.h` / `src/TreeView.cpp` | 内部厚度状态/有效厚度/受管回调；替换 `SCROLLBAR_WIDTH`；`updateScrollBar` 同步 bar；GetPtr 保留；create 末尾 `applyEmbeddedConfigs` |
| `include/ListView.h` / `src/ListView.cpp` | 默认14；双 pass 互斥布局/裁剪/命中/rect 每次更新；内部厚度/回调；新增 GetPtr `scroll-bar`/`h-scroll-bar`；create 末尾 applyEmbeddedConfigs |
| `include/ComboBox.h` / `src/ComboBox.cpp` | 默认16；动态 `getScrollBarWidth`；布局/文本裁剪用 `sb`；受管回调；popup 主题缓存戳+`applySubtree`；弱引用归属登记；create 末尾 applyEmbeddedConfigs |
| `include/TextArea.h` / `src/TextArea.cpp`、`include/CodeEditor.h` / `src/CodeEditor.cpp` | 移除公开 `set/getScrollBarThickness` 与属性分支；内部 `applyScrollbarThickness`/`getEffectiveScrollbarThickness`/受管回调；新增 GetPtr `scroll-bar`/`h-scroll-bar`；`updateV/H` 与 CR31001 圆角/有效厚度合并；移除 `kScrollbarThickness` 分支 |
| `src/LayoutParser.cpp` | 移除 T/E 顶层 `scrollbar-thickness` 解析；五宿主 `registerEmbeddedParts` + create 后 `applyEmbeddedConfigs`；`parseCommonProperties` corner-radius 走属性通道（CR31001） |
| `src/ThemeStyle.cpp` / `include/ThemeStyle.h` | 统一共享 `applySubtree`/`isApplyingThemeRule`/`forEachThemeChild`/`setInternalExplicitColor`/`eraseExplicit`（与 CR30003/30004 同一实现）；移除 `captureExplicitFromJson` 的 `kJsonScrollBarThickness`；主题 `scroll-bar` 厚度经回调；显式/主题双槽 |
| `src/EmbeddedConfig.cpp` / `include/EmbeddedConfig.h` | 新增 9 个滚动条 descriptors + hostName；`part-scroll-bar` 单一 `thickness`；`applyEmbeddedConfigs` 支持五宿主 |
| `src/PartTypeRegistry.cpp` | `controlTypeFromName` 增加 `ScrollBar`；`part-scroll-bar` 进生成头 |
| `include/UIContext.h` / `src/UIContext.cpp` | 内部弱引用归属登记（ComboBox/内建句柄 `ownsControl`）；不新增公共 API/ABI |
| `docs/schema/declarative-ui.schema.json` | 新增 `$defs/part-scroll-bar`；五宿主新增 `x-embedded-control` 部件字段；移除 T/E 顶层 `scrollbar-thickness`；不新增/保留宿主顶层字段；只列 `thickness` |
| `docs/schema/part-types.json` / `part-types.schema.json` | 新增 `part-scroll-bar`（`root:false, child:true`, `propertyMap:true`；仅 `thickness`+4 色）；移除 T/E `scrollbar-thickness` 字段；schema 补 `controlType` 约束 |
| `tools/LayoutValidator.cpp` | 校验 `part-scroll-bar`/宿主部件字段；strict 拒绝宿主/part/独立条 `scrollbar-thickness` 并输出迁移提示；不新增键名识别 |
| `test/` | 新增/更新测试（§7）；`test/CMakeLists.txt` 注册新探针；更新 `test_cr_code_editor.cpp`、`test_cr_part_type_expansion.cpp`、`test_scrollbar` 等旧键断言；`test_cr_embedded_v2.cpp` 双向/required snapshot；新增 validator 正负例 layout + ctest |
| `docs/controls/{scrollbar,treeview,listview,combobox,textarea,code-editor}.html`、`docs/appendix/{properties,declarative-syntax,code-editor}.html`、`design/API_Mapping_Table.md`、`design/CABI_Property_Design.md`、`design/CR20261224001_CodeEditor_Design.md`、`design/CR20261215001_LeafPartTypeExpansion_Design.md`、`README.md` | 移除 `scrollbar-thickness` 宿主描述/示例；新增内嵌部件语法/GetPtr/主题 class/圆角协同/迁移说明/审计结论（ColorPicker 等仅主题）；测试计数 |
| `layouts/`、`docs/assets/controls/layouts/`、`testing_scripts/shot_layouts/`、`docs/assets/controls/` | 替换旧 `scrollbar-thickness` 布局为内嵌 `scroll-bar.thickness`/重生成受影响截图；新增/更新五控件对比截图与可复现布局 |
| `release/`、设计器 `subModules/UICornerstone/` | `make_release` 更新并同步（保留 `.git`/`LICENSE`/`README.md`）；`check_release_headers.py` PASS（批次最终 805）；schema/part-types/schema 同步 |

## 7. 自动化测试与验收计划

### 7.1 标准 C++ / 属性 / 主题 / 校验断言

1. **属性与移除矩阵**：`PropertyNames` 不含 `kScrollbarThickness`/`kJsonScrollBarThickness`（核心头批次计数 805；单独 CR30002 801）；五宿主默认厚度（Tree 16/List 14/Combo 16/TextArea 16/CodeEditor 16）读回/内部有效厚度与 rect 一致；`SetFloat(bar,"thickness",8)` 与 `GetFloat(bar,"thickness")==8`、布局重排；非法值（0/-1/NaN/Inf）忽略保持旧值；`text-area`/`code-editor`/独立 `scroll-bar` 调 `SetFloat/GetFloat("scrollbar-thickness")` 返回失败/0，`scrollbar-thickness` 不产生任何效果；堆内 T/E 旧公开方法已移除（编译期确认调用点已更新）；
2. **布局/裁剪/命中/滚动一致性**：TreeView/ListView/ComboBox 按 §5.1 校验 rect/裁剪/命中/范围/resize；ListView 双 pass 互斥/表头数据裁剪/fs rect 每次更新；ComboBox 下拉 listPanel 宽度/文本裁剪/范围/重复打开；TextArea/CodeEditor 按有效厚度 + CR31001 圆角（16/24/28、双显/单条、缩放非等比、margin/gutter、隐藏重算）校验；
3. **设计 14 内嵌部件正负例**：五宿主 `scroll-bar`/`h-scroll-bar`/`list-scroll-bar` 正例布局 strict PASS、LoadLayout 后 bar `thickness`/颜色/宿主布局 `sb` 一致；`h-scroll-bar` 仅 4 色、不含 thickness；`list-scroll-bar` ComboBox；T/E `scroll-bar` 声明 thickness；负例 strict 拒绝：宿主顶层 `scrollbar-thickness`（五宿主 + 独立条，含迁移提示字符串断言）、part 内 `scrollbar-thickness`、`h-scroll-bar.thickness`、`thickness:"8"`、`thickness:0`、`rect`/`orientation`/`value`/未知字段、颜色非法；非 strict 加载旧宿主键不生效并 warn；
4. **主题/显式优先/重放（D5）**：embedded 显式 `thickness`/颜色 + 主题 `scroll-bar { thickness:16 }`/class 规则 → 显式保持 8/颜色；`ApplyTheme`/`SetThemeVariant`/`RefreshResponsiveTheme` 后仍显式（覆盖父/子重放顺序：bar `replayExplicit` `fromTheme=false` 写显式槽）；无显式 + 主题 8/16/8 切换生效；主题未声明不重置上次主题；`isApplyingThemeRule()` 规则期间 true/replay 与外部 false；无宿主 `scrollbar-thickness` 控件主题规则（声明该键无效）；五主题 class 仅命中对应宿主内建条，独立条/其他宿主不串；ComboBox 关闭态切主题再打开/打开态切主题均更新且显式值保留；无主题默认 16/14/16/16/16；
5. **GetPtr/归属**：五宿主 `GetPtr("scroll-bar"/"h-scroll-bar"/"list-scroll-bar")` 稳定；`SetFloat(bar,"thickness",8)`、`SetColor(bar,"track"/"thumb"/"thumb-hover"/"thumb-pressed",...)` 立即生效且主题切换/重建/缩放后保持；`GetFloat(bar,"thickness")` 读生效值；`GetFloat(bar,"scrollbar-thickness")` 失败；ComboBox 首次打开前 `SetColor/SetFloat` 归属校验通过；TextArea/CodeEditor 句柄自然归属有效；宿主销毁后不悬挂使用；
6. **设计 14 一致性与迁移**：`test_cr_embedded_v2.cpp::checkRegistrySchema()` 双向/required 检查全部 M2 descriptors（5 旧+9 新=14）↔ schema 注解，V1 `caption-label` 例外清单明确；`PartTypeRegistry::selfCheck()` 通过；`part-scroll-bar` 字段类型/`ControlType::ScrollBar`；`part-types.json` T/E 无 `scrollbar-thickness`；`test_cr_embedded_v2` 扩展或新 `test_cr_embedded_scrollbar`（C++/C ABI/Binding 往返）；测试临时/示例旧布局按迁移脚本规则可转换（脚本由设计器实现，引擎侧仅验证新格式 strict PASS/旧格式 strict 拒绝）；
7. **独立 ScrollBar**：`thickness` 属性/JSON/setFloat/getFloat 与旧行为一致；`scrollbar-thickness` 调用失败且不改状态；`test_scrollbar` 更新通过；
8. **既有回归**：`test_treeview*`、`test_listview`、`test_combobox*`、`test_cr_code_editor`/`test_cr_code_editor_large_selection`/`test_cr_textarea_cursor_newline`/`test_cr_edit_undo_redo*`、`test_fromsource_cabi`、`test_property_cabi` 等全部通过（旧 `scrollbar-thickness` 断言/布局已按新接口迁移）；`test_cr_tab_style_scrollbar` 不变；实现同时须按 CR31001 验证圆角与厚度组合。

### 7.2 像素探针

- 统一窗口/背景/字体/缩放；高对比纯色 track/thumb/内容背景；`CaptureControl`/`CaptureRect`；`TestRunMain` + `auto=5` + shell `timeout`。
- 用例：
  1. TreeView：默认16/embedded 8 像素条宽/内容裁剪/命中边界；仅竖/仅横/双显；亮/暗主题；embedded 颜色与 class；主题切换/缩放后保持；无旧宿主键布局（strict 拒绝，新布局通过）；
  2. ListView：默认14/8；双 pass 互斥不重叠、表头/数据裁剪不进带、`cellFullyVisible`/列宽命中/滚动范围；resize 后 rect 更新；embedded 竖/横颜色/主题 class；亮暗；
  3. ComboBox：首开/重开 16/8 条宽/内容裁剪；关闭/打开态切主题；GetPtr/embedded `list-scroll-bar` 颜色/厚度；首次打开前 SetColor/SetFloat；滚动/点击/拖拽；
  4. TextArea/CodeEditor：embedded `scroll-bar` thickness 8/16 + GetPtr 直控颜色/厚度；主题 `scroll-bar`/`scroll-bar.textarea-scrollbar`/`scroll-bar.codeeditor-scrollbar`；与 CR31001 圆角 0/16/24/28、双显/单条、margin/gutter、缩放非等比、隐藏重算组合；角落无越界且厚度生效；文本裁剪占位正确；
  5. TabControl 回归：自绘 5px 悬浮条/颜色/命中不变；
- 运行矩阵：上述探针与受影响控件测试在 SDL3/SFML/raylib Debug/Release 六组合通过；`test_release_binding_probe` 加 GetPtr/属性/主题往返（无 `scrollbar-thickness`）；全量 SDL3 Debug 回归通过；tools ctest（79/79 或新增布局/fixtures 后总数以实施为准）通过；新增/迁移后布局 `validate_layout --strict` PASS。

### 7.3 发布与设计器闭环

- `make_release.bat` 更新 `release/` 并同步设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`，记录差异/哈希）；`check_release_headers.py --submodule-root` PASS（批次最终 **805**，本 CR 单独 801）；requirements 登记引擎 closed；设计器同步后移除 TreeView 遮罩/叠加兜底、用迁移脚本处理旧工程、更新 `CanvasPane.cpp` 旧调用与 auto=2，回归五控件 8px/亮暗主题/圆角/列表/下拉/树/编辑器与 `main_layout --strict`，再置设计器项 closed；D7 部件行/过滤/设计 14 文档更新一并验收。

## 8. 用户手册、示例与截图计划

- `docs/controls/scrollbar.html`：独立 ScrollBar 仅保留 `thickness`（视觉厚度=rect 短边；说明 `scrollbar-thickness` 已移除）；GetPtr 键与五宿主内嵌受管条；主题 `scroll-bar { thickness/颜色 }` + D6 class 列表；`part-scroll-bar` 字段（仅 `thickness`+4 色）；ColorPicker 等仅主题说明。
- `docs/controls/treeview.html` / `listview.html` / `combobox.html` / `textarea.html` / `code-editor.html`：**移除**旧 `scrollbar-thickness` 属性行/示例；新增内嵌部件对象 JSON 示例（主句柄 thickness+4 色、横条 4 色）、GetPtr 直控、主题 class、默认值（16/14/16/16/16）与 strict 校验；TextArea/CodeEditor 说明 GetPtr + 受管厚度 + CR31001 圆角协同；旧布局迁移说明（strict 拒绝提示、一次性脚本 `Temp/migrate_scrollbar_thickness.py`、无运行期兼容）。
- `docs/appendix/{properties,declarative-syntax,code-editor}.html`、`design/API_Mapping_Table.md`、`design/CABI_Property_Design.md`、`design/CR20261224001_CodeEditor_Design.md`、`design/CR20261215001_LeafPartTypeExpansion_Design.md`：移除旧属性/键映射与示例，补内嵌部件语法/GetPtr/主题 class/默认值与移除决策说明；`design/CR20261230002` 文档更新本 v2.5。
- 截图（实际引擎渲染，统一窗口/背景/字体/缩放；可复现布局/主题 JSON 入库并登记 `docs/assets/controls/README.md`、`testing_scripts/shot_layouts/README.md`）：五控件默认 vs 内嵌 8px（`treeview/listview/combobox/textarea/codeeditor-scrollbar-default/-8.png`）亮/暗主题；GetPtr/embedded 颜色示例；TextArea/CodeEditor 圆角滚动条（与 CR31001 共用）；`layouts/cr_treeview_scrollbar_8.json` 等改为内嵌部件对象并新增统一 `cr_embedded_scrollbar_parts.json`；旧 `scrollbar-thickness` 布局替换/重生成；`validate_layout --strict` 通过。
- `docs/schema/declarative-ui.schema.json`/`part-types.json`/`part-types.schema.json` 同步；`README.md` 测试计数。

## 9. 验收对照（CR20261230002，设计器评审后验收口径）

| CR 验收点（修订后） | 设计对应 | 验证 |
|---|---|---|
| 五控件可在**布局内嵌部件/属性面板部件行/GetPtr/主题**统一设 8px 并保持（不再提供宿主 `scrollbar-thickness` 属性/JSON 顶层字段/C ABI 宿主入口） | 方案 B + D7 全五宿主；`part-scroll-bar` 单一 `thickness`；设计器部件行；主题 class | §7.1 1/3/4/5 + §7.2 五控件像素 |
| 布局预留/rect/裁剪/命中/滚轮/拖动按厚度一致（含 ListView resize/双 pass 与 T/E 圆角） | §5.1；CR31001 §4 | §7.1 2 + §7.2 |
| 主题 `scroll-bar` 厚度/颜色及 class 作用内建条，切换/缩放/重建/下拉保持；显式优先 | §5.2/5.3 受管回调 + 双槽 + ComboBox popup | §7.1 4/5 + §7.2 |
| 移除宿主 `scrollbar-thickness`：PropertyNames 批次 805；T/E 旧属性/CABI/JSON/schema/part-types/主题采集移除；独立条仅 `thickness`；strict 拒绝并提示迁移 | §5.4/5.5；validator 专项提示；一次性迁移脚本 | §7.1 1/3/6/7 + headers 校验 PASS（805） |
| 设计 14 内嵌部件 + 全量审计 | §2.5、§5.4；`part-scroll-bar`、part-types/schema/descriptor/validator/snapshot 双向；Button/CheckBox V1、ColorPicker 等边界 | §7.1 3/6；validator 正负例/ctest |
| 单测/像素探针覆盖默认兼容、8px、暗/亮、三后端 | §7 | 六组合 + 全量 + tools |
| 设计器可移除 TreeView 遮罩/叠加兜底并统一；D7 部件行/`$ref` 颜色/过滤/迁移脚本协同 | §7.3 + §5.4.6；设计器验收 | 设计器闭环条件 |
| 不改 C ABI/Binding 形态；PropertyNames 最终 805 | §1.4/§3.2/§6 | headers 805 PASS；schema/part-types 校验 |

## 10. 风险与开放项

1. **破坏性变更**：移除 `kScrollbarThickness`/`kJsonScrollBarThickness`、TextArea/CodeEditor 公开 `set/getScrollBarThickness`/宿主属性/旧 JSON 字段、独立 ScrollBar `scrollbar-thickness` 分支；旧布局严格拒绝（提示）且无运行期迁移；需由一次性脚本 `Temp/migrate_scrollbar_thickness.py`（设计器侧）迁移本地 `.csd` 并同步全部文档/示例/测试/布局；迁移前需评审确认脚本覆盖与冲突报告路径；
2. **设计器协同**：D7 通用内嵌行需支持 `$ref:#/$defs/color` 颜色字段、持久化/导出单对象、过滤 `part-scroll-bar` 出组件部件目录（`child:true` 副作用）、更新 `CanvasPane.cpp` 8 处旧调用与 auto=2 断言、设计 14 文档 fixture 清单；引擎只交付 schema/part-types/descriptor/validator；
3. **方案 B 无宿主属性**：验收改为布局内嵌部件/属性面板部件行/GetPtr/主题；文档必须明确不再有 `SetFloat(host,"scrollbar-thickness")`；用户手册与迁移说明同步；
4. **ListView 既有权重**：`updateScrollBars()` 不设 rect、双条右下重叠为既有缺陷；本设计定稿双 pass 互斥布局/裁剪/命中/rect 更新，需更新既有基线测试并记录行为修正；
5. **ComboBox 既有行为**：文本裁剪双扣保持；popup 首次打开/关闭期切主题需 `applySubtree`+缓存戳；首次打开前 `ownsControl` 弱引用修复需避免生命周期残留；popup `border-visible` 首次应用可能略异，需像素基线确认；
6. **TextArea/CodeEditor 与 CR31001 同批合并**：`updateV/H`、`setFloatProperty(kCornerRadius)`、`applyScrollbarThickness`、`syncCornerScrollBarInsets`、可见性规则必须按 §5.6/CR31001 §4 合并实现，避免先后两次改同一区域；`TextAreaTestAccess`/`CodeEditorTestAccess` 同时断言圆角 inset 与有效厚度；
7. **设计 14 fixture 与命名**：`part-scroll-bar` 必须 `root:false, child:true`（否则 `PartTypeRegistry` 整表解析失败）；`part-types.schema.json` 补 `controlType`；schema/registry/include/exclude 数组顺序一致；`checkRegistrySchema` 扩展双向/required 且 V1 `caption-label` 例外清单明确；`$defs/part-scroll-bar` 为 part 专用命名（不复用独立 `$defs/scroll-bar`），未来统一 `label`/`button` 命名/迁移另立 CR；
8. **全量审计遗留**：Button/CheckBox `caption-label` 保留 V1 未迁 M2（既有双轨、79/79 基线）；ColorPicker 内部控件未纳入逐实例内嵌（CR30003 仅主题化，已登记后续 CR）；WinFrame title-bar/client-panel、ComboBox list-panel、Slider/ProgressBar 内部 Label、Menu 等均按审计表结论不纳入/由宿主属性或 CR30004 负责，需在用户手册/设计文档可查；
9. **主题/显式重放**：embedded/GetPtr 显式经 bar `recordExplicit*` 保留；需验证 `ApplyTheme`/`SetThemeVariant`/`RefreshResponsiveTheme`、ComboBox 弹窗关闭/打开态切主题后显式值不丢且 `isApplyingThemeRule()` 在 replay 期间为 false；无宿主顶层显式键避免父子重放竞争；
10. **PropertyNames 批次计数**：CR30001 +4、CR30002 -2 → 批次最终 805；`check_release_headers.py` 以核心头为基准同步（`--fix`）并确认 `count=805`；若 CR30002 单独实施为 801，不得写死错误期望；release/submodule 头文件/文档/模板需同步。

## 11. 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0 | 2026-12-31 | 初稿：完成引擎全量滚动条审计（独立 ScrollBar、TreeView、ListView、ComboBox、TextArea、CodeEditor、TabControl 自绘条与设计器自建条）；给出方案 A（仅控件属性）、B（仅 GetPtr 内嵌直控）、C（双入口统一，推荐）优缺点对比与决策点 D1-D6；补充 §4.4 主题 JSON/布局 JSON 支持边界与 D6 内建条主题 class 约定；给出以 C 为基线的实施要点、测试/像素/文档/截图/发布计划与验收对照；待用户与设计器评审决策方案并待独立文档检视；未实施。 |
| v1.1 | 2026-12-31 | 吸收**第 1 轮独立文档检视**整改：§5.1 定稿 ListView 双 pass 互斥布局（`vAreaH`/`hAreaW`、rect 互斥/表头数据裁剪留带、范围/页大小/`cellFullyVisible`/列宽命中/行子控件统一、resize 修复，明确双条同显行为修正）；§5.2 定稿显式/主题双槽与 `ThemeRuntime::isApplyingThemeRule()` 来源路由（取代二选一）；D6 主题 class 常量化；ComboBox popup 主题缓存戳补充 runtime/generation/activeMedia/variant；修正 §4.3 引用 §5.2、TreeView 公开 `getScrollBar/getHScrollBar`、状态行嵌套粗体；同步测试/风险/修订记录；待第 2 轮独立文档检视与用户/设计器评审；未实施。 |
| v1.2 | 2026-12-31 | 吸收**第 2 轮独立文档检视**非阻塞整改：①§5.1 明确存储值 `getScrollBarThickness()`（属性读回）与生效值 `getEffectiveScrollbarThickness()`（窄控件 clamp，`sb` 唯一用于布局/rect/裁剪/命中/bar thickness），补极端大厚度测试（存储 200/生效 80/无负尺寸）；②§5.2/§7.1 定稿同一主题槽内控件规则与 `scroll-bar` 规则冲突顺序（父先子后→`scroll-bar` 后写覆盖宿主控件规则，测试 10/8→8 与仅控件 10），保留显式槽优先；③D4 明确若纳入 TextArea/CodeEditor 也接入显式/主题双槽与优先级测试；④§5.1 ListView `ensureRowVisible()` 纳入 `vAreaH` 统一；⑤§7.1 修正重复编号 `5.`→`6.`；待第 3 轮独立文档检视与用户/设计器评审；未实施。 |
| v1.3 | 2026-12-31 | 吸收第 3 轮独立文档检视非阻塞整改：§5.2 第 1 条明确 `getScrollBarThickness()` 返回存储请求值（有效槽值，不按尺寸 clamp），布局使用 `getEffectiveScrollbarThickness()`；公共/既有 `setScrollBarThickness(float)` 签名保持不变并委托私有 `applyScrollbarThickness(v, fromTheme)`；D4 同步说明 TextArea/CodeEditor 既有公开签名不变；删除 §12 末尾过期“待第 2 轮…”占位行；待第 4 轮独立文档检视与用户/设计器评审；未实施。 |
| v1.4 | 2026-12-31 | 吸收第 4 轮独立文档检视非阻塞整改：统一 §5.2 私有入口命名——回调宿主与主题/显式路由均写 `applyScrollbarThickness(v, fromTheme)`（公开/既有 `setScrollBarThickness(float)` 仅委托单参数封装），修正嵌入回调用语与初始化描述；同步 requirements/history 第 3 轮“§11/§12”表述；待第 5 轮独立文档检视与用户/设计器评审；未实施。 |
| v1.5 | 2026-12-31 | 记录**第 5 轮独立文档检视通过（无阻塞）**结论与状态同步；吸收非阻塞文字澄清（不改变技术方案）；v1.5 范围可提交设计器与用户评审（CR20261230002 另需评审决策方案 A/B/C 与 D1-D6）；未实施。 |
| v2.0 | 2026-12-31 | 按用户 2026-12-31 追加评审意见修订（取代 v1.5 部分结论）：核对设计 14 通用内嵌控件机制与引擎 M2 现状后，**撤销“方案 B 无法用布局 JSON 声明式设置”结论**；方案 B 改为“GetPtr 暴露 + 设计 14 `x-embedded-control` 内嵌部件对象（`scroll-bar`/`h-scroll-bar`/`list-scroll-bar`）声明式配置”，新增 §2.4/§4.2 重写/§4.4 边界与能力面对照表/§4.5 矩阵更新/§4.6 D7 协同决策/§5.4 设计 14 fixture 扩展实施要点/§6 影响表/§7 测试项/§8 手册/§9 验收/§10 风险；明确 B 仍非宿主顶层属性且无宿主 `SetFloat(host,"scrollbar-thickness")`（A/C 才有），C 推荐并建议 D7 纳入同套 fixture；`h-scroll-bar` 白名单不含厚度；更新头部状态为 v2.0 待全新独立文档检视；未实施。 |
| v2.1 | 2026-12-31 | 吸收第 6 轮独立文档检视整改（v2.0 检视结论：1 项阻塞 + 非阻塞）：①阻塞修正——`part-scroll-bar` 的 part-types 配置由 `root:false, child:false` 改为 `root:false, child:true`（`PartTypeRegistry::parseRegistry` 硬校验非 root 必须 child，否则整表解析失败）；②事实修正——`makeNestedPartConfig` 改 `makeComponentPartConfig`、补 `EmbeddedDescriptorView`；`LayoutParser::registerEmbeddedParts` 统一为 `LayoutParser.cpp` 内 `static registerEmbeddedParts`；`checkRegistrySchema` 明确现为单向（schema/persist/lazy/include/exclude/hostForwarded/propertyMap），本 CR 补反向/required 检查；③行号修正——`ThemeStyle.cpp:342-375`、`1134-1143`；④明确新增 part 专用 `$defs/part-scroll-bar` 理由与 `part-types.schema.json` 补 `controlType` 属性/约束；⑤§10 风险补充 `child:true` 硬校验；待第 7 轮全新独立文档检视与设计器/用户评审；未实施。 |
| v2.2 | 2026-12-31 | 第 7 轮独立文档检视结论通过（无阻塞）；吸收非阻塞事实性订正（不改变技术方案）：①`ThemeStyle.cpp` 行号改 `parseRules:342-375`、`refreshResponsive:1134-1143`；②如实说明 `child:true` 对组件模板直接子 part/设计器 part 类型目录的注册表可见副作用（`part-scroll-bar` 与控件 token `scroll-bar` 不同不命中，若禁止另立规则）；③`part-scroll-bar` 命名理由改为“避免污染独立 `$defs/scroll-bar`”，不宣称沿用既有引擎 `part-*` 命名；`minimum:1` 改引 §5.1 `kMinScrollbarThickness=1.0f`；④删除 CR20261230003 引用前多余 `§` 前缀；`parseScrollBar` 行号改 `3321-3379`；待第 8 轮独立文档检视复核与设计器/用户评审；未实施。 |
| v2.3 | 2026-12-31 | 第 8 轮独立文档检视结论通过（无阻塞）；吸收非阻塞记录/措辞订正（不改变技术方案）：§12 第 7 轮记录 `part-scroll-bar` 措辞改为“命名理据与 `minimum:1` 引用/`CR20261230003` 多余 `§` 措辞”；待第 9 轮独立文档检视复核与设计器/用户评审；未实施。 |
| v2.4 | 2026-12-31 | 第 9 轮独立文档检视结论通过（无阻塞）；同步版本记录一致性措辞（不改变技术方案）：配合 CR30001 §9 版本链/“v2.x”范围订正及 requirements/history 第 8 轮记录去重；待第 10 轮独立文档检视复核与设计器/用户评审；未实施。 |
| v2.5 | 2026-12-31 | 按设计器评审意见及第八/九节补充决策全面修订（取代 A/C 与宿主属性兼容保留方向）：①仅采用方案 B + D7 必选 + D4 纳入 TextArea/CodeEditor；布局/属性统一通过内嵌 `scroll-bar`/`h-scroll-bar`/`list-scroll-bar` 部件对象与 GetPtr；不提供宿主顶层 `scrollbar-thickness` 属性/JSON/C ABI/主题控件入口；②彻底移除宿主 `scrollbar-thickness`：移除 `kScrollbarThickness`/`kJsonScrollBarThickness` 2 常量（本批最终 PropertyNames 805：CR30001 +4 / CR30002 -2；单独 CR30002 801）、T/E 公开 `set/getScrollBarThickness` 与属性/解析/schema/part-types/主题采集、独立 ScrollBar `scrollbar-thickness` 分支；strict 拒绝并提示迁移、无运行期迁移、一次性脚本 `Temp/migrate_scrollbar_thickness.py`；③`part-scroll-bar` 字段仅 `thickness` + 4 色（无别名）、`root:false, child:true`、设计器过滤组件目录、五宿主 9 个 descriptor（总 14）；④新增 §2.5 全量内嵌控件审计（Button/CheckBox V1 保持、ColorPicker 本批仅主题后续 CR、其他边界列明）；⑤T/E 与 CR31001 合并 `updateV/H` 圆角/有效厚度流程与 `setFloatProperty`；⑥共享 ThemeRuntime 统一实现口径；⑦新增/更新测试、校验正负例、文档/截图/headers 805 与验收口径；设计器快速确认复核通过（无阻塞）；待用户评审；未实施。 |

## 12. 独立文档检视记录

- **第 1 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（另若干非阻塞建议）；已整改并升 v1.1（见修订记录）：
  - 阻塞：ListView 内容裁剪/绘制宽度及横条口径未定案（§5.3 保留“实施时核对/可保持”分支）→ §5.1 以定稿公式定义双 pass 互斥布局（`vAreaH`/`hAreaW`、`vVis/hVis`、`range/pageSize`、竖条高 `viewH-(hVis?sb:0)`/横条宽 `viewW-(vVis?sb:0)`、表头/数据裁剪扣除右/底滚动条带、`cellFullyVisible`/列宽命中/行子控件/滚轮 vMax/hMax 统一、明确双条同显行为修正与单条默认兼容）；§5.3/§7.2/§10 同步；§4.3 引用修正为 §5.2；
  - 非阻塞：§5.2 定稿显式/主题双槽与 `ThemeRuntime::isApplyingThemeRule()` 来源路由（取代二选一，新增测试断言）；ComboBox/ColorPicker 主题缓存戳补 runtime/activeMedia/variant；D6 主题 class 常量化；TreeView 补 `getHScrollBar()`；状态行嵌套粗体拆分；§6 影响表同步。
- **第 2 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **无阻塞**（非阻塞建议已整改并升 v1.2）：①§5.1 明确存储值 `getScrollBarThickness()`（属性读回）与生效值 `getEffectiveScrollbarThickness()`（窄控件 clamp，`sb` 唯一用于布局/rect/裁剪/命中/bar thickness），补极端大厚度存储 200/生效 80/无负尺寸测试；②§5.2/§7.1 定稿同一主题槽内控件规则与 `scroll-bar` 规则冲突顺序（父先子后→`scroll-bar` 后写覆盖宿主控件规则 10/8→8，显式槽仍优先）；③D4 明确纳入 TextArea/CodeEditor 时同步接入显式/主题双槽与优先级测试；④§5.1 ListView `ensureRowVisible()` 纳入 `vAreaH` 统一；⑤§7.1 重复编号 `5.` 修正为 `6.`；待第 3 轮全新独立只读文档检视与用户/设计器评审（方案 A/B/C 与 D1-D6）；未实施。
- **第 3 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（阻塞属全局过期“待第 2 轮…”占位行；本 CR 无阻塞，另非阻塞：§5.2 存储/生效值措辞统一、D4 保留既有公开 `setScrollBarThickness(float)` 签名改委托私有双参重载）；已整改并升 v1.3；全量滚动条审计/方案 A/B/C 对比/JSON 支持边界/D1-D6 复核保留完整；待第 4 轮全新独立只读文档检视与用户/设计器评审；未实施。
- **第 4 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（2 项全局/其他文档阻塞，本 CR 无阻塞；另非阻塞：§5.2 第 2 条回调宿主仍写 `setScrollBarThickness(v, fromTheme)`、第 177 行笼统 `setScrollBarThickness`，与私有 `applyScrollbarThickness(v, fromTheme)` 定稿不一致）；已整改并升 v1.4：统一私有入口命名为 `applyScrollbarThickness(v, fromTheme)`（公开/既有 `setScrollBarThickness(float)` 仅委托封装），修正嵌入语义/初始化描述；全量审计/方案 A/B/C 对比/JSON 支持边界/D1-D6 完整保留；待第 5 轮全新独立只读文档检视与用户/设计器评审；未实施。
- **第 5 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **通过（无阻塞）**；确认全量滚动条审计、方案 A/B/C 对比/矩阵、JSON 支持边界、D1-D6 完整，私有入口命名已统一；非阻塞文字（伪代码回调补 `fromTheme` 参数）已在 v1.5 顺手修订；v1.5 范围可提交用户与设计器评审决策方案 A/B/C 与 D1-D6；未实施。
- **第 6 轮独立文档检视（2026-12-31，全新只读会话，v2.0）**：结论 **有阻塞问题（1 项阻塞）**：`part-scroll-bar` 的 `root:false, child:false` 与 `PartTypeRegistry::parseRegistry` 的“非 root 必须 child”硬校验矛盾，会导致整表解析失败；另有非阻塞（`makeNestedPartConfig` 函数名、`LayoutParser::registerEmbeddedParts` 成员/自由函数表述、`ThemeStyle.cpp` 行号、`checkRegistrySchema` 单向范围、`part-scroll-bar` part 专用 def 与 `part-types.schema.json` `controlType` 说明、`vertical` 笔误等）。已在 v2.1 全部整改（见修订记录）；v2.0/v1.x 检视通过结论不适用于 v2.1；**v2.1 待第 7 轮全新独立只读文档检视通过后方可提交用户与设计器评审**。
- **第 7 轮独立文档检视（2026-12-31，全新只读会话，v2.1）**：结论 **通过（无阻塞）**；非阻塞事实性建议：`ThemeStyle.cpp` 行号应为 `342-375`/`1134-1143`、`child:true` 组件模板可见性副作用需如实说明、`part-scroll-bar` 命名理据与 `minimum:1` 引用/`CR20261230003` 多余 `§` 措辞、`parseScrollBar` 行号 `3321-3379`；已在 v2.2 订正；待第 8 轮全新独立只读文档检视复核与设计器/用户评审；未实施。
- **第 8 轮独立文档检视（2026-12-31，全新只读会话，v2.2）**：结论 **通过（无阻塞）**；仅 3 处非阻塞记录/措辞一致性建议（`part-scroll-bar` 第 7 轮记录使用无关决策点编号/省略编号的笔误、CR30001 第 6 轮“若干项”同步、`parseOptionalColor` 拟新增措辞）；本 CR 第 7 轮记录措辞已在 v2.3 订正为“`part-scroll-bar` 命名理据与 `minimum:1` 引用/`CR20261230003` 多余 `§` 措辞”；待第 9 轮全新独立只读文档检视复核与设计器/用户评审；未实施。
- **第 9 轮独立文档检视（2026-12-31，全新只读会话，v2.3）**：结论 **通过（无阻塞）**；本 CR 无内容问题，仅配合 CR30001 §9 两处版本记录一致性措辞订正与 requirements/history 第 8 轮记录重复措辞润色；已同步 v2.4；待第 10 轮全新独立只读文档检视复核与设计器/用户评审；未实施。
- **第 10 轮独立文档检视（2026-12-31，全新只读会话，v2.4）**：结论 **通过（无问题）**；无阻塞、无遗留问题或明显错别字；可提交设计器与用户评审；未实施。
- **设计器评审（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md`，含第八/九节补充决策）**：需修订（原方案 C+D7 顶层宿主属性与 embedded 重放反转、embedded 双厚度别名；后补充为只采用方案 B、移除全部宿主 `scrollbar-thickness` 与 2 个 PropertyNames 键、D4 纳入 T/E、新增全量内嵌控件审计、批次计数 805）。已按最终意见修订为 v2.5（见修订记录/§1.4/§2.5）；设计器快速确认复核通过（无阻塞）；待用户评审；未实施。
- **设计器评审后第 1 轮独立文档检视（2026-12-31，全新只读会话，v2.5）**：结论 **通过（无阻塞）**；未发现阻塞级事实/内部矛盾，接受方案 B+D7+D4/移除宿主 `scrollbar-thickness` 与 2 键/批次 805/全量内嵌审计等均已落实；非阻塞事实/笔误（主题 class 选择器 `scrollbar.codeeditor-scrollbar` 应为 `scroll-bar.codeeditor-scrollbar`、表内 `现实无`→`现状无` 等）已在本轮同版本修正；待第 2 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 2 轮独立文档检视（2026-12-31，全新只读会话，v2.5）**：结论 **通过（无阻塞）**；设计器评审全部要求已落实，未发现阻塞级事实/内部矛盾；另指出本文件 2 处编辑/版本引用残留（§3.1 `SetFloat("thickness"/"thickness")` 重复键改为单一 `thickness`、§2.2 TreeView 行 `见 v2.4 审计` 改 `见本表/§2.2 审计`），已在同版本修正；待第 3 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 3 轮独立文档检视（2026-12-31，全新只读会话，v2.5）**：结论 **通过（无问题）**；设计器评审意见及第八/九节最终方向全部落实（B+D7+D4、全宿主旧键移除与批次 805、part-scroll-bar 单键、全量内嵌控件审计、迁移/strict 拒绝、CR31001 合并），上一轮两处编辑残留已复核修正；可提交设计器快速确认与用户评审；未实施。
- **设计器快速确认复核（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md` §十）**：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见，可提交用户评审后启动实施；本 CR 设计内容无变更；待用户评审；未实施。

## 实施与验证记录（2027-01-01）

- 用户批准实施；按 v2.5（仅方案 B + D7 + D4）完成：`ScrollBar` 增加受管模式/厚度回调（`setOwnerManaged`/`setOnThicknessRequest`）与 `ScrollBarThemeClass` D6 常量，移除 `scrollbar-thickness` 分支，独立条仅保留 `thickness`（rect 短边）；五宿主（TreeView 默认 16 / ListView 14 / ComboBox 16 / TextArea & CodeEditor 16）新增显式/主题双槽、`applyScrollbarThickness(v,fromTheme)`、`getEffectiveScrollbarThickness()`（clamp [1, max(1,min(w,h))]）、非法值忽略；内建条 `setThickness(sb)` 与 `getPtrProperty`（新增 ListView/TE `scroll-bar`/`h-scroll-bar`；Tree/Combo 既有键保留），主题 class 五宿主，`applyEmbeddedConfigs()` 回放；ComboBox 增加弱引用辅助控件归属（首开前 GetPtr/SetFloat 可用）与 popup 主题缓存戳；ListView 双 pass 互斥布局/rect/裁剪/命中/`cellFullyVisible`/`ensureRowVisible` 统一 `sb`；TextArea/CodeEditor 与 CR31001 合并规范（见 CR31001 记录）；彻底移除 TextArea/CodeEditor 公开 `set/getScrollBarThickness`、JSON/解析/theme 采集/old 键 `kScrollbarThickness`/`kJsonScrollBarThickness`（两常量删除，批次最终 805）；LayoutParser 运行期旧键忽略并 warn 一次；LayoutValidator 对五宿主/part/独立条旧键 strict 报错并提示改用内嵌 `scroll-bar.thickness`/GetPtr。
- 设计 14 内嵌部件：`EmbeddedConfig` descriptors 新增 9 项（共 14）；`part-scroll-bar`（`controlType:"ScrollBar"`, `root:false`, `child:true`, `propertyMap:true`, 字段仅 `thickness`+4 色）；schema 五宿主新增 `x-embedded-control`（主条 thickness+4 色、横条 4 色），T/E 移除顶层 `scrollbar-thickness`；`part-types.json` 新增 `part-scroll-bar` 并移除 T/E `scrollbar-thickness`；`part-types.schema.json` 补 `controlType` required/enum（含 `ScrollBar`）；`PartTypeRegistry::controlTypeFromName` 增 `ScrollBar`；`test_cr_embedded_v2::checkRegistrySchema` 升级为双向/required 校验 14 项 + V1 `caption-label` 例外清单（53/53）；新增 validator fixtures 5 个（1 正例 + 4 负例，含迁移提示/横条 thickness/part 旧键/非法字段）tools ctest 84/84。
- 测试：新增 `test/test_cr_embedded_scrollbar.cpp`（54/54：五宿主 embedded/GetPtr/五宿主默认厚度 16/14/16/16/16/颜色/C ABI 首开前归属/非法值/五宿主+独立条旧键失败/行子控件越滚动条带裁剪隐藏/ComboBox 隐藏条保留生效厚度/独立条/主题 class/显式优先/14 descriptors/part-types）；`test_cr_code_editor`/`test_cr_part_type_expansion` 迁移到内嵌部件并通过；`test_cr_editor_corner_scrollbar`（CR31001 合并）54/54。
- 文档/截图：`docs/controls/{scrollbar,treeview,listview,combobox,textarea,code-editor}.html`、`docs/appendix/{properties,declarative-syntax,binding,capi}.html`、`README.md`、`design/API_Mapping_Table.md`/`CABI_Property_Design.md`/`CR20261224001_CodeEditor_Design.md`/`CR20261215001_LeafPartTypeExpansion_Design.md` 同步；新增布局 `layouts/cr_embedded_scrollbar.json`、`docs/assets/controls/scrollbar-embedded-8.png`、`docs/assets/controls/layouts/code-editor-*.json` 迁移为内嵌 `scroll-bar.thickness`（剥除探针元数据后 strict PASS）。
- 验证：SDL3 Debug 全量回归 105 OK / 0 FAILED；tools ctest Debug/Release 84/84；三后端 Release DLL 发布 + `release/` 同步子模块；`check_release_headers.py --submodule-root` PASS 805；release/子模块 DLL md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
- 独立代码检视：第 1 轮（2027-01-01，全新独立只读会话）结论 **通过（无阻塞）**，提出非阻塞项 F1–F7；本 CR 相关整改：
  - F2 ListView 行子控件按数据视口（扣表头/竖横滚动条带）判可见；`handleEvent()` 指针位于表头/滚动条带时仅派发滚动条/表头槽控件（捕获目标优先），行 leading/cell 子控件不再抢占滚动条命中。
  - F3 ComboBox 无滚动条隐藏条保留生效厚度（`getFloatProperty("thickness")`/rect 宽度为有效厚度）；重建保留滚动偏移并钳制范围。
  - F5 `test_cr_embedded_scrollbar` 增至 54/54（五宿主默认厚度 16/14/16/16/16、五宿主+独立条旧键运行时负例、ListView 行子控件越滚动条带隐藏、ComboBox 隐藏条保留厚度）；validator `bad_part_scrollbar_fields.json` 补强颜色/类型/越界负例。
  - F1 严格颜色解析/校验统一：`SColor::fromHex` 3 位 `#RGB` 改逐位双写；`EmbeddedConfig`/`ThemeStyle` 颜色值与 `LayoutParser` `box-shadow`/`parseColor` 统一走 `StrictColor`（拒绝 `#RGBA`/非法分量）；`LayoutValidator`/`ComponentValidation` 颜色对象校验 `r/g/b`/可选 `a` 为 0..255 整数并拒绝越界。
  - F5/F6 测试与文档：测试计数/覆盖、README/设计实施记录与手册/schema 描述已按实际覆盖订正（`numericupdown.html` 箭头 3+4 键、schema `#RGB`、内部设计文档实施同步说明）；validator 负例夹具补充 `#RGBA` 与对象 `a` 类型/越界。
  - F7 残余：ComboBox 重建保留滚动偏移已修；TreeView `scaleX` 横条占位既有问题、UIContext 过期弱引用清理、LayoutParser warning 按次去重登记为后续低优先级，不在本批改动范围。
  - 修复后复测：`test_cr_embedded_scrollbar` 54/54、`test_cr_embedded_v2` 53/53；tools ctest Debug/Release 84/84；SDL3 Debug 全量回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）；`make_release` 重建三后端并同步 `release/`/子模块，headers PASS 805，release/子模块 `UICornerstone.dll` md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
  - 独立代码检视第 2 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；核验 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）均符合事实；非阻塞建议 4 项已处置：requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>`（Release 重建并重同步验证）、`make_release` 既有批处理回显噪声记录。
  - 独立代码检视第 3 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留。
- 设计器代码检视整改记录（2027-01-01）：
  - **B1 修复**：`ListView::handleEvent()` MouseWheel 的 `vMax/hMax` 改为直接读取 `m_scrollBarV/H->getMaxValue()`，与 `updateScrollBars()` 的 `rangeV/rangeH` 唯一口径一致（双条同显扣除对向有效厚度 `sb`，滚轮可到达底/最右且不越界）；
  - **回归测试**：`test/test_cr_embedded_scrollbar.cpp` 增至 **77/77**，新增默认 14 与内嵌 8 × 仅竖/仅横/双显 6 组 ListView MouseWheel 边界断言（range 202/154、188/0、0/140 与 196/148 等，到达末端并 clamp 0/不越界）；
  - **非阻塞处置**：#3 共享 `ThemeRuntime::applySubtree` 异常安全恢复；#4 ComboBox `rebuildPopupContent()` 仅在弹窗打开态（`m_popup && getVisible()`）保留滚动偏移，关闭后重新打开恢复旧基线重置 0；#5 ListView 行子控件越出数据视口或与滚动条带相交时整体隐藏（对滚动条带非裁剪；跨表头边界由数据区裁剪显示）已写入 `docs/controls/listview.html` 与本设计 §5.1；
  - **文档/测试计数**：README/实施记录同步 embedded 54→77、menu 35→38。
  - 设计器代码检视（2027-01-01，`D:/GitSpace/CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 **1 项阻塞（CR20261230002 B1）**，其余 CR 通过；非阻塞建议若干。共性处置：
    - ThemeStyle `applySubtree` 保存/恢复 `m_cssFontName/m_cssFontSize/m_cssTextNormal` 增加 try/catch 异常安全恢复（`src/ThemeStyle.cpp`）；
    - 全量 Debug 回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`），tools ctest Debug/Release 84/84；`make_release` 重建三后端并同步 `release/`/设计器子模块，最终哈希 `UICornerstone.dll` `cef1629f1103ba507aa7b43dd38c1463`（UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`），headers 805 PASS；
  - 独立代码检视第 4 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；确认 B1 修复与 6 组滚轮回归断言有效（旧实现会失败）、非阻塞处置落实、测试计数 77/77 与 38/38、release 哈希/同步/headers/docs 一致；2 项非阻塞文档事实/措辞建议已修正：ListView 行子控件措辞精确化（越出数据视口或与滚动条带相交整体隐藏、对滚动条带非裁剪、跨表头边界由数据区裁剪显示）与 CR30002 非阻塞编号 `#4 ComboBox`；同步 `release/docs` 与设计器 submodule docs（199 文件零差异）。
  - 设计器交付复检/集成复验（2027-01-01，设计器 Temp 清单记录）：**通过（无阻塞）**；B1 修复复检通过；五宿主 GetPtr 8px/主题/内嵌滚动条、D7 `part-scroll-bar` 字段/渲染/迁移验证通过，移除 TreeView 遮罩与 ComboBox/CodeEditor 旧调用；设计器同步新交付物后 Debug/Release 重建零警告，auto=2 **1736/0**、auto=1/auto=3 通过，发布包重打包通过（exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`）；设计器项 closed。
  - 独立代码检视第 5 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、`docs/`/`release/docs/`（199 文件）与 `release/`/设计器 submodule（除边界 3 项外 306 文件）零差异、`docs/schema`/`release/tools/schema` 一致、headers 805 PASS、最终 Release 哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 测试表全角括号顺手补齐。
  - 状态：引擎项 closed（实施/验证/文档/schema/发布/子模块同步、设计器 B1 修复与第 1~5 轮独立代码检视闭环；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过）；设计器项 closed，引擎项 closed。
