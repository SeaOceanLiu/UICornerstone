# CR20261211001 实现检视意见

- 检视对象：`D:/GitSpace/UIControls` 工作区（CR20261211001 实施）
- DLL SHA256：`f069afda634da8a0ea96193e8630ab587fd0045b5a7a84690b5964b6367a3923`（release 与 subModules 一致）
- 结论：**主路径通过；发现 1 个边缘缺口，建议补丁后再最终关闭 CR。**

## 1. 已确认通过

- `LayoutParser::m_popupLifetime` 收录 `Popup`/`Dialog`/`ConfirmPopup`/`ContextMenu`（独立 `context-menu` 类型）。
- `UIContext::layoutPopupPool`/`layoutRootPool` 与 `releaseLayout()` 顺序：
  - popup detach → root detach → 清 popup 池 → 清 root 池 → 剪 controlsById。
- `detachLayoutPopup()`：`clearFocus`（焦点在 popup 子树时）+ `unregisterBoundary` + `detachForReload()` + 从实际 parent/bench 摘除。
- `Popup::detachForReload()` 不触发 `m_onClose`/close 回调；`ContextMenu::detachForReload()` 隐藏内部 MenuPanel。
- `DestroyControl` 对 pool 内 target 子树递归清理；L5b/L5c/L5d 覆盖 child/root/嵌套 Panel。
- `layoutRootPool` 跳过 Popup root，避免与 `layoutPopupPool` 双持。
- `LoadLayout` 解析失败保留旧布局；visible reload 后焦点清空（L6b/L6c）。
- `menuPool` 手工 panel 在 reload 后保留（L6d）。
- WinFrame 测试改为 reload 夹具符合新语义：`LoadLayout` 成功即释放旧布局，旧句柄不应继续复用。
- 设计器侧使用新 DLL：`auto=2` 662/0、`auto=3` REPORT-OK；strict 校验通过。

## 2. 边缘缺口：控件 `contextMenu` 属性创建的 ContextMenu 未纳入生命周期清理

`LayoutParser::parseControl` 中，控件级 `context-menu` 属性走：

```cpp
auto cm = make_shared<ContextMenu>(parent, 1.f, 1.f);
...
result->setContextMenu(cm);
```

这个 `ContextMenu`：

- 没有被 `m_popupLifetime.push_back(...)` 收录（只有独立 `type:"context-menu"` 的 `parseContextMenu` 会收录）；
- 没有被加入 `layoutPopupPool`；
- 由宿主控件 `m_contextMenu` 持有。

因此：

- 若该菜单已 `show()`（`Popup::open` 注册了 FocusManager boundary），随后 `LoadLayout` 成功 reload：
  `detachLayoutRoot` 只对 root 本身 `setVisible(false)`/清 root 焦点，没有递归 detach 这个内嵌 ContextMenu，也没有 `unregisterBoundary`；
  root 池清空后 root 销毁，`ContextMenu` 一起销毁；`ContextMenu` 析构不清理 FocusManager boundary；
- 若 `DestroyControl` 销毁包含该内嵌菜单的 root/child：
  `dropPopupPoolsForControl` 只遍历 `layoutPopupPool`/`popupPool`，内嵌菜单不在池中，同样不会 `detachForReload`/`unregisterBoundary`；
- 之后 ESC/Tab/右键/焦点恢复可能访问已释放 boundary，存在 UAF 风险；现有 L2b 只覆盖独立 `type:"context-menu"`，没有覆盖控件属性路径。

### 建议修复

优先方案（保留 owner 语义，不把内嵌菜单加入全局 pool）：

- 在 `detachLayoutRoot()` / `DestroyControl` 的 target 子树遍历中，递归识别所有 `Popup` 后代（包括 `ContextMenu`），对每个调用 `detachForReload()` 并 `unregisterBoundary()`，再销毁 parent；
- 或增加 `detachPopupDescendants(Control* root)` helper，root/popup 两条路径共用。

备选方案：

- `parseControl` 创建内嵌 `ContextMenu` 时也 `m_popupLifetime.push_back(cm)`；但 owner 语义会变成双持有，且 reload 时需明确先 detach popup 再 root；不如递归清理直接。

补测：

- L2c：控件 `contextMenu` 属性菜单 `show` 后 `LoadLayout`，ESC/Tab/再次右键不崩溃；
- L5e：`DestroyControl` 销毁包含 visible 内嵌 ContextMenu 的 Panel/root，旧句柄失效且无 boundary 残留；
- L6e：可见内嵌菜单 reload 后焦点/边界为空。

### 补充说明

- `DropPopupPoolsForControl` 目前只按“池内对象”清理；对“owner 持有的内嵌 Popup”没有递归。修复时应把“目标子树内所有 Popup 后代”作为清理范围，而不是只按池枚举。
- `layoutRootPool` 跳过 Popup root、`detachLayoutPopup`/`detachLayoutRoot` 顺序本身正确，不需要改架构。

## 3. 结论

主路径与设计 v3 一致，L1~L6d 覆盖到位；但控件 `contextMenu` 属性路径存在 FocusManager 悬垂边界，建议作为**实施补丁**修复后再最终关闭 CR20261211001。设计器侧 auto=2/3 已用新 DLL 通过，可继续联调；引擎侧保持 open 直到补丁交付。


## 4. v5 补丁复核（2026-12-11）

结论：**通过**。上节内嵌 context-menu 缺口已修复。

- DLL SHA256：`6f58b0504c086153c443a760f088cc612c108f6b5ecdf7c9f7468c099759d288`，release 与 subModules 一致。
- 新增 `UIContext::detachEmbeddedContextMenus(Control*)`：递归宿主树读取 `getContextMenu()`，清焦点、`unregisterBoundary`、`detachForReload`，从实际 parent/bench 摘除；内嵌菜单仍由宿主持有，不进入全局池，owner 语义保留。
- 调用点覆盖 `detachLayoutPopup()`、`detachLayoutRoot()`、`DestroyControl` 的 `dropPopupPoolsForControl()`；root/child/popup 三条路径都能清理 visible 内嵌菜单。
- 新增 L2c（visible 内嵌菜单 reload）、L5e（销毁含 visible 菜单的 root）、L6e（reload 后焦点/边界为空）；引擎交付 78/78、全量 101 OK。
- 设计器使用新 DLL：`auto=2` 662/0、`auto=3` REPORT-OK、strict PASS。
- WinFrame 测试 reload 夹具符合新语义：LoadLayout 成功即释放旧布局，宿主需重新获取句柄；这是 CR20261211001 的预期行为。
- 未发现新的阻断问题。
