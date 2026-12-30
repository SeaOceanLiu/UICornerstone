# UICornerstone

<p align="center">
  <img src="docs/assets/UICornerstone_Logo.svg" alt="UICornerstone Logo" width="200"/>
</p>

**UICornerstone** 是一个从零构建的跨后端 GUI 库，采用「核心库 + 后端插件」架构：核心实现全部与图形后端无关（渲染经 `RenderDevice / Texture / TextRenderer / InputBackend` 四层抽象），同一套代码可在 **SDL3**、**SFML**、**raylib** 三种后端上运行。

## 功能特性

- **四层后端抽象**：RenderDevice（绘制原语）、Texture（纹理）、TextRenderer（文本）、InputBackend（输入）——换后端零业务代码改动。
- **声明式 UI**：JSON 布局文件描述控件树、布局引擎（流式/锚点/网格）、事件绑定与主题样式，支持热加载。
- **CSS-like 主题**：`theme.styles/variables/variants/classes` + `media/containerQueries` 响应式条件；支持通用 `content-padding`、圆角、盒阴影（含 hover/pressed/disabled 状态规格与 `:hover`/`:pressed`/`:disabled` 状态选择器）、组件主题角色；旧 `colors/fonts` 主题保持兼容。
- **27 种声明式控件**：Label、Button、Image/Actor、Animation、EditBox、ComboBox、TextArea、CodeEditor（代码编辑器：可加载样式定义/span、行号 gutter、当前行高亮、只读与性能缓存，CR20261224001）、CheckBox、ProgressBar、Slider、ScrollBar、Panel、WinFrame、ColorPicker、Popup、ConfirmPopup、Dialog、MenuBar、NumericUpDown、Splitter、TreeView、ContextMenu、ListView（含单列 ListBox）、StatusBar、TabControl、Shape（图元+组合）；另有 HandleControl 手柄覆盖层。
- **WinFrame 内嵌部件**：`title-label` / `close-button` 声明式样式（字体/颜色/对齐/阴影），支持 create/recreate 回放与 `colors.close-button` 兼容别名（CR20261203005）。
- **Dialog/ConfirmPopup 按钮样式**：`confirm-button` / `cancel-button` 支持 text/rect/visible/colors/font/font-size/border-visible，open/recreateButtons 后保持 part rect；ConfirmPopup 仅 confirm（CR20261211002）。
- **组件实例 parts**：组件定义通过 `parts` 暴露直接子控件，实例按 part 名覆盖样式/声明属性；按实例根注册回放，多实例隔离（CR20261211003）。
- **运行时组件包与映射表（CR20261228001 / design/19 阶段 R）**：标准 `.ccomp.json` 可加载到每个 `UIInstance` 独立包作用域（未冲突导出自动原名默认绑定，多重同名跳过并诊断），可选稀疏 `.ccompmap.json` 映射表原子增量添加显式别名；解析优先级“内建控件 > 布局内嵌 `components` > 实例可见名 > 插件（v1 空）”，包内源组件名规范身份，支持布局内嵌模板/`parts[*].schema` 可见名与子视口隔离；核心严格校验复用 `ComponentValidation`（tools 共享叶 part 校验/占位符口径）、Unicode 15.0.0 名称白名单、SHA-256 内容指纹；新增 C ABI 4 操作 + 8 只读访问器 + 1 释放函数、Binding 封装与 DynamicApi 缺符号安全（用户手册见 docs/advanced/components.html 5.9.9）。
- **Binding 控件生命周期与回调槽修复（CR20261229001）**：`MakeControlWithInstance` 仅复用存活同实例包装（失效/weak 过期清缓存并用 `DebugValidateHandle` 拒绝未复用旧句柄，缺符号回退）；回调槽按 `(instance, handle)` 隔离并在 `Destroy()` 清理（活动槽延迟回收，支持事件派发回调内自毁）；`dispatchToChild` 派发期保活目标并在返回后校验附着（安全边界见 [docs/cpp-binding.html](docs/cpp-binding.html)）。
- **ListView 表头/数据分层裁剪与 `header-height=0`（CR20261229002）**：表头/数据区独立裁剪（数据行/网格/行子控件/编辑框滚动不覆盖表头），低高度表头跳过标题/箭头/阴影并 clamp 分隔线；`header-height=0` 为无内置表头、数据从 y=0 开始（负值/NaN/Inf 忽略），运行时列宽分隔线命中返回 -1、程序化列宽 API 保持可用（外部自绘表头完整示例与三张实际渲染截图见用户手册 4.13.12）。
- **嵌套组件部件**：组件目标 part 递归暴露子组件公开 parts，实例以 `{parts:{...}}` 深合并覆盖；每层仍限直接子控件，支持模板默认 parts 与 `{{prop}}`（CR20261213001）。
- **嵌套部件运行期重放**：组件根/内层根 recreate、target/父容器 detach/reattach、target id 变更/清空/恢复由 NestedPartStore 安全重放；id 冲突拒绝，target 缺失保留配置并 warning 一次；同 id replacement 由 C19 六顺序回归固化（CR20261213002/14001）。
- **模板根 / Panel 部件**：`parts` 支持 `$root` 模板根和直接子 Panel 叶目标，首版字段 `colors`/`border-visible`/`box-shadow`；叶 part 类型/字段由 `docs/schema/part-types.json` 注册表统一约束（CR20261214003/14004）。
- **叶 part 类型扩展**：在 label/button/panel 基础上开放 `check-box`/`edit-box`/`image`/`animation`/`shape`/`slider`/`numeric-up-down`/`combo-box`/`text-area`/`progress-bar`/`color-picker`；Button part 支持 `alignment`；注册表 version 2 驱动字段/颜色组态/枚举/加载字段（CR20261215001/15002）。
- **placeholder 颜色跟随正文色（CR20261215003）**：EditBox / TextArea / ComboBox / NumericUpDown（含叶 part）的 placeholder 复用 `colors.text.normal`：默认正文色 `#DBDBDBFF` 未定制时保持默认灰 `#808080FF`；显式正文色取 RGB + alpha 55%（`#RRGGBB8C`，字节域整数舍入），主题晚应用跟随且显式 `colors.text` 受保护；TextArea 补齐多行 placeholder（`\n`/`\r\n` 分行、保留空行、首版不 word-wrap、超宽裁剪）；不新增 `placeholder-color` 字段。
- **组件实例整体缩放（CR20261216001）**：模板根 `type:"panel"` 且有有限正设计尺寸 `D=rect.w/h` 的组件实例按实例外框 `R` 推导整体缩放 `S = parentScale × t × R/D`，模板内部/百分比按 `D` 布局后整体视觉/命中缩放（`R×t`），嵌套相乘；外部 `GetRect`/父布局始终为 `R`；非 Panel/设计尺寸非法走旧行为回退、validator 报 ERROR（透明 Panel 包装）；新增运行期 C ABI `SetControlScale/GetControlScale` 与 Binding `SetScale/SetScaleX/SetScaleY/GetScaleX/GetScaleY`（两轴原子校验、Get 本地 t、旧 DLL 缺符号安全），不新增 schema/PropertyNames 字段；普通容器改外框不自动缩放子控件；通用圆角/边框/阴影按复合缩放 `min(sx,sy)` 统一缩放，`scale=1` 视觉不变。
- **TabControl 尾部槽与悬浮溢出滚动（CR20261223001 / CR20261223003）**：`tabs[].trailingControl`（递归控件 JSON，布局 `leading → title → trailing`，声明式默认 interactive=1 抑制切页）；新增 C ABI/Binding `TabSetTabTrailingControl/Interactive`（旧 DLL 缺符号返回 false；同实例有效句柄校验）；多页签总尺寸超出页签条时保持自然尺寸并在页签条内缘显示 5 逻辑 px 直角悬浮滚动条（Top 下缘 / Bottom 上缘 / Left 右缘 / Right 左缘，不占布局，与标题/槽留约 3 逻辑 px 间隙）；默认隐藏，悬停整个页签条/页签条内滚轮/拖动滑块时显示（拖动移出页签条/控件仍保持，松开/取消按状态复位，无定时器）；轨道复用 `tab-hover-background`，滑块使用 `tab-scrollbar-thumb-color`（原选中指示条色键硬改名并全链删除、无别名）；隐藏只跳过绘制，5 逻辑 px 命中带与事件优先级不变；支持滑块拖动、轨道按一页视口步进、页签条滚轮 48 逻辑 px/格（scrollY 优先、溢出消费无溢出透传，不切页/不置 pressed/不污染焦点）；当前页在点击/键盘/程序化/增删/改标题/重排/resize/字号/槽变化后 ensure-visible，手动滚动可暂滚出当前页；槽与标题绘制/命中裁剪到页签条视口、Tooltip 可用宽按缩放后屏幕坐标扣除 trailing；`TabGetItemRect` 返回应用滚动后的视觉局部矩形；OS 窗口失焦取消滚动拖动；无溢出布局/视觉逐像素保持一致。
- **TabControl 去选中指示条与配色梯度（CR20261223003）**：删除四方向 3px 选中指示条绘制，选中态由 `tab-selected-background` + `selected-text` 区分且选中页签 hover 时保持选中优先；暗色默认常态 `#25252A` → 悬停 `#2F3038` → 选中 `#3D4050`、`selected-text #EBEBEB`、滑块 `#007ACC`；亮色参考 `#E8ECF2` / `#D6DDE7` / `#1677FF` + 白字（引擎不自动切换亮暗，主题/宿主显式配置）。
- **TabControl 颜色键硬改名（CR20261223003）**：原选中指示条色键 → `tab-scrollbar-thumb-color`（原选中指示条色常量删除、`kTabScrollbarThumbColor` 新增）；schema/validator/LayoutParser/属性默认/布局/测试/文档/release/submodule 全链同步；旧键在 strict schema 报未知属性、C ABI/属性 API 返回 0；旧 `.csd` 由设计器一次性脚本清理，运行时不保留兼容/别名。
- **焦点环按输入来源显示（CR20261223002）**：默认 `focus-ring-always-visible=false`（由 true 调整），仅键盘导航/激活（Tab/Shift+Tab、方向键、Home/End、PageUp/PageDown、Ctrl+Tab、Enter/Space）显示焦点环；指针按下（MouseDown/FingerDown）隐藏同窗口/实例 owner+子视口实际持有焦点的环但不改变焦点归属/回调；Move/Up/Wheel/TextInput/修饰键/字符/F 键等为中性；`show-focus-ring=false` 始终关闭（最高），显式 `focus-ring-always-visible=true` 常显覆盖；`focusControl(ctl)` 固定默认 `byKeyboard=false`，新增 `focusControl(ctl, byKeyboard)` 显式重载，已聚焦刷新来源不重复 `onFocusGained`；不新增 Button/CheckBox/ComboBox（含只读箭头）指针点击焦点转移；禁用仅隐藏环保留焦点对象；保持窗口 FocusLost 既有清焦点/回调生命周期；无新增 C ABI/Binding/PropertyNames/schema 键。
- **菜单 / 右键 / 状态栏事件**：MenuBar 菜单项支持 `events.onClick`；独立 ContextMenu 支持声明式 `items[]` 与 `context-menu-id` 延迟目标绑定（目标/菜单顺序无关、多目标共享、销毁/reload 解绑、与内嵌 `context-menu` 共存时显式 ID 优先；CR20261211005），外框随内容自动同步且 `rect` 持久化位置——显式 `rect`/`SetRect` 后为绝对定位，设计态 `visible=1` 与重复显隐均不会被视口居中重置，`show(x,y)` 才做视口钳制；StatusBar 支持 `items[].events.onClick`；任意控件可通过 `context-menu` 键或 `SetPtr("context-menu")` 绑定右键菜单（子控件优先、父兜底）。
- **窗口控制**：创建期 `Hidden`/`Borderless`/`NoShadow`/`Utility`，运行期显示隐藏、AlwaysOnTop、Foreground；跨后端能力按矩阵降级（NoShadow/Utility 仅 SDL3，Utility Windows 任务栏隐藏）。
- **纯显示控件右键目标**：LuotiAni/Actor 绑定 `context-menu` 后按 `getDrawRect()` 矩形命中，普通事件仍不参与命中；HandleControl V1 不支持右键菜单。
- **Dialog 按钮顺序**：`button-order=cancel-confirm`（默认，取消左/确认右）/ `confirm-cancel`（确认左/取消右，Windows/KDE 风格）；显式 rect 优先，运行期 `confirm-visible` 支持隐藏/恢复。
- **布局弹窗生命周期**：LayoutParser 创建的 Popup/Dialog/ConfirmPopup/ContextMenu 由实例布局池保活；close 后可重复打开，DestroyControl 真正释放并递归清理子树弹窗；重复 LoadLayout 清理旧布局且保留 C ABI 手工池。
- **Splitter 光标 owner 仲裁**：进入/离开/禁用/隐藏/拖拽释放均正确恢复或保持 resize 光标，不覆盖其它自定义光标控件。
- **Splitter linked 组边界与布局模式**：无布局时保持 second 原右/下边界（组边界，不强制 parent 边缘）；`linked-layout-mode` 只读区分 manual/flow/priority；`stretch-x`/`stretch-y` 跨轴-only anchor；Priority 下禁用 linked 自动拉伸。
- **LuotiAni 动画引擎**：基于 JSON 关键帧描述（translate/scale/rotate/opacity/visible + 缓动与轨迹），支持多实例共享烘焙帧数据；`animation-ended` 非循环结束一次，布局 `events.onAnimationEnded` 可直接导出。
- **Slider 方形/圆形手柄**：`thumb-shape=square`（默认）/ `circle`；圆形取短边保持正圆，缓存网格绘制，拖拽不重建。
- **Actor 图片系统**：控件可绑定多状态图片（normal/hover/pressed/disabled），支持缩放模式/锚点/透明度/匹配父矩形；LuotiAni 每帧动画即为一个帧 Actor。
- **三种集成方式**：C ABI 动态库（纯 C 调用）、C++ Binding（现代 C++ 封装）、核心 + 后端源码混合编译。
- **通用拖拽框架（P0-94）**：控件级 `draggable`/`droppable` 注册、语义化载荷与落点（tree 节点/list 行/tab 页自动填充）、`drag-start`/`drag-over`/`drop`/`drag-end` 事件与默认视觉；`reorderable` 一行开启 tree 换序·换父 / list 行 / tab 页内置换序（`reordered`/`tab-reordered`）。详见 [5.7 拖拽框架](docs/advanced/drag-drop.html)。
- **通用 Tooltip（CR20261127004/29003）**：截断文本自动提示 + 控件级 `tooltip` 属性 + 显示前 Provider（`SetTooltipProvider`），支持主题 padding/子视口合成。
- **多实例 / 多视口**：一个进程多个独立 UI 实例、多窗口与子视口渲染（按后端能力位条件化）。
- **焦点系统**：Tab 环、焦点边界（WinFrame 内循环）、Ctrl+Tab 焦点作用域切换、焦点环绘制。
- **高 DPI**：内置 `dpiScale` 机制，布局与渲染自动适配。

## 架构总览

| 层 | 职责 | 目录 |
|---|---|---|
| 核心库 | 控件树、事件系统、焦点管理、布局引擎、JSON 解析、动画引擎 | `include/` + `src/` |
| 后端插件 | SDL3 / SFML / raylib 各自的窗口、输入、渲染适配 | `src/backend/` |
| C ABI | 纯 C 接口：实例管理、布局加载、控件工厂、属性系统、回调 | `include/UICornerstoneAPI.h` |
| C++ Binding | 类型安全封装：`UICornerstone`、`Control`、`Event` | `binding/` |
| 样例与测试 | 4 种集成模式样例、全量自动化测试 | `samples/`、`test/` |

![UICornerstone 分层架构图](docs/assets/architecture.svg)

支持 **SDL3 / SFML / Raylib** 三种渲染后端，提供 C ABI 接口可被纯 C / C++ / 动态加载等多种集成方式调用；另附 **C++ Binding**（`binding/`，纯动态加载封装）与 7 个可直接修改的 C++ Binding 样例程序。

## 环境要求

- Windows 10+
- Visual Studio 2022（需包含"使用 C++ 的桌面开发"工作负载）
- CMake 3.16+

## 多实例 / 多视口

UICornerstone 支持单进程内创建多个独立窗口实例：

- **多实例**：`UICornerstone_CreateInstance` 每调用一次即创建一个独立实例（独立的窗口、事件队列、控件 ID 表、Action 表、资源根目录、焦点管理器）；各实例互不干扰，句柄不可跨实例混用
- **多视口**：`UICornerstone_CreateViewport` 在既有实例内创建共享同一后端的子视口；焦点系统支持 Tab 环内导航与 **Ctrl+Tab 跨视口跳转**（焦点智能路由到最近实例）
- **后端能力位**：`UICornerstone_GetBackendCapabilities` 返回 `UICORN_BACKEND_CAP_*` 位组合（`MULTI_WINDOW`/`RENDER_TARGET`/`CLIP_RECT`/`READBACK`），调用方据此决定行为。**raylib 为单窗口架构**（内部全局只跟踪最近创建的窗口，预编译 DLL 无源码不可修补），声明**不含 `MULTI_WINDOW`**——多实例下仅首个实例有真实窗口，其余为 headless（`Window::isHeadless()`），对其渲染会串扰到主实例窗口（内容闪动）；多窗口渲染前须查能力位条件化（sdl3/sfml 四能力全有，不受限）。详见 [后端抽象设计文档 §20](design/BackendAbstraction_Design.md)
- 生命周期：实例销毁自动清理后端窗口与渲染设备；日志以 `[Instance_N]` 前缀区分实例
- 详见 [C ABI 多实例支持改造设计](design/CABI_MultiInstance_Design.md)，实测用例 `test_multi_instance_cabi`、`test_multiviewport_cabi`（K1-K8 三后端全过）、`test_multiinstance_visual_cabi` / `test_multiviewport_visual_cabi`（视觉状态断言）

## LuotiAni 动画引擎（"洛蒂"）

LuotiAni 是内置的关键帧动画引擎，采用"JSON 描述 → 一次性烘焙 → 按帧播放"三段式流水线：

![LuotiAni 三段式流水线](docs/assets/luotiani_arch.svg)

- **运行时零插值**：所有帧在加载时全部烘焙为贴图，播放只做跳帧，CPU 开销极低
- **动画能力**：多图层（每层一张贴图 + 关键帧）、平移/缩放/旋转/透明度/可见性操作、`loop` 循环、`frameRate` 帧率
- **绑定方式**：Button 的 `animation` 属性、JSON 布局 `luotiAni` 节点、C ABI `UICornerstone_CreateAnimation`
- **资源引用**：动画描述（`path`/`animation`）与帧图 `src` 均支持 `provider:` 资源 ID（内存 provider 加载；未注册键经文件系统回退并记录日志——P0-78/P0-79）
- **多实例共享**：`LuotiInstance` 共享同一份帧数据多路播放，内存只存一份
- 视觉校验工具：`test_aniviewer <动画.jsonc> [loop=0|1] [auto=<秒>] [vsync=0|1]`（任意顺序），窗口覆盖层实时显示设定/实际 fps
- 详见 [LuotiAni 动画开发手册](design/LuotiAni_DevGuide.md)

## Actor 图片系统

Actor 是控件可绑定的图片素材（`Actor → Material`）：

- **多状态外观**：Button 等控件每种状态（normal/hover/pressed/disabled）可挂独立 Actor
- **属性**：`image`（文件或资源）、`match-parent-rect`（匹配父矩形）、`alpha`（透明度）、`scale-type`/`anchor`（缩放模式与锚点）
- **绘制次序**：Actor 图片位于控件背景之上、标题文字之下
- **帧 Actor**：LuotiAni 每帧画布即一个帧 Actor（`make_shared<Actor>(this, true)`），随帧号切换贴图

## 快速开始

### 克隆仓库（包含所有依赖）

```bash
git clone --recursive https://github.com/SeaOceanLiu/UICornerstone.git
cd UICornerstone
```

### 编译全部（SDL3 后端，默认）

```cmd
build_scripts\build.bat sdl3
```

### 编译并运行某个测试

```cmd
build_scripts\build_test.bat test_label
cd build\sdl3\test\Debug
test_label.exe
```

### SFML / Raylib 后端

```cmd
build_scripts\build.bat sfml
build_scripts\build.bat raylib
```

输出目录：`build\{sdl3|sfml|raylib}\test\Debug\`

### C++ Binding 与样例

```cmd
cmake --build build\binding --config Debug
```

输出：`build\binding\Debug\`（`UICornerstoneBinding.lib` + 7 个样例 exe + 运行所需核心/后端 DLL）。

## 首个应用：5 分钟快速上手

UICornerstone 提供 4 种集成模式的完整示例，详见 [用户开发教程](design/Tutorial.md)：

| 模式 | 示例 | 一句话说明 |
|------|------|-----------|
| **声明式 UI（JSON 布局）** | `hello_uicornerstone` | 写 JSON 字符串描述 UI，`LoadLayout` 自动解析 |
| **命令式 UI（C ABI 工厂函数）** | `sample_programmatic` | `CreateButton/CreateLabel` 代码创建控件 |
| **混合集成（核心 DLL + 后端源码）** | `sample_fromsource` | 核心控件在 DLL，后端源码编译进 exe |
| **显式 LoadLibrary** | `sample_loadlibrary` | `LoadLibrary + GetProcAddress` 完全运行时加载 |

构建示例：

```cmd
cmake --build build\sdl3 --config Debug --target hello_uicornerstone
build\sdl3_dll --config Debug --target sample_fromsource
```

所有示例输出到 `build/sample/<name>/<backend>/Debug/`。

### C++ Binding 样例（binding/samples/）

| 样例 | 说明 |
|------|------|
| `sample_cpp_hosted` | Hosted 模式：UI 托管循环，游戏逻辑嵌入回调 |
| `sample_cpp_embed` | Embedded 模式：UI 嵌入用户游戏循环 |
| `sample_cpp_multiview` | 单窗口两个子视口（Bench A/B），弹窗展示本视口输入 |
| `sample_cpp_multiinstance` | 双窗口独立实例双向通信（A 按钮 → B 标签），多窗口事件泵 + 能力位条件化渲染 |
| `sample_scale` | 缩放对照组：1x/2x 按钮/图片按钮/动画按钮 rect 断言 |
| `sample_viewport_scale` | 子视口缩放与坐标路由样例 |
| `sample_component_packages` | CR20261228001：实例级组件包 + 可选映射表加载示例（auto/backend 参数） |

构建/运行（`build\binding\Debug\` 下）：

```cmd
cmake --build build\binding --config Debug
sample_cpp_multiinstance.exe backend=sdl3      # 命令行选后端（缺省 sdl3）
sample_cpp_multiinstance.exe auto=4            # 无人值守冒烟（auto=<秒> 满时长自动退出，与标准测试同方案）
```

详见 [CppBinding_UserManual.md](design/CppBinding_UserManual.md)（用户手册）与 [CppBinding_Design.md](design/CppBinding_Design.md)（设计）。

## 可用测试

### 核心功能测试（所有后端均可编译）

| 测试名（文件名排序） | 说明 |
|----------------------|------|
| test_animation | 动画测试 |
| test_aniviewer | LuotiAni 视觉校验工具（加载 jsonc 播放，窗口覆盖层显示设定/实际 fps，支持 vsync/loop/auto 参数） |
| test_api | 纯 C 编写的 C ABI 全功能验证（7 种控件 + JSON 布局 + 事件绑定） |
| test_button | 按钮动画（LuotiAni 关键帧动画）测试 |
| test_checkbox | 复选框（三态）测试 |
| test_colorpicker | 颜色选择器测试 |
| test_cr_edit_undo_redo | CR20261226001：EditBox 系统一 Undo/Redo（合并/上限/快照/只读/派生/CodeEditor 增量/多视口 C ABI；三后端 Debug/Release **185/185**） |
| test_cr_text_tab_indent | CR20261226002/27001：TextArea/CodeEditor Tab/Shift+Tab 等宽显示列空格制表位缩进（属性/混合前导/UTF-8 规范化/中文宽字符=2列/重叠组合记号与 U+00AD/10k CJK 单行与 20k 行性能计数；三后端 Debug/Release **304/304**，Release 20k 行多行 Tab/Shift+Tab/undo 三后端 ≤100ms） |
| test_cr_code_editor | CR20261224001：CodeEditor 独立 code-editor 全链（样式定义/span、gutter/当前行/选区、只读/IME、确定性性能计数/后端文本对象缓存、C ABI/part-types；三后端 161/161） |
| test_cr_code_editor_large_selection | CR20261225001：CodeEditor 大文本程序化选区/光标/Ctrl+A/继承属性入口快速路径（161,097B / 2,524 行固定样本；C ABI/C++/只读 Ctrl+A；三后端 Debug/Release 74/74；Release 每项最大值 ≤100ms、Debug ≤500ms 硬门禁；其它 EditBox 派生控件默认路径回归与像素断言） |
| test_cr_theme_explicit_text | CR20261224002：主题显式覆盖排除 `text` 内容（resize/ApplyTheme/RefreshResponsiveTheme/变体/classes/ClearThemeOverrides 保留 CodeEditor 文本/span/选区/光标/滚动；布局颜色形内容不误采；显式文字色保护；EditBox/TextArea/ComboBox/ProgressBar 不回退；父主题继承；三后端 Debug/Release 107/107） |
| test_dialog | Dialog/Popup 弹窗测试 |
| test_cr_dialog_button_order | CR20261210001：Dialog button-order、显式 rect、confirm-visible 运行期布局 |
| test_editbox | 输入框测试（placeholder / 密码模式 / 禁用 / 2x 缩放 / TextArea 多行滚动与清除） |
| test_graphtool | 图形工具绘制测试（几何图元、线型、填充） |
| test_handlecontrol | HandleControl 句柄调整控件测试 |
| test_image | Image 图片控件测试（T1-T8） |
| test_label | 标签及标题栏按钮动画演示 |
| test_layout | JSON 布局解析基础演示 |
| test_layout_advanced | 高级布局：百分比、嵌套、对齐 |
| test_luotiani | LuotiAni 动画引擎测试 |
| test_menu | 菜单控件测试（MenuItem / MenuPanel / MenuBar） |
| test_multi_instance | 多实例隔离（静态链接，事件/Action/生命周期隔离） |
| test_multiviewport | 多视口 + 键盘跨视口导航（K1-K8，静态链接） |
| test_progressbar | 进度条动画测试 |
| test_cr_layout_popup_lifetime | CR20261211001：布局 Popup/Dialog/ConfirmPopup/ContextMenu 生命周期、reload、DestroyControl |
| test_cr_layout_animation_event | CR20261209001：布局 `events.onAnimationEnded` 导出绑定、sender/数值 id |
| test_cr_slider_thumb_shape | CR20261209002：Slider square/circle 属性、像素、非等比缩放与性能探针 |
| test_slider | 滑块控件测试（含刻度线/值标签） |
| test_splitter | 分割条控件测试 |
| test_treeview | 树控件测试 |
| test_winframe | 窗口框架测试（拖动、缩放、关闭按钮） |

### From-source / DLL 桥接测试（仅 `UICORNERSTONE_BUILD_DLL=ON` 模式）

fromsource 测试使用单源文件 + 编译定义区分后端，后端源码作为独立 TU 编译：

| 测试名 | 说明 |
|--------|------|
| test_fromsource_cabi | C ABI 编程式创建控件（Button/Label/CheckBox/EditBox/ProgressBar/Panel/Slider/ColorPicker...）+ 追加解析 CR20261226001 EditBox 撤销/重做/快照/焦点路由导出并做冒烟往返 + CR20261227001 JSON 布局中文等宽显示列 Tab 冒烟（TextArea/CodeEditor）+ CR20261229002 JSON `list-view header-height=0` 与程序化列宽冒烟 |
| test_cr_edit_undo_redo_cabi | CR20261226001：JSON 布局 + 真实事件通路覆盖新 EditBox C ABI 全部函数、无效/只读句柄、回调一次、快照指纹、多视口 owner/子视口焦点与 owner 实例操作子视口控件（三后端 Debug/Release，auto=5；Debug/Release **59/59**） |
| test_cr_text_tab_indent_cabi | CR20261226002/27001：JSON 布局 + 真实键盘事件通路覆盖 TextArea/CodeEditor Tab/Shift+Tab、中文等宽显示列/重叠组合记号/U+00AD/width 1/16/非法字节真实按键与 undo、C ABI SetBool/GetBool/SetInt/GetInt、非法值拒绝、主题显式优先（三后端 Debug/Release，auto=5；Debug/Release **262/262**） |
| test_dialog_cabi | JSON Dialog 颜色选择器（预设色 + RGB 滑块 + Hex 输入 + Dialog 确定/取消） |
| test_combobox_cabi | JSON ComboBox（10 个城市选项，选中回调验证） |
| test_numericupdown_cabi | JSON NumericUpDown（+/- 步进与回调验证） |
| test_splitter_cabi | JSON Splitter（分割条拖动与布局验证） |
| test_treeview_cabi | JSON TreeView（树节点展开/选中验证） |
| test_property_cabi | C ABI 通用属性系统验证（Set/Get 对称 + 边界条件） |
| test_multi_instance_cabi | 多实例隔离（CreateInstanceFromPlugin 动态加载，事件/Action/生命周期隔离；渲染按 `MULTI_WINDOW` 能力位条件化） |
| test_multiviewport_cabi | 多视口 + 键盘跨视口导航（K1-K8，动态加载） |
| test_multiinstance_visual_cabi | 多实例视觉状态（hover/焦点环跨窗口隔离、跨窗口内容传递、逆序销毁；raylib 渲染冒烟按能力位 SKIP） |
| test_multiviewport_visual_cabi | 多视口视觉状态（hover 隔离、弹窗视口内居中、右下视口 Popup 回归） |

所有测试均支持 `auto=<秒>` 无人值守参数（任意顺序）。近期新增的回归包括：

- `test_cr_edit_undo_redo`：CR20261226001 EditBox 系统一文本 Undo/Redo（连续单码点键入/退格合并、快照指纹、净零选区收敛、只读/禁用/派生控件边界、CodeEditor 增量计数、多视口 C ABI；**185** 项显式断言（含 T13 2MB 性能：Release SDL3 median 0.48–0.78ms / p95 0.53–1.08ms））。
- `test_cr_text_tab_indent`：CR20261226002/27001 TextArea/CodeEditor Tab/Shift+Tab 等宽显示列空格制表位缩进（tab-indent/tab-width 属性、严格 UTF-8 规范化、CJK/全角/假名/谚文/emoji/组合/重叠组合记号 U+3099/U+302A/U+16FE4/U+00AD/width 1/16/非法字节、单行/多行选区 wsEnd、混合前导 Shift+Tab、undo/redo、Bench 根入口、CodeEditor 真实路径/span/增量、word-wrap、主题显式优先、20k 行多行与 10k CJK 单行耗时/计数；**304** 项显式断言；Release 20k 行多行 Tab/Shift+Tab/undo 三后端均 ≤100ms（SDL3 64.63/67.55/22.35ms、SFML 67.58/60.20/36.74ms、raylib 17.07/17.72/7.47ms），10k CJK 单行 SDL3 12.04ms）。
- `test_cr_code_editor`：CodeEditor 独立 `code-editor` 类型全链、暗/亮默认与属性覆盖像素（gutter/当前行/选区/样式定义着色/隐藏行号/缩放）、可加载样式定义 JSON（v1 1MiB/1024 样式/原子失败/重载保留 span/空 styles 清空）、span 规范化（有序快路径、乱序重叠后写覆盖、UTF-8 码点边界扩展、未知 styleName 原子失败、count=0 清空、文本变更/setText 清空 span 保留定义）、只读全入口与 IME/TextInput、EditBox Del 只读修复回归、2MB/20000 行/50000 span 确定性计数硬门禁、后端文本对象缓存强制开关（预热门禁/编辑/隐藏/关闭清理）、C ABI 正负例、LayoutParser 与 part-types 注册、场景缩放 2x 像素、margin gutter 视口裁剪（CR20261224001，三后端 Debug/Release 161/161）；
- `test_cr_code_editor_large_selection`：CR20261225001 CodeEditor 程序化选区/光标与 Ctrl+A 跳过 EditBox 整篇文本测量：固定合成 161,097 字节 / 2,524 行样本（首屏 >200 字节长行、水平滚动条 range>0），C ABI/C++ `setSelection`（0/中间/末尾）、`SelectAll`/`ClearSelection`、`handleEvent` Ctrl+A（可编辑/只读）、只读 TextInput 拒绝、C++/C ABI 运行时继承入口 `password-mode`/`align`/`placeholder`（恢复前后中间态断言与全状态校验）、小型文本直接 C++ 调用与选区/当前行像素（计时外）、`EditBox`/`InlineEditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 默认路径回归；三后端 Debug/Release **74/74**，每项冷调用+3 次重复最大值 Release ≤100ms、Debug ≤500ms 硬门禁；完整基准报告 `design/test-reports/CR20261225001_SelectionPerf.md`；
- `test_cr_theme`：CSS-like/响应式主题；
- `test_cr_theme_explicit_text`：CR20261224002 主题显式覆盖排除 `text` 内容：CodeEditor/EditBox/TextArea/ComboBox/ProgressBar `SetString("text")` 不进入主题显式表，`ApplyTheme`/`RefreshResponsiveTheme`/resize/`SetThemeVariant`/`classes`/`ClearThemeOverrides` 不回放文本、不清 CodeEditor span、保留选区/光标/滚动、不触发 `text-changed`；布局顶层 `text` 颜色形内容不误采为显式文字色；`SetColor/SetStateColor("text")` 显式色不被内容写入覆盖；`content-padding`/`font` 等非文本显式字符串仍受保护；`inheritPass` 父主题 `text-color` 继承恢复；内部测试辅助验证记录门/回放防御；`CodeEditor::setText` 程序化契约回归（三后端 Debug/Release 107/107；`test_release_binding_probe` 增补绑定场景）；
- `test_cr_menu_item_events`、`test_cr_statusbar_runtime`、`test_cr_contextmenu_dispatch`：MenuBar/StatusBar/ContextMenu item action 与全控件右键派发；
- `test_cr_contextmenu_position`：ContextMenu 显式位置保持（CR20261113001，三后端 44/44）；
- `test_cr_context_menu_id`：标准加载 `context-menu-id` 延迟绑定（顺序无关、多目标、缺失/重复/非法 warning 去重、显式 ID 优先/共存、ContextMenu 自引用、销毁/reload 解绑、组件局部/全局/跨模板边界、SetPtr 覆盖/清空/T12；107/107）；
- `test_cr_layout_callback_cycle`：LayoutParser 回调 self-cycle 修复（TreeView `onSelect` sender/析构、CheckBox 双向绑定点击更新 DataContext/析构、反复加载释放；CR20261206003，14/14）；
- `test_cr_shadow_state`：box-shadow 四态、主题状态选择器、优先级、缓存与状态清理（CR20261116002，三后端 77/77）；
- `test_cr_shape_clip`：Shape 图元裁剪（默认 clip=true，box-shadow/父裁剪/缩放/多边形越界；CR20261117001，三后端 19/19）；
- `test_cr_embedded_label`：Button/CheckBox `caption-label` 内嵌 Label（字段、inner wins、CheckBox recreate、阴影/对齐；CR20261116001，三后端 50/50）；
- `test_cr_embedded_v2`：WinFrame `title-label`/`close-button` 内嵌部件（font/colors/alignment/shadow、rect object、font.style 数组、别名优先级、recreate/reload、registry↔schema、主题 bool 显式值；CR20261203005，30/30）；
- `test_cr_embedded_dialog`：Dialog/ConfirmPopup `confirm-button`/`cancel-button` 样式、rect 保持、隐藏后显示回放、ConfirmPopup 无 cancel、dialogs 数组（CR20261211002，32/32）；
- `test_cr_component_parts`：组件定义 `parts` + 实例 `parts` 覆盖、多实例隔离、实例根 recreate 回放（CR20261211003，13/13）；
- `test_cr_nested_component_parts`：A/B/C 嵌套 parts、模板默认深合并、`{{prop}}`、多实例隔离、主题显式值（C17~C28），以及外层/内层根 recreate、target/父容器 detach/reattach、id 变更/冲突/空 id/恢复、双实例 warning、无 id、事务失败、销毁顺序、C19 同 id replacement 六顺序（CR20261213001/13002/14001，114/114）；
- `test_cr_box_shadow_part`：部件 `box-shadow` 对象 normal 五字段、hover/pressed/disabled、状态回退、include/exclude 逐字段、主题晚应用（CR20261214002，14/14）；
- `test_cr_component_root_panel`：模板根 `$root` 与 Panel 叶 part、嵌套 B→A、id 改名/重建/detach 重放、双实例隔离、注册表自检、运行期 warn+skip 防护（CR20261214003/14004，24/24）；
- `test_cr_part_type_expansion`：11 类叶 part 字段/颜色/加载字段、Slider runtimeKey、password-char、CheckBox 冲突、ProgressBar 顺序、Button alignment/延迟 caption/mid-right（CR20261215001/15002，27/27）；
- `test_cr_placeholder_color`：placeholder 颜色规则（alpha 舍入表、默认色 `#DBDBDBFF`/`#DBDBDBFE` 边界、运行时切换、主题晚应用/改回默认/显式保护）、TextArea 多行/CRLF/空行/缩放/margin/裁剪/光标叠加、ComboBox/NumericUpDown、edit-box/text-area/combo-box 叶 part 渲染与根 recreate（CR20261215003，89/89）；
- `test_cr_component_instance_scale`：D/R 双矩形（1:1/2×/非等比/嵌套/模板 `t=2`）、圆角/边框/阴影像素探针、parts/生命周期/拷贝赋值、运行期 C ABI 原子校验、HandleControl `t=2` 自几何与拖动、Label/EditBox/TextArea 量化字体缓存与帧内合并性能/像素一致性、隐藏 word-wrap TextArea 缩放保留 dirty/可见延迟字体恢复完整重建与像素一致性、h-flow/v-flow/grid/anchor/百分比/普通容器不缩放/Actor match-parent-rect/MenuBar 父宽、旧数据与非 Panel 回退/validator 对应（CR20261216001 + CR16001-CR1，154/154）；
- `test_cr_tab_trailing`：TabControl `tabs[].trailingControl`（JSON/递归/非法容错、四方向槽几何/缩放、interactive/legacy 点击与单次派发、重排/删除/替换清焦点）、溢出滚动（Top/Bottom/Left 滚动条位置与像素颜色、滚轮 X/Y、轨道翻页、滑块拖动含移出控件、ensure-visible 各触发、手动滚出不拉回、视口外槽不命中/不绘制、缩放逻辑偏移、C ABI 校验；CR20261223001，112/112）；
- `test_cr_focus_ring_source`：焦点环输入来源（默认值/优先级、事件级中性/白名单、`focusControl` 默认 false/显式重载/已聚焦刷新、指针按下隐藏 owner+子视口、键盘仅标记接收上下文、Button/CheckBox 不新增指针聚焦、EditBox 指针不显环+键盘显环、禁用/隐藏/清焦/FocusLost、像素焦点环探针；CR20261223002，75/75）；
- `test_cr_checkbox_caption`：CheckBox JSON caption 可见性、inner font.name/size 优先级、多 root/recreate/对齐基线（CR20261212001，32/32）；
- `test_cr_treeview_editor`：TreeView 行内编辑器、逐节点行高、label-width、GetNodeRect（CR20261117002，三后端 29/29）；
- `test_cr_slot_controls`：声明式槽控件（TreeView editor、ListView 行列、Tab/Status 挂树交互、深度；CR20261121001，三后端 79/79）；
- `test_cr_menu_item_leading`：MenuItem 运行期 leadingControl（ContextMenu/MenuBar/TreeView 属性一致性、借用/替换/解除、dirty state；CR20261126001，三后端 71/71）；
- `test_cr_combobox_fontsize`：ComboBox 通用 font-size（Int/Float 交叉读回、范围守卫、bool/string 回退；CR20261127001，三后端 20/20）；
- `test_cr_popup_absorb`：Popup/Dialog 空白区鼠标/触摸吸收与可见浮层查询（CR20261127002，三后端 22/22）；
- `test_cr_button_empty_caption`：Button 空 caption 懒创建/复用 caption-label、句柄直设属性保持、JSON 宿主转发/回退、content-padding/空热区（CR20261127003，三后端 86/86）；
- `test_cr_tooltip`：实例级截断文本 Tooltip（TreeView/Label/ListView、expand 判定、Popup 遮挡、总开关/延迟/最大宽度；CR20261127004，三后端 19/19）；
- `test_cr_treeview_label_wrap`：TreeView label-wrap / label-wrap-max-lines、行高/编辑器/resize（CR20261127005+28002，三后端 39/39）；
- `test_cr_splitter_handle_drag`：Splitter 手柄模式多次拖动 1:1、缩放/边界/应用 SetRect（CR20261127006，三后端 12/12）；
- `test_cr_splitter_group_boundary`：Splitter 组边界（右侧/下侧留白、external second 采样、退化/重叠）、linked-layout-mode 三模式、stretch-x/stretch-y（CR20261205001，三后端 47/47）；
- `test_release_binding_probe`：使用 `release/binding/include` 编译引用新常量并验证 Binding `SetScale/SetScaleX/Y/GetScaleX/Y` 成功路径、Get 失败不部分写、DynamicApi 旧 DLL 缺符号安全（CR20261128001 + CR20261216001），以及 `Control::SetPtr` 返回 `bool`（有效绑定/清空 true、非 ContextMenu/未知属性/无效句柄/旧 DLL 缺符号 false，CR20261220001）、CodeEditor 样式/主题/选区封装（CR20261224001/24002/25001）、CR20261226001 EditHistoryState 存储契约/Undo/Redo/快照/焦点查询与旧 DLL 缺符号安全、CR20261226002 `tab-indent`/`tab-width` 属性键读写、CR20261227001 Binding 层中文等宽显示列 Tab 真实按键，CR20261228001 组件包/映射表 Binding 缺符号、NULL handle 合成与 FromFile 调用，CR20261229001 句柄地址复用/旧包装重复销毁（属性保持）/复合键槽隔离/weak 过期真实点击/回调槽释放/回调内自毁（Button MouseUp 多事件+重复销毁属性 no-op/ListView MouseDown/TabControl onlyChild ListView MouseDown）与 CR20261229002 Binding `header-height=0` 往返（Debug/Release **154/154**）；发布前运行 `testing_scripts/check_release_headers.py`；
- `test_listview`：ListView 数据模型/排序/选择/行列控件/样式/列宽手势/CABI 与 CR20261229001 核心 `dispatchToChild` 自毁/`clearAllCallbacks` 直接断言、CR20261229002 `header-height=0`（0/1/26px、负/NaN/Inf 忽略、行命中与分隔线命中、程序化列宽、列头槽可见性）断言（**100/100**）；
- `test_tabcontrol`：TabControl 页签/回调/CABI/焦点/缩放 + CR20261229001 TabControl `onlyChild` 槽自毁返回校验与直接 `dispatchToChild(onlyChild)` 目标 `shared_ptr` 保活/析构断言（**53/53**）；
- `test_cr_listview_header_clip`：CR20261229002 ListView 表头/数据分层裁剪像素探针（26px 表头/半行与正向滚轮、选中/hover 跨边界、1px（含分隔线 x 列断言）/0px、header-height 大于控件高、顶部正向滚轮 clamp/末行 vMax clamp、行子控件裁剪、2x 与 xScale=2/yScale=1 非等比缩放、表头/行子控件 tooltip 裁剪；三后端 Debug/Release **49/49** Debug / **44/44** Release（Debug-only tooltip 断言））；
- `test_editbox_offset`：EditBox 首帧 placeholder/padding 偏移；
- `test_cr_component_package` / `test_cr_component_package_cabi`：CR20261228001 实例级组件包/映射表严格校验、内容哈希、身份/幂等/冲突、作用域解析与 parts 注入、上限边界（184/184；C ABI 探针 18/18）；Binding 探针见 `test_release_binding_probe`；
- `test_window_visibility`：窗口 Hidden/Visible、AlwaysOnTop/Foreground、NoShadow/Utility。

## 项目结构

```
UICornerstone/
├── src/                     # 核心源码
│   ├── *.cpp                #   控件实现 + 基础设施
│   └── backend/             #   后端实现（sdl3/ sfml/ raylib/）
├── include/                 # 头文件（含公有 C ABI 头 UICornerstoneAPI.h）
├── binding/                 # C++ Binding（纯动态加载封装 + 7 个样例）
│   ├── src/                 #   DynamicApi 层 + 主类/Control/Event 封装
│   ├── include/             #   UICornerstone.h / PropertyNames.h 等
│   └── samples/             #   sample_cpp_{hosted,embed,multiview,multiinstance} / scale / viewport_scale / component_packages
├── test/                    # 测试用例（test_*.cpp）
├── samples/                 # 4 种集成模式示例
│   ├── hello_uicornerstone/ #   声明式 UI（JSON 布局）
│   ├── sample_programmatic/ #   命令式 UI（C ABI 工厂函数）
│   ├── sample_fromsource/   #   混合集成（核心 DLL + 后端源码）
│   └── sample_loadlibrary/  #   显式 LoadLibrary
├── layouts/                 # JSON 布局文件
├── docs/                      # 用户手册（网站形式，入口 index.html）
├── design/                    # 设计文档 + 用户教程
├── build_scripts/           # 编译脚本（build.bat, build_test.bat）
├── subModules/              # 子模块依赖
│   ├── libs/                #   预编译 SDK 库
│   ├── SDL3/ SDL3_ttf/ SDL3_image/
│   ├── SFML/
│   ├── raylib/
│   ├── json/                #   nlohmann/json
│   └── assets/              #   字体、图片等资源
└── CMakeLists.txt
```

## 依赖项

| 依赖 | 许可证 | 说明 |
|------|--------|------|
| SDL3（可选） | zlib | SDL3 后端的窗口/输入/渲染 |
| SDL3_ttf（可选） | zlib | SDL3 后端的字体渲染 |
| SDL3_image（可选） | zlib | SDL3 后端的图片加载 |
| SFML（可选） | zlib | SFML 后端的图形/窗口/系统 |
| raylib（可选） | zlib | Raylib 后端的渲染/窗口/输入 |
| json (nlohmann) | MIT | JSON 解析 |
| 字体资源 | SIL OFL | HarmonyOS Sans / MapleMono 等 |

## 文档

| 文档 | 说明 |
|------|------|
| [docs/index.html](docs/index.html) | **用户手册（网站形式）** — 介绍 / 快速起步 / 基础入门 / 深入控件（每控件含创建、方法、属性、回调、JSON 语法、C++ Binding 样例）/ 进阶主题 / 附录 / FAQ |
| [设计状态总览（设计器仓库）](https://github.com/SeaOceanLiu/CornerstoneDesigner/blob/main/design/设计状态总览.html) | CornerstoneDesigner 设计状态总览（全部编号设计文档状态、是否涉及引擎/设计器、基线交付时间与 2027-01 起分期滚动估算） |
| [docs/theme.html](docs/theme.html) | CSS-like 主题、变体/classes、响应式 media/containerQueries、content-padding 与旧主题迁移 |
| [docs/advanced/components.html](docs/advanced/components.html) | 组件系统：components 模板、props/占位符、实例 id 前缀、_comp_ 事件映射与诊断 |
| [Tutorial.md](design/Tutorial.md) | **用户开发教程（推荐首先阅读）** — 从零开始构建 UICornerstone 应用 |
| [Build_Guide.md](design/Build_Guide.md) | 编译指南 |
| [Sample_Design.md](design/Sample_Design.md) | 4 种集成模式的架构设计 |
| [UICornerstone_DLL_Design.md](design/UICornerstone_DLL_Design.md) | C ABI 与 DLL 架构 |
| [BackendAbstraction_Design.md](design/BackendAbstraction_Design.md) | 多后端抽象架构设计（含 §20 后端能力位机制） |
| [CABI_MultiInstance_Design.md](design/CABI_MultiInstance_Design.md) | C ABI 多实例/多视口支持设计（UIContext 隔离、焦点路由、生命周期） |
| [CABI_Property_Design.md](design/CABI_Property_Design.md) | C ABI 属性系统设计 |
| [CppBinding_Design.md](design/CppBinding_Design.md) | C++ Binding 设计（DynamicApi 纯动态加载、双模式循环、P1-P17） |
| [CppBinding_UserManual.md](design/CppBinding_UserManual.md) | C++ Binding 用户手册（上手/Config/事件/多实例与子视口/FAQ/API 速查） |
| [CR20261229001_BindingHandleLifecycle_Design.md](design/CR20261229001_BindingHandleLifecycle_Design.md) / [CR20261229002_ListViewHeaderClip_Design.md](design/CR20261229002_ListViewHeaderClip_Design.md) | CR20261229001/29002 设计与验收记录（Binding 句柄缓存/回调槽生命周期、ListView 表头/数据裁剪与 `header-height=0`；v1.17，设计器/引擎 closed） |
| [LayoutSystem_Design.md](design/LayoutSystem_Design.md) | JSON 布局系统设计 |
| [ControlBase_Design.md](design/ControlBase_Design.md) | 控件基类架构与绘制机制 |
| [GraphTool_Design.md](design/GraphTool_Design.md) | 内部图形工具设计 |
| [EventSystem_Design.md](design/EventSystem_Design.md) | 事件系统设计（EventType → InputBackend → EventQueue → 控件分派 → FocusManager） |
| [FocusSystem_Design.md](design/FocusSystem_Design.md) | 焦点系统设计（Tab 环、FocusBoundary、焦点环绘制） |
| [Image_Design.md](design/Image_Design.md) | Image 图片控件设计 |
| [LuotiAni_Design.md](design/LuotiAni_Design.md) | LuotiAni 关键帧动画引擎设计 |
| [LuotiAni_DevGuide.md](design/LuotiAni_DevGuide.md) | LuotiAni 开发手册（原理/上手/JSON 参考/语义陷阱） |
| [Dialog_Design.md](design/Dialog_Design.md) | Dialog/Popup 弹窗设计 |
| [ComboBox_Design.md](design/ComboBox_Design.md) | ComboBox 下拉框设计 |
| Button_Design.md / Label_Design.md / ... | 各控件详细设计（CheckBox / EditBox / TextArea / CodeEditor / ScrollBar / ProgressBar / WinFrame / Menu / Slider / ColorPicker / HandleControl / Splitter / TreeView / NumericUpDown） |

## 许可证

本项目基于 **GNU General Public License v3.0** 发布，详见 [LICENSE](LICENSE) 文件。

第三方组件许可证：
- SDL3 / SDL3_ttf / SDL3_image：zlib License
- SFML：zlib License
- raylib：zlib License
- json (nlohmann)：MIT License
- 字体资源：SIL Open Font License v1.1

## 作者

Architecture by SeaOceanLiu, program by SeaOceanLiu and AIs (DeepSeek V4 Flash, GLM 5.1, MiniMax-M2.5)
