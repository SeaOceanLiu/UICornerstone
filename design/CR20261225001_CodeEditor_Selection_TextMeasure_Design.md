# CR20261225001 设计：CodeEditor 程序化光标/选区与 Ctrl+A 跳过 EditBox 整篇文本测量

> 状态：**设计 v1.12（2026-12-26 设计器联调闭环：集成 DLL `23b9588f…`、移除临时规避、auto=2 1367/0；引擎/设计器双方 closed；测试/性能报告已归档 design/test-reports/）**
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261225001（设计器 closed（2026-12-26 联调闭环，临时规避已移除）/ 引擎 closed（独立代码检视三轮通过，已交付））
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261225001（本 CR 引擎分析/设计记录）
> 类型：bug（大文件程序化选区/光标/全选触发整篇文本测量阻塞）
> 来源：设计器月度清单 CR20261225001（2026-12-25 大文件打开 `layouts/main_layout.json` 阻塞发现、临时规避、B1 `Ctrl+A` 独立检视补充与最终验证）；设计器报告 `Temp/代码编辑工作区视觉验收3项修复报告.md`
> 关联：`design/CR20261224001_CodeEditor_Design.md`（v1.12）、`src/EditBox.cpp`、`include/EditBox.h`、`src/CodeEditor.cpp`、`include/CodeEditor.h`
> 约束：**本 CR 已通过设计器评审（2026-12-25，无阻塞项）与用户确认（2026-12-26），进入实施**；不新增/改名公开 C ABI、Binding、PropertyNames、schema 键；引擎不修改设计器仓库（设计器仓只读，仅 `release/` → `subModules/UICornerstone/` 交付同步通道）。

## 1. 背景与问题现状

- 设计器打开 `layouts/main_layout.json`（161,097 字节 / 2,524 行）时界面挂死；最小探针定位到 `CodeEditor::OpenFile` 的程序化光标恢复：binding `EditBoxSetSelection` → C ABI `UICornerstone_EditBoxSetSelection` → `EditBox::setSelection`。
- 设计器只读定位的根因（引擎源码核对）：
  - `EditBox::setSelection`（`src/EditBox.cpp:735-740`）直接写 `m_selectionStart/m_selectionEnd/m_cursorPosition` 后调用 `updateTextOffset()`（`:739`）。
  - `EditBox::updateTextOffset`（`src/EditBox.cpp:253-299`）在 `:267` 调用 `getTextWidth(getDisplayText())`；`getTextWidth`（`:191-196`）调用 `TextRenderer::measureText(Font*, const std::string&)`（`include/TextRenderer.h:36`）。SDL_ttf 路径经 `TTF_CreateText` + `TTF_GetTextSize` 对**整篇文本**同步排版；含换行时耗时为 `字节数 × 行数` 近似超线性增长。
  - 设计器探针 `Temp/open_probe` 实测：单行 16KiB 约 15–40ms；带换行 16KiB 约 1.1–3.5s；64KiB >5s 超时；161KB/2,524 行阻塞数分钟。
- `CodeEditor::draw`（`src/CodeEditor.cpp:1723` 起，实施后当前行号；修复前旧行号 1718）使用独立行索引/视口（`ceComputeViewport`、`m_scrollX/m_scrollY`、`ceDrawTextRuns` 等），**不读取 `EditBox::m_textOffsetX/m_textOffsetY` 或 `m_offset*` 签名**；`CodeEditor::setText`（`:483-496`，修复前旧行号 478-491）也不调用 `updateTextOffset`。但 `CodeEditor` 继承 `EditBox` 的公开选区 API 中，`setSelection`/`selectAll` 仍触发整篇测量（`clearSelection` 本身不调用 `updateTextOffset`）。
- 设计器临时规避（closed）：`CodeEditor::SetEditorCursor` 用 `CanRestoreEditorCursor` 估算 `bytes × lines ≤ 400000` 才调用 `EditBoxSetSelection`；超出预算时跳过程序化光标调用并进入延迟光标保护（暂锁只读、记录目标光标、提示，用户点击/方向键后恢复）；`auto=2` 增加大 JSON 回归（最终 auto=2 Debug/Release **1364/0**、auto=1/3/4/5/6 通过、strict PASS、发布包哈希 `9920ccfa…`）。
- 独立代码检视补充 B1：`CodeEditor::handleEvent` 的 `Ctrl+A` 分支（`src/CodeEditor.cpp:1957-1959`，实施后当前行号；修复前旧行号 1952-1954；`case KeyCode::A: selectAll(); return true;`）不检查 `isReadOnly()`，直接调用 `EditBox::selectAll`（`src/EditBox.cpp:728-733`）同样触发整篇测量；延迟保护期间/恢复后按 `Ctrl+A` 仍可卡顿。设计器无法拦截引擎内部键盘派发，已将该路径纳入本 CR 验收并在用户手册/设计/报告/月度清单标注残留限制。

## 2. 根因分析

### 2.1 调用链

```
设计器 SetEditorCursor / 打开/切页签/外部重载/回滚/RevealSymbol
  → Binding EditBoxSetSelection / EditBoxSelectAll
  → UICornerstone_EditBoxSetSelection / SelectAll（src/UICornerstoneAPI.cpp:3780-3792）
  → EditBox::setSelection / selectAll（src/EditBox.cpp:728-740）
  → updateTextOffset()（:739/:732，非虚）
  → getTextWidth(getDisplayText())（:267 → :191-196）
  → TextRenderer::measureText(Font*, 整篇文本) → TTF_CreateText/TTF_GetTextSize
```

`CodeEditor` 自己处理鼠标/键盘编辑/绘制时使用 `ceHitTestText`/`ceDrawCursor`/`ensureCursorVisible`/`ensureCursorHorizontalVisible`/`m_scrollX/Y`，不走上述链路；**只有继承的公开选区/全选/属性辅助入口**把 `EditBox` 的整篇排版测量带入 `CodeEditor`。

### 2.2 CodeEditor 继承路径中的 `updateTextOffset()` 入口审计（修复前）

> 注：本表 `src/CodeEditor.cpp` 行号已按实施后当前源码刷新（v1.8 起，v1.9/v1.10 保持一致）：`CodeEditor::updateTextOffset()` 空覆写位于 `:478-481`（注释 :478-479、定义 :480、空函数体 :481），原 `:478` 起入口整体下移 5 行；行为描述保留修复前状态/修复落点对照。

| 入口 | 当前位置 | `CodeEditor` 现状 / 修复前问题 |
|---|---|---|
| `EditBox::setSelection` | `src/EditBox.cpp:735-740` | `CodeEditor` 未覆写（非虚）；调 `updateTextOffset` → 整篇测量（主阻塞） |
| `EditBox::selectAll` | `src/EditBox.cpp:728-733` | 同上；`CodeEditor::handleEvent` Ctrl+A（当前 `:1957-1959`；修复前旧行号 1952-1954）直接调用，readOnly 也可触发 |
| `EditBox::clearSelection` | `src/EditBox.cpp:742-745` | 仅清零选区字段，本就不调 `updateTextOffset`；保持 |
| `EditBox::setPasswordMode` | `src/EditBox.cpp:719-722` | 非虚，调 `updateTextOffset`；经由 C ABI `SetBool("password-mode")`/继承属性可达 |
| `EditBox::setPlaceholder` | `src/EditBox.cpp:710-713` | 非虚，调 `updateTextOffset`；CodeEditor 无 schema placeholder，但 C ABI/C++ 继承入口可达 |
| `EditBox::setAlignmentMode` | `src/EditBox.cpp:804-808` | 非虚，调 `updateTextOffset`；继承入口可达 |
| `EditBox::setText` / `setFont` / `setFontSize` / `setRect` / `setMargin` / `setContentPadding` / `refreshScaleWith` / `create` / `update` / `draw` / `onFocusGained` / `onFocusLost` | `src/EditBox.cpp` 各调用点（`:62,87,244,313,337,452,471,539,586,609,616,624,651,681,703,712,721,732,739,791,801,807,842,848,853,858`） | `CodeEditor` 已覆写这些入口（`src/CodeEditor.cpp:102,483,1133,1149,1165,1171,1177,1184,1218,1252,1258,1723` 等，实施后当前行号；修复前旧行号 102,478,1128,1144,1160,1166,1172,1179,1213,1247,1253,1718），不调用 `EditBox::updateTextOffset`；字体/缩放/重排走独立行索引/缓存。构造期基类构造函数内 `src/EditBox.cpp:62` 单次对空文本调用除外（不可覆写、非选区/用户入口且不影响本方案） |
| `EditBox::ensureTextOffset` | `src/EditBox.cpp:224-245` | 仅在 `EditBox::draw` 调用；`CodeEditor::draw` 覆写，不调用 |
| `EditBox::getCursorX` / `getCursorFromPosition` | `src/EditBox.cpp:247-251,198-222` | 仅基类绘制/鼠标命中路径使用；`CodeEditor` 使用 `ceMeasurePrefixLogical`/`ceHitTestText`，不调用 |

- 结论：`CodeEditor` 从未消费 `m_textOffsetX/Y` 与 `m_offset*` 签名（生产代码中这些字段仅在 `include/EditBox.h` 与 `src/EditBox.cpp` 定义/使用：`updateTextOffset` 写入，`getCursorFromPosition`/`getCursorX`/`EditBox::draw` 读取 `m_textOffsetX/Y`；另 `test/test_editbox_offset.cpp` 通过测试宏直接读取 `eb->m_textOffsetY` 做偏移回归）；修复应让 `CodeEditor` 对 `updateTextOffset` 采取空实现/轻量 no-op，并让继承方法通过虚派发到达；`EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 的默认实现与行为保持不变。

## 3. 目标与非目标

### 3.1 目标

1. **消除 CodeEditor 整篇文本测量**：`CodeEditor` 的 C ABI/C++ 程序化选区/光标（`EditBoxSetSelection`/`EditBoxSelectAll`/`EditBoxClearSelection`）、`Ctrl+A`（含 readOnly 下全选）、以及继承的 `setPasswordMode`/`setAlignmentMode`/`setPlaceholder` 均不触发 `TextRenderer::measureText(Font*, 整篇文本)`；选区/光标更新为 O(1)（仅字段写入/既有轻量状态）。
2. **大文件可用性**：对 161,097 字节 / 2,524 行确定性样本（CR 报告时的设计器 `main_layout.json` 规模；不实时读取设计器仓库），程序化设置光标到 0/中间/末尾、选区、`selectAll`、`clearSelection`、`Ctrl+A`（正常/只读）单次调用达到 Release ≤100ms、Debug ≤500ms（测试硬门禁见 §6.1 T2/T8），不阻塞界面。
3. **行为保持**：
   - `EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 的 `updateTextOffset` 行为、滚动/选区/占位符/密码模式完全不变；
   - `CodeEditor` 文本、选区/光标值、绘制/滚动/当前行/样式 span/焦点/IME/只读语义与现有实现一致；程序化选区不额外改变 `m_scrollX/Y`（与现状一致，设计器自管滚动保存/恢复）；
   - `Ctrl+A` 在可编辑与只读状态下都允许全选（只读=禁编辑、保留选择/复制/滚动/光标，P0-83），不修改文本、不触发 `text-changed`、不清 span；
   - 程序化/键盘选区不触发 `text-changed`、不重建行索引/不清后端文本缓存。
4. **零公开接口变更**：不新增/改名 C ABI、Binding、PropertyNames、schema 键或布局字段；`release/include` 内容不变；C ABI/Binding 兼容。
5. **回归与交付**：新增专项测试（C ABI + C++ 直接调用 + Ctrl+A 正常/只读 + 三后端 Debug/Release + 计时证据）、既有 `CodeEditor`/主题/EditBox 专项与全量回归通过；同步用户手册/文档/设计记录/release/submodule，并完成独立代码检视闭环。

### 3.2 非目标

- 不重构/优化 `EditBox::updateTextOffset` 自身算法（例如用缓存/增量测量替代整篇测量）；`EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 保留既有行为。
- 不改变 `TextRenderer`/SDL_ttf/SFML/raylib 测量接口或全局字体缓存策略。
- 不新增 CodeEditor 专用选区/光标 C ABI/Binding API；不把 `setSelection`/`selectAll` 等改名为公开新契约（只会虚化内部 protected `updateTextOffset` 并由 `CodeEditor` 覆写）。
- 不在程序化 `setSelection`/`selectAll` 时引入 `ensureCursorVisible`/`ensureCursorHorizontalVisible`/滚动变化（现状不滚动；设计器 `SetEditorCursor` 外层保存并恢复滚动；避免 `Ctrl+A` 跳到底部等行为变化）。
- 不改变 `ReadOnly` 拦截规则；不改变 `Ctrl+A` 选择全部语义（只优化耗时）。
- 不改任何 schema/PropertyNames/Binding 头；不修改设计器代码或删除设计器临时规避（由设计器在引擎交付后执行并复验）。
- 不新增/重拍截图（无视觉变化）。

## 4. 方案设计

### 4.1 方案对比

| 方案 | 描述 | 优缺点/结论 |
|---|---|---|
| **A（推荐）虚化 `EditBox::updateTextOffset` + `CodeEditor` 空覆写** | `include/EditBox.h:70` 改为 `virtual void updateTextOffset();`；`include/CodeEditor.h` 声明 `void updateTextOffset() override;`；`src/CodeEditor.cpp` 提供空实现（注释说明 CodeEditor 自管视口/滚动且不读 `m_textOffsetX/Y`） | 改动最小（1 个虚函数 + 1 个空覆写）；所有继承入口（现有 5+ 个及未来经虚派发的入口）自动走 CodeEditor 覆写；`EditBox` 默认实现/其它控件零改动；**采用** |
| B 虚化/覆写 `setSelection`/`selectAll`/`clearSelection`/`setPasswordMode`/`setAlignmentMode`/`setPlaceholder` 等 | 逐个入口在 CodeEditor 中覆写直接写字段 | 需要多个 vtable 槽/重复字段逻辑，容易漏掉未来继承入口；比 A 更多改动面；**不采用** |
| C 优化 `EditBox::updateTextOffset`/整篇测量算法 | 只测前缀/缓存单行宽度/让 measureText 支持多行更快等 | 改动范围大，影响所有基类控件及三后端文本测量正确性；本 CR 只需 CodeEditor 跳过无用路径；**不采用（可另立性能 CR）** |
| D 拆分 `EditBox`/`TextArea` 继承结构引入独立基类 | 彻底移除 CodeEditor 对 EditBox 选区/尺寸字段依赖 | 架构重构、回归面巨大；**不采用** |

### 4.2 实施落点（方案 A）

1. `include/EditBox.h:70`：`protected: virtual void updateTextOffset();`（仅加 `virtual`；实现体 `src/EditBox.cpp:253-299` 不变）。
2. `include/CodeEditor.h`：在 `protected` 区声明 `void updateTextOffset() override;`（现有受保护 helper 声明区，位于 `public:` 构造/覆盖入口之前；不要放入 `public` 覆盖入口区）。
3. `src/CodeEditor.cpp`：实现
   ```cpp
   void CodeEditor::updateTextOffset() {
       // CR20261225001：CodeEditor 自管行索引/视口/滚动（ceComputeViewport/m_scrollX/Y），
       // 不读取 EditBox::m_textOffsetX/Y；跳过整篇文本 measureText。
   }
   ```
   （无字段写入、无 `ensureCursor*` 调用；保持现有选择/滚动语义。）
4. **不改动**：`EditBox::setSelection/selectAll/clearSelection/setPasswordMode/setAlignmentMode/setPlaceholder` 方法体；`CodeEditor::handleEvent` Ctrl+A 分支（仍调用 `selectAll`，现在为 O(1)）；`EditBox::updateTextOffset` 默认实现；`EditBox::ensureTextOffset`；`TextRenderer`；`UICornerstoneAPI.cpp`/Binding 选区封装；schema/PropertyNames。
5. 入口覆盖：
   - C ABI `UICornerstone_EditBoxSetSelection`/`SelectAll`/`ClearSelection` → `EditBox*` 虚派发 `updateTextOffset` → `CodeEditor` 空覆写；
   - C++ `CodeEditor::setSelection/selectAll/setPasswordMode/setAlignmentMode/setPlaceholder`（继承 EditBox 方法）→ 同上；
   - `CodeEditor::handleEvent` Ctrl+A（`case KeyCode::A: selectAll();`）→ 同上；readOnly 下同样全选快速完成；
   - `EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 对象虚派发仍进入 `EditBox::updateTextOffset`，行为/性能不变。

### 4.3 行为矩阵

| 操作 | 修复前（CodeEditor 大文本） | 修复后 |
|---|---|---|
| `EditBoxSetSelection(ce, 0/mid/end)` | 写字段后 `updateTextOffset` 整篇 `measureText`，161KB/2524 行阻塞数分钟 | O(1) 写字段（start/end/cursor 语义不变）；不调用整篇测量；选区绘制仍按 CodeEditor 行索引/视口 |
| `EditBoxSelectAll(ce)` / `selectAll()` | 同源整篇测量 | O(1) 设置 `0..text.size()`、cursor=end；快速返回；不改文本/滚动/span |
| `EditBoxClearSelection(ce)` | 仅清选区（原本无测量） | 不变；`m_selectionStart/End=cursor`，光标值保持 |
| `CodeEditor::handleEvent` Ctrl+A（可编辑/只读） | `selectAll()` → 整篇测量；readOnly 也卡顿（B1） | 仍 `return true` 并全选（0..len/cursor=len）；不检查 readOnly（只读允许选择）；O(1)，无 `text-changed`/无编辑 |
| `setPasswordMode` / `setAlignmentMode` / `setPlaceholder`（继承入口） | 调 `updateTextOffset` → 整篇测量 | 虚派发到 CodeEditor 空覆写；仅字段变化，不测量 |
| `setText`/输入/退格/Del/回车/粘贴/剪切/字体/字号/缩放/矩形/焦点 | 既有 CodeEditor 独立路径，不调用 `EditBox::updateTextOffset` | 不变（继续按行索引/缓存刷新/滚动/字形） |
| `EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 的选区/全选/文本偏移 | 使用 `EditBox::updateTextOffset` 原生行为 | 完全不变（默认虚实现） |
| 滚动位置/选区/当前行/样式 span/焦点/IME | 现有行为 | 不变；程序化 `setSelection`/`selectAll` 不改变 `m_scrollX/m_scrollY`（与修复前有效行为一致） |

## 5. 兼容、风险与限制

1. **C++ vtable 变化**：`EditBox` 新增 virtual `updateTextOffset`（`EditBox.h` 为内部核心头，不在 `release/include`）；核心库与依赖核心 C++ 源码的宿主需同批重编译（与 CR20261224001 `EditBox::setText` 虚化同类的源码锁步）；C ABI/Binding 头/函数与 `release/include/PropertyNames.h` 不变。
2. **行为不变性**：`CodeEditor::updateTextOffset` 空实现仅跳过从未被 CodeEditor 读取的 `m_textOffsetX/Y/m_offset*` 更新；`m_textOffsetX/Y` 在 CodeEditor 中没有绘制/命中/滚动读取点（已全仓审计）。若未来 CodeEditor 代码引用这些字段，须改为使用 `m_scrollX/m_scrollY` 或恢复对应逻辑。
3. **不滚动**：不调用 `ensureCursorVisible`/`ensureCursorHorizontalVisible`，避免改变 `setSelection`/`Ctrl+A` 的当前可视区行为；设计器 `SetEditorCursor` 自行保存/恢复 `scroll-x/scroll-y`。
4. **只读语义**：`Ctrl+A` 维持“只读可全选/复制”（P0-83），不是编辑入口；只读拦截编辑（TextInput/Return/Backspace/Del/Ctrl+V/X）不在本 CR 改变。
5. **继承入口遗漏风险**：通过虚化 `updateTextOffset`，不仅覆盖当前 `setSelection/selectAll/setPasswordMode/setAlignmentMode/setPlaceholder`，也自动覆盖未来任何经 `EditBox` 默认实现调用 `updateTextOffset` 的继承路径；`CodeEditor` 已覆写且不应回到 `EditBox::updateTextOffset` 的入口在 §2.2 表列明。测试覆盖当前全部已知入口（§6 T2–T7）。
6. **无障碍/运行环境**：测试在字体已加载（`getFont()!=nullptr` 且 `getLoadedFontPixelSizeForTest()>=0`）后计时；字体未加载时旧路径 `getTextWidth` 也会快速返回，不能验证根因，故测试必须等待字体就绪并绘制/更新。
7. **设计器临时规避**：引擎交付后设计器可移除 `CanRestoreEditorCursor`/延迟光标保护与 `docs` 中 Ctrl+A 限制提示，并复验大文件打开/切页签/RevealSymbol/`Ctrl+A`；引擎不修改设计器仓。
8. **schema/属性/文档键**：无变更；`docs` 仅文字说明/示例更新，无截图。

## 6. 自动化测试与验收计划

### 6.1 新增专项测试

新增 `test/test_cr_code_editor_large_selection.cpp`（注册 `test/CMakeLists.txt`，`TestRunMain`，支持 `auto=5`；窗口测试带 `timeout`），使用固定合成的 161,097 字节 / 2,524 行确定性样本（按 CR 报告时规模构造，不实时读取设计器仓库；设计器当前 `main_layout.json` 大小可随编辑变动，仅量级参考）。样本另包含至少一条 >200 字符长行（确保水平滚动范围非零）。在 `create()` 后运行帧循环/渲染直至字体就绪，再断言 `text.size()==161097`、`getTotalLines()==2524`、`getFont()!=nullptr` 且 `getLoadedFontPixelSizeForTest()>=0`，之后才开始计时。计时口径：每项操作记录单次冷调用与 3 次重复，取**最大值**与硬门禁比较并打印中位数/最大值；计时窗口只包含被测 C ABI/C++/`handleEvent` 调用，不含 161KB 文本/选区内容全量比对、测试向量准备、焦点设置或打印。T8 报告打印样本构造参数（161,097B/2,524 行/长行长度）、字体就绪状态与每项明细。**硬门禁：Release 单次最大值 ≤100ms，Debug 单次最大值 ≤500ms**（每项操作独立判定；旧实现秒级/分钟级会失败）。

| 编号 | 场景 | 关键断言 |
|---|---|---|
| T1 | 样本准备/字体就绪 | `create()` + 帧循环/渲染至字体就绪后断言：161,097B、2,524 行（含 >200 字符长行使 scrollX 可非零）；`getFont()!=nullptr` 且 `getLoadedFontPixelSizeForTest()>=0`；文本/行数正确；此后再开始计时 |
| T2 | C ABI `EditBoxSetSelection` 大文本 | 前置：将 >200 字符长行放在首屏可视范围（或先绘制/测量该行），提交 1 个样式 span，确认水平滚动条可见且 range>0（长行确实已测量，避免 `setScrollX` 被夹取为 0）后再设置并断言 `scrollX>0`、`scrollY>0` 并记录滚动快照；依次设置光标/选区到 0、中间（第 1262 行附近小选区，如 `[mid, mid+8)`）、末尾；记录每次耗时；断言返回 1、`UICornerstone_EditBoxGetCursorPosition`/`UICornerstone_EditBoxHasSelection` 正确，选中字节由 C++ `getSelectedText()` 校验（无 C ABI getter，全文/选区内容比对置于计时外）；`getText()` 不变（全文比对置于计时外）、`scrollX/scrollY` 与快照一致（非零基线）、`isFocused()` 不变、`textChanged` 计数 0、`layoutRebuildCount` 不变、span 数==1；每项 Release/Debug 最大值满足硬门禁（≤100ms / ≤500ms） |
| T3 | C ABI `EditBoxSelectAll` + `EditBoxClearSelection` | 前置同 T2（span=1、长行已测量且水平滚动条 range>0 后的非零 scrollX/Y 快照）；`SelectAll` 后 `HasSelection()==1`、cursor==text.size()、选中文本长度/内容正确（计时与全文/选区比对分离）；`ClearSelection` 后 `HasSelection()==0`、cursor 保持；均不改变文本/滚动快照/span 数==1/`text-changed`；耗时门槛同 T2 |
| T4 | `CodeEditor::handleEvent` Ctrl+A（正常与只读） | 前置：控件 `setVisible(true)`、`setEnable(true)`、操作前 `setFocused(true)`（确保 `m_enable && m_visible && m_focused`；`setFocused(true)` 同步置位并投递 ON_FOCUS 自定义事件，测试不依赖该事件被帧循环消费），清选区，提交 1 个 span，并基于已测量长行/水平滚动条 range>0 建立非零 scrollX/Y 快照；发送 `EventType::KeyDown` + `KeyCode::A` + `KeyMod::Ctrl`（焦点/清选区/结果校验不计时）。可编辑与 `setReadOnly(true)`（仍保持聚焦）两种状态下均返回 true、全选 `0..len`、cursor==len、文本不变、`text-changed` 计数 0、行索引不变、span 数==1、滚动与快照一致；每项最大值满足 T2 硬门禁；只读下清选区→Ctrl+A 连续执行（冷调用+3 次重复共 4 次）仍快速；只读且聚焦时发送 `TextInput` 断言返回 false、文本/光标/选区不变（回归）。T4 结束后显式恢复 `setReadOnly(false)` 并重新建立选区/滚动/焦点基线，再进入 T5/T6，避免子用例顺序耦合 |
| T5 | CodeEditor 继承属性入口（运行时；非 schema 键） | C++/C ABI 两路：先确认 `passwordMode=false`、`AlignmentMode prev = getAlignmentMode()` 且 `prev != AlignmentMode::AM_CENTER`（默认 `AM_MID_LEFT`）、`placeholder` 为空；分别调用 `setPasswordMode(false→true→false)`（C ABI `SetBool("password-mode")`）、`setAlignmentMode(AlignmentMode::AM_CENTER)`（C ABI `SetEnum("align", PropertyNames::kAlignLowerCenter)`；仅 alignment 有同值 early-return，需先确保异值），C++ 用 `setAlignmentMode(prev)` / C ABI 用 `SetEnum("align", alignmentModeToString(prev))`（默认即 `PropertyNames::kAlignLowerMidLeft`）恢复；`setPlaceholder("large")` 后恢复空串（C ABI `SetString("placeholder")`；与 passwordMode 均无 early-return）。恢复前中间态断言：password 为 true、`getAlignmentMode()==AlignmentMode::AM_CENTER`、`getPlaceholder()=="large"`（C++/C ABI 两路；C ABI 各 setter 返回 1）；各计时，以 161KB 样本耗时阈值作为未触发整篇测量的代理断言（无独立内部计数），断言 C ABI `SetBool/SetEnum/SetString` 均返回 1、各项恢复后 `isPasswordMode()==false`、`getAlignmentMode()==prev` 且 `getPlaceholder().empty()`（恢复检查），且每次调用前后记录并校验文本/选区/光标/滚动/焦点均保持不变、每项最大值满足 T2 硬门禁 |
| T6 | C++ 直接调用与小型文本回归 | 小文本 `"hello\nworld"` 上直接 `setSelection(1,3)`/`selectAll`/`clearSelection` 的选区、光标、绘制选择高亮不回归；`setText` 后先 `resetPerfCountersForTest()` 建立基线；`setVisible(true)`/`setEnable(true)`/`setFocused(true)` 后发送 `Ctrl+A` 在只读/非只读下行为一致（结束显式恢复 `readOnly=false`）；`CodeEditor::draw` 后选区/当前行像素正常：使用固定选区/当前行颜色与固定可视行，沿用 `test_cr_code_editor.cpp` 既有 `pixelAt`/`countColorInRect` 读取方式（先 `flush` 再读回），不依赖三后端抗锯齿/字体差异；像素绘制验证放在计时窗口外；`layoutRebuildCount` 不因选区变化增加 |
| T7 | 其它 EditBox 派生控件默认路径回归 | `EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 的 `setSelection`/`selectAll`/`clearSelection` 选区/光标/文本行为与既有测试一致；无 `updateTextOffset` 覆写（未新增虚覆写隐藏默认实现）由源码核对+既有测试确认；不做严格耗时门禁 |
| T8 | 计时报告 | 打印样本构造参数（161,097B/2,524 行/长行长度）、字体就绪状态、每项操作耗时（ms，冷调用及 3 次重复中位数/最大值）到 stdout/日志；计时与 161KB 文本/选区内容全量比对、测试向量准备分离；统一硬门禁为每项操作最大值 Release ≤100ms、Debug ≤500ms；实现完成后将参考机实测记录汇总归档到 `design/test-reports/CR20261225001_SelectionPerf.md`（原始日志见 Temp）并回填设计/history |

- `test_release_binding_probe` 增补：仅验证当前构建/交付 DLL（使用 `release/binding/include` 头运行 Debug/Release probe）上 Binding 选区/光标封装成功路径与返回值正确（`EditBoxSetSelection`/`EditBoxSelectAll`/`EditBoxClearSelection`/`EditBoxHasSelection`/`EditBoxGetCursorPosition`）。这些既有 EditBox 选区 Binding 封装（`binding/src/UICornerstone.cpp:911-929`，含末尾 `}`）无缺符号空指针守卫，本 CR 不修改 Binding 源码，也不新增其旧 DLL 缺符号断言（保留其它既有符号的缺符号检查）。
- 新增测试纳入 `testing_scripts/run_regression.sh` 扫描（`build/test/Debug`），全量回归通过。

### 6.2 回归与发布验证

- 新专项测试 **SDL3 / SFML / raylib × Debug / Release** 均完整执行 T1–T7 断言及 T8 计时输出/报告（含计时硬门禁；SDL3 另留存完整基准报告 `design/test-reports/CR20261225001_SelectionPerf.md`）。
- 既有专项：`test_cr_code_editor`（保持 161/161）、`test_cr_theme_explicit_text`（107/107）、`test_editbox`、`test_editbox_offset`、`test_gaps_cabi`（EditBox 选区 C ABI）、`test_cr_theme`、`test_release_binding_probe` 通过。
- 全量 SDL3 Debug `bash testing_scripts/run_regression.sh` 0 FAILED（新增后预计 120 项）；`build/tools` ctest 73/73；Release 三后端核心 DLL 构建并同步 `release/` 与设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`）；`check_release_headers.py --submodule-root` PASS（801 常量，header 不新增）；release validator strict 正/负例回归；docs 与 release/docs/submodule docs 镜像一致。
- 实施后按 `AGENTS.md` 启动独立代码检视会话，范围覆盖源码、测试、schema/构建脚本、发布产物、设计文档、用户手册页面/截图/导航与索引；如有问题修改后启动新独立会话复检，直至无问题；检视结论同步设计/requirements/history。

## 7. 用户手册与文档更新计划

| 文档 | 更新内容 |
|---|---|
| `docs/controls/code-editor.html` | 在 4.5.2.2 命中/性能小节补充选区/光标快速语义；4.5.7 方法表引导语改为“核心类及其继承自 `EditBox`/`TextArea` 的公开方法”，补 `setSelection`/`selectAll`/`clearSelection`/`hasSelection`/`getSelectedText`/`getCursorPosition` 说明：`setSelection`/`selectAll`/`clearSelection`/`hasSelection`/`getCursorPosition` 五个运行时继承 C++ 方法对应 C ABI/Binding `EditBoxSetSelection/EditBoxSelectAll/EditBoxClearSelection/EditBoxHasSelection/EditBoxGetCursorPosition`；`getSelectedText` 仅 C++（无 C ABI/Binding getter）；4.5.6 C ABI 示例新增 `UICornerstone_EditBoxSetSelection`/`EditBoxSelectAll` 调用并保持可运行。明确：程序化选区/光标 API 与 `Ctrl+A` 不执行 `EditBox` 整篇文本排版测量；大文件（16 万字节/2,500+ 行）按验收门禁完成（Release 单次最大值 ≤100ms，通常毫秒级；Debug 单次最大值 ≤500ms，门禁口径须一并注明）；只读状态下 `Ctrl+A` 仍允许全选（不可编辑），选区变化不改变文本/样式 span/滚动/焦点且不触发 `text-changed`。仅运行时继承入口（C++ `setPasswordMode`/`setAlignmentMode`/`setPlaceholder`；C ABI `SetBool("password-mode")`/`SetEnum("align")`/`SetString("placeholder")`）在 CodeEditor 上不触发文本偏移测量，须与声明式 schema 区分；`code-editor` 声明式 schema 仍不包含这些键，strict 仍拒绝（保持同页既有声明式限制说明不变） |
| `docs/appendix/capi.html` | `UICornerstone_EditBoxSetSelection/EditBoxSelectAll/EditBoxClearSelection/EditBoxHasSelection/EditBoxGetCursorPosition` 说明补注：对 `code-editor` 控件选区写入/查询为快速路径（不触发整篇文本测量；查询本无测量），对 `edit-box`/`text-area`/`combo-box`/`numeric-up-down` 保持既有选区/滚动行为 |
| `docs/appendix/binding.html` | `EditBoxSetSelection/EditBoxSelectAll/EditBoxClearSelection/EditBoxHasSelection/EditBoxGetCursorPosition` 说明同步 CodeEditor 快速路径注记；示例保持现有 API 可运行 |
| `design/CR20261224001_CodeEditor_Design.md` | 实施后升 v1.9：§3.1/§3.4 补充“继承 `EditBox::updateTextOffset` 虚化并由 CodeEditor 空覆写，程序化选区/Ctrl+A 不做整篇测量”；§6.2 增补大文件选区性能回归；§10/§11 追加 CR20261225001 记录与修订行（不改 §4.2 样式区间契约章节） |
| `README.md`、`design/API_Mapping_Table.md` | `README.md` 测试清单/回归说明新增 `test_cr_code_editor_large_selection`；API 映射表无需新增接口（可在 `EditBox` 选区 API 注记 CodeEditor 快速路径/无新 API） |
| `design/CR20261225001_CodeEditor_Selection_TextMeasure_Design.md`、`requirements/UICornerstone_配合修改清单_2026-12.md`、`design/guidelines/history.md` | 实施后补实现/测试/基准/发布/检视记录与状态；设计器联调后由设计器移除临时规避并复验大文件打开/切页签/`Ctrl+A` |
| 截图/示例/导航 | 无视觉外观变化，不新增/不重拍截图；现有 CodeEditor 5 张截图与布局保持有效；新增示例仅使用现有 C ABI/Binding API；无新增页面，导航/索引无需变更 |

## 8. 实施拆分与评审确认

### 8.1 实施步骤（已评审通过，2026-12-26 启动实施）

1. 代码：`include/EditBox.h` 虚化 `updateTextOffset`；`include/CodeEditor.h`/`src/CodeEditor.cpp` 增加空覆写；不改 `EditBox` 既有方法体与其他控件路径；保持编码 UTF-8 BOM。
2. 测试：新增 `test/test_cr_code_editor_large_selection.cpp` 并注册 CMake；`test_release_binding_probe` 增补；跑 SDL3 后三后端 Debug/Release、全量回归、tools ctest/strict、Release 基准报告。
3. 文档/发布：更新 code-editor/capi/binding 文档、README、CR20261224001 设计 v1.9；三后端 Release DLL 同步 release/submodule；headers/validator 验证；启动独立代码检视并闭环。
4. 设计器联调：设计器接入新 DLL 后移除/缩窄 `CanRestoreEditorCursor`/延迟光标保护与 Ctrl+A 限制提示，复验大文件打开/切页签/RevealSymbol/Ctrl+A 与 Debug/Release 回归。

### 8.2 设计器与用户评审确认（已全部确认）

确认记录：设计器评审 2026-12-25 结论**通过（无阻塞项）**（`D:/GitSpace/CornerstoneDesigner/Temp/CR20261225001_设计器评审意见.md`），下列 5 项全部确认；用户 2026-12-26 指示按评审意见刷新设计并启动实施。

1. **方案范围（已确认）**：确认采用方案 A（仅虚化 `EditBox::updateTextOffset` 并在 CodeEditor 空覆写），不改 `EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 的默认文本偏移/测量行为，也不新增专用选区 ABI。
2. **不自动滚动（已确认）**：确认程序化 `setSelection`/`selectAll`/`Ctrl+A` 不增加 `ensureCursorVisible`/滚动变化（保持既有有效行为；设计器自行保存/恢复 `scroll-x/y`；Ctrl+A 不跳到底部）。
3. **性能验收口径（已确认）**：确认 161,097B/2,524 行固定合成样本；每项操作（选区/全选/清选区/Ctrl+A/继承属性入口）单次冷调用及 3 次重复的最大值满足硬门禁 Release ≤100ms、Debug ≤500ms；计时仅包含被测 C ABI/C++/`handleEvent` 调用，不含内容比对/焦点设置/打印；实现报告记录中位数/最大值。
4. **Ctrl+A/只读（已确认）**：确认只读状态仍允许 `Ctrl+A` 全选（P0-83，禁止编辑不变），不将只读作为拦截条件；设计器可在交付后移除相关残留限制文档。
5. **文档范围（已确认）**：确认更新 `docs/controls/code-editor.html`、`docs/appendix/{capi,binding}.html`、README 及 CR20261224001 设计交叉引用；无视觉变化，不新增/重拍截图；不改 schema/PropertyNames。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-25 | 初稿（待设计器与用户评审，未实施）：分析 CR20261225001（设计器大文件 `main_layout.json` 打开阻塞根因：`EditBox::setSelection/selectAll` → `updateTextOffset` → 整篇 `measureText`；`CodeEditor` 不使用 `m_textOffsetX/Y`；B1 `Ctrl+A`/readOnly 同源）；比较 A/B/C/D 方案，采用虚化 `EditBox::updateTextOffset` + CodeEditor 空覆写；列入口审计、行为矩阵、兼容风险、161KB/2524 行三后端/绑定/计时测试计划、用户手册/文档计划与 5 项待评审确认 |
| v1.1 | 2026-12-25 | 独立文档检视第一轮发现 3 项阻塞并全部修正：①Binding probe 仅验证成功路径、不新增既有选区封装缺符号断言且不改 Binding 源码；②T4/T6 补焦点/可见/启用前置条件与只读 TextInput 回归、T2 纠正 C ABI getter 名称；③修正 m_textOffset 生产/测试使用与 clearSelection 不测量的源码事实。同步吸收非阻塞建议：章节交叉引用、protected 声明位置、性能门禁统一（每操作最大值 Release≤100ms/Debug≤500ms）、固定样本说明（不实时读取设计器当前文件）、T5 异值前置与无计数器代理说明、Binding/C ABI 补注覆盖查询函数、文档落点与导航无需变更、CR24001 交叉引用避开 §4.2、措辞修正；待复审与用户评审 |
| v1.2 | 2026-12-25 | 独立文档检视第二轮发现 2 项阻塞并修正：①T4/T6 更正守卫字段 `m_enable && m_visible && m_focused` 并明确 `setEnable(true)`；T5 改 `AlignmentMode::AM_CENTER`、保存/恢复 `AlignmentMode prev` 并明确仅 alignment 有同值 early-return，补 C ABI `password-mode`/`align`/`placeholder` 运行时入口；②§7 手册计划明确仅运行时继承入口不走文本偏移测量，`code-editor` 声明式 schema 仍不含 `password-mode`/`align`/`placeholder` 且 strict 拒绝，C ABI 键为 `align`（非 `alignment`）。同步吸收：Binding 无守卫封装区间 `911-929` + `EditBoxHasSelection` + 当前构建/交付 DLL 口径；T2/T3/T4 非零 scrollX/Y（长行）与 span=1 基线；T6 `setText` 后 `resetPerfCountersForTest`；T1 字体就绪后计时；4.5.7 引导语/`getCursorPosition`；派生类列表补 `InlineEditBox`；待复审与用户评审 |
| v1.3 | 2026-12-25 | 独立文档检视第三轮发现 2 项阻塞并修正：①T5 C ABI 对齐值改用实际存在的 `PropertyNames::kAlignLowerCenter`（AM_CENTER）并明确恢复方式（C++ `setAlignmentMode(prev)` / C ABI `alignmentModeToString(prev)`，默认 `PropertyNames::kAlignLowerMidLeft`），断言改“保持不变”；②v1.2 修订行移除对 T6 的基线误列，改为仅 T2/T3/T4 非零 scrollX/Y 与 span=1，T6 保留 `resetPerfCountersForTest`。同步吸收：§7 明确 5 个 C ABI/Binding 选区函数映射与 `getSelectedText` 仅 C++；requirements v1.1 Binding 区间标注 v1.2 更正 911-929；待复审与用户评审 |
| v1.4 | 2026-12-25 | 第四轮独立文档检视通过（无阻塞项）；吸收 4 项非阻塞澄清：§2.2 注明构造期基类 ctor `:62` 单次空文本调用不可覆写且不影响方案；T8 改为“T1–T7 断言及 T8 计时输出/报告”；T5 补 C ABI setter 返回 1 与恢复后 `getAlignmentMode()==prev`/`getPlaceholder().empty()` 断言；requirements v1.2 历史行明确“原文误写不存在的常量名，v1.3 更正为 kAlignLowerCenter”；新增 §10 独立文档检视记录；待第五轮复检与用户评审 |
| v1.5 | 2026-12-25 | 第五轮独立文档检视（v1.4）通过（无阻塞项），独立文档检视五轮闭环完成；2 项非阻塞措辞建议不影响结论；可提交设计器与用户评审（设计器 closed / 引擎 open，未实施） |
| v1.6 | 2026-12-26 | 设计器评审通过（无阻塞项，§8.2 五项确认全部通过），用户确认开始实施；吸收 6 项非阻塞提醒：①T5 恢复前中间态断言（password=true/AM_CENTER/placeholder="large"）并修正“各项恢复后”措辞与 §10 第二轮摘要范围；②T2 长行置首屏或先测量、确认水平滚动条可见且 range>0 后再建立非零 scrollX/Y 快照（T3/T4 同步）；③T4 结束显式恢复 readOnly/选区/滚动/焦点基线，`setFocused(true)` 不依赖 ON_FOCUS 事件被帧循环消费；④T6 像素断言固定颜色/可视行、flush 后 `pixelAt`/`countColorInRect` 读回并置于计时外；⑤T2/T3/T4/T8 计时与 161KB 文本/选区比对、向量准备分离，报告打印样本/字体/明细；⑥手册注明 Release ≤100ms/Debug ≤500ms 门禁口径并区分运行时继承入口与 `code-editor` 声明式 schema。状态进入实施 |
| v1.7 | 2026-12-26 | 按 v1.6 方案 A 实施：`EditBox::updateTextOffset` 虚化 + `CodeEditor` protected 空覆写；新增 `test_cr_code_editor_large_selection`（三后端 Debug/Release 74/74；Release 最坏 max 0.0149ms / Debug 0.0205ms，均低于 100/500ms 门禁）与 `test_release_binding_probe` 选区/光标成功路径（Debug/Release 49/49）；全量 SDL3 Debug 回归 120 OK/0 FAILED、tools ctest 73/73、release strict 正/负例符合预期；Release 发布 DLL `23b9588f…` 并同步 `release/`/设计器 submodule（287 文件零差异、docs 181 一致、headers PASS 801）；更新用户手册/附录/README/API 映射与 CR20261224001 设计 v1.9；无公开 ABI/schema/PropertyNames/截图变化；独立代码检视待闭环 |
| v1.8 | 2026-12-26 | 独立代码检视第一轮发现 1 项文档阻塞并修正：实施后 `src/CodeEditor.cpp` 新增 5 行空覆写导致行号下移，刷新 §1/§2.2 当前行号（draw 1723/setText 483-496/Ctrl+A 1957-1959/入口列表 102,483,1133,1149,1165,1171,1177,1184,1218,1252,1258,1723）并标注修复前旧行号；关联 CR20261224001 设计升至 v1.9；T4 只读 clear→Ctrl+A 表述改为冷调用+3 次重复共 4 次；§2.2 加行号口径注；实施/测试/发布/同步未变；新增 §11.3 独立代码检视待复检 |
| v1.9 | 2026-12-26 | 独立代码检视第二轮发现 1 项文档阻塞并修正：§1 第 20 行 Ctrl+A 修复前旧行号由 1950-1954 更正为 1952-1954（与当前 1957-1959 及 §2.2 表一致，5 行位移对应正确）；§9 v1.8 行措辞明确所列数值为当前行号并标注旧行号；requirements 镜像记录同步更正；实施/测试/发布/同步未变；新增 §11.3 第二轮记录待复检 |
| v1.10 | 2026-12-26 | 独立代码检视第三轮通过（无阻塞项），三轮闭环完成；同步检视结论至 §11.3、requirements/history，更新 CR20261224001 设计 §10.8 交叉引用至 v1.10；引擎项 closed；未修改源码/测试/发布/用户手册，未提交/推送 |
| v1.11 | 2026-12-26 | 测试/性能报告归档整理：新增 `design/test-reports/`（含 README 索引/约定），将本 CR 报告从 Temp 迁入 `design/test-reports/CR20261225001_SelectionPerf.md`；同步更新设计/requirements/history/README 引用并补归档位置说明；无源码/测试/发布/用户手册/schema/PropertyNames 变更；未提交/推送 |
| v1.12 | 2026-12-26 | 设计器联调闭环与 CR 状态同步：设计器集成 DLL `23b9588f…`、移除延迟光标保护/手册 Ctrl+A 限制、auto=2 Debug/Release/发布包 1367/0 等通过，设计器项 closed；引擎镜像 40 条 2026-12 CR 全部双方 closed（同步 CR23001-003/CR24002 设计器状态）；无源码/测试/发布数据/报告数据改动（报告仅同步版本头），未提交/推送 |

## 10. 独立文档检视记录（2026-12-25）

- 第一轮（v1.0）：不通过（3 阻塞：Binding probe 旧 DLL 缺符号范围/无守卫、T4/T6 焦点与可见前置、源码事实 `m_textOffset`/`clearSelection`），已修正至 v1.1。
- 第二轮（v1.1）：不通过（2 阻塞：T4/T6 守卫字段和前置条件及 T5 `AlignmentMode`/C ABI 入口；§7 运行时继承入口与声明式 schema 口径），已修正至 v1.2。
- 第三轮（v1.2）：不通过（2 阻塞：T5 不存在常量 `kAlignLowerMidCenter`；v1.2 修订行误列 T6 基线），已修正至 v1.3。
- 第四轮（v1.3）：**通过（无阻塞项）**；4 项非阻塞建议已吸收至 v1.4（构造期 ctor 调用备注、T8 措辞、T5 C ABI 返回/恢复断言、requirements 历史常量措辞），待第五轮独立复检确认；检视范围覆盖需求/源码事实、方案、行为矩阵、兼容风险、自动化测试、用户手册/文档/schema 计划、requirements/history 一致性与未实施状态。
- 第五轮（v1.4）：**通过（无阻塞项）**；核实 v1.4 四项非阻塞落实准确、requirements 唯一 CR状态/历史连续、源码未实施；2 项非阻塞措辞建议（§10 第二轮摘要“T1–T6”范围表述、T5“各项执行后”可改“各项恢复后”）不影响结论，已于 v1.6 落实，不阻塞提交评审。设计文档 v1.5 仅补本闭环记录，状态为可提交设计器与用户评审（未实施）。
- 设计器评审（v1.5，2026-12-25）：**通过（无阻塞项）**，§8.2 五项确认全部通过；6 项非阻塞实施提醒已在 v1.6 吸收（T5 中间态断言与措辞、T2 长行测量/水平滚动条 range>0 前置、T4→T5→T6 状态隔离、T6 固定颜色/可视行像素断言、计时与内容校验分离/日志明细、手册口径与运行时/schema 区分）。用户 2026-12-26 确认启动实施。
- 第六轮（v1.6，2026-12-26）：**通过（无阻塞项）**；独立只读文档检视确认 6 项提醒落实准确、源码事实与未实施状态一致、requirements 唯一 CR状态（设计器 closed / 引擎 open 实施中）/history 一致；4 项非阻塞建议（顶部状态日期消歧、滚动条确认方式具体化、§10 第五轮记录补充“已于 v1.6 落实”、T4 `setFocused(true)` 仅未聚焦→聚焦转换时投递 ON_FOCUS 与 T3 C ABI 返回 1 断言）不影响结论，实施测试与交付记录中落实说明。可进入实施。

## 11. 实施、测试与发布记录（2026-12-26）

### 11.1 实现落点

- `include/EditBox.h`：`updateTextOffset()` 改为 `virtual`（仅加虚化；默认实现与所有调用体不变）。
- `include/CodeEditor.h`：`protected` 区新增 `void updateTextOffset() override;`。
- `src/CodeEditor.cpp`：空实现 `CodeEditor::updateTextOffset()`（注释说明自管行索引/视口/滚动且不读取 `m_textOffsetX/Y`/`m_offset*`）；未改 `EditBox` 默认实现/选区/属性方法体，未改 `CodeEditor::handleEvent` Ctrl+A 分支，不新增 `ensureCursor*`/滚动变化。
- 未新增/修改 C ABI、Binding、PropertyNames、schema、release 可见头文件或截图；C++ vtable 变化需核心库与宿主同批重编译（与设计 §5.1 一致）。
- 文档检视非阻塞建议落实：T2/T3/T4 以 `ScrollBar::getVisible()` + `getMaxValue() > getMinValue()` 确认水平滚动条 range，并选不超过 `floor(getMaxValue())` 的非零 `scrollX`；T3 断言 C ABI `SelectAll`/`ClearSelection` 返回 1；T4 不依赖 `setFocused(true)` 的 ON_FOCUS 事件队列消费；T6 像素断言使用固定颜色/可视行 `pixelAt`/`countColorInRect` 且置于计时外。

### 11.2 测试与验证

- 新增 `test/test_cr_code_editor_large_selection.cpp`（注册 `test/CMakeLists.txt`）：覆盖 T1–T8，固定 161,097B / 2,524 行 / 首行 240B（>200）样本，C ABI/C++ `setSelection`（0/mid/end）、`SelectAll`/`ClearSelection`、`handleEvent` Ctrl+A（可编辑/只读）、只读 TextInput 拒绝、C++/C ABI `password-mode`/`align`/`placeholder` 运行时入口（中间态+恢复断言）、小文本 C++ 直接调用与像素、五类 EditBox 派生控件默认路径回归；**三后端 Debug/Release 均 74/74**（SDL3/SFML/raylib × Debug/Release）。
- 性能门禁（每项冷调用+3 次重复取 max，计时仅被测调用）：Release 最坏 max SDL3 0.0036ms / SFML 0.0041ms / raylib 0.0149ms（门禁 ≤100ms）；Debug 最坏 max SDL3 0.0114ms / SFML 0.0205ms / raylib 0.0039ms（门禁 ≤500ms）；完整报告与明细 `design/test-reports/CR20261225001_SelectionPerf.md`（原始日志见 Temp）。
- `test_release_binding_probe`：Debug/Release 49/49（含当前构建/交付 DLL 的 `EditBoxSetSelection`/`SelectAll`/`ClearSelection`/`HasSelection`/`GetCursorPosition` 成功路径；不改 Binding 源码、不新增旧 DLL 缺符号断言）。
- 既有专项：`test_cr_code_editor` 161/161、`test_cr_theme_explicit_text` 107/107（SDL3 Debug/Release）；全量 SDL3 Debug `bash testing_scripts/run_regression.sh` **120 OK / 0 FAILED**（`Temp/regression_cr25001.log`）；`build/tools` ctest **73/73**（`Temp/cr25001_tools_ctest.log`）；release validator strict 正例 `layouts/cr_code_editor.json` PASS、负例 `tools/tests/bad_code_editor_word_wrap.json` 正确 FAIL（`Temp/cr25001_strict_{pos,neg}.log`）。
- 发布：`build_scripts/make_release.bat` 重建三后端 Release DLL + tools；`release/UICornerstone.dll` SHA256 `23b9588f47b31fd38472427cd814f370198315ff90b0a5e6676e5a9b4c316efd`（UIBackend_sdl3 `7a9eb8f2…`、UIBackend_sfml `77b0475d…`、UIBackend_raylib `89047767…`；validator `339bc284…`；schema `9fef1329…`；PropertyNames `b0174e89…`）；实际 release DLL 运行 binding probe 49/49（`Temp/cr25001_binding_probe_release_dll.log`）；`release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已 /MIR 同步并保留 `.git`/`LICENSE`/`README.md`，`release/` 与 submodule 活跃文件 **287 个逐一 SHA256 零差异**、`docs/`/`release/docs/` 各 **181 文件一致**；`check_release_headers.py --submodule-root` **PASS（801 常量）**。
- 文档：`docs/controls/code-editor.html`（4.5.2.2/4.5.6/4.5.7 快速路径、5 个 C ABI/Binding 映射、`getSelectedText` 仅 C++、运行时继承入口与 schema 区分、Release/Debug 门禁口径）、`docs/appendix/{capi,binding}.html`、`README.md`、`design/API_Mapping_Table.md`、`design/CR20261224001_CodeEditor_Design.md` v1.9；无截图/导航/schema/PropertyNames 变更。
- 交付：独立代码检视三轮闭环通过（无阻塞项），引擎项 closed；设计器侧接入新 DLL 后移除/收窄临时规避并复验（设计器仓库只读，由设计器执行）。

### 11.3 独立代码检视

- 第一轮（2026-12-26，全新独立只读检视会话）：**不通过（1 项文档阻塞；源码/测试/发布物/同步无阻塞）**。阻塞项：实施后 `src/CodeEditor.cpp:478-481` 新增空覆写使后续入口行号整体下移 5 行，而设计 §1/§2.2（第 8/18/20/43/48 行）仍保留实施前行号；关联 CR20261224001 设计版本仍写 v1.8（实际 v1.9）；T4“只读下连续 clear→Ctrl+A 重复 2 次”与测试实际冷调用+3 次重复共 4 次不符。已在 v1.8 刷新全部当前行号并标注修复前旧行号、关联 v1.9、修正 T4 表述并补 §2.2 行号口径注；实施/测试/发布未变。
- 第一轮非阻塞观察处理：`design/test-reports/CR20261225001_SelectionPerf.md` 版本头改为按 v1.6 方案实施、现行设计 v1.9；删除在 SFML/raylib 构建目录误跑硬编码 sdl3 的 `test_release_binding_probe` 产生的无效失败日志，权威 SDL3 Debug/Release/实际 release DLL 均 49/49；T8 `g_perf` 记录总数断言、schema 显式负例、CR20261224002 历史行号与既有 `tools/Testing` 临时文件登记为后续可选项，不阻塞本 CR。
- 第二轮（2026-12-26，全新独立只读检视会话）：**不通过（1 项文档阻塞；源码/测试/发布/同步无阻塞）**。核实上轮关联版本、当前行号、T4 重复次数均已修正；阻塞项：§1 第 20 行“修复前旧行号 1950-1954”与当前 `1957-1959` 不匹配（实际 `case KeyCode::A` 三行旧行号为 `1952-1954`，与 §2.2 表及 5 行位移矛盾），requirements 记录沿用同配对。已在 v1.9 将 §1 旧行号改为 `1952-1954`、同步 requirements/history，并补充 §9 v1.9 修订行及本记录；非阻塞建议 §9 v1.8 措辞明确所列值为当前行号（已一并修正）；另确认无效失败日志已清理、权威日志 49/49、源码/测试/发布/同步未变。待第三轮独立检视确认。
- 第三轮（2026-12-26，全新独立只读检视会话）：**通过（无阻塞项）**。核实第二轮阻塞已全部修正（设计 §1 旧行号 1952-1954/当前 1957-1959 与 §2.2 表/5 行位移及真实源码一致；requirements/history/Perf 报告版本一致），文档结构完整、无新事实/逻辑/状态矛盾；源码/测试/发布/同步未被本轮文档修改误动（release DLL `23b9588f…`、release/submodule 287 文件零差异、docs 181 文件一致、权威日志 49/49、三后端 74/74、回归 120 OK/0 FAILED 不变）。非阻塞建议（CR20261224001 §10.8 交叉引用升至本设计现行版本、§2.2 注补充版本一致性、既有后续登记项）已在/可在后续整理；引擎项 closed。

### 11.4 测试报告归档整理（2026-12-26）

- 新增 `design/test-reports/` 子目录（含 `README.md` 索引/命名约定），存放正式测试、性能与基准报告；原始日志继续留存 `Temp/`、不入库。
- 将本 CR 报告从 `Temp/` 迁入 `design/test-reports/CR20261225001_SelectionPerf.md`（正文数据不变，补归档位置/原始日志说明，版本头更新为当时现行设计 v1.11，后续同步为 v1.12）；同时迁入遗漏归档的 `design/test-reports/CR20261224001_CodeEditor_Perf.md`。
- 同步更新 `design/CR20261224001_CodeEditor_Design.md`、本设计、`requirements/UICornerstone_配合修改清单_2026-12.md`、`design/guidelines/history.md`、`README.md` 中的报告路径引用；吸收独立文档检视非阻塞建议：澄清基准工具临时输出 Temp/正式归档 design/test-reports 的措辞、README 命名约定兼容 `SelectionPerf` 既有文件名、补 CR24001 报告结论段与交叉引用现行版本；无源码/测试/发布产物/用户手册/schema/PropertyNames 改动；未提交/推送，待后续统一归档提交。

### 11.5 设计器联调闭环与 CR 状态同步（2026-12-26）

- 设计器清单 CR20261225001 设计器项更新为 closed（2026-12-26 联调闭环）：集成引擎交付 DLL `23b9588f…`（SHA256 `23b9588f47b31fd38472427cd814f370198315ff90b0a5e6676e5a9b4c316efd`），移除延迟光标保护与手册 `Ctrl+A` 残留限制；大文件可编辑打开/RevealSymbol/切页签/全选清选；`auto=2` Debug/Release/发布包均 **1367/0**，`auto=1/3/4/5/6` 通过，`codeeditor_probe`/`codesyntax_probe`/`strict` PASS，exe SHA256 `6db0b30f…`，docs/release 干净。引擎交付验证通过且设计器最终复验通过，CR 双方 closed。
- 顺带核对引擎镜像全部 40 条 2026-12 CR 状态并同步设计器最新状态：CR20261223001/23002/23003 设计器项同步为 closed，CR20261224002 设计器项同步为最终复验/移除临时规避；引擎项均 closed，设计器项均 closed。无源码/测试/发布产物/用户手册/报告数据改动（基准报告仅同步版本头）；未提交/推送。

## 13. 后续关联 CR（2026-12-26）

- CR20261226001（EditBox 统一文本 Undo/Redo）与 CR20261226002（TextArea/CodeEditor Tab/Shift+Tab 缩进）已按设计 v1.6/v1.8 实施；本 CR 的 `EditBoxSetSelection`/`EditBoxSelectAll`/`EditBoxClearSelection` 快速路径与 CodeEditor 行索引/性能计数契约保持不变，回归通过（`test_cr_code_editor` 161/161、`test_cr_code_editor_large_selection` 74/74、`test_release_binding_probe` 84/84、三后端专项通过）。撤销/重做与 Tab 缩进未新增 C ABI/Binding 选区接口，仅复用既有选区 API。
