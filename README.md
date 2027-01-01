# UICornerstone

<p align="center">
  <img src="docs/assets/UICornerstone_Logo.svg" alt="UICornerstone Logo" width="200"/>
</p>

**UICornerstone** 是一个从零构建的跨后端 GUI 库，采用「核心库 + 后端插件」架构：核心实现全部与图形后端无关（渲染经 `RenderDevice / Texture / TextRenderer / InputBackend` 四层抽象），同一套代码可在 **SDL3**、**SFML**、**raylib** 三种后端上运行。

## 功能特性

- **四层后端抽象**：RenderDevice（绘制原语）、Texture（纹理）、TextRenderer（文本）、InputBackend（输入）四层解耦，一套代码可在 **SDL3 / SFML / raylib** 三后端切换。
- **声明式 UI 与布局引擎**：JSON 描述控件树、流式/锚点/网格布局、百分比与嵌套、事件绑定、主题样式与热加载；同时支持 C ABI / C++ 命令式创建。
- **CSS-like 主题与响应式**：`theme.styles/variables/variants/classes`、`media/containerQueries` 响应式条件、状态选择器与组件主题角色；支持显式属性优先及旧 `colors/fonts` 主题兼容。
- **完整控件库**：27 种声明式控件（基础输入与按钮、列表/树/页签/菜单/状态栏/滚动条、弹窗/窗口框/分割条/进度/滑块/颜色选择/数值微调、CodeEditor、Shape 等）与 HandleControl 手柄覆盖层。
- **组件系统与组件部件**：组件模板/props/parts、内嵌部件 V2、嵌套组件部件、运行时组件包与映射表、组件实例整体缩放与实例级隔离。
- **C ABI / C++ Binding / 多种集成方式**：C ABI 动态库（含多实例/多视口/属性系统/回调/组件包）、C++ Binding 现代封装、核心+后端源码混合编译、显式 LoadLibrary 加载；提供 Binding 样例程序。
- **多实例 / 多视口**：单进程多 UI 实例、多窗口与子视口共享后端、焦点路由与跨视口导航，按后端能力位条件化渲染。
- **动画与图片系统**：LuotiAni 关键帧动画引擎（JSON 烘焙、多实例共享帧数据）、Actor 多状态图片/缩放/透明度/父矩形匹配。
- **交互与输入**：焦点系统与焦点环输入来源、通用拖拽框架（含 tree/list/tab 换序）、Tooltip 体系、上下文菜单、槽控件与键盘/鼠标/触摸/IME 输入。
- **文本编辑与代码编辑器**：EditBox/TextArea/CodeEditor 统一编辑历史与缩进、CodeEditor 样式定义/span、行号 gutter、当前行高亮、性能缓存与大文本快速路径、Unicode 等宽显示列。
- **高 DPI 与缩放**：内置 `dpiScale`、实例/控件缩放、通用圆角/边框/阴影按复合缩放，布局与渲染自动适配。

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

## 主题样式

- **结构化主题**：`theme.styles/variables/variants/classes` + `media/containerQueries` 响应式条件；保留旧 `colors/fonts` 兼容写法。
- **通用视觉属性**：`content-padding`、圆角、边框、盒阴影、文字阴影与 `:hover`/`:pressed`/`:disabled`/`:selected` 等状态选择器；主题角色匹配控件/组件类型。
- **生效与优先级**：布局/API 显式属性优先于主题（含颜色/对象/组件 `popup-bg`/滚动条厚度与颜色）；显式覆盖在主题切换/响应式刷新后保留；主题规则不会覆盖 CodeEditor/TextArea 文本内容。
- **控件主题化**：NumericUpDown 7 色箭头、ColorPicker 弹窗主题、MenuPanel 子菜单/ContextMenu、内建滚动条与五宿主 theme class、CodeEditor/TextArea 圆角滚动条等均有完整主题支持。
- 详见 [docs/theme.html](docs/theme.html) 与 [声明式语法速查](docs/appendix/declarative-syntax.html)。

## 组件部件

- **组件模板与 props**：`components` 声明模板/props 占位符；组件实例展开、id 前缀、事件映射与循环/深度诊断。
- **内嵌部件 V2**：WinFrame `title-label`/`close-button`、Dialog `confirm-button`/`cancel-button`、Button/CheckBox `caption-label` 等内嵌部件，支持内嵌字段优先与 create/recreate 回放。
- **组件 parts 与嵌套覆盖**：组件目标 part 递归暴露子组件公开 parts，实例按 part 名深合并覆盖；叶 part 类型由 `part-types.json` 注册表约束（14 类叶 part + 设计 14 内嵌部件描述符）。
- **运行时组件包**：标准 `.ccomp.json` 与可选 `.ccompmap.json` 映射表按 `UIInstance` 独立加载，严格校验/Unicode 名称表/SHA-256 内容指纹/子视口隔离。
- **实例缩放与健壮性**：组件实例按模板设计尺寸 `D` 与实例外框 `R` 推导整体缩放；缺 `rect` 模板/控件按 schema 默认 `{0,0,0,0}` 并诊断（4 类历史默认类型除外）。
- 详见 [组件系统用户手册](docs/advanced/components.html)。

## 文本编辑与代码编辑器

- **统一编辑基础**：EditBox / TextArea / CodeEditor 文本编辑、Undo/Redo（256 步/8MiB 预算）、选区/光标、只读、IME 与占位符；`tab-indent`/`tab-width` 空格制表位缩进。
- **CodeEditor**：独立 `code-editor` 控件，可加载样式定义与 span、行号 gutter、当前行高亮、选区/复制、确定性性能计数与后端文本缓存，大文本程序化选区快速路径。
- **Unicode 显示列**：Unicode 15.0.0 等宽显示列表（CJK/全角=2 列），TextArea/CodeEditor 缩进、列宽与光标采用统一显示列口径。
- **主题文本保护**：主题/响应式/变体/classes 切换与窗口 resize 保留文本内容、span、选区与光标；显式 `text` 颜色属性不被内容写入覆盖。

## 交互与输入

- **焦点系统**：Tab 环、焦点边界（WinFrame 内循环）、Ctrl+Tab 跨视口作用域切换；焦点环按键盘/指针输入来源显示（`focus-ring-always-visible`/`show-focus-ring`）。
- **通用拖拽框架**：控件级 `draggable`/`droppable`、语义化载荷与落点、`drag-start`/`drag-over`/`drop`/`drag-end`；`reorderable` 支持 tree 换序/换父、list 行与 tab 页重排。
- **Tooltip 与右键菜单**：截断文本自动提示、控件级 `tooltip`、Provider 延迟/遮挡门控；任一控件 `context-menu` 键或 `context-menu-id` 延迟绑定，独立 ContextMenu 外框随内容同步并持久化位置。
- **滚动与槽控件**：TreeView/ListView/ComboBox/TextArea/CodeEditor 内建受管滚动条与 GetPtr 直控；TreeView/ListView/Tab/Status/Menu 槽控件统一加载器；CodeEditor/TextArea 大圆角滚动条内缩。
- **事件与命中**：事件队列/回调/焦点/遮挡/裁剪统一策略；弹窗、菜单、弹出层生命周期保活与顶层 Z 序管理。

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
| [用户手册](docs/index.html) | 用户手册（网站形式）：介绍 / 快速起步 / 基础入门 / 控件详解 / 进阶主题 / 附录 / FAQ |
| [设计状态总览](https://seaoceanliu.github.io/CornerstoneDesigner/design-status.html) | CornerstoneDesigner 设计状态总览（全部编号设计文档状态、是否涉及引擎/设计器、基线交付时间与分期估算） |
| [Tutorial.md](design/Tutorial.md) | 用户开发教程（推荐首先阅读）——从零开始构建 UICornerstone 应用 |
| [Build_Guide.md](design/Build_Guide.md) | 编译指南 |
| [Sample_Design.md](design/Sample_Design.md) | 4 种集成模式的架构设计 |
| [CppBinding_UserManual.md](design/CppBinding_UserManual.md) | C++ Binding 用户手册（上手 / Config / 事件 / 多实例与子视口 / FAQ / API 速查） |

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
