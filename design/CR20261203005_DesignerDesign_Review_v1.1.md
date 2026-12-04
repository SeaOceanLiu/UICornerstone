# CR20261203005 设计复核意见 v1.1：通用内嵌控件能力扩展设计

> 复核方：UICornerstone 引擎
> 复核日期：2026-12-03
> 复核对象：
> - `D:\GitSpace\CornerstoneDesigner\design\14_通用内嵌控件能力扩展设计.md`（v1.1）
> - `D:\GitSpace\CornerstoneDesigner\design\11_级构型JSON属性动态行设计.md`（v1.1）
> 前次意见：`design/CR20261203005_DesignerDesign_Review.md`（v1.0，B1~B5）
> 结论：**通过（可进入 M2 实施）**；以下为复核确认与实施注意（非阻塞）。

## 1. 复核结论

设计器 v1.1 已逐条响应 B1~B5 与 N1~N8，契约可落地。M2 可以按设计 14 §7 的顺序进入引擎实施；M1（CR20261203003/004）另行推进，不依赖 M2。

| 评审项 | v1.1 落点 | 复核 |
|---|---|---|
| B1 存储/生命周期 | §5.4 `UIContext::embeddedConfigs`（persist→config），`ControlImpl` 仅薄入口 | ✅ 可行；注意见 §3.1 |
| B2 handle/id 寻址 | §5.3 单 token 白名单；组件 id `instanceId__childId`；parser/runtime 两阶段 | ✅ 与引擎 GetPtr/FindControl 一致 |
| B3 apply 模式 | §5.4 仅 `after-create`；主题→宿主键→注册→create 后应用→recreate 回放 | ✅ 时序明确 |
| B4 优先级矩阵 | §5.4.1 hostForwarded → 内嵌（inner wins）；title-text → text；close-button 别名→内嵌；exclude 优先；主题不覆盖显式 | ✅ 覆盖完整 |
| B5 schema/持久化 | §5.2 元校验；§5.6.1 属性声明/strict 样例；引擎只回放不回写 | ✅ 职责清晰 |
| N1~N8 | §6.1 响应索引 | ✅ 全部有落点 |

设计 11 v1.1 已同步 `id/ownership/apply`、`handle/id` 二选一、fixture 显式 `include`、`ownership` 仅 host、caption 基线 79/79，两份契约一致。

## 2. 对 M2 实施的确认

- **存储**：`UIContext` 实例级注册表；`ControlImpl` 不引入 json 成员，仅提供委托入口（可在 `.cpp` 内实现，头文件前向声明 `json` 或通过 `UIContext` 接口，避免扩大公共头依赖）。
- **解析/应用**：`LayoutParser` 负责注解校验/注册；`UIContext` 负责应用与清理；宿主 `create()` 末尾触发回放。
- **寻址白名单**：首批 `title-label` / `close-button`（WinFrame）、`confirm-button` / `cancel-button`（Dialog/ConfirmPopup）；不接受点号。
- **优先级**：按 §5.4.1 冻结；`exclude` 优先于 `propertyMap`；主题晚于 embedded 时必须走显式值保留。
- **fixture 范围**：`title-label` 的 `caption` 由宿主 `title` 承担（exclude）；`close-button` 仅开放 `colors.background`，不开放 events/rect/visible/enabled。
- **兼容**：`caption-label` 现有 V1 契约不变；`colors.close-button` 别名保留，内嵌优先。

## 3. 实施注意（非阻塞，编码时落实）

1. **注册先于 create**：parser 必须在宿主 `create()` 之前注册 config；组件 `id` 配置在 layout finalize（id 前缀与注册完成后）应用一次，避免 host create 时 id 目标尚不可解析。
2. **防重入**：`applyEmbeddedConfigs` 应用期间设置 `applyingEmbedded`；应用触发的 `setRect/recreate` 不得递归全量回放（必要时延迟下一帧），设计 §5.4 已提出，实施时须测试。
3. **清理**：`DestroyControl`/`ControlImpl` 析构删除注册表条目；`UIContext` 析构清空；保活池/手工 detach 保留配置。注意析构顺序（context 可能先于控件销毁）——`ControlImpl` 析构仅在 `m_context` 有效且注册表存在时清理。
4. **主题与显式值**：`ApplyTheme` 晚于 LoadLayout 时，embedded 字段不得被主题覆盖；现有显式回放只覆盖白名单键，实施时需把 embedded 配置纳入“显式值”或主题后再回放一次；补 E2/E4 类测试。
5. **类型校验**：`GetPtr(handle)` 返回目标类型必须与 `x-embedded-control.schema` 一致；`FindControl` id 目标同理；不匹配诊断一次、不写入。
6. **strict 元校验**：`x-embedded-control` 字段（schema/handle/id/ownership/apply/include/exclude/propertyMap/lazy/owned/serializable）在 validator/parser 做最小校验；`handle`/`id` 必须且只能一个。
7. **性能**：无配置控件 find 未命中直接返回；注册表按 host 指针索引，控件销毁即清，避免泄漏。
8. **回归**：`caption-label` 现有 79/79、Slot 控件、WinFrame M1（CR003/004）全部保持；M2 测试建议 `test_cr_embedded_v2`。

## 4. 状态

- CR20261203005 设计器 v1.1：**引擎复核通过**；
- 引擎可在 M1 交付后启动 M2 实施（按设计 14 §7）；
- 本复核未修改引擎/设计器源码，未 commit/push。

## 5. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.1 复核 | 2026-12-03 | 复核 v1.1：B1~B5/N1~N8 全部落实；结论通过；补 M2 实施注意（注册时机、防重入、清理、主题显式值、类型校验、strict 元校验、性能、回归） |
