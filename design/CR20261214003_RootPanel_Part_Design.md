# CR20261214003 设计：组件部件支持模板根 / Panel 叶目标

> 类型：requirement
> 状态：**联合复审通过；已实施并验证（24/24、全量 108 OK、Release 已交付）**
> 关联：设计器交接 `Temp/引擎CR交接_2026-12-14.md`

## 0. 已确认决策（2026-12-14）

- 首版目标类型限定为 `panel`/`label`/`button`；模板根仅 `panel`。
- Dialog/Popup/WinFrame 作为模板根暂不支持，后续按类型白名单扩展。
- 叶 part 类型扩展（checkbox/editbox/combobox 等）**不并入 CR14003**，另立“叶 part 类型注册表”CR；引擎与 validator 共用类型/字段白名单，设计器沿用同一张表。
- 首版限制必须随 CR14003 刷新进用户手册/README/schema 说明，不能只留在设计文档。

## 1. 目标

在保持 v4“每层只覆盖直接子控件、普通控件不允许 `parts`”语义不变的前提下，新增：

1. 组件模板根本身可作为 part 目标（建议稳定 token `$root`）；
2. `schema: "panel"` 的模板直接子控件可作为叶 part 目标；
3. 根/Panel 目标支持 `colors`、`border-visible`、`box-shadow` 等容器可视属性；
4. validator、parser、嵌套路径、设计器导出使用同一契约。

非目标：

- 不开放跨层/孙级目标；
- 不开放 `$root` 之外的模板根特殊 token；
- 不改变既有 label/button part 语义；
- 不改变组件实例展开方式。

## 2. 契约建议（待评审）

### 2.1 `$root` token

- 根 part 描述符：

```json
"parts": {
  "root": { "id": "$root", "schema": "panel",
            "include": ["colors", "border-visible", "box-shadow"] }
}
```

- `$root` 只作为 `parts` 描述符 `id` 的特殊 token；组件模板直接子控件 id、part 名称使用 `$root` → validator Error。**普通画布控件/实例 id 允许 `$root`（保持兼容，不做全布局禁用）**；若未来要全布局保留，需另立兼容迁移 CR。
- `root` 是普通 part 名称（可自定义），路径/嵌套合并使用该名称；`$root` 是目标标识，不是名称。
- 根 part 的实例值必须是普通属性对象（`colors`/`border-visible`/`box-shadow`），**禁止 `{parts}`**；`{parts}` 只属于组件目标 part。
- **首版白名单**：根 part 的 `schema` 只允许 `panel`，且组件模板根类型也必须是 `panel`；否则 validator Error。`$root` 解析本身与类型无关，Dialog/Popup/WinFrame 作为模板根在解析器层面已存在，但首版不开放（浮层池/生命周期/字段契约另行设计）。
- 后续可扩展为“`schema` 必须等于模板根实际类型”，白名单增加 `dialog`/`popup`/`winframe`；不在本 CR 范围。
- 非根 part 仍必须是模板根的直接子控件，`id` 为模板内直接子控件 id。

### 2.2 Panel 叶 part

```json
"parts": {
  "bg": { "id": "bg", "schema": "panel",
          "include": ["colors", "border-visible", "box-shadow"] }
}
```

- `bg` 必须是模板根的直接子控件；
- 目标控件 `getControlType() == Panel`；
- 允许字段沿用 `include/exclude/propertyMap`，至少：
  - `colors`（background/border/text/text-shadow，四态）；
  - `border-visible`；
  - `box-shadow`（依赖 CR20261214002 的对象语义）；
  - 首版**不开放** `corner-radius`、`content-padding`、`font` 等（仅确定为上方三项）。

### 2.3 嵌套路径

`parts` 逐层直接子控件规则不变。示例：

```json
"controls": [{
  "type": "B", "id": "b1",
  "parts": {
    "inst_A_1": {
      "parts": {
        "root": { "colors": { "background": { "normal": "#112233FF" } } },
        "bg":   { "colors": { "background": { "normal": "#445566FF" } } }
      }
    }
  }
}]
```

- 外层实例 `inst_A_1` 仍通过 `injectNestedComponentPartOverrides` 把 `root`/`bg` 合并到 A 实例的 `parts`；
- A 的 `applyComponentParts` 对 `root` 解析到 A 实例根，对 `bg` 解析到直接子 Panel；
- 规范化 PathKey 统一调用现有 `encodeComponentPathSegment('P', partName)`，实际形态 `P<len>:<partName>;`；实现/测试不得新增其它字面量编码；`root` part 的 targetId 使用实例根的**实际 prefixed id**（不是 `$root`）；
- 两个实例同路径互不影响；主题晚应用保留显式值。

### 2.4 首版类型/字段边界（必须写入用户手册）

首版明确只支持：

| 目标 | 允许 schema | 说明 |
|---|---|---|
| 模板根 | `panel` | `$root`；Dialog/Popup/WinFrame 根暂不支持 |
| 直接子 Panel | `panel` | 必须是模板根的直接子控件 |
| 直接子 Label | `label` | 既有 v4 行为 |
| 直接子 Button | `button` | 既有 v4 行为 |

首版根/Panel 允许字段：`colors`、`border-visible`、`box-shadow`。其余字段（`font`/`font-size`/`rect`/`visible` 等）是否开放由 part 描述符与 validator 决定，文档必须列出实际白名单。

**用户手册必须显式说明的限制**：

- 不支持 Dialog/Popup/WinFrame 作为模板根 part；
- 不支持跨层/孙级目标，每层只覆盖直接子控件；
- 不支持未列出的叶 schema（如 checkbox/editbox/combobox 等），需要后续扩展；
- `$root` 仅用于 parts 描述符 id；组件模板直接子控件 id 与 part 名称不得使用 `$root`；普通画布控件/实例 id 保持兼容；
- 未声明 part / 目标缺失 / 类型不符只诊断，不写错目标。

### 2.5 与 CR20261214004 的边界

- CR14003 首版落**初始类型/字段表**（`label`/`button`/`panel`）及引擎/validator 读取骨架，避免先硬编码再重构。
- CR14004 负责表的外部化、版本化、设计器同步与扩展机制；CR14003 不等待 CR14004，但两者联合评审契约。
- 初始表字段基线：
  - `label`：caption、colors、font、font-size、alignment、border-visible、shadow、text-shadow-blur、box-shadow；
  - `button`：caption、colors、font、font-size、border-visible、shadow、box-shadow；
  - `panel`：colors、border-visible、box-shadow（根/直接子）。

### 2.6 根/Panel 的 include/exclude 逐字段语义

与 CR20261214002 一致，按叶子路径做 allowlist，不要求基础键先出现：

- `include:["colors.background.normal"]` 只允许背景 normal；
- `include:["box-shadow.hover"]` 只允许 hover 状态；
- `include:["border-visible"]` 只允许 border-visible；
- `exclude` 优先（如 `exclude:["colors.background.hover"]`）；
- 没有任何允许路径时整段静默跳过，不逐字段告警；
- `propertyMap` 用原始 JSON 路径做 allowlist，映射后的 runtime key 仅用于写入。

## 3. 引擎实现方案

### 3.1 parser / applyComponentParts

- 首版允许 `schema == "panel"`（根与直接子 Panel），`schemaMatches` 增加 Panel 映射；Dialog/Popup/WinFrame 不进入首版白名单。
- **运行期防护（不能只依赖 validator，LoadLayout 可能先于 validator）**：`applyComponentParts` 对 `$root` 非 panel、模板根非 Panel、根 part 值包含 `parts` 都做明确 `logWarn + skip`，不应用、不崩溃；同样对未知 schema/字段按注册表 warn+skip。
- 识别 `id == "$root"`：
  - 目标 = 当前组件实例根 `root`；
  - 跳过“直接子控件”检查；
  - `fullId` = 实例根实际 id（`root->getJsonId()`，空则 `idPrefix`）；
  - `cfg = makeComponentPartConfig(partName, "panel", fullId, desc, value)`；
  - nested 路径：`frame.pathPrefix + encodeComponentPathSegment('P', partName)`；
  - M3 路径：`m_pendingComponentParts.push_back({root, root, cfg, ...})`。
- 非根 Panel 叶：`fullId = idPrefix + "__" + id`，仍校验 `target->getParent() == root`。
- `makeComponentPartConfig` 逻辑不变；根目标使用实际 id，保证 `resolveTarget`/controlsById 可解析。

### 3.2 injectNestedComponentPartOverrides

- 组件目标 part 的 `{parts}` 合并逻辑无需特判 `root`；
- 根 part 和外层组件目标 part 同名冲突由 validator 的 `targetIds`/part 名称唯一性拒绝；
- **根 part 值是普通属性对象**（colors/border-visible/box-shadow），**禁止 `{parts}`**；`{parts}` 只属于组件目标 part；validator 增加“根 part 值含 `parts` → Error”负例。

### 3.3 状态/主题

- 根/Panel 的 `colors` 通过现有 `applyColors` 写入，`recordColor` 记录显式；
- `border-visible` 通过 `applyScalar → setBoolProperty`；
- `box-shadow` 走 CR20261214002 的 `applyBoxShadow`；
- 根控件是组件 marker 的 root；root create/recreate/替换的 dirty 机制沿用 CR13002。

## 4. Validator / Schema

- `validateComponentDefinitions`：
  - `$root` 只允许作为 part `id`；
  - 根 part：schema 必须 `panel`，模板根 `type` 必须 `panel`；不查 `directChildren`；
  - 非根 part：允许 `panel`，仍要求 `directChildren[id] == panel`；
  - `$root` 出现在组件模板直接子控件 `id` / part 名称 → Error；普通画布控件/实例 `id` 保持兼容；
  - 根 part 值包含 `parts` 字段 → Error（根 part 只允许普通属性对象）；
  - 根 part 与子 part 指向同一目标的重复检测（`targetIds` 用 `$root` 时按根计）。
- `schema`：`parts` 描述符的 `schema` 枚举/说明补 `panel`；若 schema 中 `id` 有 pattern，补 `$root` 例外说明；不改变实例值结构。
- 负例：非直接子 Panel、跨层路径、根 part schema 与模板根不匹配、组件模板直接子控件/part 名称使用 `$root`、根 part 值含 `parts`、根 part 描述符包含非法字段。

## 5. 测试计划

新增 `test_cr_component_root_panel_parts`（或并入 `test_cr_nested_component_parts`）：

- 根 Panel background normal/hover 按实例独立；
- 根 `border-visible`、`box-shadow` 写入/读回；
- 根 Panel 直接子 Panel 背景色 part；
- B→A 嵌套根 part + Panel 子 part；
- 两个实例同路径隔离、主题晚应用；
- 根/内层根 recreate、detach/reattach 重放（复用 C17/C18/N8d 语义）；
- 根 id 改名/reindex 后根 part 配置仍能重放（`SetControlId` 走 CR13002 `m_lastRegisteredId`/reindex 路径；`cfg.id` 使用实例实际 prefixed id）；
- PathKey 断言使用 `P<len>:<partName>;` 长度前缀形态；
- 连续 LoadLayout 无残留；
- 保存/重开/预览/导出不变（设计器侧）；
- validator strict 正例 + 上述负例；
- M3 13/13、v4 30/30、dialog/label/checkbox 回归、全量 107+ OK。

## 5.1 实施与验证（2026-12-15）

- 实现：`$root`/Panel 叶 part；根 targetId 用实例实际 prefixed id；根 part 值/模板根/字段注册表运行期 warn+skip；根 part 走 NestedPartStore 覆盖 rename/recreate/detach；`onControlIdChanged` 同步 M3 `cfg.id`。
- validator：读取 `part-types.json`，支持 `$root`/Panel、字段白名单、roots/child、`$root` 作用域、根值含 `parts` 负例；colors/box-shadow 逐字段 include/exclude。
- 测试：`test_cr_component_root_panel` **24/24**（Debug/Release）；全量回归 **108 OK / 0 FAILED**；validator ctest **43/43**；Release strict PASS。
- 交付：DLL `121fec92…`、validator `2d627666…`、schema `b8564190…`、part-types `758ae9f4…`；release/submodule 已同步。

## 6. 设计器协作

- 契约评审通过后，设计器接入“模板根”和 Panel 直接子控件行/幽灵/导出；
- **模板根包装层**：设计器对非容器根（如 Button）自动包一层透明 Panel；根 part 目标是包装后的模板根 Panel，不是原始 Button。需要原根控件属性时，把原控件作为直接子 Button part 暴露。引擎不创建包装层，只要求导出的模板根类型为 Panel。
- 当前设计器不导出 panel part 的行为保持不变，避免 validator 拒绝；
- 引擎交付后设计器复验 `auto=2/3`、strict、保存/重开/预览/导出，再各自维护 CR 状态。

## 7. 用户手册 / 文档（必须刷新）

- `docs/advanced/components.html` 5.9.5.1/5.9.5.2：
  - 新增根/Panel part 示例与 `$root` 说明；
  - **显式限制表**：首版目标类型 `panel`/`label`/`button`；根类型仅 `panel`；Dialog/Popup/WinFrame 根暂不支持；直接子控件/单层限制；未列出的叶类型暂不支持；
  - `$root` 作用域：仅 parts 描述符 id 特殊，组件模板直接子控件 id/part 名称不得使用，普通画布控件/实例 id 兼容；
  - 根 part 值是普通属性对象，禁止 `{parts}`；`{parts}` 只属于组件目标 part；
  - 非容器根包装 Panel 的规则：根 part 指向包装 Panel，原根控件通过直接子 part 暴露；
- `docs/appendix/declarative-syntax.html`：parts 描述符 `schema=panel`/`id=$root` 语法与限制；
- `docs/schema/declarative-ui.schema.json`：同步 `parts` 描述符，`schema` 说明补充首版白名单；
- 用户手册 Panel 控件章节补根 Panel 背景/边框/阴影的修改前后截图（按截图要求，使用可复现示例）；
- README 功能条目与测试说明同步首版限制，避免用户误以为任意控件/任意根都可 part。

## 8. 风险与开放问题

1. `$root` token：**已确认**。
2. 根/Panel 首版字段白名单：**已确认仅** `colors`/`border-visible`/`box-shadow`；`font`/`content-padding`/`corner-radius` 后续增量。
3. 叶 part 首版仅 `label/button/panel`：**已确认**；另立 CR 做“叶 part 类型注册表”（按控件类型定义字段白名单、内部 caption/子控件语义、validator/设计器 UI），不在 CR14003 内放开其他类型。
4. 根 part 在 M3 `EmbeddedConfigStore` 中的 `cfg.id` 使用实际实例 id；根改名时由 CR13002 `lastRegisteredId`/reindex 处理，是否需要额外 root marker 同步？
5. `$root` 作用域：**已按联合评审修订**（仅组件模板直接子控件 id/part 名称拒绝，普通画布/实例 id 兼容）。
6. 现有设计器“当前不导出 panel part”，契约确定后需要同步更新其校验/导出与 UI。

## 9. 评审确认

1. `$root` + `schema=panel` 契约：**已确认**。
2. 首版目标类型 `panel`/`label`/`button`、根仅 `panel`、字段白名单 `colors`/`border-visible`/`box-shadow`：**已确认**。
3. 嵌套路径 `encodeComponentPathSegment('P', partName)`（`P<len>:<partName>;`）、根 targetId=实例实际 id、`$root` 作用域（仅 parts.id；模板直接子控件/part 名称拒绝，画布/实例 id 兼容）：**已复审通过并实施**。
4. 待联合评审：CR14004 注册表格式/消费方式，以及 validator 负例/测试类型选择。
