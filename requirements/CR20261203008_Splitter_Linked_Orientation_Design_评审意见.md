# CR20261203008 Splitter linked orientation/live rect 设计评审（v1）

> 评审方：CornerstoneDesigner
> 日期：2026-12-04
> 对象（引擎仓库，只读）：`D:/GitSpace/UIControls/design/CR20261203008_Splitter_Linked_Orientation_Design.md`（v1）
> CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261203008
> 结论：**通过（语义确认），无需重新设计。**

## 1. 根因核对

设计与源码一致：

- `Splitter` 运行时只有 `horizontal` bool，没有 `orientation` enum；
- `applySplitRatio` 只维护分割轴（竖条只改 left、横条只改 top），不统一 first/second 的跨轴 top/height 或 left/width；
- `setRect` 的 `m_lastRect` 早退与 `applySplitRatio` 清空缓存交错，导致 live rect 设置可能被旧布局覆盖；
- 设计器设置 `orientation:"vertical"` 时运行时没有对应枚举，旧映射方向也不一致。

## 2. 语义确认（重要）

本设计采用的语义正确，以 parser/现有设计文档为准：

- `m_orientation = true` = 竖条 = 左右分栏 = JSON `orientation:"vertical"`；
- `m_orientation = false` = 横条 = 上下分行 = JSON `orientation:"horizontal"`；
- `horizontal` bool 名字表示“水平分割线（竖条）”，不是“上下分栏”。

CR20261203008 原验收文字“`vertical` 与 `SetBool("horizontal",0)` 等价”写反了；应修正为 **`vertical` ≡ `SetBool("horizontal",1)`**。设计器此前正是按反方向映射，导致 live Splitter 仍按 horizontal 排；本评审已同步修正设计器映射（orientation 属性行、创建路径、applyModel、跨轴 helper）。

## 3. 方案评价

方案 A 正确：

- 新增 `orientation` enum，保留 `horizontal` bool 兼容；
- linked 模式以 Splitter 当前跨轴 rect 为基准统一 first/second；
- `setRect` 在 linked 模式即使缓存相同也重新应用，并在 apply 后同步 `m_lastRect`；
- `setOrientation` 变更触发 linked 重排；
- 无 linked/flow 容器保持原有行为。

## 4. 实施确认

- `setEnumProperty` 的 `vertical`/`horizontal` 必须与 parser 一致，`horizontal` bool 保留；
- `setRect` linked 模式每次应用需确保 `m_applyingRatio` 防重入，避免 first/second 设置触发递归；
- `applySplitRatio` 的跨轴基准是 Splitter 自身 rect；设计器在设置 live linked 指针前先对齐，再在 SetPtr 后钉一次 second，已验证该顺序；
- T2/T3 建议断言 `GetRect`、first/second 的 top/height 或 left/width 均立即一致；
- T7/T8 覆盖 JSON `orientation:"vertical"` 与运行期 enum 同语义、保存重开；
- 建议额外用设计器 `Splitter testing.csd` 做一次打开/保存/点击面板回归，确认 live Splitter 不再回到旧 y。

## 5. 追加评审：非零 first 偏移时的可用跨度（2026-12-04）

设计当前 `applySplitRatio` 的 `total = parent.width - thickness`（vertical）或 `parent.height - thickness`（horizontal），忽略了 `first.left/top`。因此当 first 面板不在父容器原点时：

```text
first.left = 80, parent.width = 1280, thickness = 6
second 右边界 = first.left + parent.width = 80 + 1280 = 1360 > 1280
```

表现为 `second-linked` 后 second 宽度/右边界异常增大到父容器右侧之外。

需要补充契约：

- vertical：可用跨度 = `parent.right - first.left - thickness`；
- horizontal：可用跨度 = `parent.bottom - first.top - thickness`；
- `applySplitRatio`、`setSplitRatio`、拖拽/键盘路径统一使用该跨度；
- 或者明确要求 first/second 必须从父容器原点开始，并由设计器在链接前归一化；不建议只靠文档约束。

建议新增测试 T9：first 有非零 x 偏移时，second 右边界不超过 parent right；T10：horizontal 非零 y 偏移同理。

## 6. 结论

设计通过（语义确认），但 CR3008 实施前需补“非零 first 偏移的可用跨度”并增加 T9/T10；设计器侧已修正 `vertical=horizontal:true` 映射，待引擎交付后联调 CR3007/3008。

## 7. 实现复验（2026-12-04）

引擎交付 DLL SHA256 `f5870c8847d7a155d3336a4fc8bc8bd786f17349acd4ce17564d2811ac1af9ec`；`test_cr_splitter_clear_links` 10/10、`test_cr_splitter_linked_orientation` 17/17、`test_cr_splitter_handle_drag` 12/12。

但非零 first 偏移问题仍存在：实测 `p1.x=80, parent.width=1280, thickness=6` 的 linked vertical 布局，`p2.right=1362 > 1280`。源码 `applySplitRatio` 仍使用 `total = pr.width - thickPx`，未减 `fr.left/top`；因此 T9/T10 尚未覆盖，设计器会看到 second 面板宽度/右边界异常。

结论：CR3008 实现未完全满足评审追加项，需引擎补可用跨度计算后再联调关闭。

## 8. v3 复核（2026-12-05）：未通过，需修订坐标域与拖拽跨度

v3 的可用跨度方向正确，但公式混用了坐标系：

```cpp
P = parent->getDrawRect();   // 全局/屏幕域
FR = m_first->getRect();     // 父局部域
availW = P.right() - FR.left - thickPx;
```

`parent->getDrawRect().right()` 是全局屏幕坐标，`FR.left` 是父容器局部坐标；在：

- 父容器 `left != 0`；
- 画布/视口 `scale != 1`；
- 嵌套容器有父偏移；

时仍会算错。T9/T10 当前只覆盖 parent.left=0、scale=1，不能发现该问题。

建议统一到父局部逻辑坐标（`p->getRect().width/height` 与 `first/second` 的 `m_rect` 同域，数值上等于 `drawRect / parentScale`）：

```cpp
const float parentW = p->getRect().width;
const float parentH = p->getRect().height;
const float availW = std::max(0.0f, parentW - fr.left - m_thickness);
const float availH = std::max(0.0f, parentH - fr.top  - m_thickness);
```

`m_minFirst/m_minSecond` 也按局部逻辑单位参与 clamp，不要再乘 scale。

并同步所有路径：

- `applySplitRatio`；
- `setSplitRatio` 的 ratio 反算；
- 拖拽 `updateDrag` / `endDrag` / 键盘；
- `setRect` linked 分支。

### 8.1 更关键：v3 的“拖拽继续复用 applySplitRatio”前提不成立

`Splitter::updateDrag` 的 linked 分支没有调用 `applySplitRatio`，而是自己算跨度：

```cpp
float firstLeft = m_first->getRect().left;
...
m_second->setRect({m_rect.left + m_thickness, ...,
    parentW - m_thickness - (m_rect.left - firstLeft), ...});
```

代入 `m_rect.left = firstLeft + firstW` 得 `second.right = parentW + firstLeft`，仍越界 `firstLeft`。`endDrag` 同样用 `parentTotal = parentW - m_thickness`、`secondSize = parentTotal - firstSize`；`handleKeyEvent`/`setSplitRatio` 反算也继续用旧跨度。若 v3 只改 `applySplitRatio`，T9 的 `SetFloat(ratio)` 路径会通过，但真实鼠标拖拽/键盘仍越界，设计器 `syncModelsFromEngine` 还会把超宽写回模型。

建议抽一个 `computeAvailableSpan()`（局部逻辑坐标，含 first.left/top 与 thickness），apply/ratio 反算/updateDrag/endDrag/键盘统一调用；T9/T10 至少补一条“真实拖拽”断言，而不只是设置 ratio。

另外补充边界：`avail < minFirst + minSecond` 时 `std::clamp(lo, hi)` 的 `lo > hi` 是未定义行为，需要明确降级策略（例如先压缩 min 或直接返回当前布局）。

建议补 T11~T13：
- T11：父容器有非零 `left/top`；
- T12：scale=2（或 0.5）时 first.x/y 偏移 + 拖拽；
- T13：min 总和大于可用跨度时不崩溃、不越界。

结论：v3 **未通过复核**，修正坐标域、拖拽/键盘跨度与 min 边界后再复核；当前不进入实现。

## 9. v4 复核（2026-12-05）：核心通过，附实施前测试/契约修正

复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v4。

### 9.1 v3 阻断项逐条核对

- **坐标域**：`computeAvailableSpan` 用 `p->getRect().width/height` + `first->getRect().left/top` + `m_thickness`，均为父局部逻辑单位。已核实 `p->getRect().width` 与 `p->getDrawRect().width / p->getScaleXX()` 数值相同（父 m_rect 原值），不再混用全局域；min/thickness 不再乘 scale。
- **跨度公式**：`span = max(0, parentSize - origin - thickness)`；T9（1280-80-6=1194，first/second=597）与 T10（800-60-6=734，first/second=367）算术正确；second 右/下边界分别等于 parent。
- **min 降级**：`minFirst=clamp(...,0,span)`、`minSecond=clamp(...,0,span-minFirst)`，保证 `minFirst+minSecond<=span`；`hi=max(minF,span-minS)` 防御浮点舍入；T13 span=194→120/74、span=44→44/0 正确。
- **路径统一**：apply、setSplitRatio 反算、updateDrag、endDrag、handleKeyEvent 均调用 helper；endDrag 委托 setSplitRatio，不再自算 secondSize；updateDrag 的 `second.right=parentW+firstLeft` 已消除。
- 结论：v3 的坐标域/拖拽路径/min 边界三项阻断均已解决，核心方案通过。

### 9.2 实施前必须修正：T14 的 ratio 断言时序

v4 的 `updateDrag` 只更新 `m_rect/first/second`，没有同步 `m_splitRatio`；`getFloatProperty("ratio")` 在 MouseMove 期间仍返回拖拽起点的旧值，直到 `endDrag → setSplitRatio` 才刷新。T14 若在每次 MouseMove 后断言“ratio 与实际 first.width/span 一致”会失败。

建议二选一并在设计中写明：

- **推荐**：T14 改为“MouseUp 后 / 每次键盘事件后 ratio 与实际一致；MouseMove 过程中 ratio 保持起点值（moved 只在释放时触发）”，保持现有事件语义；
- 或：`updateDrag` 内同步 `m_splitRatio = firstSize/span` 但不发 moved，`endDrag` 用 `m_dragStartRatio` 判断并手动补发一次 moved；复杂度更高，不推荐。

### 9.3 实施前需明确：T4 的 orientation 跨轴契约

v4 §4.10 保持 v2 的“setOrientation 重排”，但 `applySplitRatio` 的跨轴仍取 `m_rect.top/height`（竖）或 `m_rect.left/width`（横）。仅调用 `SetEnum("orientation",...)` 时，m_rect 仍是旧方向的 rect（例如竖条 6×397 切横条后，横条仍按 6 宽重排），first/second 跨轴尺寸和命中厚度都会错误；现有 T4 只断言 `p2.left > p1.left`，无法发现。

要求二选一：

- 引擎在 `setOrientation` 的 linked 分支先归一 splitter rect（新方向 axis 厚度=m_thickness，cross-axis 取 first 的 cross 尺寸，或明确取 parent/union 策略），再 apply；并强化 T4 断言 first/second 跨轴尺寸、splitter 宽/高==thickness、命中区域；
- 或明确契约“SetEnum 只改方向，宿主必须随后 SetRect 提供新 cross-axis rect”，T4 按该契约先 SetRect 再断言，并保留设计器 `alignSplitterLinkedLayout` 的调用顺序说明。

当前设计器在方向行里 SetBool 后调用 `alignSplitterLinkedLayout`，属于第二种；但 T4 没有体现，建议补上，避免引擎实现与测试各按一套契约。

### 9.4 非阻塞实施注意

- `updateDrag` 的 `delta` 来自 `mapViewportToCanvas`，除的是 Splitter 复合 scale（父 scale × Splitter 自身 scale）；只有 Splitter 自身 scale=1 时才等于父局部位移。T12 覆盖父 scale=2，未覆盖 Splitter 自身 scale≠1。建议在设计中注明“Splitter 自身 scale=1”假设，或改用父 scale 换算 delta 并补测试。
- `span=0` 时 `m_splitRatio` 保留请求值（apply 产出 0/0），建议明确 ratio 语义（保持请求值或置 0）。
- `origin > parentSize - thickness` 时 span=0，但 `second.left=origin+thickness` 可能仍超出 parent；如要求“任何输入 second 都不越界”，需 clamp origin 或定义该无效布局。建议 T13 补一条 origin 越界用例。

### 9.5 结论

v4 **核心设计通过**：v3 的坐标域、拖拽/键盘路径、min 边界均已修正，公式与测试算术正确。实施前请落实 9.2 的 T14 时序修正，并在 9.3 中明确 orientation 跨轴契约（推荐引擎归一，或 T4 补 SetRect + 厚度/命中断言）；9.4 为非阻塞注意项。完成上述测试/契约修正后可进入实现。

## 10. v5 复核（2026-12-05）：未通过（orientation 跨轴取 first 份额；T12b 期望错误）

复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v5。

### 10.1 已解决项

- **T14 时序**：v5 明确 `updateDrag` 不同步 `m_splitRatio`，MouseMove 只断言 geometry/second.right/ratio 起点/moved=0，MouseUp 后用 setSplitRatio 更新 ratio 并触发一次 moved；T14a/T14b 与实现一致。
- **拖拽 delta**：改为屏幕位移 ÷ 父复合 scale，Splitter 自身 scale 只影响绘制；方向正确，T12b 的思路正确。
- **origin 夹取**：`clamp(first.left/top, 0, max(0,parentSize-thickness))`，T13c（first.x=250/parent=200 → origin=194、span=0、second.right=200）正确。
- **span=0**：ratio 保持请求值、尺寸 0、不除零，T13b 与实现一致。
- **核心 helper/apply/min/drag/keyboard**：v4 已通过，v5 保持不变。

### 10.2 阻断：setOrientation 的 cross-axis 取 first 会缩小组

`cross-axis 取 first` 取到的是 first 在**旧方向上的分割份额**，不是整组在**新方向上的跨轴尺寸**：

- 竖条（左右分栏）时，first.width 只是左栏宽度；切横条后，新跨轴是 X，整组宽度应为 `max(first.right, second.right) - min(first.left, second.left)`（≈ first.width + thickness + second.width），不是 first.width。
- 横条（上下分行）时，first.height 只是上栏高度；切竖条后，新跨轴是 Y，整组高度应为 `max(first.bottom, second.bottom) - min(first.top, second.top)`，不是 first.height。

以 `Splitter testing.csd` 为例：竖条 first 80..718、second 724..1280、splitter 718..724、parent 1280；v5 归一为 `left=80,width=638` 后，横条组只占 80..718，右侧 562px 空出；应占 80..1280（宽 1200）。反向切回时再用 first.height（仅上栏份额）会把高度也缩掉。如果产品明确接受“切方向后组缩到 first 份额”，需在 T4/验收中写明；否则按“切换后组尺寸保持”要求视为阻断。

要求改为 union（或明确 parent 契约）：

```cpp
if (m_orientation) { // new vertical, cross Y
    float top = std::min(first.top, second.top);
    float bottom = std::max(first.bottom, second.bottom);
    m_rect.top = top; m_rect.height = bottom - top;
    m_rect.width = m_thickness;
} else {             // new horizontal, cross X
    float left = std::min(first.left, second.left);
    float right = std::max(first.right, second.right);
    m_rect.left = left; m_rect.width = right - left;
    m_rect.height = m_thickness;
}
```

T4 的期望值也要同步：竖→横后 `splitter.width == 组宽`（不是 first.width），横→竖后 `splitter.height == 组高`；first/second 跨轴等于组尺寸；并加一条“切换前后组宽/组高保持”的断言。

### 10.3 阻断：设计器 align 与引擎归一会互相覆盖

`alignSplitterLinkedLayout` 目前同样是 first-based：vertical 用 `first.height`、horizontal 用 `first.width`，且只更新 splitter/second，不更新 first。设计器方向行在 `SetBool` 后调用它，会用 first 的份额 `SetRect` 覆盖引擎的 union 归一，重新缩小组；因此“`alignSplitterLinkedLayout` 与引擎归一两种契约不冲突”不成立。

要求二选一：

- 设计器 align 改为 union，并同步 first/second/splitter 的 cross-axis（模型 + live）；或
- 方向切换后不调用 align，由引擎归一后从 live 回写模型（`syncModelsFromEngine`），只在加载/链接行时保留 align。

无论哪种，补一条设计器集成用例：`Splitter testing.csd` 竖→横→竖后，面板组宽/高不缩水，second.right/bottom 仍在 parent 内。

### 10.4 T12b 的“绘制 +200”期望错误

`getDrawRect()` 的位置换算是 `m_rect.left * parentScale + parentDraw.left`，Splitter 自身 scale 只进入 `drawRect.width/height`。因此 parent scale=1、Splitter 自身 scale=2、屏幕/父局部 +100 时：

- `getDrawRect().left` 位移 = +100（不是 +200）；
- `getDrawRect().width` = 2 × thickness（宽度才是 2 倍）。

T12b 应改为“局部/绘制位置 +100、绘制宽度 2×thickness”；否则测试会误判正确实现。

### 10.5 非阻塞注意

- `setOrientation` 在 `changed == false` 时仍会把 `m_thickness` 重置为默认 H/V；若用户自定义过 thickness，重复 SetEnum 同方向会丢值。建议只在 `changed` 时改 thickness/归一，或确认这是预期。
- `parentSize < thickness` 已声明为无效退化布局（span=0、不承诺边界），T13b 只覆盖 `parentSize == thickness`；如需承诺“任何输入 second 不越界”，需再明确 parentSize < thickness 的行为。
- v5 的 T4 命中测试用 `isContainsPoint` 中心/外侧，建议同时断言 axis 厚度等于 `getThickness()` 且 cross-axis 长度等于 union。

### 10.6 结论

v5 已解决 T14、delta、origin、span=0 等 v4 修正项，但 **orientation 归一的 cross-axis 取 first 会缩小组**，T4 会固化该错误；设计器 `alignSplitterLinkedLayout` 也会覆盖引擎归一。另 T12b 的绘制位移期望需修正。结论：**v5 未通过复核**，修正 10.2/10.3/10.4 后再复核；当前不进入实现。

## 11. v6 复核（2026-12-05）：未通过（changed=true 重置显式 thickness；§4.11 链接顺序）

复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v6。

### 11.1 已解决项

- **orientation union**：`setOrientation` 改为 first/second union，竖→横新组宽 `max(right)-min(left)`，横→竖新组高 `max(bottom)-min(top)`；例 80..718 + 724..1280 → 80..1280/1200，不再是 638。T4 详细断言方向正确。
- **设计器方向路径**：§4.11 方向行不再调用 first-based align，改为引擎 union 后 `syncModelsFromEngine()`；`applyModelToEngine` 方向变化时也跳过 align。方向正确。
- **T12b**：绘制位置 +100、宽度 2×，与 `getDrawRect` 换算一致。
- **T4c**：`changed==false` 直接返回、保留自定义 thickness；与 v6 代码片段一致。
- T14/delta/origin/span=0 保持 v5。

### 11.2 阻断：`changed==true` 仍重置显式 thickness，设计器未回放

`setOrientation` 的早退只保护 `changed==false`；实际切换方向时仍执行：

```cpp
m_thickness = horizontal ? SPLITTER_THICKNESS_H : SPLITTER_THICKNESS_V;
```

当前常量：`SPLITTER_THICKNESS_H=4`（`m_orientation=true`，竖条）、`SPLITTER_THICKNESS_V=6`（横条）。`Splitter testing.csd` 显式 `thickness:6`：

- 竖→横：默认 V=6，刚好等于模型 6，看似正常；
- 横→竖：默认 H=4，模型 `extended["thickness"]` 仍是 6，但 `setOrientation` 把 `m_thickness` 改成 4，union 又把 splitter axis 尺寸设为 4；`syncModelsFromEngine` 后 splitter rect 宽=4，模型 thickness 仍 6，编辑器与预览/导出不一致，用户看到分割条从 6 变 4。

T4c 只覆盖 `changed==false`，测不到该路径。要求二选一：

- **引擎保留显式 thickness**：新增 `m_thicknessExplicit`（`setThickness`/`setFloatProperty(kThickness)` 置 true；`setOrientation` 仅在 false 时用 H/V 默认）；补 T4d：`setThickness(9)` → 切换方向（changed=true）→ `getThickness()==9`，且 splitter axis 尺寸=9；
- **设计器方向路径回放模型 thickness**：`SetBool` 后 `SetFloat(kThickness, modelThickness)`，并确保重新 apply/axis rect 更新；同时明确引擎裸调用 `SetEnum` 时 changed=true 使用方向默认厚度。T4d 按该契约补。

推荐引擎 `m_thicknessExplicit`，避免宿主漏回放；它也能让 `Splitter testing.csd` 的 6 在横→竖后保留。

### 11.3 阻断/需修正：§4.11 的 `SetBool → applyLink` 无法保证用新链接做 union

§4.11 第 2 条说 `applyModelToEngine` 方向变化时保持 `SetBool → applyLink` 顺序，并称“同一帧同时改方向与链接时，以 SetBool 后的 union 为跨轴基准”。但 `setOrientation` 的 union 依赖 `m_first/m_second` 已挂上：

- 若方向变化时链接尚未 attach（新建/重建控件、或同一 apply 同时换方向+换链接），`setOrientation` 在 `!m_first || !m_second` 处返回，不做 union；
- 随后 `applyLink` 才挂链接，`setSecondControl` 按旧 `m_rect` apply，末尾 `syncModelsFromEngine` 会把旧跨轴写回模型；
- 创建路径可能因 `createViewportControl` 已按 first 推导 rect 而掩盖部分场景，但“同一帧方向+链接”的声明并不成立。

要求：方向变化且链接也会变化时，**先 attach first/second，再 SetBool**（让 union 看到新面板），或在 `applyLink` 后增加一次显式 union 归一（不能只依赖 `setOrientation` 的 changed 分支）；补一条“链接为空 + 同一 apply 改方向+链接”的测试。

### 11.4 测试措辞

- T4 表的“切换前后组宽/组高保持”应改为“**新跨轴组尺寸保持**”；轴向尺寸会按 parent available span 重算（例如竖条 1200×397 → 横条 1200×556），不应同时断言两个方向都保持。T4 详细条目本身是对的，建议表头同步。
- T4c 之外补 T4d（changed=true + 显式 thickness），否则 11.2 无覆盖。

### 11.5 结论

v6 的 union、T12b、T4c(false) 已修正 v5 阻断，但 `changed==true` 仍会重置显式 thickness（设计器未回放），且 §4.11 的 SetBool→applyLink 顺序不能保证新链接参与 union。结论：**v6 未通过复核**，修正 11.2/11.3 并补 T4d/顺序测试后再复核；当前不进入实现。

## 12. v7 复核（2026-12-05）：通过（附 3 条非阻塞）

复核对象：`design/CR20261203008_Splitter_Linked_Orientation_Design.md` v7。

### 12.1 v6 阻断项核对

- **显式 thickness**：`m_thicknessExplicit` 由 `setThickness`/`SetFloat("thickness")`/Builder 置 true；`setOrientation` 仅在未显式时使用 H/V 默认（true→H=4、false→V=6），changed=true 不再覆盖显式 6/9。T4d 的“9→切换→9、axis=9”成立。
- **pending 链接顺序**：SetEnum 时链接未齐/非兄弟 → `m_orientationPending=true`；`setFirstControl`/`setSecondControl`/`setLinkedControls` 在两侧同父 attach 后 `consumePendingOrientation()` 先 union 再 apply。T4e 的“空链接→SetEnum→SetPtr”顺序成立；单侧 attach 会保持 pending，等另一侧；非兄弟/引擎模式不消费，符合契约。
- **T4 措辞**：改为“新跨轴组尺寸保持”，轴向按 parent available span 重算；详细断言不再要求组宽/组高同时保持，正确。
- T12b、T4c、T14/delta/origin/span=0 保持。

### 12.2 非阻塞 1：旧链接被替换 + 方向同帧

pending 只在 SetEnum 时“未齐/非兄弟”置位；如果方向变化时**旧链接已齐**，但同一 apply 随后把 first/second 替换为新面板（old→new），SetBool 的 union 基于旧面板；`setSecondControl` 后 pending=false，只会按旧 union 的 m_rect apply，新面板的跨轴尺寸可能与旧 union 不同。

实际设计器路径中，方向行和链接行是分开的 SetBool/SetPtr，`applyModelToEngine` 的加载/重建通常是空链接，因此低风险。但 §4.11 的“同一帧方向+链接”声明比 T4e 覆盖范围更宽。建议二选一：

- 补 T4f：旧链接→新链接 + 方向同帧，断言 union 基于新面板；或
- 在 §4.11 明确“链接替换时先 attach 新链接，再 SetBool”，或保留 orientation-dirty 到下一次 attach。

若实际存在“旧链接+新链接+方向”同帧路径，此条应升级为阻断。

### 12.3 非阻塞 2：示例 556 与 thickness=6 不一致

§4.1.1/T4 示例“1200×397 → 1200×556”只在 thickness=4 时成立；若 parentH=720、first.top=160、thickness=6，则横条轴向可用跨度 = `720-160-6 = 554`，不是 556。T4 详细 bullet 明确不按轴向断言，所以不会导致测试失败，但示例/夹具应统一 thickness，避免实现者按 556 写死。

### 12.4 非阻塞 3：parent 为空时 pending 不消费

`consumePendingOrientation` 在 `!p` 时返回 false 且保持 pending；若 Builder/宿主先 attach 链接、后挂 parent，parent 挂载路径没有 consume，pending 可能一直保留。正常 `Splitter(parent, rect)` 构造不受影响；若允许 parentless attach，建议在 `create`/`setParent` 后补一次 consume，或在文档声明“先挂 parent 再 attach 链接”。

### 12.5 结论

v7 **通过复核**：v6 的显式 thickness 与空链接 pending 两个阻断均已解决，union/T4/T12b/T14 等保持一致。12.2/12.3/12.4 为非阻塞；建议实施时顺手修正 556 示例，并按实际链接替换路径决定是否补 T4f。引擎先实施并交付 v7 DLL；设计器 §4.11 在收到新 DLL 后同步，避免当前 v2 DLL 下方向切换回退。
