# CR20261211002 设计评审意见：通用 ControlPart v2 与 Dialog 按钮样式

> 评审方：UICornerstone 引擎
> 评审日期：2026-12-11
> 评审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\14_通用内嵌控件能力扩展设计.md` v1.3（2026-12-11）
> - `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261211002
> 关联：CR20261203005（M2 EmbeddedPart v2，设计 v1.1 已评审通过）、CR20261211001（弹窗生命周期，已 closed）
> 边界：本文只评审设计器设计与 CR 契约，不改设计器仓库；引擎实施需待设计修订并通过复审后启动。

## 1. 结论

**方向认可，暂不通过，需修订后复审。**

M2 的主体架构（`UIContext` 实例级注册表、`after-create` 单一时序、`handle` 单 token 白名单、`colors.close-button` 兼容别名、`caption-label` 79/79 回归）在 CR20261203005 v1.1 已评审通过，本次不重复否定。

但 v1.2 新增的 **Dialog/ConfirmPopup 按钮 fixture** 和 CR20261211002 的验收描述存在多处与引擎现状不一致的硬缺口，按当前文本实施会出现“属性被静默忽略”“目标不存在误诊断”“字体被继承覆盖”“strict 校验无法落地”等问题。建议先修订设计 v1.4，再进入实施。

## 2. 阻塞项（P0）

### P0-1 ConfirmPopup 没有 `cancel-button`

**证据**

- `include/Dialog.h:105-146`：`ConfirmPopup` 只有 `m_btnConfirm`，没有取消按钮。
- `include/Dialog.h:150-165`：`m_btnCancel` 只在 `Dialog` 中定义。
- `src/LayoutParser.cpp:3263-3290` 只解析 ConfirmPopup 的 `confirm-button`；`src/LayoutParser.cpp:3334-3341` 才解析 Dialog 的 `cancel-button`。

**问题**

设计 14 §5.3 白名单、§1 结论、§5.6 fixture 4，以及 CR20261211002 修订记录第 2/3/4 条均写成“Dialog / ConfirmPopup 的 `confirm-button` / `cancel-button`”。ConfirmPopup 的 `cancel-button` 永远解析不到目标，按设计会走“目标缺失诊断”，属于契约错误。

**要求**

- 白名单拆分为：
  - ConfirmPopup：仅 `confirm-button`；
  - Dialog：`confirm-button`、`cancel-button`；
  - WinFrame：`title-bar`、`title-label`、`close-button`、`client-panel`；
  - Button/CheckBox：`caption-label`。
- 同步修订设计 14 §1/§5.3/§5.6 和 CR20261211002 第 2/3/4 条，避免 fixture 与验收引用不存在的部件。

### P0-2 Button 不支持 `alignment`

**证据**

- `src/Button.cpp:570-575`：`Button::setEnumProperty` 只特化 `kFont`，其余回退 `ControlImpl::setEnumProperty`。
- `include/PropertyNames.h` 与 `docs/schema/declarative-ui.schema.json` 中 `button` 没有 `alignment` 属性；`alignment` 只出现在 label/edit-box/combo-box 等。
- `Label` 才支持 `align`（`src/Label.cpp:721-745`）。

**问题**

设计 14 §5.6 fixture 4 和 CR20261211002 第 3 条把 `alignment` 列为 Dialog/ConfirmPopup 按钮首批开放字段。通用 applier 对 Button 写 `alignment` 会返回失败/被忽略，但设计/验收会宣称“生效”，形成静默不一致。

**要求（二选一，必须明确）**

1. **推荐**：从首批开放字段中删除 `alignment`，Dialog 按钮只开放 `colors`、`font`、`font-size`、`border-visible`；需要对齐时后续通过 `caption-label.alignment` 或新增 Button 对齐能力单独设计。
2. 若确实需要 `alignment`：在引擎新增 Button `alignment` 属性（属性常量、setter/getter、schema、CABI/Binding 映射、测试、用户手册），并把它作为 CR20261211002 的显式交付，而不是当作已有能力。

### P0-3 Dialog `confirm-button` 可隐藏，目标缺失不能误诊断

**证据**

- `src/Dialog.cpp:341-355`：`ConfirmPopup::create()` 仅在 `m_showConfirmButton` 为真时调用 `createConfirmButton()`。
- `src/Dialog.cpp:356-370`：`createConfirmButton()` 在 `!m_showConfirmButton` 时直接返回。
- `src/LayoutParser.cpp:3324-3331`：现有 `confirm-button.visible` 会写入 `m_showConfirmButton`，可在 create 前把按钮隐藏。

**问题**

当布局写 `confirm-button.visible=false` 且同时写 `confirm-button.colors...` 时，Dialog create 后目标按钮不存在，通用 applier 会按“目标缺失”诊断。之后 `setConfirmButtonVisible(true)` 才创建按钮，此时若没有回放钩子，颜色就永久丢失。这是合法配置，不应报错。

**要求**

- 明确“已知 lazy 部件”的目标缺失语义：配置保留，首次目标创建时再应用，不诊断或只在最终仍未创建时诊断一次。
- `setConfirmButtonVisible(true)` / `createConfirmButton()` 创建按钮后必须触发该宿主对应 part 的回放。
- 增加测试：`visible=false` → 打开/`setConfirmButtonVisible(true)` → 创建后颜色/字体生效；`visible=false` 时加载不产生目标缺失错误。

### P0-4 仅靠宿主 `create()` 末尾回放不够：`recreateButtons`/主题/removeAllControls 路径

**证据**

- `src/Dialog.cpp:572-585`：`Dialog::recreateButtons()` 会 `removeControl` + `reset()` 旧按钮，再重新 `createConfirmButton()`/`createCancelButton()`；不会重新走 `Dialog::create()`。
- ColorPicker 等路径会 `removeAllControls()` 后调用 `recreateButtons()`（`src/Dialog.cpp:574-576` 注释已说明）。
- 主题晚于布局应用时，可能重写按钮颜色/字体。

**问题**

设计 14 §5.4 只规定“宿主 create() 末尾调用 applyEmbeddedConfigs()”。`recreateButtons()` 替换目标对象后，配置仍挂在 Dialog 宿主上，但没有触发点；主题切换同样可能覆盖 embedded 显式值。

**要求**

- 明确回放触发点清单：宿主 `create()` 末尾、Dialog `recreateButtons()` 之后、`createConfirmButton()`/`createCancelButton()` 之后、主题应用之后（或按 §5.4.1 的显式值保留机制）。
- `applyingEmbedded` 的作用域明确为“每宿主/每上下文递归深度”，不能用一个全局 bool 把其他宿主的应用一并挡掉。
- 增加测试：ColorPicker 打开态 `removeAllControls()+recreateButtons()`、主题晚应用、`recreateButtons` 后按钮样式不丢。

### P0-5 字体继承可能覆盖 embedded 字体

**证据**

- `src/LayoutParser.cpp:180`：`parseLayout` 在全部控件解析后调用 `resolveFontInheritance(root.get())`。
- `src/LayoutParser.cpp:3591-3610`：目标没有显式字体上下文时，沿父链继承字体名/字号。
- `src/Label.cpp:578-585`、`src/Button.cpp:467-470` 的 `setFont`/`setFontSize` 不会自动设置 `m_fontContextExplicit`。

**问题**

通用 applier 在宿主 `create()` 后写 `font`/`font-size`，若目标仍在 `resolveFontInheritance` 的遍历树内且未标记显式字体，最终会被父链字体覆盖，违反“inner wins”。Dialog 放在 `controls` 树内、组件子部件尤其容易触发。

**要求**

- embedded 字体应用后标记目标字体上下文为显式（与 `applyFontDecl` 一致），或把 embedded 应用统一放到 `resolveFontInheritance` 之后。
- 增加测试：父容器有显式 font、子部件 embedded font 不同，最终子部件以 embedded 为准；Dialog 放在 controls 树与 dialogs 数组两条路径都覆盖。

### P0-6 运行时 descriptor 来源未定义：引擎不读 schema 注解

**证据**

- 引擎源码没有 `declarative-ui.schema.json` / `x-embedded-control` 的读取逻辑（`src/`、`include/` 检索为空）。
- 目前 `caption-label` 是 `LayoutParser` 内联特化（`src/LayoutParser.cpp:1137-1230`、`:2439-2482`），不是 schema 驱动。
- 设计 14 §5.2/§5.4 把 `schema`、`include/exclude`、`propertyMap` 都放在 schema 注解里，但 §5.4 又说 `LayoutParser` 解析/校验注解；注解位于 schema 文件，不在布局 JSON。

**问题**

按当前文本，引擎在运行时拿不到 `title-label`/`close-button`/Dialog 按钮的 `schema`、`include`、`exclude`、`propertyMap`，无法实现通用 applier。若把描述符硬编码到 C++，又会出现 schema 与 C++ 两套真源。

**要求**

- 明确 **运行时 descriptor registry**：建议 C++ 静态表（宿主 ControlType → handle → schema/include/exclude/propertyMap），供 `UIContext` applier 使用；schema 注解继续作为设计器/validator 的声明源。
- 增加“schema 注解 ↔ 运行时 registry 一致性”检查（构建脚本、validator 扩展或专项测试至少一种），防止两边漂移。
- 明确 `schema` 名称到 `ControlType` 的映射（label/button 等），以及目标类型不匹配的诊断。

### P0-7 `UIContext` 直接持有 `json` 会扩大核心公共头依赖

**证据**

- `include/ControlBase.h` 直接 `#include "UIContext.h"`。
- `include/UIContext.h` 当前不包含 nlohmann json。
- 设计 14 §5.4 要求 `UIContext` 增加 `unordered_map<Control*, unordered_map<string, json>> embeddedConfigs`。

**问题**

这会把 json 依赖带进 `UIContext.h`，进而被所有包含 `ControlBase.h` 的控件/后端源文件拉入，和 B1 “`ControlImpl` 不引入 json、不扩大公共头依赖”的目标矛盾。v1.1 只解决了 `ControlImpl`，没有解决 `UIContext` 被 ControlBase 包含这一层。

**要求**

- `UIContext` 使用 pimpl/不透明存储：如 `class EmbeddedConfigStore; std::unique_ptr<EmbeddedConfigStore> embeddedConfigs;`，只前向声明；`UIContext` 增加 out-of-line 析构（当前析构是隐式的）。
- 注册/应用接口不要在 `UIContext.h` 暴露 `nlohmann::json` 参数；可用不透明 config handle、`const void*`+类型，或在 cpp 内完成解析后只传内部结构。
- 若坚持直接 map，必须证明新增 include 对编译面/头依赖可接受，并在设计中写清；目前不建议。

### P0-8 strict 校验没有落点：validator 只做浅层检查

**证据**

- `tools/LayoutValidator.cpp:299-388` 只校验控件级键、`type`/`enum`/`const`/`pattern` 等浅层规则；不递归校验嵌套 object 的属性，也不执行 `additionalProperties:false`。
- `tools/LayoutValidator.cpp:215-255` 的 schema 合法性阶段没有校验 `x-embedded-control` 注解结构。
- `docs/schema/declarative-ui.schema.json` 中 `dialog.confirm-button` 目前只是 `{"type":"object"}`，`caption-label` 也没有内层属性约束。
- `$defs.label` 含 `type` const 与 `required:["type"]`，不能直接作为内嵌 part 的 `$ref`（part 对象没有 `type`）。

**问题**

设计 14 §5.2/§5.6.1/§5.7 E9 宣称 `validate_layout --strict` 会接受合法 part、拒绝非法注解/字段；按现有 validator 实现，这些检查不会发生。仅加 `x-embedded-control` 注解不会让 JSON Schema 自动校验 part 内容。

**要求**

- 定义 part 的 **可校验 schema 形态**：新增 `$defs`（如 `part-label`/`part-button`）或在 validator 中按 `x-embedded-control.schema` 取目标 def 的 `properties`、跳过 `type/required` 后递归校验；必须能表达 `include/exclude` 的允许子集。
- validator 增加：
  1. `x-embedded-control` 元校验（`schema` 已知、`handle/id` 二选一、`apply/ownership` 合法、`include/exclude/hostForwarded/propertyMap` 类型）；
  2. part 对象内层字段校验（含 `additionalProperties:false`）；
  3. `include`/`exclude` 与字段的匹配（见 P1-1）。
- E9 若本轮不实现，必须从 CR20261211002 验收中删除“非法注解被 validator 拒绝”的表述，不能保留不可验收的承诺。

### P0-9 D1~D8 未定义；CR20261203005 与 CR20261211002 范围重叠

**问题**

- CR20261211002 验收写“E1~E10（14 号文档）+ Dialog D1~D8”，但 14 号文档只有 E1~E10 和 M3 C1~C8，没有 D1~D8 表格。
- CR20261203005 仍是“M2 EmbeddedPart v2”且引擎 open；CR20261211002 又要求“把 M2 提升为组件级 ControlPart v2”并实施完整 §5.2。两个 CR 同时拥有 M2 的实施范围，状态/验收会冲突。

**要求**

- 在 14 号文档补 Dialog D1~D8（或改为引用明确的 E 子集 + Dialog 专项断言），CR20261211002 验收只引用已定义编号。
- 明确 CR 归属，二选一：
  - **推荐**：CR20261203005 保留为 M2 总契约，CR20261211002 只负责 Dialog/ConfirmPopup 按钮 fixture 与设计器按钮行，依赖 CR005；
  - 或把 CR20261203005 标记为被 CR20261211002 取代（superseded）并关闭，CR11002 成为唯一 M2 CR。
- 同步更新 14 号文档 §6 状态表；当前表里 CR003/004/11001 仍写“待实施/open”，与已 closed 事实不符。

### P0-10 设计器 `extended["confirm-button"]` 与现有模型字段冲突

**问题**

Dialog 现有模型/JSON 已有 `confirm-button` 对象（`text`/`rect`/`visible`）。设计 14 §5.5/§5.6 要求把颜色/字体写到 `extended[persist][path]`，`persist` 很可能也是 `confirm-button`；若导出时两个来源各自生成对象，会互相覆盖或产生重复键。

**要求**

- 明确单一模型形态：建议 `confirm-button` 一个对象承载 `text`/`rect`/`visible`/`colors`/`font`/`font-size`/`border-visible`，`extended` 只作为未建模字段的补充或直接复用同一对象。
- 明确导出顺序/合并规则：现有字段优先、样式字段合并且不删除 `text/rect/visible`；保存/打开/撤销往返测试覆盖。
- `colors.close-button` 与内嵌 `close-button` 的别名迁移同样要给出“旧数据只读、首次编辑写新路径”的明确规则。

### P0-11 `caption-label` 通用 applier 接管风险

**证据**

- Button 的 `caption-label` 走 `LabelBuilder`（`src/LayoutParser.cpp:1137-1230`），CheckBox 走宿主快照（`src/LayoutParser.cpp:2439-2482`、`include/CheckBox.h:72`）。
- Button 的 caption 是懒创建（`src/Button.cpp:31`、`:393-407`）；空 caption 时目标可能不存在。

**问题**

设计 14 §5.6 fixture 3 说“通用 applier 接管后，caption 基线 79/79 保持”，但没有说明：
- 是否删除/替换 `LabelBuilder` 与 CheckBox 快照；
- 懒创建 caption 时 target 缺失如何处理；
- 通用 setter 路径能否复现 `LabelBuilder` 的字体/阴影/对齐/主题行为。

**要求**

- **推荐**：M2 通用 applier 只接管新 fixture（`title-label`/`close-button`/Dialog 按钮），`caption-label` 保留 V1 路径；通用 registry 对 `caption-label` 只注册不接管，或明确迁移阶段。
- 若确定接管：给出逐字段映射表、懒创建回放钩子、CheckBox 快照废弃策略、79/79 回归与差异测试。不能只写“接管后保持”。

### P0-12 `title-label` 的 `include:[]` 安全边界过宽

**问题**

设计 14 §5.6 fixture 1 只写 `exclude:["caption"]`，`include` 为空。按“include 为空=允许除 exclude 外全部”的语义，Label 的 `clickable`、`offset`、`size`、`style`、`font-file`、`font-resource`、`debug-draw`、`expand` 等都会进入内嵌配置，超出“默认只开放样式/声明属性”的承诺。

**要求**

- 为 `title-label` 使用显式 `include` 允许列表（例如 `font`、`font-size`、`colors`、`alignment`、`line-height`、`line-spacing-ratio`、`shadow`、`text-shadow-blur`），或把行为/布局类键显式加入 `exclude`。
- 增加测试：未列入 include 的 Label 键不生效、不写错控件；未来 Label 新增属性不会自动泄漏到内嵌组。

## 3. 重要建议（P1）

1. **`hostForwarded` 语义**：设计同时写“内嵌组不重复生成”和“先应用 hostForwarded 到宿主，再应用内嵌（inner wins）”。需明确 `hostForwarded` 是**设计器 UI 去重元数据**，还是引擎也要按它跳过/回放；若引擎跳过，inner wins 无法成立；若引擎仍应用，需说明与宿主顶层键的先后。建议：`hostForwarded` 仅影响设计器行生成，引擎对 embedded 对象中出现的字段仍按 inner wins 应用。
2. **`include`/`exclude` 匹配规则**：明确是“声明路径精确匹配”还是“点号前缀子树匹配”。例如 `include:["colors.background"]` 是否允许 `colors.background.normal`；`exclude:["text-shadow-blur"]` 是否只排除声明路径而不排除 `propertyMap` 映射后的运行时键。建议写成前缀子树语义，并补 E4/E9 测试。
3. **`exclude` 与 `propertyMap`**：保持“先按声明路径判定 exclude，再映射运行时键”；`shadow.blur -> text-shadow-blur` 不应因 `exclude:["text-shadow-blur"]` 被误杀。当前设计文字已有倾向，但需要测试固化。
4. **`persist` 类型**：`persist` 定义为 string，但校验写“serializable:false 时 persist 必须为空或 false”。允许 `string|false` 或改成 `persist:""`，不要留布尔/字符串二义。
5. **`lazy`/`owned` 语义**：V1 只对 caption-label 有实际语义；M2 新 fixture 中 `lazy` 是否表示目标可延迟创建、`owned` 是否表示宿主持有，需逐字段定义。未使用就标记 reserved 并在 validator 拒绝，避免“写了但没人实现”。
6. **`applyingEmbedded` 防重入**：建议 per-host 或 per-context 深度计数；应用触发的 `setRect/recreate` 不要“必要时下一帧”这种不确定时序，优先同步抑制递归。测试要覆盖嵌套 setter/recreate。
7. **注册表生命周期**：`Control*` 为键时，`ControlImpl::~ControlImpl` 必须经 `UIContext::isActive(m_context)` 守卫后清理；`UIContext::destroy()` 清空 store；保活池/`detachedControls` 保留配置；补“context 先销毁、控件后析构”“指针地址复用”测试。
8. **诊断口径**：目标缺失/类型不符/exclude 字段/未知字段各诊断一次；合法隐藏（P0-3）不诊断；多选目标不全只读。诊断信息应包含宿主 id、part persist、字段路径。
9. **测试补充**：除 E1~E10 外，补
   - Dialog confirm 隐藏→显示；
   - `recreateButtons` + ColorPicker 路径；
   - 主题晚应用；
   - 父字体继承 vs embedded 字体；
   - context 销毁/保活池/地址复用；
   - `include`/`exclude` 边界与 `propertyMap`；
   - `title-label` 未允许字段不生效；
   - ConfirmPopup 无 cancel 的负向断言。
10. **E8 的 `id` 无 fixture**：M2 首批 fixture 全是 handle，`id` 解析没有可执行用例。建议把 E8 明确为 M3 前置，或在 M2 增加一个组件子控件 `id` fixture（同时验证前缀与裸 id 拒绝）。
11. **PropertyNames/文档/手册**：新增 `title-label`、`close-button`、`parts` 等键必须进 `PropertyNames.h`；同步 schema、`docs/controls/*`、`docs/appendix/*`、CABI/Binding 速查表和用户手册截图。当前设计 14 §6 只写 schema，没有用户手册更新计划，需补。
12. **文档一致性**：14 号文档 §1 同时写“M3 纳入目标”和“M3 不在本轮”，需明确“本轮=M2”；§7 M1 已完成但 §6 表仍写“引擎待实施”；§11 修订记录 v1.3 排在 v1.2 前；§10 验收清单 M1 未勾选。建议 v1.4 一并清理。

## 4. 通过门槛

修订 v1.4 后满足以下条件，引擎同意进入 CR20261211002 实施：

1. ConfirmPopup/Dialog 按钮白名单与 fixture 修正（P0-1）；
2. `alignment` 范围二选一并有明确交付（P0-2）；
3. 隐藏按钮、`recreateButtons`、主题晚应用的回放/诊断语义（P0-3/P0-4）；
4. embedded 字体与继承顺序明确（P0-5）；
5. 运行时 descriptor registry 与 schema 同步方案（P0-6）；
6. `UIContext` 不透明存储/头依赖方案（P0-7）；
7. strict 校验可实施或从验收删除（P0-8）；
8. D1~D8 定义、CR005/CR11002 归属明确（P0-9）；
9. 设计器模型合并与导出规则（P0-10）；
10. `caption-label` 接管/保留策略与 `title-label` allowlist（P0-11/P0-12）。

## 5. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-11 | 引擎评审 CR20261211002 / 设计 14 v1.3：方向认可；列出 P0-1~P0-12 与 P1 建议；结论为需修订后复审，未进入实施 |
