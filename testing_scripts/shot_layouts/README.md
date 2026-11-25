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
