# CR20261210001 设计 v1 评审意见

- 评审对象：`D:/GitSpace/UIControls/design/CR20261210001_Dialog_ButtonOrder_Design.md`（v1）
- CR：`Temp/UICornerstone_配合修改清单_2026-12.md` → CR20261210001
- 结论：**通过（附实施注意；D3b 示例/单侧冲突判定需修正）**；无架构阻断。

## 1. 三项评审确认

### 1.1 单侧显式 rect 规则

同意方向：显式侧固定，自动侧优先自然槽位，冲突再换槽；两侧显式时 order 不覆盖。

但当前 **D3b 示例与 §4.3 规则矛盾**，实施前必须修正：

- 示例：仅显式 confirm `(142,142,90,30)`，自动 cancel 被期望放到右槽 `(230,142,80,28)`。
- 显式 confirm 的 x 范围是 `142..232`，右槽 x 范围是 `230..310`；两者已经重叠 2px，按 `m_buttonGap=8` 扩边后冲突更明显。
- 也就是说该场景属于“**两个槽位都与显式 rect 相交**”，应走 §4.3 第 5 条，而不是示例中的“换到右槽”。
- 修正建议：先同时检测自然槽和另一槽；自然槽空闲用自然槽，另一槽空闲用另一槽；两槽都冲突则保持显式侧优先，自动侧可停留在自然槽并明确文档/验收允许重叠，或另定“显式侧外扩”规则。不要声称自动侧一定无重叠。
- 补测：D3c（两槽均冲突）断言实际选择的槽位/重叠行为与文档一致；D3b 示例改为真正只有一侧冲突的矩形。

### 1.2 运行期 confirm-visible

**同意补齐**。当前 `setConfirmButtonVisible` 只改 `m_showConfirmButton`，C ABI 运行期 `SetBool("confirm-visible",0)` 不会隐藏已创建按钮，验收不成立。设计要求：

- 已创建：false→`setVisible(false)`；true→已有按钮 `setVisible(true)`，无按钮则补建；
- 未创建：只记录标志，create 时按标志创建/不创建；
- 补建/显示后重新 `layoutContent()`，避免位置/内容区陈旧；
- `m_btnConfirm == nullptr` 时 Dialog 布局不得解引用；
- `confirm-visible=false` 时内容区保留按钮行高度，需给出**精确 content rect 公式**（建议与可见时一致：`h - padding*2 - btnH - padding`），并补 D6 像素/rect 断言，避免取消按钮覆盖内容。
- 补测运行期 false→true→false 多次，确认无重复按钮、无 z-order/焦点异常。

### 1.3 极窄 Dialog

同意不新增自适应/不缩小按钮，沿用现有溢出行为；文档明确“极窄时按钮可能溢出客户区，由宿主调整尺寸或显式 rect”，不把溢出当成本 CR 回归。

## 2. 其它实施注意

- `button-order` 只由 Dialog 响应；ConfirmPopup/Popup 返回 0（D8），不要因基类通用属性分发误接受。
- 默认 `cancel-confirm` 必须与旧版 rect/像素/内容区完全一致；显式两侧 rect 时 order 不参与（D5）。
- `setButtonOrder()` 在 `m_isCreated` 时调用布局，未创建时只记录；`create/open` 路径都要按当前 order 布局。
- 单侧显式 rect 使用客户区坐标，不重复加 padding；`width/height==0` 视为未设置。
- `confirm-visible=false` 时显式 confirm rect 不应参与布局；仅取消的显式 rect/右下槽位生效，文档写明。
- 极窄或显式 rect 冲突时不要静默把按钮移到弹窗外；按 §4.3 的“显式优先/允许重叠”路径处理并记录。
- `Dialog_Design.md` 默认顺序旧描述（确定左/取消右）需同步修正，避免与实现再次相反。
- 测试至少覆盖：D1/D2 默认与 reverse；D3/D3b/D3c/D4/D5 单侧/双侧显式；D6/D7 隐藏与运行期恢复；D8/D9/D10 ABI/Binding/JSON/非法值；D11/D12 几何/事件/回归。

## 3. 结论

设计方向正确，**通过（附实施注意）**。实施前请修正 D3b/单侧槽位冲突示例，补 D3c 与 content rect 精确断言；其余按 §6 文档/截图计划执行。
