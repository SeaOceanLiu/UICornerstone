# 配置文件化布局系统 — 设计文档

## 1. 概述

当前所有 UI 控件的创建、定位、属性设置均通过 C++ 硬编码完成（参见各测试文件如 `test_label.cpp`、`test_checkbox.cpp`）。这种方式存在布局与逻辑耦合、无法热更新、复用性差、无法对接可视化编辑器等问题。

本系统旨在通过 JSON 配置文件描述 UI 布局，运行时由 LayoutParser 解析并自动构建控件树，实现布局与代码逻辑的解耦。

## 2. 总体架构

```
布局配置文件 (layouts/*.json)
        ↓  (文件读取)
   LayoutParser (解析器)
    ├─ parseLayoutFile(path)   — 从文件加载
    ├─ parseLayout(string)     — 从字符串加载
    ├─ 控件工厂
    │   └─ parseControl(json, parent) → 根据 type 分派
    │        ├─ parseLabel      → make_shared<Label>
    │        ├─ parseButton     → make_shared<Button>
    │        ├─ parseEditBox    → make_shared<EditBox>
    │        ├─ parseTextArea   → make_shared<TextArea>
    │        ├─ parseCheckBox   → make_shared<CheckBox>
    │        ├─ parseProgressBar→ make_shared<ProgressBar>
    │        ├─ parseScrollBar  → make_shared<ScrollBar>
    │        ├─ parsePanel      → make_shared<Panel>
    │        └─ parseWinFrame   → make_shared<WinFrame>
    ├─ 属性解析工具集
    │   ├─ parseRect / parseMargin / parseColor
    │   ├─ parseStateColor / parseFont
    │   ├─ parseCommonProperties
    │   └─ parseEvents
    ├─ 事件绑定
    │   ├─ registerHandler(name, func)  — 注册处理器
    │   └─ findControlById(id)          — 查找控件
    └─ 内部状态
        ├─ m_controlsById     — ID → 控件映射
        ├─ m_handlers         — handler 名称 → 函数映射
        ├─ m_menuBars         — MenuBar 独立列表（不加入控件树，避免被裁剪）
        ├─ m_currentLineNo    — 当前解析的 JSON 行号 (nlohmann/json 的 get_token_start_location)
        └─ m_currentJsonPath  — 当前解析的 JSON 路径 (如 "controls[2].children[1].rect")
             ↓
       控件树 (Control Tree)       独立顶层控件 (直接加入 BENCH)
        ├─ Panel (顶层容器)          └─ MenuBar ← 绘制在控件树上层
    │   ├─ Label
    │   ├─ Button
    │   ├─ EditBox
    │   ├─ TextArea
    │   ├─ CheckBox
    │   ├─ ProgressBar
    │   ├─ ScrollBar
    │   └─ Panel (子容器)
    │       └─ Label
        └─ SDL 渲染循环 (不变)
```

## 3. 阶段规划

### Phase 1 — 基础解析与绝对定位 ✅ 已完成


| 功能                  | 说明                                            | 状态 |
| --------------------- | ----------------------------------------------- | ---- |
| LayoutParser 基本框架 | 解析 JSON 入口，递归构建控件树                  | ✅   |
| 绝对定位              | JSON 中`rect` 字段 → `SRect`，直接 `setRect()` | ✅   |
| 控件工厂              | 按`type` 字符串创建控件                         | ✅   |
| 颜色解析              | 支持`"#RRGGBBAA"` 和 `{r,g,b,a}` 两种格式       | ✅   |
| 事件绑定方式1         | JSON 声明 +`registerHandler()` 自动绑定         | ✅   |
| 事件绑定方式2         | `findControlById()` 获取引用后手动绑定          | ✅   |
| 支持类型              | Label, Button(简单), EditBox, Panel             | ✅   |
| SDL_StartTextInput    | EditBox 构造函数自动调用，无需手动              | ✅   |
| 测试验证              | test_layout 构建运行通过，两种绑定方式均正常    | ✅   |

### Phase 2 — 扩展控件支持 ✅ 已完成


| 功能        | 说明                                                         |
| ----------- | ------------------------------------------------------------ |
| TextArea    | 继承 EditBox，额外支持 wordWrap、scroll、lineHeight          |
| CheckBox    | 三态复选框，支持 style/layout/verticalAlign                  |
| ProgressBar | 进度条，支持 style/textMode/animation                        |
| ScrollBar   | 滚动条，支持 orientation/pageSize/stepSize                   |
| Button 增强 | captionLabel 嵌入方式（Phase 1 的 caption 简单方式的补充）✅ |
| WinFrame    | 可拖拽/缩放窗口控件，含标题栏/关闭按钮/客户区域 ✅        |

各控件详细 JSON Schema 见第 4.5 节。

### Phase 3 — 菜单系统 ✅ 已完成


| 功能       | 说明                                                        | 状态 |
| ---------- | ----------------------------------------------------------- | ---- |
| MenuBar    | LayoutParser 解析顶部菜单栏，支持多级菜单 JSON 定义         | ✅   |
| MenuPanel  | 下拉菜单面板，自动重算尺寸                                  | ✅   |
| MenuItem   | 菜单项解析，支持 Separator、Shortcut、SubMenu、onClick 事件 | ✅   |
| Z-ordering | MenuBar 独立于控件树存储，直接添加 BENCH 确保绘制在最顶层   | ✅   |

### Phase 4 — 高级特性


| 功能               | 说明                                          | 状态 |
| ------------------ | --------------------------------------------- | ---- |
| Button Actor       | 按钮状态动画（normal/hover/pressed/disabled） | ✅   |
| HFlow / VFlow 布局 | 流式布局引擎                                  | ✅   |
| Anchor 布局        | 锚点布局引擎                                  | ✅   |
| Grid 布局          | 网格布局引擎                                  | ✅   |
| 百分比尺寸         | 如`"w": "50%"`，相对父容器自动计算实际尺寸    | ✅   |
| 窗口 resize 响应   | Panel 自身 rect 变化时自动重排子控件          | ✅   |
| 热加载             | 文件变化监听 → 自动重建控件树                | ✅   |
| 全局主题系统       | theme 继承与覆盖                              | ✅   |
| 数据绑定           | 控件属性绑定到数据源                          | ✅   |

### Phase 5 — ComboBox + 焦点系统


| 功能               | 说明                                          | 状态 |
| ------------------ | --------------------------------------------- | ---- |
| ComboBox           | 下拉选择框控件，支持列表/滚轮/键盘/搜索       | ✅   |
| Popup 焦点边界     | Popup 内 Tab 循环，不越界                    | ✅   |
| ComboBox JSON      | LayoutParser 解析 `items/selectedIndex/placeholder` 等 | ✅   |
| ComboBox C ABI     | 6 个函数：`CreateComboBox/SetItems/SetSelectedIndex/GetSelectedIndex/GetSelectedLabel/SetOnSelectionChanged` | ✅   |
| C ABI 鼠标滚轮坐标 | 桥接事件增加 x/y 坐标传递                     | ✅   |

## 4. 配置文件格式设计

### 4.1 JSON Schema 顶层结构

```jsonc
{
    // ===== 元信息 =====
    "version": "1.0",                         // 配置文件版本，用于兼容性检测

    // ===== 全局视口 (Phase 2 全量启用) =====
    "viewport": { "width": 1920, "height": 1080 },

    // ===== 全局主题 (Phase 3 启用继承) =====
    "theme": {
        "fonts": {
            "default": "HarmonyOS_Sans_SC_Regular",
            "size": 16,
            "style": "NORMAL"
        },
        "colors": {
            "background": "#282828FF",
            "text":       "#FFFFFFFF",
            "border":     "#808080FF",
            "textShadow": "#00000000"
        }
    },

    // ===== 控件树根节点 =====
    "controls": [ /* 控件定义数组 */ ]
}
```

### 4.2 通用控件属性

每个控件对象支持以下通用属性：


| 字段       | 类型   | 必填   | 默认值                                    | 说明                                                                                              |
| ---------- | ------ | ------ | ----------------------------------------- | ------------------------------------------------------------------------------------------------- |
| `type`     | string | **是** | —                                        | 控件类型标识符，受支持的值见 4.5。**必须为 kebab 小写**（如 `"label"`、`"edit-box"`、`"numeric-up-down"`）；大小写不匹配一律视为未知类型跳过。不兼容 `"Label"`、`"EditBox"`、`"NumericUpDown"` 等写法 |
| `id`       | string | 否     | `""`                                      | 全局唯一标识（字符串），用于`findControlById` 和事件绑定。与 C++ 侧 `setId(int)` 的关系见第 12 节 |
| `rect`     | object | **是** | —                                        | `{"x", "y", "w", "h"}` 绝对定位 (Phase 1)                                                         |
| `scale`    | object | 否     | `{"x": 1.0, "y": 1.0}`                    | 本地缩放倍数                                                                                      |
| `visible`  | bool   | 否     | `true`                                    | 是否可见                                                                                          |
| `enabled`  | bool   | 否     | `true`                                    | 是否启用                                                                                          |
| `margin`   | object | 否     | `{"left":0,"top":0,"right":0,"bottom":0}` | 边距                                                                                              |
| `colors`   | object | 否     | 使用 ConstDef 默认值                      | 状态颜色集                                                                                        |
| `events`   | object | 否     | `{}`                                      | 事件绑定声明                                                                                      |
| `children` | array  | 否     | `[]`                                      | 子控件列表（仅容器类型支持）                                                                      |

### 4.3 颜色表示

#### 格式 1：十六进制字符串

十六进制颜色字符串包含 `#` 前缀 + 十六进制数字，支持三种长度：


| 格式        | 总字符数 | 示例          | 说明                 | 结果 SColor  |
| ----------- | -------- | ------------- | -------------------- | --------------- |
| `#RGB`      | 4 字符   | `"#F00"`      | 每位重复 →`#RRGGBB` | `(255,0,0,255)` |
| `#RRGGBB`   | 7 字符   | `"#FF0000"`   | 标准 RGB             | `(255,0,0,255)` |
| `#RRGGBBAA` | 9 字符   | `"#FF000080"` | RGB + Alpha          | `(255,0,0,128)` |

- 必须以 `#` 开头
- 不区分大小写（`"#ff0000"` 等同于 `"#FF0000"`）

#### 格式 2：对象格式

```jsonc
{ "r": 255, "g": 0, "b": 0 }           // a 省略时默认为 255
{ "r": 255, "g": 0, "b": 0, "a": 128 } // 完整格式
```

- `r`, `g`, `b`, `a` 取值范围 0–255
- `a` 可选，默认 255

#### 例外处理

- JSON 中该字段为 `null` 或缺失 → 使用系统默认值
- 格式无法解析 → `Platform::Log` 输出警告 + 使用系统默认值（不崩溃）

### 4.4 状态颜色结构

**四种颜色类型**：


| 类型         | 对应 ConstDef 默认值                  | 作用           |
| ------------ | ------------------------------------- | -------------- |
| `background` | `DEFAULT_NORMAL_COLOR` 等             | 控件背景填充色 |
| `border`     | `DEFAULT_BORDER_NORMAL_COLOR` 等      | 控件边框色     |
| `text`       | `DEFAULT_TEXT_NORMAL_COLOR` 等        | 文字颜色       |
| `textShadow` | `DEFAULT_TEXT_SHADOW_NORMAL_COLOR` 等 | 文字阴影颜色   |

**每种颜色类型的四状态结构**：

```jsonc
"background": {
    "normal":   "#404040FF",
    "hover":    "#505050FF",
    "pressed":  "#303030FF",
    "disabled": "#808080FF"
}
```

- 任一状态缺失 → 使用该类型的系统默认值（`ConstDef::DEFAULT_XXX_COLOR`）
- 整个 `background` 缺失 → 跳过，不调用 `setBackgroundStateColor()`，保持控件默认
- 四状态可以不全部提供

### 4.5 各控件特有属性

#### Label

```jsonc
{
    "type": "label",
    "caption": "Hello World\n第二行",              // \n 换行
    "alignment": "top-left",                       // 见下方 AlignmentMode 枚举值
    "font": {
        "name": "HarmonyOS_Sans_SC_Regular",      // FontName 枚举字符串
        "size": 16,                                // 字体大小 (px)
        "style": "NORMAL"                          // 字体样式: NORMAL / BOLD / ITALIC / UNDERLINE / STRIKETHROUGH
    },
    "shadow": {
        "enabled": true,                           // 是否显示阴影
        "offset": { "x": 1, "y": 1 }              // 阴影偏移
    },
    "lineHeight": 0,                               // 0 表示使用字体默认行高
    "lineSpacingRatio": 0.2,                       // 行间距比例 (行高的百分比)
    "enableExpand": false,                         // true: 自动扩展高度适应内容; false: 截断
    "debugDraw": false                             // 调试模式显示热区矩形
}
```

**AlignmentMode 枚举字符串对应表**：


| JSON 字符串       | C++ 枚举值                        |
| ----------------- | --------------------------------- |
| `"top-left"`      | `AlignmentMode::AM_top-left`      |
| `"top-center"`    | `AlignmentMode::AM_top-center`    |
| `"top-right"`     | `AlignmentMode::AM_top-right`     |
| `"mid-left"`      | `AlignmentMode::AM_mid-left`      |
| `"CENTER"`        | `AlignmentMode::AM_CENTER`        |
| `"mid-right"`     | `AlignmentMode::AM_mid-right`     |
| `"bottom-left"`   | `AlignmentMode::AM_bottom-left`   |
| `"bottom-center"` | `AlignmentMode::AM_bottom-center` |
| `"bottom-right"`  | `AlignmentMode::AM_bottom-right`  |

**FontName 枚举字符串对应表**（节选常用，完整见 `ConstDef.h`）：


| JSON 字符串                   | C++ 枚举值                            |
| ----------------------------- | ------------------------------------- |
| `"HarmonyOS_Sans_SC_Regular"` | `FontName::HarmonyOS_Sans_SC_Regular` |
| `"HarmonyOS_Sans_SC_Bold"`    | `FontName::HarmonyOS_Sans_SC_Bold`    |
| `"HarmonyOS_Sans_SC_Light"`   | `FontName::HarmonyOS_Sans_SC_Light`   |
| `"MapleMono_NF_CN_Regular"`   | `FontName::MapleMono_NF_CN_Regular`   |
| `"Muyao_Softbrush"`           | `FontName::Muyao_Softbrush`           |

#### Image（独立 Actor 图片控件）

```jsonc
{
    "type": "image",                         // 独立图片节点（Actor）
    "id": "hero",
    "rect": { "x": 20, "y": 20, "w": 128, "h": 128 },
    "image": "assets/images/cross_up.png",   // 文件路径（相对 resourceRoot）
    // 或内存资源（三选一）："imageResource" / "providerName" / "resourceId"
    "scaleType": "fit-center",               // stretch(默认) / fit-center / center-crop / none
    "matchParentRect": false                 // true: 强制使用父矩形
}
```

> 独立图片与 Button 的 `actors` 状态图共用 Actor 实现；`image` 键为文件路径，`imageResource`/`providerName`/`resourceId` 为内存资源 ID（`provider:` 前缀同样适用）。`scaleType` 取值见 4.9.x 说明与 `docs/controls/actor.html`。

#### Button

Button 内部使用 `Label`（`m_caption`）来渲染文字，因此 Button 的 JSON 提供两种方式来配置标题文字：简单方式和嵌入方式。

**简单方式（Phase 1 使用）**：

```jsonc
{
    "type": "button",
    "caption": "Click Me",
    "captionSize": 16,                             // 文字大小，默认 16
    "enableTextShadow": false                      // 是否开启文字阴影
}
```

**Actor（图片）支持**：

Button 可以为每个交互状态指定一个 Actor（图片），Actor 会在 Button 的背景之上、标题文字之下绘制。支持 `matchParentRect` 控制是否匹配 Button 尺寸，`scaleType` 控制图片缩放行为：

```jsonc
{
    "type": "button",
    "caption": "Play",
    "captionSize": 16,
    "actors": {
        "normal":   "assets/images/play.png",           // 文件路径字符串
        "hover":    "assets/images/right_hover.png",
        "pressed":  "assets/images/right_pressed.png",
        "disabled": "assets/images/btn_disabled.png",   // 可选，缺失则无 Actor
        "matchParentRect": true                         // 可选（默认 true），Actor 是否匹配 Button rect
    }
}
```

**actors 字段说明**：


| 字段              | 类型               | 必填 | 说明                                                                                      |
| ----------------- | ------------------ | ---- | ----------------------------------------------------------------------------------------- |
| `normal`          | string/object/null | 否   | 正常状态 Actor                                                                            |
| `hover`           | string/object/null | 否   | 悬停状态 Actor                                                                            |
| `pressed`         | string/object/null | 否   | 按下状态 Actor                                                                            |
| `disabled`        | string/object/null | 否   | 禁用状态 Actor                                                                            |
| `matchParentRect` | boolean            | 否   | 默认`true`。为 `true` 时 Actor 的 rect 等于 Button 的 rect；为 `false` 时使用图片原始尺寸 |

每个状态的值可以是：

- **字符串**：文件路径，通过 `Actor::loadFromFile` 加载，`scaleType` 使用默认值 `STRETCH`
- **对象**：显式配置 `file`，可选加 `scaleType`
  ```jsonc
  "normal": { "file": "assets/images/play.png" },
  "pressed": {
      "file": "assets/images/btn_pressed.png",
      "scaleType": "FIT_CENTER"                        // 可选，覆盖默认缩放模式
  }
  ```
- **`null`** 或缺失：该状态不使用 Actor

**ScaleType 枚举说明**（所有数值存储为未缩放值，绘制时统一缩放处理）：


| 值            | 效果                 | 说明                                    |
| ------------- | -------------------- | --------------------------------------- |
| `STRETCH`     | 拉伸填满目标矩形     | 默认行为，不保持宽高比                  |
| `FIT_CENTER`  | 等比例缩放，完整可见 | 居中显示，类似 CSS`object-fit: contain` |
| `CENTER_CROP` | 等比例缩放，裁剪溢出 | 填满矩形，类似 CSS`object-fit: cover`   |
| `NONE`        | 原始尺寸居中         | 不缩放，居中显示                        |

**LuotiAni（粒子动画）支持**：

Button 可额外挂载粒子动画（在 Actor 之上、标题文字之下绘制）：

```jsonc
{
    "type": "button",
    "luotiAni": "assets/animations/rotateBtn/rotateBtn.jsonc"  // 粒子动画文件（相对于可执行文件路径）
}
```

`luotiAni` 的值可以是：

- **字符串**：文件路径，通过 `LuotiAni::loadAniDesc` 加载
- **对象**：`{ "file": "..." }`

**内嵌动画实现语义（2026-08-10 实施修订）**：

- 相对路径按 `Platform::GetBasePath()` 拼接（与 `"animation"` 类型同级），避免从任意 cwd 启动时加载失败
- 动画以 `LuotiAni(btn.get(), 1.0f, 1.0f)` 构造内嵌到按钮（不挂树、不响应鼠标）；**构造 scale 恒为 1.0**——按钮自身的 scale 会经 `setParent` 复合缩放（`m_xxScale = m_xScale * parent->getScaleXX()`）传导到动画，传按钮 scale 会造成双重缩放（2x 按钮 → 4x 内容）
- **不显式 prepare**：加载阶段仅 `loadAniDesc` 解析描述（无渲染设备）；挂树后 `Button::setRenderDevice` 转发设备 → `LuotiAni::setRenderDevice` 以 `m_totalFrames > 0` 为守卫延迟 prepare（'CreateAnimation' 路径在 addControl 后显式 prepare，两者语义一致）
- 播放由调用方 `SetBool("playing")=1` 启动（`Button::setBoolProperty` 转发给内嵌动画）

**绘制顺序**（从上到下）：

```
1. Button 背景      ← ControlImpl::preDraw() 绘制
2. Actor（当前状态） ← 根据 state 选择 normal/hover/pressed/disabled
3. LuotiAni 动画     ← 粒子动画
4. 标题文字 / Label   ← caption 或 captionLabel
5. 子控件             ← ControlImpl::draw() 递归
```

> **绘制坐标约定**：`Material::draw(float,float,uint8)` / `Actor::draw(float,float,uint8)` 的
> 入参 posx/posy 已是**绝对链坐标**（`rect.left + anchor`，由 getDrawRect 链逐级合成），
> 绘制目标必须直接用 `getDrawRect()`，**严禁**再经 `mapToDrawRect(targetRect)` 叠加父偏移
> （会造成双重偏移——按钮类控件因 rect=(0,0) 不受影响而常被掩盖；独立节点 rect 非零时
> 绘制目标翻倍画出窗口。2026-08 修复，与 LuotiAni 帧绘制处理一致）。

**嵌入方式（Phase 2 加入）**：

```jsonc
{
    "type": "button",
    "captionLabel": {
        "caption": "Click Me",
        "font": { "size": 16, "style": "BOLD" },
        "alignment": "CENTER",
        "shadow": { "enabled": true, "offset": { "x": 1, "y": 1 } },
        "colors": {
            "text": { "normal": "#FFFFFFFF", "hover": "#FFFF00FF", "pressed": "#C0C0C0FF" },
            "textShadow": { "normal": "#00000080" }
        }
    }
}
```

两种方式的处理规则：

- `captionLabel` 存在时，Button 解析器使用嵌入的 Label 配置创建标题，忽略顶层的 `caption`/`captionSize`/`enableTextShadow`
- `captionLabel` 不存在时，回退到简单方式，使用 `caption`（默认 `""`）、`captionSize`（默认 `16`）、`enableTextShadow`（默认 `false`）
- 这是为了兼顾简单场景和精确控制场景

#### EditBox

```jsonc
{
    "type": "edit-box",
    "text": "",                                    // 初始文本
    "placeholder": "Please input...",              // 占位提示文字
    "passwordMode": false,                         // 密码模式
    "passwordChar": "*",                           // 密码掩码字符
    "font": {
        "name": "HarmonyOS_Sans_SC_Regular",
        "size": 16
    },
    "alignment": "mid-left",                        // 文字对齐方式
    "margin": { "left": 4, "top": 4, "right": 4, "bottom": 4 }  // 内边距
}
```

#### Panel

```jsonc
{
    "type": "panel",
    "transparent": false,                           // 是否透明 (不绘制背景)
    "borderVisible": true,                          // 是否显示边框
    "bgColor": "#404040FF",                         // 背景色 (单色, 非状态色)
    "borderColor": "#808080FF",                     // 边框色 (单色, 非状态色)
    "layout": {                                     // 布局引擎（可选）
        "type": "h-flow",                            // "HFlow" 或 "VFlow"
        "gap": 4,                                   // 子控件间距
        "padding": { "left": 4, "top": 4, "right": 4, "bottom": 4 }
    },
    "children": [ /* ... */ ]                       // 子控件
}
```

- `bgColor` 和 `borderColor` 是单色，不是状态颜色（Panel 本身没有交互状态）
- `children` 支持嵌套任意控件类型
- `layout` 字段使 Panel 具备流式布局能力，详见第 4.9 节

#### TextArea

TextArea 继承自 EditBox，支持所有 EditBox 属性，并额外  支持多行文本布局：

```jsonc
{
    "type": "text-area",
    "text": "",                                    // 初始文本
    "placeholder": "请输入多行文本...",             // 占位提示
    "wordWrap": true,                               // 自动换行
    "lineHeight": 20,                              // 行高 (像素)
    "scrollBarThickness": 16,                      // 滚动条粗细
    "font": {
        "name": "HarmonyOS_Sans_SC_Regular",
        "size": 16
    },
    "alignment": "top-left",
    "margin": { "left": 4, "top": 4, "right": 4, "bottom": 4 }
}
```

#### CheckBox

```jsonc
{
    "type": "check-box",
    "caption": "同意条款",                          // 复选框文字（通过 getCaption()->setCaption 设置）
    "captionSize": 16,                             // 文字大小
    "checkState": "Unchecked",                     // Unchecked / Checked / Indeterminate
    "style": "Classic",                             // Classic / Cross / Circle
    "layout": "TextRight",                          // TextRight / TextLeft
    "verticalAlign": "Center",                      // Center / Top / Bottom
    "sizeRatio": 1.0,                              // 复选框图标大小比例
    "triState": false,                              // 是否启用三态
    "colors": {
        "background": { "normal": "#404040FF", "hover": "#505050FF" },
        "border": { "normal": "#808080FF" },
        "text": { "normal": "#FFFFFFFF" },
        "checkColor": { "normal": "#FFFFFFFF" },
        "crossColor": { "normal": "#FFFFFFFF" },
        "indeterminateColor": { "normal": "#C0C0C0FF" },
        "boxBorderColor": { "normal": "#808080FF" }
    },
    "events": {
        "onCheckChanged": "handleCheckChanged"
    }
}
```

**CheckState 枚举值**: `Unchecked`、`Checked`、`Indeterminate`
**CheckBoxStyle 枚举值**: `Classic`、`Cross`、`Circle`
**CheckBoxLayout 枚举值**: `TextRight`、`TextLeft`
**CheckBoxVerticalAlign 枚举值**: `Center`、`Top`、`Bottom`

#### ProgressBar

```jsonc
{
    "type": "progress-bar",
    "value": 50,                                   // 当前值
    "range": { "min": 0, "max": 100 },             // 值范围
    "style": "Horizontal",                          // Horizontal / Vertical
    "textMode": "Percent",                          // None / Percent / Custom
    "customText": "正在加载...",                     // 自定义文本 (textMode=Custom 时)
    "animationSpeed": 0.5,                         // 动画速度
    "font": {
        "name": "HarmonyOS_Sans_SC_Regular",
        "size": 14
    },
    "alignment": "CENTER",                          // 文字对齐
    "colors": {
        "background": { "normal": "#303030FF" },
        "border": { "normal": "#606060FF" },
        "text": { "normal": "#FFFFFFFF" },
        "progressColor": "#4080C0FF",
        "backgroundColor": "#202020FF"
    },
    "events": {
        "onValueChanged": "handleProgressChanged"
    }
}
```

**ProgressBarStyle 枚举值**: `Horizontal`、`Vertical`
**ProgressBarTextMode 枚举值**: `None`、`Percent`、`Custom`

#### ScrollBar

ScrollBar 通常作为其他控件（TextArea、Panel 等）的内部组件，但也可独立使用：

```jsonc
{
    "type": "scroll-bar",
    "orientation": "VERTICAL",                      // VERTICAL / HORIZONTAL
    "value": 0,                                    // 当前值
    "range": { "min": 0, "max": 100 },             // 值范围
    "pageSize": 30,                                // 页面大小
    "stepSize": 10,                                // 步进大小
    "thickness": 16,                               // 滚动条粗细
    "colors": {
        "background": { "normal": "#303030FF", "hover": "#404040FF" },
        "border": { "normal": "#505050FF" }
    },
    "events": {
        "onPositionChanged": "handleScrollChanged"
    }
}
```

**ScrollBarOrientation 枚举值**: `Vertical`、`Horizontal`

#### WinFrame

WinFrame 是一个可拖拽、可缩放（可选）的窗口控件，内部包含标题栏、标题文字、关闭按钮和客户区域 Panel：

```jsonc
{
    "type": "win-frame",
    "id": "myWinFrame",
    "rect": { "x": 100, "y": 100, "w": 400, "h": 300 },
    "title": "窗口标题",                              // 标题栏文字
    "edgeMargin": 6.0,                                // 边缘缩放热区宽度（可选，默认 4.0）
    "resizable": true,                                // 是否允许缩放（可选，默认 true）
    "colors": {
        "background": { "normal": "#303030FF" },      // 整体背景色
        "border": { "normal": "#606060FF" },          // 边框色
        "titleBar": {
            "bg": { "normal": "#2A2A50FF" }           // 标题栏背景色
        },
        "titleText": { "normal": "#FFFFFFFF" }        // 标题文字色
    },
    "children": [
        { "type": "label", "caption": "Hello" },
        { "type": "button", "caption": "OK" }
    ],
    "events": {
        "onClose": "onWinFrameClosed"                 // 关闭按钮点击事件
    }
}
```

**注意**：

- WinFrame 创建后自动 `hide()`，需通过代码 `show()` 显示
- 子控件通过 `"children"` 属性自动添加到客户区域（ClientPanel）
- `"resizable": false` 时边缘热区不响应缩放，光标保持缺省样式
- `"edgeMargin"` 控制边缘热区宽度（local 单位，默认 4.0px）
- 颜色通过 `"colors"` 对象的多个子字段分别控制不同区域的独立颜色

#### ColorPicker

```jsonc
{
    "type": "color-picker",
    "color": "#FF6633FF",                              // 初始颜色（hex）
    "presets": ["#FF0000FF", "#00FF00FF", "#0000FFFF"], // 预设色块数组
    "presetLayout": { "cols": 8, "rows": 2 },          // 预设面板网格布局
    "swatchSize": 16.0,                                 // 关闭状态色块尺寸（float）
    "closedFontSize": 14,                               // 关闭状态 hex 文本字号
    "closedTextColor": "#FFFFFFFF",                     // 关闭状态 hex 文本颜色
    "popupBGColor": "#303030FF",                        // 弹出面板背景色
    "events": {
        "onColorChanged": "handleColorChanged"          // 颜色变更事件
    }
}
```

**字段说明**：


| 字段               | 类型   | 必填 | 默认值            | 说明                     |
| ------------------ | ------ | ---- | ----------------- | ------------------------ |
| `color`            | string | 否   | `"#FFFFFFFF"`     | 初始颜色 hex 字符串      |
| `presets`          | array  | 否   | `[]`              | 预设色块 hex 字符串数组  |
| `presetLayout`     | object | 否   | `{"cols":8,"rows":2}` | 预设面板网格行列数    |
| `swatchSize`       | number | 否   | `16.0`            | 关闭状态色块尺寸         |
| `closedFontSize`   | int    | 否   | `14`              | 关闭状态 hex 文本字号    |
| `closedTextColor`  | string | 否   | `"#FFFFFFFF"`     | 关闭状态 hex 文本颜色    |
| `popupBGColor`     | string | 否   | `"#303030FF"`     | 弹出面板背景色           |

**Standard 通用属性**：`scale`, `visible`, `enabled`, `colors.background`/`border`/`text` 均受支持。

#### ComboBox

```jsonc
{
    "type": "combo-box",
    "items": ["北京", "上海", "广州", "深圳", "杭州", "成都"],  // 下拉列表项
    "selectedIndex": 0,                                        // 初始选中项索引
    "placeholder": "请选择城市",                                 // 占位文本（未选中时显示）
    "arrowWidth": 24.0,                                        // 箭头按钮宽度
    "itemHeight": 24.0,                                        // 下拉列表项高度
    "maxVisibleItems": 6,                                      // 最大可见项数（超出滚动）
    "cycleEnabled": true,                                      // 上下箭头是否循环选中
    "events": {
        "onSelectionChanged": "handleCitySelected"             // 选中变化事件
    }
}
```

**字段说明**：

| 字段               | 类型    | 必填 | 默认值   | 说明                     |
| ------------------ | ------- | ---- | -------- | ------------------------ |
| `items`            | array   | 否   | `[]`     | 下拉列表项字符串数组     |
| `selectedIndex`    | int     | 否   | `-1`     | 初始选中项索引（-1=无）  |
| `placeholder`      | string  | 否   | `""`     | 占位文本                 |
| `arrowWidth`       | number  | 否   | `20.0`   | 箭头按钮宽度             |
| `itemHeight`       | number  | 否   | `22.0`   | 下拉列表项高度           |
| `maxVisibleItems`  | int     | 否   | `8`      | 最大可见项数             |
| `cycleEnabled`     | bool    | 否   | `false`  | 上下箭头是否循环选中     |

**Standard 通用属性**：`scale`, `visible`, `enabled`, `colors.background`/`border`/`text` 均受支持。

#### MenuBar

MenuBar 继承自 ControlImpl，不通过 rect 定位（auto-width 通过 setParent 继承父容器宽度）。支持多级弹出菜单：

```jsonc
{
    "type": "menu-bar",
    "id": "mainMenuBar",
    "font": { "size": 16 },                         // 全局菜单字体大小（静态 setFontSize）
    "barHeight": 32,                                 // 菜单栏高度（可选，缺省自动计算：fontSize × 1.6）
    "menus": [                                       // 顶级菜单项数组
        {
            "caption": "文件(F)",                     // 菜单标题
            "items": [
                { "caption": "新建", "shortcut": "Ctrl+N", "events": { "onClick": "onMenuNew" } },
                { "caption": "打开", "shortcut": "Ctrl+O", "events": { "onClick": "onMenuOpen" }, "enabled": false },
                { "type": "separator" },
                {
                    "caption": "最近文件",
                    "items": [                       // 嵌套 items = SubMenu
                        { "caption": "file1.txt", "events": { "onClick": "onMenuRecent" } }
                    ]
                },
                { "type": "separator" },
                { "caption": "退出", "shortcut": "Alt+F4", "events": { "onClick": "onMenuExit" } }
            ]
        },
        {
            "caption": "编辑(E)",
            "items": [
                { "caption": "撤销", "shortcut": "Ctrl+Z", "events": { "onClick": "onMenuUndo" } },
                { "caption": "重做", "shortcut": "Ctrl+Y", "events": { "onClick": "onMenuRedo" } }
            ]
        }
    ]
}
```

**字段说明**：


| 字段        | 类型   | 必填 | 默认值          | 说明                                             |
| ----------- | ------ | ---- | --------------- | ------------------------------------------------ |
| `type`      | string | ✅   | —              | 固定为`"MenuBar"`                                |
| `id`        | string | 否   | `""`            | 控件标识                                         |
| `font.size` | number | 否   | 14              | 全局菜单字体大小（调用`MenuBar::setFontSize()`） |
| `barHeight` | number | 否   | fontSize × 1.6 | 菜单栏高度                                       |
| `menus`     | array  | ✅   | —              | 顶级菜单条目数组                                 |

**Menu item 字段说明**：


| 字段             | 类型   | 适用类型  | 说明                       |
| ---------------- | ------ | --------- | -------------------------- |
| `caption`        | string | Normal    | 菜单项文本                 |
| `shortcut`       | string | Normal    | 快捷键显示                 |
| `checked`        | bool   | Normal    | 勾选状态                   |
| `enabled`        | bool   | Normal    | 可用状态                   |
| `type`           | string | Separator | `"Separator"` 时渲染分隔线 |
| `items`          | array  | SubMenu   | 嵌套 items → 子菜单       |
| `events.onClick` | string | Normal    | MenuItem 点击事件处理器名  |

**解析规则**：

- `type` 缺失或为 `"Normal"` → Normal 菜单项（需要 `caption`）
- `type` 为 `"Separator"` → 分隔线（忽略其他字段）
- 存在 `items` 数组且非空 → SubMenu 类型（自动递归解析下级菜单）
- `caption` 支持 Unicode/UTF-8，如 `"文件(F)"`

**Z-ordering 保障**：
MenuBar 解析后不加入父容器的子控件列表，而是独立存储在 `LayoutParser::m_menuBars` 中。调用方通过 `getMenuBars()` 获取后，在添加完所有普通控件之后再一次性 `BENCH->addControl(menuBar)`。由于 BENCH 按添加顺序绘制（后添加的绘制在上层），MenuBar 始终绘制在控件树的最顶层，其弹出的下拉菜单不会被其他控件遮挡。

### 4.6 完整示例配置

见 `layouts/test_layout.json`（第 10 节）。

### 4.7 事件绑定

#### 方式 1 — JSON 声明 + registerHandler（自动绑定）

配置文件中声明事件：

```jsonc
{
    "id": "submitBtn",
    "type": "button",
    "events": {
        "onClick": "handleSubmitClick"     // handler 名称字符串
    }
}
```

C++ 代码注册处理器：

```cpp
parser.registerHandler("handleSubmitClick", [](shared_ptr<Control> ctrl) {
    auto btn = dynamic_pointer_cast<Button>(ctrl);
    if (btn) {
        Platform::Log("Button '%s' clicked!", btn->getCaption().c_str());
    }
});
```

自动绑定规则：

- 解析事件时，若 `events` 中的 handler 名称已在 `m_handlers` 中注册，则自动调用对应的 `setOnXxx()` 进行绑定
- 若 handler 未注册，则静默跳过（不报错），以便逐步迁移
- 自动绑定内部通过 `dynamic_pointer_cast` 检查控件类型是否匹配

#### 方式 2 — ID 查找 + 手动绑定

```cpp
// 加载布局
shared_ptr<Control> root = parser.parseLayoutFile("layouts/test_layout.json");
BENCH->addControl(root);

// 通过 ID 查找控件
auto btn = dynamic_pointer_cast<Button>(parser.findControlById("submitBtn"));
if (btn) {
    btn->setOnClick([](shared_ptr<Button> b) {
        Platform::Log("Button clicked via manual binding!");
    });
}

auto editBox = dynamic_pointer_cast<EditBox>(parser.findControlById("nameEdit"));
if (editBox) {
    editBox->setOnTextChanged([](shared_ptr<Control>, string text) {
        Platform::Log("Text changed: %s", text.c_str());
    });
}
```

两种方式可以混合使用，互不冲突。

### 4.8 事件类型


| 控件        | JSON 事件名         | C++ 绑定方法             | 回调签名                                                  |
| ----------- | ------------------- | ------------------------ | --------------------------------------------------------- |
| Button      | `onClick`           | `setOnClick()`           | `void(shared_ptr<Button>)`                                |
| Label       | `onClick`           | `setOnClick()`           | `void(shared_ptr<Label>)`                                 |
| EditBox     | `onTextChanged`     | `setOnTextChanged()`     | `void(shared_ptr<Control>, string)`                       |
| EditBox     | `onEnter`           | `setOnEnter()`           | `void(shared_ptr<Control>)`                               |
| TextArea    | `onTextChanged`     | `setOnTextChanged()`     | `void(shared_ptr<Control>, string)`                       |
| TextArea    | `onEnter`           | `setOnEnter()`           | `void(shared_ptr<Control>)`                               |
| CheckBox    | `onCheckChanged`    | `setOnCheckChanged()`    | `void(shared_ptr<CheckBox>, CheckState, CheckState)`      |
| ProgressBar | `onValueChanged`    | `setOnValueChanged()`    | `void(shared_ptr<ProgressBar>, float, float)`             |
| ScrollBar   | `onPositionChanged` | `setOnPositionChanged()` | `void(shared_ptr<ScrollBar>, float, float, float, float)` |
| MenuItem    | `onClick`           | `setOnClick()`           | `void(shared_ptr<Control>)`                               |
| ComboBox    | `onSelectionChanged` | `setOnSelectionChanged()` | `void(shared_ptr<ComboBox>, int)`                        |

### 4.9 布局引擎（Layout Engine）

#### 4.9.1 概述

布局引擎为容器控件（Panel）提供自动排列子控件的能力，替代手动指定 `x/y` 坐标。引擎挂载到 Panel 后，通过 `reflowChildren()` 根据容器的 `rect` 和子控件的 flex 属性动态计算每个子控件的位置与尺寸。

布局引擎体系设计为可替换：

- `HFlowLayout` — 水平流式布局（子控件从左到右排列）
- `VFlowLayout` — 垂直流式布局（子控件从上到下排列）
- `AnchorLayout` — 锚点布局（子控件相对于容器边角/中心定位）
- `GridLayout` — 网格布局（子控件按行列网格排列，支持跨行列）
- 可扩展：实现 `LayoutEngine` 接口即可添加新布局类型

#### 4.9.2 JSON 配置方式

在 Panel 的 JSON 字段中添加 `layout` 对象即可启用布局引擎：

```jsonc
{
    "type": "panel",
    "rect": { "x": 10, "y": 190, "w": 780, "h": 50 },
    "bgColor": "#353535FF",
    "layout": {
        "type": "h-flow",                        // "HFlow" | "VFlow"
        "gap": 4,                                // 子控件之间的间距（像素）
        "padding": {                             // 容器内边距
            "left": 4, "top": 4,
            "right": 4, "bottom": 4
        }
    },
    "children": [ /* ... */ ]
}
```

**layout 字段说明**：


| 字段      | 类型   | 必填   | 默认值      | 说明                   |
| --------- | ------ | ------ | ----------- | ---------------------- |
| `type`    | string | **是** | `"HFlow"`   | `"HFlow"` 或 `"VFlow"` |
| `gap`     | number | 否     | `0`         | 相邻子控件间距（像素） |
| `padding` | object | 否     | `{0,0,0,0}` | 容器内边距             |

#### 4.9.3 子控件 flowWeight（flex 权重）

每个子控件可以通过 `flowWeight` 字段控制其在流式方向上的弹性比例：

```jsonc
{
    "type": "button",
    "rect": { "x": 0, "y": 0, "w": 80, "h": 42 },  // 初始 rect
    "flowWeight": 2,                                   // flex 权重（可选）
    "caption": "Flex2"
}
```

规则：

- **`flowWeight > 0`**：弹性控件。在流式方向上，宽度（HFlow）或高度（VFlow）按 `flowWeight` 比例分配剩余空间
- **`flowWeight` 缺失或为 `0`**：固定尺寸控件。尺寸由 `rect.w`（HFlow）或 `rect.h`（VFlow）决定，布局引擎不改变该方向尺寸
- **垂直方向**：HFlow 中所有子控件高度 = `(容器高度 - padding上下) - margin上下`；VFlow 中所有子控件宽度 = `(容器宽度 - padding左右) - margin左右`
- **子控件的 `margin`** 会被布局引擎计入间距计算

#### 4.9.4 计算示例

**HFlow 示例**（3 个按钮，权重 1:2:1，gap=4，padding=4）：

```
容器宽度 = 780
内边距 left/right = 4
间隙 = 4 * (3-1) = 8
可用宽度 = 780 - 4 - 4 - 8 = 764
flexUnit = 764 / (1+2+1) = 191
  → 按钮1: width = 191 * 1 = 191
  → 按钮2: width = 191 * 2 = 382
  → 按钮3: width = 191 * 1 = 191
```

**VFlow 示例**（3 个按钮，固定 + flexWeight:1 + 固定）：

```
容器高度 = 200
内边距 top/bottom = 4
间隙 = 4 * (3-1) = 8
固定高度 = 40 + 40 = 80
可用高度 = 200 - 4 - 4 - 8 - 80 = 104
  → 按钮1: height = 40 (固定)
  → 按钮2: height = 104 * 1 = 104 (flex 填满剩余)
  → 按钮3: height = 40 (固定)
```

#### 4.9.5 架构设计

```
LayoutEngine (抽象基类)
 ├─ HFlowLayout  ── 水平流式布局
 ├─ VFlowLayout  ── 垂直流式布局
 └─ (可扩展)     ── GridLayout / AnchorLayout 等

ControlImpl
 └─ m_children          — 子控件列表
 └─ getMargin()         — 子控件边距（布局引擎读取）

Panel (继承 ControlImpl)
 ├─ m_layoutEngine      — 持有的布局引擎指针
 ├─ m_flowItemProps     — 子控件 → flowWeight 映射表
 ├─ setLayoutEngine()   — 挂载布局引擎
 ├─ setChildFlowProps() — 设置单个子控件的 flex 属性
 └─ reflowChildren()    — 重新计算所有子控件位置（由外部调用）
```

#### 4.9.6 完整 JSON 示例

```jsonc
{
    "type": "panel",
    "id": "hflowDemo",
    "rect": { "x": 10, "y": 200, "w": 600, "h": 50 },
    "bgColor": "#353535FF",
    "borderColor": "#606060FF",
    "layout": {
        "type": "h-flow",
        "gap": 8,
        "padding": { "left": 6, "top": 6, "right": 6, "bottom": 6 }
    },
    "children": [
        {
            "type": "button",
            "rect": { "x": 0, "y": 0, "w": 80, "h": 38 },
            "flowWeight": 1,
            "caption": "左"
        },
        {
            "type": "button",
            "rect": { "x": 0, "y": 0, "w": 80, "h": 38 },
            "flowWeight": 2,
            "caption": "中 (x2)"
        },
        {
            "type": "button",
            "rect": { "x": 0, "y": 0, "w": 80, "h": 38 },
            "flowWeight": 1,
            "caption": "右"
        }
    ]
}
```

#### 4.9.7 注意事项

1. **布局触发的时机**：`reflowChildren()` 需要在 `panel->create()` 之前调用。在 LayoutParser 中，解析完所有子控件和 layout 配置后，先调用 `reflowChildren()` 设定子控件 rect，再调用 `panel->create()`。
2. **响应式重排**：重排自动在两种情况下触发：① `Panel::setRect()` 被调用时（父容器布局引擎或外部代码调整了该 Panel 的尺寸）→ auto-reflowChildren()；② `Panel::resized()` 被调用时（窗口 resize 事件→Bench 收到新尺寸）→ reflowChildren() + resolveChildPercentages()。注意：resize 事件会自动传播到 **Bench 的直接子 Panel**，然后由子 Panel 的 `resized()` 解析百分比子控件。但不会递归传播到孙子 Panel（它们需要父容器布局引擎通过 `setRect()` 分配新尺寸）。
3. **百分比尺寸**：rect 的 `x/y/w/h` 支持百分比字符串值（如 `"50%"`），相对父容器的对应尺寸计算实际像素值。百分比值存储在 `SRect` 的 `xIsPct/xPct` 等字段中，在 `Panel::resolveChildPercentages()` 中根据父容器 rect 解析为像素值。百分比解析在初始化和窗口 resize 时各执行一次。
4. **坐标系统**：布局引擎计算的子控件坐标是相对容器的本地坐标（从 `(0,0)` 开始），与 UI 框架的父子坐标约定一致。
5. **初始 rect**：子控件的初始 `rect` 只用于固定尺寸子控件的尺寸读取，弹性子控件的 `rect.w`（VFlow 为 `rect.h`）会被布局引擎覆盖。
6. **可见性**：布局引擎自动跳过 `getVisible() == false` 的子控件。

#### 4.9.8 Anchor 布局（锚点布局）

Anchor 布局将子控件锚定到容器的特定边角或中心，支持偏移量微调。适用于固定位置的 UI 元素（如返回按钮、关闭按钮、状态指示器）。

##### JSON 配置

```jsonc
{
    "type": "panel",
    "layout": {
        "type": "anchor",
        "padding": { "left": 4, "top": 4, "right": 4, "bottom": 4 }
    },
    "children": [
        {
            "type": "button",
            "rect": { "x": 0, "y": 0, "w": 80, "h": 30 },
            "anchor": "top-right",                       // 锚点模式
            "anchorOffset": { "left": 0, "top": 0, "right": 4, "bottom": 0 },  // 偏移量
            "caption": "Close"
        }
    ]
}
```

##### 锚点模式


| 模式             | 定位方式   | 说明                                                        |
| ---------------- | ---------- | ----------------------------------------------------------- |
| `top-left`       | 左上角固定 | 默认模式，`offset.left` / `offset.top` 决定距离左上角的偏移 |
| `top-center`     | 顶部居中   | 水平居中，`offset.left` 提供额外水平偏移                    |
| `top-right`      | 右上角固定 | `offset.right` 决定距离右侧的偏移                           |
| `mid-left`       | 左方居中   | 垂直居中，`offset.top` 提供额外垂直偏移                     |
| `CENTER`         | 正中心     | 水平和垂直均居中                                            |
| `mid-right`      | 右方居中   | 垂直居中，靠右对齐                                          |
| `bottom-left`    | 左下角固定 | `offset.bottom` 决定距离底部的偏移                          |
| `bottom-center`  | 底部居中   | 水平居中，靠底部对齐                                        |
| `bottom-right`   | 右下角固定 | `offset.right` / `offset.bottom` 决定距离右下角的偏移       |
| `top-stretch`    | 顶部拉伸   | 宽度填满容器（减去`offset.left+offset.right`），顶部固定    |
| `bottom-stretch` | 底部拉伸   | 宽度填满容器，底部固定                                      |
| `left-stretch`   | 左侧拉伸   | 高度填满容器（减去`offset.top+offset.bottom`），左侧固定    |
| `right-stretch`  | 右侧拉伸   | 高度填满容器，右侧固定                                      |
| `stretch-x`      | 横向拉伸   | X/宽度填满容器（减 offset.left+right），Y/高度不变；CR20261205001 |
| `stretch-y`      | 纵向拉伸   | Y/高度填满容器（减 offset.top+bottom），X/宽度不变；CR20261205001 |
| `FILL`           | 填满容器   | 宽高均填满容器（减去四边偏移量）                            |

> CR20261205001：`stretch-x` / `stretch-y` 为跨轴-only anchor，用于 Splitter linked 的“跨轴固定、轴向可调”；Splitter 组级模式 `linked-layout-mode=manual|flow|priority`，组内无 anchor/三成员同跨轴-only → manual；h/v-flow → flow；其他 anchor/grid → priority（linked 自动拉伸禁用）。

##### 偏移量说明

`anchorOffset` 是可选字段，使用 `{left, top, right, bottom}` 结构，语义取决于锚点模式：

- **`top-left`**：使用 `offset.left` 和 `offset.top`（距左上角的距离）
- **`top-right`**：使用 `offset.right` 和 `offset.top`（距右上角的距离）
- **`CENTER`**：使用 `offset.left` 和 `offset.top`（居中后的额外位移）
- **`FILL`**：四边偏移量都使用，控制与容器边缘的间距

##### 完整示例

```jsonc
{
    "type": "panel",
    "rect": { "x": 10, "y": 540, "w": 780, "h": 90 },
    "layout": {
        "type": "anchor",
        "padding": { "left": 4, "top": 4, "right": 4, "bottom": 4 }
    },
    "children": [
        { "type": "button", "rect": { "w": 80, "h": 30 }, "anchor": "top-left",      "caption": "TL" },
        { "type": "button", "rect": { "w": 80, "h": 30 }, "anchor": "top-right",     "caption": "TR",
          "anchorOffset": { "right": 4 } },
        { "type": "button", "rect": { "w": 80, "h": 30 }, "anchor": "bottom-left",   "caption": "BL",
          "anchorOffset": { "bottom": 4 } },
        { "type": "button", "rect": { "w": 80, "h": 30 }, "anchor": "bottom-right",  "caption": "BR",
          "anchorOffset": { "right": 4, "bottom": 4 } },
        { "type": "button", "rect": { "w": 100, "h": 30 }, "anchor": "CENTER",       "caption": "CENTER" },
        { "type": "button", "rect": { "w": 100, "h": 30 }, "anchor": "FILL",         "caption": "FILL bar",
          "anchorOffset": { "left": 90, "top": 32, "right": 90, "bottom": 4 } }
    ]
}
```

##### 架构说明

Anchor 布局通过 `LayoutEngine::applyAnchor()` 虚方法实现，与 Flow 布局共用相同的 `reflowChildren()` 调度入口：

```
Panel::reflowChildren()
  ├─ getType() == "Anchor" → applyAnchor(containerRect, children, anchorProps)
  └─ 其他 → apply(containerRect, children, flowProps)
```

子控件锚点信息存储于 `Panel::m_anchorItemProps`（`unordered_map<Control*, AnchorInfo>`），通过 `Panel::setChildAnchorProps()` 设置。Anchor 模式不涉及 flex 权重计算，子控件的 `rect.w` 和 `rect.h` 保持初始值（FILL/STRETCH 模式除外，它们会覆盖对应方向的尺寸）。注意，`Panel::setRect()` 在 Anchor 布局中同样会触发自动重排，确保嵌套 Panel 的响应式级联。

#### 4.9.9 Grid 布局（网格布局）

Grid 布局将容器划分为行列网格，子控件通过 `grid` 属性指定所在单元格（支持跨行列）。适用于表格、仪表盘、图标网格等规整布局。

##### JSON 配置

```jsonc
{
    "type": "panel",
    "layout": {
        "type": "grid",
        "columns": ["1fr", "2fr", "100px"],      // 列定义
        "rows": ["30px", "1fr", "auto"],          // 行定义
        "gap": 4,
        "padding": { "left": 4, "top": 4, "right": 4, "bottom": 4 }
    },
    "children": [
        {
            "type": "button",
            "rect": { "x": 0, "y": 0, "w": 0, "h": 0 },
            "grid": { "row": 0, "col": 0, "rowSpan": 1, "colSpan": 1 },
            "caption": "Cell (0,0)"
        }
    ]
}
```

##### 行列尺寸类型


| 类型    | JSON 格式          | 含义                                                  |
| ------- | ------------------ | ----------------------------------------------------- |
| `Fixed` | `"100px"` 或 `100` | 固定像素尺寸                                          |
| `Flex`  | `"1fr"`            | 弹性比例，占用剩余空间的对应权重                      |
| `Auto`  | `"auto"`           | 由子控件内容决定（取该列/行所有子控件的最大初始尺寸） |

##### 子控件 grid 属性


| 字段      | 类型 | 默认值 | 说明                  |
| --------- | ---- | ------ | --------------------- |
| `row`     | int  | 0      | 网格行索引（从0开始） |
| `col`     | int  | 0      | 网格列索引（从0开始） |
| `rowSpan` | int  | 1      | 跨行数                |
| `colSpan` | int  | 1      | 跨列数                |

##### 算法流程

```
1. 解析列尺寸：
   - Fixed: 直接使用像素值
   - Auto: 遍历该列所有子控件，取最大初始宽 / colSpan
   - Flex: sum(fixed+auto) → 剩余宽度 → 按 flex 权重分配

2. 解析行尺寸（同列的逻辑）

3. 构建累积偏移数组 colX[] / rowY[]

4. 定位子控件：
   x = colX[col]
   y = rowY[row]
   w = colX[col+colSpan] - colX[col] - gap
   h = rowY[row+rowSpan] - rowY[row] - gap
```

##### 完整示例

```jsonc
{
    "type": "panel",
    "rect": { "x": 10, "y": 670, "w": 780, "h": 200 },
    "layout": {
        "type": "grid",
        "columns": ["1fr", "2fr", "100px"],
        "rows": ["30px", "1fr", "30px"],
        "gap": 4,
        "padding": { "left": 4, "top": 4, "right": 4, "bottom": 4 }
    },
    "children": [
        { "type": "button", "rect": { "w": 0, "h": 0 },
          "grid": { "row": 0, "col": 0 }, "caption": "(0,0)" },
        { "type": "button", "rect": { "w": 0, "h": 0 },
          "grid": { "row": 0, "col": 1, "colSpan": 2 }, "caption": "(0,1) span2" },
        { "type": "button", "rect": { "w": 0, "h": 0 },
          "grid": { "row": 1, "col": 0 }, "caption": "(1,0)" },
        { "type": "button", "rect": { "w": 0, "h": 0 },
          "grid": { "row": 1, "col": 1 }, "caption": "(1,1)" },
        { "type": "button", "rect": { "w": 0, "h": 0 },
          "grid": { "row": 1, "col": 2, "rowSpan": 2 }, "caption": "span\n2rows" },
        { "type": "button", "rect": { "w": 0, "h": 0 },
          "grid": { "row": 2, "col": 0 }, "caption": "(2,0)" },
        { "type": "button", "rect": { "w": 0, "h": 0 },
          "grid": { "row": 2, "col": 1 }, "caption": "(2,1)" }
    ]
}
```

##### 架构说明

Grid 布局通过 `LayoutEngine::applyGrid()` 虚方法实现，与 Flow/Anchor 共用 `reflowChildren()` 调度入口：

```
Panel::reflowChildren()
  ├─ getType() == "Grid"   → applyGrid(containerRect, children, gridProps)
  ├─ getType() == "Anchor" → applyAnchor(containerRect, children, anchorProps)
  └─ 其他                  → apply(containerRect, children, flowProps)
```

子控件网格信息存储于 `Panel::m_gridItemProps`（`unordered_map<Control*, GridItemProps>`），通过 `Panel::setChildGridProps()` 设置。GridSize 解析在 `LayoutParser::parseGridSize()` 中处理三种类型（`"1fr"` → Flex、`"100px"` → Fixed、`"auto"` → Auto）。行列定义在 `GridLayout` 对象中，通过 `setColumns()` / `setRows()` 注入。由于 `Panel::setRect()` 集成了自动重排，Grid 布局的嵌套 Panel 在父容器调整大小时会级联重排子网格。

### 5.1 头文件完整定义

```cpp
// include/LayoutParser.h
#ifndef LayoutParserH
#define LayoutParserH

#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <filesystem>
#include "SColor.h"
#include "nlohmann/json.hpp"
#include "ControlBase.h"
#include "Label.h"
#include "Button.h"
#include "EditBox.h"
#include "TextArea.h"
#include "CheckBox.h"
#include "ProgressBar.h"
#include "ScrollBar.h"
#include "Panel.h"

using namespace std;
using json = nlohmann::json;
namespace fs = std::filesystem;

class LayoutParser {
public:
    LayoutParser();
    ~LayoutParser() = default;

    // ========== 布局加载 ==========

    /**
     * @brief 从 JSON 字符串解析布局
     * @param jsonContent JSON 字符串
     * @return 顶层控件（通常为 Panel），nullptr 表示解析失败
     */
    shared_ptr<Control> parseLayout(const string& jsonContent);

    /**
     * @brief 从 JSON 文件解析布局
     * @param jsonPath 配置文件路径
     * @return 顶层控件，nullptr 表示解析失败
     */
    shared_ptr<Control> parseLayoutFile(const fs::path& jsonPath);

    // ========== 事件绑定方式 2：ID 查找 ==========

    /**
     * @brief 通过 ID 查找已解析的控件
     * @param id 控件 ID（JSON 中 id 字段）
     * @return 控件指针，未找到时返回 nullptr
     */
    shared_ptr<Control> findControlById(const string& id);

    /**
     * @brief 获取所有已解析控件的 ID 列表
     * @return ID 字符串集合
     */
    vector<string> getAllControlIds() const;

    // ========== 事件绑定方式 1：注册处理器 ==========

    /**
     * @brief 注册事件处理器（解析时自动绑定）
     * @param name JSON events 中引用的处理器名称
     * @param handler 处理函数，接收 Control 基类指针
     */
    void registerHandler(const string& name,
                         function<void(shared_ptr<Control>)> handler);

    /**
     * @brief 移除已注册的处理器
     * @param name 处理器名称
     */
    void unregisterHandler(const string& name);

    /**
     * @brief 移除所有已注册的处理器
     */
    void clearHandlers();

    // ========== 状态管理 ==========

    /**
     * @brief 清除已解析的控件树和 ID 映射（不清除处理器）
     */
    void clear();

    /**
     * @brief 完全重置（清除控件树和所有处理器）
     */
    void reset();

private:
    // ========== 内部状态 ==========
    unordered_map<string, shared_ptr<Control>> m_controlsById;
    unordered_map<string, function<void(shared_ptr<Control>)>> m_handlers;

    // ========== 错误追踪 ==========

    /**
     * @brief 当前解析的 JSON 行号（用于错误定位）
     * 在 parseLayout 和 parseLayoutFile 开始时设置
     */
    int m_currentLineNo;

    /**
     * @brief 当前解析的 JSON Path（如 "controls[2].children[1].rect"）
     * 用于精确定位出错控件
     */
    string m_currentJsonPath;

    /**
     * @brief 日志辅助宏 — 在 Platform::Log 中注入行号和路径信息
     *
     * 使用示例：
     *   PARSE_ERROR("type field is missing at %s", m_currentJsonPath.c_str());
     *   // 输出示例：
     *   [LayoutParser] [Line 42] [controls[0].children[2]] ERROR: type field is missing
     */
    // 具体实现见 LogContext 辅助函数

    /**
     * @brief 输出带上下文的错误日志（严重级别）
     * @param message 错误描述
     */
    void logError(const string& message) const;
    /**
     * @brief 输出带上下文的警告日志
     * @param message 警告描述
     */
    void logWarn(const string& message) const;

    /**
     * @brief 更新当前解析路径（进入子节点时调用）
     * @param path 子路径，如 "controls[2]" 或 "rect"
     */
    void pushJsonPath(const string& segment);
    void popJsonPath();

    // ========== 控件工厂（按 type 分发） ==========

    /**
     * @brief 通用控件解析入口
     * @param j JSON 对象
     * @param parent 父控件指针
     * @return 创建的控件，nullptr 表示解析失败
     */
    shared_ptr<Control> parseControl(const json& j, Control* parent);

    // ========== 各控件专用解析函数 ==========

    shared_ptr<Label>       parseLabel(const json& j, Control* parent);
    shared_ptr<Button>      parseButton(const json& j, Control* parent);
    shared_ptr<EditBox>     parseEditBox(const json& j, Control* parent);
    shared_ptr<TextArea>    parseTextArea(const json& j, Control* parent);
    shared_ptr<CheckBox>    parseCheckBox(const json& j, Control* parent);
    shared_ptr<ProgressBar> parseProgressBar(const json& j, Control* parent);
    shared_ptr<ScrollBar>   parseScrollBar(const json& j, Control* parent);
    shared_ptr<Panel>       parsePanel(const json& j, Control* parent);
    shared_ptr<WinFrame>    parseWinFrame(const json& j, Control* parent);

    // ========== 通用属性解析工具 ==========

    /**
     * @brief 解析通用属性并设置到控件
     * 包括: rect, scale, margin, visible, enabled, colors
     */
    void parseCommonProperties(shared_ptr<ControlImpl> ctrl, const json& j);

    /**
     * @brief 解析事件绑定并自动绑定
     */
    void parseEvents(shared_ptr<ControlImpl> ctrl, const json& j);

    /**
     * @brief 解析子控件列表（递归）
     */
    void parseChildren(shared_ptr<Control> container, const json& j);

    // ========== 基础类型解析 ==========

    /**
     * @brief 解析 rect 对象 {"x","y","w","h"}
     */
    SRect parseRect(const json& j);

    /**
     * @brief 解析 margin 对象 {"left","top","right","bottom"}
     */
    Margin parseMargin(const json& j);

    /**
     * @brief 解析颜色值，支持两种格式
     * 格式1: "#RRGGBB" / "#RRGGBBAA"
     * 格式2: {"r","g","b","a"}
     * @return 解析后的 SColor，解析失败返回默认值
     */
    SColor parseColor(const json& j);

    /**
     * @brief 解析状态颜色（4 状态）
     * @param j 颜色对象（含 normal/hover/pressed/disabled 子字段）
     * @param type 颜色类型（用于获取系统默认值）
     */
    StateColor parseStateColor(const json& j, StateColor::Type type);

    /**
     * @brief 解析字体设置
     * @return FontName 枚举值，解析失败返回默认字体
     */
    FontName parseFontName(const string& name);

    /**
     * @brief 解析对齐模式字符串
     * @return AlignmentMode，解析失败返回默认值
     */
    AlignmentMode parseAlignment(const string& align);

    /**
     * @brief 解析字体样式字符串
     * @return int 位标志值（0=NORMAL, 1=BOLD, 2=ITALIC, 4=UNDERLINE, 8=STRIKETHROUGH）
     */
    int parseFontStyle(const string& style);
};

#endif
```

### 5.2 解析流程详细说明

#### parseLayoutFile 完整流程

```
parseLayoutFile(path)
  │
  ├─ 1. 检查文件是否存在
  │     ├─ 不存在 → logError("[LayoutParser] ERROR: Layout file not found: <path>")
  │     └─ return nullptr
  │
  ├─ 2. 读取文件到 string
  │     ├─ 读取失败 → logError("[LayoutParser] ERROR: Failed to read layout file: <path>")
  │     └─ return nullptr
  │
  └─ 3. 调用 parseLayout(jsonString)
        └─ 解析时所有行号从第 1 行开始计数
```

#### parseLayout 完整流程

```
parseLayout(jsonString)
  │
  ├─ 1. json::parse(jsonString) — 使用 try/catch 捕获 parse_error
  │     ├─ 成功 → 继续
  │     ├─ 失败 → 从异常 e.byte 通过 byteOffsetToLineNo 转为行号
  │     │       → logError("[LayoutParser] [Line %d] JSON parse error: %s",
  │     │                      lineNo, e.what())
  │     │       → return nullptr
  │
  ├─ 2. 初始化追踪状态
  │     ├─ m_currentLineNo = 1
  │     ├─ m_currentJsonPath = "root"
  │
  ├─ 3. 检查 controls 是否存在且为数组
  │     └─ 缺失/非数组 → logError("'controls' array is required") → return nullptr
  │
  ├─ 4. 遍历 controls 数组（索引 i = 0, 1, 2...）
  │     └─ 对每个元素调用 parseControl(j, parent=nullptr, index=i)
  │
  ├─ 5. 如果 controls 数组为空
  │     └─ logWarn("'controls' array is empty")
  │
  └─ 6. 返回解析后的根控件
```

#### parseControl 完整流程

```
parseControl(j, parent, index)
  │
  ├─ 1. 构建路径标识：如 "controls[2]"
  │     └─ pushJsonPath("controls[" + to_string(index) + "]")
  │
  ├─ 2. 检查 j 中是否包含 "type" 字段
  │     └─ 缺失 → logError("'type' field is required") → popJsonPath → return nullptr
  │
  ├─ 3. 读取 type 字符串 → 分发到对应解析函数
  │     ├─ "Label"       → parseLabel(j, parent)
  │     ├─ "Button"      → parseButton(j, parent)
  │     ├─ "EditBox"     → parseEditBox(j, parent)
  │     ├─ "TextArea"    → parseTextArea(j, parent)
  │     ├─ "CheckBox"    → parseCheckBox(j, parent)
  │     ├─ "ProgressBar" → parseProgressBar(j, parent)
  │     ├─ "ScrollBar"   → parseScrollBar(j, parent)
  │     ├─ "ComboBox"    → parseComboBox(j, parent)
  │     ├─ "Slider"      → parseSlider(j, parent)
  │     ├─ "ColorPicker" → parseColorPicker(j, parent)
  │     ├─ "Panel"       → parsePanel(j, parent)
  │     ├─ "WinFrame"    → parseWinFrame(j, parent)
  │     ├─ "MenuBar"     → parseMenuBar(j, parent)
  │     └─ 其他          → logWarn("unknown control type \"" + type + "\", skipping") → popJsonPath → return nullptr
  │
  ├─ 4. 解析完成 → popJsonPath → return 控件
```

#### parseLabel 完整流程

```
parseLabel(j, parent)
  │
  ├─ 1. pushJsonPath("rect")
  │     └─ 解析 rect → 若缺失则 logError + return nullptr
  │     └─ popJsonPath
  │
  ├─ 2. 解析 scale (可选，默认为 1.0)
  │
  ├─ 3. 创建 Label(make_shared<Label>(parent, rect, xScale, yScale))
  │     └─ 创建失败 → logError("failed to create Label") → return nullptr
  │
  ├─ 4. 设置通用属性
  │     └─ parseCommonProperties(label, j)
  │
  ├─ 5. 解析 Label 特有属性（每个字段解析前 push/pop 路径）
  │     ├─ pushJsonPath("font") → 解析字体 → popJsonPath
  │     ├─ pushJsonPath("shadow") → 解析阴影 → popJsonPath
  │     └─ 其他简单字段直接解析
  │
  ├─ 6. 解析事件绑定
  │     └─ parseEvents(label, j)
  │
  ├─ 7. 注册 ID（若有）
  │
  ├─ 8. 调用 label->create()
  │
  └─ 9. return label
```

#### parseButton 完整流程

```
parseButton(j, parent)
  │
  ├─ 1. 解析 rect + scale → 创建 Button
  │
  ├─ 2. parseCommonProperties (通用属性)
  │
  ├─ 3. 解析 caption（二选一，captionLabel 优先）
  │     ├─ j["captionLabel"] 存在 → 使用 LabelBuilder 创建完整 Label
  │     │     ├─ caption / font(name,size,style) / alignment
  │     │     └─ shadow(enabled,offset) / colors(text,textShadow)
  │     │     → btn->setCaptionLabel(label)
  │     └─ captionLabel 不存在 → 简单方式
  │           ├─ j["caption"]        → setCaption
  │           ├─ j["captionSize"]    → setCaptionSize
  │           └─ j["enableTextShadow"] → setTextShadowEnable
  │
  ├─ 4. 解析 Actors（状态图片）
  │     ├─ j["actors"]["normal"]   → setNormalStateActor
  │     ├─ j["actors"]["hover"]    → setHoverStateActor
  │     ├─ j["actors"]["pressed"]  → setPressedStateActor
  │     └─ j["actors"]["disabled"] → setDisabledStateActor
  │
  ├─ 5. 解析 LuotiAni（粒子动画，异常安全）
  │     ├─ j["luotiAni"] 存在 → try-catch：相对路径拼 GetBasePath →
  │     │     LuotiAni(btn.get(), 1.0f, 1.0f) 构造（scale 恒 1.0，防双重缩放）+ loadAniDesc
  │     │     （不 prepare/play——挂树后经 Button::setRenderDevice → 延迟 prepare）
  │     └─ 加载失败 → logWarn（不崩溃）
  │
  ├─ 6. parseEvents
  │     └─ j["events"]["onClick"] → btn->setOnClick(lambda)
  │
  ├─ 7. 注册 ID
  │
  ├─ 8. btn->create()
  │
  └─ 9. return btn
```

#### parseEditBox 完整流程

```
parseEditBox(j, parent)
  │
  ├─ 1. 解析 rect + scale → 创建 EditBox
  │
  ├─ 2. parseCommonProperties
  │
  ├─ 3. 解析 EditBox 特有属性
  │     ├─ j["text"]           → setText
  │     ├─ j["placeholder"]    → setPlaceholder
  │     ├─ j["passwordMode"]   → setPasswordMode
  │     ├─ j["passwordChar"]   → setPasswordChar
  │     ├─ j["font"]["name"]   → setFont
  │     ├─ j["font"]["size"]   → setFontSize
  │     ├─ j["alignment"]      → setAlignmentMode
  │     └─ j["margin"]         → setMargin
  │
  ├─ 4. parseEvents
  │     ├─ j["events"]["onTextChanged"] → editBox->setOnTextChanged(lambda)
  │     └─ j["events"]["onEnter"]       → editBox->setOnEnter(lambda)
  │
  ├─ 5. 注册 ID
  │
  ├─ 6. editBox->create()
  │
  └─ 7. return editBox
```

#### parsePanel 完整流程

```
parsePanel(j, parent)
  │
  ├─ 1. 解析 rect + scale → 创建 Panel
  │
  ├─ 2. parseCommonProperties
  │
  ├─ 3. 解析 Panel 特有属性
  │     ├─ j["transparent"]    → setTransparent
  │     ├─ j["borderVisible"]  → (Panel 没有 setBorderVisible, 通过 setBorderStateColor 控制)
  │     ├─ j["bgColor"]        → setBackgroundStateColor(single color for normal state)
  │     └─ j["borderColor"]    → setBorderStateColor(single color for normal state)
  │
  ├─ 4. （Panel 没有事件）
  │
  ├─ 5. 注册 ID
  │
  ├─ 6. 解析子控件
  │     └─ parseChildren(panel, j)
  │         ├─ j["children"] → 遍历数组
  │         └─ 每个子元素 → parseControl(child, panel) → panel->addControl(result)
  │
  ├─ 7. panel->create()
  │
  └─ 8. return panel
```

#### parseTextArea 完整流程

```
parseTextArea(j, parent)
  │
  ├─ 1. 解析 rect + scale → 创建 TextArea
  │     └─ TextArea 继承 EditBox，支持 EditBox 所有属性
  │
  ├─ 2. parseCommonProperties
  │
  ├─ 3. 解析 TextArea 特有属性
  │     ├─ j["text"]           → setText
  │     ├─ j["placeholder"]    → setPlaceholder
  │     ├─ j["wordWrap"]       → setWordWrap
  │     ├─ j["lineHeight"]     → setLineHeight
  │     ├─ j["scrollBarThickness"] → setScrollBarThickness
  │     ├─ j["font"]["name"]   → setFont
  │     ├─ j["font"]["size"]   → setFontSize
  │     └─ j["alignment"]      → setAlignmentMode
  │
  ├─ 4. parseEvents
  │
  ├─ 5. 注册 ID
  │
  ├─ 6. textArea->create()
  │
  └─ 7. return textArea
```

#### parseCheckBox 完整流程

```
parseCheckBox(j, parent)
  │
  ├─ 1. 解析 rect + scale → 创建 CheckBox
  │
  ├─ 2. parseCommonProperties
  │
  ├─ 3. 解析 CheckBox 特有属性
  │     ├─ j["caption"]       → getCaption()->setCaption
  │     ├─ j["captionSize"]   → getCaption()->setFontSize
  │     ├─ j["checkState"]    → setCheckState (parse 枚举字符串)
  │     ├─ j["style"]         → setStyle
  │     ├─ j["layout"]        → setLayout
  │     ├─ j["verticalAlign"] → setVerticalAlign
  │     ├─ j["sizeRatio"]     → setSizeRatio
  │     ├─ j["triState"]      → setTriStateEnabled
  │     └─ j["colors"] 中的控件特有颜色
  │         ├─ checkColor        → setCheckColor
  │         ├─ crossColor        → setCrossColor
  │         ├─ indeterminateColor→ setIndeterminateColor
  │         └─ boxBorderColor    → setBoxBorderColor
  │
  ├─ 4. parseEvents
  │     └─ onCheckChanged → setOnCheckChanged
  │
  ├─ 5. 注册 ID
  │
  ├─ 6. checkBox->create()
  │
  └─ 7. return checkBox
```

#### parseProgressBar 完整流程

```
parseProgressBar(j, parent)
  │
  ├─ 1. 解析 rect + scale → 创建 ProgressBar
  │
  ├─ 2. parseCommonProperties
  │
  ├─ 3. 解析 ProgressBar 特有属性
  │     ├─ j["value"]           → setValue
  │     ├─ j["range"]["min"]    → setRange min
  │     ├─ j["range"]["max"]    → setRange max
  │     ├─ j["style"]           → setStyle (parse 枚举)
  │     ├─ j["textMode"]        → setTextMode
  │     ├─ j["customText"]      → setCustomText
  │     ├─ j["animationSpeed"]  → setAnimationSpeed
  │     ├─ j["font"]["name"]    → setFont
  │     ├─ j["font"]["size"]    → setFontSize
  │     ├─ j["alignment"]       → setAlignmentMode
  │     └─ j["colors"] 中的控件特有颜色
  │         ├─ progressColor    → setProgressColor
  │         └─ backgroundColor  → setBackgroundColor
  │
  ├─ 4. parseEvents
  │     └─ onValueChanged → setOnValueChanged
  │
  ├─ 5. 注册 ID
  │
  ├─ 6. progressBar->create()
  │
  └─ 7. return progressBar
```

#### parseScrollBar 完整流程

```
parseScrollBar(j, parent)
  │
  ├─ 1. 解析 rect + scale → 创建 ScrollBar
  │
  ├─ 2. parseCommonProperties
  │
  ├─ 3. 解析 ScrollBar 特有属性
  │     ├─ j["orientation"]    → setOrientation (parse 枚举)
  │     ├─ j["value"]          → setValue
  │     ├─ j["range"]["min"]   → setRange min
  │     ├─ j["range"]["max"]   → setRange max
  │     ├─ j["pageSize"]       → setPageSize
  │     ├─ j["stepSize"]       → setStepSize
  │     └─ j["thickness"]      → setThickness
  │
  ├─ 4. parseEvents
  │     └─ onPositionChanged → setOnPositionChanged
  │
  ├─ 5. 注册 ID
  │
  ├─ 6. scrollBar->create()
  │
  └─ 7. return scrollBar
```

#### parseWinFrame 完整流程

```
parseWinFrame(j, parent)
  │
  ├─ 1. 解析 rect + scale → 创建 WinFrame
  │
  ├─ 2. parseCommonProperties
  │
  ├─ 3. 解析 WinFrame 特有属性
  │     ├─ j["title"]          → setTitle
  │     ├─ j["edgeMargin"]     → setEdgeMargin
  │     └─ j["resizable"]      → setResizable
  │
  ├─ 4. 解析颜色
  │     ├─ colors["background"]  → setBackgroundStateColor
  │     ├─ colors["border"]      → setBorderStateColor
  │     ├─ colors["titleBar"]    → 传递给 m_titleBar
  │     └─ colors["titleText"]   → 传递给 m_titleLabel
  │
  ├─ 5. 子控件 → parseChildren(ClientPanel, j)
  │
  ├─ 6. parseEvents（onClose 事件）
  │
  ├─ 7. 注册 ID
  │
  ├─ 8. winFrame->create()
  ├─ 9. winFrame->hide()
  └─ 10. return winFrame
```

#### parseEvents 详细逻辑

```cpp
void LayoutParser::parseEvents(shared_ptr<ControlImpl> ctrl, const json& j) {
    if (!j.contains("events") || j["events"].is_null()) return;

    const json& events = j["events"];

    // Button: onClick
    if (auto btn = dynamic_pointer_cast<Button>(ctrl)) {
        if (events.contains("onClick") && events["onClick"].is_string()) {
            string handlerName = events["onClick"].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it != m_handlers.end()) {
                btn->setOnClick([this, handlerName](shared_ptr<Button> sender) {
                    m_handlers[handlerName](sender);
                });
            }
        }
    }

    // Label: onClick (supports hyperlink mode)
    if (auto label = dynamic_pointer_cast<Label>(ctrl)) {
        if (events.contains("onClick") && events["onClick"].is_string()) {
            string handlerName = events["onClick"].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it != m_handlers.end()) {
                label->setOnClick([this, handlerName](shared_ptr<Label> sender) {
                    m_handlers[handlerName](sender);
                });
            }
        }
    }

    // EditBox & TextArea: onTextChanged, onEnter
    if (auto editBox = dynamic_pointer_cast<EditBox>(ctrl)) {
        if (events.contains("onTextChanged") && events["onTextChanged"].is_string()) {
            string handlerName = events["onTextChanged"].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it != m_handlers.end()) {
                editBox->setOnTextChanged([this, handlerName](shared_ptr<Control> sender, string) {
                    m_handlers[handlerName](sender);
                });
            }
        }

        if (events.contains("onEnter") && events["onEnter"].is_string()) {
            string handlerName = events["onEnter"].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it != m_handlers.end()) {
                editBox->setOnEnter([this, handlerName](shared_ptr<Control> sender) {
                    m_handlers[handlerName](sender);
                });
            }
        }
    }

    // CheckBox: onCheckChanged
    if (auto cb = dynamic_pointer_cast<CheckBox>(ctrl)) {
        if (events.contains("onCheckChanged") && events["onCheckChanged"].is_string()) {
            string handlerName = events["onCheckChanged"].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it != m_handlers.end()) {
                cb->setOnCheckChanged([this, handlerName](shared_ptr<CheckBox> sender, CheckState, CheckState) {
                    m_handlers[handlerName](sender);
                });
            }
        }
    }

    // ProgressBar: onValueChanged
    if (auto pb = dynamic_pointer_cast<ProgressBar>(ctrl)) {
        if (events.contains("onValueChanged") && events["onValueChanged"].is_string()) {
            string handlerName = events["onValueChanged"].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it != m_handlers.end()) {
                pb->setOnValueChanged([this, handlerName](shared_ptr<ProgressBar> sender, float, float) {
                    m_handlers[handlerName](sender);
                });
            }
        }
    }

    // ScrollBar: onPositionChanged
    if (auto sb = dynamic_pointer_cast<ScrollBar>(ctrl)) {
        if (events.contains("onPositionChanged") && events["onPositionChanged"].is_string()) {
            string handlerName = events["onPositionChanged"].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it != m_handlers.end()) {
                sb->setOnPositionChanged([this, handlerName](shared_ptr<ScrollBar> sender, float, float, float, float) {
                    m_handlers[handlerName](sender);
                });
            }
        }
    }

    // ComboBox: onSelectionChanged
    if (auto cb = dynamic_pointer_cast<ComboBox>(ctrl)) {
        if (events.contains("onSelectionChanged") && events["onSelectionChanged"].is_string()) {
            string handlerName = events["onSelectionChanged"].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it != m_handlers.end()) {
                cb->setOnSelectionChanged([this, handlerName](shared_ptr<ComboBox> sender, int) {
                    m_handlers[handlerName](sender);
                });
            }
        }
    }
}
```

### 5.3 工具函数实现细节

#### parseColor 实现逻辑

```cpp
SColor LayoutParser::parseColor(const json& j) {
    SColor color(255, 255, 255, 255); // 默认白色

    if (j.is_string()) {
        // 格式 1: "#RRGGBB" / "#RRGGBBAA" / "#RGB"
        string hex = j.get<string>();
        if (hex.empty() || hex[0] != '#') {
            logWarn("invalid color format \"" + hex + "\", using default white");
            return color;
        }
        hex = hex.substr(1); // 去掉 '#'

        if (hex.length() == 3) {
            uint8_t r = (uint8_t)stoi(string(2, hex[0]), nullptr, 16);
            uint8_t g = (uint8_t)stoi(string(2, hex[1]), nullptr, 16);
            uint8_t b = (uint8_t)stoi(string(2, hex[2]), nullptr, 16);
            return SColor(r, g, b, 255);
        } else if (hex.length() == 6) {
            uint8_t r = (uint8_t)stoi(hex.substr(0,2), nullptr, 16);
            uint8_t g = (uint8_t)stoi(hex.substr(2,2), nullptr, 16);
            uint8_t b = (uint8_t)stoi(hex.substr(4,2), nullptr, 16);
            return SColor(r, g, b, 255);
        } else if (hex.length() == 8) {
            uint8_t r = (uint8_t)stoi(hex.substr(0,2), nullptr, 16);
            uint8_t g = (uint8_t)stoi(hex.substr(2,2), nullptr, 16);
            uint8_t b = (uint8_t)stoi(hex.substr(4,2), nullptr, 16);
            uint8_t a = (uint8_t)stoi(hex.substr(6,2), nullptr, 16);
            return SColor(r, g, b, a);
        } else {
            logWarn("invalid hex color length \"" + hex + "\", using default white");
        }
    } else if (j.is_object()) {
        // 格式 2: {"r","g","b","a"}
        uint8_t r = (uint8_t)j.value("r", 255);
        uint8_t g = (uint8_t)j.value("g", 255);
        uint8_t b = (uint8_t)j.value("b", 255);
        uint8_t a = (uint8_t)j.value("a", 255);
        return SColor(r, g, b, a);
    }

    return color;
}
```

注意：`parseColor` 返回类型为 `SColor`（非 `SDL_Color`），SColor 是框架的统一颜色类，独立于 SDL3 后端。

#### parseStateColor 实现逻辑

```cpp
StateColor LayoutParser::parseStateColor(const json& j, StateColor::Type type) {
    StateColor stateColor(type); // 使用系统默认值初始化

    if (j.is_null()) return stateColor;

    if (j.contains("normal"))   stateColor.setNormal(parseColor(j["normal"]));
    if (j.contains("hover"))    stateColor.setHover(parseColor(j["hover"]));
    if (j.contains("pressed"))  stateColor.setPressed(parseColor(j["pressed"]));
    if (j.contains("disabled")) stateColor.setDisabled(parseColor(j["disabled"]));

    return stateColor;
}
```

#### parseFontName 实现逻辑

```cpp
FontName LayoutParser::parseFontName(const string& name) {
    static const unordered_map<string, FontName> nameMap = {
        {"HarmonyOS_Sans_SC_Regular",   FontName::HarmonyOS_Sans_SC_Regular},
        {"HarmonyOS_Sans_SC_Bold",      FontName::HarmonyOS_Sans_SC_Bold},
        {"HarmonyOS_Sans_SC_Light",     FontName::HarmonyOS_Sans_SC_Light},
        {"HarmonyOS_Sans_SC_Thin",      FontName::HarmonyOS_Sans_SC_Thin},
        {"HarmonyOS_Sans_SC_Medium",    FontName::HarmonyOS_Sans_SC_Medium},
        {"HarmonyOS_Sans_SC_Black",     FontName::HarmonyOS_Sans_SC_Black},
        {"MapleMono_NF_CN_Regular",     FontName::MapleMono_NF_CN_Regular},
        {"MapleMono_NF_CN_Bold",        FontName::MapleMono_NF_CN_Bold},
        {"Muyao_Softbrush",             FontName::Muyao_Softbrush},
        // ... 其他字体
    };

    auto it = nameMap.find(name);
    if (it != nameMap.end()) return it->second;

    logWarn("unknown font name \"" + name + "\", using default");
    return FontName::HarmonyOS_Sans_SC_Regular; // 默认字体
}
```

#### parseAlignment 实现逻辑

```cpp
AlignmentMode LayoutParser::parseAlignment(const string& align) {
    static const unordered_map<string, AlignmentMode> alignMap = {
        {"top-left",      AlignmentMode::AM_top-left},
        {"top-center",    AlignmentMode::AM_top-center},
        {"top-right",     AlignmentMode::AM_top-right},
        {"mid-left",      AlignmentMode::AM_mid-left},
        {"CENTER",        AlignmentMode::AM_CENTER},
        {"mid-right",     AlignmentMode::AM_mid-right},
        {"bottom-left",   AlignmentMode::AM_bottom-left},
        {"bottom-center", AlignmentMode::AM_bottom-center},
        {"bottom-right",  AlignmentMode::AM_bottom-right},
    };

    auto it = alignMap.find(align);
    if (it != alignMap.end()) return it->second;

    logWarn("unknown alignment \"" + align + "\", using top-left");
    return AlignmentMode::AM_top-left;
}
```

#### parseFontStyle 实现逻辑

```cpp
int LayoutParser::parseFontStyle(const string& style) {
    static const unordered_map<string, int> styleMap = {
        {"NORMAL",        0},
        {"BOLD",          1},
        {"ITALIC",        2},
        {"UNDERLINE",     4},
        {"STRIKETHROUGH", 8},
    };

    auto it = styleMap.find(style);
    if (it != styleMap.end()) return it->second;

    return 0;
}
```

注意：`parseFontStyle` 返回 `int` 位标志值（而非 `TTF_FontStyleFlags`），0 表示正常，1 表示粗体等。该类型不再依赖 SDL3_ttf 头文件。

#### parseRect 实现逻辑

```cpp
SRect LayoutParser::parseRect(const json& j) {
    SRect rect;
    pushJsonPath("rect");

    if (!j.is_object()) {
        logError("'rect' must be an object with {x, y, w, h}");
        popJsonPath();
        return rect;
    }

    rect.left   = j.value("x", 0.0f);
    rect.top    = j.value("y", 0.0f);
    rect.width  = j.value("w", 0.0f);
    rect.height = j.value("h", 0.0f);

    vector<string> missing;
    if (!j.contains("x")) missing.push_back("x");
    if (!j.contains("y")) missing.push_back("y");
    if (!j.contains("w")) missing.push_back("w");
    if (!j.contains("h")) missing.push_back("h");

    if (!missing.empty()) {
        string fields;
        for (size_t i = 0; i < missing.size(); ++i) {
            if (i > 0) fields += ", ";
            fields += missing[i];
        }
        logWarn("rect missing field(s): " + fields + ", defaulting to 0");
    }

    popJsonPath();
    return rect;
}
```

#### parseMargin 实现逻辑

```cpp
Margin LayoutParser::parseMargin(const json& j) {
    Margin margin;

    if (!j.is_object()) {
        pushJsonPath("margin");
        logWarn("'margin' must be an object, using defaults");
        popJsonPath();
        return margin;
    }

    margin.left   = j.value("left",   0.0f);
    margin.top    = j.value("top",    0.0f);
    margin.right  = j.value("right",  0.0f);
    margin.bottom = j.value("bottom", 0.0f);

    return margin;
}
```

## 5. 组件系统（Component System）

### 5.1 概述

组件系统允许在 JSON 布局中通过组合现有控件（Panel、EditBox、Button 等）定义可复用的 UI 组件模板，并在多处按需实例化，支持属性注入和事件重映射。

这是布局系统在 JSON 层级的扩展——不改动 C++ 控件类，完全基于现有 `LayoutParser` 流程实现。详细设计见 `ComponentSystem_Design.md`。

### 5.2 快速示例

```json
{
  "components": {
    "SearchBar": {
      "props": {
        "placeholder": { "type": "string", "default": "Search..." },
        "buttonText":  { "type": "string", "default": "Go" }
      },
      "template": {
        "type": "panel",
        "children": [
          {
            "type": "edit-box",
            "rect": { "x": 0, "y": 0, "w": "75%", "h": 40 },
            "placeholder": "{{placeholder}}",
            "events": { "onEnter": "_comp_onSearch" }
          },
          {
            "type": "button",
            "rect": { "x": "78%", "y": 0, "w": "22%", "h": 40 },
            "caption": "{{buttonText}}",
            "events": { "onClick": "_comp_onSearch" }
          }
        ]
      }
    }
  },

  "layouts": [
    {
      "type": "panel",
      "children": [
        {
          "type": "search-bar",
          "id": "mySearch",
          "rect": { "x": 50, "y": 50 },
          "placeholder": "Type keyword...",
          "events": { "onSearch": "handleSearch" }
        }
      ]
    }
  ]
}
```

### 5.3 核心能力


| 能力           | 说明                                                      |
| -------------- | --------------------------------------------------------- |
| **组合复用**   | 任意控件组合打包为模板，一次定义多处引用                  |
| **属性注入**   | `{{propName}}` 插值语法，支持 string/number/bool 类型转换 |
| **事件重映射** | 内部`_comp_onXxx` 约定，实例 `events` 映射到外部 handler  |
| **嵌套组件**   | 模板内可引用其他已注册组件                                |
| **热加载**     | 模板变更通过 JSON 文件整体重载生效                        |
| **行号追溯**   | 报错时同时输出模板定义位置和实例化位置                    |

### 5.4 设计文档

完整的语法定义、处理流程、错误处理策略、变更清单及设计决策详见 `design/ComponentSystem_Design.md`。

## 6. 全局主题系统

### 6.1 概述

主题系统提供布局文件级别的颜色和字体默认值。每个布局文件的顶层 `"theme"` 块定义了按控件类型分类的默认样式，控件自己的 JSON 属性优先级高于主题。

### 6.2 JSON 格式

```json
{
    "theme": {
        "colors": {
            "button": {
                "bg": { "normal": "#3C3C3CFF", "hover": "#4C4C4CFF", "pressed": "#2C2C2CFF" },
                "border": { "normal": "#505050FF" },
                "text": { "normal": "#FFFFFFFF" }
            },
            "label": {
                "text": { "normal": "#DDDDDDFF" }
            },
            "checkbox": {
                "text": { "normal": "#DDDDDDFF" },
                "check": { "normal": "#00C853FF" },
                "cross": { "normal": "#FF5252FF" },
                "boxBorder": { "normal": "#757575FF" }
            },
            "progressbar": {
                "progress": "#66BB6AFF",
                "track": "#333333FF"
            }
        },
        "fonts": {
            "default": { "name": "HarmonyOS_Sans_SC_Regular", "size": 16 },
            "button": { "size": 16 },
            "label": { "size": 14 }
        }
    }
}
```

### 6.3 控件类型与颜色属性映射


| 控件        | Theme Category | 通用颜色属性 (StateColor)    | 专用颜色属性 (plain SColor)         |
| ----------- | -------------- | ---------------------------- | -------------------------------------- |
| Button      | `button`       | bg, border, text, textShadow | —                                     |
| Label       | `label`        | bg, border, text, textShadow | —                                     |
| EditBox     | `editbox`      | bg, border, text, textShadow | —                                     |
| TextArea    | `textarea`     | bg, border, text, textShadow | —                                     |
| CheckBox    | `checkbox`     | bg, border, text, textShadow | check, cross, indeterminate, boxBorder |
| ProgressBar | `progressbar`  | bg, border, text, textShadow | progress, track                        |
| Panel       | `panel`        | bg, border, text, textShadow | —                                     |
| ScrollBar   | `scrollbar`    | bg, border, text, textShadow | —                                     |
| MenuBar     | `menubar`      | bg, border, text, textShadow | —                                     |

### 6.4 应用顺序

主题在布局解析时按以下顺序应用，后者的优先级高于前者：

1. **Theme 默认值**（`Theme::applyCommonColors()` / `getFontSize()` / `getFontName()`）
2. **公共 `colors` 属性**（`parseCommonProperties()` 中的 `colors.background/border/text/textShadow`）
3. **控件专用颜色属性**（如 CheckBox 的 `colors.checkColor`、ProgressBar 的 `colors.progressColor`）
4. **控件专用字体属性**（各控件的 `font` 对象中的 `name/size`）

> **通用字体键与父链继承（v1.1.1）**：
> 任意控件 JSON 支持 `font`（对象 `{name, size, style}`）或便捷键 `fontSize`；
> `parseCommonProperties` 末尾统一 `applyFontDecl` 解析并写入控件字体上下文
> （`ControlImpl::setFontContext`，见 ControlBase_Design 4.4.1），显式声明即应用
> （Label/EditBox(含 ComboBox/TextArea)/ProgressBar/TreeView/TabControl/StatusBar/MenuBar 的
> `setFontSize`/`setFont`）。未声明时 `resolveFontInheritance`（parseLayout 末尾 DFS）
> **沿父控件链继承最近一次显式字体**（名称+字号）；全链路未声明则回落 Theme 默认。
> 优先级总序：**控件显式 > 父链继承 > Theme 默认**。

### 6.5 Theme 类

**位置**: `include/Theme.h`, `src/Theme.cpp`


| 方法                                        | 说明                                                     |
| ------------------------------------------- | -------------------------------------------------------- |
| `parse(json j)`                             | 从 JSON 对象加载主题                                     |
| `has(path)`                                 | 检查`"colors.button.bg"` 这类点分隔路径是否存在          |
| `getStateColor(path, type)`                 | 返回 StateColor（含 normal/hover/pressed/disabled 四态） |
| `getColor(path)` / `getColorOpt(path, out)` | 返回单个 SColor                                       |
| `getFontName(category)`                     | 返回字体名称，`category` 为控件类型                      |
| `getFontSize(category)`                     | 返回字体大小，`category` 为控件类型                      |
| `applyCommonColors(ctrl, category)`         | 将主题的 bg/border/text/textShadow 四态颜色应用到控件    |
| `applyFont(label, category)`                | 将主题字体应用到 Label 控件                              |

### 6.6 继承规则

- 若某 `category` 的字体值未在主题中定义，则回退到 `"default"` 类别
- 若 `"default"` 也未定义，回退到硬编码默认值：`FontName::HarmonyOS_Sans_SC_Regular` + size 16
- 颜色没有继承回退——未在主题中定义的颜色保留控件的硬编码默认值

### 6.7 相关文件

- `include/Theme.h` — Theme 类声明
- `src/Theme.cpp` — Theme 类实现（含独立颜色/字体解析，不依赖 LayoutParser 内部函数）
- `include/LayoutParser.h` — 新增 `m_theme` 成员
- `src/LayoutParser.cpp` — `parseLayout()` 中解析 theme block；每个 per-control parser 调用 `applyCommonColors()` 等
- `layouts/test_layout_advanced.json` — 完整的 dark theme 演示（定义 button/label/editbox/checkbox/progressbar 等各控件默认颜色和字体）

### 6.8 与 Phase 4 状态


| 功能                   | 状态 |
| ---------------------- | ---- |
| Button Actor ScaleType | ✅   |
| HFlow / VFlow 布局     | ✅   |
| Anchor 布局            | ✅   |
| Grid 布局              | ✅   |
| 百分比尺寸             | ✅   |
| 窗口 resize 响应       | ✅   |
| 全局主题系统           | ✅   |
| 热加载                 | ✅   |
| 数据绑定               | ⬜   |

## 7. 热加载系统

### 7.1 概述

热加载系统允许在布局 JSON 文件被修改后自动重建控件树，无需重启应用程序。系统通过轮询文件的最后修改时间检测变化，在检测到变化时触发控件树的完全重建。

### 7.2 HotReloader 类

**位置**: `include/HotReloader.h`, `src/HotReloader.cpp`


| 方法                          | 说明                                                                            |
| ----------------------------- | ------------------------------------------------------------------------------- |
| `HotReloader(path, callback)` | 构造并开始监视指定文件                                                          |
| `poll()`                      | 每次帧循环调用，检测文件变化。按`pollInterval` 帧间隔检查 `fs::last_write_time` |
| `reload()`                    | 手动触发重新加载                                                                |
| `setPollInterval(frames)`     | 设置轮询间隔（帧数，默认 30 帧≈0.5秒@60fps）                                   |

### 7.3 使用方式

```cpp
// 全局变量
HotReloader g_reloader;
fs::path g_layoutPath;

void reloadLayout() {
    BENCH->removeAllControls();    // 清除旧控件
    parser.clear();                // 清除旧 ID 映射
    auto root = parser.parseLayoutFile(g_layoutPath);
    BENCH->addControl(root);       // 添加新控件
    // 重新添加 MenuBars...
}

// 初始化
g_layoutPath = fs::path(basePath) / "layouts" / "test_layout_advanced.json";
g_reloader = HotReloader(g_layoutPath, reloadLayout);

// 帧循环
g_reloader.poll();
```

### 7.4 重建流程

热加载的完整重建顺序：

1. `BENCH->removeAllControls()` — 清除 Bench 的所有子控件，释放旧控件
2. `parser.clear()` — 清除 LayoutParser 的 `m_controlsById` 和 `m_menuBars`
3. `parser.parseLayoutFile(path)` — 重新解析 JSON 文件，创建全新控件树
4. 重新添加根控件到 Bench
5. 重新添加 MenuBar

事件处理器（通过 `registerHandler` 注册）在 `clear()` 之后保持不变，新控件自动绑定到已注册的处理器。

### 7.5 辅助接口

**`Panel::removeAllControls()`** — 清除面板的所有子控件及相关布局属性（flow props、anchor props、grid props），用于热加载前的控件树清理。

### 7.6 限制

- 当前采取完全重建策略，不保留控件状态（如输入框内容、按钮悬停状态）
- 采用轮询方式检测文件变化（而非操作系统文件事件通知），延迟约 0.5 秒
- 只支持单文件监视，不支持目录监视

## 8. 数据绑定系统

### 8.1 概述

数据绑定系统允许将控件属性连接到 DataContext 中的命名数据源，实现数据到 UI 的单向更新（data → UI）和双向同步（UI ↔ data）。绑定在布局解析时通过 JSON 的 `"bind"` 属性配置。

### 8.2 DataValue

`DataValue` 类 (`include/DataContext.h`) 是一个 variant 类型，支持三种数据类型：


| 类型   | C++ 类型 | JSON 对应 |
| ------ | -------- | --------- |
| 字符串 | `string` | 自动推断  |
| 数字   | `double` | 自动推断  |
| 布尔   | `bool`   | 自动推断  |

构造方式：`DataValue("abc")`、`DataValue(42.0)`、`DataValue(true)`。

### 8.3 DataContext

`DataContext` 类 (`include/DataContext.h`) 是一个单例，提供全局的数据存储和变更通知：


| 方法                               | 说明                     |
| ---------------------------------- | ------------------------ |
| `instance()`                       | 获取全局单例             |
| `set(key, value)`                  | 存储值并通知所有 watcher |
| `get(key)`                         | 获取值                   |
| `has(key)`                         | 检查 key 是否存在        |
| `watch(key, callback)`             | 注册变更回调             |
| `unwatchAll(key)` / `unwatchAll()` | 清除 watcher             |
| `clear()`                          | 清除所有数据和 watcher   |

### 8.4 JSON 绑定配置

每个控件可包含 `"bind"` 对象，定义一个或多个属性绑定：

```json
{
    "type": "edit-box",
    "rect": { "x": 10, "y": 10, "w": 200, "h": 30 },
    "bind": {
        "text": { "source": "userName", "mode": "twoWay" },
        "visible": "isEditable"
    }
}
```

- 简单写法（`"property": "source"`）：等价于 `{ "source": "source", "mode": "oneWay" }`
- 对象写法（`"property": { "source": "...", "mode": "..." }`）：可指定 `"oneWay"` 或 `"twoWay"`

支持的可绑定属性：


| 属性          | setter             | 控件类型               | 双向绑定支持                          |
| ------------- | ------------------ | ---------------------- | ------------------------------------- |
| `caption`     | `setCaption()`     | Label, Button          | ❌                                    |
| `text`        | `setText()`        | EditBox, TextArea      | ✅ (通过 onTextChanged)               |
| `placeholder` | `setPlaceholder()` | EditBox                | ❌                                    |
| `value`       | `setValue()`       | ProgressBar, ScrollBar | ✅ ScrollBar (通过 onPositionChanged) |
| `checkState`  | `setCheckState()`  | CheckBox               | ✅ (通过 onCheckChanged)              |
| `visible`     | `setVisible()`     | 所有控件               | ❌                                    |
| `enabled`     | `setEnable()`      | 所有控件               | ❌                                    |

### 8.4.1 布局弹窗生命周期（CR20261211001）

- `LayoutParser` 创建的所有 `Popup` 子类（Popup/Dialog/ConfirmPopup/ContextMenu）由 `UIContext::layoutPopupPool` 保活；
- 顶层布局根/平级根/菜单栏由 `layoutRootPool` 保活，reload 时先 detach popup、再 detach root、先清 popup 池、再清 root 池；
- `Popup::close()` 只隐藏/摘树；`FindControl` 句柄保留，可重复打开；
- `DestroyControl` 递归清理目标子树内 Popup/ContextMenu 并 `unregisterBoundary`，之后才销毁；
- 解析失败保留旧布局；`layoutRootPool` 跳过 Popup root，避免与 `layoutPopupPool` 双持。

### 8.5 绑定生命周期

- 绑定在 `parseLayout()` 解析控件时创建，watcher 注册到 DataContext
- 当 `LayoutParser::clear()` 被调用（如热加载前），自动调用 `DataContext::instance()->unwatchAll()` 清除所有 watcher
- 绑定使用 `weak_ptr<ControlImpl>` 捕获控件引用，控件销毁后 watcher 自动失效

### 8.6 使用示例

**C++ 设置绑定数据：**

```cpp
auto ctx = DataContext::instance();
ctx->set("sharedText", string("Hello!"));
ctx->set("progressValue", 42.0);

// 数据变更时自动更新所有绑定的控件
ctx->set("sharedText", string("World!"));
```

**JSON 绑定配置：**

```json
{
    "type": "edit-box",
    "bind": { "text": { "source": "sharedText", "mode": "twoWay" } }
},
{
    "type": "label",
    "bind": { "caption": "sharedText" }
},
{
    "type": "progress-bar",
    "bind": { "value": "progressValue" }
}
```

**双向绑定流程：**

1. 用户在 EditBox 中输入 → `onTextChanged` → `DataContext::set("sharedText", 新值)`
2. DataContext 通知 watcher → Label 的 `setCaption()` 更新显示
3. 从其他代码修改共享数据 → `DataContext::set("sharedText", "新值")` → EditBox 的 `setText()` + Label 的 `setCaption()` 同步更新

### 8.7 相关文件

- `include/DataContext.h` — DataValue + DataContext 类声明
- `src/DataContext.cpp` — 实现（含 singleton make_shared 辅助技巧）
- `src/LayoutParser.cpp` — `parseBindings()` 解析 `"bind"` JSON；`clear()` 中清理 watcher
- `layouts/test_layout_advanced.json` — 演示 EditBox ↔ Label 双向绑定 + ProgressBar 数据绑定
- `test/test_layout_advanced.cpp` — 设置初始数据；添加 +/- 按钮操作 DataContext

### 8.8 与 Phase 4 状态


| 功能                   | 状态 |
| ---------------------- | ---- |
| Button Actor ScaleType | ✅   |
| HFlow / VFlow 布局     | ✅   |
| Anchor 布局            | ✅   |
| Grid 布局              | ✅   |
| 百分比尺寸             | ✅   |
| 窗口 resize 响应       | ✅   |
| 全局主题系统           | ✅   |
| 热加载                 | ✅   |
| 数据绑定               | ✅   |

Phase 4 全部完成 🎉

## 9. 错误处理策略

### 9.1 核心原则

所有解析错误和警告的日志输出 **必须包含**以下信息：

1. **行号** — JSON 文件中的行号（通过 `nlohmann::json::get_token_start_location()` 获取）
2. **路径** — 当前解析的 JSON 路径（如 `controls[2].children[1].rect`）
3. **原因** — 具体的错误描述

```
输出格式：
[LayoutParser] [Line 42] [controls[0].type] ERROR: type field is required
[LayoutParser] [Line 85] [controls[1].colors.background.normal] WARN: invalid color format "#GGG", using default
```

### 9.2 行号获取机制

`nlohmann/json` 在 v3.11+ 提供了 `get_token_start_location()` 方法返回 `json::parse_event_t` 的位置信息。通过结合 `parser` 回调，可以在解析时获取每个 JSON token 的行号。

```cpp
// 在 parseLayout 中使用带位置信息的解析方式：
void LayoutParser::parseLayout(const string& jsonContent) {
    // 预扫描：将 JSON 字符串按行分割，建立 行号→行内容 的映射
    // 用于错误日志中输出上下文行
    // 实际行号在 parseControl 中通过 json[json对象].get_token_start_location()
    // 获取（需 nlohmann/json v3.11+ 支持）
    //
    // 替代方案：在解析过程中手动维护 m_currentJsonPath，
    // 并在每个 json 节点访问时通过异常 catch 获取位置
    // 或使用 json::parse 的 callback 模式捕获行号

    // === 方案选择：手动维护 + 异常位置捕捉 ===
    try {
        json j = json::parse(jsonContent);
        m_currentLineNo = 1;
        m_currentJsonPath = "root";
        parseControls(j);
    } catch (const json::parse_error& e) {
        // 从异常中提取行号
        // e.byte 是字节偏移，需要通过预扫描的行映射转为行号
        int lineNo = byteOffsetToLineNo(jsonContent, e.byte);
        Platform::Log("[LayoutParser] [Line %d] JSON parse error: %s",
                     lineNo, e.what());
    }
}
```

所有解析函数进入子对象时调用 `pushJsonPath`，退出时调用 `popJsonPath`：

```cpp
// 在 parseControl 入口处
void LayoutParser::parseControl(const json& j, Control* parent) {
    // 检查 type 字段前先记录路径
    pushJsonPath(/* 从 j 中获取的当前对象名称或索引 */);
    // ... 解析逻辑
    popJsonPath();
}
```

### 9.3 日志辅助函数

```cpp
void LayoutParser::logError(const string& message) const {
    Platform::Log(
        "[LayoutParser] [Line %d] [%s] ERROR: %s",
        m_currentLineNo, m_currentJsonPath.c_str(), message.c_str()
    );
}

void LayoutParser::logWarn(const string& message) const {
    Platform::Log(
        "[LayoutParser] [Line %d] [%s] WARN: %s",
        m_currentLineNo, m_currentJsonPath.c_str(), message.c_str()
    );
}
```

### 9.4 pushJsonPath / popJsonPath 实现

```cpp
void LayoutParser::pushJsonPath(const string& segment) {
    if (m_currentJsonPath.empty()) {
        m_currentJsonPath = segment;
    } else {
        m_currentJsonPath += "." + segment;
    }
}

void LayoutParser::popJsonPath() {
    auto pos = m_currentJsonPath.rfind('.');
    if (pos != string::npos) {
        m_currentJsonPath = m_currentJsonPath.substr(0, pos);
    } else {
        m_currentJsonPath.clear();
    }
}
```

### 9.5 行号映射辅助函数

```cpp
// 将 JSON 字符串和字节偏移转换为行号
int byteOffsetToLineNo(const string& content, size_t byteOffset) {
    int line = 1;
    for (size_t i = 0; i < byteOffset && i < content.size(); ++i) {
        if (content[i] == '\n') line++;
    }
    return line;
}
```

### 9.6 错误分级


| 级别 | 处理方式                  | 日志格式     | 场景                                    |
| ---- | ------------------------- | ------------ | --------------------------------------- |
| 严重 | 跳过当前控件/返回 nullptr | `ERROR: ...` | 文件不存在、JSON 解析失败、关键字段缺失 |
| 警告 | 使用默认值继续解析        | `WARN: ...`  | 颜色格式错误、未知 type、未知 font name |
| 静默 | 跳过不处理                | 不输出日志   | 缺失可选字段、未注册的 handler 名称     |

### 9.7 常见错误场景与日志示例


| 错误                | 级别 | 日志示例                                                                                                                 |
| ------------------- | ---- | ------------------------------------------------------------------------------------------------------------------------ |
| 配置文件不存在      | 严重 | `[LayoutParser] ERROR: Layout file not found: layouts/nonexist.json`                                                     |
| JSON 语法错误       | 严重 | `[LayoutParser] [Line 15] JSON parse error: [json.exception.parse_error.101] syntax error at byte 320`                   |
| `controls` 字段缺失 | 严重 | `[LayoutParser] [Line 1] [root] ERROR: 'controls' array is required`                                                     |
| `type` 字段缺失     | 严重 | `[LayoutParser] [Line 42] [controls[2]] ERROR: 'type' field is required`                                                 |
| 未知的`type` 值     | 警告 | `[LayoutParser] [Line 55] [controls[3]] WARN: unknown control type "FooBar", skipping`                                   |
| 颜色格式无法解析    | 警告 | `[LayoutParser] [Line 78] [controls[1].colors.background.normal] WARN: invalid hex color "XFF0000", using default white` |
| `rect` 字段缺失     | 严重 | `[LayoutParser] [Line 90] [controls[4]] ERROR: 'rect' field is required, skipping control`                               |
| `rect` 字段值不完整 | 警告 | `[LayoutParser] [Line 95] [controls[5].rect] WARN: rect missing field "w", defaulting to 0`                              |
| 未知 handler 名称   | 静默 | 不输出日志                                                                                                               |
| 字体名称不存在      | 警告 | `[LayoutParser] [Line 33] [controls[0].font.name] WARN: unknown font name "NonExistentFont", using default`              |
| 控件创建失败        | 严重 | `[LayoutParser] [Line 50] [controls[2]] ERROR: failed to create Label control`                                           |

## 10. 模板代码与宏

### 10.1 parseCommonProperties 实现模板

```cpp
void LayoutParser::parseCommonProperties(shared_ptr<ControlImpl> ctrl, const json& j) {
    if (!ctrl) return;

    // rect
    if (j.contains("rect")) {
        ctrl->setRect(parseRect(j["rect"]));
    } else {
        logError("'rect' field is required, skipping control");
    }

    // scale
    if (j.contains("scale") && j["scale"].is_object()) {
        float sx = j["scale"].value("x", 1.0f);
        float sy = j["scale"].value("y", 1.0f);
        ctrl->setScaleX(sx);
        ctrl->setScaleY(sy);
    }

    // margin
    if (j.contains("margin")) {
        ctrl->setMargin(parseMargin(j["margin"]));
    }

    // visible
    ctrl->setVisible(j.value("visible", true));

    // enabled
    ctrl->setEnable(j.value("enabled", true));

    // colors
    if (j.contains("colors") && j["colors"].is_object()) {
        pushJsonPath("colors");
        const json& colors = j["colors"];
        if (colors.contains("background")) {
            ctrl->setBackgroundStateColor(
                parseStateColor(colors["background"], StateColor::Type::Background));
        }
        if (colors.contains("border")) {
            ctrl->setBorderStateColor(
                parseStateColor(colors["border"], StateColor::Type::Border));
        }
        if (colors.contains("text")) {
            ctrl->setTextStateColor(
                parseStateColor(colors["text"], StateColor::Type::Text));
        }
        if (colors.contains("textShadow")) {
            ctrl->setTextShadowStateColor(
                parseStateColor(colors["textShadow"], StateColor::Type::TextShadow));
        }
        popJsonPath(); // colors
    }
}
```

### 10.2 parseChildren 实现模板

```cpp
void LayoutParser::parseChildren(shared_ptr<Control> container, const json& j) {
    if (!j.contains("children") || !j["children"].is_array()) return;

    pushJsonPath("children");
    const json& children = j["children"];
    for (size_t i = 0; i < children.size(); ++i) {
        auto child = parseControl(children[i], container.get(), (int)i);
        if (child) {
            auto containerImpl = dynamic_pointer_cast<ControlImpl>(container);
            if (containerImpl) {
                containerImpl->addControl(child);
            }
        }
    }
    popJsonPath(); // children
}
```

### 10.3 解析结果使用者指南

```cpp
// 使用示例
void testBenchInitialize(void) {
    LayoutParser parser;

    // 方式1：注册事件处理器
    parser.registerHandler("onSubmitClick", [](shared_ptr<Control> ctrl) {
        auto btn = dynamic_pointer_cast<Button>(ctrl);
        if (btn) {
            Platform::Log("Button '%s' clicked via auto-binding!",
                    btn->getCaption().c_str());
        }
    });

    // 加载布局
    shared_ptr<Control> root = parser.parseLayoutFile("layouts/test_layout.json");
    if (root) {
        BENCH->addControl(root);

        // 方式2：手动绑定
        auto editBox = dynamic_pointer_cast<EditBox>(
            parser.findControlById("nameEdit"));
        if (editBox) {
            editBox->setOnTextChanged([](shared_ptr<Control>, string text) {
                Platform::Log("Text changed: %s", text.c_str());
            });
        }
    }
}
```

## 11. 构建系统变更

### 11.1 CMakeLists.txt (根目录)

在 `set(SOURCES ...)` 中添加 `src/LayoutParser.cpp`：

```cmake
set(SOURCES
    src/ControlBase.cpp
    src/Label.cpp
    src/Button.cpp
    src/EditBox.cpp
    src/TextArea.cpp
    src/CheckBox.cpp
    src/ProgressBar.cpp
    src/ScrollBar.cpp
    src/Menu.cpp
    src/Panel.cpp
    src/WinFrame.cpp
    src/Actor.cpp
    src/Material.cpp
    src/LuotiAni.cpp
    src/Bench.cpp
    src/MainWindow.cpp
    src/Utility.cpp
    src/ConstDef.cpp
    src/EventQueue.cpp
    src/GraphTool.cpp
    src/GraphOperaAdapt2d.cpp
    src/LayoutParser.cpp              # ← 新增
)
```

### 11.2 test/CMakeLists.txt

```cmake
# 在底部添加（或与其他 test_xxx 并列的区域添加）：

add_executable(test_layout test_layout.cpp)
target_link_libraries(test_layout UICornerstone SDL3.lib SDL3_ttf.lib SDL3_image.lib)

add_executable(test_layout_advanced test_layout_advanced.cpp)
target_link_libraries(test_layout_advanced UICornerstone SDL3.lib SDL3_ttf.lib SDL3_image.lib)

add_executable(test_winframe test_winframe.cpp)
target_link_libraries(test_winframe UICornerstone SDL3.lib SDL3_ttf.lib SDL3_image.lib)

# 复制 DLL 的 POST_BUILD（以 test_layout 为例，其余类似）
add_custom_command(TARGET test_layout POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/subModules/libs/$<CONFIG>/*.dll"
        "$<TARGET_FILE_DIR:test_layout>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:test_layout>/assets"
    COMMENT "Copying DLLs and assets for test_layout"
)
```

## 12. 完整示例配置文件

文件路径：`layouts/test_layout.json`

```jsonc
{
    "version": "1.0",
    "controls": [
        {
            "type": "panel",
            "id": "mainPanel",
            "rect": { "x": 0, "y": 0, "w": 800, "h": 600 },
            "colors": {
                "background": { "normal": "#282828FF" }
            },
            "children": [
                {
                    "type": "label",
                    "id": "titleLabel",
                    "rect": { "x": 0, "y": 20, "w": 800, "h": 40 },
                    "caption": "布局配置系统测试",
                    "alignment": "CENTER",
                    "font": {
                        "name": "HarmonyOS_Sans_SC_Bold",
                        "size": 28
                    },
                    "colors": {
                        "text": { "normal": "#FFFFFFFF" }
                    },
                    "shadow": {
                        "enabled": true,
                        "offset": { "x": 2, "y": 2 }
                    }
                },
                {
                    "type": "panel",
                    "id": "formPanel",
                    "rect": { "x": 50, "y": 80, "w": 400, "h": 200 },
                    "colors": {
                        "border": {
                            "normal": "#808080FF"
                        }
                    },
                    "children": [
                        {
                            "type": "label",
                            "id": "nameLabel",
                            "rect": { "x": 20, "y": 20, "w": 80, "h": 30 },
                            "caption": "姓名：",
                            "alignment": "mid-left",
                            "font": { "size": 16 }
                        },
                        {
                            "type": "edit-box",
                            "id": "nameEdit",
                            "rect": { "x": 110, "y": 20, "w": 250, "h": 30 },
                            "placeholder": "请输入姓名",
                            "font": { "size": 16 },
                            "colors": {
                                "background": { "normal": "#404040FF", "hover": "#505050FF" },
                                "border": { "normal": "#606060FF", "focused": "#909090FF" }
                            }
                        },
                        {
                            "type": "label",
                            "id": "descLabel",
                            "rect": { "x": 20, "y": 70, "w": 360, "h": 20 },
                            "caption": "这是一个编辑框，输入文本后会触发 onTextChanged",
                            "alignment": "top-left",
                            "font": { "size": 12 },
                            "colors": {
                                "text": { "normal": "#A0A0A0FF" }
                            }
                        },
                        {
                            "type": "button",
                            "id": "submitBtn",
                            "rect": { "x": 280, "y": 140, "w": 100, "h": 35 },
                            "caption": "提交",
                            "captionSize": 16,
                            "colors": {
                                "background": {
                                    "normal": "#4060A0FF",
                                    "hover": "#5080C0FF",
                                    "pressed": "#305090FF"
                                },
                                "border": {
                                    "normal": "#6080C0FF"
                                },
                                "text": {
                                    "normal": "#FFFFFFFF"
                                }
                            },
                            "events": {
                                "onClick": "onSubmitClick"
                            }
                        }
                    ]
                },
                {
                    "type": "panel",
                    "id": "previewPanel",
                    "rect": { "x": 500, "y": 80, "w": 250, "h": 200 },
                    "colors": {
                        "border": {
                            "normal": "#808080FF"
                        }
                    },
                    "children": [
                        {
                            "type": "label",
                            "id": "previewTitle",
                            "rect": { "x": 10, "y": 10, "w": 230, "h": 25 },
                            "caption": "预览区域",
                            "alignment": "CENTER",
                            "font": { "size": 14, "style": "BOLD" }
                        },
                        {
                            "type": "label",
                            "id": "previewContent",
                            "rect": { "x": 10, "y": 45, "w": 230, "h": 140 },
                            "caption": "姓名：\n年龄：\n备注：",
                            "alignment": "top-left",
                            "font": { "size": 14 },
                            "colors": {
                                "text": { "normal": "#C0C0C0FF" }
                            }
                        }
                    ]
                },
                {
                    "type": "label",
                    "id": "statusLabel",
                    "rect": { "x": 0, "y": 560, "w": 800, "h": 25 },
                    "caption": "状态：就绪",
                    "alignment": "top-left",
                    "font": { "size": 14 },
                    "colors": {
                        "text": { "normal": "#808080FF" }
                    }
                }
            ]
        }
    ]
}
```

## 13. 测试计划

### 13.1 test_layout 测试场景

测试文件：`test/test_layout.cpp`

结构与现有测试相同。

#### 初始化函数 `testBenchInitialize` 逻辑：

```
1. 创建 LayoutParser 实例
2. 注册事件处理器
   - "onSubmitClick" → Platform::Log("Submit button clicked")
3. 调用 parseLayoutFile("layouts/test_layout.json")
4. 如果解析成功，添加到 BENCH
5. 使用 findControlById 查找各控件
   - "nameEdit" → 手动绑定 onTextChanged → Platform::Log("Text: %s", text)
   - "titleLabel" → 验证非 nullptr
   - "statusLabel" → 手动修改 caption
6. 如果解析失败 → logError
```

#### 验证清单（Phase 1 已完成 ✅）

- [X]  所有控件按 `rect` 出现在正确位置
- [ ]  标题 Label 居中显示，带阴影
- [X]  EditBox 点击后可输入文字（SDL_StartTextInput 自动调用）
- [X]  方式1：点击 Button → 控制台输出 "Button clicked via auto-binding!"
- [X]  方式2：EditBox 输入文字 → 控制台输出 "Text changed via manual binding: ..."
- [X]  `findControlById` 对存在的 ID 返回非空
- [ ]  `findControlById` 对不存在的 ID 返回 nullptr
- [X]  `getAllControlIds` 返回所有 ID 列表（13 个 ID）
- [X]  Panel 嵌套结构正确（formPanel / previewPanel）
- [X]  两种颜色格式均正常解析
- [ ]  窗口缩放后控件跟随缩放（继承现有 scale 系统）

## 14. 入口关系与共存策略

### 14.1 当前硬编码入口

```
testBenchInitialize()
  ├─ LabelBuilder(...).build()          ← 硬编码创建控件
  ├─ g_label1->setCaption("...")
  ├─ ButtonBuilder(...).build()
  ├─ g_button1->setOnClick(...)         ← 手动绑定事件
  ├─ BENCH->addControl(g_label1)        ← 逐个添加到 Bench
  └─ BENCH->addControl(g_button1)
```

每个测试文件在 `testBenchInitialize()` 中依次创建控件、设置属性、绑定事件、添加到 Bench。

### 14.2 配置文件化入口

```
testLayoutInitialize()
  ├─ LayoutParser parser;
  ├─ parser.registerHandler(...)         ← 注册事件处理器
  ├─ auto root = parser.parseLayoutFile(
  │       "layouts/test_layout.json")    ← 从配置文件一步加载布局
  ├─ if (root) BENCH->addControl(root)   ← 将整棵树一次性添加到 Bench
  └─ // 可选：再通过 findControlById 补充绑定
       auto btn = parser.findControlById("submitBtn");
       btn->setOnClick(...);
```

### 14.3 两种入口的关系

```
                    ┌──────────────────────────────────────┐
                    │       testBenchInitialize()          │
                    │         (由开发者实现的回调)           │
                    ├──────────────────┬───────────────────┤
                    │                  │                   │
              ┌─────▼──────┐    ┌──────▼──────┐    ┌──────▼──────┐
              │ 硬编码模式   │    │ 混合模式    │    │ 纯配置文件  │
              │             │    │             │    │   模式      │
              │ LabelBuilder│    │ C++ 创建     │    │ LayoutParser│
              │ ButtonBuilde│    │ 与 Layout    │    │ .parseLayout│
              │ r           │    │ Parser 混用  │    │ File()      │
              │ .build()    │    │             │    │             │
              │ BENCH->     │    │ BENCH->     │    │ BENCH->     │
              │ addControl  │    │ addControl  │    │ addControl  │
              │ (逐个添加)   │    │ (混合添加)   │    │ (一次添加)  │
              └─────────────┘    └─────────────┘    └─────────────┘
```

### 14.4 三种模式详解

#### 模式 1：纯硬编码（现有模式）

```cpp
void testBenchInitialize() {
    g_label1 = LabelBuilder(nullptr, SRect(20, 30, 130, 30))
        .setCaption("L1: Left")
        .setAlignmentMode(AlignmentMode::AM_top-left)
        .setBorderStateColor(redBorder)
        .build();
    BENCH->addControl(g_label1);

    g_button1 = ButtonBuilder(nullptr, SRect(20, 80, 100, 35))
        .setCaption("Click")
        .build();
    g_button1->setOnClick([](auto btn) { ... });
    BENCH->addControl(g_button1);
}
```

- 所有控件在 C++ 中逐个创建和配置
- 适用于：编写新控件时的单元测试、调试场景
- **不会因为引用了 `LayoutParser` 而受影响**

#### 模式 2：纯配置文件

```cpp
void testLayoutInitialize() {
    LayoutParser parser;

    parser.registerHandler("onSubmit", [](shared_ptr<Control> ctrl) {
        // 处理点击
    });

    auto root = parser.parseLayoutFile("layouts/test_layout.json");
    if (root) {
        BENCH->addControl(root);
    }
}
```

- 布局完全由 JSON 文件定义
- 事件处理通过 `registerHandler` + JSON 声明自动绑定
- 适用于：功能稳定的界面、多项目共享布局

#### 模式 3：混合模式（**推荐**作为迁移方案）

```cpp
void testMixedInitialize() {
    LayoutParser parser;

    // 部分控件由配置文件加载
    parser.registerHandler("onBtnClick", [](shared_ptr<Control> ctrl) { ... });
    auto panel = parser.parseLayoutFile("layouts/partial_layout.json");
    if (panel) BENCH->addControl(panel);

    // 部分控件继续硬编码（比如需要动态创建或复杂逻辑的控件）
    auto dynamicBtn = ButtonBuilder(nullptr, SRect(100, 200, 120, 35))
        .setCaption("Dynamic")
        .build();
    dynamicBtn->setOnClick([](auto btn) { /* 复杂逻辑 */ });
    BENCH->addControl(dynamicBtn);
}
```

- 配置文件和硬编码控件可以在同一个 `testBenchInitialize()` 中混用
- 适用于：渐进式迁移，将稳定部分逐步抽取到配置文件中
- 两者同时存在时，硬编码控件按添加到 Bench 的顺序排在配置控件的上方

### 14.5 迁移路径

```
Phase 1:  test_layout 纯配置文件模式         ← 新建测试，验证功能
              │
Phase 2:  test_label  混合模式               ← 将部分 Label 迁移到配置
              │         (保持原有 + 新增配置)
Phase 3:  test_checkbox 等 纯配置文件模式    ← 完全替换
```

整个迁移过程可逐步进行，随时可以退回到硬编码模式。

## 15. 向后兼容与安全性

### 15.1 向后兼容

- 现有 C++ 创建控件的方式完全不受影响
- LayoutParser 仅作为新增工具，不修改任何现有控件类
- 现有测试用例无需改动
- nlohmann/json 已是子模块，无需新增依赖

### 15.2 安全性

- 所有 `json` 访问均使用 `.value()` 或 `contains()` + 默认值的方式，不会因字段缺失而崩溃
- 错误信息通过 `Platform::Log` 输出，不抛出异常
- 配置文件需放置在项目目录中（非用户可上传路径）
- 不执行配置文件中的任意代码（事件处理函数需在 C++ 侧注册）
