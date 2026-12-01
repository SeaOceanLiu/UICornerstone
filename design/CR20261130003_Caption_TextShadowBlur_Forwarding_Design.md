# CR20261130003 设计：Button/CheckBox 等复合控件 text-shadow-blur 未转发内部 caption

> 状态：**v5 定稿：复核通过并实施（2026-12-01）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261130003（设计器 open / 引擎 open）
> 类型：requirement（主题/属性转发缺口）
> 关联：CR20261112001（Label 字形柔光 text-shadow-blur）、P0-26/P0-39（内部 caption/valueLabel 阴影转发）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

`Button`/`CheckBox` 等复合控件把主题 `shadow`（bool）、`text-shadow`（颜色）、`shadow-offset-x/y` 转发到内部 caption/valueLabel，但 **`text-shadow-blur` 未转发**：

| 控件 | shadow/offset 转发 | blur 转发 | 证据 |
|---|---|---|---|
| Button | ✓（`m_enableTextShadow`/`m_shadowOffset`） | ✗ | `src/Button.cpp:455-481` 无 kTextShadowBlur |
| CheckBox | ✓（`m_shadowOffset`） | 部分：有 `m_captionShadowBlur`/`setCaptionTextShadowBlur`，但 `setFloatProperty` 未接 `kTextShadowBlur` | `src/CheckBox.cpp:800-814/846-848` |
| ProgressBar | ✓（`m_textLabel` 懒建转发） | ✗ | `src/ProgressBar.cpp:337-355` |
| Slider | ✓（valueLabel 转发/独立存储） | ✗ | `src/Slider.cpp:869-895` |
| ColorPicker | ✓（closedLabel 转发） | ✗ | `src/ColorPicker.cpp:764-790` |

因此：

- 主题 `.button { shadow:true, text-shadow:#00000080, shadow-offset-x:1, shadow-offset-y:1, text-shadow-blur:2 }` 中 blur 落到宿主基类（`ControlImpl::setFloatProperty` 不处理该键）→ caption 柔光仍 0；
- JSON `applyShadowDecl`（`src/LayoutParser.cpp:3477-3483`）已把顶层 `text-shadow-blur` / `shadow.blur` 发给宿主 `setFloatProperty`，同样被宿主吞掉；
- 属性面板经 `caption-label` 子对象可直接设置（Label 本身支持），但无法主题统一配置。

## 2. 目标与非目标

**目标**

1. Button/CheckBox/ProgressBar/Slider/ColorPicker 的 `setFloatProperty("text-shadow-blur")` 转发到各自内部 Label，并在宿主字段保存（Label 懒建/重建后恢复）；
2. `getFloatProperty("text-shadow-blur")` 读回一致（Label 未创建时也返回宿主值）；
3. 主题规则与 JSON（顶层 `text-shadow-blur` 或 `shadow.blur`）均可生效；
4. 默认 0，不改变既有硬阴影（`shadow:true` + 颜色/偏移）行为；
5. 不新增 ABI/JSON 键/schema 变更；三后端一致。

**非目标**

- 不新增 `text-shadow-spread`；
- 不改变 Label 柔光渲染算法（CR20261112001）；
- 不覆盖无内部 Label 的控件（ComboBox/NumericUpDown 经 EditBox；WinFrame 标题栏不属主题文字阴影范围）；
- 不改变 `caption-label` 直控 Label 的既有路径（仍优先于宿主转发，符合“内嵌显式 wins”）。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 每个复合控件补 blur 字段 + set/get 转发 + 创建时恢复 | 与既有 offset 转发模式一致；改动局部 | **采用** |
| B. 在 ControlImpl 基类统一转发到“内部 caption”虚函数 | 需新增虚接口，影响面大 | 不采用 |
| C. 主题/JSON 侧特判这些控件，直接找 Label | 绕过属性系统，违背统一通道 | 不采用 |

## 4. 详细设计

### 4.1 通用模式

每个控件新增宿主字段（默认 0）并转发：

```cpp
int Xxx::setFloatProperty(const char* prop, float value) {
    if (strcmp(prop, PropertyNames::kTextShadowBlur) == 0) {
        m_textShadowBlur = value;                 // 宿主存储（懒建/重建恢复）
        if (m_caption) m_caption->setFloatProperty(PropertyNames::kTextShadowBlur, value);
        return 1;
    }
    ...
}
int Xxx::getFloatProperty(const char* prop, float& out) {
    if (strcmp(prop, PropertyNames::kTextShadowBlur) == 0) { out = m_textShadowBlur; return 1; }
    ...
}
```

内部 Label 创建/重建后补应用：

```cpp
if (m_textShadowBlur > 0.0f)
    m_caption->setFloatProperty(PropertyNames::kTextShadowBlur, m_textShadowBlur);
```

### 4.2 各控件落点

| 控件 | 宿主字段（shadow/offset/blur 全部持久化） | set/get | 创建/重建恢复 |
|---|---|---|---|
| Button | 既有 `m_enableTextShadow`/`m_shadowOffset` + 新增 `m_textShadowBlur` | 补 blur 分支 | `ensureCaptionLabel()`/`setCaptionLabel()` 应用 shadow+offset+blur |
| CheckBox | 既有 `m_shadowOffset`/`m_captionShadowBlur` | 复用 `setCaptionTextShadowBlur` + 补 blur 分支 | `createCaption` 内应用（已有） |
| ProgressBar | 新增 `m_textShadowEnabled`/`m_textShadowOffset`/`m_textShadowBlur` | `kShadow`/`kShadowOffsetX/Y`/`kTextShadowBlur` 均宿主存储 | `createTextLabel()`（含文本模式切换重建）应用三者 |
| Slider | 新增/复用 shadow+offset+blur 宿主字段 | 同上 | `create()`/`setShowValueLabel()` 创建 Label 时应用三者 |
| ColorPicker | 新增 `m_closedShadowEnabled`/`m_closedShadowOffset`/`m_closedShadowBlur` | 同上 | `createClosedStateControls()`/`recreateClosedState()` 应用三者 |

说明：

- 所有控件 `getFloatProperty`/`getBoolProperty` 未创建内部 Label 时也返回宿主字段；
- CheckBox 复用 `setCaptionTextShadowBlur`，避免重复逻辑；
- 主题/JSON 链路：`ThemeRuntime::applyValue` 的数值分支 → `setFloatProperty` → 宿主转发；`applyShadowDecl` 的顶层/`shadow.blur` 同样到达宿主；
- `text-shadow-blur` 宿主字段与 Label 一致钳制到 **0..64**（NaN/负值归 0）。

#### 4.2.1 Button/CheckBox 内嵌 `caption-label.shadow.blur`（评审 B1）

`src/LayoutParser.cpp:1228` 目前对 caption-label 的 `shadow.blur` 直接写 Label，宿主字段不同步，重建后会被顶层值覆盖。修订：

- 解析 `caption-label` 的 `shadow.blur` 时，若宿主为 Button/CheckBox，改走宿主通道：
  - Button：`btn->setFloatProperty(PropertyNames::kTextShadowBlur, v)`（宿主字段 + 转发 caption）；
  - CheckBox：`checkbox->setCaptionTextShadowBlur(v)`（已有宿主字段）；
- 其它内嵌控件（非 Button/CheckBox）保持直写 Label；
- 解析顺序保证内嵌显式胜出：顶层 `applyShadowDecl` 先执行，caption-label 后执行并写宿主字段 → 重建时恢复的是内嵌值；
- 直写 Label（宿主通过 `GetPtr("caption-label")` 自行修改）仍优先于宿主创建时初始化；此时宿主 `GetFloat` 返回宿主通道值，Label 值以 `GetPtr` 读回（见 §5）。

### 4.3 读回与默认值

- 默认 0；`getFloatProperty` 返回宿主字段；
- 只设 blur 不设 `shadow:true` 时不绘制（Label 既有语义）；
- `shadow:false` 时 blur 保留但不绘制，重新开启后恢复。

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 懒建 Label 前设置丢失 | 宿主字段保存，创建处补应用 |
| 重建 caption（setCaptionLabel/主题/字体变化）丢失 | 重建后应用字段（同 offset 模式） |
| 与 `caption-label` 直写冲突 | 运行时直写仅当前 Label 生效；重建后按宿主字段恢复（JSON 解析路径已同步宿主，内嵌后写胜出） |
| 数值键误转发 | 仅匹配 `kTextShadowBlur`；其它 float 走原逻辑 |
| 状态主题 | `text-shadow-blur` 非状态感知（CR20261116002 已忽略状态声明），不改变 |

## 6. 测试计划

新增 `test_cr_caption_blur.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | C ABI 对 Button/CheckBox/ProgressBar/Slider/ColorPicker `SetFloat("text-shadow-blur", 2)` | GetFloat 均返回 2 |
| T2 | 前置重置为 0 后，Button/CheckBox 经 `GetPtr("caption-label")` 读 caption Label blur | 重置后 0；再设 2 后与宿主一致（2） |
| T3 | **type 选择器** `button` / `check-box` 规则（normal，shadow+颜色+offset+blur） | 内部 caption blur=2；截图可见柔光（`.button` 是 class 选择器，默认不命中；状态规则按 CR20261116002 忽略） |
| T4 | **type 选择器** `progress-bar` / `slider` / `color-picker` 规则（normal） | 宿主 GetBool/GetFloat 生效；截图可见柔光。ColorPicker 无公开 closed-label getter：不新增 API，T4 用宿主属性 + 截图断言（测试内部可 `dynamic_cast` 读取，不进入公开头） |
| T5 | JSON 顶层 `text-shadow-blur` 与 `shadow.blur` | 宿主与 caption 生效 |
| T6 | 五类控件懒建/重建路径（Button setCaptionLabel、CheckBox recreate、ProgressBar 文本模式切换、Slider setShowValueLabel、ColorPicker recreateClosedState） | shadow+offset+blur 均保留 |
| T7 | 默认/`shadow:false` | 默认 0；关闭时不绘制；重开恢复 |
| T8 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED；Schema strict PASS |
| T9 | Button `caption-label.shadow.blur=5` + setCaptionLabel 重建 | 宿主 GetFloat 与 caption Label 均为 5；顶层 2 + 内嵌 5 时内嵌胜出 |
| T10 | JSON `shadow:{enabled:true,offset:{1,1},blur:2}` 在 create() 之前应用（五类） | 创建/懒建后阴影可见、blur/offset 正确 |

## 7. 文档与交付

- 手册：properties/controls 页补充“主题 `text-shadow-blur` 对复合控件生效”；theme.html 注明 blur 转发；
- 无 schema/ABI 变更；
- 发布：make_release + subModules 同步；清单「引擎」置 closed。

## 8. 评审关注点

1. 覆盖范围是否接受 Button/CheckBox/ProgressBar/Slider/ColorPicker 五类（其余无内部 Label）；
2. `getFloatProperty` 在 Label 未创建时返回宿主字段是否接受；
3. 直写 `caption-label` 与宿主字段的优先级：JSON 解析路径统一走宿主字段（内嵌后写=内嵌胜出）；宿主运行期直写 Label 仍优先，宿主 `GetFloat` 读回宿主通道值，Label 值以 `GetPtr` 读回；
4. 是否需要同时补 `text-shadow-spread`（本设计不做）。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-30 | 初版：确认 5 类复合控件 blur 转发缺口；宿主字段 + set/get + 懒建恢复；主题/JSON 链路复用；测试 T1~T7；待评审 |
| v2 | 2026-12-01 | 回应评审 B1/B2：caption-label.shadow.blur 对 Button/CheckBox 改走宿主通道（内嵌胜出且重建保留）；ProgressBar/Slider/ColorPicker 的 shadow+offset 一并宿主持久化；blur 钳制 0..64；读回/直写优先级说明；T5 扩展五类 + T8/T9；待复核 |
| v3 | 2026-12-01 | v2 复核通过后的非阻塞整理：§5 明确“运行时直写仅当前 Label 生效、重建按宿主字段恢复”；补 T3b（三类控件主题）；测试编号按 T1~T9 排序；待确认 |
| v4 | 2026-12-01 | 回应复核：T3/T3b 改用 **type 选择器**（`button`/`check-box`/`progress-bar`/`slider`/`color-picker`，`.button` 是 class 不命中）；T4 说明 ColorPicker 无公开 getter（宿主属性+截图，测试内部 dynamic_cast）；T2 前置重置；编号整理为 T1~T10；待复核 |
| v5 | 2026-12-01 | 实施：五类控件 shadow/offset/blur 宿主持久化；Button/CheckBox 内嵌 blur 走宿主通道；blur 0..64；主题/JSON 链路；测试 24/24；回归 86 OK；已交付 |
