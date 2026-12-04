# CR20261202001 设计：ContextMenu/Popup 首次弹出未置顶

> 状态：**v2.1 定稿：复核通过并实施（2026-12-02）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261202001（设计器 open / 引擎 open）
> 类型：bug（Z 序）
> 关联：CR20261112002（ContextMenu 尺寸同步）、CR20261113001（显式坐标）、Popup/Dialog 浮层体系
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

布局中 `ContextMenu` 作为 bench 既有子控件（声明顺序早于 Button）时，**第一次** `show()` 后被后添加的控件（如 Button）遮挡；关闭后第二次弹出恢复正常置顶。

源码链路：

1. `Popup::open()`（`src/Dialog.cpp:144`）执行 `BENCH->addControl(self)`；
2. `ControlImpl::addControl`（`src/ControlBase.cpp:629-651`）发现 child 已在 `m_children` 中时**直接 return**，不会把已有 child 移到末尾；
3. `Popup::close()` 执行 `BENCH->removeControl(self)`，所以第二次 open 时 `addControl` 才 append 到末尾；
4. `setAlwaysOnTop` 只置标志；`stabilizeTopmostChildren` 仅在 `addControl` 时调用，不会因打开而重排。

布局解析阶段 ContextMenu 已挂入 bench（`visible=false`），首次 open 时 `addControl` 因“已存在”短路 → 保持声明顺序（在 Button 之前）→ 被 Button 覆盖。第二次 open 前 close 已摘树 → append 末尾 → 正常。

## 2. 目标与非目标

**目标**

1. Popup 族（ContextMenu/Dialog/ConfirmPopup/Popup）**首次 open** 即把自身提升到 bench 子控件末尾；
2. 连续 open/close/open 保持置顶；不产生重复挂树、双菜单、闪烁或事件穿透；
3. 绝对布局与 h-flow/v-flow 父容器、主实例与预览实例行为一致；
4. 不改变 `RemoveChild`/`addControl` 的全局语义；不新增公开 ABI/JSON。

**非目标**

- 不改变普通控件的添加顺序语义；
- 不改变 alwaysOnTop 属性语义（HandleControl 等）；
- 不改变 Popup 的位置计算/尺寸/焦点/事件吸收；
- 不处理“弹层打开期间动态新增控件”的极端 Z 序（如需要另议 alwaysOnTop 方案）。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. `Popup::open` 内“若已在 bench → remove + add” | 仅弹层路径、改动最小；复用既有 addControl/stabilize | **采用** |
| B. `ControlImpl::addControl` 对已存在 child 执行 erase+push_back | 全局改语义；普通 UI 重挂可能意外改变 Z 序 | 不采用 |
| C. Popup 构造/open 时 `setAlwaysOnTop(true)` | 后续动态添加也保持置顶 | 改变属性语义、与 HandleControl 顶层规则交互；本 CR 不做，可作后续增强 |
| D. Bench::draw 对 Popup 单独排序绘制 | 绘制/命中/事件顺序需同步改 | 改动面大 | 不采用 |

## 4. 详细设计

### 4.1 `Popup::open` 重排

`src/Dialog.cpp`：

```cpp
auto self = static_pointer_cast<Control>(getThis());
// CR20261202001：弹层可能已在 bench 子树中（声明式布局 visible=false）。
// addControl 对已存在 child 短路，首次 open 不会置顶；此处先摘再加 → 移到末尾。
auto& benchChildren = BENCH->getChildren();
if (std::find(benchChildren.begin(), benchChildren.end(), self) != benchChildren.end()) {
    BENCH->removeControl(self);   // 摘除并触发 Panel 布局刷新；self 保活，parent 指针仍为 bench
}
BENCH->addControl(self);
```

要点（评审 D1/D2 修订）：

- **remove+add 不是纯链表操作**：`Bench` 继承 `Panel`，实际走 `Panel::removeControl`（`src/Panel.cpp:62-65`）——移除捕获子控件时会 `clearMouseCapture`，bench 有 layout engine 时还会 `reflowChildren()`；随后 `Bench::addControl`（`src/Bench.cpp:251`）会 `resolveChildPercentages()` 并对 Popup 子内容 reflow。本质是“摘挂 + 布局刷新”，同一帧内最终布局一致，开销可接受；本 CR 不引入 rotate 快速路径。
- `addControl` 会再次调用 `Popup::setParent`（`src/Dialog.cpp:27-35`），向子控件 `refreshScaleWith`；scale 未变时各 override 不做 recreate（如 `Label.cpp:553-565`），安全；菜单隐藏期间 bench 缩放变化时，这次重挂会修正陈旧缩放。
- `self` 为局部 shared_ptr 保活；`addControl` 末尾仍执行 `stabilizeTopmostChildren()`——**弹层位于普通控件之上；若存在可见的 alwaysOnTop 子控件（如 HandleControl），弹层仍可能在其下方**（第二次 open 亦然）。
- 仅当 self 已是 bench 子控件时摘除，避免误摘非 bench 父容器（保持既有“Popup 挂 bench”的归属规则）。
- open 开头 `if (getVisible()) return;` 保证不会在可见时重排；close 后再次 open 走“非已存在 → append”路径。
- 事件分发使用 children 快照（`ControlBase.cpp:478/553`），open 期间 remove+add 不会破坏遍历。
- 可选快速路径（本 CR 不实现）：若 self 已是“最后一个非 alwaysOnTop 子控件”则跳过摘挂；不能用 `back()==self` 简单判断。

### 4.2 与既有路径的关系

| 路径 | 行为 |
|---|---|
| 声明式 ContextMenu（visible=false，已在 bench） | 首次 open：remove+add → 末尾 |
| 运行时 `CreateContextMenu`（创建即 bench 子控件，`UICornerstoneAPI.cpp:2571-2580`） | 同上（创建后第一次 open；设计器 Binding 走此路径，T7 覆盖） |
| Dialog/ConfirmPopup | 继承 Popup::open，同样置顶 |
| close / 再次 open | close 摘树；再 open append |
| 多个弹层同时打开 | 后 open 者最后 append，位于先 open 者之上 |

### 4.3 测试计划

新增 `test_cr_contextmenu_first_open.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 布局按 ContextMenu → Button 顺序声明，首次 show | 子序中 ContextMenu 在 Button 之后；**按引擎命中顺序断言**：反向遍历 `bench->getChildren()`，首个 `visible && isContainsPoint(x,y)` 的控件应为菜单（不使用 `tryDispatchContextMenuToChild`）；像素断言为可选加强 |
| T2 | close → 再次 show 连续 3 次；已打开时再次 show | 每次均在末尾；菜单实例计数：close 后 0、show 后 1、已打开再次 show 仍 1；`children.size()` 不超过基准 +1（不统一断言“前后不变”，close 会减 1、show 会加 1）；无重复/不闪烁 |
| T3 | Dialog/ConfirmPopup 首次 open | **位于普通控件之上**；**弹层未设 alwaysOnTop 时**，若存在可见 alwaysOnTop（HandleControl）则在其下方（与第二次 open 一致）；关闭后再次 open 仍置顶 |
| T4 | 绝对布局 + v-flow/h-flow 容器（Button 在 Panel 内）；**先 close（摘树）→ 修改 bench 缩放 → show** | 弹层仍在 bench 顶层；弹层及子控件缩放/位置一致（覆盖重挂时的 refreshScaleWith） |
| T5 | 事件 | 菜单打开后点击外部关闭；按钮点击不被菜单重复派发/穿透 |
| T6 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED |
| T7 | C ABI 路径：`CreateContextMenu` 后再添加控件，首次 Show | 菜单在末尾/顶层；连续 Show/Close 正常；Binding 同路径 |

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| remove/add 导致父指针/缩放丢失 | removeControl 不清 parent；addControl 重新 setParent + 渲染继承；open 后原有 layoutContent/focus 顺序不变 |
| alwaysOnTop 子控件（HandleControl）与弹层相对顺序 | addControl 后 stabilize 把 alwaysOnTop 放末尾；弹层在普通控件之上；HandleControl 仍按既有规则最上 |
| 弹层在非 bench 父容器 | 只在“已在 bench”时摘除，不改变既有归属/重复挂载规则 |
| 事件 watcher/焦点重复注册 | open 的 watcher/焦点逻辑不变；remove/add 不触碰 watcher |
| 重新 setParent/缩放刷新 | `Popup::setParent` 向子控件 `refreshScaleWith`；scale 未变不 recreate，隐藏期间缩放变化会被修正（T4） |
| remove+add 的布局开销 | Panel reflow/Bench resolve/reflow 为既有路径，同一帧最终一致；开销可接受，不做旋转优化 |
| alwaysOnTop 相对顺序 | 弹层在普通控件之上、可见 alwaysOnTop 之下（T3 精确断言） |
| 预览实例 | 同一 Popup::open 路径，帧序不变 |

## 6. 交付计划

1. `src/Dialog.cpp` `Popup::open` 重排（含 `<algorithm>` 已包含校验）；
2. 新增测试并接入 CMake；
3. 回归 / Schema strict / 发布同步；
4. 无需手册/ABI/schema 变更（行为修复）。

## 7. 评审关注点

1. 方案 A 已在评审中通过；本 v2 落实 D1~D5（remove/add 语义、setParent 缩放、alwaysOnTop 精确表述、C ABI 路径、断言加强）；
2. 已决策：首次 open 以子序 + 反向命中遍历断言为准，像素断言为可选加强；
3. 非 bench 父容器的弹层是否在本 CR 内统一处理（本设计保持现状）。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-02 | 初版：确认 addControl 对已存在 child 短路 + close 摘树导致“首次不置顶”；方案 A（open 内 remove+add）最小修复；测试 T1~T6；待评审 |
| v2 | 2026-12-02 | 评审通过；落实 D1~D5：准确描述 Panel remove/Bench add 的布局刷新与 setParent 缩放刷新；alwaysOnTop 精确表述；补 C ABI 路径 T7；T1 命中/T2 计数/T4 缩放断言；待实施 |
| v2.1 | 2026-12-02 | v2 复核通过；修正 R1（remove 注释）、R2（T2 实例计数/尺寸边界）、R3（T1 反向命中遍历）；T3/T4 限定语；§7 决策记录；实施 |
| v2.2 | 2026-12-02 | 实施完成：Popup::open 对已在 bench 的自身先 remove 再 add；`test_cr_contextmenu_first_open` 15/15；全量回归 88 OK；release/subModules 已同步 |
