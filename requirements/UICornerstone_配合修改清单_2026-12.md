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

#### 2026-12-11 v1.4 M2 delta 复审：通过（附实施注意）

- 复审对象：设计 14 v1.4 §3~§6；CR20261203005 继续作为 M2 总契约，CR20261211002 只负责 Dialog/ConfirmPopup fixture。
- 上一轮 B1~B5/N1~N8 结论保持；v1.4 新增 C++ registry、`UIContext` pimpl、part schema、`include` 空语义、`persist:""`、lazy 与回放触发点，均已确认有落点。
- 实施注意见 `design/CR20261211002_DesignerDesign_Review_v1.1.md` R1~R4：`caption-label` include 兼容、主题显式值记录、part 字段表、CR005 以 v1.4 为实施基线。
- 结论：v1.4 M2 delta 通过；M2 实施基线为设计 14 v1.4，待 CR005 实施。

#### 2026-12-11 M2 实施：通过

- 引擎实现：`UIContext` pimpl `EmbeddedConfigStore`（不引入 json 公共头）、C++ descriptor registry、`ControlImpl::applyEmbeddedConfigs()` 薄入口、WinFrame `create()` 末尾回放、LayoutParser 注册 `title-label`/`close-button`。
- schema：WinFrame 新增 `title-label`/`close-button` object + `x-embedded-control`；`caption-label` 显式 allowlist 保留。
- validator：`x-embedded-control` 元校验 + part 字段递归；允许集合 = `include ∪ hostForwarded`，`exclude` 优先；负例 `bad_embedded_field.json` 拒绝。
- 测试：`test_cr_embedded_v2` 26/26（Debug/Release）；全量回归 **102 OK / 0 FAILED**；`validate_layout` ctest 19/19；caption/WinFrame M1 回归通过。
- 交付：Release DLL SHA256 `431aba7a1ca091371b7eeda27fa171eca9584d1838fb19eb19cfe2c65c23d907`；release/submodule 已同步；schema SHA256 `dc7df207268cb3d8693d4a48f37e5207edcd992b1dd283807d711f8952660dcf`；`validate_layout.exe` SHA256 `1ec10313f985d4cc84dbef1f61c187cf645bd26afbf38b3dc4fe62056e578a29`。
- 结论：M2 引擎实施通过；设计器侧待 DLL 联调（CR20261211002 之后启动）。引擎项置 closed。

#### 2026-12-11 实现检视修复：通过

- 检视对象：`D:/GitSpace/CornerstoneDesigner/Temp/CR20261203005_Implementation_Review.md`；A/B 两项实现缺口。
- A（validator 嵌套）：`LayoutValidator` 对 `font` 只允许 `name/size/style` 并校验类型（size integer、style string/array）；对 `shadow` 只允许 `enabled/offset/blur`，校验 enabled boolean、offset 仅 x/y 且 number、blur number；未知嵌套字段拒绝。新增 `bad_embedded_font_bogus` / `shadow_bogus` / `shadow_enabled` / `shadow_color` / `caption_font_bogus` 负例，`validate_layout` ctest 19/19。
- B（主题 bool）：`ThemeRuntime::recordExplicitBool` 新增；`applyShadow.enabled` 与所有 bool part 标量统一记录 bool，主题晚应用后 `title-label shadow.enabled` 保持嵌入值（`test_cr_embedded_v2` E5/E5b）。
- 其他：`warnOnce` 去重键加入 host 指针；`test_cr_embedded_v2` 增加 registry↔schema 一致性检查（E9）。
- 检视追加（object part）：`LayoutValidator` 按目标 schema 递归校验 object（`rect` required x/y/w/h integer、additionalProperties:false），applier 支持 `rect` → `setRect`；`font.style` 数组按位 OR；`shadow.offset` 非 object 拒绝、`shadow.blur` 校验 [0,64]；新增 `embedded_rect_*` 与 offset/blur 负例。
- 专项 **26/26**（Debug/Release）；validator ctest **19/19**；全量回归 **102 OK / 0 FAILED**。

### CR状态

#### 设计器：closed（M2 三次复核通过；DLL 431aba7a…；auto=2 702/0、auto=3 REPORT-OK、strict PASS）
#### 引擎：closed（2026-12-11 M2 实施并验证；`test_cr_embedded_v2` 26/26，全量回归 102 OK，validator ctest 19/19，DLL `431aba7a…`）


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

#### 2026-12-20 引擎设计 v1 输出（待评审）

- 设计文档：`design/CR20261206003_LayoutParser_CallbackSelfCycle_Design.md` v1（待设计器/用户评审）。
- 根因/审计：TreeView `onSelect` lambda 捕获 owning `tv`（`src/LayoutParser.cpp:3872`）；CheckBox 双向绑定 `onCheckChanged` 捕获 unused owning `weakCB`（`:4153`）；全量审计 LayoutParser 保存回调，其余事件/绑定仅捕获 `handler`/字符串/`dataContext`/`weakCtrl`，无其它 owning Control 捕获；栈上临时 lambda 不存储。
- 修复方案：TreeView 改用回调 sender `[handler](shared_ptr<TreeView> sender,...) { handler(sender); }`（`TreeView::selectNode` 已传 `getThis()`）；CheckBox 删除 `weakCB` 声明与捕获，保留 `[s, dataContext]` 绑定逻辑；不改变事件/ABI/JSON/schema。
- 测试计划：新增 `test/test_cr_layout_callback_cycle.cpp`（TreeView sender/弱引用析构、CheckBox 绑定有效/弱引用析构、重复迭代、既有 18/18 与全量回归）；Debug/Release 零新增警告。
- 结论：设计 v1 待评审；未修改源码/未交付。引擎项保持 open（设计待评审）。

#### 2026-12-20 设计器设计评审：通过（附非阻塞实施/测试注意）

- 评审文档：设计器 `Temp/CR20261206003_Design_Review.md`；结论：**通过（可进入引擎实施，附非阻塞注意）**。
- 复核确认：两处引用环属实（`LayoutParser.cpp:3872` TreeView onSelect 捕获 `[handler, tv]`、`:4153` CheckBox 绑定捕获未使用 `weakCB`）；§1.4 全量回调审计表与源码一致；最小修复不改变 JSON/schema/ABI/回调存储模型。
- 非阻塞注意已吸收到设计 v1.1：C3 需经点击/Space `handleEvent` 路径触发 `m_onCheckChanged`（不能只 `setCheckState()`）；C2/C4 释放全部外部 `shared_ptr`/测试局部变量，注意 `LayoutParser::clear()` 不清 `m_handlers`（可 `parser.reset()` / handler 不捕获控件）；保留既有事件/绑定回归（`test_cr_layout_event_sender` 18/18、`test_contextmenu` 等）。
- 设计文档更新：`design/CR20261206003_LayoutParser_CallbackSelfCycle_Design.md` v1.1（评审记录 §8、测试注意、修订记录）；未修改引擎源码/测试，未交付。
- 状态：设计评审通过，等待用户确认启动实施；引擎项保持 open（评审通过待实施）。

#### 2026-12-20 设计复审通过 + 引擎实施/验证/交付（CR20261206003 闭环）

- 设计复审（设计器 `Temp/CR20261206003_Design_Review.md` §6）：复核 v1.1 已完整吸收 C3 点击/Space `handleEvent` 路径、C2/C4 释放注意、`clear()`/`reset()`/handler 捕获、C1/C5/C6 回归范围；结论：**维持通过**；可启动实施。
- 引擎实施：`src/LayoutParser.cpp` TreeView `onSelect` 改为 `[handler](shared_ptr<TreeView> sender, const string&) { handler(sender); }`；CheckBox 双向绑定删除 `shared_ptr<CheckBox> weakCB` 声明与捕获，保留 `[s, dataContext]` 逻辑；全文件 stored callbacks 审计无其它 owning Control 捕获；不改 ABI/JSON/schema/PropertyNames。
- 测试：新增 `test/test_cr_layout_callback_cycle.cpp`（CMake 注册）Debug/Release **14/14**（C1 TreeView sender、C2/C4 weak_ptr 析构、C3 点击 MouseUp handleEvent 更新 DataContext + one-way watch、C5 20 次反复加载释放）；既有 `test_cr_layout_event_sender` 18/18 等回归通过；全量 Debug 回归 **113 OK / 0 FAILED**；validator ctest **67/67**；Release strict PASS。README 测试清单更新。
- 交付哈希（与 CR20261211005 同批）：DLL `80cffe78a1b35aac0e2a80b7e7bacf059c31f41f4eb498ca19557aac51cf7fa5`、validator `5b0cbe7a2c8c10b8f2ac2a1f7b1e376ed846d4d546429d0d73f1ac336895d812`、schema `0387cb5c594fde09e66f35c1811936c1dc9752948c0304be4c272915000cafb4`、part-types `822f875a…`（未变）、part-types schema `3123d6ef…`（未变）、PropertyNames `dfdf356cfaf1d48d0808e160970cf9455404432ae961e731494a12d117050469`；`release/` 与设计器 `subModules/UICornerstone/` 已同步一致，`check_release_headers.py --submodule-root` PASS（核心常量 787）。
- CR 状态：设计器项 **closed** / 引擎项 **closed**；双方 closed，CR20261206003 闭环；未提交/未推送。

### CR状态

#### 设计器：closed（无需设计器改动）
#### 引擎：closed（2026-12-20 实施并验证交付；`test_cr_layout_callback_cycle` 14/14 Debug/Release、全量回归 113 OK / 0 FAILED、validator ctest 67/67、Release strict PASS；DLL `80cffe78…`）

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

#### 设计器：closed（DLL ffb…；split_3/7/10 同一轨迹 5/5/5 次回调，GetMovedPosition 同步）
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

#### 设计器：closed（DLL ae7508…；thumb-shape 属性/导出/圆形像素/roundtrip 通过）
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

#### 设计器：closed（2026-12-10 复验通过：属性行/导出/保存重开/auto=2 658/0）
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

## CR20261211002 Dialog/ConfirmPopup 按钮 fixture（依赖 CR20261203005 M2）

### 现状

`design/14_通用内嵌控件能力扩展设计.md` v1.4 已按引擎 CR20261211002 评审修订。M2 总契约（`x-embedded-control` v2、运行时 descriptor registry、通用 applier、回放、validator）由 **CR20261203005** 承担；本 CR 只负责 **Dialog/ConfirmPopup 按钮 fixture 与设计器按钮行**，不重复定义 M2 总契约。

引擎现状：

- `ConfirmPopup` 只有 `m_btnConfirm`，没有 `cancel-button`；`Dialog` 才有 confirm/cancel；
- Button 不支持 `alignment`，schema 也没有该字段；
- `confirm-button.visible=false` 时按钮不创建，通用 applier 不能误诊断；
- `Dialog::recreateButtons()` 会替换按钮，不会重新走 `Dialog::create()`；
- 字体继承 `resolveFontInheritance` 可能覆盖 embedded 字体；
- 引擎不读取 schema 注解，需要 C++ 运行时 descriptor registry；
- `UIContext` 直接持有 json 会把依赖带进 `ControlBase.h`；
- `validate_layout` 目前不递归校验 part 对象；
- Dialog 现有 `confirm-button` 对象已有 `text/rect/visible`，不能与样式字段生成重复键。

### CR类型：requirement

### 修订记录

#### 2026-12-11 初次提交CR

- 目标：为 Dialog/ConfirmPopup 按钮提供声明式颜色/字体样式，设计器生成按钮样式行。
- 初版范围包含 ConfirmPopup `cancel-button`、Button `alignment`、`extended[persist]` 与 `confirm-button` 双来源等，已由引擎评审指出问题。

#### 2026-12-11 引擎评审：需修订后复审

- 评审对象：设计 14 v1.3 与 CR20261211002；完整意见见 `D:/GitSpace/UIControls/design/CR20261211002_DesignerDesign_Review.md`。
- 结论：方向认可，暂不通过；P0-1~P0-12 需修订后复审，未进入实施。
- 主要阻断：ConfirmPopup 无 cancel；Button 无 alignment；隐藏 confirm 的 lazy 语义；recreateButtons/主题/字体继承；运行时 descriptor 来源；UIContext json 头依赖；strict validator；D1~D8 未定义；CR005 范围重叠；confirm-button 模型合并；caption-label 接管风险；title-label include 过宽。

#### 2026-12-11 设计 v1.4 修订：待复审

- **CR 归属**：CR20261203005 保留为 M2 总契约；本 CR 只做 Dialog/ConfirmPopup fixture 与设计器按钮行，依赖 CR005。
- **白名单**：ConfirmPopup 仅 `confirm-button`；Dialog `confirm-button` + `cancel-button`；删除所有“ConfirmPopup cancel-button”表述。
- **字段**：首批仅 `colors`（background/border/text/text-shadow 四态）、`font`、`font-size`、`border-visible`；删除 `alignment`（Button 当前不支持，如需另立 CR）；`text`/`rect`/`visible` 沿用现有字段。
- **lazy**：`confirm-button.visible=false` 时配置保留，`setConfirmButtonVisible(true)`/`createConfirmButton()` 后回放；合法隐藏不诊断；最终仍无目标才诊断一次。
- **回放触发点**：宿主 create 末尾、`createConfirmButton()`/`createCancelButton()`、`recreateButtons()`、ColorPicker `removeAllControls()+recreateButtons()`、主题晚应用；`applyingEmbedded` per-host。
- **字体**：embedded font/font-size 标记显式或放到 `resolveFontInheritance` 之后；父链不得覆盖。
- **运行时 descriptor**：C++ 静态 registry；schema 注解只作设计器/validator 源；增加一致性检查。
- **UIContext**：pimpl/不透明 store，不把 json 带进公共头；out-of-line 析构。
- **validator**：新增 `part-label`/`part-button` 或按 schema 取 properties；元校验 + 递归字段 + include/exclude；若不实现则删除 strict 承诺。
- **D1~D8**：在设计 14 §4.4 定义，CR 直接引用；不再引用未定义的 Dialog D1~D8。
- **模型**：`confirm-button`/`cancel-button` 各为单一对象，合并 text/rect/visible/colors/font/font-size/border-visible；导出不生成重复键；ConfirmPopup 无 cancel 行。
- **caption-label**：M2 保留 V1 路径，不接管；79/79 回归。
- **title-label**：显式 include 允许列表，未列入字段不生效。

- 验收：
  - E1~E10（设计 14 §6）+ D1~D8（§4.4）；
  - D1 ConfirmPopup 只有 confirm；D2 Dialog 两按钮；D3 隐藏→显示；D4 recreateButtons/ColorPicker；D5 主题晚应用；D6 字体继承；D7 controls/dialogs；D8 保存重开/导出 C/C++；
  - strict 接受合法 part、拒绝非法注解/字段；auto=2/3 PASS；
  - caption 79/79、WinFrame M1 不回归。

#### 2026-12-11 引擎复审 v1.4：通过（附实施注意）

- 复审对象：设计 14 v1.4 与 CR20261211002 设计 v1.4；完整意见见 `design/CR20261211002_DesignerDesign_Review_v1.1.md`。
- 上一轮 P0-1~P0-12 已响应：ConfirmPopup/Dialog 白名单、移除 `alignment`、lazy 隐藏、回放触发点、字体继承、C++ registry、`UIContext` pimpl、part schema、D1~D8、CR005 归属、单对象模型、caption V1 保留、title-label allowlist。
- 实施前必闭：R1 `include` 空数组语义与既有 `caption-label` 描述符冲突（需更新 schema/设计 11，或保留 V1 语义）。
- 实施注意：R2 主题显式值记录；R3 part-button/part-label 字段表覆盖现有 `text`/`rect`/`visible`；R4 CR005 记录 v1.4 delta。
- 结论：设计复审通过（附实施注意）；CR 保持 open，实施待 CR005 M2 与 13 号门禁刷新。

#### 2026-12-12 引擎实现：通过

- registry：新增 ConfirmPopup `confirm-button`、Dialog `confirm-button`/`cancel-button` 的 C++ descriptor；schema 同步 `x-embedded-control`（include text/rect/visible/colors/font/font-size/border-visible，propertyMap text→caption）。
- 解析/回放：`LayoutParser` 在属性解析后、create 前绑定上下文并注册 part；`ConfirmPopup::create/open/createConfirmButton`、`Dialog::create/open/createCancelButton/recreateButtons` 均回放。
- rect 保持：`applyRectObject` 同步 `setConfirmButtonRect`/`setCancelButtonRect`，避免 open/layoutContent/recreateButtons 覆盖 part rect。
- Button `font.style`：对 Button 目标取 caption Label 并应用位 OR；D1g 覆盖 `["bold","italic"]`→3。
- rect 叶子 exclude：validator 对 `rect.x/y/w/h` 叶子 exclude 直接拒绝；applier 不半应用。
- 测试：`test_cr_embedded_dialog` **32/32**、`test_cr_embedded_v2` **30/30**、validator ctest **20/20**；全量回归 **103 OK / 0 FAILED**；`test_dialog_cabi` 恢复通过。
- 交付：DLL SHA256 `923b7ea926ea34804ed68b4c8ff27da15bf3cc850cc8fd60856d616806da873f`；schema `f9f7cf6f4596a7373d33604f1734554541f5b5e05a396f92442ecac7bc5dbd84`；`validate_layout.exe` `79a4f4659a43406080bc036de9e2e28f06afda0c8b18fb566def48dc6cbd7245`；release/submodule 已同步。
- 结论：引擎 fixture 完成；设计器侧可用新 DLL 联调 D1~D8。

#### 2026-12-12 设计器联调/视觉验证：通过

- 设计器接入新 schema/registry，按钮样式组保持单一对象；跳过通用内嵌标量组，避免 text/visible/font-size 重复行。
- `applyDialogButtonObject` 支持 Button `font.style` 位（caption-label bold/italic/underline/strikethrough）。
- 补强 D3 隐藏→显示、D6 父字体 vs embedded、D8 保存重开/JSON/C++ 导出；ConfirmPopup 无 cancel；导出布局 strict PASS。
- 设计器验证：auto=2 **709/0**（CR11002 新增 44 项）、auto=3 REPORT-OK、主布局/导出布局 strict PASS、Release 零警告；视觉预览 DlgOK/DlgCancel/PopOK 颜色/文字/位置确认。
- 引擎交付自测复核：dialog 32/32、v2 30/30、validator 20/20。
- 结论：CR11002 双方 closed；CR11003 可启动（等待指令）。

### CR状态

#### 设计器：closed（2026-12-12 按钮行/单一模型/导出/视觉验证通过）
#### 引擎：closed（2026-12-12 Dialog/ConfirmPopup fixture 实施；dialog 32/32、v2 30/30、validator 20/20、全量 103 OK、DLL `923b7ea9…`）

## CR20261211003 组件实例部件覆盖（ComponentPart v3 / M3）

### 现状

组件定义（`components[name]`）目前只有 `props` 顶层传值 + `template`；实例节点只能覆盖根级顶层 props。模板子控件 id 在引擎展开时变为 `instanceId__childId`，但实例没有“按稳定子部件覆盖属性”的模型：

- 设计器组件实例只显示 props 表单，不能编辑模板子控件的文本/颜色/字体等；
- 引擎 `instantiateComponent` 展开后没有实例级 part 应用入口；
- 直接 `FindControl(instanceId__childId)` 只能运行期改，无法保存/重开/导出；
- 组件定义变更/子控件重命名后，实例覆盖容易悬空或误写。

### CR类型：requirement

### 修订记录

#### 2026-12-11 初次提交CR

- 目标：在 ControlPart v2 基础上增加组件实例部件（ComponentPart v3），让实例覆盖模板显式暴露的子部件。
- 初版示例使用嵌套 `props` 对象、配置挂目标 `Control*`、part.id 未限制 `__`、validator 无落点，已由引擎评审指出问题。

#### 2026-12-11 引擎评审：需修订后复审

- 评审对象：设计 14 v1.3 §5.9 与 CR20261211003；完整意见见 `D:/GitSpace/UIControls/design/CR20261211003_DesignerDesign_Review.md`。
- 结论：方向认可，暂不通过；P0-1~P0-8 需修订，M3 待 M2 稳定后实施。
- 主要阻断：实例 props 语法；配置挂宿主 vs 目标；part.id 前缀/跨实例误写；组件定义/实例被 validator 跳过；parts 定义/orphan 规则；合并顺序/字体/主题；目标重建回放；验收编号不统一。

#### 2026-12-11 设计 v1.4 修订：待复审

- **实例 props 语法**：沿用现有实例节点**顶层同名字段**（如 `"title":"实例标题"`），不使用嵌套 `"props":{...}`；`parts` 是新增的实例级部件覆盖。
- **配置存储**：统一挂**实例根 + part 名称**，不挂目标 `Control*`；目标替换/实例根 recreate 后按 `part.id` 重新解析并回放。
- **part.id 安全边界**：单 token，拒绝空串、点号、`__`、路径分隔符；必须是模板内**直接子控件**；解析必须校验目标属于当前实例子树；外层 parts 不得穿透嵌套组件内部。
- **schema/validator**：新增 `$defs/component-def`、`$defs/component-part`、实例 `parts` 形态；validator 校验 part 名称/id 唯一、schema 已知、目标存在/类型匹配、include/exclude 冲突；普通控件出现 `parts` 报错；若本轮不实现则删除 strict 承诺。
- **orphan 策略**：定义删除/改名时实例旧值保留但每次加载警告一次（或设计器迁移），不静默写错误目标；part 名称稳定、组件内唯一。
- **优先级**：主题/默认 → 模板 → 实例顶层 props/`{{ }}` → 实例 `parts` → 运行期 API；parts 后写 inner wins；字体应用标记显式或放到 `resolveFontInheritance` 之后；主题晚应用不得覆盖 parts 显式值。
- **回放**：实例根 create/recreate、目标替换/移除再创建、目标同指针 recreate 均需定义；配置挂实例根，目标替换后重放。
- **验收编号**：统一使用设计 14 §7.5 的 C1~C8，删除 P1~P6 重复编号。
- **设计器**：组件编辑 parts 声明只允许直接子控件；实例属性组写 `extended["parts"]`；幽灵展开与引擎共用合并顺序；多选 gate；诊断带实例/组件/part 名。

- 验收：C1~C8（设计 14 §7.5）；保存重开/导出 C/C++；strict；多实例/嵌套/重命名；M2 回归。

#### 2026-12-11 引擎复审 v1.4：通过（附实施注意）

- 复审对象：设计 14 v1.4 §7 与 CR20261211003 设计 v1.4；完整意见见 `design/CR20261211003_DesignerDesign_Review_v1.1.md`。
- 上一轮 P0-1~P0-8 已响应：实例顶层 props、实例根配置、`part.id` 安全边界、component-def/part schema、orphan、合并顺序、目标替换回放、C1~C8。
- 实施注意：R1 同指针 recreate 语义需确定；R2 component-part 字段表/实例 parts strict；R3 orphan/主题显式值落点；13 号门禁刷新。
- 结论：设计复审通过（附实施注意）；M3 待 M2 稳定后实施。

#### 2026-12-12 引擎实现：通过

- 组件定义 `parts`：解析 `id/schema/include/exclude/propertyMap`；`id` 必须是模板直接子控件、单 token；schema 首批 label/button。
- 实例 `parts`：`instantiateComponent` 展开后按 `instanceId__part.id` 解析目标，校验直接父子树；`makeComponentPartConfig` 生成动态 config，挂实例根 + part 名称；parse 期显式应用，实例根 create/recreate 通过 `applyEmbeddedConfigs` 回放。
- 多实例/嵌套：id 前缀隔离；直接子控件校验阻断跨级；实例 props 仍为顶层字段。
- validator：新增 component-def/component-part/实例 parts 校验（direct child、token、schema、include/exclude、值递归）；普通控件出现 `parts` 仍按控件级未知键拒绝。
- 测试：`test_cr_component_parts` **12/12**；`test_cr_embedded_v2` 30/30、dialog 32/32、validator ctest **24/24**；全量回归 **104 OK / 0 FAILED**。
- 交付：DLL `a736f45786d5ebc3b6292418b40c3dc3de4c66557794a56a6e0f49b58969c1be`；schema `a756fb92518c72ca53209d621a7b8b663ba17b5036205f68baab1f28d30adc60`；`validate_layout.exe` `ef787e3ca67f730b9d19e1c7b56d7c3bf27aa021a148a3e077d7c099a88a23ce`；release/submodule 已同步。
- 检视补丁：validator 新增模板直接子控件 id→type 映射，`part.schema` 必须与目标类型一致且仅允许 label/button；`propertyMap` 必须 object/值为 string。新增 type mismatch、unsupported schema、propertyMap 三个负例；validator ctest 24/24。
- 结论：M3 引擎实现完成；设计器侧待实例 parts 声明/属性组/幽灵联调。

#### 2026-12-12 引擎修复：空 part / 字体覆盖预览崩溃

- 设计器阻断：auto=3 预览 `Temp/cr11003_empty_part_crash.json`（title 覆盖 `font.size` + `ok:{}`，strict PASS）触发 `UICornerstone_Render` AV；移除空 part 后偶发通过，实际与空对象无关。
- 根因：组件 parts 在外层 `parseControl` 的 `DeferRecreate` 作用域内应用；`Label::setFontSize` 先释放字体，`recreate()` 被延迟标志跳过，留下空字体 + 旧文本缓存，字体资源释放后首帧绘制读悬垂数据。
- 修复：`LayoutParser` 将 parts 挂起到 `parseLayout` 末尾，全部 `DeferRecreate` 退出后统一注册/应用，再执行 `resolveFontInheritance`；配置改为延迟应用时注册，避免宿主 create 在解析期提前回放；空 part `{}` 明确为 no-op，保留模板值。
- 回归：`test_cr_component_parts` **13/13**（新增 C6 空 part no-op；双实例 font-size 覆盖）；v2 30/30、dialog 32/32、validator ctest 24/24；Release 专项 13/13；全量回归 **104 OK / 0 FAILED**（`test_cr_destroy_id` 首轮脚本 90s 超时，单独复跑 11/11，非修复相关）；设计器复现布局 validator strict PASS。
- 交付：Release DLL `52e22cc8272f826587f242f7435e5b8c91f34a9095e0364ef52887858ad6d0db`；schema `a756fb92518c72ca53209d621a7b8b663ba17b5036205f68baab1f28d30adc60`、`validate_layout.exe` `ef787e3ca67f730b9d19e1c7b56d7c3bf27aa021a148a3e077d7c099a88a23ce`（未变）；`release/tools/PropertyNames.h` 补齐 M3 `kJsonParts`（685 键，`fef8b853…`）。release/submodule 已同步，用户手册补充空 part no-op 语义；Release validator 全量 `layouts/*.json --strict` PASS。
- 结论：空 part 阻断闭环；设计器可继续 Parts 声明/属性组/幽灵联调。

### CR状态

#### 设计器：closed（可视化 parts 选择器/orphan 迁移；auto=2 739/0、auto=3 视觉/REPORT-OK、strict/C5 PASS）
#### 引擎：closed（2026-12-12 M3 实施 + 空 part 修复；component parts 13/13、v2 30/30、dialog 32/32、validator 24/24、全量 104 OK、DLL `52e22cc8…`）

## CR20261211004 caption-label include allowlist 与空 include 语义

### 现状

设计 14 v1.4 规定 `include: []` = 不开放任何可选字段。但引擎 schema 中 Button/CheckBox 两处 `caption-label` 仍是 `include: []`；设计 11 和设计器 `CanvasPane::rebuildDynamicRows()` 仍按“空 include = 全部允许”处理，Button/CheckBox 的“内嵌文本”行依赖该旧语义。若直接按 v1.4 实施，现有 caption-label 行会消失。该问题是 CR20261211002 实施前必须闭环的 R1。

### CR类型：requirement

### 修订记录

#### 2026-12-11 初次提交CR

- 建议/要求：
  1. Button/CheckBox 两处 `caption-label` schema 注解改为显式 V1 allowlist：`alignment`、`line-height`、`line-spacing-ratio`、`shadow.blur`；保留 `exclude:["text-shadow-blur"]` 与 `propertyMap`；`persist` 使用字符串。
  2. `include` 空数组统一为“不开放任何可选字段”，不再保留“空 include=全部”的旧语义；同步设计 11、设计器 `CanvasPane` 的 `inc()` 与 `kUnsafe` 条件化。
  3. 保持 Button/CheckBox caption-label 现有行/持久化/79/79 回归；strict 接受显式 allowlist，拒绝未列入字段。
  4. 与 CR20261211002 的关系：R1 闭环是 CR11002 实施前置；CR11002 不重复定义 caption-label。
- 验收：
  - Button/CheckBox 内嵌文本组仍显示 alignment/line-height/line-spacing-ratio/shadow.blur；
  - `text-shadow-blur` 仍被 exclude，不出现双入口；
  - 未列入 allowlist 的 Label 字段不生效；
  - 保存/打开/撤销/导出往返；caption 79/79；strict PASS。

#### 2026-12-11 引擎评审：需修订（allowlist 与 V1 兼容性）

- 评审对象：设计 11 v1.2 与 CR20261211004；完整意见见 `design/CR20261211004_CaptionLabel_Allowlist_Review.md`。
- 方向通过：`include: []` 统一为“无字段”，`persist` 空串，caption-label V1 行保留。
- 阻塞：v1.2 allowlist 仅 `alignment`/`line-height`/`line-spacing-ratio`/`shadow.blur`；`caption`/`font`/`font-size`/`colors`/`shadow.enabled`/`shadow.offset` 仍在 `hostForwarded`。若 strict 只认 include，既有 V1 布局/测试（`layouts/cr_embedded_label.json`、`test_cr_button_empty_caption`、`test_cr_caption_blur`）会被拒绝。需定义 validator 允许集合 = `include ∪ hostForwarded`（exclude 优先），或把 V1 字段加入 include。
- 另：设计器 `CanvasPane.cpp` 的 `inc()`/`kUnsafe` 仍是旧语义，CR11004 代码待 schema 交付。
- 结论：暂不能交付引擎 schema；R1 仍为 CR11002 实施前置。

#### 2026-12-11 引擎交付：schema（P0-A 闭环）

- 设计 11 v1.2.1 已将 validator 允许集合改为 `include ∪ hostForwarded`，`exclude` 优先；`caption/font/font-size/colors/shadow.enabled/shadow.offset.*` 仍 strict 通过，未列入允许集合的 `clickable`/`offset` 等拒绝。
- 引擎更新 `docs/schema/declarative-ui.schema.json` 的 Button/CheckBox 两处 `caption-label`：`include=["alignment","line-height","line-spacing-ratio","shadow.blur"]`，`exclude=["text-shadow-blur"]`，`hostForwarded`/`persist` 保留。
- 验证：`validate_layout --schema-only` PASS；`layouts/cr_embedded_label.json`、`layouts/test_layout.json` 及全量 `layouts/*.json` `--strict` PASS；`test_cr_embedded_label` 53/53、`test_cr_caption_blur` 24/24、`test_cr_button_empty_caption` 86/86、`test_colorfixes` fail=0。
- 交付：`release/docs/schema`、`release/tools/schema` 与 `subModules/UICornerstone/docs/schema`、`tools/schema` 已同步，SHA256 `2c12576f90437cae17979205b63e4e3d7d271989ba267891e8a630ca49c550df`（CR11004 交付时；M2/CR11002 加入 title-label/close-button、Dialog/ConfirmPopup 后当前 schema 为 `f9f7cf6f…`）。
- P0-B 仍待设计器 `CanvasPane::inc()`（空 include=不开放）与 `kUnsafe`（按 descriptor include 条件化）同步；CR11004 保持 open，作为 CR11002 前置跟踪。

#### 2026-12-11 P0-B 复核：通过

- 设计器 `src/CanvasPane.cpp:8315-8323`：`inc()` 对缺失/空 include 返回 false，不再“全部允许”。
- `kUnsafe` 仅保留行为/非样式键（`type/clickable/debug-draw/expand/offset/size/style/font-file/font-resource`）；`caption/font/font-size/colors/text-shadow-blur` 改由 `include ∪ hostForwarded` / `exclude` 判定。
- 设计 11 升级 v1.2.2；设计器验证 auto=2 662/0、auto=3 REPORT-OK、strict PASS。
- 剩余：validator 递归 allowlist 拒绝语义随 CR20261203005 M2；CR11004 继续保持 open，作为 CR11002 前置。

### CR状态

#### 设计器：closed（P0-A/P0-B 已完成，引擎复核通过）
#### 引擎：closed（2026-12-11 schema + validator 递归 allowlist 随 CR005 M2 交付；允许集合 = include ∪ hostForwarded，exclude 优先；DLL `431aba7a…`）

## CR20261211005 标准加载 context-menu-id 目标绑定（13 G4）

### 现状

设计 13 v2.8 的 G4：ContextMenu 目标绑定只在 `.csd metadata.contextMenuTargets`，标准加载后目标控件没有右键菜单；`context-menu-id` 不存在。该缺口与 CR20261211002/003 的 ControlPart/ComponentPart 没有直接技术依赖，但在 13 号门禁中仍是唯一未关闭的 P0。

### CR类型：requirement

### 修订记录

#### 2026-12-11 初次提交CR

- 建议/要求：
  1. 目标控件 JSON 支持 `context-menu-id`，在全部控件创建后延迟绑定；目标/菜单创建顺序无关。
  2. id 缺失/重复 warning，不影响宿主加载；同一菜单允许多目标引用。
  3. 菜单销毁/目标销毁解绑，不悬挂；与内嵌 `contextMenu` 对象共存时显式 id 优先或报错，需定一种并测试。
  4. 设计器导出优先使用 `context-menu-id`；旧 `.csd metadata` 做兼容迁移。
  5. 不纳入 CR20261211002/003 实施范围；作为 13 v2.9 门禁的独立 CR。
- 验收：
  - 标准加载后右键目标弹出菜单；目标/菜单前后顺序均生效；
  - 缺失/重复/销毁/多目标/共存/自引用边界；
  - strict/导出/设计器预览；全量回归。

#### 2026-12-11 引擎评审：登记通过（独立项，待设计）

- 评审对象：CR20261211005（13 G4）；完整意见见 `design/13_标准加载器兼容性缺口_评审意见.md`。
- 与 CR11002/003 无直接技术依赖，不阻塞；需先出 `context-menu-id` 延迟绑定设计（解析时序/缺失重复/多目标/销毁/内嵌优先级/循环）。
- 结论：独立 CR 跟踪，进入设计阶段。

#### 2026-12-20 引擎设计 v1 输出（待评审）

- 设计文档：`design/CR20261211005_ContextMenuId_Binding_Design.md` v1（待设计器/用户评审）。
- 方案：新增 JSON 键 `context-menu-id`（`PropertyNames::kJsonContextMenuId` + schema `$defs/common`，无运行时属性/C ABI/Binding 新增）；`parseControl` 解析非空 string 进入 `m_pendingContextMenuBindings`（weak target），`parseContextMenu` 注册菜单 id/重复标记，全部 controls+dialogs+组件展开完成后 `applyPendingContextMenuBindings()` 统一延迟绑定，目标/菜单顺序无关。
- 语义/边界：合法 `context-menu-id` 与内嵌 `context-menu` 共存时显式 ID 优先（跳过内嵌并 warning，不回退）；重复菜单 id warning+歧义跳过；缺失/引用非 ContextMenu/自引用 warning 不影响加载；ContextMenu 自身 `context-menu-id` 忽略防环；同一菜单多目标共享；组件模板局部 `context-menu-id` 按同实例前缀改写、外部全局 id 保持字面量。
- 生命周期：ID 绑定使用 `ControlImpl` 弱引用（菜单由 `layoutPopupPool`/`m_popupLifetime` 持有），`ContextMenu::detachForReload` 置失效标志兜底；目标/菜单销毁/reload 自动解绑不悬挂；`UIContext::detachEmbeddedContextMenus` 仅处理强持有内嵌菜单；`SetPtr("context-menu")`/内嵌旧语义保持。
- 测试/文档计划：新增 `test_cr_context_menu_id` 覆盖顺序/多目标/缺失重复/共存/非法/销毁/reload/组件/覆盖；新增 validator 正例与 `bad_context_menu_id_type.json` 负例；更新 `contextmenu.html`/`declarative-syntax.html`/`properties.html`/`components.html`/README/API_Mapping_Table；无视觉变化/无新截图。
- 结论：设计 v1 待评审；未修改源码/未交付。引擎项保持 open（设计待评审；不阻塞 CR11002/003）。

#### 2026-12-20 设计器设计评审：有条件通过（需修订设计 v2 后复审）

- 评审文档：设计器 `Temp/CR20261211005_Design_Review.md`；结论：**有条件通过，需修订设计 v2 闭环 P0-1/P0-2 与 P1 后再实施**。
- 认可：pending+registry 延迟绑定、目标侧 `weak_ptr<ContextMenu>` + layoutPopupPool 持有、`detachForReload` 失效标志、显式 ID 优先/重复 id 歧义跳过、`getOwnedContextMenu()` 防误摘、JSON-only 键、validator 仅类型/键集、组件前缀总体方向。
- P0：P0-1 显式 ID 排队/失败/覆盖时清除旧强/弱绑定（组件模板根内嵌菜单、模板内层局部绑定）并移除同一目标旧 pending；`setPtrProperty` 统一走 `setContextMenu`/`clearContextMenuBinding`（`SetPtr(nullptr)` 清弱、`SetPtr(m2)` 清弱且销毁 m2 不复活）；P0-2 组件局部 ID 仅收集 `type:"context-menu"` 控制节点 id，不误收 TreeView/ListView/Menu item 等数据 id；补对应回归测试。
- P1：bench 根无控件 JSON 承载（保留 metadata+SetPtr 兼容/导出契约）、schema 自动属性行需设计器跳过/专用 UI、多目标/迁移/旧 DLL 兜底方案；跨组件模板局部菜单不支持/实例节点仅顶层全局 ID 文档化与用例；T3/T4/T8 日志捕获、T11 保活断言、T12 强弱清空回归、告警上下文与弱引用拷贝语义。
- 设计文档修订：`design/CR20261211005_ContextMenuId_Binding_Design.md` v2（§4.3/§4.4 P0-1 清除规则与 `SetPtr` 统一入口；§4.6 P0-2 局部 ContextMenu id 收集域与实例节点/跨模板边界；§4.8 设计器兼容契约；§5 T3/T4/T8/T11/T12/T13/T14/T15 与日志捕获；§7 评审闭环；§8 评审记录）；待设计器复审。
- 状态：设计 v2 待复审；未修改引擎源码/测试，未交付。引擎项保持 open（设计 v2 待复审；不阻塞 CR11002/003）。

#### 2026-12-20 设计 v2 复审通过 + 引擎实施/验证/交付（引擎项 closed）

- 设计复审（设计器 `Temp/CR20261211005_Design_Review.md` §6）：复核 P0-1（排队清强/弱+移除旧 pending、失败/歧义/自引用不回退、`setPtrProperty` 统一入口、拷贝语义）、P0-2（`collectLocalContextMenuIds` 仅 `type:"context-menu"` 控制节点、实例节点不前缀）、P1-1/P1-2/P1-3 均已闭环；结论：**设计 v2 复审通过，可进入引擎实施**；非阻塞实施注意 5 项已吸收。
- 引擎实施：`PropertyNames.h` 新增 `kJsonContextMenuId`（常量 787）；schema `$defs/common` 新增 `context-menu-id` string；`LayoutParser` 新增 pending/registry/duplicate/warn 状态与 `applyPendingContextMenuBindings` 延迟绑定（全部 controls/dialogs/组件展开 + parts 后）；`parseControl` 显式 ID 排队即 `clearContextMenuBinding()`+移除同目标旧 pending，共存 precedence warning，ContextMenu 自身抑制内嵌创建，非法/空串 warning 不进入显式模式且不阻塞加载；内嵌 `context-menu` 创建分支清同目标 pending（非阻塞注意1）；`parseContextMenu` 注册 id/重复标记 warning；`prefixIds` 只按本模板 `type:"context-menu"` 控制节点 id 改写非组件实例节点引用（P0-2），组件实例节点保持字面量；`ControlImpl` 新增 `m_contextMenuRef` weak/`setContextMenuRef`/`clearContextMenuBinding`/`getContextMenu`/`getOwnedContextMenu`，`setPtrProperty("context-menu")` 统一走 setContextMenu/clear（`nullptr` 清强+弱、设强清弱、非菜单指针返回0不改绑定），赋值清 weak；`ContextMenu` `detachForReload` 置 `m_bindingValid=false`；`UIContext::detachEmbeddedContextMenus` 改用 `getOwnedContextMenu`。
- 测试/夹具：新增 `test/test_cr_context_menu_id.cpp`（T1~T16）Debug/Release **107/107**；`test_cr_layout_callback_cycle` Debug/Release 14/14；`layouts/cr_context_menu_id.json` 正例 + `tools/tests/bad_context_menu_id_type.json` 负例；validator ctest **67/67**；正例 strict PASS / 负例 strict FAIL（期望）；全量 Debug 回归 **113 OK / 0 FAILED**；Release strict PASS。
- 非阻塞注意落实：T16 外层内嵌清模板 pending；T9 ContextMenu 自引用同时带内嵌对象跳过内嵌创建；T13(b) 使用 `getOwnedContextMenu()==nullptr` + 右键菜单项断言（不依赖模板内嵌句柄 weak）；T8 日志断言区分无关日志、精确断言无 `context-menu-id` 告警。
- 文档：`docs/controls/contextmenu.html`（4.7.4.2）、`docs/appendix/declarative-syntax.html`、`docs/appendix/properties.html`、`docs/advanced/components.html`、`README.md`、`design/API_Mapping_Table.md` 已更新；无视觉变化/无截图变更；release/submodule docs 同步一致。
- 交付哈希（与 CR20261206003 同批）：DLL `80cffe78a1b35aac0e2a80b7e7bacf059c31f41f4eb498ca19557aac51cf7fa5`、validator `5b0cbe7a2c8c10b8f2ac2a1f7b1e376ed846d4d546429d0d73f1ac336895d812`、schema `0387cb5c594fde09e66f35c1811936c1dc9752948c0304be4c272915000cafb4`、part-types `822f875a…`（未变）、part-types schema `3123d6ef…`（未变）、PropertyNames `dfdf356cfaf1d48d0808e160970cf9455404432ae961e731494a12d117050469`；`release/` 与 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已同步一致，`check_release_headers.py --submodule-root` PASS。
- CR 状态：设计器项 **open**（待引擎 DLL/schema 交付后实施导出迁移、属性行过滤、预览/代码导出联调与验收）；引擎项 **closed**（2026-12-20 实施并验证交付）；未提交/未推送。

#### 2026-12-20 设计器实现/联调复验通过 + 用户视觉验收通过（CR20261211005 双方 closed 闭环）

- 设计器实现：基于引擎交付（DLL `80cffe78…`/validator `5b0cbe7a…`/schema `0387cb5c…`/PropertyNames `dfdf356c…`）完成普通目标 `context-menu-id` 模型字段写入与 JSON 导出/导入、`applyModelToEngine` 跳过 JSON-only 键、属性面板 `kSkip` 过滤通用行；旧 `.csd metadata.contextMenuTargets` 载入迁移/普通目标字段写回；画布 bench 根目标保留 metadata + `SetPtr` 兼容，预览 `ApplyContextMenuTargets`/画布绑定合并；多目标导入/导出、改目标清旧字段、改名/删除清理、撤销/重做快照覆盖；C/C++ 生成代码保留 `SetPtr` 兜底；同步 `docs/12-controls-menu.html`、`docs/13-components.html`、`control-testing.md` §1.10、`design/05_实施编码文档.md` 与设计器历史（条目 655~658）。
- 设计器验证：Debug/Release 零警告重建，DLL/validator/schema/PropertyNames 与引擎交付一致；Debug `auto=2` **925/0**（新增 40 项 `cr11005` 断言）；Debug/Release `auto=3` 均 `preview context-menu-id bind OK` + `REPORT-OK`；`layouts/main_layout.json`、`selftest_cr11005_context_menu_export.json`、`selftest_cr11005_multi_export.json`、`selftest_cr11005_multi.json` 与迁移/画布根/普通目标 `.csd` 抽取 layout 经交付 validator `--strict` 全部 PASS。
- 视觉验收：2026-12-20 用户完成标准加载/旧工程迁移/画布根/属性行场景人工视觉验收，确认没有问题；设计器项维持 **closed**（评审记录 `Temp/CR20261211005_Design_Review.md` §7/§7.4；设计器清单状态已同步）。
- CR 状态：设计器项 **closed**／引擎项 **closed**；双方 closed，CR20261211005 闭环，满足归档门禁。未修改引擎源码/未重新交付；未提交/未推送。

### CR状态

#### 设计器：closed（2026-12-20 用户视觉验收通过；设计器实现/导出迁移/属性行过滤/预览/代码导出联调复验通过：auto=2 925/0、auto=3 `preview context-menu-id bind OK` + REPORT-OK、strict 主布局/fixtures PASS、Debug/Release 零警告）
#### 引擎：closed（2026-12-20 实施并验证交付；test_cr_context_menu_id 107/107、test_cr_layout_callback_cycle 14/14、全量回归 113 OK/0 FAILED、validator ctest 67/67、Release strict PASS；DLL `80cffe78…`/schema `0387cb5c…`；不阻塞 CR11002/003）

## CR20261212001 CheckBox 预览 caption 不可见（解析期 DeferRecreate）

### 现状

`Temp/Dialog testing.csd` / 任意含 CheckBox 的布局在预览中只看到复选框方框/边框，caption 文本不显示：

- 布局：`Temp/cr_checkbox_caption.json`（caption=`复选框`，text=`#333333FF`），validator strict PASS。
- 引擎预览：`CheckBox` 的 caption-label 句柄 `GetPtr("caption-label")` 返回有效，但 `visible=0`；host caption/text 读回正常。
- 设计器 auto=3 断言 `preview checkbox caption` FAIL；截图仅见方框边框。

根因（只读分析）：

- `LayoutParser::parseCheckBox` 先 `make_shared<CheckBox>` + `adoptContext`，此时 CheckBox 构造期 `createCaption()` 在 DeferRecreate/无 context 下提前创建 caption Label；
- 随后 `setCaption` 触发 `Label::recreate()`，解析期 DeferRecreate 直接 return，caption Label 保持未创建/不可见与空文本缓存；
- 解析结束没有再补一次 caption 重建，最终只绘制 CheckBox 方框（边框），caption 不绘制。

### CR类型：bug

### 修订记录

#### 2026-12-12 初次提交CR

- 建议/要求：
  1. `parseCheckBox` 在 `adoptContext`/create 前完成 caption 设置，或在解析结束/DeferRecreate 退出后显式重建 caption Label；
  2. 确保 caption Label `visible=true` 且文本缓存按最终 caption 重建；
  3. 补正例：`check-box` caption 在预览中可见，`GetPtr("caption-label")` visible=1；
  4. 补负例/回归：不改变无 caption CheckBox 的方框-only 行为。
- 验收：
  - `Temp/cr_checkbox_caption.json` 预览显示“复选框”文本与方框；
  - caption 颜色/字号/checked 状态正常；
  - 现有 CheckBox 测试与 M2/M3 回归不降级。
- 设计器侧：auto=3 已加入 `preview checkbox caption` 检查（当前 FAIL）；引擎修复后应变 OK。

#### 2026-12-12 设计器侧复核：外框根因在导出；caption 临时兜底

- 外框：设计器放置 CheckBox 时写入了通用 `colors.border`，引擎“设色即显示”（P0-43）把 `border-visible:false` 覆盖为 true；已改为 CheckBox 不写通用 border 色组，预览/导出始终剥离设计器默认 border，勾选盒边框仍由 `box-border-color` 控制。
- caption：确认引擎 `LayoutParser::parseCheckBox` 解析期 `DeferRecreate` 导致内部 Label 停在 `visible=0`；设计器预览在 `LoadLayout` 后重设一次 caption 触发补建（引擎修复后删除此兜底）。
- auto=3 断言改为 `preview checkbox caption/border OK`（caption 可见 + 深色文本 + 本体无外框）；当前 Debug auto=2 745/0、auto=3 REPORT-OK。
- 引擎侧仍请按初次 CR 修复解析期 caption 重建；修复后设计器移除兜底复验。

#### 2026-12-12 引擎分析：设计待评审

- 根因确认：`parseControl` 的 `DeferRecreate` 覆盖整个 `parseCheckBox`；CheckBox 构造函数创建内部 caption Label 后，`adoptContext` 触发的 `Label::recreate()` 被延迟标志跳过；随后 `setCaption`/`setFontSize` 的重建仍被跳过，末尾 `CheckBox::create()` 因 `m_isCreated=true` 直接返回，caption 最终 `m_isCreated=false`/`visible=false`、文本缓存为空。
- 方案：新增 `LayoutParser` 待处理 CheckBox 队列，在全部 `parseControl` 的 DeferRecreate 退出后调用 `CheckBox::rebuildCaptionAfterParse()`；只重建同一 caption Label（不替换指针），随后重算 box/占位。**（v1.1 已调整为 `resolveFontInheritance` 之后重放内嵌字体再重建，见下条评审记录。）**
- 设计文档：`design/CR20261212001_CheckBox_Caption_DeferRecreate_Design.md`（v1.1 待复审）。
- 本阶段未修改引擎源码，未提交/推送。

#### 2026-12-13 设计器评审：方案 A 有条件通过；补字体继承阻断

- 评审确认根因与方案边界：解析全部退出后只重建内部 caption、不替换指针、不调用 `CheckBox::recreate()` 正确。
- 阻断项：`caption-label` 内嵌字体可能被 `resolveFontInheritance()` 覆盖。设计器只读复现：CheckBox 顶层 `font-size:20` + 内层 `font.size:18`，当 CheckBox 位于最后 root 时实际变为 20。原因是 caption Label 无显式字体上下文，且 `CheckBox::setFont()/setCaptionSize()` 不更新 context。
- 引擎修订 v1.1：队列记录 caption-label 显式 `font.name/size`，在 `resolveFontInheritance()` **之后**重放覆盖值，再重建 caption；这样同时覆盖顶层同节点与父链继承，保留 per-field inner wins。
- 新增 C9b/C9c：单根 Panel 下 font.size/font.name 冲突，以及父 Panel 继承冲突；C7 改为与正常创建基线对齐；队列 finalize 时 `swap` 到局部变量释放。
- 设计文档 v1.1 已提交待复审；设计器项保持 open，引擎项 open，未实施。

#### 2026-12-13 设计器 v1.1 复审：通过；明确多 root 限制

- 复审结论：A2 可闭环内嵌字体继承问题，无新增阻断项；顶层/父链/非最后 root 的内嵌覆盖、per-field、队列释放、C7 基线、C9b/C9c 均认可。
- 范围澄清：`parseLayout()` 仍只对最后一个 top-level root 调用 `resolveFontInheritance()`，A2 只保证所有 root 的 caption 可见与内嵌字体覆盖一致，不修复非最后 root 的父链继承 parity。
- 设计 v1.2 修订：C12 拆为 C12a（全部 root 的 caption 可见 + 内层 font.name/size 覆盖一致）与 C12b（非最后 root 的父链继承 known limitation，另立 CR 或明确不纳入）；边界表改为“内嵌字体覆盖与 caption 重建不受 root 顺序影响”；新增 C13（额外 recreate 后 TextLeft/默认对齐显式化回归）。
- 设计文档 v1.2 评审通过，进入待实施。

#### 2026-12-13 v1.2 复审补充：C13 基线澄清

- 设计器确认 v1.2 通过；仅提醒 C13 不硬编码 TextLeft 的 `AM_MID_RIGHT`，应以正常创建的同 layout CheckBox 为基线比较最终 rebuild 前后一致性。
- 若正常创建路径下 TextLeft 默认对齐已与概念值不一致，属既有 `syncCaptionAlignmentFromLabel()`/`adjustSpaceAssignment()` 问题，另立 CR，不纳入本 CR。
- 设计 v1.3 已更新：C13 改为正常创建基线；新增非目标/风险/实施前确认项；其余 A2、字体继承、队列释放、C7 基线不变。
- 设计文档 v1.3 评审通过，进入待实施。

#### 2026-12-13 引擎实施：完成并回归通过

- 实现：`LayoutParser::PendingCheckBoxCaption` 队列记录 caption-label 显式 font.name/size 与 JSON visible；`parseLayout` 顺序 component parts → `resolveFontInheritance` → CheckBox 字体重放/`rebuildCaptionAfterParse()`；`Label::rebuildAfterDeferredParse()` 提供延迟作用域外的内部重建入口。只重建同一 caption 指针，不调用宿主 `CheckBox::recreate`，`visible:false` 保持。
- 测试：新增 `layouts/cr_checkbox_caption.json` 与 `test_cr_checkbox_caption`，Debug/Release **32/32**；覆盖顶层/父链 font.size、font.name、多 root、root recreate、visible:false、TextLeft/TextRight 对齐基线、显式 alignment。`test_cr_embedded_label` 53/53；全量回归 **105 OK / 0 FAILED**；validator ctest 24/24；release validator 全量 layouts strict PASS。
- 交付：Release DLL `11d256f6a13a88d429349b8e7ebe48d482330e6fc4a2c49a2a5bcff571ff1c6b`；schema `a756fb92…`、tool `ef787e3c…`、PropertyNames `fef8b853…` 未变；release/submodule 已同步；用户手册补充 JSON caption/内嵌字体说明。
- **交付头补丁**：应设计器 SDK 头完整性观察，`release/binding/include/PropertyNames.h` 与 `subModules/.../binding/include/PropertyNames.h` 已从旧 `efd6b3ca…` 同步为 `fef8b853…`（含 `kJsonParts`）；同时补 `release/include/PropertyNames.h` / submodule `include/PropertyNames.h`，使 binding `CopyPropertyNames` 能找到核心源。DLL 哈希不变。
- 设计器复验：已删除 `src/App.cpp` 的 `repairCheckBoxCaptionLabels()` 兜底；Debug auto=2 **753/0**、auto=3 `preview checkbox caption/border OK + REPORT-OK`、`layouts/main_layout.json`/`Temp/cr_checkbox_caption.json` strict PASS、Debug/Release 零警告；设计器项 closed。
- C12b（非最后 root 父链继承）保持 known limitation，另立 CR。
- 设计文档 v1.4 closed；引擎项 closed，待设计器移除兜底复验。

### CR状态

#### 设计器：closed（2026-12-13 已移除兜底；auto=2 753/0、auto=3 caption/border OK + REPORT-OK、strict PASS、Debug/Release 零警告）
#### 引擎：closed（2026-12-13 实施；CheckBox caption 32/32、embedded label 53/53、全量 105 OK、DLL `11d256f6…`；binding 发布头已同步 `fef8b853…`）

## CR20261213001 嵌套组件部件覆盖（ComponentPart v4）

### 现状

M3 的 `component-part` 只支持直接子控件 `label`/`button`。组件 B 含两个组件 A 实例时，B 实例无法覆盖 A 内部的 `btn1`/`btn2`；当前 `applyComponentParts` 对 schema 非 label/button 直接拒绝，且禁止跨层。需要递归组件 parts 覆盖，但每层仍只允许直接子控件。

### CR类型：requirement

### 修订记录

#### 2026-12-13 初次提交CR

- 设计文档：`D:\GitSpace\CornerstoneDesigner\design\17_嵌套组件部件覆盖设计.md` v1.0（待评审）。
- 目标：A 公开 btn1/btn2；B 公开两个 A 实例；B 实例通过 `parts.inst_A_1.parts.btn1` 递归覆盖，两个 B 实例互不影响；设计器提供嵌套分组树。
- 验收：N1~N10（设计器）；引擎专项 C1~C12 扩展。

#### 2026-12-13 引擎评审：需修订后复审

- 评审对象：设计 17 v1.0；完整意见见 `design/CR20261213001_DesignerDesign_Review.md`。
- 结论：方向通过；存在 5 项 P0 实施阻断，暂不可直接实施。
- P0-1：解析前注入子实例 JSON 只覆盖首次加载，未定义外层实例根/内层目标替换的稳定存储与回放；N8 目标替换无法保证。
- P0-2：组件目标 part 未独立建模，当前会误走 `makeComponentPartConfig`/`applyEmbeddedConfigTo`；需明确组件目标只做结构注入、跳过 leaf config，并定义描述符/值字段。
- P0-3：合并顺序（replacePlaceholders/prefixIds/模板默认 parts）与深合并数组/标量/null 规则未定义。
- P0-4：validator/schema 递归规则、组件名 schema、模板默认 parts、深度/循环/orphan 级别未定义；当前 validator 仍硬编码 label/button。
- P0-5：B 模板 A 实例默认嵌套 parts 的优先级未纳入验收，需支持或明确排除。
- P1：component 目标 include/exclude/propertyMap 语义、占位符、诊断去重、引擎测试矩阵、用户文档/导出计划、深度常量。

#### 2026-12-13 v1.1 复审：通过（附实施注意）

- 设计 v1.1 已逐项闭环 P0-1~P0-5：运行期重放移 CR20261213002；组件目标仅 `{id,schema}` + `{parts}`；固定注入/深合并顺序；validator 递归表/深度 8/模板默认 parts；N5b/C4/C5。
- 复审结论：**通过（附实施注意）**，可进入实施准备。
- R1：orphan/改名/目标缺失的 Error/Warning 级别需统一；建议结构 orphan=Error、运行期 target missing=Warning，N6 拆分。
- R2：C15“主题晚应用如支持”需变为确定承诺或明确删除。
- R3：组件目标 part 跳过 leaf `EmbeddedConfig` 需有防二次应用断言。
- R4：B 模板默认 parts 的 validator 递归入口需明确。
- R5：`warnOnce` key 需带外层实例 id + 完整路径。
- R6：CR20261213002 边界保持独立，v4 不承诺运行期 target 替换重放。
- 复审文档：`design/CR20261213001_DesignerDesign_Review_v1.1.md`。

#### 2026-12-13 v1.2 实施准备复核：通过

- design/17 v1.2 已落实 R1~R6：结构 orphan=Error/运行期 target missing=Warning、C15 固定主题承诺、C2b 防二次应用、模板默认 parts validator 入口、warnOnce 完整路径；N8 保持 CR20261213002。
- 复核文档：`design/CR20261213001_DesignerDesign_Review_v1.2.md`；结论：通过，进入实施准备。
- 设计器可并行组件 parts 选择器/嵌套分组树；引擎按 v1.2 实施。

#### 2026-12-13 引擎实施：完成并回归通过

- 结构注入：`LayoutParser::injectNestedComponentPartOverrides()` 在 `replacePlaceholders` 后、`prefixIds` 前，把组件目标 part 的 `{parts}` 深合并到直接子组件实例 JSON；对象递归、数组/标量替换、null 拒绝；不写回模板。
- 防护：组件目标 part 仅 `{id,schema}` + `{parts}`；`applyComponentParts()` 遇到已知组件 schema 直接跳过，不调用 `makeComponentPartConfig`、不注册 B 根 EmbeddedConfigStore；leaf part 仍走 M3。
- validator：组件目标 schema/直接子类型/禁止 include/exclude/propertyMap；嵌套 parts 递归、模板默认 parts 入口、深度 8、parts 循环、结构 orphan Error、普通控件 parts Error；JSON Schema components 描述同步。
- 测试：新增 `layouts/cr_nested_component_parts.json`、`test_cr_nested_component_parts` **19/19**（A/B/C、模板默认深合并、`{{prop}}`、多实例、主题 C15、C→B→A）；validator ctest **32/32**（新增 6+2 负例）；M3 13/13、v2 30/30、dialog 32/32、embedded label 53/53、checkbox caption 32/32、全量 **106 OK / 0 FAILED**。
- 交付：Release DLL `e8253f07a6f0fe5d749748d0a2369f934f903d310114d23ab90332a5967ab89f`；schema `c7ec9432217360bc12aa691b67c50a6c1d92892bd6837cf60bcb9a708988877b`；`validate_layout.exe` `4e5a191c3c10c3c98dda3c1833051b45198e34ed9c69d8299a3f35353c86b578`；PropertyNames `fef8b853…`；release/submodule 已同步；用户手册/README 已更新。
- C12b/运行期重放仍由 CR20261213002 独立跟踪，v4 不承诺。

#### 2026-12-13 设计器实施/检视：closed

- 设计器已实现组件 parts 选择器、嵌套分组树、幽灵递归、`writeNestedComponentPart()`、结构 orphan/多选 gate/C→B→A 测试；补齐模板默认 parts 的 `{{prop}}` 属性行默认值显示（`substitutePartProps()`），实例 nested parts 仍按字面量。
- 设计器检视未发现引擎阻断；验证：Debug auto=2 **774/0**、auto=3 `preview checkbox caption/border OK` + `preview component parts OK` + REPORT-OK、`layouts/main_layout.json` strict PASS、Debug/Release 零警告、DLL 哈希 `e8253f07…`。
- 设计器项 closed；CR20261213001 双方 closed。CR20261213002 继续独立 open，N8 不作为 v4 失败项。

### CR状态

#### 设计器：closed（2026-12-13 选择器/嵌套分组树/幽灵/导出与回归通过）
#### 引擎：closed（2026-12-13 实施；nested parts 19/19、validator 32/32、全量 106 OK、DLL `e8253f07…`）

## CR20261213002 嵌套组件部件运行期重放

### 现状

CR20261213001（ComponentPart v4）v1.1 将运行期重放移出范围：外层 B 实例根 recreate、内层 A 实例/目标控件替换后，当前 M3 `EmbeddedConfigStore` 以 host/target 指针保存，组件根 Panel 不会自动调用 `applyEmbeddedConfigs()`，无法保证嵌套覆盖重放。v4 仅覆盖首次加载/保存重开/预览/导出。

### CR类型：requirement

### 修订记录

#### 2026-12-13 初次提交CR

- 关联设计：`D:\GitSpace\CornerstoneDesigner\design\17_嵌套组件部件覆盖设计.md` §5。
- 要求：新增稳定嵌套 part 存储（建议 UIContext/独立 NestedPartStore），key 使用外层实例 id + 规范化 part 路径，不依赖 target/host 指针；组件根 create/recreate、内层实例/目标控件替换时按稳定路径重放；target 缺失保留配置、warning 一次；与 M3 EmbeddedConfigStore 生命周期解耦；深度/循环边界一致。
- 验收：删除/重建内层 A 实例或按钮后，两个 B 实例嵌套颜色仍保持；无悬垂指针/串实例；M3/v4 回归不降级。
- 状态：待独立设计/评审；不阻塞 v4 首次加载范围。

#### 2026-12-13 引擎评审 design/18 v1.0：需修订后复审

- 评审对象：`design/18_嵌套组件部件运行期重放设计.md` v1.0；完整意见见 `design/CR20261213002_DesignerDesign_Review.md`。
- 方向通过：NestedPartStore、rootId/path/targetId、不存 Control 指针、dirty root + 安全点 flush、复用 M3 applier 可保留。
- P0-1：rootId 无 id/重复/改名/销毁生命周期与嵌套 A root 标记外层 B root 未定义；需明确唯一/可解析 root 与清理 hook。
- P0-2：parser 栈如何得到 partPath 前缀/outer root、哪些 leaf 写 NestedStore、与 A 根 M3 store 的双写/去重规则未定义。
- P0-3：仅 create/setContext 通知，target 移除/id 改变/组件根销毁没有触发点；N8d/N8i 不可判定。
- P0-4：初始/Update flush 挂点、root 解析、entry 顺序、reentrancy、幂等与双向索引清理未闭合。
- 状态：设计器/引擎均保持 open，待 design/18 v1.1。

#### 2026-12-13 v1.1 复审：大部分 P0 闭环，仍有两项 P0

- v1.1 已响应 rootKey/ComponentRoot、ComponentFrame/single-writer、destroy/detach/id-change、epoch/重入、N8a~N8j。
- P0-1：`releaseLayout()` 清空整个 NestedPartStore/root marker，但当前 `LoadLayout` 顺序是 parse（begin/commit）→ releaseLayout → addControl → 初始 flush；新 entries 会被 release 清空。需明确 release/build/commit 顺序。
- P0-2：`ComponentRoot.outer/parent` 为裸指针，外层 root 销毁先行时嵌套 root 销毁通知可能访问已 erase/析构的 marker；需改为 rootKey 安全查找并定义顺序。
- P1：single-writer 初始 apply 时点、`onControlIdChanged` 同步 `config.id`、detach/controlsById 子树校验、begin/commit 失败路径、C/N8 测试矩阵。
- 复审文档：`design/CR20261213002_DesignerDesign_Review_v1.1.md`。

#### 2026-12-13 v1.2 复审：通过（附实施注意）

- v1.2 已闭环 P0-1 active/staging + release 只清 active、P0-2 rootKey/weak_ptr/销毁顺序；P1-1~P1-6 已落实。
- 实施注意：target create/SetId/attach 时序与子树 detach/reattach；release/staging 顺序；rootKey/weak_ptr 清理；parser single-writer/frame；id 改变 clone config；C17~C28/N8h 探针。
- 复审文档：`design/CR20261213002_DesignerDesign_Review_v1.2.md`；结论通过，可进入实施准备。

#### 2026-12-14 设计器代码检视：核心框架通过，4 项 P0

- 检视记录：设计器 `Temp/CR20261213002_Engine_Implementation_Review.md`。
- P0-1 C→B→A pathPrefix 丢失父层；P0-2 flush target 校验过宽/applyNestedPartConfig 缺 isLive+schema；P0-3 id 事件时序 pre-SetId/冲突/m_jsonId；P0-4 父容器 detach/reattach 未覆盖子树 entries。
- 引擎已修复：pathPrefix 拼接、严格 inSubtree、apply 前 isLive/schema、SetControlId 冲突前置并同步 m_jsonId、oldId 空时按 newId 标脏、父容器子树 detach/attach、addEntry 反索引、commit 重复 target、processing 通知抑制、rootByControl 清理。
- 测试（第一轮）：`test_cr_nested_component_parts` 扩至 **34/34**（含父容器 detach/reattach、debug snapshot），覆盖 C 下双 B 路径隔离、N8d/N8i/N8j/N8k/N8l；Debug/Release 34/34；全量回归 **106 OK / 0 FAILED**；validator ctest 32/32；Release validator 全量 layouts strict PASS。
- N8c 按检视建议拆 **CR20261214001**；CR13002 不把 Button 崩溃混入 NestedStore 修复。
- 交付：Release DLL `82eda6a063c4a9f11c615fdea8c47a4279885195e03bafc03e292534ae3b40c7`；schema `c7ec9432…`、tool `4e5a191c…`、PropertyNames `fef8b853…` 未变；release/submodule 已同步；README/用户手册补充运行期重放说明。

#### 2026-12-14 复检整改：3 项 P0、5 项 P1

- P0 父容器 early-return：`onControlAttached/Detached` 精确 target 分支不再提前返回，子树 entries 扫描始终执行；新增 N8d 父容器 remove/add。
- P0 target 事件指针校验：attach/detach/destroy 命中 entry 时校验 `controlsById[targetId] == ctl`；replacement 同 id 时旧 target 不会误改新 entry。
- P0 attach→SetId：newId 命中 entry 且 target 位于已 attached outer 子树时清除 detached 并标脏；空 id 后恢复/改名通过 `m_lastRegisteredId` 找回 entry。
- P1：processing 期间 destroy 仍清理 marker/entry/controlsById（仅抑制 markDirty）；flush 使用 RAII ProcessingGuard；onControlIdChanged 抑制 processing；create 仅 0→1 通知；`addEntry`/commit/rootByControl 既有修复保留。
- 测试矩阵 C17~C28 落成（C19/N8c 转 CR20261214001）：C17/C18 根 recreate、C20 target/父容器 detach、C21 双实例 warning、C22 幂等、C23 主题晚应用、C24 首载 flush 前/后、C25 id 冲突/空/类型不符、C26 无 id/重复实例、C27 事务失败、C28 销毁顺序。
- `test_cr_nested_component_parts` **72/72**（Debug/Release）；全量回归 **106 OK / 0 FAILED**；Release 专项 M3 13/13、embedded v2 30/30、dialog 32/32、label 53/53、checkbox 32/32、destroy-id 11/11；validator ctest 32/32；Release validator 全量 layouts strict PASS。
- 引擎项 closed（CR13002 核心范围）；N8c 独立 CR20261214001 open；设计器 Debug DLL 需其重新构建/拷贝（引擎只写 subModules 交付通道）。

### CR状态

#### 设计器：closed（2026-12-14 引擎核心交付 + auto=2 793/0、auto=3 REPORT-OK、strict PASS；N8c 转 CR20261214001）
#### 引擎：closed（2026-12-14 核心实现；nested 72/72、全量 106 OK、DLL `82eda6a0…`；N8c 转 CR20261214001）

## CR20261214001 运行期 reparent Button caption/颜色写入崩溃

### 现状

CR20261213002 的 N8c target 替换测试发现：在组件 A 根下移除旧 target、创建同 id 新 Button 后，replacement 的 `setCaption`/`setColorProperty` 单独调用可正常；经 NestedPartStore `flush → applyObject` 重放 caption + colors 时，在 `applyColors` 调 `target->setColorProperty()` 崩溃。target 解析与 NestedStore 索引不是直接原因；日志显示 replacement 已 attach、map 指向 replacement、inside=1、det=0。

该问题属于运行期 reparent Button 的 caption 重建/状态写入生命周期，不应在 NestedStore 层打补丁掩盖。

### CR类型：bug

### 修订记录

#### 2026-12-14 设计器检视建议拆分

- 最小复现：Button 建立 caption/颜色后 reparent 到 A，再触发 NestedStore flush；覆盖 create/SetId/attach 三种顺序。
- 需要调试器调用栈/ASAN；修复 Button/Label caption 重建或状态写入生命周期。
- CR20261213002 的 N8c 移入本 CR。CR13002 的 C17~C28（C19 除外）已完成并交付，引擎核心 closed；本 CR 只保留 N8c 的 Button/Label reparent 生命周期定位。

#### 2026-12-14 引擎分析（设计通过并实施）

- 设计文档：`design/CR20261214001_ReparentButton_Crash_Design.md`。
- 当前基线 `82eda6a0…` 用 6 种 replacement 顺序（destroy/detach、create/SetId/attach、预置 caption）均未复现崩溃；正确 Control* 句柄下 caption/颜色正常。
- `Button*` 直接作为 CABI 句柄会因虚继承偏移静默写错目标（非崩溃），需在测试/绑定侧避免。
- 推荐方案 A：C19 回归固化；若设计器仍复现，再按调用栈修 Button/Label 生命周期。**设计器已确认方案 A。**
- 实施：C19 六种 replacement 顺序已加入 `test_cr_nested_component_parts`，覆盖 caption、四态颜色、font-size、border-visible、连续 flush、detached=0；测试 **114/114**（Debug/Release）。未修改 Button/Label 生命周期代码。
- 验证：全量回归 **107 OK / 0 FAILED**；Release DLL `02bbae36…`；设计器 15:55 的 `Comp_Part testing.csd` 崩溃为设计器色槽闭包悬垂，非 N8c。

### CR状态

#### 设计器：closed（2026-12-14 代码检视通过，C19 114/0；设计器侧已确认方案 A）
#### 引擎：closed（方案 A 已实施；C19 114/114、全量 107 OK；无 Button/Label speculative 修改）

## CR20261214002 组件部件 box-shadow 对象覆盖运行期未应用

### 现状

设计器组件部件允许字段已开放 `box-shadow`，实例值写 `box-shadow: { color, offset-x, offset-y, blur, spread, hover/pressed/disabled }`。设计画布幽灵可回放，但预览/运行时 `EmbeddedConfig::applyObject` 只识别 `rect/colors/font/shadow`，`box-shadow` 落入 `unsupported object field` 被跳过；扁平 `box-shadow-color` 等经 `applyScalar` 也无法写入颜色。

### CR类型：requirement

### 修订记录

#### 2026-12-14 设计器联调发现

- 设计文档：`design/CR20261214002_BoxShadow_Part_Design.md`（设计通过）。
- 方案：`applyObject` 新增 `box-shadow` 对象分支；normal 五字段映射 `kBoxShadowColor/OffsetX/OffsetY/Radius/Spread`，状态子对象映射 `.hover/.pressed/.disabled`；include/exclude 按 `box-shadow.*` 路径；主题显式记录沿用 `recordColor/Number`。
- 设计器 auto=3 当前为 pending；引擎交付后改硬断言。
- 实施：`applyObject` 已新增 `box-shadow` 对象分支；normal 五字段 + hover/pressed/disabled 映射；include/exclude 逐字段（不要求 `box-shadow` 基础键）；未知/非法字段诊断；validator 同步逐字段校验。
- 验证：`test_cr_box_shadow_part` **14/14**（Debug/Release）；validator ctest **35/35**；全量回归 **107 OK / 0 FAILED**；Release DLL `02bbae36…`、validator `1e8c7f57…`。

### CR状态

#### 设计器：closed（2026-12-14 代码检视通过，auto=3 box-shadow 硬断言通过）
#### 引擎：closed（applyObject + validator 已交付）

## CR20261214003 组件部件支持模板根 / Panel 叶目标

### 现状

v4 `parts` 目标只能是模板根直接子控件，叶子 schema 仅 `label/button`；模板根 Panel 和根内背景 Panel 都无法作为 part，用户只能改用 props/占位符或额外包装层。

### CR类型：requirement

### 修订记录

#### 2026-12-14 设计器验收提出

- 设计文档：`design/CR20261214003_RootPanel_Part_Design.md`（契约已确认）。
- 建议契约：`schema=panel` 叶 part；模板根用 `$root` 特殊目标；根 targetId 用实例实际 prefixed id；嵌套路径沿用 `encodeComponentPathSegment('P', partName)`（`P<len>:<partName>;`）；validator/schema/parser/嵌套注入同步。
- 设计器当前不导出半成品 panel part；引擎契约通过后接入 UI。

#### 2026-12-14 契约确认

- 首版目标类型：`panel`/`label`/`button`；模板根仅 `panel`；Dialog/Popup/WinFrame 根暂不支持。
- 叶 part 类型扩展另立 **CR20261214004**（“叶 part 类型注册表”）；引擎与 validator 共用类型/字段白名单，不在 CR14003 内放开其他类型。
- 首版限制必须随 CR14003 刷新用户手册/README/schema 说明。
- 设计文档：`design/CR20261214003_RootPanel_Part_Design.md`（契约已确认；字段白名单/实现待与 CR14004 联合评审）。

### CR状态

#### 设计器：closed（2026-12-15 引擎交付 + auto=2 807/0、auto=3 root/panel OK、strict PASS）
#### 2026-12-15 设计器联合评审（P1/P2 修订）

- 评审文件：设计器 `Temp/CR20261214003_14004_Design_Review.md`。
- CR14003 必改：`$root` 不全布局禁用（仅模板直接子控件 id/part 名拒绝，画布/实例 id 兼容）；路径必须用 `encodeComponentPathSegment('P', partName)`；根 part 值为普通属性对象并禁止 `{parts}`；补根 rename/recreate/detach 测试；根/Panel include/exclude 逐字段；首版字段仅 colors/border-visible/box-shadow；设计器非容器根包装 Panel 规则。
- CR14004 必改：表源 `docs/schema/part-types.json`，release → `assets/schema/part-types.json`，设计器 exe-relative 读取 + 开发态回退 submodule，hash 同批校验；字段用 `typeRef` 指向 schema `$defs`；表自检/版本；测试类型用 `part_probe`。
- 引擎已按上述修订设计文档，待联合复审。

#### 2026-12-15 联合复审通过

- 设计器复审判定 CR14003 通过，可进入实施；补充运行期防护：`applyComponentParts` 对 `$root` 非 panel、模板根非 Panel、根 part 值含 `parts` 做明确 warn+skip（不能只依赖 validator）。
- 引擎按通过设计实施：`$root`/Panel 叶 part、注册表初始表、validator 联合校验、根 id 改名/recreate/detach 测试。

#### 2026-12-15 引擎实现与验证

- 实现：`$root`/Panel 叶 part；根 targetId 用实例实际 prefixed id；根 part 值/模板根/字段注册表运行期 warn+skip；根 part 走 NestedPartStore 覆盖 rename/recreate/detach；`onControlIdChanged` 同步更新 M3 `EmbeddedConfigStore` 的 `cfg.id`。
- validator：读取 `part-types.json` 注册表；支持 `panel` 与 `$root`；根/叶/字段/值形状自检；colors/box-shadow/border 逐字段 include/exclude；正负例 ctest 43/43。
- 测试：新增 `test_cr_component_root_panel` **24/24**（Debug/Release；根/子 Panel、嵌套 B→A、根 rename/recreate/detach、双实例隔离、注册表自检、运行期防护）；全量回归 **108 OK / 0 FAILED**；validator ctest **43/43**；Release strict PASS。
- 交付：DLL `121fec92c91d85c1ee4c93c751581d601e48f2ec2df0f279aa854ce8a8f66fb0`；validator `2d6276664f578e0e16eb605320ccb633e3fa20b3bfaf1a107b881fdf11cc75c4`；schema `b8564190…`；part-types `758ae9f4…`；release/submodule 已同步。

#### 引擎：closed（CR14003 首版已交付；待设计器联调）

## CR20261214004 叶 part 类型注册表（引擎/validator/设计器共用）

### 现状

CR14003 首版叶 part 类型固定 `panel`/`label`/`button`，字段白名单分别硬编码在设计器、引擎 `LayoutParser::applyComponentParts`、`LayoutValidator` 与用户手册中；新增 checkbox/editbox/combobox 等需要多处同步，容易漂移。

### CR类型：requirement

### 修订记录

#### 2026-12-14 设计器分配编号并提交

- 设计文档：`design/CR20261214004_PartTypeRegistry_Design.md`（契约待评审）。
- 需求：建立叶 part 类型/字段白名单注册表，引擎、validator、设计器共用同一张表；表项包含 schema、root/child 能力、字段路径/类型、颜色组/状态、propertyMap 能力、文档说明；未知类型/字段统一拒绝。
- 首版基线：label/button/panel 及各自字段/状态；CR14003 先落初始表，CR14004 负责外部化/扩展机制。
- 设计器从 release/submodule 同步该表；扩展新叶类型只改表 + 引擎 applier + 测试/文档。

### CR状态

#### 设计器：closed（2026-12-15 注册表驱动 + auto=2 807/0、auto=3 root/panel OK）
#### 2026-12-15 设计器联合评审 P1/P2 修订

- 设计文档已按 `Temp/CR20261214003_14004_Design_Review.md` 修订：release 表路径 `assets/schema/part-types.json`、设计器 exe-relative/开发回退、`typeRef` 字段语义、表自检/版本、`part_probe` 测试类型。
- 待联合复审后实施。

#### 2026-12-15 联合复审通过

- 设计器复审通过；部署路径统一修正为：源 `docs/schema/part-types.json`，设计器构建复制到 `<exe>/schema/part-types.json`，运行时读 `schema/part-types.json`（开发态回退 submodule）；release 保留 `docs/schema/part-types.json`。
- 其余确认：`typeRef` 指向 schema `$defs`、表自检/版本、`part_probe` 测试类型、propertyMap 边界、CR14003 初始表/CR14004 外部化边界。

#### 2026-12-15 引擎实现与验证

- 落地 `docs/schema/part-types.json` 初始表（label/button/panel）与 `part-types.schema.json`；CMake 构建期注入 `PartTypeRegistryData.generated.h`（引擎单一源）；validator 运行时读取同一 JSON 并做自检（重复 schema/字段、typeRef 解析、未知类型）；release/submodule 同步 `docs/schema/part-types.json` 与 `tools/schema/part-types.json`。
- 设计器部署路径按复审：源 docs/schema；设计器构建复制到 `<exe>/schema/part-types.json`，运行时读 `schema/part-types.json`（开发态回退 submodule）。
- 验收：注册表驱动 label/button/panel 字段/目标/字段校验；`part_probe` 等扩展流程已留待后续新类型 CR（本期不新增生产 UI 类型）；全量 108 OK、validator ctest 43/43、Release strict PASS。
- 交付哈希：part-types `758ae9f476b2591b96bd5a9ea86ab6f7b9a36c1694149e8fac34c4cf3b5daa1a`；DLL/validator/schema 同 CR14003。

#### 引擎：closed（初始表 + 外部化骨架已交付；待设计器联调）


## CR20261215001 叶 part 类型扩展（CheckBox/EditBox/Image/Animation/Shape/Slider/NUD/ComboBox/TextArea/ProgressBar/ColorPicker）

### 现状

CR20261214004 已交付 `docs/schema/part-types.json` 与注册表骨架，但表项只有 `label`/`button`/`panel`；引擎 `LayoutParser::applyComponentParts` 的 `expectedType` 与 `EmbeddedConfig::schemaMatches` 仍硬编码三类；`applyObject` 顶层颜色字段未按 color 解析，颜色组/态未按 typeRef 区分；validator 固定 4 组 4 态；对象/数组字段尚无 applier。

### CR类型：requirement

### 修订记录

#### 2026-12-15 设计器提出

- 范围：11 类直接子控件作为叶 part；根仍仅 panel；不跨层；组件目标 `{parts}` 语义不变。
- 需要：part-types 扩充（controlType/typeRef/enum/runtimeKey/字段）、引擎集中 schema→ControlType 映射、顶层颜色/颜色组态/加载型字段 applier、validator 同步、设计器通用行渲染与回归。
- 设计文档：`design/CR20261215001_LeafPartTypeExpansion_Design.md`（评审意见已吸收）。
- 2026-12-15 评审确认：Slider 使用运行时颜色字段；加载字段（image/image-resource/animation.path）纳入；Image 同时给 image 与 image-resource 时 validator Error + 运行期 warn+skip；表 version 2 无旧版兼容分支。
- 已确认：CheckBox 可选字段 style/layout/vertical-align/size-ratio 纳入首版。
- 2026-12-15 设计器评审 B1~B4/S1~S3：已修订设计：part-types 表优先校验、Slider runtimeKey、password-char char 语义、CheckBox check-state 优先、ProgressBar 顺序、version 2 无旧版分支、Image 整 part 预检。
- 2026-12-15 已实施并验证：part-types v2（14 类型/controlType/runtimeKey/enum/applyOrder/char/integer）、表优先校验、11 类字段、颜色组态、加载字段、password-char、CheckBox/ProgressBar 顺序。
- 检视补丁：validator align9 非字符串拒绝；表自检 version==2 / controlType 唯一已知 / type/typeRef/enum 三选一；include/exclude 字段表成员与 colors 无允许叶子 Error；type:"color" 运行期兼容；补齐 password-char 空串、image 互斥整 part skip、Button 无 caption lazy-create、主题/负例测试。
- 测试：`test_cr_part_type_expansion` **27/27**、全量回归 **109 OK / 0 FAILED**、validator ctest **65/65**、Release strict PASS。
- 交付：DLL `91d4347f116e396346d0139c9005b566ffc012365c18a90929ffc1bc1063667e`、validator `7bd718b22f1cac202ce07b74e0b0d8e0485c33dd8f01ba060dee91171fdbba36`、part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`、schema `01c47919…`。
- 设计器复验（2026-12-15）：DLL/validator/schema/part-types 哈希一致；auto=2 **850/0**（Debug/Release）、auto=3 `preview new part types OK + REPORT-OK`、strict PASS；5 项检视问题全部关闭，无新增阻断项。

### CR状态

#### 设计器：closed（2026-12-15 复验通过；auto=2 850/0、auto=3 OK、strict PASS）
#### 引擎：closed（CR15001 已交付并复验通过）


## CR20261215002 Button 叶 part 支持字体对齐（alignment）

### 现状

`button` 叶 part 字段表无 `alignment`；Button 顶层 schema 无 alignment，文本对齐仅内嵌 `caption-label.alignment`；`Button::setEnumProperty/getEnumProperty` 只处理 font，没有 align/alignment 转发/读回；`ensureCaptionLabel` 硬编码 center，`setCaptionLabel` 未保存对齐设置。设计器已准备通用 alignment 行/幽灵转发与 default propertyMap `alignment→align`。

### CR类型：requirement

### 修订记录

#### 2026-12-15 设计器提出

- 范围：仅 button 叶 part 增加 `alignment`（`$defs/align9`），作用于内部 caption Label；不开放 Button 顶层 schema alignment。
- 设计文档：`design/CR20261215002_ButtonAlignment_Design.md`（设计通过并实施）。
- 依赖 CR20261215001 注册表 version 2（typeRef/runtimeKey/validator 通用字段回退）。
- 方案：button 表项 `{path:"alignment", typeRef:"#/$defs/align9", runtimeKey:"align"}`；Button 保存 `m_captionAlignment`，转发/读回 caption Label，创建/替换/重建保持；validator 按 align9 校验并补负例。
- 2026-12-15 设计器评审：同意解析 helper 共用；caption 直写不监听但用 `m_captionAlignmentExplicit` 修正 setCaptionLabel；顶层 schema 保持不开放；descriptor propertyMap 优先。设计已修订（B5）。
- 2026-12-15 已实施并验证：Button alignment 表项/runtimeKey、共用解析 helper、`m_captionAlignmentExplicit`、setCaptionLabel B5、validator align9 表优先。
- 测试：`test_cr_part_type_expansion` **27/27**（含 mid-right、空 caption、显式 alignment、无 caption lazy-create）；全量 **109 OK / 0 FAILED**；validator ctest **65/65**。
- 交付同 CR15001。
- 设计器复验（2026-12-15）：哈希一致；auto=2 850/0（Debug/Release）、auto=3 `preview new part types OK + REPORT-OK`、strict PASS；5 项检视问题关闭。

### CR状态

#### 设计器：closed（2026-12-15 联调复验通过）
#### 引擎：closed（CR15002 已交付并复验通过）


## CR20261215003 EditBox placeholder 颜色不受 colors.text 控制

### 现状

`EditBox::draw` 的 placeholder 固定使用 `SColor(128,128,128,255)`；`colors.text` 只作用于实际文本。`TextArea` 继承 EditBox 并覆盖 draw，当前未绘制 placeholder；`ComboBox`/`NumericUpDown` 继承 EditBox::draw。现有 schema/part-types 只有 `colors` 与 `placeholder`，无独立 placeholder 颜色字段。

### CR类型：requirement

### 修订记录

#### 2026-12-15 设计器提出

- 设计文档：`design/CR20261215003_PlaceholderColor_Design.md`。
- 优先方案（用户/评审已确认）：placeholder 继承 `colors.text.normal` 的 RGB 并按 alpha×0.55 降透明度（如不透明正文 → #RRGGBB8C），默认正文色未定制时保留现有默认灰观感；不新增 placeholder-color 字段。
- 需同步普通 EditBox / TextArea / ComboBox 与 edit-box 叶 part，主题晚应用/模板+parts 显式 colors.text 不被覆盖；补引擎测试。
- 设计发现：`TextArea::draw` 当前完全不绘制 placeholder，建议一并补齐多行 placeholder 绘制。

#### 2026-12-16 引擎修订（按设计器评审 P0-1~P0-4 / P1）

- 设计器评审结论：修改后通过（方向同意，需按 P0/P1 修订设计后再实施）。
- 设计文档 v1.1 已修订：`design/CR20261215003_PlaceholderColor_Design.md`（**修订完成，待复核**）。
- P0-1：改用 `SColor::alphaByte()` 字节域整数舍入 `(x*55+50)/100`；固化期望表（0→0、1→1、128→70、129→71、254→140、255→140/0x8C）；显式透明正文不 clamp。
- P0-2：固化 TextArea placeholder 契约（`m_text.empty()` 判定、`\n`/`\r\n` 拆分与空行保留、首版不 word-wrap 超宽裁剪、坐标/缩放/clipRect、选区/正文/光标前顺序、不改 `m_lines`/滚动条/交互）。
- P0-3：固化默认正文色按字节值（`toRRGGBBAA()`）等值判定：显式 `#DBDBDBFF` 回落 `#808080FF`，`#DBDBDBFE` 不回落按公式得 `#DBDBDB8C`；主题非默认正文色跟随、主题移除后回落、显式 `colors.text` 由 ThemeRuntime explicit 保护。
- P0-4：`EditBox.h` protected `SColor resolvePlaceholderColor() const`（无副作用）；`ConstDef` 具名常量 `DEFAULT_PLACEHOLDER_COLOR`、`PLACEHOLDER_ALPHA_PERCENT=55`、`PLACEHOLDER_ALPHA_DENOMINATOR=100`；不新增 CABI/public ABI。
- P1：测试补强（alpha 表、运行时切换、主题、TextArea 细节、text-area 叶 part、像素混合容差、NumericUpDown 显式回归）；文档同步三控件/组件/速查/交叉引用与可复现对比截图；设计器复验约定见设计 §6.2。
- 尚未修改任何引擎实现文件；待设计器复核通过后实施。

#### 2026-12-16 设计器复核通过

- 结论：**复核通过，可进入引擎实施**；评审记录见 `Temp/CR20261215003_Design_Review.md` §6。
- 核对：P0-1~P0-4 与 P1 均满足；alphaByte 256 字节回读精确；TextArea 契约与实现一致；字节比较可行；helper protected 无副作用；不新增 public ABI/CABI。
- 非阻塞提醒：保留 `TextArea::draw()` 既有 `rebuildLines()` 守卫；主题测试使用实际通道（CSS 类型选择器 `edit-box`/`text-area`/`combo-box`；旧版 theme 类别 `editbox`/`textarea`/`numericupdown`）；helper 可改逐字节比较避免热路径临时字符串。
- 设计器状态保持 open，待引擎实施交付后联调复验。

#### 2026-12-16 引擎实施交付

- 设计复核后实施：`ConstDef` 新增 `DEFAULT_PLACEHOLDER_COLOR`（`#808080FF`）、`PLACEHOLDER_ALPHA_PERCENT=55`、`PLACEHOLDER_ALPHA_DENOMINATOR=100`；`EditBox.h` protected `resolvePlaceholderColor() const`；`EditBox.cpp` 默认正文色 `#DBDBDBFF` 字节等值回落默认灰、其余 `(alphaByte*55+50)/100`，draw 使用 helper（逐字节比较，等价 `toRRGGBBAA()` 且热路径零分配）；`TextArea.cpp` 保留入口 `rebuildLines()` 守卫，在 `pushClipRect` 后/选区与光标前补齐空文本多行 placeholder（`m_text.empty()`、`\n` 拆分、`\r\n` 去 `\r`、保留空行、首版不 word-wrap 超宽裁剪、复用坐标/margin/scale/clip、不改 `m_lines`/滚动条/交互）；ComboBox/NumericUpDown 继承生效。
- 测试：新增 `test_cr_placeholder_color` Debug/Release **89/89**（helper 字节表/无副作用、默认色 `#DBDBDBFF` 回落与 `#DBDBDBFE` 边界、显式色像素混合、运行时切换/清空、CSS 类型选择器主题跟随/改回默认/显式 `colors.text` 保护、TextArea 多行/CRLF/空行/末尾换行/word-wrap 不换行/clip/margin/scale/光标叠加/非空隐藏/滚动条、ComboBox/NumericUpDown、edit-box/text-area/combo-box 叶 part 渲染与根 recreate 重放）；全量回归 **110 OK / 0 FAILED**；validator ctest **65/65**；Release 专项 89/89；Release strict PASS（`layouts/*.json` 19/19 与 `docs/assets/controls/layouts/placeholder-color.json`）；既有专项抽测通过。
- 文档与截图：`docs/controls/editbox.html` / `textarea.html` / `combobox.html`、`docs/advanced/components.html`、`docs/appendix/properties.html` / `declarative-syntax.html`、`docs/assets/controls/README.md`、`README.md`、`design/API_Mapping_Table.md` 已同步；新增 `docs/assets/controls/placeholder-color.png`（布局 `docs/assets/controls/layouts/placeholder-color.json`，manual_shots 实际渲染）。
- 交付：Release 重建并同步 `release/` 与设计器 `subModules/UICornerstone/`；DLL `f26e30fc7e4f51913937733d7c97adc658e0edf02fc729b8128739c8342cb66a`、validator `9904bc1b223e526186e397035366975393bbe0fc9eb42178959ef243f359d6a1`、schema `01c47919…`、part-types `822f875a…`、part-types schema `3123d6ef…`、PropertyNames `fef8b853…`。
- 未提交/推送（等待用户明确指示）。

#### 2026-12-16 设计器联调复验通过

- 交付/代码检视通过：DLL `f26e30fc7e4f51913937733d7c97adc658e0edf02fc729b8128739c8342cb66a`、validator `9904bc1b223e526186e397035366975393bbe0fc9eb42178959ef243f359d6a1` 与 `release/`、`subModules/UICornerstone/` 一致；schema `01c47919…`、part-types `822f875a…`、part-types schema `3123d6ef…`、PropertyNames `fef8b853…` 未变；`resolvePlaceholderColor()` 逐字节比较/alpha 55% 字节域公式、`EditBox::draw()` 替换、`TextArea::draw()` 空文本多行 placeholder 实现符合设计 v1.1，保留入口 `rebuildLines()` 守卫，未改字段契约。
- 设计器验证：Debug/Release 重建零警告；auto=2 Debug/Release **857/0**；auto=3 Debug/Release `preview new part types OK` + `REPORT-OK`；`validate_layout --strict` 对 `layouts/main_layout.json` 与 `build/sdl3/Release/Temp/selftest_cr15001_parts_export.json` PASS（errors=0/warns=0）；`Temp/Comp_Part testing.csd` 提取副本 `comp_13/edit_8`（text 置空、placeholder `test`、colors.text `#FFFF00FF`）像素 `yellow=65 gray=2`，确认 edit-box 叶 part placeholder 随字体颜色变化。
- 设计器文档：`design/guidelines/control-testing.md` 移除 placeholder 固定灰限制，更新为跟随 `colors.text`（默认正文色 `#DBDBDBFF` 回落 `#808080FF`，显式色 RGB+alpha 55%，TextArea 多行）并补视觉验收；`Temp/CR20261215003_Design_Review.md` 新增 §7 交付复验记录；设计器侧 `design/05_实施编码文档.md` v3.171 与 `design/guidelines/history.md` 第 643 条；未修改引擎仓库，未提交/推送。
- 结论：设计器项 **closed**；引擎项 **closed**（归档门禁满足）。

### CR状态

#### 设计器：closed（2026-12-16 联调复验通过；auto=2 857/0、auto=3 OK、strict PASS）
#### 引擎：closed（2026-12-16 实施并交付；test 89/89、全量 110 OK / 0 FAILED、validator 65/65、Release strict PASS）


## CR20261216001 组件实例整体缩放（手柄拖动同步缩放模板内容）

### 现状

- 设计器组件实例是“透明占位 Panel + 模板展开幽灵树”：`CanvasPane::expandComponentGhosts` / `buildGhostNode` 的 `rootOverride` 仅将模板根幽灵的 x/y/w/h 设为实例占位 Panel 的 rect，模板内其余子控件仍按模板原始 rect/字号/线宽创建；`tickComponentGhosts` 尺寸变化时只同步幽灵根 rect（或按整数 w/h 重建）。拖动选中手柄只修改实例占位 Panel 的 rect，导致“只改 root 大小，子控件不缩放”。
- 引擎 `LayoutParser::instantiateComponent` 展开组件模板时，仅用实例 `rect` 覆盖模板根 `rect`，不计算实例尺寸与模板设计尺寸的比例，也不向模板子树传递缩放；`FindControl(instanceId)` 返回的根控件变大，后代仍为模板原始像素尺寸。预览、导出运行期与设计画布“只改 root”表现一致。
- 引擎已有统一复合缩放机制：`ControlImpl::m_xScale/m_xxScale` 沿父子链传播，`getScaleXX/YY` 影响 `drawRect` 宽高、子控件坐标、字体、描边、圆角、图片等；但组件实例展开未接入该机制。另 `ControlImpl::setScaleX/Y` 目前仅 `updateChildScale` 直接子控件，不递归 `refreshWith`、不触发 Label/EditBox 等派生控件字体重建；binding/C ABI 也没有运行期控件缩放 setter（创建工厂仅支持初始 xScale/yScale），不足以支撑设计器拖动时逐帧平滑更新。
- 旧组件/引擎文档示例的模板根可能缺省 `rect` 或 `w/h<=0`；整体缩放必须对这类旧数据保持兼容回退，避免除零或改变既有行为。

### CR类型：requirement

### 修订记录

#### 2026-12-16 设计器提出（产品选择已确认）

- 设计文档：`design/CR20261216001_ComponentInstanceScale_Design.md`（**引擎设计 v1.0 已输出，待评审**）。
- 产品语义（用户已确认）：
  1. 组件实例视为有固有设计尺寸的“新控件”：模板根 `rect.w/h` 为设计尺寸 `D`（必须 >0）；实例 `rect` 为最终外框 `R`；推导缩放比 `sx = R.w / D.w`、`sy = R.h / D.h`。模板内部按 `D` 布局后整体施加 `(sx, sy)`；`R == D` 时为 1:1 原尺寸。实例 `rect` 仍是唯一数据源，不新增 schema/导出字段。
  2. 手柄交互：角手柄默认锁定宽高比（等比缩放，`sx == sy`），按住 Shift 允许自由 X/Y 非等比缩放；边手柄仅缩放对应单轴（左右手柄改 `sx`，上下手柄改 `sy`）。
  3. 模板根设计尺寸变化：已有实例保持当前外框 `R` 不变，按新 `D` 重新推导 `sx/sy` 自适应（内容自动缩放到当前外框）；从工具箱新放置实例默认 `R = D`（100%）。设计器创建/编辑组件时保证模板根显式写入 `rect.w/h`。
  4. 旧数据兼容：模板根缺少 `rect` 或 `w/h<=0` 时保持现有行为（按实例 rect 覆盖根，缩放 1，不做整体缩放），不崩溃/不除零；仅 `D.w/h>0` 时启用整体缩放。
- 引擎侧要求：
  1. **展开整体缩放**：`instantiateComponent` 以模板根设计尺寸 `D` 和实例外框 `R` 计算缩放并作用于整棵模板子树；后代位置/尺寸、字体大小、描边线宽、圆角、阴影、图片、内嵌控件等遵循引擎现有复合缩放语义同步缩放；模板根自身已有 `scale` 时与推导缩放相乘。嵌套组件按同一规则递归推导并叠加外层缩放。
  2. **外部契约不变**：`FindControl(instanceId)` 根控件 id/事件/props/parts（含 `$root`、叶 part、嵌套组件 part）语义保持不变；实例根 `getRect()` 及外部父容器（anchor/h-flow/v-flow/grid）的占位、布局分配、命中测试按实例外框 `R`（最终尺寸）计算；模板内部布局按 `D` 计算后再整体缩放，不能出现外部按 `D` 占位导致溢出/错位。root recreate、reload、detach/reattach、parts 回放后缩放保持。
  3. **运行期缩放能力**：提供 C ABI / binding 的控件缩放 setter（如 `UICornerstone_SetControlScale(instance, handle, sx, sy)` / `Control::SetScaleX/Y`），修正 `ControlImpl::setScaleX/Y` 使缩放变更递归刷新子树复合缩放并触发 Label/EditBox 等派生控件字体/文本重建；保证设计器可在拖动中逐帧更新幽灵根缩放而无需整棵重建。
  4. **不破坏字段契约**：不新增布局 JSON 字段、不改 declarative schema/part-types/validator 字段契约；旧布局与无根 rect 组件按上述回退兼容。
  5. **测试与文档**：同上（R==D、等比/非等比、嵌套/根 scale 相乘、父布局/命中/旧数据回退/运行期 setScale、全量回归与 validator ctest）。

#### 2026-12-16 用户补充：普通容器手柄拖动子控件语义（纳入设计 §3）

- 问题：普通容器中放置控件后拖动容器手柄时，容器内子控件如何变化？
- 设计结论（已写入设计 §3）：**普通容器不自动缩放子控件**；只改变自身外框，子控件按现有布局语义响应：
  - absolute：子项本地 rect 保持不变（百分比子项由既有 `resolveChildPercentages()` 按新容器尺寸重算）；容器移动时子项整体平移；`clip-children` 影响视觉裁剪；
  - h-flow/v-flow：既有重排；固定子项尺寸不变，`flow-weight` 弹性子项按新可用空间变化；字体/线宽不缩放；
  - grid：fixed/fr/auto 轨道按新内容区重算，子项 cell 尺寸随轨道变化；字体/线宽不缩放；
  - anchor：锚点定位/`stretch-*`/`fill` 调整位置/对应尺寸；稀疏未锚定子项保持原 rect；字体/线宽不缩放。
- 若普通容器内子控件本身是组件实例，布局重排改变其 `R_child` 时由该子组件按自身 `R_child/D_child` 重算缩放；组件模板内普通容器随外层实例复合缩放视觉变化，但内部仍按模板设计 `D` 布局；模板根编辑改变 `D` 时已有实例保持 `R` 并重新推导 `s_d`。
- HandleControl 继续矩形语义；角手柄等比/Shift/单轴由设计器交互层实现（设计 §9 Q3 待确认是否需引擎内置比例锁）。

#### 2026-12-16 引擎设计 v1.0 输出（尚未实施）

- 设计文档：`design/CR20261216001_ComponentInstanceScale_Design.md` v1.0（待设计器评审）。
- 核心方案：双矩形模型（外部 `R` 用于 `getRect()`/父布局/命中；内部本地设计矩形 `D` 用于布局/百分比/自绘制；复合缩放含派生 `s_d=R/D` 与模板根自有 `t`）；`instantiateComponent` 先按模板设计 `rect` 解析（缺省/非法回退旧路径），再标记组件根并应用外部 `R`；嵌套递归相乘；`ControlImpl::setRect/setScaleX/Y/refreshScaleWith` 推导与子树刷新；新增 C ABI `SetControlScale/GetControlScale` 与 Binding `SetScale/SetScaleX/SetScaleY/GetScaleX/GetScaleY`（无 PropertyNames/schema 变化）；HandleControl 组件根外部矩形换算用 `getRectScale`。
- §3 明确普通容器不自动缩放子控件（见上）；§9 列出待评审确认：模板根自有 scale 视觉/命中口径、通用 ControlImpl 边框/圆角/阴影缩放范围、手柄比例锁归属、百分比子项语义、非 Panel 模板根范围、运行期 API 命名/是否暴露属性键。
- 尚未修改任何引擎实现文件；待设计评审通过后实施。

#### 2026-12-16 设计器评审（设计 v1.0 有条件通过）

- 评审文档：`Temp/CR20261216001_Design_Review.md`。
- 结论：**有条件通过，需修订设计后再实施**；方向（D/R 双矩形模型、`S = parentScale × t × s_d`、不新增包装控件/JSON/schema/part-types/PropertyNames 字段、嵌套相乘、旧模板缺 rect 回退、普通容器不自动缩放子控件、运行期 setter 与 setScaleX/Y 递归刷新/字体重建）同意。
- P0：① `setParent`/detach-reattach 与派生缩放传播未闭环（当前 `setParent` 未含 derived、不递归刷新子树；需统一走 `refreshScaleWith`、补组件根/嵌套/父缩放容器/target 重挂载测试、明确拷贝赋值是否复制组件根元数据）；② 派生控件 `setRect` 早退/缓存与内部 `getRect`/子控件传 rect 审计不足（Label/CheckBox/Slider/NumericUpDown/Splitter 早退；Actor `match-parent-rect` 直接读 `getParent()->getRect()`；LuotiAni/ContextMenu；TextArea/ScrollBar/TreeView/StatusBar/CheckBox::createCaption 等；要求逐类审计清单与 R 2D→D、非 Panel 根、Actor match-parent 测试）；③ Q2 圆角/边框/阴影存在双重缩放歧义与 radius=0 方形边框实现路径需单一口径；④ Q5 非 Panel 模板根范围必须定稿（推荐方案 A：首版仅 Panel 根启用整体缩放、其他根旧行为回退并文档/validator 说明；或方案 B 完成全量审计与非 Panel 根测试）。
- P1：设计器幽灵根需同步模板根自有 `t × s_d`（当前仅计划 s_d）；`HandleControl::draw()` 在 `t != 1` 时 `getRect()` 与 `getDrawRect()` 自几何不一致需修正并加 T10 t=2；逐帧拖拽字体/TextArea 行缓存性能策略；API/Binding 原子性与 Get 本地 t 语义、DynamicApi/release 同步；`instantiateComponent` 实例 rect 缺失/部分/非法/负值/NaN 与旧 `xScale/yScale`/时序边界。
- 开放问题答复：Q1 按设计确认（`S=parent×t×s_d`、根视觉/命中 `R×t`、外部 `getRect`/父布局 `R`，幽灵端同步）；Q2 同意对所有 scale 控件统一补齐但 P0-3 单一口径且默认 scale=1 视觉不变；Q3 手柄等比/Shift/单轴由设计器交互层实现、引擎保持矩形语义但修正 `t!=1` 自几何；Q4 确认百分比语义；Q5 二选一定稿；Q6 接受命名且不新增运行时 scale 属性键/PropertyNames/schema。
- 设计器状态保持 open（设计评审有条件通过，待修订设计复审），未修改引擎文件、未提交/推送。

#### 2026-12-16 引擎设计 v1.1 修订（响应 P0-1~P0-4 / P1-1~P1-5，待复审）

- 设计文档：`design/CR20261216001_ComponentInstanceScale_Design.md` v1.1（**修订完成，待复审；尚未实施**）。
- P0-1：新增统一 `refreshWith` 公式（含 derived/父缩放/嵌套乘积）；`setParent` 统一对本控件及整棵子树 `refreshScaleWith(parentScale)`，覆盖解析期 deferred 与运行期 detach-reattach 两条路径；拷贝/赋值显式复制组件根元数据；补组件根/嵌套/父缩放容器/target 重挂载测试。
- P0-2：新增双矩形审计清单（ControlImpl、Panel、Label、Button、CheckBox、EditBox、TextArea、ComboBox、NumericUpDown、Slider、ScrollBar、ProgressBar、ColorPicker、TabControl、WinFrame、ListView、TreeView、StatusBar、Splitter、LuotiAni、ContextMenu、Actor、MenuBar、Dialog/Popup/Menu/浮层等）；`ControlImpl::setRect` 组件根外部分支先于任何早退，`resized/moved` 重定向外部 R；`Actor::matchParentRect` 与 `MenuBar` 改读父 `getLocalRect()`；补 R=2D→D、Actor match-parent 2x 测试。
- P0-3：单一缩放位置——`ShadowSpec` 保持逻辑值，仅 `ShadowRenderer` 内部 `cornerPx = cornerRadius × min(sx,sy)`（drawRectShadow/drawProgrammatic/bakeRectTexture 同步）；ControlImpl 背景/边框半径/线宽用 `minS`；radius=0 方形边框 minS>1 走 `drawRoundRect(...,0,...,borderPx)`，scale=1 保持原路径视觉不变；补默认 scale=1 与 2x 无双重缩放断言。
- P0-4：定稿**方案 A**——首版仅模板根 `type=="panel"` 启用整体缩放；其他根旧行为回退（不标记组件根），`components.html` 明示限制，`LayoutValidator` 对非 Panel 模板根报 ERROR（提示透明 Panel 包装），运行期 LoadLayout 仍容错回退并一次警告；补 validator 负例与运行时回退测试。
- P1-1：设计器幽灵根 `SetScale(t × s_d)`（模板根 scale 读取、缺省 1、嵌套递归）；补 t=2 幽灵/预览一致性断言。
- P1-2：HandleControl `draw()` 自身 rect 改由目标 `getDrawRect()` 逆映射到父局部坐标，`updateResize` 用 `getRectScale` 换算外部 R；补 T10 t=2 场景（位置/拖动/释放外部 R 与视觉尺寸）。
- P1-3：性能策略定稿——等值/同尺寸仅位置变化跳过子树刷新；Label/EditBox 字体像素量化缓存（仅量化字号变化重建）；TextArea 行缓存/滚动条 dirty 合并至下一帧 update（每帧最多一次、最终精确重建）；补重建计数/无滞后/60 步拖拽耗时断言与滚动条/光标无漂移断言。
- P1-4：API/Binding 细节定稿——两轴原子校验；`GetControlScale` 返回本地 `t`（非 derived/复合）；`SetScaleX/Y` Get 失败直接返回不部分写/不重置另一轴为 1；同步 DynamicApi 解析、`release/binding/include`/源与 `API_Mapping_Table.md`；旧 DLL 缺符号安全 no-op/Get 失败；不新增运行时 scale 属性键。
- P1-5：`instantiateComponent` 边界定稿——D 需 Panel 根+有限正数 w/h，非对象/缺字段/非数/百分比/非有限/<=0 回退旧行为；实例 rect 复用 parseRect 语义（缺失/非对象 R=D，部分补 0 诊断，负/非数/NaN/Inf 回退 R=D 诊断，合法百分比父解析后重算 s_d），D 的 x/y 不参与子布局、外部 R.left/top 覆盖时序，旧 `xScale/yScale` 不消费不参与派生/实例 scale 不覆盖模板 t；补全覆盖用例。
- 开放问题 Q1~Q6 已全部按设计器答复落定并写入设计 §9.2；未修改任何引擎实现文件/测试；待设计器复审通过后实施。

#### 2026-12-16 设计器复审通过（v1.1，Temp/CR20261216001_Design_Review.md §7.4）

- 复核结论：v1.1 复审通过，可进入引擎实施；P0-1~P0-4 闭环，P1-1~P1-5 落入测试计划；§7.3 六项实施注意事项（getLocalRect 可访问、字体量化后轻量刷新、百分比标记与回退优先级、validator 旧布局兼容、ShadowRenderer 五处同步/radius=0 像素、SRect 比较含百分比标记）由引擎实施逐项落实。
- 设计器项保持 open（待引擎交付后联调复验）；未修改任何引擎实现文件。

#### 2026-12-16 引擎实施/验证/交付（CR20261216001）

- 已按设计 v1.1 实施：`ControlImpl` 组件根 D/R 元数据与 `getLocalRect/getRectScale/setRect/resized/moved`、统一 `refreshScaleWith/setParent/setScale` 子树传播、拷贝/赋值元数据、`getContentRect/getMarginedRect` 本地 D、Actor/MenuBar/Splitter 父链 `getLocalRect`、`clip-children` JSON 解析；`ShadowRenderer` 圆角 min 口径五处同步与 `ControlImpl` 背景/边框 minS（radius=0 ringBand）；`LayoutParser::instantiateComponent` Panel + 有效 D 才启用、模板 D 解析与外部 R 边界/百分比标记/回退/警告、标记后应用 R 再注册/parts；`LayoutValidator` 非 Panel 模板根 ERROR 与新负例；`Label/EditBox` 量化像素字号缓存、`TextArea` 帧内合并、同尺寸/仅移动跳过刷新；`HandleControl` `getRectScale` 换算与 `draw()` 逆映射；C ABI `SetControlScale/GetControlScale` + Binding `SetScale/SetScaleX/Y/GetScaleX/Y` + DynamicApi 解析/旧 DLL 缺符号安全 + release binding 源/头同步。
- 测试：新增 `test_cr_component_instance_scale` Debug **143/143**（T1~T12 几何/像素/API/HandleControl/性能/普通容器/边界）；`test_release_binding_probe` **15/15**；既有 `test_cr_component_root_panel` 24/24、`test_cr_placeholder_color` 89/89 通过；validator ctest **66/66**（含新负例 `bad_component_template_non_panel.json`）；截图布局 `docs/assets/controls/layouts/components-instance-scale.json` strict PASS 并生成 `docs/assets/controls/components-instance-scale.png`。
- 文档/契约：更新 `components.html`、`panel.html`、`appendices/{capi,binding,properties,declarative-syntax}.html`、`advanced/scale.html`、`docs/assets/controls/README.md`、`README.md`、`design/API_Mapping_Table.md`；不新增 schema/part-types/PropertyNames 字段。
- 全量回归 **111 OK / 0 FAILED**；Release 构建零新增警告，`test_cr_component_instance_scale` Release **143/143**、`test_release_binding_probe` Release **15/15**，validator ctest **66/66**，Release strict PASS。
- 交付哈希：DLL `d3cd42edb7c118383218d4d1f327489822844aecbf954ecc62e25b99d38554c8`、validator `c3f7c49065634aed363d28e30f378bb7634d2453b877ca286ad3d821be42fb33`、schema `01c47919d90030c67d54ba316260b9e80c430e9b68114c10a905f467de57bafd`、part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`、part-types schema `3123d6efe2b5ef62c83a4250518655131113b54d70c6e224f19dd1465f325eac`、PropertyNames `fef8b853e481045a786a57e9377e02abcdf10630ab49e173cffbdabdbc35067c`。release 与 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已同步（LICENSE/README/.git 保留）；设计器项 open 待联调复验、引擎项 closed。
- 状态：设计器项保持 open（待联调复验）；引擎项 **closed**。

#### 2026-12-16 引擎返修 CR16001-CR1（TextArea 隐藏/字体未就绪缩放，待设计器复验）

- 设计器代码检视（`Temp/CR20261216001_CodeReview.md` §3）：隐藏/字体未就绪时 `TextArea::update()` 无条件 `flushScaleLayout()` 清 dirty 并用旧字体重建行缓存；可见加载新字体后仅更新行高/滚动条不重建 word-wrap 行缓存，导致换行/滚动范围陈旧。
- 修复：`EditBox` 新增 `getCurrentFontPixelSize/isFontLoadedForCurrentScale/ensureFontLoadedForCurrentScale`，可见 `update()`/`refreshScaleWith()` 在字体未就绪时按资源可用性保持 pending 重试或失败闸门；`TextArea::flushScaleLayout()` 在不可见/解析期延迟/目标字体未就绪时保留 `m_scaleLayoutDirty` 不重建；`TextArea::update()` 字体切换分支（含可见后延迟加载/重试成功）执行完整 `refreshLineHeightFromFont + rebuildLines + m_lastTextForRebuild + updateV/HScrollBar + ensureCursorVisible`，不可见/未就绪保持 dirty；非字体切换路径由 flush 合并一次。附带 `UICornerstone_GetControlScale` 增加 `instance->destroying` 检查；`Panel::resolveChildPercentages` 非法百分比回退日志按组件根弱引用去重。
- 回归：`test_cr_component_instance_scale` 新增隐藏 word-wrap TextArea 多帧 update 保持 dirty/零旧字体重建、可见后延迟 provider 恢复一次完整重建、指标/滚动条/光标/像素与可见一次性缩放一致、destroying 下 Get/Set 返回 0；Debug/Release **154/154**。`test_release_binding_probe` Debug/Release **15/15**；全量回归 **111 OK / 0 FAILED**；validator ctest **66/66**；Release strict PASS。
- 交付哈希：DLL `8ce5fb5461d2930b943209efec3627e669b5d632473a967c2c985d2b31c6f6dc`、validator `d149b21776230abb032b9e1aa56cbeb649ef556932f81d5c1e586527021d140d`、schema `01c47919d90030c67d54ba316260b9e80c430e9b68114c10a905f467de57bafd`、part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`、part-types schema `3123d6efe2b5ef62c83a4250518655131113b54d70c6e224f19dd1465f325eac`、PropertyNames `fef8b853e481045a786a57e9377e02abcdf10630ab49e173cffbdabdbc35067c`（后四项与基线一致，无字段变化）。release 与 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已同步（LICENSE/README/.git 保留）。
- 状态：设计器项保持 open（待 CR16001-CR1 复验后启动联调）；引擎项 **closed**（CR16001-CR1 已修复并重新交付）。

#### 2026-12-20 设计器实现/联调复验通过，CR20261216001 双方 closed（闭环）

- 设计器实现按引擎设计 v1.1 完成：幽灵根按模板根 `D` 建逻辑 rect 并 `SetScale(t×s_d)`（嵌套递归、`SetScale` 同步模板根自有 scale）；`updateComponentGhostRoot`/`tickComponentGhosts` 在实例 `R` 变化时原地更新幽灵根 rect/scale，不重建树；模板根 `D` 编辑后已有实例保持 `R` 并按新 `D` 重算 `s_d`，新放置实例默认 `R=D`；非 `panel` 模板根统一包透明 Panel；角手柄默认锁宽高比、Shift 自由非等比、边手柄单轴、网格吸附保比例与锚定对缘；普通容器保持既有自由 resize、不缩放子控件；导出不新增字段。
- 设计器验证：Debug/Release 重建零警告；auto=2 Debug/Release **885/0**（含 28 项 CR16001 新断言：非 panel 根包装、幽灵 2×/非等比/`t=2`/嵌套/tick 原地更新、模板 D 变化重算与新实例默认 `R=D`、导出无新字段、角手柄等比锁/Shift 自由/边单轴/网格吸附/探针兜底/普通容器不锁）；auto=3（`preview component scale 2x OK`、`preview component template t=2 OK`、`preview nested component scale OK` + `REPORT-OK`）Debug/Release 通过；导出 fixture `selftest_cr16001_scale_export.json` 与 `layouts/main_layout.json` 经交付 validator `--strict` PASS。
- 视觉验证：2026-12-20 用户视觉验证通过；设计器清单 CR20261216001 设计器项 **closed**。
- 引擎侧：CR16001-CR1 返修并重新交付（DLL `8ce5fb5461d2930b943209efec3627e669b5d632473a967c2c985d2b31c6f6dc`、validator `d149b21776230abb032b9e1aa56cbeb649ef556932f81d5c1e586527021d140d`；schema/part-types/part-types schema/PropertyNames 未变；`release/` 与 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已同步一致）；引擎项 **closed**。
- 闭环与归档门禁：设计器项与引擎项均 **closed**，CR20261216001 闭环完成，满足归档条件；2026-12 当前月清单保留为当前月档案。未修改源码、未重新交付、未提交/未推送。

### CR状态

#### 设计器：closed（2026-12-20 用户视觉验证通过；设计器实现/联调复验通过：auto=2 Debug/Release 885/0、auto=3 3 项 + REPORT-OK、导出/主布局 strict PASS、Release 零警告）
#### 引擎：closed（2026-12-16 CR16001-CR1 修复并交付；154/154、全量 111 OK / 0 FAILED、validator 66/66、Release strict PASS；release 与 subModules 哈希一致）

## CR20261220001 C++ Binding Control::SetPtr 返回 void 无法观测 SetPtr 失败/ContextMenu 类型查询

### 现状

设计 21 阶段 1 生成胶水的 C++ 工程 bench 根 context-menu 运行时绑定调用 `Control::SetPtr(...)`，但 C++ Binding `Control::SetPtr` 返回 `void`（`binding/src/Control.cpp` 丢弃 `fnSetPtr` 返回值），生成的 `cs_apply_runtime_bindings` 无法像 C 函数表路径那样观测引擎 `SetPtr` 失败并返回 0。引擎 ContextMenu 控件运行时 `ControlType` 为 `popup`，也无法用 `GetType()` 可靠区分 ContextMenu 与普通 Popup 来做前置校验。

### CR类型：requirement

### 修订记录

#### 2026-12-20 初次提交CR

- 建议/要求：将 C++ Binding `Control::SetPtr` 返回类型改为 `bool` 并透传 C ABI `SetPtr` 返回值（忽略返回值调用方保持源码兼容）；或提供可靠的 ContextMenu 类型/有效性查询接口，供生成胶水校验失败时返回 0。同步 `binding/src`、`DynamicApi` 旧 DLL 缺符号安全（旧 DLL 无对应导出时保持安全降级）与 release 发布头。
- 验收：C++ 生成胶水在 bench 根 `SetPtr("context-menu", menu)` 失败时可观测并返回 0；旧 DLL/旧 binding 调用方兼容；C/C++/DynamicApi/release 回归通过。
- 关联：`Temp/design21_taskD_event_glue.md` §3/§6、`Temp/design21_integration_review.md` §三.7。

### CR状态

#### 设计器：closed（2026-12-21 代码检视/联调复验通过：新头真实引擎探针 12/0、旧 void 头兼容探针 `/W4 /WX` PASS、auto=2 Debug/Release 1223/0、clean C++ 工程 exit 0、构建零警告；CR 双方 closed）
#### 引擎：closed（2026-12-21 引擎实施/自检通过：`Control::SetPtr` 返回 bool 透传 C ABI 结果；Debug/Release binding 探针 23/23、全量 Debug 回归 113 OK / 0 FAILED、release/submodule 已同步、`check_release_headers.py --submodule-root` PASS；设计器联调复验通过，双方 closed）

- 引擎分析/设计/实施记录：`design/CR20261220001_CppBinding_SetPtr_Return_Design.md`（2026-12-21 设计器评审通过后实施/自检完成、设计器联调复验通过；设计器项/引擎项均 closed）。
- 设计器联调/闭环（2026-12-21）：见 `design/CR20261220001_CppBinding_SetPtr_Return_Design.md` §9；设计器 `EventGlue` 新增 `cs_detail_set_ptr_checked`（新 bool 头透传返回值、旧 void 头兼容回退），新头真实探针 12/0、旧头探针 PASS、auto=2 Debug/Release 1223/0、clean C++ 工程 exit 0；设计器项 closed，引擎项 closed，CR 闭环。引擎设计文档首部 CR 状态行已同步。

## CR20261223001 TabControl 缺少 trailingControl 尾部槽

### 现状

TabControl 当前仅提供 `leadingControl` 前置槽（JSON `tabs[].leadingControl` / `TabSetTabLeadingControl` / `TabSetTabLeadingInteractive`），没有尾部槽 `trailingControl` API/JSON 键/属性。设计器代码编辑器需要将文件页签关闭按钮放在页签尾部以符合常见标签页使用习惯；目前设计器侧临时以宿主覆盖按钮配合 `TabGetItemRect` 定位实现（随页签布局同步、点击不误切换页签），但需自行预留标题尾部空间并维护按钮位置，页签溢出/主题变化/多标签复用场景下不如引擎原生槽稳定。

### CR类型：requirement

### 修订记录

#### 2026-12-23 初次提交CR

- 建议/要求：TabControl 增加尾部槽 `trailingControl`（与 leadingControl 对称）：JSON `tabs[].trailingControl`；C ABI/Binding 新增 `TabSetTabTrailingControl` / `TabSetTabTrailingInteractive`（或统一槽接口），页签布局为尾部槽预留宽度，声明式/interactive=1 抑制点击切页，页签重排/删除/标题变化时同步移动；旧 DLL 缺符号安全降级；同步 schema/validator/DynamicApi/release 与文档测试。
- 验收：leading/trailing 同存时顺序为 leading - title - trailing；点击 trailing 不切换页签并可触发槽点击事件；长标题截断、多页签、重排、关闭后其他页签槽位置正确；旧布局与旧 DLL 兼容；三后端/主题/缩放回归。

#### 2026-12-23 引擎设计 v1.1 修订（响应设计器评审，待复核）

- 设计文档：`design/CR20261223001_TabControl_TrailingControl_Design.md` v1.1（待复核，未实施）。
- 阻塞项处理：保持页签自然宽度/不放缩放省略号；新增 Top/Bottom 细长水平滚动条（5 逻辑 px）与 Left/Right 对称垂直滚动条，仅溢出显示、外侧边 padding 内、颜色复用 `tab-hover-background`/`tab-indicator-color`；统一逻辑滚动偏移 `m_tabScroll` 钳制 `[0,maxScroll]`，页签/标题/槽/命中/裁剪及 `TabGetItemRect` 均应用滚动（视觉局部 rect，可部分/全部出视口）；滑块拖动/轨道按视口翻页/滚轮 48 逻辑 px 滚动消费且不切页/不 pressed/不污染焦点；溢出条/槽绘制与命中裁剪到页签条视口；ensure-visible 覆盖点击/键盘/程序化切换/增删/改标题/重排/resize/字号/槽变化，手动滚动不自动拉回；无溢出零布局/视觉差异。
- 非阻塞修订：标题 Tooltip 可用宽在缩放后屏幕坐标扣除 trailing；槽重叠命中固定 leading 优先、单事件最多派发一个槽且无逐事件 warning 歧义；明确 trailing rect 高度/垂直居中、生命周期与拖动清理、边界交互测试/截图。
- 设计器评审已确认 Q1~Q4（auto-width 但溢出滚动在本 CR；旧 DLL 缺符号 Binding false；同控件跨槽调用方责任；关闭按钮语义设计器决定）。状态：设计器/引擎 open，待设计 v1.1 复核通过后实施。

#### 2026-12-23 设计 v1.1 设计器复核通过（无阻塞项；待两条 CR 一并实施）

- 设计器复核意见：`Temp/CR20261223001_设计器评审意见.md` §6 **复核通过（无阻塞项）**，可按设计文档 v1.1 实施；确认 5 项实现口径：轨道点击按一页视口步进；滚动条厚 5 逻辑 px 位于外侧边 padding 不遮挡标题/槽/指示条；轨道复用 `tab-hover-background`/滑块 `tab-indicator-color` 不新增颜色键；滚轮每格 48 逻辑 px、scrollY 优先、正方向向起点/左/上，溢出消费无溢出透传；手动滚动可暂时滚出当前页，下一次点击/键盘/程序化/布局变化 ensure 恢复。
- 非阻塞实施提醒：OS FocusLost 需接入滚动条拖动取消/捕获复位；滚动条 MouseMove 进入条带清 `m_hoveredTab`；拖动中标题/resize 变化处理捕获点；`relayout`/`ensure`/`applyTabScroll` 避免重入并同步槽 rect/滑块/命中；补移出窗口松开/轨道两端/含 X/Y 分量滚轮/缩放+滚动测试。
- 用户要求两条 CR（CR20261223001 与 CR20261223002）均通过评审后再一起实施；当前 CR23001 设计器已复核通过、CR23002 v1.1 待复核；设计器/引擎项保持 open，未实施。

#### 2026-12-23 引擎实施/自检完成（待设计器联调验收）

- 设计文档：`design/CR20261223001_TabControl_TrailingControl_Design.md` v1.1 + §9 实施记录（v1.2 修订记录）；引擎项 closed。
- 实施：`TabControl` trailing 槽（`TabPage::trailingControl/trailingInteractive`、布局顺序 leading→title→trailing、槽 rect/垂直居中/ownScale 只计一次、JSON `tabs[].trailingControl` 默认 interactive=1、非 object 容错跳过）、四方向溢出滚动条（5px 外侧边、轨道/滑块复用 tab 色、滑块拖动/轨道按一页视口步进/滚轮 48px scrollY 优先、溢出消费无溢出透传、不切页/不置 pressed/不改焦点）、`ensure-visible`（点击/键盘/程序化/增删/改标题/重排/resize/字号/槽变化）、槽与标题绘制/命中裁剪到条视口及 Tooltip 候选求交、`TabGetItemRect` 视觉局部矩形、OS FocusLost 取消滚动拖动；C ABI/Binding `TabSetTabTrailingControl/Interactive`（旧 DLL 缺符号 false、无断言校验）；schema/validator/schema negative 与文档/截图/release 同步。
- 验证：新增 `test_cr_tab_trailing` Debug **112/112**；`test_release_binding_probe` **31/31**；validator ctest **68/68**；`test_tabcontrol` 45/45、`test_cr_leading_interactive` 22/22；全量 Debug 回归 `**115 OK / 0 FAILED**（`bash testing_scripts/run_regression.sh`，SDL3 Debug；含 `test_cr_tab_trailing`、`test_cr_focus_ring_source`、`test_release_binding_probe` 31/31、`test_tabcontrol`、`test_cr_leading_interactive`）`；三后端 `三后端 Debug：SDL3 / SFML / raylib 均构建并运行 `test_cr_tab_trailing` **112/112** 与 `test_cr_focus_ring_source` **75/75**（SFML 首帧字体加载较慢，测试在首帧渲染后立即执行检查；raylib 链接仅既有 LNK4098 警告）`；`Release 三后端构建 + `test_release_binding_probe` **31/31**；交付哈希 DLL `b21f8dde…`、validator `5cfc7ec2…`、schema `efb4f63b…`、PropertyNames `419b0b7b…`、`UICornerstone.h` `1e324539…`、`UICornerstone.cpp` `75f9968a…`；`release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已 /MIR 同步（LICENSE/README/.git 保留），`check_release_headers.py --submodule-root` PASS（788 常量）；release validator strict 正例 PASS、negative `bad_tab_trailing_control_type.json` 正确报错 FAIL；文档/手册截图随 release/docs 同步`。
- 文档：`docs/controls/tabcontrol.html`、`docs/appendix/properties.html` / `capi.html` / `binding.html` / `declarative-syntax.html`、`docs/assets/controls/README.md`、`README.md`、`design/API_Mapping_Table.md`；新增 `tabcontrol-trailing.png` / `tabcontrol-overflow.png` 及可复现布局（manual_shots 720×340 实渲染）。

### CR状态

#### 设计器：closed（2026-12-23 引擎交付检视通过（无阻塞项）+ 原生 trailingControl/溢出滚动联调通过：auto=2 Debug/Release 1274/0、auto=4/5/6 66/0/19/0/47/0、auto=1/3 通过、main_layout strict PASS、构建零警告；2026-12-24 检视跟进复验通过）
#### 引擎：closed（2026-12-23 引擎实施/自检完成；2026-12-24 检视跟进修复并复验；设计器联调 closed，双方 closed）

- 引擎分析/设计/实施记录：`design/CR20261223001_TabControl_TrailingControl_Design.md`（2026-12-23 v1.1 设计器复核通过后实施/自检完成；当时设计器项 open / 引擎项 closed，现设计器/引擎双方 closed）。

- 代码检视跟进（2026-12-24）：设计器代码检视通过（无阻塞项）；处理非阻塞观察并回归：TabControl 任意左键 MouseUp 入口统一 `applyPressState(false)`（修复页签 MouseDown 后在 5px 滚动条带/拖动/控件外提前返回路径残留 Pressed），带内 MouseUp 清 `m_hoveredTab=-1`；`setTabLeadingControl/setTabTrailingControl` 同槽重设保留 legacy 复位但跳过重复 `addControl/setContext/create`；`FocusManager::notifyControlFocused` 保留 `byKeyboard` 兼容形参并注明来源由 `setFocused/setFocusByKeyboard` 写入。新增 `test_cr_tab_style_scrollbar` Pressed 复位断言（band 内/控件外）：SDL3/SFML/raylib Debug **87/87**；`test_cr_tab_trailing` 三后端 **112/112**；`test_cr_slot_controls` **79/79**；`test_cr_focus_ring_source` **75/75**；全量 SDL3 Debug 回归 **117 OK / 0 FAILED**（日志 `Temp/regression_review_fix_20261224.log`）；Release 三后端核心 DLL 重编并同步 release/submodule（新 `UICornerstone.dll 58d1c5f2`），`test_release_binding_probe` Debug/Release 31/31，`check_release_headers.py --submodule-root` PASS（788 常量）。 引擎项保持 closed。


## CR20261223002 焦点环按输入来源显示（指针点击不显示，仅键盘导航显示）

### 现状

- 引擎已有 `show-focus-ring`（显示焦点环）与 `focus-ring-always-visible`（默认 `true` 常显）属性，内部已有 `m_focusByKeyboard` 概念，但当前无法可靠区分指针聚焦与键盘导航聚焦。
- `FocusManager::focusControl()` 固定调用 `setFocused(true, true)`，把所有聚焦都视为键盘聚焦；TabControl、ListView、TreeView 等控件的鼠标点击路径调用 `focusControl()`，因此鼠标点击后仍显示焦点环。
- EditBox、Slider 等控件的鼠标点击走 `setFocused(true)`（`byKeyboard=false`），各控件路径不一致。
- 预期交互：鼠标/指针点击聚焦不显示焦点环；键盘导航聚焦（Tab/Shift+Tab、方向键等）显示焦点环；同时保留 `show-focus-ring=false` 强制关闭与显式 `focus-ring-always-visible=true` 常显覆盖能力。

### CR类型：requirement

### 修订记录

#### 2026-12-23 初次提交CR

- 建议/要求：
  1. 在 FocusManager/输入层记录焦点来源（指针 vs 键盘，或统一 `setFocused(true, byKeyboard)` 语义）：鼠标/触摸指针点击聚焦记为 `byKeyboard=false`；Tab/Shift+Tab、方向键等键盘导航聚焦记为 `byKeyboard=true`；程序化聚焦 API 保持源码兼容，必要时提供显式来源参数/接口，并明确默认来源口径。
  2. 默认显示策略：`show-focus-ring=true` 且 `focus-ring-always-visible=false`（建议将默认值由 `true` 调整为 `false`）时，仅键盘来源焦点显示焦点环，指针聚焦不显示；显式 `focus-ring-always-visible=true` 恢复常显（含指针聚焦）；`show-focus-ring=false` 始终不显示（明确二者优先级并写入文档）。
  3. 统一所有可聚焦控件的鼠标/键盘聚焦路径（至少 TabControl/页签、ListView、TreeView、Button、CheckBox、ComboBox、EditBox、Slider、Radio 等），全部按焦点来源驱动焦点环，不再出现部分控件鼠标点击常显、部分控件不显的不一致。
  4. 鼠标点击切换控件/空白/失焦、键盘导航、窗口失焦/恢复、隐藏/禁用/销毁控件时焦点环状态同步；不残留、不闪烁、不在隐藏控件上绘制。
  5. 本 CR 独立于 CR20261223001（TabControl trailingControl）；同步更新属性默认值、用户手册、三后端/主题/缩放/旧布局回归与自动化测试。
- 验收：
  - 默认配置（`show-focus-ring=true`、`focus-ring-always-visible=false`）下：鼠标点击 TabControl 页签/ListView/TreeView 行/Button/CheckBox/ComboBox/EditBox/Slider 等控件不显示焦点环；随后按 Tab/Shift+Tab/方向键导航显示焦点环；键盘聚焦后再鼠标点击隐藏焦点环。
  - `show-focus-ring=false` 时无论鼠标或键盘聚焦均不显示；显式 `focus-ring-always-visible=true` 时鼠标与键盘聚焦均显示常显焦点环；运行期切换两属性即时生效。
  - 既有程序化聚焦调用兼容，焦点环命中/裁剪/滚动/弹窗边界不回归；TabControl 弹层/退出确认 ESC 等键盘路径不受影响。
  - 三后端（SDL3/raylib/SFML 或对应可测后端）、主题、缩放、旧布局与旧 DLL（若涉及新接口）兼容；文档与用户手册同步。

#### 2026-12-23 引擎设计 v1.1 修订（响应设计器评审，待复核）

- 设计器评审意见：`Temp/CR20261223002_设计器评审意见.md`（v1.0 主体方向通过，暂不通过需修订）。
- 设计文档：`design/CR20261223002_FocusRing_InputSource_Design.md` v1.1（2026-12-23 修订，待复核，未实施）。
- 阻塞修订：① 来源改为事件级/分发期派生：仅 `MouseDown`/`FingerDown` 隐藏同窗口/实例实际聚焦的焦点环并置 Pointer；MouseMove/MouseUp/MouseWheel/FingerMove/FingerUp/TextInput/修饰键/普通字符/快捷键为中性；键盘白名单 KeyDown（Tab/Shift+Tab/方向键/Home/End/PageUp/PageDown/Ctrl+Tab/Ctrl+Shift+Tab/Enter/Return/Space）置 Keyboard（含焦点对象不变的内部导航），无持久 last source、不按 Push* 调用时刻判定；② 指针按下传播覆盖 owner + 活动/子视口所有实际持有焦点的 FocusManager，同实例/同窗口范围、跨实例隔离；键盘仅标记实际接收焦点的上下文；③ Q3 不新增 Button/CheckBox/ComboBox（含只读箭头）指针点击焦点转移，指针按下只隐藏旧环，保持焦点归属/点击回调/onFocusLost/IME/提交顺序；④ Q4 保持窗口 FocusLost 清焦点/回调生命周期不变，不保留焦点对象仅隐藏；⑤ `focusControl(ctl)` 固定默认 `byKeyboard=false`，新增显式重载，已聚焦控件刷新来源并核对 `notifyControlFocused`；Q1 键盘白名单、Q2 禁用仅隐藏环、Q5 默认 `focus-ring-always-visible=false` 与优先级确认。
- 状态：设计器/引擎 open，待设计 v1.1 复核；用户要求与 CR20261223001 均通过评审后再一起实施。

#### 2026-12-23 引擎实施/自检完成（待设计器联调验收）

- 设计文档：`design/CR20261223002_FocusRing_InputSource_Design.md` v1.1 + §7 实施记录（v1.2 修订记录）；引擎项 closed。
- 实施：默认 `focus-ring-always-visible=false`（`show-focus-ring=false` 最高，显式 always=true 常显覆盖，否则仅键盘来源显示）；事件级/分发期 `FocusManager::EventDispatchScope`（仅 `MouseDown/FingerDown` 隐藏同窗口/实例 owner+全部子视口实际持有焦点的环且不改焦点/不回调；白名单 KeyDown Tab/方向键/Home/End/PageUp/PageDown/Return/Space/Ctrl+Tab 置键盘含焦点对象不变的内部导航；Move/Up/Wheel/TextInput/字符/修饰/F/KeyUp 中性；无持久 last source）；`focusControl(ctl)` 固定默认 false + 新增 `focusControl(ctl, byKeyboard)` 重载、已聚焦用 `setFocusByKeyboard` 刷新来源不重复 onFocusGained；内部交接（TabControl/ListView/TreeView/EditBox/Slider/NumericUpDown/ColorPicker/Dialog 等）按触发源传参；不新增 Button/CheckBox/ComboBox 指针聚焦；禁用/隐藏仅隐藏环保留焦点对象；窗口 FocusLost 既有清焦点/回调生命周期保持；无新 C ABI/Binding/PropertyNames/schema 键。
- 验证：新增 `test_cr_focus_ring_source` Debug **75/75**；全量 Debug 回归 `**115 OK / 0 FAILED**（`bash testing_scripts/run_regression.sh`，SDL3 Debug；含 `test_cr_tab_trailing`、`test_cr_focus_ring_source`、`test_release_binding_probe` 31/31、`test_tabcontrol`、`test_cr_leading_interactive`）`；三后端 `三后端 Debug：SDL3 / SFML / raylib 均构建并运行 `test_cr_tab_trailing` **112/112** 与 `test_cr_focus_ring_source` **75/75**（SFML 首帧字体加载较慢，测试在首帧渲染后立即执行检查；raylib 链接仅既有 LNK4098 警告）`；`Release 三后端构建 + `test_release_binding_probe` **31/31**；交付哈希 DLL `b21f8dde…`、validator `5cfc7ec2…`、schema `efb4f63b…`、PropertyNames `419b0b7b…`、`UICornerstone.h` `1e324539…`、`UICornerstone.cpp` `75f9968a…`；`release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已 /MIR 同步（LICENSE/README/.git 保留），`check_release_headers.py --submodule-root` PASS（788 常量）；release validator strict 正例 PASS、negative `bad_tab_trailing_control_type.json` 正确报错 FAIL；文档/手册截图随 release/docs 同步`。
- 文档：`docs/focus.html`、`docs/faq.html` Q10、`docs/appendix/properties.html` / `debugging.html`、`docs/advanced/tools.html` / `multiwindow.html`、`README.md`、`design/API_Mapping_Table.md`。

### CR状态

#### 设计器：closed（2026-12-23 引擎交付代码检视通过（无阻塞项）+ 默认按输入来源显示焦点环联调/回归通过：引擎专项 75/75、auto=2 Debug/Release 1274/0、auto=4/5/6 66/0/19/0/47/0、构建零警告）
#### 引擎：closed（2026-12-23 引擎实施/自检完成；设计器联调 closed，双方 closed）

- 引擎分析/设计/实施记录：`design/CR20261223002_FocusRing_InputSource_Design.md`（2026-12-23 v1.1 设计器复核通过后实施/自检完成；当时设计器项 open / 引擎项 closed，现设计器/引擎双方 closed）。

- 代码检视跟进（2026-12-24）：`notifyControlFocused` 兼容形参注释清理；同批修复 TabControl 左键抬起 Pressed 残留并回归（`test_cr_focus_ring_source` 75/75）；Release 核心 DLL 新哈希 `58d1c5f2` 已同步 submodule；引擎项保持 closed。


## CR20261223003 TabControl 取消选中指示条、内缘悬浮滚动条与颜色键硬改名

### 现状

- `CR20261223001` 实现中，TabControl 选中页签仍绘制底部（Top/Bottom）或侧边（Left/Right）3px 选中指示条；溢出滚动条为外侧边 5 逻辑 px、常驻显示。实际视觉观感偏“外侧装饰线”，且指示条与滚动条争夺页签内缘空间。
- 按用户确认的新视觉口径，参考 VS Code 一类现代编辑器：选中页签不再绘制指示条，改用页签背景色（配合 `selected-text`）区分；滚动条移到页签条内侧（贴内容区一侧），默认隐藏，仅在悬停/拖动/滚轮时以悬浮细条出现，命中区宽度保持 5 逻辑 px 不变。
- `tab-indicator-color` 语义已不再对应“选中指示条”，用户明确选择**彻底硬改名、不留兼容别名**；旧 `.csd` 项目由一次性脚本清理旧字段，设计器运行时代码不保留旧键兼容/清理逻辑。

### CR类型：requirement

### 修订记录

#### 2026-12-23 初次提交CR

- 建议/要求：
  1. **取消选中指示条**：移除 TabControl 选中页签的 `kIndicatorH` 指示条绘制（Top/Bottom/Left/Right 全部方向）；选中态由 `tab-selected-background` 背景 + `selected-text` 区分。校准默认/设计器配色并遵循明暗主题方向：暗色主题常态最暗、悬停略亮于常态；亮色主题常态浅灰、悬停略暗于常态；两种主题下选中态视觉权重最高（更强背景/强调色 + 高亮 `selected-text`；若悬停比选中更亮，选中必须有明显色相变化/白字等更强区分，绝不能让悬停未选中比选中更像选中）；`normal/hover/selected` 三者须在像素测试中明确不同。`workspaceTabs` 等设计器宿主可显式配置 `tab-*` 配色并截图验收。
  2. **内缘 5px 悬浮滚动条**：溢出时滚动条位于页签条内缘（贴近内容区一侧）：Top 在页签条下缘、Bottom 在上缘、Left 在右缘、Right 在左缘；厚 5 逻辑 px；沿滚动轴仍从 `padding` 到 `length - padding`；不占布局空间、不遮标题/`leading/trailing` 槽（去掉指示条后外侧 padding 足以留出约 3px 间隙）；轨道继续复用 `tab-hover-background`、滑块使用改名后的颜色键；可保持矩形/胶囊细条（不新增颜色键）。
  3. **默认隐藏 + 悬浮显示**：默认不绘制滚动条；图标/轨道仅在以下情形显示：
     - 指针悬停/进入页签条区域（建议整个页签条 hover 即显示，便于发现；离开页签条后隐藏）；
     - 页签条滚轮滚动时（设置显示状态）；
     - 拖动滑块期间即使指针移出页签条/控件仍保持显示，松开/取消后按指针位置恢复隐藏。
     首版可不做淡入淡出定时器，仅按 hover/drag/wheel 状态显隐（如后续需要可留 600~800ms 停留，但需确定性测试）。
  4. **命中区与交互不变**：滚动条命中带宽仍为 5 逻辑 px（不扩大到 10~12px）；默认隐藏只影响绘制，不改变命中带/事件优先级；沿用滑块拖动、轨道按一页视口步进、页签条滚轮 48 逻辑 px/格（scrollY 优先）、溢出消费/无溢出透传、不切页/不置 pressed/不改焦点、ensure-visible、`TabGetItemRect` 视觉矩形语义；隐藏状态下进入命中带的悬停/按下同样按原优先级处理。
  5. **颜色键硬改名**：`tab-indicator-color` 硬改名 `tab-scrollbar-thumb-color`（`PropertyNames::kTabIndicatorColor` 移除并由 `kTabScrollbarThumbColor` 取代）；schema/validator/LayoutParser/属性默认/文档/截图/release/submodule 全链同步；不留旧键别名，旧键在 strict schema（`additionalProperties:false`）下明确报未知属性；使用新键的 C++/C 代码按新头编译。
  6. **旧 `.csd` 迁移策略**：设计器/引擎运行时代码不内置 `tab-indicator-color` 兼容或自动清理；引擎完成后由设计器侧一次性脚本扫描现有 `.csd`（及工程内旧派生布局）删除 `tab-indicator-color` 字段，不迁移其旧颜色值；历史文件下次打开/保存/导出只使用新键或默认色。
  7. **测试/文档**：新增/更新专项覆盖：无选中指示条像素、选中/常态/悬停背景区分、默认隐藏像素、hover/wheel/drag 显示与离开隐藏、移出控件拖动持续显示、内缘四方向坐标/裁剪/缩放、5px 命中带不变、槽/标题/关闭按钮不回归、旧键 strict 负例/新键正例、三后端/主题/缩放/截图与用户手册同步。
- 设计器侧影响（后续联调）：`CanvasPane` 属性面板/模型配色键切到 `kTabScrollbarThumbColor` 且属性标签改为滚动条滑块色；`layouts/main_layout.json`/主题配色校准与 `auto=2` 回归；交付后同步 `subModules/UICornerstone` 并跑全量回归与 strict。
- 状态：设计器侧保持 open，待引擎设计/实施交付后联调；引擎项 open。未修改引擎文件，未提交/推送。

#### 2026-12-23 引擎设计 v1.0 交付与设计器评审通过（无阻塞项）

- 引擎已输出设计文档 `D:/GitSpace/UIControls/design/CR20261223003_TabControl_SelectedStyle_OverlayScrollbar_Rename_Design.md` v1.0（待设计器/用户评审；未实施、未修改源码/schema/用户手册/release）；已同步引擎镜像清单 `requirements/UICornerstone_配合修改清单_2026-12.md`（设计器/引擎 open）及引擎 `design/guidelines/history.md`。
- 设计器只读评审：`Temp/CR20261223003_设计器评审意见.md`，结论 **通过（无阻塞项）**。确认 §7 六项：①暗色默认 `#25252A/#2F3038/#3D4050` + `selected-text #EBEBEB` + `tab-scrollbar-thumb-color #007ACC`，亮色参考 `#E8ECF2/#D6DDE7/#1677FF` + 白字（引擎不自动亮暗切换）；②确定性显隐 `visible = hasScrollBar && (m_tabBarHovered || m_scrollDragging)`、整个页签条 hover 显示/离开隐藏、滚轮置显示、拖动移出保持、MouseUp 位置判定、取消复位；隐藏仅跳过绘制，5 逻辑 px 内缘命中带与优先级保持不变；③首版直角矩形 5px 细条，不做胶囊/圆角；④`selected-text` 保持 `#EBEBEB`；⑤活跃代码/schema/文档/布局/测试/release/submodule 零旧键，历史 CR/需求/设计记录保留废弃追溯引文；⑥设计器主题拆分 `--ds-tab-hover`/`--ds-tab-selected` 并修正 `tab-control:hover` 覆盖项，联调截图校准。
- 设计器侧非阻塞实现注意：隐藏带内点击仍优先于页签需文档明确；拖动/取消/hover 状态在 `MouseMove`/`MouseLeave`/`onMouseLeave`/`relayout` 全部复位且拖动移出保持显示；实现时搜索活跃树确认旧键仅留在历史记录/迁移脚本；一次性迁移脚本待引擎交付后对旧 `.csd`/派生布局执行。
- 设计器项保持 open，待引擎设计/实施交付后按新键/新配色联调并跑全量回归；引擎项 open；未修改引擎文件，未提交/推送。

#### 2026-12-23 引擎实施/自检与发布同步完成（待设计器联调验收）

- 设计文档：`design/CR20261223003_TabControl_SelectedStyle_OverlayScrollbar_Rename_Design.md`（v1.1，含 §9 实施记录）；引擎项 closed / 设计器项 open。
- 实施：删除 `kIndicatorH` 与四方向 3 逻辑 px 选中指示条绘制，选中态仅由 `tab-selected-background` + `selected-text` 表达（选中页签 hover 时选中优先）；暗色默认 `tab-background #25252A` / `tab-hover-background #2F3038` / `tab-selected-background #3D4050` / `selected-text #EBEBEB` / `tab-scrollbar-thumb-color #007ACC`，亮色参考 `#E8ECF2` / `#D6DDE7` / `#1677FF` + 白字仅文档/主题参考（引擎不自动切换亮暗）。滚动条移至页签条内缘（Top 下缘 / Bottom 上缘 / Left 右缘 / Right 左缘）5 逻辑 px 直角细条，沿轴 `padding..length-padding`，不占布局、与标题/槽留约 3 逻辑 px 间隙，bar 视口裁剪与缩放映射；显隐 `isScrollBarVisible() = hasScrollBar() && (m_tabBarHovered || m_scrollDragging)`，整个页签条 hover / 页签条滚轮 / 拖动滑块即显示，离开/`MouseLeave`/`onMouseLeave`/取消（FocusLost/隐藏/禁用/relayout）隐藏并复位，拖动移出页签条/控件保持显示、MouseUp 按位置判定，无定时器；命中带宽仍 5 逻辑 px，隐藏仅跳过绘制、命中带与事件优先级/拖动/轨道翻页/滚轮 48 逻辑 px/ensure-visible/`TabGetItemRect`/裁剪语义不变（隐藏时内缘 5px 带仍优先于页签/槽）。`PropertyNames` 删除旧常量并新增 `kTabScrollbarThumbColor`（`tab-scrollbar-thumb-color`），`LayoutParser`/属性默认/绘制/主题全链切换新键，无别名/运行时兼容/自动清理；顺带补齐 `ControlBase::getStringProperty("control-type")` 缺失的 Shape/ListView/StatusBar/TabControl 映射，使 CSS 主题选择器 `tab-control` 正确匹配并验证新键主题覆盖。schema 删除旧键、新增新键并更新 tab 三态/selected-text x-default；validator 注册旧键 strict 负例；布局/示例/测试/截图/用户手册/附录/README/API_Mapping_Table 全链更新，新增 `_mouseMove` 真实事件截图探针与暗/亮配色/左缘溢出截图；历史设计/需求仅保留已废弃键追溯说明，活跃交付面（含 submodule）零旧键。
- 验证：`test_cr_tab_style_scrollbar` 新增 SDL3/SFML/raylib Debug 均 **82/82**；`test_cr_tab_trailing` 三后端 Debug 均 **112/112**；`tools` ctest **69/69**（旧键负例正确 FAIL）；全量 SDL3 Debug 回归 **117 OK / 0 FAILED**（`Temp/regression_cr23003.log`）；Release 三后端 + `test_release_binding_probe` **Debug/Release 31/31**；发布产物哈希 `UICornerstone.dll 7064a1d0`、`validate_layout.exe bc64cb0b`、`schema d140eb21`、`PropertyNames.h 9f0cb784`、`UICornerstone.h 1e324539`；`check_release_headers.py --submodule-root` PASS（788 常量）；release validator strict 正例 PASS/旧键负例 FAIL；`release/` 已 /MIR 同步 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`），活跃交付面零旧键；用户手册/附录/README/截图/schema 全链刷新。

### CR状态

#### 设计器：closed（2026-12-23 引擎交付检视通过（无阻塞项）+ 设计器新键/主题三态/一次性旧 .csd 清理联调通过：auto=2 Debug/Release 1277/0、auto=4/5/6 66/0/19/0/47/0、auto=1/3 通过、strict PASS、构建零警告）
#### 引擎：closed（2026-12-23 引擎实施/自检与发布同步完成；设计器联调 closed，双方 closed）

- 引擎分析/设计/实施记录：`design/CR20261223003_TabControl_SelectedStyle_OverlayScrollbar_Rename_Design.md`（2026-12-23 v1.1 设计器复核通过后实施/自检/发布同步完成；当时设计器项 open / 引擎项 closed，现设计器/引擎双方 closed）。

- 代码检视跟进（2026-12-24）：设计器代码检视通过（无阻塞项）；处理非阻塞观察并回归：TabControl 任意左键 MouseUp 入口统一 `applyPressState(false)`（修复页签 MouseDown 后在 5px 滚动条带/拖动/控件外提前返回路径残留 Pressed），带内 MouseUp 清 `m_hoveredTab=-1`；`setTabLeadingControl/setTabTrailingControl` 同槽重设保留 legacy 复位但跳过重复 `addControl/setContext/create`；`FocusManager::notifyControlFocused` 保留 `byKeyboard` 兼容形参并注明来源由 `setFocused/setFocusByKeyboard` 写入。新增 `test_cr_tab_style_scrollbar` Pressed 复位断言（band 内/控件外）：SDL3/SFML/raylib Debug **87/87**；`test_cr_tab_trailing` 三后端 **112/112**；`test_cr_slot_controls` **79/79**；`test_cr_focus_ring_source` **75/75**；全量 SDL3 Debug 回归 **117 OK / 0 FAILED**（日志 `Temp/regression_review_fix_20261224.log`）；Release 三后端核心 DLL 重编并同步 release/submodule（新 `UICornerstone.dll 58d1c5f2`），`test_release_binding_probe` Debug/Release 31/31，`check_release_headers.py --submodule-root` PASS（788 常量）。 引擎项保持 closed；设计文档/文档自检同步（`TabControl_Design.md` v4.1、历史示意标注、submodule docs README 同步）。

## CR20261224001 阶段 3 `code-editor` 专项（独立代码编辑器控件/高亮样式/行号/可加载样式定义）

### 现状

- 设计 21 阶段 1/2 已完成工程模式、源码分离与多文件纯文本编辑；阶段 3 需要 C/C++ 语法高亮、行号 gutter/当前行等代码编辑能力，现有 `TextArea` 仅单色文本/无 token 样式/无 gutter，且全量 `rebuildLines()` 行缓存/无增量性能。
- 设计器请求：`Temp/21_阶段3_code-editor_引擎CR需求与设计评审请求.md`（2026-12-21）；引擎评审意见：`design/21_阶段3_code-editor_引擎CR需求与设计评审意见.md`（通过无阻塞项）；设计器确认回复：`Temp/21_阶段3_code-editor_设计器评审回复.md`（2026-12-24，§5 七项确认）。
- 用户补充（2026-12-24）：建议 `code-editor` 做成可加载样式定义，便于适配不同编程语言。

### CR类型：requirement

### 修订记录

#### 2026-12-24 引擎设计 v1.0 初稿（待设计器与用户评审；未实施）

- 设计文档：`design/CR20261224001_CodeEditor_Design.md` v1.0（2026-12-24 初稿，待设计器与用户评审；未实施）。建议 CR 编号 `CR20261224001`（设计器月度清单登记待同步）。
- 方案：新增独立控件类型 `code-editor`（`ControlType::CodeEditor`），对外独立 schema/属性/语义，内部优先受控继承 `CodeEditor : public TextArea` 复用多行输入/选区/剪贴板/IME/滚动/字体/缩放（TextArea 仅增加受保护 virtual 钩子，默认行为零变化；若侵入过大退为抽取 `TextEditBase` 平级复用）；支持按字节区间前景色 token 样式、行号 gutter/当前行高亮/固定不换行、`show-line-numbers` 默认 true、当前行仅聚焦且可见显示、暗色默认配色（背景 `#171B22`/文字 `#DCE5F2`/边框 `#3C4655`；gutter `#1B1F27`/`#9AA7B8`/边线 `#3C4655`；当前行 `#212B3A`；选区 `#2A4A7A`）；**可加载命名样式定义 JSON（v1 foreground，最多 1024/1MiB，按名引用/重载换语言或主题）+ 直接 RGBA span fallback**；文本变更/`setText` 清空 span 且样式不触发 `text-changed`、不改选区/光标/滚动/IME/焦点；只读全入口（顺带修复 `EditBox` Del 分支漏检 `m_readOnly`）；`code-editor` 作为 part-types 叶目标（静态字段，不包含运行期 span/样式定义）；全链 ControlType/PropertyNames/ControlBase control-type/Theme 选择器/LayoutParser/schema/validator/C ABI `CreateCodeEditor`/`CodeEditorLoadStyleDefs`/`CodeEditorSetStyleSpans`/Binding/DynamicApi 旧 DLL 降级/release/文档/截图。
- 性能：2MB/约2万行/8KB单行/20万原始 token（合并后数万 span）样本；行长度+Fenwick/宽度缓存/有序 span 二分/可视区绘制；确定性计数（layoutRebuildCount/measuredLineWidthCount/visibleStyleLookupCount/styleNormalizeCount/styleDefLoadCount）+ 参考机日志；不设低于 2MB 的引擎硬上限。
- 范围边界：首批不含撤销重做、Tab 缩进、自动缩进、括号匹配/自动闭合、查找替换、背景/粗斜体样式、IME 候选窗/preedit、引擎内置语言词法/配色表、BOM/CRLF 规范化（设计器缓冲层）。
- 待评审确认 §9 六项（属性名/默认值、selection-background、可加载样式定义 JSON/span 契约、样式文本变更策略、part-types 字段、性能计数口径、C ABI 命名/struct）。
- 验证：本 CR 仅输出设计稿，未修改源码/schema/测试/release/submodule；未提交/推送。

#### 2026-12-24 引擎设计 v1.1 性能评估增补（待设计器与用户评审；未实施）

- 设计文档 `design/CR20261224001_CodeEditor_Design.md` 升 v1.1：新增/扩充 §6.1 性能评估（主样本 2MB/约2万行/8KB单行/约20万原始 token 合并数万 span + 200KB基线/8KB长行/UTF-8样本；确定性生成器与 `testing_scripts/code_editor_bench.cpp` Release 基准、环境/统计口径/报告 `design/test-reports/CR20261224001_CodeEditor_Perf.md`；`test_cr_code_editor` 确定性计数硬门禁 `layoutRebuildCount/lineIndexTouchedLines/measuredLineWidthCount/styleNormalizeCount/styleSortCount/styleSpanStored/styleDefLoadCount/visibleLineDrawCount/visibleStyleSpanVisited/styleLookupBinaryCount/textCopyCount/textChangedEventCount`；Release 参考验收目标：setText ≤50ms、单行编辑 ≤5ms、SetStyleSpans 5万有序 ≤16.7ms、LoadStyleDefs 1MiB/1024 ≤50ms、draw ≤16.7ms、scroll avg ≤16.7ms、8KB横向滚动 ≤16.7ms、缩放2x≤33.3ms、辅助内存 ≤12MiB、现有 TextArea 同环境基线对照；超目标优化/复测/评审后更新预算）；§9 第5项同步要求确认性能验收口径。
- 本增补不改变 CR 状态（设计器/引擎 open，设计待评审），未修改源码/schema/release，未提交/推送。

#### 2026-12-24 引擎设计 v1.2 性能缓存预案补充（待评审；未实施）

- 设计文档 `design/CR20261224001_CodeEditor_Design.md` 升 v1.2：新增 §6.1.6「后端文本对象缓存预案（性能不达标时启用）」——若参考机 Release 基准未达 §6.1.4 目标（绘制/滚动/长行/2×缩放帧时间，且排除布局/测量/样式扫描原因）或文本对象创建占主导，则启用**可视行/run 级 `TextRenderer::createText` 持久对象缓存**（绘制经 `drawText(void*)` 控制复用，避免 SDL3 每帧 `TTF_CreateText/Destroy`；key 含 font/量化字号/文本/样式切分版本；编辑/样式/字体/字号/缩放/主题字体/销毁失效、不可见 LRU 回收、上限具名常量、不得整文件/整屏 Texture 缓存）；新增确定性计数 `backendTextCreateCount/backendTextDestroyCount/backendTextCacheEntries` 验收（预热后静态 60 帧创建 0、可视区滚入按需、编辑/样式/字体/缩放失效未影响行不重建、隐藏/销毁匹配清理），三后端像素/功能/内存复测。§8 风险表、§9 第5项同步。
- 本增补不改变 CR 状态（设计器/引擎 open，待评审），未修改源码/schema/release，未提交/推送。

#### 2026-12-24 设计器评审通过（无阻塞项）与设计 v1.3 非阻塞澄清（待实施）

- 设计器评审：`Temp/CR20261224001_设计器评审意见.md` **通过（无阻塞项）**，同意按 v1.2 架构进入实现；§9 六项确认（属性名/默认值与 `selection-background #2A4A7A`、gutter 0/48/8/1、默认等宽字体 maplemono-nf-cn-regular/16/行高 auto 初始约20、设计器集成显式 `line-height=22`、可加载样式定义 v1 JSON 与命名/RGBA 双模式、文本变更清空 span/未知 styleName 原子失败、part-types 叶目标字段不含 margin/alignment、性能评估与 §6.1.6 缓存预案、C ABI `UICornerstone_CreateCodeEditor`/`CodeEditorLoadStyleDefs`/`CodeEditorSetStyleSpans`/`UICodeEditorStyleSpan` 无独立 Clear）；设计 21 升 v1.12、design/05 升 v3.190。
- 引擎设计升 v1.3：合入六项非阻塞澄清（命名 span 始终保存/回退 foreground、styleName 空直接 foreground/alpha=0 透明；selection-background 修正为强于当前行/覆盖当前行且不覆盖 gutter；§6.1.6 去掉 ≥20% 豁免并增加 C++ 测试强制开关；textCopyCount 仅计引擎内部整文本复制与懒行宽横向滚动最大宽度语义/测试；统一 `UICornerstone_` 前缀与运行时样式定义不进布局 schema/part-types；默认行高 auto/初始约20 与设计器显式22/亮暗主题不自动切换）；§9 追加评审确认闭合记录。
- 状态：设计器 open（设计评审通过，待引擎实施后联调）；引擎 open（设计 v1.3 通过评审，待实施）；未修改源码/schema/测试/release，未提交/推送。


#### 2026-12-24 引擎实施/自检/基准/发布同步（设计 v1.4；待设计器联调）

- 实施（方案 A 受控继承 `CodeEditor : TextArea` + protected virtual 钩子，`EditBox` Del 只读修复与 setText/setFont/setFontSize 虚拟化）：新增 `include/CodeEditor.h`、`src/CodeEditor.cpp`；分块行索引+块内宽度缓存、懒行宽/gutter 宽度刷新、有序/乱序 span 规范化（后写覆盖/UTF-8 码点扩展/clamp/合并）、可加载样式定义 v1 JSON（1MiB/1024/仅 foreground/原子失败/重载保留 span）、暗色默认与全部属性键分发、只读全入口/IME/剪贴板/焦点/缩放/主题 `code-editor` 类别等宽回退与显式值主题保护、可视区绘制（当前行仅聚焦可见、选区覆盖当前行不覆盖 gutter、gutter 固定/右对齐行号/边线、长行 ASCII 可视段切片）、后端文本对象缓存（可视行/run `TextRenderer::createText` LRU 512 + 确定性计数 + C++ 测试开关，默认开）。
- 全链：ControlType/PropertyNames/ControlBase/Theme/ThemeStyle/LayoutParser（parseCodeEditor）/schema `$defs/code-editor`/part-types `code-editor` 叶目标/`tools/validate_layout.cpp` 已知类型/`tools/LayoutValidator.cpp` 补 minimum/maximum；C ABI `CreateCodeEditor`/`CodeEditorLoadStyleDefs`/`CodeEditorSetStyleSpans`/`UICodeEditorStyleSpan`；Binding `CreateCodeEditor`/`CodeEditorLoadStyleDefs`/`CodeEditorSetStyleSpans`/`CodeEditorStyleSpan`；DynamicApi 3 函数与旧 DLL 缺符号安全；文档 `docs/controls/code-editor.html`、appendix、README、API_Mapping_Table、docs/assets/controls README + `manual_shots` `_codeEditorDefs/_codeEditorSpans/_codeEditorSelect` + 5 张可复现截图。
- 验证：`test_cr_code_editor` 三后端 Debug/Release **159/159**（SDL3/SFML/raylib）；validator ctest **73/73**（4 个 code-editor 负例：word-wrap/负 gutter/placeholder/非法颜色）+ `layouts/cr_code_editor.json` 正例 strict PASS；`test_release_binding_probe` Debug/Release 通过；全量 SDL3 Debug 回归 118 项 0 FAILED（117 既有 + code-editor）；Release 三后端 DLL/Release validator 构建并同步 `release/`（含 docs/binding/tools/schema/头；最终 `UICornerstone.dll` SHA256 `13e89a730f07f3953276d0fab58b04e061cff798d70cda528902abd61387fa5b`），`check_release_headers.py --submodule-root` PASS（801 常量），release/submodule 同步保留 `.git`/`LICENSE`/`README.md`。

#### 2026-12-24 设计器代码检视通过（无阻塞项）与非阻塞项返修

- 设计器检视意见 `Temp/CR20261224001_引擎代码检视意见.md`：**通过（无阻塞项）**，确认设计 v1.4 与实现/交付一致，可启动阶段 3 联调；核对 release/submodule 287 文件一致、DLL/schema/PropertyNames 哈希、独立复跑 159/159、全量 118 OK、validator 73/73、binding probe 40/40、Release strict 正负例与性能报告。
- 非阻塞观察处理：`CodeEditor::ceDrawGutter` 背景/边线由 `drawRect.height` 改为裁剪到文本视口 `[textTopPx, textBottomPx]`（`viewHeightPx`，不含上下 margin/横向滚动条）；新增 margin=6px 像素测试（顶部 margin 显示编辑区背景、视口内 gutter 背景）；重新生成 5 张手册截图。
- 返修验证：`test_cr_code_editor` 三后端 Debug/Release **161/161**（SDL3/SFML/raylib）；release/submodule 287 发布文件逐一哈希一致；`check_release_headers.py --submodule-root` PASS（801 常量）；`release/UICornerstone.dll` SHA256 `cb79b6020e2eef74bb0b3fa1e657a999f9f0e683d0fb0ec1f954db5e5752d22c`；设计升 v1.5。引擎项保持 closed，设计器项 open（待联调）。
- 性能基准（Release 参考机 `design/test-reports/CR20261224001_CodeEditor_Perf.md`，2MiB/20k 行/8KB 长行/50k span，最终运行）：setText 中位 2.48ms/p95 3.00ms（touched=20000, measuredWidth=0, copy=1）；单行输入 0.06/0.18ms、退格 0.38/1.39ms（layoutRebuild=0, touched=1）；有序 50k span 2.64/3.45ms（sort=0）；乱序重叠 23.56/28.16ms（sort=1）；LoadStyleDefs 近 1MiB/1024 15.92/23.26ms；默认缓存开：绘制中位 10.08ms/p95 13.32ms（visibleLines=32/帧, visited=90/帧, creates=0, entries=218）、滚动 avg 11.25/p95 14.69ms（layoutRebuild=0, measuredWidth=98=新进入可视行数）、8KB 长行 2.83/9.60ms（measuredWidth=0）、缩放 1.5x/2x 10.72/16.93（p95 边界抖动，median/avg 达标）与 11.01/14.29ms；缓存关对照绘制 8.52/12.48ms、滚动 avg 14.93/p95 20.00ms（多轮偶超 avg）；内存增量 6.16MiB（结构估算≈3.8MiB）；多轮基准显示默认开路径 p95/avg 更稳定，缓存默认开启（测试开关可强制关），两路径功能/计数/三后端像素通过；基线 TextArea 全量 rebuildLines 13.93ms（未含其 updateHScrollBar 逐行全量测量）。
- 文档/设计同步：`design/CR20261224001_CodeEditor_Design.md` 升 v1.4（§10 实施/测试/基准记录）；`design/guidelines/history.md` 追加；README 测试清单/控件事项更新；未提交/推送（用户未指示）。设计器集成/联调项仍 open；引擎项 closed。

#### 2026-12-25 设计器阶段 3 联调闭环与最终复核（§7 通过，CR 双方 closed）

- 设计器阶段 3 联调闭环（设计器项 closed）：新增 `Designer/CodeSyntax` 词法高亮 + 可加载 `cpp-dark` 样式定义 v1；原生 `CreateCodeEditor`、`CodeEditorLoadStyleDefs`/`CodeEditorSetStyleSpans`、`code-editor` 暗色主题选择器接入；`auto=2` Debug/Release **1286/0**、`auto=1/3` 通过、`auto=4/5/6` 66/0、19/0、47/0，`main_layout.json --strict` PASS、构建零警告；设计 21 v1.13、design/05 v3.191；详见 `Temp/CR20261224001_设计器联调报告.md`。
- 设计器最终复核 `Temp/CR20261224001_引擎代码检视意见.md` §7：C4804 已清除（`spec->propertyMap` 布尔直判，重编无警告）；设计器独立复跑最新 SDL3 Debug/Release `test_cr_code_editor` 均 **161/0**；返修后全量 SDL3 Debug 回归 **118 条 ok / 0 FAILED**（含 `ok test_cr_code_editor.exe (pass=161 rc=0)`）；交付 `UICornerstone.dll` `cb79b6020e2eef74bb0b3fa1e657a999f9f0e683d0fb0ec1f954db5e5752d22c` 在 release/submodule/设计器 build Debug+Release 一致，287 发布文件零差异，`check_release_headers.py --submodule-root` PASS（801）；§6 两项非阻塞备注全部关闭，复核通过（无阻塞项）。
- CR20261224001：设计器项 closed、引擎项 closed；满足归档门禁。设计器侧镜像清单另增 `CR20261224002`（resize/主题重应用回放显式 `text-content` 清空 CodeEditor span；设计器临时规避 closed，引擎项 open），见下节。

#### 2026-12-26 测试/性能报告归档整理（设计 v1.11）

- 新增 `design/test-reports/` 子目录（含 README 清单/命名与归档约定），将本 CR 性能基准报告从 Temp 迁入 `design/test-reports/CR20261224001_CodeEditor_Perf.md`（并同步迁入 CR20261225001 报告）；报告数据不变，补归档位置/结论段、澄清基准工具原始输出 Temp/正式归档路径；README/设计/requirements/history 引用同步更新（原 Temp 报告路径引用清零）；无源码/测试/发布/用户手册/schema/PropertyNames 改动；未提交/推送，待后续随批次归档提交。
- 报告内容/数值与设计 §10.3、原记录一致；引擎项保持 closed，当时设计文档为 v1.11；现行设计为 v1.12（见下）。

#### 2026-12-26 CR 状态同步（设计 v1.12）

- 设计文档升 v1.12：新增 §10.10 记录 CR20261225001 设计器 2026-12-26 联调闭环（集成 DLL `23b9588f…`、移除临时规避、auto=2 1367/0、双方 closed），状态/CR 行/§10.8 引用同步更新；约束行由“设计稿尚未实施”改为已实施并双方 closed，与现行状态一致。
- 引擎镜像 40 条 2026-12 CR 设计器项/引擎项均 closed（同步 CR20261223001/23002/23003 与 CR20261224002 设计器最新状态）；引擎状态版本更新为设计 v1.12；无源码/测试/发布/用户手册/报告数据改动，未提交/推送。

### CR状态

#### 设计器：closed（2026-12-24 阶段 3 联调闭环 auto=2 1286/0、auto=1/3 通过、auto=4/5/6 66/0/19/0/47/0、main_layout strict PASS；2026-12-25 检视返修/收尾复核 §6/§7 通过，非阻塞备注全部关闭）
#### 引擎：closed（设计 v1.12；2026-12-24 实施/自检/性能基准/发布同步/检视返修，2026-12-25 v1.7 闭环/全量 118 OK；2026-12-26 报告归档整理与 CR 状态同步使设计累计至 v1.12；引擎项 closed）

## CR20261224002 resize/主题重应用回放显式 text-content 导致 CodeEditor 样式 span 丢失

### 现状（同步自设计器 2026-12-24 月度清单镜像；设计器只读来源）

- 阶段 3 联调后复现：调整主窗口大小后语法着色变单色，切换 Tab 后恢复；根因：`UICornerstone_SetString` 将 `text-content` 记录入 `ThemeRuntime::m_explicit[ctl]`，resize 触发响应式主题重应用 `replayExplicit` 回放 `text-content` → `CodeEditor::setText(value)` 无条件清空 `m_styleSpans`，且旧文本回放可能覆盖用户键盘编辑后的文本。
- 设计器临时规避（closed）：记录程序文本后的显式脏标记，resize/主题重载前 `PrepareThemeReapply` 按需 `ClearThemeOverrides`；`CodeEditor::Tick` 恢复关闭按钮无边框；像素探针/auto=2 1290/0 等验证通过。

### CR类型：bug

### 修订记录

#### 2026-12-24 阶段 3 联调发现（设计器规避完成/引擎待修复）

- 建议引擎修复：主题显式属性采集/回放不应把 `text-content` 当作可主题覆盖/回放属性（`UICornerstone_SetString` 对 `text-content` 不记录或 `replayExplicit` 跳过文本属性）；`CodeEditor::setText` 同值可避免清空 span，但不得掩盖旧值回放。
- 请补回归：加载主题后窗口 resize、`RefreshResponsiveTheme`/`ApplyTheme`、响应式媒体切换不改变 code-editor 当前文本/选区/光标、不清空样式 span；键盘编辑后主题重应用文本不回退；C++/三后端/绑定探针覆盖；同步设计 §4.2/§4.3/§6 与发布说明。
- 设计器规避验证：`Temp/codeeditor_probe` 主题重应用/真实窗口 resize 像素捕获保留高亮；`auto=2` 增加响应式主题刷新前清理断言与 JSON 编辑器主题刷新断言；详见 `Temp/CR20261224002_resize着色修复与JSON语法着色报告.md`。
- 状态：设计器项 closed（临时规避联调通过）；引擎项 open（待按协作流程分析/设计评审后修复交付）。

#### 2026-12-25 引擎设计 v1.0 初稿（待设计器与用户评审；未实施）

- 设计文档：`design/CR20261224002_ThemeExplicit_TextContent_Design.md` v1.0（2026-12-25 初稿，待评审；未实施）。
- 根因分析：`kText`（文字色）与 `kTextContent`（文本内容）共用属性串 `"text"`；`UICornerstone_SetString` 把文本内容记入 `ThemeRuntime::m_explicit[ctl]["text"]`；resize/`SetViewport`/`RefreshResponsiveTheme`/`ApplyTheme`/variant/classes 触发 `applyThemeAllRoots` → `replayExplicit`，内容串按非颜色字符串回放 `setStringProperty("text", old)` → `CodeEditor::setText` 清空 `m_styleSpans`、重置光标/选区并可能把用户编辑文本回退旧值；同键也会覆盖 `SetColor("text")` 显式文字色；`captureExplicitFromJson` 顶层 `text` 颜色直扫还会把形似颜色的内容误采为文字色；EditBox/TextArea/ComboBox/ProgressBar 同源受影响。
- 方案（方案 A，推荐）：`ThemeRuntime::recordExplicitString` 集中排除 `PropertyNames::kTextContent`（覆盖 C ABI/Binding/EmbeddedConfig 等全部来源，`recordExplicitColor` 不受影响）；`captureExplicitFromJson` 移除顶层 `"text"` 颜色直扫（保留 `colors.text` 扫描）；`replayExplicit` 对 `"text"` 仅当可解析为颜色时按文字色回放、非颜色内容直接跳过（防御性）；`CodeEditor::setText`/控件/布局解析器/公开 API/schema/ABI 不改。主题重应用后保持当前文本、CodeEditor span/选区/光标/滚动/焦点、不触发 `text-changed`、不重建行索引/不清后端文本缓存；显式文字色及 `content-padding`/`font`/`font-style` 等显式覆盖保持。
- 测试/文档计划：新增 `test/test_cr_theme_explicit_text`（CodeEditor/resize/ApplyTheme/RefreshResponsiveTheme/媒体切换/用户编辑不回退/布局颜色形内容碰撞/显式文字色保护/EditBox/TextArea/ComboBox/ProgressBar/非文本显式覆盖/防御性注入/`setText` 契约/C ABI-Binding 探针；三后端 Debug/Release + 全量回归），扩展 `test_release_binding_probe`；更新 `docs/controls/code-editor.html`、`docs/theme.html`、`docs/appendix/properties.html` 及 CR20261224001 设计交叉引用；无视觉变化不新增/重拍截图。
- 待评审确认：①范围仅 `kTextContent` 不扩展到 caption/placeholder/items 等；②replay 颜色/内容防御；③保持 `CodeEditor::setText` 程序化清 span 契约（不做同值保留捷径）；④设计器交付后移除/缩窄临时规避并复验；⑤文档范围。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（引擎设计 v1.0 待设计器与用户评审）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 设计器评审通过（无阻塞项）与设计 v1.1 非阻塞澄清（待用户确认；未实施）

- 设计器只读评审 `Temp/CR20261224002_设计器评审意见.md`：**通过（无阻塞项）**，确认 v1.0 根因准确（`kText`/`kTextContent` 共用 `"text"`、`UICornerstone_SetString`→`recordExplicitString` 记录内容、`captureExplicitFromJson` 顶层 `text` 误采、`replayExplicit` 回放触发 `setText` 清 span/重置状态/回退用户编辑，CodeEditor/EditBox/TextArea/ComboBox/ProgressBar 同源）、方案 A 合理且最小；确认 5 项待确认事项：①仅治理 `kTextContent`；②`replayExplicit` 颜色/内容防御；③保持 `CodeEditor::setText` 程序化清 span 契约；④引擎交付后设计器移除/缩窄正文 `text-content` 清理路径并复验，但保留 `CodeEditor::Tick` 关闭按钮恢复（不属本 CR）；⑤同步 `code-editor.html`/`theme.html`/`appendix/properties.html` 及 CR20261224001 设计交叉引用，无视觉变化不重拍截图。
- 设计非阻塞建议吸收（设计升 v1.1）：`recordExplicitString` 使用精确 `strcmp(prop, PropertyNames::kTextContent)==0` 并加注释；`captureExplicitFromJson` 的 `direct[]`/`directProp[]` 删除 `text` 时保持等长对齐；T8 补 `recordExplicitString("text", "#FF0000")` 被拦截断言、注入辅助仅 C++ 内部可见；T1/T2 计数断言限定文本回放不变量（不把正常视觉缓存刷新误判为回归）；实施后按 AGENTS.md 启动独立代码检视会话覆盖源码/测试/schema/构建脚本/发布产物/设计文档/用户手册页面/截图/导航与索引。
- 状态：设计器项 closed；引擎项 open（设计 v1.1 设计器评审通过，待用户确认与独立文档检视闭环；未实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 独立文档检视第一轮通过（无阻塞项）与设计 v1.2 澄清（待复审/用户确认；未实施）

- 按 AGENTS.md 独立文档检视规则启动独立只读文档检视会话，检视 `design/CR20261224002_ThemeExplicit_TextContent_Design.md` v1.1、requirements 镜像、相关源码；结论 **通过（无阻塞项）**（核心根因、方案 A、行为矩阵、风险和文档/测试计划成立，可作为待用户确认评审稿）。
- 5 项非阻塞建议已全部吸收至设计 v1.2：①明确 T8 通过内部头 `include/ThemeStyle.h` 最小 C++ 测试辅助（`injectExplicitForTest`/`hasExplicitForTest` 或测试友元，不进入 release/include、不导出 C ABI/Binding）注入/查询显式表，并记录形似颜色历史遗留项的残余歧义；②T6 各控件先改变状态（EditBox/TextArea 光标选区、ComboBox TextInput 编辑、ProgressBar 切 `text-mode=percent`/改 `custom-text`）确保修复前会失败、修复后通过；③T1/T2 补 `ClearThemeOverrides`/`SetThemeVariant`/`classes` 触发源，补 `inheritPass`（`ThemeStyle.cpp:769-795`）因内容项误阻断父主题 `text-color` 继承的后果与 T11，缓存/行索引断言限定主题未改字体/字号且不误判正常视觉刷新；④文档计划补 `docs/controls/progressbar.html` 的 `text` 内容行/通道说明、`docs/appendix/properties.html` 5 处核对、其余 4 处补注；schema ProgressBar `text.description` 既有矛盾因设计器确认不改 schema 而登记后续清理项（如同意仅改 description 可随实施并重跑 strict）；⑤精确化 `TextArea` 仅覆写 `setText`（经 EditBox::setStringProperty 虚派发）/ComboBox/ProgressBar 覆写 `setStringProperty`、源码行号、状态行、设计器规避措辞与缓存限定。
- 状态：设计器项 closed；引擎项 open（设计 v1.2 已吸收第一轮独立文档检视建议，待新一轮独立复审与用户确认；未实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 独立文档检视第二轮不通过（1 项阻塞）与设计 v1.3 修正（待复审/用户确认；未实施）

- 按 AGENTS.md 规则启动新的独立只读文档检视会话复审 v1.2，结论 **不通过（1 项阻塞）**：§7 文档计划 `docs/appendix/properties.html` 的 5 处 `kTextContent` 行号/控件归属写错（实际为 CodeEditor `:135`、ComboBox `:188`、EditBox `:231`、ProgressBar `:365`、TextArea `:492`；无 Dialog/ConfirmPopup 行），其余第一轮 5 项建议落实情况及 v1.2 状态/范围基本成立。
- 已修正至设计 v1.3：§5.7/§7 行号与控件归属纠正，明确 ProgressBar `:365` 已有同名通道说明、其余 4 处（CodeEditor/ComboBox/EditBox/TextArea）补齐注记；同步吸收 5 项非阻塞建议：状态措辞明确设计器评审对象为 v1.0、后续仅吸收非阻塞澄清无需再次评审；源码行号范围统一（`UICornerstone_SetString 4237-4251`、`captureExplicitFromJson 818-915`）；CR20261224001 交叉引用精确为 §10 修复记录 + §11 修订行；行为矩阵 `ClearThemeOverrides` 补“主题未改变字体/字号等布局属性时”前提；内部测试辅助措辞明确“随核心库编译、仅供测试调用、不进入 release/include、不导出公开 C ABI/Binding 符号”。
- 状态：设计器项 closed；引擎项 open（设计 v1.3 已修正第二轮独立文档检视阻塞项与非阻塞建议，待新一轮独立复审与用户确认；未实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 独立文档检视第三轮不通过（requirements 镜像结构阻塞）与设计 v1.4 修正（待复审/用户确认；未实施）

- 新的独立只读文档检视会话复审 v1.3，结论 **不通过（1 项阻塞）**：主设计文档 v1.3 技术内容、上轮阻塞修正、5 项非阻塞建议及状态均成立；唯一阻塞为 requirements 镜像 CR20261224002 在 v1.3 同步时误将第二轮修订记录插到第一个 `### CR状态`/`#### 设计器：closed` 之后，造成 CR状态区子标题错位、`### CR状态` 与 `#### 设计器：closed` 重复。
- 已修复：删除重复的第一处 `### CR状态` 与重复的 `#### 设计器：closed`，将第二轮修订记录移回 `### CR状态` 之前，保留唯一的最终 CR状态区（设计器 closed / 引擎 open）；设计文档升 v1.4，按非阻塞建议将 §7 `docs/theme.html` 章节名精确为“5.8.12 兼容、诊断与限制”（`docs/theme.html:303`）；§8.3 补第三轮记录。
- 状态：设计器项 closed；引擎项 open（设计 v1.4，待新一轮独立文档检视复审与用户确认；未实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 独立文档检视第四轮通过（无阻塞项）与设计 v1.5 摘要同步（待复审/用户确认；未实施）

- 新的独立只读文档检视会话复审 v1.4，结论 **通过（无阻塞项）**：requirements 镜像 CR20261224002 结构唯一/顺序正确（六条修订记录 → 唯一 `### CR状态` → 设计器 closed/引擎 open），主设计文档 v1.4 与 requirements/history 一致，源码事实与前几轮修正均未回退；无范围蔓延/越界改动。
- 2 项非阻塞建议已同步至设计 v1.5：①§8.2 末段摘要补第三轮 v1.3→v1.4 阻塞修复及第四轮通过状态（不再停留在“第二轮后待复审”）；②requirements 第一轮记录中将 `docs/appendix/properties.html`“5 处补注”措辞改为“5 处核对、其余 4 处补注”，与设计 §5.7/§7（ProgressBar `:365` 已有说明、其余 4 处补齐）对齐；§8.3/修订表补第四轮记录。
- 状态：设计器项 closed；引擎项 open（设计 v1.5 仅摘要/措辞同步，待新一轮独立复审与用户确认；未实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 独立文档检视第五轮通过（无阻塞项）与设计 v1.6 闭环（待用户确认实施；未实施）

- 新的独立只读文档检视会话复审 v1.5，结论 **通过（无阻塞项）**：v1.5 两项同步（§8.2 摘要补全、requirements 第一轮“5 处核对、其余 4 处补注”措辞）到位；requirements CR20261224002 区段结构唯一（7 条修订记录 → 唯一 `### CR状态` → 设计器 closed / 引擎 open），主文档/requirements/history 一致，源码事实与前轮修正无回退，修复尚未实施、状态正确；2 项非阻塞措辞观察不影响结论。
- 设计文档 v1.6 仅补第五轮检视闭环记录与状态（待用户确认实施），§8.3/修订表同步；独立文档检视五轮闭环完成。
- 状态：设计器项 closed；引擎项 open（设计 v1.6，独立文档检视五轮通过，待用户确认实施；未实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 设计器增量复核 v1.6 通过（无阻塞项）与设计 v1.7 记录（待用户确认实施；未实施）

- 设计器只读复核设计稿 v1.6 及五轮独立文档检视闭环记录，结论 **增量复核通过（无阻塞项）**：v1.1–v1.5 仅吸收设计器非阻塞建议与独立文档检视意见，方案 A 核心未变（`recordExplicitString` 排除 `kTextContent`、`captureExplicitFromJson` 移除顶层 `text` 直扫且 `direct[]`/`directProp[]` 等长对齐、`replayExplicit` 对非颜色 `text` 跳过）；不改公开 C ABI/Binding/PropertyNames/schema 与 `CodeEditor::setText` 契约。
- 文档/镜像核实：确认 engine requirements CR20261224002 区段 `### CR状态`/`#### 设计器：closed`/`#### 引擎：open` 各仅 1 处、结构唯一；`design/guidelines/history.md` 与设计稿 v1.6 一致；`docs/appendix/properties.html` 5 处行号与 `docs/controls/progressbar.html` 既有描述矛盾已核实；schema ProgressBar `text` 描述不一致按 v1.6 登记为后续清理项、本 CR 不改 schema；截至 v1.6 未改源码/测试/schema/release，`release/UICornerstone.dll` 仍为 `cb79b602…` 且与子模块一致。
- 设计器侧对 v1.6 无异议，可按方案 A 进入实施（仍待用户确认）；设计文档升 v1.7 仅补 §8.4 增量复核记录；记录已追加设计器 `Temp/CR20261224002_设计器评审意见.md` §6 与设计器镜像清单（引擎只读）。
- 状态：设计器项 closed；引擎项 open（设计 v1.7，设计器增量复核通过，独立文档检视五轮通过，待用户确认实施；未实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 引擎实施/自检/发布同步（设计 v1.8；待独立代码检视）

- 实施：`src/ThemeStyle.cpp` `recordExplicitString` 精确排除 `kTextContent`；`captureExplicitFromJson` `direct[]`/`directProp[]` 同步移除顶层 `text` 并保持等长对齐（保留 `colors.text`）；`replayExplicit` 对 `"text"` 仅颜色串回放、非颜色内容跳过；`include/ThemeStyle.h` 增加仅内部 C++ 测试辅助 `injectExplicitForTest`/`hasExplicitForTest`（不进入 release/include、不导出公开 ABI）。公开 C ABI/Binding/PropertyNames/schema/`CodeEditor::setText` 契约不变。
- 验证：新增 `test/test_cr_theme_explicit_text.cpp` 覆盖 T1–T11，三后端 SDL3/SFML/raylib × Debug/Release **107/107**；`test_release_binding_probe` 增补场景 Debug/Release **45/45**；`test_cr_code_editor` 161/161、`test_cr_theme`、`test_cr_theme_bool` 通过；`build/tools` ctest **73/73**；`release/tools/validate_layout.exe` strict 正例 PASS、负例 `bad_code_editor_word_wrap.json` FAIL。
- 发布：`make_release.bat` 三后端 Release DLL 重建；`release/UICornerstone.dll` SHA256 `53e68bd0532b509efac210310e14e570d30f651e9a197fb484e3d8b6efc11048`；`release/` → `subModules/UICornerstone/` `/MIR` 同步（保留 `.git`/`LICENSE`/`README.md`），287 发布文件逐一 SHA256 零差异；`check_release_headers.py --submodule-root` PASS（801 常量）；`release/docs/` 与 `docs/` 181 文件一致。
- 文档：`docs/controls/code-editor.html`、`docs/theme.html`、`docs/appendix/properties.html`（5 处行注记）、`docs/controls/progressbar.html`（补 `text` 内容行/通道说明与颜色行改写）、`docs/appendix/declarative-syntax.html`、`README.md`、`design/CR20261224001_CodeEditor_Design.md` v1.8；无视觉变化未重拍截图；schema ProgressBar `text.description` 矛盾登记后续清理、本 CR 不改 schema。
- 全量回归：SDL3 Debug `bash testing_scripts/run_regression.sh` **119 OK / 0 FAILED**（日志 `Temp/regression_cr24002.log`，含 `test_cr_theme_explicit_text pass=107`）。
- 状态：设计器项 closed（临时规避）；引擎项 open（实施/专项/发布同步/全量回归完成，待独立代码检视收尾）；未提交/推送。

#### 2026-12-25 独立代码检视第一轮通过（无阻塞项）与设计 v1.9 建议处理（待第二轮独立复检）

- 按 AGENTS.md 规则启动独立只读代码检视会话，检视源码、测试、schema/构建脚本、发布产物、设计文档与用户手册：**通过（无阻塞项）**；确认方案 A 正确最小、`recordExplicitString`/`captureExplicitFromJson`/`replayExplicit` 实现正确、内部测试辅助未进入 release/include/no ABI 泄漏、T4/T6/T11 修复前失败性成立、三后端/发布/镜像/回归证据一致、状态正确。
- 非阻塞建议处理（设计升 v1.9，§10.3）：①`docs/controls/code-editor.html` Binding 示例与 `docs/appendix/binding.html` 将 `kText` 改 `kTextContent`；②CodeEditor C ABI 示例补 `onTextChanged` 空实现自包含；③`docs/controls/code-editor.html` 的 `ClearThemeOverrides` 补“主题未改变字体/字号等布局属性时；若改变则按既有契约刷新”；④T7 设计描述对齐实际（`content-padding`/`font`；`font-style` 分支仅 Label 保持既有逻辑）；⑤设计状态/历史措辞更新；⑥同步 release/docs 与 submodule；基线遗留（其余布局 shotTitle 旧编号、textarea/properties 既有交叉引用、submodule 同步日志为空）登记后续清理/并用独立 diff 佐证。
- 按规则修改后启动新的独立代码检视会话复检，直至无问题；复检结论待同步；引擎项保持 open；未提交/推送。

#### 2026-12-25 独立代码检视第二轮通过（无阻塞项）与 CR 收尾（设计 v1.10）

- 新的独立只读代码检视会话复检 v1.9：**通过（无阻塞项）**。确认上一轮 7 项非阻塞建议落实核对全部通过（手册 `kTextContent`/C ABI 示例自包含/`ClearThemeOverrides` 限定/T7 描述对齐/状态历史/docs-release-submodule 同步/版本记录一致）；源码/测试未回退；release DLL SHA256 `53e68bd0532b509efac210310e14e570d30f651e9a197fb484e3d8b6efc11048` 与 submodule 一致；release 287 文件零差异、docs 181 文件一致、headers PASS 801；回归证据 119 OK/0 FAILED；HEAD 仍 `50f559c`、暂存区空、未提交/推送。
- 收尾：修正本镜像 v1.8 实施记录标题为“设计 v1.8；待独立代码检视”（去掉过期“待全量回归”表述）；基线遗留 `docs/controls/textarea.html:112` 示例 `kText`→`kTextContent` 与布局 `shotTitle` 旧编号/既有交叉引用登记为后续文档清理项（非本 CR 范围）；空同步日志由独立 diff/哈希佐证。
- 最终状态：设计器项 closed（临时规避，待设计器使用新 DLL 复验并移除/缩窄规避）；引擎项 closed（方案 A 实施、测试/发布/全量回归/独立代码检视两轮闭环完成）；未提交/推送。

#### 2026-12-25 设计器最终复验通过（无阻塞项）与 CR 闭环完成（设计 v1.11）

- 设计器引擎代码/文档检视**通过（无阻塞项）**（`Temp/CR20261224002_引擎代码检视意见.md`）：核对 `ThemeStyle.cpp` 三处修改与内部测试辅助（不进发布头/不导出公开符号）；独立复跑三后端 Debug/Release `test_cr_theme_explicit_text` 107/107、binding probe 45/45、code_editor 161/161；全量回归 119 OK/0 FAILED、tools ctest 73/73、strict 正/负例符合预期；新 `UICornerstone.dll 53e68bd0…` 在 release/submodule 一致（287 文件）、docs 三处 181 文件一致、headers PASS（801）、schema/PropertyNames 未改；手册页面已更新、截图无变化。
- 设计器侧完成联调并移除临时规避：新 DLL 同步 submodule 与 `build/sdl3/{Debug,Release}`；删除 `PrepareForThemeReapply`/`PrepareThemeReapply`、`m_themeExplicitDirty`/`m_bodyThemeExplicitDirty` 及 App/probe/auto=2 中对应清理调用；保留初始化 `ClearThemeOverrides` 与 `CodeEditor::Tick` 关闭按钮无边框恢复。复验：Debug/Release 构建零警告；`codeeditor_probe` 初始高亮/主题重应用/真实 `SetWindowSize`/二次 resize/关闭按钮恢复全部 PASS（fail=0）；`auto=2` Debug/Release **1290/0**；`auto=1/3/4/5/6` Debug/Release 全部通过（DROP-OK、REPORT-OK、66/0、19/0、47/0）；`codesyntax_probe` 57/0；`main_layout.json --strict` PASS；设计器文档（设计21 v1.15、design05 v3.193、control-testing §29.8、history #700、报告与月度清单）同步。
- 设计器独立只读检视会话复核**通过（无阻塞项）**；残余非阻塞观察：`docs/10-events.html` Tooltip 回调旧纯文本截图待补、设计器根 `release/` 未重建（仅同步子模块与 build）、引擎基线清理项（schema ProgressBar text.description、`textarea.html` 旧 kText 示例）与子模块 dirty 状态；均登记后续处理，不影响本 CR 验收。
- 最终状态：设计器项 closed（最终复验通过、临时规避已移除）；引擎项 closed（设计 v1.11）；CR20261224002 双方 closed 闭环完成/满足归档门禁；未提交/推送。

### CR状态

#### 设计器：closed（2026-12-24 临时规避；2026-12-25 引擎修复交付 DLL `53e68bd0…` 检视通过后移除正文 `text-content` 清理规避（保留 `CodeEditor::Tick` 关闭按钮恢复与初始化 `ClearThemeOverrides`），无清理下 `Temp/codeeditor_probe`/auto=2 Debug/Release **1290/0**/auto=1/3/4/5/6 通过、词法探针 57/0、strict PASS）
#### 引擎：closed（设计 v1.11：实施/测试/发布同步/全量回归/独立代码检视两轮通过；设计器最终复验通过并移除临时规避、probe/auto=2 Debug+Release 1290/0 等全部通过；双方 closed 闭环完成）

## CR20261225001 CodeEditor 程序化设置光标/选区触发整篇文本测量阻塞大文件打开

### 现状

- 设计器打开 `layouts/main_layout.json`（161,097 字节 / 2,524 行）时挂死；最小探针定位于 `CodeEditor::OpenFile` 内的 `EditBoxSetSelection(m_edit, cur, cur)`（binding `EditBoxSetSelection` → `UICornerstone_EditBoxSetSelection` → `EditBox::setSelection`）。
- 根因（引擎只读定位）：`EditBox::setSelection` 调用 `updateTextOffset()` → `getTextWidth(getDisplayText())` → `TextRenderer::measureText(Font*, const std::string&)` → `TTF_CreateText` + `TTF_GetTextSize` 对整篇文本同步排版。文本含换行时耗时近似随 `字节数 × 行数` 超线性增长：探针 `Temp/open_probe` 实测单行 16KiB 约 15–40ms，带换行 16KiB 约 1.1–3.5s，64KiB >5s 超时；161KB/2524 行会阻塞数分钟，表现为界面无响应。
- `CodeEditor` 自身使用独立行索引/滚动/绘制（`CodeEditor::draw` 不使用 `m_textOffsetX/Y`），但 `EditBox::setSelection` 仍执行 `EditBox` 的整篇文本测量；`EditBox::selectAll` 同源。设计器打开文件、切换页签、外部重载、`SetText`、回滚与 `RevealSymbol` 等所有程序化光标定位路径都会触发。

### CR类型：bug

### 修订记录

#### 2026-12-25 设计器发现并提交（设计器临时规避）

- 建议/要求：
  1. `CodeEditor` 不执行无用的 `EditBox::updateTextOffset()` 全篇测量：可将 `EditBox::updateTextOffset`（及必要的调用链）改为 virtual 并在 `CodeEditor` 中空实现/轻量实现，或为 `CodeEditor` 提供专用光标/选区 API（直接写 `m_cursorPosition`/`m_selectionStart`/`m_selectionEnd` 并同步可视区），保证 `UICornerstone_EditBoxSetSelection`/`SelectAll`/`ClearSelection` 对 `CodeEditor` 毫秒级完成；保持 `EditBox`/`TextArea` 既有行为与公开 ABI 兼容。
  2. 同时检查 `CodeEditor` 继承路径中其它会触发 `updateTextOffset()` 的入口（`setSelection`/`selectAll`/`setPasswordMode` 等），确保大文本下无阻塞。
  3. 回归测试：C++ 测试/绑定探针构造 160KB 左右、2500+ 行多行 `CodeEditor` 文本，分别设置光标到 0/中间/末尾、选区与全选、切换文本，断言耗时在可接受范围（例如单次 <100ms，实测参考）且光标/选区值正确；SDL3 至少覆盖，建议三后端与 Release；同步设计/schema 如有接口变化。
- 设计器临时规避（未修改引擎）：
  - 新增 `CodeEditor::CanRestoreEditorCursor` 估算测量代价（`bytes × lines ≤ 400000` 才调用 `EditBoxSetSelection`）；超出预算的大文件跳过会阻塞的程序化选区调用，进入延迟光标保护：暂锁编辑控件只读、记录目标光标/引擎光标并在状态行提示；用户点击编辑区或按方向键移动光标后 `Tick` 检测焦点/光标变化，恢复只读属性与精确光标同步；正常小文件行为不变。
  - `auto=2` 增加大 JSON（2524 行）打开/状态/关闭回归断言。
- 验收：引擎修复交付后，设计器移除/收窄延迟光标保护，大文件打开/切换页签/恢复光标与普通文件一致且无卡顿；保持现有 `CodeEditor` 高亮/编辑/选区/滚动行为；设计器侧回归 `auto=2`/`auto=3`/`strict`/Debug+Release 零警告通过。**补充验收（2026-12-25 独立检视）**：`Ctrl+A → CodeEditor::handleEvent → selectAll()` 路径不受 readOnly 保护，必须在同一引擎 CR 中修复并加入上述回归；修复前设计器侧无法拦截引擎内部键盘全选，已在用户手册 `docs/05` §6.5 / `appendix-g`、报告与设计 21 明确标注大文件 `Ctrl+A` 残留限制。
- 状态：设计器项 closed（临时规避与最终 Debug/Release 验证通过，Ctrl+A 残留限制已文档化）；引擎项 open（本镜像只读，待引擎实施交付）。

#### 2026-12-25 独立代码检视补充（B1 Ctrl+A/selectAll 残留）与最终验证

- 独立代码检视发现阻塞项 B1：引擎 `CodeEditor::handleEvent` 的 `Ctrl+A` 分支直接调用 `selectAll()`（不检查 readOnly），`EditBox::selectAll` 同源调用 `updateTextOffset` → 整篇 `TTF_GetTextSize` 测量；延迟保护期间或恢复后按 `Ctrl+A` 仍可触发同源卡顿。设计器不改引擎、无法拦截引擎内部键盘派发，已将 `Ctrl+A`/`selectAll` 纳入本 CR 验收（见修订记录第 1 条与整改验收），并在 `docs/05-project-files.html` §6.5/`docs/appendix-g-status.html`、设计 21 v1.17、control-testing §29.8、报告 `Temp/代码编辑工作区视觉验收3项修复报告.md` 标注已知限制与规避提示（等待引擎修复后移除/收窄）。
- 最终验证（最终二进制/发布包）：Debug `Temp/final_auto2_debug.log` **1364/0**、Release 发布包 `Temp/final_release_pkg_auto2_designer.log` **1364/0**；最终 Debug/Release `auto=1/3/4/5/6` 复跑通过（`Temp/final_quick_debug_auto*.log` / `Temp/final_quick_release_designer.log`，`OPTIONS-OK`/`DROP-OK`/`MENU-STATE-OK`、`REPORT-OK`、66/0、19/0、47/0）；构建零警告（`Temp/final_build_debug.log` / `Temp/final_build_release.log`）；`release/CornerstoneDesigner.exe` 与 Release 构建产物 SHA-256 均为 `9920ccfaf80c74bf5cdf5990327bfd45d7aa2634e062df5c06b1f6bc21e75ef5`；`release/docs` 与 `docs` 零差异（文档限制说明同步后复核）；`validate_layout --strict` 主布局/发布包 PASS、`codeeditor_probe` fail=0、`codesyntax_probe` 57/0、发布包临时夹具已清理。
- 其他独立检视非阻塞建议记录：新增断言可补空目录/折叠再展开/节点深度上限与延迟恢复点击解锁自动回归（当前已由静态逻辑核对与手工探针验证，留待后续补强）；单行大文本预算/目录枚举失败重试/`RollbackActiveEditor` 延迟态保护为微小边界，暂不影响本轮验收；旧导出内部注释仅保留历史/自动化接口说明。

#### 2026-12-25 引擎设计 v1.0 初稿（待设计器与用户评审；未实施）

- 设计文档：`design/CR20261225001_CodeEditor_Selection_TextMeasure_Design.md` v1.0（待评审；未实施）。
- 分析：复现/源码核实 `EditBox::setSelection/selectAll`（含 `CodeEditor::handleEvent` Ctrl+A 只读路径）→ 非虚 `updateTextOffset`（`src/EditBox.cpp:253-299`）→ `getTextWidth(getDisplayText())` → `TextRenderer::measureText(Font*, 整篇文本)`；SDL_ttf 多行耗时近似 `bytes × lines`，161KB/2,524 行阻塞数分钟。全仓审计 `CodeEditor` 不读取 `m_textOffsetX/Y/m_offset*`（生产代码仅 `EditBox` 使用：`updateTextOffset` 写入 `m_textOffsetX/Y/m_offset*`，`getCursorFromPosition`/`getCursorX`/`EditBox::draw` 读取；`test/test_editbox_offset.cpp` 直接读取 `m_textOffsetY`；`CodeEditor` 不读取）；继承入口还包括 `setPasswordMode/setAlignmentMode/setPlaceholder`。
- 方案 A（推荐）：将 `EditBox::updateTextOffset` 虚化（`include/EditBox.h:70`），`CodeEditor` 声明并空实现覆写（`void CodeEditor::updateTextOffset() {}`，注明自管视口/滚动且不读写 EditBox 文本偏移）；不改 `EditBox` 默认实现/选区/属性方法，不新增 C ABI/Binding/PropertyNames/schema，不改 `CodeEditor::handleEvent` Ctrl+A（仍全选，含只读；仅消除整篇测量）；保持不自动 ensure-scroll 及既有选区/滚动/span/focus/IME 语义。
- 回归/验收计划：新增 `test/test_cr_code_editor_large_selection`（161,097B/2,524 行确定性样本；C ABI SetSelection 到 0/中间/末尾、SelectAll/ClearSelection、C++ `handleEvent` Ctrl+A 正常/只读、继承属性入口；计时 Release ≤100ms、Debug ≤500ms 测试门禁并输出实测；其它 EditBox 派生控件默认路径功能回归）三后端 Debug/Release；`test_release_binding_probe` 增补选区封装；既有 `test_cr_code_editor` 161/161、`test_cr_theme_explicit_text` 107/107 与全量回归、tools ctest/strict/发布同步；更新 `docs/controls/code-editor.html`、`docs/appendix/{capi,binding}.html`、README 及 CR20261224001 设计 v1.9；无视觉变化/不重拍截图/不改 schema。
- 待评审确认：方案 A 范围、不自动 scroll、大样本耗时口径、只读 Ctrl+A 允许全选、文档范围。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（引擎设计 v1.0 待设计器与用户评审）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 设计 v1.1 独立文档检视第一轮阻塞项修正（待复审/用户评审；未实施）

- 独立文档检视会话检视 v1.0：**不通过（3 阻塞）**，已全部修正：
  1. B1：`test_release_binding_probe` 仅验证当前 Release DLL 上 Binding 选区/光标封装成功路径与值正确；`binding/src/UICornerstone.cpp:911-929`（v1.2 更正，含末尾 `}`）既有 EditBox 选区封装无缺符号空指针守卫，本 CR 不改 Binding 源码/不新增其缺符号断言（保留其它符号缺符号检查）；
  2. B2：T4/T6 明确先 `setVisible(true)`、启用并 `setFocused(true)`，再发送 Ctrl+A/TextInput；只读 TextInput 验证已聚焦分支；T2 改用 `UICornerstone_EditBoxGetCursorPosition/EditBoxHasSelection`，选中内容仅由 C++ `getSelectedText()` 校验（无 C ABI getter）；
  3. B3：修正源码事实——生产代码中 `m_textOffsetX/Y/m_offset*` 仅在 `EditBox` 定义/使用（`updateTextOffset` 写入，`getCursorFromPosition`/`getCursorX`/`EditBox::draw` 读取；`test/test_editbox_offset.cpp` 直接读取 `m_textOffsetY`），`CodeEditor` 不读取；`clearSelection` 本身不调用 `updateTextOffset`，§1 不再将其列入阻塞路径。
- 非阻塞建议吸收：§3.1 交叉引用改为 §6；§5 测试入口引用 §6 T2–T7；`include/CodeEditor.h` 明确放 protected 声明区；统一性能硬门禁（每操作冷调用及 3 次重复最大值：Release ≤100ms、Debug ≤500ms；计时窗口仅被测调用）；样本明确固定合成 161,097B/2,524 行、不实时读取设计器当前 `main_layout.json`；三后端×Debug/Release 均完整执行 T1–T8；T5 采用异值前置+161KB 阈值代理（无独立计数器），T7 功能回归；文档计划精确到 4.5.2.2/4.5.7/4.5.6 及 capi/binding 含查询函数；CR20261224001 交叉引用改为 §3.1/§3.4/§6.2/§10/§11（不写 §4.2）；无新增页面/导航索引无需变更；§8.1 措辞修正；requirements 英文 updated 改中文。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（设计 v1.1 待设计器与用户评审复审）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 设计 v1.2 独立文档检视第二轮阻塞项修正（待复审/用户评审；未实施）

- 独立文档检视会话复审 v1.1：**不通过（2 阻塞）**，已全部修正：
  1. T4/T6 源码字段更正为 `m_enable && m_visible && m_focused`，前置明确 `setVisible(true)`/`setEnable(true)`/`setFocused(true)`；T5 改 `AlignmentMode::AM_CENTER` 并保存/恢复 `AlignmentMode prev = getAlignmentMode()`（默认 `AM_MID_LEFT`，确保 `prev != AM_CENTER`），明确仅 `setAlignmentMode` 有同值 early-return，`setPasswordMode`/`setPlaceholder` 无；T5 补 C ABI 运行时继承入口 `SetBool("password-mode")`/`SetEnum("align", …)`/`SetString("placeholder")`（`align` 非 `alignment`；v1.2 原文误写不存在的 `kAlignLowerMidCenter`，v1.3 已更正为 `PropertyNames::kAlignLowerCenter` 并明确恢复用 `alignmentModeToString(prev)`/`kAlignLowerMidLeft`）。
  2. §7 手册计划精确化：仅运行时继承入口（C++ `setPasswordMode`/`setAlignmentMode`/`setPlaceholder`；C ABI `password-mode`/`align`/`placeholder`）在 CodeEditor 上不走文本偏移测量；`code-editor` 声明式 schema 仍不包含这些键（`placeholder`/`alignment` 等 strict 拒绝），保持既有声明式限制说明不变；4.5.7 引导语含继承方法并补 `getCursorPosition`。
- 同步吸收非阻塞建议：Binding 既有无守卫选区封装完整区间 `binding/src/UICornerstone.cpp:911-929`，probe 清单补 `EditBoxHasSelection`，口径改为当前构建/交付 DLL（使用 `release/binding/include` 运行 Debug/Release probe）；样本含 >200 字符长行，T2/T3/T4 先提交 1 个 span 并确认非零 scrollX/Y 快照（T6 `setText` 后 `resetPerfCountersForTest`）；T1 明确 `create()`+帧循环至字体就绪后断言再计时；派生类回归列表补 `InlineEditBox`。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（设计 v1.2 待设计器与用户评审复审）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 设计 v1.3 独立文档检视第三轮阻塞项修正（待复审/用户评审；未实施）

- 独立文档检视会话复审 v1.2：**不通过（2 阻塞）**，已全部修正：
  1. T5 C ABI 对齐值常量更正为实际存在的 `PropertyNames::kAlignLowerCenter`（对应 `AlignmentMode::AM_CENTER`），恢复锚点明确为 C++ `setAlignmentMode(prev)` / C ABI `SetEnum("align", alignmentModeToString(prev))`（默认 `PropertyNames::kAlignLowerMidLeft`）；T5 断言改为文本/选区/光标/滚动/焦点“均保持不变”。
  2. §9 v1.2 修订行移除对 T6 的基线误列，改为“T2/T3/T4 非零 scrollX/Y（长行）与 span=1 基线；T6 `setText` 后 `resetPerfCountersForTest`”，与 T6 正文及本镜像记录一致。
- 同步吸收：§7 明确 `setSelection/selectAll/clearSelection/hasSelection/getCursorPosition` 五个运行时继承方法对应 5 个 C ABI/Binding 函数，`getSelectedText` 仅 C++（无 C ABI/Binding getter）；requirements v1.1 记录 Binding 无守卫区间标注 v1.2 更正为 `911-929`（含末尾 `}`）；T5 C 常量名在 requirements 同步更正。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（设计 v1.3 待设计器与用户评审复审）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 设计 v1.4 独立文档检视第四轮通过（无阻塞项）与非阻塞澄清（待复检/用户评审；未实施）

- 全新独立只读文档检视会话复审 v1.3：**通过（无阻塞项）**。核实 T5 常量 `PropertyNames::kAlignLowerCenter`/恢复路径/`AlignmentMode::AM_CENTER` 正确；v1.2 修订行 T6 误列已清除；§7 五个 C ABI/Binding 对应关系与 `getSelectedText` 仅 C++ 正确；requirements 唯一 `### CR状态`（设计器 closed / 引擎 open v1.3 待评审、未实施）、history v1.0–v1.3 连续一致；源码未实施（`EditBox.h:70` 非虚、无新增测试/覆写等）。
- 4 项非阻塞建议已吸收至设计 v1.4：①§2.2 注明构造期基类 ctor `src/EditBox.cpp:62` 单次空文本调用不可覆写且不影响方案；②§6.2 T8 表述改为“完整执行 T1–T7 断言及 T8 计时输出/报告”；③T5 补 C ABI `SetBool/SetEnum/SetString` 返回 1 及恢复后 `getAlignmentMode()==prev`/`getPlaceholder().empty()` 断言；④本镜像 v1.2 历史行明确“原文误写不存在的 `kAlignLowerMidCenter`，v1.3 更正为 `PropertyNames::kAlignLowerCenter`”；设计新增 §10 独立文档检视记录；待第五轮独立复检确认。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（设计 v1.4 待复检与设计器/用户评审）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-25 设计 v1.5 独立文档检视第五轮通过（无阻塞项）与提交评审（待设计器与用户评审；未实施）

- 全新独立只读文档检视会话复审 v1.4：**通过（无阻塞项）**。核实 v1.4 四项非阻塞落实准确（§2.2 构造期 ctor `:62` 备注、T8“T1–T7 断言及 T8 计时输出/报告”、T5 C ABI setter 返回/恢复断言、requirements v1.2 历史常量措辞明确）；T5 `PropertyNames::kAlignLowerCenter`/`alignmentModeToString(prev)`/`AM_CENTER`、绑定区间 911-929、源码事实/行号、§7 schema 口径均无误；requirements CR20261225001 区段唯一 `### CR状态`（设计器 closed / 引擎 open，未实施）、history/设计 §10 一致；源码确认未实施。
- 2 项非阻塞措辞建议（§10 第二轮摘要“T1–T6”范围表述、T5“各项执行后”可改“各项恢复后”）不影响结论，记录待后续文档整理；设计文档 v1.5 仅补第五轮闭环记录与状态，独立文档检视五轮闭环完成，可提交设计器与用户评审。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（设计 v1.5 可提交设计器与用户评审；未实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-26 设计 v1.6 设计器评审通过、用户确认实施与提醒吸收（实施中）

- 设计器评审（2026-12-25）：**通过（无阻塞项）**，评审意见 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261225001_设计器评审意见.md`；核实根因/调用链与源码一致、方案 A 可覆盖包括 Ctrl+A 在内的全部继承入口、`CodeEditor::handleEvent` Ctrl+A 不检查只读且只读 TextInput 返回 false、`password-mode`/`align`/`placeholder` 运行时继承入口可达、测试与文档落点可行、兼容性（C++ vtable 同批重编译；C ABI/Binding/PropertyNames/schema/release 可见头不变）；§8.2 五项确认全部通过。用户 2026-12-26 指示按评审意见刷新设计后启动实施。
- v1.6 吸收 6 项非阻塞实施/测试提醒：
  1. T5 恢复前增加中间态断言（C++/C ABI 两路：`isPasswordMode()==true`、`getAlignmentMode()==AlignmentMode::AM_CENTER`、`getPlaceholder()=="large"`；C ABI setter 返回 1），恢复后断言 false/prev/空；T5 措辞改“各项恢复后”，设计 §10 第二轮摘要范围修正为“T4/T6 守卫字段和前置条件及 T5 AlignmentMode/C ABI 入口”。
  2. T2 将 >200 字符长行置于首屏可视范围（或先绘制/测量），确认水平滚动条可见且 range>0 后再设置并断言 `scrollX>0`/`scrollY>0` 记录快照，避免 `setScrollX` 被夹取为 0；T3/T4 同步该前置。
  3. T4 结束显式恢复 `setReadOnly(false)` 并重建选区/滚动/焦点基线再进入 T5/T6；`setFocused(true)` 同步置位并投递 ON_FOCUS 事件，测试不依赖帧循环消费事件队列。
  4. T6 像素断言使用固定选区/当前行颜色与固定可视行，沿用 `pixelAt`/`countColorInRect`（先 `flush` 再读回），不依赖三后端抗锯齿/字体差异，且置于计时窗口外。
  5. T2/T3/T4/T8 计时窗口与 161KB 文本/选区内容全量比对、测试向量准备分离；T8 报告打印样本构造参数、字体就绪状态与每项明细。
  6. 手册“大文件”说明同时给出 Release ≤100ms/Debug ≤500ms 门禁口径（Debug 不绝对化为毫秒级）；`code-editor.html` 4.5.7 明确 `setPasswordMode`/`setAlignmentMode`/`setPlaceholder` 及 C ABI 键仅运行时继承入口，`code-editor` 声明式 schema 仍不含这些键且 strict 拒绝。
- 设计 v1.6 状态：设计器 closed（临时规避）/ 引擎 open（设计 v1.6 实施中；待实施/测试/文档/发布/独立代码检视闭环）；源码尚未修改，未提交/推送。

#### 2026-12-26 设计 v1.6 独立文档检视通过（无阻塞项，可进入实施）

- 全新独立只读文档检视会话复核 v1.6：**通过（无阻塞项）**。核实 6 项设计器评审提醒落实准确：T5 恢复前中间态断言与恢复后断言/措辞/§10 第二轮摘要；T2/T3/T4 长行测量与水平滚动条可见且 range>0 前置；T4→T5→T6 状态隔离与 ON_FOCUS 不依赖消费；T6 固定颜色/可视行、flush 后 `pixelAt`/`countColorInRect` 且计时外；计时与 161KB 内容/向量/焦点/打印分离及 T8 样本/字体/明细；手册 Release≤100ms/Debug≤500ms 口径与运行时继承入口/声明式 schema 区分。源码确认未实施；requirements 唯一 `### CR状态`（设计器 closed / 引擎 open 实施中）、history 一致。
- 4 项非阻塞建议记录待落实/说明（不影响通过结论）：①顶部状态行日期消歧（设计器评审 2026-12-25、用户确认/刷新 2026-12-26）；②滚动条以 `getVisible()` 与 `getMaxValue() > getMinValue()` 验证并选不超过 `floor(getMaxValue())` 的非零 `scrollX`；③§10 第五轮措辞补充“已于 v1.6 落实”；④`setFocused(true)` 仅在未聚焦→聚焦转换时投递 ON_FOCUS，T3 补 C ABI `SelectAll/ClearSelection` 返回 1 断言。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（设计 v1.6 独立文档检视通过，进入实施）；未修改源码/测试/schema/release，未提交/推送。

#### 2026-12-26 引擎实施、测试与发布同步（设计 v1.7；待独立代码检视）

- 方案 A 实施：`include/EditBox.h` 将 `updateTextOffset()` 虚化；`include/CodeEditor.h` protected 区声明 `void updateTextOffset() override;`；`src/CodeEditor.cpp` 空实现；未改 `EditBox` 默认实现/选区/属性方法体、`CodeEditor::handleEvent` Ctrl+A 分支、C ABI/Binding/PropertyNames/schema/release 可见头/截图。
- 新增 `test/test_cr_code_editor_large_selection.cpp`（T1–T8；固定 161,097B / 2,524 行 / 首行 240B > 200）：三后端 Debug/Release 均 **74/74**；每项冷调用+3 次重复最大值门禁 Release ≤100ms / Debug ≤500ms（实测最坏 Release SDL3 0.0036ms / SFML 0.0041ms / raylib 0.0149ms，Debug 0.0114 / 0.0205 / 0.0039ms）；基准报告 `design/test-reports/CR20261225001_SelectionPerf.md`。
- `test_release_binding_probe` 增补选区/光标成功路径（不改 Binding、不新增旧 DLL 缺符号断言）：Debug/Release **49/49**（含实际 release DLL 验证 49/49）；既有 `test_cr_code_editor` 161/161、`test_cr_theme_explicit_text` 107/107；全量 SDL3 Debug 回归 **120 OK / 0 FAILED**（`Temp/regression_cr25001.log`）；`build/tools` ctest **73/73**；release validator strict 正例 PASS、负例正确 FAIL。
- 发布：`make_release.bat` 重建三后端 Release DLL+tools；`release/UICornerstone.dll` SHA256 `23b9588f47b31fd38472427cd814f370198315ff90b0a5e6676e5a9b4c316efd`（backends `7a9eb8f2…`/`77b0475d…`/`89047767…`；validator `339bc284…`；schema `9fef1329…`；PropertyNames `b0174e89…`）；`release/` → 设计器 `subModules/UICornerstone/` /MIR 同步（保留 `.git`/`LICENSE`/`README.md`），**287 活跃文件 SHA256 零差异**、docs 181 文件一致；`check_release_headers.py --submodule-root` **PASS（801 常量）**。
- 文档：`docs/controls/code-editor.html`（4.5.2.2/4.5.6/4.5.7）、`docs/appendix/{capi,binding}.html`、`README.md`、`design/API_Mapping_Table.md`、`design/CR20261224001_CodeEditor_Design.md` v1.9、设计 v1.7 与本镜像/history 同步；无视觉/截图/schema/PropertyNames 变更。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（实施与发布同步完成；待独立代码检视闭环；未提交/推送）。

#### 2026-12-26 独立代码检视第一轮（文档阻塞修正，待复检）

- 全新独立只读代码检视会话检视源码/测试/文档/发布/同步：**不通过（1 项文档阻塞；源码、测试、发布物、设计与同步本身无阻塞）**。
- 阻塞项：实施后 `src/CodeEditor.cpp:478-481` 新增 5 行 `updateTextOffset()` 空覆写导致后续入口下移 5 行，设计 v1.7 §1/§2.2 第 8/18/20/43/48 行仍引用实施前行号（draw 1718→1723、setText 478-491→483-496、Ctrl+A 1952-1954→1957-1959、覆写入口列表整体 +5）；关联 CR20261224001 设计版本仍写 v1.8（实际 v1.9）；T4“只读下连续 clear→Ctrl+A 重复 2 次”与测试实际冷调用+3 次重复共 4 次不符。
- 修正（设计 v1.8）：刷新全部当前行号并在 §2.2/相关行标注修复前旧行号与实施后行号口径（空覆写 :478-481，原 :478 起下移 5 行）；关联设计改 v1.9；T4 改为“冷调用+3 次重复共 4 次”；§9 增 v1.8 修订行、§11.3 记录检视结果；实施/测试/发布/同步未变。
- 非阻塞观察：基准报告版本头改为“按 v1.6 方案实施、现行设计 v1.8”；删除 SFML/raylib 构建目录误跑硬编码 sdl3 probe 的无效失败日志（权威 SDL3 Debug/Release/实际 release DLL 均 49/49）；其余（T8 记录总数断言、schema 显式负例、CR20261224002 历史行号、既有 tools/Testing 临时文件）登记后续，不阻塞。
- 状态：设计器项 closed（临时规避）/ 引擎项 open（设计 v1.8 待新一轮独立代码检视复核；未提交/推送）。

#### 2026-12-26 独立代码检视第二轮（旧行号标注阻塞修正，待复检）

- 全新独立只读代码检视会话复核 v1.8：**不通过（1 项文档阻塞；源码、测试、发布、同步无阻塞）**。上轮关联版本 v1.9、当前行号和 T4 重复次数修正已确认；阻塞项：设计 §1 第 20 行“修复前旧行号 1950-1954”与当前 `1957-1959` 不匹配——`case KeyCode::A: selectAll(); return true;` 三行对应旧行号应为 **1952-1954**（`:478-481` 插入 5 行整体下移；`1950-1954` 对应当前 `1955-1959` 含 if/switch/case），与本镜像同名记录“1950-1954→1957-1959”同源有误；已同步更正为“1952-1954→1957-1959”，与设计 §2.2 表一致。
- 非阻塞建议：§9 v1.8 修订行中括号列出的为当前行号，已明确“当前行号（…）并标注修复前旧行号”。其余非阻塞观察（T8 记录总数断言、schema 显式负例、CR20261224002 历史行号、既有 tools/Testing 临时文件、CodeEditor 设计约束历史措辞）保持登记后续，不阻塞。
- 修正（设计 v1.9）：设计第 20 行旧行号改 1952-1954；§9 增 v1.9 修订行；§11.3 增第二轮记录；本镜像记录更正并登记；Perf 报告版本头同步；
- 状态：设计器项 closed（临时规避）/ 引擎项 open（设计 v1.9 待第三轮独立代码检视复核；实施/测试/发布/同步未变；未提交/推送）。

#### 2026-12-26 独立代码检视第三轮通过（无阻塞项）与引擎项 closed

- 全新独立只读代码检视会话复核设计 v1.9：**通过（无阻塞项）**。确认第二轮阻塞已完全修正（§1 第 20 行旧行号 1952-1954 与当前 1957-1959、§2.2 表、5 行位移及真实源码一致；requirements 记录同步正确），关联设计 v1.9、T4 4 次迭代、文档结构/修订链完整，无新事实/逻辑/状态矛盾；源码/测试/发布/同步未被本轮文档修改误动（release DLL `23b9588f…`、287 文件零差异、docs 181 一致、权威日志 49/49、三后端 74/74、回归 120 OK/0 FAILED 不变）。
- 非阻塞建议：CR20261224001 §10.8 交叉引用从旧设计 v1.7 更新为现行 v1.10（已同步）；§2.2 注补充版本一致性说明（已同步）；T8 记录总数断言/schema 显式负例/CR24002 历史行号/tools/Testing 临时文件保持后续登记，不阻塞。
- 收尾：设计升至 v1.10 记录第三轮通过并同步 §11.3/§9；CR20261224001 设计升 v1.10 更新 §10.8 引用/状态与修订行；history 同步；引擎项置 **closed**；设计器项保持 closed（临时规避），设计器接入新 DLL 后移除/收窄临时规避并复验（设计器侧执行）。未修改源码/测试/发布/用户手册，未提交/推送。

#### 2026-12-26 测试报告归档整理（设计 v1.11）

- 按用户要求新增 `design/test-reports/` 子目录（含 `README.md` 清单/命名与归档约定），用于存放正式测试、性能与基准报告；原始日志仍留存 `Temp/`、不入库。
- 清查 Temp：正式测试/性能报告遗漏归档项为本 CR `CR20261225001_SelectionPerf.md` 与历史 `CR20261224001_CodeEditor_Perf.md`，已迁入 `design/test-reports/` 并分别更新报告内归档位置/版本头（CR25001 报告版本头当时为现行设计 v1.11，后续同步为 v1.12）。
- 同步更新设计 `CR20261224001_CodeEditor_Design.md`（v1.11 §10.9/修订行）、本 CR 设计（v1.11 §11.4/修订行）、`requirements` 本记录、`design/guidelines/history.md`、`README.md` 中的全部报告路径引用；未改源码/测试/发布产物/用户手册/schema/PropertyNames，未提交/推送，待后续统一归档提交。
- 状态：设计器项 closed（临时规避）/ 引擎项 closed（设计 v1.11）；报告归档待随批次提交。

#### 2026-12-26 设计器联调闭环与 CR 状态同步

- 设计器清单更新 CR20261225001 设计器项为 closed（2026-12-26 联调闭环）：集成引擎 DLL `23b9588f…`、移除延迟光标保护与手册 Ctrl+A 残留限制；大文件可编辑打开/RevealSymbol/切页签/全选清选；auto=2 Debug/Release/发布包均 **1367/0**、auto=1/3/4/5/6 通过、codeeditor_probe/codesyntax_probe/strict PASS、exe SHA256 `6db0b30f…`、docs/release 干净。
- 引擎镜像同步设计器最新「设计器」状态：CR20261223001/23002/23003 由 open 同步为 closed（2026-12-23 联调通过），CR20261224002 设计器项同步为最终复验/移除临时规避状态；同时将对应引擎项更新为联调闭环/双方 closed 口径；核对引擎清单全部 40 条 2026-12 CR 设计器项/引擎项均为 closed，与设计器清单设计器侧一致。
- 同步将 CR20261225001 基准报告版本头更新为现行设计 v1.12（数据未变）。
- 无源码/测试/发布数据/用户手册改动，报告仅同步版本头（数据未变）；未提交/推送。

### CR状态

#### 设计器：closed（2026-12-26 联调闭环：集成引擎 DLL `23b9588f…`，移除延迟光标保护与手册 `Ctrl+A` 限制；大文件可编辑打开/RevealSymbol/切页签/全选清选；auto=2 Debug/Release/发布包均 **1367/0**、auto=1/3/4/5/6 通过、codeeditor_probe/codesyntax_probe/strict PASS、exe SHA256 `6db0b30f…`、docs/release 干净）

#### 引擎：closed（2026-12-26 设计 v1.12：测试/性能报告已归档至 design/test-reports/；独立代码检视三轮闭环通过（无阻塞项）；方案 A 实施、三后端 Debug/Release 74/74、binding probe 49/49、全量回归 120 OK/0 FAILED、Release 发布同步完成；设计器已于 2026-12-26 集成 DLL `23b9588f…` 联调闭环并移除临时规避，双方 closed）

## CR20261226001 EditBox 系输入控件统一文本 Undo/Redo（含 TextArea/CodeEditor 与派生控件）

### 现状

- 引擎 `EditBox`/`TextArea`/`CodeEditor` 均无文本撤销/重做；`Ctrl+Z`/`Ctrl+Y` 未处理。设计器当前只在画布页全局轮询 `Ctrl+Z`/`Ctrl+Y` 操作画布 `commitUndo` 栈，代码编辑器页与输入控件内无文本撤销能力；`EditBox` 系全部文本输入控件存在共同需求。
- 文本修改路径分散：`EditBox::handleEvent`/`insertText`/`deleteSelectedText`；`TextArea::handleEvent`（Return 直接改 `m_text` + `rebuildLines`）/`deleteSelectedText`/`insertTextAtCursor`/`insertText`；`CodeEditor::handleEvent`（`ceApplyTextReplace`/`commitEdit`/`insertText`/`deleteSelectedText`/`paste`）与独立增量行索引/样式 span；`ComboBox`（可编辑）、`NumericUpDown`、`InlineEditBox` 复用 `EditBox`。
- 设计器代码编辑器多标签通过 `SetString("text-content")` 切页签（引擎 `setText` 覆盖当前文本），当前无历史保存/恢复机制；若只在单个控件中保存历史，切换页签会清空该文件撤销栈。

### CR类型：requirement

### 修订记录

#### 2026-12-26 初次提交CR（用户确认口径：引擎侧统一实现）

- 建议/要求：
  1. **共享历史组件放在 EditBox 层**（不能只做在 `EditBox::handleEvent`）：由 `EditBox` 持有可复用文本编辑历史（增量为单位，不得每键整篇快照），并提供统一公开 API（建议 `canUndo()/canRedo()/undo()/redo()/clearUndoHistory()`）及 C ABI/Binding/DynamicApi/发布头导出；`EditBox`、`TextArea`、`CodeEditor` 及可编辑派生控件（可编辑 `ComboBox`、`NumericUpDown`、`InlineEditBox`）统一支持；`setText`/打开/外部重载/清空文档为历史边界（清空历史、不作为可撤销步骤），保存不清历史；只读状态下禁止编辑/undo/redo。
  2. **全部用户编辑路径统一入历史**：键入/IME 提交（一次提交算一步）、Backspace/Del、粘贴/剪切、Return、`insertText`/`deleteSelectedText` 等；连续单字符输入/退格合并为一步，粘贴/删除/回车等单步；每步保存替换区间/删除与插入片段及前后光标/选区，撤销/重做后恢复光标/选区并确保可见；步数与总字节数设上限并采用具名常量（适配 2MB 文件）；`CodeEditor` 撤销/重做应走 `ceApplyTextReplace` 增量路径而不是 `setText` 全量重建，样式 span/行索引/滚动保持一致。
  3. **快捷键与宿主路由**：聚焦的可编辑文本控件内部处理并消费 `Ctrl+Z`、`Ctrl+Y`、`Ctrl+Shift+Z`（只读/历史空不误消费或按引擎设计返回）；同时提供宿主可查询“当前聚焦控件是否文本输入/可撤销/可重做”的 C ABI/Binding 能力（或等价接口），供设计器把“编辑→撤销/重做”和全局快捷键按焦点路由到文本控件/画布，避免输入框内按 `Ctrl+Z` 同时触发画布撤销；undo/redo 后必须触发既有 `text-changed`（一次），让设计器刷新脏标记/页签 `*`/窗口标题 `*`。
  4. **多标签历史保真**：提供历史状态保存/恢复能力（可用不透明快照/句柄等等价机制，需覆盖 C ABI/Binding 与设计器 `CodeEditor` 切页签场景），使设计器在 `setText` 切换文档前后可保存/恢复各页签 undo/redo 栈；若引擎认为接口需调整可先出设计评审（不得默认丢弃切页签历史）。
  5. **派生控件语义**：`NumericUpDown` 格式化值回写/数值提交、`ComboBox` 选项选择与文本程序化回填不作为撤销步骤，提交后文本历史按设计边界重置；可编辑 `ComboBox` 用户键入可撤销；不得破坏既有 `onTextChanged`/`onEnter`/值提交回调契约。
  6. 同步设计/文档/截图/导航与 C ABI/Binding/DynamicApi/PropertyNames（如有新增）/release；遵守三后端/回归/独立检视流程。
- 验收：
  - `EditBox`/`TextArea`/`CodeEditor`（及可编辑派生控件）键盘输入、退格/删除、粘贴/剪切、IME 提交后可撤销/重做，光标/选区/滚动正确，连续键入合并、单步边界与内存上限符合设计；
  - 只读拒绝编辑与撤销；保存不清历史；`setText`/外部重载清历史；切换标签恢复各自历史；undo/redo 后 `text-changed` 与设计器脏状态/页签星号/标题星号同步；
  - `CodeEditor` 2MB 文本输入/撤销性能满足约定，样式未丢失/错位，行索引/绘制正确；
  - 聚焦文本控件消费 `Ctrl+Z/Ctrl+Y/Ctrl+Shift+Z`，宿主可通过查询接口正确路由菜单状态/快捷键，画布不被误撤销；
  - 三后端 Debug/Release 专项与 `test_release_binding_probe`/全量回归/validator strict 通过；设计器联调新增 auto 断言覆盖输入控件/代码编辑器 undo/redo、菜单/快捷键路由、多标签历史与只读边界。


#### 2026-12-26 引擎分析与设计 v1.0（待设计器与用户评审；未实施）

- 设计文档：`design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.0（待评审）。
- 分析：核对 EditBox/TextArea/CodeEditor 编辑路径分散（TextInput/insertText/deleteSelectedText/Backspace/Del/paste/cut；TextArea Return 直接改 m_text；CodeEditor ceApplyTextReplace 增量+清 span；派生 ComboBox/NumericUpDown/InlineEditBox）、`setText` 无历史边界、无 Ctrl+Z/Y 处理、无焦点路由、无多标签历史快照；提出 EditBox 层共享增量历史（TextEditHunk/Entry、`kUndoMaxSteps=256`/`kUndoMaxBytes=8MiB`、连续单码点键入/Backspace 合并、统一多 hunk 事务入口、各控件虚 apply/增量路径）、C++/C ABI/Binding/DynamicApi/发布头 API（canUndo/canRedo/undo/redo/clearUndoHistory、快照保存/恢复/销毁、GetFocusedEditInfo 焦点路由）、setText/派生回填边界、快捷键矩阵、三后端/2MB 性能测试计划、用户手册计划与 9 项待确认事项。
- 状态：设计器项 open / 引擎项 open（设计 v1.0 待设计器与用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.1（吸收独立文档检视第一轮修订；待第二轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.1。
- 修订：按第一轮独立文档检视 7 项阻塞修订——①`startAfter` 为仅此前 hunk 前缀和、单 hunk `startAfter==startBefore`，统一正向/重做 `startBefore` 降序、撤销 `startAfter` 降序；②`notifyTextChangedOnce` 虚 hook 保留 CodeEditor `textChangedEventCount` 每次 +1；③公开 `isUndoRedoAllowed()`（基类/ComboBox/只读 NUD 自身 `m_readOnly` 判定）供 `GetFocusedEditInfo.editable` 使用；④只读/不可编辑下除 `setText` 外全部交互/程序化/C ABI 编辑入口拒绝并修复 NUD 隐藏只读漏洞；⑤明确 TextArea Return 插 `\n` 不删选区/不触发 `onEnter`、CodeEditor Return 替换选区不触发 `onEnter`、`TextArea::insertTextAtCursor` 语义与新增单步历史/回调；⑥修正 ComboBox `restorePreviousSelection`（非可编辑取消弹窗写 `m_text`）边界；另吸收无断言 `ownsControl+dynamic_cast` C ABI 跨实例、派生合并断点、TextArea 去重复 `rebuildLines`、快照/undo 校验分述、`ensureSelectionVisible` 落点、测试/性能口径（20+ 样本、Temp 日志、正式报告 `design/test-reports/`）、文档/截图明确说明与 10 项确认。
- 状态：设计器项 open / 引擎项 open（设计 v1.1 待第二轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.2（吸收第二轮独立文档检视修订；待第三轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.2。
- 修订：按第二轮独立文档检视 4 项阻塞修订——①`GetFocusedEditInfo` 明确与 `keyboardTarget` 一致的多视口解析（owner 自身焦点优先，否则 `activeViewport` 焦点；子视口实例取自身），新增无断言 `findEditBoxNoAssert`（本实例 + 直接子视口）使 owner 实例可直接操作子视口控件，所有新 EditBox API 统一，T9/T12 增子视口用例；②`undo()/redo()` 明确先摘出条目并完成对侧栈/字节/`m_mergeOpen` 迁移与文本/选区更新，最后再 `notifyTextChangedOnce()`，回调返回后不再读写栈；新增 `m_inUndoRedo` 守卫禁重入，回调内 `setText`/`clearUndoHistory` 结果不被覆盖；③新增受保护非虚 `commitInsertText(text, typing)`/`insertTextFromTyping` 区分 TextInput（`TypingInsert`）与程序化/paste（`None`）且不改变公开 `insertText` 虚签名；补 TextArea TextInput 路径与 CodeEditor Backspace `TypingBackspace`/Return 等分类；④明确 `commitTextEdit` 净零（空 hunk 或全部 `removed==inserted`）立即返回 false 且不修改文本/选区/历史/redo/bytes/mergeOpen、不回调；CR26002 单行相同空格串分支自行更新三字段/ensure/断合并组。另吸收只读入口守卫（cut 先判模式不写剪贴板、C ABI Cut/Paste/Delete 返回 0）、TextArea 保留 `loadFontInternal()`、NUD 非法文本恢复与 `onFocusLost` 清历史/只读早退事实、快照内存口径、`EditBoxTestAccess` 白盒断言、样本 `CodeEditorSample::Generate(2MiB,20000,8192)`、文档只读语义与发布头比对、ComboBox/Inline/快捷键等建议。
- 状态：设计器项 open / 引擎项 open（设计 v1.2 待第三轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.3（吸收第三轮独立文档检视修订；待第四轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.3。
- 修订：按第三轮独立文档检视 4 项阻塞修订——①新增 `commitSelectionOnly(after)` 净零选区收敛（写三字段+ensureSelectionVisible+breakUndoMergeGroup，无历史/无回调/不动栈）；`commitInsertText` 在选区文本与输入文本字节相同（键入/IME/paste）时不调用 `commitTextEdit` 而走 `commitSelectionOnly`，CodeEditor 选中 `\n` 按 Return 同文本分支同样处理（T2/T5）；②既有 C ABI `EditBoxCut/Paste/DeleteSelectedText` 迁移 `findEditBoxNoAssert` 并以 `isUndoRedoAllowed()` 守卫，非法/无关/只读/不可编辑/禁用/隐藏返回 0 且无副作用、Debug 不 assert；程序化入口与 `commitTextEdit` 统一用 `isUndoRedoAllowed()`；③区分自由文本编辑入口与 ComboBox 选项选择/程序化回填路径：选项路径（selectItem/cycleSelection/下拉/可编辑 Return 命中/setSelectedIndex/setSelectedValue/setItems/clearItems/removeItem/setText/restorePreviousSelection）在非可编辑与可编辑+只读下均允许、修改文本或触发 onSelectionChanged 前统一 `resetOptionHistory()` 清历史/断合并组、不入撤销步；`setEditable` 双向实际变化清历史，`setEnable/setVisible` 实际变化断合并组；只读 EditBox/InlineEditBox Return 保留既有 onEnter 回调无文本修改；NUD 只读保持早退且程序化 setValue/stepValue 允许；④`UIEditFocusInfo` 新增 `instance`（control 实际属主实例），Binding 用该实例构造 `ControlState.instance` 使子视口焦点 Control 的通用方法与 owner wrapper EditBox API 均可用（T10/T12）。另吸收 testing.md 三层次测试 T14（独立 `test_cr_edit_undo_redo_cabi.cpp` + fromsource 集成）、hunk/条目元数据预算常量 kUndoHunkMetadataBytes/kUndoEntryMetadataBytes=64 计入 8MiB、GetFocusedEditInfo 空安全/禁用隐藏语义、T13 采样前 resetPerfCountersForTest、文档/措辞（insertText 为受保护 virtual）修订。
- 状态：设计器项 open / 引擎项 open（设计 v1.3 待第四轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.4（吸收第四轮独立文档检视修订；待第五轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.4。
- 修订：按第四轮独立文档检视 1 项阻塞修订——`TypingBackspace`/`TypingInsert` 合并规则改为 hunk 扩展/仅更新 `after` 选区与光标，`entry.before` 保持合并组首步前状态不变；明确 `m_undoBytes` 预算闭包（清 redo 扣除字节、合并按新增片段/元数据增量、入栈计完整预算、淘汰扣减、restore 按公式重算/恢复、失败不变、clearUndoHistory 清零），T1/T2/T5 增连续 Backspace 合并 undo→redo 文本与三字段精确恢复断言，T6/T7 增预算公式一致断言。另吸收：`commitTextEdit` 注释统一 `isUndoRedoAllowed()`；`commitInsertText` 笔误修正与空串边界（typing/无选区 no-op，程序化/paste 带选区沿用删除选区一次事务一次回调，CodeEditor 空串早退保持）；Binding `MakeControlWithInstance` 按 `(instance,handle)` 缓存/不复用异实例旧状态及 T10 场景；CodeEditor `setVisible` 绕过基类须显式断合并组与同值重复写测试；T14 补充 `test_fromsource_cabi.cpp` 需追加解析的导出符号；快照预算措辞统一为 8MiB 总额含元数据；仅 Cut/Paste/Delete 迁移无断言 helper、其余既有访问器保持；T4 TextArea 净零选区断言。
- 状态：设计器项 open / 引擎项 open（设计 v1.4 待第五轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.5（吸收第五轮独立文档检视非阻塞建议；待第六轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.5（第五轮独立文档检视已通过、无阻塞；本版仅吸收非阻塞建议）。
- 修订：①T14 修正 fromsource 现状（`test_fromsource_cabi.cpp` 已含通用 Set/Get 导出 `:161-198`，仅需追加解析 LoadLayout/FindControl/GetInt 及实际调用的新 EditBox 子集符号、Save/Restore 按需 Destroy，完整覆盖由独立 `test_cr_edit_undo_redo_cabi.cpp` 承担）；②`show()/hide()` 直接写 `m_visible` 且 CodeEditor hide/setVisible 绕过 EditBox，需统一在 EditBox show/hide/setVisible 覆写与 CodeEditor 覆写中实际变化断组（T3/T5/T8 补同值重复/变化断言）；③单条超预算清空或淘汰后栈空时重置 `m_mergeOpen=false` 并补 T6；④明确 `commitInsertText` 无选区 `low=cursor`，补 `insertText("")` 边界测试（EditBox/TextArea 带选区删除/无选区 no-op 不回调；CodeEditor 早退）及 editbox/textarea 文档；⑤净零调用方统一改调 `commitSelectionOnly`、`insertText` 受保护 virtual 措辞、restore 失败不改预算/合并组且只读/不可编辑/禁用/隐藏允许 save/restore、快照预算措辞、NUD 基类指针 `setReadOnly` 限制、T12 destroying 防御性检查、交叉引用更新为 CR26002 v1.5；同时修复 `history.md` CR26002 v1.4 记录换行。
- 状态：设计器项 open / 引擎项 open（设计 v1.5 已通过第六轮独立文档检视（无阻塞），待设计器与用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 设计器设计评审：通过（无阻塞项）与引擎设计 v1.6（待用户确认/实施；未实施）

- 评审对象：`design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.5（独立文档检视第六轮通过）；评审意见：`D:/GitSpace/CornerstoneDesigner/Temp/CR20261226001_设计器评审意见.md`。
- 设计器评审结论：**通过（无阻塞项）**，同意按 v1.5 进入用户确认后实施；§8.2 十项待评审确认项全部确认（API/多视口 `GetFocusedEditInfo`/合并规则/256 步与 8MiB 预算/只读不可编辑禁用隐藏边界/快捷键与宿主路由/快照指纹与多标签流程/派生控件语义/回调归一化/性能门禁/文档测试发布）；源码核对 `EditBox/TextArea/CodeEditor/ComboBox/NumericUpDown/InlineEditBox/Bench/UICornerstoneAPI` 事实与边界成立；无新 schema/PropertyNames 常量、无默认视觉变化。
- 非阻塞实施/集成提醒（不改变架构/接口）：Binding `EditHistoryState` 明确默认构造/不可拷贝/noexcept 移动/`IsValid()/Handle()/Reset()` 供设计器 `Buffer` 按页签持有；多标签切换按 `SaveActiveCursor + SaveHistoryState → setText → ApplySyntaxHighlight/SetEditorCursor → restoreHistoryState → 恢复 scrollX/Y` 顺序并清理陈旧快照；设计器 App 全局 Ctrl+Z/Y 轮询按 `GetFocusedEditInfo.control` 有效（含只读/不可编辑/禁用/隐藏）不撤画布、编辑页菜单直调 `EditBoxUndo/Redo(m_edit)`；`text-changed` 归一化对设计器 `OnTextChanged`/auto=2 断言影响联调时更新；T13 不含回调重提 span，设计器另测完整编辑帧耗时；`MakeControlWithInstance` 缓存约束需落实。
- 引擎处理：设计文档升 v1.6（§4.1.3 吸收 `EditHistoryState` 存储契约、T10 增默认构造/Reset/noexcept 移动断言、§8.2 记录设计器评审、§9/§10 补记录），不改变已验证算法/接口语义；状态：设计器项 open（设计评审通过，待引擎实施交付/联调）/ 引擎项 open（设计 v1.6 待用户确认/实施；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎实施/自检/发布同步/独立检视完成（CR20261226001）

- 设计文档：`design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.7（§11 实施与验证记录/§11.3 检视修复记录）；性能报告 `design/test-reports/CR20261226001_UndoRedo_Perf.md`。
- 实施：EditBox 不透明 HistoryState（cpp 内定义）+ protected 内部 hunk/entry/枚举 + restore 全量 validateHistoryState + 标准 FNV-1a；统一增量历史/多 hunk/合并/预算/快照/C++ API；TextArea/CodeEditor 收口（CodeEditor 多 hunk 非跨行批处理+等长 hunk 行宽失效）；ComboBox/NUD 选项回填清历史/只读/断组；C ABI 9 新函数+`UIEditFocusInfo.instance`+无断言 `findEditBoxNoAssert`；Binding `EditHistoryState`/`FocusedEditInfo`/`MakeControlWithInstance` 缓存修正/旧 DLL 缺符号安全；ThemeStyle 布局显式 tab-width 整数采集；文档/README/API 映射/CR24001/CR25001 引用同步。
- 测试：标准 C++ `test_cr_edit_undo_redo` Debug/Release **185/185**（含 T7 缩短快照恢复与 T13 2MB 性能：SDL3 Release median 0.48–0.78ms / p95 0.53–1.08ms，参考门禁通过；SFML/raylib 记录；`design/test-reports/CR20261226001_UndoRedo_Perf.md`）；集成 `test_fromsource_cabi` JSON 布局 EditBox/TextArea/CodeEditor + undo/redo/焦点/Tab 冒烟三后端通过；独立 C ABI `test_cr_edit_undo_redo_cabi` Debug/Release **59/59**（空/非 EditBox/跨实例/只读/禁用/隐藏/多视口；剪贴板副作用由 C++ FakeClipboardInputBackend 覆盖）；`test_release_binding_probe` Debug/Release **84/84**（含 T10 多视口缓存实例一致性）；三后端 SFML/raylib 专项（`test_cr_edit_undo_redo` 185/185、`test_cr_text_tab_indent` 123/123、CABI 59/59 & 44/44、`test_fromsource_cabi`、`test_cr_code_editor` 161/161、`test_cr_theme_explicit_text` 107/107、`test_cr_theme_bool` 16/16、`test_cr_focus_ring_source` 75/75、`test_editbox`、`test_tabcontrol` 通过）；全量 SDL3 Debug 回归 124 OK / 0 FAILED（`testing_scripts/run_regression.sh`）。
- 发布：`check_release_headers.py --submodule-root` PASS（803 常量）；Release 三后端 DLL/tools 与 `release/`、设计器 `subModules/UICornerstone/` 同步（保留 `.git`/`LICENSE`/`README.md`）；哈希 DLL `cfc9e979…`、UIBackend_sdl3 `f92d0e98…`、UIBackend_sfml `26d8c008…`、UIBackend_raylib `5e995a41…`、validator `339bc284…`、schema `3ad7f4ef…`、part-types `26cc98f0…`、PropertyNames `90a6a080…`（803）、API 头 `fbc02ce9…`、Binding 头 `04e8e8a0…`。
- 独立代码检视：共 4 轮全新独立只读会话；第 1 轮不通过（4 阻塞/7 非阻塞）、第 2 轮不通过（1 阻塞）、第 3 轮不通过（3 文档阻塞）均已按 §11.3 修复；第 4 轮通过（无阻塞）。
- 状态：设计器项 open（待设计器联调验收）/ 引擎项 closed。

#### 2026-12-30 引擎镜像同步设计器侧闭环状态（设计器项 closed）

- 按设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` 同步：设计器已完成本 CR 联调验收/独立检视闭环并将设计器项置 closed；引擎侧镜像设计器项状态为 closed、引擎项保持 closed；未改引擎源码/测试/发布产物。

### CR状态

#### 设计器：closed（2026-12-27 联调闭环：引擎交付检视通过；tabWidth/多页签历史/只读边界/焦点路由/DialogFocus/JSON prop_color/子视口 ColorPicker 接入；auto=2 Debug/Release/发布包 **1408/0**、auto=4 **98/0**、auto=1/3/5/6/7 通过、strict/release 干净、exe `f571ea03…`）
#### 引擎：closed

## CR20261226002 TextArea/CodeEditor Tab/Shift+Tab 空格制表位缩进（tab-indent/tab-width）

### 现状

- 引擎 `Bench::handleEvent()` 在子控件派发前拦截全部无修饰 `Tab` 用于焦点遍历（`Shift+Tab` 反向焦点遍历，`Ctrl+Tab` 跨焦点作用域切换）；`CodeEditor::handleEvent()` 对 Tab 返回 `false` 保留焦点遍历，`TextArea` 同样不处理 Tab 缩进。
- 引擎没有制表位/空格缩进逻辑，也没有 `tab-indent`/`tab-width` 属性；现有文本中的 `\t` 也不做制表位展开渲染。设计器 `CodeEditor` 选项当前只有字体/字号/行高/行号/当前行高亮。

### CR类型：requirement

### 修订记录

#### 2026-12-26 初次提交CR（用户确认口径：TextArea 共享实现，CodeEditor 默认开启）

- 建议/要求：
  1. **能力放在 TextArea 层共享**：`TextArea` 提供空格制表位缩进/反缩进能力，`CodeEditor` 复用/覆写自身增量文本应用路径；新增属性建议 `tab-indent`（bool）与 `tab-width`（int，默认 4，限制合理范围如 1..16 并做 schema/validator 检查；非法值拒绝/回退按设计）；`TextArea` 默认 `tab-indent=false`（保留普通多行表单 Tab 焦点流转），`CodeEditor` 默认 `tab-indent=true`；`PropertyNames`/schema/validator/LayoutParser/C ABI/Binding 属性读写随引擎设计同步。
  2. **Tab 行为**（可编辑、聚焦、`tab-indent=true`）：无 Ctrl 的 `Tab` 插入**空格**并“对齐到下一个制表位”：按当前行光标前列（UTF-8 安全，已有 `\t` 的处理按设计明确；不得插入字面 `\t`），补到 `tab-width` 的下一个整数倍（已在制表位上则补一个 `tab-width`）；替换当前选区按普通插入语义处理；多行选区按 Tab 对覆盖的每一行按同一制表位规则补空格；一次缩进作为统一 undo/redo 的一步并只触发一次 `text-changed`。
  3. **Shift+Tab 反向缩进**：可编辑、聚焦、`tab-indent=true` 时由控件消费；无选区时对当前行退一级，有选区时对选区覆盖到的行整体退一级：去掉行首最多 `tab-width` 个空格（可包含 1 个前导 `\t` 的等价缩进，按设计明确）；同步调整选区与光标/滚动，一次 undo 步骤，只触发一次 `text-changed`。
  4. **焦点导航边界**：仅 `Ctrl+Tab`/`Ctrl+Shift+Tab` 保留引擎跨作用域焦点导航；`Tab`/`Shift+Tab` 在可编辑且 `tab-indent=true` 的 TextArea/CodeEditor 中由控件消费，不再触发表单焦点遍历；只读控件或 `tab-indent=false` 的 TextArea 保持原有 Tab 焦点行为；普通 `EditBox`/`ComboBox`/`NumericUpDown` 的 `Tab=提交并切焦点`、`Shift+Tab` 反向焦点行为不变；`Bench::handleEvent` 的焦点遍历需在根部 Tab 拦截前给可消费控件一个明确入口，不破坏既有 Tab 提交/焦点回退测试。
  5. **范围边界**：本次不要求将既有文本中的 `\t` 渲染为制表位宽度（不插入 `\t`；已有 `\t` 的视觉展开可另立 CR/后续评估）；不包含 Enter 自动续进/括号匹配/多光标等。
  6. **设计器后续接入**：`CodeEditorOptions`/`designer_settings.json` 增加 `codeEditor.tabWidth`（默认 4）、“编辑→选项…”增加缩进宽度配置并应用到 CodeEditor 属性；`auto=2`/词法/像素回归、文档与截图同步。
- 验收：
  - `TextArea`/`CodeEditor` 聚焦可编辑时：Tab 在空白/行首/行中/选区/多行选区按制表位补空格，Shift+Tab 单行/多行退一级，光标/选区/滚动与 undo 记录正确，无 `\t` 插入；
  - `tab-width` 可配置（各合法值边界、非法配置处理）、`tab-indent=false`/只读/`Ctrl+Tab`/`Ctrl+Shift+Tab` 焦点导航符合预期；普通 EditBox 行为零回归；
  - 三后端 Debug/Release 专项、绑定探针、全量回归、schema/validator 正负例通过；设计器接入后选项持久化/引擎属性/auto 断言与用户手册/设计文档同步并通过独立检视。


#### 2026-12-26 引擎分析与设计 v1.0（待设计器与用户评审；未实施）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.0（待评审）。
- 分析：核对 `Bench::handleEvent` 根部 Tab 拦截/Ctrl+Tab 作用域、`commitEditOnTab`、TextArea/CodeEditor Tab 未处理；提出 TextArea 共享 `tab-indent`（false）/`tab-width`（4，合法 1..16）、CodeEditor 默认 `tab-indent=true`；`PropertyNames`/schema（text-area/code-editor）/part-types/LayoutParser/validator/通用 C ABI/Binding 属性通道；逻辑列（UTF-8 码点计数、已有 `\t` 按制表位推进）、Tab 空格制表位（单行选区替换、多行每个覆盖行按前导列补空格、空行补 `tabWidth`）、Shift+Tab（行首 `\t` 删 1 个/空格最多 `tabWidth`）、选区/光标映射、`ControlImpl::handleTabKey` + Bench 根入口（Ctrl+Tab 不变、普通 EditBox 行为不变）、CodeEditor `ceApplyTextReplace` 增量与 CR20261226001 多 hunk 统一历史一步/一次 `text-changed`、三后端测试/文档/截图与 8 项待确认事项。
- 状态：设计器项 open / 引擎项 open（设计 v1.0 待设计器与用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.1（吸收独立文档检视第一轮修订；待第二轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.1。
- 修订：按第一轮独立文档检视 5 项阻塞修订——①明确 `CodeEditor` 自身 `setBoolProperty/getBoolProperty/setIntProperty/getIntProperty` 覆写回退 `EditBox::`，须显式处理 `kTabIndent/kTabWidth`（其余键仍回退 EditBox，不整体切 TextArea 以免暴露 word-wrap/auto-scroll）、补 T1/T7 CodeEditor 属性断言；②多行 Tab 改在每行前导 ASCII 空白游程末尾 `wsEnd` 补空格到下一制表位，增混合前导（`\t   `、` \t `、`  \t` 等）示例/用例；③选区/光标三字段 `selectionStart/selectionEnd/cursor` 分别统一映射（不假设 cursor==selectionEnd），覆盖鼠标反向拖动；④含 `\n` 选区判定（`find('\n',low)<high` / `lineOf(low)!=lineOf(high)`）与覆盖行 `lineOf(low)..lineOf(high-1)` 明确，补含换行/行首/末尾空行测试；⑤多 hunk 正向/重做 `startBefore` 降序、undo `startAfter` 降序并经 `ceApplyTextReplace` 增量；另吸收架构选型表、无变化 no-op、`release/include/PropertyNames.h` 与子模块头同步、必做可复现截图与 `manual_shots` 键盘注入/独立探针、行号/路径、`--strict` 笔误、Temp 输出、混合空白示例、方法表条目等建议；确认项 8 条。
- 状态：设计器项 open / 引擎项 open（设计 v1.1 待第二轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.2（吸收第二轮独立文档检视修订；待第三轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.2。
- 修订：按第二轮独立文档检视 4 项阻塞修订——①§2.1/§3.1 清除多行“行首补空格”旧目标与旧布局“行为完全不变”矛盾表述；②`columnAt` 采用与 `CodeEditor::ceUtf8SeqLen` 一致的严格 UTF-8 序列长度规则并明确与 `EditBox::getUtf8CharLength` 差异，补非法/不完整/码点内偏移/`lineEnd`/clamp 确定性定义；③明确 `selectionLow==wsEnd` 新增空格不纳入选区、`selectionHigh==wsEnd` 新增空格纳入选区，公式对键盘反向 `selectionStart>selectionEnd` 与鼠标反向拖动均成立；④明确非空选区永不可能覆盖末尾空行、`"ab\n"` `[0,3)` 仅覆盖 line0、无选区光标在末尾空行时在光标处插空格；同步单行相同空格串分支不调 `commitTextEdit` 直接更新字段/ensure/断合并组，Shift+Tab 无 hunk 断合并组。另吸收必做截图与 `_keys` 键盘事件注入、testing.md 三层次测试（新增 T13 独立 `test_cr_text_tab_indent_cabi.cpp`/集成追加）、测试子类/`EditBoxTestAccess` 可访问性、TextArea 多 hunk 单趟构建/20k 性能实测评估、扩展 `check_release_headers.py` 覆盖 `release/include` 与子模块 `include`、ComboBox T8b 移除、行号/笔误/README 归属修订。
- 状态：设计器项 open / 引擎项 open（设计 v1.2 待第三轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.3（吸收第三轮独立文档检视修订；待第四轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.3。
- 修订：按第三轮独立文档检视 2 项阻塞修订——①接入 `src/ThemeStyle.cpp`：`isKnownBoolThemeKey` 增 `kTabIndent`（`captureExplicitFromJson` 捕获显式布尔并支持主题规则 `"0"/"1"` 布尔消歧）、`captureExplicitFromJson` numericKeys 增 `kTabWidth`、`UICornerstone_SetBool`/`SetInt` 对两键记录 `recordExplicitBool`/`recordExplicitNumber`，`replayExplicit` 数值 float 失败回退 int；主题规则可写两键且显式 JSON/C ABI 优先（ApplyTheme/RefreshResponsiveTheme/SetThemeVariant 后保持），新增 T14 主题显式优先级测试、`docs/theme.html` 文档与实施项；②新增 `snapUtf8BoundaryForward` 工作值规范化：合法多字节 UTF-8 码点内部偏移单调向后对齐到码点结束边界，三字段（cursor/selectionStart/selectionEnd）同规则映射，实际编辑写回、Shift+Tab 无 hunk 不写回；非法/不完整字节按单字节单元不视为可拆分码点；补 `"你"`/`"你a"` 码点内光标/选区及非法字节用例，§2.1/§3.2.1/§3.2.2/§3.2.3/§5.6/§7 同步。另吸收 TextArea 单趟撤销构建配方/`loadFontInternal` 后 `rebuildLines`/`m_lastTextForRebuild`、CodeEditor 20k 行多 hunk Release SDL3 参考机 ≤100ms 条件验收（超限实施阶段改批处理并记录）、单行相同空格串走 `commitSelectionOnly`、manual_shots `_keys` LoadLayout 前剥除/注册 README/顺序可配置/ProcessEvents 约束、`test_fromsource_cabi.cpp` 需新增 LoadLayout/FindControl/Set/Get 导出解析及测试注册、`code-editor.html:20,236-244` 过时说明与 `theme.html` 更新、引用/笔误修订。
- 状态：设计器项 open / 引擎项 open（设计 v1.3 待第四轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.4（吸收第四轮独立文档检视非阻塞澄清；待第五轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.4。
- 修订：第四轮独立文档检视通过（无阻塞），吸收其非阻塞澄清——①主题 `tab-indent` 支持 JSON 布尔 true/false、字符串 `"true"/"false"` 与 `"0"/"1"`（裸数字 0/1 不支持）；`tab-width` 须 1..16 整数，`ThemeStyle::applyValue`/`replayExplicit` 校验拒绝 2.5 截断、`captureExplicitFromJson` 仅合法整数记录显式、`explicitValueMatches` 增 `kTabWidth`（主题未声明/值相同跳过 replay；值不同仍先主题后显式回放），T14 更新；②明确 `entry.before` 保存操作前原始三字段、规范化仅在局部工作值，实际编辑 `after` 基于工作值写回，undo 完整还原原始字段（T2 增断言）；③补 Shift+Tab 无 hunk 不写回与带缩行写回测试（`"你"`/`"    你"`，T2/T5）；④T13 修正 `test_fromsource_cabi.cpp` 现状（已含通用 Set/Get 导出，需追加 LoadLayout/FindControl/GetInt）与 §8 表述；⑤澄清 `lineEndOfSeq`、共享纯函数建议、“返回原值”措辞、`setSelection(1,2)` cursor 说明、工作值 `s!=e` 判定、`docs/theme.html` 小节表述、`check_release_headers.py` 均与核心比对、`"a\nb"` 仅选 `\n` 期望值。
- 状态：设计器项 open / 引擎项 open（设计 v1.4 待第五轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.5（吸收第五轮独立文档检视修订；待第六轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.5。
- 修订：按第五轮独立文档检视 2 项阻塞修订——①修复 `design/guidelines/history.md` v1.4 记录被真实换行截断（恢复字面 `"a\nb"` 与 `\n` 单条完整记录）；②修正 T14/§3.1：`explicitValueMatches` 仅在主题未声明 `tab-width` 或主题值与显式值相同时跳过 `replayExplicit` setter；主题值不同时每次 `ApplyTheme` 仍按既有 `applyValue`→`replayExplicit` 顺序在单次 applyOne 内允许两次 setter（applyOne 仅 base/variant 各一次，base+variant 可多于两次），最终恢复显式值（T14 拆 T14/T14b 两场景，不再要求不重复触发）。非阻塞吸收：修正/补充主题 `tab-indent` 支持形式说明（JSON 布尔、字符串 `"true"/"false"` 与 `"0"/"1"`；裸数字 0/1 不支持并加负例）；§3.2.2 选区判定统一使用规范化工作值 `s!=e`/`low<high`；T14 加裸数字负例与 T14b 显式回放语义。
- 状态：设计器项 open / 引擎项 open（设计 v1.5 待第六轮独立文档检视；后续经 v1.6/v1.7 修订并通过第八轮独立文档检视，待设计器与用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.6（吸收第六轮独立文档检视记录一致性修订；待第七轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.6。
- 修订：按第六轮独立文档检视 2 项阻塞修订——①统一 v1.4/v1.5 记录口径（设计 §9 v1.4 改为支持 JSON 布尔 true/false、字符串 `"true"/"false"` 与 `"0"/"1"`，裸数字 0/1 不支持；v1.5 表述改为修正/补充说明；requirements/history v1.5 同步）；②§4 文档计划 `docs/theme.html` 小节补全字符串 `"true"/"false"` 写法，与 §3.1/T14/§7 一致。非阻塞吸收：§3.2.3 明确映射公式成员名均指规范化工作值 s/e/cursor；T14 裸数字负例明确断言初始相反值（TextArea 默认 false 写裸 1 仍 false、CodeEditor 默认 true 写裸 0 仍 true）；T14b/§3.1 两次 setter 限定单次 applyOne（applyOne 仅 base/variant 各一次、media/container 同一 applyOne 内合并，base+variant 可多于两次，测试只断言最终值不精确计数）；T6 明确非消费场景控件 handleEvent 返回 false、Bench 返回 true，仅断言焦点/缩进一致；§3.1/§4 精确描述 check_release_headers 现有检查范围（binding/tools/submodule/可选 generated）与缺口（release/include、submodule include）。
- 状态：设计器项 open / 引擎项 open（设计 v1.6 待第七轮独立文档检视与设计器/用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎设计 v1.7（吸收第七轮独立文档检视记录一致性修订；待第八轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.7。
- 修订：按第七轮独立文档检视 1 项阻塞修订——补齐 `design/guidelines/history.md` v1.5 记录为“主题 tab-indent 支持形式修正/补充说明（JSON 布尔、字符串 `"true"/"false"` 与 `"0"/"1"`；裸数字 0/1 不支持并加负例）”并保留 §3.2.2 工作值措辞；修正设计 §10 第五轮记录“补字符串”表述，使 v1.6 三处“同步”陈述属实。非阻塞吸收：§3.1/T14/§7/§9 v1.5/requirements/history 明确两次 setter 为单次 applyOne 内，applyOne 仅 base/variant 各一次（media/container 在同一 applyOne 内合并，applyControl 末尾另有 replayExplicit），base+variant 可多于两次且不断言精确计数；§3.1 明确 explicitValueMatches kTabWidth 仅 1..16 整数/getIntProperty 等值比较、applyValue/replayExplicit 在 setter 前基于原始数值校验整数避免截断；T6 明确 Bench 根拦截返回 true 不读取控件 handleEvent 返回值；§4 补 --fix 现状只写 binding/tools、扩展增加 release/include。
- 状态：设计器项 open / 引擎项 open（设计 v1.7 已通过第八轮独立文档检视（无阻塞），待设计器与用户评审；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 设计器设计评审：通过（无阻塞项）与引擎设计 v1.8（待用户确认/实施；未实施）

- 评审对象：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.7（独立文档检视第八轮通过）；评审意见：`D:/GitSpace/CornerstoneDesigner/Temp/CR20261226002_设计器评审意见.md`。
- 设计器评审结论：**通过（无阻塞项）**，同意按 v1.7 进入用户确认后实施；§7 八项待评审确认项全部确认（属性与默认/1..16、CodeEditor 四覆写仅转发两键、ThemeStyle 显式优先与支持形式、严格 UTF-8 逻辑列/规范化/entry.before、Tab 单行替换/多行 wsEnd/三字段映射、Shift+Tab 退一级与无 hunk 不写回、Bench Tab 入口与普通控件不变、依赖 CR26001 先/同批、20k 行 ≤100ms 条件验收、三层次测试与文档/必做 `_keys` 截图）；与用户确认口径一致。
- 非阻塞实施/集成提醒（不改变架构/接口）：设计器交付后新增 `CodeEditorOptions`/`designer_settings.json` 的 `codeEditor.tabWidth` 与“编辑→选项…”缩进宽度并应用 `m_edit.SetInt(PropertyNames::kTabWidth, ...)`；属性面板 TextArea 保持默认 false；`PropertyNames` 801→803 同步子模块/发布头并扩展 `check_release_headers` 比对 `release/include`/子模块 `include`；既有依赖 CodeEditor Tab 切焦点的测试改用 `Ctrl+Tab` 或显式 `tab-indent=false`；混合前导 `\t` 字节级 Shift+Tab 语义（如 `"  \t"` 删 2 空格保留 `\t`）与已有 `\t` 不展开渲染需手册写明；20k 行性能超 100ms 须先批处理优化并附数据；`manual_shots` `_keys` 剥除/顺序/ProcessEvents 与截图归档需核对。
- 引擎处理：设计文档升 v1.8（§7 记录设计器评审、§9/§10 补记录），不改变算法/接口；状态：设计器项 open（设计评审通过，待引擎实施交付/联调）/ 引擎项 open（设计 v1.8 待用户确认/实施；未修改源码/测试/schema/release；未提交/推送）。

#### 2026-12-26 引擎实施/自检/发布同步/独立检视完成（CR20261226002）

- 设计文档：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.9（§11 实施与验证记录/§11.3 检视修复记录）；性能报告 `design/test-reports/CR20261226002_TabIndentPerf.md`。
- 实施：PropertyNames `kTabIndent`/`kTabWidth`（801→803）及 release/子模块头同步；TextArea/CodeEditor Tab/Shift+Tab（严格 UTF-8、wsEnd、混合前导、三字段映射、entry.before 原值、无 hunk 断组）；ControlImpl::handleTabKey + Bench 根拦截；LayoutParser/schema/part-types/validator（正例 1 个 + 负例 5 个，共 6 个新增 ctest；总 79/79）；ThemeStyle 显式优先/布尔字符串/整数严格采集；manual_shots `_keys` 与两布局两截图；CodeEditor 多 hunk 批处理性能；文档 figure/示例/事件表/API 映射/CR25001 引用同步。
- 测试：标准 C++ `test_cr_text_tab_indent` Debug/Release **123/123**（Release 20k 行多行 Tab/Shift+Tab/undo：SDL3 39.06/30.68/10.64ms、SFML 60.64/57.09/39.31ms、raylib 19.93/17.86/9.28ms，三后端 ≤100ms；报告 `design/test-reports/CR20261226002_TabIndentPerf.md`）；集成 `test_fromsource_cabi` JSON Tab 缩进冒烟三后端通过；独立 C ABI `test_cr_text_tab_indent_cabi` Debug/Release **44/44**（含空行/反向选区/UTF-8 内部选区/非法字节/Shift+Tab 无 hunk/焦点遍历/布局浮点 tab-width 不占位）；`build/tools` Debug/Release ctest **79/79**；三后端 SFML/raylib 专项全部通过（含 `test_cr_edit_undo_redo` 185/185、CABI 59/59 & 44/44、code_editor 161/161、theme 107/107 等）；全量 SDL3 Debug 回归 124 OK / 0 FAILED（`testing_scripts/run_regression.sh`）。
- 发布：`check_release_headers.py --submodule-root` PASS（803 常量）；Release 三后端 DLL/tools 与 `release/`、设计器 `subModules/UICornerstone/` 同步（保留 `.git`/`LICENSE`/`README.md`）；哈希同 CR26001 记录（DLL `cfc9e979…`、UIBackend_sdl3 `f92d0e98…`、UIBackend_sfml `26d8c008…`、UIBackend_raylib `5e995a41…`、validator `339bc284…`、schema `3ad7f4ef…`、part-types `26cc98f0…`、PropertyNames `90a6a080…`（803））。
- 独立代码检视：共 4 轮全新独立只读会话；第 1 轮不通过（4 阻塞/7 非阻塞）、第 2 轮不通过（1 阻塞）、第 3 轮不通过（3 文档阻塞）均已按 §11.3 修复；第 4 轮通过（无阻塞）。
- 状态：设计器项 open（待设计器联调验收）/ 引擎项 closed。

#### 2026-12-30 引擎镜像同步设计器侧闭环状态（设计器项 closed）

- 按设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` 同步：设计器已完成本 CR 联调验收/独立检视闭环并将设计器项置 closed；引擎侧镜像设计器项状态为 closed、引擎项保持 closed；未改引擎源码/测试/发布产物。

### CR状态

#### 设计器：closed（2026-12-27 联调闭环：tabWidth 设置/选项/引擎属性接入、CodeEditor Tab/Shift+Tab 空格制表位与多页签历史/焦点路由；auto=2 Debug/Release/发布包 **1408/0**、auto=4 **98/0**、auto=1/3/5/6/7 通过、strict/release 干净、exe `f571ea03…`）
#### 引擎：closed

## CR20261227001 TextArea/CodeEditor Tab 缩进列计算未按中文字符等宽显示宽度（宽字符=2 列）

### 现状

- 用户视觉验收（2026-12-27，CodeEditor / CR20261226002）：等宽字体中一个中文字符相当于 2 个英文字符宽度；在含中文字符的行按 Tab 时，补入空格数按中文字符 1 列计算，导致缩进落点与 4 列制表位/实际视觉宽度不符。示例（`tab-width=4`）：光标在 `"中"` 后（显示列 2）按 Tab，期望补 2 空格到显示列 4（`"中  "`），现引擎把 `"中"` 计 1 列 → 补 3 空格（`"中   "`，显示列 5）；`"中文"` 后（显示列 4）期望按既有“位于制表位补一个 tab-width”规则补 4 空格（显示列 8），现计 2 列 → 补 2 空格（显示列 6）。单行选区 Tab 同样按左端列决定空格数，受影响。
- 引擎源码核实（只读）：`D:/GitSpace/UIControls/src/TextArea.cpp:697-720` `taColumnAt` 对所有合法完整多字节 UTF-8 码点统一 `col += 1`（不区分显示宽度）；`:785-802` 无选区/单行选区 Tab 用其计算 `col` 与 `count = tabWidth - (col % tabWidth)`；`:828-830` 多行前导缩进只统计前导 ASCII 空白列；`:862-868` Shift+Tab 仅删行首 `	`/连续 ASCII 空格。CR20261226002 设计 v1.9 §3.2.1–§3.2.2/§4/§7 及测试 T2（如 `"你"` + Tab 期望 3 空格）均按“中文/emoji 等任意完整码点 1 列、不依赖 wcwidth/像素宽”旧口径实现/编写，需随本 CR 更新。
- 影响：`tab-indent=true`（CodeEditor 默认开启）下，任意 `tab-width`（1..16）在含中文字符/全角字符的行末/选区按 Tab 时缩进列不准；多行前导 ASCII 空白缩进与 Shift+Tab 仅涉及空格/`	`，逻辑列推进规则不变，但按显示列计算时仍需保持既有混合 `	`/空行/选区映射语义。
- 引擎仓库对设计器只读；本缺陷按规则登记月度清单，由引擎侧修复/交付，设计器不修改引擎文件。

### CR类型：bug

### 修订记录

#### 2026-12-27 设计器提出（视觉验收）

- 建议/接口：无需新增属性、API 或 C ABI；Tab/Shift+Tab 使用的逻辑列统一改为**等宽显示列**：中文汉字及其他东亚宽/全角字符（East Asian Width W/F，至少覆盖 CJK 汉字、全角标点/全角字符、假名、谚文等）按 2 列；ASCII 可打印字符 1 列；`	` 仍按 `tabWidth - (col % tabWidth)` 推进；非法/不完整 UTF-8 字节保持 1 字节 1 列；UTF-8 边界规范化（不拆分多字节码点/内部偏移向后对齐）、三字段选区映射、一次 undo 步、单次 `text-changed`、单行相同空格串选区分支与无变化分支语义不变。组合字符/零宽/emoji/歧义宽度等请在引擎设计中明确口径并补测试（建议 W/F=2、其余至少保证中文字符按 2 列；采用确定性区间表而非字体像素测量，保持跨后端/性能可测）；同步更新 CR20261226002 设计 §3.2.1/§3.2.2/§4/§7/§11 与引擎文档。
- 预期用例（`tab-width=4`）：`"中|"` Tab → `"中  |"`（补 2 空格，显示列 4）；`"中文|"` Tab → `"中文    |"`（已在显示列 4，按既有“已在制表位补一个 tab-width”规则补 4 空格，显示列 8）；`"中a|"`/`"a中|"` Tab → 各补 1 空格到显示列 4；单行选区 `"中[x]"` 选中 `x` Tab → 替换为 2 空格（`"中  "`）；ASCII `"a|"` 仍补 3 空格；中文前后混合已有 `	` 时按显示列推进到下一制表位；非法/截断 UTF-8 字节仍按 1 字节 1 列；多行选区前导 ASCII 空白缩进/Shift+Tab 退级/UTF-8 内部偏移规范化用例保持既有语义。
- 测试/验收：请引擎更新 `test_cr_text_tab_indent`（修订 T2/T3/T5/T12/T13 等受旧“中文=1 列”期望影响的断言，增加中文/全角/混合 `	`/单行选区/UTF-8 边界用例，覆盖 TextArea 与 CodeEditor 真实按键路径及三后端）、`test_cr_text_tab_indent_cabi` 与 binding probe；保持 20k 行 Tab/Shift+Tab/undo 性能门禁（对应报告 ≤100ms，宽字符判定用 O(1)/区间查表）；同步引擎设计文档/截图/文档/release 与 submodule 交付并通知设计器。设计器收到交付后同步 DLL/头/发布包，补 `auto=2` 中文 Tab 缩进回归断言并复验；当前设计器侧不改源码/发布物。

#### 2026-12-27 引擎分析与设计 v1.0（待独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.0（待评审）。
- 分析：核实 `src/TextArea.cpp:697-721` `taColumnAt` 对合法完整多字节 UTF-8 码点统一 `col += 1`（`:717`），无选区 Tab（`:785-786`）、单行选区 Tab（`:800-801`）、多行 `leadCol`（`:828-830`）均复用该列值；Shift+Tab（`:853-896`）不依赖列宽，多行 `wsEnd` 只扫描 ASCII `' '`/`\t`。提出确定性等宽显示列规则（Unicode 15.0.0：EAW W/F=2、General_Category Mn/Me/Cf=0 且优先于 W/F（含 7 个重叠组合记号）、ASCII 除 Tab=1、其余含歧义/半角=1、非法/不完整 UTF-8 字节每字节=1；`\t` 按 `tabWidth - (col % tabWidth)`，不按字体像素/locale；多码点 emoji 按码点求和、不做 grapheme cluster，`❤\uFE0F`=1、`😀\u200D👍`=4）。采用内置 O(1) 两级分页静态表（`src/UnicodeWidthTable.h`，Unicode 15.0.0 固定，105 页，31,232–35,584B 约 30.5–34.75KiB）与生成/校验脚本 `testing_scripts/gen_unicode_width_table.py`（`--check`）；仅修订 `taColumnAt`（`taStrictUtf8SeqLen` 传 `lineEnd`）并保持 CR26002/CR26001 的 UTF-8 边界规范化、三字段选区映射、单行相同空格串/无 hunk 分支、单 undo 步/单次 `text-changed`、CodeEditor 增量/批处理、属性/主题/schema/ABI/Binding 不变。列出预期示例（`"中"`→2 空格、`"中文"`→4 空格、`"中a"`/`"a中"`→1 空格、`"中x"` 选区→2 空格、`"中\t"`/`"\t中"`、全角/假名/谚文/emoji/零宽/歧义/非法字节）、测试更新（`test_cr_text_tab_indent` T2/T3/T4/T5/T8/T9/T12/T13、C ABI、fromsource、binding probe、三后端）、20k 行性能门禁与宽字符单行记录、CR26002 设计 v1.10/用户手册/属性速查/新截图/README/性能报告/release 同步计划及 5 项待确认事项。
- 状态：设计器项 open / 引擎项 open（设计 v1.0 待独立文档检视与设计器/用户评审；未修改源码/测试/用户手册/截图/schema/release（仅产出本 CR 设计稿及 requirements/history 记录）；未提交/推送）。

#### 2026-12-27 引擎设计 v1.1（吸收第一轮独立文档检视修订；待第二轮独立检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.1。
- 修订：按第一轮独立文档检视 5 项阻塞修订——①修正表统计与分页：零宽 `Mn/Me/Cf` 357 区间/2,168 码点、纯 EAW W/F 121 区间/182,516 码点、归表后 2 列 122 区间/182,509 码点；页 0 按完整规则生成（含 `U+00AD=0`）不固定全 1，唯一页数 105、表 31,232–35,584B（30.5–34.75KiB）；生成器补 7 个重叠组合记号/U+00AD/U+20000/U+10FFFF/页数等断言、确定性输出与含 BOM 逐字节 `--check`；②T2 补重叠组合记号（U+3099/U+302A/U+16FE4）、`U+00AD` 页 0 边界及宽字符 width=1/16 用例；C ABI 计划补 U+3099/U+16FE4/U+00AD 用例（U+302A 与 width=1/16 用例于 v1.2 补入 §5.2；U+16FE4 字面量于 v1.2 修正为 UTF-8 `\xF0\x96\xBF\xA4`）；③CR20261226002 v1.10 修订计划补 §2.1 术语、§5.6、§6.1 T2（旧“完整码点 1 列”与 `"你"`/`"你a"` 旧期望）；④截图方案显式 MapleMono 等宽字体并同步刷新 TextArea 现有 ASCII 截图、写明 rect/点击/选区/键位与旧实现仅文字说明；⑤记录口径改为“未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录）”；吸收行号/章节引用、受影响/措辞/`columnAt` 分支覆盖、T4 精确预期与三字段/ASCII 前导+宽字符用例、引擎记录字面 `\t` 转义、报告索引与多行前导 ASCII 说明等非阻塞建议。
- 状态：设计器项 open / 引擎项 open（设计 v1.1 待第二轮独立文档检视与设计器/用户评审；未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录）；未提交/推送）。

#### 2026-12-27 引擎设计 v1.2（吸收第二轮独立文档检视修订；待第三轮独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.2。
- 修订：按第二轮独立文档检视 2 项阻塞修订——①修正 `U+16FE4` 测试字面量：原 `\u` + 5 位十六进制（`16FE4`）误写，在 C++/JSON 中仅取 4 位、会误解析为 U+16FE+`'4'`；T2/CABI 改用 UTF-8 十六进制转义 `"\xF0\x96\xBF\xA4"`（`F0 96 BF A4`），`"中\xF0\x96\xBF\xA4"` 2+0 列补 2 空格（cursor=9）；requirements/history 同步修正；②C ABI §5.2 补 `"\u302A"` → Tab → `"\u302A    "`（cursor=7），并补 TextArea/CodeEditor `tab-width=1`/`16` 宽字符真实按键用例（`"中"`：width1→`"中 "` cursor=4；width16→补 14 空格、长度 17/cursor=17，undo/redo 恢复并还原属性），使 §5.2 与 §7 第 4 项/记录覆盖声明一致；吸收非阻塞建议：拆分 `"你"` 光标 offset（1,1,1）/（2,2,2）与选区 [1,2)（1,2,2）的 undo 原始字段断言、头部关联行修订范围齐备（§2.1/§3.2.1–3/§4/§5.6/§6.1 T2/§7/§11）、CR26002 §3.2.3/§3.2.4/§3.3 引用明确、§6 补“交付后通知设计器并提醒 auto=2 中文 Tab 回归”、CR26002 §5.6/T2 开头“按码点计数”一并改为显示列、`declarative-syntax.html`/`API_Mapping_Table.md` 改必做、报告索引必更新与 CodeEditor ASCII 图重新生成/逐字节校验、统一“独立文档检视”措辞。
- 状态：设计器项 open / 引擎项 open（设计 v1.2 待第三轮独立文档检视与设计器/用户评审；未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录）；未提交/推送）。

#### 2026-12-27 引擎设计 v1.3（吸收第三轮独立文档检视通过后的非阻塞澄清；待第四轮独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.3。
- 检视：第三轮全新独立只读文档检视结论 **通过（无阻塞）**，确认第二轮 2 项阻塞闭合、Unicode 统计/页 0/105 页/31,232–35,584B 与生成器断言、源码行号/算例/截图方案及三处记录一致；未声称已通过检视/已实施。
- 修订（仅非阻塞澄清，不改变技术方案/统计/测试矩阵）：①章节引用“§7.4”统一为“§7 第 4 项”；②U+16FE4 旧写法措辞改为“原 `\u` + 5 位十六进制（`16FE4`）误写（C++/JSON 仅取 4 位）”；③CR20261226002 v1.10 修订计划补充 §3.2.1（`:106/:114`）与 §5 第 3/4 项（`:234-235`）、§6.1 T5（`:253`）、§7 第 4 项（`:274`）等全部现行章节“逻辑列→等宽显示列”术语统一，并注明仅涉及 ASCII/`\t` 的旧示例数值不变；④§5.2 C ABI 区分既有 `"\xFF"` tab-width=2 断言与新增 tab-width=4 断言；⑤§6.2 补既有手册示例保持可运行与新增/刷新截图布局剥离元数据后 `validate_layout --strict` 通过。
- 状态：设计器项 open / 引擎项 open（设计 v1.3 待第四轮独立文档检视与设计器/用户评审；未修改源码/测试/用户手册/截图/schema/release（仅设计稿及 requirements/history 记录）；未提交/推送）。

#### 2026-12-27 引擎设计 v1.4（第四轮独立文档检视通过后的笔误/格式修正；待第五轮独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.4。
- 检视：第四轮全新独立只读文档检视结论 **通过（无阻塞）**；确认 v1.3 非阻塞澄清准确、未误改无关历史记录、核心设计/统计/源码事实/算例/测试与文档计划/三处状态一致；未实施。
- 修订（仅文字/格式/范围补全，不改变技术方案/统计/测试矩阵）：①修正 v1.3 记录 `\t` 反斜杠笔误（`ASCII/\t` 与 `"  \t"`/`"\t   "`）；②CR20261226002 术语统一范围补全 §6.1 T5（`:253`）与 §7 第 4 项（`:274`），覆盖全部现行章节；③核对 §6 内部项引用（现行正文为“见 §6/按 §6”，无 §6.2 错误引用）；④history v1.2/v1.3 条目间补空行。
- 状态：设计器项 open / 引擎项 open（设计 v1.4 待第五轮独立文档检视与设计器/用户评审；未修改源码/测试/用户手册/截图/schema/release（仅设计稿及 requirements/history 记录）；未提交/推送）。

#### 2026-12-27 引擎设计 v1.5（第五轮独立文档检视通过后的记录文字整理；待第六轮独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.5。
- 检视：第五轮全新独立只读文档检视结论 **通过（无阻塞）**；确认第四轮非阻塞问题均已落实、核心设计与三处记录一致，同意定稿提交设计器与用户评审。
- 修订（仅记录文字整理，不改变技术方案/统计/测试矩阵）：①修正 v1.4 记录中嵌套反引号，规范展示为 `ASCII/\t`；②§6 内部项引用核对措辞改为“现行正文为‘见 §6/按 §6’，无 §6.2 错误引用”。
- 状态：设计器项 open / 引擎项 open（设计 v1.5 待第六轮独立文档检视与设计器/用户评审；未修改源码/测试/用户手册/截图/schema/release（仅设计稿及 requirements/history 记录）；未提交/推送）。

#### 2026-12-27 第六轮独立文档检视通过（无阻塞）与设计定稿（设计 v1.5；待设计器与用户评审；未实施）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.5（最终定稿）。
- 检视：第六轮全新独立只读文档检视结论 **通过（无阻塞）**，确认 v1.5 仅做记录文字整理、三处记录一致、核心设计/Unicode 统计（357 区间/2,168 码点；纯 EAW W/F 121 区间/182,516 码点；归表后 2 列 122 区间/182,509 码点；105 页；31,232–35,584B）/源码事实/算例/测试与文档/性能/发布/交付通知要求均成立，可直接定稿提交设计器与用户评审；非阻塞建议（history v1.4 历史措辞对齐、§1.2 Shift+Tab 行号微调为 `:881-895`）已在定稿记录同步修正。
- 状态：设计器项 open / 引擎项 open（设计 v1.5 已通过独立文档检视（无阻塞），待设计器与用户评审；未修改源码/测试/用户手册/截图/schema/release（仅设计稿及 requirements/history 记录）；未提交/推送）。

#### 2026-12-27 设计器设计评审（v1.5）通过（无阻塞项）、用户确认实施与引擎设计 v1.6

- 评审对象：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.5（第六轮独立文档检视通过）；评审意见：`D:/GitSpace/CornerstoneDesigner/Temp/CR20261227001_设计器评审意见.md`。
- 设计器评审结论：**通过（无阻塞项）**，同意按 v1.5 方案实施；§7 五项待确认事项全部确认（确定性显示列口径/Unicode 15.0.0 表、仅修订 `taColumnAt`+内部表、不新增/修改属性/schema/PropertyNames/C ABI/Binding/DynamicApi、测试与性能计划、文档/截图/发布与设计器后续 `auto=2` 中文 Tab 回归）。设计器独立复核 Unicode 15.0.0 统计（357 区间/2,168 码点；归表后 2 列 122 区间/182,509 码点；105 页；31,232/35,584B）与源码行号一致。
- 非阻塞建议（不影响通过）：`src/UnicodeWidthTable.h` 采用 C++17 `inline constexpr` 表与 `inline` 函数（或仅单 TU 引入）规避 ODR 隐患；用户手册明确多码点 emoji/VS16 按码点列宽求和、不做字形簇合并；交付后设计器同步 `release/` 发布包并补 `auto=2` 中文 Tab 回归。
- 引擎处理：设计文档升 v1.6（吸收非阻塞建议，状态转实施中；历史 v1.5 技术方案不变），按设计 §8 启动实施；设计器项 open（待引擎实施交付/联调验收）/ 引擎项 open（实施中）。

#### 2026-12-27 引擎实施/自测/文档/发布同步与首轮独立代码检视修复（设计 v1.7；待第二轮独立代码检视与设计器联调验收；未提交/推送）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.7（§11 实施与验证记录；CR26002 设计 v1.10 §11.4 同步）。
- 实施：`testing_scripts/gen_unicode_width_table.py`（Unicode 15.0.0 断言/抽样/105 页/确定性输出/`--check` 含 BOM 逐字节）生成 `src/UnicodeWidthTable.h`（C++17 `inline constexpr` 表 + `inline` 函数，105 页；页索引 4,352B + 页数据 26,880B = 31,232B）；`src/TextArea.cpp` 新增 `taDecodeUtf8`、`taColumnAt` 按显示列查表（`taStrictUtf8SeqLen` 传 `lineEnd`），其余 CR26002/26001 逻辑不变。
- 测试：`test_cr_text_tab_indent` 三后端 Debug/Release **304/304**（CJK/全角/假名/谚文/emoji/组合/重叠组合记号 U+3099/U+302A/U+16FE4/U+00AD/width 1/16/非法字节含 F5、C0 AF、ED A0 80/多行/CodeEditor 真实路径/span/word-wrap/T10 中文 Tab 独立步/T12b 10k CJK 单行）；`test_cr_text_tab_indent_cabi` 三后端 Debug/Release **262/262**（真实按键、选区清除/undo/redo、重叠组合记号、U+00AD、width 1/16、非法字节、同空格分支）；`test_fromsource_cabi` 三后端 Debug/Release 通过（CJK Tab + undo）；`test_release_binding_probe` SDL3 Debug/Release **93/93**；`test_cr_code_editor` 161/161、`test_cr_contextmenu_first_open` 15/15；`build/tools` ctest **79/79**；四张 Tab 截图布局剥离元数据后 `validate_layout --strict` 4/4 PASS；Release 性能 20k 行多行 Tab/Shift+Tab/undo：SDL3 64.63/67.55/22.35ms、SFML 67.58/60.20/36.74ms、raylib 17.07/17.72/7.47ms（≤100ms，hunk=20000、layoutRebuild/textCopy=0），10k CJK 单行 SDL3 12.04ms、SFML 20.57ms、raylib 1.08ms；全量 SDL3 Debug 回归 124 OK / 0 FAILED（最终日志 `Temp/cr27001_regression_final.log`）。
- 文档/截图/发布：CR20261226002 设计升 v1.10（§2.1/§3.2.1/§3.2.2/§3.2.3/§4/§5 第 3/4 项/§5.6/§6.1 T2/T5/§7/§9 同步显示列，新增 §11.4）；`docs/controls/textarea.html`/`code-editor.html`（等宽显示列、emoji/VS16 按码点求和、多行 ASCII 前导空白、新 figure）、`docs/appendix/properties.html`/`declarative-syntax.html`、`README.md`、`design/API_Mapping_Table.md`（93/93）、`design/CR20261224001_CodeEditor_Design.md`、`docs/assets/controls/README.md`、`CR20261226002_TabIndentPerf.md` §5/报告索引同步；新增 `textarea-tab-indent-cjk.png`/`code-editor-tab-indent-cjk.png` 及布局并刷新现有 Tab 截图（显式 MapleMono）；`release/` 与设计器 `subModules/UICornerstone/` 同步（295 文件 0 差异，保留 `.git`/`LICENSE`/`README.md`）；`check_release_headers.py --submodule-root` PASS（803）；Release 哈希：UICornerstone.dll `0f696b5b4495d8c06af6593e07851d3e024671028bd0d0f618f823106e87274b`、UIBackend_sdl3 `1a16e5ea63dc5824d56dc7bd483b5901727fa2e6ce0b482b8c63c981ed458204`、UIBackend_sfml `2d9cc2aebda4e9f47543d30ac83c4c3c897b888b3b488f7df9371a11e62745a6`、UIBackend_raylib `b75a986a63a764557f286b432882dfe75038db3e4e0fa157350846be905a51e1`、validate_layout `31b89eb685f967c49e4412434bc281c0ec7a1f7cc7a973809ae3bc445b92d6bf`、PropertyNames `90a6a0802314dcdf6530f584bbc9a4ec945c7a40a238e9e5ff84bb530c1af32c`（803）。
- 独立代码检视第 1 轮（全新独立只读）：**不通过（2 阻塞）**——B1 `history.md` 两条无关历史记录（`:2275`/`:2579`）被早期字面 Tab 处理误改，已恢复 HEAD 原字节；B2 `API_Mapping_Table.md` 残留 binding probe 旧计数 84/84，已改 93/93；非阻塞建议（生成器补 U+302B/U+302C、fromsource CJK undo、CABI 选区清除/undo/redo、C++ T10 中文 Tab 独立步/T3 redo/非法字节 F5 等、报告 §3 历史 pass 注记）已吸收。待第 2 轮全新独立代码检视确认。
- 状态：设计器项 open / 引擎项 open（设计 v1.7 已实施/发布同步，待第二轮独立代码检视确认与设计器联调验收；未提交/推送）。

#### 2026-12-27 第二轮独立代码检视通过（无阻塞）与引擎项 closed（设计 v1.8；待设计器联调验收）

- 设计文档：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.8（§11.3 两轮独立代码检视记录）。
- 检视：第二轮全新独立只读代码检视结论 **通过（无阻塞）**；确认首轮 2 项阻塞闭合（history 无关旧行恢复、API 映射 93/93）、源码/表/生成器/测试（304/262/93）/文档/截图/报告/release 与设计器子模块 295 文件 0 差异/headers 803 PASS 一致；最终全量 SDL3 Debug 回归 **124 OK / 0 FAILED**（`Temp/cr27001_regression_final.log`）。非阻塞建议列为后续整理项。
- 交付：引擎侧实现、测试、文档、Release 三后端 DLL/tools 与 `release/`→设计器 `subModules/UICornerstone/` 同步完成（保留 `.git`/`LICENSE`/`README.md`）；设计与记录已定稿；交付物已同步至设计器子模块；设计器侧联调时同步发布包、补 `auto=2` 中文 Tab 缩进回归断言并复验，设计器项保持 open 直至联调闭环。
- 状态：设计器项 open（待设计器同步发布包/`auto=2` 中文 Tab 回归联调验收）/ 引擎项 closed（两轮独立代码检视通过无阻塞；未提交/推送）。

#### 2026-12-27 设计器侧引擎代码检视/联调/独立检视闭环（设计器 closed / 引擎 closed；设计 v1.9）

- 设计器引擎代码检视：**通过（无阻塞项）**，意见 `Temp/CR20261227001_引擎代码检视意见.md`；独立全量核对 `src/UnicodeWidthTable.h`（Python Unicode 15.0.0 1,114,112 码点 0 差异，105 页/31,232B，`--check` 99,910B）、`taDecodeUtf8`/`taColumnAt`、测试 304/262/93、全量回归 124 OK/0 FAILED、release/子模块 295 文件 0 差异、headers 803 PASS。
- 设计器联调：同步交付 DLL/后端/tools；`src/CanvasPane.cpp` 新增 3 项中文 Tab 显示列回归断言（`"中"`→`"中  "`/光标5、`"中文"`→`"中文    "`/光标10、`"中x"` 选区→`"中  "`/光标5 清选区）；手册 docs/05、12、36、appendix-a/b 同步等宽显示列口径；design/04 v3.26、design/05 v3.199、design/21 v1.21、control-testing、history #709、月度清单与 `Temp/CR20261227001_设计器联调报告.md` 同步。
- 设计器验证：Debug/Release/发布包 `auto=2` **1411/0**（+3 回归）、`auto=4` **98/0**、auto=1/3/5/6/7 通过；strict 主布局/发布包 PASS；发布包 229 文件、docs/release docs 86 文件一致、README 一致、51 HTML 链接/锚点 0 缺失；发布 exe SHA256 `e53f61dd28e513f29c41c97bb1e5d2603a7e346f4ec8d237f130ac1c66f43c97`；DLL 同步 `0f696b5b…`/`1a16e5ea…`/validator `31b89eb6…`。
- 设计器独立代码检视/文档检视均 **通过（无阻塞项）**；引擎设计文档升 v1.9（修正头部 CR 状态行滞后为设计器 closed / 引擎 closed，新增 §11.4）；非阻塞观察（make_release 脚本参数/日志噪声、design 文档换行风格、构建树 DLL 路径差异）记录备后续整理。
- 状态：**设计器项 closed（联调与独立代码/文档检视通过）/ 引擎项 closed（实现+两轮独立代码检视通过）**；未提交/推送。

### CR状态

#### 设计器：closed
#### 引擎：closed

## CR20261228001 设计器阶段 R：引擎运行时组件包独立加载与名称映射（design/19）

### 现状

- 用户/设计器已完成 `design/19_主题样式与组件部件导出导入及独立加载设计.md` 的引擎评审闭环：引擎评审意见《19 主题样式与组件部件导出导入及独立加载设计 — 引擎评审意见》v1.0（2026-12-28）结论**有条件通过**——方向、包格式与 §8 运行时契约整体认可；阶段 A（主题/组件包导入导出）可按 v0.12 推进；阶段 R（实例级组件包加载/映射表/布局解析集成）需另立引擎 CR，待设计按引擎评审 P0-1/P0-2/P1-1~P1-4 修订/确认后冻结基线（当前设计已修订为 v0.15，待独立文档检视/引擎复核）。
- 引擎现状（只读核对）：`UICornerstone_LoadLayout`/`LoadLayoutFromFile` 仅按单次布局 JSON 的 `components` 解析声明式组件，每次创建局部 `LayoutParser`（`LayoutParser::clear()` 清局部 `m_components`）；无实例级包注册表/映射绑定 API、无独立 `.ccomp.json`/`component-map` 加载接口；`UIInstance` 为 `UIContext*`，`CreateViewport` 创建独立 `UIContext` 子视口；`ApplyTheme` 仅处理主题对象（theme 包由宿主解包，不请求引擎识别）；核心 `PartTypeRegistry` 与 `docs/schema/part-types.json` 同源，`tools/LayoutValidator.cpp` 为独立工具（核心运行时不调用）。
- 需求来源：`design/19` v0.15 §7.2、§8、§9 阶段 R；关联 `design/25` v0.9（本地库/映射表配合）、`design/23` v0.9（插件类型优先级后续同步）。设计器不修改引擎仓库，按月度清单登记实施请求。

### CR类型：requirement

### 修订记录

#### 2026-12-28 设计器提出（依据引擎评审 v1.0 与 design/19 v0.15）

- 建议/接口：请引擎按 `design/19` v0.15 §8/§9 阶段 R 立项设计并实现“实例级组件包独立加载 + 可选稀疏组件映射表绑定 + 布局解析集成”（C ABI/Binding/DynamicApi 名称、参数、结果/诊断结构由引擎 CR 定稿）：
  - 组件包加载：输入标准 `.ccomp.json`；校验 `format=cornerstone.components`、`version` JSON 整型正整数、`components` 非空 object、JSON 重复键拒绝；按 §5.2 标准包严格规则校验并依赖自包含（仅内建或同包组件）；模板根 `panel`、`props`/`parts`、内建类型全集/组件名可执行规则、自引用/循环依赖拒绝；核心库实现或与 validator 共享严格校验代码，不依赖 `validate_layout.exe`/设计器；`PartTypeRegistry` 与 `schema/part-types.json` 同源、`{{prop}}` 占位符按现有规则允许；旧布局内嵌组件/`LayoutParser` 既有宽松行为保持不变并以测试锁定。
  - 包身份：生效 `(package, packageVersion)` 逐字段计算（显式 API 非空 trim 优先、空白/空串回退 `meta`、允许单字段覆盖、最终均非空字符串）；`meta.id`/`meta.version` 若存在须字符串；注册键 `(package,packageVersion)` + `contentHash`（仅规范化 `components`，不含 meta/包外壳；规范化/哈希算法由引擎 CR 定稿）；同键同哈希幂等返回生效身份/指纹（不重复绑定），同键异哈希拒绝。
  - 包作用域/默认绑定：每 `UIInstance`（每个 `UIContext`，含 `CreateViewport` 独立子视口；不自动继承/共享 owner 表）独立包注册表与绑定表；加载后为未冲突导出建立原名默认绑定；原名被占用时跳过默认绑定并报告、布局引用原名解析到占用该名的既有绑定（布局内嵌同名优先告警），不判未知；无任何绑定分支可经映射表绑定新名；包定义不可变、包内引用仅同包/内建；布局内嵌组件的模板 `type` 与 `parts[*].schema` 可引用已绑定包可见名并按优先级解析映射到包源组件，嵌套 parts 覆盖保持。
  - 可选稀疏映射表：`format=cornerstone.component-map`、`version` 整型正整数、`bindings` 按 `package`/`packageVersion`/`map` 分组、重复 JSON 键拒绝、按 trim 后判重、未知字段忽略只读不写回；增量原子追加、默认原名绑定保留、显式绑定不覆盖、同源同目标幂等、无绑定/优先冲突规则按 §8.5；空/非法/冲突原子失败。
  - 解析优先级：内建 > 布局内嵌 `components` > 实例组件可见名（默认原名+显式映射） > 插件（v1 空）；包内源组件名作为规范身份/可见名为查找入口；旧布局内嵌解析/validator/工具行为不变；不追溯已展开控件；UI 线程/建议 `LoadLayout` 前加载/无卸载/热更新/v1 无隐式跨视口共享；外部资源引用不打包不改写。
  - 测试/交付：核心单元/集成测试覆盖标准包严格拒绝（身份/版本/重复键/空包/非自包含/循环/名称边界/占位符/PartTypeRegistry 同源）与旧布局仍可加载双侧锁定；默认原名绑定/两包同名先加载者/布局内嵌同名/显式映射 target/无绑定分支/增量幂等/原子失败/映射校验；布局内嵌模板与 parts schema 引用包可见名；owner/子视口隔离与销毁清理；C ABI/Binding/DynamicApi 缺符号安全、三后端与 Debug/Release、release/headers/文档/demo；性能/深度/大小上限。设计器随后同步 DLL/头/发布包并补 `auto=2` 联调；阶段 G 映射表生成工具独立 CR。
- 测试/验收：以引擎 CR 设计评审通过后冻结的 API/校验/测试矩阵为准；待引擎交付后由设计器只读检视并完成联调；当前设计器阶段 A/G 可并行推进，不等待阶段 R 交付。
- 状态：设计器项 open（设计 19 v0.15 已按引擎评审修订，待独立文档检视与引擎复核；阶段 R 实施请求已登记）；引擎项 open（待引擎阶段 R CR 设计评审/实施/交付）。

#### 2026-12-28 引擎复核 design/19 v0.15（通过无阻塞；阶段 R CR 设计基线冻结）

- 评审文档：设计器 `design/19_主题样式与组件部件导出导入及独立加载设计.md` v0.15（独立文档检视通过）；引擎评审意见 `design/19_主题样式与组件部件导出导入及独立加载设计_引擎评审意见.md` 升至 v1.1。
- 复核结论：**通过（无阻塞项）**；P0-1（§8.3 默认绑定占用后的原名解析）、P0-2（布局内嵌 `parts[*].schema` 可引用包可见名）、P1-1（内建类型全集/可执行名称与改名规则）、P1-2（`CreateViewport` 子视口独立 `UIContext` 作用域）、P1-3（重复键/整型 version/空包/幂等/未知字段忽略/trim 判重）、P1-4（核心严格校验与旧 parser/validator 分层、PartTypeRegistry/占位符）全部闭合；确认 design/25 v0.9、design/23 v0.9 同步。
- 阶段 R 引擎 CR 设计/实施基线：design/19 v0.15；引擎将按评审意见 §4/§9.3 落实严格 JSON 解析/Unicode 15.0.0 类别表/解析器注入点/核心校验 parity/API 与结果诊断/hash/上限/三后端测试/release 交付；设计器阶段 A/G 可并行推进。
- 状态：设计器项 open（阶段 R CR 待引擎设计评审/实施交付；阶段 A/G 可并行）/ 引擎项 open（待阶段 R 引擎 CR 设计评审与实施）。

- 设计 19 引擎评审意见 v1.1 独立文档检视（2026-12-28）：首轮**无阻塞项**，5 条非阻塞建议（旧 `knownTypes` 缺失清单/行号、§2 措辞、源码引用区间、v1.1 版本语境、CR 标题空行）均已订正；**第二轮独立文档检视通过（无问题）**；评审意见升 v1.1（检视订正）。

#### 2026-12-28 引擎设计产出（阶段 R 设计 v1.6，设计器评审通过（无阻塞项）、用户确认进入实施；实施中/待交付）

- 设计文档：`design/CR20261228001_ComponentPackages_Design.md` **v1.6**（2026-12-28；v1.5 已通过独立文档检视（无问题）；v1.6 吸收设计器评审意见修订，待独立文档复核；设计器评审**通过（无阻塞项）**，§13 八项确认；用户确认进入实施）。
- 覆盖：核心库标准包严格校验与共享纯校验单元 `ComponentValidation`（tools 编译期共享叶 part/占位符校验，旧 validator 校验集不变）；`PartTypeRegistry`/`{{prop}}` 对齐；严格 JSON（重复键/整型 version/深度/UTF-8）；Unicode 15.0.0 名称白名单与扩展生成器 `--check`；`LayoutParser` 注入与作用域/源名别名/parts/槽/子视口隔离；每 `UIContext` 包注册表与绑定表、可选稀疏映射表与原子投影；C ABI 结果句柄+诊断/所有权/线程约束、Binding/DynamicApi 缺符号安全；`contentHash` 规范化（仅 `components`）+ 自包含 SHA-256；资源/深度上限表；三后端 Debug/Release/fromsource/release probe/tools 回归与文档/release/示例计划。
- 原设计待评审确认项（现已由设计器 2026-12-28 全部确认，见下）：API 名称/结果结构、上限数值、非布局内部类型不列入保留集合、SHA-256 规范化细节、未知字段静默忽略、幂等“空新增”语义、包组件默认实例 id 用源名及布局内嵌 parts schema/type 规范身份匹配、新 API UI 线程强制 `WRONG_THREAD`。
- 首轮独立文档检视整改：控制树遍历拆分 `visitControl`/`scanStructure`（数据对象 `type`/`children`/`tabs`/`page` 不误当控件）、补 `propertyMap` 键白名单、叶/根 descriptor 禁止 `parts` 键与 `$root` 无条件校验、模板默认 parts 值占位符先行与 `LayoutValidator` 对齐；并补非法内嵌定义回落、运行期 `max-nest-depth` 说明、边界/哈希/trim 用例、`design/API_Mapping_Table.md`、pair 判重、RFC6901 根路径/空串语义、C ABI 异常边界、行号与枚举编号订正。
- 第二轮独立文档检视整改（v1.2）：标准包 `include/exclude/propertyMap` 路径严格匹配 `PartTypeRegistry` 不接受 `rect`（`rect` 仅旧 validator 兼容特例）；tools 共享范围收敛为 `validateLeafPartValue`/基础谓词、不调用 descriptor 校验（descriptor 严格规则仅核心标准包/设计器口径，tools 既有校验集不变）；`tabs[*].page` 缺失允许（仅存在且非 object 拒绝）；组件目标 part `id` 必须合法 part token；并订正失败身份字段固定 `""`、内部 components 未知字段语义、`UIContext.h:153-154`、Binding 全字段空指针按空串、跨字段互斥先于占位符跳过、tools 依赖清单、节点计数含模板根、RFC6901 转义/异常边界/null handle/默认与别名实例 id 测试项。
- 第三轮独立文档检视结论：**通过（无阻塞项，仅 5 条非阻塞建议）**；已订正升 v1.3：T8 样本路径 `layouts/cr_nested_component_parts.json`；源码行号（`parseLayout:63-220`、`LoadLayout:1938-2054`/`FromFile:2056-2067`、`max-nest-depth:95-101`、超深告警`:382-385`）；tab 去 `page` 对象视图交 `scanStructure` 与数据 `tabs`/`page` 仅数据递归澄清；共享校验独立命名空间/结构与内部错误码→C ABI 映射及内部测试头包含方式；异常分类收敛（文件系统 `IO`/JSON `parse_error` `JSON_SYNTAX`/其余 `INTERNAL`）。待新一轮独立文档检视确认。
- 第四轮独立文档检视结论：**通过（无阻塞项，仅 5 条非阻塞建议）**；已订正升 v1.4：共享校验类型名统一（`PartFieldInfo`/`PartTypeInfo`/`ValidationResult` 定义）；源码闭区间（`parseLayout:63-221`、`LoadLayoutFromFile:2056-2066`、`max-nest-depth:95-103`、`parseComponents:4749-4827`、`PartTypeRegistry.h:8-34`、`clear/reset:281-308`）；T9 非法 UTF-8 归解析层 `JSON_SYNTAX`/谓词单测、JSON 可表达非法目标名 `TARGET_NAME_INVALID`；`m_components` 触点统一为 6 处解析判断替换 + `parseComponents` 接入；T11 文案清理。待新一轮独立文档检视确认。
- 第五轮独立文档检视结论：**通过（无阻塞项，仅 3 条非阻塞建议）**；已订正升 v1.5：T4 非法 UTF-8 归类说明与共享谓词单测同步；§4.1/§4.6 明确顶层非 object → `JSON_SYNTAX` 并补 T1 数组/null/标量负例；清理 `history.md` 末尾多余空行。
- 最终独立文档检视（2026-12-28）：**通过（无问题）**（v1.5；上述 3 项闭合，需求覆盖/源码事实/API/CR 镜像/格式编码均核验通过）。
- 设计器评审（2026-12-28）：`Temp/CR20261228001_设计器评审意见.md` 结论**通过（无阻塞项）**；§13 八项确认（API 4 操作 + 8 只读访问器 + 1 Free 共 13 符号、全部上限、28 保留名、contentHash、幂等空新增/冲突 WARNING、未知字段忽略、源名默认实例 id/规范身份、UI 线程强制）；非阻塞对齐项已吸收至 v1.6（tools `validateLeafPartValue` descriptor/include/exclude/hostForwarded/legacy 上下文、组件实例 props 不误判槽/结构 + 保留槽键边界、contentHash 浮点/转义黄金字节跨三后端 Debug/Release、失败身份统一 `""`、API 计数文案统一）。用户已确认进入引擎实施（阶段 R）；设计器联调验收待引擎交付后开展。
- 状态：设计器项 open / 引擎项 open（设计 v1.6 已获设计器/用户确认，引擎实施中；交付后设计器联调验收；设计器只读仓未触碰）。

#### 2026-12-28 引擎实施、验证、文档与发布交付（设计 v1.7，第 7 轮独立代码检视通过（无阻塞））

- 实施：按设计 v1.6 完成阶段 R 源码/测试/文档/示例/release：新增 `StrictJson`/`Sha256`/`ComponentHash`/`ComponentValidation`/`ComponentPackageStore`/`ComponentPackageAPI`/`UnicodeNameTable` 等；`UIContext` 包 store + UI 线程 id；`LayoutParser` 注入/作用域/规范身份/parts/遮蔽与占位符先行对齐；13 个 C ABI 导出符号 + Binding/DynamicApi 缺符号安全 + `sample_component_packages`；tools 共享叶 part 校验且既有行为/79 项保持；用户手册 5.9.9/8.13/11.9 等与 README/API 映射同步。
- 验证：`test_cr_component_package` **184/0**、`test_cr_component_package_cabi` **18/0**、`test_fromsource_cabi` 通过（SDL3/SFML/raylib × Debug/Release）；`test_release_binding_probe` SDL3 Debug/Release **102/0**；既有相关回归通过；SDL3 Debug 全量回归 **125 OK / 0 FAILED**（`Temp/regression_sdl3_debug.log`）；tools Debug/Release ctest **79/79**；`gen_unicode_width_table.py --check` OK。
- 交付：`make_release.bat` 生成 release（DLL hashes：UICornerstone `3188e7bd…`、sdl3 `79da6ad8…`、sfml `af382179…`、raylib `f9cd0672…`、validate_layout `783e6ffc…`）；`release/` 同步设计器 `subModules/UICornerstone/`（保留 .git/LICENSE/README.md，296 文件 0 差异）；`check_release_headers.py --submodule-root` PASS 803。
- 独立代码检视：第 1 轮 3 阻塞 + 非阻塞 → 整改；第 2 轮通过（无阻塞，非阻塞建议已吸收）；第 3 轮 1 阻塞（附录示例 `\n` 换行）+ 非阻塞 → 修复并同步 release/子模块；第 4 轮 1 阻塞（README 断言计数 177 过时，当时实际 181）+ 非阻塞；补充 SDL3 Release 矩阵/句柄销毁/文件超限 3 项断言后最终 184 断言；第 5 轮发现模板代码块误插入记录/§15§16 顺序/history 尾部空行（1 阻塞 + 2 非阻塞）并已修复；第 6 轮发现状态标题轮次不一致/修订行遗漏/双空行（1 阻塞 + 2 非阻塞）并已修复，统一为第 7 轮复核中；第 7 轮独立复核**通过（无阻塞）**。
- 状态：设计器项 open（待设计器同步交付包/阶段 R 联调验收）；引擎项 **closed**（2026-12-28 实施/验证/发布交付与独立代码检视闭环完成）。

#### 2026-12-30 引擎镜像同步设计器侧闭环状态（设计器项 closed）

- 按设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` 同步：设计器已完成本 CR 联调验收/独立检视闭环并将设计器项置 closed；引擎侧镜像设计器项状态为 closed、引擎项保持 closed；未改引擎源码/测试/发布产物。

### CR状态

#### 设计器：closed（2026-12-29 阶段 R 联调验收通过：Debug/Release auto=2 1648/0、auto=3 REPORT-OK、main_layout strict PASS、release/ 重打包与文档同步；阶段 A/G 严格校验/上限对齐完成；独立代码检视两轮通过（无阻塞项）；独立文档检视首轮通过（无阻塞项）并整改 4 项非阻塞建议，同步 release/docs）
#### 引擎：closed

## CR20261229001 C++ Binding 控件句柄缓存复用已销毁 ControlState 导致新控件间歇性失效

### 现状

- 引擎只读核对 `binding/src/UICornerstone.cpp` `MakeControlWithInstance`：`liveControls` 以 `UIControlHandle` 为键缓存 `weak_ptr<ControlState>`；命中且 `lock()` 成功、`existing->instance == actualInstance` 时直接返回旧 `Control`，**未检查 `existing->alive`**。
- `Control::Destroy()`（`binding/src/Control.cpp`）把 `alive=false` 并调用引擎 `DestroyControl`；若旧 `ControlState` 仍被其他强引用持有（宿主跟踪表、回调捕获等），`lock()` 仍成功。引擎复用已释放控件对象地址创建新控件时，新包装会拿到 `alive=false` 的旧状态：`Control::IsValid()` 返回 false，所有属性读写/布局操作静默忽略，表现为新控件间歇性创建失败或属性读回为空。
- 设计器 auto=2 实测：`m3: part color state rows present`（`Temp/parts_rename_auto2_r2.log`）与 `cr15001: color-picker ghost runtimeKey/color replay`（`Temp/parts_rename_auto2_r3.log`、`Temp/flake_probe_run2.log`，诊断输出 `gcp=0 valid=0`：幽灵 ColorPicker 未创建成功）高频偶发。核对发现设计器 `DialogFocus` 跟踪表强持有已销毁 ColorPicker/Dialog 包装触发该绑定缺陷；设计器侧已用 `DialogFocus::untrackControl` / `destroyControl`（销毁前解除跟踪、销毁后清空包装并清理全部销毁点）规避，并新增 `handle-reuse` auto=2 回归。
- 另：`Control::SetCallback` 把回调槽 push 到 `impl->callbackUserData[m_state->handle]` 后从不清理；控件销毁后回调槽与 lambda 捕获（可能含 `Control` 包装）永久驻留，泄漏并延长已销毁 `ControlState` 生命周期，放大上述地址复用问题。

### CR类型：bug

### 修订记录

#### 2026-12-29 设计器提出（auto=2 偶发实测 + 只读源码核对）

- 建议/接口：请引擎修复 C++ Binding（不改 C ABI）：
  1. `UICornerstone::MakeControlWithInstance` 命中 `liveControls` 时检查 `existing->alive`；若 `!existing->alive`（可叠加 `fnDebug_ValidateHandle` 校验旧句柄不再属于实例），删除旧缓存并创建全新 `ControlState`，禁止把已销毁状态返回给新控件；
  2. `Control::Destroy()` 清理 `impl->callbackUserData` 中该 handle 的回调槽（避免 lambda 捕获的 `Control` 永久存活；可结合销毁代际/存活校验）；
  3. 补 Binding 测试：同一地址“销毁后仍有旧包装存活 → 新建同类型控件”迭代多次，新控件 `IsValid()` 为真且属性读写正常；销毁带回调控件后回调注册表项释放。
- 测试/验收：引擎绑定测试覆盖上述复用与回调清理，不改变既有 C ABI/Action 回调语义。设计器侧当前以 `DialogFocus::destroyControl` 规避并加 `handle-reuse` 回归；引擎修复交付后设计器再同步子模块复验。
- 状态：设计器项 closed（设计器侧 DialogFocus 跟踪清理 + destroyControl 规避已完成并验证：Debug/Release auto=2 1692/0、auto=3 REPORT-OK、strict PASS、release 重打包；新增 handle-reuse/cr26001 dialog reuse 回归）；引擎项 open（待引擎修复并交付）。

#### 2026-12-29 引擎分析与设计 v1.0（待独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261229001_BindingHandleLifecycle_Design.md` v1.0（只读核对 `binding/src/UICornerstone.cpp:524-538`、`binding/src/Control.cpp:132-149,211-216`、`binding/src/Impl.h:58,61`、`binding/include/Control.h:14-20`、`test/test_release_binding_probe.cpp:359-408` 与 `src/UICornerstoneAPI.cpp:1702-1705`/`src/UIContext.cpp:45`）。
- 根因：`MakeControlWithInstance` 命中 `liveControls` 缓存只检查 `instance` 不检查 `existing->alive`；宿主保留已销毁 Control 包装时 `weak_ptr::lock()` 成功，引擎地址复用后新控件获得 `alive=false` 旧状态（`IsValid=false`、属性静默忽略）；`SetCallback` 的 `callbackUserData[handle]` 槽在 `Destroy` 时不清理，lambda 捕获延长旧状态寿命。
- 设计结论：缓存命中存活同实例直接复用；`!alive`/weak 过期时删缓存（不在缓存查询清 `callbackUserData`——weak 过期可能仍对应存活控件且引擎持 slot 裸指针），若 `fnDebug_ValidateHandle(actualInstance,h)==0` 返回空 Control，否则（新控件复用地址）创建全新 ControlState；存活异实例保持既有 T10 替换语义；`Control::Destroy` 在 `fnDestroyControl` 后置 `alive=false`，仅在缓存仍归属本状态（或无缓存）时清理 `callbackUserData[handle]`，防止旧包装误删新控件回调槽；引入内部 `BindingCallbackSlot`（`activeCalls`/`retired`/`owner` + `retiredCallbacks`）：`CallbackThunk` RAII 计数，`Destroy` 对执行中的槽延迟到回调返回/退出派发栈后释放（回调内自毁不析构正在执行的 lambda；引擎 `dispatchToChild` 有 `shared_ptr` 快照保活并补回归）；`DebugValidateHandle` 缺失时回退为删缓存并新建；不扩展 `SetCallback` 重绑/解绑语义。
- 测试/文档计划：扩展 `test/test_release_binding_probe.cpp` 覆盖地址复用（旧包装强持有、有界循环观测地址复用）、新控件 IsValid/属性 roundtrip、旧包装重复 Destroy、回调内自毁/多事件延迟释放、回调 token 释放、T10 缓存替换守卫分支、死句柄 FromHandle 无效、缺 Symbol 回退与既有 T10；更新 `docs/appendix/binding.html`/`docs/cpp-binding.html`/README；不改 C ABI/核心/schema/PropertyNames；不修改设计器仓库。
- 历史更正（v1.3）：本 v1.0 记录中“缓存归属守卫/不改核心/`dispatchToChild` 已有快照/回调内自毁安全承诺”系后续版本整改前状态，实际 v1.2/v1.3 已改为 `(UIInstance, handle)` 复合键、核心 `dispatchToChild` 仅事件派发路径保活+捕获回写、`DestroyControl` 清 `m_cCallbacks`、安全边界收窄为事件派发路径 Binding 回调（见下）；v1.0 当时 `onlyChild`/captured 分支无快照，像素/回归目标亦随 v1.2/v1.3 补齐。
- 状态：设计器项 closed（设计器跟踪清理规避/回归已闭环）；引擎项 open（设计 v1.0 已输出，待独立文档检视与设计器/用户评审后实施/交付）。

#### 2026-12-29 引擎设计 v1.2（吸收第 1/2 轮独立文档检视整改；待第 3 轮独立文档检视与设计器/用户评审；未实施；v1.1 为第 1 轮整改过渡稿，未单独落镜像）

- 第 1 轮独立文档检视（只读新会话）：结论有阻塞问题（CR29001：weak 过期清理回调槽前后矛盾、回调内自毁缺少延迟回收设计；CR29002 新探针未注册 CMake；另 13 项非阻塞）。CR29001 v1.1 整改：`MakeControlWithInstance` 死/过期仅删缓存不清 `callbackUserData`；引入内部 `BindingCallbackSlot`（`activeCalls`/`retired`/`owner`）+ `retiredCallbacks`/`reapRetiredCallbacks`，回调内自毁延迟释放；补 T10/有界地址复用/weak 边界与非 Binding 销毁风险说明。
- 第 2 轮独立文档检视（只读新会话）：结论有阻塞问题（①核心 `ControlImpl::dispatchToChild` 的 `onlyChild`/captured child 裸指针路径在回调内自毁时 UAF；②`callbackUserData` 按 handle 单键/缓存判断守卫在跨实例/weak 过期场景可误清 child 回调槽形成悬空 userData；③CR29002 滚轮 scrollY 符号写反；④未记录第 1 轮检视与版本；另 13 项非阻塞）。CR29001 v1.2 整改：将核心最小修复 `src/ControlBase.cpp::dispatchToChild`（`onlyChild`/captured child/普通循环）在 `handleEvent` 期间持有目标 `shared_ptr` 纳入本 CR，补 captured/onlyChild 回调自毁回归；`Impl::callbackUserData` 改为按 `(UIInstance, UIControlHandle)` 复合键隔离，`Destroy()` 仅取/清本 `(instance,handle)` 槽（不再依赖缓存归属守卫，避免跨实例/child 槽误清），`takeCallbackSlots(instance,handle)`/`reapRetiredCallbacks()` 条件（`retired && activeCalls==0`）与 guard 不得在 reap 后访问 slot 细化；补 weak 过期但控件存活、T10 weak 过期/owner 替换双路径测试；明确非 Binding 销毁下旧 alive 包装 Destroy 可能误销毁同地址新控件的限制；记录两轮检视与设计 v1.2 版本。
- 状态：设计器项 closed（设计器侧跟踪清理规避与回归验证完成）；引擎项 open（设计 v1.2 已吸收第 1/2 轮独立文档检视整改，待第 3 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.3（吸收第 3 轮独立文档检视整改；待第 4 轮独立文档检视与设计器/用户评审；未实施）

- 第 3 轮独立文档检视（只读新会话）：结论有阻塞问题（全局 3 阻塞：①`dispatchToChild` 返回后又将自毁目标写回 `m_capturedChild`/`consumedChild` 形成悬空捕获（ListView MouseDown item-click/TabControl onlyChild 可达）；②回调内自毁安全承诺过宽，属性/API 回调与 C++ handler 路径仍可 UAF，且 `DestroyControl` 未清 `m_cCallbacks` 存在悬空 `slot*`；③v1.0/v1.1 历史记录与后续整改矛盾；另若干非阻塞）。CR29001 v1.3 整改：`dispatchToChild` 返回后校验目标仍附着才写回捕获/consumed，补 ListView item-click MouseDown 自毁后继续 Move/Up 与 TabControl onlyChild MouseDown 自毁回归；`DestroyControl` 成功销毁前调用 `ControlImpl::clearAllCallbacks()` 清空 `m_cCallbacks`；安全承诺收窄为仅引擎事件派发路径的 Binding 回调，明确属性/API 回调、C++ handler 自毁、直接 handleEvent 属调用方延后销毁责任并写入手册计划；`reapRetiredCallbacks` 用 swap-pop 移入局部 vector 后释放防重入；T10 复合键测试改在 owner Impl 的 `GetFocusedEditInfo` child 状态上验证（owner 替换/weak 过期两路径）；修正 StatusBar 非 onlyChild 措辞；补临时 ControlState（TooltipProvider/ActionThunk）与 `ownerImpl` 生命周期限制；跨视口 weak 过期行为收紧列为设计器确认项；§10/§11 补第 3 轮记录升 v1.3。
- 状态：设计器项 closed；引擎项 open（设计 v1.3 已吸收第 1/2/3 轮独立文档检视整改，待第 4 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.4（吸收第 4 轮独立文档检视整改；待第 5 轮独立文档检视与设计器/用户评审；未实施）

- 第 4 轮独立文档检视（只读新会话）：结论有阻塞问题（1 阻塞：§3.2 非目标仍写不修改核心 DestroyControl/控件生命周期，与 v1.3 的 `clearAllCallbacks`/`DestroyControl` 清回调表矛盾；另 13 项非阻塞含 T10 场景 B 与 §4.2 冲突、Tab onlyChild MouseDown 触发方式、probe 不能调 `getMouseCapturedChild`、外层空实例键、CppBinding 设计/手册未列入刷新、安全承诺措辞未限定归属控件/Tab 拦截路径等）。v1.4 整改：§3.2 核心允许改动边界重写为 `dispatchToChild` 目标保活/返回附着校验+`clearAllCallbacks`+DestroyControl 成功销毁前清目标 `m_cCallbacks`（不改 C ABI/其他语义）；T10 场景 B 改用预先返回的 `ownerW` 在 child 包装 weak 过期后 Destroy（不在过期后 FromHandle 期待 O）；TabControl onlyChild MouseDown 自毁改用槽控件 ListView item-click；Binding probe 改用连续 Move/Up 不崩溃/不命中已销毁控件的可观测断言（核心测试可内部断言捕获）；`takeCallbackSlots` 内层空时删外层 `UIInstance` 键；安全承诺精确定义为 `dispatchToChild` 事件回调且仅回调所属控件自身（Tab 拦截/属性 API/C++ handler/直接 handleEvent/销毁非所属控件排除并写入手册计划）；文档刷新纳入 `design/CppBinding_Design.md`/`design/CppBinding_UserManual.md`。
- 状态：设计器项 closed；引擎项 open（设计 v1.4 已吸收第 1/2/3/4 轮独立文档检视整改，待第 5 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.5（吸收第 5 轮独立文档检视整改；待第 6 轮独立文档检视与设计器/用户评审；未实施）

- 第 5 轮独立文档检视（只读新会话）：结论不通过/有阻塞问题（1 阻塞：核心改动范围/文件清单遗漏 `include/ControlBase.h` 声明 `clearAllCallbacks()`，§3.2 余条/§9 仍残留“核心仅…”旧口径；另 6 项非阻塞：FromHandle 旧死句柄仅缓存命中 stale 首次校验、核心直接断言偏弱/Tab onlyChild 槽强引用与表头高度前置、v1.1 未单独落镜像、requirements 空行、CppBinding 文档未入 §5 表/§13.3）。v1.5 整改：`include/ControlBase.h` 加入头部约束/§3.2 允许改动/§5 表（仅新增 `ControlImpl::clearAllCallbacks()` 声明，不改类布局/公共 ABI），统一 §3.2/§5 不修改清单/§6.2/§9 口径；§4.2/§7/§8.5 明确 FromHandle 只在缓存命中 stale 首次查询校验并返回无效，erase 后再次查询走无缓存路径不校验（保持 T10/热路径兼容，彻底防僵尸包装需代际 token 独立 CR）；§6.1 新增核心直接断言（`test_listview`/`test_tabcontrol`：ListView MouseDown 自毁后 `getMouseCapturedChild()==nullptr`、TabControl onlyChild ListView `header-height=0` 自摘除/引用释放保活、`clearAllCallbacks` 后 `fireCCallback` 不触发）；修正 Tab onlyChild probe 前置与可观测断言；§5/§7 补 `design/CppBinding_Design.md` 与 `CppBinding_UserManual.md`（§13.2/§13.3）刷新。
- 状态：设计器项 closed；引擎项 open（设计 v1.5 已吸收第 1/2/3/4/5 轮独立文档检视整改，待第 6 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.6（吸收第 6 轮独立文档检视整改；待第 7 轮独立文档检视与设计器/用户评审；未实施）

- 第 6 轮独立文档检视：结论有阻塞问题（2 阻塞 + 7 非阻塞：①§8.1 仍称“无公共头/仅 Binding 源码修正”且 §7 称“纯 Binding 生命周期修复”，与核心 `include/ControlBase.h`/`ControlBase.cpp`/`DestroyControl` 改动矛盾；②§6.1 第 8 项核心直接断言用 `setOnItemClick`（`m_onItemClick`）自毁，与 §3.2/§8.7 把宿主 C++ handler 排除在安全承诺外冲突；非阻塞含 Tab onlyChild 局部 `slotCtl` 保活、`clearAllCallbacks` 测试落点、CppBinding 章节拆分、行号微差等）。v1.6 整改：§8.1 改为“无 C ABI 头/导出符号/结构/类布局改动，核心仅新增内部声明/事件派发保活与 DestroyControl 清回调”，§7 改“Binding 生命周期 + 核心事件派发生命周期修复”；§6.1 第 8 项改用引擎 C 回调 `setCallbackProperty(PropertyNames::kEventItemClick, ...)`（经 `fireCCallback`，落在承诺范围内），Tab onlyChild 用例注明 `slotCtl` 局部保活仅验证返回附着校验，另增直接调用 `dispatchToChild(event,nullptr,rawChild)` 重置最后强引用的 onlyChild 保活用例；`clearAllCallbacks` 用例明确落在 `test_listview.cpp` 并说明 C++ 挂树/保活前提；§7 拆分 `CppBinding_Design.md`（§5.7.1/§5.7.3）与 `CppBinding_UserManual.md`（§13.2/§13.3）；校正 T10 行号引用 `359-401`。
- 状态：设计器项 closed；引擎项 open（设计 v1.6 已吸收第 1/2/3/4/5/6 轮独立文档检视整改，待第 7 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.7（吸收第 7 轮独立文档检视整改；待第 8 轮独立文档检视与设计器/用户评审；未实施）

- 第 7 轮独立文档检视：全局 1 阻塞属 CR29002 §10 v1.6 表格行内换行/残留 T10 引用；本 CR 无阻塞，非阻塞整改：§3.2/§8.7 补“核心直接测试用 `setCallbackProperty`/`UICornerstone_DestroyControl` 验证同一 `dispatchToChild → fireCCallback` 派发与清表机制、不扩大对外承诺（属性/API、C++ handler、直接 handleEvent 仍排除）”；§6.1 第 8 项 onlyChild 直调用例明确“除父容器外唯一测试强引用”，回调内 `removeControl`+`reset()` 后立即以 `weak.expired()==false`/析构计数 0 断言派发栈保活，返回后断言 weak 过期/析构计数 1/`getMouseCapturedChild()==nullptr`；§7 合并重复 `CppBinding_Design.md` 刷新条目、保留独立 `CppBinding_UserManual.md` §13.2/§13.3 条目。
- 状态：设计器项 closed；引擎项 open（设计 v1.7 已吸收第 1/2/3/4/5/6/7 轮独立文档检视整改，待第 8 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.8（吸收第 8 轮独立文档检视非阻塞建议；待第 9 轮独立文档检视与设计器/用户评审；未实施）

- 第 8 轮独立文档检视：结论通过（无阻塞），另 4 项非阻塞建议。v1.8 整改：§8.4(b) 明确复合键仅避免误清不同实例槽，同实例地址复用下旧包装 `Destroy()` 仍可能误销毁同键新控件并清其 `(instance,handle)` 回调槽/C 回调表、属不支持路径（根治需代际 token）；统一第 7 轮非阻塞计数为全局 7 项（本 CR 3 项 + CR29002 4 项）；§7/§6.2 明确改写 `CppBinding_Design.md §5.7.3` 旧 `vec.clear()/仅保留最新一个` 与 `CppBinding_UserManual.md §13.3` 旧“同一控件重复 SetCallback 只保留最新回调”为准确语义（每次非空调用追加槽、同事件引擎仅最新 userData/旧槽留至 Destroy、SetCallback(nullptr) 仅解绑不释放旧槽、Destroy 统一清理/活动槽返回后回收），并纳入交付核对；CR29002 §6.3 validate_layout 命令改实际产物路径。
- 状态：设计器项 closed；引擎项 open（设计 v1.8 已吸收第 1/2/3/4/5/6/7/8 轮独立文档检视整改，待第 9 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.9（吸收第 9 轮独立文档检视非阻塞建议；待第 10 轮独立文档检视与设计器/用户评审；未实施）

- 第 9 轮独立文档检视：结论通过（无阻塞，有非阻塞建议）。v1.9 整改（本 CR 4 项）：§3.1 目标限定经 Binding `Destroy()` 后重复调用 no-op/不误清新槽，非 Binding 销毁路径按 §8.4(b) 属不支持；§5 补 `test/test_listview.cpp`/`test/test_tabcontrol.cpp` 核心直接断言行；§7/§6.2/§5 将 `CppBinding_Design.md` 刷新范围扩至 §5.6.1/§5.7.1/§5.7.3/§5.9 并要求全文件检索 `callbackUserData`/旧 `MakeControl`/`Destroy` 伪代码与旧“仅保留最新回调/vec.clear”描述；§7/§8.6 精确化 `SetCallback` 语义（每次非空调用追加槽、同事件引擎仅最新 userData 而旧槽保留至 Destroy、nullptr 仅解绑引擎不释放旧槽、Destroy 统一清理/活动槽返回后回收）；CR29002 同步完成 validate_layout 完整命令、`manual_shots` 元数据名称与缩放夹具说明（见下）。
- 状态：设计器项 closed；引擎项 open（设计 v1.9 已吸收第 1/2/3/4/5/6/7/8/9 轮独立文档检视整改，待第 10 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.10（吸收第 10 轮独立文档检视非阻塞建议；待第 11 轮独立文档检视与设计器/用户评审；未实施）

- 第 10 轮独立文档检视：结论通过（无阻塞，有非阻塞建议）。v1.10 整改：§5 `test/test_tabcontrol.cpp` 行与 §6.1 第 8 项明确 TabControl onlyChild 核心用例的 `header-height=0` 依赖 CR29002 的 `setHeaderHeight(0)` 修复——同批实施应先落 CR29002，或备选使用 `setMode(ListView::Mode::Single)`/增大 TabControl 字号使槽内数据行可命中；CR29002 同步版本与评审记录（正文无改动）。
- 状态：设计器项 closed；引擎项 open（设计 v1.10 已吸收第 1/2/3/4/5/6/7/8/9/10 轮独立文档检视整改，待第 11 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 独立文档检视闭环（第 11 轮通过，无问题；设计 v1.11；待设计器/用户评审；未实施）

- 第 11 轮独立文档检视（只读新会话）：结论 **通过（无问题，0 阻塞、0 非阻塞）**，确认第 10 轮 TabControl onlyChild 核心用例跨 CR 依赖整改闭合、备选 `setMode(ListView::Mode::Single)`/增大字号经源码核对可行、两份设计自洽且覆盖原始 CR 全部需求、版本/记录/状态/编码一致；设计升 v1.11 仅记录通过结论（设计内容无变更），可提交设计器/用户评审。
- 状态：设计器项 closed；引擎项 open（设计 v1.11 已通过第 11 轮独立文档检视（无问题），待设计器与用户评审；未实施）。

#### 2026-12-29 设计器评审（通过，无阻塞项；确认项 1 接受；用户确认进入实施）

- 评审对象：引擎 `design/CR20261229001_BindingHandleLifecycle_Design.md` v1.11（第 11 轮独立文档检视通过，0 阻塞/0 非阻塞）；意见 `Temp/CR20261229001_29002_设计器设计评审意见.md`；设计器只读核对未改引擎仓库。
- 结论：通过（无阻塞项，无新增非阻塞问题）。确认项 1：接受跨视口 `FromHandle(childHandle)` 在 owner 缓存失效/weak 过期且 `DebugValidateHandle(owner,childHandle)==0` 时返回无效 Control；设计器核对现有调用点均使用对应归属实例包装，不依赖旧“复活”语义；v1.11 正文已写明“失效缓存命中首次查询校验、erase 后再次查询走无缓存路径不校验”，设计器评审通过未提出异议。
- 设计状态：引擎设计升 v1.12 记录评审结论/确认项（技术方案无变更）；用户确认进入实施；实施完成后补实施/验证/交付与独立代码检视记录。
- 状态：设计器项 closed（设计器侧跟踪清理规避与回归完成）；引擎项 open（实施中；设计器评审确认项 1 接受/用户确认实施）。

#### 2026-12-30 引擎实施/验证/文档/发布交付（设计 v1.13；待独立代码检视闭环）

- 按设计 v1.12 完成源码：`binding/src/Impl.h`（`BindingCallbackSlot`/复合键槽表/`retiredCallbacks`/`takeCallbackSlots`/`reapRetiredCallbacks`）、`binding/src/Control.cpp`（非空 SetCallback 追加槽/`CallbackThunk` activeCalls RAII guard/`Destroy` 仅清理本 `(instance,handle)` 槽与延迟回收）、`binding/src/UICornerstone.cpp`（`MakeControlWithInstance` 存活复用/失效或 weak 过期 erase 缓存 + `DebugValidateHandle` 拒绝未复用旧句柄 + 缺符号回退/T10 存活异实例保留）、`include/ControlBase.h`（`clearAllCallbacks()` 声明）、`src/ControlBase.cpp`（`dispatchToChild` onlyChild/captured/循环派发期 `shared_ptr` 保活 + 返回附着校验写回 + `clearAllCallbacks`）、`src/UICornerstoneAPI.cpp`（`DestroyControl` 销毁前清 C 回调表）。
- 测试：`test_listview` 100/0、`test_tabcontrol` 53/0、`test_cr_listview_header_clip` Debug 37/0 / Release 32/0、`test_fromsource_cabi` 六组合通过（均三后端 Debug/Release）；`test_release_binding_probe` SDL3 Debug/Release 142/0（SFML/raylib 构建通过，探针固定 SDL3 后端）；tools `ctest` Release 79/79、Debug 79/79；全量 SDL3 Debug 回归 125 OK / 1 FAILED（test_cr_destroy_id 90s 超时，单独复跑 11/0 通过，已知偶发）。
- 文档/发布：`docs/appendix/binding.html`、`docs/cpp-binding.html`、`design/CppBinding_Design.md`、`design/CppBinding_UserManual.md`、`README.md` 刷新；`make_release` 更新 `release/`（299 文件/docs 192 文件一致/`UICornerstone.dll` `26b68316…`），同步设计器 submodule 299 文件 0 差异（保留 `.git`/`LICENSE`/`README.md`），headers PASS 803。
- 状态：设计器项 closed；引擎项 open（实施/验证/文档/发布交付完成，待独立代码检视闭环）。

#### 2026-12-30 第 1 轮独立代码检视整改（设计 v1.14；待第 2 轮独立代码检视闭环）

- 第 1 轮独立只读代码检视结论：有阻塞问题（源码实现未发现阻塞级缺陷；全局 3 阻塞 + 6 非阻塞）；本 CR 阻塞 B1：`test_release_binding_probe` 未覆盖设计 §6.1 的 weak 过期真实点击、Button 自毁重复 Destroy/属性 no-op/多事件槽、TabControl onlyChild 槽 ListView Binding 自毁。已补齐并强化旧包装属性保持、`CHECK(true)`→可观测断言、`Control.h` 注释、ownerImpl 生命周期文档；probe **142→154**（SDL3 Debug/Release 154/0；SFML/raylib 构建通过）；`test_listview` 100/0、`test_tabcontrol` 53/0、`test_cr_listview_header_clip` Debug 49/0 / Release 44/0（三后端 Debug/Release）；`make_release`/submodule 重新同步（299 文件 0 差异、headers 803 PASS）；全量 SDL3 Debug 回归 126 OK / 0 FAILED。
- 状态：设计器项 closed；引擎项 open（第 1 轮检视问题已整改并复测，待第 2 轮独立代码检视闭环；设计 v1.14）。

#### 2026-12-30 第 2 轮独立代码检视整改（设计 v1.15；待第 3 轮独立代码检视闭环）

- 第 2 轮独立只读代码检视结论：有阻塞问题（源码/测试/发布无阻塞；B1 闭合；仅 1 项文档阻塞属 CR29002 B3 整改残留）；整改：CR29002 文档命令工作目录/外部完整布局示例（见下）、`test_listview` 核心自毁用例释放测试强引用并 weak_ptr 断言派发返回后析构（100/0）、像素探针 phase 1 补 hitTestRow 36px 偏移边界（49/44）、旧失败日志清理、发布脚本历史注释告警说明；release docs/submodule 重新镜像同步（DLL 哈希 `c3a3647e…` 不变、299 文件 0 差异、headers 803 PASS）；全量 SDL3 Debug 回归 126 OK / 0 FAILED。
- 状态：设计器项 closed；引擎项 open（第 2 轮检视问题已整改并复测，待第 3 轮独立代码检视闭环；设计 v1.15）。

#### 2026-12-30 第 3 轮独立代码检视通过（无阻塞）与引擎项 closed（设计 v1.16）

- 第 3 轮全新独立只读代码检视结论：**通过（无阻塞）**；确认第 2 轮阻塞/非阻塞全部闭合，源码、测试、文档、资产、发布、日志、编码一致；3 项非阻塞建议已落实（§12.3 状态行更新为最终闭环、release validator 输出留存 `Temp/validate_layout_final.log`、Release `capture: ... -> FAILED` 为既有测试内诊断非断言失败）。
- 终态：`test_listview` 100/0、`test_tabcontrol` 53/0、`test_release_binding_probe` SDL3 Debug/Release 154/0、`test_cr_listview_header_clip` Debug 49/0 / Release 44/0（三后端 Debug/Release）；tools ctest Release/Debug 79/79；全量 SDL3 Debug 回归 126 OK / 0 FAILED；`release/` 与设计器 `subModules/UICornerstone/` 299 文件 0 差异（DLL 哈希 `c3a3647e…`/`1c02f9ae…`/`e59bd1f7…`/`df595830…`，validator `427f3fa4…`），headers 803 PASS。
- 状态：设计器项 closed；引擎项 closed（实施/验证/文档/发布交付/独立代码检视闭环完成）。未提交/推送。

#### 2026-12-30 设计器只读检视引擎实施交付通过 / 镜像同步（设计 v1.17）

- 设计器对引擎实施交付只读检视（`D:\GitSpace\CornerstoneDesigner\Temp\CR20261229001_29002_引擎实施设计器检视意见.md`）结论：**通过（无阻塞问题、未发现中风险回归）**；核对 CR29001 缓存/回调槽/核心派发保活/`DestroyControl` 清表、测试、文档、`release/` 与 submodule（299 文件 0 差异、`UICornerstone.dll` `c3a3647e…`）及设计器 `DialogFocus::destroyControl`/`SetCallback`/`FromHandle` 用法兼容。
- 镜像同步自设计器 `Temp/UICornerstone_配合修改清单_2026-12.md`：设计器项保持 closed；引擎项保持 closed。引擎侧未改源码/测试/发布产物，仅设计文档 v1.17/本镜像/history 记录追加设计器验收与检视结论。
- 状态：设计器项 closed；引擎项 closed。

### CR状态

#### 设计器：closed（2026-12-29 设计器侧跟踪清理规避与回归验证完成；同日设计器评审引擎设计稿 v1.11 通过，确认项 1 接受；2026-12-30 设计器只读检视引擎实施交付通过）
#### 引擎：closed（2026-12-30 第 3 轮独立代码检视通过（无阻塞）；设计 v1.17（引擎闭环依据 v1.16，v1.17 为设计器验收/镜像同步）；实施/验证/文档/发布交付闭环）

## CR20261229002 ListView 数据区绘制未裁剪到表头下方导致滚动行覆盖/污染表头

### 现状

- 引擎只读核对 `src/ListView.cpp::draw()`（`D:\GitSpace\UIControls\src\ListView.cpp`）：表头多列模式先绘制表头（`m_headerBgColor` 背景、列标题文本、列分隔线），随后绘制数据行；整个控件只做了 `dev->pushClipRect(SRect(ox, oy, dr.width, dr.height))`，**数据行/行背景/单元格内容/网格线未按 `dataY = m_headerHeight * sy` 裁剪到表头下方**。
- 数据行 y 按 `oy + dataY * sy + (i * rowH - m_scrollOffsetV * sy)` 计算；当垂直滚动偏移 `m_scrollOffsetV` 不是整行高度（滚动条平滑/非整行步进）或存在向上越界的行时，行背景、选中/悬停色、单元格文字、列/水平网格线会绘制到 `[oy, oy + dataY)` 的表头区域并覆盖表头（表头先画、数据后画）。`ListView::hitTestRow` 等命中路径已按 `dataY` 扣除表头，但绘制未对应扣除，表现为滚动时内容与表头重叠。
- 设计器实际现象：组件部件弹窗“已声明部件”列表滚动时内容覆盖/污染表头；`#752` 先用“外部独立列标题 Label + ListView `header-height=1px`”做视觉规避，`#753` 又叠加 1px `#3C4655` Panel 遮住 1px 表头带及被裁字形/滚动行首残影。该规避只是设计器侧临时措施，仍占用 1px 交互带，应待引擎根修后恢复 ListView 原生表头。
- 另外 `ListView::setHeaderHeight` 当前仅接受 `px > 0`，宿主若要使用“无内置表头（0px）+ 自绘表头”也无法把表头高度设为 0（`setHeaderHeight(0)` 被忽略），只能压到 1px 规避。

### CR类型：bug

### 修订记录

#### 2026-12-29 设计器提出（用户反馈 + auto=2 实测 + 只读源码核对）

- 建议/接口：请引擎修复 `ListView` 绘制裁剪与无表头模式（不改 C ABI/Binding 形态，纯内部行为）：
  1. `ListView::draw()` 在绘制数据区（行背景/行边框/选中/悬停、单元格文本/控件、列竖网格线、水平网格线、排序/拖动/编辑相关行内绘制等）前，按实际 `dataY = multi ? m_headerHeight * sy : 0` 将裁剪区压到数据区 `SRect(ox, oy + dataY, dr.width, dr.height - dataY)`（与表头裁剪独立 push/pop），确保任何 `m_scrollOffsetV`（含半行/小数偏移、首行部分可见、底部越界）下行内容不进入表头区域，也不覆盖表头列分隔线；表头自身仍裁剪在 `[oy, oy + headerH)` 内。
  2. 允许 `header-height = 0`（`setHeaderHeight(0)` 生效，或在多列模式下 `0` 表示不绘制表头的高度为 0 的合法模式），同步核对 `dataY`、命中测试、可见行计算、滚动条、网格线、表头分隔线/列宽拖拽命中、leadingControl 布局在 headerHeight=0 时无除零/错位；保留现有正整数/小数高度行为。
  3. 测试/验收：引擎补 ListView 单测/像素探针——多列且 `header-height > 0`（如 26px 与 1px）、滚动偏移取整行与非整行（±0.5 行、跨首行/末行）、选中/悬停行跨越表头边界、多列竖向+水平网格线开启时，验证表头区域（含表头列分隔线）不被数据行绘制覆盖，数据区内容在边界处正确截断；`header-height=0` 时验证无表头绘制且数据区从 y=0 开始、命中/滚动/列宽拖拽正常；既有 ListView 全量/三后端测试不回归。
- 测试/验收：设计器侧当前保留 `#752/#753` 临时规避；待引擎修复并交付 release/submodule 后，设计器同步子模块、移除外部列标题/1px 遮罩并恢复 ListView 原生表头，回归组件部件弹窗滚动与 `main_layout --strict`、auto=2。
- 状态：设计器项 open（临时规避已上线，待引擎修复后移除并回归）；引擎项 open（待引擎确认/实施/交付）。

#### 2026-12-29 引擎分析与设计 v1.0（待独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261229002_ListViewHeaderClip_Design.md` v1.0（只读核对 `src/ListView.cpp:697-922,219-277,586-588,1581-1600,1295-1302`、`src/LayoutParser.cpp:908-957`、`docs/schema/declarative-ui.schema.json:1282-1285`）。
- 根因：`ListView::draw()` 仅有整控件 `pushClipRect`，表头先绘后数据行按 `oy + dataY*sy + (i*rowH - m_scrollOffsetV*sy)` 直接绘制，非整行/越界行覆盖表头；行 leading/cell 子控件在 `ControlImpl::draw()` 中无数据区裁剪；`setHeaderHeight` 仅接受 `px>0`，无法进入 `header-height=0` 无内置表头模式；低高度/0 高度下 `syncChildControls` 列头图标槽 `headerHeight-8` 为负，`hitTestColumnDivider` 未排除 0 高度。
- 设计结论：`setHeaderHeight` 接受有限非负值（0 合法；负/非有限忽略），归零时清理表头 hover/拖拽/cursor 状态；`draw` 保留整控件裁剪，增加表头裁剪 `headerClip`（`headerScreenH = clamp(multi ? headerHeight*sy : 0, 0, dr.height)`）与数据裁剪 `dataClip = [oy+headerScreenH, oy+dr.height]`；数据行/背景/文本/网格在 dataClip 内，表头自身在 headerClip 内；列分隔线 inset clamp（窄表头画满高、避免反向线段），列标题低高度隐藏槽时不让位；tooltip 候选与区域求交后以交后矩形登记；子控件按原 `m_children` 顺序绘制（保留 `inheritRenderer()`），列头 leadingControl 仅在 multi+slotSize>0 可见（Single/0/低高度隐藏防命中），行 leading/cell 与编辑框用 dataClip，滚动条维持原行为；`m_headerSlotControls` 成员 O(1) 分类无每帧堆分配；MouseDown/Up/Move 显式表头守卫；`hitTestColumnDivider` 0 高度返回 -1、区间 `[0, headerHeight)`，运行时拖拽关闭但程序化列宽 API 仍可用；single 模式/正数小数高度保持。
- 测试/文档计划：扩展 `test_listview.cpp` 属性/命中/滚动/程序化列宽/模式切换断言与 CABI checks、扩展 `test_fromsource_cabi.cpp` 无表头冒烟；新增标准 C++ 像素探针 `test/test_cr_listview_header_clip.cpp` 并显式加入 `test/CMakeLists.txt` `UI_TEST_EXECUTABLES`（26px/1px/0px、整行/半行滚动（v1.2 更正：向下为负 scrollY，见下）、选中/hover/网格/子控件/缩放/tooltip 边界等像素断言）；更新 `docs/controls/listview.html`（无表头示例、4.13.9/4.13.11、同布局对比截图 `listview-header-default.png`/`listview-header-height-0.png` 与 `listview-header-clip.png`）、properties/declarative-syntax/binding 说明、schema description、`design/ListView_Design.md`；新增 `layouts/cr_listview_header_default.json`/`cr_listview_header_height_0.json`（layouts_strict 自动校验）与 `shot_layouts/cr_listview_header_clip.json` + `manual_shots` `_wheel`；三后端 Debug/Release 全矩阵、tools 79/79 不回归；实施后由设计器移除 `#752/#753` 临时规避并联调。
- 历史更正（v1.3）：本 v1.0 记录中 `test/CMakeLists.txt` 注册/像素探针/截图布局/布局文件/负值 scrollY 等系 v1.1/v1.2/v1.3 整改内容；v1.0 初稿尚未注册新探针且滚轮配方符号有误（见下）。
- 状态：设计器项 open（临时规避已上线，待引擎修复后移除并回归）；引擎项 open（设计 v1.0 已输出，待独立文档检视与设计器/用户评审后实施/交付）。

#### 2026-12-29 引擎设计 v1.2（吸收第 1/2 轮独立文档检视整改；待第 3 轮独立文档检视与设计器/用户评审；未实施；v1.1 为第 1 轮整改过渡稿，未单独落镜像）

- 第 1 轮独立文档检视：结论有阻塞问题（CR29002 新像素探针未注册 `test/CMakeLists.txt`；另全局非阻塞含测试配方/截图/性能等）。v1.1 整改：显式将 `test_cr_listview_header_clip` 加入 `UI_TEST_EXECUTABLES`（内存 JSON/C++ API 无布局拷贝依赖）；列分隔线 inset clamp（窄表头满高）、列标题槽低高度隐藏不让位、tooltip 候选求交后登记、`m_headerSlotControls` O(1) 分类无每帧堆分配、Single/低高度/0 列头槽隐藏防命中、0 高度程序化列宽 API 仍可用、MouseDown/Up/Move 显式守卫、`ListView_Design.md` 与 4.13.9/4.13.11 更新计划。
- 第 2 轮独立文档检视：结论有阻塞问题（③滚轮 `scrollY` 符号写反：`ListView.cpp` 为 `offset - scrollY*rowHeight*3`，正值从 0 被 clamp 不滚动；④缺第 1 轮检视留痕/版本；另非阻塞含 1px 标题残影、tooltip Release 不可用、网格线颜色、Binding 路径、截图布局/外部 Label、回归脚本路径、0 高度列宽语义确认等）。v1.2 整改：统一负值滚动配方（`scrollY=-1`→72px 整行、`-0.5`→36px 1.5 行、`-2`→144px；像素探针/`_wheel` 截图/镜像/history 一致）；表头元素垂直定位改用 `headerScreenH`，`hfh > headerScreenH`（如 1px）跳过标题/箭头/阴影仅绘背景/分隔线；tooltip 边界断言仅 Debug（Release `Debug_SetMousePosition` 返回 0）；网格线按实际固定默认色采样、header=0 子用例关 gridlines；`test_release_binding_probe` 补 Binding `header-height=0` roundtrip；对比截图使用仅 `header-height` 差异的无外部 Label 同布局对，外部自绘表头另设 `layouts/cr_listview_header_external.json`；`manual_shots` 明确 `doc.erase("_wheel")` 与事件载荷 `delta@data+0/x@data+4/y@data+8`；`layout` strict 布局新增 default/height0/external；回归脚本路径差异（`run_regression.sh` 硬编码 `build/test/Debug`）改按实际 `build/sdl3/test/Debug` 等价扫描并在验收确认新 exe 输出；手册新增编号 4.13.12；列宽语义列为待设计器确认项；补记两轮检视记录/版本。
- 状态：设计器项 open（临时规避已上线，待引擎修复后移除并回归）；引擎项 open（设计 v1.2 已吸收第 1/2 轮独立文档检视整改，待第 3 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.3（吸收第 3 轮独立文档检视整改；待第 4 轮独立文档检视与设计器/用户评审；未实施）

- 第 3 轮独立文档检视：全局 3 阻塞均属 CR29001/历史记录，本 CR 无新阻塞；非阻塞整改：`m_gridlineColor` 行号改 `include/ListView.h:337`；表头/数据同色竖线增加 y 范围几何断言（分隔线仅在 inset 区间，表头带顶/底为背景色，数据竖线仅 dataClip 内）；补正向滚动 `scrollY=+0.5`（72→36px）与从 0 向上 clamp 为 0；`test_listview` 命中/列宽/槽可见断言改用已 `create()` 实例（不依赖未创建 `g_probe`）；行 leading/cell/编辑框 tooltip 候选绘制用 `pushCandidateClipRect(dataClip)`/`popCandidateClipRect`、列头 leadingControl 用 headerClip，补 tooltip 边界断言；`headerSlotVisible` 纳入 `m_rect.height>0`/`scaleY>0`；`docs/assets/controls/README.md` 登记新截图/布局与 `_wheel` 元数据白名单；§9 验收措辞与正文/设计器确认项统一（0 高度运行时拖拽关闭、程序化列宽 API 正常）；v1.1 阻塞计数口径改为“全局 3（本 CR 1）”；升 v1.3 并补第 3 轮记录。
- 状态：设计器项 open（临时规避已上线，待引擎修复后移除并回归）；引擎项 open（设计 v1.3 已吸收第 1/2/3 轮独立文档检视整改，待第 4 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.4（吸收第 4 轮独立文档检视整改；待第 5 轮独立文档检视与设计器/用户评审；未实施）

- 第 4 轮独立文档检视：1 阻塞属 CR29001 §3.2 范围矛盾，本 CR 无阻塞；非阻塞整改：`headerSlotVisible` 明确 `headerScreenH>0` 仅为必要条件（1..8px 槽不显示）；`m_headerSlotControls` 改 `std::unordered_set` 平均 O(1)；像素几何断言按半开区间明确（26px 线色 y=2..23、顶/底背景 y=0..1/24..25、数据 y>=26；1px 仅 y=0 表头，y=1 起数据）；`shot_layouts/README.md` 改为更新现有文件。
- 状态：设计器项 open；引擎项 open（设计 v1.4 已吸收第 1/2/3/4 轮独立文档检视整改，待第 5 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.5（吸收第 5 轮独立文档检视整改；待第 6 轮独立文档检视与设计器/用户评审；未实施）

- 第 5 轮独立文档检视：全局 1 阻塞属 CR29001 §3.2 范围矛盾；本 CR 无阻塞；非阻塞整改：N1 头部约束补全 `include/ListView.h`/测试/布局/截图脚本/文档/schema/release 范围并新增发布交付计划（§5 发布行 + §6.4：三后端六组合构建 → `make_release` 更新 release DLL/头/手册/截图/schema → `check_release_headers.py` PASS/内容核对 → 仅经交付通道同步设计器 `subModules/UICornerstone` 记录哈希差异 → 设计器移除 `#752/#753` 联调）；N2 表头裁剪区按半开 `[oy,oy+headerH)` 表述，`drawLine` 端点由后端决定，断言线色仅取内部 y=2..23、顶部背景 y=0..1、底部背景 y=25（y=24 不硬断言或须三后端校准）；§9 验收补发布交付；requirements 去多余空行并注明 v1.1 为第 1 轮整改过渡稿未单独落镜像（并入 v1.2 记录）。
- 状态：设计器项 open；引擎项 open（设计 v1.5 已吸收第 1/2/3/4/5 轮独立文档检视整改，待第 6 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.6（吸收第 6 轮独立文档检视整改；待第 7 轮独立文档检视与设计器/用户评审；未实施）

- 第 6 轮独立文档检视：全局 2 阻塞均属 CR29001；本 CR 无阻塞，非阻塞整改：§6.2 表头扫描排除列右缘分隔线 x 列并补单元格文本/阴影色，列分隔线仅按几何断言检验（避免同色同 x 误判）；§6.4 明确沿用既有交付通道保留子模块 `.git`/`LICENSE`/`README.md`，同步后 `python testing_scripts/check_release_headers.py --submodule-root D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone` PASS；§3.2 single 正常路径不变 + Multi→Single 残留列头槽按 §4.1 修正隐藏；约束/§5 明确 `src/LayoutParser.cpp` 仅允许注释/核对不改行为；校正 `cellRectLocal` 行号引用 `1496-1515`。
- 状态：设计器项 open；引擎项 open（设计 v1.6 已吸收第 1/2/3/4/5/6 轮独立文档检视整改，待第 7 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.7（吸收第 7 轮独立文档检视整改；待第 8 轮独立文档检视与设计器/用户评审；未实施）

- 第 7 轮独立文档检视：1 阻塞属本 CR §10 v1.6 修订记录被真实换行拆断且残留 CR29001 T10 引用；非阻塞整改：§10 v1.6 合并为单行完整表格并删除 T10 残留，补 v1.7 行；§5/§6.4/v1.6 命令改为完整 `python testing_scripts/check_release_headers.py --submodule-root D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone`；§4.1 列头标题让位公式改为按 X 缩放 `tx = x + (kTextLeftPad + slotSize + kIconSlotInset) * sx`，§6.2 增 `xScale=2/yScale=1` 非等比缩放断言；§6.2 补列右缘分隔线 x 列在 y=0..1/25 也须为表头背景色断言；1px 表头断言先三后端实测校准 `drawLine` 端点（允许线色/背景色之一但不得为数据像素，记录校准结果）。
- 状态：设计器项 open；引擎项 open（设计 v1.7 已吸收第 1/2/3/4/5/6/7 轮独立文档检视整改，待第 8 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.8（吸收第 8 轮独立文档检视非阻塞建议；待第 9 轮独立文档检视与设计器/用户评审；未实施）

- 第 8 轮独立文档检视：结论通过（无阻塞），另 4 项非阻塞建议（本 CR 1 项）：§6.3 校验命令改为实际构建产物 `build/tools/Debug/validate_layout.exe --strict ...`（Release 对应 `build/tools/Release/validate_layout.exe`），避免源码路径 `tools/validate_layout` 误用；§11 第 7 轮非阻塞计数口径统一为全局 7 项（本 CR 4 项）。
- 状态：设计器项 open；引擎项 open（设计 v1.8 已吸收第 1/2/3/4/5/6/7/8 轮独立文档检视整改，待第 9 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.9（吸收第 9 轮独立文档检视非阻塞建议；待第 10 轮独立文档检视与设计器/用户评审；未实施）

- 第 9 轮独立文档检视：结论通过（无阻塞，有非阻塞建议）。v1.9 整改（本 CR 3 项）：§6.3 校验命令补 `--schema=docs/schema/declarative-ui.schema.json --property-names=build/tools/generated/PropertyNames.h` 及 `ctest -R layouts_strict` 入口，实际可执行；§5/§7 将不存在的 `_manual` 元数据名称改为 `manual_shots` 探针元数据列表/白名单；§6.2 `xScale=2/yScale=1` 子用例明确 `header-height` 足够大（如 52px）或调小字号以保证 `hfh <= headerScreenH` 标题可观测。
- 状态：设计器项 open；引擎项 open（设计 v1.9 已吸收第 1/2/3/4/5/6/7/8/9 轮独立文档检视整改，待第 10 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 引擎设计 v1.10（吸收第 10 轮独立文档检视非阻塞建议；待第 11 轮独立文档检视与设计器/用户评审；未实施）

- 第 10 轮独立文档检视：结论通过（无阻塞，有非阻塞建议）；唯一非阻塞属 CR29001（其 TabControl onlyChild 核心用例依赖本 CR `header-height=0` 先落，已在 CR29001 §5/§6.1 补同批实施顺序与 `setMode(Single)`/大字号备选）；本 CR 正文无改动，仅同步版本与评审记录。
- 状态：设计器项 open；引擎项 open（设计 v1.10 已吸收第 1/2/3/4/5/6/7/8/9/10 轮独立文档检视整改，待第 11 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-29 独立文档检视闭环（第 11 轮通过，无问题；设计 v1.11；待设计器/用户评审；未实施）

- 第 11 轮独立文档检视（只读新会话）：结论 **通过（无问题，0 阻塞、0 非阻塞）**；本 CR 正文无变更，同步通过结论与评审状态，可提交设计器/用户评审。
- 状态：设计器项 open；引擎项 open（设计 v1.11 已通过第 11 轮独立文档检视（无问题），待设计器与用户评审；未实施）。

#### 2026-12-29 设计器评审（通过，无阻塞项；确认项 2 接受；用户确认进入实施）

- 评审对象：引擎 `design/CR20261229002_ListViewHeaderClip_Design.md` v1.11（第 11 轮独立文档检视通过，0 阻塞/0 非阻塞）；意见 `Temp/CR20261229001_29002_设计器设计评审意见.md`；设计器只读核对 `src/ListView.cpp`、`include/ListView.h`、`src/LayoutParser.cpp`、`Tooltip` API，未改引擎仓库。
- 结论：通过（无阻塞项，无新增非阻塞问题）。确认项 2：接受 `header-height=0` 时 `ListViewHitTestColumnDivider` 返回 -1、运行时表头分隔线拖拽关闭；外部自绘表头由调用方命中并调用程序化列宽 API（`ListViewSetColumnWidth`/`ListViewBeginColumnResize/Update/End`）；原生表头 `header-height>0`（含默认 28）分隔线 hover/拖拽保持正常，满足 CR“列宽拖拽正常”。设计器交付后将移除组件部件弹窗 `#752/#753` 外部列标题与 1px 遮罩，恢复 ListView 原生表头并回归部件弹窗滚动、`main_layout --strict`、Debug/Release auto=2 及 release 重打包。
- 设计状态：引擎设计升 v1.12 记录评审结论/确认项（技术方案无变更）；用户确认进入实施；实施完成后补实施/验证/交付与独立代码检视记录。
- 状态：设计器项 open（设计器评审通过，确认项 2 接受；待引擎交付后移除临时规避并回归）；引擎项 open（实施中）。

#### 2026-12-30 引擎实施/验证/文档/截图/schema/发布交付（设计 v1.13；待独立代码检视闭环）

- 按设计 v1.12 完成源码：`include/ListView.h` 新增私有 `m_headerSlotControls`；`src/ListView.cpp` 的 `setHeaderHeight` 接受有限非负值（0 合法，负/NaN/Inf 忽略）并在归零时清 hover/拖拽/光标，`draw()` 以 `headerClip`/`dataClip` 分层裁剪（表头低高度跳过标题/箭头/阴影、列分隔线 inset clamp、数据行/网格/行子控件/编辑框/tooltip 按数据裁剪、列头槽按分类与 `headerSlotVisible` 隐藏、标题让位按 X 缩放），Mouse 表头守卫与 `hitTestColumnDivider` 0 高度返回 -1/区间 `[0,height)`，程序化列宽 API 保持可用；`src/LayoutParser.cpp` 核对无需改动。未改 C ABI/Binding 形态/`PropertyNames.h`。
- 测试：`test_listview` 100/0、`test_tabcontrol` 53/0、`test_cr_listview_header_clip` Debug 37/0 / Release 32/0、`test_fromsource_cabi` 六组合通过（SDL3/SFML/raylib Debug/Release）、`test_release_binding_probe` SDL3 Debug/Release 142/0；tools `ctest` Release/Debug 均 79/79（`layouts_strict` 含 `cr_listview_header_default/height_0/external`）；全量 SDL3 Debug 回归 125 OK / 1 FAILED（test_cr_destroy_id 90s 超时，单独复跑 11/0 通过，已知偶发）。
- 文档/截图/schema：`docs/controls/listview.html`（4.13.12 + 三张 720×340 实际引擎截图 + `header-height` 0 语义）、`docs/appendix/{properties,declarative-syntax,binding,capi}.html`、`docs/cpp-binding.html`、`docs/assets/controls/README.md`、`testing_scripts/shot_layouts/README.md`、`design/ListView_Design.md`、`design/API_Mapping_Table.md`、`README.md` 刷新；新增 `layouts/cr_listview_header_{default,height_0,external}.json` 与 `testing_scripts/shot_layouts/cr_listview_header_clip.json`、`manual_shots` `_wheel`；`docs/schema/declarative-ui.schema.json` `header-height` 说明更新并由 `release/tools/validate_layout.exe --strict` 校验 3 个新布局 PASS。
- 发布：`make_release` 更新 `release/`（299 文件/docs 192 文件一致/DLL 哈希见 CR29001 记录），同步设计器 submodule 299 文件 0 差异（保留 `.git`/`LICENSE`/`README.md`），headers PASS 803；设计器可移除 `#752/#753` 联调。
- 状态：设计器项 open（待移除 `#752/#753` 并回归关闭）；引擎项 open（实施/验证/文档/发布交付完成，待独立代码检视闭环）。

#### 2026-12-30 第 1 轮独立代码检视整改（设计 v1.14；待第 2 轮独立代码检视闭环）

- 第 1 轮独立只读代码检视结论：有阻塞问题（源码无阻塞缺陷；全局 3 阻塞 + 6 非阻塞）；本 CR 阻塞 B2：像素探针缺 1px 分隔线 x 列/`header-height > 控件高`/顶部正向滚轮 clamp/末行 vMax clamp（新增 phase 10→13；Debug **37→49**、Release **32→44**，三后端六组合通过）；阻塞 B3：`docs/controls/listview.html` 4.13.12 补外部表头示例、C++/C ABI/C++ Binding 最小示例与 `manual_shots` 截图命令、4.13.4 槽宽 clamp，`docs/cpp-binding.html` 补 CR29002 说明；非阻塞 ownerImpl 生命周期/CHECK(true) 已整改；`test_listview` 100/0、`test_tabcontrol` 53/0、probe SDL3 154/0；`make_release`/submodule 重新同步；全量 SDL3 Debug 回归 126 OK / 0 FAILED。
- 状态：设计器项 open（待移除 `#752/#753` 并回归关闭）；引擎项 open（第 1 轮检视问题已整改并复测，待第 2 轮独立代码检视闭环；设计 v1.14）。

#### 2026-12-30 第 2 轮独立代码检视整改（设计 v1.15；待第 3 轮独立代码检视闭环）

- 第 2 轮独立只读代码检视结论：有阻塞问题（源码/测试/发布无阻塞；B2 闭合；1 文档阻塞属本 CR B3 整改残留）；整改：`docs/controls/listview.html` 4.13.12 截图命令工作目录改为 `testing_scripts/shot_layouts/`、外部表头示例替换为与 `layouts/cr_listview_header_external.json` 逐键一致的完整可加载 JSON（经 JSON 解析相等校验）、`release/docs`/submodule 重新镜像同步（DLL/tools 哈希不变）；像素探针 phase 1 补 hitTestRow 36px 偏移边界（保持 Debug 49/0、Release 44/0）；旧失败日志清理/发布脚本告警说明/`test_listview` 强引用释放见 CR29001 记录；全量 SDL3 Debug 回归 126 OK / 0 FAILED。
- 状态：设计器项 open（待移除 `#752/#753` 并回归关闭）；引擎项 open（第 2 轮检视问题已整改并复测，待第 3 轮独立代码检视闭环；设计 v1.15）。

#### 2026-12-30 第 3 轮独立代码检视通过（无阻塞）与引擎项 closed（设计 v1.16）

- 第 3 轮全新独立只读代码检视结论：**通过（无阻塞）**；确认第 2 轮文档阻塞（4.13.12 命令工作目录、外部完整可加载 JSON 与 `layouts/cr_listview_header_external.json` 逐键一致）及非阻塞（phase 1 hitTestRow 边界、旧失败日志清理、发布脚本告警说明、`test_listview` 强引用释放）全部闭合；最终记录/源码/测试/资产/发布/日志/编码一致；3 项非阻塞建议已落实（状态行最终闭环、validator 输出留存 `Temp/validate_layout_final.log`、Release `capture` 诊断说明）。
- 终态：三后端 Debug/Release `test_cr_listview_header_clip` Debug 49/0 / Release 44/0、`test_listview` 100/0、`test_tabcontrol` 53/0、`test_release_binding_probe` SDL3 154/0；tools ctest 79/79；全量 SDL3 Debug 回归 126 OK / 0 FAILED；`release/`（299 文件/docs 192 一致/headers 803 PASS）与设计器 submodule 0 差异；设计器可移除 `#752/#753` 并回归关闭。
- 状态：设计器项 open（待移除 `#752/#753` 并回归）；引擎项 closed（实施/验证/文档/截图/schema/发布交付/独立代码检视闭环完成）。未提交/推送。

#### 2026-12-30 设计器只读检视引擎实施交付通过 + 移除 #752/#753 恢复原生表头并 closed（设计 v1.17）

- 设计器对引擎实施交付只读检视结论：**通过（无阻塞问题、未发现中风险回归）**（`D:\GitSpace\CornerstoneDesigner\Temp\CR20261229001_29002_引擎实施设计器检视意见.md`）；核对 ListView 分层裁剪/低高度表头/`header-height=0`/列头槽隐藏/命中与程序化列宽/子控件与 tooltip 裁剪/测试/文档截图/schema/`release/` 与 submodule（299 文件 0 差异、`UICornerstone.dll` `c3a3647e…`）均通过。
- 设计器实施（只读核对自设计器报告与 `Temp/UICornerstone_配合修改清单_2026-12.md`，引擎未写入设计器仓库）：`src/CanvasPane.cpp` 移除外部三列 Label、`header-height=1` 覆盖与 1px 遮罩 Panel，部件列表改为 `ListView(20, 520, 560, 132)` 默认 28px 原生表头；`include/Designer/CanvasPane.h` 移除 `m_compPartsHeaderCover`；m3 断言更新为原生表头高度≥28、列表高度≥120（计数保持 1693）；`docs/13-components.html` 更新并同步 release/docs；设计器 history 追加 #756。
- 设计器验证（设计器报告）：Debug/Release 构建零警告；Debug/Release/发布包 auto=2 **1693/0**；Debug auto=3 REPORT-OK；Debug auto=4/5/6/7 **98/0、23/0、47/0、17/0**；`layouts/main_layout.json --strict` PASS；发布包重打包 `CornerstoneDesigner.exe` SHA-256 `3ef9b10e07676ab6603ffb67990662e16bdd6f8f4d0429530bdd7157ea7d9598`、`UICornerstone.dll` `c3a3647e…` 与引擎 release/submodule 一致、release/docs 与 docs 一致；设计器本轮任务报告：独立代码检视、独立文档检视均通过（无阻塞项）。
- 镜像同步：引擎 requirements/设计文档 v1.17/history 记录设计器项 **closed**、引擎项 closed；设计器低风险观察转为后续事项（引擎根目录 0 字节未跟踪文件已清理）；未改引擎源码/测试/发布产物，未提交/推送。
- 状态：设计器项 closed；引擎项 closed。

### CR状态

#### 设计器：closed（2026-12-30 引擎交付只读检视通过、移除 #752/#753 临时规避并恢复 ListView 原生表头，Debug/Release/发布包 auto=2 1693/0 与 Debug auto=3、Debug auto=4/5/6/7、strict、release 重打包通过）
#### 引擎：closed（2026-12-30 第 3 轮独立代码检视通过（无阻塞）；设计 v1.17（引擎闭环依据 v1.16，v1.17 为设计器验收/镜像同步）；实施/验证/文档/发布交付闭环）

## CR20261230001 NumericUpDown 箭头区域绘制未使用主题颜色属性

### 现状

- 设计器明亮主题验收：属性面板/对话框 NumericUpDown 上下箭头仍为默认深灰块（背景 #373737、箭头 #B4B4B4），与亮色输入框不协调；主题规则 `numeric-up-down` 已设置 `arrow` / `arrow-hover` / `arrow-pressed`，但视觉无变化。
- 引擎只读核对 `src/NumericUpDown.cpp::draw()`：
  - 三角与箭头区域背景直接使用 `ConstDef::NUMERICUPDOWN_ARROW_BG/_HOVER/_PRESS`、`NUMERICUPDOWN_ARROW_COLOR/_HOVER/_PRESS_COLOR`、`NUMERICUPDOWN_SEPARATOR_COLOR` 常量；
  - 成员 `m_arrowColor/m_arrowHoverColor/m_arrowPressColor` 仅在 setter/getter 中读写，绘制完全未引用，`numeric-up-down` 主题色属性实际无效；
  - 颜色属性键仅有 `arrow`/`arrow-hover`/`arrow-pressed`，缺少箭头区域背景/分隔线主题键或按控件的派生规则。
- 设计器实测（release DLL `c3a3647e…` + `layouts/designer_theme_light.json`）：NumericUpDown 30px 高捕获箭头区像素为 (55,55,55) 背景与 (180,180,180) 三角，证实绘制未取主题色。

### CR类型：bug

### 修订记录

#### 2026-12-30 设计器提出（亮色主题视觉验收 + 只读源码/像素实测核对）

- 建议/接口（不改 C ABI/Binding/JSON schema 形态；如需新增属性键请同步 `PropertyNames`/schema/文档）：
  1. `NumericUpDown::draw()` 三角色改取 `m_arrowColor/m_arrowHoverColor/m_arrowPressColor`（`kArrow`/`kArrowHover`/`kArrowPressed` 已存在并已主题接入）；
  2. 箭头区域背景/分隔线支持随主题/控件配色派生：可直接由控件背景+状态派生（如正常背景/箭头色混合）或新增可主题颜色键（如 `arrow-bg`/`arrow-bg-hover`/`arrow-bg-pressed`/`arrow-separator`，如新增键请同步主题 schema/文档与默认值）；明亮主题下应为浅色底/深色箭头、暗色保持现状；
  3. 保留按下/悬停状态、禁用态与 1px 分隔线绘制；补单测/像素探针验证 `arrow`/`arrow-hover`/`arrow-pressed` 及暗/亮主题切换实际生效。
- 验收：亮色主题 NumericUpDown 箭头区不再出现深灰默认块，箭头色与主题声明一致；暗色主题不回归；三后端与既有 NumericUpDown 交互测试通过。
- 设计器侧：已完成主题规则声明与滚动条/输入框其它修复；NumericUpDown 箭头视觉待引擎交付后回归。不修改引擎仓库、未提交/推送。
- 状态：设计器项 open（待引擎修复后同步子模块复验亮/暗主题箭头）；引擎项 open（待确认/实施/交付）。

#### 2026-12-31 引擎分析与设计 v1.0（待独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261230001_NumericUpDown_ArrowTheme_Design.md` v1.0（只读核对 `src/NumericUpDown.cpp:52-111,20-24,278-319`、`src/ConstDef.cpp:186-193`、`src/ThemeStyle.cpp:664-755`、`docs/controls/numericupdown.html:57-59`）。
- 根因：主题通用颜色通道已将 `arrow`/`arrow-hover`/`arrow-pressed` 写入 `m_arrowColor*`，但 `NumericUpDown::draw()` 仍直接使用 `NUMERICUPDOWN_ARROW_*_COLOR` 与 `NUMERICUPDOWN_ARROW_BG*`/`SEPARATOR_COLOR` 常量，成员颜色未被绘制消费；箭头区背景/分隔线无主题派生。
- 设计结论：不改 ABI/Binding/PropertyNames/schema、不新增 `arrow-bg`/`arrow-separator` 键；`draw()` 三角改用 `m_arrowColor/m_arrowHoverColor/m_arrowPressColor`；箭头区背景按 `blend(当前状态背景B, 当前箭头色, t)` 派生（normal/hover/press 系数 10/135、20/210、30/175，默认暗色 B=(45,45,45) 精确还原旧值 55/65/75），分隔线 `B*40/45`（默认 40）；禁用态忽略 hover/press、背景取 disabled 背景按正常系数混合、三角取 `arrow`、`update()` 禁用清零瞬时标志；1px 分隔线/几何/交互不变。
- 测试/文档计划：新增 `test_cr_numericupdown_arrow_theme` 像素探针（默认暗色基线精确像素、主题三态色、亮暗切换、禁用态、几何/缩放、C++/CABI/Binding 三入口，六组合矩阵）；扩展属性/交互回归；更新 numericupdown 手册（主题生效/派生/禁用/示例）、亮暗对比截图与可复现布局、设计文档、API 映射/README；发布同步与设计器验收闭环。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.0 已输出，待独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 1 轮独立文档检视整改（设计 v1.1；待第 2 轮独立文档检视与设计器/用户评审；未实施）

- 第 1 轮全新独立只读文档检视结论：有阻塞问题（2 阻塞 + 非阻塞）；已修改 `design/CR20261230001_NumericUpDown_ArrowTheme_Design.md` v1.1：①澄清“默认无主题精确还原旧常量”与“设计器暗色主题（`designer_theme.json` 声明 background=#171B22/arrow=#9AA7B8/arrow-hover=#4C8DFF/arrow-pressed=#3B73D1）声明开始生效、暗色箭头像素变化约 `(33,37,45)`/`(154,167,184)`，设计器需更新暗色验收基线”并补真实主题值测试与确认项；②`arrowState` 显式映射 `m_btnUpPressed/m_btnDownPressed→Pressed`、箭头悬停→Hover、禁用→Disabled（修正 `handleArrowPress` 不置 `ControlState::Pressed` 导致 `background.pressed` 不生效），改用 `ControlImpl::resolveStateColor`；③分隔线 `shade` 保持背景 alpha；④修正 ThemeStyle 行号 `768-770`、测试/修订记录同步。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.1 已吸收第 1 轮独立文档检视整改，待第 2 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 2 轮独立文档检视整改（设计 v1.2；待第 3 轮独立文档检视与设计器/用户评审；未实施）

- 第 2 轮全新独立只读文档检视结论：有阻塞问题（§6.2 缺设计器暗色主题真实值像素用例而 §8 声称覆盖 + 非阻塞）；已修改设计 v1.2：§6.2 新增用例 7，明确 `background=#171B22`/`arrow=#9AA7B8`/hover `#4C8DFF`/pressed `#3B73D1` 下正常/悬停/按下箭头区背景 `(33,37,45)`/`(28,38,55)`/`(29,42,64)`、三角 `(154,167,184)`/`(76,141,255)`/`(59,115,209)`、分隔线 `(20,24,30)` 及禁用态预期；§4.1 明确 `activeArrowColor` 与局部 `StateColor` 副本伪代码；修正 v1.1 修订记录表格 `||` 破损。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.2 已吸收第 2 轮独立文档检视整改，待第 3 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 3 轮独立文档检视整改（设计 v1.3；待第 4 轮独立文档检视与设计器/用户评审；未实施）

- 第 3 轮全新独立只读文档检视结论：有阻塞问题（仅 5 份文档 §11/§12 末尾过期“待第 2 轮…”占位行 + 全局记录；本 CR 第 2 轮阻塞复核通过，另非阻塞建议）；已修改设计 v1.3：删除过期占位行；§6.2 用例 7 禁用态写死设计器暗色主题真实值（`numeric-up-down:disabled` 背景 `var(--ds-button-disabled-bg)=#2B3038`=(43,48,56)，箭头区底 `(51,57,65)`、分隔线 `(38,43,50)`、三角 `(154,167,184)`）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.3 已吸收第 3 轮独立文档检视整改，待第 4 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 4 轮独立文档检视整改（设计 v1.4；待第 5 轮独立文档检视与设计器/用户评审；未实施）

- 第 4 轮全新独立只读文档检视结论：有阻塞问题（2 项全局/其他文档阻塞，本 CR 无阻塞，另非阻塞：主题行号应精确为 136-143、§11 第 3 轮记录层级）；已修改设计 v1.4：`designer_theme_light.json`/`designer_theme.json` 引用行号改 `136-143`（主规则 136-140 + disabled 141-143）；§11 第 3 轮记录提升为顶层条目；第 2/3 轮整改复核通过。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.4 已吸收第 4 轮独立文档检视整改，待第 5 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 5 轮独立文档检视通过（设计 v1.5；待设计器与用户评审；未实施）

- 第 5 轮全新独立只读文档检视结论：**通过（无阻塞）**；第 4 轮两项阻塞（CR31001 §11 缺第 3 轮记录、CR30004 打开态切主题 ContextMenu popup 边框/背景重开）均闭环，其余文档/镜像/格式一致；非阻塞文字澄清已顺手同步（CR30002 回调补 `fromTheme`、CR31001 缓存/辅助声明 protected/统一 flush 后 sync）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.5 已通过第 5 轮独立文档检视（无阻塞），待设计器与用户评审；未实施）。

#### 2026-12-31 引擎设计 v2.0 按用户评审意见修订（取消自动派生，新增显式颜色键；待全新独立文档检视与设计器/用户评审；未实施）

- 用户评审意见（2026-12-31）：NUD 箭头背景色/分隔线使用自动派生色不能确保让开发者满意。
- 已修订 `design/CR20261230001_NumericUpDown_ArrowTheme_Design.md` v2.0：取消 v1.x 的“背景+箭头色混合/亮度”自动派生，新增 4 个显式颜色属性键 `arrow-bg`/`arrow-bg-hover`/`arrow-bg-pressed`/`arrow-separator`（默认沿用旧常量 `#373737`/`#414141`/`#4B4B4B`/`#282828`，无自动派生；与既有 `arrow`/`arrow-hover`/`arrow-pressed` 共 7 键全部由 `draw()` 直接取成员）；同步 `include/PropertyNames.h`（803→807 常量）、`NumericUpDown` 私有成员/可选 Builder 方法、`setColorProperty/getColorProperty`、`LayoutParser::parseNumericUpDown` 解析 7 键、`ThemeStyle::captureExplicitFromJson` 7 键显式采集、`docs/schema/declarative-ui.schema.json` `numeric-up-down` 新增 7 个颜色字段、`update()` 禁用清理瞬时标志、手册/属性速查/截图/测试/发布交付计划；三态优先级/禁用复用 `arrow-bg`+`arrow-separator`+`arrow`、1px 分隔线、几何/交互保持不变；设计器亮/暗主题集成时需在 `numeric-up-down` 规则显式补充 4 新键（引擎不再自动派生，见设计 §9 依赖项）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.0 已按用户评审意见修订为显式颜色键方案，待全新独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 6 轮独立文档检视整改（设计 v2.1；待第 7 轮独立文档检视与设计器/用户评审；未实施）

- 第 6 轮全新独立只读文档检视（针对 v2.0）结论：CR30001 v2.0 无阻塞；另若干项必须整改的事实/示例/边界问题；已修订 `design/CR20261230001_NumericUpDown_ArrowTheme_Design.md` v2.1：①主题示例 `--ds-field-alt`（设计器主题未定义）改既有 `--ds-panel-alt`；②`LayoutParser::parseNumericUpDown` 改为严格颜色解析（`SColor::fromHex`/对象字段校验，失败 warn 跳过保留默认，不直接使用失败返回白色的 `parseColor`）；③`captureExplicitFromJson` 的 7 键显式采集同时支持字符串与 `{r,g,b,a}` 对象，§6.1 补对象形式显式优先与非法颜色保留默认断言；④删除 §9“退回自动派生”表述，明确显式主题声明是唯一配套；⑤`check_release_headers.py` 描述修正为以核心头为基准同步/比对（`--fix`）并确认输出 `count=807`，非硬编码期望值；⑥修正 `NumericUpDown.cpp` draw/初始化与 `LayoutParser.cpp` 行号。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.1 已吸收第 6 轮独立文档检视整改，待第 7 轮全新独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 7 轮独立文档检视通过（设计 v2.1）与非阻塞订正（v2.2；待第 8 轮复核与设计器/用户评审；未实施）

- 第 7 轮全新独立只读文档检视（针对 v2.1）结论：**通过（无阻塞）**；非阻塞事实性建议：`LayoutParser.cpp` `parseNumericUpDown` 行号 `3006-3057`、严格颜色解析需明确 `#RRGGBB[AA]` 预校验（`SColor::fromHex` 自身不严格）及对象分量范围、第 6 轮记录项数措辞；已在 v2.2 订正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.2 已吸收第 7 轮独立文档检视非阻塞订正，待第 8 轮独立文档检视复核与设计器/用户评审；未实施）。

#### 2026-12-31 第 8 轮独立文档检视通过（设计 v2.2）与非阻塞订正（v2.3；待第 9 轮复核与设计器/用户评审；未实施）

- 第 8 轮全新独立只读文档检视（针对 v2.2）结论：**通过（无阻塞）**；仅 3 处非阻塞记录/措辞一致性建议：`parseOptionalColor` 明确为拟新增/暂名严格颜色解析辅助函数、第 6 轮记录“若干项”措辞同步 requirements/history、CR30002 第 7 轮记录使用无关决策点编号/省略编号的措辞；已全部在 v2.3 订正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.3 已吸收第 8 轮独立文档检视非阻塞订正，待第 9 轮独立文档检视复核与设计器/用户评审；未实施）。

#### 2026-12-31 第 9 轮独立文档检视通过（设计 v2.3）与版本记录措辞订正（v2.4；待第 10 轮复核与设计器/用户评审；未实施）

- 第 9 轮全新独立只读文档检视（针对 v2.3）结论：**通过（无阻塞）**；仅 2 处非阻塞版本记录一致性措辞：CR30001 §9 第 5 条漏列 v2.3/第 8 轮订正、§9 第 2 条“v2.0/v2.1”范围过期；已订正为 v2.0–v2.4（v2.x）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.4 已订正版本记录一致性措辞，待第 10 轮独立文档检视复核与设计器/用户评审；未实施）。

#### 2026-12-31 第 10 轮独立文档检视通过（设计 v2.4；待设计器与用户评审；未实施）

- 第 10 轮全新独立只读文档检视（针对 v2.4）结论：**通过（无问题）**；无阻塞、无遗留问题或明显错别字；可提交设计器与用户评审。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.4 已通过第 10 轮独立文档检视（无问题），待设计器与用户评审；未实施）。

#### 2026-12-31 设计器评审修订（设计 v2.5；待设计器快速确认复核与用户评审；未实施）

- 设计器评审意见（`Temp/CR20261230001-004_31001_设计评审意见.md`）：需修订（1 阻塞：严格颜色解析拒绝契约化的 `#RGB`；另非阻塞：4 个主题文件集成口径、定稿 Builder `setArrowStyleColors`、跨文档 PropertyNames 批次计数统一）。
- 已修订 `design/CR20261230001_NumericUpDown_ArrowTheme_Design.md` v2.5：严格解析支持 `#RGB`（逐位双写）/`#RRGGBB`/`#RRGGBBAA`/`{r,g,b,a}` 对象，明确拒绝 4 位 `#RGBA`，与 CR30003 共用解析/显式采集辅助；定稿 `NumericUpDownBuilder::setArrowStyleColors(...)` 公共方法并同步头文件/API 映射/测试；§9 记录设计器确认（不新增禁用键、四个主题文件 `layouts/designer_theme_light.json`/`layouts/designer_theme.json`/`themes/theme_light.json`/`themes/theme_dark.json` 与 auto=2 断言）；批次 PropertyNames 最终 805（本 CR +4、CR30002 -2）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.5 已按设计器评审修订，待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器评审后第 1 轮独立文档检视（设计 v2.5；待第 2 轮独立文档检视复核与设计器快速确认；未实施）

- 第 1 轮全新独立只读文档检视（针对设计器评审修订版）结论：**通过（无阻塞）**；无阻塞级事实错误或内部矛盾；5 项非阻塞事实/笔误已在本轮同版本修正（CR30002/CR31001 主题 class 选择器 `scrollbar.codeeditor-scrollbar`→`scroll-bar.codeeditor-scrollbar`；CR30002 `现实无`→`现状无`；CR31001 `角落属性`→`圆角属性`；CR30003 设计器主题行号 `color-picker:144-146`/`dialog:205-207` 与 §6.2.5 对象形式像素说明）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.5 已按设计器评审修订并完成第 1 轮独立文档检视非阻塞修正，待第 2 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 2 轮独立文档检视（设计 v2.5；待第 3 轮独立文档检视复核与设计器快速确认；未实施）

- 第 2 轮全新独立只读文档检视（针对设计器评审修订版修正）结论：**通过（无阻塞）**；设计器评审要求与第 1 轮修正均已核对通过；CR30002 另指出 2 处编辑/版本引用残留（§3.1 `SetFloat("thickness"/"thickness")` 重复键、§2.2 `见 v2.4 审计`），已在同版本修正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.5 已通过第 2 轮独立文档检视复核（无阻塞）并完成两处笔误修正，待第 3 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 3 轮独立文档检视通过（设计 v2.5；待设计器快速确认复核与用户评审；未实施）

- 第 3 轮全新独立只读文档检视（针对设计器评审修订版及其修正）结论：**通过（无问题）**；设计器评审意见及第八/九节最终方向全部落实，无阻塞级事实错误、内部矛盾或版本/状态/记录不一致；可提交设计器快速确认与用户评审。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.5 已按设计器评审修订并通过设计器评审后第 3 轮独立文档检视（无问题），待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器快速确认复核通过（设计 v2.5；待用户评审；未实施）

- 设计器快速确认复核（`Temp/CR20261230001-004_31001_设计评审意见.md` §十）：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见（CR30001 #RGB/Builder/四主题/805；CR30002 B+D7+D4/移除宿主旧键与 2 常量/part-scroll-bar 单键/全量审计/迁移/snapshot；CR30003 popup-bg 对象显式/保留 Slider track/后续 CR；CR30004 共享 ThemeRuntime；CR31001 §4.6 合并契约/批次 805）；可提交用户评审后启动实施。
- 状态：设计器项 open（快速确认已通过，待引擎交付后按既定计划联调/移除兜底/更新主题与 D7 部件行/迁移脚本）；引擎项 open（设计 v2.5 设计器快速确认复核通过（无阻塞），待用户评审；未实施）。

#### 2027-01-01 设计器复检/集成闭环（引擎交付已同步）

- 引擎交付只读复检通过（无阻塞）：`NumericUpDown::draw` 改取 7 个箭头颜色成员、PropertyNames 新增 4 键（最终批次 805），DLL 与子模块一致；详见 `Temp/CR20261230001-004_31001_引擎代码检视意见.md` §六。
- 设计器：4 个主题文件 `numeric-up-down` 均补齐 `arrow-bg`/`arrow-bg-hover`/`arrow-bg-pressed`/`arrow-separator`（与既有 `arrow`/`arrow-hover`/`arrow-pressed` 共 7 键；设计器亮主题映射 `--ds-panel-alt`/`--ds-tab-hover`/`--ds-tab-selected`/`--ds-line`，设计器暗主题对应 ds 变量；项目明亮/暗模板使用模板变量/色值）；`Temp/verify_theme_templates.py` 校验 7 键并把 4 新键加入 COLOR_KEYS；`auto=2` 视觉契约校验 4 文件 7 键与运行时动态 NumericUpDown 亮色 7 色读回。
- 验证：Debug/Release 构建零警告；`auto=2` **1736/0**（Debug/Release）；主题模板脚本通过；详见 `design/08` v1.6、`design/05` v3.202。
- 状态：设计器项 closed；引擎项以引擎仓库 `requirements/UICornerstone_配合修改清单_2026-12.md` 为准（已 closed），本清单不代改引擎项。

### CR状态

#### 设计器：closed（2027-01-01 交付复检通过；4 主题 7 色键 + auto=2 视觉契约/运行时 7 色断言通过）
#### 2027-01-01 引擎实施/测试/文档/schema/发布/子模块同步（用户已批准实施；已完成实施/验证/发布与三轮独立代码检视闭环）

- 按设计 v2.5 实施 CR30001：`StrictColor.h` 严格解析（`#RGB`/`#RRGGBB`/`#RRGGBBAA`/`{r,g,b,a}`，拒绝 `#RGBA`）；PropertyNames +4 键（kArrowBg/kArrowBgHover/kArrowBgPressed/kArrowSeparator）；NumericUpDown 7 色 set/get/draw/禁用清标志 + Builder `setArrowStyleColors`；LayoutParser 7 键严格解析；ThemeStyle 显式采集 7 键字符串/对象；schema 7 字段与 LayoutValidator/ComponentValidation `#RGB` 支持；新增 `test_cr_numericupdown_arrow_theme` 14/14、布局 `layouts/cr_numericupdown_arrow_theme.json` strict PASS、截图 `numericupdown-arrow-theme.png`；手册/README/API 映射/CABI 文档同步。
- 状态：设计器项 open（原状态未改）；引擎项 closed（设计器检视 B1 已修复并补回归测试，非阻塞建议已处置；第 4 轮通过（无阻塞）、第 5 轮独立代码检视通过（无问题）；实施/验证/文档/schema/发布/子模块同步与独立代码检视闭环完成，待设计器 B1 复检与后续集成；设计器项保持 open 未改）。

#### 引擎：closed（2027-01-01 实施/验证/发布/子模块同步完成；第 1~5 轮独立代码检视通过，设计器检视 B1 已修复并补测（embedded 77/77、menu 38/38）、非阻塞建议已处置；最终 Release DLL md5 `cef1629f1103ba507aa7b43dd38c1463`；待设计器 B1 复检与后续集成；设计器项保持 open）

- 2027-01-01 独立代码检视第 1 轮（全新只读会话）：**通过（无阻塞）**；非阻塞项 F1–F7 已整改/登记（F1 StrictColor/SColor/LayoutParser/validator 统一严格颜色；F2 ListView 数据裁剪与滚动条带派发守卫；F3 ComboBox 隐藏条保留厚度；F4 MenuPanel/MenuBar 字号主题/inheritPass；F5 测试覆盖 14/54/54/30/35 + validator 负例；F6 手册/schema/内部设计文档同步；F7 ComboBox 偏移保留已修，TreeView scaleX/弱引用清理/warning 去重登记后续）。修复后复测：tools ctest Debug/Release 84/84；SDL3 Debug 全量回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）；`make_release` 重建三后端 Release 并同步 `release/`/子模块，headers PASS 805，release/子模块 `UICornerstone.dll` md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。引擎项保持 open 待第 2 轮全新独立只读会话复核；设计器项保持 open 未改。

- 2027-01-01 独立代码检视第 2 轮（全新只读会话）：**通过（无阻塞）**；确认 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）符合事实；非阻塞建议 4 项已处置（requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>` 并重建 Release 验证、`make_release` 既有批处理回显噪声记录）；引擎项保持 open 待第 3 轮全新独立只读会话最终复核。
- 2027-01-01 独立代码检视第 3 轮（全新只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 `make_release` clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、tools schema 一致、回归日志 105 OK / 0 FAILED、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留；引擎项置 closed，设计器项保持 open 未改。

- 2027-01-01 设计器代码检视（`CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 1 阻塞（CR20261230002 B1）+ 非阻塞建议；引擎已修复 B1（ListView 滚轮 `vMax/hMax` 改用滚动条 max 与 `rangeV/rangeH` 一致）并补 6 组滚轮边界回归（`test_cr_embedded_scrollbar` 77/77）；ComboBox 重建偏移仅打开态保留（关闭重开重置 0）；ThemeStyle `applySubtree` 异常安全恢复；ListView 行子控件越出数据视口/滚动条带整体隐藏（跨表头边界由数据区裁剪显示）已文档化；Menu 补隐藏 contextMenu/menuPool 游离 MenuItem/applyControl 结构用例（38/38）；ColorPicker/Menu 自动像素探针以实际引擎截图手工验证替代并登记后续；README/文档计数同步；全量回归 105 OK / 0 FAILED、tools ctest 84/84；`make_release` 重建并同步 `release/`/子模块，最终 DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、headers 805 PASS、release/子模块 306 文件零差异；引擎项 open 待第 4 轮全新独立只读会话复核与设计器复检（设计器项保持 open 未改）。

- 2027-01-01 独立代码检视第 4 轮（全新只读会话）：**通过（无阻塞）**；确认 B1 修复（ListView 滚轮取滚动条 max 与 rangeV/rangeH 一致）与 6 组滚轮边界回归有效（旧实现会失败）、非阻塞项处置落实、测试计数 77/77 与 38/38、发布同步/headers/docs 一致；2 项文档措辞/编号建议已修正（ListView 行子控件越出数据视口/滚动条带整体隐藏精确表述；CR30002 `#4 ComboBox` 编号），同步 release/docs 与设计器 submodule docs；引擎项保持 open 待第 5 轮全新独立只读会话复核与设计器复检。

- 2027-01-01 独立代码检视第 5 轮（全新只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、docs/release docs 199 文件与 release/设计器 submodule 306 文件零差异、docs/schema 与 release/tools/schema 一致、headers 805 PASS、最终哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 全角括号已补齐；引擎项置 closed（待设计器 B1 复检与后续集成），设计器项保持 open 未改。

## CR20261230002 TreeView/ListView/ComboBox 内建滚动条宽度硬编码且不可由主题/属性调小

### 现状

- 设计器亮色主题视觉验收：要求统一并调小设计器内所有滚动条厚度（当前画布/属性动态条 12px、CodeEditor 12px、TextArea 16px、左侧 TreeView 16px、ListView 14px、ComboBox 下拉 16px），不一致且动态行/侧栏占位偏厚。
- 引擎只读核对：
  - `TreeView::create()`/`updateScrollBar()` 与 `draw()` 固定使用 `ConstDef::SCROLLBAR_WIDTH = 16.0f` 作为滚动条 rect 宽度与内容预留（`draw()` 每次重设 rect，属性 `thickness` 也会在下一帧被覆盖）；
  - `ListView::create()/draw()` 固定 `kScrollbarW = 14.0f`（与 `ConstDef::SCROLLBAR_WIDTH=16` 亦不一致），`updateScrollBars()` 不提供宽度配置；
  - `ComboBox::create()/rebuildPopupContent()/draw()` 固定使用 `ConstDef::SCROLLBAR_WIDTH` 作为下拉滚动条 rect 宽度与文本裁剪扣除；
  - `TreeView/ListView/ComboBox` 的 `setFloatProperty` 均未处理 `scrollbar-thickness`；主题 `scroll-bar` 的 `thickness` 只改 standalone ScrollBar rect，无法影响三者布局预留/每帧重置后的内建条；`ScrollBar::setThickness` 仅影响 minThumbLength，不改绘制宽度。
- 设计器侧已把自建滚动条（画布、属性动态区、CodeEditor、属性行 TextArea）统一为 8px，并对设计器主界面 TreeView 采用“内建条同背景色遮罩 + 叠加 8px 细条”的临时兜底；ListView/ComboBox 内建条仍为引擎固定宽度，需引擎根修后去除兜底。

### CR类型：requirement

### 修订记录

#### 2026-12-30 设计器提出（亮色主题视觉验收 + 只读源码核对）

- 建议/接口（优先属性/主题化，保持旧布局默认 16px 兼容）：
  1. 为 `TreeView`/`ListView`/`ComboBox` 提供可配置的内建滚动条厚度（建议通用属性 `scrollbar-thickness` Float，默认 16；`ListView` 硬编码 14 同步改为默认 16 或保留 `scrollbar-thickness` 可覆盖），布局预留、滚动条 rect、文本/内容裁剪、命中/滚轮/拖动全部按该厚度计算；
  2. 允许主题 `scroll-bar` 声明的 `thickness`/`scrollbar-thickness` 作用于内建滚动条（或在上述三控件主题规则透传到内建条），主题切换/缩放/重建/弹出下拉后保持（不每帧重置回常量）；
  3. 补 TreeView/ListView/ComboBox 滚动条宽度单测/像素探针（默认值兼容、自定义 8px 下内容预留/绘制/命中/滚动范围正确、暗/亮主题与三后端不回归）。
- 验收：三控件可在布局/属性中统一设 8px 并保持，视觉条宽与内容预留一致；设计器同步子模块后移除 TreeView 遮罩/叠加兜底并统一全部滚动条厚度。
- 设计器侧：自建滚动条已统一 8px 并验证；内建 TreeView 兜底已上线，ListView/ComboBox 最终宽度待引擎交付。不修改引擎仓库、未提交/推送。
- 状态：设计器项 open（待引擎交付后移除兜底并统一复验）；引擎项 open（待确认/实施/交付）。

#### 2026-12-31 引擎全量滚动条审计与设计 v1.0（方案 A/B/C 对比与 D1-D6 待用户/设计器评审决策；未实施）

- 设计文档：`design/CR20261230002_InternalScrollbar_Thickness_Design.md` v1.0。
- 全量审计（只读源码）：§2 逐一核对独立 `ScrollBar`（`thickness`=rect 短边 vs `scrollbar-thickness`=最小滑块长的语义分叉，`LayoutParser.cpp:3321-3379`）、TreeView（`ConstDef::SCROLLBAR_WIDTH=16` 硬编码，布局/裁剪/命中/getNodeRect 全耦合，已有 GetPtr `scroll-bar`/`h-scroll-bar`）、ListView（`kScrollbarW=14` 硬编码，`updateScrollBars()` 不更新 rect、resize 后 bar 不跟随，无 GetPtr）、ComboBox（`SCROLLBAR_WIDTH=16` 硬编码，popup 懒构建/关闭期不在主题遍历池，已有 `list-scroll-bar` 但首次打开前 `ownsControl` 可能拒绝句柄操作，无 `scrollbar-thickness`）、TextArea/CodeEditor（已有 `scrollbar-thickness` 属性，内建条为 ScrollBar 子控件但无 GetPtr，主题 `scroll-bar thickness` 不联动宿主），以及 TabControl 自绘 5px 悬浮滚动条（CR20261223001/23003 契约，明确不纳入本次）与设计器自建条（非引擎范围）。
- 方案对比（§4）：A=仅控件级 `scrollbar-thickness` 属性（JSON 布局/schema/主题控件规则可用，实现小，但无法 GetPtr 直控内嵌条、ListView/TextArea/CodeEditor 句柄空白）；B=仅 GetPtr 暴露内嵌 ScrollBar 并 embedded 受管控件直控（直觉统一、不新增控件属性，但布局 JSON 逐控件属性无法声明，主题 JSON 只支持 `scroll-bar`/class 选择器且无后代选择器，ComboBox 首次打开前归属/弹窗主题/按实例区分受限）；C=双入口统一（控件 `scrollbar-thickness` 属性 + GetPtr 内嵌受管控件，共享宿主厚度状态、显式覆盖优先级明确、主题 JSON 可用并可按 D6 加内建条主题 class；实现/测试面最大）——引擎推荐 C，待用户与设计器决策。
- JSON 支持边界（§4.4 补充）：主题样式 JSON（含布局顶层 `theme`）可支持——通过 `scroll-bar` 选择器（可选按宿主 class 如 `scroll-bar.treeview-scrollbar`）作用于内嵌 ScrollBar（embedded 厚度声明经回调宿主重排）；布局 JSON 的控件对象逐实例声明内嵌条属性在仅 GetPtr 方案不支持（无引用内嵌子控件属性语法），需方案 A/C 的 `scrollbar-thickness` 控件属性；GetPtr 属运行期代码/脚本入口，显式设置可被 ThemeRuntime 记录并保持，并非仅静态。
- 实施/测试/文档计划：§5-§9 给出以 C 为基线的宿主厚度状态/校验、TreeView/ListView/ComboBox 常量替换与 rect 同步（ListView resize 修复）、`ScrollBar` embedded 回调、`ThemeRuntime::applySubtree` 与 ComboBox popup 主题代际、GetPtr 暴露/归属（ComboBox 首次打开前修复；可选 D4 TextArea/CodeEditor 暴露）、双入口优先级、结构/像素/三后端测试、schema 三控件 `scrollbar-thickness`、手册/截图/发布交付与设计器移除 TreeView 遮罩兜底计划。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.0 已输出，含方案 A/B/C 优缺点对比与决策点 D1-D6，待用户/设计器评审选定方案及独立文档检视；未实施）。

#### 2026-12-31 第 1 轮独立文档检视整改（设计 v1.1；待第 2 轮独立文档检视与设计器/用户评审决策方案 A/B/C；未实施）

- 第 1 轮全新独立只读文档检视结论：有阻塞问题（ListView 布局/裁剪口径未定案 + 非阻塞）；已修改 `design/CR20261230002_InternalScrollbar_Thickness_Design.md` v1.1：①§5.1 定稿 ListView 双 pass 互斥布局——`sb=getScrollbarThickness()`、`vVis/hVis` 双 pass、`vAreaH=max(0,dataHFull-(hVis?sb:0))`、`hAreaW=max(0,viewW-(vVis?sb:0))`、`rangeV/rangeH` 与 `pageSize`、竖条 `{viewW-sb,0,sb,max(0,viewH-(hVis?sb:0))}`、横条 `{0,viewH-sb,max(0,viewW-(vVis?sb:0)),sb}`、表头/数据裁剪扣除右/底滚动条带并裁剪全部表头数据内容、`cellFullyVisible`/`hitTestColumnDivider`/`visibleStartRow/EndRow`/`syncChildControls`/滚轮 vMax/hMax 统一、明确单条默认 rect 兼容与双条同显互斥行为修正纳入基线；§5.3 删除未决分支同步引用；②§5.2 定稿显式/主题双槽与 `ThemeRuntime::isApplyingThemeRule()` 来源路由（显式槽 > 主题槽，布局/API/GetPtr 显式写入、主题规则经标记写主题槽、replayExplicit 恢复显式，取代二选一），新增测试断言；③D6 主题 class 常量化（`ScrollBarThemeClasses::*`）；④ComboBox popup 主题缓存戳补 runtime 指针+/+generation+activeMedia+variant（覆盖 RefreshResponsiveTheme 等不递增 generation 场景）；⑤修正 §4.3 引用 §5.2、TreeView 公开 `getScrollBar/getHScrollBar`、§4.4 状态行嵌套粗体、§6 影响表。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.1 已吸收第 1 轮独立文档检视整改；含方案 A/B/C 对比与 D1-D6；待第 2 轮独立文档检视与用户/设计器评审决策；未实施）。

#### 2026-12-31 第 2 轮独立文档检视整改（设计 v1.2；待第 3 轮独立文档检视与设计器/用户评审决策方案 A/B/C；未实施）

- 第 2 轮全新独立只读文档检视结论：无阻塞（非阻塞建议已整改）；已修改设计 v1.2：①§5.1 明确存储值 `getScrollBarThickness()` 与生效值 `getEffectiveScrollbarThickness()`（窄控件 clamp，`sb` 统一用于布局/rect/裁剪/命中/bar thickness），补极端大厚度测试（存储 200/生效 80/无负尺寸）；②§5.2/§7.1 定稿同一主题槽内控件规则与 `scroll-bar` 规则冲突顺序（父先子后→`scroll-bar` 后写覆盖宿主控件规则，测试 10/8→8，仅控件 10→10；显式槽仍优先）；③D4 说明纳入 TextArea/CodeEditor 时同步接入显式/主题双槽与优先级测试；④§5.1 ListView `ensureRowVisible()` 纳入 `vAreaH` 统一；⑤§7.1 重复编号修正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.2 已吸收第 2 轮独立文档检视整改（无阻塞）；含方案 A/B/C 对比与 D1-D6；待第 3 轮独立文档检视与用户/设计器评审决策；未实施）。

#### 2026-12-31 第 3 轮独立文档检视整改（设计 v1.3；待第 4 轮独立文档检视与设计器/用户评审决策方案 A/B/C；未实施）

- 第 3 轮全新独立只读文档检视结论：有阻塞问题（阻塞属全局过期“待第 2 轮…”占位行；本 CR 无阻塞，全量滚动条审计/方案 A/B/C 对比/JSON 支持边界/D1-D6 复核完整，另非阻塞建议）；已修改设计 v1.3：删除过期占位行；§5.2 第 1 条明确 `getScrollBarThickness()` 返回存储请求值（有效槽值，不按尺寸 clamp）、布局统一使用 `getEffectiveScrollbarThickness()`；公共/既有 `setScrollBarThickness(float)` 保留单参数签名并委托私有 `applyScrollbarThickness(float v, bool fromTheme)`；D4 明确 TextArea/CodeEditor 既有公开 `void setScrollBarThickness(float)` 签名不变（委托私有双参重载）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.3 已吸收第 3 轮独立文档检视整改（本 CR 无阻塞）；含方案 A/B/C 对比与 D1-D6；待第 4 轮独立文档检视与用户/设计器评审决策；未实施）。

#### 2026-12-31 第 4 轮独立文档检视整改（设计 v1.4；待第 5 轮独立文档检视与设计器/用户评审决策方案 A/B/C；未实施）

- 第 4 轮全新独立只读文档检视结论：有阻塞问题（2 项全局/其他文档阻塞，本 CR 无阻塞，另非阻塞：§5.2 私有入口命名与公开签名不一致）；已修改设计 v1.4：§5.2 嵌入回调/宿主路由统一使用私有 `applyScrollbarThickness(v, fromTheme)`（公开/既有 `setScrollBarThickness(float)` 仅委托单参数封装），初始化写 `applyScrollbarThickness(default, false)`；全量审计/方案 A/B/C 对比/JSON 支持边界/D1-D6 完整保留。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.4 已吸收第 4 轮独立文档检视整改（本 CR 无阻塞）；含方案 A/B/C 对比与 D1-D6；待第 5 轮独立文档检视与用户/设计器评审决策；未实施）。

#### 2026-12-31 第 5 轮独立文档检视通过（设计 v1.5；待设计器与用户评审；未实施）

- 第 5 轮全新独立只读文档检视结论：**通过（无阻塞）**；第 4 轮两项阻塞（CR31001 §11 缺第 3 轮记录、CR30004 打开态切主题 ContextMenu popup 边框/背景重开）均闭环，其余文档/镜像/格式一致；非阻塞文字澄清已顺手同步（CR30002 回调补 `fromTheme`、CR31001 缓存/辅助声明 protected/统一 flush 后 sync）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.5 已通过第 5 轮独立文档检视（无阻塞），待设计器与用户评审；未实施）。

#### 2026-12-31 引擎设计 v2.0 按用户评审意见修订（方案 B 复用设计 14 通用内嵌控件能力提供声明式 JSON；待全新独立文档检视与设计器/用户评审；未实施）

- 用户评审意见（2026-12-31）：方案 B 不能通过设计 14 通用内嵌控件/组件部件能力扩展设计来提供声明式 JSON 的设置能力吗？
- 已只读核对设计器 `design/14_通用内嵌控件能力扩展设计.md`（v1.34）与引擎 M2 现状（`include/EmbeddedConfig.h`、`src/EmbeddedConfig.cpp`、`include/UIContext.h`、`src/LayoutParser.cpp` 内 `static registerEmbeddedParts` 与 `applyEmbeddedConfigs`、schema `x-embedded-control`、`docs/schema/part-types.json`、`PartTypeRegistry`、`test_cr_embedded_v2.cpp::checkRegistrySchema`）。结论：**可以**。设计 14 的 `x-embedded-control` schema 注解 + C++ descriptor registry + 通用 applier/回放 + 设计器部件行可复用，在宿主控件 JSON 节点下声明命名部件对象（`scroll-bar`/`h-scroll-bar`/`list-scroll-bar`，含 `thickness`/`scrollbar-thickness`（仅主句柄）与 `track`/`thumb`/`thumb-hover`/`thumb-pressed` 颜色）即可提供布局 JSON 声明式配置；需新增 `part-scroll-bar` part schema/`part-types.json` 类型与 `PartTypeRegistry` `ScrollBar` 映射、schema 宿主 `x-embedded-control` 注解、`EmbeddedConfig` descriptor/`hostName`、`LayoutParser` 注册/回放、validator 正负例与设计器部件行协同（设计器仓只读，CR 协同）。
- 已修订 `design/CR20261230002_InternalScrollbar_Thickness_Design.md` v2.0：撤销 v1.5“方案 B 无法用布局 JSON 逐控件声明式设置”的结论；重写 §4.2 方案 B（GetPtr 暴露 + 设计 14 通用内嵌部件声明式配置，说明它不是宿主顶层 `scrollbar-thickness` 属性、无宿主 C ABI/Binding `SetFloat(host,"scrollbar-thickness")`）；新增 §2.4 设计 14 机制现状与缺口、§4.4 能力面对照表/JSON 支持边界修订、§4.5 对比矩阵更新、§4.6 D7（设计 14 fixture 协同，B 必选/C 建议）、§5.4 实施要点（`part-scroll-bar`/schema 注解/part-types/descriptor/parser 回放/主题显式保留/ComboBox 弹窗/validator 正负例/设计器部件行）、§6 影响表、§7.1 第 7 项测试、§8-§10 同步；方案 C 仍推荐，并建议 D7 纳入同套 fixture（顶层宿主属性 > 内嵌部件厚度 > 主题槽；`h-scroll-bar` 白名单不含厚度）；D1–D7 待用户/设计器评审。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.0 已按用户评审意见修订，待全新独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 6 轮独立文档检视整改（设计 v2.1；待第 7 轮独立文档检视与设计器/用户评审；未实施）

- 第 6 轮全新独立只读文档检视（针对 v2.0）结论：有阻塞问题（1 项阻塞）；已修订 `design/CR20261230002_InternalScrollbar_Thickness_Design.md` v2.1：①阻塞修正——`part-scroll-bar` 的 `part-types.json` 配置由 `root:false, child:false` 改为 `root:false, child:true`（`PartTypeRegistry::parseRegistry` 硬校验非 root 必须 child，否则整表解析失败；`child:true` 使该 schema 在注册表层面对组件模板直接子 part 可见（`part-scroll-bar` 与控件 token 不同实际不命中；如需禁止另立规则））；②事实修正——`makeNestedPartConfig` 改 `makeComponentPartConfig` 并补 `EmbeddedDescriptorView`；`LayoutParser::registerEmbeddedParts` 统一为 `LayoutParser.cpp` 内 `static registerEmbeddedParts`（文件内静态自由函数）；`checkRegistrySchema` 明确现为单向（`schema/persist/lazy/include/exclude/hostForwarded/propertyMap`），本 CR 补反向/required 检查；③行号修正——`ThemeStyle.cpp:342-375`、`1134-1143`；④明确新增 part 专用 `$defs/part-scroll-bar` 理由（不复用独立 `$defs/scroll-bar`）与 `part-types.schema.json` 补 `controlType` 属性/约束；⑤§10 风险补充 `child:true` 硬校验与一致性说明。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.1 已吸收第 6 轮独立文档检视整改，待第 7 轮全新独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 7 轮独立文档检视通过（设计 v2.1）与非阻塞订正（v2.2；待第 8 轮复核与设计器/用户评审；未实施）

- 第 7 轮全新独立只读文档检视（针对 v2.1）结论：**通过（无阻塞）**；非阻塞事实性建议：`ThemeStyle.cpp` 行号应为 `parseRules:342-375`/`refreshResponsive:1134-1143`、`child:true` 对组件模板直接子 part/设计器 part 目录的注册表可见副作用需如实说明、`part-scroll-bar` 命名理据与 `minimum:1` 引用/`§CR` 措辞、`parseScrollBar` 行号 `3321-3379`；已在 v2.2 订正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.2 已吸收第 7 轮独立文档检视非阻塞订正，待第 8 轮独立文档检视复核与设计器/用户评审；未实施）。

#### 2026-12-31 第 8 轮独立文档检视通过（设计 v2.2）与非阻塞订正（v2.3；待第 9 轮复核与设计器/用户评审；未实施）

- 第 8 轮全新独立只读文档检视（针对 v2.2）结论：**通过（无阻塞）**；仅 3 处非阻塞记录/措辞一致性建议：§12 第 7 轮记录中 `part-scroll-bar` 使用无关决策点编号/省略编号的措辞且与 `minimum:1` 引用不符、CR30001 第 6 轮“若干项”措辞同步 requirements/history、`parseOptionalColor` 拟新增措辞；本 CR 第 7 轮记录已在 v2.3 订正为“`part-scroll-bar` 命名理据与 `minimum:1` 引用/`CR20261230003` 多余 `§` 措辞”。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.3 已吸收第 8 轮独立文档检视非阻塞订正，待第 9 轮独立文档检视复核与设计器/用户评审；未实施）。

#### 2026-12-31 第 9 轮独立文档检视通过（设计 v2.3）与版本记录措辞订正（v2.4；待第 10 轮复核与设计器/用户评审；未实施）

- 第 9 轮全新独立只读文档检视（针对 v2.3）结论：**通过（无阻塞）**；本 CR 无内容问题，配合 CR30001 §9 两处版本记录一致性措辞订正及 requirements/history 第 8 轮记录重复措辞润色；已同步设计 v2.4。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.4 已同步版本记录措辞，待第 10 轮独立文档检视复核与设计器/用户评审；未实施）。

#### 2026-12-31 第 10 轮独立文档检视通过（设计 v2.4；待设计器与用户评审；未实施）

- 第 10 轮全新独立只读文档检视（针对 v2.4）结论：**通过（无问题）**；无阻塞、无遗留问题或明显错别字；可提交设计器与用户评审。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.4 已通过第 10 轮独立文档检视（无问题），待设计器与用户评审；未实施）。

#### 2026-12-31 设计器评审与补充决策修订（设计 v2.5；待设计器快速确认复核与用户评审；未实施）

- 设计器评审意见与第八/九节补充决策（`Temp/CR20261230001-004_31001_设计评审意见.md`）：最终只采用方案 B + D7（设计 14 内嵌部件必选）；D4 纳入 TextArea/CodeEditor；彻底移除宿主 `scrollbar-thickness`（含 T/E 既有公开方法/属性/解析/schema/part-types/主题采集与独立 ScrollBar 分支），`PropertyNames` 移除 `kScrollbarThickness`/`kJsonScrollBarThickness` 2 键（基础 801；与 CR30001 +4 合并后批次最终 **805**）；`part-scroll-bar` 仅单一规范键 `thickness`+4 色（`root:false, child:true`）；新增全量内嵌控件审计 §2.5（Button/CheckBox V1 保持、ColorPicker 本批仅主题后续独立 CR、其余边界列明）；D1–D7 最终落定（D1 B+D7、D2 14、D3 独立 ScrollBar 仅 thickness、D4 纳入、D5 embedded/GetPtr 显式 > 主题、D6 五 class、D7 必选+设计器部件行/过滤）；旧布局 strict 拒绝并提示迁移、无运行期迁移（设计器一次性脚本 `Temp/migrate_scrollbar_thickness.py`）。
- 已重写修订 `design/CR20261230002_InternalScrollbar_Thickness_Design.md` v2.5（取代 A/C 与宿主属性兼容保留方向）：五宿主 9 个新 descriptor（总 14）、`part-scroll-bar` 单一 `thickness`、T/E GetPtr/受管/embedded 部件与 CR31001 合并 `updateV/H`/`setFloatProperty` 流程、主题 class 五宿主、strict 正负例与迁移提示、共享 ThemeRuntime 统一、测试/文档/截图/发布计划与验收口径同步；待设计器快速确认复核与用户评审；未实施。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.5 已按设计器评审与补充决策修订，待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器评审后第 1 轮独立文档检视（设计 v2.5；待第 2 轮独立文档检视复核与设计器快速确认；未实施）

- 第 1 轮全新独立只读文档检视（针对设计器评审修订版）结论：**通过（无阻塞）**；无阻塞级事实错误或内部矛盾；5 项非阻塞事实/笔误已在本轮同版本修正（CR30002/CR31001 主题 class 选择器 `scrollbar.codeeditor-scrollbar`→`scroll-bar.codeeditor-scrollbar`；CR30002 `现实无`→`现状无`；CR31001 `角落属性`→`圆角属性`；CR30003 设计器主题行号 `color-picker:144-146`/`dialog:205-207` 与 §6.2.5 对象形式像素说明）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.5 已按设计器评审修订并完成第 1 轮独立文档检视非阻塞修正，待第 2 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 2 轮独立文档检视（设计 v2.5；待第 3 轮独立文档检视复核与设计器快速确认；未实施）

- 第 2 轮全新独立只读文档检视（针对设计器评审修订版修正）结论：**通过（无阻塞）**；设计器评审要求与第 1 轮修正均已核对通过；CR30002 另指出 2 处编辑/版本引用残留（§3.1 `SetFloat("thickness"/"thickness")` 重复键、§2.2 `见 v2.4 审计`），已在同版本修正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.5 已通过第 2 轮独立文档检视复核（无阻塞）并完成两处笔误修正，待第 3 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 3 轮独立文档检视通过（设计 v2.5；待设计器快速确认复核与用户评审；未实施）

- 第 3 轮全新独立只读文档检视（针对设计器评审修订版及其修正）结论：**通过（无问题）**；设计器评审意见及第八/九节最终方向全部落实，无阻塞级事实错误、内部矛盾或版本/状态/记录不一致；可提交设计器快速确认与用户评审。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v2.5 已按设计器评审修订并通过设计器评审后第 3 轮独立文档检视（无问题），待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器快速确认复核通过（设计 v2.5；待用户评审；未实施）

- 设计器快速确认复核（`Temp/CR20261230001-004_31001_设计评审意见.md` §十）：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见（CR30001 #RGB/Builder/四主题/805；CR30002 B+D7+D4/移除宿主旧键与 2 常量/part-scroll-bar 单键/全量审计/迁移/snapshot；CR30003 popup-bg 对象显式/保留 Slider track/后续 CR；CR30004 共享 ThemeRuntime；CR31001 §4.6 合并契约/批次 805）；可提交用户评审后启动实施。
- 状态：设计器项 open（快速确认已通过，待引擎交付后按既定计划联调/移除兜底/更新主题与 D7 部件行/迁移脚本）；引擎项 open（设计 v2.5 设计器快速确认复核通过（无阻塞），待用户评审；未实施）。

#### 2027-01-01 设计器复检/集成闭环（B1 修复复检通过；最终方案 B + D7 + D4）

- 引擎交付复检通过：B1（ListView `MouseWheel` 范围）已改用 `m_scrollBarV/H->getMaxValue()`，`test_cr_embedded_scrollbar` 77/77 通过（含默认 14 / 内嵌 8px、仅竖/仅横/双显滚轮边界）；`ThemeStyle::applySubtree` 异常安全、`ComboBox::rebuildPopupContent` 仅打开态保留偏移、Menu 测试 38/38；release/submodule 306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`；详见 `Temp/CR20261230001-004_31001_引擎代码检视意见.md` §六。
- 设计器集成：`layouts/designer_theme*.json` 的 `scroll-bar` 增加 `thickness: 8`；`DesignerPalette::ConfigureDesignerScrollBars` 对动态 TextArea/TreeView/ListView/ComboBox/CodeEditor 经 GetPtr（`scroll-bar`/`h-scroll-bar`/`list-scroll-bar`）统一主条 `thickness=8` 并应用当前主题；移除 TreeView 遮罩/叠加（`TreeScrollOverlay`/`hideInternalTreeScrollBar`）与 ComboBox 下拉滚动条显式着色/槽跟踪；CanvasPane/CodeEditor 8 处旧 `kScrollbarThickness` 调用迁移至 `kThickness`/GetPtr（PropertyNames 已删旧键），selftest 旧 `scrollbar-thickness` 样本移除。
- D7 通用内嵌部件行：`CanvasPane` 按 `x-embedded-control` 递归行支持 `$ref:#/$defs/color` 颜色字段（ColorPicker 行，含 `part-scroll-bar` 的 `thickness` + `track`/`thumb`/`thumb-hover`/`thumb-pressed`）；共享分组“内嵌滚动条”加入默认折叠组且同组多部件只生成一次分组标题（防树模式重复节点 id 重建死循环），字段标签以 `handle.path` 区分；字段编辑写 `extended[persist]` 单对象，`applyModelToEngine` 通用回放（跳过 caption-label/title-label/close-button/confirm-button/cancel-button 专用路径），导出原样输出单对象；`LoadPartTypes` 过滤 `part-scroll-bar` 不出现在组件部件类型/字段目录。
- 迁移与验证：工作区非 Temp 目录旧 `scrollbar-thickness` 0 命中；`Temp/migrate_scrollbar_thickness.py` 一次性脚本保留供旧工程迁移（不进入发布包），strict 校验拒绝旧键并提示；`auto=2` **1736/0**（新增 NUD 7 色 1 项 + D7 内嵌滚动条组默认折叠/字段行生成/颜色读回/厚度写回/模型回放/单对象导出/保存重载/重置默认值清除 15 项）；Debug/Release 构建零警告，`auto=1/3` 通过。
- 状态：设计器项 closed；引擎项以引擎仓库 `requirements/UICornerstone_配合修改清单_2026-12.md` 为准（已 closed），本清单不代改引擎项。

### CR状态

#### 设计器：closed（2027-01-01 B1 复检通过；最终方案 B+D7+D4 集成、临时兜底移除、D7 行/导出/重载与迁移提示验证通过）
#### 2027-01-01 引擎实施/测试/文档/schema/发布/子模块同步（用户已批准实施；已完成实施/验证/发布与三轮独立代码检视闭环）

- 按设计 v2.5（仅 B+D7+D4）实施 CR30002：ScrollBar 受管模式/厚度回调/移除 `scrollbar-thickness`/仅 `thickness`；五宿主显式/主题双槽/默认厚度 16/14/16/16/16/有效厚度 clamp/GetPtr/主题 class 常量/embedded 回放/ComboBox 弱引用归属/popup 主题缓存；ListView 双 pass 布局与裁剪/命中/rect 统一；T/E D4 统一 updateV/H/GetPtr/移除公开厚度方法与旧属性；PropertyNames 删除 kScrollbarThickness/kJsonScrollBarThickness（批次 805）；EmbeddedConfig 9 新 descriptors（总 14）、part-scroll-bar、part-types.json/part-types.schema.json、PartTypeRegistry ScrollBar、schema 五宿主嵌入字段与 T/E 删除旧字段、LayoutValidator strict 迁移提示与 #RGB 颜色、tools fixtures 5 项（ctest 84/84）；新增 `test_cr_embedded_scrollbar` 54/54、`test_cr_embedded_v2` 双向/required 53/53、corner 合并 54/54；旧测试/布局迁移；手册/README/API 映射/CABI/CodeEditor/LeafPart 设计文档同步、布局/截图入库；release 三后端 Release DLL + 子模块同步、headers 805 PASS、DLL md5 一致。
- 状态：设计器项 open（原状态未改）；引擎项 closed（设计器检视 B1 已修复并补回归测试，非阻塞建议已处置；第 4 轮通过（无阻塞）、第 5 轮独立代码检视通过（无问题）；实施/验证/文档/schema/发布/子模块同步与独立代码检视闭环完成，待设计器 B1 复检与后续集成；设计器项保持 open 未改）。

#### 引擎：closed（2027-01-01 实施/验证/发布/子模块同步完成；第 1~5 轮独立代码检视通过，设计器检视 B1 已修复并补测（embedded 77/77、menu 38/38）、非阻塞建议已处置；最终 Release DLL md5 `cef1629f1103ba507aa7b43dd38c1463`；待设计器 B1 复检与后续集成；设计器项保持 open）

- 2027-01-01 独立代码检视第 1 轮（全新只读会话）：**通过（无阻塞）**；F1 严格颜色统一；F2 ListView 数据视口裁剪/滚动条带派发守卫；F3 ComboBox 隐藏条保留有效厚度 + 重建保留滚动偏移；F5 `test_cr_embedded_scrollbar` 54/54（默认厚度/五宿主+独立条旧键/行子控件裁剪/隐藏条厚度）与 validator 负例补强；F7 残余登记后续。修复后复测：`test_cr_embedded_scrollbar` 54/54、`test_cr_embedded_v2` 53/53、tools ctest Debug/Release 84/84、SDL3 Debug 全量回归 105 OK / 0 FAILED；`make_release` 重建三后端并同步 `release/`/子模块，headers PASS 805，DLL md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。引擎项保持 open 待第 2 轮全新独立只读会话复核；设计器项保持 open 未改。

- 2027-01-01 独立代码检视第 2 轮（全新只读会话）：**通过（无阻塞）**；确认 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）符合事实；非阻塞建议 4 项已处置（requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>` 并重建 Release 验证、`make_release` 既有批处理回显噪声记录）；引擎项保持 open 待第 3 轮全新独立只读会话最终复核。
- 2027-01-01 独立代码检视第 3 轮（全新只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 `make_release` clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、tools schema 一致、回归日志 105 OK / 0 FAILED、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留；引擎项置 closed，设计器项保持 open 未改。

- 2027-01-01 设计器代码检视（`CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 1 阻塞（CR20261230002 B1）+ 非阻塞建议；引擎已修复 B1（ListView 滚轮 `vMax/hMax` 改用滚动条 max 与 `rangeV/rangeH` 一致）并补 6 组滚轮边界回归（`test_cr_embedded_scrollbar` 77/77）；ComboBox 重建偏移仅打开态保留（关闭重开重置 0）；ThemeStyle `applySubtree` 异常安全恢复；ListView 行子控件越出数据视口/滚动条带整体隐藏（跨表头边界由数据区裁剪显示）已文档化；Menu 补隐藏 contextMenu/menuPool 游离 MenuItem/applyControl 结构用例（38/38）；ColorPicker/Menu 自动像素探针以实际引擎截图手工验证替代并登记后续；README/文档计数同步；全量回归 105 OK / 0 FAILED、tools ctest 84/84；`make_release` 重建并同步 `release/`/子模块，最终 DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、headers 805 PASS、release/子模块 306 文件零差异；引擎项 open 待第 4 轮全新独立只读会话复核与设计器复检（设计器项保持 open 未改）。

- 2027-01-01 独立代码检视第 4 轮（全新只读会话）：**通过（无阻塞）**；确认 B1 修复（ListView 滚轮取滚动条 max 与 rangeV/rangeH 一致）与 6 组滚轮边界回归有效（旧实现会失败）、非阻塞项处置落实、测试计数 77/77 与 38/38、发布同步/headers/docs 一致；2 项文档措辞/编号建议已修正（ListView 行子控件越出数据视口/滚动条带整体隐藏精确表述；CR30002 `#4 ComboBox` 编号），同步 release/docs 与设计器 submodule docs；引擎项保持 open 待第 5 轮全新独立只读会话复核与设计器复检。

- 2027-01-01 独立代码检视第 5 轮（全新只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、docs/release docs 199 文件与 release/设计器 submodule 306 文件零差异、docs/schema 与 release/tools/schema 一致、headers 805 PASS、最终哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 全角括号已补齐；引擎项置 closed（待设计器 B1 复检与后续集成），设计器项保持 open 未改。

## CR20261230003 ColorPicker 弹窗子树惰性构建未应用主题且内部标签固定默认灰

### 现状

- 设计器亮色主题验收：ColorPicker 展开后两个按钮与 Hex EditBox 仍为暗色默认样式，`#`/`R`/`G`/`B`/`A` 标签为默认灰（#DBDBDB），在浅色弹窗底上对比度不足。
- 引擎只读核对 `src/ColorPicker.cpp`：
  - 关闭态仅建 swatch+Label；`ensurePopupBuilt()` 在首次 `openPopup()` 时才创建 `Dialog`、按钮、Hex `EditBox`、预览块、`#/R/G/B/A` Label、Slider；该 Dialog 不进入 `popupPool/layoutPopupPool/layoutRootPool/menuPool`，创建/打开时不会触发主题应用；主题遍历仅在显式 `ApplyTheme`/刷新时遍历 bench 子树，首次打开时弹窗刚挂 bench 不会被即时主题化；
  - `createHexInput()` 的 `#` Label 与 `createSliders()` 的 `R/G/B/A` Label 用 `ConstDef::DEFAULT_TEXT_NORMAL_COLOR` 硬编码；Slider track 在 `makeSlider()` 硬编码深色 `SColor(45,45,48)`；`Dialog` 按钮/EditBox 依赖主题 `button/edit-box` 规则但同样因懒构建未应用；
  - `ColorPicker::recreatePopupContent()` 重建控件后也不重新套用主题；`popup-bg` 只设置 Dialog 背景。
- 设计器侧已验证临时兜底：检测到已跟踪 ColorPicker `popup-visible=true` 时调用 `RefreshResponsiveTheme` 可把 Dialog/按钮/EditBox/标签/Slider 主题化；但每次依赖设计器轮询且仅覆盖设计器跟踪的实例，项目预览/其它宿主仍受影响。

### CR类型：bug

### 修订记录

#### 2026-12-30 设计器提出（亮色主题视觉验收 + 只读源码核对）

- 建议/接口（不改 ABI/JSON 形态）：
  1. `ensurePopupBuilt()`/`recreatePopupContent()` 完成后、`openPopup()` 前/时对弹窗子树套用当前实例主题（等价于对该 Dialog 执行 `applyControl`/子树主题应用），包括按钮/EditBox/Label/Slider，且主题切换后已缓存弹窗在下次打开或应用时更新；
  2. 内部 Label/Slider 使用主题可覆盖颜色（或创建后允许主题 `label`/`slider` 规则覆盖，不得硬编码默认灰阻断）；弹窗背景/边框/按钮正常响应 `dialog`/`button`/`edit-box`/`label`/`slider` 主题规则；圆形/矩形 Slider 保持视觉；
  3. 补引擎测试/像素探针：暗/亮主题下首次打开与主题切换后再次打开 ColorPicker，按钮/Hex 输入框/`#`/`R/G/B/A` 文字/Slider 均按主题绘制，旧弹窗缓存不保留旧主题；既有 ColorPicker 焦点/确定取消/表达式测试不回归。
- 验收：任意宿主应用主题后 ColorPicker 展开即可见亮/暗主题一致样式，无需宿主额外调用刷新；设计器同步后可移除弹窗轮询兜底。
- 设计器侧：已上线 `DialogFocus::refreshOpenColorPickerPopups` 临时兜底并验证亮色弹窗像素转浅色；待引擎交付后移除。不修改引擎仓库、未提交/推送。
- 状态：设计器项 open（兜底已上线，待引擎修复后移除并回归）；引擎项 open（待确认/实施/交付）。

#### 2026-12-31 引擎分析与设计 v1.0（待独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261230003_ColorPicker_PopupTheme_Design.md` v1.0（只读核对 `src/ColorPicker.cpp:100-158,305-323,373-502`、`src/Dialog.cpp:584-600`、`src/ThemeStyle.cpp:544-607,806-816`、`layouts/designer_theme_light.json`）。
- 根因：ColorPicker 弹窗首次 `openPopup()` 才创建 `Dialog(nullptr)` 并写死 `setContext(GET_CONTEXT)`，不在 bench/popup/layout/menu 池，首次构建/打开前无主题遍历；`recreatePopupContent()` 重建控件/按钮后也不重套主题；关闭期间主题切换后缓存弹窗打开不重刷；`#`/`R/G/B/A` Label 硬编码 `DEFAULT_TEXT_NORMAL_COLOR`，Slider track 硬编码深色 `(45,45,48)`；`ThemeRuntime::applyControl` 只单控件、`applyAll` 会清全局 `m_css*` 集合。
- 设计结论：新增内部 `ThemeRuntime::applySubtree(Control* root)`（隔离/保存恢复 CSS 集合，clearThemeShadowStates + base/variant applySet + inheritPass + replayExplicit）；ColorPicker 记录 `m_popupThemeGeneration/m_popupThemeApplied/m_popupBGColorSet`，在 `recreatePopupContent()` 末尾强制 `applyPopupTheme(true)`、`openPopup()` 打开前按代际 `applyPopupTheme(false)`（打开中主题切换由 bench 遍历覆盖）；删除内部 `#`/`R/G/B/A` Label 默认灰硬编码（保留 Label 默认态/主题/inheritPass），移除 Slider track 深色硬编码（保留 R/G/B/A fill/thumb-border 兜底，`slider` 规则覆盖），`previewSwatch`/`PresetCell` 标记 `themeEligible=false` 保护颜色语义；`popup-bg`（显式/主题 `color-picker` 属性置 flag）优先于 `dialog` 背景，未设时用 `dialog` 主题背景/默认；不改 ABI/Binding/PropertyNames/schema。
- 测试/文档计划：新增 `test_cr_colorpicker_popup_theme` 结构/像素探针（首次打开亮/暗、缓存关闭切主题再打开、打开中切主题、`recreatePopupContent` 重建、`popup-bg` 优先级、色块保持、三后端六组合、Binding 探针）；既有 ColorPicker 焦点/确定取消/表达式/回读测试回归；更新 colorpicker 手册与亮/暗弹窗对比截图/布局、设计文档/API 映射/README；发布同步后设计器移除 `DialogFocus::refreshOpenColorPickerPopups` 轮询兜底闭环。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.0 已输出，待独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 1 轮独立文档检视整改（设计 v1.1；待第 2 轮独立文档检视与设计器/用户评审；未实施）

- 第 1 轮全新独立只读文档检视结论：有阻塞问题（布局显式 `popup-bg` 未采集且被主题覆盖）+ 非阻塞；已修改 `design/CR20261230003_ColorPicker_PopupTheme_Design.md` v1.1：①§4.4 增加显式覆盖补齐——`ThemeRuntime::captureExplicitFromJson` 直接颜色列表加入 `PropertyNames::kPopupBG`，`LayoutParser::parseColorPicker` 的 `popup-bg` 改走 `setColorProperty(kPopupBG,...)`，确保布局/API 显式 `popup-bg` 在主题 `color-picker { popup-bg }`/`dialog` 背景之上经 `replayExplicit` 保留；§6.1.4 补布局显式+主题 popup-bg+主题 dialog 竞争用例及另两组对照；§5 增加 `LayoutParser.cpp`/`ThemeStyle.cpp` 行；②主题缓存戳扩展为 runtime 指针+generation+activeMedia+variant（覆盖 `RefreshResponsiveTheme` 媒体条件变化与上下文切换）；③`m_closedSwatch` 一并 `setThemeEligible(false)`；④补全 designer_theme_light 规则行号（label/button/edit-box/slider/dialog/color-picker）、测试访问定稿 `ColorPickerTestAccess` 测试友元（沿用 `EditBoxTestAccess` 模式，不新增公共 API/导出符号）；⑤修订记录同步。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.1 已吸收第 1 轮独立文档检视整改，待第 2 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 2 轮独立文档检视整改（设计 v1.2；待第 3 轮独立文档检视与设计器/用户评审；未实施）

- 第 2 轮全新独立只读文档检视结论：有阻塞问题（弹窗打开期间切换主题时 `dialog` 背景覆盖 `popup-bg` + 非阻塞）；已修改设计 v1.2：§4.4 定稿将 `m_popupBGColor` 登记为内部 Dialog 的 ThemeRuntime 内部显式背景覆盖（新增内部 `setInternalExplicitColor/eraseExplicit`），`setPopupBGColor`/`ensurePopupBuilt`/`applyPopupTheme` 同步登记，Dialog `replayExplicit` 在 `dialog` 规则后回写，ColorPicker 析构清理；§4.5/§6.1.4/§6.2.3 增加打开态切主题三子例测试（布局显式/主题 popup-bg/无 popup-bg 仅 dialog）与像素断言；§2 行号修正 `105-138`/`140-156`；§4.2/§5 同步。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.2 已吸收第 2 轮独立文档检视整改，待第 3 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 3 轮独立文档检视整改（设计 v1.3；待第 4 轮独立文档检视与设计器/用户评审；未实施）

- 第 3 轮全新独立只读文档检视结论：有阻塞问题（全局过期占位行；本 CR 第 2 轮阻塞经源码可行性核对通过，另非阻塞建议）；已修改设计 v1.3：删除过期占位行；§2 行号修正 Dialog `recreateButtons` `579-595`、`createHexInput` `373-426`、`createSliders` `428-504`；§4.4 析构清理条件明确为 `m_dialog && m_dialog->getContext() && m_dialog->getContext()->themeRuntime` 判断后再 `eraseExplicit(m_dialog.get())`。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.3 已吸收第 3 轮独立文档检视整改，待第 4 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 4 轮独立文档检视整改（设计 v1.4；待第 5 轮独立文档检视与设计器/用户评审；未实施）

- 第 4 轮全新独立只读文档检视结论：有阻塞问题（2 项全局/其他文档阻塞，本 CR 无阻塞，另非阻塞：§11 第 3 轮记录缩进层级）；已修改设计 v1.4：§11 第 3 轮记录提升为顶层条目；第 2/3 轮阻塞与行号/析构清理复核通过。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.4 已吸收第 4 轮独立文档检视整改，待第 5 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 5 轮独立文档检视通过（设计 v1.5；待设计器与用户评审；未实施）

- 第 5 轮全新独立只读文档检视结论：**通过（无阻塞）**；第 4 轮两项阻塞（CR31001 §11 缺第 3 轮记录、CR30004 打开态切主题 ContextMenu popup 边框/背景重开）均闭环，其余文档/镜像/格式一致；非阻塞文字澄清已顺手同步（CR30002 回调补 `fromTheme`、CR31001 缓存/辅助声明 protected/统一 flush 后 sync）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.5 已通过第 5 轮独立文档检视（无阻塞），待设计器与用户评审；未实施）。

#### 2026-12-31 设计器评审修订（设计 v1.6；待设计器快速确认复核与用户评审；未实施）

- 设计器评审意见（`Temp/CR20261230001-004_31001_设计评审意见.md`）：需修订（1 阻塞：`popup-bg` 布局显式对象 `{r,g,b,a}` 未被 `captureExplicitFromJson` 采集；待确认项 Q1 建议保留 Slider 深色 track 兜底；Q2–Q4 接受）。
- 已修订 `design/CR20261230003_ColorPicker_PopupTheme_Design.md` v1.6：`captureExplicitFromJson` 与 CR30001 共用严格解析/显式采集辅助，支持 `popup-bg` 字符串（`#RGB`/`#RRGGBB`/`#RRGGBBAA`）与 `{r,g,b,a}` 对象；`LayoutParser::parseColorPicker` 走统一严格解析；§4.4/§6.1.4/§6.2 补对象形式显式 + 主题竞争/打开态切主题断言；Q1 改为保留 Slider 原始深色 track 兜底（主题可覆盖、无主题外观零变化）；Q2–Q4 记录接受；ColorPicker 内部控件本批不纳入内嵌部件（登记 CR30002 §2.5 审计与手册说明，后续独立 CR）；共享 ThemeRuntime 统一实现；批次 PropertyNames 805（本 CR 不改键）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审修订，待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器评审后第 1 轮独立文档检视（设计 v1.6；待第 2 轮独立文档检视复核与设计器快速确认；未实施）

- 第 1 轮全新独立只读文档检视（针对设计器评审修订版）结论：**通过（无阻塞）**；无阻塞级事实错误或内部矛盾；5 项非阻塞事实/笔误已在本轮同版本修正（CR30002/CR31001 主题 class 选择器 `scrollbar.codeeditor-scrollbar`→`scroll-bar.codeeditor-scrollbar`；CR30002 `现实无`→`现状无`；CR31001 `角落属性`→`圆角属性`；CR30003 设计器主题行号 `color-picker:144-146`/`dialog:205-207` 与 §6.2.5 对象形式像素说明）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审修订并完成第 1 轮独立文档检视非阻塞修正，待第 2 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 2 轮独立文档检视（设计 v1.6；待第 3 轮独立文档检视复核与设计器快速确认；未实施）

- 第 2 轮全新独立只读文档检视（针对设计器评审修订版修正）结论：**通过（无阻塞）**；设计器评审要求与第 1 轮修正均已核对通过；CR30002 另指出 2 处编辑/版本引用残留（§3.1 `SetFloat("thickness"/"thickness")` 重复键、§2.2 `见 v2.4 审计`），已在同版本修正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已通过第 2 轮独立文档检视复核（无阻塞）并完成两处笔误修正，待第 3 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 3 轮独立文档检视通过（设计 v1.6；待设计器快速确认复核与用户评审；未实施）

- 第 3 轮全新独立只读文档检视（针对设计器评审修订版及其修正）结论：**通过（无问题）**；设计器评审意见及第八/九节最终方向全部落实，无阻塞级事实错误、内部矛盾或版本/状态/记录不一致；可提交设计器快速确认与用户评审。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审修订并通过设计器评审后第 3 轮独立文档检视（无问题），待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器快速确认复核通过（设计 v1.6；待用户评审；未实施）

- 设计器快速确认复核（`Temp/CR20261230001-004_31001_设计评审意见.md` §十）：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见（CR30001 #RGB/Builder/四主题/805；CR30002 B+D7+D4/移除宿主旧键与 2 常量/part-scroll-bar 单键/全量审计/迁移/snapshot；CR30003 popup-bg 对象显式/保留 Slider track/后续 CR；CR30004 共享 ThemeRuntime；CR31001 §4.6 合并契约/批次 805）；可提交用户评审后启动实施。
- 状态：设计器项 open（快速确认已通过，待引擎交付后按既定计划联调/移除兜底/更新主题与 D7 部件行/迁移脚本）；引擎项 open（设计 v1.6 设计器快速确认复核通过（无阻塞），待用户评审；未实施）。

#### 2027-01-01 设计器复检/集成闭环

- 引擎交付只读复检通过：`applySubtree` 主题应用/缓存戳覆盖首次打开、主题切换、重建与缓存弹窗；内部 Label/Slider 主题可覆盖；release/submodule 一致；详见 `Temp/CR20261230001-004_31001_引擎代码检视意见.md` §六。
- 设计器：移除 `DialogFocus` 的弹窗主题代际/轮询 API（`colorPickerPopupThemeGeneration`/`invalidateColorPickerPopupThemes`/`refreshOpenColorPickerPopups`）与 CanvasPane `TickLayout` 调用；`auto=2` 主题视觉断言改为首次打开 ColorPicker 弹窗即由引擎完成主题化（弹窗暗色默认底像素 0，无设计器补刷调用）；`DialogFocus` 的 ColorPicker 句柄跟踪与关闭后隐藏 hex 焦点守卫保留。
- 验证：Debug/Release 构建零警告；`auto=2` **1736/0**；`auto=1/3` 通过。
- 状态：设计器项 closed；引擎项以引擎仓库 `requirements/UICornerstone_配合修改清单_2026-12.md` 为准（已 closed），本清单不代改引擎项。

### CR状态

#### 设计器：closed（2027-01-01 弹窗轮询兜底已移除，首次打开主题断言通过）
#### 2027-01-01 引擎实施/测试/文档/schema/发布/子模块同步（用户已批准实施；已完成实施/验证/发布与三轮独立代码检视闭环）

- 按设计 v1.6 实施 CR30003：ThemeRuntime 共享 `applySubtree`/`isApplyingThemeRule`/`setInternalExplicitColor`/`eraseExplicit`；captureExplicitFromJson 增 popup-bg 严格字符串/对象；LayoutParser popup-bg strict + setColorProperty；ColorPicker 缓存戳 runtime/generation/activeMedia/variant、`applyPopupTheme`（recreate/open）与内部 dialog 显式背景覆盖（析构清理）；移 Label 默认灰、保留 Slider 深色 track 兜底、色块 themeEligible=false；新增 `test_cr_colorpicker_popup_theme` 30/30、布局/截图 light/dark 与探针布局；手册/声明式附录同步；既有 ColorPicker 读回/rebuild/焦点回归通过。
- 状态：设计器项 open（原状态未改）；引擎项 closed（设计器检视 B1 已修复并补回归测试，非阻塞建议已处置；第 4 轮通过（无阻塞）、第 5 轮独立代码检视通过（无问题）；实施/验证/文档/schema/发布/子模块同步与独立代码检视闭环完成，待设计器 B1 复检与后续集成；设计器项保持 open 未改）。

#### 引擎：closed（2027-01-01 实施/验证/发布/子模块同步完成；第 1~5 轮独立代码检视通过，设计器检视 B1 已修复并补测（embedded 77/77、menu 38/38）、非阻塞建议已处置；最终 Release DLL md5 `cef1629f1103ba507aa7b43dd38c1463`；待设计器 B1 复检与后续集成；设计器项保持 open）

- 2027-01-01 独立代码检视第 1 轮（全新只读会话）：**通过（无阻塞）**；F1 严格颜色统一；F5 `test_cr_colorpicker_popup_theme` 30/30（新增打开态 dialog-only 切主题/主题-only popup-bg）；F6 内部设计文档同步。修复后复测：tools ctest Debug/Release 84/84、SDL3 Debug 全量回归 105 OK / 0 FAILED；`make_release` 重建三后端并同步 `release/`/子模块，headers PASS 805，DLL md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。引擎项保持 open 待第 2 轮全新独立只读会话复核；设计器项保持 open 未改。

- 2027-01-01 独立代码检视第 2 轮（全新只读会话）：**通过（无阻塞）**；确认 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）符合事实；非阻塞建议 4 项已处置（requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>` 并重建 Release 验证、`make_release` 既有批处理回显噪声记录）；引擎项保持 open 待第 3 轮全新独立只读会话最终复核。
- 2027-01-01 独立代码检视第 3 轮（全新只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 `make_release` clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、tools schema 一致、回归日志 105 OK / 0 FAILED、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留；引擎项置 closed，设计器项保持 open 未改。

- 2027-01-01 设计器代码检视（`CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 1 阻塞（CR20261230002 B1）+ 非阻塞建议；引擎已修复 B1（ListView 滚轮 `vMax/hMax` 改用滚动条 max 与 `rangeV/rangeH` 一致）并补 6 组滚轮边界回归（`test_cr_embedded_scrollbar` 77/77）；ComboBox 重建偏移仅打开态保留（关闭重开重置 0）；ThemeStyle `applySubtree` 异常安全恢复；ListView 行子控件越出数据视口/滚动条带整体隐藏（跨表头边界由数据区裁剪显示）已文档化；Menu 补隐藏 contextMenu/menuPool 游离 MenuItem/applyControl 结构用例（38/38）；ColorPicker/Menu 自动像素探针以实际引擎截图手工验证替代并登记后续；README/文档计数同步；全量回归 105 OK / 0 FAILED、tools ctest 84/84；`make_release` 重建并同步 `release/`/子模块，最终 DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、headers 805 PASS、release/子模块 306 文件零差异；引擎项 open 待第 4 轮全新独立只读会话复核与设计器复检（设计器项保持 open 未改）。

- 2027-01-01 独立代码检视第 4 轮（全新只读会话）：**通过（无阻塞）**；确认 B1 修复（ListView 滚轮取滚动条 max 与 rangeV/rangeH 一致）与 6 组滚轮边界回归有效（旧实现会失败）、非阻塞项处置落实、测试计数 77/77 与 38/38、发布同步/headers/docs 一致；2 项文档措辞/编号建议已修正（ListView 行子控件越出数据视口/滚动条带整体隐藏精确表述；CR30002 `#4 ComboBox` 编号），同步 release/docs 与设计器 submodule docs；引擎项保持 open 待第 5 轮全新独立只读会话复核与设计器复检。

- 2027-01-01 独立代码检视第 5 轮（全新只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、docs/release docs 199 文件与 release/设计器 submodule 306 文件零差异、docs/schema 与 release/tools/schema 一致、headers 805 PASS、最终哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 全角括号已补齐；引擎项置 closed（待设计器 B1 复检与后续集成），设计器项保持 open 未改。

## CR20261230004 MenuPanel 子菜单未继承主题/颜色，菜单主面板亮色时子菜单仍为暗色默认

### 现状

- 设计器亮色主题验收：主菜单/最近文件二级子菜单弹出时，主菜单面板为亮色而子菜单（`最近文件` 动态面板）仍为深色默认背景/文字，与亮色主题不一致；ContextMenu/MenuBar 嵌套子菜单在项目预览同样受影响。
- 引擎只读核对 `src/Menu.cpp`：
  - `MenuPanel::setColorProperty()` 只改当前面板成员，不向 `m_items` 中的 `subMenu` 传播；`MenuBar::applyStateToPanel()/setColorProperty()` 只传播到顶层 `m_entries[].panel`，不到子菜单；
  - `ThemeRuntime::applyAll(bench)` 沿 `ControlImpl::getChildren()` 遍历，但 `MenuPanel::m_items`（及子菜单 `MenuItem::m_subMenu`）不在 `m_children` 中；菜单关闭时子菜单更不在 bench 子树；引擎在菜单打开时也不重新应用主题；`MenuPanel` 自身 `/menu-panel` 主题规则仅在该面板位于遍历树时生效；
  - 设计器主菜单 `recentMenu` 子菜单经 C API 创建并 `MenuItemSetSubMenu` 后脱离 `menuPool`，既不挂 bench 也不入 `menuPool`，因此主题应用完全不可达；设计器已临时 `styleRecentMenuPanel` 显式设色兜底，但项目预览/LayoutParser 嵌套子菜单仍暗色。
- 另：子菜单 `MenuPanel` 默认背景 `MenuColors::PANEL_BG`（37,37,38）、文字 `204,204,204`、hover `9,71,113`，在亮色主题下与主菜单割裂；菜单项快捷键/箭头色亦为固定常量，未随主题。

### CR类型：bug

### 修订记录

#### 2026-12-30 设计器提出（亮色主题视觉验收 + 只读源码核对）

- 建议/接口（不改 ABI/JSON 形态）：
  1. `MenuPanel` 颜色属性（背景/边框/文字/hover/disabled/item 级）变更时递归传播到子菜单面板（含 `m_items[].m_subMenu`），`MenuBar` 状态/字体/缩放/主题传播覆盖嵌套子菜单；
  2. 主题应用（`applyThemeAllRoots`/`applyControl`）覆盖 MenuPanel 的 `m_items` 与子菜单/菜单项（或弹出打开时对链上子菜单套用当前主题），使 `menu-panel` / `menu-panel:hover` 等规则对子菜单及菜单项生效；菜单项快捷键/箭头色支持随主题/面板文字色派生或可配；
  3. 补引擎测试/像素探针：亮色主题下打开 MenuBar 顶层菜单并悬停展开子菜单、ContextMenu 子菜单、主题运行时切换后已缓存子菜单，背景/边框/文字/hover/快捷键均亮色可读；暗色不回归；菜单尺寸/命中/事件不回归。
- 验收：主菜单与其子菜单在亮/暗主题下同套样式，无暗色子菜单残留；设计器同步后可移除 `styleRecentMenuPanel` 显式兜底。
- 设计器侧：已临时对最近文件子菜单显式套用设计器调色板并随主题切换刷新（`styleRecentMenuPanel`），主应用验收可见修复；其余嵌套子菜单待引擎根修。不修改引擎仓库、未提交/推送。
- 状态：设计器项 open（主应用兜底已上线，待引擎修复后移除并回归）；引擎项 open（待确认/实施/交付）。

#### 2026-12-31 引擎分析与设计 v1.0（待独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261230004_MenuPanel_SubMenuTheme_Design.md` v1.0（只读核对 `src/Menu.cpp`、`include/Menu.h`、`src/ThemeStyle.cpp`、`src/UICornerstoneAPI.cpp:1828-1864,2311-2415`、`src/LayoutParser.cpp:2386-2388`）。
- 根因：`MenuPanel::m_items` 与 `MenuItem::m_subMenu` 不在 `ControlImpl::m_children`，`ThemeRuntime` 全部遍历只走 `getChildren()`（`MenuBar` 的 `m_entries[].panel` 也不在 children），导致 menu-panel/menu-bar/items/子菜单主题不可达；`MenuPanel` 颜色/字体/行高比/阴影 setter 不向子菜单传播，`MenuBar` 仅传播顶层 entry panel；动态 C API 子菜单经 `menuPoolTake` 脱离池且未挂 bench，完全脱离主题根；`MenuItem::draw` 快捷键/箭头/勾选色使用 `MenuColors::SHORTCUT_TEXT/ARROW_COLOR/ITEM_TEXT` 固定常量。
- 设计结论：在 `ThemeStyle.cpp` 增加菜单感知遍历辅助（普通 children + MenuBar entries + MenuPanel items/子菜单，visited 去重）用于 clearThemeShadowStates/applySet/inheritPass/clearOverrides/evaluateConditions 及 CR30003 共享 `applySubtree`；`MenuPanel` 面板级颜色/StateColor/字体/字号/行高比/阴影/box-shadow/边框可见性 setter 递归传播到后代子菜单，item 级颜色按目标 id 本地及后代同 id 项递归应用；`MenuItem::setSubMenu`/`MenuPanel::addItem` 挂接时按“先主题 applySubtree、后继承父面板当前面板级样式快照”处理，覆盖 LayoutParser 嵌套与 C API 主题后动态子菜单；`MenuItem::draw` 快捷键按 `mix(itemColor,bgColor,0.425)` 派生、箭头/勾选取 item 当前态文本色（无面板回退常量），不新增键/schema；不改尺寸/命中/事件语义。
- 测试/文档计划：新增 `test_cr_menu_submenu_theme` 结构/像素探针（MenuBar 顶层+子菜单亮暗、ContextMenu 子菜单、主题已应用后动态创建 recent submenu、关闭缓存子菜单切换主题/再打开、快捷键/箭头/勾选/禁用/hover 可读、尺寸/命中回归；六组合+Binding）；既有 menu/contextmenu 测试回归；更新 menu/contextmenu 手册、亮暗子菜单截图/布局、设计文档/README；发布同步后设计器移除 `styleRecentMenuPanel` 兜底闭环。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.0 已输出，待独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 1 轮独立文档检视整改（设计 v1.1；待第 2 轮独立文档检视与设计器/用户评审；未实施）

- 第 1 轮全新独立只读文档检视结论：有阻塞问题（3 阻塞 + 非阻塞）；已修改 `design/CR20261230004_MenuPanel_SubMenuTheme_Design.md` v1.1：①§4.1 `forEachThemeChild` 增加 `MenuItem*` 分支（`getSubMenu()`）并补 `menuPool` 中游离 MenuItem 已 setSubMenu 未 addItem 的遍历测试；②`ThemeRuntime::applyControl` 对 MenuBar/MenuPanel/MenuItem 根覆盖菜单逻辑树（visited 去重，逐节点 clearThemeShadowStates+base/variant applyOne+replayExplicit），普通控件保持单控件语义；§6.1.3/§8 补 `applyControl`/`SetString(classes/theme-role)` 路径测试；③§4.4 `MenuItem::draw` 派生背景补 item 显式 normal/hover 背景（disabled > hovered(hover 显式 > normal 显式 > 面板 hover) > normal(显式 > 面板)），新增 `MenuPanel::getItemBackgroundColor()/getItemHoverBgColor()`；④§4.2 定稿 item 级本地命中/返回 0 语义与后代同 id 递归、字体/行高比同值也下发子级、阴影/边框传播；§4.3 定稿继承快照复制+整链递归+末尾刷新并更正 LayoutParser 解析期 context 为空故 applySubtree no-op 的事实；⑤§4.5/§6.2 明确独立 `type:"context-menu"` 嵌套 items 不支持（`LayoutParser.cpp:3457`），测试/截图走 C++/C API 或控件级 `contextMenu` 属性；明确暗色 normal 基线保持、hover 快捷键按派生更新基线；⑥修正 MenuColors 行号 `src/Menu.cpp:16-36`、属性读回笔误、补 `testing_scripts/shot_layouts/README.md` 登记；⑦修订记录同步。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.1 已吸收第 1 轮独立文档检视整改，待第 2 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 2 轮独立文档检视整改（设计 v1.2；待第 3 轮独立文档检视与设计器/用户评审；未实施）

- 第 2 轮全新独立只读文档检视结论：有阻塞问题（2 阻塞 + 非阻塞）；已修改设计 v1.2：①§4.4 派生背景改为与 `MenuPanel::draw`（`src/Menu.cpp:1105-1125`）严格一致：disabled > hovered(显式 hover > 面板 hover，normal 显式被 hover 覆盖) > normal(显式 normal > 面板 normal)，同步边界表/测试；②新增 §4.5 ContextMenu/控件级 contextMenu 主题可达性：`forEachThemeChild` 对所有 ControlImpl 追加 `getContextMenu()`（拥有/有效绑定）覆盖隐藏期控件级 contextMenu；独立 C++ ContextMenu 在 `ContextMenu::show()` 经私有主题缓存戳 `applyThemeIfStale()` 调 `applySubtree(this)`（`Popup::open`+`applyChromeSuppression` 后、二次 recalc 前），纳入 `include/ContextMenu.h`/`src/ContextMenu.cpp` 改动清单与测试；③§4.2 补 MenuBar `setFontSize/setItemHeightRatio/setEnumProperty(kFont)` 同值仍下发顶层 panel 再递归与测试；④修正 §1.2 验收“子菜单”笔误与章节引用。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.2 已吸收第 2 轮独立文档检视整改，待第 3 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 3 轮独立文档检视整改（设计 v1.3；待第 4 轮独立文档检视与设计器/用户评审；未实施）

- 第 3 轮全新独立只读文档检视结论：有阻塞问题（1 本 CR 阻塞 + 全局过期占位行 + 非阻塞）；已修改设计 v1.3：①§4.5 第 2 点修正 `ContextMenu::show()` 顺序为 `Popup::open()` → `applyThemeIfStale()` → `applyChromeSuppression()` → 二次 `recalculateSize()`——因 ContextMenu `control-type="popup"` 主题 `popup` 规则会重开 `border-visible:true`/background，若主题在 chrome 抑制之后应用会形成 Popup 方框 + MenuPanel 圆角边框双框线；§5 `ContextMenu.cpp` 行同步，§6.1.3/§6.2.2 增加外层 `transparent=true`/`borderVisible=false`/无 Popup 方框像素断言；②§4.5 第 1/2 点统一“隐藏期已主题化，show 最多幂等重放一次”措辞；③删除过期占位行；第 2 轮两项阻塞复核通过（派生背景优先级/MenuBar 同值下发/ContextMenu 可达性结构成立）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.3 已吸收第 3 轮独立文档检视整改，待第 4 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 4 轮独立文档检视整改（设计 v1.4；待第 5 轮独立文档检视与设计器/用户评审；未实施）

- 第 4 轮全新独立只读文档检视结论：有阻塞问题（本 CR 打开态切主题时 bench 遍历对 ContextMenu 自身应用 `popup { border-visible:true }`/background 重开 Popup 边框/非透明背景与 §4.5 第 3 点及测试承诺矛盾；另一阻塞为 CR31001 §11 缺第 3 轮记录；非阻塞：§4.5 第 1 点措辞、§11 记录层级）；已修改设计 v1.4：§4.5 第 3 点新增打开态 chrome 强制抑制——ContextMenu 覆写既有虚接口 `setTransparent`/`setBorderVisible`/`setShowFocusRing` 强制 true/false/false（仅覆写既有虚槽，不新增 API/ABI 槽）并在 `setBoolProperty` 拦截 `kTransparent`/`kBorderVisible`/`kShowFocusRing` 键，`background` 启用透明被虚覆写强制回 true，边框/焦点绘制关闭；§5 ContextMenu 行同步；§6.1.3(d)/§6.2.2(d) 增打开态切主题 flags/像素无双框线断言；§4.5 第 1 点统一“隐藏期已主题化，show 最多幂等重放一次”措辞；§11 第 3 轮记录改顶层条目。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.4 已吸收第 4 轮独立文档检视整改，待第 5 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 5 轮独立文档检视通过（设计 v1.5；待设计器与用户评审；未实施）

- 第 5 轮全新独立只读文档检视结论：**通过（无阻塞）**；第 4 轮两项阻塞（CR31001 §11 缺第 3 轮记录、CR30004 打开态切主题 ContextMenu popup 边框/背景重开）均闭环，其余文档/镜像/格式一致；非阻塞文字澄清已顺手同步（CR30002 回调补 `fromTheme`、CR31001 缓存/辅助声明 protected/统一 flush 后 sync）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.5 已通过第 5 轮独立文档检视（无阻塞），待设计器与用户评审；未实施）。

#### 2026-12-31 设计器评审通过修订（设计 v1.6；待设计器快速确认复核与用户评审；未实施）

- 设计器评审意见（`Temp/CR20261230001-004_31001_设计评审意见.md`）：**通过（无阻塞；待确认项可接受）**；非阻塞要求共享 `applySubtree`/菜单感知遍历与 CR30002/30003 统一签名/visited/clearThemeShadowStates 行为，并统一批次 PropertyNames 805。
- 已修订 `design/CR20261230004_MenuPanel_SubMenuTheme_Design.md` v1.6：§4.1/§5/§6.1/§9 记录共享 ThemeRuntime 统一实现口径（同一 `ThemeStyle.cpp`、同一签名/visited/clearThemeShadowStates/CSS 集合隔离/replay 语义）；§9 记录设计器接受的待确认项答复；全文档 PropertyNames/headers 计数统一为批次最终 805（本 CR 不改键）；头部/§10/§11 记录评审结论。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审通过意见修订，待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器评审后第 1 轮独立文档检视（设计 v1.6；待第 2 轮独立文档检视复核与设计器快速确认；未实施）

- 第 1 轮全新独立只读文档检视（针对设计器评审修订版）结论：**通过（无阻塞）**；无阻塞级事实错误或内部矛盾；5 项非阻塞事实/笔误已在本轮同版本修正（CR30002/CR31001 主题 class 选择器 `scrollbar.codeeditor-scrollbar`→`scroll-bar.codeeditor-scrollbar`；CR30002 `现实无`→`现状无`；CR31001 `角落属性`→`圆角属性`；CR30003 设计器主题行号 `color-picker:144-146`/`dialog:205-207` 与 §6.2.5 对象形式像素说明）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审修订并完成第 1 轮独立文档检视非阻塞修正，待第 2 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 2 轮独立文档检视（设计 v1.6；待第 3 轮独立文档检视复核与设计器快速确认；未实施）

- 第 2 轮全新独立只读文档检视（针对设计器评审修订版修正）结论：**通过（无阻塞）**；设计器评审要求与第 1 轮修正均已核对通过；CR30002 另指出 2 处编辑/版本引用残留（§3.1 `SetFloat("thickness"/"thickness")` 重复键、§2.2 `见 v2.4 审计`），已在同版本修正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已通过第 2 轮独立文档检视复核（无阻塞）并完成两处笔误修正，待第 3 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 3 轮独立文档检视通过（设计 v1.6；待设计器快速确认复核与用户评审；未实施）

- 第 3 轮全新独立只读文档检视（针对设计器评审修订版及其修正）结论：**通过（无问题）**；设计器评审意见及第八/九节最终方向全部落实，无阻塞级事实错误、内部矛盾或版本/状态/记录不一致；可提交设计器快速确认与用户评审。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审修订并通过设计器评审后第 3 轮独立文档检视（无问题），待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器快速确认复核通过（设计 v1.6；待用户评审；未实施）

- 设计器快速确认复核（`Temp/CR20261230001-004_31001_设计评审意见.md` §十）：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见（CR30001 #RGB/Builder/四主题/805；CR30002 B+D7+D4/移除宿主旧键与 2 常量/part-scroll-bar 单键/全量审计/迁移/snapshot；CR30003 popup-bg 对象显式/保留 Slider track/后续 CR；CR30004 共享 ThemeRuntime；CR31001 §4.6 合并契约/批次 805）；可提交用户评审后启动实施。
- 状态：设计器项 open（快速确认已通过，待引擎交付后按既定计划联调/移除兜底/更新主题与 D7 部件行/迁移脚本）；引擎项 open（设计 v1.6 设计器快速确认复核通过（无阻塞），待用户评审；未实施）。

#### 2027-01-01 设计器复检/集成闭环

- 引擎交付只读复检通过：MenuPanel/MenuBar/ContextMenu 菜单项与子菜单递归主题/颜色传播及打开态应用；Menu 专项 38/38（含隐藏 contextMenu、`menuPool` 游离 MenuItem、`applyControl` 路径）；详见 `Temp/CR20261230001-004_31001_引擎代码检视意见.md` §六。
- 设计器：移除 `App::styleRecentMenuPanel` 及 `App.h` 声明/主题切换/刷新调用；`auto=2` 主题视觉断言中 ComboBox 下拉滚动条首次打开即由引擎按主题着色且主条厚度 8px（移除 `RefreshOpenComboBoxScrollbars` 显式刷新调用）；最近文件子菜单与嵌套菜单由引擎继承主题。
- 验证：Debug/Release 构建零警告；`auto=2` **1736/0**；`auto=1/3` 通过。
- 状态：设计器项 closed；引擎项以引擎仓库 `requirements/UICornerstone_配合修改清单_2026-12.md` 为准（已 closed），本清单不代改引擎项。

### CR状态

#### 设计器：closed（2027-01-01 最近文件子菜单显式配色与 ComboBox 滚动条兜底已移除并通过回归）
#### 2027-01-01 引擎实施/测试/文档/schema/发布/子模块同步（用户已批准实施；已完成实施/验证/发布与三轮独立代码检视闭环）

- 按设计 v1.6 实施 CR30004：ThemeRuntime 统一 `forEachThemeChild`（children+ContextMenu+MenuBar entries/MenuPanel items/submenus/MenuItem submenu）与 visited 覆盖 clearThemeShadowStates/applySet/inheritPass/clearOverrides/evaluateConditions；菜单根 applyControl→applySubtree；MenuPanel 全量递归属性/item-id 递归/挂接主题+父样式快照继承/同值重同步；MenuBar 同值下发；MenuItem 派生色（shortcut mix 0.425、arrow/check=itemColor、背景优先级与绘制一致）；MenuPanel 只读 getter；ContextMenu 缓存戳/show 顺序/chrome 虚接口与 setBool 拦截；新增 `test_cr_menu_submenu_theme` 35/35、布局/截图 light/dark；手册/README/API 映射同步；ContextMenu 既有回归通过。
- 状态：设计器项 open（原状态未改）；引擎项 closed（设计器检视 B1 已修复并补回归测试，非阻塞建议已处置；第 4 轮通过（无阻塞）、第 5 轮独立代码检视通过（无问题）；实施/验证/文档/schema/发布/子模块同步与独立代码检视闭环完成，待设计器 B1 复检与后续集成；设计器项保持 open 未改）。

#### 引擎：closed（2027-01-01 实施/验证/发布/子模块同步完成；第 1~5 轮独立代码检视通过，设计器检视 B1 已修复并补测（embedded 77/77、menu 38/38）、非阻塞建议已处置；最终 Release DLL md5 `cef1629f1103ba507aa7b43dd38c1463`；待设计器 B1 复检与后续集成；设计器项保持 open）

- 2027-01-01 独立代码检视第 1 轮（全新只读会话）：**通过（无阻塞）**；F4 MenuPanel/MenuBar 主题 font-size 与 inheritPass 补齐；F5 `test_cr_menu_submenu_theme` 35/35（主题字号递归/LayoutParser 嵌套菜单）；F6 内部菜单设计文档同步。修复后复测：tools ctest Debug/Release 84/84、SDL3 Debug 全量回归 105 OK / 0 FAILED；`make_release` 重建三后端并同步 `release/`/子模块，headers PASS 805，DLL md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。引擎项保持 open 待第 2 轮全新独立只读会话复核；设计器项保持 open 未改。

- 2027-01-01 独立代码检视第 2 轮（全新只读会话）：**通过（无阻塞）**；确认 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）符合事实；非阻塞建议 4 项已处置（requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>` 并重建 Release 验证、`make_release` 既有批处理回显噪声记录）；引擎项保持 open 待第 3 轮全新独立只读会话最终复核。
- 2027-01-01 独立代码检视第 3 轮（全新只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 `make_release` clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、tools schema 一致、回归日志 105 OK / 0 FAILED、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留；引擎项置 closed，设计器项保持 open 未改。

- 2027-01-01 设计器代码检视（`CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 1 阻塞（CR20261230002 B1）+ 非阻塞建议；引擎已修复 B1（ListView 滚轮 `vMax/hMax` 改用滚动条 max 与 `rangeV/rangeH` 一致）并补 6 组滚轮边界回归（`test_cr_embedded_scrollbar` 77/77）；ComboBox 重建偏移仅打开态保留（关闭重开重置 0）；ThemeStyle `applySubtree` 异常安全恢复；ListView 行子控件越出数据视口/滚动条带整体隐藏（跨表头边界由数据区裁剪显示）已文档化；Menu 补隐藏 contextMenu/menuPool 游离 MenuItem/applyControl 结构用例（38/38）；ColorPicker/Menu 自动像素探针以实际引擎截图手工验证替代并登记后续；README/文档计数同步；全量回归 105 OK / 0 FAILED、tools ctest 84/84；`make_release` 重建并同步 `release/`/子模块，最终 DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、headers 805 PASS、release/子模块 306 文件零差异；引擎项 open 待第 4 轮全新独立只读会话复核与设计器复检（设计器项保持 open 未改）。

- 2027-01-01 独立代码检视第 4 轮（全新只读会话）：**通过（无阻塞）**；确认 B1 修复（ListView 滚轮取滚动条 max 与 rangeV/rangeH 一致）与 6 组滚轮边界回归有效（旧实现会失败）、非阻塞项处置落实、测试计数 77/77 与 38/38、发布同步/headers/docs 一致；2 项文档措辞/编号建议已修正（ListView 行子控件越出数据视口/滚动条带整体隐藏精确表述；CR30002 `#4 ComboBox` 编号），同步 release/docs 与设计器 submodule docs；引擎项保持 open 待第 5 轮全新独立只读会话复核与设计器复检。

- 2027-01-01 独立代码检视第 5 轮（全新只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、docs/release docs 199 文件与 release/设计器 submodule 306 文件零差异、docs/schema 与 release/tools/schema 一致、headers 805 PASS、最终哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 全角括号已补齐；引擎项置 closed（待设计器 B1 复检与后续集成），设计器项保持 open 未改。

## CR20261231001 TextArea/CodeEditor 大圆角时内建滚动条越出圆角边框

### 现状

- 用户反馈：TextArea 设置较大圆角后，背景/边框已按圆角绘制，但内建滚动条仍按完整矩形边贴边绘制，在边角处越过圆角轮廓（视觉上冲出边框圆角区域）。
- 引擎只读源码核对：
  - `TextArea::updateVScrollBar()`（`src/TextArea.cpp:238-303`）将竖条放在 `x=rect.width-vThickness, y=0, h=rect.height-(hVisible?hThickness:0)`；`TextArea::updateHScrollBar()`（`src/TextArea.cpp:305-380`）将横条放在 `x=0, y=rect.height-hThickness, w=rect.width-(vVisible?vThickness:0)`，均完全未考虑 `getCornerRadius()`。
  - `CodeEditor::updateVScrollBar()`/`updateHScrollBar()`（`src/CodeEditor.cpp:1518-1591`）同理，竖条从 `margin.top` 到 `rect.height-margin.bottom`，横条从 `margin.left+gutterLogical` 到 `rect.width-margin.right`，未按圆角内缩；CodeEditor 继承 TextArea，问题同样存在。
  - `ControlImpl::drawBackground/drawBorder`（`src/ControlBase.cpp:332-334,480-489`）按 `m_cornerRadius * min(scaleX,scaleY)` 绘制圆角背景/边框；`ScrollBar::draw()`（`src/ScrollBar.cpp:149-179`）用 `fillRect` 直接画整块 track 与 thumb，TextArea 未将滚动条裁剪到圆角内部（`beforeDraw` 仅画控件背景，`pushClipRect` 只作用于文本区且是矩形）。
  - `TextArea` 未在 `getPtrProperty` 暴露内建滚动条句柄（设计器侧 `GetPtr("scroll-bar")`/`GetPtr("h-scroll-bar")` 返回 0），设计器无法对 TextArea/CodeEditor 内建条做移位或遮罩兜底。
- 设计器侧像素探针（`Temp/probe_textarea_corner.py`，使用当前锁定 DLL `c3a3647e…`）：220×120 TextArea、`corner-radius=28`、默认滚动条厚度 16，同时出现竖/横滚动条；截图可见左上/右上/右下/左下圆角矩形外包区域被滚动条 track `(50,50,50)`、thumb `(120,120,120)` 填充，越出圆角边框轮廓。

### CR类型：bug

### 修订记录

#### 2026-12-31 设计器提出（用户反馈 + 只读源码核对 + 像素探针）

- 建议/接口（不改 ABI/JSON 形态，不新增公开属性）：
  1. 在 `TextArea::updateVScrollBar()/updateHScrollBar()` 与 `CodeEditor::updateVScrollBar()/updateHScrollBar()` 计算滚动条 rect 时读取当前 `corner-radius`：`r = min(getCornerRadius() * min(getScaleXX(), getScaleYY()), min(rect.width, rect.height) * 0.5f)`（与 `ControlImpl` 圆角缩放口径一致；`r<=0` 时保持现行为）。
  2. 竖向滚动条在纵向两端各内缩 `r`：`top = max(baseTop, r)`、`bottom = min(baseBottom, rect.height - r)`（CodeEditor 基底线为 `margin.top` / `rect.height - margin.bottom`）；横向同理 `left = max(baseLeft, r)`、`right = min(baseRight, rect.width - r)`；长度 `max(0, right-left)` / `max(0, bottom-top)`，并同步更新文本可用区/裁剪使用的滚动条占位（保持现有厚度预留，避免文本被滚动条覆盖）。当圆角过大导致可用轨道长度为 0 时隐藏对应滚动条。
  3. 让 `ScrollBar` 的 track/thumb 命中与拖拽基于内缩后的 rect（现依赖 `getRect()`，setRect 后自动正确）；竖/横同时出现时各自的圆角端不进入对角圆角区，右下角交叉处也不越出圆角轮廓；如需拇指自身圆角可作为可选项，但根因是轨道两端未随容器圆角内缩。
  4. 补引擎测试/像素探针：`corner-radius=0` 时滚动条 rect/像素与现行为完全一致（兼容回归）；较大圆角（如 16/24/28）且仅有竖条、仅有横条、竖横同显三种情况，四角圆角外区域无 track/thumb 像素、文本不按旧占位被错误覆盖、滚动条点击/拖拽/滚轮命中与新 rect 一致；TextArea 与 CodeEditor、缩放 ×1/×1.5、三后端均回归。
- 验收：TextArea/CodeEditor 任意合法 `corner-radius` 下内建滚动条完整落在圆角边框内部，无越角像素；`corner-radius=0`、既有滚动/选区/光标/未换行横滚/换行竖滚/CodeEditor gutter/语法高亮回归通过；不改变公开 API/ABI/JSON/PropertyNames。
- 设计器侧：已登记 CR，未改引擎仓库/子模块；设计器侧 TextArea 内建条无可访问句柄，暂无法做无侵入兜底。临时规避仅能建议用户将 TextArea `corner-radius` 调小（或 0）直至引擎修复；引擎交付后设计器用像素探针复验并回归主题/导出。
- 状态：设计器项 open（待引擎交付后复验、移除临时规避建议）；引擎项 open（待确认/实施/交付）。

#### 2026-12-31 引擎分析与设计 v1.0（待独立文档检视与设计器/用户评审；未实施）

- 设计文档：`design/CR20261231001_TextArea_CodeEditor_CornerScrollbar_Design.md` v1.0（只读核对 `src/TextArea.cpp:238-380,1707-1727,1746-1756,475-540,1630-1645`、`src/CodeEditor.cpp:1518-1591,1801-1850,1420-1455`、`src/ControlBase.cpp:300-341,451-494`、`src/ScrollBar.cpp:145-180,200-320`、`src/LayoutParser.cpp:3815-3816`、`src/ThemeStyle.cpp:741-755`）。
- 根因：TextArea/CodeEditor 的 `updateVScrollBar()/updateHScrollBar()` 以控件外矩形贴边计算滚动条 rect，未读取 `getCornerRadius()`；`setCornerRadius` 为 `ControlImpl` 非虚内联且无刷新通知，JSON `parseCommonProperties` 直接调用它、主题/属性路径才走 `setFloatProperty`；`ScrollBar` 的绘制/命中/拖拽均基于自身 rect，setRect 后自动正确但宿主需及时重算。
- 设计结论（几何口径校正）：`drawBackground/drawBorder` 圆角物理半径 `R = min(cornerRadius*min(scaleX,scaleY), min(rect.width*scaleX,rect.height*scaleY)*0.5)`；滚动条 rect 为父本地逻辑坐标，应按 `insetX=R/scaleX`、`insetY=R/scaleY` 内缩（等比缩放时等于 cornerRadius clamp 短边半，纠正 CR 建议 `cornerRadius*min(scale)` 直接当逻辑量在缩放>1 时过缩的问题）；`corner-radius=0` 保留旧公式逐位兼容；TextArea 竖条 `top=max(0,insetY)`、`bottom=min(rect.height-(hVisible?hThickness:0), rect.height-insetY)`，横条 `left=max(0,insetX)`、`right=min(rect.width-(vVisible?vThickness:0), rect.width-insetX)`；CodeEditor 基底线 `margin.top`/`rect.height-margin.bottom`、横条左基线 `margin.left+gutter`、右基线 `rect.width-margin.right-(vVisible?vThickness:0)` 后同样 max/min 内缩；长度<=0 隐藏对应条并重算另一条可见性/范围/rect（单调隐藏不振荡），文本可用区/裁剪仍按厚度预留；`setFloatProperty(kCornerRadius)` 拦截刷新、TextArea 新增隐藏 `setCornerRadius` 刷新、`LayoutParser::parseCommonProperties` 改走 `setFloatProperty(kCornerRadius)`、缩放 refresh/flush 刷新滚动条；不改 ABI/PropertyNames/schema/ScrollBar API。
- 测试/文档计划：新增 `test_cr_editor_corner_scrollbar` 像素/几何/交互探针（0 圆角基线逐像素兼容、16/24/28 四角无 track/thumb 越角、仅竖/仅横/双显、缩放 ×1/×1.5/非等比、CodeEditor gutter/margin、极限圆角隐藏、文本裁剪占位、点击/拖拽/滚轮命中、圆角属性/主题切换、六组合）；既有 TextArea/CodeEditor 回归；更新 textarea/code-editor 手册与 0 vs 28 对比截图/布局、设计文档/README；发布同步后设计器用 `Temp/probe_textarea_corner.py` 复验四角无越角并移除临时规避建议闭环。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.0 已输出，待独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 1 轮独立文档检视整改（设计 v1.1；待第 2 轮独立文档检视与设计器/用户评审；未实施）

- 第 1 轮全新独立只读文档检视结论：有阻塞问题（新增 public `TextArea::setCornerRadius` 与“不改公开 API”冲突）+ 非阻塞；已修改 `design/CR20261231001_TextArea_CodeEditor_CornerScrollbar_Design.md` v1.1：①删除公开隐藏 `TextArea::setCornerRadius` 方案，改为 `setFloatProperty(kCornerRadius)` 即时刷新 + 私有缓存 `m_lastInsetX/Y`/`syncCornerScrollBarInsets()` 在 `update()/draw()` 兜底同步直接基类 `setCornerRadius`（不新增公共方法；`include/TextArea.h` 仅私有成员 + `friend struct TextAreaTestAccess/CodeEditorTestAccess` 测试友元，沿用 `EditBoxTestAccess` 模式）；②校正行号引用（LayoutParser `3797-3798`、ThemeStyle `754`、TextArea flush `421-428`/refresh `1707-1709`、CodeEditor `ceFlushLayoutDirty` `1127-1148` 已调用 updateV/H `1145-1146`）；③设计文档路径改 `design/CR20261224001_CodeEditor_Design.md`，`build_scripts/make_release.bat` 补全；④明确 NaN/负值按基类 ternary clamp 0，非等比缩放断言与测试访问定稿；⑤§4.4/§5/§6/§8/§9/修订记录同步。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.1 已吸收第 1 轮独立文档检视整改，待第 2 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 2 轮独立文档检视整改（设计 v1.2；待第 3 轮独立文档检视与设计器/用户评审；未实施）

- 第 2 轮全新独立只读文档检视结论：无阻塞（非阻塞建议已整改）；已修改设计 v1.2：校正 `flushScaleLayout` 行号 `421-435`（`:432-433` 调用 updateV/H）；§9 隐藏阈值定稿（长度<=0 或 `vThickness/hThickness<=0` 均隐藏并清零对应偏移，删除未决二选一）；§6.2 非等比缩放由“可选”改为必测；明确 `TextAreaTestAccess`/`CodeEditorTestAccess` 测试友元分工（CodeEditor 经 TextAreaTestAccess 代理读取基类私有缓存）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.2 已吸收第 2 轮独立文档检视整改（无阻塞），待第 3 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 3 轮独立文档检视整改（设计 v1.3；待第 4 轮独立文档检视与设计器/用户评审；未实施）

- 第 3 轮全新独立只读文档检视结论：有阻塞问题（全局过期占位行；本 CR 无阻塞，另非阻塞建议）；已修改设计 v1.3：删除过期占位行；§4.4 第 1 条定稿 `syncCornerScrollBarInsets()` 统一在 `flushScaleLayout()`/`ceFlushLayoutDirty()` 之后、更新/绘制前调用（避免 flush 前后重复与旧字体重算）；§9 第 5 条明确 `TextAreaTestAccess` 仅作 `TextArea` 的 friend（访问受保护滚动条成员/私有缓存）、`CodeEditorTestAccess` 仅作 `CodeEditor` 的 friend 并委托 `TextAreaTestAccess` 静态函数访问基类私有缓存。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.3 已吸收第 3 轮独立文档检视整改（本 CR 无阻塞），待第 4 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 4 轮独立文档检视整改（设计 v1.4；待第 5 轮独立文档检视与设计器/用户评审；未实施）

- 第 4 轮全新独立只读文档检视结论：有阻塞问题（本 CR §11 缺第 3 轮独立文档检视记录，与头部 v1.3/§10 v1.3 状态矛盾；另一阻塞属 CR30004；技术内容复核通过）；已修改设计 v1.4：§11 补记第 3 轮结论与整改（同步位置定稿、测试友元分工、删除过期占位行），修正第 2 轮记录结尾“待第 3 轮”表述。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.4 已吸收第 4 轮独立文档检视整改，待第 5 轮独立文档检视与设计器/用户评审；未实施）。

#### 2026-12-31 第 5 轮独立文档检视通过（设计 v1.5；待设计器与用户评审；未实施）

- 第 5 轮全新独立只读文档检视结论：**通过（无阻塞）**；第 4 轮两项阻塞（CR31001 §11 缺第 3 轮记录、CR30004 打开态切主题 ContextMenu popup 边框/背景重开）均闭环，其余文档/镜像/格式一致；非阻塞文字澄清已顺手同步（CR30002 回调补 `fromTheme`、CR31001 缓存/辅助声明 protected/统一 flush 后 sync）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.5 已通过第 5 轮独立文档检视（无阻塞），待设计器与用户评审；未实施）。

#### 2026-12-31 设计器评审通过与 D4 同批合并修订（设计 v1.6；待设计器快速确认复核与用户评审；未实施）

- 设计器评审意见（`Temp/CR20261230001-004_31001_设计评审意见.md` 第五/八/九节）：**通过（无阻塞；待确认项可接受）**；补充 CR30002 D4 纳入 TextArea/CodeEditor 并与 CR31001 同批合并、移除宿主 `scrollbar-thickness`、新增 GetPtr/embedded 厚度+圆角组合测试；批次 PropertyNames 805。
- 已修订 `design/CR20261231001_TextArea_CodeEditor_CornerScrollbar_Design.md` v1.6：新增 §4.6 合并契约（`getPtrProperty` 暴露 `scroll-bar`/`h-scroll-bar` 稳定句柄、受管回调/embedded 部件 `thickness`+4 色、主题 class `textarea-scrollbar`/`codeeditor-scrollbar`、默认 16；T/E 旧宿主 `scrollbar-thickness`/公开 `set/getScrollBarThickness` 由 CR30002 移除）；统一 `updateV/H` 流程（`sb=getEffectiveScrollbarThickness()` → 基底线 → 圆角 `R/scaleX,R/scaleY` 内缩 → 隐藏/重算 → `setRect`+`setThickness(sb)`），`setFloatProperty` 仅拦截 `kCornerRadius`；`applyScrollbarThickness` 触发 updateV/H、`syncCornerScrollBarInsets` 使用有效厚度；可见性优先级（圆角/厚度隐藏单调不重显到越角）；§6/§7 补 GetPtr/embedded/主题 + 圆角 16/24/28 组合测试与文档迁移说明；§9 记录接受项与 D4 合并；批次 PropertyNames 805。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审通过与 D4 合并要求修订，待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器评审后第 1 轮独立文档检视（设计 v1.6；待第 2 轮独立文档检视复核与设计器快速确认；未实施）

- 第 1 轮全新独立只读文档检视（针对设计器评审修订版）结论：**通过（无阻塞）**；无阻塞级事实错误或内部矛盾；5 项非阻塞事实/笔误已在本轮同版本修正（CR30002/CR31001 主题 class 选择器 `scrollbar.codeeditor-scrollbar`→`scroll-bar.codeeditor-scrollbar`；CR30002 `现实无`→`现状无`；CR31001 `角落属性`→`圆角属性`；CR30003 设计器主题行号 `color-picker:144-146`/`dialog:205-207` 与 §6.2.5 对象形式像素说明）。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审修订并完成第 1 轮独立文档检视非阻塞修正，待第 2 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 2 轮独立文档检视（设计 v1.6；待第 3 轮独立文档检视复核与设计器快速确认；未实施）

- 第 2 轮全新独立只读文档检视（针对设计器评审修订版修正）结论：**通过（无阻塞）**；设计器评审要求与第 1 轮修正均已核对通过；CR30002 另指出 2 处编辑/版本引用残留（§3.1 `SetFloat("thickness"/"thickness")` 重复键、§2.2 `见 v2.4 审计`），已在同版本修正。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已通过第 2 轮独立文档检视复核（无阻塞）并完成两处笔误修正，待第 3 轮独立文档检视复核与设计器快速确认；未实施）。

#### 2026-12-31 设计器评审后第 3 轮独立文档检视通过（设计 v1.6；待设计器快速确认复核与用户评审；未实施）

- 第 3 轮全新独立只读文档检视（针对设计器评审修订版及其修正）结论：**通过（无问题）**；设计器评审意见及第八/九节最终方向全部落实，无阻塞级事实错误、内部矛盾或版本/状态/记录不一致；可提交设计器快速确认与用户评审。
- 状态：设计器项 open（原状态未改）；引擎项 open（设计 v1.6 已按设计器评审修订并通过设计器评审后第 3 轮独立文档检视（无问题），待设计器快速确认复核与用户评审；未实施）。

#### 2026-12-31 设计器快速确认复核通过（设计 v1.6；待用户评审；未实施）

- 设计器快速确认复核（`Temp/CR20261230001-004_31001_设计评审意见.md` §十）：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见（CR30001 #RGB/Builder/四主题/805；CR30002 B+D7+D4/移除宿主旧键与 2 常量/part-scroll-bar 单键/全量审计/迁移/snapshot；CR30003 popup-bg 对象显式/保留 Slider track/后续 CR；CR30004 共享 ThemeRuntime；CR31001 §4.6 合并契约/批次 805）；可提交用户评审后启动实施。
- 状态：设计器项 open（快速确认已通过，待引擎交付后按既定计划联调/移除兜底/更新主题与 D7 部件行/迁移脚本）；引擎项 open（设计 v1.6 设计器快速确认复核通过（无阻塞），待用户评审；未实施）。

#### 2027-01-01 设计器复检/集成闭环

- 引擎交付只读复检通过：TextArea/CodeEditor `updateV/HScrollBar` 按有效圆角内缩、四角极值隐藏、`GetPtr("scroll-bar"/"h-scroll-bar")` 暴露；`test_cr_editor_corner_scrollbar` 54/54；详见 `Temp/CR20261230001-004_31001_引擎代码检视意见.md` §六。
- 设计器：CodeEditor/TextArea 内嵌主条经 GetPtr `thickness` 统一 8px 并应用主题（旧顶层 `scrollbar-thickness` 与公共 setter/getter 已移除）；`auto=2` CodeEditor 主条厚度断言改为 `GetPtr("scroll-bar").GetFloat("thickness") == 8`（旧属性读回移除）；重新用 `Temp/probe_textarea_corner.py`（新 DLL）复验大圆角无越角像素，用户手册不再建议调小圆角。
- 验证：Debug/Release 构建零警告；`auto=2` **1736/0**；`probe_textarea_corner.py` PASS；strict/release 同步通过。
- 状态：设计器项 closed；引擎项以引擎仓库 `requirements/UICornerstone_配合修改清单_2026-12.md` 为准（已 closed），本清单不代改引擎项。

### CR状态

#### 设计器：closed（2027-01-01 大圆角滚动条内缩交付复验通过；设计器移除旧顶层属性与规避建议）
#### 2027-01-01 引擎实施/测试/文档/schema/发布/子模块同步（用户已批准实施；已完成实施/验证/发布与三轮独立代码检视闭环）

- 按设计 v1.6 与 CR30002 D4 合并实施 CR31001：TextArea/CodeEditor 圆角内缩（`R/scaleX`、`R/scaleY`）、与受管厚度统一 `updateV/H`/`ceRecomputeScrollBars`/极端半径单调隐藏/`setFloatProperty` 仅 `kCornerRadius` 刷新/惰性 `syncCornerScrollBarInsets`/`LayoutParser::parseCommonProperties` corner-radius 属性通道/GetPtr `scroll-bar`/`h-scroll-bar`/公开旧方法移除；新增 `test_cr_editor_corner_scrollbar` 54/54（几何/四角+横竖条像素/非等比缩放/主题）；布局/截图 `editor-corner-scrollbar.png`；手册/README/API 映射同步；release 三后端 DLL + 子模块同步 headers 805 PASS、DLL md5 一致。
- 状态：设计器项 open（原状态未改）；引擎项 closed（设计器检视 B1 已修复并补回归测试，非阻塞建议已处置；第 4 轮通过（无阻塞）、第 5 轮独立代码检视通过（无问题）；实施/验证/文档/schema/发布/子模块同步与独立代码检视闭环完成，待设计器 B1 复检与后续集成；设计器项保持 open 未改）。

#### 引擎：closed（2027-01-01 实施/验证/发布/子模块同步完成；第 1~5 轮独立代码检视通过，设计器检视 B1 已修复并补测（embedded 77/77、menu 38/38）、非阻塞建议已处置；最终 Release DLL md5 `cef1629f1103ba507aa7b43dd38c1463`；待设计器 B1 复检与后续集成；设计器项保持 open）

- 2027-01-01 独立代码检视第 1 轮（全新只读会话）：**通过（无阻塞）**；F1 严格颜色统一；F5 `test_cr_editor_corner_scrollbar` 54/54（四角+横竖条内侧像素）；修复后复测：tools ctest Debug/Release 84/84、SDL3 Debug 全量回归 105 OK / 0 FAILED；`make_release` 重建三后端并同步 `release/`/子模块，headers PASS 805，DLL md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。引擎项保持 open 待第 2 轮全新独立只读会话复核；设计器项保持 open 未改。

- 2027-01-01 独立代码检视第 2 轮（全新只读会话）：**通过（无阻塞）**；确认 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）符合事实；非阻塞建议 4 项已处置（requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>` 并重建 Release 验证、`make_release` 既有批处理回显噪声记录）；引擎项保持 open 待第 3 轮全新独立只读会话最终复核。
- 2027-01-01 独立代码检视第 3 轮（全新只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 `make_release` clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、tools schema 一致、回归日志 105 OK / 0 FAILED、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留；引擎项置 closed，设计器项保持 open 未改。

- 2027-01-01 设计器代码检视（`CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 1 阻塞（CR20261230002 B1）+ 非阻塞建议；引擎已修复 B1（ListView 滚轮 `vMax/hMax` 改用滚动条 max 与 `rangeV/rangeH` 一致）并补 6 组滚轮边界回归（`test_cr_embedded_scrollbar` 77/77）；ComboBox 重建偏移仅打开态保留（关闭重开重置 0）；ThemeStyle `applySubtree` 异常安全恢复；ListView 行子控件越出数据视口/滚动条带整体隐藏（跨表头边界由数据区裁剪显示）已文档化；Menu 补隐藏 contextMenu/menuPool 游离 MenuItem/applyControl 结构用例（38/38）；ColorPicker/Menu 自动像素探针以实际引擎截图手工验证替代并登记后续；README/文档计数同步；全量回归 105 OK / 0 FAILED、tools ctest 84/84；`make_release` 重建并同步 `release/`/子模块，最终 DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、headers 805 PASS、release/子模块 306 文件零差异；引擎项 open 待第 4 轮全新独立只读会话复核与设计器复检（设计器项保持 open 未改）。

- 2027-01-01 独立代码检视第 4 轮（全新只读会话）：**通过（无阻塞）**；确认 B1 修复（ListView 滚轮取滚动条 max 与 rangeV/rangeH 一致）与 6 组滚轮边界回归有效（旧实现会失败）、非阻塞项处置落实、测试计数 77/77 与 38/38、发布同步/headers/docs 一致；2 项文档措辞/编号建议已修正（ListView 行子控件越出数据视口/滚动条带整体隐藏精确表述；CR30002 `#4 ComboBox` 编号），同步 release/docs 与设计器 submodule docs；引擎项保持 open 待第 5 轮全新独立只读会话复核与设计器复检。

- 2027-01-01 独立代码检视第 5 轮（全新只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、docs/release docs 199 文件与 release/设计器 submodule 306 文件零差异、docs/schema 与 release/tools/schema 一致、headers 805 PASS、最终哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 全角括号已补齐；引擎项置 closed（待设计器 B1 复检与后续集成），设计器项保持 open 未改。
