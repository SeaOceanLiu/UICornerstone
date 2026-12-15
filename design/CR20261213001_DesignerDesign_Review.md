# CR20261213001 设计评审：嵌套组件部件覆盖（ComponentPart v4）

> 评审方：UICornerstone 引擎
> 评审日期：2026-12-13
> 评审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\17_嵌套组件部件覆盖设计.md` v1.0（2026-12-13）
> - `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261213001
> 关联：CR20261211003（M3）、`design/14_通用内嵌控件能力扩展设计.md`、`design/ComponentSystem_Design.md`
> 状态：**v1.0 首轮意见（已被 v1.1 复审取代，见 `CR20261213001_DesignerDesign_Review_v1.1.md`）**

## 1. 结论

嵌套组件部件覆盖的方向正确，A/B 场景、每层直接子控件、part 路径身份、设计器分组树和 N1~N10 测试方向均可保留。

但当前 v1.0 还不足以直接进入实施，主要缺口是：

1. **运行期嵌套覆盖的保存与回放机制没有定义**；“解析前注入子实例 JSON”只能覆盖首次加载，不能证明 N8 的“内层实例/目标控件替换后重放”。
2. **组件目标 part 不是现有 `EmbeddedConfig` 模型能表达的**；必须明确组件目标 part 是结构性嵌套配置，不能走 `makeComponentPartConfig`/`applyEmbeddedConfigTo`。
3. **嵌套合并/注入顺序、深合并规则和占位符语义未定义**，容易与现有 `replacePlaceholders`/`prefixIds`/模板默认 parts 冲突。
4. **validator/schema 的递归规则、错误级别、深度/循环/orphan 策略未落到可判定项**；当前 validator 仍硬编码 label/button 和直接子控件。

建议按本文 P0 补齐后提交 v1.1 复审；P1 可在同一版一并明确。

## 2. 认可的设计点

- 每层仍只指向该组件模板的直接子控件，不引入任意跨层路径；
- 用 part 名/实例 id 组成稳定路径，禁止类型、序号、caption 作为身份；
- 内层组件由自己的 parts 递归负责，外层只组合，不穿透未声明目标；
- 组件 A/B 示例清楚，B 实例通过 `inst_A_1.parts.btn1` 表达覆盖，语义直观；
- 设计器“嵌套分组树 + 叶子复用通用动态行 + 默认折叠”方向合理；
- 多选只允许相同 part 路径、orphan 旧值保留、不写错目标，符合 M3 既有原则；
- 非目标明确排除任意跨层路径和普通控件 `parts`。

## 3. P0 阻断项

### P0-1 运行期存储/回放没有闭环，N8 的“目标替换”无法成立

设计 §4.3 推荐“在 `parseControl` 展开 B 模板前，把外层 part 值深合并到对应直接子组件实例 JSON”。这只能保证**本次解析**的 A 实例拿到嵌套 parts：

- A 的 parts 在 A 实例化时注册到 A 实例根（`EmbeddedConfigStore` 以 `Control*` 为键）；A 根指针不变时字段可保留；
- 但设计 N8 还要求“内层实例/目标控件替换后重放”。当前 M3 `EmbeddedConfigStore` 按 host/target 指针保存，target 替换后只能靠 `resolveTarget(host, cfg)` 重新查 id；而 `UIContext::applyEmbeddedConfigs()` 只被 Dialog/WinFrame/ColorPicker 等少数宿主 create 路径调用，普通组件根（通常是 Panel）不会自动调用；
- 现有 M3 也可能存在同类边界：直接把 out-of-line 的 target 替换后，不会自动重放；M4 若把 N8 写成验收，需要新增稳定路径存储或通用回放钩子，不能只靠“注入 JSON”。

**要求**：在 §4 增加确定的运行期模型，至少回答：

- 嵌套覆盖值存在哪里（外层实例根/UIContext/新的 `NestedPartStore`），key 是什么（外层实例 id + part 路径？指针？）；
- 外层实例根 create/recreate、A 实例根 create/recreate、A 内目标控件替换/移除再创建分别由谁触发重放；
- target 缺失时保留配置、警告一次、跳过还是清除；
- 如果本 CR 不实现“目标控件替换后重放”，必须从 N8/CR 验收中移除，另立 CR，不能继续写“必须重放”。

推荐方向（供评审）：

- 保留“解析前注入”作为首次构建；
- 在 `UIContext` 增加 `NestedPartStore`，以**外层实例根 + 规范化 part 路径**为 key 保存 JSON；
- 在组件根（或 parser 注册的组件宿主）create/recreate 后，按稳定路径重新解析全 id 并应用到叶子；目标缺失只警告；
- 与 M3 的 `EmbeddedConfigStore` 生命周期解耦，避免 target 指针替换后丢失。

### P0-2 组件目标 part 的模型未定义，当前实现会走错路径

设计示例 B：

```json
"parts": {
  "inst_A_1": { "id": "inst_A_1", "schema": "A" }
}
```

但当前 M3 实现是：

- `LayoutParser::applyComponentParts()` 只允许 `schema == label/button`；
- 所有 part 都调用 `makeComponentPartConfig()`，生成 `EmbeddedConfig`；
- `UIContext::applyEmbeddedConfigTo()` 用 `schemaMatches()` 判断，未知 schema 默认返回 true；
- 组件目标 part 的 `parts` 字段没有 `EmbeddedConfig` 语义，无法被 `applyObject()` 正确应用，且可能在 B 实例根注册一个错误的 config。

**要求**明确组件目标 part 的独立模型：

1. 组件目标 part **只能是结构注入**，不能走 `makeComponentPartConfig`/`applyEmbeddedConfigTo`；
2. B 实例的 `applyComponentParts` 遇到 `schema` 为已知组件名时必须跳过 leaf config 注册/应用，只使用预处理阶段注入的值；
3. `schema` 必须与直接子节点的 `type`（组件名）完全匹配；不能把组件名当未知 schema 而默认通过；
4. 组件目标 part 描述符允许哪些字段？建议 v4 明确仅 `id` + `schema`；`include`/`exclude`/`propertyMap` 禁止或定义独立语义，否则会与 A 自己的 part allowlist 混淆；
5. 组件目标 part 值允许哪些字段？建议 v4 只允许 `{ "parts": { ... } }`，禁止同时出现 `caption`/`colors`/`rect`/`id` 等 leaf 字段；空 `parts:{}` 是 no-op；
6. 组件目标 part 是否允许 `schema` 为当前组件自身（递归自引用）？需与 cycle 检测一起定义。

### P0-3 嵌套合并/注入顺序与深合并规则未落到可执行算法

设计 §4.3 只写“推荐实现：在 parseControl 展开 B 模板前，把外层 part 值深合并到对应直接子组件实例 JSON”，但没有定义：

- 合并发生在 `replacePlaceholders` 之前还是之后？B 模板 A 实例的默认 `parts` 中若有 `{{prop}}`，外层注入值是否也参与占位符替换？
- 合并发生在 `prefixIds` 之前还是之后？part 描述符的 `id` 是未前缀 id，外层键也是未前缀 part 名；若在 prefix 后合并，需要反向映射；
- B 模板中 A 实例已有 `parts`（模板默认）时，与外层 B 实例 `parts` 的深合并顺序；
- 对象深合并的数组/标量/null 规则（`font.style` 数组、`colors` 对象、`rect` 对象）；
- 重复目标/同一 id 出现多次、模板中找不到 part.id、id 冲突时的行为；
- 注入后是否还要把外层 part 从 B 实例 `parts` 中移除/标记，避免 B 的 `applyComponentParts` 二次处理；
- 不写回模板、多实例隔离的验证。

**要求**在 §4 给出伪代码或步骤表，建议明确：

```text
1. copy B template
2. replace placeholders (B props/instance)
3. for each B part where schema is a component:
     find direct child node by part.id (unprefixed)
     merge child.parts (template default) <- outer value.parts (instance wins)
         object: recursive merge; array/scalar: replace; null: reject in v4
4. prefixIds
5. parseControl(expanded)
6. B applyComponentParts: skip component-target parts (already injected)
```

并明确：注入值不写回模板/定义；多实例按实例 JSON 独立合并；`parts:{}` no-op；同一 part 只注入一次。

### P0-4 validator/schema 递归规则与错误级别未定义

当前 `LayoutValidator` 的实际限制：

- `validateComponentDefinitions()` 从 `template.children` 建立直接子控件 id→type，只接受 `schema == label/button`；组件名 schema 会被直接判错；
- `validateComponentInstances()` 对实例 `parts` 用 fake `x-embedded-control` + `validateEmbeddedPart()`，没有递归 `parts`，也没有按目标组件的 parts 定义递归；
- 组件模板内部的默认 `parts`（B 模板 A 实例上的默认覆盖）不在实例遍历路径内，需单独递归校验；
- 没有组件图循环/嵌套深度/嵌套 orphan 的检查；
- 推导出的 part 值 `parts` 字段会被当作未知字段拒绝。

**要求**在 §4.2/§6 增加一张可判定的校验表，至少包含：

| 规则 | 级别/行为 |
|---|---|
| `schema` 是已知组件名/已知 widget schema | 未知 Error |
| 组件目标必须是模板直接子组件实例 | Error |
| `schema` 与直接子节点 type 精确匹配 | Error |
| 嵌套 `parts` 键必须存在于目标组件 parts 声明 | Error（或明确 Warning + strict 行为） |
| 叶子 part 值字段必须满足目标 part include/exclude | Error |
| `parts` 不允许出现在叶子 part 值/普通控件 | Error |
| 组件目标 part 的描述符禁止字段（如 include/exclude） | Error |
| 深度上限（建议明确数值，如 8/16） | Error |
| 组件图/parts 递归循环 | Error，带路径 |
| orphan/目标缺失/改名 | 运行时 Warning + 旧值保留；validator 明确 Error 或 Warning |

同时明确 JSON Schema 与语义校验的分工：组件的 `schema` 是动态名字，不能只靠静态 enum；schema 可保持字符串，validator 做组件表/递归检查。需同步 `docs/schema/declarative-ui.schema.json`。

### P0-5 组件模板默认“嵌套 parts”未纳入验收

设计 §3.4 的优先级包含“B 模板中 A 实例的 parts（如有，作为实例默认）”，但没有用例覆盖：

- B 模板 A 实例默认 `parts.btn1.colors.red`，B 实例仅覆盖 `btn1.caption`，最终两者并存；
- B 模板默认 parts 本身也要通过 validator 递归校验；
- 模板默认值中的占位符替换顺序；
- 模板默认值 + 外层实例值 + A 模板值 + 运行期 API 的优先级。

如果 v4 暂不支持模板中的嵌套默认 parts，必须在 §3.4/非目标中明确删除该优先级，不能只留一句“如有”。

## 4. P1 实施注意

### P1-1 component 目标 part 的 include/exclude/propertyMap 语义

建议 v4 明确禁止组件目标 part 的 `include`/`exclude`/`propertyMap`，嵌套字段由目标组件自己的 part 声明控制；若未来要限制“只允许暴露 A 的一部分”，另立 `nested include/exclude` 设计。否则 validator 无法解释 B part 的 include 是过滤 A 的 part 名还是过滤 A 的叶子字段。

### P1-2 占位符与值类型

明确嵌套 `parts` 值是否参与 B 模板的 `{{prop}}` 替换：

- 若支持，需在合并前/后统一替换，并防止用户值被二次替换；
- 若不支持，文档需写明嵌套覆盖值是字面量；validator 对含 `{{` 的字符串按普通字符串处理还是拒绝。

### P1-3 诊断路径与去重

统一诊断路径格式（建议 `b_1.inst_A_1.btn1.colors`），每层/每实例最多一次；运行时 `warnOnce` 的 key 需包含外层实例 id + 路径，不能只用 part 名，否则两个 B 实例会互相吞警告。

### P1-4 测试矩阵不足

设计只写“引擎专项按 C1~C12 扩展”，但未列出实际用例。建议补引擎 C1~C16（至少）：

- A/B 两级、C→B→A 三级；
- 两个 B 实例、同一 A 模板两实例隔离；
- 模板默认 parts + 实例 parts 深合并；
- 顶层/父链/多 root/实例根 recreate；
- 内层目标替换（若保留 N8）；
- 嵌套 part 未声明、组件名未知、类型不匹配、跨层路径、普通控件 parts、include/exclude 违规；
- 深度/循环边界；
- 主题晚应用、导出/保存重开、M3 回归。

N1~N10 是设计器手工用例，不能替代引擎自动化负例/回归。

### P1-5 用户手册与导出

§8 只写“更新用户文档”。需要明确：

- `docs/advanced/components.html` 增加嵌套 parts 示例和路径规则；
- 说明不新增 CABI/Binding 属性，C/C++ 导出仍通过实例 JSON `parts`；
- 是否需要截图（嵌套设计师面板/幽灵效果）由设计器截图规范决定；
- 更新 schema 说明、属性速查/组件章节。

### P1-6 深度/循环常量与错误恢复

明确深度上限的具体数值和超限行为（跳过该 part/整份布局失败？），循环检测在 parser 与 validator 各一份还是共享；错误后是否保留已应用的浅层覆盖，保证不半写坏树。

## 5. 建议的修订顺序

1. 先补 **P0-1 运行期存储/回放模型**，决定 N8 是否在本 CR 范围；
2. 补 **P0-2 组件目标 part 模型**，明确跳过 `EmbeddedConfig` 的边界；
3. 补 **P0-3 合并算法**和 **P0-4 校验表**；
4. 确认模板默认 parts（P0-5）是否在 v4 范围内；
5. 补 P1 测试矩阵/文档/诊断；
6. 提交 v1.1 复审，再进入引擎实施。

## 6. 通过口径

- P0-1：给出稳定的嵌套覆盖存储与回放/或明确缩窄 N8；
- P0-2：组件目标 part 不再走 leaf `EmbeddedConfig`，字段/值/目标匹配规则确定；
- P0-3：注入顺序与深合并算法可执行；
- P0-4：validator 递归表、深度/循环/orphan 级别确定；
- P0-5：模板默认 parts 支持或明确排除；
- P1 可在实施阶段落地，但测试矩阵与用户文档计划需在 v1.1 补全。

满足后 CR20261213001 可进入实施准备；否则不建议直接修改引擎。

## 7. 评审记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-13 | 首次评审设计 17 v1.0：方向通过；P0-1 运行期回放、P0-2 组件目标模型、P0-3 合并算法、P0-4 validator 递归、P0-5 模板默认 parts；结论需修订后复审 |
