# CR20261226002 设计：TextArea/CodeEditor Tab/Shift+Tab 空格制表位缩进（tab-indent/tab-width）

> 状态：**设计 v1.11（2026-12-30 镜像同步设计器闭环；保留 2026-12-27 CR20261227001 等宽显示列修订与 v1.9 实施闭环记录；引擎项 closed，设计器项 closed）**
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261226002（设计器 closed（2026-12-27 联调闭环，见设计器清单）/ 引擎 closed（实施/自检/发布同步/独立代码检视第4轮通过））
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261226002（本 CR 引擎分析/设计记录）
> 类型：requirement（TextArea/CodeEditor 可配置空格制表位缩进/反缩进及焦点导航边界）
> 来源：设计器月度清单 CR20261226002（2026-12-26 初次提交；用户确认口径：TextArea 共享实现，CodeEditor 默认开启）
> 关联：`design/CR20261226001_EditBox_Undo_Redo_Design.md`（统一编辑事务/历史；Tab 缩进需作为单个多 hunk 撤销步）、`design/CR20261224001_CodeEditor_Design.md`（v1.12）、`include/TextArea.h`、`src/TextArea.cpp`、`include/CodeEditor.h`、`src/CodeEditor.cpp`、`src/Bench.cpp`、`include/ControlBase.h`、`include/PropertyNames.h`、`docs/schema/declarative-ui.schema.json`、`docs/schema/part-types.json`
> 约束：本 CR 已通过设计器评审（2026-12-26，无阻塞项），与 CR20261226001 同批实施完成（依赖其多 hunk 历史事务接口）；不插入字面 `\t`、不要求现有 `\t` 制表位视觉展开；引擎不修改设计器仓库（设计器仓只读，仅 `release/` → `subModules/UICornerstone/` 交付同步通道）。
> 后续修订：CR20261227001（2026-12-27）将 Tab/Shift+Tab 列宽改为确定性等宽显示列（见 §3.2.1/§5.6/§6.1 T2/§11.4）；本 CR 其余语义、接口与发布状态不变。

## 1. 背景与问题现状

- 设计器提出：`TextArea`/`CodeEditor` 无可配置空格制表位缩进；编辑器按 Tab 只会触发焦点遍历，Shift+Tab 反向遍历；没有 `tab-indent`/`tab-width` 属性。
- 源码核实（2026-12-26 当前源码行号，实施前）：
  - **焦点根拦截**：`Bench::handleEvent`（`src/Bench.cpp:91-113`）在子控件派发前拦截所有 `KeyCode::Tab`：
    - `Ctrl` 按下 → `focusPrevScope()`/`focusNextScope()`（`src/Bench.cpp:98-101`）；
    - 无 `Ctrl` → 取 `GET_FOCUSMANAGER->getCurrentFocused()`，若有 `ControlImpl*` 先调 `commitEditOnTab()`（`include/ControlBase.h:512`，`InlineEditBox` 用于 Tab 提交，`include/InlineEditBox.h:22`），随后 `focusPrev(current)`/`focusNext(current)` 并 `return true`。
    - 因此 `TextArea`/`CodeEditor` 即使想在控件内处理 Tab，也没有收到事件的机会，需要在焦点遍历前提供“可消费控件”的明确入口。
  - **TextArea**：`TextArea::handleEvent`（`src/TextArea.cpp:656` 起）处理 TextInput、Return、方向/Home/End/Page、Ctrl+C/V/X（`:856-879`）；Tab/未处理键落 `EditBox::handleEvent`（`src/EditBox.cpp:429` 起）并返回 false（EditBox 可处理键按既有逻辑处理）；没有 Tab 缩进或制表位计算，没有 `tab-indent`/`tab-width` 成员/属性。
  - **CodeEditor**：`CodeEditor::handleEvent`（`src/CodeEditor.cpp:1825` 起）在 KeyDown 末尾对 Tab/未处理键返回 false（保留焦点遍历）；文本修改走独立增量 `ceApplyTextReplace`（`:450-461`，增量行索引/清 span+后端缓存/更新 gutter）；`setText`（`:483-496`）全量重置；无制表位缩进逻辑。
  - **属性/Schema/布局**：`TextArea` 只有 `word-wrap`/`auto-scroll`/`line-height`/`readonly` 等属性（`include/PropertyNames.h:98-112` 等）；`TextArea` 的 `setBoolProperty/setIntProperty/get*`（`src/TextArea.cpp:1494-1523`）不含 tab 键；`code-editor`/`text-area` schema（`docs/schema/declarative-ui.schema.json:418,2731`）与 part-types（`docs/schema/part-types.json:624,683`）无 tab 字段；`LayoutParser::parseTextArea`/`parseCodeEditor`（`src/LayoutParser.cpp:2351,2431`）不解析；`CodeEditor` 继承 `TextArea`，当前没有默认开启的缩进行为。
  - **现有 `\t` 渲染**：`TextArea`/`CodeEditor` 绘制时按文本绘制，不把 `\t` 展开成多列（本轮明确不要求视觉展开）；但已有文档可能含 `\t`，缩进/反缩进与制表位列计算需给出确定语义。
- 设计器后续将新增 `codeEditor.tabWidth`（默认 4）与“编辑→选项…”配置并应用到 CodeEditor 属性；`TextArea` 默认保持 `tab-indent=false` 避免破坏表单 Tab 焦点流转；`CodeEditor` 默认 `tab-indent=true`。

## 2. 目标与非目标

### 2.1 目标

1. **TextArea 共享实现**：新增 `tab-indent`（bool）与 `tab-width`（int，默认 4，合法范围 1..16）属性/读写/默认值/Setter/Getter；`TextArea` 默认 `tab-indent=false`，`CodeEditor` 默认 `tab-indent=true`；两者共用制表位/缩进/反缩进算法；`CodeEditor` 通过覆写/复用增量文本应用路径（`ceApplyTextReplace`）保持行索引/span/滚动一致。
2. **Tab 正向缩进**（可编辑、聚焦、`tab-indent=true`、非 Ctrl）：
   - 按当前行光标前等宽显示列（UTF-8 安全：进入计算前对光标/选区三字段按 §3.2.1 做合法码点边界规范化；已有 `\t` 按制表位推进）补空格到下一个 `tab-width` 整数倍；已在制表位则补一个 `tab-width`；**只补 ASCII 空格，不插入 `\t`**；
   - 无选区：光标处插入空格并前移光标；替换/选区语义：
     - 单行选区（选区在同行内）：按普通插入语义用对齐空格替换选区，清选区、光标落在插入空格后；
     - 多行选区：对选区覆盖到的每一逻辑行按相同制表位规则，在该行前导 ASCII 空白游程末尾 `wsEnd` 补空格到下一制表位（无前导空白/空行 `wsEnd==行首`/行尾；保留已有前导 `\t`/空格原字节位置，不是固定行首插入/固定 `tab-width`）；`selectionStart/selectionEnd/cursor` 三字段按 §3.2.3 统一映射，选区方向/光标偏移正确；
   - 一次 Tab 操作作为统一 undo/redo 的**单个历史步**且只触发一次 `text-changed`（与 CR20261226001 事务接口对接；无实际变化按 §3.2.3 无变化规则：不入历史/不回调，Shift+Tab 无 hunk 不改选区，单行相同空格串替换仅更新选区/光标并断开合并组）。
3. **Shift+Tab 反向缩进**（可编辑、聚焦、`tab-indent=true`）：
   - 无选区：当前行退一级；有选区：选区覆盖到的每一逻辑行整体退一级；
   - 每行去掉行首最多 `tab-width` 个 ASCII 空格；若行首第一个字符为 `\t`，去掉该 1 个前导 `\t`（等价缩进；不额外处理混合缩进中的空格）；无前导空白则不改动该行；
   - 同步映射选区/光标/滚动，**一次 undo 步**、只触发一次 `text-changed`（无行发生变化时无操作、不回调/不入历史，但控件消费该键）。
4. **焦点导航边界**：
   - 仅 `Ctrl+Tab`/`Ctrl+Shift+Tab` 保留跨焦点作用域导航（`Bench::handleEvent` 现有分支不变）；
   - `Tab`/`Shift+Tab` 在可编辑且 `tab-indent=true` 的 `TextArea`/`CodeEditor` 聚焦时由控件消费（不再触发表单焦点遍历/`commitEditOnTab`）；只读控件或 `tab-indent=false` 的 `TextArea` 保持原 Tab 焦点行为；
   - 普通 `EditBox`/`ComboBox`/`NumericUpDown` 与 `InlineEditBox` 的既有 Tab=提交/焦点切换语义不变；
   - `Bench::handleEvent` 在根 Tab 拦截前增加明确可消费入口（`ControlImpl::handleTabKey(bool shift)` 默认 false，`TextArea` 覆写），不破坏既有 Tab 提交/回退测试。
5. **范围与交付**：属性键 `tab-indent`/`tab-width` 进入 `PropertyNames`/schema/validator/LayoutParser/C ABI 通用属性/Binding/发布头；不新增专用 C ABI 函数（通用 `SetBool/GetBool/SetInt/GetInt`）；不新增 `\t` 渲染展开、不实现 Enter 自动续进/括号匹配/多光标；三后端 Debug/Release 专项、validator 正负例、binding probe、全量回归、文档/截图/release 同步、独立检视。

### 2.2 非目标

- 不把文本中已有 `\t` 视觉展开成制表位宽度（渲染保持现状；`\t` 仅在缩进列计算/Shift+Tab 判定中按设计规则参与）。
- 不插入字面 `\t`；不改变 `tab-width` 对已有文本的排布/滚动宽度（只有后续 Tab/Shift+Tab 使用当前 `tab-width`）。
- 不实现 Enter 自动续进、括号自动闭合、多光标/列选择、自动格式化、全文件缩进；不新增专用 C ABI/Binding 函数；不改变 `TextArea` 默认焦点行为（默认 false）；不改设计器代码。
- 不修改 `Bench::handleEvent` 的 Ctrl+Tab 跨作用域逻辑、`commitEditOnTab` 对 `InlineEditBox` 的语义。

## 3. 方案设计

### 3.0 架构选择

| 决策点 | 采用方案 | 备选/排除理由 |
|---|---|---|
| Tab 事件入口 | `ControlImpl::handleTabKey(bool shift)` 默认 false；`Bench::handleEvent` 在根 Tab 拦截的无 Ctrl 分支、`commitEditOnTab` 前调用；`TextArea` 覆写并在自身/CodeEditor `handleEvent` 直接路径复用 | 备选：仅在 `TextArea/CodeEditor::handleEvent` 处理（会被 Bench 根部 Tab 拦截，收不到事件）；备选：在 `FocusManager` 硬编码 Tab 控件特例（职责耦合）；均不采用 |
| 缩进实现归属 | `TextArea` 共享属性/列计算/hunk 生成/选区映射；`CodeEditor` 继承复用并通过虚 `applyTextHunksToModel` 走 `ceApplyTextReplace` 增量 | 备选：CodeEditor 独立实现（重复算法/行为分叉，TextArea 无法配置）；不采用 |
| 多行 Tab 插入点 | 每个覆盖行插在该行前导空白游程末尾 `wsEnd`（无前导空白/空行 `wsEnd==lineStart`/行尾），保留已有 `\t`/空格原字节位置 | 备选：固定行首 `lineStart` 插入（会改变已有 `\t` 起点/推进量，无法保证达到下一制表位）；不采用 |
| 属性存放/分发 | `TextArea` 持有 `m_tabIndent`/`m_tabWidth` 与 setter/getter；`CodeEditor` 构造默认 true；因 `CodeEditor` 自身属性覆写回退 `EditBox::`，必须在这四个覆写中显式转发 `kTabIndent/kTabWidth` 到 `TextArea` 逻辑 | 备选：只加在 TextArea 依赖继承（CodeEditor 属性断链）；不采用；备选：全局切到 TextArea 回退（会意外暴露 `word-wrap/auto-scroll` 等）；不采用 |
| 无实际变化行为 | 无 hunk 的 Shift+Tab 不编辑/不回调/不入历史但仍消费键；单行选区替换成完全相同的空格串时清选区/移光标但不入历史不回调 | 备选：把选区/光标变化也记作 undo 步（与“文本 Undo/Redo”职责混淆）；不采用 |

### 3.1 属性模型与默认值

- 常量（`include/PropertyNames.h` 新增，供 `TextArea`/schema/文档共用）：
  - `kTabIndent = "tab-indent"`（bool）
  - `kTabWidth = "tab-width"`（int）
- `TextArea`（`include/TextArea.h`）：
  ```cpp
  static constexpr int kDefaultTabWidth = 4;
  static constexpr int kMinTabWidth = 1;
  static constexpr int kMaxTabWidth = 16;
  protected:
      bool m_tabIndent = false;   // TextArea 默认关闭；CodeEditor 构造设 true
      int  m_tabWidth = kDefaultTabWidth;
  public:
      void setTabIndent(bool enable);
      bool isTabIndent() const;
      bool setTabWidth(int width);   // 1..16 → true；非法返回 false 且保持旧值
      int  getTabWidth() const;
  ```
  - `CodeEditor` 构造函数（`src/CodeEditor.cpp` 构造体）显式设 `m_tabIndent = true`（在基类默认 false 之后、布局属性应用之前）；`tab-width` 默认 4 继承。
  - 属性分发：`TextArea::setBoolProperty/getBoolProperty` 增 `kTabIndent`，`setIntProperty/getIntProperty` 增 `kTabWidth`（`setIntProperty("tab-width", v)` 仅当 `1<=v<=16` 时设置并返回 1，非法返回 0 且保持原值；`getIntProperty` 返回当前值；`setBoolProperty("tab-indent")` 返回 1）。**`CodeEditor` 已覆写 `setBoolProperty/getBoolProperty/setIntProperty/getIntProperty`，现有实现全部回退 `EditBox::`（不经过 `TextArea::`；`src/CodeEditor.cpp:2168-2230`）**：因此 `CodeEditor` 的四个属性覆写必须显式处理 `kTabIndent`/`kTabWidth`（或仅对这两个键转发 `TextArea::` 对应函数，其余键保持既有 `EditBox::` 回退；不得整体改为 `TextArea::` 回退以免把 `word-wrap/auto-scroll` 等 TextArea 键意外暴露给 CodeEditor）。setter 不修改文本/历史/滚动/选区，不触发 `text-changed`；切换 `tab-indent` 只改变后续 Tab 行为，不追溯重排文本。
  - C ABI/Binding：**不新增专用函数**；使用既有通用属性通道：
    - C ABI `UICornerstone_SetBool(inst, ctl, "tab-indent", 0/1)` / `UICornerstone_GetBool(...)`；`UICornerstone_SetInt(inst, ctl, "tab-width", v)` / `UICornerstone_GetInt(...)`；对 `TextArea`/`CodeEditor` 有效；非法 `tab-width` Set 返回 0 且值不变。
    - Binding `Control::SetBool/GetBool`、`Control::SetInt/GetInt`（PropertyNames 常量 `kTabIndent`/`kTabWidth`），不增方法；`DynamicApi` 无需新增符号；`release/binding/include/PropertyNames.h`、`release/tools/PropertyNames.h`、`release/include/PropertyNames.h` 及设计器子模块 `include/PropertyNames.h` 必须随核心常量同步（现有 `check_release_headers.py` 已检查 `release/binding`、`release/tools`，提供 `--submodule-root` 时检查 `submodule/binding`、`submodule/tools`，并在构建后检查可选 `build/tools/generated`；缺口为 `release/include/PropertyNames.h` 与子模块 `include/PropertyNames.h`，实施时扩展这两处与核心 `include/PropertyNames.h` 比对；核心常量计数预计 801→803，以脚本结果为准）。
- Schema（`docs/schema/declarative-ui.schema.json`）：
  - `text-area` 定义（`:2731` 起）增：
    - `"tab-indent": { "type": "boolean", "x-default": "false", "description": "可编辑聚焦时 Tab/Shift+Tab 空格制表位缩进；默认 false 保留表单焦点遍历" }`
    - `"tab-width": { "type": "integer", "minimum": 1, "maximum": 16, "x-default": "4", "description": "空格制表位宽度（1..16）" }`
  - `code-editor` 定义（`:418` 起）增同名属性，但 `tab-indent.x-default = "true"`（CodeEditor 默认开启）；`tab-width` 同默认 4/范围 1..16。
  - 两者保持 `additionalProperties:false`；`part-types.json` 的 `text-area`（`:624`）与 `code-editor`（`:683`）字段表增加 `tab-indent`（boolean）与 `tab-width`（integer），保持 schema 字段一致（均可声明；CodeEditor 声明默认 true 由运行时/文档语义定义，JSON schema x-default 表示默认）。
  - `LayoutParser::parseTextArea`/`parseCodeEditor`：若 JSON 存在 `tab-indent` 且为 boolean → 调 `setTabIndent`；若存在 `tab-width` 且为 integer 1..16 → 调 `setTabWidth`；类型不匹配/超出范围：解析器保持默认/当前值（跳过该字段，不崩溃）；但 `--strict` validator 会针对类型/min/max 报错（`tools/LayoutValidator.cpp` 已支持 minimum/maximum，`:452-463,997-1008`）。
  - 默认/解析顺序注意：`parseCodeEditor` 在构造后（默认 `tab-indent=true`）解析字段；若 layout 指定 `"tab-indent": false` 覆盖为 false；`parseTextArea` 默认 false，若指定 true 则开启。`tab-width` 默认 4；`CodeEditor` 构造默认 true 不依赖 JSON。
  - 旧布局无这两个键：`TextArea` 保持既有焦点流转行为不变；`CodeEditor` 默认 `tab-indent=true`，可编辑聚焦时 Tab/Shift+Tab 由焦点遍历变为缩进，这是本 CR 对 CodeEditor 的显式行为变更（需设计器与用户确认），可用显式 `"tab-indent": false` 恢复旧焦点行为。
  - **主题集成（`src/ThemeStyle.cpp`）**：`isKnownBoolThemeKey` 增加 `PropertyNames::kTabIndent`（`isExplicitBoolCaptureKey` 随之涵盖；`captureExplicitFromJson` 捕获布局 JSON 的显式 boolean；`applyValue` 对规则值 `"0"/"1"` 按布尔消歧；主题规则 `tab-indent` 支持 JSON 布尔 `true/false`、字符串 `"true"/"false"`（`ThemeStyle.cpp:680-682` 布尔分支）及字符串 `"0"/"1"`；裸数字 `0/1` 会被 ThemeStyle 序列化为 `"0.000000"/"1.000000"` 而不识别为布尔，不在支持范围，`docs/theme.html` 明确说明）；`captureExplicitFromJson` 的 `numericKeys` 增加 `PropertyNames::kTabWidth`，且仅当显式值为 1..16 整数时记录（非法布局显式值不占位，避免解析器跳过非法值后仍作为显式覆盖）；`UICornerstone_SetBool` 对 `kTabIndent` 设置成功时调用 `recordExplicitBool`，`UICornerstone_SetInt` 的显式记录条件扩展为 `kFontSize || kTabWidth` 调用 `recordExplicitNumber`；`replayExplicit` 数值分支先 `setFloatProperty` 失败后回退 `setIntProperty`（TextArea/CodeEditor 无 float 版 `tab-width`，最终走 1..16 校验）；`applyValue` 与 `replayExplicit` 对 `kTabWidth` 在调用 setter 前基于原始数值做整数校验（`strtod`/数值须有限、`d == floor(d)` 且 1..16，否则不调用 setter 保持原值；须在回退 `(int)` 转换前判定，不把 `2.5` 截断为 2）；`explicitValueMatches` 增加 `kTabWidth` 数值比较（仅接受 1..16 整数，以 `getIntProperty` 等值比较；主题未声明 `tab-width` 规则或主题规则值与显式值相同时，`replayExplicit` 跳过显式 setter）；主题规则值与显式值不同时，仍按既有执行顺序每次主题应用先 `applyValue` 写入主题值、再 `replayExplicit` 写入显式值（单个 `applyOne` 内允许主题 set + 显式 replay set 两次 setter；`applyOne` 由 base 与 variant 各调用一次，media/container 规则在同一 `applyOne` 内合并；`applyControl` 末尾另有一次 `replayExplicit`，匹配时跳过；base+variant 时总 setter 次数可多于两次；测试只断言最终显式值，不宣称跳过或精确计数）。主题优先级遵循既有契约（`docs/theme.html:58,91,181`）：布局 JSON 显式值及 C ABI/Binding `SetBool/SetInt` 最高，`ApplyTheme`/`RefreshResponsiveTheme`/`SetThemeVariant` 后经显式回放保持；无显式值时主题规则生效（`tab-width` 越界/非整数如 0/17/2.5/"abc" 被拒绝保持原值）；`docs/theme.html` 在其“声明属性逐个说明”中新增 `tab-indent`/`tab-width` 小节（默认值、布尔/字符串写法、整数值范围、显式优先）。

### 3.2 制表位列与缩进算法

#### 3.2.1 等宽显示列定义（UTF-8 安全）

- 所有缩进都在原始 UTF-8 字节文本上计算，不拆分多字节码点；`m_text` 是字节串。
- **严格 UTF-8 序列长度** `utf8SeqLenStrict(text, pos, lineEnd)`（与 `CodeEditor::ceUtf8SeqLen` 语义一致的共享纯函数，`src/CodeEditor.cpp:581-605`）：ASCII 返回 1；2 字节 lead `C2..DF` 且有 1 个合法续字节（`0x80..0xBF`）返回 2；3 字节 lead `E0..EF` 且有 2 个合法续字节、`E0` 次字节 `>=0xA0`、`ED` 次字节 `<0xA0` 返回 3；4 字节 lead `F0..F4` 且有 3 个合法续字节、`F0` 次字节 `>=0x90`、`F4` 次字节 `<0x90` 返回 4；续字节越过 `lineEnd`/缺失、码点被 `lineEnd` 截断、非法 lead/续字节、过长编码、代理区、超出 `U+10FFFF` 一律返回 1（按 1 字节推进）。**注意**：`EditBox::getUtf8CharLength`（`src/EditBox.cpp:163-169`）仅按首字节掩码返回 1/2/3/4，不校验续字节/范围（如末尾孤立 `0xE4` 仍返回 3），与本规则不一致；本设计不采用该旧函数计算显示列。
- `columnAt(text, lineStart, offset, tabWidth)` 确定性定义（`lineStart`/`offset` 为字节偏移，负值按 0；不越出当前行）：
  1. 计算 `lineEnd`：从 `lineStart` 起至下一个 `'\n'` 或 `text.size()`（不含 `'\n'`）；若 `lineStart > text.size()` 则 `lineStart = lineEnd = text.size()`。
  2. 将 `offset` clamp 到 `[lineStart, lineEnd]`（`offset > lineEnd` 截到 `lineEnd`；`offset <= lineStart` 返回列 0）。
  3. `pos = lineStart`，`col = 0`；当 `pos < offset`：
     - `text[pos] == '\t'`：`col += tabWidth - (col % tabWidth)`，`pos += 1`；
     - `(unsigned char)text[pos] < 0x80`：`col += 1`，`pos += 1`（含 `'\r'` 等所有非 Tab 单字节 ASCII）；
     - 否则 `len = utf8SeqLenStrict(text, pos, lineEnd)`：
       - `len == 1`：非法/不完整字节按 1 字节、1 显示列处理（`col += 1`，`pos += 1`）；
       - `len > 1` 且 `pos + len > offset`：`offset` 落在该合法多字节码点内部，该未完整包含的码点**不计列**，`break` 返回此前完整码点的 `col`；
       - `len > 1` 且 `pos + len <= offset`：按 Unicode 15.0.0 静态显示宽度表查码点列宽（`src/UnicodeWidthTable.h`，O(1) 两级分页表；由 `testing_scripts/gen_unicode_width_table.py` 生成/校验）：General_Category `Mn/Me/Cf` → 0 列（优先，含与 EAW W/F 重叠的 7 个组合记号及 `U+00AD`）；East_Asian_Width `W/F` → 2 列；其余合法码点（含 `A/H/Na/N`，歧义固定 1）→ 1 列；ASCII 除 `\t` 与非法/不完整字节各按 1 列；不按像素/字体度量/locale，多码点 emoji/VS16 按码点求和、不做字形簇合并；`col += unicodeDisplayWidth(cp)`，`pos += len`。
  4. 返回 `col`。
- `columnAt` 对任意字节偏移（含位于合法多字节码点内部、行尾残缺序列、恰在行尾/文末）均有确定列值；`wsEnd` 只跨越 ASCII `' '`/`'\t'`，恒为合法码点边界。
- **Tab/Shift+Tab 工作值 UTF-8 边界规范化（避免拆分合法码点）**：
  - 定义 `snapUtf8BoundaryForward(text, offset)`：先将 `offset` clamp 到 `[0, text.size()]`；若 `offset` 严格位于某个合法多字节 UTF-8 码点内部（存在 `seqStart` 使 `len = utf8SeqLenStrict(text, seqStart, lineEndOfSeq) ∈ {2,3,4}` 且 `seqStart < offset < seqStart + len`；其中 `lineEndOfSeq` 为 `seqStart` 所在逻辑行行尾——下一个 `'\n'` 或 `text.size()`；合法 UTF-8 续字节不含 `'\n'`，用所在行行尾或全局 `text.size()` 等价），返回 `seqStart + len`（向后对齐到该码点结束边界）；否则原样返回（已是码点边界/ASCII/落在非法或不完整字节序列中的偏移不变；非法/不完整字节按单字节单元处理，不视为可拆分合法码点）。映射单调不减。实现建议将严格 UTF-8 序列长度/边界规范化抽为内部共享纯函数供 `TextArea`/`CodeEditor` 复用（避免与 `CodeEditor::ceUtf8SeqLen` 双实现分叉；保留该函数或转调共享实现均可，语义必须一致）。
  - `applyTabIndent(shift)` 在分支判定/`columnAt`/选区覆盖/hunk 生成/三字段映射之前，对工作值 `cursor = snap(m_cursorPosition)`、`s = snap(m_selectionStart)`、`e = snap(m_selectionEnd)` 分别用同一 `snapUtf8BoundaryForward` 规范化；后续所有计算使用规范化后的工作值（`low=min(s,e)`、`high=max(s,e)` 等）；三字段独立同规则映射，保持大小关系、键盘反向 `selectionStart>selectionEnd` 与鼠标反向拖动 `cursor==selectionStart`。
  - 示例（`tab-width=4`）：`"你"`（字节 `E4 BD A0`）光标 offset=1 或 2（合法码点内部）→ 规范化为 3（显示列 2）→ Tab 在 3 插入 2 空格得 `"你  "`、`selectionStart=selectionEnd=cursor=5`（不拆分 `"你"`；undo 还原原始三字段 1,1,1 或 2,2,2）；以 `setSelection(1,2)` 设置选区 `[1,2)`（`cursor=selectionEnd=2`，同一码点内部）两端均规范化为 3 → 工作值等价空选区在 3 → Tab 同上得 `"你  "`、三字段=5（undo 还原原始 1,2,2），不删除半个码点；`"你a"`（`"你"` 字节 0..2、`'a'` 字节 3）选区 `[1,4)`：start 1→3、end 4→4 → 等价选区 `[3,4)` 仅 `"a"`，Tab（low=3 显示列 2）补 2 空格替换得 `"你  "`、cursor=5（undo 还原 `[1,4)` 与 cursor=4）。Shift+Tab 同样在规范化工作值上计算行覆盖/删除；若全无 hunk 不写回原字段。
- 结果 `col` 为 0-based 等宽显示列。单行 Tab 插入空格数：`count = tabWidth - (col % tabWidth)`（结果 1..tabWidth；`col % tabWidth == 0` 时 `count = tabWidth`）。
- **多行 Tab 的行首缩进插入点**：每行取行首连续 ASCII 空白游程（仅 `' '` 与 `'\t'`）的结束偏移 `wsEnd`（无前导空白时 `wsEnd == lineStart`；空行/纯空白行 `wsEnd == lineEnd`，即行尾、不含 `'\n'`）。计算 `leadCol = columnAt(text, lineStart, wsEnd, tabWidth)`，`k = tabWidth - (leadCol % tabWidth)`（1..tabWidth），在该行 `wsEnd` 处插入 `k` 个空格；已有前导空格/`\t` 原字节位置不变，插入后新前导列 `leadCol + k` 恰为下一制表位（不因插入点移动而改变已有 `\t` 的推进量）。示例（`tabWidth=4`）：
  - `"\t   code"`：`wsEnd=4`（`\t`+3 空格），`leadCol=7`，`k=1` → `"\t    code"`（新前导列 8）；
  - `" \t x"`：`wsEnd=3`（space+`\t`+space），`leadCol=5`，`k=3` → `" \t    x"`（新前导列 8）；
  - `""`（空行）/ `"   "`：`wsEnd` 为行尾，空行 `k=4` → `"    "`；`"   "` `leadCol=3,k=1` → `"    "`。
- **不插入 `'\t'`**；`setText`、样式/主题、字体、`tab-width` 改变都不改已有文本的 `\t` 或重排其视觉。

#### 3.2.2 逻辑行与选区覆盖行

- 进入选区覆盖/多行判定前，`m_selectionStart`/`m_selectionEnd`/`m_cursorPosition` 先按 §3.2.1 规范化为本次操作的工作值（仅计算用；Shift+Tab 无 hunk 分支不写回）；以下 `low`/`high`/`m_cursorPosition` 均指规范化工作值。
- 逻辑行以 `'\n'` 分隔（`TextArea` 开启 word-wrap 时仍按逻辑 `'\n'` 行缩进，不按视觉折行）；`lineOf(offset)` 定义：`offset` 位于 `[行首, 行尾含换行)`；偏移恰为某行行首时归该新行；`offset == m_text.size()` 归最后一行（文本以 `'\n'` 结尾时为末尾空行）。
- 选区（以 §3.2.1 规范化工作值 `s`/`e` 判定：`s != e` 表示有选区、`s == e` 表示无选区；写回前不改成员 `m_selectionStart/m_selectionEnd`，不直接用原始 `hasSelection()`/`m_selectionStart != m_selectionEnd` 判定本流程）：正规化 `low=min(s,e)`、`high=max(s,e)`，非空半开字节区间 `[low, high)`（`low < high`）。
  - **多行判定**：选区字节区间包含至少一个 `'\n'`（即 `m_text.find('\n', low) < high`；等价 `lineOf(low) != lineOf(high)`，因 `high` 在换行后行首时归新行）。**包含换行的一律走多行缩进，绝不走“替换选区”，不删除/替换换行**；例如 `"ab\ncd"` 的 `[0,3)`（选中 `"ab\n"`）为多行，覆盖行仅为 line 0；`[0,2)`（`"ab"`）为单行替换。
  - 覆盖行：`lineOf(low)` 到 `lineOf(high - 1)`（闭区间）。若 `high` 位于某行行首（前一字节为 `'\n'`），`high-1` 是该换行字节，属于前一行，故不覆盖新行。**末尾空行确定结论**：以 `'\n'` 结尾的文本，末尾空行行首为 `m_text.size()`，最后一个 `'\n'` 属于前一行；非空选区 `high <= m_text.size()`，故 `high-1` 指向最后字节（含最后 `'\n'` 时属于前一行），**非空选区不可能覆盖末尾空行**。例：`"ab\n"` 的 `[0,3)` 覆盖行仅为 line 0，末尾空行不缩进；`[1,3)` 同理仅 line 0。无选区且 `cursor == m_text.size()` 时按无选区规则在末尾空行光标处插入（`lineStart=lineEnd=wsEnd=size`，`leadCol=0`，`k=tabWidth`），如 `"ab\n"` 光标 3 按 Tab 得 `"ab\n    "`、光标 7。
- 无选区：覆盖行 = `lineOf(m_cursorPosition)`（光标在文末归最后一行/末尾空行）。
- `Tab` 分支：`s == e`（无选区工作值）→ `cursor` 处插入；`s != e` 且选区不含 `'\n'` → 单行替换；`s != e` 且选区含 `'\n'` → 多行逐行缩进。
- `Shift+Tab`：`s == e`（无选区工作值）用 `cursor` 所在行；`s != e`（有选区工作值）无论是否含换行（含单行选区）均对覆盖行 `lineOf(low)..lineOf(high-1)` 退一级（不删除选区内容）。

#### 3.2.3 Tab 编辑结果与选区映射

- 本节所有分支在规范化工作值（§3.2.1）上计算；除 Shift+Tab 无 hunk 分支不写回外，实际编辑/选区收敛结果写回基于工作值计算的三字段。**下列映射公式中的 `m_selectionStart`/`m_selectionEnd`/`m_cursorPosition` 均指已规范化的工作值 `s`/`e`/`cursor`（写回前不改成员）**。
- **单行/无选区**：
  - 无选区：在 `cursor` 处插入 `count` 个空格；`selectionStart = selectionEnd = cursor = cursor + count`。
  - 单行选区（区间不含 `'\n'`）：在 `low` 处删除 `[low, high)`，插入 `count` 个空格（`col = columnAt(text, lineOf(low)行首, low, tabWidth)`，`count = tabWidth - (col % tabWidth)`）；清空选区，`selectionStart = selectionEnd = cursor = low + count`。若原选区文本恰等于将要插入的 `count` 个空格，则**文本字节不变**：不调用 `commitTextEdit`（避免净零事务，契约见 CR26001 §4.2.2），改调 CR26001 `commitSelectionOnly(after={cursor=low+count, selectionStart=low+count, selectionEnd=low+count})`（写三字段+`ensureSelectionVisible()`+`breakUndoMergeGroup()`，无历史/无回调/不动栈），不创建历史条目、不触发 `text-changed`；否则一次 `commitTextEdit` 事务入历史并触发一次 `text-changed`。
- **多行选区缩进**：
  - 覆盖行 `L` 各自按 §3.2.1 计算 `wsEnd_L`、`k_L`（包括空行/纯空白行补到下一制表位），生成升序 hunk `{startBefore=wsEnd_L, removed="", inserted=k_L 个空格}`；一次 `commitTextEdit` 事务。
  - **三个位置字段统一映射**：引擎实际可能 `m_cursorPosition != m_selectionEnd`；键盘反向选区可能保留 `m_selectionStart > m_selectionEnd`（`src/TextArea.cpp:948-950,1036-1038,1070-1072`、`src/CodeEditor.cpp:1890-1894`、`src/EditBox.cpp:576,599` 等），鼠标反向拖动则 `m_selectionStart < m_selectionEnd` 且 `cursor == m_selectionStart`（`src/TextArea.cpp:835-841`、`src/CodeEditor.cpp:1923-1926`、`src/EditBox.cpp:465-469`）。本设计不假设三者相等、不改写选区方向；令 `selectionLow = min(m_selectionStart, m_selectionEnd)`、`selectionHigh = max(...)`，但映射对 `P = {m_selectionStart, m_selectionEnd, m_cursorPosition}` 中每个数值独立应用同一公式：
    `newP = p + Σ_{i: wsEnd_i <= p} k_i`（所有 hunk 中插入点 `wsEnd_i <= p` 的插入长度和；等价插入点之前的锚点不动、位于插入点及其后的标记移到新增空格之后）。
    - 端点与插入点关系（以公式为唯一准绳）：插入点严格位于 `selectionLow` 与 `selectionHigh` 之间 → 新增空格纳入选区；`selectionLow == wsEnd_i` → 较小端点映射到 `wsEnd_i + k_i`，新增空格位于新选区之外（不纳入）；`selectionHigh == wsEnd_i` → 较大端点同样映射到 `wsEnd_i + k_i`，新增空格位于新选区 `[selectionLow, selectionHigh + k_i)` 之内（**纳入选区**）；端点位于插入点之前不变、之后平移；`m_cursorPosition` 独立映射，不强制等于任一端点。该公式对正向/反向键盘选区（含 `selectionStart > selectionEnd`）和鼠标反向拖动（升序端点 + `cursor == selectionStart`）均保持单调与原有大小关系，不额外做 `cursor == selectionEnd` 修正。
    - 单行分支不使用该多行映射（按上文显式设置 `selectionStart/selectionEnd/cursor`）。
- **Shift+Tab 退一级**：
  - 对每个覆盖行 `L` 计算 `removeLen_L`：
    - 行首第一个字节为 `'\t'` → `removeLen=1`（删除该 1 个 `\t`）；
    - 否则统计行首连续 ASCII `' '` 数量 `s`，`removeLen=min(s, tabWidth)`；遇到首个非 `' '`（含 `'\t'`、非空白、行尾）停止；
    - `removeLen==0` 该行不产生 hunk。
  - 所有非零 hunk `{startBefore=lineStart_L, removed=prefix_L, inserted=""}`，升序一次事务；若全为空 → 不调用 `commitTextEdit`、不编辑/不回调/不入历史、不改选区/光标、**不写回规范化工作值**，仍调用 `breakUndoMergeGroup()`（非编辑按键边界），键仍消费返回 true。
  - **三个位置字段统一映射**：对 `m_selectionStart`/`m_selectionEnd`/`m_cursorPosition` 各自应用同一删除映射：按 hunk 升序累计 `prevRemoved`，对首个命中前两类的 hunk 即确定结果：
    - `p < startBefore_i` → 该位置在 hunk 前，`newP = p - prevRemoved`；
    - `startBefore_i <= p < startBefore_i + removeLen_i` → 落入被删缩进内，`newP = startBefore_i - prevRemoved`（收缩到该行新行首）；
    - `p >= startBefore_i + removeLen_i` → `prevRemoved += removeLen_i` 继续后续 hunk，最终 `newP = p - 总移除量`。
    映射单调，保持反向选区/鼠标反向拖动关系；若多个端点收缩到同一行首而相等，则选区自然清空（`hasSelection()` 以 start!=end 判定），`m_cursorPosition` 仍按独立映射值保留。
- **滚动/可见性**：通过 CR26001 `commitTextEdit` 的 `ensureSelectionVisible` 保证 `m_cursorPosition` 可见（不再假设活动端==cursor；TextArea/CodeEditor 既有 ensure 语义）；不额外保存/恢复滚动；`CodeEditor` 文本绘制/宽度缓存按行增量/可见行懒测量更新（不整篇预测量）。
- **无变化判定**：有效 hunk 为空（Shift+Tab 无可删前导空白）→ 不调用 `commitTextEdit`、不触发 `text-changed`、不新建历史、不改文本/选区/光标，仍调用 `breakUndoMergeGroup()`（确保无变化按键后继续键入不与按键前键入合并），消费返回 true；单行选区替换成相同空格串 → 不调用 `commitTextEdit`（净零事务契约见 CR26001 §4.2.2），调 `commitSelectionOnly(after={cursor=low+count, selectionStart=selectionEnd=low+count})`（写三字段+ensure+breakUndoMergeGroup），不新建历史/不回调，消费返回 true；其余可编辑 Tab/Shift+Tab 消费返回 true。

#### 3.2.4 与 undo/redo 的协作（依赖 CR20261226001）

- Tab/Shift+Tab 的多 hunk 编辑调用 CR20261226001 的受保护事务入口 `commitTextEdit(hunks, afterSelection, TextEditMergeKind::None, false)`；多 hunk 进入一个 `TextEditEntry`，一次 undo/redo 恢复/重放整个缩进变更与三选区/光标字段，且仅触发一次 `text-changed`。
- **多 hunk 应用顺序（与 CR20261226001 统一）**：hunk 按 `startBefore` 升序保存，每项含 `startBefore`/`startAfter`（`startAfter_i = startBefore_i + Σ_{j<i}(inserted_j.size - removed_j.size)`，不含当前 hunk 自身 delta）；**正向/重做一律按 `startBefore` 降序应用**（先改后面的偏移，前面偏移才不失效），**撤销一律按 `startAfter` 降序应用逆变换**（删除 inserted、插回 removed）；禁止按升序原地应用原始 `startBefore`。`CodeEditor::applyTextHunksToModel` 按上述顺序对每个非空 hunk 调 `ceApplyTextReplace`（增量行索引/清 span+后端缓存/更新 gutter；不调用 `setText`），`TextArea` 多 hunk 结果等价于按降序应用，但实现采用单趟构建新字符串：正向/重做按 `startBefore` 升序游走当前文本，复制保留片段并写入各 hunk 的 `inserted`、跳过 `removed`；撤销按当前文本中的 `startAfter` 升序游走（等价于 `startAfter` 降序逆应用），复制保留片段并写入 `removed`、跳过 `inserted`；同一偏移 hunk 保持向量中稳定顺序（本设计 hunk 不重叠）。`reserve(newSize)` 后单次构建复杂度 O(原文本长度 + hunk 数)，避免逐 hunk `m_text.replace` 二次搬移；替换 `m_text` 后先 `loadFontInternal()`（保留 raylib CJK 等字体预加载），再仅一次 `rebuildLines()`、`m_lastTextForRebuild = m_text` 与滚动条更新（与 CR26001 §4.2.2 对齐）；`EditBox` 基类单向/多 hunk 同序修改后 `loadFontInternal()/updateTextOffset()`。
- 大批量缩进（20k 行）：`TextArea` 单趟构建；`CodeEditor` 默认逐 hunk `ceApplyTextReplace` 增量（保持行索引契约），但 20k 行多 hunk 最坏为 O(N×文本长度) 字符串搬移。**性能条件决策**：T12 在 Release SDL3 参考机实测 20k 行多行 Tab/Shift+Tab 单次耗时；目标 ≤100ms（交互可接受）；若实测 >100ms，实施阶段必须改为批处理应用（先按受影响行收集/合并替换、再一次性更新行索引/后端口文本缓存，或经验证的等价批量方案）后才可交付，并在交付报告记录改前/改后耗时、hunk 数、`layoutRebuildCount`/`textCopyCount`；Debug 仅功能/计数；该条件作为实施验收检查而非 CI 硬门禁（若评审另定阈值从其评审）。
- 选做/边界：若 CR20261226001 尚未实现，不能单独交付 CR20261226002 的完整验收（Tab 必须可撤销）；实施顺序为先/同批完成 CR20261226001 历史事务接口；本设计不重复定义历史存储。
- `setText` 仍按 CR26001 清空历史；Tab 缩进后 `setReadOnly(true)` 禁止编辑/Tab 缩进（按焦点行为退回焦点遍历）。
- 因 Tab 插入空格会触发普通文本变化：`CodeEditor` span 按既有契约清空，`text-changed` 触发一次（`ceNotifyTextChanged` 计数 +1，由 CR26001 虚通知 hook 保留）；设计器在回调中重算高亮；`TextArea` 是否 `word-wrap` 不影响逻辑行缩进（重建行后按原 word-wrap 显示）。

### 3.3 焦点导航接入

- `include/ControlBase.h` 的 `ControlImpl` 增加明确入口（默认不消费）：
  ```cpp
  virtual bool handleTabKey(bool shiftPressed) { return false; }
  ```
  （与现有 `virtual bool commitEditOnTab()` 同区，`include/ControlBase.h:512` 附近；仅内部核心头，不影响 release C ABI）。
- `TextArea` 覆写：
  ```cpp
  bool TextArea::handleTabKey(bool shiftPressed) {
      if (!m_focused || !m_enable || !m_visible || !m_tabIndent || isReadOnly()) return false;
      return applyTabIndent(shiftPressed);        // 计算 hunk → CR26001 commitTextEdit；返回 true（含无变化 no-op）
  }
  ```
  - `TextArea` 的 `m_tabIndent` 默认 false；`CodeEditor` 构造默认 true；`isReadOnly()` 继承 `EditBox` 的 `m_readOnly`（TextArea/CodeEditor 不使用 NUD 的隐藏字段）。
  - `TextArea::handleEvent` 的 KeyDown 入口：在焦点检查后，若 `key.keycode == KeyCode::Tab && !Ctrl` → 调用 `handleTabKey(shiftPressed)`；返回 true 则消费并 return true，否则继续既有逻辑/返回 false（供直接事件注入测试与无 Bench 场景一致，不双重缩进：Bench 在根拦截已消费时不会派发到控件）。
  - `CodeEditor::handleEvent` KeyDown 的 Tab 路径：既有末尾返回 false；改为在 Ctrl 分支后检查 `Tab`（无 Ctrl）调用 `handleTabKey(shiftPressed)`，true 则 return true，false 走既有未处理返回 false。
- `Bench::handleEvent`（`src/Bench.cpp:91-113`）：
  ```cpp
  if (noCtrl) {
      Control* current = GET_FOCUSMANAGER->getCurrentFocused();
      if (auto* impl = dynamic_cast<ControlImpl*>(current)) {
          if (impl->handleTabKey(shift)) return true;   // 新增：可消费控件先处理 Tab/Shift+Tab
          impl->commitEditOnTab();                      // 既有 InlineEditBox 等逻辑保留
      }
      if (shift) GET_FOCUSMANAGER->focusPrev(current); else GET_FOCUSMANAGER->focusNext(current);
      return true;
  }
  ```
  - Ctrl+Tab/Ctrl+Shift+Tab 分支保持在最前、行为不变（跨焦点作用域）；不被 tab-indent 拦截。
  - 只读/`tab-indent=false` TextArea 或 `tab-indent=true` 但只读：`handleTabKey` 返回 false → 执行既有 `commitEditOnTab()` + focusNext/Prev 并返回 true（焦点流转不变，`commitEditOnTab` 默认 false）。
  - 普通 `EditBox`/`ComboBox`/`NumericUpDown`/`InlineEditBox`：未覆写 `handleTabKey`（false），完整保持原 Tab 行为；`InlineEditBox` 的 `commitEditOnTab`（`include/InlineEditBox.h:22`）仍执行提交再遍历。
- 快捷键返回语义：可编辑、聚焦、`tab-indent=true` 的 TextArea/CodeEditor 无论 Tab 是否产生实际变化（如 Shift+Tab 无前导空白）都消费并返回 true（不切换焦点、不触发回调）；只读/`tab-indent=false` 返回 false → 焦点遍历。`Ctrl+Tab/Ctrl+Shift+Tab` 始终交给作用域切换，不缩进。

### 3.4 行为矩阵（Tab 缩进）

| 控件/状态 | Tab（无 Ctrl） | Shift+Tab（无 Ctrl） | Ctrl+Tab / Ctrl+Shift+Tab |
|---|---|---|---|
| `TextArea` `tab-indent=false`（默认） | 不消费，焦点前进（既有） | 不消费，焦点后退（既有） | 作用域切换（既有） |
| `TextArea` `tab-indent=true` 可编辑+聚焦 | 插入空格到下一制表位/替换单行选区/多行逐行缩进；消费并返回 true；1 undo 步/1 text-changed | 当前/覆盖行退一级；消费 true；有变化 1 undo 步/1 text-changed，无变化无回调 | 作用域切换，不缩进 |
| `CodeEditor`（默认 `tab-indent=true`）可编辑+聚焦 | 同上，经 `ceApplyTextReplace` 增量路径，清 span + 1 text-changed；1 undo 步 | 同上 | 作用域切换 |
| `TextArea`/`CodeEditor` 只读、禁用或隐藏 | 不消费，焦点前进（只读不编辑） | 不消费，焦点后退 | 作用域切换 |
| `CodeEditor` 显式 `tab-indent=false` | 保持旧行为焦点前进 | 焦点后退 | 作用域切换 |
| `EditBox`/`ComboBox`/`NumericUpDown` | 原行为（焦点切换/`commitEditOnTab`） | 原行为反向焦点 | 作用域切换 |
| `InlineEditBox` | 原行为：`commitEditOnTab` 提交 + 焦点前进 | 反向焦点（原行为） | 作用域切换 |

## 4. 属性、Schema、C ABI/Binding 与文档

- `PropertyNames.h` 新增 `kTabIndent`/`kTabWidth`；`TextArea`/`CodeEditor` 通用属性分发；`UICornerstone_SetBool/GetBool/SetInt/GetInt` 与 `Control::SetBool/GetBool/SetInt/GetInt` 直接支持；`src/ThemeStyle.cpp` 接入（`isKnownBoolThemeKey` 增 `kTabIndent`、`captureExplicitFromJson` 数值列表增 `kTabWidth`、`UICornerstone_SetBool/SetInt` 对这两个键记录显式值，主题规则可写两键且显式值优先，见 §3.1）；`release/binding/include/PropertyNames.h`、`release/tools/PropertyNames.h`、`release/include/PropertyNames.h` 及设计器子模块 `include/PropertyNames.h` 随 release 同步；扩展 `testing_scripts/check_release_headers.py` 检查范围：除既有 `release/binding`、`release/tools`、`--submodule-root` 的 `submodule/binding`、`submodule/tools` 及可选 `build/tools/generated` 外，`release/include/PropertyNames.h` 与 `--submodule-root` 的 `include/PropertyNames.h` 均沿用 `compare(label, base, path)` 与核心 `include/PropertyNames.h` 比对；`--fix` 现状只写 `release/binding/include` 与 `release/tools`，扩展后增加 `release/include`（不写子模块，子模块由 release 同步后比较）；扩展后常量计数以实际为准（当前 801 → 预计 803，三处 release + 子模块零差异）。
- Schema/part-types/parser/validator 如上；新增正例（TextArea/CodeEditor 声明 tab-indent/tab-width）与负例（`tab-width:0`、`tab-width:17`、非整数、非 bool 等）测试夹具纳入 `tools/tests`/`ctest`；`LayoutParser` 解析默认/覆盖/非法跳过；`validate_layout --strict` 正/负例验证。
- 文档/截图（实施后）：`docs/controls/textarea.html`、`docs/controls/code-editor.html` 属性表增加 `tab-indent`/`tab-width`（TextArea 默认 false / CodeEditor 默认 true；范围 1..16）、按键行为、示例 JSON/C++/C ABI，方法表增补 `setTabIndent/isTabIndent/setTabWidth/getTabWidth` 继承说明；同步移除 `docs/controls/code-editor.html:20` 已过时“首批范围不含……Tab/Shift+Tab 插入缩进（保持焦点遍历）”并更新 `:236-244` 方法说明（区分仅运行时继承入口与 Tab 属性声明式/主题通道）；`docs/appendix/properties.html`、`declarative-syntax.html`、`capi.html`、`binding.html` 补充通用属性键用法；`docs/theme.html` 在“声明属性逐个说明”新增 `tab-indent`/`tab-width` 小节（`tab-indent` 支持 JSON 布尔 `true/false`、字符串 `"true"/"false"` 与字符串 `"0"/"1"`，不支持裸数字 0/1；`tab-width` 1..16 整数，显式优先/默认值）；根 `README.md`、`design/API_Mapping_Table.md`、`design/CR20261224001_CodeEditor_Design.md`（实施后）同步；**截图要求（必做）**：新增可复现截图 `docs/assets/controls/code-editor-tab-indent.png` 与 `docs/assets/controls/textarea-tab-indent.png`（`tab-width=2/4` 或缩进前后对比，真实引擎渲染），扩展 `testing_scripts/manual_shots.cpp` 支持 `_keys` 元数据：`_keys` 必须与现有 `_states/_clicks/...` 一样在 `LoadLayout` 前从 JSON 剥除，并登记到 `docs/assets/controls/README.md` 元数据列表；默认在 `_clicks`（聚焦）之后注入（若需 `_codeEditorSelect` 选区之后注入，`_keys` 项支持显式顺序/`after` 配置或由专用探针保证先后）；通过 `UI_EVENT_KEY_DOWN` + `UICornerstone_PushUIEvent` 注入 `KeyCode::Tab`/`Shift+Tab`（写 `UI_EVENT_KEY_CODE`/`UI_EVENT_KEY_MOD`，包含 `EventTypes.h`/`UIEvent` 键码修饰定义），每次 Push 后调用 `UICornerstone_ProcessEvents(g)` 走真实事件路径；若现有顺序无法满足多行选区，按本设计允许增加独立专用探针；布局/主题/生成说明保存到 `docs/assets/controls/layouts/` 与 `docs/assets/controls/README.md`；对比图统一窗口尺寸/背景/字体/缩放，展示缩进前后或 `tab-width=2/4` 效果；手册同时写明“属性本身无初始视觉差异、已有 `\t` 不展开渲染”；无新页面/导航；**CR20261227001 后续修订**：docs 列宽口径改为等宽显示列（W/F=2、组合/零宽=0 优先、ASCII/其余=1、非法字节=1；emoji/VS16 按码点求和、非字形簇），新增 `textarea-tab-indent-cjk.png`/`code-editor-tab-indent-cjk.png` 并刷新现有 TextArea/CodeEditor Tab 截图（显式 MapleMono 等宽字体）。
- 无新专用 C ABI/Binding/DynamicApi 函数；无新事件；`PropertyNames` 2 个键为声明式属性键（C ABI/Binding/发布头导出）。无 schema 之外新字段。

## 5. 兼容、风险与限制

1. **默认行为变化**：`CodeEditor` 默认 `tab-indent=true` 后，可编辑聚焦的 CodeEditor 中 Tab/Shift+Tab 不再切焦点而缩进（这是本 CR 的明确需求）；只读 CodeEditor 仍保持焦点遍历；依赖旧 CodeEditor Tab 切焦点的宿主可显式设 `tab-indent=false`；`TextArea` 默认 false 完全保持表单行为；普通 `EditBox`/`ComboBox`/`NumericUpDown` 零变化（回归测试锁定）。
2. **核心 vtable 变化**：`ControlImpl` 新增 `virtual bool handleTabKey(bool)`；核心库与核心 C++ 宿主同批重编译（内部头，不改 release C ABI）；`Bench` 根拦截仅在 `commitEditOnTab` 前多一次虚调用。
3. **多行选区语义选择**：多行 Tab 每行按该行前导空白游程末尾 `wsEnd` 插入空格到下一制表位（保留已有前导 `\t`/空格原字节位置，而非固定行首插入/固定补 `tabWidth`），空行/纯空白行也按覆盖行补；Shift+Tab 行首为 `\t` 删除 1 个 `\t`，首字符为空格时只删除连续 ASCII 空格（最多 `tabWidth` 个，遇 `\t`/非空白停止）；单行选区 Tab 替换选区（相同空格串则清选区但不入历史），Shift+Tab 单行选区仍退前导缩进。**混合缩进示例（`tabWidth=4`）**：`"  \t"`（2空格+tab，列=4）Shift+Tab 首字符为空格，删 2 空格 → `"\t"`，字节级删除后显示列仍为 4（不减少视觉列）；`"\t   "`（tab+3空格）→ 首字符 tab，删 1 个 tab → `"   "`（显示列从 7 变 3）；`"\t   code"` Tab 在 `wsEnd=4` 插 1 空格 → `"\t    code"`。字节级删除后“不减少视觉列”表述应理解为不减少显示列/制表位列（`\t` 不展开渲染）。此为确定性字节级语义，列入 §7 待确认；若设计器期望不同需调整。
4. **现有 `\t` 不展开**：本 CR 不改渲染；等宽显示列计算把已有 `\t` 按制表位推进；视觉上主行可能有 `\t` 显示差异（与现状一致）；`tab-width` 改变不重排已有文本/不触发重绘重算文本宽度（若未来 CR 支持 `\t` 展开另立）。混合缩进（如空格+Tab）Shift+Tab 只按首字符规则删（首个是空格只删空格，首个是 Tab 删 Tab），不递归删除混合前导；测试覆盖。
5. **TextArea word-wrap**：缩进按逻辑 `\n` 行，不按折行；`rebuildLines` 一次重建；选择/光标映射按原始字节偏移（重建行后 `m_lines`/行起索引内部重算）；不会修改视觉折行规则。
6. **UTF-8 安全与任意字节偏移（规范化）**：Tab/Shift+Tab 在编辑前对 `cursor/selectionStart/selectionEnd` 工作值统一用单调 `snapUtf8BoundaryForward` 规范化：落在合法多字节 UTF-8 码点内部的偏移向后对齐到该码点结束边界；已是边界、ASCII 或落在非法/不完整字节序列中的偏移不变（非法字节按单字节单元）。因此**编辑写入/删除永不落在合法多字节码点内部，不会拆分合法字符**；产生实际编辑时写回基于工作值的新三字段，Shift+Tab 无 hunk 分支不写回。`tabWidth` 按 §3.2.1 等宽显示列规则计列（Mn/Me/Cf=0 优先、EAW W/F=2、ASCII 除 `\t` 与其余=1、非法/不完整字节按 1 字节 1 列；`columnAt` 按 §3.2.1 clamp/内部偏移不计列；`wsEnd` 恒在 ASCII 边界）；既有 `setSelection`/EditBox 选区仍允许任意字节偏移不改语义；若设计器要求其它 API 也码点对齐需另立约束。
7. **与 undo/redo 耦合**：依赖 CR20261226001 的多 hunk `commitTextEdit` 接口；若 26001 评审修改数据模型/API，本 CR 同步调整；`text-changed` 每 Tab/Shift+Tab 操作一次（无实际变化 0 次）；CodeEditor span 清空+回调重算；Tab 操作不进 `layoutRebuildCount`（单行 `ceApplyTextReplace` 增量；多行多 hunk 仍不触发全量重建）。
8. **性能**：Tab 单行仅插入 ≤16 空格 + 增量/重建行（TextArea）；多行选择覆盖 N 行产生 N 个 hunk，`CodeEditor` 增量行索引逐 hunk 更新、`TextArea` 单趟构建一次新字符串（1 次有界副本，非 N 次搬移）后一次 `rebuildLines`；均不调用 `setText` 全量文本路径；T12 实测 20k 行多行 Tab/Shift+Tab 耗时与计数，Release SDL3 参考机目标 ≤100ms，超限则实施阶段按 §3.2.4 改为批处理应用后再交付（条件验收，不设 CI 硬门禁）。文本含大量 `\t` 的列计算 O(前缀长度) 仅编辑时发生，非绘制热路径。

## 6. 自动化测试与验收计划

### 6.1 新增专项测试 `test/test_cr_text_tab_indent.cpp`

注册 `test/CMakeLists.txt`，三后端 Debug/Release（`auto=5`，窗口测试 `timeout`），测试使用真实 `TextArea`/`CodeEditor` + `Bench::handleEvent` 根路径与直接 `handleEvent` 两路；通过测试子类（`TestableTextArea`/`TestableCodeEditor`，继承真实控件）或 CR26001 `friend struct EditBoxTestAccess` 读取/断言 protected `m_selectionStart/m_selectionEnd/m_cursorPosition`、`m_lastTextForRebuild`、事务 hunk 数与偏移，使用 CR26001 测试钩子 `getUndoDepthForTest()/getUndoHistoryBytesForTest()`；不新增生产公开 API。按 `design/guidelines/testing.md` 三层次：本文件为标准 C++ 专项，另扩 `test/test_fromsource_cabi.cpp` 集成并新增独立 `test/test_cr_text_tab_indent_cabi.cpp`（见 T13）：

| 编号 | 场景 | 关键断言 |
|---|---|---|
| T1 | 属性默认/读写（含 CodeEditor 覆写链） | `TextArea` 默认 `tab-indent=false`/`tab-width=4`；`CodeEditor` 默认 `tab-indent=true`/`tab-width=4`；`TextArea` 与 `CodeEditor` 的 C++/C ABI `SetBool/GetBool("tab-indent")`、`SetInt/GetInt("tab-width")`（含 CodeEditor 自身属性覆写路径，不得回退 `EditBox` 返回 0）；合法 `1..16`（含边界 1/16）生效；0/17/-1/超大非法 `SetInt` 返回 0 且保持旧值；`setTabWidth` 返回 false 不变；属性修改不改文本/选区/历史/滚动，不触发 `text-changed` |
| T2 | Tab 基础制表位（TextArea 开 tab-indent / CodeEditor 默认） | 行首空行 Tab → `tab-width` 空格；光标在列 0/1/3/4/7（width=4/8/2）补到下一倍数；已在制表位再补一个 width；无 `\t` 插入；光标前移/选区清空；每操作一次 `text-changed`；`text` 中 UTF-8 中文/emoji 前光标列按等宽显示列计数（EAW W/F=2、组合/零宽=0、其余=1）且不拆多字节；已有 `\t` 前光标按制表位推进（含 `"\t  x"` 等前缀）；撤销一步恢复/重做一步重放；`tab-width=1` 与 `16` 边界；严格 UTF-8 步进用例：非法/不完整字节（孤立 `0x80`、末尾截断 `0xE4`、非法 `0xF5`）按 1 字节 1 列、合法 4 字节 emoji 按显示列 2 列、光标/选区位于多字节码点内部时 `columnAt` 只计其前完整码点且 clamp 不越界；**实际 Tab 规范化断言**：`"你"`（`E4 BD A0`）光标 offset=1/2 → 规范化 3、显示列 2、Tab 得 `"你  "`、三字段=5；**该 Tab 后 undo 恢复操作前原始三字段**（如 cursor 原始 offset=1/2 原样恢复，文本 `"你"`）；选区 `[1,2)`（setSelection(1,2) 后 cursor=2）位于码点内 → 两端规范化 3、Tab 得 `"你  "`、三字段=5 且不删除半个码点（原字节序列完整保留）；`"你a"` 选区 `[1,4)` → 等价选区 `[3,4)`，Tab 得 `"你  "`、cursor=5；非法/不完整字节（孤立 `0x80`/末尾截断 `0xE4`）偏移保持并按 1 字节单元插入空格；**Shift+Tab 无 hunk 不写回**：`"你"` `setSelection(1,2)` → Shift+Tab 无前导空白，不编辑/不回调/不入历史，原三字段保持（selectionStart=1,selectionEnd=2,cursor=2），消费 true 并断合并组 | CR20261227001 增补：重叠组合记号 U+3099/U+302A/U+16FE4、U+00AD、宽字符 width=1/16 等显示列用例见该 CR 设计。
| T3 | 单行选区/含换行边界 Tab/Shift+Tab | 正向/反向选区 Tab：从选区左端列计算空格并替换选区，清选区、光标=左端+空格数；选区文本恰等于插入空格串时文本不变、不调用 `commitTextEdit`、调 CR26001 `commitSelectionOnly` 清选区/三字段=low+count、光标可见、断开合并组、无历史/无回调；`"ab\ncd"` 选区 `[0,3)`（含换行）走多行缩进仅缩 line0（wsEnd=0,k=4 → `"    ab\ncd"`）、不替换/不删换行；`[0,2)` 单行替换；`"ab\n"` 选区 `[0,3)` 仅覆盖 line0 → `"    ab\n"`，末尾空行不变；`[1,3)` 同理仅 line0；`"a\nb"` 仅选 `\n` `[1,2)`（含换行多行路径）仅覆盖 line0，wsEnd=0 插 4 空格 → `"    a\nb"`，选区映射 `[5,6)`；无选区光标在末尾空行（`"ab\n"` cursor=3）Tab → `"ab\n    "` cursor=7；Shift+Tab 选中单行时只退行首缩进（不删除选中非空白内容）；不同列/含 `\t` 行首/无缩进行；一次 undo 步 |
| T4 | 多行选区 Tab（含混合前导/三位置映射/端点边界） | 覆盖 3+ 行（`0`、`空格2`、`空格4`、`\t`、`\t   `、` \t `、`  \t`、空行、选区结束在行首边界）：每行在 `wsEnd` 插到下一制表位（`"\t   code"`→`"\t    code"`、`" \t x"`→`" \t    x"`、空行补 `tabWidth`）；3 行不同 `k_L` 时多 hunk 正向/撤销/重做按 §3.2.4 顺序文本完全正确；正向键盘、反向键盘（`selectionStart > selectionEnd` 形态）、鼠标反向拖动（`selectionStart/End` 升序而 `cursor==selectionStart`）下三字段独立按 §3.2.3 公式映射；明确断言 `selectionLow == wsEnd` 时新增空格不纳入选区、`selectionHigh == wsEnd` 时新增空格纳入选区；`"ab\n"` `[0,3)` 仅覆盖 line0 末尾空行不变；一次 `text-changed`、一次 undo/redo 精确恢复文本与三位置；无字面 `\t` 插入 |
| T5 | 多行 Shift+Tab（混合空白/三位置映射） | 每行前导 `\t` 删 1 个；前导空格 1/2/3/4/5 个按 `min(s,width)` 删除；`"  \t"`→`"\t"`（首字符空格只删2空格，显示列不变）、`"\t   "`→`"   "`、`" \t code"` 只删1空格后遇 `\t` 停止；混合/无缩进行跳过；全无变化时不编辑/不回调/不入历史但消费；选区三字段独立映射（含落在被删缩进内收缩到行首、键盘反向/鼠标反向拖动）；一次 undo 步/一次回调/精确恢复；全无 hunk 时调用 `breakUndoMergeGroup()`、不写回规范化工作值、原选区/光标保持（含 `"你"` 码点内 `setSelection(1,2)` 无前导空白用例）但消费 true；带缩行且原偏移在码点内：`"    你"` `setSelection(5,6)`（你 bytes 4..6，5/6 内部）Shift+Tab → `"你"`、三字段=3（基于规范化工作值写回） |
| T6 | 焦点与导航 | `Bench::handleEvent` Tab：TextArea tab-indent=false 焦点前进；true 可编辑消费不切焦点；只读/隐藏/禁用不消费焦点照旧；Shift+Tab 同理；CodeEditor 默认 true 消费、显式 false 焦点后退；`Ctrl+Tab`/`Ctrl+Shift+Tab` 在所有状态下仍作用域切换/不缩进；普通 EditBox/ComboBox/NumericUpDown Tab 提交/焦点与 InlineEditBox 提交不变；直接控件 `handleEvent` Tab 与 Bench 行为一致且无双处理（直接控件 `handleEvent` 非消费时返回 false；Bench 根路径在子控件派发前拦截 Tab，仍执行焦点遍历并返回 true，不读取控件 handleEvent 返回值；测试断言焦点/缩进结果一致，不比较二者原始返回值相等） |
| T7 | 布局/Schema/Validator/C ABI/Binding | JSON 解析 TextArea `tab-indent:true/tab-width:2`、CodeEditor `tab-indent:false/tab-width:8`；缺省默认；非法类型/越界解析跳过且 strict validator FAIL；正例 fixture `validate_layout --strict` PASS；part-types 字段声明；`UICornerstone_SetBool/GetBool/SetInt/GetInt` 与 Binding `Control::SetBool/GetBool/SetInt/GetInt` 在 **TextArea 与 CodeEditor 上均**正常；part 属性应用路径对 CodeEditor 生效；release headers 常量同步检查（扩展脚本含 `release/include/PropertyNames.h`、子模块 `include/PropertyNames.h`）；三层次测试（标准/集成/C ABI，见 T13）正例布局 `validate_layout --strict` PASS；主题显式优先级见 T14 |
| T8 | CodeEditor 增量/像素/滚动 | CodeEditor Tab/Shift+Tab（单行/多行）走 `ceApplyTextReplace`：`layoutRebuildCount==0`、`textCopyCount==0`；行索引/行数/gutter 宽度/当前行高亮更新正确；undo/redo 同样增量；span 清空+回调一次重新提交后渲染像素正确；光标/选区在滚动视口外时 `ensureCursorVisible/Horizontal` 可见；样式/主题/缩放回归；三后端一致（ComboBox 等派生回归由 CR20261226001 T8 覆盖） |
| T9 | TextArea 滚动/行缓存 | TextArea 单行/多行 Tab/Shift+Tab 后 `rebuildLines` 行数、`m_lastTextForRebuild`（经测试子类读取）、V/H 滚动条范围/光标可见正确；word-wrap=true 仍按逻辑行缩进；undo/redo 后同样正确；回调一次 |
| T10 | 依赖 undo/redo | 单个 Tab/多行 Tab/Shift+Tab 后 undo 一次完整恢复（文本/选区/光标/滚动可见），redo 完整重放（3+ 行不同 `k_L` 精确文本/三位置）；与 CR26001 合并规则不冲突（Tab 为独立步，不与前后键入合并）；键入后 Shift+Tab 无 hunk 或单行相同空格串替换（无文本变化）再继续键入，不与前次键入合并（合并组已断）；Tab 后 Ctrl+Z 快捷键消费并按 CR26001 更新 |
| T11 | 回归 | `test_cr_code_editor`（161/161）、`test_cr_code_editor_large_selection`（74/74）、`test_cr_theme_explicit_text`（107/107）、`test_cr_focus_ring_source`、`test_cr_tab_trailing`、`test_editbox`、`test_editbox_offset`、`test_gaps_cabi`、`test_combobox`、`test_numericupdown`、`test_release_binding_probe`、全量 SDL3 Debug 回归 0 FAILED；tools ctest（含新正负例全通过）；三后端 Debug/Release 专项 |
| T12 | 性能/计数（记录） | 单行 Tab/Shift+Tab CodeEditor 2MB/20k 样本增量（无 layoutRebuild/textCopy）；多行缩进 N 行 hunk 数正确（测试子类/CR26001 测试钩子读取）、无 setText；TextArea 多 hunk 单趟构建一次副本；实测 20k 行多行 Tab/Shift+Tab 耗时/计数并记录到 stdout 与 `Temp/` 日志（正式报告如需归档按 `design/test-reports/`），Release SDL3 参考机 20k 行多行 Tab/Shift+Tab 目标 ≤100ms（条件验收，超限则实施批处理优化后交付；不设 CI 硬门禁），交付报告记录耗时/hunk 数/改前改后数据 |
| T13 | 三层次测试（testing.md） | 集成：`test/test_fromsource_cabi.cpp` 当前已加载通用 Set/Get 属性导出（`:161-198`：SetColor/SetBool/SetInt/GetBool/GetString 等）与工厂 `createAllControls`（`:213` 起），需追加解析 `UICornerstone_LoadLayout`/`FindControl`/`GetInt`（及 CR26001 EditBox 新符号如本用例需要）并新增 JSON 布局用例加载 TextArea/CodeEditor（含 tab-indent/tab-width）验证存在/聚焦+Tab 基础行为（不删改既有通用导出用法）；独立 C ABI：新增 `test/test_cr_text_tab_indent_cabi.cpp`，JSON 布局构建 TextArea/CodeEditor，覆盖 C ABI `SetBool/GetBool/SetInt/GetInt`、非法值返回、通过 `UI_EVENT_KEY_DOWN` 注入 Tab/Shift+Tab（先聚焦）后的文本/选区/undo 行为、`auto=5` 且支持任意参数顺序；文件注册到 `test/CMakeLists.txt`，均三后端 Debug/Release |
| T14 | 主题显式优先级（ThemeStyle） | 加载布局 JSON（TextArea/CodeEditor 带显式 `tab-indent`/`tab-width`）并应用含不同 `tab-indent`/`tab-width` 规则的主题（含变体与响应式）：`ApplyTheme`/`RefreshResponsiveTheme`/`SetThemeVariant` 后显式 JSON 值保持；无显式值的控件接受主题值（主题 `tab-indent` 用 JSON 布尔 `true/false`、字符串 `"true"/"false"` 及 `"0"/"1"` 均正确识别；裸数字 0/1 不作布尔识别且不改变 tab-indent（负例并断言初始状态：TextArea 默认 false 写裸 1 后仍 false，CodeEditor 默认 true 写裸 0 后仍 true）；`tab-width` 2/8 整数经 float 回退 int 生效，非法 `0/17/2.5/"abc"` 均被拒绝保持原值不截断）；布局显式非法 `tab-width`（如 0）被解析器跳过且不作为显式占位（主题合法值可生效）；通过 C ABI `SetBool("tab-indent")`/`SetInt("tab-width")` 设置的显式值也经 `recordExplicitBool/Number` 在再次 `ApplyTheme`/变体切换后保持；T14b 显式回放语义：主题未声明 tab-width 规则（或主题值与显式值相同）时，再次 ApplyTheme 经 `explicitValueMatches` 跳过显式 setter（可经测试子类计数/行为断言值不变）；主题规则值与显式值不同时，单次 applyOne 允许先 applyValue 写主题值再 replayExplicit 写显式值两次 setter（applyOne 由 base/variant 各调用一次，media/container 在同一 applyOne 内合并；applyControl 末尾另有 replayExplicit 匹配时跳过；base+variant 总 setter 可多于两次），测试只断言最终值恢复显式值、不宣称跳过或精确计数 setter；`test_cr_theme_explicit_text` 既有用例回归通过 |

### 6.2 回归、构建与发布

- 三后端 Debug/Release 新专项/既有专项；`test_release_binding_probe`（新增属性键可被 release/binding 头读取，无新符号；DynamicApi 无新增）；`check_release_headers.py --submodule-root`（扩展后含 `release/include` 与子模块 `include`，常量数 803 预期）PASS；三层次测试（标准 C++ + `test_fromsource_cabi` 集成 + `test_cr_text_tab_indent_cabi` 独立 C ABI，均 JSON 布局/auto=5）通过；T14 主题显式优先级与 `test_cr_theme_explicit_text` 回归通过；`build/tools` ctest（新增正/负例）、`validate_layout --strict` 正/负例；全量回归；Release 三后端 DLL 与 tools 重建 + release/submodule 同步（保留 `.git`/`LICENSE`/`README.md`）；docs/release docs/submodule docs 一致。
- 按 AGENTS 完成独立代码检视闭环（源码/测试/schema/构建/发布物/设计/手册/截图/导航/索引）；发现问题修改→新独立会话复检直至无问题；结论同步设计/requirements/history。

## 7. 待设计器与用户评审确认事项

1. **属性命名/默认/范围**：`tab-indent`（bool，TextArea 默认 `false`、CodeEditor 默认 `true`）、`tab-width`（int，默认 4，合法 1..16，非法 C++/属性 setter 返回 false/0 且保持旧值；schema/validator min/max 拒绝；parser 跳过非法）；`PropertyNames` 两项；`CodeEditor` 自身四个属性覆写显式转发到 TextArea 逻辑（C ABI/Binding/part 对 CodeEditor 生效且不暴露其它 TextArea 键）；无专用 C ABI 函数；`ThemeStyle` 接入（`isKnownBoolThemeKey` 增 `kTabIndent`、数值显式采集增 `kTabWidth` 且仅 1..16 整数占位、C ABI SetBool/SetInt 记录显式、显式优先于主题、`applyValue`/replay 对 tab-width 整数校验拒绝 2.5 等、explicitValueMatches 含 kTabWidth：主题未声明或主题值=显式值时跳过 replay setter，主题值不同时单次 applyOne 内仍先主题后显式回放两次（base+variant 可多于两次）、最终显式胜出；主题 `tab-indent` 支持 JSON 布尔、字符串 `"true"/"false"`、字符串 `"0"/"1"`，不支持裸数字 0/1）；是否确认。
2. **列、UTF-8 与边界规范化**：列按 CR20261227001 修订后的 §3.2.1 等宽显示列规则计数（Unicode 15.0.0：Mn/Me/Cf=0 优先、EAW W/F=2、ASCII 除 `\t` 与其余含歧义/半角=1、非法/不完整字节 1 字节 1 列、偏移落在合法码点内部只计其前完整码点、`columnAt` clamp 不越界；不按像素/字体度量/locale；原 CR26002 v1.0 确认的“完整码点 1 列”口径已由 CR20261227001 废止）；已有 `\t` 按 `tabWidth - (col % tabWidth)` 推进；不插入 `\t`、不做 `\t` 视觉展开；`tab-width` 变更只影响后续按键；Tab/Shift+Tab 前对三字段工作值做单调 `snapUtf8BoundaryForward` 规范化（合法码点内部偏移对齐到结束边界；`before` 保存操作前原始三字段供 undo 完整还原，实际编辑 `after` 基于工作值写回，Shift+Tab 无 hunk 不写回，不拆分合法字符）；是否确认。
3. **Tab 选区与多行插入语义**：无选区在光标处插到下一制表位（末尾空行光标同理）；单行选区（区间不含 `\n`）按左端列补空格并替换（若选中内容恰等于空格串则不调用 `commitTextEdit`，直接清选区/移光标/断开合并组，不入历史不回调）；含 `\n` 的选区一律多行缩进（覆盖行 `lineOf(low)..lineOf(high-1)`，非空选区永不可能覆盖末尾空行；不在行首插入而是每行前导空白游程末尾 `wsEnd` 补到下一制表位；保留已有 `\t`/空格位置；空行/纯空白行补到下一制表位）；三个位置字段 `selectionStart/selectionEnd/cursor` 按 §3.2.3 独立映射（`selectionLow==wsEnd` 新增空格不入选区、`selectionHigh==wsEnd` 新增空格入选区；兼容键盘反向 `selectionStart>selectionEnd` 与鼠标反向拖动），不假设 cursor==selectionEnd；是否确认。
4. **Shift+Tab 语义**：无选区当前行；有选区覆盖行整体退一级；行首 `\t` 删 1 个 `\t`，首字符空格则删连续 ASCII 空格 `min(s, tabWidth)` 遇到 `\t`/非空白停止（混合缩进如 `"  \t"` 删 2 空格后仍为 `\t`、显示列可能不变；`" \t code"` 只删 1 空格）；全无变化时不入历史/不回调但消费且不写回规范化工作值，三个位置字段统一删除映射；是否确认。
5. **焦点/快捷键边界**：`Bench::handleEvent` 无 Ctrl Tab 先调 `ControlImpl::handleTabKey(shift)`；仅可编辑且 `tab-indent=true` 的 TextArea/CodeEditor 消费；只读/`tab-indent=false`/普通 EditBox/ComboBox/NUD/Inline 保持既有焦点/提交语义；`Ctrl+Tab`/`Ctrl+Shift+Tab` 始终作用域导航；直接控件 `handleEvent` 也支持且无双处理；是否确认。
6. **与 CR20261226001 的耦合/实施顺序**：Tab/Shift+Tab 多 hunk 事务走 CR26001 统一历史（前向按 `startBefore` 降序、undo 按 `startAfter` 降序；一步 undo/一次 `text-changed`，CodeEditor `ceNotifyTextChanged` 计数 +1），`CodeEditor` 经 `ceApplyTextReplace` 增量；建议先/同批 26001；是否确认。
7. **性能/测试**：多行 20k 行缩进/反缩进 Release SDL3 参考机目标 ≤100ms，超限则实施阶段改为批处理应用并记录改前改后数据（条件验收，不设 CI 硬门禁）；CodeEditor 单行缩进断言不触 `layoutRebuildCount`/`textCopyCount`；遵循 testing.md 三层次（标准 C++ + fromsource 集成 + 独立 C ABI）三后端 Debug/Release + 全量回归 + T14 主题显式优先级；是否确认。
8. **文档与截图范围**：更新 textarea/code-editor 用户手册属性表/方法表/示例、appendix properties/declarative-syntax/capi/binding、README、API 映射表、CR24001 设计交叉引用；**必做可复现截图**（`code-editor-tab-indent.png` 及 TextArea 对应示例，真实引擎渲染，`tab-width=2/4` 或缩进前后对比），扩展 `manual_shots` 的 `_keys`（`LoadLayout` 前剥除并登记 README；`_clicks` 聚焦后或按配置在 `_codeEditorSelect` 后注入；`UI_EVENT_KEY_DOWN` 写 code/mod + 每次 `UICornerstone_ProcessEvents`）或专用探针，保存布局/主题/生成说明至 `docs/assets/controls/layouts/` 与 `docs/assets/controls/README.md`；对比图统一尺寸/字体/缩放；更新 `docs/controls/code-editor.html:20,236-244` 过时范围/方法说明与 `docs/theme.html`；手册注明属性本身无初始视觉差异、已有 `\t` 不展开；无新页面/导航；是否确认。

> **设计器评审记录（2026-12-26）**：`D:/GitSpace/CornerstoneDesigner/Temp/CR20261226002_设计器评审意见.md` 结论 **通过（无阻塞项）**，同意按 v1.7 进入用户确认后实施；§7 上述 8 项待评审确认项全部确认（与用户确认口径一致：TextArea 默认 `tab-indent=false`/CodeEditor 默认 `true`、`tab-width` 默认 4、只插空格不插 `\t`、仅 Ctrl+Tab/Ctrl+Shift+Tab 保留焦点导航）。非阻塞实施/集成提醒（设计器后续新增 `CodeEditorOptions`/`designer_settings.json` 的 `codeEditor.tabWidth` 与选项菜单项、`PropertyNames` 801→803 同步子模块/发布头、既有依赖 CodeEditor Tab 切焦点测试改 `Ctrl+Tab` 或显式 `tab-indent=false`、混合前导 `\t` 字节级语义与已有 `\t` 不展开渲染需手册写明、20k 行性能超 100ms 批处理优化交付、`manual_shots` `_keys` 与文档归档）已记录，不改变引擎设计/接口。

## 8. 实施拆分（评审通过后，依赖 CR20261226001）

1. **属性/构建层**：`PropertyNames.h` 加 `kTabIndent`/`kTabWidth`；`TextArea.h/.cpp` 字段/常量/setter/getter/属性分发；`CodeEditor` 构造设 `m_tabIndent=true`，并在其 `setBoolProperty/getBoolProperty/setIntProperty/getIntProperty` 覆写中显式处理 `kTabIndent/kTabWidth`（其余键仍回退 `EditBox::`）；`LayoutParser` parseTextArea/parseCodeEditor 读取；`docs/schema/declarative-ui.schema.json`/`part-types.json` 更新；新增 schema/validator 正负例 fixtures 与 ctest；扩展 `check_release_headers.py` 将 `release/include/PropertyNames.h` 与 `--submodule-root` 的 `include/PropertyNames.h` 均与核心 `include/PropertyNames.h` 比对（沿用 `compare(label, base, path)`）并纳入 `--fix`（只写 release 三处）；**`src/ThemeStyle.cpp` 接入**：`isKnownBoolThemeKey` 增 `kTabIndent`、`captureExplicitFromJson` numericKeys 增 `kTabWidth`（仅 1..16 整数记录）、`UICornerstone_SetBool/SetInt` 对两键记录显式（`recordExplicitBool`/`recordExplicitNumber`）、`applyValue`/`replayExplicit` 对 `kTabWidth` 整数校验（拒绝 2.5 截断）、`explicitValueMatches` 增 `kTabWidth`（仅主题未声明或值相同时跳过 replay；主题值不同时保持先主题后显式回放），确保主题规则可写且显式值优先。
2. **焦点入口**：`ControlImpl::handleTabKey(bool)` 默认 false；`Bench::handleEvent` 在无 Ctrl Tab 路径、`commitEditOnTab` 前调用；`TextArea::handleTabKey` 覆写 + `TextArea/CodeEditor::handleEvent` 直接路径；确保 Ctrl+Tab/Ctrl+Shift+Tab 及普通 EditBox 行为不变。
3. **缩进算法/事务**：`TextArea` 实现严格 UTF-8 `columnAt`/`snapUtf8BoundaryForward` 工作值规范化（可抽共享纯函数供 CodeEditor 同语义复用）/逻辑行/选区覆盖/前向与反向 hunk 生成与三字段独立映射；`entry.before` 保存操作前原始字段，实际编辑的 `after` 基于工作值计算写回；多行 Tab/Shift+Tab 调 CR20261226001 `commitTextEdit`（多 hunk、一次回调；TextArea 单趟正向/撤销构建新文本，先 `loadFontInternal` 再 `rebuildLines`）；单行相同空格串/选区收敛走 CR26001 `commitSelectionOnly`；无变化分支不调用 `commitTextEdit`、按 §3.2.3 处理并消费（Shift+Tab 无 hunk 不写回规范化值）；`CodeEditor::applyTextHunksToModel` 走 `ceApplyTextReplace` 增量（20k 行不满足 ≤100ms 时按 §3.2.4 批处理优化）；`ensureSelectionVisible`。
4. **测试/文档/发布**：新增 `test/test_cr_text_tab_indent.cpp`（T1–T14 标准 C++，含 T14 主题显式优先级）、扩 `test/test_fromsource_cabi.cpp` 集成（保留既有通用 Set/Get 导出，追加 LoadLayout/FindControl/GetInt 等导出解析与 JSON 用例）、新增 `test/test_cr_text_tab_indent_cabi.cpp` 独立 C ABI（注册 `test/CMakeLists.txt`，均三后端 Debug/Release/auto=5）；既有/新负例 validator；扩展 binding probe（属性键读写）；用户手册/appendix/根 README/`docs/theme.html`/API 映射/CR24001 设计引用/本设计/requirements/history，并更新 `docs/controls/code-editor.html:20,236-244` 过时描述；**必做可复现截图**（`manual_shots` `_keys` 键盘注入或专用探针）与布局/说明归档；release 重建同步 + 扩展 headers 脚本 PASS + 全量回归 + 独立代码检视闭环。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-26 | 初稿（待设计器与用户评审，未实施）：分析 CR20261226002；确定 TextArea 共享 tab-indent/tab-width（默认 false/4；CodeEditor 默认 true）、制表位逻辑列（UTF-8 码点、已有 `\t` 按制表位推进、不插 `\t`/不展开渲染）、Tab/Shift+Tab 选区与多行规则、Bench 根 Tab 拦截前的 `handleTabKey` 入口、CodeEditor `ceApplyTextReplace` 增量与 CR26001 多 hunk 历史事务耦合、schema/validator/part-types/PropertyNames/通用 C ABI 属性通道、三后端测试与文档/截图计划，列 8 项待确认事项 |
| v1.1 | 2026-12-26 | 吸收独立文档检视第一轮 5 项阻塞与非阻塞建议：①明确 CodeEditor 属性覆写绕过 TextArea，四个覆写显式处理 kTabIndent/kTabWidth；②多行 Tab 改为行首前导空白游程末尾 wsEnd 插入并补混合前导示例；③选区/光标三字段独立统一映射（修正 cursor!=selectionEnd 鼠标反向拖动）；④明确含 `\n` 选区判定与覆盖行规则；⑤统一多 hunk 正/反向降序应用顺序；补架构选型、无变化规则、release/include 同步、必做截图/键盘探针、文档/行号/测试细节修订 |
| v1.2 | 2026-12-26 | 吸收第二轮独立文档检视 4 项阻塞与非阻塞建议：①§2.1/§3.1 清除“行首补空格”旧目标与旧布局绝对表述；②`columnAt` 改用与 `ceUtf8SeqLen` 一致的严格 UTF-8 规则，明确定义非法/不完整/码点内偏移/clamp 与 `getUtf8CharLength` 差异；③明确 `selectionLow/High == wsEnd` 选区内外规则（右端点纳入/no 左端点不纳入），兼容键盘反向 `selectionStart>selectionEnd` 与鼠标反向拖动；④明确末尾空行不被非空选区覆盖，补 `"ab\n"` `[0,3)` 与末尾空行光标用例；同步单行相同空格分支不调 `commitTextEdit` 直接设三字段/断开合并组、无 hunk 断合并组、TextArea 单趟构建/CodeEditor 性能评估、test_access 测试机制、三层次测试 T13、扩展 check_release_headers 范围、必做截图键盘注入、ComboBox 回归条目移除与文字/行号修订 |
| v1.3 | 2026-12-26 | 吸收第三轮独立文档检视 2 项阻塞与非阻塞建议：①接入 `src/ThemeStyle.cpp`（`isKnownBoolThemeKey`+显式捕获增 `kTabIndent`/`kTabWidth`、`UICornerstone_SetBool/SetInt` 记录显式、主题规则支持与显式优先，新增 T14 主题测试/文档/实施项）；②新增 `snapUtf8BoundaryForward` 工作值规范化（合法码点内部偏移对齐到结束边界、三字段同规则单调映射、实际编辑写回/无 hunk 不写回；补 `"你"`/`"你a"` 选区与非法字节用例，§2.1/§3.2.1/§3.2.2/§3.2.3/§3.2.4/§5.6/§7 同步）；另吸收 TextArea 单趟撤销配方/`loadFontInternal` 顺序、CodeEditor 20k 行 ≤100ms 条件批处理决策、单行相同空格串走 `commitSelectionOnly`、manual_shots `_keys` 剥除/顺序/ProcessEvents 约束、`test_fromsource_cabi` 导出解析新增、`code-editor.html:20,236-244`/`theme.html` 文档、引用/笔误修订 |
| v1.4 | 2026-12-26 | 吸收第四轮独立文档检视通过后的非阻塞澄清：①主题 `tab-indent` 支持 JSON 布尔 true/false、字符串 `"true"/"false"` 与字符串 `"0"/"1"`（裸数字 0/1 不支持），`tab-width` 仅 1..16 整数（`applyValue`/`replayExplicit` 拒绝 2.5 截断、`captureExplicitFromJson` 仅合法整数占位、`explicitValueMatches` 增加 kTabWidth 比较）；②明确 `entry.before` 为操作前原始三字段、规范化仅局部工作值，实际编辑 `after` 基于工作值写回，undo 完整还原原始字段并补 T2 验收；③补 Shift+Tab 规范化不写回/带缩行写回测试（`"你"`/`"    你"`）；④T13 修正 fromsource 现状（已含通用 Set/Get 导出，需追加 LoadLayout/FindControl/GetInt）；⑤`lineEndOfSeq`/共享纯函数/“返回原值”/`setSelection(1,2)` cursor/工作值 `s!=e` 判定措辞，`docs/theme.html` 小节表述、`check_release_headers` 均与核心比对、`"a\nb"` 仅选 `\n` 期望值 |
| v1.5 | 2026-12-26 | 吸收第五轮独立文档检视 2 项阻塞与非阻塞建议：①修复 history.md v1.4 记录被真实换行截断（恢复字面 `"a\nb"` 与 `\n` 为单条完整记录）；②修正 T14/§3.1 显式回放语义：explicitValueMatches 仅在主题未声明 tab-width 或主题值与显式值相同时跳过 replay setter；主题值与显式值不同时仍按既有 applyValue→replayExplicit 顺序在单次 applyOne 内允许两次 setter（base+variant 可多于两次），最终恢复显式值（T14 拆为 T14/T14b 两场景，不再宣称重复 ApplyTheme 不触发 setter）；非阻塞同步：主题 tab-indent 支持形式修正/补充说明（JSON 布尔、字符串 `"true"/"false"` 与 `"0"/"1"`；裸数字 0/1 不支持并加负例）；§3.2.2 选区判定统一使用规范化工作值 `s!=e`/`low<high` |
| v1.6 | 2026-12-26 | 吸收第六轮独立文档检视 2 项记录一致性阻塞与非阻塞建议：①统一 v1.4/v1.5 记录口径：设计 §9 v1.4 改为支持 JSON 布尔、字符串 `"true"/"false"` 与 `"0"/"1"`（裸数字不支持），v1.5 表述改为修正/补充说明；requirements/history v1.5 同步；②§4 `docs/theme.html` 小节补全字符串 `"true"/"false"` 支持形式，与 §3.1/T14/§7 一致；非阻塞同步：§3.2.3 明确公式中成员名均指规范化工作值 `s/e/cursor`、T14 裸数字负例明确初始相反值断言、T14b/§3.1 两次 setter 限定单次 applyOne/多次 applyOne 可更多且不断言精确计数、T6 明确直接 handleEvent 返回 false 与 Bench 返回 true 的差异只断言焦点/缩进一致、§3.1/§4 精确描述 check_release_headers 现有检查范围（含 submodule 与可选 generated） |
| v1.7 | 2026-12-26 | 吸收第七轮独立文档检视 1 项记录一致性阻塞与非阻塞建议：①补齐 `history.md` v1.5 记录主题 tab-indent 支持形式表述为“修正/补充说明（JSON 布尔、字符串 `"true"/"false"` 与 `"0"/"1"`；裸数字 0/1 不支持并加负例）”并与 §3.2.2 工作值措辞保留；修正设计 §10 第五轮记录“补字符串”为修正/补充说明，使三处 v1.6 “同步”陈述属实；②§3.1/T14/§7/§9 v1.5/requirements/history 明确两次 setter 为单次 applyOne 内，applyOne 仅 base/variant 各调用一次（media/container 在同一 applyOne 内合并，applyControl 末尾另有 replayExplicit），base+variant 总 setter 可多于两次且测试不断言精确计数；③§3.1 明确 explicitValueMatches kTabWidth 仅 1..16 整数/getIntProperty 等值比较、applyValue/replayExplicit 在 setter 前基于原始数值做整数校验避免截断；④T6 明确 Bench 根拦截返回 true 不读取控件 handleEvent 返回值；⑤§4 补 --fix 现状只写 binding/tools、扩展增加 release/include |
| v1.8 | 2026-12-26 | 设计器评审通过（无阻塞项，§7 八项确认全部通过），待用户确认/实施；记录非阻塞实施/集成提醒（设计器 `codeEditor.tabWidth`/选项接入、`PropertyNames` 801→803 与发布头/子模块同步、旧 Tab 焦点测试改 Ctrl+Tab 或显式关闭、混合前导 `\t` 字节级语义与已有 `\t` 不展开需手册写明、20k 行 >100ms 批处理优化、`_keys` 截图与文档归档）；未实施 |
| v1.9 | 2026-12-26 | 实施完成记录（§11）：TextArea/CodeEditor Tab/Shift+Tab 空格制表位、属性/主题/schema/part-types/PropertyNames(801→803)/validator、20k 行批处理性能、三层次测试、`_keys` 截图、文档与发布同步；独立代码检视 4 轮闭环（第 1 轮 4 阻塞/7 非阻塞、第 2 轮 1 阻塞、第 3 轮 3 文档阻塞已修复，第 4 轮通过无阻塞）；引擎项 closed，设计器项 open 待联调；详见 §11 |
| v1.10 | 2026-12-27 | 同步 CR20261227001 宽字符等宽显示列修订：§2.1/§3.2.1/§3.2.2/§3.2.3/§4/§5 第 3/4 项/§5.6/§6.1 T2/T5/§7 第 2/4 项统一改为等宽显示列口径（Unicode 15.0.0 表、O(1) 分页表；Mn/Me/Cf=0 优先、EAW W/F=2、其余=1；emoji/VS16 按码点求和）；更新 `"你"`/`"你a"` 期望为 2 空格/字段 5；文档/截图计划补 CJK 截图与等宽字体；新增 §11.4 记录实施/验证 |
| v1.11 | 2026-12-30 | 引擎镜像同步设计器侧闭环状态：设计器项 closed（2026-12-27 联调闭环：tabWidth 设置/选项/引擎属性接入、CodeEditor Tab/Shift+Tab 空格制表位与多页签历史/焦点路由；auto=2 Debug/Release/发布包 **1408/0**、auto=4 **98/0**、auto=1/3/5/6/7 通过、strict/release 干净、exe `f571ea03…`）；引擎项 closed；未改引擎源码/测试/发布产物。 |

## 10. 独立文档检视记录（2026-12-26）

- 第一轮（v1.0）：**不通过（5 阻塞）**：B1 CodeEditor 属性覆写回退 `EditBox::` 导致 tab 属性断链；B2 多行含 `\t` 时在行首插入改变制表位/不能保证到下一制表位；B3 选区/光标假设 `cursor==selectionEnd` 与鼠标反向拖动事实不符且映射不闭合；B4 含换行选区单行/多行判定未定义可能误删换行；B5 多 hunk 应用顺序未与 CR20261226001 统一。已按 v1.1 修订（见 §9 v1.1；同步 CR20261226001 设计）。非阻塞建议（引用路径/行号、release/include 同步、必做截图/键盘探针、架构选型章节、无变化规则、占位辅助函数删除、临时输出路径与笔误、混合空白示例、本文档方法表条目）已吸收；待第二轮独立文档检视确认。

- 第二轮（v1.1）：**不通过（4 阻塞）**：B1 §2.1 仍残留多行“行首补空格”且 §3.1 旧布局“行为完全不变”自相矛盾；B2 `columnAt` 宣称与 `getUtf8CharLength`/`ceUtf8SeqLen` 一致但二者规则不同，且码点内/残缺/越界偏移未定义；B3 三字段映射说明称端点位于 `wsEnd` 一律“新增空格不纳入端点内侧”，与右端点应纳入选区矛盾；B4 末尾空行覆盖说明与 `lineOf(low)..lineOf(high-1)` 公式矛盾，T3 无明确期望。已按 v1.2 修订（见 §9 v1.2；同步 CR20261226001 v1.2 净零 `commitTextEdit` 契约）。非阻塞建议（截图条件化残留/键盘注入、testing.md 三层次测试 T13、测试 protected 访问方式、无变化分支断合并组/写入选区、多行 20k 性能实测与 TextArea 单趟构建、check_release_headers 扩展示意、ComboBox T8b 移除、行号/笔误/README 归属）已吸收；待第三轮独立文档检视确认。

- 第三轮（v1.2）：**不通过（2 阻塞）**：B1 未接入 `src/ThemeStyle.cpp`（`tab-indent`/`tab-width` 不在布尔/数值显式捕获列表，布局显式值与主题规则并存会被主题覆盖，缺主题测试）；B2 “不拆分多字节码点/字符”与允许任意字节偏移光标/选区插入删除语义矛盾，码点内偏移的 Tab/Shift+Tab 结果未定义。已按 v1.3 修订（见 §9 v1.3；与 CR26001 v1.3 `commitSelectionOnly`/选项路径/只读语义对齐）。非阻塞建议（TextArea 撤销单趟构建配方与 loadFont/rebuild 顺序、§2.1 引用/行号/“逻辑列”措辞、`manual_shots` `_keys` 剥除/顺序/ProcessEvents 约束、`code-editor.html` 过时说明与 `docs/theme.html`、`test_fromsource_cabi` 导出解析与 CMake 注册、CodeEditor 20k 行性能条件决策）已吸收；待第四轮独立文档检视确认。

- 第四轮（v1.3）：**通过（无阻塞）**；非阻塞建议（主题 `tab-indent` 仅布尔/字符串 `"0"/"1"` 与 `tab-width` 整数校验/`explicitValueMatches`/非法显式占位、`before` 原始字段 vs 规范化解、Shift+Tab 规范化不写回/写回测试、T13 fromsource 现状修正、`lineEndOfSeq`/共享函数/`setSelection` 示例/工作值判定措辞、`docs/theme.html` 小节与 `check_release_headers` 表述、`"a\nb"` 仅选 `\n` 期望）已全部吸收为 v1.4，待第五轮独立文档检视复核。

- 第五轮（v1.4）：**不通过（2 阻塞）**：B1 `design/guidelines/history.md` v1.4 记录因真实换行截断（`"a\nb"`/`\n` 被拆行）；B2 T14 要求主题规则值与显式值不同时再次 ApplyTheme 不重复触发 setter，与 ThemeStyle 每次先 `applyValue` 再 `replayExplicit` 的既有顺序矛盾。已按 v1.5 修订（见 §9 v1.5；修复 history、拆分 T14/T14b、主题 tab-indent 支持形式修正/补充说明（JSON 布尔、字符串 `"true"/"false"` 与 `"0"/"1"`；裸数字 0/1 不支持并加负例）、§3.2.2 选区工作值措辞统一）。待第六轮独立文档检视确认。

- 第六轮（v1.5）：**不通过（2 阻塞）**：①B1 记录口径不一致（设计 §9 v1.4 仍写“仅支持 JSON 布尔或字符串 `"0"/"1"`”，而 §3.1/T14/§7 及 requirements/history v1.4 已写支持字符串 `"true"/"false"`，v1.5 “补”表述冲突）；②B2 §4 文档计划 `docs/theme.html` 漏字符串 `"true"/"false"`。已按 v1.6 修订（见 §9 v1.6）。非阻塞建议（§3.2.3 成员名工作值说明、T14 裸数字负例初始相反值、T14b 两次 setter 限定单次 applyOne、T6 直接 handleEvent 与 Bench 返回差异、check_release_headers 现有范围精确表述）已吸收；待第七轮独立文档检视确认。

- 第七轮（v1.6）：**不通过（1 阻塞）**：`history.md` v1.5 仍为“补字符串”口径（缺 JSON 布尔与 `"0"/"1"`）、设计 §10 第五轮记录仍写“补字符串”，与已统一的 v1.4/v1.5 记录及 v1.6 “已同步”陈述不符。已按 v1.7 修订（见 §9 v1.7）：补齐 history v1.5 与 §10 第五轮记录；非阻塞同步（applyOne 仅 base/variant 各一次、media/container 同一 applyOne 内合并、单次 applyOne 两次 setter 措辞、explicitValueMatches kTabWidth 整数/getIntProperty 等值、原始数值校验避免截断、T6 Bench 根拦截返回语义、§4 --fix 现状）。待第八轮独立文档检视确认。
- 第八轮（v1.7）：**通过（无阻塞）**；设计可定稿提交设计器与用户评审；少量非阻塞建议（T14b 限定作用域措辞、applyValue/replayExplicit 非法 kTabWidth 早退、T6 “效果一致”、v1.7 日志归属精确化）作为评审/实施备注，不影响定稿。
- 设计器评审（v1.7，2026-12-26）：**通过（无阻塞项）**；评审意见 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261226002_设计器评审意见.md`，§7 八项确认全部通过；非阻塞实施/集成提醒已记录为 v1.8（设计器选项/设置接入、PropertyNames/发布头同步、旧测试 Tab 焦点调整、混合 `\t` 手册说明、20k 性能条件、`_keys` 截图归档），待用户确认后实施。

## 11. 实施与验证记录（2026-12-26）

### 11.1 实施内容

- `PropertyNames`：新增 `kTabIndent`/`kTabWidth`（801→803）并同步 `release/include/PropertyNames.h`、`release/binding/include/PropertyNames.h`、`release/tools/PropertyNames.h`、`build/tools/generated`、设计器子模块 `include/PropertyNames.h` 与 `binding/tools` 副本；`check_release_headers.py` 扩展检查 `release/include` 与 `--submodule-root` 的 `include/PropertyNames.h`，`--fix` 同步三处 release 头。
- `TextArea`：`kDefaultTabWidth=4`/`kMinTabWidth=1`/`kMaxTabWidth=16`、`m_tabIndent=false`/`m_tabWidth=4`、`setTabIndent/isTabIndent/setTabWidth/getTabWidth`（非法值拒绝保持旧值；实际变化断团伙）、`handleTabKey(bool)`、`applyTabIndent`（严格 UTF-8 `taStrictUtf8SeqLen`/`taColumnAt`/`taSnapBoundaryForward` 工作值规范化、单行/多行 wsEnd/Shift+Tab 混合前导退级/三字段映射/entry.before 原值、无 hunk 消费不断回写并断组）、属性通道 `tab-indent`/`tab-width`、直接 handleEvent Tab 路径。
- `CodeEditor`：构造默认 `tab-indent=true`；四属性覆写仅转发 `kTabIndent`/`kTabWidth` 后回退 `EditBox::`；多 hunk 非跨行批处理（单趟构建 + 批量行索引更新、等长 hunk 也失效行宽缓存）；`handleEvent` Tab 路径；文本变更/撤销/重做清 span 统一一次 `text-changed`。
- `Bench`/`ControlImpl`：`ControlImpl::handleTabKey(bool)` 默认 false；`Bench::handleEvent` 根部无 Ctrl Tab 分支在 `commitEditOnTab` 前调用；`Ctrl+Tab`/`Ctrl+Shift+Tab` 保留作用域焦点切换；普通 EditBox/ComboBox/NUD/Inline/焦点遍历不变。
- `LayoutParser`/schema/validator/part-types：`parseTextArea`/`parseCodeEditor` 解析 `tab-indent`（仅布尔）与 `tab-width`（1..16 整数，非法跳过且不作为显式占位）；`docs/schema/declarative-ui.schema.json` 两类型新增属性（minimum 1 / maximum 16）；`docs/schema/part-types.json` 新增字段；`tools/tests` 新增正例 `cr_text_tab_indent_ok.json` 与负例 `bad_text_tab_width_range.json`(17)、`bad_code_editor_tab_width_zero.json`(0)、`bad_text_tab_indent_type.json`(string)、`bad_text_tab_width_float.json`(2.5)、`bad_code_editor_tab_width_string.json`("8") 并注册 ctest。
- `ThemeStyle`：`isKnownBoolThemeKey` 增 `kTabIndent`；`captureExplicitFromJson` 仅采集显式布尔 `tab-indent` 与 1..16 整数 `tab-width`（JSON 浮点 2.0 不记录）；`applyValue`/`replayExplicit` 支持两键（`tab-indent` JSON 布尔/字符串 `"true"/"false"/"0"/"1"`，裸数字不支持；`tab-width` 1..16 整数拒绝 2.5/越界）；`explicitValueMatches` 增 `kTabWidth`；C ABI `SetBool/SetInt` 记录显式；显式值在 ApplyTheme/RefreshResponsiveTheme/SetThemeVariant 后保持。
- 截图/工具：`manual_shots` 支持 `_keys`（LoadLayout 前剥除；存在 `_keys` 时 `_clicks` 后同步 Update 派发焦点；按键经真实事件路径注入）；新增布局 `docs/assets/controls/layouts/{textarea,code-editor}-tab-indent.json` 与真实引擎渲染截图 `textarea-tab-indent.png`/`code-editor-tab-indent.png`（720×340）；`docs/assets/controls/README.md` 归档说明与元数据清单同步。
- 文档：`docs/controls/{textarea,code-editor,editbox,combobox,numericupdown}.html`（新增独立 figure/图注、JSON/C++/C ABI 示例与事件表更新）、`docs/theme.html`、`docs/appendix/{properties,capi,binding,declarative-syntax}.html`、`docs/advanced/components.html`、`README.md`、`design/API_Mapping_Table.md`、`design/CR20261224001_CodeEditor_Design.md`、`design/CR20261225001_CodeEditor_Selection_TextMeasure_Design.md`、`design/guidelines/build.md` 同步；`code-editor.html` 过时说明移除；手册写明已有 `\t` 不展开渲染与混合前导 `\t` 字节级规则。

### 11.2 验证结果

- 标准 C++：`test/test_cr_text_tab_indent.cpp` SDL3 Debug **123/123**、Release **123/123**（T1–T14：属性/默认/UTF-8/单行/多行 wsEnd/空行/混合前导/反向选区/端点==wsEnd 三字段映射/Shift+Tab 规范化/尾空行/Tab 后 span 清空与回调重提/主题显式与变体响应式/20k 行性能）；Release 20k 行多行 Tab/Shift+Tab/undo：SDL3 **39.06/30.68/10.64ms**、SFML **60.64/57.09/39.31ms**、raylib **19.93/17.86/9.28ms**（三后端 ≤100ms，`layoutRebuildCount=0`/`textCopyCount=0`，hunk=20000；报告 `design/test-reports/CR20261226002_TabIndentPerf.md`）；Debug 仅功能/计数参考。
- 集成：`test/test_fromsource_cabi.cpp` 追加 `LoadLayout/FindControl/GetInt/EditBoxSetSelection` 解析与 JSON 布局 EditBox/TextArea/CodeEditor 基础 Tab/焦点/撤销冒烟；三后端 Debug/Release 通过。
- 独立 C ABI：`test/test_cr_text_tab_indent_cabi.cpp` JSON 布局 + 真实键盘事件，Debug/Release **44/44**（默认值/JSON 显式/C ABI Set/Get/非法值拒绝/主题显式优先/多行 Tab/Shift+Tab 真实缩进/空行/反向选区/UTF-8 内部选区/非法字节/Shift+Tab 无 hunk/tab-indent=false 与只读焦点遍历断言/Ctrl+Tab/布局浮点 tab-width 不占位）。
- 主题/回归：`test_cr_theme_explicit_text` 107/107、`test_cr_theme_bool` 16/16、`test_cr_focus_ring_source` 75/75、`test_cr_code_editor` 161/161、`test_editbox`/`test_tabcontrol` 通过；`build/tools` Debug/Release ctest **79/79**；`--strict` 正例 1 个 PASS、负例 5 个（range/zero/type/float/string）均退出码 1 并报对应错误（共 6 个新增 ctest，总 79/79）；两截图布局剥离元数据后 release validator strict PASS。
- 发布：三后端 Debug/Release 专项通过；全量 SDL3 Debug 回归 124 OK / 0 FAILED（`testing_scripts/run_regression.sh`）；`check_release_headers.py --submodule-root` PASS（803 常量）；Release 三后端 DLL + tools 同步 `release/` 与设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`）；哈希：UICornerstone.dll `cfc9e979bab3511a188ae5319e637bdfd4f318d663a25cffcb7a24b4ede6b109`、UIBackend_sdl3.dll `f92d0e98d13f1140a355ce564a1d0e7208ec668798394e893adc6ff9fed68b65`、UIBackend_sfml.dll `26d8c0089e0ed764f677980161a72c9cec169d2ccc431eb0926dbf0772d86ec2`、UIBackend_raylib.dll `5e995a411716897aaa16e5032143f03ee2af20e0a31777879597bcb9f72cd9a6`、validate_layout.exe `339bc2841e3bbf7f6e3035ef28af5ed91f6b9f5971310d5173ffb58d9e633a14`、declarative-ui.schema.json `3ad7f4efcde54e11b8b484e72aa7b2c4e4068bc2a824451c3c52da3f0349b629`、part-types.json `26cc98f0692c036fda0c1fe595fded01068daaee18b9512295dd57766c454771`、PropertyNames.h `90a6a0802314dcdf6530f584bbc9a4ec945c7a40a238e9e5ff84bb530c1af32c`（803 常量）、UICornerstoneAPI.h `fbc02ce92d8470869c19e4c431c18ba33f596df36b5987246df9dccf4789d123`、UICornerstone.h `04e8e8a0d453a383ff25696b46f833b709086051b6fd0f75f0a5dab4f4686bd1`。
- 独立代码检视：`第 4 轮全新独立只读代码检视通过（无阻塞；第 1 轮 4 阻塞/7 非阻塞、第 2 轮 1 阻塞、第 3 轮 3 文档阻塞均已按各自 §11.3 / 记录修复并复检）`。
- CR 状态：设计器项 closed（2026-12-27 设计器联调/独立检视闭环，见设计器 Temp 清单）；引擎项 closed。

### 11.3 独立代码检视修复记录

- 第 1 轮（全新独立只读会话）：**不通过（4 阻塞 / 7 非阻塞）**。CR26002 相关修复：①修正 C ABI multi-line Shift+Tab 伪通过用例（在缩进文本上执行并断言文本/undo 恢复）并补空行/反向选区/UTF-8 内部选区/非法字节/Shift+Tab 无 hunk/焦点遍历断言；②补 C++ T3/T4/T5 边界（`ab\ncd` [0,3)、`ab\n` [0,3)/[1,3)、`a\nb` [1,2) 三字段 [5,6)/cursor6、末尾空行光标、`" \t x"` 混合前导、端点==wsEnd 映射、`"    你"` 规范化写回）、T8 span 清空/回调重提、T9 word-wrap 行重建、T10 无 hunk 断合并组、T14 变体/RefreshResponsiveTheme；③新增非整数/字符串 tab-width 负例 fixture 并注册 ctest（正例 1 个 + 负例 5 个，共 6 个新增 ctest；总 79/79）；④非阻塞修复：ThemeStyle 显式采集要求整数（拒绝 2.0 占位）、批处理等长 hunk 行宽失效、滚动条/ComboBox 箭头/`setTabIndent/setTabWidth` 断组、figure 图注独立、文档示例/事件表/API 映射/CR25001 引用/requirements 状态/性能报告口径修正；⑤同步更新 §11.2 覆盖陈述（空行/反向选区/UTF-8 边界/无效字节/无 hunk 已落地于独立 C ABI 测试）；待第 2 轮独立会话复检。
- 第 2 轮（全新独立只读会话）：**不通过（1 阻塞）**：`validateHistoryState` 用当前文本长度校验历史 hunk 的 `startBefore+removed` 会拒绝合法缩短快照（末尾删除/缩短替换/Shift+Tab/删至空）——已改为按 undo/redo 栈链推导每条 `beforeSize/afterSize` 并校验 hunk/选区边界，补 T7 四类缩短快照恢复测试；非阻塞修复：§11.3 字面转义/记录排版、性能报告复现计数 pass=123、状态与修订记录待最终检视结果措辞、负例数量口径（1 正例+5 负例）、TextArea `text-changed` 事件表归一化、C ABI 系统剪贴板条件块移除（剪贴板副作用由 C++ `FakeClipboardInputBackend` 确定性覆盖）；待第 3 轮独立会话复检。
- 第 3 轮（全新独立只读会话）：**不通过（3 文档阻塞 / 3 非阻塞）**：CR26002 §11.2 性能数字残留旧值、history.md CR26001 p95 残留旧值、requirements/history “正例+6 负例”口径误写；非阻塞：全量回归嵌套反引号/重复措辞、§11.1 字面 Tab、requirements 标题/检视占位轮次滞后。已全部修正（设计/需求/历史/README/性能报告口径统一为最终数字；§11.3 字面 `\n`/`\t`；正例 1+负例 5 共 6 新增 ctest；去除嵌套反引号；更新轮次措辞为第 4 轮待复检）；待第 4 轮独立会话复检。
- 第 4 轮（全新独立只读会话）：**通过（无阻塞）**；确认第 1/2/3 轮所有阻塞与非阻塞（含 validateHistoryState 链式校验/缩短快照恢复、T13/T12 性能报告、测试计数 185/123/59/44/84、release/submodule 文件与哈希、文档/记录一致性）均已闭合；仅提出 5 项记录措辞滞后非阻塞建议，已同步修正为最终通过状态（header/CR 行/修订行/§11.3/requirements/history），可交付归档。

### 11.4 CR20261227001 后续列宽修订（2026-12-27）

- 修订：按 `design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md`（设计 v1.5 经第六轮独立文档检视通过、设计器评审通过，用户确认实施；设计升 v1.6）仅修订 `src/TextArea.cpp` 的 `taColumnAt` 为 Unicode 15.0.0 确定性等宽显示列（新增内部 `src/UnicodeWidthTable.h` 与生成/校验脚本 `testing_scripts/gen_unicode_width_table.py`），`applyTabIndent`、`Shift+Tab`、选区映射、Undo/Redo、CodeEditor 增量/批处理与全部属性/ABI/schema 不变；本文档 §2.1/§3.2.1/§3.2.2/§3.2.3/§4/§5 第 3/4 项/§5.6/§6.1 T2/T5/§7/§9 同步更新为等宽显示列口径。
- 测试：`test/test_cr_text_tab_indent.cpp` 三后端 Debug/Release **304/304**（新增 CJK/全角/假名/谚文/emoji/组合/重叠组合记号 U+3099/U+302A/U+16FE4/U+00AD/width 1/16/非法字节/多行/CodeEditor/word-wrap 与 T12b 10k CJK 单行测量）；`test/test_cr_text_tab_indent_cabi.cpp` 三后端 Debug/Release **262/262**；`test_fromsource_cabi` 三后端 Debug/Release 通过（含 CJK 显示列 smoke）；`test_release_binding_probe` SDL3 Debug/Release **93/93**（含 Binding 层 CJK Tab）；`gen_unicode_width_table.py --check` 通过。
- 性能：Release 20k 行多行 Tab/Shift+Tab/undo 仍三后端 ≤100ms（SDL3 64.63/67.55/22.35ms、SFML 67.58/60.20/36.74ms、raylib 17.07/17.72/7.47ms；10k CJK 单行 SDL3 12.04ms、SFML 20.57ms、raylib 1.08ms；详见 `design/test-reports/CR20261226002_TabIndentPerf.md` §5）。
- 文档/截图：`docs/controls/textarea.html`/`code-editor.html` 更新等宽显示列与 emoji/VS16 按码点求和说明，新增 `textarea-tab-indent-cjk.png`/`code-editor-tab-indent-cjk.png` 并刷新 TextArea/CodeEditor 现有 Tab 截图（显式 MapleMono）；属性速查/声明式语法/README/API 映射/CR24001 引用同步；截图布局剥离元数据后 `validate_layout --strict` PASS。
- 独立文档检视：CR20261227001 设计经 6 轮全新独立只读文档检视（第 1 轮 5 阻塞、第 2 轮 2 阻塞均已修复；第 3–6 轮通过无阻塞），设计器评审通过（无阻塞项）；详细实施/发布/代码检视记录见 CR20261227001 设计 §11。
