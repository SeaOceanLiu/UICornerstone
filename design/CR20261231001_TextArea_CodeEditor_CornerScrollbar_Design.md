# CR20261231001 设计：TextArea / CodeEditor 大圆角下内建滚动条圆角内缩

> 状态：**设计 v1.6（2026-12-31；设计器评审通过（无阻塞；待确认项已接受），按补充决策与 CR20261230002 D4/移除宿主 thickness 同批协同修订：GetPtr/内嵌部件/受管厚度 + 圆角流程合并、批次 PropertyNames 805；设计器评审后第 3 轮独立文档检视通过（无问题）；设计器快速确认复核通过（无阻塞）；用户批准实施；2027-01-01 引擎完成实施/测试/文档/schema/发布/子模块同步；独立代码检视第 3 轮通过（无问题）；设计器代码检视发现 CR20261230002 B1（ListView 滚轮范围）已修复并补回归测试（embedded 77/77、menu 38/38），非阻塞建议已处置；第 4 轮独立代码检视通过（无阻塞），2 项文档措辞/编号建议已修正；第 5 轮独立代码检视通过（无问题）；引擎项 closed；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过），设计器项 closed）**
> 需求基线：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261231001（2026-12-31）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261231001
> 类型：bug（内建滚动条 rect 未按圆角内缩，越出圆角背景/边框轮廓；本 CR 自身不改 ABI/Binding/PropertyNames/JSON schema（仅非公开成员/测试友元）；与 CR20261230002 D4 同批合并后由 CR30002 提供 GetPtr/内嵌部件/受管厚度并移除宿主 `scrollbar-thickness`；批次 PropertyNames 最终 805）
> 约束：修改引擎仓库 `src/TextArea.cpp`、`src/CodeEditor.cpp`（`include/TextArea.h`/`include/CodeEditor.h` 非公开（`protected`/私有）缓存与辅助成员、GetPtr override 声明（与 CR30002 D4 同批）及测试友元声明，不新增 `setCornerRadius` 等公共方法）、相关测试/布局/截图/文档/release；与 CR20261230002 同批合并 `updateV/H`/`setFloatProperty` 并复用其受管 `ScrollBar`/embedded 部件/有效厚度（CR30002 移除宿主 `scrollbar-thickness` 及 2 个 PropertyNames 键，批次 805；本 CR 不自行改 PropertyNames/schema 键，协同变更见 §4.6/§5）；设计器仓库严格只读；未经明确指示不 `git add/commit/push`。

## 1. 背景与需求要点

### 1.1 用户反馈与设计器核对

用户反馈：TextArea 设置较大圆角后，背景/边框已按圆角绘制，但内建滚动条仍按完整矩形边贴边绘制，在边角处越过圆角轮廓（视觉冲出边框圆角区域）。设计器像素探针（`Temp/probe_textarea_corner.py`，锁定 DLL `c3a3647e…`）：220×120 TextArea、`corner-radius=28`、默认滚动条厚度 16、竖/横同显；左上/右上/右下/左下圆角矩形外包区域被 track `(50,50,50)`、thumb `(120,120,120)` 填充；修复前 TextArea 未暴露内建条句柄（GetPtr `scroll-bar`/`h-scroll-bar` 返回 0），设计器无法做无侵入兜底；按设计器补充决策，CR20261230002 D4 同批纳入 GetPtr/内嵌受管滚动条并移除宿主 `scrollbar-thickness`，本 CR 与其合并几何/属性流程。

### 1.2 CR 需求要点（CR20261231001）

1. 在 `TextArea::updateVScrollBar()/updateHScrollBar()` 与 `CodeEditor::updateVScrollBar()/updateHScrollBar()` 计算滚动条 rect 时读取当前 `corner-radius`，按与 `ControlImpl` 圆角缩放口径一致的值内缩；`r<=0` 保持现行为；
2. 竖向滚动条纵向两端各内缩、横向滚动条横向两端各内缩，CodeEditor 基底线以 `margin.top`/`rect.height - margin.bottom` 为准；长度 `max(0,...)`，并保持文本可用区/裁剪的滚动条厚度预留；圆角过大导致可用轨道长度为 0 时隐藏对应滚动条；
3. `ScrollBar` track/thumb 命中与拖拽基于内缩后的 rect（setRect 后自动正确）；竖/横同显时右下交叉不越出圆角轮廓；拇指自身圆角可选，根因是轨道两端未随容器圆角内缩；
4. 测试/像素探针：`corner-radius=0` rect/像素/行为与现行为完全一致；较大圆角（16/24/28）仅竖、仅横、竖横同显三种，四角圆角外无 track/thumb 像素、文本不按旧占位被错误覆盖、点击/拖拽/滚轮命中与新 rect 一致；TextArea 与 CodeEditor、缩放 ×1/×1.5、三后端回归；
5. 本 CR 自身不新增/修改公开 API/ABI/Binding/PropertyNames/JSON schema（不新增 `setCornerRadius` 公开方法；仅受保护/私有成员与测试友元）；与 CR20261230002 D4 同批后，内建条由受管内嵌部件/GetPtr 提供厚度与颜色（`scroll-bar`/`h-scroll-bar`，`thickness` 单一规范键），TextArea/CodeEditor 旧宿主 `scrollbar-thickness` 及公开 `set/getScrollBarThickness` 由 CR30002 移除（批次 PropertyNames 805）；验收：任意合法 corner-radius 下内建滚动条完整落在圆角边框内部，无越角像素，且受管厚度/GetPtr/主题/embedded 部件与圆角组合正常；既有滚动/选区/光标/换行/CodeEditor gutter/语法高亮回归通过。

## 2. 现状与根因（只读源码核对）

| 位置 | 现状 | 问题 |
|---|---|---|
| `src/TextArea.cpp:238-303` `updateVScrollBar()` | `rect=getRect()`（本地逻辑坐标）；`availableHeight = rect.height - (margin.top+margin.bottom) - (hVisible?hThickness:0)` 仅用于滚动范围/可见性；滚动条矩形写死 `SRect(rect.width - vThickness, 0, vThickness, rect.height - (hVisible?hThickness:0))` | 竖条从 y=0 到控件底边，完全未读取 `getCornerRadius()`；大圆角时两端进入圆角外包区 |
| `src/TextArea.cpp:305-380` `updateHScrollBar()` | 可用宽 `drawRect.width - marginLeft*scale - marginRight*scale - vThickness*scale`；滚动条矩形 `SRect(0, rect.height - hThickness, vVisible ? rect.width - vThickness : rect.width, hThickness)` | 横条从 x=0 到右缘（扣除竖条），未按圆角内缩左右两端 |
| `src/TextArea.cpp:1707-1709,421-435,1746-1756` | `refreshScaleWith` 标脏延后 flush（`flushScaleLayout` 调 updateV/H，`421-435`（updateV/H 在 `:432-433`））；当前 `setScrollBarThickness` 调两 bar `setThickness` 后 updateV/H；`setRect` 调 updateV/H | `setCornerRadius` 继承自 `ControlImpl` 内联非虚函数，无任何通知更新滚动条 rect；主题/JSON/C ABI 改 `corner-radius` 后滚动条 rect 不刷新直到其它触发；当前宿主 `scrollbar-thickness` 无校验/clamp，且 CR30002 D4 将移除该宿主入口并改受管 `thickness`（本 CR §4.6 协同） |
| `src/CodeEditor.cpp:1518-1551` `updateVScrollBar()` | `rect=getRect()`；`vLeft = rect.width - margin.right - vThickness`；`vTop = margin.top`；`vHeight = max(0, rect.height - margin.top - margin.bottom - (hVisible?hThickness:0))`；`setRect(SRect(vLeft, margin.top, vThickness, vHeight))` | 未按圆角内缩上下端；gutter/边距场景同样越角 |
| `src/CodeEditor.cpp:1554-1591` `updateHScrollBar()` | `gutterLogical = m_showLineNumbers ? m_ceEffectiveGutterWidth : 0`；`availableWidth = max(0, rect.width - margin.left - margin.right - gutterLogical - (vVisible?vThickness:0))`；`hLeft = margin.left + gutterLogical`；`hTop = rect.height - margin.bottom - hThickness`；`setRect(SRect(hLeft, hTop, availableWidth, hThickness))` | 未按圆角内缩左右端；`availableWidth` 保持厚度扣减但需对 insets 取 max/min |
| `src/ControlBase.cpp:300-341,451-494` | `drawBackground/drawBorder`：`drawRect = getDrawRect()`（物理像素）；`radiusPx = m_cornerRadius * min(getScaleXX(),getScaleYY())`；`drawRoundRect(drawRect, radiusPx, ...)` | 圆角半径是物理像素口径；滚动条 rect 是父本地逻辑坐标口径，不能直接把物理 `radiusPx` 当逻辑内缩（见 §4.1 口径换算） |
| `src/ScrollBar.cpp:145-180,200-320` | `draw()` 用 `getDrawRect()` 绘制整块 rect track/thumb；`isPointInThumb/Track`、`handleEvent`、`dragTo` 基于 `getDrawRect()` 与 `m_trackRect`（由 `setRect` 计算） | 只要宿主把 `setRect` 更新为内缩后的 rect，绘制/命中/拖拽自动跟随；无需改 `ScrollBar` 命中逻辑（但需验证 thumb 最小长度/range 行为） |
| `include/TextArea.h:45-46` / `include/CodeEditor.h:284-285` | `updateVScrollBar()/updateHScrollBar()` 为 `virtual`（TextArea 声明 virtual，CodeEditor override）；`setCornerRadius(float)` 是 `ControlImpl` 非虚内联（`include/ControlBase.h:573`） | 需要在 TextArea/CodeEditor 的 `setFloatProperty` 拦截 `kCornerRadius`，并让 `LayoutParser::parseCommonProperties` 经属性通道触发刷新；C++ 直接调用基类非虚 `setCornerRadius` 无法拦截，采用内部缓存内缩值在 `update()/draw()` 同步检测刷新（不新增公开方法，详见 §4.4） |
| `src/LayoutParser.cpp:3797-3798` | `ctrl->setCornerRadius(j[...].get<float>())` 直接调用 `ControlImpl` 非虚 setter，不走 `setFloatProperty` | 若只覆盖 `setFloatProperty`，JSON 布局的 `corner-radius` 可能不触发 updateV/H（改为属性通道，见 §4.4） |
| `src/ThemeStyle.cpp:754` | `border-radius`/`corner-radius` 主题声明在 `applyValue` 走 `ctl->setFloatProperty(key, atof(...))` | 主题切换圆角可被 `setFloatProperty` 拦截刷新；需测试 |
| `src/TextArea.cpp:475-540,1630-1645` / `CodeEditor.cpp:1801-1850,1420-1455` | 文本裁剪/光标可见/CodeEditor viewport 均按滚动条厚度扣减可用区（保持厚度预留）；`ceComputeViewport` 用厚度计算 `textRightPx/textBottomPx` | 圆角内缩只缩滚动条轨道两端，可用区仍按厚度保留（不能把文本伸入滚动条带）；本 CR 与 CR30002 D4 合并后厚度来源统一为 `sb=getEffectiveScrollbarThickness()`（受管/embedded/主题），需校验文本裁剪行为不变/正确 |

> 现状说明为 CR30002 D4 合并前代码；补充决策后 TextArea/CodeEditor 的 GetPtr/受管滚动条/embedded 部件及宿主 `scrollbar-thickness` 移除由 CR30002 v2.5 实施，本 CR 负责圆角几何并与同一 `updateV/H`/`setFloatProperty` 流程合并（见 §4.6）。

根因：TextArea/CodeEditor 的滚动条 rect 以控件外矩形贴边计算，未把 `corner-radius` 映射到两端内缩；同时 `setCornerRadius` 非虚且无刷新通知，JSON 布局圆角路径也不经过可拦截的属性通道。

## 3. 目标与非目标

### 3.1 目标

- 任意合法 `corner-radius >= 0` 下，TextArea/CodeEditor 内建竖/横滚动条 rect 完整落在圆角背景/边框轮廓内部：竖向两端按圆角纵向内缩、横向两端按圆角横向内缩；`corner-radius=0` 时 rect/像素/行为与现行为完全一致；
- 竖/横同时显示、仅竖、仅横、缩放（×1/×1.5、非等比）、CodeEditor margin/gutter 情形下均不越出圆角，且不同滚动条不进入对角圆角区；圆角极大导致可用轨道长度<=0 时隐藏对应滚动条；
- 滚动条绘制/命中/拖拽/滚轮、滚动范围与文本可用区预留保持一致：文本不覆盖滚动条带，滚动条点击/拖拽使用新 rect（ScrollBar 中原有 hit/drag 基于 rect 自动正确）；文本裁剪仍按既有厚度扣除；
- 圆角通过 `corner-radius` 属性（C++ `setFloatProperty`/`ControlImpl::setCornerRadius`、JSON、C ABI/Binding、主题）或缩放变化时刷新滚动条 rect：属性/JSON/主题/C ABI 路径即时刷新；C++ 直接调用基类非虚 `setCornerRadius` 在最迟下一次 `update()`/`draw()` 自动同步（内部缓存内缩值检测，不新增公开方法）；
- 测试/像素探针覆盖 0/16/24/28 圆角、仅竖/仅横/双显、缩放、CodeEditor gutter/margin、隐藏边界、点击/拖拽/滚轮、既有回归；本 CR 自身不新增/修改公开 API/ABI/Binding/PropertyNames/JSON schema（同批 CR30002 D4 的 GetPtr/embedded/移除宿主旧属性与批次 805 见 §4.6）。

### 3.2 非目标

- 不改 `ScrollBar` 自身能力（不新增 slider thumb 圆角、不改变 track/thumb 颜色/拖动模型）；
- 不改变 TextArea/CodeEditor 文本排版/选区/光标/换行/Undo/Replace/gutter/语法高亮/输入法/只读逻辑；
- 不独立实现 TextArea/CodeEditor 滚动条 GetPtr/受管内嵌部件/颜色主题 class 与宿主 `scrollbar-thickness` 移除（由同批 CR20261230002 D4/§九统一实施并提供 `getEffectiveScrollbarThickness()`、`applyScrollbarThickness`、GetPtr `scroll-bar`/`h-scroll-bar`、`scroll-bar.textarea-scrollbar`/`codeeditor-scrollbar`）；本 CR 仅合并圆角几何/刷新与共用 `updateV/H`/`setFloatProperty` 流程，不重复定义接口；
- 不处理 TabControl/ListView/ComboBox/TreeView 圆角（本次仅 TextArea/CodeEditor 内建条；CR 明确范围）。

## 4. 方案设计与关键决策

### 4.1 圆角口径与内缩公式（源码校正）

**坐标口径事实**：
- TextArea/CodeEditor 的 `getRect()` 为父本地逻辑坐标（如 220×120），`updateVScrollBar()/updateHScrollBar()` 的 base rect 均在此逻辑坐标；
- `ControlImpl::drawBackground/drawBorder` 使用 `getDrawRect()`（物理像素，逻辑尺寸 × `getScaleXX()/getScaleYY()`），`radiusPx = min(cornerRadius * min(scaleX,scaleY), min(drawWidth, drawHeight)*0.5f)`（`drawRoundRect` 自身对半径 clamp；实际视觉圆角半径物理值 `R = min(cornerRadius * minS, min(drawW,drawH)/2)`）；
- 因此把物理半径换算回本地逻辑坐标的每轴内缩为：`rx = R / scaleX`（横向内缩，用于横条左右端与竖条端点所在圆角的 x 方向判断）、`ry = R / scaleY`（纵向内缩）；`scaleX/scaleY` 需 `>0` 否则按 1 兜底；
- 当 `scaleX == scaleY == s` 时 `rx = ry = min(cornerRadius, min(rect.width, rect.height)*0.5f)`；即**逻辑内缩量就是 cornerRadius（clamp 到短边一半）**。这与 CR 建议中 `r = min(cornerRadius * min(scaleX,scaleY), min(rect.width,rect.height)*0.5f)` 在 scale>1 时存在差异：CR 的建议公式把物理半径直接当逻辑量，若 ×1.5 时用 `cornerRadius*1.5=42` 作为逻辑内缩会多缩 14 逻辑 px（物理多缩 21px），与 `drawBackground` 实际画出的 42px 物理圆角（逻辑 28）不匹配。本设计按 `R/scaleX, R/scaleY` 换算，保证与绘制圆角轮廓精确对齐；`corner-radius=0` 时 `R=0`，内缩为 0（完全兼容）。实现时统一写为：
  ```cpp
  // 物理半径与逻辑每轴内缩（统一辅助，避免魔鬼数字）
  const float sx = getScaleXX() > 0 ? getScaleXX() : 1.0f;
  const float sy = getScaleYY() > 0 ? getScaleYY() : 1.0f;
  const float minS = std::min(sx, sy);
  const float radiusPx = std::min(getCornerRadius() * minS,
                                  std::min(rect.width * sx, rect.height * sy) * 0.5f);
  if (radiusPx <= 0.0f) { /* 保持旧路径 */ }
  const float insetX = radiusPx / sx; // 横条左右端 / x 方向逻辑圆角
  const float insetY = radiusPx / sy; // 竖条上下端 / y 方向逻辑圆角
  ```
  常量 `kHalf = 0.5f` 等按规范命名（若引入 `std::min` 上下文直接写 0.5f 已在既有代码普遍使用；实施时保持与 ControlBase 口径一致并注释）。

### 4.2 TextArea 滚动条 rect 内缩与可见性

> **厚度来源（v1.6 与 CR30002 D4 合并）**：下文 `vThickness`/`hThickness` 统一等于 `sb = getEffectiveScrollbarThickness()`（受管内建条：默认 16，来自 embedded/GetPtr 显式槽或主题槽，经 `applyScrollbarThickness` 更新；不再由公开 `getScrollBarThickness()`/裸 bar 厚度决定）。每次 `updateVScrollBar()`/`updateHScrollBar()` 先取当前 `sb`，再执行圆角 inset/隐藏/重算，并 `setThickness(sb)` 同步内建条最小滑块长；`applyScrollbarThickness` 更新槽后必须调用 `updateVScrollBar()/updateHScrollBar()` 重算本流程。

- **基础 rect（与现状一致，corner-radius=0 时原样输出）**：
  - 竖条：`baseLeft = rect.width - vThickness`, `baseTop = 0`, `baseBottom = rect.height - (hVisible ? hThickness : 0)`, `width = vThickness`；
  - 横条：`baseLeft = 0`, `baseRight = rect.width - (vVisible ? vThickness : 0)`, `top = rect.height - hThickness`, `height = hThickness`（注意保持 TextArea 现有外矩形贴边/无 margin 行为；不因本 CR 改成 margin 基准，除圆角内缩外不改几何）。
- **应用圆角内缩**：
  - 竖条：`top = max(baseTop, insetY)`；`bottom = min(baseBottom, rect.height - insetY)`；`height = max(0, bottom - top)`；`x = baseLeft`，`width = vThickness`；
  - 横条：`left = max(baseLeft, insetX)`；`right = min(baseRight, rect.width - insetX)`；`width = max(0, right - left)`；`y = rect.height - hThickness`，`height = hThickness`；
  - 当 `cornerRadius <= 0`（`radiusPx <= 0`）时直接走原公式（或公式自然得到 inset=0，输出与旧版逐位相同；建议保留 `if` 旧路径以避免浮点误差影响像素/rect 精确比较）。
- **有效性/隐藏规则**：
  - `vThickness <= 0` 或 `width <= 0` 或 `height <= 0`（含圆角使可用长度归零）→ 对应滚动条 `setVisible(false)`，并清零对应滚动偏移（`m_scrollY = 0` / `m_scrollX = 0`）/同步滚轮范围逻辑不崩溃；隐藏时不绘制/不命中；
  - 可见性/范围计算：先按现有内容溢出与对向滚动条厚度规则决定 tentative `vVisible/hVisible`，再计算两矩形；若某条因圆角长度 `<=0` 需隐藏，则按对向条可见性重新计算另一条的可用空间/范围/rect（隐藏一条会释放宽度/高度）；**不重新显示**已因圆角长度<=0 隐藏的条（单调收敛，避免相互触发振荡；下一次外部触发更新时可重新评估内容需求）；最多两轮即可完成；
  - 文本可用区/裁剪/光标可见仍按既有 `vThickness/hThickness` 扣减（不因滚动条缩短而把文本画进滚动条带）；`m_vScrollBar->setRect` 传入内缩后 rect（隐藏时可为 0 长度 rect 或保持非负内缩 rect，`ScrollBar::calculateTrackRect/ThumbRect` 对 0/极短 track 安全，不产生负尺寸；draw 因 visible false 跳过）；
  - 圆角导致可用长度变短后，`ScrollBar::m_trackRect` 随 rect 缩短，thumb 最小长度 `m_thickness` 可能大于 track 长度；`calculateThumbRect` 已 `thumbLength = min(max(minThumb, ratioLen), trackLen)`，需测试 `thumbLength==trackLen` 时拖拽/翻页 clamp 不除零（`thumbTravel<=0` 分支返回 0/clamp）。

### 4.3 CodeEditor 滚动条 rect 内缩与可见性

> **厚度来源（v1.6 与 CR30002 D4 合并）**：同 §4.2，`vThickness`/`hThickness` 统一为 `sb = getEffectiveScrollbarThickness()`（CodeEditor 默认 16），受管回调/主题/embedded 部件厚度变化触发 `updateVScrollBar()/updateHScrollBar()`；`CodeEditor::updateV/H` 覆写同时保留基类受管状态/回调，不直接读裸 `m_vScrollBar->getThickness()` 作为布局唯一来源。

- **基础 rect（保持现状）**：
  - 竖条：`vLeft = rect.width - margin.right - vThickness`；`baseTop = margin.top`；`baseBottom = rect.height - margin.bottom - (hVisible ? hThickness : 0)`；`width = vThickness`；`baseHeight = max(0, baseBottom - baseTop)`；
  - 横条：`gutterLogical = m_showLineNumbers ? m_ceEffectiveGutterWidth : 0`；`hLeft = margin.left + gutterLogical`；`baseRight = rect.width - margin.right - (vVisible ? vThickness : 0)`；`baseWidth = max(0, baseRight - hLeft)`（等价现有 `availableWidth`）；`hTop = rect.height - margin.bottom - hThickness`；`height = hThickness`；
- **内缩**（使用同一 `insetX/insetY` 基于外矩形 `rect` 的圆角轮廓）：
  - 竖条：`top = max(baseTop, insetY)`；`bottom = min(baseBottom, rect.height - insetY)`；`height = max(0, bottom - top)`；保留 `x=vLeft`、`width=vThickness`；
  - 横条：`left = max(baseLeft, insetX)`；`right = min(baseRight, rect.width - insetX)`；`width = max(0, right - left)`；保留 `y=hTop`、`height=hThickness`；
  - 注意：`margin.top/bottom/left/right` 以逻辑单位（现有 `updateV/H` 使用 `getMargin()` 逻辑值；`ceComputeViewport` 用缩放后的像素值，二者口径不同，不要混用）；若 margin 已大于 inset 则 `max/min` 保持 margin 基准（不把滚动条拉回圆角外）；gutter 同理 `max(hLeft, insetX)`；
- **长度<=0 隐藏**：同 TextArea 规则隐藏对应条并重算另一条范围/rect；`vThickness/hThickness <=0` 同；
- **文本视口/裁剪**：`ceComputeViewport`/`draw` 文本裁剪/gutter 裁剪仍按原厚度扣减（`textRightPx` 扣 `vThick`、`textBottomPx` 扣 `hThick`），避免文本按新位置伸入滚动条区域；`currentLineHighlight`/selection/cursor 保持在文本视口内，不越圆角。

### 4.4 圆角/缩放变更刷新入口（含基类 `setCornerRadius` 非虚，不新增公开 API）

**约束遵守（阻塞整改）**：不新增 `TextArea::setCornerRadius` 公开方法（避免公开头文件 API 面增量及经 `ControlImpl*`/`Control*` 调用不刷新的静默差异）；仅在 `include/TextArea.h` 增加受保护（`protected`，供 `CodeEditor` 子类继承/调用，非公开 API）缓存/辅助声明（`m_lastInsetX/m_lastInsetY`、`syncCornerScrollBarInsets()` 等成员，不改公共签名），`CodeEditor` 继承/复用。

需要保证以下路径均能重算 rect：
1. **C++ 直接调用基类非虚 `setCornerRadius(float)`（含经 `ControlImpl*`/`Control*` 或 `parseCommonProperties` 旧直调）**：无法拦截调用本身，改为**内部缓存内缩值 + 惰性同步**：TextArea 维护上一次应用的内缩 `m_lastInsetX/m_lastInsetY`（初始哨兵如 -1），每次 `updateVScrollBar()/updateHScrollBar()` 末尾记录当前计算值；新增受保护辅助 `syncCornerScrollBarInsets()` 计算当前 `insetX/insetY`，若与缓存不同则调用 `updateVScrollBar(); updateHScrollBar();`；统一在既有 flush 之后、更新/绘制滚动条前调用 `syncCornerScrollBarInsets()`：`TextArea::update()` 在 `flushScaleLayout()` 分支之后（禁用 `update()` 提前返回的场景由 `draw()` 路径兜底）、`TextArea::draw()` 在 `flushScaleLayout()` 之后；`CodeEditor::update()`/`draw()` 在 `ceFlushLayoutDirty()` 之后；避免 flush 前后重复计算与旧字体期间刷新；这样直接 `setCornerRadius()` 最迟在同一帧 `update()` 或 `draw()` 绘制滚动条前生效，不会静默长期停留旧 rect；不改变基类非虚签名/ABI/vtable；
2. **`setFloatProperty` 拦截（立即刷新）**：`TextArea::setFloatProperty` 与 `CodeEditor::setFloatProperty` 在 `strcmp(prop, kCornerRadius)==0` 时：调用下一层（EditBox/ControlImpl `setFloatProperty`，其内部调用 `setCornerRadius(value)` 并返回 1），成功后 `updateVScrollBar(); updateHScrollBar();` 并同步缓存，返回 1；非法值遵循既有 `ControlImpl::setCornerRadius` 语义：`radius > 0 ? radius : 0`（因此负值/0/NaN 均置 0，NaN 因比较为 false；不新增校验/不改变 Inf 既有未校验行为；测试覆盖负值/0/NaN→0 与正有限值）；
3. **JSON 布局**：`LayoutParser::parseCommonProperties` 当前 `ctrl->setCornerRadius(value)`（`LayoutParser.cpp:3797-3798`）绕过属性通道；改为 `ctrl->setFloatProperty(PropertyNames::kCornerRadius, value)`（对全部控件等价，因 `ControlImpl::setFloatProperty` 的 `kCornerRadius` 分支就是 `setCornerRadius(value)`，已核对 `src/ControlBase.cpp:1470`）；JSON `corner-radius` 经 TextArea/CodeEditor override 立即刷新，并需全量回归布局解析测试；
4. **主题**：`ThemeRuntime::applyValue` 的 `key == kCornerRadius` 分支（`src/ThemeStyle.cpp:754`）调用 `ctl->setFloatProperty(key, atof(...))`，自动触发刷新；主题切换/变体后更新；
5. **缩放（事实核对）**：`TextArea::refreshScaleWith`（`TextArea.cpp:1707-1709`）标脏 `m_scaleLayoutDirty`，`flushScaleLayout()`（`TextArea.cpp:421-435`）在 `update()`/`draw()` 中执行 `rebuildLines()`+`updateVScrollBar()/updateHScrollBar()`；`CodeEditor::refreshScaleWith` 标脏 `m_ceLayoutDirty`，`ceFlushLayoutDirty()`（`CodeEditor.cpp:1127-1148`）已在 `:1145-1146` 调用 `updateVScrollBar()/updateHScrollBar()`，无需重复追加；非等比缩放时 `insetX=R/sx`、`insetY=R/sy` 变化，以上 flush 路径已覆盖，另在 `syncCornerScrollBarInsets()` 中按当前 `getScaleXX/YY` 计算内缩可兜底延迟缩放；需新增非等比缩放像素/几何断言；
6. **受管厚度/主题/embedded 变更与 `setRect`/字体/换行**：`applyScrollbarThickness(v, fromTheme)` 更新显式/主题槽后调用 `updateVScrollBar(); updateHScrollBar();`（重算圆角内缩 rect/可见性/`setThickness(sb)`）；`setRect`/字体/换行/缩放既有调用 updateV/H 保持；**不再有宿主 `setScrollBarThickness`/`getScrollBarThickness`/`setFloatProperty("scrollbar-thickness")`/`LayoutParser` 顶层解析**（由 CR30002 v2.5 同批移除；`PropertyNames` 相关 2 键删除，批次 805）；
7. **GetPtr / 受管内嵌条（v1.6 与 CR30002 D4 合并）**：`TextArea::getPtrProperty` 暴露 `scroll-bar`（`m_vScrollBar`）/`h-scroll-bar`（`m_hScrollBar`），`CodeEditor` 继承；两内建条在构造函数已 `addControl` 属宿主子树，`ownsControl` 自然为 true（无需 ComboBox 特殊归属补丁）；句柄稳定不重建，可 `SetFloat("thickness", v)`（受管回调→宿主 `applyScrollbarThickness` 写显式槽并触发 updateV/H）与 `SetColor("track"/"thumb"/"thumb-hover"/"thumb-pressed", ...)`（显式记录）；内嵌部件对象 `"scroll-bar": {"thickness": ..., 颜色...}` / `"h-scroll-bar": {颜色...}` 同路径（CR30002 §5.4）；`getFloatProperty("thickness")` 返回生效厚度；不再支持 `scrollbar-thickness`；
8. **合并刷新顺序/可见性优先级（与 CR30002 §5.6 一致）**：`updateVScrollBar()/updateHScrollBar()` 统一按“`sb=getEffectiveScrollbarThickness()` → 基底线（TextArea 外矩形 / CodeEditor margin+gutter）→ CR31001 `R/sx`、`R/sy` 圆角内缩 → 长度/可见性（长度<=0 或 `sb<=0` 隐藏并清对应偏移、重算另一条；单调隐藏不重新显示因圆角长度隐藏的条）→ `setRect` + `setThickness(sb)`”执行；文本可用区/裁剪/光标/gutter/滚动范围仍按 `sb` 预留；`applyScrollbarThickness`/主题更新不得把因圆角长度隐藏的条重新显示到越角位置，下一次外部触发按当前圆角重新评估；
9. **测试访问**：通过 `EditBoxTestAccess` 模式的测试友元 `TextAreaTestAccess`/`CodeEditorTestAccess`（仅头文件 friend 声明 + 测试翻译单元定义，不新增公共方法/导出符号），同时断言圆角 inset rect 与有效厚度 `sb`/受管 bar `getThickness()` 一致；headers 批次最终 805；
10. **合并实现硬性约束**：`CR30002 D4` 与本 CR 同批实施时优先合并 `updateV/H` 计算与 `setFloatProperty` 分支（只保留 `kCornerRadius` 拦截与 CR30002 受管/移除旧键），避免先后两次修改同一区域；具体合并顺序/接口见 §4.6。

### 4.5 关键边界行为表

| 场景 | 预期 |
|---|---|
| `corner-radius=0`（仅竖/仅横/双显，任意缩放） | 滚动条 rect、像素、命中、滚动范围与旧版完全一致（旧路径直返公式；新增断言锁定 rect） |
| `corner-radius=16/24/28`，220×120，双显 | 竖条 `y=insetY..H-hThickness-insetY`（若底端被 h 约束）且 `x=W-16`；横条 `x=insetX..W-16-insetX`（TextArea）/考虑 gutter；四角圆角外包区域无 track/thumb 像素 |
| 仅竖（无横） / 仅横（无竖） | 竖条上下各内缩 (或横条左右各内缩)，另一端按完整高度/宽度；无越角像素 |
| 圆角很大/控件很矮（`height <= 2*insetY` 等） | 对应条长度<=0 隐藏，不绘制/不命中；另一条按新可见性更新范围/rect；无负尺寸/除零/崩溃；滚动偏移重置为 0 |
| CodeEditor margin/gutter | 竖条 `top=max(margin.top,insetY)`、`bottom=min(rect.height-margin.bottom-(hVisible?hThick:0), rect.height-insetY)`；横条 `left=max(margin.left+gutterLogical,insetX)`、`right=min(rect.width-margin.right-(vVisible?vThick:0), rect.width-insetX)`；gutter 不随横滚，文本不覆盖滚动条 |
| 缩放 ×1.5 等比 | 物理圆角=cornerRadius*1.5，逻辑内缩仍=cornerRadius clamp 短边半；像素圆角外包区无滚动条像素；rect 逻辑值稳定（除厚度外） |
| 非等比缩放（如 ×1.5/×1） | `insetX=R/sx`、`insetY=R/sy` 各自匹配物理圆角轮廓；像素探针无越角；文本厚度按缩放扣减 |
| 主题/布局/API 修改 `corner-radius` | 属性/JSON/主题/C ABI 路径即时重算 rect；C++ 直接 `ControlImpl::setCornerRadius` 最迟下一次 `update()`/`draw()` 绘制滚动条前同步；主题切换亮/暗/圆角变更后生效；NaN/负值按基类语义 clamp 0 |
| 拖拽/点击/滚轮 | 点击/拖动内缩后轨道与滑块正常；原圆角外包角落点击不再命中滚动条（落入文本/控件或忽略，符合新 rect）；滚轮滚动内容正常；滚动范围/pageSize 仍按可用区（含厚度扣减）计算 |
| 文本裁剪/光标/gutter/选区 | 文本仍裁剪到扣除滚动条厚度后的视口，不因滚动条缩短被滚动条覆盖/越界；光标滚动可见逻辑不受影响 |
| 既有滚动/选区/换行/CodeEditor 高亮 | 全部回归通过；不改变非圆角默认像素/行为 |

### 4.6 与 CR20261230002 D4 合并实施契约（v1.6 新增）

按设计器评审补充决策（CR30002 §九），CR30002 D4 纳入 TextArea/CodeEditor 并与本 CR 同批实施，合并点如下（两文档口径一致）：

1. **句柄/归属**：`TextArea::getPtrProperty` 暴露 `scroll-bar`/`h-scroll-bar`（`m_vScrollBar`/`m_hScrollBar`），CodeEditor 继承；两 bar 构造时已 `addControl` 属宿主子树，`ownsControl` 自然为真（无需 ComboBox 特殊归属补丁）；内建条进入受管模式（`setOwnerManaged(true)` + `onThicknessRequest` 回调 `applyScrollbarThickness(v, fromTheme)`），对象不重建，句柄稳定；
2. **宿主 `scrollbar-thickness` 移除**：TextArea/CodeEditor 既有公开 `setScrollBarThickness(float)`/`getScrollBarThickness()`、`setFloatProperty/getFloatProperty("scrollbar-thickness")`、`LayoutParser` 顶层解析、schema `scrollbar-thickness`、`part-types` 顶层字段、`ThemeStyle` `kJsonScrollBarThickness` 采集全部移除（`kScrollbarThickness`/`kJsonScrollBarThickness` 从 `PropertyNames` 删除，批次 805）；内部厚度状态改私有 `applyScrollbarThickness(v, fromTheme)`/`getEffectiveScrollbarThickness()`；旧布局 strict 拒绝并提示改用内嵌 `scroll-bar.thickness`（一次性脚本 `Temp/migrate_scrollbar_thickness.py` 由设计器侧执行；无运行期兼容/迁移）；
3. **统一 `updateV/H` 流程**：`sb = getEffectiveScrollbarThickness()` → 基底线（TextArea 外矩形；CodeEditor margin/gutter）→ CR31001 `R/scaleX`、`R/scaleY` 圆角内缩 → 长度/可见性（长度<=0 或 `sb<=0` 隐藏对应条并清偏移/重算另一条）→ `setRect` + `setThickness(sb)`；文本可用区/裁剪/光标/gutter/滚动范围仍按 `sb` 扣除；`applyScrollbarThickness` 更新厚度/槽后调用 `updateV/H`；`syncCornerScrollBarInsets()` 使用当前 `getEffectiveScrollbarThickness()` 并在 `flushScaleLayout()`/`ceFlushLayoutDirty()` 之后、更新/绘制前调用；
4. **`setFloatProperty` 合并**：TextArea/CodeEditor `setFloatProperty` 仅拦截 `kCornerRadius`（CR31001；负值/0/NaN 按基类 clamp 0）并立即 `updateV/H`；不再拦截 `kScrollbarThickness`（已删除）；`LayoutParser::parseCommonProperties` 的 `corner-radius` 走 `setFloatProperty(kCornerRadius)`；`CodeEditor::setFloatProperty` 确保不因 `EditBox` 调用链丢失 `kCornerRadius` 分支；
5. **可见性/主题/embedded**：`scroll-bar { thickness }` 及 `scroll-bar.textarea-scrollbar`/`scroll-bar.codeeditor-scrollbar` 通过受管回调写主题槽/显式槽；embedded 部件（`scroll-bar` 厚度+4色、`h-scroll-bar` 4色）经 `applyObject` 记录显式并在主题 replay 后保持；厚度/主题更新不得把因圆角长度<=0 隐藏的条重新显示到越角位置（单调隐藏；下一次外部触发按当前圆角重评）；
6. **Schema/part-types/测试**：CR30002 D4 为 `text-area`/`code-editor` schema 增加 `scroll-bar`/`h-scroll-bar` 的 `x-embedded-control`（`part-scroll-bar` 仅 `thickness`+4 色，`root:false, child:true`）并移除顶层 `scrollbar-thickness`；designer 部件行/过滤/迁移脚本协同；测试合并：GetPtr 直控厚度/颜色 + embedded 部件对象 + 主题 `scroll-bar { thickness }` + `corner-radius` 16/24/28 组合、单/双条、margin/gutter、缩放非等比、隐藏重算，`TextAreaTestAccess`/`CodeEditorTestAccess` 同时断言圆角 inset rect 与有效厚度一致（详见 §6/§7）。

## 5. 影响范围与代码改动清单（实施阶段）

| 文件 | 改动 |
|---|---|
| `src/TextArea.cpp`/`include/TextArea.h` | 新增统一圆角内缩辅助（按 `getCornerRadius()`/缩放口径计算 `insetX/insetY`，常量化）；更新 `updateVScrollBar()/updateHScrollBar()` 使用受管有效厚度 `getEffectiveScrollbarThickness()` + base rect 内缩 + 长度 clamp<=0 隐藏/另一条重算 + `setThickness(sb)`；`setFloatProperty(kCornerRadius)` 即时刷新；受保护缓存 `m_lastInsetX/Y` + `syncCornerScrollBarInsets()` 在 `update()/draw()` 兜底直接基类 `setCornerRadius`；与 CR30002 D4 合并：`getPtrProperty` 暴露 `scroll-bar`/`h-scroll-bar`、受管回调 `applyScrollbarThickness`、移除公开 `set/getScrollBarThickness` 与 `kScrollbarThickness` 分支（不改公共 `setCornerRadius` API）；`friend struct TextAreaTestAccess;`；核对 `flushScaleLayout`/`setRect`/draw 文本扣减按 `sb` 不变 |
| `src/CodeEditor.cpp`/`include/CodeEditor.h` | `updateVScrollBar()/updateHScrollBar()` 按 margin/gutter 基础 rect + 有效厚度 `sb` + 外框圆角内缩、长度 clamp/隐藏/重算 + `setThickness(sb)`；`setFloatProperty(kCornerRadius)` 即时刷新（保留 EditBox 调用链，不含已删 `kScrollbarThickness` 分支）；`update()/draw()` 调用 `syncCornerScrollBarInsets()`；核对 `ceFlushLayoutDirty()` 已调用 updateV/H（`CodeEditor.cpp:1145-1146`）；继承 TextArea `getPtrProperty`/受管回调/GetPtr `scroll-bar`/`h-scroll-bar`；`friend struct CodeEditorTestAccess;`；文本 viewport 预留按 `sb` 不变 |
| `src/LayoutParser.cpp` | `parseCommonProperties`（`3797-3798`）的 corner-radius 改走 `setFloatProperty(PropertyNames::kCornerRadius, value)` 使 JSON 路径即时刷新（对其它控件等价）；与 CR30002 同批：TextArea/CodeEditor 注册 embedded 部件并移除顶层 `scrollbar-thickness` 解析（CR30002 负责），不在本 CR 单独重复；布局解析全量回归 |
| `src/ThemeStyle.cpp` | 已核对 `border-radius`/`corner-radius` 在 `applyValue` `key==kCornerRadius` 分支（`:754`）走 `setFloatProperty`，无需改主题语法；测试覆盖主题修改圆角后刷新 |
| `include/ControlBase.h` / `src/ControlBase.cpp` | 预期不改（`setCornerRadius` 保持非虚）；仅在评审确认需修改圆角口径（`radiusPx` 公式）时另行评估，本 CR 以匹配现有绘制口径为准 |
| `test/CMakeLists.txt` | 新增 `test_cr_editor_corner_scrollbar` 加入 `UI_TEST_EXECUTABLES` |
| `test/test_cr_editor_corner_scrollbar.cpp`（新） | §6 像素/几何/交互探针；扩展 `test_cr_code_editor.cpp`/`test_cr_textarea_cursor_newline.cpp` 等必要的属性/回归断言 |
| `docs/controls/textarea.html`、`code-editor.html`、`docs/appendix/properties.html` | 说明 `corner-radius` 下内建滚动条自动内缩、`corner-radius=0` 兼容、CodeEditor margin/gutter 口径、极大圆角隐藏规则；对比截图与可复现布局 |
| `layouts/`、`testing_scripts/shot_layouts/`、`docs/assets/controls/` | 可复现 TextArea/CodeEditor 圆角 0 vs 28（及 16/24）布局/截图（见 §7） |
| `design/CR20261224001_CodeEditor_Design.md`（CodeEditor 设计，非 `CodeEditor_Design.md`）、相关 TextArea 设计文档（如涉及）、`README.md`、`API_Mapping_Table.md` | 同步设计文档说明与测试计数（实施后） |
| `release/`、设计器 `subModules/UICornerstone/` | `make_release` 更新并同步（保留 `.git`/`LICENSE`/`README.md`）；`check_release_headers.py` PASS（批次最终 805；本 CR 不改 PropertyNames，CR30001 +4/CR30002 -2） |

本 CR 自身不修改：`include/PropertyNames.h`、`include/UICornerstoneAPI.h`、`binding/include/UICornerstone.h`、`docs/schema/declarative-ui.schema.json`（`corner-radius` 已存在）、`src/ScrollBar.cpp`（仅使用既有 setRect/hit/drag；如测试发现极小轨道除零需最小内部守卫再记录）。同批 CR30002 会修改 `include/PropertyNames.h`（移除 2 键，批次 805）、`docs/schema`（T/E 移除顶层 `scrollbar-thickness`/新增 `scroll-bar`/`h-scroll-bar` 部件）、`src/ScrollBar.cpp`（受管模式/移除 `scrollbar-thickness`）；两 CR 合并验收按 §4.6。

## 6. 自动化测试与验收计划

### 6.1 几何/属性/回归断言（扩展 `test_cr_code_editor.cpp`/新探针内结构断言）

1. `corner-radius=0`：TextArea/CodeEditor 竖/横条 rect 与旧公式逐项相等；**测试访问方式已定稿**：沿用项目既有 `EditBoxTestAccess`（`include/EditBox.h:47`）模式，在 `include/TextArea.h`/`include/CodeEditor.h` 增加 `friend struct TextAreaTestAccess;`/`friend struct CodeEditorTestAccess;`（仅测试友元声明，定义在测试翻译单元；不新增 `setCornerRadius` 等公共方法/符号、headers 批次 805 不变），直接读取 `m_vScrollBar/m_hScrollBar` 的 `getRect()/getVisible()/getThickness()` 与 insets/缓存值，同时断言受管有效厚度 `getEffectiveScrollbarThickness()` 与 bar 厚度一致；同时保留像素探针验证；
2. `corner-radius` 属性路径：C++ `setFloatProperty("corner-radius")` 立即刷新；直接 `ControlImpl::setCornerRadius` 后至少调用一次 `update()` 或 `draw()` 后 rect 与新圆角一致（`syncCornerScrollBarInsets()` 生效，且不依赖可见性之外的每帧额外开销）；C ABI `SetFloat/GetFloat`、JSON `corner-radius`（经 `parseCommonProperties` 属性通道）、主题 `border-radius`/`corner-radius`、Binding `SetFloat` 设置后即时更新滚动条 rect；负值/0/NaN 按基类 ternary 语义 clamp 为 0（测试断言）；与 CR30002 D4 受管厚度组合：embedded `scroll-bar.thickness`/GetPtr `SetFloat("thickness")`/主题 `scroll-bar { thickness }` 变更后触发 `updateV/H`，圆角 inset rect 与有效厚度一致；
3. 缩放：设置缩放 ×1.5/非等比（如 xScale=1.5/yScale=1），刷新（含 `update()/draw()` flush）后 rect/inset 符合 §4.1 公式（等比时逻辑 inset=cornerRadius、物理半径×scale；非等比 insetX/insetY 分别换算）；`corner-radius=0` 缩放与旧版一致；
4. 极端圆角/细小控件：`corner-radius` >= 半高/半宽/整个高度（如 120×60、radius=100）时对应条隐藏（`getVisible()==false`）、无负 rect、不崩溃；文本仍可显示/滚动逻辑不除零；
5. 既有回归：`test_cr_code_editor`、`test_cr_code_editor_large_selection`、`test_cr_textarea_cursor_newline`、`test_cr_text_tab_indent` 等 TextArea/CodeEditor 全部测试在六组合通过（测试中旧 `scrollbar-thickness` 布局/调用按 CR30002 迁移为内嵌 `scroll-bar.thickness`/GetPtr；删除旧宿主属性的编译/运行断言）；
6. **D4 合并专项（GetPtr/embedded/主题/圆角组合）**：`GetPtr("scroll-bar"/"h-scroll-bar")` 返回非空稳定句柄；`SetFloat("thickness", 8/16)` 与 `GetFloat("thickness")`、`SetColor(track/thumb*)` 生效且主题切换/重建后保持；embedded 部件对象 `"scroll-bar": {"thickness":8, 颜色...}` + `"h-scroll-bar": {颜色...}` strict PASS 并生效；主题 `scroll-bar { thickness }`/`scroll-bar.textarea-scrollbar`/`scroll-bar.codeeditor-scrollbar` 生效且显式（embedded/GetPtr）优先；`SetFloat/GetFloat("scrollbar-thickness")` 失败（已移除）；上述与 `corner-radius` 16/24/28、单/双条、margin/gutter、缩放非等比、隐藏重算组合断言（与 CR30002 §7.1/§7.2 交叉）；

### 6.2 像素探针（`test/test_cr_editor_corner_scrollbar.cpp`）

- 统一窗口/背景/字体/缩放；TextArea/CodeEditor 设置高对比背景/边框（如亮色背景白、圆角外透明/异色背景用于识别越角像素，注意控件外属窗口背景色；RGBA 像素检查 track `(50,50,50)` / thumb `(120,120,120)` 或显式主题颜色）与纯色 track/thumb 便于识别；`UICornerstone_CaptureControl`/`CaptureRect` 读像素；`auto=5`+timeout；使用 TextArea 220×120、`corner-radius=28`、默认 thickness 16 双显作为主复现，并覆盖 16/24/28、仅竖（窄宽长文本）/仅横（word-wrap=false 单行超宽）/双显、缩放 ×1/×1.5（及非等比必测）、TextArea & CodeEditor（含 show-line-numbers true/false、margin/content-padding、gutter）。
- 用例：
  1. **角落像素无越界**：四角圆角外包区域（按绘制圆角轮廓计算，取每角多点，如角方形区域中距圆心 > R 的点）不出现 track/thumb 色（与控件背景/边框/外部窗口背景一致）；同时确认圆角内合法区域滚动条可见（track/遮罩/thumb 像素存在，宽度符合厚度，端点约在 inset 处）；
  2. **0 圆角基线**：`corner-radius=0` 时 220×120 双显像素/滚动条端点与旧行为逐像素一致（或对基线截图/旧公式断言）；滚轮滚动后 thumb 位置正确；
  3. **仅竖/仅横/双显**：三种情形各自角落检查；竖条 only 时上下端点内缩；横条 only 时左右端点内缩；双显时右下交汇处竖条不进入底右圆角且横条不进入右端；CodeEditor gutter 场景横条起点≥gutter 且按 inset 调整；
  4. **文本裁剪/占位**：验证文本/选区/当前行高亮/gutter 仍按原厚度预留（例如控件右边缘文本区不覆盖滚动条；滚动后文本仍被裁剪在滚动条左侧/上方），并可读；
  5. **命中/拖拽/滚轮**：对内缩后轨道/滑块点击翻页、拖动滑块改变滚动偏移；对原圆角外包角落坐标点击不触发滚动条拖动/翻页；滚轮在控件内滚动内容仍正常（TextArea/CodeEditor）；缩放下坐标换算正确；隐藏情形下不响应；
  6. **主题/圆角动态变更**：运行时修改 `corner-radius`（C ABI/属性/主题切换）后截屏验证即时更新；亮/暗主题下 track/thumb 圆角内缩同样成立；
  7. **三后端 / 六组合**：SDL3/SFML/raylib Debug/Release 全部构建运行通过（TextArea 与 CodeEditor 各覆盖 0/16/24/28、仅竖/仅横/双显、×1/×1.5/非等比、margin/gutter、动态圆角变更）；
  8. **D4 组合像素**：TextArea/CodeEditor 以 embedded `scroll-bar.thickness=8`/16 + GetPtr 颜色 + 主题 `scroll-bar { thickness }` 与 `corner-radius` 16/24/28 组合采样四角无越角、条宽=有效厚度、文本不覆盖滚动条带；主题 class 仅命中对应宿主；无宿主 `scrollbar-thickness` 布局 strict 拒绝；
  9. **回归矩阵**：tools ctest 79/79（新增布局/fixtures 数量以实施为准）；全量 SDL3 Debug 回归通过。

### 6.3 发布交付

- `build_scripts/make_release.bat` 更新 `release/` 并同步 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`，记录差异/DLL 哈希/headers 805 PASS（批次最终；CR30001 +4/CR30002 -2））；requirements 镜像登记引擎 closed；设计器侧用 `Temp/probe_textarea_corner.py` 复验四角无越角像素、GetPtr/embedded 厚度/主题 class 与圆角 16/24/28 组合、移除临时规避建议，回归 TextArea/CodeEditor/主题/导出后置设计器 closed。

## 7. 用户手册、示例与截图计划

- `docs/controls/textarea.html`、`docs/controls/code-editor.html`：
  - 补充 `corner-radius` 说明：内建滚动条轨道两端按实际圆角自动内缩（竖条上下、横条左右），不越出圆角边框；`corner-radius=0` 与原行为完全一致；圆角过大导致轨道长<=0时自动隐藏对应滚动条；CodeEditor margin/gutter 下公式口径；文本仍保留滚动条厚度占位；运行时修改圆角/主题立即生效；
  - 与 CR30002 D4 同步：说明 `scroll-bar`/`h-scroll-bar` GetPtr、内嵌部件对象 `scroll-bar` 厚度/颜色、主题 `scroll-bar`/`scroll-bar.textarea-scrollbar`/`scroll-bar.codeeditor-scrollbar`、默认厚度 16；**移除旧宿主 `scrollbar-thickness` 属性说明/示例**，注明旧键 strict 拒绝及一次性迁移脚本；
  - 提供 JSON/C++/C ABI/Binding `corner-radius` 示例与可复现布局命令。
- 截图（实际引擎渲染，统一窗口/背景/字体/缩放；可复现布局入库并登记 `docs/assets/controls/README.md`、`testing_scripts/shot_layouts/README.md`）：
  - 保留 `textarea-overview.png`/`code-editor-overview.png`；新增对比截图 `textarea-corner-radius-0.png` vs `textarea-corner-radius-28.png`（同布局仅 `corner-radius` 差异，双显/滚动内容，展示四角无滚动条越界），`code-editor-corner-radius-0.png` vs `code-editor-corner-radius-28.png`（含 gutter）；可选 `textarea-corner-radius-28-vertical-only.png` 展示仅竖条；布局 `layouts/cr_textarea_corner_radius.json`、`layouts/cr_code_editor_corner_radius.json`（或 default/28 成对，逐键仅差 corner-radius）；由 `manual_shots` 生成并转 PNG。
- `docs/appendix/properties.html`（TextArea/CodeEditor `corner-radius` 说明同步；旧 `scrollbar-thickness` 条目由 CR30002 移除）、`docs/appendix/{declarative-syntax,code-editor}.html`（CR30002 同步内嵌部件/旧键移除）、`design/CR20261224001_CodeEditor_Design.md` 及相关 TextArea 设计文档（如涉及）、`README.md` 实施后同步；本 CR 不改 schema，但同批 CR30002 同步 text-area/code-editor schema（移除 `scrollbar-thickness`、新增 `scroll-bar`/`h-scroll-bar` 部件）与 part-types。

## 8. 验收对照（CR20261231001）

| CR 验收点 | 设计对应 | 验证 |
|---|---|---|
| 按 `corner-radius` 读取并内缩竖条上下/横条左右（含 CodeEditor margin/gutter） | §4.1-4.3 逻辑坐标换算公式 | §6.2 四角像素 + §6.1 几何断言 |
| 长度 `max(0)`、极大圆角隐藏对应条、文本占位保持 | §4.2/4.3 隐藏与重算；§4.5 边界表 | §6.1.4 + §6.2 极限/文本占位 |
| 命中/拖拽/滚轮随新 rect；双显不越右下交叉 | §2 表格 `ScrollBar` hit/drag 基于 rect；§4.2/4.3 | §6.2.5 交互像素/事件测试 |
| `corner-radius=0` 像素/行为完全兼容 | §4.2 保留旧路径/公式 insets=0 | §6.2.2 rect/像素基线 + 既有回归 |
| 大圆角 16/24/28 仅竖/仅横/双显，缩放 ×1/×1.5/非等比，三后端 | §6.2 矩阵 | 六组合像素探针 + 全量回归 |
| 本 CR 自身不新增/修改公开 API/ABI/Binding/PropertyNames/JSON schema；同批 CR30002 D4 提供 GetPtr/embedded 并移除 T/E 宿主 `scrollbar-thickness`/2 键，批次最终 805 | §3.2/§4.4/§4.6/§5（不新增 `TextArea::setCornerRadius` 公开方法；仅受保护/非公开成员与测试友元；GetPtr/受管/旧键移除按 CR30002 合并） | headers 批次 805 PASS；本 CR 无 schema 键变更（CR30002 schema 同步）；GetPtr/embedded/旧键 strict 拒绝测试 |
| GetPtr/embedded/主题厚度 + 圆角 16/24/28 组合、margin/gutter、缩放非等比、隐藏重算 | §4.2/§4.3/§4.4/§4.6/§6 | §6.1.6 + §6.2.8 像素/几何/交互 + CR30002 交叉测试 |
| 设计器交付后复验移除规避 | §6.3 | 设计器 `probe_textarea_corner.py` 复验闭环 |

## 9. 设计器评审答复与剩余风险（2026-12-31）

设计器评审结论：**通过（无阻塞；待确认项可接受）**，并补充 CR30002 D4 纳入 TextArea/CodeEditor、与 CR31001 同批合并，以及彻底移除宿主 `scrollbar-thickness`。答复/确认如下：

1. **公式口径（已接受）**：以源码绘制口径为准：`R=min(cornerRadius*min(scaleX,scaleY), min(drawW,drawH)*0.5)`，逻辑内缩 `insetX=R/scaleX`、`insetY=R/scaleY`；等比缩放时逻辑内缩=cornerRadius（clamp 短边半），非等比分别换算。
2. **隐藏阈值（已接受）**：长度 `<=0` 或对应厚度 `<=0` 时隐藏该滚动条并清对应滚动偏移（`m_scrollY`/`m_scrollX`），隐藏一条后按另一条可见性重算范围/rect；单调隐藏不把因圆角长度隐藏的条重新显示到越角位置；下一次外部触发按当前圆角重新评估。
3. **TextArea/CodeEditor 基底线（已接受）**：TextArea 保持外矩形无 margin 基准，CodeEditor 保持 margin/gutter 基准。
4. **LayoutParser 属性通道（已接受）**：圆角属性（corner-radius）统一走 `setFloatProperty(kCornerRadius)`；直接基类 `setCornerRadius` 由 `syncCornerScrollBarInsets()` 在 `update()/draw()` 兜底；不新增公开方法。
5. **测试友元（已接受）**：`TextAreaTestAccess` 仅 friend TextArea（访问 m_vScrollBar/m_hScrollBar/m_lastInsetX/Y 等）；`CodeEditorTestAccess` 仅 friend CodeEditor 并委托前者读取基类受保护缓存；不新增公共方法/导出符号；同时断言圆角 inset rect 与有效厚度。
6. **D4 同批合并（设计器补充，已纳入 §4.4/§4.6/§5/§6）**：TextArea/CodeEditor 暴露 `scroll-bar`/`h-scroll-bar` GetPtr（构造时已 addControl，自然归属、稳定句柄）、进入受管模式（`setOwnerManaged(true)` + 回调）并可经 embedded 部件配置 `thickness`+4 色；与 CR30002 合并 `updateV/H` 圆角/有效厚度流程与 `setFloatProperty`（仅 `kCornerRadius` 拦截）；**移除 T/E 宿主 `scrollbar-thickness`（公开 `set/getScrollBarThickness`、属性、解析、schema/part-types、主题采集）**；主题 class 增加 `textarea-scrollbar`/`codeeditor-scrollbar`；无主题默认 16；旧布局 strict 拒绝+一次性脚本迁移（无运行期兼容）；
7. **批次计数/文档**：批次最终 PropertyNames 805（CR30001 +4、CR30002 -2；本 CR 不改键）；`TextArea/CodeEditor` 旧 `scrollbar-thickness` 相关文档/测试/布局/截图与 CR30002 同批迁移；测试覆盖 GetPtr/embedded thickness + 颜色 + 圆角 16/24/28 组合；
8. **剩余风险**：与 CR30002 同批修改同一 `updateV/H`/`setFloatProperty` 区域，需按 §4.6 一次性合并并交叉回归（避免先后两次改同一处）；旧宿主 `scrollbar-thickness` 移除为破坏性变更，需设计器迁移脚本与用户手册说明；CodeEditor `setFloatProperty` 调用链需核对不丢 `kCornerRadius`；圆角极大/控件极矮隐藏后的滚动偏移/命中/滚轮需像素与事件回归。

## 10. 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0 | 2026-12-31 | 初稿：只读核对 TextArea/CodeEditor 滚动条 rect/更新入口、ControlBase 圆角绘制口径、ScrollBar 命中绘制、LayoutParser/Theme 圆角路径；设计逻辑坐标内缩公式（`R/scaleX`/`R/scaleY`，校正 CR 建议缩放口径）、TextArea/CodeEditor 竖横条内缩与零长度隐藏重算、圆角刷新入口、测试/像素/文档/截图/发布与验收对照；待独立文档检视与设计器/用户评审；未实施。 |
| v1.1 | 2026-12-31 | 吸收**第 1 轮独立文档检视**整改：删除新增公开 `TextArea::setCornerRadius` 方案（与“不改公开 API”冲突），改为 `setFloatProperty(kCornerRadius)` 即时刷新 + 私有缓存 `m_lastInsetX/Y`/`syncCornerScrollBarInsets()` 在 `update()/draw()` 兜底同步直接基类 `setCornerRadius`；测试访问定稿为 `TextAreaTestAccess`/`CodeEditorTestAccess` 测试友元（沿用 `EditBoxTestAccess` 模式）；校正行号引用（LayoutParser `3797-3798`、ThemeStyle `754`、TextArea flush `421-435`/refresh `1707-1709`、CodeEditor `ceFlushLayoutDirty` `1127-1148` 已调用 updateV/H `1145-1146`）、`design/CR20261224001_CodeEditor_Design.md`、`build_scripts/make_release.bat`；明确 NaN/负值按 base ternary clamp 0、非等比缩放断言；更新 §4.4/§5/§6/§8/§9/修订记录；待第 2 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.2 | 2026-12-31 | 吸收第 2 轮独立文档检视非阻塞整改：校正 `flushScaleLayout` 行号 `421-435`（`432-433` 调用 updateV/H）；§9 隐藏阈值定稿（长度<=0 或 thickness<=0 均隐藏并清偏移，无未决二选一）；§6.2 非等比缩放由“可选”改为必测；明确 `TextAreaTestAccess`（访问 TextArea 私有缓存/受保护滚动条成员，供 CodeEditor 访问经其代理）与 `CodeEditorTestAccess` 分工；待第 3 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.3 | 2026-12-31 | 吸收第 3 轮独立文档检视非阻塞整改：§4.4 第 1 条定稿 `syncCornerScrollBarInsets()` 统一在 `flushScaleLayout()`/`ceFlushLayoutDirty()` 之后、更新/绘制前调用（避免 flush 前后重复与旧字体期间刷新）；§9 第 5 条明确 `TextAreaTestAccess` 仅作 TextArea friend、`CodeEditorTestAccess` 仅作 CodeEditor friend 并委托前者访问基类私有缓存的静态函数；删除 §11 末尾过期“待第 2 轮…”占位行；待第 4 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.4 | 2026-12-31 | 吸收第 4 轮独立文档检视阻塞整改：§11 补记第 3 轮独立文档检视结论与整改（v1.3 同步位置/测试友元分工/删除过期占位行），消除版本/状态/记录不一致；待第 5 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.5 | 2026-12-31 | 记录**第 5 轮独立文档检视通过（无阻塞）**结论与状态同步；吸收非阻塞文字澄清（不改变技术方案）；可提交设计器与用户评审（CR20261230002 另需评审决策方案 A/B/C 与 D1-D6）；未实施。 |
| v1.6 | 2026-12-31 | 按设计器评审意见（`Temp/CR20261230001-004_31001_设计评审意见.md` 第五节/第八节/第九节）修订：①设计器评审通过（无阻塞；待确认项全部接受，口径/隐藏阈值/基底线/LayoutParser 属性通道/测试友元）；②CR30002 D4 纳入 TextArea/CodeEditor：新增 §4.6 合并契约，`getPtrProperty` 暴露 `scroll-bar`/`h-scroll-bar`（自然归属、稳定句柄）、受管回调/embedded 部件 `thickness`+颜色、主题 class `textarea-scrollbar`/`codeeditor-scrollbar`、默认 16；T/E `updateV/H` 使用 `sb=getEffectiveScrollbarThickness()` 并合并圆角流程；`setFloatProperty` 仅拦截 `kCornerRadius`；③移除 T/E 宿主 `scrollbar-thickness`（公开 `set/getScrollBarThickness`、属性、解析、schema/part-types、主题采集由 CR30002 v2.5 同批执行）；④测试/像素补 GetPtr/embedded/主题厚度 + 圆角 16/24/28 组合；⑤批次 PropertyNames 805；⑥头部/§4/§5/§6/§7/§8/§9/§11 同步；设计器快速确认复核通过（无阻塞）；待用户评审；未实施。 |

## 11. 独立文档检视记录

- **第 1 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（另若干非阻塞建议）；已整改并升 v1.1（见修订记录）：
  - 阻塞：新增 public `TextArea::setCornerRadius` 与“不改公开 API”验收冲突 → §4.4/§5/§6/§8/§9 改为 `setFloatProperty(kCornerRadius)` 即时刷新 + 私有缓存 `m_lastInsetX/Y`/`syncCornerScrollBarInsets()` 在 `update()/draw()` 兜底同步直接基类 `setCornerRadius`（不新增公开方法；头文件仅私有成员/测试友元）；测试访问定稿 `TextAreaTestAccess`/`CodeEditorTestAccess` 友元模式（沿用 `EditBoxTestAccess`）；
  - 非阻塞：校正行号（LayoutParser `3797-3798`、ThemeStyle `754`、TextArea flush `421-435`/refresh `1707-1709`、CodeEditor `ceFlushLayoutDirty` `1127-1148` 已调用 updateV/H `1145-1146`）；设计文档路径改 `design/CR20261224001_CodeEditor_Design.md`；明确 NaN/负值 clamp 0；`make_release.bat` 前补 `build_scripts/`；仍保持 v1.0 已记录的 `R/scale` 口径校正。
- **第 2 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **无阻塞**（非阻塞建议已整改并升 v1.2）：校正 `flushScaleLayout` 行号 `421-435`（`:432-433` 调用 updateV/H）同步至 §2/§4.4/修订；§9 隐藏阈值定稿（长度<=0 或 thickness<=0 均隐藏并清偏移，删除未决二选一）；§6.2 非等比缩放由“可选”改为必测；明确 `TextAreaTestAccess` 访问 TextArea 私有缓存/受保护滚动条成员、`CodeEditorTestAccess` 访问 CodeEditor 私有成员并经 `TextAreaTestAccess` 代理访问基类私有缓存的测试友元分工；（后续第 3 轮复核见下）。
- **第 3 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（全局过期占位行；本 CR 无阻塞，另非阻塞：§9 第 5 条 friend 自指、§4.4 第 1 条同步位置未定稿）；已整改并升 v1.3：删除过期占位行；定稿 `syncCornerScrollBarInsets()` 统一在 `flushScaleLayout()`/`ceFlushLayoutDirty()` 之后、更新/绘制前调用；明确 `TextAreaTestAccess` 仅作 TextArea friend、`CodeEditorTestAccess` 仅作 CodeEditor friend 并委托前者静态函数访问基类私有缓存；待第 4 轮全新独立只读文档检视确认；未实施。
- **第 4 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（阻塞 1 为本 CR §11 缺第 3 轮记录，版本 v1.3 与 §11 仅两轮记录矛盾；另一阻塞属 CR30004；本 CR 技术内容/行号/测试友元分工复核通过）；已整改并升 v1.4：§11 补记第 3 轮结论/整改内容与状态，修正第 2 轮记录结尾“待第 3 轮”表述；待第 5 轮全新独立只读文档检视确认；未实施。
- **第 5 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **通过（无阻塞）**；确认 §11 第 3/4 轮记录与版本/状态/requirements/history 一致，技术方案/行号/公开 API 约束复核通过；非阻塞文字（缓存/辅助声明改 `protected`、flush 后统一 sync 位置措辞）已在 v1.5 修订；可提交设计器与用户评审；未实施。
- **设计器评审（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md`）**：**通过（无阻塞；待确认项可接受）**；补充 CR30002 D4 纳入 TextArea/CodeEditor、与 CR31001 同批合并、移除宿主 `scrollbar-thickness`、新增 GetPtr/embedded 厚度+圆角组合测试；已修订为 v1.6（见修订记录/§4.6）；设计器快速确认复核通过（无阻塞）；待用户评审；未实施。
- **设计器评审后第 1 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无阻塞）**；未发现阻塞级事实/内部矛盾，D4 合并契约/移除旧宿主属性/圆角+厚度流程/待确认项接受均落实；非阻塞事实/笔误（主题 class 选择器 `scrollbar.codeeditor-scrollbar`→`scroll-bar.codeeditor-scrollbar`、`角落属性`→`圆角属性`）已在本轮同版本修正；待第 2 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 2 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无阻塞）**；设计器评审要求与第 1 轮修正均已核对通过，本 CR 无内容问题；待第 3 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 3 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无问题）**；设计器评审通过结论及 D4 同批合并契约（GetPtr/embedded/移除 T/E 宿主旧属性/圆角+有效厚度流程/测试与迁移说明）全部落实，无阻塞级事实错误或记录不一致；可提交设计器快速确认与用户评审；未实施。
- **设计器快速确认复核（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md` §十）**：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见，可提交用户评审后启动实施；本 CR 设计内容无变更；待用户评审；未实施。

## 实施与验证记录（2027-01-01）

- 用户批准实施；按 v1.6 与 CR20261230002 D4 合并完成：`TextArea`/`CodeEditor` 新增内部受管厚度双槽（显式/主题，默认 16，公开旧 `set/getScrollBarThickness` 移除）、`getEffectiveScrollbarThickness()`、`applyScrollbarThickness(v,fromTheme)`、`computeCornerInsets`（`R=min(cornerRadius*min(sx,sy), min(w*sx,h*sy)*0.5)`，`insetX=R/sx`、`insetY=R/sy`）、`syncCornerScrollBarInsets()` 与统一 `recomputeScrollBars`/`ceRecomputeScrollBars`；所有几何/可视性/范围/rect 由 `sb` 与圆角内缩统一计算（TextArea 竖条上下内缩、横条左右内缩；CodeEditor 以 margin/gutter 为基线再 max/min 内缩），长度≤0 单调隐藏并清零偏移，`setRect` + `setThickness(sb)`；`setFloatProperty` 仅拦截 `kCornerRadius` 立即刷新（负值/0/NaN 按基类 clamp 0），`LayoutParser::parseCommonProperties` corner-radius 走 `setFloatProperty`；`update()/draw()`（含 `ceFlushLayoutDirty` 后）调用 `syncCornerScrollBarInsets()` 兜底直接基类 `setCornerRadius`；`getPtrProperty` 暴露 `scroll-bar`/`h-scroll-bar`（CodeEditor 继承），`test` 友元 `TextAreaTestAccess`/`CodeEditorTestAccess`；移除 T/E 旧宿主 `scrollbar-thickness` 属性通道/公开方法/解析/schema/part-types/主题采集（同 CR30002）。
- 测试：新增 `test/test_cr_editor_corner_scrollbar.cpp`（54/54：TextArea 220×120/radius28、CodeEditor 220×120/radius24 几何 rect、corner-radius 0 基线、直接 `setCornerRadius(24)` 延迟同步、负值/NaN clamp、极端 radius=100 隐藏且 rect 非负/scrollY=0、GetPtr thickness 8 + 圆角组合、显式厚度主题保持、文本区域四角像素角区无红/竖条内侧红/横条内侧红、非等比缩放 x1.5/y1.0 insetX=16/insetY=24、主题 border-radius 16 刷新）；既有 `test_cr_code_editor`、`test_cr_textarea_cursor_newline`、`test_cr_edit_undo_redo` 等回归通过。
- 文档/截图：`docs/controls/textarea.html`/`code-editor.html` 说明圆角内缩/隐藏规则/GetPtr/embedded 迁移；`editor-corner-scrollbar.png` 实际引擎截图与 `layouts/cr_editor_corner_scrollbar.json` 入库；`docs/assets/controls/layouts/code-editor-*.json` 同步。
- 验证：SDL3 Debug 全量回归 105 OK / 0 FAILED；tools ctest Debug/Release 84/84；三后端 Release 发布 + 子模块同步；headers PASS 805；DLL md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
- 独立代码检视：第 1 轮（2027-01-01，全新独立只读会话）结论 **通过（无阻塞）**，提出非阻塞项 F1–F7；本 CR 相关整改：
  - F1 共享严格颜色解析/校验（含 `LayoutParser`）；F5 `test_cr_editor_corner_scrollbar` 增至 54/54（新增横向条内侧像素与四角无 track/thumb 越角覆盖，横条显式红色夹具）；F6 内部设计文档/实施记录计数订正。
  - F1 严格颜色解析/校验统一：`SColor::fromHex` 3 位 `#RGB` 改逐位双写；`EmbeddedConfig`/`ThemeStyle` 颜色值与 `LayoutParser` `box-shadow`/`parseColor` 统一走 `StrictColor`（拒绝 `#RGBA`/非法分量）；`LayoutValidator`/`ComponentValidation` 颜色对象校验 `r/g/b`/可选 `a` 为 0..255 整数并拒绝越界。
  - F5/F6 测试与文档：测试计数/覆盖、README/设计实施记录与手册/schema 描述已按实际覆盖订正（`numericupdown.html` 箭头 3+4 键、schema `#RGB`、内部设计文档实施同步说明）；validator 负例夹具补充 `#RGBA` 与对象 `a` 类型/越界。
  - F7 残余：ComboBox 重建保留滚动偏移已修；TreeView `scaleX` 横条占位既有问题、UIContext 过期弱引用清理、LayoutParser warning 按次去重登记为后续低优先级，不在本批改动范围。
  - 修复后复测：`test_cr_editor_corner_scrollbar` 54/54；tools ctest Debug/Release 84/84；SDL3 Debug 全量回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）；`make_release` 重建三后端并同步 `release/`/子模块，headers PASS 805，release/子模块 `UICornerstone.dll` md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
  - 独立代码检视第 2 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；核验 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）均符合事实；非阻塞建议 4 项已处置：requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>`（Release 重建并重同步验证）、`make_release` 既有批处理回显噪声记录。
  - 独立代码检视第 3 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留。
- 设计器代码检视整改记录（2027-01-01）：
  - 设计器检视确认本 CR 通过（圆角内缩、受管厚度、GetPtr、刷新入口、54/54 测试均通过）；无源码变更。
  - 设计器代码检视（2027-01-01，`D:/GitSpace/CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 **1 项阻塞（CR20261230002 B1）**，其余 CR 通过；非阻塞建议若干。共性处置：
    - ThemeStyle `applySubtree` 保存/恢复 `m_cssFontName/m_cssFontSize/m_cssTextNormal` 增加 try/catch 异常安全恢复（`src/ThemeStyle.cpp`）；
    - 全量 Debug 回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`），tools ctest Debug/Release 84/84；`make_release` 重建三后端并同步 `release/`/设计器子模块，最终哈希 `UICornerstone.dll` `cef1629f1103ba507aa7b43dd38c1463`（UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`），headers 805 PASS；
  - 独立代码检视第 4 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；确认 B1 修复与 6 组滚轮回归断言有效（旧实现会失败）、非阻塞处置落实、测试计数 77/77 与 38/38、release 哈希/同步/headers/docs 一致；2 项非阻塞文档事实/措辞建议已修正：ListView 行子控件措辞精确化（越出数据视口或与滚动条带相交整体隐藏、对滚动条带非裁剪、跨表头边界由数据区裁剪显示）与 CR30002 非阻塞编号 `#4 ComboBox`；同步 `release/docs` 与设计器 submodule docs（199 文件零差异）。
  - 设计器交付复检/集成复验（2027-01-01，设计器 Temp 清单记录）：**通过（无阻塞）**；TextArea/CodeEditor 圆角内缩与 8px GetPtr 生效，移除 corner-radius 临时规避，`probe_textarea_corner.py` PASS；设计器同步新交付物后 Debug/Release 重建零警告，auto=2 **1736/0**、auto=1/auto=3 通过，发布包重打包通过（exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`）；设计器项 closed。
  - 独立代码检视第 5 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、`docs/`/`release/docs/`（199 文件）与 `release/`/设计器 submodule（除边界 3 项外 306 文件）零差异、`docs/schema`/`release/tools/schema` 一致、headers 805 PASS、最终 Release 哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 测试表全角括号顺手补齐。
  - 状态：引擎项 closed（实施/验证/文档/schema/发布/子模块同步、设计器 B1 修复与第 1~5 轮独立代码检视闭环；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过）；设计器项 closed，引擎项 closed。
