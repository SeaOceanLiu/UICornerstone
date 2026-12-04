# CR20261203001 设计：WinFrame 布局加载后标题 Label 不可见

> 状态：**v3 定稿：复核通过并实施（2026-12-03）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261203001（设计器 open / 引擎 open）
> 类型：bug（复合控件内部子控件创建时机）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

布局 JSON 中 `win-frame` 带非空 `"title"`，加载后标题栏可见但文字为空；`title` 属性与 `title-label.caption` 均正确，`title-label.visible == 0`。

源码链路核实：

1. `WinFrame` 构造函数（`src/WinFrame.cpp:4-85`）通过 `ButtonBuilder/PanelBuilder/LabelBuilder` 创建 `m_closeButton/m_titleBar/m_titleLabel/m_clientPanel` 并 `addControl`；
2. `LabelBuilder::build()` 调用 `Label::create()`；此时 `WinFrame` 尚未 `adoptContext`，`GET_CONTEXT == nullptr`，`Label::create` 在 `src/Label.cpp:109` 提前返回（`m_isCreated=false`，`m_visible` 仍为构造初值 false）；
3. `LayoutParser::parseWinFrame` 随后 `adoptContext(winFrame)` / `winFrame->create()`；`WinFrame::create`（`src/WinFrame.cpp:92-100`）只调用 `ControlImpl::create()` 并注册焦点边界，**不创建内部子控件**；
4. `setTitle()`（`:430-435`）只是写 `m_title` 与 `m_titleLabel->setCaption()`；Label 从未 create → 不绘制。

同类审计：

| 控件 | 内部控件创建时机 | 结论 |
|---|---|---|
| Button | `create()` 内 `ensureCaptionLabel`/Actor 补建（`Button.cpp:55+`） | 正常 |
| CheckBox | `create()` 内 `createCaption()`（`CheckBox.cpp:40/253`） | 正常 |
| Dialog/Popup | `open()` 时 context 已就绪再构建内容 | 正常 |
| ProgressBar/Slider/ColorPicker | 懒建时 context 已就绪 | 正常 |
| **WinFrame** | 构造期创建，create 不补建 | **本 CR** |

## 2. 目标与非目标

**目标**

1. WinFrame 在 context 就绪后的 `create()` 中幂等补建内部子控件（titleBar/titleLabel/closeButton/clientPanel）；
2. 加载带 `title` 的 win-frame 后，`title-label` `visible=1`、caption 等于 title、标题文字可见；
3. 设计器预览、导出 C/C++ 工程、C ABI 加载行为一致；
4. 不回归 WinFrame 拖动/关闭/标题栏配色/布局/初始隐藏；
5. 不新增 ABI/JSON/schema。

**非目标**

- 不改变 `Label::create` 的“无 context 延迟创建”语义；
- 不引入全局“递归 create 所有子控件”的框架级改动（风险面大）；
- 不改变 WinFrame 内部子控件的所有权/事件规则。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. `WinFrame::create()` 内幂等创建四个内部子控件 | 局部、语义清晰；与 Button/CheckBox 模式一致 | **采用** |
| B. `ControlImpl::create()` 递归创建所有未创建子控件 | 框架级；可能提前创建懒加载/内存敏感控件，影响面大 | 不采用 |
| C. `parseWinFrame` 单独 `titleLabel->create()` | 只修 parser 路径；直接 C++/Builder 构造仍坏 | 不采用 |
| D. LabelBuilder 延迟到父 create 重试 | 需改 Builder/生命周期契约 | 不采用 |

## 4. 详细设计

### 4.1 `WinFrame::create`

```cpp
void WinFrame::create() {
    bool vis = m_visible;              // 保留初始隐藏
    ControlImpl::create();
    m_visible = vis;

    // CR20261203001：构造期 context 未就绪，内部控件 create 提前返回；
    // 在 context 就绪后的 create 中幂等补建（不改变隐藏父帧的可见性）。
    if (m_titleBar)    m_titleBar->create();
    if (m_titleLabel) {
        m_titleLabel->create();
        m_titleLabel->setCaption(m_title);   // W2：补建后防御性回放 title（setTitle 可能早于 create）
    }
    if (m_closeButton) m_closeButton->create();
    if (m_clientPanel) m_clientPanel->create();

    FocusManager* fm = m_context ? m_context->focusManager : nullptr;
    if (fm) fm->registerBoundary(this);
}
```

要点：

- **W1（create 时机）**：`parseWinFrame` 在 `adoptContext(winFrame)` 之后、解析结束时调用 `winFrame->create()`（`LayoutParser.cpp:1943-2013`），此时实例 `textRenderer/font` 已就绪；直接 C++/Builder 路径需在 `setContext`（含 renderer）后 create，与其它控件契约一致。若 renderer 尚未就绪，`Label::create` 会保持 `m_isCreated=false`，下次显式 create 重试；
- `ControlImpl::create()` 幂等；子控件 `create()` 已创建时直接返回；
- `Label::create` 成功后 `ControlImpl::create` 将 `m_visible` 置 true；标题 Label 恢复绘制；
- WinFrame 自身初始隐藏（JSON `visible:false`）仍由 `vis` 保留；子控件可见性由父可见性级联，不会强行弹出窗口；
- `titleBar` 先于 `titleLabel` 创建（父先于子），closeButton/clientPanel 无依赖；
- `recreate()`/重复 `create()` 安全。

### 4.2 与解析/Builder 路径的关系

- 声明式：`parseWinFrame` 构造 → `adoptContext` → `create()` → 本修复补建；
- 直接 C++/Builder：`make_shared<WinFrame>` → 挂树 `setContext` → `create()` → 同样补建；
- `setTitle` 在 create 前后均可：create 前后只写 caption，补建后由 Label 正常渲染；
- 已创建的 WinFrame 再次 setContext/recreate 不重复创建（幂等）。

### 4.3 测试计划

新增 `test_cr_winframe_title_create.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | `UICornerstone_LoadLayout` 加载含 `win-frame title:"..."` 的布局 | `getTitleLabel()->getVisible()==true`；caption == title；截图标题栏有文字 |
| T2 | 程序化 Builder 构造 WinFrame 后挂树 create | 同上 |
| T3 | 初始 `visible:false` 的 win-frame | 自身 `visible==false`；`titleLabel` 已创建且 visible；show 后标题 caption/绘制可见 |
| T4 | create 后 `setTitle("新标题")` | caption/绘制更新 |
| T5 | 拖动/关闭按钮 | 行为不回归；关闭仍 hide |
| T6 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED |
| T7 | `setRect` / recreate 后 | 标题仍可见、caption 不丢（W3/T7） |

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 子控件被提前创建导致资源加载 | 只在 context 就绪后的 create 执行，与正常控件一致 |
| 初始隐藏窗口被子控件 create 弹出 | 子控件 create 不改变父可见性；WinFrame 自身 `vis` 保留 |
| 重复 create | 全部 create 幂等 |
| 关闭按钮图片资源缺失 | 既有路径；create 失败仅不显示图标，不影响标题 |
| 其它复合控件同病 | 已审计：Button/CheckBox/Dialog/Popup/ProgressBar/Slider/ColorPicker 均在 context 就绪后创建 |

## 6. 文档与交付

- 无 ABI/JSON/schema 变更；
- 可选手册备注：WinFrame 内部控件随 create 补建（无需用户操作）；
- 发布：回归 + release + subModules 同步；清单「引擎」置 closed。

## 7. 评审关注点

1. 采用 WinFrame 局部补建（方案 A）是否接受，还是希望框架级递归 create；
2. 初始隐藏窗口的子控件创建时机是否接受（父隐藏期间创建、显示时直接渲染）；
3. 是否需要额外暴露 `title-label` 的 `GetPtr` 键（现有 `getTitleLabel()` C++ 访问器已足够）。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-03 | 初版：确认构造期无 context 导致 Label create 提前返回、WinFrame::create 不补建；方案 A 局部幂等补建；测试 T1~T6；待评审 |
| v2 | 2026-12-03 | 评审通过；W1 create 时序确认、W2 补建后回放 caption、W3 T3 精确断言；补 T7（setRect/recreate）；待实施 |
| v3 | 2026-12-03 | 实施：WinFrame::create 幂等补建四内部控件 + 回放 title；测试 12/12；全量回归通过 |
