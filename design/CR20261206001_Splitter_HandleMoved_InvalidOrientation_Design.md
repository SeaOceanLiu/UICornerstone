# CR20261206001 设计：手柄模式 setSplitRatio moved 恢复 + 无效 groupEdge orientation 早退

> 状态：**v1 定稿：复核通过并实施（2026-12-06）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261206001（设计器 open / 引擎 open）
> 类型：bug（CR20261205001 手柄模式回归 + 无效退化边界）
> 关联：CR20261205001（v2 closed；本 CR 为补丁）、CR20261127006（手柄模式 1:1）
> 边界：本文档只做分析/设计；评审通过后才改源码。

## 1. 问题与根因

### 1.1 阻塞：无 linked 手柄模式 setSplitRatio 不触发 moved

CR20261205001 v2 实施后的 `Splitter::setSplitRatio`：

```cpp
if (getLinkedLayoutMode() == LinkedLayoutMode::Manual && m_first && m_second) {
    ...
    fireMoved = (m_splitRatio != oldRatio);
}
// 无 linked：只更新 ratio，fireMoved 永远 false
if (fireMoved) { onSplitterMoved/CCallback }
```

- 设计器属性面板标签列 Splitter 是**无 linked 手柄模式**：`CreateSplitter` 后仅移动自身，由宿主 `moved` 回调更新 label-width；
- 自测通过 `SetRect(+40)` + `SetFloat("ratio",0.58)` 触发 moved，当前 v2 不触发 → `designer: property label splitter drag follows 1:1` FAIL；
- v7 行为：无 linked 时 ratio 实际变化也触发 moved；`Splitter_Design §8.9` 手柄模式契约依赖该行为；
- 设计 v2 的 Manual 语义是“apply + moved”，没有排除无 linked 手柄模式；这是实现遗漏，不是新语义。

### 1.2 边界：无效 groupEdge + 方向切换仍改跨轴

当前 `setOrientation` / `consumePendingOrientation`：

```cpp
normalizeOrientationUnion();   // 先改 m_rect 跨轴（X 或 Y）
applySplitRatio(m_splitRatio); // computeAvailableSpan 失败（groupEdge<thickness）→ 直接 return
```

结果：

- `groupEdge < thickness` 时 `applySplitRatio` 不布局，符合“无效不改几何”；
- 但 `normalizeOrientationUnion` 已经改了 Splitter 的跨轴 rect，违反 v2 “无效退化不改几何”；
- 若 `consumedPendingOrientation` 在 attach 后遇到无效 groupEdge，同样会留下跨轴 union 修改。

## 2. 目标与非目标

**目标**

1. `setSplitRatio` 在 `LinkedLayoutMode::Manual` 且 **无 first/second（手柄模式）** 时：
   - 更新 ratio 读回；
   - ratio 实际变化时触发 `moved`（onSplitterMoved + CCallback）一次；
   - 不 apply/不改任何控件 rect；
2. Manual 有 linked 面板：保持 v2 语义（合法 groupEdge apply + 实际 ratio 变化 moved；无效/ span=0 不 moved）；
3. FlowEngine / LayoutPriority：保持 v2（只 ratio 读回、不 moved、不改几何）；
4. `setOrientation` Manual 有 linked 面板时，先 `computeAvailableSpan`：
   - 无效（`groupEdge < thickness` / 非同一父 / 无 parent）→ 不调用 `normalizeOrientationUnion`、不 apply，跨轴 rect 不变；
   - 有效 → union + apply；
5. `consumePendingOrientation` 同样先校验 groupEdge；无效不 union/不 apply；
6. 补引擎测试与设计器 property splitter 回归；G1~G28/全量回归不回归。

**非目标**

- 不改变 FlowEngine/LayoutPriority 的 ratio/moved 语义；
- 不改变组边界公式、anchor 扩展、三模式判定；
- 不新增 ABI/Binding/schema；
- 不改变 `setSplitRatio` 对 linked 合法布局的 apply 行为。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. `setSplitRatio` 增加无 linked 手柄分支；orientation 先 compute 校验 | 最小补丁，恢复 v7 手柄 moved；无效不改跨轴 | **采用** |
| B. 所有 Manual 无 linked 都走 apply（无效果）再 moved | 可能误触发/无几何 | 不采用 |
| C. 无效 orientation 先 union 再回滚 | 状态复杂、易漂移 | 不采用 |
| D. 让设计器适配“无 linked 不 moved” | 改变 v7 API 行为，影响手柄模式契约 | 不采用（除非产品明确变更语义） |

## 4. 详细设计

### 4.1 setSplitRatio 分支

```cpp
void Splitter::setSplitRatio(float ratio) {
    const float oldRatio = m_splitRatio;
    m_splitRatio = std::clamp(ratio, 0.0f, 1.0f);
    bool fireMoved = false;

    if (getLinkedLayoutMode() == LinkedLayoutMode::Manual) {
        if (m_first && m_second) {
            // 有 linked：合法 groupEdge 才 apply + 反算实际 ratio
            float origin, span, minF, minS;
            if (computeAvailableSpan(origin, span, minF, minS)) {
                applySplitRatio(m_splitRatio);
                if (computeAvailableSpan(origin, span, minF, minS) && span > 0.0f) {
                    const float actual = m_orientation ? m_first->getRect().width
                                                       : m_first->getRect().height;
                    m_splitRatio = std::clamp(actual / span, 0.0f, 1.0f);
                    fireMoved = (m_splitRatio != oldRatio);
                }
            }
            // 无效 groupEdge / span=0：只 ratio 读回，不 moved
        } else {
            // 手柄模式：只更新 ratio 读回 + moved；不 apply/不改几何
            fireMoved = (m_splitRatio != oldRatio);
        }
    }
    // FlowEngine / LayoutPriority：只 ratio 读回，不 moved

    if (fireMoved) {
        if (m_onSplitterMoved)
            m_onSplitterMoved(std::static_pointer_cast<Splitter>(shared_from_this()), m_splitRatio);
        fireCCallback(PropertyNames::kEventMoved, CCallbackData::Float, &m_splitRatio);
    }
}
```

语义：

- 手柄模式：`SetFloat("ratio", r)` 的 ratio 读回更新；ratio 实际变化触发 moved 一次；Splitter/first/second rect 不变（应用侧自行 SetRect/维护布局）；
- 同一 ratio 重复设置不触发 moved；
- 有 linked 但无效 groupEdge：不 moved（CR20261205001 G24 保持）；
- 有 linked 且 span=0：不 moved（避免“moved 但没动”）；
- Flow/Priority：不 moved。

### 4.2 setOrientation 早退

```cpp
void Splitter::setOrientation(bool horizontal) {
    const bool changed = (m_orientation != horizontal);
    if (!changed) return;
    m_orientation = horizontal;
    if (!m_thicknessExplicit)
        m_thickness = horizontal ? ConstDef::SPLITTER_THICKNESS_H
                                 : ConstDef::SPLITTER_THICKNESS_V;

    const LinkedLayoutMode mode = getLinkedLayoutMode();
    if (mode != LinkedLayoutMode::Manual) {
        m_orientationPending = !(m_first && m_second);
        return;
    }

    Control* p = getParent();
    if (!m_first || !m_second || !p ||
        m_first->getParent() != p || m_second->getParent() != p) {
        m_orientationPending = true;   // 链接未齐：attach 后判定
        return;
    }

    // 先校验新方向的 groupEdge；无效不 union、不改跨轴
    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) {
        m_orientationPending = false;
        return;
    }

    m_orientationPending = false;
    normalizeOrientationUnion();
    applySplitRatio(m_splitRatio);
}
```

说明：

- `m_orientation`/`m_thickness` 已更新（属性读回变化），但 rect 跨轴/轴向均不变；
- `computeAvailableSpan` 使用**新方向**计算 groupEdge；union 只改新 cross-axis，不影响新 axis 的 groupEdge，因此先校验再 union 等价于 apply 的跨度；
- 有 linked 但 groupEdge 无效：`m_orientationPending=false`，不遗留 pending；
- 链接未齐：保持 pending，attach 后按 4.3 判定。

### 4.3 consumePendingOrientation

```cpp
bool Splitter::consumePendingOrientation() {
    if (!m_orientationPending) return false;
    Control* p = getParent();
    if (!p || !m_first || !m_second) return false;
    if (getLinkedLayoutMode() != LinkedLayoutMode::Manual) {
        m_orientationPending = false;
        return false;
    }
    if (m_first->getParent() != p || m_second->getParent() != p) return false;

    float origin, span, minF, minS;
    if (!computeAvailableSpan(origin, span, minF, minS)) {
        m_orientationPending = false;   // 无效不遗留 pending
        return true;                    // 已消费，调用方不再 apply
    }

    m_orientationPending = false;
    normalizeOrientationUnion();
    applySplitRatio(m_splitRatio);
    return true;
}
```

关键：

- 无效 groupEdge 返回 `true`（pending 已消费），避免 `setSecondControl` 再走 `applySplitRatio`；
- 非同一父返回 false（保留 pending，`setParent` 后可重试）；
- 无 parent/无 links 保留 pending；
- 合法时先校验再 union。

### 4.4 与 CR20261205001 模式语义

| 模式/状态 | setSplitRatio | moved | orientation 无效 groupEdge |
|---|---|---|---|
| Manual 无 linked（手柄） | ratio 读回，不 apply | ratio 变化时触发 | 不涉及 linked；方向切换只改方向/厚度 |
| Manual 有 linked 合法 | apply + 反算 | 实际 ratio 变化触发 | 先 compute；有效 union+apply |
| Manual 有 linked 无效 | ratio 读回，不 apply | 不触发（保持 v2） | 不 union/不 apply |
| FlowEngine | ratio 读回 | 不触发 | 不改几何 |
| LayoutPriority | ratio 读回 | 不触发 | 不改几何 |

## 5. 测试计划

扩展 `test_cr_splitter_group_boundary.cpp`（或新增 `test_cr_splitter_handle_moved.cpp`，三后端 `auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| H1 | 无 linked 手柄：`setSplitRatio(0.58)` | ratio=0.58；moved 回调/CCallback 各 1 次；Splitter rect 不变 |
| H2 | 无 linked 手柄：重复 set 同一 ratio | moved 不再触发 |
| H3 | 无 linked 手柄：`getFloatProperty("ratio")` | 读回 0.58；模式 `linked-layout-mode=manual` |
| H4 | 有 linked 合法：ratio 变化 | moved 仍按 v2 触发一次；几何按组边界 |
| H5 | 有 linked 无效 groupEdge：ratio 变化 | 不 moved、不改 rect（G24 保持） |
| H6 | Flow/Priority：ratio 变化 | 不 moved、不改 rect（G8/G27 保持） |
| H7 | 无效 groupEdge + `SetEnum(orientation)` | 方向/厚度读回变化；first/second/Splitter rect（含跨轴）均不变；moved=0 |
| H8 | 无效 groupEdge + pending：SetEnum（链接未齐）→ SetPtr | attach 后不 union/不改几何；pending 已清 |
| H9 | 有效 groupEdge + 方向切换 | union/apply 正常（G10/G18 保持） |
| H10 | 设计器 property label splitter | `auto=2` `property label splitter drag follows 1:1` 恢复；label-width 随 moved 更新 |
| H11 | 全量回归 | G1~G28、CR3008、clear links、handle drag、96 OK 不回归 |

设计器侧：

- `property label splitter drag follows 1:1` 回归用例恢复；
- 手柄模式依赖 `moved` 的 label-width 更新不需要改设计器代码；
- 无效 groupEdge 的 orientation early-return 由引擎保证，设计器 host union 仍需按 mode gate（CR20261205001 §4.11）。

## 6. 风险与处理

| 风险 | 处理 |
|---|---|
| 手柄模式 moved 恢复影响 linked 语义 | 仅 `Manual && !m_first && !m_second` 分支；有 linked 分支不变 |
| 重复 ratio 触发 moved | `m_splitRatio != oldRatio` 判断 |
| Flow/Priority 误触发 | 分支只进 Manual；H6 覆盖 |
| 无效 groupEdge orientation 仍改跨轴 | 先 `computeAvailableSpan`，无效直接 return；H7/H8 |
| pending 永久残留 | 无效时清 pending；非同一父保留待 setParent |
| 设计器 property splitter 仍不回 | H10 联调；必要时设计器确认只依赖 SetFloat+moved |
| 既有测试依赖无 moved | 全量回归；H1/H2/H4/H5/H6 覆盖 |

## 7. 评审关注点

1. 无 linked 手柄模式 `setSplitRatio` 触发 moved 是否恢复 v7 契约（推荐）；若产品要改为“不 moved”，需明确变更 API/手柄语义；
2. 无 linked 手柄模式 moved 是否只触发 onSplitterMoved，还是同时 CCallback（设计沿用 v7：两者都触发）；
3. 无效 groupEdge 的 orientation：方向/厚度读回允许变化、rect 不变，是否接受；
4. `consumePendingOrientation` 无效时清 pending 并返回 true，是否接受；
5. H7/H8 的 rect 断言范围（Splitter 跨轴 + first/second 全部）；
6. 设计器 property splitter 回归是否只需引擎 moved 恢复，还是还需设计器同步调整。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-06 | 复核通过并实施：Manual 双侧无 linked 手柄 setSplitRatio moved 恢复（单侧半链接不 apply/不 moved）；invalid groupEdge orientation/consume 先 compute 且不 union，`m_orientationDirty` 支持恢复后下一次 apply 归一；H1~H8 测试；group boundary **57/57**、全量回归 **96 OK / 0 FAILED**；release + subModules 已同步（DLL SHA256 `8b0b093e…`）；Schema strict / Release 头文件 PASS |
