# UICornerstone v1.3.0 发布说明

- **版本**：v1.3.0
- **发布日期**：2026-12-01
- **Git tag**：`v1.3.0`（提交 `fb4f2d55fce8576b6e55ab8c38f8c64da3c4fc2b`）
- **发布 DLL SHA256**：`ca6006fa6a490dad194f959d2569347d149e444be1594a8ea260b2e1b924fca1`

---

## 1. 版本概览

v1.3.0 是自 v1.2.0 以来的增量版本，重点包括：

- 通用 Tooltip 体系（截断提示、主题 padding、子视口合成、控件级 `tooltip`、显示前 Provider）；
- 声明式槽控件标准加载器（26 类可放置控件、菜单槽、深度限制与诊断）；
- ContextMenu/MenuItem 运行期 `leadingControl`；
- Tab/Status 槽运行期交互标志 `leadingInteractive`（C ABI + Binding）；
- ColorPicker 当前颜色读回（`GetColor`/`GetString("color")`/`SetColor("color")`）；
- 主题布尔声明、复合控件 caption 文字阴影转发；
- 内嵌 Label schema、TreeView 行内编辑器、Shape 图元裁剪；
- DestroyControl 子树 id 清理、Provider 边界修复、ContextMenu 尺寸/位置修复；
- 用户手册、Schema、API 映射与测试同步（全量回归 87 OK / 0 FAILED）。

---

## 2. 主要新能力

### 2.1 通用 Tooltip 体系

- 截断文本自动提示（TreeView/ListView/ComboBox/Tab/Status/Menu/Button/CheckBox/Label）；
- 主题 `.tooltip { padding }` 真正生效：默认 8/6，支持 number / `"v h"`（上下 左右）/ `"t r b l"` / 对象 `{left,top,right,bottom}`；
- 子视口合成：根级帧号门控 + `RenderOverlays()` 统一补画，跨 Canvas/Popup 不再被遮挡；多视口宿主需调用 `RenderOverlays()`；
- 控件级通用属性 `tooltip`（JSON / `SetString` / `GetString`），空串回退自动截断提示；
- 显示前 Provider：`UICornerstone_SetTooltipProvider` + Binding `SetTooltipProvider`（Keep/Replace/Suppress；延迟与遮挡门控之后调用，同候选缓存，回调内重入保护）；
- 实例开关/延迟/最大宽度：`SetTooltipEnabled/Delay/MaxWidth`、`DismissTooltip`；
- 详见 [Tooltip 主题](../theme.html)、[C ABI 附录](../appendix/capi.html)、[Binding 附录](../appendix/binding.html)。

### 2.2 声明式槽控件与菜单槽

- 统一 `parseSlotControl` 标准加载器：TreeView 行内编辑器、ListView 列/行 leading、Tab/Status/菜单槽等；
- 槽 JSON 支持任意已注册控件 + `id`/`events`；嵌套深度限制（默认/根级 `max-nest-depth`）与非法类型诊断；
- 菜单槽（MenuBar/ContextMenu）接入与截图补齐；
- 专项测试 `test_cr_slot_controls` 79/79；设计器属性面板/能力枚举/槽编辑已联调。

### 2.3 ContextMenu / MenuItem leadingControl

- 新增 `UICornerstone_MenuItemSetLeadingControl` / `MenuItemSetLeadingGap` + Binding；
- 所有权/借用语义、失败回滚、焦点子树清理、`SetPtr` 同实例预校验；
- 菜单项 gap 默认 6，参与布局；
- 专项测试 `test_cr_menu_item_leading` 71/71。

### 2.4 Tab / Status 槽运行期交互标志

- 新增 `UICornerstone_TabSetTabLeadingInteractive(tab, index, interactive)`；
- 新增 `UICornerstone_StatusBarSetItemLeadingInteractive(bar, id, interactive)`；
- `interactive != 0` = 声明式抑制（Tab 命中不切页、Status 命中不触发段事件）；`0` = legacy；
- 仅已挂载槽生效；Tab 用索引、Status 用 id（首匹配）；替换槽复位 legacy；
- 错误实例/失效句柄返回 0 且不触发 Debug 断言；
- 专项测试 `test_cr_leading_interactive` 22/22。

### 2.5 ColorPicker 颜色读回

- `getColorProperty("color")` / `getStringProperty("color")`（大写 `#RRGGBBAA`）/ `setColorProperty("color")`；
- `SetString("color", hex)` 接受 1..8 位（6 位补 FF、alpha 保留）；程序化写入不触发 `color-changed`；
- 非法 hex 返回 0 且不修改颜色；读回为“当前显示色”，已提交语义以 `color-changed` 为准；
- 专项测试 `test_cr_colorpicker_readback` 17/17。

### 2.6 主题布尔与文字阴影

- 主题 JSON 布尔（`shadow`/`border-visible` 等）走 `setBoolProperty`；`true/false` 字符串同样支持；`"0"/"1"` 仅对已知布尔键消歧；
- 状态规则中的非状态感知布尔忽略并诊断；布局显式布尔优先（白名单采集，排除 `playing` 等副作用键）；
- 复合控件 Button/CheckBox/ProgressBar/Slider/ColorPicker 的 `shadow`/`shadow-offset-x/y`/`text-shadow-blur`（0..64）宿主持久化，懒建/重建恢复；内嵌 `caption-label.shadow.blur` 走宿主通道；
- 专项测试 `test_cr_theme_bool` 16/16、`test_cr_caption_blur` 24/24。

### 2.7 内嵌 Label / TreeView 行内编辑器 / Shape clip

- `caption-label` schema 与递归属性（Button/CheckBox），内嵌字段优先；
- TreeView 行内编辑器控件（布局/宽度/间距/对齐/行高），点击派发与单父/外行规则；
- Shape 图元绘制裁剪到控件 rect（`clip`）；
- 相关测试与手册同步。

### 2.8 修复与质量

- `DestroyControl` 清理控件及被销毁子树的 id 映射；`GetControlId` 对失效/重复销毁句柄返回空串且 Debug 不触发断言；`RemoveChild` 保活保留 id；
- Tooltip Provider：回调内 Dismiss 跨帧保持隐藏、候选离出/切换清缓存、极端 padding 钳制值回写浮层；
- ContextMenu 外框随 MenuPanel 内容同步、显式 SetRect 不被 Centered 重置；
- 柔光阴影声明式状态 + 主题 `:hover`；
- SDL3 历史 4 项回归失败清零。

---

## 3. 兼容性与升级注意

- **DLL / C++ Binding / 宿主建议同批配套**：本版本 C ABI 仅新增符号（Tooltip Provider、leadingInteractive），既有结构体尺寸/语义未变；旧 DLL + 新 Binding 时新方法降级返回 false。
- **Tooltip 默认开启**：全屏/演示模式可用 `SetTooltipEnabled(0)` 关闭。
- **主题文字阴影**：`text-shadow` 颜色 alpha>0 不自动启用，需显式 `shadow: true`；状态规则中的布尔声明会被忽略并诊断。
- **ColorPicker**：`SetString("color", 非法 hex)` 返回 0 且不修改颜色（原静默返回 1）；需要“已提交色”的宿主继续监听 `color-changed`。
- **DestroyControl**：现在会清理被销毁子树 id；`RemoveChild` 保活仍保留 id；失效句柄查询返回空串、重复销毁安全 no-op。
- **CABI 槽默认交互**：新增挂载仍为 legacy（`leadingInteractive=false`）；声明式解析为 true；CABI 宿主需显式调用 setter 获得声明式抑制。
- **多视口 Tooltip**：宿主必须按推荐帧序调用 `RenderOverlays()`；子视口未渲染时其 Tooltip 不补画（预期）。
- raylib 为单窗口架构，多实例渲染需按 `MULTI_WINDOW` 能力位条件化；raylib 不支持字体样式、SFML 不支持置顶。

---

## 4. 已知问题

- 当前全量回归基线：**87 OK / 0 FAILED**（v1.2.0 的 4 项历史失败已清零）。
- Tooltip：无 getter 读取当前候选/Provider 结果；多视口需按约定帧序；极端半透明浮层在单视口 + Popup 相交时允许一次重绘叠加（像素最终正确）。
- ColorPicker：未提供 `color-committed` 只读属性；表达式模式与 `color` 独立。
- Tab/Status 槽：`leadingInteractive` 无 getter，按行为断言；Tab 换序后需按新索引重设。
- ContextMenu V1 仍不支持嵌套子菜单/逐项 icon 的声明式配置；HandleControl V1 不支持右键菜单。
- 用户手册截图探针布局包含 `_states` 等元数据，直接 `validate_layout --strict` 需先剥除；运行时布局均通过 strict。

---

## 5. 验证

- 三后端核心构建通过：SDL3 / SFML / raylib；
- 全量回归：**87 OK / 0 FAILED**；
- 专项测试：槽控件 79/79、Tooltip 49/49、MenuItem leading 71/71、caption 柔光 24/24、leadingInteractive 22/22、ColorPicker 17/17、主题布尔 16/16、DestroyControl 11/11；
- `layouts/*.json` 全部 `validate_layout --strict` PASS；Release 头文件检查 PASS（772 常量）；
- 发布包 247 文件 / 约 62 MB；Release DLL 与设计器 `subModules/UICornerstone` 同步，SHA256 一致；
- 设计器联调：Tooltip/主题 padding/Provider、ColorPicker 读回、主题布尔、caption 柔光、槽交互标志均通过。

---

## 6. 相关文档

- [用户手册首页](../index.html)
- [主题样式](../theme.html)
- [拖拽框架](../advanced/drag-drop.html)
- [C ABI 附录](../appendix/capi.html)
- [C++ Binding 附录](../appendix/binding.html)
- [控件属性速查](../appendix/properties.html)
- [声明式语法](../appendix/declarative-syntax.html)
- [README](../../README.md)

**Full Changelog**: https://github.com/SeaOceanLiu/UICornerstone/compare/v1.2.0...v1.3.0
