# CR20261214002 设计：组件部件 box-shadow 对象运行期应用

> 类型：requirement
> 状态：**设计通过；已实施并验证（14/14、validator 35/35、全量 107 OK、Release 已交付）**
> 关联：设计器交接 `Temp/引擎CR交接_2026-12-14.md`

## 1. 目标

让组件部件实例中的 `box-shadow` 对象在预览/运行期经 `EmbeddedConfig::applyObject` 真正写入目标控件，与设计器幽灵预览一致。

非目标：

- 不改变设计器 `box-shadow` 数据模型；
- 不新增 CABI；
- 不改变文本阴影 `shadow` 对象语义；
- 不把扁平 `box-shadow-color` 等标量键作为主要路径（仅保留现有标量行为）。

## 2. 现状

`applyObject` 目前识别 `rect` / `colors` / `font` / `shadow` 对象；`box-shadow` 落入 `unsupported object field`。扁平 `box-shadow-color` 经 `applyScalar → setStringProperty` 不能解析颜色，因此不能靠扁平键补齐。

目标控件已有完整运行时属性与状态回退：

- normal：`kBoxShadowColor`、`kBoxShadowOffsetX`、`kBoxShadowOffsetY`、`kBoxShadowRadius`、`kBoxShadowSpread`；
- hover/pressed/disabled：对应 `*.hover` / `.pressed` / `.disabled`；
- `getEffectiveBoxShadowColor/Float` 在状态未设置时回退 normal。

## 3. 应用语义

在 `applyObject` 增加：

```cpp
if (it.key() == "box-shadow" && value.is_object()) {
    applyBoxShadow(ctx, target, cfg, value);
    continue;
}
```

### 3.1 normal 字段映射

| JSON | 运行时属性 | 类型 |
|---|---|---|
| `color` | `kBoxShadowColor` | color（string / `{r,g,b,a}`） |
| `offset-x` | `kBoxShadowOffsetX` | number |
| `offset-y` | `kBoxShadowOffsetY` | number |
| `blur` | `kBoxShadowRadius` | number |
| `spread` | `kBoxShadowSpread` | number |

### 3.2 三态字段映射

`hover` / `pressed` / `disabled` 子对象支持相同字段，映射到：

- `kBoxShadowColorHover/Pressed/Disabled`
- `kBoxShadowOffsetXHover/Pressed/Disabled`
- `kBoxShadowOffsetYHover/Pressed/Disabled`
- `kBoxShadowRadiusHover/Pressed/Disabled`
- `kBoxShadowSpreadHover/Pressed/Disabled`

未出现的状态字段不写入；读取时由控件现有 `getEffectiveBoxShadow*` 回退 normal。

### 3.3 include / exclude / propertyMap（逐字段，不要求基础键）

**不要**要求 `box-shadow` 本身必须先出现在 include 中；直接按原始 JSON 字段路径判断：

| 配置 | 行为 |
|---|---|
| `include:["box-shadow"]` | 允许整个对象及所有子字段/状态 |
| `include:["box-shadow.color"]` | 只允许 normal color；其他字段/状态跳过 |
| `exclude:["box-shadow"]` | 整个对象跳过 |
| `exclude:["box-shadow.hover"]` | 只跳过 hover；normal/pressed/disabled 仍应用 |
| 没有任何 `box-shadow.*` 路径 allowed | 整段静默跳过，不逐字段告警 |

- 字段路径按 `box-shadow.<field>` / `box-shadow.<state>.<field>` 做 `isAllowed`；被排除的字段单独跳过。
- `propertyMap` 用**原始 JSON 路径**做 allowlist；映射后的 runtime key 仅用于写入。默认 runtime 键见 3.1/3.2，propertyMap 只在命中原始路径时覆盖。
- 非法类型/颜色：仅对该字段 `warnOnce(store, cfg, host, "box-shadow.<path> ...")`，跳过该字段，其余有效字段继续应用（与 `applyShadow` 一致）。
- 未知字段：运行期 Warning 一次并跳过；validator Error。

### 3.4 显式主题记录

每个成功写入的字段调用现有：

- `recordColor(ctx, target, key, c)`；
- `recordNumber(ctx, target, key, v)`。

保证主题晚应用不覆盖部件显式值（与 CR13002 C23/N8g 口径一致）。

### 3.5 状态写入顺序

normal 先写，再 hover/pressed/disabled。状态对象只写出现字段，不重置其他状态；repeat apply 幂等。

## 4. 代码落点（已实施）

- `src/EmbeddedConfig.cpp`：新增 `applyBoxShadow(...)`；在 `applyObject` 中分支调用。
- 复用 `parseColorValue`、`isAllowed`、`mappedKey`、`warnOnce`、`recordColor/Number`。
- 不修改 `ControlImpl` 的 box-shadow 存储/读取逻辑；不改 `applyShadow`。

## 5. 实施与验证（2026-12-14）

- `src/EmbeddedConfig.cpp` 新增 `applyBoxShadow`，normal 五字段 + 三态映射；include/exclude 逐字段；propertyMap 原始路径 allowlist。
- `tools/LayoutValidator.cpp` 同步逐字段校验；新增正例/未知字段/非法颜色负例。
- `test_cr_box_shadow_part` **14/14**（Debug/Release）；validator ctest **35/35**；全量回归 **107 OK / 0 FAILED**。
- Release DLL `02bbae36…`；validator `1e8c7f57…`；`docs/advanced/components.html` 与 `declarative-syntax.html` 已更新。

## 6. 测试计划

### 5.1 引擎专项

新增/扩展组件部件测试（可并入 `test_cr_nested_component_parts` 或独立 `test_cr_component_box_shadow`）：

- normal 五字段完整写入并读回：`GetColor(BoxShadowColor)`、`GetFloat(OffsetX/Y/Radius/Spread)`；
- hover/pressed/disabled 三态分别写入并读回；
- 状态缺省字段回退 normal；
- 部分状态覆盖（只写 hover.color）不影响 normal/其他状态；
- 连续 apply/flush 幂等；
- 主题晚应用保留显式 box-shadow；
- include 只含 `box-shadow`、exclude `box-shadow.*` 的边界；
- 非法 color / 非 number / 未知状态字段：warning 且不写坏目标；
- B→A 嵌套部件路径的 box-shadow 覆盖。

### 5.2 设计器复验

- `PreviewCard` 部件 `ok` include `box-shadow` 后，预览按钮读回与实例 JSON 一致；
- 将当前 auto=3 pending 检查改为硬断言；
- `validate_layout --strict`、保存/重开/预览/导出。

### 5.3 回归

- M3 13/13、embedded v2/dialog/label、checkbox caption；
- 全量回归 107 OK / 0 FAILED；
- Debug/Release、validator ctest 35/35。

## 7. Schema / 用户手册

- `$defs/box-shadow` 已存在且字段完整；预计 **schema 无需新增属性**。
- validator 需确认嵌入部件路径对 `box-shadow` 对象/三态字段做 allow 校验；若当前通用 object 分支未校验，补充只读校验（不改变合法数据）。
- 用户手册：组件部件允许字段补充 `box-shadow` 对象示例（normal + 三态 + include/exclude）；属性速查表补运行时键映射。
- 按用户手册截图要求，Panel/Button 章节补“box-shadow 修改前后”对比图（若涉及控件外观）。

## 8. 风险与开放问题

1. `blur` 映射到 `kBoxShadowRadius` 是历史命名；设计器读回字段名称为 `BoxShadowRadius`，需在文档中明确。
2. `include: ["box-shadow"]` 是否允许整个对象，还是必须逐字段列出？本设计按“整个对象允许，逐字段仍校验”处理。
3. 是否支持显式 `normal` 子对象（当前契约没有）？建议不支持，避免与顶层字段二义性。
4. 状态对象中 `color` alpha=0 的“关闭该状态阴影”语义沿用控件现有实现，不额外定义。

## 9. 评审确认（已通过）

1. 字段映射（尤其 `blur → box-shadow-radius`）是否确认？
2. include/exclude 按对象段 + 字段路径双层校验是否符合设计器预期？
3. 是否同意不新增 schema 属性，仅补 validator 覆盖和测试？
