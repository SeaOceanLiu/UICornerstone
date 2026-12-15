# CR20261213002 设计复审（v1.2）：嵌套组件部件运行期重放

> 评审方：UICornerstone 引擎
> 复审日期：2026-12-13
> 对象：`D:\GitSpace\CornerstoneDesigner\design\18_嵌套组件部件运行期重放设计.md` v1.2
> 上一版：`design/CR20261213002_DesignerDesign_Review_v1.1.md`
> 状态：**通过（附实施注意）**；可进入引擎实施准备

## 1. 结论

v1.2 已闭环上一轮两项 P0：

- **active/staging 事务**明确 parse 失败保留旧 active、release 只清 active、commit 后 initial flush，解决了 `releaseLayout` 清空新 entries 的顺序冲突；
- **rootKey + weak_ptr + rootKey 关联**替代裸 `ComponentRoot*`，并定义外层 root 先销毁、嵌套 root 后析构的 no-op 路径，解决了 marker 悬垂。

P1-1~P1-6 也已落成规则。结论：**通过（附实施注意）**，可进入实施准备；以下 R1~R6 需在实现/测试中固化。

## 2. P0 复核

| 上轮项 | v1.2 落点 | 复核 |
|---|---|---|
| P0-1 releaseLayout 顺序 | §6.1 active/staging：begin → parse → 失败 abort / 成功 release(active) → add/ids → prepare → commit → flush → theme | 已闭环 |
| P0-2 root 裸指针生命周期 | §3 `parentRootKey/outerRootKey`、root weak_ptr、外层先清子树 marker、嵌套 no-op | 已闭环 |
| P1-1 childSegment/PathKey | prefix 后 id、PublicPart/Internal、长度前缀示例 | 已落实 |
| P1-2 single-writer 初始 apply | 嵌套 leaf 只写 staging，不立即 apply；commit 后 flush 一次 | 已落实 |
| P1-3 config.id 同步 | id 改变复制 config，同步 entry/config/反向索引 | 已落实 |
| P1-4 detach/reattach | onControlAttached/Detached、detached、outer 子树校验 | 已落实；见 R1 |
| P1-5 失败/空布局 | abort/空布局/连续加载/rootKey 不复用 | 已落实 |
| P1-6 测试矩阵 | C17~C28、test_cr_nested_component_runtime、debug snapshot | 已落实 |

## 3. 实施注意

### R1. target 事件匹配的时序与子树传播

`onControlCreated` 在 `ControlImpl::create()` 内触发时，target id/`controlsById` 可能尚未注册；仅依赖 create 匹配会漏掉“create → SetId → addControl”的顺序。实施时需确保：

- `onControlAttached` 在 `addControl` 完成且 id 注册后重新匹配 target；
- `onControlIdChanged` 对“先 create 后 SetId”路径 reindex 并 dirty；
- 父容器 detach/reattach 时，应对子树内所有 target entry 设置/清除 detached（或 flush 按 outer 子树判定），不能只处理被直接通知的 target；
- N8d/N8i 需覆盖直接 target 移除/恢复、父容器移除/恢复、先 create 后 SetId 三种顺序。

### R2. `releaseLayout`/staging 的实现必须与 v1.2 字面一致

当前 `UICornerstone_LoadLayout` 是 parse 成功后 `releaseLayout()`；实现时：

- `releaseLayout` 只清 **active** entries/markers，不得触碰 staging；
- `beginNestedPartBuild` 后 parse 失败/空布局必须 `abortNestedPartBuild`，旧 active 完全保持（L6b）；
- `commitBuild` 在 `bench->addControl`/`controlsById` 注册之后、initial flush 之前；
- `prepareLayoutAnis` 在 commit 前不得应用 nested leaf（building=true 的通知 no-op）；
- 连续 LoadLayout 的 rootKey 不复用；staging/active 的双向索引都要清理。

N8k/C27 必须验证 parse 失败时旧布局颜色不变、成功时新布局 initial flush 生效。

### R3. rootKey/weak_ptr 清理顺序

- `rootKeyByControl` 是临时 index，`~ControlImpl` 开始时先摘除；不要持久保存 `Control*`；
- `ComponentRoot.root` 使用 `weak_ptr`，marker erase 在 root 析构前；flush 找不到 marker 或 lock 失败一律 Warning/no-op；
- 外层 root 销毁先清 `outerRootKey == 本 key` 的子树 marker/entries/索引/dirty；嵌套 root 后析构查不到 marker；
- `target` 销毁先剪 `controlsById`，但 entries 保留，等 target missing/recover；
- N8l/C28 需覆盖外层先销毁、嵌套/target 后销毁的顺序。

### R4. Parser single-writer 与 frame 实现

- `applyComponentParts()` 需要知道当前 frame 是 outer 还是 nested；nested leaf 只创建 config 并写 staging，不调用 `applyEmbeddedConfigTo`；outer leaf 保持 M3 原行为；
- `ComponentFrame.childSegment` 在 `prefixIds` 后、`parseControl` 前建立；public part 与 internal 段使用类型化 PathKey；
- 未暴露组件实例的 internal 段必须使用展开后的 prefixed id；C→B→A 逐层拼接；
- 路径示例、重复 target、空 parts、模板默认 parts 需在 C17/C24 中覆盖。

### R5. `onControlIdChanged` 的 config 不可变处理

`EmbeddedConfig` 是 const；reindex 需 clone 后同步：

- `entry.targetId`；
- `clone.id`；
- `entriesByTarget` 旧/新索引；
- 冲突/空 id 只 Warning，不覆盖旧 entry。
- root 改名只更新 marker.instanceId；不要误改子控件 targetId/PathKey。

### R6. 测试与探针

- C17~C28 按 v1.2 矩阵落成；N8h 必须分别断言 flush 前（nested parser 未应用）与 flush 后（颜色正确且 explicit 只一次）。
- `nestedPartDebugSnapshot()` 仅测试构建可见，返回 root/entry/epoch/warn/detached 计数；不要进入 CABI。
- 额外覆盖：外层 root recreate 同指针/新指针、内层 A recreate 不重建子控件、target 直接/父容器移除、双实例 warning、id 改冲突。
- M3/v4 全量回归、strict、Debug/Release 零警告。

## 4. 通过口径

v1.2 设计通过；实现按 R1~R6 固化即可开始 CR20261213002。若 R1/R2 出现实现分歧（target 事件时序或 release/staging 顺序），应回到本文档更新，不要直接以“实现方便”改变语义。

## 5. 评审记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-13 | 首轮：需修订后复审；P0-1~P0-4 |
| v1.1 | 2026-12-13 | 复审：大部分 P0 闭环；P0-1 release 顺序、P0-2 outer 指针 |
| v1.2 | 2026-12-13 | 复审：active/staging、rootKey/weak_ptr、P1-1~P1-6 已落实；通过（附实施注意） |
| v1.2 实施 | 2026-12-14 | 引擎核心交付：NestedPartStore/生命周期/事务/flush；第一轮 34/34。复检整改 3 P0/5 P1 后 72/72、全量 106 OK；N8c 转 CR20261214001；DLL `82eda6a0…` |
