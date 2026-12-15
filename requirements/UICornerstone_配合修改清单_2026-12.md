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

#### 设计器：open（待 M2 DLL 联调）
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

#### 设计器：open（引擎 DLL 已交付，待组件 parts 声明/实例属性组/幽灵联调）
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

### CR状态

#### 设计器：open
#### 引擎：open（2026-12-11 独立项登记；待设计；不阻塞 CR11002/003）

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

#### 设计器：open（待设计器联调）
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

#### 设计器：open（待设计器联调）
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
