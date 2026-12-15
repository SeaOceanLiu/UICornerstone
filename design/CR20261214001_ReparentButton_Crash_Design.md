# CR20261214001 设计：运行期 reparent 后同 id replacement Button 崩溃

> 类型：bug
> 状态：**设计通过；已实施并验证（C19 114/114、全量 107 OK、Release 已交付）**
> 基线：引擎 DLL `82eda6a0…`（CR20261213002 复检整改后）
> 关联：设计器交接 `Temp/引擎CR交接_2026-12-14.md`；CR13002 C19/N8c

## 1. 问题陈述

设计器侧报告：组件 A 根下移除旧 target，创建同 id 新 Button 后，replacement 单独调用 `setCaption` / `setColorProperty` 正常；经 NestedPartStore `flush → applyObject` 重放 caption + colors 时，在 `applyColors` 的 `target->setColorProperty()` 崩溃。要求修复 Button/Label caption 重建或状态写入生命周期，不在 NestedStore 层绕过。

## 2. 当前基线复现结果

在 `test_cr_nested_component_parts.cpp` 之外临时建立 N8c 探针（不改仓库），加载 `layouts/cr_nested_component_parts.json`，对 `b1__inst_A_1__btn1` 执行 replacement。覆盖 6 种顺序：

| 变体 | 顺序 | 结果 |
|---|---|---|
| `good_add_set` | destroy old → add → create → SetControlId（正确 Control* 句柄） | caption=`一号`，color=`#FF0000FF`，无崩溃 |
| `set_add_create` | destroy old → SetControlId → add → create | 同上 |
| `create_set_add` | destroy old → create（无 context）→ SetControlId → add | 同上 |
| `precaption_add_set` | replacement 先 setCaption 再 add/create/SetControlId | 同上 |
| `create_precaption_set_add` | create → setCaption → SetControlId → add | 同上 |
| `detach_only_add_set` | 仅 remove old（不销毁）→ add replacement → SetControlId | 同上 |

所有正确句柄变体在 Debug 下均完成 flush，caption 与 normal 颜色均被重放，**未复现崩溃**。

同时测试了错误句柄变体：把 `Button*` 直接 `reinterpret_cast<UIControlHandle>` 传给 `SetControlId`。该变体不崩溃，但 replacement 未获得嵌套 caption，颜色落到主题色 `#171718FF`，属于**静默写错目标**。

## 3. 分析结论（已评审确认）

1. `ControlImpl` 虚继承 `Control`，`Button*` 与 `Control*` 基地址存在偏移。CABI 句柄约定是 `Control*`（Button.cpp `getPtrProperty` 也有同样注释）；传 `Button*` 会产生错误 target 指针。
2. 当前 CR13002 复检整改已加入：
   - target attach/detach/destroy 的 `controlsById[targetId] == ctl` 指针校验；
   - attach 早于 SetId 时清除 `detached`；
   - 空 id/恢复改名的 `m_lastRegisteredId` 重索引。
   这些修复改变了 replacement 的事件/索引时序，N8c 的原始触发链在 6 种顺序下均未再出现。
3. 因此目前**没有证据表明仍存在持久的 Button/Label caption 生命周期缺陷**；原崩溃更可能由修复前的索引/时序或测试句柄使用方式触发。不能据此直接修改 Button/Label 生命周期。

## 4. 建议方案（方案 A 已评审通过）

### 方案 A（已评审通过）：回归固化，不 speculative 改 Button

- 将 C19/N8c 作为永久回归用例加入 `test_cr_nested_component_parts`，覆盖上表 6 种顺序；断言 caption、normal/hover/pressed/disabled 颜色、font、border 正确且无崩溃。
- 若当前基线通过：CR20261214001 按“已由 CR13002 复检整改消除触发链 + C19 回归固化”闭环；不改 Button/Label 代码。
- 请设计器用 `82eda6a0…` 重跑 `Temp/cr13002_visual` replacement 场景；若仍复现，请提供最小布局、replacement 创建方式、崩溃调用栈/ASAN 输出。

### 方案 B：仅在设计器仍复现时做生命周期修复

收到可复现 fixture + 调用栈后，按栈定位；候选区域仅作为排查方向，不预先改代码：

- `Button::setCaptionLabel` / `ensureCaptionLabel` 对旧 caption Label 的移除与状态同步；
- `ControlImpl::create` / `recreate` 与 `setContext` 的 0→1 通知时序；
- Button 四态 Actor / caption Label 在 reparent 后的状态引用；
- ThemeRuntime 显式状态是否持有被替换控件引用。

修复仍限定在 Button/Label/ControlImpl 生命周期，不修改 NestedPartStore 语义。

## 5. 自动化测试计划（已实施）

- `test_cr_nested_component_parts` 新增 C19 段：
  - same-id replacement（destroy + create）；
  - detach-only replacement（旧控件保留但移出树）；
  - create → SetId → attach / SetId → create → attach；
  - replacement 预置 caption 再重放；
  - caption + colors（normal/hover/pressed/disabled）+ font + border 全量读回；
  - 连续 flush 幂等、`nestedPartDebugSnapshot()` 无 detached 残留。
- 测试内使用 `static_cast<Control*>` 生成 CABI 句柄，并保留错误句柄的反例说明（不进入正式断言，避免固化未定义行为）。
- Debug/Release 专项 + 全量回归 + validator strict。

## 6. 用户手册/文档

- 若方案 A：在 `docs/advanced/components.html` 的运行期重放说明中补充“同 id replacement 已由 C19 回归覆盖”。
- 若方案 B：按实际修复补充 Button/Label 生命周期说明；不新增 CABI。
- CR 状态：设计器联调通过后再关闭；引擎不代改设计器状态。

## 7. 实施与验证（2026-12-14）

- `test_cr_nested_component_parts` 新增 C19 六种 replacement 顺序：destroy/detach、create/SetId/attach、预置 caption、仅 detach；每项断言 caption、normal/hover/pressed/disabled 颜色、font-size、border-visible、重复 flush、`detached=0`。
- Debug/Release **114/114**；全量回归 **107 OK / 0 FAILED**；Release DLL `02bbae36…`。
- 未修改 Button/Label 生命周期；设计器 `Comp_Part testing.csd` 崩溃为设计器色槽闭包悬垂，非 N8c。

## 8. 评审需要确认

1. 是否接受“当前基线不可复现 → 以 C19 回归固化闭环、不做 speculative Button 修改”的方案 A？
2. 设计器是否能提供 82eda6a0 基线上的 replacement 复现 fixture / 调用栈？
3. C19 是否按 6 种顺序全部固化，还是只保留设计器实际使用的顺序？
