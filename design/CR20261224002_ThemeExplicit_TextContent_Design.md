# CR20261224002 设计：主题显式覆盖排除 `text` 内容（修复 resize/主题重应用清空 CodeEditor span 与回退文本）

> 状态：**设计 v1.11（2026-12-25 设计器最终复验通过（无阻塞项）：新 DLL 已接入并移除正文 text-content 临时规避，probe/auto=2 Debug+Release 1290/0 等全部通过；引擎项 closed、设计器项 closed，CR 闭环完成）**
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261224002（设计器 closed（最终复验通过、临时规避已移除）/ 引擎 closed（实施/测试/发布同步/全量回归/独立检视及设计器复验完成））
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261224002（本 CR 引擎分析/设计记录）
> 类型：bug（主题显式属性采集/回放与文本内容属性通道冲突）
> 来源：设计器 `Temp/CR20261224002_resize着色修复与JSON语法着色报告.md`、`Temp/UICornerstone_配合修改清单_2026-12.md`（2026-12-24 阶段 3 联调发现）；用户 2026-12-25 要求引擎分析并输出设计文档待评审；设计器评审 `Temp/CR20261224002_设计器评审意见.md`（2026-12-25 对 v1.0 通过无阻塞项，确认 v1.1 非阻塞澄清无需再次评审）；用户 2026-12-25 补充独立文档检视规则（见 `AGENTS.md`）；独立文档检视第一轮（v1.1，通过无阻塞项，5 项建议吸收至 v1.2）；独立文档检视第二轮（v1.2，1 项阻塞：`properties.html` 行号/控件归属错误；已修正至 v1.3）；独立文档检视第三轮（v1.3，1 项阻塞：requirements 镜像 CR状态/修订记录结构重复；已修正至 v1.4）；第四轮（v1.4，通过无阻塞项，2 项非阻塞摘要/措辞已同步至 v1.5）
> 关联：`design/CR20261224001_CodeEditor_Design.md`（已同步更新 §4.2/§5.3/§6.2 并升 v1.8）、`design/CR20261102001_CssLikeTheme_Design.md`（显式覆盖来源/优先级）
> 约束：设计器对 v1.0 评审通过、v1.6 增量复核通过、用户 2026-12-25 确认实施后按方案 A 落地；不新增/改名公开 C ABI、Binding、PropertyNames、schema 键；引擎不修改设计器仓库（设计器仓只读，仅 `release/` → `subModules/UICornerstone/` 交付同步通道）。

## 1. 背景与问题现状

- 阶段 3 `code-editor` 联调后用户复现：调整主窗口大小后语法着色全部变单色，切换 Tab 后恢复。
- 设计器已只读定位并登记 CR20261224002（bug）：设计器通过 binding `Control::SetString(PropertyNames::kTextContent, text)` 设置编辑文本；窗口 resize 使引擎重应用主题时回放了该显式属性，`CodeEditor::setText(value)` 清空全部样式 span，导致 token 着色丢失；且回放的是上次程序设置的旧文本，若用户已用键盘编辑，主题重应用还可能把编辑内容回退到旧值。
- 设计器临时规避（closed）：`CodeEditor`/`TextEditorDialog` 记录程序正文后的显式脏标记，resize/主题重载前经 `PrepareThemeReapply()` 按需 `ClearThemeOverrides(m_edit)`，并在 `CodeEditor::Tick` 恢复页签关闭按钮无边框；`Temp/codeeditor_probe`、`auto=2` Debug/Release 1290/0 等验证通过。设计器侧待引擎修复交付后复验并可去掉该临时规避。
- 引擎侧只读核实现状（2026-12-25）：
  - `include/PropertyNames.h:20` 的 `kText = "text"`（文字色通道）与 `:283` 的 `kTextContent = "text"`（文本内容通道）**共用属性字符串 `"text"`**，按属性通道区分（颜色走 `Set/GetColor`，内容走 `Set/GetString`）。
  - `UICornerstone_SetString`（`src/UICornerstoneAPI.cpp:4237-4251`）在属性写入成功后，除 `classes` / `theme-role` / `theme-eligible` 外，把所有字符串属性记入 `ThemeRuntime::m_explicit[ctl][prop]`；`ThemeRuntime::recordExplicitString`（`src/ThemeStyle.cpp:927-929`）只是原样写入 JSON 对象；`classes`/`theme-role` 触发 `applyThemeControlInRoot`（`:4247-4249`）。
  - `ThemeRuntime::captureExplicitFromJson`（`src/ThemeStyle.cpp:818-915`）除扫描 `colors` 组（`scanGroup("text", kText)` 在 `:839`）外，还在 `direct[]`/`directProp[]`（`:842,:846`）直接扫描顶层 `text` 等键并尝试按颜色解析（循环 `:850-852`，`parseColorValue` 支持 hex/命名色/rgb/rgba，`:37-58`）。顶层 `text` 实际是内容属性，只有 `colors.text` 才是颜色通道。
  - 主题重应用入口：`UICornerstone_SetViewport`（`:708-718`，`markResponsiveDirty` 在 `:717`）、`DispatchWindowResize`（`:877-884`，`:880` 置 dirty）、`UICornerstone_Update`（`:1101-1107`，消费 dirty 后 `applyThemeAllRoots` 在 `:1105-1106`）、`UICornerstone_ApplyTheme`（`:1878-1891`）、`UICornerstone_SetThemeVariant`（`:1893-1898`）、`UICornerstone_ClearThemeOverrides`（`:1908-1916`）、`UICornerstone_RefreshResponsiveTheme`（`:1918-1924`）、`applyThemeAllRoots`（`:1826-1862`）等均走 `applyAll`/`applyControl`（`src/ThemeStyle.cpp:546-553, 797-807`）→ `applyOne`/`replayExplicit`（`:579-660, 1017-1042`）。
  - `replayExplicit` 对字符串值先尝试 `parseColorValue`，失败则调用 `ctl->setStringProperty(key, value)`；`explicitValueMatches` 对普通文本内容无法按颜色匹配，故每次重应用都会重新回放 `text`。
  - `EditBox::setStringProperty("text", ...)` 调虚函数 `setText`（`src/EditBox.cpp:896-900`）；`TextArea` 仅覆写 `setText`（`src/TextArea.cpp:1437-1442`），`ComboBox`（`src/ComboBox.cpp:997-1023`）与 `ProgressBar`（`src/ProgressBar.cpp:381-386`，会同时切 `text-mode=custom`）覆写 `setStringProperty`；`CodeEditor::setText`（`src/CodeEditor.cpp:478-491`）会置光标/选区到文末、**清空 `m_styleSpans`**（`:484`）、清后端文本缓存（`:486`）、重建行索引（`:487`）并刷新滚动条（`:489-490`），不触发 `text-changed`。

## 2. 根因分析

### 2.1 属性键 `"text"` 双通道冲突

| 通道 | 常量（值均为 `"text"`） | 写入入口 | 期望语义 |
|---|---|---|---|
| 文字颜色 | `PropertyNames::kText` | `SetColor("text", ...)` / `SetStateColor("text", ...)` / 布局 `colors.text` / 主题 `text-color` | 视觉属性，可作主题显式覆盖；主题重应用应保留显式颜色 |
| 文本内容 | `PropertyNames::kTextContent` | `SetString("text", ...)` / Binding `SetString(kTextContent, ...)` / 布局顶层 `text` / 控件 `setText` | 运行时内容/控件状态，**不是**主题属性；主题重应用不应回放、不应覆盖当前编辑内容 |

`ThemeRuntime::m_explicit` 是单一 `Control* → json` 映射，键仅为属性字符串，不区分通道/类型。`SetString("text", ...)` 将任意文本内容写入 `m_explicit[ctl]["text"]`，既污染了主题显式覆盖表，又可能覆盖此前 `SetColor("text", ...)` 保存的显式文字色。

### 2.2 触发链路

```
Binding Control::SetString(kTextContent, text)
  → UICornerstone_SetString(ctl, "text", text)
    → EditBox/CodeEditor setStringProperty("text") → setText(text)   // 立即生效
    → recordExplicitString(ctl, "text", text) → m_explicit[ctl]["text"] = text
窗口 resize / SetViewport / RefreshResponsiveTheme / ApplyTheme / variant / classes
  → markResponsiveDirty 或直接 applyThemeAllRoots
  → ThemeRuntime::applyAll/applyControl → applyOne / replayExplicit
  → "text" 字符串非颜色 → setStringProperty("text", oldText)
  → CodeEditor::setText(oldText)（清空 m_styleSpans、光标/选区重置、缓存失效）
```

后果：

1. **CodeEditor**：resize/主题重应用清空语法着色 span → 全部退化为单色；即使回放的是相同程序文本，也会清 span、重置光标/选区并触发缓存/行索引重建。
2. **用户编辑被回退**：程序 `SetString("text", old)` 之后用户键盘编辑得到 `new`，主题重应用回放 `old`，当前编辑内容丢失。
3. **显式文字色被覆盖**：`SetColor("text", red)` 后调用 `SetString("text", content)` 会把 `m_explicit[ctl]["text"]` 从颜色串改成内容串；后续主题重应用无法保留显式文字色，甚至再把内容当字符串回放。
4. **布局 JSON 内容误采集**：`captureExplicitFromJson` 扫描顶层 `"text"` 并按颜色解析；若内容恰好形如 `"#FF0000"` / `"red"`，会被误记为显式文字色（正常内容因解析失败未暴露，但属于同源冲突）。
5. **其它文本控件同源风险**：`EditBox`/`TextArea`（文本与光标重置）、`ComboBox`（编辑文本）、`ProgressBar`（`text` 直达会切换 `text-mode=custom`）都会在主题重应用时被回放旧文本；本修复应一并消除。
6. **误阻断父主题文字色继承**：`ThemeRuntime::inheritPass`（`src/ThemeStyle.cpp:769-795`，尤其 `:781-782, 789-793`）通过 `m_explicit` 是否包含 `kText` 判断 `textOwn`；修复前 `SetString("text", content)` 写入的 `m_explicit["text"]` 会被误当作显式文字色，导致该控件不继承父控件主题 `text-color`（并把自身 text 视为已定值影响子级），修复后该内容项不存在，继承恢复正常。

### 2.3 设计器临时规避不掩盖根因

设计器在 resize/主题重载前按需 `ClearThemeOverrides(m_edit)` 能规避本次问题，但会清掉该控件的全部显式覆盖（含显式文字色/自定义颜色等），且普通 `ApplyTheme`/`RefreshResponsiveTheme`/变体切换/其它触发源仍需引擎侧从根源修复。引擎修复后，调用方不再需要为文本内容清理显式覆盖。

## 3. 目标与非目标

### 3.1 目标

1. **文本内容不进入主题显式覆盖**：`SetString("text", ...)`（`kTextContent`）仍即时更新控件文本，但不登记为可回放的显式主题属性；`ThemeRuntime::captureExplicitFromJson` 不把顶层 `text` 内容误当颜色采集；`replayExplicit` 即使遇到历史/异常注入的 `text` 内容串也绝不回放为文本。
2. **主题重应用保持编辑状态**：`ApplyTheme`、`RefreshResponsiveTheme`、响应式媒体/容器切换、窗口 resize/`SetViewport`、`SetThemeVariant`、`classes` 变更导致的重应用，以及 `ClearThemeOverrides` 重算，不改变 CodeEditor 当前文本、样式 span、选区、光标、滚动、焦点；不触发 `text-changed`；不因文本回放重建行索引/清后端文本缓存（主题未改变字体/字号等布局属性时；若主题改变字体/字号等，按既有 `CodeEditor::setFont/setFontSize` 契约清缓存并重建，`ClearThemeOverrides` 按契约允许恢复主题颜色）。
3. **显式文字色保护不受内容写入影响**：`SetColor("text", ...)` / `SetStateColor("text", ...)` / 布局 `colors.text` 仍记录为显式文字色；之后 `SetString("text", content)` 不再覆盖它，主题重应用仍保留显式文字色。
4. **支持文本内容的控件一致修复**：EditBox、TextArea、ComboBox、ProgressBar（以及所有支持 `kTextContent` 的控件）程序内容不再在主题重应用时被回放覆盖；ProgressBar 的 `text-mode=custom` 不被误重置；既有程序化 `setText` 语义不变。
5. **零 API/ABI 破坏**：不新增/改名 C ABI、Binding、PropertyNames、schema 键或布局字段；不改 `SetString` 返回值；不改 `CodeEditor::setText` 的既有契约；仅后端行为修复与文档更新。
6. **验证闭环**：新增专项自动化回归（含 CodeEditor 像素/计数/状态、布局内容碰撞、显式文字色、其它文本控件、防御性注入、Binding 探针、三后端 Debug/Release、全量回归），同步设计/文档/发布产物。

### 3.2 非目标

- 不重命名 `kText`/`kTextContent` 或拆分为不同属性字符串（会破坏 schema/布局/CAPI/宿主兼容性；通道区分沿用现约定）。
- 不重构整个 `ThemeRuntime` 显式表为按类型分通道的存储（本次无需，理由见 §4.1 方案 B）。
- 不改变其它字符串属性的显式采集/回放策略（如 `content-padding`、`font`、`font-style`、`caption`、`placeholder`、`items`、`selected-*` 等保持现状）；如后续确认其它运行时数据键也有同类问题，另立 CR 评估。
- 不改 `CodeEditor::setText` 为“同值保留 span”的特殊捷径，也不改变其“程序化替换全文、光标置文末、清空 spans、保留样式定义表、不触发 `text-changed`”的既有契约（见 CR20261224001 设计 §3.4/§4.2）。
- 不改 `ClearThemeOverrides` 语义（仍清除该控件全部显式覆盖并重算）；引擎不修改设计器仓；设计器联调时自行移除/缩窄 `CodeEditor`/`TextEditorDialog` 正文 `text-content` 临时清理路径并复验，`CodeEditor::Tick` 关闭按钮恢复保留且不属本 CR。
- 不改 `SetBool` 是否登记显式的既有行为（设计器报告提到的关闭按钮 `border-visible` 每帧恢复保持现状，不属本 CR）。
- 不改变任何控件的外观/布局/默认颜色；不新增用户手册截图（无视觉变化；现有截图继续有效）。

## 4. 方案设计

### 4.1 方案对比

| 方案 | 描述 | 优点 | 问题/结论 |
|---|---|---|---|
| **A（推荐）内容通道不进入主题显式覆盖 + 回放防御** | `recordExplicitString` 跳过 `kTextContent`；`captureExplicitFromJson` 去掉顶层 `text` 颜色扫描；`replayExplicit` 对 `text` 仅允许颜色回放，非颜色直接跳过 | 精准对应根因；不改 API/数据结构；覆盖 C ABI/Binding/EmbeddedConfig/布局全部来源；保留显式文字色；其它控件一并修复 | **采用** |
| B 显式表按通道/类型分离存储 | 例如把颜色显式存为 `@color/text`、内容存为 `@string/text` | 结构性消除同名键覆盖 | 改动显式表读写/清空/布局采集多处，且内容本身仍不应被主题回放；风险与维护面大于收益；**不采用** |
| C 仅 `CodeEditor::setText` 同值/no-op 保 span | 同文本时跳过得失 | 改动小 | 不能解决用户编辑后旧文本回退、光标/选区重置，也不能解决 EditBox/TextArea/ComboBox/ProgressBar 与显式文字色覆盖；**不足以作为主方案，不采用** |
| D 跳过所有字符串显式回放 | `replayExplicit` 不处理字符串 | 简单 | 破坏 `content-padding`、`font`、`font-style` 等既有显式覆盖及主题保护测试；**拒绝** |

### 4.2 具体修改点（方案 A）

1. **`ThemeRuntime::recordExplicitString`（`src/ThemeStyle.cpp:927`）——统一内容排除门**：
   - 使用精确比较 `strcmp(prop, PropertyNames::kTextContent) == 0`（不做前缀/大小写/通配匹配），命中即直接返回，不写入 `m_explicit`；其余字符串属性保持原样。
   - 注释说明：`text` 同时是 `kText`（颜色）与 `kTextContent`（内容）的字符串键；颜色走 `recordExplicitColor` 仍登记；内容属于控件状态，不是主题可回放属性。
   - 该集中门覆盖 `UICornerstone_SetString`、`EmbeddedConfig::recordString`、字体等全部 `recordExplicitString` 调用方，避免逐入口漏网。
   - `recordExplicitColor`（`:917`）与 `recordExplicitNumber/Bool` 不改；`SetColor("text", ...)` 仍将颜色写入 `m_explicit[ctl]["text"]`。
2. **`UICornerstone_SetString`（`src/UICornerstoneAPI.cpp:4237-4251`）**：
   - 写入成功仍调用 `recordExplicitString`，由 `recordExplicitString` 的集中门统一忽略 `text`，不在入口重复判断；返回值、写入顺序与即时设置文本行为不变。
   - 不再覆盖 `m_explicit[ctl]["text"]` 里已有的显式文字色；`classes`/`theme-role` 触发主题重算的既有逻辑不变。
3. **`ThemeRuntime::captureExplicitFromJson`（`src/ThemeStyle.cpp:818-915`）**：
   - 从 `direct[]`/`directProp[]` 的顶层颜色直扫中同步移除 `"text"` 与对应 `PropertyNames::kText` 项（两个数组保持等长、索引对齐，其余颜色键顺序不变；`colors` 组的 `scanGroup("text", PropertyNames::kText)` 保留，`colors.text` 仍写入显式颜色）。
   - 结果：顶层 `"text": "#FF0000"` / `"text": "red"` 作为内容只由 LayoutParser 设置，不再误采集为文字色；`colors.text` 显式色照常保护。
   - 其它直扫颜色键（background/border/text-shadow/gutter-*/current-line/selection）保持现状。
4. **`ThemeRuntime::replayExplicit`（`src/ThemeStyle.cpp:1017-1042`）——防御性跳过**：
   - 遍历到键 `PropertyNames::kTextContent`（`"text"`）且值为字符串时：先 `parseColorValue`，**仅当可解析为颜色**才走 `setColorProperty`（正常来自显式文字色）；否则 `continue`，**绝不调用 `setStringProperty("text", ...)`**。
   - 这样即便存在未来误写/外部注入/历史遗留的 `m_explicit["text"]` 内容串，也不会触发 `setText`；显式文字色 replay 与 `explicitValueMatches` 颜色比较逻辑不变。历史遗留的**形似颜色内容串（如 `"#FF0000"`）**无法与显式文字色在单键值表中区分，会按颜色回放而非文本；正常路径修复后不再产生此类项，属可接受的残余歧义。
   - 其余字符串显式值仍按原逻辑处理（`font`/`fontStyle`/`content-padding` 特分支与普通字符串回放）。
5. **控件/解析器无需逐类改动**：`CodeEditor`、`EditBox`、`TextArea`、`ComboBox`、`ProgressBar` 的 `setText`/`setStringProperty`/span 逻辑保持；修复后主题重应用不会再对它们回放文本内容；`inheritPass` 也因 `m_explicit` 不再含内容项而恢复父主题 `text-color` 继承。
6. **不改动公开契约，仅允许内部测试辅助**：`ThemeRuntime::m_explicit` 结构、`clearOverrides`、`explicitValueMatches` 主体逻辑、`LayoutParser` 的顶层 `text` 内容解析、`CodeEditor` 样式定义/span API、公开头（`release/include/PropertyNames.h`）与 C ABI/Binding 导出符号均不改。为 T8 可测试性，可在**内部头** `include/ThemeStyle.h`（随核心库编译，但不进入 `release/include`，不导出公开 C ABI/Binding 符号）为 `ThemeRuntime` 增加最小 C++ 测试辅助（如 `injectExplicitForTest(Control*, prop, json)` / `hasExplicitForTest(Control*, prop)`，或测试友元；二选一，仅供测试调用），用于注入历史遗留显式项并断言 `recordExplicitString("text", ...)` 未写入。

### 4.3 行为矩阵

| 操作 | 当前行为（缺陷） | 修复后行为 |
|---|---|---|
| 布局 `"text": "int main..."`（内容） | 正常设置文本；若内容恰似颜色可能误采显式色 | 正常设置文本；顶层 `text` 不再按颜色采集 |
| 布局 `"colors": { "text": "#FF0000" }` | 采集显式文字色 | 保持：采集显式文字色，主题重应用保留 |
| `SetString("text", content)` | 写入文本，并写 `m_explicit["text"]=content`（覆盖显式文字色） | 写入文本；不写 `m_explicit`；已有显式文字色保留；返回 1 |
| `SetColor("text", color)` / `SetStateColor("text", ...)` | 写显式文字色 | 不变（仍记录显式颜色，颜色回放正常） |
| `ApplyTheme` / `RefreshResponsiveTheme` / resize / `SetThemeVariant` / `classes` 变更 | 回放旧文本 → `setText` 清 span/光标/选区/缓存，可能回退用户编辑 | 主题视觉规则与显式颜色/数值/字体照常生效；**不回放文本**；文本/span/选区/光标/滚动/焦点不变；不触发 `text-changed`；不因文本回放重建行索引/不清后端文本缓存（主题改变字体/字号等则按既有布局/字体契约刷新） |
| `ClearThemeOverrides(ctl)` | 清除显式覆盖后重算；若曾记录 content 仍会回放 | 清除显式覆盖并按主题重算（显式文字色等按契约恢复主题值，允许视觉颜色变化）；不回放文本，文本/span/选区/光标/滚动/焦点保持（主题未改变字体/字号等布局属性时；若改变则按既有契约刷新），无 `text-changed` |
| 父控件主题 `text-color` 继承（子控件曾 `SetString("text", ...)`） | `m_explicit` 含 `"text"` 被 `inheritPass` 误判为子控件自有文字色，阻断/干扰继承 | 内容不写入 `m_explicit`，`inheritPass` 正常按父主题色继承；子显式 `SetColor("text")` 仍优先 |
| CodeEditor 用户键盘编辑后主题重应用 | 回退到上次 `SetString` 文本并清 span | 保留用户当前文本与已重提 span；光标/选区不变 |
| 程序化 `CodeEditor::setText(newText)` | 更新文本、光标置文末、清 span、重建索引、不触发 changed | 不变（显式程序化替换语义） |
| `code-editor` 主题规则 `text-color` 变化 | 主题色被旧文本回放打断，span 丢失 | 基础文字色随主题更新；span 保留并按样式定义/保存色绘制 |
| `EditBox`/`TextArea`/`ComboBox`/`ProgressBar` 内容 | 主题重应用回放旧文本（ProgressBar 还切 custom） | 保留当前文本/光标/选区/模式；主题视觉仍生效 |
| `content-padding`/`font`/`font-style` 等显式覆盖 | 主题重应用保留 | 保持（不在排除范围内） |

## 5. 兼容、风险与联调注意

1. **行为变更（预期修复）**：`SetString("text", ...)` 不再具有“主题重应用时恢复该文本”的副作用。主题显式覆盖语义应只覆盖视觉/主题属性；文本内容由宿主维护。若调用方曾依赖该副作用的旧文本恢复，应在业务侧重新 `SetString` 设置，而非依赖主题回放（无既有文档/测试约定依赖此副作用）。
2. **显式文字色恢复正确性**：修复后 `SetColor("text", ...)` 与 `SetString("text", ...)` 不再互相覆盖；`colors.text` 的显式覆盖在主题切换/响应式重算时继续保留（现有 CR20261102001 行为不变）。
3. **无公开接口变化**：无 C ABI/Binding/PropertyNames/schema/布局字段变化；核心 DLL 行为修复需随 release 同步，旧 DLL 仍带缺陷（版本锁步）；Binding 头无需变更。
4. **其它文本控件**：行为同步修复为“内容不随主题重应用回退”；不改变这些控件任何显式 API 行为或已有像素布局。ProgressBar 的文本模式不再因主题重应用被回放 `text` 误切到 custom。
5. **范围边界风险**：`caption`、`placeholder`、`items`、`selected-*` 等其它字符串属性仍沿用既有 `m_explicit` 记录/回放；本 CR 不扩大改动面，测试只校验本 CR 承诺的 `text` 内容通道及其它与主题视觉相关的显式属性不回归。若后续暴露同类问题，另立 CR。仅内部头 `include/ThemeStyle.h` 可增加不进入 release/include、不导出 C ABI/Binding 的 C++ 测试辅助（T8 用），公开头与发布 schema 不变。
6. **设计器临时规避兼容**：引擎修复后设计器现有 `PrepareThemeReapply()`/`ClearThemeOverrides(m_edit)` 调用仍安全但已不必要；由于 `ClearThemeOverrides` 会清除该控件全部显式覆盖（包括显式颜色/数值），设计器联调时应移除或缩窄该规避，并复验“不执行清理时 resize/ApplyTheme/RefreshResponsiveTheme 仍保留文本与 span”。引擎不修改设计器仓库。
7. **文档现状说明**：`docs/appendix/properties.html` 已注明 `text`“与颜色键 `kText` 同名字、按通道区分”（目前仅见于 ProgressBar `:365`）；该文件共 5 处 `kTextContent` 行，实际为 CodeEditor `:135`、ComboBox `:188`、EditBox `:231`、ProgressBar `:365`、TextArea `:492`（无 Dialog/ConfirmPopup 行），实施时除 ProgressBar 外需补齐其余 4 处控件行的同名通道/主题不回放说明。另发现既有文档/描述矛盾：`docs/controls/progressbar.html:60` 只列 `text` 为 Color/kText、缺 `kTextContent` 内容行；`docs/schema/declarative-ui.schema.json` ProgressBar `properties.text.description` 仍写“文本色（colors.text 别名）”，而源码 `ProgressBar.cpp:381-386`/`LayoutParser.cpp:2760-2763` 实际将其作为内容（自动切 custom）。本 CR 文档计划修正 `progressbar.html` 并澄清 `properties.html`；因设计器评审已确认不改 schema（键/结构/发布 schema 哈希），schema 该 description 的既有错误登记为后续文档清理项（如用户/设计器同意仅改描述文本，可随实施一并修正并重跑 schema/validator/strict 校验，不改变键/结构/校验语义）。现有 CodeEditor 5 张手册截图为静态默认/属性对比图，不受行为修复影响，无需重拍；实施后仅核对截图/布局仍可复现。
8. **性能**：每次 `replayExplicit` 对 `text` 内容项减少一次 setter 调用（且不再触发 CodeEditor 全量行索引/清理）；无新增数据结构或每帧开销。

## 6. 自动化测试与验收计划

### 6.1 新增专项测试

新增 `test/test_cr_theme_explicit_text.cpp`（注册 `test/CMakeLists.txt`），覆盖 C ABI + 核心内部断言（T8 通过内部头 `ThemeStyle.h` 的最小测试辅助注入历史显式项/查询 `m_explicit`，不进入 release/include 或导出符号）：

| 编号 | 场景 | 关键断言 |
|---|---|---|
| T1 | CodeEditor 内容 + span + 状态；依次 `ApplyTheme`（`code-editor` 规则改 background/text-color）、`SetThemeVariant`、`SetString("classes", ...)`、`ClearThemeOverrides(ctl)` | 文本、span 数/样式、选区、光标、滚动、焦点不变；`text-changed` 计数 0；只断言文本回放相关计数不变量（`layoutRebuildCount`/`styleSpanStored` 不因文本回放变化），不把主题正常视觉重绘/后端视觉缓存刷新当作回归；`ApplyTheme`/variant/classes 下基础文字色按主题规则更新，`ClearThemeOverrides` 允许视觉色按契约恢复主题值；token span 像素颜色保持（渲染捕获）；全程无文本回放 |
| T2 | `RefreshResponsiveTheme` + responsive media 切换 + `SetViewport`/窗口 resize dirty → `Update` 触发重算 | 同 T1 的文本状态与文本回放相关计数断言；媒体触发时视觉规则按预期应用，文本/span/选区/光标/滚动保持，无 `text-changed` |
| T3 | 用户编辑后主题重应用（先 `SetString("text","old")`，模拟键盘 `TextInput` 编辑为新文本并重新提交 span，再 `ApplyTheme`/resize） | 文本保持用户编辑值（不回退 "old"）；span 保留；光标/选区保持；无额外 `text-changed` |
| T4 | 布局 `"text": "#FF0000"` 与 `"text": "red"` 内容碰撞；带/不带显式 `colors.text` | 内容原样保留；顶层 `text` 不被采集为显式文字色（主题 `text-color` 可生效）；`colors.text` 显式时文字色保持显式值；主题重应用不清文本/span |
| T5 | 显式文字色保护：`SetColor("text", red)` + `SetString("text", content)` + `ApplyTheme(text-color=green)` | 文字色保持 red（显式优先）；content 保持且不回放；span 保留；`SetStateColor("text",...)` 同样不被内容写入覆盖 |
| T6 | 其它文本控件：EditBox、TextArea、可编辑 ComboBox、ProgressBar；各控件 `SetString("text", ...)` 后先改变状态使其能区分“修复前会失败”：EditBox/TextArea 移动光标并设选区；ComboBox 经 `TextInput` 编辑为新文本；ProgressBar 先 `SetString("text", ...)` 再 `SetEnum("text-mode", "percent")`（或改 `custom-text`） | 主题重应用/RefreshResponsive 后文本保留、EditBox/TextArea 光标/选区保留、ComboBox 编辑文本保留、ProgressBar 保持在 percent 模式且自定义文本/模式不被旧 `"text"` 拉回 `custom`；主题颜色仍生效（修复前旧代码回放会使这些断言失败） |
| T7 | 非文本显式字符串保护回归：`content-padding`、`font` 显式设置 + `ApplyTheme`（`font-style` 分支仅 Label 生效、保持既有逻辑，未在本 CR 测试范围） | 仍按显式优先保留/回放，未被误排除 |
| T8 | 记录门与防御性回放：C++ 内部测试通过内部头 `ThemeStyle.h` 的最小测试辅助（`injectExplicitForTest`/`hasExplicitForTest` 或测试友元；仅供测试调用，不进入 `release/include`、不导出公开 C ABI/Binding 符号）验证：①调用 `ThemeRuntime::recordExplicitString(ctl, "text", "stale")` 与 `recordExplicitString(ctl, "text", "#FF0000")` 后 `hasExplicitForTest(ctl,"text")==false`（形似颜色的内容也不得写入显式表）；②注入历史遗留非颜色 `text` 显式项（如 `"stale"`）后重应用，断言其被 `replayExplicit` 跳过 | 文本内容不写入显式表，不覆盖当前文本/不清 span；同键显式文字色（经 `recordExplicitColor`/`colors.text`）仍可正常回放；非颜色 `text` 显式项被 `replayExplicit` 跳过；形似颜色历史遗留项按 §4.2 残余歧义按颜色回放（不承诺识别为内容） |
| T9 | 程序化 `CodeEditor::setText` 契约回归 | 仍清 span/光标置文末/不触发 `text-changed`/保留样式定义表；与主题重应用路径区分明确 |
| T10 | Binding/C ABI 探针 | `Control::SetString(kTextContent, ...)` 后 `ApplyTheme`/`RefreshResponsiveTheme` 文本/显式文字色保持；`test_release_binding_probe` 增补该场景（并保留旧 DLL 缺符号安全） |
| T11 | 父主题 `text-color` 继承：父容器主题规则设置 `text-color`，子 EditBox/CodeEditor 执行 `SetString("text", content)`（无显式 `SetColor("text")`），应用/重应用主题 | 子文本保留且继承父主题文字色（修复前 `m_explicit` 含 `"text"` 被 `inheritPass` 误判 `textOwn` 而阻断继承）；子显式 `SetColor("text")` 时仍优先不继承 |

### 6.2 回归与发布验证

- 专项测试 **SDL3 / SFML / raylib × Debug / Release** 全通过（含像素断言；auto=5，窗口测试带 `timeout`）。
- 既有专项：`test_cr_code_editor`（161/161 保持）、`test_cr_theme`、`test_cr_theme_bool`、`test_cr_placeholder_color`、`test_cr_shadow_state`、`test_cr_embedded_*`、`test_cr_part_type_expansion`、`test_property_cabi`、`test_release_binding_probe` 全通过；全量 SDL3 Debug `testing_scripts/run_regression.sh` 0 FAILED（日志 `Temp/`）。
- 构建/发布：三后端 Debug/Release 构建零新增警告；`release/validator` strict 正例 PASS/负例 FAIL（schema 未变，作为回归项）；Release 核心 DLL 构建并同步 `release/` 与设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`），`check_release_headers.py --submodule-root` PASS（常量数不变）。
- 按 AGENTS.md 规则，实施完成后启动**独立的代码检视会话**只读检视本次源码、测试、schema/构建脚本、发布产物、同步更新的设计文档与用户手册（页面/截图/导航/索引）；如发现问题，修改完成后重新启动**新的独立会话**检视直至无问题，并留存结论、同步设计文档/requirements/history。

## 7. 用户手册与文档更新计划

| 文档 | 更新内容 |
|---|---|
| `docs/controls/code-editor.html` | 4.5.2 `text` 属性行 / 4.5.2.1 样式与文本变更说明补充：主题重应用（`ApplyTheme`/`RefreshResponsiveTheme`/resize/变体切换）不回放文本内容、不清空已提交 span/选区/光标；用户编辑后主题变化保留当前文本；程序化 `setText` 仍按契约清 span。提供使用现有 API 的可运行片段说明（`SetString` + `CodeEditorSetStyleSpans` + `RefreshResponsiveTheme`/`ApplyTheme`） |
| `docs/theme.html` | 5.8.12 兼容、诊断与限制（`docs/theme.html:303`；及必要时显式优先级注记）补充：主题显式覆盖只保存视觉/主题属性；`text` 内容（`SetString("text")`/`kTextContent`）属于控件状态，不参与显式采集与回放；`colors.text`/`SetColor("text")` 仍作为显式文字色受保护；`ClearThemeOverrides` 语义不变 |
| `docs/appendix/properties.html` | 该文件共 5 处 `text`（`kTextContent`）行，实际为 CodeEditor `:135`、ComboBox `:188`、EditBox `:231`、ProgressBar `:365`、TextArea `:492`（无 Dialog/ConfirmPopup 行）；ProgressBar `:365` 已有同名通道说明，其余 4 处补齐同名通道/“内容不随主题重应用回放”注记并统一措辞 |
| `docs/controls/progressbar.html` | 修正既有文档矛盾：属性表补充 `text`（`kTextContent`，String，内容直达并自动切 `text-mode=custom`）行，保留 `text`（`kText`，Color，文字颜色；颜色推荐 `colors.text`）行并说明同名双通道；示例保持现有 API 可运行 |
| `docs/schema/declarative-ui.schema.json`（后续清理项） | 既有 ProgressBar `properties.text.description` 仍写“文本色（colors.text 别名）”，与实现（内容通道）不符。因设计器评审已确认不改 schema（键/结构/发布 schema 哈希），本 CR 不改该文件，登记为后续文档清理项；如用户/设计器同意仅修描述文本，可随实施同步修正并重跑 `tools` 构建/ctest/strict 校验（无键/结构/校验语义变化），在交付记录注明 schema 哈希变化 |
| `design/CR20261224001_CodeEditor_Design.md` | 实施后升 v1.8：§4.2 文本变更/样式失效补充“主题重应用不是文本变更、不回放 `text`、不清 span”；§5.3 主题补充显式文字色与内容状态边界；§6.2 补主题重应用回归；§10 追加修复记录、§11 追加修订行 |
| `design/CR20261224002_ThemeExplicit_TextContent_Design.md` | 实施后补实现落点、测试/回归结果、发布哈希与检视结论，状态更新为已实施/待联调（按评审与实施进展） |
| `requirements/UICornerstone_配合修改清单_2026-12.md`、`design/guidelines/history.md`、`README.md` | 同步设计/实施/验证记录、测试清单；`design/API_Mapping_Table.md` 无需新增 API 映射（可在缺口/变更说明中注明 bug 修复）；发布说明/交付记录同步 |
| 截图/示例 | 无视觉外观变化，不新增/不重拍截图；现有 CodeEditor 截图与布局保持可复现；文档示例只使用现有 API/属性键，确保复制即可运行（C ABI、Binding、JSON 片段无新符号） |

## 8. 实施拆分与评审确认

### 8.1 实施步骤（评审通过后）

1. **代码修复**：`src/ThemeStyle.cpp` 的 `recordExplicitString` 排除 `kTextContent`、`captureExplicitFromJson` 移除顶层 `text` 直扫、`replayExplicit` 对非颜色 `text` 跳过；`src/UICornerstoneAPI.cpp` 按需补注释（不改公开接口）。
2. **测试**：新增 `test_cr_theme_explicit_text` 并注册 CMake；扩展 `test_release_binding_probe`；三后端 Debug/Release 与全量回归；必要像素/计数断言。
3. **文档/发布**：更新用户手册/附录/设计文档/README/history/requirements 镜像；三后端 Release DLL 同步 release/submodule；运行独立代码检视并闭环。
4. **设计器联调**：设计器接收新 DLL 后移除/缩窄 `CodeEditor`/`TextEditorDialog` 正文 `text-content` 临时清理路径并复验 resize/主题重载/JSON/C++ 编辑器着色与 `auto=2`；`CodeEditor::Tick` 关闭按钮恢复保留、不属本 CR。

### 8.2 评审确认结果（设计器 2026-12-25 通过，无阻塞项；仍待用户确认）

设计器只读评审 `Temp/CR20261224002_设计器评审意见.md` 确认 v1.0 根因、方案 A 与 5 项待确认事项全部通过，无阻塞项（设计器确认后续仅吸收非阻塞澄清、无需再次设计评审）：

1. **修复范围**：仅治理 `kTextContent`（`"text"` 内容通道），不扩展到 `caption`/`placeholder`/`items`/`selected-*` 等其他字符串属性。
2. **回放防御**：`recordExplicitString` 集中排除 + `captureExplicitFromJson` 移除顶层 `text` 直扫 + `replayExplicit` 对 `"text"` 仅颜色可回放、非颜色内容跳过；不改公开 ABI/schema/`setText` 契约。
3. **`CodeEditor::setText` 契约**：保持程序化替换语义（清 span、光标置文末、不触发 `text-changed`），不增加“同值保留 span”捷径；主题重应用不再调用它。
4. **设计器临时规避**：引擎交付后设计器移除/缩窄正文 `text-content` 清理路径并复验；`CodeEditor::Tick` 关闭按钮恢复保留、不属本 CR。
5. **文档范围**：同步更新 `docs/controls/code-editor.html`、`docs/theme.html`、`docs/appendix/properties.html` 及 CR20261224001 设计交叉引用；无视觉变化，不新增/重拍截图。

设计器非阻塞建议已吸收进 v1.1：`recordExplicitString` 精确比较 `strcmp` 并加注释；`captureExplicitFromJson` 的 `direct[]`/`directProp[]` 删除 `text` 时保持等长对齐；T8 增加 `recordExplicitString("text", "#FF0000")` 被拦截断言并限定注入辅助仅 C++ 内部可见；T1/T2 仅断言文本回放相关计数不变量，避免把正常视觉刷新误判为回归；实施后按 AGENTS.md 启动独立代码检视会话，范围覆盖源码/测试/schema/构建脚本/发布产物/设计文档/用户手册页面/截图/导航与索引。

上述为 v1.0–v1.6 阶段记录；用户 2026-12-25 已确认实施（见 §10）。独立文档检视已按 AGENTS.md 完成五轮闭环：第一轮 v1.1 通过（无阻塞）；第二轮 v1.2 发现 1 项阻塞并修正至 v1.3；第三轮 v1.3 发现 1 项阻塞（requirements 镜像结构）并修正至 v1.4；第四轮 v1.4 通过（无阻塞项）；v1.5 同步摘要/措辞；第五轮 v1.5 通过（无阻塞项）。

### 8.3 独立文档检视记录（2026-12-25）

- **第一轮（独立只读文档检视会话，基于 v1.1）**：**通过（无阻塞项）**。结论：核心根因、方案 A、行为矩阵、风险和文档/测试计划成立，可作为待用户确认的评审稿；5 项非阻塞建议已吸收至 v1.2（其中 `properties.html` 行号映射在第二轮发现错误并于 v1.3 修正）：
  1. 明确 T8 注入/查询机制：仅在内部头 `include/ThemeStyle.h` 提供最小 C++ 测试辅助（随核心库编译，仅供测试调用、不进入 `release/include`、不导出公开 C ABI/Binding 符号），并记录形似颜色历史遗留项的残余歧义；
  2. T6 明确各控件先改变状态（光标/选区、TextInput 编辑、ProgressBar 切 `percent`/`custom-text`）确保修复前会失败、修复后通过；
  3. T1/T2 补 `ClearThemeOverrides`/`SetThemeVariant`/`classes` 触发源；§2.2/§4.3 补 `inheritPass` 误阻断父主题 `text-color` 继承的后果并新增 T11；后端缓存断言限定主题未改字体/字号；
  4. 文档计划补 `docs/controls/progressbar.html` 通道/内容行；`docs/schema/declarative-ui.schema.json` ProgressBar `text` 描述矛盾登记为后续清理项（若同意可仅改 description）；
  5. 精确化 `TextArea`/`ComboBox`/`ProgressBar` 覆写关系与源码行号、状态行、设计器规避措辞、行为矩阵缓存限定。
- **第二轮（新的独立只读文档检视会话，基于 v1.2）**：**不通过（1 项阻塞）**：§7 `properties.html` 行号/控件归属写错（实际 5 处为 CodeEditor `:135`、ComboBox `:188`、EditBox `:231`、ProgressBar `:365`、TextArea `:492`，无 Dialog/ConfirmPopup 行）。已修正至 v1.3，并同步吸收非阻塞建议：状态措辞澄清（设计器评审对象为 v1.0，后续仅吸收非阻塞澄清无需再次评审）、源码行号范围统一（`4237-4251`/`818-915`）、CR20261224001 交叉引用改为 §10 修复记录 + §11 修订行、行为矩阵 `ClearThemeOverrides` 行补字体/字号前提、内部测试辅助措辞明确为“随核心库编译、仅供测试调用、不进入 release/include、不导出公开 ABI/符号”。
- **第三轮（新的独立只读文档检视会话，基于 v1.3）**：**不通过（1 项阻塞）**：主设计文档 v1.3 技术内容、第二轮阻塞修正、5 项非阻塞建议及状态均成立；唯一阻塞为 requirements 镜像 CR20261224002 在 v1.3 同步时误将第二轮修订记录插到第一个 `### CR状态`/`#### 设计器：closed` 之后，造成 CR状态区子标题错位、`### CR状态` 与 `#### 设计器：closed` 重复。已修复 requirements 结构（删除重复的第一处 `### CR状态` 与重复的 `#### 设计器：closed`，第二轮记录移回 `### CR状态` 之前，保留唯一最终 CR状态区）；并按非阻塞建议将 §7 `docs/theme.html` 章节名精确为“5.8.12 兼容、诊断与限制”（`docs/theme.html:303`）。
- **第四轮（新的独立只读文档检视会话，基于 v1.4）**：**通过（无阻塞项）**。核实 requirements 镜像 CR20261224002 结构唯一、顺序正确（六条修订记录→唯一 `### CR状态`→唯一设计器 closed/引擎 open），主文档 v1.4 与 requirements/history 一致，源码事实与前几轮修正未回退；2 项非阻塞建议：①§8.2 末段摘要补第三轮进展（已同步至 v1.5）；②requirements 第一轮记录中 `properties.html`“5 处补注”措辞改为“5 处核对、其余 4 处补注”（已同步）。v1.5 仅文字摘要/镜像措辞同步，待新一轮独立复审确认。
- **第五轮（新的独立只读文档检视会话，基于 v1.5）**：**通过（无阻塞项）**。核实 v1.5 两项同步（§8.2 摘要补全、requirements 第一轮“5 处核对、其余 4 处补注”措辞）到位；requirements CR20261224002 区段结构唯一（7 条修订记录 → 唯一 `### CR状态` → 设计器 closed/引擎 open），主文档/requirements/history 一致，源码事实与前轮修正未回退，修复尚未实施、状态正确；2 项非阻塞措辞观察（第四轮记录“六条”为复审 v1.4 时点；§8.2 可补“并补检视记录”）不影响结论。v1.6 仅补第五轮检视闭环结论记录。
- 独立文档检视五轮闭环完成（第五轮通过无阻塞）；按 `AGENTS.md` 规则每轮结论已同步设计文档/requirements/history。设计待用户确认后实施。

### 8.4 设计器增量复核记录（2026-12-25）

设计器只读复核设计稿 v1.6 及五轮独立文档检视闭环记录，结论：**增量复核通过（无阻塞项）**（记录见 `Temp/CR20261224002_设计器评审意见.md` §6 及设计器镜像清单）：

- **方案一致性**：v1.1–v1.5 仅吸收设计器非阻塞建议与独立文档检视意见，方案 A 核心未变——`recordExplicitString` 排除 `kTextContent`、`captureExplicitFromJson` 移除顶层 `text` 直扫且 `direct[]`/`directProp[]` 等长对齐、`replayExplicit` 对非颜色 `text` 跳过；不改公开 C ABI/Binding/PropertyNames/schema 与 `CodeEditor::setText` 契约。
- **文档与镜像**：确认 requirements 镜像 CR20261224002 区段 `### CR状态`、`#### 设计器：closed`、`#### 引擎：open` 各仅 1 处、结构唯一；`design/guidelines/history.md` 与设计稿 v1.6 闭环记录一致；已核实 `docs/appendix/properties.html` 5 处行号与 `docs/controls/progressbar.html` 既有描述矛盾；schema ProgressBar `text` 描述不一致仍按 v1.6 登记为后续清理项，本 CR 不改 schema。
- **实施状态**：截至 v1.6 确实未改源码/测试/schema/release；`release/UICornerstone.dll` 仍为 `cb79b602…` 且与子模块一致。
- 设计器侧对 v1.6 无异议，可按方案 A 进入实施（**仍待用户确认**）。v1.7 仅补本复核记录，不改变设计内容或实施状态。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-25 | 初稿（待设计器与用户评审，未实施）：分析 CR20261224002 根因（`kText`/`kTextContent` 共用 `"text"`、SetString 记录显式内容、主题重应用 replay 触发 setText 清 span/回退文本）、比较 A/B/C/D 方案，采用“内容不进入主题显式覆盖 + capture/replay 防御”方案；明确行为矩阵、兼容/风险、专项/三后端/全量测试计划、文档与截图计划、实施步骤与 5 项待确认事项 |
| v1.1 | 2026-12-25 | 设计器对 v1.0 评审通过（无阻塞项）；吸收 4 项非阻塞澄清：`recordExplicitString` 精确比较并注释、`direct[]`/`directProp[]` 等长对齐、T8 补形似颜色内容拦截断言且仅 C++ 内部注入、T1/T2 计数断言限定文本回放不变量；文档计划/独立检视范围按 AGENTS 与设计器确认更新；5 项待确认均关闭，后续非阻塞澄清无需再次设计评审，仍待用户确认实施 |
| v1.2 | 2026-12-25 | 第一轮独立文档检视通过（无阻塞）后吸收 5 项非阻塞建议：内部测试辅助落点与残余歧义说明、T6 各控件前置状态确保修复前可失败、T1/T2 补 ClearThemeOverrides/SetThemeVariant/classes 与缓存断言限定、`inheritPass` 父主题继承后果与 T11、`progressbar.html` 文档修正及 schema description 后续清理登记、源码事实/行号/状态行/规避措辞精确化（其中 `properties.html` 行号映射错误在第二轮被发现，已于 v1.3 修正）；待独立复审与用户确认 |
| v1.3 | 2026-12-25 | 第二轮独立文档检视发现 1 项阻塞（§7 `properties.html` 行号/控件归属错误）并修正：CodeEditor `:135`、ComboBox `:188`、EditBox `:231`、ProgressBar `:365`、TextArea `:492`（无 Dialog/ConfirmPopup 行；其余 4 处补注）；同步吸收非阻塞建议：状态措辞明确设计器评审对象为 v1.0、源码行号范围统一（`4237-4251`/`818-915`）、CR20261224001 交叉引用精确为 §10 修复记录 + §11 修订行、行为矩阵 `ClearThemeOverrides` 补字体/字号前提、内部测试辅助措辞明确“随核心库编译、仅供测试调用、不进入 release/include、不导出公开 ABI/符号”；待新一轮独立复审与用户确认 |
| v1.4 | 2026-12-25 | 第三轮独立文档检视发现 1 项阻塞（requirements 镜像 CR20261224002 的 CR状态区/修订记录重复错位）并已修复：删除重复 `### CR状态` 与 `#### 设计器：closed`，第二轮记录移回唯一 CR状态区之前；同步按非阻塞建议将 §7 `docs/theme.html` 章节名精确为“5.8.12 兼容、诊断与限制”（`:303`），§8.3/requirements/history 补第三轮记录；待新一轮独立复审与用户确认 |
| v1.5 | 2026-12-25 | 第四轮独立文档检视（v1.4）通过（无阻塞项）；按 2 项非阻塞建议同步 §8.2 复审摘要（补第三轮进展至 v1.4 通过）与 requirements 第一轮记录措辞为“`properties.html` 5 处核对、其余 4 处补注”；§8.3 补第四轮记录；待新一轮独立复审确认与用户确认 |
| v1.6 | 2026-12-25 | 第五轮独立文档检视（v1.5）通过（无阻塞项），独立文档检视五轮闭环完成；2 项非阻塞措辞观察不影响结论，v1.6 仅补第五轮闭环记录并更新状态为待用户确认实施；未实施 |
| v1.7 | 2026-12-25 | 设计器只读复核 v1.6 及五轮独立文档检视闭环记录，结论增量复核通过（无阻塞项）：方案 A 核心未变、requirements/history 一致、properties/progressbar 矛盾核实、schema 后续清理登记、未改源码/测试/schema/release、DLL 仍 cb79b602…；可按方案 A 实施（仍待用户确认）；§8.4 仅补复核记录 |
| v1.8 | 2026-12-25 | 按方案 A 实施 CR20261224002（ThemeStyle 记录门/capture/replay 防御 + 内部测试辅助），新增 `test_cr_theme_explicit_text` 三后端 Debug/Release **107/107**、`test_release_binding_probe` 增补 45/45；发布 Release DLL SHA256 `53e68bd0…` 并同步 `release/`/submodule（287 文件零差异、headers PASS 801、tools ctest 73/73、strict 正/负例）；用户手册/README 更新；全量回归与独立代码检视待收尾 |
| v1.9 | 2026-12-25 | 第一轮独立代码检视（v1.8）通过（无阻塞项）；吸收非阻塞建议：手册 Binding 示例改用 `kTextContent`、C ABI 示例补 `onTextChanged` 定义、`ClearThemeOverrides` 补字体/字号前提、T7 设计描述对齐实际测试、状态/历史措辞更新；同步 release/docs 与 submodule；待第二轮独立代码检视复检 |
| v1.10 | 2026-12-25 | 第二轮独立代码检视（v1.9）通过（无阻塞项），7 项非阻塞建议落实核对通过；修正 requirements v1.8 标题过期措辞；基线 textarea 示例常量登记后续清理；CR20261224002 设计器项 closed（临时规避待复验）/引擎项 closed（实施/测试/发布/全量回归/独立检视两轮闭环完成）；未提交/推送 |
| v1.11 | 2026-12-25 | 设计器引擎代码/文档检视通过（无阻塞项），新 DLL 接入并移除正文 text-content 临时规避：codeeditor_probe/auto=2 Debug+Release 1290/0、auto=1/3/4/5/6 通过、codesyntax 57/0、main_layout strict PASS；设计器独立检视通过；CR20261224002 双方 closed 闭环完成；记录设计器残余非阻塞观察为后续事项 |

## 10. 实施与验证记录（2026-12-25，v1.8）

### 10.1 代码实施落点

- `src/ThemeStyle.cpp`：
  - `recordExplicitString` 精确 `strcmp(prop, PropertyNames::kTextContent) == 0` 排除文本内容（集中门，覆盖 C ABI/Binding/EmbeddedConfig 等全部来源）；`recordExplicitColor` 保留显式文字色。
  - `captureExplicitFromJson` 的 `direct[]`/`directProp[]` 同步移除顶层 `text`（等长对齐；`colors.text` 扫描保留）。
  - `replayExplicit` 对 `"text"` 字符串先 `parseColorValue`，仅颜色串按显式文字色回放、非颜色内容 `continue` 跳过（历史遗留内容项防御）。
- `include/ThemeStyle.h`：新增仅内部 C++ 测试辅助 `injectExplicitForTest`/`hasExplicitForTest`（不进入 `release/include`，不导出公开 C ABI/Binding 符号）。
- 未改动公开 C ABI/Binding/PropertyNames/schema、`CodeEditor::setText` 契约、控件/布局解析器与 `ClearThemeOverrides` 语义。

### 10.2 测试与验证

- 新增 `test/test_cr_theme_explicit_text.cpp`（注册 `test/CMakeLists.txt`）覆盖 T1–T11，共 **107** 项断言：三后端 **SDL3 / SFML / raylib × Debug / Release 全部 107/107**。
- `test_release_binding_probe` 增补 CR20261224002 场景（SetString 不覆盖显式文字色 + ApplyTheme/RefreshResponsiveTheme 内容保留）：Debug/Release **45/45**。
- 既有专项：`test_cr_code_editor` **161/161**、`test_cr_theme`、`test_cr_theme_bool`（16/16）通过；全量 SDL3 Debug 回归（`bash testing_scripts/run_regression.sh`，日志 `Temp/regression_cr24002.log`）**119 OK / 0 FAILED**（含新增 `test_cr_theme_explicit_text` pass=107）。
- Release 发布：`build_scripts/make_release.bat` 重建三后端 Release DLL + tools；`release/UICornerstone.dll` SHA256 `53e68bd0532b509efac210310e14e570d30f651e9a197fb484e3d8b6efc11048`；`release/` → 设计器 `subModules/UICornerstone/` `/MIR` 同步（保留 `.git`/`LICENSE`/`README.md`），`release/` 与 submodule 287 个发布文件逐一 SHA256 零差异；`check_release_headers.py --submodule-root` PASS（801 常量）；`build/tools` ctest **73/73**；`release/tools/validate_layout.exe` strict 正例 `layouts/cr_code_editor.json` PASS、负例 `tools/tests/bad_code_editor_word_wrap.json` 正确 FAIL。
- 文档：`docs/controls/code-editor.html`、`docs/theme.html`、`docs/appendix/properties.html`（5 处 `kTextContent` 行）、`docs/controls/progressbar.html`（补 `text` 内容行/通道说明）、`docs/appendix/declarative-syntax.html`、`README.md` 已同步；`docs/`（181 文件）已镜像到 `release/docs/` 与 submodule docs；无视觉变化，未重拍截图；schema ProgressBar `text.description` 既有矛盾仍登记后续清理，本 CR 未改 schema。
- 独立代码检视：第一轮通过（无阻塞项），非阻塞建议处理记录见 §10.3；修改后待新一轮独立代码检视复检。

### 10.3 独立代码检视第一轮（2026-12-25）

- 按 `AGENTS.md` 规则启动独立只读代码检视会话，检视源码、测试、schema/构建脚本、发布产物、设计文档与用户手册：**通过（无阻塞项）**；确认方案 A 正确最小、无 ABI 泄漏、测试覆盖有效（T4/T6/T11 修复前可失败）、发布/镜像/回归/状态证据一致。
- 非阻塞建议处理（本 CR 直接相关项已修复并同步 release/docs 与 submodule）：
  1. `docs/controls/code-editor.html` Binding 示例与 `docs/appendix/binding.html` 将 `kText` 改为 `kTextContent`；`docs/controls/code-editor.html` C ABI 示例补充 `onTextChanged` 空实现使片段自包含；
  2. `docs/controls/code-editor.html` 的 `ClearThemeOverrides` 语义补充“主题未改变字体/字号等布局属性时；若改变则按既有契约刷新”限定；
  3. T7 设计描述对齐实际覆盖：`content-padding`/`font`（`font-style` 分支仅 Label 生效、保持既有逻辑，不在本 CR 测试范围）；
  4. 设计状态/§8.2 历史措辞更新；基线遗留项（其余布局 `shotTitle` 旧编号、`textarea.html`/`properties.html` 既有交叉引用编号、`Temp/submodule_sync` 日志为空）记录为后续清理/已用独立 diff 佐证，不改本 CR 范围。
- 按规则修改后启动新的独立代码检视会话复检：**第二轮复检通过（无阻塞项）**；详见 §10.4。

### 10.4 独立代码检视第二轮通过与 CR 收尾（2026-12-25）

- **第二轮独立只读代码检视（基于 v1.9）**：**通过（无阻塞项）**。确认上一轮 7 项非阻塞建议落实核对全部通过（手册 `kTextContent` 示例、C ABI 示例自包含、`ClearThemeOverrides` 限定、T7 描述对齐、状态/历史更新、docs/release/submodule 同步、设计/requirements/history 一致）；源码/测试未回退，release DLL SHA256 `53e68bd0532b509efac210310e14e570d30f651e9a197fb484e3d8b6efc11048` 与 submodule 一致，回归证据 119 OK/0 FAILED，无 ABI 泄漏/越界修改/提前 closed。
- 非阻塞收尾：修正 requirements 中 v1.8 实施记录标题（去掉过期“待全量回归”）；基线遗留 `docs/controls/textarea.html:112` 的 `kText`→`kTextContent` 示例常量登记为后续文档清理项（不属本 CR 改动面）；空同步日志已由两轮独立哈希/diff 比对佐证。
- 最终状态：设计器项 **closed**（临时规避；待设计器使用新 DLL 复验并移除/缩窄规避）；引擎项 **closed**（方案 A 实施、三后端 107/107、binding probe 45/45、全量回归 119 OK/0 FAILED、发布同步与两轮独立代码检视闭环）。未提交/推送。

### 10.5 设计器最终复验通过与 CR 闭环完成（2026-12-25，v1.11）

- 设计器引擎代码与文档检视：**通过（无阻塞项）**（记录 `Temp/CR20261224002_引擎代码检视意见.md`）：核对 `recordExplicitString`/`captureExplicitFromJson`/`replayExplicit` 实现、内部测试辅助不进入发布头/不导出公开符号；独立复跑三后端 Debug/Release `test_cr_theme_explicit_text` 107/107、`test_release_binding_probe` 45/45、`test_cr_code_editor` 161/161；全量回归 119 OK/0 FAILED、tools ctest 73/73、strict 正/负例符合预期；新 `UICornerstone.dll` `53e68bd0…` 在 release/submodule 一致（287 文件）；`docs/`/`release/docs/`/submodule docs 各 181 文件一致；headers PASS（801）；schema 与 PropertyNames.h 未改动；用户手册页面已更新、截图无变化。
- 设计器侧任务完成并移除临时规避（设计器仓，只读确认）：新 DLL `53e68bd0532b509efac210310e14e570d30f651e9a197fb484e3d8b6efc11048` 已同步 `subModules/UICornerstone/` 与 `build/sdl3/{Debug,Release}`；删除 `PrepareForThemeReapply`/`PrepareThemeReapply`、`m_themeExplicitDirty`/`m_bodyThemeExplicitDirty` 及 App resize/主题重载/auto=2/probe 中对应清理调用；保留初始化 `ClearThemeOverrides` 与 `CodeEditor::Tick` 关闭按钮无边框恢复。
- 设计器复验结果：Debug/Release 构建零警告；`Temp/codeeditor_probe` 在无清理情况下初始高亮/主题重应用/真实 `SetWindowSize`/二次 resize/关闭按钮恢复全部 PASS（fail=0）；`auto=2` Debug/Release **1290/0**；`auto=1/3/4/5/6` Debug/Release 全部通过（DROP-OK、REPORT-OK、66/0、19/0、47/0）；`Temp/codesyntax_probe` 57/0；`validate_layout --strict layouts/main_layout.json` PASS；设计器文档设计 21 v1.15、design/05 v3.193、control-testing.md §29.8、history.md #700、CR20261224002 报告及月度清单已同步。
- 设计器独立只读检视会话复核：**通过（无阻塞项）**，确认源码/测试日志/设计文档/月度清单/发布物与子模块一致；残余非阻塞观察（不属于本 CR 引擎改动）：设计器手册 `docs/10-events.html` Tooltip 回调截图仍旧纯文本样式、设计器根 `release/` 发布包未重建（本次仅同步子模块与 build Debug/Release）、引擎基线遗留清理项（ProgressBar schema `text.description`、`textarea.html` 旧 `kText` 示例）及子模块脏状态——登记后续处理，不影响本 CR 验收。
- CR20261224002 设计器项 **closed（最终复验通过、临时规避已移除）**、引擎项 **closed**，双方闭环完成/满足归档门禁；未提交/推送。
