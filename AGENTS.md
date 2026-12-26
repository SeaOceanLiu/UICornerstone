# AGENTS.md - UICornerstone

## 交互语言
始终使用中文进行交互。

## 文件夹访问范围铁律（2026-10-18 用户要求）

- **访问范围仅限两个项目目录**：`D:\GitSpace\UIControls` 与 `D:\GitSpace\CornerstoneDesigner`——不触碰其它任何路径（含系统目录、用户目录；临时文件用仓库内 `Temp/`）。
- `D:\GitSpace\CornerstoneDesigner` 中**除 `subModules/` 外，其它目录（含 Temp/、源代码、工程文件）严格只读**：禁止写入、修改、删除、重命名其中任何文件（读取不受限）。
- **唯一写入例外**：发布交付同步 `release/ → D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone`（robocopy /MIR 交付通道）。
- 设计器发现的问题与需求一律走**月度配合修改清单**（`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_<YYYY-MM>.md`，CR 编号 `CR<YYYYMMDD><NNN>`）→ 引擎分析/设计文档（待评审）→ 设计器 + 用户复核 → 实施 → 验证闭环；**禁止直接改动设计器项目**（详见下方 CR 协作规则）。

## Compulsory Reading Before Each Session

### [编码规范 →](design/guidelines/coding.md)
编码前思考、简洁优先、精准修改、目标驱动执行。**每次编码前必须通读。**

### [文件编码](design/guidelines/coding.md)
所有源代码文件（.h/.cpp）必须保存为 **UTF-8 with BOM** 编码格式。不要使用 UTF-8 without BOM 或其他编码。

### [临时文件](design/guidelines/coding.md)
测试临时文件与中间产物必须放入 **`Temp/`** 目录（`.gitignore` 已忽略，不会入库）。**禁止直接在项目根目录或源码目录下创建临时文件。**

### [设计规则 →](design/guidelines/design-rules.md)
位置数据存储规则、魔鬼数字规范。

### [设计文档规范 →](design/guidelines/design-docs.md)
架构决策原则、设计文档编写规范。

### [新增控件验收清单](design/guidelines/coding.md)
每次新增控件时，必须逐项完成以下工作：

1. 控件的声明式UI（JSON）、CABI接口、C++Binding API接口要经过初步测试。
2. 三个后端功能也要完成测试，避免各后端有功能性差异。
3. 控件的缩放功能要经过测试。
4. 确认所有属性字段要放到 PropertyNames.h。
5. 确认所有 JSON 字段要放到 PropertyNames.h。
6. 确认所有字面量都常量化，并酌情放到 PropertyNames.h。
7. 确认控件类型枚举和字符映射已添加。
8. 确认新增 CABI 能让用户从 C 接口创建和操作控件。
9. 确认 C++Binding API 封装了 CABI 接口。
10. 确认涉及的设计文档已刷新，与源码核对无误，并至少自检 2 遍。
11. 确认刷新了 README.md。
12. 确认刷新了用户手册的相关章节（包括但不限于：控件相关、声明式UI语法速查、属性速查表、CABI速查表、C++Binding速查表），并满足下方《用户手册控件截图要求》。
13. 确认 JSON Schema 已刷新并验证完成（`docs/schema/declarative-ui.schema.json` 同步新增/修改的属性，且 `tools/validate_layout --strict` 校验通过；构建：`cmake -S tools -B build/tools && cmake --build build/tools`）。（2026-08-21 设计审核通过，解除 2026-08-19 暂缓，见 design/JSON_Schema_Design.md）
14. 确认 `design/API_Mapping_Table.md` 已刷新，对照"补"列的缺口标注，逐条决策是否需要补充 CABI / C++Binding / 属性键，并优先实施高优先级项。

## 用户手册控件截图要求（2026-11-03 用户要求）

控件章节不能只有文字和 JSON 示例，必须让用户直接看到控件外观和属性修改效果：

1. **默认外观**：每个控件章节在介绍/创建示例附近至少提供一张控件默认外观截图；截图须来自实际引擎渲染，不得使用手绘或模拟图。
2. **属性变化对比**：视觉属性（背景/边框/文字色、字体、圆角、阴影、内边距、尺寸/布局、可见性等）和交互状态（normal/hover/pressed/disabled/selected 等）必须提供“修改前/修改后”或状态对比截图；无视觉变化的属性明确标注“无视觉变化”，不强行配图。
3. **命名与存放**：截图统一放在 `docs/assets/controls/`，文件名使用 `<控件>-<场景>.png`（如 `button-normal.png`、`button-states.png`、`editbox-content-padding.png`），并在正文使用有意义的 `alt` 文本。
4. **可复现**：截图必须由可复现的示例布局/探针生成（推荐使用主题预览或控件示例程序）；示例布局、主题 JSON 与生成说明同步保存在仓库内，属性/视觉变化后必须刷新对应截图。
5. **一致性**：同一控件的截图使用统一的窗口尺寸、背景、缩放和字体；对比图尽量使用相同尺寸与布局，只改变待说明属性。
6. **验收**：新增控件或修改控件视觉属性时，截图刷新与用户手册更新一并纳入验收；CABI/Binding/JSON 示例截图不得与当前实现不一致。

## 测试运行约定

- 带窗口的测试（如 `test_property_cabi` / `test_resourceprovider_cabi`）必须传入 `auto=<秒>` 自动关闭参数，否则帧循环会一直等待窗口关闭；统一用 **`auto=5`**（需要更多帧时用 `auto=10`）。
- **启动任何测试/探针程序必须加 shell `timeout` 时间保护**（如 `timeout 30 ./test_x.exe auto=5`）：程序异常/崩溃挂起时不浪费时间（2026-10-08 用户要求）。
- 测试须在 `build/test/Debug` 目录下运行（资源相对路径基于工作目录）。
- 全量回归：`bash testing_scripts/run_regression.sh`（已入库；相对脚本定位仓库根与 build/test/Debug，脚本已处理 auto/CWD），grep `FAILED`。

## Reference (Read as Needed)

| Topic | Document |
|-------|----------|
| 构建与测试 | [build.md](design/guidelines/build.md) |
| RGBA8888 像素格式（关键） | [pixel-format.md](design/guidelines/pixel-format.md) |
| 子模块依赖 | [dependencies.md](design/guidelines/dependencies.md) |
| Session 历史记录 | [history.md](design/guidelines/history.md) |
| 测试用例规范 | [testing.md](design/guidelines/testing.md) |
| C ABI 属性系统 | [CABI_Property_Design.md](design/CABI_Property_Design.md) |

## 配合修改清单（CR）协作规则（2026-11-01 起）

- **按月建档**：每月新需求单独成档 `UICornerstone_配合修改清单_<YYYY-MM>.md`（设计器 Temp），历史清单只读归档；引擎镜像到 `requirements/`。
- **CR 格式**：编号 `CR<YYYYMMDD><NNN>`（当日 001 起）；每条 CR 含类型（requirement/bug）、修订记录、验收、CR 状态。
- **状态归属**：设计器只能修改「设计器」项，引擎只能修改「引擎」项，**不得代改对方**；镜像清单中引擎仅维护「引擎」状态。
- **归档门禁**：仅当「设计器」「引擎」两项均为 `closed` 后，才可归档该 CR 相关文档。
- **交付物**：每个 CR 必须有对应的**分析 + 设计文档**（`design/CR..._Design.md`），并覆盖：自动化测试计划、用户手册更新计划（含示例可运行性）。
- **评审门禁**：分析/设计文档输出后，须等待设计器与用户评审通过，**方可开始实施**；未通过按评审意见修订，再次提交复核，直至通过。
- **实施闭环**：实施后刷新设计文档状态、用户手册与 schema、补自动化测试/探针，跑全量回归与发布同步；将镜像清单「引擎」项置 `closed`。

## 代码实施与文档设计后独立检视规则（2026-12-25 用户要求）

- 每次代码实施完成后，必须启动**独立的代码检视会话**对本次代码实施、同步更新的设计文档与用户手册进行只读检视（不复用实施会话上下文）。
- 如检视发现问题，修改完成后必须再次启动**新的独立会话**重新进行代码检视；持续按“问题修改 → 新独立会话检视”循环，直到独立检视无问题，方可视为实施完成。
- 检视范围包含但不限于：源码、测试、schema/构建脚本、发布产物、设计文档、用户手册页面/截图/导航与索引；检视结论须留存并同步设计文档/requirements/history；不得跳过或合并检视轮次。
- 每次完成文档设计（含 CR 分析/设计文档、需求/方案类文档及用户手册设计稿等文档产出或修订）后，也必须启动**独立的文档检视会话**对该文档本身进行只读检视（不复用撰写会话上下文），不得以后续代码实施检视替代。
- 文档检视发现问题时，修改完成后必须再次启动**新的独立文档检视会话**重新检视；持续按“问题修改 → 新独立检视会话”循环，直到独立检视无问题，方可视为文档设计完成/提交评审。
- 文档检视范围包含但不限于：需求与源码事实核实、根因与方案完整性/可行性、兼容与风险、自动化测试计划、用户手册更新计划（含示例可运行性）、文档格式/导航/索引/交叉引用；检视结论须留存并同步文档/requirements/history；不得跳过或合并检视轮次。

## 提交与推送规则

- 提交（commit）和推送（push）必须经过用户的明确指示，**未经同意不得自行 push**，也不得自行执行 git add/commit。
- 用户未明确要求时，代码修改仅限于工作区内的文件变更，不创建任何提交。
- **设计器仓库只读检视，不得 commit/push**：`D:\GitSpace\CornerstoneDesigner`（含其 `subModules/UICornerstone` 交付镜像仓库）**仅允许只读检视**；引擎会话**严禁**对其执行 `git add`/`commit`/`push` 或任何写操作——即使收到笼统的"提交/push"指示，范围也**仅限引擎仓库 `UIControls`**；设计器仓的提交与推送一律由设计器会话执行。

## Quick Links

- [开发指南索引](design/guidelines/README.md) — 全部规范文档目录
