# CR20261230003 设计：ColorPicker 弹窗首次打开/重建/主题切换统一着色

> 状态：**设计 v1.6（2026-12-31；按设计器评审意见修订：`popup-bg` 显式采集支持 `{r,g,b,a}` 对象、保留 Slider 无主题深色 track 兜底、记录 Q2-Q4 答复与 ColorPicker 内嵌部件审计结论；设计器评审后第 3 轮独立文档检视通过（无问题）；设计器快速确认复核通过（无阻塞）；用户批准实施；2027-01-01 引擎完成实施/测试/文档/schema/发布/子模块同步；独立代码检视第 3 轮通过（无问题）；设计器代码检视发现 CR20261230002 B1（ListView 滚轮范围）已修复并补回归测试（embedded 77/77、menu 38/38），非阻塞建议已处置；第 4 轮独立代码检视通过（无阻塞），2 项文档措辞/编号建议已修正；第 5 轮独立代码检视通过（无问题）；引擎项 closed；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过），设计器项 closed）**
> 需求基线：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261230003（2026-12-30）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261230003
> 类型：bug（ColorPicker 弹窗子树惰性构建未应用主题 + 内部 Label/Slider 硬编码默认色；本 CR 不改 C ABI/Binding/PropertyNames/JSON schema 形态；与 CR30001/30002 同批后 PropertyNames 最终 805，其中本 CR 不改键）
> 约束：仅修改引擎仓库 `src/ColorPicker.cpp`、`include/ColorPicker.h`（仅私有字段，不改公共 API 签名）、`src/ThemeStyle.cpp`/`include/ThemeStyle.h`（内部新增子树主题应用能力、显式采集统一辅助，不改 C ABI/Binding）、相关测试/布局/截图/文档/release；与 CR30001 共享严格颜色解析/显式采集辅助，与 CR30002/30004 共享 `ThemeRuntime::applySubtree`/遍历能力统一实现；设计器仓库严格只读；未经明确指示不 `git add/commit/push`。

## 1. 背景与需求要点

### 1.1 设计器现象

亮色主题验收：ColorPicker 展开后两个按钮与 Hex EditBox 仍为暗色默认样式，`#`/`R`/`G`/`B`/`A` 标签为默认灰 `#DBDBDB`，在浅色弹窗底上对比度不足。设计器侧临时兜底：检测到已跟踪 ColorPicker `popup-visible=true` 时调用 `RefreshResponsiveTheme` 可主题化 Dialog/按钮/EditBox/标签/Slider；但依赖设计器轮询且仅覆盖设计器跟踪实例，项目预览/其它宿主仍受影响。

### 1.2 CR 需求要点

1. `ensurePopupBuilt()`/`recreatePopupContent()` 完成后、`openPopup()` 前/时对弹窗子树套用当前实例主题（等价该 Dialog 子树 `applyControl`/applyAll），包括按钮/EditBox/Label/Slider；主题切换后已缓存弹窗在下次打开或应用时更新；
2. 内部 Label/Slider 使用主题可覆盖颜色（或创建后允许主题 `label`/`slider` 规则覆盖，不得硬编码默认灰阻断）；弹窗背景/边框/按钮响应 `dialog`/`button`/`edit-box`/`label`/`slider` 主题规则；圆形/矩形 Slider 保持视觉；
3. 补引擎测试/像素探针：暗/亮主题下首次打开与主题切换后再次打开 ColorPicker，按钮/Hex 输入框/`#`/`R`/`G`/`B`/`A` 文字/Slider 均按主题绘制，旧弹窗缓存不保留旧主题；既有 ColorPicker 焦点/确定取消/表达式测试不回归；
4. 验收：任意宿主应用主题后 ColorPicker 展开即可见亮/暗主题一致样式，无需宿主额外调用刷新；设计器同步后可移除弹窗轮询兜底。

## 2. 现状与根因（只读源码核对）

| 位置 | 现状 | 问题 |
|---|---|---|
| `src/ColorPicker.cpp:105-138` `ensurePopupBuilt()` | 首次 `openPopup()` 才创建 `Dialog(nullptr,...)`、`setContext(GET_CONTEXT)`、`create()`、`setVisible(false)` 并调用 `recreatePopupContent()` | Dialog 以 `nullptr` parent 创建、不在 `popupPool/layoutPopupPool/layoutRootPool/menuPool`；`create()` 时无人调用主题应用；首次打开前不主题化 |
| `src/ColorPicker.cpp:140-156` `recreatePopupContent()` | `removeAllControls()` → `recreateButtons()` → 清空缓存 → `createPresetGrid()`/`createHexInput()`/`createSliders()`/`layoutButtons()` | 重建/`setPresetLayout`/`setPresetColors` 后新建控件不套用当前主题；旧控件主题状态丢失 |
| `src/ColorPicker.cpp:305-323` `openPopup()` | `ensurePopupBuilt()` → 计算位置 → `setAbsolute` → `layoutButtons()` → `syncUIFromColor()` → `m_dialog->open()` → 聚焦 hex | 首次/缓存打开前无主题应用；`Popup::open()` 只在打开后挂 BENCH（`Dialog.cpp:145-180`），此时首次打开帧未主题化；关闭期间主题切换后重开也不会重刷 |
| `src/ColorPicker.cpp:373-426` `createHexInput()` | `#` Label 硬编码 `setTextNormalStateColor(DEFAULT_TEXT_NORMAL_COLOR)` 与 disabled 同值；预览块 `Panel` 设为 `setEnable(false)` + 自设颜色/边框 | 无主题时默认灰；有主题时若只依赖硬编码不易继承；预览块为颜色语义控件不应被通用 `panel` 主题覆盖 |
| `src/ColorPicker.cpp:428-504` `createSliders()` | `R/G/B/A` Label 同上硬编码默认灰；`makeSlider` 硬编码 `sl->setTrackColor(SColor(45,45,48,255))`、`setTrackFillColor(fillCol)`、`setThumbBorderColor(fillCol)` | 主题 `slider` 规则未应用；无主题兜底 track 深色阻断亮色弹窗 |
| `src/ColorPicker.cpp:10-38` `PresetCell::draw()` | 自绘色块（直接使用 `m_color`），继承 `ControlImpl` 默认 `m_themeEligible=true` | 若主题子树应用遍历到 `PresetCell`（类型可能是 panel/未设为非主题），未来 `panel` 规则可能影响其基类字段；应显式设 `themeEligible=false` 保护色板语义 |
| `src/Dialog.cpp:579-595` `Dialog::recreateButtons()` | 释放旧确认/取消按钮后重建并 `layoutContent()`/`applyEmbeddedConfigs()` | ColorPicker 的 `recreatePopupContent()` 调用后新按钮同样未套主题 |
| `src/ThemeStyle.cpp:544-558,570-607,806-816` | `ThemeRuntime::applyAll(root)` 仅对已提供的 root 子树生效；`applyControl(ctl)` 只应用单控件不遍历子控件 | ColorPicker 无法在懒建时简单调用 `applyControl(dialog)` 覆盖整棵弹窗树；`applyAll(dialog)` 会清空/重建全局 `m_css*` 集合影响 bench 其它控件继承状态 |
| `layouts/designer_theme_light.json:75,88,104,144-146,152-156,205-207` | 已声明 `label`（:75）、`button`（:88）、`edit-box`（:104）、`slider`（:152-156，含 track/track-fill/thumb/thumb-border/thumb-hover/tick/label）、`dialog`（:205-207）规则；`color-picker`（:144-146）声明 `popup-bg` | 主题本身齐备，缺的是懒构建弹窗的套用入口与重建/切换后的重放 |

根因：ColorPicker 弹窗是运行期惰性创建的脱离控件树/池的子树，主题应用只由宿主显式 `ApplyTheme` 或布局加载遍历既有根触发，首次打开/重建/关闭期间切换均未覆盖该子树；内部 Label/Slider 又以硬编码默认暗色初始化，进一步阻断主题接管。

## 3. 目标与非目标

### 3.1 目标

- 新增内部能力 `ThemeRuntime::applySubtree(Control* root)`：对任意已绑定实例上下文的单根子树执行完整主题应用（清除主题阴影槽 → base + variant 规则 → 继承遍历 → 显式覆盖重放），不依赖 bench 根、不破坏 bench 侧全局继承状态缓存、不修改显式覆盖表；
- ColorPicker 弹窗子树在首次构建/内容重建/打开前均自动套用当前主题；主题切换后缓存弹窗下次打开自动更新；已打开时宿主 `ApplyTheme` 遍历 bench 可直接生效（弹窗挂 BENCH 后已可达）；
- 移除弹窗内部 Label 硬编码默认灰依赖（改由 Label 默认态 + 主题 `label` 规则/父链继承）；**按设计器评审答复保留 Slider 原始 `setTrackColor(SColor(45,45,48,255))` 无主题深色 track 兜底**（主题 `slider` 规则/`applySubtree` 仍覆盖 track；无主题/旧工程暗色外观零变化）；保留 R/G/B/A 通道 fill/thumb-border 作为无主题兜底色，主题规则可覆盖；预览块/色板 PresetCell 标记 `themeEligible=false` 保护颜色语义；
- 保留 `popup-bg` 属性与主题 `color-picker { popup-bg }` 语义，并明确其与 `dialog` 主题规则背景的优先级；
- 补自动化像素/结构测试与手册/截图/schema（本 CR 自身无 schema 变更；同批 CR30002 会修改 T/E schema/part-types）；设计器可移除弹窗轮询兜底。

### 3.2 非目标

- 不改 C ABI/Binding 函数形态与 `PropertyNames` 键；不改 ColorPicker 弹窗尺寸/布局/预设色交互/表达式/确定取消/焦点逻辑；
- 不改 `Dialog`/`ConfirmPopup`/`Popup` 公开 API 形态与默认创建逻辑（仅在 ColorPicker 侧接入主题，不改其它 Dialog 行为）；
- 不改变主题选择器语法/优先级模型（仅新增子树应用入口与显式覆盖/主题优先级在 ColorPicker 属性上的处理）；
- 不处理 CR20261230004 的 MenuPanel 主题遍历（复用同一 `applySubtree` 能力但各自设计文档负责）；`ThemeRuntime::applySubtree`/`isApplyingThemeRule`/`setInternalExplicitColor`/`eraseExplicit`/菜单感知遍历 `forEachThemeChild` 必须在同一份 `ThemeStyle.cpp` 内合并实现，统一 visited/`clearThemeShadowStates`/CSS 集合隔离/replay 语义（与 CR30002/30004 共同约束，见 §4.1）；
- **ColorPicker 内部控件内嵌部件（本批不纳入）**：ColorPicker 弹窗内部 Button/EditBox/Label/Slider/Panel 等本批只做自动主题化，不新增 `x-embedded-control`/GetPtr 逐实例显式部件（范围较大，涉及懒构建/重建句柄生命周期与设计器部件行）；该缺口已列入 CR30002 §2.5 全量内嵌控件审计并留待后续独立 CR 评估；用户手册注明“ColorPicker 内部控件仅支持主题规则着色，不支持逐实例显式部件”。

## 4. 方案设计与关键决策

### 4.1 共享能力：`ThemeRuntime::applySubtree(Control* root)`

> **跨 CR 统一实现口径（设计器评审补充）**：CR30002 的 `applySubtree`/`isApplyingThemeRule`、CR30003 的 `applySubtree`/`setInternalExplicitColor`/`eraseExplicit`、CR30004 的菜单感知遍历 `forEachThemeChild` 必须在同一套 `src/ThemeStyle.cpp` 实现中合并（一套签名/遍历语义）；统一使用 visited 去重与 `clearThemeShadowStates` 行为，保证顺序（parent 后 children 等）、CSS 集合隔离、显式 `replayExplicit` 语义一致；三份设计文档只在各自章节说明调用点，不各自复制不同版本实现。

在 `include/ThemeStyle.h`/`src/ThemeStyle.cpp` 新增 public 方法（内部引擎 API，不导出 C ABI）：

```cpp
// 对单根子树应用当前主题；不依赖 bench 根，不影响 bench 侧全局 css 继承缓存
void applySubtree(Control* root);
void applySubtree(Control* root, const ActiveConditions& active);
```

实现语义：
1. `root == nullptr` 或 `!hasThemableData()` 直接返回（无主题 no-op，保留所有默认外观）；
2. 清除根子树内主题阴影状态槽（复用 `clearThemeShadowStates(root)`，递归遍历用 CR20261230004 规划的菜单感知遍历或本 CR 先保持 `getChildren()`，两者合并后共享统一遍历辅助函数，避免重复遍历实现）；
3. **隔离/保存并恢复** `m_cssFontName`/`m_cssFontSize`/`m_cssTextNormal` 集合（或让 applySet/inheritPass 使用局部集合），执行 `applySet(root, base, true, active)` + 若存在 variant 再 `applySet(root, variant, ...)` + `inheritPass(root, false, {}, false, SColor())`；保证在单个根子树应用期间收集的 CSS 文本/字体拥有信息仅作用于该子树，不污染 bench 其它控件的继承判断，也不因 `applyAll(bench)` 之后调用子树应用而丢失 bench 的 CSS 集合；
4. 每个节点 `applyOne` 末尾已调用 `replayExplicit`，保留布局/API 的显式覆盖；不修改 `m_explicit` 映射；不触碰主题代际 `m_generation`；不改变 `active` 媒体条件缓存；
5. 无动画/无布局副作用；线程/重入语义与现有 `applyAll` 一致（UI 线程调用）；遍历需带 visited 集合避免重复/环（与 CR30004 辅助合并）。

### 4.2 ColorPicker 弹窗主题应用入口与缓存策略

- `include/ColorPicker.h` 新增私有成员（另加测试友元声明，见 §5）：
  - 主题缓存戳：`const void* m_popupThemeRuntime = nullptr;`、`uint32_t m_popupThemeGeneration = 0;`、`std::string m_popupThemeActiveMedia;`、`std::string m_popupThemeVariant;`（`getVariant()`）；`bool m_popupThemeApplied = false;`。比较时须同时匹配 runtime 指针、`generation()`、`getActiveMedia()`、`getVariant()`——仅比较 `generation()` 不足以覆盖 `RefreshResponsiveTheme`/媒体条件变化（`ThemeRuntime::refreshResponsive` 不递增 `generation()`，`src/ThemeStyle.cpp:1137-1141`）以及切换上下文后 generation 数值巧合相同的情况；
  - `bool m_popupBGColorSet = false;`（记录 `popup-bg` 是否被布局/API/主题设置过，用于 §4.4 优先级）
- 新增私有方法 `void applyPopupTheme(bool force);`：
  ```
  UIContext* ctx = GET_CONTEXT; if (!ctx || !ctx->themeRuntime || !m_dialog) return;
  ThemeRuntime* rt = ctx->themeRuntime.get();
  if (!rt->hasThemableData()) return;
  const bool sameStamp = m_popupThemeApplied && m_popupThemeRuntime == (const void*)rt
      && m_popupThemeGeneration == rt->generation()
      && m_popupThemeActiveMedia == rt->getActiveMedia()
      && m_popupThemeVariant == rt->getVariant();
  if (!force && sameStamp) return;
  rt->applySubtree(m_dialog.get());
  if (m_popupBGColorSet) m_dialog->setNormalStateBGColor(m_popupBGColor); // 见 §4.4
  m_popupThemeRuntime = (const void*)rt;
  m_popupThemeGeneration = rt->generation();
  m_popupThemeActiveMedia = rt->getActiveMedia();
  m_popupThemeVariant = rt->getVariant();
  m_popupThemeApplied = true;
  ```
- 调用点：
  1. `recreatePopupContent()` 末尾（`layoutButtons()` 之后）调用 `applyPopupTheme(true)`：首次构建（`ensurePopupBuilt()` 内部调用）、`setPresetLayout`/`setPresetColors` 重建均立即按当前主题着色；若 context/主题尚未就绪则 no-op，之后打开时补；
  2. `openPopup()` 在 `ensurePopupBuilt()` 之后、`m_dialog->open()` 之前调用 `applyPopupTheme(false)`：覆盖主题切换发生在弹窗关闭期间（缓存弹窗不在 bench 遍历范围）、或首次构建时无主题/后设主题、或 `setContext` 变化后重新打开；
  3. 主题在弹窗打开期间切换：`applyThemeAllRoots` 遍历 BENCH 子树时弹窗已挂 BENCH（`Popup::open()` 加入 BENCH 子级），常规 `applyAll` 路径着色；`popup-bg` 与 `dialog` 背景竞争通过 §4.4 的 Dialog 内部显式背景覆盖（`setInternalExplicitColor` + Dialog `replayExplicit`）保证最终仍为 popup-bg（无 popup-bg 时用 dialog 背景），不依赖 ColorPicker 与 Dialog 在 bench 的遍历顺序；ColorPicker 缓存戳在下次打开 `applyPopupTheme(false)` 时再同步（幂等）；
  4. `recreatePopupContent()` 可能被外部在弹窗可见时调用（`setPresetLayout`/`setPresetColors`）：立即应用主题保证新控件定时着色；同步 `syncUIFromColor()` 保留在调用方。
- 若主题代际未变但弹窗在缓存期间被外部显式修改颜色（如宿主 `SetColor` 在内部控件不可达，仅 `popup-bg` 可达）：`setPopupBGColor` 已实时设置 dialog 背景；其他内部控件无公开句柄不被外部单改；语义安全。
- 性能：`applySubtree` 仅在构建/重建/主题代际变化/打开时执行，不在每帧调用；`openPopup()` 未变主题时代际检查 O(1) 跳过；不触发 `Dialog` 重建/焦点变化。

### 4.3 内部 Label / Slider / 色板控件

- `createHexInput()` 的 `#` Label 与 `createSliders()` 的 `R/G/B/A` Label：
  - 删除 `setTextNormalStateColor(ConstDef::DEFAULT_TEXT_NORMAL_COLOR)` 与 `setTextDisabledStateColor(DEFAULT_TEXT_NORMAL_COLOR)` 两处硬编码默认灰；`Label` 构造默认文本 StateColor 仍为 `DEFAULT_TEXT_NORMAL_COLOR`（无主题时外观不变），但主题应用时由 `"label"` 规则（`text-color`）或 dialog/父链 `inheritPass` 接管；`setEnable(false)` 保留（仅非交互，状态 Disabled 在未显式设 disabled 色时由 StateColor 解析为 normal 主题色；若主题声明 `label:disabled` 亦可覆盖）；
  - 保留字体大小/边距/TooltipHost 等现有设置；不改变布局坐标。
- `makeSlider`：
  - **按设计器评审答复（2026-12-31）保留原始无主题深色 track 兜底**：`sl->setTrackColor(SColor(45,45,48,255))` 保持不变（无主题/旧工程暗色外观零变化）；`applySubtree` 应用主题 `slider` 规则时经 `Slider::setColorProperty` 覆盖 track（`designer_theme_light` 的 `track` 等生效），主题规则仍可覆盖；保留 `R/G/B/A` 通道 `fillCol` 作为无主题兜底色（`setTrackFillColor(fillCol)`、`setThumbBorderColor(fillCol)` 逻辑不变）；不再以“移除深色兜底”为目标，也不记录无主题外观变化；
  - 主题 `slider` 规则（designer_theme_light: `track`/`track-fill`/`thumb`/`thumb-border`/`thumb-hover`/`tick`/`label`）经 `applySubtree` 写入 `Slider::setColorProperty`，其中 `label` 会更新 `m_valueLabel`（内部 Label `themeEligible=false`，由 Slider 转发同步），保持圆形/矩形 thumb 与现有绘制不变；
  - 设计器评审已接受 Q4：通用 `slider` 规则统一覆盖 R/G/B/A 的 `track-fill`/`thumb-border`（通道色仅作无主题兜底并允许主题覆盖）；若后续需保留通道色另立需求。
- 保护颜色语义控件：
  - `m_previewSwatch`（Panel）、`m_closedSwatch`（Panel，`src/ColorPicker.cpp:177-185`）与 `PresetCell` 构造/创建后设 `setThemeEligible(false)`（`Control::setThemeEligible` 已存在；`previewSwatch`/`closedSwatch` 在 `syncUIFromColor()`/关闭态中始终用当前 `m_color` 设置正常/禁用态背景，颜色语义优先；`PresetCell::draw()` 自绘 `m_color`）；防止主题 `panel`/状态规则（如 `panel:disabled`）覆盖预览色/关闭色块/色板（现有 `PresetCell` 未设 ctlType，若未来主题规则匹配需保险）；`m_hexInput`、按钮、Label、Slider 保持 `themeEligible=true`；
  - `m_hexInput` 保持普通 `EditBox` 主题化（`edit-box` 规则背景/边框/文本/圆角/内边距）；按钮由 `Dialog::recreateButtons()` 创建并保持主题化（`button`/`button:hover/pressed/disabled`）；
  - `m_dialog` 本身保持 `themeEligible=true`，应用 `dialog` 规则背景/边框/文本/圆角等；`m_dialog->setBorderVisible(true)` 与 `dialog` 规则 `border-visible` 一致。

### 4.4 `popup-bg` 与 `dialog` 主题规则的优先级

- ColorPicker 既有语义：`popup-bg`（`kPopupBG`）是 ColorPicker 控件属性（JSON/C ABI/Binding/Builder/主题 `color-picker { popup-bg }` 均写入 `m_popupBGColor`，`setPopupBGColor` 同步 `m_dialog->setNormalStateBGColor`）。
- **显式覆盖采集补齐（阻塞整改）**：当前 `ThemeRuntime::captureExplicitFromJson` 的直接颜色采集列表（`src/ThemeStyle.cpp:851-860` 一带的 `direct[]`）不含 `popup-bg`，且 `LayoutParser::parseColorPicker` 直接调用 `cp->setPopupBGColor(parseColor(...))`（`src/LayoutParser.cpp:2108-2109`）绕过属性系统；因此布局显式 `popup-bg` 在主题加载时会被主题 `color-picker { popup-bg }` 覆盖。修复：
  1) `ThemeRuntime::captureExplicitFromJson` 的直接颜色键列表加入 `PropertyNames::kPopupBG`，并**同时支持字符串颜色与 `{r,g,b,a}` 对象形式**（按设计器评审阻塞 1 修订：复用与 CR30001 相同的严格颜色解析/显式采集辅助，解析 `#RGB`/`#RRGGBB`/`#RRGGBBAA` 及 `{r,g,b,a}` 对象，非法值跳过；当前 `direct[]` 仅处理 `is_string()` 不能覆盖对象，必须扩展）；值按颜色序列化存入 `m_explicit[ctl]`；`replayExplicit` 通过 `setColorProperty("popup-bg", ...)` 回放（`ColorPicker::setColorProperty` 已处理 `kPopupBG` → `setPopupBGColor`）；
  2) `LayoutParser::parseColorPicker` 的 `popup-bg` 解析改走统一严格颜色解析辅助（与 CR30001 共用 `parseOptionalColor`；支持 `#RGB`/`#RRGGBB`/`#RRGGBBAA` 与 `{r,g,b,a}` 对象，非法跳过保留默认/不调用属性），再经 `cp->setColorProperty(PropertyNames::kPopupBG, color)`（保持设置 `m_popupBGColor` 并置 flag，与 C ABI `SetColor` 同路径；C ABI `SetColor` 已自动记录 explicit，无需额外）；
  3) 由此 `ThemeRuntime` 显式覆盖契约生效：布局/API 显式 `popup-bg` 在 `replayExplicit` 后保留，不被主题 `color-picker { popup-bg }` 或 `dialog` 覆盖；无显式时主题 `color-picker { popup-bg }` 可设置 `m_popupBGColor`；主题仅设 `dialog` 背景时使用 `dialog` 背景。
- 新增成员 `m_popupBGColorSet`：在 `setPopupBGColor(SColor)`（以及 `setColorProperty(kPopupBG)` 路径）中置 true；构造默认不置位（即默认深色 `COLORPICKER_POPUP_BG` 不强制覆盖 `dialog` 主题背景）。
- 应用顺序：
  1. `applySubtree(m_dialog)` 先应用 `dialog` 规则（背景/边框/文本等）；`ThemeRuntime` 对 ColorPicker 自身的 `applyOne` 已先应用 `color-picker` 规则并 `replayExplicit`（显式 `popup-bg` 最终写入 `m_popupBGColor`）；
  2. 若 `m_popupBGColorSet == true`，再执行 `m_dialog->setNormalStateBGColor(m_popupBGColor)`，使布局/API 显式 `popup-bg` 或主题 `color-picker { popup-bg }` 优先于通用 `dialog` 背景；
  3. 若 `m_popupBGColorSet == false`（无主题或主题未设 `popup-bg`），保留 `dialog` 规则应用后的背景；若主题完全无 `dialog` 规则，`ensurePopupBuilt()` 初始设置的默认 `m_popupBGColor`/边框色仍保留（无主题回归）。
- **弹窗打开期间切换主题的 `popup-bg` 保持（第 2 轮阻塞整改）**：
  - 问题：弹窗打开时 Dialog 被挂入 BENCH（`Popup::open`，`src/Dialog.cpp:145-170`）；`applyThemeAllRoots` 先应用 ColorPicker 宿主（写入 `m_dialog` 背景），随后按 `getChildren()` 遍历到 Dialog 并套用 `dialog { background }`，会覆盖刚写入的 `popup-bg`；`recreate`/`open` 钩子在打开态切主题时不会再次执行。
  - 定稿机制：把 `m_popupBGColor` 作为 ColorPicker 对内部 Dialog 的**内部显式背景覆盖**登记到 ThemeRuntime——新增内部方法 `ThemeRuntime::setInternalExplicitColor(Control* ctl, const char* prop, SColor c)`（写入 `m_explicit[ctl]`，复用 `recordExplicitColor` 逻辑）与 `ThemeRuntime::eraseExplicit(Control* ctl)`（仅从 `m_explicit` 移除该控件键，不递归清子级）；
    1) ColorPicker 私有辅助 `syncDialogBGOverride()`：若 `m_dialog` 非空且 `m_popupBGColorSet == true`，取 `GET_CONTEXT->themeRuntime` 调用 `setInternalExplicitColor(m_dialog.get(), PropertyNames::kBackground, m_popupBGColor)`；
    2) 调用点：`setPopupBGColor(SColor)`（布局/API/Builder 及主题 `color-picker { popup-bg }` 通道均经此）内设置 `m_popupBGColor` 后立即调用；`ensurePopupBuilt()` 创建 Dialog 后若 `m_popupBGColorSet` 为 true 调用；`recreatePopupContent()` 末尾 `applyPopupTheme(true)` 中已处理/重放后调用；`ColorPicker::~ColorPicker()` 在 `m_dialog.reset()` 前按条件 `m_dialog && m_dialog->getContext() && m_dialog->getContext()->themeRuntime` 判断后调用 `eraseExplicit(m_dialog.get())` 清理指针，避免控制销毁后 m_explicit 残留悬垂键（上下文/themeRuntime 已失效时跳过，不空指针解引用）；
    3) 效果：`ThemeRuntime` 应用 ColorPicker 时 `applyOne` 的 `color-picker` 规则/replayExplicit 更新 `m_popupBGColor` → `setPopupBGColor` 同步更新 Dialog 的内部显式背景；随后宿主动画/`applyThemeAllRoots` 遍历到 Dialog 时，`applyOne` 先应用 `dialog` 规则背景再 `replayExplicit(dialog)` 写回内部显式 `popup-bg`；无论 ColorPicker 与 Dialog 在 bench 中的遍历先后，最终 Dialog 背景均为当前 `popup-bg`；主题未声明 `popup-bg` 且无显式时 `m_popupBGColorSet` 保持 false、不写内部显式记录，`dialog` 规则正常生效；显式布局 `popup-bg` 仍由 `captureExplicitFromJson`/`replayExplicit` 在 ColorPicker 宿主上优先于主题 `color-picker popup-bg` 并同步到 Dialog；
    4) `applyPopupTheme` 中保留 `if (m_popupBGColorSet) m_dialog->setNormalStateBGColor(m_popupBGColor)` 与 `syncDialogBGOverride()` 以覆盖首次构建/打开前/重建后即时生效（不依赖下一次 ThemeRuntime 遍历）。
- **测试补充**：`test_cr_colorpicker_popup_theme` 必须包含“布局 JSON 显式 `"popup-bg": "#123456FF"` + 主题同时声明 `color-picker { popup-bg: "#ABCDEFFF" }` + `dialog { background: ... }`”用例，断言最终弹窗背景为显式 `#123456FF`（ThemeRuntime explicit 覆盖生效），并补布局显式+主题仅 dialog 背景、无显式+主题 popup-bg 两组对照；**另加打开态切主题用例**：打开 ColorPicker 弹窗后调用 `ApplyTheme`/`RefreshResponsiveTheme` 切换到 `dialog` 背景与 `popup-bg` 明显不同色的主题（分别覆盖布局显式 popup-bg、主题-only `color-picker popup-bg`、无 popup-bg 仅 dialog 三子例），在下一帧 `update()/render()` 后断言弹窗背景仍为 `popup-bg`（前两子例）或 `dialog` 背景（第三子例），无被 `dialog` 覆盖的闪烁/残留。**另加 `{r,g,b,a}` 对象显式用例**：布局 JSON `"popup-bg": {"r":18,"g":52,"b":86,"a":255}` + 主题 `color-picker { popup-bg: "#ABCDEFFF" }` + `dialog { background: ... }` 在打开前/打开后切主题两时点均断言弹窗背景为显式 `(18,52,86,255)`（显式对象采集生效）；非法颜色对象/字符串跳过不覆盖默认。
- 注意主题切换“旧主题设了 `color-picker popup-bg`，新主题未声明 popup-bg 仅声明 dialog 背景”时，按现有 ThemeRuntime 对未声明属性不重置的通用语义，`m_popupBGColor`/flag 仍保留旧值；设计器主题（亮/暗）均声明 `color-picker popup-bg`，文档说明“主题应显式声明所需 popup-bg”，不在本 CR 引入主题属性重置机制。
- `popup-bg` 设为完全透明等边界：仍调用 `setNormalStateBGColor`，不改现有绘制路径；测试覆盖不透明主题色。

### 4.5 关键边界行为表

| 场景 | 预期 |
|---|---|
| 无主题首次打开 | 与旧版一致：默认深色弹窗/默认 Label 灰/默认 Slider（保留原始 Slider 深色 track 兜底，无外观变化）；无崩溃 |
| 亮色主题首次打开（此前未缓存弹窗） | 构建即 `applyPopupTheme(true)` 再打开：Dialog/按钮/Hex/Label/Slider（含 track/track-fill/thumb/thumb-border/label）全部按 `dialog/button/edit-box/label/slider` 主题规则绘制；无默认灰 `#DBDBDB` 标签、无深灰按钮/输入框；无需宿主 Refresh |
| 首次打开前主题已切换多次 | `openPopup` 使用当前主题一次性应用，非旧主题 |
| 弹窗关闭期间切换主题（缓存弹窗） | `generation` 变化，下次 `openPopup` 再次 `applySubtree`，全弹窗更新为当前主题 |
| 弹窗打开期间切换主题 | 弹窗挂 BENCH，`applyThemeAllRoots` 常规遍历覆盖；Dialog 内部显式 `popup-bg` 覆盖经 `replayExplicit(dialog)` 在 `dialog` 规则后回写；无 popup-bg 时用 dialog 背景；下一帧窗体/像素即更新 |
| `setPresetLayout`/`setPresetColors` 重建（可见/隐藏） | `recreatePopupContent()` 末尾强制套用当前主题，新按钮/Hex/标签/Slider/色板着色正确；`PresetCell` 色块保持自身颜色 |
| 布局/API `popup-bg` 显式色 + 主题 `color-picker popup-bg`/`dialog` 背景 | 显式 `popup-bg` 经 `captureExplicitFromJson`/`replayExplicit` 保留并覆盖主题 popup-bg 与 `dialog` 背景；边框/按钮等仍取主题 |
| 主题仅声明 `dialog` 背景，未声明 `popup-bg` | 使用 `dialog` 背景（`m_popupBGColorSet` false），不被默认深色 `COLORPICKER_POPUP_BG` 覆盖 |
| 表达式/Hex 输入/确定取消/焦点 | 文本/焦点/回调/表达式逻辑不变；主题仅改视觉属性 |

## 5. 影响范围与代码改动清单（实施阶段）

| 文件 | 改动 |
|---|---|
| `include/ThemeStyle.h` / `src/ThemeStyle.cpp` | `captureExplicitFromJson` 直接颜色列表加入 `kPopupBG` 并支持字符串（`#RGB`/`#RRGGBB`/`#RRGGBBAA`）与 `{r,g,b,a}` 对象（与 CR30001 共享辅助；布局显式 popup-bg 覆盖主题）；新增 `ThemeRuntime::applySubtree(Control*)`（隔离/保存恢复 CSS 集合，clearThemeShadowStates + applySet base/variant + inheritPass；与 CR30002/30004 统一合并实现 `forEachThemeChild`/visited/`isApplyingThemeRule`）；新增内部 `setInternalExplicitColor(Control*, const char*, SColor)` / `eraseExplicit(Control*)`（供 ColorPicker 把 popup-bg 作为 Dialog 内部显式背景覆盖，处理打开态主题切换；不新增 C ABI/Binding） |
| `include/ColorPicker.h` | 新增私有 `applyPopupTheme(bool)`、`syncDialogBGOverride()`、主题缓存戳字段（runtime 指针/generation/activeMedia/variant/applied）与 `m_popupBGColorSet`；新增测试友元 `friend struct ColorPickerTestAccess;`（沿用 `EditBoxTestAccess` 模式，仅测试声明，不新增公共函数/导出符号）；`setPopupBGColor` 内设置 flag 并调用辅助；不改公共 API 签名 |
| `src/ColorPicker.cpp` | `recreatePopupContent()` 末尾强制主题应用；`openPopup()` 打开前按主题缓存戳（runtime+generation+activeMedia+variant）判断应用；`createHexInput()`/`createSliders()` 移除默认灰硬编码；`makeSlider` **保留** `setTrackColor(SColor(45,45,48,255))` 无主题兜底（主题可覆盖）；`m_previewSwatch`/`m_closedSwatch`/`PresetCell` 设 `themeEligible=false`；`setPopupBGColor` 置 flag 并 `syncDialogBGOverride()`；`ensurePopupBuilt()` 创建后/`applyPopupTheme` 中登记 Dialog 内部显式背景；析构前 `eraseExplicit(m_dialog)` 清理；按 §4.4 重放背景 |
| `src/Dialog.cpp` | 预期无需改动（`recreateButtons()` 已重建按钮，主题应用随后覆盖）；仅核对/必要时注释 |
| `src/LayoutParser.cpp` | `parseColorPicker` 的 `popup-bg` 改用共享严格颜色解析辅助（支持 `#RGB`/`#RRGGBB`/`#RRGGBBAA` 与 `{r,g,b,a}` 对象，非法跳过保留默认）后走 `setColorProperty(PropertyNames::kPopupBG, ...)`（与属性/主题/显式覆盖通道统一）；其余 menu/其他控件不动 |
| `test/CMakeLists.txt` | 新增 `test_cr_colorpicker_popup_theme` 加入 `UI_TEST_EXECUTABLES` |
| `test/test_cr_colorpicker_popup_theme.cpp`（新） | §6 像素/结构测试；`test/test_colorpicker.cpp`/`test_cr_colorpicker_readback.cpp` 扩展主题/重建断言 |
| `docs/controls/colorpicker.html`、`docs/appendix/properties.html`/`declarative-syntax.html`/`binding.html`（如适用） | 弹窗主题自动生效/首次打开/重建/切换、`popup-bg` 与 `dialog` 优先级、内部 `#/R/G/B/A` 标签与 Slider 由主题着色、`preset`/预览色保持语义；示例与截图 |
| `layouts/`、`testing_scripts/shot_layouts/`、`docs/assets/controls/` | 可复现亮/暗主题 ColorPicker 展开布局与对比截图（复用/新增 `colorpicker-popup-theme-light.png` / `-dark.png` 等） |
| `design/ColorPicker_Design.md`、`design/ColorPicker_LazyPopup_Design.md` | 同步惰性构建后的主题应用与重建恢复说明（实施后） |
| `design/API_Mapping_Table.md`、`README.md` | 登记 bug 修复无新接口/键、测试计数（实施后） |
| `release/`、设计器 `subModules/UICornerstone/` | `make_release` 更新并同步（保留 `.git`/`LICENSE`/`README.md`）；`check_release_headers.py` PASS（批次最终 805；本 CR 不改 PropertyNames，CR30001 +4/CR30002 -2） |

本 CR 自身不修改：`include/PropertyNames.h`、`include/UICornerstoneAPI.h`、`binding/include/UICornerstone.h`、`docs/schema/declarative-ui.schema.json`（`popup-bg` 已存在）；同批交付批次最终 PropertyNames 805（CR30001 +4、CR30002 -2），CR30002 另同步 T/E schema/part-types（本 CR 无键变更）。

## 6. 自动化测试与验收计划

### 6.1 结构/属性断言（扩展 `test_colorpicker.cpp` 或新探针内）

1. 首次打开（亮色主题）：创建 ColorPicker（C++/JSON/C ABI 路径至少覆盖本机与集成），设置主题（`ApplyTheme` 含 `dialog`/`button`/`edit-box`/`label`/`slider` 规则，颜色用高区分度常量），调用打开弹窗（C ABI/C++ 触发 `openPopup` 或鼠标点击）；断言弹窗子控件可访问状态：按钮背景/文本主题色、Hex EditBox 背景/边框/文本色、Label 主题文本色（非 `219,219,219` 默认灰）、Slider track/track-fill/thumb/thumb-border/label 色与主题声明一致——**测试访问方式**：沿用项目既有 `EditBoxTestAccess` 模式的测试友元 `ColorPickerTestAccess`（仅声明于 `include/ColorPicker.h`，定义在测试翻译单元，不新增公共函数/导出符号、不改 C ABI/Binding），读取内部 `m_dialog` 子控件/颜色状态，并配合像素探针双重验证；
2. 关闭期间切换主题 A→B→A：再次打开断言全部控件颜色立即为当前主题；打开期间切换主题断言首帧/下一帧即更新；
3. `setPresetLayout`/`setPresetColors` 触发 `recreatePopupContent()` 后断言新按钮/Hex/标签/Slider 仍按当前主题着色，预设色块颜色不被主题 `panel` 规则改写（`PresetCell` 色值保持），预览块仍为当前 Color 颜色；
4. `popup-bg` 优先级：布局/API 显式 `popup-bg=#123456FF` + 主题 `dialog` 背景不同色 + 主题 `color-picker { popup-bg: "#ABCDEFFF" }` → 弹窗背景为布局显式 `#123456FF`（`captureExplicitFromJson`/`replayExplicit` 生效）；**对象形式显式** `"popup-bg": {"r":18,"g":52,"b":86,"a":255}` 同样优先于主题并补打开态切主题回归；主题仅 `dialog` 背景无 `popup-bg` 且无显式 → 弹窗背景为 `dialog` 色（不被默认深色覆盖）；主题 `color-picker popup-bg` 且无显式 → 弹窗背景为 popup-bg 色；**上述场景在弹窗打开前与打开后切换主题两时点均需断言**（打开后切主题通过 Dialog 内部显式背景 `replayExplicit` 保持 popup-bg，不被 `dialog` 覆盖）；`dialog` 边框/按钮仍按主题；
5. 既有 ColorPicker 测试回归：`test_colorpicker`、`test_cr_colorpicker_readback`、`test_cr_dialog_button_order`、`test_cr_embedded_dialog`、焦点/确定取消/表达式（`allow-expression`）等全部通过；**无主题外观与旧版完全一致（保留 Slider 深色 track 兜底）**；

### 6.2 像素探针（`test/test_cr_colorpicker_popup_theme.cpp`）

- 统一窗口尺寸/背景/字体/缩放；`UICornerstone_CaptureRect`/`CaptureControl` 读取展开弹窗区域像素（弹窗在 BENCH 顶层，可用 `UICornerstone_CaptureRect` 按 popup 绝对 rect 采样或捕获整窗）；主题 A/B 使用高对比纯色：`dialog` 背景/边框、`button` 背景/文本、`edit-box` 背景/边框/文本、`label` 文本、`slider` track/track-fill/thumb/thumb-border；坐标由 ColorPicker 弹窗常量布局（`ConstDef::COLORPICKER_*`）与 `getDrawRect` 计算；运行 `auto=5`+timeout。
- 用例：
  1. 亮色主题首次打开：弹窗背景/边框像素为 dialog 主题色；确认/取消按钮内部为 button 背景（非旧暗色）；Hex EditBox 内部为 edit-box 背景/边框；`#`/`R/G/B/A` 文本区域采样到主题文本色（或至少无 `DEFAULT_TEXT_NORMAL_COLOR` 默认灰且与主题 label 色一致）；Slider track 为主题 track 色、thumb 边框为消费主题色；预览块/预设色块为原色；
  2. 暗色主题首次打开：各区域按暗色主题色绘制，与旧暗色默认区分（主题选不同于默认的高对比色）；亮→暗/暗→亮切换后首次/再次打开像素更新；
  3. 弹窗打开态主题切换：打开弹窗后切换主题（`dialog` 背景与 `popup-bg` 明显不同色），覆盖（a）布局显式/主题 `color-picker popup-bg` → 弹窗背景保持 popup-bg、（b）无 popup-bg → 使用 `dialog` 背景；断言下一帧弹窗背景/边框/按钮/Hex/标签/Slider 像素全部更新且无先被 `dialog` 覆盖的最终错误色；
  4. 缓存弹窗：打开→关闭→切换主题→再打开，断言新主题像素（无旧主题残留）；
  5. `recreatePopupContent`（改 `presetLayout` 触发重建）后立即/再打开像素正确；`popup-bg` 优先级像素（dialog 主题背景 vs popup-bg 显式/主题色，含 `{r,g,b,a}` 对象显式形式）；
  6. 三后端 Debug/Release 六组合通过；`test_release_binding_probe` 增加 `popup-bg` + 主题重开断言（Binding 路径）。
- 运行矩阵：新探针 + `test_colorpicker` 在 SDL3/SFML/raylib Debug/Release 六组合通过；全量 SDL3 Debug 回归通过；tools ctest 79/79 可行（新增布局自动纳入 layouts_strict）。

### 6.3 发布交付

- 实施验收后 `make_release.bat` 更新 `release/`，同步设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`，记录文件差异/DLL 哈希与 `check_release_headers.py --submodule-root` PASS 805（本批最终；本 CR 不改键））；requirements 镜像登记引擎 closed；设计器移除 `DialogFocus::refreshOpenColorPickerPopups` 弹窗轮询兜底，回归亮/暗弹出着色、表达式/焦点/确定取消与 auto=2/发布包后置设计器 closed。

## 7. 用户手册、示例与截图计划

- `docs/controls/colorpicker.html`：
  - 说明弹窗子树惰性构建并自动应用当前主题（首次打开/重建/主题切换后缓存打开均生效），无需宿主轮询 `RefreshResponsiveTheme`；
  - 说明内部 `#`/`R/G/B/A` Label 与 Slider 由主题 `label`/`slider` 规则着色；无主题保留 Slider 原始深色 track 兜底（主题可覆盖）；预览色块/预设色板保持颜色语义不随 `panel` 主题变化；`popup-bg` 显式支持字符串与 `{r,g,b,a}` 对象；
  - 说明 ColorPicker 内部控件本批仅支持主题规则着色，不提供逐实例 `x-embedded-control`/GetPtr 显式部件（审计见 CR30002 §2.5，后续独立 CR 评估）；
  - 说明 `popup-bg` 与 `dialog` 主题背景优先级（显式/主题 `color-picker popup-bg` 优先于通用 `dialog` 背景；主题应在所需时声明 popup-bg）；
  - 提供最小亮/暗主题 JSON/代码示例与截图复现命令。
- 截图（实际引擎渲染，统一窗口/背景/字体/缩放；布局/主题 JSON 入库并登记 `docs/assets/controls/README.md`）：
  - 保留 `colorpicker-overview.png`；复核/刷新 `colorpicker-popup.png`（如已有布局）、新增 `colorpicker-popup-theme-light.png` / `colorpicker-popup-theme-dark.png`（同 ColorPicker 布局仅主题 JSON 差异，展示弹窗/按钮/Hex/标签/Slider 主题色）；必要时补 `colorpicker-popup-recreated.png` 展示预设布局重建后仍主题化；
  - 可复现布局 `layouts/cr_colorpicker_popup_theme.json`（+ 亮/暗主题对象或内嵌 theme 变体）及 `manual_shots` 命令；`validate_layout --strict` 通过。
- `docs/appendix/properties.html`（ColorPicker `popup-bg` 说明）、`docs/appendix/declarative-syntax.html`/`binding.html`（示例如涉及）、`design/ColorPicker_Design.md`、`design/ColorPicker_LazyPopup_Design.md`、`README.md` 实施后同步；`docs/schema/declarative-ui.schema.json` 无本 CR 变更（与 CR30002 同批时由 CR30002 同步 schema/part-types）。

## 8. 验收对照（CR20261230003）

| CR 验收点 | 设计对应 | 验证 |
|---|---|---|
| 首次打开/重建/主题切换后弹窗子树按 `dialog/button/edit-box/label/slider` 主题着色 | §4.1 `applySubtree` + §4.2 调用点/代际缓存 | §6.1/6.2 首次/重建/切换像素与结构断言 |
| 内部 Label 不再默认灰硬编码阻断；Slider 可主题覆盖且保留视觉/无主题深色 track 兜底 | §4.3 保留 track/fill 无主题兜底、移除 Label 默认灰、themeEligible 保护色块 | §6.2 像素（无默认灰/主题 track 色） |
| 任意宿主无需额外 Refresh；旧缓存不保留旧主题 | §4.2 打开前 `applyPopupTheme(false)` + generation | 缓存关闭切主题再打开像素；C ABI 宿主无 Refresh 路径 |
| 既有焦点/确定取消/表达式测试不回归 | §3.2 非目标不改交互；§4.2 不重建 dialog | 既有 test 回归（§6.1.5） |
| 设计器可移除弹窗轮询兜底 | §6.3 交付同步 + 设计器回归 | 发布交付通道与设计器验收闭环 |

## 9. 设计器评审答复与剩余风险（2026-12-31）

1. **Slider track 无主题兜底（设计器已答复）**：**保留**原始 `setTrackColor(SColor(45,45,48,255))` 无主题兜底；主题 `slider` 规则/`applySubtree` 仍覆盖 track；无主题/旧工程暗色外观零变化（§4.3/§6.1.5 已更新）。
2. **`popup-bg` 优先级（设计器已接受）**：`color-picker popup-bg`/显式属性优先于 `dialog` 背景；无主题声明 `popup-bg` 时取 `dialog` 背景；与设计器四个主题均声明 `popup-bg` 一致；显式 `popup-bg` 同时支持字符串与 `{r,g,b,a}` 对象（与 CR30001 共享严格解析/显式采集辅助）。
3. **主题切换未声明 popup-bg 的旧值残留（设计器已接受）**：沿用 ThemeRuntime“未声明属性不重置”语义，文档说明即可。
4. **内部 Slider fill 语义（设计器已接受）**：按 CR 要求由主题 `slider` 规则统一着色（通道色仅作无主题兜底并允许被主题覆盖）；如需保留通道色另立需求。
5. **ColorPicker 内部控件内嵌部件（本批不纳入，审计登记）**：当前内部 Button/EditBox/Label/Slider/Panel 等无 `x-embedded-control`/GetPtr，仅主题规则可达；范围较大（懒构建/重建句柄、descriptor 回放、设计器部件行），本批先完成自动主题化并在用户手册注明“仅主题、不支持逐实例显式部件”，列入 CR30002 §2.5 全量内嵌控件审计并留待后续独立 CR。
6. **共享实现约束**：`applySubtree`/`isApplyingThemeRule`/`setInternalExplicitColor`/`eraseExplicit`/`forEachThemeChild` 与 CR30002/30004 在同一 `ThemeStyle.cpp` 合并实现；本 CR 不新增 ABI/Binding/PropertyNames/schema；与 CR30001/30002 同批最终 PropertyNames 805（本 CR 不改键）。

## 10. 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0 | 2026-12-31 | 初稿：只读核对 ColorPicker 惰性构建/重建/打开/内部 Label/Slider 硬编码与 ThemeRuntime 遍历；设计 `ThemeRuntime::applySubtree`、ColorPicker 首次/重建/打开主题代际应用、移除默认灰硬编码、保护色块 `themeEligible=false`、`popup-bg` 与 `dialog` 优先级；给出结构/像素/六组合/发布/文档/截图计划与待确认项；待独立文档检视与设计器/用户评审；未实施。 |
| v1.1 | 2026-12-31 | 吸收第 1 轮独立文档检视整改：①补齐布局显式 `popup-bg` 的显式覆盖采集（`captureExplicitFromJson` 加入 `kPopupBG`、`LayoutParser::parseColorPicker` 改走 `setColorProperty(kPopupBG,...)`），补充布局显式 + 主题 `color-picker popup-bg` + `dialog` 背景竞争测试，确保显式不被主题覆盖；②主题缓存戳由 generation 扩展为 runtime 指针+generation+activeMedia+variant（覆盖响应式刷新/上下文切换）；③`m_closedSwatch` 一并 `setThemeEligible(false)`；④更新 designer_theme_light 规则行号、测试访问方式明确为 `ColorPickerTestAccess` 测试友元（沿用 `EditBoxTestAccess` 模式）、修正 ThemeStyle 行；待第 2 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.2 | 2026-12-31 | 吸收第 2 轮独立文档检视阻塞整改：新增“弹窗打开期间切换主题” `popup-bg` 保持机制——把 `m_popupBGColor` 作为 ColorPicker 对内部 Dialog 的内部显式背景覆盖登记 ThemeRuntime（新增内部 `setInternalExplicitColor/eraseExplicit`），`setPopupBGColor`/`ensurePopupBuilt`/`applyPopupTheme` 同步登记，Dialog 的 `replayExplicit` 在 `dialog` 规则后回写，析构清理；无论 bench 遍历顺序打开态切主题均以 popup-bg 优先、无 popup-bg 时用 dialog 背景；新增打开态切主题三子例测试与像素断言；更新 §2 行号（ensurePopupBuilt 105-138、recreatePopupContent 140-156）、§4.4/§4.5/§5/§6.1/§6.2；待第 3 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.3 | 2026-12-31 | 吸收第 3 轮独立文档检视非阻塞整改：§2 行号修正 Dialog `recreateButtons` `579-595`、`createHexInput` `373-426`、`createSliders` `428-504`；§4.4 析构清理条件明确为 `m_dialog && m_dialog->getContext() && m_dialog->getContext()->themeRuntime` 后再 `eraseExplicit`；删除 §11 末尾过期“待第 2 轮…”占位行；待第 4 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.4 | 2026-12-31 | 吸收第 4 轮独立文档检视非阻塞整改：§11 第 3 轮记录层级统一为顶层条目；第 2/3 轮阻塞（Dialog 内部显式 popup-bg 覆盖、行号、析构清理条件）复核通过；待第 5 轮独立文档检视与设计器/用户评审；未实施。 |
| v1.5 | 2026-12-31 | 记录**第 5 轮独立文档检视通过（无阻塞）**结论与状态同步；吸收非阻塞文字澄清（不改变技术方案）；可提交设计器与用户评审（CR20261230002 另需评审决策方案 A/B/C 与 D1-D6）；未实施。 |
| v1.6 | 2026-12-31 | 按设计器评审意见（`Temp/CR20261230001-004_31001_设计评审意见.md`）修订：①阻塞 1——`captureExplicitFromJson` 对 `popup-bg` 与 CR30001 共享严格颜色解析/显式采集辅助，同时支持字符串（`#RGB`/`#RRGGBB`/`#RRGGBBAA`）与 `{r,g,b,a}` 对象；`LayoutParser::parseColorPicker` 走统一严格解析；§4.4/§6.1.4/§6.2 增加对象形式显式 `popup-bg` + 主题竞争与打开态切主题断言；②Q1 改为**保留 Slider 深色 track 兜底**（主题可覆盖；无主题外观零变化），§4.3/§4.5/§5/§6.1.5/§9 同步；③Q2-Q4 记录设计器接受；④ColorPicker 内部控件本批不纳入内嵌部件，登记 CR30002 §2.5 审计与用户手册说明（后续独立 CR）；⑤`applySubtree` 等共享能力统一实现口径写入 §4.1/§5/§9；⑥PropertyNames 批次 805（本 CR 不改键）；设计器快速确认复核通过（无阻塞）；待用户评审；未实施。 |

## 11. 独立文档检视记录

- **第 1 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（另若干非阻塞建议）；已整改并升 v1.1（见修订记录）：
  - 阻塞：布局显式 `popup-bg` 未被 `captureExplicitFromJson` 采集且解析直调 `setPopupBGColor`，主题 `color-picker { popup-bg }` 会覆盖显式值 → §4.4 增加显式采集/解析走 `setColorProperty(kPopupBG,...)` 方案与三组优先级测试，§5 增加 `LayoutParser.cpp`/`ThemeStyle.cpp` 行，§6.1.4 测试更新；
  - 非阻塞：主题缓存戳增加 runtime 指针/activeMedia/variant；`m_closedSwatch` 标记 `themeEligible=false`；designer_theme_light 规则行号补全；测试访问明确 `ColorPickerTestAccess` 友元模式；ThemeStyle 行补充 `captureExplicitFromJson`。
- **第 2 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（1 阻塞 + 非阻塞）；已整改并升 v1.2：
  - 阻塞：弹窗打开期间切换主题时 `dialog` 规则背景会覆盖 `popup-bg` → §4.4 定稿将 `m_popupBGColor` 作为 ColorPicker 对内部 Dialog 的**内部显式背景覆盖**登记 ThemeRuntime（新增内部 `setInternalExplicitColor/eraseExplicit`），`setPopupBGColor`/`ensurePopupBuilt`/`applyPopupTheme` 同步登记，Dialog `replayExplicit` 在 `dialog` 规则后回写，析构清理；测试新增打开态切主题三子例（布局显式/主题-only popup-bg/无 popup-bg 仅 dialog）与像素断言；
  - 非阻塞：§2 行号修正 ensurePopupBuilt `105-138`、recreatePopupContent `140-156`；§4.5 边界表/§6.2.3 像素补打开态切换断言；§5 增加 ThemeStyle 内部显式接口行、ColorPicker 析构清理；
- **第 3 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（仅全局过期占位行 + 本 CR 非阻塞）；第 2 轮阻塞（Dialog 内部显式 popup-bg 覆盖）经源码核对可行并复核通过；已整改并升 v1.3：删除过期占位行；修正 Dialog/createHexInput/createSliders 行号与析构清理条件；待第 4 轮全新独立只读文档检视确认；未实施。
- **第 4 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **有阻塞问题**（2 项全局/其他文档阻塞，本 CR 无阻塞；第 3 轮非阻塞整改与源码行号/析构条件复核通过；另非阻塞：§11 记录缩进层级统一）；已整改并升 v1.4：§11 第 3 轮记录改顶层条目；待第 5 轮全新独立只读文档检视确认；未实施。
- **第 5 轮独立文档检视（2026-12-31，全新只读会话）**：结论 **通过（无阻塞）**；确认第 2–4 轮整改（Dialog 内部显式 popup-bg、行号、清理条件、记录层级）闭环；可提交设计器与用户评审；正文无技术变更，仅同步评审状态/版本为 v1.5；未实施。
- **设计器评审（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md`）**：需修订（1 阻塞：布局显式 `popup-bg` 的对象 `{r,g,b,a}` 形式未被 `captureExplicitFromJson` 采集；待确认项答复 Q1 建议保留 Slider 深色 track 兜底，Q2-Q4 接受）；已按意见修订为 v1.6（见修订记录）；设计器快速确认复核通过（无阻塞）；待用户评审；未实施。
- **设计器评审后第 1 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无阻塞）**；未发现阻塞级事实/内部矛盾，`popup-bg` 对象显式采集/Q1 保留兜底/Q2-Q4 接受/ColorPicker 内嵌后续 CR 已落实；非阻塞事实/笔误（设计器主题行号 `color-picker :144-146`、`dialog :205-207`；§6.2.5 补对象形式像素说明）已在本轮同版本修正；待第 2 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 2 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无阻塞）**；设计器评审要求与第 1 轮修正均已核对通过，本 CR 无内容问题；待第 3 轮独立文档检视复核与设计器快速确认；未实施。
- **设计器评审后第 3 轮独立文档检视（2026-12-31，全新只读会话，v1.6）**：结论 **通过（无问题）**；设计器评审意见与 Q1–Q4 答复/ColorPicker 内嵌后续 CR 说明全部落实，无阻塞级事实错误或记录不一致；可提交设计器快速确认与用户评审；未实施。
- **设计器快速确认复核（2026-12-31，`Temp/CR20261230001-004_31001_设计评审意见.md` §十）**：结论 **通过（无阻塞）**；5 份修订版设计文档及 requirements/history 符合评审意见，可提交用户评审后启动实施；本 CR 设计内容无变更；待用户评审；未实施。

## 实施与验证记录（2027-01-01）

- 用户批准实施；按 v1.6 完成：`ThemeRuntime` 新增共享 `applySubtree`（隔离/恢复 CSS 继承集合、clearThemeShadowStates + base/variant applySet + inheritPass）、`isApplyingThemeRule`、`setInternalExplicitColor` 与 `eraseExplicit`；`captureExplicitFromJson` 直接颜色列表加入 `popup-bg` 并共享 StrictColor（支持 `#RGB`/`#RRGGBB`/`#RRGGBBAA`/`{r,g,b,a}` 对象）；`LayoutParser::parseColorPicker` 的 `popup-bg` 严格解析后走 `setColorProperty(kPopupBG)`；`ColorPicker` 新增缓存戳字段（runtime 指针/generation/activeMedia/variant）、`applyPopupTheme(force)`（`recreatePopupContent` 末尾 true、`openPopup` 打开前 false）、`syncDialogBGOverride`（内部显式背景覆盖 dialog `background`）、析构先 `eraseExplicit` 再清理；移除 Hex/Slider 标签硬编码默认灰，保留 Slider 深色 track 兜底（45,45,48），`PresetCell`/预览/关闭色块 `themeEligible=false`；`setPopupBGColor` 登记显式覆盖。
- 测试：新增 `test/test_cr_colorpicker_popup_theme.cpp`（30/30：无主题默认灰/Slider 深色兜底、亮色首次打开弹窗/按钮/Hex/标签/Slider 主题化、缓存关闭切主题重开更新、仅 dialog 背景（无 popup-bg）、布局显式 `popup-bg` 字符串/对象优先于主题及 dialog、打开态 dialog-only 背景与主题-only popup-bg、打开态切主题显式保持与子控件更新、`setPresetLayout` 重建仍主题化、色块 themeEligible 保护）。
- 文档/截图：`docs/controls/colorpicker.html` 主题化说明/`popup-bg` 优先级/内部控件仅主题说明；`colorpicker-popup-theme-light.png`/`-dark.png` 实际引擎截图与布局/探针布局入库；`docs/appendix/declarative-syntax.html` 颜色声明说明同步。
- 验证：SDL3 Debug 全量回归 105 OK / 0 FAILED；tools ctest Debug/Release 84/84；三后端 Release 发布 + 子模块同步；headers PASS 805；DLL md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
- 独立代码检视：第 1 轮（2027-01-01，全新独立只读会话）结论 **通过（无阻塞）**，提出非阻塞项 F1–F7；本 CR 相关整改：
  - F1 `ThemeStyle`/`LayoutParser` 颜色解析与 validator 颜色对象 `a` 校验统一严格口径。
  - F5 `test_cr_colorpicker_popup_theme` 增至 30/30（新增打开态 dialog-only 主题切换、主题-only `popup-bg` 用例）；F6 内部设计文档实施同步说明。
  - F1 严格颜色解析/校验统一：`SColor::fromHex` 3 位 `#RGB` 改逐位双写；`EmbeddedConfig`/`ThemeStyle` 颜色值与 `LayoutParser` `box-shadow`/`parseColor` 统一走 `StrictColor`（拒绝 `#RGBA`/非法分量）；`LayoutValidator`/`ComponentValidation` 颜色对象校验 `r/g/b`/可选 `a` 为 0..255 整数并拒绝越界。
  - F5/F6 测试与文档：测试计数/覆盖、README/设计实施记录与手册/schema 描述已按实际覆盖订正（`numericupdown.html` 箭头 3+4 键、schema `#RGB`、内部设计文档实施同步说明）；validator 负例夹具补充 `#RGBA` 与对象 `a` 类型/越界。
  - F7 残余：ComboBox 重建保留滚动偏移已修；TreeView `scaleX` 横条占位既有问题、UIContext 过期弱引用清理、LayoutParser warning 按次去重登记为后续低优先级，不在本批改动范围。
  - 修复后复测：`test_cr_colorpicker_popup_theme` 30/30；tools ctest Debug/Release 84/84；SDL3 Debug 全量回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）；`make_release` 重建三后端并同步 `release/`/子模块，headers PASS 805，release/子模块 `UICornerstone.dll` md5 一致 `cef1629f1103ba507aa7b43dd38c1463`。
  - 独立代码检视第 2 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；核验 F1–F7 整改、测试/文档/发布同步（306 文件零差异、headers 805 PASS、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`、docs/release docs 199 文件一致）均符合事实；非阻塞建议 4 项已处置：requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>`（Release 重建并重同步验证）、`make_release` 既有批处理回显噪声记录。
  - 独立代码检视第 3 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无问题）**；确认第 2 轮 4 项非阻塞建议全部落实、`StrictColor.h` 修改后 clean rebuild 并重同步、最终 Release 哈希与同步一致（release/子模块 306 文件零差异、headers 805 PASS、docs/release docs 199 文件一致、DLL md5 `cef1629f1103ba507aa7b43dd38c1463`）、文档/requirements/history 记录一致且无 `5fb` 旧哈希残留。
- 设计器代码检视整改记录（2027-01-01）：
  - 设计器检视确认本 CR 通过；无功能阻塞；
  - 非阻塞 #1：自动像素探针缺口已在实施记录明确——结构/颜色读回断言（30/30）覆盖交互与主题语义，弹窗实际外观由实际引擎截图 `colorpicker-popup-theme-light.png`/`-dark.png` 手工验证替代，自动化像素采样登记后续按需补齐；
  - 非阻塞 #3：共享 `ThemeRuntime::applySubtree` 增加异常安全恢复（见 Common 处置）。
  - 设计器代码检视（2027-01-01，`D:/GitSpace/CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）：结论 **1 项阻塞（CR20261230002 B1）**，其余 CR 通过；非阻塞建议若干。共性处置：
    - ThemeStyle `applySubtree` 保存/恢复 `m_cssFontName/m_cssFontSize/m_cssTextNormal` 增加 try/catch 异常安全恢复（`src/ThemeStyle.cpp`）；
    - 全量 Debug 回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`），tools ctest Debug/Release 84/84；`make_release` 重建三后端并同步 `release/`/设计器子模块，最终哈希 `UICornerstone.dll` `cef1629f1103ba507aa7b43dd38c1463`（UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`），headers 805 PASS；
  - 独立代码检视第 4 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；确认 B1 修复与 6 组滚轮回归断言有效（旧实现会失败）、非阻塞处置落实、测试计数 77/77 与 38/38、release 哈希/同步/headers/docs 一致；2 项非阻塞文档事实/措辞建议已修正：ListView 行子控件措辞精确化（越出数据视口或与滚动条带相交整体隐藏、对滚动条带非裁剪、跨表头边界由数据区裁剪显示）与 CR30002 非阻塞编号 `#4 ComboBox`；同步 `release/docs` 与设计器 submodule docs（199 文件零差异）。
  - 设计器交付复检/集成复验（2027-01-01，设计器 Temp 清单记录）：**通过（无阻塞）**；移除 DialogFocus 侧 ColorPicker 主题查询/刷新兜底，首次打开/重建自动主题化验证通过；设计器同步新交付物后 Debug/Release 重建零警告，auto=2 **1736/0**、auto=1/auto=3 通过，发布包重打包通过（exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`）；设计器项 closed。
  - 独立代码检视第 5 轮（2027-01-01，全新独立只读会话最终复核）：**通过（无阻塞问题）**；确认 2 项文档措辞/编号修正准确、`docs/`/`release/docs/`（199 文件）与 `release/`/设计器 submodule（除边界 3 项外 306 文件）零差异、`docs/schema`/`release/tools/schema` 一致、headers 805 PASS、最终 Release 哈希一致（`cef1629f1103ba507aa7b43dd38c1463` 等）、文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 测试表全角括号顺手补齐。
  - 状态：引擎项 closed（实施/验证/文档/schema/发布/子模块同步、设计器 B1 修复与第 1~5 轮独立代码检视闭环；设计器交付复检/集成复验通过（auto=2 1736/0、发布包重打包通过）；设计器项 closed，引擎项 closed。
