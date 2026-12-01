# CR20261127004 设计：通用截断文本悬停提示（Tooltip）

> 状态：**v2 已实施并交付（2026-11-28）· 引擎 closed；设计器接入待完成**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261127004（设计器 open / 引擎 closed）
> 类型：requirement（跨控件统一交互能力）
> 评审：`CornerstoneDesigner/Temp/CR20261127004_CR20261127005_设计评审意见_2026-11-27.md`（方向通过；v2 落实 occluder 收敛、expand 判定）
> 关联：CR20261127005（TreeView `label-wrap`）共用文本换行 helper；本 CR 不依赖其交付
> 边界：本文档只做引擎设计；设计器侧移除临时补丁/最终接入不在本文范围。

## 1. 问题与根因

### 1.1 现象

- 引擎已有 `truncateText`（`include/Utility.h:838`），但只有 `Label` 和 `ComboBox` 下拉项使用；多数控件直接 `drawText` 后用 clipRect 裁剪，没有省略号，也没有“悬停看完整文本”的统一机制。
- 设计器属性树使用 TreeView，长字段标签被标签列裁剪；ListView 单元格/列头、ComboBox 闭合文本/下拉项、Tab/Status/Menu/Button/Label 等都有同类问题。
- 宿主自行实现需要命中内部行/单元格并维护坐标、延迟、浮层生命周期；ListView/ComboBox 的裁剪发生在引擎绘制内部，宿主无法可靠知道“哪一项被截断”。

### 1.2 各控件现状

| 控件/部位 | 当前文本绘制 | 是否已有省略号 | 可用的命中/几何 |
|---|---|---|---|
| TreeView 节点标签 | `src/TreeView.cpp:505-516`；`label-width>0` 时 pushClipRect | 否（纯裁剪） | `hitTestRow`、行 labelX/列宽 |
| ListView 列头 | `src/ListView.cpp:739-756`，按列 clip | 否 | 列索引/列宽 |
| ListView 单元格 | `src/ListView.cpp:838-880`，按单元格 clip | 否 | 行索引/列索引/列宽 |
| ComboBox 闭合文本 | `EditBox::draw`（`src/EditBox.cpp:334-341`） | 否（文本滚动） | 闭合文本区/箭头区 |
| ComboBox 下拉项 | `src/ComboBox.cpp:867-878`，`truncateText` | 是 | `m_hoveredIndex`、item rect |
| TabControl 页签 | `src/TabControl.cpp:343-353` | 否 | `m_hoveredTab`、tabRect |
| StatusBar 段 | `src/StatusBar.cpp:349-363` | 否 | `m_hoveredItem`、hitRect |
| MenuBar 菜单项 | `src/Menu.cpp:1793-1805` | 否 | `m_hoveredIndex`、entry.hitRect |
| MenuPanel/MenuItem | `src/Menu.cpp:132-230`、`:1068-1132` | 否 | `m_hoveredIndex`、item rect |
| Button/CheckBox/Label | 内部 `Label::draw`（`src/Label.cpp:348-430`） | 仅 `enable-expand=false` 时省略号 | Label rect/hotRect |

### 1.3 根因

1. **截断信息只存在于绘制局部**：`truncateText` 的结果/裁剪宽度没有回传给统一层，宿主无法查询。
2. **没有实例级浮层与延迟管理**：现有 Popup/Dialog 是交互浮层，不能直接复用为“不参与命中/焦点”的 Tooltip。
3. **控件各自维护 hover 命中**：ListView/ComboBox/TreeView 的内部 item 命中在各自事件/绘制代码里，宿主无法低成本复制。

## 2. 目标与非目标

### 2.1 目标

1. 文本因宽度不足被裁剪/省略时，鼠标悬停显示完整文本；未截断不显示。
2. 覆盖：TreeView 节点、ListView 单元格/列头、ComboBox 闭合/下拉项、Tab 页签、StatusBar 段、MenuBar/MenuPanel 菜单项、Button/CheckBox/Label 文本。
3. 默认自动开启；提供实例级总开关、延迟、最大宽度配置。
4. 单一实例级 Tooltip 浮层；延迟约 500ms；移出/滚动/点击/失焦立即隐藏。
5. 浮层不参与命中/焦点，不阻断鼠标事件；窗口边缘自动翻转/钳制；自动换行；跟随主题/字号/缩放。
6. 同一时刻只显示一个提示；嵌套 Popup/Menu/子视口归属正确。
7. 三后端一致；不改 TextArea/EditBox 的文本滚动/输入语义。

### 2.2 非目标

- 不做 TreeView 换行（CR20261127005 独立）。
- 不做 ListView 列宽拖拽/TreeView 标签列宽拖拽（设计器已另做/另议）。
- 不新增每个控件的 `hover-tooltip` 属性；V1 只提供实例级总开关（如后续需要逐控件 opt-out，另立 CR）。
- 不做富文本/多色 Tooltip；纯文本 + 主题背景/边框/文字/字号。
- 不做触摸长按提示（V1 仅鼠标悬停；触摸可后续扩展）。
- 不改变现有截断算法与省略号外观（仅“检测到截断”时提示）。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | 每个控件在 MouseMove 中自行判断 hover + 宿主/引擎浮层 | 直观；复用现有 hover 状态 | 需为每个内部 item 增加命中复制；嵌套 Popup/遮挡/子视口归属难统一；Label 在 Button 内收不到事件 | 不采用 |
| B | **绘制期候选登记 + 实例级 Manager + 非树浮层** | 只登记实际绘制/裁剪项；几何精确；天然覆盖内部 item；遮挡可用绘制序解决 | 需要绘制代码接入 + occluder 机制；首次实现面较大 | **推荐** |
| C | 仅设计器外层自绘 | 引擎零改动 | ListView/ComboBox 内部项无法可靠获取；CR 明确不接受 | 不采用 |

**决策：B。**

理由：截断发生在绘制路径，绘制期是唯一同时拥有“完整文本、裁剪后矩形、实际绘制顺序”的位置；由 Manager 统一处理延迟/浮层/遮挡，避免各控件重复实现。

## 4. 详细设计

### 4.1 总体结构

```
Bench::draw()
  ├─ TooltipManager::beginFrame()        // 清候选/遮挡、缓存鼠标窗口坐标
  ├─ Panel::draw()                       // 各控件绘制并登记 candidate
  │    ├─ ListView/TreeView/... draw()   // 实际裁剪文本 → addCandidate(owner,key,full,textRect)
  │    ├─ Label::draw()                  // expand=false 截断 / 祖先实际裁剪 → addCandidate
  │    └─ Popup/MenuPanel/ComboBoxList   // 浮层绘制 → addOccluder(drawRect)
  └─ TooltipManager::endFrame()          // 选最上层候选 → 计时/显示/隐藏 → 绘制 overlay
```

- 新增 `include/Tooltip.h` / `src/Tooltip.cpp`：`TooltipManager` 每 `UIContext` 一个，持有唯一 overlay、候选状态、延迟/开关配置。
- overlay 是内部 `TooltipOverlay : Label`，**不加入控件树**（不参与命中/焦点/布局）；`setParent(BENCH)` 仅为继承缩放/渲染上下文，`Bench::draw` 末尾由 Manager 手动 `draw()`。
- 子视口各自有独立 `UIContext/TooltipManager`；owner 在 `activeViewport != nullptr` 时不显示 owner 层 Tooltip，避免盖住子视口。

### 4.2 候选与遮挡（绘制序）

```cpp
struct TooltipCandidate {
    Control* owner = nullptr;
    std::string key;       // 稳定 item 标识，如 "row:<id>" / "cell:<r>:<c>" / "tab:<i>"
    std::string text;      // 完整文本
    SRect rect;            // 窗口坐标（已裁剪到可见文本区）
    uint64_t seq = 0;      // 绘制顺序
};
struct TooltipOccluder { SRect rect; uint64_t seq; };
```

- `beginFrame()`：`seq=0`，清空帧候选/遮挡，缓存当前鼠标窗口坐标（优先 `debugMouseOverride`）。
- `addCandidate(...)`：仅当鼠标在当前 `rect` 内才入帧；`key` 必须跨帧稳定，不能使用临时行号（排序/展开会变）作为唯一 key。
- `addOccluder(rect)`：仅当鼠标在 `rect` 内才入帧；**只由独立浮层登记**，普通控件不登记。
- `endFrame()`：取 `seq` 最大的候选；若存在 `seq > candidate.seq` 且包含鼠标的 occluder，则视为被遮挡，隐藏。
- **遮挡来源（v2 收敛，评审问题 2）**：
  - `Popup` / `Dialog` / `ConfirmPopup` 的可见浮层矩形；
  - `MenuPanel`（MenuBar 下拉、ContextMenu、子菜单、StatusBar 弹出菜单）；
  - `ComboBoxListPanel` 下拉列表；
  - ColorPicker 等内部 Dialog/Popup 走上述同一路径。
  - **不在 `ControlImpl::beforeDraw` 为所有 `!transparent` 控件登记**：背景 alpha/圆角/半透明/图片控件会错误压制本应显示的 Tooltip；普通兄弟控件重叠低频，绘制序 `seq` 已能覆盖大部分。
- 浮层空白区必须登记 occluder；浮层内 item 的候选 `seq` 更晚，仍可正常显示。
- Tooltip overlay 自身不在树，不会自我遮挡。

### 4.2.1 按住拖动抑制

- `endFrame()` 在鼠标左键/手指按下期间不显示 Tooltip（即使候选已在 delay 前登记）；`MouseDown`/`FingerDown` 时 `dismiss()`，`MouseUp`/`FingerUp` 后重新计时。
- 依据：评审补充“按住拖动期间不应弹提示”；避免 MouseDown 已 dismiss 后按住不动超过 delay 又弹。

### 4.3 计时、显示与隐藏

- 状态：`m_activeKey/m_activeText/m_activeRect/m_hoverSince/m_visible`。
- 同 key 且 rect 位移 ≤1px：保留 `hoverSince`；否则重置并隐藏（滚动/布局移动不漂移）。
- 新 key：隐藏旧提示，`hoverSince=now`。
- `now - hoverSince >= delayMs` 且鼠标仍在 rect 内：显示。
- 无候选/被遮挡/总开关关闭：隐藏。
- `dismiss()`：立即隐藏并清空 active；下一次绘制若鼠标仍悬停，重新计时。
- 实例事件循环 `TopControl::eventLoopEntry` 在分发前对以下事件调用 `dismiss()`：
  - `MouseDown` / `FingerDown` / `MouseWheel` / `KeyDown` / `FocusLost` / `MouseLeave` / `WindowClose`。
  - 这样“点击/滚动/失焦立即隐藏”，不依赖控件各自实现。
- 鼠标离开窗口（`MouseLeave`）与窗口 resize 时隐藏；resize 后候选 rect 更新，重新计时。

### 4.4 TooltipOverlay

```cpp
class TooltipOverlay : public Label {
public:
    bool handleEvent(shared_ptr<Event>) override { return false; }
    // 不加入控件树，因此无命中路径；保留 handleEvent=false 防御
};
```

- 创建：`setParent(BENCH)`（继承缩放/渲染器，但**不** `addControl`），`setContext(ctx)`，`create()`。
- 样式：`setThemeEligible(true)`、`setThemeClasses({"tooltip"})`、`setThemeCategory(kThemeCatTooltip)`；显示前调用 `ctx->themeRuntime->applyControl(overlay.get())`，CSS `.tooltip { ... }` 可覆盖背景/边框/文字/字号/圆角/内边距；无主题时使用 `ConstDef` 默认深色样式。
- 内容：Manager 按 `maxWidth` 用共享 `wrapTextLines` 分行，`overlay->setCaption(join(lines,"\n"))`；`setRect` 后 `setVisible(true)`。
- 尺寸：`width = min(maxWidth, maxLineWidth + 2*padding)`，`height = lines*lineHeight + (lines-1)*lineGap + 2*padding`；最小宽度/高度常量保护。
- 位置：鼠标右下偏移（`TOOLTIP_CURSOR_OFFSET`）；右/下越界时翻转到左/上；最终 clamp 到当前 `UIContext` 视口（子视口内钳制）。
- 绘制：`TooltipManager::endFrame()` 直接 `overlay->draw()`，顺序在所有控件/菜单之后；overlay 无子控件、无焦点环。绘制期间 Manager 设置 `m_drawingOverlay=true`，`beforeDraw` 不把 overlay 自身登记为 occluder，也不产生候选。
- 主题/字号变化：显示前重新 apply 与分行；缩放通过 `setParent(BENCH)` 的复合缩放继承。

### 4.5 配置 ABI（实例级）

新增 C ABI（不新增 schema/PropertyNames）：

```c
int UICornerstone_SetTooltipEnabled(UIInstance inst, int enabled);      // 默认 1
int UICornerstone_GetTooltipEnabled(UIInstance inst, int* out);
int UICornerstone_SetTooltipDelay(UIInstance inst, int delayMs);        // 默认 500；0=立即
int UICornerstone_GetTooltipDelay(UIInstance inst, int* out);
int UICornerstone_SetTooltipMaxWidth(UIInstance inst, float maxWidth);  // 默认 420 逻辑 px
int UICornerstone_GetTooltipMaxWidth(UIInstance inst, float* out);
int UICornerstone_DismissTooltip(UIInstance inst);                      // 宿主主动隐藏
```

- C++ Binding `UICornerstone` 类同名封装；`Control` 无需新增方法。
- 默认自动开启，满足 CR “默认自动 + 总开关”的选项 1。
- 配置值 clamp：`delayMs` 0..10000；`maxWidth` 80..4096；非法值返回 0 保持旧值。
- `UIContext` 增加 `TooltipSettings` 与 `std::shared_ptr<TooltipManager> tooltip`；`destroy()` 在 `delete bench` 之前 reset，避免 overlay 父链悬垂。

### 4.6 文本换行 helper（与 CR20261127005 共用）

`include/Utility.h` 新增：

```cpp
std::vector<std::string> wrapTextLines(
    const std::string& text, float maxWidth,
    const std::function<float(const std::string&)>& measureFn);
```

规则：

- 先按显式 `\n` 分段；每段贪心装行。
- ASCII 优先在空格/制表符处断行；CJK/无空格文本按 UTF-8 码点逐字断行；超长单词按码点兜底。
- 行尾空白丢弃；不插入省略号（Tooltip 需要完整文本）。
- `maxWidth <= 0` 返回按显式换行拆分的结果（不无限循环）。
- 使用 UTF-8 码点边界，避免 `substr` 截断多字节字符（现有 `truncateText` 的字节二分仅用于既有省略号，不在本 CR 改造）。

### 4.7 各控件接入点

| 控件 | 接入位置 | 完整文本 | 候选矩形 | 截断判定 |
|---|---|---|---|---|
| Label（含 Button/CheckBox caption） | `Label::draw`/行测量 | `m_caption` | `mapToDrawRect(m_hotRect)` 或可见文本区 | `enable-expand=false` 且实际 truncate；或祖先 `clip-children` 实际裁剪文本矩形。**expand=true 且无祖先裁剪不登记**（v2 评审问题 3） |
| TreeView 节点 | 行绘制循环 | `node->label` | 标签列可见矩形 | `label-width>0` 且 `textW > columnRight-labelX`；`label-wrap` 开启且已完整换行时不登记 |
| ListView 列头 | 列头循环 | `column.title` | 列头 clip 内文本区 | `textW > clipW - pad - slot - sortArrow` |
| ListView 单元格 | 单元格循环 | `row.cells[c]` | 单元格 clip 内文本区 | `textW > clipW - pad - slot` |
| ComboBox 闭合文本 | `ComboBox::draw`（EditBox 绘制后） | `getText()` | 文本区（扣箭头） | 非焦点/非编辑态且 `textW > avail` |
| ComboBox 下拉项 | `ComboBoxListPanel::draw` | `items[i].label` | item 文本区 | `textW > textMaxWidth` |
| TabControl | `drawTabBar` | `tp.title` | tab 文本区 | `textW > tabW - pad - slot` |
| StatusBar | 段绘制循环 | `item.text` | `hitRect` 文本区 | `textW > hitW - pads - slot` |
| MenuBar | `MenuBar::draw` | `entry.caption` | `hitRect` | `textW > hitW` |
| MenuItem | `MenuItem::draw` | `m_caption` | 文本区（扣 shortcut/arrow） | `textW > avail`；shortcut 不单独提示 |

- 所有候选 rect 必须是**窗口坐标**，并与事件坐标同口径；子视口使用其 `Bench` 的变换。
- 控件只在实际绘制且可见/未完全裁剪时登记；滚出视口的行不登记。
- **expand 判定（v2 评审问题 3）**：
  - `Label::m_enableExpand=true` 时自身不做宽度截断，文本可完整溢出；即使测量宽 > Label rect，也**不登记**（避免“看得见却弹提示”）。
  - `enable-expand=false` 且 `computeLineOffsets` 实际发生 truncate → 登记完整 caption。
  - Button/CheckBox 的内嵌 Label 仅在父/祖先 `clip-children` 实际裁剪文本矩形时登记；不把 Button caption 改为 `enable-expand=false`（另立视觉 CR）。
  - TreeView/ListView 等控件自己的 cell/column clip 属于实际裁剪，按各自规则登记。
- 编辑器/输入态排除：EditBox/TextArea 不接入；ComboBox 处于编辑/聚焦滚动时跳过闭合文本提示。

### 4.8 遮挡、Popup/Menu 与子视口

- Popup/Dialog 背景由 `beforeDraw` 登记 occluder；MenuBar/MenuPanel 显式登记；ComboBox 下拉面板走 `beforeDraw`。
- 子菜单绘制在父菜单之后，候选/遮挡顺序自然正确。
- 子视口：独立 Manager；owner 在 `activeViewport != nullptr` 时 `canShow()==false`；子视口 Manager 只处理自己的 Bench。
- 多实例：每个 `UIContext` 独立配置/overlay，互不影响；窗口失焦只隐藏当前实例。

### 4.9 性能

- 绘制期只在鼠标命中候选矩形时入帧，未悬停控件零额外分配。
- 截断判定需要一次 `measureText`；多数控件本就测量/绘制文本，可复用测量结果（如 ListView/TreeView 已有 `measureText` 调用则缓存）。
- `wrapTextLines` 仅在显示 Tooltip 时执行；同 key 文本/宽度不变时缓存分行结果（Tooltip 自身缓存，`maxWidth`/字号/主题变化失效）。
- occluder 每可见控件一次矩形命中，开销 O(可见控件数)，可接受；只在鼠标所在窗口帧。
- 不在 `update` 每帧遍历全树做文本测量。

## 5. 兼容性与风险

| 风险 | 说明 | 处理 |
|---|---|---|
| 绘制代码侵入 | 多控件需加候选登记，遗漏会导致某些项无提示 | 测试矩阵逐控件覆盖；未登记不改变原绘制 |
| 遮挡误判 | 浮层空白区需压制下层；普通控件半透明/圆角不应误压制 | v2 只登记 Popup/Dialog/MenuPanel/ComboBoxListPanel 等浮层；T10 覆盖 Popup/Menu |
| expand=true 误报 | 文本完整溢出但未裁剪时弹提示 | v2 不登记；仅 expand=false 实际 truncate 或祖先 clip-children 实际裁剪；T6/T7 |
| Tooltip 自身挡事件 | 若加入控件树会被 dispatch/covered 逻辑命中 | overlay 不 addControl，手动绘制；T9 覆盖点击穿透 |
| 主题/缩放 | 非树 overlay 不走主题遍历 | 显示前 `ThemeRuntime::applyControl`；父 BENCH 继承缩放；T13 |
| 子视口归属 | owner 可能盖住子视口 | `activeViewport` 门控 + 独立 Manager；T12 |
| 性能 | 大量 Label/行测量 | 复用测量；仅在鼠标命中时入帧；T16 规模冒烟 |
| CR005 交互 | 换行后不再水平截断 | TreeView 在 wrap 且完整换行时不登记候选；见 CR005 设计 |

## 6. 测试计划

新增 `test/test_cr_tooltip.cpp`（三后端），并补 helper 单测。

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | `wrapTextLines`：英文单词、CJK、超长单词、显式 `\n`、零宽 | 行宽 ≤ maxWidth；无多字节截断；不丢文本 |
| T2 | ListView 长单元格 + 长列头 | 悬停显示完整文本；未截断不显示 |
| T3 | ComboBox 闭合长文本 + 下拉长项 | 两处均可提示；编辑/聚焦时不弹闭合提示 |
| T4 | TreeView 长节点（wrap 关） | 提示完整 label；滚出/折叠后隐藏 |
| T5 | Tab/Status/MenuBar/MenuItem 长文本 | 各入口提示正确；shortcut 不误报 |
| T6 | Button/CheckBox/Label 长 caption（expand=false） | 实际 truncate 时提示完整文本；短文本不弹 |
| T17 | expand=true 判定 | 文本溢出但未裁剪不弹；祖先 clip-children 实际裁剪时弹 |
| T7 | 延迟：setDelay(0/50/500)，移入/移出 | 到时才显示；移出立即隐藏；同项移动不重置 |
| T8 | 点击/滚轮/键盘/失焦 | 立即隐藏；点击仍命中下层控件 |
| T9 | Tooltip 不拦截点击 | 浮层覆盖区域点击落到下层/原控件 |
| T10 | Popup/Menu 遮挡 | 弹层空白区不弹下层提示；弹层内长项可弹 |
| T11 | 子视口/多实例 | 只显示活动视口/对应实例；互不串扰 |
| T12 | 主题 `.tooltip` + 缩放/DPI | 背景/边框/文字/字号/圆角/缩放正确；边缘翻转/钳制 |
| T13 | 总开关/最大宽度 | 关闭后全不弹；maxWidth 生效；非法配置保持旧值 |
| T14 | Binding | `SetTooltipEnabled/Delay/MaxWidth/Dismiss` 与 C ABI 一致 |
| T15 | 三后端全量 | 本测试通过；`run_regression.sh` 无 FAILED |
| T16 | 性能冒烟 | 大量截断 Label/行时无每帧全树测量；无持续分配增长 |
| T18 | 按住拖动抑制 | MouseDown 后按住超过 delay 不弹；抬起后重新计时 |
| T19 | occluder 收敛 | Popup/Dialog/MenuPanel/ComboBoxList 空白区压制下层；普通半透明/圆角控件不误压制 |

- 测试使用 `UICornerstone_Debug_SetMousePosition`（Debug）+ `setDelay(0/10)` + 连续 draw 帧；通过内部 `TooltipManager` 查询可见文本/rect；Release 仅验证 API 与不崩溃。
- 既有 `test_label`/`test_listview`/`test_treeview`/`test_combobox`/`test_menu*`/`test_statusbar`/`test_tabcontrol` 回归。

## 7. 文档、手册与交付计划

1. `docs/controls/{label,button,checkbox,listview,combobox,treeview,tabcontrol,statusbar,menu}.html`：说明悬停完整文本、默认开启、实例开关/延迟/最大宽度。
2. `docs/appendix/capi.html`、`docs/appendix/binding.html`：新增 4 个实例 ABI 与示例。
3. `docs/advanced/theme.html`（或主题章节）：`.tooltip` 类样式键（background/border/text/font-size/corner-radius/padding）。
4. `docs/schema/declarative-ui.schema.json`：无结构变更（实例配置不是布局属性）；`validate_layout --strict` 仍须 PASS。
5. `README.md`：测试清单与 Tooltip 能力简述。
6. `design/API_Mapping_Table.md`：新增“实例级 Tooltip 配置”小节（不属于控件属性）。
7. 截图：`docs/assets/controls/tooltip-overview.png`（截断文本 → 悬停浮层；含边缘翻转/主题）；示例布局/主题 JSON 存入 `testing_scripts/shot_layouts/`，可复现生成。
8. 交付：三后端 Debug/Release、全量回归、Release DLL SHA256、`release/` → `subModules/UICornerstone`。

## 8. 评审结论（v2）

1. **默认自动 + 实例总开关**：设计器接受；无逐控件 opt-out；Release Notes/手册标注默认开启属于行为变化，关闭用 `SetTooltipEnabled(0)`。
2. **occluder 范围**：设计器要求收敛为浮层/顶层遮挡；v2 已改为仅 Popup/Dialog/MenuPanel/ComboBoxListPanel 等浮层登记，不在所有 `ControlImpl::beforeDraw` 登记。
3. **expand 判定**：设计器不接受“测量宽即提示”；v2 已改为 `enable-expand=true` 不登记，仅 `expand=false` 实际 truncate 或祖先 `clip-children` 实际裁剪时登记；不改 Button caption 省略号行为。
4. **菜单 shortcut**：设计器接受只提示 caption，不单独提示 shortcut。
5. **ComboBox 编辑态**：设计器接受跳过闭合文本提示；同时排除 ListView 内联编辑/TextArea/EditBox 等输入态。
6. **默认值**：500ms / 420 逻辑 px 接受；浮层位置 clamp 时预留 8~16px 边距。
7. **覆盖范围**：完整列表接受；设计器最低优先级最高为 TreeView，其次 ListView/ComboBox/Button/Label，Tab/Status/Menu 可后补。
8. **按住拖动**：设计器补充“按住拖动期间不弹”；v2 已加 pointer-down 抑制。
9. **CR005 协同**：wrap 完整换行不弹，异常裁剪/`label-wrap-max-lines` 超限时由 CR004 兜底。

## 9. 实施与验证

- 实现：新增 `include/Tooltip.h` / `src/Tooltip.cpp`；`UIContext::tooltip` 实例级 Manager + 非树 `TooltipOverlay`（Label）；`Bench::draw` begin/end；事件泵按下/滚轮/失焦 dismiss。
- 接入：TreeView 行、ListView 列头/单元格、ComboBox 闭合/下拉项、Tab/Status/MenuBar/MenuItem、Label（expand=false 或祖先 clip）；`enable-expand=true` 不登记；Popup/Dialog/ContextMenu/MenuPanel/ComboBoxListPanel 登记 occluder。
- 配置：`UICornerstone_Set/GetTooltipEnabled/Delay/MaxWidth`、`DismissTooltip` + Binding；默认开启/500ms/420；无 schema/PropertyNames 结构变更。
- 验证：`test_cr_tooltip` SDL3 Debug **19/19**、SFML/raylib **19/19**；Release SDL3 API/无崩溃 **7/7**；SDL3 全量回归无 FAILED；`validate_layout --strict` PASS。
- 主题/手册：`.tooltip` 类、C ABI/Binding 附录、控件页说明、`docs/assets/controls/tooltip-overview.png`（实际引擎渲染）已更新。
- 交付：Release DLL SHA256 `d5835b285f1f12bda16acd64c84380887b5f3c3317d554fd43171bbcb7ee63e1`；已同步 `release/` 与 `subModules/UICornerstone`。

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-27 | 初版：现状/根因；方案 A/B/C；绘制期候选 + 遮挡 + 实例 Manager + 非树 overlay；实例 ABI；逐控件接入；共享换行 helper；测试 T1~T16 |
| v2 | 2026-11-27 | 按设计评审：occluder 收敛为浮层；expand=true 不登记（仅实际 truncate/祖先 clip）；按住拖动抑制；新增 T17~T19；明确默认开启/Release Notes、菜单 shortcut、编辑态、覆盖优先级 |
| v2 实施 | 2026-11-28 | 落地 Tooltip Manager/overlay/逐控件接入/实例 ABI；三后端 19/19、SDL3 全量/strict PASS、Release 交付 |
