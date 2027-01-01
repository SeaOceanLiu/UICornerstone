# UICornerstone 测试体系与验收设计（Testing_Design）

> 版本：v1.4.0（2027-01-01）
> 适用范围：UICornerstone 核心库、C ABI、C++ Binding、三后端（SDL3/SFML/raylib）、布局/主题/schema 校验与发布交付。
> 说明：本文件是测试体系、测试清单与验收基线的专门文档；新增测试的**编写规范**仍以 [`design/guidelines/testing.md`](guidelines/testing.md) 为准，两者配合使用。

## 1. 目标与原则

1. **正确性优先**：每个新能力/修复至少覆盖“正常路径 + 边界/负例 + 回归路径”，并保留可复现断言；缺陷修复应有修复前失败性依据（旧构建实测/设计器最小探针/源码证据）。
2. **分层验证**：C++ 直接 API、C ABI、C++ Binding、JSON 声明式布局、schema/validator、像素探针、性能门禁分别覆盖，避免只测单一路径。
3. **可重复、无人值守**：所有窗口测试支持 `auto=<秒>` 并在超时保护下运行；不依赖人工点击或前台窗口。
4. **三后端一致性**：核心与布局逻辑在 SDL3/SFML/raylib 均保持行为一致；无法在单窗口/后端能力缺失场景执行的渲染断言按能力位 SKIP 且不静默跳过功能断言。
5. **交付可验证**：发布前必须完成全量回归、tools ctest、布局 strict、Release 头文件检查、发布产物同步与子模块一致性核对。

## 2. 测试分层与目录

| 层次 | 位置/目标 | 职责与要求 |
|---|---|---|
| 标准 C++ 测试 | `test/test_*.cpp`（`test/CMakeLists.txt` 的 `UI_TEST_EXECUTABLES`） | 覆盖 C++ Builder/属性/回调、JSON 布局、交互、主题、像素/性能断言；入口统一 `TestRunMain<AppT>`（`test/TestInstance.h`），`CHECK` 计数输出 `pass/fail`，`auto=<秒>` 无人值守 |
| from-source / 集成测试 | `test/test_fromsource_cabi.cpp`、`test/test_*_cabi.cpp` | DLL 模式下验证 C ABI 工厂、JSON 布局加载（优先 JSON 构建控件以覆盖 LayoutParser 全链路）、事件/属性往返与多实例/多视口 |
| C++ Binding 交付探针 | `test/test_release_binding_probe.cpp` | 使用 `release/binding/include` 验证 Binding 封装/常量/属性键/组件包/回调槽/缩放/编辑历史等；覆盖 DynamicApi 旧 DLL 缺符号安全；发布前与 `release/`/子模块 DLL 同批验证 |
| 工具与 schema 校验 | `tools/`、`tools/tests/`、`layouts/*.json` | `validate_layout --strict` 校验声明式 schema/属性键/embedded/part-types；`--schema-only` 自检；`layouts_strict` 遍历全部示例布局；负例夹具 `tools/tests/bad_*.json` 断言拒绝；tools `ctest` Debug/Release 均须 100% 通过 |
| 视觉/像素探针 | `test/test_cr_*` 像素探针、`testing_scripts/manual_shots.cpp`、`testing_scripts/shot_layouts/` | 对裁剪、圆角、颜色主题、滚动条、焦点环、表头/行子控件等做像素/几何断言；用户手册截图必须由实际引擎渲染的可复现布局生成并存档到 `docs/assets/controls/` |
| 性能/预算门禁 | `test_cr_code_editor_large_selection`、`test_cr_edit_undo_redo`、`test_cr_code_editor`、`test_cr_text_tab_indent` 等 | 固定样本/轮次门禁（如 EditBox Undo/Redo 256 步/8MiB、20k 行 Tab 缩进 ≤100ms、选区快速路径 Release ≤100ms/Debug ≤500ms）；报告归档 `design/test-reports/` |
| 发布与同步检查 | `build_scripts/make_release.bat`、`testing_scripts/check_release_headers.py` | 三后端 Release DLL 重建、`release/` ↔ 设计器 `subModules/UICornerstone` 同步（保留边界文件）、`PropertyNames` 键集一致、docs/schema 与 release 镜像一致 |

补充约定：

- 临时文件/日志统一放入 `Temp/`（或测试工作目录下 `Temp/`，测试结束清理生成文件）；不得污染源码/发布目录。
- 测试脚本归档在 `testing_scripts/`，优先复用/参数化已有脚本（详见 `design/guidelines/testing.md`）。
- 多实例/多视口渲染测试必须查询 `UICornerstone_GetBackendCapabilities` 的 `UICORN_BACKEND_CAP_MULTI_WINDOW`；raylib 单窗口后端按能力位弱化为 SKIP，其余断言不弱化。
- 纯 C 测试若直接声明/调用内部函数需保持 C 兼容声明（如 `test_p0_getter.c` 的 `extern UIBackendCallbacks* GetUIBackendCallbacks(void);`）。

## 3. 运行方式与命令

### 3.1 构建与单测

```cmd
build_scripts\build.bat sdl3
build_scripts\build_test.bat test_label
cd build\sdl3\test\Debug
test_label.exe auto=5
```

- 带窗口测试必须加 `auto=5`（帧数较多用 `auto=10`），并在 shell 层加超时保护（Git Bash：`timeout 90 ./test_xxx.exe auto=5`）。
- 资源相对路径基于测试 exe 所在工作目录（`build/<backend>/test/Debug`）；CMake POST_BUILD 会把 `subModules/assets` 与测试专用 `test/assets` 复制到输出目录。
- 运行某后端测试：`build_scripts\build.bat <sdl3|sfml|raylib>` 后对应 `build/<backend>/test/Debug/`。

### 3.2 全量回归

- 仓库脚本：`bash testing_scripts/run_regression.sh`（遍历 `build/test/Debug/test_*.exe`，跳过 `temp_*`，逐个 `timeout 90 ./<exe> auto=5`，统计 `^FAIL` 与退出码）。
- 当前本地构建目录为 `build/sdl3/test/Debug` 时，可直接在该目录按同口径遍历 106 个 `test_*.exe`（跳过 `temp_*`），输出日志归档 `Temp/`；任一 `rc != 0` 或输出 `^FAIL` 即失败。
- 基线（v1.4.0）：SDL3 Debug 全量回归 **106 OK / 0 FAILED**（既有 105 项 + 新增 `test_cr_component_template_missing_rect`）。已知既有偶发项 `test_release_binding_probe` CR29001 句柄地址复用断言在普通回归偶发失败时须单独复跑并记录（连续 154/154 通过），新失败不得直接视为偶发。

### 3.3 工具链/布局/发布验证

```bash
cmake -S tools -B build/tools
cmake --build build/tools --config Debug
cmake --build build/tools --config Release
cd build/tools && ctest -C Debug --output-on-failure
cd build/tools && ctest -C Release --output-on-failure
```

- v1.4.0 基线：tools `ctest` Debug/Release 均 **84/84**（含 `schema_selfcheck`、`layouts_strict`、负例夹具与 embedded/part/component 规则）。
- 单个布局 strict 校验：`build/tools/Release/validate_layout.exe --strict --schema=docs/schema/declarative-ui.schema.json --property-names=build/tools/generated/PropertyNames.h <layout.json>`（新增 `layouts/*.json` 后需重新配置 tools，因 `layouts_strict` 使用配置期 `file(GLOB)`）。
- 发布前：`build_scripts\make_release.bat D:\GitSpace\UIControls\release -y` → 同步 `release/` 到设计器 `subModules/UICornerstone`（`robocopy /MIR /XD .git /XF .git LICENSE README.md`，并单独同步 `docs/assets/controls/README.md`）→ `python testing_scripts/check_release_headers.py --repo-root . --submodule-root <submodule>` → 核对 `release/` 与子模块除边界外零差异、`docs/` 与 `release/docs/` 一致、`docs/schema/` 与 `release/tools/schema/` 一致、DLL 哈希与发布说明一致。

## 4. 测试约定（编写与评审检查）

1. 新增/修改控件或功能必须补齐测试：标准 C++ 测试 +（如涉及 C ABI）`test_fromsource_cabi`/独立 CABI 测试；三后端能力差异需显式处理。
2. 新测试使用 `TestRunMain` + `auto=<秒>`；`CHECK(cond, msg)` 断言计数输出，最终打印 `pass=... fail=...`；避免仅“不崩溃”断言，必须校验几何/属性/像素/回调副作用。
3. 像素探针使用实际 `RenderDevice` 渲染后读回；测试前清屏/固定窗口尺寸/缩放/字体，采样点明确注释；无视觉变化不新增/重拍截图。
4. 布局/主题/属性/schema 同步变更：新增正例布局并加入 `layouts/` strict，负例加入 `tools/tests/`（tools ctest 期望拒绝），同步 `docs/schema`、`tools/LayoutValidator`、`src/ComponentValidation` 共享校验。
5. 测试修改不得降低既有断言；性能门禁硬指标不得放宽；对已知偶发测试必须在设计文档/历史/测试清单中记录原因与复跑证据。
6. 发布前必须在 `design/Testing_Design.md` 更新基线数量（如新增测试后更新全量回归数量、tools ctest 数量、新布局/负例）；README 不再维护详细测试清单。

## 5. 当前测试清单（v1.4.0 基线）

> 权威可执行清单以 `test/CMakeLists.txt` 的 `UI_TEST_EXECUTABLES` 与 `test/` 源码为准；本节按领域登记关键覆盖与验收基线，新增测试同步更新此表。

### 5.1 核心控件与集成

| 类别 | 测试文件（代表） | 说明 |
|---|---|---|
| 基础控件/渲染 | `test_label`、`test_button`、`test_checkbox`、`test_editbox`、`test_combobox`、`test_progressbar`、`test_slider`、`test_splitter`、`test_treeview`、`test_listview`、`test_tabcontrol`、`test_statusbar`、`test_contextmenu`、`test_menu`、`test_numericupdown`、`test_colorpicker`、`test_dialog`、`test_winframe`、`test_shape`、`test_animation`、`test_luotiani`、`test_image`、`test_soft_shadow` | 控件 API/交互/主题/缩放基础回归 |
| 布局/弹窗/多实例 | `test_layout`、`test_layout_advanced`、`test_multi_instance`、`test_multiviewport`、`test_viewport_scale`、`test_window`、`test_window_visibility` | JSON 布局、弹窗生命周期、多实例/多视口与窗口能力 |
| C++ Binding / 组件包 / 槽控件 | `test_release_binding_probe`（154）、`test_cr_component_package`（184）、`test_cr_component_package_cabi`（18）、`test_cr_component_parts`/`nested_component_parts`/`component_root_panel`/`part_type_expansion`、`test_cr_slot_controls`、`test_cr_menu_item_leading`、`test_cr_leading_interactive` | 组件包加载/映射表、parts 递归、Binding 生命周期与回调槽、槽控件交互 |
| 文本编辑/CodeEditor | `test_cr_code_editor`（161）、`test_cr_code_editor_large_selection`（74）、`test_cr_edit_undo_redo`（185）、`test_cr_text_tab_indent`（304）、`test_cr_theme_explicit_text`（107）、`test_cr_textarea_cursor_newline`、`test_editbox_offset` | CodeEditor 全链、Undo/Redo、Tab 缩进、等宽显示列、选区性能、主题文本保护 |
| 主题/部件/菜单/布局修复 | `test_cr_theme`、`test_cr_theme_bool`、`test_cr_embedded_v2`（53）、`test_cr_embedded_label`（50）、`test_cr_embedded_dialog`（32）、`test_cr_box_shadow_part`（14）、`test_cr_shadow_state`（77）、`test_cr_component_template_missing_rect`（35）、`test_cr_menu_submenu_theme`（38） | 主题变量/状态/变体、内嵌部件与叶 part、box-shadow、缺 rect 健壮性、子菜单主题 |
| From-source / C ABI | `test_api`、`test_fromsource_cabi`、`test_cr_edit_undo_redo_cabi`（59）、`test_cr_text_tab_indent_cabi`（262）、`test_dialog_cabi`、`test_combobox_cabi`、`test_numericupdown_cabi`、`test_splitter_cabi`、`test_treeview_cabi`、`test_property_cabi`、`test_multi_instance_cabi`、`test_multiviewport_cabi`、`test_multiinstance_visual_cabi`、`test_multiviewport_visual_cabi` | C ABI 工厂/JSON 布局/属性/多实例能力位 |

### 5.2 近期重点 CR 专项基线

| 测试 | CR | 验收基线/重点 |
|---|---|---|
| `test_cr_numericupdown_arrow_theme` | CR20261230001 | 14/14：7 色显式箭头/箭头区/分隔线、严格颜色解析（`#RGB`/对象/拒绝 `#RGBA`）、Builder、主题/显式优先、悬停/禁用像素状态 |
| `test_cr_embedded_scrollbar` | CR20261230002 | 77/77：五宿主内嵌受管滚动条 `part-scroll-bar`、默认厚度 16/14/16/16/16、GetPtr、旧 `scrollbar-thickness` 失败、5 宿主+独立条负例、行子控件越带隐藏、隐藏条保留厚度、ListView 滚轮双条 vMax/hMax（默认 14/内嵌 8 × 双显/仅竖/仅横） |
| `test_cr_editor_corner_scrollbar` | CR20261231001 + CR20261230002 D4 | 54/54：TextArea/CodeEditor 圆角内缩几何、极端隐藏、GetPtr 厚度、主题圆角/滚动条 class、四角+横竖条像素、非等比缩放 insetX/insetY |
| `test_cr_colorpicker_popup_theme` | CR20261230003 | 30/30：弹窗惰性构建/重建/打开态主题化、缓存主题切换、`popup-bg` 字符串/对象显式优先、Slider 深色兜底、色块 `themeEligible=false` |
| `test_cr_menu_submenu_theme` | CR20261230004 | 38/38：MenuPanel 递归属性/挂接继承/item-id 递归/同值下发、菜单感知主题遍历、派生色、ContextMenu 缓存戳与 chrome 抑制、LayoutParser 嵌套菜单、隐藏 contextMenu/menuPool/applyControl 结构 |
| `test_cr_component_template_missing_rect` | CR20270101001 | 35/35：缺 `rect` 普通布局/内嵌组件/标准包内存与文件幂等、重复加载/多实例嵌套、4 类历史默认保持、非对象/非法/溢出/NaN 百分比、失败返回 0、23 类解析器 + image-button（22 类零矩形 + win-frame 100x60/numeric-up-down 38x0 类最小尺寸） |
| `test_cr_component_instance_scale` | CR20261216001 | 154/154：D/R 双矩形、1:1/2×/非等比/嵌套/模板 `t=2`、圆角/边框/阴影像素、parts/生命周期、C ABI 原子校验、HandleControl `t=2` 等 |
| `test_cr_listview_header_clip` / `test_listview` / `test_tabcontrol` | CR20261229001/29002 | 分层裁剪像素（Debug 49/49、Release 44/44）、`header-height=0`、Binding/核心自毁与回调槽生命周期（100/100、53/53） |

### 5.3 工具、布局与发布检查

- `test/tests/` 负例夹具与 `layouts/*.json` strict 校验纳入 tools ctest（v1.4.0 共 84 项，Debug/Release 均通过）。
- 用户手册截图：`testing_scripts/shot_layouts/` + `manual_shots` 生成实际引擎渲染截图，布局与说明归档 `docs/assets/controls/`；CR 截图布局示例见 `docs/assets/controls/README.md`。
- 发布验收：`check_release_headers.py --submodule-root` PASS（v1.4.0：805 常量）、`release/`↔子模块除 `.git`/`LICENSE`/`README.md` 外零差异、`docs/`↔`release/docs/` 一致、`docs/schema/`↔`release/tools/schema/` 一致、DLL 哈希与 `release/RELEASE_NOTES_v1.4.0.md` 一致。

## 6. 发布前检查清单

1. `cmake --build build/sdl3 --config Debug` 全量构建成功（或当前使用的测试构建目录）；
2. 新增/修改专项目标通过；SDL3 Debug 全量回归 0 FAILED（v1.4.0：106 OK / 0 FAILED；失败项须逐项定位，已知偶发项单独复跑并记录）；
3. `tools` 配置后 `ctest -C Debug` / `ctest -C Release` 全绿（v1.4.0：84/84），全部 `layouts/*.json` strict PASS；
4. 视需要执行 SFML/raylib 构建与专项回归（能力位差异按约定 SKIP）；
5. `make_release` 重建三后端 Release，`check_release_headers.py --submodule-root` PASS（805），同步 `release/` 与设计器子模块并核对零差异；
6. 更新 `release/RELEASE_NOTES_vX.Y.Z.md`（根目录不放发布说明）、版本元数据（CMake/APP_VERSION/SDL 元数据/schema version/手册标题）、相关设计文档/requirements/history、本测试文档基线与清单；
7. 未获得明确指示不执行 `git add/commit/push`。

## 7. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.4.0 | 2027-01-01 | 新建测试体系专文档：分层/目录/约定/运行命令/发布前清单与 v1.4.0 测试基线（SDL3 Debug 全量 106 OK / 0 FAILED、tools ctest Debug/Release 84/84、重点 CR 专项、布局/发布校验）；README 移除详细测试清单并指向本文档。 |
