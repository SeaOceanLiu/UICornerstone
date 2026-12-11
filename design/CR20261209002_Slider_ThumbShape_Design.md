# CR20261209002 设计：Slider 圆形滑块（thumb-shape）

> 状态：**closed（2026-12-09 评审通过、实施并验证；全量回归 99 OK / 0 FAILED）**
> CR：`D:\GitSpace\CornerstoneDesigner\Temp\UICornerstone_配合修改清单_2026-12.md` → CR20261209002（设计器 open / 引擎 open）
> 类型：requirement（新增视觉枚举；不改既有属性语义/ABI）
> 关联：`design/Slider_Design.md`、`design/Shape_Design.md`（RenderDevice 形状图元）
> 边界：本文档只做分析/设计，评审通过后才改源码。

## 1. 问题与现状

### 1.1 当前绘制

`Slider::getThumbRect()` 返回矩形；`Slider::draw()` 的 Thumb 段固定为：

```cpp
rd->setDrawColor(thumbCol);
rd->fillRect(thumbR);
rd->setDrawColor(m_thumbBorderColor);
rd->drawRect(thumbR);
```

水平/垂直两分支都是同一段代码（`src/Slider.cpp:548-552`、`:602-606`）。因此滑块始终是方形。

### 1.2 现有属性

| 属性 | 常量 | 类型 | 现状 |
|---|---|---|---|
| `thumb-size` | `kThumbSize` | Float | 滑块尺寸（逻辑值，实际按 scale 放大） |
| `thumb` | `kThumb` | Color | 常态填充 |
| `thumb-border` | `kThumbBorder` | Color | 边框 |
| `thumb-hover` | `kThumbHover` | Color | 悬停填充 |

Slider 目前**没有** `thumb-pressed` 通道；`m_thumbHovered` 只区分常态/悬停，按压时沿用悬停色。CR 要求“保持语义不变”，本设计不新增 `thumb-pressed`。

### 1.3 性能约束

CR 要求“避免每帧分配、临时 Surface 或重建纹理”。现有可直接复用的 `RenderDevice::drawEllipse()` 是 CPU 顶点生成 + 既有三角形提交，默认实现每次调用都会创建多个 `std::vector`（`src/RenderDevice.cpp:182-203` 的 `ellipsePts`/`fanFill`/`strokePath`）。若每帧直接调用，不满足“无每帧分配”的验收。

### 1.4 缩放与命中

- `getThumbRect()` 的宽高分别乘 `getScaleXX()/getScaleYY()`，非等比缩放时会变成矩形；
- 命中测试使用 `thumbR.contains()` 包围盒（`Slider.cpp:650-651`、`:691-692`）；
- 轨道填充、刻度定位均使用 thumb 中心/尺寸，本次不改。

## 2. 目标与非目标

**目标**

1. 新增 `thumb-shape` 枚举：`square`（默认）/ `circle`；
2. 默认 `square` 的绘制、布局、命中、像素结果与旧版一致；
3. `circle` 在水平/垂直、缩放、悬停、边框下正确显示；
4. JSON / C ABI / C++ Binding 均可读写，保存/重开保留；
5. 绘制路径无 Slider 侧每帧堆分配、无临时 Surface、无每帧纹理重建；
6. 不改变 `thumb-size`、颜色、值 clamp、step 吸附、`value-changed` 频率与提交语义；
7. 更新手册、schema、示例布局与截图。

**非目标**

- 不实现 `round-rect` / `thumb-radius`（仅保留枚举扩展空间，后续 CR）；
- 不做精确圆形命中（CR 明确允许继续用包围盒）；
- 不新增 `thumb-pressed`；
- 不改变 `RenderDevice` 的公共接口或三后端；
- 不改变 Slider 的布局尺寸/轨道几何。

## 3. 架构方案比较

| 方案 | 做法 | 优点 | 缺点 | 结论 |
|---|---|---|---|---|
| A. 每帧 `drawEllipse` | `rd->drawEllipse(cx,cy,rx,ry,fill,border,1)` | 最简单，复用 Shape 图元 | 默认实现每帧多次 `std::vector` 分配，违反 CR5 | 不采用 |
| B. 缓存纹理 | 按尺寸/颜色/DPI 渲染到纹理，每帧 `drawTexture` | 绘制最省，天然平滑 | 需 RenderTarget/透明清屏；Callback 后端 `createRenderTexture` 可选；失效键复杂 | 不采用（V1） |
| C. 缓存三角网格 | 一次生成填充扇形 + 圆环带顶点，每帧复制到复用缓冲后 `drawTriangles` | 三后端通用；Slider 侧零分配；失效键简单；质量与 `drawEllipse` 同为多边形逼近 | 每帧一次顶点复制（约 288 顶点，成本可忽略） | **采用** |
| D. 用 Shape 子控件 | 挂一个圆形 Shape 作为 thumb | 复用绘制 | 多控件树节点/布局/事件开销，thumb 位置每帧变化 | 不采用 |
| E. 精确圆命中 | 距离判定 | 更精确 | 增加交互分支与测试面，CR 允许包围盒 | 不采用 |

## 4. 详细设计

### 4.1 属性与枚举

`include/PropertyNames.h`：

```cpp
PROP_CONSTEXPR const char* kThumbShape       = "thumb-shape";
PROP_CONSTEXPR const char* kThumbShapeSquare = "square";
PROP_CONSTEXPR const char* kThumbShapeCircle = "circle";
```

`include/Slider.h`：

```cpp
enum class SliderThumbShape {
    Square,
    Circle
};

inline SliderThumbShape SliderThumbShapeFromString(const char* s) {
    if (_stricmp(s, PropertyNames::kThumbShapeCircle) == 0)
        return SliderThumbShape::Circle;
    return SliderThumbShape::Square;
}
```

私有成员与接口：

```cpp
SliderThumbShape m_thumbShape;   // 构造默认 Square

void setThumbShape(SliderThumbShape shape) { m_thumbShape = shape; }
SliderThumbShape getThumbShape() const { return m_thumbShape; }
```

属性分发：

```cpp
int Slider::setEnumProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kThumbShape) == 0) {
        if (_stricmp(value, PropertyNames::kThumbShapeSquare) == 0) {
            setThumbShape(SliderThumbShape::Square); return 1;
        }
        if (_stricmp(value, PropertyNames::kThumbShapeCircle) == 0) {
            setThumbShape(SliderThumbShape::Circle); return 1;
        }
        return 0;   // 未知值拒绝，保持原值
    }
    ...
}

int Slider::getEnumProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kThumbShape) == 0) {
        out = (m_thumbShape == SliderThumbShape::Circle)
                  ? PropertyNames::kThumbShapeCircle
                  : PropertyNames::kThumbShapeSquare;
        return 1;
    }
    ...
}
```

`SliderBuilder` 增加 `setThumbShape(SliderThumbShape)`，便于 C++ 直接构造；C ABI/Binding 走通用 `SetEnum/GetEnum("thumb-shape")`，无需新函数。

### 4.2 JSON / LayoutParser / Schema

JSON 以 `thumb` 对象为主（与 `thumb.size` 一致）：

```json
"thumb": {
  "size": 18,
  "shape": "circle",
  "color": { "normal": "#FFFFFFFF" },
  "border": { "normal": "#22C55EFF" }
}
```

`parseSlider()` 的 `thumb` 分支增加：

```cpp
if (thumb.contains(PropertyNames::kShape) &&
    thumb[PropertyNames::kShape].is_string()) {
    slider->setEnumProperty(PropertyNames::kThumbShape,
                            thumb[PropertyNames::kShape].get<string>().c_str());
}
```

兼容 C ABI 属性键的扁平写法：

```json
"thumb-shape": "circle"
```

显式解析与优先级（嵌套优先，扁平仅兜底）：

```cpp
bool shapeParsed = false;
if (thumb.contains(PropertyNames::kShape) &&
    thumb[PropertyNames::kShape].is_string()) {
    slider->setEnumProperty(PropertyNames::kThumbShape,
                            thumb[PropertyNames::kShape].get<string>().c_str());
    shapeParsed = true;
}
if (!shapeParsed && j.contains(PropertyNames::kThumbShape) &&
    j[PropertyNames::kThumbShape].is_string()) {
    slider->setEnumProperty(PropertyNames::kThumbShape,
                            j[PropertyNames::kThumbShape].get<string>().c_str());
}
```

未知值忽略并保持默认 `square`；`thumb.shape` 非法时也不回退到扁平键（嵌套键存在即视为显式声明）。

`docs/schema/declarative-ui.schema.json` 的 `slider.properties` 增加：

```json
"thumb-shape": {
  "type": "string",
  "enum": ["square", "circle"],
  "x-default": "square"
}
```

并在 `thumb.properties` 增加：

```json
"shape": {
  "type": "string",
  "enum": ["square", "circle"],
  "x-default": "square"
}
```

### 4.3 圆形绘制几何

设 `thumbR = getThumbRect()`：

```text
d   = min(thumbR.width, thumbR.height)          // 非等比缩放时取短边，保持正圆
cx  = thumbR.left + thumbR.width  * 0.5
cy  = thumbR.top  + thumbR.height * 0.5
r   = d * 0.5
bw  = max(1.0f, min(getScaleXX(), getScaleYY())) // 屏幕边框宽，至少 1px
```

- 水平/垂直分支共用同一函数，仅 `thumbR` 不同；
- `d` 取短边：等比缩放时就是 `thumb-size × scale`；非等比时不拉成椭圆；
- 命中仍用完整 `thumbR` 包围盒（CR 允许），不改变交互；
- 轨道填充仍用 `thumbR` 中心，与旧版一致。

### 4.4 缓存网格

`Slider.h` 需要包含 `RenderDevice.h`（`RenderDevice::Vertex` 完整定义）；该头文件只依赖 `SColor/Utility`，不会形成循环包含。

私有成员：

```cpp
std::vector<RenderDevice::Vertex> m_circleMesh;      // 以 (0,0) 为圆心
std::vector<RenderDevice::Vertex> m_circleScratch;   // 每帧平移后的提交缓冲
float   m_circleMeshDiameter = -1.0f;
float   m_circleMeshBorder   = -1.0f;
int     m_circleMeshSegments = 0;
SColor  m_circleMeshFill;
SColor  m_circleMeshBorderColor;
```

生成规则：

1. `segments = clamp((int)(d * 0.75f), 24, 64)`（32px thumb 为 24 段，64px 为 48 段，更大为 64 段）；
2. 填充：圆心 + 圆周点组成 `segments` 个三角形（`3*segments` 顶点，填充色）；
3. 边框：外半径 `r`、内半径 `r-bw`（`bw` 钳制到 `r*0.5` 以内），每段 2 个三角形（`6*segments` 顶点，边框色）；
4. 顶点坐标相对 `(0,0)`，颜色写入顶点；
5. `m_circleMesh.reserve(...)` 后 `clear/push_back`，容量稳定；重建结束时同步
   `m_circleScratch.resize(m_circleMesh.size())` 并 `reserve`，保证首帧后拖拽路径无分配。

每帧绘制：

```cpp
void Slider::drawCircleThumb(const SRect& thumbR, SColor fill) {
    const float d  = std::min(thumbR.width, thumbR.height);
    const float bw = std::max(1.0f, std::min(getScaleXX(), getScaleYY()));
    ensureCircleMesh(d, bw, fill, m_thumbBorderColor);   // 仅在键变化时重建

    const float cx = thumbR.left + thumbR.width  * 0.5f;
    const float cy = thumbR.top  + thumbR.height * 0.5f;

    m_circleScratch.resize(m_circleMesh.size());          // 容量已在重建时预留
    for (size_t i = 0; i < m_circleMesh.size(); ++i) {
        RenderDevice::Vertex v = m_circleMesh[i];
        v.x += cx; v.y += cy;
        m_circleScratch[i] = v;
    }
    rd->drawTriangles(m_circleScratch.data(),
                      static_cast<int>(m_circleScratch.size()));
}
```

失效条件（只在以下任意一项变化时重建）：

- `m_thumbShape` 从 square 切到 circle（正式启用）；
- `d`（thumb 实际直径，含 `thumb-size` 与 scale 变化）；
- `bw`（边框宽，含 scale 变化）；
- 填充色（常态/悬停切换）；
- 边框色；
- `segments`（由 `d` 推导，随 `d` 一并变化）。

拖拽期间只有 `cx/cy` 变化，不重建网格，只做一次复用缓冲的平移复制；悬停切换只在进入/离开 thumb 时重建一次。

### 4.5 绘制分支

```cpp
// Thumb
if (m_thumbShape == SliderThumbShape::Circle) {
    drawCircleThumb(thumbR, thumbCol);
} else {
    rd->setDrawColor(thumbCol);
    rd->fillRect(thumbR);
    rd->setDrawColor(m_thumbBorderColor);
    rd->drawRect(thumbR);
}
```

水平/垂直两处都替换为同一分支。`square` 路径保持原有两条绘制调用与参数，确保像素级不变。

### 4.6 悬停 / 按压 / 缩放

| 场景 | 行为 |
|---|---|
| 常态 | `m_thumbColor` 填充，`m_thumbBorderColor` 圆环 |
| 悬停 | `m_thumbHoverColor` 填充（与方形一致），边框不变；网格按填充色失效重建一次 |
| 按压 | 沿用现有语义：`m_thumbHovered` 为 true 时显示 hover 色；无 `thumb-pressed`，本次不新增 |
| 水平/垂直 | 共用 `thumbR` 中心与直径逻辑，无分支差异 |
| 等比缩放 | 圆直径随 scale 放大；`bw` 随 scale 增大 |
| 非等比缩放 | 直径取短边，保持正圆；命中仍为完整矩形包围盒 |
| `thumb-size` 修改 | `d` 变化 → 网格重建一次；布局/值不变 |

### 4.7 性能说明

- Slider 侧每帧仅一次 `m_circleScratch` 复用赋值 + 一次 `drawTriangles`；
- 网格重建只在尺寸/颜色/边框/形状变化时发生，拖拽不重建；
- 不创建 `Surface`、不创建/上传纹理、不调用 `drawEllipse` 的临时 vector 路径；
- `RenderDevice::drawTriangles` 是现有三后端通用路径；SDL3 后端原先每次调用构造 `SDL_Vertex` 数组，本次顺带改为复用成员 scratch（`m_triangleScratch`），避免稳定帧的该部分堆分配。该优化对所有 `drawTriangles` 调用生效，不改变顶点语义。
- 性能数据口径：用 `Platform::GetTicks()` 记录 `BENCH->draw()` 的 CPU 提交耗时；GPU 侧当前无独立计时接口，报告端到端帧时间（draw + present/readPixels）与 CPU 提交耗时，不伪造 GPU 数字。

## 5. 测试计划

新增 `test/test_cr_slider_thumb_shape.cpp`（`auto=5`）：

| 编号 | 用例 | 断言 |
|---|---|---|
| S1 | 默认值 | 新 Slider `GetEnum("thumb-shape")=="square"` |
| S2 | C ABI 读写 | `SetEnum("thumb-shape","circle")==1`，`GetEnum=="circle"`；非法 `"round-rect"` 返回 0 且保持 circle |
| S3 | JSON 嵌套 | `thumb.shape="circle"` 解析后读回 circle |
| S4 | JSON 扁平别名 | 顶层 `thumb-shape="circle"` 解析后读回 circle；两者同时存在时嵌套优先 |
| S5 | 水平圆形像素 | 白底/深色轨道；thumb bbox 四角像素不是 thumb 填充色，中心是 |
| S6 | 方形回归 | 同布局 `square` 的 bbox 四角像素是 thumb 填充色，与旧版一致 |
| S7 | 垂直圆形 | 垂直 Slider 同 S5 |
| S8 | 悬停 | 鼠标移到 thumb 后中心像素变为 `thumb-hover` 色；移出恢复 |
| S9 | 等比缩放 | `scale=2` 时中心/边缘像素与 1x 同比例，圆仍为圆（短边直径） |
| S9b | 非等比缩放 | `scale=(2,1)` 与 `(1,3)` 时仍为正圆：bbox 四角非填充、短边两端为填充，直径等于 `min(w,h)` |
| S10 | 值语义 | 拖拽/点击轨道/键盘/setValue 的 value、step 吸附、`value-changed` 次数与 square 一致 |
| S11 | 性能探针 | 对 static/drag 测 square/circle 的 draw CPU 绝对耗时，并测 BENCH->draw 端到端场景耗时；报告网格重建/分配口径。门禁用绝对上限 0.20ms/帧；2x 仅作参考输出，不报 GPU 伪数据 |
| S12 | 全量回归 | `bash testing_scripts/run_regression.sh` 无 FAILED |

像素用例使用 `BENCH->getRenderDevice()->flush()/readPixels()`（参考 `test_cr_shape_clip.cpp`），固定窗口尺寸、背景、thumb 颜色与位置，避免依赖主题。

C ABI/Binding 覆盖：

- C ABI：`UICornerstone_SetEnum/GetEnum(inst, slider, "thumb-shape", ...)`；
- Binding：`Control::SetEnum/GetEnum("thumb-shape")`（通用封装，无需新增方法）；
- 保存/重开：同一布局 JSON 连续解析两次，读回均为 circle。

## 6. 文档与截图计划

| 文件 | 更新 |
|---|---|
| `docs/controls/slider.html` | 属性表新增 `thumb-shape`（`kThumbShape`，默认 `square`，`square/circle`）；JSON 示例增加 `thumb.shape`；说明非等比缩放取短边、命中仍为包围盒 |
| `docs/assets/controls/layouts/slider.json` | 增加 square/circle 对比行（同一位置/尺寸/颜色，仅 shape 不同） |
| `docs/assets/controls/slider-thumb-shape.png` | 由 `testing_scripts/manual_shots.cpp` 渲染生成，展示水平/垂直 square vs circle |
| `docs/appendix/properties.html` | Slider 属性表补 `thumb-shape` 行 |
| `docs/appendix/declarative-syntax.html` | Slider 属性速查补 `thumb.shape` / `thumb-shape` |
| `docs/schema/declarative-ui.schema.json` | `slider.properties.thumb.properties.shape` + 顶层 `thumb-shape` 枚举 |
| `design/Slider_Design.md` | 补 thumb-shape 章节、缓存网格与失效条件 |
| `design/API_Mapping_Table.md` | Slider 行补 `setThumbShape` → `thumb.shape` → `thumb-shape` SetEnum |
| `README.md` | 若特性列表含 Slider 能力，补“圆形滑块” |
| `design/guidelines/history.md` | 实施闭环记录 |

截图必须来自实际引擎渲染，并与布局 JSON 一起入库；属性/缩放变化后刷新。

## 7. 风险与待确认项

1. **`thumb-pressed` 不存在（评审已确认）**：Slider 当前没有该属性；本 CR 不新增，按压沿用 hover。手册/CR 验收文字改为“按压沿用 hover”，不再写“保持 thumb-pressed”。
2. **非等比缩放（评审已确认）**：取短边保持正圆，不绘制椭圆；命中仍为完整矩形。S9b 覆盖 `(2,1)`/`(1,3)`。
3. **抗锯齿**：缓存网格为多边形逼近（24~64 段），与 `RenderDevice::drawEllipse` 的 32 段默认路径同级，不额外做 AA。若验收要求圆边更平滑，可后续加 1px 羽化环或纹理方案。
4. **后端内部赋值（评审已确认）**：SDL3 `drawTriangles` 内部有 `std::vector<SDL_Vertex>`；本 CR 只保证 Slider 侧无每帧分配、无临时 Surface、无纹理重建，探针报告该后端分配但不作为端到端零分配门禁。
5. **扁平/嵌套键优先级（评审已确认）**：`thumb.shape` 优先，顶层 `thumb-shape` 仅兜底；嵌套键存在但非法时保持默认，不回退扁平键。S4 覆盖两者共存。
6. **`round-rect`/`thumb-radius`**：只保留扩展位，不实现；未知枚举值拒绝，避免静默降级。

## 8. 验收映射

| CR 验收项 | 设计/测试 |
|---|---|
| `thumb-shape=circle` 水平/垂直显示圆形，边框/悬停/缩放正确 | S3/S5/S7/S8/S9 |
| 默认 `square` 与旧工程外观/布局/命中一致 | S1/S6/S10 |
| 拖拽/点击/键盘/setValue 的 value 语义与事件频率不变 | S10 |
| 性能无明显回退、无每帧堆分配/纹理重建 | S11 + §4.7 |
| C ABI/Binding/JSON 读写一致，保存/重开保留 | S2/S3/S4 + §5 C ABI/Binding |
| 设计器属性面板/导出/预览/文档同步 | 设计器侧 + §6 文档计划 |

## 9. 修订记录

- 2026-12-09 v1：初稿，待评审。
- 2026-12-09 v2：评审通过（附实施注意 + 实施前补测）。固化：`thumb-pressed` 不新增、按压沿用 hover；非等比缩放补 S9b；性能验收限定 Slider 侧零分配并报告后端既有分配/重建/绝对耗时；补扁平 `thumb-shape` 显式解析与优先级；重建时同步 `m_circleScratch.reserve`。评审意见：`Temp/CR20261209002_Slider_ThumbShape_Design_评审意见.md`。

## 10. 实施验证（2026-12-09）

- 实施：`thumb-shape` 枚举（square 默认/circle）；嵌套 `thumb.shape` 优先、扁平 `thumb-shape` 兜底；缓存三角网格（24~64 段，`d*0.75`），每帧复用 `m_circleScratch`；`square` 原路径不变；SDL3 `drawTriangles` 增加 `m_triangleScratch` 复用（降低稳定帧分配）。
- 像素：水平/垂直 circle、square 回归、hover、`scale=(2,1)`/`(1,3)` 非等比均通过（S5~S9b）。
- 属性/C ABI：S1/S2/S2b/S3/S4 通过；嵌套优先、扁平兼容、非法值拒绝。
- 性能（SDL3 Debug，4000 次 draw）：`square_static≈0.02ms`、`circle_static≈0.11ms`、`circle_drag≈0.09ms`；场景 `square_scene≈0.27ms`、`circle_scene≈0.28ms`。圆静态/拖拽均低于 0.20ms 绝对门禁；隔离 draw 比值约 5~9x（square 基数极小），场景端到端仅约 1.05x，绝对开销远低于 16.7ms 帧预算。未报 GPU 伪数据。
- 自动化：`test_cr_slider_thumb_shape` **27/27**；全量回归 **99 OK / 0 FAILED**；Schema strict PASS。SFML 同测试 **27/27**（800×600 窗口，像素用例通过；`square_static≈0.107ms`、`circle_static≈0.085ms`）；raylib 同测试 **27/27**（`square_static≈0.004ms`、`circle_static≈0.039ms`、`circle_drag≈0.048ms`，`test_slider` 既有回归 rc=0）。
- 交付：`slider.html`/`properties.html`/`declarative-syntax.html`/`Slider_Design.md`/`API_Mapping_Table.md`/README 已同步；`slider-thumb-shape.png` 由 `manual_shots` 实际渲染生成；release + subModules 已同步（DLL SHA256 `ae7508e202a07dfdcbc5c70ab1b4bfa7ab8e1f299242f331a6f3d46e2ada1fd0`）。
