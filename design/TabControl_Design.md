// ============================================================================
// TabControl_Design.md -- 选项卡控件设计文档
// 上游决策：design/TabControl_Analysis.md（决策点 1-8 已拍板，含 v1/v2 修订）
// 实现文件：include/TabControl.h / src/TabControl.cpp / src/LayoutParser.cpp(parseTabControl)
//           src/UICornerstoneAPI.cpp(TabControl C ABI) / test/test_tabcontrol.cpp
// ============================================================================

# TabControl 选项卡控件设计文档

> 状态：**设计定稿 · 已实施（对照源码自检）**
> 前身：[TabControl_Analysis.md](TabControl_Analysis.md)（决策点 1-8 拍板，含 v1/v2 修订；本文档为设计化定稿 + 实施期决策回写）
> 关联：[ListView_Design.md](ListView_Design.md)（格式基准/属性四层矩阵）、[FocusSystem_Design.md](FocusSystem_Design.md)（两层作用域）、[StatusBar_Analysis.md](StatusBar_Analysis.md)（icon 机制）、[TreeView_Enhancement_Design.md](TreeView_Enhancement_Design.md)（页内控件递归先例）、`design/CR20261223001_TabControl_TrailingControl_Design.md` / `design/CR20261223003_TabControl_SelectedStyle_OverlayScrollbar_Rename_Design.md`（槽/溢出滚动与选中视觉/硬改名）、`design/CR20261223002_FocusRing_InputSource_Design.md`（焦点环来源）
> 效果图：历史 v1 效果图 `TabControl_Preview.svg`；当前实际渲染外观见 `docs/assets/controls/tabcontrol-*.png`（CR20261223003 后无选中指示条，内缘滚动条默认隐藏/悬浮显示）
> 修订注记：v1（2026-08-21）——按 Analysis 决策初版实施
> 修订注记：v2（2026-08-25）——**重写**：回写实施期决策（坐标系三层规则/焦点作用域边界/命中逆变换/leadingControl 绝对坐标/Builder）；补"架构选择"章节；对照源码自检 2 遍
> 修订注记：v2.1（2026-08-25）——焦点语义精确化（用户拍板）：**边界容器自身归父作用域**——Tab=层内循环、Ctrl+Tab=层切换（页内↔页签条）；Bench 为根边界；FocusManager isEffectivelyVisible 过滤隐藏页控件
> 修订注记：v3（2026-08-25）——**按 ListView_Design 格式重排**：补需求概述/现状调研/效果图嵌入/涉及文件清单/测试策略章节；内容与 v2.1 拍板一致
> 修订注记：v4（2026-12-23）——按 CR20261223001/CR20261223002/CR20261223003 回写：trailingControl 槽/槽挂树与裁剪；页签自然尺寸溢出时内缘 5 逻辑 px 悬浮滚动条（默认隐藏、hover/滚轮/拖动显隐、隐藏只跳过绘制不改变 5px 命中带与优先级）；删除四方向选中指示条，选中态由选中背景 + `selected-text` 表达；暗色默认三态配色 `#25252A`/`#2F3038`/`#3D4050`、新键 `tab-scrollbar-thumb-color`（旧键硬删无别名）；焦点环按输入来源显示；对照源码自检 2 遍

> 修订注记：v4.1（2026-12-24）——代码检视跟进：TabControl 任意左键 MouseUp 统一 `applyPressState(false)`（band/拖动/控件外提前返回不再残留 Pressed，带内 MouseUp 清 `m_hoveredTab`）；同槽重设幂等跳过重复 context/create；`notifyControlFocused` 兼容形参注释；回归/发布同步。
## 1. 需求概述

1. 多页面（页签）控件：一次显示一个页面
2. 页签条位置四方向可选：**上部（缺省）/ 下部 / 左侧 / 右侧**

## 2. 现状调研（关键行号）

| 项目 | 现状 |
|---|---|
| 现有实现 | 设计时**无 Tab**（全库 grep 无命中；现已实施） |
| 文字旋转 | TextRenderer 无旋转能力（`TextRenderer.h`）→ 竖向页签文字**不旋转**（决策点 2） |
| 组合控件先例 | ComboBox : EditBox + Popup + 列表面板 |
| 页面挂载 | Panel/WinFrame 挂子控件先例（`WinFrame::addToClient`） |
| 焦点体系 | FocusManager 作用域边界 + Bench Tab 拦截（`Bench.cpp:79`）+ FocusSystem_Design §4.3/§4.5 |
| 页内控件递归 | TreeView item 内嵌控件缺 rect 自动补占位先例 |

## 3. 架构方案

```
TabControl : ControlImpl                      （ControlType::TabControl，一体自绘）
├── m_tabs（vector<TabPage>：title/page/leadingControl/trailingControl/interactive/tabRect）
├── m_currentIndex / m_position（Top/Bottom/Left/Right）/ m_fontSize(13) / m_padding(8)
├── m_tabBarRect / m_contentRect / m_hoveredTab / m_tabBarHovered（CR20261223003 悬浮条显隐）
├── 滚动：m_tabScroll / m_maxTabScroll / m_scrollTrackRect / m_scrollThumbRect / m_scrollDragging
├── 颜色：m_normTabColor / m_hoverTabColor / m_selTabColor / m_scrollbarThumbColor / m_contentBgColor / m_selectedTextColor
├── 焦点：setFocusable(true) + setFocusBoundary(true)（两层作用域，§7.2）
└── 页面/槽控件：setParent + addControl 挂 TabControl 子树（槽裁剪到页签条视口；切换页 = show/hide + setRect 内容区）
```

![TabControl 效果图](TabControl_Preview.svg)

### 3.1 架构选择（关键设计决策）

| 决策 | 选择 | 理由 / 排除项 |
|---|---|---|
| 整体结构（决策点 1） | **A. 一体自绘**（页签条自绘，页面挂子树） | 页签条脱离内容区无复用价值；排除 B 拆 TabBar 子控件（双份生命周期+同步成本，ComboBox 拆分先例不适用） |
| 焦点模型 | **A. 两层作用域**：TabControl = focus boundary，**边界容器自身归父作用域** | 见 §6.2 键位表；排除 B 无边界全局环（多实例一起动作，实测缺陷）、C 容器自身入内层环（页签条无法与外部同环，v2 实施评审否决） |
| 竖排文字（决策点 2） | 不旋转，水平排布竖排堆叠 | TextRenderer 无旋转能力；旋转列后续增强 |
| 关闭钮（决策点 3） | 一期不做 | 需求未提；`TabPage.closeable` 后续增强 |

## 4. 数据模型

```cpp
enum class TabPosition { Top, Bottom, Left, Right };   // 缺省 Top

struct TabPage {
    std::string title;
    std::shared_ptr<Control> page;             // 页面控件（任意 Control）
    std::shared_ptr<Control> leadingControl;   // 前置槽控件（挂树可交互，默认 legacy）
    std::shared_ptr<Control> trailingControl;  // 尾部槽控件（挂树可交互，默认 legacy）
    bool leadingInteractive = false;           // 声明式默认 true（抑制切页），C ABI 默认 legacy
    bool trailingInteractive = false;
    SRect tabRect;                             // 页签区（本地布局坐标，含滚动偏移）
};

class TabControl : public ControlImpl {
    std::vector<TabPage> m_tabs;
    int  m_currentIndex = -1;                 // -1 = 无页
    TabPosition m_position = TabPosition::Top;
    float m_fontSize = 13.0f, m_padding = 8.0f;
    int  m_hoveredTab = -1;
    bool m_tabBarHovered = false;             // 页签条 hover/滚轮显示悬浮滚动条
    SRect m_contentRect;                      // 内容区（本地）
    OnTabChange m_onTabChange;                // (shared_ptr<TabControl>, int)
    SharedFont m_font;                        // 按 fontSize×scaleXX 加载
};
```

构造：`setFocusable(true)` + `setFocusBoundary(true)` + `relayout()`。

## 5. 数据操作语义

| 操作 | 语义 |
|---|---|
| `addTab(title, page)` | 追加；page `setParent`+`addControl` 挂树；relayout；**首页自动选中**（currentIndex<0 → 0）；返回索引 |
| `insertTab(index, ...)` | index 钳制 [0, count]；插入点 ≤ currentIndex 时 currentIndex++ |
| `removeTab(index)` | 越界静默返回；removeControl 页面；currentIndex>index 时 --；==index 时钳制到 count-1（空表 -1） |
| `setCurrentIndex(i)` | 越界静默返回；**同值 no-op（不触发 onTabChange）**；空表置 -1 |
| `setTabText` / `setTabLeadingControl` / `setTabTrailingControl` | 更新 + relayout（条宽随内容变化；替换槽清旧槽焦点并复位 legacy；槽挂树） |
| `setTabLeadingInteractive` / `setTabTrailingInteractive` | 槽交互标志：true=命中抑制切页，false=legacy（派发后继续宿主行为） |
| `setTabPage(index, page)` | 旧页 removeControl → 换页挂树 → applyCurrentPage |
| `moveTab(from, to)` | 完整迁移 title/page/槽/interactive；currentIndex 跟随/区间重映射；越界/同位返回 false |
| `TabGetItemRect(tab, index, out)` | 返回应用滚动偏移后的当前视觉局部逻辑矩形（可部分/全部超出视口） |
| `setPosition` / `setFontSize` / `setRect` | 均触发 relayout；setFontSize 额外重建字体 |
| `getTabCount` / `getTabs` | 只读访问 |

## 6. 布局与渲染

### 6.1 布局（relayout，本地空间）

```mermaid
flowchart LR
    P{"position?"} -->|Top| T["bar=(0,0,W,barT)<br/>content=(0,barT,W,H-barT)"]
    P -->|Bottom| B["bar=(0,H-barT,W,barT)<br/>content=(0,0,W,H-barT)"]
    P -->|Left| L["barW=max(40,最宽页签)<br/>bar=(0,0,barW,H)<br/>content=(barW,0,W-barW,H)"]
    P -->|Right| R["bar=(W-barW,0,barW,H)<br/>content=(0,0,W-barW,H)"]
```

- `barT = fontSize×1.4 + 2×padding`（Top/Bottom 条厚、Left/Right 页签高）
- 页签尺寸：宽 = `measureText(标题) + 2×padding`（+图标槽 `fontSize×1.4+4`）；字体未就绪按
  `标题长度×fontSize×0.6` 估算，字体就绪后 relayout 修正
- `m_contentRect` 记录内容区；`applyCurrentPage()` 将每页 `setRect(内容区)`（本地，子控件
  自动复合父链）并 `setVisible(i == currentIndex)`

### 6.2 缩放方案（三层规则）

| 层 | 规则 | 实现 |
|---|---|---|
| 布局 | 本地空间（barT/条宽/tabRect/内容区），与 scale 无关 | `relayout()` |
| 自绘 | `绘制坐标 = drawRect 原点 + 本地×scale`；字体按 `fontSize×scaleXX` 加载；滚动条 5 逻辑 px 厚随 scale 渲染（如 2×=10 屏幕 px）；无选中指示条 | `draw()`/`drawTabBar()`/`drawScrollBar()` |
| 命中 | `本地 = (屏幕 − drawRect 原点) / scale`（逆变换）；滚动条命中带始终为 5 逻辑 px，不随 scale 扩大 | `hitTestTab(screenX, screenY)` / `scrollBarBandRect()` |

**槽控件（leadingControl / trailingControl）**：挂 TabControl 子树（`addControl` + 子控件相对坐标/裁剪），
布局顺序 `leading → title → trailing`，槽宽高 `= fontSize×1.4` 并垂直居中，槽自身 scale 由
`slotOwnScaleX` 只计一次；声明式默认 `interactive=true` 抑制切页，C ABI 默认 legacy；
槽与标题绘制/命中裁剪到页签条视口，完全滚出视口的槽不绘制不命中。

已知约束：字体按加载时 scale 固定；创建后变更 xScale/yScale 不重载字体。

### 6.3 渲染流水线

```
beforeDraw（整体底色/边框，框架默认）
→ 内容区底色 m_contentBgColor 默认 (50,50,56) #323238：drawRect 原点 + m_contentRect×scale
→ drawTabBar（裁剪到 m_tabBarRect×scale）：逐页签——
     底色：选中 m_selTabColor #3D4050 / 未选中 hover m_hoverTabColor #2F3038 / 常态 m_normTabColor #25252A
           （选中页签同时 hover 保持选中优先；无选中指示条）
     标题：选中 m_selectedTextColor #EBEBEB / 非选中 m_textColor 四态默认 (180,180,185)；图标槽随标题
     槽：leading/trailing 子控件按 tabRect 布局，绘制裁剪到页签条视口
→ 非槽子控件（各页，仅当前页可见；焦点环由引擎按 CR20261223002 输入来源规则绘制）
→ 槽子控件（裁剪到页签条视口，滚出视口不绘制）
→ drawScrollBar：仅 hasScrollBar() && (m_tabBarHovered || m_scrollDragging) 时绘制；
     轨道复用 m_hoverTabColor，滑块 m_scrollbarThumbColor #007ACC；贴页签条内缘
     （Top→下缘 / Bottom→上缘 / Left→右缘 / Right→左缘），厚 5 逻辑 px 直角矩形，不占布局
→ afterDraw
```

## 7. 交互

### 7.1 鼠标 / 滚轮 / 悬浮滚动条
- 事件优先级：1) 进行中的滚动条拖动（移出页签条/控件持续到 MouseUp，OS FocusLost/隐藏/禁用/relayout 取消）；
  2) 页签条内 `MouseWheel` 且溢出（scrollY 优先、每格 48 逻辑 px；溢出消费/无溢出透传）；
  3) 内缘滚动条 5 逻辑 px 命中带（滑块拖动、轨道按一页视口步进、其余带内消费；不切页/不置 pressed/不改焦点）；
  4) 槽命中（leading 优先于 trailing、单事件最多派发一个槽，裁剪到页签条视口）；
  5) 页签命中（`hitTestTab` 逆变换 + bar 裁剪 + 排除滚动条带）；6) 基类透传。
- MouseMove：页签条 hover 更新 `m_tabBarHovered`（整个页签条区域内即显示悬浮滚动条）；内容区/控件外清 false；
  页签 hover 由 `hitTestTab` 更新（滚动条带/视口外为 -1）；`MouseLeave`/`onMouseLeave` 清 hover，拖动中保持拖动显示。
- MouseDown 左键命中页签：指针来源聚焦（键盘导航跟随焦点实例）→ `setCurrentIndex`（含 ensure-visible）→
  `onTabChange` → 消费事件；未命中页签 → 透传子控件。
- 按下态复位（代码检视修复）：任意左键 `MouseUp` 在事件入口统一 `applyPressState(false)`，覆盖滚动条带/拖动/控件外等提前返回分支，避免页签 MouseDown 后在带内或控件外抬起残留 Pressed；带内 MouseUp 同时清 `m_hoveredTab=-1`。
- 悬浮滚动条：默认隐藏，无定时器；显隐 `visible = hasScrollBar() && (m_tabBarHovered || m_scrollDragging)`；
  页签条滚轮/拖动滑块即显示；拖动移出保持，MouseUp 在条内仍由 hover 显示、条外隐藏；隐藏只跳过绘制，
  不改命中带与优先级（隐藏时内缘 5px 带内点击仍优先于页签/槽）。
- 页签保持自然宽度/高度；总尺寸超出页签条时启用滚动（Top/Bottom 水平、Left/Right 垂直），
  ensure-visible 覆盖点击/键盘/程序化/增删/改标题/重排/resize/字号/槽变化；手动滚动不自动拉回。

### 7.2 焦点系统（两层作用域，v2.1 拍板）

TabControl = **焦点作用域边界**（`setFocusBoundary(true)`，注册 `m_boundaries`）；
**边界容器自身归父作用域**（`findFocusScope` 自父级起查）——页签条与外部控件同环，
页内控件自成内环：

| 焦点位置 | Tab | Ctrl+Tab |
|---|---|---|
| 页内控件（EditBox 等） | 页内循环（edit1↔edit2…） | **退出**到页签条（TabControl 获焦） |
| 页签条（TabControl 自身） | **外层循环**（页签条 + TabControl 外部控件，不进页内） | **进入**页内（focusFirstInScope，首个页内控件） |
| 外部控件 | 外层循环 | 按作用域轮转进入（focusNextScope/focusPrevScope） |

框架支撑：`findFocusScope` 自父级起查；`setFocusBoundary` 注册 `m_boundaries`；
Bench 为根作用域边界；`FocusManager::isEffectivelyVisible` 过滤隐藏页控件
（任一祖先隐藏即不可达——隐藏页内控件不可经 Tab 聚焦）。

### 7.3 键盘（决策点 4：一期实现）
- **方向键仅 `getFocused()`（页签条获焦）时响应**（多实例互不干扰；未焦点则透传）
  - Top/Bottom：`←/→` 循环切换；Left/Right：`↑/↓` 循环切换；`Home`/`End` 首/尾
- 焦点在页面控件内时方向键由该控件处理（EditBox 等），TabControl 不截获
- 焦点环（页内控件）：引擎 `drawFocusRing`（m_frameDrawRect 缩放正确）；
  测试截图 tab_focus1/2.bmp 验证环随 Tab 迁移

## 8. 属性一致性（C++ / JSON / CABI / C++ Binding 四层）

> 规则同 ListView_Design §5.6：四层同步无静默缺失；属性类走通用接口（不建
> TabSetPosition/TabSetCurrentIndex 专用函数），专用函数仅数据/对象类。

| 属性 | C++（规范实现） | JSON | CABI（通用属性） | C++ Binding |
|---|---|---|---|---|
| 方向 `position` | `setPosition(TabPosition)` | `"position"`: top/bottom/left/right | `SetEnum(inst,tab,"position",...)` / `GetEnum` | `Builder.setPosition` |
| 字号 `font-size` | `setFontSize`/`getFontSize` | `"font-size"` | `SetFloat(inst,tab,"font-size",v)` / `GetFloat` | `Builder.setFontSize` |
| 当前页 `currentIndex` | `setCurrentIndex`/`getCurrentIndex` | `"currentIndex"` | `SetInt(inst,tab,"currentIndex",v)` / `GetInt` | `Builder.setCurrentIndex` |
| 页签/滚动条配色 | `setColorProperty`/`getColorProperty` | `tab-background` / `tab-hover-background` / `tab-selected-background` / `tab-scrollbar-thumb-color` / `tab-content-background` / `selected-text` / `page-background` | 通用 `SetColor/GetColor` | 通用 Set/GetColor |
| `hovered-tab`（只读） | `getHoveredTab()` | — | `SetInt/GetInt("hovered-tab")`（只读读回） | 通用 GetInt |

数据/对象类（专用 API）：

| 数据 | C++ | JSON | CABI（专用） | C++ Binding |
|---|---|---|---|---|
| 页列表 `tabs` | `addTab`/`insertTab`/`removeTab`/`getTabCount`/`getTabs` | `"tabs":[{title,icon,page}]` | `TabAddPage(inst,tab,title)→index` | `Builder.addTab` |
| 页标题 | `setTabText` | `tabs[].title` | `TabSetTitle(inst,tab,i,title)` | —（Builder.addTab 覆盖） |
| 页面绑定 | `setTabPage` | `tabs[].page`（递归 parseControl） | `TabSetPage(inst,tab,i,page)` | —（Builder.addTab 覆盖） |
| 页签图标/槽 | `setTabLeadingControl` / `setTabTrailingControl` + `Interactive` | `tabs[].icon`（legacy 资源）/ `leadingControl` / `trailingControl` | `TabSetTabLeadingControl` / `TabSetTabTrailingControl` / `TabSetTabTrailingInteractive` | `TabSetTabTrailingControl/Interactive` |
| 页序 | `moveTab` | — | `TabMovePage` | `TabMovePage` |
| 视觉矩形 | `getTabRect`（内部）/ `TabGetItemRect` | — | `TabGetItemRect(inst,tab,i,&x,&y,&w,&h)` | `TabGetItemRect(inst,tab,i,rect)` |
| 事件 | `setOnTabChange` | `events.onTabChange` | 事件注册 | `Builder.setOnTabChange` |

## 9. JSON（tab-control）

```json
{
  "type": "tab-control", "id": "tabs",
  "rect": {"x": 0, "y": 0, "w": 480, "h": 320},
  "position": "top", "font-size": 13, "currentIndex": 1,
  "tab-background": "#25252A", "tab-hover-background": "#2F3038",
  "tab-selected-background": "#3D4050", "tab-scrollbar-thumb-color": "#007ACC",
  "selected-text": "#EBEBEB", "page-background": {"normal": "#323238"},
  "tabs": [
    {"title": "Home", "page": {"type": "panel"},
     "leadingControl": {"type": "check-box", "checked": true},
     "trailingControl": {"type": "button", "caption": "x"}},
    {"title": "Settings", "page": {"type": "panel"}}
  ],
  "events": {"onTabChange": "handleTabChange"}
}
```

- `parseTabControl`（`LayoutParser.cpp`）：rect/scale → 构造 → position/font-size → 新键配色（旧键已硬删）
  → 逐 tab（title + page 递归 `parseControl`，缺 rect 自动补占位、挂树后由 applyCurrentPage 铺满内容区；
  `leadingControl` / `trailingControl` 递归控件 JSON，声明式默认 interactive=1；非法非对象跳过 warning；
  legacy `icon` 仍支持）→ currentIndex → parseEvents → create
- 原选中指示条色键与对应旧常量已全链删除，无别名；新键 `tab-scrollbar-thumb-color` / `PropertyNames::kTabScrollbarThumbColor`；
  strict schema 对已移除旧键报未知属性。

## 10. C ABI / C++ Binding

**C ABI（5 专用函数 + 3 通用属性）**：

| 函数 | 作用 |
|---|---|
| `UICornerstone_CreateTabControl(inst, x,y,w,h, xs,ys)` | 创建（挂 bench） |
| `UICornerstone_TabAddPage(inst, tab, title)` | 添加页（仅标题，页后续 TabSetPage）→ 返回索引 |
| `UICornerstone_TabSetTitle(inst, tab, index, title)` | 改页签标题 |
| `UICornerstone_TabSetPage(inst, tab, index, page)` | 绑定页面控件 |
| `UICornerstone_TabSetTabLeadingControl(inst, tab, index, ctl)` | 绑定页签前置槽/图标（挂树） |
| `UICornerstone_TabSetTabTrailingControl(inst, tab, index, ctl)` | 绑定页签尾部槽（CR20261223001） |
| `UICornerstone_TabSetTabTrailingInteractive(inst, tab, index, interactive)` | 槽交互标志（CR20261223001） |
| `UICornerstone_TabMovePage(inst, tab, from, to)` | 页序调整（P0-91，完整迁移槽/interactive） |
| `UICornerstone_TabGetItemRect(inst, tab, index, x,y,w,h)` | 视觉局部逻辑矩形读回（P0-91/CR20261223001） |

通用属性：`SetEnum/GetEnum("position")`、`SetInt/GetInt("currentIndex")`、
`SetFloat/GetFloat("font-size")`、通用 `SetColor/GetColor`（含 `tab-scrollbar-thumb-color` 新键）；
`GetControlType` → `"tab-control"`。

**C++ Binding**：TabControl 类即规范实现 + `TabControlBuilder`（LabelBuilder 同款惯例）：
`setPosition`/`setFontSize`/`addTab`/`setCurrentIndex`/`setOnTabChange` → `build()`（内部 create）。
另有 `TabSetTabTrailingControl/Interactive`、`TabMovePage`、`TabGetItemRect`（旧 DLL 缺符号安全 false）。

## 11. 涉及文件清单

| 文件 | 改动 |
|---|---|
| `include/TabControl.h` / `src/TabControl.cpp` | TabControl + TabPage + TabPosition + TabControlBuilder |
| `src/LayoutParser.cpp` | `parseTabControl` + `"tab-control"` 注册 |
| `include/UICornerstoneAPI.h` + `src/UICornerstoneAPI.cpp` | 一期 CABI（§10）+ GetControlType 分支 |
| `include/PropertyNames.h` | kControlTypeTabControl / kJsonTabs / kJsonPage / kJsonPosition / kJsonCurrentIndex |
| `src/FocusManager.cpp` + `include/FocusManager.h` | isEffectivelyVisible（两层作用域支撑）+ findFocusScope 父级起查 |
| `src/Bench.cpp` | 根作用域边界（setFocusBoundary(true)） |
| `test/test_tabcontrol.cpp` + `test/CMakeLists.txt` | 断言 + CABI + JSON + 焦点时序 + 缩放对照 + 截图 |

## 12. 测试策略（test_tabcontrol.cpp，40 项全过）

1. **CPU 断言**（探针，setFocused 前置）：addTab 序号/首页自动选中/页面显隐互斥/
   onTabChange/键盘循环(←→HomeEnd)/removeTab 钳制/position·fontSize
2. **C ABI**：Create / TabAddPage 序号 / TabSetPage / TabSetTitle / TabSetTabLeadingControl /
   SetEnum(position) / SetInt(current-index) / SetFloat(font-size) / GetInt 回读
3. **JSON**：解析 / tabs 数 / currentIndex / position
4. **可视化矩阵**：四方向（选中背景 + `selected-text` 区分，无选中指示条）/ 页面差异化底色+标签切换（红→蓝）/
   **缩放对照 normal vs 2.0x**（页签条/文字/页面等比；滚动条 5 逻辑 px 厚随 scale 渲染，命中带仍 5 逻辑 px）/
   **leadingControl/trailingControl 槽**（挂树、裁剪、交互抑制切页）/
   **CR20261223001/23003 专项**：`test_cr_tab_trailing`（112 项，三后端）与 `test_cr_tab_style_scrollbar`（82 项，三后端）覆盖溢出滚动、内缘悬浮显隐/隐藏命中带、三态配色、主题新键与旧键拒绝
5. **焦点时序**（同帧派发避免窗口后台失焦干扰）：点击 edit1 获焦 → Tab→edit2（页内循环，
   tab_focus1/2.bmp 焦点环截图）→ Ctrl+Tab 退出到页签条 → 再按进入页内 →
   页签条上 Tab 走外层环（不进页内）
6. **回归**：FocusManager 语义变化影响全局——5 套控件测试 + test_winframe 全绿

## 13. 决策点（TabControl_Analysis.md，2026-08-17 拍板）

1. **结构**：一体自绘（不拆 TabBar 子控件）✅
2. **竖向文字**：不旋转（旋转列后续增强）✅
3. **关闭钮**：一期不做（需求未提）✅
4. **键盘导航**：一期实现（否决"后续随 Menu 统一"，方案 §7.3）✅
5. **四方向**：一期全做 ✅
6. **icon/leadingControl**：一期，复用 StatusBar icon 机制 ✅
7. **JSON**：`tab-control` + tabs 数组（page 递归铺满）✅
8. **CABI/Binding**：一期 ✅
9. **焦点两层作用域**（v2.1 用户拍板）：Tab=层内循环、Ctrl+Tab=层切换 ✅

## 14. 实施边界与现状限制

- 关闭钮不做（决策点 3；由调用方通过 `trailingControl` 槽挂按钮实现）
- 竖排页签文字不旋转（决策点 2）
- 页面内 Popup 浮层不随页面 hide 自动关闭（与 WinFrame 现状一致）
- 页签保持自然宽度/高度，无省略号/最大宽/换行；总尺寸超出页签条时启用内缘 5 逻辑 px 悬浮滚动条
  （Top 下缘/Bottom 上缘/Left 右缘/Right 左缘，默认隐藏，hover/滚轮/拖动显隐，无定时器/淡入淡出；隐藏只跳过绘制，
  5 逻辑 px 命中带与优先级不变；滑块最小 24 逻辑 px，无圆角/胶囊配置）
- 原选中指示条色键与对应旧常量已硬删除（无别名/运行时兼容/自动清理；
  旧 `.csd` 由设计器一次性脚本清理）；新键 `tab-scrollbar-thumb-color`/`kTabScrollbarThumbColor`
- 引擎默认暗色梯度 `#25252A`/`#2F3038`/`#3D4050` + `selected-text #EBEBEB`；亮色参考
  `#E8ECF2`/`#D6DDE7`/`#1677FF` + 白字由主题/宿主显式配置，引擎不自动切换亮暗
- hover 态按 `MouseMove`、`MouseLeave`、`onMouseLeave` 更新；滚动条拖动取消路径含 FocusLost/隐藏/禁用/relayout
- 字体不随创建后的 scale 变更重载（需 setFontSize 触发）
- 页面内控件获焦后切换页签，焦点不自动迁移（隐藏页控件被 focusNext 过滤）
- 槽控件挂树可交互：声明式默认 interactive=1 抑制切页，CABI 默认 legacy；同一控件跨槽复用由调用方负责
- 焦点环默认仅键盘来源显示（CR20261223002：`focus-ring-always-visible=false`，`show-focus-ring=false` 始终隐藏）
