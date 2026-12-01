# CR20261126001 设计：MenuItem 运行期 leadingControl（ContextMenu 直显配套）

> 状态：**v3.1 已实施并交付（2026-11-26）· 引擎 closed；等待设计器联调**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261126001（设计器 open / 引擎 closed）
> 评审输入：`CornerstoneDesigner/Temp/CR20261126001_设计评审意见_2026-11-26.md`（Q1~Q6、B1~B6；v2 复核 B2-R1/B1-R2/B1-R1/B3-R1/B6-R1/B2-R2；v3 复核 B2-R1a/P2/P3）
> 关联：CR20261121001 已交付声明式 `context-menu.items[].leadingControl/leadingGap`；CR20261126002（Tab/Status `leadingInteractive` 运行期 ABI）不在本文范围
> 设计器侧依据：`CornerstoneDesigner/design/12_槽控件标准加载器设计.md` §8.3、`design/13_标准加载器兼容性缺口.md` G9、`CanvasPane.cpp:2243/3390`
> 边界：本文档只做引擎设计；**评审通过后方可实施**（CR 协作规则）

## 0. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-26 | 初版：MenuItem 级 ABI + 通用属性；拒绝 ContextMenu 索引级 ABI |
| v2 | 2026-11-26 | 按设计器评审修订：B1 统一校验入口/实例校验分层；B2 失败原子性/返回值/detach 守卫；B3 焦点子树；B4 文档与现有声明修正；B5 测试补充；B6 gap/maxGap 注记 |
| v3 | 2026-11-26 | 按 v2 复核修订：B2-R1 attach 失败回滚 + detach 状态复位；B1-R2 MenuPanel 属性返回值传播；B1-R1 SetPtr value 预校验；B3-R1 destroying 跳过焦点回调；B6-R1 新建 leading 必 notify；B2-R2 借用重载改名消歧 |
| v3.1 | 2026-11-26 | 按 v3 复核修订：B2-R1a detachFrom 以 parent 为唯一摘除判据（m_attached 仅缓存）；attachTo 在 parent==host 时直接置 true；T23 显式构造 dirty state；补 TreeView 同实例/跨实例/已挂父回归（P2）、rollback 焦点注记（P3） |

## 1. 结论摘要

采用 **MenuItem 级运行期 API**，不采用 ContextMenu 索引级 API：

- 新增 C ABI：
  - `UICornerstone_MenuItemSetLeadingControl(instance, item, leading)`（`leading=NULL` 解除）
  - `UICornerstone_MenuItemSetLeadingGap(instance, item, gap)`
- 同时为 `MenuItem` 补齐通用属性：
  - `item-leading-control`（Ptr，借用语义，`NULL` 解除）
  - `item-leading-gap`（Float，>=0，默认 6）
- **专用 ABI 与通用属性共用同一校验/挂载实现**（V2 修订，B1/B2）：
  - `MenuItem::trySetLeadingControl(...)` 是唯一入口；
  - 属性路径不能绕过实例归属、父挂载、自身/祖先环、separator 校验；
  - 失败返回 bool 并输出一次 `Platform::Log`（原因可见）。
- **不新增** `UICornerstone_ContextMenuSetItemLeadingControl(menu,index,leading)`：`ContextMenuAddItemEx` 已返回 `MenuItem` 句柄，索引会引入 separator/空 caption/后续插入删除的口径漂移，且 MenuBar 无法复用。
- **v3 原子性**：attach 失败时恢复旧槽并重新 attach；`detachFrom` 任何路径都复位 `m_attached`。
- **v3 返回值一致性**：`MenuPanel::setPtrProperty/setFloatProperty` 直接返回 MenuItem 的结果，失败不 recalc；`UICornerstone_SetPtr` 对 `item-leading-control` 先校验 value 归属。
- **v3 消歧**：借用重载改名为 `trySetBorrowedLeadingControl(Control*, UIContext*)`，避免 `nullptr` 在 shared_ptr/raw 重载间歧义。
- 不修改 JSON/schema：声明式 `context-menu.items[].leadingControl/leadingGap` 已于 CR20261121001 支持；本 CR 只补运行期能力。

## 2. 现状分析（源码证据）

| 项 | 现状 | 依据 |
|---|---|---|
| 声明式 ContextMenu 槽 | 已支持 items `leadingControl`/`leadingGap`，预览/导出可见 | `src/LayoutParser.cpp` `parseContextMenu`；CR20261121001 已交付 |
| ContextMenu 运行期条目 | `ContextMenuAddItemEx` 创建 `MenuItem` 并返回句柄，句柄在 MenuPanel 存活期有效 | `src/UICornerstoneAPI.cpp:2432-2443` |
| ContextMenu 内部面板 | `ContextMenu` 持有 `m_menuPanel`；C++ `getMenuPanel()` 存在，但 **C ABI 不暴露**该句柄，设计器 SDK 只能走 C ABI | `src/ContextMenu.cpp:25`、`include/ContextMenu.h:38` |
| MenuBar 槽路径 | `MenuPanel` 支持 `item-id` + `item-leading-control` 通用属性，设计器已用 | `src/Menu.cpp:918-943`、`CanvasPane.cpp:3390` |
| MenuItem 槽实现 | `LeadingControlSlot` 已实现挂载/布局/命中；`MenuItem::setLeadingControl` 可用但无返回值/无校验 | `src/Menu.cpp:302-308`、`include/Menu.h:70-75` |
| MenuItem 属性缺口 | **无** `setPtrProperty/getPtrProperty`；`setFloatProperty` 无 leading gap 分支，**无** `getFloatProperty` | `include/Menu.h:100-108`、`src/Menu.cpp:1851-1884` |
| 实例归属检查 | `instanceHoldsControl` 为 `UICornerstoneAPI.cpp` 文件内静态函数，Menu 属性层不可复用 | `src/UICornerstoneAPI.cpp:132-156` |
| 尺寸重算 | `MenuPanel::recalculateSize` 按 leading 槽/最大 gap 调整面板宽高；ContextMenu 经 `onSizeChanged` 同步外框 | `src/Menu.cpp:504-530`、`src/ContextMenu.cpp:47-56` |
| 槽摘除清理 | `LeadingControlSlot::detachFrom` 只 `removeControl`，**未清 focus，也未置 parent=nullptr** | `src/LeadingControlSlot.cpp:64-68`、`src/ControlBase.cpp:661-664` |
| 焦点子树 | 焦点在槽的子控件时，`m_control->setFocused(false)` 不足以清 FocusManager | `include/FocusManager.h:25`、`src/FocusManager.cpp:77-82` |
| Gap 默认值 | `LeadingControlSlot` 默认 6；`MenuItem::getLeadingGap()` 无槽时返回 8；menu 文档写 8，declarative 文档写 6 | `include/LeadingControlSlot.h:83`、`include/Menu.h:75`、`docs/controls/menu.html:80`、`docs/appendix/declarative-syntax.html:295` |
| 命中/点击 | `MenuItem::handleEvent` 命中 leading 时先转 `ControlImpl::handleEvent`，不触发 item onClick/关链 | `src/Menu.cpp:240-260` |
| LeadingControlSlot 使用面 | 当前仅 `MenuItem` 使用 attach/detach；TreeView 只用 static `verticalFactor` | `grep LeadingControlSlot`；`TreeView.cpp:493` |

## 3. 需求与验收

### 3.1 功能需求

1. 运行期给 `ContextMenu` 条目挂载任意控件作为 `leadingControl`。
2. 支持替换（旧槽摘树、清 focus/capture）与 `NULL` 解除。
3. 挂载/替换/解除后重算菜单面板尺寸；ContextMenu 外框同步。
4. 命中槽时事件派发给槽控件；不触发 item onClick、不关闭菜单。
5. 与 MenuBar 条目、声明式 ContextMenu 行为一致；MenuBar 既有 `MenuPanel` 属性路径不回归。
6. 借用的槽控件生命周期由调用方保证；菜单/条目销毁后不得留下悬垂 parent 指针。
7. 专用 ABI 与通用属性返回一致结果；失败有可诊断日志。

### 3.2 非目标

- 不新增 ContextMenu 索引级 ABI（理由见 §4）。
- 不改变声明式 JSON/schema、不改 LayoutParser 语义。
- 不处理 CR20261126002（Tab/Status `leadingInteractive`）。
- 不引入槽控件自动所有权/引用计数；仍为 CABI 借用语义。
- 不改变 MenuPanel 既有 max-gap 计算语义（仅补文档/测试，见 §6.5）。

## 4. 方案比较

| 方案 | 形态 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | `ContextMenuSetItemLeadingControl(menu,index,leading)` | 设计器已有 item 序号，调用直观 | index 是否含 separator、空 caption 跳过、后续插入/删除都会漂移；无法复用到 MenuBar；需要另外维护索引校验 | **不采用** |
| B | `MenuItemSetLeadingControl(item,leading)` | 直接使用 `ContextMenuAddItemEx`/`CreateMenuItem` 句柄；无索引口径；MenuBar 也可用；实现最小 | 需要新增 C ABI（+ gap） | **采用** |
| C | `MenuItem` 实现 `item-leading-control` / `item-leading-gap` 通用属性 | 复用 `SetPtr/GetPtr/SetFloat` 与 Binding；与 MenuPanel 属性路径一致；有读回 | 单靠属性入口对 C 调用方不够显式 | **作为 B 的通用层一并实现** |
| D | 只做属性，不新增专用 ABI | 零新增导出 | 与 CR 的“运行期 C ABI”预期不一致；可发现性差 | 不单独采用 |

**决策**：B + C，且共用 §5.2.1 的 `trySetLeadingControl` 校验/挂载实现。专用 ABI 提供明确入口；属性层关闭 MenuItem 属性缺口，并保证 `GetPtr/GetFloat`、Binding、MenuPanel 复用同一语义。

## 5. API 设计

### 5.1 C ABI

放在 `include/UICornerstoneAPI.h` 的 MenuItem 区（`MenuItemSetSubMenu` 附近）：

```c
/* CR20261126001：MenuItem 前置槽运行期挂载/解除（借用语义）。
 * item：ContextMenuAddItemEx / CreateMenuItem / MenuPanel 中的 MenuItem 句柄；
 * leadingControl：任意控件句柄；NULL = 解除；调用方保证生命周期。
 * 返回 1=成功，0=实例/句柄非法、item 不是 MenuItem、item 为 separator、
 *       leading 已被其他父挂载、或 leading 是 item 自身/祖先（防环）。 */
UICORNERSTONE_API int UICornerstone_MenuItemSetLeadingControl(
    UIInstance instance, UIControlHandle item, UIControlHandle leadingControl);

/* CR20261126001：MenuItem 前置槽与文本间距（局部 px，>=0；默认 6）。
 * 返回 1=成功，0=实例/句柄非法、item 不是 MenuItem、item 为 separator、
 *       或 gap 非法（负数/NaN/Inf）。 */
UICORNERSTONE_API int UICornerstone_MenuItemSetLeadingGap(
    UIInstance instance, UIControlHandle item, float gap);
```

- **不新增** `GetLeadingControl`：通用 `UICornerstone_GetPtr(item, "item-leading-control")` 可读回；`GetFloat` 同理。
- `leadingControl` 必须属于同一实例。新 ABI 使用 `UIContext::ownsControl`（由现有 `instanceHoldsControl` 等价提升）做**无断言**所有权检查；非法/跨实例句柄返回 0，不触发 Debug 断言。
- `NULL` 解除是幂等的：当前无槽也返回 1。
- `separator` 条目不允许挂槽（标准菜单语义）；`SubMenu` 条目允许。
- `gap` 可先于槽设置；槽挂载后使用该值。
- C ABI 的 `item` 校验也使用 `ownsControl`；`dynamic_cast<MenuItem*>` 失败返回 0。
- **B1-R1**：`UICornerstone_SetPtr(instance, ctl, "item-leading-control", value)` 在分发前先做 value 实例校验：`value != NULL && !instance->ownsControl((Control*)value)` → 返回 0。这样即使 MenuItem 尚无 context（未挂面板），C ABI 属性路径也不能接受其他实例裸指针。C++ 直接 `MenuItem::setPtrProperty` 在 context 为空时作为受信路径，文档注明。

### 5.2 通用属性

`MenuItem` 新增/补齐：

| 属性键 | 常量 | 通道 | 语义 |
|---|---|---|---|
| `item-leading-control` | 复用 `kTreeItemLeadingControl` | `SetPtr/GetPtr` | 借用；`NULL` 解除；getter 返回裸指针 |
| `item-leading-gap` | 复用 `kTreeItemLeadingGap` | `SetFloat/GetFloat` | >=0；默认 6；无槽时也可设置 |

- `setPtrProperty` 使用 no-op deleter 包装，然后调用 `trySetBorrowedLeadingControl(raw, getContext())`；**不直接** `setLeadingControl`；
- `getPtrProperty` 返回 `getLeadingControl().get()`，无槽返回 0；
- `setFloatProperty` 增加 gap 分支，调用 `trySetLeadingGap`；`getFloatProperty` 返回 `getLeadingGap()`；
- `MenuPanel::setPtrProperty` 改为 `return item->setPtrProperty(kTreeItemLeadingControl, value);`，**不再自行包 shared_ptr、不再无条件 recalc**；item 成功时内部 notify，失败返回 0/不 recalc；
- `MenuPanel::setFloatProperty` 的 gap 分支改为 `return item->setFloatProperty(kTreeItemLeadingGap, value);`；负值/NaN/Inf 由 MenuItem 返回 0，面板同步返回 0（B1-R2）；
- 不新增 `PropertyNames.h` 常量，避免 Menu/Tree 双份键漂移。

### 5.2.1 统一校验/挂载入口（B1/B2）

`MenuItem` 新增（`include/Menu.h`）：

```cpp
// 统一入口：返回 false 表示失败且旧槽保持原状
bool trySetLeadingControl(const std::shared_ptr<Control>& ctl, UIContext* instanceOrNull = nullptr);
bool trySetBorrowedLeadingControl(Control* raw, UIContext* instanceOrNull);   // 借用：包 no-op deleter
bool trySetLeadingGap(float gap);

// 兼容旧调用：内部调用 try...；失败记录日志，旧槽不动
void setLeadingControl(const std::shared_ptr<Control>& ctl);
void setLeadingGap(float gap);
```

私有实现：

```cpp
bool MenuItem::trySetLeadingGap(float gap) {
    if (!std::isfinite(gap) || gap < 0.0f) return fail("invalid gap");
    if (m_type == MenuItemType::Separator) return fail("separator item");
    ensureLeading();                 // B6-R1：无槽时新建 leading，即使 gap==6 也必须 notify
    leading->setGap(gap);
    notifyOwnerPanelSize();
    return true;
}

bool MenuItem::trySetBorrowedLeadingControl(Control* raw, UIContext* instanceOrNull) {
    auto ctl = raw ? shared_ptr<Control>(raw, [](Control*) {}) : shared_ptr<Control>();
    return applyLeadingControl(ctl, instanceOrNull);
}

bool MenuItem::applyLeadingControl(const std::shared_ptr<Control>& ctl,
                                   UIContext* instanceOrNull) {
    Control* raw = ctl.get();
    if (raw) {
        if (!ControlImpl::isLive(raw))                 return fail("not live");
        if (m_type == MenuItemType::Separator)         return fail("separator item");
        for (Control* p = this; p; p = p->getParent())
            if (p == raw)                               return fail("cycle/self");
        if (raw->getParent() && raw->getParent() != this)
            return fail("leading already parented elsewhere");
        if (instanceOrNull && !instanceOrNull->ownsControl(raw))
            return fail("leading belongs to another instance");
        if (leading && leading->getControl().get() == raw && leading->isAttached())
            return true;                                // 已挂载幂等
    }

    // B2-R1：保存旧槽，detach 后 attach 失败可回滚
    auto oldCtl = leading ? leading->getControl() : shared_ptr<Control>();
    bool oldAttached = leading && leading->isAttached();
    if (leading) leading->detachFrom(this);   // 任何路径复位 m_attached=false

    if (raw) {
        ensureLeading();
        leading->setControl(ctl);
        if (!leading->attachTo(this)) {
            // attach 前置条件已校验，正常不可达；仍按 B2-R1 回滚
            leading->setControl(oldCtl);
            if (oldCtl && oldAttached && !leading->attachTo(this))
                return fail("attach failed and rollback failed");
            return fail("attach failed");
        }
    } else if (leading) {
        leading->setControl(nullptr);
    }
    notifyOwnerPanelSize();
    return true;
}
```

- `UIContext::ownsControl(const Control* target) const`：由 `UICornerstoneAPI.cpp` 现有 `instanceHoldsControl`/`treeContains` 等价迁移；覆盖 bench、popupPool、menuPool、detachedControls、handleControls。
- **实例校验分层**：
  - C ABI：`instance->ownsControl(raw)`；
  - 属性：`getContext() ? getContext()->ownsControl(raw) : true`（无 context 时跳过，结构校验仍执行）；
  - Parser：`trySetLeadingControl(lc, nullptr)`，跳过实例校验（parse 阶段 context 可能未就绪），结构校验仍执行；
  - 所有失败统一 `Platform::Log("[MenuItem] leadingControl rejected: %s", reason)` 一次，返回 false。
- **所有权区分**：
  - `trySetLeadingControl(shared_ptr, ...)` 由宿主持有 shared_ptr（Parser 路径）；
  - `trySetBorrowedLeadingControl(Control*, ...)` 包 no-op deleter（CABI/属性借用路径）；
  - 两者进入同一 `applyLeadingControl`，不会把借用指针误析构。

### 5.3 C++ Binding

`binding/include/UICornerstone.h` MenuItem 区新增：

```cpp
bool MenuItemSetLeadingControl(Control& item, Control* leadingControl); // nullptr = 解除
bool MenuItemSetLeadingGap(Control& item, float gap);
```

`binding/src/UICornerstone.cpp` 直接调 C ABI；`DynamicApi.h/.cpp` 增加两个函数指针解析。旧 DLL 缺失导出时返回 false。

`Control::SetPtr/GetPtr/SetFloat/GetFloat` 仍可用；Binding 文档同时给出两种写法。

### 5.4 句柄与索引口径

- `ContextMenuAddItemEx` 返回的 `MenuItem` 句柄由内部 `MenuPanel` 持有；在菜单面板存活期间有效。
- `MenuItemSetSubMenu` / `MenuPanelRemoveItem` 的既有句柄失效规则不变。
- 本 CR 不引入 index；separator 口径问题自然消失。
- 若设计器仍希望索引入口，建议另立 CR，并明确“index 含 separator、与 `MenuPanel::getItems()` 同序”，不在本 CR 混合。

## 6. 行为与生命周期

### 6.1 挂载/替换/解除

统一走 §5.2.1 的 `trySetLeadingControl`：

```
1. 校验新槽（live/separator/环/父挂载/实例）
2. 已挂载同一指针 → 直接成功（不 detach/不重复 addControl）
3. 保存旧槽指针/attached 状态（B2-R1 回滚用）
4. 校验通过后才 detach 旧槽：
   - LeadingControlSlot::detachFrom(item)
       - 仅当 old->getParent()==item 时 removeControl + setParent(nullptr)
       - 任何路径都复位 m_attached=false（含 parent 空/父不匹配）
       - 清槽子树焦点（B3）；destroying 时跳过焦点回调（B3-R1）
       - removeControl 清 direct mouse capture
5. attach 新槽（attachTo 返回 bool；拒绝 parent != nullptr && != item）
6. attach 失败：恢复 oldCtl，oldAttached 时重新 attach；旧槽保持原状，返回 false + 日志
7. 成功：notifyOwnerPanelSize() → MenuPanel::recalculateSize()
```

- `leading` 若已挂在**同一 item**：仅当 `isAttached()` 才幂等成功；已 detach（parent 为空）时重新挂载。
- `leading` 若已挂在其他父：返回 0，由调用方先解绑；不静默 reparent。
- `leading` 为 item 自身或 item 的祖先：返回 0（防环）。
- `NULL`：若当前有槽则 detach + clear；无槽返回成功。

`LeadingControlSlot::detachFrom` 状态机（B2-R1a 强制）：

```cpp
void detachFrom(Control* host) {
    if (!m_control) { m_attached = false; return; }
    // B2-R1a：以 parent 为唯一摘除判据；m_attached 只是缓存/校验标志
    if (host && m_control->getParent() == host) {
        clearFocusSubtreeIfNeeded(host);   // destroying 时跳过
        host->removeControl(m_control);
        m_control->setParent(nullptr);
    }
    m_attached = false;   // parent 为空 / parent != host / m_control 为空 也必须复位
}
```

`attachTo` 对应语义：

```cpp
bool attachTo(Control* host) {
    if (!m_control || !host) return false;
    if (m_control->getParent() == host) { m_attached = true; return true; }  // 脏状态修复：不重复 addControl
    if (m_control->getParent() != nullptr) return false;                     // 已挂其他父
    host->addControl(m_control);
    m_attached = true;
    return true;
}
```

### 6.2 尺寸重算

- `trySetLeadingControl` / `trySetLeadingGap` 成功后：
  - 若 `getParent()` 为 `MenuPanel*`，调用 `recalculateSize()`；
  - `MenuPanel` 的 `onSizeChanged` 回调（ContextMenu）同步外框；
  - MenuBar 面板在下次打开/布局时使用新尺寸；已展开面板也因 `recalculateSize` 更新。
- `MenuItemSetLeadingControl` 不强制调用 `ContextMenuSyncSize`；C ABI 同步即可。调用 `SyncSize` 仍返回 1，幂等。

### 6.3 绘制、命中、点击

- `MenuItem::draw` 已有 `LeadingControlSlot::layout` 计算槽 rect，无需改绘制；
- `MenuItem::handleEvent` 命中 leading 时先 `ControlImpl::handleEvent`，不触发 item onClick/不关链（现有语义，CR21001 已测）；
- 槽控件挂树后支持 hover/pressed/键盘/焦点；MenuBar/ContextMenu 共用 `MenuItem`，行为一致。

### 6.4 销毁与焦点（B3）

- `MenuItem::~MenuItem` 调整现有 `= default` 定义：调用 `leading->detachFrom(this)`；`detachFrom` 清 focus/capture 并把外部控件 `setParent(nullptr)`。
- `LeadingControlSlot::detachFrom` 焦点处理：
  - 若 `ctx->destroying == true`（B3-R1），**跳过 FocusManager/clearFocus/setFocused**，只 removeControl + setParent(nullptr) + 清 capture，避免析构期触发 onFocusLost 回调；
  - 否则若 `ctx->focusManager` 当前焦点位于槽子树（从 current 沿 parent 上溯到槽），`clearFocus()`，再 `m_control->setFocused(false)`；
  - 菜单是瞬态浮层，采用**清除焦点**（不转移到菜单项/宿主）；调用方仍应在销毁前主动解除。
- 若焦点在槽的**子控件**，上述子树检查可覆盖；测试 T18 覆盖。
- 菜单/面板销毁后，借用槽仍归调用方所有，不析构；其 parent 为空，无悬垂指针。

### 6.5 Gap 默认值与 maxGap（B6）

- 统一为 `LeadingControlSlot` 默认 **6px**；`MenuItem::getLeadingGap()` 无槽时返回 6（修正当前 8）；
- `docs/controls/menu.html` 的默认值 8 改为 6；declarative 文档已是 6；
- `MenuPanel::recalculateSize` 现有逻辑：任何存在 `leading` 的 item（即使无 control）都参与 `maxGap`；仅当面板内有槽时才把 maxGap 计入宽度；
- **本 CR 保持该 maxGap 语义不变**：无槽 item 的 gap 不产生该行槽/文字偏移，但可能影响有其他槽 item 的面板宽度；文档补注记，测试 T19 覆盖；
- **B6-R1**：`trySetLeadingGap` 在 `leading==nullptr` 时新建默认槽后必须 notify（即使 gap==6），否则 maxGap 可能从旧值变为 6 而面板未重算；测试 T19 覆盖 gap=6 分支；
- 若后续希望“仅 hasControl 的 gap 参与 maxGap”，另立 CR。

## 7. 兼容性与影响

| 项 | 影响 |
|---|---|
| 声明式 JSON/schema | 无变更；`context-menu.items[].leadingControl/leadingGap` 已存在 |
| 既有 MenuPanel 属性路径 | 保留；内部改走 MenuItem 属性，语义不变 |
| MenuBar | 既有行为不变；新增 MenuItem 句柄路径可用 |
| LeadingControlSlot 使用面 | **当前仅 MenuItem 使用 attach/detach**（TreeView 只用 static `verticalFactor`）；Tree/List/Tab/Status 各自 detach helper 不受本变更影响 |
| C ABI | 新增 2 个导出；无结构体/既有签名变化；旧客户端不受影响。`UICornerstone_SetPtr("item-leading-control")` 增加 value 同实例校验，影响 TreeView/MenuPanel/MenuItem 三处；TreeView 已挂父行为按现状保留（P2 回归） |
| C++ Binding | 新增 2 个方法；旧 DLL 缺导出时返回 false |
| C++ 内部 API | `UIContext::ownsControl` 新增；`MenuItem` 新增 try/属性 override；DLL/Binding 需同批构建 |
| 结构体/ABI | `MenuItem` 新增属性 override 改变虚表；项目既有“同批重编译”约定 |
| 线程 | 与现有 UI API 一致：主线程调用 |

## 8. 测试计划

新增 `test/test_cr_menu_item_leading.cpp`（可视化 + C ABI/属性断言，`auto=5`；三后端）：

| # | 用例 | 断言 |
|---|---|---|
| T1 | `ContextMenuAddItemEx` 后 `MenuItemSetLeadingControl(item, checkbox)` | 返回 1；`GetPtr` 同指针；item 父为 MenuPanel |
| T2 | `MenuItemSetLeadingGap(item, 12)` | `GetFloat`=12；面板宽高增加/变化符合槽+gap |
| T3 | 替换为新槽 | 旧槽 parent=nullptr、无 focus/capture；新槽 parent=item |
| T4 | `leading=NULL` 解除 | 返回 1；`GetPtr`=0；面板尺寸恢复 |
| T5 | 点击槽 | item click 不触发、菜单不关闭；点击非槽区域仍走 item click（延迟回调需 flush） |
| T6 | `CreateMenuItem(type=Separator)` 挂槽 | 返回 0；不崩溃 |
| T7 | 非法句柄/空 item/外部实例/已挂父的 leading | 返回 0；不崩溃；无泄漏；Debug 不触发断言 |
| T8 | 销毁 ContextMenu 时槽仍挂载 | 借用控件仍存活、parent=nullptr；随后 DestroyControl 成功 |
| T9 | MenuBar 条目经 `CreateMenuItem` 挂槽 | 与 ContextMenu 行为一致；MenuPanel 属性路径回归 |
| T10 | 声明式 context-menu 载入后运行期替换 | parser 槽存在；运行期替换/解除可用 |
| T11 | 1.5× 宿主缩放 | 槽命中/尺寸/文字偏移与 CR21001 语义一致 |
| T12 | `ContextMenuSyncSize` / `GetMenuPanelRect` | 挂/换/解后尺寸同步；空菜单保持 |
| T13 | gap 默认 6；负数/NaN/Inf | 默认读回 6；非法值返回 0 且保留旧值 |
| T14 | 同一指针重复挂载 / detach 后恢复 | 重复返回 1、子项不重复；detach 后同指针可重新挂载 |
| T15 | SetPtr/GetPtr 与专用 ABI | 两条路径结果一致；SetPtr 不绕过校验（外部实例/已挂父返回 0） |
| T16 | CreateMenuItem 在 MenuPanelAddItem 前/后挂槽 | 两种顺序都成功；面板尺寸正确 |
| T17 | Parser 声明式槽运行期替换 | 通过 `getMenuPanel()->getItems()` 取 item；替换/解除后尺寸正确 |
| T18 | 焦点在槽子控件时 detach | FocusManager 不再指向被 detach 子树；无悬垂 |
| T19 | 无槽 item 设 gap + 另一 item 有槽 | 保持现有 maxGap 语义；面板宽度符合约定，不崩溃 |
| T20 | 借用槽 parent 守卫 | 已挂其他父返回 0；旧槽保持原状 |
| T21 | MenuPanel `SetFloat(item-leading-gap, 负数/NaN/Inf)` | 返回 0；有槽 item 的 gap 保持旧值；`SetPtr` 失败也不 recalc |
| T22 | destroying 期间 detach 槽 | 不触发 onFocusLost 回调；parent/capture 正常清理 |
| T23 | **dirty state**：`m_attached=false` 但 `parent==item` | 通过 `CR26001TestAccess` 访问 MenuItem slot，`detachFrom(nullptr)` 构造 dirty；替换新槽时旧槽被摘除、parent=nullptr；不产生悬垂子项 |
| T23b | attach 失败回滚（防御路径） | 校验后 attach 前置条件已闭合，公开 API 不可达；保留 save/rollback 代码审查，若后续注入测试则恢复 oldCtl + oldAttached |
| T24 | TreeView `SetPtr(item-leading-control)` 回归 | 同实例借用挂载保持；跨实例 value 返回 0；已挂父 value 行为按 TreeView 现状回归，不被 C ABI 预校验破坏 |
| T25 | rollback 焦点 | 回滚恢复结构与视觉，不保证恢复旧槽焦点；文档注明（P3） |

- **T23 可测性**：`MenuItem` 增加 `friend struct CR26001TestAccess;`（测试专用，不进入公开 API）；测试通过 `slot()->detachFrom(nullptr)` 构造 `m_attached=false + parent==item` 脏状态，验证 B2-R1a。若评审要求覆盖 attach 失败回滚，可在该 friend 下增加测试专用 hook，不进入 Release 行为。
- 既有回归：`test_contextmenu`、`test_cr_contextmenu_sync`、`test_cr_contextmenu_position`、`test_cr_contextmenu_dispatch`、`test_menu_cabi`、`test_cr_slot_controls`、`test_layout*`。
- `validate_layout --strict`：本 CR 无 schema 变更，仍全量 PASS。
- Debug/Release 各构建 0 错误；SDL3 全量回归（历史失败已清零）无新增。

## 9. 文档与交付计划

| 文件 | 更新 |
|---|---|
| `include/UICornerstoneAPI.h` | 两个导出声明 + 借用/生命周期注释 |
| `binding/include/UICornerstone.h` / `.cpp` | 两个 Binding 方法 |
| `binding/src/DynamicApi.h` / `.cpp` | 两个函数指针解析 |
| `docs/appendix/capi.html` | MenuItem 运行期槽行；`item-leading-control` value 必须同实例（TreeView/MenuPanel/MenuItem 通用） |
| `docs/appendix/binding.html` | Binding 方法行 |
| `docs/controls/contextmenu.html` | “运行期挂载槽”示例 + 借用说明 |
| `docs/controls/menu.html` | MenuItem 运行期路径；gap 默认 8→6；maxGap 注记 |
| `design/API_Mapping_Table.md` | 新增 CR 行；CABI/Binding/属性三列 |
| `README.md` | 新测试条目（三后端 X/X） |
| `design/guidelines/history.md` | 实施记录 |

- 无新增用户手册截图要求：现有 `contextmenu-slot.png` 已展示声明式槽视觉；运行期 API 用同一视觉，不单独造图。
- 交付：Release 构建 + `subModules/UICornerstone` 同步；设计器侧提交/指针更新由设计器会话负责。

## 10. 实施清单（评审通过后）

1. `include/Menu.h`：MenuItem 新增 `trySetLeadingControl`（shared_ptr）、`trySetBorrowedLeadingControl`（raw 借用，**改名消歧**）、`trySetLeadingGap`、`setPtrProperty/getPtrProperty`、`getFloatProperty`；补 `setFloatProperty` gap 分支；**调整已有 `~MenuItem()` 定义**（`Menu.h:39` 已有声明，`Menu.cpp:92` 为 `= default`）。
2. `src/Menu.cpp`：实现统一校验/挂载 + B2-R1 回滚；`setLeadingControl`/`setLeadingGap` 兼容 wrapper 调 try；析构 detach；`MenuPanel::setPtrProperty/getPtrProperty`、`setFloatProperty` gap 分支改走 MenuItem 并传播返回值。
3. `src/LayoutParser.cpp`：`populateMenuPanel`/`parseContextMenu` 的 item leading 改为 `trySetLeadingControl(lc, nullptr)`（跳过实例校验），失败 warning。
4. `include/LeadingControlSlot.h` / `src/LeadingControlSlot.cpp`：`attachTo` 返回 bool + 父守卫；`detachFrom` 仅 parent==host 时摘除/清 parent；新增 `isAttached()`；清槽子树焦点。
5. `include/UIContext.h` / `src/UIContext.cpp`：`ownsControl`（由 `instanceHoldsControl` 等价迁移）；`src/UICornerstoneAPI.cpp` 委托。
6. `include/UICornerstoneAPI.h` + `src/UICornerstoneAPI.cpp`：两个 C ABI、`MenuItem` 类型/实例校验、防环/父挂载校验；失败返回 0 并记录。
7. Binding 头/源/DynamicApi。
8. 新增测试 + CMake 注册；三后端跑通。
9. 文档/schema 检查（schema 不改）、API 映射、README、history。
10. Release 构建/同步；引擎项置 closed，等待设计器联调。

预估改动：~180 行引擎 + ~60 行 Binding + ~350 行测试/文档；无 JSON schema 变更。

## 11. 评审点闭环（B1~B6）

| 编号 | 评审意见 | v2 处理 |
|---|---|---|
| B1 | 统一校验入口/实例校验分层 | §5.2.1 `trySetLeadingControl` 唯一入口；`UIContext::ownsControl`；CABI/属性/parser 分层；失败日志 |
| B2 | 失败原子性/返回值/detach 守卫 | bool 返回；先校验后 detach；same+attached 幂等；`attachTo` bool；`detachFrom` parent 守卫 |
| B3 | 焦点子树 | `detachFrom` 检查 FocusManager current 是否在槽子树，清除焦点（菜单瞬态，不转移） |
| B4 | 文档/现有声明修正 | 调整已有析构定义；setFloatProperty 加 gap 分支、新增 getFloatProperty；影响表改为仅 MenuItem 使用 slot |
| B5 | 测试补充 | T6/T13/T14/T15/T16/T17/T18/T19/T20 覆盖 |
| B6 | gap/maxGap | 保持现有 maxGap 语义；menu 文档注记；T19 覆盖；B6-R1 新建 leading 必 notify |
| B2-R1 | attach 失败回滚 | 保存 oldCtl/oldAttached；attach 失败恢复并重新 attach；detachFrom 任何路径复位 m_attached |
| B1-R2 | MenuPanel 返回值传播 | setPtr/setFloat gap 直接返回 MenuItem 结果；失败不 recalc；T21 |
| B1-R1 | SetPtr value 实例校验 | `UICornerstone_SetPtr` 对 `item-leading-control` 先 `ownsControl(value)`；C++ 直连为受信路径 |
| B3-R1 | destroying 焦点 | detachFrom 在 `ctx->destroying` 时跳过 clearFocus/setFocused；T22 |
| B6-R1 | gap==6 新建槽 | `trySetLeadingGap` 新建 leading 后必 notify；T19 |
| B2-R2 | 重载歧义 | raw 借用重载改名 `trySetBorrowedLeadingControl` |
| B2-R1a | detach 以 parent 为判据 | `detachFrom` 删除 `m_attached` 条件；`attachTo` parent==host 直接置 true；T23 dirty state |
| P2 | TreeView 回归 | `UICornerstone_SetPtr` value 同实例校验对 TreeView 生效；补 T24 同实例/跨实例/已挂父；C ABI 文档注明 |
| P3 | rollback 焦点 | 回滚只保证结构/视觉，不恢复焦点；文档注明，T25 记录 |

## 12. CR 状态

- 设计器：open（画布直显其余 5 宿主已完成，ContextMenu 待 ABI）
- 引擎：closed（**v3.1 已实施并交付，2026-11-26**）
- 复核通过后按 §10 实施；未通过按意见修订再提交。

## 13. 实施记录（2026-11-26）

### 13.1 落地

- `UIContext::ownsControl`（由 `instanceHoldsControl` 等价迁移）覆盖 bench/popupPool/menuPool/detachedControls/handleControls；C ABI `UICornerstone_SetPtr` 对 `item-leading-control` 先校验 value 同实例。
- `LeadingControlSlot`：`attachTo` 返回 bool、parent==host 直接成功；`detachFrom` 以 parent 为唯一摘除判据、任何路径复位 `m_attached`；焦点清理独立于 parent，`ctx->destroying` 跳过。
- `MenuItem`：`trySetLeadingControl`（shared_ptr）、`trySetBorrowedLeadingControl`（raw 借用）、`trySetLeadingGap`；`item-leading-control`/`item-leading-gap` 属性；B2-R1 oldCtl/oldAttached 回滚；析构 detach；gap 默认 6。
- `MenuPanel`：`setPtrProperty` / `setFloatProperty` gap 分支传播 MenuItem 结果，失败不 recalc。
- C ABI：`UICornerstone_MenuItemSetLeadingControl` / `MenuItemSetLeadingGap`；
  Binding：`MenuItemSetLeadingControl` / `MenuItemSetLeadingGap` + DynamicApi。
- Parser：menu item leading 改走 `trySetLeadingControl(..., nullptr)`，失败 warning。
- 测试：`test/test_cr_menu_item_leading.cpp`（71 项）；`test_menu_cabi` gap 默认 6 更新。
- 文档：capi/binding/menu/contextmenu/API 映射/README/history。

### 13.2 验证

- `test_cr_menu_item_leading`：SDL3 / SFML / raylib **71/71**
- `test_contextmenu` 19/19；`test_menu_cabi` PASSED；SDL3 全量回归全部通过（历史失败已清零）
- `validate_layout --strict`：PASS（schema 无变更）
- B2-R1a dirty state（`m_attached=false + parent==item`）与 P2 dirty focus 测试通过
- T23b attach 失败在公开 API 不可达，保留防御回滚；T25 注记回滚不恢复焦点

### 13.3 交付

- Release DLL SHA256：`afdbd7f2f447e1a7e6ea23b72a40e64a1ed6fad4755a804ee7c216b4681942eb`
- 已同步 `subModules/UICornerstone`；设计器侧子模块提交/指针更新仍由设计器会话完成
- 引擎项 closed；设计器 open（等待 Release 接入 ContextMenu 画布直显）
