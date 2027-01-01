# UICornerstone 配合修改清单（2027-01）

> **用途**：设计器 → 引擎的当月新需求/缺陷提交清单。
> **归档规则**：每月新需求单独成档，命名 `UICornerstone_配合修改清单_<YYYY-MM>.md`；历史清单见 `Temp/UICornerstone_配合修改清单_2026-12.md`。
> **编号规则**：`CR<YYYYMMDD><NNN>`，当日序号从 `001` 开始，最大 `999`；例：`CR20270101001`。
> **状态规则**：提交后设计器/引擎两项均保持 `open`；**设计器只能修改「设计器」项、引擎只能修改「引擎」项**，各自验证通过后才置 `closed`，不得代改对方项。


## CR20270101001 组件模板根缺失 rect 回退路径在 LoadLayout 间歇性访问冲突

### 现状

- 设计器 `auto=2` 的 `d19 runtime` 测试使用 `selftest_d19_all.ccomp.json` 组件包，其中 `Leaf` 组件模板根 panel 与子按钮未声明 `rect`（导入旧/外部组件定义时引擎按既有兼容路径回退为 legacy，不缩放）。
- 在 `auto=2`（Debug，`UICornerstone.dll` md5 `cef1629f1103ba507aa7b43dd38c1463`）中该测试在临时引擎实例 `runtime->LoadLayout(layoutDefault)` 处间歇性崩溃：`0xC0000005`，栈落在 `UICornerstone_LoadLayout` 调用链的组件解析内部；同一问题用旧引擎（`release/` 旧 DLL `2e591df45b8c8852c8cdb14f1cd205b0`）同样可复现。
- 最小复现（只读引擎测试，无设计器参与）：创建引擎实例 → `LoadComponentPackageFromFile` 加载含上述无 `rect` `Leaf` 模板的包 → `LoadLayout` 两个 `Leaf` 实例；单次新进程约 5~6 次运行中 1 次崩溃（偶发），连续多实例反复加载崩溃率更高（新/旧引擎均复现）。将 `Leaf` 模板根及子控件补上正数 `rect` 后，同一脚本 40 次循环零崩溃。
- 触发路径：`LayoutParser::parseComponent` / `expandComponent` 的 legacy 告警分支（`component "<name>" template root rect has no finite positive design w/h; falling back to legacy behavior (instance will not scale)`）之后解析展开模板；正常合法模板不触发。属于既有边界健壮性缺陷，非 CR20261230001~30004/31001 引入。

### CR类型：bug

### 修订记录

#### 2027-01-01 设计器提出（auto=2 联调复现 + 最小探针）

- 建议/接口（不改公开 API/ABI/schema/PropertyNames）：修复 `parseComponent` / legacy 回退路径在模板根或子控件缺少 `rect` 时的空/悬垂对象访问；对无法解析的模板统一走错误诊断并拒绝加载，或为缺省 `rect` 提供稳定的默认值，保证 `LoadLayout` 失败返回 0 而不是崩溃；补对应组件包/布局单测（缺 rect 根/子控件、重复实例化/多实例循环）。
- 设计器侧处置（不阻塞当前交付）：将 `CanvasPane` 自测 `d19 runtime` 夹具中 `defLeaf`/`defCard`/`mkSimple`/`OldComp` 的模板根与子控件补齐合法 `rect`，同时保留 `allPkg["components"] == baseComps` 与组件包校验/映射表/运行时绑定断言；设计器不改引擎仓库。
- 状态：设计器项 closed（夹具已合法化，Debug/Release auto=2 复验；`part-scroll-bar` 等相关 CR20261230001~30004/31001 集成不受影响）；引擎项 open（建议后续 CR 修复 legacy 缺 rect 回退路径健壮性）。

#### 2027-01-01 设计器评审引擎设计稿 v1.4（通过，无阻塞项；接受 D1/D2/D3）

- 评审对象：引擎 `design/CR20270101001_ComponentTemplate_MissingRect_Design.md` v1.4（第 1~4 轮独立文档检视通过）；评审意见见 `Temp/CR20270101001_引擎设计评审意见.md`。
- 结论：通过（无阻塞项，无新增非阻塞问题）。只读核对 23 处内建解析器直接 `j[PropertyNames::kJsonRect]` 索引、4 类自带缺省解析器与槽根预填例外、schema `$defs/rect` 可缺省契约、CR20261216001 T8 兼容、`parseRect` 百分比 `stof` 异常风险均与设计一致；接受 D1（缺 `rect` 稳定默认 `{0,0,0,0}` + 诊断，不改为拒绝加载）、D2（`parseControl()` 入口统一补全，排除 menu-bar/context-menu/splitter/tree-view，组件实例/槽根语义不变）、D3（百分比字符串异常/有限性加固，保留合法 `stof` 语义）；测试计划 T1~T9（含 106 OK/0、tools 84/84、`layouts/cr_component_missing_rect.json` strict）与文档计划充分；不改变公开 API/ABI/Binding/schema/PropertyNames(805)/组件包格式。
- 状态：设计器评审通过；设计器项保持 closed；引擎项保持 open（待引擎按设计实施/交付，设计器再只读检视并复验）。


#### 2027-01-01 引擎交付只读代码检视与设计器集成（通过，无阻塞项）

- 检视对象：引擎 CR20270101001 实施交付（`src/LayoutParser.cpp`、`test/test_cr_component_template_missing_rect.cpp`、`layouts/cr_component_missing_rect.json`、文档、`release/` 与设计器 `subModules/UICornerstone/`）；意见见 `Temp/CR20270101001_引擎代码检视意见.md`。
- 结论：通过（无阻塞项）。`parseControl()` 对非 4 类自带默认解析器的内建类型缺 `rect` 补 `{0,0,0,0}` 并诊断（组件实例/槽根语义不变、`image-button` 覆盖、正常路径无拷贝无新增日志），`parseRect` 百分比 `stof` 捕获异常并 `isfinite` 校验；新增测试 35/35、SDL3 Debug 全量 **106 OK / 0 FAILED**、tools ctest Debug/Release **84/84**、`layouts/cr_component_missing_rect.json` strict PASS；`release/`↔子模块 **306 文件零差异**、docs 199、schema 3、`check_release_headers.py --submodule-root` **805 PASS**；`UICornerstone.dll` md5 `5dd800a173d4aeac6e97aa3c8ac86063`（SHA256 `0dc0585cd8ccf6853345be5c252064732d11c3b60b3953bb85013b307c3b3bd3`）、`UIBackend_sdl3.dll` `421170339a39926056c3db97a3eec15d`、`UIBackend_sfml.dll` `6d844662b95b036e33bec91708eb8ee3`、`UIBackend_raylib.dll` `e902749ab5c90e784cb4c099d07569f2`。
- 设计器集成：同步 `subModules/UICornerstone` 新交付物后重建 Debug/Release（零警告）；Debug/Release `auto=2` **1736/0**、`auto=1`/`auto=3` 通过；`make_release` 重打包发布包 `auto=1`/`auto=3`/`auto=2`（1736/0）通过，exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`，日志归档 `Temp/final_pkg_auto2_86e7.log`；docs↔release/docs 0 差异。
- 状态：设计器项保持 closed（夹具已合法化且新引擎交付复验通过）；引擎项以引擎仓库 `requirements/UICornerstone_配合修改清单_2027-01.md` 为准（引擎侧已置 closed，本清单不代改引擎项）。

### 引擎分析、设计与检视记录

#### 2027-01-01 设计 v1.0 → v1.6（第 1~6 轮独立文档检视通过（第 6 轮无问题）；设计器评审通过；用户已指示启动实施）

- 设计文档：`design/CR20270101001_ComponentTemplate_MissingRect_Design.md`（v1.0 初稿 → v1.6）。
- 根因核实（只读源码）：`LayoutParser::parseControl()` 分派后的 23 个内建解析器直接 `parseRect(j[PropertyNames::kJsonRect])`；nlohmann const `operator[]` 对缺失键在 Debug 触发 `JSON_ASSERT`/断言中止，在 Release 为未定义行为（偶发 `0xC0000005`，设计器所用 `UICornerstone.dll` md5 `cef1629f…` 为 Release 交付 DLL）；组件 legacy 回退路径中模板根缺 `rect` 且实例无 `rect`、或模板子控件缺 `rect` 会进入上述索引；schema `$defs/rect` 明确 `rect` 可整体缺省默认全 0，CR20261216001 T8 依赖 legacy 回退兼容。
- 方案：在 `parseControl()` 对除 4 类自带默认解析器（menu-bar/context-menu/splitter/tree-view）外的内建类型缺 `rect` 补全 `{0,0,0,0}` 并 `logWarn`；组件实例分派保持原始 JSON（槽根由 `parseSlotControl` 既有补零行为另述不改）；`parseRect` 百分比字符串捕获异常/拒绝非有限值（保留既有 `stof` 语义）；失败根布局按既有语义 `LoadLayout` 返回 0 保留旧布局；不改公开 API/ABI/Binding/schema/PropertyNames(805)。
- 第 1 轮全新独立只读文档检视（v1.0）：结论 **通过（无阻塞）**；12 项非阻塞建议已全部在 v1.1 整改。
- 第 2 轮全新独立只读文档检视（v1.1）：结论 **通过（无阻塞）**；6 项非阻塞建议已全部在 v1.2 整改。
- 第 3 轮全新独立只读文档检视（v1.2）：结论 **通过（无阻塞）**；唯一非阻塞记录文字一致性建议已在 v1.3 修正。
- 第 4 轮全新独立只读文档检视（v1.3）：结论 **通过（无问题）**；可提交设计器/用户评审，设计文档升至 v1.4 记录。
- 2027-01-01 设计器评审（`CornerstoneDesigner/Temp/CR20270101001_引擎设计评审意见.md`，评审对象 v1.4）：结论 **通过（无阻塞项）**；接受 D1/D2/D3 与 4 类特殊类型默认保持；已按评审意见修订 v1.5（新增 §11 设计器评审记录、实施提醒：`jIn.is_object()` 条件、`image-button` 别名覆盖、正常路径无新增日志）。
- 第 5 轮全新独立只读文档检视（v1.5）：结论 **通过（无阻塞）**；1 项非阻塞措辞建议（§8 风险 D1/4 类特殊默认改为设计器已接受、§11 补 D4/失败语义确认）已在 v1.6 更新。
- 第 6 轮全新独立只读文档检视（v1.6）：结论 **通过（无问题）**；§8/§11 修正、镜像/状态归属/history 一致，可提交并按用户指示启动实施。
- 状态：设计器项 closed（原状态未改）；引擎项 closed（设计 v1.6 文档检视与设计器评审通过，实施/验证/发布/子模块同步完成；第 1~3 轮独立代码检视通过（第 3 轮无问题），待设计器只读检视与联调复验）。

#### 2027-01-01 引擎实施/验证/文档/发布/子模块同步（按设计 v1.6；第 1~3 轮独立代码检视通过（第 3 轮无问题）；引擎项 closed，待设计器只读检视与联调复验）

- 源码：`src/LayoutParser.cpp` `parseControl()` 对非 4 类特殊解析器（menu-bar/context-menu/splitter/tree-view）的内建类型缺 `rect` 键补 `{0,0,0,0}` 并 `logWarn`（`jIn.is_object()`/image-button 别名覆盖/组件实例原始 JSON 不变/槽根既有补零不改）；`parseRect` 百分比字符串捕获异常+有限性校验，非法/溢出/NaN 回退 0；不改公开 API/ABI/Binding/schema/PropertyNames(805)/组件包格式。
- 测试：新增 `test/test_cr_component_template_missing_rect.cpp`（注册 `UI_TEST_EXECUTABLES`）SDL3 Debug **35/35**（含 T8 `"NaN%"` 非有限分支）（T1~T9；循环轮次按回归时长收敛为 T2/T3/T5=15、T5 文件=3、T6=3×16；T7 context-menu 按既有 create+syncSize 正尺寸断言；T8 覆盖 `"bad%"`/`"1e999%"`/`"NaN%"`；T9 22 类零矩形 + win-frame 100x60/numeric-up-down 38x0 类最小尺寸例外；测试为 SDL3 Debug 本机实测，核心解析器与后端无关，三后端 Release DLL 已重建并同步）；可运行示例 `layouts/cr_component_missing_rect.json` strict PASS 并纳入 `layouts_strict`；tools ctest Debug/Release **84/84**（重配置 tools 纳入新布局；日志 `Temp/ctest_cr20270101001_release.log` / `Temp/ctest_cr20270101001_debug.log`）；无视觉变化/无截图刷新。
- 验证：SDL3 Debug 全量回归 **106 OK / 0 FAILED**（`Temp/regression_sdl3_round2.log`；首轮既有 test_release_binding_probe CR29001 句柄地址复用偶发断言单独复跑 6 次 154/154 通过，次轮 106 OK）；`make_release` 重建三后端并同步 `release/`/设计器 submodule：306 文件零差异、docs 199 文件一致、schema 3 文件一致、headers PASS 805；最终 hash `UICornerstone.dll` `5dd800a173d4aeac6e97aa3c8ac86063`（sdl3 `421170339a39926056c3db97a3eec15d`/sfml `6d844662b95b036e33bec91708eb8ee3`/raylib `e902749ab5c90e784cb4c099d07569f2`）。
- 旧实现失败性说明：未在引擎侧重编旧构建；采用 nlohmann 源码 `JSON_ASSERT` 证据 + 设计器旧 Release DLL `cef1629f…` 最小探针约 1/5 复现 `0xC0000005`（补 rect 40 循环零崩溃）；旧 Debug 依据 nlohmann 3.12 const `operator[]` `JSON_ASSERT` 缺 rect 确定性断言中止（源码证据 `subModules/json/include/nlohmann/json.hpp:2168-2179`）。
- 文档：`docs/advanced/components.html`、`docs/appendix/declarative-syntax.html`、`docs/appendix/debugging.html:65`、`README.md` 同步；设计文档 `design/CR20270101001_ComponentTemplate_MissingRect_Design.md` 回填实施/验证记录。
- 独立代码检视第 1 轮（2027-01-01，全新只读会话）：**通过（无阻塞）**；6 项非阻塞建议 N1–N6 已全部整改（README 测试表补齐；测试注释/设计 §6.1 同步；T8 增 `"NaN%"` 断言 35/35；环境口径明确 SDL3 Debug + 三后端 Release DLL；旧实现证据口径明确未引擎侧重编旧构建；保存 tools ctest Debug/Release 84/84 日志），重跑全量回归 106 OK / 0 FAILED。
- 独立代码检视第 2 轮（2027-01-01，全新只读会话）：发现 2 项阻塞（设计文档/requirements/history 缺第 1 轮代码检视记录且状态仍待第 1 轮；README 测试表空行+合并行破坏）与 3 项非阻塞（T6 注释 20→3；设计 §3.1 三后端实测旧表述；§6.1/§8 旧构建实测旧表述），本轮已全部整改。
- 独立代码检视第 3 轮（2027-01-01，全新只读会话最终复核）：**通过（无问题）**；B1/B2 与 3 项非阻塞全部落实，源码/测试 35/35（SDL3 Debug）、ctest Debug/Release 84/84、全量回归 106 OK / 0 FAILED、发布同步（306 文件零差异/199/3/headers 805 PASS）与哈希一致，无阻塞或非阻塞遗留。
- 状态：设计器项 closed（原状态未改）；引擎项 closed（实施/验证/发布/子模块同步完成；第 1~3 轮独立代码检视通过（第 3 轮无问题），待设计器只读检视与联调复验）。



#### 2027-01-01 设计器交付复检与集成复验记录（引擎镜像汇总，通过，无阻塞项）

- 设计器只读代码检视意见：`CornerstoneDesigner/Temp/CR20270101001_引擎代码检视意见.md`；结论 **通过（无阻塞项，无中/高风险问题）**：确认 `parseControl()` 缺 `rect` 补 `{0,0,0,0}` + 诊断（排除 4 类自带默认、组件实例/槽根语义不变、`image-button` 覆盖、正常路径无拷贝无新增日志）、`parseRect` 百分比异常/有限性加固与设计 v1.6 一致；测试 35/35、SDL3 Debug 全量 106 OK / 0 FAILED、tools ctest Debug/Release 84/84、`layouts/cr_component_missing_rect.json` strict PASS；release/子模块 306 文件零差异、docs 199、schema 3、headers 805 PASS，交付哈希 `UICornerstone.dll` md5 `5dd800a173d4aeac6e97aa3c8ac86063`（SHA256 `0dc0585cd8ccf6853345be5c252064732d11c3b60b3953bb85013b307c3b3bd3`）等一致。
- 设计器集成复验：同步 `subModules/UICornerstone` 新交付物后重建 Debug/Release（零警告）；Debug/Release `auto=2` 均 **1736/0**、`auto=1`/`auto=3` 通过；`make_release` 重打包发布包 `auto=1`/`auto=3`/`auto=2`（1736/0）通过，exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`，日志归档 `Temp/final_pkg_auto2_86e7.log`；docs↔release/docs 0 差异。
- 状态：设计器项 closed（已集成复验通过，原状态未改）；引擎项 closed（实施/验证/发布/子模块同步、文档检视与代码检视/设计器复检集成闭环完成；Debug/Release auto=2 1736/0、发布包重打包通过）。

### CR状态

#### 设计器：closed（2027-01-01 自测夹具补齐合法 rect，规避引擎 legacy 缺 rect 回退路径偶发崩溃；同日设计器评审引擎设计稿 v1.4 通过，接受 D1/D2/D3；引擎实施交付只读代码检视通过并完成子模块/发布集成复验）
#### 引擎：closed（2027-01-01 实施/验证/发布/子模块同步完成；第 1~3 轮独立代码检视通过（第 3 轮无问题）；最终 DLL md5 `5dd800a173d4aeac6e97aa3c8ac86063`；设计器交付只读代码检视通过并完成 Debug/Release auto=2 1736/0 与发布包集成复验）
