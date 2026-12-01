# Button 按钮设计文档

## 1. 概述

Button（按钮）是一种常见的 UI 控件，用于触发动作或事件。支持多种状态（普通、悬停、按下、禁用），可通过 Actor 自定义外观，支持标题文本和动画效果。

## 2. 设计规则

> 参见 [AGENTS.md](./AGENTS.md) 中的设计规则章节。

1. **所有位置数据存储规则**：
   - 所有的屏幕位置数据都存储为未缩放的值
   - 绘制时才对缩放进行处理

2. **控件生命周期**：
   - `create()`: 初始创建控件
   - `recreate()`: 重新创建控件（当属性变化时）

## 3. 功能规格

### 3.1 核心功能

- **多状态外观**：支持 Normal、Hover、Pressed、Disabled 四种状态，每种状态可设置独立的 Actor
- **标题文本**：内部使用 Label 显示文本，支持文本颜色和阴影
- **点击事件**：支持点击回调函数
- **洛蒂动画支持**：支持洛蒂动画（LuotiAni）
- **子控件支持**：可添加子控件

### 3.2 状态定义

Button 继承自 `ControlState` 枚举：

```cpp
enum class ControlState {
    Normal,     // 普通状态
    Hover,      // 鼠标悬停
    Pressed,    // 按下状态
    Disabled    // 禁用状态
};
```

## 4. 接口设计

### 4.1 Button 类

```cpp
class Button: public ControlImpl {
    friend class ButtonBuilder;
public:
    using OnClickHandler = std::function<void (shared_ptr<Button>)>;

private:
    shared_ptr<Actor> m_actor;          // 普通状态外观
    shared_ptr<Actor> m_hoverActor;     // 悬停状态外观
    shared_ptr<Actor> m_pressedActor;   // 按下状态外观
    shared_ptr<Actor> m_disabledActor;  // 禁用状态外观

    shared_ptr<Label> m_caption;         // 标题文本（内部 Label；懒创建/复用，可为空文本）
    bool m_enableTextShadow;
    shared_ptr<LuotiAni> m_luotiAni;    // 洛蒂动画

    string m_captionText;              // 标题文本内容
    float m_captionSize;                // 标题字体大小

    OnClickHandler m_onClick;           // 点击回调

public:
    Button(Control *parent, SRect rect, float xScale=1.0f, float yScale=1.0f);

    void update(void) override;
    void draw(void) override;
    bool handleEvent(shared_ptr<Event> event) override;
    void setRect(SRect rect) override;

    // 鼠标进入/退出处理
    void onMouseEnter(float x, float y) override;
    void onMouseLeave(float x, float y) override;

    // 状态外观设置
    void setNormalStateActor(shared_ptr<Actor> actor);
    void setHoverStateActor(shared_ptr<Actor> actor);
    void setPressedStateActor(shared_ptr<Actor> actor);
    void setDisabledStateActor(shared_ptr<Actor> actor);

    // 重载字体颜色设置相关函数，以同步调用Caption相关设置接口
    void setTextStateColor(StateColor stateColor) override;
    void setTextShadowStateColor(StateColor stateColor) override;
    void setTextShadowEnable(bool enable);

    // 标题相关
    void setCaption(string caption);
    void setCaptionLabel(shared_ptr<Label> label);
    shared_ptr<Label> getCaptionLabel(void) const;
    string getCaption(void) const;
    void setCaptionSize(float size);
    uint32_t getCaptionSize(float size) const;
    SRect getCaptionRect(void) const;

    // 动画和回调
    void setLuotiAni(shared_ptr<LuotiAni> luotiAni);
    void setOnClick(OnClickHandler onClick);
    void setRenderDevice(RenderDevice* device) override;   // 转发给 m_luotiAni（延迟 prepare）
};
```

### 4.2 ButtonBuilder 类

```cpp
class ButtonBuilder {
private:
    shared_ptr<Button> m_button;

public:
    ButtonBuilder(Control *parent, SRect rect, float xScale=1.0f, float yScale=1.0f);

    // 状态外观
    ButtonBuilder& setNormalStateActor(shared_ptr<Actor> actor);
    ButtonBuilder& setHoverStateActor(shared_ptr<Actor> actor);
    ButtonBuilder& setPressedStateActor(shared_ptr<Actor> actor);
    ButtonBuilder& setDisabledStateActor(shared_ptr<Actor> actor);

    // 颜色设置
    ButtonBuilder& setBackgroundStateColor(StateColor stateColor);
    ButtonBuilder& setBorderStateColor(StateColor stateColor);
    ButtonBuilder& setTextStateColor(StateColor stateColor);
    ButtonBuilder& setTextShadowStateColor(StateColor stateColor);

    // 标题和动画
    ButtonBuilder& setCaption(string caption);
    ButtonBuilder& setCaptionSize(float size);
    ButtonBuilder& setLuotiAni(shared_ptr<LuotiAni> luotiAni);

    // 子控件和回调
    ButtonBuilder& addControl(shared_ptr<Control> child);
    ButtonBuilder& setOnClick(Button::OnClickHandler onClick);
    ButtonBuilder& setTransparent(bool isTransparent);
    ButtonBuilder& setId(int id);

    shared_ptr<Button> build(void);
};
```

## 5. 实现细节

### 5.1 构造函数

```cpp
Button::Button(Control *parent, SRect rect, float xScale, float yScale):
    ControlImpl(parent, xScale, yScale),
    m_onClick(nullptr),
    m_actor(nullptr),
    m_hoverActor(nullptr),
    m_pressedActor(nullptr),
    m_disabledActor(nullptr),
    m_caption(nullptr),
    m_enableTextShadow(false),
    m_luotiAni(nullptr),
    m_captionSize(ConstDef::BUTTON_CAPTION_SIZE)
{
    m_rect = rect;
}
```

### 5.2 绘制流程

`ControlImpl::beforeDraw()` 通过 `getRenderDevice()` 填充背景色并绘制边框。Button 在此基础上叠加 Actor 外观、动画和标题：

```cpp
void Button::draw(void){
    if (!getVisible()) return;

    ControlImpl::beforeDraw();

    // 1. 根据状态选择对应的Actor
    auto actor = m_actor;
    switch(getState()){
        case ControlState::Disabled:
            if (m_disabledActor != nullptr) actor = m_disabledActor;
            break;
        case ControlState::Hover:
            if (m_hoverActor != nullptr) actor = m_hoverActor;
            break;
        case ControlState::Pressed:
            if (m_pressedActor != nullptr) actor = m_pressedActor;
            break;
        default:
            break;
    }

    // 2. 绘制当前状态的Actor
    if (actor != nullptr){
        actor->draw();
    }

    // 3. 绘制动画
    if(m_luotiAni != nullptr){
        m_luotiAni->draw();
    }

    // 4. 绘制标题
    if (m_caption != nullptr){
        m_caption->draw();
    }

    // 5. 绘制子控件
    ControlImpl::draw();

    // 6. 最后绘制边框
    afterDraw();
}
```

### 5.3 事件处理

使用 Phase 12 的 union 式 Event API。FINGER 事件作为旧 API 回退保留：

```cpp
bool Button::handleEvent(shared_ptr<Event> event){
    if (!getEnable() || !getVisible()) return false;

    float mx, my;
    bool gotPos = false;
    if (event->m_type == EventType::MouseMove) { mx = event->mousePos.x; my = event->mousePos.y; gotPos = true; }
    else if (event->m_type == EventType::MouseDown || event->m_type == EventType::MouseUp) {
        mx = event->mouseButton.x; my = event->mouseButton.y; gotPos = true;
    }
    else if (event->m_type == EventType::FingerDown || event->m_type == EventType::FingerUp || event->m_type == EventType::FingerMotion) {
        mx = event->mousePos.x; my = event->mousePos.y; gotPos = true;
    }
    if (gotPos) {
        SRect drawRect = getDrawRect();
        if (drawRect.contains(mx, my)){
            if (event->m_type == EventType::FingerDown || event->m_type == EventType::FingerMotion) {
                if (m_onClick != nullptr){
                    m_onClick(dynamic_pointer_cast<Button>(this->getThis()));
                }
                setState(ControlState::Pressed);
                return true;
            }
            if (event->m_type == EventType::FingerUp) {
                setState(ControlState::Normal);
                return true;
            }
            if (event->m_type == EventType::MouseDown && event->mouseButton.button == MouseButton::Left) {
                setState(ControlState::Pressed);
                return true;
            }
            if (event->m_type == EventType::MouseUp && event->mouseButton.button == MouseButton::Left) {
                if (m_onClick != nullptr && m_state == ControlState::Pressed){
                    m_onClick(dynamic_pointer_cast<Button>(this->getThis()));
                }
                setState(ControlState::Normal);
                return true;
            }
            if (event->m_type == EventType::MouseMove) {
                setState(ControlState::Hover);
                return true;
            }
            return true;
        } else {
            setState(ControlState::Normal);
        }
    }
    if (ControlImpl::handleEvent(event)) return true;
    return false;
}
```

### 5.4 标题设置

Button 提供两种设置标题的方式；CR20261127003 起内部 caption Label 为**懒创建 + 复用**：

#### 5.4.1 简单方式 — setCaption

```cpp
void Button::ensureCaptionLabel(void) {
    if (m_caption != nullptr) return;
    m_caption = LabelBuilder(this, captionRect())
                    .setFont(m_fontName)
                    .setAlignmentMode(AlignmentMode::AM_CENTER)
                    .setFontSize((int)m_captionSize)
                    .setCaption(m_captionText)
                    .setTextStateColor(m_textColor)
                    .setTextShadowStateColor(m_textShadowColor)
                    .setShadow(m_enableTextShadow)
                    .setShadowOffset(m_shadowOffset)
                    .build();
    if (!m_caption) return;
    m_caption->setThemeEligible(false);
    m_caption->setTransparent(true);
    addControl(m_caption);
    m_caption->setState(getState());
}

void Button::setCaption(string caption){
    if (m_caption != nullptr) {                 // 复用：不销毁/重建
        if (caption == m_caption->getCaption()) { m_captionText = caption; return; }
        m_captionText = caption;
        m_caption->setCaption(caption);
        return;
    }
    m_captionText = caption;
    if (!caption.empty()) ensureCaptionLabel(); // 空串不创建；非空首次创建
}
```

- 空 caption Button 只有被 `GetPtr("caption-label")` 或非空 `setCaption` 触达时才创建 Label；未触达不产生 Label/字体开销。
- `setCaption("")` 只清文本，不销毁已有 Label；`setCaption(text)` 复用同一 Label，直设的 font/alignment/line-height/colors 保留。
- `captionRect()` = content-padding 内矩形；创建、`setRect`、`setContentPadding`、`setCaptionLabel` 共用。
- `getCaptionRect()` 在文本为空时返回零矩形。

#### 5.4.2 嵌入方式 — setCaptionLabel

由 LayoutParser 在解析 `captionLabel` JSON 字段时使用，允许外部传入一个已完全配置的 Label：

```cpp
void Button::setCaptionLabel(shared_ptr<Label> label){
    if (m_caption != nullptr){
        m_captionText = m_caption->getCaption();   // 保留最后文本，供 nullptr 后懒创建
        removeControl(m_caption);
        m_caption.reset();
    }
    m_caption = label;
    if (m_caption != nullptr){
        m_caption->setParent(this);
        m_caption->setRect(captionRect());
        m_captionText = m_caption->getCaption();
        addControl(m_caption);
        m_caption->setState(getState());
        m_caption->setShadow(m_enableTextShadow);
        m_caption->setShadowOffset(m_shadowOffset);
    }
}

shared_ptr<Label> Button::getCaptionLabel(void) const {
    return m_caption;   // 纯查询；未创建时 null（运行期确保入口为 GetPtr/非空 setCaption）
}
```

`GetPtr("caption-label")` 首次调用会懒创建一个空文本 Label，重复返回同一句柄；`getCaption()` / `GetString("caption")` 读取 Label 实时文本，兼容句柄直写 caption。`setCaptionLabel(nullptr)` 为显式移除，之后仍可再懒创建。

#### 5.4.3 JSON 回退与宿主转发

- `caption-label` 未写 `caption` 时沿用顶层 `caption`；显式内嵌 `caption`（含空串）仍 inner wins。
- 顶层 `font` / `font-size` / `colors` 在 parser 构建内嵌 Label 时转发；`caption-label` 显式字段随后覆盖。
- Button 顶层 `alignment` 不是受支持键（独立缺口）；caption 对齐请使用 `caption-label.alignment` / 句柄 `align`。

### 5.5 状态Actor设置

```cpp
void Button::setNormalStateActor(shared_ptr<Actor> actor){
    if (actor == nullptr) return;

    actor->setRect({0, 0, m_rect.width, m_rect.height});
    actor->setParent(this);
    m_actor = actor;
}
```

### 5.6 文本颜色同步

Button 重写了 `setTextStateColor` 和 `setTextShadowStateColor`，将颜色设置同步到内部 Label：

```cpp
void Button::setTextStateColor(StateColor stateColor){
    ControlImpl::setTextStateColor(stateColor);
    if (m_caption != nullptr){
        m_caption->setTextStateColor(stateColor);
    }
}

void Button::setTextShadowStateColor(StateColor stateColor){
    ControlImpl::setTextShadowStateColor(stateColor);
    if (m_caption != nullptr){
        m_caption->setTextShadowStateColor(stateColor);
    }
}
```

### 5.7 焦点与键盘激活

Button 继承 `ControlImpl` 的焦点系统，支持键盘激活：

```cpp
// 构造函数调用 setFocusable(true) 注册到 FocusManager
Button::Button(...) : ControlImpl(...) {
    setFocusable(true);   // FocusManager::registerControl(this)
}

// handleEvent 键盘处理（在鼠标事件之后）
if (event->m_type == EventType::KeyDown && m_focused) {
    if (event->keyEvent.keycode == KeyCode::Return ||
        event->keyEvent.keycode == KeyCode::Space) {
        setState(ControlState::Pressed);  // 视觉反馈
        if (m_onClick) {
            m_onClick(dynamic_pointer_cast<Button>(getThis()));
        }
        return true;
    }
}
if (event->m_type == EventType::KeyUp && m_focused) {
    if (event->keyEvent.keycode == KeyCode::Return ||
        event->keyEvent.keycode == KeyCode::Space) {
        setState(ControlState::Normal);
        return true;
    }
}
```

- Tab 导航到 Button：显示焦点环（3 层：黑+白+颜色）
- Enter/Space：触发 onClick 并显示 Pressed 状态
- 焦点环颜色可通过 `setFocusRingColor()` 自定义

## 6. 常量定义

在 `ConstDef.h` 中定义：

```cpp
// 按钮相关常量
static const float BUTTON_CAPTION_SIZE;            // 标题默认字体大小
static const SColor BUTTON_NORMAL_COLOR;           // 普通状态背景色
static const SColor BUTTON_HOVER_COLOR;            // 悬停状态背景色
static const SColor BUTTON_DOWN_COLOR;             // 按下状态背景色
static const SColor BUTTON_NORMAL_TEXT_COLOR;      // 普通状态文字色
static const SColor BUTTON_HOVER_TEXT_COLOR;       // 悬停状态文字色
static const SColor BUTTON_DOWN_TEXT_COLOR;        // 按下状态文字色
```

## 7. 与其他控件的关系

### 7.1 内部Label

Button 内部包含一个 `Label` 控件，用于显示标题文本。Label 的属性（字体、颜色、对齐等）由 Button 统一管理。

### 7.2 Actor

每个状态可以设置独立的 `Actor`，用于自定义按钮的外观。Actor 需要手动设置父控件为当前 Button。

### 7.3 LuotiAni

支持洛蒂动画，用于按钮的动态效果。

**内嵌动画集成语义（2026-08-10 实施修订）**：

- `setLuotiAni` 将动画挂为内嵌资源：`m_luotiAni->setParent(this)` + 铺满按钮 rect + setVisible(true)——不挂树、不响应鼠标
- `Button::setRenderDevice` override 转发设备给 m_luotiAni：布局/JSON 场景 parse 阶段 loadAniDesc 时无设备，挂树后此处设备就绪 → `LuotiAni::setRenderDevice` 延迟 prepare（`!m_isPrepared && m_totalFrames > 0` 守卫，异常捕获记日志不崩溃）
- `setBoolProperty("playing")` 转发给 m_luotiAni（`Button::setBoolProperty` 命中 `kPlaying` 即透传）——JSON 布局中 `"playing": true` 或 `SetBool("playing")=1` 即可启动播放
- **缩放约定**：内嵌动画构造 scale 恒传 `1.0f,1.0f`，按钮 scale 经 setParent 复合缩放（`m_xxScale = m_xScale * parent->getScaleXX()`）传导到动画；传按钮 scale 会造成双重缩放（2x 按钮 → 4x 内容）

## 8. 使用示例

```cpp
// 基本按钮
auto button1 = ButtonBuilder(nullptr, SRect(50, 50, 120, 40))
    .setCaption("Click Me")
    .setOnClick([](shared_ptr<Button> btn) {
        cout << "Button clicked!" << endl;
    })
    .build();
BENCH->addControl(button1);

// 自定义状态的按钮
auto button2 = ButtonBuilder(nullptr, SRect(50, 100, 120, 40))
    .setCaption("Custom Button")
    .setBackgroundStateColor(StateColor::Type::Background)
    .build();
BENCH->addControl(button2);

// 带动画的按钮
auto button3 = ButtonBuilder(nullptr, SRect(50, 150, 120, 40))
    .setCaption("Animated")
    .setLuotiAni(animation)
    .build();
BENCH->addControl(button3);
```

## 9. 文件结构

```
UICornerstone/
├── include/
│   └── Button.h        # 头文件
├── src/
│   └── Button.cpp      # 实现文件
└── CMakeLists.txt

test/
└── test_button.cpp     # Button 测试

design/
└── Button_Design.md    # 本文档
```
