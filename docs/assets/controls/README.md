# 控件截图

本目录保存用户手册控件章节的截图，统一为 720×340（部分为实际控件尺寸；已裁掉章节标题区）；LuotiAni 使用 260×260 透明 APNG 动画、深色背景，并由引擎实际渲染生成。

- PNG/APNG：页面引用文件（LuotiAni 为透明背景动画 APNG），命名 `<控件>-<场景>.png`；当前使用 `<控件>-overview.png` 表示默认外观/属性对比总览。Slider 圆形手柄对比见 `slider-thumb-shape.png`（布局 `layouts/slider-thumb-shape.json`）；Dialog 按钮顺序见 `dialog-button-order.png` / `dialog-button-order-default.png`（布局 `layouts/dialog-button-order*.json`）；ColorPicker 打开态见 `colorpicker-popup.png`（布局 `layouts/colorpicker-popup.json`）；placeholder 默认灰/显式 `colors.text` 对比见 `placeholder-color.png`（布局 `layouts/placeholder-color.json`，CR20261215003；覆盖 EditBox / TextArea / ComboBox / NumericUpDown）；组件实例 R=D 1:1 / 2× / 非等比与普通容器不缩放对照见 `components-instance-scale.png`（布局 `layouts/components-instance-scale.json`，CR20261216001）；TabControl 尾部槽、悬浮滚动条与配色梯度见 `tabcontrol-trailing.png` / `tabcontrol-overflow.png` / `tabcontrol-overflow-left.png` / `tabcontrol-colors-dark.png` / `tabcontrol-colors-light.png`（布局 `layouts/tabcontrol-*.json`，CR20261223001/CR20261223003；溢出截图为悬停页签条时内缘滚动条显示状态）。
- CodeEditor（CR20261224001）：暗色默认加可加载样式定义/行号/当前行高亮 `code-editor-overview.png`、亮色属性配色 `code-editor-light.png`、gutter 属性对比 `code-editor-gutter.png`、聚焦当前行与选区状态对比 `code-editor-states.png`、1x/2x 缩放对比 `code-editor-scale.png`（布局 `layouts/code-editor-*.json`；探针元数据 `_codeEditorDefs` 经 `UICornerstone_CodeEditorLoadStyleDefs`、`_codeEditorSpans` 经 `UICornerstone_CodeEditorSetStyleSpans`、`_codeEditorSelect` 经 `UICornerstone_EditBoxSetSelection`）。
- `layouts/`：生成对应截图的声明式布局 JSON（含主题、控件、探针用 `_states`/`_select`/`_visible` 等元数据）。
  - `_states`/`_select`/`_visible`/`_clicks`/`_expandAll`/`_contextMenus`/`_texts`/`_hover`/`_mouseMove`/`_codeEditorDefs`/`_codeEditorSpans`/`_codeEditorSelect` 仅由 `manual_shots` 读取，渲染前剥除；不是运行时 JSON 键。`_mouseMove` 经真实事件路径推送 `UI_EVENT_MOUSE_MOVE`（用于页签条悬停显示悬浮滚动条/页签 hover 截图）。对布局做 `validate_layout --strict` 时需先剥除这些探针元数据（等价于校验实际加载内容）。
- 生成器：`testing_scripts/manual_shots.cpp`（读取布局 → `CaptureBench` → BMP）；BMP 经脚本转为 PNG。
- 特殊控件（ContextMenu、HandleControl、LuotiAni）由专用探针生成；其截图同样来自引擎渲染。

刷新流程：修改控件视觉/属性后，先更新对应 `layouts/*.json`，构建核心库并编译 `manual_shots.cpp`，逐个渲染布局；
用图像工具将 BMP 转为 PNG 并覆盖本目录文件，最后检查手册中的截图与当前实现一致。
