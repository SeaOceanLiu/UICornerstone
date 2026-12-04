# CR20261203005 设计评审意见：通用内嵌控件能力扩展设计（设计器 v1.0）

> 评审方：UICornerstone 引擎
> 评审日期：2026-12-03
> 评审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\14_通用内嵌控件能力扩展设计.md`（v1.0）
> - 参考：`D:\GitSpace\CornerstoneDesigner\design\11_级构型JSON属性动态行设计.md` §5.8
> CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261203005
> 边界：引擎只评审设计、不改设计器仓库；本意见供设计器修订 v1.1 后再评审。

## 1. 结论

**方向认可，需修订（有条件通过）。**

认可的取舍：

- M1/M2/M3 分层合理：CR20261203003/004 先最小闭环，M2 再做通用 EmbeddedPart v2；
- “只配置现有内部对象、不替换对象”的边界正确（避免关闭/拖拽/tooltip/生命周期重接）；
- `handle` / `id` 二选一、默认只开放样式属性、排除 events/rect/visible/enabled；
- `caption-label` 保持向后兼容，`colors.close-button` 作为别名、内嵌优先；
- 不新增 C ABI/Binding、schema 同步 strict 的约束。

**阻塞项（B1~B5）需在设计 v1.1 明确后才能进入引擎实施**；M1 的 CR20261203003/004 不受影响（引擎已另行输出 M1 设计）。

## 2. 阻塞项

### B1. embedded config 存储位置与生命周期

设计 14 §5.4 提出 `ControlImpl` 增加 `persist -> json` 存储、宿主 `create()` 末尾 `applyEmbeddedConfigs()`。引擎侧问题：

- `ControlImpl` 目前不依赖 `json`（解析/主题层才依赖）；直接加 `json` 成员会扩大核心头依赖/编译面；
- `create()` 是高频路径（主题/字体/尺寸触发 recreate 也会进入），每次全量回放 JSON 有性能风险；
- 控件销毁/移入保活池时配置的生命期未定义（谁清、何时清）。

**建议（引擎推荐）**：

- 配置存 **实例级注册表**：`UIContext::embeddedConfigs: unordered_map<Control*, json>`，由 parser 在宿主 create 前注册；
- 宿主 `create()` 末尾调用 `UIContext::applyEmbeddedConfigs(this)`（`ControlImpl` 已有 `m_context`，不引入 json 成员）；
- `UIContext` 销毁/控件出树/`DestroyControl` 时清理对应条目；保活池对象保留（可再 attach）；
- 回放仅针对该宿主已注册的配置，命中即应用；无配置时零开销；
- 明确 replay 时机：parser 注册后立即应用一次；之后 `create/recreate` 由 `applyEmbeddedConfigs()` 回放。

### B2. `handle` / `id` 寻址规则需与引擎现有 API 对齐

设计 14 §5.3 示例 `dialog.confirm-button` 使用了点号路径，但引擎 `GetPtr` 只有**单 token** 键：

- WinFrame：`title-bar` / `title-label` / `close-button` / `client-panel`；
- Dialog/ConfirmPopup：`confirm-button` / `cancel-button`（无 `dialog.` 前缀）。

另外 `id` 解析：

- `FindControl(fullId)` 依赖 `instance->controlsById`；parser 在 `LoadLayout` 结束才把 layout id 注册进实例表；组件实例 id 会被 `prefixIds` 改为 `instanceId__childId`；
- 运行时设计器写入需要知道实例前缀，不能假设裸 `childId` 可解析。

**建议**：

- 删除点号 handle 示例；`handle` 仅允许**当前宿主 GetPtr 的单个键**，在设计 v1.1 列出首批白名单（WinFrame 4 个、Dialog 2 个）；
- `id` 仅用于**组件子控件**，解析规则写死：`FindControl(instanceId + "__" + childId)`（或 parser 解析期直接按前缀后的 id 查找），裸 id 不保证；
- 目标解析失败/类型不匹配：禁用该组 + 诊断一次（沿用 CR20261116001 P7/P8）。

### B3. `apply` 三种模式语义未定义

设计 14 §5.2 定义 `immediate / after-create / recreate`，但未说明：

- 与 `create()` 内回放、parser 应用、主题 `applyControl` 的顺序；
- `immediate` 在 host 尚未 create/目标未创建时如何表现；
- `recreate` 是否意味着每次 recreate 都重新应用（与 after-create 重叠）。

**建议**：M2 只保留一种 **`after-create`**（parser 注册 → 宿主 create 后应用 → recreate 时回放）；删除 `immediate`/`recreate` 或给出精确定义/触发点。避免同一配置文件多路径应用导致重复写/覆盖主题。

### B4. `hostForwarded` 与 inner wins 的优先级矩阵缺失

设计同时写“hostForwarded 内嵌组不重复生成”和“inner wins”，但未给出：

- 顶层 `win-frame.font` / `colors.text`（hostForwarded）与 `title-label` 内嵌组同名字段同时存在时谁生效；
- `colors.close-button`（M1 别名）与内嵌 `close-button.colors.background` 的先后；
- 主题 `applyControl` 与 embedded 回放的先后（布局显式应优先）。

**建议**：在 §5.2/§5.6 增加优先级矩阵并冻结：

1. 布局顶层 hostForwarded 先应用；
2. 内嵌配置后应用（非 hostForwarded 字段内嵌优先）；
3. `colors.close-button` 先于内嵌 `close-button`（inner wins）；
4. 主题应用不得覆盖布局显式 embedded 值（沿用现有显式回放语义）；
5. 同一字段两条路径都写时，按上述顺序确定性覆盖，并补测试（E4）。

### B5. schema/严格校验与持久化职责

- `x-embedded-control` v2 增加 `id/ownership/apply` 等字段，`validate_layout --strict` 目前不校验注解内部结构；需明确未知字段/非法值是否诊断；
- `title-label` / `close-button` 必须作为 `win-frame` 的**属性**声明（object），且 `additionalProperties:false` 仍成立；`title-label` 是否与 `font/colors` 同时生成行要说明；
- `persist` 的 JSON 归属需明确：**引擎只保存用于回放的配置，不负责把配置写回布局 JSON**；设计器模型 `extended[persist]` 才是导出源；`persist:false` 必须 `serializable:false`（设计 11 已写，设计 14 需呼应）。

**建议**：

- schema 增加对 `x-embedded-control` 字段的最小元校验（`schema` 必须是已知 `$defs`、`handle/id` 二选一、`apply` 枚举值等；可在 validator 或 parser 诊断）；
- 明确 title-label/close-button 的属性声明、默认值与 strict 样例；
- 引擎只读配置用于 replay，不实现布局回写。

## 3. 非阻塞建议

1. **N1**：设计 14 §4.1 M1 与 CR20261203003 设计一致（`applyFontDecl` + `colors.text` + `kText` normal + 读回校准）；建议直接引用 M1 设计文档，避免两处口径漂移。
2. **N2**：设计 14 §4.2 M1 的 `colors.close-button` 需引用 CR20261203004 的 schema/helper；`close-button` 内嵌 Button 的 `include` 建议仅 `colors.background`（不开放 border/text/events）。
3. **N3**：设计 11 §5.8.3 默认安全过滤排除 `font`/`colors`，设计 14 §5.5 要求生成对象行；建议用显式 `include`（fixture 级）放开，不要全局取消排除，避免所有宿主的行膨胀。
4. **N4**：`ownership` 枚举建议只保留 `host`（M2），`instance` 留到 M3；`lazy/owned/serializable` 的默认值与现有 V1 行为对齐。
5. **N5**：测试口径：`caption-label` 回归当前为 79/79（非 53/53，设计 14 写的是早期基线）；建议改为“现有 `test_cr_slot_controls`/caption 测试全过”，避免数字过时。
6. **N6**：诊断：目标缺失/类型不符/未知字段各诊断一次，避免每帧刷日志；多选（设计器）目标不全时只读/禁用（P7/P8）。
7. **N7**：示例 `"exclude": ["text-shadow-blur", "events", ...]` 中 `text-shadow-blur` 与 `propertyMap.shadow.blur` 关系需说明（exclude 优先/映射后仍排除）。
8. **N8**：建议补 `EmbeddedPart v2` 的引擎实现分层：`LayoutParser` 解析/注册、`UIContext` 存储/查找、宿主 create 回放；避免把 applier 放在 `ControlImpl` 公共头。

## 4. 与设计 11 的一致性

- 设计 11 §5.8 的 `x-embedded-control` 契约（`schema/handle/persist/group/hostForwarded/include/exclude/propertyMap/lazy/owned/serializable`）与设计 14 §5.2 基本一致；
- 但设计 11 未包含 `id/ownership/apply` 三个 v2 字段，需在两份文档同步更新，避免设计器行生成与引擎解析出现两套契约；
- 设计 11 §5.8.3 的“默认排除 font/colors”与设计 14 §5.5 的“生成对象行”需在同一处说明（见 N3）。

## 5. 通过口径

修订 v1.1 后满足以下条件，引擎同意进入 M2 实施：

1. B1 明确实例级存储/生命周期与 create 回放入口；
2. B2 删除点号 handle，给出 handle 白名单与 id 前缀解析规则；
3. B3 收敛 `apply` 为单一 `after-create`（或给出完整时序）；
4. B4 给出 hostForwarded/inner wins/主题/别名优先级矩阵与测试；
5. B5 明确 schema 注解校验、属性声明、strict 样例与持久化职责；
6. 设计 11 与设计 14 契约字段同步（id/ownership/apply、默认过滤/对象行）。

M1（CR20261203003/004）不阻塞，可按各自设计先行实施。

## 6. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-03 | 引擎评审：方向认可；B1 存储/生命周期、B2 handle/id 寻址、B3 apply 模式、B4 优先级矩阵、B5 schema/持久化职责为阻塞；N1~N8 非阻塞；待设计器修订 v1.1 |
