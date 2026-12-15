# CR20261213002 引擎实现记录：嵌套组件部件运行期重放

> 状态：引擎核心实施完成，待设计器联调；N8c 转 `CR20261214001`
> 设计依据：`D:\GitSpace\CornerstoneDesigner\design\18_嵌套组件部件运行期重放设计.md` v1.2（双方评审通过）
> 关联评审：`design/CR20261213002_DesignerDesign_Review_v1.2.md`、设计器 `Temp/CR20261213002_Engine_Implementation_Review.md`

## 1. 实现范围

- `NestedPartStore` pimpl 挂到 `UIContext`：active/staging roots 与 entries、`rootKey`/`ComponentRoot`、`entriesByTarget` 反向索引、dirty/warned 集合。
- `LayoutParser` 增加 `ComponentFrame` 栈与类型化 `PathKey`；nested leaf 只写 staging，不直接 apply（single-writer）。
- `LoadLayout` 事务：`begin` → parse staging → 失败 `abort` 保留旧 active / 成功 `release(active)` → 挂载/注册 id → `commit` → initial flush → theme。
- `UICornerstone_Update` 安全点 flush；`ControlImpl` create/destroy/attach/detach 通知；`UICornerstone_SetControlId` 重索引与 config.id 同步。
- 运行期 target 缺失/不在子树/detached：保留 entry，warning 一次（键含 outerRootKey + path + reason），不半写。

## 2. 两轮设计器代码检视修复

第一轮（2026-12-13/14）：

- C→B→A `pathPrefix` 拼接父层，避免实例路径串层。
- flush 删除 targetId 前缀兜底，严格 `inSubtree`；`applyNestedPartConfig` 增加 `isLive` + `schemaMatches`。
- `SetControlId` 冲突前置、同步 `m_jsonId`；`onControlIdChanged` 支持 oldId 为空时按 newId 命中 entry 标脏。
- 父容器 detach/reattach 扫描子树 entries；`addEntry` 替换更新反向索引；commit 拒绝同 targetId 多 PathKey；processing 抑制生命周期通知；`rootByControl` 无条件清理。

第二轮（2026-12-14 复检）：

- **P0 父容器 early-return**：`onControlAttached/Detached` 的精确 target 分支不再提前 `return`，子树 entries 扫描始终执行；N8d 增加父容器 remove/add 用例。
- **P0 target 事件指针校验**：attach/detach/destroy 命中 entry 时同时校验 `controlsById[targetId] == ctl`，旧 target 与新 target 同 id 时不会误改 replacement entry。
- **P0 attach 早于 SetId**：`onControlIdChanged` 在 newId 命中 entry 且 ctl 位于已 attach 的 outer root 子树时清除 `detached` 并标脏；空 id 后恢复/改名通过 `ControlImpl::m_lastRegisteredId` 找回原 entry，避免索引悬空。
- **P1-2**：`onControlDestroyed` 在 processing 期间仍执行 marker/entry/controlsById 清理，只抑制 `markDirty`（`suppressDirty`）。
- **P1-3**：flush 的 `processing` 改为 RAII `ProcessingGuard`，异常路径不会永久卡住。
- **P1-4**：`onControlIdChanged` 与 create/attach 同口径抑制 processing 重入。
- **P1-5**：`ControlImpl::create` 仅在 `m_isCreated` 0→1 时发 `onControlCreated`。
- **P1-6**：设计器 `build/sdl3/Debug/UICornerstone.dll` 属于设计器构建目录（只读约定），需设计器重新构建/拷贝；引擎已同步 `subModules/UICornerstone/UICornerstone.dll`。

## 3. 测试矩阵 C17~C28

测试文件：`test/test_cr_nested_component_parts.cpp`，共 **72/72**。

| 编号 | 对应 | 覆盖 | 结果 |
|---|---|---|---|
| C17 | N8a | 外层 B 根 recreate，两实例八色互不影响 | 通过 |
| C18 | N8b | 内层 A 根 recreate，不重建子控件，颜色保持 | 通过 |
| C19 | N8c | A 内 target 整体替换 | **转 CR20261214001** |
| C20 | N8d | target/父容器 detach-reattach；同 id 恢复重放 | 通过 |
| C21 | N8e | 两个 B 实例同路径 target missing 各自 warning | 通过 |
| C22 | N8f | 重复 flush 幂等、applied 不增长、无 detached 残留 | 通过 |
| C23 | N8g | 运行期主题晚应用不覆盖嵌套显式值 | 通过 |
| C24 | N8h | `autoFlush=false` 证明 parser 未应用；initial flush 每 entry 恰好一次 | 通过 |
| C25 | N8i | id 变更重索引、冲突拒绝、空 id 恢复、类型不符只诊断 | 通过 |
| C26 | N8j | 无 id 稳定生成、连续加载无残留、重复实例 id 拒绝 | 通过 |
| C27 | N8k | 非法/空布局保留旧 active、索引一致 | 通过 |
| C28 | N8l | 外层 root 先销毁，再销毁持有的嵌套 root/target，无 UAF/重复 erase | 通过 |

测试探针（仅测试构建，不进入 CABI）：

- `UIContext::nestedPartDebugSnapshot()`：roots/stagingRoots/entries/refs/markers/epoch/applied/detached/dirty/warned/autoFlush/building/processing。
- `UIContext::setNestedPartAutoFlush(bool)`：C24 前后半程断言用；生产默认 true。

## 4. 验证

- `test_cr_nested_component_parts`：Debug/Release **72/72**。
- 专项（Debug/Release）：destroy-id 11/11、M3 component parts 13/13、embedded v2 30/30、embedded dialog 32/32、embedded label 53/53、checkbox caption 32/32。
- 全量回归：**106 OK / 0 FAILED**。
- validator：ctest 32/32；`validate_layout --strict` 全量 layouts **PASS**。
- Release DLL SHA-256：`82eda6a063c4a9f11c615fdea8c47a4279885195e03bafc03e292534ae3b40c7`；release/submodule 已同步。

## 5. 未纳入 / 后续

- N8c 运行期 reparent Button caption/颜色崩溃：`CR20261214001`，需最小复现、调试器调用栈/ASAN；不在 NestedStore 层打补丁。
- 设计器 Debug DLL 同步与联调由设计器会话执行。
