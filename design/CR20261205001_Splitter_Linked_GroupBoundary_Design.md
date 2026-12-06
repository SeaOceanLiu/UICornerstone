# CR20261205001 设计：Splitter linked 组边界与布局参与规则（含 stretch-x/stretch-y）

> 状态：**v2 定稿：复核通过并实施（2026-12-06）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261205001（设计器 open / 引擎 open）
> 类型：bug（linked 组边界契约）+ requirement（anchor 扩展、布局参与判定）
> 关联：CR20261203008（v7 已 closed；原契约 `second.right=parent.right`）
> 讨论稿：`D:\GitSpace\CornerstoneDesigner\Temp\CR20261205001_Splitter_Linked_GroupBoundary_设计讨论.md`
> v1 评审：通过（附 2.1 模式查询 / 2.2 Priority ratio 事件 / 2.3 groupEdge 边界澄清 + G23~G28）
> 边界：本文档只做分析/设计；评审通过后才改源码。设计器侧配合项在 CR 内由设计器实施。

## 1. 问题与根因

### 1.1 用户现象

根节点（或普通 Panel）下放两个未铺满父容器的 Panel，中间放 Splitter：

- second 右侧留白；
- 拖动 Splitter / 设置 ratio / 键盘调整后，second 的右边界被扩展到 parent 右缘；
- 用户期望：**无布局时保持 second 原右/下边界**，Splitter 只改组内分割。

### 1.2 源码根因

1. v7 `Splitter::computeAvailableSpan` 使用 `parent->getRect().width/height` 作为跨度终点：
   ```cpp
   span = max(0, parentSize - origin - thickness);
   ```
   因此 `applySplitRatio` 总是把 second 送到 parent 边缘。
2. `isEngineManaged()` 只判断父 Panel 是否有 layoutEngine，不判断组内是否真的参与布局：
   - 根 layout=anchor 可能只为 StatusBar 等服务；
   - 组内 first/second/splitter 都没有 anchor 时，仍被当成 engine-managed，拖拽走 `updateEngineDrag` 权重路径，而不是 linked 组边界路径。
3. 现有 anchor 枚举（9 宫格 + top/bottom/left/right-stretch + fill）都会约束 Splitter 的分割轴，缺少“只约束跨轴、轴向留给 linked”的取值：
   - 竖条需要固定 Y/height、放开 X；
   - 横条需要固定 X/width、放开 Y。
4. `normalizeOrientationUnion` 的 cross-axis union 也未按 parent/group 边界裁剪。

结论：本 CR 必须同时修 **组边界** 与 **布局参与判定**；仅改 `computeAvailableSpan` 会继续被 anchor/flow/grid 模式覆盖。

### 1.3 实测记录（2026-12-05，临时探针，已删除）

用当前 v7 DLL/测试框架构造 parent=1280×400、first.x=80、second 原 `right=1000`、thickness=6 的 linked 组：

| 探针 | 操作 | v7 实测 | 期望（本 CR） |
|---|---|---|---|
| P1 | setLinkedControls + ratio=0.5 | `second.right=1280`（parent 边缘） | `second.right=1000`（组边界） |
| P2 | 外部把 second.right 改到 900，再 ratio=0.6 | `second.right=1280`（仍 parent 边缘） | 下一次操作采样 `900` |
| P3 | parent=50/thickness=6、second 原 right=50 的窄组 | `second.right=50`（parent 边缘） | groupEdge=50 仍有效；G24 另测 `groupEdge<6` 的退化 |

探针临时目标已删除，未改正式源码；结果文件 `Temp/CR20261205001_probe_result.txt`。

## 2. 目标与非目标

**目标**

1. 无布局/手工 linked 时，`second.right/bottom` 保持组边界（second 原右/下边界，且不超过 parent），不再强制 parent 边缘；
2. 组边界统一用于 `applySplitRatio`、`setSplitRatio` 反算、`updateDrag`、`endDrag`、`handleKeyEvent`、orientation union；
3. 新增 anchor 枚举 `stretch-x` / `stretch-y`（跨轴-only），并同步 PropertyNames、AnchorLayout、schema、parser、用户手册；
4. 按“组”判定布局参与：
   - 父 absolute/无布局、anchor 但组内无 anchor、三成员同 `stretch-y`（竖条）/`stretch-x`（横条）且跨轴 offset 一致 → 手工 linked（组边界）；
   - 父 h-flow/v-flow → 布局优先（引擎权重/分段拖拽），linked 组边界不适用；
   - 父 anchor 其他组合、grid → 布局优先，linked 自动拉伸禁用并提示；
5. 方向切换重新判定布局参与；布局优先时不强行 union；
6. 初始加载/重建以 second 原始 rect 为组边界；外部移动/缩放 second 后，下一次 linked 操作采样新边界；
7. 设计器 14 项 anchor 扩展到 16 项，按同一矩阵显示布局优先提示；
8. JSON/schema/现有 flow/anchor 场景、Splitter 既有测试不回归。

**非目标**

- 不实现 grid 内的 Splitter 专用分割语义（本 CR 仅定义为布局优先/禁用 linked 自动拉伸，后续可另立 CR）；
- 不改变 h-flow/v-flow 的权重/分段布局算法；
- 不新增 C ABI/Binding 函数（anchor 走既有 `SetEnum("anchor")`/`GetEnum`，布局判定不新增 ABI）；
- 不改变现有 14 个 anchor 值的几何语义。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 只把 parent 边界改为 second 原边界 | 解决用户现象，但无法表达“跨轴 anchor + 轴向 linked” | 不满足布局参与要求 |
| B. 保持 parent 边界，仅文档说明 | 与用户期望冲突 | 不采用 |
| C. 组边界 + 布局参与判定 + 扩展 `stretch-x/stretch-y` | 同时解决手工 linked、anchor 跨轴、root anchor 残留 | **采用** |
| D. 仅扩展 anchor，不改组边界 | second 仍被拉到 parent 边缘 | 不满足验收 |
| E. 允许三成员任意 anchor 组合的半布局 | 行为不可预测，易出现 anchor/linked 互相覆盖 | 不采用 |

## 4. 详细设计

### 4.1 anchor 扩展：stretch-x / stretch-y

`PropertyNames.h` 新增：

```cpp
PROP_CONSTEXPR const char* kJsonAnchorStretchX = "stretch-x";
PROP_CONSTEXPR const char* kJsonAnchorStretchY = "stretch-y";
```

`AnchorLayout::applyAnchor` 新增分支（`innerLeft/innerTop/innerWidth/innerHeight` 与现有实现一致）：

```cpp
} else if (anchor == PropertyNames::kJsonAnchorStretchX) {
    // 横向拉伸：X/width 填满，Y/height 保持
    x = innerLeft + offset.left;
    w = innerWidth - offset.left - offset.right;
} else if (anchor == PropertyNames::kJsonAnchorStretchY) {
    // 纵向拉伸：Y/height 填满，X/width 保持
    y = innerTop + offset.top;
    h = innerHeight - offset.top - offset.bottom;
}
```

语义：

| anchor | 约束 | 对竖条（axis=X） | 对横条（axis=Y） |
|---|---|---|---|
| `stretch-x` | X/width 填满，Y/height 不变 | 轴向被固定 → 布局优先 | 跨轴固定，轴向可 linked |
| `stretch-y` | Y/height 填满，X/width 不变 | 跨轴固定，轴向可 linked | 轴向被固定 → 布局优先 |

同步：

- `docs/schema/declarative-ui.schema.json` anchor enum 增加两项（14 → 16）；
- `LayoutParser` 解析 anchor 字符串无需新分支（沿用 `AnchorInfo.anchor`）；strict schema 校验新值；
- 用户手册 `docs/appendix/declarative-syntax.html` anchor 取值表、`docs/appendix/properties.html`、`docs/controls/panel.html` 补充；
- 设计器 `kAnchorValues` 14 → 16、属性面板显示完整语义（如“横向拉伸（Y 自由）”/“纵向拉伸（X 自由）”）。

### 4.2 布局参与判定（组级）

新增内部枚举与公开只读查询（供引擎测试/设计器联调；不新增 CABI）：

```cpp
enum class LinkedLayoutMode {
    Manual,        // 手工 linked：使用组边界
    FlowEngine,    // h-flow/v-flow：现有权重/分段拖拽
    LayoutPriority // anchor 非兼容组合 / grid / 未知布局：布局优先
};

LinkedLayoutMode getLinkedLayoutMode();   // 每次按当前 parent/anchor/orientation 动态计算
```

**设计器/C ABI 查询契约（v1 评审 2.1）**：不新增 C ABI 函数，暴露只读枚举属性：

```cpp
// PropertyNames.h
PROP_CONSTEXPR const char* kLinkedLayoutMode = "linked-layout-mode";
PROP_CONSTEXPR const char* kLinkedLayoutManual = "manual";
PROP_CONSTEXPR const char* kLinkedLayoutFlow   = "flow";
PROP_CONSTEXPR const char* kLinkedLayoutPriority = "priority";

// Splitter::getEnumProperty
if (strcmp(prop, PropertyNames::kLinkedLayoutMode) == 0) {
    switch (getLinkedLayoutMode()) {
        case LinkedLayoutMode::Manual: out = PropertyNames::kLinkedLayoutManual; return 1;
        case LinkedLayoutMode::FlowEngine: out = PropertyNames::kLinkedLayoutFlow; return 1;
        default: out = PropertyNames::kLinkedLayoutPriority; return 1;
    }
}
```

- `setEnumProperty("linked-layout-mode", ...)` 返回 0（只读）；
- 设计器用 `UICornerstone_GetEnum` / Binding `GetEnum("linked-layout-mode")` 读取，不复制判定逻辑；
- 该键仅运行期只读，不写入 schema，避免用户配置；
- 设计器 `normalizeSplitterUnionGeometry` 必须 gate：只有 `manual` 允许 host union；`flow`/`priority` 跳过；方向路径同样按该属性 gate；
- 引擎/设计器 G28 用同一属性逐项对齐，避免矩阵分叉。

`Panel` 新增锚点查询（只读；不改变 sparse 语义）：

```cpp
bool getChildAnchorProps(const Control* child, AnchorInfo& out) const;
// 返回 false：未显式 anchor 或仅设置 offset（hasAnchor=false）
```

判定算法：

```cpp
LinkedLayoutMode Splitter::getLinkedLayoutMode() {
    auto* p = dynamic_cast<Panel*>(getParent());
    if (!p || !p->getLayoutEngine()) return Manual;

    const string type = p->getLayoutEngine()->getType();
    if (type == PropertyNames::kLayoutTypeHFlow ||
        type == PropertyNames::kLayoutTypeVFlow) return FlowEngine;
    if (type != PropertyNames::kLayoutTypeAnchor) return LayoutPriority; // grid/未知

    AnchorInfo a, b, s;
    const bool ha = m_first && p->getChildAnchorProps(m_first, a);
    const bool hb = m_second && p->getChildAnchorProps(m_second, b);
    const bool hs = p->getChildAnchorProps(this, s);
    if (!ha && !hb && !hs) return Manual;   // 根 anchor 只服务其它控件

    if (!(ha && hb && hs)) return LayoutPriority;

    const char* need = m_orientation ? PropertyNames::kJsonAnchorStretchY
                                     : PropertyNames::kJsonAnchorStretchX;
    if (a.anchor != need || b.anchor != need || s.anchor != need)
        return LayoutPriority;

    // 只比较锚点实际使用的跨轴 offset
    if (m_orientation) {
        if (!sameFloat(a.offset.top, b.offset.top) ||
            !sameFloat(a.offset.bottom, b.offset.bottom) ||
            !sameFloat(a.offset.top, s.offset.top) ||
            !sameFloat(a.offset.bottom, s.offset.bottom)) return LayoutPriority;
    } else {
        if (!sameFloat(a.offset.left, b.offset.left) ||
            !sameFloat(a.offset.right, b.offset.right) ||
            !sameFloat(a.offset.left, s.offset.left) ||
            !sameFloat(a.offset.right, s.offset.right)) return LayoutPriority;
    }
    return Manual;   // 跨轴-only 全同：轴向 linked，跨轴 anchor
}
```

> `sameFloat` 建议容差 `1e-4`；anchor 字符串精确匹配。

判定矩阵：

| 父容器 | 组内 anchor | 模式 | 行为 |
|---|---|---|---|
| absolute/无布局 | 任意/无 | Manual | 组边界 linked |
| anchor | 三者均无 anchor | Manual | 组边界 linked（root anchor 残留不误判） |
| anchor | 竖条三者 `stretch-y` + 跨轴 offset 同 | Manual | 跨轴 anchor，轴向 linked，组边界 |
| anchor | 横条三者 `stretch-x` + 跨轴 offset 同 | Manual | 跨轴 anchor，轴向 linked，组边界 |
| anchor | 任一 9 宫格 / top/bottom/left/right-stretch / fill | LayoutPriority | linked 自动拉伸禁用 + 提示 |
| anchor | 仅一侧/混合/offset 不一致/轴向 anchor | LayoutPriority | 同上 |
| h-flow / v-flow | 任意 | FlowEngine | 现有权重/分段拖拽；组边界不适用 |
| grid / 未知 | 任意 | LayoutPriority | 布局优先；linked 自动拉伸禁用 + 提示 |

动态性：

- 每次 `getLinkedLayoutMode()` 重新读取 parent/anchor/orientation，不缓存；
- 方向切换后重新判定：竖条 `stretch-y` → 横条后变成轴向约束 → `LayoutPriority`，不强行 union（G11/G18）；
- anchor 属性运行期变化后，下一次 apply/drag/key/orientation 使用新判定；设计器 UI 提示按同一矩阵。

### 4.3 组边界 computeAvailableSpan

`computeAvailableSpan` 增加模式守卫与组边界：

```cpp
bool Splitter::computeAvailableSpan(float& origin, float& span,
                                    float& minFirst, float& minSecond) {
    if (getLinkedLayoutMode() != LinkedLayoutMode::Manual) return false;
    Control* p = getParent();
    if (!p || !m_first || !m_second) return false;
    if (m_first->getParent() != p || m_second->getParent() != p) return false;

    const float parentSize = m_orientation ? p->getRect().width
                                           : p->getRect().height;
    const SRect fr = m_first->getRect();
    const SRect sr = m_second->getRect();

    // 组边界：first/second 的并集，且不超过 parent。
    // 正常不重叠 (firstEdge <= secondEdge) 时 groupEdge == second 原右/下边界；
    // 重叠/异常 (firstEdge > secondEdge) 时取 union，避免裁掉右侧成员（G24）。
    const float firstEdge = m_orientation ? fr.left + fr.width : fr.top + fr.height;
    const float secondEdge = m_orientation ? sr.left + sr.width : sr.top + sr.height;
    const float groupEdge = std::max(0.0f,
        std::min(parentSize, std::max(firstEdge, secondEdge)));

    // 组边界小于 thickness 属无效退化：不 apply/不改几何，second 边界不承诺
    if (groupEdge < m_thickness) return false;

    const float maxOrigin = std::max(0.0f, groupEdge - m_thickness);
    origin = std::clamp(m_orientation ? fr.left : fr.top, 0.0f, maxOrigin);
    span = std::max(0.0f, groupEdge - origin - m_thickness);

    minFirst = std::clamp(m_minFirst, 0.0f, span);
    minSecond = std::clamp(m_minSecond, 0.0f, span - minFirst);
    return true;
}
```

关键点：

- **组边界取 union**：正常不重叠时等于 `secondEdge`；`firstEdge > secondEdge`（重叠/外部异常）时取 `groupEdge=firstEdge`，不裁掉任一成员；G24 覆盖；
- **不缓存 groupEdge**：每次从 first/second 当前 rect 采样；外部移动/缩放 second 后，下一次 apply/drag/key/orientation 使用新边界（G23）；
- `groupEdge` 不超过 parent；
- **退化规则**：
  - `groupEdge < thickness` → `computeAvailableSpan` 返回 false，apply/drag/key 不改几何；`second.right/bottom=groupEdge` 不承诺（G24）；
  - `groupEdge >= thickness` 但 `origin+thickness > groupEdge` → `origin` clamp 到 `groupEdge-thickness`，first 可被左移，`second.left=groupEdge`、width=0、`second.right=groupEdge`（边界仍成立，G24）；
- `span = groupEdge - origin - thickness`；正常 apply 后 `second.right/bottom == groupEdge`。

### 4.4 apply / ratio / drag / keyboard 组边界复用

- `applySplitRatio`：使用 `computeAvailableSpan` 的 `origin/span`；second right/bottom = `groupEdge`；跨轴仍取 Splitter 自身 rect；
- `setSplitRatio` 反算：`actual = first.width/height`；`ratio = actual / span`；
- `updateDrag` Manual 分支：`newPos = clamp(start + delta, origin+minF, origin+span-minS)`；`secondSize = span - firstSize`；second right/bottom = groupEdge；
- `endDrag`：委托 `setSplitRatio(candidate)`，使用同一 span；
- `handleKeyEvent`：`ratioStep = step / span`；
- `setRect` Manual 分支：仅 linked apply；Flow/Priority 只更新自身 rect；
- `normalizeOrientationUnion` 的 cross-axis 裁剪必须按方向取正确的轴：
  - 竖条（`m_orientation=true`）：cross-axis 是 **Y**，用 `top/bottom/height` 与 `parentH` 做 union；
  - 横条（`m_orientation=false`）：cross-axis 是 **X**，用 `left/right/width` 与 `parentW` 做 union；
  - 不得写反；G10 双向（V→H、H→V）分别断言；
- axis 方向仍由 `applySplitRatio` 用组边界计算；切换后 new cross-axis 组尺寸保持，轴向按组边界重算；
- Priority 模式不调用 union。

### 4.5 模式行为

| 模式 | setRect | setLinkedControls/setPtr | setSplitRatio | apply | updateDrag/endDrag | key | orientation |
|---|---|---|---|---|---|---|---|
| Manual | linked apply | apply | apply + moved | 组边界 | linked/组边界 | linked | union + apply |
| FlowEngine | 只自身 | 存指针，不 apply | 只 ratio 读回，不 moved/几何 | no-op | 现有 `updateEngineDrag`（实际权重变化时 moved） | no-op | 只方向/厚度 |
| LayoutPriority | 只自身 | 存指针，不 apply | 只 ratio 读回，不 moved/几何 | no-op | no-op（cursor 收尾，不 moved） | no-op | 只方向/厚度；重新判定 |

- `isEngineManaged()` 拆为 `getLinkedLayoutMode()`；原“父有 layoutEngine 就 engine-managed”不再使用；
- **Manual**：apply 后按实际 ratio 触发 moved（沿用 v7）；
- **FlowEngine**：`setSplitRatio` 只更新 ratio 读回，不触发 moved（几何由 flow/权重决定）；拖拽仍走 `updateEngineDrag`，实际几何变化时按 v7 触发 moved；
- **LayoutPriority**：`setSplitRatio` 只更新 ratio 读回，不触发 moved；拖拽/键盘不改几何、不触发 moved，避免“moved 但没动”；
- **Manual 无效退化**（`groupEdge<thickness`）：apply 返回 false；`setSplitRatio` 只更新 ratio 读回、不 moved；drag/key 不改几何（G24）；
- 设计器显示“布局优先，linked 自动拉伸已禁用”提示；
- grid 本 CR 定义为 LayoutPriority；若未来需要 grid 内分割，另立 CR；
- `consumePendingOrientation()` 仅 Manual 消费；若 attach 后判定为 Flow/Priority，清除 pending、不 apply。

### 4.6 初始加载、外部变更、保存重开

1. Parser/设计器设置 `first-linked`/`second-linked` 后，`setLinkedControls` 立即 apply；`computeAvailableSpan` 读取 second **原始** rect，保留其右/下边界；
2. 之后 apply/drag/key/orientation 都重新采样 first/second rect；外部移动/缩放 second 后，下一次 linked 操作采用新边界（不新增 watcher，G23）；
3. 保存/重开：模型 second rect 重新加载，apply 以该 rect 为边界；不会因加载顺序回到 parent edge；
4. 若 second 原始 rect 已达 parent 边缘，`groupEdge=parent`，与 v7 结果一致（T9/T10 可保留，但需显式构造 second 到 parent 边缘）；
5. 退化规则见 §4.3：
   - `groupEdge < thickness`：无效布局，不 apply/不改几何，second 边界不承诺（G24）；
   - `groupEdge >= thickness` 但 `origin+thickness > groupEdge`：origin clamp 到 `groupEdge-thickness`，`second.right/bottom=groupEdge`（宽度可为 0，G24）。

### 4.7 设计器侧配合（CR 内，设计器实施）

1. **anchor 枚举**：`kAnchorValues` 14 → 16，新增 `stretch-x`/`stretch-y`；属性面板显示完整语义；
2. **LinkedLayoutMode 查询**：设计器通过 `GetEnum(sp, "linked-layout-mode")` 读取 `manual|flow|priority`，不复制判定逻辑；
   - `normalizeSplitterUnionGeometry` 必须 gate：`manual` 允许 host union；`flow`/`priority` 跳过；
   - 方向切换、链接回放、拖拽 helper 同样按该属性 gate；
3. **align/拖拽 helper**：
   - `alignSplitterLinkedLayout` 不再把 second 扩展到 parent 边缘；保持 second 原宽度/组边界；跨轴-only 兼容时只固定跨轴；
   - `applySplitterDragRatio` 继续用 first 实宽/ratio 反推 span（引擎组边界与之一致）；
   - 方向切换后仍按 CR20261203008 §4.11 不调用 first-based align，改为 `syncModelsFromEngine()`；
4. **测试更新**：当前自测 `second.right=1280` 改为组边界；新增 G1~G28 设计器项；G28 与引擎逐项对齐；
5. 保存/导出/预览写回 second 组边界，不写 parent 边缘。

### 4.8 测试计划

新增/扩展引擎测试 `test_cr_splitter_group_boundary.cpp`（三后端，`auto=5`），并更新 CR3008 既有测试：

| 编号 | 场景 | 期望 |
|---|---|---|
| G1/T16 | absolute，second 右侧留白（如 parent 1280、second.right=1000） | 拖/ratio/键盘后 second.right=1000，first 宽度变化，不超 parent |
| G2/T17 | absolute，second 下侧留白（横条） | second.bottom 保持原值 |
| G3 | anchor 父、组内无 anchor | 同 G1（root anchor 不改变语义） |
| G4 | anchor，任一 9 宫格 | LayoutPriority；`linked-layout-mode=priority`；first/second rect 不变；ratio 读回可更新；moved=0 |
| G5 | anchor，任一 top/bottom/left/right-stretch | LayoutPriority；同上；不出现 anchor/linked 互覆盖 |
| G6 | anchor，fill | LayoutPriority；同上 |
| G7 | anchor，混合/仅 first/仅 second/仅 splitter | LayoutPriority + 提示；同上 |
| G8 | h-flow/v-flow，显式 linked | FlowEngine；权重/分段拖拽；`setSplitRatio` 只 ratio 读回/不 moved；组边界不生效 |
| G9 | grid，显式 linked | LayoutPriority；行为稳定/提示 |
| G10 | 无 anchor，V↔H 切换 | 新跨轴组尺寸保持；second 不越界 |
| G11 | 有 anchor，V↔H 切换 | 重新判定；Priority 不强行 union |
| G12 | root anchor 残留（StatusBar 删除后） | 组内无 anchor 仍 Manual/组边界 |
| G13 | anchor，竖条三者 `stretch-y` + 同 top/bottom offset | Manual；跨轴固定，轴向 linked；second.right=组边界 |
| G14 | anchor，横条三者 `stretch-x` + 同 left/right offset | Manual；跨轴固定，轴向 linked；second.bottom=组边界 |
| G15 | 仅一个成员 `stretch-y`/`stretch-x` | LayoutPriority |
| G16 | 三者 anchor 值/跨轴 offset 不一致 | LayoutPriority |
| G17 | 竖条用 `stretch-x` / 横条用 `stretch-y` | 轴向约束 → LayoutPriority |
| G18 | `stretch-y` 竖条切横条 | 重新判定 → LayoutPriority，不强行 union |
| G19 | schema/解析/导出/严格校验 | 16 项 anchor 完整往返，旧 14 值不变 |
| G20 | 保存/重开/预览 | 组边界、anchor、linked 状态一致；加载不回到 parent edge |
| G21 | 跨轴-only + offset | offset 生效，轴向仍由 linked 控制 |
| G22 | 三后端 + 全量回归 | 既有 anchor/Splitter 测试不回归 |
| G23 | 外部移动/缩放 second 后再 apply/drag/key | 使用新 groupEdge；不缓存旧值；second 原边界更新 |
| G24 | groupEdge 退化/重叠：`groupEdge<thickness`；`origin+thickness>groupEdge`；`firstEdge>secondEdge` | 不崩溃；`groupEdge<thickness` 不承诺 second 边界；其余 clamp origin 后 second.right=groupEdge；重叠取 union |
| G25 | anchor 仅 offset、无有效 anchor | `getChildAnchorProps` false；root anchor 下仍 Manual |
| G26 | Priority→Manual（如 `stretch-y` 横条切竖条） | 重新判定 Manual 后下一次操作 apply；不遗留 pending |
| G27 | LayoutPriority 下 setSplitRatio/键盘/拖拽 | geometry 不变；ratio 读回可更新；moved=0 |
| G28 | 设计器/引擎模式矩阵逐项一致 | G4~G7/G13~G18 的 `linked-layout-mode` 与提示一致 |

补充：

- CR3008 的 T9/T10 需把 second 原始 rect 显式构造到 parent 边缘，才能继续断言 `second.right=1280`；T16/T17 使用留白组边界；
- G13/G14 需要调用 `Panel::reflowChildren()`/`SetRect` 让 AnchorLayout 应用跨轴，再触发 linked 操作；
- G19 `validate_layout --strict`；G20 设计器保存/重开；
- G22 跑 `bash testing_scripts/run_regression.sh` 无 FAILED；
- G23 分别在 setSplitRatio / 鼠标拖拽 / 键盘三条路径采样；
- G24 的三个子场景分别断言：不崩溃、rect 语义、无 moved（无效布局）；
- G26 同时覆盖 Manual→Priority（G18）与 Priority→Manual；
- G28 由引擎 `linked-layout-mode` 与设计器 GetEnum 结果逐项对比。

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 组边界改变 v7 既有 parent-edge 验收 | T9/T10 显式 second 到 parent 边缘；新增 T16/T17；文档明确“组边界优先” |
| 组边界 union 与 second 原边界表述 | 正常不重叠 = secondEdge；重叠/异常 = union；G24 覆盖 |
| 退化 groupEdge | `groupEdge<thickness` 不 apply/不改几何；`origin` clamp 后 second.right=groupEdge（G24） |
| anchor 扩展影响旧 14 值 | 旧分支不变；schema/parser 仅新增枚举；G19 往返 |
| 引擎/设计器判定不一致 | `linked-layout-mode` 只读属性为单一查询契约；G28 逐项对齐；设计器 `normalizeSplitterUnionGeometry` 按模式 gate |
| root anchor 误判 | 组内无 anchor → Manual（G3/G12）；仅 offset 不算 anchor（G25） |
| 三成员 anchor 跨轴 offset 不一致 | LayoutPriority + 提示（G16） |
| 方向切换兼容性变化 | §4.2 动态判定；Priority 不 union（G11/G17/G18）；双向 G26 |
| 外部移动 second 后边界更新时机 | 不缓存 groupEdge；下一次 apply/drag/key/orientation 采样（G23） |
| Priority moved 语义 | ratio 读回可更新，但不触发 moved；geometry 不变（G4~G7/G27） |
| Flow/grid 行为回归 | Flow 保留 `updateEngineDrag`；grid 仅 Priority，不实现分割 |
| current tests 依赖 second 宽度 100 | 更新 fixture 显式设置 second 右/下边界；新增组边界用例 |

## 6. 评审关注点

1. **组边界公式**：`groupEdge = min(parentEdge, max(firstEdge, secondEdge))`；正常不重叠时等于 second 原右/下边界，重叠/异常取 union（不裁成员）；是否接受（G24）；
2. **模式查询**：新增只读枚举属性 `linked-layout-mode`（manual/flow/priority），设计器用 GetEnum 读取并按模式 gate；是否接受（不新增 CABI 函数）；
3. **布局参与判定**：无 anchor/根 anchor 残留/仅 offset → Manual；三成员同 `stretch-y`/`stretch-x` + 跨轴 offset 同 → Manual；其他 anchor → Priority；
4. **跨轴 offset 比较范围**：只比较实际使用的跨轴 offset（stretch-y 的 top/bottom、stretch-x 的 left/right），不要求四边全同；
5. **LayoutPriority 行为**：apply/drag/key 不改几何；`setSplitRatio` 更新 ratio 读回但不触发 moved；是否接受（G27）；
6. **groupEdge 退化**：`groupEdge<thickness` 不承诺 second 边界；`origin+thickness>groupEdge` clamp origin 后 second.right=groupEdge；是否接受（G24）；
7. **grid**：本 CR 定义为 LayoutPriority，不实现 grid 分割；后续另立 CR；
8. **anchor 扩展命名/显示**：`stretch-x`/`stretch-y` 及面板显示文案；
9. **外部变更采样时机**：不新增 second watcher，下一次 linked 操作采样（G23）；
10. **设计器侧 align**：`normalizeSplitterUnionGeometry` 只对 `manual` 执行；`flow`/`priority` 跳过；不再把 second 拉到 parent 边缘。

## 7. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-05 | 初版：组边界 `min(parent, max(first,second))`；新增 `stretch-x`/`stretch-y`；组级布局判定 Manual/Flow/Priority；apply/ratio/drag/keyboard/orientation 统一组边界；G1~G22 测试；待评审 |
| v2 | 2026-12-05 | 复核通过并实施：①只读属性 `linked-layout-mode`（manual/flow/priority）；②Priority/Flow `setSplitRatio` 只 ratio 读回、不 moved，Manual 实际变化才 moved；③groupEdge 正常=secondEdge、重叠=union；`groupEdge<thickness` 无效不 apply，`origin+thickness>groupEdge` clamp origin 后 second.right=groupEdge；④`stretch-x/stretch-y` AnchorLayout/schema/文档/测试；⑤G1~G28；引擎测试 `test_cr_splitter_group_boundary` **47/47**、CR3008 73/73、全量回归 **96 OK / 0 FAILED**；release + subModules 已同步（DLL SHA256 `ea6a17ec…`）；Schema strict / Release 头文件 PASS |
