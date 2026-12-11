# CR20261208001 设计：Splitter moved 拖拽触发频率统一

> 状态：**v3 定稿：复核通过并实施（2026-12-08）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261208001（设计器 open / 引擎 open）
> 类型：requirement（拖拽 moved 语义统一；不改 ABI）
> 关联：CR20261205001（Manual/Flow/Priority）、CR20261206001（手柄 moved）、CR20261206002（sender/ratio 读回）
> v1 评审：未通过（m_splitRatio 语义 / setter 时序 / 半链接 / F6）
> v2 评审：**未通过**（B5 setter 重入 baseline；B6 endDrag candidate 仍取 m_rect）
> 边界：本文档只做分析/设计；v3 复核通过后才改源码。

## 1. 问题与现状

| 模式 | 当前 moved 频率 | 源码 |
|---|---|---|
| Manual linked | 仅松开 `endDrag → setSplitRatio` 一次 | `updateDrag` 只改几何 |
| FlowEngine | 每次 MouseMove，ratio 实际变化即触发 | `updateEngineDrag` 末尾 |
| Handle（无 linked） | 每次 MouseMove，ratio 实际变化即触发 | `updateDrag` 手柄分支 |
| LayoutPriority | 不触发 | `updateDrag` return |

目标：拖动期间 Manual linked / Flow / Handle 统一为“实际 ratio 变化即触发”；Priority 0；松开不重复同值。

## 2. 目标与非目标

**目标**

1. Manual linked、FlowEngine、Handle 拖动中，仅实际 ratio 变化时触发 `onSplitterMoved` + CCallback；
2. 松开时最终 ratio 与最后一次已发射值不同补一次；相同不重复；
3. Priority 不触发；
4. 程序化 `setSplitRatio` 保持 CR6001/5001 语义（Manual 实际变化 moved；Flow/Priority 只读回不 moved）；
5. 半链接拖动不 apply/不 moved；
6. 本次拖拽内**所有实际发射路径**（包括 setter 重入）同步去重 baseline；
7. 不新增 ABI/事件/参数；不改变 ratio 属性定义；
8. 文档明确可能多次回调，handler 应轻量/幂等/可节流。

**非目标**

- 不新增 `moving` 事件；
- 不统一跨模式 ratio 数值定义（见 §4.8）；
- 不改变 Priority/程序化 setter 模式语义；
- 不改变组边界/anchor/sender。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 单 `emitMoved` + 独立 drag baseline；所有实际发射同步 baseline | 同时解决拖拽/setter 重入/去重 | **采用** |
| B. 所有模式只松开一次 | 破坏 Flow/Handle 实时消费 | 不采用 |
| C. 复用 m_splitRatio 作最后发射值 | v1 阻断 | 不采用 |
| D. setter 不更新 baseline | v2 B5：拖拽中 setter 发射后 baseline 落后，重复/抑制错误 | 不采用 |

## 4. 详细设计

### 4.1 状态与统一发射 helper（v3 核心）

```cpp
float m_lastDragRatio = 0.5f;   // 最后实际发射的 ratio（拖拽去重基准）
```

`m_splitRatio` = **当前 ratio 读回值**。

```cpp
void Splitter::emitMoved(float ratio) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);

    // 读回始终同步当前实际 ratio
    m_splitRatio = ratio;

    // 所有实际发射路径都推进 baseline；同值不重复
    if (std::fabs(ratio - m_lastDragRatio) < 1e-6f) return;
    m_lastDragRatio = ratio;

    if (m_onSplitterMoved)
        m_onSplitterMoved(std::static_pointer_cast<Splitter>(shared_from_this()), m_splitRatio);
    fireCCallback(PropertyNames::kEventMoved, CCallbackData::Float, &m_splitRatio);
}
```

规则：

- **所有 moved 发射**（Manual/Flow/Handle 拖拽、Manual setter、endDrag 补发）统一走 `emitMoved`；
- 因此 setter 在拖拽中发射 0.7 时，`m_lastDragRatio` 同步为 0.7；下一次 Move 0.7 不重复，回到 0.6 仍能正常发射；
- `m_splitRatio` 在每次 helper 调用时同步，即使同值被 suppress，也不会留下陈旧读回；
- helper 先更新 `m_splitRatio`/baseline 再回调，回调内重入看到新值；
- `m_lastDragRatio` 初始 0.5；`startDrag` 重置为当前 `m_splitRatio`。

```cpp
void Splitter::startDrag(const SPoint& mousePos) {
    ...
    m_dragStartRatio = m_splitRatio;
    m_lastDragRatio = m_splitRatio;
}
```

Flow/Priority 程序化 setter 只改 `m_splitRatio`、不调用 helper；下一次 `startDrag` 会重置 baseline，拖拽仍以当前读回为起点。

### 4.2 程序化 setSplitRatio（先 actual，再更新）

```cpp
void Splitter::setSplitRatio(float ratio) {
    const float oldRatio = m_splitRatio;
    const float requested = std::clamp(ratio, 0.0f, 1.0f);

    if (getLinkedLayoutMode() == LinkedLayoutMode::Manual) {
        if (m_first && m_second) {
            float origin, span, minF, minS;
            if (computeAvailableSpan(origin, span, minF, minS)) {
                applySplitRatio(requested);   // 不提前写 m_splitRatio
                if (computeAvailableSpan(origin, span, minF, minS) && span > 0.0f) {
                    const float actual = m_orientation ? m_first->getRect().width
                                                       : m_first->getRect().height;
                    const float actualRatio = std::clamp(actual / span, 0.0f, 1.0f);
                    if (std::fabs(actualRatio - oldRatio) >= 1e-6f)
                        emitMoved(actualRatio);   // 更新读回/baseline/回调
                    else
                        m_splitRatio = actualRatio; // 同值：仅同步读回
                } else {
                    // 第二次 compute 失败：读回回退到请求值，不 moved
                    m_splitRatio = requested;
                }
            } else {
                m_splitRatio = requested;   // 无效退化：只读回，不 moved
            }
        } else if (!m_first && !m_second) {
            m_splitRatio = requested;       // 手柄：读回
            if (std::fabs(requested - oldRatio) >= 1e-6f)
                emitMoved(requested);       // helper 同步 baseline/回调
        } else {
            m_splitRatio = requested;       // 半链接：只读回，不 moved
        }
    } else {
        m_splitRatio = requested;           // Flow/Priority：只读回，不 moved
    }
}
```

关键：

- 例：当前 0.5、请求 0.7、min clamp 实际 0.5 → 不 emit，读回 0.5；
- 第二次 compute 失败：读回请求值、不 moved（避免无法验证实际值）；
- setter 在拖拽中发射时也走 `emitMoved`，B5 baseline 同步；
- Flow/Priority 不调用 helper，baseline 不变；下次 startDrag 重置。

### 4.3 Manual linked 拖拽

`updateDrag` 几何更新后：

```cpp
if (span > 0.0f) {
    const float actual = m_orientation ? m_first->getRect().width
                                       : m_first->getRect().height;
    emitMoved(actual / span);   // 读回 + baseline + 实际变化回调
}
```

- 与 setter 的 first 占比口径一致；
- min clamp 后 ratio 不变 → 不触发；
- 每次实际变化推进 baseline。

### 4.4 Handle / Flow

Handle：

```cpp
const float center = m_orientation ? (m_rect.left + m_thickness * 0.5f)
                                   : (m_rect.top + m_thickness * 0.5f);
emitMoved(center / inner);
```

Flow `updateEngineDrag` 末尾：

```cpp
emitMoved(std::clamp(center / inner, 0.0f, 1.0f));
```

### 4.5 半链接与无效 groupEdge

拖拽 Manual 分支显式区分：

```cpp
const bool hasFirst = (m_first != nullptr);
const bool hasSecond = (m_second != nullptr);

if (hasFirst && hasSecond) {
    if (!computeAvailableSpan(...)) return;  // 无效 groupEdge：不改几何/不 moved
    ...
} else if (!hasFirst && !hasSecond) {
    // 手柄：拖自身 + emitMoved
} else {
    return;   // 半链接：不 apply/不改几何/不 moved
}
```

**F11 测试入口说明**：

- `handleEvent` 在 Manual + hasLinked 且 `ensureControls()` 失败时会直接 return false；因此单侧 linked 的正常鼠标事件入口**不会进入拖拽**；
- F11a 验证该入口：单侧 linked `handleEvent(MouseDown/Move/Up)` 不产生 moved、不改任何 rect；
- F11b 验证半链接 setter：`setSplitRatio` 只读回、不 moved/不改几何；
- §4.5 分支为防御路径，正常事件入口因 `ensureControls` 不可达；不要求通过私有 updateDrag 构造。

### 4.6 endDrag 最终补发（B6 修正）

candidate 改为 **first/second 几何口径**，与 §4.3 一致；不再取 splitter `m_rect`：

```cpp
if (mode == Manual && m_first && m_second) {
    float origin, span, minF, minS;
    if (computeAvailableSpan(origin, span, minF, minS) && span > 0.0f) {
        const float firstSize = m_orientation ? m_first->getRect().width
                                              : m_first->getRect().height;
        const float candidate = std::clamp(firstSize / span, 0.0f, 1.0f);
        emitMoved(candidate);   // 同值不重复；不同补一次
    }
}
```

- F6 通过拖动中修改 **first/second rect** 构造 candidate 变化；只改 splitter `m_rect` 不会改变 candidate；
- 正常无外部几何变化时，candidate 与最后一次 Move 相同，不重复；
- MouseUp 坐标本身不参与 candidate。

### 4.7 Priority / 程序化行为

| 模式 | 拖动 | 松开 | setSplitRatio |
|---|---|---|---|
| Manual linked | 实际变化 emit | first/second candidate 补发 | apply + 实际变化 emit |
| Manual handle | 实际变化 emit | 无重复 | 读回 + 实际变化 emit |
| Manual 半链接 | 入口直接拒绝/防御分支不 emit | 不 emit | 读回，不 emit |
| FlowEngine | 实际变化 emit | 无重复 | 只读回，不 emit |
| LayoutPriority | 不 emit/不改几何 | 不 emit | 只读回，不 emit |

### 4.8 ratio 数值定义

本 CR 只统一触发频率，不改变各模式 ratio 数值定义：

- Manual linked：first.width/height ÷ span；
- Handle：splitter 中线 ÷ parent inner；
- Flow：splitter 中线 ÷ container inner。

F1~F3 的“次数一致”指实际变化次数，不要求跨模式数值相等；数值按各模式几何断言。

### 4.9 文档

`docs/controls/splitter.html` moved 行：

- 拖动中：Manual linked / Flow / Handle 每次实际 ratio 变化触发一次（可能多次）；Priority 0；
- 松开：最终 ratio 与最后一次已发射值不同补一次，相同不重复；
- 程序化 `setSplitRatio`：Manual 实际变化触发；Flow/Priority 只读回；
- handler 可能高频，应轻量/幂等/节流；
- C ABI `ctl + GetFloat("ratio")`，Binding `GetMovedPosition()`。

同步 `docs/events-focus.html`、`design/Splitter_Design.md` §4.5/§8.4/§8.9。

## 5. 测试计划

新增 `test_cr_splitter_moved_frequency.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| F1 | Manual linked：固定 parent/groupEdge/步长，MouseDown + 4 次 Move（每步 ratio 变化 >1e-4）+ Up | 每次实际变化各 1 次（>1）；松开不重复 |
| F2 | Handle：固定 parent/inner/步长，同轨迹 | 次数与 F1 一致；ratio=center/inner；松开不重复 |
| F3 | Flow：固定 h-flow 夹具/步长，同轨迹 | 次数与 F1/F2 一致；ratio 与实际几何一致；松开不重复 |
| F4 | Priority：anchor/grid 同轨迹 | moved=0；geometry 不变 |
| F5 | 同值移动/未动/min 边界 | 不触发 |
| F6 | 拖动中外部修改 first/second rect，使 firstSize/span 不同于最后 Move，再 Up | endDrag 按 first/second candidate 补发一次；同值不重复 |
| F7 | 程序化 Manual linked/handle | 实际变化触发一次；同值不触发；min clamp 不误发 |
| F8 | 程序化 Flow/Priority | 不触发、不改几何 |
| F9 | 导出 C++/C ABI | ctl 非空；`GetFloat("ratio")`/`GetMovedPosition()` 与几何一致；松开不重复 |
| F10 | 全量回归 | CR3008/50001/60001/60002、test_splitter、97 OK 不回归 |
| F11a | 半链接鼠标入口 | handleEvent 不产生 moved、不改任何 rect（ensureControls 入口） |
| F11b | 半链接 setter | setSplitRatio 只读回、不 moved/不改几何 |
| F12 | handler 重入 | Manual 拖动回调中 SetFloat(0.7)/SetRect：baseline 同步；下一 Move 0.7 不重复，回 0.6 可再次发射；SetRect 不产生 moved；无死循环 |
| F13 | setter 第二次 compute 失败回退 | 读回请求值、不 moved（可用拖动中外部破坏同父/边界模拟） |

补充：

- F1 Manual span = `groupEdge - origin - thickness`；F2 handle inner = parent.width/height；F3 Flow inner = container.width/height；固定步长使每步变化 >1e-4；
- F6 只改 first/second，不改 splitter m_rect；
- F9 同时覆盖 C++ handler、C ABI `GetFloat`、Binding `GetMovedPosition()`；
- F12 断言 setter 发射更新 `m_lastDragRatio`（通过“下一 Move 同值不重复/回退值可发射”间接验证）。

## 6. 风险与处理

| 风险 | 处理 |
|---|---|
| Manual linked 一次变多次 | 本 CR 目标；文档/测试 |
| setter 重入 baseline 落后 | 所有实际发射统一 `emitMoved` 推进 baseline；F12 |
| setter 先写请求值误发 | 先 apply/actual 再比较/更新；F7 |
| 第二次 compute 失败 | 读回请求值、不 moved；F13 |
| 半链接误入 handle | 显式 both/neither/单侧；F11a/F11b |
| F6 不可构造 | candidate 取 first/second 几何；外部改 first/second；F6 |
| 高频回调 | 实际变化 + epsilon；handler 节流 |
| Priority/Flow setter 回归 | 保持只读回；F8/F10 |
| 跨模式 ratio 数值不同 | §4.8 仅统一频率；另立 CR 如需数值统一 |

## 7. 评审关注点

1. 统一 `emitMoved` 让 setter 重入也推进 `m_lastDragRatio` 是否接受；
2. `m_splitRatio` 每次 helper 调用同步读回、同值 suppress 回调是否接受；
3. setter 第二次 compute 失败回退到请求值、不 moved 是否接受；
4. endDrag candidate 改取 first/second 几何，F6 外部改 first/second 是否满足；
5. F11a 入口拒绝 vs §4.5 防御分支的边界说明；
6. F1~F3 固定 span 口径与每步 >1e-4；
7. F12 重入断言、F9 GetMovedPosition 覆盖；
8. 文档“只统一频率、ratio 数值按模式定义、handler 节流”。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-08 | 初版：拖拽 moved 统一；Manual 实时；松开去重；F1~F10；待评审 |
| v2 | 2026-12-08 | 修正 v1：独立 baseline、setter 时序、半链接、F6；待复核 |
| v3 | 2026-12-08 | 复核通过并实施：统一 `emitMoved`（readback 同步 + 实际发射推进 `m_lastDragRatio`）；Manual 拖拽实时 emit；endDrag first/second candidate；半链接显式拒绝；F1~F8/F11a/F11b/F12 自动化（group boundary **71/71**）、全量回归 **97 OK / 0 FAILED**；release + subModules 已同步（DLL SHA256 `ffb97938…`）；Schema strict / Release 头文件 PASS |
