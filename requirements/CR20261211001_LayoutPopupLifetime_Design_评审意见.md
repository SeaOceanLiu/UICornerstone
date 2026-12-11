# CR20261211001 设计 v2 评审意见

- 评审对象：`D:/GitSpace/UIControls/design/CR20261211001_LayoutPopupLifetime_Design.md`（v2 待评审）
- CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261211001
- 结论：**有条件通过（需修订后实施）**。所有权模型方向正确，但 reload/销毁顺序与 FocusManager 清理存在阻断项。

## 1. 必须修正

### 1.1 ContextMenu 范围自相矛盾

文档内部不一致：

- §1/§2 目标、§4.1、标题都包含 `ContextMenu`；
- §7 风险 3 又写“ContextMenu 不属于本 CR 的 popup lifetime 范围……另立 CR”。

实施前必须二选一，建议**纳入**：

- `ContextMenu` 继承 `Popup`，同样会出现 close 后无持有者/悬垂；
- 统一生命周期后可避免右键菜单 reload 后悬垂；
- 明确：只统一对象生命周期，`MenuPanel`/`MenuItem` 的 `menuPool`、`show/close`、点击语义不变；
- 补 L2b：`controls` 中独立 `context-menu` 打开→关闭→再打开；补 L9 回归。

如果决定不纳入，则删除标题/§1/§2/§4.1 中的 ContextMenu，并另立 CR；不能保留现状。

### 1.2 `releaseLayout` 的清理顺序会产生父子悬垂

§4.3 当前顺序是：

1. 摘/清 `layoutRootPool`；
2. 摘/隐藏 `layoutPopupPool`；
3. 清两个池。

如果 Popup 是某个 root 的子控件，`m_parent` 是裸指针；先清 root 池可能让 Popup 的 parent 悬垂，即使 Popup 自己还在池里。需要明确不变量：

- **先 detach/隐藏所有 layout popup**（从 parent/bench 摘除、`unregisterBoundary`）；
- **再摘 root/menuBar**；
- **先清 `layoutPopupPool`，再清 `layoutRootPool`**；或保证 root 的 `shared_ptr` 活到 popup 清空之后；
- 同一顺序用于 `UIContext::destroy()`。

建议抽出 `detachLayoutPopup(popup)` / `detachLayoutRoot(root)` 两个 helper，不要让 `releaseLayout` 内联一堆顺序易错的 remove。

### 1.3 visible popup reload 未清理 FocusManager

`releaseLayout` 为了避免触发 `close` 回调，选择“摘树并隐藏”。但 `Popup::close()` 还会：

- `GET_FOCUSMANAGER->unregisterBoundary(this)`；
- 终止 `m_absorbGesture`。

当前设计没有替代这一步。若 reload 时弹窗可见且焦点在弹窗内，`FocusManager::m_boundaries` 会保留旧裸指针，后续 ESC/Tab/焦点恢复可能访问已释放对象。

要求：

- `detachLayoutPopup` 必须 `setVisible(false)`、`BENCH->removeControl`、`unregisterBoundary`；
- 不触发 `m_onClose`/`close` 事件（reload 不是用户关闭）；
- watcher 可以保留（`beforeEventHandlingWatcher` 检查 `getVisible()` 直接返回），但要记录原因；
- 补测试：可见 Dialog/Popup/ContextMenu 打开时 LoadLayout，随后 ESC/点击/Tab 不崩溃。

### 1.4 `DestroyControl` 的池清理要覆盖子树/ContextMenu

§4.4 只写“从 layoutPopupPool/layoutRootPool/popupPool 移除目标（及目标作为 root 的持有点）”。需要明确：

- 目标是 root：同时移除 root 池项和其子树中仍在 popup 池的项；
- 目标是 child：父 root 池仍持有父树，`parent->removeControl` 后目标应真正销毁；
- 目标是 ContextMenu：同时处理 `menuPool` 中的 MenuPanel/MenuItem 生命周期，或明确 menuPool 仍持有内部件直到实例销毁；
- 可见 popup 销毁前 `unregisterBoundary`，避免 FocusManager 悬垂；
- `controlsById` 剪除要在池清理之后执行，且不能误删仍被 bench/手工池持有的同 id 控件。

补 L5b：销毁子 Popup/ContextMenu；L5c：销毁 root 后其子 Popup 的句柄全部失效且不崩溃。

### 1.5 版本记录不一致

状态写“v2 待评审”，但 §9 修订记录只有 v1。请补 v1.1/v2 修订记录，说明 ContextMenu 收敛、池拆分、FocusManager 清理等变化，便于实施对照。

## 2. 建议补充

- `layoutPopupPool` / `layoutRootPool` 去重（`std::find` 或 parser 保证）；重复 push 不会立刻出错，但会增加清理歧义。
- `releaseLayout` 解析失败时保持旧布局（设计已考虑）；补 L6b：解析失败后旧 Dialog 仍可打开，旧 id 仍有效。
- `layoutRootPool` 是否包含 `menuBar` 的所有子对象？建议明确只持有顶层 root/menuBar，子对象由树持有，避免重复池化。
- `UIContext::destroy()` 清理顺序明确：popup 池 → root 池 → popupPool/menuPool → bench → focusManager；`controlsById` 在池清理后统一失效。
- `ContextMenu` 的 `show/close` 是否复用 `Popup::open/close`；若 `close` 会触发 close 回调，reload 的 detach 必须绕过回调，测试要区分“用户关闭”和“reload 摘除”。
- L8 设计器导出 C++ 工程复验：设计器已把根弹窗导出到 `dialogs`，该路径已通过；引擎修复后要再跑一次 controls 路径和导出路径双验证。

## 3. 已确认通过项

- 采用 A 方案：Parser 收集所有布局弹窗 + `UIContext` 独立 `layoutPopupPool`/`layoutRootPool`，不复用/清空 C ABI `popupPool`；
- controls/dialogs 双路径覆盖；
- `close` 语义不变，池负责保活，`DestroyControl` 负责真正释放；
- 重复 LoadLayout 释放旧布局、保留手工控件；
- `ownsControl` 纳入新池；
- L1~L9 测试矩阵方向正确，覆盖回调内 close、C ABI/Binding/导出、reload、实例销毁。

## 4. 结论

设计方向正确，**有条件通过**。实施前请修正：

1. ContextMenu 范围二选一（建议纳入并明确 menuPool 边界）；
2. release/destroy 的 popup→root 清理顺序与父子不悬垂不变量；
3. visible popup reload 的 FocusManager 清理；
4. DestroyControl 对子树/ContextMenu/菜单内部件的池清理；
5. 版本记录与 L5b/L6b/L2b 测试补充。

修订后可直接进入实施，无需重新做架构评审。


## 5. v3 复核（2026-12-11）

结论：**通过（附实施注意）**。v2 的五项阻断意见均已响应：

- ContextMenu 已统一纳入对象生命周期，§7 不再矛盾；
- `detachLayoutPopup` / `detachLayoutRoot` + popup→root→清池顺序明确；
- visible reload 已补 `setVisible(false)` + `unregisterBoundary`；
- `DestroyControl` 已覆盖 popup/root/ContextMenu 与 L5b/L5c；
- 补 L2b/L6b/L6c 与 v1.1/v2/v3 记录。

实施时必须补的注意（不改变架构）：

1. **DestroyControl 任意子树都要清理后代 popup，而不只是 root。**
   §4.4 第 3 条“目标是 child，只移除目标自身”不够：如果 child 是 Panel/WinFrame，其子树里可能有 Popup/ContextMenu 已在 `layoutPopupPool`，销毁 child 后池中会留下 parent 悬垂。实施时应递归遍历 target 子树，先把所有 Popup 从 `layoutPopupPool`/`popupPool` 移除并 detach/unregister，再销毁 target。补 L5d：销毁包含 Popup 的 Panel 子树。
2. **ContextMenu 的 detach 要隐藏内部 MenuPanel。**
   `ContextMenu::close()` 会 `m_menuPanel->hide()` 后再 `Popup::close`；`detachLayoutPopup` 只 `setVisible(false)`，不会隐藏 MenuPanel。建议给 Popup 增加非回调的 `detachForReload()` 虚入口，ContextMenu 覆写隐藏 menuPanel；或 helper 内 `dynamic_cast<ContextMenu*>` 处理。不要调用 `close`（会触发 close 回调）。
3. **focus 当前控件也要验证。**
   `unregisterBoundary` 只清 boundary；若当前焦点在 Popup 子控件，销毁/ reload 时依赖 `ControlImpl` 析构 `unregisterControl`。L6c 应明确断言 reload 后焦点为空或回到安全控件，不能只测 ESC/Tab 不崩。
4. **`layoutRootPool` 不要与 `layoutPopupPool` 重复持有可能作为 root 的 Popup。**
   建议 root 收集时跳过 Popup，或池去重；否则 `applyThemeAllRoots` 双重遍历、DestroyControl 两条池路径容易重复/顺序歧义。非阻塞，但实现要定死。
5. **MenuBar/ menuPool 旧布局清理补一条验证。**
   `layoutRootPool` 包含 menuBar；reload 后旧 MenuPanel 是否随 MenuBar 销毁、`menuPool` 中 C ABI 独立面板是否保留，需 L6d 断言，避免右键菜单旧面板残留。

以上 1~3 建议作为实施硬性项，4~5 可作为实现约束/测试补充。修订后可直接进入实施。
