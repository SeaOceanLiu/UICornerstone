# CR20270101001 设计：组件模板/控件缺 `rect` 回退路径访问冲突修复

> 状态：**设计 v1.7（2027-01-01；设计器评审通过（无阻塞；D1/D2/D3 接受）；第 1~6 轮独立文档检视通过（第 6 轮无问题）；2027-01-01 引擎完成实施/测试/文档/发布/子模块同步；第 1 轮代码检视通过（无阻塞，N1–N6 已整改）；第 2 轮文档/README 阻塞项已整改；第 3 轮全新独立只读代码检视通过（无问题）；设计器交付只读检视与集成复验通过（auto=2 1736/0、发布包重打包通过）；引擎项 closed（设计器项 closed 已集成复验通过））**
> 需求基线：设计器 `Temp/UICornerstone_配合修改清单_2027-01.md` → CR20270101001（2027-01-01）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2027-01.md` → CR20270101001
> 类型：bug（组件模板根/子控件缺少 `rect` 时 `LayoutParser` 访问不存在 JSON 键导致访问冲突/未定义行为；既有边界健壮性缺陷，非 CR20261230001~30004/31001 引入）
> 约束：不修改公开 API / C ABI / C++ Binding / JSON schema / `PropertyNames`（批次仍 805）/ 组件包格式；修改引擎仓库 `src/LayoutParser.cpp`、测试、用户手册与 README；设计器仓库严格只读（唯一写入仍仅发布交付同步通道）；未经明确指示不 `git add/commit/push`。

## 1. 背景与需求要点

### 1.1 设计器反馈与最小复现

- 设计器 `auto=2` 的 `d19 runtime` 测试加载 `selftest_d19_all.ccomp.json` 组件包，其中 `Leaf` 组件模板根 `panel` 与直接子 `button` 均未声明 `rect`（旧/外部组件定义）；测试在临时引擎实例 `runtime->LoadLayout(layoutDefault)`（两个 `Leaf` 实例）处间歇性崩溃：`0xC0000005`，栈落在 `UICornerstone_LoadLayout` 组件解析链路。新/旧引擎 DLL 均可复现（约 5~6 次中 1 次；多实例反复加载更高）；为模板根与子控件补上正数 `rect` 后 40 次循环零崩溃。
- 需求清单记录设计器所谓 `Debug` 运行使用的 `UICornerstone.dll` md5 为 `cef1629f1103ba507aa7b43dd38c1463`；按 `design/guidelines/history.md` 该 md5 为本批 **Release 交付 DLL**。这与下述根因一致：无 `NDEBUG` 的 Debug 构建缺键会确定性命中 `JSON_ASSERT`/`assert` 中止；Release 构建（`/DNDEBUG`）跳过断言后解引用无效迭代器，表现为偶发访问冲突 `0xC0000005`。
- 最小复现路径：创建引擎实例 → `LoadComponentPackageFromFile` 加载含无 `rect` `Leaf` 模板的包 → `LoadLayout` 两个 `Leaf` 实例；不涉及设计器状态。
- 设计器已将 `d19 runtime` 实际加载的夹具（`defLeaf`/`defCard`/`mkSimple`/`OldComp`）补齐合法 `rect` 规避，**不阻塞** CR20261230001~30004/31001 集成；只读核对 `CanvasPane.cpp` 显示导出包中未在 `d19 runtime` 实例化的 `SlotHost` 等模板节点仍有缺 `rect` 情况（当前测试不加载 `SlotHost`，不影响复现/规避）；本 CR 负责修复引擎健壮性并补回归测试。

### 1.2 CR 需求要点（CR20270101001）

1. 修复组件模板根或子控件缺少 `rect`、连同 legacy 回退路径的访问冲突；不改变公开 API/ABI/schema/PropertyNames；
2. 对无法解析的模板统一诊断并拒绝加载，或为缺省 `rect` 提供稳定默认值；若解析失败，`LoadLayout` 必须返回 0 而不是崩溃；
3. 补对应组件包/布局单测：缺 `rect` 模板根/子控件、重复实例化/多实例循环；覆盖默认与新/旧路径。

### 1.3 事实核对（引擎源码只读）

- `docs/schema/declarative-ui.schema.json` `$defs/rect`（`:2372-2396`，`x-required` 在 `:2394`）明确：**`rect` 可整体缺省（缺省全 0）；出现时 `x/y/w/h` 必填**；`common.required` 仅 `["type"]`（`:2367-2370`）。`tools/LayoutValidator` strict 对缺失 `rect` 的普通布局校验 PASS（已实测）；`src/ComponentValidation.cpp:611-628/916-948` 未要求模板节点必须带 `rect`。
- CR20261216001 设计（`design/CR20261216001_ComponentInstanceScale_Design.md` §4.4 `:129-133`、§5.2.1 `:265-270`、§5.2.2 `:272-281`、§6 T8 `:351-355`；非 Panel 模板根另见 §5.2.4 `:296-300`）明确：模板根缺少 `rect` / `w/h<=0` / 非法设计尺寸时保持旧行为回退（实例 `rect` 覆盖模板根、无派生缩放、不崩溃/不除零），非 Panel 模板根运行期容忍回退；`test/test_cr_component_instance_scale.cpp:1105-1153` T8（`:1112-1114`）已固化“模板根缺 `rect` 但实例有 `rect` → legacy 回退 scale 1”的兼容预期。
- 需求中提到的 `parseComponent` / `expandComponent` 为旧称；当前引擎对应链路为 `LayoutParser::extractComponentDesignSize()`（`:5423-5443`）/ `parseComponentExternalRect()`（`:5445-5557`）/ `instantiateComponent()`（`:5559`）。
- 仓库 nlohmann json 3.12.0（`subModules/json/CMakeLists.txt:7`）；`const operator[]` 在 `subModules/json/include/nlohmann/json.hpp:2168-2179` 中 `JSON_ASSERT(it != end)` 后返回 `it->second`，`JSON_ASSERT` 默认即 `assert`（`detail/macro_scope.hpp:203-205`）：Debug 命中断言；Release 未定义行为。

## 2. 现状与根因分析（只读源码核对）

| 位置 | 现状 | 问题 |
|---|---|---|
| `src/LayoutParser.cpp:451-614` `LayoutParser::parseControl()` | `type` 校验在 `:468-472`；按内建类型分派 `parseLabel/parseButton/...`；非内建走 `resolveComponentInScope()` → `instantiateComponent()` | 内建分派前不校验/补全 `rect`，直接索引 `j[PropertyNames::kJsonRect]` 的解析器在缺键时触发未定义行为 |
| `src/LayoutParser.cpp:620,730,777,881,1116,1244,1301,1596,1671,1768,1903,2077,2139,2440,2526,2644,2824,2927,3017,3351,3413,3575,3638` | **23 处**内建解析器直接写 `SRect rect = parseRect(j[PropertyNames::kJsonRect]);`，对应类型：label、animation、shape、list-view、tab-control、image、button（含 image-button 别名）、edit-box、combo-box、panel、status-bar、color-picker、win-frame、text-area、code-editor、check-box、progress-bar、slider、numeric-up-down、scroll-bar、popup、confirm-popup、dialog | `j` 为 `const nlohmann::json&`；nlohmann `const operator[]` 要求键存在（`JSON_ASSERT` 后解引用 `find` 结果）：**缺键在 Debug 触发断言中止，在 Release 为未定义行为/悬垂访问**，可表现为偶发访问冲突 `0xC0000005`；另有 3 处按钮子对象 `btn[rect]`（`:3601-3602`、`:3670-3671`、`:3681-3682`）与 `EmbeddedConfig.cpp` 均有 `contains/is_object` 保护，不是遗漏入口 |
| `src/LayoutParser.cpp:5423-5443` `extractComponentDesignSize()` | 安全检查 `expanded` 为对象、`type=="panel"`、`rect` 为对象且 `w/h` 有限正数；不满足返回 `false` | 该函数本身不崩溃，但只能判定“是否启用组件整体缩放”，不会阻止后续缺 `rect` 的 `expanded` 进入 `parseControl` |
| `src/LayoutParser.cpp:5668-5696` `instantiateComponent()` | `!useComponentScale` 时：`templateRootIsPanel` 记录一次 legacy 警告（`:5668-5688`，其中 `invalidd` 告警 `:5681-5687`）；若 `instanceJ` 有对象 `rect` 则覆盖 `expanded[rect]`（5690-5693）；随后 `parseControl(expanded, parent, index)`（5696） | ①模板根缺 `rect` + 实例有 `rect`：根被实例 `rect` 补上（旧回退路径本身正常）；②**模板子控件缺 `rect`**：`parseChildren`（4564-4579）递归 `parseControl(child)` → 例如 `parseButton` 直接索引缺失 `rect` → UB；③**模板根缺 `rect` + 实例也缺 `rect`**：`expanded` 仍无 `rect` → `parsePanel` 直接索引 → UB；④嵌套模板/全部内建类型同样经 `parseControl` 触发 |
| `src/LayoutParser.cpp:4564-4579` `parseChildren()` | 遍历 `children` 调 `parseControl(children[i], container.get(), i)` | 递归子控件缺 `rect` 同样进入上述直接索引；child 解析失败返回 `nullptr` 时按既有容错跳过 |
| `src/LayoutParser.cpp:4583-4633` `parseRect()` | 非对象：`logError("'rect' must be an object...")` 并返回默认 `SRect()`（全 0）；缺字段（x/y/w/h）：`logWarn("rect missing field(s)...")` 并补 0；百分比字符串：`stof(s.substr(...))`（4600-4605） | ①`parseRect` 本身对非对象/缺字段是容错的，但**上面 23 处把未定义索引结果传给它**，在进入函数前已 UB；②百分比解析 `stof` 无异常保护：`"bad%"`/溢出会抛 `std::invalid_argument`/`std::out_of_range`，是同一 `rect` 解析链的相邻健壮性风险（本次一并加固，合法输入行为不变） |
| `src/LayoutParser.cpp:2236,2253,2272` `parseMenuBar()`；`:3088` `parseSplitter()`；`:3146` `parseTreeView()`；`:3460-3462` `parseContextMenu()` | 这 4 类**已自行检查 `rect` 是否存在**（`parseMenuBar`/`parseContextMenu` 另查对象；`parseSplitter`/`parseTreeView` 仅 `contains`，非对象交给 `parseRect` 安全兜底），缺 `rect` 时保持各自既有默认策略（MenuBar 不调用 `setRect`；Splitter `{0,0,10,10}`；TreeView `{0,0,200,300}`；ContextMenu 构造函数默认 `{0,0,10,10}`） | 无 UB；修复时不得改变它们的缺省行为（避免连带改变既有默认几何） |
| `src/LayoutParser.cpp:431-449` `parseSlotControl()` | 槽控件入口在 `:437-442` 对所有槽根（含槽内组件实例类型）无条件补 `{x:0,y:0,w:0,h:0}`（若缺 `rect`） | 已避免缺键 UB；本次保持现状不改（槽内组件实例仍按既有行为收到补零 `rect`，可能触发 `parseComponentExternalRect` 的尺寸无效警告——属既有例外，不在本 CR 变更范围） |
| `src/LayoutParser.cpp:4834-4917` `parseComponents()` | 只把组件定义收进 `m_components`，校验 template/props/parts 为对象及 props 类型；不要求模板 `rect` | 组件定义可合法进入解析；问题在实例化展开后的控件解析 |
| `src/LayoutParser.cpp:451-464` `parseControl()` 深度/异常保护 | 深度上限、`DeferRecreate` 作用域；`j.contains(type)` 先判（`:468-472`） | 缺 `rect` 路径没有诊断，也不会有可恢复的失败 |
| `src/UICornerstoneAPI.cpp:1939-1983` `UICornerstone_LoadLayout()` | `parser.parseLayout(...)` 返回空指针时 `abortNestedPartBuild()` 并 `return 0`（`:1974-1978`，保留旧布局 L6b）；返回非空根时先 `releaseLayout()` 再挂到 bench（`:1981-1983`） | 根解析失败语义已是返回 0/保留旧布局；但缺 `rect` 的 UB 绕过失败路径导致崩溃 |
| `docs/schema/declarative-ui.schema.json:2372-2396` / `tools/LayoutValidator.cpp` / `src/ComponentValidation.cpp:611-628,916-948` | schema 允许整体缺省 `rect`（默认全 0）；validator strict 通过缺 `rect` 普通布局；标准组件包校验不要求模板节点带 `rect` | **契约事实**：缺 `rect` 不是 schema 非法输入；不能改为一律拒绝加载（会违反既有 schema/兼容承诺与 T8） |

**根因结论**：`LayoutParser::parseControl()` 在把控制节点交给 23 个内建解析器之前，没有保证 `rect` 键存在；这些解析器以 `const nlohmann::json&` 直接 `operator[]` 访问缺失键，Debug 触发断言中止、Release 构成未定义行为（悬垂/越界访问），在组件模板根/子控件缺少 `rect` 时被 legacy 回退路径暴露，表现为偶发 `0xC0000005`。同时 `parseRect` 的百分比字符串用 `stof` 未经异常/有限性处理，是同类输入健壮性风险。

## 3. 目标与非目标

### 3.1 目标

- 除 4 类自带默认的解析器（`menu-bar`/`context-menu`/`splitter`/`tree-view`）及已由 `parseSlotControl` 预填 `rect` 的槽根控件外，任何经 `LayoutParser::parseControl()` 解析的内建控件（含普通布局、组件模板展开后的根/子控件、嵌套组件、dialogs）在 `rect` 键缺失时不再产生 UB，按既有 JSON schema 契约稳定使用默认 `{x:0, y:0, w:0, h:0}`，并给出明确诊断（JSON 路径 + 类型）；正常带 `rect` 的布局路径零行为变化、零额外拷贝；
- 保留 CR20261216001 的 legacy 兼容：模板根缺 `rect` 且实例有 `rect` 时仍按实例 `rect` 覆盖根、缩放 1、不建立组件根元数据（T8 不变）；模板根缺 `rect` 且实例也缺 `rect` 时稳定得到零矩形根而非崩溃；模板子控件缺 `rect` 时得到零矩形子控件而非崩溃；
- 保留 4 类自带缺省策略（`menu-bar`/`context-menu`/`splitter`/`tree-view`）的既有默认几何/行为不变；
- 组件实例节点（`type` 为组件名）在 `parseControl()` 分派路径**不**被默认补 `rect`，以保持 CR20261216001 的实例缺 `rect` 语义（`R = D` 1:1，不报实例非法警告）；规则仅作用于内建控件节点（槽根控件由 `parseSlotControl` 原有补零行为另述，不改）；
- 非对象 `rect` 保持既有 `parseRect` 错误诊断 + 默认全 0；非法百分比字符串不再抛出未捕获异常，诊断后该字段默认 0（不改变合法百分比/数值语义）；
- 无法解析的根布局（无效 JSON、缺少 `type`、根控件解析返回空等）仍按 `UICornerstone_LoadLayout` 既有语义返回 0、保留旧布局且不崩溃；
- 测试覆盖缺 `rect` 根/子控件、组件包（`LoadComponentPackage` 内存与 `LoadComponentPackageFromFile` 文件路径）、layout 内嵌组件、重复加载/多实例循环、缺失/非对象/非法百分比 `rect`、特殊类型默认保持、失败返回 0；本机 SDL3 Debug 35/35 与全量回归 106 OK / 0 FAILED 通过，三后端 Release DLL 已重建并同步（核心解析器与后端无关）；
- 不修改公开 API/ABI/Binding/`PropertyNames`（批次仍 805）/JSON schema/组件包格式；不产生视觉变化，不重拍截图。

### 3.2 非目标

- 不强制 `rect` 必填（schema 明确允许整体缺省；不改 schema/validator/组件包校验策略）；
- 不修改组件实例整体缩放算法（CR20261216001 的 D/R/s_d、嵌套缩放、实例 `R=D` 回退等）；
- 不重构全部解析器为统一安全访问器（保持变更最小、集中；4 类自带默认的解析器不改）；
- 不修改 `parseSlotControl` 对槽根无条件补零的既有行为；
- 不处理非 `rect` 相关的其他组件模板语法缺陷（如非法 `type`/循环依赖已有校验与拒绝逻辑，沿用）；
- 不改设计器仓库任何文件；不执行 git 写操作。

## 4. 方案设计与关键决策

### 4.1 决策 D1：缺 `rect` 采用“稳定默认全 0”，不改为拒绝加载

- **依据**：`docs/schema/declarative-ui.schema.json` `$defs/rect` 明确 `rect` 可整体缺省（缺省全 0）；`LayoutValidator --strict` 对缺 `rect` 普通布局 PASS；CR20261216001 明确模板根缺 `rect` 走 legacy 回退并保持兼容；现有测试 T8 依赖该路径加载成功；设计器旧夹具/外部旧组件也可能缺少 `rect`。
- **选择**：除 4 类自带默认解析器与已预填槽根（见 §3.1/§4.2）外，统一提供确定性的默认 `{x:0,y:0,w:0,h:0}` 并输出诊断，保证不崩溃且保持 schema/兼容；不采用“缺 `rect` 即拒绝加载”，因为那会改变合法（按 schema）布局语义并破坏 legacy 组件兼容。需求中另一分支“LoadLayout 失败返回 0 而不是崩溃”针对无法解析的布局（无效 JSON、缺 `type`、解析返回空根等）保持既有 `return 0` 行为并在测试中验证。
- 若评审仍希望改为拒绝策略，需要同步修改 schema/validator（`$defs/rect` 语义）、CR16001 兼容承诺与现有 T8/旧组件预期，超出本 CR 约束，故建议保持 D1。

### 4.2 决策 D2：在 `parseControl()` 统一补全，限内建类型且排除 4 类自带默认解析器

- **位置**：仅 `LayoutParser::parseControl()` 入口（`src/LayoutParser.cpp:451`）；不改各 parseX 签名/实现；`parseControl` 定义形参名改为 `jIn`（头文件私有声明 `include/LayoutParser.h:124` 不变，无 API 变化），函数体内构造局部 `normalized` 仅当需要补全时拷贝。
- **伪代码**：
  ```cpp
  shared_ptr<Control> LayoutParser::parseControl(const json& jIn, Control* parent, int index) {
      // ... DepthGuard/DeferRecreate/pushJsonPath 与 type 校验保持现状 ...
      const string type = jIn[PropertyNames::kJsonType].get<string>();

      json normalized;
      const json* parseInput = &jIn;
      const bool isReservedBuiltin =
          ui_component_validation::isReservedControlType(type);   // 含 image-button 别名
      const bool hasOwnRectDefault =
          type == PropertyNames::kControlTypeMenuBar ||
          type == PropertyNames::kControlTypeContextMenu ||
          type == PropertyNames::kControlTypeSplitter ||
          type == PropertyNames::kControlTypeTreeView;
      if (isReservedBuiltin && !hasOwnRectDefault && jIn.is_object() &&
          !jIn.contains(PropertyNames::kJsonRect)) {
          normalized = jIn;
          normalized[PropertyNames::kJsonRect] = {
              { PropertyNames::kJsonX, 0 }, { PropertyNames::kJsonY, 0 },
              { PropertyNames::kJsonW, 0 }, { PropertyNames::kJsonH, 0 }
          };
          parseInput = &normalized;
          logWarn("control type \"" + type +
                  "\" missing 'rect', defaulting to {x:0, y:0, w:0, h:0}");
      }
      const json& j = *parseInput;   // 之后全函数沿用 j，所有内建分派/属性解析统一安全
      // ... 既有分派逻辑不变；component 分支因 isReservedBuiltin=false 保持原始 jIn 语义 ...
  }
  ```
- **实施提醒（设计器评审确认）**：补全条件必须包含 `jIn.is_object()`；`isReservedControlType(type)` 已覆盖 `image-button` 别名（`parseButton` 分派受益）；正常带 `rect` 路径不输出新增日志；`normalized` 补全后所有后续属性/子控件解析统一使用同一 `j`。
- **排除 4 类原因**：`parseMenuBar`/`parseSplitter`/`parseTreeView`/`parseContextMenu` 已用 `contains`/对象判定保护缺失键，并各自维护历史默认几何（见 §2 表）；统一补 0 会改变它们缺 `rect` 时的默认行为，故只对依赖 `j[rect]` 直接索引的 23 类内建解析器补全，并保留其原策略。
- **组件实例不补全**：`isReservedBuiltin=false` 时不进入补全分支，`instantiateComponent(res, j, ...)` 仍收到原始实例 JSON；实例缺 `rect` 时继续走 CR20261216001 的 `R = 模板根 D`（模板根有合法 D）/legacy 回退（模板根无 D），不产生错误的实例非法警告。
- **槽根既有例外**：`parseSlotControl()`（`src/LayoutParser.cpp:437-442`）在调用 `parseControl` 前已对槽根无条件补 `{0,0,0,0}`（包括槽内组件实例类型）；该行为为现状既有，本 CR 保持不改；槽内组件实例缺 `rect` 仍按既有路径处理/警告。
- **为何只改入口不改 23 处**：`parseControl` 是普通布局、`parseChildren`、组件模板展开（`instantiateComponent` → `parseControl(expanded)`）、slot 控件（`parseSlotControl`）的唯一内建分派入口；集中补全避免遗漏与重复日志；正常带 `rect` 路径仅多一次 `contains`/类型判断，无 JSON 拷贝开销。
- **诊断**：缺 `rect` 时 `logWarn`（带 `controls[i]` JSON 路径与控件类型；每次缺 `rect` 节点一条，不缓存/不静默），正常带 `rect` 无日志；`parseRect` 原有非对象/缺字段诊断保持不变。
- **空/缺字段边界**：`rect` 存在但非对象仍传给 `parseRect` → 既有 `logError("'rect' must be an object...")` + 全 0；`rect` 为 `{}`/缺字段仍走 `parseRect` 原有 `rect missing field(s)` 警告 + 对应缺省 0；缺 `rect` 键走 `parseControl` 新默认（不重复触发 4 条缺字段告警）。

### 4.3 决策 D3：`parseRect` 百分比字符串加固（相邻健壮性，不改变合法输入语义）

- 现状 `src/LayoutParser.cpp:4600-4605`：`pct = stof(s.substr(0, s.size()-1));` 无 try/catch/有限性检查；`"bad%"` 抛 `std::invalid_argument`，极大数抛 `std::out_of_range`，`"NaN%"` 得到 NaN。
- 改为同样捕获异常并拒绝非有限值，**保留现有 `stof` 的截断/前导空白语义**（与 `parseComponentExternalRect()` 的 `strtof` 全串校验不完全等价，本 CR 不改变该既有差异）：
  ```cpp
  if (s.size() > 1 && s.back() == '%') {
      try {
          const float val = std::stof(s.substr(0, s.size() - 1));
          if (std::isfinite(val)) { isPct = true; pct = val; return; }
      } catch (const std::exception&) { /* fallthrough diagnostic */ }
      logWarn("invalid rect percentage \"" + s + "\", defaulting to 0");
      return;
  }
  ```
- 仅增加异常捕获与 `std::isfinite` 拒绝（NaN/Inf → 诊断并默认 0），不改变合法百分比/数值/负值的既有行为。`LayoutParser.cpp` 已包含 `<cmath>`/`<exception>`（`:31,33`），不新增头文件依赖。

### 4.4 决策 D4：失败返回 0 语义保持不变

- `parseControl` 补全后不再因缺 `rect` 失败；无效 JSON、根节点缺 `type`、未知类型且非组件、深度超限等返回 `nullptr`；若顶层无有效根（单根失败或所有根均失败），`parseLayout` 返回 `nullptr`，`UICornerstone_LoadLayout` 调用 `abortNestedPartBuild()` 并 `return 0`（保留旧布局 L6b）。本 CR 不改变顶层多控件容错跳过策略（既有行为），但保证任何路径不崩溃。

## 5. 影响文件与兼容性

### 5.1 计划修改文件

| 文件 | 变更 |
|---|---|
| `src/LayoutParser.cpp` | `parseControl` 入口对内建类型缺 `rect` 补全默认 `{0,0,0,0}` + 诊断（排除 4 类自带默认）；`parseRect` 百分比字符串异常/有限性加固；不改公开签名 |
| `test/test_cr_component_template_missing_rect.cpp`（新） | 缺 `rect` 根/子控件、layout 内嵌组件、组件包内存/文件、重复实例化循环、特殊默认保持、非对象/非法百分比、失败返回 0 回归 |
| `test/CMakeLists.txt` | 将新测试加入 `UI_TEST_EXECUTABLES`（注册后各后端可编译；本机 SDL3 Debug 实测；沿用 auto=5 回归约定） |
| `layouts/cr_component_missing_rect.json`（新，文档可运行示例） | 含缺 `rect` 普通控件与内嵌无 `rect` 组件模板的合法示例布局；供文档引用与 `validate_layout --strict` 校验 |
| `docs/advanced/components.html`、`docs/appendix/declarative-syntax.html`、`docs/appendix/debugging.html` | 补缺 `rect` 默认全 0/legacy 回退/诊断与失败返回 0 说明；`debugging.html:65` 改为“缺 `rect` 默认全 0（零尺寸不可见），需显式声明 rect；rect 出现时 x/y/w/h 必填”；`components.html:225` 按实例有 `rect`/实例无 `rect`/子控件缺 `rect` 三种结果细化；注明 4 类历史默认类型例外 |
| `README.md` | 测试清单新增本 CR 测试与结果；功能/修复摘要补充（实施后） |
| `requirements/UICornerstone_配合修改清单_2027-01.md` | 设计器原镜像 + 引擎分析/设计/检视记录（本轮已追加；引擎项 open，设计器项保持 closed 不改） |
| `design/guidelines/history.md` | 实施/验证/检视后追加记录 |
| `release/` / 设计器 `subModules/UICornerstone` | 实施后三后端 Release 重建、headers 805 校验、按交付通道同步 |

- 不改：`include/PropertyNames.h`（仍 805）、公开 C ABI/Binding 头文件、`docs/schema/*`、`part-types*`、`ComponentValidation.cpp` 校验策略、`UICornerstoneAPI.cpp` 公开签名；无 API 变更故 `design/API_Mapping_Table.md`、`docs/appendix/capi.html`/`binding.html` 不需更新。

### 5.2 兼容性矩阵

| 场景 | 修复前 | 修复后 |
|---|---|---|
| 普通控件带合法 `rect` | 正常解析 | 完全不变（无拷贝/无警告） |
| 普通控件缺 `rect` 键（schema 允许，4 类自带默认除外） | Debug 断言中止/Release `operator[]` UB（偶发崩溃） | 诊断 + 默认 `{0,0,0,0}`，`LoadLayout` 成功返回 1 |
| 普通控件 `rect` 非对象/缺字段/非法百分比 | 非对象/缺字段已容错；非法百分比抛异常风险 | 保持既有容错/诊断；非法百分比不抛异常，字段默认 0 |
| 模板根缺 `rect` + 实例有 `rect` | 根由实例 `rect` 覆盖（旧回退正常）；子控件缺 `rect` 仍可能崩溃 | 根/子控件结果与 CR16001 旧回退一致（根=实例 rect、scale 1）；子控件缺 `rect` 稳定零矩形不崩溃（T8 保持） |
| 模板根缺 `rect` + 实例缺 `rect` | 根缺 `rect` 直接索引 UB/崩溃 | 根与子控件均稳定默认 `{0,0,0,0}`，legacy 警告不变，不崩溃 |
| 模板根有合法 D + 子控件缺 `rect` | 子控件缺 `rect` UB/崩溃 | 根整体缩放等 CR16001 行为不变，子控件零矩形；不崩溃 |
| `menu-bar`/`context-menu`/`splitter`/`tree-view` 缺 `rect` | 各自既有默认（不崩溃） | 完全不变（排除补全） |
| 组件实例节点缺 `rect`（非槽根） | `R=D`（模板根 D 合法）/legacy 回退 | 完全不变（不补实例 `rect`，无额外警告） |
| 槽根控件（含槽内组件实例）缺 `rect` | `parseSlotControl` 预填 `{0,0,0,0}`（既有行为） | 保持现状不改（槽内组件按既有路径可能产生无效尺寸警告） |
| 无效 JSON / 根缺 `type` / 无有效根 | 返回 0（保留旧布局）或部分失败 | 保持返回 0/旧布局语义，不崩溃 |
| 组件模板完全合法（设计器新夹具） | 正常加载 | 完全不变 |

- **性能**：正常布局路径仅增加一次 `contains(rect)` 与类型判断，缺 `rect` 才拷贝节点对象；不影响解析复杂度/渲染/运行时。
- **线程/实例**：`normalized` 为栈上局部对象，不引入全局状态；多实例/重复加载隔离不变。

## 6. 测试计划

### 6.1 自动化测试（新测试 `test/test_cr_component_template_missing_rect.cpp`，注册于 `UI_TEST_EXECUTABLES`；本机实测 SDL3 Debug 35/35，核心解析器与后端无关，三后端 Release DLL 由 `make_release` 重建同步）

- **T1 普通布局缺 `rect`**：顶层/嵌套 `panel`、`label`、`button` 等缺 `rect` 的布局 `LoadLayout == 1`；`FindControl` 成功；`getRect() == {0,0,0,0}`；父子关系/可见性正常；重复加载多次无崩溃。
- **T2 内嵌组件模板根/子控件缺 `rect` + 实例有 `rect`（legacy 回退）**：`components.Leaf` 模板根 `panel` 无 `rect`、子 `button` 无 `rect`；布局两个 `Leaf` 实例带正数实例 `rect`；`LoadLayout == 1`，根 `rect` = 实例 `rect`、`isComponentRoot()==false`、`getScaleXX/YY()==1`，子 `button` 零矩形；重复加载/替换布局 **15 轮**（原计划 120 轮按回归时长收敛，见实施记录）稳定。
- **T3 模板根缺 `rect` + 实例缺 `rect`**：`Leaf` 根/子均无 `rect`，布局实例也无 `rect`；`LoadLayout == 1`，根/子零矩形、无组件根元数据、无崩溃；重复 **15 轮**（同上收敛）。
- **T4 模板根合法 D + 子控件缺 `rect`**：模板根 `panel rect={0,0,200,80}`、实例 `rect={0,0,100,40}`；整体缩放/外部 `R` 与 CR16001 断言保持不变，缺 `rect` 子控件零矩形；无崩溃。
- **T5 标准组件包路径（C ABI）**：`UICornerstone_LoadComponentPackage` 加载含无 `rect` `Leaf` 模板的合法标准包，用 `UICornerstone_ComponentResult_GetStatus(handle)==1`、`UICornerstone_ComponentResult_GetIdempotent(handle)==0`、`UICornerstone_ComponentResult_GetBindingCount(handle)>0` 断言并调用 `UICornerstone_FreeComponentResult(handle)` 释放；随后 `LoadLayout` 两个 `Leaf` 实例循环 **15 轮**；再以临时文件（`create_directories(current_path()/Temp)` 后写入 `Temp/cr20270101001_pkg_tmp.json`，无论成功失败均删除清理）走 `UICornerstone_LoadComponentPackageFromFile` 复验 3 轮（同 id/version/contentHash 的第二次加载按幂等语义断言 `GetStatus()==1`、`GetIdempotent()==1`、`GetBindingCount()==0` 并释放结果句柄）；每轮断言 `LoadLayout == 1`、实例句柄有效。
- **T6 多实例/嵌套循环**：一个布局中包含 16 个缺 `rect` 模板实例 + 嵌套组件实例，重复加载/卸载 **3 轮**（累计 48+ 次实例化；原计划 20 轮按回归时长收敛）；全程无访问冲突，所有实例 id 可查。
- **T7 特殊类型默认保持**：`splitter` 缺 `rect` 仍为 `{0,0,10,10}`；`tree-view` 缺 `rect` 仍为 `{0,0,200,300}`；`context-menu` 缺 `rect` 加载成功且由既有 `create()+syncSize()` 按 items 同步为正尺寸（不崩溃，保持既有行为）；`menu-bar` 放入 `panel.children`（`parent!=nullptr`，避免顶层裸 MenuBar 返回 `nullptr` 的既有语义）验证 `LoadLayout == 1` 且菜单栏/面板可查（不改变其缺省行为）。
- **T8 畸形 `rect` 与失败语义**：`rect` 非对象（`"oops"`）`LoadLayout` 成功且默认零矩形（保留 `parseRect` 诊断）；`rect` 百分比非法/溢出/非有限（`"bad%"`/`"1e999%"`/`"NaN%"`）不抛异常、对应尺寸默认 0（覆盖 `isfinite` 拒绝分支）；根控件缺 `type`（仅无有效兄弟根的单根布局）或无效 JSON 时 `LoadLayout == 0`，且先前已加载布局的控件仍可 `FindControl`（旧布局保留），无崩溃。
- **T9 混合类型缺 `rect`**：布局中覆盖全部 23 类直接索引解析器（label、animation、shape、list-view、tab-control、image、button、edit-box、combo-box、panel、status-bar、color-picker、win-frame、text-area、code-editor、check-box、progress-bar、slider、numeric-up-down、scroll-bar、popup、confirm-popup、dialog）并含 `image-button` 别名；每类给出最小合法其他字段、均缺 `rect`，断言 `LoadLayout == 1`、可查且不崩溃；其中 22 类零矩形，`win-frame`（100x60）与 `numeric-up-down`（最小宽 38，38x0）按既有类最小尺寸语义归一化；`menu-bar`/`context-menu`/`splitter`/`tree-view` 不纳入零矩形断言。
- 断言以 `CHECK` 计数输出（实施完成后记录计数及 SDL3 Debug 结果）。**旧实现预期与证据口径**：新测试在旧 Debug DLL 上确定性命中 `JSON_ASSERT`/断言中止（nlohmann const `operator[]` 源码证据）；旧 Release DLL 设计器最小探针约 1/5 复现 `0xC0000005`、补 rect 后 40 循环零崩溃；本 CR 未在引擎侧重编旧构建，不宣称引擎旧构建实测。

### 6.2 既有回归

- `test_cr_component_instance_scale`（含 T8 模板根缺 `rect` legacy 回退、模板 D/缩放/嵌套）
- `test_cr_component_package`、`test_cr_component_package_cabi`、`test_release_binding_probe`
- `test_layout`、`test_layout_advanced`、`test_cr_layout_*`、`test_cr_embedded_v2`、`test_cr_slot_controls`
- tools `ctest` Debug/Release 84/84（schema/LayoutValidator 未改，现有正负例不回归；新增 `layouts/cr_component_missing_rect.json` 纳入 `layouts_strict` 通过）
- 全量 SDL3 Debug 回归：既有 105 项零回归 + 新增 1 项，共 **106 OK / 0 FAILED** 目标；实现后执行三后端 Release 构建/`make_release` 并同步 `release/` 与设计器子模块，headers 805 PASS。

### 6.3 文档/手册更新计划（含示例可运行性）

- 更新 `docs/advanced/components.html` §5.9.5.3（`:215-225`）补充：模板根/子控件缺 `rect` 默认 `{0,0,0,0}`（schema 契约），按“实例有 `rect` 根=实例 rect、实例无 `rect` 根=零矩形、子控件缺 `rect`=零矩形”三种结果说明；旧回退规则不变；非法百分比/非对象诊断不崩溃；`LoadLayout` 无法解析根布局返回 0 保留旧布局；注明 `splitter`/`tree-view`/`menu-bar`/`context-menu` 既有历史默认不属于全 0。
- 更新 `docs/appendix/declarative-syntax.html` 相应 `rect` 备注（可整体缺省默认全 0；出现时 x/y/w/h 必填；4 类历史默认例外）；
- 修正 `docs/appendix/debugging.html:65` 排障表：由“rect 必填”改为“缺 `rect` 默认全 0（零尺寸不可见），需显式声明 rect；`rect` 出现时 x/y/w/h 必填”；
- **可运行示例**：新增 `layouts/cr_component_missing_rect.json`（缺 `rect` 普通控件 + 内嵌 `Leaf` 模板缺 `rect` + 实例带/不带 `rect`），在文档中以该布局为最小示例引用；校验流程：新增布局后需重新配置 `cmake -S tools -B build/tools`（`tools/CMakeLists.txt:61` 使用配置期 `file(GLOB layouts/*.json)` 才会纳入 `layouts_strict`）并构建 tools，实际运行 `build/tools/Release/validate_layout.exe --strict --schema=docs/schema/declarative-ui.schema.json --property-names=build/tools/generated/PropertyNames.h layouts/cr_component_missing_rect.json`（Debug 路径对应 `build/tools/Debug/validate_layout.exe`；`--property-names` 指向 `generated/PropertyNames.h`）验证 PASS，同时纳入 tools `layouts_strict`；实施记录记录实际命令与输出；无 API/ABI 示例变化（不改 C ABI/Binding 手册）；无视觉变化，不重拍/新增截图；
- 更新 `README.md` 测试清单（新增测试名/最终计数）与本 CR 记录；实施/验证/独立检视记录写回本设计文档 §实施与验证记录、requirements 引擎镜像与 `design/guidelines/history.md`；发布同步后校验 `docs/`↔`release/docs/`、子模块一致性。

## 7. 验收标准

1. 设计器最小复现与 T1~T9 全部通过（本机 SDL3 Debug 35/35；核心解析器与后端无关，三后端 Release DLL 已重建并同步）；缺 `rect` 根/子控件不再崩溃，默认全 0 行为与 schema 契约一致；legacy 回退（T8）与 4 类特殊默认行为完全保持；
2. `LoadLayout` 对无效/无法解析根布局仍返回 0 并保留旧布局；非对象/非法百分比 `rect` 均诊断且不崩溃/不抛未捕获异常；
3. 全量 SDL3 Debug 回归 106 OK / 0 FAILED（既有 105 项 + 新增测试 1 项）、tools ctest Debug/Release 84/84、既有组件缩放入口回归通过；
4. 公开 API/ABI/Binding/`PropertyNames`（805）/JSON schema/组件包格式零变更；`check_release_headers.py --submodule-root` PASS 805；`release/` 与设计器 submodule 除边界保留文件外零差异；
5. 用户手册/README/设计文档/requirements/history 与新测试计数一致；`layouts/cr_component_missing_rect.json` strict PASS；实施后完成全新独立代码检视闭环后再收尾。

## 8. 风险与待确认事项

1. **D1 策略（设计器已接受，见 §11；保留为实施关注项）**：缺 `rect` 采用“schema 兼容的默认全 0 + 诊断”而非“拒绝加载返回 0”。依据：schema `$defs/rect` 明确可整体缺省默认全 0、validator strict PASS、CR20261216001 兼容承诺与 T8 预期；设计器评审已确认接受 D1（若未来改为拒绝需同步改 schema/validator/兼容承诺与既有测试）。
2. **4 类特殊类型默认不变（设计器已接受，见 §11；保留为实施关注项）**：`menu-bar`/`context-menu`/`splitter`/`tree-view` 缺 `rect` 保留既有默认；设计器评审已确认接受该 4 类特殊类型默认保持，不存在“这些类型也必须补零”的额外预期。
3. **预期旧行为**：除 4 类例外外，缺 `rect` 控件加载后为零尺寸，可能不可见/不可交互；这是 schema 默认全 0 的直接结果（与显式 `rect:{x:0,y:0,w:0,h:0}` 等价），文档需明确；不会自动生成正尺寸。
4. **测试稳定性**：旧 UB 在 Release 下可能偶发不复现；新测试断言结果正确性而非仅“不崩溃”，循环次数按回归时长控制在秒级；实施记录记录旧代码复现证据（设计器旧 Release 最小探针 + 旧 Debug nlohmann `JSON_ASSERT` 源码证据；未在引擎侧重编旧构建）与修复后通过情况。
5. **无 schema/PropertyNames/API 变更**：不触发批次计数/API 映射变更；仍按发布规范重建三后端与同步子模块。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2027-01-01 | 初稿：只读核对 `src/LayoutParser.cpp`（parseControl/parseRect/instantiateComponent/parseComponents）、`ComponentValidation.cpp`、schema `$defs/rect` 与设计器最小复现；定位 23 处直接索引缺失 `rect` 的 UB 根因与百分比 `stof` 相邻风险；确定统一默认全 0 策略、4 类特殊默认排除、组件实例语义保持、测试/文档/验收/风险计划；待独立文档检视与设计器/用户评审；未实施。 |
| v1.1 | 2027-01-01 | 吸收第 1 轮独立文档检视 12 项非阻塞建议：①区分 Debug（`JSON_ASSERT`/断言中止）与 Release（偶发 UB/`0xC0000005`，设计器使用 Release DLL `cef1629f…`）表现；②校正行号/交叉引用（schema `:2372-2396`、parseComponents `:4834-4917`、extractComponentDesignSize `:5423-5443`、parseControl type 检查 `:468-472`、CR16001 §4.4/§5.2.1/§5.2.2/§6 T8、4 类特殊 parse 措辞、23 类类型列全）；③D1/目标补 4 类例外与槽根 `parseSlotControl` 预填例外限定；④§5.2 补槽根组件实例既有例外；⑤D3 明确保留 `stof` 截断/空白语义、与 `parseComponentExternalRect` 的 `strtof` 全串校验不完全等价；⑥全量回归基线改为 106 OK / 0 FAILED（既有 105+新增 1）；⑦T7 明确 menu-bar 放 panel.children、context-menu 断言默认 `{0,0,10,10}`；⑧T2/T3/T5/T6 循环次数具体化，T5 明确 Temp 目录创建/清理与幂等语义，T8 明确单根无有效兄弟根，T9 覆盖 23 类 + image-button 别名；⑨§6.3 补可运行示例 `layouts/cr_component_missing_rect.json` 与 validator strict/ctest 校验；⑩debugging/components 手册修订措辞校正；⑪requirements 镜像与 history 追加设计/检视记录；⑫明确 API 映射/capi/binding 无 API 变更不需更新。待第 2 轮全新独立文档检视复核与设计器/用户评审；未实施。 |
| v1.2 | 2027-01-01 | 吸收第 2 轮独立文档检视 6 项非阻塞建议：①CR20261216001 §5.2.2 行号改 `:272-281`；②instantiateComponent legacy 警告区间改 `:5668-5688`（invalidd `:5681-5687`）；③parseControl 深度/异常保护 `:451-464`、parseChildren `:4564-4579`、UICornerstoneAPI `:1939-1983`（失败 `:1974-1978`/挂载 `:1981-1983`）；④§6.3 校验命令/重新配置 tools（`cmake -S tools -B build/tools`）与 `--property-names` 具体化；⑤§1.1 限定设计器补齐的是 d19 runtime 实际加载夹具，注明 `SlotHost` 等未实例化模板仍有缺 rect；⑥T5 统一 C ABI 结果字段（GetStatus/GetIdempotent/GetBindingCount/FreeComponentResult）与幂等断言。待第 3 轮全新独立文档检视复核与设计器/用户评审；未实施。 |
| v1.3 | 2027-01-01 | 吸收第 3 轮独立文档检视 1 项非阻塞记录文字一致性建议：requirements 镜像引擎记录 `设计文档` 版本表述由 `v1.0 初稿 → v1.1` 改为 `v1.0 初稿 → v1.3` 并同步镜像/设计文档/history 版本状态；其余内容无技术变更。待第 4 轮全新独立文档检视复核与设计器/用户评审；未实施。 |
| v1.4 | 2027-01-01 | 记录第 4 轮全新独立文档检视结论 **通过（无问题）** 并收尾文档状态；版本/镜像/history 同步为待设计器/用户评审；技术方案、测试计划与实施范围无变更；未实施。 |
| v1.5 | 2027-01-01 | 按设计器评审意见（`CornerstoneDesigner/Temp/CR20270101001_引擎设计评审意见.md`）修订：确认设计器评审 **通过（无阻塞；接受 D1/D2/D3 与 4 类特殊默认保持）**；补充设计器评审记录（§11）与实施提醒（`jIn.is_object()` 条件、`image-button` 别名覆盖、正常路径无新增日志）；技术方案/测试范围/不改 API 约定无变化；用户已指示复核后启动实施；待第 5 轮独立文档检视复核；未实施。 |
| v1.6 | 2027-01-01 | 吸收第 5 轮独立文档检视 1 项非阻塞建议：§8 风险第 1/2 条从“待确认”措辞更新为设计器已接受（见 §11）/实施关注项；§11 补记设计器同时确认 D4/失败语义；技术方案/测试/范围无变化；待第 6 轮全新独立文档检视复核与随后按用户指示实施；未实施。 |
| v1.7 | 2027-01-01 | 记录设计器交付只读代码检视通过（无阻塞项，`CornerstoneDesigner/Temp/CR20270101001_引擎代码检视意见.md`）与设计器集成复验通过（子模块同步后 Debug/Release auto=2 1736/0、auto=1/auto=3 通过、发布包 1736/0 重打包）；技术方案/测试/范围无变化；设计器项 closed、引擎项 closed，交付闭环完成。 |

## 10. 独立文档检视记录

- **第 1 轮独立文档检视（2027-01-01，全新只读会话，v1.0）**：结论 **通过（无阻塞）**；核验 23 处直接 `j[kJsonRect]` 索引与分支/类型覆盖、4 类自带默认解析器、schema `$defs/rect` 可缺省契约、CR20261216001 T8 兼容、LoadLayout 返回 0 语义、nlohmann 3.12 `JSON_ASSERT` 行为、`LayoutParser.cpp` 头文件包含与 requirements 镜像状态均准确；另提出 12 项非阻塞事实/措辞/测试/文档建议（Debug/Release 表现区分、行号与交叉引用校正、目标与 4 类例外限定、槽根既有例外、D3 与 `parseComponentExternalRect` 语义差异、回归基线 106、T7/T8/T9/T2/T3/T5/T6 可验证性细化、可运行示例与示例校验、debugging/components 手册措辞、requirements/history 记录同步、API 文档无变更范围），已在 v1.1 全部整改；待第 2 轮全新独立只读文档检视复核与设计器/用户评审；未实施。

- **第 2 轮独立文档检视（2027-01-01，全新只读会话，v1.1）**：结论 **通过（无阻塞）**；核验 12 项整改全部落实、源码/行号/镜像/history 一致；另提出 6 项非阻塞建议（CR16001 §5.2.2 `:272-281`、instantiateComponent 警告 `:5668-5688`、parseControl/parseChildren/UICornerstoneAPI 行号微调、§6.3 `cmake -S tools -B build/tools` 重配与校验命令、§1.1 限定设计器补齐夹具/`SlotHost` 未实例化、T5 统一 C ABI 结果字段与幂等断言），已在 v1.2 全部整改；待第 3 轮全新独立只读文档检视复核与设计器/用户评审；未实施。

- **第 3 轮独立文档检视（2027-01-01，全新只读会话，v1.2）**：结论 **通过（无阻塞）**；核验 6 项整改全部准确落实、设计文档/history/requirements 状态与设计器原文一致；仅 1 项非阻塞记录文字一致性建议（requirements 镜像引擎记录 `设计文档` 版本表述由 `v1.0 初稿 → v1.1` 改为 `v1.0 初稿 → v1.3`），已在 v1.3 修正；待第 4 轮全新独立文档检视复核与设计器/用户评审；未实施。
- **第 4 轮独立文档检视（2027-01-01，全新只读会话最终复核，v1.3）**：结论 **通过（无问题）**；核验 v1.3 版本一致性（设计文档/requirements 镜像/history）、设计器原文与状态归属（设计器 closed/引擎 open 保持）、未实施标记与关键源码引用均准确，无阻塞或非阻塞遗留问题；可提交设计器/用户评审。

- **第 5 轮独立文档检视（2027-01-01，全新只读会话，v1.5）**：结论 **通过（无阻塞）**；核验设计器评审意见/实施提醒/§11 落文、镜像保留设计器原文与状态归属、history 一致且无版本/实施误记；仅 1 项非阻塞措辞建议（§8 风险 1/2 仍以待确认口吻描述 D1/4 类特殊默认），已在 v1.6 更新为设计器已接受（见 §11）并补记设计器对 D4/失败语义确认；待第 6 轮全新独立文档检视复核与随后按用户指示实施；未实施。
- **第 6 轮独立文档检视（2027-01-01，全新只读会话最终复核，v1.6）**：结论 **通过（无问题）**；核验 §8/§11 修正、设计器评审落文与镜像保留设计器原文/状态归属、history 与未实施事实、总版本/修订/六轮记录一致；无阻塞或非阻塞遗留；可提交并按用户指示启动实施。

## 11. 设计器评审记录

- **设计器评审（2027-01-01，`CornerstoneDesigner/Temp/CR20270101001_引擎设计评审意见.md`）**：评审对象设计 v1.4；结论 **通过（无阻塞项）**；只读核对 23 处直接 `j[rect]` 索引、4 类自带默认解析器、槽根预填例外、schema `$defs/rect` 可缺省、CR20261216001 T8 兼容、`parseRect` 百分比 `stof` 风险与设计一致；**接受 D1/D2/D3 与 4 类特殊类型默认保持**；同时确认 **D4/失败语义**（无效 JSON/缺 `type`/空根布局 `LoadLayout` 返回 0 并保留旧布局，多控件既有容错语义不变）；测试计划 T1~T9、回归 106 OK/0、tools 84/84、`layouts/cr_component_missing_rect.json` strict 与文档更新计划充分；不改公开 API/ABI/Binding/schema/PropertyNames(805)/组件包格式。实施提醒：`parseControl` 入口保留 `jIn.is_object()` 检查，`image-button` 别名补全，正常路径无新增日志；实测旧 Debug/Release 失败性证据并记录。
- **设计器交付只读代码检视与集成复验（2027-01-01，`CornerstoneDesigner/Temp/CR20270101001_引擎代码检视意见.md`）**：结论 **通过（无阻塞项，无中/高风险问题）**；确认 `LayoutParser::parseControl()` 缺 rect 补全与 4 类排除/组件实例/槽根语义、`parseRect` 百分比异常与有限性加固与设计 v1.6 一致；测试 35/35、SDL3 Debug 全量 106 OK / 0 FAILED、tools ctest Debug/Release 84/84、示例 strict PASS、release/子模块 306 文件零差异、docs 199、schema 3、headers 805 PASS；设计器同步子模块后重建 Debug/Release 零警告，auto=2 均 **1736/0**、auto=1/auto=3 通过，`make_release` 重打包 release 包 auto=1/2/3 通过（exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`，日志 `Temp/final_pkg_auto2_86e7.log`），docs↔release/docs 0 差异。
- 状态：设计器评审及交付复检/集成复验通过（设计器项 closed 已集成复验通过）；引擎项 closed（实施/验证/发布/子模块同步、文档检视与代码检视闭环完成）。

## 实施与验证记录

- 按设计 v1.6（设计器评审通过；D1/D2/D3）完成源码修复：
  - `src/LayoutParser.cpp` `parseControl()`：定义形参改 `jIn`；对 `isReservedControlType(type)` 且非 4 类自带缺省解析器（menu-bar/context-menu/splitter/tree-view）的内建类型缺 `rect` 键时（`jIn.is_object()` 且 `!contains(rect)`）复制节点补 `{x:0,y:0,w:0,h:0}` 并 `logWarn("control type ... missing 'rect', defaulting to {x:0, y:0, w:0, h:0}")`；组件实例分派保持原始 `jIn` 语义；槽根 `parseSlotControl` 既有补零不改；`image-button` 别名经 `isReservedControlType` 覆盖；正常带 `rect` 路径仅增加一次 contains/类型判断、无拷贝无新增日志。
  - `parseRect()` 百分比字符串分支捕获 `std::exception` 并 `std::isfinite` 校验，非法/溢出/NaN/Inf 诊断 `invalid rect percentage "...", defaulting to 0` 并字段默认 0，合法 `stof` 截断/前导空白语义保持不变。
  - 未修改公开头文件/API/ABI/Binding/schema/PropertyNames（805）/组件包格式。
- 测试：新增 `test/test_cr_component_template_missing_rect.cpp`（加入 `UI_TEST_EXECUTABLES`），SDL3 Debug **35/35** 通过（用时约 7.3s；含 T8 新增 `"NaN%"` 非有限分支断言）：T1 普通布局缺 rect 默认全 0；T2 模板根/子缺 rect + 实例有 rect legacy 回退（15 轮重复加载）；T3 模板根/子缺 rect + 实例缺 rect 零矩形（15 轮）；T4 模板合法 D + 子缺 rect 保持 CR16001 整体缩放 0.5×；T5 C ABI `LoadComponentPackage` 首次/幂等（status=1，idempotent 0/1，bindingCount>0/0，FreeComponentResult）+ `LoadComponentPackageFromFile` 同包幂等 + 布局 15/3 轮；T6 16 实例 + 嵌套组件 3 轮；T7 splitter 缺省 10x10、tree-view 缺省 200x300、menu-bar 放 `panel.children`、context-menu 缺 rect 加载成功且由既有 `syncSize()` 同步为正尺寸（原 T7 设想构造默认 10x10 被既有 parseContextMenu `create+syncSize` 按 items 同步覆盖，属既有行为，测试按实际既有行为断言）；T8 非对象 rect 回退 0、非法/溢出/NaN 百分比回退 0 不抛异常、根缺 type/无效 JSON 返回 0 且旧布局保留；T9 覆盖全部 23 类内建解析器 + image-button 别名均加载成功，其中 22 类零矩形、`win-frame` 100x60 与 `numeric-up-down` 38x0 按既有类最小尺寸语义归一化。
  - 实施期测试参数说明：为控制全量回归时长（每测试受 90s 保护），设计 T2/T3/T5/T6 原定 120/120/120+20/20 轮在实现中收敛为 15/15/15+3/3 轮，仍覆盖旧 Debug 首次缺 rect 确定性断言与旧 Release 偶发 UB 复现路径（设计器旧 Release DLL `cef1629f…` 最小探针约 1/5 复现 `0xC0000005`、补 rect 后 40 循环零崩溃；旧 Debug 由 nlohmann 3.12 const `operator[]` `JSON_ASSERT` 缺键确定性断言中止，源码证据 `subModules/json/include/nlohmann/json.hpp:2168-2179`）；未新增/修改公开 API。
- 可运行示例：新增 `layouts/cr_component_missing_rect.json`（缺 rect 普通控件 + 内嵌 `Leaf` 模板缺 rect + 实例有/无 rect）；重配置 tools（`cmake -S tools -B build/tools`）后 `build/tools/Release/validate_layout.exe --strict --schema=docs/schema/declarative-ui.schema.json --property-names=build/tools/generated/PropertyNames.h layouts/cr_component_missing_rect.json` => `PASS`，已纳入 `layouts_strict`；tools ctest Debug/Release 均 **84/84**（Release 日志 `Temp/ctest_cr20270101001_release.log`，Debug 日志 `Temp/ctest_cr20270101001_debug.log`）。
- 文档：`docs/advanced/components.html`（5.9.5.3 缺 rect 诊断/三种组件结果/4 类历史默认例外/示例）、`docs/appendix/declarative-syntax.html`（rect 行说明）、`docs/appendix/debugging.html:65`（缺 rect 默认全 0 零尺寸不可见）、`README.md`（功能/测试清单）同步；无视觉变化，不重拍截图；无 API/ABI/schema 文档变更。
- 验证：SDL3 Debug 全量回归 `Temp/regression_sdl3_round2.log` **106 OK / 0 FAILED**（既有 105 + 新增 1；首次含既有 `test_release_binding_probe` CR29001 句柄地址复用偶发断言，单独连续 6 次复跑 154/154 通过，第二次全量回归 106 OK/0 FAILED；`Temp/regression_cr20270101001_progress.log`）；`make_release` 重建三后端 Release 并同步 `release/` 与设计器 `subModules/UICornerstone`：release/子模块 306 文件零差异、docs/release docs 199 文件零差异、docs/schema 与 release/tools/schema 一致、`check_release_headers.py --submodule-root` PASS 805；最终哈希 `UICornerstone.dll` `5dd800a173d4aeac6e97aa3c8ac86063`、UIBackend_sdl3 `421170339a39926056c3db97a3eec15d`、UIBackend_sfml `6d844662b95b036e33bec91708eb8ee3`、UIBackend_raylib `e902749ab5c90e784cb4c099d07569f2`。
- 独立代码检视第 1 轮（2027-01-01，全新独立只读会话）：**通过（无阻塞）**；提出 6 项非阻塞建议 N1–N6，已全部整改：N1 README 可用测试表补齐本测试行（SDL3 Debug 35/35）；N2 测试注释与设计 §6.1 实际轮次/T7/T9 例外同步；N3 T8 新增 `"NaN%"` 非有限分支断言（35/35）；N4 明确本机实测为 SDL3 Debug 35/35 + 三后端 Release DLL 重建同步，不宣称三后端 Debug/Release 测试实测；N5 明确未在引擎侧重编旧构建、采用 nlohmann `JSON_ASSERT` 源码证据 + 设计器旧 Release DLL 探针；N6 保存 tools ctest Debug/Release 84/84 日志（`Temp/ctest_cr20270101001_debug.log`/`Temp/ctest_cr20270101001_release.log`）；重跑 SDL3 Debug 全量回归 106 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）。
- 独立代码检视第 2 轮（2027-01-01，全新独立只读会话）：发现 **2 项阻塞**（B1 设计文档/requirements/history 未记录第 1 轮代码检视与整改、状态仍写待第 1 轮；B2 README 测试表被空行+合并行破坏）与 3 项非阻塞（T6 注释 20→3、§3.1 三后端实测旧表述、§6.1/§8 旧构建实测旧表述）；本轮已全部整改；已全部整改。
- 独立代码检视第 3 轮（2027-01-01，全新独立只读会话最终复核）：结论 **通过（无问题）**；核验 B1（设计/requirements/history 第 1/2 轮代码检视记录与状态）、B2（README 测试表）、3 项非阻塞（T6 注释、§3.1 环境口径、§6.1/§8 旧实现证据口径）均准确落实，源码/测试 35/35/ctest 84/84/全量回归 106 OK/发布同步 306+199+schema 3+headers 805 一致，无阻塞或非阻塞遗留。
- 状态：引擎项 closed（实施/验证/文档/发布/子模块同步与代码检视三轮闭环完成；设计器交付只读代码检视与集成复验通过，auto=2 1736/0、发布包重打包通过）；设计器项保持 closed 未改。
