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
#### 引擎：closed（2026-12-02 按引擎确认同步，测试 15/15）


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
#### 引擎：closed（2026-12-03 按引擎确认同步，测试 12/12）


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
#### 引擎：closed（2026-12-03 按引擎确认同步，测试 11/11）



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

### CR状态

#### 设计器：open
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

### CR状态

#### 设计器：open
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

### CR状态

#### 设计器：open
#### 引擎：设计复核通过（v1.1，2026-12-03）· 待 M2 实施
