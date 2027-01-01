# 用户手册截图 shot 布局

这些 JSON 由 `testing_scripts/manual_shots.cpp` 使用：顶层 `_clicks` / `_contextMenus` 等键在加载布局前被剥离，用于打开菜单/右键菜单后截图。

## MenuBar 前置槽

```bash
manual_shots cr_menu_slot.json menu-slot.bmp 480 240
```

输出 `docs/assets/controls/menu-slot.png`（BMP 转 PNG）。

## ContextMenu 前置槽

```bash
manual_shots cr_contextmenu_slot.json contextmenu-slot.bmp 360 220
```

输出 `docs/assets/controls/contextmenu-slot.png`。

> 截图必须由实际引擎渲染生成；修改菜单项槽控件或样式后需重新生成并替换图片。

## ListView 表头/数据裁剪与 header-height=0（CR20261229002）

布局：`testing_scripts/shot_layouts/cr_listview_header_clip.json`（与 `layouts/cr_listview_header_default.json` 同布局，附加
`"_wheel": [{ "x": 360, "y": 170, "scrollY": -0.5 }]` 元数据；`manual_shots` 加载前剥除 `_wheel`，按 `{x,y,scrollY}`
经真实 `UI_EVENT_MOUSE_WHEEL` 注入；`scrollY` 负值向下滚动，`-0.5` 为 1.5 行偏移）。

```bash
manual_shots cr_listview_header_clip.json listview-header-clip.bmp 720 340
```

输出 `docs/assets/controls/listview-header-clip.png`。默认/无表头对比布局见仓库 `layouts/cr_listview_header_default.json`
（`header-height=28`）与 `layouts/cr_listview_header_height_0.json`（`header-height=0`），二者除该属性外逐键一致：

```bash
manual_shots ../../layouts/cr_listview_header_default.json listview-header-default.bmp 720 340
manual_shots ../../layouts/cr_listview_header_height_0.json listview-header-height-0.bmp 720 340
```

## CR20261230001~31001 批次布局

```bash
manual_shots ../../layouts/cr_numericupdown_arrow_theme.json numericupdown-arrow-theme.bmp 720 340
manual_shots ../../layouts/cr_embedded_scrollbar.json scrollbar-embedded-8.bmp 720 340
manual_shots ../../layouts/cr_editor_corner_scrollbar.json editor-corner-scrollbar.bmp 720 340
manual_shots cr_colorpicker_popup_theme_light.json colorpicker-popup-theme-light.bmp 720 340
manual_shots cr_colorpicker_popup_theme_dark.json colorpicker-popup-theme-dark.bmp 720 340
manual_shots cr_menu_submenu_theme_light.json menu-submenu-theme-light.bmp 720 340
manual_shots cr_menu_submenu_theme_dark.json menu-submenu-theme-dark.bmp 720 340
```

上述布局可由 `validate_layout --strict` 校验（`_clicks`/`_mouseMove`/`_wheel` 等探针元数据在验证前剥除）。
