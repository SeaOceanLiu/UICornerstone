# CR20261229002 设计：ListView 数据区绘制裁剪与 `header-height=0` 无表头模式

> 状态：**设计 v1.17（2026-12-30；设计器只读检视引擎实施交付通过（无阻塞、未发现中风险回归）；设计器已移除 #752/#753 并恢复默认原生表头（closed）；引擎项 closed；设计器验收/镜像同步完成）**
> 需求基线：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261229002（2026-12-29）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261229002
> 类型：bug（ListView 绘制裁剪缺陷 + `header-height=0` 无表头模式；不改 C ABI / Binding 形态）
> 约束：仅修改引擎仓库 `src/ListView.cpp`、`include/ListView.h`（私有成员/注释，不改公共 API 签名）、`src/LayoutParser.cpp`（仅允许注释/核对，不改行为）、相关测试/布局/截图脚本（`test/`、`layouts/`、`testing_scripts/`）/文档/schema/release 交付产物；设计器仓库严格只读（发布交付仅按既有通道同步 `release/` 到设计器 `subModules/UICornerstone/`，保留 `.git`/`LICENSE`/`README.md`）；未经明确指示不提交/推送。

## 1. 背景与现象

### 1.1 设计器反馈

- 组件部件弹窗“已声明部件”ListView 垂直滚动时，数据行/文字/网格线覆盖并污染表头区域（表头先绘制，数据后绘制且未按表头下沿裁剪）。
- 设计器实际规避（待引擎修复后移除）：`#752` 用“外部独立列标题 Label + ListView `header-height=1px`”规避；`#753` 又叠加 1px `#3C4655` Panel 遮盖 1px 表头带及滚动行首残影；该规避占用 1px 交互带并丢失原生表头，需引擎根修后恢复原生表头。
- 当前 `ListView::setHeaderHeight` 仅接受 `px > 0`，宿主希望“无内置表头（0px）+ 自绘表头”时无法设置 0（`setHeaderHeight(0)` 被忽略，只能压到 1px）。

### 1.2 需求要点（来自 CR20261229002）

1. `ListView::draw()` 绘制数据区前，按实际 `dataY = multi ? m_headerHeight * sy : 0` 将裁剪区压到数据区 `SRect(ox, oy + dataY, dr.width, dr.height - dataY)`（与表头裁剪独立 push/pop）；行背景/行边框/选中/悬停、单元格文本/控件、列竖网格线、水平网格线、编辑/拖动等行内绘制均不得进入表头区域或覆盖表头列分隔线；表头自身裁剪在 `[oy, oy + headerH)` 内。
2. 允许 `header-height = 0`（`setHeaderHeight(0)` 生效；多列模式下 0 表示不绘制内置表头、数据区从 y=0 开始）；同步核对 `dataY`、命中测试、可见行、滚动条、网格线、表头分隔线/列宽拖拽命中、leadingControl 布局在 `headerHeight=0` 时无除零/错位；保留既有正数/小数高度行为。
3. 补 ListView 单测/像素探针：多列 `header-height>0`（26px 与 1px）、整行/非整行滚动偏移（±0.5 行、首/末行边界）、选中/悬停跨表头边界、多列竖向+水平网格线开启时，验证表头区域（含表头列分隔线）不被数据行绘制覆盖、数据区边界截断正确；`header-height=0` 无表头绘制且数据区从 y=0 开始、命中/滚动/列宽命中正常；既有 ListView 全量/三后端测试不回归。
4. 设计器侧保留 `#752/#753` 临时规避；待引擎修复交付 release/submodule 后同步子模块并移除规避、恢复原生表头，回归组件部件弹窗滚动/`main_layout --strict`/auto=2。

## 2. 现状与根因（只读源码核对）

| 位置 | 现状 | 问题 |
|---|---|---|
| `src/ListView.cpp:697-720` | `draw()` 先计算 `dataY = multi ? m_headerHeight : 0`、`headerH = m_headerHeight * sy`，只 push 一个整控件裁剪 `SRect(ox, oy, dr.width, dr.height)` | 无表头/数据区独立裁剪 |
| `src/ListView.cpp:723-780` | 表头先绘制：整宽 `headerBgColor` 背景、逐列标题/排序箭头/阴影（列内 `pushClipRect`）、列分隔线 | 表头本身只有外围整控件裁剪/逐列文本裁剪，无整表头带裁剪 |
| `src/ListView.cpp:782-913` | 数据行循环：`y = oy + dataY * sy + (i * rowH - m_scrollOffsetV * sy)`；每行绘制行背景/边框/选中/悬停、单元格背景/文本阴影、竖向网格线、水平网格线 | 未限制在 `[oy + dataY*sy, oy + dr.height)`；当 `m_scrollOffsetV` 非行高整数倍或首行向上越界时，行背景/文字/线条画进表头区域覆盖表头 |
| `src/ListView.cpp:917-922` | `dev->popClipRect(); ControlImpl::draw(); afterDraw();` | 行 leading/cell 子控件、内嵌编辑框与表头列 leadingControl、滚动条统一在无数据/表头区域裁剪下绘制；行子控件部分位于表头下方时会覆盖表头 |
| `src/ListView.cpp:681-686` | `hitTestRow(y)` 已按 `dataY` 扣除表头（`y < dataY` 返回 -1） | 命中域与绘制域不一致（命中正确、绘制泄漏） |
| `src/ListView.cpp:161-196,667-679,1496-1515` | `visibleStartRow/EndRow`、`updateScrollBars`、`ensureRowVisible`、`cellRectLocal`、`cellFullyVisible` 已按 `dataY = multi ? m_headerHeight : 0` 计算 `dataH = max(0, height - dataY)` | 公式本身已兼容 `headerHeight=0`；但 `m_scrollOffsetV` 为 `int` 像素偏移，可因小数行高/滚轮取整/滚动条任意值出现非整行偏移，放大绘制越界 |
| `src/ListView.cpp:219-277` | `syncChildControls` 行子控件 y 以 `dataY` 为基准；列头 leadingControl 使用 `const float hs = m_headerHeight - 8.f;` 并 `setRect(..., hs, hs)` | `headerHeight<8`（含 0/1px）时 `hs<0`，产生负尺寸；未在无表头时隐藏列头图标，可能可见/命中残留 |
| `src/ListView.cpp:586-588,1295-1302,1341-1349` | `setHeaderHeight(px)` 仅在 `px > 0 && m_headerHeight != px` 时赋值并 `rebuildLayout()`；`setFloatProperty("header-height")` 转发该 setter | `0` 被忽略，无法进入无表头模式；负值/非有限值也未显式排除（仅靠 >0 拒绝 0 及负数） |
| `src/ListView.cpp:968-995,1028-1035,1079-1091,1097-1124` | 鼠标按下/抬起/移动/滚轮中表头判定使用 `ly < m_headerHeight` / `my < hdr` / `upLy < m_headerHeight`；`hitTestColumnDivider` `:1581` 使用 `localY < 0 \|\| localY > m_headerHeight` | `m_headerHeight=0` 时需确保表头不消费事件、不判定分隔线；否则 `localY=0` 仍可能命中分隔线/边界语义不齐 |
| `src/ListView.cpp:1581-1600` | `hitTestColumnDivider` 仅在 `m_viewMode==Multi` 下检查 localX/localY，未拒绝 `m_headerHeight<=0` | 无表头/0 高度时列宽拖拽命中应返回 -1（API 列宽操作不受影响） |
| `src/LayoutParser.cpp:908-910,949-957` | JSON 解析 `header-height` 为 number 时调用 `setHeaderHeight`；列 leadingControl 占位 rect 用 `max(0, headerHeight - 8)` | 解析路径本身支持传入 0（修复 setter 后生效）；占位槽已 clamp≥0，但 `syncChildControls` 需与之一致隐藏 |
| `docs/schema/declarative-ui.schema.json:1282-1285` | `"header-height": { "type": "number", "x-default": "28" }` | 类型已接受 0；缺 0 语义说明 |
| `docs/controls/listview.html:51,79,100` | 仅说明 `header-height` 默认 28 / leadingControl 槽宽 = header-height - 8；无 0/负值语义与裁剪保证 | 需补无表头用法与边界说明 |

### 2.1 根因时序/裁剪层级

```mermaid
flowchart TB
    subgraph Current["现状：单层裁剪"]
        A1["pushClipRect(整控件)"]
        A2["绘制表头背景/文本/分隔线"]
        A3["绘制数据行（y 可小于表头下沿）"]
        A4["数据行覆盖表头"]
        A5["popClipRect + 绘制全部子控件（行子控件未裁剪）"]
        A1 --> A2 --> A3 --> A4 --> A5
    end
    subgraph Fixed["修复后：分层裁剪"]
        B1["pushClipRect(整控件)"]
        B2["表头裁剪 headerClip = [oy, oy+headerH]"]
        B3["绘制表头（仅 headerH>0）"]
        B4["数据裁剪 dataClip = [oy+headerH, oy+dr.height]"]
        B5["绘制数据行/文本/网格线"]
        B6["pop 整控件；按子控件分类加 header/data 裁剪绘制"]
        B1 --> B2 --> B3 --> B4 --> B5 --> B6
    end
```

## 3. 目标与非目标

### 3.1 目标

- 多列模式下，无论 `m_scrollOffsetV` 为整行、非整行（如半行/非整数偏移）、首行部分可见、末行越界，数据区一切绘制严格截断在表头下沿以下；表头背景/文本/排序箭头/列分隔线完整保留在表头区域；表头自身不超过 `[oy, oy + headerH)`。
- 行子控件（行 leadingControl、cellControls、InlineEditBox）与数据区同步裁剪；表头列 leadingControl 在表头裁剪内，无表头时隐藏；滚动条维持现有整控件区域行为。
- `header-height = 0` 成为合法多列无内置表头模式：不绘制表头背景/标题/排序箭头/分隔线/表头 tooltip 候选，数据区从 y=0 开始、高度=控件高；行命中/点击/滚轮/网格/正文绘制正常；表头分隔线命中返回 -1；无负尺寸槽控件；正数/小数高度行为保持。
- 修正表头自身/子控件裁剪，并补充可复现像素探针与既有回归。

### 3.2 非目标

- 不修改 C ABI/Binding 接口形态、属性键、`PropertyNames.h`、滚动条模型（`m_scrollOffsetV` 仍为像素 `int`；不新增平滑浮点滚动 API）。
- 不改变 ListView 行/列数据模型、排序/编辑/列宽 API、子控件事件派发模型（行子控件仍按现有 rect/visibility 命中；本 CR 聚焦绘制裁剪和表头交互边界）。
- single 正常路径既有视觉/行为不变（single 始终无表头，`header-height` 值不影响绘制）；Multi→Single 后残留列头 leadingControl 槽按 §4.1 修正为隐藏/不可命中（相对现状的行为修正）。
- 不恢复设计器 `#752/#753` 规避（由设计器收到交付后自行移除并联调）。

## 4. 方案设计与关键决策

### 4.1 `header-height = 0` 语义与 `setHeaderHeight`

- **接受范围**：`header-height` 为有限非负浮点数（`std::isfinite(px) && px >= 0.f`）；`0` 合法；负值/NaN/Inf 忽略（保持原值，沿用既有 setter 对非法输入 no-op 风格）；正数/小数（如 26、24.5）保持现有语义。
- **setter 行为**：
  - 若值非法或与当前 `m_headerHeight` 相同，不重建；保留原有 `cancelEditForMutation()`/`cancelColumnResizeInternal(m_apiResizeActive)` 取消语义。
  - 值变化时赋值并 `rebuildLayout()`；当新值为 `0`（无内置表头）时，额外清理表头交互残留：`m_overDivider=false`、`m_dragCol=-1`、`setColumnResizeCursor(false)`（避免 0 高度下仍保留 EW 光标/旧分隔线拖拽）；从 0 恢复正数时重新允许表头交互。
  - 同步保持 `getFloatProperty("header-height")` 返回当前值（0）；C++/JSON/CABI/Binding 四条路径都走同一个 setter，无需分路径特判。
- **`header-height=0` 布局口径**：
  - `dataY = (m_viewMode == Mode::Multi) ? m_headerHeight : 0.f` 在 `headerHeight=0` 时自然为 0；`dataH = m_rect.height`；滚动条范围/页大小、可见行、`hitTestRow`、`ensureRowVisible`、`cellRectLocal`/`cellFullyVisible` 均自然按全高数据区工作（无除零；`m_rowHeight <= 0` 原有守卫保持）。
  - `draw` 表头块条件为 `multi && headerScreenH > 0`，0 时不画背景/文本/箭头/分隔线/tooltip；数据区从 `oy` 起全高。
  - 列 leadingControl 槽可见性由 `syncChildControls` 统一管理：`slotSize = max(0.f, m_headerHeight - 2*kIconSlotInset)`（`2*kIconSlotInset = 8`）；统一可见条件 `headerSlotVisible = (m_viewMode == Multi) && (m_rect.height > 0.f) && (m_headerHeight > 0.f) && (getScaleYY() > 0.f) && (slotSize > 0.f)`（`headerScreenH > 0` 是必要条件之一，另需 `slotSize > 0`；例如 headerHeight=1..8 时 `headerScreenH > 0` 但槽不显示；draw 绘制前仍检查 `headerScreenH > 0`）。`headerSlotVisible` 为真时挂树/显示并设 `SRect(columnX(c)+kTextLeftPad, kIconSlotInset, slotSize, slotSize)`；否则（含 `headerHeight=0`、1px 等 `slotSize<=0`、`Mode::Single` 或 Multi→Single 切换后残留的列头槽）必须 `setVisible(false)` 且 rect 重置为 0 尺寸安全位置（未挂树的可保持不挂树）。隐藏子控件自身 `handleEvent` 因可见性守卫不响应，且不参与子控件遮挡判断（`dispatchToChild` 仍会调用其 `handleEvent`，安全依赖子控件可见性守卫，而非跳过调用）。同步维护 `m_headerSlotControls` 集合供 draw 做 O(1) 分类。
  - 表头文本让位：draw 中仅当该列 `leadingControl` 且 `slotSize > 0`（槽实际可见）时给列标题加图标让位偏移，且偏移按 X 缩放计算：`tx = x + (kTextLeftPad + slotSize + kIconSlotInset) * sx`（`slotSize = m_headerHeight - 2*kIconSlotInset`；26px 下与旧 `pad + headerH - inset` 在等比缩放时一致，同时修正非等比缩放时横向让位误受纵向 `sy`/`headerH` 影响导致槽与标题重叠）；槽隐藏时（含 0/1px 等低高度）`tx = x + kTextLeftPad*sx`，不再使用 `headerH - kIconSlotInset*sx` 造成额外偏移。
  - 表头命中：`hitTestColumnDivider` 增加 `m_headerHeight <= 0.f` 提前返回 -1，并把 `localY` 有效区间统一为 `[0, m_headerHeight)`（`localY < 0 || localY >= m_headerHeight` 返回 -1）；MouseDown/MouseUp/MouseMove 的运行时表头判定统一加显式守卫 `m_headerHeight > 0.f`（且 MouseDown 要求 `ly >= 0.f`、`ly < m_headerHeight`；MouseUp 要求 `upLy >= 0.f && upLy < m_headerHeight`；MouseMove 的 `my < hdr` 需 `hdr > 0.f`），0 高度时不进入表头排序/分隔线/EW hover 分支；`MouseDown` 在 y=0 处直接进入数据区选行。
  - **无表头模式的列宽调整语义**：`header-height=0` 时没有内置表头可拖拽，故运行时/`ListViewHitTestColumnDivider` 返回 -1 且不启动交互拖拽；**程序化 API**（`setColumnWidth`/C ABI `ListViewSetColumnWidth`、`ListViewBeginColumnResize` / `UpdateColumnResize` / `EndColumnResize` / `CancelColumnResize`）仍按列宽正常工作（无需 y 坐标），供外部自绘表头命中后调用。该口径写入 `docs/controls/listview.html` 4.13.9。
  - `header-height` 在 single 模式仍被保存但不影响绘制/命中（与既有一致）；列头 leadingControl 槽在 Single 模式不可见/不可命中（见上）。

### 4.2 绘制裁剪分层与坐标

设 `dr = getDrawRect()`（视觉矩形，已含缩放），`ox = dr.left, oy = dr.top`，`sx/sy = getScaleXX/YY`：

```text
fullClip      = SRect(ox, oy, dr.width, dr.height)                    // 既有整控件裁剪
headerRawH    = multi ? m_headerHeight * sy : 0                       // 表头逻辑高度 × y 缩放
headerScreenH = clamp(headerRawH, 0, max(0, dr.height))               // 裁剪/可见高度（表头超高时夹到控件内）
headerClip    = SRect(ox, oy, dr.width, headerScreenH)
dataTop       = oy + headerScreenH
dataClip      = SRect(ox, dataTop, dr.width, max(0, dr.height - headerScreenH))
```

- 保留 `fullClip` 作为最外层；在其内：
  - **表头**：`multi && headerScreenH > 0` 时 `pushClipRect(headerClip)`，绘制表头整宽背景、逐列背景/标题/排序箭头/阴影、列分隔线、列头 tooltip 候选；`popClipRect`。`headerScreenH <= 0` 时整块跳过（无表头背景/文本/分隔线/列头 tooltip）。
  - **表头元素垂直位置/低高度跳过**：列内 `pushClipRect` 高度用 `headerScreenH`；标题/排序箭头垂直中心统一使用 `headerScreenH`（`ty = oy + (headerScreenH - hfh)/2`，箭头 `ay = oy + headerScreenH/2`），不再用未裁剪的原始 `headerH`，避免 `header-height > 控件高` 时元素被定位到裁剪区外。若当前列表头字体高度 `hfh > headerScreenH`（如 1px 表头或极低高度），跳过该列标题/阴影/排序箭头/列头 tooltip 候选绘制，仅绘表头背景/列分隔线，避免半截字形残影（落实设计器 `#753` 对 1px 表头残影的关注）。
  - **列分隔线端点 clamp 公式**：`float lineInset = kHeaderLineInset * sy;` 若 `headerScreenH > 2*lineInset` 则 `drawLine(x, oy + lineInset, x, oy + headerScreenH - lineInset)`；否则（过窄表头，如 1px）若 `headerScreenH > 0.f` 则画满高 `drawLine(x, oy, x, oy + headerScreenH)`，避免反向/越界线段；所有端点都位于 `headerClip` 内，数据裁剪不覆盖分隔线。
  - **数据区**：`dataClip.height > 0` 时 `pushClipRect(dataClip)`，执行现有可见行循环：行背景/边框/选中/悬停、cellStyle 背景/叠加、单元格文本/阴影、竖向+水平网格线、单元格 tooltip 候选；`popClipRect`。行 y 计算 `oy + (multi ? m_headerHeight : 0) * sy + (i*rowH - m_scrollOffsetV*sy)` 保持，由裁剪保证首行/末行越界部分不可见。
  - **Tooltip 候选**：表格/数据 tooltip 候选先与 `dataClip` 求交得到 `SRect inter`，仅当 `inter.width > 0 && inter.height > 0` 时以 `inter`（而非原始跨边界矩形）调用 `addCandidate`；表头 tooltip 候选仅在 `headerScreenH > 0` 时登记并与 `headerClip` 求交、传交后矩形。这样鼠标位于表头区不会因滚动行/隐藏部分触发单元格 tooltip，表头区外也不会触发列标题 tooltip。
  - **表头高度超高**：`headerRawH > dr.height` 时 `headerScreenH = dr.height`，`dataClip.height=0` 跳过数据循环；子控件数据区绘制同样跳过，避免向控件外溢出。
- **数据区子控件裁剪**（`ControlImpl::draw()` 原来一次性画所有子控件，需要保留子控件顺序与渲染器继承）：
  - 在 `ListView::draw` 末尾先调用 `inheritRenderer()`（原 `ControlImpl::draw()` 行为），然后按原 `m_children` 顺序逐个 `child->draw()`，并按类别附加裁剪：
    - **表头列 leadingControl**（`m_columns[*].leadingControl` 指向的子控件）：在 `headerClip` 内绘制；`headerScreenH <= 0` 时跳过（且 `syncChildControls` 已设不可见）。
    - **行内容子控件**（`m_attachedChildren` 中除列头 leadingControl 外的行 leadingControl/cellControls，以及 `m_editBox` 内嵌编辑框）：在 `dataClip` 内绘制；`dataClip.height <= 0` 跳过。
    - **滚动条及未分类子控件**：保持原有无额外裁剪行为（垂直滚动条按既有整高/顶部布局绘制，不因数据裁剪被截掉）。
    - **子控件 tooltip 候选裁剪**：行子控件在 `beforeDraw` 会按完整 rect 注册 tooltip 候选；绘制表头列 leadingControl 时用 `TooltipManager::pushCandidateClipRect(headerClip)/popCandidateClipRect()`，绘制行 leadingControl/cellControls/InlineEditBox 时用 `pushCandidateClipRect(dataClip)/popCandidateClipRect()`（按每个子控件成对包裹 `child->draw()`；与 RenderDevice clip 同步）。这样伸入表头的行子控件不会在表头区触发 tooltip。
  - 分类实现：`ListView` 新增私有成员 `std::unordered_set<Control*> m_headerSlotControls`（平均 O(1) 查询；若沿用 `std::set` 则 O(log n)，实现按 unordered_set 优先），由 `syncChildControls`/`detachSlotControl`/`setColumns`/槽替换时与列头 `leadingControl` 同步维护；draw 查询 `isHeaderSlot = m_headerSlotControls.count(child) != 0`（平均 O(1)），`rowSlot = m_attachedChildren.count(child) && !isHeaderSlot`，`m_editBox.get()==child` 走 dataClip。禁止在每帧 draw 中为分类新建堆容器/临时 set；不得改变 `m_children` 绘制顺序（避免滚动条/子控件 z-order 回归）。
  - 子控件 `setRect`/可见性/事件派发不变：仅视觉效果与数据区边界一致；行子控件仍按现有 `syncChildControls` 的可见性/rect 工作（不在本 CR 引入新的命中裁剪）。
- **绘制裁剪配对**：所有 `pushClipRect`/`popClipRect` 成对；任何提前 return 不得发生在 push 之后（当前 draw 无中途 return；保持）。
- **`beforeDraw`/`afterDraw`**：仍按现有顺序（背景→裁剪后内容与子控件→边框/焦点环）；外层 `fullClip` 只包内容与行/表头绘制，不改变焦点环/边框行为。

### 4.3 与其他绘制/交互路径一致性

- `visibleStartRow/visibleEndRow`、`updateScrollBars`、`ensureRowVisible`、`hitTestRow`、`cellRectLocal`、`cellFullyVisible` 继续使用现有 `dataY/dataH` 公式（`headerHeight=0` 时 dataY=0）；不改变滚动步进/scrollOffset 类型。
- 选中/悬停行跨越表头下沿时，其背景/文字被 `dataClip` 截断在数据区；表头保持独立背景/分隔线；鼠标 hover 计算 `m_hoveredRow` 已在 `my >= hdr` 才计算，0 高度时从 y=0 开始计算。
- 表头交互统一显式守卫：MouseDown 表头分支 `m_viewMode==Multi && m_headerHeight > 0.f && ly >= 0.f && ly < m_headerHeight`；MouseUp 分隔线 hover `m_headerHeight > 0.f && upLy >= 0.f && upLy < m_headerHeight`；MouseMove hover 列标题/分隔线仅在 `hdr > 0.f` 时判定；避免缩放取整误差在 y=0 附近误入表头排序分支。`setHeaderHeight(0)` 清零 `m_overDivider`/交互 `m_dragCol`/恢复默认光标；`syncChildControls` 按统一 `headerSlotVisible` 条件（见 §4.1，含 `m_rect.height>0`/scale）在 Multi→Single/0 高度/零高度控件时隐藏列头 leadingControl（setVisible(false)），不残留事件命中。
- 网格线：多列竖网格线、水平网格线在 `dataClip` 内绘制；不会进入表头带；表头列分隔线只在表头 `headerClip` 内绘制。
- 列头图标/行图标/cellControls：列头图标仅当 `headerSlotVisible`（§4.1：`Mode::Multi && headerHeight > 0 && slotSize > 0`）时挂树/可见，draw 另需 `headerScreenH > 0` 才绘制（Single/低高度/0 高度 setVisible(false)）；行/cell 子控件被 `dataClip` 裁剪；内嵌编辑框因 `cellFullyVisible` 要求完整位于数据区，正常不跨界，仍纳入 dataClip 防御。
- 滚动条：`m_scrollBarV`/`m_scrollBarH` 不在数据/表头裁剪内绘制，保持底部/右侧布局与滚动行为；表头 0 时其范围/页大小使用全高数据区，无除零。

### 4.4 关键边界行为表

| 场景 | 预期 |
|---|---|
| multi `header-height=26`，滚动偏移 0 | 表头 26px 正常；首行从 y=26 开始；表头下沿无重叠 |
| multi `header-height=26`，偏移非整行（如 12px / 半行） | 首行上半部被 `dataClip` 截断，表头区只显示表头；表头分隔线完整 |
| multi `header-height=1`（设计器既有规避高度） | 表头带 1px 保留；列头文字/排序箭头不越界、列头图标槽 `slotSize<=0` 隐藏且无负尺寸、列标题不让位；列分隔线画满高 1px（`lineInset` clamp 公式），不被数据行覆盖；数据从 y=1 起 |
| multi `header-height=0` | 不绘制内置表头（无背景/文字/箭头/分隔线/列头 tooltip）；数据/行背景从 y=0 开始；点击 y=0 命中第 0 行；滚轮滚动正常；`hitTestColumnDivider` 返回 -1、运行时拖拽关闭；程序化 `ListViewBeginColumnResize/Update/End` 列宽调整仍正常；列头 leadingControl 隐藏 |
| multi `header-height > 控件高` | 表头裁剪到控件高度；数据区/数据子控件无显示；无越界/崩溃 |
| multi `header-height` 负数/NaN/Inf | 忽略并保持旧值（属性返回旧值） |
| multi 表头高度小数（如 24.5）或 scale=2 | `headerScreenH = headerHeight*sy` 精确裁剪；行/文本/网格/子控件边界一致 |
| 选中/悬停/行样式/单元格背景/阴影跨边界 | 仅在数据区可见部分绘制；表头不受影响；tooltip 候选按可见区裁剪 |
| 行 leadingControl / cellControls（Fill/Leading）跨越边界 | 数据区外部分不可见；表头内不出现行控件像素 |
| 列头 leadingControl，headerHeight=26 / 1 / 0 | 26：表头内正常显示；1/0：隐藏且无负尺寸/无命中 |
| 竖向/水平网格线开启 | 数据区网格线止于 `dataClip`；表头列分隔线不被数据线/文本覆盖 |
| single 模式 / Multi→Single | 无表头、数据从 y=0 起（既有行为不变），`header-height` 值保存但不影响绘制；列头 leadingControl 槽隐藏（setVisible(false)）不可命中 |
| 滚动条交互/滚动范围 | 0 高度表头时范围按全高数据区计算；滚动偏移夹取/命中/键盘 `ensureRowVisible` 正常，不除零 |

## 5. 影响范围与代码改动清单（实施阶段）

| 文件 | 改动 |
|---|---|
| `src/ListView.cpp` | `setHeaderHeight` 接受 0/有限非负值并清表头交互残留；`syncChildControls` 列头 leadingControl 槽仅在 multi+slotSize>0 可见（否则隐藏/0 尺寸）并维护 `m_headerSlotControls`；`draw` 表头/数据分层裁剪、列分隔线 inset clamp、列标题让位/低高度隐藏、tooltip 候选求交后登记、子控件按类别裁剪并保留顺序与 `inheritRenderer()`；MouseDown/Up/Move 显式表头守卫；`hitTestColumnDivider` 0 高度/边界判定 |
| `include/ListView.h` | `m_headerSlotControls` 私有集合声明与 `m_headerHeight` 允许 0 语义注释；不改公共 API 签名 |
| `test/CMakeLists.txt` | 将 `test_cr_listview_header_clip` 显式加入 `UI_TEST_EXECUTABLES`（约 93-191 行列表）以参与 Debug/Release 构建与 `run_regression.sh` 扫描；像素探针使用内存 JSON/C++ API 不依赖外部布局拷贝，若后续改为文件布局同时更新布局 POST_BUILD 拷贝列表 |
| `testing_scripts/manual_shots.cpp` | 增加 `_wheel` 元数据支持（对指定坐标注入 `UI_EVENT_MOUSE_WHEEL`，用于可复现部分滚动截图）；同步 `testing_scripts/shot_layouts/README.md` 命令说明 |
| `docs/schema/declarative-ui.schema.json` | `header-height` 补 `description`/语义说明（仍 `type: number`，接受 0；不改校验结构） |
| `docs/controls/listview.html`、`docs/appendix/properties.html`、`docs/appendix/declarative-syntax.html`、`docs/appendix/binding.html`（如适用） | 更新 `header-height` 0 语义、裁剪保证、列头槽在低高度/Single 隐藏、无表头模式命中与列宽语义（4.13.9/4.13.11 同步）；新增 4.13.12 无表头与截图/示例（见 §7） |
| `docs/assets/controls/README.md` | 登记 `listview-header-default.png` / `listview-header-height-0.png` / `listview-header-clip.png` 对应布局/生成说明；`manual_shots` 探针元数据列表/白名单加入 `_wheel`（`{x,y,scrollY}`，按 ListView 符号负值向下滚动）并同步 `shot_layouts/README.md` 命令 |
| `test/test_listview.cpp` | 扩展 C++/CABI 属性与命中/滚动断言（0/负数/小数/1px/分隔线命中/列头图标隐藏等） |
| `test/test_cr_listview_header_clip.cpp`（新） | 标准 C++ 像素探针（`TestRunMain`，`auto=5`；`UICornerstone_CaptureControl`/`CaptureRect`），覆盖 §4.4 像素断言 |
| `test/test_fromsource_cabi.cpp` | 追加 `header-height=0` JSON 布局 ListView 创建/属性/命中冒烟，三后端 DLL 模式回归 |
| `test/test_release_binding_probe.cpp` | 追加 Binding 路径断言：`Control::SetFloat(PropertyNames::kHeaderHeight, 0)` 后 `GetFloat` 读回 0；恢复 28 后读回 28（覆盖 Binding 通用属性路径，探针 SDL3 Debug/Release 运行） |
| `layouts/` + `testing_scripts/shot_layouts/` + `docs/assets/controls/` | 新增可复现纯布局 `layouts/cr_listview_header_default.json` / `layouts/cr_listview_header_height_0.json`（同布局仅 `header-height` 28 vs 0，供 `validate_layout --strict` 与对比截图）、`layouts/cr_listview_header_external.json`（外部自绘表头示例）、`testing_scripts/shot_layouts/cr_listview_header_clip.json`（含 `_wheel`）；生成 `listview-header-default.png` / `listview-header-height-0.png` / `listview-header-clip.png`（见 §7） |
| `design/ListView_Design.md` | 同步 `headerHeight=0` 语义、表头/数据分层裁剪与列头槽低高度/单列隐藏说明（实施后更新） |
| `README.md` / 设计实施记录 | 测试计数、设计状态与交付记录；实施后刷新 |
| `release/`、设计器 `subModules/UICornerstone/` | 实施验收通过后由 `make_release` 更新 `release/`（三后端 DLL/导出头/手册/新增截图/schema），`check_release_headers.py` PASS；仅经发布交付通道同步设计器 submodule（保留 `.git`/`LICENSE`/`README.md`）并记录差异/哈希，`python testing_scripts/check_release_headers.py --submodule-root D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone` PASS（详见 §6.4） |

不修改：`include/UICornerstoneAPI.h` / `binding/include/UICornerstone.h` / `PropertyNames.h`（属性键与 API 形态不变）；`src/LayoutParser.cpp` 属性解析逻辑无需改（`setHeaderHeight` 修复后 JSON 0 生效；仅在核对时允许补注释，不改行为）；`tools/LayoutValidator.cpp` 既有 79 项不改。

## 6. 自动化测试与验收计划

### 6.1 标准 C++ 断言（扩展 `test/test_listview.cpp`）

1. **属性与 setter 矩阵**（C++/JSON/CABI）：
   - `setHeaderHeight(0)` 后 `getHeaderHeight()==0`；`setFloatProperty("header-height", 0)==1`；`getFloatProperty` 读回 0；`SetFloat(inst, lv, "header-height", 0)`/`GetFloat` 回环；JSON 布局 `"header-height":0` 加载后 `getHeaderHeight()==0`；Builder `setHeaderHeight(0)` 生效。
   - 负值（-1）、NaN/Inf 被忽略且保持原值（如先设 26 再设 -1 仍 26）；正数 26、小数 24.5 保留既有行为；0 高度下 MouseDown/MouseMove/MouseUp 不误入表头排序/分隔线 hover（y=0 边界）。
   - `header-height=0` 时 `hitTestRow(0)==0`（有行时）、`hitTestRow(-1)==-1`；`hitTestColumnDivider(x,0)==-1`；`header-height=1` 时 y=0 属于表头、y=1 属于数据区（`hitTestRow(0)==-1`）；列头 leadingControl 在 26px 可见、1px/0px 隐藏且 rect 宽高 `>=0`（无负尺寸）。
   - **注意测试实例**：`hitTestColumnDivider`/`ListViewBeginColumnResize`/`ListViewUpdateColumnResize` 等要求 `m_isCreated==1`；`test_listview.cpp` 既有不挂树 `g_probe` 未 `create()` 会导致恒返回 -1/false。上述属性/命中/列宽/槽可见性断言必须使用已 `create()`（或 `ListViewBuilder::build()` / C ABI `CreateListView` / `runCabiChecks` 中已创建）的 ListView 实例，不得直接复用未创建的 `g_probe`。
   - 0 高度下鼠标按下 y=1 命中行并选择；滚轮事件能改变滚动（验证 scroll range/dataH 使用全高）；键盘 End/Home/ensureRowVisible 正常；无除零。
   - 0 高度下程序化列宽：`ListViewBeginColumnResize(lv, col, x)` / `UpdateColumnResize(lv, x+dx)` / `EndColumnResize(lv, true)` 正常改变列宽（不依赖 y 命中）；`hitTestColumnDivider(...,0)==-1` 只关闭运行时拖拽入口。
   - Mode::Multi→Single 切换后列头 leadingControl `getVisible()==false`（不存在残留可见/可命中槽）；切回 Multi 且 headerHeight>8 时恢复可见/正确 rect。
2. **C ABI / Binding 路径**：`test_listview.cpp::runCabiChecks()` 追加 `SetFloat/GetFloat("header-height",0)`、`ListViewHitTestColumnDivider` y=0 返回 -1、清空/恢复正数后列头文本/排序点击仍正常；`test_fromsource_cabi.cpp` 增加 JSON `header-height:0` ListView 加载+FindControl+属性/点击冒烟（DLL 模式三后端）；`test_release_binding_probe.cpp` 追加 `Control::SetFloat(PropertyNames::kHeaderHeight, 0)`/`GetFloat` 0 与恢复正数 roundtrip（Binding 路径）。
3. **既有行为回归**：`test_listview` 既有断言（实施前运行记录基线；当前 `CHECK` 调用约 64 条，不含宏定义）、`test_layout`、`test_cr_slot_controls`、`test_cr_components*` 相关控件测试、`test_cr_tooltip`（ListView 截断 tooltip）全部通过。

### 6.2 像素探针（新 `test/test_cr_listview_header_clip.cpp`）

- 统一窗口/背景/font/scale；绘制后调用 `UICornerstone_CaptureControl`（或 `CaptureRect`）读取 RGBA 像素，使用高对比纯色（表头背景红、行背景绿、选中蓝等）避免字体抗锯齿歧义；网格线颜色用 `ListView` 内部固定默认 `m_gridlineColor`（`SColor(55,55,62)`，源码 `include/ListView.h:337`）或采样已知网格线像素，不假设可配置颜色；辅助函数按控件相对坐标取像素/扫描区域颜色。`TestRunMain` + `auto=5` + shell `timeout 90` 运行。
- 用例（至少覆盖）：
  1. **multi 26px + 整行/非整行滚动**：多列（含可排序列/列分隔线），`row-height=24`；通过真实 `UI_EVENT_MOUSE_WHEEL`（`UI_EVENT_WHEEL_DELTA` 位于 `data+0`、鼠标 x/y 位于 `data+4/+8`）注入；源码 `nv = clamp(m_scrollOffsetV - scrollY * rowHeight * 3, 0, vMax)`，故**负值向下滚动**：`scrollY=-1` 得 72px（3 行，整行偏移），`scrollY=-0.5` 得 `int(0.5*24*3)=36px`（1.5 行，半行偏移），`scrollY=-2` 得 144px/6 行；分别覆盖首行部分可见、中间行、末行越界（clamp 到 max）+ 选中/hover 行跨越边界。**正向滚动用例**：先 `scrollY=-1`（72px）再 `scrollY=+0.5` → 36px（1.5 行）；从 0 注入 `scrollY=+0.5` 被 clamp 在 0（不出现负偏移/空白）。扫描表头 `[0,26)` 区域（排除已知表头文字/图标及列右缘分隔线 x 列）不含任何行背景/选中/悬停/单元格文本/阴影色；列右缘表头分隔线仅按后续几何断言检验（与数据竖网格线同色同 x，不纳入“无网格线像素”扫描）；**几何校验竖线**：表头裁剪区为半开 `[oy, oy+headerH)`；`drawLine` 端点像素栅格化由各后端决定，断言只取无歧义内部/背景取样：列右缘分隔线 x 处线色仅断言内部 `y=2..23`（26px 表头、lineInset=2），表头带顶部背景取 `y=0..1`、底部背景取 `y=25`（避开可能含端点的 y=24，不在该点硬断言颜色；如需覆盖 y=24 须在三后端实测后统一校准，或仅断言它为线色/背景色之一），且顶部/底部背景断言须同时在列右缘分隔线 x 列执行（确保表头分隔线不越界、数据竖网格线同色同 x 未泄漏进表头）；数据竖/横网格线只出现在 `dataClip` 内（y>=26）；表头下沿下方 1px 数据区（y=26）出现行背景/文本像素，证明数据区未过度裁剪。
  2. **multi 1px 表头**：`header-height=1`、滚动偏移为 36px（`scrollY=-0.5` 非整行）；表头 clip 为半开 `[0,1)`：列右缘分隔线 x 处 y=0 像素在所在后端先实测校准 `drawLine` 端点栅格化——若实测端点正常则断言为满高 1px 分隔线色；若某后端端点取整落空，可允许 `y=0 ∈ {分隔线色, 表头背景色}` 之一并记录校准结果（但绝不得为数据行像素），其他表头采样像素保持表头背景色、不被数据行覆盖；因 `hfh > headerScreenH` 标题/排序箭头/阴影被跳过，列头文字/图标不出现越界像素、列头图标槽隐藏无负尺寸；y=1 起为数据区（不再称 y=0..1 均在表头）。
  3. **表头 0px 无表头**：`header-height=0`、多列 + 选中行 + 行背景纯色，此子用例**关闭 gridlines/horizontal-gridlines**（避免数据竖网格线与表头分隔线同色混淆）；扫描 y=0 起首行区域为数据行色（非表头背景色）；无任何表头分隔线/标题/列头图标像素；点击 y=0/1 命中行；负 `scrollY` 滚轮滚动后仍从 y=0 开始绘制；`header-height` 在 C ABI/JSON/Binding 路径均生效。
  4. **网格线 + 边界**：`gridlines=true` + `horizontal-gridlines=true`，部分滚动/首行部分可见/末行越界；按上述几何校验确认表头分隔线范围与数据竖网格线不越界混同（同色同 x 用 y 范围区分）；数据区边界处线条被截断且表头列分隔线保持完整。
  5. **行子控件/列头图标**：行 leadingControl/cellControl（纯色块或 Shape/Button）跨越表头边界时，表头区域保持表头色、数据区可见部分正常；`header-height=26` 列头 leadingControl 可见、`1`/`0` 时隐藏。
  6. **缩放、模式与 tooltip 裁剪**：xScale=yScale=2 时表头带 52px（26*2）裁剪正确、数据从 52px 开始且不被表头覆盖；xScale=2/yScale=1 非等比缩放时（该子用例使用足够大 `header-height` 如 52px 或调小字号，使 `hfh <= headerScreenH` 标题不被低高度跳过规则跳过）列头 leadingControl 槽与标题起点按 `(kTextLeftPad + slotSize + kIconSlotInset) * sx` 对齐、标题不与槽重叠；single 模式无表头/从 0 开始不变；`header-height > 控件高` 时无越界崩溃/像素泄漏；tooltip 边界验证（表头区 hover 滚动后隐藏单元格位置不弹单元格 tooltip；行 leadingControl/cellControl 伸入表头时表头区不弹其 tooltip；验证 `addCandidate` 传入与 `dataClip`/`headerClip` 求交及子控件 `pushCandidateClipRect/popCandidateClipRect` 作用域）使用 `Debug_SetMousePosition`，仅在 Debug 构建执行（Release 该 API 返回 0，不将 tooltip 正向显示作为 Release 硬断言；可扩展/回归 `test_cr_tooltip` 既有 Debug 断言）；Release 仍执行其余像素/裁剪断言。
- 像素探针运行矩阵：`test_cr_listview_header_clip` 与 `test_listview` 在 **SDL3/SFML/raylib 的 Debug 与 Release 六种组合**全部构建并运行通过；`test_fromsource_cabi`（含 header-height=0 冒烟）同矩阵通过；`test_release_binding_probe` 在 SDL3 Debug/Release 运行（新增 Binding 断言）。SDL3 Debug 全量回归记录实际结果。用户手册截图复用 §7 布局/`manual_shots` 输出。
- **构建注册与回归路径**：`test/CMakeLists.txt` 的 `UI_TEST_EXECUTABLES` 显式加入 `test_cr_listview_header_clip`（否则不会构建/回归）；验收时确认新 exe 出现在实际全量扫描输出且 PASS。注意 `testing_scripts/run_regression.sh` 当前硬编码扫描 `build/test/Debug`，与本项目实际 SDL3 构建树 `build/sdl3/test/Debug` 不一致：验收按 `build/sdl3/test/Debug` 执行等价 `test_*.exe auto=5` 全量扫描并保存日志，不虚称旧脚本自动扫描；若实施时同步给脚本增加可选构建目录参数（保留默认兼容），需在本节记录并验证输出包含新 exe。

### 6.3 tools/schema 回归

- `cmake -S tools -B build/tools && cmake --build build/tools --config Debug` + `ctest --test-dir build/tools -C Debug --output-on-failure` 既有 **79/79** 不回归（`docs/schema` 仅加说明不改校验结构）。
- 在仓库根目录运行完整校验命令（Debug/Release 仅替换 exe 路径；显式指定仓库 schema 与生成头路径，`ctest` 的 `layouts_strict` 亦使用这些路径）：`build/tools/Debug/validate_layout.exe --strict --schema=docs/schema/declarative-ui.schema.json --property-names=build/tools/generated/PropertyNames.h layouts/p066_listview.json`，并分别对新增 `layouts/cr_listview_header_default.json` / `layouts/cr_listview_header_height_0.json` 执行同一命令；或直接 `ctest --test-dir build/tools -C Debug -R layouts_strict --output-on-failure`（Release 对应 `-C Release`）。`layouts_strict` 自动扫描 `${repo}/layouts/*.json`，新增后随该测试一起验证；ctest 测试项总数仍保持 79。

### 6.4 发布交付与设计器子模块同步

1. 完成 SDL3/SFML/raylib 的 Debug/Release 六组合构建与测试（§6.1/§6.2/§6.3），保存各组合/全量扫描日志与计数。
2. 运行 `build_scripts/make_release.bat` 更新 `release/`（三后端 DLL/导出头/用户手册/新增截图 `docs/assets/controls/listview-header-default.png`、`listview-header-height-0.png`、`listview-header-clip.png` 与 `docs/schema/declarative-ui.schema.json` 等发布内容），核对 `release/` 内文档/截图/schema 与工作区一致、无旧截图残留。
3. 运行 `python testing_scripts/check_release_headers.py` PASS（PropertyNames 仍 803，无新增公共头/符号）。
4. 仅经既有发布交付通道将 `release/ → D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone` 同步（robocopy /MIR，沿用既有通道并保留子模块根 `.git`/`LICENSE`/`README.md`，不得删除子模块元数据），记录同步时间、文件清单/哈希或差异核对结果；同步后运行 `python testing_scripts/check_release_headers.py --submodule-root D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone` PASS；设计器仓库其它目录严格不写、不 commit/push。
5. 在 requirements 镜像引擎项记录交付验证结果并将引擎项置 `closed`；设计器随后移除 `#752/#753` 并把设计器项置 `closed`（由设计器会话执行）。

## 7. 用户手册、示例与截图计划

> AGENTS 用户手册控件截图要求：默认外观 + 属性变化对比截图；截图来自实际引擎渲染；示例布局/生成说明保存在仓库；同一控件统一尺寸/背景/缩放/字体；同一对比图仅改变目标属性。

1. **`docs/controls/listview.html`**：
   - `header-height` 属性表说明：默认 28；`0` 表示 multi 模式不绘制内置表头（数据区从顶部开始，适合自绘/外部列标题）；负数/非有限值忽略；列头 leadingControl 槽宽为 `max(0, header-height - 8)`，过低/0/单列模式隐藏；滚动/选中/子控件绘制严格裁剪在表头下方。
   - 新增“4.13.12 无内置表头（header-height=0）”：JSON/C++/CABI/Binding 最小示例（外部 Label 列标题 + ListView `"header-height": 0`），说明 y=0 起点命中/滚动；无内置表头时 `ListViewHitTestColumnDivider` 返回 -1、运行时拖拽关闭，但程序化 `ListViewBeginColumnResize/Update/End` 仍可用于外部自绘表头拖动；4.13.9 同步此语义。
   - 4.13.11 槽说明补：列头 leadingControl 在低高度（槽尺寸<=0）/0 高度/单列模式隐藏且不命中；行子控件受数据裁剪但保持既有 rect 命中模型（如需裁剪命中另行评估）。
   - 截图（统一窗口尺寸、背景、字体、缩放；实际引擎渲染）：
     - 保留现有默认外观截图 `docs/assets/controls/listview-overview.png`（既有资产；不因本 CR 改写，除非独立需要刷新）。
     - 新增同布局属性对比对（唯一差异 `header-height`；两布局均**不含外部列标题 Label**，避免 default 图出现双标题；外部自绘表头示例单独由 `layouts/cr_listview_header_external.json` 提供，不用于此对比对）：
       - `docs/assets/controls/listview-header-default.png`：默认 `header-height=28`（修改前；同尺寸/背景/字体/缩放/列/行）。
       - `docs/assets/controls/listview-header-height-0.png`：`header-height=0`（修改后，正文与 default 成对展示并注明只有 `header-height` 不同，数据区整体上移）。
     - 新增 `docs/assets/controls/listview-header-clip.png`：部分滚动时原生表头完整、数据在边界截断（实际引擎渲染，可由 `_wheel` 注入生成）。
2. **可复现布局与生成命令**（唯一路径定稿）：
   - 纯布局（入 `layouts/`，由 `layouts_strict` 自动 `--strict` 校验）：
     - `layouts/cr_listview_header_default.json` 与 `layouts/cr_listview_header_height_0.json`：除 `"header-height": 28` vs `0` 外内容逐键一致（同一 ListView rect/columns/rows/样式/选中/字体；**无外部 Label**），用于对比图与手册无表头基础示例。
     - `layouts/cr_listview_header_external.json`：外部自绘表头示例（Panel 内 Label 行列 + `header-height:0` ListView），供手册 4.13.12 示例运行/`--strict` 校验（不要求额外截图；如生成需同规范并在 README 登记）。
   - 截图生成命令记入 `docs/controls/listview.html`，并更新现有 `testing_scripts/shot_layouts/README.md`（补充 `_wheel` 命令与 `manual_shots` 探针元数据说明）：
     - 默认/无表头对比：`testing_scripts/manual_shots.exe` 分别加载 `layouts/cr_listview_header_default.json` / `layouts/cr_listview_header_height_0.json` 生成 `Temp/listview-header-default.bmp` / `Temp/listview-header-height-0.bmp`，转 PNG 覆盖 `docs/assets/controls/` 对应文件。
     - 部分滚动截图：`testing_scripts/shot_layouts/cr_listview_header_clip.json`（同基础布局 + `"_wheel": [{ "x": <控件中心x>, "y": <控件中心y>, "scrollY": -0.5 }]` 元数据）由扩展后的 `manual_shots` 生成 `Temp/listview-header-clip.bmp` → `docs/assets/controls/listview-header-clip.png`；`manual_shots.cpp` 加载前 `doc.erase("_wheel")`（与其他 `_` 元数据一致，不进入布局解析），在 `LoadLayout` 后、渲染前每条注入 `UIEvent{type=UI_EVENT_MOUSE_WHEEL, UI_EVENT_WHEEL_DELTA=scrollY (data+0), UI_EVENT_WHEEL_MOUSE_X=x (data+4), UI_EVENT_WHEEL_MOUSE_Y=y (data+8)}` 并 `ProcessEvents`；`scrollY` 按 ListView 源码符号传负值向下滚动。
   - 示例可运行性：手册 4.13.12 外部表头示例使用 `layouts/cr_listview_header_external.json`；无表头基础示例使用 `layouts/cr_listview_header_height_0.json`，均可 `validate_layout --strict` 与 `LoadLayout` 加载；C++/CABI/Binding 片段与 `test_listview.cpp`/`test_release_binding_probe.cpp` 一致；修改后跑 `tools/ctest` 布局自检。
3. **`docs/appendix/properties.html`、`docs/appendix/declarative-syntax.html`、`docs/appendix/binding.html`**：同步 `header-height` 0 语义与裁剪保证；Binding 章节注明 `SetFloat(PropertyNames::kHeaderHeight, 0)` 生效。
   **`docs/assets/controls/README.md`**：登记新截图与 `layouts/cr_listview_header_default.json` / `cr_listview_header_height_0.json` / `cr_listview_header_external.json`；`manual_shots` 探针元数据列表/白名单加入 `_wheel`（`{x,y,scrollY}`，负值向下），并指向 `testing_scripts/shot_layouts/README.md` 命令。
4. **`docs/schema/declarative-ui.schema.json`**：`header-height` 增加 description 说明 0=无内置表头、负值忽略（不改变 type/校验结构）；release/tools/schema 同步。
5. **`design/ListView_Design.md`**：同步 `headerHeight=0` 合法语义、表头/数据分层裁剪、低高度/单列列头槽隐藏说明（修订注记 v11 或对应当前版本）。
6. **`README.md`**：更新测试清单（`test_listview`/新增像素探针/新增断言实测数）与 CR 记录；`design/API_Mapping_Table.md` 无新接口/属性键，可在 CR 补充表登记 bug 修复。

## 8. 兼容性、风险与限制

1. **行为兼容**：默认 `headerHeight=28`、正数/小数高度、single 模式、排序/选择/滚动/cellControls/内联编辑/列宽 API 保持；仅修复表头污染并新增 0 合法值。`header-height<0` 原被忽略，现仍忽略；`header-height=0` 从“忽略”变为“启用无表头”，属 CR 要求的预期变更。
2. **像素/绘制性能**：增加少量 clip push/pop（表头/数据/子控件分类），但既有整控件 clip 保留；子控件分类通过 `syncChildControls` 维护的 `m_headerSlotControls` 成员集合做 O(1) 查询，不在 draw 中新建容器/每帧堆分配；整体绘制复杂度仍 O(可见行×可见列)，无性能回归。
3. **子控件事件命中**：本次仅修复绘制裁剪和表头命中/无表头模式交互；行子控件部分处于表头下方时其事件派发仍按现有 `m_children` rect/visibility 模型（未新增子控件命中裁剪）。若后续发现隐藏部分仍接收点击，可另立 CR 引入统一命中裁剪（不在本 CR 过度扩展）。
4. **缩放**：裁剪使用 `dr`/`sy` 计算屏幕坐标，避免本地/屏幕坐标混用；须在 scale=2 用例验证；`header-height` 超高时按控件高度 clamp，防止负高度/越界。
5. **平台后端**：裁剪接口 `RenderDevice::pushClipRect/popClipRect` 三后端已一致支持（ListViews 既有使用）；像素探针以三后端实际运行验证，不依赖字体像素精度（纯色区扫描）。
6. **设计器临时规避**：`#752/#753` 在引擎交付前保留；引擎交付后由设计器移除外部列表头/1px 遮罩并回归组件部件弹窗/`main_layout --strict`/auto=2。

## 9. 验收对照

| CR 需求 | 设计章节 | 验收方式 |
|---|---|---|
| 数据区（行背景/文字/网格/子控件/编辑）严格裁剪到表头下方，表头自身裁剪 | §4.2–4.3 | 新像素探针 `test_cr_listview_header_clip` + 既有 `test_listview` |
| 覆盖 26px/1px、整行/非整行偏移、首/末行、选中/悬停、网格线 | §6.2 | 像素探针逐项断言 + 截图 |
| `header-height=0` 合法：无表头、数据从 y=0、行命中/滚动/程序化列宽 API 正常、零高度无除零错位；运行时分隔线命中返回 -1/拖拽关闭（设计器 2026-12-29 已确认，确认项 2，见 §11） | §4.1、§4.4、§11 | 属性/命中/滚动 C++/CABI/JSON/fromsource + 像素探针 + Binding probe |
| 保留正数/小数高度既有行为、不改 C ABI/Binding 形态 | §3.2、§8 | 既有 test_listview/全量回归/三后端构建 |
| 测试/文档/示例/截图/schema 同步与发布交付 | §5–7、§6.4 | `test/CMakeLists.txt` 注册新探针；SDL3/SFML/raylib Debug/Release 全部验证；tools 79/79（含新增布局 strict）；手册对比截图可复现；`release/` 更新与 `check_release_headers.py` PASS，仅经交付通道同步设计器 submodule 并核对 |

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-29 | 初稿：基于设计器 CR20261229002（用户反馈 + auto=2 实测 + 只读源码核对）完成根因、分层裁剪、`header-height=0` 语义与命中/槽布局设计、像素探针与手册截图/文档计划；待独立文档检视与设计器/用户评审；未实施源码/测试/文档/release。 |
| v1.1 | 2026-12-29 | 吸收**第 1 轮独立文档检视**（结论：有阻塞问题；全局 3 阻塞 + 13 非阻塞，其中本 CR 1 阻塞（新探针未注册 CMake））整改：`test_cr_listview_header_clip` 显式加入 `test/CMakeLists.txt` `UI_TEST_EXECUTABLES`；`scrollY` 测试配方/`m_headerSlotControls` O(1) 分类/列分隔线 clamp/列标题槽隐藏不让位/tooltip 交后矩形登记/Single 低高度槽隐藏/0 高度程序化列宽语义/Mouse 守卫/手册 4.13.9/4.13.11/`ListView_Design.md`/同布局截图命名等；记录待补轮次见 v1.2。 |
| v1.2 | 2026-12-29 | 吸收**第 2 轮独立文档检视**（结论：有阻塞问题；4 阻塞 + 13 非阻塞）整改：①修正滚轮 `scrollY` 符号（负值向下滚动：`-1`→72px、`-0.5`→36px、`-2`→144px），同步截图 `_wheel` 与镜像/历史；②补记第 1/2 轮独立文档检视结论/整改/版本与 §11 记录；③低高度表头跳过标题/箭头/阴影、表头元素垂直位置改用 `headerScreenH`；④tooltip 边界断言限定 Debug，Release 仅保留其余像素断言；⑤网格线使用实际固定色/header=0 子用例关闭网格线；⑥`test_release_binding_probe` 补 Binding `header-height=0` roundtrip；⑦澄清对比布局不带外部 Label、另设 external 示例布局；`manual_shots` `_wheel` 删除键/事件载荷布局明确；⑧回归脚本路径差异说明、隐藏子控件派发措辞、槽可见条件统一、4.13.12 小节编号与无表头列宽语义待确认项；待第 3 轮独立文档检视与设计器/用户评审。 |
| v1.3 | 2026-12-29 | 吸收**第 3 轮独立文档检视**（结论：有阻塞问题；全局 3 阻塞均属 CR29001/历史记录；本 CR 无新阻塞，另若干非阻塞）整改：修正 `m_gridlineColor` 行号 `include/ListView.h:337`；表头/数据同色竖线增加 y 范围几何断言；补正向滚动 `scrollY=+0.5`（72→36px）与 0 向上 clamp 用例；`test_listview` 命中/列宽断言改用已 `create()` 实例；行子控件 tooltip 候选绘制用 `pushCandidateClipRect/popCandidateClipRect` 裁剪并补断言；`docs/assets/controls/README.md` 登记新截图/布局与 `_wheel` 白名单；`headerSlotVisible` 纳入控件高度/scale 条件；§9 列宽验收措辞与正文/确认项统一；修正 v1.1 阻塞计数口径；待第 4 轮独立文档检视与设计器/用户评审。 |
| v1.4 | 2026-12-29 | 吸收**第 4 轮独立文档检视**（结论：1 阻塞属 CR29001 §3.2 范围矛盾；本 CR 无阻塞，另若干非阻塞）整改：`headerSlotVisible` 说明 `headerScreenH>0` 仅为必要条件（1..8px 槽不显示）；`m_headerSlotControls` 改用 `std::unordered_set` 平均 O(1)；表头裁剪区按半开区间说明（线色内部 y=2..23、顶部背景 y=0..1、底部背景 y=25；1px 仅 y=0 为表头/y=1 起数据；端点 y=24 的精确归属 v1.5 已进一步明确不硬断言）；`shot_layouts/README.md` 改为更新现有文件；待第 5 轮独立文档检视与设计器/用户评审。 |
| v1.5 | 2026-12-29 | 吸收**第 5 轮独立文档检视**（全局 1 阻塞属 CR29001 §3.2 范围矛盾；本 CR 无阻塞，另非阻塞：发布交付计划缺失/头部约束文件清单不完整、像素线端点与半开表述不严谨、v1.1 过渡稿未落镜像、requirements 空行）整改：头部约束补全 `include/ListView.h`/测试/布局/截图脚本/文档/schema/release 范围；§5 增发布交付行并新增 §6.4（三后端六组合构建 → `make_release` 更新 release DLL/头/手册/截图/schema → `check_release_headers.py` PASS/内容核对 → 仅经交付通道同步设计器 submodule 记录哈希差异 → 设计器移除 `#752/#753`）；§6.2 明确半开仅指裁剪区 `[oy, oy+headerH)`、`drawLine` 端点由后端决定，断言线色仅取内部 y=2..23、顶部背景 y=0..1、底部背景 y=25（y=24 不硬断言或须三后端校准）；§9 验收补发布交付；待第 6 轮独立文档检视与设计器/用户评审。 |
| v1.6 | 2026-12-29 | 吸收**第 6 轮独立文档检视**（全局 2 阻塞均属 CR29001；本 CR 无阻塞，另 5 项非阻塞：表头扫描与同色同 x 列分隔线冲突、§6.4 同步未保留子模块 `.git`/`LICENSE`/`README.md` 及缺 `--submodule-root` 校验、single 表述与 Multi→Single 槽隐藏修正需统一、LayoutParser 范围口径、两处行号微差）整改：§6.2 表头扫描排除列右缘分隔线 x 列并补单元格文本/阴影色，列分隔线仅按几何断言检验；§6.4 明确沿用既有交付通道保留子模块 `.git`/`LICENSE`/`README.md`，同步后 `python testing_scripts/check_release_headers.py --submodule-root D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone` PASS；§3.2 single 正常路径不变 + Multi→Single 残留列头槽按 §4.1 修正隐藏；约束/§5 明确 `src/LayoutParser.cpp` 仅允许注释/核对不改行为；校正 `cellRectLocal` 行号引用 `1496-1515`；待第 7 轮独立文档检视与设计器/用户评审。 |
| v1.7 | 2026-12-29 | 吸收**第 7 轮独立文档检视**（全局 1 阻塞属本 CR §10 v1.6 表格行内换行/残留 T10 引用；另非阻塞：`--submodule-root` 缺必填参数值、列右缘分隔线 x 列背景断言、1px 线端点栅格化校准、非等比缩放标题让位公式等）整改：合并修复 §10 v1.6 为单行完整表格并删除 T10 残留，补本 v1.7 行；§5/§6.4/v1.6 命令改为完整 `python testing_scripts/check_release_headers.py --submodule-root D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone`；§4.1 标题让位公式改为按 X 缩放 `tx = x + (kTextLeftPad + slotSize + kIconSlotInset) * sx` 并在 §6.2 增 `xScale=2/yScale=1` 非等比缩放断言；§6.2 补列右缘分隔线 x 列在 y=0..1/25 亦须表头背景色断言；1px 表头断言先三后端实测校准端点（允许线色/背景色之一但不得为数据像素）；待第 8 轮独立文档检视与设计器/用户评审。 |
| v1.8 | 2026-12-29 | 吸收**第 8 轮独立文档检视**（结论：通过/无阻塞，另 4 项非阻塞建议：CR29001 §8.4(b) 复合键措辞/第 7 轮计数/§7 CppBinding 旧描述改写、本 CR §6.3 validate_layout 命令路径）整改：§6.3 校验命令改为实际产物 `build/tools/Debug/validate_layout.exe --strict ...`（Release 对应 `build/tools/Release/validate_layout.exe`）；同步修正 §11 第 7 轮非阻塞计数口径为全局 7 项（本 CR 4 项）；待第 9 轮独立文档检视与设计器/用户评审。 |
| v1.9 | 2026-12-29 | 吸收**第 9 轮独立文档检视**（结论：通过/无阻塞，另 7 项非阻塞；本 CR 3 项：validate_layout 缺 `--schema`/`--property-names` 仍不可执行、`_manual` 元数据名称不存在、xScale=2/yScale=1 标题可能因低高度规则被跳过）整改：§6.3 给出仓库根目录完整命令 `build/tools/Debug/validate_layout.exe --strict --schema=docs/schema/declarative-ui.schema.json --property-names=build/tools/generated/PropertyNames.h <layouts...>`（Release 替换 exe）及 `ctest -R layouts_strict` 入口；§5/§7 将 `_manual` 改为 `manual_shots` 探针元数据列表/白名单；§6.2 非等比缩放子用例明确使用足够大 `header-height`（如 52px）或调小字号保证 `hfh <= headerScreenH` 标题可观测；待第 10 轮独立文档检视与设计器/用户评审。 |
| v1.10 | 2026-12-29 | 吸收**第 10 轮独立文档检视**（结论：通过/无阻塞，另 1 项非阻塞属 CR29001：其 TabControl onlyChild 核心用例依赖本 CR `header-height=0` 先落，已在其 §5/§6.1 补同批顺序与 Single/大字号备选；本 CR 正文无改动，仅同步版本与评审记录）；待第 11 轮独立文档检视与设计器/用户评审。 |
| v1.11 | 2026-12-29 | 记录**第 11 轮独立文档检视**结论：**通过（无问题，0 阻塞、0 非阻塞）**；本 CR 正文无变更，仅同步闭环记录与评审状态，可提交设计器/用户评审；待评审；未实施。 |
| v1.12 | 2026-12-29 | 记录**设计器评审**（`Temp/CR20261229001_29002_设计器设计评审意见.md`）：结论**通过（无阻塞项，无新增非阻塞问题）**；确认项 2（`header-height=0` 时 `ListViewHitTestColumnDivider` 返回 -1、运行时表头分隔线拖拽关闭，外部自绘表头由调用方命中并调用程序化列宽 API `ListViewSetColumnWidth`/`ListViewBeginColumnResize/Update/End`；原生表头 `header-height>0` 分隔线 hover/拖拽保持正常）**接受**；设计器交付后将移除组件部件弹窗 `#752/#753` 外部列标题/1px 遮罩并回归；设计内容和测试/发布计划无变更；用户确认进入实施；待实施完成后补实施/验证记录。 |
| v1.13 | 2026-12-30 | 实施记录（§12）：按 v1.12 完成 ListView 表头/数据分层裁剪与 `header-height=0` 语义；新增像素探针/属性与 Binding 往返断言/手册截图/布局/schema 已刷新；三后端六组合与 tools 校验通过；`make_release` 更新 `release/` 并同步设计器 submodule（299 文件 0 差异）；设计器可移除 `#752/#753` 联调；待独立代码检视闭环。 |
| v1.14 | 2026-12-30 | 吸收**第 1 轮独立代码检视**整改：像素探针新增 1px 分隔线 x 列断言、`header-height > 控件高`、顶部正向滚轮 clamp/末行 vMax clamp（phase 10→13；Debug **37→49**、Release **32→44**）；`docs/controls/listview.html` 4.13.12 补外部表头示例/C++/C ABI/C++ Binding 示例/截图复现命令与 4.13.4 槽宽 clamp；`docs/cpp-binding.html` 补 CR29002 说明；ownerImpl 生命周期说明补充；待第 2 轮独立代码检视复核。 |
| v1.15 | 2026-12-30 | 吸收**第 2 轮独立代码检视**整改：`docs/controls/listview.html` 4.13.12 截图命令工作目录修正为 `testing_scripts/shot_layouts/`；外部表头示例改为与 `layouts/cr_listview_header_external.json` 逐键一致的完整可加载 JSON（主题/颜色/网格线/选中行/6 行，经 JSON 解析相等校验）；像素探针 phase 1 补 `hitTestRow` 36px 偏移边界断言（计数保持 49/44）；`release/docs` 与 submodule 重新镜像同步（DLL 哈希不变）；待第 3 轮独立代码检视复核。 |
| v1.16 | 2026-12-30 | **第 3 轮独立代码检视通过（无阻塞）**；3 项非阻塞建议落实（§12.3 状态行更新为最终闭环、release validator 输出留存 `Temp/validate_layout_final.log`、Release `capture: ... -> FAILED` 为既有测试内诊断非断言失败）；引擎项 closed；设计器项 open 待移除 `#752/#753` 并回归；终态测试/发布/交付记录见 §12.2–§12.4。 |
| v1.17 | 2026-12-30 | 设计器只读检视引擎实施交付通过（无阻塞、未发现中风险回归）；设计器移除 #752/#753 外部列标题与 1px 遮罩、恢复默认 28px 原生表头并回归（Debug/Release/发布包 auto=2 1693/0、Debug auto=3 REPORT-OK、Debug auto=4/5/6/7 98/0、23/0、47/0、17/0、main_layout strict PASS、release 重打包）；设计器项 closed；requirements/history 镜像同步（§12.5）；未改引擎源码/测试/发布产物。 |

## 11. 评审记录

- **第 1 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（全局 3 阻塞：CR29001 两项、本 CR 1 项新像素探针未注册 CMake；另 13 项非阻塞）；已整改并升 v1.1（见 §10）。
- **第 2 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（4 阻塞：①CR29001 核心 captured/onlyChild 自毁 UAF，②CR29001 跨实例/weak 过期回调槽清理漏洞，③CR29002 滚轮 `scrollY` 符号反，④未记录第 1 轮检视/版本；另 13 项非阻塞）；已整改并升 v1.2（见 §10）。
- **设计器/用户评审确认项（已确认）**：`header-height=0` 时内置表头分隔线命中/运行时拖拽关闭（`ListViewHitTestColumnDivider` 返回 -1），外部自绘表头由调用方自行命中并调用程序化列宽 API（`ListViewSetColumnWidth`/`ListViewBeginColumnResize/Update/End` 仍正常）；原生表头 `header-height>0`（含默认 28）的分隔线 hover/拖拽保持正常。设计器评审（2026-12-29）**接受**该口径（确认项 2），确认满足 CR“列宽拖拽正常”；用户确认进入实施。
- **第 3 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（全局 3 阻塞均属 CR29001/历史记录；本 CR 无新阻塞，另若干非阻塞含网格线行号/几何断言/正向滚动/已创建实例/tooltip 行子控件/截图 README/槽条件/验收措辞）；已整改并升 v1.3（见 §10）。
- **第 4 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（1 阻塞属 CR29001 §3.2 范围矛盾；本 CR 无阻塞，另若干非阻塞：槽条件表述/`std::set` O(1) 笔误/像素区间重叠/README 措辞等）；已整改并升 v1.4（见 §10）。
- **第 5 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（全局 1 阻塞属 CR29001 §3.2 范围矛盾；本 CR 无阻塞，另若干非阻塞：发布交付计划缺失/头部约束文件清单不完整、像素线端点与半开表述不严谨、v1.1 过渡稿未落镜像/requirements 空行）；已整改并升 v1.5（见 §10）。
- **第 6 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（全局 2 阻塞均属 CR29001；本 CR 无阻塞，另 5 项非阻塞）；已整改并升 v1.6（见 §10）。
- **第 7 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（1 阻塞：§10 v1.6 修订记录表格行内换行且残留 CR29001 的 T10 引用；全局 7 项非阻塞中本 CR 4 项：`--submodule-root` 缺参数值、本 CR 分隔线 x 列背景断言/1px 端点校准/非等比缩放标题让位公式，另 3 项属 CR29001）；已整改并升 v1.7（见 §10）。
- **第 8 轮独立文档检视（2026-12-29，只读新会话）**：结论 **通过（无阻塞）**，另 4 项非阻塞建议（CR29001 三项、本 CR `validate_layout` 命令路径一项）；已整改并升 v1.8（见 §10）。
- **第 9 轮独立文档检视（2026-12-29，只读新会话）**：结论 **通过（无阻塞，有非阻塞建议）**；另 7 项非阻塞（本 CR 3 项：validate_layout 缺 schema/property-names、`_manual` 元数据名称不存在、非等比缩放标题可能被低高度规则跳过；CR29001 4 项）；已整改并升 v1.9（见 §10）。
- **第 10 轮独立文档检视（2026-12-29，只读新会话）**：结论 **通过（无阻塞，有非阻塞建议）**；另 1 项非阻塞属 CR29001（TabControl onlyChild 核心用例依赖本 CR `header-height=0` 先落，已在 CR29001 §5/§6.1 补同批顺序与备选）；本 CR 正文无改动，仅同步版本与记录，升 v1.10（见 §10）。
- **第 11 轮独立文档检视（2026-12-29，只读新会话）**：结论 **通过（无问题）**（0 阻塞、0 非阻塞）；可提交设计器/用户评审；已记录并升 v1.11（见 §10）。
- **设计器评审（2026-12-29，只读）**：评审对象 v1.11，意见 `Temp/CR20261229001_29002_设计器设计评审意见.md`；结论 **通过（无阻塞项，无新增非阻塞问题）**；确认项 2 接受；设计器项保持 open（待引擎交付后移除临时规避并回归）/ 引擎项 open（实施中，待实施交付）；用户确认进入实施。

## 12. 实施与验证记录

### 12.1 实施（2026-12-29 ~ 2026-12-30）

- `include/ListView.h`：新增私有成员 `std::unordered_set<Control*> m_headerSlotControls`（列头 leadingControl 快速分类；不改公共 API/ABI）。
- `src/ListView.cpp`：`setHeaderHeight(px)` 接受有限非负值（`std::isfinite(px) && px>=0`，0 合法；负值/NaN/Inf 保持原值），归零时清理表头 hover/拖拽状态并恢复默认光标；`draw()` 以 `headerScreenH = clamp(multi ? headerHeight*sy : 0, 0, dr.height)` 建 `headerClip`/`dataClip` 分层裁剪，表头背景/标题/排序箭头/列分隔线裁剪于 `headerClip`，数据行背景/文字/阴影/网格线/单元格控件/编辑框裁剪于 `dataClip`；低高度表头（`hfh > headerScreenH`）跳过标题/阴影/箭头/tooltip，列分隔线 `lineInset` 窄表头 clamp 满高；列头槽按 `m_headerSlotControls` 分类，`headerSlotVisible` 统一隐藏低高度（槽尺寸<=0）/0 高度/Single/零尺寸槽，标题让位按 X 缩放（`(headerSlotSize + kIconSlotInset)*sx`）；子控件按原顺序绘制，列头槽用 `headerClip`、行子控件/编辑框用 `dataClip` 并跳过不可见/零数据区，tooltip 候选/回调 clip 同步裁剪；MouseDown/Up/Move 增加表头高度守卫；`hitTestColumnDivider` 在 `m_headerHeight<=0` 返回 -1、区间 `[0, m_headerHeight)`；程序化列宽 API（`ListViewSetColumnWidth` / `Begin/Update/EndColumnResize`）保持可用。
- `src/LayoutParser.cpp`：核对后无需修改（JSON `header-height` 数值传入 `setHeaderHeight`，列头槽占位 `max(0, headerHeight-8)` 已兼容 0）。
- 未改 C ABI/Binding 形态；`PropertyNames.h` 未新增键。

### 12.2 测试与验证（2026-12-30）

| 验证项 | 结果 |
|---|---|
| `test_listview`（属性/命中/滚动/程序化列宽/槽可见性/CABI/CR29001 核心） | SDL3/SFML/raylib Debug/Release **100/0** |
| `test_cr_listview_header_clip`（26px 半行/正向滚轮/选中 hover/1px（含分隔线 x 列）/0px/header-height > 控件高/顶部正向滚轮 clamp/末行 vMax clamp/行子控件/2x/xScale=2 yScale=1/tooltip） | Debug **49/0**、Release **44/0**（三后端；Release 跳过 Debug-only tooltip 断言） |
| `test_fromsource_cabi`（JSON `header-height=0` 加载与程序化列宽冒烟，容差 0.01f） | SDL3/SFML/raylib Debug/Release 通过 |
| `test_release_binding_probe`（Binding `header-height=0` 往返与恢复 28；CR29001 扩展见 CR29001 §12.2） | SDL3 Debug/Release **154/0** |
| `test_tabcontrol`（CR29001 同批依赖 `header-height=0` 的 onlyChild 自毁用例） | 三后端 Debug/Release **53/0** |
| tools `ctest`（79 项含 `cr_listview_header_default/height_0/external` 的 strict 校验） | Release **79/79**、Debug **79/79** |
| 全量 SDL3 Debug 回归（126 个 `test_*.exe auto=5`，第 2 轮整改复测） | 126 OK / 0 FAILED |

### 12.3 文档、截图、Schema 与发布交付

- 用户手册：`docs/controls/listview.html` 更新 `header-height` 属性说明（有限非负/0 语义）、4.13.9/4.13.11 槽与命中说明，新增 4.13.12“表头/数据裁剪与 header-height=0 无表头示例”并嵌入三张实际引擎渲染截图（720×340：`docs/assets/controls/listview-header-default.png`、`listview-header-height-0.png`、`listview-header-clip.png`，可复现布局 `layouts/cr_listview_header_default.json` / `cr_listview_header_height_0.json` / `cr_listview_header_external.json`、`testing_scripts/shot_layouts/cr_listview_header_clip.json` + `manual_shots` `_wheel`）；`docs/appendix/properties.html`、`declarative-syntax.html`、`binding.html`、`capi.html`、`docs/cpp-binding.html` 同步语义；`docs/assets/controls/README.md` 与 `testing_scripts/shot_layouts/README.md` 登记截图/布局/`_wheel` 命令。第 1 轮检视整改：4.13.12 增补与 `layouts/cr_listview_header_external.json` 一致的外部自绘表头示例、C++/C ABI/C++ Binding 最小示例与三条 `manual_shots` 截图复现命令；4.13.4 槽宽改为 `max(0, header-height - 8)`；`docs/cpp-binding.html` 增补 `header-height=0`/裁剪语义说明；`docs/appendix/binding.html` 与 `design/CppBinding_UserManual.md` 增补 `Control` 包装不得超出所属 `UICornerstone` 实例生命周期说明。第 2 轮整改：4.13.12 截图命令工作目录由 `testing_scripts/` 修正为 `testing_scripts/shot_layouts/`；外部表头示例替换为与 `layouts/cr_listview_header_external.json` 逐键一致的完整可加载 JSON（含 theme/colors/gridlines/horizontal-gridlines/selected-index 与 6 行数据，经 JSON 解析相等校验）；上述文档已镜像同步至 `release/docs` 与设计器 submodule（Release DLL/tools 哈希不变）。
- 设计/映射文档：`design/ListView_Design.md` 同步 `headerHeight=0`、分层裁剪与槽隐藏；`design/API_Mapping_Table.md` 登记 bug 修复（无新接口/属性键）；`README.md` 更新测试条目与计数。
- Schema：`docs/schema/declarative-ui.schema.json` 为 `header-height` 补充 0 语义/负值忽略说明（type 不变）；`release/tools/schema/declarative-ui.schema.json` 与仓库一致；`release/tools/validate_layout.exe --strict --schema=docs/schema/declarative-ui.schema.json --property-names=release/tools/PropertyNames.h` 校验 3 个新布局 `errors=0 warns=0 -> PASS`。
- 发布：`make_release` 更新 `release/`（299 文件、docs 192 文件与仓库一致、Release DLL 哈希见 CR29001 §12.3，当前 `UICornerstone.dll` `c3a3647e…`）；同步设计器 `subModules/UICornerstone/`（299 文件 0 差异，保留 `.git`/`LICENSE`/`README.md`；`check_release_headers.py --submodule-root` PASS 803）；设计器已于 2026-12-30 移除 `#752/#753` 外部列标题/1px 遮罩、恢复默认 28px 原生表头并回归关闭（详见 §12.5）。
- 状态：设计器项 closed（2026-12-30 移除 `#752/#753` 并恢复默认 28px 原生表头、Debug/Release/发布包 auto=2 1693/0 与 Debug auto=3、Debug auto=4/5/6/7、strict、release 重打包通过）；引擎项 closed（2026-12-30 第 3 轮独立代码检视通过（无阻塞）；第 1/2 轮检视与整改见 §12.4；设计器验收记录见 §12.5）。

### 12.4 独立代码检视记录

- **第 1 轮独立只读代码检视（2026-12-30，全新会话）**：结论 **有阻塞问题**（源码实现本身未发现阻塞级缺陷；全局 3 阻塞 + 6 非阻塞）。
  - 阻塞 B2（本 CR）：像素探针未覆盖设计 §6.2 的 1px 表头分隔线 x 列校准、`header-height > 控件高`、末行越界 clamp 到 `vMax` 与从 0 正向滚动 clamp；已新增 3 个 phase（10→13）：phase 3 补 1px 两列右缘分隔线 ±1px 扫描（仅表头/网格色、禁止数据色且两列均可见线色）；phase 10 `header-height=300 > 控件高 160`（无数据像素、hitTestRow -1）；phase 11 顶部正向滚轮 clamp=0（首行选中保持可见）；phase 12 末行越界 `scrollY=-4` clamp 到 vMax=154（像素填充 + `hitTestRow(39)==6`/`hitTestRow(40)==7` 边界）；Debug **37→49**、Release **32→44**，三后端六组合全部通过。
  - 阻塞 B3（本 CR）：`docs/controls/listview.html` 4.13.12 补外部自绘表头完整示例（与 `layouts/cr_listview_header_external.json` 一致）、C++/C ABI/C++ Binding 最小示例与三条 `manual_shots` 截图复现命令；`docs/cpp-binding.html` 补 `header-height=0`/裁剪语义；4.13.4 槽宽改为 `max(0, header-height - 8)` 并注明低高度/single 隐藏。
  - 非阻塞整改：`docs/appendix/binding.html` 与 `design/CppBinding_UserManual.md` 补 `Control` 包装寿命不得超出所属 `UICornerstone` 实例；`test_listview`/`test_tabcontrol` `CHECK(true)` 改为可观测状态断言；实施记录/README/requirements/history 口径同步最终测试计数与日志。
- **第 2 轮独立只读代码检视（2026-12-30，全新会话）**：结论 **有阻塞问题**（仅 1 项文档阻塞属本 CR B3 整改残留；源码、测试、发布交付无阻塞级问题；B2 已闭合）。整改：
  - 阻塞：`docs/controls/listview.html` 4.13.12 截图命令工作目录由 `testing_scripts/` 修正为 `testing_scripts/shot_layouts/`（`../../layouts/...` 与 `cr_listview_header_clip.json` 均可解析）；外部表头示例替换为与 `layouts/cr_listview_header_external.json` 逐键一致的完整可加载布局 JSON（含 theme/colors/gridlines/horizontal-gridlines/selected-index 与 6 行数据；`json.loads` 与文件逐键相等），并同步 `release/docs` 与设计器 submodule（DLL/tools 哈希不变、headers 803 PASS、release validator 3 布局 PASS）。
  - 非阻塞：`test/test_cr_listview_header_clip.cpp` phase 1 在现有 CHECK 中并入 `hitTestRow(26)==1/37==1/38==2` 验证 36px 偏移（计数保持 Debug 49/0、Release 44/0）；`test/test_listview.cpp` 核心自毁用例释放测试强引用并以 `weak_ptr::expired()` 验证派发返回后析构（计数保持 100/0）；旧失败临时日志已清理；`make_release` 历史中文注释告警说明见 CR29001 §12.3。
  - 复测：三后端 Debug/Release `test_cr_listview_header_clip` 49/0（Debug）/44/0（Release）、`test_listview` 100/0；全量回归见 §12.2。
- **第 3 轮独立只读代码检视（2026-12-30，全新会话）**：结论 **通过（无阻塞）**；确认第 2 轮文档阻塞/非阻塞全部闭合（4.13.12 命令工作目录、外部完整可加载 JSON 与布局逐键一致、phase 1 hitTestRow 边界、旧失败日志清理、发布脚本告警说明、`test_listview` 强引用释放），最终记录/源码/测试/资产/发布/日志/编码一致；3 项非阻塞建议处理：§12.3 状态行已更新为最终闭环（v1.16）；release validator 输出留存 `Temp/validate_layout_final.log`（3 个新布局 PASS）；Release `capture: ... -> FAILED` 为既有测试内截图诊断非断言失败（`pass=100 fail=0`）。引擎项 closed；设计器项 open 待移除 `#752/#753` 并回归关闭。

### 12.5 设计器验收与闭环（2026-12-30）

- 设计器对引擎实施交付只读检视：结论 **通过（无阻塞问题、未发现中风险回归）**（`D:\GitSpace\CornerstoneDesigner\Temp\CR20261229001_29002_引擎实施设计器检视意见.md`）；核对 ListView 分层裁剪、低高度处理、`header-height=0`、列头槽隐藏、命中与程序化列宽、子控件/tooltip 裁剪、测试、文档/截图/schema、`release/` 与 `subModules/UICornerstone/`（299 文件 0 差异、`UICornerstone.dll` `c3a3647e…`）均通过。
- 设计器移除临时规避（只读核对自设计器报告与 `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md`，引擎未写入设计器仓库）：`src/CanvasPane.cpp` 移除外部三列 Label、`header-height=1` 覆盖与 1px 遮罩 Panel，部件列表改为 `ListView(20, 520, 560, 132)` 默认 28px 原生表头；`include/Designer/CanvasPane.h` 移除 `m_compPartsHeaderCover`；m3 断言更新为原生表头高度≥28、列表高度≥120（计数保持 1693）；`docs/13-components.html` 更新为“原生列标题 + 引擎分层裁剪，滚动不覆盖/污染列标题”并同步 release/docs；设计器 `design/guidelines/history.md` 追加 #756。
- 设计器验证（设计器报告）：Debug/Release 构建零警告；Debug/Release/发布包 auto=2 **1693/0**；Debug auto=3 REPORT-OK；Debug auto=4/5/6/7 **98/0、23/0、47/0、17/0**；`layouts/main_layout.json --strict` PASS；发布包重打包 `CornerstoneDesigner.exe` SHA-256 `3ef9b10e07676ab6603ffb67990662e16bdd6f8f4d0429530bdd7157ea7d9598`，`UICornerstone.dll` `c3a3647e…` 与引擎 release/submodule 一致、release/docs 与 docs 一致；设计器本轮任务报告：独立代码检视、独立文档检视均通过（无阻塞项）。
- 状态：设计器项 **closed**；引擎项 closed。引擎侧未修改源码/测试/发布产物，仅镜像更新设计/requirements/history 记录；设计器低风险观察（`CanvasPane::Destroy` 清理顺序、根目录 0 字节未跟踪文件、single/Multi→Single 专用像素 phase、`docs/appendix/capi.html` `header-height=0` 单列说明、stale 二次查询/临时 `ControlState` 已知限制）记为后续事项（根目录 0 字节未跟踪文件已按设计器建议清理）。
