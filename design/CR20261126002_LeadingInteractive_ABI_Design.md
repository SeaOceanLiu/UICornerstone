# CR20261126002 设计：Tab/Status 槽 leadingInteractive 运行期 C ABI

> 状态：**v4 定稿：复核通过并实施（2026-12-01）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261126002（设计器 open / 引擎 open）
> 类型：requirement（运行期 ABI 缺口）
> 关联：CR20261121001（声明式槽控件；`leadingInteractive` 内部字段）、CR20261126001（MenuItem leadingControl）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

CR20261121001 的声明式解析在挂载 Tab/Status 槽控件后，会显式设置内部标志：

```cpp
// src/LayoutParser.cpp:1040
tc->setTabLeadingInteractive(idx, true);
// src/LayoutParser.cpp:1772
bar->setStatusItemLeadingInteractive(id, true);
```

该标志语义（`TabControl.h:21` / `StatusBar.h:27`）：

- `leadingInteractive = true`：命中槽时**抑制**页签切换 / 段点击与菜单（声明式行为）；
- `false`：legacy 双行为（事件照常派发，同时触发宿主切换/点击）。

但运行期 C ABI 槽挂载接口固定复位为 `false`：

```cpp
// TabControl.cpp:181 / StatusBar.cpp:165
m_tabs[index].leadingInteractive = false;   // 新槽默认 legacy
item.leadingInteractive = false;
```

且不存在公开 ABI/属性可改为 `true`。设计器画布直显用 `TabSetTabLeadingControl` / `StatusBarSetItemIcon` 挂声明式 ghost，因此画布中点击交互槽仍是 legacy 双行为，与预览/导出运行时不一致（CR 已在 2026-12-01 视觉验收后重新打开等待该 ABI）。

## 2. 目标与非目标

**目标**

1. 新增运行期 setter：Tab 按索引、StatusBar 按段 id 设置 `leadingInteractive`；
2. `interactive != 0` = 声明式抑制（Tab 命中不切页、Status 命中不触发段 onClick/菜单）；`0` = legacy；
3. 与既有内部 setter/解析路径一致：替换/删除槽时按现有规则复位为 `false`（不改变现有 CABI 挂载默认值）；
4. C ABI + C++ Binding 同步；返回成功/失败明确；
5. 不新增 JSON/schema 键（声明式已由 parser 置 true）；三后端一致。

**非目标**

- 不改变 CABI 挂载槽的默认 `false`（保持 legacy 兼容）；
- 不新增 getter（行为可观察；如需读回另议）；
- 不改变 Tab 拖拽换序/删除后的槽清理规则；
- 不涉及画布 ghost 视觉（设计器侧）。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 两个专用 C ABI（Tab 索引 / Status id）+ Binding | 与 `TabSetTabLeadingControl`/`StatusBarSetItemIcon` 同风格；语义直接 | **采用** |
| B. 通用布尔属性 `leading-interactive` | 通用 `SetBool` 无条目寻址参数；仍需新增按索引/id 的属性 ABI，等价但更绕；属性体系无 item 级寻址 | 不采用 |
| C. 挂载 CABI 增加参数 | 破坏既有签名/ABI 兼容 | 不采用 |
| D. parser 在 CABI 挂载时默认 true | 改变 legacy 行为，影响既有宿主 | 不采用 |

## 4. 详细设计

### 4.1 C ABI

`include/UICornerstoneAPI.h`（TabControl 区 / StatusBar 区）：

```c
/* CR20261126002：运行期槽交互标志
 * interactive != 0：命中槽抑制页签切换/段点击（声明式行为）
 * interactive == 0：legacy（事件 + 宿主行为）
 * 目标槽必须已存在；返回 1 成功 / 0 失败（实例/类型/索引/id/槽缺失）。 */
UICORNERSTONE_API int UICornerstone_TabSetTabLeadingInteractive(
    UIInstance instance, UIControlHandle tab, int index, int interactive);
UICORNERSTONE_API int UICornerstone_StatusBarSetItemLeadingInteractive(
    UIInstance instance, UIControlHandle bar, const char* id, int interactive);
```

实现（`src/UICornerstoneAPI.cpp`，复用 `tabControlOf` / `statusBarOf`）：

```cpp
// CR20261126002/B2：无断言入口（与 CR20261130004 入口契约一致）
static TabControl* tabControlOfNoAssert(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = static_cast<Control*>(handle);
    if (!instance->ownsControl(ctl)) return nullptr;   // 不触发 validateControl 的 Debug 断言
    return dynamic_cast<TabControl*>(ctl);
}
static StatusBar* statusBarOfNoAssert(UIInstance instance, UIControlHandle handle) { /* 同上 */ }

int UICornerstone_TabSetTabLeadingInteractive(UIInstance instance, UIControlHandle tab,
                                              int index, int interactive) {
    auto* v = tabControlOfNoAssert(instance, tab);
    if (!v) return 0;
    // CR20261126002/B1：TabControl 无 getTabLeadingControl；经 getTabs() 读取 TabPage
    const auto& tabs = v->getTabs();
    if (index < 0 || index >= (int)tabs.size() || !tabs[index].leadingControl) return 0;
    v->setTabLeadingInteractive(index, interactive != 0);
    return 1;
}
int UICornerstone_StatusBarSetItemLeadingInteractive(UIInstance instance, UIControlHandle bar,
                                                     const char* id, int interactive) {
    auto* v = statusBarOfNoAssert(instance, bar);
    if (!v || !id || !*id) return 0;
    auto* item = v->getStatusItem(id);                 // 既有语义：首匹配（重复 id 作用于第一个）
    if (!item || !item->leadingControl) return 0;      // 仅对已挂载槽生效
    v->setStatusItemLeadingInteractive(id, interactive != 0);
    return 1;
}
```

说明：

- **B1**：`TabControl` 仅有 `getTabs()`（`TabPage.leadingControl`），不新增访问器；示例直接读取 `getTabs()[index].leadingControl`；
- **B2**：入口使用无断言 `ownsControl` + `dynamic_cast`（不经过 `validateControl`），错误实例/失效句柄返回 0 且不触发 Debug 断言；属性 API 仍保留断言契约；
- **B3**：Status 段按 `getStatusItem(id)` **首匹配**语义（与 `StatusBarSetItemLeadingControl` 一致）；重复 id 时作用于第一个匹配项并返回 1，不新增“重复即拒绝”的特例；文档建议宿主使用唯一 id；
- **仅对已挂载槽生效**：避免“先设 true、后挂槽被复位”的隐性丢失；宿主顺序固定为“挂槽 → 设置 interactive”；
- 替换槽（再次调用挂载 CABI）→ 现有逻辑复位 `false`，宿主要重新设置；删除 Tab/段 → 标志随条目消失；
- `interactive` 任意非 0 视为 true；
- 不新增 getter；测试以行为断言（切页/段事件）。

### 4.2 C++ Binding

`binding/include/UICornerstone.h`（UICornerstone 类，紧邻既有槽 API）：

```cpp
bool TabSetTabLeadingInteractive(Control& tab, int index, bool interactive);
bool StatusBarSetItemLeadingInteractive(Control& bar, const std::string& id, bool interactive);
```

`binding/src/DynamicApi.h/.cpp` 增加 `fnTabSetTabLeadingInteractive` / `fnStatusBarSetItemLeadingInteractive` 并 `RESOLVE`；`binding/src/UICornerstone.cpp` 转发（句柄无效/函数缺失返回 false）。

### 4.3 与解析/既有行为的关系

- 声明式解析路径不变（仍使用内部 setter 置 true）；
- CABI 挂载默认 `false` 不变（兼容既有宿主）；
- Tab 换序/移动时标志随 Tab 条目移动（内部字段），但索引变化，宿主需按新索引重设；文档明确；
- 事件派发逻辑（`TabControl.cpp:388-403`、`StatusBar.cpp:443`）不变。

### 4.4 手册

- `docs/appendix/capi.html`：在 Tab/Status 槽 API 附近补两行 setter 与语义；
- `docs/appendix/binding.html`：对应 Binding 方法；
- `docs/controls/tabcontrol.html` / `statusbar.html`：补“运行期槽交互标志”说明（默认 legacy，声明式 true）。

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 槽未挂载时设置 → 后续挂载复位 | 明确返回 0 并文档化顺序 |
| 索引在换序后失效 | 标志随条目移动；宿主按新索引重设；文档说明 |
| id 重复/空 | Status 按 id **首匹配**（与既有 `StatusBarSetItemLeadingControl` 一致）；重复 id 作用于第一个匹配项并返回 1；空 id / id 不存在返回 0 |
| 既有宿主误以为 CABI 默认声明式 | 默认仍 legacy；仅显式调用 setter 改变 |
| 无 getter 导致调试困难 | 行为断言；后续可加只读 getter（另议） |

## 6. 测试计划

新增 `test_cr_leading_interactive.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | Tab 槽挂载后设 interactive=1，点击槽区域 | 当前页索引不变；页签未切换 |
| T2 | Tab 设 0，点击槽区域 | 切页（legacy） |
| T3 | Status 槽挂载后设 1，点击槽 | 段 onClick/菜单不触发 |
| T4 | Status 设 0，点击槽 | 段 onClick 触发（legacy） |
| T5 | 替换槽（重新挂载）后 | interactive 复位 false（行为 legacy）；再设 1 恢复抑制 |
| T6 | 非法参数：错误实例（不触发 Debug 断言）、空句柄、Tab 索引越界、空 id、id 不存在、槽未挂载 | 分别返回 0；不崩溃；无断言 |
| T6b | Status 重复 id（第一个已挂槽） | 首匹配语义：返回 1，仅第一个匹配项被设置；宿主应使用唯一 id |
| T7 | C ABI + Binding | 两 setter 返回与行为一致 |
| T8 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED；Schema strict PASS |
| T9 | Binding 降级 | 无效 Control/实例时返回 false，不崩溃（函数缺失降级路径以代码审查确认，运行期不可模拟；DynamicApi 解析处已注记） |

## 7. 交付计划

1. ABI 头 + 实现（2 个函数）；
2. Binding（2 方法 + DynamicApi）；
3. 测试与手册；
4. 回归/发布同步；清单「引擎」置 closed。

## 8. 评审关注点

1. 采用专用 ABI（方案 A）是否接受（对比通用属性方案）；B1/B2 已按评审修订（getTabs 读取 / 无断言入口）；
2. “仅已挂载槽可设置”的约束是否接受（推荐；避免顺序陷阱）；
3. 是否需要只读 getter（本设计不提供）；B3 已按“保持首匹配语义”修订；
4. Tab 用索引、Status 用 id 的定位方式是否与设计器预期一致。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-01 | 初版：确认内部 `leadingInteractive` 已存在但无公开 ABI；新增两个 setter + Binding；仅已挂载槽生效；测试 T1~T8；待评审 |
| v2 | 2026-12-01 | 回应评审：B1 改用 `getTabs()[index].leadingControl`（无 getTabLeadingControl）；B2 入口改无断言 `ownsControl`+`dynamic_cast`（错误实例不触发 Debug 断言）；补换序/重复 id/顺序说明与 T6 覆盖；待复核 |
| v3 | 2026-12-01 | 回应复核 B3：Status 重复 id 保持**首匹配**语义（与 StatusBarSetItemLeadingControl 一致），T6b 断言返回 1 且仅第一个匹配项被设置；T6 拆分 id 不存在/槽未挂载/空句柄；补 T9 Binding 降级；待复核 |
| v4 | 2026-12-01 | 实施：C ABI 两 setter（无断言 ownsControl 入口）+ Binding + DynamicApi；StatusBar 增只读 getStatusItems；T6b 断言第二重复项未设置；测试 22/22；回归 86→87 OK；手册更新 |
