# CR20261203007 设计：Splitter 清空 first-linked/second-linked 不生效

> 状态：**v2 定稿：复核通过并实施（2026-12-04）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261203007（设计器 open / 引擎 open）
> 类型：bug（运行期指针属性缺少 null 清理分支）
> 关联：CR20261203008（linked 模式 orientation/live rect）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

设计器把 Splitter 的“第一侧/第二侧控件 id”设为“（未设置）”后：

- 模型 `extended["first-linked"]/["second-linked"]` 已删除；
- 画布 Splitter 仍持有旧 linked 指针，拖动仍调整旧面板；
- 重新选中显示空，但交互仍按旧链接。

源码核实：

```cpp
int Splitter::setPtrProperty(const char* prop, void* value) {
    if (strcmp(prop, PropertyNames::kFirstLinked) == 0) {
        auto* impl = dynamic_cast<ControlImpl*>(static_cast<Control*>(value));
        if (impl) setFirstControl(impl->shared_from_this());
        return 1;                       // value==nullptr：无清理分支，直接返回 1
    }
    if (strcmp(prop, PropertyNames::kSecondLinked) == 0) {
        auto* impl = dynamic_cast<ControlImpl*>(static_cast<Control*>(value));
        if (impl) setSecondControl(impl->shared_from_this());
        return 1;
    }
    ...
}
```

- `dynamic_cast<ControlImpl*>(nullptr)` 为 null → 不调用 setter；
- `return 1` 让宿主误以为清空成功；
- `getPtrProperty` 返回 `out = m_first/m_second`，旧指针仍在；
- `applySplitRatio` 仅在 first/second 同时存在时布局，单侧清空后不影响另一侧。

## 2. 目标与非目标

**目标**

1. `SetPtr("first-linked", nullptr)` 清空第一侧；`SetPtr("second-linked", nullptr)` 清空第二侧；
2. 单侧清空不影响另一侧链接；两侧都空时回到无 linked 的手柄模式（不再自动调整面板）；
3. `GetPtr` 对应键返回空（C ABI 返回 0/out nullptr，保持现有 getter 语义）；
4. 非空 linked 的现有行为不变；不新增 ABI/JSON/schema。

**非目标**

- 不改变清除后 Splitter 自身 rect（保持当前几何；后续由宿主/布局决定）；
- 不改变 linked 模式的 orientation/live rect（CR20261203008）；
- 不改变 `RemoveChild`/销毁时的弱引用清理（现有逻辑）。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. `setPtrProperty` 增加 `value==nullptr` 清理分支 | 最小、语义直接 | **采用** |
| B. 仅在 C ABI 层拦截 null 并调用 `clearLinkedControls` | 无法单侧清空；绕过属性系统 | 不采用 |
| C. 新增专用 clear ABI | ABI 膨胀；通用 SetPtr 已足够 | 不采用 |

## 4. 详细设计

```cpp
int Splitter::setPtrProperty(const char* prop, void* value) {
    if (strcmp(prop, PropertyNames::kFirstLinked) == 0) {
        if (!value) { m_firstWeak.reset(); m_first = nullptr; return 1; }   // CR20261203007
        auto* impl = dynamic_cast<ControlImpl*>(static_cast<Control*>(value));
        if (!impl) return 0;
        setFirstControl(impl->shared_from_this());
        return 1;
    }
    if (strcmp(prop, PropertyNames::kSecondLinked) == 0) {
        if (!value) { m_secondWeak.reset(); m_second = nullptr; return 1; }
        auto* impl = dynamic_cast<ControlImpl*>(static_cast<Control*>(value));
        if (!impl) return 0;
        setSecondControl(impl->shared_from_this());
        return 1;
    }
    return ControlImpl::setPtrProperty(prop, value);
}
```

说明：

- 清空只重置对应弱引用/裸指针；不清另一侧；
- `setSecondControl` 内的 `applySplitRatio` 只在两侧都在时执行；单侧清空不会重排；
- `GetPtr` 保持 `out=nullptr`、返回 0（与现有空值语义一致）；
- 非空路径增加类型校验失败返回 0（原实现静默返回 1；评审确认可接受，避免静默写错对象）；
- 两侧都清空后 `m_first/m_second` 为空，拖拽走无 linked 手柄模式（既有 `applySplitRatio` 早退）。

## 5. 测试计划

新增 `test_cr_splitter_clear_links.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | SetPtr(first,nullptr) | GetPtr(first) 返回空/0；second 仍有效 |
| T2 | SetPtr(second,nullptr) | 同上（first 保留） |
| T3 | 两侧都清空 | GetPtr 均空；拖拽不再调整旧面板 |
| T4 | 清空后重新设置 | 重新链接生效；拖动正常 |
| T5 | 非空 linked 回归 | 现有行为不变（既有测试） |
| T6 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED |

## 6. 风险与处理

| 风险 | 处理 |
|---|---|
| 单侧清空后布局异常 | `applySplitRatio` 已要求两侧齐全；不触发重排 |
| 旧指针悬垂 | 清空同步 reset weak/raw；销毁路径不变 |
| 类型错误静默成功 | 非空且非 ControlImpl → 返回 0（新行为，文档注明） |
| 与 CR3008 交互 | 清空后 live rect 保持当前值；orientation/live rect 由 CR3008 处理 |

## 7. 评审关注点

1. 清空分支采用直接 reset 弱引用/裸指针是否接受；
2. 非空错误类型由“静默 1”改为“返回 0”是否接受（与其它 SetPtr 一致）；
3. 清空后是否应主动复位 Splitter rect（本设计不复位，保持当前几何）。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-04 | 初版：确认 setPtrProperty 对 null 无清理分支；方案 A 单侧清空；测试 T1~T6；待评审 |
| v2 | 2026-12-04 | 复核通过；实施 null 清理 + 类型失败返回 0；测试 10/10（含 C ABI SetPtr(null)、比例不再调整旧面板、重连） |
