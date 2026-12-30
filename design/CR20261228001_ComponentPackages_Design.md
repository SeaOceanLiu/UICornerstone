# CR20261228001 设计：实例级组件包独立加载、可选映射表与布局解析集成（design/19 v0.15 阶段 R）

> 状态：**设计 v1.8（2026-12-30 镜像同步设计器闭环；2026-12-28 设计器评审通过（无阻塞项），用户确认实施；阶段 R 引擎实施、三后端验证、release/设计器子模块交付完成；独立代码检视第 7 轮复核通过（无阻塞），见 §16；设计器阶段 R 联调验收已 closed，引擎项 closed）**
> 需求基线：设计器 `D:/GitSpace/CornerstoneDesigner/design/19_主题样式与组件部件导出导入及独立加载设计.md` **v0.15**（独立文档检视与引擎复核均通过，无阻塞项；CR20261228001 阶段 R）
> 关联基线：设计器 `design/25_社区建设设计.md` **v0.9**、`design/23_用户自定义控件与跨平台插件系统设计.md` **v0.9**
> 引擎评审：`design/19_主题样式与组件部件导出导入及独立加载设计_引擎评审意见.md` **v1.1**（§4 实现契约、§9.3 落实提醒）
> CR：`D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261228001（设计器 closed / 引擎 closed；设计器联调验收 2026-12-29 完成）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261228001（本 CR 引擎分析/设计记录）
> 类型：requirement（引擎新增实例级组件包加载、可选组件映射表绑定与布局解析集成）
> 约束：本 CR 只新增运行时组件包能力，不改变既有 `LoadLayout` 对旧布局内嵌 `components`/`theme` 的解析语义、`ApplyTheme` 行为、既有 C ABI/Binding/DynamicApi 行为或 `tools/LayoutValidator.cpp` 既有校验集；引擎不修改设计器只读仓库（设计器仓仅 `release/` → `subModules/UICornerstone/` 交付通道）。

## 1. 背景、目标与范围

### 1.1 需求来源

`design/19` v0.15 定义标准组件包（`.ccomp.json`）与可选组件映射表（`.ccompmap.json`）格式及引擎运行时契约（§5.2、§7.2、§8、§9 阶段 R）；设计器已登记 CR20261228001 并请求引擎立项设计。本 CR 覆盖：

1. 核心库实现标准组件包严格校验（或抽取与现有 validator 共享的校验代码），不调用/依赖 `tools/validate_layout.exe` 或设计器；叶 part 白名单来自 `PartTypeRegistry`（与 `docs/schema/part-types.json` 同源），`{{prop}}` 占位符按现有 `LayoutValidator` 规则允许；旧布局内嵌 `components`/`LayoutParser` 宽松行为保持不变。
2. 每 `UIContext`（含 `CreateViewport` 子视口）独立包注册表与绑定表（默认原名绑定 + 可选显式映射绑定），包定义不可变、默认原名可用、映射为稀疏增量、整表/整包原子失败、无卸载/热更新/隐式跨视口继承。
3. 布局解析集成：解析优先级“内建控件 > 布局内嵌 `components` > 实例组件可见名 > 插件（v1 空）”；包内源组件名为规范身份，包内模板/`parts` 仅内建或同包组件；布局内嵌组件模板 `type` 与 `parts[*].schema` 可引用可见包名并按优先级映射到源组件；同名遮蔽、冲突原名解析、嵌套 `parts`/槽控件/子视口隔离全部闭合。
4. 可选映射表 `cornerstone.component-map` 的严格校验、稀疏增量绑定、冲突判定与原子应用。
5. C ABI / C++ Binding / DynamicApi 加载与结果接口：操作函数、结果/诊断结构、所有权、错误分类、线程约束、缺符号安全。
6. `contentHash` 规范化与哈希算法（仅 `components`，不含 `meta`/包外壳）。
7. 资源/深度上限、三后端 Debug/Release 自动化测试、文档/用户手册/示例/release 交付与既有回归锁定。

### 1.2 目标与验收标准

- **正确性**：按 `design/19` v0.15 §8 全量语义实现；标准包严格校验与旧布局兼容双侧测试均通过；映射表原子失败；解析优先级/别名/`parts`/子视口隔离有可复现测试；所有新增 C ABI 符号可经 Binding/DynamicApi 调用，旧 DLL 缺符号安全。
- **一致性**：核心严格校验与 `tools/LayoutValidator.cpp` 共享叶 part/占位符校验实现，现有 `tools` ctest 集合不回归；`PartTypeRegistry` 与 `docs/schema/part-types.json` 同源；组件名 Unicode 类别表固定 Unicode 15.0.0 并由生成脚本 `--check` 校验。
- **稳定性**：输入大小/深度/数量与实例容量有明确上限与错误码；失败不修改实例状态；UI 线程约束明确；三后端 Debug/Release 回归通过。
- **交付**：本设计经设计器与用户评审通过、独立文档检视通过后方可实施；实施后刷新文档/示例/release 并走独立代码检视闭环。

### 1.3 非目标

- 不实现主题包运行时加载（`.ctheme.json` 仍由宿主解包后调用 `ApplyTheme`）。
- 不支持原生插件/自定义控件类型与依赖（v1 组件包仅内建控件 + 声明式组件；后续插件 CR 另定）。
- 不提供运行时卸载包/解绑/覆盖显式绑定/热更新/替换包内容/对已展开控件追溯重解析。
- 不提供跨视口隐式继承/共享（需要时宿主对每个 `UIInstance` 分别加载）；不提供进程级全局注册表。
- 不做设计器侧导入导出/映射表生成工具（阶段 A/G 为设计器侧工作，设计器已并行推进）；不修改设计器仓库。
- 不把外部资源（图片/动画/字体/`resourceProviders`）打包或改写路径；不修改布局 JSON 或包文件。
- 不改变既有 `LayoutParser` 对布局内嵌 `components` 的宽松校验行为（非 Panel 根告警回退、非法定义告警跳过等保持）；不改变 `tools/validate_layout` 既有布局校验规则/错误集合（仅内部共享叶 part 校验实现，输出语义保持一致）。

## 2. 现状与源码事实（2026-12-28 只读核对）

| 事实 | 源码位置 | 对本 CR 的影响 |
|---|---|---|
| 每次 `UICornerstone_LoadLayout` 新建局部 `LayoutParser`，注入 `dataContext`/视口目标/主题运行时并注册 actions；`LoadLayoutFromFile` 读取资源后转 `LoadLayout` | `src/UICornerstoneAPI.cpp:1938-2054`（`LoadLayout`；`parser.setViewportTarget/setThemeRuntime` `:1960-1961`）、`:2056-2066`（`LoadLayoutFromFile`） | 需新增实例包/绑定视图注入；重复 `LoadLayout` 沿用实例当前状态 |
| `LayoutParser::parseLayout` 先 `parseComponents(j)` 再解析 controls/layouts；`parseComponents` 仅写入 parser 局部 `m_components` | `src/LayoutParser.cpp:63-221`（`:167` 调用）、`:4749-4827` | 布局内嵌定义仍为局部状态；实例包定义独立解析 |
| `LayoutParser::clear()` 清 `m_components` 等局部状态；`reset()` 额外清 handlers | `src/LayoutParser.cpp:281-308` | 实例包表必须存 `UIContext`，不得挂在 parser |
| `m_components` 直接引用点：`parseControl` `:472`、`prefixIds` `:4949`、`buildComponentChildSegments` `:5026`、`injectNestedComponentPartOverrides` `:5066`、`applyComponentParts` `:5177`、`instantiateComponent` `:5464` | `src/LayoutParser.cpp` | 阶段 R 逐点改为作用域感知解析；包内源名/可见别名分离 |
| `parseComponents` 旧 `knownTypes` 仅 18 项，缺 10 项（`numeric-up-down/splitter/list-view/status-bar/tab-control/context-menu/image/animation/shape/image-button`）；`parseControl` 实际 27 个布局类型分支 + 旧别名 `image-button` 降级 branch | `src/LayoutParser.cpp:402-471`、`:4756-4764` | 严格包校验必须用完整冻结集合；旧 parser 行为不改 |
| `UIInstance` 即 `UIContext*`；`CreateViewport` 新建独立 `UIContext` 并 `initialize()`，不复制 owner 的 `actions`/`themeRuntime`/`controlsById` 等实例状态 | `include/UICornerstoneAPI.h:34`、`include/UIContext.h:40`、`src/UICornerstoneAPI.cpp:536-565` | 包表/绑定表按 `UIContext` 隔离；子视口初始为空，需分别加载 |
| `UIContext` 有 pimpl 先例（`EmbeddedConfigStore`/`NestedPartStore`），构造/析构在 `.cpp` | `include/UIContext.h:153-154`（构造/析构声明）、`:223-224`（pimpl 成员）、`src/UIContext.cpp` | 可加 `std::unique_ptr<ComponentPackageStore>` 而不向公共头暴露 json/实现细节 |
| 核心 `PartTypeRegistry` 由构建期 CMake 注入 `docs/schema/part-types.json` → `PartTypeRegistryData.generated.h`，`selfCheck()` 校验 schema/字段/typeRef；字段类型/枚举/typeRef 数据结构可复用 | `CMakeLists.txt:32-44`、`include/PartTypeRegistry.h:8-34`、`src/PartTypeRegistry.cpp` | 核心严格校验以 `PartTypeRegistry` 为叶白名单；与 tools 共享纯校验模块 |
| `tools/LayoutValidator.cpp` 独立编译（只依赖 PropertyNames.h/nlohmann/part-types.json 拷贝），不链接核心库；组件/parts 校验主要位于 `:1038-1342`，`validateEmbeddedPart` `:559+`，`isPlaceholderValue` `:84`；既有测试覆盖组件 parts 正/负例 | `tools/CMakeLists.txt`、`tools/LayoutValidator.cpp` | 抽取共享纯校验代码（编译进核心与 tools）并保持既有 validator 结果集；核心不得调用 `validate_layout.exe` |
| `LayoutParser::replacePlaceholders` 对整串/嵌入 `{{name}}` 单遍替换（trim 占位名）；`LayoutValidator::isPlaceholderValue` 判定 `s.size()>=4 && 前缀 "{{" && 后缀 "}}"`（不 trim） | `src/LayoutParser.cpp:4844+`、`tools/LayoutValidator.cpp:84-88` | 模板默认 `parts` 值中的合法 `{{prop}}` 按 `LayoutValidator` 口径放行 |
| `nlohmann::json::parse` 默认对象重复键后者覆盖（不报错）；仓库当前无 SHA-256 实现；`testing_scripts/gen_unicode_width_table.py` 仅生成 Unicode 15.0.0 列宽表（Mn/Me/Cf + EAW），无 L*/N*/M* 类别表 | `subModules/json`、`src/`、`testing_scripts/gen_unicode_width_table.py` | 新增强制重复键拒绝的严格 JSON 入口、自包含 SHA-256、扩展 Unicode 生成器输出名称类别表并 `--check` |
| 现有 C ABI 以 `int` 返回/输出缓冲/handle（如 `UIEditHistoryStateHandle`）为主；Binding 纯动态加载 `binding/src/DynamicApi.cpp` 手工 `RESOLVE` 表，缺符号通过空指针降级；`test_release_binding_probe.cpp` 已覆盖 release 头与缺符号安全探针 | `include/UICornerstoneAPI.h`、`binding/src/DynamicApi.{h,cpp}`、`binding/include/UICornerstone.h:60+`、`test/test_release_binding_probe.cpp` | 新增结果 handle + 访问函数模式，沿用 DynamicApi 显式解析与缺符号安全规范 |
| Release 交付结构：`release/binding/include` 含 `UICornerstone.h`/`UICornerstoneAPI.h`；`release/include` 仅 `PropertyNames.h`；`test_release_binding_probe` 使用 `release/binding/include` 编译 | `release/`、`test/CMakeLists.txt:203`、`design/guidelines/build.md` | 需同步 release/binding 头、文档、DLL/后端 DLL、示例；`PropertyNames.h` 键集无需变更 |

## 3. 架构与关键设计决策

### 3.1 分层与数据流

```mermaid
flowchart LR
    Host["Host / 设计器 / Binding"] --> API["C ABI: ComponentPackageAPI"]
    API --> Strict["StrictJson\n重复键/深度/UTF-8"]
    API --> Store["ComponentPackageStore\n(每 UIContext 独立)"]
    Strict --> Val["ComponentValidation\n(共享纯 C++ 校验)"]
    Val --> PTR["PartTypeRegistry\n(编译期注入)"]
    Val --> UNT["UnicodeNameTable\n(Unicode 15.0.0)"]
    Val --> Store
    Store --> HASH["ComponentHash\n规范 JSON + SHA-256"]
    Store --> Ctx["UIContext 包注册表/绑定表"]
    Ctx --> Resolver["LayoutParser 注入只读解析视图"]
    Resolver --> Parser["LayoutParser\n内建 > 布局内嵌 > 实例可见名"]
    Val -. "tools 构建拷贝共享源码" .-> Tool["tools/LayoutValidator.cpp\n(既有校验集不变)"]
```

新增/修改模块职责：

| 模块 | 职责 |
|---|---|
| `src/StrictJson.{h,cpp}` | 严格 JSON 解析（UTF-8 校验、重复对象键拒绝、嵌套深度上限、可选 UTF-8 BOM 剥离、语法错误诊断）；核心包/映射表加载共用 |
| `src/UnicodeNameTable.h` | 生成的 Unicode 15.0.0 非 ASCII L*/N*/M* 码点区间表（只读静态，O(log R) 查询）；仅内部头 |
| `src/ComponentValidation.{h,cpp}` | 纯 C++/nlohmann 共享校验：内建类型/保留名集合、组件名白名单、`{{prop}}` 占位符谓词、part token、叶 part 字段/类型/typeRef 校验、标准包结构与组件/parts/依赖图严格校验、映射表结构校验；不依赖核心控件/后端/SDL；由核心与 `tools` 共同编译 |
| `src/Sha256.{h,cpp}` / `src/ComponentHash.{h,cpp}` | 自包含 SHA-256（FIPS 180-4）；`components` 规范化 JSON 与 `contentHash`（小写 64 hex） |
| `src/ComponentPackageStore.{h,cpp}` | 实例级包注册表/绑定表/可见名解析/映射投影/结果显示；事务式 copy-on-write 提交；供 `LayoutParser` 只读视图 |
| `src/ComponentPackageAPI.cpp` | 新 C ABI 导出函数、结果 handle 分配/释放、查询访问器 |
| `include/UICornerstoneAPI.h` | 新增枚举/结构/常量/函数声明 |
| `include/UIContext.h` + `src/UIContext.cpp` | 增加 `ComponentPackageStore` pimpl 成员、UI 线程 id；销毁/创建视口自动空表；不继承 owner |
| `include/LayoutParser.h` + `src/LayoutParser.cpp` | 注入只读解析视图；作用域栈/帧；替换 6 处 `m_components` 解析判断（`parseComponents` 保留局部登记/补遮蔽告警，为第 7 个接入点）；源名规范身份/别名入口/parts 解析 |
| `src/ComponentPackageKeys.h`（核心内部，仅 store/API 使用） | 包/映射表 JSON 字段常量（不加入 `PropertyNames.h`，避免扩大 `LayoutValidator` 布局键全集）；`ComponentValidation.{h,cpp}` 自包含校验所需键常量、不依赖此头，便于 tools 仅拷贝三文件构建 |
| `tools/LayoutValidator.cpp` + `tools/CMakeLists.txt` | 共享 `ComponentValidation`/`UnicodeNameTable`（构建期拷贝入 generated），叶 part/占位符校验委托共享实现；布局遍历/诊断/严格规则输出保持原语义 |
| `CMakeLists.txt` | `CORE_SOURCES` 加入新 `.cpp`（static 与 DLL 目标共用清单） |
| `binding/include/UICornerstone.h`、`binding/src/UICornerstone.cpp`、`binding/src/DynamicApi.{h,cpp}` | C++ 结果结构/封装方法、DynamicApi 指针/RESOLVE/缺符号检查 |
| `testing_scripts/gen_unicode_width_table.py` | 扩展同时生成/检查 `UnicodeNameTable.h`（`--check` 核验两表，Unicode 15.0.0） |
| `test/`、`docs/`、`README.md`、`binding/samples/` | 测试、用户手册、示例、release 交付 |

### 3.2 关键架构选择与排除方案

| 决策 | 采用方案 | 排除方案与理由 |
|---|---|---|
| 严格校验归属 | **核心 + tools 共享纯校验单元 `src/ComponentValidation.{h,cpp}`**；核心用 `PartTypeRegistry` 适配 `PartCatalog`，tools 用其加载的 `part-types.json` 适配；包专用包装校验（外壳/meta/identity/依赖图/槽遍历）放共享单元并由核心调用 | 核心仅自实现一份：与 `LayoutValidator` 三处漂移风险高（P1-4 明确要求共享/对齐）；核心调用 `validate_layout.exe`：进程外依赖、不可用且违背需求；直接链接核心进 tools：tools 需拖入后端/控件全量源码，破坏独立工具边界 |
| 解析集成 | `LayoutParser` 增加只读 `ComponentPackageStore*` 注入 + 当前组件作用域帧；不把包组件并入 `m_components` | 把包组件复制进每次 `m_components`：丢失源名/包作用域边界与不可变语义，包内引用可能被布局同名组件污染，无法排序优先级/别名；把包表放 parser：重复 `LoadLayout` 丢失实例表 |
| 可见名/源名身份 | 包定义以 `(package, packageVersion, sourceName)` 为规范身份；可见名仅绑定入口；包模板内部引用/默认实例 id 用源名；布局内嵌 `parts[*].schema` 与直接子节点 `type` 按规范身份匹配 | 统一用可见别名展开模板：包内模板引用会被别名冲突/布局局部遮蔽污染，且别名映射后内部 `parts` 路径/诊断不稳定 |
| 存储与原子性 | 每 `UIContext` 一个 `std::unique_ptr<ComponentPackageStore>`；加载/映射在副本上校验并应用成功后 swap 提交（强异常安全） | 全局注册表：违反实例隔离/子视口隔离；就地修改后失败回滚：异常/中途诊断易留下半更新，难原子保证 |
| 严格 JSON | 基于 nlohmann SAX/解析回调构建 DOM，同时跟踪对象键集合拒绝重复键；先尺寸检查再解析，嵌套深度保护；接受可选 UTF-8 BOM（剥离后解析） | 直接用 `json::parse`：重复键静默覆盖不满足设计；预扫描正则检测键：无法可靠处理转义/嵌套/字符串；自写完整 JSON 解析器：重复造轮子 |
| contentHash | 仅取解析后的 `components` 值做规范化 JSON（对象键 UTF-8 字节序、无空白、确定性字符串/数值输出），加域前缀后 SHA-256 小写十六进制 | 对原始文件字节哈希：空白/键序变化误判不同；FNV/CRC/`std::hash`：跨平台不稳定/非加密强度；包含 `meta`/外壳：展示元数据变化误判内容变化 |
| C ABI 结果 | 操作返回不透明 `UIComponentResultHandle`，结果内保存不可变拷贝；提供只读访问器与 `FreeComponentResult`；失败也返回结果对象（除分配失败） | 调用方预分配固定大数组：组件名最长 256B/绑定数上限 4096，结构臃肿且易截断；回传 JSON 字符串：Binding 仍需二次解析、无编译期结构；返回指针由实例覆盖：并发/生命周期脆弱 |
| Unicode 名称规则 | 固定 Unicode 15.0.0 生成 L*/N*/M* 区间表（791 区间/140,323 码点，`O(log R)` 查询），仅加载时校验；复用/扩展既有 Unicode 宽度生成脚本 | 运行期 ICU/平台 locale：版本/环境漂移，无依赖；仅用 `iswalpha`：C locale/平台差异大，无法保证与设计器一致 |

## 4. 标准组件包严格校验设计

### 4.1 输入与严格 JSON（`StrictJson`）

- 输入形式：UTF-8 JSON 文本（C ABI `...Json`）或 UTF-8 文件路径（`...FromFile`，直接文件系统读取，不经 `ResourceProvider`）。文件读取前按上限检查，不将超限文件整体读入内存。
- 允许文件/文本开头单个 UTF-8 BOM（`EF BB BF`）并剥离；其余非法 UTF-8 字节（过长编码、代理码点、截断序列等）拒绝。UTF-16/32 BOM 按非法 UTF-8/JSON 语法拒绝。
- 严格解析要求：
  1. 顶层必须为 JSON object；顶层非 object（数组/`null`/字符串/数值/布尔）或 JSON 语法错误均返回 `UI_COMPONENT_ERR_JSON_SYNTAX`。
  2. **任意嵌套对象出现重复键即拒绝**（`UI_COMPONENT_ERR_JSON_DUPLICATE_KEY`），不得静默取末值；诊断消息带重复键名与字节/行位置（路径可尽力填充）。
  3. JSON 嵌套深度 > `UI_COMPONENT_JSON_MAX_DEPTH`（64）返回 `UI_COMPONENT_ERR_JSON_DEPTH`；解析器递归/栈有界。
  4. 顶层/组件/映射表内的未知字段：**忽略、不拒绝、不告警（静默忽略）**（设计 v0.15 "是否告警由引擎 CR 定稿"→本 CR 定为静默忽略）。不写回文件、不对外暴露/不持久化原始外壳与未知字段，也不提供查询/写回 API；内部不可变的 `components` 解析树保留原始内容用于 `contentHash` 与既有解析，未知字段不参与运行时语义（有语义字段按校验规则处理）。
  5. 重复键检查覆盖所有对象，包括 `meta`、`components` 组件名、`props`、`parts`、`template` 全部嵌套对象、映射表 `map` 的键/包组内字段等；数组顺序保留。
- 解析失败不进入后续校验、不修改实例。

### 4.2 包外壳、meta 与生效包身份

校验顺序：先 `format` → `version` → `meta` 类型 → 计算生效身份 → `components` 结构/内容（详见 §4.6）。

- `format`：必须为 string 且精确等于 `"cornerstone.components"`；缺失/非字符串/其它值（含 `cornerstone.theme`、`cornerstone.component-map`）→ `ERR_FORMAT`。
- `version`：必须为 JSON 整型（`is_number_integer() || is_number_unsigned()`；拒绝 `1.0`、`"1"`、`true`、`null`），正整数且 `== 1`（当前支持版本 `kSupportedPackageVersion=1`；`>1` 报版本过新错误，但统一错误码 `ERR_VERSION`）；缺失/非整型/≤0/过大 → `ERR_VERSION`。
- `meta`：可选；若存在必须为 object，否则 `ERR_META`。`meta.id`/`meta.version` 若存在必须为 string（允许空串）；类型不符（含 null/number/bool/object/array）→ `ERR_META`，即使显式覆盖已提供也先拒绝。`meta` 其它字段仅需通过严格 JSON 解析，不参与运行时校验/哈希。
- 生效身份逐字段计算：
  - 定义 `trimAscii(s)`：去除首尾 ASCII 空白（`0x09..0x0D`、`0x20`）。
  - `package` = 若非空（`trimAscii(override)` 非空）取 `trimAscii(override)`，否则取 `trimAscii(meta.id)`（meta 缺失/id 缺失视作空串）。
  - `packageVersion` 同理：显式 `packageVersionOverride` 优先，否则 `trimAscii(meta.version)`。
  - 允许只覆盖一个字段；显式覆盖为空串/NULL/仅 ASCII 空白视为未提供；`meta.id`/`meta.version` 允许空串（若显式有效覆盖存在则有效）。
  - 最终 `package` 与 `packageVersion` 均须非空（trim 后）；任一为空 → `ERR_IDENTITY`。
  - 生效身份为 trim 后字符串；后续注册键/映射表匹配/结果返回均用生效值。`meta` 缺失但显式提供两个覆盖值时合法。
- `components`：必须存在、为 object 且非空（空对象拒绝 `ERR_COMPONENTS`）；组件数 > `UI_COMPONENT_MAX_COMPONENTS` → `ERR_LIMIT`。

### 4.3 内建类型全集、保留名与组件名可执行规则

**内建布局控件类型全集（冻结为 27 + 历史别名 1 = 28 个保留名，精确大小写/UTF-8 字节比较）**：

`label`、`button`、`edit-box`、`combo-box`、`text-area`、`code-editor`、`check-box`、`progress-bar`、`slider`、`scroll-bar`、`panel`、`win-frame`、`color-picker`、`popup`、`confirm-popup`、`dialog`、`context-menu`、`menu-bar`、`numeric-up-down`、`splitter`、`tree-view`、`list-view`、`tab-control`、`image`、`animation`、`shape`、`status-bar`、`image-button`（旧别名，保留占用）。

- 非布局内部类型 `menu-item`、`menu-panel`、`handle-control` **不列入**保留集合（设计 v0.15 留引擎确认；它们不是布局/模板 `type` 解析入口，`parseControl` 无对应分支）；因此可作为组件名（但实际业务建议避免混淆）。
- 不得以 `LayoutParser::parseComponents` 旧 `knownTypes`（仅 18 项）作为校验依据；`prefixIds` 等旧路径保持既有行为。
- **组件名/映射目标名可执行白名单**：
  1. 值必须为合法 UTF-8 字符串（严格 UTF-8 解码：拒绝非法字节、过长编码、UTF-16 代理区 `U+D800..DFFF`、超出 `U+10FFFF`）；按 UTF-8 字节精确比较、区分大小写、不做 NFC/NFKC 归一化。
  2. 长度按 Unicode 码点计 1–64（含 64；≥65 拒绝）；空串拒绝。
  3. 允许字符：
     - ASCII：仅 `A-Z`、`a-z`、`0-9`、`_`、`-`；其余 ASCII（空白、控制字符、标点符号如 `.` `:` `/` `\` `$` `@ # + % & ( ) [ ] { } ! ? , ; = " '` 等）禁止。
     - 非 ASCII：仅允许 Unicode General Category `L*`（字母）、`N*`（数字）、`M*`（组合记号）；其他类别（`P*` 标点、`S*` 符号/emoji、`Z*` 空白、`C*` 控制/格式/私用/未分配等，包括全角标点 `，`/`。`、表意空格 `U+3000`、emoji、ZWJ `U+200D`、组合格式等）禁止。
  4. 不得包含连续两个下划线 `__`（任意位置；单 `_` 允许，首/尾 `_` 允许）。
  5. 首字符无额外限制（ASCII 字母/数字/`_`/`-` 及允许的非 ASCII L/N/M 均可起始）。
  6. 不得与上述 28 个保留名精确相等（`Button`/`PANEL` 等因大小写不同允许；`image-button` 拒绝）；不与 `PartTypeRegistry` 叶 schema 另设冲突限制（叶 part schema 属内建类型子集/已含，组件名不可能与叶 schema 同名当为内建已拒）。
- **Unicode 数据来源**：固定 Unicode 15.0.0（本机 `unicodedata.unidata_version == "15.0.0"`）；扩展 `testing_scripts/gen_unicode_width_table.py` 同步生成 `src/UnicodeNameTable.h`（非 ASCII `L*/N*/M*` 区间数组：791 个区间、140,323 码点；`O(log R)` 二分查询，静态只读、无运行期分配；ASCII 规则由代码显式判定不使用表）。`--check` 逐字节校验宽度表与名称表。脚本拒绝其它 Unicode 版本；样本断言（供生成器与单元测试共享）：`é`/`中`/`かな`/`한`/`٠`（Nd）/`\u0301`（Mn）/`Ａ`（Lu）允许；`，`（Po）/`。`（Po）/`·`（U+00B7 Po）/`😀`（So）/`\u200D`（Cf）/`\u3000`（Zs）拒绝。表/规则变更需新 CR 并同步设计器共享样本。
- 函数形态（共享）：`bool isReservedControlType(const std::string&)`、`bool isValidComponentName(const std::string&, std::string* err)`；错误路径统一 `UI_COMPONENT_ERR_NAME_INVALID`（映射 target 名 `UI_COMPONENT_ERR_TARGET_NAME_INVALID`）。

### 4.4 组件定义、模板、props、parts 与依赖图校验

实现于共享严格校验入口 `validateStandardComponents(const json& components, const PartCatalog&, ValidationResult&)`（接受已解析 `components` object；返回首个失败或成功）。

**单个组件定义**（按组件名 UTF-8 字节升序校验以保证诊断确定性）：

1. 定义必须为 object；`template` 必须存在且为 object；`template.type` 必须为 string 且 `== "panel"`（否则 `ERR_TEMPLATE_ROOT`）。模板根 `children`（若存在且为 array）中的直接子对象若 `id == "$root"` → `ERR_PARTS`（**无条件执行**，无论组件是否声明 `parts`；非 array/非对象子元素在下方遍历校验）。
2. `props`：可选；存在时必须为 object（否则 `ERR_PROPS`）；每个 prop 值为 object 且含 string `type` ∈ {`"string"`,`"number"`,`"bool"`}（否则 `ERR_PROPS`）；其它字段（如 `default`）允许并保留，不校验默认值类型（与既有规则一致）。
3. **控件节点树遍历**（供模板引用校验、依赖图、节点计数与默认 `parts` 校验共用；实现分为 `visitControl` 与 `scanStructure` 两个函数）：
   - `visitControl(controlNode, ptr)`（仅处理真实控制节点）：
     - 控制节点必须为 object 且含可解析 `type`（见下）；节点计数 `controlNodeCount` **含模板根**（模板根计 1；所有 `visitControl` 节点含 children/槽控件均计入），超过 `UI_COMPONENT_MAX_CONTROL_NODES`（每组件 16,384）→ `ERR_LIMIT`。
     - `children`：若存在必须为 array；每个元素必须为 object 控制节点并调用 `visitControl`；非 object 元素 → `ERR_REFERENCE`（节点结构非法）。
     - `tabs`：若存在必须为 array；每个 tab 元素必须为 object（非 object → `ERR_REFERENCE`）：
       - 若含 `page`：必须为 object → `visitControl(page)`；存在但非 object → `ERR_REFERENCE`；**缺失 `page` 视为无页 tab，允许**（与 `LayoutParser`/`TabControl::addTab(nullptr)` 空页及 schema 未要求 `page` 必填一致）；
       - 将去掉 `page` 后的 tab 对象视图（其余字段组成的对象，保留原字段键）交给 `scanStructure`（在对象层识别 `leadingControl`/`trailingControl` 等槽键并发现槽控件；不把 tab 数据对象自身字段 `type` 当控件）。
     - 对本控制节点除 `children`/`tabs`/`props`/`parts`/`events`/`bind` 之外的字段：字段名为槽键（`leadingControl`/`trailingControl`/`editorControl`）时按槽控件规则（必须 object → `visitControl`）处理；`cellControls` 按下方 `cellControls` 规则处理；其余字段值调用 `scanStructure(value)`（发现 `items`/`columns`/`rows`/`cells`/`menus` 等数据子树内的槽控件）。
     - 控制节点 `parts` 字段：内建控件节点存在 `parts` → `ERR_PARTS`；组件实例节点（`type` 指向同包组件）的 `parts` 作为模板默认 parts 在下方第 5 点校验。
     - **组件实例节点不展开模板结构扫描**：当控制节点 `type` 解析为同包组件实例时，完成类型/依赖校验与 `parts` 默认值校验后即返回，不把该节点上的 `children`/`tabs`/`leadingControl`/`trailingControl`/`editorControl`/`cellControls`/`items`/`columns`/`rows` 等字段当作模板结构或槽控件（这些节点字段是传给组件模板的 props 值，由 `replacePlaceholders` 消费；即使 prop 名恰为 `leadingControl`/`children` 等也不得误判为槽控件/依赖/结构错误）；仅 `parts`/默认 props 等按组件实例语义处理。
   - `scanStructure(value, ptr)`（仅扫描数据/结构子树中的槽控件；不把数据对象自身 `type`/`children`/`tabs`/`page` 当控制节点）：
     - value 为 array → 递归每个元素 `scanStructure`。
     - value 为 object：
       - 槽键 `leadingControl`/`trailingControl`/`editorControl`：若存在必须为 object → 调用 `visitControl`；非 object → `ERR_REFERENCE`。
       - `cellControls`：若存在必须为 array；每个元素必须为 object 且含 object `control` → 对 `control` 调用 `visitControl`；元素/`control` 非法或缺失 → `ERR_REFERENCE`。
       - 对其余字段递归 `scanStructure`（排除已处理的槽键 `leadingControl`/`trailingControl`/`editorControl`、`cellControls` 及 `props`/`parts`/`events`/`bind` 子树——这些键不重复下钻/不扫描；`props`/`parts`/`events`/`bind` 整子树跳过）。`children` 在数据子树中仅作为数据递归其元素以发现槽控件，**不得作为控制节点数组调用 `visitControl`**（TreeView `items[].children[]`、未知扩展数据对象中的 `children`/`type` 等数据节点不得被误判/误计数）；数据对象中若出现 `tabs`/`page` 键，仅作为普通数据递归（不赋予控制节点/页控件语义、不按页节点调用 `visitControl`/不重复访问）；`tabs[*].page` 只由控制节点 `visitControl` 处理。
   - 覆盖范围：TabControl `tabs[*].page` 及 tab `leadingControl`/`trailingControl`、ListView 列/行 `leadingControl` 与 `cellControls[].control`、TreeView 节点 `leadingControl`/`editorControl`（含多层 `items[].children[]` 数据递归）、Menu/ContextMenu 项 `leadingControl`、StatusBar 项 `leadingControl` 等；不把 `layout.type`、菜单项/分隔符数据对象自身 `type`、`parts`/`props` 定义对象、`cells` 数据/样式对象、`items`/`menus` 数据项自身 `type` 当控件类型/依赖（仅其槽字段中的对象按控件访问）。数据对象即使包含 `type`/`children`/`tabs`/`page` 等键也只按数据递归，不校验为控制节点（TreeView 多层 `items[].children[]` 与未知扩展数据对象为明确正例）。
   - **槽键误判边界（保留槽键约定）**：在**内建控件节点**的非排除数据/结构子树中，`leadingControl`/`trailingControl`/`editorControl`/`cellControls` 为引擎保留槽键——出现即按槽控件规则校验（非 object / `control` 非法 → `ERR_REFERENCE`），不得作为普通未知数据静默忽略；除这些保留槽键外的未知数据字段不按槽控件/控制节点解释（即使其值为带 `type`/`children`/`tabs`/`page` 的对象也仅按数据递归）。组件实例节点上的任意 props 字段（含与槽键同名者）不进入结构扫描（见上条）。正负例纳入 T5/T6：合法槽对象计入依赖/节点；保留槽键非 object 拒绝；内建控件数据中保留槽键非 object 拒绝；除保留槽键外的未知普通字段（即使含 `type`/`children`/`tabs`/`page`）不按槽控件/控制节点解释；组件实例 prop 名恰为 `leadingControl`（对象/字符串）合法不误判。
   - 控制节点 `type` 解析：
     - `type` 必须为 string；若匹配 28 内建保留名（含旧别名 `image-button`）→ 合法内建引用；
     - 否则若等于本包 `components` 中某个源组件名 → 添加依赖边 `owner -> type`，合法；
     - 否则 → `ERR_REFERENCE`（标准包必须自包含：引用当前项目/布局内嵌/其他包/插件/未知类型全部拒绝）。
     - 非 `object` 的控制节点/缺 `type` → `ERR_REFERENCE`。
   - `parts` 字段出现在**内建控件节点**上 → `ERR_PARTS`（普通控件不允许 parts）；出现在组件实例节点（`type` 为同包组件）上时作为模板默认 parts 校验（见第 5 点）。
4. **parts 声明**（定义顶层 `parts`，可选；存在必须 object，否则 `ERR_PARTS`；条目数 > `UI_COMPONENT_MAX_PARTS`(1024) → `ERR_LIMIT`）：
   - 收集模板根直接 `children` 中对象元素：`id` 为 string 的直接子控件映射 `id -> type`（`id == "$root"` 的直接子控件已在第 1 条无条件拒绝）。
   - 每个 `partName -> descriptor`：
     - `partName` 须为合法 part token：非空字符串，不含 `.`、`__`、`/`、`\`（复用共享 `isValidPartToken`），且 `!= "$root"`；否则 `ERR_PARTS`。
     - descriptor 必须为 object；`id` 与 `schema` 必须为 string（缺失/非 string → `ERR_PARTS`）。
     - **组件目标 part 判定**：`schema` 能在当前包 `components` 中解析为源组件（标准包内即 `components.contains(schema)`；`schema` 为内建保留名/叶 part 名时优先按叶注册表，因组件名不得与内建同名，无歧义）：
       - `id` 必须为合法 part token（`isValidPartToken`：非空、不含 `.`/`__`/`/`/`\`）且不得为 `$root`；否则 `ERR_PARTS`；
       - descriptor 仅允许 `id`、`schema` 两键（出现 `include`/`exclude`/`propertyMap` 及任何其它字段 → `ERR_PARTS`）；
       - `id` 必须是模板直接子控件 id，且该直接子控件经解析后的组件身份必须等于 `schema` 所指源组件（直接子 `type` 必须为本包同名组件；不匹配 → `ERR_PARTS`）；
       - 向依赖图添加边 `owner -> schema`（`parts[*].schema` 组件引用也是依赖边，用于循环检测）；
       - 此 part 定义在模板实例中可带 `parts` 嵌套覆盖（默认值另校验）。
     - **叶/根 part**：`schema` 须在 `PartTypeRegistry` 注册（`PartCatalog::find` 成功），否则 `ERR_PARTS`；
       - `id == "$root"`：仅 `spec.root == true` 且 `schema == "panel"`、模板根 `type == "panel"` 允许，否则 `ERR_PARTS`；
       - `id != "$root"`：必须为 part token、是模板直接子控件 id，且直接子控件 `type == schema`（字符串相等），否则 `ERR_PARTS`；`spec.child` 必须为 true（否则 `ERR_PARTS`）；
       - `include`/`exclude`：可选；若存在必须为 string 数组；每个路径由严格字段表匹配 `strictPartFieldPathMatches(spec, path)` 校验——仅精确匹配共享 `PartFieldInfo.path` 或以 `fieldPath + "."` 为前缀，**不接受 `rect`**（`PartTypeRegistry` 无 `rect` 字段；`rect` 仅为旧 `LayoutValidator` 的 v4 `exclude:["rect"]` 兼容特例，不进入标准包严格字段表/共享正负例）；未知字段路径 → `ERR_PARTS`；
       - `propertyMap`：可选；若存在必须为 object；仅当 `spec.propertyMap == true` 允许；每个 key 必须非空且通过 `strictPartFieldPathMatches(spec, key)`（与 `include`/`exclude` 相同的严格字段表/点号前缀白名单，**不接受 `rect`**；空键/未知字段路径 → `ERR_PARTS`），每个 value 必须为 string（否则 `ERR_PARTS`）；
       - 叶/根 descriptor 的已知键为 `id`/`schema`/`include`/`exclude`/`propertyMap`；**`parts` 键明确禁止**（无论值为何 → `ERR_PARTS`）；其它未识别键按标准包未知字段规约忽略（不拒绝、不参与语义、不写回）；组件目标 descriptor 严格仅允许 `id`/`schema`（其它键一律 `ERR_PARTS`）。
     - 同一组件内多个 part 指向同一目标 id（含 `$root`）→ `ERR_PARTS`。
   - 共享叶 part 字段值校验（用于模板默认 parts 值；与 `tools/LayoutValidator.cpp::validateEmbeddedPart` 同顺序）：
     - 叶/根 part 值必须为 object；若包含 `parts` 键（任意值，包括占位符字符串）→ `ERR_PARTS`（在占位符跳过之前判定，与现有 `validateComponentPartsValue` 一致）。
     - **跨字段互斥先于占位符跳过**：`image` 与 `image-resource` 同时存在、`check-box` 的 `checked` 与 `check-state` 同时存在时，按键存在性直接 `ERR_PARTS`（即使两个值均为占位符字符串；与 `LayoutValidator.cpp:583-592` 一致），随后才逐字段执行下方占位符先行/非占位符校验。
     - **占位符先行**：对 object 每个字段，先判 `isPlaceholderValue(fieldValue)`（原始字符串 `size>=4`、以 `{{` 开头且以 `}}` 结尾，不 trim，与 `LayoutValidator.cpp:84-88` 完全一致）；若为合法占位符则跳过该字段的字段名白名单/类型/枚举/typeRef/include-exclude 校验并放行（含 `font`/`shadow`/`box-shadow` 等对象子字段同样先判占位符，`LayoutValidator.cpp:597/684/716/732/788` 行为）；因此模板默认 parts 中的合法占位符可出现在未注册字段名或对象子字段；`parts` 键例外始终在上一条拒绝。
     - 非占位符字段：字段名必须在 `PartCatalog` spec 字段表中（否则 `ERR_PARTS`）且满足 descriptor `include`/`exclude` 允许字段（否则 `ERR_PARTS`）；字段值类型/枚举/typeRef 对象结构校验复用 `tools/LayoutValidator.cpp::validateEmbeddedPart` 的既有关闭类型规则（`#/$defs/color`、`colors-*`、`font-spec`、`shadow`、`box-shadow`、`box-shadow-state`、`align9` 等，含 `image`/`image-resource` 互斥、`check-box` `checked`/`check-state` 互斥、`colors` include/exclude 允许字段、font/shadow/box-shadow 子字段白名单等），由共享 `ComponentValidation` 承载，核心与 tools 共用；对象整体非 string 不按占位符放行。
     - 非占位符非法字段值/类型/枚举 → `ERR_PARTS`（诊断带 JSON 路径）。
5. **模板默认 `parts` 值校验**（嵌套组件实例上的 `parts` 覆盖默认值）：
   - 在控制树遍历中对每个组件实例节点（`type` 指向同包组件）若含 `parts`：必须为 object；按目标组件定义的已声明 `parts` 逐键校验：
     - 未声明 part/非法 token → `ERR_PARTS`；值必须为 object（否则 `ERR_PARTS`）；
     - 若目标 part 为**组件目标**：值仅允许 `parts` 键（其它字段/`null` → `ERR_PARTS`）；`parts` 若存在必须为 object 且不含 null（对象/数组任意层出现 null → `ERR_PARTS`）；递归以目标组件为 owner 校验其默认 `parts`，每层 `depth <= UI_COMPONENT_MAX_PARTS_DEPTH`（8；超过 → `ERR_LIMIT`），并用祖先链检测 part 递归循环（即使组件依赖图已有环，这里也显式报 `ERR_PARTS`）；
     - 若目标 part 为**叶/根 part**：值不得含 `parts` 键（否则 `ERR_PARTS`）；其余字段按目标 part descriptor 的 `include`/`exclude`/`propertyMap` 与共享叶 part 字段校验规则校验（含 `{{prop}}` 放行）；`include`/`exclude` 不允许的字段→`ERR_PARTS`；`{}` 合法 no-op；
     - 组件实例节点若指向不存在/非本包组件类型已在控制树引用检查失败（不会进入默认 parts 校验）。
   - 嵌套 parts 默认值中的合法占位符放行（如 `{{caption}}`、`{{color}}`），非法非占位符值拒绝；测试覆盖组件模板 B→A 的 `parts` 默认值 `{{prop}}` 场景。
6. **依赖图与循环检测**：
   - 节点 = 包内全部组件；边 = 控制节点树中的组件类型引用（含 `children`/Tab page/槽控件） ∪ `parts[*].schema` 的组件目标引用。
   - 无自引用/无任何有向循环（DFS 三色或 Kahn）；发现直接自引用或环 → `ERR_DEPENDENCY_CYCLE`，诊断消息带环路径（至少 `A -> B -> A`）。
   - 依赖边仅用于校验和保留包范围；不要求组件定义拓扑顺序（解析器按名查找）。
7. **组件个数/节点/parts 上限**按 §5.4 执行；错误码 `ERR_LIMIT`。

### 4.5 contentHash 规范化与哈希算法

- **参与范围**：仅标准包解析后的 `components` 值（包含其全部嵌套字段，包括未识别的扩展字段）；**不包含** `format`、`version`、`meta`、顶层未知字段、原始空白与键顺序、输入形式（内存/文件）、BOM。
- **规范化 JSON（canonical bytes）**：
  1. 对字符串使用 UTF-8 原样输出（不转义非 ASCII），按 RFC 8259 最小转义：`"`→`\"`、`\`→`\\`、`\b\f\n\r\t` 对应短转义、其余 U+0000..U+001F 用 `\u00xx`（小写 hex）；`/` 不转义；不允许非法 UTF-8（解析阶段已拒）。
  2. 对象：按 UTF-8 字节升序（无符号字节比较）排列键，形式 `{"k":v,...}`；数组保持原顺序 `[...]`；无任何非语义空白。
  3. 布尔/`null` 输出 `true`/`false`/`null`。
  4. 数值：保留解析后的数值类别——JSON 整型（含无符号）输出十进制整数（无前导 `+`/零填充）；浮点按最短可往返十进制表示（保留 `.0` 或指数形式以区分浮点类别）；`-0.0` 规范为 `0.0`。浮点格式化采用确定性算法（固定 `std::to_chars` 最短往返输出并在实现中规范化指数/尾缀；不依赖 locale、后端或运行库的 `printf` 格式差异），黄金字节串在 T3 锁定并要求 SDL3/SFML/raylib 三后端 Debug/Release 输出同一字节与同一 `contentHash` 预期值（未来跨编译器/平台验证沿用同一黄金样本）。规范化不做 `1` ↔ `1.0` 互转；同一文本/语义数值类别稳定即可。注：规范化保证键序/空白/UTF-8 文本编码差异不影响哈希；数值类别变化、组件内容变化会影响哈希。
- **哈希**：`contentHash = lowercase_hex( SHA-256( UTF8("cornerstone.components.v1\n") || canonical_json_bytes ) )`，长度固定 64 个十六进制字符；域前缀隔离其他 JSON/组件哈希用途。
- 实现：`src/Sha256.{h,cpp}` 自包含 FIPS 180-4 实现（无 OpenSSL/外部依赖）；`src/ComponentHash.{h,cpp}` 负责规范化 + SHA-256；单元测试含 NIST 向量（`""`、`"abc"`、56 字节向量等）及规范化不变性/差异用例。
- 幂等/冲突：同 `(package, packageVersion)` 已注册且 `contentHash` 相同 → 成功幂等返回（身份+指纹，`idempotent=1`，不重复建立绑定，不重复保留绑定/冲突报告；`bindings=[]`、`diagnostics=[]`）；同键不同 `contentHash` → 失败 `ERR_CONTENT_HASH_CONFLICT`，实例不变。仅 `meta`/`format`/`version`/包外壳/键序/空白不同不改变哈希；组件定义变化（即使仍合法）通常哈希不同并被同键拒绝（防止身份漂移）。

### 4.6 校验顺序与错误码

标准包严格校验按确定性顺序执行（保证单故障夹具错误码稳定）：

| 步骤 | 检查 | 失败错误码 |
|---|---|---|
| 0 | 实例有效/已初始化/未销毁/UI 线程；参数非空 | `INVALID_ARGUMENT` / `WRONG_THREAD` |
| 1 | 输入字节数 ≤ 16 MiB（文件大小检查） | `LIMIT`（IO 读写失败 `IO`） |
| 2 | 严格 JSON 解析（UTF-8/语法/重复键/深度）并顶层必须 object（非 object → `JSON_SYNTAX`） | `JSON_SYNTAX` / `JSON_DUPLICATE_KEY` / `JSON_DEPTH` |
| 3 | `format == "cornerstone.components"` | `FORMAT` |
| 4 | `version` JSON 整型 == 1 | `VERSION` |
| 5 | `meta` 类型/`meta.id`/`meta.version` 类型 | `META` |
| 6 | 生效 `package`/`packageVersion` trim 后非空 | `IDENTITY` |
| 7 | `components` 存在 object 非空、数量 ≤ 1024 | `COMPONENTS` / `LIMIT` |
| 8 | 组件名规则（升序每个键，含保留名检查） | `NAME_INVALID` |
| 9 | 每组件定义/模板根/props/控制树/槽引用/节点上限（升序组件） | `TEMPLATE_ROOT` / `PROPS` / `REFERENCE` / `PARTS` / `LIMIT` |
| 10 | `parts` 声明/叶值/组件目标/直接子匹配/默认 parts 值/嵌套深度 | `PARTS` / `LIMIT` |
| 11 | 依赖图自引用/环检测 | `DEPENDENCY_CYCLE` |
| 12 | 计算 `contentHash` | —（内部错误 `INTERNAL`） |
| 13 | 已注册键同哈希幂等 / 异哈希拒绝 | `CONTENT_HASH_CONFLICT`（幂等成功） |
| 14 | 实例容量检查（包数/绑定数上限） | `LIMIT` |
| 15 | 副本上登记包+建立默认绑定（冲突跳过+警告诊断），swap 提交 | 成功可含警告 `WARN_DEFAULT_BINDING_SKIPPED` |

注：步骤 9/10 细分错误按共享校验返回的首个错误确定；诊断 `path` 使用 RFC 6901 风格 JSON Pointer（如 `/components/Card/template/children/0/type`、`/components/B/parts/inst_A_1/schema`），模板默认 parts 值路径延伸到实例节点下的 `/parts/...`。

## 5. 实例存储、映射表与原子性设计

### 5.1 每实例存储与解析视图

- `UIContext` 增加 `std::unique_ptr<ComponentPackageStore> componentPackageStore`（默认空，懒创建或 `initialize` 创建；析构在 `UIContext::~UIContext` 释放）；`CreateViewport` 新建 `UIContext` 时表为空，不复制 owner 表；`DestroyInstance` 随 `UIContext::destroy()`/析构清空（含子视口递归销毁）；无任何进程级静态注册表。
- `UIContext::initialize()` 记录 `std::thread::id uiThreadId = std::this_thread::get_id()`；新增操作 API 在任何状态修改前检查当前线程 `== uiThreadId`，否则返回 `WRONG_THREAD` 错误结果；不改既有 API 的线程约定，也不新增内部锁（UI 线程单线程模型）。
- 存储概念结构（实现可细化，但语义/键必须如下）：
  ```
  PackageKey = (package, packageVersion)   // 生效身份 trim 后字符串，按字节比较
  PackageRecord {
      key; contentHash;                    // 不可变
      json components;                     // 解析后的 components 不可变树（只读；内部保留原始内容供哈希/既有解析，未知字段不参与语义、不对外暴露/不写回）
      sortedSourceNames;                   // 组件名 UTF-8 字节升序
  }
  BindingRecord {
      package; packageVersion; sourceName; targetName;
      isDefault;                           // true=原名默认绑定, false=显式映射绑定
  }
  Store {
      std::map<PackageKey, PackageRecord> packages;       // 按 package/version 字节序
      std::map<std::string, BindingRecord> bindingsByTarget; // targetName -> 唯一绑定（默认/显式均占位）
      std::map<SourceKey, std::string> explicitTargets;   // (package,version,source) -> 唯一显式 target
  }
  ```
  - 可见名占用 = `bindingsByTarget.count(targetName)`；包内源组件默认绑定/显式绑定共享同一占用空间，保证全局可见名唯一。
  - 每个源组件最多 1 个默认绑定（目标为原名，若未冲突）和最多 1 个显式绑定（可为别名；目标可与默认不同；显式同目标幂等）。默认绑定保留不因显式别名删除。
  - 所有容器用有序 map 或插入前排序，结果/诊断顺序确定（UTF-8 字节升序）。不做哈希表随机迭代输出。
- 解析视图（`ComponentPackageStore` 提供只读查询，parser 与 API 层使用）：
  - `findVisibleBinding(targetName) -> const ResolvedSource*`（返回包键/源名/不可变 `json` 定义指针）；
  - `findPackageSource(packageKey, sourceName) -> const json*`；
  - `hasVisibleBinding(name)`（用于布局内嵌遮蔽告警）。
  - 解析期间 store 只读（单线程 UI 约束）；包记录不可变。

### 5.2 包加载语义

操作 `LoadComponentPackage[FromFile]` 在通过 §4 严格校验后：

1. 查 `packages.find(key)`：
   - 存在且 `contentHash` 相同：返回成功、`idempotent=1`、生效身份/指纹；`bindings=[]`、`diagnostics=[]`；不改变任何绑定或包记录。
   - 存在且哈希不同：返回失败 `ERR_CONTENT_HASH_CONFLICT`，不改变实例。
   - 不存在：继续。
2. 实例容量预检：现有包数已 ≥ `UI_COMPONENT_MAX_PACKAGES_PER_INSTANCE`(256) 或将新增默认绑定后总绑定数（含原有默认/显式 + 本次新增默认）> `UI_COMPONENT_MAX_BINDINGS_PER_INSTANCE`(4096) → `ERR_LIMIT`，不改变实例。（即使某些默认绑定因冲突被跳过不占新绑定，按实际新增默认绑定数计。）
3. 在 store 副本上提交：
   - 插入不可变 `PackageRecord`（key/hash/components/sortedSourceNames）。
   - 按 `sortedSourceNames` 顺序为每个源组件 `N` 尝试建立默认绑定 `N -> N`（`isDefault=true`）：
     - `bindingsByTarget` 无 `N`：新增绑定，结果 `bindings` 记录 `{package, packageVersion, sourceName=N, targetName=N, isDefault=1}`；
     - 已有 `N` 占用（任意包任意源/默认/显式）：跳过默认绑定，不新增；追加 WARNING 诊断 `{severity=WARNING, code=WARN_DEFAULT_BINDING_SKIPPED, path="/components/N", message 说明 N 被已有绑定（package/version/source）占用}`；包定义与源组件仍完整保留在包作用域，可被同包引用或后续映射绑定。
   - 源组件未建立默认绑定不算失败；只要包 JSON/校验/容量通过，加载返回成功 `status=1, errorCode=0`；`idempotent=0`。
   - 全部成功后在副本完成 swap 提交；任何校验/异常失败不修改原 store（强异常安全）。
4. 结果：成功时填 `package`/`packageVersion`/`contentHash`；`bindings` 排序（targetName UTF-8 字节升序）；`diagnostics` 为跳过的默认绑定警告（sourceName 升序）；失败时（含 `CONTENT_HASH_CONFLICT` 等已计算出内容的失败）`bindings=[]`、`errorCode` 为具体错误、至少一条 ERROR 诊断、身份字符串固定为空串 `""`；不写回包文件/未知字段、不改布局/控件、不追溯已有展开控件。
5. 非自包含/循环/非法模板等全部在步骤 1 前校验阶段拒绝；原子性含注册表+绑定表同时不变。

### 5.3 可选映射表 `cornerstone.component-map` 校验与应用

**输入与结构**（`.ccompmap.json` JSON 文本/文件；严格 JSON 同 §4.1；文件 ≤4 MiB；`UI_COMPONENT_MAP_MAX_GROUPS=1024`、总条目 `UI_COMPONENT_MAP_MAX_ENTRIES=4096`）：

```json
{
  "format": "cornerstone.component-map",
  "version": 1,
  "bindings": [
    { "package": "example.card", "packageVersion": "1.0.0",
      "map": { "Card": "App_Card", "Header": "App_Header" } }
  ]
}
```

- `format == "cornerstone.component-map"`（`ERR_FORMAT`）；`version` JSON 整型 == 1（`ERR_VERSION`）；`bindings` 必须为非空 array（缺失/空/非数组 → `ERR_MAP_STRUCTURE`）；组数/总条目超限 → `ERR_LIMIT`。
- 每组必须为 object；`package`、`packageVersion`、`map` 必须存在：
  - `package`/`packageVersion` 为 string，`trimAscii` 后非空；否则 `ERR_MAP_STRUCTURE`；
  - `map` 为非空 object；否则 `ERR_MAP_STRUCTURE`；`map` 所有键/值须为 string；否则 `ERR_MAP_STRUCTURE`；
  - 同一张表内按有序对 `(trimAscii(package), trimAscii(packageVersion))` 判重（键类型为 `std::pair<std::string,std::string>` / 等价二元组，不使用拼接分隔符，避免包身份含控制字符导致碰撞），重复组（含两侧空白差异/键顺序）→ `ERR_DUPLICATE_PACKAGE_GROUP`；
  - 未知字段静默忽略，不保存/不写回原始外壳。
- `bindings` 数值/JSON 重复键/`version` 浮点等同上拒绝；`map` 内重复 JSON 键由 StrictJson 拒绝 `ERR_JSON_DUPLICATE_KEY`。
- 组顺序/条目顺序不赋予优先级；冲突按全表投影判断，任意冲突整表失败。

**应用校验流程（全部在副本投射上计算，成功一次 swap）**：

1. 对每个组（按输入数组顺序，诊断取首个错误；输出新绑定最终按 targetName 排序）：
   - 用 trim 后 `(package, packageVersion)` 精确查找实例已加载包：无任何同 `package` 的已加载包 → `ERR_PACKAGE_NOT_LOADED`（消息说明包名/版本）；同 `package` 存在但无该 `packageVersion` → `ERR_PACKAGE_VERSION_MISMATCH`；注意包注册键为生效 `(package, packageVersion)` 精确字节匹配；同包名多版本允许并存，按版本区分。
   - 对 `map` 每个 `(sourceName, targetName)`：
     - `sourceName` 必须存在于该包 `components`（精确字符串、区分大小写、不 trim、不做 Unicode 归一化）；否则 `ERR_UNKNOWN_COMPONENT`。
     - `targetName` 必须通过 §4.3 组件名规则且不得等于 28 保留内建名；否则 `ERR_TARGET_NAME_INVALID`。
     - 查当前投射绑定表中 `(package,packageVersion,sourceName)` 的显式绑定：
       - 已有显式绑定：
         - 目标相同 → no-op（不新增，不视为冲突；即使其他字段未提供）；
         - 目标不同 → `ERR_BINDING_CONFLICT`（v1 不允许覆盖/替换显式绑定，即使新目标空闲）。
       - 无显式绑定：
         - 若该源存在原名默认绑定（即 `bindingsByTarget[sourceName]` 指向同源默认）：
           - `targetName == sourceName` → no-op（默认绑定已提供该可见名；不新增显式记录）；
           - `targetName != sourceName` → 允许新增显式别名绑定，但要求投射表中 `targetName` 尚未被任何绑定占用；若占用 → `ERR_TARGET_CONFLICT`；空闲则记录显式绑定 `(package,version,sourceName)->targetName`（`isDefault=false`），并把 `targetName` 加入投射占用集合；默认绑定保留。
         - 若该源无任何默认绑定（默认名因冲突被跳过）：
           - 检查投射表 targetName 是否空闲；若占用（包括被其他源默认/显式/同表之前条目）→ `ERR_TARGET_CONFLICT`；空闲则新增显式绑定（`isDefault=false`）并占位。
         - 注意：即使 `targetName == sourceName`，在此分支默认名被跳过意味着 `sourceName` 已被其他绑定占用，必然触发 `ERR_TARGET_CONFLICT`（同一可见名不可双绑）。
     - 同一源组件在 `sourceName` 所在 `map` 内只能出现一次（JSON 对象键唯一；strict parser 已保证）；跨组同源（同 package/version 重复组已被拒，若不同版本则是不同源组件）。
     - 同表不同条目 target 相同：先接受的条目占位，后条目检查 `ERR_TARGET_CONFLICT`；与数组顺序无关地整表拒绝（因为只要重复必被后条目检出）。
2. 容量：若新增显式绑定后实例总绑定数 > `UI_COMPONENT_MAX_BINDINGS_PER_INSTANCE`(4096) → `ERR_LIMIT`。
3. 全部条目通过后一次交换 store；结果 `status=1,errorCode=0`，`idempotent=1` 当且仅当没有任何新增显式绑定（所有条目 no-op/无变化）；`bindings` 列出本次新增显式绑定（`isDefault=0`，按 targetName 升序）；`diagnostics=[]`；身份字符串为空串 `""`。任一失败返回对应错误、诊断一条 ERROR、`bindings=[]`，实例完全不变。
4. 加载映射表前必须已有被引用包；映射不修改包定义/包内引用/布局文本；不删除或覆盖默认/已有显式绑定；v1 无解绑/覆盖 API。

### 5.4 生命周期、隔离与资源上限

- **生命周期**：加载/绑定限 UI 线程；建议在 `LoadLayout`/实例化前完成；在已加载布局后调用只对后续 `LoadLayout`/新实例化生效，不追溯已展开控件；不自动重载布局。重复 `LoadLayout` 使用当前实例绑定；布局加载自身不清空包/绑定表。
- **无卸载/热更新**：v1 无卸载包、解绑、覆盖显式绑定、替换包内容；同键异哈希拒绝。`DestroyInstance` 销毁实例及子视口释放全部表；不泄漏（Debug `_DEBUG` 存活检测回归）。
- **多实例/子视口**：`CreateInstance` 与 `CreateViewport` 各自独立空表；owner 与子视口互不继承/共享/影响；同一宿主多实例完全隔离；对一个实例的失败/成功不影响其他实例。
- **上限表（公开宏定义于 `UICornerstoneAPI.h`；所有超限返回 `UI_COMPONENT_ERR_LIMIT`，JSON 嵌套深度超限返回 `UI_COMPONENT_ERR_JSON_DEPTH`）**：

| 宏 | 值 | 应用 |
|---|---:|---|
| `UI_COMPONENT_PACKAGE_MAX_BYTES` | 16,777,216（16 MiB） | 标准包输入 JSON 文本/文件字节数（含 BOM；BOM 剥离前/后按文件字节总量计） |
| `UI_COMPONENT_MAP_MAX_BYTES` | 4,194,304（4 MiB） | 映射表输入 JSON 文本/文件字节数 |
| `UI_COMPONENT_JSON_MAX_DEPTH` | 64 | 严格 JSON 嵌套深度（根 object 深度 1 计；超 64 → `JSON_DEPTH`） |
| `UI_COMPONENT_MAX_COMPONENTS` | 1024 | 单包 `components` 条目数 |
| `UI_COMPONENT_MAX_CONTROL_NODES` | 16384 | 单组件模板控件节点树节点数（含槽控件） |
| `UI_COMPONENT_MAX_PARTS` | 1024 | 单组件定义 `parts` 条目数 |
| `UI_COMPONENT_MAX_PARTS_DEPTH` | 8 | 模板默认嵌套 `parts` 递归深度（与既有 validator 上限 8 对齐） |
| `UI_COMPONENT_MAP_MAX_GROUPS` | 1024 | 映射表 `bindings` 组数 |
| `UI_COMPONENT_MAP_MAX_ENTRIES` | 4096 | 映射表 `map` 总条目数 |
| `UI_COMPONENT_MAX_PACKAGES_PER_INSTANCE` | 256 | 单 `UIContext` 已加载包数（不同注册键） |
| `UI_COMPONENT_MAX_BINDINGS_PER_INSTANCE` | 4096 | 单 `UIContext` 默认+显式绑定总数 |

  上限检查顺序按 §4.6/§5.3；边界值（等于上限）允许，超过即拒绝，测试覆盖边界与超过。
- **运行期控制树深度与包校验上限的关系**：标准包严格校验允许 JSON 深度 ≤64/控制节点 ≤16384；`LayoutParser` 运行期默认 `m_maxParseDepth = ConstDef::MAX_PARSE_DEPTH(8)`（`src/LayoutParser.cpp:95-103` 支持布局根 `max-nest-depth` 设 1..64，`:382-385` 超深告警跳过）。二者独立：深层模板在默认 `LoadLayout` 下超深处会按既有行为告警跳过，宿主/设计器需在布局根提供足够 `max-nest-depth`（≤64）；本 CR 不改变既有默认值，文档/示例提示并在测试覆盖默认深度跳过与提升后正常展开。

### 5.5 错误与诊断

- 结果对象包含 `status`（1 成功/0 失败）、`errorCode`（枚举，成功为 0，警告不改 errorCode）、`idempotent`、身份字段、新增绑定列表、诊断列表。失败时至少一条 ERROR 诊断且 `errorCode` 对应具体分类；成功时可有 WARNING（仅跳过默认绑定）。
- 诊断 `code` 稳定（枚举值见 §7.1），`message` 为人类可读 UTF-8（不在测试中锁定完整文案，只断言 code/path 与关键子串）；`path` 为 RFC 6901 JSON Pointer 路径：根对象唯一为 `""`（空字符串）；`/` 表示空字符串键名，与根不等价；对象键按 RFC 6901 `~0`/`~1` 转义。
- 错误分类覆盖（`design/19` §8.5）：格式/版本（`FORMAT`/`VERSION`）、包未加载/版本不符（`PACKAGE_NOT_LOADED`/`PACKAGE_VERSION_MISMATCH`）、未知源组件（`UNKNOWN_COMPONENT`）、非法目标名（`TARGET_NAME_INVALID`）、目标冲突（`TARGET_CONFLICT`）、重复包组（`DUPLICATE_PACKAGE_GROUP`）、显式绑定冲突（`BINDING_CONFLICT`），另含结构/JSON/校验/身份/哈希冲突/容量/线程/IO/API 缺失/内部错误。

## 6. LayoutParser 集成设计

### 6.1 注入与生命周期

- `LayoutParser` 增加私有 `const ComponentPackageStore* m_componentPackageStore = nullptr;` 与 `void setComponentPackageStore(const ComponentPackageStore* store)`（或内部等价的只读 resolver 指针；头文件仅前向声明，包含实现留在 `.cpp`）。
- `UICornerstone_LoadLayout` 在现有 `parser.setViewportTarget(instance)` / `setThemeRuntime(...)` 后注入 `parser.setComponentPackageStore(instance 的 store 指针)`；`UICornerstone_LoadLayoutFromFile` 经 `LoadLayout` 自动生效。
- `LayoutParser::clear()/reset()` 不清 `m_componentPackageStore` 指向的实例 store（只清 parser 局部 `m_components` 等）；parser 为每次 `LoadLayout` 局部对象，销毁不影响实例表。未注入 store 的独立 parser/旧测试路径行为与旧版完全一致。
- `parseLayout` 在每次加载开头清理现有局部状态（现 `m_pending*`/frames/ids 等）并保持既有逻辑；新增 `m_currentComponentScope` 通过 `ComponentFrame` 栈管理，根布局默认为 Layout scope。重复 `LoadLayout` 重新解析并读取当前实例绑定。

### 6.2 作用域与解析优先级

定义解析作用域：
- **Layout scope**（根布局/布局内嵌 `components` 模板内）：
  1. 内建控件类型（含 `image-button` 旧别名，沿用现有 `parseControl` 分支与告警）；
  2. 当前布局局部 `m_components` 定义（保持现有语义/优先级）；
  3. 实例可见绑定：`store.findVisibleBinding(name)`（默认原名绑定或显式映射目标名），解析到 `(package, packageVersion, sourceName)` 及其不可变定义；
  4. 未命中 → 现有 `parseControl` 未知类型告警跳过路径（不静默改写为其他类型）。
  - 布局内嵌组件定义名与实例可见绑定同名：在 `parseComponents` 成功登记该布局组件时，若 `store.hasVisibleBinding(name)` 为真，输出一次告警（“layout component shadows package visible binding”）；后续解析按优先级 2 使用布局内嵌，遮蔽可见绑定；需要访问被遮蔽包组件时用显式映射到不同 target 名。
  - 若布局内嵌同名定义非法（如缺 `template`/props 非法等）被 `parseComponents` 现有逻辑跳过，则**不进入 `m_components`、不产生遮蔽告警、不遮蔽实例可见绑定**；后续解析按优先级 3 回落到实例可见绑定，仅保留 `parseComponents` 原有跳过告警（测试 T10 覆盖此组合）。
- **Package scope**（包内源组件模板展开及其所有子控件/嵌套组件/槽控件）：
  1. 内建控件类型；
  2. 同包源组件名（`store.findPackageSource(frame.packageKey, name)`）；
  3. 其它一律未解析（不查 `m_components`、不查实例可见名、不查其他包/插件）；运行时若出现未解析（仅可能来自非严格注入/内部错误）按既有告警并跳过该节点/实例，不静默改绑；标准包严格校验已在前置拒绝任何非自包含引用。
- **parts schema 解析**（供 `injectNestedComponentPartOverrides`/`buildComponentChildSegments`/`applyComponentParts` 使用）：
  - 在当前作用域中先判断 `schema` 是否解析为组件（Layout scope：先 `m_components`，再可见绑定；Package scope：同包源组件）；若是 → 组件目标 part。
  - 否则按 `PartTypeRegistry::find(schema)` 判定叶/根 part schema（`panel` 根等）；两者皆非 → 非法/未解析（运行时告警跳过该 part，严格包校验拒绝）。
  - 组件目标 part 的 `schema` 与直接子控件 `type` 匹配采用**规范身份**比较：两者在当前作用域解析到同一组件定义（同 Layout 局部名或同 package+version+sourceName）即匹配，允许布局内嵌组件中 `parts[*].schema` 写可见别名而模板子节点 `type` 写同包源名/另一映射到同一组件的别名（例如 `schema:"App_Card"` 与子节点 `type:"App_Card"` 或默认名 `"Card"` 同指一包源组件时匹配）；不匹配 → 诊断并按现有语义跳过该 part/嵌套覆盖，不静默改投其他组件。
  - 组件目标 part 的嵌套 `parts` 递归注入沿用 `injectNestedComponentPartOverrides`/`applyComponentParts` 现有深度合并/延迟应用机制；包的源组件定义本身仍只含同包引用。
- **槽控件/`context-menu-id`**：`parseSlotControl` 递归调用的 `parseControl` 自动继承当前作用域；`prefixIds` 对组件实例节点识别改用“当前作用域是否为组件”判断（包内节点略过局部 context-menu id 改写，保持现有逻辑）；组件实例模板内局部 ContextMenu id 逻辑不因别名改变。

### 6.3 源码触点和改动清单

| 位置 | 当前行为 | 阶段 R 行为 |
|---|---|---|
| `src/LayoutParser.cpp:472-474` `parseControl` | 内建链后查 `m_components` | 内建链后调用 `resolveControlComponent(type)`（按当前作用域：Layout 先 `m_components` 再 visible binding；Package 仅同包源名）；命中后以解析结果调用 `instantiateComponent` |
| `:4749-4827` `parseComponents` | 仅登记布局内嵌 `m_components`；旧 knownTypes 跳过冲突名 | 保持旧形态/宽松语义与 `m_components` 局部登记；新增对成功登记且遮蔽实例可见绑定的名字告警一次；不调用严格包校验 |
| `:4949` `prefixIds` | `m_components.find(type)` 判组件实例 | 使用当前作用域 `isComponentInstanceType(type)`（先内建判定优先，再 Layout 局部/可见绑定或同包源名） |
| `:5026` `buildComponentChildSegments` | `m_components.find(childType)` 判子组件 | 当前作用域组件判定；parts 描述符与子节点匹配按 §6.2 规范身份（组件 target）/字符串（叶） |
| `:5066` `injectNestedComponentPartOverrides` | `m_components.find(schema)` 判组件 target | 当前作用域解析 `schema` 是否组件；目标子节点按 id 查找；`childType` 与 `schema` 规范身份比较；嵌套 parts 合并/拒绝逻辑不变 |
| `:5177` `applyComponentParts` | `m_components.find(schema)` 跳过组件 target | 当前作用域判定组件 target 跳过（由 inject 处理）；叶/根路径保持现有 PartTypeRegistry 校验/应用；诊断补充包源/可见名上下文 |
| `:5451-5616` `instantiateComponent` | 以 name 查 `m_components`；`m_instantiationStack` 字符串；`_comp_<name>` 默认 id；帧仅记录名 | 接收 `ResolvedComponentRef{definition*, canonicalKey, sourceName, displayName, scope, packageKey}`；入栈用 canonicalKey；默认实例 id 对包组件用源名 `_comp_<sourceName>_<seq>`（布局组件保持 `_comp_<name>_<seq>`），显式 id 不变；推入带作用域的 `ComponentFrame`，展开期间 `parseControl`/parts/slots 使用该作用域；其余 props/占位符/事件/ID 前缀/parts 应用/缩放/嵌套根注册流程保持 |
| `:281-308` `clear/reset` 等 | 清局部状态 | 不清实例 store；新增作用域栈在 `parseLayout`/`clear` 重置；已有 `m_componentFrames` 携带作用域；`m_instantiationStack` 改 canonical key 并保持循环保护 |
| `src/UICornerstoneAPI.cpp:1938-2054` `LoadLayout`（`LoadLayoutFromFile` `:2056-2066` 转调） | 新建 parser + setViewportTarget/setThemeRuntime + actions | 追加 `parser.setComponentPackageStore(instance 的 store)`；其余布局池/根/ids/nested part 流程不变；布局失败仍保留旧布局 |
| `include/UICornerstoneAPI.h` / `src/ComponentPackageAPI.cpp` | 无 | 新增 API/结构/枚举及导出实现；`UICornerstoneAPI.cpp` 无需改变既有导出 |
| `include/UIContext.h` / `src/UIContext.cpp` | 无组件包状态 | 增加 store 成员/线程 id；析构/销毁释放；`CreateViewport` 新实例空表；不拷贝 owner store |

实现约束：
- `m_components` 仍为布局局部状态，不存入实例 store；布局内嵌组件不进入实例包注册表。
- 包定义在 `LoadComponentPackage` 后不可变；parser 仅以 `const json*` 读取，不修改副本；`LayoutParser` 不写实例 store。
- 不能把包组件名/别名加入 `m_components`，否则会破坏优先级、包作用域隔离与重复加载生命周期。
- `LayoutParser` 的 `parts` 运行期容错（目标缺失/类型不符/字段未注册 warn+skip）保持不变；严格包加载在加载时拒绝非法结构（避免运行期依赖错误数据）。

### 6.4 关键语义场景（供实现与测试对齐）

| 场景 | 期望 |
|---|---|
| 包 P1 含组件 `Card`，未加映射加载后布局 `type:"Card"` | 解析到 P1 源 `Card`；默认绑定 target=`Card`；默认实例 id（未给 id）`_comp_Card_<seq>` |
| 再加载包 P2（含同名 `Card`，内容不同） | P2 包登记成功；`Card` 默认绑定被占用跳过并输出 WARNING；布局 `type:"Card"` 仍解析 P1（不判未知）；P2 `Card` 仍可通过显式映射 target（如 `P2_Card`）引用 |
| 布局内嵌组件定义同名 `Card` | 布局内嵌加载后遮蔽可见绑定，发出告警；布局引用 `Card` 解析到布局内嵌组件；需要包 Card 使用映射别名 |
| 映射 `Card -> App_Card` | 默认 `Card` 绑定保留；布局 `type:"App_Card"` 解析到 P1 源 `Card`，实例以其内部源名展开；包内模板引用 `Card`/其他同包源名只在包作用域解析；新的显式绑定 `App_Card` 不覆盖默认 |
| 布局内嵌组件 `Wrapper` 模板子节点 `type:"App_Card"`，`parts` 声明 `{schema:"App_Card"}` | 布局作用域解析到 P1 源 `Card`；模板子节点与 parts schema 规范身份匹配；嵌套 parts 覆盖注入到包组件实例，内部按源名执行 |
| 包内组件 `Outer` 模板子节点 `type:"Inner"`，布局同时定义同名内嵌 `Inner` | 包 `Outer` 展开时为 Package scope，只解析同包 `Inner`，不被布局内嵌 `Inner` 抢占（自包含/作用域隔离） |
| 布局内嵌组件模板/parts 引用不存在的可见名 | 沿用现 parser 诊断路径警告并跳过对应实例/part，不静默改绑到其它类型；包标准严格校验不允许此情况 |
| 重复 `LoadLayout` / 映射后加载 | 使用当前实例包/绑定状态；已展开旧控件不追溯变化；失败加载保留旧布局 |
| owner 加载包＋映射，`CreateViewport` 后子视口布局引用该组件 | 子视口无继承 → 未解析（旧未知类型告警）；子视口单独加载同包后可解析；owner 表不受子视口反向影响 |

## 7. API 设计（C ABI / Binding / DynamicApi）

### 7.1 C ABI 声明（`include/UICornerstoneAPI.h` 新增节）

放在布局 API 区域附近，采用现有 `UICORNERSTONE_API`/`extern "C"` 规范，纯 C 兼容（不使用 C++ 类型）。共 **4 个操作函数 + 8 个只读访问器 + 1 个释放函数 = 13 个新导出符号**：

```c
/* ============ CR20261228001：实例级组件包与映射表 ============ */
#define UI_COMPONENT_PACKAGE_MAX_BYTES            16777216u
#define UI_COMPONENT_MAP_MAX_BYTES                4194304u
#define UI_COMPONENT_JSON_MAX_DEPTH               64
#define UI_COMPONENT_MAX_COMPONENTS               1024
#define UI_COMPONENT_MAX_CONTROL_NODES            16384
#define UI_COMPONENT_MAX_PARTS                    1024
#define UI_COMPONENT_MAX_PARTS_DEPTH              8
#define UI_COMPONENT_MAP_MAX_GROUPS               1024
#define UI_COMPONENT_MAP_MAX_ENTRIES              4096
#define UI_COMPONENT_MAX_PACKAGES_PER_INSTANCE    256
#define UI_COMPONENT_MAX_BINDINGS_PER_INSTANCE    4096

typedef enum {
    UI_COMPONENT_OK = 0,
    UI_COMPONENT_ERR_INVALID_ARGUMENT = 1,
    UI_COMPONENT_ERR_WRONG_THREAD = 2,
    UI_COMPONENT_ERR_IO = 3,
    UI_COMPONENT_ERR_LIMIT = 4,
    UI_COMPONENT_ERR_JSON_SYNTAX = 5,
    UI_COMPONENT_ERR_JSON_DUPLICATE_KEY = 6,
    UI_COMPONENT_ERR_JSON_DEPTH = 7,
    UI_COMPONENT_ERR_FORMAT = 8,
    UI_COMPONENT_ERR_VERSION = 9,
    UI_COMPONENT_ERR_META = 10,
    UI_COMPONENT_ERR_IDENTITY = 11,
    UI_COMPONENT_ERR_COMPONENTS = 12,
    UI_COMPONENT_ERR_NAME_INVALID = 13,
    UI_COMPONENT_ERR_TEMPLATE_ROOT = 14,
    UI_COMPONENT_ERR_PROPS = 15,
    UI_COMPONENT_ERR_PARTS = 16,
    UI_COMPONENT_ERR_REFERENCE = 17,
    UI_COMPONENT_ERR_DEPENDENCY_CYCLE = 18,
    UI_COMPONENT_ERR_CONTENT_HASH_CONFLICT = 19,
    UI_COMPONENT_ERR_MAP_STRUCTURE = 20,
    UI_COMPONENT_ERR_DUPLICATE_PACKAGE_GROUP = 21,
    UI_COMPONENT_ERR_PACKAGE_NOT_LOADED = 22,
    UI_COMPONENT_ERR_PACKAGE_VERSION_MISMATCH = 23,
    UI_COMPONENT_ERR_UNKNOWN_COMPONENT = 24,
    UI_COMPONENT_ERR_TARGET_NAME_INVALID = 25,
    UI_COMPONENT_ERR_TARGET_CONFLICT = 26,
    UI_COMPONENT_ERR_BINDING_CONFLICT = 27,
    UI_COMPONENT_ERR_UNSUPPORTED_API = 28,
    UI_COMPONENT_ERR_INTERNAL = 29,
    UI_COMPONENT_WARN_DEFAULT_BINDING_SKIPPED = 1001
} UIComponentResultCode;

typedef enum {
    UI_COMPONENT_DIAG_INFO = 0,
    UI_COMPONENT_DIAG_WARNING = 1,
    UI_COMPONENT_DIAG_ERROR = 2
} UIComponentDiagnosticSeverity;

typedef enum {
    UI_COMPONENT_RESULT_PACKAGE = 0,
    UI_COMPONENT_RESULT_PACKAGE_VERSION = 1,
    UI_COMPONENT_RESULT_CONTENT_HASH = 2
} UIComponentResultField;

typedef struct {
    const char* package;         /* 生效 package（trim 后） */
    const char* packageVersion;  /* 生效 packageVersion（trim 后） */
    const char* sourceName;      /* 包内源组件名（规范身份） */
    const char* targetName;      /* 实例可见名（默认原名或显式目标） */
    int isDefault;               /* 1=原名默认绑定；0=显式映射绑定 */
} UIComponentBindingInfo;

typedef struct {
    int severity;        /* UIComponentDiagnosticSeverity */
    int code;            /* UIComponentResultCode（含 WARN_*） */
    const char* path;    /* JSON Pointer 风格路径；无则 "" */
    const char* message; /* UTF-8；诊断文案非 ABI 稳定契约 */
} UIComponentDiagnostic;

typedef struct UIComponentResult* UIComponentResultHandle;

/* 失败/非法参数也返回结果对象（仅分配失败可能返回 NULL）；调用方须 FreeComponentResult。 */
UICORNERSTONE_API UIComponentResultHandle UICornerstone_LoadComponentPackage(
    UIInstance instance, const char* packageJson,
    const char* packageIdOverride, const char* packageVersionOverride);
UICORNERSTONE_API UIComponentResultHandle UICornerstone_LoadComponentPackageFromFile(
    UIInstance instance, const char* filePath,
    const char* packageIdOverride, const char* packageVersionOverride);
UICORNERSTONE_API UIComponentResultHandle UICornerstone_BindComponentMap(
    UIInstance instance, const char* mapJson);
UICORNERSTONE_API UIComponentResultHandle UICornerstone_BindComponentMapFromFile(
    UIInstance instance, const char* filePath);
UICORNERSTONE_API void UICornerstone_FreeComponentResult(UIComponentResultHandle result);

/* 只读访问器：handle 为 NULL/索引越界/字段无效时安全返回 0/NULL。
   GetString 对合法字段 0..2 在有效 handle 上始终返回非 NULL 指针（无值为 ""）；
   仅 NULL handle 或 field 超出枚举范围返回 NULL。返回指针有效期至 FreeComponentResult。 */
UICORNERSTONE_API int UICornerstone_ComponentResult_GetStatus(UIComponentResultHandle result);
UICORNERSTONE_API int UICornerstone_ComponentResult_GetErrorCode(UIComponentResultHandle result);
UICORNERSTONE_API int UICornerstone_ComponentResult_GetIdempotent(UIComponentResultHandle result);
UICORNERSTONE_API const char* UICornerstone_ComponentResult_GetString(
    UIComponentResultHandle result, int field);
UICORNERSTONE_API int UICornerstone_ComponentResult_GetBindingCount(UIComponentResultHandle result);
UICORNERSTONE_API const UIComponentBindingInfo* UICornerstone_ComponentResult_GetBinding(
    UIComponentResultHandle result, int index);
UICORNERSTONE_API int UICornerstone_ComponentResult_GetDiagnosticCount(UIComponentResultHandle result);
UICORNERSTONE_API const UIComponentDiagnostic* UICornerstone_ComponentResult_GetDiagnostic(
    UIComponentResultHandle result, int index);
```

### 7.2 结果/诊断结构、所有权与语义

- **所有权**：`UIComponentResultHandle` 由引擎分配、内部保存全部字符串/数组的深拷贝；`GetString`/`GetBinding`/`GetDiagnostic` 返回的指针/结构指向句柄内部，有效期至 `FreeComponentResult(result)`（结果与实例生命周期解耦，实例销毁后仍可读取直到释放）；返回的结构/指针为只读临时视图，调用方不得修改/释放内部指针；`FreeComponentResult(NULL)` no-op；释放后指针失效（调用方不得再用）。
- **安全查询**：所有访问器对 `NULL` handle 安全返回 0/NULL；`GetBinding/GetDiagnostic` 索引 `0 <= index < count` 否则 NULL；`GetString` 在有效 handle 上对合法字段 `0..2` 始终返回非 NULL 字符串指针（无值为 `""`），仅 NULL handle 或字段超出枚举范围返回 NULL；`GetErrorCode` 成功为 `UI_COMPONENT_OK(0)`；`GetIdempotent` 未成功/默认 0。
- **C ABI 异常边界**：`ComponentPackageAPI.cpp` 导出函数不得向调用方抛出 C++ 异常。操作函数在 `try/catch (std::exception&)`/`catch(...)` 内执行，分类固定：**文件系统异常（`std::filesystem`/文件读写失败）→ `IO`；严格 JSON 入口的 nlohmann `parse_error`（语法错误）→ `JSON_SYNTAX`；其余 `std::exception`（除已在业务校验中归类为明确 `UI_COMPONENT_ERR_*` 的结果、不靠抛异常传递）/`std::bad_alloc`/未知异常 → `INTERNAL` 并附 ERROR 诊断**；业务校验错误通过返回失败结果路径传递（不抛异常）。仅结果对象本身分配失败返回 `NULL`。状态修改仍基于副本，异常不留下半更新。内部边界 helper `withComponentApiBoundary` 声明于内部头 `src/ComponentPackageAPIInternal.h`，供单元测试注入抛异常 lambda 验证映射；`ComponentHash` 内部头 `src/ComponentHash.h` 亦可被测试直接包含（测试 CMake 为目标追加 `src` 包含目录，或源内相对路径 `../src/...`；内部头不入 release/公开头）。访问器与 `FreeComponentResult` 为不抛异常（noexcept）路径且 NULL 安全。Binding 在 C ABI 操作返回 `NULL` handle 时合成 `ok=false,errorCode=INTERNAL` 诊断（分配失败），不崩溃。
- **结果内容矩阵**：

| 情形 | status | errorCode | idempotent | 身份字段 | bindings | diagnostics |
|---|---|---:|---:|---|---|---|
| 包加载首次成功（含部分默认冲突） | 1 | 0 | 0 | package/version/hash | 本次新增默认绑定（isDefault=1，按 targetName 升序） | 跳过默认绑定 WARNING（sourceName 升序）；无则空 |
| 包同键同哈希幂等 | 1 | 0 | 1 | package/version/hash | 空 | 空 |
| 包加载失败（含哈希冲突） | 0 | 具体错误 | 0 | `""` | 空 | 至少一条 ERROR |
| 映射表成功有新增 | 1 | 0 | 0 | `""` | 本次新增显式绑定（isDefault=0，按 targetName 升序） | 空 |
| 映射表全部 no-op | 1 | 0 | 1 | `""` | 空 | 空 |
| 映射表失败 | 0 | 具体错误 | 0 | `""` | 空 | 至少一条 ERROR |
| 非法参数/线程错误/缺符号（Binding） | 0 | INVALID_ARGUMENT/WRONG_THREAD/UNSUPPORTED_API | 0 | `""` | 空 | ERROR（或 Binding 合成） |

- 包加载成功但有默认冲突仍 `status=1`（非致命）；`errorCode=0`；调用方用 diagnostics 展示冲突。映射表无冲突警告。
- 诊断 `path` 示例：`/components/Card`（默认绑定跳过）、`/components/B/parts/inst_A_1/schema`、`/components/Card/template/children/0/type`、`/bindings/0/map/Card`（映射错误尽量给组/键路径；实现可确定格式，测试按约定样本断言）。
- 线程/非法状态：`null instance`/未 `initialize`/`destroying` → `INVALID_ARGUMENT`；非 UI 线程 → `WRONG_THREAD`；两者不触碰实例状态。操作返回非 NULL handle，即使失败（除非结果对象分配失败返回 NULL；异常边界见上）。

### 7.3 C++ Binding API（`binding/include/UICornerstone.h` / `binding/src/UICornerstone.cpp`）

在命名空间 `UICornerstone` 内新增（贴近现有 `EditHistoryState`/`FocusedEditInfo` 风格）：

```cpp
struct ComponentBindingInfo {
    std::string package;
    std::string packageVersion;
    std::string sourceName;
    std::string targetName;
    bool isDefault = false;
};
struct ComponentDiagnostic {
    int severity = 0;   // UI_COMPONENT_DIAG_*
    int code = 0;       // UIComponentResultCode
    std::string path;
    std::string message;
};
struct ComponentOperationResult {
    bool ok = false;
    int errorCode = 0;  // UI_COMPONENT_ERR_* / UI_COMPONENT_OK
    bool idempotent = false;
    std::string package;
    std::string packageVersion;
    std::string contentHash;
    std::vector<ComponentBindingInfo> bindings;
    std::vector<ComponentDiagnostic> diagnostics;
    explicit operator bool() const noexcept { return ok; }
};
```
在 `UICornerstone` 类（布局 API 附近）新增方法：
```cpp
ComponentOperationResult LoadComponentPackage(
    const std::string& packageJson,
    const std::string& packageIdOverride = std::string(),
    const std::string& packageVersionOverride = std::string());
ComponentOperationResult LoadComponentPackageFromFile(
    const std::string& filePath,
    const std::string& packageIdOverride = std::string(),
    const std::string& packageVersionOverride = std::string());
ComponentOperationResult BindComponentMap(const std::string& mapJson);
ComponentOperationResult BindComponentMapFromFile(const std::string& filePath);
```
- Binding 实现：调用 C ABI，创建结果 handle 后按访问器深拷贝到 C++ 结构，再 `FreeComponentResult`（RAII 内部守卫保证异常/空指针安全）；`GetBinding` 全部字符串字段（`package`/`packageVersion`/`sourceName`/`targetName`）与 `GetDiagnostic` 全部字符串字段（`path`/`message`）空指针均按空串处理；`GetString` 合法字段无值为 `""`（NULL 仅防御性按空串处理）；操作返回 `NULL` handle 时合成 `ok=false,errorCode=UI_COMPONENT_ERR_INTERNAL` + ERROR 诊断。返回值为值类型，可自由复制/移动。
- 缺符号/无效实例：任一所需 C ABI 符号为空（旧 DLL）→ 返回 `ok=false`、`errorCode=UI_COMPONENT_ERR_UNSUPPORTED_API`、一条 `severity=ERROR/code=UNSUPPORTED_API` 诊断（message 指出缺失符号），不调用空指针、不崩溃。`m_impl->instance==nullptr` 或未初始化 → `INVALID_ARGUMENT` 诊断。
- Binding 纯动态加载，不新增链接依赖；`DynamicApi.h/.cpp` 的 `Api` 结构增加 13 个函数指针槽并 `RESOLVE` 对应导出名（namespace 现有 `RESOLVE(name)` 规则）。

### 7.4 DynamicApi 与缺符号安全

- `binding/src/DynamicApi.cpp` 增加：
  `LoadComponentPackage`, `LoadComponentPackageFromFile`, `BindComponentMap`, `BindComponentMapFromFile`, `FreeComponentResult`,
  `ComponentResult_GetStatus`, `ComponentResult_GetErrorCode`, `ComponentResult_GetIdempotent`, `ComponentResult_GetString`,
  `ComponentResult_GetBindingCount`, `ComponentResult_GetBinding`, `ComponentResult_GetDiagnosticCount`, `ComponentResult_GetDiagnostic`。
  `DynamicApi.h` `struct Api` 对应 `fn...` 成员全部初始化为 `nullptr`。
- 既有旧 DLL 缺符号兼容：Binding 在调用任何新 API 前检查操作函数 + `FreeComponentResult` + 所有使用的 getter 指针非空；任一缺失返回 `UNSUPPORTED_API` 结果（不访问空指针）。`test_release_binding_probe.cpp` 用保存/置空/恢复 `Dyn::API()` 槽位方式验证所有新方法缺符号安全返回。
- 其余既有动态符号/行为不做改动。

### 7.5 文件输入与路径

- `...FromFile` 接受 UTF-8 path（Windows 用 `std::filesystem::u8path`，POSIX UTF-8 bytes）；直接以二进制/文本方式打开文件并先检查文件大小 ≤ 对应最大字节数（超限 `LIMIT`，不整读）；读取失败 `IO`；空文件/非 JSON 返回 `JSON_SYNTAX`。
- 文件 API 与内存 API 走同一严格解析/校验/应用路径；overrides 仅包文件 API 有；映射表 FromFile 无 overrides。不依赖 `instance->resourceProvider`（包/映射表是外部库文件，路径由宿主给定）。

## 8. 共享校验与 PartTypeRegistry / 占位符对齐

### 8.1 共享模块与 `PartTypeRegistry`

- `src/ComponentValidation.{h,cpp}` 使用独立命名空间 `ui_component_validation` 与自有结构（`PartTypeInfo`/`PartFieldInfo`/`PartCatalog`/`ValidationIssue`/`ValidationCode`/`ValidationResult{bool ok; ValidationIssue issue;}`（ok=true 时 issue 为空，fail-fast 首错）；不使用核心 `PartTypeSpec`/`PartFieldSpec` 名），不包含任何核心控件头/后端头/生成头（除纯数据结构），只依赖 C++17 标准库、nlohmann json、`src/UnicodeNameTable.h`（内部生成头）。提供：
  - 常量/谓词：`isReservedControlType`（28 项，同 §4.3）、`isValidComponentName`、`isValidPartToken`、`isPlaceholderValue`（与 `tools/LayoutValidator.cpp:84-88` 完全一致）、`isBuiltinControlType`（27 布局类型，含历史别名单独谓词/集合）；
  - `PartCatalog` 抽象（只读：`find(schema) -> const PartTypeInfo*`、`selfCheck` 错误输出）；核心适配器遍历 `PartTypeRegistry::types()`（核心 `PartTypeSpec`/`PartFieldSpec`）转换为共享 `PartTypeInfo`/`PartFieldInfo`（字段/type/typeRef/enum/root/child/propertyMap）；tools 适配器由 `g_partTypes`（从 `part-types.json` 解析的 json）构建同形结构；
  - **tools 共享范围（方案 A）**：tools 只调用基础谓词（`isPlaceholderValue` 等）与 `validateLeafPartValue(schema, descriptorContext, value, catalog, placeholderAware, path, err)`（叶 part 值规则：`parts` 键先拒绝、跨字段互斥先判、占位符先行跳过、非占位符字段/typeRef 校验）；`descriptorContext` 显式携带 `schema`、`include`、`exclude`、`hostForwarded` 与 legacy 兼容标志（tools 传入其 `validateEmbeddedPart` 现有 descriptor 上下文，保留 `include`/`exclude`/`hostForwarded` 过滤与旧 `rect` 行为；核心传入标准包 descriptor 上下文：无 `hostForwarded`/legacy，白名单为严格字段表，`rect` 在 descriptor 阶段已拒绝）；tools **不调用** descriptor 级校验（`validateComponentPartsDescriptor`/`validateTemplateDefaultParts`/`validateStandardComponents`），其既有 `validateComponentDefinitions`/`validateComponentInstances` 与 descriptor 校验（含旧 `partFieldPathMatches` 的 `rect` 兼容、`propertyMap` 现状）保持不变，因此既有 validator 校验集/输出语义不变。
  - **核心标准包校验范围**：核心同时使用 `validateLeafPartValue` 与核心/包专用 `validateComponentPartsDescriptor`（`propertyMap` 键非空且严格字段表匹配、**不接受 `rect`**；叶/根 descriptor 禁用 `parts` 键；组件目标 descriptor 严格仅 `id`/`schema` 且 `id` 必须合法 token；component target/direct child 校验等）、`validateTemplateDefaultParts`、`validateStandardComponents`（全部组件定义/模板遍历 `visitControl`+`scanStructure`/槽/依赖图/环/上限）。`ComponentValidation.{h,cpp}` 自包含包/映射表 JSON 键常量，**不包含 `ComponentPackageKeys.h`**（或任何核心头），tools 仅需生成拷贝 `ComponentValidation.h/.cpp` + `UnicodeNameTable.h` 三文件即可编译，保持可整体拎走构建。
- **工具侧接入**：`tools/CMakeLists.txt` 在配置/构建期把 `../src/ComponentValidation.h`、`../src/ComponentValidation.cpp`、`../src/UnicodeNameTable.h` 复制到 `build/tools/generated/`（同 PropertyNames 的 `copy_if_different` + `DEPENDS` + 自定义 target 模式），`validate_layout` 源列表加入生成的 `ComponentValidation.cpp` 并 include `generated/`；`tools/LayoutValidator.cpp` 将现有 `validateEmbeddedPart` 的叶值/part 校验部分改为调用共享函数（其 `Keys`/`Issue`/`strict` 结构、布局节点遍历、schema 校验、`validateComponentInstances`/`validateComponentDefinitions` 的布局宽松语义与报错级别/流程保持；不扩展 tools 的槽遍历/包校验入口），`part-types.json` 数据仍按现有命令行/同目录逻辑加载并适配为 `PartCatalog`。
- **共享模块命名与错误码映射**：`ComponentValidation` 使用独立命名空间 `ui_component_validation` 与自有结构名（`PartFieldInfo`/`PartTypeInfo`/`PartCatalog`/`ValidationIssue`/`ValidationCode`/`ValidationResult`），**不包含 `PartTypeRegistry.h` 或任何核心头**，避免与核心 `PartTypeSpec`/`PartFieldSpec` 全局结构冲突；核心与 tools 各自提供适配器把 `PartTypeRegistry`/runtime `part-types.json` 数据转换为共享 `PartTypeInfo`/`PartFieldInfo`。共享内部 `ValidationCode` 的整数值与 C ABI `UI_COMPONENT_ERR_*` 确定映射：`Limit=4`、`Components=12`、`NameInvalid=13`、`TemplateRoot=14`、`Props=15`、`Parts=16`、`Reference=17`、`DependencyCycle=18`（错误对象 `ValidationIssue{int code; path; message}`）；核心 `ComponentPackageAPI` 将 code 转为 `UIComponentResultCode`（未知值防御性转 `INTERNAL=29`），核心单元测试 `static_assert`/断言数值一致。tools 不映射 C ABI，仅用内部 code 表达其原有 Issue（仍走既有 Level 输出）。
- 核心严格包校验不调用任何 tools 可执行或文件；只在编译期包含共享源；`PartTypeRegistry` 仍由核心 `CMakeLists.txt` 从 `docs/schema/part-types.json` 唯一源注入（不复制/改动该 JSON）。
- **占位符**：统一用共享 `isPlaceholderValue`（与现有 validator 相同，不新增 trim 规则）；**跨字段互斥先于占位符跳过**（image/image-resource、checked/check-state 按键存在性先拒绝；与 `LayoutValidator.cpp:583-592` 一致）；**占位符先行**：模板默认 `parts` 叶值对象逐字段先判占位符并跳过（允许占位符出现在未知字段名/对象子字段，与现有 validator 一致）；`parts` 键本身始终拒绝不受占位符影响；非占位符字段必须字段名白名单且类型/枚举/typeRef 严格。包顶层/映射表/组件名/版本/目标名不适用占位符规则（字符串须满足各自规则）。
- **验证 parity**：核心 `test_cr_component_package` 包含叶 part 校验正/负例（与 `tools/tests` 既有 `bad_*part*` 等效样本，并补 `propertyMap` 键白名单/`rect` 拒绝/叶 descriptor `parts` 键/组件目标 id token/占位符先行未知字段与跨字段互斥正负例）并核对 `PartTypeRegistry::selfCheck` 与 `docs/schema/part-types.json` 数据同源（构建注入 + 测试读取/比较关键字段）；`tools` 构建后运行既有 ctest 集合全部通过（期望保持 79/79，实际以实施日志为准）：共享 `validateLeafPartValue` 的叶值/占位符/互斥样本核心与 tools 结果一致，descriptor 严格规则（propertyMap 键白名单、`rect` 拒绝、组件目标严格仅 id/schema）仅核心标准包/设计器口径，不要求 tools 接受该新拒绝（tools 保持旧 `rect`/propertyMap 原行为）。

### 8.2 Unicode 生成器

- 修改 `testing_scripts/gen_unicode_width_table.py`（保留宽度表生成逻辑与既有样本）：
  - 同一 `EXPECTED_UNICODE_VERSION="15.0.0"` 校验下增加 `build_name_ranges()`：遍历 `0x80..0x10FFFF`，`unicodedata.category(chr(cp))[0] in ("L","N","M")` 生成闭区间合并列表（预期 791 区间、140,323 码点；样本断言见 §4.3）。
  - `--check` 同时逐字节比对 `src/UnicodeWidthTable.h` 与 `src/UnicodeNameTable.h`（生成输出固定 LF/无时间戳/无绝对路径/UTF-8 BOM 或纯 ASCII 与现有头风格一致；生成的 `.h` 为内部头不入 release）；运行 `python -X utf8 testing_scripts/gen_unicode_width_table.py --check` 失败非零。
  - 生成头提供 `namespace ui_unicode_name { bool allowed(uint32_t cp); }`（`cp < 0x80` 由调用方 ASCII 规则处理或返回 false；`>=0x80` 二分查找区间表），不暴露到 C ABI/release 头。
- 共享样本：设计器与引擎使用同一批名称正负例（见 §4.3）；引擎测试放置于 `test/assets/cr20261228001/`（或测试内联常量），与设计器阶段 A/R 测试对齐。

## 9. 兼容、风险与限制

1. **既有布局/解析兼容**：`parseComponents` 旧定义宽松行为、未知类型告警跳过、旧非 Panel 根回退、旧 `parts` 运行期容错 warn+skip、`LoadLayout` 失败保留旧布局、布局内嵌 `components` 局部作用域、`ApplyTheme`/主题包行为均保持不变；唯一口径对齐例外：`applyComponentParts` 对合法占位符（`{{prop}}`）字段先于字段注册表白名单放行（与 `LayoutValidator`/标准包占位符先行一致），不再仅因占位符字段名未注册而跳过整个 part。无 store 注入时 `LayoutParser` 与旧版等价（除该占位符对齐例外）。回归运行既有全部测试（组件/嵌套 parts/根 panel/槽控件/context-menu-id/实例缩放等）确认。
2. **标准包严格 vs 旧布局严格/宽松**：仅 `LoadComponentPackage` 与设计器标准包导入使用 §4 严格规则；旧布局 JSON `components` 可加载非法/非标准定义的历史宽松行为保留；`tools/LayoutValidator` 既有校验集/旧布局结果不变（仅共享叶 part 值校验实现，descriptor 校验保持其既有 `rect` 兼容与 propertyMap 原规则；输出语义一致）。`validate_layout --strict` 不知道运行时包绑定：含“布局内嵌组件引用实例可见包名”的布局离线校验仍会按原规则报未知组件；运行时 `LoadLayout` 可用绑定解析；设计器/文档明确区分。
3. **名称规则/Unicode 版本固定**：Unicode 15.0.0 固定，升级需新 CR 与生成器/测试/设计器样本同步；不规范化（`Ａ`≠`A`，`é` 组合/预组合字节不同视为不同名）；保留名集合按本 CR 冻结（含 `image-button`，不含非布局内部类型）；设计器/宿主需按同一规则生成/校验包名。
4. **包/映射表只读与不写回**：加载不修改包/映射文件、布局 JSON 或已展开控件；不写回、不对外暴露/不持久化未知字段与原始外壳（内部不可变 `components` 解析树保留原始内容供 `contentHash`/既有解析，未知字段不参与运行时语义）；`contentHash` 不包含 `meta`/外壳；幂等仅同键同哈希；同键异哈希拒绝可能导致修改组件后的同版本包需升级 `packageVersion` 或改 `packageId`（设计预期，文档说明）。
5. **名称冲突与遮蔽**：布局内嵌同名优先并告警；跳过的默认绑定需显式映射新名；不同包同名组件第二个包需映射；显式映射不能覆盖已有显式绑定（需更换 target 或新包版本/新包名）；v1 无卸载/解绑，加载前规划好包身份与映射。
6. **性能/资源**：校验和哈希为加载期一次性开销（正常包 ms 级；16 MiB 上限限制最坏输入）；解析器查找改为有序 map 对数查找（通常绑定数小）；不改变绘制热路径；上限表防止内存/递归滥用；`contentHash` SHA-256 规范化在大包（16MiB）有可接受开销，测试记录耗时不做硬门禁（除测试执行不超时）。
7. **线程与生命周期**：新 API 强制 UI 线程（与 `initialize` 记录线程一致），其他线程返回 `WRONG_THREAD`；不改变其他既有 API 的约定；包/绑定表随 `UIContext` 销毁释放，子视口独立，已展开控件与结果句柄生命周期解耦（结果句柄独立拷贝，需释放）。
8. **ABI/兼容**：新增导出符号与枚举/结构；不改既有结构布局/既有函数签名；Binding 旧 DLL 缺新符号安全返回错误；`release/binding/include/UICornerstoneAPI.h` 与 `UICornerstone.h` 必须随 release 同步，`PropertyNames.h` 不变（新增包/映射键常量放内部头，避免扩大布局 validator 键集）。
9. **共享校验边界**：`tools` 只共享叶/part 校验与名称谓词，不改变其独立可拎走构建模式（新增源走 generated 拷贝，不直接依赖核心目标）；`LayoutValidator` 的槽/包级严格遍历不在本次扩展范围（既有校验集合不变），核心严格包校验独立完整。

## 10. 自动化测试与验收计划

> 测试遵循 `design/guidelines/testing.md`：窗口测试参数 `auto=5`（需要更多帧用 `auto=10`）、shell `timeout` 保护、`build/{backend}/test/Debug` 或 `{backend}_dll` 目录运行、DLL 集成验证 LoadLayout JSON 路径；以下测试基线实施前记录、实施后以实际日志为准。

### 10.1 标准 C++ 专项 `test/test_cr_component_package.cpp`

建议由 `TestRunMain`（或显式 `auto=` 解析）驱动，使用 `UICornerstone` 实例/模拟后端；测试分节：

| 编号 | 主题 | 关键断言 |
|---|---|---|
| T1 | 严格 JSON 与格式/版本/meta | 重复键（顶层/components/props/parts/template/映射 map）拒绝 `JSON_DUPLICATE_KEY`；非法 UTF-8/语法/空串/顶层非 object（数组、`null`、字符串、数值、布尔）`JSON_SYNTAX`；深度 64 通过、65 `JSON_DEPTH`；`format` 错/主题包/映射表 `FORMAT`；`version` 浮点 `1.0`/字符串 `"1"`/bool/0/2 `VERSION`；`meta` 非对象、`meta.id`/`meta.version` 非字符串 `META`；未知字段忽略且不写回 |
| T2 | 包身份 | 显式双覆盖/单字段覆盖/空白或空串回退/`meta` 空串仅无有效覆盖时 `IDENTITY`/有效覆盖补足空 `meta`/trim 后生效身份/结果身份字段；`meta` 缺失 + 双覆盖合法；`meta` 缺失无覆盖失败 |
| T3 | contentHash | 键序/空白/meta/format/version/顶层未知字段变化哈希相同；组件内容/名称变化哈希不同；同键同哈希幂等返回身份/hash、空新增、`idempotent=1`；同键异哈希拒绝 `CONTENT_HASH_CONFLICT` 原子不变；SHA-256 标准向量（`""`/`abc`/56 字节向量等）；小写 64 hex；规范化黄金用例：对象键排序、字符串转义（引号/反斜杠/换行/控制字符/非 ASCII 原样 UTF-8）、数值保持类型（`1` vs `1.0` 不同）、`-0.0`→`0.0`、浮点最短往返/指数形式；内部 `ComponentHash` 辅助与 C ABI 结果指纹一致；同一黄金 fixture 含浮点（`0.5`/`1.25`/`1.0`/`1e20`/`-0.0`/整数 `1` 等）与字符串转义的黄金规范化字节/预期 hex 在 SDL3/SFML/raylib Debug/Release 三后端断言完全一致（不依赖 locale/格式化差异）；每次加载/幂等不重复绑定 |
| T4 | 名称与保留名/Unicode | 28 保留名全部 `NAME_INVALID`（含 `numeric-up-down`/`list-view`/`tab-control`/`context-menu`/`image`/`animation`/`shape`/`status-bar`/`image-button`）；`Button`、`menu-item` 等允许（按冻结集合）；ASCII 允许/禁用逐项；非 ASCII L/N/M（中文/かな/한/é/٠/组合记号 `\u0301`）通过；全角标点/emoji/ZWJ/表意空格/中点拒绝；64 码点通过/65 拒绝；`__`/`$`/`.`/`:`/`/`/`\`/空白拒绝；单 `_`/首尾 `_`/`-`/数字起始通过；`Ａ` 与 `A` 不归一化；原始输入非法 UTF-8（过长/截断/代理等）由严格 JSON 解析层 `JSON_SYNTAX` 拒绝（见 T1），共享 `isValidComponentName` 谓词单测对非法 UTF-8 字节（过长/截断/代理）直接断言返回 false；`gen_unicode_width_table.py --check` 及各 Unicode 样本 |
| T5 | 组件定义/props/模板根/引用 | 非对象定义/缺模板/非 Panel 根 `TEMPLATE_ROOT`；`props` 非对象、prop 非对象/缺 type/非法 type `PROPS`；有效 props 扩展字段保留通过；模板子树 `layout.type`/菜单 `separator`/`props`/`parts` 对象 `type` 不误判；TreeView 多层 `items[].children[]` 数据节点（无 `type`）、未知扩展数据对象含 `type`/`children`/`tabs`/`page` 键不被当控件/不误计数；组件实例节点传递名为 `leadingControl`/`trailingControl`/`editorControl`/`cellControls`/`children` 的 props（对象/字符串）合法且不产生依赖/节点计数；内建控件数据子树中保留槽键（`leadingControl` 等）非 object 拒绝、普通未知字段（非保留槽键）含 `type`/`children`/`tabs`/`page` 不误判；`tabs` 非数组/`tabs[*].page` 存在但非 object 拒绝 `REFERENCE`，缺 `page` 的 tab（仅标题/槽控件）合法通过；控制节点缺 type/未知类型/引用外部布局或其他包/插件类型 `REFERENCE`；节点数（含模板根）16384 通过/16385 或超过上限 `LIMIT` |
| T6 | 槽控件与依赖图 | TabControl `tabs[*].page`+页 children、Tab `leadingControl`/`trailingControl`、ListView `cellControls[].control`/`leadingControl`、TreeView `leadingControl`/`editorControl`（含多层 `items[].children[]` 内槽控件，如第 3 层节点 `leadingControl` 引用组件被识别为依赖）、Menu/ContextMenu item `leadingControl`、StatusBar item `leadingControl` 作为依赖边被扫描/校验；槽内非法引用/`leadingControl` 非 object/`cellControls` 元素非法或 `control` 缺失拒绝；槽内组件循环 `DEPENDENCY_CYCLE`；数据对象中的 `type`/`children`/`tabs`/`page` 不产生依赖/不重复访问；通过槽/`parts` 的 A↔B 循环、自引用（模板直接/间接、parts 目标）`DEPENDENCY_CYCLE`；正常多层依赖/重用通过 |
| T7 | parts 声明与叶 part 校验 | part 名非法 token/`$root`/空；直接子 `id=="$root"` 拒绝（含组件完全未声明 `parts` 的正反例）；缺失/未知直接子 id；root part schema 非 panel/root 不允许/模板根非 panel；叶 part 非注册 schema/root/child 属性不符/schema 与直接子 type 不匹配；`include`/`exclude` 非数组/非 string/未知字段路径/`rect`（标准包严格拒绝 `rect`）、`propertyMap` 类型/未允许/非 string/未知键/空键/`rect`/允许点号前缀键；叶/根 descriptor 含 `parts` 键（任意值）拒绝、其它未知键按规则忽略；组件目标 part 仅 `id/schema`（include/exclude/propertyMap 及其他键拒绝）、组件目标 `id` 非 token（`inst.A`/`a__b`/含 `/`/`\`）拒绝、组件目标 schema 非自身组件/直接子类型不匹配、目标 `$root` 拒绝；重复目标 id；PartTypeRegistry 全字段/typeRef 正负例（含 image/image-resource、checked/check-state、colors/font/shadow/box-shadow 白名单）；`PartTypeRegistry::selfCheck` 与 `docs/schema/part-types.json` 同源断言 |
| T8 | 模板默认 parts 与占位符 | B→A 模板子实例 `parts` 默认值：已声明/未声明 part、非对象值、叶值字段白名单/类型、组件目标值仅 `parts`/null、嵌套 parts 深度 8 通过/9 `LIMIT`、part 祖先循环；占位符先行：`{{prop}}`（含 `{{ prop }}` 前缀后缀判定）在标量/对象子字段及未知字段名上放行（与 validator 一致）；跨字段互斥先于占位符：`image`+`image-resource` 或 `checked`+`check-state` 同时存在即使值均为占位符也拒绝；非占位符未知字段名/非法值拒绝；叶值含 `parts` 键即使占位符也拒绝；`{}` no-op 通过；模板内组件实例 `parts` 默认值经严格校验不误拒 `layouts/cr_nested_component_parts.json` 的 `components` 对象合法样本 |
| T9 | 映射表校验与原子增量 | `format`/`version`/`bindings` 缺失/空/非数组/组缺字段/package 或 packageVersion 空白（含 trim 后空）/`map` 空/键值非 string 错误；`package`/`packageVersion` 字段两侧空白 trim 后匹配已加载生效身份（含显式覆盖 trim 后的身份）；trim 后重复组（含 `" pkg "`/`"pkg"`、含控制字符身份不因拼接碰撞）`DUPLICATE_PACKAGE_GROUP`；包未加载/版本不符；未知源组件；目标名非法（JSON 可表达：`.`/`:`/`__`/保留名/65 码点/非 ASCII 禁用类别等）`TARGET_NAME_INVALID`；非法 UTF-8 字节由严格 JSON 解析层拒绝 `JSON_SYNTAX`（见 T1），并由共享 `isValidComponentName` 谓词单测直接断言过长编码/代理/截断字节返回 false；目标冲突（其他源默认/显式、同表先/后条目、target==被占用原名）`TARGET_CONFLICT`；显式同源不同目标 `BINDING_CONFLICT`；显式同目标 no-op、默认同名 no-op、无绑定分支新增成功；默认绑定保留；未知字段忽略；任一失败原子回滚（之后加载布局仍只能见旧绑定）；多表增量；绑定数上限 `LIMIT`；`map` 重复 JSON 键在解析层拒绝 |
| T10 | 包加载/冲突/解析优先级 | 未加载映射按原名默认可用（布局 `type:"Card"` 展开，FindControl 内部 id 前缀）；两包同名先后加载：首包默认生效，次包跳过默认绑定 WARNING（code=1001/path/消息含占用信息），布局仍解析首包，次包通过显式映射 `P2_Card` 可引用（原被跳过源可绑定）；显式映射 target 默认保留；布局内嵌同名合法定义遮蔽+告警且仍可经映射别名访问包；布局内嵌同名非法定义被跳过时不产生遮蔽告警、解析回落到可见绑定；布局内嵌模板 `type` 与 `parts[*].schema` 引用包可见名（别名/默认源名规范身份匹配、嵌套 parts 覆盖、根/叶 part、槽控件）通过；非法/不匹配 part 走现有 warn+skip 不改绑；包内模板引用同包源名不被布局内嵌同名劫持（Package scope 隔离）；同一包组件分别通过原名默认绑定与显式别名在无显式 id 下多次实例化时默认实例 id（源名 `_comp_<sourceName>_<seq>`）按序列递增且不冲突/FindControl 可分别定位；旧布局内嵌 `components` 非 Panel 根告警回退/非法定义跳过仍可加载（与严格包双侧断言）；`parseComponents` 旧 knownTypes 行为不变；默认 `max-nest-depth=8` 下超深模板告警跳过、布局根设置足够 `max-nest-depth`（≤64）后完整展开 |
| T11 | 实例生命周期/子视口/重复加载 | owner 与 `CreateViewport` 子视口包/绑定表独立：owner 加载后子视口布局引用不可解析（警告/无组件），子视口单独加载后可用，子视口映射不改变 owner；两个独立实例隔离；重复 `LoadLayout` 使用当前绑定且不清表；加载新包/映射后旧布局控件不追溯变化、后续布局生效；`LoadLayout` 失败保留旧布局且包表不变；销毁实例/子视口清理（Debug 无泄漏）；错误线程调用返回 `WRONG_THREAD`，状态不变、结果句柄独立可释放 |
| T12 | 结果/内存/边界 | 成功/失败/幂等/冲突各结果字段矩阵（失败身份字段固定 `""`）；`GetString` 有效 handle 合法字段恒非 NULL（无值 `""`）、非法字段/NULL handle 返回 NULL；RFC 6901 路径 `~0`/`~1` 转义、根路径 `""` 与空键路径 `/` 区分；bindings 排序/诊断排序；null/越界访问安全；结果句柄在实例销毁后读取仍有效至 Free；Free(NULL)；重复 Free 非预期不测（调用方契约）；参数 NULL/空实例/未初始化 `INVALID_ARGUMENT`；包/映射 16MiB/4MiB 边界（生成超限内存输入/文件）`LIMIT`；组件数 1024/1025、parts 1024/1025、节点（含模板根）16384/16385、JSON 深度 64/65、映射组 1024/1025、映射条目 4096/4097、每实例包数 256/257、每实例绑定数 4096/4097 边界；文件不存在/不可读返回 `IO`；严格 JSON `parse_error` 转 `JSON_SYNTAX`；异常边界经内部 `withComponentApiBoundary` helper 注入 `std::bad_alloc`/`std::runtime_error` 转 `INTERNAL` 且状态不变（测试通过 `src` 内部头包含方式访问）；时间记录（正常包与幂等调用）不设硬门禁 |

### 10.2 C ABI / 集成 / Binding / 工具测试

1. **新增 `test/test_cr_component_package_cabi.cpp`**：独立 C ABI 测试（`UICornerstoneAPI.h` C 头 + DLL 模式），按规范支持 `auto=` 任意顺序、`timeout 30`；通过 JSON 布局验证加载包/映射→LoadLayout→FindControl/属性读取/渲染路径，覆盖：
   - 全部新 C ABI 函数（内存+文件输入、overrides、result handle 全部访问器/字段/绑定/诊断/Free/NULL 安全）；
   - 解析优先级/别名/嵌套 parts/布局内嵌 parts schema 可见名/子视口隔离/重复加载/失败原子在真实实例上的端到端表现；
   - 三后端（SDL3/SFML/raylib）Debug/Release 构建运行通过（raylib 单窗口/headless 规则按既有测试约定，不依赖多窗口视觉）。
2. **扩展 `test/test_fromsource_cabi.cpp`**：追加轻量 smoke（加载最小标准包 + 可选映射 + JSON 布局实例化并 FindControl），验证三后端 fromsource DLL 全链；不改变既有断言。
3. **扩展 `test/test_release_binding_probe.cpp`**：使用 `release/binding/include` 编译；编译期核对新枚举/结构/方法声明；运行期调用 `LoadComponentPackage`（内存）与 `BindComponentMap`（可嵌入 fixture 或文件路径），断言 C++ `ComponentOperationResult` 字段/绑定/诊断/幂等/错误码；置空/恢复 `Dyn::API()` 新槽位验证旧 DLL 缺符号安全（`UNSUPPORTED_API`、不崩溃）；将操作槽位替换为返回 `NULL` handle 的假函数验证 Binding 合成 `ok=false,errorCode=INTERNAL` 诊断不崩溃后恢复；`GetString/accessor` NULL 安全由 C ABI 测覆盖；文件路径测试用测试工作目录可创建临时文件（如 `Temp/` 或测试输出目录，测试结束清理）。
4. **既有回归**：`build/{sdl3,sfml,raylib}` 与 `_dll` Debug/Release（先 SDL3，稳定后 SFML/raylib，按 `testing.md`）；`bash testing_scripts/run_regression.sh` 扫 `FAILED`；重点相关既有测试 `test_cr_component_parts`、`test_cr_nested_component_parts`、`test_cr_component_root_panel`、`test_cr_part_type_expansion`、`test_cr_placeholder_color`、`test_cr_component_instance_scale`、`test_cr_context_menu_id`、`test_cr_slot_controls` 等全部通过。
5. **tools 与共享校验**：`cmake -S tools -B build/tools && cmake --build build/tools --config Debug`；`ctest --test-dir build/tools -C Debug --output-on-failure` 既有集合全部通过（期望保持 79/79，实施时记录实际数，含 schema/负例/embedded/component parts；共享 `validateLeafPartValue` 的叶值/占位符/跨字段互斥样本核心与 tools 结果一致；`propertyMap` 键白名单/`rect` 拒绝/组件目标严格规则仅核心标准包，tools 保持旧 `rect` 兼容与 propertyMap 原行为，不以这些严格 descriptor 规则要求 tools 一致）；确认 `validate_layout --strict` 既有布局/样本输出行为不变；运行 `python -X utf8 testing_scripts/gen_unicode_width_table.py --check`。
6. **性能/上限**：在 `test_cr_component_package` 中记录标准示例包与 1000 组件包加载/hash/解析器查找耗时；超限用例（大小/深度/节点/组件/parts/映射组/实例容量）精确触发 `LIMIT`/`JSON_DEPTH`；不做时间硬门禁（按工程惯例记录基准）。

### 10.3 验收对照

| 需求/评审项 | 设计章节 | 验收测试 |
|---|---|---|
| 核心标准包严格校验 + 共享代码 | §4、§8.1 | T1~T8、CABI、tools ctest、共享样本 |
| PartTypeRegistry / `{{prop}}` 对齐 | §4.4、§8.1 | T7、T8、tools 既有 parts 样本 |
| 名称全集/白名单/Unicode 15.0.0 | §4.3、§8.2 | T4、生成器 `--check`、T6/T7 名称边界 |
| 解析器注入/源名/别名/parts/槽/遮蔽/子视口 | §6、§5.1 | T10、T11、CABI 端到端 |
| 映射表校验/稀疏/增量/原子 | §5.3 | T9、CABI、Binding probe |
| C ABI/Binding/DynamicApi/结果诊断/缺符号 | §7 | test_cr_component_package_cabi、test_fromsource_cabi、release probe |
| contentHash 规范化/SHA-256/幂等冲突 | §4.5 | T3、T10 |
| 资源/深度上限 | §5.4 | T1、T5、T8、T9、T12 |
| 旧布局/validator 兼容双侧 | §9、§8.1 | T10、既有回归、tools ctest |
| 三后端 Debug/Release/文档/release | §10、§11 | 各后端构建运行、文档审阅、release 检查 |

## 11. 文档、示例与发布计划

1. **用户手册**：
   - `docs/advanced/components.html`：新增“运行时组件包与映射表（阶段 R）”章节：标准 `.ccomp.json` / `.ccompmap.json` 格式、校验与名称规则（内建保留名 28、白名单、Unicode 15.0.0、上限）、可复现示例包/映射 JSON、解析优先级/布局内嵌遮蔽/子视口隔离、C ABI 与 Binding 用法、结果/诊断/错误码/线程与无卸载限制、旧布局 `components` 兼容差异说明；并提示深层组件模板需在布局根设置足够 `max-nest-depth`（默认 8、上限 64）；保留既有组件截图（无新控件，无需新增控件截图；如有示例界面用已有组件图或文字说明）。
   - `docs/declarative-ui.html` / `docs/appendix/declarative-syntax.html`：更新组件小节引用运行时组件包章节与标准包名/内建保留名说明，明确旧布局内嵌 `components` 宽松行为不变；`docs/advanced/cabi.html` 与 `docs/cpp-binding.html` 增加入口/链接。
   - `docs/appendix/capi.html`：完整新 C ABI 常量/枚举/结构/函数签名、返回值/诊断/所有权/顺序/错误码表、内存/文件示例与生命周期；`docs/appendix/binding.html`：C++ 结果结构与方法、示例、缺符号/错误处理。
   - `README.md`：功能列表增加实例级组件包/映射表运行时加载，指向用户手册C ABI/Binding章节。
   - 更新 `docs/assets` 下已有示例布局/包文件（若新增演示 fixture，保证可运行/可复现；不修改既有截图）。
   - 刷新 `design/API_Mapping_Table.md`：登记新增 C ABI 函数/C++ Binding 方法/内部接口映射（按 AGENTS 新增验收清单第 14 项核对缺口标注）。
2. **示例**：新增 `binding/samples/sample_component_packages.cpp`（或等价 C/C++ 示例）：`auto=`/`backend=` 参数约定、加载内存标准包（含两个组件/嵌套 parts/占位符）、可选映射表、`LoadLayout` 展示，缺文件/错误结果打印诊断；注册到 `binding/CMakeLists.txt` 的 `BINDING_SAMPLES`；同时 C ABI 示例片段嵌入 `docs/appendix/capi.html`（单文件可编译概念示例）。
3. **Schema/PropertyNames**：`docs/schema/declarative-ui.schema.json`、`docs/schema/part-types.json` 内容不变（不新增布局属性/控件）；不扩展 `PropertyNames.h`（包/映射键常量放核心内部 `src/ComponentPackageKeys.h`，校验模块自包含键常量；避免扩大 `LayoutValidator` 布局键集）；重建 `build/tools` 验证 `validate_layout --strict` 不回归。若实施中发现需要公开常量，再经评审确认并同步 release/headers（当前设计不预期）。
4. **Release 交付**：三后端 Debug/Release 构建 → `build_scripts/make_release.bat` 更新 `release/`（`UICornerstone.dll`、`UIBackend_{sdl3,sfml,raylib}.dll`、`release/binding/include/UICornerstoneAPI.h` + `UICornerstone.h`、docs、tools 等）；运行 `python testing_scripts/check_release_headers.py`；按 AGENTS 交付通道仅将 `release/` 同步到设计器 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/`（实施交付阶段且经用户确认，本设计阶段不做）；同步后运行 `check_release_headers.py --submodule-root ...` 与只读一致性核对。
5. **设计与实施记录**：设计评审通过后实施；实施后刷新本设计文档状态（v1.x/实施记录）、`design/guidelines/history.md`、`requirements/UICornerstone_配合修改清单_2026-12.md` 引擎记录；阶段 R 引擎项置 closed 需设计器/用户联调验收后按 CR 协作规则执行（本设计阶段保持 open）。
6. **评审门禁**：本设计稿完成须先经**独立文档检视**（只读新会话）通过与设计器/用户评审通过，方可进入源码实施；实施后走独立代码检视与联调闭环。

## 12. 实施步骤与门禁（评审通过后执行）

1. 共享基础设施：`UnicodeNameTable` 生成器/头 → `ComponentValidation`（名称/叶 part/占位符/严格包校验）→ `StrictJson` → `Sha256`/`ComponentHash`；验证：生成器 `--check`、单元向量、共享校验夹具（核心与 tools 双侧）。
2. `ComponentPackageStore` + C ABI 结构/函数 + 文件输入 + 结果/诊断/所有权；验证：`test_cr_component_package` T1~T9/T12 与 `test_cr_component_package_cabi`。
3. `UIContext` 存储/线程/生命周期 + `LayoutParser` 注入/作用域（6 处解析判断替换 + `parseComponents` 接入） + `UIContext`/API 集成；验证：T10/T11、既有组件/parts/槽/context-menu 回归。
4. Binding 结构/方法 + DynamicApi 符号/缺符号 + release probe + fromsource 集成；验证：Binding probe、fromsource 三后端、release 头编译。
5. tools 共享接入 + 构建/ctest/validate_layout 回归；验证：tools 独立构建（Debug/Release）与既有测试全集。
6. 三后端 Debug/Release 构建与全量回归（先 SDL3 稳定后 SFML/raylib）；`timeout`+`auto=5`；记录测试计数/失败；性能记录。
7. 文档/示例/用户手册/schema 复核/README/`design/API_Mapping_Table.md` 刷新；独立文档检视与代码检视闭环；`make_release` + headers 检查 + 子模块交付同步（交付阶段）；requirements/history 刷新，设计器联调验收闭环。

## 13. 评审确认结果与意见吸收（设计器 2026-12-28 / 用户确认进入实施）

> 设计器只读评审结论：**通过（无阻塞项）**（`Temp/CR20261228001_设计器评审意见.md`；引擎只读核对设计稿/源码/工具/Binding/release）；§13 八项全部确认；用户确认按设计 v1.6 进入实施。阶段 R 联调验收在设计器收到引擎交付后开展。

| 项 | 确认结果 |
|---|---|
| 1. C ABI 命名/形态 | **确认**：§7.1 的 **4 个操作函数 + 结果句柄 + 8 个只读访问器 + 1 个释放函数**（共 **13** 个新导出符号；即“8 访问器 + 1 释放函数”，不再使用“9 个访问器/释放函数”表述）、错误码/诊断结构/字段枚举；不新增额外查询/卸载 API |
| 2. 上限数值 | **确认**：§5.4 全部上限（16 MiB 包 / 4 MiB 映射表 / 深度 64 / 1024 组件 / 16384 节点 / 1024 parts / 嵌套深度 8 / 1024 组 / 4096 条映射 / 每实例 256 包 / 4096 绑定） |
| 3. 名称保留集边界 | **确认**：27 布局内建类型 + 历史别名 `image-button` = 28 保留名；`menu-item`/`menu-panel`/`handle-control` 不列入（可作组件名，建议避免混淆）；与设计器阶段 A 共享样本一致 |
| 4. 内容哈希细节 | **确认**：仅 `components` 规范化 + 域前缀 `cornerstone.components.v1\n` + SHA-256 小写 64 hex；设计器/宿主视为不透明指纹不自行复算；数值类别/`-0.0`/浮点黄金字节在后端间锁定 |
| 5. 幂等/冲突结果 | **确认**：同键同哈希返回空新增/空诊断/`idempotent=1`；首次加载默认绑定冲突为非致命 WARNING（`status=1,errorCode=0`）；失败结果身份字段固定 `""`（含哈希冲突） |
| 6. 未知字段策略 | **确认**：包/映射表未知字段静默忽略、不拒绝、不写回/不保存原始外壳；内部 `components` 树保留原始内容供哈希与解析、不参与语义 |
| 7. 默认实例 id 与规范身份 | **确认**：包组件默认实例 id 用源名 `_comp_<sourceName>_<seq>`；布局内嵌 `type`/`parts[*].schema` 按规范身份匹配（别名/默认名同指一源组件） |
| 8. 线程约束 | **确认**：新 API 强制 UI 线程返回 `WRONG_THREAD` 且状态不变；既有 API 线程行为不变 |

设计器非阻塞对齐项吸收情况（已纳入实施要求）：

1. 设计器阶段 A/G 在联调前补齐结构严格校验、模板默认 `parts` 值与上限对齐（设计器侧任务，不阻塞引擎实施）。
2. 共享 `validateLeafPartValue` 显式接收 descriptor 上下文（`schema`/`include`/`exclude`/`hostForwarded`/legacy 标志），tools 保留既有 `include`/`hostForwarded`/`rect` 行为（§8.1）。
3. `scanStructure` 槽键边界：组件实例节点的 props（含同名 `leadingControl` 等）不参与结构扫描；内建控件数据子树按保留槽键规则校验并明确未知普通字段不误判（§4.4 + T5/T6）。
4. `contentHash` 浮点/转义黄金字节与预期 hex 在三后端 Debug/Release 锁定一致（§4.5 + T3）。
5. 文案统一为“8 个只读访问器 + 1 个释放函数（共 13 导出符号）”；失败身份字段固定 `""`（含哈希冲突）（§7.1/§7.2/§13）。
6. `release/` 交付与子模块同步在实施交付阶段经用户确认后按交付通道执行；设计器收到交付后开展阶段 R 联调验收。

## 14. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-28 | 初稿：基于 `design/19` v0.15 与引擎评审 v1.1 完成阶段 R 设计——严格 JSON/包校验/名称 Unicode 15.0.0/依赖图与共享校验模块、每 `UIContext` 包注册表与绑定表、可选稀疏映射表与原子投影、`LayoutParser` 作用域/源名别名/parts/槽集成、C ABI 结果句柄+诊断/所有权、Binding/DynamicApi/缺符号、SHA-256 规范化 `contentHash`、资源/深度上限、三后端测试/文档/release/示例计划；未实施源码/测试/文档（用户手册随后实施阶段更新），待独立文档检视与设计器/用户评审。 |
| v1.1 | 2026-12-28 | 吸收独立文档检视 4 项阻塞与 10 项非阻塞：①控制树遍历拆分为 `visitControl`（仅真实控制节点处理 children/tabs.page/槽）与 `scanStructure`（仅扫描数据子树槽字段，不把数据对象 `type`/`children`/`tabs`/`page` 当控件；TreeView `items[].children[]` 等正例）；②补 `propertyMap` 键白名单（`partFieldPathMatches`）；③叶/根 descriptor 显式禁止 `parts` 键、模板直接子 `id=="$root"` 检查无条件执行；④模板默认 parts 值定稿占位符先行（与 `LayoutValidator::validateEmbeddedPart` 一致），`parts` 键例外始终拒绝；并补非法内嵌定义回落、运行期 `max-nest-depth` 说明、边界/哈希/trim 用例、`design/API_Mapping_Table.md` 计划、pair 判重、RFC6901 根路径/空串语义、C ABI 异常边界、源码行号与枚举连续编号。 |
| v1.2 | 2026-12-28 | 吸收第二轮独立文档检视 4 项阻塞与 10 项非阻塞：①标准包 `include/exclude/propertyMap` 路径严格匹配 `PartTypeRegistry` 字段表、不接受 `rect`（`rect` 仅旧 validator 兼容特例）；②工具共享范围收敛为 `validateLeafPartValue`/基础谓词（tools 不调用 descriptor 校验，`propertyMap` 键白名单/严格路径/叶 descriptor `parts`/组件目标严格规则属核心标准包+设计器口径，tools 既有校验集保持不变）；③`tabs[*].page` 缺失允许（仅存在且非 object 拒绝）；④组件目标 part `id` 必须为合法 part token；并统一失败身份字段 `""`、内部 components 未知字段语义、`UIContext.h:153-154`、Binding 空指针字段列表、跨字段互斥先于占位符跳过、tools 依赖文件清单、节点计数含模板根、RFC6901 转义/异常边界/null handle/默认与别名实例 id 测试项、头部状态与 requirements/history 对齐。 |
| v1.3 | 2026-12-28 | 吸收第三轮独立文档检视通过后 5 项非阻塞：T8 样本路径改为 `layouts/cr_nested_component_parts.json`（取 `components` 对象）；精确源码区间（`parseLayout:63-220`、`LoadLayout:1938-2054`/`FromFile:2056-2067`、`max-nest-depth:95-101`、超深告警`:382-385`）；明确 tab 去 `page` 对象视图交 `scanStructure` 识别槽键、数据中 `tabs`/`page` 仅按普通数据递归；共享校验使用独立命名空间/类型与内部错误码到 C ABI 的确定性映射并明确内部测试头包含方式；异常分类收敛为文件系统→`IO`、严格 JSON `parse_error`→`JSON_SYNTAX`、其余已归类业务校验直接结果返回、未归类/`bad_alloc`→`INTERNAL`。 |
| v1.4 | 2026-12-28 | 吸收第四轮独立文档检视通过后 5 项非阻塞：统一共享校验类型名（`PartFieldInfo`/`PartTypeInfo`/`ValidationResult` 定义）；精确源码闭区间（`parseLayout:63-221`、`LoadLayoutFromFile:2056-2066`、`max-nest-depth:95-103`、`parseComponents:4749-4827`、`PartTypeRegistry.h:8-34`、`clear/reset:281-308`）；T9 非法 UTF-8 归 JSON 解析层 `JSON_SYNTAX`/谓词单测、JSON 可表达非法目标名归 `TARGET_NAME_INVALID`；统一 `m_components` 触点为 6 处解析判断替换 + `parseComponents` 保留登记/遮蔽告警；清理 T11 文案（状态不变、结果句柄独立可释放）。 |
| v1.5 | 2026-12-28 | 吸收第五轮独立文档检视通过后 3 项非阻塞：T4 非法 UTF-8 归类说明与谓词单测同步（原始非法 UTF-8 由严格 JSON 解析层 `JSON_SYNTAX` 拒绝）；§4.1/§4.6 明确顶层 JSON 非 object → `JSON_SYNTAX` 并在 T1 补数组/null/标量负例；清理 `history.md` 末尾多余空行；最终独立文档检视**通过（无问题）**。 |
| v1.6 | 2026-12-28 | 吸收设计器评审通过（无阻塞项）与用户确认实施：§13 八项确认定稿并统一 API 计数为“4 操作 + 8 只读访问器 + 1 释放函数（13 导出符号）”；吸收设计器非阻塞对齐：`validateLeafPartValue` 携带 descriptor/include/exclude/hostForwarded/legacy 上下文（tools 保持原行为）、组件实例节点 props 不误判为槽/结构+保留槽键边界正负例、`contentHash` 浮点/转义黄金字节跨三后端 Debug/Release 锁定、失败身份字段统一 `""`（含哈希冲突）。 |
| v1.7 | 2026-12-28 | 实施完成记录：按 v1.6 完成阶段 R 源码/测试/文档/示例/release 与设计器子模块交付；新增 §16 实施/验证记录（184/18/102、三后端 Debug/Release、tools 79/79、全量回归 125/0、release/子模块一致性）；§9.1 澄清旧 `parts` 运行期占位符先行对齐例外；独立代码检视第 1~6 轮整改记录与第 7 轮复核通过结果记录。 |
| v1.8 | 2026-12-30 | 引擎镜像同步设计器侧闭环状态：设计器项 closed（2026-12-29 阶段 R 联调验收通过：Debug/Release auto=2 1648/0、auto=3 REPORT-OK、main_layout strict PASS、release/ 重打包与文档同步；阶段 A/G 严格校验/上限对齐完成；独立代码检视两轮通过（无阻塞项）；独立文档检视首轮通过（无阻塞项）并整改 4 项非阻塞建议，同步 release/docs）；引擎项 closed；未改引擎源码/测试/发布产物。 |

## 15. 评审记录

- **设计器只读评审（2026-12-28）**：`Temp/CR20261228001_设计器评审意见.md` 结论 **通过（无阻塞项）**；确认设计 v1.5 与 `design/19` v0.15 阶段 R 需求及引擎源码/工具/接口现状一致；§13 八项确认（同 §13 表）；非阻塞对齐项按 §13 吸收；阶段 R 联调验收待引擎实施交付后开展。
- **用户确认（2026-12-28）**：确认按设计稿刷新并进入引擎实施（阶段 R），实施完成后走独立代码检视/文档检视、release 交付与设计器联调验收闭环。
- **独立文档检视**：设计 v1.0–v1.5 经多轮独立文档检视整改后最终通过（无问题）；v1.6 评审吸收修订另行独立文档复核。

## 16. 实施与验证记录（2026-12-28）

### 16.1 实施内容

- **新增核心源**：`src/UnicodeNameTable.h`（Unicode 15.0.0 名称类别表，791 区间/140,323 码点；`testing_scripts/gen_unicode_width_table.py` 生成 + `--check`）、`src/StrictJson.{h,cpp}`（严格 UTF-8/重复键/深度 64 + BOM + 原始字节/行号偏移）、`src/Sha256.{h,cpp}`、`src/ComponentHash.{h,cpp}`（`components` 规范化 JSON + 域前缀 SHA-256）、`src/ComponentValidation.{h,cpp}`（核心与 tools 共享叶 part/占位符校验 + 标准包严格校验）、`src/ComponentPackageStore.{h,cpp}`（每 `UIContext` 包/绑定表、身份/哈希/幂等/冲突、映射表原子增量、作用域解析）、`src/ComponentPackageAPI.{cpp,h 内部}`、`src/ComponentPackageKeys.h`。
- **核心改动**：`include/UICornerstoneAPI.h`（13 导出符号/枚举/结构/上限宏）、`include/UIContext.h` + `src/UIContext.cpp`（UI 线程 id + 包 store 生命周期）、`src/EmbeddedConfig.cpp`（pimpl 完整类型）、`include/LayoutParser.h` + `src/LayoutParser.cpp`（Resolver/作用域帧、6 处触点、布局内嵌 shadows/parts 规范身份、`parseComponents` 遮蔽告警、占位符先行对齐）、`src/UICornerstoneAPI.cpp`（LoadLayout 注入）、`CMakeLists.txt`（新源文件 + 新源 `/utf-8`）；未修改 `PropertyNames.h`、`docs/schema/declarative-ui.schema.json`、`docs/schema/part-types.json`。
- **Binding/DynamicApi**：`binding/include/UICornerstone.h`（结果结构/4 方法）、`binding/src/DynamicApi.{h,cpp}`（13 符号解析）、`binding/src/UICornerstone.cpp`（结果深拷贝深释放、缺符号诊断带缺失符号名、NULL handle 合成 INTERNAL）、`binding/samples/sample_component_packages.cpp`、`binding/CMakeLists.txt`。
- **tools**：`tools/CMakeLists.txt` 编译期复制共享 `ComponentValidation`/`UnicodeNameTable`；`tools/LayoutValidator.cpp` 仅对 `componentPart==true` 叶值委托 `validateLeafPartValue`，保留旧 descriptor/rect/propertyMap 行为；既有 79 项不变。
- **测试**：新增 `test/test_cr_component_package.cpp`（**184 断言**，含 T1~T12 严格校验/哈希/身份/幂等冲突/作用域隔离/parts 注入/结果句柄跨实例销毁/FromFile 大小上限/RFC 6901/字节行号等）、`test/test_cr_component_package_cabi.cpp`（**18 断言**，含 FromFile、访问器、NULL/越界、线程、子视口隔离）；扩展 `test/test_fromsource_cabi.cpp`、`test/test_release_binding_probe.cpp`（**102 断言**，含 13 符号缺符号逐项、缺符号名诊断、NULL handle、FromFile、结果复制）；`test/test_cr_embedded_v2.cpp` 兼容 `build/<backend>/test/Debug` 路径；`test/CMakeLists.txt` 注册与 MSVC `/utf-8` 守卫。
- **文档**：`docs/advanced/components.html` 5.9.9；`docs/appendix/capi.html` 8.13（完整声明/错误码表/生命周期/内存与文件示例）；`docs/appendix/binding.html` 11.9（完整签名/示例/错误处理）；`docs/advanced/cabi.html`、`docs/cpp-binding.html`、`docs/declarative-ui.html`、`docs/appendix/declarative-syntax.html` 入口/提示；`README.md` 功能/样例/测试清单；`design/API_Mapping_Table.md` CR 映射。
- **交付**：`build_scripts/make_release.bat D:\GitSpace\UIControls\release -y` 完成三后端 Release DLL + tools + 文档/头/示例打包；`release/` 经交付通道同步到 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`，296 文件 0 差异）。

### 16.2 验证结果

- **三后端 Debug/Release 专项**（SDL3/SFML/raylib）：`test_cr_component_package` 全部 **184/0**；`test_cr_component_package_cabi` 全部 **18/0**；`test_fromsource_cabi` 全部通过（Debug/Release × 三后端）。
- **Binding/Release 探针**：`test_release_binding_probe` SDL3 Debug **102/0**、SDL3 Release **102/0**（SFML/raylib 探针硬编码 sdl3 后端，不适用其目录）；`sample_component_packages auto=2 backend=sdl3` 通过。
- **既有相关回归**：`test_cr_embedded_v2` 30/0、`test_cr_component_parts` 13/0、`test_cr_nested_component_parts` 114/0、`test_cr_component_root_panel` 24/0、`test_cr_part_type_expansion` 27/0、`test_cr_component_instance_scale` 154/0 等通过。
- **全量回归**：SDL3 Debug `test_*.exe auto=5` **125 OK / 0 FAILED**（`Temp/regression_sdl3_debug.log`）。
- **tools**：Debug/Release 构建通过，ctest 均 **79/79**；`python -X utf8 testing_scripts/gen_unicode_width_table.py --check` 两表 OK。
- **检查**：`python testing_scripts/check_release_headers.py --submodule-root D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone` PASS（803）；release 关键产物 SHA-256：`UICornerstone.dll` `3188e7bd…`、`UIBackend_sdl3.dll` `79da6ad8…`、`UIBackend_sfml.dll` `af382179…`、`UIBackend_raylib.dll` `f9cd0672…`、`validate_layout.exe` `783e6ffc…`；全部新增/修改 `.h/.cpp` UTF-8 with BOM、文档 LF。

### 16.3 独立代码检视与状态

- **独立代码检视**：第 1 轮发现 3 项阻塞（非对象组件定义错误码、标准包 `hostForwarded` 泄漏、测试缺口）及非阻塞；整改后第 2 轮通过（无阻塞，若干非阻塞建议已吸收：校验顺序、字节/行号、哈希回退、缺符号诊断、占位符运行时对齐、文档/README/测试扩展）。第 3 轮发现文档附录示例 `\n` 被写为真实换行（阻塞）及非阻塞，已修复并同步 release/docs；第 4 轮发现 `README.md` 断言计数 177 过时（阻塞；当时实际 181）并建议补 SDL3 Release 矩阵与句柄销毁/文件超限用例，已全部整改（补充 3 项断言后最终 184）；第 5 轮发现 requirements 模板代码块误插入实施记录、设计文档 §15/§16 顺序颠倒与 history 尾部多余空行（1 阻塞 + 2 非阻塞），已全部整改；第 6 轮发现三处状态标题仍写第 5 轮、设计 v1.7 修订行遗漏第 5 轮整改与当前轮次状态、§15 前双空行（1 阻塞 + 2 非阻塞），已统一更新为第 7 轮复核中并清理空行；第 7 轮独立复核**通过（无阻塞）**。
- **状态**：设计器项 closed（2026-12-29 阶段 R 联调验收与阶段 A/G 严格校验/上限对齐完成，独立代码/文档检视通过；见设计器 Temp 清单）；引擎项 **closed**（2026-12-28 实施、三后端验证、release/子模块交付与独立代码检视闭环完成）。
