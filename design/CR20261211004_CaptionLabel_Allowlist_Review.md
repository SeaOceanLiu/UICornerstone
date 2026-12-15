# CR20261211004 评审意见：caption-label allowlist 与空 include 语义

> 评审方：UICornerstone 引擎
> 评审日期：2026-12-11
> 评审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\11_级构型JSON属性动态行设计.md` v1.2（2026-12-11）
> - `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261211004
> 关联：CR20261211002 R1、CR20261116001/CR20261127003 的 V1 `caption-label` 契约

## 1. 结论

**设计层 P0-A、设计器 P0-B、引擎 schema 与 validator 递归 allowlist 均已闭环；CR11004 引擎项可 closed。**

2026-12-11 后续：设计 11 v1.2.1 已把 validator 允许集合改为 `include ∪ hostForwarded`，`exclude` 优先；`caption`/`font`/`font-size`/`colors`/`shadow.enabled`/`shadow.offset.*` 继续 strict 通过，未列入允许集合的 `clickable`/`offset` 等拒绝。引擎已更新 Button/CheckBox 两处 `caption-label` 注解：

- `include`：`alignment`、`line-height`、`line-spacing-ratio`、`shadow.blur`；
- `exclude`：`text-shadow-blur`；
- `hostForwarded` 与 `persist` 保持；
- strict 样例 `layouts/cr_embedded_label.json` / `layouts/test_layout.json` 通过。

P0-B（设计器 `CanvasPane::inc()` 空 include=不开放、`kUnsafe` 条件化）已同步（设计 11 v1.2.2；auto=2 662/0、auto=3 REPORT-OK、strict PASS）；剩余 validator 递归 allowlist 拒绝语义随 CR005/M2。

## 2. P0 复核（P0-A/P0-B 已闭环，validator 待 M2）

### P0-A. strict 允许集合必须包含 hostForwarded，或把 V1 字段加入 include

**状态：已闭环。** 设计 11 v1.2.1 已采用推荐方案：validator 允许集合 = `include ∪ hostForwarded`，`exclude` 优先；设计 14 §3.2/元校验同步。以下保留问题与验收依据。

**证据**

- 设计 11 v1.2.1 `caption-label` 描述符：
  ```json
  "hostForwarded": ["caption", "font", "font-size", "colors",
                    "shadow.enabled", "shadow.offset.x", "shadow.offset.y"],
  "include": ["alignment", "line-height", "line-spacing-ratio", "shadow.blur"],
  "exclude": ["text-shadow-blur"]
  ```
- 引擎 V1 解析明确支持内嵌 `caption`/`font`/`colors`/`shadow`：
  - Button：`src/LayoutParser.cpp:1176-1213`
  - CheckBox：`src/LayoutParser.cpp:2447-2479`
- 既有布局和测试实际使用这些字段：
  - `layouts/cr_embedded_label.json`：`caption`、`font`、`colors`、`shadow.enabled/offset/blur`
  - `test/test_colorfixes.cpp:46`：`caption-label: { caption, font }`
  - `test/test_cr_button_empty_caption.cpp:209-263`：`caption`、`font`、`colors`、`alignment`
  - `test/test_cr_caption_blur.cpp:154`：`caption-label.shadow.enabled/blur`
- v1.4 §3.2 已规定 `hostForwarded` 仅设计器 UI 去重，引擎对 embedded 对象中出现的同名字段仍按 inner wins 应用。

**问题**

如果 CR11004 的验收“未列入 allowlist 的 Label 字段不生效/拒绝”按字面实现，`caption-label.caption/font/font-size/colors/shadow.enabled/shadow.offset` 都会被 strict 拒绝；但这些是 V1 已支持、已有布局和测试依赖的字段。最终会出现：

- 引擎 parser 仍接受，validator 拒绝，strict 与运行时行为不一致；
- 旧布局/示例（`layouts/cr_embedded_label.json`）无法通过 strict；
- “V1 保留、79/79 不回归”无法成立。

**要求（二选一，必须写清）**

1. **推荐：定义 validator 允许集合 = `include ∪ hostForwarded`，`exclude` 仍优先。**  
   这与 v1.4“hostForwarded 仅 UI 去重、引擎仍应用”一致，也不需要把 hostForwarded 字段重复写进 include。CR11004 验收改为“未列入 `include ∪ hostForwarded` 的字段不生效/拒绝”，并补 `caption-label` 旧样例的 strict 用例。
2. 或把 V1 全部支持路径加入 `include`（`caption`、`font`、`font-size`、`colors`、`shadow` 前缀等），`hostForwarded` 只负责 UI 去重；但这样描述符会重复，后续容易漂移，不如方案 1。

无论哪种，必须补三类断言：

- `caption-label.caption/font/colors/shadow.enabled` 旧布局 strict 通过；
- 未列入允许集合的字段（如 `clickable`、`offset`）strict 拒绝；
- `text-shadow-blur` 仍被 exclude，不出现双入口。

### P0-B. 设计器 `inc()`/`kUnsafe` 条件化

**状态：已闭环（2026-12-11）。**

设计器 `src/CanvasPane.cpp` 已同步：

- `inc()`：include 缺失/空数组返回 false，不再“全部允许”；
- `kUnsafe`：只保留行为/非样式键（`type`/`clickable`/`debug-draw`/`expand`/`offset`/`size`/`style`/`font-file`/`font-resource`）；`caption`/`font`/`font-size`/`colors`/`text-shadow-blur` 改由 `include ∪ hostForwarded` / `exclude` 判定；
- 设计 11 升级 v1.2.2；设计器验证 auto=2 662/0、auto=3 REPORT-OK、strict PASS。

回归要求仍保留：Button/CheckBox 内嵌文本组显示 alignment/line-height/line-spacing-ratio/shadow.blur，font/colors 走宿主组、不重复。

## 3. 可保留的设计

- `include: []` 统一为“无字段”；
- `persist` 改为字符串，空串=不持久化，`serializable:false` 必须空串；
- `caption-label` 的 `exclude:["text-shadow-blur"]` 与 `propertyMap` 保留；
- 只改引擎 schema 注解与设计器行生成，不改 V1 parser/运行时；
- 引擎 schema 交付范围仅 Button/CheckBox 两处 `caption-label` 注解。

## 4. 实施与验收建议

- 引擎 schema：Button/CheckBox 两处 `caption-label` 的 `include`/`exclude`/`persist` 与设计 11 v1.2 对齐；`additionalProperties:false` 仍成立；
- validator：补 `x-embedded-control` 元校验、part 字段递归、允许集合 `include ∪ hostForwarded`（若采用方案 1）；
- 回归：`test_cr_embedded_label`、`test_cr_button_empty_caption`、`test_cr_caption_blur`、`test_colorfixes` 的 `caption-label` 用例；caption 79/79；strict PASS；
- 设计器：`inc()`/`kUnsafe` 条件化，内嵌行与宿主组不重复；
- 文档：设计 11 v1.2 的验收措辞改为“允许集合”而非“include 单项”。

## 5. 结论与门禁

- CR11004 设计层 P0-A 已闭环；引擎 schema 已交付（Button/CheckBox 两处 `caption-label` 注解，`include ∪ hostForwarded` 口径）。
- validator 递归 allowlist 校验已随 CR20261203005 M2 交付：`LayoutValidator` 支持 `x-embedded-control` 元校验与 part 字段递归，`include ∪ hostForwarded`、`exclude` 优先；负例 `bad_embedded_field.json` 拒绝，全量 `layouts/*.json --strict` 通过。
- P0-B（设计器 `CanvasPane::inc()`/`kUnsafe` 条件化）已闭环（设计 11 v1.2.2；auto=2 662/0、auto=3 REPORT-OK、strict PASS）。
- CR11004 引擎项可 closed；CR20261211002 的前置已清（CR11004/CR005/13 v2.9.1）。
- 验证：`validate_layout --schema-only` 通过；`layouts/cr_embedded_label.json` 与 `layouts/test_layout.json` 的 `--strict` 校验通过（当前 validator 尚未递归校验 part 字段，见上条）。
- 交付：`release/docs/schema`、`release/tools/schema` 与 `subModules/UICornerstone/docs/schema`、`tools/schema` 已同步，SHA256 `2c12576f90437cae17979205b63e4e3d7d271989ba267891e8a630ca49c550df`。

## 6. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-11 | 引擎评审 CR11004 / 设计 11 v1.2：方向通过；P0-A allowlist 需包含 hostForwarded 或定义并集；P0-B CanvasPane inc/kUnsafe 尚未条件化；暂不能交付 schema |
| v1.1 | 2026-12-11 | 设计 11 v1.2.1 采用 `include ∪ hostForwarded`；P0-A 闭环；引擎 schema 已交付并通过 strict 样例；P0-B 待设计器代码同步 |
| v1.2 | 2026-12-11 | 设计器 P0-B 复核通过：`CanvasPane::inc()` 空 include=不开放、`kUnsafe` 仅保留行为键；设计 11 v1.2.2；剩余 validator 递归校验随 CR005/M2 |
| v1.3 | 2026-12-11 | validator 递归校验随 CR005 M2 交付；CR11004 引擎项 closed；CR11002 前置已清 |
