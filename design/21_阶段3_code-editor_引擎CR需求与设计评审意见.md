# 21 阶段 3 `code-editor` 专项引擎 CR 需求与设计评审意见

> 评审对象：`D:/GitSpace/CornerstoneDesigner/Temp/21_阶段3_code-editor_引擎CR需求与设计评审请求.md`（设计器，2026-12-21）
> 关联设计：设计器 `design/21_工程概念与事件回调源码分离及代码编辑器设计.md`（阶段 1/2/3 基线）、引擎 `design/21_工程概念与事件回调源码分离及代码编辑器设计_引擎评审意见.md`
> 评审方：UICornerstone 引擎
> 日期：2026-12-24
> 结论：**通过（无阻塞项）；同意启动阶段 3 `code-editor` 专项 CR 设计。**
> 方向确认：采用**新增专用 `code-editor` 控件类型**（`type:"code-editor"`），不在通用 `TextArea` 公共语义上直接叠加高亮/行号；设计器负责 C/C++ 词法分析与 token 区间计算，引擎提供按字节区间样式、行号 gutter/当前行、文本编辑基础及性能/回归保障。首期建议聚焦核心高亮/行号/当前行/性能/只读修复；撤销重做、Tab 缩进、自动缩进、括号匹配/自动闭合、查找替换建议明确后置或由设计器缓冲层/后续 CR 承担。本评审仅评审请求，未实施源码、未创建 CR 编号；待确认 §5 后引擎按流程产出专项 CR 设计稿并提交设计器/用户评审。

## 1. 总体判断

- 设计器请求中的现状边界与当前引擎源码一致，可直接作为 CR 设计输入：
  - `TextArea::draw()` 按行以单一 `m_textColor` 调用 `TextRenderer::drawText`，无 token/富文本样式，无行号 gutter、当前行高亮（`src/TextArea.cpp:474-654`）；
  - `TextRenderer` 仅提供统一颜色 `drawText`/`measureText`，无内建 rich-text/token 绘制（`include/TextRenderer.h`）；
  - `TextArea::rebuildLines()` 在 `setText`/输入/删除/update 时全量分行并按字符测量宽度（`src/TextArea.cpp:134-235`）；`getCursorLayoutLine()` 线性扫描行起点（`:1262-1289`）；
  - 当前无文本撤销/重做栈；`TextArea` 仅按 `\n` 分行、不剥 BOM/CRLF（由设计器缓冲层规范化/还原）；
  - `EditBox::handleEvent()` 的 Delete(Del) 分支未检查 `m_readOnly`（`src/EditBox.cpp:547` 起），阶段 1/2 由设计器应用层拦截兜底，确为可顺手修复的缺口。
- **架构取舍同意设计器倾向**：新增 `code-editor` 控件，而不是把样式/gutter/无换行/增量缓存全部塞入 `TextArea` 公共行为。
  - `TextArea` 继续承载普通多行文本，保持既有行为/布局/命中/选区/滚动/缩放/IME 回归面不被代码编辑语义牵动；
  - `code-editor` 独立持有代码布局、样式区间索引、行号 gutter/当前行、行数/宽度缓存/性能策略与编辑语义；
  - CR 设计需明确内部复用方式（建议抽取/复用 `TextArea`/`EditBox` 的 UTF-8 选择、剪贴板、IME 提交、滚动条、字体/缩放等内部基础，或受控基类化），避免复制一套容易漂移的输入编辑逻辑；无论实现方式如何，`TextArea` 现有语义/像素/测试必须零回归。
- 同意**引擎不做 C/C++ 词法分析**：设计器完成词法/token 分类与主题配色，引擎只负责按样式区间渲染、光标/选区/滚动/命中与编辑基础。
- **关于“是否继承自 `TextArea`”的澄清（2026-12-24 补充）**：对外是独立控件类型 `code-editor`（独立 `ControlType`/JSON schema/属性语义），**不等于实现上禁止继承 `TextArea`**。实现层优先评估受控继承 `CodeEditor : public TextArea`，复用 `TextArea` 的多行文本输入/选区/剪贴板/IME/滚动条/字体/缩放基础；需要把行缓存、行起点/光标映射、滚动/命中访问改为 `protected` 虚钩子或等价内部接口，并在 `CodeEditor` 覆写无换行布局、行号 gutter/当前行、token 样式绘制、增量/可视区缓存与命中映射；不得把高亮/行号/word-wrap 开关加入 `TextArea` 默认行为，须保证既有 `TextArea` 语义/像素/回归零差异。若实现评估显示内部钩子侵入过大或维护性差，再退为抽取内部 `TextEditBase`/helper 供 `TextArea` 与 `CodeEditor` 平级复用；不推荐复制一套完整事件编辑逻辑。CR 设计定稿需明确最终继承/抽取方案、对外头文件影响及 `TextArea` 回归证据。

## 2. 建议纳入本 CR 的核心范围与后置项

| 能力 | 建议 | 说明 |
|---|---|---|
| 新控件类型 `code-editor` 全链 | **本 CR 核心** | `ControlType`/`PropertyNames`/`LayoutParser`/JSON schema/validator/part-types 决策/`ControlBase` control-type 映射/主题选择器/文档/截图/三后端/发布 |
| 按字节区间 token 样式 API | **本 CR 核心** | 至少前景色；背景色/粗体/斜体是否首批纳入由 CR 设计评估渲染与三后端一致性后定；样式更新不改变文本/选区/光标/滚动/IME/焦点，不触发 `text-changed` |
| 行号 gutter + 当前行高亮 + 固定不换行 | **本 CR 核心** | 逻辑行与 `\n` 一致；固定不换行（不提供实际 word-wrap），gutter 固定在视口左侧不随横向滚动 |
| 只读完整性 | **本 CR 核心（含修补）** | `code-editor` 全部交互编辑入口禁改；顺带补 `EditBox` Del 的 `m_readOnly` 检查及回归；设计器应用层只读保护仍保留 |
| 大文件/可视区增量缓存与性能 | **本 CR 核心** | 行索引/宽度缓存/样式索引/可视区绘制；给出确定性计数与基准验收，不依赖逐帧全量测量 |
| 选区/复制粘贴/滚动/缩放/主题/IME 提交 | **本 CR 核心** | 与现有 `TextArea`/`EditBox` 一致；IME 仅承诺提交文本进入缓冲（候选窗跟随不新增承诺） |
| 撤销/重做 | **建议后置/设计器缓冲层** | 若纳入本 CR 需完整定义编辑栈、合并、只读/程序化 setText/样式/IME/外部重载交互；不建议与首版高亮核心混批，避免扩大风险 |
| Tab/Shift+Tab 插入缩进 | **建议后置或明确 opt-in** | 当前 Tab 属焦点导航；若首批需要，必须定义控件级属性（如 accept-tab/tab-insert）及退出焦点遍历的键位约定，不能改变既有焦点导航默认行为 |
| 自动缩进、括号匹配/自动闭合 | **建议后续 CR/设计器侧** | 可后续基于公开文本/选区 API 演进；首版不强求 |
| 查找/替换 | **建议设计器侧或后续** | 查找算法可在设计器缓冲层完成，命中高亮可复用样式区间；首版不新增专用查找 API |

## 3. CR 设计必须明确的技术要点

### 3.1 样式区间 API 语义

- 区间建议为**文本字节偏移** `[start, end)`（`uint32_t`），允许跨行；必须明确：
  - 越界/`start>=end`/空区间/非法参数的返回值（建议越界裁剪到 `[0, text.size()]`，空/无效忽略，API 整体返回成功/失败清晰）；
  - 落在 UTF-8 多字节码点中间的边界行为（建议按字符边界向外扩展或拒绝该 span，需在 CR 设计与测试中固定）；
  - 重叠区间的规范化策略（推荐引擎按 `(start,end,顺序)` 排序/归一化，明确 last-wins 或禁止重叠并返回失败）；
  - 一次提交整份样式替换、清空样式；可选增量 API 若提供需定义与整份替换的一致性。
- 样式属性至少前景色；是否包含背景色/粗体/斜体需结合 `TextRenderer::setFontStyle` 的字体共享/三后端行为评估，不能以修改共享 `Font` 状态导致其它控件受影响。
- **颜色来源建议**：由设计器按当前主题计算每个 token 的 RGBA 并提交到区间；引擎不维护 C/C++ tokenKind 枚举/主题配色表（样式键只负责控件基础色，如 gutter/当前行/普通文字）。主题切换时设计器重新词法/提交样式，引擎只负责重绘。若设计器希望引擎提供 tokenKind 映射，需另行给出 palette 契约，不建议首版增加。
- 文本变更规则（必须明确并测试）：
  - 推荐**任何文本变更后旧样式区间不自动迁移，由引擎清空/失效或在绘制时按新长度安全裁剪**；设计器在 `text-changed` 后同步重新提交新样式，避免陈旧偏移错色；
  - `setText`（程序化加载/切换）清空样式且不触发 `text-changed`（与 `TextArea` 一致，设计器显式重建样式）；
  - 样式设置/清空只触发重绘，不触发 `text-changed`，不改变 `m_text/m_cursorPosition/m_selectionStart/m_selectionEnd/scroll/focus/IME`；样式 API 在 `text-changed` 回调内调用不得引发重入递归。
- 样式数量/内存上限、查找方式（建议按行/有序区间+可视区裁剪，禁止每帧 O(spans×lines) 全扫）写入 CR 设计与性能测试。

### 3.2 行号 gutter、当前行与无换行语义

- `code-editor` 固定**不换行**（按 `\n` 分逻辑行；`word-wrap` 不提供或固定 false，若 JSON 传入非法/不支持值需按 schema/parser 规则明确拒绝或忽略并诊断）。与 `TextArea` 一致，不剥 BOM/CRLF（由设计器缓冲层规范化/还原）。
- 行号：1-based；`\n` 末尾空行/空文本语义需与 `TextArea` 行计数一致并明确；行号位数/宽度随总行数变化（最小宽度/内边距/边框/背景/前景可配置），垂直与文本行严格对齐；gutter 固定视口左侧，不参与横向滚动；文本 clip、光标/选区/IME x 坐标、鼠标命中与行号列/边距扣除必须一致。
- 当前行高亮：按光标所在逻辑行绘制，明确是否仅在聚焦/可见时显示、是否覆盖整行文本区/是否含 gutter、与选区/样式背景的绘制顺序（建议：背景→当前行→选区→token 文本→光标→gutter 行号），并支持主题色。
- 明确 gutter 区域点击/拖动/滚轮命中行为（建议 gutter 不产生文本选区，滚轮仍滚动；若支持点击选中整行需单独设计验收）。
- 属性/schema 建议：`text`、`read-only`、`font`、`font-size`、`line-height`、`show-line-numbers`（建议默认 `true` 或由设计器确认）、`gutter-background`/`gutter-text-color`/`gutter-border-color`、`current-line-background`、`colors`（text/background/border）；沿用主题 CSS 类别与 `code-editor` 类型选择器（`ControlBase::getStringProperty("control-type")` 必须同步补 `kControlTypeCodeEditor` 映射）。

### 3.3 编辑/只读/IME 与生命周期

- 只读：`code-editor` 在 TextInput/Return/Backspace/Del/剪贴板粘贴剪切/菜单粘贴/IME 提交等全部交互编辑入口拒绝改文本； `setText` 程序化加载/切换保持允许（设计器仍保留应用层只读保护）。同批修复 `EditBox` Del 的 `m_readOnly` 缺口，并补 `TextArea`/`code-editor` 只读 Del/Backspace/粘贴/剪切回归。
- 选区/剪贴板：复制得到纯文本（样式不进入剪贴板/不新增富文本剪贴板格式）；粘贴为纯文本并规范化 `\r\n`/过滤控制字符规则与 `TextArea` 一致或明确差异；选区跨样式区间绘制正确。
- IME：保持现有“提交文本进入缓冲”能力；不新增候选窗跟随/预编辑样式承诺；若未来需要需另立 CR。
- 焦点/键盘：Tab 焦点遍历默认行为不变（若本 CR 不纳入 Tab 缩进则明确不支持；若纳入则必须 opt-in 并定义退出遍历键位）；`text-changed` 事件沿用 `onTextChanged`/`kEventTextChanged` 语义。
- 字体/缩放/主题：逻辑坐标/缩放映射（如 2x 下 gutter 宽/行高/文字/样式色/命中一致）；默认等宽字体与主题类别（复用 `textarea` 或新增主题类别需明确并补默认字体/主题统计）；三后端渲染一致。
- 渲染注意：`TextRenderer` 逐段 `drawText` 无富文本 shaping；token 分段绘制需保证与整行/光标/选区测量一致，明确等宽字体/禁用连字或实际测量对齐策略，并补相邻 token 无缝、选区覆盖 token、横向滚动裁剪的像素测试。

### 3.4 类型、JSON/Schema、C ABI/Binding/release 全链

CR 设计须列出完整清单，至少覆盖：

- `include/ControlBase.h`：`ControlType` 枚举新增成员；`getStringProperty("control-type")` 分支；
- `include/PropertyNames.h`：控件类型常量、属性键、事件（复用 `text-changed`/`onTextChanged` 时注明）；
- `src/LayoutParser.cpp`：`parseCodeEditor`、`parseControl` 类型注册、JSON 字段解析/校验、`part-types` 关联（决定是否作为组件 part 叶目标；`text-area` 当前允许 `child:true`，建议若允许则补 `docs/schema/part-types.json`/`part-types.schema.json` 与 validator 负例，否则明确禁止并测试）；
- `docs/schema/declarative-ui.schema.json`、`tools/LayoutValidator.cpp`/`tools/tests`、`docs/schema/part-types*` 及 schema 自检/负例；
- C ABI（`include/UICornerstoneAPI.h`/`src/UICornerstoneAPI.cpp`）：至少 `CreateCodeEditor`、样式区间批量设置/清除（结构体须为纯 C ABI 固定字段，如 `uint32_t start/end` + RGBA，`UIColor`/颜色字段一致；空指针/0 数量清空/返回值/越界处理明确）、基础属性走通用 setter/getter；旧 DLL 缺符号由 Binding/DynamicApi 安全返回 false/0、不崩溃；
- C++ Binding（`binding/include`、`binding/src`、`DynamicApi`）及 `test_release_binding_probe` 新符号/旧 DLL 降级探针；
- `ControlBase`/主题：`code-editor` CSS 选择器匹配、默认主题颜色/字体、文档属性表/示例/截图；
- `release/` 发布包与 `release/binding/include`、`release/tools/PropertyNames.h`/schema 同步；`check_release_headers.py` 常量数更新；三后端构建；
- `README.md`、`docs/controls/code-editor.html`（或手册约定页）、`docs/appendix/properties.html`/`declarative-syntax.html`/`capi.html`/`binding.html`、`design/API_Mapping_Table.md`、`docs/assets/controls/README.md` + 可复现布局/截图。

### 3.5 性能与验收

- 现状 `TextArea::rebuildLines()` 全量复制/分行/测量、`getCursorLayoutLine()` 线性扫描；`code-editor` 需避免：
  - 每次按键/每帧/滚动全量 `getText()` 复制与逐字符测量；
  - 每帧全量样式遍历或全量行宽测量；
  - 全量重排不可见区行。
- CR 设计需给出数据结构（行起点索引/脏区间/宽度缓存/可视区窗口/样式索引）与性能目标；建议至少以设计器当前文件上限（2MB）及“万行级/数万 token”样本验证打开、滚动、输入、整份样式替换、隐藏/缩放/主题切换；同时提供确定性缓存/重建计数断言（避免测试只依赖易抖动耗时），并在测试说明给出参考机基准日志。
- 超长单行、超大文件、样式数超限的降级行为（如水平滚动仍可用、限制超过阈值时的诊断/不崩溃）写入设计。
- 回归：`TextArea` 既有专项/全量回归、三后端、主题切换、缩放 1.5x/2x、IME 提交、选区/复制粘贴、滚动/命中/裁剪、只读；新增 `code-editor` 专项 + `test_release_binding_probe` + validator ctest + Release strict/交付；设计器阶段 3 集成后按 `design/21_..._阶段2_代码检视意见.md` §4.9 门禁做代码检视。

## 4. 设计器适配与边界确认

- 设计器继续持有：文件缓冲/BOM/CRLF 规范化与还原、多标签/脏状态/保存冲突/外部 watcher、只读应用层拦截、C/C++ 词法分析与 token 区间/主题配色计算、查找替换 UI、撤销来源（若后续实现）、工程/生成胶水/回调索引；
- 引擎负责：`code-editor` 绘制/编辑/选区/滚动/行号/样式/增量缓存/基础 API；引擎不读取 `.csd` 工程模型、不做词法/主题 token 解析；
- 阶段 3 代码在设计器评审通过并接收引擎交付前不启动；设计器现有 `CodeEditor` 显示适配层便于切换后端。

## 5. 需要设计器/用户确认的事项

1. **首批范围**：确认是否按 §2 建议将核心限定为“`code-editor` 类型 + 按字节样式 + 行号/当前行/不换行 + 只读修复 + 性能/全链测试”，将撤销重做、Tab 缩进、自动缩进、括号匹配、查找替换明确后置/设计器侧处理；如需其中某项首批交付，请在 CR 设计前说明。
2. **样式颜色契约**：确认采用“设计器按主题计算 RGBA span 并重新提交”（推荐，引擎不做 C/C++ token 语义/配色表）还是要求引擎维护 tokenKind 主题表；是否首批包含背景色/粗斜体（需评估字体状态与三后端一致性）。
3. **行号/当前行默认值**：确认 `show-line-numbers` 默认值、gutter/当前行默认主题配色以及当前行是否只在聚焦时显示；引擎 CR 设计可先给推荐值。
4. **性能样本/上限**：请确认设计器实际最大文件大小/行数/单行长度与可提供的基准样本（或同意引擎采用 2MB/万行级合成样本 + 缓存计数验收）；撤销/重做是否允许后续 CR 再提供。
5. **Tab 缩进与焦点**：确认首版不支持 Tab 插入（保持焦点遍历默认行为）或要求 opt-in 属性及退出焦点遍历的键位约定。
6. **part-types 叶目标**：`code-editor` 是否允许作为组件 part 叶目标（与 `text-area` 对齐）？建议明确并在 schema/validator/registry 同步。
7. **IME 边界**：确认阶段 3 仍只承诺提交文本，不承诺候选窗跟随；不新增平台输入法接口。

## 6. 结论

- 请求文档背景/范围清晰，与现有引擎实现和阶段 1/2 边界一致；**评审通过（无阻塞项）**，同意“新增专用 `code-editor` 控件”的方向并启动阶段 3 专项 CR 设计。
- 本评审未修改引擎/设计器源码、未实现、未提交/推送；待 §5 确认后，引擎输出 `code-editor` 专项 CR 设计文档（含能力边界、API/ABI/JSON/schema/测试/性能/发布计划），按流程提交设计器与用户评审，再进入实施。
