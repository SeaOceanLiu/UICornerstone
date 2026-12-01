# CR20261130002 设计：主题布尔声明未走 setBoolProperty（Label 文字阴影无法启用）

> 状态：**v4 定稿：复核通过并实施（2026-11-30）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-11.md` → CR20261130002（设计器 open / 引擎 open）
> 类型：bug（主题声明通道）
> 关联：CR20261112001（text-shadow 柔化）、CR20261116002（主题状态）、CR20261129002（Tooltip 主题 padding）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

设计器主题管理器新增“文字阴影启用”勾选，写 `.label { shadow: true, text-shadow: … }`；预览无阴影。

链路核实：

1. `ThemeStyleSheet::collectDecls`（`src/ThemeStyle.cpp:363`）把 JSON boolean 序列化为字符串 `"1"/"0"`，`Decl` 只存 `key/value/spec/order`，**丢失“布尔声明”类型信息**；
2. `ThemeRuntime::applyValue`（`src/ThemeStyle.cpp:637`）的兜底顺序为：颜色 → `strtod` 数值 → `setFloatProperty` / `setIntProperty` → `setStringProperty`，**从不尝试 `setBoolProperty`**；
3. `Label::draw` 以 `m_shadowEnabled`（`shadow` 布尔，`src/Label.cpp:670/749`）决定是否绘制阴影；仅设置 `text-shadow` 颜色/偏移不会启用；
4. 因此主题 `shadow: true` 落到 `setStringProperty("shadow","1")`（Label 未处理）→ 无效果；`docs/theme.html` 现有“text-shadow 颜色 alpha>0 即启用”的描述与实际行为不一致。

**影响面**：不仅 `shadow`——所有主题布尔声明（如 `border-visible`、`clip`、`transparent`、`read-only`、`visible`、`enabled` 等）都无法通过主题生效。

设计器当前用“主题管理器勾选 + 事件/手动”规避，等待引擎修复。

## 2. 目标与非目标

**目标**

1. 主题声明 JSON boolean（`true/false`）走 `setBoolProperty` 并生效（如 `shadow: true` 启用 Label 文字阴影）；
2. 主题声明字符串 `"true"/"false"` 同样按布尔处理；
3. 字符串 `"0"/"1"` 仅对**已知布尔键**尝试 `setBoolProperty`，**不得误伤数值键**（`font-size: 1` 仍为 1px，`corner-radius: 1` 仍为 1）；
4. 保持“布局显式值优先于主题”：布局 JSON 的布尔显式值（如 `shadow: false`）在主题应用/回放后仍保持不变；
5. 不新增 ABI/JSON 键/schema 变更；三后端一致。

**非目标**

- 不改变 `Label` 的阴影绘制算法（blur/offset 已由 CR20261112001 提供）；
- 不引入“text-shadow alpha>0 自动启用 shadow”（与显式 `shadow:false` 冲突，见 §3）；
- 不改变主题选择器/变量/状态优先级；
- 不新增 `text-shadow-spread` 等键。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. `Decl` 保留布尔类型 + `applyValue` 增加 `isBool`，先尝试 `setBoolProperty` | 声明类型保真；字符串 `true/false` 同路径；`"0"/"1"` 用已知布尔键白名单兜底 | **采用**（CR 建议 1） |
| B. Label 在 `text-shadow` alpha>0 时自动 `setShadow(true)` | 不改主题通道 | 与显式 `shadow:false` 语义冲突，无法区分“未声明”与“显式关闭”；且只修 Label，其它布尔键仍失效 |
| C. 对所有 `"0"/"1"` 先试 `setBoolProperty` | 一行改动 | 会误伤 `font-size: 1` 等数值键（多数控件同时有 float/int 通道，行为不可控） |
| D. 主题侧改写布尔为专用通道 | 需新增语法 | 破坏既有 CSS-like 主题格式 | 不采用 |

**决策：A。**

## 4. 详细设计

### 4.1 声明类型保真（`ThemeStyleSheet::Decl`）

`include/ThemeStyle.h`：

```cpp
struct Decl {
    std::string key;
    std::string value;
    bool isBool = false;   // CR20261130002：JSON 布尔声明
    int specificity = 0;
    int order = 0;
};
```

`collectDecls`：

```cpp
else if (it.value().is_boolean()) {
    d.value = it.value().get<bool>() ? "1" : "0";
    d.isBool = true;
}
```

- 合并（`merged[d.key] = d`、`mergeRules`）按值拷贝，`isBool` 随声明保留；
- 字符串 `"true"/"false"` 不置 `isBool`，由 `applyValue` 的值判断处理。

### 4.2 `applyValue` 布尔优先

`ThemeRuntime::applyValue(Control*, const std::string& key, const std::string& value, bool isBool = false)`：

```cpp
// 1) JSON 布尔声明：只走 bool 通道，失败即返回（避免把 true 误当数值/字符串）
if (isBool) {
    ctl->setBoolProperty(key.c_str(), value == "1" ? 1 : 0);
    return;
}
// 2) 字符串 "true"/"false"：先 bool，失败再走原有链路（可能是字符串属性）
if (value == "true" || value == "false") {
    if (ctl->setBoolProperty(key.c_str(), value == "true" ? 1 : 0)) return;
}
// 3) "0"/"1" 仅对已知布尔键尝试（避免 font-size: 1 被当 bool）
if ((value == "0" || value == "1") && isKnownBoolThemeKey(key)) {
    if (ctl->setBoolProperty(key.c_str(), value == "1" ? 1 : 0)) return;
}
// 4) 原有顺序：颜色 → float → int → string
```

调用点（`ThemeRuntime::applySet` 内）：`applyValue(ctl, kv.first, resolveActive(kv.second.value), kv.second.isBool);`

已知布尔键白名单（`ThemeStyle.cpp` 内部，常量来自 `PropertyNames.h`）：

```cpp
static bool isKnownBoolThemeKey(const std::string& k) {
    return k == PropertyNames::kShadow || k == PropertyNames::kBorderVisible ||
           k == PropertyNames::kClipShape || k == PropertyNames::kClipChildren ||
           k == PropertyNames::kTransparent || k == PropertyNames::kReadOnly ||
           k == PropertyNames::kWordWrap || k == PropertyNames::kAutoScroll ||
           k == PropertyNames::kVisible || k == PropertyNames::kEnabled;
}
```

> 白名单只用于“字符串 0/1”的歧义消除；JSON 布尔与 `true/false` 字符串走 1/2 分支，覆盖全部布尔键。文档推荐布尔声明写 `true/false`；字符串 `"0"/"1"` 仅上表键保证生效。

### 4.3 显式布尔值优先（capture/replay）

当前 `captureExplicitFromJson` 未采集布尔显式值，`explicitValueMatches` 对非字符串直接返回 false。若不补，主题 `shadow:true` 会覆盖布局显式 `shadow:false`。

**评审阻塞项（v2 修正）**：不得采集所有顶层布尔——`playing`（LuotiAni）每次 `setBoolProperty(1)` 都会 `play()` 并把帧复位 0（`LuotiAni.cpp:933`），主题切换/实时 ApplyTheme 重放会导致所有动画重启重播；`draggable/droppable/reorderable` 等会改变宿主交互状态。改为**白名单**采集：仅“主题相关、无副作用”的持久布尔。

1. `captureExplicitFromJson` 末尾增加：

```cpp
// CR20261130002：只采集主题相关、无副作用的持久布尔显式值
static bool isExplicitBoolCaptureKey(const std::string& k) {
    return k == PropertyNames::kShadow || k == PropertyNames::kBorderVisible ||
           k == PropertyNames::kClipShape || k == PropertyNames::kClipChildren ||
           k == PropertyNames::kTransparent || k == PropertyNames::kReadOnly ||
           k == PropertyNames::kWordWrap || k == PropertyNames::kAutoScroll ||
           k == PropertyNames::kVisible || k == PropertyNames::kEnabled;
}
for (auto it = j.begin(); it != j.end(); ++it)
    if (it.value().is_boolean() && isExplicitBoolCaptureKey(it.key()))
        e[it.key()] = it.value();
```

**排除清单（有副作用，不采集/不回放）**：

| 键 | 排除原因 |
|---|---|
| `playing` | `LuotiAni::setBoolProperty(1)` 触发 `play()` 且帧复位 0（每次重放=重播） |
| `draggable` / `droppable` / `reorderable` | 改变宿主拖拽交互状态，回放会重新开启 |
| `allow-expression` | 关闭时 `clearExpression()` 有副作用（清表达式/发事件） |
| 内部状态类（`hovered-*`/`pressed` 等） | 非持久显式属性 |

2. `explicitValueMatches` 增加布尔分支：

```cpp
if (v.is_boolean()) {
    int cur = 0;
    return ctl->getBoolProperty(key.c_str(), cur) && (cur != 0) == v.get<bool>();
}
```

3. `replayExplicit` 已支持 `v.is_boolean() → setBoolProperty`，无需改动。

- 只采集上表白名单键；未知键回放时 `setBoolProperty` 返回 0，无副作用；`playing` 等副作用键永不进入 `m_explicit`；
- **对象形式 `shadow:{enabled, offset:{x,y}, blur}`（非阻塞建议 2）**：`enabled` 作为 `kShadow` 布尔显式值一并采集（`e[PropertyNames::kShadow] = sh["enabled"]`），offset/blur 既有采集保留；使布局 `shadow:{enabled:false}` 在主题 `shadow:true` 下仍保持显式关闭；
- 对象缺 `enabled` 时不写入 `kShadow`（沿用布局默认）。
- 与既有颜色/字体/box-shadow 显式采集互不覆盖（键不同）。

### 4.4 状态规则中的布尔（非阻塞建议 1：忽略并诊断）

与 `text-shadow-blur/偏移` 的既有做法一致：**状态规则中的非状态感知布尔键忽略并诊断**，不做“粘滞应用”。

- 在 `mergeRules` 的状态分支中：若 `d` 为已知布尔键（或 `isBool`）且 `r.state` 非空 → 记一次 `Platform::Log("... bool is not state-aware; declaration ignored")` 并 `continue`；
- 全局规则（无 `:hover/:pressed/:disabled`）的布尔正常生效；
- Label `shadow` 为持久布尔，无逐状态阴影；文档推荐布尔写在全局规则；
- 测试 T10 断言状态内 `shadow:true` 被忽略（`getBoolProperty("shadow")` 不变）且不崩溃。

### 4.5 文档修正

`docs/theme.html` 关于 Tooltip/文字阴影的说明改为：

> `shadow`（布尔）启用文字阴影；`text-shadow` 颜色/`shadow-offset-x/y`/`text-shadow-blur` 仅在 `shadow` 开启时生效。主题布尔声明（`true/false`）走布尔通道。

### 4.5 与既有语义关系

- 主题状态（`:hover/:pressed/:disabled`）中的布尔声明同样生效；
- 变体/媒体/容器查询中的布尔声明随合并规则生效；
- 不改变 `shadow` 默认值（Label 默认 false）；
- `setBoolProperty` 返回 0 的键（如对 Label 写 `clip-children`）静默忽略，与其它属性一致。

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 误伤数值键 | `isBool` 只对 JSON 布尔；`"0"/"1"` 仅白名单；`true/false` 字符串非数值 |
| 主题覆盖显式值 | 补 capture/explicitValueMatches 布尔分支 |
| 布尔声明对不支持控件 | `setBoolProperty` 返回 0 静默忽略；不 fallback 到数值（isBool 分支直接 return） |
| 主题 JSON 使用 `1/0` 数字（非布尔） | 数字仍走 float/int（行为不变） |
| 字符串 `"true"` 本意是文本属性 | 先试 bool，失败后仍走字符串通道（保持兼容） |

## 6. 测试计划

扩展 `test/test_cr_theme.cpp` 或新增 `test_cr_theme_bool.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | `.label { shadow: true, text-shadow:#00000080, shadow-offset-x:1, shadow-offset-y:1 }` | `getBoolProperty("shadow")==1`；截图/像素可见阴影 |
| T2 | `.tooltip { shadow: true, … }` | Tooltip overlay Label 阴影启用（内置类） |
| T3 | `.label { shadow: "false" }`（字符串） | 关闭；`"true"` 打开 |
| T4 | 布局 `shadow:false` + 主题 `shadow:true` | 布局显式优先，读回 false |
| T5 | 主题 `font-size: 1` / `corner-radius: 1`（数值/字符串 1） | 仍按数值生效，不被 bool 误伤 |
| T6 | 其它布尔键（`border-visible: true`、`clip: false`） | 走 bool 生效 |
| T7 | 变体/媒体/容器与状态合并中的 `isBool` 保真 | 变体/媒体/容器声明的布尔仍走 bool 通道；`merged[d.key]=d`/`mergeRules` 保留 `isBool` |
| T9 | 布局 `playing: true`（LuotiAni）+ 多次 ApplyTheme | `playing` 不进入 explicit；主题切换后动画不重播（帧不复位）；`draggable/reorderable` 不回放 |
| T10 | 状态内 `shadow: true` | 声明被忽略并诊断（与 text-shadow blur/offset 一致）；`getBoolProperty("shadow")` 不变；全局规则仍生效 |
| T8 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED；Schema strict PASS |
| T11 | 参数表：JSON 布尔对不支持键（如 `font-size: true`） | 静默忽略；不回退数值/字符串；无崩溃 |
| T12 | 布局 `shadow:{enabled:false, offset:{x:1,y:1}}` + 主题 `shadow:true` | 显式 enabled=false 保持（读回 false）；offset 显式值保持 |

## 7. 文档与交付

- 源码：`include/ThemeStyle.h`（Decl 增 isBool）、`src/ThemeStyle.cpp`（collectDecls/applyValue/applySet 调用、白名单、capture/explicitValueMatches）；
- 手册：`docs/theme.html` 布尔声明说明；
- 无 schema 变更、无 ABI/Binding 新增；
- **Release Notes**：既有主题若依赖“text-shadow alpha>0 自动启用”将不再生效，需要显式 `shadow: true`（写入发布说明与 theme.html）；
- 发布：make_release + subModules 同步；清单「引擎」置 closed。

## 8. 评审关注点

1. 是否接受“JSON 布尔只走 bool 通道、失败不 fallback”（推荐；避免 `true` 被当数值/字符串）；
2. 已知布尔键白名单是否足够/需要扩充（当前 9 个；仅影响字符串 `"0"/"1"`）；
3. **评审阻塞项已修正**：explicit 布尔采集改为白名单（排除 `playing`/拖拽类/`allow-expression` 等副作用键），见 §4.3；
4. **v2 复核非阻塞建议已落实**：状态内非状态感知布尔忽略并诊断（§4.4）；对象形式 `shadow.enabled` 纳入显式采集（§4.3）；
4. `text-shadow` alpha>0 自动启用（方案 B）是否还需要兼容（本设计不做，文档改为显式 `shadow`）；
5. 主题布尔声明对 Tooltip overlay（`.tooltip`）是否需单独验证（本设计 T2 覆盖）。

## 9. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-11-30 | 初版：确认 collectDecls 丢失布尔类型、applyValue 无 bool 通道两根因；采用 Decl.isBool + bool 优先 + 白名单；补显式布尔 capture/replay；文档修正；测试 T1~T8；待评审 |
| v2 | 2026-11-30 | 回应评审阻塞项：explicit 布尔采集改白名单（排除 `playing`/`draggable`/`droppable`/`reorderable`/`allow-expression`）；`"0"/"1"` 白名单扩充 word-wrap/auto-scroll；状态布尔语义与测试 T7/T9/T10/T11；Release Notes；待复核 |
| v3 | 2026-11-30 | v2 复核通过 + 非阻塞建议落实：状态内非状态感知布尔改为忽略并诊断（不粘滞）；布局对象 `shadow.enabled` 纳入显式布尔采集；T10/T12；待实施 |
| v4 | 2026-11-30 | 实施：Decl.isBool + collectDecls 保真；applyValue bool 优先/白名单；状态布尔忽略+诊断；显式布尔白名单采集（含 shadow.enabled/offset 数值化）；theme.html 说明；测试 16/16 |
