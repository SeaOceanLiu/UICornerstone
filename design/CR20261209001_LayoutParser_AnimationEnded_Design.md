# CR20261209001 设计：LayoutParser 绑定 AnimationEnded 事件

> 状态：**closed（2026-12-09 评审通过、实施并验证；全量回归 99 OK / 0 FAILED）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261209001（设计器 closed / 引擎 open）
> 类型：bug（导出链路事件绑定缺失；不改 C ABI）
> 关联：CR20261206002（parseEvents sender 传递）、`design/LuotiAni_Design.md`
> 边界：本文档只做分析/设计，评审通过后才改源码。

## 1. 问题与现状

### 1.1 事件产生与消费链路

| 环节 | 现状 | 源码 |
|---|---|---|
| 引擎触发 | 非循环播放到最后一帧后 `triggerEvent(Custom/AnimationEnded)` + `fireCCallback("animation-ended", Int, &m_id)` | `src/LuotiAni.cpp:526-534` |
| C ABI 注册 | `UICornerstone_SetCallback(inst, ctl, "animation-ended", ...)` 已可用 | `ControlImpl::setCallbackProperty` / `fireCCallback` |
| Binding | `Event::IsAnimationEnded()` / `GetAnimationEndedId()` 已提供 | `binding/include/Event.h:66-67` |
| 设计器预览 | 预览实例直接 `Control::SetCallback("animation-ended", ...)`，可触发 | 设计器侧（CR 现状已确认） |
| 导出工程 | `LayoutParser::parseAnimation()` 未调用 `parseEvents()`，`events.onAnimationEnded` 被丢弃 | `src/LayoutParser.cpp:563-606` |

### 1.2 根因

1. `parseAnimation()` 只解析 `rect/scale/path/playing`，没有调用 `parseEvents(ani, j)`；
2. `parseEvents()` 内没有 `LuotiAni` 分支，也没有 `onAnimationEnded` 的 JSON 键常量；
3. 因此导出工程即使 `layout.json` 中存在：

```json
"events": { "onAnimationEnded": "onAniEnd" }
```

`onAniEnd` 也不会被注册到动画实例，C++/C 导出 handler 均不会调用。

### 1.3 附带发现：动画事件 id 取的是被遮蔽的成员

`LuotiAni` 自己声明了私有 `int m_id`（`include/LuotiAni.h:253`），而 `ControlImpl` 已有 `m_id` 与 `setId/getId`。当前：

- `LuotiAni::m_id` 构造为 `-1` 后再无写入路径；
- `ControlImpl::setId()` 写的是基类 `m_id`，`getId()` 读基类；
- `fireCCallback(..., &m_id)` 取的是 `LuotiAni` 私有成员。

因此 C ABI 负载恒为 `-1`，与 `getId()` 可能不一致。CR 验收要求“`GetAnimationEndedId()` / `intVal` 与动画 id 一致”，本 CR 必须一并修正该遮蔽，否则验收无法成立。

## 2. 目标与非目标

**目标**

1. `LayoutParser` 解析 `events.onAnimationEnded` 并绑定到 `LuotiAni`；
2. handler 收到**实际 `LuotiAni` sender**（非 `nullptr`），可读取动画 id/属性；
3. C ABI 回调 `ctl` 非空，`intVal` 与 `LuotiAni` 的 `getId()` 同源；
4. 非循环结束触发一次，循环播放不触发；重复 `update()` 不重复触发；
5. 不改变 `animation-ended` 的事件名、负载类型与 C ABI；
6. 补齐导出链路的自动化测试与用户手册说明。

**非目标**

- 不新增事件、不新增 C ABI 函数；
- 不改变 `loop`/`playing`/`frame` 的既有语义；
- 不改 Button 内嵌 `luotiAni` 的属性绑定（Button 的事件体系另行处理）；
- 不把 JSON 字符串 `id` 映射为数值 id（见 §4.4 / §7 待确认项）。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. `parseAnimation()` 内直接用 `setCallbackProperty` + 静态 thunk | 需要堆分配 userData 保存 `std::function`，还要处理解绑/生命周期 | 不采用：与 `parseEvents` 其它控件风格不一致，易泄漏 |
| B. `LuotiAni` 增加类型化 `setOnAnimationEnded`，`parseEvents` 增加分支 | 与 Button/Slider/Splitter 的事件桥接方式一致；sender 天然正确 | **采用** |
| C. 通用事件名→属性映射表 | 改动面大，且各控件 sender 类型不同 | 不采用：过度设计 |
| D. 只修 `parseAnimation`，不修 `m_id` 遮蔽 | 事件能触发，但 id 验收不成立 | 不采用 |

## 4. 详细设计

### 4.1 常量与 JSON 键

`include/PropertyNames.h` 新增：

```cpp
PROP_CONSTEXPR const char* kEventKeyAnimationEnded = "onAnimationEnded";
```

事件名继续使用已有的 `kEventAnimationEnded = "animation-ended"`。

### 4.2 LuotiAni 类型化回调

`include/LuotiAni.h`：

```cpp
using OnAnimationEndedHandler =
    std::function<void(shared_ptr<LuotiAni> sender, int animationId)>;

void setOnAnimationEnded(OnAnimationEndedHandler handler) {
    m_onAnimationEnded = std::move(handler);
}
```

私有成员：

```cpp
OnAnimationEndedHandler m_onAnimationEnded;
```

`src/LuotiAni.cpp` 的结束分支调整为：

```cpp
if (!m_loop) {
    m_frameToDraw = 0;
    m_isPlaying = false;

    auto self = std::static_pointer_cast<LuotiAni>(shared_from_this());
    if (m_onAnimationEnded)
        m_onAnimationEnded(self, m_id);          // 类型化 handler 先调用
    fireCCallback(PropertyNames::kEventAnimationEnded,
                  CCallbackData::Int, &m_id);    // C ABI 再调用
    return;
}
```

规则：

- `m_isPlaying = false` 先于回调，保证回调内再次 `update()` 不会重复进入结束分支；
- 类型化 handler 与 C ABI 回调各触发一次，互不替代；
- 回调内 `play()` 属于新一次播放，允许重新触发，不做“全局只一次”限制；
- `m_id` 在回调前读取，回调内 `setId()` 不影响本次负载；
- `triggerEvent(Custom/AnimationEnded)` 的 `customPtr` 与 `fireCCallback` 的 `&m_id` 必须同源，均取基类 `m_id`；
- 类型化 handler 异常沿 `update()` 传播（与引擎多数事件回调一致）；若宿主需要隔离，应自行在 handler 内捕获。

### 4.3 LayoutParser 绑定

`LayoutParser::parseAnimation()` 在成功解析 `playing` 之后、`return ani` 之前调用：

```cpp
parseEvents(ani, j);
```

放在 `if (j.contains(kJsonPath))` 之外，保证“占位创建、运行期再设 `animation`”的动画也能先绑定事件。加载失败返回 `nullptr` 的路径不绑定（控件未创建）。

`LayoutParser::parseEvents()` 新增分支：

```cpp
// Animation (LuotiAni): onAnimationEnded
if (auto ani = dynamic_pointer_cast<LuotiAni>(ctrl)) {
    if (events.contains(PropertyNames::kEventKeyAnimationEnded) &&
        events[PropertyNames::kEventKeyAnimationEnded].is_string()) {
        string handlerName =
            events[PropertyNames::kEventKeyAnimationEnded].get<string>();
        auto it = m_handlers.find(handlerName);
        if (it == m_handlers.end())
            logMissingHandler(handlerName, ctrlId);
        if (it != m_handlers.end()) {
            auto handler = it->second;
            ani->setOnAnimationEnded(
                [handler](shared_ptr<LuotiAni> sender, int) {
                    handler(sender);   // 实际 sender，非 nullptr
                });
        }
    }
}
```

空串/非字符串/缺失 handler 的行为与其它事件一致：不注册、记录缺失日志、不中断布局加载。

### 4.4 动画 id 一致性修正

删除 `LuotiAni` 私有 `int m_id`，改用 `ControlImpl::m_id`：

```cpp
LuotiAni::LuotiAni(...) : Material(...), ... {
    ...
    m_id = -1;   // 基类构造为 INT_MAX；动画缺省仍为 -1
}
```

影响：

- `getId()` 返回 `-1`（未指定），与现有文档一致；
- `setId(n)` 后，类型化 handler 的 `animationId` 与 C ABI `intVal` 均为 `n`；
- JSON 字符串 `id` 仍走 `setJsonId()`/`GetString("id")`，不参与数值 id；
- 删除私有成员会改变 `LuotiAni` 的 C++ 对象布局，但 C ABI 不变；引擎与 Binding 均按 C ABI 使用，C++ 直接 new 的用户需重新编译（随 DLL/头文件同步）。

### 4.5 事件语义

| 场景 | 是否触发 | 说明 |
|---|---|---|
| `loop=false` 播放到最后一帧后回绕 | 是，一次 | 现有 `update()` 分支 |
| `loop=true` | 否 | 回绕不进入非循环分支 |
| 暂停/`setFrame`/手动 `draw` | 否 | 只有播放推进到结束才触发 |
| 结束后再次 `update()` | 否 | `m_isPlaying=false` |
| handler 内 `play()` | 新一次播放结束后可再触发 | 属于新周期，符合 `playing=1` 重播语义 |
| 动画加载失败 | 否 | `parseAnimation` 返回 `nullptr`，事件不绑定 |

### 4.6 导出行为

导出 C/C++ 工程的 handler 注册仍走现有 `LayoutParser::registerHandler` → `parseEvents` 链路；本 CR 只补齐 Animation 分支。导出器生成的 `layout.json` 不需要改键名，继续使用 `events.onAnimationEnded`。

## 5. 测试计划

新增 `test/test_cr_layout_animation_event.cpp`（`auto=5`，窗口测试需 shell `timeout`）：

| 编号 | 用例 | 断言 |
|---|---|---|
| A1 | 导出布局绑定 `events.onAnimationEnded` | 非循环播放结束后 handler 调用 1 次 |
| A2 | sender | handler 收到的 `shared_ptr<Control>` 非空，`GetType()=="animation"`，`GetString("id")=="ani1"` |
| A3 | 数值 id | `ani->setId(77)` 后，handler `animationId==77`，`ani->getId()==77`，C ABI `intVal==77`（三者同时断言） |
| A4 | C ABI 负载 | `setCallbackProperty("animation-ended", ...)` 收到 `ctl != nullptr`，`intVal==ani->getId()`，且 custom event `customPtr` 同值 |
| A5 | 非循环只一次 | 结束后再 `update()` 多次，计数仍为 1 |
| A6 | 循环不触发 | `loop=true` 运行超过一轮，计数为 0 |
| A7 | 缺失 handler | `events.onAnimationEnded="missing"` 不崩溃，其它控件正常创建 |
| A8 | 占位动画 | 无 `path` 的 animation 先绑定事件，运行期 `setStringProperty("animation",...)` 后仍可触发 |
| A9 | 保存/重开 | 同一 JSON 连续 `parseLayout` 两次，均能绑定并触发（导出重开等价） |
| A10 | 回归 | `test_luotiani` L21、`test_cr_layout_event_sender` 与全量回归不回归 |

测试夹具：

- 生成 3 帧、`frameRate=60`、`loop=false` 的最小动画 JSONC 到 `Temp/`；
- 布局 JSON 使用绝对路径，避免依赖资源根；
- 用 `LayoutParser::parseLayout` + `BENCH->addControl` 挂树，再 `play()`/轮询 `update()`；
- 计数使用静态/捕获变量，断言“恰好 1 次”而非仅 `>=1`。

## 6. 文档与交付清单

| 文件 | 更新 |
|---|---|
| `docs/controls/luotiani.html` | 事件章节明确“非循环结束触发一次、循环不触发、负载为动画 id”；补 `events.onAnimationEnded` JSON 绑定示例与 C ABI `ctl` 非空说明 |
| `docs/appendix/declarative-syntax.html` | 事件键→控件对照补 `onAnimationEnded`（Animation） |
| `docs/appendix/capi.html` | 已有 `kEventAnimationEnded` 行补“ctl=LuotiAni、intVal=getId()”说明（若表述不足） |
| `design/LuotiAni_Design.md` | 更新事件章节与 `m_id` 同源说明 |
| `design/API_Mapping_Table.md` | Animation 行补 `setOnAnimationEnded` / `onAnimationEnded` → `animation-ended` |
| `docs/schema/declarative-ui.schema.json` | `events` 为宽松对象，无需新增键；如增加描述性 `onAnimationEnded` 仅作文档，不影响校验 |
| `design/guidelines/history.md` | 实施闭环记录 |

不新增 C ABI、不新增 JSON 顶层键、不改变导出器契约。

## 7. 风险与待确认项

1. **数值 id 语义（评审已确认）**：JSON 的 `id` 是字符串，本文档保持 `intVal=-1`（未指定）并用 `ctl + GetString("id")` 识别具体动画；不引入字符串→数值哈希。文档明确 `GetAnimationEndedId()` / C ABI `intVal` 是数值 id，不是 JSON 字符串 id。
2. **C++ 对象布局（评审已确认）**：删除 `LuotiAni` 私有 `m_id` 会改变 C++ 类大小；C ABI 与 Binding 不受影响，但直接 `make_shared<LuotiAni>` 的宿主需重新编译。release 说明需明确此点。
3. **Button 内嵌动画**：本次只覆盖独立 `type:"animation"` 控件；Button 的 `luotiAni` 没有独立事件键，若后续需要应另立 CR。
4. **回调重入**：handler 内 `play()` 会开启新周期；文档明确“每次非循环结束一次”，不承诺全局仅一次。

## 8. 验收映射

| CR 验收项 | 设计/测试 |
|---|---|
| 导出 `events.onAnimationEnded` 能触发 | A1/A9 |
| handler `ctl` 非空、id 一致 | A2/A3/A4 |
| 非循环一次、循环不触发 | A5/A6 |
| 设计器绑定/保存/重开/导出注册一致 | A9 + 设计器复验 |
| 不引入 ABI 变更 | §4.4：仅 C++ 内部布局调整，C ABI 不变 |

## 9. 修订记录

- 2026-12-09 v1：初稿，待评审。
- 2026-12-09 v2：评审通过（附实施注意）。固化：数值 id 保持 -1、不使用字符串哈希；删除 `LuotiAni::m_id` 后构造设 `-1`，`customPtr`/`fireCCallback` 同源并补 `getId()` 默认回归；`parseEvents` 必须在 `path` 分支之外覆盖占位动画；类型化 handler 与 C ABI 各一次；A3/A4 同时断言 `getId()`/typed id/C ABI intVal；A8/A9 覆盖占位与连续 parse。评审意见：`Temp/CR20261209001_LayoutParser_AnimationEnded_Design_评审意见.md`。

## 10. 实施验证（2026-12-09）

- 实施：`LuotiAni` 删除私有 `m_id`（构造设 -1，`customPtr`/typed/C ABI 同源）；新增 `setOnAnimationEnded`；`parseAnimation` 在 `path` 分支外调用 `parseEvents`；`parseEvents` 新增 `onAnimationEnded` 分支；新增 `kEventKeyAnimationEnded`。
- 自动化：`test_cr_layout_animation_event` **18/18**（A1/A2/A3 含默认 -1 与 77 三处一致/A4 C ABI ctl+intVal/A5/A6/A8/A9）。
- 回归：全量 **99 OK / 0 FAILED**；Schema strict PASS；`test_luotiani` L21 未回归。SFML 同测试 **18/18**；raylib 运行时 **18/18**（`test_luotiani` 既有回归 rc=0）。
- 文档：`luotiani.html`、`declarative-syntax.html`、`capi.html`、`LuotiAni_Design.md`、`API_Mapping_Table.md` 已同步；release/子模块已同步（DLL SHA256 `ae7508e202a07dfdcbc5c70ab1b4bfa7ab8e1f299242f331a6f3d46e2ada1fd0`）。
