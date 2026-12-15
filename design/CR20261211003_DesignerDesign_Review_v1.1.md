# CR20261211003 设计复审意见（v1.1）：ComponentPart v3 / M3

> 评审方：UICornerstone 引擎
> 复审日期：2026-12-11
> 复审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\14_通用内嵌控件能力扩展设计.md` v1.4 §7（2026-12-11）
> - `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261211003“设计 v1.4 修订：待复审”
> 依赖：CR20261211002 / CR20261203005（M2 稳定后）
> 上一版意见：`design/CR20261211003_DesignerDesign_Review.md`

## 1. 结论

**通过（附实施注意），可进入 M3 实施准备，但必须排在 M2 稳定之后。**

v1.4 对上一轮 P0-1~P0-8 的响应到位：实例 props 改回顶层字段、配置挂实例根、`part.id` 单 token/直接子控件/实例子树校验、component-def/component-part schema、orphan 策略、合并顺序、目标重建回放、C1~C8 编号均已明确。

仍有 3 项实施注意（R1~R3），以及 1 项与 13 号门禁的依赖关系需要记录。没有新的架构级阻断。

## 2. 上一轮 P0 复核

| 上轮项 | v1.4 落点 | 复核 |
|---|---|---|
| P0-1 实例 props 语法 | §7.1 明确沿用顶层字段，示例已改 | 已响应 |
| P0-2 配置挂宿主 vs 目标 | §7.1/§7.2 统一“实例根 + part 名称” | 已响应 |
| P0-3 part.id 前缀/跨实例 | §7.1/§7.3 单 token、直接子控件、实例子树、禁止跨级 | 已响应 |
| P0-4 组件/实例 strict 跳过 | §7.4 component-def/component-part + validator 校验项 | 已响应；字段表见 R2 |
| P0-5 parts 定义/orphan | §7.1/§7.4 名称稳定、唯一、旧值保留+警告/迁移 | 已响应；策略确定性见 R3 |
| P0-6 合并顺序/字体/主题 | §7.1 优先级 + §7.2 字体/主题 | 已响应；主题显式值见 R3 |
| P0-7 目标重建/替换回放 | §7.1/§7.2 实例根重放、目标替换重解析 | 已响应；同指针重建语义见 R1 |
| P0-8 验收编号 | §7.5 C1~C8，CR 写 C1~C8 | 已响应 |

## 3. 实施注意

### R1. “目标同指针 recreate 按字段保留或显式重放”需要确定一种

v1.4 §7.2 第 3 条写“目标同指针 recreate 按字段保留或显式重放，测试固化”。这不是一个确定的实现语义：

- `Label::setFont`/`setFontSize` 会触发 `recreate()`（`src/Label.cpp:578-606`），但字段本身保留；
- 若目标 `create()` 会从主题/默认值重置某字段，则只靠“字段保留”不够；
- 若每次同指针 recreate 都重放，必须防止 `applyingEmbedded` 递归和重复写。

**要求**：在 §7.2 明确选择：

- 推荐：**同指针 recreate 不自动重放**，因为 setter 已写入字段；只有目标被替换/移除再创建、实例根 create/recreate、主题晚应用才重放。若某控件 create 会重置字段，则由该控件的 create 末尾显式调用 `applyEmbeddedConfigs(host)` 作为例外，并列出清单。

并把 C4/C6 的断言写成可判定行为，而不是“保留或重放均可”。

### R2. component-part 字段表与实例 parts 的 strict 形态仍需补全

v1.4 §7.4 定义了 `$defs/component-def` 与 `$defs/component-part`，但没有列出 `component-part` 的字段约束：

- `schema` 必须是已知 `$defs` 且能映射运行时类型；
- `include`/`exclude` 的字段子集如何与目标 `schema` 校验；
- 实例 `parts` 的值对象是否允许 `type`/`id`/`rect` 等宿主字段；
- 普通控件误写 `parts` 的诊断级别；
- `part-label`/`part-button` 与 M2 的 part schema 如何复用，避免两套定义。

**要求**：在 §7.4 增加一张最小字段表，并明确“M3 复用 M2 的 part-label/part-button，不另建一套字段解释器”。validator 需要同时校验定义期 `component-part` 和实例期 `parts` 值；C6/C8 要覆盖“实例 parts 含未 include 字段/宿主字段”的负向用例。

另：`part.id` 已禁止 `__`，但模板内直接子控件的 `id` 本身若含 `__`，`part.id` 将无法表达（前缀后用 `__` 分隔）。建议 validator 同时要求被暴露的直接子控件 id 满足单 token，或在契约中明确前缀分隔符不允许出现在模板 id 中。

### R3. orphan 与主题显式值仍然偏“或”，需要确定性

**orphan**：§7.4 写“实例旧值保留但每次加载警告一次，或设计器迁移”。建议确定：

- 引擎加载期：part 名称在定义中不存在 → 保留实例值、警告一次、不应用；
- part 名称存在但 `part.id` 目标不存在 → 警告一次、不写；
- 设计器编辑期：定义删除/改名 → 迁移或标记 orphan，由设计器负责，不依赖引擎猜测旧 id；
- 组件定义版本变化时，不静默把旧值写到同名但类型不同的目标。

**主题**：与 CR11002 R2 相同，`ThemeRuntime::captureExplicitFromJson` 只捕获布局 JSON 节点；M3 的 parts 值不在目标节点的 JSON 中，applier 必须调用 `recordExplicit*` 或在主题后重放，否则“主题晚应用不得覆盖 parts 显式值”没有实现落点。C8 需要补 ThemeRuntime 断言。

**2026-12-11 后续复核：R1~R3 已闭环。**

- 设计 14 v1.4 §7.2 已改为“目标同指针 recreate 不自动重放”；只有目标替换/移除再创建、实例根重建、主题晚应用才重放。
- §7.4 已补 component-part 字段表（按目标 schema 的 include/exclude 生成），并明确模板直接子控件 id 不得含 `__`。
- §7.1/§7.4 已把 orphan 定为“旧值保留并每次加载警告一次，设计器显式迁移”；主题显式值要求 `recordExplicit*`。
- 结论：设计层无新增阻断；CR11003 保持“通过（附实施注意）”。M3 引擎实现已交付（DLL `a736f457…`、全量 104 OK）；设计器待 parts 声明/属性组/幽灵联调。
- 2026-12-12 补丁：空 part / font.size 覆盖导致的预览 AV 已修复（parts 延迟到 DeferRecreate 退出后应用；空 part 为 no-op），DLL 更新为 `52e22cc8…`，`test_cr_component_parts` 13/13；设计器可继续联调。

## 4. 13 号门禁与 M3

- M3 与 13 号 `context-menu-id`（G4）没有直接技术依赖；13 号文档当前状态过时，需按 `design/13_标准加载器兼容性缺口_评审意见.md` 刷新。
- CR20261211003 的启动条件应写成：M2 稳定 + 13 号门禁结论已明确（G4 另立 CR 或明确移出本门禁），不要把 13 号全部缺口作为 M3 的实现范围。
- 不建议在 M3 中顺带实现 `context-menu-id` 或槽控件缺口；保持 CR 边界。

## 5. 验收补充

- C1：同时覆盖 `caption` 来自 props 替换与 parts 覆盖的优先级（parts 后写）。
- C2：多实例隔离 + 实例根无 id（`_comp_<name>` 前缀）的行为。
- C3：外层 part 指向嵌套子控件被拒绝；指向嵌套组件根（若允许）单独断言。
- C4：实例根 recreate、目标同指针 recreate、目标被移除再创建三种路径分别断言。
- C6：part 名称不存在、part.id 不存在、类型不符、orphan、未 include 字段各诊断一次。
- C8：strict 校验 component-def/component-part/实例 parts；主题晚应用显式值；M2 回归。

## 6. 通过口径

R1 明确同指针 recreate 语义；R2 补 component-part 字段表并复用 M2 part schema；R3 明确 orphan/主题显式值落点。满足后 CR20261211003 可按“设计复审通过（附实施注意）”进入 M3 实施准备，但实际实施仍需 M2 稳定和 13 号门禁结论。

## 7. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.1 | 2026-12-11 | 复审设计 14 v1.4 §7 / CR11003 修订：上一轮 P0 已响应；结论通过（附实施注意）；R1 同指针 recreate、R2 component-part 字段表、R3 orphan/主题显式值；记录 13 号门禁依赖 |
