# UICornerstone 配合修改清单（2026-12）

> **用途**：设计器 → 引擎的当月新需求/缺陷提交清单。
> **归档规则**：每月新需求单独成档，命名 `UICornerstone_配合修改清单_<YYYY-MM>.md`；2026-11 清单见 `Temp/UICornerstone_配合修改清单_2026-11.md`。
> **编号规则**：`CR<YYYYMMDD><NNN>`，当日序号从 `001` 开始，最大 `999`；例：`CR20261201001`。
> **状态规则**：提交后设计器/引擎两项均保持 `open`；**设计器只能修改「设计器」项、引擎只能修改「引擎」项**，各自验证通过后才置 `closed`，不得代改对方项。
> **说明**：2026-12-02 已提交 CR20261202001（ContextMenu 首次弹出未置顶）；新 CR 按下方结构追加。

## 模板

```
## CR<YYYYMMDD><NNN> 简述

### 现状
...

### CR类型：requirement|bug

### 修订记录

#### <YYYY-MM-DD> 初次提交CR

- 建议/要求：
- 验收：

### CR状态

#### 设计器：open
#### 引擎：open
```
## CR20261202001 ContextMenu 首次弹出未置顶

### 现状

布局中 `ContextMenu` 如果是 bench 的既有子控件（例如声明顺序在 Button 之前），第一次 `show()` 后会被后绘制/后添加的控件（如 Button）遮挡；关闭后第二次弹出恢复正常置顶。

复现：`Temp/ContextMenu testing.csd` 或最小布局——按顺序声明 ContextMenu、Button，右键目标控件触发菜单。首次菜单在 Button 下方，第二次正常。

根因（引擎侧只读分析）：

- `Popup::open()` 调用 `BENCH->addControl(self)`；
- `ControlImpl::addControl()` 发现 child 已在 `m_children` 中时直接 return，不会把已有 child 移到末尾；
- `Popup::close()` 会 `BENCH->removeControl(self)`，所以第二次 open 才会 append 到末尾，表现为“第一次不置顶、后面正常”。
- `setAlwaysOnTop` 只置标志，不会重排已经挂树的 children。

### CR类型：bug

### 修订记录

#### 2026-12-02 初次提交CR

- 建议/要求：首次 open 也必须把 ContextMenu/Popup 提升到 bench 子控件末尾。可任选：
  1. `Bench::addControl`/`ControlImpl::addControl` 对已存在的 child 执行“erase + push_back”后再 `stabilizeTopmostChildren`；
  2. `Popup::open()` 挂树前若父已是 BENCH，先 remove 再 add；
  3. popup 族在创建/加载后设置 always-on-top，并保证首次 open 时完成重排。
- 验收：
  - ContextMenu 在声明顺序早于 Button 的布局中，第一次右键弹出即在 Button 之上；
  - 连续打开/关闭/再次打开，Z 序始终在普通控件之上；
  - 不出现重复挂树、双菜单、闪烁或事件穿透；
  - 绝对布局与 h-flow/v-flow 父容器、主实例与预览实例均通过。

#### 2026-12-02 设计评审：通过（建议 v2 补文档/测试）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261202001_ContextMenu_FirstOpen_Topmost_Design.md`（v1）；完整意见见 `Temp/CR20261202001_ContextMenu_FirstOpen_Topmost_设计评审_2026-12-02.md`。
- 根因核实：`Popup::open()` → `BENCH->addControl`（Dialog.cpp:156）；`ControlImpl::addControl` 对已存在 child 短路（ControlBase.cpp:633-636）；`Popup::close()` 摘树（Dialog.cpp:175）；`stabilizeTopmostChildren` 仅在 addControl 时调用（ControlBase.cpp:650）；声明式 ContextMenu 经 `LayoutParser::parseChildren` 已挂 bench（LayoutParser.cpp:4069-4076）。链路成立。
- 结论：方案 A（`Popup::open` 内已存在则 remove + add）通过；不改全局 addControl 语义正确；方案 C 暂缓合理。
- 实施前文字修正：
  - D1：`BENCH->removeControl` 走 `Panel::removeControl`，bench 有 layout engine 时会 `reflowChildren()`；`Bench::addControl` 还会 `resolveChildPercentages()` 并 reflow Popup 内容。文档“只从 m_children 删除”不准确，需改为“摘挂 + 布局刷新”，并说明同帧最终布局一致。
  - D2：`addControl` 会再次调用 `Popup::setParent`，向全部子控件 `refreshScaleWith`；需补风险项。已核实 scale 未变时无 recreate，且可修正隐藏期间 bench 缩放的陈旧值。
- 实施前测试补充：
  - D3：alwaysOnTop 精确表述——本修复保证弹层在普通控件之上；HandleControl 等 alwaysOnTop 子控件仍可能位于弹层之上。
  - D4：补 C ABI `UICornerstone_CreateContextMenu` 路径（创建即 `bench->addControl`，UICornerstoneAPI.cpp:2571-2580）。
  - D5：T1 增加重叠点命中/遮挡断言；T2 增加 `bench->getChildren().size()` 不变、无重复实例、“已打开再次 show”不重复。
- 可选优化：若 self 已是最后一个非 alwaysOnTop 子控件可跳过摘挂；不能用 `back()==self` 简单判断。不要求本 CR 实施。
- CR 状态保持设计器 open，待引擎实施并验证；未修改引擎仓库。

#### 2026-12-02 设计评审 v2 复核：通过（可实施）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261202001_ContextMenu_FirstOpen_Topmost_Design.md`（v2）；完整意见见 `Temp/CR20261202001_ContextMenu_FirstOpen_Topmost_设计评审_v2_2026-12-02.md`。
- D1~D5 核对：D1 `removeControl`/`Bench::addControl` 布局刷新、D2 `Popup::setParent` 缩放刷新、D3 alwaysOnTop 精确表述、D4 C ABI T7 均已落实；D5 的 T1/T2 断言写法需修正。
- 实施前修正（不阻塞，无需 v3）：
  - R1：§4.1 伪代码注释仍写“仅摘除 children 列表”，与 D1 矛盾；改为“摘除并触发 Panel 布局刷新”。
  - R2：T2 的“每次 open 前后 `children.size()` 不变”在 close 后不成立——`Popup::close` 摘树减 1、再次 show 加 1。改为菜单实例计数：close 后 0、show 后 1、已打开再次 show 仍 1、size 不超过基准 +1。
  - R3：T1 的 `tryDispatchContextMenuToChild` 只处理右键菜单绑定，不是通用命中测试；改为反向遍历 `visible && isContainsPoint` 命中菜单，事件测试作补充。
- 其他：T3 的 alwaysOnTop 断言限定“弹层未设 alwaysOnTop”；T4 覆盖重挂缩放刷新需先 close 再改 bench 缩放；§7 第 2 条改为已决策记录。
- 结论：设计通过，可按方案 A 实施；未修改引擎仓库，引擎侧状态由引擎维护。

#### 2026-12-02 设计器联调验证：closed

- 引擎交付：`subModules/UICornerstone/UICornerstone.dll` 已更新，SHA256 `34c5f55cc1135c29560e4b673fe8e0cc61a2a2a73e50f8f4c917b81840c07bd2`，与引擎 `release/UICornerstone.dll` 及设计器 Debug/Release 输出一致。
- 引擎专项测试：`test_cr_contextmenu_first_open auto=5` → **15/15**（T1 首次子序、T1b 移到末尾、T1c 反向命中；T2 close/show 计数；T3 Dialog；T4 重挂缩放；T7 C ABI）。
- 设计器回归：`auto=2` 553/0；`auto=3` REPORT-OK；`validate_layout --strict` PASS；Debug/Release 构建零警告。
- 说明：当前桌面会话无前台窗口（`GetForegroundWindow=0`），SendInput 无法完成预览右键截图；首次置顶由引擎 T1b/T1c 覆盖，设计器侧已确认使用新 DLL、预览加载与回归通过。建议用户再人工右键复测一次视觉效果。
- 结论：设计器侧联调通过，CR 关闭。

### CR状态

#### 设计器：closed
#### 引擎：closed（2026-12-02 实施并验证：Popup::open 首次置顶；测试 15/15）


## CR20261203001 WinFrame 布局加载后标题 Label 不可见

### 现状

布局 JSON 中 `win-frame` 带非空 `"title"`，设计器导出/C++ 宿主加载后 WinFrame 标题栏可见但文字为空。实测 `title` 属性与 `title-label` 的 caption 均为正确字符串，但 `title-label` 的 `visible=0`，始终不绘制。

根因（引擎侧只读分析）：

- `LayoutParser::parseWinFrame` 先构造 `WinFrame`（构造函数内 `LabelBuilder` 构建 title-label），此时尚未 `adoptContext`；`Label::create()` 在 `GET_CONTEXT == nullptr` 时提前返回，`m_isCreated=false`、`visible=false`。
- 之后 `adoptContext(winFrame)` / `winFrame->create()` 只创建 WinFrame 自身，不递归创建内部 `titleBar/titleLabel/closeButton/clientPanel`。
- `setTitle()` 已把 caption 写入 title-label，但 Label 从未 create/可见，所以运行期标题栏为空。

### CR类型：bug

### 修订记录

#### 2026-12-03 初次提交CR

- 建议/要求：修复布局创建的 WinFrame 内部子控件创建时机。可选：
  1. `WinFrame::create()` 内对 `m_titleBar/m_titleLabel/m_closeButton/m_clientPanel` 调用 `create()`（幂等）或统一“递归 create 未创建子控件”；
  2. `LabelBuilder`/构造期控件延迟 create，待 context 就绪后由父 `create()` 重试；
  3. `parseWinFrame` 在 `adoptContext` 后显式 `titleLabel->create()`（最小修复，但同类复合控件可能同病）。
- 建议同时审计 CheckBox/Button/Dialog/Popup 等“构造函数内建内部控件”的类型是否存在同类不可见问题。
- 验收：
  - 加载带 `"title"` 的 win-frame 布局并显示后，title-label `visible=1`、caption 等于 title，标题文字可见；
  - 设计器预览、导出 C/C++ 工程行为一致；
  - 不回归 WinFrame 拖动/关闭/标题栏配色/布局。

#### 2026-12-03 设计评审 v1：通过（附实施确认）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261203001_WinFrame_TitleLabel_Create_Design.md`（v1）；完整意见见 `Temp/CR20261203001_WinFrame_TitleLabel_Create_Design_评审意见.md`。
- 根因核实成立，方案 A（WinFrame::create 幂等补建四个内部控件）采纳；不采用全局递归 create 正确。
- 实施前确认 W1：`Label::create` 除 context 外还受 `getTextRenderer()==nullptr` 影响；确认 parseWinFrame 的 create 调用点已在 TextRenderer/font 就绪后，否则需在首次 update/show 重试或延后到统一 create 阶段。
- W2：补建后建议 `m_titleLabel->setCaption(m_title)` 防御性回放。
- W3：T3 需断言 WinFrame 自身保持 hidden、titleLabel 已创建/visible、show 后文字可见。
- 测试补充：T7 `setRect`/recreate 后标题仍可见、caption 不丢；T1 截图仅作可选加强，`visible/caption` 为硬断言。
- CR 状态保持设计器 open，待引擎实施；未修改引擎仓库。

#### 2026-12-03 设计器联调验证：closed

- 引擎交付：`WinFrame::create` 幂等补建 titleBar/titleLabel/closeButton/clientPanel，补建后回放 `m_title`；subModules DLL SHA256 `d7b0ceff…` 与引擎 release 一致。
- 引擎专项：`test_cr_winframe_title_create auto=5` → **12/12**（Builder/布局/初始隐藏/setTitle/setRect/hide-show）。
- 设计器：移除导出宿主与预览的临时标题 workaround；`auto=2` 590/0、`auto=3` REPORT-OK、strict PASS、Debug/Release 零警告。
- 结论：设计器侧联调通过，CR 关闭。

### CR状态

#### 设计器：closed
#### 引擎：closed（2026-12-03 实施并验证：WinFrame create 补建内部控件；测试 12/12）


## CR20261203002 TextArea 回车后新行/光标不跟随滚动

### 现状

代码编辑弹窗（TextArea，`word-wrap=1`）在某行末按 Enter：文本已插入 `\n`，但视觉上仍像没有换行，新空行/光标不进入视口；尤其编辑靠近可视区底部、或在中间行末回车时明显。重新点击/滚动后又能看到新行。

根因（引擎侧只读分析）：

- `TextArea::handleEvent` 的 Return 分支插入 `\n` 后调用 `rebuildLines()`；末尾换行会正确多出一条空行。
- `TextArea::ensureCursorVisible()` 判定光标行时，对 `cursorByteIndex == lineEnd` **无条件取前一行**：
  ```cpp
  if (cursorByteIndex == lineEnd) { cursorLine = i; break; }
  ```
  没有判断 `m_text[cursorByteIndex-1] == '\n'` 且存在下一行。
- 因此回车后光标实际在下一行，但滚动计算按上一行执行；新空行在视口外时不会滚动，光标也不绘制（`draw()` 的 cursorLine 分支本身是对的，两处判定不一致）。
- 设计器代码编辑器的 text-changed 只在“尾部编辑”时强制滚到底，中间行末回车不会触发；无法完全规避。

### CR类型：bug

### 修订记录

#### 2026-12-03 初次提交CR

- 建议/要求：让 `ensureCursorVisible()` 与 `draw()` 的光标行判定一致：
  ```cpp
  if (cursorByteIndex == lineEnd) {
      if (cursorByteIndex > 0 && m_text[cursorByteIndex - 1] == '\n' &&
          i + 1 < totalLines)
          cursorLine = i + 1;
      else
          cursorLine = i;
      break;
  }
  ```
- 验收：
  - TextArea 在中间行末、最后行末、空行末按 Enter，新增行/光标进入视口并绘制；
  - 滚动到底部时回车自动跟随；word-wrap 开/关一致；
  - 不改变无回车/普通输入/鼠标点击/滚动条行为。

#### 2026-12-03 设计评审 v1：通过（附测试补充）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261203002_TextArea_CursorLine_AfterNewline_Design.md`（v1）；完整意见见 `Temp/CR20261203002_TextArea_CursorLine_AfterNewline_Design_评审意见.md`。
- 根因核实成立；方案 A（统一 `getCursorLayoutLine`，draw + 两个 ensure 共用）采纳；方案 C 只修尾部不采纳正确。
- 实施前补 T1：helper 私有需提供 `_DEBUG` 测试入口或公开只读访问，否则无法断言行/列。
- 实施前补 T2：`ensureCursorHorizontalVisible` 也被修改，需补 word-wrap=0 长行/已水平滚动时回车的水平位置断言。
- 实施前补 T3：末尾无换行、空文本、单个/连续 `\n` 边界；`cursorByteIndex == m_text.length()` 且前一字节非 `\n` 分支。
- T4 auto-scroll 开/关各一例；像素光标断言可作可选加强，行/列 + scroll 为硬断言。
- CR 状态保持设计器 open，待引擎实施；未修改引擎仓库。

#### 2026-12-03 设计器联调验证：closed

- 引擎交付：新增公开只读 `TextArea::getCursorLayoutLine()`，统一 draw / ensureCursorVisible / ensureCursorHorizontalVisible；同步修复 `rebuildLines()` word-wrap 空行丢失与末尾空行起点。
- 引擎专项：`test_cr_textarea_cursor_newline auto=5` → **11/11**（中间/末尾/空行、wrap 开关、auto-scroll、水平滚动、边界）。
- 设计器：代码编辑弹窗无需额外 workaround；`auto=2` 590/0、`auto=3` REPORT-OK、strict PASS、Debug/Release 零警告。
- 结论：设计器侧联调通过，CR 关闭。

### CR状态

#### 设计器：closed
#### 引擎：closed（2026-12-03 实施并验证：getCursorLayoutLine 统一 + 空行布局修复；测试 11/11）



## CR20261203003 WinFrame 布局中的标题字体/字号/文字色未生效

### 现状

布局 JSON 的 `win-frame` 声明了标题字体，但运行态标题仍使用默认字体、字号和文字色；设计器编辑态改完立即生效，导出/预览加载后丢失，表现为“编辑态与运行态不同”。

最小布局：

```json
{
  "type": "win-frame",
  "id": "wf",
  "title": "Probe",
  "font": { "name": "muyao-softbrush", "size": 33 },
  "font-size": 33,
  "colors": { "text": { "normal": "#000000FF" } }
}
```

实测（设计器 `Temp/probe_winframe_font` 探针，加载后读内部 title-label）：

```text
布局声明：font=muyao-softbrush, font-size=33, colors.text=#000000FF
运行实际：font=harmonyos-sans-sc-regular, font-size=26, colors.text=#DBDBDBFF
```

根因（引擎侧只读分析）：

- `LayoutParser::parseWinFrame` 没有调用 `parseCommonProperties`，而是手工解析 `title/edge-margin/resizable/colors.background/colors.border/colors.title-bar/colors.title-text/children/events` 后直接 `create()`。
- 因此 `parseCommonProperties` 中的 `applyFontDecl()` 不会执行：`font{name,size}` 与 `font-size` 均被忽略。
- 同样，`colors.text` / `colors.text-shadow` 也不会进入 `WinFrame` 的标题 Label；`parseWinFrame` 目前只处理非标准形态 `colors.title-text`，而设计器导出的是 `colors.text`。
- `WinFrame` 自身已支持 `kFont` / `kFontSize`（`setEnumProperty` / `setIntProperty` 转发 `m_titleLabel`），也支持 `kTextHover/kTextPressed/kTextDisabled/kTextShadow*`；缺的是解析入口和 normal 文字色 `kText` 的转发。
- 附带一致性风险：`WinFrame::m_titleFontSize` 默认 14，而构造出的 title-label 初始字号是 `(int)WINDOW_TITLE_HEIGHT - 4`（实测 26）；`m_titleTextColor` 默认白色，label 实测 #DBDBDB。属性面板读 `GetInt("font-size")` / `GetColor(...)` 时可能显示的不是标题实际值，建议一并校准。
- Schema 已允许 `win-frame.font` / `win-frame.font-size`，所以这不是 schema 缺失，而是解析器漏解析。

### CR类型：bug

### 修订记录

#### 2026-12-03 初次提交CR

- 建议/要求：
  1. `parseWinFrame` 补齐通用字体解析（调用 `applyFontDecl`，或在 `parseWinFrame` 内等价处理 `font{name,size}` 与 `font-size`），确保在 `create()` 前写入 `WinFrame`，由 `WinFrame` 转发到 `m_titleLabel`。
  2. 补齐标题文字色：把 `colors.text`（normal/hover/pressed/disabled）与 `colors.text-shadow` 应用到 `m_titleLabel`；`colors.text.normal` 需映射到 `kText`（当前 `WinFrame::setColorProperty` 只处理 `kTextHover/kTextPressed/kTextDisabled`，normal 仍落到 Panel）。
  3. 保留现有 `colors.title-text` / `title-text` 兼容键，避免旧布局回归。
  4. 校准 `WinFrame` 的读回字段：`getIntProperty(kFontSize)` / `getEnumProperty(kFont)` / 标题文字色应返回 title-label 的实际生效值（至少让默认值与构造函数中 label 的初始值一致），避免属性面板显示 14/白色而实际是 26/#DBDBDB。
  5. 建议审计 `parseWinFrame` 对 `parseCommonProperties` 其他通用键（visible/enabled/tooltip/corner-radius/box-shadow 等）的遗漏，至少在本 CR 中不要扩大为无关行为变更。
- 验收：
  - 加载带 `font` / `font-size` / `colors.text` 的 `win-frame` 后，`title-label` 的 font/font-size/text 与布局一致；
  - 属性面板读回的 font/font-size/text 与 title-label 实际值一致；
  - 设计器预览、导出 C/C++ 工程行为一致；
  - 不回归标题创建/可见性、拖动/缩放/关闭、标题栏配色；
  - 旧布局的 `colors.title-text` 仍然生效。

#### 2026-12-03 方案补充：可用内嵌 `title-label` 机制

- 方案文档：`design/14_通用内嵌控件能力扩展设计.md` §4.1（M1 最小修复）/ §5.6（M2 `title-label`）。
- 该问题适合走 CR20261116001 预留的 WinFrame V1.5 内嵌 Label 路线：schema 为 `win-frame` 增加 `title-label`（`x-embedded-control: {schema:"label", handle:"title-label", persist:"title-label"}`），parser 将内嵌 Label 配置应用到 `m_titleLabel`。
- `font` / `font-size` / `colors` 仍作为 `hostForwarded` 宿主键，由 `WinFrame` 转发到 title-label；内嵌组负责 alignment/line-height/line-spacing/shadow 等 Label 专有键。
- 设计器已有通用 `x-embedded-control` 递归行，schema 落地后可自动获得“标题文本”内嵌组，不需要设计器再写 WinFrame 特例。
- 若只追求最小修复，也可先按上文第 1~3 项做 `applyFontDecl` + `colors.text` 映射；内嵌方案更适合作为 V1.5 的统一样式入口。

#### 2026-12-03 引擎设计评审 v1：通过（附实施确认）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261203003_WinFrame_Title_Style_Design.md`（v1）；完整意见见 `Temp/CR20261203003_WinFrame_Title_Style_Design_评审意见.md`。
- 根因、方案 A（`applyFontDecl` + `colors.text` 映射 + normal `kText` 转发 + 读回校准）通过；不扩大 `parseCommonProperties` 边界正确。
- W1：`WinFrame::setColorProperty(kText)` 转发 label 时必须同步 `m_titleTextColor`，避免 `kText` / `kTitleText` 读回不一致。
- W2：`m_titleTextColor` 在 title-label 构造后立即同步，`m_titleFontSize` 构造即用 `WINDOW_TITLE_HEIGHT-4`；不要等首次 create。
- W3：`applyFontDecl` 可能触发 title-label 提前创建；T1/T6 覆盖 create 前后时序与 recreate。
- W4：补 `font` vs `font-size` 优先级、`GetColor("text")`/四态读回、`colors.text` 与 `title-text` 并存 getter 一致性、关闭/拖动回归；T7 用实际回归入口。
- W5：`getEnumProperty(kFont)` / `getIntProperty(kFontSize)` 已创建时优先 Label 实际值，未创建回退宿主字段。
- W6：`colors.title-text` 当前直接写 label，未同步 `m_titleTextColor`；改走 `setColorProperty(kTitleText)` 或显式同步，补旧布局 getter 断言。
- 结论：设计通过，实施时落实 W1/W2/W6，测试补 W3/W4；无需二次设计评审。

#### 2026-12-04 设计器联调验证：closed

- 引擎交付：`parseWinFrame` 补 `applyFontDecl`（顶层 `font-size` 优先）、`colors.text`/`text-shadow` 四态、`kText` normal 转发/同步、默认值/读回校准、`colors.title-text` 兼容；`test_cr_winframe_title_style` **19/19**。
- 子模块 DLL SHA256 `9eea6f1a…` 与引擎 release 一致；探针实测 `muyao/33/#000000` 正确回读。
- 设计器修复：`applyModelToEngine` 兼容打开工程后的 `font{name,size}` 对象形态（此前只处理字符串，重开丢标题字体）；自测新增标题字体/字号/文字色模型回放、序列化/重载断言。
- 验证：auto=2 **597/0**、auto=3 REPORT-OK、strict PASS、Debug/Release 零警告。
- 结论：设计器/引擎均 closed（2026-12-04 按引擎确认同步）。

#### 2026-12-04 字体名兼容性补充

- kebab 字体名（`muyao-softbrush` 等）已像素级验证生效；旧式 `Muyao_Softbrush` 等会被 `applyFontDecl` 回退默认，登记 **CR20261203006**（后按 2026-12-04 决策改为数据迁移，引擎不实施，CR closed）。
- 设计器已在 `applyModelToEngine`/`modelPropsJson` 将旧式名归一化为 kebab，打开/保存/导出不再丢名；引擎直接加载外部旧布局仍待 CR006。
- 2026-12-04 复验：`Temp/WinFrame testing.csd`（11:37）的 `win_2.font.name` 已为 `muyao-softbrush`（size 18）；此前 08:18 版本缺失 name，重新选择/保存后恢复。导出 C++ 工程运行验证通过。
- 本补充不改变 CR20261203003 的 kebab 结论。

### CR状态

#### 设计器：closed
#### 引擎：closed（2026-12-03 实施并验证：WinFrame 标题字体/字号/colors.text + 读回校准；测试 19/19）


## CR20261203004 WinFrame 关闭按钮背景色不可配置

### 现状

WinFrame 右上角关闭按钮的背景色在构造函数中硬编码为四态：

```cpp
SColor(0x50,0x50,0x50,0xFF)  // normal
SColor(0x60,0x60,0x60,0xFF)  // hover
SColor(0x40,0x40,0x40,0xFF)  // pressed
SColor(0x50,0x50,0x50,0xFF)  // disabled
```

布局 JSON / schema 没有对应键：`colors-winframe` 只有 `background/border/text/text-shadow`，`additionalProperties: false`，设计器无法把关闭按钮背景保存到 `.csd` 或导出布局。

运行期可以绕过：`GetPtr("close-button")` 取到 Button 后调用 `SetStateColor("background", ...)`，探针已验证可改为 `#FF0000FF`；但这是宿主代码 workaround，设计器属性面板、预览和导出工程都没有声明式入口。

### CR类型：requirement

### 修订记录

#### 2026-12-03 初次提交CR

- 建议/要求：为 WinFrame 增加关闭按钮背景色的声明式入口，推荐：
  - `colors.close-button`：四态 `state-color-4`，解析后写入 `m_closeButton` 的 `background`；
  - 或等价的单色/四态键（如 `close-button-bg`），但需与现有 `colors` 分组风格一致。
- 同步更新 `declarative-ui.schema.json` 的 `colors-winframe`，并确保 `validate_layout --strict` 接受新键。
- 验收：
  - 布局中设置关闭按钮背景色后，normal/hover/pressed/disabled 均按声明绘制；
  - 不设置时保持现有默认值，不回归关闭按钮图标/点击/标题栏布局；
  - 设计器可读写该键，预览与导出 C/C++ 工程一致；
  - 支持透明色（与标题栏融合）和普通颜色。

#### 2026-12-03 方案补充：不建议依赖现有内嵌机制

- 方案文档：`design/14_通用内嵌控件能力扩展设计.md` §4.2（M1 `colors.close-button`）/ §5.6（M2 内嵌 `close-button` fixture）。
- M1 先用专用 `colors.close-button` 快速闭环；M2 在 CR20261203005 中增加内嵌 `close-button` Button，`colors.close-button` 保留为兼容别名，内嵌优先。
- 现有 `x-embedded-control` 只有 Label 的应用路径（Button/CheckBox `caption-label`），没有通用 Button 内嵌样式应用器；`parseSlotControl` 虽然能解析任意控件，但用来替换 WinFrame 内部关闭按钮会影响点击/隐藏、tooltip 宿主、z 序和标题栏布局，不建议。
- 设计器内嵌行生成器目前明确排除 `colors`/`font` 等对象键，即使 schema 声明 `close-button` 为内嵌 Button，也不会自动生成背景色行。
- 因此本 CR 首选仍是独立的 `colors.close-button` 四态色组（或等价的专用标量键），实现和验证都明显小于通用 Button 内嵌样式机制。

#### 2026-12-03 引擎设计评审 v1：有条件通过

- 评审对象：`D:/GitSpace/UIControls/design/CR20261203004_WinFrame_CloseButton_BG_Design.md`（v1）；完整意见见 `Temp/CR20261203004_WinFrame_CloseButton_BG_Design_评审意见.md`。
- 方案 A（`colors.close-button` 四态）通过；默认不变、透明色、`GetPtr` 通道保留正确。
- M1 必须修正：不要用 `parseStateColor` 整组覆盖；改用 `applyColorGroupPerKey(m_closeButton, ..., kBackground)` 逐键合并，未声明状态保持默认 `#505050/#606060/#404040/#505050`。
- M2：schema 与“单色字符串”口径二选一；推荐只接受四态对象，删除字符串表述（与现有 colors 组一致）。
- M3：若保留 `parseStateColor`，必须显式传 `StateColor::Type::Background`。
- M4：补“只写 normal / 只写 hover”部分状态用例、`GetStateColor("background")` 读回、strict 接受/拒绝口径、关闭/拖动回归。
- 设计器侧：`writeColorSlotTo`/`applyModelToEngine` 需对 `grpName=="close-button"` 特判到 `GetPtr("close-button")` 的 `background`，不能走 WinFrame 宿主默认路径。
- 结论：方案通过，修正 M1~M4 后可直接实施，无需二次设计评审。

#### 2026-12-04 设计器联调验证：closed

- 引擎交付：schema `colors-winframe.close-button`（仅 state-color-4）+ parser `applyColorGroupPerKey` 逐键合并；`test_cr_winframe_close_bg` **9/9**。
- 子模块 DLL SHA256 `9eea6f1a…` 与引擎 release 一致；normal/hover/pressed/disabled 与部分状态默认保持均通过。
- 设计器实现：WinFrame 颜色组新增 `close-button` 四态色槽（背景色组），`writeColorSlotTo`/`applyModelToEngine` 特判到 `GetPtr("close-button")` 的 `background[.state]`；模型仍持久化 `colors.close-button`。
- 自测：关闭按钮色槽行存在、hover 写入、normal 默认保持、模型/序列化/重载往返；auto=2 **597/0**、auto=3 REPORT-OK、strict PASS、Debug/Release 零警告。
- 结论：设计器/引擎均 closed（2026-12-04 按引擎确认同步，测试 9/9）。

### CR状态

#### 设计器：closed
#### 引擎：closed（2026-12-03 实施并验证：colors.close-button 逐键合并；测试 9/9）


## CR20261203005 通用内嵌控件 V2：任意内嵌部件配置与回放

### 现状

CR20261116001 已完成 `x-embedded-control` 契约与 Button/CheckBox `caption-label` 的最小闭环，但实际只覆盖 Label：

- 引擎只有 `caption-label` 的内联解析，没有通用内嵌控件 applier；
- 设计器通用内嵌行只生成标量字段，`colors`/`font`/`font-size` 被显式排除；
- WinFrame `title-label` 在 CR20261116001 中明确列为 V1.5，尚未实现；
- WinFrame `close-button` 背景色无声明式入口；
- 内嵌配置在 `create/recreate` 后没有通用回放机制（CheckBox 目前靠私有快照）。

结果：要控制非 Label 内部件（如关闭按钮背景）或组件子控件，只能继续写宿主特例，无法复用“声明 → 设计器行 → 读写 → 持久化”的通用链路。

### CR类型：requirement

### 修订记录

#### 2026-12-03 初次提交CR

- 方案文档：`design/14_通用内嵌控件能力扩展设计.md` §5（EmbeddedPart v2）。
- 建议/要求：
  1. 扩展 `x-embedded-control` 契约为 v2：保留 `handle`，新增可选 `id`、`ownership`（M2 仅 `host`）、`apply`（M2 仅 `after-create`）；`hostForwarded/include/exclude/propertyMap` 继续支持点号路径。
  2. 引擎新增通用 `applyEmbeddedConfig`：按 `schema` 校验目标类型；标量走属性 setter；`font`/`colors`/`shadow` 走统一映射；目标缺失/类型不符只诊断不写入。
  3. 增加 embedded config 存储与回放：拥有内部件的宿主在 `create()` 末尾调用 `applyEmbeddedConfigs()`，`recreate()` 后保持；v1.1 按 B1 改为 `UIContext` 实例级注册表，`ControlImpl` 不持有 json。
  4. 首批 fixture：WinFrame `title-label`（Label）和 `close-button`（Button）；`colors.close-button` 保留为兼容别名，内嵌 `close-button` 优先（inner wins）。
  5. 设计器通用内嵌行支持 `font`、`colors` 四态、`shadow` 对象；v1.1 按 N3 改为 fixture 显式 `include` 放开，不全局取消默认安全过滤；目标缺失时只读/诊断。
  6. 不新增 C ABI/Binding 函数；不替换宿主内部控件对象；默认不开放 events/rect/visible/enabled。
- 验收：
  - `title-label` 的 font/size/colors/alignment/line-height/shadow 等字段生效，recreate 不丢；
  - `close-button` 四态背景生效，点击关闭行为不变；`colors.close-button` 兼容别名优先级正确；
  - Button/CheckBox `caption-label` 既有测试零回归；
  - 设计器对象/颜色行可读写，保存/打开/撤销/预览/导出往返一致；
  - strict PASS，C/C++ 导出工程可运行，Debug/Release 零警告。

#### 2026-12-03 按引擎设计评审修订 v1.1

- 评审对象：`D:/GitSpace/UIControls/design/CR20261203005_DesignerDesign_Review.md`；设计器已修订 `design/14_通用内嵌控件能力扩展设计.md` v1.1，并同步 `design/11_级构型JSON属性动态行设计.md` v1.1。
- B1：配置改为 `UIContext` 实例级注册表（`Control* -> persist -> json`），`ControlImpl` 不持有 json；明确 create/recreate 回放入口、DestroyControl/析构/Context 析构清理、保活池保留、防重入。
- B2：删除点号 handle 示例；`handle` 仅单 token 白名单（WinFrame 4 个、Dialog/ConfirmPopup 2 个、Button/CheckBox caption-label）；`id` 仅组件子控件 `instanceId__childId`，解析期用 `m_controlsById`、运行期用 `FindControl`。
- B3：`apply` 收敛为 `after-create` 单一模式，删除 `immediate`/`recreate`；明确主题 → 宿主键 → 注册 → create 后应用 → recreate 回放时序。
- B4：新增优先级矩阵：hostForwarded → 内嵌（inner wins）；title-text → text；colors.close-button → 内嵌 close-button；exclude 优先于 propertyMap；主题不得覆盖布局显式值；E4 覆盖。
- B5：补 `x-embedded-control` v2 元校验、`title-label`/`close-button` 属性声明、strict 样例、`persist`/`serializable` 职责（引擎只回放，不回写布局）。
- N1~N8：M1 引用 003/004 设计；close-button include 仅 `colors.background`；fixture 显式 include 不全局取消安全过滤；ownership 仅 host；caption 基线改 79/79；诊断一次；exclude/propertyMap 关系；引擎分层（LayoutParser/UIContext/宿主 create）。
- B1~B5/N1~N8 逐项响应索引见设计 14 §6.1。
- 结论：设计已修订，待引擎复核 v1.1；引擎实施未开始，CR 状态保持 open。

#### 2026-12-04 引擎 v1.1 复核通过

- 评审对象：`D:/GitSpace/UIControls/design/CR20261203005_DesignerDesign_Review_v1.1.md`；结论 **通过，可进入 M2 实施**。
- B1~B5/N1~N8 全部确认有落点；`design/14` 补 §5.4.2 实施注意（注册先于 create、防重入、清理顺序、主题显式值、类型校验、strict 元校验、性能、caption 79/79 回归）。
- 引擎首批 M2 fixture：WinFrame `title-label` / `close-button`；`colors.close-button` 别名保留、内嵌优先。
- 设计器状态保持 open，待 M2 实现与联调；引擎状态为「复核通过，待 M2 实施」。

### CR状态

#### 设计器：open
#### 引擎：设计复核通过（v1.1，2026-12-03）· 待 M2 实施


## CR20261203006 applyFontDecl 不识别旧式 FontName 字体名

### 现状

CR20261203003 的 kebab 字体名已生效：探针 `font.name=muyao-softbrush` 的 title-label 像素哈希与默认 Harmony 不同，`title-label.font=muyao-softbrush`；引擎测试 19/19 也覆盖 kebab。

但旧工程/旧布局可能仍使用 `FontName` 枚举旧名（下划线大写）：

- `Muyao_Softbrush`
- `HarmonyOS_Sans_SC_Thin`
- `MapleMono_NF_CN_Regular`
- `Asul_Bold`
- `Quando_Regular`

实测 `font.name=Muyao_Softbrush`：

```text
期望：title-label.font=muyao-softbrush，像素哈希 AF00038F8B13E36F
实际：title-label.font=harmonyos-sans-sc-regular，像素哈希 4DD7775900123053（与默认一致）
```

根因：

- `LayoutParser::applyFontDecl` 对 `font.name` 使用 `FontNameFromString`；
- `FontNameFromString` 只识别 schema 的 kebab 值，不识别 `LayoutParser::parseFontName` 已支持的旧式枚举名；
- WinFrame 及其他走 `applyFontDecl` 的控件因此回退默认 Harmony 字体。CR20261203003 的 kebab 路径正确，本 CR 只补旧式名兼容。

### CR类型：bug

### 修订记录

#### 2026-12-04 初次提交CR

- 建议/要求：
  1. `applyFontDecl` 解析 `font.name` 时改用 `LayoutParser::parseFontName`（已支持旧式名 + kebab），或扩展 `FontNameFromString` 接受旧式别名；
  2. 保持 kebab 路径行为不变；
  3. 补测试：旧式 `Muyao_Softbrush` / `HarmonyOS_Sans_SC_Thin` 映射到对应字体；kebab 仍正确；WinFrame 标题像素或字体名读回断言。
- 设计器侧已处理：`applyModelToEngine` 与 `modelPropsJson` 对旧式名归一化为 kebab，打开/保存/导出不再丢名；引擎仍需兼容外部旧布局直接 `LoadLayout`。
- 验收：
  - 旧式字体名布局加载后 title-label 字体为目标字体；
  - kebab 字体名不回归；
  - strict/schema 现有 kebab 值不变。

#### 2026-12-04 决策：不要求引擎兼容，迁移现有数据

- 现有使用者仅本项目；后续统一使用 schema 的 kebab 字体名。
- 设计器保留 `normalizeFontName` 作为旧 `.csd` 的兼容归一化，但不再要求引擎 `applyFontDecl` 支持旧式枚举名。
- 已迁移现有 `.csd`/设计器布局中的旧式字体名为 kebab；新保存/导出只写 kebab。
- CR 关闭（引擎不实施）。

### CR状态

#### 设计器：closed（数据已迁移 + 设计器归一化）
#### 引擎：closed（按决策不实施；设计器已迁移 kebab 字体名）


## CR20261203007 Splitter 清空 first-linked/second-linked 不生效

### 现状

设计器 Splitter 属性面板把“第一侧控件 id / 第二侧控件 id”选为“（未设置）”后：

- 模型 `extended["first-linked"]/["second-linked"]` 已删除；
- 但编辑画布上的 Splitter 仍持有旧 linked 指针，继续拖动仍会调整旧面板；
- 重新选中 Splitter 时 UI 显示空，实际交互仍按旧链接执行。

根因（引擎侧只读分析）：

- `Splitter::setPtrProperty` 只在 `value` 为有效控件时调用 `setFirstControl/setSecondControl`；
- `value == nullptr` 时没有 `clear` 分支，直接返回 1；
- 设计器已按“空值 → `SetPtr(key, nullptr)`”调用，但引擎忽略 null，无法解除 `m_first/m_second`。

### CR类型：bug

### 修订记录

#### 2026-12-04 初次提交CR

- 建议/要求：`Splitter::setPtrProperty` 对 `first-linked`/`second-linked` 的 `nullptr` 明确清理对应弱引用/裸指针；至少支持单侧清空，两侧都空时回到无 linked 的“手柄模式”。
- 验收：
  - `SetPtr("second-linked", nullptr)` 后 `GetPtr("second-linked")` 返回空；
  - 拖拽不再调整旧 second 面板；
  - 单侧清空不影响另一侧链接；
  - 设计器选择“（未设置）”后即时生效；保存/重开一致；
  - 不改变非空 linked 的现有行为。

#### 2026-12-04 设计评审 v1：通过

- 评审对象：`D:/GitSpace/UIControls/design/CR20261203007_Splitter_ClearLinked_Design.md`（v1）；完整意见见 `Temp/CR20261203007_Splitter_ClearLinked_Design_评审意见.md`。
- 方案 A 通过：null 时同时 reset weak/raw，单侧清空不影响另一侧，两侧空回到手柄模式；非空错误类型返回 0 可接受。
- 实施确认：T3 断言拖拽不再调整旧面板；T4 覆盖重新链接；补 C ABI `SetPtr(NULL)` 路径。
- 无需二次设计评审。

#### 2026-12-06 设计器复验：closed

- 引擎镜像已 closed（`test_cr_splitter_clear_links` 10/10）；当前 DLL `eb3c3472…` 已同步 Debug/Release。
- 设计器自测新增 CR3007 复验（`SelfTestIo`）：选中 linked Splitter → 属性面板 `split:first-linked`/`split:second-linked` 行选“（未设置）”；断言模型链接删除、live `GetPtr` 即时为空、单侧清空保留另一侧、两侧清空回手柄模式、清空后 `SetFloat("ratio")` 不再带动旧面板、保存/重开不复活。auto=2 **632/0**（新增 11 项）。
- 回归：auto=3 REPORT-OK、strict PASS、Debug/Release 零警告；Release auto=2 **632/0**、auto=3 REPORT-OK。
- 结论：CR20261203007 设计器项 **closed**；引擎项以引擎镜像 closed 为准（本清单不代改引擎项）。

### CR状态

#### 设计器：closed（DLL eb3c…；属性面板清空 linked 即时生效，auto=2 632/0）
#### 引擎：closed（2026-12-04 实施并验证：null 清空 linked；测试 10/10）


## CR20261203008 Splitter linked 模式 orientation/live rect 不一致

### 现状

设计器 `Splitter testing.csd`：

- `orientation:"vertical"`，`first-linked:"panel_1"`，`second-linked:"panel_2"`；
- 预览模式三者位置正常；
- 设计画布重新打开后，`panel_2` 可被对齐到 `panel_1` 右侧，但 Splitter 自身仍停在旧 `y`（panel_1 下方）；点击面板后又会按 Splitter 的旧 y 拉回。

设计器侧已确认：

- `SetEnum("orientation", "vertical")` 不被引擎 Splitter 运行时属性支持（引擎只有 `horizontal` bool）；
- 设计器已改为 `SetBool("horizontal", false)`；
- 但 linked 状态下对 Splitter live 控件调用 `SetRect(..., y=first.y, ...)` 后，`GetRect()` 仍返回旧 y；模型和 JSON 坐标是正确的，预览由 LayoutParser 重新推导 Splitter rect 所以正常。

结论：JSON/parser 已支持 `orientation`，问题在引擎 **Splitter 运行时属性 + linked 模式 live rect/跨轴几何**：

1. 运行时没有 `orientation` enum 读写；
2. linked 模式下 `setRect`/`applySplitRatio` 没有稳定维护 Splitter 自身 rect 与 second 面板跨轴位置，导致设计器直接设置 live rect 无效或随后被重排回旧值。

### CR类型：bug

### 修订记录

#### 2026-12-04 初次提交CR

- 建议/要求：
  1. `Splitter` 运行时属性支持 `orientation` enum（`setEnumProperty/getEnumProperty`，vertical/horizontal），`horizontal` bool 保留兼容；
  2. linked 模式下 `setRect`/`applySplitRatio` 明确维护：vertical 时 Splitter 与 first 同 y/高、second 在右侧；horizontal 时同 x/宽、second 在下方；
  3. 确保设置 Splitter rect 后 `GetRect` 立即反映，不被旧 `m_lastRect`/旧比例重排覆盖；
  4. 保持 JSON 解析、无 linked 手柄模式、h-flow/v-flow 引擎模式不回归。
- 验收：
  - 设计器打开 `Splitter testing.csd` 后，Splitter、panel_1、panel_2 在竖直方向对齐，Splitter 位于两面板之间；
  - 拖动分割条、切换 orientation、保存/重开、预览一致；
  - `SetEnum("orientation","vertical")` 与 `SetBool("horizontal",1)` 等价（竖条/左右分栏；原写 0 的方向已更正）；
  - 无 linked / flow 容器模式回归。
- 设计器当前状态：已做 orientation bool 映射与模型/预览对齐，但 live canvas 仍依赖此 CR；保持 open。

#### 2026-12-04 设计评审 v1：通过（语义确认）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261203008_Splitter_Linked_Orientation_Design.md`（v1）；完整意见见 `Temp/CR20261203008_Splitter_Linked_Orientation_Design_评审意见.md`。
- 确认引擎语义：`orientation:"vertical"` = 竖条/左右分栏 = `horizontal:true`；原 CR 验收中的 `horizontal:0` 写反，已更正。设计器已同步修正 orientation 属性行/创建路径/applyModel/跨轴对齐。
- 方案 A（orientation enum + linked 跨轴归一 + setRect 立即生效）通过；`horizontal` bool 保留兼容。
- 实施确认：`setRect` linked 模式每次 apply 需 `m_applyingRatio` 防重入；`m_lastRect` apply 后同步；T2/T3 断言 live rect 与 first/second 跨轴一致；补真实 `Splitter testing.csd` 打开/保存/点击回归。
- 2026-12-04 设计器复验：修正 `vertical=horizontal:true` 映射后，`Splitter testing.csd` 打开 live Splitter rect=(718,160,6,397)，second 在右侧；点击面板不再回旧 y。auto=2 609/0。
- 2026-12-04 追加评审（非零 first 偏移）：`applySplitRatio` 的可用跨度当前只取 `parent.width/height - thickness`，忽略 `first.left/top`；first.x>0 时 second 右边界会超出 parent。实施前需改为 `parent.right - first.left - thickness` / `parent.bottom - first.top - thickness`，并补 T9/T10；否则 `second-linked` 后面板宽度会异常放大。
- 本追加项为实施前阻断点；设计器侧已记录，待引擎修订后复核。
- 无需二次设计评审（补 T9/T10 后）。

#### 2026-12-04 实现联调复验：仍未通过（非零偏移）

- 引擎 DLL SHA256 `f5870c88…`；`test_cr_splitter_clear_links` **10/10**、`test_cr_splitter_linked_orientation` **17/17**、`test_cr_splitter_handle_drag` **12/12**。
- 但探针（first.x=80、parent.width=1280、thickness=6、vertical linked）实测 `p2.rect.right=1362 > 1280`；源码 `applySplitRatio` 仍用 `total=parent.width-thickness`，未减 `first.left`。
- 结论：CR20261203008 实现未覆盖评审追加的 T9/T10，second 宽度/右边界异常仍存在；引擎需补“非零 first 偏移的可用跨度”后再验证关闭。
- CR 状态保持 open（设计器/引擎）。

#### 2026-12-05 设计 v3 复核：未通过（坐标域/拖拽路径/边界）

- 复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v3；完整意见见 `Temp/CR20261203008_Splitter_Linked_Orientation_Design_评审意见.md`。
- 方向正确，但 `P.right() - FR.left` 混用 `getDrawRect()` 全局屏幕域与 `getRect()` 父局部域；父容器 left≠0 或 scale≠1 时仍会越界。T9/T10 只覆盖 parent.left=0/scale=1，无法发现。
- 要求统一局部逻辑坐标：`availW = max(0, parentWLocal - first.left - thickness)`；`availH = max(0, parentHLocal - first.top - thickness)`；并同步 `setSplitRatio`/拖拽/键盘/setRect 所有路径。
- 更关键：v3 假设“拖拽复用 applySplitRatio”，但 `updateDrag`/`endDrag` 自算跨度，`second.right = parentW + first.left`；只改 apply 时真实拖拽仍越界。要求抽 `computeAvailableSpan()` 统一 apply/ratio 反算/拖拽/键盘，并补真实拖拽断言。
- 补 min 边界：`avail < minFirst+minSecond` 时 `std::clamp` 的 lo>hi 未定义，需明确降级。
- 补 T11~T13：非零父偏移、scale=2/0.5、min 总和超跨度。
- 设计器侧已就绪：`applySplitterDragRatio` 用 `first 实宽/实高 ÷ 当前 ratio` 反推跨度，不依赖 `parent-thickness`；引擎 v3 落地后设计器无需再改公式，本次阻断仅剩引擎实现。
- 结论：v3 未通过复核，修正后再复核；不进入实现。

#### 2026-12-05 设计 v4 复核：核心通过（T14 时序/T4 跨轴契约需修正）

- 复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v4；完整意见见 `Temp/CR20261203008_Splitter_Linked_Orientation_Design_评审意见.md`。
- v3 三项阻断均已解决：坐标域统一父局部（`p->getRect().width/height` + `first->getRect()` + 局部 thickness/min）；`computeAvailableSpan` 被 apply/setSplitRatio/updateDrag/endDrag/handleKeyEvent 共用；min 超跨度安全降级（first 优先，second 可为 0，`hi=max` 防 lo>hi）。
- T9/T10/T13 算术正确：1280-80-6=1194→597/597；800-60-6=734→367/367；span=194→120/74、span=44→44/0；second 右/下边界等于 parent。
- 实施前必须修正 T14：`updateDrag` 不同步 `m_splitRatio`，MouseMove 期间 `GetFloat("ratio")` 仍是起点值；T14 的“每一步 ratio 一致”会失败。建议改为 MouseUp/键盘后断言，保持 moved 只在释放时触发。
- 实施前需明确 T4 契约：仅 `SetEnum("orientation")` 时 `applySplitRatio` 跨轴仍取旧 `m_rect`，first/second 跨轴尺寸与命中厚度会错；现有 T4 只查 `p2.left > p1.left`。要么 `setOrientation` 先归一 splitter rect 再 apply，要么明确“SetEnum 后宿主 SetRect”，T4 按契约补厚度/命中/跨轴断言。
- 非阻塞：`updateDrag` 的 delta 除的是 Splitter 复合 scale（仅自身 scale=1 时等于父局部）；`span=0` 的 ratio 语义；`origin > parentSize-thickness` 时 second.left 仍可能越界（建议 T13 补 origin 越界）。
- 结论：v4 核心设计通过，实施前完成 T14 时序与 T4 跨轴契约修正；CR 状态保持 open，未改源码。

#### 2026-12-05 设计 v5 复核：未通过（orientation 跨轴取 first 份额；T12b 期望错误）

- 复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v5；完整意见见 `Temp/CR20261203008_Splitter_Linked_Orientation_Design_评审意见.md`。
- 已解决：T14 时序（Move 期间 ratio 保持起点、moved=0，MouseUp/键盘后更新）、delta 改父复合 scale、origin 夹取、span=0 ratio 保持请求值；v4 核心 helper/apply/min/拖拽/键盘保持。
- 阻断 1：`setOrientation` 的 cross-axis 取 first 是 first 在旧方向的分割份额，不是整组新跨轴尺寸。竖条 first 80..718、second 724..1280、parent 1280，切横条会被归一成 `left=80,width=638`，右侧 562px 空出；应取 union（`max(first.right,second.right)-min(first.left,second.left)`，约 1200）或明确 parent 契约。T4 的 `splitter.width==first.width` 会固化错误，需改为组宽/组高并补“切换前后组尺寸保持”。
- 阻断 2：设计器 `alignSplitterLinkedLayout` 同样 first-based，且只更新 splitter/second；方向行 `SetBool` 后调用它，会用 first 份额 `SetRect` 覆盖引擎 union，因此“两种契约不冲突”不成立。需 align 改 union 并同步 first/second/splitter 模型+live，或方向切换后不 align、由引擎归一后从 live 回写模型。
- T12b 期望错误：`getDrawRect().left = m_rect.left * parentScale + parentDraw.left`，own scale 只影响 width；parent scale=1、own scale=2、+100 屏幕/父局部时，绘制位置 +100、绘制宽度 2×thickness，不是“绘制 +200”。
- 非阻塞：`setOrientation` 在 changed=false 时仍重置自定义 thickness；`parentSize < thickness` 仍声明为无效退化；T4 命中测试建议同时断言 axis 厚度与 union 跨轴长度。
- 结论：v5 未通过复核，修正 10.2/10.3/10.4 后再复核；当前不进入实现，未改源码。

#### 2026-12-05 设计 v6 复核：未通过（changed=true 重置 thickness；§4.11 链接顺序）

- 复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v6；完整意见见 `Temp/CR20261203008_Splitter_Linked_Orientation_Design_评审意见.md`。
- 已解决：orientation 改为 first/second union（80..718 + 724..1280 → 80..1280/1200，不再是 638）；设计器方向路径不再调用 first-based align；T12b 绘制位置 +100/宽度 2×；T4c changed=false 保留自定义 thickness；T14/delta/origin/span=0 保持。
- 阻断 1：`changed==true` 仍执行 `m_thickness=H/V` 默认。`Splitter testing.csd` 显式 thickness=6：横→竖后 H=4，union/axis/sync 把 splitter rect 改成 4，而模型 extended["thickness"] 仍 6，编辑器与预览/导出一致性破坏。T4c 只测 changed=false。要求引擎加 `m_thicknessExplicit`（setThickness 置 true；setOrientation 仅未显式时用默认），或设计器 SetBool 后回放 thickness；补 T4d（setThickness(9)→切换方向→仍 9，axis=9）。
- 阻断 2：§4.11 `applyModelToEngine` 保持 `SetBool → applyLink`；若方向变化时链接尚未 attach（新建/重建或同一 apply 换方向+链接），`setOrientation` 在 `!m_first||!m_second` 处返回，union 不发生；随后 applyLink 按旧 m_rect apply，末尾 sync 写回旧跨轴。“同一帧方向+链接以 SetBool 后 union 为基准”不成立。要求先 attach 链接再 SetBool，或 applyLink 后显式 union；补“链接为空+同帧改方向+链接”测试。
- 测试措辞：T4 表“组宽/组高保持”应为“新跨轴组尺寸保持”；轴向按 parent available span 重算（竖 1200×397 → 横 1200×556），不要同时断言两方向都保持。T4 详细条目正确。
- 结论：v6 未通过复核，修正 11.2/11.3 并补 T4d/顺序测试后再复核；未改源码。

#### 2026-12-05 设计 v7 复核：通过（附非阻塞：链接替换/556 示例/parentless pending）

- 复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v7；完整意见见 `Temp/CR20261203008_Splitter_Linked_Orientation_Design_评审意见.md`。
- 已解决：`m_thicknessExplicit` 保护显式 thickness（setThickness/SetFloat/Builder 置 true，setOrientation 仅未显式用 H/V 默认；T4d 9→切换→9/axis=9）；`m_orientationPending` 覆盖 SetEnum 时链接未齐/非兄弟，setFirst/setSecond/setLinkedControls attach 后先 union 再 apply（T4e 空链接→SetEnum→SetPtr）；T4 措辞改为“新跨轴组尺寸保持”，轴向按 parent available span 重算。T12b/T4c/T14/delta/origin/span=0 保持。
- 非阻塞 1（链接替换）：pending 只在 SetEnum 时链接未齐/非兄弟置位；旧链接已齐但同帧替换为新面板+方向时，SetBool union 仍按旧面板，setSecond 后按旧 union apply。实际方向行/链接行分开、加载重建为空链接，风险低；建议补 T4f（旧→新+方向）或明确“替换链接先 attach 再 SetBool”/保留 orientation-dirty 到下一次 attach。
- 非阻塞 2（示例算术）：`1200×397 → 1200×556` 只在 thickness=4 时成立；parentH=720、first.top=160、thickness=6 时为 554。T4 详细 bullet 不按轴向断言，但示例应统一。
- 非阻塞 3（parentless attach）：`consumePendingOrientation` 在 `!getParent()` 时保持 pending；若先 attach 链接后挂 parent，挂载路径不 consume。正常构造传 parent 不受影响；建议先挂 parent 再 attach，或在 create/setParent 后补 consume。
- 结论：v7 通过复核，引擎先实施并交付 v7 DLL；设计器 §4.11 在新 DLL 到位后同步（当前 v2 DLL 下提前去 align 会方向切换回退）。CR 状态保持 open，未改源码。

#### 2026-12-05 v7 实施联调：设计器 closed

- 引擎交付：`UICornerstone.dll` SHA256 `814bb4b6e4c4934d0dd619cae772b74b2cfe876471d27e3e13ab26220afb39a4`；`test_cr_splitter_linked_orientation` 73/73、`test_cr_splitter_clear_links` 10/10、`test_cr_splitter_handle_drag` 12/12、全量 94 OK/0 FAILED、strict/Release 头文件 PASS。
- 设计器方向路径（§4.11）：方向属性行不再调用 first-based `alignSplitterLinkedLayout`，改走 `applySplitterOrientation`（SetBool + union 归一 + 定向回写 splitter/first/second 模型）；`fillPropertyPanel` 延迟到 tick，避免 ComboBox 回调内重入。`applyModelToEngine` 方向变化分支改为 SetBool → attach → union/回写；通用 extended 循环跳过 splitter `orientation`，避免 schema enum 先 SetEnum 导致 old==new、union 不触发。
- 画布根 `layout=anchor` 使顶层 Splitter 被判 `isEngineManaged()`，v7 `setOrientation` union 会 early-out；设计器新增 `normalizeSplitterUnionGeometry` 兜底：用 first/second live union 设 Splitter rect，再 `SetFloat("ratio")` 触发 `applySplitRatio`（该路径不受 isEngineManaged 拦截），最后定向 sync。
- 正常链接/打开路径：`alignSplitterLinkedLayout` 改为只对齐跨轴，轴向交给引擎 ratio；live linked 时 SetFloat+定向 sync，避免 second 被钉回模型宽度而越过 parent。
- 自测新增：方向行竖→横组宽保持（80..1280/1200）；横→竖组高保持；三模型与 live 一致；空链接 SetEnum→SetPtr union；正常链接 second.right=1280；auto=2 **616/0**、auto=3 REPORT-OK、strict PASS、Debug/Release 零警告。
- 非阻塞：v7 T4f（旧链接替换+方向同帧）在设计器 applyModel 路径已由“按模型链接 pre-normalize”覆盖，引擎测试仍可补；v7 示例 556 在 thickness=6 时应为 554，属文档示例算术，不影响实现。
- 结论：CR3008 设计器项 **closed**；引擎项以引擎镜像 closed 为准（本清单引擎行由引擎方维护，不代改）。

### CR状态

#### 设计器：closed（v7 DLL 814b…；方向 union/align/链接路径联调通过）
#### 引擎：closed（2026-12-05 实施并验证：thickness 显式保留 + orientation union/pending + 统一跨度/拖拽/键盘；测试 73/73，回归 94 OK）

## CR20261205001 Splitter linked 组边界与布局参与（含 stretch-x/stretch-y）

### 现状

用户将两个 Panel 放在画布根下，中间放 Splitter 调整。两个 Panel 未铺满画布（第二个 Panel 右侧有留白）。拖动 Splitter / 设 ratio 后，第二个 Panel 的右边界被扩展到画布右边缘（`second.right = parent.right`），而用户期望保持链接组原来的右边界。

设计器 v3.66 + 引擎 v7 已按 CR20261203008 的“second.right = parent.right”契约实现；该行为是 v7 设计/T9/T10 的显式验收，不是实现回归。用户已确认新语义：**保持第二面板原右边界**。

讨论过程、根 anchor 场景、布局参与规则、组合/测试矩阵见 `Temp/CR20261205001_Splitter_Linked_GroupBoundary_设计讨论.md`。关键核查：当前 anchor 枚举没有“只约束跨轴、轴向完全自由”的取值（9 宫格/stretch/fill 都会约束分割轴位置或尺寸）。用户已确认：**扩展 anchor，一起做**（新增跨轴-only anchor，已定名 `stretch-x`/`stretch-y`）。

### CR类型：bug

### 修订记录

#### 2026-12-05 初次提交CR

- 建议/要求：
  1. `computeAvailableSpan` 增加组边界：竖条 `groupRight = min(parent.right, max(first.right, second.right))`；横条 `groupBottom = min(parent.bottom, max(first.bottom, second.bottom))`；`span = groupBound - origin - thickness`。
  2. `applySplitRatio` / `setSplitRatio` 反算 / `updateDrag` / `endDrag` / `handleKeyEvent` / orientation union 全部使用该组边界；`second.right/bottom = groupBound`，且不越过 parent。
  3. 首次链接/加载时以 second 的原始 rect 为组边界；后续 apply 保持；外部移动/缩放 second 时更新组边界。
  4. 现有“组铺满 parent”布局结果不变（groupBound = parent edge）。
- 验收：
  - 两个 Panel 在 parent 内且 second 右侧留白时，拖 Splitter / 设 ratio / 键盘调整，`second.right` 保持原右边界，first 宽度变化；
  - `second.right/bottom` 不超过 parent；
  - orientation 切换保持新跨轴组尺寸；
  - T9/T10 改为断言 groupBound；新增 T16 右侧留白、T17 下侧留白；
  - 设计器打开/保存/重开、预览一致。
- 设计器当前状态：v3.66 已实现 CR3008 v7；该新语义需引擎交付后同步设计器 `applySplitterDragRatio`/align/自测（当前自测仍按 `second.right=1280`）。保持 open。
- 关联：CR20261203008（已 closed）；本 CR 是其“组边界取 parent 边界”的语义补充，不 reopen。

#### 2026-12-05 规则定稿：扩展 anchor + 布局参与判定

- 用户决策：扩展 anchor，一起做；新增跨轴-only anchor（已定名 `stretch-x` / `stretch-y`）：
  - `stretch-x`：`x=innerLeft+offset.left`、`width=innerWidth-offset.left-offset.right`，`y/height` 不变；
  - `stretch-y`：`y=innerTop+offset.top`、`height=innerHeight-offset.top-offset.bottom`，`x/width` 不变。
- 布局参与判定（按组，不做半布局）：
  1. 父 absolute/无布局，或无成员 anchor：手工 linked；组边界取 second 原 right/bottom（≤ parent）。
  2. 父 anchor，且 Splitter/first/second 三者都有同一个兼容跨轴-only anchor + 跨轴 offset 一致：linked 轴向可用；跨轴由 anchor 固定；轴向组边界保持。
  3. 父 anchor，其他任何 anchor 组合（9 宫格/stretch/fill、单侧、混合、offset 不一致、轴向 anchor）：布局优先；linked 自动拉伸禁用；UI 提示。
  4. 父 h-flow/v-flow：布局优先/引擎权重；linked 组边界不适用。grid：布局优先，Splitter 行为待引擎定义（建议禁用 linked + 提示）。
  5. orientation 切换重新判定兼容性；例如竖条 stretch-y 切横条后变成轴向约束，转布局优先。
- 影响面：schema/parser/AnchorLayout、设计器 14 项 anchor 数组→16 项、Splitter `isEngineManaged`/`computeAvailableSpan`/apply/ratio/drag/keyboard/orientation、测试 G1~G22。
- 完整讨论、组合矩阵、测试矩阵见 `Temp/CR20261205001_Splitter_Linked_GroupBoundary_设计讨论.md`。
- 已确认：短名 `stretch-x`/`stretch-y`；跨轴-only 采用“三成员全同 + 跨轴 offset 全同”才允许 linked 轴向，其他组合布局优先 + 提示；后续遇到实际场景再讨论放宽。
- 待确认：grid 下 Splitter 行为（建议禁用 linked 自动拉伸 + 提示，待引擎定义）。

#### 2026-12-05 设计 v1 评审：通过（附实施前澄清 + 补测）

- 评审对象：`design/CR20261205001_Splitter_Linked_GroupBoundary_Design.md` v1；完整意见见 `Temp/CR20261205001_Splitter_Linked_GroupBoundary_Design_评审意见.md`。
- 通过项：groupEdge 方向正确（正常布局=second 原边界，≤ parent）；Manual/FlowEngine/LayoutPriority 组级判定；stretch-x/stretch-y axis 映射；apply/ratio/拖拽/键盘/orientation 统一；T9/T10 显式 parent 边缘、T16/T17 留白、G13/G14 跨轴-only、G19/G20 schema/重开。
- 实施前必须明确 2.1：设计器是 C ABI 客户端，无法调用 C++ `getLinkedLayoutMode()`；需提供只读属性（如 `linked-layout-mode`，GetEnum/GetString，不新增 C ABI 函数）或给出设计器可执行的完整矩阵 + 同矩阵测试。当前设计器 v3.66 host union 只跳过 flow，未按 Priority 拦截，必须 gate。
- 2.2：LayoutPriority 下 setSplitRatio 是否触发 moved/更新 ratio 读回需明确；建议 Priority 只读 ratio、不触发 moved；G4~G7 补 geometry/ratio/事件断言。
- 2.3：groupEdge 用 max(first,second) 与“second 原边界”表述不完全一致（重叠时 first 可拉大）；groupEdge < thickness 时 second.right=groupEdge 可能不成立；外部移动 second 的采样需 G23。
- 补测：G23 外部移动采样、G24 groupEdge 退化、G25 仅 offset 无 anchor、G26 Priority→Manual、G27 Priority ratio/事件、G28 设计器/引擎矩阵一致。
- 其他：§4.4 normalizeOrientationUnion 的 cross-axis 竖条用 top/bottom、横条用 left/right，避免写反；方向双向切换都测。
- 结论：v1 核心设计通过，完成 2.1/2.2/2.3 澄清并补 G23~G28 后可进入实现；CR 设计器/引擎保持 open。

#### 2026-12-05 设计 v2 复核：通过（附实施注意）

- 评审对象：`design/CR20261205001_Splitter_Linked_GroupBoundary_Design.md` v2；完整意见见 `Temp/CR20261205001_Splitter_Linked_GroupBoundary_Design_评审意见.md`。
- v1 关注点已解决：只读属性 `linked-layout-mode`（manual/flow/priority）供设计器 GetEnum/按模式 gate；Priority/Flow `setSplitRatio` 只更新 ratio 读回、不 moved/几何；groupEdge 正常=secondEdge、重叠=union；`groupEdge<thickness` 无效、origin clamp 后退化；cross-axis 竖条 Y/横条 X；G23~G28 与探针 P1~P3。
- 实施注意（非阻塞）：①设计器 `normalizeSplitterUnionGeometry` 除 mode 外还要检查 invalid groupEdge，避免 engine no-op 但 host union 改几何（G24 设计器项）；②`alignSplitterLinkedLayout`/链接行回放同样按 mode gate，Priority 不写 second/splitter linked rect（G28）；③orientation 在 invalid/Priority 时早退；④G23 的 second.right=900 夹具需保证 firstEdge<900，否则 groupEdge=max 会>900，应断言 union；⑤链接未 attach 时 mode 可能受 splitter anchor 影响，UI/回放 attach 后重新 GetEnum；⑥确认既有调用方不再依赖 Flow/Priority `setSplitRatio` 触发 moved；⑦设计器 anchor 数组 14→16 与 schema/parser/strict 同步。
- 结论：v2 通过复核，可启动 anchor 扩展与组边界实施；实施时补设计器 G24/G28 与 P2/G23 夹具说明。CR 设计器/引擎保持 open。

#### 2026-12-06 设计器联调：closed

- 引擎交付：DLL SHA256 `8b0b093e…`（CR6001 补丁后仍含 CR5001 全部实现）；engine 57/57、全量 96 OK/0 FAILED。
- 设计器：anchor 数组/标签 14→16（`stretch-x`/`stretch-y`）；`linked-layout-mode` 只读属性 GetEnum 接入 `isSplitterLinkedManual`，`normalizeSplitterUnionGeometry`/`alignSplitterLinkedLayout`/`applySplitterDragRatio`/`applyModelToEngine` 方向分支按 manual gate；host union 增加 groupEdge<thickness 早退；不再复制 parent/anchor 矩阵。
- 自测：second.right=1000 留白组边界、设计器 drag 保持 1000、Priority 模式 host union/方向切换不改几何、anchor 列表含 stretch-x/y；auto=2 **620/0**、auto=3 REPORT-OK、strict PASS、Debug/Release 零警告。
- 结论：CR20261205001 设计器项 **closed**；引擎项以引擎镜像 closed 为准（本清单不代改引擎行）。

### CR状态

#### 设计器：closed（DLL 8b0b…；anchor 16/mode gate/组边界 620/0）
#### 引擎：closed（2026-12-06 实施并验证：组边界 + stretch-x/stretch-y + linked-layout-mode/三模式；测试 47/47，回归 96 OK）

## CR20261206001 Splitter 无 linked 手柄模式 setSplitRatio 不再触发 moved

### 现状

CR20261205001 引擎 v2 实施后，设计器 `auto=2` 出现回归：

- `designer: property label splitter drag follows 1:1` FAIL；
- 属性面板标签列 Splitter 是**无 linked 面板的手柄模式**（`CreateSplitter` 后仅移动自身，由宿主 moved 回调更新 label-width）；
- 该自测通过 `SetRect(+40)` + `SetFloat("ratio", 0.58)` 触发 moved，但 v2 的 `Splitter::setSplitRatio` 只在 `Manual && m_first && m_second` 分支内计算 `fireMoved`：
  ```cpp
  if (getLinkedLayoutMode() == LinkedLayoutMode::Manual && m_first && m_second) { ... fireMoved ... }
  // 无 linked 手柄模式：ratio 更新，但 fireMoved 永远为 false
  ```
- v7 行为是无 linked 时 ratio 变化也触发 moved；`Splitter_Design §8.9` 手柄模式与 moved 回调契约依赖该行为。设计 v2 表格也把 Manual 标为“apply + moved”，未排除无 linked 手柄模式。

另发现一个边界：`setOrientation`/`consumePendingOrientation` 在 `groupEdge<thickness` 时先调用 `normalizeOrientationUnion()`，再 `applySplitRatio()` 失败；跨轴仍被 union 修改，违反“无效退化不改几何”。

### CR类型：bug

### 修订记录

#### 2026-12-06 初次提交CR

- 建议/要求：
  1. `setSplitRatio` 在 `LinkedLayoutMode::Manual` 且无 first/second（手柄模式）时，若 ratio 实际变化，触发 moved（不 apply/不改几何）；Flow/Priority/无效退化继续不 moved。
  2. `setOrientation`/`consumePendingOrientation` 在 Manual 下先调用 `computeAvailableSpan`；无效（`groupEdge<thickness`/无同父）时直接返回，不调用 `normalizeOrientationUnion`，不修改跨轴。
  3. 补引擎测试：无 linked `setSplitRatio` 触发 moved 一次；无效 groupEdge + orientation 不改任何 rect/moved。
- 验收：
  - 设计器 `auto=2` 的 `property label splitter drag follows 1:1` 恢复；
  - 无 linked 手柄模式 `SetFloat(ratio)` 触发 moved，拖拽仍 1:1；
  - 无效 groupEdge + 方向切换不改几何、不 moved；
  - CR20261205001 的 G1~G28 与全量回归不回归。
- 设计器当前状态：已开始 anchor 16/mode gate 改动；组边界自测夹具已改为 second 原右 1280，auto=2 现为 **615/1**，仅剩 property label splitter moved 回归；未完成、未提交。
- 关联：CR20261205001（v2 已 closed；本 CR 为其手柄模式回归/退化边界补丁）。

#### 2026-12-06 设计 v1 评审：通过（附实施注意 + 补测）

- 评审对象：`design/CR20261206001_Splitter_HandleMoved_InvalidOrientation_Design.md` v1；完整意见见 `Temp/CR20261206001_Splitter_HandleMoved_InvalidOrientation_Design_评审意见.md`。
- 通过项：无 linked 手柄 `setSplitRatio` 恢复 moved（ratio 读回、一次、无几何）；有 linked Manual 保持 v2；Flow/Priority 不 moved；orientation/consume 先 `computeAvailableSpan`，无效不 union/不 apply；H1~H11 覆盖方向正确。
- 实施注意：①手柄分支应显式 `!m_first && !m_second`，单侧 linked 不要落入 `else` 手柄分支；补单侧用例。②无效 orientation 清 pending 后，groupEdge 恢复 valid 时不会自动重新 union；需明确宿主 SetRect/重设方向或保留 orientation-dirty，补 H7b。③consumePending 区分链接未齐（保留 pending/false）、同父无效（清 pending/true）、非同一父（保留 pending/false）；H8 细分。④H7 只断言 rect 不变，视觉/命中厚度会随方向/厚度变化。⑤H10 注意首次 SetFloat(0.62) 会 moved 但 boundary 未变，断言按 SetRect+SetFloat(0.58) 的 label-width。⑥H6 补 no-link Flow/Priority 子用例。
- 结论：v1 通过，澄清 2.1/2.2/2.3 并补 H1/H6/H7b/H8 后可实施；CR 设计器/引擎保持 open。

#### 2026-12-06 设计器联调：closed

- 引擎交付：DLL SHA256 `8b0b093e…`；`test_cr_splitter_group_boundary` 57/57、全量 96 OK/0 FAILED、strict/Release 头文件 PASS。
- 引擎实现：无 linked 手柄 Manual `setSplitRatio` 恢复 moved（ratio 读回、一次、无几何）；单侧半链接只读回/no moved；linked 合法 v2/无效 no moved；Flow/Priority no moved；`m_orientationDirty` 无效 orientation 记录，后续 groupEdge 恢复下一次 apply 自动 union。
- 设计器：`property label splitter drag follows 1:1` 恢复；auto=2 **620/0**（含 CR5001 的 anchor 16/mode gate/组边界测试）；auto=3 REPORT-OK、strict PASS、Debug/Release 零警告。
- 结论：CR20261206001 设计器项 **closed**；引擎项以引擎镜像 closed 为准（本清单不代改引擎行）。

### CR状态

#### 设计器：closed（DLL 8b0b…；手柄 moved/半链接联调 620/0）
#### 引擎：closed（2026-12-06 实施并验证：手柄 moved 恢复 + invalid orientation 早退；测试 57/57，回归 96 OK）

## CR20261206002 LayoutParser onSplitterMoved 传 nullptr，导出工程读不到 ratio

### 现状

从 `Splitter testing.csd` 导出 C++ 工程，绑定 `onSplitterMoved` 后拖动 Splitter，日志 ratio 始终为 0。

源码核实 `LayoutParser.cpp` Splitter 事件绑定：

```cpp
sp->setOnSplitterMoved([handler](shared_ptr<Splitter>, float) {
    handler(nullptr);   // 丢弃 Splitter 控制与 ratio
});
```

导出宿主通过 `UICornerstone_RegisterAction` 注册的 `UIActionCallback` 只收到 `UIControlHandle ctl`；这里 `ctl=nullptr`，handler 内 `UICornerstone_GetFloat(inst, ctl, "ratio", &r)` 返回失败/0。

设计器事件面板已补齐 `onSplitterMoved` 注册项（history 529），但导出工程仍受引擎参数传递影响。设计期桥接只打印 handler 名，不涉及 ratio。

### CR类型：bug

### 修订记录

#### 2026-12-06 初次提交CR

- 建议/要求：
  1. `LayoutParser` 的 Splitter `onSplitterMoved` 绑定把实际 Splitter 传给 handler：
     ```cpp
     sp->setOnSplitterMoved([handler, sp](shared_ptr<Splitter>, float) {
         handler(sp);
     });
     ```
     这样导出 handler 可通过 `ctl` 读回 `ratio`；不改变 `UIActionCallback` ABI。
  2. 若希望 handler 直接拿 ratio 参数，需要另行设计 action payload/新 ABI；本 CR 先按“有效 ctl + ratio 读回”验收，避免扩大 ABI。
  3. 检查同一 `LayoutParser` 其它事件是否也有 `handler(nullptr)` 丢 sender 的情况；至少 Splitter 修正。
- 验收：
  - 导出 C++ 工程绑定 `onSplitterMoved`，拖动后 `ctl` 非空、`GetFloat("ratio")` 与 Splitter 实际比例一致（0~1），日志不再恒 0；
  - C 导出工程 `UICornerstone_GetFloat(inst, ctl, "ratio")` 同理；
  - 设计器事件面板绑定/导出 event_list 保持；
  - 无 linked 手柄/半链接/Flow/Priority 的 moved 语义不受影响。
- 设计器当前状态：事件面板已可绑定（history 529）；无需额外设计器代码，等引擎修正/新 DLL 后复验导出工程。
- 关联：CR20261206001（moved 手柄语义）、history 529（事件面板补注册项）。

#### 2026-12-06 设计 v1 评审：通过（附实施注意 + 补测）

- 评审对象：`design/CR20261206002_LayoutParser_EventSender_Design.md` v1；完整意见见 `Temp/CR20261206002_LayoutParser_EventSender_Design_评审意见.md`。
- 通过项：根因准确；方案 A（lambda sender 传 handler）不改 ABI；审计覆盖 StatusItem、ContextMenu MenuItem、ListView column/cell、Tab、Tree node edit、ColorPicker、NumericUpDown、Splitter；StatusItem 保留 nullptr；E1~E7 方向正确。
- 实施注意：①所有审计事件都有 sender 参数，直接在 lambda 使用 sender；不要捕获 owning shared_ptr（self-cycle 泄漏），§4.3 的捕获建议需限定/删除；②ContextMenu MenuItem 的 handler 放在 try/catch 内，保持菜单关闭；③E1/E2 按模式构造 ratio 断言（linked 可能反算，不必然等于请求值）；④E5 逐一覆盖 6 类 sender 非空/类型正确；⑤文档补导出 handler 的 ctl+GetFloat("ratio")/GetMovedPosition 示例；⑥StatusItem ctl=null 的用户手册说明。
- 结论：v1 通过，按 2.1~2.6 实施并补测后可交付；CR 设计器/引擎保持 open。

#### 2026-12-06 设计器复验：closed

- 引擎交付：DLL SHA256 `eb3c3472ec8194648d454536164a90d27e22c1daccaac7a10fad25ce05a0a40d`；已同步 Debug/Release 构建输出。检视 `LayoutParser.cpp`：Splitter、ContextMenu MenuItem、ListView column+cell、TabControl、TreeView node edit、ColorPicker、NumericUpDown 均把回调 sender 传给 handler；StatusBar StatusItem 保持 `handler(nullptr)`；未改 `UIActionCallback` ABI。
- 设计器导出链路：`Temp/cr6002_export_harness` 加载 `Temp/Splitter testing.csd`，经 `CanvasPane::OpenProject` + `ExportCodeCpp` 生成 `Temp/cr6002_export_cpp`（生成后仅增加模拟拖动打印，未改 handler 逻辑）；`layout.json` 携带 `events.onSplitterMoved`，`main.cpp` 注册 action，`events.cpp` handler 通过 `ctl` 读 `ratio`。
- 拖动复验：模拟左键拖动 `split_3` +60px → `ctl` 非空、ratio **58.008011%**；`split_7` -50px → `ctl` 非空、ratio **63.016754%**；`GetMovedPosition()` 探针返回 **0.630168**。导出工程内 `UICornerstone.dll` SHA256 同为 `eb3c3472…`。
- 回归：引擎专项 `test_cr_layout_event_sender` 本机复跑 **18/18**；auto=2 **621/0**、auto=3 REPORT-OK、strict PASS；Debug/Release 构建零警告；Release auto=2 **621/0**、auto=3 REPORT-OK。
- 观察（不阻塞本 CR）：`TreeView onSelect` 仍捕获 `tv`、数据绑定 CheckBox 捕获强引用 `weakCB`，存在 self-cycle 泄漏；已另登记 **CR20261206003**，本 CR 验收不受影响。
- 结论：CR20261206002 设计器项 **closed**；引擎项以引擎镜像 closed 为准（本清单不代改引擎行）。

### CR状态

#### 设计器：closed（DLL eb3c…；导出工程 ctl 非空、ratio 58.008/63.017、GetMovedPosition 0.630168）
#### 引擎：closed（2026-12-06 实施并验证：LayoutParser Control sender 修复；测试 18/18，回归 97 OK）

## CR20261206003 LayoutParser 回调仍存在 self-cycle 强引用

### 现状

CR20261206002 检视时发现两处回调 lambda 捕获 owning shared_ptr，形成 control → callback → control 引用环，控件析构无法执行：

1. `LayoutParser.cpp` TreeView `onSelect`：
   ```cpp
   tv->setOnSelect([handler, tv](shared_ptr<TreeView>, const string&) {
       handler(tv);
   });
   ```
   `TreeView::selectNode` 已传入 `dynamic_pointer_cast<TreeView>(getThis())`，sender 非空，无需捕获 `tv`。
2. 数据绑定 CheckBox `onCheckChanged`：
   ```cpp
   shared_ptr<CheckBox> weakCB = cb;
   cb->setOnCheckChanged([s, dataContext, weakCB](shared_ptr<CheckBox>, CheckState, CheckState newState) {
       ...
   });
   ```
   变量名 `weakCB` 实为强引用，且 lambda 体内未使用；CheckBox 持有回调、回调持有 CheckBox，形成引用环。

CR20261206002 评审已要求“有 sender 时直接使用 sender，不捕获 owning shared_ptr（self-cycle 泄漏）”；本项为同类遗漏，不影响 CR6002 的 ratio 功能验收。

### CR类型：bug

### 修订记录

#### 2026-12-06 初次提交CR

- 建议/要求：
  1. TreeView `onSelect` 改为 `[handler](shared_ptr<TreeView> sender, const string&) { handler(sender); }`。
  2. CheckBox 数据绑定删除未使用的 `weakCB` 捕获；若确需保活，改用 `weak_ptr` 并在回调内 lock。
  3. 顺带审计 `LayoutParser.cpp` 其它 lambda 的 owning shared_ptr 捕获（`[handler, ...]`/数据绑定）。
- 验收：
  - TreeView onSelect handler 收到非空/类型正确 sender；
  - 加载含 TreeView onSelect / CheckBox 双向绑定的布局并销毁实例后，控件可析构（可用弱引用/存活计数/泄漏检测验证）；
  - CR20261206002 的 18/18 与全量回归不回归。
- 设计器当前状态：无需设计器代码改动；CR20261206002 导出 ratio 已通过。
- 关联：CR20261206002（sender 修复/评审注意①）。

### CR状态

#### 设计器：closed（无需设计器改动）
#### 引擎：open

## CR20261208001 Splitter moved 触发频率需统一（Manual/Flow/Handle）

### 现状

用户复验 `Temp/Splitter testing.csd` 导出的 C++ 工程：

- `split_3`/`split_7` 为 Manual linked（`first-linked/second-linked`，普通父容器），`onSplitterMoved` 只在松开鼠标时触发一次；
- `split_10` 为 FlowEngine（父 `panel_8` 为 h-flow，邻居 `panel_9`/`panel_11` 通过 `flow-weight` 弹性补偿），拖动期间几乎每次 MouseMove 都触发 `onSplitterMoved`。

源码核对：

- Manual：`updateDrag` 只改 first/second/splitter 几何，不更新 `m_splitRatio`，也不 fire；`endDrag` 调用 `setSplitRatio(candidate)`，实际比例变化时触发一次 moved。
- FlowEngine：`updateDrag` 直接 `updateEngineDrag(delta)`；该函数末尾按 splitter 中线计算 ratio，`r != m_splitRatio` 时每次 MouseMove 都触发 `m_onSplitterMoved` + CCallback。
- 手柄模式：`updateDrag` 中 ratio 变化时也即时触发 moved。
- LayoutPriority：拖拽不改几何、不触发 moved。

该行为与 CR20261205001 设计一致（FlowEngine “实际权重变化时 moved”），但 `docs/controls/splitter.html` 的 moved 行只写“拖拽结束（endDrag）及 setSplitRatio 后”，未说明 FlowEngine/手柄模式在拖拽期间多次触发，导致用户误以为导出器或回调有问题。

### CR类型：requirement

### 修订记录

#### 2026-12-08 初次提交CR

- 建议/要求：
  1. 更新 `docs/controls/splitter.html` 的 moved 触发时机：按 Manual / FlowEngine / Handle / Priority 分别说明频率；补充导出 handler 可能被多次调用、应轻量/幂等/自行节流。
  2. 引擎测试补“频率”断言：FlowEngine 拖拽期间 moved 次数 >1（或至少每次实际比例变化一次），Manual linked 松开后恰好 1 次，Priority 0 次；现有 `test_splitter` 只断言 `>=1`。
  3. 设计器随后明确要求统一触发语义（见下一修订记录）；本条仅记录初始文档不一致，不接受“仅补文档”作为最终结论。不改 ABI/回调签名。
- 验收：
  - 文档与实现一致；
  - 测试覆盖 Flow/Manual 的频率差异；
  - 现有 moved/ratio、CR20261205001、CR20261206001、CR20261206002 回归不回归。

#### 2026-12-08 设计器要求：统一触发频率（不接受仅补文档）

- 背景：同样绑定 `onSplitterMoved`，Manual linked 只在松开时回调一次，FlowEngine/Handle 在拖动中多次回调；开发用户无法用同一套 handler 假设处理，容易重复执行/漏执行。仅修文档不能消除困惑，要求引擎统一语义。
- 建议/要求：
  1. **统一为“拖动期间每次实际 ratio 变化触发”**：Manual linked、FlowEngine、无 linked 手柄模式一致；比例未变化/鼠标未动不触发。
  2. 松开时若最终 ratio 与最后一次已触发值不同，补一次；相同则不重复。避免“最后一次移动已触发、松开又重复同值”。
  3. 本次统一范围是“拖拽”：Manual/Flow/Handle 均按拖动中实际 ratio 变化触发；Priority 不触发。程序化 `setSplitRatio` 保持现有模式语义（Manual apply + 实际变化 moved；Flow/Priority 只读回、不 moved），文档单独说明；若后续要求 setter 也统一，另立 CR。三种可拖动模式不得再出现“一个拖动结束一次、另一个每变化一次”。
  4. 不新增 ABI/回调参数。若引擎坚持“所有模式只在松开触发一次”，则必须另设实时事件（如 `moving`）承载拖动中的 ratio，否则会破坏 Flow/handle 现有实时消费者（设计器属性标签列、宿主实时布局）。
  5. 更新 `docs/controls/splitter.html` 与测试：明确“moved = 实际 ratio 变化”；补频率断言（Manual/Flow/Handle 对同一段拖动产生相同次数；Priority 0；松开同值不重复）。
- 验收：
  - 导出 C++ 工程对 `split_3`/`split_7`（Manual）与 `split_10`（Flow）做相同轨迹拖动，回调次数模式一致，ratio 序列一致；
  - 手柄模式同轨迹一致；Priority 不触发；
  - 松开不重复同值；程序化 `setSplitRatio` 行为文档/测试一致；
  - 现有 CR20261205001/6001/6002 与全量回归不回归；不改 ABI。
- 设计器当前状态：`control-testing.md` 暂按当前实现说明；等引擎统一/DLL 后更新频率与验收，设计器项保持 open。
- 关联：CR20261205001（Flow/Manual/Priority 模式）、CR20261206001（手柄 moved）、CR20261206002（sender/ratio 读回）。

#### 2026-12-08 设计 v1 评审：未通过（需 v2）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261208001_Splitter_MovedFrequency_Design.md` v1；完整意见见 `Temp/CR20261208001_Splitter_MovedFrequency_Design_评审意见.md`。
- 通过项：目标/方案 A 正确；Manual-Flow-Handle 频率统一、Priority 0、程序化 setSplitRatio 保持、文档/F1~F10 方向正确；不新增 ABI。
- 阻断项：
  1. `m_splitRatio` 不能同时是“当前 ratio 读回”和“最后发射值”：Flow/Priority/半链接/无效 setter 会更新读回但不 moved，破坏去重不变量。需分离 last-emitted/baseline（建议 `m_lastDragRatio`，startDrag 重置，emit 更新）。
  2. `setSplitRatio` 复用 helper 的时序未写清：先写 m_splitRatio 再算 actual 会导致 min clamp 回原值时误发；需保留 old/current，actual 与 baseline 比较后再更新。
  3. 半链接拖拽缺失：当前 `!hasBoth` 分支会把手柄和半链接都算进去，helper 化后半链接可能 moved，违背 CR6001；需显式 `!m_first && !m_second` 区分并补 F11。
  4. F6 用 MouseUp 位置构造“最终值不同”不成立：endDrag 用 m_rect/span，不用 Up 坐标；需用外部几何变化/测试入口构造，或说明为不可达防御路径。
- 非阻断：F1~F3 需固定夹具保证每步超过 epsilon；补 handler `SetFloat/SetRect` 重入；F9 覆盖 GetMovedPosition；ratio 数值差异需文档说明。
- 结论：v1 未通过，修 B1~B4 后提交 v2 复核；设计器/引擎保持 open，不进入实施。

#### 2026-12-08 设计 v2 复核：未通过（需 v3/补充修订）

- 复核对象：`D:/GitSpace/UIControls/design/CR20261208001_Splitter_MovedFrequency_Design.md` v2；完整意见见 `Temp/CR20261208001_Splitter_MovedFrequency_Design_评审意见_v2.md`。
- 已修正：B1 独立 `m_lastDragRatio` baseline、B2 setSplitRatio 先算 actual、B3 半链接显式区分、B4 F6 改外部几何；F11/F12/F9 已补。
- 剩余阻断：
  1. **B5**：`fireMovedOnce` 在拖动中由 handler `SetFloat` 重入时也会真实发射，但 v2 规定它不更新 `m_lastDragRatio`；baseline 过期会导致 F12 重复/漏发。要求本次拖拽内所有实际发射路径都更新 baseline（或明确禁止拖动中 setter，F12 预期需改）。
  2. **B6**：`endDrag` candidate 仍取 `m_rect.left/top`，F6 只改 first/second rect 不会改变 candidate，补发仍不可构造。建议 candidate 改用 `m_first->getRect().width/height ÷ span`（与 §4.3 一致），或 F6 同时改 splitter rect 并明确说明。
- 非阻断：F11 半链接分支可达性、F1~F3 span 口径/夹具、setSplitRatio 第二次 compute 失败回退、F12 SetRect 重入断言、m_lastDragRatio 初值/reset。
- 结论：v2 未通过，修 B5/B6 并明确 F11/F12 后提交 v3 复核；设计器/引擎保持 open，不实施。

#### 2026-12-08 设计 v3 复核：通过（附实施注意）

- 复核对象：`D:/GitSpace/UIControls/design/CR20261208001_Splitter_MovedFrequency_Design.md` v3；完整意见见 `Temp/CR20261208001_Splitter_MovedFrequency_Design_评审意见_v3.md`。
- 阻断复核：B5 已由统一 `emitMoved`（所有实际发射同步 `m_lastDragRatio`）解决；B6 已由 `endDrag` candidate 改用 first/second 几何解决，F6 可构造；B1~B4 保持。
- 实施注意：①F7 补“当前读回与 baseline 分叉后再 setter”的边界，明确同值 suppress 语义；②F1~F3 固定 span/步长夹具与期望次数；③F6 明确只验补发/ratio，不要求 splitter rect 重排；④F11a/F11b 入口/防御边界；⑤F12 SetRect 重入断言几何/baseline；⑥F13 避免 apply 几何副作用歧义；⑦`m_lastDragRatio` 保持私有、startDrag 重置，不进 ABI/JSON。
- 结论：v3 通过设计复核；按 §4/§5 实施并交付新 DLL，设计器随后复验 split_3/split_7（Manual）与 split_10（Flow）频率并关闭设计器项。

### CR状态

#### 设计器：open（等引擎实施/新 DLL 后复验频率并关闭）
#### 引擎：closed（2026-12-08 实施并验证：拖拽 moved 频率统一；测试 71/71，回归 97 OK）

## CR20261209001 LayoutParser 未绑定 AnimationEnded 事件

### 现状

引擎 `LuotiAni` 在非循环播放到最后一帧后执行 `fireCCallback(PropertyNames::kEventAnimationEnded, CCallbackData::Int, &m_id)`，Binding `Event` 已提供 `IsAnimationEnded()` / `GetAnimationEndedId()`；设计器事件页新增 `onAnimationEnded`（bind=`animation-ended`）后，预览实例通过 `Control::SetCallback("animation-ended", ...)` 可以触发。

但导出链路 `LayoutParser::parseAnimation()` 只解析矩形/资源/`playing`，没有调用 `parseEvents()`，也没有对 `events.onAnimationEnded` 做 `setCallback`。因此导出工程 `layout.json` 里即使存在该事件，导出 C/C++ handler 也不会被注册/调用。

复现：Animation 资源设 `loop=false`、总帧数较小；事件页绑定 `onAnimationEnded`，导出工程运行至最后一帧，handler 不触发；设计器预览可触发。

### CR类型：bug

### 修订记录

#### 2026-12-09 初次提交CR

- 建议/要求：
  1. `LayoutParser::parseAnimation()` 解析 `events.onAnimationEnded`（或引擎最终约定的键名），并 `setCallback(PropertyNames::kEventAnimationEnded, ...)`；
  2. 与其它事件一致，回调传实际 `LuotiAni` sender，便于宿主读取动画 id/属性；不要只传 `nullptr`；
  3. 更新引擎手册 Animation 事件章节，明确非循环结束触发一次、循环不触发、负载为动画 id。
- 验收：
  - `layout.json` 的 `events.onAnimationEnded` 能在导出 C/C++ 工程触发；
  - handler 的 `ctl` 非空，`Event::GetAnimationEndedId()` / C ABI `UIEventData.data.intVal` 与动画 id 一致；
  - 非循环结束触发一次，循环播放不触发；
  - 设计器事件页绑定、保存/重开、导出注册一致；
  - 不引入 ABI 变更。

#### 2026-12-09 设计 v1 评审：通过（附实施注意）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261209001_LayoutParser_AnimationEnded_Design.md` v1；完整意见见 `Temp/CR20261209001_LayoutParser_AnimationEnded_Design_评审意见.md`。
- 重点确认：动画 `intVal` 保持 -1（JSON 字符串 id 不映射）；识别具体动画用 `ctl + GetString("id")`。删除 `LuotiAni::m_id` 遮蔽、统一 `ControlImpl::m_id` 方向正确；需在构造设 -1、custom event `customPtr` 与 `fireCCallback` 同源，并补 `getId()` 默认变化回归。`parseEvents(ani,j)` 放在 `playing` 后、`return` 前且覆盖无 `path` 占位动画；`path` 失败返回 nullptr 不绑定。
- 实施注意：类型化 handler 与 C ABI 各一次；`m_isPlaying=false` 先于回调；handler 内 `play()` 属新周期；建议 handler 异常处理与现有事件一致并写入文档。新增 `kEventKeyAnimationEnded` 时同步 Binding 头；A3/A4 断言 `getId`/`animationId`/`intVal` 三者一致，A8 覆盖占位动画，A9 连续 parse 两次。
- 结论：设计通过，按注意项实施；无阻断。

### CR状态

#### 设计器：closed（事件页/预览已接入；导出待引擎本 CR）
#### 引擎：closed（2026-12-09 实施并验证：LayoutParser 绑定 onAnimationEnded；test_cr_layout_animation_event 18/18，全量回归 99 OK，SFML 18/18，raylib 18/18，DLL `ae7508e2…`）

## CR20261209002 Slider 支持圆形滑块

### 现状

Slider 当前 `getThumbRect()` 返回矩形，绘制路径为 `fillRect(thumbR)` + `drawRect(thumbR)`（`src/Slider.cpp`），属性只有 `thumb-size`，没有 `thumb-shape` / `thumb-radius`。因此水平/垂直 Slider 的滑块始终是方形，无法做圆形外观。

用户确认需要圆形滑块：圆形视觉更好，但关注绘制/交互性能（拖拽时每帧重绘、缩放、悬停/按下态）。

### CR类型：requirement

### 修订记录

#### 2026-12-09 初次提交CR

- 建议/要求：
  1. 新增 `thumb-shape` 枚举：`square`（默认，保持现有工程外观）| `circle`；可预留 `round-rect` + `thumb-radius` 作为后续扩展。JSON / Binding / C ABI 均可达。
  2. 圆形绘制优先使用已有 RenderDevice 能力或按 (size, scale, state) 缓存的纹理/网格，避免每帧分配、临时 Surface 或重建纹理；水平/垂直、缩放、悬停/按下边框都要复用同一方案。
  3. 命中测试可继续使用 thumb 的包围盒（圆形不做精确圆命中），避免增加交互复杂度；若做精确命中需提供开关并写入文档。
  4. 保持 `thumb-size`、`thumb`/`thumb-border`/`thumb-hover`/`thumb-pressed` 颜色、值 clamp、step 吸附、提交事件语义不变；默认 `square`。
  5. 性能验收：同一轨迹对比 square/circle 的静态、拖拽、窗口缩放、hover/pressed 切换；给出帧时间/CPU/GPU 实测数据，确认无每帧分配、无明显帧时间回退。若圆形路径有明显开销，允许用缓存纹理方案但需说明缓存失效条件（size/scale/DPI/状态色变化）。
  6. 更新引擎手册 Slider 属性/图例；设计器待引擎 DLL 交付后补 `thumb-shape` 属性行、导出映射、SVG（圆形图示）与测试指引。

- 验收：
  - `thumb-shape=circle` 时水平/垂直滑块显示圆形，边框/悬停/按下/缩放正确；
  - 默认 `square` 与旧工程外观、布局、点击命中一致；
  - 拖拽/点击轨道/键盘/setValue 的 value 语义与事件频率不变；
  - 性能实测无明显回退，无每帧堆分配/纹理重建；
  - C ABI / Binding / JSON 读写一致，保存/重开保留；
  - 设计器属性面板、导出 C/C++、预览、测试文档同步。

#### 2026-12-09 设计 v1 评审：通过（附实施注意 + 实施前补测）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261209002_Slider_ThumbShape_Design.md` v1；完整意见见 `Temp/CR20261209002_Slider_ThumbShape_Design_评审意见.md`。
- 重点确认：当前无 `thumb-pressed`，同意不新增、按压沿用 hover，需同步修正 CR 文字。非等比缩放取短边保持正圆、命中继续用 `thumbR` 包围盒，同意；补 **S9b 非等比 scale** 像素测试。性能口径同意限定为“Slider 侧无每帧分配/无纹理重建”，SDL3 `drawTriangles` 内部既有分配需测量/报告，不作为端到端零分配；S11 报告绝对 draw CPU/端到端帧时间/重建次数，2x 仅作上限，不伪造 GPU 数据。
- 实施注意：`m_circleScratch` 重建时 reserve，首帧后拖拽零分配；失效键含 shape/d/bw/fill/border/segments；`bw` 语义与非等比边框固定；圆环内半径钳制避免负半径；24~64 段小尺寸视觉检查；`RenderDevice.h` 引入后检查依赖。嵌套 `thumb.shape` 优先、扁平 `thumb-shape` 需显式解析代码，S4 覆盖共存。
- 结论：方案可行，通过；实施前补 S9b、扁平键解析说明、性能/分配口径与 CR 文字修正。

### CR状态

#### 设计器：open（待引擎 DLL 后补属性行/导出/SVG/文档）
#### 引擎：closed（2026-12-09 实施并验证：thumb-shape square/circle；test_cr_slider_thumb_shape 27/27，全量回归 99 OK，SFML 27/27，raylib 27/27，DLL `ae7508e2…`）

## CR20261210001 Dialog 按钮顺序 button-order

### 现状

Dialog 当前默认按钮顺序固定为「取消在左、确认在右」（`Dialog::layoutContent()`），没有顺序配置属性。该顺序符合 macOS / Android / OpenHarmony / GNOME 习惯，但 Windows / KDE 用户通常期望「确认在左、取消在右」。现有 `confirm-button.rect` / `cancel-button.rect` 只能逐个覆盖位置，无法只切换顺序。

### CR类型：requirement

### 修订记录

#### 2026-12-10 初次提交CR

- 建议/要求：
  1. Dialog 新增 `button-order` 枚举：`cancel-confirm`（默认，保持现有工程外观）/ `confirm-cancel`；JSON / schema / C ABI / Binding 均可达。
  2. 仅在两个按钮都未显式设置 `confirm-button.rect` / `cancel-button.rect` 时，`button-order` 决定自动布局；显式 rect 优先，避免破坏自定义布局。单侧显式 rect 的行为需在设计文档中明确（建议显式侧固定、另一侧按 order 自动放置，或要求两侧同时显式）。
  3. `ConfirmPopup` 只有确认按钮、`Popup` 无按钮，不受影响；`Dialog` 默认值保持 `cancel-confirm`，旧工程像素/布局不变。
  4. 按钮宽度/高度/gap、`confirm-visible`、确认/取消事件、关闭语义不变。
  5. 更新 schema、手册 Dialog 属性/示例、API 映射；设计器待 DLL 交付后补 `button-order` 属性行、导出映射、预览与测试指引。
- 验收：
  - `cancel-confirm`：取消左、确认右；`confirm-cancel`：确认左、取消右；两者按钮不重叠、gap 正确；
  - 默认值/旧工程保持取消左、确认右；显式 rect 时 order 不覆盖；
  - `confirm-visible=false` 时剩余按钮位置合理；
  - C ABI/Binding `SetEnum/GetEnum("button-order")` 一致，保存/重开保留；
  - 设计器属性面板、导出 JSON、用户手册同步；
  - 提供 Windows/KDE 风格的示例截图与自动化矩形断言。

#### 2026-12-10 设计 v1 评审：通过（附实施注意；修正 D3b）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261210001_Dialog_ButtonOrder_Design.md` v1；完整意见见 `Temp/CR20261210001_Dialog_ButtonOrder_Design_评审意见.md`。
- 单侧显式 rect：同意“显式侧固定、自动侧优先自然槽、冲突换槽”，但 D3b 示例 `(142,142,90,30)` 与右槽 `(230,142,80,28)` 实际重叠，属于两槽均冲突；必须修正示例并补 D3c，不能宣称自动侧一定无重叠。
- 运行期 confirm-visible：同意补齐；需精确 content rect（与可见时一致 `h-padding*2-btnH-padding`）、禁止空指针、补建/隐藏幂等，补 D6/D7 像素/rect 断言。
- 极窄 Dialog：同意沿用溢出行为，文档明确由宿主调整尺寸/显式 rect，不新增自适应。
- 其它注意：button-order 仅 Dialog 响应；默认 cancel-confirm 像素不变；显式两侧时 order 不覆盖；confirm-visible=false 时显式 confirm rect 不参与；Dialog_Design 校正默认顺序；补 D3c/D7。
- 结论：设计通过，实施前修正示例/补测；无架构阻断。

### CR状态

#### 设计器：open（待引擎 DLL 后补属性行/导出/预览/文档）
#### 引擎：closed（2026-12-10 实施并验证；检视回归修复后：test_cr_dialog_button_order 78/78，全量回归 100 OK，SFML/raylib 78/78，ColorPicker 回归已修，DLL `834db239…`）

## CR20261211001 声明式 Popup/Dialog/ConfirmPopup 关闭后被自动销毁

### 现状

`LayoutParser` 只把顶层 `dialogs` 数组中的弹窗加入 `m_dialogs`，`UICornerstone_LoadLayout` 再放入 `popupPool`；`controls` 数组中的 `dialog`/`popup`/`confirm-popup` 仅挂在 bench。`Popup::close()` 会从 bench 移除自身，若 `popupPool` 没有引用，最后一个 `shared_ptr` 在 close 结束时释放：

- 在按钮点击回调内 close：按钮/宿主对象可能在事件分发栈上析构，导出 C++ 工程点击确定/取消后挂死；
- close 后 `FindControl` 返回的句柄仍指向已释放对象；再次 `SetBool("visible",1)` 报 `control handle ... NOT owned by instance`。

设计器导出把根 Dialog 放在 `controls`，因此导出工程稳定触发；手写 layout 同样可能触发。

### CR类型：bug

### 修订记录

#### 2026-12-11 初次提交CR

- 要求/建议：
  1. 任何由 LayoutParser 从 layout 创建的 `Popup` / `Dialog` / `ConfirmPopup`（无论声明在 `controls` 还是顶层 `dialogs`）在 LoadLayout 后必须由 `UIContext` 保活（`popupPool` 或专用 lifetime pool），直到显式 `DestroyControl` 或实例销毁。
  2. `Popup::close()` 只隐藏/摘树，不得成为最后一个持有者的释放点；若对象只在事件分发栈上被临时持有，必须延迟回收到分发结束。
  3. 重新 LoadLayout/关闭工程时清理旧池，避免泄漏、重复 id、旧弹窗残留。
  4. C ABI/Binding/导出 C/C++ 工程：close 后 `FindControl` 返回有效句柄，可再次 `SetBool("visible",1)` 打开；显式销毁后句柄失效但不崩溃。
  5. 设计器侧同步：导出根级 `dialog`/`popup`/`confirm-popup` 到顶层 `dialogs` 数组；`ImportLayout`/Open 支持 dialogs 数组回读。引擎侧保活仍应防御 controls 路径。
- 验收：
  - D1：`controls` 与 `dialogs` 两种声明下，Dialog/Popup/ConfirmPopup 打开→关闭→再打开；
  - D2：在 confirm/cancel/close 回调内 close，不挂死、不 UAF；
  - D3：close 后 FindControl + SetBool 有效；DestroyControl 后句柄失效；
  - D4：C ABI、C++ Binding、导出 C/C++ 工程各一条路径；
  - D5：重复 LoadLayout 不泄漏/不残留；auto=2/3、strict PASS。

#### 2026-12-11 设计器进展（导出/导入已实施）

- 设计器 `ExportLayout` / `exportProject`：根级 `dialog`/`popup`/`confirm-popup` 写入顶层 `dialogs` 数组；`buildFromLayoutJson` 支持 dialogs 回读。
- 自测：`auto=2` 662/0，新增“runtime export moves dialog to dialogs / runtime import restores dialog”断言；strict 布局校验通过。
- 设计器侧保持 open：待引擎保活修复（controls 路径）后，用导出 C++ 工程验证 close→reopen 不挂死。

#### 2026-12-11 设计器导出工程复验：通过

- 用户重新导出 `Dialog testing.csd` 的 C++ 工程，验证：点击确认/取消不再挂死；关闭弹窗后可再次打开；不再出现 `control handle ... NOT owned by instance`。
- 设计器侧 `dialogs` 导出/回读、`auto=2` 662/0、`auto=3` REPORT-OK、strict PASS 已完成。
- 引擎侧 controls 路径保活仍需按本 CR 修复；设计器侧可置 closed。

#### 2026-12-11 设计 v2 评审：有条件通过（需修订）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261211001_LayoutPopupLifetime_Design.md` v2；完整意见见 `Temp/CR20261211001_LayoutPopupLifetime_Design_评审意见.md`。
- 方向通过：Parser 收集所有布局弹窗 + `layoutPopupPool`/`layoutRootPool`，不复用/清空 C ABI `popupPool`；close 保活、DestroyControl 真释放、reload 清理旧布局。
- 必须修正：
  1. ContextMenu 范围自相矛盾（§1/§2/§4.1 纳入，§7 风险 3 又排除）；建议纳入并明确 MenuPanel/menuPool 边界；
  2. release/destroy 必须 popup 先 detach（含 unregisterBoundary）再清 root 池，先清 popup 池再清 root 池，避免父子悬垂；
  3. visible popup reload 需绕过回调但必须 unregisterBoundary，防 FocusManager 裸指针；
  4. DestroyControl 需覆盖子树/ContextMenu/菜单内部件，并补 L5b/L5c；
  5. 补 v1.1/v2 修订记录、L2b/L6b。
- 结论：修订后可进入实施，无需重新架构评审；引擎项保持 open。

#### 2026-12-11 设计 v3 复核：通过（附实施注意）

- 评审对象：`D:/GitSpace/UIControls/design/CR20261211001_LayoutPopupLifetime_Design.md` v3；完整意见见 `Temp/CR20261211001_LayoutPopupLifetime_Design_评审意见.md`。
- v2 五项阻断意见均已响应：ContextMenu 范围统一；popup→root→清池顺序；visible reload unregisterBoundary；DestroyControl root/ContextMenu；L2b/L5b/L5c/L6b/L6c 与版本记录。
- 实施硬性注意：
  1. DestroyControl 任意 target 子树都要递归移除后代 Popup/ContextMenu（补 L5d），不能只处理 root；
  2. ContextMenu detach 需隐藏内部 MenuPanel（建议非回调 detachForReload），不能只 setVisible(false)；
  3. reload 后当前焦点必须显式验证（L6c 断言焦点为空/安全控件，不只测不崩）。
- 实施约束/补充：layoutRootPool 避免与 layoutPopupPool 重复持有 Popup；补 MenuBar/menuPool reload 验证（L6d）。
- 结论：通过，可进入实施；上述 1~3 作为硬性项。引擎项保持 open。

#### 2026-12-11 实现检视：主路径通过；发现内嵌 context-menu 边界缺口

- 检视对象：引擎实施 + DLL `f069afda…`；完整意见见 `Temp/CR20261211001_Implementation_Review.md`。
- 通过：m_popupLifetime/layoutPopupPool/layoutRootPool、releaseLayout popup→root→清池顺序、detachForReload、ContextMenu 独立项、DestroyControl 池内子树递归、解析失败保留、visible reload 焦点清空、menuPool 手工 panel 保留；WinFrame 测试 reload 夹具符合新语义。
- 缺口：控件 `contextMenu` 属性创建的 ContextMenu 未被 m_popupLifetime/池收录；visible 菜单在 LoadLayout/DestroyControl root/child 时不会 detachForReload/unregisterBoundary，可能残留 FocusManager boundary，后续 ESC/Tab 有 UAF 风险。L2b 只覆盖独立 context-menu。
- 建议：detachLayoutRoot/DestroyControl 递归遍历目标子树内所有 Popup 后代并 detach/unregister（不改变 owner 语义）；补 L2c/L5e/L6e。
- 结论：设计器 auto=2 662/0、auto=3 REPORT-OK（新 DLL）；引擎侧保持 open，补丁后再最终关闭。

#### 2026-12-11 实现检视 v5：通过

- 补丁 DLL `6f58b0504c086153c443a760f088cc612c108f6b5ecdf7c9f7468c099759d288`；release/subModules 一致。
- 内嵌 context-menu 缺口已修：`detachEmbeddedContextMenus()` 覆盖 detachLayoutPopup/detachLayoutRoot/DestroyControl，owner 语义保留。
- L2c/L5e/L6e 补齐；引擎 78/78、全量 101 OK；设计器 auto=2 662/0、auto=3 REPORT-OK、strict PASS。
- 结论：实现检视通过；设计器侧已 closed，引擎侧按引擎清单 closed（本镜像引擎项不代改）。

#### 2026-12-11 视觉验证：通过

- 用户确认 CR20261211001 视觉验证通过；生命周期回归、C++ 导出工程 close→reopen、内嵌 context-menu 清理均已联调。
- CR20261211001 全链路收口；CR20261211002/003 仍待引擎评审 13/14 后启动。

### CR状态

#### 设计器：closed（导出 dialogs/导入/C++ 工程复验通过）
#### 引擎：closed（2026-12-11 检视边缘修复后重交付：内嵌 contextMenu 递归 detach/unregister；test_cr_layout_popup_lifetime 78/78，全量回归 101 OK，SFML/raylib 78/78，DLL `6f58b050…`）
