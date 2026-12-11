# CR20261210001 设计：Dialog 按钮顺序 button-order

> 状态：**closed（2026-12-10 评审通过、实施、检视回归修复并重新交付；专项 78/78，全量 100 OK / 0 FAILED）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261210001（设计器 open / 引擎 closed）
> 类型：requirement（新增 Dialog 布局枚举；不改按钮/事件/关闭语义）
> 关联：`design/Dialog_Design.md`、`design/CABI_Property_Design.md`
> 边界：本文档只做分析/设计，评审通过后才改源码。

## 1. 问题与现状

### 1.1 当前按钮布局

`Dialog::layoutContent()`（`src/Dialog.cpp:455-477`）当前固定：

```cpp
// Confirm on right, Cancel on left
float cx  = w - m_padding - btnW;
float cy  = h - m_padding - btnH;
m_btnConfirm->setRect({cx, cy, btnW, btnH});
m_btnCancel ->setRect({cx - m_buttonGap - btnW, cy, btnW, btnH});
```

默认视觉为「取消在左、确认在右」，符合 macOS / Android / OpenHarmony / GNOME；Windows / KDE 通常期望「确认在左、取消在右」。目前只能通过 `confirm-button.rect` / `cancel-button.rect` 逐个覆盖，无法只切换顺序。

### 1.2 现有显式 rect 逻辑存在缺陷

`ConfirmPopup::layoutContent()` 已会应用 `m_btnConfirmRect`，但 `Dialog::layoutContent()` 随后：

- 若取消按钮没有显式 rect：无条件把确认按钮重新放回右下，**覆盖显式 confirm rect**；
- 若取消按钮有显式 rect：把确认按钮设为 `m_btnConfirmRect`，未设置时可能是 `(0,0,0,0)`；
- 若 `confirm-visible=false` 导致 `m_btnConfirm == nullptr`，无条件 `m_btnConfirm->setRect(...)` 存在空指针风险；
- 运行期 `setConfirmButtonVisible(false)` 只改了 `m_showConfirmButton` 标志，已创建的确认按钮仍可能可见。

本 CR 除了新增 `button-order`，还必须把上述「显式 rect 优先 / 隐藏按钮」行为定义清楚，否则验收无法覆盖单侧显式 rect 与 `confirm-visible=false`。

### 1.3 文档现状

`design/Dialog_Design.md` §7 的默认布局仍写「确定在左，取消在右」，与当前代码「取消左、确认右」相反；本次一并校正。

## 2. 目标与非目标

**目标**

1. Dialog 新增 `button-order` 枚举：`cancel-confirm`（默认）/ `confirm-cancel`；
2. JSON / schema / C ABI / Binding 均可读写，保存/重开保留；
3. 仅两个按钮都未显式设置 rect 时，`button-order` 决定自动布局；
4. 显式 rect 优先；单侧显式时显式侧固定，另一侧按 order 自动放置且尽量避免与显式侧重叠；
5. `confirm-visible=false` 时 Dialog 不崩溃，剩余取消按钮位于合理槽位；
6. 默认旧工程像素/布局不变；
7. 按钮宽/高/gap、确认/取消事件、Enter/ESC、关闭语义不变。

**非目标**

- 不改变 `ConfirmPopup` 单确认按钮布局；`Popup` 无按钮；
- 不新增按钮宽度/高度属性，不改变 80px 默认宽；
- 不改变按钮的 `getPtr`、文字、颜色、字体、事件接口；
- 不引入按国家/语言自动切换顺序的策略（由宿主/设计器显式设置）；
- 不做按钮动态排序/重排子控件列表。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 新增 `button-order` 属性 + 槽位布局 | 只改 Dialog 布局；两个槽位由 order 映射 | **采用** |
| B. 通过交换子控件顺序改变绘制/命中 | 布局仍靠 rect，按钮绘制顺序不影响位置；无必要 | 不采用 |
| C. 只支持 JSON，不加属性 | 不满足 C ABI/Binding 可达 | 不采用 |
| D. 仅提供两个按钮的显式 rect 示例 | 用户仍需自己算坐标，不能只切换顺序 | 不采用 |
| E. 增加 `button-order` 并强制两侧同时显式/同时自动 | 单侧显式场景不可用，破坏现有自定义能力 | 不采用 |

## 4. 详细设计

### 4.1 属性与枚举

`include/PropertyNames.h`：

```cpp
PROP_CONSTEXPR const char* kButtonOrder                = "button-order";
PROP_CONSTEXPR const char* kButtonOrderCancelConfirm   = "cancel-confirm";
PROP_CONSTEXPR const char* kButtonOrderConfirmCancel   = "confirm-cancel";
```

`include/Dialog.h`：

```cpp
enum class DialogButtonOrder {
    CancelConfirm,   // 默认：取消左、确认右
    ConfirmCancel    // Windows/KDE：确认左、取消右
};
```

`Dialog` 私有成员：

```cpp
DialogButtonOrder m_buttonOrder = DialogButtonOrder::CancelConfirm;
```

公开接口：

```cpp
void setButtonOrder(DialogButtonOrder order);
DialogButtonOrder getButtonOrder() const;
```

`DialogBuilder` 增加 `setButtonOrder`。

属性分发（`Dialog::setEnumProperty` / `getEnumProperty`）：

```cpp
int Dialog::setEnumProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kButtonOrder) == 0) {
        if (_stricmp(value, PropertyNames::kButtonOrderCancelConfirm) == 0) {
            setButtonOrder(DialogButtonOrder::CancelConfirm); return 1;
        }
        if (_stricmp(value, PropertyNames::kButtonOrderConfirmCancel) == 0) {
            setButtonOrder(DialogButtonOrder::ConfirmCancel); return 1;
        }
        return 0;   // 未知值拒绝，保持原值
    }
    return ConfirmPopup::setEnumProperty(prop, value);
}
```

`setButtonOrder()` 在 `m_isCreated` 时调用 `layoutContent()`，运行期切换立即生效；未创建时只记录，`create/open` 时按新顺序布局。

### 4.2 布局槽位

设：

```text
w = Dialog 宽度, h = Dialog 高度
btnW = 80, btnH = m_buttonHeight
y = h - m_padding - btnH
rightX = w - m_padding - btnW
leftX  = rightX - m_buttonGap - btnW
```

自动布局只在**两个按钮都未显式设置有效 rect**时由 order 决定：

| `button-order` | 取消按钮 | 确认按钮 |
|---|---|---|
| `cancel-confirm`（默认） | `leftX` | `rightX` |
| `confirm-cancel` | `rightX` | `leftX` |

其余几何（y、宽、高、gap）不变；默认 `cancel-confirm` 与旧版完全一致。

### 4.3 显式 rect 优先级与单侧显式

「有效显式 rect」定义为 `width > 0 && height > 0`；`width/height == 0` 视为未设置。

规则：

1. **两侧都有效显式 rect**：两者都按显式 rect 放置，`button-order` 不参与；
2. **两侧都未显式**：按 §4.2 的 order 槽位自动放置；
3. **仅确认显式**：确认保持显式 rect；取消按 order 的自然槽位自动放置；
4. **仅取消显式**：取消保持显式 rect；确认按 order 的自然槽位自动放置；
5. **单侧显式槽位判定**（严格按顺序）：
   - 先检查自动按钮的**自然槽位**：若与显式 rect（按 `m_buttonGap` 扩边）不相交，使用自然槽位；
   - 否则检查**另一槽位**：若不相交，使用另一槽位；
   - 否则**两槽均冲突**：显式 rect 优先，自动按钮停留在**自然槽位**并允许与显式 rect 重叠；不把按钮移到弹窗外、不自动缩小按钮、不新增外扩规则。文档与 D3c 明确此场景允许重叠，由宿主调整 Dialog 尺寸或显式 rect；
6. 显式 rect 使用弹窗客户区坐标（与现有 `setConfirmButtonRect` 语义一致），不重新加 `padding`；
7. `confirm-visible=false` 时显式 confirm rect 不参与布局。

自然槽位定义：

- `cancel-confirm`：取消自然左、确认自然右；
- `confirm-cancel`：确认自然左、取消自然右。

示例（320×180，padding=10，gap=8，btnW=80，btnH=28）：

- 双自动默认：取消 `(142,142,80,28)`，确认 `(230,142,80,28)`；
- 仅显式确认 `(20,20,90,30)`：取消自然左 `(142,142,80,28)` 不与显式 rect 相交，保持；确认 `(20,20,90,30)`；
- **D3b 单槽冲突**：仅显式确认 `(100,142,90,30)`（x 范围 100..190），取消自然左 `(142,142,80,28)` 与之相交；右槽 `(230,142,80,28)` 不相交 → 取消放右槽；
- **D3c 双槽冲突**：仅显式确认 `(142,142,90,30)`（x 范围 142..232），取消自然左与右槽 `(230..310)` 都被覆盖 → 取消停留自然左 `(142,142,80,28)`，允许与显式确认重叠；文档/测试不宣称无重叠。

### 4.4 `confirm-visible=false`

Dialog 处理两种入口：

1. **创建前设置**（JSON `confirm-button.visible=false` / Builder）：`ConfirmPopup::create()` 不创建确认按钮，`m_btnConfirm == nullptr`；
2. **创建后运行期设置**（C ABI `SetBool("confirm-visible",0)`）：确认按钮已创建。

设计：

- `ConfirmPopup::setConfirmButtonVisible(bool)` 从 header 内联移到 `Dialog.cpp`（声明仍保留）：
  - 更新 `m_showConfirmButton`；
  - 已创建时：`false` → `m_btnConfirm->setVisible(false)`；`true` 且按钮为空 → `createConfirmButton()`（带重复创建守卫），已有则 `setVisible(true)`；
  - 调用 `layoutContent()`，由虚函数分发到 Dialog，重新布局；
  - 未创建时只记录标志，`create()` 按标志创建/不创建。
- `ConfirmPopup::layoutContent()` 只在 `m_btnConfirm && m_showConfirmButton` 时定位确认按钮。
- Dialog 布局中 `hasConfirm = (m_btnConfirm != nullptr) && m_showConfirmButton`；`hasConfirm == false` 时：
  - 取消按钮按显式 rect（如有）或**右下槽位**（`rightX`）放置；
  - 内容区保留按钮行高度，公式与可见时一致：`h - padding*2 - btnH - padding`（直接设置 `m_content` rect 为 `(padding, padding, w-2*padding, h-2*padding-btnH-padding)`），避免取消按钮覆盖内容；
  - `m_btnConfirm` 为空时不得解引用。
- `ConfirmPopup::createConfirmButton()` 增加 `if (m_btnConfirm) return;` 防重复；运行期从 false→true 可补建；多次 false→true→false 不产生重复按钮。

此设计不改变 `ConfirmPopup` 的默认单按钮位置（仍右下）；只让 `confirm-visible` 的 false 语义真正反映到按钮可见性。

### 4.5 JSON / Parser / Schema

JSON（顶层 Dialog）：

```json
{
  "type": "dialog",
  "id": "confirmDialog",
  "rect": { "x": 200, "y": 150, "w": 320, "h": 180 },
  "button-order": "confirm-cancel",
  "confirm-button": { "text": "OK" },
  "cancel-button": { "text": "Cancel" }
}
```

`LayoutParser::parseDialog()` 在按钮配置之前解析：

```cpp
if (j.contains(PropertyNames::kButtonOrder) && j[PropertyNames::kButtonOrder].is_string())
    dlg->setEnumProperty(PropertyNames::kButtonOrder,
                         j[PropertyNames::kButtonOrder].get<string>().c_str());
```

非法/缺失值保持默认 `cancel-confirm`。

`docs/schema/declarative-ui.schema.json` 的 `dialog.properties` 增加：

```json
"button-order": {
  "type": "string",
  "enum": ["cancel-confirm", "confirm-cancel"],
  "x-default": "cancel-confirm",
  "description": "CR20261210001：按钮顺序；仅两个按钮都未显式 rect 时生效"
}
```

`ConfirmPopup`/`Popup` schema 不增加该键；属性在 C ABI 层只由 Dialog 响应，ConfirmPopup 返回 0。

### 4.6 事件、几何与兼容性

- 按钮点击、Enter 确认、ESC/外部点击取消、`close` 结果均不变；
- `confirm-button.rect` / `cancel-button.rect` 仍使用原坐标语义；
- `button-height` / `button-gap` / `padding` 仍只影响布局；
- 默认 `cancel-confirm` 的按钮 rect、内容 rect、绘制顺序与旧版一致；
- 不改变 `ConfirmPopup` 单按钮位置和 `Popup` 无按钮行为；
- 不新增 C ABI 函数，使用通用 `SetEnum/GetEnum("button-order")`；
- Binding 使用通用 `Control::SetEnum/GetEnum`。

## 5. 测试计划

新增 `test/test_cr_dialog_button_order.cpp`（`auto=5`）：

| 编号 | 用例 | 断言 |
|---|---|---|
| D1 | 默认 order | 取消 rect `(142,142,80,28)`，确认 `(230,142,80,28)`；不重叠、间距 8 |
| D2 | `confirm-cancel` | 确认 `(142,142,80,28)`，取消 `(230,142,80,28)` |
| D3 | 仅显式确认 | 确认保持显式 rect；取消自动在左槽 |
| D3b | 仅显式确认，单槽冲突 | 显式确认 `(100,142,90,30)`；取消自然左冲突 → 自动到右槽 `(230,142,80,28)` |
| D3c | 仅显式确认，双槽冲突 | 显式确认 `(142,142,90,30)`；取消自然左/右槽均冲突 → 取消停留自然左，允许重叠；断言实际 rect 与文档一致 |
| D4 | 仅显式取消 | 取消保持显式 rect；确认自动在右槽 |
| D5 | 两侧显式 | order 不覆盖，两 rect 原样 |
| D6 | `confirm-visible=false`（创建前） | 无确认按钮；取消在右槽；内容 rect 精确为 `(10,10,300,122)`（320×180，padding10，btnH28）；不崩溃 |
| D7 | 运行期 `confirm-visible` 0→1→0 多次 | 隐藏/恢复确认按钮，取消位置随之调整；无重复按钮；内容 rect 每次恢复/收缩正确；无 z-order/焦点异常 |
| D8 | C ABI | `UICornerstone_SetEnum/GetEnum("button-order")` 一致；ConfirmPopup 设置返回 0 |
| D9 | Binding/JSON | `Control::SetEnum/GetEnum`、布局 `button-order` 解析/保存重开一致 |
| D10 | 非法值 | `SetEnum("button-order","xxx")==0`，保持原值 |
| D11 | 事件/几何 | order 切换不影响 confirm/cancel 回调、Enter/ESC、`button-gap/height` |
| D12 | 回归 | `test_dialog`、`test_layout`、全量回归不回归 |

测试夹具：

- 固定 Dialog `rect={0,0,320,180}`、`padding=10`、`button-gap=8`、`button-height=28`；
- 通过 `getConfirmButton()->getRect()` / `getCancelButton()->getRect()` 断言；
- 创建前/后两种 `confirm-visible` 路径分别覆盖；
- 三后端 SDL3/SFML/raylib 至少编译并运行 D1/D2/D5/D6（按钮布局不依赖绘制后端）。

## 6. 文档与截图计划

| 文件 | 更新 |
|---|---|
| `docs/controls/dialog.html` | 属性表新增 `button-order`；JSON/C++/C ABI 示例；明确默认 `cancel-confirm`、显式 rect 优先、单侧显式规则、`confirm-visible=false` 行为 |
| `docs/appendix/properties.html` | Dialog 属性表补 `button-order` |
| `docs/appendix/declarative-syntax.html` | Dialog 示例补 `button-order` 与说明 |
| `docs/schema/declarative-ui.schema.json` | Dialog `button-order` 枚举 |
| `design/Dialog_Design.md` | 修正 §7 默认布局「确定在左/取消在右」的旧描述；补按钮顺序/单侧显式/隐藏规则 |
| `design/API_Mapping_Table.md` | Dialog 行补 `setButtonOrder` → `button-order` SetEnum |
| `docs/assets/controls/layouts/dialog-button-order.json` / `dialog-button-order-default.json` | Windows/KDE 风格与默认顺序的示例布局 |
| `docs/assets/controls/dialog-button-order.png` / `dialog-button-order-default.png` | 由 `manual_shots` 实际渲染生成，分别展示 confirm-cancel 与 cancel-confirm |
| `README.md` | 控件能力/测试列表如涉及 Dialog 则补一行 |
| `design/guidelines/history.md` | 设计/实施状态记录 |

截图要求：同一 Dialog 尺寸/内容/按钮文字，只切换 `button-order`；实际引擎渲染，不使用手绘图。

## 7. 风险与待确认项

1. **单侧显式 rect（评审已确认）**：显式侧固定；自动侧优先自然槽位，冲突换另一槽；两槽均冲突时显式优先、自动侧停留自然槽并允许重叠，不向外移动/不缩小。
2. **运行期 `confirm-visible`（评审已确认）**：补齐隐藏/恢复/补建与重布局；未创建时只记录标志；内容区高度公式与可见时一致。
3. **极窄 Dialog（评审已确认）**：两个 80px 按钮 + gap 可能超宽；沿用现有溢出行为，不自动缩小按钮，文档明确由宿主调整 Dialog 尺寸或显式 rect；不作为本 CR 回归。
4. **按钮宽度**：沿用现有硬编码 80px，不新增 `button-width` 属性。
5. **旧文档错误**：`Dialog_Design.md` §7 原写「确定在左、取消在右」，实施时一并纠正，不改变代码默认。
6. **自动顺序与宿主习惯**：`button-order` 由设计器/宿主显式配置，不按 OS 自动推断；默认保持旧工程外观。

## 8. 验收映射

| CR 验收项 | 设计/测试 |
|---|---|
| 两种 order 左右正确、不重叠、gap 正确 | D1/D2 |
| 默认/旧工程保持取消左、确认右 | D1 + 默认像素/rect |
| 显式 rect 时 order 不覆盖 | D3/D3b/D4/D5 |
| `confirm-visible=false` 剩余按钮合理 | D6/D7 |
| C ABI/Binding SetEnum/GetEnum 一致、保存重开 | D8/D9 |
| 设计器属性面板/导出/预览/文档同步 | §6 + 设计器复验 |
| Windows/KDE 示例截图与矩形断言 | §6 + D1/D2 |

## 9. 修订记录

- 2026-12-10 v1：初稿，待评审。
- 2026-12-10 v2：评审通过（附实施注意）。修正 D3b 单槽冲突示例为 `(100,142,90,30)`；新增 D3c 双槽冲突并明确“显式优先、自动侧停留自然槽、允许重叠”；补运行期 `confirm-visible` false→true→false 与内容区精确公式；极窄 Dialog 明确沿用溢出行为。评审意见：`Temp/CR20261210001_Dialog_ButtonOrder_Design_评审意见.md`。
- 2026-12-10 v3（检视回归修复）：设计器检视发现 ColorPicker `removeAllControls()+recreateButtons()` 后确认按钮丢失。`Dialog::recreateButtons()` 改为先 detach/reset 旧按钮再创建；新增 D12/D12b 回归；专项 78/78，全量 100 OK；重新交付 DLL。

## 10. 实施验证（2026-12-10）

- 实施：`DialogButtonOrder`（`cancel-confirm` 默认 / `confirm-cancel`）、`button-order` 属性/C ABI/Binding/JSON/schema；`Dialog::layoutContent` 槽位/显式 rect/单侧冲突/双槽冲突规则；`ConfirmPopup::setConfirmButtonVisible` 运行期隐藏/恢复/补建；`confirm-visible=false` 内容区公式 `h - padding*2 - btnH - padding`。
- **设计器检视回归修复**：`Dialog::recreateButtons()` 先 `removeControl` 并 `reset` 旧 confirm/cancel 指针，再创建；保留 `setConfirmButtonVisible(true)` 幂等。修复 ColorPicker `removeAllControls()+recreateButtons()` 后确认按钮丢失问题。
- 专项：`test_cr_dialog_button_order` **78/78**（D1~D12b，含 D12 removeAllControls/recreate、D12b ColorPicker 首次打开内部 Dialog 两个按钮）。
- 回归：全量 **100 OK / 0 FAILED**；`test_colorpicker` / `test_dialog` rc=0；SFML/raylib 同专项 **78/78**。
- Schema strict：新布局（去 `_visible` 元数据）**PASS**；用户手册/`Dialog_Design.md`/API 映射/README 与两张实际渲染截图已同步。
- 交付：release + subModules 已同步；检视回归修复后 DLL SHA256 `834db239d161ae653c5def4b3894f5e238eb8741457126bb151716343b1e90c9`；镜像「引擎」closed。
