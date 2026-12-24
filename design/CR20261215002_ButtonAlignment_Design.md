# CR20261215002 设计：Button 叶 part 支持字体对齐（alignment）

> 类型：requirement
> 状态：**已实施并验证（27/27、全量 109 OK、validator 65/65、Release 已交付；检视补丁已纳入）**
> 依赖：CR20261215001（注册表 version 2 / runtimeKey / typeRef / 通用字段校验）
> 关联：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md`

## 1. 目标

仅给现有 `button` 叶 part 增加 `alignment` 字段（9 宫格字符串），作用于按钮内部 caption Label：

- `docs/schema/part-types.json` 的 `button.fields` 增加 alignment；
- 运行期写入/读回内部 caption Label 的 `align`；
- validator 按 `$defs/align9` 校验值；
- 不开放 Button 顶层声明式 schema 的 `alignment`，不改变普通 Button 控件字段契约。

## 2. 现状分析

- `button` part 字段表当前为 caption/colors/font/font-size/border-visible/shadow/box-shadow，没有 alignment。
- declarative schema 的 `button` 没有顶层 `alignment`；Button 文本对齐只在内部 caption Label 的 `caption-label.alignment`（`kAlign`）。
- `Button::setEnumProperty/getEnumProperty` 只处理 `kFont`，没有 `align/alignment` 转发/读回。
- `Button::ensureCaptionLabel()` 创建 caption Label 时硬编码 `AlignmentMode::AM_CENTER`；`setCaptionLabel()` 也是创建/替换路径，未保存对齐设置。
- 设计器已准备：Button/CheckBox 幽灵把 alignment 转到内部 caption Label，`ensurePartRuntimeMap` 为含 alignment 的叶类型补 `alignment→align`。
- validator 对 part 字段的通用校验只查 target schema rule；Button schema 没有 alignment 顶部规则，需用注册表 `typeRef` 回退校验。

## 3. 契约

### 3.1 注册表表项

在 CR20261215001 的 version 2 表基础上，`button.fields` 增加：

```json
{ "path": "alignment", "typeRef": "#/$defs/align9", "runtimeKey": "align" }
```

- `typeRef` 用于 validator/设计器 9 宫格枚举；
- `runtimeKey` 表示运行时属性键 `align`；
- 设计器若继续使用 `propertyMap:{"alignment":"align"}` 亦可，引擎按 descriptor propertyMap 优先。
- 不新增 Button 顶层 schema `alignment`；普通布局中 `button.alignment` 仍按现有 schema 校验（不支持）。

### 3.2 Button 运行期

- Button 新增 `m_captionAlignment`（默认 `AM_CENTER`）与 `m_captionAlignmentExplicit`（默认 false）。
- `Button::setEnumProperty` 接受 `"align"`（兼容 `"alignment"`）：
  - 合法 9 宫格值 → 保存到 `m_captionAlignment`，置 `m_captionAlignmentExplicit=true`；若 caption Label 已存在，立即转发其 `align`；
  - 非法值返回 0，不修改缓存；
- `Button::getEnumProperty` 对 `align/alignment`：
  - caption Label 存在 → 返回其 `align`（保持与指针直写一致）；
  - 不存在 → 返回 `m_captionAlignment` 对应字符串；
- `ensureCaptionLabel()` 创建 caption 时使用 `m_captionAlignment`；
- **`setCaptionLabel()` 冲突修正（B5）**：
  - 若 `m_captionAlignmentExplicit == true`：替换时把显式缓存写回新 Label；
  - 否则：采纳新 Label 当前 alignment 到 `m_captionAlignment`，**不能用默认 center 覆盖** parser 已设置的 `caption-label.alignment`（如 `mid-right`）；
  - 替换后保持缓存与 Label 一致。
- 对齐设置在 caption 延迟创建、重建、主题晚应用后保留。
- alignment 解析抽共用 helper：`parseAlignmentMode(value, out)`（大小写不敏感，非法返回 false 且不修改 out）与 `alignmentModeToString(mode)`；Label/Button 共用，LayoutParser 保留告警包装。

### 3.3 Engine applier

CR20261215001 的 `applyObject` 按注册表字段写入：

- `alignment` 的 `typeRef` 为 align9，`runtimeKey` 为 `align`；
- `applyScalar` 使用 runtimeKey 调 `Button::setEnumProperty("align", value)`；
- 成功后 `recordString(ctx, target, "align", value)`，保证主题显式值不覆盖；
- 失败（非法值/不支持）`warnOnce`，不写错目标；
- 现有 `caption-label` 句柄路径保持不变。

### 3.4 Validator

- 组件 part 字段校验优先级与 CR15001 B1 一致：**part-types 表优先**。
  - `alignment` 在 button 表项内允许，按表项 `typeRef:#/$defs/align9` 校验；
  - align9 非字符串（数值/null）显式 Error（`$defs/align9` 也补 `type:"string"`）；
  - target schema 无 alignment 规则不影响 part 校验；只有 font/shadow/box-shadow 等对象子结构或兼容回退才使用 target schema；
  - 非法值 Error；`alignment` 不在 include 时 Error（与现有字段 allowlist 一致）。
- 负例：
  - `alignment:"bad"` → Error；
  - `alignment` 未 include → Error；
  - 普通 `button.alignment`（非 part）仍按 schema 拒绝；
  - `button` part 其余字段回归通过。

## 4. 实施依赖与顺序

- CR15002 依赖 CR20261215001 的注册表 version 2（controlType/typeRef/runtimeKey/通用字段校验）。
- 建议顺序：CR15001 先实施并交付；CR15002 在 CR15001 基础上追加 button alignment 字段与 Button 转发。
- 若两项联合批准，也可在同一次交付中先落 CR15001 表/框架，再加入 CR15002，但 CR 状态分别维护、分别验收。

## 5. 测试计划

- 布局 fixture：组件 Button part 声明 `alignment`，实例设置 9 宫格中至少 3 个值：
  - 加载后 `Button::getEnumProperty("align")` / caption Label 读回一致；
  - caption 为空时设置 alignment，再 `setCaption` 创建 caption，仍保持；
  - **`caption-label.alignment:"mid-right"` + `setCaptionLabel()` 替换后保持 mid-right（不得被默认 center 覆盖）**；
  - 显式 Button part alignment 后替换 caption Label，显式值保持；
  - root recreate / detach-reattach / 主题晚应用后保持；
  - 非法 alignment validator FAIL，运行期 warn+skip；
  - 普通 Button 顶层 alignment 仍被 validator 拒绝；
  - 既有 label/button/panel part 回归、CR14001~14004 专项、全量回归。
- 设计器：部件对话框 Button alignment 行、实例常规组下拉、幽灵/预览/保存重开/导出 strict、auto=2/3。

## 6. 用户手册/文档

- `docs/advanced/components.html`：button part 字段表增加 alignment（9 宫格；作用于内部 caption；普通 Button 顶层 alignment 不开放）；
- `docs/appendix/declarative-syntax.html`、README、`part-types.json` 同步；
- 用户手册 Button 控件章节补“alignment 修改前后”对比截图（按截图要求，复用可复现示例）；
- 设计器同步 `ensurePartRuntimeMap` 默认 mapping 与字段行。

## 7. 评审确认结果（2026-12-15）

已确认：

1. **解析 helper**：同意抽 `parseAlignmentMode` / `alignmentModeToString`，大小写不敏感，非法不修改 out；Label/Button 共用。
2. **caption-label 直写策略**：getter 以 caption Label 为准、不监听外部直写；但必须用 `m_captionAlignmentExplicit` 修正 `setCaptionLabel()`，避免覆盖 parser 已设置的 `caption-label.alignment`（如 mid-right）。
3. **顶层 schema**：普通 Button 顶层 `alignment` 保持不开放，仅 button 叶 part 开放；文本对齐仍走 `caption-label.alignment`。
4. **propertyMap 优先级**：descriptor propertyMap 优先；解析顺序为原始 JSON 路径 allowlist/typeRef 校验 → descriptor propertyMap[path] → 表 runtimeKey → path；主题显式记录使用最终写入键。

> 当前仅完成设计修订，尚未实施；待确认后进入实施。
