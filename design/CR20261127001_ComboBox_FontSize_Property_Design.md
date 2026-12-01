# CR20261127001 设计：ComboBox 通用 font-size 运行期属性失效修复

> 状态：**v2 已实施并交付（2026-11-27）· 引擎 closed；等待设计器纳入字体断言**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261127001（设计器 open / 引擎 closed）
> 类型：bug（运行期属性通道）
> 评审：`CornerstoneDesigner/Temp/CR20261127001_CR20261127002_设计评审意见_2026-11-27.md`
> 设计器侧依据：`CanvasPane.cpp` 槽配置窗统一 18 号字体；`CreateComboBox` + `SetInt("font-size", 18)` 后 `GetInt` 返回 0，闭合文本保持默认 16
> 边界：本文档只做引擎设计；**评审通过后方可实施**（CR 协作规则）

## 1. 问题与根因

### 1.1 现象

- 设计器槽配置窗要求 ComboBox 与其它控件统一 18 号字。
- 对 C ABI 创建的 ComboBox 调用：
  ```c
  UICornerstone_SetInt(inst, combo, "font-size", 18);
  UICornerstone_GetInt(inst, combo, "font-size", &v);   // v == 0（错误）
  ```
- 闭合文本仍为默认 16；JSON `font-size` 路径正常。

### 1.2 根因（源码证据）

| 项 | 现状 | 依据 |
|---|---|---|
| 继承关系 | `ComboBox : EditBox` | `include/ComboBox.h:24` |
| ComboBox int 通道 | 只处理 `max-visible-items` / `selected-index`，其余直接 `ControlImpl::setIntProperty/getIntProperty`，**跳过 EditBox** | `src/ComboBox.cpp:961-965`、`:1019-1023` |
| EditBox int 通道 | `EditBox::setIntProperty` 处理 `kFontSize`；`getIntProperty` 读 `m_fontSize` | `src/EditBox.cpp:786-790`、`:820-824` |
| ComboBox float 通道 | 只处理 `arrow-width` / `item-height`，其余直接 `ControlImpl`，**跳过 EditBox** | `src/ComboBox.cpp:967-971`、`:1025-1029` |
| EditBox float 通道 | 未重写 `setFloatProperty/getFloatProperty`，`font-size` 无 Float 别名 | `include/EditBox.h`（无 Float override） |
| 字体落地 | `EditBox::setFontSize(int)` 更新 `m_fontSize`、重载字体、`updateTextOffset()`；ComboBox 下拉项读取 `m_owner->getItemFontSize()/getItemFont()` | `src/EditBox.cpp:707-715`、`src/ComboBox.cpp:872` |
| JSON 路径 | `parseComboBox` 直接调用 `combo->setFontSize(...)`，因此 JSON 正常 | `src/LayoutParser.cpp:1481`、`:1533-1538` |
| 主题 direct rule | 记录/应用数值属性最终走 `setIntProperty`（部分路径 `setFloatProperty`），同样被 ComboBox 截断 | `design/ThemeStyle...`；`ThemeStyle.cpp:745` |

**结论**：ComboBox 覆盖属性通道时没有回退到直接父类 `EditBox`，而是跳到了 `ControlImpl`；同时 `EditBox` 本身没有 `font-size` 的 Float 别名。两者共同导致 int/float 两个通用属性通道均失效。

## 2. 目标与非目标

### 2.1 目标

1. `UICornerstone_SetInt(combo, "font-size", 18)` → `GetInt` 返回 18。
2. `UICornerstone_SetFloat(combo, "font-size", 18.0f)` → `GetFloat/GetInt` 返回 18。
3. 设置后闭合文本与下拉项均使用新字号（`m_fontSize`/`m_font` 更新；下拉项读取同一字段）。
4. JSON `font-size`、LayoutParser `combo->setFontSize()`、主题 direct rule 与 C ABI 行为一致。
5. 不新增专用 C ABI/Binding；继续使用通用 `SetInt/GetInt/SetFloat/GetFloat`。

### 2.2 非目标

- 不改变 ComboBox 的 `arrow-width`/`item-height`/`max-visible-items`/`selected-index` 语义。
- 不改变字体名/字体文件/字体样式通道（`font`/`font-file`/`font-resource`）。
- 不改变 JSON/schema；`font-size` 已存在。
- 不调整下拉项行高 `item-height`（字号变化由绘制使用新字体，不自动改行高；如设计器需要行高联动另议）。

## 0. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-27 | 初版：ComboBox int/float 回退 EditBox；EditBox 补 font-size Float 别名 |
| v2 | 2026-11-27 | 按设计器评审修订：Float 范围守卫（INT_MIN..INT_MAX）；bool/string 通道同批回退 EditBox（read-only/font 回归）；补交叉读回/字体 pending/主题测试 |

## 3. 方案比较

| 方案 | 做法 | 优点 | 问题 | 结论 |
|---|---|---|---|---|
| A | ComboBox 本地处理 `kFontSize`（int/float） | 改动最小、只影响 ComboBox | 与 EditBox 行为重复；EditBox/主题 Float 通道仍不一致；后续新增属性仍可能漏 | 不采用 |
| B | ComboBox 未命中自有键时回退 `EditBox` 的 int/float/bool/string 通道；EditBox 补 `font-size` Float 别名 | 复用父类，修复根因；ComboBox/EditBox/主题属性链一致 | 需同时改 ComboBox 多处 + EditBox 两处 | **采用** |
| C | 在 `ControlImpl` 统一把 `font-size` Float 转 Int | 一次覆盖所有控件 | 全局行为变化，影响非 EditBox 控件；`font-size` 类型语义模糊 | 不采用 |

**决策**：B。ComboBox 的“未命中则回退父类”是 OO 属性链的正确语义；EditBox 补 Float 别名，使通用数值通道与 int 通道对称。

## 4. 详细设计

### 4.1 ComboBox 属性链修正

`src/ComboBox.cpp`：

```cpp
int ComboBox::setIntProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kMaxVisibleItems) == 0) { setMaxVisibleItems(value); return 1; }
    if (strcmp(prop, PropertyNames::kSelectedIndex) == 0)   { setSelectedIndex(value);   return 1; }
    return EditBox::setIntProperty(prop, value);   // 不再直落 ControlImpl
}

int ComboBox::getIntProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kMaxVisibleItems) == 0) { out = m_maxVisibleItems; return 1; }
    if (strcmp(prop, PropertyNames::kSelectedIndex) == 0)   { out = m_selectedIndex;   return 1; }
    return EditBox::getIntProperty(prop, out);
}

int ComboBox::setFloatProperty(const char* prop, float value) {
    if (strcmp(prop, PropertyNames::kArrowWidth) == 0) { setArrowWidth(value); return 1; }
    if (strcmp(prop, PropertyNames::kItemHeight) == 0) { setItemHeight(value); return 1; }
    return EditBox::setFloatProperty(prop, value);
}

int ComboBox::getFloatProperty(const char* prop, float& out) {
    if (strcmp(prop, PropertyNames::kArrowWidth) == 0) { out = m_arrowWidth; return 1; }
    if (strcmp(prop, PropertyNames::kItemHeight) == 0) { out = m_itemHeight; return 1; }
    return EditBox::getFloatProperty(prop, out);
}

// v2：bool/string 同批回退，避免 read-only/password-mode/font 等 EditBox 属性绕过
int ComboBox::setBoolProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kCycleEnabled) == 0) { setCycleEnabled(value != 0); return 1; }
    if (strcmp(prop, PropertyNames::kEditable) == 0)     { setEditable(value != 0); return 1; }
    return EditBox::setBoolProperty(prop, value);
}
int ComboBox::getBoolProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kCycleEnabled) == 0) { out = m_cycleEnabled ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kEditable) == 0)     { out = m_editable ? 1 : 0; return 1; }
    return EditBox::getBoolProperty(prop, out);
}
int ComboBox::setStringProperty(const char* prop, const char* value) {
    // 保留现有 items / text-content / placeholder 分支（代码不变）
    // 未命中回退 EditBox（不再直落 ControlImpl）
    return EditBox::setStringProperty(prop, value);
}
int ComboBox::getStringProperty(const char* prop, const char*& out) {
    // 保留现有 selected-label / selected-value / text-content / placeholder 分支
    return EditBox::getStringProperty(prop, out);
}
```

> 实际实现保留 ComboBox 既有 `items`/`text-content`/`placeholder`/`selected-*` 分支不变，只把末尾 `ControlImpl` 改为 `EditBox`。

### 4.2 EditBox Float 别名

`include/EditBox.h` 增加 override；`src/EditBox.cpp`：

```cpp
int EditBox::setFloatProperty(const char* prop, float value) {
    if (strcmp(prop, PropertyNames::kFontSize) == 0) {
        // v2 范围守卫：先转 double 再校验 INT 范围，避免超大有限值 lround 溢出
        const double d = static_cast<double>(value);
        if (!std::isfinite(d) || d < static_cast<double>(INT_MIN) || d > static_cast<double>(INT_MAX))
            return 0;
        setFontSize(static_cast<int>(std::lround(d)));   // 字号为整数，浮点通道取最近整数
        return 1;
    }
    return ControlImpl::setFloatProperty(prop, value);
}

int EditBox::getFloatProperty(const char* prop, float& out) {
    if (strcmp(prop, PropertyNames::kFontSize) == 0) { out = static_cast<float>(m_fontSize); return 1; }
    return ControlImpl::getFloatProperty(prop, out);
}
```

- 需要 `<cmath>`（`std::isfinite/std::lround`）与 `<climits>`/`<limits>`（INT_MIN/INT_MAX）。
- 非有限值返回 0，不修改字号；有限值按最近整数落地，与 int 通道读回一致。
- 0/负数字号保持既有 `setFontSize` 行为，不在本 CR 新增校验（避免改变 EditBox 现有语义）。
- ComboBox 继承该实现，无需自己处理 `kFontSize`。

### 4.3 字体落地与下拉项

- `EditBox::setFontSize` 已更新 `m_fontSize`、重载 `m_font`、`updateTextOffset()`；ComboBox 闭合文本绘制走 EditBox 路径。
- 下拉项绘制读取 `m_owner->getItemFont()` / `getItemFontSize()`（`ComboBox.cpp:872`），因此同一 `m_fontSize` 自动生效。
- `item-height` 不随字号自动改变；若字号大于行高，按现有裁剪/布局行为处理，不在本 CR 调整。

### 4.4 属性记录与主题

- `UICornerstone_SetInt/SetFloat` 在属性返回 1 后记录 theme explicit number；修复后 ComboBox 返回 1，主题 direct rule 可正确回放。
- `ThemeStyle.cpp:745` 使用 `getFloatProperty("font-size")` 读回；EditBox Float 别名保证能读。
- JSON/LayoutParser 现有 `combo->setFontSize` 不变；schema 不改。

## 5. 兼容性与影响

| 项 | 影响 |
|---|---|
| ComboBox int/float/bool/string 属性 | 未命中自有键时改为回退 EditBox；原有自有键顺序不变；read-only/password-mode 等属性恢复 |
| EditBox | 新增 font-size Float 别名（含 INT 范围守卫）；int 通道不变 |
| 其它控件 | 无变化 |
| C ABI/Binding | 无新增；`SetInt/GetInt/SetFloat/GetFloat` 即入口 |
| JSON/schema | 无变化 |
| 主题 | direct rule 记录的数值可正确应用/读回 |
| ABI | `EditBox`/`ComboBox` 新增虚 override，虚表变化；DLL/Binding 需同批重编译（项目既有约定） |

## 6. 测试计划

扩展 `test/test_combobox.cpp`（或新增专用测试段；三后端）：

| # | 用例 | 断言 |
|---|---|---|
| T1 | C ABI 创建 ComboBox，`SetInt("font-size",18)` | 返回 1；`GetInt`=18；`GetItemFontSize()`=18 |
| T2 | `GetFloat("font-size")` | 返回 18.0 |
| T3 | `SetFloat("font-size",20.4f)` | 返回 1；`GetInt`=20；`GetFloat`=20.0（lround） |
| T4 | 非法 Float：NaN / +Inf / -Inf | 返回 0；字号保持旧值 |
| T5 | JSON `font-size:18` 与 C ABI `SetInt` 对比 | 两者 `GetInt`/`GetItemFontSize` 一致 |
| T6 | 打开下拉列表 | 列表项使用新字号（`getItemFontSize`/字体指针；必要时截图人工确认） |
| T7 | 主题 direct rule `font-size` | 应用后 `GetFloat` 读回正确（沿用主题测试路径） |
| T8 | 回归 | `test_combobox`、`test_editbox`、主题/槽配置相关测试全通过 |
| T9 | 交叉读回 | `SetInt(18)` → `GetFloat`=18.0；`SetFloat(20.4)` → `GetInt`=20 |
| T10 | 字体 pending | 设置字号后先泵一帧，再检查 `getItemFont()`/`getItemFontSize()` |
| T11 | bool/string 回退 | `SetBool("read-only",1)` 读回 1；`font` 相关回读/渲染回归 |
| T12 | 主题 direct rule | 写入/回读 `font-size` 一致 |

- 三后端 `auto=5`；SDL3 全量回归（历史失败已清零）无新增。
- `validate_layout --strict`：schema 不改，仍 PASS。

## 7. 文档与交付

| 文件 | 更新 |
|---|---|
| `docs/controls/combobox.html` | 属性表补 `font-size`（Int 主类型；Float 四舍五入到整数；`item-height` 不联动）；C ABI 示例 |
| `docs/appendix/properties.html` | ComboBox 表补 `font-size` 行 |
| `docs/appendix/capi.html` / `binding.html` | 通用 `SetInt/SetFloat("font-size")` 说明（无新函数） |
| `design/API_Mapping_Table.md` | CR20261127001 行：复用通用属性，无新增 ABI |
| `README.md` | 新测试/回归条目 |
| `design/guidelines/history.md` | 实施记录 |

- 无新增专用 API/Binding；无需新截图（字号效果可在现有 ComboBox 示例中体现）。

## 8. 实施清单（评审通过后）

1. `include/EditBox.h`：新增 `setFloatProperty/getFloatProperty` override。
2. `src/EditBox.cpp`：实现 font-size Float 别名（finite + lround）。
3. `src/ComboBox.cpp`：四处 fallback 改为 `EditBox::...`。
4. 扩展测试；三后端验证。
5. 文档/API 映射/README/history。
6. Release 构建/同步；引擎项 closed，等待设计器纳入字体断言。

预估改动：~40 行引擎 + ~120 行测试/文档；无 schema 变更。

## 9. 风险与评审点

| 编号 | 问题 | 建议 |
|---|---|---|
| Q1 | Float 字号取整方式 | 建议 `std::lround`（18.4→18、18.5→19），与 int 读回一致；如设计器要求截断请评审确认 |
| Q2 | 非有限值 | 返回 0、保持旧值；不静默 clamp |
| Q3 | 0/负数字号 | 保持既有 `setFontSize` 行为，不新增校验；如需限制另立 CR |
| Q4 | 是否只改 ComboBox | 已采纳方案 B：EditBox Float 别名 + bool/string 同批回退 |
| Q5 | 下拉行高 | 不随字号联动；`item-height` 继续独立配置 |
| Q7 | Float 范围 | 超 INT_MIN/INT_MAX 返回 0；不 clamp；0/负数沿用 setFontSize |
| Q6 | 主题 direct rule | 修复后应自动生效；若主题记录只走 int 通道，Float 别名作为补充读回 |

## 10. CR 状态

- 设计器：open（等待引擎修复后纳入字体断言）
- 引擎：closed（**v2 已实施并交付，2026-11-27**）
- 评审通过后按 §8 实施；未通过按意见修订再提交。

## 11. 实施记录（2026-11-27）

- 实现：`EditBox` 新增 `font-size` Float 别名（`INT_MIN..INT_MAX` 范围守卫 + `lround`）；`ComboBox` int/float/bool/string 未命中自有键时回退 `EditBox`。
- 测试：`test_cr_combobox_fontsize` 三后端 **20/20**；覆盖 int/float 交叉读回、字体 pending、NaN/Inf/1e20、JSON 对照、read-only 回退。
- 既有回归：SDL3 全量通过；`test_combobox`/`test_combobox_cabi` 通过。
- 文档：combobox/properties/capi/binding/API 映射/README/history。
- 交付：Release DLL SHA256 `bbcaf2ce0b683f0dfa7747d69feef6f1ddfe046464ddabfe9e4c9e0ac7c9ebd4`；已同步 `subModules/UICornerstone`。
