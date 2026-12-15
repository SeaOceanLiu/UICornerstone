# CR20261211003 设计评审意见：组件实例部件覆盖（ComponentPart v3 / M3）

> 评审方：UICornerstone 引擎
> 评审日期：2026-12-11
> 评审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\14_通用内嵌控件能力扩展设计.md` v1.3 §5.9（2026-12-11）
> - `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261211003
> 依赖：CR20261211002（ControlPart v2）必须先稳定；M3 不在 M2 实施范围内
> 边界：本文只评审设计器设计与 CR 契约，不改设计器仓库。

## 1. 结论

**方向认可，暂不通过，需修订后复审。**

M3 的目标边界（只覆盖组件定义显式暴露的 `parts`，不做任意子树/任意路径覆盖）是正确的，和现有组件展开模型（`instantiateComponent` + `prefixIds`）可以衔接。但当前设计存在一个**语法错误级**问题（实例 props 示例）、一个**存储模型自相矛盾**问题（配置 key 是宿主还是目标）、以及 strict/schema 与 id 安全边界的落地缺口。按当前文本实施会直接产生不可用或跨实例误写的风险。

## 2. 阻塞项（P0）

### P0-1 实例 props 示例与现有语法不符

**证据**

- `src/LayoutParser.cpp:4507-4569`：`replacePlaceholders` 从**实例节点顶层同名字段**取值（`instanceJ.contains(name)`），不是从 `instanceJ["props"]` 取值。
- `docs/advanced/components.html:75`、`docs/appendix/declarative-syntax.html:444-470` 的实例示例也是顶层字段：
  ```json
  { "type": "SearchBar", "id": "topSearch", "placeholder": "输入关键词", "btnText": "搜索" }
  ```
- 设计 14 §5.9.1 的实例示例写成：
  ```json
  { "type": "MyCard", "props": { "title": "实例标题" }, "parts": { ... } }
  ```

**问题**

按现有引擎，`props` 对象不会参与 `{{ }}` 替换，`title` 也不会被读取；示例照抄会得到默认标题。若设计意图是引入新的 `props` 实例语法，则是对现有组件语法的破坏性变更，必须给出兼容/迁移方案。

**要求**

- 二选一：
  1. **推荐**：修正示例为顶层实例字段（`"title": "实例标题"`），并明确“实例 props 仍是顶层同名字段，`parts` 是新增的实例级部件覆盖”；
  2. 若确实要引入 `"props": {...}`：给出新旧语法并存规则、优先级、设计器导入/导出、现有布局迁移和回归；不要在 M3 里无声改变语义。
- CR20261211003 的契约/验收同步修正。

### P0-2 配置存储 key 自相矛盾：宿主 vs 目标

**证据**

- 设计 14 §5.4（M2）明确：`UIContext` 注册表 `Control* -> persist -> json`，配置挂在**宿主**上。
- 设计 14 §5.9.2 第 3 条却写：“应用后注册实例级 config（key 为**目标 `Control*`** / persist 路径），供目标 recreate 回放”。

**问题**

两种 key 的生命周期不同：
- 挂宿主（实例根）：目标被替换/重建时可重新按 `part.id` 解析并回放；但目标自身 `recreate()` 不会自动触发宿主应用。
- 挂目标：目标 `recreate()` 同指针可回放；但 `removeAllControls()`/组件重建/按钮替换后目标指针变化，配置随旧指针丢失，新目标没有配置。
- 若同时挂两处，会出现重复应用和优先级不确定。

**要求**

- 统一为**实例根（宿主）+ part 名称/持久化键**存储；应用时按 `instanceId + "__" + part.id` 重新解析目标。
- 明确回放触发点：
  1. `instantiateComponent` 展开完成、目标已注册后应用一次；
  2. 实例根 `create()`/`recreate()` 后重放全部 parts；
  3. 目标被替换（`removeAllControls`、组件重建、`recreateButtons` 等）后由宿主显式重放；
  4. 目标同指针 `recreate()` 时字段是否保留、是否需要重放，按控件实现给出结论并测试。
- 若仍要支持“目标级配置”，必须说明与宿主配置的合并/去重规则，并补目标替换测试；当前不建议。

### P0-3 `id` 前缀解析存在跨实例/跨层误写风险

**证据**

- `src/LayoutParser.cpp:4596-4613`：`prefixIds` 用 `prefix + "__" + originalId` 递归加前缀。
- `src/LayoutParser.cpp:4660-4663`：实例 id 缺省时用 `_comp_<name>` 前缀。
- `src/LayoutParser.cpp:2024-2028`：`FindControl` 是实例级 `controlsById` 的**全局 id 查找**，不做归属校验。
- 设计 14 §5.9.1 只写“禁止裸 id/点号路径”，没有限制 `__`。

**问题**

若 `part.id` 允许包含 `__`，外层实例的 `outerId + "__" + "innerId__child"` 可以解析到嵌套组件的深层子控件，绕过“外层实例不得跨级覆盖”的约束；若全局 id 重复，`FindControl` 可能命中另一个实例/另一棵树。这是比“目标不存在”更严重的误写风险。

**要求**

- `part.id` 必须是**单个稳定 token**：拒绝空串、点号、`__`、路径分隔符；`part` 名称同样限制字符集。
- 解析目标必须**限定在当前实例子树内**，并校验目标祖先链包含实例根；不要只用全局 `FindControl(fullId)` 就直接写。
- 明确嵌套边界：
  - 推荐：外层 `parts` 只能指向本组件模板的**直接子控件**；嵌套组件内部由内层实例自己的 `parts` 负责；
  - 若允许指向嵌套组件根，需单独定义并测试，但仍禁止穿透到其子控件。
- C3 增加负向断言：外层 part 指向嵌套子控件被拒绝/诊断，不写入。

### P0-4 strict/schema 对组件定义与实例完全跳过

**证据**

- `tools/LayoutValidator.cpp:400-419`：顶层 `components` 被 `isDynamicNodeKey` 跳过；只收集组件名。
- `tools/LayoutValidator.cpp:289`：`type` 命中组件名时直接 `return`，实例节点全部宽松放行。
- `docs/schema/declarative-ui.schema.json:1233-1236`：`components` 只是 `{"type":"object"}`，没有 `parts` 定义。
- 当前 `PropertyNames.h` 没有 `parts` 常量。

**问题**

设计 14 §5.9.2 第 5 条和 CR20261211003 验收 P6 宣称 `validate_layout --strict` 校验 `parts` 的 schema/id/include/exclude；按当前 validator，组件定义和实例都不会被检查，等于没有验收落点。

**要求**

- schema 增加：
  - `$defs/component-def`（`props`/`parts`/`template`）；
  - `$defs/component-part`（`id`、`schema`、`include`、`exclude`，可选 `propertyMap`）；
  - 实例节点 `parts` 的形态（键为 part 名，值为对象）。
- validator 增加：
  1. 组件定义 `parts` 元校验（`id` 非空/无 `__`/无点号/唯一、`schema` 已知、`include/exclude` 字符串数组）；
  2. `part.id` 必须能在模板（展开后）找到，且属于该组件的直接子控件（或按 P0-3 选定的边界）；
  3. 实例 `parts` 只能出现在组件实例节点上，普通控件出现 `parts` 报错；
  4. 实例 part 值按 `schema` + `include/exclude` 递归校验（与 CR20261211002 P0-8 共用实现）。
- 若本轮不实现上述 validator，必须从 CR20261211003 验收中删除 strict 相关承诺，改为“引擎运行时诊断”，不能保留不可验收项。

### P0-5 `parts` 定义自身的校验与 orphan 规则未定义

**问题**

设计 14 §5.9.1 只写“`id` 必须是模板内稳定子控件 id”“组件定义修改/重命名时更新 `parts.id` 或标记 orphan”，但没有定义：
- `parts` 名称（实例覆盖键）是否必须稳定、是否允许改名；
- `parts.id` 重复、指向不存在控件、指向容器/非直接子控件时的处理；
- `parts.schema` 与目标实际类型不匹配时的诊断；
- `include` 中出现未知字段、`exclude` 与 `include` 冲突时的优先级；
- 组件定义修改后，旧实例 `parts` 键仍存在但定义已删除时，是保留、警告还是清理。

**要求**

- 给出 `parts` 定义校验表和 orphan 策略：
  - `parts` 键：稳定标识、无点号/`__`、组件内唯一；
  - `parts.id`：模板内唯一、存在、类型匹配 `schema`；
  - 定义删除/改名：实例旧值保留但每次加载警告一次（或设计器迁移），不静默写到错误目标；
  - `include/exclude` 冲突：`exclude` 优先（与 M2 一致），并诊断一次。
- 明确这些检查在引擎 parser、validator、设计器编辑期分别由谁负责。

### P0-6 合并顺序与字体继承/主题的交互

**问题**

设计 14 §5.9.1 写“模板默认值 → 组件 props/`{{ }}` 替换 → 实例 `parts` → 运行期 API”，但没有把 M2 已有的优先级矩阵（主题、宿主键、inner wins、主题晚应用）接进来。尤其：
- `instantiateComponent` 内应用 parts 发生在 `parseLayout` 的 `resolveFontInheritance` 之前（`src/LayoutParser.cpp:180`），P0-5（CR11002）同样的字体覆盖风险存在；
- 主题晚于 LoadLayout 时，parts 的颜色/字体可能被主题覆盖；
- 实例 `props` 替换出的 caption 与 `parts.caption` 谁赢需要明确（应为 parts 后写、inner wins）。

**要求**

- 在 §5.9 增加 M3 优先级矩阵：主题/默认 → 模板 → props 替换 → 实例 parts → 运行期 API；主题晚应用不得覆盖 parts 显式值。
- parts 的字体应用标记显式或放到 `resolveFontInheritance` 之后。
- 测试覆盖：props 与 parts 同字段、主题晚应用、父字体继承、实例根/子控件 recreate。

### P0-7 目标重建/替换时的配置回放未定义

**问题**

§5.9.2 说“供目标 recreate 回放”，但没有区分：
- 目标同指针 `recreate()`（setRect/字体 setter）；
- 目标被 `removeAllControls`/组件重建替换（指针变化）；
- 实例根整体重建（旧配置 key 失效）。

**要求**

- 与 P0-2 一起给出统一模型：配置挂实例根，目标替换后由实例根重放；目标同指针 recreate 由字段保留或显式重放；实例根销毁时清理配置。
- 增加测试：组件实例根重建、目标子控件被移除再创建、实例 `parts` 仍生效且不重复应用。

### P0-8 CR 验收编号不统一

**问题**

- 14 号文档 §5.9.4 用 C1~C8；
- CR20261211003 用 P1~P6；
- CR20261211002 又引用 D1~D8（见该 CR 评审 P0-9）。
三套编号没有映射，验收时无法判断“P6 是否等于 C8”。

**要求**

- 以 14 号文档编号为准，CR 里写“P1=C1、P2=C3…”或直接复用 C1~C8；删除重复编号。
- 每个验收项写清引擎侧/设计器侧责任与断言。

## 3. 重要建议（P1）

1. **实例 props 语法文档同步**：若维持顶层字段，`docs/advanced/components.html`、`docs/appendix/declarative-syntax.html`、用户手册和设计器导出都要明确“实例 props 不是嵌套 `props` 对象”；避免设计器实现时再引入第二套语法。
2. **`parts` 持久化位置**：实例节点顶层 `parts`、设计器 `extended["parts"]`、导出 C/C++ 的映射要写清；`parts` 不应写回组件定义，也不应进入 `props`。
3. **`parts` 与 `props` 的职责边界**：`props` 是组件作者显式声明的参数；`parts` 是作者显式暴露的可覆盖部件。二者不能互相替代；文档要给出“何时用 props、何时用 parts”的准则。
4. **幽灵展开（ghost）**：设计器 `buildGhostNode` 应用实例 `parts` 时，必须与引擎合并顺序一致（模板 → props → parts），并保证多实例隔离；建议用同一份合并函数/测试向量，避免画布与运行期不一致。
5. **多选 gate**：只有所有选中实例都解析到同类型 part 才可写；目标缺失/类型不符只读；诊断一次。设计已写，补设计器测试。
6. **`parts` 值不要缓存 `Control*`**：设计已写；补充“ghost 映射每次重建”与“实例切换/撤销后不悬垂”的测试。
7. **组件编辑模式的 parts 声明 UI**：选择模板子控件 + 勾选允许字段；要限制不能选择嵌套组件内部控件（除非 P0-3 明确允许嵌套根），并在 UI 上提示“只影响本组件实例”。
8. **诊断**：未知 part 名、part.id 不存在、类型不符、字段被 exclude、实例根缺失，各诊断一次并带实例 id/组件名/part 名；避免每帧刷日志。
9. **用户手册与截图**：M3 涉及组件实例属性面板/画布 WYSIWYG，按 AGENTS 用户手册要求补默认外观与覆盖前后对比截图；设计 14 §6 目前没有手册更新计划，需补。
10. **性能**：parts 解析/应用只在加载与重建路径，避免每帧 `FindControl`；设计器 side 也不要每帧重建 ghost。补大组件/多实例的基准或至少复杂度说明。
11. **M3 与 M2 的依赖**：CR20261211003 应明确“M2 ControlPart v2 稳定后再启动”，并引用 CR20261211002 的最终契约版本；不要在两份 CR 中各自定义一份 `parts` schema。
12. **非目标复核**：M3 不做任意子树/任意路径、不做 `ownership:"instance"` 的边界正确；建议在 §5.9 开头再强调一次“只覆盖显式 parts”，避免设计器实现滑向任意树编辑。

## 4. 通过门槛

修订 14 号文档 §5.9 与 CR20261211003 后满足以下条件，引擎同意进入 M3 实施（且 M2 已稳定）：

1. 实例 props 语法修正/兼容方案明确（P0-1）；
2. 配置统一挂实例根，目标解析/回放/替换规则完整（P0-2/P0-7）；
3. `part.id` 字符集、实例子树归属、嵌套边界与负向测试（P0-3）；
4. 组件定义/实例 `parts` 的 schema 与 validator 落点（P0-4）；
5. `parts` 定义校验与 orphan 策略（P0-5）；
6. M3 优先级矩阵、字体继承、主题晚应用（P0-6）；
7. 验收编号统一并映射到 C1~C8（P0-8）；
8. 设计器模型/导出/ghost/多选/手册计划补齐（P1）。

## 5. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-11 | 引擎评审 CR20261211003 / 设计 14 v1.3 §5.9：方向认可；列出 P0-1~P0-8 与 P1 建议；结论为需修订后复审，M3 待 M2 稳定后实施 |
