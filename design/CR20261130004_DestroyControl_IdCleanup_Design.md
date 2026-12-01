# CR20261130004 设计：DestroyControl 未清理 controlsById，地址复用后 GetControlId 返回旧 id

> 状态：**v5 定稿：复核通过并实施（2026-12-01）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261130004（设计器 closed 规避 / 引擎 open）
> 类型：bug（实例 id 映射残留）
> 关联：CR20261126001（ownsControl/句柄归属）、P0-50（摘除保活池）、P0-87（id 注册）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

`UICornerstone_DestroyControl`（`src/UICornerstoneAPI.cpp:3199`）只做：

```cpp
detachPoolTake(instance, ctl);          // 保活池解除持有
parent->removeControl(sp) / bench->removeControl(sp);
```

**没有清理 `instance->controlsById` 中指向该句柄的条目**。而 `UICornerstone_GetControlId`（`:3185`）按“遍历 map，`pair.second == ctl` 先命中先返回”查询。

当新控件复用了刚销毁控件的同一堆地址（频繁 NewProject/放置控件场景常见）时：

1. map 中残留旧条目 `{"btn_1", 旧地址}`；
2. 新控件 `btn_40` 注册后 map 同时有 `{"btn_40", 新地址}` 与旧条目，且两者 key 不同、value 相同；
3. `GetControlId(newCtl)` 遍历先命中残留条目 → 返回 `btn_1`；`GetString("id")` 仍为空（控件自身 jsonId 未设置），表现为“新控件 id 丢失/串号”。

设计器已临时规避（销毁前 `SetControlId(ctl, "")` 清空条目，`auto=2` 5 次 541/0），但根因仍在，影响宿主按 id 映射（含 Tooltip Provider 的控件 id 匹配）。

## 2. 目标与非目标

**目标**

1. `DestroyControl` 删除 `controlsById` 中所有 `second == ctl` 的条目（无论 key 是否与当前 id 一致）；
2. 销毁后 `GetControlId(旧句柄)` 返回空串（入口用无断言 `ownsControl` 判定失效，不触发 Debug 断言）；
3. 新控件即使复用同一地址，`GetControlId/GetString("id")` 返回自身 id；
4. 连续 create/destroy 1000 次无残留、无串号；三后端一致；
5. 不改变 `RemoveChild` 语义（摘除保活，id 仍有效，可再 attach）。

**非目标**

- 不改变 `SetControlId` 的既有行为（已会删除旧 key）；
- 不改变实例销毁时的全量清理（`DestroyInstance` 已 clear）；
- 不新增 ABI/JSON/属性；
- 不处理“宿主自行保存句柄后地址复用”的未定义行为（句柄生命周期契约不变）。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. DestroyControl 内按句柄删除全部条目 | 根因修复，最小改动 | **采用** |
| B. 依赖设计器销毁前 `SetControlId("")` | 规避非修复；宿主仍会踩 | 不采用（可作为兼容期过渡） |
| C. GetControlId 反向校验控件自身 id | 掩盖残留；旧 id 仍可能被其它路径读到 | 不采用 |

## 4. 详细设计

### 4.1 DestroyControl 清理

```cpp
void UICornerstone_DestroyControl(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return;
    Control* ctlV = static_cast<Control*>(ctl);
    if (!instance->ownsControl(ctlV)) return;   // 评审 B3：无断言；无效/重复句柄安全 no-op
    auto* ctrl = dynamic_cast<ControlImpl*>(ctlV);
    if (!ctrl) return;
    try {
        auto sp = ctrl->shared_from_this();   // 评审 N1：成功后清理
        detachPoolTake(instance, ctl);
        Control* parent = ctrl->getParent();
        if (parent && parent != instance->bench) parent->removeControl(sp);
        else instance->bench->removeControl(sp);
        sp.reset();                           // 无外部持有时触发实际销毁（含子树）
        // CR20261130004/B1：剪除所有不再归属实例的失效句柄（含被销毁子树）
        for (auto it = instance->controlsById.begin(); it != instance->controlsById.end();) {
            if (!instance->ownsControl(static_cast<Control*>(it->second)))
                it = instance->controlsById.erase(it);
            else ++it;
        }
    } catch (...) {}
}
```

要点：

- **清理范围 = 整棵被销毁子树**：父控件析构会连带销毁子控件，剪除时按“是否仍归属实例”判断（`ownsControl`，不触发 Debug 断言）——被销毁子树的子 id 一并清除；
- **保活池/仍托管对象保留**：`RemoveChild` 移入 `detachedControls` 的子控件仍 `ownsControl == true` → id 保留，可再 attach；
- 清理在 `shared_from_this` 成功之后、实际销毁（`sp.reset()`）之后执行（评审 N1/N2）；
- `RemoveChild`（保活池）**不清** id；`DestroyInstance` 的 map 全量 clear 保持不变；
- 重复销毁/无效句柄：`ownsControl` 提前返回（无断言），map 不重复清理；Debug 下 T3b/T3c/T7 可正常执行；
- C ABI 注释明确“DestroyControl 清理该控件及被销毁子树的 id；RemoveChild 保留 id”。

### 4.1.1 入口契约（评审 B3）

- `UICornerstone_GetControlId`：不使用 `validateControl`（Debug 会断言非实例持有句柄），改为：

```cpp
const char* UICornerstone_GetControlId(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return "";
    Control* ctlV = static_cast<Control*>(ctl);
    if (!instance->ownsControl(ctlV)) { instance->strBuf.clear(); return instance->strBuf.c_str(); }
    ... // 原有遍历 controlsById 逻辑
}
```

  失效/已随父销毁/重复销毁的句柄 → 返回空串，不写日志、不 assert；
- `UICornerstone_DestroyControl`：同样用 `ownsControl` 做入口判定；无效/重复句柄直接 no-op（返回 void），保证 T7 幂等用例在 Debug 可执行；
- 归属断言（`validateControl`）仍保留给**属性读写**等需要报警的 API，不在本 CR 范围；
- 说明：`ownsControl` 先做 `isLive` 集合查找，不 dereference 失效指针，地址复用后若已归属新控件则视为有效（新句柄语义正确）。

### 4.2 相关路径核对

| 路径 | 现状 | 结论 |
|---|---|---|
| `SetControlId(ctl, "")` | 删除所有指向该句柄的条目（`:1978-1982`） | 保持 |
| `RemoveChild` | 控件保活，id 保留 | 保持 |
| `DestroyControl` | 未清 map | **修复** |
| `DestroyInstance` | `controlsById` 全量 clear（`:2194`） | 保持 |

### 4.3 兼容性

- 设计器可移除“销毁前清 id”规避（不强制，保留也无害）；
- 宿主在 DestroyControl 后继续使用旧句柄：`GetControlId` 返回空串（无断言）、`DestroyControl` no-op；属性读写仍走 `validateControl`（Debug 断言，契约不变）；
- 无新增 ABI/JSON/schema。

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 迭代删除时失效 | 使用 `it = erase(it)` 标准写法 |
| 同 id 多句柄（SetControlId 允许重名？） | 仅删除 `second == ctl` 的条目，不影响其它句柄 |
| 销毁期间回调重入 | 先清 map 再摘除；实例 `destroying` 保护沿用 |
| 保活池对象被误删 id | 仅 DestroyControl 清理；RemoveChild 不清 |

## 6. 测试计划

新增 `test_cr_destroy_id.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 创建 A（id "a"）→ DestroyControl → 创建 B（id "b"） | `GetControlId(B)=="b"`；`GetString(B,"id")` 按现状为空（SetControlId 不同步 jsonId，评审 B2） |
| T3b | 父带两个有 id 子控件 → DestroyControl(父) → 新建复用地址 | **在地址复用前**断言旧父/子句柄 GetControlId 为空；复用后按 v3 §4.1.1 新句柄语义（旧句柄可能返回新 id，属预期） |
| T3c | 父销毁但子已 RemoveChild 保活 | 子 id 保留；父 id 清理 |
| T2 | 1000 次 create/destroy（同尺寸）；并含一次显式“销毁后立即创建同尺寸控件” | 每次新控件 id 正确；`controlsById.size()` 不随循环增长（测试可访问实例） |
| T3 | 销毁子控件（有 id），父控件 id 保留 | 父 id 不变；子句柄 GetControlId 空 |
| T4 | SetControlId 改 id 后销毁 | map 无残留（GetControlId 空） |
| T7 | 重复 DestroyControl / 无效句柄 / 已随父销毁的子句柄（Debug 构建） | 不触发断言；不崩溃；map 不残留；幂等（“旧句柄为空”断言须在地址复用前执行） |
| T5 | RemoveChild（保活）后 GetControlId | id 仍有效（不回归） |
| T6 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED |

## 7. 文档与交付

- 无 ABI/JSON/schema 变更；
- C ABI 注释补充“DestroyControl 同时移除 id 映射”；
- 发布：make_release + subModules 同步；清单「引擎」置 closed。

## 8. 评审关注点

1. 清理时机（`shared_from_this` 成功后、销毁后剪除）与“按归属剪除整棵子树”是否接受；
2. 是否需要在 `RemoveChild` 也清 id（本设计不清，保活语义）；
3. 测试 1000 次循环的时长/稳定性（三后端各跑一次）。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-30 | 初版：确认 DestroyControl 未清 controlsById 导致地址复用串号；按句柄删除全部条目；测试 T1~T6；待评审 |
| v2 | 2026-12-01 | 回应评审 B1/B2：改为销毁后按 `ownsControl` 剪除整棵被销毁子树（保活池保留）；T1 修正 GetString("id") 期望；补 T3b/T3c/T7、显式地址复用与 map 不增长；C ABI 注释；待复核 |
| v3 | 2026-12-01 | 回应复核 B3：`GetControlId`/`DestroyControl` 入口改用无断言 `ownsControl`——失效句柄返回空串、重复销毁 no-op，T3b/T3c/T7 可在 Debug 执行；属性 API 断言契约不变；待复核 |
| v4 | 2026-12-01 | 复核通过；补非阻塞注记：T3b/T7 的“旧句柄为空”断言须在地址复用前执行（复用后按新句柄语义） |
| v5 | 2026-12-01 | 实施：GetControlId/DestroyControl 无断言入口；销毁后按 ownsControl 剪除整棵子树 id（保活池保留）；C ABI 注释；测试 11/11（1000 次循环 map 不增长）；回归 86 OK |
