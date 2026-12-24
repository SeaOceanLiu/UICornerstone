# CR20261206003 设计：LayoutParser 回调 self-cycle 强引用修复

> 状态：**已闭环（2026-12-20 引擎实施、验证并交付；设计器项/引擎项双方 closed）**
> CR：`requirements/UICornerstone_配合修改清单_2026-12.md` → CR20261206003（设计器 closed / 引擎 closed，已闭环）
> 类型：bug（布局解析回调捕获 owning `shared_ptr` 导致控件引用环/析构不执行）
> 关联：CR20261206002（LayoutParser 事件 sender 修复；本 CR 为当时评审注意①的同类遗漏）、`design/CR20261206002_LayoutParser_EventSender_Design.md`
> 评审记录：设计器 `Temp/CR20261206003_Design_Review.md`（2026-12-20，通过；v1.1 复核维持通过）
> 状态与边界：已按评审通过的设计实施、验证并交付；设计器/引擎双方 closed 闭环（详见 §10）。

## 1. 问题与根因

### 1.1 引用环形成路径

`ControlImpl` 把事件/数据绑定回调保存在**控件自身成员**中，形成：

```text
LayoutParser 解析控件 → 控件成员保存 lambda → lambda 捕获 owning shared_ptr<控件自身>
        ↑                                                    │
        └────────────────── 引用计数不归零 ←─────────────────┘
```

控件由自身回调的捕获持有，析构函数永不执行；`LayoutParser::clear()`/根控件释放后仍泄漏，重复 `LoadLayout` 会累积旧控件树。该环与 `m_controlsById`、父子 `m_children` 的 ownership 无关，去掉 parser/根的强引用也不会释放。

### 1.2 两处已确认位置（当前源码）

1. **TreeView `onSelect`** — `src/LayoutParser.cpp:3872`
   ```cpp
   tv->setOnSelect([handler, tv](shared_ptr<TreeView>, const string&) {
       handler(tv);
   });
   ```
   - lambda 捕获局部 `shared_ptr<TreeView> tv`；`TreeView` 在 `m_onSelect` 保存该 lambda → 自引用。
   - `TreeView::selectNode()`（`src/TreeView.cpp:1217-1218`）已传入 `std::dynamic_pointer_cast<TreeView>(getThis())` 作为 sender，无需捕获 `tv`。
2. **CheckBox 双向数据绑定 `onCheckChanged`** — `src/LayoutParser.cpp:4153-4159`
   ```cpp
   shared_ptr<CheckBox> weakCB = cb;
   cb->setOnCheckChanged([s, dataContext, weakCB](shared_ptr<CheckBox>, CheckState, CheckState newState) {
       ...
   });
   ```
   - 变量名为 `weakCB`，实际是 `shared_ptr<CheckBox>` 强引用；lambda 体内未使用该捕获。
   - `CheckBox` 的 `m_onCheckChanged` 持有 lambda → 自引用。

### 1.3 为什么 CR20261206002 没有覆盖

CR20261206002 聚焦 `parseEvents` 中 `handler(nullptr)` 丢失 sender 的 bug；其设计 §4.3 已写“有 sender 时直接使用 sender，不捕获 owning shared_ptr”，但实施/检视时只逐项替换了 `handler(nullptr)`，未审计已有捕获列表，导致上述两处残留。本 CR 将审计范围扩大为 `LayoutParser` 创建并保存的**全部**回调。

### 1.4 LayoutParser 保存回调全量审计（当前源码）

| 位置 | 回调 | 捕获列表 | 结论 |
|---|---|---|---|
| `LayoutParser.cpp:1910` | StatusBar item `onClick` | `[handler]` | 安全；`StatusItem` 非 Control，保持 `handler(nullptr)` 既有约定 |
| `LayoutParser.cpp:3059` | TreeView `setOnClearNode`（释放 userData） | `[]` | 安全，无捕获 |
| `LayoutParser.cpp:3273` | ContextMenu item `onClick` | `[handler]` | 安全；异常捕获在 lambda 内（既有） |
| `LayoutParser.cpp:3713-4091` | parseEvents 各控件事件（Button/Label/EditBox/ComboBox/CheckBox/ListView/TabControl/TreeView node edit/LuotiAni/ProgressBar/ScrollBar/Slider/ColorPicker/Dialog/Popup/MenuItem/NumericUpDown/Splitter） | `[handler]`（TreeView `onSelect` 除外） | 安全；仅持有 action `std::function`，不持有 Control |
| `LayoutParser.cpp:3872` | TreeView `onSelect` | `[handler, tv]` | **不安全：self-cycle，本 CR 必改** |
| `LayoutParser.cpp:4136` | DataContext watch（one-way/two-way 写控件） | `[weakCtrl, prop]` | 安全；使用 `weak_ptr<ControlImpl>`，`lock()` 后使用 |
| `LayoutParser.cpp:4145` | EditBox 双向绑定 `onTextChanged` | `[s, dataContext]` | 安全；`dataContext` 由实例持有，无控件 owning 捕获 |
| `LayoutParser.cpp:4153` | CheckBox 双向绑定 `onCheckChanged` | `[s, dataContext, weakCB]` | **不安全：`weakCB` 实为 owning 强引用且未使用，本 CR 必改** |
| `LayoutParser.cpp:4165` | ScrollBar 双向绑定 `onPositionChanged` | `[s, dataContext]` | 安全；无控件 owning 捕获 |
| `LayoutParser.cpp:4226/4452/5074/5108` | `parseField` / `toBits` 等临时 lambda | `[&]` 等 | 栈上同步调用，不存入控件回调，不构成环 |

审计范围说明：

- `m_handlers` 注册的 action 回调由 `LayoutParser::registerHandler` 保存，与控件生命周期独立；本 CR 不改变 `function<void(shared_ptr<Control>)>` 签名；
- `UIContext`/`ContextMenu`/`MenuPanel` 内部的回调（如 `ContextMenu::addItem` 使用 `weak_ptr`）不在 `LayoutParser` 范围内，本 CR 不改；
- 组件模板展开后的控件仍通过同一 `parseControl` / `parseEvents` / `parseBindings` 路径，修复自动覆盖组件实例内的 TreeView/CheckBox。

## 2. 目标与非目标

**目标**

1. 修复 TreeView `onSelect` 的 self-cycle：不再捕获 `tv`，使用回调 sender；`handler` 收到的 sender 非空且为实际 `TreeView`；
2. 修复 CheckBox 双向数据绑定 `onCheckChanged` 的 self-cycle：删除未使用的 owning `weakCB` 捕获；
3. 全量审计 `LayoutParser.cpp` 创建并保存的回调，确认无其它 owning `Control` 捕获（见 §1.4）；
4. 加载含 TreeView `onSelect` / CheckBox 双向绑定的布局，释放根/parser 后相关控件析构函数执行（`weak_ptr::expired()` 可验证）；
5. 既有事件/data binding 行为不变，CR20261206002 的 `test_cr_layout_event_sender` 18/18 与全量回归不回归。

**非目标**

- 不改变事件语义、`UIActionCallback`/C ABI/Binding 签名；
- 不改变 `DataContext` 生命周期或数据绑定语义；
- 不新增 JSON/schema/PropertyNames 字段；
- 不修改 `ControlImpl` 回调存储类型（仍为 `std::function`）；
- 不重构 `ContextMenu`/`UIContext` 的既有回调；不做推测性生命周期改动。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 两处最小修复 + 全文件审计 | TreeView 改用 `sender`；CheckBox 删除 `weakCB` 捕获 | **采用**：不改变回调存储模型/ABI，直接消除环；与 CR20261206002 同口径 |
| B. 所有 stored callback 统一捕获 `weak_ptr` 到自身再 lock | 对没有 sender 参数的回调也可避免自环，但增加回调开销与写法差异 | 不采用：当前所有事件均有 sender 或无需控件捕获；只对确定环做最小修复 |
| C. 控件析构时主动清空所有回调/由 parser 管理回调 | 改动面大、可能影响回调重入/生命周期语义，且不能解决用户 C++ 直接设置回调的问题 | 不采用：超出本 CR |
| D. 只修 TreeView，不改 CheckBox | CheckBox 数据绑定仍泄漏；不满足验收 | 不采用 |

## 4. 详细设计

### 4.1 TreeView `onSelect`

`src/LayoutParser.cpp` 的 TreeView 分支改为：

```cpp
tv->setOnSelect([handler](shared_ptr<TreeView> sender, const string&) {
    handler(sender);
});
```

- `handler` 类型为 `function<void(shared_ptr<Control>)>`；`shared_ptr<TreeView>` 可隐式转换为 `shared_ptr<Control>`；
- 不捕获 `tv`；sender 由 `TreeView::selectNode`（`dynamic_pointer_cast<TreeView>(getThis())`）提供；
- 与 `parseEvents` 其它控件（Button/Slider/Splitter 等）一致，sentinel sender 为实际控件；缺失/空 handler 处理路径不变；
- 若调用方在控件生命周期内调用 `selectNode`，`getThis()` 有效；无额外空值兜底需求（与既有 sender 语义一致）。

### 4.2 CheckBox 双向绑定 `onCheckChanged`

`bindProperty()`（`src/LayoutParser.cpp:4149-4160`）改为：

```cpp
if (prop == PropertyNames::kCheckState) {
    if (auto cb = dynamic_pointer_cast<CheckBox>(ctrl)) {
        auto s = source;
        cb->setOnCheckChanged([s, dataContext](shared_ptr<CheckBox>, CheckState, CheckState newState) {
            string vs = PropertyNames::kCheckUnchecked;
            if (newState == CheckState::Checked) vs = PropertyNames::kCheckChecked;
            else if (newState == CheckState::Indeterminate) vs = PropertyNames::kCheckIndeterminate;
            dataContext->set(s, vs);
        });
    }
}
```

- 仅删除 `shared_ptr<CheckBox> weakCB = cb;` 与捕获项；
- lambda 体、值映射、`dataContext->set(s, vs)` 逻辑完全不变；
- `dataContext` 仍为裸指针捕获（由实例持有，跨控件生命周期有效），不新增 ownership；
- 若未来确实需要保活 CheckBox，应另用 `weak_ptr<CheckBox>` 并在回调内 lock；当前 lambda 不使用控件对象，无需保活。

### 4.3 生命周期与释放路径确认

修复后：

- 控件回调只持有 `handler`（action 函数对象）与数据绑定所需值（字符串 source、DataContext*），不再持有自身 `shared_ptr`；
- 释放顺序：`LayoutParser::clear()`（本 CR 不要求改动）清空 `m_controlsById`/调用 `m_dataContext->unwatchAll()`；布局根/父容器 `m_children` 释放最后一个控件 `shared_ptr` 时执行 `~ControlImpl` / 派生析构；回调随控件成员销毁；
- 组件实例中的 TreeView/CheckBox 同样通过 `parseControl` 尾部路径绑定，无额外所有权。

### 4.4 兼容性/文档影响

- 事件语义、sender 类型、异常传播、数据绑定方向/值映射均不变；无 ABI/JSON/schema/PropertyNames 变化；
- 用户手册无可见行为变化，不新增截图；
- 更新 `README.md` 测试清单（新增/更新测试项）与 `requirements/UICornerstone_配合修改清单_2026-12.md` 实施记录；完成后按流程更新 `design/guidelines/history.md`。

## 5. 测试计划

新增独立 console 测试 `test/test_cr_layout_callback_cycle.cpp`，加入 `test/CMakeLists.txt` 的 `UI_TEST_EXECUTABLES`；不依赖窗口（可用 `timeout 30 ./test_cr_layout_callback_cycle.exe`，全量脚本会带 `auto=5` 参数，程序忽略未知参数即可）。若需要窗口验证 CheckBox 点击，则复用 `TestRunMain`/`TestInstance` 最小 App。

| 编号 | 用例 | 断言/验收 |
|---|---|---|
| C1 | TreeView `onSelect` sender | 布局含 `tree-view`、`items:[{id:"n1",label:"Node 1"}]`、`events.onSelect`；`registerHandler` 记录 sender/nodeId；`selectNode("n1")` 后 handler 调用 1 次；`sender != nullptr`、`dynamic_cast<TreeView*>(sender.get()) == tv.get()`、nodeId=="n1" |
| C2 | TreeView 析构/无自环 | parse 后取 `weak_ptr<Control> weakTv`；**释放全部外部 `shared_ptr` 与测试局部变量**（含 `findControlById()` 返回值、局部 `tv`/`root`），`parser.clear()` 后确认 `parser` 不再持有目标，必要时调用 `parser.reset()`（`clear()` 不清 `m_handlers`，测试 handler 不得捕获控件 `shared_ptr`，推荐只记录 sender 的 `weak_ptr` 或调用计数）；断言 `weakTv.expired()`；用旧代码该断言应失败（self-cycle） |
| C3 | CheckBox 双向绑定仍生效 | `DataContext dc`；`LayoutParser parser(&dc)`；loading `check-box` with `"bind":{"check-state":{"source":"flag","mode":"twoway"}}`；`dc.set("flag", string("checked"))` 后 `cb->getCheckState()==CheckState::Checked`（验证 one-way watch）；**双向回调必须通过真实交互路径触发**——左键 MouseDown（或键盘 Space）经 `handleEvent`/最小窗口事件注入，不能只调用 `CheckBox::setCheckState()`（它不会调用 `m_onCheckChanged`）；断言 `dc.get("flag").asString()=="checked"` |
| C4 | CheckBox 析构/无自环 | 加载同一绑定布局，取 `weak_ptr<Control> weakCb`；按 C2 同口径释放全部外部 `shared_ptr`（含 `cb`/`root`/`findControlById` 临时值）、避免测试 handler 捕获控件，`parser.clear()` 后必要时 `parser.reset()`；断言 `weakCb.expired()`；旧代码应失败 |
| C5 | 反复加载/释放压力 | 对 C1/C3 布局循环 parse → `clear()` → drop root 20 次；每轮保留的 `weak_ptr<Control>` 均 expired；无崩溃/无累积（以 weak 过期作为确定性断言，不强依赖内存数值） |
| C6 | 事件与绑定回归 | 运行 `test_cr_layout_event_sender`（期望 18/18）、`test_layout_advanced` / `test_cr_menu_item_events` 等既有绑定/事件测试通过；`TreeView onSelect` 与 CheckBox 绑定的行为与修复前一致 |
| C7 | 构建/全量回归 | Debug/Release 编译零新增警告；`bash testing_scripts/run_regression.sh` 全量 `OK / 0 FAILED`；validator ctest 不降级（本 CR 不改 schema，仍 66/66） |

补充：

- C1 同时覆盖 TreeView `onSelect` sender 与正常 event 行为（`selectNode` 触发一次、sender 类型正确）；若 `test_cr_layout_event_sender` 已有 TreeView `onSelect` 用例，可在新测试中保留同等断言不降低覆盖；
- C2/C4 的 `weak_ptr::expired()` 使用 `LayoutParser::findControlById()` 返回的 `shared_ptr` 转为 `weak_ptr` 后，先释放所有外部 `shared_ptr`（包括测试局部变量、`root`、`parser.findControlById()` 临时变量）；注意 `LayoutParser::clear()` 不清 `m_handlers`，仅 `reset()` 清 handlers，测试 handler 不要捕获控件 `shared_ptr`，或检测前调用 `parser.reset()`；
- 测试输出使用 `OK`/`FAIL` 行，返回非 0 表示失败，符合 `run_regression.sh` 约检测；`timeout`/`auto=5` 参数忽略逻辑与既有独立测试一致；
- 不修改 `test_cr_layout_event_sender.cpp`，以其 18/18 作为 CR20261206002 不回归证据；C5/C6 顺带确认 `ContextMenu::addItem` 的 `weak_ptr` 包装回调与既有 `test_contextmenu` 不回归。

## 6. 风险与处理

| 风险 | 处理 |
|---|---|
| `TreeView::onSelect` sender 为 null 的异常生命周期 | 正常由 `selectNode` 传入 `getThis()`；C1 覆盖；与其它事件 sender 约定一致 |
| 删除 `weakCB` 后其他代码误用该捕获 | lambda 体内未使用变量，编译器/代码检视可直接确认；C3/C4 回归 |
| 修复后控件可能比旧代码更早析构，暴露悬垂外部指针 | 这是消除泄漏的预期；C5/全量回归验证 parser/UIContext 释放顺序；外部宿主应持有合法句柄 |
| 仅审计 LayoutParser，遗漏其他文件同类问题 | 本 CR 范围按 CR 描述限定 LayoutParser；§1.4 已覆盖该文件全部 stored callbacks；其他模块若发现另立 CR |
| 旧布局/组件实例中的 TreeView、CheckBox 行为变化 | 行为语义不变；仅移除 captured owning ptr；C3/C6 覆盖 |

## 7. 评审关注点

1. 确认采用“两处最小修复 + 全文件审计”，不引入通用 weak 捕获框架；
2. 确认 `StatusBar->setStatusItemOnClick` 的 `handler(nullptr)` 保持既有语义（非 Control sender，不在本 CR 改动）；
3. 确认测试是否新增独立 `test_cr_layout_callback_cycle.cpp` 并在 README/CMake 注册，或合并进 `test_cr_layout_event_sender`（本设计推荐独立，便于明确 18/18 不回归与新增析构断言）；
4. 确认 CheckBox 双向绑定的 C3 需窗口/事件注入验收，还是只用 one-way watch + 析构断言（推荐 C3 覆盖真实点击更新 DataContext）。

## 8. 设计评审记录（2026-12-20）

- 评审文件：设计器 `Temp/CR20261206003_Design_Review.md`；结论：**通过（可进入引擎实施，附非阻塞实施/测试注意）**。
- 复核确认：两处引用环属实；TreeView 改用 sender 正确；CheckBox 删除未使用强引用不影响 one-way watch 与 DataContext 语义；§1.4 全量回调审计与源码一致；不修改 ABI/JSON/schema/回调存储模型方向正确。
- 非阻塞注意已吸收到 §5：C3 必须经点击/Space `handleEvent` 路径触发 `m_onCheckChanged`（不能仅 `setCheckState()`）；C2/C4 释放全部外部 `shared_ptr`/局部变量、注意 `clear()` 不清 `m_handlers`（测试 handler 不捕获控件，必要时 `parser.reset()`）；保留既有事件/绑定回归验证；§1.4 行号后续可能偏移，定位以函数/语义为准。
- 状态：设计 **v1.1**，评审通过；**等待用户确认后启动实施**（当前未修改源码/测试，未交付）。
- **v1.1 复核（2026-12-20）**：设计器复核确认 §5 C3 已改为点击/Space `handleEvent`/事件注入路径并区分 one-way watch；C2/C4 全部外部 `shared_ptr`/局部变量释放、`clear()` 不清 `m_handlers`、必要时 `parser.reset()` 已补齐；C1/C5/C6 覆盖 sender、ContextMenu weak 包装与既有绑定回归；§8 评审记录已加。结论：**v1.1 完整吸收评审意见，维持通过**；可启动实施。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-20 | 初始设计：根因/全量 LayoutParser 回调审计、TreeView/CheckBox 最小修复、生命周期与 C1~C7 测试计划；提交评审 |
| v1.1 | 2026-12-20 | 吸收设计评审通过结论与非阻塞注意：明确 C3 事件路径（点击/Space handleEvent，非 setCheckState）、C2/C4 引用释放与 `clear()`/`reset()`/handler 捕获注意、C1/C5/C6 回归范围；增加 §8 评审记录；待用户确认后启动实施 |
| v1.2 | 2026-12-20 | 复审复核记录：v1.1 完整吸收评审意见，维持通过；进入引擎实施（未修改源码前状态） |
| v1.3 | 2026-12-20 | 引擎实施并验证交付：TreeView onSelect 改用 sender、CheckBox 删除 weakCB 捕获、新增 `test_cr_layout_callback_cycle`（14/14 Debug/Release）、全量回归 113 OK/0 FAILED、validator ctest 67/67、Release strict PASS；双方 closed 闭环；交付哈希见 §10 |

## 10. 实施与验证记录（2026-12-20）

### 10.1 实施落点

- `src/LayoutParser.cpp`：TreeView `onSelect` 改为 `[handler](shared_ptr<TreeView> sender, const string&) { handler(sender); }`（不再捕获 `tv`）；CheckBox 双向绑定删除未使用的 `shared_ptr<CheckBox> weakCB` 声明与 lambda 捕获，保留 `[s, dataContext]` 逻辑。
- 全量审计未发现其它 stored callback 持有 owning Control（§1.4）；未修改 JSON/schema/PropertyNames/ABI/回调存储模型。
- 新增 `test/test_cr_layout_callback_cycle.cpp` 并在 `test/CMakeLists.txt` 注册；更新 `README.md` 测试清单。

### 10.2 验证结果

- `test_cr_layout_callback_cycle` Debug/Release **14/14**：C1 TreeView `onSelect` sender 正确；C2/C4 释放后 `weak_ptr` 过期；C3 one-way watch + 点击 MouseUp `handleEvent` 触发 `m_onCheckChanged` 更新 DataContext；C5 反复解析/释放 20 次全部析构。
- 既有 `test_cr_layout_event_sender` 18/18 等事件/绑定回归在 Debug 全量回归通过。
- 全量 Debug 回归 **113 OK / 0 FAILED**；validator ctest **67/67**；Release 新测试通过；Release strict PASS。
- 与 CR20261211005 同批交付：DLL `80cffe78a1b35aac0e2a80b7e7bacf059c31f41f4eb498ca19557aac51cf7fa5`；validator `5b0cbe7a2c8c10b8f2ac2a1f7b1e376ed846d4d546429d0d73f1ac336895d812`；schema `0387cb5c594fde09e66f35c1811936c1dc9752948c0304be4c272915000cafb4`；part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`（未变）；part-types schema `3123d6efe2b5ef62c83a4250518655131113b54d70c6e224f19dd1465f325eac`（未变）；PropertyNames `dfdf356cfaf1d48d0808e160970cf9455404432ae961e731494a12d117050469`。`release/` 与设计器 `subModules/UICornerstone/` 已同步一致，`check_release_headers.py --submodule-root` PASS。
- CR 状态：设计器项 **closed**（无需设计器改动）；引擎项 **closed**（2026-12-20 实施并验证交付）；双方 closed，CR20261206003 闭环。未提交/未推送。
