# CR20261220001 设计：C++ Binding `Control::SetPtr` 返回 `bool`（可观测失败）

> 状态：**已闭环（2026-12-21 引擎实施/自检通过，设计器侧代码检视与联调复验通过；设计器项/引擎项双方 closed）**
> CR：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261220001（设计器 closed / 引擎 closed）
> 类型：requirement（设计 21 阶段 1 生成胶水发现的 Binding 可观测性缺口；不阻塞阶段 1 检视/阶段 2 启动）
> 关联：`design/21_工程概念与事件回调源码分离及代码编辑器设计_引擎评审意见.md`、`design/21_工程概念与事件回调源码分离及代码编辑器设计_阶段1_代码检视意见.md`（§4.4）

## 1. 问题与现状

- C ABI `UICornerstone_SetPtr(instance, ctl, prop, value)` 返回 `int`（成功 1 / 失败 0）；`ControlImpl::setPtrProperty` 对 `"context-menu"`：`nullptr` 清绑定返回 1；非 `ContextMenu*` 返回 0；成功绑定返回 1。
- C++ Binding `Control::SetPtr(const char* prop, void* value)` 声明返回 `void`，`binding/src/Control.cpp:58-60` 丢弃了 `fnSetPtr` 返回值。设计 21 阶段 1 生成的 C++ `cs_apply_runtime_bindings` 无法像 C 路径那样观察 bench 根 `SetPtr("context-menu", menu)` 失败并返回 0。
- `Control::GetType()` 透传 `UICornerstone_GetControlType`；`ContextMenu` 构造设置 `ControlType::Popup`，`GetControlType` 对 Popup 返回 `"popup"`（普通 Popup 也是 `"popup"`），不能用于区分 ContextMenu。阶段 1 曾尝试 `GetType()=="context-menu"` 预检，导致合法工程返回 0 的 B1-R 回归并已移除。

## 2. 目标与非目标

**目标**

1. 让 C++ Binding `Control::SetPtr` 返回 `bool`：成功返回 `true`，无效控件/函数表缺失/C ABI 返回 0 返回 `false`；
2. 忽略返回值的既有调用方源码保持兼容（表达式语句/丢弃返回值继续编译）；不改 C ABI 导出/结构体/PropertyNames/schema；
3. 不改变 `GetControlType()`/`ControlType` 对 ContextMenu 的现有 `"popup"` 表达，避免破坏既有行为与测试；
4. 旧 DLL 缺 `SetPtr` 符号或无效控件安全返回 `false`（不崩溃/不抛出）；
5. 设计 21 阶段 1 生成胶水可在引擎交付后（另行设计器联调）检查 `root.SetPtr(...)` 返回值，失败返回 0；当前阶段 1 胶水防御继续可用，不要求立即改设计器。

**非目标**

- 不新增 ContextMenu 专用类型查询接口，不改变 `UICornerstone_GetControlType` 字符串（`"popup"`）契约；
- 不改变 `Control::SetPtr` 的 `const char* prop`/`void* value` 参数；
- 不新增 C ABI/Binding 函数、不改变 `SetPtr("context-menu", nullptr)` 清绑定语义、不改变引擎 `ControlImpl::setPtrProperty`；
- 不纳入阶段 2/3 其它监控/高亮需求。

## 3. 方案

### 3.1 推荐：Binding `Control::SetPtr` 返回 `bool`

- `binding/include/Control.h`：`bool SetPtr(const char* prop, void* value);`（仅返回类型由 `void` 变 `bool`）。
- `binding/src/Control.cpp`：
  - 先判 `IsValid()` 与 `UICornerstone::Dyn::API().fnSetPtr` 非空；任一不满足返回 `false`；
  - 否则 `return Dyn::API().fnSetPtr(m_state->instance, m_state->handle, prop, value) != 0;`。
- `binding/src/DynamicApi.cpp` 已解析 `SetPtr`，无需新增符号解析；若未来旧 DLL 无该导出，`fnSetPtr == nullptr` 时返回 `false`（旧 DLL 安全降级）。既有 `Control::SetPtr` 调用方忽略返回值无需修改（如 `docs/appendix/binding.html` 示例）。
- 兼容性说明：静态库 Binding 属于源码/重新编译集成，用户工程重编后生效；旧 prebuilt Binding 对象与 newly compiled header 混用不在支持范围（与既有 Binding 升级口径一致）。

### 3.2 不采用的替代方案

- **`Control::GetType()` 返回 `"context-menu"`**：需要拆分 `ControlType::Popup` 语义或给 ContextMenu 增加枚举，会改变既有公开查询结果/测试/文档，且不能覆盖其他 `SetPtr` 失败；不采用。
- **新增 `IsContextMenu()`/`GetContextMenu()` 查询**：仅解决类型预检，无法解决 `SetPtr` 失败可观测性；且多一个冗余 API；如未来确有类型查询需求另行 CR。
- **保持 `void` 并仅在生成胶水侧用 `GetPtr` 回读**：引擎 `getPtrProperty("context-menu")` 不返回绑定，无法回读；不采用。

## 4. 实施范围（评审通过后）

- `binding/include/Control.h`、`binding/src/Control.cpp`；
- `binding/src/UICornerstone.cpp` 若有同语义转发方法同步（当前仅 `Control::SetPtr`）；
- `release/binding/include/Control.h`、`release/binding/src/Control.cpp` 及发布同步（DLL 哈希不变；Binding 头/源更新）；
- `docs/appendix/binding.html` 属性写入说明注明 `SetPtr` 返回 `bool`、失败返回 `false`，忽略返回值兼容；`docs/appendix/capi.html` 不改；
- `binding/include/UICornerstoneAPI.h`/核心 `include/PropertyNames.h`/schema/validator 不变；
- `design/API_Mapping_Table.md` 核对 Binding 列（如已有 SetPtr 行则更新返回语义说明；无新 API 项不新增）。

## 5. 测试与验收计划

1. **Binding 探针**（扩展 `test/test_release_binding_probe.cpp` 或新增 `test/test_cr_binding_setptr.cpp`，注册 CMake）：
   - 有效控件 + `"context-menu"` + 有效 `ContextMenu` 句柄 → 返回 `true`，后续右键菜单可打开（已有 CR11005 路径）；
   - `"context-menu"` + `nullptr` → 返回 `true` 且清强/弱绑定；
   - `"context-menu"` + 非 ContextMenu 控件句柄 → 返回 `false`，既有绑定不被破坏；
   - 无效 `Control()`/已销毁句柄 → 返回 `false` 不崩溃；
   - 未知 prop → 返回 `false`；
   - 模拟旧 DLL 无 `fnSetPtr`（DynamicApi 清零）→ 返回 `false` 不崩溃；
   - 既有忽略返回值调用编译通过。
2. **设计器联调（后续）**：引擎交付后设计器在生成的 C++ `cs_apply_runtime_bindings` 中检查 `if (!root.SetPtr("context-menu", menu.Handle())) return 0;`，并保留根/菜单有效查找；补正常 bench 根以及模拟非法/失效目标的断言；C 路径保持检查函数表返回值。
3. **回归**：Binding 全量/Release binding 探针、Debug/Release 构建零警告、`test_cr_context_menu_id`/`test_cr_context_menu_*` 及全量既有测试；validator/schema/PropertyNames 无变化无需 strict 新夹具。
4. **用户手册**：`docs/appendix/binding.html` 更新 `Control::SetPtr` 返回 `bool` 与失败语义；`docs/12-controls-menu.html` 若描述 `SetPtr` 作为绑定方式处补充返回值说明（不改变用法示例）。

## 6. 风险与回滚

- 返回类型变更对“取函数指针/虚函数覆盖”等极端用法可能不兼容；Binding `Control` 非虚接口、无派生覆盖预期，正常调用忽略返回值兼容。
- 静态库 ABI/对象不兼容：由用户工程随 SDK 重新编译，与 Binding 发布方式一致。
- 若评审不接受返回类型变更，可回退为不实施并保持 CR open/拒绝；当前阶段 1 生成胶水防御与阶段 2 不受影响。

## 7. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-20 | 初稿（待评审，未实施）：分析 CR20261220001，建议 `Control::SetPtr` 返回 `bool` 透传 C ABI 返回值；不修改 `GetControlType`；补测试/文档计划 |
| v1.1 | 2026-12-21 | 记录设计器评审通过（`Temp/CR20261220001_设计器评审意见.md`）：同意 `SetPtr` 返回 `bool`、不改 `GetControlType`/C ABI；设计器后续联调注意既有工程旧 `sdk/binding` 头兼容；尚未实施，待用户/流程放行后引擎交付 |
| v1.2 | 2026-12-21 | 引擎实施/自检完成：`Control::SetPtr` 返回 `bool` 透传 C ABI 结果并处理无效控件/缺符号降级；同步 release/binding、文档与子模块镜像；`test_release_binding_probe` 23/23（Debug/Release）、全量 Debug 回归 113 OK/0 FAILED、`check_release_headers.py --submodule-root` PASS；引擎项 closed，设计器项 open 待联调 |
| v1.3 | 2026-12-21 | 设计器代码检视/联调复验通过并闭环：C++ 胶水 `cs_detail_set_ptr_checked` 新 bool 头返回值检查 + 旧 void 头兼容；新头真实探针 12/0、旧头探针 PASS、auto=2 Debug/Release 1223/0、clean C++ 工程 exit 0；同步本设计文档首部 CR 行并双方 closed |

## 8. 实施与自检记录（2026-12-21）

> 用户已指示启动 CR20261220001 代码实施与自检；设计器评审意见见 `Temp/CR20261220001_设计器评审意见.md`（通过）。本轮仅修改引擎绑定源码/测试/文档/发布副本并同步 `release/`，随后只读同步到设计器 `subModules/UICornerstone/`（LICENSE/README/.git 保留）；未修改设计器源码，未提交/推送。

### 8.1 实施落点

- `binding/include/Control.h`：`Control::SetPtr` 由 `void` 改为 `bool`（注释说明 CR20261220001 返回 C ABI 结果语义）。
- `binding/src/Control.cpp`：`SetPtr` 无效控件/`DynamicApi::fnSetPtr == nullptr`（旧 DLL 缺符号）返回 `false`；否则调用 `fnSetPtr` 并 `!= 0` 返回，透传成功/失败；其余方法不动。
- `test/test_release_binding_probe.cpp`：使用 `release/binding/include` 编译并扩展 8 项 SetPtr 断言（有效 context-menu 绑定 true、nullptr 清绑定 true、忽略返回值语句兼容、非 ContextMenu 控件 false、未知属性 false、无效 Control false、旧 DLL `fnSetPtr=null` false、恢复后 true），原 15 项保留；总计 **23/23**。
- 文档：`docs/appendix/binding.html`（11.5 API 表/说明/示例/CR20261220001 注记）、`docs/controls/contextmenu.html`（生命周期条目补充返回 bool）、`design/API_Mapping_Table.md`（Binding 列语义注记）、`README.md`（探针说明更新为 23/23）。
- 发布副本：`release/binding/include/Control.h`、`release/binding/src/Control.cpp`、`release/docs/appendix/binding.html`、`release/docs/controls/contextmenu.html` 与源码一致；`release/` 已 robocopy /MIR 同步到 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/`（README/LICENSE/.git 保留），`PropertyNames.h` 键集 787 一致。
- 未变：DLL `80cffe78a1b35aac0e2a80b7e7bacf059c31f41f4eb498ca19557aac51cf7fa5`、validator `5b0cbe7a…`、schema `0387cb5c…`、PropertyNames `dfdf356c…`；无 C ABI/PropertyNames/schema/validator 变更；无新引擎函数。

### 8.2 自检验证

- Debug 构建：`cmake --build build --config Debug` 成功（含 `UICornerstoneBinding` 与全部测试目标；存在 MSBuild MSB8028 项目共享中间目录提示，非 C/C++ 编译警告，无编译/链接错误；`test_release_binding_probe` 目标重新编译）。
- Release 构建：`cmake --build build --config Release --target test_release_binding_probe` 成功；Binding 与探针重新编译，无编译器警告/错误。
- Release Binding 探针：Debug `build/test/Debug/test_release_binding_probe.exe` 与 Release `build/test/Release/test_release_binding_probe.exe` 均 `pass=23 fail=0`，退出码 0（含 4 个新常量兼容、旧 DLL 缺符号安全）。
- 发布同步校验：`python testing_scripts/check_release_headers.py --submodule-root D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone` → 核心常量 787，全部 `[OK]`；release 与子模块 `Control.h`/`Control.cpp`/docs 哈希一致。
- 全量 Debug 回归：`bash testing_scripts/run_regression.sh`（输出 `Temp/cr20261220001_regression.log`）**113 OK / 0 FAILED**（含 `test_release_binding_probe.exe (pass=23 rc=0)`、`test_cr_context_menu_id`、`test_cr_contextmenu_*` 等全部通过；脚本结束 `=== done ===`）。
- 回归日志中的 `test_*.exe` 仅部分测试打印 PASS 计数；脚本按 rc/FAIL 判定 113 个可执行全部 ok。
- 既有契约回归：`test_cr_context_menu_id`/`test_cr_contextmenu_dispatch` 等已纳入全量回归；C ABI `SetPtr` 与 `GetControlType` 未改，无回归预期。

## 9. 设计器侧联调与闭环（2026-12-21）

- 设计器代码检视意见：`Temp/CR20261220001_引擎代码检视意见.md`（**通过，无阻塞项**）；设计器联调报告：`Temp/CR20261220001_设计器联调报告.md`。
- 设计器 `src/EventGlue.cpp`：C++ 生成胶水增加 `cs_detail_set_ptr_checked` 编译期兼容包装（匿名命名空间重载集：新 SDK 头 `bool SetPtr` 透传返回值，失败时 `cs_apply_runtime_bindings` 返回 0；既有工程旧 `sdk/binding/include/Control.h` 为 `void SetPtr` 时 SFINAE 回退保持编译兼容并保留 `Root()/FindControl()` 预检）；`cs_detail_set_ptr_checked` 已加入 EventGlue 与 CanvasPane 保留符号表；C 胶水保持原完整返回值检查。
- 设计器 `src/CanvasPane.cpp`：auto=2 新增 3 项断言（helper 保留名、C++ bench context-menu 目标重新生成、C++ 胶水含兼容包装与返回值检查/无旧注释），基线 1220 → **1223**。
- 设计器验证：Debug/Release 构建零警告（`build/sdl3/<Config>/sdk/binding/include/Control.h` 同步为 `e73ff27f…`）；真实引擎新头探针 `Temp/cr20261220001_probe.log` **12/0**（非 ContextMenu id → `SetPtr false`/胶水返回 0；真实 ContextMenu id → `true`/返回 1）；旧 void 头兼容探针 `Temp/cr20261220001_old_header_probe.log` `/W4 /WX` 零警告 + `C++ glue runtime probe PASS`；auto=2 Debug/Release 均 **1223/0**；含 bench context-menu 的 clean release-only C++ 工程 configure/build/run `--frames 30` exit 0。
- 引擎文档同步：本设计文档首部 CR 状态与状态行同步为双方 closed（修正此前首部 CR 行旧“引擎 open”文字）；`requirements/UICornerstone_配合修改清单_2026-12.md` 镜像设计器项/引擎项均 closed。设计器仓库源文件未由引擎修改；未提交/未推送。
- 归档门禁：设计器项与引擎项均 closed，CR20261220001 满足闭环/归档条件（2026-12 当前月清单保留）。
