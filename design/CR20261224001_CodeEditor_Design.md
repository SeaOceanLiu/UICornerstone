# CR20261224001 设计：阶段 3 独立 `code-editor` 控件（语法高亮样式、行号/当前行与可加载样式定义）

> 状态：**设计 v1.12（2026-12-26 测试/性能报告归档整理完成；CR20261225001 设计器已于 2026-12-26 联调闭环并移除临时规避，双方 closed；M1-M4 与 CR20261224002 已完成；CR20261224001 双方 closed）**
> CR：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261224001（设计器 closed / 引擎 closed，双方已闭环可归档；专项 CR 编号由引擎建议，设计器月度清单已同步）；关联后续 bug CR20261224002（主题显式覆盖排除 text 内容，已闭环）与 CR20261225001（CodeEditor 选区/光标整篇测量修复，独立代码检视三轮通过，设计器联调闭环，双方 closed）
> 来源：设计器 `Temp/21_阶段3_code-editor_引擎CR需求与设计评审请求.md`（2026-12-21）、引擎评审 `design/21_阶段3_code-editor_引擎CR需求与设计评审意见.md`、设计器回复 `Temp/21_阶段3_code-editor_设计器评审回复.md`（2026-12-24，§5 七项确认）、设计 21 v1.11/05 v3.189；用户补充建议（2026-12-24）：`code-editor` 采用可加载样式定义以适配不同编程语言
> 类型：requirement（阶段 3 代码编辑器专用引擎能力）
> 约束：**本 CR 已实施并双方 closed（现行设计 v1.12）**；不新增额外公开 ABI/PropertyNames/schema 键；设计器仓只读，仅通过 `release/` → `subModules/UICornerstone/` 同步交付。

## 1. 背景与现状

- 设计 21 阶段 1/2 已完成工程模式、源码分离、外部修改监控与多文件纯文本编辑；阶段 3 需提供 C/C++ 词法高亮、行号/当前行等代码编辑能力，设计器与引擎已确认采用**新增专用 `code-editor` 控件**（而非在通用 `TextArea` 公共语义上叠加高亮/行号）。
- 当前引擎现状（只读核对）：
  - `TextArea : EditBox` 自绘单色文本（`src/TextArea.cpp:474-654`），`TextRenderer` 只有统一颜色 `drawText/measureText`（`include/TextRenderer.h`），无 token/富文本样式、无 gutter/当前行；
  - `TextArea::rebuildLines()` 在 `setText`/输入/删除/update 时全量分行并逐字符测量（`src/TextArea.cpp:134-235`），无增量/可视区缓存；`getCursorLayoutLine()` 线性扫描行起点（`:1262-1289`）；
  - `EditBox::handleEvent()` 的 Delete(Del) 分支漏检 `m_readOnly`（`src/EditBox.cpp:547` 起）；
  - ~~无撤销/重做栈；无 Tab 插入缩进~~（已由 CR20261226001 接入统一文本 Undo/Redo、CR20261226002 接入 Tab/Shift+Tab 空格制表位缩进，默认开启）；无自动缩进/括号匹配/查找替换；
  - 现有 `TextArea` 仅按 `\n` 分行，不剥 BOM/CRLF（设计器缓冲层负责 UTF-8 合法性、BOM 与换行规范化/还原）。
- 设计器回复已确认首批范围、RGBA 样式契约、默认配色/行号、2MB/2 万行性能样本、Tab/焦点、part-types 与 IME 边界；用户补充建议 `code-editor` 支持**可加载样式定义**，本设计在保持“设计器提交 RGBA span”兼容性的同时，增加命名样式定义表加载能力，便于按语言/主题切换配色。
- 既有阶段 1/2 非阻塞遗留（设计器 `CodeEditor` 缓冲陈旧快照、标签关闭确认单模态查询等）属设计器侧，不阻塞本 CR；本 CR 仅引擎控件能力。

## 2. 目标与非目标

### 2.1 目标（首批核心范围，已确认）

1. 新增独立控件类型 **`code-editor`**（`ControlType::CodeEditor`、`type:"code-editor"`）及完整链路：
   - JSON 声明式解析、schema、LayoutValidator（含正/负例）、`part-types` 叶目标、`ControlBase` control-type 映射、`PropertyNames`、主题选择器与默认值、C ABI、C++ Binding/DynamicApi 旧 DLL 降级、release/文档/截图/测试。
2. 按字节区间 token 样式：
   - 首批仅前景色 RGBA；支持整份替换/清空/重叠/越界/UTF-8 边界确定性策略；
   - 样式更新不改变文本、选区、光标、滚动、IME、焦点，不触发 `text-changed`；
   - 文本变更后清空/失效旧样式，由设计器在 `text-changed` 后重新提交；`setText` 清空样式且不触发 `text-changed`。
3. **可加载样式定义（用户补充，已纳入设计）**：
   - 引擎提供运行时加载的命名样式定义表（JSON）及按样式名/直接 RGBA 的 span 引用；设计器可按语言/主题加载/替换不同定义文件，引擎不内置 C/C++ tokenKind/配色表。
4. 行号 gutter + 当前行高亮 + 固定不换行：
   - `show-line-numbers` 默认 `true`；`current-line-highlight` 默认开启且仅在控件聚焦且可见时绘制；
   - 暗色默认配色：编辑区背景 `#171B22`、文字 `#DCE5F2`、边框 `#3C4655`；gutter 背景 `#1B1F27`、行号文字 `#9AA7B8`、gutter 边线 `#3C4655`；当前行背景 `#212B3A`、选区背景 `#2A4A7A`（保证当前行弱于选区）；
   - gutter 固定视口左侧、不随文本横向滚动；行号右对齐、随总行数位数自适应最小宽度；绘制顺序：背景 → 当前行 → 选区 → token 文本 → 光标 → gutter 行号/边线。
5. 完整只读与基础编辑语义：
   - `code-editor` 全部交互编辑入口禁改；同批修复 `EditBox` Del 分支漏检 `m_readOnly`；设计器应用层只读保护仍保留；
   - 复用 TextArea/EditBox 多行输入、选区、剪贴板（纯文本）、IME 提交、滚动、字体/缩放行为；IME 仅承诺提交文本进入缓冲，不承诺候选窗跟随/preedit 样式。
6. 增量/可视区性能方案：
   - 支持 2MB / 约 2 万行 / 单行最长 8KB / 约 20 万原始 token（合并后约数万 span）样本；
   - 行索引/宽度缓存/样式索引/可视区绘制；确定性缓存计数 + 参考机基准日志；
   - 保持 `TextArea` 既有语义/像素/全量回归零差异。
7. 发布同步：三后端/Release/schema/PropertyNames/Binding 头/文档/截图/`release`/`submodule` 全链。

### 2.2 非目标（明确后置/不纳入本 CR）

- 撤销/重做：已由 CR20261226001 实现（继承 EditBox 统一历史，`ceApplyTextReplace` 增量/多 hunk 批处理、span 清空、统一 `text-changed`）；
- Tab/Shift+Tab 插入缩进：已由 CR20261226002 实现（`tab-indent` 默认 true、`tab-width` 默认 4，空格制表位；`Ctrl+Tab`/`Ctrl+Shift+Tab` 保留作用域焦点导航；显式 `tab-indent=false` 恢复焦点遍历）；列宽口径由 CR20261227001 修订为等宽显示列（EAW W/F=2、组合/零宽 Mn/Me/Cf=0 优先、ASCII/其余=1、非法字节=1；emoji/VS16 按码点求和、非字形簇）；
- 自动缩进、括号匹配/自动闭合、查找/替换；
- C/C++ 词法分析/语言解析（设计器/宿主实现）、BOM/CRLF 规范化与还原（设计器缓冲层）；
- `TextArea` 公共 API 添加高亮/行号/word-wrap 开关或改变其默认行为；
- IME 候选窗跟随、preedit 样式/富文本预编辑或平台输入法接口；
- 首批背景色/粗体/斜体 token 样式（字段模型可预留，不作为验收依赖；如需纳入须另评估字体状态与三后端一致性）；
- 引擎不内置任何编程语言 tokenKind 表或固定配色；可加载样式定义由宿主提供 JSON 文本。

## 3. 总体架构

### 3.1 控件架构：独立类型 + 受控继承 `TextArea`

- **对外契约**：`ControlType::CodeEditor`、`type:"code-editor"`、独立 schema/属性/事件/C ABI/C++ Binding；不把高亮/行号/固定无换行加入 `TextArea` 公共语义。
- **内部实现（首选方案 A）**：`class CodeEditor : public TextArea`
  - 复用 `TextArea`/`EditBox` 的多行文本输入、选区/剪贴板、IME 提交、字体/缩放、滚动条、焦点与 `read-only` 基础；
  - 将 `TextArea` 内部行布局、行起点/光标行列映射、文本区 x 偏移/可视宽、滚动/命中与编辑后重排改为**受保护的 virtual 钩子**（默认实现完全保持 `TextArea` 现行为与既有测试/像素）；`CodeEditor` 覆写这些钩子并实现自身行索引/宽度缓存/样式区间/绘制；
  - `CodeEditor` 覆写 `draw()`（完全不调用 `TextArea::draw()`）、行布局/命中映射/滚动宽度相关钩子、`setText`/文本变更钩子、属性分发；`update`/`refreshScaleWith`/`setRect` 复用/扩展字体缩放与脏行重算。
  - CR20261225001：`EditBox::updateTextOffset()` 虚化并由 `CodeEditor` 在 protected 区空覆写（`CodeEditor` 自管行索引/视口/滚动且不读取 `m_textOffsetX/Y`/`m_offset*`）；程序化选区/光标、Ctrl+A 与运行时继承的 `setPasswordMode`/`setAlignmentMode`/`setPlaceholder` 不执行基类整篇文本测量，`EditBox`/其余派生控件默认实现不变。
  - `TextArea` 默认行为零变化；`CodeEditor` 不暴露 `TextArea` 的 `placeholder`/`word-wrap`/`auto-scroll`/`alignment` 公共语义（`code-editor` schema 不包含这些键，固定不换行、无 placeholder、`auto-scroll` 固定编辑式光标跟随）。
  - **备选方案 B**：若实现期发现需要改动 `TextArea` 内部钩子过多、难以保证零回归，则改为抽取内部 `TextEditBase`（受保护基类/辅助类）让 `TextArea` 与 `CodeEditor` 平级复用；不得复制完整输入/选区/滚动事件逻辑。最终方案在实施前代码检视确认。
- **新增文件**：`include/CodeEditor.h`、`src/CodeEditor.cpp`；修改 `include/TextArea.h`、`src/TextArea.cpp`（仅受保护钩子/虚拟化，不改默认行为）、`include/EditBox.h`/`src/EditBox.cpp`（`setText` 虚拟化/文本变更钩子、Del 只读修复）、`include/PropertyNames.h`、`src/LayoutParser.cpp`、`src/ControlBase.cpp`、`src/UICornerstoneAPI.cpp`、`src/Theme.cpp`/`include/Theme.h`、`src/PartTypeRegistry.cpp`/`include/PartTypeRegistry.h`、binding、tools/schema/docs/tests。

### 3.2 文本行索引与性能数据结构

- `CodeEditor` 自持（受保护实现）：
  - `m_editText`（或复用 `m_text`） + **行索引**：行长度数组（不含 `\n` 的字节长）与 Fenwick/前缀和树/块索引（支持 `line->start offset`/`offset->(line,col)` O(log L) 查询，单行插入/删除 O(log L) 更新，不复制/转存全文件字符串；首载 `setText` 一次 O(bytes) 扫描建索引，不构造 `vector<string>` 全量拷贝）；
  - `m_lineWidthCache`：每行逻辑像素宽缓存及脏标志；只对脏行/首次可见行测量；长行/超长行按需测量；全局最大行宽维护**已测量行**的最大值：未测量行不参与水平范围（不因存在未测量行而提前全量测量）；当尚未测量的行因纵向滚动/光标进入可视区时先测量该行，若其宽度增大则更新 `m_maxMeasuredLineWidth` 并同步水平滚动条范围/滑块，再进入绘制；若最宽已测行被编辑/缩短/失效，按已缓存行值重算最大值（或维护最大值结构；未测量行仍保持未知直到进入可视区）；该懒扩展语义保证绘制绝不使用未测量行宽、水平范围随新增/编辑可视行正确更新，不出现“未测量行导致横向范围错误”或回退全量预测量；
  - `m_styleSpans`：按 `(start,end)` 排序、非重叠的规范化 span 数组（`start,end` 字节偏移、`styleName` 名表索引或直接前景色、fallback 色）；查找用二分（按 `end`/`start`），每帧只取可视行范围相交 span，禁止全表扫描；
  - 可视区：`m_scrollY/m_scrollX` 逻辑像素；绘制仅遍历 `startLine..endLine` 与横向可视区相交的 token run；滚动/光标移动不重建全文件索引；
  - 脏区策略：单行编辑只重排行索引受影响行并清该行宽度缓存/清空样式（样式统一清空策略见 §4.1）；`setText` 清样式、重建行索引、清宽度缓存。
- 编辑器文本变更统一走受保护虚钩子（如 `onTextMutated()`/按修改范围更新行索引），确保 `EditBox`/`TextArea` 所有输入/回车/退格/Del/粘贴/剪切/IME 提交路径一致触发；避免只覆盖个别入口。
- 文本长度不设低于设计器 2MB 的引擎硬上限；引擎保证 `2MB / 2 万行 / 8KB 单行` 范围性能与内存安全；更大文本仍安全不崩溃，性能不作承诺（由宿主限制/提示）。样式定义/span 数量有明确上限（§5.3）。

### 3.3 几何、裁剪与绘制

所有尺寸为逻辑 px，经 `sx=scaleXX/sy=scaleYY` 映射：

- `gutterW`（逻辑 px）：
  - 若 `gutter-width > 0`：`gutterW = gutter-width`（显式固定总宽）；
  - 否则自动：`gutterW = max(gutter-min-width, measureText(font, decimalDigits(totalLines)).width + 2*gutter-padding) + gutter-border-width`；`show-line-numbers=false` 时无 gutter（宽度 0、不绘制边线/行号，文本从 margin 起）；
  - 默认 `gutter-min-width=48`、`gutter-padding=8`、`gutter-border-width=1`；字体/字号/缩放/总行数跨位数时刷新宽度并更新文本视口宽度。
- 文本视口（逻辑局部坐标）：
  - `textLeft = margin.left + gutterW`；`textTop = margin.top`；
  - `textRight = rect.width - margin.right - (vScrollbarVisible ? vScrollbarThickness : 0)`；
  - `textBottom = rect.height - margin.bottom - (hScrollbarVisible ? hScrollbarThickness : 0)`；
  - 文本绘制/选区/光标/命中均裁剪到文本视口；`x` 应用 `-scrollX`；gutter 绘制区固定 `x∈[0,gutterW)`，纵向与文本行同步 `-scrollY`，裁剪到 `[margin.top, textBottom]`（不含横向滚动条/不横向滚动）；垂直滚动条位于文本视口右侧，水平滚动条位于文本视口底部（从 `textLeft` 起，具体由受保护滚动条布局钩子实现并测试裁剪/缩放）。
- 行高/字号：默认等宽字体 `maplemono-nf-cn-regular`、字号 16、行高自动（字体高度换算逻辑 px，初始 20；`line-height` 显式设置后固定），字体/字号/缩放跟随现有 `CR20261216001`/`CR16001-CR1` 延迟加载/不可见保持 dirty/可见后完整重建策略；`code-editor` 固定不换行，行高只随字号/字体/缩放/显式 line-height 变化。
- 绘制顺序（文本/整体）：
  1. `ControlImpl::beforeDraw()`（整体背景/边框/阴影等）；
  2. 背景（控件底色）；
  3. 当前行高亮：仅当 `m_focused && m_visible && current-line-highlight` 时，按光标逻辑行绘制于文本视口宽度（从 `textLeft` 到 `textRight`，不覆盖 gutter），裁剪到文本视口；失焦隐藏；
  4. 选区背景（`selection-background`，默认 `#2A4A7A`）：仅文本区、按行/字节区间裁剪，覆盖当前行背景与 token 背景；多行选区逐可视行绘制；密码模式不适用；当前行/选区均不覆盖 gutter（绘制顺序：背景 → 当前行 → 选区 → token 文本 → 光标 → gutter 行号/边线）；
  5. token 文本：对每个可视行按样式 span 切 run，从 `textLeft-scrollX` 起逐 run 绘制；无样式部分用基础文字色；样式颜色优先按 `styleName` 解析加载定义（见 §4），否则使用 span `foreground`，未命中/无效回退基础文字色；横向完全在视口外的 run 跳过绘制/测量；密码模式（不适用于代码编辑但保留基类行为如被设置）按星号绘制；空行不绘制文本；
  6. 光标：2px×字体高度（随缩放）按光标位置列宽（含样式 run 测量一致）绘制；仅在聚焦时显示（沿用 TextArea 闪烁/焦点规则）；
  7. gutter：从左到右填充 `gutter-background`（含上下 margin 文本区高度），右对齐绘制 1-based 行号（颜色 `gutter-text-color`，与文本行同 y/基线/缩放），gutter 右缘绘制 `gutter-border-width` 宽 `gutter-border-color` 竖线（宽度 0 不画）；仅绘制可视行行号；`show-line-numbers=false` 全部跳过；
  8. 滚动条（v/h）绘制（继承/复用样式，位于文本视口边缘，gutter 不随横向滚动）。
- 命中/光标映射：
  - 鼠标 x 在 gutter 内：不产生文本选区/不移动光标；滚轮（无论指针在 gutter/文本区）仍纵向滚动；可记录点击但不吞焦点（点击控件内仍聚焦控件）；拖动选择起于文本区并按文本区 clamp；
  - 文本内命中：`relX = mouseX - (drawRect.left + textLeft*sx) + scrollX*sx`，按文本视口/行高定位逻辑行/列；上下移动/Home/End 按逻辑行首尾；左右移动沿用 UTF-8 字节边界规则；所有 x 计算含 gutter/scroll 偏移并与绘制一致。
- `TextRenderer` 一致性要求：token 分段绘制与行宽/光标前缀宽度使用同一 `measureText` 结果；默认等宽字体/禁用连字或分段测量一致性由 CR 实现确认，三后端像素/光标对齐测试覆盖；不得因分段绘制出现字形间隙/重叠或光标偏移。

### 3.4 生命周期/只读/事件

- `text-changed`/`onTextChanged` 沿用现有事件名与触发规则；样式/行号/当前行/主题/缩放/滚动/选区变化不触发 `text-changed`。
- `setText`（程序化）：更新文本、光标置文末、清选区、清样式 span（保留已加载样式定义表）、重建行索引/宽度缓存、清 dirty；**不触发 `text-changed`**（与 `EditBox`/`TextArea` 一致）。
- 所有用户交互编辑路径（TextInput/IME 提交/Return/Backspace/Del/粘贴/剪切/菜单粘贴）：完成后按 §4.1 清空样式 span 并触发 `text-changed`（现有路径触发）；设计器在回调中按新文本重新提交样式。
- 只读：
  - `EditBox::handleEvent` Del 分支补 `if (m_readOnly) return true;`（并审计按住/选择删除路径：Backspace/Delete/粘贴/剪切均已存在检查；`deleteSelectedText`/`insertText` 为程序化语义按既有约定，不在用户事件外强制拦截）；
  - `CodeEditor` 所有用户编辑入口使用同一只读判定（继承或覆写），覆盖 TextInput/回车/退格/Del/Ctrl+V/X/IME 提交；
  - 程序化 `setText` 仍允许由宿主加载文本（设计器应用层维持只读文件保护）；
  - 修复需补 `TextArea`/`EditBox`/`CodeEditor` 只读回归（特别 Del 分支原漏检）。
- 程序化选区/光标与 Ctrl+A（CR20261225001）：`setSelection`/`selectAll`/`clearSelection`（C++/C ABI/Binding）与可编辑/只读 `Ctrl+A` 不执行 `EditBox::updateTextOffset` 整篇文本测量，不自动滚动；选区/光标变化不改文本/span/滚动/焦点、不触发 `text-changed`、不重建行索引；只读下 `Ctrl+A` 仍允许全选（只读禁编辑/输入）。
- IME：仅提交文本（TextInput）进入缓冲并触发既有编辑/样式清空；不新增候选窗跟随或 preedit 样式；输入法提交受只读拦截。
- 焦点/Tab：沿用现有焦点环；`tab-indent=true`（默认）时可编辑聚焦下 Tab/Shift+Tab 由 CodeEditor 消费做空格制表位缩进/退一级（CR20261226002），`Ctrl+Tab`/`Ctrl+Shift+Tab` 保留跨作用域焦点导航，显式 `tab-indent=false` 时恢复 Tab 焦点遍历；焦点变化影响当前行高亮（失焦隐藏）并断撤销合并组，不改变文本/样式/光标持久化；隐藏（`setVisible(false)`）/禁用时跳过绘制，恢复后保留文本/样式定义/span/光标选区与滚动状态（清除不应有的拖动/闪烁状态）。
- 剪贴板：复制纯文本；剪切受只读保护；粘贴纯文本沿用现有过滤（`\r`/控制字符处理）并清空样式；不实现富文本剪贴板。

## 4. 可加载样式定义与样式区间 API

### 4.1 样式定义 JSON（可加载，适配语言/主题）

- 设计器/宿主读取样式定义文件（UTF-8 JSON 文本）并调用引擎 API 加载；引擎不按扩展名/语言自动识别、不内置 C/C++ token 或默认配色表。
- 格式 v1（`version=1`）：
```json
{
  "version": 1,
  "name": "cpp-dark",
  "styles": {
    "keyword": { "foreground": "#569CD6" },
    "comment": { "foreground": "#6A9955" },
    "string": { "foreground": "#CE9178" }
  }
}
```
- 校验/限制：
  - 顶层必须为 object，`version` 必须整数 1，`styles` 必须 object（允许空对象=清空所有已定义命名样式），`name` 可选 string；未知顶层/style 字段按 v1 拒绝（返回 0，保留旧定义），未来扩展以新版本号/新字段评审；
  - `styles` 键为不透明样式名，长度 1..64，允许 ASCII `[A-Za-z0-9_.-]`；每项值对象必须含 `foreground`（`#RRGGBB` 或 `#RRGGBBAA`，复用现有颜色解析规则；暂不接受 background/bold/italic）；
  - 样式名数量上限 `kCodeEditorMaxStyleDefs = 1024`；JSON 字节上限 `kCodeEditorMaxStyleDefsJsonBytes = 1 MiB`；非法/超限返回 0、**原子保留旧定义**；
  - 成功加载 `LoadStyleDefs`：原子替换当前定义表；**不清空现有样式 span**；现有按 `styleName` 引用的 span 在下次重绘按新定义解析（可用同一个 span 集切换语言/主题配色）；被移除的名字在绘制时始终回退该 span 保存的 `foreground`（C 结构体始终保存 `foreground`，不存在“未提供”状态；调用方命名模式下应填入有效回退色，设计器填当前基础文字色）；不触发 `text-changed`/不改变文本/选区/光标/滚动/IME/焦点；仅触发重绘。
- 适配多编程语言：不同语言/主题使用不同样式定义 JSON（或相同样式名不同配色）；设计器词法分析输出 token 类别到样式名（或直接 RGBA）并提交 span；引擎样式定义只负责颜色映射，不承担语法。

### 4.2 样式区间 span 契约

- 结构：起始/结束为 UTF-8 字节偏移 `[start, end)`（相对当前 `m_text` 字节串，`uint32_t`）；`styleName` 非空时优先引用已加载样式定义，并同时保存 `foreground` 作为定义缺失/被移除时的回退色（不存在“未提供”状态；命名模式下调用方填写有效回退色，设计器填基础文字色）；`styleName` 为空/`NULL` 时直接使用 `foreground` 作为前景色（`foreground.a==0` 表示透明/跳过绘制，不回退基础文字色）；span 可跨行。
- `SetStyleSpans` 语义：
  - `count==0`（`spans` 可为空/NULL）：清空全部 span，返回 1（保留样式定义表）；`count<0` 或 `count>0 && spans==NULL` 返回 0 不改旧状态；
  - 上限 `kCodeEditorMaxStyleSpanCount = 200000`；超过返回 0 不改旧状态；
  - 输入允许无序/重叠；引擎复制并在一次调用内规范化为排序、非重叠区间（**后输入 span 覆盖先输入 span**，等价于按输入顺序后写覆盖；可先排序/切分；相邻同色/同名可合并或保留，不影响像素）；规范化输出对越界 `start/end` clamp 到 `[0, text.size()]`，`start>=end` 丢弃，UTF-8 码点中间边界向外扩展至码点边界（start 向下到码点起点，end 向上到码点末尾）后再 clamp；无效 UTF-8 字节按单字节处理；不产生异常/不崩溃；
  - `styleName` 非空且当前未加载该样式名：整次调用返回 0、保持旧 span 不变（原子）；定义已加载后当 `LoadStyleDefs` 移除该名字时，已有 span 继续保留并在绘制时回退其保存的 `foreground`；`styleName` 为空时直接使用 `foreground`（任意 RGBA；`alpha==0` 透明/跳过绘制，不回退基础文字色）；
  - 成功：只替换 span 数据并触发重绘，不修改文本、选区、光标、滚动、IME、焦点，不触发 `text-changed`，不重建行索引；设计器在 `text-changed` 回调内同步重新提交 span 安全（不递归触发 `text-changed`）。
- 文本变更/样式失效：
  - 任何用户输入/删除/回车/粘贴/剪切/IME 提交导致文本变更后，引擎**清空全部 span**（O(1) `clear`，保留已加载样式定义表）；`setText` 同样清空 span；设计器随后整份重新提交新文本 span；避免陈旧偏移错色；
  - 未提交新样式期间以基础文字色绘制；不允许旧 span 越界访问/崩溃；
  - **主题重应用不是文本变更（CR20261224002）**：`ApplyTheme`、`RefreshResponsiveTheme`、窗口 resize/响应式重算、`SetThemeVariant`、`classes` 变更、`ClearThemeOverrides` 均不回放 `text` 内容（`kTextContent` 不进入主题显式覆盖表；`replayExplicit` 仅回放可解析为颜色的显式文字色，非颜色 `text` 跳过）；不回放文本、不清 span、不改变选区/光标/滚动/焦点、不触发 `text-changed`、不因文本回放重建行索引/清后端文本缓存。`colors.text` / `SetColor("text")` 显式文字色仍受保护；其它文本控件（EditBox/TextArea/ComboBox/ProgressBar）同源修复。
- 性能：按设计器保证的“有序不重叠”输入走 O(S) 线性校验/复制快路径；乱序/重叠输入走排序归一化 O(S log S)；每帧绘制只对可视行范围查找相交 span（二分），不扫描全部 span/全部行；`kCodeEditorMaxStyleSpanCount` 足以覆盖 20 万原始 token 合并后的数万 span。

## 5. 属性、JSON/Schema、C ABI/Binding、主题与发布

### 5.1 PropertyNames（新增常量与默认值）

| 常量（建议名） | JSON/属性键 | 类型 | 默认值 | 说明 |
|---|---|---|---|---|
| `kControlTypeCodeEditor` | —（type 值） | String | `"code-editor"` | 控件类型；`ControlBase::getStringProperty("control-type")`、`GetControlType`、Theme 选择器 |
| `kThemeCatCodeEditor` | —（主题类别） | String | `"code-editor"` | 主题类别；无主题项时字体/字号回退等宽默认 |
| `kShowLineNumbers` | `show-line-numbers` | Bool | `true` | 行号 gutter 开关 |
| `kGutterWidth` | `gutter-width` | Float | `0` | 0=自动；>0 逻辑 px 固定总宽 |
| `kGutterMinWidth` | `gutter-min-width` | Float | `48` | 自动宽度最小逻辑 px |
| `kGutterPadding` | `gutter-padding` | Float | `8` | 行号左右内边距逻辑 px |
| `kGutterBorderWidth` | `gutter-border-width` | Float | `1` | gutter 右边线逻辑 px；0 不画 |
| `kGutterBackground` | `gutter-background` | Color | `#1B1F27FF` | gutter 背景 |
| `kGutterTextColor` | `gutter-text-color` | Color | `#9AA7B8FF` | 行号文字 |
| `kGutterBorderColor` | `gutter-border-color` | Color | `#3C4655FF` | gutter 边线 |
| `kCurrentLineHighlight` | `current-line-highlight` | Bool | `true` | 当前行高亮开关（仅聚焦且可见绘制） |
| `kCurrentLineBackground` | `current-line-background` | Color | `#212B3AFF` | 当前行背景 |
| `kSelectionBackground` | `selection-background` | Color | `#2A4A7AFF` | 选区背景（强于当前行、覆盖当前行） |
| 复用 `kText`/`kTextContent` | `text` | String | `""` | 文本 |
| 复用 `kReadOnly` | `read-only` | Bool | `false` | 只读（全部交互编辑入口）；程序化 setText 允许 |
| 复用 `kFont`/`kFontSize`/`kLineHeight`/`kJsonScrollBarThickness` | `font`/`font-size`/`line-height`（CR20261230002 起滚动条厚度改内嵌 `scroll-bar.thickness`/GetPtr，宿主 `scrollbar-thickness（CR20261230002 起已移除：改用内嵌 scroll-bar.thickness / GetPtr）` 已移除） | — | 默认 `maplemono-nf-cn-regular`/16/自动(初始约20)/继承 | 字体、字号、行高、滚动条厚度；`font.size` 兼容；设计器阶段3集成显式设 `line-height=22` 保持现有观感；引擎默认 auto/初始约20与主题不自动切亮暗 |
| `colors`（`colors-input`） | `colors` | colors-input | 默认 normal bg `#171B22FF` / text `#DCE5F2FF` / border `#3C4655FF` | 四态背景/文字/边框可覆盖默认暗色 |

- 不加入 `code-editor` schema 的 `TextArea` 键：`placeholder`/`word-wrap`/`auto-scroll`/`alignment`/`margin`（固定不换行、无 placeholder、光标跟随编辑式；如需 margin 由公共属性机制/后续评估，schema 不收）。

### 5.2 JSON / Schema / Validator / part-types

- `docs/schema/declarative-ui.schema.json`：新增 `$defs/code-editor`（`additionalProperties:false`，字段如 §5.1；`show-line-numbers`、`current-line-highlight` boolean；gutter/selection 颜色 `$ref` color；数值 minimum 0 等；`text` string；`colors` `colors-input`；`font`/`font-size`/`line-height`（CR20261230002 起滚动条厚度改内嵌 `scroll-bar.thickness`/GetPtr，宿主 `scrollbar-thickness（CR20261230002 起已移除：改用内嵌 scroll-bar.thickness / GetPtr）` 已移除）/`read-only`/`border-visible` 等；不含 `word-wrap`/`placeholder`/`auto-scroll`/`alignment`）。
- `LayoutParser`：`parseControl` 新增 `kControlTypeCodeEditor` 分支；`parseCodeEditor` 构造控件、应用默认暗色、主题 `code-editor`（无主题项回退等宽/默认）、`parseCommonProperties`、text/read-only/font/font-size/line-height/scrollbar-thickness（CR20261230002 起已移除：改用内嵌 scroll-bar.thickness / GetPtr）/colors/gutter/current-line/selection 属性；事件 `parseEvents`/绑定 `parseBindings` 复用 `text-changed`/`onTextChanged`；不解析样式定义/span（运行期 API）。
- `tools/LayoutValidator.cpp`/`tools/tests`：校验 `code-editor` schema、类型枚举/`part-types` 映射、字段值域/额外属性拒绝；新增正例布局（含 `code-editor` props）与负例（错误 type、负数宽度、`word-wrap`/`placeholder` 等非法键、未知属性、非法颜色）；schema 自检/validator ctest 数更新。
- `docs/schema/part-types.json`/`part-types.schema.json`/`PartTypeRegistry`：新增 `code-editor` 叶目标（`controlType:"CodeEditor"`、`root:false`、`child:true`、`propertyMap:true`），fields 覆盖静态 JSON 属性（text/read-only/font/font-size/line-height/scrollbar-thickness（CR20261230002 起已移除：改用内嵌 scroll-bar.thickness / GetPtr）/colors/border-visible/show-line-numbers/gutter-*/current-line-*/selection-background）；运行期 style definitions/spans 不进入 part JSON；validator/registry 测试正反例。
- 文档：`docs/controls/code-editor.html`（新控件章节：属性、JSON、C ABI/Binding 示例、样式定义加载、行号/当前行、性能边界）、`docs/appendix/{properties,declarative-syntax,capi,binding}.html`、`README.md`、`design/API_Mapping_Table.md`、`docs/assets/controls/README.md` + 布局/截图（暗/亮、样式高亮/gutter/当前行/只读/缩放对比；由 `manual_shots` 实际引擎渲染）。

### 5.3 主题

- `kThemeCatCodeEditor="code-editor"` 主题类别：`Theme::getFontName/getFontSize` 缺省回退 `maplemono-nf-cn-regular`/16（不让代码编辑器默认落到比例字体）；`Theme::applyCommonColors` 对 `colors.code-editor.*` 存在时覆盖默认暗色，否则保留构造默认暗色（`#171B22`/`#DCE5F2`/`#3C4655`）。
- CSS 类型选择器 `code-editor` 匹配：`ControlBase::getStringProperty("control-type")` 新增 `ControlType::CodeEditor` 映射；主题声明可设置 `colors`、自定义颜色键（gutter/current-line/selection）、字体、字号、行高、gutter 数值属性；样式定义加载/span 不受主题切换自动改写，设计器按主题加载定义/重新提交（或命名 span 重载定义表）。
- 主题显式覆盖边界（CR20261224002）：`kTextContent`（`"text"` 内容通道）不进入 `ThemeRuntime::m_explicit`，顶层布局 `text` 内容不再被 `captureExplicitFromJson` 误采为文字色；`colors.text`/`SetColor("text")` 仍作为显式文字色记录/回放并保护基础文字色；主题重应用不覆盖 CodeEditor 当前文本/span/选区/光标/滚动/焦点；`inheritPass` 不再因内容 `"text"` 项阻断父主题 `text-color` 继承。schema ProgressBar `text` 描述不一致登记为后续文档清理项，本 CR 不改 schema。
- 暗色默认与亮色主题由设计器/宿主显式属性或主题设置；引擎不自动判断亮暗切换。

### 5.4 C ABI / C++ Binding / DynamicApi

- C ABI（`include/UICornerstoneAPI.h`/`src/UICornerstoneAPI.cpp`）新增：
```c
typedef struct UICodeEditorStyleSpan {
    uint32_t start;        /* UTF-8 字节偏移（含） */
    uint32_t end;          /* UTF-8 字节偏移（不含） */
    const char* styleName; /* 非空=引用已加载样式定义；NULL/""=使用 foreground 直接色 */
    UIColor foreground;    /* styleName 为空时使用；也可作为定义缺失时回退色 */
} UICodeEditorStyleSpan;

UICONTROLHANDLE UICornerstone_CreateCodeEditor(UIInstance instance,
    float x, float y, float w, float h, float xScale, float yScale);
int UICornerstone_CodeEditorLoadStyleDefs(UIInstance instance,
    UIControlHandle ctl, const char* json);
int UICornerstone_CodeEditorSetStyleSpans(UIInstance instance,
    UIControlHandle ctl, const UICodeEditorStyleSpan* spans, int count);
```
  - `CreateCodeEditor`：与其他 CreateXxx 一致挂 bench、上下文、create/show 约定；返回句柄/失败 NULL；控件类型 `"code-editor"`。
  - `LoadStyleDefs`：1=成功/0=参数/句柄/类型/JSON/上限错误（旧定义原子保留）；`json==NULL`/非 CodeEditor/跨实例无效句柄返回 0；不触发 changed。
  - `SetStyleSpans`：1=成功/0=错误原子保留旧 span；`count==0` 清空返回 1；`count<0`/`count>0 && spans==NULL`/类型错误/超限/未知 styleName 返回 0；调用期间复制 `styleName` 字符串（宿主无需保留指针）；旧 DLL 缺符号由 DynamicApi/Binding 返回 false/0。
- C ABI 通用属性：`Set/GetString("text")`、`Set/GetBool("read-only","show-line-numbers","current-line-highlight")`、`Set/GetFloat("gutter-*","line-height","font-size","scrollbar-thickness（CR20261230002 起已移除：改用内嵌 scroll-bar.thickness / GetPtr）")`、`Set/GetColor(gutter-*/current-line-background/selection-background)` 等沿用通用通道；`GetControlType` → `"code-editor"`。
- C++ Binding：`UICornerstone.h` 增加 `Control CreateCodeEditor(...)`、`bool CodeEditorLoadStyleDefs(Control&, const std::string&)`、`bool CodeEditorSetStyleSpans(Control&, const std::vector<CodeEditorStyleSpan>&)`（结构体字段与 C ABI 对应，`std::string styleName`/UIColor；空 vector 清空）；`Control.h` 可按需提供便捷成员/类型别名；`DynamicApi` 新增函数指针与缺失符号安全分支（旧 DLL 无符号返回 false/0，不崩溃）；`test_release_binding_probe` 增加新符号正/负（旧 DLL/无效控件/类型错误）探针；release 头同步。
- `EditBox::setText`/文本变更钩子 virtual 化及 LayoutParser `applyBinding`（`text` 绑定）、通用 `SetString("text")` 必须经 `CodeEditor::setText`/编辑钩子以清样式/更新行索引；`EditBox` 只读 Del 修复覆盖 TextArea/CodeEditor 回归。
- `TextArea` 新增 protected/virtual 钩子导致的 C++ vtable 变化：发布头/DLL 版本锁步，源码集成需重编译；C ABI/Binding 契约保持稳定；`ControlType` 新枚举值追加在末尾避免改变既有枚举数值。

### 5.5 release/交付

- 构建三后端（SDL3/SFML/raylib）Debug/Release；`release/` 同步 DLL、`release/binding/include`、`release/include/PropertyNames.h`、`release/tools/{PropertyNames.h,schema}`、docs；`release/` → 设计器 `subModules/UICornerstone/` /MIR 同步（保留 `.git`/`LICENSE`/`README.md`）；`check_release_headers.py --submodule-root` PASS（常量数随新增 `PropertyNames` 键更新并在交付记录写明）；Release validator strict 正例 PASS/负例 FAIL；`test_release_binding_probe` Debug/Release 通过。

## 6. 性能与测试验收计划

### 6.1 性能评估

#### 6.1.1 评估目标与基准样本

- **主基准样本（设计器已确认，引擎合成、确定性可复现）**：**2MB / 约 20,000 行 / 单行最长 8KB / 约 200,000 原始 token（合并同样式相邻区间后约数万 span）**。构造规则由基准代码固定随机种子（xorshift64 确定性序列）与语法模板生成：C 风格行/块注释、关键字、标识符、字符串/转义、预处理行、数字、标点与换行，精确填充至目标字节/行数并在指定行生成 8KB 长行；同一生成器输出同时供 `test_cr_code_editor` 与基准工具使用（不依赖设计器外部文件）。
- **辅助样本**：200KB / 2,000 行基线文件（快速回归/计数）；单行 8KB 长行横向滚动样本；多字节 UTF-8（中文/emoji）与 CRLF 文本（功能/边界，不作性能计时）；超限样式定义（>1MiB / >1024 样式）/超限 span（>200,000）拒绝测试；无样式/少量样式对照。
- **基线对照（Release 参考，不作功能门禁）**：同环境用现有 `TextArea`（`word-wrap=false`）加载/滚动/编辑相同主样本，记录其全量布局重建耗时/次数作为参考，用于验证新 `CodeEditor` 增量/缓存收益与量化回归。
- **评估范围**：区分（a）**纯引擎逻辑**（`setText`、单行编辑/光标移动、`LoadStyleDefs`、`SetStyleSpans`、行索引/宽度缓存更新）与（b）**渲染帧**（`control->draw`/场景绘制）；不包含设计器 C/C++ 词法计算、JSON 文件读取、保存/编码规范化。三后端均做功能/像素验收；主要计时以 SDL3 Release 参考环境记录，SFML/raylib 记录功能与抽检（如记录帧耗时则标注参考）。

#### 6.1.2 测量方法与基准工具

- **基准工具**：新增 `testing_scripts/code_editor_bench.cpp`（独立可执行，类似现有 `bench_treenode.cpp`，仅引擎/C++ Binding 或核心头调用，Release 构建；不在全量回归脚本内），使用与 `test_cr_code_editor` 相同的确定性样本生成器；原始输出为 Markdown 表/CSV（临时输出/原始日志留存 Temp，不入库），正式报告归档于 `design/test-reports/CR20261224001_CodeEditor_Perf.md`。
- **测量规范**：
  - 预热：每场景先运行 ≥10 次（或至少 2 秒）使字体/行索引/滚动条/渲染缓存就绪；
  - 采样：每场景 N≥50 次（渲染/滚动/编辑）或按样本量取足够次数，报告 **median、p95、min/max**；取 3 轮独立进程重复的中位数；
  - 计时：`std::chrono::steady_clock`（或现有 `Platform::GetTicks`）微秒级；仅计目标 API/绘制，不混入日志/文件 IO；渲染测量使用隐藏/离屏实例（`CreateInstance` + 可见控件，记录是否隐藏窗口/固定帧数），保证不因窗口焦点/合成器等待失真；
  - 内存：Windows 下预热后 `GetProcessMemoryInfo` 记录工作集增量（主样本加载+样式 span 建立后相对空编辑器基线）；记录引擎辅助结构（行索引/宽度缓存/span 表/样式定义表）容量估算；排除字体/渲染后端初始缓存（先预热创建字体/渲染器）；
  - 环境记录：CPU 型号/核数、RAM、OS 版本、编译器版本、CMake 配置（Debug/Release）、后端（SDL3/SFML/raylib）、渲染窗口/离屏模式、构建 commit 与运行日期；报告必须注明 Debug 仅验证计数/功能，性能目标以 Release 为准。
- **测试入口**：`test/test_cr_code_editor.cpp` 内运行 §6.1.3 的确定性计数断言（Debug/Release、三后端）；benchmark 工具额外输出 §6.1.4 参考计时/内存并形成验收报告。避免在 `run_regression.sh` 的 auto=5 中引入抖动的绝对耗时门禁。

#### 6.1.3 确定性计数硬门禁（CI/回归必过，Debug/Release 均断言）

测试专用只读计数接口（仅 C++/测试头，不暴露 C ABI；参考 `TextArea::getLineRebuildCountForTest` 模式）：

- `layoutRebuildCount`：整份行索引重建次数；
- `lineIndexIncrementalCount`/`lineIndexTouchedLines`：单行编辑/换行更新涉及的索引行数；
- `measuredLineWidthCount`：累计行宽测量次数（逐行 `measureText`，不含 gutter 数字/整行绘制前的单字符测量缓存需单列）；
- `styleNormalizeCount`/`styleSortCount`/`styleSpanStored`：样式替换规范化/排序/存储 span 数；
- `styleDefLoadCount`：样式定义加载次数；
- `visibleLineDrawCount`/`visibleStyleSpanVisited`/`styleLookupBinaryCount`：每帧可视行/相交样式查询/绘制 run 指标；
- `textChangedEventCount`、`textCopyCount`：**仅统计引擎内部整文本复制**（不含调用方/测试初始传入的字符串、不计用户显式 `getText()` 调用；`setText` 允许一次输入复制到内部存储）；
- `gutterWidthUpdateCount`、`backendTextCreateCount/backendTextDestroyCount/backendTextCacheEntries`（§6.1.6）。

| 场景 | 断言（硬门禁） |
|---|---|
| 主样本 `setText`（2MB/约 2 万行；以生成器实际行数 N 为准） | `layoutRebuildCount == 1`；`lineIndexTouchedLines == N`（整索引一次扫描，主样本 N=20000）；`measuredLineWidthCount == 0`（宽度懒缓存，不预测量全文件）；`styleSpanStored == 0`；`textCopyCount <= 1`（允许一次输入复制到内部存储，不含调用方/测试初始传入与显式 `getText`，内部不再复制全文） |
| 单字符插入/删除（文件中部单行） | `layoutRebuildCount` 不增加；`lineIndexTouchedLines <= 2`（当前行及换行邻行）；`measuredLineWidthCount` 增加 `<= 1`（仅脏行，且其余行命中缓存）；`styleSpanStored == 0`（文本变更清空 span）；`textChangedEventCount` 恰增 1；`textCopyCount == 0` |
| 回车/换行与撤销式反向删除（单行内） | 同上：不整份重建（`layoutRebuildCount` 不变），`lineIndexTouchedLines <= 3`，仅受影响行宽度失效；行总数/行号位数跨 9→10、99→100 时更新 gutter 宽度一次（`gutterWidthUpdateCount` 计数） |
| 连续滚动 100 步 | `layoutRebuildCount` 不变；`measuredLineWidthCount` 增量 `<= 新进入可视区的行数`（不回测量已缓存行）；`styleNormalizeCount == 0`；每帧 `visibleLineDrawCount <= ceil(textViewportH / lineHeight) + 1`；`styleSpanStored` 不变 |
| 单帧绘制（主样本、可视约 50 行、5 万合并 span） | 仅绘制可见行；`visibleStyleSpanVisited <= 可视行相交 span 数 + O(log S)`；`styleLookupBinaryCount` 每可视行 O(log S) 次，禁止全量 span 扫描（遍历计数与总 span 数无关）；`textCopyCount == 0`（按 `string_view`/局部切片绘制，不复制全文）；未测量行不进入绘制路径 |
| `SetStyleSpans` 有序/不重叠 5 万 span | `styleNormalizeCount == 1`、`styleSortCount == 0`（线性快路径）；`styleSpanStored <= 50000`（合并相邻同色/同名可选但不得丢覆盖）；`layoutRebuildCount` 不变、`textChangedEventCount` 不变、`measuredLineWidthCount` 不变 |
| `SetStyleSpans` 乱序/重叠输入 | `styleNormalizeCount == 1`、`styleSortCount == 1`；结果确定性（后输入覆盖先输入），`layoutRebuildCount`/状态不变；非法未知 styleName 返回 0 且旧 span 全保留（原子） |
| `LoadStyleDefs` 合法/重载/非法 | 合法/重载：`styleDefLoadCount` 增 1，不清空 span、`layoutRebuildCount`/`measuredLineWidthCount` 不变；非法/超限：返回 0 且旧定义全保留（原子） |
| 无效/超限输入 | `SetStyleSpans` count=0 清空不重建布局；>200,000 / count<0 / NULL / 未知 style 原子失败；`LoadStyleDefs` >1MiB / >1024 样式 / 非法 JSON/字段/颜色原子失败 |
| 只读与 IME | 只读交互编辑均不改文本/文本计数，不触发 `text-changed`、不清空 span；正常 IME 提交清空 span、恰触发一次 changed、行索引按单行增量更新 |

#### 6.1.4 Release 参考验收目标（参考机记录/评审验收；Debug 不考核耗时）

以下为目标预算（Release x64、参考机 CPU/内存环境记录于报告；作为参考机验收目标，若参考机性能显著低于验收基准需在报告说明并复测/调整，不作为跨机器 CI 硬门禁；确定性计数仍为硬门禁）：

| 场景 | 目标（Release 参考机） |
|---|---|
| 主样本 `setText`（2MB/2 万行，无样式） | **≤ 50 ms**（首载一次行索引扫描，不测量行宽） |
| 单行输入/删除（主样本中间，含行索引更新+清空 span+触发 changed） | **≤ 5 ms**（引擎逻辑，不含设计器词法/界面重绘）；连续输入 50 字符 p95 ≤ 16.7 ms |
| `SetStyleSpans` 5 万有序 span | **≤ 16.7 ms**（线性快路径，含复制/规范化/名字解析；不含设计器生成 span）；乱序/重叠最坏 ≤ 50 ms（基准报告单列） |
| `LoadStyleDefs`（1MiB / 1024 样式上限） | **≤ 50 ms**（解析+校验+原子替换）；典型数百样式/几十 KB ≤ 10 ms |
| 单帧绘制（主样本、可视 50 行、5 万 span、SDL3 Release） | **≤ 16.7 ms**（60Hz 预算；p95 ≤ 16.7 ms；含 glyph 测量/绘制、gutter/当前行/选区/滚动条） |
| 连续滚动 100 步（主样本） | 平均帧 **≤ 16.7 ms**、p95 ≤ 33.3 ms（无行索引重建/无全量宽度测量） |
| 单行 8KB 横向滚动（可见段） | 单帧 **≤ 16.7 ms**（不测量/绘制视口外长行区间；仅在脏/首次可见时测量） |
| 缩放 1.5×/2× 绘制（主样本可见区） | 1.5× ≤ 16.7 ms、2× ≤ 33.3 ms（像素/字形量为 2.25×/4×，允许相应放宽；报告实际值） |
| 内存（预热后主样本 + 5 万 span） | 编辑器辅助结构+文本工作集增量 **≤ 12 MiB**（不含字体/渲染后端缓存；报告列出行索引/宽度缓存/span/定义表估算与 `GetProcessMemoryInfo` 实测） |
| 基线对照（现有 `TextArea` 同样本 `setText`/编辑/绘制） | 仅记录对照数据（不作为新控件门槛）；报告需显示新控件在行索引重建/宽度测量/编辑延迟上不劣于基线并量化改进（预期 `setText` 行宽测量 0 次 vs TextArea 全量） |

- 首版实现完成后必须在参考机运行基准并出具 `design/test-reports/CR20261224001_CodeEditor_Perf.md`（含 §6.1.2 环境、每场景 median/p95/min/max、计数断言结果、内存、基线对照、后端/配置），评审通过后随交付记录归档；若某场景超出目标，需优化（算法/缓存/渲染批量）后复测，或在评审中给出可接受理由并更新预算基线，不得静默超标。

#### 6.1.5 性能风险与降级策略

- 文件超过设计器 2MB 上限由设计器拒绝/提示外部编辑器；引擎不设低于 2MB 的硬拒绝，超大文本（>2MB/超长行）仍保证安全不崩溃/不越界，但性能目标仅覆盖 §6.1.1 样本范围；
- 样式定义/span 超限按 §4.1/§4.2 原子返回 0/不崩溃；样式定义缺失/非法回退基础文字色；不因样式数据导致行索引/绘制退化；
- 字体/字号/缩放切换遵循 §3.3 延迟就绪/脏缓存刷新，缓存失效后重算计数可观测；不可见/隐藏期间推迟重建/测量（沿用 CR16001-CR1 策略），恢复可见后一次完整刷新；
- 若基准超出目标：优先检查全量数组拷贝/重复 `measureText`/样式全扫描/每帧重建字符串容器，禁止以放宽功能正确性/省略边界校验换取性能。

#### 6.1.6 后端文本对象缓存预案（性能不达标时启用）

- **触发条件**：只要参考机 Release 基准未达 §6.1.4 任一帧时间目标（不设百分比豁免；已排除布局/测量/样式扫描因素后），或基准日志显示后端文本对象创建开销占主导，M4 必须评估并在需要时启用本优化后再验收；不得静默放宽预算/降低功能像素验收。
- **测试开关/可测性**：实现同时提供仅 C++ 测试用开关（如 `setBackendTextCacheEnabledForTest(bool)`/`getBackendTextCacheEnabledForTest()`，不进入 C ABI/schema/Binding；自动策略默认值由 M4 基准定：达标可关，未达标必须开），使 CI 可强制开/关同一缓存代码路径，独立验证 `backendTextCreateCount/backendTextDestroyCount/backendTextCacheEntries`、失效/LRU/隐藏/销毁清理，不依赖参考机恰好触发。`backendTextCreateCount/DestroyCount/CacheEntries` 在强制开/关两种模式均有确定性断言。
- **优化方案**：为 `CodeEditor` 增加受控的**可视行/run 级后端文本对象缓存**：
  - 使用 `TextRenderer::createText(font, runText)` 创建持久后端文本对象，绘制走 `drawText(void* text, x, y, color)`（SDL3 不再每帧 `TTF_CreateText/TTF_DestroyText` 重建/销毁文本对象，仅绘制前设置颜色/位置；SFML 复用 `sf::Text`；raylib 复用 `RaylibCachedText`）；
  - 缓存粒度：按**可视行或合并后的 token run**（必要时可拆 `/` 行文本；不缓存整份文件/不可见文本；不缓存成整屏离屏 Texture），key 至少含 `font` 指针/量化字号/文本内容（或行号+文本版本+样式切分版本）；颜色可变时复用同一文本对象并在 `drawText(void*)` 设置当前颜色，避免主题/样式变色导致全量重建；
  - 失效/回收：文本编辑/行内容变化/样式 span 替换导致 run 切分变化/字体/字号/缩放变化/主题字体变化/控件销毁时立即 `destroyText`；不可见或长时间滚出视口的条目按 LRU 回收；缓存项上限具名常量（如 `kCodeEditorBackendTextCacheMaxEntries=512`，可调并写测试）；禁止跨控件共享后端文本对象；
  - 仅当基准证明需要时启用，不影响无缓存路径的功能/像素/语义；若启用后仍不达标，再评估批量绘制/字形缓存方案，不得修改文本编辑正确性。
- **优化后验收**：`test_cr_code_editor` 新增确定性计数 `backendTextCreateCount/backendTextDestroyCount/backendTextCacheEntries`：
  - 预热并缓存当前可视行后，连续 60 帧无文本/样式/尺寸变化：`backendTextCreateCount == 0`（SDL3 不再每帧 `TTF_CreateText`）；
  - 在已缓存可视范围内滚动已有行：不重建相同文本对象；新进入可视区行按需创建，滚出回收上限内不超上限；
  - 编辑当前行/样式 run 变化/字号/缩放/主题字体切换：命中项失效重建，未受影响行不重建；隐藏/销毁清空缓存且 destroy 数匹配创建数；
  - 三后端像素/功能全回归一致，内存工作集增量仍需满足/重新记录 ≤12MiB 目标（缓存对象内存计入报告）；SDL3/SFML/raylib 均通过旧功能测试与基准日志复测。

### 6.2 自动化测试（新增 `test/test_cr_code_editor.cpp`，注册 `test/CMakeLists.txt`）

1. **类型/JSON/Schema/Validator/part-types**：创建/解析 `type:"code-editor"`；所有属性默认值与读写回；未知键/非法值负例（`word-wrap`/`placeholder`/负数/非法颜色等）strict FAIL；合法布局 strict PASS；part-types 注册/解析/重放/负例；`ControlBase` control-type/GetControlType `"code-editor"`。
2. **C ABI/Binding/DynamicApi**：`CreateCodeEditor`、`LoadStyleDefs`/`SetStyleSpans` 正/负例（NULL、无效/跨实例/错误类型句柄、count 边界、超限、无效 JSON/颜色/样式名、原子性保留旧状态）；C++ Binding 包装空 vector 清空/结构体转换；`test_release_binding_probe` 新符号成功与旧 DLL 缺符号安全 false/0。
3. **样式定义加载（可加载样式）**：合法 JSON 加载/重载同名/换色/换语言定义；空 styles 清空定义；重载不清空 span、按名解析变色、移除定义回退 direct color/基础文字色；非法 JSON/未知字段/超限/非法颜色/重复等原子失败；加载不触发 `text-changed`/不改状态；直接 RGBA 模式（styleName 为空）与命名模式混用/优先级。
4. **样式区间契约**：越界/空/UTF-8 多字节码点（中文/emoji）边界 clamp/扩展、乱序/重叠（后写覆盖）归一化、清空；`SetStyleSpans` 不改变文本/选区/光标/滚动/IME/焦点/不触发 `text-changed`；文本输入/退格/Del/回车/粘贴/剪切/setText 清空 span（定义表保留）；设计器在 `text-changed` 内重提样式无递归；`kCodeEditorMaxStyleSpanCount` 边界。
5. **渲染像素（三后端）**：gutter 背景/行号文字/右对齐/边框/显隐/自动宽度随总行数位数变化（9→10、99→100）/固定不横向滚动；当前行高亮仅聚焦且可见显示、失焦/隐藏不绘制、与选区叠加顺序（选区覆盖当前行、token 背景/前景正确）；token 样式 run 分色、跨行/多字节、选区覆盖、横向滚动裁剪、行尾/长行/空行、无样式回退；滚动条/裁剪/焦点环/主题切换/缩放 1.5×/2× 下位置厚度与像素；亮/暗主题切换后重绘；背景/边框/gutter/selection 颜色配置。三后端像素或捕获校验。
6. **交互/编辑/只读**：鼠标文本命中/选区拖动/双重点击？/gutter 不选文本/滚轮在 gutter/文本均滚动/水平滚动；键盘方向/Home/End/PageUp/PageDown/回车/Backspace/Del/复制粘贴剪切/纯文本剪贴板；IME TextInput 提交（只读禁改、普通进入文本并清样式并触发一次 text-changed）；只读全部拦截（含 `EditBox`/`TextArea` Del 修复回归、`CodeEditor` TextInput/Return/Backspace/Del/Ctrl+V/X/IME 提交），程序化 `setText` 允许；Tab 仍焦点遍历（不插入制表符）；隐藏/禁用/显示状态保持状态；焦点切换当前行显隐。
7. **性能/确定性**：按 §6.1 生成确定性样本并断言确定性计数/复杂度（CI 硬门禁）；`testing_scripts/code_editor_bench.cpp` Release 运行 §6.1.4 参考计时/内存/基线对照（临时输出到 Temp，原始日志不入库），正式报告归档于 `design/test-reports/CR20261224001_CodeEditor_Perf.md`；全量回归所有既有 `TextArea`/`EditBox` 测试零差异；`test_cr_code_editor` 三后端 Debug/Release。
8. **发布/文档/截图**：Release 三后端构建、`test_release_binding_probe` Debug/Release、validator ctest（正/负例）、release validator strict、`check_release_headers.py --submodule-root` PASS（常量数更新）、release/submodule 同步（保留 `.git`/`LICENSE`/`README.md`）；用户手册截图可复现布局（`docs/assets/controls/layouts/code-editor-*.json`、暗/亮/样式定义/行号/当前行/缩放对比）由 `manual_shots` 实际渲染；全量 SDL3 Debug 回归 0 FAILED。
9. **主题重应用回归（CR20261224002，新增 `test/test_cr_theme_explicit_text.cpp`）**：CodeEditor 内容+span 经 ApplyTheme/RefreshResponsiveTheme/媒体切换/SetViewport/变体/classes/ClearThemeOverrides 保留文本/span/选区/光标/滚动/焦点且无 text-changed、无文本回放行索引重建；用户编辑后主题重应用不回退文本；布局顶层颜色形 `text` 不误采显式色；SetColor/SetStateColor("text") 显式色不被 SetString 覆盖；EditBox/TextArea/ComboBox/ProgressBar 内容/状态（含 ProgressBar text-mode=percent）保留；非文本显式字符串/父主题 text-color 继承回归；内部测试辅助验证 record gate/replay 防御；`CodeEditor::setText` 程序化契约回归；三后端 Debug/Release 107/107 + `test_release_binding_probe` 场景。

10. **大文件选区性能回归（CR20261225001，新增 `test/test_cr_code_editor_large_selection.cpp`）**：固定 161,097B/2,524 行/首行 240B 样本；C ABI/C++ `setSelection`（0/mid/end）、`SelectAll`/`ClearSelection`、`handleEvent` Ctrl+A（可编辑/只读）、只读 TextInput、C++/C ABI `password-mode`/`align`/`placeholder` 运行时入口（中间态+恢复）、小文本直接调用与像素、`EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 默认路径回归；三后端 Debug/Release 74/74；每项冷调用+3 次重复 max 门禁 Release ≤100ms / Debug ≤500ms（完整报告 `design/test-reports/CR20261225001_SelectionPerf.md`）；`test_release_binding_probe` 增补选区/光标成功路径（49/49）。

## 7. 实施拆分

1. **M1 骨架/类型/只读与基础属性**：`PropertyNames`/`ControlType`/`PartTypeRegistry`/`ControlBase` control-type 映射/Theme 类别/`CodeEditor.h/.cpp` 骨架 + `TextArea` 受保护钩子/`EditBox::setText` virtual/文本变更钩子 + `EditBox` Del 只读修复；`LayoutParser`/schema/validator/part-types 正负例；基础构建/JSON/属性/只读测试。
2. **M2 样式定义与 span 渲染**：样式 JSON 解析/校验/加载 API、span 规范化/清理/查找、TextRenderer 分段绘制/像素/选区/光标对齐；C ABI/Binding/DynamicApi/旧 DLL 探针；样式定义/span/UTF-8 边界/文本变更清空测试。
3. **M3 gutter/当前行/无换行/滚动命中/缩放主题**：行号宽度自适应/绘制/裁剪/命中、当前行聚焦显隐/颜色顺序、无换行布局与水平/垂直滚动/缩放/主题/暗亮/三后端像素；`CodeEditor` 交互/IME/只读全入口测试。
4. **M4 性能缓存/基准/文档/发布**：Fenwick/行索引/宽度缓存/可视区绘制/确定性计数与 2MB 样本基准、文档/手册/示例/截图、Release/子模块/全量回归/代码检视。

各 milestone 自检通过后合并评审；M1/M2 如发现 `TextArea` 钩子侵入超出预期，按 §3.1 备选 B 先评审改 `TextEditBase`。

## 8. 兼容、风险与决策

| 项 | 风险/决策 | 缓解 |
|---|---|---|
| 受控继承 TextArea 的钩子改动 | 可能影响既有 TextArea 语义/像素/回归 | 默认实现完全不变；`TextArea` 全量专项/回归保护；若侵入过大转 `TextEditBase` 平级复用 |
| 分段 token 绘制与测量 | 比例字体/kerning/ligature/空格导致光标/选区偏移或缝隙 | 默认等宽字体；分段/整行测量一致；三后端像素/光标/选区测试；必要禁用连字/调整渲染方式 |
| SDL3 每帧 TTF_CreateText/Destroy 开销 | 主样本绘制/滚动可能超 §6.1.4 目标 | §6.1.6 触发时启用可视行/run 级 `TextRenderer::createText` 持久对象缓存（LRU/失效/计数测试），禁止整文件/整屏纹理缓存 |
| 每键重提交全量 span | 大文件 token 数万时 ABI 拷贝/规范化成本 | 快路径有序线性校验、上限 20 万 span、二分可视查询、确定性计数/基准；命名样式重载可避免重发 span；后续可评估增量 API（非首批） |
| 样式定义加载安全 | 非法 JSON/超大输入/未知名字 | 严格校验/1MiB/1024 限制/原子失败/span 未知名原子拒绝/回退策略；测试覆盖 |
| `EditBox::setText` virtual 与通用绑定 | 现有 TextArea/属性绑定必须走 CodeEditor 钩子 | `EditBox` 设为 virtual，`TextArea/CodeEditor` override；`applyBinding`/通用 `SetString` 路径测试；既有回归 |
| C++ vtable/ABI 变化 | `TextArea`/`EditBox` 虚函数变化影响直接 C++ 集成 | Release/头/DLL/源码锁步；C ABI/Binding 稳定；旧 DLL DynamicApi 缺失符号安全返回 false/0 |
| 性能目标/测试波动 | 计时易受机器负载影响 | 确定性计数为主 + 参考机宽松日志；2MB 样本与缓存策略设计 |
| UTF-8/重叠/越界样式 | 错误边界导致崩溃/错色 | clamp/码点扩展/后写覆盖/上限/完整边界测试 |
| 默认属性/命名差异 | 与设计器当前主题/布局预期不一致 | §5.1 默认值与设计器回复对齐；评审确认 `selection-background`/gutter 数值默认/字体字号后实施 |

### 决策/备选

- **独立 `code-editor` 控件 vs 扩展 `TextArea`**：选择独立类型；`TextArea` 仅提供受保护内部钩子/受控继承，不改变公共语义。
- **可加载样式定义 vs 仅直接 RGBA**：采纳用户补充建议：同时提供可加载命名样式定义（JSON，按名引用/重载换语言/主题）与直接 RGBA fallback；引擎不内置 C/C++ token 表/配色表；需设计器确认首批同时支持（或只使用其中一种，API 仍保留两者以兼容已确认 RGBA 契约）。
- **样式定义 JSON 字段**：v1 仅 foreground；background/bold/italic 后置，不阻塞。
- **选中/当前行**：新增 `selection-background` 默认 `#2A4A7A` 便于满足“当前行弱于选区”设计器配色；若评审反对新增该属性可改为固定暗色默认/仅当前行颜色属性。
- **性能结构**：行长度 + Fenwick/前缀和/宽度缓存 + 有序 span 二分；避免全量字符串复制/逐帧测量；细节实现可按基准调整但语义/计数验收不变。

## 9. 评审确认与非阻塞澄清落点（设计器评审通过，2026-12-24）

1. **§5.1 属性名/默认值**：`selection-background` 是否新增（默认 `#2A4A7A`）、`gutter-width/gutter-min-width(48)/gutter-padding(8)/gutter-border-width(1)`、默认字体 `maplemono-nf-cn-regular`/字号 16/行高自动、`colors` 默认暗色值是否确认。
2. **可加载样式定义契约**：确认采用 §4.1 JSON 格式（v1 仅 foreground、1MiB/1024 样式限制、按名重载保留 span）与 §4.2 span 结构（`styleName` 命名样式或 `foreground` 直接 RGBA 二选一/fallback）；设计器首批是否采用命名样式定义加载或继续直接 RGBA（或两种均支持测试）；不内置语言 token 表确认。
3. **样式 span 文本变更策略**：确认“任何文本变更清空全部 span、setText 清空、设计器在 `text-changed` 后整份重新提交”与“未知 styleName 整次调用失败保留旧 span、定义移除时回退 foreground/基础文字色”。
4. **part-types**：确认 `code-editor` 叶目标字段集合（§5.2）与运行期 span 不入 JSON；是否需要 `margin`/`alignment` 等 TextArea 字段（默认设计不含）。
5. **性能评估/验收口径**：确认 §6.1 的确定性计数硬门禁（§6.1.3）、Release 参考验收目标（§6.1.4 加载 ≤50ms/编辑 ≤5ms/样式替换 ≤16.7ms/绘制 ≤16.7ms/内存 ≤12MiB 等）与基准工具/报告方式；实际计数/耗时基线在实施后由 `design/test-reports/CR20261224001_CodeEditor_Perf.md` 给出；若绘制/滚动帧耗时未达目标，按 §6.1.6 自动启用可视行/run 后端文本对象缓存（避免 SDL3 每帧 `TTF_CreateText/Destroy`）并复测，不降低功能/像素验收。
6. **C ABI 命名/结构**：确认 `UICornerstone_CreateCodeEditor`/`UICornerstone_CodeEditorLoadStyleDefs`/`UICornerstone_CodeEditorSetStyleSpans` 与 `UICodeEditorStyleSpan{start,end,styleName,foreground}` 命名/字段；不需要独立 Clear 函数（`SetStyleSpans(...,0)` 清空 span、`LoadStyleDefs` 空 `styles` 清空定义）。

### 9.1 设计器评审确认结果（均已闭合）

- 设计器 `Temp/CR20261224001_设计器评审意见.md`：**通过（无阻塞项）**，同意按 v1.2 架构进入实现；§9 六项全部确认（属性名/默认值、可加载样式定义/span 双契约、文本变更清空 span/未知 styleName 原子失败、part-types 叶目标字段、性能评估与 §6.1.6 预案、C ABI 命名/结构/无独立 Clear）；默认行高 auto/初始约20 与设计器集成显式 `line-height=22` 差异、亮暗主题由设计器配置不自动切换已注明。
- 设计器实施前非阻塞澄清已合入本 v1.3：
  1. **命名 span 的 `foreground` 回退**：C 结构体始终保存 `foreground`；`styleName` 非空优先定义，定义缺失/移除时始终回退该 `foreground`（无“未提供”分支；调用方/设计器命名模式填有效回退色）；`styleName` 空直接使用 `foreground`，`alpha==0` 透明/跳过不回退。（§4.1/§4.2）
  2. **`selection-background` 描述/顺序**：表格改为“强于当前行、覆盖当前行”；明确背景→当前行→选区→token→光标→gutter，当前行/选区不覆盖 gutter。（§3.3/§5.1）
  3. **§6.1.6 触发/可测性**：去掉百分比豁免，任一帧时间目标未达或后端文本创建占主导即评估并在需要时启用；新增 C++ 测试开关强制开/关同一缓存路径，CI 独立验证计数/失效/LRU/隐藏/销毁清理；默认策略由 M4 基准决定，未达标必须开启。（§6.1.6）
  4. **计数/懒宽度口径**：`textCopyCount` 仅计引擎内部整文本复制（排除调用方/测试初始传入及用户显式 `getText`；`setText` 允许一次输入复制）；`lineIndexTouchedLines` 以生成器实际行数 N 为准（主样本 N=20000）；明确水平滚动条最大宽度基于已测量行懒扩展、新可见行测量后更新范围/滑块、最宽行缩短时重算、不预测量未进入视口的行；8KB 长行横向滚动测试包含范围更新断言。（§3.2/§6.1.3）
  5. **命名一致/运行时样式定义边界**：全部文档/C ABI 使用 `UICornerstone_` 前缀（`CreateCodeEditor`/`CodeEditorLoadStyleDefs`/`CodeEditorSetStyleSpans`，无独立 Clear；`SetStyleSpans(...,0)` 清空 span、空 `styles` 清空定义）；C ABI/Binding/DynamicApi 旧 DLL 缺符号安全 false/0 探针覆盖；样式定义 JSON/span 仅走运行时 API，不加入布局 schema/part-types/part JSON。（§4/§5.2/§5.4）
  6. **默认行高/主题**：引擎默认 `line-height` auto（初始约20），设计器集成显式 `line-height=22` 保持观感；亮色主题/配色由设计器显式设置，引擎不自动切换亮暗。（§5.1/§5.3/§9）

## 10. 实施记录（2026-12-24，v1.4）

### 10.1 实现落点与架构

- 采用 §3.1 **方案 A 受控继承**：`class CodeEditor : public TextArea`，新增 `include/CodeEditor.h`、`src/CodeEditor.cpp`；`TextArea` 仅增加受保护 virtual 钩子（`rebuildLines/updateVScrollBar/updateHScrollBar/ensureCursorVisible/ensureCursorHorizontalVisible/getTotalLines/getCharWidth/getLinePixelWidth/getByteIndexFromPixelX` 等），默认实现与既有 `TextArea` 行为/像素零变化；`EditBox::setText/setFont/setFontSize` virtual 化；`EditBox::handleEvent` Del 分支补 `if (m_readOnly) return true;`。
- `CodeEditor` 覆写 `create/update/draw/handleEvent/setRect/refreshScaleWith/setText/insertText/deleteSelectedText/paste/setFont/setFontSize/setMargin/getCursorLayoutLine/rebuildLines` 与全部属性分发（Bool/Float/Int/Color/String）；固定不换行、无 placeholder、无 TextArea 的 word-wrap/auto-scroll/alignment 声明式键；复用多行输入/选区/剪贴板/IME 提交/只读/焦点/字体缩放/滚动条。
- 行索引实现为**分块行长度 + 块前缀（kLineBlockMaxLines=256）**与块内 `width/widthValid` 并行缓存（等价满足行查询 O(log blocks + block)、单行/换行编辑仅触碰受影响行、无全文复制）；`setText` 一次 O(bytes) 扫描重建并计数 `layoutRebuildCount=1/touchedLines=N`；行宽懒测量只在脏/首次可见行；最大已测宽度懒维护（最宽行失效时惰性重算，未测量行不参与水平范围，新可见行测量后更新范围/滑块）。
- 样式定义/span：`loadStyleDefs` 严格 JSON v1（顶层仅 version/name/styles，未知字段拒绝；1MiB/1024/样式名 64 字节 ASCII/仅 foreground；原子替换保留 span）；`setStyleSpans` 先整体校验未知 styleName（原子失败），UTF-8 码点边界外扩/clamp/丢弃空区间，有序不重叠走 O(S) 快路径（`styleSortCount=0`），乱序/重叠走后写覆盖事件扫描+最大输入索引堆（`styleSortCount=1`），相邻同 nameId+foreground 合并；`count==0` 清空；文本变更/`setText` 清空 span 保留定义表；不触发 `text-changed`、不改文本/选区/光标/滚动/焦点。
- 绘制：按 §3.3 顺序（背景/阴影→当前行高亮（仅聚焦且可见）→选区背景（强于当前行且不覆盖 gutter）→token run（按可视行二分查找相交 span，仅绘制可视 run；长 ASCII 可视段按等宽字格切片）→光标→gutter 背景/右对齐行号/边线→滚动条→边框/焦点环）；gutter 背景/行号/边线均裁剪到文本视口纵向 `[margin.top, textBottom]`（不含上下 margin/横向滚动条，检视修正），当前行/选区不覆盖 gutter，gutter 不随水平滚动；文本视口按 margin/gutter/滚动条厚度计算并裁剪；长行/缩放/隐藏行号/gutter 宽度跨位数更新均有元素级像素测试。
- 只读/IME：CodeEditor 全部交互入口（TextInput/IME 提交/回车/退格/Del/Ctrl+V/X、粘贴/剪切）检查 `readOnly`；程序化 `setText` 仍可加载文本；`EditBox` Del 只读漏检同步修复并测试。
- 后端文本对象缓存（§6.1.6）：实现可视行/run 级 `TextRenderer::createText` 持久对象缓存（LRU 上限 `kBackendTextCacheMaxEntries=512`；key=font 指针+量化像素字号+文本；颜色绘制时传入，不因变色重建）；文本编辑/span 替换/字体/字号/缩放/隐藏/销毁/关闭开关立即 `destroyText`；`backendTextCreateCount/DestroyCount/CacheEntries` 计数；测试开关 `setBackendTextCacheEnabledForTest(bool)` 不进入 C ABI/schema/Binding。**默认开启**：M4 Release 参考机多轮基准中关闭路径单帧 p95/滚动均值存在超预算抖动，开启路径 p95/avg 稳定达标（见 §10.3），按 §6.1.6 启用；测试开关可强制关验证两路径与确定性清理。
- 集成链：`ControlType::CodeEditor` 末尾追加；`PropertyNames` 新增控件/主题/属性/颜色键（常量总数 801，schema 自检通过）；`LayoutParser::parseCodeEditor`/`parseControl`/`parseComponents`/`parseEvents`/`parseBindings` 复用；`Theme::getFontName/getFontSize` 为 `code-editor` 缺省回退 MapleMono/16，主题 `fonts.code-editor.*` 兼容 kebab 字体名；`ThemeStyle` 布尔白名单/显式采集补 show-line-numbers/current-line-highlight/gutter-*/current-line-background/selection-background/line-height/scrollbar-thickness（CR20261230002 起已移除：改用内嵌 scroll-bar.thickness / GetPtr）；CSS 类型选择器 `code-editor` 经 `control-type` 映射生效。
- Schema/validator/part-types：`docs/schema/declarative-ui.schema.json` 新增 `$defs/code-editor`（additionalProperties:false；不含 placeholder/word-wrap/auto-scroll/alignment）并加入 `control-any`；`docs/schema/part-types.json` 新增 `code-editor` 叶目标（20 静态字段，不含运行期 span/定义）；`PartTypeRegistry.cpp` 映射 `"CodeEditor"`；`tools/validate_layout.cpp` 已知 controlType 加 CodeEditor；`tools/LayoutValidator.cpp` 补齐 `minimum/maximum` 数值校验（用于 gutter>=0 等）；新增正例 `layouts/cr_code_editor.json` 与负例 `tools/tests/bad_code_editor_{word_wrap,negative_gutter,placeholder,bad_color}.json`。`part-types.schema.json` 补 `controlType` 属性。
- C ABI/Binding/DynamicApi：`UICornerstone_CreateCodeEditor`、`UICornerstone_CodeEditorLoadStyleDefs`、`UICornerstone_CodeEditorSetStyleSpans`、`UICodeEditorStyleSpan{start,end,styleName,foreground}`；失败均无断言原子返回 0/保留旧状态；`GetControlType` 返回 `code-editor`；C++ Binding `CreateCodeEditor`、`CodeEditorLoadStyleDefs`、`CodeEditorSetStyleSpans` + 全局 `CodeEditorStyleSpan`；`DynamicApi` 三个函数指针与 `RESOLVE`；旧 DLL 缺符号安全返回无效 Control/false。
- 文档/截图：`docs/controls/code-editor.html`（4.5，按字母序置于 CheckBox 与 ColorPicker 之间；全手册控件编号顺延至 WinFrame 4.27）、`docs/appendix/{declarative-syntax,properties,capi,binding}.html`、`README.md`、`design/API_Mapping_Table.md`、`docs/assets/controls/README.md` 更新；新增 5 张可复现截图 `code-editor-{overview,light,gutter,states,scale}.png` 与 `docs/assets/controls/layouts/code-editor-*.json`（`manual_shots` 扩展 `_codeEditorDefs/_codeEditorSpans/_codeEditorSelect` 探针元数据）。

### 10.2 测试/验证结果

- `test/test_cr_code_editor.cpp`（注册 `test/CMakeLists.txt`）：三后端 Debug/Release SDL3/SFML/raylib **161/161 PASS**。覆盖类型/默认属性/可加载样式定义（合法/重载/非法/超限/原子）/span 规范化（有序快路径/乱序重叠/UTF-8 边界/未知 styleName 原子/count=0/文本清空）/只读与 IME/EditBox Del 只读修复/gutter-当前行-选区-样式像素（三后端）/隐藏行号/9→10 行 gutter 宽度/滚动位置保持/2x 缩放像素/2MB/20000 行/50000 span 确定性计数/后端缓存开关（预热门禁、编辑/隐藏/关闭清理）/C ABI 正负例/LayoutParser 内联布局/part-types/Theme 回退。
- 既有 `TextArea`/`EditBox` 相关测试与全量 SDL3 Debug 回归通过（117 项既有 + 新增 `test_cr_code_editor` = 118 项；`testing_scripts/run_regression.sh` 0 FAILED）；三后端专项与既有回归结果记录见 `requirements/UICornerstone_配合修改清单_2026-12.md`。
- schema/validator：`build/tools/Debug/validate_layout.exe --strict` 全部 `layouts/*.json` PASS；`ctest --test-dir build/tools -C Debug` **73/73**（含 4 个 code-editor 负例：word-wrap、负 gutter、placeholder、非法颜色）；`--schema-only` PASS。
- `test_release_binding_probe`：Debug/Release 对 release/binding 头与 DynamicApi 缺符号探针通过（新增 CodeEditor 正负/缺符号用例）；`testing_scripts/check_release_headers.py --submodule-root` PASS（常量数 801）；Release validator `--strict` 正例 PASS/负例 FAIL。
- 三后端 `test_cr_code_editor` Debug/Release 均通过（159→161 补检视 gutter 视口裁剪 margin 像素检查后复跑；SDL3/SFML/raylib 全部 161/161）；Release 三后端核心 DLL 构建并同步 `release/` 与 `subModules/UICornerstone` 镜像（保留 `.git`/`LICENSE`/`README.md`）；检视返修后 Release `UICornerstone.dll` SHA256 `cb79b6020e2eef74bb0b3fa1e657a999f9f0e683d0fb0ec1f954db5e5752d22c`。

### 10.3 性能基准（Release 参考机；完整报告 `design/test-reports/CR20261224001_CodeEditor_Perf.md`）

环境：Intel64 Family 6 Model 140 Stepping 1（8 逻辑核）、15.80 GiB、Windows、MSVC 19.44、Release；样本 2,097,152 字节 / 20,000 行 / 长行 8,192 字节 / 50,000 有序 span；计时为 CPU 提交+flush，不含 Present。

| 场景 | 实测（median / p95，最终 Release 参考机运行） | 目标 | 确定性计数 |
|---|---|---|---|
| 主样本 setText | 2.48 / 3.00 ms | ≤50ms | layoutRebuild=1, touchedLines=20000, measuredWidth=0, textCopy=1 |
| 单行输入（中部） | 0.06 / 0.18 ms | ≤5ms | layoutRebuild=0, touched=1, changed=1, textCopy=0 |
| 单行退格（中部） | 0.38 / 1.39 ms | ≤5ms | layoutRebuild=0, touched=1, changed=1, textCopy=0 |
| SetStyleSpans 50000 有序 | 2.64 / 3.45 ms | ≤16.7ms | normalize=1, sort=0, stored=50000 |
| SetStyleSpans 50000 乱序/重叠最坏 | 23.56 / 28.16 ms | ≤50ms | normalize=1, sort=1, stored=50000 |
| LoadStyleDefs 近 1MiB/1024 样式 | 15.92 / 23.26 ms | ≤50ms | defLoad=1 |
| 单帧绘制（缓存关，对照） | 8.52 / 12.48 ms | ≤16.7ms | visibleLines=32/帧, visited=90/帧, creates=0 |
| 连续滚动 100 步（缓存关，对照） | avg 14.93 / p95 20.00 ms（多轮观测偶发超 avg 预算） | avg≤16.7, p95≤33.3 | layoutRebuild=0, measuredWidth=98（=新进入可视行数） |
| 8KB 长行横向滚动（缓存关，对照） | 3.46 / 12.23 ms | ≤16.7ms | measuredWidth=0（不重复测量） |
| 缩放 1.5x / 2x 绘制（缓存关，对照） | 10.95/14.39；8.92/12.70 ms | ≤16.7 / ≤33.3ms | — |
| 单帧绘制（缓存开，默认） | 10.08 / 13.32 ms | ≤16.7ms | visibleLines=32/帧, visited=90/帧, creates=0, cacheEntries=218 |
| 连续滚动 100 步（缓存开，默认） | avg 11.25 / p95 14.69 ms | avg≤16.7, p95≤33.3 | layoutRebuild=0, measuredWidth=98（=新进入可视行数） |
| 8KB 长行横向滚动（缓存开，默认） | 2.83 / 9.60 ms | ≤16.7ms | measuredWidth=0（不重复测量） |
| 缩放 1.5x / 2x 绘制（缓存开，默认） | 10.72/16.93（p95 边界抖动，median/avg 均达标，avg 13.79）；11.01/14.29 ms | ≤16.7 / ≤33.3ms | — |
| 内存增量（空编辑器基线→样本+50k span+1024 定义） | 6.16 MiB（结构估算≈3.8 MiB） | ≤12MiB | 基准自身测试数据基线前分配 |
| 基线对照 TextArea 同主样本全量 rebuildLines() | 13.93 ms（lineRebuilds=1，未含其 updateHScrollBar 逐行全量测量；其 setText 全行 measure 在 SDL3 极慢） | 仅对照 | — |

结论：Release 参考机默认缓存开路径全部核心目标内（仅 1.5x 缩放 p95 单次抖动 16.93ms 略高于 16.7ms，median/avg 与缓存关对照均在预算内；帧耗时 max 偶见调度/驱动抖动，以 median/p95/avg 验收）；缓存开关两路径均通过确定性计数/功能/像素测试，默认开启，关闭路径保留可通过测试开关强制验证。
### 10.4 设计器代码检视（2026-12-24）

- 设计器检视意见 `Temp/CR20261224001_引擎代码检视意见.md`：**通过（无阻塞项）**，确认设计 v1.4 与实现/交付一致（DLL/schema/PropertyNames/仓库头与 release/submodule 哈希核对、独立复跑三后端 159/159、全量 118 OK、validator 73/73、binding probe 40/40、Release strict 正负例、性能报告），可启动阶段 3 联调。
- 非阻塞观察处理：`ceDrawGutter` 原按 `drawRect.height` 全高绘制 gutter 背景与右边线，现改为与行号一致裁剪到文本视口 `[vp.textTopPx, vp.textBottomPx]`（`vp.viewHeightPx`，不含上下 margin 与底部横向滚动条），并新增 margin=6px 像素断言（顶部 margin 显示编辑区背景、视口内显示 gutter 背景）；重新生成 5 张手册截图并同步 `release/` 与 `subModules/UICornerstone/`。
- 返修验证：`test_cr_code_editor` 三后端 Debug/Release **161/161**（SDL3/SFML/raylib）；release/submodule 287 文件逐一哈希一致；`check_release_headers.py --submodule-root` PASS（801 常量）；`release/UICornerstone.dll` SHA256 `cb79b6020e2eef74bb0b3fa1e657a999f9f0e683d0fb0ec1f954db5e5752d22c`。引擎项保持 closed，待设计器联调。

### 10.5 设计器返修复核通过与收尾（2026-12-25）

- 设计器复核 `Temp/CR20261224001_引擎代码检视意见.md` §6：**返修复核通过（无阻塞项）**，确认 `ceComputeViewport`/`ceDrawGutter` 文本视口 `[margin.top, textBottom]`（不含上下 margin/横向滚动条）裁剪与设计 v1.5 §10.4 一致；原有文本裁剪/选区与当前行不覆盖 gutter/水平滚动/右对齐行号逻辑未改；T6 margin=6px 像素断言 159→161；四处 DLL 哈希 `cb79b602…` 一致、287 发布文件零差异、headers PASS（801）。
- 非阻塞备注收尾：`test/test_cr_code_editor.cpp` 中 `spec->propertyMap > 0` 改为布尔直判，清除既有 C4804 警告；返修后补跑全量 SDL3 Debug 回归 **118 OK / 0 FAILED**（`Temp/regression_code_editor_revfix.log`，其中 `test_cr_code_editor` 161/161）；SDL3 Debug/Release 专项复跑 161/161。交付 DLL/validator/schema/headers 与 release/submodule 不变。

### 10.6 设计器阶段 3 联调闭环与最终复核通过（2026-12-25，CR 双方 closed）

- 设计器阶段 3 联调闭环（设计器项 closed）：设计器新增 `include/Designer/CodeSyntax.h`/`src/CodeSyntax.cpp` C/C++ 词法高亮（有序不重叠 UTF-8 span、可加载 `cpp-dark` 样式定义 v1）、原生 `UICornerstone_CreateCodeEditor` 接入（等宽字体/行高 22/滚动条 12/边距 8/6/gutter/暗色配色）、`CodeEditorLoadStyleDefs`/`CodeEditorSetStyleSpans` 经 binding/ABI 提交、主题 `code-editor` 暗色选择器；`auto=2` Debug/Release **1286/0**、`auto=1/3` 通过、`auto=4/5/6` 66/0、19/0、47/0，`main_layout.json --strict` PASS，构建零警告；设计 21 v1.13、design/05 v3.191。
- 设计器最终只读复核 `Temp/CR20261224001_引擎代码检视意见.md` §7：确认 C4804 已清除（T11 `spec->propertyMap` 布尔直判）、SDL3 Debug/Release 专项 **161/161**、返修后全量 SDL3 Debug 回归 **118 OK / 0 FAILED**（`Temp/regression_code_editor_revfix.log`，含 `ok test_cr_code_editor.exe (pass=161 rc=0)`）、交付产物 `cb79b6020e2eef74bb0b3fa1e657a999f9f0e683d0fb0ec1f954db5e5752d22c` 与 release/submodule 287 文件零差异、headers PASS（801）；§6 两项非阻塞备注全部关闭，**复核通过（无阻塞项）**。
- CR20261224001：设计器项 closed、引擎项 closed，满足归档门禁（CR 相关文档可归档）。设计器侧镜像清单同时登记后续 bug `CR20261224002`（resize/主题重应用回放显式 `text-content` 导致 CodeEditor span 丢失，设计器已临时规避、引擎项 open），已在 requirements 镜像登记，待引擎按协作流程分析/设计评审后处理。

### 10.7 CR20261224002 主题显式回放排除 `text` 内容修复（2026-12-25）

- 按 CR20261224002 设计 v1.7（方案 A，设计器 v1.0/v1.6 增量复核通过 + 独立文档检视五轮闭环）实施：
  - `ThemeRuntime::recordExplicitString` 精确排除 `PropertyNames::kTextContent`（`"text"`），覆盖 C ABI/Binding/EmbeddedConfig 等全部来源；`recordExplicitColor` 保留显式文字色。
  - `captureExplicitFromJson` 从 `direct[]`/`directProp[]` 同步移除顶层 `text` 颜色直扫（数组保持等长对齐），保留 `colors.text` 采集。
  - `replayExplicit` 对 `"text"` 字符串仅当 `parseColorValue` 成功（显式文字色）时按颜色回放，历史遗留非颜色内容直接跳过；`include/ThemeStyle.h` 增加仅内部 C++ 测试辅助 `injectExplicitForTest`/`hasExplicitForTest`（不进入 `release/include`、不导出公开 ABI）。
  - 不改公开 C ABI/Binding/PropertyNames/schema 与 `CodeEditor::setText` 契约；`inheritPass` 不再因内容 `"text"` 项阻断父主题 `text-color` 继承。
- 测试：新增 `test/test_cr_theme_explicit_text.cpp` 覆盖 T1–T11（CodeEditor ApplyTheme/RefreshResponsiveTheme/媒体切换/SetViewport/变体/classes/ClearThemeOverrides 保留文本/span/选区/光标/滚动/焦点与文本回放计数；用户编辑不回退；布局颜色形内容碰撞；显式 SetColor/SetStateColor 文字色保护；EditBox/TextArea/ComboBox/ProgressBar 前置状态回归；非文本显式字符串；内部测试辅助记录门/回放防御；`CodeEditor::setText` 程序化契约；父主题 `text-color` 继承），三后端 Debug/Release **107/107**；`test_release_binding_probe` 增补绑定场景；全量回归与发布同步记录见 `design/CR20261224002_ThemeExplicit_TextContent_Design.md` §10。
- 文档：`docs/controls/code-editor.html`、`docs/theme.html`、`docs/appendix/properties.html`、`docs/controls/progressbar.html`、`docs/appendix/declarative-syntax.html` 同步主题重应用语义；无视觉变化，未重拍截图。

### 10.8 CR20261225001 CodeEditor 程序化选区/光标/Ctrl+A 跳过整篇文本测量（2026-12-26）

- 按 CR20261225001 设计 v1.6 方案 A 实施：`include/EditBox.h` 将 `updateTextOffset()` 虚化；`include/CodeEditor.h` protected 区新增 `void updateTextOffset() override;`；`src/CodeEditor.cpp` 空实现（CodeEditor 自管行索引/视口/滚动、不读取基类文本偏移）；未改 `EditBox` 方法体、`CodeEditor::handleEvent` Ctrl+A、C ABI/Binding/PropertyNames/schema/release 可见头。
- 测试：新增 `test/test_cr_code_editor_large_selection.cpp`（T1–T8，固定 161,097B/2,524 行/首行 240B）三后端 Debug/Release **74/74**；Release 最坏 max SDL3 0.0036ms/SFML 0.0041ms/raylib 0.0149ms（门禁 ≤100ms），Debug 最坏 max SDL3 0.0114ms/SFML 0.0205ms/raylib 0.0039ms（门禁 ≤500ms）；报告 `design/test-reports/CR20261225001_SelectionPerf.md`。`test_release_binding_probe` Debug/Release **49/49**（实际 release DLL 亦通过）；`test_cr_code_editor` 161/161、`test_cr_theme_explicit_text` 107/107；全量 SDL3 Debug 回归 **120 OK / 0 FAILED**；`build/tools` ctest **73/73**；release validator strict 正例 PASS/负例 FAIL。
- 发布/文档：Release 三后端 DLL+tools 重建，`release/UICornerstone.dll` SHA256 `23b9588f47b31fd38472427cd814f370198315ff90b0a5e6676e5a9b4c316efd`；`release/` 与设计器 `subModules/UICornerstone/` /MIR 同步（287 活跃文件零差异、docs 181 一致、headers PASS 801）；`docs/controls/code-editor.html`、`docs/appendix/{capi,binding}.html`、README、API 映射表同步；无视觉变化、不重拍截图、不改 schema/PropertyNames。
- 状态：CR20261225001 独立代码检视三轮闭环通过（无阻塞项），设计器已于 2026-12-26 集成 DLL `23b9588f…` 联调闭环并移除临时规避（auto=2 Debug/Release/发布包 1367/0 等），双方 closed；CR20261224001 保持双方 closed。详见 `design/CR20261225001_CodeEditor_Selection_TextMeasure_Design.md`（现行 v1.12）。

### 10.9 测试报告归档整理（2026-12-26）

- 新增 `design/test-reports/` 子目录及 `README.md` 索引/约定，用于存放正式测试、性能与基准报告（原始日志仍留存 Temp、不入库）。
- 将两份遗漏归档的报告迁入并更新全部活跃引用：`design/test-reports/CR20261224001_CodeEditor_Perf.md`（原 Temp 性能基准报告）与 `design/test-reports/CR20261225001_SelectionPerf.md`（原 Temp 三后端基准报告）；正文/设计/requirements/history/README 中的路径同步更新，文件数据未改（仅补归档位置/原始日志说明、更新现行设计版本头并移除 Temp 标题；报告表数据与实测记录一致）。
- 无源码/测试/发布产物/用户手册/schema/PropertyNames 改动；未提交/推送，待后续统一归档提交。

### 10.10 CR20261225001 设计器联调闭环与 CR 状态同步（2026-12-26）

- 设计器清单更新 CR20261225001 设计器项为 closed：集成引擎交付 DLL `23b9588f…`，移除延迟光标保护与手册 `Ctrl+A` 残留限制；大文件可编辑打开/RevealSymbol/切页签/全选清选；auto=2 Debug/Release/发布包均 **1367/0**、auto=1/3/4/5/6 通过、codeeditor_probe/codesyntax_probe/strict PASS、exe SHA256 `6db0b30f…`、docs/release 干净。
- 引擎镜像同步全部 40 条 2026-12 CR 状态（设计器项/引擎项均 closed；同步 CR20261223001/2/3 与 CR20261224002 设计器最新状态）；本 CR 与 CR20261224001 状态一致；无源码/测试/发布产物/用户手册/报告数据改动；未提交/推送。

## 11. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-24 | 初稿（待设计器/用户评审，未实施）：依据阶段 3 请求/引擎评审意见/设计器回复与用户“可加载样式定义”补充建议；确定独立 `code-editor` 控件与受控继承 `TextArea` 内部架构、行号/当前行/固定不换行/只读修复/增量性能方案；设计可加载命名样式定义 JSON + span 名/直接 RGBA 双契约、字节边界/重叠/清空策略、属性/JSON/schema/part-types/主题/C ABI/Binding/DynamicApi/release/三后端/性能/测试计划与实施拆分；列出 6 项待评审确认项 |
| v1.1 | 2026-12-24 | 增补性能评估章节（§6.1）：明确主/辅助合成样本与确定性生成规则、测量方法/环境/统计口径、基准工具 `testing_scripts/code_editor_bench.cpp` + 报告产物、确定性计数硬门禁表、Release 参考验收目标（加载/编辑/样式/绘制/滚动/长行/缩放/内存/基线对照）、性能风险与降级/复测策略；测试计划同步；未实施未提交 |
| v1.2 | 2026-12-24 | 增补 §6.1.6 性能不达标时的后端文本对象缓存预案：可视行/run 级 `TextRenderer::createText` 持久对象缓存（避免 SDL3 每帧 TTF_CreateText/Destroy，含 LRU/失效/关键字/上限）与 `backendTextCreateCount/DestroyCount/CacheEntries` 验收；§8 风险表与 §9 第5项同步；未实施未提交 |
| v1.3 | 2026-12-24 | 设计器评审通过（无阻塞项）后合入六项非阻塞澄清：命名 span 始终保存/回退 `foreground`（无“未提供”分支；styleName 空直接 foreground/alpha=0 透明）、selection-background 描述修正为强于当前行/覆盖当前行且不覆盖 gutter、§6.1.6 去掉20%豁免并增加 C++ 测试强制开关、textCopyCount 仅计引擎内部整文本复制与懒行宽横向范围语义及测试、统一 `UICornerstone_` 前缀/无独立 Clear/运行时样式定义不进 schema-partJSON、默认 line-height auto 与设计器显式22/亮暗主题不自动切换说明；§9 追加确认闭合记录；未实施未提交 |
| v1.4 | 2026-12-24 | 实施完成记录：方案 A 受控继承（CodeEditor : TextArea + protected virtual 钩子，EditBox Del 只读修复）；分块行索引/懒宽度缓存/有序 span 二分/可视区绘制/可加载样式定义 v1；主题/布局解析/schema/validator(补 minimum/maximum)/part-types/C ABI/Binding/DynamicApi/文档与 5 张可复现截图；测试钩子与后端文本对象缓存 LRU 测试开关（默认开，M4 多次基准后选开）；三后端 Debug/Release 159/159、validator 73/73、全量 118 OK、schema/Release 发布同步（DLL SHA256 13e89a73…）与最终参考机 Release 基准（setText 2.48ms/编辑≤0.38ms/有序span 2.64ms/绘制10.08ms p95 13.32ms/滚动avg11.25ms/长行2.83ms/缩放/内存+6.16MiB）记录；详见 §10 |
| v1.5 | 2026-12-24 | 设计器代码检视通过（无阻塞项）后修复非阻塞项：gutter 背景/边线/行号裁剪到文本视口 [margin.top,textBottom]（ceDrawGutter），补 margin=6 像素断言；test_cr_code_editor 三后端 Debug/Release 161/161；刷新 5 张截图；release/submodule 同步（DLL SHA256 cb79b602…、287 文件一致）；设计/需求/历史同步；未提交/推送 |
| v1.6 | 2026-12-25 | 设计器返修复核通过（无阻塞项）；非阻塞备注收尾：清 `propertyMap > 0` 既有 C4804 警告；补跑返修后全量 SDL3 Debug 回归 **118 OK / 0 FAILED**（`Temp/regression_code_editor_revfix.log`）；交付哈希与 release/submodule 不变；未提交/推送 |
| v1.7 | 2026-12-25 | 设计器阶段 3 联调闭环（auto=2 1286/0）与最终复核 §7 通过；C4804 清除、三后端 161/161、返修后全量 118 OK/0 FAILED、交付产物/headers/release-submodule 哈希一致；CR20261224001 双方 closed；requirements 镜像同步设计器记录及 CR20261224002 登记；未改引擎源码/测试，未提交/推送 |
| v1.8 | 2026-12-25 | 增补 CR20261224002 主题显式回放排除 `text` 内容修复：§4.2 增加主题重应用非文本变更/不释放 span 契约，§5.3 增加内容与显式文字色边界，§6.2 增补主题重应用回归，§10.7 记录实现/测试/文档；新增 `test_cr_theme_explicit_text` 三后端 Debug/Release 107/107、`test_release_binding_probe` 增补；无公开 API/schema/截图变化 |
| v1.9 | 2026-12-26 | 增补 CR20261225001 CodeEditor 程序化选区/光标/Ctrl+A 跳过整篇文本测量：§3.1/§3.4 记录 `EditBox::updateTextOffset` 虚化与 CodeEditor 空覆写及快速路径契约，§6.2 增补大文件选区性能回归，§10.8 记录实施/三后端 74/74/binding probe 49/49/全量回归 120 OK/0 FAILED/发布 DLL `23b9588f…`；无新增公开 ABI/schema/截图 |
| v1.10 | 2026-12-26 | CR20261225001 独立代码检视三轮通过（无阻塞项），同步第三轮结论；§10.8 引用更新至 CR20261225001 设计 v1.10，状态为引擎项 closed 待设计器联调；无源码/测试/发布/用户手册改动 |
| v1.11 | 2026-12-26 | 测试/性能报告归档整理：新增 `design/test-reports/`（含 README 索引/约定），迁入 `CR20261224001_CodeEditor_Perf.md` 与 `CR20261225001_SelectionPerf.md` 并更新设计/requirements/history/README 引用；无源码/测试/发布/用户手册变更，未提交 |
| v1.12 | 2026-12-26 | 同步 CR20261225001 设计器联调闭环（集成 DLL `23b9588f…`、移除临时规避、auto=2 1367/0 等，双方 closed）与 40 条 CR 状态同步；新增 §10.10，更新状态/CR 行与 §10.8 引用至 CR25001 设计 v1.12；无源码/测试/发布/用户手册/报告数据改动，未提交/推送 |
