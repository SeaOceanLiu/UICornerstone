# CR20261215001 设计：叶 part 类型扩展（11 类直接子控件）

> 类型：requirement
> 状态：**已实施并验证（part expansion 27/27、全量 109 OK、validator 65/65、Release 已交付；设计器检视补丁已纳入）**
> 基线/交付：DLL `91d4347f…`、validator `7bd718b2…`、part-types `822f875a…`
> 关联：CR20261214004；设计器 `Temp/UICornerstone_配合修改清单_2026-12.md`

## 1. 目标与非目标

目标：在 CR20261214004 注册表机制上，开放 11 类模板**直接子控件**作为叶 part：

`check-box`、`edit-box`、`image`、`animation`、`shape`、`slider`、`numeric-up-down`、`combo-box`、`text-area`、`progress-bar`、`color-picker`。

非目标：

- 模板根仍仅 `panel` / `$root`；不开放新根类型；
- 不开放跨层/孙级目标；
- 组件目标 part 的 `{parts}` 语义不变；
- 对象/数组结构字段（items/range/tick/track/thumb/points/primitives/presets/presetLayout）首版不纳入；
- 不修改既有 label/button/panel 语义。

## 2. 现状分析

- `PartTypeRegistry` 已由 `docs/schema/part-types.json` 构建期注入，validator 运行时读取同一表；当前表只有 `label`/`button`/`panel`。
- 引擎仍有两处类型白名单：
  - `LayoutParser::applyComponentParts` 内局部 `expectedType` 只识别 Label/Button/Panel；
  - `EmbeddedConfig::schemaMatches` 同样只识别 label/button/panel。
- `EmbeddedConfig::applyObject`：
  - 已有 `rect`/`colors`/`font`/`shadow`/`box-shadow` 对象分支；
  - 顶层颜色字段落入 `applyScalar`，字符串分支走 `setStringProperty` 而不是 `setColorProperty`，因此 `check-color`、`fill`/`stroke`、`progress`、`closed-text-color` 等无法写入；
  - `applyColors` 目前固定 4 组 × 4 态，不接受 `colors-input`（text 仅 normal、bg/border 3 态）、`colors-3state`、`colors-3full` 的组/态限制。
- validator 的 `validateEmbeddedPart` 只做字段白名单/已有对象分支校验；颜色组/态仍是固定 4 组 4 态；枚举/顶层颜色字段未走注册表 `typeRef`/`enum`。
- `EmbeddedConfig` 的 `propertyMap` 仅来自 part 描述符，注册表无默认 aliases（如 `closed-text-color → closed-text`）。

## 3. 契约设计

### 3.1 注册表表项扩展（version 2，向后兼容）

在 `part-types.json` 增加可选字段，表 schema 同步：

```json
{
  "schema": "color-picker",
  "controlType": "ColorPicker",
  "root": false,
  "child": true,
  "propertyMap": true,
  "fields": [
    { "path": "color", "type": "string" },
    { "path": "closed-font-size", "type": "integer" },
    { "path": "closed-text-color", "typeRef": "#/$defs/color", "runtimeKey": "closed-text" },
    { "path": "popup-bg", "typeRef": "#/$defs/color" },
    { "path": "colors", "typeRef": "#/$defs/colors-full" },
    { "path": "alignment", "typeRef": "#/$defs/align9" }
  ]
}
```

- `controlType`：引擎 `ControlType` 枚举名；`PartTypeRegistry` 提供 `controlTypeForSchema()`，`applyComponentParts` 与 `schemaMatches` 共用，消除三处硬编码。
- `type` 标量扩展 `integer`、`char`（另含 string/number/boolean/color）。
- `typeRef` 支持 `color`、`colors-full`、`colors-input`、`colors-3state`、`colors-3full`、`font-spec`、`shadow`、`box-shadow`、`align9`。
- `runtimeKey`：JSON 字段名与运行时属性键不同时的默认映射；part 描述符 `propertyMap` 仍可覆盖。
- `applyOrder`：可选整数；同一 part 字段的应用顺序（小值先应用，缺省 0）。用于 `check-state` / ProgressBar `text-mode` 等需最终生效的字段。
- `enum`：内联枚举值列表（不依赖 `$defs`）；引擎/validator/设计器共用；如 `check-state`、`style`、`text-mode`、`scale-type`、`shape`。
- `version` 升为 2；**不保留旧版消费分支**：引擎/validator/设计器/用户手册同批交付。既有 label/button/panel 布局语义保持不变；新增类型/字段/元数据按本表解释。
- 表自检强制：`version == 2`；`controlType` 必须已知且不重复；字段 `type`/`typeRef`/`enum` 三者必须且只能有其一；`part-types.schema.json` 同步。

### 3.2 colors typeRef 的组/态语义

引擎新增 `ColorSetSpec`（由 typeRef 选择）：

| typeRef | groups / states |
|---|---|
| `colors-full` | background/border/text/text-shadow × normal/hover/pressed/disabled |
| `colors-input` | background/border × normal/hover/disabled；text × normal |
| `colors-3state` | background/border × normal/hover/disabled |
| `colors-3full` | background/border/text/text-shadow × normal/hover/disabled |
| `colors-bg` | background × normal/hover/pressed/disabled（如后续需要） |

- `applyColors` 接收 `ColorSetSpec`，只写允许的组/态；未 include 的叶子路径跳过。
- validator 从 schema `$defs` 解析同一组/态（`colors-input` 等），拒绝非法组/态；引擎 `PartTypeRegistry::selfCheck` 校验 typeRef 存在。
- 设计器由 schema/typeRef 生成颜色行与状态折叠。

### 3.3 顶层颜色字段

`applyObject` 根据注册表字段 `typeRef == "#/$defs/color"`：

1. `parseColorValue` 解析 string 或 `{r,g,b,a}`；
2. 用 `runtimeKey`（缺省为 path）调用 `setColorProperty`；
3. 成功则 `recordColor` 记录主题显式值；
4. 类型/颜色非法：`warnOnce` 并跳过该字段。

覆盖字段包括：
- `check-box`: `check-color`、`box-border-color`、`cross-color`、`indeterminate-color`；
- `shape`: `fill`、`stroke`；
- `slider`: `border`/`color`/`fill`/`hover` 等（映射见 §4 与开放问题）；
- `progress-bar`: `background`、`progress`；
- `color-picker`: `closed-text-color`（runtimeKey `closed-text`）、`popup-bg`。

### 3.4 其他字段 applier

- `typeRef == font-spec` → 现有 `applyFont`；`shadow` → `applyShadow`；`box-shadow` → `applyBoxShadow`。
- `typeRef == align9` 或带 `enum` 的字符串 → `applyScalar`（`setEnumProperty`），仍记录 `recordString`。
- 普通 scalar → `applyScalar`，写入键为 `runtimeKey` 或 part `propertyMap` 覆盖值。
- 字符串加载型字段（**已确认纳入首版**）：
  - `image` / `image-resource`：走现有 `setStringProperty`（`Actor::loadFromFile`/`loadFromResource`）；**同一 part 值同时含 `image` 与 `image-resource` 时 validator Error，运行期在任何字段写入前整 part 预检并 warn+skip**（不是部分写入后再报错）；加载失败按 `applyScalar` 返回/Warning，不崩溃。
  - `animation.path`：走现有 `LuotiAni::setStringProperty("path")`（内部 `loadFromFile` + `prepare`，异常已捕获并保留失败返回）；运行期重放会重新加载；路径空/非法 warn+skip。
- 所有字段仍先经 part 描述符 `include/exclude` 与统一注册表 allowlist；未知 schema/字段运行期 warn+skip，与 validator 同口径。
- 主题显式记录使用**最终写入键**（descriptor propertyMap → 表 runtimeKey → path），不是原始 JSON 路径。

### 3.5 冲突字段的应用顺序

- CheckBox：`checked` 先应用，`check-state` 最后应用（显式 check-state 优先）；若两者同时出现，validator 报 Error，运行期仍按 check-state 优先以免部分写入覆盖。
- ProgressBar：`text` / `custom-text` 先应用，`text-mode` 最后应用；显式 `text-mode` 优先；`custom-text` 内容优先于 `text`。validator 允许三者并存但按此优先级执行。
- 默认字段按 `applyOrder`/JSON 路径稳定应用；不依赖 nlohmann 对象键序。

### 3.6 password-char 语义

- 表字段 `edit-box.password-char` 使用 `type:"char"`。
- 空串 → 重置默认密码字符 `*`；
- 恰好 1 个 ASCII/单字节字符 → `setPasswordChar(char)`（经 `setIntProperty("password-char")` 或专用分支）；
- 多字符/多字节/非单字节 → validator Error；运行期 warn+skip，不部分写入；
- 读取仍按现有 `getIntProperty("password-char")` 返回字符码；文档说明该字段不是普通字符串。

## 4. 首批字段矩阵（建议）

> 标 * 为可选/待确认；对象/数组字段明确排除。

| schema (controlType) | 建议字段 |
|---|---|
| `check-box` (`CheckBox`) | caption、colors(`colors-full`)、font、font-size、border-visible、shadow、checked、tri-state、check-state(enum)、check-color、box-border-color、cross-color、indeterminate-color；style(enum)、layout(enum)、vertical-align(enum)、size-ratio(number)（**已确认纳入首版**） |
| `edit-box` (`EditBox`) | text、placeholder、read-only、password-mode、password-char(`char`；空串重置 `*`，多字节/多字符 validator Error)、alignment(`align9`)、colors(`colors-input`)、font、font-size、border-visible |
| `image` (`Image`/Actor) | image、image-resource、alpha(integer)、scale-type(enum)、match-parent-rect(bool)、colors(`colors-3state`)、border-visible |
| `animation` (`Animation`/LuotiAni) | path、playing(bool)、colors(`colors-3state`)、border-visible |
| `shape` (`Shape`) | shape(enum)、fill(color)、stroke(color)、line-width(number)、radius(number)、ring-width(number)、clip(bool)、colors(`colors-3state`)、border-visible；排除 points/primitives |
| `slider` (`Slider`) | value、step、interval(runtimeKey=`tick-interval`)、length(runtimeKey=`tick-length`)、thickness(runtimeKey=`track-thickness`)、size(runtimeKey=`label-font-size`)、thumb-shape(enum `square/circle`)、reverse(bool)、style(enum)、show-value-label(bool)、label-format(string)、label-gap(number)、colors(`colors-full`)、font、font-size、border-visible、shadow；颜色字段**使用运行时字段**：`border`、`track`、`track-fill`、`thumb`、`thumb-border`、`thumb-hover`、`tick`、`label`（均为 color）；排除 range/tick/track/thumb 对象结构 |
| `numeric-up-down` (`NumericUpDown`) | value、step、page-step、decimals(integer)、button-width(number)、placeholder、read-only、colors(`colors-input`)、font、font-size、border-visible；排除 range |
| `combo-box` (`ComboBox`) | text、editable、placeholder、selected-index(integer)、arrow-width、item-height、max-visible-items(integer)、cycle-enabled、alignment(`align9`)、colors(`colors-input`)、font、font-size、border-visible；排除 items |
| `text-area` (`TextArea`) | text、placeholder、read-only、auto-scroll、word-wrap、line-height(integer)、alignment（滚动条厚度见 CR20261230002 内嵌 scroll-bar）(`align9`)、colors(`colors-input`)、font、font-size、border-visible |
| `progress-bar` (`ProgressBar`) | value、text、custom-text、style(enum)、text-mode(enum)、alignment(`align9`)、animation-speed、background(color)、progress(color)、colors(`colors-3full`)、font、font-size、border-visible、shadow；排除 range |
| `color-picker` (`ColorPicker`) | color(string)、closed-font-size(integer)、closed-swatch-size(number)、closed-text-color(color, runtimeKey=`closed-text`)、popup-bg(color)、allow-expression(bool)、color-expression(string)、colors(`colors-full`)、border-visible、shadow、font、font-size；排除 presets/presetLayout |

## 5. 引擎/Validator/设计器改造

### 5.1 引擎

- `include/PartTypeRegistry.h` / `src/PartTypeRegistry.cpp`：解析 `controlType`/`runtimeKey`/`enum`/`integer`；`controlTypeForSchema`；`fieldFor`；`ColorSetSpec`；扩展 selfCheck（typeRef 白名单、enum/runtimeKey 合法性、controlType 唯一/已知）。
- `LayoutParser::applyComponentParts`：移除局部 `expectedType`，使用 registry `controlType`；新增 11 类 schema 校验；根仍只允许 panel；未知字段/类型 warn+skip。
- `EmbeddedConfig::schemaMatches`：使用 registry `controlTypeForSchema`（保留 M3 label/button/panel 行为）。
- `EmbeddedConfig::applyObject`：按 cfg.schema 查 PartTypeSpec/字段；实现 §3.3 顶层颜色、typeRef colors 的 ColorSet 限制、runtimeKey/枚举/整型标量；复用现有 font/shadow/box-shadow 分支。
- 所有字段写入成功仍 `recordColor/Number/String/Bool` 保证主题显式值。

### 5.2 Validator

- **include/exclude 成员校验**：`validateComponentDefinitions` 对非组件 part 的 include/exclude 每个条目校验根字段是否属于该 schema 字段表（嵌套路径按 `<field>.` 前缀）；`exclude:["rect"]` 保留 v4 兼容。
- **colors 无允许叶子语义**：若 part 值给出了 colors 叶子但 include/exclude 没有任何允许叶子，validator Error（与 scalar/font/shadow 缺 include 一致）；有任一允许叶子时，其余叶子按逐字段语义静默跳过（与 CR14002 box-shadow 一致）。
- **type:"color" 兼容**：表字段 `type:"color"` 与 `typeRef:"#/$defs/color"` 在运行期走同一 `parseColorValue + setColorProperty + recordColor` 分支。
- **align9**：`$defs/align9` 增加 `type:"string"`；validator 对非字符串值直接 Error（数值/null 负例）。
- **组件 part 字段校验优先级（B1）**：
  1. 先从 part-types 表取字段 `type`/`typeRef`/`enum` 校验原始 JSON 路径和值；
  2. `typeRef` 再解析 schema `$defs`（colors/align9/color 等）校验；
  3. 目标 schema rule 只用于 font/shadow/box-shadow 对象子结构或兼容回退；
  4. 设计器字段行类型以表项为准，不套用普通控件面板的 schema 类型。
- 这样 Slider part 的 `track`/`thumb`/`tick` 字符串颜色按表校验，不会先被普通 Slider schema 的 object 规则拒绝；普通 slider `track` object 仍按 schema 校验，二者平行回归。
- 组件 part 的 `colors` 按 typeRef 组/态校验；顶层 color 校验 `isColorValue`；enum 校验枚举值；整数/数值/布尔/字符串/char 类型校验；`runtimeKey` 不参与 allowlist。
- 新增 11 类直接子目标 schema/类型匹配、非直接子拒绝、根拒绝（root=false）、未知字段/类型拒绝。
- 正/负例 ctest；负例至少覆盖每类一个错误字段/类型。

### 5.3 设计器

- 继续仅读 `schema/part-types.json`；目标列表/字段行由表驱动；
- 补通用 bool/int/number/string/enum/color 行渲染与 propertyMap/runtimeKey 显示；
- 幽灵/导出/保存重开/预览/auto=2/3 回归；
- 不改引擎契约之外的数据模型。

## 6. 测试计划

- 注册表自检：14 个类型条目（label/button/panel + 11）、controlType 映射、typeRef/enum/runtimeKey 校验。
- 每类至少 1 个直接子 part fixture：类型识别、字段生效/读回、未 include 不生效、非直接子拒绝、错误类型/未知字段拒绝、validator strict。
- 顶层颜色字段各至少一项读回（CheckBox check-color、Shape fill/stroke、ProgressBar background/progress、ColorPicker closed-text-color/popup-bg）。
- Slider part `track`/`thumb`/`tick` 颜色字符串正例；普通 slider `track` object 仍平行通过。
- EditBox `password-char` 单字符/空串（重置 `*`）正例，多字符/多字节 validator FAIL + 运行期 warn+skip。
- CheckBox `checked`+`check-state` 并存：validator Error；运行期 check-state 最终生效（不依赖 JSON 键序）。
- ProgressBar `text`/`custom-text`/`text-mode` 顺序测试：显式 text-mode 最终生效、custom-text 优先于 text。
- validator 补齐：alignment 数值/null 负例；colors 缺 include Error；include/exclude 未知字段 Error；colors-input text hover/disabled、colors-3full pressed 负例；11 类逐类错误类型负例（65/65 ctest）。
- 运行期补齐：`password-char:""` 重置 `*`；image+image-resource 同 part 整 part skip；Button 真正无 caption Label 的 lazy-create；主题晚应用保持。
- `colors-input` 的 text 仅 normal（hover 被 validator 拒绝/运行期跳过）与 `colors-3full` 3 态；`runtimeKey` 映射（closed-text-color→closed-text）。
- Image/Animation 使用现有资源/动画 fixture 验证加载与重放；非法路径 warn+skip。
- 既有 label/button/panel、CR14001/02/03 专项与全量回归不降级；Debug/Release、validator ctest、strict。

## 7. 评审确认结果（2026-12-15）

已确认：

1. **Slider 颜色字段**：使用运行时字段 `border`/`track`/`track-fill`/`thumb`/`thumb-border`/`thumb-hover`/`tick`/`label`，不采用 `color/fill/hover` 别名。
2. **加载字段**：`image`、`image-resource`、`animation.path` 纳入首版，按 §3.4 语义。
3. **Image 同时出现 `image` 与 `image-resource`**：validator Error；运行期 warn+skip 整个 part。
4. **表 version 2**：无旧版兼容分支，引擎/validator/设计器/用户手册同批交付。
5. **CheckBox 可选字段**：`style`/`layout`/`vertical-align`/`size-ratio` **纳入首版**。

> 当前仅完成设计修订，尚未评审通过/实施；需等待设计器与用户明确批准后再进入实施。

## 8. 用户手册 / 文档

- `docs/advanced/components.html`：叶 part 支持 11 类直接子控件；逐类字段表与首版排除字段（对象/数组）；`colors-input` 等状态限制；`runtimeKey` alias 说明（如 closed-text-color）；`$root` 仍仅 panel。
- `docs/schema/part-types.json` / `part-types.schema.json`：更新表与表 schema；release/submodule 同步。
- `docs/appendix/declarative-syntax.html`、README：限制表同步。
- 用户手册控件截图为可复现示例，必要时补修改前后对比（属性字段为既有控件视觉属性，复用对应控件章节）。
