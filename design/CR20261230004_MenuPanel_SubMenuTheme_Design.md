# CR20261230004 设计：MenuPanel 子菜单递归继承与主题遍历

> 状态：**设计 v1.6（2026-12-31；设计器评审通过（无阻塞；待确认项已接受），按跨文档统一要求补充共享 ThemeRuntime 实现口径与批次 PropertyNames 805；设计器评审后第 3 轮独立文档检视通过（无问题）；设计器快速确认复核通过（无阻塞）；用户批准实施；2027-01-01 引擎完成实施/测试/文档/schema/发布/子模块同步；独立代码检视第 3 轮通过（无问题）；设计器代码检视发现 CR20261230002 B1（ListView 滚轮范围）已修复并补回归测试（embedded 77/77、menu 38/38），非阻塞建议已处置；第 4 轮独立代码检视通过（无阻塞），2 项文档措辞/编号建议已修正；第 5 轮独立代码检视通过（无问题）；引擎项 closed；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过），设计器项 closed）**
> 需求基线：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261230004（2026-12-30）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261230004
> 类型：bug（MenuPanel 子菜单未继承主题/颜色，菜单项快捷键/箭头色固定常量；不改 C ABI/Binding/PropertyNames/JSON schema 形态；本批与 CR30001/CR30002 合并后 PropertyNames 最终 805，本 CR 不改键）
> 约束：仅修改引擎仓库 `src/Menu.cpp`、`include/Menu.h`（仅私有辅助/访问器，不改公共 API 签名；必要的 `ThemeStyle.cpp`/`UIContext` 内部共享能力）、`src/ContextMenu.cpp`/`include/ContextMenu.h`（仅私有主题缓存戳字段/私有辅助及既有虚接口覆写声明，不改公共 API 签名）、相关测试/布局/截图/文档/release；设计器仓库严格只读；未经明确指示不 `git add/commit/push`。

## 1. 背景与需求要点

### 1.1 设计器现象

设计器亮色主题验收：主菜单/最近文件二级子菜单弹出时，主菜单面板为亮色而子菜单（`最近文件` 动态面板）仍为深色默认背景/文字；ContextMenu/MenuBar 嵌套子菜单在项目预览同样受影响。设计器临时兜底 `styleRecentMenuPanel` 显式套用设计器调色板并随主题刷新；项目预览/LayoutParser 嵌套子菜单仍暗色。

### 1.2 CR 需求要点

1. `MenuPanel` 颜色属性（背景/边框/文字/hover/disabled/item 级）变更时递归传播到子菜单面板（含 `m_items[].m_subMenu`）；`MenuBar` 状态/字体/缩放/主题传播覆盖嵌套子菜单；
2. 主题应用（`applyThemeAllRoots`/`applyControl`）覆盖 MenuPanel 的 `m_items` 与子菜单/菜单项（或弹出打开时对链上子菜单套用当前主题），使 `menu-panel`/`menu-panel:hover` 等规则对子菜单及菜单项生效；菜单项快捷键/箭头色支持随主题/面板文字色派生或可配；
3. 补引擎测试/像素探针：亮色主题下打开 MenuBar 顶层菜单并悬停展开子菜单、ContextMenu 子菜单、主题运行时切换后已缓存子菜单，背景/边框/文字/hover/快捷键均亮色可读；暗色不回归；菜单尺寸/命中/事件不回归；
4. 验收：主菜单与子菜单在亮/暗主题下同套样式，无暗色子菜单残留；设计器同步后可移除 `styleRecentMenuPanel` 显式兜底。

## 2. 现状与根因（只读源码核对）

| 位置 | 现状 | 问题 |
|---|---|---|
| `include/Menu.h` `MenuPanel::m_items`、`MenuPanel::m_openSubMenu`；`MenuItem::m_subMenu` | 菜单项由 `addItem` 挂入 `m_items`，**不在 `m_children`**；子菜单面板通过 `MenuItem::setSubMenu` 持有、`setParent(item)` | `ControlImpl::getChildren()` 不含 items/子菜单；`ThemeRuntime` 全部遍历（`clearThemeShadowStates`/`applySet`/`inheritPass`/`clearOverrides`/`evaluateConditions` 容器扫描）都只走 `getChildren()`，菜单项/子菜单/子菜单项完全不可达 |
| `src/Menu.cpp:1348-1375` `MenuBar::applyStateToPanel`、`1619-1650` `MenuBar::setColorProperty`、`1570-1608` 状态/字体/字号/阴影 setter | 只对 `m_entries[].panel` 顶层面板传播（`MenuBar` 的面板亦不在 `m_children`，靠显式循环） | 顶层 `MenuPanel` 的 `setColorProperty`/setFontName/setFontSize/setItemHeightRatio 只改当前面板，不递归 `m_items[].m_subMenu`；嵌套子菜单停默认暗色 |
| `src/Menu.cpp:446-465` `MenuPanel::setContext`、`471-490` `refreshScaleWith`、`1276-1295` `MenuBar::refreshScaleWith` | context/缩放已手动递归 `m_items`/`m_subMenu`/`m_openSubMenu` | 仅 context/缩放覆盖，颜色/字体/行高比/阴影/主题未覆盖 |
| `src/Menu.cpp:829-875` `MenuPanel::setColorProperty` | 只更新当前面板 `m_bgColor/m_hoverColor/m_textColor/...` 或当前 `m_itemTargetId` 对应项；不遍历子菜单 | 父面板亮色时子面板保持 `MenuColors::PANEL_BG(37,37,38)`/`ITEM_TEXT(204,204,204)`/`ITEM_HOVER_BG(9,71,113)` 等默认常量 |
| `src/Menu.cpp:124-132` `MenuItem::setSubMenu`、`MenuPanel::addItem` | `setSubMenu` 只设 `m_subMenu`、`setParent(this)`、`setContext(getContext())`；`addItem` 只设父/字体/context/owner | 在主题已经应用后动态创建并挂接的子菜单无样式继承、无主题应用；LayoutParser 在解析期递归创建子面板（`LayoutParser.cpp:2386-2388`）后仅靠后续 `applyThemeAllRoots`——因遍历不可达而不生效 |
| `src/UICornerstoneAPI.cpp:2311-2415` `CreateMenuPanel`/`MenuItemSetSubMenu` 等 | `menuPoolTake` 把面板从 `menuPool` 取走归 `MenuItem` 持有 | 动态子菜单脱离 `menuPool`、又不挂 BENCH/popup 池，主题根遍历完全不可达（设计器最近文件菜单场景） |
| `src/UICornerstoneAPI.cpp:1828-1864` `applyThemeAllRoots` | 遍历 bench + popupPool + layoutPopupPool + layoutRootPool + menuPool 调 `applyAll` | 即使 MenuBar 在 bench/menuPool，`applyAll` 的 `getChildren()` 走不到 entry 面板（MenuBar 的 m_entries 非 children）与菜单项/子菜单（注：MenuBar entry 面板打开时临时挂 BENCH，关闭后回父链但不在 children）——需主题遍历辅助显式覆盖 MenuBar entries + MenuPanel items/submenus |
| `src/Menu.cpp:133-246` `MenuItem::draw` | 快捷键固定 `MenuColors::SHORTCUT_TEXT(133,133,133)`；子菜单箭头固定 `MenuColors::ARROW_COLOR(204,204,204)`；勾选标记固定 `MenuColors::ITEM_TEXT`；标题用面板/item 文本色 | 亮色主题下快捷键/箭头/勾选仍按默认暗色常量，可能与浅底对比不足；不一致于面板文字/hover/disabled 状态 |
| `src/Menu.cpp:16-36` `MenuColors`（定义在 Menu.cpp，非 include/Menu.h） | `SHORTCUT_TEXT`/`ARROW_COLOR` 等为固定常量；`MenuPanel` 无对应可配属性键 | 需按面板/主题文本色派生（不改 schema/不新增键） |

根因：Menu 的父子关系采用“逻辑列表（`m_items`/`m_subMenu`）”而非 `ControlImpl::m_children`，主题遍历与面板递归属性传播均只覆盖后端/顶层，未覆盖逻辑菜单树；动态子菜单的挂接时点也未做样式继承/主题应用；菜单项次要颜色仍是固定常量。

## 3. 目标与非目标

### 3.1 目标

- 主题遍历（`ThemeRuntime` 全部递归点）覆盖：`MenuBar` 的 `m_entries[].panel`、`MenuPanel` 的 `m_items`（`MenuItem`）、`MenuItem::m_subMenu` 嵌套子菜单及其 items；主题 `menu-panel`/`menu-panel:hover`/`:disabled`、`menu-bar`、`menu-item`（若主题声明）对全部层级生效；`inheritPass` 字体/文本色沿菜单逻辑树继承；
- `MenuPanel` 的面板级视觉 setter 递归传播到所有后代子菜单：颜色（background/hover/disabled、border 及态、text 及态、text-shadow、shadow-color、box-shadow 颜色）、字体名/字号、行高比、文本阴影开关/偏移/半径/扩散、边框可见性、legacy/通用阴影字段；item 级颜色按目标 id 递归应用到后代同 id 项；`MenuBar` 现有传播（状态/字体/字号/行高比/阴影/颜色）通过 `MenuPanel` 递归自然覆盖所有嵌套子菜单；
- 子菜单挂接（`MenuItem::setSubMenu` / `MenuPanel::addItem` 且 item 已有 submenu）时继承父面板当前视觉样式，并在有当前主题时对子菜单子树应用主题（顺序：先主题、后父样式快照，使子菜单与父面板当前状态一致且 items 内嵌 leading 控件也主题化）；动态新建子菜单无需设计器显式兜底；
- `MenuItem::draw` 的快捷键/箭头/勾选标记颜色由当前项文本状态色（normal/hover/disabled）与面板背景派生，亮/暗主题下可读；不新增属性键/schema；
- 补结构/像素/主题切换测试与手册/截图；设计器可移除 `styleRecentMenuPanel` 兜底。

### 3.2 非目标

- 不改 Menu/ContextMenu/MenuBar 的公共 API 签名、C ABI 函数、Binding 接口、`PropertyNames` 键、schema 结构（不新增 shortcut/arrow 颜色键）；
- 不改变菜单尺寸测量、`recalculateSize` 行高/面板宽公式、点击/悬停/键盘导航/子菜单翻转钳制/ownerBar/watcher 生命周期语义（除颜色/字体继承外不改变布局结果）；
- 不改变 `MenuPanel` 颜色属性语义（item-id 定向仍按当前 panel 的 `m_itemTargetId` 解析；递归仅扩展到后代匹配项）；
- 不处理 CR20261230002 的滚动条/CR20261230003 的 ColorPicker 弹窗主题（共享 `applySubtree`/遍历辅助但不改其行为）。

## 4. 方案设计与关键决策

### 4.1 菜单感知的主题遍历辅助（`ThemeStyle.cpp` 内部，共享给 `applySubtree`）

在 `ThemeStyle.cpp` 匿名命名空间实现统一遍历函数（或 `ThemeRuntime` 内部方法）：

```cpp
// 统一“主题子节点”枚举：普通 children + MenuBar entries + MenuPanel items/submenus + MenuItem submenu
void forEachThemeChild(Control* c, const std::function<void(Control*)>& fn);
```

- 默认：对 `dynamic_cast<ControlImpl*>(c)` 遍历 `getChildren()`，并追加其拥有的/有效绑定的 `ContextMenu`（`impl->getContextMenu()` 非空则送 `fn(cm.get())`；覆盖控件级 `contextMenu` 属性在 `m_contextMenu` 中不挂树、以及 `context-menu-id` 弱绑定菜单；visited 去重避免与 layoutPopupPool 根重复）；
- 若 `MenuBar* mb = dynamic_cast<MenuBar*>(c)`：除 `getChildren()` 外，循环 `mb->getMenuPanel(i)`（i=0..直到返回 nullptr；`MenuBar.h` 现有 public `getMenuPanel(int)`）将每个非空 panel 送给 `fn`；
- 若 `MenuPanel* mp = dynamic_cast<MenuPanel*>(c)`：除 `getChildren()` 外，遍历 `mp->getItems()`（`Menu.h` 现有 public）对每个 item 送 `fn`，并若 `item->getSubMenu()` 非空再送 `fn`（递归进入子面板时由其自身 hook 再展开其 items/子菜单）；
- 若 `MenuItem* mi = dynamic_cast<MenuItem*>(c)`（**阻塞整改补充**）：除 `getChildren()` 外，若 `mi->getSubMenu()` 非空再送给 `fn`；覆盖 `menuPool` 中已 `setSubMenu` 但尚未 `addItem` 的游离 MenuItem（`UICornerstone_CreateMenuItem` 放入 `menuPool`（`UICornerstoneAPI.cpp:2322-2329`），`applyThemeAllRoots` 会对 `menuPool` 每个元素调用 `applyAll`，此前无 MenuItem 分支则其子菜单不可达）；递归下潜后子面板再由 MenuPanel 分支展开 items；
- 每个递归 walker（`clearThemeShadowStates`/`applySet`/`inheritPass`/`clearOverrides`/`evaluateConditions` 的 scanContainers）维护 `std::unordered_set<Control*> visited`，避免同一 panel 同时经 bench child 与 MenuBar entry/父子链重复应用或潜在环；遍历顺序保持“先 parent 自身，再 children（原顺序），再菜单逻辑子节点（entries/items/submenus 按声明顺序）”；`inheritPass` 对菜单项/子菜单以逻辑父（MenuPanel 的字体/文本传给 MenuItem，MenuItem 的继承上下文传给子 MenuPanel）作为 parent 上下文；`applyOne` 仍按 control type/id/classes 匹配规则，因此 `menu-panel` 规则会应用到每个子面板、`menu-bar` 到 MenuBar、`menu-item`（若有）到 items；`clearOverrides` 也能清到子菜单显式覆盖；`evaluateConditions` 容器扫描可识别子菜单内容器；
- **`ThemeRuntime::applyControl` 覆盖菜单逻辑树（阻塞整改补充）**：保持非菜单控件的原有单控件语义（`src/ThemeStyle.cpp:806-816` 不改普通行为）；当 `ctl` 为 `MenuBar`/`MenuPanel`/`MenuItem` 时，`applyControl(ctl, active)` 在应用 root 自身（clearThemeShadowStates + base/variant `applyOne` + `replayExplicit`）后，使用 `forEachThemeChild` 递归遍历并应用所有菜单逻辑后代（含 MenuItem/MenuPanel/子菜单及菜单项内 leading 等普通子节点），统一 visited 去重，每个节点按 `clearThemeShadowStates(node) + applyOne(node, base/variant) + replayExplicit(node)` 顺序执行；这样 `UICornerstone_SetString(classes/theme-role)` 触发的 `applyThemeControlInRoot → applyControl`（`UICornerstoneAPI.cpp:1866-1877,4351-4353`）对 MenuPanel/MenuBar/MenuItem 及其 items/子菜单同样生效，满足 CR“applyThemeAllRoots/applyControl 覆盖”；`applyControl` 对 `MenuBar` 也覆盖 `m_entries[].panel`；另 `applySubtree` 作为通用子树入口（CR30003/30002 共享）也使用同一遍历辅助；弹出打开时若需要额外兜底可由 `MenuItem::setSubMenu`/`addItem` 挂接路径已调用 `applySubtree` 覆盖；
- **跨 CR 共享 ThemeRuntime 统一实现（设计器评审非阻塞补充）**：`CR30002` 的 `applySubtree`/`isApplyingThemeRule`、`CR30003` 的 `applySubtree`/`setInternalExplicitColor`/`eraseExplicit`、`CR30004` 的菜单感知遍历 `forEachThemeChild` 必须在同一份 `src/ThemeStyle.cpp` 中合并实现，固定同一套函数签名/遍历语义；统一 `visited` 去重、`clearThemeShadowStates`、CSS 集合隔离（`m_cssFontName/m_cssFontSize/m_cssTextNormal`）、`applyOne`/`replayExplicit` 顺序与 `active` 条件处理，避免三份文档落地出不同遍历版本；测试以共享实现为准交叉覆盖（本 CR §6 + CR30002/30003 各自测试）。
- 由于 `MenuPanel` 的 `m_items`/`MenuItem` 不是 `m_children`，`inheritPass` 对 `MenuItem` 应用父面板文本色/字体时写入其基类 StateColor，但 `MenuItem::draw` 主要读取面板/item 显式色（见 §4.4），不依赖基类文本，故不会产生额外视觉副作用；未来 `menu-item` 主题规则可通过 `ControlImpl` 通用属性生效（当前 `MenuItem::draw` 不消费基类文本色，文档说明）。

### 4.2 `MenuPanel` 递归属性传播

新增私有辅助（`include/Menu.h` 私有函数/成员）：

- `template<typename Fn> void forEachDescendantPanel(Fn&& fn)` 或递归 `forEachChildPanel(const std::function<void(MenuPanel*)>&)`：遍历 `m_items` 中 `item->getSubMenu()`，对每个子面板先调用 `fn(subMenu)`，再由子面板递归自身（避免空/环；菜单树为树结构，仍可加 lightweight visited 防御异常构造）。
- 面板级样式属性传播清单：
  - **颜色**：`setColorProperty` 中 `kBackground`、`kStateHover`、`kStateDisabled`（及若后续 pressed 映射）、`kBorder`、`kBorderHover`、`kBorderDisabled`、`kText`、`kTextHover`、`kTextDisabled`、`kTextShadow`（及 `.hover/.pressed/.disabled` 若由 base 处理）、`kShadowColor`、`kBoxShadowColor` 及 box-shadow 状态颜色键（`parseBoxShadowStateKey` fi==0）——本地应用后递归调用每个子面板的 `setColorProperty(prop, color)`；`kBoxShadowColor*` 经 `ControlImpl::setColorProperty` 存储于基类后也递归；
  - **item 级颜色（定稿口径）**：`kItemText`、`kItemBackground`、`kItemHoverBackground`、`setStateColorProperty(kItemText)`：先按当前面板 `m_itemTargetId` 解析本地 item；**本地目标不存在直接返回 0 且不修改任何项**（保持既有返回语义）；本地目标存在并应用后，再通过私有递归 `applyItemColorByIdRecursive(prop, id, color/StateColor)` 遍历所有后代子面板，对 `getItemById(id)` 命中的后代项应用同色/StateColor；后代无匹配不影响返回值 1。文档说明 item id 通常全局唯一，递归匹配避免遗漏；
  - **StateColor 对象路径**：`setBackgroundStateColor`/`setBorderStateColor`/`setTextStateColor`/`setTextShadowStateColor` 本地赋值后对每个直接子面板调用同名方法（子面板内部再递归自身子级，每个面板按树边恰好处理一次，树无环不会无限）；`setTextStateColor` 递归设置子面板 text/hover/disabled；
  - **字体与度量**：`setFontSize(size)`、`setFontName(font)`、`setItemHeightRatio(ratio)` 改为**无论本地值是否已等于目标值，均遍历直接子面板调用同名 setter**（本地赋值/字体重建/重算尺寸在值变化时执行，值未变时跳过本地重算但仍下发子级）；这样即使子面板曾被单独改为不同字体/字号/行高比，父面板再次设置同一目标值也能将整棵子菜单链同步到父值；树无环不无限递归；`recalculateSize` 仅在各面板自身值实际变化或字体加载需要时执行，避免冗余；
  - **阴影/边框（定稿口径）**：override `MenuPanel::setBoolProperty`：`kShadow` 本地更新 `m_shadowEnabled` 后递归子面板 `setBoolProperty(kShadow,value)`；`kBorderVisible` 调用 `ControlImpl::setBoolProperty` 成功（或统一处理）后递归子面板同键；`setFloatProperty` 中 `kShadowOffsetX/Y`、`kShadowRadius`、`kShadowSpread`、`kBoxShadowOffsetX/Y`、`kBoxShadowRadius`、`kBoxShadowSpread` 以及 box-shadow 状态 float 键在本地/base 成功后递归子面板同键同值（带 `ControlImpl::parseBoxShadowStateKey` 识别）；`setLegacyShadowRadius/Color/Spread` 本地赋值后递归子面板同名调用（保留 explicitFlag）；
  - **`setColorProperty` 基类兜底**：`ControlImpl::setColorProperty` 成功（如 box-shadow state 字段）后同样递归面板级键；在函数末尾统一“若本地成功且 prop 非 item 级/非单控件无关键则递归”实现，避免列两遍；item 级分支单独递归同 id；不传播的键：`kItemText/kItemBackground/kItemHoverBackground` 本地递归逻辑外、以及不对子级生效的未知键。
  - **`setFloatProperty` 的 `kTreeItemLeadingGap`**：维持现有仅本地目标 item 语义（不递归；文档说明 item 定向属性仅作用于当前面板目标）。
  - 递归避免重复：`MenuPanel` 子面板 setter 继续递归自身子级，父只调用直接子面板自身；因菜单树 acyclic 不会无限；对 `m_openSubMenu` 不单独传播（它是某 item 的 `m_subMenu` 同一对象，避免重复）。
- `MenuBar` 现有传播（`applyStateToPanel`、`setColorProperty`、`setBackgroundStateColor`/`setBorderStateColor`/`setTextStateColor`/`setTextShadowStateColor`、`setFontSize/setFontName`（setEnumProperty）、`setItemHeightRatio`、`setFloatProperty` 阴影/box-shadow、`setBoolProperty(kShadow)`、`setLegacy...`）已全部作用于顶层 `entry.panel`，经 `MenuPanel` 递归覆盖嵌套子菜单，无需在 MenuBar 再写一份递归；核对 `MenuBar::setEnumProperty(kFont)` 循环 `entry.panel->setFontName(fn)` 即可递归；`MenuBar::applyStateToPanel` 调 `panel->setFontSize/setFontName/setItemHeightRatio`/shadow setters 均递归；`MenuBar` 的 `refreshScaleWith` 现有遍历顶层 panel，而 `MenuPanel::refreshScaleWith` 已递归 items/子菜单，覆盖嵌套；`MenuBar::setContext` 同理（`MenuPanel::setContext` 已递归 subMenu）。
- **MenuBar 同值仍下发子级（第 2 轮非阻塞整改）**：`MenuBar::setFontSize`、`setItemHeightRatio`、`setEnumProperty(kFont)` 当前在自身值等于目标值时提前 return（`src/Menu.cpp:1570-1589,1731-1748` 一带），若子面板曾被单独改字体/字号/行高比，MenuBar 再次设置相同目标值不会同步。设计改为：即使 MenuBar 自身值未变，仍对 `m_entries[].panel` 调用 `setFontName/setFontSize/setItemHeightRatio`（进而经 MenuPanel 同值下发整链），仅在本层值与布局需要时跳过自身字体重建/layoutEntries；补 MenuBar 与 MenuPanel 两侧同值重同步测试。

### 4.3 子菜单挂接（动态/解析期）样式继承与主题应用

- 新增 `MenuPanel::inheritStyleFromParentPanel(const MenuPanel* parent)`（私有，由 `MenuItem::setSubMenu`/`MenuPanel::addItem` 调用），定稿实现为**单次快照复制 + 递归整链 + 末尾统一刷新**：
  - 面板样式字段直接复制（同类实例可访问私有成员）：`m_bgColor`、`m_hoverColor`、`m_disabledBgColor`、`m_borderColor`、`m_hoverBorderColor`、`m_disabledBorderColor`、`m_textColor`、`m_hoverTextColor`、`m_disabledTextColor`、`m_textShadowColor`、`m_separatorColor`、`m_shadowEnabled`、`m_shadowOffset`、`m_shadowRadius`、`m_shadowSpread`、`m_shadowColor` 及 legacy explicit 标志；`setBorderVisible(parent->getBorderVisible())`；基类 box-shadow 字段（`m_boxShadowColor/OffsetX/OffsetY/Radius/Spread` 及 `*Set` 标志/状态）通过 `ControlImpl` 既有公开 setter（`setColorProperty/ setFloatProperty` 仅用于基类字段而子级递归已被本函数显式控制，避免重复递归：使用 `ControlImpl::setColorProperty`/`ControlImpl::setFloatProperty` 限定调用基类或直接 friend 复制）；不复制 `m_itemTargetId`（各面板独立）与 `m_items` 内容（子面板自带）；
  - 字体字段复制 `m_fontName`/`m_fontSize`/`m_heightRatio`（直接赋值/调用 `ControlImpl` 层 setter 将字体失效但暂不逐个重建）；然后**对每个已有直接子面板递归调用 `inheritStyleFromParentPanel(this)`**，保证已有更深子菜单整链一致；
  - 复制完成后当前面板执行 `m_font.reset(); if (m_isCreated) { ensureFont(); updateItemsFont(); } recalculateSize();`；子面板在各自递归调用末尾完成刷新，字体只重建一次，避免逐属性 setter 多次 recalc/font rebuild 与双重递归；
  - 挂接继承作为父样式快照基线写入（会覆盖子面板原有面板级样式，item 级样式不覆盖）；文档建议先挂接后定制或挂接后重设；独立 MenuPanel 不被父样式破坏（仅在挂接时执行）。
- 挂接时点：
  1. `MenuItem::setSubMenu(panel)`：设置 `m_subMenu`/`m_type`/`setParent(this)`/`setContext` 后，若父 `MenuPanel* parentPanel = dynamic_cast<MenuPanel*>(getParent())` 存在，调用 `panel->onAttachedToParentPanel(parentPanel)`（内部先按 §4.3 顺序：若 `parentPanel->getContext()` 有 themeRuntime 且 hasThemableData → `themeRuntime->applySubtree(panel.get())`；再 `panel->inheritStyleFromParentPanel(parentPanel)`；最后 `panel->ensureFont/updateItemsFont/recalculateSize` 或继承内部处理）；若 item 尚未挂入面板（`getParent()` 不是 MenuPanel，如 C API 先建 item、setSubMenu 再 AddItem），暂不继承，待 `addItem` 挂入时补做；
  2. `MenuPanel::addItem(item)`：设置 item parent / 字体 / context / push 后，若 `item->getSubMenu()` 非空（覆盖先建子菜单后 addItem、或 `MenuItem` 构造带 submenu 的路径）调用与上相同的 `onAttachedToParentPanel(this)`；若 item 已有 subMenu 且此前已在 setSubMenu 继承过，重复执行幂等（主题/继承最后一次父快照覆盖，无害；可用标志避免重复，实施选简单幂等并测试）；
  3. LayoutParser 解析嵌套菜单：`populateMenuPanel` 先以 `nullptr` 创建 subPanel（`src/LayoutParser.cpp:2386`）并递归 populate 后 `item->setSubMenu(subPanel)`（`:2388`）；MenuItem 构造时 parent 已是 panel，但**panel 尚未 `addMenu`/`setContext`，`panel->getContext()` 为空**，故 `applySubtree` 此时实际 no-op（不能误称解析期即主题化）；`setSubMenu` 仍执行父样式继承（复制当前父默认/已设值），随后 `panel->addItem(item)` 再次幂等继承；主题最终由 `LoadLayout` 末尾 `applyThemeAllRoots` 通过 §4.1 菜单逻辑遍历覆盖（含 MenuBar entries/items/submenus）；新增测试必须覆盖该解析路径首次主题应用；
  4. 动态 C API：创建 main panel/menu bar 后主题已应用（面板已有亮色/暗色），再创建 recent submenu + items，`MenuItemSetSubMenu` 时 item 已 AddItem 到主 panel（parent 是主 panel）→ applySubtree(theme current) + 继承主 panel 当前色/字体 → 子菜单立即亮色；后续主题切换 `applyThemeAllRoots` 通过 MenuBar/menuPool/逻辑遍历更新子菜单；
  5. `MenuItem` 的 `m_subMenu` 不在 `menuPool` 但可从主 panel/MenuBar 逻辑遍历到达；`applyThemeAllRoots` 遍历 bench（MenuBar 在 bench）与 menuPool（游离主面板）均通过 §4.1 辅助覆盖。

### 4.4 菜单项快捷键/箭头/勾选标记颜色派生

- 目标：不使用固定 `MenuColors::SHORTCUT_TEXT`/`ARROW_COLOR`/勾选 `ITEM_TEXT` 作为最终绘制色；无面板回退时仍可用常量兜底（MenuItem 独立测试/异常场景）。
- 在 `MenuItem::draw` 先解析统一资源：
  - 确定 `panel`（`dynamic_cast<MenuPanel*>(getParent())`）；`hovered = panel && panel->isItemHovered(this)`；`disabled = !getEnable()`；
  - 标题色 `itemColor` 沿用现有逻辑（item 显式文本四态优先，否则面板 `m_textColor`/hover/disabled）；抽取为辅助函数供标题/次要色共用（含 fallback `MenuColors::ITEM_TEXT`/`ITEM_DISABLED`）；
  - 背景色 `bgColor` **与实际 `MenuPanel::draw` 绘制优先级严格一致**（第 2 轮阻塞整改：`src/Menu.cpp:1105-1125` 先画 item 显式 normal 背景，若该项 hover 再以 hover 背景覆盖——`item->hasHoverBackground()? hover色 : m_hoverColor`，因此 hover 时即使有 normal 显式背景，最终可见背景仍是面板/显式 hover 色，绝不是 item normal 色）：
    - `disabled`：`panel ? panel->getItemDisabledBgColor() : MenuColors::PANEL_BG`（MenuItem::draw 既有 disabled 分支在面板绘制后覆盖填充 disabled 背景）；
    - 否则 `hovered`：`item->hasHoverBackground() ? item->getHoverBackgroundColor() : (panel ? panel->getItemHoverBgColor() : MenuColors::ITEM_HOVER_BG)`（不回退 item normal 背景）；
    - 否则 normal：`item->hasBackground() ? item->getBackgroundColor() : (panel ? panel->getItemBackgroundColor() : MenuColors::PANEL_BG)`；
    - 为此在 `MenuPanel` 补充只读 getter `getItemBackgroundColor() const { return m_bgColor; }`、`getItemHoverBgColor() const { return m_hoverColor; }`（已有 `getItemDisabledBgColor/getItemTextColor/getItemHoverTextColor/getItemDisabledTextColor` 复用）；item 显式 getter 已有 `hasBackground/getBackgroundColor/hasHoverBackground/getHoverBackgroundColor`；
  - **派生规则**（具名常量于 `MenuColors` 或匿名命名空间，避免魔鬼数字）：
    - `shortcutColor = mix(itemColor, bgColor, kShortcutMuteRatio)`，`kShortcutMuteRatio = 0.425f`（`mix(fg,bg,t)=round(fg+(bg-fg)*t)`，alpha 取 itemColor alpha）；默认暗色 normal 文字 `(204,204,204)`、bg `(37,37,38)` 时结果约 `(133,133,134)`，与旧常量 `SHORTCUT_TEXT(133,133,133)` 视觉一致；亮色文字深、bg 浅时得到可读中灰；disabled 时 `itemColor=m_disabledTextColor`、`bg=disabledBg` 自动得到更弱可读灰；**hover 时** `itemColor`=hover 文本色、`bg`=hover 背景（默认暗色 hover bg `(9,71,113)`、hover 文本 `(204,204,204)`）→ 快捷键不再等于旧固定 `(133,133,133)`，属于按实际背景派生以保证可读的预期变化（暗色不回归口径限定 normal 基线或同步更新 hover 基线验收，见 §4.6/§6.2）；item 显式背景时同样按显式背景派生；
    - `arrowColor = itemColor`（normal/hover/disabled 分别跟随文本色）；checkmark `checkColor = itemColor`（disabled 用 disabled text）；替代原 `MenuColors::ARROW_COLOR` 与固定 `ITEM_TEXT` 勾选色；
    - 若 `item` 显式 `m_itemTextColor` 四态存在，上述 `itemColor` 已取对应态，派生自动跟随；
  - 应用到 `MenuItem::draw`：勾选标记绘制用 `checkColor`；标题 `TextDraw::withShadow` 继续 `itemColor`；快捷键 `TextDraw::withShadow` 用 `shortcutColor`（阴影色/开关不变）；子菜单箭头 `drawTriangle` 用 `arrowColor`；不改变几何/尺寸/截断/ Tooltip 候选/Hit 逻辑。
- `MenuPanel` 新增只读 getter：`getItemBackgroundColor()`/`getItemHoverBgColor()`（public 内联，风格同既有 `getItemTextColor`/`getItemDisabledBgColor`；不改 ABI 函数形态；本 CR 不改 `PropertyNames`，批次最终 805）；另 §4.3 私有 helper 与 `friend` 关系若需访问 `ControlImpl`/`MenuItem` 私有字段按实现最小化（优先使用既有 public getter/setter，不新增导出 C ABI 符号）。

### 4.5 ContextMenu / 控件级 contextMenu 主题可达性（第 2 轮阻塞整改）

源码事实：控件级 `"contextMenu"`（`LayoutParser.cpp:597-609`）经 `ControlImpl::setContextMenu` 存入 `m_contextMenu`（`include/ControlBase.h:331-332`，`src/ControlBase.cpp:995-998`），不在 `m_children` 也不进入 `layoutPopupPool`；`ContextMenu::show()` 直接 `Popup::open()`（`src/ContextMenu.cpp:108-121`）将节点临时挂 BENCH 但不应用主题；`applyThemeAllRoots` 仅遍历 bench/popupPool/layoutPopupPool/layoutRootPool/menuPool（`src/UICornerstoneAPI.cpp:1828-1863`）；C++ 直接构造且未挂任何池的 ContextMenu 隐藏期更不可达。定稿方案：
1. **`forEachThemeChild` 覆盖拥有的 ContextMenu**：任意 `ControlImpl*` 节点除 children 外，若 `getContextMenu()`（拥有 `m_contextMenu` 或有效弱绑定）非空则将其作为主题子节点（visited 去重）；因此 bench 根 `applyAll`、`applySubtree`、`applyControl(owner)`、`clearOverrides`、`evaluateConditions` 均可到达隐藏中的控件级 ContextMenu → 其内容 MenuPanel（`setContent` 为 children）→ 菜单逻辑 items/子菜单；主题在布局加载时已应用，隐藏期控件级菜单已为当前主题；右键 `show()` 时按缓存戳最多幂等重放一次并随后执行 chrome 抑制（无首次打开未主题化问题）。
2. **独立/未挂池的 C++ ContextMenu `show()` 应用主题（第 3 轮阻塞整改：顺序与 chrome 抑制）**：`include/ContextMenu.h` 增加私有主题缓存戳（`const void* runtime`/`generation`/`activeMedia`/`variant`/`applied`）与私有 `applyThemeIfStale()`；`src/ContextMenu.cpp::show()` 固定顺序为：`Popup::open()` → **`applyThemeIfStale()`** → **`applyChromeSuppression()`** → 第二次 `m_menuPanel->recalculateSize()`。原因：`ContextMenu` 的 `control-type` 为 `"popup"`（`src/ContextMenu.cpp:24`，映射 `src/ControlBase.cpp:1748`），主题 `popup` 规则（设计器亮/暗主题均有 `border-visible: true` 与 background）会在 `applySubtree(this)` 中重新打开 Popup 边框/背景，若主题应用在 `applyChromeSuppression()` 之后会形成 Popup 方框 + MenuPanel 圆角边框双框线；因此必须先应用主题、随后 `applyChromeSuppression()` 重新固定 `transparent=true`、`borderVisible=false`、`showFocusRing=false`，再在二次 `recalculateSize()` 中按主题字体/字号测尺寸。`applyThemeIfStale()` 在 context/themeRuntime 有 themable data 且缓存戳变化/首次时调用 `themeRuntime->applySubtree(this)`（覆盖 ContextMenu 自身、内容 MenuPanel、items/子菜单/leading 控件；字体/字号变化被二次 recalc 纳入），未变时 O(1) 跳过。主题先加载/应用后首次 `show()` 或隐藏期切主题再 `show()` 的 C++ ContextMenu 均立即按当前主题绘制且外层 chrome 保持抑制。控件级拥有的 ContextMenu 隐藏期已由 §4.1 owner 遍历主题化；`show()` 时缓存戳首次/变化最多幂等重放一次（随后仍执行 `applyChromeSuppression()`，小菜单可接受，文档说明）。
3. 已打开的 ContextMenu 为 BENCH 子级，主题切换由 bench 遍历覆盖内容 MenuPanel/items/子菜单；但 bench 遍历也会对 ContextMenu 自身（`control-type="popup"`）应用 `popup` 规则（`border-visible:true`、`background`→`setTransparent(false)`），因此在 `applyChromeSuppression()` 之后可能重新打开 Popup 边框/非透明背景。**打开态 chrome 抑制（第 4 轮阻塞整改）**：ContextMenu 覆写既有虚接口 `setTransparent(bool)`/`setBorderVisible(bool)`/`setShowFocusRing(bool)` 强制 `true`/`false`/`false`（`Control` 接口三类均为虚函数，`include/ControlBase.h:190,258,291`；仅覆写既有虚槽不新增 API/ABI 槽），并在 `setBoolProperty` 中拦截 `kTransparent`/`kBorderVisible`/`kShowFocusRing` 键路由到强制值（主题 `popup { border-visible:true }` 经 `applyValue` → `setBoolProperty` 被强制忽略为 false；`background` 经 `setNormalStateBGColor` 内部调用虚 `setTransparent(false)` 被强制回 true；`border-color`/`text-color` 等颜色可存储但不绘制，因 ContextMenu::draw 不调用 beforeDraw 且边框/焦点强制关闭）。效果：无论 `show()` 还是打开态 `ApplyTheme`/`SetThemeVariant`/`RefreshResponsiveTheme` 触发 bench 遍历，ContextMenu 外层恒保持 `transparent=true`、`borderVisible=false`、`showFocusRing=false`，`draw()` 的 `afterDraw()` 不画 Popup 边框，不存在 Popup 方框 + MenuPanel 圆角边框双框线；MenuPanel 内容仍按 `menu-panel` 规则主题化。关闭隐藏后由 §4.1 与本节第 1/2/3 点保证下次显示/切换更新。

### 4.6 关键边界行为表

| 场景 | 预期 |
|---|---|
| LayoutParser 嵌套菜单 + 亮色主题（Menus `items` 嵌套子菜单） | `applyThemeAllRoots` 经 MenuBar/bench/menuPool 逻辑遍历覆盖所有子面板/items；子面板背景/边框/文字/hover/disabled 与主面板一致亮色；快捷键/箭头/勾选可读；无暗色残留 |
| C API 动态子菜单（主题应用后新建 recent submenu 并 SetSubMenu） | 挂接时 `applySubtree` + 父样式继承，立即亮色；无需设计器 `styleRecentMenuPanel` |
| 父 MenuPanel 运行期 `SetColor`/主题切换 | 面板级颜色/字体/行高比/阴影递归更新子面板；item-id 定向颜色本地及后代同 id 项更新；子菜单同步 |
| MenuBar 状态/字体/字号/行高比/阴影/颜色变更 | 经现有顶层循环 + MenuPanel 递归覆盖嵌套子菜单；`menu-bar:hover/pressed/disabled` 对子菜单影响遵循现有 `applyStateToPanel` 语义 |
| ContextMenu 子菜单（含控件级 contextMenu / C++ 构造） | 独立 `type:"context-menu"` 的嵌套 items 目前被解析器忽略并告警（`LayoutParser.cpp:3457`，非本 CR 范围）；嵌套子菜单通过 **C++/C API 构造** 或 **控件级 `contextMenu` 属性 JSON**（`parseControl` 走 `populateMenuPanel`，`LayoutParser.cpp:597-603`）支持；控件级拥有的 ContextMenu 经 `forEachThemeChild` 可达（隐藏也可主题化），C++ 独立构造的 ContextMenu 在 `show()` 时按主题缓存戳 `applySubtree` 并随后重施 `applyChromeSuppression()`；打开态切主题时 bench 遍历的 `popup` 规则被 ContextMenu 强制 chrome 抑制覆写，外层恒 transparent/borderless（无 Popup 双框线，见 §4.5）；亮/暗一致 |
| 主题切换时子菜单已缓存关闭（脱离 pool/bench） | 仍可从父 MenuPanel/MenuBar 逻辑遍历到达并重着色；下次打开无需重应用 |
| 菜单项显式 item-text/背景/hover 背景 | 保留 item 级优先级（视觉绘制顺序：disabled 覆盖 > hover 显式/面板 hover 覆盖 normal 显式/面板 normal）；文本派生 shortcut/arrow/check 跟随该 item 当前态色并按实际最终可见背景派生；未设项回退面板色 |
| 暗色默认/无主题 | 主面板/子面板默认常量不变；**normal** 项快捷键派生近似旧 `133,133,133`、箭头=文字 `204,204,204`、勾选=文字色；**hover** 项快捷键按 hover 背景/文本派生（不再固定 133，更新 hover 验收基线）；尺寸/命中/事件不变 |
| 菜单打开/悬停/子菜单翻转/键盘 | 不改 `openMenu`/`attachMenuPanel`/`setOpenSubMenu` 坐标/大小/事件逻辑；`MenuItem::setSubMenu` 仅增样式继承/主题应用 |
| 子菜单挂接前已自定义样式 | 挂接时主题+父样式快照作为基线覆盖面板级样式（item 级样式不覆盖）；文档建议先挂接后定制或挂接后重设；独立 MenuPanel 不应被父样式破坏（仅在挂接时） |

## 5. 影响范围与代码改动清单（实施阶段）

| 文件 | 改动 |
|---|---|
| `src/ThemeStyle.cpp` / `include/ThemeStyle.h` | 与 CR30002/CR30003 统一合并实现共享 ThemeRuntime 能力（`applySubtree`/`isApplyingThemeRule`/内部显式覆盖接口/菜单感知遍历）；本 CR 定义菜单感知 `forEachThemeChild`（含普通 children、控件拥有的 ContextMenu `getContextMenu()`、MenuBar entries/MenuPanel items/submenus/MenuItem submenu、visited 去重），用于 `clearThemeShadowStates`/`applySet`/`inheritPass`/`clearOverrides`/`evaluateConditions` 与 CR30003 的 `applySubtree`；`applyControl` 对 MenuBar/MenuPanel/MenuItem 根覆盖菜单逻辑树（非菜单控件保持单控件语义）；`applyValue` 对 MenuPanel 子菜单 `menu-panel`/`menu-item` 规则生效（不需新增键） |
| `include/Menu.h` | 补充私有递归辅助声明、只读 getter `getItemBackgroundColor`/`getItemHoverBgColor`；不改公共 API 函数签名；不改常量值（保留 `SHORTCUT_TEXT`/`ARROW_COLOR` 作 fallback 与兼容） |
| `include/ContextMenu.h` / `src/ContextMenu.cpp` | 新增私有主题缓存戳字段与私有 `applyThemeIfStale()`；`show()` 顺序定为 `Popup::open()` → `applyThemeIfStale()` → `applyChromeSuppression()` → 二次 `recalculateSize()`；覆写既有虚接口 `setTransparent(bool)`/`setBorderVisible(bool)`/`setShowFocusRing(bool)` 强制 true/false/false 并在 `setBoolProperty` 拦截 `kTransparent`/`kBorderVisible`/`kShowFocusRing` 键，保证打开态主题切换（bench 遍历 popup 规则）不重开 Popup 边框/背景；不改公共 API 签名/不新增 ABI 槽 |
| `src/Menu.cpp` | `MenuPanel` 各 setter 递归传播（§4.2，含字体同值也下发子级、item 级同 id 递归、阴影/边框定稿）；`MenuItem::setSubMenu`/`MenuPanel::addItem` 挂接继承+主题应用（§4.3 快照复制+整链递归+末尾刷新）；`MenuItem::draw` 次要色派生（§4.4 含 item 显式背景与 disabled/hover 优先级）；抽取统一 item 状态色辅助；不改变尺寸/命中/事件流程 |
| `src/UICornerstoneAPI.cpp` | 预期无需改动（`applyThemeAllRoots` 调用 `applyAll`，遍历辅助与 `openMenu` 无需改）；核对 `MenuBar`/`MenuPanel` 在 bench/menuPool 路径均被覆盖 |
| `test/CMakeLists.txt` | 新增 `test_cr_menu_submenu_theme` 加入 `UI_TEST_EXECUTABLES` |
| `test/test_cr_menu_submenu_theme.cpp`（新） | §6 结构/像素/主题切换探针；扩展 `test_menu.cpp`/`test_cr_menu_item_events.cpp`/`test_cr_contextmenu_*`（按需） |
| `docs/controls/menu.html`、`contextmenu.html`、`docs/appendix/{properties,declarative-syntax,binding}.html`（如适用） | 子菜单继承/主题递归、MenuItem 快捷键/箭头派生、动态子菜单自动主题、示例/截图 |
| `layouts/`、`testing_scripts/shot_layouts/`、`docs/assets/controls/` | 亮/暗主题 MenuBar 顶层+子菜单/ContextMenu 对比截图与可复现布局 |
| `design/Menu_Design.md`、`Menu_Enhancement_Design.md`、`README.md`、`API_Mapping_Table.md` | 同步逻辑遍历/传播/绘制派生说明与测试计数（实施后） |
| `release/`、设计器 `subModules/UICornerstone/` | `make_release` 更新并同步（保留 `.git`/`LICENSE`/`README.md`），`check_release_headers.py` PASS（批次最终 805；本 CR 不改键） |

本 CR 自身不修改：`include/PropertyNames.h`、`docs/schema/declarative-ui.schema.json`、`include/UICornerstoneAPI.h`、`binding/include/UICornerstone.h`（同批交付批次最终 PropertyNames 805：CR30001 +4、CR30002 -2；schema/part-types 变更由 CR30002 执行）。

## 6. 自动化测试与验收计划

### 6.1 结构/属性/主题断言

1. **递归传播（C++/C ABI/Binding）**：构建三层菜单（MenuBar → panel → item submenu → sub-submenu），对父 panel 依次设置/验证 `background`、`state-hover`、`state-disabled`、`border`/`border-hover`/`border-disabled`、`text`/`text-hover`/`text-disabled`、`text-shadow`、`shadow-color`、box-shadow 颜色/偏移/半径/扩散、字体名/字号、`item-height-ratio`、`shadow`/`border-visible`，断言所有后代 panel `getColorProperty`/`getFloatProperty`/`getBoolProperty` 读回同步；`BackgroundStateColor`/`TextStateColor`/`BorderStateColor` 对象路径同样递归；`MenuBar` 各 setter 设置后嵌套子面板全部同步；另验证子面板曾被单独改字体/字号/行高比后，父面板再次设置相同目标值仍能将整链同步；
2. **item 级递归**：父/子面板各创建同 id 菜单项，父设 `item-text`/`item-background`/`item-hover-background`（含 StateColor 对象 `item-text` 四态）后断言本地与后代同 id 项样式更新；本地目标不存在返回 0 且后代同 id 项也不变；不同 id 项不变；`TreeItemLeadingGap` 不递归；`MenuPanel::getItemById` 仍本地；
3. **动态挂接与 MenuItem 根/applyControl**：`MenuItemSetSubMenu`/C++ `setSubMenu` 在主题已应用后挂接（子面板脱离 menuPool），断言子面板背景/文字/边框/hover/disabled/font/ratio 立即等于父面板当前值，且主题规则（如 `menu-panel` 含 border-visible/颜色，`menu-panel:hover` 背景/文字）应用到子面板/子菜单项；`applySubtree` 内嵌 leading 控件（若构造带 leadingControl）主题化；先 setSubMenu 后 addItem 与先 addItem 后 setSubMenu 两顺序一致；重复挂接幂等；**`menuPool` 中游离 MenuItem 已 setSubMenu 未 addItem**：`applyThemeAllRoots`/`applySubtree(item)` 能遍历其子菜单并着色（验证 §4.1 MenuItem 分支）；**LayoutParser 嵌套菜单解析路径**：加载 JSON 布局（顶层 menu-bar/嵌套 items）后 `applyThemeAllRoots` 使全部子菜单/items 主题化；**`applyControl` 路径**：对 MenuPanel/MenuBar/MenuItem 触发 `applyControl`（或 C ABI `SetString(classes/theme-role)` 触发 `applyThemeControlInRoot`）后其 items/子菜单/子菜单项均更新，普通控件 `applyControl` 单控件行为不变；**控件级 `contextMenu` 与独立 C++ ContextMenu**：在亮色主题先应用后（a）控件级 `contextMenu` 属性布局（隐藏态）直接 `applyThemeAllRoots` 后弹出右键菜单/控件 MenuPanel，断言顶层/子菜单/项像素为亮色主题（无需 show 再触发）；（b）C++ 直接 `make_shared<ContextMenu>`（不挂池）在含 `popup { border-visible:true, background:... }` 的亮色主题应用后首次 `show()`，断言弹窗/菜单面板/子菜单/项按亮色主题着色，且 ContextMenu 外层仍保持 chrome 抑制（`transparent=true`、`borderVisible=false`、焦点环关闭，像素无 Popup 方形背景/边框双框线，只有 MenuPanel 圆角边框）；（c）隐藏态切换主题再 `show()` 更新为新主题且外层仍无 Popup 边框；**（d）打开态切主题**：ContextMenu 保持 `show()` 可见时调用 `ApplyTheme`/`SetThemeVariant`/`RefreshResponsiveTheme` 切换到含 `popup { border-visible:true, background:... }` 的主题，断言 `getTransparent()==true`、`getBorderVisible()==false`、`getShowFocusRing()==false` 与菜单内容新主题一致（覆写强制 chrome 不被 bench 遍历的 popup 规则改写）；暗色同理；`ContextMenu::show()` 的 `applyThemeIfStale` 缓存戳首次/切换执行、未变跳过；
4. **主题切换**：亮色主题→暗色主题→亮色主题（`ApplyTheme`/`SetThemeVariant`/`RefreshResponsiveTheme`）后，MenuBar 主面板、嵌套子面板、关闭态缓存的子面板（脱离池/bench）均读取到当前主题色；`menu-panel:hover`/`:disabled` 规则映射到 `m_hoverColor`/`m_disabledBgColor`/文本态；
5. **派生颜色**：用已知 item 文本/面板背景计算 §4.4 期望 shortcut 色（mix 0.425）、arrow/check 色=item 状态色（normal/hover/disabled）；验证 `MenuItem::draw` 实际像素/颜色（像素探针）且默认暗色 normal 基线不回归（hover 按派生基线更新断言）；
6. **派生颜色与 item 显式背景**：构造带 `item-background`/`item-hover-background` 的项，按 §4.4 与 `MenuPanel::draw` 一致的背景优先级（disabled > hovered(hover 显式 > 面板 hover，normal 显式被 hover 覆盖)；normal(normal 显式 > 面板 normal)）计算期望 `shortcutColor`/`arrowColor`/`checkColor` 并像素断言（特别断言“有 normal 显式背景且无 hover 显式”的项 hover 时底色为面板 hover、shortcut 按面板 hover 派生，而非按 item normal 背景）；hover 项快捷键不等于 normal 基线；默认暗色 normal 快捷键≈旧 133；
7. **回归**：`test_menu`、`test_menu_cabi`、`test_cr_menu_item_events`、`test_cr_menu_item_leading`、`test_cr_contextmenu_*`、`test_cr_context_menu_id` 等全部通过；菜单尺寸/命中/翻转/关闭/watcher/ownerBar 行为不变。

8. **共享实现一致**：与 CR30002/30003 同批/合并实现时，`applySubtree`/`forEachThemeChild`/`isApplyingThemeRule`/`setInternalExplicitColor`/`eraseExplicit` 共用同一 `ThemeStyle.cpp` 实现，签名/visited/clearThemeShadowStates/CSS 集合隔离/显式重放语义一致，三 CR 交叉测试通过；

### 6.2 像素探针（`test/test_cr_menu_submenu_theme.cpp`）

- 统一窗口尺寸/背景/字体/缩放；构造亮色/暗色主题（高对比纯色：menu-panel 背景/边框/文本/hover/disabled + menu-bar 颜色），用 `UICornerstone_CaptureControl`/`CaptureRect`（对 MenuBar/主菜单面板/子菜单面板分别捕获；子菜单挂 BENCH 后可捕获整窗或按 drawRect）读取像素；`TestRunMain` + `auto=5` + shell `timeout`。
- 用例：
  1. **MenuBar 顶层+子菜单（亮/暗）**：打开 MenuBar 顶层菜单并注入 MouseMove 悬停展开子菜单（或 C API/公开菜单交互触发；可用事件注入），分别扫描顶层与子菜单区域：背景像素=主题 panel 背景、边框=主题 border、未悬停项文字=主题 text、悬停项背景=主题 hover/文字=主题 hover-text（如主题声明）、快捷键像素=派生 shortcut 色（非旧固定常量 `(133,133,133)` 或主题亮背景上可读）、子菜单箭头像素=派生 arrow 色（跟随 item 文字态，非暗色固定）、勾选项标记=文本态色；无子菜单默认暗色 `(37,37,38)`/`(204,204,204)` 残留；
  2. **ContextMenu 子菜单**：明确使用 **C++/C API 构造嵌套菜单** 或 **控件级 `contextMenu` 属性 JSON（`populateMenuPanel` 路径）**（不使用独立 `type:"context-menu"` 的嵌套 items——该路径解析器明确忽略嵌套，`LayoutParser.cpp:3457`，属既有支持边界并在手册注明）；分别覆盖（a）控件级 `contextMenu` 布局加载并应用亮色主题后右键 show 的隐藏/弹出像素（验证 §4.1 `getContextMenu()` 可达、隐藏期已主题化）、（b）C++ 独立构造 ContextMenu 主题应用后首次 show（验证 `show()` `applyThemeIfStale`）、（c）隐藏态主题切换后再次 show、**（d）打开态切主题**（含 `popup { border-visible:true, background:... }` 主题）分别断言顶层/子菜单像素为新主题且 ContextMenu 外层无 Popup 背景/方框/双框线（与 MenuPanel 外层圆角边框像素一致，主题 `popup` 规则被 ContextMenu 虚接口强制 chrome 抑制覆盖）；暗色对比；子菜单挂接/打开交互正常；
  3. **动态子菜单（主题已应用后创建）**：C ABI 创建 MenuBar + main panel + 动态 recent submenu + items 并 `MenuItemSetSubMenu`（脱离 menuPool），悬停展开后捕获：子菜单背景/文字/hover/快捷键/箭头均亮色主题色，无需任何 `styleRecentMenuPanel` 兜底；暗色主题同理；
  4. **主题运行时切换（含缓存子菜单）**：打开后切换主题（或关闭后切换再打开）断言顶层与子菜单像素同时更新，无旧主题残留；已缓存但未打开的 submenu 再打开样式为新主题；
  5. **状态/可读性**：禁用项（item 禁用）文字/快捷键/箭头为 disabled 派生色（对比度可读）、hover 项 hover 文本/背景与派生 shortcut（不固定 133；有 normal 显式背景但无 hover 显式时按面板 hover 派生）、normal 项显式 item-background 派生 shortcut 按该显式背景、显式 hover-background 项按显式 hover 背景、勾选项颜色、默认暗色 normal 基线（文字/派生 shortcut≈旧常量）不回归；菜单尺寸/行高/分隔线位置不因颜色/字体传播改变（与既有尺寸断言对照）；
  6. 三后端 Debug/Release 六组合通过；`test_release_binding_probe` 增补子面板递归属性读回（属性读回）及主题切换断言；tools ctest 79/79 + 新布局 strict PASS。

### 6.3 发布交付

- `make_release` 更新 `release/`、同步 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`，记录差异/DLL 哈希/headers 805 PASS（本批最终；本 CR 不改键））；requirements 镜像登记引擎 closed；设计器同步后移除 `styleRecentMenuPanel` 兜底，验证亮/暗主题主菜单+最近文件子菜单、ContextMenu、投影预览嵌套菜单与 auto=2/发布包/`main_layout --strict`，再置设计器 closed。

## 7. 用户手册、示例与截图计划

- `docs/controls/menu.html` / `contextmenu.html`：
  - 说明 `MenuPanel` 面板级颜色/字体/行高比/阴影递归传播到所有子菜单（含动态 `SetSubMenu`），`MenuBar` 状态/字体/缩放/主题递归覆盖；item 级颜色定向语义；
  - 说明主题遍历覆盖 MenuBar entries/MenuPanel items/子菜单，`menu-panel`/`menu-panel:hover`/`menu-panel:disabled`/`menu-bar` 规则对嵌套生效；动态子菜单挂接即自动继承/主题，无需宿主显式着色；
  - 说明快捷键/箭头/勾选标记颜色由当前项文本态色与面板背景派生（无新属性键），亮/暗主题可读；
  - 提供最小亮/暗主题 MenuBar+子菜单 JSON/C++/C ABI/Binding 示例。
- 截图（实际引擎渲染，统一窗口/背景/字体/缩放；可复现布局/主题 JSON 入库并登记 `docs/assets/controls/README.md` 与 `testing_scripts/shot_layouts/README.md`）：
  - 保留 `menu-overview.png` / `contextmenu-overview.png`；新增 `menu-submenu-theme-light.png` / `menu-submenu-theme-dark.png`（同布局仅主题差异，展示主菜单+悬停展开子菜单、快捷键、箭头、勾选/禁用/悬停项）；`contextmenu-submenu-theme.png` 如生成须走 C++/C API 或控件级 `contextMenu` 属性布局（独立 `type:"context-menu"` 不支持嵌套 items）；布局 `layouts/cr_menu_submenu_theme.json`（含嵌套 MenuBar items/submenu、快捷键、禁用/勾选项；主题对象内嵌或关联）与 `manual_shots` 命令；`validate_layout --strict` 通过。
- `docs/appendix/properties.html`（MenuPanel/MenuItem 颜色说明）、`docs/appendix/declarative-syntax.html`/`binding.html`（如示例涉及）、`design/Menu_Design.md`/`Menu_Enhancement_Design.md`、`README.md` 实施后同步；本 CR 自身 schema 无变更（同批 CR30002 同步 T/E schema/part-types）。

## 8. 验收对照（CR20261230004）

| CR 验收点 | 设计对应 | 验证 |
|---|---|---|
| MenuPanel 颜色（含 item 级）递归传播到 m_items[].m_subMenu；MenuBar 状态/字体/缩放/主题覆盖嵌套 | §4.2 递归传播 + §4.3 挂接继承 | §6.1.1/2/3 结构断言、C++/CABI/Binding |
| 主题应用覆盖 MenuPanel m_items/子菜单/菜单项（含 applyThemeAllRoots 与 applyControl 路径）；主题切换后缓存子菜单更新 | §4.1 菜单感知遍历（MenuBar entries/items/submenu/MenuItem submenu/visited）+ applyControl 菜单根覆盖 + applySubtree 共享 | §6.1.3/4 + §6.2.4 像素（含 menuPool 游离 MenuItem、LayoutParser 嵌套、applyControl 路径） |
| 快捷键/箭头可读且随主题/面板文字派生或可配 | §4.4 派生规则（不新增键，背景优先级与实际绘制一致含 item 显式背景） | §6.2.1/5 像素 + 公式断言 |
| 亮色主菜单+子菜单/ContextMenu（控件级属性、C++ 构造）/动态子菜单无暗色残留；暗色 normal 基线不回归（hover 基线随派生更新）；尺寸/命中/事件不回归 | §4.3/4.4/4.5 可达性/边界表 | §6.2 全用例 + 既有菜单回归 |
| 设计器可移除 `styleRecentMenuPanel` | §6.3 发布同步 + 设计器验收 | 设计器复验闭环 |

## 9. 设计器评审答复与剩余风险（2026-12-31）

设计器评审结论：**通过（无阻塞；待确认项可接受）**，并确认以下答复：

1. **挂接基线覆盖策略（已接受）**：接受挂接时主题 + 父样式快照覆盖子面板面板级样式（item 级保留）；文档约定“先挂接后定制或挂接后重设”；设计器动态最近文件子菜单按默认样式挂接并移除 `styleRecentMenuPanel` 兜底。
2. **派生比例/颜色（已接受）**：接受快捷键 `mix(itemColor, bgColor, 0.425f)`、箭头/勾选=item 颜色态；暗色 normal 基线保持、hover 派生基线更新。
3. **MenuPanel 只读 getter**：`getItemBackgroundColor()`/`getItemHoverBgColor()` 两个 public inline getter（非 C ABI 符号）；本 CR 不改 `PropertyNames`，批次最终 805（CR30001 +4、CR30002 -2）。
4. **item 级递归语义（已定稿）**：本地按 `m_itemTargetId` 解析必须命中否则返回 0；命中后递归后代同 id 项应用；文档说明 item id 通常全局唯一。
5. **主题/工具栏字体传播（已定稿）**：`MenuPanel::setFontSize/Name/ItemHeightRatio` 同值也向子级下发，文档说明“先挂接后定制或挂接后重设”。
6. **独立 context-menu 嵌套限制（接受）**：独立 `type:"context-menu"` JSON 嵌套 items 不在本 CR 支持范围（解析器既有行为忽略并告警）；嵌套子菜单使用 C++/C API 或控件级 `contextMenu` 属性路径（设计器已有 context-menu-id 绑定路径）；如需独立 context-menu 声明式嵌套另开 CR。
7. **暗色 hover 派生基线**：暗色 normal 项快捷键保持≈133；hover 项按 hover 背景/文本派生（不再固定 133），设计器验收暗色 hover 像素时按新派生值更新基线。
8. **共享 ThemeRuntime 实现（设计器非阻塞要求，已采纳）**：`applySubtree`/`isApplyingThemeRule`/`setInternalExplicitColor`/`eraseExplicit`/`forEachThemeChild` 与 CR30002/30003 在同一 `ThemeStyle.cpp` 合并实现，统一签名/visited/clearThemeShadowStates/CSS 集合隔离/replay 语义，见 §4.1/§5/§6.1.8。

## 10. 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0 | 2026-12-31 | 初稿：只读核对 Menu.cpp/ThemeStyle.cpp/UICornerstoneAPI.cpp/LayoutParser.cpp；设计菜单感知主题遍历辅助（MenuBar entries + MenuPanel items/submenus + visited 去重）、MenuPanel 面板级/item 级递归传播、动态挂接主题应用+父样式继承顺序、MenuItem 快捷键/箭头/勾选派生规则；给出测试/像素/发布/文档/截图计划与待确认项；待独立文档检视与设计器/用户评审；未实施。 |
| v1.1 | 2026-12-31 | 吸收**第 1 轮独立文档检视**整改：§4.1 补 `MenuItem*` 分支（menuPool 游离 MenuItem 子菜单可达）与 `ThemeRuntime::applyControl` 对 MenuBar/MenuPanel/MenuItem 根覆盖菜单逻辑树（非菜单控件语义不变）；§4.2 定稿 item 级返回/递归口径、字体/行高比同值仍下发子级、阴影/边框传播；§4.3 定稿快照复制+整链递归+末尾刷新并修正 LayoutParser 解析期 context 为空故 applySubtree no-op 的事实；§4.4 补 item 显式背景（normal/hover）进入 shortcut 派生并明确 hover 快捷键不再固定 133；§4.5 明确独立 context-menu 嵌套 items 不支持、暗色 normal/hover 基线；修正 MenuColors 行号/属性读回笔误/截图 README 登记；测试补 MenuItem 根、applyControl、LayoutParser、显式背景用例；待第 2 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.2 | 2026-12-31 | 吸收**第 2 轮独立文档检视**阻塞整改：①§4.4 `MenuItem::draw` 派生背景改为与实际 `MenuPanel::draw`（`src/Menu.cpp:1105-1125`）严格一致：disabled > hovered(显式 hover > 面板 hover，normal 显式被 hover 覆盖) > normal(显式 normal > 面板 normal)，同步 §4.6 边界表/§6.1.6/§6.2.5 测试；②新增 §4.5 ContextMenu/控件级 contextMenu 主题可达性：`forEachThemeChild` 对所有 ControlImpl 追加拥有的/有效绑定 ContextMenu（`getContextMenu()`），覆盖隐藏期控件级 `contextMenu`；独立 C++ ContextMenu 在 `ContextMenu::show()` 经私有主题缓存戳 `applyThemeIfStale()` 调 `applySubtree(this)`（在 `Popup::open`+`applyChromeSuppression` 后、二次 recalc 前），并纳入 `include/ContextMenu.h`/`src/ContextMenu.cpp` 改动清单与 §6.1.3/§6.2.2 测试；③§4.2 补 MenuBar `setFontSize/setItemHeightRatio/setEnumProperty(kFont)` 同值仍下发顶层 panel 再递归，补两侧同值重同步测试；④修正 §1.2 验收“子菜单”笔误与边界表/验收对照/测试用例；待第 3 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.3 | 2026-12-31 | 吸收第 3 轮独立文档检视阻塞整改：§4.5 第 2 点修正 ContextMenu `show()` 主题应用顺序为 `Popup::open()` → `applyThemeIfStale()` → `applyChromeSuppression()` → 二次 `recalculateSize()`，避免主题 `popup { border-visible:true }` 重新打开 Popup 边框形成双框线；§5 `ContextMenu.cpp` 行同步；§6.1.3/§6.2.2 增补外层 chrome 抑制（transparent=true/borderVisible=false/无 Popup 方框像素）断言；§4.5 第 1/2 点统一“隐藏期已主题化，show 最多幂等重放一次”措辞；删除 §11 末尾过期“待第 2 轮…”占位行；待第 4 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.4 | 2026-12-31 | 吸收第 4 轮独立文档检视阻塞整改（打开态切主题 chrome 抑制）：§4.5 新增第 3 点说明 ContextMenu 覆写既有虚接口 `setTransparent/setBorderVisible/setShowFocusRing` 强制 true/false/false 并在 `setBoolProperty` 拦截 `kTransparent/kBorderVisible/kShowFocusRing` 键，确保 bench 遍历应用 `popup { border-visible:true/background }` 时不会重开 Popup 边框/非透明背景；§4.5 第 1 点统一“隐藏期已主题化，show 最多幂等重放一次”措辞；§5 ContextMenu 行同步；§6.1.3 增 (d) 打开态切主题 flags 断言、§6.2.2 增打开态切主题像素/无双框线断言；边界表同步；§11 第 3 轮记录提升为顶层条目；待第 5 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.5 | 2026-12-31 | 记录**第 5 轮独立文档检视通过（无阻塞）**结论与状态同步；吸收非阻塞文字澄清（不改变技术方案）；可提交设计器与用户评审（CR20261230002 另需评审决策方案 A/B/C 与 D1-D6）；未实施。 |
| v1.6 | 2026-12-31 | 设计器评审**通过（无阻塞；待确认项全部接受）**；按评审跨文档统一要求修订：①§4.1/§5/§6.1/§9 明确共享 ThemeRuntime 能力（`applySubtree`/`isApplyingThemeRule` 等与 CR30002/30003）在同一 `ThemeStyle.cpp` 合并实现、统一签名/visited/clearThemeShadowStates/CSS 隔离/replay 语义；②全文档 PropertyNames/headers 计数统一为批次最终 805（本 CR 不改键）；③§9 记录设计器接受的待确认项答复；④头部状态与 §11 记录设计器评审结论；设计器快速确认复核通过（无阻塞）；待用户评审；未实施。 |

## 11. 独立文档检视记录

- **第 1 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（另若干非阻塞建议）；已整改并升 v1.1（见修订记录）：
  - 阻塞 1：`forEachThemeChild` 缺 `MenuItem*` 分支导致 `menuPool` 中已 `setSubMenu` 未 `addItem` 的游离 MenuItem 子菜单不可达 → §4.1 增加 MenuItem submenu 分支与测试；
  - 阻塞 2：CR 要求的 `applyControl` 路径未覆盖菜单逻辑树 → §4.1 定义 `ThemeRuntime::applyControl` 对 MenuBar/MenuPanel/MenuItem 根递归应用菜单逻辑树（非菜单控件保持单控件语义），§6.1.3/§8 增补 `applyControl`/`SetString(classes/theme-role)` 测试；
  - 阻塞 3：`MenuItem::draw` 派生 `bgColor` 遗漏 item 显式 normal/hover 背景 → §4.4 按 disabled > hovered(hover 显式 > normal 显式 > 面板 hover) > normal(显式 > 面板) 定稿并补测试，新增 `getItemBackgroundColor()/getItemHoverBgColor()`；
  - 非阻塞：MenuColors 行号改 `src/Menu.cpp:16-36`；LayoutParser 解析期 context 为空故 `applySubtree` no-op 的事实更正；明确独立 context-menu 嵌套 items 不支持、测试走 C++/C API 或控件级 `contextMenu` 属性；定稿 item 级/字体/阴影/继承实现（消除问号二选一）；明确暗色 hover 快捷键派生基线；修正属性读回笔误；补 `testing_scripts/shot_layouts/README.md` 登记。
- **第 2 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（2 阻塞 + 非阻塞）；已整改并升 v1.2：
  - 阻塞 1：悬浮项派生背景优先级与 `MenuPanel::draw` 实际绘制不一致（hover 时 normal 显式背景被 hover 覆盖）→ §4.4 改为 disabled > hovered(显式 hover > 面板 hover，不回退 normal 显式) > normal(显式 normal > 面板 normal)，同步 §4.6 边界表/§6.1.6/§6.2.5 专门断言“有 normal 显式但无 hover 显式”项 hover 时按面板 hover 派生；
  - 阻塞 2：控件级 `contextMenu` 与 C++ 直接构造 ContextMenu 隐藏期主题不可达 → 新增 §4.5：`forEachThemeChild` 对任意 ControlImpl 追加 `getContextMenu()`（拥有的/有效绑定）覆盖隐藏期控件级 contextMenu；独立 C++ ContextMenu 在 `ContextMenu::show()` 经私有主题缓存戳 `applyThemeIfStale()` 调 `applySubtree(this)`（`Popup::open`+`applyChromeSuppression` 后、二次 recalc 前），纳入 `include/ContextMenu.h`/`src/ContextMenu.cpp` 改动清单与 §6.1.3/§6.2.2 测试；
  - 非阻塞：§4.2 补 MenuBar `setFontSize/setItemHeightRatio/setEnumProperty(kFont)` 同值仍下发顶层 panel 再递归并补测试；§1.2 验收“子菜单”笔误修正；更新章节引用与边界表；
- **第 3 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（5 份文档共有的过期占位行与全局记录 + 本 CR 阻塞：`ContextMenu::show()` 在 `applyChromeSuppression()` 后 `applySubtree(this)` 会命中主题 `popup { border-visible:true }`/background 重新打开 Popup 边框形成双框线）；已整改并升 v1.3：顺序改为 `Popup::open()` → `applyThemeIfStale()` → `applyChromeSuppression()` → 二次 `recalculateSize()`，§5 与 §6.1.3/§6.2.2 增加 chrome 抑制/无双框线断言；删除过期占位行；第 2 轮两项阻塞复核通过；待第 4 轮全新独立只读文档检视确认；未实施。
- **第 4 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（2 项：CR31001 §11 缺第 3 轮记录；本 CR 打开态切主题时 bench 遍历对 ContextMenu 自身应用 `popup { border-visible:true }`/background 重开 Popup 边框/非透明背景与 §4.5 第 3 点及测试承诺矛盾；另非阻塞：§4.5 第 1 点措辞统一、§11 第 3 轮记录缩进统一）；已整改并升 v1.4：§4.5 新增打开态 chrome 强制抑制（覆写既有虚接口 `setTransparent/setBorderVisible/setShowFocusRing` 强制 true/false/false，`setBoolProperty` 拦截 `kTransparent/kBorderVisible/kShowFocusRing` 键，`background` 引发的 `setTransparent(false)` 被虚覆写强制回 true），§5/§6.1.3(d)/§6.2.2(d)/边界表补打开态切主题 flags 与像素无双框线断言；§4.5 第 1 点措辞统一；§11 第 3 轮记录改顶层条目；待第 5 轮全新独立只读文档检视确认；未实施。
- **第 5 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **通过（无阻塞）**；源码复核确认 ContextMenu 覆写既有虚接口强制 chrome 抑制与 `setBoolProperty` 拦截机制真实可行、打开态切主题无 Popup 双框线且 MenuPanel 内容仍主题化；第 2–4 轮阻塞闭环；可提交设计器与用户评审；未实施。
- **设计器评审（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md`）**：**通过（无阻塞；待确认项可接受）**；非阻塞要求共享 `applySubtree`/菜单感知遍历与 CR30002/30003 统一签名/visited/clearThemeShadowStates 行为，并统一批次 PropertyNames 805。已修订为 v1.6；待设计器快速确认复核；未实施。
- **设计器评审后第 1 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无阻塞）**；本 CR 修订内容（待确认答复/共享 ThemeRuntime 统一契约/批次 805）核对通过；无改动项；待第 2 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 2 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无阻塞）**；设计器评审要求与第 1 轮修正均已核对通过，本 CR 无内容问题；待第 3 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 3 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无问题）**；设计器评审通过结论、待确认项答复、共享 ThemeRuntime 统一契约与批次 805 全部落实，无阻塞级事实错误或记录不一致；可提交设计器快速确认与用户评审；未实施。
- **设计器快速确认复核（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md` §十）**：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见，可提交用户评审后启动实施；本 CR 设计内容无变更；待用户评审；未实施。

## 实施与验证记录（2027-01-01）

- 用户批准实施；按 v1.6 完成：`ThemeStyle.cpp` 共享统一 `forEachThemeChild`（普通 children + `getContextMenu()` + MenuBar entries/MenuPanel items/submenus/MenuItem submenu）与 visited 去重覆盖 `clearThemeShadowStates`/`applySet`/`inheritPassImpl`/`clearOverrides`/`evaluateConditions`；`applyControl` 对 MenuBar/MenuPanel/MenuItem 根使用 `applySubtree` 覆盖菜单逻辑树、普通控件保持单控件语义；`applySubtree` 对 CR30002/30003 统一签名/visited/clearThemeShadowStates/CSS 隔离/replay 语义；`MenuPanel` 新增 `forEachChildPanel`/`inheritStyleFromParentPanel`/`onAttachedToParentPanel`/item-id 递归颜色辅助，面板级颜色/StateColor/字体/字号/行高比/阴影/边框可见性与基类 box-shadow 递归传播（同值也下发；item 级本地缺失返回 0 且不改后代；`item-leading-gap` 不递归）；`MenuItem::setSubMenu`/`MenuPanel::addItem` 挂接主题+父样式快照继承；`MenuBar` 字号/行高比/字体同值仍下发子级；`MenuItem::draw` 快捷键按 `mix(itemColor,bgColor,0.425)`、箭头/勾选=itemColor，背景优先级与实际绘制一致（disabled > hover(显式 hover > 面板 hover) > normal(显式 normal > 面板 normal)）；`MenuPanel` 新增只读 `getItemBackgroundColor/getItemHoverBgColor`；`ContextMenu` 新增主题缓存戳与 `applyThemeIfStale`（show 顺序 `Popup::open` → `applyThemeIfStale` → `applyChromeSuppression` → 二次 `recalculateSize`），并覆写既有虚接口 `setTransparent/setBorderVisible/setShowFocusRing` 及拦截 `setBoolProperty` 三键强制 chrome 抑制。
- 测试：新增 `test/test_cr_menu_submenu_theme.cpp`（35/35：三层菜单 CSS 颜色/StateColor/box-shadow/legacy shadow/border 递归、item-id 本地与后代递归及缺失返回 0、字体/行高比同值重同步、MenuBar 同值下发、LayoutParser 嵌套菜单加载与主题遍历/动态挂接/主题字号递归/主题切换、缓存子菜单、ContextMenu C++ 独立首开/隐藏切主题/打开态切主题 chrome 抑制与内容更新）；既有 `test_cr_menu_item_events`/`test_cr_contextmenu_*`/`test_menu` 回归。
- 文档/截图：`docs/controls/menu.html`/`contextmenu.html` 说明同步；`menu-submenu-theme-light.png`/`-dark.png` 实际引擎截图与可复现布局/探针布局入库；`README.md`/`API_Mapping_Table.md` 同步。
- 验证：SDL3 Debug 全量回归 105 OK / 0 FAILED；tools ctest Debug/Release 84/84；三后端 Release 发布 + 子模块同步；headers PASS 805；DLL md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
- 独立代码检视：第 1 轮（2027-01-01，全新独立只读会话）结论 **通过（无阻塞）**，提出非阻塞项 F1–F7；本 CR 相关整改：
  - F4 `ThemeStyle::applyFontToControl` 增补 `MenuBar`/`MenuPanel` 字体与字号分支；`MenuPanel::set/getIntProperty/FloatProperty` 支持 `kFontSize` 并传播，`inheritPass` 读取路径补齐。
  - F5 `test_cr_menu_submenu_theme` 增至 35/35（新增主题 menu-bar/menu-panel 字号递归、LayoutParser 嵌套菜单加载与主题遍历）；F6 内部 Menu/Enhancement 设计文档派生色表与实施同步说明。
  - F1 严格颜色解析/校验统一：`SColor::fromHex` 3 位 `#RGB` 改逐位双写；`EmbeddedConfig`/`ThemeStyle` 颜色值与 `LayoutParser` `box-shadow`/`parseColor` 统一走 `StrictColor`（拒绝 `#RGBA`/非法分量）；`LayoutValidator`/`ComponentValidation` 颜色对象校验 `r/g/b`/可选 `a` 为 0..255 整数并拒绝越界。
  - F5/F6 测试与文档：测试计数/覆盖、README/设计实施记录与手册/schema 描述已按实际覆盖订正（`numericupdown.html` 箭头 3+4 键、schema `#RGB`、内部设计文档实施同步说明）；validator 负例夹具补充 `#RGBA` 与对象 `a` 类型/越界。
  - F7 残余：ComboBox 重建保留滚动偏移已修；TreeView `scaleX` 横条占位既有问题、UIContext 过期弱引用清理、LayoutParser warning 按次去重登记为后续低优先级，不在本批改动范围。
  - 修复后复测：`test_cr_menu_submenu_theme` 35/35；tools ctest Debug/Release 84/84；SDL3 Debug 全量回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）；`make_release` 重建三后端并同步 `release/`/子模块，headers PASS 805，release/子模块 `UICornerstone.dll` md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
  - 独立代码检视第 2 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；核验 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）均符合事实；非阻塞建议 4 项已处置：requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>`（Release 重建并重同步验证）、`make_release` 既有批处理回显噪声记录。
  - 独立代码检视第 3 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留。
- 设计器代码检视整改记录（2027-01-01）：
  - 设计器检视确认功能通过；新增 3 项结构用例使 `test/test_cr_menu_submenu_theme.cpp` 由 35 增至 **38/38**：控件级 `contextMenu` 隐藏期主题可达、`menuPool` 游离 `MenuItem`（已 setSubMenu 未 addItem）子菜单主题可达、`ThemeRuntime::applyControl(MenuPanel*)` 菜单根子树重放；
  - 非阻塞 #1：自动像素探针缺口已明确为实际引擎截图 `menu-submenu-theme-light.png`/`-dark.png` 手工验证替代，结构/属性断言（38/38）覆盖递归/挂接/派生色语义，自动化像素采样登记后续按需补齐；
  - 非阻塞 #3：共享 `ThemeRuntime::applySubtree` 异常安全恢复（见 Common 处置）。
  - 设计器代码检视（2027-01-01，`D:/GitSpace/CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 **1 项阻塞（CR20261230002 B1）**，其余 CR 通过；非阻塞建议若干。共性处置：
    - ThemeStyle `applySubtree` 保存/恢复 `m_cssFontName/m_cssFontSize/m_cssTextNormal` 增加 try/catch 异常安全恢复（`src/ThemeStyle.cpp`）；
    - 全量 Debug 回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`），tools ctest Debug/Release 84/84；`make_release` 重建三后端并同步 `release/`/设计器子模块，最终哈希 `UICornerstone.dll` `cef1629f1103ba507aa7b43dd38c1463`（UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`），headers 805 PASS；
  - 独立代码检视第 4 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；确认 B1 修复与 6 组滚轮回归断言有效（旧实现会失败）、非阻塞处置落实、测试计数 77/77 与 38/38、release 哈希/同步/headers/docs 一致；2 项非阻塞文档事实/措辞建议已修正：ListView 行子控件措辞精确化（越出数据视口或与滚动条带相交整体隐藏、对滚动条带非裁剪、跨表头边界由数据区裁剪显示）与 CR30002 非阻塞编号 `#4 ComboBox`；同步 `release/docs` 与设计器 submodule docs（199 文件零差异）。
  - 设计器交付复检/集成复验（2027-01-01，设计器 Temp 清单记录）：**通过（无阻塞）**；移除 `App::styleRecentMenuPanel`/`RefreshOpenComboBoxScrollbars` 兜底，子菜单/ContextMenu 主题由引擎遍历验证通过；设计器同步新交付物后 Debug/Release 重建零警告，auto=2 **1736/0**、auto=1/auto=3 通过，发布包重打包通过（exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`）；设计器项 closed。
  - 独立代码检视第 5 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、`docs/`/`release/docs/`（199 文件）与 `release/`/设计器 submodule（除边界 3 项外 306 文件）零差异、`docs/schema`/`release/tools/schema` 一致、headers 805 PASS、最终 Release 哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 测试表全角括号顺手补齐。
  - 状态：引擎项 closed（实施/验证/文档/schema/发布/子模块同步、设计器 B1 修复与第 1~5 轮独立代码检视闭环；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过）；设计器项 closed，引擎项 closed。
