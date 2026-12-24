# CR20261211005 设计：标准加载 context-menu-id 目标绑定（13 G4）

> 状态：**已闭环（2026-12-20 引擎实施交付；设计器实现/联调复验与用户视觉验收通过；设计器项/引擎项双方 closed）**
> CR：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261211005（设计器 closed / 引擎 closed，已闭环）
> 类型：requirement（标准加载器 ContextMenu 目标绑定缺口，13 v2.9 G4；不阻塞 CR20261211002/003）
> 关联：`design/13_标准加载器兼容性缺口_评审意见.md`（§3.2/§7 v2.9.1）、`requirements/CR20261121001_Declarative_Slot_Controls_Design_评审意见.md`（N3 边界）、CR20261110003/CR20261202001/CR20261211001（ContextMenu 派发/首次置顶/生命周期）
> 评审记录：设计器 `Temp/CR20261211005_Design_Review.md`（2026-12-20，v1 有条件通过→v2 复审通过；§7/§7.4 设计器实现/联调复验与用户视觉验收通过）
> 状态与边界：已按评审通过的设计 v2 实施、验证并交付；设计器项与引擎项双方 closed，CR20261211005 闭环（详见 §10）。

## 1. 问题与现状

### 1.1 缺口

- 标准布局目前只支持控件级内嵌 `"context-menu": { "items": [...] }`：
  - `LayoutParser::parseControl()` 在控件创建尾段发现 `context-menu` object 时 `make_shared<ContextMenu>(parent, 1, 1)`、填充 `MenuPanel`，再调用 `ControlImpl::setContextMenu(cm)`（`src/LayoutParser.cpp:474-483`）；
  - 目标控件通过 `m_contextMenu`（强 `shared_ptr`）持有内嵌菜单。
- 设计器实际使用独立 `type:"context-menu"` 控件 + `.csd metadata.contextMenuTargets` 映射，运行时通过 `UICornerstone_SetPtr(inst, target, "context-menu", menu)` 绑定；标准布局没有对应的目标绑定字段，加载后独立菜单存在但目标控件右键不弹出（13 G4）。
- `context-menu-id` 当前在源码/`PropertyNames.h`/schema 中不存在。

### 1.2 现有 ContextMenu 相关机制

| 机制 | 现状 | 代码位置 |
|---|---|---|
| 内嵌 `context-menu` | `parseControl` 尾段创建 `ContextMenu` 并 `setContextMenu`，由目标强持有 | `src/LayoutParser.cpp:474-483` |
| 独立 `type:"context-menu"` | `parseContextMenu` 创建、解析 items/rect/close 键、注册 `m_controlsById[id]`、`create/syncSize`、push `m_popupLifetime` | `src/LayoutParser.cpp:3178-3299` |
| 运行期绑定 | `ControlImpl::setPtrProperty("context-menu", ...)` / `setContextMenu`；`m_contextMenu` 为 `shared_ptr`；`getContextMenu()` 返回它 | `src/ControlBase.cpp:947/1496-1505` |
| 右键派发 | `handleEvent`/`dispatchToChild` 右鼠标按下先子控件后父级尝试菜单；`tryOpenContextMenu` 检查可见/启用/命中后 `show(x,y)`；菜单 `isContainsPoint` 覆盖面板 | `src/ControlBase.cpp:507-565/620-635` |
| 菜单生命周期 | 布局创建的 Popup（含 ContextMenu）由 `m_popupLifetime` → 实例 `layoutPopupPool` 持有；`releaseLayout`/`DestroyControl` detach/hide 并释放；内嵌菜单不在池中，由目标强持有 | `src/UIContext.cpp:63-134`、`src/UICornerstoneAPI.cpp:1902-2020/3364-3405` |
| C ABI 绑定 | `CreateContextMenu` 加入 `popupPool`；`SetPtr("context-menu", ...)` 写强 `m_contextMenu` | `src/UICornerstoneAPI.cpp:2673` 等 |

### 1.3 必须定义的边界（来自 CR + 13 G4 + N3）

1. 目标控件 JSON 支持 `context-menu-id`，全部控件创建后延迟绑定；目标/菜单创建顺序无关；
2. 菜单 id 缺失（目标引用不存在/非菜单控件）、菜单 id 重复：warning，不影响宿主加载；
3. 同一菜单允许多个目标引用；
4. 菜单销毁/目标销毁解绑，不悬挂；
5. 与内嵌 `context-menu` 对象共存时显式 id 优先或报错，必须定一种并测试；
6. 自引用/循环：不解析或 warning；
7. 设计器导出优先使用 `context-menu-id`，旧 `.csd metadata` 兼容迁移（设计器侧工作；本设计只保证标准布局消费与运行时语义）；
8. 不纳入 CR20261211002/003；不新增 C ABI/Binding 函数，不新增运行时属性键。

## 2. 目标与非目标

**目标**

1. 标准布局 JSON 目标控件支持 `"context-menu-id": "<menuId>"`（非空 string）；
2. 所有 controls/layouts/dialogs（含组件展开后）解析完成后统一延迟绑定；目标/菜单创建顺序任意；
3. 同一独立菜单可被多个目标引用；目标右键走既有 `tryOpenContextMenu` 派发与首次置顶/位置/关闭逻辑；
4. 缺失/重复/非 ContextMenu 引用/自引用/组件外引用失败均 warning 且不中断布局加载；
5. 菜单销毁/目标销毁后解绑，无悬挂；`UICornerstone_DestroyControl(menu)` 后所有绑定目标不再打开该菜单；
6. 与内嵌 `context-menu` 共存时显式 id 优先（明确、可测试）；内嵌对象单独使用时保持旧行为；
7. 不新增 C ABI/Binding 运行时 API/属性键；只新增 JSON 键 `context-menu-id`（`PropertyNames.h` 常量 + schema），更新 validator/测试/用户手册；
8. 现有 `test_contextmenu`、`test_cr_contextmenu_dispatch/sync/position/first_open`、`test_cr_layout_popup_lifetime` 全部不回归。

**非目标**

- 不改变 ContextMenu 弹窗视觉、定位、首次置顶、item 槽、嵌套菜单限制；
- 不新增 `context-menu` 运行时属性 Set/Get 通道（仍为 JSON 键 + `SetPtr("context-menu")`）；
- 不实现设计器端导出/迁移 UI（设计器侧另行实施）；
- 不做菜单项的任意嵌套/动态置换；
- 不在 validator 中做跨控件语义解析（只做 schema 类型/未知键校验；缺失/重复由运行时 warning，本 CR 不新增 validator 语义错误）；
- 不改变 `SetPtr("context-menu")` 与内嵌 `context-menu` 的既有强持有所有权模型（仅在销毁时做有效性保护，见 §4.4）。

## 3. 方案比较

### 3.1 绑定解析方式

| 方案 | 说明 | 评价 |
|---|---|---|
| A. `parseControl` 立即查找 `m_controlsById[id]` | 目标/菜单顺序敏感，菜单未创建时失败 | 不满足“创建顺序无关”，不采用 |
| B. 解析期记录 pending，全部 controls/dialogs 创建完成后统一解析（`applyPendingContextMenuBindings`） | 与现有 parts/字体延迟阶段一致；顺序无关、可统一 warning/去重、可处理组件前缀 | **采用** |
| C. 运行期每次右键按 id 现查 | 需要保留 id 表并在删改后维护；右键热路径查表+错误处理；与现有 `tryOpenContextMenu` 结构不符 | 不采用 |

### 3.2 目标侧绑定所有权

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 全部沿用强 `shared_ptr`，菜单销毁时遍历/注册目标反向解绑 | 需要 ContextMenu 维护目标表、处理替换/共享/子树销毁；目标强持有会让被 Destroy 的布局菜单无法自然析构 | 不采用（改动面大、易漏解绑） |
| B. ID 绑定使用弱引用 `weak_ptr<ContextMenu>`；菜单仍由 `layoutPopupPool`/`m_popupLifetime` 持有；内嵌/SetPtr 保持既有强引用 | 菜单销毁/释放后弱引用自然失效；多目标共享简单；不改 C ABI/Binding；销毁瞬间用 `detachForReload` 失效标志兜底临时强引用 | **采用** |
| C. 目标只存菜单 id 字符串，运行时再查 parser 注册表 | 需要 parser 长期存活并暴露注册表；布局载入后 parser 即销毁；不可行 | 不采用 |

### 3.3 与内嵌 `context-menu` 共存

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 显式 `context-menu-id` 优先；两者同时出现 warning 并忽略内嵌对象 | 语义明确，导出迁移期优先新字段；ID 解析失败也不静默回退旧对象，避免隐藏配置错误 | **采用** |
| B. 两者同时出现报 validator Error / 运行时忽略整个控件 | 强制迁移；但旧工程兼容风险大，运行期行为不平滑 | 不采用 |
| C. ID 失败/缺失时回退内嵌对象 | 看起来兼容，但会掩盖错误 ID 并让设计器导出迁移结果不确定 | 不采用 |

字段类型处理：`context-menu-id` 为非空 string → 显式 ID 模式；缺失/空串/非 string → 不进入 ID 模式（非 string/空串 warning once；非 string 在 strict validator 阶段也会被 schema 拒绝；空串允许 string 但在运行期视为无效并 warning）。

**显式 ID 的清除优先规则（评审 P0-1）**：目标一旦进入显式 ID 模式，排队时就立即清除该目标已有强/弱 `context-menu` 绑定（包括组件模板根已创建的内嵌 `context-menu`、模板内层已解析/待解析的局部 ID 请求），并撤销该目标先前的 pending 请求；无论该显式 ID 最终解析成功、失败或歧义跳过，目标都不得回退到旧的内嵌对象/内层绑定。详见 §4.3/§4.4。

### 3.4 重复菜单 id

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 重复 id warning，标记该 id 歧义，引用该 id 的目标不绑定 | 避免悄悄选错菜单；加载继续；行为确定 | **采用** |
| B. first-wins 或 last-wins | 依赖解析顺序，跨组件/i18n 容易误用；仍要 warning | 不采用 |

### 3.5 自引用/循环

目标→菜单是单跳引用；只允许 **非 ContextMenu 控件** 作为目标；`type:"context-menu"` 自身出现 `context-menu-id` 时 warning 并忽略（不绑定到任何菜单）。这样菜单→目标/菜单链不会形成强/弱 ownership 环，也不存在自引用。

## 4. 详细设计

### 4.1 JSON 键、PropertyNames 与 Schema

1. `include/PropertyNames.h`（JSON 键区，靠近 `kJsonContextMenu`）新增：
   ```cpp
   PROP_CONSTEXPR const char* kJsonContextMenuId = "context-menu-id";  // CR20261211005：延迟绑定独立 ContextMenu id
   ```
   - 这是**布局 JSON 键**，不是 ControlImpl 运行时属性键：不加入 `ControlImpl::set*/get*Property`，不新增 C ABI/Binding 函数；`docs/appendix/properties.html` 明确说明。
2. `docs/schema/declarative-ui.schema.json`：在 `$defs/common.properties` 中 `context-menu` 旁新增：
   ```json
   "context-menu-id": {
     "type": "string",
     "description": "CR20261211005：独立 ContextMenu 控件 id；全部控件创建后延迟绑定；与 context-menu 共存时优先；顺序无关，缺失/重复仅 warn"
   }
   ```
   其他控件通过 `allOf: [$ref: #/$defs/common]` 自动允许该键；common/控件定义仍 `additionalProperties: false`，`context-menu-id` 必须注册到 `PropertyNames.h` 以通过 validator 的键集校验。
3. `LayoutValidator` 无需改代码：schema 键校验 + `PropertyNames` 提取自动接受 string；非 string 被 schema 拒绝。缺失目标/重复 id 是语义运行期问题，validator 不做跨控件解析；提供一个正例和负例布局回归（见 §5）。

### 4.2 LayoutParser 状态与延迟阶段

`include/LayoutParser.h` 新增私有状态（随 `parseLayout()` 开始和 `clear()` 重置）：

```cpp
struct PendingContextMenuBinding {
    weak_ptr<ControlImpl> target;
    string menuId;
    string targetId;     // 仅用于诊断
    string sourcePath;   // 诊断路径（采集时 JSON 路径，可空）
};
vector<PendingContextMenuBinding> m_pendingContextMenuBindings;
unordered_map<string, weak_ptr<ContextMenu>> m_contextMenuById;
unordered_set<string> m_duplicateContextMenuIds;
unordered_set<string> m_contextMenuWarned;   // warning 去重（同次 LoadLayout）

void registerContextMenuId(const string& id, const shared_ptr<ContextMenu>& menu);
void applyPendingContextMenuBindings();
```

- `parseLayout()` 起始清空上述状态（与 `m_pendingComponentParts`/`m_pendingCheckBoxCaptions` 并列）；`clear()` 同样清理；
- `parseContextMenu()` 在提取 `id` 后、创建完成返回前调用 `registerContextMenuId(cmId, cm)`：
  - `cmId` 为空：不注册（该菜单不可被 id 引用，不报错）；
  - 首次出现且在 `m_contextMenuById` 中：`m_contextMenuById[cmId] = weak_ptr(cm)`；
  - 再次出现同一 id：插入 `m_duplicateContextMenuIds`，记录一次 warning：
    `duplicate context-menu id "<id>"; targets referencing it will not be bound`（同 id 重复多次只报一次）；不改变先注册项但解析时直接跳过该歧义 id；
  - 独立 `type:"context-menu"` 可出现在 `controls`/`layouts`/`dialogs`/组件展开树任意位置，都会经过 `parseContextMenu()` 注册。

### 4.3 目标解析队列（`parseControl` 尾段）

`parseControl()` 正常控件创建尾段（`adoptContext(result)` 之后、现有内嵌 `context-menu` 创建块之前）加入：

```cpp
bool queuedIdBinding = false;
if (result && j.contains(PropertyNames::kJsonContextMenuId)) {
    const auto& idVal = j[PropertyNames::kJsonContextMenuId];
    if (idVal.is_string() && !idVal.get<string>().empty()) {
        if (dynamic_cast<ContextMenu*>(result.get())) {
            warnContextMenuOnce("self:" + ..., "context-menu-id ignored on context-menu control");
        } else if (auto target = std::dynamic_pointer_cast<ControlImpl>(result)) {
            const string menuId = idVal.get<string>();
            const string targetId = j.value(PropertyNames::kId, string());
            const string savedJsonPath = m_currentJsonPath;   // 诊断用（可空/父路径）
            // P0-1：进入显式 ID 模式即刻清除已有强/弱绑定
            // （组件模板根内嵌菜单由模板 parseControl 尾段先设置，此处必须清掉）
            target->clearContextMenuBinding();
            // P0-1：同一目标只保留最新显式请求（外层组件实例覆盖模板内层请求）；
            // 内层 pending 被移除，外层失败时不会残留内层绑定。
            erasePendingContextMenuForTarget(target.get());
            if (j.contains(PropertyNames::kJsonContextMenu) && j[PropertyNames::kJsonContextMenu].is_object()) {
                warnContextMenuOnce("precedence:" + targetId,
                                    "both context-menu-id and context-menu present; context-menu-id takes precedence");
            }
            m_pendingContextMenuBindings.push_back({
                target, menuId, targetId, savedJsonPath
            });
            queuedIdBinding = true;
        }
    } else {
        warnContextMenuOnce("invalid:" + ..., "context-menu-id must be a non-empty string; ignored");
    }
}
if (result && !queuedIdBinding && j.contains(PropertyNames::kJsonContextMenu) &&
    j[PropertyNames::kJsonContextMenu].is_object()) {
    // 既有内嵌 context-menu 创建逻辑保持不变
}
```

规则细化：

- 仅当控件成功创建且是 `ControlImpl` 才排队；`type:"context-menu"` 自身出现 `context-menu-id` 按 §3.5 warning 并忽略，不进入队列/不创建内嵌菜单；
- **显式 ID 进入即清除旧绑定（P0-1）**：对非 ContextMenu 目标，合法非空 `context-menu-id` 在排队时立即调用 `target->clearContextMenuBinding()`（同时清空 `m_contextMenu` 强引用与 `m_contextMenuRef` 弱引用），并删除 `m_pendingContextMenuBindings` 中指向同一 `target.get()` 的所有旧 pending 项（包括模板内层 `context-menu-id` 排队项），然后只加入当前最新请求。由此：
  - 组件模板根内嵌 `context-menu` 已由模板解析设置强引用，外层实例节点显式 `context-menu-id` 排队时即被清除；
  - 模板内层先排队的局部 ID 弱绑定请求被移除；外层显式 ID 失败/歧义跳过时目标保持无菜单，不会回退旧模板内嵌菜单或内层局部绑定；
  - 外层显式 ID 成功时绑定外层目标菜单，覆盖内层/模板内嵌设置（最外层实例请求为最新请求，解析顺序保证其最后排队）；
- `context-menu-id` 是非空 string 时，即使同时带 `context-menu` object 也不创建内嵌菜单（显式 id 权威）；若该 id 最终解析失败仍不创建内嵌菜单（不回退；见 §3.3）；ContextMenu 自身有效 `context-menu-id` 分支同样置 `queuedIdBinding=true` 跳过内嵌对象创建（非阻塞实施注意 2）；
- 进入内嵌 `context-menu` 创建分支（`!queuedIdBinding` 且存在合法 object）时，创建并 `setContextMenu(cm)`（自动清弱绑定）后同样 `erasePendingContextMenuForTarget(ci)`：外层实例无 `context-menu-id` 但带内嵌对象时覆盖模板内先前 pending 的局部 ID 弱绑定，防止后续弱绑定反向覆盖外层强绑定（非阻塞实施注意 1）；
- 字段为空串/非字符串：不进入显式 ID 模式，不清除目标既有绑定；warning once（同一次 load 同原因）并忽略该字段；若同时有合法 `context-menu` object，按旧逻辑创建内嵌菜单；
- 目标 id 仅用于日志；实际 pending 以 `weak_ptr<ControlImpl>` 指向已创建控件，不按 target id 二次查找，因此目标 id 重复不影响绑定（组件/无 id 目标也可绑定）；
- warning 去重：`m_contextMenuWarned` 按“类型 + 相关 id/控件 id”记录，同一次布局加载同一问题只输出一次，避免大量同类 warning 刷屏；不同目标/不同 id 的 precedence warning 可各自一次；
- 诊断上下文：pending 保存 targetId 与采集时 JSON path；apply 阶段 warning 显式携带 `context-menu-id`、targetId 与原因（避免复用 stale `m_currentJsonPath` 导致看不出目标）；
- `parseControl` 顶层裸 `menu-bar` 分支提前 `return nullptr` 且由 `m_menuBars` 管理（历史路径）；不在此追加 context-menu-id 绑定支持（该分支不作为右键菜单目标），在设计边界注明。

### 4.4 `applyPendingContextMenuBindings()` 与无悬挂保证

在 `parseLayout()` 中，`applyPendingComponentParts()` 之后、`resolveFontInheritance()` 之前调用（此时所有 controls/dialogs 与组件展开已完成）：

```cpp
void LayoutParser::applyPendingContextMenuBindings() {
    unordered_set<string> warned;
    auto warnOnce = [&](const string& key, const string& msg) {
        if (warned.insert(key).second) logWarn(msg);
    };
    for (auto& pending : m_pendingContextMenuBindings) {
        auto target = pending.target.lock();
        if (!target) continue;
        const string who = pending.targetId.empty() ? string("<no-id>") : pending.targetId;
        auto fail = [&](const string& reason) {
            // 显式模式失败/跳过：保持/恢复为无强/弱绑定，绝不回退旧对象/内层绑定
            target->clearContextMenuBinding();
            warnOnce(reason + ":" + pending.menuId,
                     "context-menu-id \"" + pending.menuId + "\" on control \"" + who +
                     "\": " + reason + "; ignored");
        };
        auto menuIt = m_contextMenuById.find(pending.menuId);
        if (menuIt == m_contextMenuById.end()) {
            if (m_controlsById.count(pending.menuId))
                fail("does not reference a context-menu control");
            else
                fail("not found");
            continue;
        }
        if (m_duplicateContextMenuIds.count(pending.menuId)) {
            fail("ambiguous duplicate context-menu id");
            continue;
        }
        auto menu = menuIt->second.lock();
        if (!menu || !menu->isBindingValid()) {
            fail("context-menu unavailable or detached");
            continue;
        }
        if (target.get() == menu.get()) {
            fail("self reference");
            continue;
        }
        target->setContextMenuRef(menu);   // 内部保存 weak_ptr，清除强引用
    }
    m_pendingContextMenuBindings.clear();
    m_contextMenuById.clear();
    m_duplicateContextMenuIds.clear();
}
```

目标侧 `ControlImpl` 增加（`include/ControlBase.h` + `src/ControlBase.cpp`）：

```cpp
shared_ptr<ContextMenu> m_contextMenu;      // 既有：内嵌 context-menu / SetPtr 强持有
weak_ptr<ContextMenu>   m_contextMenuRef;   // 新增：CR20261211005 ID 延迟绑定（由 layoutPopupPool 持有；默认空）

void setContextMenu(shared_ptr<ContextMenu> menu);            // 强持有；清空 m_contextMenuRef
void setContextMenuRef(const weak_ptr<ContextMenu>& menu);    // 内部：弱绑定；清空 m_contextMenu
void clearContextMenuBinding();                               // 清空强+弱（ID 进入/失败/SetPtr(nullptr)）
shared_ptr<ContextMenu> getContextMenu() const;               // 定义移出到 ControlBase.cpp（需完整 ContextMenu 类型）
shared_ptr<ContextMenu> getOwnedContextMenu() const;          // 仅返回强持有内嵌/SetPtr 菜单，供 UIContext detach 使用
```

规则：

1. `setContextMenu(shared_ptr)`（内嵌/`SetPtr` 现有路径）保存强引用并清空 `m_contextMenuRef`（显式新绑定覆盖旧 ID 绑定）；`setContextMenu(nullptr)`/`clearContextMenuBinding()` 同时清空强与弱；`setContextMenuRef(weak)` 保存弱引用并清空强引用（解析期成功路径调用；确保显式 ID 权威）；
2. `ControlImpl::setPtrProperty("context-menu", ...)` 必须统一走上述入口（修复评审 P0-1 的旁路）：
   ```cpp
   if (prop && strcmp(prop, PropertyNames::kPropContextMenu) == 0) {
       if (!value) { clearContextMenuBinding(); return 1; }   // 同时清强+弱
       auto* cm = dynamic_cast<ContextMenu*>(reinterpret_cast<Control*>(value));
       if (cm) {
           setContextMenu(std::dynamic_pointer_cast<ContextMenu>(cm->getThis())); // 设强、清弱
           return 1;
       }
       return 0;   // 非 ContextMenu 指针保持既有返回 0 且不改变绑定
   }
   ```
   - `SetPtr("context-menu", nullptr)` 清空强/弱两者，旧 ID 绑定不残留；
   - `SetPtr("context-menu", m2)` 设置强 m2 并清弱：之后 `DestroyControl(m2)` 使 m2 失效，但原 ID 弱绑定已被永久清除，不会复活旧 ID 菜单；
   - 仅 `SetPtr` 的合法强绑定/清空语义不变；不新增 C ABI/Binding 函数；
3. `getContextMenu()` 有效解析顺序：强 `m_contextMenu` 非空 → 取它；否则 `m_contextMenuRef.lock()`；结果若 `!menu->isBindingValid()` 返回空；无效/过期返回空；
4. `tryOpenContextMenu()` 改为先取 `auto menu = getContextMenu();`，空则返回 false；局部 `menu` 锁住整个 show 调用期间；其余可见/命中/已显示不重复 show 语义不变；
5. `UIContext::detachEmbeddedContextMenus()` 改用 `getOwnedContextMenu()`：只 detach 真正由目标强持有的内嵌/SetPtr 菜单；ID 绑定的布局菜单由 `layoutPopupPool`/`detachLayoutPopup` 独立管理，不因销毁某个目标子树而被错误摘除/共享菜单被破坏；
6. `ControlImpl::getContextMenu()`/`getOwnedContextMenu()` 需完整 `ContextMenu` 类型，声明放头文件、实现放 `ControlBase.cpp`（已 include `ContextMenu.h`）；
7. 拷贝构造/赋值：`m_contextMenuRef` 不复制（默认空；与绑定的原目标身份绑定；现有强 `m_contextMenu` 的拷贝/赋值行为保持现状不变）；解析/拷贝后未显式重设的目标无 ID 菜单绑定，避免意外共享弱引用。

### 4.5 菜单销毁/重载失效与解绑

`include/ContextMenu.h` + `src/ContextMenu.cpp` 增加：

```cpp
bool isBindingValid() const { return m_bindingValid; }
private: bool m_bindingValid = true;
```

- `ContextMenu::detachForReload()` 置 `m_bindingValid = false` 后调用 `Popup::detachForReload()`（隐藏菜单与内部 `m_menuPanel`）。`detachForReload` 只在布局 reload / `DestroyControl` / 池清理时调用；普通 `close()` 不调用，不改变正常关闭/复用；
- `UICornerstone_DestroyControl` 对 Popup 已调用 `detachForReload()`；`dropPopupPoolsForControl`/`detachEmbeddedContextMenus`/`detachLayoutPopup` 路径同样走 `detachForReload`；因此被销毁/重载的菜单立即失效，即使还有临时强引用持有对象，目标 `getContextMenu()` 也返回空、不再打开；
- 正常销毁流程：`DestroyControl(menu)` → 从 `layoutPopupPool`/`popupPool` 移除 → `detachForReload` 使失效 → 池引用释放 → 若目标仅持弱引用，菜单对象自然析构；所有指向它的目标弱引用变空；目标本身仍有效、可继续使用（无菜单）；
- 目标销毁（`DestroyControl(target)` 或父容器销毁）：目标 `weak_ptr` 释放，无悬垂；布局菜单仍由 `layoutPopupPool` 持有，其他引用同一菜单的目标继续正常工作；
- 布局 reload（`LoadLayout` 替换旧布局）：`releaseLayout` detach 旧 popup + 清池；旧目标随旧根树释放；新解析重新创建并绑定新菜单；旧菜单因 `m_bindingValid=false` 不会被旧目标误开；
- 所有目标共享菜单的弱引用，不改变 `layoutPopupPool` 的所有权。

### 4.6 组件展开与 ID 前缀

组件模板展开时（`instantiateComponent`：`replacePlaceholders` → `injectNestedComponentPartOverrides` → `remapEvents` → `prefixIds`）可能出现：

1. 模板内目标引用**模板内**独立 `type:"context-menu"`（如模板 id `cm` → 展开后 `inst__cm`）；
2. 模板内目标引用**模板外全局**独立菜单（如全局 id `globalCm`）。

设计（P0-2 修订）：

- 在 `prefixIds(expanded, idPrefix)` 前，调用专用 `collectLocalContextMenuIds(expanded, localContextMenuIds)`：只递归收集 JSON 对象中 **`"type": "context-menu"` 且 `"id"` 为非空字符串的控制节点** id；**不得**收集 TreeView `items[].id`、ListView `rows[].id`、Menu/MenuBar/ContextMenu item 的 `id`、Tab/列/表格数据等任意非 ContextMenu 对象的 `"id"`；
- `prefixIds` 遍历到对象含 `context-menu-id` 字符串值 `v` 时：
  - 若该对象是**组件实例节点**（`"type"` 属于 `m_components` 的组件名）→ **不改写**，保留字面量；实例节点的 `context-menu-id` 仅按顶层/全局最终 id 解析（见下）；
  - 否则若 `localContextMenuIds.count(v)` → 改写为 `idPrefix + "__" + v`；否则保持字面量（即使 `v` 与某 TreeView item/ListView row/Menu item 的 id 同名也不改写）；
- 这样模板内局部 ContextMenu id 与目标引用使用同一前缀，展开后能在全局延迟阶段匹配；外部全局菜单引用继续直接匹配顶层 ID；数据条目 id 同名不会误解前缀；
- 若模板内局部 ContextMenu id 与外部全局 id 同名，非组件实例控制节点上的引用按局部优先改写（local-first，文档注明）；需要引用同名全局菜单时避免局部冲突；
- 嵌套组件递归：每层 `instantiateComponent` 以自己最终 `instanceId`（已被外层前缀过的值）为本层 prefix，逐层处理本层模板内的本地 ContextMenu 引用；
- **组件边界（P1-2）**：
  - 不支持跨组件模板引用外层模板的局部菜单：内层组件模板独立实例化时其 `localContextMenuIds` 只包含内层模板的 ContextMenu；内层目标 `context-menu-id` 指外层局部菜单 id 时保持字面量、按全局查找失败并 warning（不绑定）。需要跨组件共享菜单请使用顶层全局 ContextMenu id，或把菜单放入引用方组件自己的模板；
  - 组件实例节点（外层 JSON `type:"ComponentName"`）上的 `context-menu-id` 由外层 `parseControl` 尾段使用原始实例 JSON 解析，**仅解析顶层/全局 ID**；若写成其自身模板展开后的局部菜单 id（如模板内 `cm` 实际注册为 `inst__cm`），不会自动加前缀，按全局查找失败并 warning；
- 占位符 `"context-menu-id": "{{menuId}}"` 在 `replacePlaceholders` 后得到实际值，再按上述规则判断是否属于本模板的 ContextMenu local ids；
- 组件内独立菜单由 `parseContextMenu()` 正常 `m_popupLifetime.push_back(cm)`，进入实例 `layoutPopupPool`；展开后的目标仍通过 `parseControl` 尾段排队。

### 4.7 解析时序图

```mermaid
flowchart TD
    A[parseLayout 开始：清空 pending/registry/warn] --> B[parseComponents]
    B --> C[遍历 controls/layouts 逐个 parseControl]
    C --> D{控件 JSON 有合法 context-menu-id?}
    D -- 否 --> E[既有内嵌 context-menu 处理]
    D -- 是且目标非 ContextMenu --> F[登记 PendingContextMenuBinding weak target]
    F --> G[跳过内嵌 context-menu 并 warning（如同时存在）]
    E --> H[parseContextMenu: 注册菜单 id; 重复标记歧义并 warning]
    F --> H
    H --> I[解析 dialogs / 组件展开]
    I --> J[applyPendingComponentParts]
    J --> K[applyPendingContextMenuBindings：按 id 绑定 weak_ptr 或 warning]
    K --> L[resolveFontInheritance / finalize caption]
    L --> M[返回 root；布局菜单由 m_popupLifetime 移入 layoutPopupPool]
```

### 4.8 设计器/迁移兼容边界（评审 P1-1/P1-2 契约）

以下为引擎侧确认的边界与设计器迁移/集成契约（设计器实现归设计器侧 CR，本引擎 CR 只提供 JSON 契约与运行时能力）：

1. **bench/画布根目标**：`context-menu-id` 是控件 JSON 字段；画布/bench 根不是 `controls`/`layouts` 中的控件节点，没有可承载该字段的 JSON 对象。本 CR **不新增**根级命中字段；bench 根目标继续使用现有兼容路径——`.csd metadata.contextMenuTargets` + 运行期 `SetPtr("context-menu", menuHandle)`（设计器预览 `ApplyContextMenuTargets` / 导出宿主初始化代码沿用 `SetPtr`，普通控件目标迁移为 `context-menu-id`）。不静默丢弃根目标配置；若未来需要根级声明字段另立 CR。
2. **schema 自动属性行（设计器侧配合）**：`context-menu-id` 进入 `$defs/common` 后，设计器通用属性面板的 schema 合并逻辑会为所有控件自动生成该字符串行；设计器侧应将 `context-menu-id` 加入通用属性跳过列表（与既有 `context-menu` 相同的 `kSkip` 处理）或提供专用只读/选择行，由现有 ContextMenu→目标控件 UI 统一维护，避免用户直接编辑原始 JSON 键。引擎侧需保留 `$defs/common` 声明以供 validator 校验。
3. **多目标与迁移/导出**：引擎支持一个菜单 id 被多个目标引用；设计器旧 `m_contextMenuTargets` 为 `menuId → 单 targetId`，迁移时按目标反向写 `context-menu-id`（更新目标 JSON 节点），支持多个目标或至少手写/标准加载多目标；`metadata.contextMenuTargets` 仅保留给 bench 根/无法承载字段的兼容目标。预览 `ApplyContextMenuTargets` 应合并 metadata 与目标 `context-menu-id`；导出 JSON 优先 `context-menu-id`；C/C++ 生成代码可保留 `SetPtr("context-menu", menuHandle)` 作为旧 DLL/兼容兜底——引擎运行期允许同一目标先有 `context-menu-id` 弱绑定再被 `SetPtr` 强绑定覆盖（`SetPtr` 清弱），也允许 `context-menu-id` 单独工作。
4. **组件边界**：按 §4.6 —— 跨组件模板引用外层局部菜单不支持（使用全局 id 或放入自身模板）；组件实例节点上的 `context-menu-id` 仅解析顶层/全局 ID。
5. **库/ABI 兼容**：不新增 C ABI/Binding 函数；旧 DLL 不认识 `context-menu-id` 时忽略未知 JSON 键（设计器导出可附 `SetPtr` 兜底）；新 DLL 加载旧布局（仅 `context-menu` 对象或运行时 `SetPtr`）保持原行为。

### 4.9 用户手册/文档更新

- `docs/controls/contextmenu.html`：新增“独立 ContextMenu 目标绑定（CR20261211005）”小节，示例同时覆盖目标先于/后于菜单、同一菜单多目标、与内嵌 `context-menu` 共存的优先级、缺失/重复 warning、销毁解绑、组件内引用规则；
- `docs/appendix/declarative-syntax.html`：6.2 通用键表新增 `context-menu-id`（string，JSON-only），6.9 组件速查补充前缀规则；
- `docs/appendix/properties.html`：在说明中注明 `context-menu-id` 不是运行时属性键；无新增 C ABI/Binding 函数；
- `docs/advanced/components.html`：补充组件内局部/外部 `context-menu-id` 解析说明；
- `README.md`：特性摘要与测试列表补 CR20261211005 / 新测试 `test_cr_context_menu_id`；
- `design/API_Mapping_Table.md`：登记 `context-menu-id` JSON 键与既有 `SetPtr("context-menu")` 关系（无新 ABI）；
- 无视觉变化，不新增/修改截图；现有 `contextmenu-overview.png` 等保持不变。

## 5. 测试计划

### 5.1 引擎自动化测试

新增 `test/test_cr_context_menu_id.cpp`（App/最小窗口，`TestRunMain`，`auto=5` + shell `timeout`；测试内用 `UICornerstone_LoadLayout`/`LayoutParser` 两条路径，按现有 `test_cr_contextmenu_*` 风格），加入 `test/CMakeLists.txt` 的 `UI_TEST_EXECUTABLES`：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 目标/菜单顺序 | target 在前、menu 在后 与 menu 在前、target 在后两种 JSON 均加载成功；目标 `getContextMenu()` 等于对应 `ContextMenu`（`dynamic_pointer_cast<ControlImpl>`），右键目标后 `isPopupVisible()==true` 且打开的是该菜单 item 集合 |
| T2 | 多目标共享 | 两个不同控件 `context-menu-id` 指向同一菜单 id；两者 `getContextMenu` 为同一指针；分别右键均可打开；仅销毁其中一个目标另一目标仍可打开 |
| T3 | 缺失/非菜单引用 | 引用不存在的 id、或引用普通控件（如 button id）的 id：`LoadLayout` 返回 1，目标 `getContextMenu()==nullptr`，右键无菜单不崩溃；stdout 日志捕获断言包含一次 `context-menu-id "<id>" on control "<targetId>" ... not found/does not reference` warning；同一缺失 id 多目标只记录一次 |
| T4 | 重复菜单 id | 两个 `type:"context-menu"` 使用相同 `id`，另有目标引用该 id：加载成功，日志捕获断言 duplicate/ambiguous warning 各一次，引用目标不绑定（`getContextMenu()==nullptr`）；其它合法菜单目标仍正常 |
| T5 | 与内嵌 `context-menu` 共存 | 目标同时有有效 `context-menu-id`（菜单 M 有 item A）和内嵌 `context-menu`（item B）：`getContextMenu()` 为 M；右键打开 M 的 item A、不含 B；日志 precedence warning；仅内嵌 object 的旧目标仍按旧行为绑定内嵌菜单 |
| T6 | 显式 id 缺失不回退内嵌 | 同时有无法解析的 `context-menu-id` 和内嵌 object：目标不绑定任何菜单（按 §3.3 不回退），加载成功并 warning |
| T7 | 字段非法/空串 | `context-menu-id:""`、数字/对象/null 类型：加载成功（strict validator 对非 string 报错），运行期 warning 忽略；带内嵌 object 时回退处理后旧内嵌菜单正常；无崩溃 |
| T8 | 销毁解绑 | T1 布局下 `UICornerstone_DestroyControl(inst, menuHandle)`：目标句柄仍有效；`getContextMenu()==nullptr`；右键不弹出；无悬垂/崩溃；多目标共享时所有引用目标均解绑；日志捕获仅精确匹配 `context-menu-id` 相关 warning 断言无 reopen/绑定告警（区分正常销毁其它控件产生的无关日志）；销毁目标后菜单对象仍可由 T2 其它目标正常打开 |
| T9 | 自引用/ContextMenu 目标 | `type:"context-menu"` 自身带 `context-menu-id`（等于自己 id 或另一菜单 id）：忽略并 warning，不形成绑定/环；重复 reload/销毁无泄漏/崩溃 |
| T10 | 组件内引用 | 组件模板内 `context-menu` id `cm` + 目标 `context-menu-id:"cm"` 展开后绑定成功；模板内目标引用外部全局菜单 id 也成功；嵌套组件局部引用按前缀正确解析；两个不同实例互不串绑 |
| T11 | reload/生命周期回归 | 连续 `LoadLayout` 换布局：先保存旧菜单的 `shared_ptr` 保活（测试局部 keeper）与 `weak_ptr`，reload 后在 keeper 存活期断言旧菜单 `isBindingValid()==false`、`layoutPopupPool` 不重复持有；随后释放 keeper，断言旧菜单 `weak_ptr` 过期、旧目标未悬垂；新 id 绑定到新菜单；既有内嵌菜单 reload 行为不回归 |
| T12 | 运行期覆盖/清空与不复活 | 对 ID 绑定目标调用 `SetPtr("context-menu", m2)`：强绑定 m2、弱绑定被清除；`DestroyControl(m2)` 后 `getContextMenu()==nullptr`，原 ID 菜单不复活；`SetPtr("context-menu", nullptr)` 同时清空强/弱绑定，右键无菜单且原 ID 不复活；非 ContextMenu 指针 SetPtr 返回 0 且不改变既有绑定 |
| T13 | 组件模板根内嵌菜单 vs 实例显式 ID（P0-1） | 组件模板根带内嵌 `context-menu`（item E），实例节点带 `context-menu-id`：(a) 指向缺失/重复 id → 根 `getContextMenu()==nullptr`、右键不弹、日志 warning，**不回退模板内嵌菜单 E**；(b) 指向有效菜单 M（item M）→ 根绑定 M、`getOwnedContextMenu()==nullptr`、打开含 M 不含 E（模板内嵌菜单无稳定句柄，按非阻塞注意改用 `getOwnedContextMenu()==nullptr` + 右键/菜单项断言，不依赖其 weak_ptr） |
| T14 | 模板内层绑定被外层显式 ID 覆盖/失败（P0-1） | 组件模板内部目标已有局部 `context-menu-id`（或模板内层模板根绑定）且外层实例节点再带 `context-menu-id` → 外层失败/歧义时内层 pending 被移除、目标无菜单无残留内层绑定；外层成功时绑定外层菜单并覆盖内层/内嵌，两实例互不串绑 |
| T15 | 组件局部 ID 收集域/实例节点/跨模板边界（P0-2/P1-2） | (a) 模板含 TreeView `items[].id`/ListView `rows[].id`/Menu item id 与外部全局 ContextMenu id `menu` 同名，目标 `context-menu-id:"menu"` 指向全局菜单 → 不被加实例前缀，成功绑定全局菜单；(b) 模板内局部 `type:"context-menu"` id 与全局同名时 local-first 改写绑定局部菜单；(c) 组件实例节点 `context-menu-id` 指向全局菜单成功；指向自身模板内部局部菜单 id 不绑定且 warning；(d) 内层组件模板目标引用外层模板局部菜单 id → 不绑定且 warning（跨模板不支持边界） |

补充：
- 右键打开通过 `UICornerstone_ProcessEvents` 注入鼠标事件或用 `handleEvent` 模拟；显示/关闭后调用 `ContextMenuClose` 验证正常复开；
- **日志捕获实现（P1-3）**：`Platform::Log` 输出到 stdout；测试内提供仅测试用的 stdout 捕获 helper（Windows `_dup/_dup2` + 临时文件、POSIX `dup/dup2`，`LoadLayout` 期间重定向、结束后恢复并读回文本；不修改 Platform API、不新增运行时日志钩子）；断言 warning 文本包含 `context-menu-id`、目标 id 与原因，且同问题重复引用只出现一次；至少 T3/T4/T8/T13/T15 验证；
- `applyPendingContextMenuBindings()` warning 文本使用 pending 中的 targetId/source 上下文（不依赖已可能失效的 `m_currentJsonPath`）；
- 既有 ContextMenu 测试全部重跑：`test_contextmenu`、`test_cr_contextmenu_dispatch`、`test_cr_contextmenu_sync`、`test_cr_contextmenu_position`、`test_cr_contextmenu_first_open`、`test_cr_layout_popup_lifetime`、`test_cr_menu_item_events`、`test_cr_menu_item_leading`。

### 5.2 Schema/Validator 测试

- 新增正例布局样本（可放 `layouts/` 供 `layouts_strict` 统一校验和/或 `test/assets` 供引擎测试读取）：包含目标控件 `context-menu-id`、独立菜单、组件内/外引用、多目标、共存字段；
- 新增负例 `tools/tests/bad_context_menu_id_type.json`（`context-menu-id` 非 string，如 number/object），加入 `tools/CMakeLists.txt` 的 `BAD_LAYOUTS`；ctest 预期 66 → 67（含新增负例，具体计数以实际实现为准），`validate_layout --strict` 正例 PASS、负例 FAIL；
- `schema_selfcheck` 校验新增属性通过（`PropertyNames.h` 已含 `kJsonContextMenuId`）；`part-types`/part-types schema 无变化。

### 5.3 文档与构建验收

- `docs/schema/declarative-ui.schema.json` 更新后运行 `cmake -S tools -B build/tools && cmake --build build/tools` 并跑 ctest/strict；
- 更新文档页面后 `release` 与设计器 `subModules/UICornerstone/` 同步（make_release 或按流程同步 docs/头文件/DLL）；`check_release_headers.py --submodule-root` 通过；
- Debug/Release 构建零新增警告；新测试 Debug/Release 全通过；全量回归 `111 OK / 0 FAILED` 基线不降级（实现后按实际全量数报告）。

## 6. 风险与兼容

| 风险 | 处理 |
|---|---|
| 弱引用导致独立菜单过早析构（尤其直接使用 `LayoutParser` 未转交 `m_popupLifetime`） | 标准 `LoadLayout` 将 `m_popupLifetime` 移入 `layoutPopupPool`；设计说明独立菜单应由布局池持有（既有 `type:"context-menu"` 行为）；测试覆盖生命周期；不把菜单强塞入目标避免销毁不可解 |
| `getContextMenu()` 由 inline 改为定义在 `.cpp`，ABI/头文件布局变化 | 方法签名不变，仅成员新增 weak_ptr（类布局变化在库内部，属新版本交付；无跨 DLL 结构体暴露）；同步 release/binding 头文件；旧 DLL 无此字段只影响新 JSON 字段，旧工程不受影响 |
| `ContextMenu::detachForReload` 置失效标志影响旧代码复用 | detachForReload 已定义用于 reload/销毁后不复用；普通 close 不受影响；现有 popup lifetime/位置/首次置顶回归验证 |
| 显式 ID 优先导致同时存在旧内嵌 `context-menu` 的工程改用新菜单 | 符合 CR 要求；warning 明确提示；文档写明迁移规则；仅在新字段存在时触发 |
| 重复 id 选择“歧义跳过”与 FindControl last-wins 不一致 | 菜单目标绑定采用更安全的显式策略并 warning；文档/测试锁定；普通控件 id 重复仍按既有表行为不受影响 |
| 非 ContextMenu 目标被 `context-menu-id` 指向普通控件 | 仅从 ContextMenu 注册表解析，普通控件 id 不可绑定并 warning；不误绑到普通 controlsById 指针 |
| 显式 ID 失败/覆盖残留旧绑定（P0-1） | 排队即刻 `clearContextMenuBinding()`（清强+弱）并移除同一目标旧 pending；apply 失败/歧义再防御清空；`setPtrProperty` 统一走 `setContextMenu`/`clearContextMenuBinding`；T12/T13/T14 覆盖 |
| 组件局部 ID 收集误伤条目 id（P0-2） | `collectLocalContextMenuIds` 仅收集 `type:"context-menu"` 控制节点 id；实例节点 `context-menu-id` 不改写；T15 覆盖 TreeView/ListView/Menu item 同名碰撞 |
| 组件内局部/外部同名 id | 局部 ContextMenu id 优先改写；外部全局 id 在无同名局部时保持字面量；文档注明；T10/T15/样本测试覆盖 |
| 组件实例节点/嵌套组件边界（P1-2） | 实例节点 `context-menu-id` 仅解析顶层/全局 ID；跨组件模板引用外层局部菜单不支持并 warning；文档 §4.6/§4.8 与 T15 覆盖 |
| 设计器 bench 根无控件 JSON 承载、schema 自动属性行、多目标迁移（P1-1） | 引擎不新增根级字段；bench 根保留 metadata + `SetPtr` 兼容；`context-menu-id` 保留在 `$defs/common` 但设计器侧需跳过/专用 UI；设计器导出按目标写字段、多目标支持、`SetPtr` 旧 DLL 兜底；引擎运行期允许 `SetPtr` 覆盖弱绑定（清弱） |
| 大量 warning 刷屏 | 同一次加载按问题/ id 去重；多次 LoadLayout 重新计一次 |
| 右键派发/内嵌菜单回归 | `tryOpenContextMenu` 只替换来源获取；`detachEmbeddedContextMenus` 仅处理强持有内嵌；既有 ContextMenu 专项与全量回归 |

## 7. 评审意见闭环（v2）

| 评审项 | 修订落点 | 闭环说明 |
|---|---|---|
| **P0-1** 显式 ID 失败/覆盖未清旧绑定；`setPtrProperty` 旁路 | §3.3、§4.3、§4.4、T12/T13/T14 | 进入显式 ID 模式（排队时）立即 `clearContextMenuBinding()` 清强/弱引用并移除同一目标旧 pending；组件模板根内嵌菜单/模板内层绑定被清除/撤销；失败/歧义/自引用保持无菜单不回退；`setPtrProperty` 统一走 `setContextMenu`/`clearContextMenuBinding`，`SetPtr(nullptr)` 清两者、`SetPtr(m2)` 清弱且销毁 m2 不复活，非菜单指针返回 0 不改绑定 |
| **P0-2** 组件 `localIds` 收集所有 `"id"` 误改写全局引用 | §4.6、T15 | 改为 `collectLocalContextMenuIds` 仅收集 `type:"context-menu"` 控制节点 id，不收集 TreeView/ListView/Menu item 等数据 id；实例节点 `context-menu-id` 不改写；新增条目 id 同名碰撞回归 |
| **P1-1** 设计器 bench 根目标、schema 自动行、多目标/迁移/导出兼容 | §4.8、测试/文档计划 | 确认引擎不新增根级 JSON 字段；bench 根保留 `.csd metadata` + `SetPtr` 兼容；设计器侧将 `context-menu-id` 加入通用属性跳过/专用行；支持多目标反向导出、预览合并、导出优先新字段 + 生成代码保留 `SetPtr` 旧 DLL 兜底；引擎运行期允许 `SetPtr` 覆盖弱绑定 |
| **P1-2** 组件边界 | §4.6、§4.8、T15 | 明确不支持跨组件模板引用外层局部菜单（用全局 id 或放入自身模板）；组件实例节点上的 `context-menu-id` 仅解析顶层/全局 ID；补外层实例节点绑定全局、实例节点指向自身模板局部 id 不绑定、内层引用外层局部 id 不绑定用例 |
| **P1-3** 测试细节/日志/旧菜单存活/拷贝语义 | §4.4、§5.1、§6 | T3/T4/T8/T13/T15 增加 stdout 日志捕获（测试 helper）；warning 带 targetId/menuId/原因上下文；T11 用 keeper `shared_ptr` 保活断言旧菜单 `isBindingValid()==false` 后释放并验证 `weak_ptr` 过期；T12 补强/弱清空与销毁不复活；`m_contextMenuRef` 拷贝/赋值不复制保持默认空 |

### 7.1 评审问答确认（v1 §7 答复落地）

1. 共存优先级：确认合法非空 `context-menu-id` 绝对优先，跳过内嵌对象并 warning；按 P0-1 排队即清旧强/弱绑定与旧 pending，解析失败不回退。
2. 重复 id：确认 warning + 歧义跳过不绑定；按 id 去重。
3. 所有权模型：确认 ID 绑定目标侧 `weak_ptr` + 布局池持有、内嵌/`SetPtr` 强持有、`detachForReload` 失效标志与 `getOwnedContextMenu()` 清理边界；`setPtrProperty` 已统一入口。
4. 组件引用规则：确认局部 `type:"context-menu"` id 加实例前缀、外部全局 id 保持字面量；按 P0-2 收紧收集域；跨组件模板/实例节点全局-only 边界已文档化。
5. validator 范围：确认只校验 `context-menu-id` 类型/键集（schema common），不做目标存在性/重复/非菜单语义校验；运行期 warning 不影响加载。
6. JSON-only 边界：确认只新增 JSON 键，不新增运行时属性/C ABI/Binding 函数；设计器侧导出/迁移/属性面板过滤按 §4.8 与设计器实现跟进。

**状态：设计 v2 已输出，待设计器/用户复审；复审通过前不启动源码实施。**

## 8. 设计评审记录（2026-12-20）

- 评审文件：设计器 `Temp/CR20261211005_Design_Review.md`；v1 结论：**有条件通过，需修订设计闭环 P0-1/P0-2 与 P1 后再实施**。
- 认可方向：延迟绑定 pending+registry、目标侧 weak_ptr + layoutPopupPool 持有、detachForReload 失效标志、显式 ID 优先/重复歧义跳过、`getOwnedContextMenu()` 防误摘、JSON-only 键、validator 类型校验、组件前缀总体方向。
- 本次 v2 修订关闭/落实：P0-1（排队清除旧强/弱绑定 + 撤销旧 pending；`SetPtr` 统一入口；组件模板根/内层覆盖测试）、P0-2（局部 ID 仅收集 ContextMenu 控制节点）、P1-1（设计器兼容契约：bench 根/metadata+SetPtr 兼容、自动属性行跳过、多目标/迁移/旧 DLL 兜底）、P1-2（组件跨模板/实例节点边界与用例）、P1-3（日志捕获、告警上下文、T11 保活断言、T12 强弱清空、拷贝语义）。
- 待复审：请设计器复核 v2 后确认是否可通过并进入实施。

## 8.1 复审通过记录与非阻塞实施注意（2026-12-20，v2.1）

- 设计器复核 `Temp/CR20261211005_Design_Review.md` §6：**设计 v2 复审通过，可进入引擎实施**；P0-1/P0-2 与 P1 全部闭环；设计器项保持 open（待引擎交付 DLL/schema 后完成导出迁移、属性行过滤、预览/代码导出联调）。
- 非阻塞实施注意均已吸收：
  1. 外层实例无 `context-menu-id` 但带内嵌 `context-menu` object 时，创建内嵌菜单分支也 `erasePendingContextMenuForTarget(ci)` 并 `setContextMenu` 清弱，防止模板先前 pending 局部 ID 弱绑定反向覆盖外层强绑定（§4.3 + T16）。
  2. ContextMenu 自身合法 `context-menu-id` 分支置 `queuedIdBinding=true`，与内嵌 `context-menu` object 共存时跳过内嵌创建（§4.3 + T9）。
  3. T13(b) 模板内嵌菜单无稳定句柄：断言改为 `getOwnedContextMenu()==nullptr` + 右键菜单仅含 M 不含 E（不依赖模板内嵌菜单 weak_ptr）。
  4. T8 日志断言只精确匹配 `context-menu-id` 相关告警，区分正常销毁/重载其他控件的无关日志。
  5. 引擎交付后设计器按 §4.8 落实 `kSkip`、导出按 target 反向写字段、bench 目标保留 metadata+`SetPtr`、旧 `.csd` 兼容迁移、预览合并与文档同步（设计器项跟踪）。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-20 | 初始设计：13 G4 缺口分析、延迟绑定（pending+registry）、弱引用所有权与销毁失效、显式 ID 优先/重复歧义/自引用边界、组件前缀规则、schema/validator/文档/测试计划；提交评审 |
| v2 | 2026-12-20 | 响应设计评审修订：P0-1 显式 ID 排队清旧强/弱绑定+移除旧 pending、失败/歧义保持无绑定、`setPtrProperty` 统一走 setContextMenu/clear；P0-2 局部 ID 仅收集 `type:"context-menu"` 控制节点、实例节点不前缀；P1-1 设计器 bench 根/metadata+SetPtr 兼容、schema 自动行跳过、多目标/迁移/旧 DLL 兜底契约；P1-2 跨组件/实例节点边界；P1-3 日志捕获与告警上下文、T11/T12/T13/T14/T15 补测、弱引用拷贝语义；待复审 |
| v2.1 | 2026-12-20 | 复审通过并吸收非阻塞实施注意：内嵌菜单创建分支清同目标 pending；ContextMenu 自身有效 context-menu-id 跳过内嵌创建；T13(b) 改用 getOwnedContextMenu()==nullptr+右键断言；T8 日志断言区分无关日志；补 §8.1 复审记录；进入实施 |
| v2.2 | 2026-12-20 | 引擎实施并验证交付：PropertyNames `kJsonContextMenuId` + schema common 键；LayoutParser 延迟 pending/registry/显式优先清旧绑定/失败不回退/组件局部 ContextMenu id 仅收集与实例节点不前缀；ControlBase weak 绑定/统一 SetPtr 入口/getOwned/getContextMenu；ContextMenu 失效标志；新增 `test_cr_context_menu_id`（107/107 Debug/Release）与正负 validator 夹具；全量回归 113 OK/0 FAILED、validator ctest 67/67、Release strict PASS；release/submodule 同步一致；引擎项 closed，设计器项 open 待联调 |
| v2.3 | 2026-12-20 | 设计器实现/联调复验与用户视觉验收通过（auto=2 925/0 含 40 项 cr11005 断言、auto=3 preview context-menu-id bind OK + REPORT-OK、strict fixtures/主布局/迁移多目标 PASS、Debug/Release 零警告）；设计器项 closed；双方 closed，CR20261211005 闭环（§10.3） |

## 10. 实施与验证记录（2026-12-20）

### 10.1 实施落点

- `include/PropertyNames.h`：新增 JSON 键常量 `kJsonContextMenuId = "context-menu-id"`（核心常量 787）；`docs/schema/declarative-ui.schema.json` `$defs/common` 新增 `context-menu-id` string；无运行时属性键、无 C ABI/Binding 新函数。
- `include/LayoutParser.h` / `src/LayoutParser.cpp`：新增 `PendingContextMenuBinding`、`m_pendingContextMenuBindings`、`m_contextMenuById`、`m_duplicateContextMenuIds`、`m_contextMenuWarned`、`warnContextMenuOnce`、`registerContextMenuId`、`erasePendingContextMenuForTarget`、`collectLocalContextMenuIds`、`applyPendingContextMenuBindings`；`parseLayout` 起始/`clear()` 清理状态，末尾在 parts 后统一延迟绑定；`parseControl` 尾段实现显式 ID 优先（排队即 `clearContextMenuBinding()` + 移除同目标旧 pending、共存 warning、ContextMenu 自身抑制内嵌、空/非字符串 warning 且不进入 ID 模式）；内嵌 `context-menu` 创建分支 `setContextMenu` 后清同目标 pending；`parseContextMenu` 注册菜单 id/重复歧义 warning；`prefixIds` 仅按本模板 `type:"context-menu"` 控制节点 id 改写非组件实例节点的 `context-menu-id`，组件实例节点保持字面量。
- `include/ControlBase.h` / `src/ControlBase.cpp`：新增 `m_contextMenuRef`（weak）、`setContextMenuRef`、`clearContextMenuBinding`、定义于 cpp 的 `getContextMenu()`（强优先、弱 lock、`isBindingValid` 检查）、`getOwnedContextMenu()`；`setContextMenu` 清 weak；`setPtrProperty("context-menu")` 统一走 `setContextMenu`/`clearContextMenuBinding`（`nullptr` 清强+弱、非空设强清弱、非 ContextMenu 指针返回 0 不改绑定）；赋值清 weak；`tryOpenContextMenu` 使用 `getContextMenu()`；拷贝不复制 weak 绑定。
- `include/ContextMenu.h` / `src/ContextMenu.cpp`：新增 `m_bindingValid` 与 `isBindingValid()`；`detachForReload()` 置 false（普通 `close()` 不失效）。
- `src/UIContext.cpp`：`detachEmbeddedContextMenus` 改用 `getOwnedContextMenu()`，避免销毁目标子树时误摘布局池共享菜单。
- 测试/夹具：新增 `test/test_cr_context_menu_id.cpp`（T1~T16）与 `test/test_cr_layout_callback_cycle.cpp`；`test/CMakeLists.txt` 注册；`layouts/cr_context_menu_id.json` 正例；`tools/tests/bad_context_menu_id_type.json` 负例并加入 `tools/CMakeLists.txt`。
- 文档：`docs/controls/contextmenu.html`（4.7.4.2）、`docs/appendix/declarative-syntax.html`、`docs/appendix/properties.html`、`docs/advanced/components.html`、`README.md`、`design/API_Mapping_Table.md` 更新；无视觉变化/无截图更新。

### 10.2 验证结果

- `test_cr_context_menu_id` Debug/Release **107/107**：T1 顺序/打开、T2 多目标/销毁目标、T3 缺失/非菜单 + 警告去重、T4 重复 id 歧义、T5/T6 共存优先/不回退、T7 非法/空串、T8 销毁解绑/日志、T9 自引用/ContextMenu 目标（抑制内嵌）、T10 组件局部/全局隔离、T11 reload keeper/失效/释放、T12 SetPtr 覆盖/销毁不复活/清空、T13 模板内嵌 vs 实例显式 ID（getOwnedContextMenu + 右键菜单项）、T14 模板内层 pending 被外层显式 ID 覆盖/失败、T15 条目 id 冲突/local-first/实例节点全局-only/跨模板不支持、T16 外层内嵌覆盖模板 pending。
- `test_cr_layout_callback_cycle` Debug/Release **14/14**（CR20261206003）。
- 全量 Debug 回归 **113 OK / 0 FAILED**；既有 ContextMenu 专项全部通过（`test_contextmenu`、`test_cr_contextmenu_dispatch`、`test_cr_contextmenu_sync`、`test_cr_contextmenu_position`、`test_cr_contextmenu_first_open`、`test_cr_layout_popup_lifetime`、`test_cr_menu_item_events`、`test_cr_menu_item_leading` 等）。
- validator：`layouts/cr_context_menu_id.json` 正例 strict **PASS**；`tools/tests/bad_context_menu_id_type.json` 负例 strict **FAIL**（期望）；ctest **67/67**。
- Release：新测试 Debug/Release 均通过；Release strict PASS；`release/` 与设计器 `subModules/UICornerstone/` 已同步一致；`check_release_headers.py --submodule-root` **PASS**（核心常量 787）。
- 交付哈希：DLL `80cffe78a1b35aac0e2a80b7e7bacf059c31f41f4eb498ca19557aac51cf7fa5`；validator `5b0cbe7a2c8c10b8f2ac2a1f7b1e376ed846d4d546429d0d73f1ac336895d812`；schema `0387cb5c594fde09e66f35c1811936c1dc9752948c0304be4c272915000cafb4`；part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`（未变）；part-types schema `3123d6efe2b5ef62c83a4250518655131113b54d70c6e224f19dd1465f325eac`（未变）；PropertyNames `dfdf356cfaf1d48d0808e160970cf9455404432ae961e731494a12d117050469`。
- 非阻塞实施注意落实：外层内嵌菜单创建清同目标 pending（T16）；ContextMenu 自身有效 context-menu-id 跳过内嵌创建（T9）；T13(b) 使用 `getOwnedContextMenu()==nullptr` + 右键菜单项断言；T8 仅精确断言无 `context-menu-id` 相关告警、区分无关日志；§4.8 设计器迁移/属性行/预览/导出兼容契约已随交付就绪。
- CR 状态：设计器项 **open**（待引擎 DLL/schema 交付后实施设计器导出迁移、属性行过滤、预览/代码导出联调与验收）；引擎项 **closed**（2026-12-20 实施并验证交付）。未提交/未推送。

### 10.3 设计器实现/联调复验与用户视觉验收（2026-12-20，双方 closed 闭环）

- 设计器基于引擎交付（DLL `80cffe78…`/validator `5b0cbe7a…`/schema `0387cb5c…`/PropertyNames `dfdf356c…`）完成：
  - 普通目标写入模型 `context-menu-id` 并随 JSON 导出/导入，`applyModelToEngine` 跳过 JSON-only 键（不写运行时属性）；属性面板 `kSkip` 过滤通用行；
  - 旧 `.csd metadata.contextMenuTargets` 载入迁移/普通目标字段写回；画布 bench 根目标保留 metadata + `SetPtr` 兼容，`syncBenchContextMenuBinding`/`ApplyContextMenuTargets` 合并绑定；多目标导入/导出、改目标清旧字段、改名/删除清理、撤销/重做快照覆盖；C/C++ 生成代码保留 `SetPtr` 兜底；
  - 同步 `docs/12-controls-menu.html`、`docs/13-components.html`、`control-testing.md` §1.10、`design/05_实施编码文档.md` 与设计器历史。
- 设计器验证：Debug/Release 零警告重建；DLL/validator/schema/PropertyNames 与引擎交付一致；Debug `auto=2` **925/0**（新增 40 项 `cr11005` 断言）；Debug/Release `auto=3` 均 `preview context-menu-id bind OK` + `REPORT-OK`；`layouts/main_layout.json`、导出/多目标/迁移/画布根 fixture `validate_layout --strict` 全部 PASS。
- 2026-12-20 用户完成标准加载/旧工程迁移/画布根/属性行场景人工视觉验收，确认无问题；设计器项维持 **closed**（评审记录 `Temp/CR20261211005_Design_Review.md` §7/§7.4；设计器清单/历史条目 658）。
- CR 状态：设计器项 **closed**／引擎项 **closed**；双方 closed，CR20261211005 闭环，满足归档门禁。未修改引擎源码、未重新交付、未提交/未推送。
