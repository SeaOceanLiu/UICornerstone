# CR20261223001 设计：TabControl 尾部槽 `trailingControl`（对称 leadingControl）与页签溢出滚动

> 历史键/口径说明（CR20261223003）：本文的旧键 `tab-indicator-color` 已硬改名 `tab-scrollbar-thumb-color`（旧键废弃、无别名）；滚动条外侧边/常驻显示口径已由 CR20261223003 更新为页签条内缘悬浮默认隐藏，选中指示条已取消；其余尾部槽/ensure-visible/交互规则继续有效。

> 状态：**已实施（2026-12-23 设计 v1.1 经设计器复核通过后引擎实施/自检完成；设计器 2026-12-23 联调 closed、2026-12-24 复验通过；引擎项 closed / 设计器项 closed）**
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261223001（设计器 closed / 引擎 closed）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261223001（引擎分析记录）
> 类型：requirement（TabControl 页签槽与多页签溢出访问能力缺口）
> 关联：`design/CR20261121001_Declarative_Slot_Controls_Design.md`（leadingControl 槽体系）、CR20261126002（Tab/Status 槽运行期 interactive）、CR20261127004（页签标题截断 Tooltip）、`docs/controls/tabcontrol.html`
> 评审意见：`D:/GitSpace/CornerstoneDesigner/Temp/CR20261223001_设计器评审意见.md`（v1.0 主体通过、需修订：缺页签总宽溢出处理；Q1~Q4 及实现注意点已确认；§6 v1.1 **复核通过（无阻塞项）**，确认 §7 五项实现口径及非阻塞实施提醒，见 §3.3/§3.5/§6）

## 1. 问题与现状

### 1.1 缺口

- `TabControl` 的每页数据 `TabPage`（`include/TabControl.h:17-23`）当前只有：
  - `leadingControl` + `leadingInteractive`：页签前置槽控件；JSON 键 `tabs[].leadingControl`（`kJsonLeadingControl`）。
  - 没有 `trailingControl` / 尾部槽字段、JSON 键、C ABI/Binding 或几何/命中逻辑。
- 设计器中央工作区页签需要将文件关闭按钮放在页签尾部（符合常见标签页习惯）。当前设计器以宿主覆盖 Button + `TabGetItemRect` 自行定位来模拟，需自己预留标题尾部空间、维护位置与点击拦截；多标签、主题、缩放/重排时不如原生槽稳定（CR20261223001 提交说明）。
- **多页签溢出**：现有 `TabControl::relayout` 按全部页签自然宽度/高度顺序排列，没有滚动视口、滚动偏移、滚动条或 ensure-visible；页签总尺寸超过 `TabControl` 的页签条范围时，右侧（Top/Bottom）或下方（Left/Right）页签及其槽会落到控件可视区域外，用户无法访问。v1.0 将溢出列为 non-goal，设计器评审指出这是必须在本 CR 内补齐的阻塞项。

### 1.2 现有 leading 契约（必须对称复用）

- 数据：`TabPage::leadingControl`（`shared_ptr<Control>`）与 `TabPage::leadingInteractive`（默认 `false`）。
- JSON（`LayoutParser::parseTabControl`，`src/LayoutParser.cpp:1080-1140`）：`tabs[]` 对象解析 `title`、`icon`（legacy Actor）、`page`、`leadingControl`（`parseSlotControl` 递归解析控件 JSON；成功挂树后 `setTabLeadingInteractive(idx, true)`；与 `icon` 并存时声明式优先并 warning）。
- 布局（`TabControl::relayout`，`src/TabControl.cpp:206-287`）：
  - `slot = m_fontSize * kBarFontRatio`；`slotOwnScaleX(host, slot) = slot.scaleXX / host.scaleXX`；
  - 页签宽度 `w = titleW + 2*padding + (leading ? slot*ownScale + kIconTextGap : 0)`；
  - 文字起点 `tab.left + padding + (leading ? slot*ownScale + kIconTextGap : 0)`；
  - leading rect = `tab.left + padding`，垂直居中 `tab.top + (tab.height - slot)/2`；
  - Left/Right 竖排：页签宽取全局最大，每页 tab 宽 = bar 宽，leading 靠左。
- 命中/事件（`TabControl::handleEvent`，`:384-459`）：`hasPos` 事件先按槽 `isContainsPoint` 定向 `dispatchToChild` 一次；`leadingInteractive==true` 时在 `MouseDown` 后直接 `return true` 抑制页签切换（`MouseUp` 复位 pressed 后 return），`false`（legacy）时派发后继续宿主页签点击/切换逻辑。
- C ABI（`include/UICornerstoneAPI.h:862-866`、`src/UICornerstoneAPI.cpp:2866-2884`）与 Binding（`binding/include/UICornerstone.h:263-264`、`binding/src/UICornerstone.cpp:616-625`、`DynamicApi` 表）：
  - `UICornerstone_TabSetTabLeadingControl(inst, tab, index, handle)`
  - `UICornerstone_TabSetTabLeadingInteractive(inst, tab, index, interactive)`
  - Binding `TabSetTabLeadingControl(Control& tab, int index, Control& ctl)` / `TabSetTabLeadingInteractive(Control& tab, int index, bool interactive)`；后者的 `DynamicApi` 缺符号返回 false。

## 2. 目标与非目标

**目标**

1. 为 `TabPage` 增加 `trailingControl` + `trailingInteractive`（默认 `false`），语义、所有权、生命周期与 leading 对称；
2. JSON 支持 `tabs[].trailingControl`（递归控件对象，`parseSlotControl`；声明式设置 `trailingInteractive=true`）；
3. 新增 C ABI `UICornerstone_TabSetTabTrailingControl` / `UICornerstone_TabSetTabTrailingInteractive` 与 C++ Binding 同名封装；
4. 页签布局在 leading/title/trailing 共存时严格按 `leading - title - trailing` 排列，宽度为两侧槽预留，标题起点/可用右界正确，尾部槽靠右内边距且随标题/位置/重排/删除/缩放同步；
5. 声明式槽或 `trailingInteractive=1` 时点击尾部槽：事件只派发给槽控件一次，不切换页签、不置宿主 pressed；`0`（legacy/CABI 默认）保持与 leading legacy 一致的“派发后仍可触发页签切换”；
6. 重排（moveTab）、关闭/移除页、插入页、改标题、重建/销毁、切页后，槽的 parent/rect/状态/所有权正确，无泄漏、无悬垂、无重复派发；
7. **页签条溢出滚动（本 CR 新增，保留自然宽度）**：
   - 页签保持自然宽度，不缩放、不加省略号、不设固定最大宽度；无溢出时布局/行为/视觉与现版完全一致、不显示滚动条；
   - Top/Bottom 溢出时在页签条外侧边显示细长水平滚动条；Left/Right 溢出时对称显示细长垂直滚动条；
   - Top/Bottom 横向滚动偏移统一为 `m_tabScroll`（逻辑像素，`[0,maxScroll]`）；Left/Right 复用同一滚动偏移按竖直方向平移；页签背景/标题/leading/trailing 槽/命中/裁剪/`TabGetItemRect` 全部应用该偏移；槽不得绘制/命中到页签条视口之外；
   - 支持滑块按住拖动、点击轨道翻页定位、页签条区域滚轮滚动（不切换页签/不置 pressed/不污染焦点）；
   - 选中页签在点击、键盘导航、程序化切换、新增/关闭、改标题、resize/缩放、重排后自动 ensure-visible；
   - `TabGetItemRect` 返回应用滚动偏移后的当前视觉局部矩形（允许部分/全部超出裁剪区域）；无溢出时保持原语义；
8. 三后端（SDL3/SFML/raylib）构建、主题、缩放、焦点/命中/旧布局/旧 DLL 兼容回归通过；同步 `PropertyNames.h` JSON 常量、schema/validator、文档与发布副本。

**非目标**

- 不改变 leadingControl 现有 API/语义（除本设计明确的共享校验/辅助重构）；不支持 trailing legacy `icon`；
- 不引入固定最大页签宽度、标题省略号、页签多行换行、拖拽平移惯性/动画；
- 不实现页签水平滚动 API 的新 C ABI/Binding 滚动位置 getter/setter（滚动由交互驱动；仅内部状态 + `TabGetItemRect` 视觉语义；如需程序化滚动另议）；
- 不增加滚动条颜色 JSON/属性键（复用现有 tab 配色键，见 §3.4）；
- 不新增运行时属性键（不提供 `SetPtr("trailing-control")`/`GetPtr`；与 leadingControl 一致，仅 JSON 槽 + 专用 C ABI/Binding 方法）；
- 不改 `TabGetItemRect` 在无溢出时的结果；不改 `moveTab`/`currentIndex`/页面显隐/键盘导航/focus boundary 语义；
- 不改其他槽控件（ListView/StatusBar/MenuItem/TreeView/ContextMenu）及组件模板等无关能力。

## 3. 方案

### 3.1 数据模型（`include/TabControl.h` / `src/TabControl.cpp`）

```cpp
struct TabPage {
    std::string title;
    std::shared_ptr<Control> page;
    std::shared_ptr<Control> leadingControl;
    bool leadingInteractive = false;
    std::shared_ptr<Control> trailingControl;   // CR20261223001：末尾槽（宿主拥有，挂树）
    bool trailingInteractive = false;            // 声明式=true（命中抑制页签切换）；CABI legacy=false
    SRect tabRect;                              // 当前视觉局部矩形（含已应用 m_tabScroll；无溢出与旧版一致）
};
```

`TabControl` 新增公开方法（与 leading 对称）：

- `void setTabTrailingControl(int index, std::shared_ptr<Control> ctl);`
- `void setTabTrailingInteractive(int index, bool interactive);`

`TabControl` 新增私有滚动状态（均逻辑局部坐标）：

- `float m_tabScroll = 0.0f;`（统一逻辑滚动偏移，按当前方向作用于 X 或 Y）
- `float m_maxTabScroll = 0.0f;`
- `SRect m_tabBarRect;`（页签条视口/裁剪区域，由 `position` 决定）
- 每个 tab 的未滚动内容布局位置/宽度（可由 `m_tabs[i].tabRect` + `m_tabScroll` 逆推或独立缓存，实现时保证 `tabRect` 始终为视觉矩形；不改变 `TabPage` 外部可见语义）
- 滚动条几何：`SRect m_scrollTrackRect; SRect m_scrollThumbRect;`（视觉局部坐标，随布局/滚动更新）
- 拖动/悬停状态：`bool m_scrollDragging = false; float m_scrollDragOffset = 0.0f; bool m_scrollThumbHovered = false;`
- 常量（控件局域文件级具名，非魔鬼数字）：
  - `kTabScrollBarThickness = 5.0f`（细长条厚，4~6 逻辑 px 建议值取 5）
  - `kTabScrollBarMinThumb = 24.0f`（最小滑块长度）
  - `kTabScrollWheelStep = 48.0f`（滚轮每格逻辑滚动量，三后端一致）
  - 复用已有 `kIconTextGap = 4.0f` 作为槽/标题间距、`m_padding = 8.0f` 作为条内留白。

`TabPage` 拷贝/移动（`moveTab` 的 `TabPage tp = m_tabs[from]`）自动携带两个新字段；`getTabs()` 只读访问可查看槽字段；`tabRect` 语义为“当前视觉局部矩形”。

### 3.2 JSON / `LayoutParser`（`src/LayoutParser.cpp`）

- `PropertyNames.h` 新增 JSON-only 常量 `kJsonTrailingControl = "trailingControl"`（紧邻 `kJsonLeadingControl`，无运行时属性映射）。
- `parseTabControl` 在 `addTab` 后（与 `leadingControl` 同一 tab 解析段）：
  1. 若 `tj` 含 `"trailingControl"` 且为 object：调用 `parseSlotControl(tj[kJsonTrailingControl], "tab-control trailingControl")`；成功则 `tc->setTabTrailingControl(idx, slot); tc->setTabTrailingInteractive(idx, true);`（声明式槽默认 interactive=1）；失败/缺 `type` 时 `parseSlotControl` 记录 warning 并跳过，不阻断 tab 加载。
  2. `trailingControl` 为非 object/空值：schema/validator 对非法类型报错；运行期容错跳过并 warning（不崩溃）。
  3. `title`、`page`、`icon`、`leadingControl` 处理顺序不变；trailing 与 leading/icon 独立，无互斥；同一个 tab 可同时有 leading + trailing + legacy icon（icon 被 leading 优先覆盖的旧规则不变）。
- `parseSlotControl` 复用现有递归 `parseControl`、`max-nest-depth` 守卫、`adoptContext`、主题通用能力；槽控件可为任意已注册 Control（Button/CheckBox/Label/Image/Shape 等）。
- 槽控件解析后挂树：`addControl(ctl)`、`ctl->setContext(getContext())`、上下文已就绪时 `ctl->create()`（对称 `setTabLeadingControl`）；槽控件 id 正常进入 id 表；设计器侧派生布局重复 id 校验需把 `tabs[].trailingControl` 纳入递归（见 §6）。

### 3.3 生命周期与所有权

与 `leadingControl` 完全对称：

- **替换** `setTabTrailingControl(index, ctl)`：
  - 越界/无效 index 直接忽略；
  - 旧槽存在且与 ctl 不同：`old->setFocused(false)`、`removeControl(old)`、替换；旧槽 shared_ptr 由调用方/其它 owner 决定是否保活，TabControl 不再持引用；
  - 新槽 `ctl` 非空：`addControl(ctl)`、`setContext(getContext())`、`getContext()` 就绪时 `create()`；
  - 每次设置（含同槽重设/清空）将 `trailingInteractive=false`（legacy）；声明式 parser 随后显式置 true；与 leading CR20261126002 约定一致；
  - `ctl == nullptr` 清空槽；设置/替换触发 `relayout()`（宽度变化 + scroll clamp + ensure-visible）。
- **删除页** `removeTab(index)`：对 trailing 槽执行 `setFocused(false)` + `removeControl` + reset（leading 同样），再擦除 `TabPage`；`TabRemovePage` 的 page 保活池逻辑不变，槽不是页池成员；删除后 clamp scroll、更新滑块、ensure current-visible。
- **重排** `moveTab(from,to)`：整 `TabPage` 迁移（含 trailingControl/trailingInteractive）；不重建、不重挂槽；重排后 `relayout` 更新所有 tab/slot rect、clamp scroll、ensure-visible；`currentIndex` 映射保持既有实现。
- **`insertTab` / `addTab`**：新页 trailing 为空；已有页槽不受影响；新增触发 relayout + scroll clamp + ensure-visible（首 tab 选中逻辑不变）。
- **`setTabPage` / `applyCurrentPage` / 切页**：不清槽；切页仅修改 page rect/visible，槽始终跟随页签条显示（是否在视口内由滚动偏移决定）。
- **拖动状态清理**：`m_scrollDragging` 在 MouseUp / FocusLost / 窗口失焦通知 / 控件隐藏或禁用 / 清空页签 / 重建布局失去滚动条时复位，避免残留拖动；槽替换/删除不持有拖动句柄。**OS 窗口失焦注意（2026-12-23 复核提醒）**：当前主循环收到 OS `FocusLost` 时不一定向控件派发 `EventType::FocusLost`，需在窗口/实例失焦通知路径显式通知当前活动 TabControl 取消滚动条拖动并释放捕获（不依赖控件 FocusLost 事件一定到达）；拖动过程中若发生标题/字号/布局/resize 变化，以 `m_scrollDragging` 当前捕获点/最新轨道几何重新计算 `grabOffset`（或直接取消拖动并复位），避免滑块跳变/越界。
- **销毁**：继承 `ControlImpl` 子控件释放；槽在 `m_children` 与 `TabPage` 各持一份 shared_ptr，TabControl 析构释放；无悬挂 raw parent。
- **焦点**：`setTabTrailingControl` 替换/移除、`removeTab` 时清旧槽 focused；交互槽内部控件可自行获得焦点，不强制转移焦点到 TabControl（见 §3.6）。

### 3.4 布局与几何（`TabControl::relayout` + 滚动视口）

定义（与 leading 同公式，沿用 `slotOwnScaleX` 避免宿主/槽缩放重复相乘）：

- `slot = m_fontSize * kBarFontRatio`（逻辑槽边长）；
- `leadSpan = leadingControl ? slot * slotOwnScaleX(this, leadingControl) : 0`；
- `trailSpan = trailingControl ? slot * slotOwnScaleX(this, trailingControl) : 0`；
- `leadExtra = leadingControl ? leadSpan + kIconTextGap : 0`；
- `trailExtra = trailingControl ? trailSpan + kIconTextGap : 0`（槽与标题间距复用 `kIconTextGap=4`，不新增魔鬼数字）。

**无槽/单槽/双槽页签自然宽度**：

- 每页自然宽度 `w_i = titleNaturalWidth_i + 2*m_padding + leadExtra_i + trailExtra_i`；标题自然宽度测量沿用现 `relayout` 的字体/估算逻辑（未就绪时 fallback 不变）。
- **Top / Bottom（横排）**：
  - `x` 从 `m_padding` 开始依次累加 `w_i`（内容坐标，未减滚动）；
  - 未滚动内容坐标 `contentX_i`；视觉 `tabRect = SRect(contentX_i - m_tabScroll, bar.top, w_i, bar.height)`；
  - 标题绘制起点（视觉局部）：`tab.left + m_padding + leadExtra_i`；
  - 标题可用右界（视觉局部，仅 Tooltip/裁剪判定）：`tab.right - m_padding - trailExtra_i`；
  - leading rect：`left = tab.left + m_padding`，`width = slot`，`top = tab.top + (tab.height - slot)/2`，`height = slot`；
  - trailing rect：`left = tab.right - m_padding - trailSpan_i`，`width = slot`，`top = tab.top + (tab.height - slot)/2`，`height = slot`；
    - `width/height` 与 leading 相同为逻辑 `slot`；子槽自身 `scale` 由 `slotOwnScaleX` 计入视觉宽度，`trailSpan` 已乘该比例一次，`left` 以视觉宽度右对齐；父/子 scale 不重复相乘；纵向居中沿用 leading 现有公式。
  - 从左到右可见顺序：`leading（含 gap）→ title → trailing（含 gap）`；无槽时与原布局逐像素一致。
- **Left / Right（竖排）**：
  - 页签条宽 `barW = max(kMinBarWidth, max_i(w_i))`（与现版一致；溢出滚动仅在纵向，不改变条宽）；
  - 每页 `tabRect = SRect(bar.left, contentY_i - m_tabScroll, barW, tabH)`，`tabH = fontSize*kBarFontRatio + 2*padding`；未滚动内容 `contentY_i` 从 `m_padding` 起按 `tabH` 累加；
  - leading 左 `tab.left + m_padding`，trailing 右 `tab.right - m_padding - trailSpan`，二者垂直居中 `tab.top + (tab.height - slot)/2`，高宽均逻辑 `slot`；
  - 标题起点 `tab.left + m_padding + leadExtra`，标题区右界扣除 `trailExtra`，文字不旋转；
  - content rect/页显隐计算不变。

**溢出测量与滚动范围（新）**：

- 页签条视口 `bar` 沿用现方向公式：Top/Bottom `bar = SRect(0, 0, fullW, barT)` / `SRect(0, fullH-barT, fullW, barT)`；Left/Right `bar = SRect(0, 0, barW, fullH)` / `SRect(fullW-barW, 0, barW, fullH)`。
- `viewportLen = (Top/Bottom) ? bar.width : bar.height`；
- `contentExtent = m_padding + Σ(沿滚动轴的页签尺寸)`：
  - Top/Bottom：`Σ w_i`；Left/Right：`Σ tabH`；
- `m_maxTabScroll = max(0.0f, contentExtent - viewportLen)`；
- `m_tabScroll = clamp(m_tabScroll, 0, m_maxTabScroll)`；`m_maxTabScroll <= 0` 时强制 `m_tabScroll = 0` 且不显示/不命中滚动条；无溢出时所有几何/绘制保持原版（滚动条不绘制、不占命中、`tabRect` 与旧版相同）。
- 滚动偏移单位为逻辑像素（非放大像素）；所有 layout/标题/槽/hit 在逻辑坐标应用后由 `getDrawRect`/`sx/sy` 统一映射到屏幕；缩放改变不重新换算滚动值，只缩放视觉；`maxScroll` 按逻辑视口计算（no double scale）。
- 每次 `relayout()` 先计算所有自然尺寸/内容坐标/内容总长、`maxScroll`、clamp scroll、执行 `ensureCurrentTabVisible()`，再应用视觉 `tabRect` 与槽 `setRect`（槽 rect 始终为当前视觉局部 rect，含滚动偏移）。

**滚动条 UI 几何（新）**：

- 仅 `m_maxTabScroll > 0` 时显示：
  - Top/Bottom：水平细长条，厚度 `kTabScrollBarThickness`（默认 5 逻辑 px），放在页签条**外侧边**的 `m_padding` 留白内（Top 条贴页签条上缘 `bar.top`，Bottom 条贴下缘 `bar.bottom - thickness`；避免遮挡选中指示条/文字/槽）；轨道沿滚动轴从 `bar.left + m_padding` 到 `bar.right - m_padding`。
  - Left/Right：垂直细长条，厚度 5 逻辑 px，放在页签条外侧边（Left 贴 `bar.left`，Right 贴 `bar.right - thickness`）；轨道沿竖直轴从 `bar.top + m_padding` 到 `bar.bottom - m_padding`。
  - `m_padding=8 > thickness=5`，条与最近槽/标题/指示条至少保留 3 逻辑 px 间距（不重叠标题/槽/选择指示条交互区）。
  - 轨道长度 `trackLen = (Top/Bottom ? bar.width - 2*m_padding : bar.height - 2*m_padding)`，若 `<=0` 不绘制滚动条（极端小尺寸；仍可滚轮/程序化 ensure 访问；不崩溃）。
- 滑块长度：`thumbLen = clamp(trackLen * viewportLen / contentExtent, min(kTabScrollBarMinThumb, trackLen), trackLen)`；
- 滑块位置：`thumbTravel = max(0, trackLen - thumbLen)`；`thumbStart = trackStart + (m_maxTabScroll > 0 ? m_tabScroll / m_maxTabScroll * thumbTravel : 0)`；水平/竖直分别沿 X/Y。
- 绘制：均先 `pushClipRect(bar viewport)`，滚动条在页签底/槽之后绘制（避免被背景覆盖）；绘制与命中均按 `sx/sy` 把逻辑 rect 映射到屏幕；颜色沿用 TabControl 现有配色键，不新增 schema/属性键：
  - 轨道：`m_hoverTabColor`（`tab-hover-background`）；
  - 滑块常态/悬停/拖动：`m_indicatorColor`（`tab-indicator-color`），拖动中可保持同色（遵循主题配色）。
- 滚动条不参与焦点/键盘焦点环；自身不持有子控件、不注册 tab tooltip；`m_scrollThumbHovered` 由 MouseMove 在滑块内更新。

### 3.5 滚动行为、裁剪与 ensure-visible

**统一滚动应用**：

- `applyTabScroll(newScroll)`（内部）：`newScroll = clamp(newScroll, 0, m_maxTabScroll)`；若变化则更新 `m_tabScroll`，重算所有 `tabRect` 与 leading/trailing 的 `setRect`（视觉局部 = 内容坐标 - 偏移）、滚动条 thumb 位置；清 `m_hoveredTab`（下次 MouseMove 再判定）；不改变 `currentIndex`/页面显隐/焦点/回调。**重入保护**：`relayout`/`ensureCurrentTabVisible`/`applyTabScroll` 共用内部重入守卫（如 `m_inScrollLayout` 标志），`applyTabScroll` 只更新视觉几何/槽 rect/thumb/命中缓存，不触发文本重测、不递归调用 `relayout`；`ensureCurrentTabVisible` 只计算目标偏移并调用 `applyTabScroll`；`relayout` 完成自然尺寸/`m_maxTabScroll`/槽 rect/滚动条几何后，末尾执行一次 clamp + ensure，期间由子调用触发的 layout 请求合并到本次结束处理，避免递归/重复 setRect。
- 裁剪：`m_tabBarRect`（bar）为页签条视口；`drawTabBar` 绘制的页签背景/选中指示/标题/滚动条均限制在 bar 内；槽控件绘制也限制在 bar 内：
  - `TabControl::draw()` 分离“非槽子控件（页面）”与“页签槽控件”：页面按原顺序正常绘制不裁剪；leading/trailing 槽在 `pushClipRect(barScreenRect)` 内逐个绘制（仅在槽视觉 rect 与 bar 视口有交集时绘制，完全在视口外的不绘制），`popClipRect`；避免 `ControlImpl::draw()` 重复绘制槽。
  - 槽 Tooltip 候选不得越出页签条视口：槽绘制前如与视口相交，其 Tooltip 候选 rect 需裁剪到 bar 视口（实现可在 TooltipManager 提供当前 clip 交集/或在 TabControl 绘制槽时传入裁剪范围；标题 Tooltip 同样裁剪到视口）。
- 命中：所有局部命中判定先将屏幕坐标逆变换为逻辑局部坐标（`(screen - drawRect.left)/sx`、`/sy`）；槽 `isContainsPoint` 命中且局部点位于 bar 视口内（且不在滚动条带）才有效；完全滚出视口的页签/槽不命中，部分可见的按可见部分命中。

**`TabGetItemRect` 语义（更新）**：

- `UICornerstone_TabGetItemRect` / Binding `TabGetItemRect` 返回 `m_tabs[index].tabRect`，即**应用 `m_tabScroll` 后的当前视觉局部矩形**（局部逻辑坐标）；允许部分或全部超出 bar 视口（调用方可据 bar 视口裁剪/判断可见性）；无溢出时 `m_tabScroll=0` 与旧版结果完全一致。同步更新 `include/UICornerstoneAPI.h` 注释与文档。

**Ensure-visible**：

- 算法：取当前页（`m_currentIndex` 有效）未滚动内容区间 `[start, end]`（Top/Bottom 为 X，Left/Right 为 Y）；视口当前 `[m_tabScroll, m_tabScroll + viewportLen]`：
  - 若 `start < m_tabScroll` → `newScroll = start`；
  - 否则若 `end > m_tabScroll + viewportLen` → `newScroll = end - viewportLen`；
  - clamp 到 `[0,m_maxTabScroll]` 后调用 `applyTabScroll`；
  - 使整个当前页签（含 leading/trailing 槽所在页签宽）完整可见（允许贴视口边缘；页签内部 padding 已包含在 `tabRect` 内）。
- 触发时机：
  - **点击页签**：鼠标命中页签（含点击当前页签）后调用 ensure；键盘导航（Left/Right/Home/End/Up/Down）通过 `setCurrentIndex` 触发；
  - **`setCurrentIndex`**：新 index 切换后 ensure；传入当前相同 index 时也执行 ensure（但不触发回调/不重设页）；
  - **程序化**：`SetInt("currentIndex")` 同路径；`setTabText`/标题变化；`setFontSize`/`setPosition`；`insertTab`/`addTab`/`removeTab`/`moveTab`（重排后 currentIndex 映射后 ensure）；`setTabTrailingControl`/`setTabTrailingInteractive`（宽度可能变）经 `relayout`；
  - **尺寸/缩放**：`setRect`/`resized`（内容区/窗口 resize）经 `relayout`；运行期 scale 变化（宿主/组件派生）只缩放视觉，逻辑 `m_tabScroll` 与视口长度不变（潜在可见性不变，测试验证）；字体/字号变化经 `relayout` 重测后 ensure；
  - **不触发**：用户手动滚轮/拖动/轨道点击滚动时不强制把当前页签拉回（允许浏览器式临时浏览其他标签）；下一次点击/键盘/程序化/布局变化再 ensure；当前页签滚出视口属预期，键盘导航仍可到达并对齐。
- 当 `m_tabs.empty()`：`m_tabScroll=0`、`m_maxTabScroll=0`、隐藏滚动条；`removeTab` 后按剩余页签 ensure/清空。

### 3.6 绘制/命中/事件优先级与语义（`TabControl::handleEvent`）

**事件顺序（单次事件只走一条路径，避免重复派发/误触发）**：

1. **进行中的滚动条拖动**：`m_scrollDragging` 且 `MouseMove`/`MouseUp` 时持续处理（即使指针移出页签条/控件）；最后 `MouseUp` 结束拖动；`FocusLost`/隐藏/禁用复位；返回 true 消费。
2. **页签条区域滚轮**（`MouseWheel` 且逻辑点位于 bar 内且 `m_maxTabScroll > 0`）：`delta = (scrollY != 0 ? scrollY : scrollX)`，`newScroll = m_tabScroll - delta * kTabScrollWheelStep`（沿用引擎正 scrollY 向起点方向滚动的约定；Top/Bottom 转为横向、Left/Right 为纵向）；clamp 并 apply；`m_hoveredTab=-1`；返回 true 消费（不切换页签/不置 pressed/不改 currentIndex/不调用 focusControl）。若在 bar 内但无溢出（`maxScroll<=0`）不消费，沿现有 `ControlImpl::handleEvent` 透传（页面内容区域滚轮仍由当前页处理）。
3. **滚动条带命中**（仅溢出显示时；逻辑点位于轨道/滑块区域）：
   - `MouseDown` 左键：
     - 命中 thumb：开始拖动，记录 `m_scrollDragOffset = 指针轴坐标 - thumbStart`，`m_scrollDragging=true`，返回 true；
     - 命中 track（非 thumb）：点击位置在 thumb 前 → `newScroll = m_tabScroll - viewportLen`，在 thumb 后 → `+ viewportLen`，clamp/apply，返回 true（翻页步进）；不开始拖动；
     - 滚动条带内其他位置：返回 true 消费，不切页/不聚焦。
   - `MouseMove`：hover thumb 更新；不在拖动时不改变滚动（返回 true 消费指针事件，避免滚动条鼠标移动被误当作页签点击/hover）；**进入/位于滚动条带时显式清 `m_hoveredTab=-1`（复核提醒，避免页签 hover 残留在滚动条后）**；拖动中由步骤 1 处理。
   - `MouseUp`：返回 true（清 hover/结束可能的 track press）。
   - 滚动条事件不更新 `m_hoveredTab`（或置 -1）、不切换页签、不设置 TabControl `Pressed`、不调用 `FocusManager::focusControl`。
   - 拖动公式：`thumbStart = clamp((localAxis - grabOffset) - trackStart, 0, thumbTravel)`；`newScroll = (thumbTravel > 0) ? (thumbStart / thumbTravel) * m_maxTabScroll : 0`；clamp/apply；指针移出 bar/控件仍持续到 MouseUp。
4. **页签槽命中**（点位于 bar 视口内且槽视觉 rect 包含点，且不在滚动条带）：
   - 同一次事件最多派发一个槽；固定判定顺序：`leadingControl` 先于 `trailingControl`（正常布局不重叠；异常缩放/重叠时只命中 leading，不输出逐事件 warning，无歧义）；
   - 命中槽 `dispatchToChild(event)` 一次；
   - 命中槽 `interactive==true`：`MouseUp` 时 `applyPressState(false)`；直接 `return true`（不执行页签点击切换/不置宿主 pressed/不改变焦点到 TabControl）；槽内控件自行处理焦点/事件；
   - `interactive==false`（legacy）：派发后不立即返回，沿用现有 legacy 路径（MouseDown 继续页签点击/切换/pressed；MouseUp 事件末尾复位返回 true，保证只派发一次）。
   - 槽与滚动条带/视口裁剪：完全在视口外的槽不命中；部分可见槽仅视口内部分可命中。
5. **页签命中/点击**：
   - `hitTestTab` 使用视觉 `tabRect` + bar 视口裁剪（排除滚动条带）；部分可见页签可见部分命中，完全滚出视口不命中；
   - MouseMove 更新 `m_hoveredTab = hitTestTab(...)`（滚动条带/视口外为 -1）；
   - 左键 MouseDown 命中页签：沿用焦点/ pressed/ `setCurrentIndex(idx)`；命中当前页签也调用 ensure-visible（不会重复触发 tab-changed）；`setCurrentIndex` 在新建切换时 ensure；
   - 键盘 Left/Right/Up/Down/Home/End 逻辑保持（仅焦点在自身时响应），通过 `setCurrentIndex` 自动 ensure。
6. **其他事件**：`ControlImpl::handleEvent` 透传（内容页/右键菜单等）；不改变 CR20261110003 右键派发边界（右键在页签条不触发槽点击，除非槽自身命中？保持既有 `dispatchToChild` 路径；滚动条只响应左键/Move/Up）。

**关于 leading/trailing 重叠的确定性**：正常自然宽度布局下槽位于页签两端不重叠；若调用方通过异常缩放使两槽视觉重叠，命中统一 `leading` 优先，单次事件至多派发一个槽，不新增逐事件 warning（如实现需要诊断仅在布局期去重一次可选）。

### 3.7 C ABI 与 C++ Binding

**C ABI（`include/UICornerstoneAPI.h` 声明 + `src/UICornerstoneAPI.cpp` 实现）**

```c
/* CR20261223001：页签尾部槽控件（与 leadingControl 对称；handle=NULL 解除挂载）。
 * 返回 1=成功；0=instance/tab 非法、非 TabControl、index 越界、handle 无效（跨实例/失效）。 */
UICORNERSTONE_API int UICornerstone_TabSetTabTrailingControl(UIInstance instance,
    UIControlHandle tab, int index, UIControlHandle handle);
/* CR20261223001：尾部槽交互标志。interactive!=0=声明式抑制（命中不切页）；0=legacy。
 * 仅对已挂载 trailingControl 且 index 有效时生效；错误/未挂载返回 0，不触发 Debug 断言。 */
UICORNERSTONE_API int UICornerstone_TabSetTabTrailingInteractive(UIInstance instance,
    UIControlHandle tab, int index, int interactive);
```

- `TabSetTabTrailingControl`：校验 `tab` 为有效 `TabControl`、`index` 满足 `0 <= index < getTabCount()`（新增明确上界；既有 leading ABI 行为不在本 CR 修改）、`handle` 非空时经 `validateControl(instance, handle)` 验证同实例有效句柄（不检查跨槽复用）；`NULL` 清槽；失败不改状态/不触发断言。
- `TabSetTabTrailingInteractive`：使用非断言查询，校验 tab 类型、index 与 `trailingControl` 已挂载；否则返回 0；不改变 leading 行为。
- 新符号按 `UICORNERSTONE_API` 导出；不改现有函数签名/结构体大小；`UICornerstone_TabGetItemRect` 注释/文档更新为“应用滚动后的视觉局部矩形，可部分/全部超出视口”。

**C++ Binding（`binding/include/UICornerstone.h`、`binding/src/UICornerstone.cpp`、`DynamicApi.*`）**

- `DynamicApi.h` 新增：
  - `int (*fnTabSetTabTrailingControl)(UIInstance, UIControlHandle, int, void*) = nullptr;`
  - `int (*fnTabSetTabTrailingInteractive)(UIInstance, UIControlHandle, int, int) = nullptr;`
- `DynamicApi.cpp` 新增 `RESOLVE(TabSetTabTrailingControl);` / `RESOLVE(TabSetTabTrailingInteractive);`（可选符号，缺符号保持空指针）。
- Binding 类新增（与 leading 同名风格）：
  - `bool TabSetTabTrailingControl(Control& tab, int index, Control& ctl);`
  - `bool TabSetTabTrailingInteractive(Control& tab, int index, bool interactive);`
  - 实现必须检查 `m_impl->instance`、`tab.Handle()`、对应 `fn... != nullptr`（旧 DLL 缺符号安全返回 false，不崩溃）；清槽传无效 `Control{}`（Handle==nullptr）等价 C ABI `NULL`。
- 旧 DLL/新 Binding：两新方法返回 false（调用方据此决定回退），既有 Tab 功能不受影响；新 DLL/旧 Binding 无影响；旧布局（无 trailingControl）加载完全保持原样。旧 DLL 加载含 `trailingControl` 新布局：旧 `LayoutParser` 不识别该 tab 子键，按未知字段忽略，其他 leading/title/page 正常；新引擎才创建尾部槽（版本锁步/文档说明）。

### 3.8 文档、schema 与发布同步（实施时）

- `include/PropertyNames.h`：新增 `kJsonTrailingControl = "trailingControl"`（只增 JSON 常量，`kJsonLeadingControl` 不变；无新运行时属性/滚动条颜色键）。
- `docs/schema/declarative-ui.schema.json` 的 `$defs/tab-control.properties.tabs.items.properties` 新增 `trailingControl`（`type: object`，描述 CR20261223001 递归控件/挂树可交互）；不新增 `additionalProperties:false`。
- `tools/LayoutValidator.cpp`：若 schema 驱动无代码改动；补 validator 正/负例（`trailingControl` object 通过、非 object 负例失败）与 ctest。
- 文档：
  - `docs/controls/tabcontrol.html`：4.23.8 槽控件补 trailing 说明、`leading - title - trailing` JSON/示例、`tabs[].trailingControl`、CABI/Binding 示例；**新增页签溢出滚动章节**（细长水平/垂直滚动条、拖动/轨道/滚轮、ensure-visible、裁剪、`TabGetItemRect` 视觉语义、无溢出零差异、四方向与缩放、旧 DLL 行为）；更新/新增可复现截图（槽与多页签溢出，满足 AGENTS 用户手册截图要求）；
  - `docs/appendix/declarative-syntax.html`（tab-control 示例/属性表）、`docs/appendix/properties.html`（`tabs[].trailingControl` 行）、`docs/appendix/capi.html`（8.3.1 两新函数 + `TabGetItemRect` 注释）、`docs/appendix/binding.html`（11.5 两新方法/示例 + `TabGetItemRect` 视觉矩形语义）、`README.md`（特性/测试列表）、`design/API_Mapping_Table.md`（TabControl 行与 CR 索引）。
- `release/` 构建/文档/schema/PropertyNames/DLL 与 `subModules/UICornerstone/` 按交付流程同步；`check_release_headers.py --submodule-root` 通过。

## 4. 测试与验收计划

新增专项 `test/test_cr_tab_trailing.cpp`（注册 `test/CMakeLists.txt`），并跑既有 `test_tabcontrol`、`test_cr_slot_controls`、`test_cr_leading_interactive`、`test_cr_component_instance_scale` 与全量回归：

1. **JSON/基础槽**：`tabs[].trailingControl` 为 Button/CheckBox/容器递归控件；`getTabs()[i].trailingControl` 非空、`getParent()==tab`、rect 位于页签尾部、`trailingInteractive==true`；leading + trailing 同存均挂树；非法类型/解析失败容错（不崩、skip + warning）；`max-nest-depth` 递归。
2. **非溢出几何（四方向）**：Top/Bottom/Left/Right 下 leading/title/trailing 顺序；各槽 rect 宽度/高度=`slot` 且垂直居中；`tab.right - padding` 对齐；`TabGetItemRect` 与旧版结果一致；无溢出时不绘制/不命中滚动条；无 `trailingControl`/无滚动条时既有 layout 渲染逐像素回归。
3. **溢出几何与裁剪（四方向）**：足够多页签超过 `bar.width`（Top/Bottom）或 `bar.height`（Left/Right）；`maxScroll` 正确；滚动条仅在溢出时出现，轨道/滑块位于外侧边 padding 内（不覆盖标题/槽/选择指示条）；`m_tabScroll` clamp；`TabGetItemRect` 返回应用滚动后的视觉局部矩形（可部分/全部超出视口）；左右滚动时页签/标题/槽在视口外被裁剪，槽不绘制/不命中视口外；测试 UI 像素/区域断言（裁剪、滚动条颜色随 `tab-hover-background`/`tab-indicator-color` 改变）。
4. **滚动交互**：
   - 拖动滑块：按下 thumb、MouseMove 连续拖动、MouseUp；指针移出 bar/控件仍跟随；到达两端 clamp；不切页、无 TabControl `Pressed`、不调用/不改变焦点；
   - 轨道点击：thumb 前/后一页步进并 clamp；不切页/不 pressed/不焦点；
   - 滚轮位于页签条：四方向滚动（Top/Bottom 纵向轮转横向、Left/Right 纵向）；方向/边界 clamp；溢出时消费不切页；无溢出时不消费并透传页面/容器；
   - 拖动/滚轮/轨道事件不触发页签点击/槽点击；`m_hoveredTab` 不残留错误状态。
5. **命中/裁剪边界**：部分可见页签可点击并按命中切页/ensure；完全滚出视口的页签/槽不命中（在内容区/控件外对应位置点击不误触发）；滚动条带优先于槽/页签；槽 onMouseDown/Move/Up 交互（interactive=1 不切页、Button click 触发一次；legacy=0 派发后切页、不重复派发）；槽内按下页签外抬起、拖动滚动条时离开/松开、滚动过程中点击槽。
6. **声明式/Binding/CABI 行为**：声明式 trailing 默认 interactive=1；`TabSetTabTrailingControl` legacy 默认=false、替换/清空复位 legacy；`TabSetTabTrailingInteractive` set 1/0、未挂载/越界/错误类型/空/跨实例返回 0 无断言；`handle=NULL` 清槽；旧 DLL 缺新符号 Binding 返回 false（fake DynamicApi）；`TabGetItemRect` 溢出语义 CABI/Binding 测试。
7. **Ensure-visible**：初始当前页可见；点击/键盘左/右/Home/End/Up/Down、`SetInt("currentIndex")`/`setCurrentIndex`、`addTab`/`insertTab`/`removeTab`/`moveTab`、`setTabText`（变长/变短）、左右/上下 resize（缩小/放大）、`setFontSize`/`setPosition`、设置/清除 trailing/leading 槽、重排/关闭后当前页完整可见；手动滚走当前页不自动拉回，下一次 ensure 触发回可见；所有 ensure 不触发 tab-changed 回调（非切换路径）。
8. **生命周期/重排/删除**：`moveTab` 迁移 trailing 槽和 interactive 标志，重排后几何/滚动/ensure 正确；`removeTab`/`TabRemovePage` 后槽 weak_ptr 失效、无泄漏；`setTabPage`/切页不清槽；`setTabTrailingControl` 替换/清空清焦点；TabControl 销毁无泄漏/悬垂；拖动中删除页/resize/隐藏取消拖动。
9. **缩放/主题/三后端**：宿主 scale 1.5/2.0、槽自有 `scale:{x:2,y:2}`：自然宽度仅乘一次 ownScale、滚动 offset 逻辑、滚动条厚度/thumb、标题 Tooltip 可用宽（缩放后屏幕坐标扣除 trailing）不侵入槽；主题配色（`tab-*`）切换后滚动条颜色/页签绘制更新；三后端构建/冒烟/视觉回归；键盘焦点/导航/边界/弹窗不受影响。
10. **兼容/strict/文档**：旧布局（无 `trailingControl`）严格 validator 与新/旧 DLL 零差异；`tools/validate_layout --strict` 正/负例与 ctest；release/Binding 探针/全量 Debug/Release 回归；生成用户手册 trailing/溢出截图。

## 5. 设计决策与备选

| 决策点 | 采用 | 备选/说明 |
|---|---|---|
| 槽挂载位置 | `TabPage` 新增 `trailingControl/trailingInteractive`，与 leading 完全对称 | 不在 TabControl 级维护独立 map；避免页序重排/删除后索引失配 |
| API | 新增专用 `TabSetTabTrailingControl/Interactive`（C ABI + Binding 同名） | 通用 `TabSetTabSlot(kind,...)` 会引入参数枚举与旧 API 迁移成本，首期不采用 |
| JSON | `tabs[].trailingControl` 递归 object（`parseSlotControl`）；声明式默认 interactive=1 | 不支持 legacy `trailingIcon`；不新增 `trailingGap`（复用 `kIconTextGap=4`） |
| 命中顺序 | 滚动条带/进行拖动优先；槽单事件最多派发一个且 leading 先于 trailing；interactive 命中消费，legacy 派发后继续；无重叠歧义 warning | 与 leading 现有分支兼容，避免一次点击双触发 |
| 宽度模型 | 页签按 `title + 两侧槽预留` 自动加宽；不固定最大宽/省略号/换行 | 溢出用滚动条访问，不压缩页签/不截断标题视觉 |
| 溢出方向 | Top/Bottom 水平滚动；Left/Right 垂直滚动；统一 `m_tabScroll` 逻辑偏移 | 四方向对称；不实现二维滚动（Top/Bottom 不需纵向、Left/Right 不需横向） |
| 滚动条外观 | 5px 逻辑厚，放外侧边 padding 内；轨道=`m_hoverTabColor`、滑块=`m_indicatorColor` | 不新增主题键/不占标题与槽交互区/不覆盖选中指示条；如评审希望新增颜色键可评估 |
| 滚动条交互 | Thumb 拖动、轨道点击按视口一页翻页、滚轮 `kTabScrollWheelStep=48` 逻辑 px、拖动允许移出条/控件 | 轨道点击定位为翻页式（非立即居中跳转）；滚轮遵循引擎正 scrollY 向起点约定 |
| `TabGetItemRect` | 溢出时返回应用滚动后的视觉局部 rect，可部分/全部超出视口 | 保持现有 C ABI 返回值/参数；不新增滚动位置 API |
| 缩放 | 横向/纵向槽预留按 ownScale；滚动条绘制/命中按宿主 scale；滚动偏移逻辑 px | 纵向槽沿用 leading 现有缩放公式；不改变既有 leading 视觉 |
| 旧 DLL | Binding 新方法空指针安全返回 false；旧布局忽略未知 tab 键 | 不改变既有结构体/导出/属性键；设计器保留覆盖层回退 |

## 6. 兼容、风险与设计器联调注意

1. **核心数据结构**：`TabPage` 新增两个成员（shared_ptr + bool）及 `TabControl` 新增滚动私有状态/常量，核心 C++ 直接依赖者需同批重编译（同类 CR20261211005 ControlBase 变更）；C ABI/JSON 向后兼容。
2. **渲染裁剪实现**：`TabControl::draw` 需要把页签条（含标题/滚动条）与槽控件绘制限制在 `m_tabBarRect` 的缩放屏幕矩形内，同时不裁剪当前页面；实现时避免槽在 `ControlImpl::draw()` 中重复绘制（分离槽子控件与页面绘制），`pushClipRect/popClipRect` 成对、异常/空指针安全；槽 Tooltip 候选与标题 Tooltip 需与视口求交，防止被裁剪槽/标题在内容区或控件外触发提示。
3. **坐标/缩放**：`m_tabScroll`、槽 rect、滚动条几何均逻辑局部坐标；屏幕坐标/缩放后的绘制/命中在入口统一换算（`sx/sy`）；标题 Tooltip 可用宽须在缩放后的屏幕体系统一扣除 trailing 槽预留（`titleRightScreen - titleLeftScreen`），不与局部 `rx+rw` 混用；避免宿主/槽 ownScale 重复相乘。
4. **事件/捕获**：滚动条 MouseDown 返回 true 由父级捕获 TabControl（现有 `dispatchToChild` 捕获机制）保证 MouseMove/MouseUp 移出控件仍可收到；`m_scrollDragging` 在 MouseUp/FocusLost/窗口失焦通知/隐藏/禁用/页签清空时复位；OS 窗口失焦当前主循环不一定向控件派发事件，故须在窗口/实例失焦通知接入取消滚动条拖动与捕获复位；拖动中标题/resize 改变轨道几何时重算 `grabOffset` 或安全取消拖动；滚动条 MouseMove 进入条带必须清 `m_hoveredTab`；`relayout/ensureCurrentTabVisible/applyTabScroll` 加内部重入守卫并保证槽 rect/滑块/命中几何同步更新；滚动条事件不得触发 TabControl pressed/focus/tab 切换/槽点击；槽 interactive=1 命中返回 true 不得污染页签 pressed。
5. **设计器联调（交付后，不属引擎实施）**：
   - 以 `tabs[].trailingControl` + `TabSetTabTrailingControl/Interactive` 替换 `canvasArea` 覆盖关闭按钮；多文件页签溢出时验证滚动条/滚轮/关闭按钮、ensure-visible、保存/关闭/重开与旧 DLL 回退；
   - `.csd`/派生布局递归透传 `tabs[].trailingControl`，重复 id 校验纳入递归槽；
   - 旧工程 SDK 副本保持旧头/旧 DLL 回退，不静默重写用户工程 SDK。
6. **性能/边界**：`relayout` 只在标题/页数/槽/尺寸/位置/字号变化时测量；滚动（拖动/滚轮）只更新视觉 rect/槽 setRect/thumb，不重测文本、不重建控件、不触发页显隐；滚动裁剪令页签绘制量随视口而非总页数；大量页签（页签数多）relayout O(n)，与现版一致。
7. **旧布局无差异**：无 trailing 且无溢出时，`m_tabScroll=0`、不绘制滚动条、`m_tabBarRect` 裁剪不改变现有可见内容（全部页签在 bar 内），几何/绘制/命中/`TabGetItemRect` 与旧版逐像素一致；旧 DLL 忽略 `trailingControl`。

## 7. 实施口径（设计器评审已确认）

v1.0 评审已确认：Q1 保持 auto-width、不引入省略号/最大宽度但必须在本 CR 补齐溢出滚动；Q2 旧 DLL 缺符号 Binding 返回 false，不要求引擎覆盖按钮降级；Q3 同一控件跨槽复用沿用调用方责任 + 文档说明、C ABI 不新增跨槽检查；Q4 关闭按钮语义由设计器决定。以下 5 项为 v1.1 实现口径，**已由设计器复核确认（2026-12-23，无阻塞项）**：

1. **轨道点击方式**：采用“按一页视口步进”（点击 thumb 前减 `viewportLen`，后加 `viewportLen`），不采用“点击轨道立即将 thumb 居中定位/拖动”；如需单击轨道直接定位请评审注明。
2. **滚动条位置与厚度**：厚度 5 逻辑 px；放在页签条外侧边 padding（8px）内（Top 上缘 / Bottom 下缘 / Left 左缘 / Right 右缘），以避开选中指示条与槽/标题；如希望严格贴内容相邻边（Top 下缘/Bottom 上缘等）且允许覆盖指示条，请评审注明。
3. **滚动条颜色**：不新增 `scrollbar-*` 键；轨道=`m_hoverTabColor`（`tab-hover-background`）、滑块=`m_indicatorColor`（`tab-indicator-color`），悬停/拖动保持滑块色；如需独立颜色键另议。
4. **滚轮步进/方向**：每格 48 逻辑 px；`delta = scrollY != 0 ? scrollY : scrollX`，`m_tabScroll -= delta * 48`（正 scrollY 向起点/左/上，负向终点/右/下）；Top/Bottom 映射为横向、Left/Right 竖向；溢出时消费、无溢出透传。
5. **当前页手动滚出**：手动拖动/轨道/滚轮可暂时把当前页滚出视口，不自动拉回；点击/键盘/程序化/布局变化 ensure 时恢复完整可见；`removeTab` 后 current clamp 后 ensure。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-23 | 初稿（待评审，未实施）：分析 CR20261223001，设计 TabPage `trailingControl/trailingInteractive`、JSON `tabs[].trailingControl`、C ABI/Binding `TabSetTabTrailingControl/Interactive`、布局顺序/点击抑制/生命周期/缩放/旧 DLL 兼容、测试/文档/发布计划；误将溢出滚动列为 non-goal |
| v1.2 | 2026-12-23 | 引擎实施/自检完成（待设计器联调）：按 v1.1 落点实现 TabPage trailing 槽、JSON/C ABI/Binding、四方向溢出滚动条与事件优先级、裁剪/Tooltip 求交、ensure-visible、OS 失焦取消拖动；新增测试/validator/截图/文档/release 同步；详见 §9 |
| v1.1 | 2026-12-23 | 按设计器评审修订、**设计器复核通过（无阻塞项）**：补齐 Top/Bottom 水平与 Left/Right 垂直细长滚动条、`m_tabScroll` 统一逻辑偏移/clamp/裁剪/滚动条交互/滚轮/ensure-visible、`TabGetItemRect` 视觉矩形语义；明确槽绘制/命中裁剪与 Tooltip 屏幕坐标扣除、槽重叠命中 leading 优先单次派发（去 warning 歧义）、槽 rect 高度/垂直居中与生命周期/拖动清理；纳入复核提醒（OS FocusLost 失焦通知取消拖动/捕获、滚动条 MouseMove 清 `m_hoveredTab`、拖动中标题/resize 重算 grabOffset、relayout/ensure/applyTabScroll 重入守卫与几何同步、移出窗口松开/含 X/Y 分量滚轮/缩放+滚动测试）；测试/文档/截图补充溢出与边界场景；Q1~Q4 与 §7 五项实现口径确认；按用户要求待 CR20261223002 复核通过后一并实施 |
| v1.3 | 2026-12-24 | 代码检视跟进：左键 MouseUp 入口统一复位 Pressed（覆盖 band/拖动/控件外提前返回）、band MouseUp 清 `m_hoveredTab`；同槽重设保留 legacy 复位但跳过重复 addControl/setContext/create；详见 §9.4 |

## 9. 实施与自检记录（2026-12-23）

### 9.1 实施落点

- `include/TabControl.h` / `src/TabControl.cpp`：`TabPage` 新增 `trailingControl` / `trailingInteractive`；新增 `setTabTrailingControl/Interactive`；布局顺序 `leading → title → trailing`（槽 rect 宽高=slot、垂直居中、trailing 右对齐且 `slotOwnScaleX` 只计一次）；页签溢出滚动（`m_tabScroll/m_maxTabScroll/m_tabBarRect/m_scrollTrackRect/m_scrollThumbRect/m_scrollDragging/m_scrollDragOffset/m_scrollThumbHovered/m_tabContentPos/m_tabContentSize` 与 5/24/48 具名常量）；`relayout` 重入守卫与拖动取消；`ensureCurrentTabVisible`；`applyTabScroll`；滚动条绘制/拖动/轨道按视口步进/页签条滚轮（scrollY 优先、溢出消费无溢出透传）；拖动移出控件持续；滚动条带优先于槽/页签且 `m_hoveredTab=-1`；槽绘制/命中裁剪到 bar 视口（`TabControl::draw` 分离非槽页面与槽子控件，`pushClipRect` 成对）；槽命中 leading 优先、单事件至多派发一个槽且去掉 warning 歧义；`setVisible/setEnable` 取消拖动；`moveTab` 整页迁移、`removeTab` 清理槽并清焦点。
- `include/PropertyNames.h`：新增 JSON-only `kJsonTrailingControl = "trailingControl"`。
- `src/LayoutParser.cpp`：`parseTabControl` 解析 `tabs[].trailingControl`（object → `parseSlotControl` + 挂载 + 默认 interactive=true；非 object → warning 跳过）。
- `include/UICornerstoneAPI.h` / `src/UICornerstoneAPI.cpp`：新增 `UICornerstone_TabSetTabTrailingControl` / `UICornerstone_TabSetTabTrailingInteractive`（无断言校验：实例/句柄同实例有效、index 范围、仅已挂载槽置 interactive）；更新 `TabGetItemRect` 注释为含滚动偏移的视觉局部矩形；OS `FocusLost`（轮询与注入通路）调用 `cancelWindowTransientInput` 取消同窗口/实例页签滚动拖动。
- `binding/include/UICornerstone.h` / `binding/src/UICornerstone.cpp` / `binding/src/DynamicApi.h/.cpp`：新增 `TabSetTabTrailingControl` / `TabSetTabTrailingInteractive` 与动态符号解析（旧 DLL 缺符号安全返回 false）。
- `include/Tooltip.h` / `src/Tooltip.cpp`：新增候选裁剪作用域 `pushCandidateClipRect/popCandidateClipRect`（`beginFrame` 清空，`addCandidate` 与栈顶求交），供 TabControl 槽/标题候选裁剪到页签条视口。
- `docs/schema/declarative-ui.schema.json`、`tools/LayoutValidator.cpp`、`tools/CMakeLists.txt`：schema 增加 `tabs[].trailingControl`；validator 对 `tab-control` 的 `tabs[].leadingControl/trailingControl` 非 object 报 ERROR；新增正例 `layouts/cr_tab_trailing.json` 与负例 `tools/tests/bad_tab_trailing_control_type.json`。
- 文档/截图：`docs/controls/tabcontrol.html`（4.23.8 槽 + 4.23.9 溢出滚动章节）、`docs/appendix/properties.html`、`docs/appendix/capi.html`、`docs/appendix/binding.html`、`docs/appendix/declarative-syntax.html`、`docs/assets/controls/README.md`、`README.md`、`design/API_Mapping_Table.md`；新增引擎实渲染截图 `docs/assets/controls/tabcontrol-trailing.png` / `tabcontrol-overflow.png`（布局 `docs/assets/controls/layouts/tabcontrol-trailing.json` / `tabcontrol-overflow.json`，`manual_shots` 生成 720×340）。

### 9.2 自动化测试与验证

- 新增专项 `test/test_cr_tab_trailing.cpp`（注册 `test/CMakeLists.txt`）：JSON/非法类型容错、四方向槽几何/2x 缩放、interactive/legacy 单次派发、重排/删除/替换清焦点、溢出测量/clamp/滚轮/轨道翻页/滑块拖动（含移出控件与 clamp）/ensure-visible（点击、键盘、同索引、改标题、insert、setRect、字号槽变化）/视口外槽不命中与不绘制/缩放+滚动、C ABI 校验及像素探针（滚动条颜色/裁剪/无溢出无条）。Debug **112/112 PASS**。
- `test_release_binding_probe` 扩展尾部槽 Binding 成功路径与旧 DLL 缺符号安全返回 false：Debug **31/31 PASS**。
- validator ctest：**68/68 PASS**（含新增 `negative_bad_tab_trailing_control_type.json`）；`validate_layout --strict` 对新正例/布局与手册两截图布局 PASS。
- 既有专项：`test_tabcontrol` 45/45、`test_cr_leading_interactive` 22/22 PASS。
- 全量 Debug 回归：`**115 OK / 0 FAILED**（`bash testing_scripts/run_regression.sh`，SDL3 Debug；含 `test_cr_tab_trailing`、`test_cr_focus_ring_source`、`test_release_binding_probe` 31/31、`test_tabcontrol`、`test_cr_leading_interactive`）`（`bash testing_scripts/run_regression.sh`）。
- 三后端构建/运行：`三后端 Debug：SDL3 / SFML / raylib 均构建并运行 `test_cr_tab_trailing` **112/112** 与 `test_cr_focus_ring_source` **75/75**（SFML 首帧字体加载较慢，测试在首帧渲染后立即执行检查；raylib 链接仅既有 LNK4098 警告）`。
- 发布同步：`Release 三后端构建 + `test_release_binding_probe` **31/31**；交付哈希 DLL `b21f8dde…`、validator `5cfc7ec2…`、schema `efb4f63b…`、PropertyNames `419b0b7b…`、`UICornerstone.h` `1e324539…`、`UICornerstone.cpp` `75f9968a…`；`release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已 /MIR 同步（LICENSE/README/.git 保留），`check_release_headers.py --submodule-root` PASS（788 常量）；release validator strict 正例 PASS、negative `bad_tab_trailing_control_type.json` 正确报错 FAIL；文档/手册截图随 release/docs 同步`。

### 9.3 已知边界/设计器联调注意

- 同一控件跨槽（如 leading 与 trailing 复用同一实例）由调用方负责；C ABI 仅校验同实例有效句柄，旧 DLL 缺符号返回 false。
- 手动滚动与当前页：手动滚轮/拖动/轨道可临时滚出当前页，下一次 ensure（点击/键盘/程序化/布局变化）恢复；`removeTab` 后 clamp + ensure。
- 旧布局无 trailing/无溢出时 `m_tabScroll=0`、不绘制/不命中滚动条，布局/命中/`TabGetItemRect` 与旧版一致；旧 DLL 忽略 `trailingControl` 键。

### 9.4 代码检视跟进（2026-12-24）

- 设计器代码检视通过（无阻塞项）；处理非阻塞观察并回归：TabControl 任意左键 MouseUp 入口统一 `applyPressState(false)`（修复页签 MouseDown 后在 5px 滚动条带/拖动/控件外提前返回路径残留 Pressed），带内 MouseUp 清 `m_hoveredTab=-1`；`setTabLeadingControl/setTabTrailingControl` 同槽重设保留 legacy 复位但跳过重复 `addControl/setContext/create`；`FocusManager::notifyControlFocused` 保留 `byKeyboard` 兼容形参并注明来源由 `setFocused/setFocusByKeyboard` 写入。新增 `test_cr_tab_style_scrollbar` Pressed 复位断言（band 内/控件外）：SDL3/SFML/raylib Debug **87/87**；`test_cr_tab_trailing` 三后端 **112/112**；`test_cr_slot_controls` **79/79**；`test_cr_focus_ring_source` **75/75**；全量 SDL3 Debug 回归 **117 OK / 0 FAILED**（日志 `Temp/regression_review_fix_20261224.log`）；Release 三后端核心 DLL 重编并同步 release/submodule（新 `UICornerstone.dll 58d1c5f2`），`test_release_binding_probe` Debug/Release 31/31，`check_release_headers.py --submodule-root` PASS（788 常量）。
- 设计器侧非阻塞观察说明：`setTab*Control` 不自动从旧父/bench 摘除仍由调用方负责（沿用既有契约，文档已注明）；同槽重设幂等优化不改变槽交互/布局语义。
