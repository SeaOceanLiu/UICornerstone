# CR20261211001 设计：声明式 Popup 族生命周期保活（含 ContextMenu）

> 状态：**closed（2026-12-11 评审通过、实施、检视边缘修复并重交付；全量回归 101 OK / 0 FAILED）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261211001（设计器 closed / 引擎 open）
> 类型：bug（布局弹窗生命周期/UAF；不改弹窗交互语义）
> 关联：`design/Dialog_Design.md`、`design/LayoutSystem_Design.md`、`CR20261130004`（DestroyControl 句柄剪除）、`CR20261210001`（Dialog 重建）
> 边界：本文档只做分析/设计，评审通过后才改源码。CR20261211002/003 按用户指示暂缓，不纳入本文档。

## 1. 问题与现状

### 1.1 两条声明路径的所有权不同

| 声明位置 | LayoutParser 处理 | 当前保活 |
|---|---|---|
| 顶层 `dialogs` 数组 | `parseControl` → `parseDialog`/`parsePopup`/`parseConfirmPopup`，加入 `m_dialogs` | `UICornerstone_LoadLayout` 把 `parser.getDialogs()` 放进 `UIContext::popupPool` |
| `controls` 数组（含 `children`） | 同样创建 `Dialog`/`Popup`/`ConfirmPopup`，但只经控件树/bench 持有 | **没有 pool 引用** |
| `controls` 中的独立 `context-menu` | `parseContextMenu` 创建 `ContextMenu`（继承 `Popup`），只经 bench/父控件持有 | **没有 pool 引用；`menuPool` 只持 MenuPanel/MenuItem** |
| 控件 `context-menu` 属性绑定 | `setContextMenu` 由宿主控件持有 | 有 owner，但生命周期随绑定控件 |

### 1.2 根因

`Popup::close()`：

```cpp
setVisible(false);
auto selfKeepAlive = static_pointer_cast<Control>(getThis());
BENCH->removeControl(selfKeepAlive);   // 从 bench 摘除
...
m_onClose(...); fireCCallback(...);    // 回调栈内 selfKeepAlive 仍存活
```

`selfKeepAlive` 只保证 close 函数返回前不死。若弹窗是 `controls` 路径创建、只由 bench 持有，`BENCH->removeControl` 后 `popupPool` 没有引用，函数返回时最后一个 `shared_ptr` 释放：

- 在按钮回调内 `close()`：按钮/宿主对象可能在事件分发栈上析构 → 导出 C++ 工程挂死/UAF；
- `controlsById` 仍保存裸 `UIControlHandle` → `FindControl` 返回悬垂句柄；
- 再次 `SetBool("visible",1)` 触发 `ownsControl` 失败，日志 `control handle ... NOT owned by instance`。

设计器导出曾把根 Dialog 放在 `controls`，因此稳定触发；手写 layout 也会触发。

### 1.3 当前 pool 与句柄路径

- `UIContext::popupPool` 只由 C ABI 工厂和顶层 `dialogs` 路径填充；
- `UIContext::ownsControl` 检查 bench/`popupPool`/`menuPool`/`detachedControls`/`handleControls`；
- `UICornerstone_DestroyControl` 目前只 `detachPoolTake`（detachedControls），**不会从 popupPool 移除**；
- `UICornerstone_LoadLayout` 没有清理上一次布局的 root/popup/id；
- `LayoutParser::m_dialogs` 仅保存顶层 dialogs，不能代表 controls 路径的弹窗。

## 2. 目标与非目标

**目标**

1. 任何由 LayoutParser 从 layout 创建的 `Popup` 子类（`Popup`/`Dialog`/`ConfirmPopup`/**`ContextMenu`**，controls 或 dialogs）在 LoadLayout 后由实例保活，直到显式 `DestroyControl` 或实例销毁；
2. `Popup::close` 只隐藏/摘树，不成为最后持有者的释放点；
3. 回调和 C ABI 路径 close 后不 UAF；`FindControl` 句柄仍有效，可再次 `SetBool("visible",1)` / `ContextMenu::show()`；
4. `DestroyControl` 能真正释放布局弹窗并剪除句柄；
5. 重复 `LoadLayout`/关闭工程清理旧布局 root、popup、id，不泄漏/不残留/不重复 id；
6. 不改变弹窗/右键菜单的打开关闭、事件、按钮、主题、布局语义。

**非目标**

- 不改变 C ABI 函数签名、Binding API；
- 不改变 ContextMenu 的 `show/close`、MenuPanel、menuPool 交互语义；仅将其对象生命周期纳入统一池；
- 不改变 MenuPanel/MenuItem 的 menuPool 生命周期；
- 不把 C ABI 手工 `CreatePopup/CreateDialog/CreateContextMenu` 的生命周期改为布局持有（仍由 `popupPool` 保持）；
- 不改变设计器导出规则（设计器已把根级弹窗移到 `dialogs`，引擎仍需防御 controls 路径）；
- 不处理 CR20261211002/003 的 ControlPart/ComponentPart 内容。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. Parser 收集所有弹窗，实例增加 `layoutPopupPool` + `layoutRootPool`，LoadLayout 清理旧布局 | 明确所有权；覆盖 controls/dialogs；可控 reload | **采用** |
| B. 复用现有 `popupPool`，LoadLayout 清空整个 pool | 实现少，但会误释放 C ABI 手工创建弹窗 | 不采用 |
| C. `Popup` 内部 `shared_ptr` 自持 | 简单但循环引用/泄漏，显式销毁困难 | 不采用 |
| D. 延迟删除队列（引用计数归零后帧末释放） | 可解决事件栈，但无法保证 close 后句柄有效 | 不采用 |
| E. 仅设计器改为 dialogs 导出 | 设计器已做，但手写 layout/C ABI 仍触发 | 不采用（引擎必须防御） |
| F. `removeAllControls` 虚钩子清理按钮 | 只解决 ColorPicker 局部，不解决弹窗生命周期 | 不采用（另一问题） |

## 4. 详细设计

### 4.1 LayoutParser 收集所有布局弹窗

`include/LayoutParser.h` 新增：

```cpp
const vector<shared_ptr<Popup>>& getPopupLifetime() const { return m_popupLifetime; }
...
vector<shared_ptr<Popup>> m_popupLifetime;
```

在 `parsePopup()`、`parseConfirmPopup()`、`parseDialog()`、`parseContextMenu()` 成功返回前登记：

```cpp
m_popupLifetime.push_back(popup);   // Popup / ConfirmPopup / Dialog / ContextMenu
```

规则：

- 包含 controls 顶层、controls children、顶层 dialogs 三种路径；
- **收录 `ContextMenu`**：它是 `Popup` 子类，生命周期与 Popup 族统一；其 `show/close`、MenuPanel/menuPool 交互语义不变；
- `m_dialogs` 保持原有语义（仅顶层 dialogs，供日志/兼容接口），不把 controls 弹窗混入；
- `clear()`/`reset()` 清空 `m_popupLifetime`；
- 同一对象只登记一次（各 parse 函数只在自身返回前 push）。

### 4.2 UIContext 新增布局生命周期池

`include/UIContext.h`：

```cpp
std::vector<std::shared_ptr<Control>> layoutRootPool;    // LoadLayout 挂到 bench 的顶层根/平级根/菜单栏
std::vector<std::shared_ptr<Popup>>   layoutPopupPool;   // LayoutParser 创建的所有 Popup/Dialog/ConfirmPopup
```

`ownsControl()` 增加：

```cpp
for (auto& sp : layoutRootPool)
    if (sp.get() == cur || treeContainsControl(sp.get(), cur)) return true;
for (auto& sp : layoutPopupPool)
    if (sp.get() == cur || treeContainsControl(sp.get(), cur)) return true;
```

`UIContext::destroy()` 先清理/释放两个新池，再清 `popupPool`/`menuPool`/bench。

### 4.3 LoadLayout 的注册与清理

抽出两个 helper，禁止在 `releaseLayout` 内联顺序易错的摘树逻辑：

```cpp
// UIContext 成员（或 UICornerstoneAPI 静态 helper，需访问 bench/focusManager）
void detachLayoutPopup(const shared_ptr<Popup>& popup);
void detachLayoutRoot(const shared_ptr<Control>& root);
void releaseLayout();
```

`detachLayoutPopup(popup)` 不变量：

1. `popup->setVisible(false)`（终止 `m_absorbGesture`，不触发 close 回调）；
2. `focusManager->unregisterBoundary(popup.get())`（避免 FocusManager 裸指针悬垂）；
3. 从**实际 parent**（root/panel）或 bench 摘除；
4. watcher 不主动移除：`beforeEventHandlingWatcher` 在不可见时直接返回，保留到实例销毁是安全的，设计明确记录原因；
5. 不调用 `m_onClose`/`fireCCallback("close")`，reload 不是用户关闭。

`detachLayoutRoot(root)`：`setVisible(false)` 后从实际 parent/bench 摘除；不调用 close。

`releaseLayout()` 严格顺序：

```text
releaseLayout(instance):
  1. for popup in layoutPopupPool: detachLayoutPopup(popup)
     // 必须先 detach popup：root 是 popup 的 parent 时，先清 root 会让 popup->m_parent 悬垂
  2. for root in layoutRootPool: detachLayoutRoot(root)
  3. layoutPopupPool.clear()       // 先 popup
  4. layoutRootPool.clear()        // 后 root
  5. 遍历 controlsById，剪除 !ownsControl 持有的旧布局 id
```

同一顺序用于 `UIContext::destroy()`：

```text
detach layout popups → detach layout roots → clear layoutPopupPool → clear layoutRootPool
→ clear popupPool/menuPool/detachedControls → 其它资源 → delete focusManager/bench
```

`layoutRootPool` 只持有 LoadLayout 挂到 bench 的**顶层** root/平级根/menuBar；子控件由树持有，不重复池化。`layoutPopupPool` 对同一 `shared_ptr` 去重。

**成功解析后、挂新根前**执行 `releaseLayout(instance)`（避免解析失败丢掉旧布局；L6b）：

```text
root = parser.parseLayout(...)
if (!root) return 0;                    // 旧布局/旧池保持
releaseLayout(instance)                 // 成功后才释放旧布局
bench->addControl(root)
for (parentless controls) bench->addControl(ctl)
for (menuBars) bench->addControl(mb)
for (pop : parser.getPopupLifetime())
    layoutPopupPool.push_back(pop)      // 强持有，close 后仍存活
for (root/parentless/menuBars)
    layoutRootPool.push_back(ctl)       // 仅顶层
register controlsById
```

要点：

- `layoutPopupPool` 与 `layoutRootPool` 都加入 `applyThemeAllRoots` 遍历（否则关闭态布局弹窗不再接收运行时主题）；重复应用由主题运行时幂等处理；
- 不把 `parser.getDialogs()` 直接放进 `popupPool`；改为 `layoutPopupPool`，避免 reload 时清掉 C ABI 手工弹窗；
- 旧布局的 `controlsById` 剪除在池清理之后，不能误删仍被 bench/手工池持有且同 id 的控件。

### 4.4 close / reopen / DestroyControl

- `Popup::close()` 不改语义；`selfKeepAlive` 保留；由于 `layoutPopupPool` 强持有，close 返回后对象仍存活；
- close 后 `controlsById` 不删，`FindControl` 返回有效句柄；`SetBool("visible",1)` 重新 `open()`（ContextMenu 走 `show()`）；
- `UICornerstone_DestroyControl` 必须按目标关系处理：
  1. 目标是 **popup**：先从 `layoutPopupPool`/`popupPool` 移除；可见时 `setVisible(false)` + `unregisterBoundary`；再按 parent/bench 摘除；`sp.reset()`；
  2. 目标是 **root**：从 `layoutRootPool` 移除；遍历其子树，把仍在 `layoutPopupPool` 的 popup 一并移除（先 detach popup，再 detach root）；再按现有 parent 摘除；子 popup 句柄全部失效；
  3. 目标是 **child**：父 root 由 `layoutRootPool` 持有；只移除目标自身（若目标在 popup 池则同时移除），`parent->removeControl` 后目标真正销毁；
  4. 目标是 **ContextMenu**：移除其 popup 池项；其内部 `MenuPanel`/`MenuItem` 由 ContextMenu 子树持有，随 ContextMenu 销毁；`menuPool` 中 C ABI 独立的 MenuPanel/MenuItem 不会被本操作清理，保留到实例销毁（明确边界）；
  5. `controlsById` 剪除在池清理之后，按 `ownsControl` 判断，不能误删同 id 的 bench/手工池控件；
  6. 可见 popup 移除前必须 `unregisterBoundary`，否则 FocusManager 裸指针悬垂。
- `RemoveChild` 不用于弹窗生命周期（弹窗仍由池持有，直到 DestroyControl）。

### 4.5 reload / 关闭工程

- 重复 `LoadLayout`：`releaseLayout` 按 popup→root→清池顺序摘旧池，再挂新布局；`controlsById` 只保留仍被 bench/手工池持有的控件；
- `UICornerstone_DestroyInstance`：`UIContext::destroy()` 采用相同 popup→root→其它池顺序，确保 FocusManager 在删除前已 unregister；
- 旧弹窗若正在事件分发栈上：`layoutPopupPool` 在池中，`releaseLayout` 清池时可能释放；设计约束 LoadLayout 不在弹窗回调栈内调用（宿主生命周期操作）；若后续需要支持，可加延迟清理（非本 CR）。
- `visible popup reload` 测试：可见 Dialog/Popup/ContextMenu 时 LoadLayout，随后 ESC/点击/Tab 不崩溃；这是 FocusManager 清理的验收。

### 4.6 兼容性

- `LayoutParser::getDialogs()` 语义不变；
- `popupPool` 继续服务 C ABI 工厂/手工弹窗；布局弹窗改由 `layoutPopupPool` 持有，避免 reload 清掉手工对象；
- `applyThemeAllRoots` 同时遍历 `layoutRootPool` + `layoutPopupPool`；
- C ABI `ownsControl`、`FindControl`、`DestroyControl` 行为对旧布局保持；
- Binding 无新增 API；
- 设计器导出 dialog 到 dialogs 后仍工作；controls 路径作为防御路径修复；
- ContextMenu 只纳入对象生命周期；`MenuPanel`/`MenuItem` 的 `menuPool`、`show/close`、点击语义不变，内部菜单树随 ContextMenu 销毁。

## 5. 测试计划

新增 `test/test_cr_layout_popup_lifetime.cpp`（`auto=5`）：

| 编号 | 用例 | 断言 |
|---|---|---|
| L1 | controls 路径 Dialog 打开→关闭→再打开 | close 后 FindControl 非空，SetBool visible 1 可重开，按钮/结果正常 |
| L2 | controls 路径 Popup / ConfirmPopup 同上 | 三种类型均不销毁 |
| L2b | controls 独立 ContextMenu | `show → close → FindControl → show`，句柄有效；`DestroyControl`/reload 不 UAF |
| L3 | dialogs 路径三种类型 | 原有路径不回归，close/reopen 正常 |
| L4 | 回调内 close | confirm/cancel/close 回调中 close 不挂死、不 UAF；回调返回后对象仍可查询 |
| L5 | C ABI | close 后 `UICornerstone_FindControl` + `SetBool` 有效；`DestroyControl` 后句柄失效且不崩溃 |
| L5b | 销毁子 Popup / ContextMenu | 目标句柄失效、父树/池清理正确、不崩溃 |
| L5c | 销毁 root 后子 Popup | 子 popup 句柄全部失效；重复 DestroyControl/FindControl 安全 |
| L6 | 重复 LoadLayout | 旧 root/弹窗不残留、旧 id 不重复、新布局可打开；控件树 children 数量稳定 |
| L6b | LoadLayout 解析失败 | 旧布局/旧 Dialog 仍可打开，旧 id 仍有效 |
| L6c | 可见弹窗 reload | 可见 Dialog/Popup/ContextMenu 时 LoadLayout，随后 ESC/点击/Tab 不崩溃 |
| L7 | 实例销毁 | DestroyInstance 后无存活/无崩溃（Debug alive count/ASAN 可用） |
| L8 | Binding/导出 | Binding close→reopen；设计器导出 C++ 工程按钮 close→reopen（设计器复验） |
| L9 | 回归 | `test_dialog`、`test_layout`、`test_cr_contextmenu_*`、`test_cr_layout_event_sender`、全量回归不回归 |

测试要点：

- 用 `BENCH->getChildren()` 计数/查找弹出 Dialog；
- 通过按钮点击回调/直接 `close()` 覆盖事件栈路径；
- 重复 LoadLayout 使用同一 `UIInstance`，断言旧 id 重新绑定到新对象；
- C ABI 路径至少覆盖 `controls` 声明 + `FindControl` + `SetBool` + `DestroyControl`。

## 6. 文档与交付计划

| 文件 | 更新 |
|---|---|
| `design/Dialog_Design.md` | 增加生命周期/所有权说明（layout pool、close 不再释放、DestroyControl） |
| `design/LayoutSystem_Design.md` | LoadLayout 清理/池化流程 |
| `design/API_Mapping_Table.md` | 补充布局弹窗生命周期说明（无新 API） |
| `docs/controls/dialog.html` | 说明 layout 创建弹窗 close 后句柄有效、可重开；DestroyControl 后失效 |
| `docs/appendix/capi.html` / `binding.html` | close→reopen、DestroyControl 语义 |
| `design/guidelines/history.md` | 设计/实施/交付记录 |
| 用户手册 | 如需，补“布局弹窗生命周期”小节；截图无需新增 |

## 7. 风险与待确认项

1. **重复 LoadLayout 的旧 root 清理范围**：本文档会摘除 `layoutRootPool` 中的旧根/平级根/菜单栏；若宿主在 LoadLayout 之外把手工控件挂在 bench，不会被清除。评审确认这是期望语义。
2. **LoadLayout 在弹窗回调栈内调用**：本设计不支持（清池可能释放栈上对象）。宿主应在事件循环外重载布局；若需支持，后续加延迟回收队列。
3. **ContextMenu 边界**：对象生命周期纳入 `layoutPopupPool`；`MenuPanel`/`MenuItem` 的 `menuPool`、`show/close`、点击语义不变，内部菜单树随 ContextMenu 销毁；C ABI 独立的 MenuPanel/MenuItem 仍保留到实例销毁。
4. **`DestroyControl` 的池清理**：需同时处理 `layoutPopupPool`/`layoutRootPool`/`popupPool`，并覆盖 root 子树/ContextMenu；该项是验收 D3/L5b/L5c 的关键。
5. **设计器已 closed**：设计器导出 dialogs/导入已通过；引擎修复后用导出 C++ 工程复验 close→reopen，再确认设计器侧最终状态。

## 8. 验收映射

| CR 验收项 | 设计/测试 |
|---|---|
| controls/dialogs 两种声明打开→关闭→再打开 | L1/L2/L2b/L3 |
| 回调内 close 不挂死/UAF | L4 |
| close 后 FindControl/SetBool 有效；DestroyControl 失效 | L5/L5b/L5c |
| C ABI/Binding/导出路径 | L5/L8 |
| 重复 LoadLayout 无泄漏/残留；解析失败保留旧布局；可见 reload 不崩 | L6/L6b/L6c |
| auto=2/3、strict PASS | L9 + 文档/截图 |

## 9. 修订记录

- 2026-12-11 v1：初稿，待评审。
- 2026-12-11 v1.1：评审前将 ContextMenu 纳入生命周期统一（对象生命周期统一，交互/menuPool 语义不变）。
- 2026-12-11 v2：评审有条件通过。明确 `layoutPopupPool`/`layoutRootPool`、`getPopupLifetime`、不复用/清空 C ABI `popupPool`；补 L2b（ContextMenu）。
- 2026-12-11 v3：按评审意见修订：①ContextMenu 范围统一，删除“另立 CR”矛盾；②`detachLayoutPopup`/`detachLayoutRoot` 与 popup→root→清池顺序；③visible reload 的 `setVisible(false)`/`unregisterBoundary`/不触发 close 回调；④`DestroyControl` 覆盖 popup/root 子树/ContextMenu/menuPool 边界；⑤补 L5b/L5c/L6b/L6c，并补 v1.1/v2/v3 记录。
- 2026-12-11 v4：v3 评审通过后的实施注意落地：①`DestroyControl` 递归清理任意子树内 Popup/ContextMenu（L5d）；②`Popup::detachForReload` 虚入口，ContextMenu 覆写隐藏 MenuPanel；③reload 前清理 Popup 子树焦点（getCurrentFocused/clearFocus）+ unregisterBoundary；④`layoutRootPool` 跳过 Popup root，避免与 `layoutPopupPool` 双持；⑤补 L6c 焦点断言、L6d menuPool reload 断言。
- 2026-12-11 v5（检视边缘缺口）：`detachEmbeddedContextMenus()` 递归识别控件 contextMenu 属性菜单（不入全局池、保留 owner），在 root/popup detach 与 DestroyControl 子树中先 `detachForReload`+`unregisterBoundary`+摘树；补 L2c/L5e/L6e。

## 10. 实施验证（2026-12-11）

- 专项 `test_cr_layout_popup_lifetime`：**78/78**（L1/L2/L2b/L2c/L3/L4/L5/L5b/L5c/L5d/L5e/L6/L6b/L6c/L6d/L6e）。
- 全量回归：**101 OK / 0 FAILED**；SFML/raylib 专项均 **78/78**（边缘修复后）。
- 实施注意：`Popup::detachForReload` 虚入口（ContextMenu 隐藏 MenuPanel）；DestroyControl 递归清理子树 Popup；reload 前清焦点 + `unregisterBoundary`；`layoutRootPool` 跳过 Popup root。
- **设计器边缘缺口修复（2026-12-11）**：`detachLayoutPopup`/`detachLayoutRoot` 与 `DestroyControl` 递归调用 `detachEmbeddedContextMenus()`，识别控件 `contextMenu` 属性创建、由宿主持有的内嵌菜单，执行 `detachForReload` + `unregisterBoundary` + 摘树；不放入 popupPool，保留 owner 语义。补 L2c（内嵌菜单 show 后 reload）、L5e（销毁含 visible 内嵌菜单的 root）、L6e（可见内嵌菜单 reload 焦点/边界）。
- 测试适配：既有 WinFrame CR 测试中“多次 LoadLayout 后复用旧句柄”的假设已按新生命周期语义改为重新加载夹具；生命周期本身用 L6 覆盖。
- 文档：`dialog.html`/`contextmenu.html`/`capi.html`/`binding.html`、`Dialog_Design.md`、`API_Mapping_Table.md` 已同步。
- 交付：release + subModules 已同步；DLL SHA256 `6f58b0504c086153c443a760f088cc612c108f6b5ecdf7c9f7468c099759d288`；镜像「引擎」closed。
- 设计器视觉验证（2026-12-11）：v5 补丁复核通过，`auto=2` 662/0、`auto=3` REPORT-OK、strict PASS；最新 Implementation Review 已同步 `requirements/`（SHA256 `0b9d2b76…`）。
