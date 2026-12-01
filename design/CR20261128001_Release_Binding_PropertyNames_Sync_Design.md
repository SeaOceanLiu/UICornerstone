# CR20261128001 设计：release/binding PropertyNames.h 未同步 label-wrap 常量

> 状态：**v2 已实施并交付（2026-11-28）· 引擎 closed**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261128001（设计器 open / 引擎 open）
> 类型：bug（Release 交付物头文件同步）
> 评审：`CornerstoneDesigner/Temp/CR20261128001_CR20261128002_设计评审意见_2026-11-28.md`（v1 通过）
> 边界：本文档只做引擎/打包流程设计；**评审通过后方可实施**。设计器替换字面量由设计器会话完成。

## 1. 问题与根因

### 1.1 现象

- `release/binding/include/PropertyNames.h` 仍是 2026-11-25 版本；当前 `include/PropertyNames.h` 已更新。
- 实际缺少 **4 个** 常量（不止 CR 反馈的 2 个）：
  - `kLabelWrap`（CR20261127005）
  - `kLabelWrapMaxLines`（CR20261127005）
  - `kThemeCatTooltip`（CR20261127004）
  - `kTooltipThemeClass`（CR20261127004）
- `release/binding/include/UICornerstone.h` / `UICornerstoneAPI.h` 已更新；`release/tools/PropertyNames.h` 已是最新（771 个 `PROP_CONSTEXPR` 常量，validator 键集 672）。
- `subModules/UICornerstone/binding/include/PropertyNames.h` 随 `release/` 镜像，同样缺失。
- 设计器 CMake 使用 `subModules/UICornerstone/binding/include/PropertyNames.h`，编译期拿不到常量；本次接入用字符串字面量 `"label-wrap"` / `"label-wrap-max-lines"` 绕过。

### 1.2 根因

1. **Binding 的生成副本不是 Release 交付副本**：`binding/CMakeLists.txt` 每次构建只把
   `../include/PropertyNames.h` 复制到 `binding/build/include/PropertyNames.h`（构建产物）；
   `release/binding/include/PropertyNames.h` 是人工放入的交付副本，不参与构建同步。
2. **Release 打包没有一致性检查**：`release/` → `subModules/UICornerstone` 的镜像只做目录复制，
   没有比较 `PropertyNames.h` 的键集。
3. CR20261127004/005 交付时补充了 `UICornerstoneAPI.h`、binding 源文件与 docs，但漏掉
   `release/binding/include/PropertyNames.h`；现有回归测试都从 `include/PropertyNames.h` 编核心，
   不会检查 Release 副本。

### 1.3 证据

| 文件 | 常量数（`PROP_CONSTEXPR`） | 与 `include/PropertyNames.h` 差异 |
|---|---:|---|
| `include/PropertyNames.h` | 771 | 基准 |
| `build/tools/generated/PropertyNames.h` | 771 | 一致（构建产物） |
| `release/binding/include/PropertyNames.h` | 765 | 缺 4 个（CR28001 前） |
| `binding/build/include/PropertyNames.h` | 728 | 构建缓存旧副本（非交付物） |
| `release/tools/PropertyNames.h` | 771 | 一致 |

## 2. 目标与非目标

### 2.1 目标

1. `release/binding/include/PropertyNames.h` 与 `include/PropertyNames.h` 键集完全一致（当前 771 个常量）。
2. `subModules/UICornerstone/binding/include/PropertyNames.h` 随 Release 同步后一致。
3. 增加 **可自动执行的 Release 头文件一致性检查**，在打包/交付前发现缺失即失败。
4. 设计器可用 `PropertyNames::kLabelWrap` / `kLabelWrapMaxLines` 编译，移除字符串字面量。
5. 不新增运行时 API/schema/属性；不改控件行为。

### 2.2 非目标

- 不改变 `binding/CMakeLists` 的生成 include 机制（`binding/build/include` 仍是构建产物）。
- 不把 `PropertyNames.h` 变成运行时文件；它仍是编译期字符串常量头。
- 不要求 Release 包内 `build/tools/generated/PropertyNames.h` 与 `binding/include/PropertyNames.h` 字节级一致；
  只要求**常量键集**一致（允许注释/顺序差异）。
- 不把 Release 同步做成全自动 Git 提交；仍由引擎交付流程执行目录/文件同步。

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | 只手工复制 `include/PropertyNames.h` → `release/binding/include/` | 立即修复 | 下次新增常量仍可能漏；无防回归 | 作为补包步骤，不作为完整方案 |
| B | **复制 + 新增 `testing_scripts/check_release_headers.py` 键集检查** | 修复现状 + 可自动防回归；不侵入构建 | 需要把检查加入发布清单/脚本 | **推荐** |
| C | 让 `binding/CMakeLists` POST_BUILD 直接写 `release/binding/include` | 自动 | 构建写交付目录，违背“构建不污染 release”；独立 binding 构建路径不确定 | 不采用 |
| D | 用符号链接/生成文件替代 Release 副本 | 单一来源 | Windows 交付/子模块复制不友好；宿主解压后失效 | 不采用 |

**决策：B。**

## 4. 详细设计

### 4.1 立即补包

交付时执行：

```text
copy include/PropertyNames.h -> release/binding/include/PropertyNames.h
copy include/PropertyNames.h -> release/tools/PropertyNames.h
release/ -> subModules/UICornerstone（/MIR）
```

补包后 `release/binding/include/PropertyNames.h` 包含 4 个缺失常量；设计器替换字面量并重编译。

### 4.2 自动一致性检查

新增 `testing_scripts/check_release_headers.py`（Python 3，仓库内运行）：

```text
python testing_scripts/check_release_headers.py [--release-root release] [--submodule-root ...]
```

解析规则：

- 从 `include/PropertyNames.h` 解析 `PROP_CONSTEXPR const char* (k\w+)` 常量名集合，作为基准。
- 默认（引擎仓库内）比较：
  - `build/tools/generated/PropertyNames.h`（tools 构建产物；源码 `tools/` 不保存第二份头，未构建则 SKIP）
  - `release/binding/include/PropertyNames.h`
  - `release/tools/PropertyNames.h`
- 可选 `--submodule-root <path>`：追加比较
  - `<submodule>/binding/include/PropertyNames.h`
  - `<submodule>/tools/PropertyNames.h`
  - **不在脚本中硬编码设计器路径**；由发布/设计器会话传参。
- 发布清单要求在 `release/` → `subModules` 同步**之后**再跑一次 `--submodule-root`。
- 要求**键集相等**；报告 `missing` / `extra` / `count`。
- 退出码：0=一致；1=缺失/多余；2=文件缺失/解析失败。
- 可选 `--fix`：把基准复制到 `release/binding/include/`、`release/tools/`（不默认写子模块；子模块由发布同步脚本处理）。

检查接入点：

1. 发布清单（`design/guidelines/build.md` 或 Release 章节）在 `release/` → `subModules` 同步前执行。
2. 建议新增 `testing_scripts/release_pack_check.ps1`（或 shell）调用该脚本 + `validate_layout --strict`；本次可只加 Python 脚本，发布时手工调用。
3. 可选 CI：在 Release 构建 job 最后执行，失败阻止交付。

### 4.3 Binding 编译冒烟

新增一个最小 binding 编译探针（不链接核心运行库，仅编译）：

```cpp
#include "PropertyNames.h"
static const char* kProbe[] = {
    PropertyNames::kLabelWrap,
    PropertyNames::kLabelWrapMaxLines,
    PropertyNames::kThemeCatTooltip,
    PropertyNames::kTooltipThemeClass,
};
```

- 必须使用 **`release/binding/include`** 作为 include 路径（不能落到 `include/` 或 `binding/build/include`），否则测不到交付副本。
- 增加 `test/test_release_binding_probe.cpp` 或在发布检查脚本中编译该探针；4 个常量用 `static_assert`/数组引用，避免被优化掉。
- 不需要运行时行为测试。

### 4.4 不改变的内容

- `binding/CMakeLists.txt` 的 `CopyPropertyNames.cmake` 生成逻辑不变。
- `binding/build/include/PropertyNames.h` 仍是构建缓存；不作为交付依据。
- 运行时控件、schema、C ABI 均不变。

## 5. 兼容性与风险

| 风险 | 说明 | 处理 |
|---|---|---|
| 只补当前 4 个常量 | 下次新增仍可能漏 | 自动检查覆盖全键集 |
| 键集比较误报 | 注释/顺序/宏格式差异 | 只比较 `k\w+` 常量名集合，不比较字节 |
| 子模块未初始化/缺失 | 检查脚本 2 退出 | 发布清单要求先同步；脚本可 `--skip-submodule` |
| 设计器仍用字面量 | 不影响运行；只是常量缺失 | 补包后设计器替换并重编译 |
| `release/tools` 与 binding 不一致 | 本次两者都需最新 | 脚本同时检查两个路径 |

## 6. 测试计划

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 补包后键集比较 | `release/binding` 与 `include` 均为 771 常量，missing/extra=0 |
| T2 | 全路径比较 | `tools`/`release/tools`/`subModules` 均一致；报告 count |
| T3 | 模拟缺失 | 临时副本删 1 个常量，脚本 exit=1 并列出 missing |
| T4 | 模拟多余 | 临时副本加 1 个常量，脚本 exit=1 并列出 extra |
| T5 | Binding 编译探针 | 使用 `release/binding/include` 可引用 4 个新常量并编译通过 |
| T6 | 设计器接入 | 替换字面量为常量，`auto=2`/`auto=3` 自测通过（设计器侧） |
| T7 | 发布回归 | `validate_layout --strict` PASS；Release DLL/SHA 不变（仅头文件补包） |
| T8 | 同步后子模块检查 | `--submodule-root` 在 release→subModules 同步后通过 |

## 7. 文档与交付计划

1. `design/guidelines/build.md`：Release 打包步骤增加 `check_release_headers.py` 与 binding 头同步。
2. `README.md`：测试/发布检查清单增加该脚本。
3. `release/binding/include/PropertyNames.h`、`release/tools/PropertyNames.h`：补到当前版本。
4. `subModules/UICornerstone`：同步 `release/` 后由引擎镜像；设计器会话完成常量替换。
5. 不改 schema、PropertyNames 源、C ABI/Binding API；`validate_layout --strict` 仍须 PASS。
6. 交付记录：Release 头文件键数（771）、脚本结果、子模块同步验证。

## 8. 评审关注点

1. 是否接受“补包 + Python 键集检查”作为完整方案（推荐 B），而不是只手工复制。
2. 检查脚本是否要求同时覆盖 `release/tools/PropertyNames.h` 与 `release/binding/include/PropertyNames.h`？
3. `--fix` 是否允许写 `release/`？建议允许写 release、不写子模块；子模块由发布镜像统一处理。
4. 是否需要在 Release 构建 job 中强制运行检查，还是仅发布清单手工执行？
5. `binding/build/include/PropertyNames.h` 是构建缓存，是否需要在文档中明确“不可作为交付依据”？

## 9. 实施与验证

- 补包：`include/PropertyNames.h` → `release/binding/include/PropertyNames.h`、`release/tools/PropertyNames.h`；当前 771 个常量（validator 键集 672）。
- 新增 `testing_scripts/check_release_headers.py`：默认检查 `build/tools/generated` / `release/binding` / `release/tools`；`--submodule-root` 可选；`--fix` 只写 release。
- 新增 `test/test_release_binding_probe`：CMake 目标优先 include `release/binding/include`，引用 4 个新常量并通过。
- 验证：`check_release_headers.py --submodule-root ...` 全 PASS；`test_release_binding_probe` 三后端通过；`validate_layout --strict` PASS；Release 头文件键数 771。
- 交付：Release DLL SHA256 `2a663a40f1464af12b3e2cfab7734d450d4872e27c3b64dbc19ea9ff7fb576f7`；已同步 `release/` 与 `subModules/UICornerstone`。

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-28 | 初版：补包 + `check_release_headers.py` 键集检查；发现实际缺 4 个常量；测试 T1~T7；文档/交付计划 |
| v2 | 2026-11-28 | 评审通过：默认检查 include/tools/release；subModules 用 `--submodule-root` 可选且同步后复查；编译探针固定 release/binding/include；补 T8 |
| v2 实施 | 2026-11-28 | 补包 771 常量；检查脚本默认/子模块 PASS；Release 探针三后端通过；Release 交付 |
