# CR20261214004 设计：叶 part 类型/字段注册表（引擎/validator/设计器共用）

> 类型：requirement
> 状态：**联合复审通过；已实施并验证（初始表/外部化/validator；全量 108 OK）**
> 关联：CR20261214003；设计器 `Temp/引擎CR交接_2026-12-14.md`

## 1. 目标

把叶 part 的目标类型、根/直接子能力、字段路径、字段类型、颜色组/状态、propertyMap 能力和文档说明收敛到一份机器可读表，供：

- 引擎 `LayoutParser::applyComponentParts` / `EmbeddedConfig` 校验与诊断；
- `LayoutValidator` 校验；
- 设计器部件对话框、实例树、导出与幽灵；
- 用户手册/README/schema 说明

共同使用，避免多处硬编码漂移。

## 2. 表格式（建议）

源文件（唯一源）：`docs/schema/part-types.json`。设计器构建复制到 `<exe>/schema/part-types.json`（与现有 `schema/declarative-ui.schema.json` 同目录）；设计器运行时优先读 `schema/part-types.json`，加载失败明确报错；开发态回退 `subModules/UICornerstone/docs/schema/part-types.json`（不得把表复制进设计器源码手改）。引擎 release 保留 `docs/schema/part-types.json`（或额外副本），设计器只认 `<exe>/schema/part-types.json` 主路径。

```json
{
  "version": 1,
  "types": [
    {
      "schema": "button",
      "root": false,
      "child": true,
      "propertyMap": true,
      "fields": [
        { "path": "caption", "type": "string" },
        { "path": "colors", "typeRef": "#/$defs/colors-full" },
        { "path": "font", "typeRef": "#/$defs/font-spec" },
        { "path": "font-size", "type": "number" },
        { "path": "border-visible", "type": "boolean" },
        { "path": "shadow", "typeRef": "#/$defs/shadow" },
        { "path": "box-shadow", "typeRef": "#/$defs/box-shadow" }
      ],
      "doc": "按钮主控件；内部 caption 由引擎同步"
    },
    {
      "schema": "panel",
      "root": true,
      "child": true,
      "propertyMap": true,
      "fields": [
        { "path": "colors", "typeRef": "#/$defs/colors-full" },
        { "path": "border-visible", "type": "boolean" },
        { "path": "box-shadow", "typeRef": "#/$defs/box-shadow" }
      ],
      "doc": "容器；首版允许模板根和直接子 Panel"
    }
  ]
}
```

字段语义不能只写 `"type":"colors"` 后由三方硬编码；统一使用：

- `typeRef` 指向 `declarative-ui.schema.json` 的 `$defs`（如 `colors-full`、`box-shadow`、`box-shadow-state`、`shadow`、`font-spec`）；组/状态/子字段由被引用的 schema 定义，引擎/validator/设计器共用同一份；
- 标量字段用 `type: string|number|boolean|color`；
- 若某类型需要 table 内覆盖限制，可显式增加 `allowedGroups`/`allowedStates`/`subfields`（不得与 `typeRef` 冲突）；
- `part-types.json` 自身必须有 JSON schema/自检：`version`、`types` 非空、schema 名唯一、字段路径唯一、`typeRef` 可解析、`propertyMap`/`root`/`child` 类型合法。

字段类型约定：

- `colors-full`：background/border/text/text-shadow × normal/hover/pressed/disabled；
- `box-shadow`：normal 五字段 + hover/pressed/disabled（`$defs/box-shadow` / `box-shadow-state`）；
- `font`/`shadow`/`text-shadow-blur` 等沿用既有 `$defs`，不复制状态列表。

## 3. 消费方式

### 3.1 引擎

- 构建期从 `part-types.json` 生成 `include/PartTypeRegistry.generated.h`（schema→root/child/field path/typeRef/扩展限制）。
- `applyComponentParts` 用生成表判断 root/child/字段 allowlist；未知字段运行期 Warning 一次（validator 为 Error）。
- `EmbeddedConfig` 字段 applier 复用现有 generic 分支；表只决定 allowlist，不复制 applier 代码。
- 允许 `propertyMap` 的类型才接受 propertyMap；其余忽略/诊断。

### 3.2 Validator

- 直接读取同一 `part-types.json`（或生成的 C++ 常量），替换 `label/button/panel` 硬编码。
- 校验 schema 在表中、`$root` 仅 `root=true`、非根必须 `child=true` 且直接子控件、字段按表 `typeRef`/type 校验、表外字段 Error、propertyMap 仅允许类型。
- 表自检失败/未知 typeRef/重复项报明确诊断，不静默降级。
- 新增 `part_types_schema` 自检与正/负例 ctest。

### 3.3 设计器

- 读取 exe-relative `schema/part-types.json`（与 `schema/declarative-ui.schema.json` 同目录）；开发态回退 submodule；加载失败给出明确诊断（不静默用旧白名单）。
- 构建/发布脚本校验 `part-types.json` hash 与 DLL/validator 同批交付（同一 release 清单）。
- 部件对话框目标列表 = 模板直接子控件中 `child=true` 的类型 + 模板根（若 `root=true`）；
- 字段分组/状态由 `typeRef`/schema 与表项驱动；不在 UI 侧维护第二份状态列表；
- 导出前用同一表校验；未知类型/字段拒绝；`propertyMap` UI 首版可不暴露。
## 4. 与 CR14003 的边界

- **CR14003 首版**先落初始表（`label`/`button`/`panel`）及生成/读取骨架；行为仍是首版白名单。
- **CR14004** 负责：
  - 表的版本化/兼容策略；
  - 设计器 release/submodule 同步与字段 UI 生成；
  - 新增类型的扩展流程（只改表 + applier + 测试/文档）；
  - 用一个测试类型（可用 checkbox 或测试专用 schema）验证“改表即扩展”，不要求生产 UI 立即开放。
- 两项联合评审后实施；CR14004 不阻塞 CR14003 首版。

## 4.1 实施与验证（2026-12-15）

- 落地 `docs/schema/part-types.json`（label/button/panel）与 `part-types.schema.json`；引擎 CMake 构建期生成嵌入头，validator 运行时读同一 JSON；selfCheck 校验 version/重复 schema/字段/typeRef。
- release/submodule 同步 `docs/schema/part-types.json` 与 `tools/schema/part-types.json`；设计器按 `<exe>/schema/part-types.json` 读取。
- 验证：注册表驱动初始类型/字段/目标校验；`test_cr_component_root_panel` 注册表自检通过；validator ctest **43/43**；全量回归 **108 OK / 0 FAILED**；Release strict PASS。
- 交付：part-types `758ae9f476b2591b96bd5a9ea86ab6f7b9a36c1694149e8fac34c4cf3b5daa1a`。

## 5. 扩展流程（新增叶类型）

1. 在 `part-types.json` 增加 type 条目（schema/root/child/fields/doc，字段用 typeRef/type）；
2. 确认引擎既有 generic applier 能覆盖字段；不足则补 applier；
3. 补 validator 正/负例、引擎专项、设计器 UI 映射；
4. 更新用户手册字段表（可由表生成/校验）；
5. 跑全量回归、strict、Debug/Release、release/submodule 同步。

未知类型/字段统一拒绝：validator Error；运行期 Warning 一次并跳过，不写错目标。

## 6. 测试计划

- 表自检：JSON schema/重复 schema/重复字段/非法类型。
- validator：每个类型正例；未知 schema/字段、root 不允许、child 不允许、propertyMap 不允许、box-shadow 非法三态负例。
- 引擎：label/button/panel 既有行为回归；使用测试专用 schema `part_probe`（不把生产 CheckBox 纳入首版 UI）验证“改表即扩展”和字段应用；未知字段诊断；嵌套 B→A。
- 设计器：读取 exe-relative assets 表生成目标/字段，保存/重开/预览/导出；加载失败诊断；表 hash 与 DLL/validator 同批校验；表变更后无 UI 代码改动。
- 全量回归 106+ OK、validator ctest、Debug/Release、用户手册。

## 7. 用户手册/文档

- 组件 parts 章节由表生成或校验字段表；
- 明确 `box-shadow.blur` 对应运行时 `box-shadow-radius`；
- 明确根/子目标限制、首版类型、未知字段诊断；
- 设计器与引擎使用同一表，文档注明表路径/版本。

## 8. 风险与开放问题

1. 表源 `docs/schema/part-types.json`；设计器构建复制 `<exe>/schema/part-types.json`，运行时读 `schema/part-types.json`、开发态回退 submodule；release 保留 docs/schema 副本：**已按复审修订并实施**。
2. 引擎构建期生成头 vs 运行时读 JSON：建议生成头，避免 DLL 运行期文件依赖；validator/设计器读 JSON。
3. `root=true` 首版只有 panel；Dialog/Popup/WinFrame 后续按 CR 扩展。
4. 字段语义用 `typeRef` 指向 schema `$defs`（或显式 allowedGroups/allowedStates/subfields）：**按评审修订，待复审**。
5. 版本策略：`version` + 新增向后兼容、删除/改语义需迁移说明；表自检失败必须报错；新增类型/字段不能静默改变旧语义。

## 9. 评审确认

1. 表源 `docs/schema/part-types.json` / 设计器 `<exe>/schema/part-types.json` / hash 同批校验是否确认？
2. `typeRef` 指向 schema `$defs` 的字段语义是否确认？
3. 引擎生成头 + validator/设计器读 JSON 的消费方式是否接受？
4. CR14003 先落初始表、CR14004 外部化的边界是否确认？
5. 测试类型采用测试专用 `part_probe`（不纳入生产 UI）是否确认？
