# CR20261209002 设计 v1 评审意见

- 评审对象：`D:/GitSpace/UIControls/design/CR20261209002_Slider_ThumbShape_Design.md`（v1）
- CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261209002
- 结论：**通过（附实施注意 + 实施前补测）**；无阻断项。

## 1. 四个重点确认

### 1.1 `thumb-pressed`

当前 Slider 没有 `thumb-pressed` 属性；同意本 CR **不新增按压独立颜色**，按压沿用悬停色，保持现有语义。

- 需要把 CR 验收文字中的 `thumb-pressed` 删除/改为“按压沿用 hover”；若产品后续要独立按压色，另立 CR。
- 文档不要写“thumb-pressed 保持”，避免用户误以为已有属性。

### 1.2 非等比缩放

同意 `circle` 取 `min(thumbR.width, thumbR.height)` 的短边直径，保持正圆；不跟随矩形变椭圆。

- 命中继续用完整 `thumbR` 包围盒（CR 已允许），文档明确“视觉圆、命中矩形”。
- 测试计划需补 **S9b：非等比 scale（如 x=2,y=1 或 x=1,y=3）**，断言仍为正圆、中心/边缘像素与短边一致；否则该设计决策没有自动化覆盖。

### 1.3 性能口径

同意设计 §4.7 将范围限定为 **Slider 侧无每帧分配、无临时 Surface、无纹理重建**；SDL3 `drawTriangles` 内部既有 `std::vector<SDL_Vertex>` 分配不在本 CR 范围。

- CR 验收文字需同步改为“Slider 侧零分配 + 后端既有分配需测量/报告”，否则“无每帧分配”会被理解为端到端零分配。
- S11 不能只用“circle ≤ 2x square”作为唯一判据：
  - 必须报告 square/circle 的 draw CPU 绝对耗时、端到端帧时间、网格重建次数；
  - 2x 仅作上限；若 circle 明显高于 square，再评估缓存纹理/SDL 专用路径；
  - 无 GPU 计时接口时不要伪造 GPU 数字，只报 CPU/端到端。
- 建议在重建时同时 `m_circleScratch.reserve(...)`，保证首帧后拖拽路径无分配；测试探针统计分配/重建次数。

### 1.4 嵌套/扁平键

- 同意 `thumb.shape` 优先、顶层 `thumb-shape` 兼容。
- 设计 §4.2 只给了嵌套解析片段，需补**扁平 `thumb-shape` 的显式解析代码与优先级**（不能依赖通用属性解析器未声明的行为）；S4 覆盖两者同时存在。
- schema 同时声明 `thumb.shape` 与顶层 `thumb-shape`；导出/读回必须一致。

## 2. 其它实施注意

- 缓存网格失效键需包含：形状、`d`、`bw`、填充色、边框色、segments；`square` 路径保持原 `fillRect/drawRect` 不变。
- `bw` 的语义（按 scale 取 min、至少 1px）要在文档/测试中固定；非等比缩放时边框不要超出短边半径。
- 圆环内半径 `r-bw` 需按设计钳制，避免负半径/自交；24~64 段的多边形在 `thumb-size` 很小时要检查视觉锯齿，必要时提高最小段数。
- `m_circleScratch.resize` 前确保容量已预留；重建路径 `reserve/clear/push_back` 不应产生每帧分配。
- `RenderDevice.h` 进入 `Slider.h` 后检查编译依赖/包含顺序；三后端 `drawTriangles` 顶点格式与 `SColor` alpha 一致。
- 手册/截图计划完整；截图必须来自实际引擎渲染。

## 3. 结论

方案（方形默认 + 圆形短边 + 缓存三角网格 + 包围盒命中）可行，**通过（附实施注意 + 补测）**。实施前补齐 S9b、扁平键解析说明、性能/分配口径与 CR 文字修正。
