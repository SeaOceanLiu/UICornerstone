# CR20261229001 设计：C++ Binding 控件句柄缓存复用已销毁状态与回调槽生命周期修复

> 状态：**设计 v1.17（2026-12-30；设计器实施交付只读检视通过（无阻塞、未发现中风险回归）；引擎项 closed；设计器项 closed；设计器验收/镜像同步完成）**
> 需求基线：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261229001（2026-12-29）
> 引擎镜像：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261229001
> 类型：bug（C++ Binding 内部生命周期缺陷 + 核心 `ControlImpl::dispatchToChild` 目标派发期保活/捕获回写修复、`ControlImpl::clearAllCallbacks()` 与 `DestroyControl` 清理回调表；不改 C ABI）
> 约束：仅修改引擎仓库 `binding/`、`include/ControlBase.h`（仅新增 `ControlImpl::clearAllCallbacks()` 声明，不改类布局/公共 ABI）、`src/ControlBase.cpp`（`dispatchToChild` 生命周期保活/捕获回写与 `clearAllCallbacks()` 实现）、`src/UICornerstoneAPI.cpp`（`DestroyControl` 清空控件 C 回调表）、测试与文档；设计器仓库严格只读，不触碰（发布交付仅按既有通道同步 `release/` 到设计器 `subModules/UICornerstone/`）；未经明确指示不提交/推送。

## 1. 背景与现象

### 1.1 设计器反馈

- 设计器 `auto=2` 出现间歇性用例失败：`m3: part color state rows present`（`Temp/parts_rename_auto2_r2.log`）与 `cr15001: color-picker ghost runtimeKey/color replay`（`Temp/parts_rename_auto2_r3.log`、`Temp/flake_probe_run2.log`，诊断 `gcp=0 valid=0`：新建 ColorPicker 包装 `IsValid()==false`、属性读取为空）。
- 设计器核对 `binding/src/UICornerstone.cpp` 的 `MakeControlWithInstance`：`liveControls` 以 `UIControlHandle` 为键缓存 `weak_ptr<ControlState>`；命中且 `lock()` 成功、`instance` 匹配时直接返回旧 `Control`，**未检查 `existing->alive`**。
- 设计器侧跟踪表（如 `DialogFocus`）强持有已销毁 ColorPicker/Dialog 的 `Control` 包装；`Control::Destroy()` 仅将 `ControlState::alive=false` 并调用 `DestroyControl`，包装对象仍存活。引擎释放控件对象后，新建同类型控件可能复用同一地址（同一 `UIControlHandle`）；工厂返回该句柄时 `MakeControlWithInstance` 命中旧缓存并返回 `alive=false` 的旧状态，导致新控件包装失效，后续属性读写/布局操作静默忽略。
- 设计器侧已用 `DialogFocus::untrackControl` / `destroyControl` 规避并新增 `handle-reuse` 回归；本 CR 要求引擎侧根修该 Binding 缺陷，使宿主无需依赖销毁前解除跟踪。
- 另发现 `Control::SetCallback` 将回调槽 `push_back` 到 `Impl::callbackUserData[m_state->handle]` 后从不清理；控件销毁后回调槽与 lambda 捕获（可能含 `Control` 包装）永久驻留，泄漏并延长已销毁 `ControlState` 生命周期，放大地址复用问题。

### 1.2 需求要点（来自 CR20261229001）

1. `UICornerstone::MakeControlWithInstance` 命中 `liveControls` 时检查 `existing->alive`；若 `!existing->alive`（可叠加 `fnDebug_ValidateHandle` 校验旧句柄不再属于实例），删除旧缓存并创建全新 `ControlState`，禁止把已销毁状态返回给新控件。
2. `Control::Destroy()` 清理 `impl->callbackUserData` 中该 handle 的回调槽（避免 lambda 捕获的 `Control` 永久存活；可结合销毁代际/存活校验）。
3. 补 Binding 测试：同一地址“销毁后仍有旧包装存活 → 新建同类型控件”迭代多次，新控件 `IsValid()` 为真且属性读写正常；销毁带回调控件后回调注册表项释放。
4. 不改变既有 C ABI / Action 回调语义；不改变既有正常缓存复用与跨视口行为。

## 2. 现状与根因（只读源码核对）

| 位置 | 现状 | 问题/影响 |
|---|---|---|
| `binding/include/Control.h:14-20` | `ControlState { instance, handle, ownerImpl, alive=true }` | `alive` 只在 `Control::Destroy()` 置 `false` |
| `binding/src/Impl.h:58,61` | `unordered_map<UIControlHandle, weak_ptr<ControlState>> liveControls`；`unordered_map<UIControlHandle, vector<shared_ptr<void>>> callbackUserData` | 缓存以裸地址句柄为键；回调表按 handle 聚合 vector，无释放路径 |
| `binding/src/UICornerstone.cpp:524-538` | `MakeControlWithInstance`：`liveControls.find(h)` 命中且 `lock()`、`instance` 匹配即返回旧状态 | **未检查 `alive`**；销毁后仍有旧包装时 `weak_ptr::lock()` 成功，直接返回已死状态 |
| `binding/src/UICornerstone.cpp:520-521,502-505` | `MakeControl`/`FromHandle` 均走 `MakeControlWithInstance` | 工厂、FindControl、FromHandle、Root、GetFocusedEditInfo 全部受影响 |
| `binding/src/UICornerstone.cpp:1148-1155` | `GetFocusedEditInfo` 以 `out.instance` 调 `MakeControlWithInstance` | 跨实例同句柄替换路径（T10 回归基线） |
| `binding/src/Control.cpp:132-149` | `SetCallback` 非空回调 `make_shared<EventCallback>` 后 `callbackUserData[handle].push_back(slot)`，并传 `slot.get()` 给 `fnSetCallback` | 销毁时无 `erase`；重复绑定/解绑也不移除旧槽；lambda 捕获的 `Control`/对象长期存活 |
| `binding/src/Control.cpp:211-216` | `Destroy`：`fnDestroyControl` + `alive=false` | 不清理 `callbackUserData`；缺少 `(instance,handle)` 隔离与回调执行中自毁防护 |
| `binding/src/Control.cpp:23-25` | `IsValid = m_state && alive && instance && handle` | `alive=false` 后所有属性读写静默 no-op / 默认值；设计器观测 `gcp=0 valid=0` 与此一致 |
| `binding/src/UICornerstone.cpp:507-510`；`src/UICornerstoneAPI.cpp:1702-1705`；`src/UIContext.cpp:45` | `DebugValidateHandle` 经 C ABI 检查 `instance->ownsControl(ctl)`（含 `ControlImpl::isLive` + 树/池归属） | 可用于判断带缓存死句柄是否已变成实例当前拥有的新控件；但无“代际 token”，无法区分同一地址的旧/新对象，仅在已知旧状态失效路径作为辅助校验 |
| `test/test_release_binding_probe.cpp:359-401` | T10 多视口测试：`ui->FromHandle(vpEb.Handle())` 缓存 owner 实例状态后，`GetFocusedEditInfo` 用 child 实例查询，验证缓存替换 | **必须保持**：`FromHandle(childHandle)` 在 owner wrapper 上仍返回 `IsValid()==true`（缓存未命中时不应用 `DebugValidateHandle` 拒绝） |

### 2.1 失败时序（根因链）

```mermaid
sequenceDiagram
    participant Host as 宿主/设计器跟踪表
    participant Binding as Binding (liveControls)
    participant Core as 引擎 UIContext / ControlImpl
    Host->>Binding: Control A = CreateButton(...) → handle H
    Host->>Binding: 保存 Control A 拷贝（强持有 ControlState A）
    Host->>Binding: A.Destroy()
    Binding->>Core: UICornerstone_DestroyControl(H)（释放 ControlImpl）
    Binding-->>Host: ControlState A.alive=false
    Core->>Core: 释放地址 H 的对象
    Host->>Binding: Control B = CreateButton(...)（新对象复用地址 H）
    Binding->>Binding: liveControls.find(H) → lock() 得到旧 ControlState A（alive=false）
    Binding-->>Host: 错误返回 Control(旧状态 A) → B.IsValid()=false，属性操作全部静默忽略
```

## 3. 目标与非目标

### 3.1 目标

- 缓存命中时，已销毁状态绝不复用于新控件；新控件获得全新 `ControlState`，`IsValid()` 与属性/操作正常。
- `Control::Destroy()` 释放该 handle 的 Binding 回调注册表槽，使 lambda 捕获的 `Control`/共享对象不再被 Binding 保留；回调注册表项大小可回落。
- 旧包装继续安全失效（经 Binding `Destroy()` 后 `IsValid()==false`、重复 `Destroy()` no-op），且经 Binding `Destroy()` 后的旧包装在地址复用后再次 `Destroy()` 不得误清理新控件回调槽；非 Binding 销毁导致地址复用的路径按 §8.4(b) 属不支持路径，仍可能误销毁新控件并清其回调槽。
- 保持既有行为：正常存活缓存复用、同实例替换语义、T10 跨视口 owner/child 查询、Action/回调事件语义、旧 DLL 缺省符号安全。
- 补充可重复的 Binding 生命周期测试（地址复用、回调释放、旧包装重复销毁、缺省 `DebugValidateHandle` 兼容、既有 T10 回归）。

### 3.2 非目标

- 不修改 C ABI 头文件/导出符号/枚举/结构；不改变 `DestroyControl` 既有失败/归属校验与正常销毁语义。为支持事件派发路径 Binding 回调内自毁（CR 评审要求），允许的核心改动仅限：①`ControlImpl::dispatchToChild` 目标 `shared_ptr` 保活与返回后附着校验/捕获回写；②`ControlImpl::clearAllCallbacks()`（声明于 `include/ControlBase.h`、实现于 `src/ControlBase.cpp`，仅供 DestroyControl，不改类布局/公共 ABI）；③`UICornerstone_DestroyControl` 成功摘除/销毁前清空目标 `m_cCallbacks`（仅清该目标 C 回调表）。不改 `DebugValidateHandle`/`SetCallback` API 或其他控件生命周期行为。
- 不引入句柄代际 token/ABI 变更；不改变“引擎侧绕过 Binding 销毁（如布局重载/父销毁）”的既有模型（见 §8 限制）。
- 不扩展 `SetCallback` 的按事件替换/解绑清理语义（本 CR 只要求销毁清理；避免改变多事件槽与既有回调生命周期行为）。
- 不改变设计器仓库；不实现设计器 `DialogFocus` 侧改动（其规避/回归已 closed）。
- 不改变 LayoutParser/组件包/主题等无关模块；核心仅允许：`include/ControlBase.h` 增补 `ControlImpl::clearAllCallbacks()` 声明（不改布局/公共 ABI）、`src/ControlBase.cpp` 的 `dispatchToChild` 目标控件生命周期保活/捕获回写与 `clearAllCallbacks()` 实现、`src/UICornerstoneAPI.cpp::DestroyControl` 调用清空目标控件 `m_cCallbacks`。
- **回调内自毁安全边界（第 3/4 轮评审收窄精确化）**：只承诺“经 `ControlImpl::dispatchToChild` 派发的引擎事件回调（通过 `Control::SetCallback` 注册）内、对**回调所属控件自身**调用 `Control::Destroy()`”不崩溃、无悬空捕获/Binding 槽；**属性/API 触发回调**（如 `SetInt("selected-index")` → selection-changed、文本变化回调等）、`Bench::handleEvent` 的 Tab 拦截→`handleTabKey` 路径、宿主 C++ handler（如 `Button::m_onClick`/`ListView::m_onItemClick`）内自毁、直接调用 `Control::handleEvent` 以及销毁非回调所属控件仍属调用方责任，宿主应延迟到 API 返回/下一帧事件再销毁；文档与测试按此边界执行。核心直接测试可使用 `setCallbackProperty` 注册的引擎 C 回调与 `UICornerstone_DestroyControl`/`removeControl` 验证同一 `dispatchToChild → fireCCallback` 派发与清表机制；该测试夹具不扩大对外承诺（仍排除属性/API 回调、宿主 C++ handler、直接 `handleEvent` 等）。

## 4. 关键设计决策

### 4.1 缓存命中判定与失效处理（方案选择）

| 方案 | 做法 | 优点/缺点 | 结论 |
|---|---|---|---|
| A | 命中时仅加 `existing->alive` 检查；死状态直接删缓存并新建 `ControlState` | 改动最小，修复复用场景；但旧句柄未复用就调用 `FromHandle` 时会新建“alive=true”的虚假有效包装，且旧状态过期/非 Binding 销毁残留回调可能仍泄漏 | 不作最终方案 |
| B | 命中存活且同实例直接返回；命中失效（`!alive` 或 weak 过期）时删缓存（不触碰 `callbackUserData`）；若 `fnDebug_ValidateHandle` 可用且返回 0，返回空 `Control`（不复活旧句柄）；返回 1 则说明地址已被实例新控件复用，继续创建全新状态；存活但异实例保持原语义直接新建 | 同时解决复用/旧句柄无效；不破坏 T10；`DebugValidateHandle` 缺失时按“删缓存并新建”回退，旧 DLL 仍尽量恢复新控件；回调槽仅由 `Destroy` 安全清理，避免 weak 过期但控件存活时误清导致悬空 `userData` | **选定** |
| C | 在句柄中增加代际编号，由核心分配新 token | 彻底区分 ABA；但改动 C ABI/核心/所有调用点，超出本 CR 范围 | 排除（可作后续独立 CR） |
| D | 取消 `liveControls` 缓存，每次返回新 `ControlState` | 简单但破坏多个包装共享 `alive` 的失效语义，且每次工厂/Find 分配新状态；与既有设计/T10 不兼容 | 排除 |
| E | 每次 `FindControl/FromHandle` 都调用 `DebugValidateHandle` | 增加热路径 C ABI 调用；T10 期望 owner `FromHandle(childHandle)` 为有效包装（owner 不拥有 child 句柄）会被破坏；地址复用仍返回 1 无法区分代际 | 排除 |

### 4.2 `MakeControlWithInstance` 目标算法

```cpp
Control UICornerstone::MakeControlWithInstance(UIInstance actualInstance, UIControlHandle h) {
    if (!h || !actualInstance) return Control();
    auto it = m_impl->liveControls.find(h);
    if (it != m_impl->liveControls.end()) {
        auto existing = it->second.lock();
        if (existing && existing->instance == actualInstance && existing->alive)
            return Control(std::move(existing));      // 正常存活缓存：保持共享状态/T10 兼容
        const bool staleOrExpired = !existing || !existing->alive;
        m_impl->liveControls.erase(it);
        if (staleOrExpired) {
            auto& api = Dyn::API();
            // 若旧句柄当前不再属于实例（未被新控件复用），返回无效 Control，避免复活死句柄
            if (api.fnDebug_ValidateHandle && api.fnDebug_ValidateHandle(actualInstance, h) == 0)
                return Control();
            // 注意：此处不清 callbackUserData[h]——weak 过期不等于引擎控件已销毁，
            // 宿主可能已丢弃包装但控件仍存活且持有已注册回调（引擎保存 slot.get() 裸指针），
            // 误清会造成悬空 userData；回调槽统一由 Control::Destroy 清理（见 §4.3）
        }
        // existing 存活但 instance 不同：保留既有替换语义（T10 GetFocusedEditInfo 等），继续建新状态
    }
    auto state = std::make_shared<ControlState>();
    state->instance = actualInstance;
    state->handle = h;
    state->ownerImpl = m_impl.get();
    m_impl->liveControls[h] = state;
    return Control(std::move(state));
}
```

行为说明：

1. **正常路径不变**：存活 + 同实例缓存命中直接返回，`Control` 拷贝仍共享 `ControlState`，`Destroy` 对所有拷贝生效。
2. **销毁后地址复用**：旧 `ControlState` 仍在宿主（强引用）→ `lock()` 成功但 `alive=false`；删除缓存；`fnDebug_ValidateHandle(actualInstance, h)` 对“新控件复用地址”返回 1 → 创建全新 `ControlState`，新 `Control.IsValid()` 为真，属性/操作指向新控件。
3. **旧死句柄未复用**：`fnDebug_ValidateHandle` 返回 0 → 不创建虚假存活包装，`FromHandle(oldHandle)` 返回无效 `Control`；不在此路径访问/清理回调槽。该无效判定只在缓存命中失效项（`staleOrExpired`）的**首次查询**发生一次：返回前已 `erase(it)`，宿主随后再次对同一已销毁且未复用句柄调用 `FromHandle` 会进入无缓存路径、按既有行为新建 `ControlState` 且不再调用 `DebugValidateHandle`（为保持 T10/热路径语义，本 CR 不改变无缓存路径；彻底杜绝僵尸包装需句柄代际 token，属后续独立 CR；见 §8.5）。
4. **weak 过期（无旧包装强引用）**：可能只是包装全部释放而引擎控件仍存活（且可能仍注册着回调槽），或控件已销毁/地址被复用；清缓存后用 `DebugValidateHandle` 判定当前是否拥有该句柄：仍拥有（1）则新建状态（不清回调槽，保持既有回调存活）、未拥有（0）返回无效；不改变正常新句柄路径（无缓存项时不检查、不额外调用 C ABI，保持 T10 的 `FromHandle(childHandle)` 行为，亦不改变上条所述“erase 后再次查询无缓存路径不校验”的限制）。
5. **旧 DLL 缺 `fnDebug_ValidateHandle`**：`staleOrExpired` 时跳过无效判定，删除旧缓存并创建新状态（保证复用场景修复；极端旧 DLL 下 `FromHandle` 死句柄可能得到 alive 包装，属兼容性降级，见 §8）。无论符号是否存在，均不在本函数清理 `callbackUserData`。
6. **实例不同**：存活但 `existing->instance != actualInstance` 时按既有逻辑替换缓存并新建状态；不清理 `callbackUserData`（可能属于另一实例/既有语义），后续旧状态 `Destroy` 的清理按 §4.3 的 `(UIInstance, handle)` 复合键隔离，不会清理其他实例的槽。

### 4.3 `Control::Destroy` 回调槽清理与执行中自毁安全

**回调槽表按 `(UIInstance, UIControlHandle)` 复合键隔离**：`Impl::callbackUserData` 改为
`unordered_map<UIInstance, unordered_map<UIControlHandle, vector<shared_ptr<BindingCallbackSlot>>>>`
（或等价复合键），`SetCallback` 以 `(m_state->instance, m_state->handle)` 登记、`Destroy` 只取/清理
`(m_state->instance, m_state->handle)` 对应表项。这样同一 `Impl` 内 owner/child 不同实例即使使用相同
裸 `UIControlHandle`（T10 `FromHandle`/`GetFocusedEditInfo`）也不会互相清除回调槽，避免引擎持有悬空
`slot.get()` 的 UAF。正常销毁只清理真正被销毁的实例句柄槽；跨实例旧包装 `Destroy()` 不会触碰 child 槽。
（不再依赖“缓存是否指向本状态”的脆弱守卫；`Destroy` 的 `m_state->alive` 防重入仍保留。）

**回调执行中自毁/重入安全**：`Control::SetCallback` 的用户 lambda 可能在回调内调用自身 `Control::Destroy()`；
若同步析构正在执行的 `EventCallback` 对象，会析构 `CallbackThunk` 调用栈上的 `std::function`/捕获对象（UAF）。
内部槽升级为：

```cpp
struct BindingCallbackSlot {
    std::function<void(const Event&)> cb;   // EventCallback
    UICornerstone::Impl* owner = nullptr;
    int  activeCalls = 0;
    bool retired = false;
};
```

- `SetCallback` 创建 `shared_ptr<BindingCallbackSlot>`，设置 `owner=impl`，存入
  `callbackUserData[m_state->instance][m_state->handle]`，把 `slot.get()` 作为 C 回调 `userData`。
- `CallbackThunk` 将 `userData` 转回 `BindingCallbackSlot*`，用 RAII guard：
  ```cpp
  ++slot->activeCalls;
  try { slot->cb(Event(event)); }
  finally-like guard: --slot->activeCalls;
      if (slot->owner && slot->retired && slot->activeCalls == 0)
          slot->owner->reapRetiredCallbacks();   // 此后不得再访问 slot
  ```
  guard 在正常/异常展开均递减；只有 `retired && activeCalls == 0` 的槽被回收，嵌套回调/多事件槽按各自
  `activeCalls` 计数；`reapRetiredCallbacks()` 仅回收满足 `retired && activeCalls==0` 的项：遍历 `retiredCallbacks`
  时用 swap-pop 将待释放项移入局部 `toRelease` vector，待遍历结束后再清空 `toRelease`（lambda 捕获析构可能重入
  Binding 调用，不能在遍历 `retiredCallbacks` 时直接释放导致迭代器失效/重入修改）；guard 在调用 reap 后不再访问 slot。嵌套
  回调按各自 `activeCalls` 计数，仅最后一个调用退出后回收。
- `Control::Destroy()` 流程（伪代码）：
  ```cpp
  void Control::Destroy() {
      if (!m_state || !m_state->alive || !m_state->instance || !m_state->handle) return;
      const UIInstance inst = m_state->instance;
      const auto h = m_state->handle;
      auto* impl = ownerOf(*m_state);
      // 引擎销毁（派发栈中目标控件由 ControlImpl::dispatchToChild 的 shared_ptr 保活，见下）
      UICornerstone::Dyn::API().fnDestroyControl(inst, h);
      m_state->alive = false;   // 回调内后续绑定操作立即 no-op
      if (impl) {
          auto slots = impl->takeCallbackSlots(inst, h);  // 取出并 erase (inst,h) 表项
          for (auto& slot : slots) {
              if (!slot) continue;
              if (slot->activeCalls > 0) {                // 当前在回调栈上：延迟释放
                  slot->retired = true;
                  impl->retiredCallbacks.push_back(std::move(slot));
              }
              // activeCalls==0：slot 随局部 vector 析构立即释放
          }
      }
  }
  ```
  其中 `takeCallbackSlots(inst,h)` 取出并 erase 内层 `(inst,h)` 表项；若该 `inst` 内层 map 变空，同时 erase 外层 `UIInstance` 表项（避免多子视口/多实例下空实例项残留）；`reapRetiredCallbacks()` 定义见上。
- 回调内 `Destroy()` 后：`ControlState.alive=false`，旧 `Control`/拷贝属性/`SetCallback` 立即 no-op；正在执行的
  `cb` 及捕获对象保持存活到回调返回，随后 guard 触发 reap 释放；同 handle 其他非活动事件槽已随 `takeCallbackSlots`
  局部 vector 释放；不同实例槽不受影响。
- **引擎回调内销毁安全边界（纳入核心最小修复，仅覆盖事件派发路径）**：现有引擎仅普通子控件循环有
  `childrenCopy` 强引用快照；`onlyChild` 分支（`src/ControlBase.cpp:563-579`）和 captured child 分支
  （`:596-609`，`cap` 裸 `Control*`）在快照前/无快照直接调用 `handleEvent`，且 `onlyChild`/普通循环在回调返回后
  还会把目标写回 `m_capturedChild`/`consumedChild`。若目标 MouseDown/MouseUp 的 Binding 回调内自毁：
  `DestroyControl -> parent->removeControl` 已 `clearMouseCapture`，但返回后捕获写回会把即将释放的对象重新写回
  `m_capturedChild`，造成后续 Move/Up UAF（如 ListView `item-click` 在 MouseDown 触发）。因此本 CR 纳入
  `ControlImpl::dispatchToChild` 最小修复：
  - **目标派发期保活**：`onlyChild` 与 captured child 派发前以 `shared_ptr` 保活目标（`auto* impl = dynamic_cast<ControlImpl*>(target); std::shared_ptr<ControlImpl> hold; try { if (impl) hold = impl->shared_from_this(); } catch (const std::bad_weak_ptr&) {}`，失败降级不保活；普通子控件循环已有 `childrenCopy` 快照可复用）；目标回调返回后/派发栈返回前对象不析构；
  - **返回后捕获/consumed 写回校验**：派发前记录目标是否为当前 `m_children` 成员；`handleEvent` 返回后若目标已被摘除
    （`DestroyControl`/`removeControl`/`RemoveChild`）则保持捕获清除，不再写 `m_capturedChild = target`，`consumedChild`
    置空/不返回失效指针；仅当目标仍在当前父 `m_children` 中（`onlyChild` 的现有调用方 TabControl 槽均通过 `addControl` 挂为子控件）时才按既有逻辑回写捕获/consumed；外部未挂树 `onlyChild` 不作为当前契约，若未来引入需另定生命周期协议。
    该规则适用于 `onlyChild`、captured child 与普通子控件循环（`if (isDown) m_capturedChild = it->get()` 前检查）；
  - **DestroyControl 清理引擎 C 回调表**：`UICornerstone_DestroyControl` 在成功摘除/销毁目标前调用新增的
    `ControlImpl::clearAllCallbacks()`（清空 `m_cCallbacks`），保证控件对象即使因派发栈 `shared_ptr`/保活池暂未析构，
    后续 `fireCCallback` 也不会调用已释放的 Binding `slot*`（覆盖宿主 C++ handler `m_onClick` 内先 Destroy 再
    `fireCCallback` 的悬空 userData 场景；不改变回调触发时序/正常语义）；
  - `ControlImpl` 既有 `enable_shared_from_this` 复用；不改事件路由/返回值；补 Button MouseUp captured 自毁（事件路径）、
    TabControl `onlyChild` 槽 MouseDown 自毁（验证捕获不写回）、ListView `item-click` MouseDown 自毁后继续发送
    MouseMove/MouseUp 无崩溃无悬空捕获回归；StatusBar 槽走普通 `dispatchToChild` 不属 `onlyChild` 路径（措辞/测试修正）。
- **明确不承诺/不支持**：属性/API 同步回调（如 `SetInt("selected-index")` → `fireSelectionChanged`、`notifyTextChangedOnce`）
  或宿主 C++ handler 内调用 `Control::Destroy()` 的引擎对象生命周期仍属既有调用方责任（`DestroyControl` 可能在属性调用栈
  中途释放对象）；宿主应通过延后事件/下一帧再销毁。本 CR 对这些路径只保证不引入新的 Binding 槽悬空（`DestroyControl`
  清 `m_cCallbacks` + Binding 活动槽延迟释放），不将其列为安全验收承诺。
- 重复 `Destroy()` 由 `m_state->alive` 守卫直接 no-op，不触碰地址复用后的新控件或其它实例槽。
- **为什么不在 `MakeControlWithInstance` 清回调槽**：`weak_ptr` 过期仅说明该 Impl 暂无 `Control` 包装强引用，
  不代表引擎控件已销毁（宿主可丢弃包装但控件仍存活，回调槽中的 `slot.get()` 仍被引擎 C ABI 回调表引用）；若按
  过期清理会使引擎持有悬空 `userData`。回调槽只在 `Destroy()`/Impl 析构释放；复合键保证实例隔离。
- **回调解绑/重绑边界**：`SetCallback(event, nullptr)` 仅向引擎解绑，不改变既有槽存储；按事件替换/解绑释放不在本 CR 扩展。

### 4.4 `SetCallback` 与回调槽边界

- 本 CR 保持 `Control::SetCallback(event, callback)` 公共签名与事件语义；内部槽升级为按 `(instance, handle)` 隔离的 `BindingCallbackSlot`（`activeCalls`/`retired`/`owner`），传 `slot.get()` 给 `fnSetCallback`；`Control::Destroy` 只清 `(instance, handle)` 项，通过活跃计数与 `retiredCallbacks` 延迟释放执行中的槽（见 §4.3）。
- 回调触发语义不变（`CallbackThunk` → `EventCallback`）；`SetCallback(event, nullptr)` 仍只向引擎解绑，不改变既有槽存储；不扩展旧槽的逐事件替换清理（避免影响当前多事件/重绑行为）。
- 正常 `Destroy()` 路径下地址复用不会继承旧回调槽；新控件 `SetCallback` 向已清空的 `(instance, handle)` 表项重新登记（非 Binding 销毁残留见 §8.4(c)）。
- 回调内 `Destroy()` 后（仅事件派发路径的 Binding 回调范围）：旧 `Control`/拷贝立即 `IsValid()==false`、后续 `SetCallback`/属性操作 no-op；引擎 `fnDestroyControl` 被调用一次；当前回调返回并触发 guard/reap 后槽与捕获对象释放（可观测 token `use_count` 回落）；核心 `dispatchToChild` 目标 `shared_ptr` 保活 + 捕获写回校验确保返回后无 UAF/悬空捕获；`DestroyControl` 清空 `m_cCallbacks` 确保后续 `fireCCallback` 不调用已释放槽。
- 属性/API 回调或 C++ handler 内自毁不在保证范围（见 §3.2/§8.7）；Binding 文档明确提示延后销毁。

## 5. 影响范围与代码改动清单（实施阶段）

| 文件 | 改动 |
|---|---|
| `binding/src/UICornerstone.cpp` | `MakeControlWithInstance` 按 §4.2 修改（死/过期缓存删除、`Debug_ValidateHandle` 辅助判定、保留存活异实例替换语义；不清理回调槽）；无需公共头变化 |
| `binding/src/Control.cpp` | `Control::Destroy` 按 §4.3 按 `(instance,handle)` 取出并清理回调槽（活动槽延迟回收）；`CallbackThunk`/`SetCallback` 改用 `BindingCallbackSlot` 活跃计数/复合键/延迟回收；不改其他属性/操作路径 |
| `binding/src/Impl.h` | 内部类型升级：`BindingCallbackSlot` 定义、`callbackUserData` 改为 `(UIInstance, UIControlHandle)` 复合键表、`retiredCallbacks`、`takeCallbackSlots(instance,handle)` 与 `reapRetiredCallbacks()` 声明/实现（内部头，不进公共 API） |
| `include/ControlBase.h` | 仅在 `ControlImpl` 中增补内部成员函数 `void clearAllCallbacks();` 声明（实现于 `src/ControlBase.cpp`，仅供 `DestroyControl` 调用；不新增数据成员/不改类布局/公共 ABI） |
| `src/ControlBase.cpp` | 最小核心修复：`dispatchToChild` 的 `onlyChild`/captured child（及普通循环复用）持有目标 `shared_ptr` 至派发栈退出；`handleEvent` 返回后校验目标仍附着才回写 `m_capturedChild`/`consumedChild`；实现 `clearAllCallbacks()`（清空 `m_cCallbacks`，仅供 DestroyControl）；不改事件语义/API |
| `src/UICornerstoneAPI.cpp` | `UICornerstone_DestroyControl` 成功摘除/销毁目标前调用 `ctrl->clearAllCallbacks()`，清空引擎 C 回调表防止对象保活期间悬空 `userData`；不改其他逻辑/返回值 |
| `binding/include/Control.h` | 公共声明不变（不新增/不改字段；最多注释，不改 `ControlState`/`EventCallback` 布局） |
| `test/test_release_binding_probe.cpp` | 新增 Binding 生命周期回归测试（见 §6）；保持既有 102 条断言与 T10 路径 |
| `test/test_listview.cpp` | 新增核心直接断言（§6.1 第 8 项）：ListView MouseDown 引擎 C 回调内 `DestroyControl`/`removeControl` 自毁后父 `getMouseCapturedChild()==nullptr`、后续 Move/Up 不崩溃；`clearAllCallbacks` 钩子 C++ 挂树/保活后 `DestroyControl` 再 `fireCCallback` 不触发 |
| `test/test_tabcontrol.cpp` | 新增核心直接断言（§6.1 第 8 项）：TabControl onlyChild ListView（`header-height=0`，依赖 CR29002 先落；或改用 `setMode(ListView::Mode::Single)`/增大 TabControl 字号使槽内行可命中）MouseDown 引擎 C 回调内 `setTabLeadingControl(0,nullptr)` 返回后附着校验/不写回捕获；直接 `dispatchToChild(event,nullptr,rawChild)` 重置最后强引用的 onlyChild 目标保活（回调内 `weak.expired()==false`、返回后过期） |
| `docs/appendix/binding.html`、`docs/cpp-binding.html`、`README.md` | 更新 `Destroy()`/`IsValid()` 生命周期说明与测试计数（详见 §7） |
| `design/CppBinding_Design.md`、`design/CppBinding_UserManual.md` | `CppBinding_Design.md` 刷新 §5.6.1/§5.7.1/§5.7.3/§5.9 生命周期/回调表设计（含旧 `MakeControl`/`Destroy` 伪代码与 `callbackUserData` 单键描述）；`CppBinding_UserManual.md` 刷新 §13.2 Destroy/Control 生命周期与 §13.3 回调安全说明（详见 §7） |
| `release/`、设计器 `subModules/UICornerstone/` | 实施验收通过后经 `make_release` + 交付通道同步（仅 release 交付，不改设计器其他目录） |

不修改：C ABI 头/布局 schema/PropertyNames/其他控件；核心仅 `include/ControlBase.h` 新增 `ControlImpl::clearAllCallbacks()` 声明、`src/ControlBase.cpp` 的 `dispatchToChild` 目标 `shared_ptr` 保活/捕获写回与 `clearAllCallbacks()` 实现、`src/UICornerstoneAPI.cpp::DestroyControl` 调清回调表；不新增导出符号/不改类布局。

## 6. 自动化测试与验收计划

### 6.1 扩展现有 `test/test_release_binding_probe.cpp`（Release 头 + `UICornerstoneBinding`）

在现有 102 条断言后新增 CR20261229001 用例（以真实 SDL3 隐藏窗口实例运行；`timeout 90 ./test_release_binding_probe.exe`）：

1. **销毁后地址复用回归**（覆盖 Button 与 ColorPicker 两类）：
   - 创建控件 A，保留 `std::vector<Control> staleWrappers` 强持有 A 的拷贝（模拟设计器跟踪表）；`Destroy()` 后断言 `A.IsValid()==false`；记录 raw handle `H`。
   - 循环创建同类型新控件（保留旧包装不释放）；每次断言新控件 `IsValid()` 为真、`GetType()` 正确、属性 roundtrip（如 Button `SetString(caption)` 后 `GetString` 一致 / ColorPicker 颜色属性读写）成功。
   - 断言循环中观察到 `new.Handle() == H`（同地址复用）；对该复用控件再次断言属性读写/设置有效（修复前此包装返回旧死状态，断言必然失败）。
   - 保留旧包装直到测试结束，确保旧 `weak_ptr` 锁成功路径被实际覆盖。
2. **旧包装重复 `Destroy()`、地址复用隔离与 T10 跨实例回调隔离**：
   - 地址复用后对新控件绑定回调（捕获 `shared_ptr` token 或计数）；再调用旧包装 `Destroy()`，断言新控件仍 `IsValid()`、属性不变、回调槽 token 引用计数未下降。
   - **T10 跨实例隔离分支**：在既有 T10 场景中保留 owner 缓存旧状态 `staleOwner`（`alive=true`），给 child 实例的 `childInfo.control` 设置回调（捕获 token）；调用 `staleOwner.Destroy()`（owner 对 child 句柄的 `fnDestroyControl` 为安全 no-op），断言 child 控件仍 `IsValid()`、token 仍由 child `(instance,handle)` 槽持有且 child 属性正常——验证复合键隔离不会误清其他实例槽。
   - 地址复用循环每轮新建控件断言后销毁该新包装（旧包装仍保留在 `staleWrappers` 强持有集合）；在有界次数（如 64/256）内断言至少观测到一次 `Handle()==H`（未观测则 FAIL，提示分配器行为变化）。
3. **实例/回调槽隔离（修复跨实例误清漏洞）**：
   - **weak 过期但控件存活**：创建带 id 的 Button A（`SetControlId` 或布局 id），设置回调 lambda 捕获 `shared_ptr` token（不捕获 Control），释放所有 Control 包装使 `liveControls` weak 过期；调用 `ui->FindControl(id)` 重新获取包装，断言创建有效状态、token 仍被槽持有（未误清），通过真实点击事件触发原回调成功（回调仍有效、无悬空）；之后显式 `Destroy()` 释放槽并 token 回落。
   - **T10 同 Impl 跨实例隔离（真实命中复合键）**：用子视口 EditBox 聚焦后取 `childInfo = ui->GetFocusedEditInfo()`——其 `control` 状态由 owner `ui` 的 `Impl` 创建但 `instance=child`（槽存于 owner Impl 的 `(childInst,handle)` 键；不要用独立 `vp` wrapper 的 Impl，否则测不到复合键）。两场景均先执行：给 `childInfo.control` 设置回调捕获 token；随后调用 `Control ownerW = ui->FromHandle(childInfo.control.Handle())`，因缓存中 child 状态仍存活且 `instance` 不同，走“存活异实例替换”分支，在 owner Impl 缓存创建 `(ownerInst,handle)` 状态 O（此时勿在 cache 已指向 O 且无既有 owner 包装时再调 `FromHandle` 期待 O——那会命中 weak/死项按 §4.2 校验返回无效；owner 状态由首次调用返回的 `ownerW` 持有）。
     * 场景 A（owner 状态 O 存活时 Destroy）：保持 childInfo 存活；调用 `ownerW.Destroy()`（owner 不拥有 child handle，`DestroyControl` no-op）；断言 `childInfo.control` 仍 `IsValid()`、token 仍被 `(childInst,handle)` 槽持有、child 属性读取正常；最后对 `childInfo.control.Destroy()` 清理 child 槽，断言 token 回落/失效。
     * 场景 B（child 包装 weak 过期后 owner 状态 Destroy）：在创建 `ownerW` 后释放 `childInfo` 及所有 child 包装强引用（child 控件仍存活；缓存已指向 owner 状态 O，child 状态 weak 过期但 `(childInst,handle)` 回调槽存在）；调用 `ownerW.Destroy()`；断言 child 控件仍存活、token 仍被 `(childInst,handle)` 槽持有；通过 `ui->GetFocusedEditInfo()` 重新取得 child 包装（`DebugValidateHandle(childInst,h)==1` 重建状态）并触发/清理验证槽仍可用（完成后销毁 child 包装清理该键）。
4. **回调注册表释放**：
   - 创建控件，设置回调 lambda 捕获 `std::shared_ptr<int>` token 且捕获自身 `Control` 拷贝；断言 `token.use_count() >= 2`（本地 + 槽）。
   - `Destroy()` 后断言 `token.use_count() == 1`（槽已释放、捕获的 `Control` 已释放）；`IsValid()==false`。
   - 可再验证多事件（如 `"click"` + `"mouse-enter"`）绑定后销毁同样释放。
   - **回调内自毁/重入（仅事件派发路径 Binding 回调）**：
     * **Button MouseUp captured 路径**：创建 Button（及多事件槽场景），在 `"click"` 回调 lambda 内调用捕获的自身 `Control::Destroy()`（返回前再试属性访问/重复 Destroy 断言 no-op）；通过真实队列 `MouseDown`（Button 被 parent 捕获）→ `MouseUp`（走 captured child 分支触发 `"click"`）及帧循环；断言不崩溃、回调进入一次、`IsValid()` 回调后 false、引擎对象在派发栈返回前保活、token 在回调返回/reap 后回落；同 handle 其他事件槽一并释放/不再触发。
     * **MouseDown 回调自毁不写回悬空捕获（Binding probe 可观测断言）**：ListView `"item-click"` 在 MouseDown 触发；Binding 回调内自毁 ListView（放在 Panel/父容器中）；随后继续注入 MouseMove/MouseUp 并触发其他控件事件；断言不崩溃、无事件再命中已销毁控件、无异常输出。TabControl `onlyChild` 路径使用槽控件 ListView（`leadingControl`/`trailingControl` 放 ListView，且设置 `header-height=0` 或增大 TabControl 字号以保证约 18px 槽内可见行可命中；item-click 在 MouseDown 触发；避免 Button 默认 MouseUp 才 click 覆盖不到 onlyChild 捕获写回）并在其 Binding `"item-click"` 回调内自毁该槽控件；随后注入 MouseUp/MouseMove 断言不崩溃、绑定回调计数保持 1（不再触发），不额外断言 TabPage 仍持有槽对象时引擎事件不再派发。`getMouseCapturedChild()` 未通过 C ABI 导出且 probe 不包含核心头（避免 `class Control` 重定义）——核心直接断言放在 §6.1 第 8 项标准 C++ 测试；Binding probe 通过连续事件无崩溃/回调不再触发验证。
     * StatusBar 槽走普通 `dispatchToChild` 非 `onlyChild` 路径，回归其正常回调不回归（不列作 onlyChild 分支测试）。
     * 属性/API 回调边界：验证正常 `SetInt("selected-index")`→selection-changed 回调仍触发（不销毁）；属性/API 回调内自毁不做安全承诺/不做回归（文档明确延后销毁）。
5. **缓存命中 stale 旧死句柄首次不复活**（`DebugValidateHandle` 可用）：
   - 创建控件 A，保存 raw handle H；`Destroy()`（不新建控件）；首次调用 `ui->FromHandle(H)` 命中 stale 缓存项，断言返回空/无效 `Control`（`IsValid()==false`）且缓存项已删除。
   - 再次调用 `ui->FromHandle(H)` 进入无缓存路径（本 CR 不改变、不调用 `DebugValidateHandle`），不将“第二次仍返回无效”作为验收断言；文档（§7）与 §8.5 明确该限制及后续代际 token 方向。
6. **`fnDebug_ValidateHandle` 缺失回退**：
   - 临时保存并置空 `Dyn::API().fnDebug_ValidateHandle`（沿用现有 DynamicApi 缺符号注入模式，finally 恢复）；重复“销毁+地址复用”循环，断言新控件仍有效且属性正常；恢复后执行其余断言。
7. **既有 T10 多视口回归**：保持通过（owner `FromHandle(childHandle)` 仍 `IsValid`；`GetFocusedEditInfo` 返回 child 实例新状态；既有测试不动）。
8. **核心直接断言（标准 C++ 测试，扩展 `test/test_listview.cpp`、`test/test_tabcontrol.cpp`）**：
   - **ListView MouseDown 自毁（引擎 C 回调路径）**：在已创建/挂树 ListView 上用 `setCallbackProperty(PropertyNames::kEventItemClick, cb, userData)` 注册引擎 C 回调（不使用 C++ `setOnItemClick`/`m_onItemClick`，与 Binding 经 `fireCCallback` 的事件派发路径及 §3.2 安全承诺一致）；回调内调用 `UICornerstone_DestroyControl`/父 `removeControl` 摘除自身并释放其余强引用；断言不崩溃、随后父 `getMouseCapturedChild()==nullptr`，继续发送 MouseMove/MouseUp 不崩溃；验证 captured/普通派发返回后不写回悬空捕获。
   - **TabControl onlyChild 自毁与返回后附着校验**：`setTabLeadingControl` 挂 `header-height=0` 的 ListView（约 18px 槽可命中行；该 `header-height=0` 依赖 CR29002 先落，若单独实施 CR29001 改用 `setMode(ListView::Mode::Single)` 或增大 TabControl 字号使槽内数据行可命中），用 `setCallbackProperty(PropertyNames::kEventItemClick, cb, userData)` 注册引擎 C 回调（非 `setOnItemClick`）；回调内调用 `tab->setTabLeadingControl(0, nullptr)` 摘除并重置 TabPage 槽共享引用。注意 `TabControl::handleEvent` 的局部 `slotCtl` 会保活至本次返回，故此用例验证 onlyChild 返回后附着校验/不写回捕获：断言回调返回不崩溃、`getMouseCapturedChild()==nullptr`、后续 Move/Up 正常。
   - **onlyChild 目标 `shared_ptr` 保活（直接调用 `dispatchToChild`）**：在核心 C++ 测试中创建挂树子控件，除父容器外测试侧仅保留唯一强引用 `shared_ptr<Control> child`，并保存裸 `rawChild = child.get()`、`std::weak_ptr<Control> weak = child` 与析构计数；通过 `setCallbackProperty` 注册引擎 C 回调；测试直接调用 `parent->dispatchToChild(event, nullptr, rawChild)` 进入 onlyChild 分支；在 MouseDown 回调内先 `parent->removeControl(child)` 摘除（父容器释放其引用）再 `child.reset()` 释放测试唯一外部强引用，回调内立即断言 `weak.expired()==false` 且析构计数仍为 0（证明派发栈持有目标保活）；`dispatchToChild` 返回后断言 `weak.expired()==true`、析构计数为 1、`getMouseCapturedChild()==nullptr` 且无崩溃。
   - **`clearAllCallbacks` 保护（落在 `test/test_listview.cpp`）**：使用 C++ 创建并挂树控件（挂入 `g_uiInstance` 的 bench/父容器确保 `ownsControl` 为真且可取 `shared_from_this()`），额外持 `shared_ptr` 保活；`setCallbackProperty("test", cb, userData)` 后调用 `UICornerstone_DestroyControl(g_uiInstance, ...)`，再对仍存活对象调用 `fireCCallback("test", ...)`；断言回调计数为 0 且不崩溃（C 回调表已清空，不访问悬空 userData）。

### 6.2 运行矩阵与验收门禁

- 先 SDL3 Debug：在 `build/sdl3/test/Debug` 下运行 `timeout 90 ./test_release_binding_probe.exe`（该探针自建隐藏窗口、不依赖 run loop；新增断言全 PASS；记录最终 pass/fail 计数更新 README/设计实施记录）。
- 随后 SFML/raylib Debug（该探针硬编码 sdl3 后端，按既有口径仅构建并运行 SDL3；Binding 静态库本身三后端构建通过即可）及 SDL3 Release（release 交付头同源）复跑。
- **全量回归路径说明**：`testing_scripts/run_regression.sh` 当前硬编码扫描 `build/test/Debug`，而实际 SDL3 构建树为 `build/sdl3/test/Debug`；验收在 `build/sdl3/test/Debug` 执行等价全量 `test_*.exe auto=5` 扫描并保存日志（确认 `test_release_binding_probe`、`test_cr_component_package` 等目标 PASS），不虚称脚本自动扫描新树；若实施时同步给脚本增加可选构建目录参数（保留默认兼容），需一并验证脚本输出。
- tools ctest Debug/Release 79/79 不回归（未改 validator；核心仅改 `include/ControlBase.h` 声明、`ControlBase.cpp` 派发保活/捕获回写与 `clearAllCallbacks()`、`DestroyControl` 清回调）。
- 交付流程：`build_scripts/make_release.bat` 更新 `release/`（Binding 源码/文档/头同步），`python testing_scripts/check_release_headers.py` PASS（PropertyNames 不变仍 803），同步设计器 `subModules/UICornerstone/` 并复查；同步核对 `design/CppBinding_Design.md`（§5.6.1/§5.7.1/§5.7.3/§5.9 全文件检索 `callbackUserData`、旧 `MakeControl`/`Destroy` 伪代码及旧“仅保留最新回调/vec.clear”描述）与 `design/CppBinding_UserManual.md` §13.3 已替换为准确语义。

## 7. 用户手册与文档更新计划

- `docs/appendix/binding.html`：
  - `Control::Destroy()` 行补充：销毁控件并释放该句柄在 Binding 回调注册表中的所有 lambda 槽；销毁后重复调用 no-op；地址复用不会返回已销毁状态。
  - `Control::IsValid()` / 生命周期说明补充：`Control` 为共享状态代理；`Destroy()` 后原包装及拷贝保持失效，新控件在原地址重建时获得独立新状态；`FromHandle` 传入已销毁且未被复用的旧句柄时，在该句柄仍命中失效缓存项的首次查询返回无效 Control（`DebugValidateHandle` 可用时）；缓存项删除后的再次查询按既有“无缓存路径”不校验，宿主不应持续复用旧句柄。
- `docs/cpp-binding.html`：在 Control 使用/生命周期说明处加入简短的销毁与回调捕获注意（不要在 `Destroy` 后依赖旧包装；回调槽随销毁释放；如需长期持有裸句柄请注意生命周期）；明确回调内自毁边界：仅 `ControlImpl::dispatchToChild` 派发的引擎事件回调内、且仅对回调所属控件自身可安全 `Destroy()`；Tab 拦截（`handleTabKey`）、属性/API 同步回调、宿主 C++ handler、直接 `handleEvent` 与销毁非所属控件请在调用返回/下一帧再销毁。
- `design/CppBinding_Design.md`：刷新 §5.6.1/§5.7.1/§5.7.3/§5.9 等 Control 生命周期/回调表设计与回调自毁边界——单键 `callbackUserData` → `(UIInstance,handle)` 复合键 + `BindingCallbackSlot` 活跃计数/延迟回收、`MakeControlWithInstance` alive/`DebugValidateHandle`/复合键规则、`Destroy()` 清理、核心 `dispatchToChild` 保活/捕获回写与 `DestroyControl` 清 `m_cCallbacks`；统一改写全文件旧 `vec.clear()/仅保留最新一个` 伪代码与旧语义为准确语义：每次非空 `SetCallback` 向 `(instance,handle)` 槽表追加槽（同事件重复注册也追加）；同一事件重复注册时引擎 `m_cCallbacks[event]` 仅保存最新 userData，旧槽保留至 `Destroy()`；`SetCallback(event,nullptr)` 仅向引擎解绑、不释放旧槽；`Destroy()` 统一清理（活动槽在回调返回后回收）。
- `design/CppBinding_UserManual.md`：同步 §13.2 Destroy/Control 生命周期与 §13.3 回调捕获/自毁边界说明（仅 `dispatchToChild` 事件派发路径 Binding 回调自身安全；属性/API/C++ handler 请延后销毁）；并改写 §13.3 旧“同一控件重复 `SetCallback` 只保留最新回调（不堆积）”为准确语义：每次非空 `SetCallback` 都向 `(instance,handle)` 槽表追加（同事件重复注册也追加），重复注册同事件时引擎仅回调最新 userData，旧槽保留至 `Destroy()`，`SetCallback(event,nullptr)` 仅解绑引擎回调不释放旧槽，`Destroy()` 统一清理（活动槽在回调返回后回收）。
- `README.md`：更新 `test_release_binding_probe` 描述/实测断言计数（实施后填写实际值）。
- 不修改 `docs/schema/*`、`PropertyNames.h`、C ABI 文档；无新增 UI 截图（Binding 生命周期 + 核心事件派发生命周期修复，无控件外观变化）。

## 8. 兼容性、风险与已知限制

1. **C ABI/二进制兼容**：无 C ABI 头/导出符号/结构/类布局改动，无 ABI 破坏；核心仅 `include/ControlBase.h` 新增非虚内部成员 `ControlImpl::clearAllCallbacks()` 声明（不改类布局/vtable/公共 C ABI）、`src/ControlBase.cpp` 事件派发保活/附着校验与回调表清空实现、`src/UICornerstoneAPI.cpp::DestroyControl` 清目标 C 回调表；其余为 Binding 源码行为修正。
2. **旧 DLL 缺 `fnDebug_ValidateHandle`**：动态解析失败时缓存死项删除并直接新建状态（保证复用场景不失败）；该极端旧 DLL 下 `FromHandle` 旧死句柄的无效判定退化为旧行为，记录为兼容性降级。
3. **T10 跨视口语义**：存活但异实例缓存替换不调用 `DebugValidateHandle`，保留 owner `FromHandle(childHandle)` 可包装既有测试约定；仅 `staleOrExpired` 分支做句柄当前归属校验。
4. **非 Binding 销毁**：宿主若通过布局重载/父控件销毁使引擎释放控件而从未调用 Binding `Destroy()`，Binding 不会收到失效通知，且无句柄代际 token 可区分同一地址旧/新对象。风险：(a) 旧 `ControlState.alive` 仍为 true 且地址被新控件复用时，旧包装属性操作会落到新控件；(b) 缓存已被新状态替换或实例不同时，旧包装 `Destroy()` 调用 `fnDestroyControl(oldInstance,h)` 仍可能误销毁同地址同实例的新控件（复合键仅避免误清不同实例槽；同实例地址复用下旧包装 `Destroy()` 仍可能误销毁同键新控件并清掉其 `(instance,handle)` 回调槽/C 回调表，属不支持路径；彻底根治需句柄代际 token）；(c) 同一实例/句柄旧回调槽在非 Binding 销毁后可能残留至新状态显式销毁（`(instance,handle)` 同键）。要求宿主在布局重载/父销毁后重新获取 `Control`，并在销毁时使用显式 `Control::Destroy()`；彻底解决需核心句柄代际 token（本 CR 非目标）。当前设计器/宿主显式 `Destroy()` 路径已闭合。
5. **跨视口/过期缓存边界与重复查询限制**：`FromHandle(childHandle)` 在 owner wrapper 上首次调用（无缓存项/存活缓存）仍返回有效包装（保持 T10 既有行为）；但若缓存状态已销毁或 `weak_ptr` 过期，进入 `staleOrExpired` 分支后 `DebugValidateHandle(ownerInstance, childHandle)==0` 会返回无效 `Control`（旧实现会重新创建有效包装）。该无效判定只在缓存命中 stale 的首次查询发生一次；返回空时缓存项已被删除，之后再次 `FromHandle` 同一已销毁且未复用句柄进入无缓存路径、按既有行为不再调用 `DebugValidateHandle`（保持 T10 与热路径兼容；彻底保证需核心句柄代际 token 独立 CR）。跨视口场景应始终从拥有该控件的实例获取包装，或持有既有 `Control`。T10 既有测试（保留 `staleOwner` 至块结束）不受影响。
6. **回调重绑/解绑**：每次非空 `SetCallback(event, callback)` 仍向 `(instance,handle)` 槽表追加槽（同事件重复注册也追加）；同一事件重复注册时引擎 `m_cCallbacks[event]` 仅保存最新 userData，旧槽保留至 `Destroy()`；`SetCallback(event, nullptr)` 仅向引擎解绑、不释放旧槽；非活动槽在 `Destroy()` 立即释放，活动槽延迟到回调返回并退出派发栈后释放。未扩大本 CR 范围。
7. **回调内自毁边界（收窄口径）**：Binding 槽生命周期保证回调内 `Destroy()` 不析构正在执行的 lambda；核心最小修复仅在**`ControlImpl::dispatchToChild` 派发的引擎事件回调**（`onlyChild`/captured/普通循环）中、对**回调所属控件自身** `Destroy()` 有安全承诺（目标 `shared_ptr` 保活 + 返回后附着校验/捕获回写 + `DestroyControl` 清 `m_cCallbacks`）。**属性/API 同步回调**（如 `SetInt("selected-index")` 触发 selection-changed、文本变化回调等）、`Bench::handleEvent` 的 Tab 拦截→`handleTabKey` 路径、宿主 C++ handler（如 `m_onClick`/`m_onItemClick`）内自毁、直接调用 `Control::handleEvent`、销毁非回调所属控件或不持有控件强引用的路径**不在安全承诺内**，调用方应在 API 返回/下一帧事件后再 `Destroy()`；`docs/appendix/binding.html`/`docs/cpp-binding.html` 明确该边界。核心直接回归通过 `setCallbackProperty`/`UICornerstone_DestroyControl` 验证同一派发与清表机制，不扩大上述对外承诺。
8. **线程**：Binding 非线程安全模型不变；生命周期操作须在 UI 线程/调用方同步域内执行。
9. **测试地址复用观测**：回归测试依赖同类型堆分配在释放后复用地址；测试循环覆盖多次创建并断言复用被观测，在 Windows Debug/Release 及常用 allocator 下应显式失败若未覆盖（若未来 allocator 不复用，可改用测试钩子/独立 CR 评估）。
10. **其他临时 ControlState 创建点**：`UICornerstone.cpp` 的 TooltipProvider `ctx.control`（`:1554`）与 ActionThunk 回调参数（`:1684`）不经过 `MakeControlWithInstance`，其状态 `alive` 默认 true 且不入缓存；宿主仅应在回调期间使用，不应长期保存（否则外部销毁后同样存在地址复用/失效判定盲区）。本 CR 不改变这些路径，文档提示。
11. **`ownerImpl` 生命周期**：`Control::Destroy()` 清理槽需访问 `ControlState::ownerImpl` 指向的 `Impl`；`Control` 包装寿命不得超过所属 `UICornerstone` 实例（既有约定同样要求实例先于控件销毁）；宿主应先销毁/释放控件与回调，再析构 `UICornerstone`（或 `Shutdown`），文档明确。

## 9. 验收对照

| CR 需求 | 设计章节 | 验收方式 |
|---|---|---|
| 缓存命中检查 `alive`，死状态不复用，新建 ControlState；缓存命中 stale 首次查询旧死句柄返回无效（后续无缓存路径按既有行为，限制见 §8.5） | §4.1–4.2、§8.5 | `test_release_binding_probe` 地址复用 + FromHandle dead 首次用例 |
| 可叠加 `DebugValidateHandle` 校验旧句柄归属 | §4.2 | `FromHandle(raw dead)` 缓存命中 stale 首次返回无效；缺符号回退用例 |
| `Destroy` 清理 `callbackUserData`，lambda/Control 捕获释放；`dispatchToChild` 派发路径内“回调所属控件自身”自毁安全（其余路径延后销毁） | §3.2、§4.3–4.4 | token `use_count`、回调自毁重入（Button captured / ListView MouseDown / Tab onlyChild）、重复 Destroy、`(instance,handle)` 隔离、T10 回调隔离、边界文档/非支持路径说明 |
| 补 Binding 测试（复用 + 回调释放） | §6 | SDL3 Debug/Release probe + 全量回归 |
| 不改 C ABI/Action/既有事件语义（核心仅 `dispatchToChild` 派发目标保活/捕获回写 + `clearAllCallbacks()` + `DestroyControl` 清 `m_cCallbacks`） | §3.2、§5、§8 | 既有 102 断言/T10/三后端构建/全量扫描；回调自毁与核心直接断言回归 |

## 10. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1.0 | 2026-12-29 | 初稿：基于设计器 CR20261229001（设计器实测日志 + 只读源码核对）完成根因分析、缓存/Destroy/回调清理设计（含 `BindingCallbackSlot` 活跃计数与延迟回收；v1.3 已将自毁安全承诺收窄为仅引擎事件派发路径 Binding 回调，见 v1.3）、兼容性与测试/文档/发布计划；待独立文档检视与设计器/用户评审；未实施源码/测试/文档/release。 |
| v1.1 | 2026-12-29 | 吸收**第 1 轮独立文档检视**（结论：有阻塞问题；全局 3 阻塞 + 13 非阻塞，其中本 CR 2 阻塞）整改：统一 `MakeControlWithInstance` 不清理 `callbackUserData`（仅 Destroy 清理，避免 weak 过期但控件存活时引擎持槽裸指针悬空）；新增 `BindingCallbackSlot` 活跃计数/`retiredCallbacks` 延迟回收与回调内自毁测试；补充 T10 缓存替换守卫用例/有界地址复用循环/weak 过期边界与非 Binding 销毁风险说明；CMake 新探针注册（CR29002 同步）；修正工具路径、测试基线等。 |
| v1.2 | 2026-12-29 | 吸收**第 2 轮独立文档检视**（结论：有阻塞问题；全局 4 阻塞 + 13 非阻塞，其中本 CR 2 阻塞 + CR29002 2 项）整改：①将核心最小修复 `ControlImpl::dispatchToChild`（`onlyChild`/captured child/普通循环）持有目标 `shared_ptr` 纳入本 CR，修复 Button MouseUp captured 自毁 UAF，并补 captured/onlyChild 自毁回归；②`callbackUserData` 改按 `(UIInstance, UIControlHandle)` 复合键隔离（修复 T10/weak 过期时 owner 旧包装 Destroy 误清 child 槽的悬空 userData 漏洞），补 weak 过期存活控件/T10 双路径测试；③补齐 `takeCallbackSlots`/`reapRetiredCallbacks` 精确条件与清单；④记录第 1/2 轮独立文档检视结论、版本与评审记录，修正交叉引用/回归脚本路径/措辞；待第 3 轮独立文档检视与设计器/用户评审。 |
| v1.3 | 2026-12-29 | 吸收**第 3 轮独立文档检视**（结论：有阻塞问题；全局 3 阻塞 + 若干非阻塞；本 CR 2 阻塞：①captured/onlyChild 返回后又将自毁目标写回 `m_capturedChild` 形成悬空捕获（ListView item-click MouseDown/Tab onlyChild 可达），②回调内自毁安全承诺过宽，属性/API/C++ handler 路径仍可 UAF 且未清 `m_cCallbacks` 存在悬空 `slot*`；③历史记录矛盾）整改：核心 `dispatchToChild` 增加返回后附着校验避免写回已摘除目标，补 ListView MouseDown 自毁与 TabControl onlyChild MouseDown 自毁回归；`DestroyControl` 清空目标 `m_cCallbacks`；收窄安全承诺为仅引擎事件派发路径的 Binding 回调，明确属性/API 回调、宿主 C++ handler、直接 handleEvent 属调用方延后销毁责任并写入手册计划；`reapRetiredCallbacks` swap-pop 延迟释放防重入；T10 复合键测试改在 owner Impl 的 child 状态上验证；修正 StatusBar 非 onlyChild 措辞；补临时 ControlState/`ownerImpl` 生命周期说明与跨视口行为确认项；历史 v1.0 记录加更正注记；待第 4 轮独立文档检视与设计器/用户评审。 |
| v1.4 | 2026-12-29 | 吸收**第 4 轮独立文档检视**（结论：有阻塞问题；1 阻塞 + 13 非阻塞：§3.2 非目标仍写“不修改核心 DestroyControl/控件生命周期”与 v1.3 核心 `clearAllCallbacks` 矛盾等）整改：重写 §3.2 核心允许改动边界（`dispatchToChild` 保活/捕获回写 + `clearAllCallbacks` + DestroyControl 清目标 `m_cCallbacks`，不改 C ABI/其他语义）；T10 场景 B 改为用预先返回的 owner `ownerW` 在 child 包装 weak 过期后 Destroy（不再在过期后 `FromHandle` 期待 O）；TabControl onlyChild MouseDown 自毁改用槽控件 ListView `item-click`；Binding probe 不调用未导出 `getMouseCapturedChild`，改连续事件可观测断言（核心测试可内部断言捕获）；`takeCallbackSlots` 内层空时删外层 `UIInstance` 键；安全承诺精确限定为 `dispatchToChild` 事件回调且仅回调所属控件自身（Tab 拦截/属性 API/C++ handler/直接 handleEvent/销毁非所属控件排除）；文档刷新补 `design/CppBinding_Design.md`/`design/CppBinding_UserManual.md`；待第 5 轮独立文档检视与设计器/用户评审。 |
| v1.5 | 2026-12-29 | 吸收**第 5 轮独立文档检视**（结论：有阻塞问题；1 阻塞：核心改动范围/文件清单遗漏 `include/ControlBase.h` 声明 `clearAllCallbacks()`，§3.2 余条/§9 仍残留旧口径；另 6 项非阻塞：FromHandle 旧死句柄仅缓存命中 stale 首次校验、核心直接断言偏弱/Tab onlyChild 槽强引用与表头高度前置、v1.1 未单独落镜像、requirements 空行、CppBinding 文档未入 §5 表/§13.3）整改：将 `include/ControlBase.h` 加入头部约束/§3.2 允许改动/§5 表（仅新增 `ControlImpl::clearAllCallbacks()` 声明，不改类布局/公共 ABI），统一 §3.2/§5 不修改清单/§6.2/§9 口径；§4.2/§7/§8.5 明确 FromHandle 只在缓存命中 stale 首次查询校验并返回无效，erase 后再次查询走无缓存路径不校验（保持 T10/热路径兼容，彻底防僵尸包装需代际 token 独立 CR）；§6.1 新增核心直接断言（`test_listview`/`test_tabcontrol`：ListView MouseDown 自毁后 `getMouseCapturedChild()==nullptr`、TabControl onlyChild ListView `header-height=0` 自摘除/引用释放保活、`clearAllCallbacks` 后 `fireCCallback` 不触发）；修正 Tab onlyChild probe 前置与可观测断言（不称槽不再响应）；§5/§7 补 `design/CppBinding_Design.md` 与 `CppBinding_UserManual.md`（§13.2/§13.3）刷新；待第 6 轮独立文档检视与设计器/用户评审。 |
| v1.6 | 2026-12-29 | 吸收**第 6 轮独立文档检视**（结论：有阻塞问题；2 阻塞 + 7 非阻塞：①§8.1 仍称“无公共头/仅 Binding 源码修正”且 §7 称“纯 Binding 生命周期修复”，与核心 `include/ControlBase.h`/`ControlBase.cpp`/`DestroyControl` 改动矛盾；②§6.1 第 8 项核心直接断言用 `setOnItemClick`（`m_onItemClick`）自毁，与 §3.2/§8.7 把宿主 C++ handler 排除在安全承诺外冲突）整改：§8.1 改为“无 C ABI 头/导出符号/结构/类布局改动，核心仅新增内部方法声明/事件派发保活与 DestroyControl 清回调”，§7 改为“Binding 生命周期 + 核心事件派发生命周期修复”；§6.1 第 8 项改用引擎 C 回调 `setCallbackProperty(kEventItemClick, ...)`（经 `fireCCallback`，落在承诺范围内），Tab onlyChild 用例注明 `slotCtl` 局部保活仅验证返回附着校验，并另增直接调用 `dispatchToChild(event,nullptr,rawChild)` 重置最后强引用的 onlyChild 保活用例；`clearAllCallbacks` 用例明确落在 `test_listview.cpp` 并说明 C++ 挂树/保活前提；§7 拆分 `CppBinding_Design.md`（§5.7.1/§5.7.3）与 `CppBinding_UserManual.md`（§13.2/§13.3）；修正 T10 行号引用 `359-401`；待第 7 轮独立文档检视与设计器/用户评审。 |
| v1.7 | 2026-12-29 | 吸收**第 7 轮独立文档检视**（全局 1 阻塞属 CR29002 §10 表格行内换行；本 CR 无阻塞，全局 7 项非阻塞中本 CR 3 项：安全边界需说明核心测试夹具、onlyChild 直调保活用例强引用与观测时点、§7 重复 CppBinding_Design 条目；另 4 项属 CR29002）整改：§3.2/§8.7 补核心直接测试用 `setCallbackProperty`/`DestroyControl` 验证同一派发/清表机制、不扩大对外承诺；§6.1 第 8 项 onlyChild 直调用例明确“除父容器外唯一测试强引用”，回调内 `removeControl`+`reset()` 后以 `weak.expired()==false`/析构计数 0 断言派发期保活，返回后断言过期/析构计数 1/无捕获；§7 合并重复 `CppBinding_Design.md` 刷新条目，保留独立 `CppBinding_UserManual.md` 条目；待第 8 轮独立文档检视与设计器/用户评审。 |
| v1.8 | 2026-12-29 | 吸收**第 8 轮独立文档检视**（结论：通过/无阻塞，另 4 项非阻塞建议：§8.4(b) 复合键隔离措辞不准确、第 7 轮非阻塞计数 6/7 不一致、§7 未点名改写 CppBinding 旧“仅保留最新回调”相反描述、CR29002 validate_layout 命令路径）整改：§8.4(b) 明确复合键仅避免误清不同实例槽，同实例地址复用旧包装 Destroy 仍可能误销毁同键新控件并清其回调槽/C 回调表、属不支持路径；统一第 7 轮非阻塞计数为 7（本 CR 3 项 + CR29002 4 项）；§7 明确改写 `CppBinding_Design.md §5.7.3` 旧 `vec.clear()/仅保留最新一个` 与 `CppBinding_UserManual.md §13.3` 旧“同一控件重复 SetCallback 只保留最新回调”为准确语义（v1.9 进一步明确：每次非空调用追加槽、同事件引擎仅最新 userData/旧槽留至 Destroy、nullptr 仅解绑、Destroy 统一清理/活动槽返回后回收），并纳入 §6.2 交付核对；CR29002 §6.3 validate_layout 命令改实际产物路径；待第 9 轮独立文档检视与设计器/用户评审。 |
| v1.9 | 2026-12-29 | 吸收**第 9 轮独立文档检视**（结论：通过/无阻塞，另 7 项非阻塞：CR29002 validate_layout 缺 `--schema`/`--property-names`、`SetCallback` 语义表述不精确、CR29002 `_manual` 元数据名称不存在、§5 测试范围缺 test_listview/test_tabcontrol、CppBinding_Design 刷新仅点名 §5.7.3 未覆盖 §5.6.1/§5.7.1/§5.9、§3.1 目标未限定 Binding Destroy 路径、CR29002 xScale=2/yScale=1 标题可能低高度被跳过）整改：§3.1 限定经 Binding `Destroy()` 路径、非 Binding 路径按 §8.4(b) 不支持；§5 补 `test/test_listview.cpp`/`test/test_tabcontrol.cpp` 行并更新 `design/CppBinding_Design.md` 刷新范围与 §6.2 交付检索核对；§7/§8.6 统一精确 `SetCallback` 语义（每次非空调用追加槽、同事件引擎仅保留最新 userData 而旧槽留至 Destroy、nullptr 仅解绑引擎、Destroy 统一清理/活动槽返回后回收）；待第 10 轮独立文档检视与设计器/用户评审。 |
| v1.10 | 2026-12-29 | 吸收**第 10 轮独立文档检视**（结论：通过/无阻塞，另 1 项非阻塞：§6.1 第 8 项 TabControl onlyChild 核心用例使用 `header-height=0`，依赖 CR29002 的 `setHeaderHeight(0)` 修复，单独实施 CR29001 时槽内默认 28px 表头会拦截 MouseDown 导致无法触发 `item-click`）整改：§5 `test/test_tabcontrol.cpp` 行与 §6.1 第 8 项明确同批实施应先落 CR29002 `header-height=0`，或备选使用 `setMode(ListView::Mode::Single)`/增大 TabControl 字号使槽内数据行可命中；待第 11 轮独立文档检视与设计器/用户评审。 |
| v1.11 | 2026-12-29 | 记录**第 11 轮独立文档检视**结论：**通过（无问题，0 阻塞、0 非阻塞）**，设计内容无变更，可提交设计器/用户评审；待评审；未实施。 |
| v1.12 | 2026-12-29 | 记录**设计器评审**（`Temp/CR20261229001_29002_设计器设计评审意见.md`）：结论**通过（无阻塞项，无新增非阻塞问题）**；确认项 1（跨视口 `FromHandle(childHandle)` 在 owner 缓存失效/weak 过期且 `DebugValidateHandle(owner,childHandle)==0` 时返回无效 `Control`）**接受**；设计器审计现有调用点不依赖旧“复活”语义；设计内容和测试/发布计划无变更；用户确认进入实施；待实施完成后补实施/验证记录。 |
| v1.13 | 2026-12-30 | 实施记录（§12）：按 v1.12 完成 Binding 缓存/回调槽生命周期与核心 `dispatchToChild`/`clearAllCallbacks` 修复；新增/扩展测试、三后端矩阵与 tools 校验通过；`make_release` 更新 `release/` 并同步设计器 submodule（299 文件 0 差异、headers 803 PASS）；待独立代码检视闭环。 |
| v1.14 | 2026-12-30 | 吸收**第 1 轮独立代码检视**整改：补 Binding 探针 weak 过期真实点击/Button 自毁重复 Destroy+属性 no-op+多事件槽/TabControl onlyChild 槽 ListView 自毁、旧包装属性保持断言；`test_listview`/`test_tabcontrol` 占位 `CHECK(true)` 改可观测断言；`binding/include/Control.h` 过时注释更新；`ownerImpl` 生命周期文档补充；probe **142→154**；发布 re-sync；待第 2 轮独立代码检视复核。 |
| v1.15 | 2026-12-30 | 吸收**第 2 轮独立代码检视**整改：`docs/controls/listview.html` 4.13.12 截图命令工作目录修正为 `testing_scripts/shot_layouts/`、外部表头示例改为与 `layouts/cr_listview_header_external.json` 逐键一致的完整可加载 JSON（经 JSON 解析相等校验）；`test_listview` 核心自毁用例释放测试强引用并 `weak_ptr` 断言派发返回后析构；`test_cr_listview_header_clip` phase 1 补 `hitTestRow` 36px 偏移边界断言；旧失败日志清理、发布脚本历史注释告警说明补入；release docs/submodule 重新同步（DLL 哈希不变）；待第 3 轮独立代码检视复核。 |
| v1.16 | 2026-12-30 | **第 3 轮独立代码检视通过（无阻塞）**；3 项非阻塞建议落实（§12.3 状态行更新为最终闭环、release validator 输出留存 `Temp/validate_layout_final.log`、Release `capture: ... -> FAILED` 为既有测试内诊断非断言失败）；引擎项 closed（设计器项保持 closed）；终态测试/发布/交付记录见 §12.2–§12.4。 |
| v1.17 | 2026-12-30 | 设计器对引擎实施交付只读检视通过（无阻塞问题、未发现中风险回归；意见 `D:\GitSpace\CornerstoneDesigner\Temp\CR20261229001_29002_引擎实施设计器检视意见.md`）；设计器项 closed / 引擎项 closed；requirements/history 镜像设计器清单闭环；未改引擎源码/测试/发布产物。 |

## 11. 评审记录

- **第 1 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（全局 3 阻塞 + 13 项非阻塞，其中本 CR 2 阻塞：B1 weak 过期清理回调槽前后矛盾、B2 回调内自毁/重入缺少延迟回收；另 CR29002 1 阻塞）；已整改并升 v1.1（见 §10）。
- **第 2 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（4 阻塞：①核心 captured/onlyChild 派发裸指针自毁 UAF，②跨实例/weak 过期回调槽守卫漏洞导致悬空 userData，③CR29002 滚轮 scrollY 符号反，④未记录第 1 轮检视整改/版本；另 13 项非阻塞）；已整改并升 v1.2（见 §10）。
- **第 3 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（全局 3 阻塞：①CR29001 `dispatchToChild` 捕获写回悬空 `m_capturedChild`、②CR29001 回调自毁安全承诺过宽/属性 API/C++ handler 与 `m_cCallbacks` 悬空槽、③CR29001/CR29002 历史记录矛盾；另若干非阻塞）；已整改并升 v1.3（见 §10）。
- **设计器/用户评审确认项（已确认）**：`FromHandle(childHandle)` 在 owner wrapper 的缓存已销毁/weak 过期时（`staleOrExpired` 分支）改为返回无效 `Control`（当 `DebugValidateHandle(owner,childHandle)==0`），不再像旧实现那样新建有效包装；设计器评审（2026-12-29）**接受**该收紧（确认项 1），审计现有 `FromHandle` 调用点均使用对应归属实例包装、不依赖旧复活语义；用户确认进入实施。
- **第 4 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（1 阻塞：§3.2 非目标仍称不修改核心 `DestroyControl`/控件生命周期，与 v1.3 的 `clearAllCallbacks`/`DestroyControl` 清回调表矛盾；另 13 项非阻塞）；已整改并升 v1.4（见 §10）。
- **第 5 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（1 阻塞：§3.2/头部/§5/§9 核心改动范围遗漏 `include/ControlBase.h` 声明 `clearAllCallbacks()` 且残留“核心仅…”旧口径；另 6 项非阻塞）；已整改并升 v1.5（见 §10）。
- **第 6 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（2 阻塞：§8.1/§7 残留“无公共头/纯 Binding”旧口径；§6.1 第 8 项用 `setOnItemClick` C++ handler 自毁与安全边界冲突；另 7 项非阻塞）；已整改并升 v1.6（见 §10）。
- **第 7 轮独立文档检视（2026-12-29，只读新会话）**：结论 **有阻塞问题**（全局 1 阻塞属 CR29002 §10 表格行内换行；本 CR 无阻塞，全局 7 项非阻塞中本 CR 3 项：安全边界需说明核心测试夹具、onlyChild 直调测试强引用/观测时点、§7 重复条目；另 4 项属 CR29002）；已整改并升 v1.7（见 §10）。
- **第 8 轮独立文档检视（2026-12-29，只读新会话）**：结论 **通过（无阻塞）**，另 4 项非阻塞建议（§8.4(b) 复合键措辞/第 7 轮计数/§7 CppBinding 旧描述改写/CR29002 validate_layout 命令路径）；已整改并升 v1.8（见 §10）。
- **第 9 轮独立文档检视（2026-12-29，只读新会话）**：结论 **通过（无阻塞，有非阻塞建议）**；另 7 项非阻塞（本 CR 4 项：`SetCallback` 语义表述不精确、§5 测试清单缺 test_listview/test_tabcontrol、CppBinding_Design 刷新章节范围、§3.1 目标未限定 Binding Destroy 路径；CR29002 3 项：validate_layout 缺 schema/property-names、`_manual` 元数据名称不存在、非等比缩放标题可能被低高度规则跳过）；已整改并升 v1.9（见 §10）。
- **第 10 轮独立文档检视（2026-12-29，只读新会话）**：结论 **通过（无阻塞，有非阻塞建议）**；另 1 项非阻塞：TabControl onlyChild 核心用例 `header-height=0` 依赖 CR29002 先落/需备选；已整改并升 v1.10（见 §10）。
- **第 11 轮独立文档检视（2026-12-29，只读新会话）**：结论 **通过（无问题）**（0 阻塞、0 非阻塞）；可提交设计器/用户评审；已记录并升 v1.11（见 §10）。
- **设计器评审（2026-12-29，只读）**：评审对象 v1.11，意见 `Temp/CR20261229001_29002_设计器设计评审意见.md`；结论 **通过（无阻塞项，无新增非阻塞问题）**；确认项 1 接受；设计器项保持 closed / 引擎项 open（实施中，待实施交付）；用户确认进入实施。

## 12. 实施与验证记录

### 12.1 实施（2026-12-29 ~ 2026-12-30）

- `binding/src/Impl.h`：新增 `BindingCallbackSlot { EventCallback cb; Impl* owner; int activeCalls; bool retired; }`；`Impl::callbackUserData` 改为 `UIInstance -> UIControlHandle -> vector<shared_ptr<BindingCallbackSlot>>` 复合键槽表；新增 `retiredCallbacks`、`takeCallbackSlots(inst,h)`（取出并 erase `(inst,h)`，内层为空时删除外层实例键）与 `reapRetiredCallbacks()`（swap-pop 到局部 vector 后统一 `clear()`，避免 lambda 捕获析构重入）。
- `binding/src/Control.cpp`：非空 `SetCallback` 按 `(instance,handle)` 追加槽（`nullptr` 仅解绑引擎、不释放旧槽）；`CallbackThunk` 改为 `BindingCallbackSlot*` + `activeCalls` RAII guard（回调返回递减，`retired && activeCalls==0` 时触发 `reapRetiredCallbacks()`，此后不再访问槽）；`Destroy` 以 `alive` 守卫保持幂等，调用 `fnDestroyControl` 后置 `alive=false`，仅清理本 `(inst,h)` 槽（活动槽标记 `retired` 移入 `retiredCallbacks`，非活动槽随局部 vector 立即释放）。
- `binding/src/UICornerstone.cpp`：`MakeControlWithInstance` 仅当 `existing && existing->instance==actualInstance && existing->alive` 复用；失效/weak 过期先 erase 缓存，若 `fnDebug_ValidateHandle` 可用且 `DebugValidateHandle(actualInstance,h)==0` 返回无效 `Control`（不复活旧句柄），否则新建 `ControlState`；存活异实例缓存保持既有 T10 替换语义；缓存路径不清回调槽；缺 `fnDebug_ValidateHandle` 按删缓存并新建回退。
- `include/ControlBase.h`：新增内部方法声明 `ControlImpl::clearAllCallbacks()`（不改 C ABI/类布局/vtable）。
- `src/ControlBase.cpp`：`dispatchToChild` 的 onlyChild/captured/普通循环派发期间以 `shared_ptr` 保活目标（`holdControlForDispatch` / 循环局部 `child` 拷贝），返回后以 `isAttachedChildControl` 校验目标仍附着才写回 `m_capturedChild`/`consumedChild`；实现 `clearAllCallbacks()`（`m_cCallbacks.clear()`）。
- `src/UICornerstoneAPI.cpp`：`UICornerstone_DestroyControl` 在 `shared_from_this()` 成功后、销毁前调用 `ctrl->clearAllCallbacks()` 清空该控件 C 回调表。
- 未改 C ABI 头/导出符号/结构/公共类布局；CR29001 未改 schema/PropertyNames.h/截图。

### 12.2 测试与验证（2026-12-30）

| 验证项 | 结果 |
|---|---|
| `test_listview`（CR29001 核心自毁/`clearAllCallbacks` + CR29002） | SDL3/SFML/raylib Debug/Release **100/0** |
| `test_tabcontrol`（onlyChild 自摘除返回校验 + 直调保活） | SDL3/SFML/raylib Debug/Release **53/0**（慢帧环境使用更长 `auto`（15~45s）覆盖完整 71 帧） |
| `test_release_binding_probe`（地址复用/重复 Destroy 属性保持/weak 过期真实点击/缺符号/多事件槽/回调自毁 Button MouseUp 重复 Destroy+属性 no-op+ListView MouseDown+TabControl onlyChild ListView/T10 复合键/CR29002 header-height 往返） | SDL3 Debug/Release **154/0**；SFML/raylib 构建通过（探针固定 SDL3 后端，不运行） |
| `test_cr_listview_header_clip`（CR29002） | Debug **49/0**、Release **44/0**（SDL3/SFML/raylib） |
| `test_fromsource_cabi`（CR29002 JSON 无表头/程序化列宽冒烟） | SDL3/SFML/raylib Debug/Release 通过 |
| tools `ctest`（layout strict 含 3 个新布局） | Release **79/79**、Debug **79/79** |
| 全量 SDL3 Debug 回归（`build/sdl3/test/Debug` 126 个 `test_*.exe auto=5`，第 2 轮整改复测） | 126 OK / 0 FAILED |

- 说明：`test_tabcontrol` 后段 8 项焦点/Tab 用例按帧计数（第 44~70 帧），SFML/raylib 在部分环境 `auto=5` 退出早于第 70 帧；按后端/配置使用更长 `auto`（Release 15s；Debug 慢帧 35~45s）复跑三后端 Debug/Release 均完成全部 53 项断言。`test_cr_listview_header_clip` 分隔线采样在 ±1px 内搜索实际线色列以适配三后端 1px 线栅格化差异（仍断言表头/数据像素归属与分隔线几何）。`test_release_binding_probe` 地址复用为有界循环观测（Button 64 次 / ColorPicker 16 次 / 缺符号回退 64 次）。第 1 轮检视整改后 `test_listview`/`test_tabcontrol` 的 Move/Up 无崩溃占位断言改为可观测状态断言（计数保持 100/0、53/0）；第 2 轮整改后 `test_listview` 核心自毁用例释放测试侧强引用并以 `weak_ptr::expired()` 验证派发返回后析构（计数保持 100/0）。

### 12.3 文档与发布交付

- 用户手册/Binding 文档：`docs/appendix/binding.html`（`Destroy`/`SetCallback` 语义、生命周期/回调槽边界）、`docs/cpp-binding.html`（生命周期/自毁边界）、`design/CppBinding_Design.md`（§5.6.1/§5.7.1/§5.7.3/§5.9）、`design/CppBinding_UserManual.md`（§13.2/§13.3）与 `README.md` 测试条目已刷新；全文件不再保留旧“单键 callbackUserData / vec.clear / 仅保留最新回调”描述。
- 发布：`build_scripts/make_release.bat -y` 更新 `release/`（299 文件，docs 192 文件与仓库 `docs/` 逐字节一致；Release `UICornerstone.dll` SHA256 `c3a3647efcf8b4166c24468a0564cd43d7ba480a6272a4605fde7dbbf579509a`、`UIBackend_sdl3.dll` `1c02f9ae…`、`UIBackend_sfml.dll` `e59bd1f7…`、`UIBackend_raylib.dll` `df595830…`、`validate_layout.exe` `427f3fa4…`）；`python testing_scripts/check_release_headers.py` PASS（803）；仅经发布交付通道同步设计器 `subModules/UICornerstone/`（299 文件 0 差异，保留 `.git`/`LICENSE`/`README.md`，`--submodule-root` 头文件校验 PASS）。注：`make_release` 输出的中文注释行告警（如 `'用法:' is not recognized...`）为发布脚本既有 `chcp 65001` 下注释行解析告警（脚本未改，非产品构建错误）；产物已按文件/哈希/headers/validator 核对一致。
- 状态：设计器项 closed（2026-12-29 已回归；2026-12-30 设计器只读检视引擎实施交付通过）；引擎项 closed（2026-12-30 第 3 轮独立代码检视通过（无阻塞）；第 1/2 轮检视与整改见 §12.4；设计器验收记录见 §12.4 末条）。

### 12.4 独立代码检视记录

- **第 1 轮独立只读代码检视（2026-12-30，全新会话）**：结论 **有阻塞问题**（源码实现本身未发现阻塞级缺陷；全局 3 阻塞 + 6 非阻塞）。
  - 阻塞 B1（本 CR）：`test_release_binding_probe` 未覆盖设计 §6.1 的 weak 过期真实点击、Button 回调内重复 `Destroy`/属性 no-op/同句柄多事件槽释放、TabControl `onlyChild` 槽 ListView `item-click` Binding 自毁；已补齐（weak 按钮移至空闲区避免被既有控件遮挡；Tab 槽回调内先 `TabSetTabLeadingControl(0, empty)` 摘除再 `Destroy()`）；probe 断言 **142→154**，SDL3 Debug/Release **154/0**，SFML/raylib 重新构建通过。
  - 其他本 CR 相关整改：`ownerImpl` 生命周期说明补入 `docs/appendix/binding.html`、`docs/cpp-binding.html` 与 `design/CppBinding_UserManual.md`；`binding/include/Control.h` CallbackThunk 注释由旧 `shared_ptr<EventCallback>` 更新为 `BindingCallbackSlot`（无 ABI 变化）；旧包装 Destroy 后新控件属性保持加入断言；`test_listview`/`test_tabcontrol` 的 `CHECK(true)` 占位改为可观测状态断言（计数不变）；旧失败日志清理并以最终日志口径复核。
  - 整改后三后端/配置复测：`test_listview` **100/0**、`test_tabcontrol` **53/0**、`test_release_binding_probe` SDL3 **154/0**、`test_cr_listview_header_clip` Debug **49/0** / Release **44/0**；`make_release` 与设计器 submodule 重新同步（299 文件 0 差异、headers 803 PASS）；全量 SDL3 Debug 回归见 §12.2。
- **第 2 轮独立只读代码检视（2026-12-30，全新会话）**：结论 **有阻塞问题**（仅 1 项文档阻塞属 CR29002 B3 整改残留；源码、测试、发布交付无阻塞级问题；B1 已闭合）。本 CR 相关整改：旧失败临时日志（`Temp/r1_sdl3_dbg_binding.log` 等）已清理，确保“旧失败日志清理”表述属实；`test/test_listview.cpp` 的 ListView 自毁用例释放测试侧 `shared_ptr` 并以 `weak_ptr::expired()` 断言派发返回后析构（计数保持 100/0）；`test/test_tabcontrol.cpp`/`test/test_listview.cpp` 已无 `CHECK(true)` 占位；`docs/controls/listview.html` 截图工作目录与 `docs/cpp-binding.html` 说明、外部完整布局示例另见 CR29002 §12.4；`make_release` 历史中文注释告警已在 §12.3 说明。
- **第 3 轮独立只读代码检视（2026-12-30，全新会话）**：结论 **通过（无阻塞）**；确认第 2 轮阻塞/非阻塞全部闭合，源码、测试、文档、资产、发布、日志与编码一致；3 项非阻塞建议处理：§12.3 状态行已更新为最终闭环（v1.16）；release validator 输出留存 `Temp/validate_layout_final.log`（3 个新布局 `errors=0 warns=0 -> PASS`）；Release `test_listview` 日志中的 `capture: ... -> FAILED` 为既有测试内截图诊断输出，非断言失败（`pass=100 fail=0`）。引擎项 closed。
- **设计器只读检视引擎实施交付（2026-12-30，设计器会话）**：结论 **通过（无阻塞问题、未发现中风险回归）**；核对本 CR 缓存/回调槽/核心派发保活/`DestroyControl` 清表、测试、文档、`release/` 与 `subModules/UICornerstone/`（299 文件 0 差异、`UICornerstone.dll` `c3a3647e…`）及设计器 `DialogFocus::destroyControl`/`SetCallback`/`FromHandle` 用法兼容；设计器项保持 closed；引擎侧记录升 v1.17 镜像同步（未改引擎源码/测试/发布产物，设计器不改引擎仓库）。
