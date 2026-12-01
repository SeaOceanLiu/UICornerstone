# CR20261129001 设计：Tooltip 被 Canvas 子视口遮挡（绘制阶段）

> 状态：**v4 定稿：已通过单点复核并实施（2026-11-29）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261129001（设计器 open / 引擎 open）
> 类型：bug（最终合成顺序）
> 关联：CR20261127004（Tooltip 候选/遮挡/浮层基础）、CR20261129002（主题 padding，影响浮层尺寸）、CR20261129003（显式 tooltip/provider，复用同一浮层）
> 边界：本文档只做引擎设计；设计器侧不改代码（其帧序已调用 `RenderOverlays`）。评审通过并收到实施指示后才改源码。

## 1. 问题与根因

### 1.1 现象

- 设计器属性面板靠近窗口右缘；TreeView 长标签（如 ListView `columns`）悬停时，Tooltip 因右侧空间不足向左翻转，覆盖到 Canvas 区域。
- 实际显示时，Tooltip 落在 Canvas 上的部分被 Canvas 内容盖住/截断，只剩属性面板一侧可见。
- 不是候选/遮挡判断错误：候选已正确选中，Tooltip 也已生成，只是**绘制得太早**。

### 1.2 当前绘制链

```
宿主帧序（设计器 App::run，只读参考 CornerstoneDesigner/src/App.cpp:702-704）
  m_ui->Render();                 // UICornerstone_Render(owner)
  m_canvas->RenderViewport();     // 子视口 UICornerstone_Render(canvas)
  m_ui->RenderOverlays();         // 只重绘 Popup/Menu/Dialog
  Present();

引擎内部
  UICornerstone_Render(instance)            // src/UICornerstoneAPI.cpp:1049-1061
    pushClip(instance->viewport)
    bench->draw()                           // src/Bench.cpp:79-86
      TooltipManager::beginFrame()
      Panel::draw()                         // 控件/浮层绘制，登记候选
      TooltipManager::endFrame()            // src/Tooltip.cpp:112-167
        ... 选候选/计时/布局 ...
        m_overlay->draw()                   // ← 此刻已经画完
    popClip()

  UICornerstone_RenderOverlays(instance)    // src/UICornerstoneAPI.cpp:1503-1513
    pushClip(instance->viewport)
    for bench 顶层可见浮层: child->draw()   // 不含 Tooltip
    popClip()
```

```mermaid
sequenceDiagram
    participant Host as 宿主帧循环
    participant Owner as 主 UI (owner)
    participant Canvas as Canvas 子视口
    Host->>Owner: UICornerstone_Render()
    Owner->>Owner: bench.draw() → Tooltip.draw()（当前：此时已画）
    Host->>Canvas: RenderViewport() / UICornerstone_Render()
    Canvas-->>Owner: 绘制 Canvas 内容，覆盖 Tooltip 区域
    Host->>Owner: RenderOverlays()
    Owner->>Owner: 重绘 Popup/Menu/Dialog（当前不含 Tooltip）
    Host->>Host: Present()
    Note over Owner,Canvas: 修复后：Tooltip 移到 RenderOverlays 末尾（子视口之后）
```

- 主 UI 的 Tooltip 在 `m_ui->Render()` 内已经绘制；
- 随后 `m_canvas->RenderViewport()` 把 Canvas 内容画到同一帧缓冲，覆盖 Tooltip 与 Canvas 重叠的区域；
- `RenderOverlays()` 只补画 Popup/Menu/Dialog，不补画 Tooltip；
- 因此只要 Tooltip 向左/向下翻转到子视口区域，就必然被后绘制的子视口盖住。

### 1.3 为什么现有 occluder 不能解决

`TooltipManager` 的 occluder 只决定“候选是否被浮层压制”，不改变最终合成顺序。当前问题发生在候选通过之后，属于**帧合成阶段**问题，不能通过候选 rect、occluder 或缩小 `maxWidth` 修复。

### 1.4 设计器侧约束（来自 CR）

- Tooltip 必须是所有普通控件、Popup/Menu/Dialog、子视口之上的**最终浮层**；
- 仍裁剪到实例视口；
- 子视口归属/激活逻辑不变（owner 在 `activeViewport` 时不自绘）；
- 不参与命中/焦点，不拦截鼠标；
- 缩放/DPI、右/下边缘翻转继续正确；
- 设计器已按 `Clear → owner.Render → 子视口.Render → owner.RenderOverlays → Present` 调用，不希望再改帧序。

## 2. 目标与非目标

### 2.1 目标

1. Tooltip 在宿主最终 overlay 阶段绘制，位于本实例所有普通控件、Popup/Menu/Dialog 和所有子视口内容之上。
2. 不要求设计器改帧序；设计器现有 `RenderOverlays()` 调用即可修复。
3. 单实例/无子视口宿主行为不变（仍只调用 `Render()` 也能显示 Tooltip）。
4. 子视口 Tooltip 由 owner 的 overlay 阶段统一补画，仍按各自 viewport 裁剪；只有活动视口的 Manager 可见。
5. Tooltip 不进入控件树，不参与命中/焦点/事件；`RenderOverlays` 不改变鼠标路由。
6. 同帧重复调用 overlay 通道不产生二次 alpha 叠加。
7. 保留现有延迟、候选、occluder、边缘翻转、缩放/DPI、主题、`DismissTooltip` 语义。

### 2.2 非目标

- 不调整 Tooltip 候选/遮挡算法（CR20261127004 已交付）。
- 不新增独立 Tooltip 控件或控件树节点。
- 不改变 Popup/Menu/Dialog 的既有 overlay 绘制语义。
- 不引入多窗口/跨进程合成；Tooltip 仍限制在所属实例视口内。
- 不解决“普通兄弟控件重叠但无 occluder”的既有提示问题（非本 CR）。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | 缩小 `maxWidth` / 强制右侧 | 改动最小 | 只是降低左翻概率；窄提示仍不可读；CR 明确不推荐 | 不采用 |
| B | 仅新增 `UICornerstone_RenderTooltips(instance)`，由宿主在子视口之后调用 | 语义明确；宿主可控 | 设计器需改代码；其它宿主也要跟着改；与 `RenderOverlays` 形成两条易漏的通道 | 不单独采用 |
| C | **`RenderOverlays()` 统一补画 Tooltip（owner + 子视口递归）；`Render` 仅对无子视口的独立实例保留兼容绘制** | 设计器零改动；与既有“最终 overlay 通道”一致；单实例兼容；可去重 | 需要拆分 “决策” 与 “绘制”；多视口宿主必须调用 `RenderOverlays`（文档已要求） | **推荐** |
| D | 在 `UICornerstone_Present()` 里补画 Tooltip | 宿主绝对不用改 | 篡改 Present 语义；多实例/多窗口时序不可控；与后端 present 实现耦合 | 不采用 |
| E | Tooltip 单独顶层窗口/离屏层 | 天然最上层 | 跨后端成本高；窗口管理/DPI/输入穿透复杂；超出本 CR | 不采用 |

**决策：C。**

理由：设计器已经按推荐帧序调用 `RenderOverlays`；把 Tooltip 纳入同一最终 overlay 通道，既修复子视口遮挡，又不新增宿主必须记住的第二条 API。对无子视口的独立实例保留 `Render()` 内绘制，避免破坏既有单视口宿主。

## 4. 详细设计

### 4.1 拆分“决策”和“绘制”

当前 `TooltipManager::endFrame()` 同时做三件事：

1. 选候选/判断遮挡/计时；
2. 计算浮层文本、尺寸、位置；
3. 直接 `m_overlay->draw()`。

改为（v2 修订，回应 A1/A2）：

```cpp
class TooltipManager {
public:
    void beginFrame();          // 已有：清候选/遮挡
    void endFrame();            // 只做决策：m_visible、m_decidedFrame、m_overlay rect/caption
    void drawOverlay(bool force = false); // 新增：绘制（本帧决策门控 + 同帧去重）
    bool wasDrawnThisFrame() const;       // A2：兼容路径“本帧已画过”
    ...
private:
    uint64_t m_decidedFrame = 0;  // A1：决策发生的根帧号
    uint64_t m_drawnFrame   = 0;  // 同帧去重：最近绘制帧号
};
```

- **A1 本帧决策门控（v3：根级帧号，`Present` 推进）**：帧号属于根实例（`owner == nullptr`），在 `UICornerstone_Present(root)` 中每帧推进一次并同步整棵实例树。`TooltipManager` 记录 `m_decidedFrame = rootFrame`；`drawOverlay()`：
  ```cpp
  if (!m_visible || !m_overlay) return;
  if (m_decidedFrame != m_ctx->rootFrame) return;        // 本帧未决策 → 不画陈旧浮层
  if (m_drawnFrame == m_decidedFrame && !force) return;  // 同帧去重
  m_drawingOverlay = true; m_overlay->draw(); m_drawingOverlay = false;
  m_drawnFrame = m_decidedFrame;
  ```
  根帧号提供“当前宿主帧”的外部参照：①某子视口本帧未渲染 → 其 `decidedFrame` 停在上一帧，而根帧号已推进 → 跳过（T13 ✓）；②实例隐藏 → `Bench::draw` 早退 `hideOverlay()`，且帧号不等 → 不画；③只调 `RenderOverlays` 不调 `Render` 且宿主每帧 `Present` → 所有 manager 仍停上一帧 → 跳过（宁可不画也不错画）；④预览/自测为独立根，各自推进，多窗口/交错泵送安全。
- `UICornerstone_Present`（仅根实例）：
  ```cpp
  if (instance && !instance->owner) {
      const uint64_t f = ++instance->rootFrame;
      syncRootFrame(instance, f);   // 递归同步 root + children
  }
  ```
  `syncRootFrame` 递归同步时跳过 `destroying` 实例（防御性）。
  **契约**：仅根实例推进帧号；宿主每帧 `Present`（`RenderOverlays` 在其之前）。**废弃** v2 的 `Bench::draw` 自增 `drawTick`（自参照门控，未渲染时两侧一起停留、比较恒等）。
- `Bench::draw()` 的 `!m_visible` 早退仍 `beginFrame(); hideOverlay(); return;`。
- `wasDrawnThisFrame()` = `m_drawnFrame == m_ctx->rootFrame`（A2 判定用）。
- `force` 只由 `RenderOverlays` 在“本帧已画过 Tooltip、且随后又重绘了与其相交的 Popup/Menu/Dialog”时使用；**`force` 只跳过同帧去重，不跳过本帧决策门控**。

### 4.2 `Bench::draw` 与 `UICornerstone_Render`

```cpp
// src/Bench.cpp
void Bench::draw() {
    TooltipManager* tip = m_context ? m_context->tooltip.get() : nullptr;
    if (tip) tip->beginFrame();     // A1：早退之前重置
    if (!m_visible) { if (tip) tip->hideOverlay(); return; }
    Panel::draw();
    if (tip) tip->endFrame();       // 只决策（记录 rootFrame），不绘制
}

// src/UICornerstoneAPI.cpp
void UICornerstone_Render(UIInstance instance) {
    ... pushClip / viewport bg ...
    instance->bench->draw();
    // 兼容：仅“无 owner 且无子视口”的独立实例在 Render 内画 Tooltip。
    // 有子视口时，子视口会在本帧后绘制并覆盖，必须留到 overlay 阶段。
    if (instance->tooltip && instance->owner == nullptr && instance->children.empty())
        instance->tooltip->drawOverlay();
    ... popClip ...
}
```

说明：

- `instance->owner == nullptr && instance->children.empty()` 是“单视口独立实例”的判定；这类宿主通常只调用 `Render()`，保持既有行为。
- owner 一旦创建了子视口，Tooltip 不再在 `Render()` 内绘制；由 `RenderOverlays()` 负责。多视口宿主本来就应调用 `RenderOverlays`（`include/UICornerstoneAPI.h:349-357` 已有帧序约定）。
- 子视口实例（`owner != nullptr`）不在自己的 `Render()` 内绘制 Tooltip，避免被 owner 后续 overlay/子视口再次覆盖，也避免同帧二次绘制。

### 4.3 `RenderOverlays` 统一补画（含子视口递归）

```cpp
static bool rectsIntersect(const SRect& a, const SRect& b) {
    return a.left < b.right() && b.left < a.right() &&
           a.top < b.bottom() && b.top < a.bottom();
}

static SRect overlaySubtreeRect(Control* c);   // 评审建议：子树并集（递归 union getDrawRect）

static void renderTooltipsRecursive(UIInstance inst) {
    if (!inst || inst->destroying || !inst->renderDevice) return;
    if (inst->tooltip && inst->bench && inst->bench->getVisible()) {
        inst->renderDevice->pushClipRect(inst->viewport);
        inst->tooltip->drawOverlay();          // A1：未决策本帧则内部跳过
        inst->renderDevice->popClipRect();
    }
    for (UIContext* child : inst->children) renderTooltipsRecursive(child);
}

void UICornerstone_RenderOverlays(UIInstance instance) {
    DragRenderOverlay(instance);
    if (!instance || !instance->initialized || instance->destroying) return;
    if (!instance->renderDevice || !instance->bench) return;

    const bool tipVisible = instance->tooltip && instance->tooltip->isVisible();
    const bool tipDrawnInRender = instance->tooltip && instance->tooltip->wasDrawnThisFrame(); // A2
    const SRect tipRect = tipVisible ? instance->tooltip->getOverlayRect() : SRect{0, 0, 0, 0};
    bool ownerTooltipForce = false;

    instance->renderDevice->pushClipRect(instance->viewport);
    for (auto& child : instance->bench->getChildren()) {
        if (!isOverlayControl(child.get())) continue;
        const SRect overlayRect = overlaySubtreeRect(child.get());
        child->draw();
        // A2：仅兼容路径（本帧 Render 内已画过）且子树与 Tooltip 相交才强制重画
        if (tipVisible && tipDrawnInRender && rectsIntersect(overlayRect, tipRect)) ownerTooltipForce = true;
    }
    instance->renderDevice->popClipRect();

    // CR20261129001：最终浮层——普通控件/Popup/Menu/子视口之上
    if (instance->tooltip) instance->tooltip->drawOverlay(ownerTooltipForce);
    for (UIContext* child : instance->children) renderTooltipsRecursive(child);
}
```

v3 说明（回应 v2 复核）：①`overlaySubtreeRect` 取控件子树 `getDrawRect()` 并集，**跳过不可见子控件**，避免隐藏子树撑大 rect 触发无意义 force；②`force` 仅当 `tipDrawnInRender` 为真；③单视口 + Popup 相交时允许一次 `force` 重画（极端半透明浮层可能轻微加深，像素最终正确，测试注明）；④门控改用根级帧号（`Present` 推进），未渲染子视口/仅 overlay 调用均跳过。

顺序与裁剪：

1. 先按既有逻辑重绘 owner 顶层 Popup/Menu/Dialog；
2. 再画 owner Tooltip（owner viewport 裁剪）；
3. 最后递归画各子视口 Tooltip（各自 viewport 裁剪）。

这样：

- 属性面板 Tooltip 左翻进入 Canvas 区域时，在 Canvas 渲染之后绘制，不再被盖；
- 子视口自己的 Tooltip 也在 owner overlay 阶段补画，位于 Canvas 内容之上；
- 子视口 Tooltip 仍裁剪到子视口，不会画到 Canvas 外；
- 若 Popup 打开，下层候选已被 occluder 压制，不会出现 Tooltip 盖 Popup 的错误；Popup 自身的 Tooltip 在 Popup 重绘之后画，仍在最上；
- 单视口兼容路径下，如果 Popup 与 Tooltip 不相交，`drawOverlay()` 的去重会跳过，避免无意义重绘；相交时 `force=true` 保证 Popup 自身的 Tooltip 不被盖住。

### 4.4 子视口归属/激活

保持 `endFrame()` 现有门控不变：

```cpp
if (m_ctx && m_ctx->owner && m_ctx->owner->activeViewport &&
    m_ctx->owner->activeViewport != m_ctx) {
    hideOverlay();     // 非活动子视口不显示
    return;
}
```

- owner 层：`activeViewport == nullptr` 或焦点在 owner 树时显示；
- 活动子视口：只有该子视口的 Manager 可见；
- `renderTooltipsRecursive` 只调用 `drawOverlay()`，不可见的 Manager 是 no-op；
- 不改变 `activeViewport` 的切换/路由逻辑。

### 4.5 兼容矩阵

| 宿主形态 | `Render` 内是否画 | `RenderOverlays` 是否画 | 结果 |
|---|---|---|---|
| 单实例、无子视口、只调 `Render` | 是 | 未调用 | 与现状一致 |
| 单实例、无子视口、调 `Render` + `RenderOverlays` | 是（首次） | 去重后跳过；若浮层与 Tooltip 相交则 force 重画 | 不双绘；Popup 自身 Tooltip 不被盖 |
| owner + 子视口、按推荐帧序 | 否 | 是（owner + 子视口） | 修复遮挡 |
| owner + 子视口、只调 `Render` | 否 | 未调用 | Tooltip 不显示；文档明确多视口必须走 overlay 通道（Popup 同约束） |
| owner + 子视口、只调 `RenderOverlays`（每帧 `Present`） | 否 | 调用但跳过（manager 停留上一根帧号） | 不画陈旧浮层；补 `Render` 后才显示 |
| 子视口实例单独 `Render` | 否 | 由 owner 递归 | Tooltip 由 owner 阶段补画 |
| Binding `Run()`（无子视口） | 是 | `Run` 不调用 | 与现状一致 |

- `include/UICornerstoneAPI.h` 的 `RenderOverlays` 注释更新：说明它同时补画 Tooltip，并重申多视口帧序。
- 不新增 `RenderTooltips` API；若后续有宿主只需要 Tooltip 通道，可再加一个薄封装调用 `renderTooltipsRecursive`，避免现在增加两条路径。

### 4.6 尺寸/位置/缩放/DPI

- `endFrame()` 仍按当前鼠标窗口坐标计算右键/下缘翻转与 viewport clamp；
- 绘制延后不改变 rect 计算，缩放/DPI 结果一致；
- overlay 仍 `setParent(bench)` 继承缩放，`refreshScaleWith` 逻辑不变；
- 子视口 Tooltip 的 rect 是窗口坐标，裁剪用子视口 `viewport`，坐标基准不变。

### 4.7 不拦截输入

- TooltipOverlay 仍不加入控件树，`handleEvent` 返回 false、`isContainsPoint` 返回 false；
- `RenderOverlays` 只增加绘制调用，不改变事件分发/鼠标目标解析/焦点；
- 点击穿透测试保持通过。

### 4.8 主题与内容

- `showOverlay` 仍在 `endFrame` 内执行主题 apply、字体测量、换行、`setCaption/setRect`；
- 绘制阶段只做 `draw()`，不再重新 apply/测量，避免 overlay 阶段主题状态变化导致二次布局；
- CR20261129002 的 padding/尺寸修复在同一 `showOverlay` 内完成，两者可同批实施，互不阻塞。

## 5. 风险与处理

| 风险 | 说明 | 处理 |
|---|---|---|
| 多视口宿主漏调 `RenderOverlays` | Tooltip 不再随 `Render` 出现 | 文档/头文件注释明确；设计器已调用；测试覆盖推荐帧序 |
| 同帧重复绘制 | 半透明背景叠加变深 | `m_drawnThisFrame` 去重；T9 像素对比 |
| 子视口 Tooltip 被重复画 | owner 递归 + 子视口自身 `Render` 都画 | 子视口 `Render` 明确不画；只有 owner overlay 画 |
| 子视口未渲染但 Tooltip 可见 | 宿主跳过某子视口 Render，旧 overlay 仍可见 | 与子视口内容同帧陈旧；文档约定每帧渲染所有可见视口；测试覆盖常规帧序 |
| Popup 与 Tooltip 顺序 | Tooltip 画在 Popup 重绘之后 | occluder 仍压制下层；Popup 自身 Tooltip 允许在最上；T4 像素验证 |
| 多实例/多 owner | 各 owner 各自 `RenderOverlays`，时序由宿主决定 | 与现有 Popup overlay 约束一致；不在本 CR 扩展 |
| 绘制期状态变化 | overlay 阶段再 apply 主题可能引入重排 | 只在 `endFrame` 决策；`drawOverlay` 纯绘制 |
| Release/DLL 导出 | 未新增 ABI，但需确认 `RenderOverlays` 行为变化 | Release 探针 + 三后端回归 |

## 6. 测试计划

新增/扩展 `test/test_cr_tooltip_viewport.cpp`（三后端），并复用 `test_overlay_viewport_cabi.cpp` 的像素读取 helper。

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 单实例无子视口：`Render` 后 Tooltip 可见 | 与现状像素一致；无回归 |
| T2 | 单实例：`Render` + `RenderOverlays` | Tooltip 像素与 T1 一致（不双绘、不变深） |
| T3 | owner + 子视口，属性面板右缘长提示左翻跨 Canvas | Canvas 区域显示 Tooltip 颜色，不是 Canvas 内容；修复前为 Canvas 颜色 |
| T4 | Popup/Menu 打开时悬停下层 | 下层不弹；Popup/Menu 自身长项提示在浮层之上 |
| T5 | 活动/非活动子视口切换 | 只有活动视口 Tooltip 显示；owner 不自绘；切换后无残留 |
| T6 | 多层嵌套子视口 | 每个 Tooltip 裁剪到自己的 viewport；最上层可见 |
| T7 | Tooltip 超出实例视口 | 被 viewport 裁剪；右/下翻转仍正确 |
| T8 | 缩放/DPI/窗口 resize | 位置/尺寸/翻转正确；无累积偏移 |
| T9 | 连续调用 `RenderOverlays` 两次（无浮层） | 像素一致（去重生效） |
| T9b | 单视口 + Popup 打开且与 Tooltip 相交 | Popup 重绘后 Tooltip 仍在其上；不相交时不重绘 |
| T10 | 点击浮层覆盖区域 | 事件落到下层控件；无焦点变化 |
| T11 | `DismissTooltip`/滚轮/失焦 | 立即隐藏；重新悬停按 delay 再显示 |
| T12 | 三后端 + 全量回归 | SDL3/SFML/raylib 通过；`run_regression.sh` 无 FAILED |
| T13 | 某子视口本帧未渲染（暂停/只渲染活动视口） | 跳过渲染一帧后其 Tooltip 像素不在画面；恢复渲染后下一帧正常显示 |
| T14 | 子视口隐藏 | 不显示；恢复可见后正常 |
| T15 | `RenderOverlays` 单帧连续调用两次 | 第二次幂等（不叠加/不变深） |
| T16 | 活动/非活动视口来回切换 | 切换后无残留、无错位 |
| T17 | 单视口 + Popup 相交 force 重画 | Popup 之上可见；允许一次轻微叠加；不相交不重画 |

- 像素测试使用内存 RenderTarget/回调后端，读取 Tooltip 区域中心与 Canvas 区域的 RGBA；
- Debug 下用 `UICornerstone_Debug_SetMousePosition` 注入鼠标；Release 至少验证 API 不崩溃和单视口可见性；
- 既有 `test_cr_tooltip`、`test_overlay_viewport_cabi`、`test_multiviewport` 必须全过。

## 7. 文档、手册与交付计划

1. `include/UICornerstoneAPI.h`：更新 `UICornerstone_RenderOverlays` 注释（Popup/Menu/Dialog + Tooltip；多视口帧序；未调用时单视口行为）。
2. `docs/appendix/capi.html`：Tooltip 小节补充“最终 overlay 阶段绘制；多视口必须 `RenderOverlays`”。
3. `docs/controls/treeview.html` 等 Tooltip 说明页：补充子视口/Canvas 场景。
4. 用户手册截图：`docs/assets/controls/tooltip-subviewport.png`（属性面板提示跨 Canvas，实际引擎渲染；布局/主题存入 `testing_scripts/shot_layouts/`，可复现）。
5. **示例可运行性**：截图布局 + 对应主题 JSON 放入 `testing_scripts/shot_layouts/cr29001_*`；`test/test_cr_tooltip_viewport.cpp` 同时作为可执行示例；手册中的 C ABI 帧序代码片段按 `Clear → Render → 子视口 Render → RenderOverlays → Present` 可直接编译运行。
6. `README.md`：Tooltip 能力/测试清单补充“子视口最终浮层”。
7. `design/API_Mapping_Table.md`：`RenderOverlays` 行补充 Tooltip 合成语义（无新增 ABI）。
8. 交付：三后端 Debug/Release、全量回归、Release DLL SHA256、`release/` → `subModules/UICornerstone`；`check_release_headers.py --submodule-root` 通过。

## 8. 评审关注点

1. **是否接受“多视口宿主必须调用 `RenderOverlays`”**：设计器已调用；这是修复零改动的代价。若要求“只调 Render 也必须在最上”，需改 `Present` 或增加自动尾帧，成本/语义风险更高。
2. **是否保留单视口 `Render` 兼容绘制**：本设计保留；若希望所有宿主统一走 overlay，可去掉兼容分支，但会改变单视口宿主行为。
3. **子视口 Tooltip 由 owner 递归绘制**：是否接受 owner 阶段统一补画，而不是子视口自己在 `Render` 末尾画？后者会被 owner 后续 overlay 覆盖。
4. **是否新增 `UICornerstone_RenderTooltips`**：本设计暂不新增，避免第二条通道；如设计器希望显式 API，可加薄封装。
5. **同帧去重语义**：`Render` 与 `RenderOverlays` 都调用时默认只画一次；但若随后重绘了与 Tooltip 相交的 Popup/Menu，会 `force` 重画以避免被盖。是否接受这一例外（像素上最终正确，极端半透明 Popup 下可能有一次叠加）？
6. **Popup 自身 Tooltip**：允许显示在 Popup 之上；下层仍被 occluder 压制。是否与设计器预期一致？
7. **截图与手册范围**：需要一张跨 Canvas 的对比图；是否还要 Popup 覆盖/活动视口切换两张？

## 9. 评审意见处理（v3）

> 依据：`Temp/CR20261129001-003_设计评审意见_2026-11-29.md`（v1 评审）+ `Temp/CR20261129001-003_设计复核意见_v2_2026-11-29.md`（v2 复核）。结论：v1 有条件通过（A1/A2）；v2 复核 A2 通过、A1 需改根级帧号。

### 9.0 v2 复核结论（A1 未达成）

- v2 的 `drawTick` 在各实例 `Bench::draw` 自增，与 `m_decidedTick` 在“未渲染”时一起停留，比较恒等 → T13 会失败；根因是缺少“当前宿主帧”的外部参照。
- 修正（R1，已采纳）：根级帧号 + `UICornerstone_Present(root)` 推进并同步实例树；详见 §4.1。

### 9.1 A1 根级帧号（v3 修正）

- `UIContext::rootFrame` 由根实例 `Present` 每帧推进一次；`syncRootFrame` 递归同步 root + children。
- `endFrame()` 记录 `m_decidedFrame = rootFrame`；`drawOverlay()` 要求相等；未渲染子视口/仅 overlay 调用均停在上一帧 → 跳过。
- `Bench::draw()` 的 `!m_visible` 早退仍 `beginFrame(); hideOverlay(); return;`。
- 契约补充：`UICornerstone_RenderOverlays` 注释写明“同时补画 Tooltip；子视口未渲染时其 Tooltip 不补画”。

### 9.2 A2 force 语义收敛（已采纳）

- `force` 仅当兼容路径本帧已画过（`wasDrawnThisFrame()`）且重绘浮层子树与 Tooltip 相交时置真；
- `force` 只跳过同帧去重，不跳过本帧决策门控；
- 文档与测试注明：极端半透明浮层可能轻微加深一次，像素最终正确。

### 9.3 建议项

1. 交集判定改为**子树并集**（`overlaySubtreeRect` 递归 union `getDrawRect()`）；
2. 递归防御保留 `destroying/renderDevice` 判断，深度沿用现有控件树深度；
3. 新增测试 T13~T17（见 §6）。

### 9.4 待复核确认（单点 A1）

- 根级帧号（`Present` 推进 + 同现实例树）方案是否接受；v2 复核要求仅此单点复核（A2 已通过）。
- 单视口 + Popup 相交允许一次叠加的像素断言口径（沿用 v2 答复）。

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-29 | 初版：确认根因是 `Bench::draw` 末尾绘制早于子视口；方案 C（`RenderOverlays` 统一补画 + 单视口兼容）；拆分 `endFrame/drawOverlay`；递归子视口；同帧去重 + 相交浮层 `force` 重画；测试 T1~T12；待评审 |
| v2 | 2026-11-29 | 回应评审 A1/A2：`drawTick` 帧号决策门控 + 隐藏早退处理（A1）；`force` 收敛为仅兼容路径且子树相交（A2）；补 T13~T17；待复核 |
| v3 | 2026-11-29 | 回应 v2 复核：A1 改根级帧号（`UICornerstone_Present` 推进并同步实例树），废弃 `Bench::draw` 自增 `drawTick`；`overlaySubtreeRect` 跳过不可见子树；T13 增加像素断言；§4.5 增“只调 RenderOverlays”行；待单点复核 |
| v4 | 2026-11-29 | 单点复核通过并实施：`UIContext::rootFrame` + `Present` 推进/同步；`TooltipManager::drawOverlay/wasDrawnThisFrame`；`Bench` 隐藏早退；`RenderOverlays` 子树并集 force + 子视口递归；测试 `test_cr_tooltip_cr2900x` R1~R6 通过；`run_regression.sh` 82 OK |
