# 2026-12-14 引擎 CR 设计评审包（待评审）

> 状态：**14001~14004 均已实施并验证；14003/14004 待设计器联调**
> 基线：引擎 DLL `121fec92c91d85c1ee4c93c751581d601e48f2ec2df0f279aa854ce8a8f66fb0`
> 交接来源：设计器 `Temp/引擎CR交接_2026-12-14.md`
> CR 正本：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md`；引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md`

## 设计文档

| CR | 类型 | 设计文档 | 当前状态 | 建议 |
|---|---|---|---|---|
| CR20261214001 | bug | [CR20261214001_ReparentButton_Crash_Design.md](CR20261214001_ReparentButton_Crash_Design.md) | 设计通过，已实现并验证（C19 114/114、全量 107 OK） | 方案 A：C19 六顺序回归固化 |
| CR20261214002 | requirement | [CR20261214002_BoxShadow_Part_Design.md](CR20261214002_BoxShadow_Part_Design.md) | 设计通过，已实现并验证（box-shadow 14/14、validator 35/35、全量 107 OK） | `applyObject` box-shadow 对象 + 逐字段 include/exclude |
| CR20261214003 | requirement | [CR20261214003_RootPanel_Part_Design.md](CR20261214003_RootPanel_Part_Design.md) | 联合复审通过；已实施并验证（root/panel 24/24、全量 108 OK） | `$root` + `schema=panel`；validator/parser/嵌套路径同步 |
| CR20261214004 | requirement | [CR20261214004_PartTypeRegistry_Design.md](CR20261214004_PartTypeRegistry_Design.md) | 联合复审通过；已实施并验证（注册表 + 外部化、validator 43/43） | 叶 part 类型/字段共享注册表；与 14003 联合评审 |

## 已确认决策（2026-12-14）

- CR14003 首版目标类型限定 `panel`/`label`/`button`；模板根仅 `panel`；Dialog/Popup/WinFrame 根暂不支持。
- 叶 part 类型扩展单独立 CR（“叶 part 类型注册表”），引擎与 validator 共用类型/字段白名单；不并入 CR14003。
- 首版限制必须随 CR14003 刷新进用户手册、README、schema 说明。

## 建议评审顺序

1. **CR20261214001**：已评审通过方案 A；若后续复现，再提供最小布局/replacement 顺序/调用栈。
2. **CR20261214002**：已评审通过字段映射与逐字段 include/exclude；已实施。
3. **CR20261214003**：确认 `$root` token、首版目标类型仅 `panel`/`label`/`button`（Dialog/Popup/WinFrame 根暂不支持）、根 targetId 使用实例实际 id、路径 `encodeComponentPathSegment('P', partName)`（`P<len>:<partName>;`）；用户手册必须显式列出这些限制。
4. **CR20261214004**：叶 part 类型注册表设计待评审；与 CR14003 联合评审后实施。

## 实施状态与后续

- 14001/14002：设计通过并完成实施；设计器代码检视/复验通过，双方 closed。
- 14003/14004：已按设计器联合评审 P1/P2 修订设计文档（2026-12-15），待联合复审后实施；14003 首版使用初始类型表，14004 做外部化/扩展机制。

每项完成后：

- 刷新设计文档状态、用户手册/schema/README；
- 补自动化测试/探针；
- Debug/Release + 全量回归 + `validate_layout --strict`；
- 同步 `release/` → 设计器 `subModules/UICornerstone/`（仅该交付通道）；
- 引擎侧 CR 状态置 closed，设计器侧由其自行维护。

## 开放问题汇总

1. CR14003：`$root`、首版字段白名单（colors/border-visible/box-shadow）、根 targetId=实例实际 id、`encodeComponentPathSegment('P', partName)` 路径是否确认？
2. CR14004：表路径/格式、引擎生成头 + validator/设计器读 JSON、测试类型选择是否确认？
3. CR14003 + CR14004 是否联合评审后实施？
