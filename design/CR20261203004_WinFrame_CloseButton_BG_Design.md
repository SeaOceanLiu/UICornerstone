# CR20261203004 设计：WinFrame 关闭按钮背景色声明式入口

> 状态：**v2 定稿：复核通过并实施（2026-12-03）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261203004（设计器 open / 引擎 open）
> 类型：requirement
> 关联：CR20261203005（EmbeddedPart v2 / close-button 内嵌）
> 边界：本文档只做引擎分析/设计；评审通过并收到实施指示后才改源码。

## 1. 问题与根因

WinFrame 关闭按钮背景色在构造函数硬编码四态（`#505050/#606060/#404040/#505050`），布局/schema 无声明式入口；设计器无法保存到 `.csd`/导出布局。运行期可 `GetPtr("close-button")` 后 `SetStateColor("background",...)`，但无声明式通道。

现有 schema `colors-winframe` 仅 `background/border/text/text-shadow`，`additionalProperties:false`，新增键必须同步 schema。

## 2. 目标与非目标

**目标**

1. `colors-winframe.close-button`（`state-color-4`）声明关闭按钮四态背景；
2. parser 应用 `colors.close-button` 到 `m_closeButton` 的 `background` 四态；
3. 不设置时保持现有默认四态；支持透明色；
4. 设计器可读写/预览/导出；不新增 C ABI/Binding；
5. 保留 `GetPtr("close-button")` 运行期读写通道。

**非目标**

- 不替换关闭按钮对象/图标/点击行为；
- 不实现内嵌 `close-button` Button（CR20261203005 M2）；
- 不新增关闭按钮边框/图标/字体等键（后续按需）。

## 3. 方案比较

| 方案 | 说明 | 评价 |
|---|---|---|
| A. 专用 `colors.close-button` 四态色组 | 与现有 colors 分组风格一致；schema/parser 局部 | **采用（M1）** |
| B. 内嵌 `close-button` Button（CR005 M2） | 通用、可配任意 Button 属性 | M2 再做；M1 先闭环 |
| C. 宿主字面量键 `close-button-bg` | 与 colors 风格不一致 | 不采用 |

## 4. 详细设计

### 4.1 Schema

`docs/schema/declarative-ui.schema.json` → `$defs/colors-winframe.properties` 增加：

```json
"close-button": { "$ref": "#/$defs/state-color-4" }
```

- `additionalProperties:false` 仍保持；
- description 更新为包含关闭按钮背景；
- strict 校验样例补充该键。

### 4.2 解析

`LayoutParser::parseWinFrame` colors 段增加：

```cpp
if (colors.contains(PropertyNames::kCloseButton) && colors[PropertyNames::kCloseButton].is_object() &&
    winFrame->getCloseButton()) {
    // 评审 M1：逐键合并（未声明状态保持默认），不整组覆盖
    applyColorGroupPerKey(winFrame->getCloseButton().get(),
                          colors[PropertyNames::kCloseButton], PropertyNames::kBackground);
}
```

实现落点（WinFrame）：

```cpp
void WinFrame::setCloseButtonBackgroundStateColor(const StateColor& sc) {
    if (m_closeButton) m_closeButton->setBackgroundStateColor(sc);
}
```

- **M2 口径**：`colors.close-button` 只接受四态对象（`state-color-4`），删除字符串说明；schema 不新增 oneOf；
- 解析顺序：构造时已创建 `m_closeButton`；在 `create()` 前写入即可随创建生效；
- **M3**：不使用 `parseStateColor` 整组赋值；逐键 `setColorProperty` 不涉及类型参数问题；
- 缺省/非法值：保持构造默认四态；非法颜色诊断由现有颜色解析给出；
- 透明色：走 `StateColor` alpha，按钮背景透明时图标仍绘制（Button 透明背景语义）。

### 4.3 运行期兼容

- `GetPtr("close-button")` 不变，仍可 `SetStateColor("background",...)`；
- 设计器属性面板写 `colors.close-button` 模型 + live 控件（设计器侧实现）；
- CR005 M2 引入内嵌 `close-button` 后：`colors.close-button` 作为兼容别名，内嵌组优先（inner wins）；本 CR 先建立别名解析，M2 再叠加。

### 4.4 测试计划

新增 `test_cr_winframe_close_bg.cpp`（三后端，`auto=5`）：

| 编号 | 用例 | 验收 |
|---|---|---|
| T1 | 布局 `colors.close-button` 四态 | 关闭按钮 background normal/hover/pressed/disabled 全部一致 |
| T2 | 不设置 | 默认四态不变 |
| T2b | 只写 normal / 只写 hover（M4） | 未声明状态保持默认（#606060/#404040/#505050），逐键合并 |
| T3 | 透明色 | 背景透明、图标/点击正常 |
| T4 | 点击关闭 | 窗口 hide 行为不变；标题栏布局不变 |
| T5 | C ABI 布局加载 + strict | 新键通过 `validate_layout --strict`；GetStateColor("background") 读回一致 |
| T5b | 字符串形式被拒（M2） | `colors.close-button: "#..."` strict 拒绝（只接受四态对象） |
| T6 | 三后端 + 全量回归 | `run_regression.sh` 无 FAILED |

## 5. 风险与处理

| 风险 | 处理 |
|---|---|
| 新增键破坏 strict | schema 同步 + strict 样例；`additionalProperties:false` 保持一致 |
| 透明背景导致按钮不可见 | 图标仍绘制；T3 覆盖点击命中 |
| 与未来内嵌 close-button 冲突 | `colors.close-button` 为别名；M2 inner wins，文档注明 |
| 旧布局回归 | 未设置时完全保持构造默认值 |

## 6. 交付

- schema + parser + WinFrame helper；测试；设计器侧颜色组（设计器实现）；
- 回归 + release + subModules 同步；清单「引擎」置 closed。

## 7. 评审关注点

1. 采用 `colors.close-button`（方案 A）是否接受；
2. 透明色/默认值的验收口径；
3. 是否在本 CR 同时开放关闭按钮 hover 图标/边框（本设计不做，M2/后续）。

## 8. 修订记录

| 版本 | 日期 | 内容 |
|---|---|---|
| v1 | 2026-12-03 | 初版：`colors.close-button` state-color-4 + parser/helper；默认不变；测试 T1~T6；待评审 |
| v2 | 2026-12-03 | 评审有条件通过；M1 改 `applyColorGroupPerKey` 逐键合并；M2 schema 仅四态对象；M3 不使用 parseStateColor；M4 补部分状态/读回/strict 用例；实施并测试 9/9 |
