# CR20261213002 设计评审：嵌套组件部件运行期重放

> 评审方：UICornerstone 引擎
> 评审日期：2026-12-13
> 评审对象：
> - `D:\GitSpace\CornerstoneDesigner\design\18_嵌套组件部件运行期重放设计.md` v1.0（2026-12-13）
> - `D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261213002
> 关联：CR20261213001/v4、CR20261211003/M3、`design/14_通用内嵌控件能力扩展设计.md`
> 状态：**v1.0 首轮意见（已被 v1.1 复审部分取代，见 `CR20261213002_DesignerDesign_Review_v1.1.md`）**

## 1. 结论

方向正确：NestedPartStore 放在 `UIContext` pimpl、只存 rootId/path/targetId/config/不存 Control 指针、按 id 重新解析、dirty root + 安全点 flush、复用 M3 `applyEmbeddedConfigTo`，符合现有 M3/CR12001 的延迟应用思路。

但 v1.0 还不能直接进入实施，主要有 4 个 P0 缺口：

1. **root 身份/生命周期不完整**：rootId 的缺失、重复、改名、销毁清理，以及嵌套 A 根 recreate 如何标记外层 B root 未定义；
2. **嵌套 entry 的注册路径未定义**：parser 栈如何得到 partPath 前缀/外层 rootId，哪些 leaf config 写入 NestedPartStore，如何避免与 A 根 M3 store 重复；
3. **触发点覆盖不足**：只靠 `create/setContext` 无法覆盖 target 移除、id 改变、组件根销毁，N8d/N8i 不可判定；
4. **flush 语义/order 未闭合**：初始 parse flush 的时机、outer root 指针/id 解析、entry 覆盖/清理、reentrancy 与重复应用边界不明确。

建议补 v1.1 后再审。

## 2. 认可的设计点

- `NestedPartStore` 不保存 `Control*`，target 每次通过 `controlsById[targetId]` 重解析，符合悬垂指针防护方向；
- 以 rootId + 规范化 partPath 为主键、targetId 反向索引，支持多实例隔离和 target 替换；
- dirty root + 安全点 flush，而不是在 create 链中即时 apply，方向正确；
- 复用 M3 `applyEmbeddedConfigTo`/显式值记录，避免破坏主题/字体/属性契约；
- target 缺失 Warning 一次、保留配置、恢复后继续应用，语义正确；
- 不改变 v4 JSON/schema/validator，N8 与 v4 解耦；
- N8a~N8i 测试方向完整。

## 3. P0 阻断项

### P0-1 rootId 的生命周期、唯一性和嵌套根关联未定义

§3.1/§3.2 用 `rootId` 作为 store 主键，但没有定义以下行为：

1. **无 id 实例**：`LayoutParser::instantiateComponent()` 当前可用 `_comp_<name>` 作为 idPrefix；rootId 是实例 id 还是实际展开后的根 id？`controlsById[rootId]` 能否找到 root？若不能，flush 无法获得 rootPtr。
2. **重复 rootId**：两个 component instance 使用同一 id 时，`controlsById` 已经是最后写入，NestedPartStore 的 `entriesByRoot[rootId]` 会串实例；必须报错/拒绝注册，或使用实例唯一 token（pointer/序列）而不是裸 id。
3. **rootId 改名**：运行期 `SetControlId`/设计器改名后，`root pointer -> rootId`、`entriesByRoot`、`entriesByTarget` 都会失效；设计 §10 决策 3 仍待定，但 N8i 需要可判定行为。
4. **root 销毁清理**：§3.1 说“外层实例销毁/布局清空时删除”，§4.2 说“组件根销毁时 remove”，但当前 `ControlImpl::~ControlImpl()` 只调用 `removeEmbeddedConfigs(this)`；没有 `onControlDestroyed/removeNestedPartsForRoot` 的挂点。rootId 被新实例复用时会继承旧 entries。
5. **嵌套 A 根 recreate 如何标记外层 B root**：store entries 以最外层 B root 为 key；`onControlCreated(A root)` 目前只会 `dirtyRoots.insert(A rootId)`，不会标记 B root。N8b（A 根 recreate）在 A 根不重建子控件时不会触发 target create，B 不会被 flush。需要 `component root -> owner outer rootId` 映射，或 entriesByTarget 增加“根/后代”索引。

**要求**：在 §3/§5 明确 rootId 生成规则（必须唯一且可由 controlsById 解析）、重复/改名策略、root marker 清理 hook、嵌套 root 的 owner root 关系；无 id 实例要么生成并注册稳定 root id，要么本 CR 不支持。

### P0-2 嵌套 entry 的注册路径与归属未定义

§4.1 只写“嵌套 leaf part 创建 M3 EmbeddedConfig 时，同时向最外层组件实例根写入”，但 `applyComponentParts()` 当前只知道当前组件的 partName/root，无法得到：

- 外层 partPath 前缀（如 `inst_A_1/btn1` 中的 `inst_A_1`）；
- 当前组件是“外层暴露的组件目标”还是“模板内部未暴露的组件实例”；
- 最外层 rootId 是 B、C 还是当前 A；
- 哪些 leaf 应写入 NestedPartStore，哪些应继续走 A 根的 M3 `EmbeddedConfigStore`。

`LayoutParser` 现有的 `m_instantiationStack` 只有组件名，没有 rootId/partPath；`parseControl` 也不会把外层 part 名传给子组件。必须给出可执行算法，例如：

```text
Frame { rootId, componentName, partPathPrefix, outerFrame }
```

- 在 `instantiateComponent()` 压栈时，根据 instanceJ.id → 外层 part 描述符 id 的映射得到 part 名；
- `applyComponentParts()` 生成 leaf config 时，取 frame 的 outermost rootId + pathPrefix + partName；
- 只有经由外层公开 part 的嵌套实例才写入 NestedPartStore；顶层 M3 实例仍写 A 根 `EmbeddedConfigStore`；
- 同一 leaf 是否双写（A 根 M3 + outer Nested）必须明确；建议 NestedPartStore 保存 v4 合并后的 effective leaf config，并避免重复应用/重复 theme explicit 记录。

还需说明：

- B 模板中 A 实例未被 B `parts` 暴露时，A 自己的 parts 默认值由谁重放（A 根 M3 还是 NestedStore）；
- 一个 leaf 同时有模板默认、B 实例覆盖、外层 C 覆盖时，store 只保存最终 effective config，还是保留多条按顺序应用；
- 同一 rootId/path key 重新解析时旧 entry 如何替换，`entriesByTarget` 反向索引如何清理；
- 根 reload 时未再出现的旧 entry 如何删除（仅按 key 覆盖会留下已删除的 part）。

### P0-3 触发点只覆盖 create/setContext，N8d/N8i 不可判定

§4.2 只在 `ControlImpl::create()/setContext()` 通知 `onControlCreated`：

- **target 移除**不会触发 create；若 root 模板未被 recreate，dirty 不会置位，N8d 的“target 缺失 Warning”可能永远不发生；
- **target 同 id 替换**依赖新 target create；若替换流程先摘除后挂载，最终 create 可以，但需明确 `RemoveChild`/`AddChild` 的路径；
- **target id 改变**：旧 targetId 不再命中 `entriesByTarget`，新 id 也不命中；没有 id-change hook，N8i 无法诊断；
- **组件根销毁**：没有 `ControlImpl::~ControlImpl()`/detach 清理 NestedPartStore 的 hook；
- **派生控件 create 未调用 `ControlImpl::create()`**：root marker 可能不被触发；需要确认 Panel/WinFrame/Dialog 等模板根均覆盖，或改用统一生命周期钩子。

**要求**：补 `onControlDestroyed`、`onControlIdChanged`（或明确运行期 id 改名不支持并写入边界）、target/root detach 通知，以及 create/setContext 之外的 dirty 触发点。N8d/N8i 必须有可执行测试路径。

### P0-4 flush 时机、root 解析与重复应用语义未闭合

§4.2 建议 parse 后 flush + Update 前 flush，但没有确定：

1. **初始 flush 挂点**：`LayoutParser::parseLayout()` 返回后 `LoadLayout` 才 `bench->addControl(root)`；如果 flush 在 parser 内，目标/root 可能还未挂树；如果 flush 在 addControl 后，必须明确在 theme 之前还是之后。建议放在 `UICornerstone_LoadLayout` 的 `addControl`/id 注册之后、`applyThemeAllRoots` 之前，并在 `UICornerstone_Update` 开头再次 flush。
2. **rootPtr 解析**：flush 用 `controlsById[rootId]` 取 root；无 id/重复 id/root 未注册时如何处理？`applyEmbeddedConfigTo(rootPtr, config, target)` 的 host 参数语义需明确（outer root 还是 target 根）。
3. **entry 应用顺序**：同一 target 多条 entry（模板默认、B 实例、C 实例）是按注册顺序应用，还是 store 只保留 effective leaf？若多条，后写是否覆盖先写；若一条，注册时应完成 deep merge，不能再叠加。
4. **reentrancy**：`applyEmbeddedConfigTo` 可能触发 `Label::setFontSize/recreate` → `create` → `onControlCreated`，flush 期间又产生 dirty。设计写“reentrancy guard”，但未说明 dirty 是延后到下一安全点、丢弃还是循环处理。
5. **幂等**：同一 entry 重复 flush 是否会重复 `recordExplicit*`、重复 apply；`generation` 可选但 N8f 需要断言。
6. **删除/清空**：`UIContext::releaseLayout`、`UIContext::destroy`、root 销毁分别清理什么；`entriesByTarget` 与 `entriesByRoot` 双向索引如何保持一致。

## 4. P1 实施注意

- **rootId/path key 编码**：part 名目前允许 `#`，`rootId + "#" + partPath` 可能碰撞；建议结构化 key（rootId → path map）或禁止保留字符。
- **warnOnce key**：rootId + path + reason 已定义；需保证两个 B 实例同路径各自 warning（N8e）。
- **root marker 生命周期**：`root pointer -> rootId` 映射需要控制图清理；不要只依赖 `controlsById` 字符串。
- **NestedPartStore pimpl 可见性**：`UIContext.h` 不引入 JSON；建议与 EmbeddedConfigStore 一样只在 `.cpp` 完整定义，公开方法只做 opaque 通知。
- **性能**：`ControlImpl::create/setContext` 每次通知 `onControlCreated`；需在无 store/无 root 时快速返回，避免每控件分配/查找。
- **主题顺序**：N8g 需明确 flush 在 theme 之后还是之前；若 flush 在 theme 后，`recordExplicit*` 需保证下一次 theme 应用仍尊重显式值；若 theme 在 flush 后，显式值记录不能晚于 target 首次应用。
- **测试矩阵**：N8a~N8i 是设计器测试名，引擎需给出 C/N8 自动化用例、构造 target 替换的 API/测试探针；明确“同 id 替换”和“id 改变”的测试方式。
- **无 id 实例**：若本 CR 不支持，必须在 §5/§10 明确拒绝或要求稳定 id；不要留下“rootId fallback 可能找不到”的隐式行为。

## 5. 建议补齐后的通过口径

1. P0-1：rootId 唯一/可解析；无 id/重复/改名/销毁策略确定；嵌套 A root 能标记外层 B root；清理 hook 落地。
2. P0-2：partPath 注册算法、outer root 归属、M3 store 与 Nested store 的双写/去重规则确定；reload 旧 entry 清理。
3. P0-3：destroy/id-change/目标移除触发点与 N8d/N8i 测试路径落地。
4. P0-4：初始/Update flush 挂点、root 解析、entry order、reentrancy、幂等、双向索引清理确定。
5. P1 可在实施阶段处理，但 N8 自动化矩阵和用户文档计划需在 v1.1 补全。

## 6. 评审记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-13 | 首轮评审 design/18 v1.0：方向通过；P0-1 root 生命周期/嵌套根关联、P0-2 entry 注册路径/归属、P0-3 destroy/id-change 触发、P0-4 flush 时机/幂等；结论需修订后复审 |
