# CR20261130001 设计：ColorPicker 当前颜色属性读回通道

> 状态：**v3 定稿：复核通过并实施（2026-11-30）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261130001（设计器 open / 引擎 open）
> 类型：requirement（属性读回缺口）
> 关联：CR20261126001（通用属性/`GetPtr` 语义）、ColorPicker 既有属性（`color` / `color-expression` / `closed-*`）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

ColorPicker 支持写 colors（`SetString("color", hex)` 与 JSON `color`），但**读取通道缺失**：

| 通道 | 现状 | 源码 |
|---|---|---|
| `setStringProperty("color")` | 1（成功；非法值静默忽略） | `src/ColorPicker.cpp:807` |
| `setColorProperty("color")` | 未单独处理（`Panel` 兜底 → 0） | `src/ColorPicker.cpp:746-754` |
| `getColorProperty("color")` | 未实现（`Panel` 兜底 → 0） | `src/ColorPicker.cpp:813-817` |
| `getStringProperty("color")` | 未实现（`Panel` 兜底 → 0） | `src/ColorPicker.cpp:855-858` |
| C ABI / Binding 专用读取 | 无 | — |

后果：宿主（设计器主题管理器）只能通过 `color-changed` 事件缓存当前色；初始/程序化设置后无法读回，序列化/预览易出现“设置不生效/颜色丢失”。

补充事实（已核实）：

- `setColor(SColor)`（`:526`）只更新 `m_color` + `syncUIFromColor()`，**不触发** `color-changed`；事件仅在 `onOK()`（用户确认取色）路径发出（`:717-724`），满足“程序化设置不触发事件”的既有语义；
- `SColor::fromHex`（`include/SColor.h:45-67`）接受 1..8 位 hex（可带 `#`），6 位补 alpha=255，>8 位截断；`toHex(true)`（`:79-93`）输出大写 `#RRGGBBAA`；
- JSON `color` 已解析（`src/LayoutParser.cpp:1897`），schema `color-picker.color` 已存在（`:583` 附近）；
- 表达式模式下 `m_color` 仍是当前解析色，`color-expression` 是独立属性（`P0-110`）。

## 2. 目标与非目标

**目标**

1. `getColorProperty("color")` 返回当前颜色 `m_color`；
2. `getStringProperty("color")` 返回 `m_color.toHex(true)`（`#RRGGBBAA`），与 `SetString("color")` 对称；
3. `setColorProperty("color", c)` 支持颜色通道写入（与 SetString 等价，程序化、不触发 `color-changed`）；
4. `SetString("color", hex)` 按 `SColor::fromHex` 语义接受 **1..8 位**（`#` 可省；不足 6 位左侧补零、>8 位截断；推荐 6/8 位），6 位归一补 `FF`，alpha 保留；写后 `GetString` 输出规范化 8 位；`GetColor` 与写入一致；
5. **程序化设置不触发 `color-changed`**（保持现有 `setColor` 语义，仅用户确认 `onOK` 触发）；
6. 不新增 C ABI/Binding 专用函数（复用通用 `GetColor/GetString/SetColor/SetString`）；
7. JSON/schema 无需新增键（`color` 已存在），仅手册补充读回说明；
8. 三后端行为一致。

**非目标**

- 不读取/暴露“已提交”颜色与表达式文本之外的中间编辑态（`color-expression` 已有独立通道）；
- 不改变对话框/滑块的交互与事件时机；
- 不新增 `color-alpha` 等拆散键；
- 不改变 `closed-text-color` 等既有属性。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 通用属性读回（`getColorProperty` + `getStringProperty`） | 与现有写入对称；C ABI/Binding 零新增；宿主可直接 `GetColor/GetString` | **采用**（CR 推荐 1/2） |
| B. 仅字符串通道 | 只补 `getStringProperty` | 不完整：颜色型宿主/Binding 需解析 hex |
| C. 专用 C ABI（`ColorPickerGetColor`） | 显式 API | ABI 膨胀、与通用属性体系重复；CR 明确优先复用 |
| D. 返回已提交颜色 | 读 `m_committedColor` | 初始/程序化设置后未提交时读回旧值，违背“当前颜色” |

**决策：A + 同时补 `setColorProperty("color")`（写入对称）。**

## 4. 详细设计

### 4.1 属性实现（`src/ColorPicker.cpp`）

```cpp
int ColorPicker::setColorProperty(const char* prop, SColor color) {
    if (strcmp(prop, PropertyNames::kColor) == 0) { setColor(color); return 1; }  // 程序化写，不发事件
    ...
}

int ColorPicker::getColorProperty(const char* prop, SColor& out) {
    if (strcmp(prop, PropertyNames::kColor) == 0) { out = m_color; return 1; }
    ...
}

int ColorPicker::getStringProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kColor) == 0) {
        static thread_local std::string s;
        s = m_color.toHex(true);   // 大写 "#RRGGBBAA"
        out = s.c_str();
        return 1;
    }
    ...
}

int ColorPicker::setStringProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kColor) == 0) {
        SColor c;
        if (!value || !SColor::fromHex(value, c)) return 0;   // 非法：失败且不改状态
        setColor(c);
        return 1;
    }
    ...
}
```

说明：

- 读回的是**当前颜色** `m_color`（对话框内拖动滑块也会更新；用户确认后以 `color-changed` 为“已提交”信号）；
- `SetString` 按 `fromHex` 现状接受 **1..8 位**：不足 6 位左侧补零、>8 位截断；6 位补 alpha=255；8 位保留 alpha；`#` 可省；文档/手册统一该口径（不额外收紧实现）；
- 归一化输出统一大写 8 位（`#RRGGBBAA`），宿主可稳定 round-trip；
- 非法 hex（空/非 hex 字符/无法解析）→ 返回 0 且不修改状态（**行为变化**：原实现静默返回 1，见 §5 风险）；
- 表达式模式：`color` 始终返回 `m_color`；`color-expression` 仍由既有 string 通道返回表达式文本；两者不互相覆盖；
- 事件：`setColor`/`setStringProperty`/`setColorProperty` 均不触发 `color-changed`；仅用户确认 `onOK` 维持现状。

### 4.2 C ABI / Binding 示例（无新增 API）

```c
/* C ABI：颜色通道 */
UIColor c;
UICornerstone_GetColor(inst, cp, "color", &c.r, &c.g, &c.b, &c.a);

/* C ABI：字符串通道（8 位大写 hex） */
char hex[16]; int len = 0;
UICornerstone_GetString(inst, cp, "color", hex, sizeof(hex), &len);
```

```cpp
// C++ Binding
UIColor c = cp.GetColor("color");
std::string hex = cp.GetString("color");
cp.SetString("color", "#11223380");   // 程序化写，不发 color-changed
```

- Binding 侧无需新方法；现有 `GetColor/GetString/SetColor/SetString` 自动生效；
- Release 头文件无新增符号（`check_release_headers.py` 不受影响）。

### 4.3 JSON / Schema / 主题

- JSON `color`（初始色）已支持，无需改动；
- schema `$defs/color-picker.color` 已存在；可在 description 补“读回为 #RRGGBBAA”（文档级，不改变校验）；
- 主题不涉及 ColorPicker 当前色（保持现有主题键行为）。

### 4.4 手册更新

- `docs/appendix/properties.html`：ColorPicker 行补充 `color` 读写/规范输出；
- `docs/appendix/capi.html`：示例“读取 ColorPicker 当前色”（GetColor/GetString）；
- `docs/appendix/binding.html`：对应 Binding 示例；
- `docs/controls/colorpicker.html`：属性表中 `color` 标注“可读回，程序化写不发事件”。

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 非法 hex 返回值变更（1→0） | **评审已确认接受**：布局解析不使用该返回值；主题不写 ColorPicker `color`；宿主 `SetString` 得到 0 视为“无变化”，手册注明“非法值返回 0 且不修改颜色”。 |
| 读回“当前”而非“已提交” | 文档明确：`color` = 当前显示色；`color-changed` 才是已提交信号；宿主需要已提交值应继续缓存事件 |
| alpha 丢失 | 统一 8 位输出；6 位输入补 FF；T2/T3 覆盖 |
| 表达式模式混淆 | `color` 与 `color-expression` 独立；T6 覆盖 |
| 宿主把 `color` 当主题色键 | ColorPicker 的 `color` 是控件属性，非主题组颜色；文档说明 |

## 6. 测试计划

新增 `test/test_cr_colorpicker_readback.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 创建 ColorPicker（默认色） | GetColor 返回初始值；GetString = `#RRGGBBAA` |
| T2 | SetString 6 位 `"#112233"` | GetColor=(11,22,33,255)；GetString=`"#112233FF"` |
| T3 | SetString 8 位 `"#11223380"` | alpha=0x80 保留；读回一致 |
| T4 | 程序化 SetColor/SetString | 不触发 `color-changed`（计数器为 0） |
| T5 | 非法值 `"#XYZ"` / `""` | 返回 0；颜色不变 |
| T6 | 表达式模式（`color-expression` 设置 + color） | `color` 返回 m_color；表达式通道不受影响 |
| T7 | C ABI + Binding | `GetColor("color")` / `GetString("color")` 与引擎一致 |
| T8 | JSON `color` 初始值 + 读回；三后端 + 回归 | 初始色正确；`run_regression.sh` 无 FAILED |
| T9 | C ABI `GetString` 缓冲不足（cap=4） | 输出截断且 NUL 结尾；`outLen` 返回完整长度；返回值 1（与其它属性一致） |
| T10 | Binding 探针读回 | `GetColor("color")` / `GetString("color")` 与引擎一致；`SetString` 后读回一致 |
| T11 | 表达式模式读回 | `color` 返回 `m_color`；`color-expression` 返回表达式；两者互不影响 |

## 7. 交付计划

1. 源码：`src/ColorPicker.cpp` 四个属性分支；
2. 测试：新增上述测试（C ABI；Binding 经 `test_release_binding_probe` 或独立探针）；
3. 文档：properties/capi/binding/colorpicker + schema description（可选）；
4. 验证：`validate_layout --strict`、全量回归、Release 头文件检查；
5. 发布：make_release + subModules 同步；清单「引擎」置 closed。

## 8. 评审关注点

1. 读回语义：`color` 返回**当前** `m_color`（含未确认编辑）是否接受？还是必须返回已提交 `m_committedColor`？
2. 非法 hex：**评审已确认返回 0**（见 §5）；短 hex 口径已统一为 1..8 位。
3. 是否同时支持 `setColorProperty("color")`（推荐，补对称；C ABI `SetColor` 可用）？
4. 输出格式固定大写 8 位 `#RRGGBBAA` 是否接受（与 `closed` 标签一致）？
5. 是否需要额外只读属性 `color-committed`（本设计不提供，后续可加）？

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-30 | 初版：确认写通道已有、读通道缺失；采用通用属性读回（GetColor/GetString）+ SetColor 对称；6/8 位归一、alpha 保留、程序化不发事件；测试 T1~T8；待评审 |
| v2 | 2026-11-30 | 回应评审：短 hex 口径统一为 1..8 位（补零/截断）；非法值返回 0 已确认并写入手册说明；`color`=当前显示色口径；补 T9（C ABI 缓冲不足）/T10（Binding）/T11（表达式）；待复核 |
| v3 | 2026-11-30 | 实施：getColorProperty/getStringProperty/setColorProperty("color") + SetString 非法返回 0；手册更新；测试 17/17（含 JSON/缓冲/表达式） |
