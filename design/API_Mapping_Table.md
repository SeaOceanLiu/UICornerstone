# UICornerstone API 全面映射表

版本:2026-09-21 · 覆盖:核心引擎内部 API ↔ JSON ↔ 属性系统 ↔ C ABI ↔ C++Binding

## 读表约定(缩写与图例)

- **内部API**列:方法名(去签名、去 get 对);引擎管线方法(create/draw/handleEvent 等)不在表内。
- **JSON** 列:声明式 UI 字段;— = 声明式不可表达。
- **属性**列:PropertyNames 属性键(即 `set*Property` 分发的键名)。
- **CABI** 列:有属性键 → 只写入口类型 `SetString/SetInt/SetFloat/SetBool/SetEnum/SetColor/SetStateColor/SetPtr/SetCallback`(键名见"属性"列,`Get*` 对称存在);专用函数 → 短名(完整名为 `UICornerstone_<短名>`)。
- **Binding** 列:有属性键 → 入口类型与 CABI 相同(经 `Control::`);专用 → `UICornerstone::<短名>` 或 `Control::<短名>`。CR20261220001：`Control::SetPtr` 返回 `bool` 透传 C ABI `SetPtr` 结果（其余 `Set*` 仍为 `void`）。
- **缺口**列:✅已覆盖 · 🔧专用CABI · ⚠️需补CABI/Binding · ⛔引擎内部/派生查询(无需)。
- 事件回调:CABI `SetCallback("事件名")`、Binding `Control::SetCallback("事件名")`、JSON `events.onXxx`。

---

## 1. 基类 Control(通用)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setRect | rect | — | SetRect | SetRect | 🔧 |  |
| moveTo/resizeTo/setLeft/… | — | — | — | — | ⛔便捷组合 |  |
| setScaleX/Y + 运行期控件缩放 | scale | — | SetControlScale/GetControlScale | SetScale/SetScaleX/SetScaleY/GetScaleX/GetScaleY | ✅专用API | CR20261216001（无新 JSON/PropertyNames 字段） |
| setVisible | visible | visible | SetBool | SetBool | ✅ |  |
| setEnable | enabled | enabled | SetBool | SetBool | ✅ |  |
| setTransparent | transparent | transparent | SetBool | SetBool | ✅ |  |
| setBorderVisible | border-visible | border-visible | SetBool | SetBool | ✅ |  |
| setBg/Border/Text/TextShadowStateColor | colors.4态 | background/border/text/text-shadow(+子键) | SetStateColor | SetStateColor | ✅ |  |
| 16个逐状态颜色setter | 同上 | 同上(子键) | SetStateColor | SetStateColor | ✅可替代 |  |
| setAlwaysOnTop | — | always-on-top | SetBool | SetBool | ✅ | 属性 |
| setState | — | state | SetEnum("state") | SetEnum("state") | ✅ | 属性 |
| setFocused/focusable/tabIndex | — | focusable/tab-index | SetBool/SetInt | SetBool/SetInt | ✅ | 属性 |
| setShowFocusRing/…/setFocusBoundary | — | show-focus-ring/focus-ring-always-visible/focus-ring-color/focus-ring-style/focus-boundary | SetBool/SetColor/SetEnum | 同 | ✅ | 属性 |
| addControl/removeControl | children | — | AddChildControl | — | 🔧 |  |
| setParent | — | — | — | — | ⛔ |  |
| setMargin | margin | margin-left/top/right/bottom | SetFloat("margin-*") | SetFloat("margin-*") | ✅ | 属性 |
| setId/getId | id | — | GetControlId | — | 🔧 | 暂不需要(见文末决策) |
| getControlType | type | control-type(只读) | GetString("control-type")并存GetControlType | GetString("control-type") | ✅ | 保留CABI(见文末决策) |
| isContainsPoint/map*/setContext | — | — | — | — | ⛔内部 |  |

## 2. Actor(Image)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| loadFromFile/Resource | image/imageResource | image/image-resource | SetString | SetString | ✅ |  |
| loadTextureFromSurface/setTexture | — | — | — | — | ⚠️对象注入 | CABI/Binding |
| setScaleType | scale-type | scale-type | SetEnum（stretch/fit-center/center-crop/none/**tile** v1.1.1） | SetEnum | ✅ |  |
| setSourceRect/clearSourceRect | sourceRect（后续） | — | ActorSetSourceRect（清除 x<0/w≤0/h≤0） | ImageSetSourceRect（v1.1.1） | ✅专用 |  |
| setMatchParentRect | match-parent-rect | match-parent-rect | SetBool | SetBool | ✅ |  |
| setAlpha | — | alpha | SetInt | SetInt | ✅ | JSON |
| setAnchorPoint(枚举) | anchor | anchor | SetEnum | SetEnum | ✅方向锚 |  |
| setAnchorPoint(x,y) | — | anchor-x/anchor-y | SetFloat("anchor-x"/"anchor-y") | SetFloat(...) | ✅ | 属性 |
| setRect | rect | — | SetRect | SetRect | 🔧 |  |

## 3. Button

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setCaption | caption | caption | SetString | SetString | ✅ |  |
| setCaptionSize | caption-size | caption-size | SetFloat | SetFloat | ✅ |  |
| setCaptionLabel | caption-label | caption-label | GetPtr（读句柄，句柄约定 Control*） | GetPtr + FromHandle | 🔧 | CR20261127003：空 caption 首次 GetPtr 懒创建；重复同句柄；setCaption("") 不销毁 |
| setTextShadowEnable | shadow.enabled | shadow | SetBool | SetBool | ✅ | #12 统一键（text-shadow-enable 已删除） |
| setTextStateColor | colors.text | text | SetStateColor | SetStateColor | ✅ |  |
| 4个状态Actor | actors.* | normal/hover/pressed/disabled-image | SetString | SetString | ✅路径式 |  |
| setLuotiAni | luotiAni | animation | SetString | SetString | ✅路径式 |  |
| setOnClick | onClick | click | SetCallback | SetCallback | ✅ |  |
| getCaptionRect | — | — | — | — | ⛔查询 |  |
| CreateImageButton(n,h,p) | →Button+3态Actor | — | CreateImageButton | CreateImageButton | 🔧工厂 | 暂不需要 |
| CreateAnimatedButton(jsonc) | →Button+luotiAni | — | CreateAnimatedButton | CreateAnimatedButton | 🔧工厂 | 暂不需要 |

## 4. CheckBox

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setCheckState | check-state | check-state | SetEnum | SetEnum | ✅ |  |
| setTriStateEnabled | tri-state | tri-state | SetBool | SetBool | ✅ |  |
| setStyle | style | style | SetEnum | SetEnum | ✅ |  |
| setLayout | layout | layout | SetEnum | SetEnum | ✅ |  |
| setVerticalAlign | vertical-align | vertical-align | SetEnum | SetEnum | ✅ |  |
| setSizeRatio | size-ratio | size-ratio | SetFloat | SetFloat | ✅ |  |
| setCaptionSize | caption-size | caption-size | SetFloat | SetFloat | ✅ |  |
| getPtrProperty("caption-label") | — | caption-label | GetPtr（读句柄，句柄约定 Control*） | GetPtr + FromHandle | 🔧 | 内部 caption Label 直控 |
| 4个标记颜色 | checkColor/crossColor/indeterminateColor/boxBorderColor | check/cross/indeterminate/box-border | SetColor | SetColor | ✅ |  |
| setOnCheckChanged | onCheckChanged | check-changed | SetCallback | SetCallback | ✅ |  |

## 5. ColorPicker

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setColor | color | color | SetString | SetString | ✅ |  |
| setPresetColors | presets | — | — | — | ✅JSON静态 |  |
| setPresetLayout | presetLayout | preset-cols/preset-rows | SetInt | SetInt | ✅ |  |
| setClosedSwatchSize | closed-swatch-size | closed-swatch-size | SetFloat | SetFloat | ✅ |  |
| setClosedFontSize | closed-font-size | closed-font-size | SetInt | SetInt | ✅ |  |
| setClosedTextColor | closed-text-color | closed-text | SetColor | SetColor | ✅ |  |
| setPopupBGColor | popup-bg | popup-bg | SetColor | SetColor | ✅ |  |
| openPopup(私有) | — | — | — | — | ⛔交互驱动 | 暂不需要 |
| isPopupVisible | — | popup-visible | GetBool("popup-visible") | GetBool("popup-visible") | ✅ | 属性 |
| setOnColorChanged | onColorChanged | color-changed | SetCallback | SetCallback | ✅ |  |
| setAllowExpression（P0-110） | allow-expression | allow-expression | SetBool | SetBool | ✅ |  |
| setColorExpression（P0-110） | color-expression | color-expression | SetString | SetString | ✅ |  |
| setOnExpressionChanged（P0-110） | onExpressionChanged | expression-changed | SetCallback（strVal） | SetCallback + `IsExpressionChanged`/`GetExpression` | ✅ |  |

## 6. ComboBox

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setItems | items | — | — | — | ✅JSON静态 | CABI/Binding |
| addItem/removeItem/clearItems | — | — | ComboBoxAddItem/ComboBoxRemoveItem/ComboBoxClearItems | 同 | 🔧专用CABI | CABI/Binding |
| setSelectedIndex | selected-index | selected-index | SetInt | SetInt | ✅ |  |
| setSelectedValue | — | selected-value | SetString | SetString | ✅ |  |
| setPlaceholder | placeholder | placeholder | SetString | SetString | ✅ |  |
| setEditable | editable | editable | SetBool | SetBool | ✅ |  |
| setCycleEnabled | cycle-enabled | cycle-enabled | SetBool | SetBool | ✅ |  |
| 箭头/项/列表尺寸 | arrow-width / item-height / max-visible-items | arrow-width/item-height/max-visible-items | SetFloat×2/SetInt | 同 | ✅ |  |
| 7个颜色 | arrow/item-*… | arrow/arrow-hover/item-selected/item-hover/item-disabled/list-bg/list-border | SetColor | SetColor | ✅ |  |
| openPopup(私有) | — | — | — | — | ⛔交互驱动 | 暂不需要 |
| getSelectedLabel/getItems/… | — | selected-label | GetString("selected-label") | GetString("selected-label") | ✅ | 属性 |
| getListPanel/getListScrollBar | — | list-panel/list-scroll-bar | GetPtr("list-panel"…) | GetPtr("list-panel"…) | ✅ | 属性 |
| openPopupForTest | — | — | — | — | ⛔测试入口 | 暂不需要 |
| setOnSelectionChanged | onSelectionChanged | selection-changed | SetCallback | SetCallback | ✅ |  |

## 7. Dialog / Popup / ConfirmPopup

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| open/close | dialogs声明 | visible(open/close)/popup-visible/result | SetBool("visible")→open+close;GetBool("popup-visible");GetInt("result") | 同 | ✅ | 属性 |
| isPopupVisible/getResult | — | popup-visible/result | GetBool("popup-visible")/GetInt("result") | 同 | ✅ | 属性 |
| getConfirmButton/getCancelButton | — | confirm-button/cancel-button | GetPtr("confirm-button"…) | GetPtr("confirm-button"…) | ✅ | 属性 |
| recreateButtons | — | — | — | — | ⛔内部 | 暂不需要 |
| setCentered/Anchored/Absolute | centered | centered-mode | SetEnum | SetEnum | ✅(offset需JSON) |  |
| setContent | content | content | SetPtr | SetPtr | ✅ |  |
| setCloseOnClickOutside/Esc | close-on-click-outside / close-on-esc | close-on-click-outside/close-on-esc | SetBool | SetBool | ✅ |  |
| ConfirmBtn可见/文本/尺寸 | confirm-button / button-height / button-gap | confirm-visible/confirm-text/button-height/button-gap | SetBool/SetString/SetFloat×2 | 同 | ✅ |  |
| setButtonOrder（CR20261210001） | button-order | button-order | SetEnum | SetEnum | ✅ |  |
| setCancelButtonText | cancel-button | cancel-text | SetString | SetString | ✅ |  |
| 按钮矩形/setPadding | — | — | — | — | ⚠️ | 属性 |
| setOnClose/Confirm/Cancel | onClose/onConfirm/onCancel | close/confirm/cancel | SetCallback | SetCallback | ✅ |  |
| 布局弹窗生命周期（CR20261211001） | controls/dialogs | — | close 后实例池保活；DestroyControl 释放 | 同 | ✅ | 无新 API |

## 8. EditBox

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setText | text | text | SetString | SetString | ✅ |  |
| setPlaceholder | placeholder | placeholder | SetString | SetString | ✅ |  |
| setPasswordMode | password-mode | password-mode | SetBool | SetBool | ✅ |  |
| setPasswordChar | password-char | password-char | SetInt("password-char") | SetInt("password-char") | ✅ | 属性 |
| setFont/fontSize/alignment | font/size/alignment | font/font-size/align | SetEnum/SetInt/SetEnum | 同 | ✅ |  |
| setMargin | margin | margin-left/top/right/bottom | SetFloat("margin-*") | SetFloat("margin-*") | ✅ | 属性 |
| selectAll/setSelection/… | — | — | EditBoxSelectAll/EditBoxSetSelection/… | EditBoxSetSelection等 | 🔧专用CABI | CABI/Binding（CR20261225001：CodeEditor 快速路径，无新 API） |
| copy/cut/paste | — | — | EditBoxCopy/EditBoxCut/EditBoxPaste | 同 | 🔧专用CABI | CABI/Binding；只读/不可编辑 Cut/Paste 返回 0 不写剪贴板（CR20261226001） |
| undo/redo/历史快照 | canUndo/canRedo/undo/redo/clearUndoHistory/saveHistoryState/restoreHistoryState | — | EditBoxCanUndo/CanRedo/Undo/Redo/ClearUndoHistory/SaveHistoryState/RestoreHistoryState/DestroyHistoryState；GetFocusedEditInfo | EditBoxCanUndo/...；EditHistoryState/FocusedEditInfo；GetFocusedEditInfo | 🔧专用CABI+Bind | CR20261226001 |
| getCursorPosition | — | — | — | — | ⛔查询 |  |
| setOnTextChanged | onTextChanged | text-changed | SetCallback | SetCallback | ✅ |  |
| setOnEnter | onEnter | enter | SetCallback | SetCallback | ✅ |  |

## 9. HandleControl(编辑器辅助,建议豁免)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setTarget/detach | — | — | CreateHandleControl(target,…) | CreateHandleControl | 🔧绑定 | 已满足 |
| setHandleSize/MinSize/3色/4可见性 | — | — | — | — | ⚠️全部无键 | 暂不需要 |

## 10. Label

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setCaption | caption/text | caption | SetString | SetString | ✅ |  |
| setFont | font | font | SetEnum | SetEnum | ✅ |  |
| setFontSize | size | font-size | SetInt | SetInt | ✅ |  |
| SetFontStyle | font.style（数组组合） | font-style + font-bold/font-italic/font-underline/font-strikethrough | SetEnum("font-style") / SetBool("font-bold")… | 同（SetEnum/SetBool） | ✅ | 组合=JSON数组或 Bool 分位 |
| setAlignmentMode | alignment | align | SetEnum | SetEnum | ✅ |  |
| setShadow | shadow | shadow | SetBool | SetBool | ✅ |  |
| setShadowOffset | — | shadow-offset-x/shadow-offset-y | SetFloat | SetFloat | ✅ | JSON/属性 |
| setLineHeight | line-height | line-height | SetInt | SetInt | ✅ |  |
| setLineSpacingRatio | line-spacing-ratio | line-spacing-ratio | SetFloat | SetFloat | ✅ |  |
| setEnableExpand | expand | expand | SetBool | SetBool | ✅ |  |
| setClickable | — | clickable | SetBool | SetBool | ✅ |  |
| setDebugDraw | debug-draw | debug-draw | SetBool("debug-draw") | SetBool("debug-draw") | ✅ | 属性 |
| setOnClick | onClick | click | SetCallback | SetCallback | ✅ |  |
| setOnPropertyChanged | — | property-changed | SetCallback | SetCallback | ✅ | JSON |
| loadFromFile(字体) | font-file / font-resource | font-file/font-resource | SetString | SetString | ✅ |  |
| getHotRect | — | — | — | — | ⛔查询 |  |

## 11. LuotiAni(Animation)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| loadFromFile/Resource | luotiAni/animation | animation | SetString | SetString | ✅ |  |
| play/pause | playing | playing | SetBool | SetBool | ✅ |  |
| resume | — | — | — | — | ⚠️语义区分(playing 可部分表达) | 属性 |
| prepare(startFrame) | — | — | AnimationPrepare(startFrame) | AnimationPrepare(startFrame) | 🔧专用CABI | CABI/Binding |
| setFrame | frame | frame | SetInt | SetInt | ✅ |  |
| setLoop | loop | loop | SetBool | SetBool | ✅ |  |
| setFrameFilter | — | — | AnimationSetFrameFilter(flag) | AnimationSetFrameFilter(flag) | 🔧专用CABI | CABI/Binding |
| getTotalFrames/… | — | total-frames/current-frame | GetInt("total-frames"…) | GetInt("total-frames"…) | ✅ | 属性 |
| AnimationEnded 回调 | events.onAnimationEnded | — | SetCallback（kEventAnimationEnded，intVal=m_id） | SetCallback + Event::IsAnimationEnded/GetAnimationEndedId | ✅ |  |
| setOnAnimationEnded（CR20261209001） | events.onAnimationEnded | — | SetCallback | SetCallback | ✅ | 布局导出已接入 |

## 12. MenuBar / MenuPanel / MenuItem

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| MenuBar::addMenu/removeMenu | menus | — | MenuBarAddMenu | MenuBarAddMenu | 🔧 |  |
| setBarHeight | bar-height | bar-height | SetFloat | SetFloat | ✅ |  |
| setManualPosition | manual-position | manual-position | SetBool | SetBool | ✅ |  |
| setItemHeightRatio/fontSize | — | item-height-ratio/label-font-size | SetFloat | SetFloat | ✅ |  |
| enterMenuMode/…/closeAllMenus | — | — | — | — | ⚠️命令式 | 暂不需要 |
| MenuPanel::addItem/addSeparator | menus内items | — | MenuPanelAddItem/AddSeparator | MenuPanelAddItem/AddSeparator | 🔧 |  |
| show/hide/setPosition | — | visible | SetBool | SetBool | ✅位置⚠️ |  |
| setFontSize/ItemHeightRatio/FontName | — | label-font-size/item-height-ratio/font | SetFloat×2/SetEnum | 同 | ✅ | JSON |
| hitTest/getItemAt/… | — | — | — | — | ⛔查询 |  |
| MenuItem::setCaption/Shortcut/Checked | caption/shortcut/checked | caption/shortcut/checked | SetString×2/SetBool | 同 | ✅ |  |
| setItemId | — | item-id | SetString | SetString | ✅ |  |
| setSubMenu | 嵌套menus | — | MenuItemSetSubMenu | MenuItemSetSubMenu | 🔧 |  |
| setLeadingControl/Gap/FontName/OwnFontSize | leadingControl/leadingGap/font/size | item-leading-control/item-leading-gap/item-font/item-font-size | SetPtr/SetFloat/SetEnum/SetInt | 同 | ✅ |  |
| setOnClick | onClick | click | SetCallback | SetCallback | ✅ |  |
| closeMenuChain | — | — | — | — | ⚠️命令式 | 暂不需要 |

## 13. NumericUpDown

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setValue | value | value | SetFloat | SetFloat | ✅ |  |
| setRange | range.min/max | range-min/range-max | SetFloat | SetFloat | ✅ |  |
| setStep | step | step | SetFloat | SetFloat | ✅ |  |
| setPageStep | page-step | page-step | SetFloat | SetFloat | ✅ |  |
| setDecimals | decimals | decimals | SetInt | SetInt | ✅ |  |
| setReadOnly | read-only | read-only | SetBool | SetBool | ✅ |  |
| setButtonWidth | button-width | button-width | SetFloat | SetFloat | ✅ |  |
| setArrowColor + 显式 7 色（CR20261230001） | arrow+…/arrow-bg* / arrow-separator | arrow/arrow-hover/arrow-pressed/arrow-bg/arrow-bg-hover/arrow-bg-pressed/arrow-separator | SetColor | SetColor | ✅ | Builder `setArrowStyleColors`（无新 C ABI/Binding 函数） |
| stepValue | — | — | NumericUpDownStep(dir) | NumericUpDownStep(dir) | 🔧专用CABI | CABI/Binding |
| setOnValueChanged | onValueChanged | value-changed | SetCallback | SetCallback | ✅ |  |

## 14. Panel

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| addControl/removeAll | children | — | AddChildControl | — | 🔧 |  |
| setLayoutEngine | layout(type/gap/padding/columns/rows) | layout | SetEnum | SetEnum | ✅参数可声明 |  |
| 3个setChild*Props | flowWeight/anchor/grid… | child-id/flow-weight/anchor/anchor-offset-x/anchor-offset-y/grid-row/grid-col/grid-row-span/grid-col-span | SetString("child-id")定位+SetFloat/SetInt/SetEnum | 同 | ✅ | 属性 |
| reflowChildren | — | — | — | — | ⛔内部 |  |
| setRect | rect | — | SetRect | SetRect | 🔧 |  |

## 15. ProgressBar

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setValue | value | value | SetFloat | SetFloat | ✅ |  |
| setRange | range.min/max | range-min/range-max | SetFloat | SetFloat | ✅ |  |
| setStyle | style | style | SetEnum | SetEnum | ✅ |  |
| setTextMode | text-mode | text-mode | SetEnum | SetEnum | ✅ |  |
| setCustomText | custom-text | custom-text | SetString | SetString | ✅ |  |
| 3个颜色 | progressColor/backgroundColor/text | progress/background/text | SetColor | SetColor | ✅ |  |
| setAnimationSpeed | animation-speed | animation-speed | SetFloat | SetFloat | ✅ |  |
| setFont/Size/Align | font/size/alignment | font/font-size/align | SetEnum/SetInt/SetEnum | 同 | ✅ |  |
| setOnValueChanged | onValueChanged | value-changed | SetCallback | SetCallback | ✅(基类接管,已可用) | 属性 |
| getPercent/getTextLabel | — | percent | GetFloat("percent") | GetFloat("percent") | ✅ | 属性 |

## 16. ScrollBar

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setValue | value | value | SetFloat | SetFloat | ✅ |  |
| setRange | range.min/max | range-min/range-max | SetFloat | SetFloat | ✅ |  |
| setPageSize | page-size | page-size | SetFloat | SetFloat | ✅ |  |
| setStepSize | step-size | step-size | SetFloat | SetFloat | ✅ |  |
| setOrientation | orientation | orientation | SetEnum | SetEnum | ✅ |  |
| setThickness | thickness | thickness | SetFloat | SetFloat | ✅ |  |
| 4个颜色 | track/thumb+… | track/thumb/thumb-hover/thumb-pressed | SetColor | SetColor | ✅ |  |
| setOnPositionChanged | onPositionChanged | position-changed | SetCallback | SetCallback | ✅ |  |
| shouldShow/isDragging | — | — | — | — | ⛔查询 |  |

## 17. Slider

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setRange | range.min/max | range-min/range-max | SetFloat | SetFloat | ✅ |  |
| setStep | step | step | SetFloat | SetFloat | ✅ |  |
| setValue | value | value | SetFloat | SetFloat | ✅ |  |
| setStyle | style | style | SetEnum | SetEnum | ✅ |  |
| setReverse | reverse | reverse | SetBool | SetBool | ✅ |  |
| setTrackThickness/ThumbSize | thickness/thumb | track-thickness/thumb-size | SetFloat | SetFloat | ✅ |  |
| setThumbShape（CR20261209002） | thumb.shape | thumb-shape | SetEnum | SetEnum | ✅ |  |
| 5个轨道/滑块颜色 | track/fillColor/thumb+… | track/track-fill/thumb/thumb-border/thumb-hover | SetColor | SetColor | ✅ |  |
| 3个刻度 | interval/length/tick | tick-interval/tick-length/tick | SetFloat×2/SetColor | 同 | ✅ |  |
| setShowValueLabel | show-value-label | show-value-label | SetBool | SetBool | ✅ |  |
| 5个标签配置 | labelFormat/labelGap/label | label-font/label-font-size/label/label-format/label-gap | SetEnum/SetInt/SetColor/SetString/SetFloat | 同 | ✅(label-font-size已补) | 属性 |
| setOnValueChanged | onValueChanged | value-changed | SetCallback | SetCallback | ✅ |  |

## 18. Splitter

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setOrientation | orientation | horizontal | SetBool | SetBool | ✅ |  |
| getLinkedLayoutMode | —（运行期只读） | linked-layout-mode（manual/flow/priority） | GetEnum | GetEnum | ✅（CR20261205001） |  |
| setLinkedControls/… | first-linked / second-linked | first-linked/second-linked | SetPtr | SetPtr | ✅ |  |
| setSplitRatio | ratio | ratio | SetFloat | SetFloat | ✅ |  |
| setMinSize | first-min / second-min | first-min/second-min | SetFloat | SetFloat | ✅ |  |
| setThickness | thickness | thickness | SetFloat | SetFloat | ✅ |  |
| setColor | line+… | line/line-hover/line-drag | SetColor | SetColor | ✅ |  |
| setOnSplitterMoved | onSplitterMoved | moved | SetCallback | SetCallback | ✅ |  |

## 19A. CodeEditor（CR20261224001）

| 功能 | C++ 核心 API | C ABI | C++ Binding | JSON/属性键 |
|---|---|---|---|---|
| 创建 | `CodeEditor(parent, rect, sx, sy)` | `UICornerstone_CreateCodeEditor(inst, x, y, w, h, sx, sy)` | `ui->CreateCodeEditor(x, y, w, h, sx, sy)` | `type:"code-editor"` |
| 类型 | `ControlType::CodeEditor` / `control-type` | `UICornerstone_GetControlType` → `"code-editor"` | `Control::GetType()` | `kControlTypeCodeEditor` |
| 文本/只读 | `setText` / `setReadOnly` / `insertText` / `deleteSelectedText` / `paste` / `setTabIndent` / `setTabWidth` | 通用 `SetString("text")` / `SetBool("read-only","tab-indent")` / `SetInt("tab-width")` | `SetString` / `SetBool` / `SetInt` | `text` / `read-only` / `tab-indent` / `tab-width` |
| 程序化选区/光标 | 运行时继承 `setSelection`/`selectAll`/`clearSelection`/`hasSelection`/`getSelectedText`/`getCursorPosition`（CR20261225001：快速路径，不触发整篇文本测量） | `UICornerstone_EditBoxSetSelection`/`EditBoxSelectAll`/`EditBoxClearSelection`/`EditBoxHasSelection`/`EditBoxGetCursorPosition` | `ui->EditBoxSetSelection`/`EditBoxSelectAll`/`EditBoxClearSelection`/`EditBoxHasSelection`/`EditBoxGetCursorPosition`（`getSelectedText` 仅 C++） | 运行时继承（无新键；不自动滚动） |
| 行号 gutter | `setShowLineNumbers` / `setGutterWidth` / `setGutterMinWidth` / `setGutterPadding` / `setGutterBorderWidth` / `setGutterBackground` / `setGutterTextColor` / `setGutterBorderColor` | 通用 `SetBool`/`SetFloat`/`SetColor` | 同名 `Control::Set*` | `show-line-numbers`/`gutter-*` |
| 当前行/选区 | `setCurrentLineHighlight` / `setCurrentLineBackground` / `setSelectionBackground` | 通用 `SetBool`/`SetColor` | 同名 `Control::Set*` | `current-line-highlight`/`current-line-background`/`selection-background` |
| 样式定义 | `loadStyleDefs(json)` | `UICornerstone_CodeEditorLoadStyleDefs(inst, ctl, json)` | `ui->CodeEditorLoadStyleDefs(ctl, json)` | 运行时 API（不进 schema/part JSON） |
| 样式 span | `setStyleSpans(spans, count)` | `UICornerstone_CodeEditorSetStyleSpans(inst, ctl, spans, count)`（`UICodeEditorStyleSpan`） | `ui->CodeEditorSetStyleSpans(ctl, vector<CodeEditorStyleSpan>)` | 运行时 API |
| 性能/测试钩子 | `getPerfCountersForTest` / `resetPerfCountersForTest` / `setBackendTextCacheEnabledForTest` | 无（仅 C++ 测试） | 无 | — |
| 主题 | 类别 `code-editor`（默认等宽/16，颜色/数值/布尔键经通用属性通道） | — | — | CSS 类型选择器 `code-editor` |
| 测试 | `test_cr_code_editor`（3 后端 Debug/Release 161/161）；`test_cr_code_editor_large_selection`（3 后端 Debug/Release 74/74；Release≤100ms/Debug≤500ms） | 正负例/旧 DLL 缺符号探针 | `test_release_binding_probe`（Debug/Release 93/93；含选区封装成功路径与 CR20261227001 Binding 层中文等宽显示列 Tab） | validator 正/负例 |

## 19. TextArea

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setText | text | text | SetString | SetString | ✅ |  |
| insertTextAtCursor | — | — | — | — | ⚠️命令式 | 属性 |
| setScrollX/Y | — | scroll-x/scroll-y | SetInt | SetInt | ✅ |  |
| scrollToBottom | — | — | — | — | ⚠️命令式 | 属性 |
| setWordWrap | word-wrap | word-wrap | SetBool | SetBool | ✅ |  |
| setLineHeight | line-height | line-height | SetInt | SetInt | ✅ |  |
| ~~setScrollBarThickness~~（CR20261230002 移除） | — | —（旧 `scrollbar-thickness` 已删；改用内嵌 `scroll-bar.thickness` / GetPtr `scroll-bar` `SetFloat("thickness")`） | GetPtr + SetFloat | GetPtr + SetFloat | ✅ | 内嵌/GetPtr |
| setOnTextChanged | onTextChanged | text-changed | SetCallback | SetCallback | ✅ |  |
| setTabIndent/setTabWidth（继承 TextArea 语义） | tab-indent/tab-width | tab-indent/tab-width | SetBool/SetInt | SetBool/SetInt | ✅ | 属性（CR20261226002；主题显式优先，非法值拒绝；Tab 缩进列宽按等宽显示列 CR20261227001） |
| undo/redo/历史快照（继承 EditBox 统一历史） | — | — | EditBoxCanUndo/CanRedo/Undo/Redo/ClearUndoHistory/SaveHistoryState/RestoreHistoryState/DestroyHistoryState；GetFocusedEditInfo | 同 EditBox | 🔧专用CABI+Bind | CR20261226001（继承） |

## 20. TreeView

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setItems | items(id/label/expanded/children/…) | — | — | — | ✅JSON静态 | CABI/Binding |
| addRootItem/addChild | — | — | TreeViewAddNode(parentId空=根) | TreeViewAddNode | 🔧 |  |
| removeNode | — | — | TreeViewRemoveNode | TreeViewRemoveNode | 🔧 |  |
| setNodeLabel | — | — | TreeViewSetNodeLabel | TreeViewSetNodeLabel | 🔧 |  |
| setNodeUserData | — | — | TreeViewSetNodeUserData | TreeViewSetNodeUserData | 🔧 |  |
| clearItems | — | — | TreeViewClearItems | TreeViewClearItems | 🔧 |  |
| selectNode/getSelectedId | — | selected-id/selected-user-data | SetString("selected-id")读取TreeViewGetSelectedId | 同 | ✅属性+专用CABI并存 | 应该只需要有属性就够了 |
| clearSelection | — | — | TreeViewClearSelection | TreeViewClearSelection | 🔧 |  |
| expandNode/collapseNode | — | — | TreeViewExpandNode/TreeViewCollapseNode | 同 | 🔧按id |  |
| expandAll/collapseAll | — | expand-all/collapse-all | TreeViewExpandAll/CollapseAll(亦SetBool) | 同 | 🔧 |  |
| setIndentWidth/RowHeight/LineSpacing/ArrowGap | indentWidth/rowHeight/… | indent-width/row-height/line-spacing/arrow-gap | SetFloat | SetFloat | ✅ |  |
| setCycleNavigation/DefaultExpand | cycle-navigation / default-expand | cycle-navigation/default-expand | SetBool | SetBool | ✅ |  |
| setLabelWrap/MaxLines | label-wrap / label-wrap-max-lines | label-wrap / label-wrap-max-lines | SetBool / SetInt | 同 | ✅ | 属性（CR20261127005） |
| setLabelWrapPadY/LineGap | label-wrap-pad-y / label-wrap-line-gap | 同 | SetFloat | 同 | ✅ | 属性（CR20261128002） |
| 5个颜色 | bg/border/hover/selected/text | background/border/hover/selected/text | SetColor | SetColor | ✅ |  |
| setFont/Size | font/size | font/font-size | SetEnum/SetInt | 同 | ✅ |  |
| item级5配置 | leadingGap/font/size/leadingControl | item-leading-gap/…/item-id定位 | SetString("item-id")+Set* | 同 | ✅ |  |
| setOnSelect(Data) | onSelect | select | SetCallback | SetCallback | ✅ |  |
| setOnExpand/Collapse | onExpand/onCollapse | expand/collapse | SetCallback | SetCallback | ✅ |  |
| setOnClearNode | — | node-removed | SetCallback | SetCallback | ✅ |  |
| findNodeById/… | — | — | — | — | ⛔查询 | 暂不需要 |
| getScrollBar/getHScrollBar | — | scroll-bar/h-scroll-bar | GetPtr("scroll-bar"…) | GetPtr("scroll-bar"…) | ✅ | 属性 |

## 21. WinFrame

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setTitle | title | title | SetString | SetString | ✅ |  |
| 4个颜色 | bg/border/titleBar.bg/titleText | win-frame-bg/win-frame-border/title-bar-bg/title-text | SetColor | SetColor | ✅ |  |
| setEdgeMargin | edge-margin | edge-margin | SetFloat | SetFloat | ✅ |  |
| setResizable | resizable | resizable | SetBool | SetBool | ✅ |  |
| addToClient | children | — | AddChildControl | — | 🔧 | Binding似乎已经有了通用的AddChild |
| show/hide | visible | visible | SetBool | SetBool | ✅ |  |
| 关闭按钮→onClose | onClose | click | SetCallback | SetCallback | ✅ |  |
| getTitleBar/getTitleLabel/getCloseButton/getClientPanel | — | title-bar/title-label/close-button/client-panel | GetPtr("title-bar"…) | GetPtr("title-bar"…) | ✅ | 属性 |
| 内嵌 title-label/close-button 配置 | title-label/close-button | — | GetPtr | GetPtr | ✅ | CR20261203005（JSON 声明式回放；无新增 ABI） |
| Dialog/ConfirmPopup 按钮 part | confirm-button/cancel-button | — | GetPtr | GetPtr | ✅ | CR20261211002（text/rect/visible/colors/font/font-size/border-visible；JSON 回放） |
| 组件实例 parts | components[].parts / instance.parts | — | FindControl(fullId) | FindControl(fullId) | ✅ | CR20261211003（直接子控件 + include/exclude；实例根回放） |

## 22. ContextMenu(右键菜单)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| show/close | — | — | ContextMenuShow/Close | ContextMenuShow/ContextMenuClose | 🔧专用 |  |
| addItem/addSeparator | contextMenu.items[] | — | ContextMenuAddItem/AddSeparator | ContextMenuAddItem/ContextMenuAddSeparator | 🔧专用 |  |
| setContextMenu（控件绑定） | contextMenu（控件级键） | context-menu | SetPtr("context-menu") | SetPtr | ✅ |  |
| getMenuPanel | — | — | — | — | ⛔内部 |  |

## 23. ListView(含单列 ListBox 模式)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setMode/setMultiSelect/setSelectedRow/setCycleNavigation | mode/multiSelect/selectedIndex/cycleNavigation | mode/multi-select/selected-index/cycle-navigation | SetEnum/SetBool/SetInt | 同 | ✅ |  |
| setRowHeight/setHeaderHeight/setMinColumnWidth | row-height / header-height / min-column-width | row-height/header-height/min-column-width | SetFloat | SetFloat | ✅ |  |
| setGridlines/setHorizontalGridlines/setHoverHighlight | gridlines/horizontalGridlines/hover | gridlines/horizontal-gridlines/hover | SetBool | SetBool | ✅ |  |
| setSortColumn/setSortAscending | sort-column / sort-ascending | sort-column/sort-ascending | SetInt/SetBool | 同 | ✅ |  |
| addRow/insertRow/removeRow/setRowCells/setCell | rows/cells | — | ListViewAddRow/InsertRow/RemoveRow/SetRowCells/SetCellText/GetCellText | ListViewAddRow/InsertRow/RemoveRow/SetRowCells/SetCellText/GetCellText | 🔧专用 |  |
| addColumn/insertColumn/removeColumn/setColumnWidth | columns | — | ListViewAddColumn/InsertColumn/RemoveColumn/SetColumnWidth | ListViewAddColumn/InsertColumn/RemoveColumn/SetColumnWidth | 🔧专用 |  |
| setRowLeadingControl/setColumnLeadingControl/setCellLeadingControl | icon/columns.icon/cellControls | — | ListViewSetRowLeadingControl/SetColumnIcon/SetCellLeadingControl | ListViewSetRowLeadingControl/SetColumnIcon/SetCellLeadingControl | 🔧专用 |  |
| setColumnSorter/sortByColumn | —（运行时注入） | — | ListViewSetColumnSorter | ListViewSetColumnSorter | 🔧专用 |  |
| setCellStyle/setColumnHeaderStyle/setColumnValues | —（运行时注入） | — | ListViewSetCellStyle/SetColumnHeaderStyle/SetColumnValues | 同 | 🔧专用 |  |
| setOnSelectionChanged/setOnItemClick/setOnColumnSort | events.on* | — | SetCallback（kEventListSelectionChanged/kEventItemClick/kEventColumnSort，负载 grid） | SetCallback + Event::IsListSelectionChanged/IsItemClick/IsColumnSort/GetGridRow/GetGridCol/GetGridAsc | ✅ |  |

## 24. Shape(形状)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setShape | shape | shape | SetEnum("shape") | SetEnum | ✅ |  |
| setFillColor/setStrokeColor | fill/stroke | fill/stroke | SetColor | SetColor | ✅ |  |
| setLineWidth/setRadius/setRingWidth | lineWidth/radius/ring-width | line-width/radius/ring-width | SetFloat | SetFloat | ✅ |  |
| setPoints | points | — | ShapeSetPoints | — | 🔧 |  |
| mapToDrawPoint/getDrawPoint | — | — | ShapeMapToDrawPoint | — | ⛔查询 |  |
| 多图元 addPrimitive/setPrimitive* | primitives | — | ShapeAddPrimitive/ShapeSetPrimitiveColor/ShapeSetPrimitiveFloat/ShapeSetPrimitivePoints/ShapeClearPrimitives | 同名五实例方法（ShapeAddPrimitive/ShapeSetPrimitive*/ShapeClearPrimitives） | ✅ |  |
| setBackgroundStateColor | colors.background | background | SetStateColor | SetStateColor | ✅ |  |

## 25. StatusBar(VSCode 风格状态栏)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setFontSize/setItemHeight | font-size / item-height | font-size/item-height | SetFloat/GetFloat | SetFloat/GetFloat | ✅ |  |
| addStatusItem/updateStatusItemText/removeStatusItem | items[] | — | StatusBarAddItem/SetItemText/RemoveItem | StatusBarAddItem/StatusBarSetItemText/StatusBarRemoveItem | 🔧专用 |  |
| setStatusItemMenu | items[].menu | — | StatusBarSetItemMenu | StatusBarSetItemMenu | 🔧专用 |  |
| setStatusItemLeadingControl | items[].icon | — | StatusBarSetItemIcon | StatusBarSetItemIcon | 🔧专用 |  |
| setStatusItemOnClick | items[].onClick | — | SetCallback（kEventStatusItemClick，"status-item-click", intVal=段索引） | SetCallback + Event::IsStatusItemClick/GetStatusItemIndex | ✅ |  |
| openPopup/closePopup | — | — | — | — | ⛔内部(点击驱动) |  |

## 26. TabControl(选项卡)

| 内部API | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| setPosition | position | position | SetEnum/GetEnum | SetEnum | ✅ |  |
| setFontSize | font-size | font-size | SetFloat/GetFloat | SetFloat | ✅ |  |
| setCurrentIndex/getCurrentIndex | currentIndex | current-index | SetInt/GetInt | SetInt | ✅ |  |
| addTab/insertTab/removeTab | tabs[] | — | TabAddPage | TabAddPage | 🔧专用 |  |
| setTabText/setTabPage | tabs[].title/page | — | TabSetTitle/TabSetPage | TabSetTitle/TabSetPage | 🔧专用 |  |
| setTabLeadingControl | tabs[].leadingControl / tabs[].icon | — | TabSetTabLeadingControl | TabSetTabLeadingControl | ✅ | CR20261121001/26002；CR20261223001 对称支持 trailing |
| setTabTrailingControl | tabs[].trailingControl | — | TabSetTabTrailingControl | TabSetTabTrailingControl | ✅ | CR20261223001：宿主拥有挂树槽；旧 DLL 缺符号安全 false |
| setTabLeadingInteractive / setTabTrailingInteractive | — | — | TabSetTabLeadingInteractive / TabSetTabTrailingInteractive | 同名封装 | ✅ | CR20261126002 / CR20261223001 |
| page tabRect / TabGetItemRect | —（trailingControl 预留宽度） | — | TabGetItemRect | TabGetItemRect | ✅ | CR20261223001：返回应用滚动偏移后的视觉局部矩形（可超视口）；页签溢出滚动条不新增颜色/schema 键 |
| setOnTabChange | events.onTabChange | — | SetCallback（kEventTabChanged，"tab-changed", intVal=新页索引） | SetCallback + Event::IsTabChanged/GetTabChangedIndex | ✅ |  |

## 27. 实例/视口/布局/引擎级

| 能力 | JSON | 属性 | CABI | Binding | 缺口 | 补 |
|---|---|---|---|---|---|---|
| 实例创建/销毁 | — | — | CreateInstance/DestroyInstance/… | UICornerstone::Create | 🔧 |  |
| 子视口 | viewport | — | CreateViewport/SetViewport/GetViewport | 同 | 🔧 |  |
| 视口背景色 | — | — | SetViewportBackgroundColor | 同 | 🔧 |  |
| 视口缩放 | scale-mode | — | SetViewportScaleMode/GetViewportScaleMode/SetCanvasSize/GetViewportScale/SetViewportAnchor | 同 | 🔧 |  |
| 实例缩放（画布语义） | — | — | SetInstanceScale/GetInstanceScale（v1.1.1，off 分支尊重手动值） | SetInstanceScale/GetInstanceScaleX/Y | ✅ |  |
| 帧循环 | — | — | ProcessEvents/Update/Render/Clear/Present/IsQuitRequested | 同+Run | 🔧 |  |
| 事件注入 | — | — | PushUIEvent | PushEvent/PushMouse*/PushKey/PushTextInput | 🔧 |  |
| 布局加载 | 布局JSON | — | LoadLayout/LoadLayoutFromFile/FindControl | 同 | 🔧 |  |
| 控件 Id 管理 | — | — | SetControlId（编程式控件注册/移除 id，供 FindControl 查询） | SetControlId（实例方法，Control 代理传参） | 🔧 |  |
| 手柄集成 | — | — | SetHandleTarget/HandleHitTest/SetHandleRectFilter/SetHandleMoveVisible | 同名 4 方法 | 🔧 |  |
| 滚轮事件 | — | — | SetCallback("mouse-wheel")（Panel 容器级，Float=scrollY；ScrollBar 滚轮步进） | 同（Event::GetValueChanged 取 scrollY） | 🔧 |  |
| 动作注册 | events.onXxx | — | RegisterAction | RegisterAction | 🔧 |  |
| 控件工厂 | — | — | CreateButton/CreateLabel/…等30个工厂(含CreateListView/CreateStatusBar/CreateTabControl/CreateContextMenu/CreateShape/CreateImageButton/CreateAnimatedButton/CreateImage/CreateActor/CreateAnimation/CreateDialog) | 同（除 CreateActor 外全覆盖；含 CreateStatusBar/CreateContextMenu/CreateTabControl） | 🔧 |  |
| 控件销毁 | — | — | DestroyControl | — | 🔧 | Binding |
| 后端配置 | — | — | SetBackendConfig/SetBackendConfigInt/SetBackendConfigBool/GetBackendConfig/GetBackendConfigInt/GetBackendConfigBool | SetBackendConfig/SetBackendConfigBool/GetBackendConfigBool | 🔧 |  |
| 后端能力查询 | — | — | GetBackendCapabilities | GetBackendCapabilities | 🔧 |  |
| 从插件创建实例 | — | — | CreateInstanceFromPlugin | —(Binding经Config::backend) | 🔧 |  |
| 属性系统通用入口 | — | 全部属性键 | Set*/Get*8类型+SetCallback | Control::Set*/Get*+SetCallback | ✅ |  |
| 控件类型查询 | type | — | GetControlType | — | 🔧 | 属性 |
| 内存资源注册 | resourceProviders | — | 回调查表MemoryProvider | RegisterResource/AdoptResource | 🔧 |  |
| 截图读回 | — | — | CaptureRect/CaptureViewport/CaptureBench/CaptureControl/SavePixelsToFile | — | 🔧 | Binding |
| Debug辅助 | — | — | Debug_GetAliveCount等7个 | DebugGetAliveCount等 | 🔧 |         |

---

# 缺口汇总

- CR20261224001（CodeEditor）：首批能力已按设计 v1.3 实现全部映射（C++/C ABI/Binding/属性/主题/part-types/schema/文档/截图/测试）；无阻塞缺口。撤销/重做已由 CR20261226001 补充映射（统一 EditBox 历史/C ABI/Binding），Tab/Shift+Tab 缩进已由 CR20261226002 补充映射（`tab-indent`/`tab-width` 通用属性通道 + 主题显式优先），列宽口径由 CR20261227001 修订为等宽显示列（无新增 API）；后续（自动缩进/括号匹配/查找替换/背景粗斜体样式）按设计§2.2 非目标后置另立 CR。

| 优先级 | 能力 | 归属 | 建议 |
|---|---|---|---|
| ~~高~~ | ~~焦点体系(focusable/tab-index/focus-ring*/state)~~ | 基类 | ✅已实现(2026-08-21) |
| 高 | ~~setOnValueChanged 未 override setCallbackProperty~~ | ProgressBar | ✅基类无条件接管,已可用(2026-08-21) |
| ~~中~~ | ~~SetFontStyle / setShadowOffset~~ | Label | ✅已实现(2026-08-21) |
| ~~中~~ | ~~setPasswordChar(仅JSON)~~ | EditBox | ✅已实现(2026-08-21) |
| ~~中~~ | ~~label-font-size 缺分发~~ | Slider | ✅已实现(2026-08-21) |
| ~~中~~ | ~~选区/剪贴板/stepValue~~ | EditBox/TextArea/NumericUpDown | ✅已实现专用CABI(2026-08-21) |
| ~~中~~ | ~~open/close~~ | Popup/Dialog | ✅已实现(visible/popup-visible/result,2026-08-21) |
| ~~中~~ | ~~addItem/clearItems(运行期)~~ | ComboBox | ✅已实现专用CABI(2026-08-21) |
| ~~中~~ | ~~prepare/setFrameFilter~~ | LuotiAni | ✅已实现专用CABI(2026-08-21) |
| 剩余 | 查询属性:percent/total-frames/current-frame/selected-label/result/popup-visible | 各控件 | ✅已实现(2026-08-21) |
| 剩余 | 子控件访问器:title-bar/title-label/close-button/client-panel/list-panel/list-scroll-bar/scroll-bar/h-scroll-bar/confirm-button/cancel-button | WinFrame/ComboBox/TreeView/Dialog | ✅已实现(2026-08-21) |
| 剩余 | anchor-x/anchor-y(自由锚点) | Actor | ✅已实现(2026-08-21) |
| 剩余 | margin-left/top/right/bottom 属性键 | 基类 | ✅已实现(2026-08-21) |
| 剩余 | debug-draw 属性 + alpha JSON + onPropertyChanged JSON + MenuPanel font/itemHeightRatio JSON | Label/Actor/Menu | ✅已实现(2026-08-21) |
| 低 | ~~setOnSelectData/setOnClearNode~~ | TreeView | 数据载荷已含,无需新键 |
| 低 | 全配置无键 | HandleControl | 建议豁免 |
| 低 | offset/padding/按钮矩形 | Dialog | 视需求补 |
| 低 | ~~setChild*Props 运行期注入~~ | Panel | JSON已可声明 |
| 低 | setTexture/loadTextureFromSurface 对象注入 | Actor | 建议豁免(纹理句柄无CABI桥接) |
| 低 | ~~enterMenuMode/closeMenuChain~~ | Menu | 用户标注暂不需要 |
| 低 | getId/getControlType 转属性删除CABI | 基类 | 见文末决策说明 |

---

## 近期批次补充（2026-10-09，P0-62~P0-79）

> 说明：本表主体为 2026-09-21 快照；以下为后续批次新增的 JSON 键 / 属性键 / CABI，均已实现并经回归/探针验证。

| 批次 | 内容 | JSON | 属性键 | CABI / Binding | 缺口 |
|---|---|---|---|---|---|
| P0-69 | MenuBar 菜单移除 / TabControl 页移除 | — | — | `MenuBarRemoveMenu(bar,caption)` / `TabRemovePage(tab,index)`（int） | ✅ |
| P0-68 | TextArea `auto-scroll` | `auto-scroll` | `kAutoScroll` | 通用 SetBool/GetBool | ✅ |
| P0-72 | 菜单阴影半径 / 字号直通 / item 级颜色 | `menus[].shadow-radius`；items `text-color`/`background-color`/`hover-background-color` | `shadow-radius` / `font-size`（bar）/ `item-text`（SetStateColor）/ `item-background` / `item-hover-background` | 通用 SetFloat/SetColor/SetStateColor（item-id 定向） | ✅ |
| P0-74 | viewport 背景/画布 id；tree `hover`/`selected`；statusbar `hover`；colors 逐键合并 | `viewport.background`/`viewport.id`；tree `hover`/`selected`；statusbar `hover` | `kTreeHover`/`kTreeSelected`（颜色）/ `kShadowRadius` 等 | 通用通道 | ✅ |
| P0-75 | tree/statusbar items 独立悬停背景 | `hover-background-color` | `kHoverBackgroundColor` | 通用 SetColor（定向/段 API） | ✅ |
| P0-78 | 顶层 `resourceProviders` 挂载 + 文件系统回退 | `resourceProviders`（主实例生效） | — | 引擎 `MemoryResourceProvider::setFilesystemFallback`（非 ABI） | ✅ |
| P0-79 | 动画描述 / 帧 `src` 经 provider | `path`/`animation`/`src` 支持 `provider:` | — | — | ✅ |

---

## 近期批次补充（2026-10-15，P0-80~P0-94）

| 批次 | 内容 | JSON | 属性键 | CABI / Binding | 缺口 |
|---|---|---|---|---|---|
| P0-80/81 | provider 回退继承 / 解析期上下文绑定 | — | — | 引擎内部（`inheritFilesystemFallback`/`adoptContext`） | ✅ |
| P0-82/88 | 菜单悬停/激活状态复位 | — | `hovered-index`（bar 只读）/`active-index`（只读） | 通用 Get | ✅ |
| P0-83 | EditBox/TextArea 只读 | `read-only` | `kReadOnly` | 通用 SetBool/GetBool | ✅ |
| P0-86 | 回调空=解绑 | — | — | SetCallback(cb=nullptr) | ✅ |
| P0-87 | 菜单项 id 入 id 表 | menus items `id` | — | FindControl 可达 | ✅ |
| P0-89 | handler 未注册诊断日志 | — | — | 引擎日志（warn+去重） | ✅ |
| P0-90 | Tab 页签配色 | CR20261223003 | `tab-background`/`tab-hover-background`/`tab-selected-background`/`tab-scrollbar-thumb-color`/`tab-content-background`（原选中指示条色键已硬删） | 通用 SetColor/GetColor | ✅ |
| P0-91 | 页签几何/换序 + SetPage UAF 修复 | — | `hovered-tab`（只读） | `TabGetItemRect`/`TabMovePage` | ✅ |
| P0-92 | tab 配色 JSON 解析 | 同 P0-90 5 键 + `selected-text`/`page-background` | — | — | ✅ |
| P0-93/94 | 通用拖拽框架 + 内置换序 | `draggable`/`droppable`/`reorderable`/`drag-threshold`/`drag-visual` | 同左 + `drag-accept`/`drag-active`/主题三色 | 事件 `drag-start`/`drag-over`/`drop`/`drag-end`/`reordered`/`tab-reordered`；`TreeViewMoveNode`/`ListViewMoveRow` | ✅（Phase 3 设计器侧） |
| P0-96/97 | reorderable 自含（门控/自目标/索引补偿）+ ghost 字体 provider 口径 | — | — | 无新 ABI（行为修复；自目标同时发 `drop`+`reordered`） | ✅ |
| P0-98/99/100 | 菜单动态化（click 门控/动作实例/RemoveItem/caption 重算）+ 屏幕钳制 + OS 拖放 | — | — | `MenuPanelRemoveItem`；`SetDropFileCallback`（+`UI_EVENT_DROP_FILE`）；click 语义澄清 | ✅ |
| P0-105 | 控件树交互 C ABI：拖拽落点访问器 + ContextMenu 条目句柄 | — | — | `ContextMenuAddItemEx`（返回句柄）；Binding `Event` 拖拽访问器（`GetDrag*`/`GetHint*`/`GetDropped`）；`GetNodeId()` 守卫 | ✅ |
| P0-106 | 颜色状态缺省回退（未设态=动态 normal） | — | — | 无新 ABI（`StateColor` 显式位+解析 getter；移除 Button/CheckBox/Label 构造缺省） | ✅ 已放行，已实施 |
| P0-107 | TreeView 行命中（右键操作光标行） | — | — | `TreeViewGetNodeAt`（CABI+Binding；内容区扣除滚动条；snprintf 语义） | ✅ |
| P0-108 | Binding 长文本（GetString 长度查询） | — | — | `UICornerstone_GetString(inst, ctl, prop, out, cap, outLen)`（6 参；out=NULL 查长度；破坏性 ABI，需同批重编） | ✅（Binding 512B 快路径+精确分配） |
| P0-109 | 组件模板占位符类型化 | `{{name}}`（整串继承 number/bool；混合串单遍不递归） | — | — | ✅（声明式解析） |
| P0-110 | ColorPicker 表达式模式 | `allow-expression` / `color-expression` / `events.onExpressionChanged` | `kAllowExpression` / `kColorExpression` / `kEventExpressionChanged` | 通用 Set/Get + SetCallback | 通用 + `Event::IsExpressionChanged`/`GetExpression` | ✅ |
| P0-111 | ListView 单元格就地编辑 | `cell-editing` / `editable-columns` / `read-only-columns` / `read-only-row-ids` / `events.onCellEdit*` | `kCellEditing` 等 | `ListViewBeginEditCell/CommitEdit/CancelEdit/IsEditing/GetEditingCell` + SetCallback | `ui->ListView*` + `Event::IsCellEdit*`/`GetEdit*` | ✅ |
| P0-112 | TreeView 节点标签就地编辑 | `label-editing` / `read-only-ids` / `events.onNodeEdit*` | `kLabelEditing` / `kReadOnlyIds` | `TreeViewBeginEditNode/CommitEdit/CancelEdit/IsEditing/GetEditingId` | `ui->TreeView*` + `Event::IsNodeEdit*`/`GetEdit*` | ✅ |
| P0-113 | ListView 设计态列宽手势 | — | `kEventColumnResize*` | `ListViewHitTestColumnDivider/Begin/Update/End/CancelColumnResize` | `ui->ListView*` + `Event::IsColumnResize*`/`GetResize*` | ✅ |
| P0-113+ | 列宽可发现性（合并 CR005） | — | — | `ListViewSetColumnResizeCursor`（8px/最后一列/EW 光标） | `ui->ListViewSetColumnResizeCursor` | ✅ |
| P0-114 | ListView 通用单元格控件 | —（本期不新增 JSON） | — | `ListViewSetCellControl/ClearCellControl/GetCellControl`（FILL/LEADING） | 同 + borrowed handle | ✅ |

---

## 待决策:getId / getControlType 转属性

- **getControlType**:已补 `control-type` 只读字符串属性(getter),与 `GetControlType` CABI 并存(映射表已标 ✅)。删除 CABI 会破坏现有 DLL 用户,建议保留。
- **getId**:`UICornerstone_GetControlId` 是**实例级反查**(`instance->controlsById` 按对象找字符串 id),控件自身只有 `setId(int)`(整数序号,非 JSON id)。转属性需在控件上存字符串 id 并与 LayoutParser 的 JSON "id" 打通,改动大、易冲突。**建议保留 GetControlId CABI,**"补"列改为"暂不需要"。
| CR20261102001 | CSS-like 主题 | `theme.styles/variables/variants/classes/theme-role` / `corner-radius` / `box-shadow` | `kClasses` 等 | `ApplyTheme/SetThemeVariant/GetThemeVariant/ClearThemeOverrides` | `ui->ApplyTheme/...` | ✅ |
| CR20261102002 | 通用内容内边距 | `content-padding`（number/string/object；CSS `padding` 映射） | `kContentPadding` | `SetContentPadding/GetContentPadding` | `Control::SetContentPadding` | ✅（Dialog 旧 `padding` 独立） |
| CR20261102003 | 响应式主题 | `theme.media/containerQueries` | `kJsonMedia/kJsonContainerQueries` | `RefreshResponsiveTheme/GetActiveMedia` | `ui->RefreshResponsiveTheme/GetActiveMedia` | ✅ |
| CR20261105003 | 窗口可见性 | — | — | `UIWindowFlags::Hidden` / `SetWindowVisible` / `GetWindowVisible` | `SetWindowVisible` / `IsWindowVisible` / `UIWindowFlags::Hidden` | ✅ |
| CR20261105004 | 窗口外观 | — | — | `UIWindowFlags::Borderless` / `SetWindowAlwaysOnTop` / `GetWindowAlwaysOnTop` / `SetWindowForeground` | `UIWindowFlags::Borderless` / `SetWindowAlwaysOnTop` / `IsWindowAlwaysOnTop` / `SetWindowForeground` | ✅（SFML 置顶不支持） |
| CR20261108001 | 窗口无阴影（创建期） | — | — | `UIWindowFlags::NoShadow`（应用层位） | `UIWindowFlags::NoShadow` | ✅（仅 SDL3 Windows best-effort） |
| CR20261109001 | 窗口 Utility（创建期） | — | — | `UIWindowFlags::Utility` / `UICORN_WINDOW_FLAG_UTILITY` | `UIWindowFlags::Utility` | ✅（SDL3；SFML/raylib 忽略） |
| CR20261109002 | StatusBar item 点击 action | `items[].events.onClick` / `items[].onClick` | — | — | — | ✅（无新增 API） |
| CR20261109003 | ContextMenu 声明式 items | `items[]` / `items[].events.onClick` | — | — | — | ✅（独立 context-menu；V1 不支持嵌套） |
| CR20261110001 | EditBox offset 刷新 | — | — | — | — | ✅（内部修复） |
| CR20261112001 | 通用 box-shadow 柔光 + Label 字形柔光 | `box-shadow`（blur 0~64/spread>=0）/ `shadow.blur` / `text-shadow-blur` / 菜单 `shadow-color` / `shadow-spread` | `kBoxShadow*` / `kTextShadowBlur` / `kShadowColor` / `kShadowSpread` | 通用 Set/Get（无新增函数） | 通用 `Set*/Get*` | ✅（预烘焙 + 9-slice + 32MB 共享 LRU；MenuItem/HandleControl 不支持；Shape V1 bbox） |
| CR20261110002 | 无控件 sender 的 action | — | — | — | — | ✅（Binding 允许 invalid Control） |
| CR20261110003 | 全控件右键 context-menu | `context-menu` / `SetPtr("context-menu")` | — | — | — | ✅（派发层统一；子先父兜底） |
| CR20261110004 | 纯显示控件右键菜单 | `context-menu` / `SetPtr("context-menu")` | — | — | — | ✅（LuotiAni/Actor；HandleControl 不支持） |
| CR20261111001 | Splitter 光标 owner | — | — | — | — | ✅（内部修复） |
| CR20261112002 | ContextMenu 外框随内容同步 | `context-menu.rect`（选填） | — | `ContextMenuSyncSize` / `ContextMenuGetMenuPanelRect` | `ContextMenuSyncSize` / `ContextMenuGetMenuPanelRect` | ✅（自动同步 + 显式兜底；空菜单保持 rect） |
| CR20261113001 | ContextMenu 显式位置不被 Centered 重置 | `context-menu.rect`（复用） | — | 复用 `SetRect` / `GetRect` / `SetBool("visible")`；`SetEnum("centered")` 对 ContextMenu 不生效 | 复用 `Control::SetRect` / `GetRect` | ✅（无新增 API；C++ `Popup` vtable 变化需同批重编译） |
| CR20261116002 | box-shadow 声明式状态 + 主题 :hover | `box-shadow.hover/.pressed/.disabled`（及各状态内五字段） | — | 复用 `SetColor/SetFloat/GetColor/GetFloat` 状态键（15 个） | 复用 `Set*/Get*` | ✅（无新增 C ABI/Binding；`ControlImpl` 类布局变化需同批重编译） |
| CR20261117001 | Shape 图元绘制裁剪 | `shape.clip`（默认 true） | `kClipShape` | 复用 `SetBool/GetBool` | 复用 `SetBool/GetBool` | ✅（无新增 C ABI/Binding；Shape 类布局/vtable 变化需同批重编译） |
| CR20261116001 | 内嵌控件 Schema 指引与递归属性行 | `button/check-box.caption-label`（内嵌 Label） | — | — | — | ✅（schema 注解 + parser/持久化；无新增 C ABI/Binding；CheckBox 类布局/vtable 变化需同批重编译） |
| CR20261117002 | TreeView 行内编辑器控件 | `tree-view.label-width` | `kLabelWidth` / `kItemEditor*` / `kItemRowHeight` | `TreeViewSetNodeEditorControl/Layout/Align` / `SetNodeRowHeight` / `SetLabelWidth` / `GetNodeRect` | 同名封装 | ✅（新增 6 个 C ABI + Binding；TreeNode/TreeView 布局变化需同批重编译） |
| CR20261121001 | 声明式槽控件标准加载器 | `tree-view.items[].editorControl/editorWidth/editorGap/editorAlign/rowHeight`；`list-view.rows/columns[].leadingControl`、`rows[].cellControls[].layout`；`tab-control.tabs[].leadingControl`；`status-bar.items[].leadingControl`；`context-menu.items[].leadingControl/leadingGap`；根级 `max-nest-depth` | — | 复用既有 setter/C ABI（无新增；`cellControls.layout=fill` 复用 `setCellControl`） | 复用既有 | ✅（无新增公开 C ABI/Binding；Tab/Status/Menu/ContextMenu 声明式槽挂树交互） |
| CR20261127001 | ComboBox 通用 font-size 属性 | `combo-box.font-size`（复用） | `kFontSize`（EditBox Float 别名） | 复用 `SetInt/GetInt/SetFloat/GetFloat` | 复用 | ✅（无新增 C ABI/Binding；ComboBox/int/float/bool/string 回退 EditBox；EditBox 虚表变化需同批重编译） |
| CR20261127002 | Popup/Dialog 空白区事件吸收 | — | — | `IsPointInVisiblePopup`（Popup 族，递归子视口） | `IsPointInVisiblePopup` | ✅（新增 1 C ABI + Binding；Popup/Finger 事件语义变化；无 schema） |
| CR20261126001 | MenuItem 运行期 leadingControl | `context-menu.items[].leadingControl/leadingGap`（复用） | `item-leading-control` / `item-leading-gap` | `MenuItemSetLeadingControl` / `MenuItemSetLeadingGap` | 同名封装 | ✅（新增 2 C ABI + Binding；`UIContext::ownsControl` 与 MenuItem 属性/LeadingControlSlot 变化需同批重编译） |
| CR20261127004 | 实例级截断文本 Tooltip | —（实例配置，非布局属性） | — | `Set/GetTooltipEnabled`、`Set/GetTooltipDelay`、`Set/GetTooltipMaxWidth`、`DismissTooltip` | 同名封装 | ✅（新增 6 C ABI + Binding；默认开启属于行为变化；无 schema/PropertyNames） |
| CR20261127005 | TreeView 节点标签可选换行 | `tree-view.label-wrap` / `label-wrap-max-lines` | `kLabelWrap` / `kLabelWrapMaxLines` | 复用 `SetBool/GetBool`、`SetInt/GetInt` | 复用 | ✅（无新增专用 ABI；TreeView 布局语义/缓存变化需同批重编译） |
| CR20261127006 | Splitter 手柄模式拖动加速 | — | — | — | — | ✅（内部修复；无 API/schema 变化） |
| CR20261128001 | Release binding PropertyNames 头同步 | — | — | — | — | ✅（交付/检查脚本修复；无运行时 API） |
| CR20261128002 | TreeView label-wrap 间距可调 | `tree-view.label-wrap-pad-y` / `label-wrap-line-gap` | `kLabelWrapPadY` / `kLabelWrapLineGap` | 复用 `SetFloat/GetFloat` | 复用 | ✅（无新增专用 ABI；默认 3/3，范围 0..128） |
| CR20261211005 | 标准加载 `context-menu-id` 目标绑定（13 G4） | `context-menu-id`（控件 JSON 共用键，JSON-only） | —（非运行时属性键） | 复用 `SetPtr("context-menu")`（兼容路径） | 复用 `SetPtr` | ✅（无新增 C ABI/Binding；schema common + PropertyNames JSON 键；`ControlImpl` 布局变化需同批重编译） |

## CR20261129001~29003 补充（2026-11-29）

| 内容 | 通道 | 缺口 |
|---|---|---|
| Tooltip 子视口合成（根帧号门控 + RenderOverlays 补画） | 引擎内部（`Present`/`RenderOverlays` 契约） | 已实施 |
| Tooltip 主题 padding（number / "v h" / "t r b l" / 对象） | 主题 `.tooltip { padding }` | 已实施 |
| 控件级显式提示 | 通用属性 `tooltip`（JSON/SetString/GetString） | 已实施 |
| 显示前 Provider | `UICornerstone_SetTooltipProvider` + Binding `SetTooltipProvider`（TooltipContext/TooltipResult） | 已实施 |

## CR20261126002~30004 补充（2026-12-01）

| 内容 | 通道 | 缺口 |
|---|---|---|
| Tab/Status 槽运行期交互标志 | `UICornerstone_TabSetTabLeadingInteractive` / `UICornerstone_StatusBarSetItemLeadingInteractive` + Binding 同名方法 | 已实施 |
| DestroyControl 子树 id 清理 / GetControlId 无断言 | C ABI 行为修正（无新符号） | 已实施 |
| ColorPicker `color` 读回 | 通用 `GetColor/GetString/SetColor/SetString` | 已实施 |
| 复合控件 caption 阴影柔光 | 通用 `shadow`/`shadow-offset-x/y`/`text-shadow-blur`（宿主持久化） | 已实施 |

## CR20261215003 补充（2026-12-16）

| 内容 | 通道 | 缺口 |
|---|---|---|
| EditBox / TextArea / ComboBox / NumericUpDown（含叶 part）placeholder 着色 | 复用 `colors.text.normal`（不新增 JSON / PropertyNames / C ABI / Binding 键） | 已实施（无 API 缺口） |
| TextArea 多行 placeholder 绘制 | 复用声明式 `placeholder` 字符串（`\n` 分行、`\r\n` 去 `\r`；首版不 word-wrap） | 已实施 |


## CR20261216001 补充（2026-12-16）

| 内容 | 通道 | 缺口 |
|---|---|---|
| 组件实例整体缩放（D/R 双矩形模型、嵌套相乘、模板根自有 t） | JSON 组件展开内部（无新增字段/schema/PropertyNames） | 已实施（首版仅 `panel` 模板根；非 Panel 旧行为回退 + validator ERROR） |
| 运行期控件本地缩放 | `UICornerstone_SetControlScale/GetControlScale` + Binding `Control::SetScale/SetScaleX/SetScaleY/GetScaleX/GetScaleY` | 已实施（两轴原子校验；Get 返回本地 t；DynamicApi 旧 DLL 缺符号安全） |
| 通用圆角/边框/阴影缩放口径 | 复用 `corner-radius` / `border-visible` / `box-shadow`（逻辑值） | 已实施（ShadowRenderer 内部统一 `min(sx,sy)`；默认 scale=1 视觉不变） |

## CR20261223001/23002 补充（2026-12-23）

| 内容 | 通道 | 缺口 |
|---|---|---|
| TabControl 尾部槽 `trailingControl` | JSON `tabs[].trailingControl`（`kJsonTrailingControl`）+ C ABI/Binding `UICornerstone_TabSetTabTrailingControl` / `TabSetTabTrailingControl`、`...TrailingInteractive` | 已实施（`TabPage` 新增 trailingControl/trailingInteractive 布局成员需同批重编译；旧 DLL 缺符号 Binding 返回 false；schema/validator 同步） |
| TabControl 页签溢出滚动 | TabControl 内部自绘 5px 逻辑滚动条 + 统一逻辑 `m_tabScroll`；不新增颜色/属性键/滚动位置 API；`TabGetItemRect` 返回视觉局部矩形 | 已实施（Top/Bottom 水平、Left/Right 垂直；滑块拖动/轨道翻页/滚轮 48px/ensure-visible/裁剪/Tooltip 候选求交；无溢出零差异） |
| 焦点环按输入来源显示 | 默认 `focus-ring-always-visible=false`（复用 `show-focus-ring`/`focus-ring-color`/`focus-ring-style`）；`FocusManager::focusControl(ctl)` 默认 false + 新增 `focusControl(ctl, byKeyboard)` 重载；事件级 `MouseDown/FingerDown` 隐藏环、键盘白名单 KeyDown 显示环；`FocusManager::EventDispatchScope`/静态通知；`Control::setFocusByKeyboard` 内部虚接口 | 已实施（无新 C ABI/Binding/PropertyNames/schema；`Control`/`ControlImpl` vtable 与默认值变化需同批重编译；旧 DLL 保持旧行为/旧默认，版本锁步；不新增 Button/CheckBox/ComboBox 指针聚焦；FocusLost 生命周期保持） |

## CR20261228001 补充（2026-12-28）

| 内容 | 通道 | 缺口 |
|---|---|---|
| 实例级组件包加载/校验/默认绑定 | C ABI `UICornerstone_LoadComponentPackage` / `LoadComponentPackageFromFile` + 结果句柄（`UIComponentResultHandle`、`UIComponentBindingInfo`、`UIComponentDiagnostic`、`UIComponentResultCode`）；Binding `UICornerstone::LoadComponentPackage[FromFile]` + `ComponentOperationResult` | 已实施（4 操作 + 8 只读访问器 + 1 `FreeComponentResult` = 13 导出符号；DynamicApi 缺符号安全；结果/诊断所有权在 Free 前有效） |
| 可选稀疏组件映射表原子增量绑定 | C ABI `UICornerstone_BindComponentMap` / `BindComponentMapFromFile`；Binding `BindComponentMap[FromFile]` | 已实施（trim 后包组判重、稀疏映射、默认绑定保留、冲突原子失败、幂等 no-op） |
| 标准包严格校验/共享校验/Unicode 名称/内容指纹 | 核心 `ComponentValidation`（tools 共享叶 part/占位符校验；descriptor 严格字段表/不接受 `rect`）、`UnicodeNameTable`、`SHA-256` 规范化 `components` | 已实施（旧 `LayoutParser` 内嵌宽松行为与 tools 既有 79 项校验集保持；`LEGACY` 规则不变；不新增 PropertyNames/schema 键） |
| 解析器集成/隔离/生命周期 | `LayoutParser` 作用域注入（包源名规范身份/可见别名/布局内嵌 parts schema 规范匹配）、每 `UIContext` 包/绑定表、`CreateViewport` 独立、UI 线程约束、上限表 | 已实施（6 处解析判断替换 + `parseComponents` 接入；无卸载/热更新；子视口需分别加载） |

## CR20261229001 / CR20261229002 补充（2026-12-29）

| 内容 | 通道 | 缺口 |
|---|---|---|
| Binding 句柄缓存失效复用修复/回调槽生命周期/回调内自毁边界 | Binding 内部行为修正（`(UIInstance, handle)` 复合键、`BindingCallbackSlot` 活跃计数延迟回收、`MakeControlWithInstance` alive/`DebugValidateHandle`）；核心最小修复 `dispatchToChild` 目标保活/附着校验、`ControlImpl::clearAllCallbacks()` + `DestroyControl` 清 `m_cCallbacks` | 已实施（无新公共 C ABI/Binding 签名/PropertyNames；`binding/include/Control.h` 布局不变） |
| ListView 表头/数据分层裁剪、`header-height=0` 无内置表头 | 行为修正（无新 C ABI/Binding/属性键；`header-height` 仍 Float 有限非负、0 合法；`ListViewHitTestColumnDivider` 0 高度返回 -1，程序化列宽 API 保持）；schema 补 `header-height` 说明 | 已实施（手册/截图/schema/release 同步；无 PropertyNames 新增） |

## 26. CR20261230001~31001 索引补充

| CR | 变更 | ABI/Binding/PropertyNames |
|---|---|---|
| CR20261230001 | NumericUpDown 7 个箭头/箭头区/分隔线显式颜色（默认常量），严格颜色解析，`captureExplicitFromJson` 7 键字符串/对象 | 新增 `kArrowBg`/`kArrowBgHover`/`kArrowBgPressed`/`kArrowSeparator`（+4，通用 Set/GetColor 可用；无新函数） |
| CR20261230002 | 五宿主内嵌受管滚动条（`part-scroll-bar` `thickness`+4 色；GetPtr `scroll-bar`/`h-scroll-bar`/`list-scroll-bar`；theme class D6；`h-scroll-bar` 无 thickness；移除宿主/独立条 `scrollbar-thickness`） | 删除 `kScrollbarThickness`/`kJsonScrollBarThickness`（-2）；批次最终 805；strict 拒绝旧键并提示迁移 |
| CR20261230003 | ColorPicker 弹窗自动主题化/缓存戳/内部显式 `popup-bg` 覆盖（字符串/对象）；Slider 深色 track 兜底；内部控件仅主题（无内嵌部件） | 无新 PropertyNames/ABI/Binding/schema 键 |
| CR20261230004 | MenuPanel 递归属性/挂接继承/菜单感知主题遍历；MenuItem 次要色派生；ContextMenu 主题缓存戳 + chrome 强制抑制 | 无新键/ABI/Binding |
| CR20261231001 | TextArea/CodeEditor 圆角内缩滚动条 rect、极端隐藏、惰性同步；与 CR30002 D4 合并 | 无新键/ABI/Binding |
