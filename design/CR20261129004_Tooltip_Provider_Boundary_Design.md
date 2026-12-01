# CR20261129004 设计：Tooltip Provider 延迟 Dismiss 与缓存复位缺陷

> 状态：**v3 定稿：复核通过并实施（2026-11-30）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261129004（设计器 open / 引擎 open）
> 类型：bug（CR20261129003 实施后的 Provider 边界行为）
> 关联：CR20261129003（Provider 主体）、CR20261129001（浮层绘制）、CR20261129002（padding）
> 边界：本文档只做引擎分析/设计；收到评审通过并确认实施后才改源码。

## 1. 问题与根因

设计器代码检视 CR20261129001~003 实施后发现 2 个 Provider 边界缺陷（不影响设计器 v1，设计器尚未接 Provider）+ 2 个文档/边界小项。

### 1.1 延迟 Dismiss 丢失 `dismissedKey`（bug）

现有实现（`src/Tooltip.cpp`）：

```cpp
void TooltipManager::dismiss() {
    if (m_inProvider) { m_pendingDismiss = true; return; }   // 未记录 dismissedKey
    hideOverlay();
    if (!m_activeKey.empty()) m_dismissedKey = m_activeKey;
    m_hoverSince = 0;
}
```

Provider 回调内 Dismiss → 仅 `m_pendingDismiss=true`；回调返回后 `endFrame` 只 `hideOverlay()` 并返回（未写 `dismissedKey`）。下一帧同候选仍激活（延迟已过、token 未变），立即重新显示——Dismiss 实际只生效一帧。

| 帧 | 期望 | 现状 |
|---|---|---|
| N（回调内 Dismiss） | 本帧不显示 | 不显示 ✓ |
| N+1（鼠标仍悬停） | 保持隐藏（需离开再进入） | **重新显示 ✗** |
| N+k 离开再进入 | 重新调用 Provider 并显示 | 显示但未重新调用 ✗（见 1.2） |

### 1.2 Provider 缓存未在候选离出/切换时复位（bug）

`m_providerToken/action/text` 只在 `setProvider()` 时清空。`endFrame` 中：

- `candidateAllowed()` 失败（候选移出/被遮挡）→ 仅 `hideOverlay()`、清 `m_activeKey/m_dismissedKey`；
- 候选切换（`same == false`）→ 仅重置 `m_activeKey/m_activeRect/m_hoverSince`。

两者都不清 Provider 缓存。移出后再次悬停**同一候选（key/rect/text 相同）**时 token 相等 → 不再调用 Provider：

| Provider 结果 | 期望（离开再进入） | 现状 |
|---|---|---|
| Suppress | 重新调用；再次决定抑制/显示 | 永久隐藏（旧 action=-1）✗ |
| Replace | 重新查询最新业务文本 | 显示首次查询的旧文本 ✗ |
| KeepDefault | 重新调用一次（计数 +1） | 不调用 ✗ |
| Dismiss + 离开再进入 | 重新调用并显示 | 不调用 ✗ |

### 1.3 文档小项（非阻塞）

CR20261129003 设计 v4 §4.3.6 仍写 `struct TooltipResult { action; text; }` + `std::function<TooltipResult(const TooltipContext&)>`；实际交付为：

```cpp
enum class TooltipResult { Keep, Replace, Suppress };
using TooltipProvider = std::function<TooltipResult(const TooltipContext& ctx, std::string& out)>;
```

头文件/手册已与实现一致，只需同步设计文档。

### 1.4 极端 padding 边界小项（非阻塞）

`showOverlay` 的钳制只用于盒子尺寸计算；`TooltipOverlay`（Label）文本排版仍用主题原始 `content-padding`。当 padding 超过钳制上限（>256，或左右之和 > `maxWidth-8`）时，盒子按钳制值、文本按原始值，文本可能被裁/偏移。

## 2. 目标与非目标

**目标**

1. Provider 内 Dismiss：本帧及后续帧保持隐藏，直到鼠标离开候选再进入（与普通 Dismiss 语义一致）；离开再进入重新调用 Provider。
2. 候选离出/切换：清空 Provider 缓存；重新悬停同一候选必须重新调用（Suppress/Replace/KeepDefault 行为一致）。
3. 保持既有正确语义：同帧重复 draw 不重复调用；同候选持续悬停不重复调用；设置/解绑 Provider 清残留。
4. 极端 padding 下盒子与 Label 排版使用同一组钳制后数值。
5. 设计文档与最终 Binding API 一致。
6. 不新增 ABI/JSON/属性；不改变既有事件与绘制语义。

**非目标**

- 不改变 Provider 的调用时机（延迟 + 遮挡门控之后）；
- 不增加坐标参数/结构体版本位（后续 CR）；
- 不改变 Dismiss 的公开返回值/事件；
- 不处理工具提示多行排版算法本身。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 最小状态修复 | dismiss pending 记录 key，回调返回后写 `dismissedKey`；提供 `clearProviderCache()` 在离开/切换时调用；showOverlay 应用钳制后 padding | 改动集中、语义与既有 Dismiss 一致 | **采用** |
| B. Provider 缓存改为按帧失效 | 每帧清 token，靠帧内去重 | 会导致持续悬停每帧重调 Provider，违背“同候选一次” | 不采用 |
| C. 引入显式 Provider 会话状态机 | 独立状态枚举管理 | 过度设计，改动面大 | 不采用 |

## 4. 详细设计

### 4.1 延迟 Dismiss 补全（A1）

`TooltipManager` 增加成员：`std::string m_pendingDismissKey;`

```cpp
void TooltipManager::dismiss() {
    if (m_inProvider) {
        m_pendingDismiss = true;
        m_pendingDismissKey = m_activeKey;   // 记录“要 dismiss 的候选”
        return;
    }
    hideOverlay();
    if (!m_activeKey.empty()) m_dismissedKey = m_activeKey;
    m_hoverSince = 0;
}
```

`endFrame` Provider 返回后的 pending 分支：

```cpp
if (m_pendingDismiss) {
    m_pendingDismiss = false;
    hideOverlay();
    if (!m_pendingDismissKey.empty()) m_dismissedKey = m_pendingDismissKey;
    m_pendingDismissKey.clear();
    m_hoverSince = 0;
    return;   // 本帧不显示
}
```

- 下一帧：`m_dismissedKey == m_activeKey` → 走既有“已 dismiss 保持隐藏”分支；
- 鼠标离开 → 无候选分支清 `m_activeKey`，并将 Provider 缓存复位（4.2）；再进入重新计时/重新调用；
- `setProvider()` 解绑/重设时同步清 `m_pendingDismissKey`。

### 4.2 Provider 缓存生命周期（A2）

新增私有辅助：

```cpp
void TooltipManager::clearProviderCache() {
    m_providerToken.clear();
    m_providerAction = 0;
    m_providerText.clear();
}
```

调用点：

| 时机 | 是否清缓存 | 理由 |
|---|---|---|
| `!candidateAllowed()`（移出/被遮挡） | 是 | 离开即失效，再进入重新查询 |
| 候选切换（`same == false`） | 是 | 新候选/key/rect/text 必须重新查询 |
| 同候选持续悬停、重复 draw | 否 | 维持“同候选一次” |
| `m_pointerDown` / `m_dismissedKey` 抑制 | 不单独清 | 鼠标仍在该候选上；离开时由无候选分支清 |
| `setProvider()` 设置/解绑 | 是（已有） | 防旧结果残留 |
| `setEnabled(false)` | 是 | 关闭时清理状态 |
| 实例销毁 | 随对象析构 | — |

注意：`same == false` 在首次进入时也会发生（`m_activeKey` 为空），清空缓存无副作用；rect 变化（候选移动）按设计 token 含 rect，应重新调用，符合预期。

### 4.3 极端 padding 与 Label 排版统一（A3）

`showOverlay` 调整顺序：

1. 每次重新应用主题前，先把 overlay 恢复为默认基线：`setMargin({0,0,0,0})` + `setContentPadding({8,6,8,6})`，再按主题 apply（避免主题移除 padding 后残留上一次值）；
2. 读取 padding → 按 §4.3 既有顺序钳制（单边 `[0, min(256, maxWidth/2)]` → 总和比例 → 文本区 ≥8px）；
3. **把钳制后的四边设回 overlay**：`m_overlay->setContentPadding(Margin{padL,padT,padR,padB})`（Label 覆写会重算行偏移）；
4. 盒子/换行计算使用同一组 `padL/padT/padR/padB`；签名记录钳制后的值。

效果：`padding` 超限时盒子与文本一致（文本不因原始 padding 被裁），默认 8/6 与常规主题视觉不变。

### 4.4 文档同步（A4）

`design/CR20261129003_Control_Tooltip_Property_Provider_Design.md` §4.3.6 更新为最终 API：

```cpp
struct TooltipContext { Control control; std::string key; std::string defaultText; };
enum class TooltipResult { Keep, Replace, Suppress };
// Replace 使用 out；空 Replace 等价 Suppress
using TooltipProvider = std::function<TooltipResult(const TooltipContext& ctx, std::string& out)>;
bool SetTooltipProvider(TooltipProvider provider);
```

### 4.5 实施注意（评审 v2）

1. **A3 顺序**：`setContentPadding` 必须在 `setCaption` / `setRect` 之前调用（Label 覆写会重算行偏移），再设置 caption/rect；
2. **签名记录**：`m_lastPadding` 记录**钳制后**的四边值（与 overlay 实际 padding 一致），避免主题代际比较反复重排；
3. **缓存清理**：`clearProviderCache()` 在首次进入（`same==false` 且 token 为空）时调用无副作用；切换后同一帧只调用 Provider 一次；
4. **pending dismiss 与候选切换同帧**：记录回调当时的 `m_activeKey`；回调返回后只写 `dismissedKey`，新候选下次进入重新计时；
5. **断言口径**：T1 明确“下一帧仍隐藏 + 离开再进入调用计数 +1”；T6/T7 断言 overlay 实际 content-padding 为钳制值 / 恢复默认 8/6。

### 4.6 与既有语义的关系

- 普通（非回调内）Dismiss 行为不变；
- 同帧重复 `Render`/`RenderOverlays` 不重复调用 Provider（token 未变）；
- Suppress 仍“保持到候选变化/移出”，移出后重新进入可再次调用；
- Replace 文本仍参与换行/尺寸/翻转；
- 不新增 ABI；Binding 实现不变（仅设计文档同步）。

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 回调内 Dismiss 与候选切换同帧竞争 | pending key 记录当时的 `m_activeKey`；回调返回后若候选已变化，仅写 dismissedKey，下次进入按新候选处理 |
| 缓存清理导致高频调用 | 仅在离开/切换时清；同候选持续悬停不重调（既有测试 B3 锁定） |
| 极端 padding 设置后主题签名误判 | 签名记录钳制后的 padding；主题代际仍触发重排 |
| 其他使用 `dismiss()` 的内部路径 | 非回调内直接走原逻辑，无行为变化 |

## 6. 测试计划

扩展 `test/test_cr_tooltip_cr2900x.cpp`（三后端）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | Provider 返回 0 且回调内 Dismiss | 本帧隐藏；下一帧仍隐藏；移出再进入 → 重新调用并显示 |
| T2 | Provider Suppress → 移出 → 重新进入 | 再次调用（计数 +1）；再次抑制 |
| T3 | Provider Replace → 移出 → 重新进入（业务文本变化） | 显示新的 Replace 文本 |
| T4 | 同候选同帧重复 draw | Provider 只调用一次（沿用 B3） |
| T5 | 候选切换（移到另一控件） | 新候选调用一次；旧 token 不生效 |
| T6 | 极端主题 padding（如 `400` / `"300 300"`） | overlay content-padding 被钳制；文本不裁；盒子不超 maxWidth |
| T7 | 主题移除 padding（切回无 padding 主题） | 恢复默认 8/6（不残留上一次） |
| T8 | 既有 29001~003 全量 | `test_cr_tooltip_cr2900x` 全过；`run_regression.sh` 无 FAILED |

## 7. 文档、手册与交付

- 无需更新 schema/属性/Runtime API 文档（无新键/无 ABI 变化）；
- 同步 CR20261129003 设计文档 §4.3.6；
- 发布：make_release + subModules 同步；回归/Schema strict PASS；清单「引擎」置 closed。

## 8. 评审关注点

1. pending Dismiss 记录 `m_activeKey` 的时机（回调内）与回调返回后候选已变化的处理是否接受（本设计：仅写 dismissedKey，按新候选下次处理）；
2. 缓存清理放在“无候选/候选切换”两处，`m_pointerDown` 抑制路径不单独清是否接受；
3. 极端 padding 是否接受“设置钳制值到 overlay”的方案（替代“文档声明不保证可读”）；
4. 是否需要在本次一并增加 `Provider 调用次数` 只读调试计数（本设计不增加）。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-29 | 初版：确认延迟 Dismiss 丢 dismissedKey、缓存未离出复位两处根因；最小状态修复方案；极端 padding 统一；文档 API 同步；测试 T1~T8；待评审 |
| v2 | 2026-11-30 | 回应评审：补 §4.5 实施注意（setContentPadding 顺序、m_lastPadding 记录钳制值、缓存清理无副作用、pending dismiss 同帧切换、T1/T6/T7 断言口径）；待复核 |
| v3 | 2026-11-30 | 实施：pending dismiss key + dismissedKey 应用；clearProviderCache（离出/切换/关闭）；padding 基线恢复 + 钳制值回写 overlay；29003 §4.3.6 Binding API 同步；测试 E1~E11 通过（tooltip 49/49） |
