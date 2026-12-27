# CR20261227001 设计：TextArea/CodeEditor Tab 缩进列宽按等宽显示列（宽字符=2 列）

> 状态：**设计 v1.9（2026-12-27 设计器侧独立代码/文档检视与联调闭环完成；CR20261227001 设计器 closed / 引擎 closed）**
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261227001（设计器 closed / 引擎 closed；2026-12-27 联调与独立代码/文档检视闭环）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261227001（本 CR 引擎分析/设计记录）
> 类型：bug（TextArea/CodeEditor Tab/Shift+Tab 缩进列计算未按等宽显示宽度计列）
> 来源：设计器月度清单 CR20261227001（2026-12-27 用户视觉验收，基于 CR20261226002 实施结果）
> 关联：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md`（v1.9 已实施；§2.1/§3.2.1–§3.2.3/§4/§5.6/§6.1 T2/§7/§11 旧口径由本 CR 修订；§11 仅新增 §11.4 后续记录、历史条目不回改）、`design/CR20261226001_EditBox_Undo_Redo_Design.md`（v1.7 统一历史与多 hunk 事务）、`design/CR20261224001_CodeEditor_Design.md`（v1.12）、`src/TextArea.cpp`、`include/TextArea.h`、`src/CodeEditor.cpp`、`include/CodeEditor.h`、`test/test_cr_text_tab_indent.cpp`、`test/test_cr_text_tab_indent_cabi.cpp`、`test/test_fromsource_cabi.cpp`、`test/test_release_binding_probe.cpp`、`docs/controls/textarea.html`、`docs/controls/code-editor.html`、`docs/assets/controls/`
> 约束：本 CR 为缺陷修复，**不新增/修改属性、C ABI/Binding 函数、DynamicApi 符号、schema、PropertyNames 或主题语义**；评审通过前不实施源码/测试/用户手册/截图等实现改动（仅产出本 CR 设计稿及 requirements/history 记录）；引擎不修改设计器仓库（设计器仓只读，实施交付阶段仅 `release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 交付同步通道）。

## 1. 背景与问题现状

### 1.1 复现与期望（用户视觉验收，2026-12-27）

- 等宽字体（CodeEditor 默认 `MapleMono_NF_CN_Regular`）中，一个中文字符显示宽度约等于 2 个英文字符列；在含中文字符/全角字符的行末尾或行内按 `Tab` 时，引擎按“每个完整 UTF-8 码点 1 列”计算光标前逻辑列，补入空格数偏多或偏少，缩进落点与 4 列制表位/实际视觉宽度不一致。
- `tab-width=4` 典型复现（当前错误 vs 预期）：
  - 光标在 `"中"` 后（实际显示列 2）按 Tab：应按显示列补 2 个空格到第 4 列（`"中  "`）；当前把 `"中"` 计 1 列 → 补 3 个空格（`"中   "`，实际显示列 5）。
  - 光标在 `"中文"` 后（实际显示列 4，已在制表位）按 Tab：按 CR20261226002 既有“已在制表位则补一个 `tab-width`”规则应补 4 个空格到第 8 列（`"中文    "`）；当前计 2 列 → 补 2 个空格（`"中文  "`，实际显示列 6）。
  - `"中a"`/`"a中"` 光标在末尾（显示列 3）按 Tab 应各补 1 空格到显示列 4；当前两例均把宽字符误计为 1 列（合计 2 列）→ 各补 2 空格（实际显示列 5）。
  - 单行选区 `"中[x]"`（选中 `x`）按 Tab 应按选区左端显示列 2 替换为 2 空格得 `"中  |"`；当前按左端 1 列替换为 3 空格（`"中   |"`，显示列 5）。
- 影响条件：`tab-indent=true`（CodeEditor 默认开启，TextArea 可选开启）且 `tab-width` 任意合法值 `1..16`；只要光标前（单行选区为选区左端前）包含东亚宽/全角等多列码点即受影响。多行选区 Tab 的每行前导 ASCII 空白游标 `wsEnd`/`leadCol` 与 Shift+Tab 的字节删除规则不依赖宽字符，但新算法仍需保证既有混合 `\t`/空行/选区映射语义不变。

### 1.2 源码核实（2026-12-27 当前实现）

- `src/TextArea.cpp:672-696` `taStrictUtf8SeqLen(text,pos,lineEnd)`：严格校验 UTF-8 序列长度（2/3/4 字节 lead+续字节+范围约束；非法/截断/过长/代理区/越界返回 1）。
- `src/TextArea.cpp:697-721` `taColumnAt(text,lineStart,offset,tabWidth)`：
  - `:707-709` `\t` 按 `col += tabWidth - (col % tabWidth)` 推进；
  - `:710-712` 所有 ASCII 字节（除 `\t`）`col += 1`；
  - `:714-717` 合法完整多字节 UTF-8 码点统一 `col += 1`（`:717`），完全未区分东亚宽/全角、组合/零宽、歧义宽度等显示宽度；`:716` 对落在合法码点内部的偏移直接 `break`，不计该未完整码点。
- `src/TextArea.cpp:761-765` `TextArea::handleTabKey` 回调 `applyTabIndent`；`:767-896` `applyTabIndent` 在以下位置调用 `taColumnAt`：
  - `:785-786` 无选区 Tab：`col = taColumnAt(m_text, lineStart, low, tabWidth)`，`count = tabWidth - (col % tabWidth)`，在光标处插入空格；
  - `:800-801` 单行选区 Tab：以选区左端 `low` 计算 `col`/`count`，用空格替换选区（`:806-808` 选中内容恰等于空格串走 `commitSelectionOnly` 无文本变化分支）；
  - `:828-830` 多行选区 Tab：每行扫描行首 ASCII `' '`/`'\t'` 游程末尾 `wsEnd`（`:827`），`leadCol = taColumnAt(...wsEnd...)`，`k = tabWidth - (leadCol % tabWidth)`；由于 `wsEnd` 前只有 ASCII 空格/`\t`，该路径实际不经过宽字符表；
  - `:853-896` Shift+Tab：仅按行首第一个字节 `\t` 或连续 ASCII 空格删除（`:853-878` 扫描/生成 hunk，`:881-895` 三字段映射与提交），不调用 `taColumnAt`，不受列宽规则影响。
- `src/TextArea.cpp:723-734` `taSnapBoundaryForward`（合法码点内部偏移向后对齐到码点结束边界）、`:736-758` 行起止/行号辅助；`src/TextArea.cpp:1445` 起 `applyTextHunksToModel`；`src/CodeEditor.cpp:456-545` 多 hunk 批处理（`:538/:540` 调用 `ceApplyTextReplace`）、`:656-708` `ceUtf8SeqLen`/span 边界（不用于 Tab 列计算）；`src/CodeEditor.cpp:2241` 直接 `handleEvent` 调用 `handleTabKey`，`src/Bench.cpp:105` 根部 Tab 拦截调用 `ControlImpl::handleTabKey`；`src/CodeEditor.cpp:69-70` 默认 `m_tabIndent=true`/`m_tabWidth=4`，`:2278-2339` 属性覆写转发 `kTabIndent/kTabWidth`。
- 现有测试/设计口径核实：
  - `test/test_cr_text_tab_indent.cpp:108-123` 以 `"你"` 断言内部偏移规范化后 Tab 插入 3 空格得 `"你   "`、三字段=6；`:265-272` 断言 `"你a"` 选区 `[1,4)` Tab 后 `"你   "`、cursor=6；`:381-385` Shift+Tab 用例不依赖列宽。上述前两处断言随新口径改为 2 空格/字段 5。
  - `test/test_cr_text_tab_indent_cabi.cpp:388-393` 以 `tab-width=2` 断言 `"你a"` 选区 Tab 插入 1 空格得 `"你 "`；新口径为 2 空格 `"你  "`。
  - `design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.9 §3.2.1 `:116` 明文“中文/emoji 等任意完整码点均 1 列，不依赖 wcwidth/像素宽”，§3.2.1 示例（`:119-124`，`"你"`/`"你a"`）、§4 文档计划（`:223-228`）、§5.6（`:237`）、§6.1 T2（`:250`，含 `"你"`/`"你a"` 旧期望与“合法 4 字节 emoji 按 1 列”）、§7 确认项 2（`:272`）均按旧口径写入，需随本 CR 更新为等宽显示列口径并保留历史修订注记。
- 其余相关事实：`TextArea::getCharWidth/getLinePixelWidth/getByteIndexFromPixelX`（`src/TextArea.cpp:63-132`）用字体渲染器测量像素，与 Tab 缩进列计算无关；渲染不展开已有 `\t`；本次不改像素测量、光标像素定位、选区绘制或滚动宽度。

### 1.3 根因与影响范围

- 根因：`taColumnAt` 对合法多字节码点统一加 1 列，未使用等宽字体语义下的确定性显示宽度表；正/反向遍历字符时把宽字符当单列，导致 Tab 落点与视觉制表位不一致。
- 受影响：`Tab` 的无选区与单行选区路径（在含 EAW `W/F` 宽/全角字符或零宽组合字符的行中按光标前显示列计算空格数）；CodeEditor 与 TextArea 共享 `TextArea::applyTabIndent`，两者同受影响（CodeEditor 经 `applyTextHunksToModel` 增量/批处理应用）。多行选区 Tab 的 `leadCol` 共用 `taColumnAt`，但 `wsEnd` 仅覆盖行首 ASCII `' '`/`'\t'`，实际不经过宽字符表，行为不受宽字符影响（仅需回归确认）。
- 不受影响（必须保持）：`Shift+Tab` 字节级退级规则、UTF-8 边界规范化（`taSnapBoundaryForward`）、多 hunk 应用顺序、选区/光标三字段映射、一次撤销步、单次 `text-changed`、单行相同空格串无变化分支、Shift+Tab 无 hunk 不写回、`tab-indent`/`tab-width` 属性默认与范围、主题显式优先级、焦点与 `Ctrl+Tab` 行为、schema/PropertyNames/C ABI/Binding API 表面。

## 2. 目标与非目标

### 2.1 目标

1. **等宽显示列定义**：将 `taColumnAt` 的列语义从“ASCII 1 + 完整多字节码点 1 + 非法字节 1”修订为确定性等宽显示列：东亚宽/全角（Unicode East_Asian_Width 属性 `W`/`F`）完整码点 2 列；组合/零宽字符（General_Category `Mn`/`Me`/`Cf`）0 列且优先于宽表；ASCII 字节（除 `\t`）1 列；其余合法码点（含 `A`/`H`/`Na`/`N` 等歧义/中性/半角）1 列；非法/不完整 UTF-8 字节仍每字节 1 列；`\t` 按 `tabWidth - (col % tabWidth)` 推进。
2. **确定性查表**：以内置 Unicode 15.0.0 属性生成的静态只读表计算码点列宽（不依赖操作系统 `wcwidth`/locale/字体像素测量/后端/字体加载状态），采用 O(1) 两级分页查表（页面大小 256，第一级索引 `cp >> 8`），跨 SDL3/SFML/raylib 完全一致、无运行时分配/初始化、可复现生成与校验。
3. **接入范围**：仅修订 `src/TextArea.cpp` 的 `taColumnAt`（及新增内部码点解码/宽度查询辅助），使无选区 Tab、单行选区 Tab、多行 `leadCol` 三处调用自动使用显示列；`applyTabIndent` 其余分支/映射/事务逻辑不变。
4. **语义保持**：CR20261226002 的全部既有约束（§1.3 所列）与 CR20261226001 统一历史/撤销重做/净零事务契约不变；CodeEditor 仍走增量/多 hunk 批处理，不引入全量 `setText`/`layoutRebuildCount`/`textCopyCount` 回归。
5. **测试/性能/文档/发布**：更新并扩充 C++ 标准测试、C ABI 测试、fromsource 集成冒烟与 release binding probe；保持 20k 行多行 Tab/Shift+Tab/undo 性能门禁（Release 三后端 ≤100ms）并增补宽字符单行测量记录；更新 CR26002 设计文档、用户手册/属性速查/README/截图与 release/submodule 交付；按 AGENTS 完成独立文档检视与独立代码检视闭环。

### 2.2 非目标

- 不改变文本渲染、字体度量、光标像素定位、水平滚动范围、word-wrap 折行、选区绘制或 `\t` 视觉展开；不将 `\t` 渲染为多列。
- 不引入 grapheme cluster/字素簇切分、emoji ZWJ/变体序列/肤色修饰的整体字形宽度识别，不读取字体 cmap/承载字体宽度或 locale（East Asian Width `A` 固定 1 列，不随语言环境切换）。
- 不改变 `Shift+Tab`、`Tab` 的制表位公式/只插 ASCII 空格/不插 `\t` 规则；不把 U+3000 等全角空白加入 `wsEnd` 前导空白游程（仍只识别 ASCII `' '`/`\t`）。
- 不新增或修改任何属性、schema、PropertyNames 键、LayoutParser、ThemeStyle、C ABI/Binding/DynamicApi 符号或事件；不改变 `tab-indent`/`tab-width` 默认值/范围/主题行为。
- 不修改设计器仓库源码/发布物（仅实施交付后按既有通道同步 `release/` 到设计器 `subModules/UICornerstone/`）。

## 3. 方案设计

### 3.0 架构选择

| 方案 | 描述 | 评估 |
|---|---|---|
| **A（采用）内置 Unicode 属性表 + O(1) 两级分页查表** | 由固定 Unicode 15.0.0 的 `General_Category`/`East_Asian_Width` 生成静态 `uint8_t` 列宽表（0/1/2），`TextArea.cpp` 严格解码完整码点后查表；生成脚本归档 `testing_scripts/` 并支持 `--check` | 确定性、跨后端/平台/字体一致；每码点 O(1) 两次数组访存；表约 30.5–34.75KiB（31,232–35,584B，105 页）只读常量、无运行时分配/初始化；源码隔离在内部 `src/UnicodeWidthTable.h`，不影响 release 头/C ABI；**采用** |
| B 调用平台 `wcwidth`/locale API | 依赖运行环境实现与 locale | Windows/MinGW、Linux、不同 CRT/版本结果不一致，且 `wcwidth` 未定义 emoji/宽表版本，破坏三后端/测试确定性；不采用 |
| C 使用字体渲染器 `measureText`/像素宽换算列 | 按实际字体像素测量逐字符宽度或整行测宽 | 需字体加载/后端参与，逐字符测量昂贵，受缩放/字体替换/主题影响，无法跨后端稳定断言；CR 已要求确定性表而非像素测量；不采用 |
| D 区间数组二分查找 | 以 `(start,end,width)` 区间做 `lower_bound`/二分 | 同样确定性，但每码点 `O(log K)`（约 480 区间 → 9 次比较）；表为页表更简单快速；可将区间作为生成器中间数据，运行期用 O(1) 页表；不单独作为最终实现 |

### 3.1 确定性等宽显示列规则

**范围与基准**：列号 `col` 为行首起算的 0-based 等宽显示列；仅统计 `[lineStart, offset)` 内内容（`\n` 行尾不在统计范围内）。算法按 UTF-8 字节从左到右步进，严格 UTF-8 序列判定沿用 `taStrictUtf8SeqLen(text, pos, lineEnd)`（非法/截断/过长/代理区/超出 `U+10FFFF` 返回 1；合法 2/3/4 字节序列才解码码点）。规则如下（按优先级）：

| 输入单元 | 判定 | 列宽 | 示例/说明 |
|---|---|---:|---|
| `'\t'`（0x09） | 特殊处理 | 推进到下一制表位 | `col += tabWidth - (col % tabWidth)`；此处 `col` 已是显示列（如 `"中\t"`：`中`=2，Tab 到 4 加 2） |
| ASCII 单字节 `< 0x80`（除 `\t`） | 直接加列 | 1 | 可打印 ASCII 1 列；为兼容既有行为，C0 控制字节（含 `\r`）、DEL(0x7F) 等所有非 Tab ASCII 字节也按 1 列（`\n` 不在行内统计；C1 控制码点 U+0080..009F 属其他合法码点按 1 列） |
| 非法/不完整 UTF-8 字节 | `taStrictUtf8SeqLen` 返回 1 | 1 字节 = 1 列 | 孤立续字节 `0x80..0xBF`、截断 lead `0xE4`、非法 lead `0xF5..0xFF`、过长/代理区序列等逐字节 1 列，不拆分、不合并 |
| 合法完整多字节码点，`General_Category ∈ {Mn, Me, Cf}` | 零宽/组合/格式控制优先 | 0 | 组合记号（`U+0301` 等）、ZWJ `U+200D`、ZWSP `U+200B`、BOM/`U+FEFF`、变体选择符 `U+FE0F`、软连字符 `U+00AD`（Cf 页 0 边界）、双向控制等；与 EAW `W/F` 重叠的 7 个组合记号（`U+302A..U+302D`、`U+3099`、`U+309A`、`U+16FE4`）按零宽 0 列（零宽优先） |
| 合法完整多字节码点，`East_Asian_Width ∈ {W, F}` 且非上一行零宽 | 宽/全角字符 | 2 | CJK 汉字（含扩展区 4 字节如 `U+20000`）、全角标点/ASCII 全角（`，` `。` `！` `Ａ`）、表意空格 `U+3000`、平假名/片假名、谚文音节、EAW `W` 的 emoji（如 `U+1F600` 😀、`U+1F44D` 👍）；肤色调修饰符（EAW `W`）各 2 列 |
| 其他合法完整码点 | EAW `A`/`H`/`Na`/`N` 等 | 1 | 歧义宽度固定 1（如 `±` U+00B1、`α` U+03B1、`é` U+00E9）、半角 `ｱ` U+FF71 = 1、非宽符号 `❤` U+2764 = 1、`©` U+00A9 = 1；不随 locale 变 2 |
| 落在合法多字节码点内部的 `offset`（仅 `columnAt` 直接调用时可能出现） | `pos + len > offset` | 不计该码点，`break` | 既有行为：返回该码点前完整前缀列；实际 Tab/Shift+Tab 在计算前已由 `taSnapBoundaryForward` 把三字段工作值向后对齐到码点边界 |

**组合/序列与限制口径（确定性、非字形簇）**：

- 不合并 grapheme cluster：多码点 emoji/组合字符按各码点列宽求和。例如 `😀`(U+1F600, W)=2；`😀`+ZWJ(U+200D, Cf)=2+0；`😀\u200D👍`=2+0+2=4；`❤`(U+2764, N)+`\uFE0F`(Mn)=1+0=1；将 `❤\uFE0F` 用彩色 emoji 字体渲染时视觉可能为 2 列宽，但 Tab 列计算仍按表得 1（本 CR 不按字形呈现/字体 cmap 推断）。
- 组合记号 0 列可出现在任意码点后；独立组合记号/序列起始组合记号不增加列宽；在基字符与组合记号之间（两者间是合法 UTF-8 码点边界）定位光标时仍按既有字节位置插入空格（不做字素簇边界规范化，和既有 `snapUtf8BoundaryForward` 只保证码点边界一致）。
- 不额外采用终端 `wcwidth` 的特殊规则（如 Hangul Jamo 中声/终声 U+1160..11FF 的零宽特判）：按本表两属性规则，`U+1100..115F`（EAW W）为 2、`U+1160..11FF`（Lo/EAW N）为 1；规则完全由下表生成，避免不可复核的特例。
- 不随 `tab-width`、字体、缩放、主题、后端或平台变化；Unicode 版本升级需新 CR/显式更新表并补测试。

**Unicode 数据版本与表生成**：

- 固定使用 **Unicode 15.0.0**（本机生成环境 `python -X utf8` 的 `unicodedata.unidata_version == "15.0.0"`；生成脚本校验版本不符即失败，避免静默生成不同数据）。
- 数据来源：遍历全部码点 `0x0000..0x10FFFF`（有效码点范围；代理区不会出现在严格解码输出中，按默认 1 列）：
  1. `cp < 0x80`：1（`\t` 在 `taColumnAt` 中单独处理）；
  2. `unicodedata.category(chr(cp)) in {"Mn","Me","Cf"}`：0；
  3. `unicodedata.east_asian_width(chr(cp)) in {"W","F"}`：2；
  4. 其余：1。
- 生成结果经实测（Unicode 15.0.0，2026-12-27 设计分析核对值，实施时生成脚本应对同版本断言/输出计数）：零宽 `Mn/Me/Cf` 共 357 个区间/2,168 个码点（含 `U+00AD` 与 7 个重叠 `Mn`，均位于 `cp>=0x80`）；纯 EAW `W/F`（`cp>=0x80`）共 121 个区间/182,516 个码点；按零宽优先归表后 2 列共 **122 个区间/182,509 个码点**（7 个重叠 `Mn` 移入 0 列后区间被切开，区间数由 121 变为 122）；其余码点为 1。
- **表布局（O(1)）**：新增内部头 `src/UnicodeWidthTable.h`（UTF-8 with BOM，不放入 `include/`/release 头），导出内部函数 `int unicodeDisplayWidth(uint32_t cp)`（建议 `inline` 或 `static`/仅由 `TextArea.cpp` 单 TU 引入，避免未来多 TU 包含导致 ODR 冲突）：
  - 按完整规则逐码点生成全部页，**不将页 0 固定为全 1**：页 0 覆盖 `0x000..0x0FF`，其中 `U+00AD`（Cf）按规则为 0，必须独立生成；第一级页索引大小 `0x1100`（`cp >> 8`，覆盖 `0x000000..0x10FFFF`），索引值指向唯一页；第二级每页 256 个 `uint8_t`（值 0/1/2）。按此规则唯一页数为 **105** 页（含独立页 0）。实现可选择 `uint8_t`/`uint16_t` 页索引：`uint8_t` 为 4,352B + 105×256B=26,880B，合计 **31,232B（约 30.5KiB）**；`uint16_t` 为 8,704B + 26,880B，合计 **35,584B（约 34.75KiB）**；保持静态只读，无运行期初始化/分配。
  - 查询：`cp < 0x80` 返回 1；`cp > 0x10FFFF` 防御性返回 1；否则 `kWidthPages[kPageIndex[cp >> 8] * 256 + (cp & 0xFF)]`，两次数组访存 + 位移掩码，O(1)、无循环、无常驻可变状态。
  - 生成脚本 `testing_scripts/gen_unicode_width_table.py`（按 `testing.md` 测试脚本统一归档在 `testing_scripts/`；仅依赖 Python 标准库 `unicodedata`）：检查 `unidata_version == "15.0.0"`；生成/覆盖 `src/UnicodeWidthTable.h`（UTF-8 with BOM，固定换行/确定性输出，不含生成时间戳或绝对路径，含版本/计数/生成注释与静态 `const` 数组）；生成器自检断言：7 个重叠组合记号 `U+302A..302D`/`U+3099`/`U+309A`/`U+16FE4` 均为 0、`U+00AD=0`、`U+20000=2`、`U+0301=0`、`U+200D=0`、`U+FE0F=0`、`U+FF0C=2`、`U+FF71=1`、`U+1F600=2`、`U+10FFFF=1`、唯一页数 105、归表后 0 列 2,168 码点/2 列 182,509 码点；提供 `--check` 按当前 Python 数据重算并与入库文件**逐字节**比对（含 BOM/换行，缺 BOM 或内容不一致即退出非零；人工/CI 可校验表未被漂移）。脚本不参与运行时，不进入 release。
- **解码与计列**：`taColumnAt` 在 `len = taStrictUtf8SeqLen(text, pos, lineEnd) > 1` 且 `pos + len <= offset` 时（仅此时读取 `pos..pos+len-1`，严格校验已保证续字节合法且值在有效码点范围）解码 `uint32_t cp`：
  - `len==2`: `((b0 & 0x1F) << 6) | (b1 & 0x3F)`
  - `len==3`: `((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F)`
  - `len==4`: `((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F)`
  - `col += unicodeDisplayWidth(cp)`（0/1/2），`pos += len`；`len <= 1` 仍 `col += 1; ++pos`；不完整码点 `pos + len > offset` 仍 `break`。
  - 注：`taColumnAt` 当前 `:714` 传 `text.size()` 给 `taStrictUtf8SeqLen`；改为传 `lineEnd` 语义等价（合法 UTF-8 序列不可能跨过 `0x0A`），代码更明确不越读行尾；`taSnapBoundaryForward` 保持现状（不引入行为变化）。
- **伪代码（`taColumnAt` 修订后，其余结构不变）**：
  ```cpp
  int taColumnAt(const std::string& text, int lineStart, int offset, int tabWidth) {
      // ... 既有 lineStart/lineEnd/offset clamp ...
      int col = 0, pos = lineStart;
      while (pos < offset) {
          if (text[pos] == '\t') {
              col += tabWidth - (col % tabWidth);
              ++pos;
          } else if (static_cast<unsigned char>(text[pos]) < 0x80) {
              col += 1;
              ++pos;
          } else {
              const int len = taStrictUtf8SeqLen(text, static_cast<size_t>(pos), static_cast<size_t>(lineEnd));
              if (len <= 1) { col += 1; ++pos; }
              else if (pos + len > offset) { break; }
              else {
                  const uint32_t cp = taDecodeUtf8(text, pos, len);
                  col += unicodeDisplayWidth(cp);   // 0/1/2，Unicode 15.0.0 静态表
                  pos += len;
              }
          }
      }
      return col;
  }
  ```
  （`taDecodeUtf8` 为 `TextArea.cpp` 匿名命名空间内部纯函数；`unicodeDisplayWidth` 仅在该内部头暴露，不进入公开头/C ABI/Binding。）

### 3.2 接入点与行为示例

- `TextArea::applyTabIndent` 无需结构性改动：`:785-786`（无选区）、`:800-801`（单行选区）、`:828-830`（多行 `leadCol`）继续调用 `taColumnAt`，自动采用显示列；`:853-896` Shift+Tab 不调用该函数，保持原规则。
- **预期用例（`tab-width=4`；`|` 表示光标，`[]` 表示选区；字节偏移用于白盒/测试断言）**：

| 输入（UTF-8 内容） | 光标/选区与显示列计算 | Tab 结果 | 说明 |
|---|---|---|---|
| `"中|"`（3 字节） | 光标 offset=3，`中`=2 列，`col=2`，`count=2` | `"中  |"`（cursor=5） | CR 核心用例；旧实现补 3 空格得显示列 5 |
| `"中文|"`（6 字节） | offset=6，`中`2+`文`2=4，已在制表位，`count=4` | `"中文    |"`（cursor=10） | CR 核心用例；旧实现补 2 空格得显示列 6 |
| `"中a|"`（4 字节） | `2+1=3`，`count=1` | `"中a |"`（cursor=5，显示列 4） | 混合宽+ASCII |
| `"a中|"`（4 字节） | `1+2=3`，`count=1` | `"a中 |"`（cursor=5，显示列 4） | 宽字符在 ASCII 后 |
| `"中x"` 中选中 `x`：`"中[x]"` | 选区 [3,4)，左端 `col=2`，`count=2` | `"中  |"`（cursor=5，清选区） | 单行选区替换 |
| `"中  "` 选中两空格 [3,5) | 左端 `col=2`，`count=2`，选中==目标空格串 | 文本不变 `"中  "`，cursor=5，无选区/无历史/无回调 | 单行相同空格串分支保持 |
| `"中 "` 选中一空格 [3,4) | 左端 `col=2`，`count=2`，选中!=目标 | `"中  "`（cursor=5），一次撤销/一次回调 | 选区长度变化替换 |
| `"中\t|"`（4 字节） | `中`=2，`\t` 推进到 4（+2），已在制表位再补 4 | `"中\t    |"`（cursor=8） | 已有 `\t` 前有宽字符，按显示列推进到 4 |
| `"\t中|"`（4 字节） | `\t` 到 4，`中` 到 6，`count=2` | `"\t中  |"`（cursor=6） | `\t` 后宽字符 |
| `"😀|"`（U+1F600 4 字节） | EAW W → 2 列，`count=2` | `"😀  |"`（cursor=6） | 完整 4 字节 emoji 2 列；旧实现 1 列会补 3 空格 |
| `"e\u0301|"`（`e`+组合重音） | `e`=1，`U+0301` Mn=0 → `col=1`，`count=3` | `"e\u0301   |"`（cursor=6） | 组合字符 0 列 |
| `"か\u3099|"`（`か`+组合浊点；U+3099 同时为 EAW W） | `か`=2，`U+3099` Mn=0（零宽优先）→ `col=2`，`count=2` | `"か\u3099  |"`（cursor=8） | 重叠组合记号按 0 列；若错按 W/F=2 会补 4 空格 |
| `"\u00AD|"`（U+00AD 软连字符 Cf，页 0，2 字节） | 0 列 → `col=0`，`count=4` | `"\u00AD    |"`（cursor=6） | 页 0 必须按规则生成，不可固定全 1 |
| `"😀\u200D👍|"`（emoji+ZWJ+emoji，11 字节） | `2+0+2=4`，`count=4` | `"😀\u200D👍    |"`（cursor=15） | 多码点 emoji 按码点求和、不做字形簇合并 |
| `"±|"`（U+00B1，EAW A）、`"ｱ|"`（U+FF71，EAW H） | 各 1 列，`count=3` | 各补 3 空格 | 歧义/半角按 1 列 |
| `"Ａ|"`（U+FF21 F）、`"。|"`（U+3002 W）、`"あ|"`/`"ア|"`/`"한|"` | 各 2 列，`count=2` | 各补 2 空格 | 全角/宽标点/假名/谚文/全角 ASCII 2 列 |
| `"\xF0\xA0\x80\x80|"`（U+20000 CJK Ext B） | EAW W 4 字节码点=2，`count=2` | 补 2 空格（cursor=6） | 4 字节宽字符解码 |
| `"中\xFF|"`（合法宽字符后跟非法字节） | `中`=2 + `0xFF`=1 → 3，`count=1` | `"中\xFF |"` | 非法字节 1 列、合法字符仍按宽表 |
| `"你"` 光标 offset=1（或 2，码点内） | `snap` 到 3；`col=2`，`count=2` | `"你  "`，三字段=5；undo 还原原始字段（offset=1 时为 1,1,1；offset=2 时为 2,2,2） | 规范化语义不变，仅空格数/字段按新列宽；原字段因输入而异 |
| `"你"` 选区 [1,2)（cursor=2） | 两端 `snap` 到 3（空选区）；`col=2`，`count=2` | `"你  "`，三字段=5；undo 还原原始字段（1,2,2） | 选区端点均位于码点内 |
| `"你a"` 选区 [1,4) | snap 为 [3,4)（选 `a`）；左端 `col=2`，`count=2` | `"你  "`（cursor=5）；undo 还原 [1,4) 且 cursor=4 | 旧断言 3 空格/字段 6 需更新 |

- **多行选区预期（`tab-width=4`）**：
  - `"中\n文"` 全选 `[0,7)`：两行 `wsEnd=0`，`leadCol=0`，各补 4 空格 → `"    中\n    文"`（宽字符不是前导 ASCII 空白，不参与 `wsEnd`；`leadCol` 仍为 0）；
  - `"\t中\n中文"` 全选：line0 `wsEnd=1`（`\t`），`leadCol=4`，`k=4` → `"\t    中"`；line1 `wsEnd=0`，`leadCol=0`，`k=4` → `"    中文"`；
  - `"　中\nx"`（首字符 `U+3000` 全角空格，字节 `E3 80 80`）：line0 `wsEnd=0`（不是 ASCII `' '`/`'\t'`），`k=4` → `"    　中"`；line1 `k=4` → `"    x"`；说明全角空白按内容处理，不被 `wsEnd` 吃掉；
  - `"中\t\nx"` 全选：line0 无前导 ASCII 空白（`wsEnd=0`，`leadCol=0`，`k=4`）→ `"    中\t"`（多行缩进在行首插入，不在行内 `\t` 后）；line1 → `"    x"`；
  - 上述文本用例同时断言一次 `text-changed`/单个 undo 步、undo/redo 完整恢复文本与三字段（沿用既有 T3/T4/T5/T10 断言）。
- **Shift+Tab 预期（保持既有语义，不依赖列宽）**：`"    中文"` → `"中文"`；`"    \xE4\xBD\xA0"`（4 空格 + `你`，选区 5..6 在码点内）→ `"你"`、三字段=3；无前导空白 `"中文"` 无 hunk、不写回规范化字段、不回调/不入历史但消费；混合前导 `"  \t"`、`"\t   "` 规则不变。
- **边界与不变项**：
  - `tab-width=1`：每个 `count = 1 - (col % 1) = 1`（无论宽字符多少）→ Tab 只插 1 空格（如 `"中"` → `"中 "`）；`tab-width=16`：按显示列模 16 补到下一倍（如 `"中"` col=2 → 补 14 空格 `"中              "`，显示列 16）；
  - `columnAt` 的 `lineStart/lineEnd/offset` clamp 与原行为一致；`offset` 在合法码点内部时直接调用不计该码点；实际 Tab 前已由 `snapUtf8BoundaryForward` 对齐；
  - 三字段映射公式、hunk 排序、`entry.before` 原始值捕获、单行相同空格串 `commitSelectionOnly`、Shift+Tab 无 hunk 断合并组、`CodeEditor` span 清空/一次 `text-changed`/不触发全量重建等全部不改（CR20261226002 设计 §3.2.3/§3.2.4/§3.3 继续有效，仅列宽定义被本 CR §3.1 替换）。

### 3.3 性能分析

- `taColumnAt` 每次遇到合法多字节码点：严格长度校验 O(1)（已存在）+ 解码常数位运算 + 一次两级数组查表 O(1)（2 次访存），无分配、无锁、无 locale/系统调用、无字体渲染调用；相比旧实现多常数次操作，单行缩放仍与光标前字节数 O(L) 线性（旧实现已如此）。
- 多行选区 Tab（20k 行样本）：`wsEnd` 仅扫描行首 ASCII `' '`/`'\t'`，`leadCol` 仅见 ASCII 字节；宽表不参与，耗时与 CR20261226002 批处理路径一致；保持 `layoutRebuildCount==0`、`textCopyCount==0`、hunk 数 20000、一次 undo 步，三后端 Release 20k 行门禁仍为 ≤100ms（复测并更新基准报告）。
- 静态表约 30.5–34.75KiB（31,232–35,584B，105 页）只读数据，随 core 库加载常驻（不需要运行期初始化）；对 20k 行/百万次查询具有 L1/L2 缓存友好性。新增宽字符单行测试（10,000 个 CJK 字符，约 30KB）仅记录 Release Debug 耗时，不设 CI 硬门禁，验证实际宽字符列计算未见异常开销。
- 不影响绘制热路径（draw/update/word-wrap/滚动/measureText 不调用 `taColumnAt`）。

## 4. 兼容、风险与限制

1. **预期行为变化（仅宽字符缩进）**：对不含合法多字节码点的行（ASCII 可打印/控制字节、`\t`、非法/不完整 UTF-8 字节）新旧列宽结果完全相同（ASCII 1、Tab 制表位、非法字节每字节 1），已有 ASCII 断言/界面行为不变；对含 EAW `W/F` 宽/全角码点或 `Mn/Me/Cf` 零宽码点的行，Tab 补空格数按新显式规则变化（这是本 CR 修复目标）；EAW `A`/`H`/`Na`/`N` 等仍按 1 列，结果不变。属性默认值（TextArea `tab-indent=false`、CodeEditor `tab-indent=true`、`tab-width=4`）、范围 `1..16`、主题/布局解析均不变，无需迁移用户布局。
2. **确定性表与实际字体像素的差异**：本 CR 按 CR 要求使用固定 Unicode 属性表而非字体像素测量；在非严格等宽/字体回退/字形合成（如彩色 emoji 连字、`❤\uFE0F`、ZWJ 序列、歧义宽度字符选择 2 列显示的语言环境）下，逻辑显示列可能与实际字形像素宽度不完全相等；等宽 CJK 字体下汉字/全角/假名/谚文/常见宽 emoji 与 2 列预期一致。若未来需要字素簇/字形宽度模式，另立 CR。
3. **Emoji/组合字符口径风险**：多码点 emoji 序列按码点求和（可能比渲染字形宽），VS16 不改变基字符列宽（`❤` 按 1 列、`❤\uFE0F` 仍 1 列），肤色修饰符各 2 列；组合记号 0 列且不做字素簇边界插入保护；这些均在设计/用户手册明确说明并测试锁定，避免被误认为按视觉字形宽。
4. **Unicode 版本固定**：固定 Unicode 15.0.0；后续新版本新增的字符若落在 15.0.0 未分配的 W/F 区间按 15.0.0 数据可能为 1，须显式更新生成脚本版本与表并补测试（另立 CR）。生成脚本版本校验避免不同机器静默生成不同表；`--check` 用于核对入库表一致性。
5. **与 CR20261226002 文档/测试的一致性**：CR20261226002 设计 v1.9 旧口径（所有完整码点 1 列）及部分测试断言与新实现冲突；实施时必须同步升版修订其 §2.1（“逻辑列”术语）、§3.2.1（规则与 `"你"`/`"你a"` 示例）、§3.2.2/§3.2.3（引用与示例）、§4（文档/截图计划）、§5.6（`tabWidth` 按严格 UTF-8 码点计数、CJK/emoji=1 列规则）、§6.1 T2（`"你"`/`"你a"` 期望与“合法 4 字节 emoji 按 1 列”改为显示列口径）、§7 确认项 2、§9/§10/§11（含 §11.4 后续修订），并更新 `docs/controls/textarea.html` 等手册与截图，不得只改代码不改文档；在评审通过前不修改旧文档/源码/测试/用户手册/截图。
6. **性能/正确性风险缓解**：O(1) 表无循环/无分配；生成器按 Unicode 数据自动产出避免手工漏区间；单元测试覆盖 ASCII、非法字节、CJK/假名/谚文/全角/半角、4 字节 CJK、emoji/ZWJ/组合/歧义/重叠组合记号（U+3099 等）、`\t` 混合、宽字符单行/多行选区、宽度 1/16 边界与 20k 行门禁；`taColumnAt` 内使用 `lineEnd` 限制严格校验，避免跨行读取；保持 `int col` 上限（行字节数×2，与既有范围无新增溢出风险）。
7. **交付影响面**：不新增/修改头文件公开 API、C ABI、Binding、DynamicApi、schema、PropertyNames/主题；`release/` 只需重建并同步三后端 core 库及文档/截图（headers/schema/tools 无差异，仍执行 `check_release_headers.py --submodule-root` 与发布一致性核对）；设计器仓库只读（仅实施交付时同步 submodule）。

## 5. 自动化测试与验收计划

> 现有基线（CR20261226002 v1.9）：`test_cr_text_tab_indent` 123/123、`test_cr_text_tab_indent_cabi` 44/44、`test_release_binding_probe` 84/84、`test_fromsource_cabi` 三后端通过、tools ctest 79/79、全量 SDL3 Debug 回归 124 OK / 0 FAILED。实施后断言数量会变化，设计不预写最终计数，实施记录以实际运行日志为准。

### 5.1 标准 C++ 专项 `test/test_cr_text_tab_indent.cpp`

| 编号 | 场景 | 关键断言（新增/修订） |
|---|---|---|
| T1 | 属性/默认/非法值（回归） | 保持 CR26002 全部断言不变：TextArea 默认 `tab-indent=false`/`tab-width=4`、CodeEditor 默认 `true`/4、1..16 边界/非法拒绝、属性修改不改文本/历史/回调 |
| T2 | Tab 基础制表位与显示列（修订+扩充） | 既有 ASCII/`\t`/空行/width=1/16/`tab-width` 停靠断言全部保持不变；修订 UTF-8 规范化用例：`"你"` 光标 offset=1（原始三字段 1,1,1；或 offset=2 原始 2,2,2）→ snap 3、`col=2`、Tab 得 `"你  "`（2 空格）且三字段=5，undo 还原对应原始字段；`"你"` 选区 [1,2)（cursor=2，原始字段 1,2,2）→ 两端 snap 3（空选区）、`col=2`、Tab 得 `"你  "`、三字段=5，undo 还原 (1,2,2)；`"你a"` [1,4) → snap [3,4) 选 `a`、`col=2` → `"你  "`（cursor=5）、undo 还原 [1,4) 且 cursor=4；新增显示列用例：`"中"`→`"中  "`(5)、`"中文"`→`"中文    "`(10)、`"中a"`/`"a中"`→各 1 空格、全角 `"，"`/`"！"`/`"Ａ"`/`"　"`、假名 `"あ"`/`"ア"`、谚文 `"한"`、4 字节 `"𠀀"`(U+20000) 各补 2 空格；`\t` 混合：`"中\t"`→`"中\t    "`(cursor=8)、`"\t中"`→`"\t中  "`(cursor=6)、`"a\t中"`（col 6→补 2 空格得 `"a\t中  "` cursor=7）、`"中a\t"`（col 4→补 4 空格得 `"中a\t    "` cursor=9）；emoji/零宽/歧义：`"😀"`(U+1F600)→2 空格、`"😀\u200D👍"`→4 空格、`"e\u0301"`→3 空格、`"❤\uFE0F"`(1+0)→3 空格、`"±"`/`"ｱ"`→3 空格、`"中\u0301"`→2 空格、`"e\u0301a"`→2 空格；**重叠组合记号与页 0 边界**：`"\u3099"`（独立 Mn/EAW W→0 列，补 4 空格得 `"\u3099    "` cursor=7）、`"か\u3099"`（2+0→补 2 空格得 `"か\u3099  "` cursor=8）、`"中\xF0\x96\xBF\xA4"`（U+16FE4，UTF-8 `F0 96 BF A4`，2+0→补 2 空格得 `"中\xF0\x96\xBF\xA4  "` cursor=9）、`"\u302A"`（0 列→补 4 空格得 `"\u302A    "` cursor=7）、`"\u00AD"`（Cf/页 0 0 列，补 4 空格得 `"\u00AD    "` cursor=6）、`"a\u00AD"`（1 列→补 3 空格得 `"a\u00AD   "` cursor=6）；非法/截断字节 `"\xFF"`/`"\x80"`/`"\xE4"`/`"\xE4\xBD"`（逐字节 1 列）与 `"中\xFF"` 混合；宽度边界：`"中"` `tab-width=1`→`"中 "`（cursor=4）、`"中"` `tab-width=16`→补 14 空格（显示列 16，cursor=17）；`columnAt` 内部偏移 `break`/行尾 clamp 分支保持原实现、不经 Tab 触达（由代码检视确认），本项仅验证规范化后的码点边界行为 |
| T3 | 单行选区/含换行边界（修订+扩充） | 既有 `"abcdef"`、含 `\n`/末尾空行/反向选区/端点边界用例不变；新增 CJK 单行选区：`"中x"` 选 `x`（字节 3..4）→ `"中  "`（cursor=5）一次历史/一次回调/undo 恢复选区；反向选区 `"中x"` `setSel(4,3,3)` → 同样结果；`"中  "` 选中两空格（[3,5)）走相同空格无变化分支（无历史/无回调/清选区/cursor=5）；`"中 "` 选一空格（[3,4)）→ 替换为 2 空格 `"中  "`（一次历史/回调）；`"中文"` 选 `"文"`（[3,6)）→ `"中  "`（替换整个 `文` 为 2 空格）；`"中x\ny"` 选区跨换行仍走多行缩进不替换/不删换行 |
| T4 | 多行选区 Tab（扩充） | 既有混合前导/空行/三位置映射用例不变；新增 `"中\n文"` 全选（[0,7)）→`"    中\n    文"`，三字段 `selStart=4/selEnd=15/cursor=15`；`"\t中\n中文"` 全选→`"\t    中\n    中文"`；`"  中文\nx"` 全选→`"    中文\n    x"`（line0 `wsEnd=2`、`leadCol=2`、`k=2`）；`"　中\nx"` 全选→`"    　中\n    x"`（U+3000 非 `wsEnd` ASCII 空白）；`"中\t\nx"` 全选→行首插 4 空格 `"    中\t\n    x"`（不在行内 `\t` 后插入）；验证多行仍一次 `text-changed`、一次 undo/redo、无字面 `\t` 插入、三字段独立映射符合 §3.2.3 既有公式 |
| T5 | 多行/单行 Shift+Tab（回归+补充） | 保留全部既有混合空白/规范化/无 hunk 用例（`"    \xE4\xBD\xA0"` 选区 5..6、`"  \t"`、`"\t   "`、`" \t code"` 等）；新增 `"    中文"` Shift+Tab→`"中文"`、`"中文"` 无前导空白无 hunk（不写回/不回调/不入历史/消费 true），证明 Shift+Tab 不依赖宽列且无回归 |
| T6/T7/T14 | 焦点/布局/Schema/C ABI 属性/主题（回归） | CR26002 既有 Bench 根入口、`Ctrl+Tab`、只读/`tab-indent=false` 焦点遍历、布局/validator/part-types/主题显式优先级/变体/响应式全部保持不变（无 schema/PropertyNames/Theme 改动）；`validate_layout --strict` 正例 1 + 负例 5 既有 fixtures 回归 |
| T2b/T8 | CodeEditor 真实路径/增量/像素/滚动（扩充） | 保留 CodeEditor ASCII 增量断言（`layoutRebuildCount==0`、`textCopyCount==0`、一次 `text-changed`、清 span/回调重提、undo/redo）；新增 CodeEditor 默认 `tab-indent=true` 下 `"中"` Tab→`"中  "`（cursor=5）、`"中文"` Tab→`"中文    "`（cursor=10）、单行选区 `"中x"`→`"中  "`、undo/redo 完整恢复且增量计数/span 清空语义不变；直接 `handleEvent(Tab)` 与 Bench 根路径各覆盖 CJK |
| T9/T10 | TextArea 行缓存/word-wrap 与 undo 合并（回归+扩充） | word-wrap=true 下含中文行 Tab 一次重建行且文本正确；Tab 作为独立 undo 步不与前后键入合并；中文 Tab 后 undo/redo 三字段与文本精确；单行相同空格串/Shift+Tab 无 hunk 断组回归 |
| T12 | 20k 行性能/计数门禁 + 宽字符测量 | 保留 `CodeEditorSample::Generate(2*1024*1024, 20000, 8192)` 20k 行多行 Tab/Shift+Tab/undo 断言：hunk=20000、`layoutRebuildCount==0`、`textCopyCount==0`、文本恢复正确；计时仍打印并记录（Release 三后端参考门禁 ≤100ms，非 CI 硬门禁，条件验收）；新增 T12b 宽字符单行测量：构造 10,000 个 `"中"`（30,000 字节）单行，光标置末尾，计时 `handleTabKey(false)`（`setText` 不计时；`tabWidth=4`，20,000 列已在制表位→补 4 空格，断言长度+4 且前缀完整），同时打印耗时（不设硬门禁，记录到基准报告；耗时包含 CodeEditor 单行增量编辑/可见性路径） |
| T13 | 三层次测试（同步更新） | 集成：`test/test_fromsource_cabi.cpp` 在既有 JSON 布局 smoke 中追加宽字符 Tab 断言（TextArea 输入 `"中"` 后 Tab，例如 `tab-width=3` → 1 空格；或新增 JSON 控件/CodeEditor 用例，保留既有 ASCII 断言与导出解析），三后端 Debug/Release 通过；独立 C ABI：`test/test_cr_text_tab_indent_cabi.cpp` 更新旧 `"你a"` 期望并新增 CJK 真实键盘用例（见 §5.2）；`test_release_binding_probe.cpp` 追加 Binding 层宽字符 Tab 验证（见 §5.2）；全部 `auto=5` + `timeout` |

### 5.2 C ABI / 集成 / Binding 专项

- `test/test_cr_text_tab_indent_cabi.cpp`（JSON 布局 + 真实 `UI_EVENT_KEY_DOWN`，三后端 Debug/Release，`auto=5`）：
  - 修订既有 `"你a"`（tab-width=2，选区 [1,4)）期望：snap 后选区 [3,4) 选 `a`，左端显示列 2、补 `2 - (2%2)=2` 空格 → `"你  "`（不再是 `"你 "`），undo 恢复文本与 raw 选区；
  - 新增（`tab-width=4`，TextArea 与 CodeEditor 均走点击聚焦 + 真实按键）：`"中"` → Tab → `"中  "`；`"中文"` → Tab → `"中文    "`；`"中\t"` → Tab → `"中\t    "`；单行选区 `"中x"` 选 `x` → Tab → `"中  "`；`"中  "` 选中两空格 → 相同空格串分支（文本不变、无历史、清选区 cursor=5）；**重叠组合记号与页 0 边界**：`"\u3099"` → Tab → `"\u3099    "`、`"か\u3099"` → Tab → `"か\u3099  "`、`"\u302A"` → Tab → `"\u302A    "`（cursor=7）、`"中\xF0\x96\xBF\xA4"`（U+16FE4，UTF-8 `F0 96 BF A4`）→ Tab → `"中\xF0\x96\xBF\xA4  "`（cursor=9）、`"\u00AD"` → Tab → `"\u00AD    "`、`"a\u00AD"` → Tab → `"a\u00AD   "`；**宽字符宽度边界**：TextArea 与 CodeEditor 均设 `tab-width=1`、文本 `"中"`、`uiEditBoxSetSelection(len,len)` 光标置末尾后真实 Tab → `"中 "`（cursor=4），设 `tab-width=16`、文本 `"中"` 后真实 Tab → 补 14 空格（长度 17、cursor=17，显示列 16），各 undo/redo 恢复并还原 `tab-width`/`tab-indent`；保留既有 `"\xFF"`（tab-width=2→`"\xFF "`）断言；新增非法字节 `"\xFF"`（tab-width=4→`"\xFF   "`）与 `"中\xFF"`（`"中\xFF "`）；undo/redo 文本+选区恢复；CodeEditor 默认 tab-indent=true 与 tab-indent=false/read-only 焦点遍历回归；既有 ASCII/空行/反向选区/无 hunk/主题显式/布局浮点不占位断言全部保留；
  - 通过 `uiSetString`/`uiEditBoxSetSelection` 设置文本/选区后重新聚焦/按真实按键路径；断言一次 undo 步与 `UICornerstone_EditBox*` 结果。
- `test/test_fromsource_cabi.cpp`：保留既有 EditBox/TextArea/CodeEditor ASCII smoke 与全部通用导出测试；追加宽字符 smoke（UTF-8 `"中"` 经 `fsText` 输入或布局文本，再真实 `Tab` 按键，验证显示列补空格，文本属性/撤销可恢复）；三后端 Debug/Release 通过。
- `test/test_release_binding_probe.cpp`：保留 CR20261226002 的 `tab-indent`/`tab-width` release 头常量与读写往返断言（且用 `release/binding/include` 编译）；新增 Binding 层宽字符 Tab 冒烟（复用现有 `pushMouseClick/pushTextInput` 与 `Dyn::API().fnPushUIEvent` 注入 `UI_EVENT_KEY_DOWN` Tab，真实事件循环 pump；验证 TextArea/CodeEditor 在 release DLL 上 `"中"`/`"中文"` Tab 结果与显示列预期，不新增 Binding 方法/符号）；三后端 Debug/Release 通过。
- 既有专项回归（三后端 Debug/Release，按既有脚本）：`test_editbox`、`test_editbox_offset`、`test_cr_code_editor`（161/161）、`test_cr_code_editor_large_selection`（74/74）、`test_cr_edit_undo_redo`（185/185）与 `_cabi`（59/59）、`test_cr_theme_explicit_text`（107/107）、`test_cr_theme_bool`、`test_cr_focus_ring_source`、`test_cr_tab_trailing`、`test_gaps_cabi`、`test_combobox`、`test_numericupdown`、`test_release_binding_probe`；`build/tools` Debug/Release ctest 79/79（schema/PropertyNames/Theme 无改动）；`bash testing_scripts/run_regression.sh` 全量 SDL3 Debug 回归（基线 124 OK / 0 FAILED，目标 0 FAILED）。

### 5.3 性能/发布/文档验收

- 性能：T12 既有 20k 行断言/计数全部通过；Release 三后端实测多行 Tab/Shift+Tab/undo 耗时均 ≤100ms（参考机条件门禁，记录到 `design/test-reports/CR20261226002_TabIndentPerf.md` 的 CR20261227001 复测小节，含日期/样本/三后端数值/hunk/计数；Debug 仅参考；同步更新 `design/test-reports/README.md` 索引/说明以登记该复测）；T12b 10k CJK 单行耗时打印并记录（`Temp/` 原始日志，正式报告可选归档）；验证表查询为 O(1) 静态查表、无新增分配/系统调用。
- 表校验：`python -X utf8 testing_scripts/gen_unicode_width_table.py --check` 通过（含 BOM/换行逐字节比对与抽样值断言）；生成器版本断言 15.0.0；`src/UnicodeWidthTable.h` 为 UTF-8 with BOM。
- 文档/截图：见 §6；实施后按 `manual_shots` 实际渲染生成/校验新截图，`docs/assets/controls/layouts/*.json` 剥离 `_` 元数据后 `validate_layout --strict` PASS。
- 发布：三后端 Debug/Release 构建与测试；Release 三后端 DLL/tools 重建同步 `release/` 与设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`）；`python testing_scripts/check_release_headers.py --submodule-root` PASS（PropertyNames 803 常量不变）；`release/` 与子模块文件零差异核对；记录 DLL/相关产物 SHA-256；独立代码检视闭环通过后交付。

## 6. 文档、手册、截图与发布更新计划（实施后）

1. **CR20261226002 设计修订（v1.9 → v1.10）**：
   - 顶部状态/约束补 CR20261227001 后续修订说明；§2.1、§3.2.1（含 `:106/:114` 严格校验说明）、§3.2.2/§3.2.3、§5 第 3/4 项（`:234-235`）、§6.1 T5（`:253`）、§7 第 4 项（`:274`）等全部现行章节“逻辑列”术语统一为“等宽显示列”，并注明仅涉及 ASCII/`\t` 的示例数值（`"  \t"`/`"\t   "` 等）在新口径下保持不变；§3.2.1 标题/正文把“逻辑列定义（UTF-8 安全）”改为“等宽显示列定义（UTF-8 安全）”，用本设计 §3.1 规则替换旧“中文/emoji 任意完整码点 1 列、不依赖 wcwidth/像素宽”，补充组合/零宽 emoji/歧义/非法字节协议、Unicode 15.0.0 与 O(1) 表、示例 `"你"`/`"你a"`（`:119-124`）更新为 2 空格/字段 5；§3.2.2/§3.2.3 涉及列/示例的引用同步为显示列（三字段映射/多行 `wsEnd`/Shift+Tab 规则不变）；
   - **§4 文档/截图计划（`:223-228`）更新**：`docs/controls/textarea.html`/`code-editor.html` 的列宽描述、`docs/appendix/properties.html`/`declarative-syntax.html`、新增 CJK 截图布局/PNG/README、TextArea 现有 ASCII 截图换等宽字体后的刷新说明；`docs/theme.html` 无需列宽语义改动（仅属性语法既有内容）；
   - **§5.6（`:237`）更新**：旧“`tabWidth` 按严格 UTF-8 码点计数（完整码点 CJK/emoji=1 列）”改为按本设计等宽显示列规则（W/F=2、Mn/Me/Cf=0 优先、ASCII/歧义/半角/其余=1、非法字节每字节 1），同时把“`columnAt` 按 §3.2.1 …”相关查询/计列措辞统一改为按等宽显示列查询；保留 UTF-8 规范化/三字段/`wsEnd` 语义；
   - **§6.1 T2（`:250`）更新**：不仅改三条旧断言，还应把 T2 开头“UTF-8 中文/emoji 前光标列按码点计数”改为“按等宽显示列计数”；旧断言“合法 4 字节 emoji 按 1 列”“`"你"` → `"你   "`、三字段=6”“`"你a"` → `"你   "`、cursor=6”改为新显示列期望（`"你"`/`"你a"` → 2 空格、字段 5；emoji 按显示列=2）并补充重叠组合记号/U+00AD/宽度边界用例引用；保留历史修订注记；
   - §7 确认项 2 标注原“完整码点 1 列/不按东亚宽度”已被 CR20261227001 取代，记录新口径确认链接；§9 增 v1.10 修订行（保留 v1.0–v1.9 历史）；§10 增 CR20261227001 后续检视/评审记录（如有）；§11 增 §11.4 “CR20261227001 后续列宽修订”记录实施/测试/发布/独立检视结论并更新状态引用（历史数据不回改）。
2. **用户手册/文档**：
   - `docs/controls/textarea.html`：更新 §4.25.2.1 第一条列宽描述为“按等宽显示列计列：East Asian Width W/F=2、组合/零宽（Mn/Me/Cf）=0、ASCII（除 Tab）/歧义/半角/其余=1、非法字节每字节 1；`\t` 按当前显示列推进到下一制表位；UTF-8 码点内偏移仍向后对齐”；补一句 emoji/组合序列按码点求和、不按字形簇、歧义固定 1；明确多行缩进前导空白仅识别 ASCII 空格/Tab，U+3000 等全角空白按内容处理；增加中文 Tab 对比截图 figure（见下）；
   - `docs/controls/code-editor.html`：在 Tab/Shift+Tab 图注/说明或属性表下方补充相同列宽口径与限制（CodeEditor 默认 `tab-indent=true`；明确多码点 emoji/VS16 按码点列宽求和、不做字形簇合并），增加中文 Tab 对比截图 figure；更新 `tab-width`/`tab-indent` 行说明中的“显示列”措辞（不改属性语义）；
   - `docs/appendix/properties.html`：两处 `tab-indent`/`tab-width` 说明补“按等宽显示列（宽字符/全角=2、组合/零宽=0、其余=1）”；
   - `docs/appendix/declarative-syntax.html`（必做）：TextArea/CodeEditor 注释中的 `tab-width`/`tab-indent` 说明同步显示列口径（宽/全角=2、组合/零宽=0、其余=1）；
   - `design/API_Mapping_Table.md`（必做）：无新 API，仅在 Tab 行备注列宽口径修订（显示列规则见 CR20261227001，保持映射事实不变）；
   - `design/CR20261224001_CodeEditor_Design.md`：如引用 Tab 缩进处补充“列宽口径见 CR20261227001”交叉引用（不改变其设计内容）；
   - `README.md`：更新 `test_cr_text_tab_indent`/`test_cr_text_tab_indent_cabi`/`test_fromsource_cabi`/`test_release_binding_probe` 描述与最终断言数、性能复测结果，注明 CR20261227001 宽字符显示列修复；
   - 既有手册示例保持可运行（本 CR 不改 API/属性通道）；新增/刷新截图布局剥离 `_` 探针元数据后经 `validate_layout --strict` 通过。
3. **截图（必做，真实引擎渲染，显式等宽字体）**：
   - **字体事实与统一**：`EditBox` 默认字体为 `HarmonyOS_Sans_SC_Regular`（比例字体），CodeEditor 默认 `MapleMono_NF_CN_Regular`；比例字体下 `"中  x"` 无法呈现清晰 4 列网格。因此所有 TextArea Tab 截图（新增 CJK 图**并同步刷新现有 ASCII `textarea-tab-indent.json`/PNG**）显式设置 `"font": { "name": "maplemono-nf-cn-regular", "size": 14 }`，CodeEditor 两个 Tab 布局显式设置 `"font": { "name": "maplemono-nf-cn-regular", "size": 16 }`（与既有默认一致），保证同一控件截图字体/尺寸/背景统一；
   - 新增可复现布局 `docs/assets/controls/layouts/textarea-tab-indent-cjk.json` 与 `code-editor-tab-indent-cjk.json`（窗口/panel 720×340，暗色背景 `#171B22`，label 位于 y=12、控件位于 x=20/380,y=40,w=320,h=240，沿用现有 Tab 截图风格）：
     - `textarea-tab-indent-cjk.json`：左 `taBefore`（text `"中x"`，`tab-indent=false`，font MapleMono 14）为初始态；右 `taAfter`（text `"中x"`，`tab-indent=true`，`tab-width=4`，同 font）由 `_clicks: [{"x":520,"y":140}]` 聚焦、`_codeEditorSelect: [{"id":"taAfter","start":3,"end":3}]` 把光标放在 `中` 后（byte 3、`x` 前）、`_keys: [{"code":9,"mod":0}]` 注入真实 Tab → 文本 `"中  x"`（`x` 位于显示列 4）；左控件不执行按键；
     - `code-editor-tab-indent-cjk.json`：左 `ceBefore`（text `"中文x"`，`tab-indent=false`，`line-height=22`，font MapleMono 16）为初始态；右 `ceAfter`（text `"中文x"`，`tab-indent=true`，`tab-width=4`，line-height 22，同 font）同样点击 `(520,140)` 聚焦、`_codeEditorSelect: [{"id":"ceAfter","start":6,"end":6}]` 将光标置于 `中文` 后（byte 6、`x` 前）、`_keys: [{"code":9,"mod":0}]` 注入 Tab → 文本 `"中文    x"`（`x` 位于显示列 8）；
     - 图注明确左侧为初始态/右侧为按 Tab 后，旧实现的错误结果（`"中   x"` 列 5 / `"中文  x"` 列 6）仅作文字说明，PNG 只证明新实现行为；
   - 用 `testing_scripts/manual_shots.cpp`（沿用 `_clicks` 聚焦 → `_codeEditorSelect` 设光标 → `_keys` 注入 Tab 的真实顺序）生成 BMP 并转 PNG：`docs/assets/controls/textarea-tab-indent-cjk.png`、`code-editor-tab-indent-cjk.png`，同时按新字体重新生成 `docs/assets/controls/textarea-tab-indent.png` 与 `docs/assets/controls/code-editor-tab-indent.png`（CodeEditor 两张图均显式使用 MapleMono 16；重新生成或与既有图逐字节校验一致）；核对图注/实际渲染；`docs/assets/controls/README.md` 的布局/元数据清单补充两组布局、TextArea 显式等宽字体刷新说明及 `_keys`/`_codeEditorSelect` 用法；手册正文 figure 使用有意义 alt 文本并引用新截图。
4. **设计/历史/需求记录与发布**：
   - 设计文档修订、`requirements/UICornerstone_配合修改清单_2026-12.md` 镜像 CR 状态（设计器 open / 引擎 closed 仅在实施验证后置 closed，之前保持 open 与设计记录）、`design/guidelines/history.md` 追加分析/评审/实施/检视记录；在 `design/test-reports/CR20261226002_TabIndentPerf.md` 追加 CR20261227001 复测小节，并同步更新 `design/test-reports/README.md` 索引/说明登记该复测（现有报告索引已含 CR26002 条目，补充说明复测来源与章节）；
   - 发布构建三后端 Release DLL；tools 因无 schema/PropertyNames 改动按既有流程复验（如需重建则同步并核对），确保 `release/tools` 一致；同步 `release/` 与设计器 `subModules/UICornerstone/`（含 docs/assets 新图与更新页面、binding/include 等保持零差异；设计器仓库仅通过该交付通道写入）；记录哈希与文件差异核对结果；
   - **交付通知**：引擎侧发布/requirements 引擎项 closed 后，通知设计器交付 DLL/头/发布包同步，提醒设计器补 `auto=2` 中文 Tab 缩进回归断言并复验；设计器项在联调复验前保持 open。

## 7. 待设计器与用户评审确认事项

1. **显示列口径与表版本**：`taColumnAt` 改为确定性等宽显示列——Unicode 15.0.0 的 `East_Asian_Width W/F` 完整码点=2 列；`General_Category Mn/Me/Cf`（组合/零宽/格式控制，含与 W/F 重叠的 7 个组合记号及 `U+00AD` 等）优先=0 列；ASCII 字节（除 `\t`）=1 列（含控制字节/DEL 以兼容旧行为）；其余合法码点（EAW `A/H/Na/N` 等，歧义固定 1）1 列；非法/不完整 UTF-8 字节每字节 1 列；`\t` 按 `tabWidth - (col % tabWidth)`。不依赖 locale/字体像素/后端；多码点 emoji 按码点求和（不做 grapheme cluster、不识别 VS16/ZWJ 连字整体宽度，如 `❤\uFE0F`=1、`😀\u200D👍`=4）；是否确认。
2. **范围与语义保持**：仅修订 `TextArea.cpp` 的 `taColumnAt`（无选区/单行选区/多行 `leadCol` 共用）+新增内部 `src/UnicodeWidthTable.h`（O(1) 两级分页表，生成脚本 `testing_scripts/gen_unicode_width_table.py` 校验 Unicode 15.0.0/`--check`）；其余 CR26002/CR26001 语义保持不变（UTF-8 边界规范化、三字段选区映射、单行相同空格串 `commitSelectionOnly`、Shift+Tab 无 hunk 不写回、hunk 降序/单 undo 步/单次 `text-changed`、CodeEditor 增量/批处理、焦点/主题/属性/`tab-width` 1..16 全部不变）；`Shift+Tab` 字节级规则不依赖列宽不变；多行 `wsEnd` 仍只识别 ASCII `' '`/`\t`（U+3000 全角空格不纳入前导游程，按内容处理）；是否确认。
3. **不新增接口与交付边界**：不新增/修改任何属性、schema、PropertyNames、C ABI/Binding/DynamicApi 函数或主题规则；不改写已有 ASCII 行为；需要更新 CR20261226002 设计文档 v1.10、用户手册/属性速查/README、新增中文 Tab 对比截图布局与 PNG、更新性能报告并同步 release/设计器子模块；是否确认。
4. **测试与验收**：更新 `test_cr_text_tab_indent`（旧 `"你"`/`"你a"`/CABI `"你a"` 断言按新显示列修订，新增 CJK/全角/假名/谚文/emoji/零宽/组合/歧义/非法字节/`\t` 混合/单行选区/多行/宽度边界用例，以及重叠组合记号 `U+3099`/`U+302A`/`U+16FE4` 与 `U+00AD` 页 0 边界用例并在 CABI 同步覆盖）、`test_cr_text_tab_indent_cabi`、`test_fromsource_cabi`、`test_release_binding_probe`，覆盖 TextArea/CodeEditor 真实按键路径与三后端 Debug/Release；保持 20k 行 Tab/Shift+Tab/undo ≤100ms 性能门禁并新增宽字符单行测量记录；全量回归、tools ctest、headers/发布同步与独立文档/代码检视闭环；是否确认。
5. **文档/截图范围**：`docs/controls/textarea.html`、`code-editor.html`、`docs/appendix/properties.html`、`docs/appendix/declarative-syntax.html`、`README.md`、`design/API_Mapping_Table.md`、`design/CR20261226002_..._Design.md` v1.10、`design/test-reports/CR20261226002_TabIndentPerf.md` 及 `design/test-reports/README.md` 索引；新增 `textarea-tab-indent-cjk.png`/`code-editor-tab-indent-cjk.png`（真实引擎渲染，左初始/右按 Tab 对照，显式等宽字体；现有 TextArea/CodeEditor ASCII Tab 截图按显式等宽字体重新生成或逐字节校验一致；含布局/README）；`docs/theme.html` 无属性语义变更不改；是否确认。

> **设计器评审记录（2026-12-27）**：设计器对 `design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.5 评审结论 **通过（无阻塞项）**，同意按 v1.5 方案实施；评审意见 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261227001_设计器评审意见.md`；§7 五项待确认事项全部确认（显示列口径/Unicode 15.0.0 表、仅修订 `taColumnAt`+内部表、不新增/修改接口、测试与性能计划、文档/截图/发布与设计器后续 `auto=2` 中文 Tab 回归）。独立复核 Unicode 15.0.0 统计/页 0/105 页/31,232–35,584B 与源码行号一致。非阻塞建议已吸收至 v1.6：①`src/UnicodeWidthTable.h` 采用 C++17 `inline constexpr` 表与 `inline` 函数规避 ODR；②用户手册明确多码点 emoji/VS16 按码点列宽求和、不做字形簇合并；③交付后同步 `release/` → 设计器 `subModules/UICornerstone/` 并提醒设计器补 `auto=2` 中文 Tab 回归断言。

## 8. 实施拆分（评审通过后，依赖已完成的 CR20261226001/CR20261226002）

1. **内部表/算法**：新增 `testing_scripts/gen_unicode_width_table.py` 生成 `src/UnicodeWidthTable.h`（UTF-8 BOM、确定性输出、Unicode 15.0.0 断言与抽样/页数自检、`--check` 逐字节含 BOM 比对）；`src/TextArea.cpp` 引用内部头，新增 `taDecodeUtf8` 与显示列计列（`taStrictUtf8SeqLen` 传 `lineEnd`），修订 `taColumnAt`；`unicodeDisplayWidth` 与表采用 C++17 `inline constexpr` 静态数组/`inline` 函数（或仅单 TU 包含）避免 ODR 冲突；`src/UnicodeWidthTable.h` 不加入公开 include/release，不改 CMake 公共接口（如构建需要可仅加入 `CORE_SOURCES` 头列表，核心库共同使用）。
2. **测试**：按 §5 修订/新增 `test/test_cr_text_tab_indent.cpp`（T2/T3/T4/T5/T8/T9/T12 等）、`test/test_cr_text_tab_indent_cabi.cpp`、`test/test_fromsource_cabi.cpp`、`test/test_release_binding_probe.cpp`；运行生成器 `--check`；三后端 Debug/Release、性能复测、tools ctest、全量回归与发布头/文件一致性检查。
3. **文档/截图/发布**：按 §6 更新 CR26002 设计 v1.10、用户手册/appendix/README、新增截图布局/PNG/README（同步刷新现有 TextArea/CodeEditor Tab 截图）、性能报告与 `design/test-reports/README.md` 索引、requirements/history；重建 Release 三后端 DLL/tools 并同步 `release/` 与设计器子模块（仅交付通道），记录哈希；更新 requirements 引擎状态为 closed（设计器项保持 open，待设计器联调验收）；交付后通知设计器同步发布包并补 `auto=2` 中文 Tab 缩进回归断言复验。
4. **检视闭环**：代码/文档修改完成后按 AGENTS 启动全新独立只读代码检视会话（范围含源码/内部表生成器/测试/文档/截图/发布物/记录），发现问题修复后重新开新独立会话复检，直至无阻塞；结论同步设计文档/requirements/history。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-27 | 初稿（待独立文档检视与设计器/用户评审，未实施）：分析 CR20261227001 与 `taColumnAt` 根因；确定确定性等宽显示列规则（Unicode 15.0.0：EAW W/F=2、Mn/Me/Cf=0 优先、ASCII/歧义/半角/其余=1、非法字节每字节 1、Tab 制表位；emoji/组合按码点求和不做 grapheme cluster）；设计 O(1) 两级分页静态表与 `testing_scripts/gen_unicode_width_table.py` 生成/`--check`；列出预期示例、C++/CABI/fromsource/binding 测试、20k 性能门禁与宽字符测量、CR26002 设计 v1.10/用户手册/截图/发布更新计划、兼容风险与 5 项待确认事项 |
| v1.1 | 2026-12-27 | 吸收第一轮独立文档检视 5 项阻塞修订：B1 修正为零宽 357 区间/2,168 码点、纯 EAW W/F 121 区间/182,516 码点、归表后 2 列 122 区间/182,509 码点；删除页 0 固定全 1（保留 U+00AD=0），页数 105、表 31,232–35,584B（30.5–34.75KiB），生成器补抽样/页数断言、确定性输出与含 BOM 逐字节 `--check`；B2 T2 与 CABI 补重叠组合记号（U+3099/U+302A/U+16FE4）与 U+00AD 页 0 边界及宽字符 width 1/16 断言；B3 CR26002 v1.10 修订计划补 §5.6 与 §6.1 T2，并统一 §2.1 术语与 `"你"`/`"你a"` 期望；B4 截图方案显式 MapleMono 等宽字体（同步刷新 TextArea 现有 ASCII 图）、写明 rect/点击/选区/键位与旧实现仅文字说明；B5 修正记录口径为“未修改源码/测试/用户手册/截图/schema/release（仅产出设计稿及 requirements/history 记录）”；并吸收行号/措辞/测试细节/报告索引等非阻塞建议 |
| v1.2 | 2026-12-27 | 吸收第二轮独立文档检视 2 项阻塞修订：①修正 U+16FE4 测试字面量为 UTF-8 `\xF0\x96\xBF\xA4`（原 `\u` + 5 位十六进制（`16FE4`）误写（C++/JSON 仅取 4 位）、会误解析为 U+16FE+`'4'`），同步更新 T2 与 CABI 期望（`"中\xF0\x96\xBF\xA4"` 补 2 空格 cursor=9）；②CABI 补 `"\u302A"`→`"\u302A    "`（cursor=7）及 TextArea/CodeEditor `tab-width=1`（`"中"`→`"中 "` cursor=4）/`tab-width=16`（`"中"` 补 14 空格、长度 17/cursor=17）真实按键用例，使 §5.2 与 §7 第 4 项/记录一致；并吸收非阻塞建议：拆分 `"你"` cursor offset 与选区 undo 原始字段、头部关联行修订范围齐备、CR26002 §3.2.3/§3.2.4/§3.3 引用明确、§6 补“交付后通知设计器并提醒 auto=2 中文 Tab 回归”、CR26002 §5.6/T2 开头“按码点计数”一并改显示列、declarative-syntax/API 映射表改必做、报告索引必更新与 CodeEditor ASCII 图重新生成/逐字节校验、统一“独立文档检视”措辞 |
| v1.3 | 2026-12-27 | 吸收第三轮独立文档检视通过（无阻塞）后的非阻塞澄清：章节引用“§7.4”统一为“§7 第 4 项”；`U+16FE4` 旧写法措辞改为“原 `\u` + 5 位十六进制（`16FE4`）误写（C++/JSON 仅取 4 位）”；CR26002 修订计划补充 §3.2.1 `:106/:114`、§5 第 3/4 项 `:234-235`、§6.1 T5 `:253`、§7 第 4 项 `:274` 全部现行章节的“逻辑列→等宽显示列”术语统一并注明 ASCII/`\t` 旧示例数值不变；C ABI 区分既有 `"\xFF"` tab-width=2 与新增 tab-width=4 断言；§6.2 补既有示例可运行与截图布局 `--strict` 校验（不改变技术方案/统计/测试矩阵） |
| v1.4 | 2026-12-27 | 修复第四轮独立文档检视通过（无阻塞）发现的非阻塞文字/格式问题：纠正 v1.3 记录中 `\t` 反斜杠笔误（`ASCII/\t` 与 `"  \t"`/`"\t   "`）；CR26002 术语统一范围补全 §6.1 T5 `:253` 与 §7 第 4 项 `:274`（全部现行章节）；核对 §6 内部项引用（现行正文为“见 §6/按 §6”，无 §6.2 错误引用）；history v1.2/v1.3 条目间补空行；不改变技术方案/统计/实现与测试矩阵 |
| v1.5 | 2026-12-27 | 第五轮独立文档检视通过（无阻塞）后记录文字整理：修正 v1.4 记录中嵌套反引号写法，规范展示为 `ASCII/\t`；§6 内部项引用核对措辞调整为“现行正文为‘见 §6/按 §6’，无 §6.2 错误引用”；不改变技术方案/统计/实现与测试矩阵 |
| v1.6 | 2026-12-27 | 设计器评审通过（无阻塞项）与用户确认实施（设计 v1.6）：记录设计器评审意见（§7 五项全部确认）；吸收非阻塞建议——§8 内部表采用 C++17 `inline constexpr`/`inline` 函数规避 ODR，§6.2 补充 CodeEditor 手册明确多码点 emoji/VS16 按码点求和、非字形簇；状态转实施中 |
| v1.7 | 2026-12-27 | 实施/自测/文档/发布同步与首轮独立代码检视修复：Unicode 15.0.0 内部表/生成器；`taColumnAt` 替换显示列；C++/CABI/fromsource/binding 测试扩展；CR26002 v1.10/手册/属性速查/README/API 映射/截图（显式 MapleMono）/报告更新；release 与设计器子模块同步（295 文件 0 差异、headers 803 PASS）；首轮代码检视 2 阻塞（无关 history 误改恢复、API 映射 84/84→93/93）与非阻塞建议已修复；待第 2 轮代码检视 |
| v1.8 | 2026-12-27 | 第二轮全新独立只读代码检视通过（无阻塞）（第 1 轮 2 阻塞已闭合）；全量 SDL3 Debug 回归 124 OK / 0 FAILED 最终日志确认；两轮独立代码检视闭环完成，引擎项 closed，设计器项 open 待联调验收；requirements/history 同步 |
| v1.9 | 2026-12-27 | 设计器侧只读代码检视通过（无阻塞项）+ 设计器联调与独立代码/文档检视闭环（auto=2 1411/0、发布包 exe `e53f61dd…`）；修正头部 CR 状态行为 设计器 closed / 引擎 closed；新增 §11.4；requirements/history 同步最终状态 |

## 10. 独立文档检视记录（2026-12-27）

- 第一轮（v1.0，全新独立只读会话）：**不通过（5 项阻塞）**：B1 Unicode 表统计/页 0/表尺寸自相矛盾（U+00AD 被固定页 0 算成 1 列、7 个重叠组合记号导致区间计数口径混乱、104 页及 31–39KiB 体积错误）；B2 T2/CABI 测试计划未落重叠组合记号与 U+00AD（与 §4.6 覆盖陈述不符）；B3 CR26002 v1.10 修订计划遗漏 §5.6 与 §6.1 T2（旧“完整码点 1 列”与 `"你"`/`"你a"` 旧期望残留）；B4 TextArea 截图未指定等宽字体却声称可见制表位对齐；B5 requirements/history 的“未修改文档”与本次产出设计稿/记录矛盾。已按 v1.1 修订（见 §9 v1.1）；非阻塞建议（行号/章节引用、受影响/措辞修正、`columnAt` 分支覆盖措辞、T2/T4 精确预期、生成器/ODR/BOM 防坑、引擎记录字面 `\t`/转义、多行前导 ASCII 仅识别说明、报告索引与截图旧实现说明）已吸收。待第二轮全新独立只读文档检视确认。
- 第二轮（v1.1，全新独立只读会话）：**不通过（2 项阻塞）**：①T2/CABI/requirements/history 的 `\u` + 5 位十六进制（`16FE4`）转义非法（仅 4 位，实为 U+16FE+`'4'`），重叠组合记号覆盖失效；②§5.2 C ABI 清单缺 `"\u302A"` 与 width=1/16 宽字符用例，与 §7 第 4 项/v1.1 记录声称的覆盖不一致。已按 v1.2 修订（见 §9 v1.2）：改用 UTF-8 `\xF0\x96\xBF\xA4` 并在 T2/CABI/记录统一；CABI 补 `"\u302A"` 与 TextArea/CodeEditor width=1/16 真实按键用例；非阻塞建议（`"你"` 原始字段拆分、头部修订范围、CR26002 章节引用消歧、交付通知设计器/auto=2、§5.6/T2 开头按码点计数措辞、必做文档项、报告索引/截图复验、措辞统一）已全部吸收。待第三轮全新独立只读文档检视确认。
- 第三轮（v1.2，全新独立只读会话）：**通过（无阻塞）**；确认第二轮 2 项阻塞闭合、表统计/页数/体积与生成器断言、源码行号/算术/截图方案、design/requirements/history 状态与镜像一致，且未声称已通过检视/已实施。吸收非阻塞建议：章节引用“§7.4”统一为“§7 第 4 项”；修正 `U+16FE4` 旧写法措辞；CR26002 术语更新范围补充 §3.2.1（`:106/:114`）与 §5 第 3/4 项（`:234-235`）并注明 ASCII/`\t` 旧示例数值不变；C ABI 区分既有 `"\xFF"` tab-width=2 断言与新增 tab-width=4 断言；§6.2 补充既有手册示例保持可运行与截图布局 `--strict` 校验；见 §9 v1.3。待第四轮全新独立只读文档检视确认。
- 第四轮（v1.3，全新独立只读会话）：**通过（无阻塞）**；确认 v1.3 非阻塞澄清准确、未误改无关历史记录、核心设计/Unicode 统计与生成器断言/源码行号/算例/测试与文档计划/三处状态均一致，当前未实施。指出非阻塞文字/格式问题（v1.3 记录 `\t` 反斜杠笔误为 `t`、history v1.2/v1.3 条目间缺空行、CR26002 现行章节尚有 §6.1 T5 `:253` 与 §7 第 4 项 `:274` “逻辑列”应纳入术语统一范围、“§6.2”宜写“§6 第 2 项”），已按 v1.4 修正（通过纯笔误/格式与范围补全处理，不改变技术方案/统计/测试矩阵）。待第五轮全新独立只读文档检视确认。
- 第五轮（v1.4，全新独立只读会话）：**通过（无阻塞）**；确认第四轮非阻塞问题（`\t` 反斜杠笔误、history 条目空行、CR26002 术语范围补全 §6.1 T5 `:253` 与 §7 第 4 项 `:274`、§6 引用核对）均已落实，核心设计/Unicode 统计与生成器断言/源码行号/算例/测试与文档计划/三处状态一致，同意定稿并提交设计器与用户评审。非阻塞文字整理（v1.4 记录嵌套反引号、§6 引用核对措辞）已按 v1.5 微调，不改变技术方案；待第六轮全新独立只读文档检视确认。
- 第六轮（v1.5，全新独立只读会话）：**通过（无阻塞）**；确认 v1.5 仅做记录文字整理（嵌套反引号/§6 引用核对措辞），三处记录一致，核心设计/Unicode 统计与生成器断言/源码行号/算例/测试与文档/性能/发布/交付通知要求均成立，v1.5 可直接定稿提交设计器与用户评审；非阻塞建议（history v1.4 历史措辞对齐、§1.2 Shift+Tab 行号 `:881-895` 微调）已在定稿记录同步修正。

## 11. 实施与验证记录（2026-12-27）

### 11.1 实施内容

- **内部表/算法**：新增 `testing_scripts/gen_unicode_width_table.py`（UTF-8 BOM、Unicode 15.0.0 版本断言、样本/U+00AD/7 个重叠组合记号与统计/105 页自检、确定性输出、`--check` 含 BOM 逐字节比对）并生成 `src/UnicodeWidthTable.h`（C++17 `inline constexpr` 表与 `inline` 函数，105 页，页索引 4,352B + 页数据 26,880B = 31,232B，源码 99,910B，UTF-8 BOM）；`src/TextArea.cpp` 引入内部表，新增 `taDecodeUtf8`，`taColumnAt` 在 `taStrictUtf8SeqLen`（传 `lineEnd`）合法完整码点处按 `unicodeDisplayWidth(cp)` 累加显示列；`applyTabIndent`/`Shift+Tab`/选区映射/Undo/CodeEditor 增量路径其余代码未改。
- **测试**：更新 `test/test_cr_text_tab_indent.cpp`（**304/304**，新增 CJK/全角/假名/谚文/emoji/组合/重叠组合记号 U+3099/U+302A/U+16FE4/U+00AD/width=1/16/非法字节（含 `F5`、过长 `C0 AF`、代理区 `ED A0 80`）/多行/单行选区/CodeEditor 真实路径/span 清空/word-wrap/中文 Tab 独立撤销步/T12b 10k CJK 单行与 20k 行门禁）、`test/test_cr_text_tab_indent_cabi.cpp`（**262/262**，含 TextArea/CodeEditor 真实按键、重叠组合记号与 U+00AD、width=1/16、选区清除/undo/redo 三字段/非法字节/同空格分支）、`test/test_fromsource_cabi.cpp`（CJK 显示列 smoke + undo 三后端）、`test/test_release_binding_probe.cpp`（SDL3 Debug/Release **93/93**，Binding 层 CJK Tab 真实按键）。
- **文档/截图/设计**：`design/CR20261226002_..._Design.md` 升 v1.10（§2.1/§3.2.1/§3.2.2/§3.2.3/§4/§5 第 3/4 项/§5.6/§6.1 T2/T5/§7/§9 同步显示列，新增 §11.4）；更新 `docs/controls/textarea.html`、`code-editor.html`（列宽口径、emoji/VS16 按码点求和、多行 ASCII 前导空白说明、新 figure）、`docs/appendix/properties.html`、`declarative-syntax.html`、`README.md`、`design/API_Mapping_Table.md`（binding probe 93/93）、`design/CR20261224001_CodeEditor_Design.md` 交叉引用、`docs/assets/controls/README.md`；新增 `layouts/{textarea,code-editor}-tab-indent-cjk.json` 与 `textarea-tab-indent-cjk.png`/`code-editor-tab-indent-cjk.png`，现有 `textarea-tab-indent.json/png`、`code-editor-tab-indent.json/png` 显式 MapleMono 等宽字体并刷新；更新 `design/test-reports/CR20261226002_TabIndentPerf.md` §5 及 `design/test-reports/README.md` 索引。
- **发布**：Release 三后端 DLL 与 tools 重建（`make_release` 因参数误传 `-y` 作为目标目录未完成复制，改为按 `make_release.bat` 同一步骤手动同步；误建的 `-y` 目录已删除）；`release/` 与设计器 `subModules/UICornerstone/` 同步（保留 `.git`/`LICENSE`/`README.md`），295 文件逐一比对 0 差异；`check_release_headers.py --submodule-root` PASS（803 常量）；哈希：`UICornerstone.dll 0f696b5b4495d8c06af6593e07851d3e024671028bd0d0f618f823106e87274b`、`UIBackend_sdl3.dll 1a16e5ea63dc5824d56dc7bd483b5901727fa2e6ce0b482b8c63c981ed458204`、`UIBackend_sfml.dll 2d9cc2aebda4e9f47543d30ac83c4c3c897b888b3b488f7df9371a11e62745a6`、`UIBackend_raylib.dll b75a986a63a764557f286b432882dfe75038db3e4e0fa157350846be905a51e1`、`validate_layout.exe 31b89eb685f967c49e4412434bc281c0ec7a1f7cc7a973809ae3bc445b92d6bf`、`PropertyNames.h 90a6a0802314dcdf6530f584bbc9a4ec945c7a40a238e9e5ff84bb530c1af32c`（803）、schema `3ad7f4efcde54e11b8b484e72aa7b2c4e4068bc2a824451c3c52da3f0349b629`。

### 11.2 验证结果

- 生成器：`python -X utf8 testing_scripts/gen_unicode_width_table.py --check` PASS（Unicode 15.0.0，105 页，99,910B）。
- 三后端 Debug/Release 专项：`test_cr_text_tab_indent` **304/304**、`test_cr_text_tab_indent_cabi` **262/262**、`test_fromsource_cabi` 通过（含 CJK Tab + undo），SDL3 `test_release_binding_probe` Debug/Release **93/93**；既有 `test_cr_code_editor` 161/161、`test_cr_contextmenu_first_open` 15/15 单独复跑通过。
- 性能（Release 参考机，空载复测）：20k 行多行 Tab/Shift+Tab/undo SDL3 **64.63/67.55/22.35ms**、SFML **67.58/60.20/36.74ms**、raylib **17.07/17.72/7.47ms**（≤100ms，hunk=20000、layoutRebuild=0/textCopy=0）；10k CJK 单行 SDL3 **12.04ms**、SFML **20.57ms**、raylib **1.08ms**；报告 `design/test-reports/CR20261226002_TabIndentPerf.md` §5。
- 回归/工具：`build/tools` ctest **79/79**；四张 Tab 截图布局剥离元数据后 `validate_layout --strict` **4/4 PASS**；全量 SDL3 Debug 回归 **124 OK / 0 FAILED**（`Temp/cr27001_regression_final.log`，含 `test_cr_code_editor` 161/161、`test_cr_text_tab_indent_cabi` 262/262、`test_release_binding_probe` 93/93 等全部 124 个测试）。
- 发布：`check_release_headers.py --submodule-root` PASS（803 常量）；`release/` 与设计器子模块 295 文件 0 差异；设计器仓库仅 `subModules/UICornerstone` 交付通道写入。

### 11.3 独立代码检视记录（2026-12-27）

- 第 1 轮（全新独立只读代码检视）：**不通过（2 项阻塞）**：B1 `design/guidelines/history.md` 两条无关历史记录（`:2275`/`:2579`）被批量字面 Tab 处理副作用误改，已恢复为 `HEAD` 原字节；B2 `design/API_Mapping_Table.md` 残留旧 binding probe 计数 84/84，已更新为 93/93。非阻塞建议已吸收：生成器补 `U+302B`/`U+302C` 样本断言；fromsource CJK 补 undo 断言；C ABI `runCase` 补选区清除/undo 选区/redo 断言；C++ 补中文 Tab 独立撤销步前后键入/三字段与 `T3` redo/非法 `F5`/过长/代理区字节断言；性能报告 §5 注记 §3 历史 `pass=123` 与当前期望 `pass=304`。待第 2 轮全新独立只读代码检视确认。

- 第 2 轮（全新独立只读代码检视）：**通过（无阻塞）**；确认第 1 轮 2 项阻塞均已闭合（history 无关旧行恢复 HEAD 原字节、API 映射 probe 93/93），生成器/表/解码/`taColumnAt`/测试计数 304/262/93 与文档/截图/报告/release 与设计器子模块 295 文件 0 差异/headers 803 PASS 一致；全量回归 124 OK / 0 FAILED；未发现新问题。非阻塞建议（历史快照旧计数提示、可再收紧部分断言、appendix C ABI/Binding 补充示例、Temp 过期日志清理）记录为后续整理项，不影响通过。两轮代码检视闭环完成，可交付；引擎项 closed，设计器项 open 待联调（设计器侧需同步发布包并补 `auto=2` 中文 Tab 回归）。

### 11.4 设计器侧独立检视与联调闭环记录（2026-12-27）

- 设计器对引擎交付完成只读代码检视：**通过（无阻塞项）**，意见 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261227001_引擎代码检视意见.md`；独立解析 `src/UnicodeWidthTable.h` 对照 Python Unicode 15.0.0 全量 1,114,112 码点 0 差异，复核 105 页/31,232B 数据、`gen_unicode_width_table.py --check` OK（99,910B）、`taDecodeUtf8`/`taColumnAt` 与设计一致、测试 304/262/93、全量回归 124 OK/0 FAILED、release 与子模块 295 文件 0 差异、headers 803 PASS；非阻塞观察（make_release 参数误传历史/过期 Temp 日志/两棵构建树 DLL 路径差异）已记录为后续整理项，不影响交付。
- 设计器侧联调：同步新引擎交付 DLL/后端/tools 至 Debug/Release；`src/CanvasPane.cpp` 新增 3 项 CR20261227001 中文 Tab 显示列回归断言（`"中"`→`"中  "`/光标 5、`"中文"`→`"中文    "`/光标 10、`"中x"` 选区→`"中  "`/光标 5 且清选区）；用户手册 docs/05、docs/12、docs/36、appendix-a/b 同步等宽显示列口径；同步 design/04 v3.26、design/05 v3.199、design/21 v1.21、control-testing、history #709、月度清单与 `Temp/CR20261227001_设计器联调报告.md`。
- 设计器侧验证：Debug/Release/发布包 `auto=2` **1411/0**（1408+3 项回归）、`auto=4` **98/0**、auto=1/3/5/6/7 通过，strict 主布局/发布包 PASS，发布包 229 文件/docs/release docs 86 文件一致/README 一致/51 HTML 链接锚点 0 缺失；发布 exe SHA256 `e53f61dd28e513f29c41c97bb1e5d2603a7e346f4ec8d237f130ac1c66f43c97`；DLL 与引擎交付一致（`UICornerstone.dll 0f696b5b…`、`UIBackend_sdl3.dll 1a16e5ea…`、validator `31b89eb6…`）。
- 设计器侧独立代码检视 **通过（无阻塞项）**、独立文档检视 **通过（无阻塞项）**；双方检视闭环完成。CR 状态：**设计器 closed / 引擎 closed**；引擎仓库未再改动（仅本记录与镜像状态同步），未提交/推送。
