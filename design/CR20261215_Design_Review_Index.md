# CR20261215001 / CR20261215002 设计评审包

> 状态：**已实施并验证；待设计器联调**
> 提交方：UICornerstone 引擎
> 评审方：设计器
> 基线/交付：DLL `91d4347f…`、validator `7bd718b2…`、part-types `822f875a…`

## 文档

| CR | 类型 | 设计文档 | 状态 | 依赖 |
|---|---|---|---|---|
| CR20261215001 | requirement | [CR20261215001_LeafPartTypeExpansion_Design.md](CR20261215001_LeafPartTypeExpansion_Design.md) | 已实施并验证（27/27、全量 109 OK、validator 65/65；检视补丁已纳入） | CR20261214004 |
| CR20261215002 | requirement | [CR20261215002_ButtonAlignment_Design.md](CR20261215002_ButtonAlignment_Design.md) | 已实施并验证（27/27、全量 109 OK、validator 65/65） | CR20261215001 |

## CR20261215001 已确认决策

- Slider 使用运行时颜色字段：`border`/`track`/`track-fill`/`thumb`/`thumb-border`/`thumb-hover`/`tick`/`label`。
- 加载型字段纳入首版：`image`、`image-resource`、`animation.path`。
- Image 同 part 同时含 `image` 与 `image-resource`：validator Error；运行期 warn+skip。
- 表 version 2，无旧版兼容分支。
- CheckBox 可选字段 `style`/`layout`/`vertical-align`/`size-ratio` 纳入首版。

## 评审修订摘要

- B1：组件 part 字段校验改为 part-types 表优先；Slider `track/thumb/tick` 颜色字符串正例与普通 object 回归并行。
- B2：Slider `interval→tick-interval`、`length→tick-length`、`thickness→track-thickness`、`size→label-font-size`；`thumb-shape` 纳入首版。
- B3：`password-char` 用 `type:char`；空串重置 `*`，单字节写入，多字符/多字节拒绝。
- B4：CheckBox `check-state` 优先；validator 对同时出现 `checked`/`check-state` 报 Error；运行期按顺序防覆盖。
- B5：Button `setCaptionLabel()` 用 `m_captionAlignmentExplicit`，避免覆盖 parser 已设置的 `caption-label.alignment`（mid-right 回归）。
- S1：ProgressBar `text/custom-text/text-mode` 顺序固定；S2：version 2 无旧版消费分支；S3：Image 互斥整 part 预检、主题记录最终 runtimeKey。
- 15002 四项待确认问题均已按设计器意见落为契约。

## 建议实施顺序

- CR20261215001 先实施：注册表 v2 + 11 类字段/类型/颜色/加载字段 + validator/设计器通用行。
- CR20261215002 在 CR15001 基础上追加 button alignment（表项、Button 转发/缓存、validator typeRef 回退）。
- 两项均需评审通过后再实施；设计器联调后按 CR 状态分别维护。

## 验收基线（实施后）

- 11 类各至少一个直接子 part fixture；Button alignment 正/负例；图像/动画加载与重放；
- `auto=2`、`auto=3`、strict、保存/重开/预览/导出；
- Debug/Release、validator ctest、全量回归零失败。
