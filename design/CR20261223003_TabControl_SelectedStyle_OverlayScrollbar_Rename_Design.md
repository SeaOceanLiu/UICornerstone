# CR20261223003 设计：TabControl 去选中指示条、内缘悬浮滚动条与 `tab-scrollbar-thumb-color` 硬改名

> 状态：**已实施（2026-12-23 设计 v1.0 经设计器复核通过后引擎实施/自检与发布同步完成；设计器 2026-12-23 联调 closed；引擎项 closed / 设计器项 closed）**
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261223003（设计器 closed / 引擎 closed）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261223003（引擎分析记录）
> 类型：requirement（TabControl 选中视觉、悬浮滚动条几何/显隐、颜色键硬改名）
> 关联：`design/CR20261223001_TabControl_TrailingControl_Design.md`（本 CR 在其溢出滚动/尾部槽实现基础上调整选中绘制、滚动条位置/显隐与颜色键；CR23001 其余规则保持不变）、`design/P089_090_091_Design.md`、`design/P092_TabJsonColors_Design.md`、`docs/controls/tabcontrol.html`
> 约束/交付：设计器评审通过（`D:/GitSpace/CornerstoneDesigner/Temp/CR20261223003_设计器评审意见.md`，通过无阻塞项）后完成实施、测试、文档/截图与发布同步；设计器 `.csd` 迁移脚本由设计器侧执行，引擎运行时不保留旧键兼容/清理逻辑。

## 1. 问题与现状

当前 CR20261223001 实现（已交付并由设计器联调）：

- `TabControl::drawTabBar()`（`src/TabControl.cpp:522-592`）在选中页签绘制 3 逻辑 px 的选中指示条（常量 `kIndicatorH=3.0f`，颜色 `m_indicatorColor` / `tab-indicator-color` 默认 `#007ACC`）：
  - Top 页签条下缘、Bottom 上缘、Left 右缘、Right 左缘；
  - 实际观感偏外侧装饰线，且与新滚动条争夺页签内缘空间。
- CR23001 溢出滚动条（`src/TabControl.cpp:349-390`、`594-612`）位于**外侧边** padding 内（Top 上缘 / Bottom 下缘 / Left 左缘 / Right 右缘），5 逻辑 px 厚，溢出时常驻显示；轨道用 `tab-hover-background`，滑块用 `tab-indicator-color`。
- 当前默认暗色配色：`tab-background #25252A`、`tab-hover-background #3C3C46`、`tab-selected-background #2D2D34`；悬停背景比选中背景更亮，去指示条后选中态将被悬停态压过。
- `tab-indicator-color` / `PropertyNames::kTabIndicatorColor` 已贯穿 `include/PropertyNames.h`、`include/TabControl.h`、`src/TabControl.cpp`、`src/LayoutParser.cpp`、schema、validator、`layouts/all_controls.json`、docs/手册/截图布局、测试；语义已与“滚动条滑块色”不符。
- 用户已确认新视觉口径（CR20261223003）：去掉选中指示条、用选中背景 + `selected-text` 区分；滚动条移到页签条内缘并默认隐藏/悬浮显示；命中带宽仍为 5 逻辑 px；`tab-indicator-color` 硬改名 `tab-scrollbar-thumb-color`，旧键全链删除、不留别名；旧 `.csd` 由设计器侧一次性脚本清理，运行时不兼容。

## 2. 目标与非目标

**目标**

1. **取消选中指示条**：删除 `kIndicatorH` 及四方向指示条绘制；选中态只由 `tab-selected-background` + `selected-text` 区分；选中页签底色覆盖完整页签矩形，不再有 3px 强调条。
2. **校准选中/常态/悬停配色**：给出并实现暗色默认梯度（常态最暗 < 悬停略亮 < 选中权重最高）与亮色主题参考梯度；三态背景像素必须明确不同，选中页签文字使用 `selected-text`；悬停未选中页签绝不能看起来比选中页签更像选中。
3. **内缘 5px 悬浮滚动条**：溢出时滚动条贴内容侧内缘（Top 下缘 / Bottom 上缘 / Left 右缘 / Right 左缘）；厚 5 逻辑 px，沿轴仍从 `padding` 到 `length-padding`；不占布局空间、不遮挡标题/leading/trailing 槽（保留约 3 逻辑 px 间隙）；轨道 `tab-hover-background`、滑块 `tab-scrollbar-thumb-color`。
4. **默认隐藏 + 确定性的悬浮显隐**：整个页签条 hover 显示/离开隐藏；滚轮在页签条内滚动时也进入显示；拖动滑块期间即使指针移出页签条/控件保持显示；松开/取消后按指针位置/状态恢复隐藏；首版不引入定时器/淡入淡出。
5. **命中/交互不变**：隐藏只影响绘制，不改变 5 逻辑 px 命中带和命中优先级；拖动、轨道一页翻页、滚轮 48 逻辑 px/格（scrollY 优先）、溢出消费/无溢出透传、不切页/不置 pressed/不改焦点、ensure-visible、`TabGetItemRect` 语义、槽/tail 行为全部沿用 CR20261223001。
6. **颜色键硬改名**：`tab-indicator-color` → `tab-scrollbar-thumb-color`；`PropertyNames::kTabIndicatorColor` 删除，新增 `kTabScrollbarThumbColor`；schema/validator/LayoutParser/属性默认/文档/布局/测试/release/submodule 全链同步；不保留任何别名/兼容解析/运行时清理；旧键在 strict schema 与属性 API 明确失败。
7. **验证与文档**：专项像素/交互/四方向/缩放/主题/三后端/旧键负例测试，用户手册/属性速查/schema 注释/截图刷新与发布同步。

**非目标**

- 不新增除 `tab-scrollbar-thumb-color` 外的颜色/属性键，不新增滚动条颜色、圆角/胶囊配置、透明度或动画键；不增加滚动条显隐延迟/淡入淡出定时器（后续另议）。
- 不改变页签自然宽度、auto-width、无省略号、无最大宽、无换行；不改变滚动偏移 `m_tabScroll`/clamp/ensure-visible/尾槽/裁剪/Tooltip 求交逻辑。
- 不改变滚动条事件优先级与交互：拖动/轨道按一页视口步进/滚轮 48 逻辑 px 逻辑保持不变；命中带宽仍为 5 逻辑 px，**不**扩大到 10~12px。
- 不改变 `m_hoveredTab` 语义（仍是页签悬停索引，-1 表示空白/滚动条带/视口外），不把滚动条显隐状态暴露为新属性/新 C ABI/Binding API。
- 不实现页签选中边框/阴影/圆角/连接线等新视觉；选中态仅用背景 + `selected-text`。
- 不在引擎运行时兼容/迁移 `tab-indicator-color` 或旧 `.csd`；旧 `.csd` 清理由设计器一次性脚本负责（设计器已有 `Temp/migrate_remove_tab_indicator.py`）。
- 不改其它槽控件/主题系统框架/其它控件；不改 `selected-text` 属性名/语义。

## 3. 方案

### 3.1 取消选中指示条与配色梯度

**绘制变更**

- 删除 `static constexpr float kIndicatorH` 及 `TabControl::drawTabBar()` 中的 `if (sel)` 指示条绘制块（四方向全部删除）。
- 页签底色规则保持：`selected → m_selTabColor`；非选中且 hovered → `m_hoverTabColor`；否则 `m_normTabColor`；选中文字仍用 `m_selectedTextColor`（`selected-text`），非选中用 `m_textColor` 四态。
- 选中页签若同时 hover（`m_hoveredTab == m_currentIndex`）：**选中态优先**（选中背景 + `selected-text`），不让 hover 覆盖选中视觉。
- `tabRect`、槽位置、内容区、文字/槽布局均不变；选中页签不再绘制 3px 强调条，像素上不应出现旧指示条色带。

**引擎内置暗色默认配色（代码常量 + schema x-default + 文档默认表）**

| 键 | 旧默认 | 新默认 | 说明 |
|---|---|---|---|
| `tab-background` | `#25252A` (37,37,42) | `#25252A` 不变 | 常态最暗 |
| `tab-hover-background` | `#3C3C46` (60,60,70) | **`#2F3038`** (47,48,56) | 悬停略亮于常态、低于选中；同时作为滚动条轨道色 |
| `tab-selected-background` | `#2D2D34` (45,45,52) | **`#3D4050`** (61,64,80) | 三者中亮度最高且带冷蓝灰偏移，选中权重最高 |
| `selected-text` | `#EBEBEB` (235,235,235) | `#EBEBEB` 不变 | 选中页签文字色，高于常态文字 |
| `tab-content-background` | `#323238` (50,50,56) | `#323238` 不变 | 内容区底色 |
| `tab-scrollbar-thumb-color` | 旧 `tab-indicator-color #007ACC` | `#007ACC` (0,122,204) | 重命名后继承旧默认值，仅用于滑块；轨道仍用 `tab-hover-background` |

- 暗色梯度：`luminance(normal #25252A) < luminance(hover #2F3038) < luminance(selected #3D4050)`；常态最暗、悬停略亮、选中最高；选中文字 `#EBEBEB` 明显亮于常态文字 `#B4B4B9`。
- 悬停与选中：选中背景 `#3D4050` 比悬停 `#2F3038` 更亮且偏冷蓝，叠加 `selected-text #EBEBEB`，悬停未选中不会比选中更像选中。

**亮色主题参考梯度（文档/主题/设计器校准用；引擎不内置亮色自动切换）**

| 键 | 亮色参考值 | 说明 |
|---|---|---|
| `tab-background` | `#E8ECF2` (232,236,242) | 常态浅灰 |
| `tab-hover-background` | `#D6DDE7` (214,221,231) | 悬停略暗于常态 |
| `tab-selected-background` | `#1677FF` (22,119,255) | 强调蓝，最高视觉权重；与浅灰悬停有明显色相变化（满足“若悬停比选中更亮，选中需有强色相/白字”规则） |
| `selected-text` | `#FFFFFF` | 高对比白字 |
| 常态文字（`colors.text`） | `#475569` | 非选中常态辅助字色建议 |
| `tab-content-background` | `#FFFFFF` | 内容区 |
| `tab-scrollbar-thumb-color` | `#007ACC` | 滑块强调色 |

- 引擎默认仍是暗色基线（保持既有默认场景）；亮色参考值由主题/设计器 `workspaceTabs` 等显式配置，不新增“自动亮/暗判断”逻辑。设计器 `layouts/designer_theme.json` 目前把 `tab-hover-background` 与 `tab-selected-background` 都映射到 `var(--ds-panel-alt)`，违背“悬停 ≠ 选中”；设计器联调时需拆成不同变量/颜色（如悬停 `--ds-panel-alt`、选中更强强调/蓝灰变量），并更新 `auto=2` 基线。
- 切换主题/显式配置 `tab-*` 色值后，三态背景与 `selected-text` 即时生效（沿用现有 `setColorProperty/getColorProperty`，无新逻辑）。

### 3.2 内缘滚动条几何（不占布局）

继续使用具名常量：

- `kTabScrollBarThickness = 5.0f`（逻辑 px，四方向统一）
- `kTabScrollBarMinThumb = 24.0f`
- `kTabScrollWheelStep = 48.0f`
- 删除 `kIndicatorH`；`m_indicatorColor` 重命名 `m_scrollbarThumbColor`。

定义（局部逻辑坐标；`pad = m_padding = 8`，`bar = m_tabBarRect`；`trackLen` 沿滚动轴）：

| 方向 | 内缘位置 | 轨道 `trackRect` | 命中带 `bandRect`（始终 5px 厚） |
|---|---|---|---|
| Top | 页签条下缘（贴下方内容区） | `(bar.left+pad, bar.top+bar.height-5, bar.width-2*pad, 5)` | `(bar.left, bar.top+bar.height-5, bar.width, 5)` |
| Bottom | 页签条上缘（贴上方内容区） | `(bar.left+pad, bar.top, bar.width-2*pad, 5)` | `(bar.left, bar.top, bar.width, 5)` |
| Left | 页签条右缘（贴右侧内容区） | `(bar.left+bar.width-5, bar.top+pad, 5, bar.height-2*pad)` | `(bar.left+bar.width-5, bar.top, 5, bar.height)` |
| Right | 页签条左缘（贴左侧内容区） | `(bar.left, bar.top+pad, 5, bar.height-2*pad)` | `(bar.left, bar.top, 5, bar.height)` |

- 滑块长度/最小长度与位置公式完全沿用 CR20261223001：`thumbLen = clamp(trackLen * viewportLen / contentExtent, min(24, trackLen), trackLen)`；`thumbPos = m_tabScroll / m_maxTabScroll * (trackLen - thumbLen)`；横排滑块 `(track.left+thumbPos, track.top, thumbLen, 5)`，竖排 `(track.left, track.top+thumbPos, 5, thumbLen)`。
- 材质/形状：轨道与滑块均使用**直角矩形**（与现有绘制一致，像素确定性最好、三后端无抗锯齿差异）；轨道宽/高=5，滑块同厚；可在后续版本再评估胶囊圆角，本 CR 不新增圆角/胶囊配置。
- 不占布局：`m_tabBarRect`、`m_contentRect`、`tabRect`、槽 rect、`m_maxTabScroll`、`m_tabScroll` 全部不因滚动条位置/显隐变化；滚动条仅在 bar 屏幕裁剪矩形内绘制。
- 不遮挡标题/槽：`pad=8`，`thickness=5`，内缘与最近的槽/标题内容边界留约 `8-5=3` 逻辑 px；槽 rect/垂直居中公式、标题起点/右界/Tooltip 可用宽均沿用 CR20261223001（`trailing` 已扣除，Tooltip候选裁剪到 bar 视口）。
- 极端小尺寸：`trackLen <= 0` 时无 track/band/thumb 绘制与命中（`hasScrollBar()` 维持 `m_maxTabScroll>0 && trackRect 非空` 语义），滚轮/ensure-visible/程序化滚动仍可用（与 CR23001 一致）。
- 缩放：所有 rect 存逻辑坐标；绘制/命中统一经 `sx/sy` 映射。`scale=2` 时内缘条视觉厚度为 `5*scale` 屏幕 px，但逻辑命中带始终为 **5 逻辑 px**，不随缩放/不按屏幕像素扩大到 10~12。

### 3.3 显隐状态模型（默认隐藏 + 悬浮/滚轮/拖动）

**状态字段**

- `bool m_tabBarHovered = false;`：指针当前是否位于页签条视口 `m_tabBarRect` 内（整条页签区域，含页签/槽/padding/滚动条带/空白条区；不含内容区）。
- `bool m_scrollDragging = false;`、`float m_scrollDragOffset = 0.0f;`：沿用 CR23001。
- `bool m_scrollThumbHovered` 仅作为内部 hover 追踪可删除或保留但**不影响显隐/颜色**（本设计建议移除，减少无效状态；不再有 thumb hover 变色规则）。
- 可见判定（唯一绘制门控）：
  ```
  isScrollBarVisible() = hasScrollBar() && (m_tabBarHovered || m_scrollDragging)
  ```
  `drawScrollBar()` 首行按该谓词早退；`hasScrollBar()` 与命中带判定**不依赖可见性**。

**状态转移（事件驱动，确定性、无定时器）**

| 情形 | `m_tabBarHovered` | `m_scrollDragging` | 结果 |
|---|---|---|---|
| 初始/无指针事件 | false | false | 滚动条隐藏（即使溢出） |
| `MouseMove`（含拖动中）坐标在 `m_tabBarRect` 内 | true | 不变 | 显示（非溢出仍隐藏）；正常页签 hover 计算照旧 |
| `MouseMove` 坐标在 bar 外（内容区/控件外） | false | 不变 | 未拖动立即隐藏；拖动中继续显示 |
| `MouseWheel` 坐标在 bar 内且溢出 | true | false | 滚动条显示（即便之前无 MouseMove），按 48px 滚动并消费；无溢出不消费但 hover 状态可更新（不绘制） |
| `MouseDown` 坐标在 bar 内/内缘带（含隐藏时） | true | 命中 thumb→true；命中 track 否则 false | 显示；命中带/轨道/滑块优先级与 CR23001 相同 |
| 拖动 `MouseMove` 移出 bar/控件 | false（按坐标更新） | true | 保持显示，滑块按捕获坐标 clamp |
| 拖动 `MouseUp` 在 bar 内 | true（按下/移动更新） | false | 仍由 hover 显示；若释放点不在 bar 则隐藏 |
| 拖动 `MouseUp` 在 bar 外 | false | false | 立即隐藏并结束拖动 |
| 拖动中取消（`FocusLost`/窗口失焦/隐藏/禁用/`relayout`/溢出消失/清空页签） | false | false | 立即隐藏并复位捕获/拖动（沿用 CR23001 `cancelScrollDrag`，扩展为同时清 bar hover） |
| `MouseLeave` 事件 / `ControlImpl::onMouseLeave`（指针离开控件/窗口） | false | 不变（拖动保持） | 隐藏并清 `m_hoveredTab`；拖动中仍继续显示，松开后再按位置判定 |
| 禁用/隐藏/溢出消失/清空页签 | false | false | 隐藏；恢复后需新的 hover/拖动事件显示 |

- **悬浮理解确认点**：采用“整个页签条 `m_tabBarRect` hover 即显示、离开页签条立即隐藏；无 600~800ms 驻留/无淡入淡出”的方案（与设计器当前理解一致）。滚轮只在页签条内生效，因此滚轮事件同时将 `m_tabBarHovered=true`；不额外引入跨事件持久“滚轮显示”标志/定时器。
- **隐藏仍可命中**：滚动条隐藏时 `scrollBarBandRect()` 仍参与命中（厚度 5 逻辑 px），命中优先级不变；指针进入内缘带仍按 band 优先于槽/页签处理（隐藏绘制不改变点击/滚轮/拖动行为）。内缘带与 tabRect 重叠 5px 属于预期口径（“命中带/优先级不变”），需在文档明确。
- **悬停/选中/拖动互不串扰**：显示滚动条不改变 `m_hoveredTab`/选中页签/焦点/按下态；滚动条带内 MouseMove 继续置 `m_hoveredTab=-1`；拖动/滚轮/轨道事件继续不切页、不置 pressed、不改焦点。
- `TabControl::update()` 仍在 `ControlImpl::update()` 检测离开控件时触发 `onMouseLeave`；`TabControl` override `onMouseLeave` 清 hover 状态并调用基类；`EventType::MouseLeave` 在 `handleEvent` 同样清 hover（拖动保持）。
- 页面/内容区域悬停不显示滚动条；指针在 bar 内任何位置（含 padding/空白区/槽/页签/带）均显示，离开 bar 到内容区即隐藏（下一次 MouseMove 或 MouseLeave）。

### 3.4 命中与交互（保持不变）

- 事件顺序保持不变：1) 进行中的滑块拖动（`MouseMove`/`MouseUp` 捕获，移出 bar/控件持续）；2) 页签条内 `MouseWheel` 且 `m_maxTabScroll>0`（scrollY 优先、48 逻辑 px、溢出消费/无溢出透传）；3) 内缘滚动条带命中（Thumb 拖动、Track 按一个视口长度步进翻页、其余带内消费；不切页/不置 pressed/不改焦点）；4) 槽命中（leading 优先于 trailing、单事件单派发、裁剪到 bar 视口）；5) 页签命中（视觉 `tabRect` + bar 裁剪 + 排除滚动条带）；6) 键盘/基类透传。
- 内缘带与页签重叠处按滚动条带优先；带外 1px 即回落页签/槽命中（用于测试 5px 边界）。
- `m_hoveredTab` 更新：MouseMove 在 bar 内按 `hitTestTab`（滚动条带/视口外返回 -1）；滚动条带内显式清 -1；鼠标离开 bar/控件清 -1。
- ensure-visible、点击/键盘/程序化/增删/改标题/重排/resize/字号/槽变化恢复、`TabGetItemRect` 视觉局部矩形、滚动偏移 clamp、`m_tabScroll` 重入守卫全部沿用 CR20261223001；`relayout` 仅清除拖动/hover 状态，不改变滚动偏移/几何布局。

### 3.5 颜色键硬改名（`tab-indicator-color` → `tab-scrollbar-thumb-color`）

- `include/PropertyNames.h`：删除 `kTabIndicatorColor`；新增
  ```cpp
  PROP_CONSTEXPR const char* kTabScrollbarThumbColor = "tab-scrollbar-thumb-color";
  ```
- `include/TabControl.h` / `src/TabControl.cpp`：
  - 常量 `kIndicatorColor` 删除/更名 `kScrollbarThumbColor`（值仍 `SColor(0,122,204)`）；
  - 成员 `m_indicatorColor` 更名 `m_scrollbarThumbColor`（构造初始化）；
  - `setColorProperty/getColorProperty` 仅匹配 `PropertyNames::kTabScrollbarThumbColor`；
  - `drawScrollBar()` 滑块使用 `m_scrollbarThumbColor`；轨道仍 `m_hoverTabColor`；
  - 删除 `kIndicatorH` 与选中指示条绘制。
- `src/LayoutParser.cpp`：`parseTabControl` 的 `kTabColorKeys[]` 将 `kTabIndicatorColor` 替换为 `kTabScrollbarThumbColor`；旧键不进入任何 key 列表、无 warning 特判/别名。
- `docs/schema/declarative-ui.schema.json`：`$defs/tab-control.properties` 删除 `tab-indicator-color`，新增 `tab-scrollbar-thumb-color`（`$ref: #/$defs/color`，`x-default: "#007ACCFF"`，描述滚动条滑块色）；`additionalProperties: false` 保持，旧键在 strict 下报未知属性。
- `tools/LayoutValidator.cpp` / ctest：新增负例 `tools/tests/bad_tab_indicator_legacy_key.json`（含 `"tab-indicator-color": "#007ACC"`，strict 必须失败）；新增/更新正例（如 `layouts/cr_tab_trailing.json` 使用新键、`layouts/all_controls.json` 改新键）；注册到 `tools/CMakeLists.txt` 的 `BAD_LAYOUTS`。旧键已不在 `PropertyNames.h`，validator 会作为全局未知键/控件未知键报错；新键 schema 自检通过。
- 无别名：`UICornerstone_SetColor(inst, tab, "tab-indicator-color", ...)` / `GetColor` 返回 `0`；`setColorProperty("tab-indicator-color")` 返回 `0`；主题 CSS 中旧键作为未知属性不生效；新键走通用 `SetColor/GetColor` 与主题覆盖（无需新增 C ABI/Binding 函数）。
- 布局/示例/文档全链更新：
  - `layouts/all_controls.json`、`layouts/cr_tab_trailing.json`（新增新键示例）、`docs/assets/controls/layouts/tabcontrol-*.json` 中旧键删除/新键替换、文档中默认值表/示例更新。
  - `docs/controls/tabcontrol.html`（属性表/JSON 示例/滚动条章节/截图/无选中指示条说明/新配色表）、`docs/appendix/properties.html`、`docs/appendix/declarative-syntax.html`、`docs/appendix/capi.html`、`docs/appendix/binding.html`、`docs/appendix/debugging.html`（如提及）、`README.md`、`design/API_Mapping_Table.md`。
  - 活跃文档/布局/schema/测试/release/submodule 中不再存在有效旧键；历史 `requirements/` 与历史修订记录中作为“已废弃旧键”的引文保留追溯说明（不再作为属性文档/示例出现）。实现时将清理 `design/P089_090_091_Design.md`、`design/P092_TabJsonColors_Design.md`、`design/CR20261102001_CssLikeTheme_Design.md`、`design/CR20261223001_TabControl_TrailingControl_Design.md` 等活跃参考中的旧键或标注由本 CR 替换。
- 旧 `.csd` 迁移：引擎不提供运行时兼容、警告特判、自动删除或别名；设计器已完成一次性脚本 `Temp/migrate_remove_tab_indicator.py`（递归删除 `.csd`/派生布局中的旧键、保留 BOM/CRLF/缩进、原子写回）。设计器联调时清理旧工程与 `layouts/main_layout.json`/主题中的旧键；新键写回后历史文件只使用新键或默认色。
- 旧 DLL/头文件：硬改名属于源码/交付同步变更；使用旧头 `PropertyNames::kTabIndicatorColor` 的 C++ 源码编译失败（预期）；C API 以字符串传旧键返回 0（无 crash）；release/binding 头、tools/schema、submodule 同步后新头/新 DLL 一致，版本锁步。

### 3.6 截图、文档与发布同步

- 用户手册截图（实际引擎渲染、统一 720×340 或既有 720×420 规格；布局可复现并同步保存）：
  - 更新 `tabcontrol-overview.png`（选中页签无指示条、新默认梯度）；
  - 更新 `tabcontrol-slot.png`（若现有图含旧指示条/旧键，需补/更新对应布局 JSON）；
  - 更新 `tabcontrol-trailing.png`（无指示条、trailing 槽、新配色，滚动条不显示或示例隐藏状态）；
  - 更新 `tabcontrol-overflow.png`（内缘滚动条在 hover 注入下显示：Top 水平条贴下缘、Left 垂直条贴右缘）；
  - 新增 `tabcontrol-colors-scrollbar.png`（可选但建议：normal/hover/selected 三态对比 + 滚动条隐藏/悬浮显示对比，含亮/暗参考色例）。
- `testing_scripts/manual_shots.cpp`：新增可选探针元数据（如 `_mouseMove: {x,y}` 或 `_pointerHover`）在渲染前经 `UICornerstone_PushUIEvent` 派发 `UI_EVENT_MOUSE_MOVE` 并 `ProcessEvents`，用于截图捕获 TabControl 页签条 hover 态；保持现有 `_hover`（Tooltip Debug 鼠标坐标）语义不变，避免影响既有 Tooltip 截图；`docs/assets/controls/README.md` 记录新元数据与布局。
- 文档需明确：选中仅靠背景+`selected-text`；隐藏滚动条仍占 5px 命中带优先于页签/槽；内缘位置与 3px 间隙；默认/亮暗配色表；旧键硬删除与一次性迁移边界。
- 发布同步：`release/` 构建、`docs`/schema/PropertyNames/binding 头更新并 `/MIR` 同步 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/`（保留 LICENSE/README/.git）；`check_release_headers.py --submodule-root` 通过；设计器侧另行更新属性面板/主题/一次性 `.csd` 迁移。

## 4. 测试与验收计划

新增/更新测试（SDL3 Debug 先行，再 SFML/raylib 与 Release probe）：

1. **选中指示条移除/像素**：
   - 无溢出/有溢出、四方向下选中页签不再出现旧 3px 指示条像素（在旧 Top 底边/Bottom 顶边/Left 右边/Right 左边 3px 区域读取像素 = 选中背景色，不是 thumb/indicator 色）；
   - `selected-text` 像素/属性生效，选中文字色与常态不同；
   - `selected` 页签 hovered 时仍用选中背景/文字（不被 hover 覆盖）。
2. **三态配色梯度（默认/显式/主题）**：
   - 默认暗色常量与 schema x-default 校验：`#25252A` / `#2F3038` / `#3D4050` / `selected-text #EBEBEB` / `tab-scrollbar-thumb-color #007ACC`；
   - 像素读取 normal / hover（MouseMove）/ selected 页签背景三者严格不同（精确 RGB），且暗色亮度关系 normal < hover < selected；
   - 亮色参考配色在显式 `tab-*` + `selected-text` 配置下三态像素不同、selected 为强色相蓝+白字（选中权重最高，不弱于 hover）；
   - 运行期/主题切换新键与三态色后重绘立即生效；`tab-hover-background` 同时驱动悬停页签背景与滚动条轨道。
3. **悬浮滚动条默认隐藏/显隐状态机**：
   - 溢出初始帧（无 hover）不绘制 track/thumb（像素无相应颜色）；非溢出即便 hover/滚轮也不绘制；
   - MouseMove 进入 bar 任意位置（页签/空白/padding/内缘带）→ 显示；移到内容区（bar 外）→ 隐藏；离开控件/`MouseLeave`/`onMouseLeave` → 隐藏；
   - MouseWheel 在 bar 内（先无 MouseMove 直接注入）→ 显示、滚动 48px、溢出消费且不切页/不置 pressed/不改焦点；移出 bar 后隐藏；
   - 按下滑块（即使此前隐藏）→ 拖动中显示；移出 bar/控件继续显示且滑块跟手 clamp；MouseUp 在 bar 外→隐藏；MouseUp 在 bar 内→仍由 hover 显示；拖动取消（FocusLost/窗口失焦/隐藏/禁用/relayout/溢出消失）→ 隐藏且 capture/状态复位；
   - `m_hoveredTab` 在带内/离开 bar 正确为 -1/不残留；显示/隐藏不影响点击/拖动/滚轮语义。
4. **内缘几何/裁剪/命中/缩放（四方向）**：
   - Top track/band 位于 `bar.bottom-5..bar.bottom`、Bottom 位于 `bar.top..bar.top+5`、Left 位于 `bar.right-5..bar.right`、Right 位于 `bar.left..bar.left+5`；沿轴从 `padding` 到 `length-padding`；thumb 最小 24、clamp 与位置公式正确；与槽/标题间隙 ≥3 逻辑 px，不遮挡 leading/trailing/关闭按钮；
   - 隐藏状态内缘带仍按 5px 命中：带内点击/拖动/轨道翻页/滚轮优先于槽/页签，带外 1px 回落页签/槽；不扩大至 10~12px；
   - 裁剪到 bar 视口；scale=2（及非等比/槽 ownScale）下逻辑厚度/命中仍 5 逻辑 px、屏幕厚度随 scale；无溢出无 track/thumb 绘制；
   - 原有拖动/轨道翻页/滚轮 X/Y/ensure-visible/槽/trailing/生命周期断言全部回归（更新测试坐标与颜色键）。
5. **颜色键硬改名/严格校验**：
   - C++ `setColorProperty/getColorProperty("tab-scrollbar-thumb-color")` 与 C ABI `UICornerstone_SetColor/GetColor` 新键读写成功（新键默认 `#007ACC`）；旧键 `"tab-indicator-color"` 两者均返回 `0`/不改变值；`PropertyNames::kTabIndicatorColor` 编译期已删除、`kTabScrollbarThumbColor` 存在；
   - JSON：新键解析生效（`tab-scrollbar-thumb-color`），旧键不生效（不兼容、不清理）；`layouts/all_controls.json`/docs 布局 strict 正例 PASS；`tools/tests/bad_tab_indicator_legacy_key.json` strict 必须报未知属性 FAIL（validator ctest 68→**69**）；
   - 主题：新键通过主题/运行期 SetColor 覆盖滑块色，旧键主题声明不生效；`release/binding` 头/`check_release_headers.py` 同步（常量数 788→788，键集合替换）。
6. **三后端/文档/截图/回归**：
   - SDL3 / SFML / raylib 新专项与更新后的 `test_cr_tab_trailing` 全通过；全量 Debug 回归 0 FAILED；
   - `docs/assets/controls/layouts/*` 新键与配色更新；重建 `tabcontrol-overview/slot/trailing/overflow` 等截图并人工核对无指示条、内缘滚动条悬浮显示、暗/亮参考配色；`docs/controls/tabcontrol.html` 与 appendix 同步；
   - Release 构建/DLL/validator/schema/binding 头/submodule 同步与 `check_release_headers.py --submodule-root` PASS。

## 5. 设计决策与备选

| 决策点 | 采用 | 备选/说明 |
|---|---|---|
| 选中态表达 | 仅 `tab-selected-background` + `selected-text`，删除指示条 | 不保留可选指示条键/开关；用户明确去除 |
| 暗色默认梯度 | normal `#25252A` / hover `#2F3038` / selected `#3D4050`；选中文字 `#EBEBEB` | 保留旧 hover `#3C3C46` 会高于选中（除非 selected 更亮/色相更强）；本方案三者 luminance 递增且 selected 偏蓝 |
| 亮色主题 | 文档/主题参考 normal `#E8ECF2`、hover `#D6DDE7`、selected `#1677FF`+白字；引擎不内置自动亮暗切换 | 如设计器希望 selected 白底深字可另行定义，但必须保持 selected 权重最高且正常/悬停/选中可区分；不在引擎新增 theme 自动模式 |
| 滚动条位置 | 内缘（Top 下缘/Bottom 上缘/Left 右缘/Right 左缘），不占布局 | 外侧边方案 CR23001 已实现，本 CR 明确改为内缘；padding 8 - 厚 5 = 3px 间隙 |
| 滚动条形状 | 直角矩形细条（5 逻辑 px），无圆角/新键 | 备选胶囊圆角需额外圆角参数/像素近似；首版矩形确定性最好 |
| 显隐模型 | `visible = hasScrollBar && (m_tabBarHovered || m_scrollDragging)`；无定时器 | 备选 600~800ms 延迟/淡入需计时器与测试时钟注入；本 CR 先确定性即时显隐 |
| 滚轮显示 | 页签条内滚轮事件同时置 `barHovered=true`，滚动条显示并滚动 | 不设跨事件持久 wheel 标志；离开 bar 立即隐藏 |
| 隐藏命中 | 隐藏只跳过绘制；5px 带/优先级仍有效 | 与“命中带宽不变/隐藏不改优先级”一致；文档明确隐藏仍拦截带内点击 |
| 颜色键 | 硬改名 `tab-scrollbar-thumb-color`，删除旧常量/键/别名；无运行时迁移 | 旧 `.csd` 设计器脚本一次性清理；旧 C++ 源代码按新头重编译，旧 C API 旧字符串返回 0 |
| 历史旧键文本 | 清理活跃 schema/docs/layouts/tests/release/submodule；历史需求/CR 记录保留“旧键已废弃”追溯引文 | 若评审要求历史记录也零出现，可在实施时统一改写为“旧键（已由 CR20261223003 废弃）”/新键 |
| 旧 `.csd` | 引擎运行时不做兼容/清理；设计器侧脚本迁移 | 设计器已有 `Temp/migrate_remove_tab_indicator.py`；不静默迁移颜色值，删除旧字段 |

## 6. 兼容、风险与联调注意

1. **视觉行为变化**：默认 `tab-hover-background`/`tab-selected-background` 改值并删除指示条；张屏截图、设计器 `auto=2` 基线、用户主题若未显式设色会看到新默认选中文案；依赖旧指示条的像素断言需更新。
2. **硬删除破坏性**：`tab-indicator-color` / `kTabIndicatorColor` 在 schema/PropertyNames 删除，旧 `.csd`/布局 strict 会报错（符合用户要求）；旧 DLL/旧头混用不兼容（版本锁步）；旧 C API 字符串 setter 返回 0 无 crash。设计器侧旧工程由一次性脚本清理，不做运行时兼容。
3. **内缘命中重叠**：滚动条带 5 逻辑 px 与页签条内侧 5px 重叠且隐藏也命中；全页签条 hover 即显示滚动条；点击/拖动/滚轮优先于页签/槽；文档需明确“内缘带即使隐藏也拦截点击”的语义，避免用户误以为隐藏时可点击带内页签（测试固化）。
4. **显隐状态清理**：所有取消/隐藏/失焦/布局变化路径必须清 `m_tabBarHovered`/`m_scrollDragging`（OS FocusLost 已接入 CR23001 `cancel` 路径，需扩展清 hover）；`MouseLeave` 在拖动中不清拖动；`onMouseLeave` 与 MouseMove 坐标判定需在三后端一致；避免“拖动移出控件后滚动条卡住/丢失 capture”。
5. **缩放/裁剪/Tooltip**：滚动条几何用逻辑坐标，绘制/命中经 `sx/sy`；内缘条在 bar clip 内；标题 Tooltip 与槽 Tooltip 裁剪沿用 CR23001；槽 ownScale 布局不变。
6. **测试兼容性**：`test_cr_tab_trailing.cpp` 现有外侧条坐标/旧键/指示条断言需整体更新；`test_release_binding_probe` PropertyNames 常量集合替换但计数不变（`kTabIndicatorColor` 删除 + `kTabScrollbarThumbColor` 新增，仍 788）；validator ctest 68→69（新增旧键负例）；三后端截图探针新增 `_mouseMove` 需不影响既有 Tooltip 截图。
7. **设计器联调（后续）**：`CanvasPane` 属性面板/模型把 `kTabIndicatorColor` 改为 `kTabScrollbarThumbColor` 且标签改为“滚动条滑块色”；`designer_theme.json` 拆分 hover/selected 变量并校准暗/亮主题；`layouts/main_layout.json` 移除旧键/校准选中配色；运行一次性迁移脚本清理旧 `.csd`；`auto=2` 回归与截图验收；设计器不保留旧键兼容/清理逻辑。

## 7. 待评审确认（设计器/用户）

1. **暗色默认配色**：确认上述 `tab-background #25252A` / `tab-hover-background #2F3038` / `tab-selected-background #3D4050` / `selected-text #EBEBEB` / `tab-scrollbar-thumb-color #007ACC` 及亮色参考 `#E8ECF2` / `#D6DDE7` / `#1677FF` / `#FFFFFF`；如更希望保留现有 hover `#3C3C46` 并把 selected 提亮至更强（但需另调 hover 以免盖过 selected），请评审指定。设计器主题/`workspaceTabs` 需按该方向同步（引擎不自动切换亮暗）。
2. **悬浮显隐条件**：确认按“整个页签条 hover 即显示、离开 bar 立即隐藏（无延迟/无淡入淡出）；滚轮在 bar 内显示并滚动；拖动移出 bar/控件保持显示，松开 bar 外隐藏、松开 bar 内仍由 hover 显示；取消/失焦/隐藏/禁用/布局变化隐藏”的确定性模型；确认是否接受隐藏滚动条仍按 5px 命中带优先于页签/槽（按 CR 要求“隐藏只影响绘制，不改命中/优先级”）。
3. **滚动条形状**：确认采用直角矩形 5px 细条（不做胶囊/圆角、不新增配置）；若需要胶囊，请指定圆角（将以 thickness 半径实现并调整像素测试）。
4. **`selected-text` 默认**：保持 `#EBEBEB` 还是提亮到 `#F5F7FA`；本设计暂按保持 `#EBEBEB`（省去额外默认变化）。
5. **旧键历史引文范围**：确认“活跃代码/schema/文档/布局/测试/release/submodule 全链零旧键；历史 CR/需求/设计记录仅保留废弃说明引文”，或要求历史文档也全部改写为不出现旧键。
6. **设计器主题变量**：`designer_theme.json` 现把 hover/selected 同设为 `var(--ds-panel-alt)`，需拆分为不同色值；设计器可指定具体变量名/亮暗 token，引擎仅提供配色约束与默认/参考值。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-23 | 初稿（待设计器/用户评审，未实施）：分析 CR20261223003；设计取消选中指示条、暗/亮配色梯度、内缘 5px 悬浮滚动条几何与确定性显隐状态机、命中带/交互保持不变、`tab-indicator-color`→`tab-scrollbar-thumb-color` 硬改名全链清单、旧 `.csd` 设计器迁移边界、测试/validator/截图/文档/发布同步计划；列出 6 项待确认事项 |
| v1.1 | 2026-12-23 | 设计器评审通过（无阻塞项，§7 六项确认）后实施/自检/发布同步完成；补 §9 引擎实施记录；引擎项 closed，待设计器联调验收 |
| v1.2 | 2026-12-24 | 代码检视跟进：左键 MouseUp 入口统一复位 Pressed（含内缘 5px 带/控件外路径）、band MouseUp 清 `m_hoveredTab`；同槽重设幂等；style 专项 87/87、三后端/全量回归与发布同步；文档自检（TabControl_Design v4.1、历史标注、submodule docs README）；详见 §10 |

## 9. 引擎实施记录（v1.1，2026-12-23）

- 实施内容：删除 `kIndicatorH` 与四方向 3 逻辑 px 选中指示条绘制，选中态仅由 `tab-selected-background` + `selected-text` 表达（选中页签 hover 时选中优先）；暗色默认 `tab-background #25252A` / `tab-hover-background #2F3038` / `tab-selected-background #3D4050` / `selected-text #EBEBEB` / `tab-scrollbar-thumb-color #007ACC`，亮色参考 `#E8ECF2` / `#D6DDE7` / `#1677FF` + 白字仅文档/主题参考（引擎不自动切换亮暗）。滚动条移至页签条内缘（Top 下缘 / Bottom 上缘 / Left 右缘 / Right 左缘）5 逻辑 px 直角细条，沿轴 `padding..length-padding`，不占布局、与标题/槽留约 3 逻辑 px 间隙，bar 视口裁剪与缩放映射；显隐 `isScrollBarVisible() = hasScrollBar() && (m_tabBarHovered || m_scrollDragging)`，整个页签条 hover / 页签条滚轮 / 拖动滑块即显示，离开/`MouseLeave`/`onMouseLeave`/取消（FocusLost/隐藏/禁用/relayout）隐藏并复位，拖动移出页签条/控件保持显示、MouseUp 按位置判定，无定时器；命中带宽仍 5 逻辑 px，隐藏仅跳过绘制、命中带与事件优先级/拖动/轨道翻页/滚轮 48 逻辑 px/ensure-visible/`TabGetItemRect`/裁剪语义不变（隐藏时内缘 5px 带仍优先于页签/槽）。`PropertyNames` 删除旧常量并新增 `kTabScrollbarThumbColor`（`tab-scrollbar-thumb-color`），`LayoutParser`/属性默认/绘制/主题全链切换新键，无别名/运行时兼容/自动清理；顺带补齐 `ControlBase::getStringProperty("control-type")` 缺失的 Shape/ListView/StatusBar/TabControl 映射，使 CSS 主题选择器 `tab-control` 正确匹配并验证新键主题覆盖。schema 删除旧键、新增新键并更新 tab 三态/selected-text x-default；validator 注册旧键 strict 负例；布局/示例/测试/截图/用户手册/附录/README/API_Mapping_Table 全链更新，新增 `_mouseMove` 真实事件截图探针与暗/亮配色/左缘溢出截图；历史设计/需求仅保留已废弃键追溯说明，活跃交付面（含 submodule）零旧键。
- 测试与验收：
  - 新增 `test/test_cr_tab_style_scrollbar.cpp`（无选中指示条/暗亮三态像素/选中 hover 优先、默认隐藏/整条 hover/内容区离开/`MouseLeave`/`onMouseLeave`/滚轮直接显示/拖动移出/松开位置/取消路径、`MouseLeave` 拖动保持、隐藏 5px 带内优先与带外 1px 回落、四方向内缘几何、scale=2 命中带仍 5 逻辑 px、新键 CABI/C++/JSON/主题与旧键返回 0/忽略）：**SDL3 / SFML / raylib Debug 均 82/82**。
  - 更新 `test/test_cr_tab_trailing.cpp`（内缘条带/缩放/新键像素）：**SDL3 / SFML / raylib Debug 均 112/112**。
  - `tools` validator ctest **69/69**（新增 `tools/tests/bad_tab_indicator_legacy_key.json`，strict 正确 FAIL 报全局未知键；`layouts/all_controls.json`、`layouts/cr_tab_trailing.json` 与剥离探针元数据后的 docs 控件布局 strict PASS）。
  - 全量 SDL3 Debug 回归 `bash testing_scripts/run_regression.sh`：**117 OK / 0 FAILED**（日志 `Temp/regression_cr23003.log`）。
  - 发布交付：Release 三后端构建 + `test_release_binding_probe` **Debug/Release 31/31**；`release/` 同步（`UICornerstone.dll 7064a1d0`、`validate_layout.exe bc64cb0b`、`declarative-ui.schema.json d140eb21`、`PropertyNames.h 9f0cb784`、`UICornerstone.h 1e324539`）；`check_release_headers.py --submodule-root` PASS（788 常量）；release validator strict 正例 PASS、`bad_tab_indicator_legacy_key.json` 正确 FAIL；`release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已 /MIR 同步（保留 `.git`/`LICENSE`/`README.md`），submodule 活跃交付面零旧键。

## 10. 代码检视跟进（2026-12-24）

- 设计器《CR20261223003_引擎代码检视意见.md》通过（无阻塞项）。处理观察项：TabControl 任意左键 MouseUp 入口统一 `applyPressState(false)`（修复页签 MouseDown 后在 5px 滚动条带/拖动/控件外提前返回路径残留 Pressed），带内 MouseUp 清 `m_hoveredTab=-1`；`setTabLeadingControl/setTabTrailingControl` 同槽重设保留 legacy 复位但跳过重复 `addControl/setContext/create`；`FocusManager::notifyControlFocused` 保留 `byKeyboard` 兼容形参并注明来源由 `setFocused/setFocusByKeyboard` 写入。新增 `test_cr_tab_style_scrollbar` Pressed 复位断言（band 内/控件外）：SDL3/SFML/raylib Debug **87/87**；`test_cr_tab_trailing` 三后端 **112/112**；`test_cr_slot_controls` **79/79**；`test_cr_focus_ring_source` **75/75**；全量 SDL3 Debug 回归 **117 OK / 0 FAILED**（日志 `Temp/regression_review_fix_20261224.log`）；Release 三后端核心 DLL 重编并同步 release/submodule（新 `UICornerstone.dll 58d1c5f2`），`test_release_binding_probe` Debug/Release 31/31，`check_release_headers.py --submodule-root` PASS（788 常量）。
- 设计文档/文档自检同步：`design/TabControl_Design.md` 升 v4.1（含代码检视修复）、`TabControl_Analysis.md`/`TabControl_Preview.svg` 标注历史口径；`docs/assets/controls/README.md` 已补同步到 submodule。
