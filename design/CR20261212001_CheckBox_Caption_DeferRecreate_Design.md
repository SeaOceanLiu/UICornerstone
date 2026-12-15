# CR20261212001 设计：CheckBox 预览 caption 不可见（解析期 DeferRecreate）

> 状态：**closed（v1.4，2026-12-13 实施并回归通过）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261212001（设计器 open / 引擎 open）
> 类型：bug
> 边界：本文档只做分析/设计；实施阶段再修改引擎源码。
> 关联：CR20261211003（组件 parts 延迟应用）、`design/ComponentSystem_Design.md`、`docs/controls/checkbox.html`

## 0. 修订记录

### v1.4（2026-12-13）：实施与验证

- `LayoutParser` 新增 `PendingCheckBoxCaption` 队列；`parseLayout` 顺序为 component parts → `resolveFontInheritance` → CheckBox caption 重放/重建。
- `CheckBox::rebuildCaptionAfterParse()` + `Label::rebuildAfterDeferredParse()` 实施；不替换 caption 指针、不改变宿主可见性。
- `parseCheckBox` 记录 JSON `visible` 并在最终 create 后回写，闭合 C11。
- 新增 `layouts/cr_checkbox_caption.json`、`test_cr_checkbox_caption`（32/32）；同步更新 `test/CMakeLists.txt`。
- 验证：专项 Debug/Release 32/32；`test_cr_embedded_label` 53/53；全量回归 **105 OK / 0 FAILED**；validator ctest 24/24；release validator 全量 layouts strict PASS。
- 交付：Release DLL `11d256f6a13a88d429349b8e7ebe48d482330e6fc4a2c49a2a5bcff571ff1c6b`；schema/tool/PropertyNames 未变；release/submodule 已同步；用户手册补充 JSON caption/内嵌字体说明。
- 交付头补丁：binding 发布头 `PropertyNames.h` 旧副本 `efd6b3ca…` 已同步为 `fef8b853…`（含 `kJsonParts`），并补 `release/include/PropertyNames.h` 供 binding `CopyPropertyNames` 查找；DLL 哈希不变。
- 设计器复验：删除预览兜底；Debug auto=2 **753/0**、auto=3 `preview checkbox caption/border OK + REPORT-OK`、main/Temp strict PASS、Debug/Release 零警告；CR12001 双方 closed。
- C12b（非最后 root 父链继承）仍为 known limitation，不纳入本 CR。

### v1.3（2026-12-13）：C13 对齐基线澄清

- C13 不硬编码 TextLeft 的 `AM_MID_RIGHT`；改为与“正常创建的同 layout CheckBox”对比最终 rebuild 前后的一致性。
- 明确 TextLeft 默认对齐若在正常创建路径下已与概念值不一致，属于既有 `syncCaptionAlignmentFromLabel()`/`adjustSpaceAssignment()` 问题，另立 CR，不纳入本 CR。

### v1.2（2026-12-13）：响应 v1.1 复审

- 明确非阻断范围：`parseLayout()` 只对最后一个 top-level root 调用 `resolveFontInheritance()` 是既有 **多 root 继承限制**，本 CR 不修复；A2 只保证所有 root 的 caption 可见与内嵌字体覆盖一致。
- C12 拆为 C12a（caption 可见性 + 内层 font.name/size 覆盖与 root 顺序无关）与 C12b（非最后 root 父链继承 parity，known limitation，另立 CR 或明确不纳入）。
- 边界表“多 root 布局顺序不同”改为“内嵌字体覆盖与 caption 重建不受 root 顺序影响”，避免理解为完整继承一致。
- 新增 C13：额外 `Label::recreate` 后的 TextLeft/默认对齐显式化回归检查。

### v1.1（2026-12-13）：响应设计器评审

- 采纳方案 A 的边界：解析全部退出后只重建内部 caption、不替换指针、不调用 `CheckBox::recreate()`。
- **闭环内嵌字体继承阻断**：caption-label 的内嵌 `font.name/size` 不再只依赖解析期写入；队列记录内嵌覆盖值，在 `resolveFontInheritance()` **之后**重新应用，再重建 caption。这样顶层同节点字体与父链继承字体都不会覆盖内层显式值。
- 新增 C9b/C9c：单根 Panel 下覆盖 `font.size` / `font.name` 冲突；补齐父链继承场景。
- 队列改为 `swap` 到局部变量后处理，避免延长 CheckBox 生命周期。
- C7 基线改为与正常创建 CheckBox 对齐，不依赖修复前 `lineHeight=0` 的坏状态；不测试私有 `getBoxDrawRect()`。
- `rebuildCaptionAfterParse()` 注释明确“仅 LayoutParser 在解析完成后调用”。

## 1. 问题与现状

### 1.1 复现

设计器提供的最小布局 `Temp/cr_checkbox_caption.json`：

```json
{
  "controls": [
    {
      "type": "check-box",
      "id": "cbRepro",
      "rect": { "x": 40, "y": 40, "w": 160, "h": 28 },
      "caption": "复选框",
      "colors": { "text": { "normal": "#333333FF" } }
    }
  ]
}
```

`validate_layout --strict` PASS，但引擎预览只绘制复选框方框/边框，不绘制 caption 文本。

设计器只读探针结果：

- 宿主 `check-box` 的 caption/text 读回正常；
- `GetPtr("caption-label")` 返回非空内部 Label；
- 但内部 Label `visible=0`，文本缓存为空；
- 设计器 auto=3 `preview checkbox caption` FAIL；设计器侧已加临时兜底（`LoadLayout` 后重设一次 caption），引擎修复后应删除。

### 1.2 代码现状

相关路径：

| 位置 | 行为 |
|---|---|
| `src/LayoutParser.cpp` `parseControl()` | 进入函数即 `DeferRecreate`，覆盖整个 `parseXxx` 调用 |
| `src/LayoutParser.cpp` `parseCheckBox()` | 构造 `CheckBox` 后立即 `adoptContext()`，随后设置 caption/font-size/caption-label |
| `src/CheckBox.cpp` 构造函数 | 调用 `createCaption()` 创建内部 `Label`（此时无 context，`Label::create()` 守卫返回） |
| `src/ControlBase.cpp` `ControlImpl::setContext()` | 设置 context 后调用 `recreate()`，再递归子控件 |
| `src/Label.cpp` `Label::recreate()` | **第一行**判断 `ControlImpl::isDeferredRecreate()`，为真直接 return |
| `src/Label.cpp` `Label::setFontSize()` | 先 `releaseFont()`，再 `recreate()`；延迟期 `recreate()` 被跳过 |
| `src/CheckBox.cpp` `CheckBox::create()` | `if (m_isCreated) return;` 早期返回；不会在解析末尾补建 caption |

`Button` 不受影响，因为 Button 的 caption Label 采用懒创建（`ensureCaptionLabel`），首次非空 caption 才创建，且不在构造函数中提前建 Label。CheckBox 的 caption 在构造函数中创建，依赖 `setContext` 的 `recreate` 完成首次 `Label::create()`。

## 2. 根因分析

### 2.1 实际调用顺序

以 `parseCheckBox` 为例（`parseControl` 已在外层持有 `DeferRecreate`）：

1. `make_shared<CheckBox>`：
   - 构造函数 `createCaption()` 创建 `m_caption`（内部 Label）；
   - 此时无 context，`LabelBuilder::build()` → `Label::create()` 因 `GET_CONTEXT == nullptr` 返回，`m_isCreated=false`，`visible=false`。
2. `adoptContext(checkBox)`：
   - `CheckBox` 获得 context；
   - `ControlImpl::setContext()` 调用 `CheckBox::recreate()`；
   - `CheckBox::create()` 执行 `createCaption()`（已存在直接返回）、`addControl(m_caption)`；
   - `addControl` 给 caption 设置 context，caption 的 `setContext()` 调用 `Label::recreate()`；
   - 但此时仍在外层 `DeferRecreate` 内，`Label::recreate()` 第一行直接 return；
   - 结果：CheckBox 自己 `m_isCreated=true`，caption 仍是 `m_isCreated=false`、`visible=false`。
3. 解析 caption/font-size/caption-label：
   - `CheckBox::setStringProperty("caption")` 更新 `m_captionText` 并调用 `m_caption->setCaption()`；
   - `Label::setCaption()` 更新文本后调用 `recreate()`，仍被 DeferRecreate 跳过；
   - `setCaptionSize()` 调用 `m_caption->setFontSize()`，先 `releaseFont()`，随后 `recreate()` 仍被跳过；
   - caption 的文本缓存仍是空串，字体指针可能已为空。
4. `parseCheckBox` 末尾 `checkBox->create()`：
   - CheckBox 在步骤 2 已经 `m_isCreated=true`，直接 return；
   - caption 再没有任何重建入口。

### 2.2 结论

不是 caption 文本/颜色属性没写进去，而是 **内部 Label 的首次创建与后续文本/字体重建都被解析期 `DeferRecreate` 抑制**；外层 CheckBox 已创建，末尾 `create()` 又是空操作，最终留下：

- `caption-label` 指针有效；
- `m_isCreated=false`、`visible=false`；
- `m_lines` 为空/旧值；
- 可能 `m_font=nullptr`。

绘制时 CheckBox 只画方框，caption 不参与绘制。

### 2.3 与 CR20261211003 的关系

CR20261211003 的空 part 崩溃是同类问题的另一表现：内部/目标 Label 在 `DeferRecreate` 内 `releaseFont()` 后 `recreate()` 被跳过。该 CR 已引入“解析结束后统一应用”的延迟队列。本 CR 只覆盖 CheckBox 内部 caption，不复用组件 parts 的业务队列，但沿用同一原则：**解析期只记录，等 DeferRecreate 退出后做一次最终重建**。

## 3. 目标与非目标

### 3.1 目标

1. JSON 布局中的 `check-box` caption 在解析完成后可见，文本与方框同时绘制；
2. `caption-label` 内嵌 caption/字体/颜色/对齐/shadow/line-height 等设置仍生效；内嵌显式 `font.name/size` 优先于顶层同名字段与父链继承结果（per-field）；
3. `checked`/`check-state`、caption 各态色、`font-size` 正常；
4. 无 caption 的 CheckBox 保持方框-only 行为；
5. 不改变 CheckBox 的 C ABI / C++ Binding / JSON 属性集合；
6. 设计器可移除预览兜底，`preview checkbox caption` 转为 OK；
7. 不引入每帧重建或新的渲染开销。

### 3.2 非目标

- 不重构 CheckBox caption 为 Button 式懒创建（范围大，影响 box 尺寸计算）；
- **不修复 `parseLayout()` 多 root 字体继承限制**：当前只对最后一个 top-level root 调用 `resolveFontInheritance()`；非最后 root 的父链继承 parity 由后续独立 CR 处理；
- **不修复 CheckBox TextLeft 既有对齐问题**：若正常创建路径下 TextLeft 默认对齐已与概念 `AM_MID_RIGHT` 不一致，另立 CR 处理；本 CR 只验证最终 rebuild 不改变正常创建基线；
- 不改变 `Label::recreate()` 的 DeferRecreate 语义（会影响所有控件）；
- 不处理其它复合控件的内部 Label 延迟重建（另做专项审计）；
- 不新增 schema 属性、PropertyNames 常量或 CABI 接口；
- 不改变 CheckBox 方框尺寸/布局算法（只在最终重建后重算一次）。

## 4. 方案比较

评审提出的两个字体修正方向都需要再结合“父链继承”验证：

- **只标记 caption Label 显式字体上下文**：能修复 CheckBox 顶层 `font.size` 显式时的同节点覆盖（评审复现场景）；但若父容器显式字体继承到 CheckBox，`resolveFontInheritance()` 会先调用 `CheckBox::setCaptionSize()/setFont()` 把内层值覆盖，caption 的显式标志无法阻止宿主 setter 的传播。
- **resolveFontInheritance 跳过 CheckBox 内部 caption**：同样只能阻止 resolve 直接递归覆盖，阻止不了宿主 setter 在继承阶段覆盖内层值；并且需要把 parser 与 CheckBox 私有 caption 结构耦合。

因此推荐把“内嵌字体最后应用”作为方案 A 的一部分，而不是只在解析中段标记一次：

| 方案 | 说明 | 评价 |
|---|---|---|
| **A2. 解析末尾队列 + 内嵌字体最后应用（推荐）** | 队列记录 caption-label 的 `font.name/size` 覆盖值；在 `resolveFontInheritance()` **之后**重新应用覆盖，再重建 caption | **采用**：同时覆盖顶层同节点、父链继承、多根布局顺序；保留 per-field 语义（只覆盖内层显式字段） |
| A1. 解析中段只标记 caption 显式字体上下文 | caption-label 写 font.name/size 时 `setFontContext(..., true, ...)` | **不足**：父链继承经宿主 setter 传播时仍会覆盖；且 coarse explicit 会冻结未显式字段 |
| A3. `resolveFontInheritance()` 跳过 CheckBox 内部 caption | 避免递归直接覆盖 | **不足**：宿主 setter 继承传播仍覆盖；parser 需知道 CheckBox 内部 Label；不推荐 |
| B. `parseCheckBox` 末尾直接 `checkBox->recreate()` | 利用 `CheckBox::recreate` → `createCaption()` → `LabelBuilder::build()` 直接 `Label::create()`，可绕过 DeferRecreate | **不采用**：会替换 caption 指针，且 `recreate()` 走 `ControlImpl::create()` 会 `setVisible(true)`，覆盖 JSON `visible:false`；同时依赖“LabelBuilder 不检查延迟”的隐含实现 |
| C. `Label::recreate` 在延迟期记录 pending，解析末尾统一 finalize | 通用性最好 | 影响面大，需全量评估所有 Label/复合控件；不适合本 CR 热修 |
| D. CheckBox caption 改为 Button 式懒创建 | 可根治构造期创建时序 | 大改 `setBoxSize`/layout 依赖；回归风险高 |
| E. 仅把 `adoptContext` 移到属性解析之后 | 减少一次提前 create | **不足**：仍在 `parseControl` 的 DeferRecreate 内；末尾 `create()` 仍可能空操作 |

结论：采用 **A2**。A1/A3 作为评审偏好的最小改动备选，但无法完整满足父链继承场景。

## 5. 详细设计

### 5.1 数据结构与调用点

`include/LayoutParser.h` 增加：

```cpp
// CR20261212001：CheckBox 内部 caption 在解析期被 DeferRecreate 抑制，
// 待全部 parseControl 退出、resolveFontInheritance 完成后再重建。
struct PendingCheckBoxCaption {
    std::shared_ptr<CheckBox> box;
    bool fontNameSet = false;
    FontName fontName = FontName::HarmonyOS_Sans_SC_Regular;
    bool fontSizeSet = false;
    float fontSize = 0.0f;
};
std::vector<PendingCheckBoxCaption> m_pendingCheckBoxCaptions;
void finalizePendingCheckBoxCaptions();
```

`LayoutParser::parseLayout()`：

1. 开头清空 `m_pendingCheckBoxCaptions`（与 `m_pendingComponentParts` 同生命周期）；
2. 所有 `parseControl`/`parseCheckBox` 完成后：
   ```cpp
   applyPendingComponentParts();
   resolveFontInheritance(root.get());
   finalizePendingCheckBoxCaptions();
   ```
3. `LayoutParser::clear()` 一并清空队列。

`LayoutParser::parseCheckBox()`：

- 解析 `caption-label.font.name/size` 时，除现有宿主 setter 外，把内嵌显式值记录到 `PendingCheckBoxCaption`；
- 末尾（`checkBox->create()` 之后）`push_back(std::move(pending))`；
- 只记录 **caption-label 内嵌值**；顶层 `font`/`font-size` 不进入覆盖字段，仍由字体继承系统处理；
- 同时记录 JSON `visible` 并在 `checkBox->create()` 后回写：子 CheckBox 构造时继承父 context，`adoptContext` 不触发 create，末尾 `ControlImpl::create()` 会恢复默认 `visible=true`；回写保证 `visible:false` 不被覆盖（C11）。

不在解析中途重建：此时仍在 DeferRecreate 内，`Label::recreate()` 仍会被跳过。

### 5.2 CheckBox 侧最终重建接口

`include/CheckBox.h` 增加一个仅解析器使用的 public 方法（命名已评审通过）：

```cpp
// CR20261212001：仅 LayoutParser 在解析完成、字体继承结束后调用。
// 重建内部 caption（DeferRecreate 已退出），不替换指针、不改变宿主可见性。
void rebuildCaptionAfterParse();
```

`src/CheckBox.cpp` 实现：

```cpp
void CheckBox::rebuildCaptionAfterParse() {
    if (!m_caption) createCaption();
    if (!m_caption) return;

    // addControl 幂等；保证 caption 已挂到 CheckBox 并继承 context。
    addControl(m_caption);

    // 此时 DeferRecreate 深度为 0：Label 内部 recreate 会真正 releaseTexts + create，
    // 按当前 m_caption/字号重建文本缓存并恢复 visible=true。
    m_caption->rebuildAfterDeferredParse();

    // 字体/文本重建后行高才可靠，重新计算方框与 caption 占位。
    setBoxSize();
    adjustSpaceAssignment();
    adjustBoxVerticalAlign();
}
```

设计说明：

- **不替换 caption 指针**：`GetPtr("caption-label")` 在解析期间/之后拿到的句柄保持有效；若改调 `CheckBox::recreate()`，内部会 `releaseCaption()` 并新建 Label，指针会变化。
- **不调用 `CheckBox::recreate()`**：该路径会走 `ControlImpl::create()` → `setVisible(true)`，覆盖解析期已设置的 `visible:false`；本方法只重建内部 caption，不改变宿主可见性。
- **不重新应用宿主快照**：JSON 属性在解析阶段已写入 `CheckBox`/caption 字段；此处只需重建 Label 的字体与文本缓存，避免 `captureCaptionState()` 覆盖解析期状态。
- **内嵌字体由调用方先重放**：`finalizePendingCheckBoxCaptions()` 在调用本方法前，用 `CheckBox::setFont()/setCaptionSize()` 重新应用 caption-label 的显式 `font.name/size`；这两个宿主 setter 会同步更新宿主字段与 caption Label。
- **Label 公共入口**：`Label::recreate()` 是 private；新增 `Label::rebuildAfterDeferredParse()` 作为内部复合控件专用入口，内部调用 `recreate()`，避免把 CheckBox 变成 Label 的 friend 或暴露 private 虚函数。
- **幂等**：重复调用只会再次重建，不会重复挂子控件（`addControl` 已有去重）。
- **context 守卫**：若 parser 没有 viewport target（`adoptContext` 未绑定 context），`Label::recreate()` → `create()` 会因 `GET_CONTEXT == nullptr` 返回；后续正常挂树时 `setContext` 仍走原有两阶段创建路径。该方法不在无 context 时强行创建。
- **字号/对齐**：`m_caption->recreate()` 使用 Label 当前 `m_fontSize`/`m_caption`/颜色/对齐；`caption-label` 内嵌设置已在重放阶段写回，保持不变。
- **checked 状态**：`CheckBox::create`/`createCaption` 已把宿主 state 同步到 caption；重建不改变 `CheckState`。
- **额外 recreate 的回调**：`resolveFontInheritance()` 可能在内层字体重放前已触发 caption 创建/更新，最终 rebuild 会再次 `recreate()`；功能上无害。C13 以正常创建的同 layout CheckBox 为基线，确认 rebuild 不改变对齐/不误标显式；TextLeft 概念默认若与正常创建基线不一致，属既有问题，另立 CR。

### 5.3 与字体继承、主题的顺序

`finalizePendingCheckBoxCaptions()` 放在 `resolveFontInheritance()` **之后**：

1. `resolveFontInheritance()` 先按现有规则处理 CheckBox 顶层/父链继承：
   - CheckBox 有顶层显式字体时，resolve 只递归 caption，可能把 caption 字号覆盖成宿主顶层值；
   - CheckBox 无显式字体时，resolve 会调用 `CheckBox::setFont()/setCaptionSize()` 传播父链字体，同样可能覆盖 caption 内层值。
2. `finalizePendingCheckBoxCaptions()` 再按队列重放 caption-label 的显式 `font.name/size`：
   - 只有内层显式字段被重放，未显式字段保留继承结果（per-field inner wins）；
   - 随后 `rebuildCaptionAfterParse()` 在 DeferRecreate 之外重建文本/字体缓存并恢复可见。
3. 这样不依赖 `parseLayout()` 只对最后一个 root 调用 `resolveFontInheritance()` 的现状：所有队列中的 CheckBox 都会在继承结束后重放内嵌字体。

主题晚应用沿用既有 `ThemeRuntime` 显式值机制；本 CR 不新增主题规则，也不改变 theme 对 CheckBox 宿主字体的现有行为。

### 5.4 边界场景

| 场景 | 预期 |
|---|---|
| 无 caption 的 CheckBox | caption Label 文本为空，重建后仍无可见文字；方框尺寸/布局不变 |
| `visible:false` 的 CheckBox | 只重建内部 caption，宿主可见性保持 false（不能走 `CheckBox::recreate`） |
| 只有 `caption`，无 font-size | caption 使用默认/主题字号，重建后可见 |
| `caption-label` 内嵌 caption/font/colors | 内层值仍优先，重建后保持 |
| 顶层 CheckBox `font-size:20` + `caption-label.font.size:18` | 最终 18（评审 C9b 单根 Panel） |
| 顶层 CheckBox `font.name:A` + `caption-label.font.name:B` | 最终 B；未显式 size 时保留顶层/继承 size |
| 父 Panel `font-size:20` + CheckBox `caption-label.font.size:18` | 最终 18；宿主 setter 传播后由最终重放覆盖 |
| 父 Panel `font.name:A` + CheckBox `caption-label.font.size:18`（无内层 name） | name 继承 A，size 为 18（per-field） |
| 多 root 布局顺序不同 | **内嵌字体覆盖与 caption 重建**不受 root 顺序影响；非最后 root 的父链继承 parity 仍受既有 `parseLayout()` 多 root 限制，不纳入本 CR |
| `checked`/`check-state` | 状态与方框绘制不变；caption 颜色按状态解析 |
| 多实例/组件模板内 CheckBox | 队列按实例持有 `shared_ptr`，不会串实例 |
| 解析失败/空 controls | `parseLayout` 提前返回；队列在下次 parseLayout 开头清空，不泄漏到下一次 |
| 无 viewport target 的 LayoutParser | 最终重建的 `Label::create` 因无 context 跳过；挂树后仍按既有两阶段路径创建 |
| 运行时 `GetPtr("caption-label")` | 指针不变；修复后首次可见，后续 recreate 仍保持 |

## 6. 验收与测试计划

### 6.1 引擎自动化测试

新增 `layouts/cr_checkbox_caption.json`（设计器 fixture 入库）和 `test/test_cr_checkbox_caption.cpp`，建议用例：

| 编号 | 断言 |
|---|---|
| C1 | `UICornerstone_LoadLayout` 成功，布局 strict PASS |
| C2 | `FindControl("cbRepro")` 返回 CheckBox，`GetPtr("caption-label")` 非空 |
| C3 | caption Label `isCreated()==true` 且 `getVisible()==true` |
| C4 | caption 文本为 `复选框`，`getCaptionSize()` 与预期字号一致 |
| C5 | caption 正常态文本色为 `#333333FF` |
| C6 | caption 文本尺寸/hot rect 宽度 > 0（确认不是空缓存） |
| C7 | 无 caption CheckBox：与正常创建的无 caption CheckBox 基线对齐（caption 文本为空、无可见文本、无崩溃）；基线取同一构建下正常 `create()` 的 CheckBox，不用修复前 `lineHeight=0` 状态断言“方框尺寸不变” |
| C8 | `checked`/`check-state` 与方框状态保持，caption 颜色随状态生效 |
| C9 | `caption-label` 内嵌配置（caption/font/colors/alignment）仍优先，且不因最终重建丢失 |
| C9b | 单根 Panel + CheckBox：顶层 `font-size:20`、`caption-label.font.size:18`，断言 caption 字号 18（必须单根，避免只对最后一个 root 调 resolve 的现状掩盖问题） |
| C9c | 单根 Panel + CheckBox：顶层 `font.name:A`、`caption-label.font.name:B`，断言 caption 字体名 B；再补父 Panel `font-size:20` + 内层 size 18 的继承冲突 |
| C10 | 连续两帧绘制/根控件 recreate 后 caption 仍可见（防回归到“首帧后消失”） |
| C11 | `visible:false` 的 CheckBox 宿主仍保持不可见（最终重建不得调用 `CheckBox::recreate` 覆盖宿主可见性） |
| C12a | 多 root 布局：CheckBox 位于非最后 root / 最后 root 时，caption 可见性与内层 font.name/size 覆盖优先级一致 |
| C12b | 非最后 root 的父链继承 parity：标记 **known limitation**（`parseLayout()` 仅对最后 root 调用 `resolveFontInheritance()`），本 CR 不修复，另立 CR 或明确不纳入；测试可只记录现状，不作为本 CR 失败项 |
| C13 | 额外 `Label::recreate` 对齐回归：以**正常创建的同 layout CheckBox** 为基线（TextLeft 与默认 TextRight 各一组），比较最终 rebuild 前后 caption alignment 是否一致；不硬编码 TextLeft 的 `AM_MID_RIGHT`。若正常创建基线本身与概念默认不符，记录为既有对齐问题并另立 CR，不作为本 CR 失败项；显式 `caption-label.alignment` 仍保持显式 |

测试运行：

- 专项：`test_cr_checkbox_caption` Debug/Release，auto=5；
- 现有 CheckBox 回归：`test_checkbox`、`test_checkbox_cabi`、`test_cr_embedded_label`、`test_layout`、`test_property_cabi`、`test_cr_slot_controls`；
- 全量回归 `bash testing_scripts/run_regression.sh`，目标 **0 FAILED**；
- validator ctest 24/24（本次不改 validator/schema，仍须确认）；
- `validate_layout --strict` 校验新 fixture。

### 6.2 设计器联调

- 移除设计器预览的 caption 临时兜底；
- 设计器 auto=3 `preview checkbox caption` 应 OK；
- `Temp/cr_checkbox_caption.json` 预览显示“复选框”文本与方框；
- 设计器 `Dialog testing.csd` 等含 CheckBox 的样例复验，无仅有方框的情况；
- main/M3 导出 strict、保存重开保持通过。

### 6.3 用户手册与截图计划

- `docs/controls/checkbox.html` 检查 caption 说明与截图；
- 实施复核：现有 `docs/assets/controls/checkbox-overview.png` 已展示 caption 文本，本次修复恢复的正是既有目标视觉，不改控件外观，因此无需重绘；新增 `layouts/cr_checkbox_caption.json` 作为 JSON 解析回归布局；
- 截图须来自引擎实际渲染，布局文件入库，遵守 `docs/assets/controls/README.md` 的命名/尺寸/可复现要求；
- 不需要改 schema、属性速查表或 CABI/Binding 速查表（无新增 API/属性）。

## 7. 风险与回滚

| 风险 | 缓解 |
|---|---|
| 解析末尾重建引入额外一次 caption 创建 | 每次 LoadLayout 每 CheckBox 一次；只重建内部 Label，不是每帧 |
| 重建覆盖 `caption-label` 内嵌值 | 内嵌 font.name/size 记录在队列并在 `resolveFontInheritance` 后重放；C9/C9b/C9c 断言 |
| 父链继承经宿主 setter 覆盖内层字体 | 最终重放放在继承之后，不用单纯 `setFontContext` 标记；C9c 覆盖父 Panel 场景 |
| `GetPtr` 句柄失效 | 不替换 caption 指针；仅 `recreate` 同一 Label |
| 队列延长 CheckBox 生命周期 | finalize 时 `swap` 到局部变量，处理完即释放；parseLayout 开头与 clear() 均清理 |
| 与组件 parts 延迟队列相互影响 | CheckBox 不是 M3 part schema 目标；两个队列独立，顺序固定 |
| 无 context parser 行为变化 | `Label::create` 原有 context 守卫保证不提前创建；挂树后走原路径 |
| 空 caption 出现不可见空 Label 影响布局 | 重建后仍为空文本；C7 与正常创建基线对齐，不依赖旧坏状态 |
| 主题晚应用再次覆盖内嵌字体 | 既有 ThemeRuntime 行为，本 CR 不新增/改变主题规则；若需 caption-label 主题显式值，另立 CR 评估 ThemeRuntime 记录 |
| 非最后 root 的父链继承缺失 | 既有 `parseLayout()` 多 root 限制；C12b 仅记录 known limitation，另立 CR 修复，不阻塞本 CR |
| TextLeft 既有对齐显式化问题 | C13 以正常创建基线对比，不硬编码概念值；若基线本身异常，另立 CR，不混入本 CR |

回滚：删除 `m_pendingCheckBoxCaptions` 队列与 `rebuildCaptionAfterParse()` 调用即可恢复原行为，不影响 CheckBox 属性/CABI/JSON 契约。

## 8. 实施顺序（评审通过后）

1. 新增 `layouts/cr_checkbox_caption.json` 与 `test_cr_checkbox_caption` 失败用例，确认能复现 `visible=0`，并补 C9b/C9c 单根 Panel 字体冲突用例；
2. 增加 `LayoutParser` 队列（含 caption-label 显式 font.name/size 覆盖值）与 `CheckBox::rebuildCaptionAfterParse()`；
3. 在 `parseLayout` 末尾按 `component parts → font inheritance → CheckBox caption 重放/重建` 顺序接入；
4. 跑专项、现有 CheckBox、全量回归、Release；
5. 刷新用户手册/截图（如需）与 `history.md`、CR 镜像清单；
6. 重新构建 Release DLL，更新交付哈希并同步 release/submodule；
7. 通知设计器移除兜底并复验。

## 9. 实施前确认事项

1. 采用 **A2**：解析末尾队列 + `resolveFontInheritance` 之后重放 caption-label 显式 font.name/size，再重建 caption；
2. 新接口命名 `rebuildCaptionAfterParse()` 与现有 `createCaption()`/`captureCaptionState()` 风格一致，实施时保留“仅 LayoutParser 解析完成后调用”注释；
3. 无 caption CheckBox 以 C7（正常创建基线）+ 现有回归为准；如需像素级截图，另行补充；
4. 用户手册截图刷新 `checkbox-overview.png` 或新增 `checkbox-caption-json.png` 专项截图，按现有截图规范执行；
5. C12b（parseLayout 多 root 继承）**不纳入本 CR**，建议另立 CR 跟踪；本 CR 只保证 C12a；
6. C13 的 TextLeft 对齐以正常创建基线为准；若基线本身异常，另立 CR，不在本 CR 内修 `syncCaptionAlignmentFromLabel()`。

> 本文档不包含已实施代码；设计已通过，进入实施阶段后再修改源码与验证。
