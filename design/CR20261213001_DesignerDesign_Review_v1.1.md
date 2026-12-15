# CR20261213001 设计复审意见（v1.1）：嵌套组件部件覆盖（ComponentPart v4）

> 评审方：UICornerstone 引擎
> 复审日期：2026-12-13
> 复审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\17_嵌套组件部件覆盖设计.md` v1.1（2026-12-13）
> - `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261213001
> 上一版意见：`design/CR20261213001_DesignerDesign_Review.md`
> 状态：**通过（附实施注意）**；可进入实施准备，实施前建议把 R1~R4 写成可判定规则。

## 1. 结论

v1.1 已逐项闭环上一轮 P0：

- 运行期重放缩窄到 CR20261213002，v4 不再承诺 target 替换/recreate 自动重放；
- 组件目标 part 独立建模，明确只允许 `{id,schema}` 与 `{parts}`；
- 结构注入顺序、深合并、null/数组规则、重复目标与二次应用边界已固定；
- validator 增加递归表、深度 8、循环、模板默认 parts 与错误级别；
- B 模板默认嵌套 parts 纳入 v4，并有 N5b/C4/C5。

结论：**通过（附实施注意）**，可进入 CR20261213001 实施准备。以下 R1~R6 不构成架构阻断，但必须在实现/验收中落成可判定行为；其中 R1 若不明确，会影响 N6/C7 的 strict 结果。

## 2. 上一轮 P0 复核

| 上轮 P0 | v1.1 落点 | 复核 |
|---|---|---|
| P0-1 运行期存储/回放 | §5 明确 v4 只做首次加载/设计器编辑/重开/预览/导出；N8 移 CR20261213002 | **已闭环**；CR13002 独立 open，v4 不宣称运行时重放 |
| P0-2 组件目标 part 模型 | §3.4 仅 `{id,schema}` + `{parts}`；禁止 include/exclude/propertyMap/leaf 字段；§4 步骤 6 跳过 leaf EmbeddedConfig | **已闭环** |
| P0-3 合并/注入算法 | §4 固定 copy → replacePlaceholders → 合并模板默认/实例 parts → prefixIds → parseControl；对象递归、数组/标量替换、null 拒绝、同一 part 只注入一次 | **已闭环** |
| P0-4 validator/schema | §6 分工 + 校验表；组件名语义校验、递归、深度 8、循环、模板默认 parts、错误恢复 | **已闭环**；R1/R3 需细化级别/入口 |
| P0-5 模板默认 parts | §3.5/§4 纳入深合并；`{{B prop}}` 在模板层替换；实例值字面量；N5b/C4/C5 | **已闭环** |

## 3. 实施注意

### R1. orphan/改名/目标缺失的 Error/Warning 级别需要统一

v1.1 §6.2 同时存在：

- `嵌套 part 名不在目标组件 parts 声明` → **Error**；
- `运行期 target 缺失/改名/orphan` → **Warning 一次，旧值保留**；
- N6 又写“part 改名/目标缺失：诊断一次、旧值保留、不写错目标”。

当 A 的 part 被改名后，B 实例旧嵌套键既是“未在目标组件 parts 声明”，也是“orphan”，两者级别冲突。建议明确：

- **结构/定义期**（validator 能静态判定的未知 part、未知组件名、type 不匹配、非法字段）→ Error；strict 失败；
- **运行期 target 缺失**（控制树实际找不到 id，但 JSON 结构合法）→ Warning 一次 + 保留配置 + 跳过应用；
- **实例旧值 orphan**：validator 按“未声明嵌套 part”Error；设计器负责迁移，旧值保留但不保证 strict PASS；
- 若要允许 orphan 布局 strict PASS，则必须把对应 validator 项改为 Warning，并明确 strict 下是否仍失败（当前 strict 会把 WARN 当 ERROR，需单独定义例外）。

请把 N6 拆成“结构 orphan（Error）”与“运行期 target missing（Warning）”两条，避免实现时各写一套。

### R2. C15 的“主题晚应用如支持”需要变成确定项

§6.2/§8.1 中 C15 写“主题晚应用不覆盖显式嵌套值（如支持）”。这不是可验收的二元断言：

- 若 v4 承诺主题晚应用不覆盖，则需要明确嵌套 leaf 值走 M3 的 `recordExplicit*` / `ThemeRuntime` 路径，并加 C15 断言；
- 若不承诺，删除 C15 或标为 known limitation，不能保留“如支持”作为通过条件。

建议 v4 将其定为**承诺项**：嵌套值通过 A 的 parts applier 进入 `EmbeddedConfig` 后应与 M3 一样记录显式值；C15 写成固定断言。

### R3. `applyComponentParts` 的“跳过组件目标”要有防二次应用测试

§4 步骤 6 规定 B 的 `applyComponentParts` 遇到已知组件 schema 必须跳过；实现时还需保证：

- 不调用 `makeComponentPartConfig()`；
- 不把 `{parts:...}` 注册到 B 实例根的 `EmbeddedConfigStore`；
- 不重复注入 A 实例 JSON；
- B 实例根若还有 leaf part，仍按 M3 正常应用。

建议在 C1/C2 之外加一条引擎断言/日志检查：组件目标 part 只产生一次结构注入、没有 leaf config 注册（可通过调试计数或行为断言，如 A 内部只应用一次、无 warning）。

### R4. 模板默认 parts 的 validator 入口要明确

§6.2 要求“B 模板默认 parts 不合法 Error”，但当前 validator 的实例遍历只覆盖 `controls`/`dialogs`，不覆盖 `components` 定义内部模板。实现时需要明确：

- B 定义 `template` 中 A 实例的默认 `parts` 由 `validateComponentDefinitions()` 递归进入；
- 递归时使用 A 的 parts 表，而不是 B 的；
- 模板默认 parts 的 `{{prop}}` 在 validator 侧是否允许（建议允许字符串，模板解析期替换）；
- B 模板默认 parts 与 B 实例嵌套 parts 使用同一套深度/循环计数。

### R5. 诊断去重 key 必须带外层实例 id + 完整路径

§2 已定义路径，但实现 `warnOnce` 时需确保 key 不是仅 part 名。建议：

```text
hostInstanceId + "." + partPath + "." + leafField
```

两个 B 实例的同一路径缺失应各警告一次，不能互相吞掉；同一实例同一路径重复加载可去重。

### R6. CR20261213002 的实施边界

v4 的拆分是正确的，但需保持：

- v4 文档/用户手册不得再写“目标替换后自动重放”；
- N8 不得作为 v4 失败项；
- CR20261213002 需要独立设计（稳定路径存储、组件根回放钩子、target 缺失保留配置），不能在本 CR 中顺手承诺；
- v4 的 C1~C16 只验证首次加载/设计器编辑/重开/导出，不测 target 替换后的运行期重放（可记录 known limitation）。

## 4. 验收补充

在 v1.1 的 C1~C16 基础上建议补：

- C2b：B 实例 A 目标 part 不注册 leaf config、不产生二次应用；
- C4b：B 模板默认 parts 通过 validator 递归；模板默认与 B 实例深合并后字段级断言；
- C7b：结构 orphan（Error）与运行期 target missing（Warning）分别断言；
- C15：主题晚应用固定断言，或删除；
- C16：M3 直接 parts、Dialog/ConfirmPopup、CheckBox caption、全量回归不降级。

## 5. 通过口径

v1.1 已满足 P0 架构要求；R1~R6 在实施前落成明确规则即可进入实现。若 R1 的 orphan 级别未统一，C7/N6 与 strict 验收会出现实现分歧；R2 未定则 C15 不可判定。

## 6. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-13 | 首轮评审：需修订后复审；5 项 P0 |
| v1.1 | 2026-12-13 | 复审设计 17 v1.1：P0 已闭环；结论通过（附实施注意）；R1 orphan 级别、R2 C15 主题、R3 二次应用、R4 模板默认 parts validator、R5 诊断 key、R6 CR13002 边界 |
