# CR20261211002 设计复审意见（v1.1）：ControlPart v2 Dialog 按钮 fixture

> 评审方：UICornerstone 引擎
> 复审日期：2026-12-11
> 复审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\14_通用内嵌控件能力扩展设计.md` v1.4（2026-12-11）
> - `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261211002“设计 v1.4 修订：待复审”
> 前置：CR20261203005（M2 总契约）、CR20261211001（生命周期，closed）
> 上一版意见：`design/CR20261211002_DesignerDesign_Review.md`

## 1. 结论

**通过（附实施前注意），可进入 CR20261211002 实施准备。**

v1.4 对上一轮 P0-1~P0-12 的响应总体到位：ConfirmPopup/Dialog 白名单、Button `alignment` 移除、lazy 隐藏按钮、回放触发点、字体继承、C++ registry、`UIContext` pimpl、part schema、D1~D8、CR005 归属、单对象模型、caption V1 保留、title-label allowlist 均已明确。

仍有 1 项 **实施前必须闭环** 的兼容性问题（R1：`include` 空语义与既有 `caption-label` 描述符冲突），以及 3 项实施注意（R2~R4）。这些不改变架构结论，但不能在实现时忽略。

## 2. 上一轮 P0 复核

| 上轮项 | v1.4 落点 | 复核 |
|---|---|---|
| P0-1 ConfirmPopup 无 cancel | §1/§3.2/§4.4 + CR 修订段拆开白名单 | 已响应 |
| P0-2 Button 无 alignment | §4.4 首批移除，非目标 §10 | 已响应 |
| P0-3 隐藏 confirm 误诊断 | §3.4 lazy + D3 | 已响应 |
| P0-4 recreateButtons/主题 | §3.4 触发点 3~6 + D4/D5 | 已响应；主题显式值记录见 R2 |
| P0-5 字体继承 | §3.4 字体段 + D6 | 已响应 |
| P0-6 运行时 descriptor | §3.1 C++ registry + 一致性检查 | 已响应 |
| P0-7 UIContext json 头依赖 | §3.3 pimpl/out-of-line 析构 | 已响应 |
| P0-8 strict validator | §5 part-label/part-button + 元校验/递归 | 已响应；字段表见 R3 |
| P0-9 D1~D8/CR005 归属 | §4.4 D1~D8；§8 CR005 总契约 | 已响应 |
| P0-10 confirm-button 模型冲突 | §3.5 单一对象合并 | 已响应 |
| P0-11 caption-label 接管风险 | §4.3 V1 保留 | 已响应；include 语义见 R1 |
| P0-12 title-label include 过宽 | §4.1 显式 allowlist | 已响应 |

## 3. 实施前必须闭环

### R1. `include` 空数组语义与既有 `caption-label` 描述符冲突

**证据**

- v1.4 §3.2 规定：`include` 空数组 = **不开放任何可选字段**（安全默认）。
- 现有引擎 schema 的 `caption-label` 描述符仍是 `include: []`、`exclude: ["text-shadow-blur"]`
  （`docs/schema/declarative-ui.schema.json` 中 Button/CheckBox 两处 `x-embedded-control`）。
- 设计器 `design/11_级构型JSON属性动态行设计.md:312` 仍写“`include`/`exclude` 缺省使用安全过滤”，V1 依赖空 include + 安全过滤生成 `alignment`/`shadow.blur`/`line-height` 等行。
- 设计器当前实现 `src/CanvasPane.cpp:8315-8318` 的 `inc` 仍是“include 缺失/空数组 → 全部允许”；若只改设计 14 不改这里，caption-label 行会与 v1.4 语义冲突。

**问题**

v1.4 换了 `include:[]` 的全局语义，但 `caption-label` 的 schema 注解没有同步修改。若设计器按 v1.4 语义读取该描述符，Button/CheckBox 的“内嵌文本”组会变成空组；若设计器为 V1 特判旧语义，则同一字段存在两套语义，后续维护会再次漂移。设计 14 说“caption-label 保留 V1 路径”，但 schema 注解仍会被通用行读取，不能只靠运行时保留。

**要求（实施前二选一）**

1. **推荐**：把 `caption-label` 的 schema 注解改成显式 `include` 允许列表，字段与 V1 行一致（`caption`、`font`、`font-size`、`colors`、`alignment`、`line-height`、`line-spacing-ratio`、`shadow`，并按 V1 决定 `text-shadow-blur` 的 exclude），运行时仍走 V1 `LabelBuilder`/CheckBox 快照；或
2. 保留空 include 的 V1 语义，新增显式 `includeAll`/`legacyIncludeEmpty` 标记，v1.4 的新 fixture 全部使用显式 include；设计 11 与 schema 同步说明。

无论哪种，必须更新设计 11 §5.8 与引擎 schema 的 `caption-label` 注解，并加回归：Button/CheckBox 内嵌文本组仍可编辑，79/79 不回归。

**2026-12-11 后续复核：R1 的 P0-A 已闭环；P0-B 待设计器代码同步。**

- 设计 11 已升级 v1.2.1，新增 CR20261211004，把 `include: []` 改为“无字段”，并将 validator 允许集合定义为 `include ∪ hostForwarded`（`exclude` 优先）。
- `caption`/`font`/`font-size`/`colors`/`shadow.enabled`/`shadow.offset.*` 仍可 strict 通过；`clickable`/`offset` 等未列入允许集合的字段拒绝；旧 `layouts/cr_embedded_label.json`/caption 测试的兼容性已覆盖。
- 引擎 schema 已交付（Button/CheckBox 两处 `caption-label` 注解）；validator 递归 allowlist 拒绝语义已随 CR005 M2 交付，strict 样例与负例通过。
- P0-B 已由设计器同步：`CanvasPane::inc()` 空 include=不开放，`kUnsafe` 仅保留行为键；设计 11 v1.2.2，auto=2 662/0、auto=3 REPORT-OK、strict PASS。

因此 CR11002 的 R1 已完全闭环；CR11004/CR005/13 v2.9.1 前置均清，可启动 Dialog/ConfirmPopup fixture 实施。

## 4. 实施注意

### R2. 主题显式值记录要落到 applier

v1.4 §3.4 写“主题晚应用时保留 embedded 显式值（沿用主题显式值机制）”，但 `ThemeRuntime::captureExplicitFromJson` 只捕获布局 JSON 节点（`src/LayoutParser.cpp:3499`）；`title-label`/Dialog 按钮是内部件，没有对应 JSON 节点。若 applier 只写值、不调用 `ThemeRuntime::recordExplicitColor/Number/String`（`src/ThemeStyle.cpp:900-911`），`ApplyTheme` 晚到时 `replayExplicit` 不会保留 embedded 值，D5 无法通过。

**要求**：在 §3.4/§7.2 明确 applier 对每个已应用字段调用 `recordExplicit*`（或统一“embedded 应用后重新捕获”的机制），并补 D5 的 ThemeRuntime 断言，而不只是视觉断言。

### R3. `part-button`/`part-label` 字段表要覆盖宿主既有字段

v1.4 §5 说新增 `part-label`/`part-button`，但没有列出各自字段。Dialog `confirm-button`/`cancel-button` 现有 `text`/`rect`/`visible` 是宿主字段，不能因为 part schema `additionalProperties:false` 被 strict 拒绝；`title-label` 的 `caption` 需要“schema 允许、descriptor exclude”表达；`close-button` 只允许 `colors.background`。

**要求**：在 §5 增加最小字段表：

- `part-label`：`caption`、`font`、`font-size`、`colors`、`alignment`、`line-height`、`line-spacing-ratio`、`shadow`、`text-shadow-blur`；
- `part-button`：`text`/`caption` 的归属、`colors`、`font`、`font-size`、`border-visible`、`rect`、`visible`（按宿主现有字段）；
- 每个 fixture 的 descriptor 再通过 include/exclude 收窄。

这样 E9/D8 的 strict 断言才有明确对象；否则实现时会出现“schema 拒绝合法 text/rect/visible”或“part schema 放行过多字段”两种偏差。

另：设计器现有 `src/CanvasPane.cpp:8322-8327` 的 `kUnsafe` 无条件排除 `font`/`font-size`/`colors`/`text-shadow-blur`。v1.4 §3.5 要求“fixture 显式 include 才放开对象行”，实施时需把该过滤改成按 descriptor include 条件化，不能全局放开，也不能继续无条件排除。

### R4. CR20261203005 的 M2 总契约需要记录 v1.4 delta 复审

v1.4 改了 M2 总契约的多处内容（C++ registry 取代 schema 运行时、`UIContext` pimpl、`include` 空语义、`persist:""`、lazy、validator）。CR20261203005 的既有结论是 v1.1 复核通过，不能自动覆盖这些 delta。

**要求**：在 CR20261203005 修订记录补一条“2026-12-11 v1.4 M2 delta 复审通过（附 R1~R3 注意）”，并明确 M2 实施基线是设计 14 v1.4，而不是 v1.1。这样 CR11002 依赖 CR005 时不会出现“CR005 按旧契约实施、CR11002 按新契约验收”的割裂。另：设计 11 §5.8.2 仍写 `persist:false`，v1.4 改为空串 `persist:""`，需同步设计 11 与设计器模型/导出。

## 5. 验收补充

- D1：ConfirmPopup 负向断言“无 cancel 目标/无 cancel 诊断”保留。
- D3：同时覆盖 ConfirmPopup 与 Dialog 的 `visible=false → true`。
- D5：补 ThemeRuntime 显式值断言，不只比较像素。
- D8：strict 样例必须包含 Dialog 既有 `text`/`rect`/`visible` 与 part 样式字段并存。
- 新增：`caption-label` 在 v1.4 `include` 语义下仍能生成 V1 行（R1 回归）。
- 新增：`title-label` 未列入 include 的字段（如 `clickable`、`offset`）不生效且不写错目标。

## 6. 通过口径

R1 在实施前闭环；R2/R3 写入实施设计；R4 在 CR005 记录 delta 复审。满足后 CR20261211002 可按“设计复审通过（附实施注意）”进入实施；CR 状态保持 open，待实现/联调后关闭。

## 7. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.1 | 2026-12-11 | 复审设计 14 v1.4 / CR11002 修订：上一轮 P0 已响应；结论通过（附实施注意）；R1 include 兼容性为实施前必闭项，R2 主题显式值、R3 part 字段表、R4 CR005 delta 复审为实施注意 |
