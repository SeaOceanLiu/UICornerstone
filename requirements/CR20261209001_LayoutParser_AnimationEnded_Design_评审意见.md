# CR20261209001 设计 v1 评审意见

- 评审对象：`D:/GitSpace/UIControls/design/CR20261209001_LayoutParser_AnimationEnded_Design.md`（v1）
- CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261209001
- 结论：**通过（附实施注意）**；无阻断项，按注意事项实施。

## 1. 四个重点确认

### 1.1 动画数值 id

同意设计 §4.4/§7.1：JSON `id` 是字符串，`animation-ended` 的 `intVal` 保持 `-1`（未指定），识别具体动画使用 `ctl + GetString("id")`。

- 不要在 CR 内引入字符串→数值哈希；否则需要持久化映射规则与冲突处理。
- 文档必须明确：`GetAnimationEndedId()` / C ABI `intVal` 是数值 id（默认 -1），不是 JSON 字符串 id。
- 若后续产品确实需要“事件直接带字符串 id”，另立 CR/设计负载，不在本 CR 隐式扩展。

### 1.2 删除 `LuotiAni::m_id` 遮蔽

同意删除私有 `m_id`、统一 `ControlImpl::m_id`，但实施时注意：

- `ControlImpl` 构造默认 `m_id=INT_MAX`；`LuotiAni` 构造需显式设 `-1`，并补断言/回归，确认 `getId()` 默认从 INT_MAX 变为 -1 是有意行为（动画文档默认 -1）。
- `triggerEvent(EventType::Custom/AnimationEnded)` 的 `customPtr` 也要同源使用基类 `m_id`，不能只改 `fireCCallback`。
- 这是 C++ 对象布局变化（无 C ABI 变更）；release 说明/头文件同步需提醒直接 `make_shared<LuotiAni>` 的宿主重新编译。
- 不保留“两个 id 再同步”的兼容分支，避免再次分叉。

### 1.3 `parseEvents` 位置与占位动画

- `parseEvents(ani, j)` 必须放在 `playing` 处理之后、`return ani` 之前，且在 `path` 分支之外：
  - 有 `path` 且加载成功：正常绑定；
  - 无 `path` 的占位动画：也先绑定，运行期 `setStringProperty("animation",...)` 后仍可触发（A8）。
- `path` 加载失败返回 `nullptr` 不绑定事件是合理的；不要为失败控件注册悬挂回调。
- `parseEvents` 传入 `shared_ptr<LuotiAni>` 可隐式转 `shared_ptr<ControlImpl>`；handler 类型是 `shared_ptr<Control>`，转换正确。

### 1.4 结束语义与重入

- 先 `m_isPlaying=false`，再调用类型化 handler，再 `fireCCallback`：同意。这样 handler 内再次 `update()` 不会重复进入结束分支。
- 类型化 handler 与 C ABI 各一次；handler 内 `play()` 属于新周期，允许再次触发。测试 A5/A6 覆盖。
- 建议类型化 handler 调用加 `try/catch` 或至少与现有事件回调保持一致（现有引擎多数无 catch）；若不加，文档注明异常会沿 update 传播。非阻断。

## 2. 其它实施注意

- 新增 `kEventKeyAnimationEnded` 的同时，检查 Binding 侧 `PropertyNames.h` 副本/发布包是否同步（Binding 只用 `animation-ended`，但头文件一致性仍建议同步）。
- `setOnAnimationEnded` 捕获 `handler` 的拷贝，不捕获 owning `shared_ptr`，避免 self-cycle。
- 测试 A3/A4 要同时断言 `getId()`、类型化 `animationId`、C ABI `intVal` 三者一致；A8 覆盖占位动画；A9 连续 parse 两次。
- 文档明确非循环、循环、暂停/跳帧/手动 draw、结束后重复 update、handler 内 play 的矩阵。

## 3. 结论

设计方向与实现路径正确，**通过（附实施注意）**。按上述 id 语义、`m_id` 回归、占位动画/重入测试落实后进入实施。
