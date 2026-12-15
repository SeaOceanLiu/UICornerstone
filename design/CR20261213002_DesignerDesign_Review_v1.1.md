# CR20261213002 设计复审（v1.1）：嵌套组件部件运行期重放

> 评审方：UICornerstone 引擎
> 复审日期：2026-12-13
> 对象：`D:\GitSpace\CornerstoneDesigner\design\18_嵌套组件部件运行期重放设计.md` v1.1
> 上一版：`design/CR20261213002_DesignerDesign_Review.md`
> 状态：**v1.1 复审意见（已被 v1.2 复审取代，见 `CR20261213002_DesignerDesign_Review_v1.2.md`）**

## 1. 结论

v1.1 已明显收敛：rootKey、ComponentRoot、ComponentFrame、single-writer、destroy/detach/id-change 通知、epoch/重入、N8a~N8j 都是正确方向，上一轮 P0-1~P0-4 的主要问题已响应。

但以下两个问题仍会直接导致实现行为错误，必须修订：

1. **`releaseLayout()` 清空 NestedPartStore 与 `beginBuild/commitBuild`/初始 flush 的顺序冲突**；
2. **`ComponentRoot.outer` 指针在 root 销毁顺序中可能悬垂**，且 root marker 清理与 nested root 通知顺序未定义。

另有若干 P1 实施注意。

## 2. v1.1 已闭环项

| v1.0 P0 | v1.1 落点 | 复核 |
|---|---|---|
| rootId 裸 id/无 id/重复/改名 | rootKey、生成 id、重复拒绝、id-change marker | 方向正确；见 P0-2 生命周期 |
| root 销毁清理 | destroy 清理 + nested root 标记 outer dirty | 方向正确；见 P0-2 |
| 嵌套 A root 标记外层 B | `ComponentRoot.outer` + onControlCreated 标记 outer | 方向正确；见 P0-2 指针生命周期 |
| 注册路径/partPath | ComponentFrame、childSegment、内部段、长度前缀 PathKey | 基本可执行；见 P1 |
| single-writer | nested leaf 只写 NestedStore，outer 走 M3 | 正确；需实现时确认初始 apply |
| destroy/detach/id-change | 通知表与 N8d/N8i | 方向正确；见 P1 |
| flush | LoadLayout 后/theme 前 + Update 前；epoch/8 pass | 方向正确；见 P0-1 顺序 |
| root 解析 | rootKey -> ComponentRoot.root，不走 controlsById | 正确 |
| target missing | 保留 entry、Warning、恢复重放 | 正确 |

## 3. P0 阻断项

### P0-1 `releaseLayout()` 清空 store 与初始 build/flush 的顺序冲突

v1.1 同时规定：

- §4.3 `parseLayout` 内 `beginBuild() → ... → commitBuild()`，并注册/保留新 entries；
- §3.1 `releaseLayout`/`destroy` **清空整个 NestedPartStore 与 componentRoot marker**；
- §6.1 初始 flush 在 `UICornerstone_LoadLayout` 的 `bench->addControl(root)`/id 注册之后、`applyThemeAllRoots` 之前。

但当前 `UICornerstone_LoadLayout` 的实际顺序是：

```text
parser.parseLayout(...)       // beginBuild/commitBuild，注册新 root/entries
instance->releaseLayout();    // 按 v1.1 会清空刚注册的 entries/marker
instance->bench->addControl(root);
...                           // 初始 flush
```

按 v1.1 字面实现，**新布局刚注册的 NestedPartStore 与 componentRoot marker 会在 `releaseLayout()` 中被清空**，初始 flush 无 entry 可应用，N8a/N8b 全部失败。

**要求**明确一种可行语义：

- 推荐：`releaseLayout()` 只清空“旧布局 root”的 entries/marker，保留本次 build 的新 root；或
- `beginBuild()` 记录旧 rootKey 集合，`releaseLayout()` 不整体 clear，`commitBuild()` 再删除未出现的旧 root；或
- 调整 `UICornerstone_LoadLayout` 顺序，但不得破坏 L6b（parse 失败保留旧布局）。

必须写清楚 `releaseLayout`、`beginBuild`、`commitBuild`、初始 flush 的先后关系，并补 N8 初始加载用例。

### P0-2 `ComponentRoot.outer` 指针生命周期与 root 通知顺序未定义

§3.1 的 marker 使用：

```text
ComponentRoot* parent;
ComponentRoot* outer;
```

但 root 销毁时：

- 外层 root 的 `~ControlImpl()` 会先清理 marker/entries，再递归析构子 root；
- 嵌套 root 的 `onControlDestroyed()` 若再通过 `outer` 指针标记 outer dirty，`outer` 可能已从 store erase 或对象已析构；
- `onControlCreated(A root)` 依赖 `outer` 指针，若外层 root 已经被销毁/重建，指针不可靠；
- `rootKey -> ComponentRoot.root` 也有同样 root 指针生命周期问题。

**要求**：

- `ComponentRoot` 内部关联使用 `outerRootKey/parentRootKey`，不要只用裸 `ComponentRoot*`；通知时通过 rootKey 查 marker，找不到则安全跳过；
- 明确 root 销毁顺序：外层 root 清理 entries 后，嵌套 root 的 destroy 通知不得再 dereference 外层 marker；
- 明确 `onControlDestroyed`/`onControlDetached`/`onControlIdChanged` 在 `UIContext::isActive` 失效时的 no-op；
- N8j 增加“外层 root 销毁后再销毁嵌套 root/子 target”的顺序测试。

## 4. P1 实施注意

### P1-1 `ComponentFrame` 的 childSegment/内部段注册细节

§4.3 已给出方向，但实施时需锁定：

- `childSegment` 的 key 是展开前 id 还是 prefix 后 id；父 frame 必须在子 `instantiateComponent` 前完成映射；
- 未被 parts 暴露的组件实例使用 `#<instanceId>` 内部段时，该 instanceId 必须是稳定展开 id，不能使用尚未生成的随机段；
- 多级 C→B→A 的 `pathPrefix` 需逐层拼接，且内部段不能与公开 part 名冲突；
- `prefixIds` 后同时登记 prefixed id，子 frame 用 `instanceJ.id` 查找；
- path 长度前缀编码需覆盖 `#`、`/`、空串等边界，附一个小例子测试。

### P1-2 single-writer 的初始 apply 时点

v1.1 规定 nested leaf 只写 NestedStore、不写 A 根 M3 store。需要明确：

- parser `applyComponentParts()` 对 nested leaf 是否只创建/注册 config，不立即 apply；
- 初始应用统一由 LoadLayout addControl 后的 flush 承担；
- 顶层 M3 leaf 仍由 M3 原路径处理，不进入 NestedStore；
- `applyComponentParts()` 的旧行为（立即 `applyEmbeddedConfigTo`）必须按 frame 分支拆分，避免解析期双写。

建议在 N8h 中加入“首次加载后、flush 前/后”各一次断言，确认 nested leaf 只应用一次、无重复 explicit 记录。

### P1-3 `onControlIdChanged` 需要同步更新 config.id

§5.1 规定 reindex `entriesByTarget` 与 `entry.targetId`，但 `EmbeddedConfig.id` 也保存 targetId；如果只更新 entry 而 config 保留旧 id，后续诊断/重放会不一致。建议：

- 统一 `entry.config->id` 与新 targetId 同步（或明确 config.id 不参与运行期解析，仅诊断）；
- root 改名只更新 marker.instanceId，不重写子控件 targetId（v1.1 已说明）；
- 冲突时旧 entry 保留、Warning 不覆盖。

### P1-4 `onControlDetached` 与 `controlsById` 的“仍在 outer 子树”校验

设计已要求 target 必须在 outer 子树，但实施需给出判定：

- `RemoveChild` 只移入 detached pool、`controlsById` 仍可能命中；
- flush 需用父链/outer marking 判断 target 是否仍属于 outer root，而不是只看 `controlsById`；
- detach 后 target 同 id reattach 应重新标记 dirty 并重放。

### P1-5 beginBuild/commitBuild 的失败与空布局路径

- `parseLayout` 失败/无 controls：`beginBuild` 后是否 `abortBuild`？旧 entries 是否保留？
- `commitBuild` 删除未出现的旧 root 时，必须同时清理 `entriesByTarget`；
- 多次 LoadLayout、无 id 新 rootKey、旧 rootKey 复用边界需测试。

### P1-6 测试矩阵落地

N8a~N8j 方向完整，但需给引擎自动化 C 编号/测试文件/探针：

- 外层/内层根 recreate（同指针 vs 新指针）；
- target remove/detach/reattach/id change；
- 双实例 warning；
- 重复 flush explicit 次数；
- theme late；
- v4 初次加载与 M3 回归。

## 5. 通过口径

- P0-1：明确 `releaseLayout`/`beginBuild`/`commitBuild`/初始 flush 顺序，保证新 entries 不在 release 中被清空；
- P0-2：marker 关联改 rootKey 安全查找，定义 root 销毁顺序与嵌套 root 通知 no-op；
- P1 可在实施阶段落地，但 P1-2（single-writer 首次 apply）和 P1-3（config.id）需在 v1.1.x 明确。

满足后 CR20261213002 可进入实施准备。v4 仍保持双方 closed，N8 不从 v4 验收回滚。

## 6. 评审记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-13 | 首轮评审：需修订后复审；P0-1~P0-4 |
| v1.1 | 2026-12-13 | 复审 v1.1：大部分 P0 已闭环；仍 P0-1 releaseLayout 顺序、P0-2 outer 指针生命周期；P1-1~P1-6 实施注意 |
