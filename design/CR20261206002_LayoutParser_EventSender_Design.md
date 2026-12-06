# CR20261206002 设计：LayoutParser 事件绑定丢失 Control sender

> 状态：**v1 定稿：复核通过并实施（2026-12-06）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261206002（设计器 open / 引擎 open）
> 类型：bug（LayoutParser 事件桥接传 `nullptr`，导出工程读不到控件状态）
> 关联：CR20261206001（moved 手柄语义）、history 529（设计器事件面板补 onSplitterMoved）
> 边界：本文档只做分析/设计；评审通过后才改源码。

## 1. 问题与根因

### 1.1 现象

从 `Splitter testing.csd` 导出 C++ 工程，绑定 `onSplitterMoved` 后拖动 Splitter：

- handler 的 `ctl` 为 `nullptr`；
- `UICornerstone_GetFloat(inst, ctl, "ratio", &r)` 失败 → ratio 始终 0；
- 设计期事件桥接只打印 handler 名，不涉及 ratio，所以设计器侧不易发现。

### 1.2 根因

`LayoutParser::parseEvents` 的 Splitter 分支：

```cpp
sp->setOnSplitterMoved([handler](shared_ptr<Splitter>, float) {
    handler(nullptr);   // 丢弃 sender
});
```

`m_handlers` 类型是 `function<void(shared_ptr<Control>)>`；`UICornerstone_LoadLayout` 注册 action 时转换为：

```cpp
parser.registerHandler(name, [cb, userData](shared_ptr<Control> ctl) {
    cb(reinterpret_cast<UIControlHandle>(ctl.get()), userData);
});
```

因此 `handler(nullptr)` 最终让 `UIActionCallback` 收到 `ctl=nullptr`；handler 无法通过 `ctl` 读回 ratio，也无法读取其它控件属性。

### 1.3 同类审计

`LayoutParser.cpp` 中所有 `handler(nullptr)`：

| 位置 | 事件/控件 | sender 类型 | 结论 |
|---|---|---|---|
| 1866 | StatusBar item onClick | `StatusItem` 非 Control | **有意** `nullptr`（接口无 Control sender） |
| 3195 | ContextMenu item onClick | `MenuItem : ControlImpl` | 同类 bug，建议一并修 |
| 3720 | ListView onColumnSort | `ListView : ControlImpl` | 同类 bug |
| 3739 | ListView cell edit begin/edited/cancel | `ListView` | 同类 bug |
| 3755 | TabControl onTabChange | `TabControl : ControlImpl` | 同类 bug |
| 3789 | TreeView node edit begin/edited/cancel | `TreeView : ControlImpl` | 同类 bug |
| 3850 | ColorPicker onColorChanged | `ColorPicker : ControlImpl` | 同类 bug |
| 3865 | ColorPicker onExpressionChanged | `ColorPicker` | 同类 bug |
| 3956 | NumericUpDown onValueChanged | `NumericUpDown : ControlImpl` | 同类 bug |
| 3971 | Splitter onSplitterMoved | `Splitter : ControlImpl` | **本 CR 必修** |

结论：这是一个复制粘贴模式造成的桥接缺陷；CR 要求至少修 Splitter，本设计建议把同一类 Control sender 全部修正，避免其它导出事件继续拿到 `ctl=nullptr`。

## 2. 目标与非目标

**目标**

1. Splitter `onSplitterMoved` handler 收到实际 Splitter 的 `UIControlHandle`；
2. handler 内 `UICornerstone_GetFloat(inst, ctl, "ratio", &r)` 返回实际 ratio（0~1）；
3. 同一 `LayoutParser` 其它 Control sender 事件按同一规则修复（ListView/TabControl/TreeView/ColorPicker/NumericUpDown/ContextMenu MenuItem）；
4. 不改变 `UIActionCallback` ABI、不新增 action payload、不新增 CABI 函数；
5. 保持 StatusBar StatusItem 的 `nullptr` 语义（非 Control）；
6. 设计期事件面板/导出 event_list/现有事件绑定不回归。

**非目标**

- 不把 ratio 作为事件参数扩展 `UIActionCallback`（本 CR 用 `ctl + GetFloat("ratio")` 验收）；
- 不改变 moved 触发时机/模式语义（CR20261206001 已定义）；
- 不改变 MenuItem/StatusItem 等非 Control 事件参数；
- 不做新的 action 框架重构。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 每个 lambda 把实际 sender 传给 `handler` | 最小、无 ABI 变更；可系统修复同类 | **采用** |
| B. 扩展 `UIActionCallback` 增加 ratio/payload | 需要 ABI/Binding/导出代码同步，范围大 | 本 CR 不做 |
| C. 只修 Splitter | 满足本 CR 最低要求，其它同类 bug 保留 | 不推荐（同类模式已确认） |
| D. 在 UICornerstone_LoadLayout 注册 action 时按 handler 名反查控件 | 无法知道 sender/当前控件，语义错误 | 不采用 |

## 4. 详细设计

### 4.1 Splitter（必修）

```cpp
sp->setOnSplitterMoved([handler](shared_ptr<Splitter> sender, float) {
    handler(sender);
});
```

说明：

- `shared_ptr<Splitter>` 可隐式转换为 `shared_ptr<Control>`（`m_handlers` 参数）；
- 不捕获 `sp`，使用回调实际 sender，避免绑定到过期/替换对象；
- ratio 不进 payload；handler 通过 `ctl` 读 `ratio`。

导出 C++ 工程等价代码：

```cpp
void onSplitterMoved(UIControlHandle ctl, void* userData) {
    float r = 0.0f;
    UICornerstone_GetFloat(g_inst, ctl, "ratio", &r);   // ctl 非空，r 为实际比例
}
```

### 4.2 同类 Control sender 修复

统一规则：**lambda 的 sender 参数（或已捕获的控件 shared_ptr）传给 handler，不再 `nullptr`**。

| 事件 | 修改 |
|---|---|
| ContextMenu item onClick | `[handler](shared_ptr<MenuItem> sender) { handler(sender); }` |
| ListView onColumnSort | `[handler](shared_ptr<ListView> sender, int, bool) { handler(sender); }` |
| ListView cell edit begin/edited/cancel | `[handler](shared_ptr<ListView> sender, ...) { handler(sender); }` |
| TabControl onTabChange | `[handler](shared_ptr<TabControl> sender, int) { handler(sender); }` |
| TreeView node edit begin/edited/cancel | `[handler](shared_ptr<TreeView> sender, ...) { handler(sender); }` |
| ColorPicker onColorChanged | `[handler](shared_ptr<ColorPicker> sender, const SColor&) { handler(sender); }` |
| ColorPicker onExpressionChanged | `[handler](shared_ptr<ColorPicker> sender, const string&) { handler(sender); }` |
| NumericUpDown onValueChanged | `[handler](shared_ptr<NumericUpDown> sender, double) { handler(sender); }` |
| Splitter onSplitterMoved | `[handler](shared_ptr<Splitter> sender, float) { handler(sender); }` |

保留：

- StatusBar StatusItem `handler(nullptr)`：`StatusItem` 不是 Control，接口没有 Control sender；
- 其它已经传 `handler(sender)` 的事件不改。

### 4.3 生命周期/悬垂

- 优先使用 lambda 参数 `sender`（回调调用瞬间有效）；
- 对不暴露 sender 参数的回调，捕获对应控件的 `shared_ptr`（如 `tv`/`lv`/`cp`）并传入；这些控件由 parser/布局树持有，回调生命周期内有效；
- 不捕获 `raw Control*`；
- 不改变 `m_handlers` 的 `shared_ptr<Control>` 签名。

### 4.4 设计器/导出侧

- 设计器事件面板已补 `onSplitterMoved` 注册项（history 529），本 CR 不需要设计器代码；
- 导出 `event_list` 保持 handler 名称；
- 导出 C++/C 工程只需使用 `ctl + GetFloat("ratio")`；
- 若设计器桥接日志想显示 ratio，可在 handler 内用 `GetFloat`（本 CR 之后 ctl 非空）。

## 5. 测试计划

新增引擎测试 `test_cr_layout_event_sender.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| E1 | `LayoutParser` 解析含 `onSplitterMoved` 的 JSON；`registerHandler` 捕获 sender；调用 `Splitter::setSplitRatio(0.6)` | sender 非空；`dynamic_cast<Splitter*>` 成功；`getSplitRatio()==0.6` |
| E2 | C ABI：`UICornerstone_LoadLayout` + `RegisterAction` + `SetFloat("ratio",0.58)` | action 的 `ctl` 非空；`UICornerstone_GetFloat(inst, ctl, "ratio")==0.58` |
| E3 | 设计器导出链路：加载 `Splitter testing.csd` 等价 JSON，拖动/ratio 后日志 ratio 不再恒 0 | ctl 非空、ratio 0~1 与实际一致 |
| E4 | StatusBar StatusItem onClick | 仍为 `nullptr`（非 Control，保持既有约定） |
| E5 | 同类 sender 抽查：ListView/TabControl/TreeView/ColorPicker/NumericUpDown/ContextMenu | handler sender 非空且类型正确（可用现有测试/最小 JSON 触发） |
| E6 | 事件面板/event_list 序列化 | `onSplitterMoved` 名称保持，保存/重开一致 |
| E7 | 全量回归 | 既有 layout/event 测试无 FAILED；moved 模式语义不回归 |

补充：

- ColorPicker 的 `setColor` 按既有语义不触发事件，自动化直接调用私有发射点会破坏封装；引擎自动化覆盖其余 5 类，ColorPicker 由设计器打开取色弹窗做 UI smoke（确认 sender 非空）。
- 至少覆盖 Splitter 的 C++/C ABI 两条路径；
- 其它 sender 修复做代表性 smoke；若某项事件触发成本高，至少断言 `parseEvents` 绑定后调用对应 setter/回调时 sender 非空；
- 设计器 `auto=2` 的 property label splitter 回归由 CR20261206001 提供 moved，本 CR 不改变该语义。

## 6. 风险与处理

| 风险 | 处理 |
|---|---|
| 其它 Control 事件 sender 从 null 变非 null，改变旧行为 | 这是修复预期；全量回归 + E5 代表测试 |
| StatusItem 误改成 Control sender | 明确保留 nullptr；E4 |
| 捕获 shared_ptr 延长生命周期 | 只捕获布局树已有的控件 shared_ptr，回调生命周期内有效；不做全局缓存 |
| ContextMenu MenuItem 生命周期短 | 使用回调 sender 参数，不捕获已销毁菜单项 |
| ABI 扩展风险 | 不新增参数/函数；仅传有效 ctl |
| 设计器导出仍读不到 ratio | E2/E3 双路径验证 `GetFloat("ratio")` |

## 7. 评审关注点

1. 本 CR 是否一并修复所有 Control sender（推荐），还是只修 Splitter、其余另立 CR；
2. StatusItem `nullptr` 保留是否确认（非 Control）；
3. ContextMenu MenuItem sender 一并传 `MenuItem` 是否接受；
4. E5 同类 sender 抽查范围（全部 6 类 or 代表性 2~3 类）；
5. 导出侧是否需要 ratio 日志示例/文档更新（本设计建议补用户手册事件示例）。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-06 | 复核通过并实施：Splitter + ContextMenu/ListView/TabControl/TreeView/ColorPicker/NumericUpDown Control sender 全部改为实际 sender；StatusItem 保持 nullptr；`test_cr_layout_event_sender` **18/18**（E1/E2、Tab/Numeric/ListView/Tree/ContextMenu sender；ColorPicker 由设计器 UI smoke，程序化 setColor 不触发事件）；全量回归 **97 OK / 0 FAILED**；release + subModules 已同步（DLL SHA256 `eb3c3472…`）；Schema strict / Release 头文件 PASS |
