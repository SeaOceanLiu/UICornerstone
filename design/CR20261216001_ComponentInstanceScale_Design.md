# CR20261216001 设计：组件实例整体缩放（手柄拖动同步缩放模板内容）

> 类型：requirement
> 状态：**已闭环（2026-12-20；CR20261216001 设计器项与引擎项均 closed，CR16001-CR1 已返修并验证，设计器实现/联调/视觉验证通过）**
> 交付：DLL `8ce5fb54…`、validator `d149b217…`、schema `01c47919…`、part-types `822f875a…`、part-types schema `3123d6ef…`、PropertyNames `fef8b853…`
> 关联：设计器 `Temp/UICornerstone_配合修改清单_2026-12.md`；前序 `CR20261211003` / `CR20261213001` / `CR20261214003` / `CR20261215001`
> 评审记录：设计器 `Temp/CR20261216001_Design_Review.md`（2026-12-16，v1.0 有条件通过；§7 v1.1 复审通过，§7.3 实施注意事项已逐项落实）
> 补充问题（用户）：普通容器中放置控件后，拖动容器手柄时容器内子控件如何变化 → 见 §3

## 0. 修订记录

| 版本 | 日期 | 说明 |
|---|---|---|
| v1.0 | 2026-12-16 | 初版设计：组件实例 D/R 双矩形模型、整体缩放与嵌套叠加、根自有 scale 相乘、运行期缩放 API、普通容器语义与测试/文档计划 |
| v1.1 | 2026-12-16 | 按设计器评审 P0/P1 修订：P0-1 统一 `setParent`/detach-reattach 派生缩放传播与拷贝/赋值；P0-2 完整双矩形审计清单、早退/缓存/`resized/moved`/`Actor::match-parent-rect`；P0-3 圆角/边框/阴影单一口径（ShadowRenderer 内部统一缩放、radius=0 边框路径、scale=1 不变）；P0-4 定稿方案 A（首版仅 `panel` 模板根启用整体缩放，非 Panel 根旧行为回退 + 文档/validator 说明）；P1-1 幽灵端 `t×s_d`；P1-2 HandleControl `t!=1` 自几何；P1-3 字体量化缓存/TextArea 帧内合并/性能断言；P1-4 API/Binding 原子性与 DynamicApi/release 同步、Get 本地 t 语义；P1-5 instantiateComponent rect/旧 xScale/时序边界 |
| v1.2 | 2026-12-16 | 设计器 §7 复审通过后完成引擎实施：双矩形/缩放传播/审计修正、圆角边框阴影单一口径、方案 A 范围与 validator ERROR、HandleControl/量化字体/TextArea 合并、运行期 C ABI/Binding/DynamicApi/release、测试/文档/截图与验证记录（§10） |
| v1.3 | 2026-12-16 | 设计器代码检视 CR16001-CR1 返修：TextArea 隐藏/字体未就绪保留 dirty、禁止旧字体重建；字体切换/延迟加载恢复完整重建行缓存/滚动条/光标；补隐藏 word-wrap 缩放+延迟 provider 回归；GetControlScale destroying 对齐与百分比 fallback 日志去重 |
| v1.4 | 2026-12-20 | 设计器实现与联调复验通过（幽灵缩放/手柄等比锁/Shift 自由/单轴/auto=2 885/0/auto=3/strict PASS），用户视觉验证通过；设计器项 closed、引擎项 closed，CR20261216001 双方闭环（§12） |

## 1. 需求摘要与范围

### 1.1 产品语义（设计器已确认）

1. **固有设计尺寸**：组件实例视为“有固有设计尺寸的新控件”。模板根 `rect.w/h` 为设计尺寸 `D`（必须 >0）；实例 `rect` 为最终外框 `R`；推导缩放 `sx = R.w / D.w`、`sy = R.h / D.h`。模板内部按 `D` 布局后整体施加 `(sx, sy)`；`R == D` 时为 1:1。实例 `rect` 仍是唯一数据源，**不新增 schema/导出字段**。
2. **手柄交互**：组件实例角手柄默认锁定宽高比（`sx == sy`），按住 Shift 允许自由 X/Y 非等比；边手柄仅缩放对应单轴（左右改 `sx`，上下改 `sy`）。普通容器维持自由拖动。**归属确认（Q3）**：由设计器交互层/幽灵层实现；引擎 `HandleControl` 保持矩形几何语义。
3. **模板根设计尺寸变化**：已有实例保持当前外框 `R` 不变，按新 `D` 重新推导 `sx/sy` 自适应；从工具箱新放置实例默认 `R = D`（100%）。设计器创建/编辑组件时保证模板根显式写入 `rect.w/h`。
4. **旧数据兼容**：模板根缺少 `rect` 或 `w/h <= 0` 时保持现有行为（按实例 rect 覆盖根，缩放 1，不做整体缩放），不崩溃/不除零；仅 `D.w/h > 0` 时启用整体缩放。

### 1.2 首版范围（P0-4 定稿：方案 A）

**首版整体缩放仅对模板根 `type == "panel"`（`ControlType::Panel`）的组件实例启用。** 其他模板根类型（Button/CheckBox/EditBox/Label/...）**不建立组件根元数据**，按 v1.0 前的旧行为回退：实例 `rect` 覆盖模板根 `rect`、无派生缩放、不崩溃；文档明确限制，`LayoutValidator` 对组件模板根非 `panel` 给出 ERROR 诊断（提示用透明 `Panel` 包装，设计器创建组件已自动包装），运行期 `LoadLayout` 仍容忍旧文件走回退路径（只记录一次诊断）以保证兼容。非 Panel 根后续扩展由另立 CR 按 §5.1.4 审计项推进。

### 1.3 目标

- 引擎 `instantiateComponent` 按 `D → R` 对 Panel 模板子树建立整体缩放；后代位置/尺寸、字体大小、描边线宽、圆角、阴影、图片、内嵌控件等按引擎复合缩放语义同步缩放；模板根自身已有 `scale` 时与推导缩放相乘；嵌套组件递归叠加。
- 保持外部契约：`FindControl(instanceId)` 根控件 id/事件/props/parts（含 `$root`、叶 part、嵌套组件 part）语义不变；实例根 `getRect()` 及外部父容器（absolute / h-flow / v-flow / grid / anchor / 百分比）的占位、布局分配、命中测试按外部外框 `R` 计算；模板内部布局按设计尺寸 `D` 计算后再整体缩放。
- 提供运行期控件缩放 C ABI / Binding setter，并修正 `ControlImpl::setScaleX/Y` 使子树复合缩放与字体/文本重建实时刷新。
- 不修改布局 JSON 字段、declarative schema、part-types、validator 字段契约（validator 仅增加组件模板根 `panel` 范围诊断规则）。

### 1.4 非目标

- **不**让普通容器（Panel / Tab 页 / WinFrame 内容区等非组件实例根）在变更外框时自动缩放子控件或字体（见 §3）。
- 不新增 `instance-scale` / `intrinsic-size` 等 JSON 字段；不新增包装控件/新 DOM 节点。
- 不改变普通控件已有 JSON `scale` 语义，仅修正其运行期传播、派生控件刷新与通用圆角/边框/阴影缩放口径（§5.1.5）。
- 不修改设计器幽灵树算法与手柄交互实现（设计器侧按 CR 约定改造）。
- 不新增运行时 `scale` 属性键（Q6 确认）；不改 PropertyNames。

## 2. 现状分析

### 2.1 组件展开与缩放缺口

- `LayoutParser::instantiateComponent()` 展开模板后直接把实例 `rect` 覆盖到模板根 JSON（`expanded["rect"] = instanceJ["rect"]`），随后 `parseControl()`；模板根原 `rect`（设计尺寸 `D`）丢失，模板子树按实例 `R` 解析/布局。
- 模板根自身 JSON `scale` 由 `parseCommonProperties()` 调用 `setScaleX/Y` 写入；引擎无 `D → R` 推导缩放，因此 `R != D` 时只改根控件大小，后代仍保持模板原始 rect/字号/线宽，视觉不缩放。
- 嵌套组件无内层 `D_inner → R_inner` 推导与外层整体缩放叠加。
- 普通 legacy 组件模板根可能为非 Panel 或缺少 `rect`；必须保持旧回退不崩溃。

### 2.2 现有复合缩放模型

- `ControlImpl` 中 `m_rect` 为父局部坐标下的本地矩形，`m_xScale/m_yScale` 为本控件缩放，`m_xxScale/m_yyScale` 为复合缩放（自身 × 父复合）。
- `getDrawRect()`：屏幕位置由 `m_rect.left/top × parentScale` 得，视觉尺寸由 `m_rect.width/height × getScaleXX/YY()` 得；同一 `m_rect` 同时承担“父布局占位矩形”和“自身/子内容设计坐标系”。
- `refreshScaleWith(parentXX,parentYY)` 只被 `setParent`/Bench 视口缩放链使用；`setScaleX/Y()` 只写自身 `m_xScale/m_yScale` 并对直接子控件 `updateChildScale`（不刷新自身 `m_xxScale`、不递归、不触发字体/文本重建）；缺少 C ABI / Binding 控件缩放 setter。
- `ControlImpl::getContentRect()`、`getMarginedRect()` 使用虚 `getRect()`；部分复合控件内部布局也直接 `getRect()`（Button captionRect、CheckBox createCaption、EditBox updateTextOffset、TextArea/ScrollBar/TreeView/StatusBar 等）。
- 通用 `ControlImpl::drawBackground/drawBorder` 的圆角 `m_cornerRadius` 未乘缩放；`drawBorder` 在 radius==0 走 `drawRect(drawRect)` 无宽度参数；`ShadowRenderer::drawRectShadow` 只缩放 blur/spread/offset，**未缩放 `cornerRadius`**。
- `ControlImpl` 拷贝/赋值未覆盖组件根新增元数据（尚未存在，实施时显式纳入）。

### 2.3 HandleControl 与普通容器现状

- `HandleControl::updateResize()`：把屏幕拖拽矩形按父复合缩放换算为父局部坐标，再把宽高除以 `target->getScaleXX()` 后调用 `target->setRect(localRect)`；`draw()` 用 `m_target->getRect()` 设自身 rect，而手柄区域按 `m_target->getDrawRect()` 绘制——`t != 1` 时两者不一致。
- `Panel::setRect()`：设置自身 rect 后，有布局引擎则 `reflowChildren()`，无布局引擎则 `resolveChildPercentages()`。
- 普通容器拖动当前行为：absolute 子项保持本地 rect；百分比子项重算；flow/grid/anchor 子项按布局规则重排/拉伸；**不会缩放字号/线宽/图标/阴影**。本 CR 保持该行为并在 §3 明确固化。

## 3. 普通容器手柄拖动语义（明确回答，Q4 已确认）

> 结论：**普通容器（非组件实例根）拖动容器手柄只改变容器自身外框，绝不自动缩放容器内子控件。**  
> 组件实例（模板根带固有设计尺寸 `D` 的 Panel）是唯一的“改外框 `R` → 内部整体缩放”对象；普通容器的子控件只按容器现有布局规则响应。

### 3.1 按容器布局模式的子控件变化

| 容器布局模式 | 拖动容器手柄后容器内子控件 | 子控件字号/线宽/圆角/阴影/图标 | 说明 |
|---|---|---|---|
| `absolute`（无布局引擎） | 子控件本地 `x/y/w/h` **保持不变**；百分比子项（`%` rect 标记）由既有 `resolveChildPercentages()` 按新容器尺寸重算 | 不变（除非子控件自身有显式 `scale`） | 拖动容器左上角手柄移动容器原点时，所有子项随容器整体平移（相对位置不变）；仅改宽高（右边/下边手柄）时子项位置/尺寸均不变；缩小容器不自动移动/缩放子项；仅 `clip-children=true` 时绘制按新内容区裁剪 |
| `h-flow` / `v-flow` | 既有 `reflowChildren()` 重排：固定尺寸子项保持原尺寸，位置变化；`flow-weight` 弹性子项按权重分配新增/缩减空间 | 不变 | margin/gap/padding 属性值保持；拖动逐帧重排 |
| `grid` | 既有网格算法按新内容区重算 `fixed / fr / auto` 轨道与子项 cell 矩形（含 span） | 不变 | 轨道按新容器尺寸重算；子控件不按比例缩放 |
| `anchor` | 已显式声明 anchor 的子项按锚点/offset 更新位置；`stretch-*`/`fill` 调整对应宽高；非 stretch 锚点保持原宽高；未显式锚定（sparse）子项保持本地 rect | 不变 | 与既有锚点语义完全一致；不新增缩放 |

### 3.2 容器自身与特殊子项

- 容器自身：背景/边框按新外框绘制；`corner-radius`、边框线宽、阴影属性保持配置值（不随容器尺寸比例放大）；`clip-children` 裁剪区跟随新内容区。
- 容器内**子控件是组件实例根**时：若布局重排改变其外框 `R_child`（flow 弹性、grid fr、anchor stretch/fill、百分比 rect），该子组件按自身 `D_child → R_child` 重新推导缩放，内部模板内容随之缩放；这是子组件自身固有缩放，不是容器缩放子控件。absolute 容器中子组件 rect 不变则缩放不变。
- 容器位于**组件模板内部**并被外层组件实例整体缩放时：该普通容器及其后代随外层复合缩放缩放视觉/字体/线宽（布局仍按模板设计 `D` 计算，不随外层 `R` 重排）；直接拖动模板内普通容器手柄仍只改它自己的模板 rect，不缩放其子控件。
- 编辑组件模板根尺寸（改变 `D`）时：模板根作为普通容器编辑时子项按上述布局规则响应；已有实例保持外部 `R`，按新 `D` 重算 `s_d = R/D`；新放置实例默认 `R = D`。

### 3.3 理由

- 组件实例是“有固有设计尺寸的控件”，缩放表达“整个控件等比/非等比显示”；普通容器是布局容器，缩放表达“可用空间变化”，子控件应通过 flow/grid/anchor/absolute 规则响应，保持控件可用性与文字可读性，避免普通面板拖动时意外改变字号与线宽。
- 两者混用时按上述组合规则自然封闭，无需为普通容器新增第二种缩放语义。

## 4. 组件实例缩放契约（双矩形模型，Q1 已确认）

### 4.1 定义与公式

对每个由 `instantiateComponent()` 展开、`type == "panel"` 且模板根设计尺寸有效的实例：

- `D = (templateRoot.rect.w, templateRoot.rect.h)`：固有设计尺寸，必须有限且 `> 0`。
- `R = (instance.rect.x, y, w, h)`：实例外部矩形，父容器局部坐标；`getRect()` / C ABI `GetRect` 返回它。
- `s_d = (R.w / D.w, R.h / D.h)`：推导缩放。
- `t = (templateRoot.scale.x, templateRoot.scale.y)`：模板根自有 `scale`，默认 `(1,1)`。
- 复合缩放：`S = parentScale × t × s_d`。
- 根控件本地设计矩形宽高保持 `D.w/D.h`；本地左上角取外部 `R.left/R.top`（父局部坐标）。
- 根视觉矩形 `getDrawRect()` 为 `R × t` 的父级屏幕映射（`t=(1,1)` 时恰为 `R`）；外部 `getRect()/父布局占位` 恒为 `R`。确认 Q1：`t != 1` 时沿用既有 `scale`“布局矩形不变、内容缩放”语义。
- 后代本地 rect/坐标仍为模板设计坐标（`D` 坐标系）；复合缩放包含根 `S`，后代视觉位置/尺寸 = 设计值 × `parentScale × t × s_d`，与根视觉 `R × t` 对应。
- `R == D` 且 `t=(1,1)` → `s_d=(1,1)`，根与后代 1:1 原尺寸。
- 分母保护：`D.w<=0 || D.h<=0 || !finite` → 不标记组件根缩放，走旧行为；`R.w<=0 || R.h<=0` 时推导缩放回退 `1`，不除零/不产生 NaN。
- 命中测试使用根 `getDrawRect()`：`t=1` 时即 `R`；`t!=1` 时为 `R × t`（与视觉同源）。确认 Q1。

### 4.2 模板内部布局与外部布局分离

- **模板内部**：Panel 布局内容矩形、`resolveChildPercentages()` 均使用根本地设计矩形 `D`（扣除内容 padding/布局 padding 按设计单位），因此 `D` 固定时改变实例 `R` **不重排**模板内部布局，只改变复合缩放 `S`（纯缩放变换）；组件根内部百分比始终按 `D` 解析。
- **外部父容器**：`LayoutEngine`（h-flow/v-flow/grid/anchor）读取子根 `getRect()` 得到外部 `R` 占位/分配；百分比 rect 由父内容矩形解析为实例外部 `R`；命中用 `getDrawRect()`。
- `FindControl(instanceId)` 仍返回原模板根 Panel（不新增包装控件）；id、事件、props、parts（`$root`、叶 part、嵌套组件 part）、主题类别与显式值机制不变。
- root recreate / reload / detach-reattach 后：根实例元数据（`D`、外部 `R`、派生缩放）随控件对象保留；重挂载按新父链复合缩放刷新子树（§5.1.2/§5.1.3）；嵌套部件回放前后缩放保持。

### 4.3 嵌套组件与模板根自有 scale

- 嵌套组件实例 `R_inner` 位于外层模板设计坐标系；内层按自己的模板根 Panel `D_inner` 计算 `s_d_inner = R_inner / D_inner`；外层根复合缩放乘入内层子树 `parentScale`，最终内层视觉缩放为 `parentScale_outer × t_outer × s_d_outer × t_inner × s_d_inner`，自然相乘。
- 内层部件覆盖后缩放保持；内层重新 recreate 后按当前 `R_inner/D_inner` 与父复合缩放刷新。
- 模板根自身 `scale=t`：`S = parentScale × t × s_d`，根视觉/命中 `R × t`（父缩放计入时），外部 `getRect()/父布局` 恒 `R`。**设计器幽灵端（P1-1 对齐）**：幽灵根逻辑 rect `D`，缩放设为 `(t.x × s_d.x, t.y × s_d.y)`（模板根 `scale` 读取模板 JSON `scale`，缺省 `(1,1)`）；嵌套递归同样；`t=2` 模板需在幽灵/预览一致性断言（§6.2）。

### 4.4 旧数据兼容与首版范围

- 模板根缺少 `rect`、`rect` 非对象、`w/h` 非数字/非有限/`<=0`（百分比字符串不作为设计尺寸），或模板根非 `panel` → 保持 v1.0 前旧行为：把实例 `rect` 覆盖到模板根后解析，不建立组件根元数据，缩放 1，不崩溃/不除零；非 Panel 模板根在 `LayoutValidator` 中报 ERROR 说明限制（§5.2.4），运行期 `LoadLayout` 仍容忍并记录一次警告。
- 实例缺少 `rect`：`R = 模板根 rect`（1:1 原尺寸），保持可加载可预览。
- 模板根缺 `rect` 的旧组件不会自动获得整体缩放（文档写明）。

## 5. 引擎实现设计

### 5.1 `ControlImpl` 双矩形、缩放传播与审计

#### 5.1.1 字段与双矩形契约

新增字段（内部，不进入 JSON/schema）：

- `bool m_isComponentRoot = false;`
- `float m_componentDesignW = 0, m_componentDesignH = 0;`
- `float m_componentExternalW = 0, m_componentExternalH = 0;`
- `SRect m_componentExternalRect;`（含外部 `left/top/w/h` 与百分比解析标记，见 §5.2.3）
- `float m_componentDerivedScaleX = 1, m_componentDerivedScaleY = 1;`
- 拷贝构造/赋值（P0-1 要求 4）：**显式复制上述组件根元数据与 `m_componentExternalRect`**，确保复制对象保留组件根 D/R 语义；复制后不继承父链，按空父缩放刷新（构造后正常挂接时再经 `setParent` 刷新）。

接口/契约：

- `void markAsComponentRoot(float designW, float designH);`（仅 `designW/H` 有限且 `>0` 时置位；记录 `D`；初始外部 `R` 取 `D` 位置/尺寸；计算 `s_d`；调用统一刷新）。
- `bool isComponentRoot() const;`、`SSize getComponentDesignSize() const;`、`float getComponentDerivedScaleX/Y() const;`
- `SRect getLocalRect() const { return m_rect; }`：本地**设计**矩形（组件根 `w/h=D`；普通控件与 `m_rect` 相同）。
- `SRect getRect() override`：
  - 普通控件：`m_rect`（现状）；
  - 组件根：返回 `m_componentExternalRect`（外部 `R`，父局部坐标）。
- `ControlImpl::setRect(SRect rect)`（普通/组件根统一入口，P0-2 要求 2）：
  - **先判定组件根分支，再比较早退**：组件根比较 `rect` 与外部 `R`（`m_componentExternalRect`）；相等才 return；更新外部 `R`（含 percent 标记）、把本地 `m_rect.left/top = R.left/top`、保持本地 `m_rect.width/height = D`；重算 `s_d`；若 `s_d` 变化则刷新子树复合缩放，若仅位置变化（`s_d` 不变）跳过子树缩放刷新（P2 性能）仅更新位置；取消原 `if (m_rect == rect) return;` 对组件根的误判（R 从 `2D` 回到 `D` 必生效）。
  - 普通控件：保持现有 `if (m_rect == rect) return; m_rect = rect;` 行为。
- `ControlImpl::resized/moved`（P0-2 要求 3）：组件根走外部矩形语义——`resized(newRect)` 以新宽高更新外部 `R.w/h`（保持外部 left/top）并重算 `s_d`/刷新子树；`moved(newRect)` 更新外部 `left/top`；保持 D/R 不变量，禁止直接改本地设计 `m_rect.width/height`。普通控件保持现状。
- `ControlImpl::getContentRect()` / `getMarginedRect()`：改用本地 `m_rect`（设计矩形）计算，组件根返回 **D 内容/边距后矩形**（非外部 R）；`getContentDrawRect()` 仍用视觉 `getDrawRect()` 与复合缩放（含 `S`）计算（供自身绘制/裁剪）。公开 C++ 语义：组件根 `getRect()` 返回外部 `R`、`getContentRect/getMarginedRect` 返回本地设计坐标内容矩形；文档/测试说明。
- 复合缩放计算（统一）：
  - 普通控件：`m_xxScale = m_xScale × parentScale`（`derived=1`）。
  - 组件根：`m_xxScale = m_xScale × m_componentDerivedScaleX × parentScale`（`m_xScale` 为模板根自有 `t`）；Y 同理。
  - `getDrawRect()` 保持现有公式：根 `m_rect.width=D`、`m_xxScale=t×s_d×parentScale` → 视觉宽 `D×S = R×t×parent`；位置用 `m_rect.left=外部 R.left × parentScale`；后代 `getDrawRect` 位置用父 `getScaleXX()`（组件根已含 derived），尺寸由自身复合缩放（含父 `S`）得 `设计值×S`；无需额外 contentScale 字段。

#### 5.1.2 P0-1：`setParent` / detach-reattach 与子树传播闭环

- 统一私有入口 `refreshOwnCompositeScale(parentScaleX, parentScaleY)`：
  ```
  m_xxScale = m_xScale * (m_isComponentRoot ? m_componentDerivedScaleX : 1.0f) * parentScaleX;
  m_yyScale = m_yScale * (m_isComponentRoot ? m_componentDerivedScaleY : 1.0f) * parentScaleY;
  ```
- `ControlImpl::refreshScaleWith(parentXX, parentYY)`：调用上述公式写自身 `m_xxScale/m_yyScale`，然后对每个 `m_children` 调用 `child->refreshScaleWith(m_xxScale, m_yyScale)`。嵌套组件根收到父复合缩放作为 `parentXX`，再乘自己的 `t×s_d`，乘积自动成立。
- **`ControlImpl::setParent(Control* parent)`**：
  1. 保留现有上下文继承/渲染器继承/父指针设置；
  2. 计算 `parentXX = parent ? parent->getScaleXX() : 1.0f`（父为组件根时其 `getScaleXX()` 已含父 `t×s_d`；父为普通控件时为父复合缩放）；
  3. 对本控件调用 `refreshScaleWith(parentXX, parentYY)`（**含自身 derived 与整棵子树递归**），替换原先仅写自身 `m_xxScale = m_xScale × parent->getScaleXX()` 的实现。
  - 两条时序：
    - **解析/构造/`addControl` 阶段**：`setParent` 触发子树数值更新；`Label::recreate` 等受既有 `ControlImpl::isDeferredRecreate()` 守卫延迟，字体在 `create()`/后续 context 就绪时按最终复合缩放加载，不触发空上下文字体加载错误；父上下文未就绪时不调用渲染/资源接口。
    - **运行期 detach→reattach / target 部件重放**：`detach`（`removeControl`+`setParent(nullptr)`）以 `parentScale=1` 刷新自身与子树（组件根自身保留 `t×s_d`，后代去掉旧父缩放）；`reattach`（`addControl`→`setParent(newParent)`）以新父 `getScaleXX()` 再递归刷新；可见字体/文本重建、不可见置 `m_fontScaleDirty` 延后；`setParent` 幂等（parent 相同也刷新，支持被 reparent 后父链 scale 变化场景）。
  - 组件根/嵌套组件根/目标部件所有重挂载统一走该路径，无单独旁路。
- `setScaleX/Y`（P0-1/P1-3）：
  - 写入 `m_xScale/m_yScale` 前比较等值，相同直接返回；
  - 以当前父级复合缩放调用 `refreshScaleWith(parentXX, parentYY)` 刷新自身与整棵子树（同时修正原先自身 `m_xxScale` 未更新的缺陷）；
  - `convert`/`updateChildScale`：保留函数但委托 `child->refreshScaleWith(m_xxScale, m_yyScale)`（含 child 自身 derived），不再只写直接子 `m_xxScale`；新代码统一用 `refreshScaleWith`。
  - 非树成员（Button 状态 Actor/LuotiAni、Dialog 按钮、MenuPanel/MenuBar 子项、TooltipOverlay 等）现有 `refreshScaleWith` 重写均传入 `m_xxScale/m_yyScale`；组件根 `m_xxScale` 含 derived 后自动获得正确缩放；实施时逐项核对无遗漏。
- 测试闭环：§6 T7/T9/T10 增组件根 detach→reattach、嵌套组件根 reattach、父容器本身为缩放组件时子组件 reattach、target 部件重放后缩放保持、拷贝/赋值元数据保持。

#### 5.1.3 P0-2：双矩形审计清单与早退/缓存修正

**方案 A 下仅 `Panel` 模板根启用组件根双矩形状态**；其他类型的 `setRect` 早退/缓存不参与组件根双矩形判定（作为普通后代时 `m_rect` 即本地设计矩形，与 `getRect()` 一致），但仍逐类审计确认：

| 类/方法 | 现状风险 | 本 CR 处理 |
|---|---|---|
| `ControlImpl::setRect` / `resized` / `moved` / `getRect` / `getContentRect` / `getMarginedRect` | 组件根 `m_rect==rect` 早退会漏掉 R 从 `2D` 回 `D`；`resized/moved` 直接写本地 `m_rect` 破坏 D/R | 组件根分支先于早退处理外部 `R`；`resized/moved` 重定向外部 R；内部辅助改用本地设计矩形 `m_rect`；新增 `getLocalRect()` |
| `Panel`（首版唯一组件根类型） | `Panel::setRect` 调 `ControlImpl::setRect` 后 `reflowChildren()` 用 `getContentRect()`（若改虚 `getRect()` 会拿 R 重排内部）；`resolveChildPercentages` 已用 `m_rect` | 根 `m_rect.w/h=D`；`getContentRect()` 用 `m_rect` 得 D 内容区；`reflowChildren` 以 D 排；`resolveChildPercentages` 以 D 解析；外部 `getRect()`=R；`Panel::resized` 基类重定向外部 R 后以 D 重排；`clip-children` 沿用视觉 `getContentDrawRect()`（R×t） |
| `Actor::matchParentRect` | `Actor.cpp` 3 处直接 `getParent()->getRect()`；父为组件根 Panel 时拿到外部 R，自身再乘父 S 二次放大 | 改用 `getParent()->getLocalRect().width/height`（普通父=本地设计矩形；组件根父=D）；补 match-parent-rect 2× 组件根测试；`Actor` 作为后代其余沿用自身 rect 设计坐标 |
| `MenuBar`（`Menu.cpp:1422`） | `ControlImpl::setRect(0,0,getParent()->getRect().width,m_barHeight)` 同类父链尺寸读取 | 改为 `getParent()->getLocalRect().width`，普通父/组件根父均正确 |
| `Label` / `CheckBox`（含 `createCaption`） | `setRect` 有 `m_rect==rect` 早退；内部布局用 `getMarginedRect/getRect` | 方案 A 下非组件根：`m_rect` 即本地设计矩形，早退/缓存正确无需改；`getMarginedRect` 已改本地 `m_rect`；`createCaption` 用本地 rect；若未来方案 B 再改为比较外部 R |
| `Button` | `captionRect()`、`setRect` 用 `getRect`/`m_rect`；状态 Actor 非树 | 非组件根（Plan A）：`getRect`=本地设计 rect，`captionRect()` 等价 `getLocalRect`，正常缩放无需改双矩形；非树 Actor 随 `refreshScaleWith(m_xxScale)` 传播 |
| `EditBox` / `TextArea` / `ComboBox` / `NumericUpDown` | `EditBox::updateTextOffset` 用 `getRect`（未用变量）/`getContentDrawRect`；`TextArea` 多处以 `getRect()` 计算可用宽/行高/滚动/命中；`NumericUpDown` 有 `m_lastRect` 早退 | Plan A 非组件根：`getRect`=本地设计矩形，内部计算一致；`m_lastRect` 早退仅用于普通本地 rect，不涉及外部 R 丢失；`TextArea` 布局按设计坐标，外层 S 通过 `getScaleXX` 缩放字体/行距；`refreshScaleWith` 性能策略见 §5.1.6 |
| `Slider` / `Splitter` | `Slider` `m_lastRect` 早退；`Splitter` `m_lastRect` 早退 + linked 特判 | Plan A 非组件根：早退缓存正确（本地 rect 变化才更新）；linked 不缩放其子树布局；无需改双矩形 |
| `ScrollBar` / `ProgressBar` / `ColorPicker` / `TabControl` / `WinFrame` / `ListView` / `TreeView` / `StatusBar` | 内部布局多处读取 `getRect()` 计算自身子项/命中/滚动 | Plan A 非组件根：`getRect`=本地设计矩形，后代/内部子项坐标同设计空间，外层 S 统一缩放；无外部 R/D 差异。`WinFrame`/`ColorPicker` 等若未来 Plan B 需用 `getLocalRect` 审计 |
| `LuotiAni` / `ContextMenu` | `setRect` 直接把 rect 宽高写给帧 Actor / `m_menuPanel`；若作为组件根会与 derived 双重缩放 | Plan A **禁止**作为整体缩放根（非 panel 回退旧行为）；作为后代时父布局传入设计坐标，帧/panel 保持设计坐标并随父 S 缩放，无双重缩放；审计结论记录，后续方案 B 改为 `getLocalRect` |
| `Dialog` / `Popup` / `MenuPanel` / `MenuItem` / `TooltipOverlay` 等非树/浮层 | 非树成员缩放靠父 `refreshScaleWith`；菜单/弹窗定位换屏幕坐标 | 保持现有几何语义；组件根仅 Panel，内部这些控件作为后代由父 S 缩放；不做组件根双矩形 |
| 其余复合控件 `create`/内部自布局 | 读取 `getRect()` 用于定位内部子控件 | Plan A 非组件根时 `getRect()==本地设计矩形`，与 `m_rect` 相同，无双重缩放；在审计记录中逐项确认 |

补充要求：

- `ControlImpl::setRect` 对组件根分支位于任何 `m_rect == rect` 早退之前；
- 若未来选择方案 B 扩展非 Panel 根，必须按上表逐项将非 root 早退改为比较外部 R、内部自布局改 `getLocalRect()` 并补非 Panel 根测试；本 CR 不以“先通用再补测”方式实施。
- 测试必须覆盖：R 从 `2D` 拖回/`SetRect(D)` 生效（根 Panel）、Actor `match-parent-rect` 在 2× 组件根下不二次放大、MenuBar 子项宽度、普通/缩放根内部 `getRect` 与 `getContentRect` 差异断言。

#### 5.1.4 P0-3：圆角/边框/阴影统一缩放口径（Q2 已确认）

**单一缩放位置**：`ShadowSpec` 保持逻辑值（`resolveBoxShadowSpec` 设置 `spec.cornerRadius = m_cornerRadius` 不缩放）；`ShadowRenderer` 内部统一按复合缩放处理 `cornerRadius`：`cornerPx = clamp(spec.cornerRadius, 0, kMaxCorner) × min(scaleX,scaleY)`（`drawRectShadow` 缓存 key/inset/exact 判定、`drawProgrammatic`、`bakeRectTexture` 全部用同一 `cornerPx`；blur/spread/offset 沿用现有 `max(scaleX,scaleY)/scaleX/scaleY` 缩放）。不在调用方再次乘圆角，避免双重缩放。

`ControlImpl` 通用背景/边框（对所有 `scale` 控件统一生效，默认 `scale=1` 视觉不变）：

- `const float minS = std::min(getScaleXX(), getScaleYY());`
- 背景圆角填充：`radiusPx = m_cornerRadius * minS`；`m_cornerRadius <= 0` 保持 `fillRect`；`scale=1` 与原 `drawRoundRect(drawRect, m_cornerRadius)` 相同。
- 边框：
  - `radiusPx = m_cornerRadius * minS`；`borderPx = std::max(1.0f, minS)`；
  - 为保持 `scale=1` 视觉不变：当 `m_cornerRadius <= 0 && minS <= 1.0f` 时沿用现有 `drawRect(drawRect)` 路径；
  - 其余情况（有圆角或 `minS > 1` 的方形边框）统一调用 `drawRoundRect(drawRect, radiusPx, transparent, borderColor, borderPx)`（`RenderDevice::drawRoundRect` radius=0 支持 `lineWidth>1` 的 ringBand 方形描边；radius>0 原路径等效且线宽随缩放）。
  - 明确方形边框（radius=0）缩放路径即 `drawRoundRect(..., 0, ..., borderPx)`，不再依赖无宽度参数的 `drawRect()`。
- 阴影：按上段由 `ShadowRenderer` 内部统一缩放 `cornerRadius * minS`，调用方不乘。
- 非等比口径统一：圆角半径/边框线宽使用 `min(sx,sy)`；blur/spread/offset 保持既有 `max`/轴向缩放不变；注释写明。
- 影响回归：`test_cr_theme`、`test_cr_shadow_state`、`test_soft_shadow`、`test_cr_box_shadow_part`、scale 样例及新增视觉断言（scale=1 与基线像素/几何不变；scale=2 圆角/边框/阴影宽度=2×，无双倍）。

#### 5.1.5 P1-2：`HandleControl` 在 `t != 1` 与组件根下的自几何

- 新增内部 `ControlImpl::getRectScaleXX/YY()`：
  - 普通控件：`getScaleXX/YY()`（本地 rect 到视觉尺寸系数，含自身 scale × 父 scale）；
  - 组件根：`getScaleXX() / m_componentDerivedScaleX`（derived 无效回退 1）= `m_xScale × parentScale`，即外部 `R` 到视觉尺寸的系数（排除 derived）。
- `HandleControl::updateResize()`：
  - `m_startTargetRect = m_target->getRect()` 保留外部 `R`；`m_startScreenRect = m_target->getDrawRect()` 保留视觉矩形（`R×t`）；
  - `newScreen` 由屏幕拖拽更新后：`localLeft/Top = (newScreen.left/top - parentDraw.left/top) / parent->getScaleXX()`（父为组件根时其 `getScaleXX()` 含父 derived，映射父设计局部坐标）；`localWidth/Height = newScreen.width/height / target->getRectScaleXX/YY()`（普通控件=原公式；组件根得到外部 `R` 尺寸）；调用 `target->setRect(localRect)` → 组件根 `setRect` 重算 `s_d` 并刷新子树。
- `HandleControl::draw()` 自身矩形（P1-2）：
  - 不再使用 `m_target->getRect()` 直接设自身 rect；改为由 `targetScreen = m_target->getDrawRect()` 逆映射到父局部坐标：
    - `parent = m_target->getParent()`；`parentDraw = parent->getDrawRect()`；`psx=parent->getScaleXX(), psy=parent->getScaleYY()`；
    - `selfLeft = (targetScreen.left - halfHandle - parentDraw.left) / psx`；`selfTop = ...`；`selfW = (targetScreen.width + handleSize) / psx`；`selfH = ...`；`setRect(selfRect)`（自身本地缩放通常 1；HandleControl 自身置于父链时按既有 scale 语义）。
  - 这样 `t != 1` 时自身占位覆盖视觉 `R×t` + 手柄区，与 `updateHandleAreas(targetScreen)` 一致；`m_startTargetRect`/`m_startScreenRect` 在外部 R/视觉 R×t 下组合闭合。
- 手柄比例锁/Shift/边单轴仍由设计器交互层实现（Q3 确认）；引擎不新增修饰键/比例 API。

#### 5.1.6 P1-3：拖动性能与字体/布局刷新策略

- **等值/无变化跳过**：
  - `setScaleX/Y` 等值 early-return；
  - 组件根 `applyComponentExternalRect`/`setRect` 若 `(externalW, externalH)` 未变（仅位置移动或重复设置同尺寸），跳过 `refreshScaleWith` 整棵子树刷新，只更新位置字段（防止拖动移动/重复 setRect 触发字体刷新，P2 建议纳入）；
  - `ControlImpl::refreshScaleWith` 若自身与子树旧 `m_xx/m_yy` 均未变化可提前结束（仍保持递归正确）。
- **字体像素量化缓存（可见控件）**：
  - `Label`/`EditBox`（含 TextArea/ComboBox/NumericUpDown）维护 `m_loadedFontPixelSize`（按 `max(1, lround(baseFontSize * getScaleXX()))`）与已加载字体字号比较；`refreshScaleWith` 更新复合缩放后，若目标像素字号未变则跳过 `releaseFont()/recreate()`，仅做轻量 `updateTextOffset()`/布局坐标刷新；仅当量化字号变化时重建字体/文本缓存。
  - 不可见控件继续沿用 `m_fontScaleDirty` 延迟到可见第一帧；连续拖拽中每跨一个整数像素字号才重建一次，避免每帧重复 rasterize/分配。
- **TextArea 行缓存/滚动条**：
  - `TextArea` 在 `refreshScaleWith` 仅置 `m_scaleLayoutDirty=true`（数值复合缩放立即更新），将 `rebuildLines/updateHScrollBar/updateVScrollBar/ensureCursorVisible` 合并到下一次 `update()`（每帧最多一次）；`draw()` 若检测到 dirty 先 flush（保证直接 draw 路径也无滞后）。仅当字体像素字号或有效换行度量变化才实际重排；拖动结束后下一帧/最终 `update` 精确重建，`getScrollX/Y`、光标布局与行宽无漂移、输入光标不错位。
- **重建计数与性能断言**：测试用子类/内部统计计数（仅测试可见/内部静态计数）验证：
  - 连续 60 步小步 `SetScale` 中可见 Label/EditBox 字体重建次数 ≤ 量化字号档位变化次数（显著小于 60），且末次 `Update/Render` 后文本像素/度量与一次性设置最终 scale 一致无滞后；
  - TextArea 同帧多次 SetScale 仅一次行缓存重建；拖动结束滚动条范围/光标位置正确；记录 60 步拖拽耗时参考阈值（SDL3 Debug/Release 均无卡顿/崩溃，具体阈值实施时基准记录）。

### 5.2 `instantiateComponent` 展开与边界（P1-5）

#### 5.2.1 设计尺寸 `D` 解析与方案 A 判定

1. 从模板根 `templateJ[kJsonRect]` 读取 `D`：必须为对象，`w`,`h` 为 JSON number 且有限、`>0`（字符串百分比不作为设计尺寸）；`templateJ["type"]` 必须为 `"panel"` 才启用整体缩放。
2. 满足上述条件 → 走整体缩放路径（以下 5.2.2）；否则走旧路径（§4.4）：
   - 旧路径保持现有 `expanded["rect"] = instanceJ["rect"]` 后 `parseControl`，不标记组件根，不计算派生缩放；非 Panel 模板根记录一次诊断警告（`Platform::Log`），不崩溃；D 无效同样回退。
3. 不新增 JSON 字段；`templateJ["scale"]` 作为固有 `t` 保留（仅模板根自身 `scale` 参与；实例 JSON 的 `scale`/转发旧 `xScale/yScale` 不参与派生，见 5.2.3）。

#### 5.2.2 设计坐标解析与外部 `R` 覆盖时序

1. **解析期**：`expanded` 根 `rect` **保留模板根 `D`**（不先覆盖为 `R`），调用 `parseControl()`；`parsePanel` 的布局引擎/百分比/内部子控件创建均按 `D` 完成，根自身模板 `scale` 由 `parseCommonProperties` 记为 `t`。模板根 `rect.x/y` 不参与子项相对布局（Panel 布局用自身宽高/padding；子项坐标相对根原点）；外部位置在下一步由 `R.left/top` 统一决定，确保解析期/标记后子项设计坐标一致。
2. **标记与外部 `R`**：`parseControl()` 返回 `result` 后立即：
   - `result->markAsComponentRoot(D.w, D.h)`（仅 Panel）；
   - 解析实例外部 `R`（§5.2.3），调用统一 `applyComponentExternalRect(R)`：更新 `m_componentExternalRect/m_rect.left/top`、保持本地 `m_rect.w/h=D`、重算 `s_d`、刷新整棵子树缩放；若根为 Panel 且有布局引擎/百分比子项，`Panel::setRect` 路径再按 D 幂等重排/解析一次（结果不变，保证时序确定）；
   - **必须在 `registerNestedComponentRoot` / `applyComponentParts` 之前执行**，使后续部件设置 font-size/colors/placeholder 等按当前复合缩放生效。
3. **嵌套组件**：内层实例在展开时按自身 Panel 模板 `D_inner` 执行同样流程，其 `R_inner` 位于外层模板设计坐标；外层根刷新时 `refreshScaleWith` 将外层 `S` 传播到内层根，内层 `t×s_d` 再相乘。
4. **部件/字体继承/主题**：`parseLayout` 末尾 `resolveFontInheritance` 与 `applyPendingComponentParts` 使用当前复合缩放；`ApplyFontToControl` 后续加载字体以当前 `getScaleXX` 为准；测试确认最终字体无滞后（与直接设定最终 `R` 的度量/像素一致）。root recreate/reattach/reload 按 §5.1.2 保持。
5. **缺实例 `rect`**：`R = 模板根 D`（1:1，位置取模板根 x/y/0）；若模板根 `D` 也无效则走旧路径。

#### 5.2.3 实例 `rect` 与旧 scale 字段边界（P1-5）

- **实例外部 `R` 解析**（复用 `parseRect` 语义以避免新语法）：
  - `instanceJ.rect` 缺失或非 object → `R = 模板根 rect`（1:1，保留模板根 x/y；缺失归一 0），不报错（保持旧兼容）；
  - object：`x/y/w/h` 支持 JSON number 或百分比字符串（交给父布局 `resolveChildPercentages` 解析外部 R；组件根内部百分比始终按 D 解析）；缺失字段沿用 `parseRect` 补 0 并 `logWarn("rect missing field(s)")`；非 number/非 percent string 值按现有 `parseRect` 忽略补 0；
  - 数值特殊值：`NaN`/`Inf`/`-Inf`（来自 C++ 或非标准）一律视为无效 → 回退 `R = D` 并诊断；`w<=0` 或 `h<=0`（含缺失导致 0、负值）→ 不建立有效缩放：外部 `R` 回退 `D` 或保持 0 尺寸？本设计**统一回退 `R = D`（1:1）并诊断**，避免除零/负缩放；`x/y` 允许负坐标（有限数），不因位置负值回退；
  - 百分比 `R` 在父解析前无有效数值尺寸：派生缩放暂为 `1`；父 `resolveChildPercentages` 解析得到数值 rect 后经 `setRect` 更新外部 R 并重算 `s_d`（若解析结果宽高 `<=0` 则回退 `R=D` 诊断）；父无解析时保持设计 1:1。
- **`D` 内 `x/y` 与外部 `R.left/top` 覆盖顺序**：解析期只使用 `D.w/h`（及模板根 scale/padding/布局），解析完成后 `applyComponentExternalRect` 将 `m_rect.left/top` 设为 `R.left/top`；子项设计坐标不变，父布局/挂接读取外部 `R`。
- **旧 `xScale/yScale` 与新 scale/derived 关系**：
  - 当前 `instantiateComponent` 转发 `instanceJ` 的 `"xScale"/"yScale"` 键到展开 JSON，但各 parser 读取的是 `kJsonScale="scale"`、不消费 `xScale/yScale`，实际无效；本 CR 明确**忽略且不参与派生缩放**（保持现有行为，不引入新叠加）。
  - 实例顶层 `"scale"` 未被 `instantiateComponent` 转发（现状）；组件根自有 `t` 只取模板根 JSON `scale`。实例派生缩放由 `R/D` 自动给出，实例不能通过 JSON `scale` 覆盖；运行期需要调整仅经 API `SetControlScale`（对组件根写模板自有 `t` 并乘 derived，见 §5.3）。旧模板组件若依赖 `xScale/yScale` 转发的未消费行为不变。
  - 非组件实例的普通控件 JSON `scale` 语义完全不变。

#### 5.2.4 非 Panel 模板根说明与 validator

- `components.html` 明确首版整体缩放仅支持 `panel` 模板根；非容器根由设计器创建组件时自动用透明 `Panel` 包装；手写旧布局非 Panel 模板根运行期走旧行为回退（不缩放），不会崩溃。
- `LayoutValidator::validateComponentDefinitions` 对 `components.<name>.template.type != "panel"` 增加 **ERROR** 诊断（提示“组件模板根仅支持 panel；非容器根请包装透明 Panel”），使设计器/导出 strict 拦截未包装根；运行期 `LoadLayout` 不拒绝（旧布局兼容回退 + 一次警告）。既有运行时负例（`test_cr_component_root_panel` R19 等非 Panel 模板根 LoadLayout 不崩溃）保持通过；新增 validator ctest 负例覆盖非 Panel 模板根。
- 该规则不修改 declarative schema/part-types 字段契约，只属组件模板结构校验；需同步更新 validator ctest 数量与新负例。

### 5.3 运行期缩放 C ABI / Binding（P1-4）

- **C ABI**（`include/UICornerstoneAPI.h` / `src/UICornerstoneAPI.cpp`）：
  ```c
  /* 控件本地缩放（等价 JSON scale；组件根为模板根自有 t，会与 R/D 派生缩放相乘）。
     两轴原子校验 finite 且 >0；非法值返回 0 且两轴均保持旧值；成功刷新子树与派生字体/文本。
     Get 返回本地 m_xScale/m_yScale（组件根为 t，不是派生 s_d/复合缩放）；输出指针可为空。 */
  UICORNERSTONE_API int UICornerstone_SetControlScale(UIInstance instance, UIControlHandle ctl,
                                                      float scaleX, float scaleY);
  UICORNERSTONE_API int UICornerstone_GetControlScale(UIInstance instance, UIControlHandle ctl,
                                                      float* outScaleX, float* outScaleY);
  ```
  - `SetControlScale` 原子性：先校验两轴（finite 且 `>0`）再同时写入，任一非法返回 0 且不写任一轴；
  - `GetControlScale`：`instance/ctl` 无效返回 0；合法控件返回 1，`outScaleX/Y` 可空（分别按需写出本地 `m_xScale/m_yScale`）；组件根返回模板自有 `t`（默认 `(1,1)`），派生的 `s_d` 由 `GetRect` 与模板 `D` 推导，文档说明组合含义（`GetRect` 返回外部 R；`GetControlScale` 返回本地 t；复合视觉缩放需结合父级 `scale`/`s_d`，不提供新复合 getter）；
  - 成功写入后走统一 `refreshScaleWith` 子树刷新（§5.1.2）；等值 no-op。
- **C++ Binding**（`binding/include/Control.h` / `binding/src/Control.cpp`）：
  - `void SetScale(float scaleX, float scaleY);`
  - `void SetScaleX(float scaleX);` / `void SetScaleY(float scaleY);`
  - `float GetScaleX() const;` / `float GetScaleY() const;`
  - `SetScaleX/Y` 流程：若 `!IsValid()` 直接返回；调用 `GetControlScale(instance, handle, &curX, &curY)`，**Get 失败（返回 0）则直接返回，不调用 Set、不重置另一轴为 1、不部分写入**；成功则 `SetControlScale(instance, handle, x, curY)`（或 `curX, y`）；`GetScaleX/Y` 失败返回 `0.0f`。
- **DynamicApi / release 同步**：
  - `binding/src/DynamicApi.h` 增加 `fnSetControlScale`/`fnGetControlScale` 函数指针；`DynamicApi.cpp` 动态解析对应符号（缺失时指针为空，`SetScale*` 不动、`GetScale*` 返回 0；同批交付的新 DLL 提供符号，兼容旧 DLL 缺符号时安全 no-op）。
  - `release/` 同步更新的 `binding/include/Control.h`、`binding/include/UICornerstoneAPI.h`、`binding/src/*` 与 `release/binding/src`；`release/binding/include` 由 make_release 从核心 `include/UICornerstoneAPI.h` 复制。
  - `design/API_Mapping_Table.md` 新增 CR20261216001 行（C ABI 2 项 + Binding 4 方法，无 JSON/PropertyNames 字段）；`docs/appendix/capi.html`、`binding.html`、`README` 同步。
- **不新增运行时 `scale` 属性键**：不修改 `PropertyNames.h`、不新增 schema/part-types 字段（Q6 确认）。

### 5.4 幽灵端与普通容器实现边界（P1-1/P1-2）

- 设计器幽灵根（画布侧）：根幽灵以普通 Panel 逻辑 rect `D` + `Control::SetScale(t.x*s_d.x, t.y*s_d.y)`；`t` 来自模板根 JSON `scale`（缺省 1），`s_d = R/D`；模板根被透明 Panel 包装时由包装根承担 `t*s_d`，原模板根 `scale` 归属按包装规则读取；嵌套组件递归；`tickComponentGhosts` 更新实例尺寸时原地更新幽灵根 scale，不重建树。
- 引擎真实实例根：仅 Panel 模板根启用组件根元数据与派生缩放（§5.2），运行期/预览/导出与幽灵公式一致（`S=parent×t×s_d`）；`t=2` 场景在引擎 T5 与设计器 auto=2/auto=3 一致性断言覆盖。
- 普通容器路径：`HandleControl`/`SetRect`/布局引擎对普通 Panel 调用 `setRect` 走既有 `Panel::setRect` 语义（§3），不触发任何子控件缩放；仅当目标本身为组件根 Panel 时进入外部 R 派生缩放分支（`getRectScale` 换算）。普通容器内子组件因布局改变 `R_child` 时由子组件自身进入该分支。

## 6. 测试计划

新增引擎测试 `test_cr_component_instance_scale`（加入 `test/CMakeLists.txt` 与 README 测试列表），并补充既有组件/布局/视觉回归。

### 6.1 组件实例缩放核心

- **T1 1:1**：`R == D`；Panel 根 `getRect()==R`、`getDrawRect()==R`；子项位置/尺寸/字体/像素与基线一致。
- **T2 等比 2×（含圆角/边框/阴影）**：`D=200×120, R=400×240`；根 `getRect()==R`（C ABI `GetRect`）；根 `getDrawRect` 2×；子控件 drawRect 位置/宽高 2×；Label/EditBox 字号按复合缩放重建（测量/像素）；根与叶子圆角半径、边框线宽、阴影模糊/扩散/圆角按 §5.1.4 放大且**无双重缩放**（像素探针/几何断言）；命中边界（R 内命中、R 外不命中）。
- **T3 非等比**：`sx=2, sy=1.5`；子项位置/宽高分别按 X/Y 缩放；字体按现有 X 轴复合缩放口径；圆角/边框用 min 口径（§5.1.4）断言；外部 `getRect()` 精确为 `R`。
- **T4 嵌套组件**：外层 2×、内层 1.5× → 内层子项总视觉 3×；叶 part/嵌套 part 覆盖生效；内层根 recreate/重放后乘积保持。
- **T5 模板根自有 `scale=2`**：`R == D`、`t=2` → 根 `getDrawRect=R×2`、内容 `S=t×s_d=2`；外部 `getRect()`/父布局仍按 `R`；根命中按 `R×2`（Q1）；设计器幽灵/预览一致性断言（t=2 模板）列入 §6.2。
- **T6 外部布局**：h-flow/v-flow fixed/flex 按 R 占位/分配；anchor fill/stretch-x/stretch-y 改变 R 时内部重派生、普通锚点尺寸不变、sparse 保持；grid fr 分配更新 R；百分比父容器按父内容解析实例外部 R；`clip-children=true` 按视觉 R×t 裁剪；组件根内部百分比始终按 D（改变 R 不重排）。
- **T7 部件与生命周期（含 P0-1）**：
  - 叶 part colors/font-size/placeholder + `$root` colors/border-visible/box-shadow 在缩放实例下正确；
  - root recreate、嵌套组件根 recreate、detach→reattach、**父容器为缩放组件时子组件 reattach**、target 部件重放后缩放与字体保持/恢复；
  - 模板根 `D` 变化 reload：已有实例 `R` 不变重算 `s_d`；新实例缺省 `R=D`；
  - 拷贝/赋值组件根元数据保持（编译/行为断言）。
- **T8 旧数据与边界（P1-5/P0-4）**：
  - 模板根无 `rect`/非对象/`w<=0`/`h<=0`/非数字/非有限 → 旧行为覆盖根 R、缩放 1、不崩溃/不除零；
  - 非 Panel 模板根（Button/EditBox 等）运行期 LoadLayout 不崩溃、旧行为回退、无派生缩放；`LayoutValidator` 新负例（非 Panel 模板根）报 ERROR，合法 Panel 根布局 strict PASS；
  - 实例 `rect` 缺失/非对象 → `R=D`；部分字段缺失 → 补 0 诊断；负/非数/NaN/Inf → 回退 `R=D` 诊断；合法百分比矩形按父解析后重算 `s_d`；模板根 D 的 x/y 不参与子项设计布局、外部 R.left/top 覆盖时序正确；
  - 旧 `xScale/yScale` 转发不参与派生（行为不变）；实例 `scale` 不覆盖模板 `t`。
- **T9 运行期缩放 API（P1-4/P0-1）**：
  - C ABI `SetControlScale/GetControlScale` 与 Binding `SetScale/SetScaleX/SetScaleY/GetScaleX/GetScaleY` 成功路径/读回、本地 `t` 语义（组件根 Get=模板 t，不返回 derived/复合）；
  - 原子性：NaN/Inf/0/负任一轴非法返回 0 且两轴保持旧值；`SetScaleX/Y` 在 Get 失败/无效 handle 时不部分写入、不把另一轴重置为 1；Get 输出指针可空；
  - 等值重复 no-op（不触发字体重建）；普通控件子树 Label/EditBox/Button 状态 Actor/嵌套子项复合与字体即时刷新；组件根设置 `t` 与 `R/D` 相乘；detach-reattach 后按新父链刷新；多实例隔离；
  - DynamicApi 缺符号（旧 DLL）时 Set no-op/Get 返回失败安全；release binding 头/控制封装同步测试（`test_release_binding_probe` 或专用探针）。
- **T10 HandleControl 与性能（P1-2/P1-3）**：
  - 组件根拖动 SE/E/NW：修改外部 `R`，`s_d` 实时重算；R 从 `2D` 拖回/`SetRect(D)` 生效（早退修正回归）；
  - **`t=2` 场景**：手柄位置/自身 rect 覆盖视觉 `R×2` 区域，拖动/释放后外部 R 与视觉尺寸均正确；`m_startTargetRect/m_startScreenRect` 组合正确；
  - 普通容器拖动子项不缩放；
  - 性能/无滞后：连续多步小步 `SetScale`（含 Label/EditBox/TextArea）字体重建次数受量化字号档位约束、同帧多次 SetScale 仅一次行缓存重建、末次 `Update/Render` 文本度量/像素与一次性设置最终 scale 一致、TextArea 滚动范围/光标位置/输入光标无漂移、60 步拖拽耗时记录（无崩溃/卡顿，阈值实施时基准记录）；
  - 同尺寸重复 `SetRect`/仅位置变化不触发子树字体刷新（无变化跳过计数断言）。
- **T11 普通容器手柄拖动语义（§3）**：
  - absolute Panel：普通子项本地 rect 不变；百分比子项按新容器尺寸重算；子项字体/线宽/圆角/缩放值不变；移动容器原点子项整体平移；`clip-children` 裁剪随新外框；
  - h-flow/v-flow：fixed 保持尺寸位置重排、flex 按权重拉伸、字号不变；
  - grid：fixed/fr/auto 轨道重算、字号不变；
  - anchor：定位/拉伸/稀疏规则正确、字号不变；
  - 普通容器内子组件实例在 flow/grid/anchor/百分比导致 `R_child` 变化时按自身 `R_child/D_child` 缩放；absolute 不变则缩放不变；
  - 组件模板内普通容器随外层复合缩放视觉变化但不按外层 R 重排；
  - `Actor::match-parent-rect` 在 2× 组件根 Panel 下不二次放大（Actor 本地 rect=D、视觉=R）；MenuBar 子项宽度类似断言。
- **T12 回归**：
  - 既有 `test_cr_component_parts`、`test_cr_nested_component_parts`、`test_cr_component_root_panel`、`test_cr_part_type_expansion`、`test_cr_placeholder_color`、`test_layout`/`test_layout_advanced`、`test_handlecontrol`、`test_editbox`/`test_cr_textarea_cursor_newline`、`test_combobox`、`test_numericupdown`、`test_slider`、`test_cr_theme`、`test_cr_shadow_state`、`test_soft_shadow`、`test_cr_box_shadow_part` 等不降级；
  - 默认 `scale=1` 的既有形状/阴影/边框圆角像素与基线一致（scale 缩放补齐零回归）；
  - 新增测试后全量回归零失败；validator ctest 含新非 Panel 模板根负例通过；`layouts/*.json` strict PASS。

### 6.2 构建与设计器复验

- SDL3 Debug/Release 零警告；全量回归脚本 `bash testing_scripts/run_regression.sh`；validator ctest（原 65 + 新增 ≥1）；`layouts/*.json` 与导出 fixture `--strict` PASS。
- 设计器侧联调（交付后）：`Temp/Comp_Part testing.csd`/模板实例拖动手柄等比、Shift 非等比、边手柄单轴；嵌套/模板根 `t=2` 幽灵与预览/运行期像素/几何一致；导出不新增字段且 strict PASS；Debug/Release 重建零警告；拖拽过程无性能卡顿/字体滞后；同步 `control-testing.md` 视觉验收项。

## 7. 文档与截图计划

- `docs/advanced/components.html`：
  - 新增“组件实例固有设计尺寸与整体缩放”小节：`D`/`R`/`s_d`、`R == D` 1:1、嵌套缩放相乘、模板根自有 `scale=t`（`S=parent×t×s_d`，视觉/命中 `R×t`、父布局 `R`）、旧模板根无 `rect` 回退且不会自动缩放、首版仅 `panel` 模板根（非容器根透明 Panel 包装）、parts/事件/主题语义不变；
  - 明确对比普通容器：普通容器手柄拖动不缩放子项。
- `docs/controls/panel.html` + `docs/appendix/declarative-syntax.html` 布局小节：
  - 普通容器尺寸变化语义（absolute/百分比/flow/grid/anchor）、不自动缩放字号/线宽/圆角、`clip-children`、子组件实例自缩放；`scale` 键说明补 `getRect` 布局矩形不变、内容按复合缩放及通用圆角/边框/阴影缩放口径（默认 scale=1 不变）。
- `docs/appendix/capi.html`、`binding.html`：新增 `SetControlScale/GetControlScale` 与 Binding `SetScale/SetScaleX/SetScaleY/GetScaleX/GetScaleY`，示例说明 `GetRect`（外部 R）+ `GetControlScale`（本地 t）+ 派生视觉含义、非法输入/缺符号行为。
- `docs/appendix/properties.html` / `declarative-syntax.html`：补交叉引用；不新增属性/schema 字段；`properties` 说明通用圆角/边框/阴影缩放口径。
- 可复现截图计划：布局 `docs/assets/controls/layouts/components-instance-scale.json`，由与同批 Release DLL 构建的 `testing_scripts/manual_shots.cpp` 实际引擎渲染，展示 `R=D` vs 等比 2× vs 非等比/嵌套与普通容器对照（含 `t=2` 可选）；截图更新按用户手册截图规范执行。
- `README.md` 功能特性与可用测试列表；`design/API_Mapping_Table.md` 新增 C ABI/Binding 行（无 JSON/PropertyNames/schema 变化）。

## 8. 兼容性、风险与实施顺序

### 8.1 兼容性与风险

- **现有组件视觉变化**：`panel` 模板根且 `R != D` 的已有组件实例将从“根变大、内部不缩放”变为整体缩放（本 CR 目标）；`R == D` 无变化；旧模板根缺 `rect`/非 Panel 根保持旧行为不缩放（文档明确）。需设计器复验主布局/`Comp_Part testing.csd` 并确认无依赖旧“只改根”行为。
- **非 Panel 模板根范围（方案 A）**：仅 Panel 模板根启用；非 Panel 根运行期旧行为回退，validator ERROR 提示包装透明 Panel；现有运行时负例不影响。
- **通用圆角/边框/阴影缩放补齐**：仅按 §5.1.4 单一口径（ShadowRenderer 内部缩放 cornerRadius、ControlImpl background/border minS 公式、radius=0 走 drawRoundRect 带宽度）；默认 `scale=1` 视觉不变需像素/回归锁定；对既有 `scale` 控件生效，列入回归。
- **性能**：量化字体缓存 + TextArea 帧内合并 + 等值/位置-only 跳过子树刷新；不可见延迟重建；测试断言重建计数与最终无滞后；后续若仍高可再优化字体缓存复用。
- **主题/容器查询**：组件根内部布局/容器查询使用设计局部矩形 D；外部 R 只影响视觉/父布局占位；与 v1.0 设计一致。
- **API 交付同步**：DynamicApi、binding 源、release binding/include、文档同批更新；旧 DLL 缺符号时安全 no-op/Get 失败。

### 8.2 实施顺序（评审通过后）

1. `ControlImpl` 双矩形字段/接口、组件根 `setRect/resized/moved/getRect/getLocalRect`、`getContentRect/getMarginedRect` 本地设计矩形、统一 `refreshScaleWith` 含 derived、`setParent` 递归刷新/拷贝赋值、`setScaleX/Y` 递归刷新、`getRectScale`、P0-3 圆角/边框/阴影缩放与 Actor/MenuBar 父链本地矩形修正；基础测试 T9/T10 边界。
2. `instantiateComponent` Panel 根 D 读取/设计坐标解析/组件根标记/外部 R 应用/嵌套与旧路径回退；validator 非 Panel 根 ERROR 与负例；测试 T1–T8。
3. `HandleControl` 换算/自几何与普通容器语义回归（T10/T11）；性能策略（字体量化缓存/TextArea 帧内合并/跳过无变化刷新）与计数/耗时断言。
4. 新 C ABI + Binding（含 DynamicApi/release 同步）；完整 Debug/Release 测试、全量回归、validator ctest/strict；文档/截图/API_Mapping/README；交付 Release 与设计器联调。

## 9. 评审意见闭环与开放问题答复

### 9.1 P0/P1 闭环索引

| 评审项 | 修订位置 / 处理 |
|---|---|
| P0-1 setParent/detach-reattach/拷贝 | §5.1.1 字段+拷贝赋值；§5.1.2 统一公式与 `setParent`→`refreshScaleWith` 整树、解析期/运行期时序、detach/reattach；§6 T7/T9 |
| P0-2 双矩形审计/早退/缓存 | §5.1.1 `setRect` 先外部分支再早退、`resized/moved` 重定向；§5.1.3 逐类审计表（含 Label/Button/CheckBox/EditBox/TextArea/ComboBox/NumericUpDown/Slider/ScrollBar/ProgressBar/ColorPicker/TabControl/WinFrame/ListView/TreeView/StatusBar/Splitter/LuotiAni/ContextMenu/Actor/MenuBar/浮层）；Actor/MenuBar 父链改 `getLocalRect`；§6 T7/T10/T11 |
| P0-3 圆角/边框/阴影单一口径 | §5.1.4：ShadowSpec 逻辑值，仅 ShadowRenderer 内部乘 `min(sx,sy)`；ControlImpl 背景/边框 minS 公式；radius=0 且 scale>1 走 `drawRoundRect(...,0,...,borderPx)`；scale=1 原路径不变；§6 T2/T3/T12 |
| P0-4 非 Panel 根范围 | §1.2/§4.4/§5.2.1/§5.2.4：方案 A，仅 `panel` 模板根启用整体缩放，其他根旧行为回退 + 文档/validator ERROR 说明；§6 T8/T12 |
| P1-1 幽灵 t×s_d | §4.3/§5.4/§6 T5/§6.2：幽灵根 `SetScale(t×s_d)`，读取模板根 scale 缺省 1，嵌套递归，t=2 幽灵/预览一致性断言 |
| P1-2 HandleControl t≠1 自几何 | §5.1.5：`getRectScale` 换算外部 R；`draw()` 由 target `getDrawRect()` 逆映射父局部 rect；`m_startTargetRect/m_startScreenRect` 说明；§6 T10 t=2 |
| P1-3 拖动性能/字体刷新 | §5.1.6：等值/同尺寸位置跳过；量化字体像素缓存；TextArea 帧内合并/结束精确重建；计数/耗时/无滞后断言；§6 T10 |
| P1-4 API/Binding 细节 | §5.3：两轴原子校验、Get 本地 t 语义/可空输出、SetScaleX/Y Get 失败不部分写/不重置 1；DynamicApi/release/API_Mapping/文档；§6 T9 |
| P1-5 instantiateComponent 边界 | §5.2.2/§5.2.3：D/R 缺省/部分/非法/NaN/Inf/负数/百分比/非对象处理、D x/y 与 R 覆盖时序、旧 xScale/yScale 与实例 scale 关系；§6 T8 |
| P2 建议 | §5.1.6/§5.1.1 同尺寸仅移动跳过子树刷新、不可见延迟；§5.1.3 `getContentRect/getMarginedRect` D 语义文档/测试；§6 T12 加入 `test_cr_placeholder_color` 与 shadow/theme/scale 回归；截图 `manual_shots` 与同批 Release DLL；§4.4/§8.1 旧模板缺 rect 不自动缩放说明 |

### 9.2 开放问题答复落定

1. **Q1**：确认 `S = parentScale × t × s_d`，根视觉/命中 `R × t`（`t=1` 即 `R`），外部 `getRect()/父布局占位` 恒 `R`；幽灵端同步 `t × s_d`（P1-1）。
2. **Q2**：确认统一补齐圆角/边框/阴影缩放对所有 `scale` 控件生效，按 P0-3 单一位置与 radius=0 路径；`scale=1` 视觉不变。
3. **Q3**：确认角手柄等比/Shift/单轴由设计器交互层实现；引擎 `HandleControl` 保持矩形语义并修正 `t != 1` 自几何（P1-2）。
4. **Q4**：确认普通 absolute 容器百分比子项按 `resolveChildPercentages()` 重算；组件根内部百分比按 D；外部父容器百分比按实例外部 R。
5. **Q5**：定稿 **方案 A**：首版仅 `panel` 模板根启用整体缩放；其他根旧行为回退并文档/validator 说明。
6. **Q6**：接受 `UICornerstone_SetControlScale/GetControlScale` 与 Binding `SetScale/SetScaleX/SetScaleY/GetScaleX/GetScaleY`；不新增运行时 `scale` 属性键/PropertyNames/schema。


## 10. 实施与验证记录（2026-12-16）

### 10.1 实施落点

- **双矩形与缩放传播（P0-1/P0-2/P1-2）**：`ControlImpl` 新增组件根元数据（D/R/derived）与 `getLocalRect/getRectScale/exact setRect/resized/moved/applyComponentExternalRect/markAsComponentRoot`；`setParent` 统一 `refreshScaleWith(parentScale)` 刷新自身及整棵子树；`setScale/setScaleX/Y` 统一整树刷新并支持等值 early-return；拷贝构造/赋值显式复制组件元数据并按空父链刷新；`Actor::matchParentRect`、`MenuBar` 与 Splitter 父链尺寸读取改用 `getLocalRect()`；`getContentRect/getMarginedRect` 使用本地设计 `m_rect`；`clip-children` 补齐声明式解析。
- **圆角/边框/阴影（P0-3）**：`ShadowSpec::cornerRadius` 保持逻辑值；`ShadowRenderer` 在 `drawProgrammatic`、`bakeRectTexture`、`drawRectShadow` 的 cornerPx/cache key/inset/exact 统一乘 `min(scaleX,scaleY)`；`ControlImpl` 背景圆角/边框线宽按 `minS` 缩放，radius=0 且 `minS>1` 走 `drawRoundRect(...,0,...,borderPx)`；scale=1 保留旧视觉路径。
- **组件展开（P0-4/P1-5）**：`LayoutParser::instantiateComponent` 仅对 `panel` 模板根 + 有限正数 `D` 启用；解析期保留模板 D、外部 R 复刻 `parseRect` 语义（缺失/非对象、部分字段、负/非数/NaN/Inf、百分比标记保留）；非 Panel/无效 D 旧路径回退并一次警告；标记并应用 R 后再注册 nested root/应用 parts；`LayoutValidator` 对非 Panel 模板根报 ERROR（提示透明 Panel 包装）。
- **运行期 API（P1-4）**：新增 `UICornerstone_SetControlScale/GetControlScale`（两轴原子校验、Get 本地 `m_xScale/m_yScale`、输出可空）；Binding 新增 `Control::SetScale/SetScaleX/SetScaleY/GetScaleX/GetScaleY`（Get 失败/无效 handle 不部分写、不重置另一轴）；`DynamicApi` 动态解析两个新符号，旧 DLL 缺符号 Set 安全 no-op / Get 返回 0；release binding 源/头同步。
- **拖动性能（P1-3）**：Label/EditBox 维护量化像素字号缓存 `m_loadedFontPixelSize` 与加载计数，仅量化字号变化才重载字体；同像素缩放只轻量刷新布局/文本缓存；不可见延迟 dirty；TextArea 缩放行缓存/滚动条合并到 update/draw 单次 flush（`m_scaleLayoutDirty`/计数）；组件根同尺寸仅移动/重复 SetRect 不触发子树字体刷新。

### 10.2 验证结果

- 新增 `test/test_cr_component_instance_scale.cpp`：覆盖设计 §6 T1~T12（1:1、等比2×、非等比、嵌套、模板根 `t=2`、外部 flow/anchor/grid/百分比布局、parts/生命周期/拷贝赋值、旧数据与非 Panel 回退、C ABI 原子/本地 t、HandleControl 普通与 `t=2` 拖动、量化字体/TextArea 帧内合并/耗时、普通容器不缩放/Actor/MenuBar/clip-children、像素探针）：Debug **143/143**。
- `test_release_binding_probe`（release/binding/include + Binding 封装/缺少符号）：Debug **15/15**。
- `test_cr_component_root_panel` / `test_cr_placeholder_color` 等既有专项回归通过；validator 新增负例 `tools/tests/bad_component_template_non_panel.json`，ctest **66/66**；新增截图布局 `docs/assets/controls/layouts/components-instance-scale.json` strict PASS 并生成 `docs/assets/controls/components-instance-scale.png`。
- Release 验证：SDL3 Release 构建零新增警告；新增测试 `test_cr_component_instance_scale` Release **143/143**，`test_release_binding_probe` Release **15/15**；全量回归 **111 OK / 0 FAILED**；validator ctest **66/66**；Release strict PASS。
- 交付哈希：DLL `d3cd42edb7c118383218d4d1f327489822844aecbf954ecc62e25b99d38554c8`；validator `c3f7c49065634aed363d28e30f378bb7634d2453b877ca286ad3d821be42fb33`；schema `01c47919d90030c67d54ba316260b9e80c430e9b68114c10a905f467de57bafd`；part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`；part-types schema `3123d6efe2b5ef62c83a4250518655131113b54d70c6e224f19dd1465f325eac`；PropertyNames `fef8b853e481045a786a57e9377e02abcdf10630ab49e173cffbdabdbc35067c`（后四项与基线一致，无字段变化）。release 与设计器 `subModules/UICornerstone/` 已同步（保留子模块根 LICENSE/README 与 .git 元数据）；设计器项保持 open 待联调复验，引擎项 closed。


## 11. CR16001-CR1 返修记录（2026-12-16）

### 11.1 检视问题与修复

- **根因**：`TextArea::refreshScaleWith()` 标记 `m_scaleLayoutDirty=true` 后，`TextArea::update()` 无条件调用 `flushScaleLayout()`；不可见时 `EditBox::update()` 不加载新字号字体，flush 却清除 dirty 并用旧字体重建换行行缓存/滚动范围；恢复可见并加载新字体后原 `getFont() != m_lastFontForLineHeight` 分支仅刷新行高/滚动条而不重建 `m_lines`，且 `m_lastTextForRebuild == m_text` 阻止再次 rebuild，导致 word-wrap 换行与滚动范围陈旧。
- **EditBox 字体就绪/重试**：新增 `getCurrentFontPixelSize/isFontLoadedForCurrentScale/ensureFontLoadedForCurrentScale`；`EditBox::update()` 在可见且 `m_fontScaleDirty || m_fontLoadPending` 时统一走 `ensureFontLoadedForCurrentScale()`（renderer/provider 暂不可用保持 pending 重试；资源就绪但加载失败才置 retryBlocked）；可见 `refreshScaleWith()` 同口径确保按当前复合缩放加载；隐藏缩放继续仅置 `m_fontScaleDirty` 延后。
- **TextArea flush/update**：`flushScaleLayout()` 在 `!m_visible`、解析期 `isDeferredRecreate()`、或 `!isFontLoadedForCurrentScale()` 时返回且保留 `m_scaleLayoutDirty`，禁止用旧字体重建；`TextArea::update()` 检测 `getFont() != m_lastFontForLineHeight`（含可见后延迟加载/重试成功）时，若不可见或字体未就绪则保留 dirty，否则执行完整 `refreshLineHeightFromFont + rebuildLines + m_lastTextForRebuild 更新 + updateVScrollBar + updateHScrollBar + ensureCursorVisible` 并清 dirty；非字体切换路径由 `flushScaleLayout()` 合并一次。
- **非阻塞观察对齐**：`UICornerstone_GetControlScale` 增加 `instance->destroying` 检查与 Set 对齐；`Panel::resolveChildPercentages` 的非法百分比 R 回退日志按组件根弱引用缓存去重，只记录一次。

### 11.2 回归与交付

- `test_cr_component_instance_scale` 新增 CR1 回归：隐藏 `word-wrap=true` 长行多行 TextArea 缩放后多帧 update 保持 dirty/零重建；恢复可见加载 24px 字体后恰好一次完整重建；provider 延迟恢复期间保持 dirty/零旧字体重建、恢复后一次重建；行列缓存、滚动条、光标布局指标与渲染像素均与可见一次性缩放一致；另断言 destroying 实例 Get/Set 返回 0。Debug/Release **154/154**。
- `test_release_binding_probe` Debug/Release **15/15**；全量回归 **111 OK / 0 FAILED**；validator ctest **66/66**；Release strict PASS；截图布局 strict PASS（截图不变）。
- 交付哈希：DLL `8ce5fb5461d2930b943209efec3627e669b5d632473a967c2c985d2b31c6f6dc`；validator `d149b21776230abb032b9e1aa56cbeb649ef556932f81d5c1e586527021d140d`；schema `01c47919d90030c67d54ba316260b9e80c430e9b68114c10a905f467de57bafd`；part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`；part-types schema `3123d6efe2b5ef62c83a4250518655131113b54d70c6e224f19dd1465f325eac`；PropertyNames `fef8b853e481045a786a57e9377e02abcdf10630ab49e173cffbdabdbc35067c`（后四项与基线一致，无字段变化）。release 与 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已同步（LICENSE/README/.git 保留）。
- CR 状态：引擎项 **closed**（CR16001-CR1 修复并重新交付）；2026-12-20 设计器实现、联调复验与用户视觉验证通过，设计器项 **closed**；双方 closed，CR20261216001 闭环（详见 §12）。未提交/未推送。

## 12. CR 闭环记录（2026-12-20）

- **设计器实现与联调复验通过**：设计器按本设计完成组件实例整体缩放——`CanvasPane::buildGhostNode` 对幽灵根按模板根 `D` 建逻辑 rect 并 `SetScale(t × s_d)`（嵌套递归）；`updateComponentGhostRoot`/`tickComponentGhosts` 在实例 `R` 变化时原地更新幽灵根 rect/scale（不重建树），仅模板/props/parts 变化才重建；模板根 `D` 编辑后已有实例保持 `R` 并按新 `D` 重算 `s_d`，新放置实例默认 `R = D`；非 `panel` 模板根统一包透明 Panel。角手柄默认锁当前宽高比、按住 Shift 自由非等比，边手柄单轴，网格吸附保持比例与锚定对缘；普通容器仍为既有自由 resize、不缩放子控件。
- **设计器验证**：Debug/Release 重建零警告；auto=2 Debug/Release **885/0**（含 28 项 CR16001 新断言：非 panel 根包装、幽灵 2×/非等比/`t=2`/嵌套/tick 原地更新、模板 D 变化重算与新实例默认 `R=D`、导出无新字段、角手柄等比锁/Shift 自由/边单轴/网格吸附/探针兜底/普通容器不锁）；auto=3（`preview component scale 2x OK`、`preview component template t=2 OK`、`preview nested component scale OK` + `REPORT-OK`）Debug/Release 通过；导出 fixture `selftest_cr16001_scale_export.json` 与 `layouts/main_layout.json` 经交付 validator `--strict` PASS；导出不新增字段（实例 `rect=R`、模板根 `rect=D`）。
- **状态闭环**：2026-12-20 用户视觉验证通过，设计器项 **closed**；引擎项 **closed**（CR16001-CR1 已返修并交付，DLL `8ce5fb5461d2930b943209efec3627e669b5d632473a967c2c985d2b31c6f6dc`、validator `d149b21776230abb032b9e1aa56cbeb649ef556932f81d5c1e586527021d140d`，`release/` 与设计器 `subModules/UICornerstone/` 已同步一致）。
- **归档门禁**：设计器项与引擎项均 closed，满足归档条件；2026-12 当前月清单 `requirements/UICornerstone_配合修改清单_2026-12.md` 与本文档保持归档终态。未修改源码、未重新交付、未提交/未推送。
