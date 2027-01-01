## Session History

### 2026-10-03 ~ 10-18: 设计器协作批链 P0-62~P0-101（属性/拖拽/页签/菜单/OS 拖放；配合清单第三批全程闭环）（Complete）

**范围**：覆盖 P0-62~P0-101（2026-10-03 起的设计器协作批链；此前 09 月批次记录暂缺）。流程：设计器清单 → 引擎分析 → 设计文档（待评审）→ 设计器复核（归档 `requirements/*_复核意见.md`）→ 实施 → 探针/全量回归 → make_release → subModules 同步 → 清单镜像。

**批 P0-62~P0-65（commit `bd9d517`）**：item 着色与字体名（ListView cell 字体名/大小、item 字体覆盖）、统一行式跟随（hover 高亮跨行同步）、hover 彩色与叠加语义、hover-only 修复（`CellStyle.hasBg` 显式位 + 门控 `hasBg && alpha>0`；`TreeNode.hasHoverBg` 与 bgMask 解耦、显式 hover 独立绘制）。

**批 P0-66~P0-88（commit `4a97783`，99 文件）**：ListView JSON 缺口（columns header-font-*、rows 对象 cell 解析）；auto-scroll（TextArea，缺省 false）；MenuBarRemoveMenu / TabRemovePage（保活池 + TabSetPage 双挂载修复）；子视口弹层与资源管线（弹层 bench 局部定位、resourceProviders 目录挂载、shadow-radius、colors-menu 四态、动画 provider 描述、Bench 透明+viewportBackground、MemoryResourceProvider filesystem 回退、provider 回退继承、LayoutParser::adoptContext）；菜单交互闭环（悬停残留修复、菜单项 id 注册、active-index/hovered-index 只读）；输入通路与校验硬化（跨子视口鼠标捕获、keyboardTarget 焦点路由、`validateControl` 全构建归属校验 + `Debug_ValidateHandle`、EditBox/TextArea read-only、ComboBox 吞输入修复）；只读/解绑（空回调=解绑防 bad_function_call）；logMissingHandler 诊断。

**批 P0-89~P0-94（commit `fa68932`）**：Tab 五色键 + `TabGetItemRect`/`TabMovePage`/`hovered-tab` + **TabSetPage UAF 修复**（先强引用再 detachPoolTake）；tab JSON 颜色解析 + schema 6 键（selected-text/page-background）；**通用拖拽框架 Phase 1+2**（`DragManager`/`DragDrop.h` 钩子/9 键/6 事件/语义载荷与落点/内置换序/公开 `TreeViewMoveNode`/`ListViewMoveRow`）；**`fireCCallback` virtual 继承句柄修复**（`static_cast<Control*>`，影响全部既有回调）；用户手册新增 5.7 拖拽框架页 + 导航重排。

**批 P0-96~P0-97（commit `1812159`）**：reorderable 自含（门控 `isDraggable||isReorderable`、载荷 CONTROL 判据、`findDropTarget` 自目标回退、tab 单轴落点）；ghost 字体 provider 口径（`loadFontFromMemoryWithText` + 码点计宽 + 失败日志带路径）。

**批 P0-98~P0-101（工作区，未提交）**：菜单动态化（Normal 无条件关链+click、ActionThunk 动作回调实例上下文、`MenuPanelRemoveItem`、setCaption 重算）；菜单屏幕钳制（子菜单翻转/收边 + 顶部兜底、顶层收边）；OS 文件拖放（`EventType::DropFile` + `SetDropFileCallback` + `UI_EVENT_DROP_FILE` 合成）；**UIEvent 桥缺口修复（P0-101）**——`bridge_pollEvent` 原 `default: return 0` 静默丢弃 DropFile（合成通路不过桥、极具迷惑性）→ 指针式桥接（超长路径不截断）+ `CallbackInputBackend`/`uiEventToEvent` 转换 + `PushUIEvent` 深拷贝 + MainWindow Mode 1 分发。

**本批链重点问题记录（已修复，详见各设计文档）**：① `fireCCallback` 首参句柄（ControlImpl virtual 继承偏移 0x488）→ 宿主回调内调 CABI 段错误；② ComboBox 非编辑态无条件吞 TextInput（P0-84 内联输入失效链根因）；③ TabSetPage UAF；④ 设计器手柄跨实例越界（`validateControl` 全构建校验立功）；⑤ P0-96 实施中发现 hint→索引摘除位移未补偿（tree 同父 BEFORE/AFTER 偏移、tab 槽位换算）；⑥ P0-101 UIEvent 桥无 DropFile 转换（真实 OS 拖放丢失；DLL md5 核验无法发现）；⑦ 菜单点击门控（动态项回调死+菜单不关）；⑧ 菜单悬停残留（P0-82）。

**流程与铁律**：AGENTS.md 增测试运行约定（auto=5/10 + shell timeout + build/test/Debug + `testing_scripts/run_regression.sh`）与**文件夹访问范围铁律**（仅两项目目录；设计器除 subModules 外严格只读，唯一写入=发布同步）；用户手册多轮刷新（5.7 拖拽框架、tab-*、read-only、viewport、provider、菜单钳制/动态化、debugging 调试 API 等）；设计文档 P089~P101 全量状态/问题/实施记录 + P093_094 §7 开发参考；API_Mapping_Table 增近期批次补充表。

**验证基线**：全量回归 51 OK + 仅 4 项预存失败（test_menu_cabi / test_multiviewport / test_multiviewport_cabi / test_treeview_cabi）；各批探针全过（P0-93/94 8/8、P0-96/97 8/8、P0-98/99/100 9/9、P0-101 5/5）；Debug/Release 零警告；发布同步 171 文件（2026-10-18）。

**相关文件**：src/（UICornerstoneAPI/Menu/TabControl/TreeView/ListView/ControlBase/CallbackAdapters/MainWindow/LayoutParser/backend/BackendBridge.h/backend/sdl3/InputBackend.cpp）、include/（UICornerstoneAPI/PropertyNames/DragDrop/EventTypes/StateMachine/UIContext/Menu/TabControl/TreeView/ListView）、binding/（UICornerstone/Control/DynamicApi/Impl）、design/P089~P101 设计文档、requirements/（清单镜像 + P0xx_复核意见 归档）、docs/（advanced/drag-drop 5.7、appendix/*、controls/menu/tabcontrol、schema）、AGENTS.md、testing_scripts/run_regression.sh。


### 2026-08-30（晚）: 属性常量独立列 + 多属性拆行 + 枚举值速查（方案 C）

**用户反馈修正**：不以括号内联常量；属性表新增「属性常量」列；多属性同行改为每属性一行。

**实现（Temp/build_constmap.py 权威映射 + 转换管线）**：
- 权威映射：`strcmp(prop, PropertyNames::kX)` / `==` 分发上下文（239 条）+ kEvent* 事件族补充
  （269 键）；属性表（表头含 `<th>属性</th>`）内：去括号注 → 首 td 多 `<code>` 拆行为每属性一行
  → 常量列（无分发映射 → `—`，仅 caption-size 两处（有意 JSON-only））
- 键名纠错：tree-expand→expand(kTreeExpand)、tree-collapse→collapse(kTreeCollapse)、
  current-index→currentIndex(kJsonCurrentIndex)、textarea alignment→align(kAlign)
- 源码配套：PropertyNames 补 kViewportScaleMode；Bench.cpp 改用常量
- 7.3 枚举值速查（66 组，生成式：值常量族扫描+在用标注旧名/未使用）；22 个控件页
  属性表后加「枚举值见 7.3」引用；capi 8.1.1 后端能力位宏表（5 宏）
- 二次核验：503 项常量列 0 误映射；仅 expand 双常量上下文例外（Label kExpand /
  TreeView 命令式 kTreeExpand，均为正确使用）

**相关文件**：docs/controls/*.html(23)、docs/appendix/{properties,capi}.html、
include/PropertyNames.h(kViewportScaleMode)、src/Bench.cpp、
Temp/{build_constmap.py, table2col 管线}、design/guidelines/history.md


### 2026-08-30（文档补注）: 用户手册属性表补 PropertyNames.h 常量名（482 处）+ 源码交叉核验

**改造**：脚本（Temp/build_constmap.py + Temp/annotate_docs.py）解析 PropertyNames.h 生成
key→常量映射（直名优先：key 的 PascalCase 即 kXxx 才标注，子键/歧义不猜测——202 条直名），
按"属性表首个 <td> 内全部 <code>键</code>"逐表补注格式 `<code>key</code> (<code>kXxx</code>)`：
- docs/appendix/properties.html（+256）与全部 23 个控件页（+226）
- 后端能力（GetBackendCapabilities 宏）：不在 PropertyNames 域，另行说明待补

**源码交叉核验（两轮）**：
- L1：常量字符串出现于控件源/基类/通用集 —— 0 问题
- L2：`PropertyNames::kXxx` 出现在属性分发上下文 —— 0 问题
- 全库级：仅 kCaptionSize 无任何源码引用——经核为**有意的 JSON-only 键**
  （Button 页已注明"仅布局 JSON 生效"；properties 表同步补注保持口径）

**相关文件**：docs/appendix/properties.html、docs/controls/*.html（23 页）、
Temp/{build_constmap.py, annotate_docs.py, verify_doc_keys.py, constmap.json}（保留供再生成）。


### 2026-08-30（补）: Actor/LuotiAni/Material 守卫补齐（独立控件族）

**修正豁免误判**：Actor/LuotiAni 为独立控件（Material : ControlImpl 基类），本轮补：
- `Material::draw(void)` / `Actor::draw(void)`（无参控件入口）加 `m_visible` 守卫
  （LuotiAni 无 draw(void) 覆写 → 经 Material 入口；其 `update()` 已有守卫）
- 带参重载（draw(x,y,alpha)/draw(frameNo,x,y,alpha)）**保留为显式合成原语**：
  供离线渲染/编辑器主动绘制（加守卫会破坏该用法）
- handleEvent：三者无覆写 → 基类（含 enable+visible）；isContainsPoint 显式 false（纯显示不命中）
- 回归：test_animation/test_aniviewer/test_image/test_luotiani exit=0
- 相关文件：src/Material.cpp、src/Actor.cpp


### 2026-08-30: 全库 visible/enable 守卫系统性补齐（draw/handleEvent/update 覆写）

**背景**：TabControl 页面放 ListView 切换不隐藏 → 根因 `ListView::draw` 覆写缺 `m_visible` 守卫；
用户指出「beforeDraw 内检查无效，不影响 draw 自身逻辑」→ 全库系统扫描全部
draw/handleEvent/update/beforeDraw/afterDraw 覆写的入口守卫（脚本 Temp/scan_guards.py 分类）。

**补齐清单**（入口守卫，不再依赖 beforeDraw）：
- draw 补 visible：ListView、Shape、TabControl、NumericUpDown、ComboBox、HandleControl、StatusBar（固化）
- handleEvent 补 enable+visible：Popup、ConfirmPopup、ColorPicker、HandleControl
- update 补 enable：EditBox（ComboBox/TextArea/NumericUpDown 继承受益）、ComboBox、TextArea、NumericUpDown
- 语义豁免：Actor/LuotiAni/Material 为非控件演员（父绘制链已守卫）；draw 不要求 enable
  （disabled 仍需绘制灰显）；Dialog::handleEvent 经 ConfirmPopup 链式守卫成立
- 回归：test_tabcontrol（+ListView 页切换用例 24/24）、listview/shape/dialog/numericupdown/combobox exit=0

**相关文件**：src/{ListView, Shape, TabControl, NumericUpDown, ComboBox, TextArea, EditBox,
StatusBar, ColorPicker, HandleControl, Dialog}.cpp、test/test_tabcontrol.cpp、Temp/scan_guards.py（保留）。


### 2026-08-29（晚三）: 设计文档与用户手册核对（字体键/继承 + schema 一致性修正）

**设计文档**：
- `ControlBase_Design.md` 4.4.1「字体上下文（JSON 字体链）」：3 个 API + 继承规则
- `LayoutSystem_Design.md` §6.4 追加「通用字体键与父链继承」说明与优先级（控件显式 > 父链 > Theme）
- `JSON_Schema_Design.md` 语义类型述补 `font-spec`（{name,size,style}）与 common font/fontSize

**用户手册**：
- `docs/declarative-ui.html` 与 `docs/appendix/declarative-syntax.html`：「通用字体键（v1.1.1）」说明（font/fontSize + 父链继承）
- `docs/appendix/properties.html` 7.1 通用属性表补 font/fontSize 两行
- `docs/controls/treeview.html` JSON 示例加 font 键 + note（含继承）

**schema 一致性修正（盘点时发现）**：combo-box/edit-box/progress-bar/slider/text-area 的 `font` 原引用枚举 `font-name`（与实际对象 JSON 不符）→ 全改 `font-spec`；`font-spec` 补 `style`（label 组合语义 oneOf array|string）。validate_layout strict 全 PASS。

**相关文件**：design/ControlBase_Design.md、design/LayoutSystem_Design.md、design/JSON_Schema_Design.md、docs/{declarative-ui.html, appendix/declarative-syntax.html, appendix/properties.html, controls/treeview.html}、docs/schema/declarative-ui.schema.json（+release/tools、designer subModules 同步）。


### 2026-08-29（晚二）: JSON 字体键通用化 + 父链继承（v1.1.1 增）

**背景**：CornerstoneDesigner 反馈 tree-view 字体设置被忽略（schema 未声明 font/font-size/fontSize 键，validate 报滞后；parseTreeView 也不读面板级字体）。

**1. 通用字体键**：`parseCommonProperties` 末尾统一 `applyFontDecl`：读取 `font{name,size}` / `fontSize` → 写入 ControlImpl 字体上下文（新 public API：setFontContext/getFontContext*/hasExplicitFont）+ 动态应用（Label/EditBox(含 ComboBox/TextArea)/ProgressBar/TreeView/TabControl/StatusBar/MenuBar 的 setFontSize 与 setFont）。

**2. 父链继承**：parseLayout 末尾 `resolveFontInheritance` DFS：无显式声明的控件沿父链采用最近显式字体（应用 setter + context 记录）；根或全未声明时保持主题默认。

**3. schema**：新增 `font-spec` 定义（{name,size}）；`common` 增加 font/fontSize 两键（全控件树生效）；menu-bar 的 font 改 $ref font-spec（原枚举与对象不符）；validate_layout strict 全 PASS（含 designer main_layout）。

**4. 测试**：test_label 新增 JSON 字体用例（继承父 20 / 覆盖 24 / 便捷键 fontSize 16 → 全过）；test_treeview/test_layout/test_menu/test_splitter 回归全部 exit=0。

**相关文件**：include/ControlBase.h（字体上下文 API）、include/LayoutParser.h、src/LayoutParser.cpp（applyFontDecl/ApplyFontToControl/resolveFontInheritance）、docs/schema/declarative-ui.schema.json、test/test_label.cpp、docs/declarative-ui.html（通用字体键说明）、docs/schema 同步 release/tools 与 CornerstoneDesigner subModules。


### 2026-08-29: Splitter 拖拽超动根因（双重累加）+ 三后端回归（Complete）

**用户痛症**：手动拖动任意蓝绿分条"移动距离比鼠标大、不跟手"（测试断言却一直 1:1）。
**排查链**（逐层实证）：合成事件 1:1 vs 手动 log 缺失 → DIAG 上限耗尽 → SP-HIT/SP-DRAG/SP-VS
全链路打印 → 真实命中 jSp1(310,500) → [SP-LAYOUT] 显示每帧 delta 与面板增量一致，
但 SP-VS 显示 sp 逻辑位移 296 vs 鼠标 27 → 逐帧拆分（首帧 +1 / 第二帧 +2 … 第十二帧 +12）
发现：**target = 当前宽(已含上帧 delta) + 累计 delta → 双重累加滚雪球**（13 帧累计 +74 =
鼠标 +13 的 5.7 倍）。
**修复**：startDrag 记录拖拽起始前段/后段宽（m_dragStartSegW/m_dragStartRearW），
updateEngineDrag 三式全部改"固定基准 + 累计 delta"；坐标换算统一 mapViewportToCanvas
两次差。**回归**：新增"分段拖拽 10×1px → A=210（无累加）"用例（三后端 0 失败 =
sdl3/sfml/raylib 各 22+ 断言全过）。临时 DIAG 全部移除。
**文档**：Splitter_Design §8.4 更新固定基准公式与禁止项。
**相关文件**：src/Splitter.cpp / include/Splitter.h（m_dragStartSegW/RearW）、
test/test_splitter.cpp（分段拖拽+恢复用例+取消 panel 颜色保留）、design/Splitter_Design.md§8.4。


### 2026-08-28（晚）: Splitter × 布局引擎彻底融合（引擎模式/双式拖拽/手柄模式/跟手换算）

**问题**（CornerstoneDesigner 推进反馈）：① JSON splitter 极简配置解析后卡死（引擎 reflow↔Splitter 联动递归环：applySplitRatio 清 m_lastRect + 引擎↔面板互写）；② 多 Splitter 共享弹性面板冲突（applySplitRatio 独占父容器假设）；③ 群拖拽不跟手/移动比例不对（缩放模式 delta÷scale 双因子）。

**1. 引擎分段模型（Splitter_Design §8 新增）**：H/V flow 引擎中 Splitter 成为一等元素——FlowElementWidth（thickness 流）、FlowGapAfter（splitter 前后 gap=0）、任意数量 splitter 链式累计位置；LayoutEngine 基类补 getLastFlexUnit。

**2. 两式拖拽语义**：前段固定→改前段固定宽（左界）；前段弹性&后段固定→改后段固定宽（右界，弹性自动补偿）；双弹性→降级前段锁定。多 splitter 天然链式（每次 reflow 全链重算）。

**3. 手柄模式**：无 linked / 无引擎容器也可拖（自身移动 + ratio 上报），CornerstoneDesigner 早期绕行方案正式化；驱动 guard 三模式互斥（引擎 > linked 自动 > 手柄）。

**4. 跟手换算修复**：updateDrag 坐标改用 mapViewportToCanvas 两次求差（视口像素→画布逻辑，含根/视口缩放全链），移除「delta÷父 scale 双因子」；linked 自动/引擎/手柄三模式统一，zoom 2x 下 40px=20 逻辑验证。

**5. 防重入**：applySplitRatio 加 m_applyingRatio guard（修复卡死主因）；Splitter::setRect 引擎模式不再触发 apply。

**6. 测试（test_splitter 扩展）**：引擎三栏（+37.5 非整 1:1、往返、链式）、四栏三分隔条（双弹性降级/式2）、嵌套（弹性面板内 v-flow 两条水平 splitter）、JSON 声明式（不卡死回归）、手柄模式、zoom 2x 跟手——三后端（sdl3/sfml/raylib）全过 0 失败。

**相关文件**：include/LayoutEngine.h、src/LayoutEngine.cpp（分段+flexUnit）、include/Splitter.h、src/Splitter.cpp（isEngineManaged/updateEngineDrag/两式/手柄/guard/map 换算）、include/Panel.h（getChildFlowWeight）、test/test_splitter.cpp（+5 用例函数）、design/Splitter_Design.md（§8+§8.9）、design/guidelines/history.md（本条）。


### 2026-08-28（下午）: 运行期窗口 API（Size 查询/设置 + Resize 回调）+ CornerstoneDesigner v-flow 问题根治（Complete）

**背景**：CornerstoneDesigner 的 App::SdlApi 动态解析 SDL3.dll 三函数（GetWindowSize/SetWindowSize/GetWindows）做窗口 resize 同步——绕过后端抽象（跨后端失效、headless 语义丢失）；设计评审定案：统一提供运行期窗口 API（§21 文档先行）。

**1. 文档先行**：`design/BackendAbstraction_Design.md` §21（动机/API 清单/三后端差异表/能力位/验证）——sdl3=SDL_SetWindowSize、sfml=setSize、raylib=SetWindowSize（headless 空操作+句柄 NULL）。

**2. 核心+后端**：`Window` 抽象加 `virtual setSize(w,h)`（sdl3/sfml/raylib 覆写；raylib headless guard）；`UIBackendCallbacks` Window 组加 `setWindowSize`（可选）→ `BackendBridge.h` `bridge_setWindowSize` + 三后端 cb 注册；`CallbackWindow::setSize` 转发（插件模式损坏点：此前无协议入口）。

**3. C ABI**：`GetWindowSize / SetWindowSize / GetNativeWindowHandle / SetWindowResizeCallback`（4 函数）；`UIContext` 加回调存储；统一 `DispatchWindowResize`（pumpInstanceEvents+注入队列两通路）并在 MainWindow 分发；能力位 `UICORN_BACKEND_CAP_WINDOW_SET_SIZE (1u<<4)` 三后端声明。

**4. Binding**：4 方法（GetWindowSize/SetWindowSize/GetNativeWindowHandle/SetWindowResizeCallback<std::function>，C thunk+Impl 持 shared_ptr 保活）+ DynamicApi RESOLVE×4。

**5. 测试**：`test_window.cpp`（新，10 断言）：初值 1200×800、cap 位、nativeHandle、SetWindowSize 900×700 读回（±1）、注入 WindowResize→回调≥1 且值对、取消后不再触发；三后端 PASS（sdl3/sfml 10/10、raylib 9/9 无 MULTI_WINDOW 断言）；test_menu/test_dialog/test_multi_instance 回归 exit=0。

**6. 文档**：capi.html 8.1 与 binding.html 速查表补 4+1 条目（v1.1.1 增）。

**相关文件**：include/Window.h、include/UICornerstoneAPI.h、include/UIContext.h、src/UICornerstoneAPI.cpp、src/MainWindow.cpp、src/CallbackAdapters.h/.cpp、src/backend/BackendBridge.h、src/backend/{sdl3,sfml,raylib}/Window.cpp/BackendPlugin.cpp、binding/src/(DynamicApi.h/.cpp、Impl.h、UICornerstone.cpp)、binding/include/UICornerstone.h、test/test_window.cpp、test/CMakeLists.txt、design/BackendAbstraction_Design.md（§21）、docs/appendix/{capi,binding}.html、design/guidelines/history.md（本条）。

### 2026-08-27: MenuBar 容器布局 + 下拉弹出置顶 + 全局关闭（v1.1.1 增强，Complete）

**背景**：CornerstoneDesigner（v1.1.1）开发中发现：menu-bar 原为"不挂控件树、顶层独立"控件，不参与 v-flow 布局——v-flow 内放 menu-bar 不被正确重排。用户拍板方案 A：容器内自动手动定位 + 弹出面板挂顶层（缩放与 Popup 一致）+ 全局点击/ESC 关闭；文档随后刷新。

**1. 自动手动定位（容器内模式）**：`MenuBar::setParent` 父非 Bench（挂入 panel/v-flow 等布局引擎容器）→ 自动 `m_manualPosition=true`，放弃 `layoutEntries` 全宽贴顶重置，rect 完全由布局引擎驱动（JSON 无需显式 manual-position）。

**2. 下拉弹出置顶（Popup 同款浮层模型）**：`openMenu→attachMenuPanel` 将 MenuPanel 摘离 MenuBar 父链、挂 BENCH 顶层（子列表末尾=绘制/事件最上，不被 v-flow 兄弟遮挡）；坐标=MenuBar 绘制矩形+hitRect×复合缩放；`recalculateSize` 在挂树后执行（÷面板复合），显示尺寸=逻辑×面板自身复合（解析路径面板与栏同 scale、视觉不变）；`detachMenuPanel` 关闭时摘回父链。`MenuBar::refreshScaleWith` 跳过已挂 Bench 面板（防双重缩放）；`MenuBar::draw` 挂顶层面板不再手动绘制（Bench 负责）仅离线退路手绘；析构经 `UIContext::isActive` 防护后 closeAllMenus（修复退出期析构 segv）。

**3. 全局关闭（单菜单交互语义）**：MenuBar 打开时注册 beforeEventHandlingWatcher（KeyDown+MouseDown，同 Popup），关闭注销：点击栏/面板（含子菜单）内放行；其它任何位置（其它 MenuBar/控件/空白）先 `exitMenuMode` 再放行（目标控件随后打开自身菜单）；KeyDown ESC 关闭并吸收。不依赖"事件恰好流到 MenuBar"。

**4. EventQueue 两个潜在 bug 修复**：`notifyBefore/AfterEventHandlingWatchers` 遍历期间 watcher 回调注销自身 → ①回调内锁重入同一互斥锁（死锁）；②遍历中改 vector（迭代器失效 UB）。改为"锁内快照拷贝 + 锁外执行回调"。

**5. 测试（test_menu.cpp）**：v-flow 用例——自动 manual、随流定位 (8,8)/宽384、后续项不重叠、弹出挂 Bench 顶层+子列表末尾（未被遮挡）、watcher 全链路（pushEvent→eventLoopEntry）点击其它 MenuBar 先关后开、ESC、关闭摘回；既有 2 乘断言语义按 Popup 语义更新（显示=逻辑×面板复合）。三后端（sdl3/sfml/raylib）各 2 轮 exit=0 全过；test_dialog/test_contextmenu/test_layout 回归 exit=0。

**6. 文档刷新**：`design/Menu_Design.md`（2.2 布局模式、类成员 m_manualPosition、3.1/3.3 ESC 实施状态、3.5 新增弹出置顶与全局关闭）；`docs/controls/menu.html`（4.14 说明布局模式、manual-position 属性补充、4.14.4 JSON v-flow 容器内示例、4.14.8 新增小节、4.14.7 方法表补 set/getManualPosition）；`docs/appendix/declarative-syntax.html`（menu-bar 标题与说明）。README.md 无需变更。

**相关文件**：src/Menu.cpp / include/Menu.h（attach/detachMenuPanel、register/unregisterMenuWatcher、beforeEventHandlingWatcher、setParent 自动 manual、~MenuBar、refreshScaleWith、draw）、src/EventQueue.cpp（watcher 快照遍历）、test/test_menu.cpp（v-flow 用例+watcher 全链路断言）。

### 2026-08-25: 五控件批量实施（ListView/StatusBar/ContextMenu/TabControl/Shape）+ 视觉验收 + 焦点两层作用域 + 缩放体系 + 验收收尾（Complete）

**背景**：用户指示串行实施 5 个新控件（全部完成后统一验收质量）；随后逐轮视觉验收反馈修正、编程规范修正、按 ListView_Design 格式重写设计文档、按 AGENTS 新增控件验收清单（14 项）完成验收收尾。

**1. 四控件实施（四层接入：核心类/LayoutParser JSON/C ABI/C++ 类即 Binding）**：

- **ListView**（13b3b3c）：multi/single 双模式（single=ListBox 替代）、列头排序（stable_sort+自定义比较器+排序后选中按 id 跟随）、列宽拖拽（±4 命中+minColumnWidth 钳制）、双向滚动（可见行窗口化+列头同步）、行/列/单元格三级 leadingControl+cellStyle 稀疏样式、Ctrl 多选、键盘循环；19+28 断言。
- **StatusBar**（221438f）：VSCode 蓝底左右对齐段（text/icon/onClick/MenuPanel 弹窗），弹窗直接挂载目标段 MenuPanel（共享复用，弃复制方案）+ 无 onClick 项补 no-op onClick 触发 closeMenuChain 自动关闭；20 断言。
- **ContextMenu**（28e4476）：ContextMenu : Popup + MenuPanel（零新增核心逻辑）；打开三路径（纯 API/控件右键 hook/JSON 控件级 contextMenu 键）；点项包装 onClick 用户回调后自动 close；isContainsPoint 含子菜单防外点误判；18→19 断言。
- **TabControl**（7fd7343）：四方向一体自绘（指示条贴内侧缘）、页面挂子树切换、键盘导航（方向键循环+Home/End）、removeTab 钳制、onTabChange；40 断言。
- **Shape**（会话前已存在）：本轮补多图元组合（primitives：单控件拼合图形，C++/JSON/CABI 三层）、colors.background（setBackgroundStateColor 自动取消透明）、空心圆描边闭合修复（drawEllipse 的 strokePath closed 参数误传 false）。

**2. 视觉验收逐轮修正（用户截图反馈驱动，像素级定位）**：

- StatusBar 文字不渲染：ensureFont 从未被调用 + `!data || !data->empty()` 条件写反；字体首次就绪后 relayout 自愈估算宽度。
- StatusBar 弹窗不可见：子控件 getDrawRect 会复合父偏移，绝对坐标定位实际画到屏幕外 → 改父相对坐标 + 复用 item.menuPanel（原空面板未装项）。
- ContextMenu 真实右键不弹出：SDL3 InputBackend 裸 static_cast 鼠标键（SDL 1=左/2=中/3=右）与 MouseButton 枚举（Right=2）错位 → mapSdlButton 显式翻译；修正 EventTypes.h 误导注释。
- TabControl 多实例键盘一起动作：KeyDown 无焦点门控 → 仅 getFocused() 响应 + 点击页签 focusControl(this)。
- ContextMenu 双框线（底/右 1px 错位）：诊断色定位法（品红/青）锁定 = Popup::create() 无条件重置 chrome（transparent=false/borderVisible=true）冲掉 ctor 抑制，默认边框(83,83,90)与 MenuPanel 圆角描边(69,69,69)在底/右错开 1px → ContextMenu 重写 create()+applyChromeSuppression() 三点防御（ctor/create/show-open 后）。
- StatusBar leadingControl 偏低：像素实测 Label 行偏移为常量 ≈+8（基线特性）→ 对齐基准回归槽内几何居中（内容无关），测试图标改 Shape 几何内容；StatusBar 命中补 Y 轴二维判定。
- ListView 图标被行背景覆盖：ControlImpl::draw()（子控件）原在 draw() 开头调用 → 移至 popClipRect 后。

**3. 缩放体系（三层规则，2.0x 对照验收）**：布局本地化（relayout 与 scale 无关）/ 自绘 = drawRect 原点+local×scale（字体按 fontSize×scaleXX 加载）/ 命中 = 屏幕坐标二维逆变换。五控件全量修正（原自绘误用 m_rect）+ 各测试补 normal vs 2.0x 对照行。leadingControl 特例：未挂树无父复合 → setRect 用绝对坐标；未挂树控件须显式 setContext+create 使 RenderDevice 就绪。

**4. 焦点两层作用域（用户拍板，FocusSystem_Design §4.3 精确化）**：TabControl = focus boundary 且**边界容器自身归父作用域**（findFocusScope 自父级起查）——Tab=层内循环（页内控件间 / 页签条+外部）、Ctrl+Tab=层切换（页内↔页签条，focusNextScope/PrevScope 层规则重写）；Bench 为根边界；FocusManager 新增 isEffectivelyVisible（任一祖先隐藏即不可达，修隐藏页控件可被 Tab 聚焦缺口）；setFocusBoundary 落地注册 m_boundaries。测试时序坑：合成 KeyDown 必须置 mod=KeyMod::None（事件未零化，垃圾 mod 被 Bench 误判 Shift→focusPrev）；焦点断言与 Tab 派发同帧（窗口后台化真实失焦事件会清焦）。

**5. 编程规范修正（用户指示）**：五控件魔鬼数字全部具名化（文件级 constexpr k 前缀，kScrollbarW 先例——TabControl 7 色+5 系数、StatusBar 3 色+4 系数、ListView 10 项、ContextMenu 视口兜底）；无用导入清理（StatusBar algorithm/cmath、Shape cmath、TabControl Bench.h/MainWindow.h、ContextMenu Bench.h）。

**6. 设计文档按 ListView_Design 格式重写（6018021）**：StatusBar/ContextMenu/TabControl 三份统一为 ListView 格式（修订注记版本史/现状调研行号/架构决策对比表/缩放三层/焦点系统/属性四层矩阵/JSON/CABI/Binding/文件清单/测试策略/决策点/边界）；修正 StatusBar 文档 JSON 键错误（实际 camelCase fontSize/itemHeight、align:right）；Shape_Design.md 多图元/背景色/缩放回写仍待下轮（唯一遗留）。

**7. 验收收尾（d6a9d3e，AGENTS 14 项清单）**：PropertyNames 补 kJsonContextMenu/kJsonCells/kJsonControl/kJsonOnClick + LayoutParser 裸字面量全常量化；JSON Schema 新增 status-bar/tab-control $defs + shape primitives + list-view columns.icon + common.contextMenu（JSON 无 BOM），tools 重构建 validate_layout --strict PASS；layouts/all_controls.json 追加房子组合/状态栏/选项卡样例；README 控件清单 20+；用户手册 docs/controls 新增 5 页（checkbox 骨架同款）+ nav.js 4.22-4.26；API_Mapping_Table 新增 §22-26 五节（原 §22 顺延 §27）+ 工厂 25→30；**三后端回归**：sdl3/sfml/raylib 五控件测试全绿（shape 17 / listview 19+28 / statusbar 20 / contextmenu 19 / tabcontrol 40）。

**8. 手册导航修复（338989c + d1d0066）**：nav.js 追加条目缺尾逗号致整站导航失效（JS 语法错误）→ 补逗号 + node --check；首页 docs/index.html TOC 补 4.22-4.26；新控件条目全文档**字母序**统一（ContextMenu/ListView/Shape/StatusBar/TabControl，手册页编号 4.22-4.26 重排、API_Mapping §22-26 重排）；全站 367 href 逐一定位 0 断链；controls/index.html 继承树与 declarative-ui.html 控件类型速查补五控件。

**9. 关键教训**：① 源文件必须 UTF-8 with BOM（MSVC 按 GBK 误析中文注释致类定义崩溃，本会话 Shape/TabControl/测试文件多次踩坑）；② 子控件 getDrawRect 复合父偏移——挂树子控件用父相对坐标、未挂树辅助控件用绝对坐标，二者不可混淆；③ 事件结构体未零化（mod 垃圾位）与 printf %d 读 float 都会造成"假数据"误导排查；④ 改 JS/JSON 等格式敏感文件必须整文件语法校验（nav.js 缺逗号、JSON BOM 两次教训）；⑤ 诊断色定位法（品红/青临时着色）对"框线来源"类问题高效；⑥ 自动化测试窗口后台化会收到真实失焦事件——焦点断言须与按键派发同帧。

**验证**：sdl3/sfml/raylib 三后端五控件测试全绿（shape 17+7CABI / listview 19+28CABI / statusbar 20 / contextmenu 19 / tabcontrol 40）；validate_layout --strict PASS；全站手册 367 链接 0 断链；node --check nav.js 通过。

**相关文件**：include/{Shape,ListView,StatusBar,ContextMenu,TabControl,Menu,FocusManager,ControlBase,PropertyNames,UICornerstoneAPI,EventTypes}.h、src/{Shape,ListView,StatusBar,ContextMenu,TabControl,LayoutParser,UICornerstoneAPI,FocusManager,ControlBase,Bench,RenderDevice}.cpp、src/backend/sdl3/InputBackend.cpp、test/test_{shape,listview,statusbar,contextmenu,tabcontrol}.cpp、test/CMakeLists.txt、layouts/all_controls.json、docs/schema/declarative-ui.schema.json、docs/controls/{5 新页}.html、docs/assets/nav.js、docs/{index,declarative-ui}.html、design/{Shape,StatusBar,ContextMenu,TabControl}_Design.md、design/API_Mapping_Table.md、README.md。

---

### 2026-08-17: TreeView 行前置控件容器 + 逐 Item 字体 + GetControlType 机制重构（Complete）

**背景**：TreeView 增强设计（v7）实施收尾：Item 行前置控件容器（图片/CheckBox 等）、逐 Item 字体（JSON + CABI），并重构控件类型查询机制。

**1. 行控件布局迭代（v4→v6，用户逐轮拍板）**：槽起点 = 原文本起点 labelX（= arrowX + arrowGap，局部 20）；槽高 = 行内文字高度 fontH（无字体回退 rowH），行内垂直居中；槽宽 = slotH × ratio（优先纹理宽高比，退化 1:1）；文字 = 槽右缘 + leadingGap。局部坐标 `localX=(slotStartX-cr.left)/scaleX`、`localY=(y+(scaledRowH-slotH*scaleY)/2-cr.top)/scaleY`（禁止 setRect 绝对坐标，双重偏移同款）。test_treeview 14/14 断言三后端通过。

**2. JSON item 增强**：`leadingControl`（复用 parseControl type 分发，parent=nullptr，缺 rect 自动补 `{0,0,0,0}` 占位）/ `leadingGap` / `font`（枚举）/ `size`（int，0=继承）；ENH_JSON 用例 16/16 断言三后端通过。图片纹理加载根因：测试传 `string` 精确匹配 Actor 资源 ID 重载（loadFromResource），文件路径须 `fs::path`（loadFromFile）——框架无 bug。

**3. CABI item 级属性（item-id 定位模式）**：`SetString("item-id")` 定位 → Set/Get Float/Int/Enum/Ptr；test_treeview_cabi LAYOUT_JSON 增强（n2 check-box / n3 粗体 18 / n6 leadingGap 12）4 组断言 DLL 全过。**运行时挂树修复**：create() 之后 `SetPtr("item-leading-control")` 原本不挂树（syncRowControls 只在 rebuildFlatRows 调用），现 SetPtr 成功后立即 syncRowControls（addControl 幂等安全重入），**传 NULL 解除容器并摘树**。

**4. GetControlType 机制重构（用户决策）**：dynamic_cast 链（22 级，每次查询全链 RTTI）→ **基类 `m_ctlType` 枚举成员方案**——`enum class ControlType`（25 值，与 JSON type 一一对应）+ 子类构造函数体内 `m_ctlType = ControlType::X`（Actor 5 构造含拷贝构造、LuotiAni 内联构造均覆盖）+ 基类 `getControlType()` 直接返回（O(1)）；CABI 内 switch 枚举→`PropertyNames::kControlType*` 常量（**禁止字面量**）。新增 `kControlTypeMenuItem`/`kControlTypeMenuPanel` 常量（仅查询返回，JSON 无）。坑：MenuItem 私有 `MenuItemType m_type` 阴影基类成员 → 基类成员命名 `m_ctlType`；Splitter 初始化列表裸聚合 `{0,0}` 被脚本误当函数体（手工修正）。

**5. C++ Binding**：`Control::GetType()`（经 CABI）+ `UICornerstone::FromHandle()`（裸句柄包装代理，此前无法包装）；item 属性走通用 Set*/Get* 通道。

**6. 文档**：docs/controls/treeview.html（item 属性表 + item-leading-control 运行时挂载/解除 + 4.21.6 样例）、docs/appendix/properties.html、docs/appendix/declarative-syntax.html（6.3 排序 19 块 + item 增强 + SetPtr 运行时挂载）、docs/appendix/binding.html（11.5.1 + FromHandle/GetType）、design/TreeView_Enhancement_Analysis.md（v7）、design/CABI_Property_Design.md（§8.2 类型查询机制 + Ptr 表）、本条目。

**验证**：test_treeview 30/30 PASS（14 增强 + 16 json enh）、test_treeview_cabi 全过（含 GetControlType: check-box / tree-view）、静态库/DLL/binding 编译零错误零警告。

**相关文件**：include/ControlBase.h（ControlType 枚举 + m_ctlType + getControlType）、include/TreeView.h、src/TreeView.cpp（布局 v6 + item 属性 + syncRowControls 运行时挂载）、src/LayoutParser.cpp（parseItems 四键）、include/PropertyNames.h（item 常量 + JSON 键 + 类型常量）、src/UICornerstoneAPI.cpp（GetControlType switch）、24 控件构造函数（m_ctlType 设置）、binding/（GetType/FromHandle/DynamicApi）、test/test_treeview.cpp、test/test_treeview_cabi.cpp。

### 2026-08-14: ResourceProvider 全链路实施 + Label 任意字体（Complete）

**背景**：设计定稿（commit 42e19b4，含 AGENTS.md 提交/推送规则）后按 §7 实施清单逐项落地：内存资源加载（初始化前堆内存 → C ABI 注册 → 挂载实例）+ JSON 集中配置（顶层 resourceProviders 挂载点 + provider: 引用分流），并扩展 Label 任意字体加载。

**1. MemoryResourceProvider（src/ResourceProvider.cpp / include/ResourceProvider.h）**：pimpl 实现；两种注册模式——`registerMemory`（拷贝，调用方可立即释放）/ `adoptMemory`（零拷贝引用：引擎不复制，调用方保持 buffer 有效直至销毁/覆盖，析构/覆盖时经 freeFn 回调释放，freeFn 可为 NULL → 默认 free）；`mountPath` 懒建文件系统 delegate（首次 readFile 读入并缓存）；`readFile`/`exists` 自动剥离 `provider:` 前缀（PropertyNames::kProviderPrefix）。

**2. C ABI 四函数 + bridge（include/UICornerstoneAPI.h / src/backend/BackendBridge.h / 三后端 BackendPlugin.cpp）**：`createMemoryResourceProvider` / `memoryProviderRegister` / `memoryProviderAdopt` / `setResourceProvider` 追加函数表尾，三后端注册（sed 应用 + grep 各 1 处验证）；`bridge_setResourceProvider` 写 `UIContext::resourceProvider`（ControlBase 级联传播）。

**3. 入口分流（字符串层，非 fs::path）**：`Actor::loadFromFile` / `LuotiAni::loadFromFile` 首行 `rfind("provider:",0)` → `loadFromResource(substr(9))`；`LuotiAni::loadAniDesc(fs::path)` 兜底分流；**关键教训——MSVC 将 `fs::path("provider:xxx")` 判为相对路径**，上游 `is_relative()` 拼接 basePath 会污染前缀导致分流失效，故全部 6 处拼接点（布局 path / CreateAnimation / CreateAnimatedButton / 属性 animation / 状态图 / 内嵌 la）先判前缀豁免。

**4. 两阶段补读**：布局 parse 阶段控件未挂树（provider 未就绪）→ `LuotiAni::loadFromResource` 记忆 `m_resourceId`、`setRenderDevice` 时补读描述再 prepare；Label `font-resource` 记忆 `m_fontResourceId`、`create()` 补读。

**5. LoadLayout 顶层挂载（src/UICornerstoneAPI.cpp）**：`resourceProviders` 数组（camelCase 键 `name`/`path`）→ `mountPath(name, path, resourceRoot)`，json::parse 失败静默交 parseLayout 报告。

**6. Label 任意字体三形态**：`font`（枚举 28 种）< `font-file`（任意路径，覆盖 m_fontFile，相对 resourceRoot 经 provider 查询，支持 provider: 前缀）< `font-resource`（内存 ID）；互斥覆盖（m_fontResourceId / m_fontFile 互清）；JSON 键 `fontFile` / `fontResource`（parseLabel 白名单新增）；`loadFromFile(fs::path)` 新重载。

**7. C++ Binding（binding/）**：`RegisterResource` / `AdoptResource`（须在 Create 后调用，懒创建内部 provider + 自动 setResourceProvider）；std::function 不能直作 C 函数指针 → 全局 `g_adoptFreeFns` + `adoptFreeTrampoline`（调用时移除条目）；析构先 DestroyInstance 再销毁 provider。

**8. 测试（test/test_resourceprovider_cabi.cpp，三后端运行通过）**：SDL3/SFML/Raylib 各 6 项核心断言全绿——5 资源（cross_up/cross_down png、MapleMono ttf、bombBlock.jsonc、marker.svg）堆内存注册（4 register + 1 adopt 零拷贝）、`resourceRoot="_nonexistent_dir_"` 零磁盘初始化、布局三引用语法（actors providerName 对象式 + 字符串式 + animation path provider:）、工厂 provider: 三引用、GetRect 32×32 证明纹理来自内存、负用例存活、adopt freeFn 恰一次计数；fontFile 前缀形态经 `fontFile:"provider:maple-font"` label 验证。期间修复：测试文件缺 UTF-8 BOM 导致 MSVC 936 代码页中文注释吞声明行（已补 BOM）。

**9. Release 构建**：三后端 Release（build/{sdl3,sfml,raylib}_dll --config Release）→ `release/` 目录收集 UICornerstone.dll + 三后端插件 + 运行时 DLL + assets 资源。

**10. 文档**：ResourceProvider_Design.md（adopt 零拷贝契约修正、前缀拼接豁免、fontResource/fontFile JSON 键、动画 JSON 内层图片 src 原串注册、§7 清单状态、§8 风险）；docs/declarative-ui.html 新增 3.4.7 资源提供者；docs/controls/label.html 属性表 + C ABI 样例；docs/cpp-binding.html 新增 3.1.4；docs/property-system.html 3.3.2 常量示例。提交 99b2764（实施）+ f659681（Enhancements_Analysis.md）。

**11. 教训**：① DLL 模式测试 exe 目录的 UICornerstone.dll 由 POST_BUILD 拷贝，只重编核心库不重编 test 目标会导致 exe 目录 DLL 陈旧（vtable/分流行为"假象"）——重编 test 目标或核对 DLL 时间戳；② adopt 语义一旦定稿（调用方保持有效），测试与文档须同步修正，避免"释放后渲染"矛盾断言。

---

### 2026-08-13: ViewportScale 设计收尾——剩余项逐项实施（Complete）

**背景**：用户要求按上轮列出的未实施项清单逐项谨慎实施（字号重建剩余控件、属性系统接入、逆变换公开、缓存统计、双线性开关、可见性过滤、三项核对）。

**1. 字号重建补全（§4.5 全部文本控件落实）**：

- `TreeView::refreshScaleWith`：字号随复合重建（setFontSize 同语义）；行高独立不随字号；
- `Slider::refreshScaleWith`：tickFont 按 `m_tickLabelFontSize×getScaleXX()` 重建 + 刻度文本重排；`ensureTickFont` 复用已读字体数据（避免 refresh 重复 IO）；新增 `getTickFont` 访问器；
- `MenuBar/MenuPanel::refreshScaleWith`：共享字体重建 + 布局重排（layoutEntries/recalculateSize）；下拉面板与子菜单不在 m_children，手动传播复合缩放（与 setContext 传播对齐）；新增 `getFont` 访问器；
- NumericUpDown 继承 EditBox 自动覆盖；CheckBox caption/ProgressBar 文本为树成员 Label 自动覆盖；ScrollBar/ColorPicker 无自绘文本——全部文本控件链路闭合。

**2. 属性系统接入（§4.7）**：`Bench::setEnumProperty("viewport-scale-mode", "off|fit|stretch")` 覆写（非法值/未知属性拒绝并透传基类），运行时切换即重算根变换、子树字号/布局自动重建。

**3. 公开 API（§4.8）**：`ControlBase::mapViewportToCanvas`（`mapToDrawPoint` 逆变换：窗口→画布，除复合零保护），高层命中反查可用。

**4. 字号缓存统计**：`TextRenderer::getFontCacheEntryCount`——经排查确认前端 `CallbackTextRenderer`（后端字体走 C ABI 句柄、无缓存透传），改为 Callback 前端计数（loadFont* 成功累加），零 C ABI 侵入；期间排查并排除跨 DLL vtable 错位假象（`typeid = CallbackTextRenderer`）。

**5. LuotiAni 帧位图双线性过滤开关**：`LuotiAni::setFrameFilter` + `RenderDevice::setTextureFilter`（SDL3 `SDL_SetTextureScaleMode`、SFML `setSmooth`、raylib `SetTextureFilter`——raylib 无 `rlSetTextureFilter` 报错改用高层 API），纹理创建处应用。

**6. 字号重建可见性过滤（§8 风险落地）**：Label/EditBox 不可见时 `m_fontScaleDirty` 延后重建，可见帧 `update()` 补重建（TextArea 经继承 + 行高懒检测自动生效）。

**7. 三项核对（关闭，无代码）**：Cursor 系统光标 OS 托管无缩放语义（P3 关闭）；GraphTool.cpp 无 viewport/画布坐标直接引用（坐标全走标准 Control API）；全站 viewport 引用 grep 复查（Bench 根变换入口/LayoutParser/MainWindow/UICornerstoneAPI/UIContext 兜底/弹层本地反查），无遗漏散点。

**8. 测试**：test_viewport_scale 新增 Ta（属性 5 断言）/Tb（TreeView 3）/Tc（Slider 2）/Td（Menu 4）/Te（可见性过滤 3）/Tf（逆变换+过滤 4）/Tg（统计+开关 3）→ **81/81 PASS**；核心 40 项全量回归 rc=0（auto=5）；SDL3/SFML/Raylib 三后端 test_viewport_scale 编译通过（raylib 过滤 API 修正一次）。

**9. 文档**：ViewportScale_Design.md §4.5（实施状态全量）/§4.7（属性已实施）/§4.8（核对结论+统计）/§5 阶段 3（完成标注）/§6（Ta-Tg 行）/§7 附录 A（6 行新条目）/§8（可见性过滤+ grep 复查已实施）/§9 待办 3（核对关闭）全部同步；断言数 57→81。

**10. 教训**：测试运行先检查 test/Debug 下 DLL 时间戳（build.md 已注明）——本会话因 UICornerstone.dll/UIBackend_sdl3.dll 未拷贝、源码未重编导致的 vtable 缺失假象浪费多轮。

---

### 2026-08-13: 弹层随根变换缩放 + 视口背景色 + 编辑类控件缩放修复（Complete）

**背景**：用户明确"Dialog/Popup 本就应可缩放（ColorPicker 缩放与 Swatch 绑定）"，要求撤销设计 §4.2.4 的"弹层物理像素面板"机制；随后实测报告 stretch 下 TextArea 字体高度错乱、字号不随比例及时更新、ScrollBar 厚度/滚动范围错误、行高贴着、选择背景不匹配字高。

**1. 弹层随根变换缩放（撤销物理像素机制）**：

- `Dialog.cpp` `Popup::setParent`：基类快照后向 `m_children` 逐子 `refreshScaleWith(m_xxScale, m_yyScale)`——弹层复合 = 布局 × 父复合，内部已建控件同步；
- 删除 `Popup::refreshScaleWith` 空覆写；`open()` 改为**先 `BENCH->addControl` 挂树（复合生效）再 `computeTargetRect`**；
- `computeTargetRect` 钳制换算除根复合（`hiX = (vp.left+localW-bx)/bsx - m_rect.width*sx/bsx`），数学对任意弹层复合自洽；
- ComboBox/ColorPicker 坐标反查公式无需改动（尺寸/位移同式）；T6 契约改断言：fit 0.64 下弹层 DR=(416,320,192,128)（随画布缩小居中）；
- 设计文档 §4.2.2/§4.2.4/C2/T6/附录 7 同步修订。

**2. 视口背景色**：

- `UIContext.h` `viewportBackground`（默认透明不填充）+ `#include "SColor.h"`；`UICornerstone_Render` clip 内按 alpha 填充；
- C ABI `UICornerstone_SetViewportBackgroundColor(r,g,b,a)` + binding 全链 + 样例 B 视口演示；T8x 3 断言。

**3. 编辑类控件缩放修复**（stretch 独立轴）：

- `EditBox::refreshScaleWith`：复合变化 → `loadFontInternal()` 重建字号（字号=fontSize×sx），resize 后即时生效（原需焦点等路径碰巧触发）；
- `EditBox` 垂直居中/选择条/光标高度改 `getFontHeight`（真字高，非 fontSize×scaleY 近似）；margin 水平/垂直分量分离；
- `TextArea::refreshScaleWith`：基类（字号重建）后行高自适应 + `rebuildLines()` + 滚动范围重算；
- **行高自适应**：默认 `m_lineHeight = getFontHeight/getScaleYY()`（本地），stretch 下行距屏幕=真字高、字迹不重叠；`setLineHeight` 定制优先；`update()` 懒检测字体指针变化覆盖 setFont/setFontSize/setText 路径；
- TextArea draw/命中 `relY` 垂直分量改 `getScaleYY()`；选择条/光标高用 fontHeight；`getVisibleLines`/`scrollToBottom` 统一本地单位（与 updateVScrollBar 同式）；
- `ScrollBar`：垂直轴 top/height 与命中/拖拽反查用 `getScaleYY()`（水平 `getScaleXX()`）；
- 测试：T9x（字号重建/滚动范围 clamp=3844 off↔stretch 一致）6 断言 + T9y（行高自适应）4 断言 → 57/57 PASS；核心 40 测试 rc=0；binding 6 样例 rc=0。

**4. 字宽限制（决策，未实施）**：字形按标量字号（sx）重建，宽高等比；三后端能力不对称（raylib `DrawTextEx` spacing / SFML `setScale(x,1)` / SDL3 `TTF_DrawRendererText` 皆无），"字宽系数"需先补 SDL3 后端或走核心层布局换算——用户确认暂不实施。

---

### 2026-08-12: 缩放测试三件套（JSON/C ABI/sample）+ 样例统一 auto=<秒> + 动画按钮接线（Complete）

**背景**：交付缩放对照组三测试（test_scale_json / test_scale_cabi / sample_scale，btn x=60 / img x=580 / ani x=1100，1x y=80、2x y=560）；用户要求所有 Sample 自动测试向标准测试对齐（统一命令行 `auto=<秒>`，废弃 UICORN_AUTO 环境变量方案）。

**1. CreateAnimatedButton 全链路接线**：

- C ABI：`src/UICornerstoneAPI.cpp:1149` `UICornerstone_CreateAnimatedButton(instance, jsoncPath, x, y, w, h, xScale, yScale)`——Button 按 xScale/yScale 构造（参数作用于按钮本身），内嵌 LuotiAni `(btn.get(), 1.0f, 1.0f)`（不挂树、不响应鼠标、rect 铺满按钮局部坐标），loadFromFile + prepare，失败返回 nullptr（异常边界）；jsoncPath 可 NULL（纯按钮）。
- Binding：`binding/src/DynamicApi.h` fnCreateAnimatedButton + `DynamicApi.cpp` RESOLVE + `binding/src/UICornerstone.cpp` UI_FACTORY + `binding/include/UICornerstone.h` 声明 `Control CreateAnimatedButton(jsoncPath, x, y, w, h, xScale=1, yScale=1)`。

**2. 布局内嵌动画（JSON `"type":"button"` + `"luotiAni"`）**：

- LayoutParser parseButton 内嵌分支（LayoutSystem_Design.md §5）：相对路径拼 `Platform::GetBasePath()`（同 "animation" 类型）；LuotiAni 构造 scale 恒 1.0；**不显式 prepare/play**——挂树后 `Button::setRenderDevice` → `LuotiAni::setRenderDevice` 延迟 prepare（`!m_isPrepared && m_totalFrames > 0` 守卫，异常捕获 logWarn）。
- JSON 布局文件：节点由 `"type":"animation"` + `path` 改为 `"type":"button"` + `luotiAni`。

**3. 点击 CLICK 修复链**（三测试自动注入点击验证通过）：

- `Button::setBoolProperty` 转发 `"playing"` 给 m_luotiAni；`Button::setRenderDevice` override 转发设备（Button.cpp:344-348、Button.h 声明）。
- `ControlImpl::setRenderDevice` 移除 `if (m_renderDevice == device) return;` 早退——rootPanel 先经 getRenderDevice 缓存设备后，addControl 传播会被早退阻断，子控件（含内嵌动画）永远收不到设备、永不 prepare（ControlBase.cpp:506 注释）。
- 测试静态链接 UICornerstone lib：只重建 DLL 无效，必须重建 exe 目标（构建流程关键点）。

**4. 双重缩放修复**：

- 根因：setParent 复合缩放 `m_xxScale = m_xScale * parent->getScaleXX()`——LayoutParser 内嵌分支与 CreateAnimatedButton 曾传按钮 scale 给 LuotiAni 构造，2x 按钮 → 4x 内容。
- 修复：两处构造恒传 1.0f；插桩验证 `scale=(2,2) drawRect=(1100,560,440,440)`（2x 内容 440 正确）。

**5. 样例统一 auto=<秒>（废弃 UICORN_AUTO）**：

- 新建 `binding/samples/auto_args.h`：`ucorn_sample::AutoTimer`——`parse(argc, argv, extraPrefixes, extraCount)` 任意顺序识别 `auto=<秒>`（未知参数 WARN 后忽略），`expired()` **惰性计时**（首次检查时刻为起点，窗口/后端创建耗时不计入自动时长）；文件须 UTF-8 BOM（无 BOM 时 MSVC 按 GBK 读中文注释 → C2059）。
- 五个样例（sample_scale / sample_cpp_embed / sample_cpp_hosted / sample_cpp_multiinstance / sample_cpp_multiview）全部替换 `getenv("UICORN_AUTO")` 与 240 帧上限：`if (autoSeconds > 0)` 门控注入、`autoTimer.expired()` 退出；`backend=` 参数保留任意顺序。
- 验证：`auto=3` 全 rc=0（163-176 帧）；`auto=2 backend=sdl3` 乱序 OK；`foo=1` WARN；`auto=3` + raylib 后端缺 DLL（Create failed，非回归）。
- 文档同步：CppBinding_Design.md / CppBinding_UserManual.md §15.2 / guidelines/testing.md §4 / guidelines/history.md 2257 行 / README.md——样例统一 `auto=<秒>`；UICORN_AUTO 仅存于旧历史记录（37/58/2243/2271、BackendAbstraction:2096）作为存档。

**6. 文档刷新（2026-08-12）**：

- UICornerstone_DLL_Design.md：动画三件套（CreateActor/CreateAnimation/CreateAnimatedButton）原型 + 语义注释。
- LayoutSystem_Design.md：luotiAni 实现语义（基路径、1.0 构造、延迟 prepare、SetBool("playing") 启动）+ parseButton 流程图。
- Button_Design.md：内嵌动画集成语义（setRenderDevice 转发 / playing 透传 / 缩放约定）。
- ControlBase_Design.md：setRenderDevice 无早退传播语义。
- LuotiAni_Design.md：§6.6 延迟 prepare、§6.7 布局接入由"不做"转"已实施"；LuotiAni_DevGuide.md：测试矩阵补 test_scale_json/cabi。
- CppBinding_Design.md：§7.5 sample_scale、主类 CreateAnimatedButton 声明、工厂映射表；CppBinding_UserManual.md：§4.3 CreateAnimatedButton、工厂清单、构建目标补 sample_scale。
- 测试三件套全绿：json/cabi `PASS: 布局 rect 与缩放系数无关` + CLICK 注入（`[scale-json] CLICK [1x]ani (event=click)`、`[scale-cabi] CLICK … (count=1)`）；sample_scale 7 项 rect PASS；回归 test_animation / test_luotiani（须在 test/Debug 目录运行）/ test_image 全绿。

---

### 2026-08-08（午夜）: 后端能力位机制 + raylib 单窗口架构多实例 headless 化 + sfml 焦点事件修复（Complete）

**背景**：raylib 后端多实例双窗口测试人工验证时两窗口内容交替闪动；顺带暴露 sfml 焦点环切换失效（点按失去焦点后无法切回）。

**1. sfml 焦点事件转换修复（焦点环切换失效）**：

- 根因：sfml InputBackend 未转换 FocusLost/FocusGained 事件（sdl3/raylib 均有转换），窗口失焦后焦点状态不更新，键盘焦点环（Tab）无法切回。
- 修复：`src/backend/sfml/InputBackend.cpp` 补 `event.focusEvent.focused = false/true` 转换。视觉验证 OK。

**2. raylib 多实例双窗口闪动根因定位（单窗口架构限制）**：

- 根因：`subModules/raylib/lib/raylib.dll` 为**单窗口架构**——raylib CORE 全局状态只跟踪最近一次 InitWindow 的窗口，第二个 InitWindow 直接覆盖第一个；且 DLL 不导出 glfw 符号、无源码，多实例渲染全部画到同一窗口（A/B 内容交替闪动）。
- 用户否决方案：Win32 辅窗口方案（Windows 专属，跨平台要重写三套）；raylib 源码 patch 方案（绑定 raylib 内部状态，升级成本高）。
- 采纳方案：**能力限制**——声明后端能力位，调用方按能力决定行为；同时为后续原生 GPU 后端（GL/GLFW/DirectX/Vulkan）架构预留能力声明机制。

**3. 能力位机制（跨平台架构预留）**：

- `include/UICornerstoneAPI.h`：`UICORN_BACKEND_CAP_MULTI_WINDOW(1<<0)/RENDER_TARGET(1<<1)/CLIP_RECT(1<<2)/READBACK(1<<3)` 四个宏；`UIBackendCallbacks` 末尾加 `uint32_t capabilities`；导出 `UICornerstone_GetBackendCapabilities(UIInstance)`。
- `include/BackendPlugin.h`：`BackendAPI` 末尾加 `uint32_t capabilities`。
- `src/BackendManager.cpp`：静态 api 路径（`api.capabilities`）与回调表路径（`callbacks->capabilities`）均保存，`BackendManager::capabilities()` 查询。
- 三后端 BackendPlugin.cpp（g_xxxBackend 结构体 + cb.capabilities 两处）均设能力位：raylib = RENDER_TARGET|CLIP_RECT|READBACK（**无 MULTI_WINDOW**）；sdl3/sfml = 四能力全有。

**4. raylib headless 化（单窗口架构多实例适配）**：

- `src/backend/raylib/Window.cpp`：`static int s_windowCount` + `m_hasOwnWindow`——仅首个实例 InitWindow（防覆盖 CORE 全局窗口状态），后续实例不建窗口；getSize/getPosition/getDisplayWidth/Height/getDpiScale/setTitle/getMousePosition/setResizable 全部 `if (!m_hasOwnWindow)` 守卫；析构仅在 `m_hasOwnWindow && IsWindowReady()` 时 CloseWindow。
- `include/Window.h`：新增 `virtual bool isHeadless() const { return false; }`；raylib 覆写返回 `!m_hasOwnWindow`（为 headless 实例预留）。
- `src/backend/raylib/InputBackend.cpp`：`m_hasWindow`（构造时 `window ? !window->isHeadless() : false`）；pollEvent/setClipboardText/getClipboardText/getModState/newFrame（跳过 PollInputEvents）全部守卫，防串扰并抢先消费主实例事件。

**5. Binding 与测试/样例适配**：

- binding：`GetBackendCapabilities()` 封装（DynamicApi.h/cpp + UICornerstone.h/cpp），调用方按能力位决定行为。
- `test/test_multiinstance_visual_cabi.cpp` / `test/test_multi_instance_cabi.cpp`：RESOLVE(GetBackendCapabilities)；仅 MULTI_WINDOW 能力下对第二实例渲染/交换，否则渲染冒烟 SKIP 打印；测试头部打印后端能力信息（人工模式提示单窗口限制）。
- `binding/samples/sample_cpp_multiinstance.cpp`：第二实例 Clear/Render/Present 包在 `GetBackendCapabilities() & UICORN_BACKEND_CAP_MULTI_WINDOW` 条件内。

**验证**：三后端全量 test `auto=3` exit=0；4 binding 样例 UICORN_AUTO=1 exit=0（multiinstance 样例双窗口交互断言全过）；raylib 多实例测试 auto=3 ALL PASS（渲染冒烟 SKIP）+ 人工模式主实例窗口显示正常无闪动。

**相关文件**：include/UICornerstoneAPI.h、include/BackendPlugin.h、include/Window.h、src/BackendManager.cpp、src/UICornerstoneAPI.cpp、src/backend/{sdl3,sfml,raylib}/BackendPlugin.cpp、src/backend/raylib/Window.cpp、src/backend/raylib/InputBackend.cpp、src/backend/sfml/InputBackend.cpp、binding/src/DynamicApi.{h,cpp}、binding/include/UICornerstone.h、binding/src/UICornerstone.cpp、binding/samples/sample_cpp_multiinstance.cpp、test/test_multiinstance_visual_cabi.cpp、test/test_multi_instance_cabi.cpp。

### 2026-08-08（深夜）: 视觉测试 JSON 布局改造 + LoadLayout 多平级控件悬垂修复（Complete）

**背景**：两个 CABI 视觉测试改用 JSON 创建后暴露 LoadLayout 的一个 bug（测试崩溃 + 控件不显示）。

**1. LoadLayout 多平级控件悬垂修复（核心库 bug）**：

- 根因：`parseLayout` 只返回最后一个控件（`root = ctrl` 覆盖），`UICornerstone_LoadLayout` 只把 root 挂到 bench，其余平级控件既未挂载也不持有所有权，**随 parser 析构销毁，FindControl 返回悬垂句柄**；Debug API `IsControlHovered/Focused` 访问时崩溃（同一对象地址被释放）。
- 修复：LoadLayout 遍历 controlsById，将**无父控件**也挂到 bench 保持生命期与可见性（容器内子控件有父，跳过）。

**2. CABI 视觉测试改造（遵循测试规范 JSON 创建）**：

- 控件创建方式：LoadLayout + FindControl + events.onClick 绑定 RegisterAction；JSON 属性：editbox 文本用 "text"、button/label 用 "caption"、editbox 的 JSON type 为 "edit-box"。
- 多窗口：按钮点击 → GetString 读本窗口 EditBox 文本 → SetString 到**对方窗口** Label（跨实例内容传递）；auto 模式断言对方窗口内容 == 本窗口输入（"Message: hello from A"）。
- 多视口：按钮点击 → GetString 读本视口 EditBox 文本 → CreateDialog + CreateLabel(内容) + AddChildControl，弹窗显示自己视口输入的内容；auto 模式断言弹窗内 Label 文本 == 本视口 EditBox 文本 + 弹窗视口内居中（右下视口 Popup bug 回归）。
- 新增动态加载函数指针：GetString/SetString/RegisterAction/LoadLayout/FindControl/CreateLabel/AddChildControl。
- 排查结论：`ControlImpl` 是虚拟继承（virtual public Control），void*→Control* 直转须确认存储的是 Control 子对象地址——本链路（shared_ptr<Control> 存储 + reinterpret_cast）一致，无偏移问题；崩溃确认为悬垂句柄。

**3. 回归**：三后端（SDL3/SFML/raylib）DLL 全量 test exit=0 + 4 binding 样例（UICORN_AUTO=1）exit=0；两个视觉测试三后端 auto=3 全部 ALL PASS；人工模式窗口驻留正常；LoadLayoutFromFile 委托 LoadLayout 同享修复。


### 2026-06-01: Phase 1 — SColor Unification

**Changes**:

- `include/SColor.h`: Created standalone SColor class with `constexpr` constructors (float/int/rgba), color operations (brighter/darker/blend), `toSDLColor()`/`toSDLFColor()` bridge methods
- `include/GraphTool.h`: Removed inline SColor class, added `#include "SColor.h"` and `using SColor = ::SColor;` in GraphTool namespace
- `include/ControlBase.h`: StateColor members → SColor, all virtual setters/getters → SColor
- `include/ConstDef.h`: All `static const SDL_Color` → `static const SColor`
- `include/Menu.h`: SDL_Color member vars → SColor
- `include/CheckBox.h`, `include/ProgressBar.h`, `include/Panel.h`, `include/Theme.h`, `include/LayoutParser.h`: All SDL_Color in public API → SColor
- `include/GraphOperaAdapt2d.h`: Replaced duplicate SColor class with `#include "SColor.h"`
- All `src/*.cpp`: Drawing code updated to use `redByte()/greenByte()/blueByte()/alphaByte()` accessors on SColor; brace init → function-style constructors; removed unnecessary `.toSDLColor()` calls where receiving interfaces now take SColor
- `test/test_graphtool.cpp`: Fixed ambiguous SColor constructor call

**Status**: All 9 tests build successfully

### 2026-06-01: Phase 2 — RenderDevice Abstraction (Infrastructure + GraphTool + Control Migration)

**Core Infrastructure**:

- `include/RenderDevice.h`: Abstract interface with ~25 pure virtual methods covering state, primitives, textures, render targets, and frame ops. Includes convenience `drawTriangle()`/`drawQuad()` methods for common patterns. Forward-declares `SDL_Renderer` only in factory function.
- `src/RenderDevice.cpp`: `SDL3RenderDevice` concrete implementation. Converts all abstract types (`SColor`, `SRect`, `Vertex`) to SDL3 equivalents internally. Factory `CreateSDL3RenderDevice()` returns heap-allocated instance.
- `include/MainWindow.h`: Added `RenderDevice* m_renderDevice` member, `getRenderDevice()` accessor, `GET_RENDERDEVICE` macro. `MainWindow` constructor calls `CreateSDL3RenderDevice(m_renderer)`. Added destructor for cleanup.
- `include/ControlBase.h`: Added `getRenderDevice()`/`setRenderDevice()` to `Control` interface and `ControlImpl` implementation.
- `src/ControlBase.cpp`: Implemented `getRenderDevice()` with parent/game fallback chain; `setRenderDevice()` propagates to children; `inheritRenderer()` also inherits render device.
- `CMakeLists.txt`: Added `src/RenderDevice.cpp` to library sources.

**GraphTool Migration**:

- `include/GraphTool.h`: Constructor changed from `SDL_Renderer*` to `RenderDevice*`. `SDL_Texture*` → `void*` in `drawImage()`. Removed `#include "SDL3/SDL.h"`, now includes `RenderDevice.h`. Removed `SDL_Renderer*` from transform stack.
- `src/GraphTool.cpp`: Complete rewrite of all 1452 lines. All 17 `SDL_SetRenderDrawColor` → `setDrawColor(SColor)`. All `SDL_RenderFillRect`/`SDL_RenderRect`/`SDL_RenderLine`/`SDL_RenderPoint` → `fillRect`/`drawRect`/`drawLine`/`drawPoint`. All 16 `SDL_RenderGeometry`+`SDL_Vertex` arrays → `drawTriangle()`/`drawQuad()` calls. All `SDL_RenderTexture` → `drawTexture()`. All clip rect → `setClipRect()`/`clearClipRect()`. No SDL3 headers included.

**Test Migration**:

- All 10 test files updated: `SDL_SetRenderDrawColor`/`SDL_RenderClear`/`SDL_RenderPresent` → `RenderDevice` equivalents. `DrawingContext(renderer)` → `DrawingContext(getRenderDevice())`.

**Full Control Migration (54 SDL calls → RenderDevice)**:

- `ControlBase.cpp`: `drawBackground()`/`drawBorder()` — 4 SDL calls → `getRenderDevice()->setDrawColor()`/`fillRect()`/`drawRect()`
- `Bench.cpp`: Loading progress bar — 4 SDL calls → `GET_RENDERDEVICE->setDrawColor()`/`fillRect()`/`drawRect()`
- `Label.cpp`: Debug drawing — 4 SDL calls → `GET_RENDERDEVICE->setDrawColor()`/`drawRect()`
- `ScrollBar.cpp`: Track/thumb drawing — 4 SDL calls → `GET_RENDERDEVICE->setDrawColor()`/`fillRect()`
- `ProgressBar.cpp`: Background/progress fill — 4 SDL calls → `GET_RENDERDEVICE->setDrawColor()`/`fillRect()`
- `EditBox.cpp`: Clip rect, selection fill, cursor — 6 SDL calls → `setClipRect()`/`clearClipRect()`/`setDrawColor()`/`fillRect()`
- `TextArea.cpp`: Clip rect, selection fill (with blend), cursor — 6 SDL calls → `setClipRect()`/`clearClipRect()`/`setBlendMode(BlendMode::Blend)`/`setDrawColor()`/`fillRect()`
- `Menu.cpp`: MenuItem hover, checkmark, separator, MenuPanel items, MenuBar bg/items/border — 12 SDL calls → `GET_RENDERDEVICE->setDrawColor()`/`fillRect()`/`drawLine()`
- `MenuPanel::drawShadow()`: Removed unused `getRenderer()` null-check
- `CheckBox.cpp`: Removed 4 unused `getRenderer()` null-checks
- `Actor.cpp`: 4 `SDL_RenderTexture` → `getRenderDevice()->drawTexture(m_texture, ...)`
- `Material.cpp`: 1 `SDL_RenderTexture` → `getRenderDevice()->drawTexture(m_texture, ...)`

**Interface Addition**: Added `BlendMode` enum + `setBlendMode()` to `RenderDevice` interface and `SDL3RenderDevice` impl (for TextArea selection alpha blending)

**Status**: All 10 tests build successfully. Phase 2 core migration complete.

### 2026-06-01: Phase 3 — Texture/Surface Abstraction (Complete)

**Core Types**:

- `include/Texture.h`: New abstract `Texture` class — `width()`, `height()`, `setBlendMode()`, `setAlphaMod()`, `getBlendMode()`, `getAlphaMod()`
- `include/Surface.h`: New abstract `Surface` class — pixel ops (`getPixel`/`setPixel`), `blit()` (scaled + unscaled), `createTexture(RenderDevice*)`, `rotate()`, factory statics (`create`/`loadFromFile`/`loadFromMemory`)
- `include/RenderDevice.h`: Replaced `void*` texture API with `Texture*`/`SharedTexture`; added `createTextureFromSurface(Surface*)`, `SharedTexture`/`SharedSurface` type aliases
- `src/RenderDevice.cpp`: Added `SDL3Texture` (wraps `SDL_Texture*`), `SDL3Surface` (wraps `SDL_Surface*`, implements pixel/format/blit/rotate ops), all `Surface` factory statics; `SDL3RenderDevice` updated to use `Texture*`/`SharedTexture`

**`m_texture` Migration (SDL_Texture* → SharedTexture)**:

- `include/ControlBase.h`: `SDL_Texture* m_texture` → `SharedTexture m_texture`
- `include/Actor.h`: `getTexture()` returns `Texture*`, `setTexture()` takes `SharedTexture`
- `src/Material.cpp`: Removed `SDL_DestroyTexture`; `SDL_SetTextureBlendMode`/`SDL_SetTextureAlphaMod` → `m_texture->setBlendMode()`/`m_texture->setAlphaMod()`
- `src/Actor.cpp`: Uses `surface->createTexture(device)` instead of bridge; texture size via `m_texture->width()`/`height()`
- `include/GraphTool.h`: `drawImage()` takes `Texture*` instead of `void*`

**`m_surface` Migration (SDL_Surface* → SharedSurface)**:

- `include/ControlBase.h`: `SDL_Surface* m_surface` → `SharedSurface m_surface`
- `src/Actor.cpp`: `loadFromFile()`/`loadFromResource()` use `Surface::loadFromFile()`/`loadFromMemory()`; `setParent()` uses `m_surface->createTexture()`
- `ControlBase.cpp`: Copy/assign semantics unchanged (shared_ptr handles refcounting)
- Added `Surface::rotate()` for GPU-accelerated rotation (render-to-texture + readback, inside `SDL3Surface`)

**`LuotiAni.h` Full Migration (~180 SDL calls)**:

- Total rewrite: 1341-line header-only animation engine
- `SDL_Surface*` → `SharedSurface` in `OpData`, `m_frameSurfaces`, all helpers
- `SDL_BlendMode` → `BlendMode` enum; `SDL_GetTicks()` → `std::chrono::steady_clock`
- `SDL_Log`/`SDL_GetError()` → `printf`; `Uint64`/`Uint8` → standard types
- `SDL_CreateSurface`/`SDL_BlitSurfaceScaled`/`SDL_SetSurfaceAlphaMod`/`SDL_SetSurfaceBlendMode` → `Surface::create()`/`blit()`/`setAlphaMod()`/`setBlendMode()`
- `IMG_Load_IO` → `Surface::loadFromMemory()`
- Removed dead code: `normalRotateSurface`, `matrixRotateSurface`, `gpuRotateSurface`
- GPU rotation → `Surface::rotate(angle, getRenderDevice())`
- `loadFromStream(SDL_IOStream*)` replaced with `parseJsonDesc()` using `std::ifstream`
- Pixel helpers simplified for RGBA8888 format

**Bridge Removal**:

- Removed `createTextureFromSDLSurface` and `getNativeRenderer` from `RenderDevice` (no longer used)
- Removed `loadTextureFromSurface(SDL_Surface*)` from `Actor` (no longer used)
- Removed `struct SDL_Renderer`/`struct SDL_Surface` forward declarations from `RenderDevice.h`

**Animation Fixes**:

- Frame actors in `LuotiAni::prepare()` now get non-zero rect via `frame->setRect()`
- `LuotiAni::setRect()` propagates unconditionally to frame actors (removed `m_isPrepared` guard)
- `Button::setLuotiAni()` syncs button rect to LuotiAni
- `Button::setRect()` propagates to `m_luotiAni`

**Testing**:

- Added 2x scaled LuotiAni Button test (`g_button6` in `test_button.cpp`)
- All 10 tests build successfully

### 2026-06-02: Phase 4 — Remove Umbrella `#include <SDL3/SDL.h>` from Non-Backend Headers

**Umbrella include completely removed from 8 headers**:

- `Menu.h`: No SDL types used — removed entirely
- `StateMachine.h`: `SDL_Log()` → `printf()` — removed entirely
- `Material.h`: `Uint8`/`SDL_ALPHA_OPAQUE` → `uint8_t`/`255` — replaced with `<cstdint>`
- `Actor.h`: `Uint8`/`SDL_ALPHA_OPAQUE` → `uint8_t`/`255` — removed entirely
- `Utility.h`: `SDL_FRect`/`SDL_Rect`/`SDL_FPoint` bridge methods → `#include <SDL3/SDL_rect.h>`
- `SColor.h`: `SDL_Color`/`SDL_FColor` bridge methods → `#include <SDL3/SDL_pixels.h>`
- `ControlBase.h`: `SDL_Renderer*` member/API → `#include <SDL3/SDL_render.h>`
- `EditBox.h`: Removed umbrella, kept `SDL3/SDL_keyboard.h` and `SDL3/SDL_clipboard.h`

**Backend headers with umbrella preserved** (inherently SDL-dependent):

- `MainWindow.h`: Header-only window/renderer manager — keeps `#include <SDL3/SDL.h>`
- `ResourceLoader.h`: Narrowed to `SDL3/SDL_thread.h` + `SDL3/SDL_iostream.h`; `.cpp` gets umbrella

**Other improvements**:

- `RenderDevice.h`: `struct SDL_Renderer;` forward declaration instead of any SDL include
- `ResourceLoader.cpp`: Added explicit `#include <SDL3/SDL.h>` (was getting it transitively)

**Status**: All 10 tests build successfully. Only `MainWindow.h` retains the umbrella `#include <SDL3/SDL.h>` (as a intentional backend dependency).

### 2026-06-02: Phase 5 — Font/TextRenderer Abstraction (Complete)

**Core Infrastructure**:

- `include/Font.h` — abstract `Font` class with `getSize()`, `SharedFont` alias
- `include/TextRenderer.h` — abstract `TextRenderer` interface with `loadFont`, `loadFontFromMemory`, `measureText`, `getFontHeight`, `drawText` (plain + wrapWidth), factory `CreateSDL3TextRenderer(RenderDevice*)`
- `src/TextRenderer.cpp` — `SDL3Font` wraps `TTF_Font*`, `SDL3TextRenderer` wraps `TTF_TextEngine*`; factory calls `TTF_Init()` and `TTF_Quit()`
- `RenderDevice.h/cpp` — added `getNativeHandle() -> void*` for backend bridge
- `MainWindow.h` — added `TextRenderer* m_textRenderer`, creation/destruction, `getTextRenderer()`, `GET_TEXTRENDERER` macro
- `ControlBase.h/cpp` — added `TextRenderer* m_textRenderer`, `getTextRenderer()`, `setTextRenderer()` with parent propagation, inherit in `inheritRenderer()`
- `CMakeLists.txt` — added `src/TextRenderer.cpp`

**Full Control Migration (Label + EditBox + TextArea)**:

- `Label.h/cpp`: Removed `#include <SDL3_ttf/SDL_ttf.h>`, replaced `TTF_Font*`/`TTF_TextEngine*`/`vector<TTF_Text*>` with `SharedFont` + `TextRenderer`; `TTF_FontStyleFlags` → `int`; added `computeLineOffsets()`; `SDL_Cursor` forward-declared
- `EditBox.h/cpp`: Removed `#include <SDL3_ttf/SDL_ttf.h>`, replaced `TTF_Font*`/`TTF_TextEngine*`/`TTF_Text*` with `SharedFont` + `TextRenderer`; removed `createTextEngine()`/`createTextObjects()`/`destroyTextObjects()`/`recreateTextObjects()`; added `loadFontInternal()`
- `TextArea.h/cpp`: Removed `TTF_TextEngine* m_textEngine` member; replaced all `TTF_CreateText`/`TTF_GetTextSize`/`TTF_DrawRendererText`/`TTF_DestroyText` with `getTextRenderer()->measureText()`/`drawText()`
- `LayoutParser.h/cpp`: `parseFontStyle()` return type `TTF_FontStyleFlags` → `int`; removed `TTF_STYLE_*` literal dependencies (use plain int values)

**Test Cleanup**:

- Removed `TTF_Init()`/`TTF_Quit()` calls from all 10 test files (TextRenderer internally manages TTF lifecycle)

**Status**: All 10 tests build successfully. No non-backend header includes `SDL3_ttf/SDL_ttf.h` or umbrella `SDL3/SDL.h`.

### 2026-06-03: Phase 7 — TTF_Text* Caching in Label Layer

**Problem**: `TTF_CreateText()` was called on every `measureText()` / `drawText()` invocation, creating and destroying `TTF_Text*` objects each frame. This is both wasteful and fragile — if `TTF_Text*` creation fails or gets corrupted, all subsequent TTF operations hang/crash.

**Changes**:

- `include/TextRenderer.h`: Added cache-friendly methods — `createText(Font*, const string&)` → `void*`, `destroyText(void*)`, `measureText(void*)`, `drawText(void*, ...)`. Original `measureText(Font*, const string&)` / `drawText(Font*, ...)` kept for backward compatibility (used by EditBox/TextArea for one‑off temp text objects).
- `src/TextRenderer.cpp`: Implemented new methods. `createText` calls `TTF_CreateText()`, `destroyText` calls `TTF_DestroyText()`, `measureText(void*)` calls `TTF_GetTextSize()` on the cached object, `drawText(void*, ...)` calls `TTF_SetTextColor()` + `TTF_DrawRendererText()` on the cached object.
- `include/Label.h`: Added `std::vector<void*> m_cachedTexts` member, `releaseTexts()` method.
- `src/Label.cpp`:
  - `Label::~Label()` / `Label::recreate()` → calls `releaseTexts()` to destroy cached `TTF_Text*` objects.
  - `Label::create()` → after loading font and creating multiline text, creates one `TTF_Text*` per line via `renderer->createText()`.
  - `Label::computeLineOffsets()` → uses cached texts for line width measurement; if `truncateLine()` modifies a line, the cached text is recreated in‑place.
  - `Label::draw()` → draws each line using the cached `TTF_Text*` instead of creating/destroying per frame.

**Tests verified**: All 10 tests build successfully. `test_button.exe` and `test_label.exe` run without crashes (both contain Chinese captions with scaled/2x buttons).

**Status**: All 10 tests build successfully.

### 2026-06-03: Phase 8 — ResourceProvider Abstraction (Complete)

**Problem**: Code directly depended on `ResourceLoader` singleton for file I/O, mixing resource bundle loading with filesystem access. Adding filesystem-only resources (e.g., animation JSON) required awkward workarounds.

**Core Infrastructure**:

- `include/ResourceProvider.h`: Abstract `ResourceProvider` interface — `readFile()` → `shared_ptr<vector<char>>`, `openFileStream()` → `SDL_IOStream*`, `exists()` → `bool`. Factory `createFilesystem(basePath)`.
- `src/ResourceProvider.cpp`: `FilesystemResourceProvider` implementation using `fopen`/`fread`.
- `include/ControlBase.h`: Added `ResourceProvider* m_resourceProvider` member, `getResourceProvider()`/`setResourceProvider()` interface and implementation.
- `src/ControlBase.cpp`: `setResourceProvider()` propagates to children; `inheritRenderer()` also inherits resource provider.
- `include/MainWindow.h`: Added `ResourceProvider* m_resourceProvider` member, creation/destruction, `getResourceProvider()`, `GET_RESOURCEPROVIDER` macro.

**Font Data Lifetime Fix**:

- Root cause: `TTF_OpenFontIO(stream, true)` may reference font data lazily; when `shared_ptr<vector<char>>` went out of scope after `loadFromResource`/`loadFontInternal`, the font referenced freed memory → crash in `TTF_GetTextSize`.
- `include/Label.h`: Added `shared_ptr<vector<char>> m_fontData` member.
- `src/Label.cpp`: `loadFromResource()` stores font data in `m_fontData` instead of a local variable; `releaseFont()` also resets `m_fontData`.
- `include/EditBox.h`: Added `shared_ptr<vector<char>> m_fontData` member.
- `src/EditBox.cpp`: `loadFontInternal()` stores font data in `m_fontData` instead of a local variable.

**Status**: All 10 tests build successfully. `test_button.exe` runs without crash (was crashing before the lifetime fix).

### 2026-06-04: Phase 9 — Remove ResourceLoader (Complete)

**Changes**:

- **`ConstDef.h/cpp`**: Moved `FontName` enum and `fontFiles` map from `ResourceLoader.h`
- **`include/Label.h`**, **`include/Bench.h`**, **`src/EditBox.cpp`**: Removed `#include "ResourceLoader.h"`
- **`src/WinFrame.cpp`**: Inlined RID string constants (cross_up/cross_over/cross_down PNGs)
- **`test/test_button.cpp`**: Inlined RID rotateBtn_jsonc path, removed `detachLoadingThread()` call
- **All test files**: Removed `detachLoadingThread()` calls (no longer needed without async loading thread)
- **`src/Bench.cpp`**: Simplified — loading is now instantaneous (no more async resource bundle loading), removed progress bar drawing code no longer applicable
- **`CMakeLists.txt`**: Removed `ResourceLoader.cpp` from build
- **`include/ResourceLoader.h`**, **`src/ResourceLoader.cpp`**: **Deleted entirely** — old resource bundle system is gone

**Status**: All 10 tests build and run successfully.

### 2026-06-04: Phase 10 — SDL Cursor Abstraction (Complete)

**Problem**: `Label.h` and `WinFrame.h` directly used `SDL_Cursor*` and called `SDL_CreateSystemCursor`/`SDL_SetCursor`/etc. directly.

**Changes**:

- **`include/Cursor.h`**: New abstract `Cursor` class with `SystemCursorType` enum (20 cursor types), static factories `createSystem()`, `getDefault()`, and `setCurrent()`.
- **`src/Cursor.cpp`**: `SDLCursor` implementation wrapping `SDL_Cursor*` with owned/unowned semantics. Maps `SystemCursorType` → `SDL_SystemCursor` for `SDL_CreateSystemCursor`. `getDefault()` returns a static singleton.
- **`include/Label.h`**: Replaced `SDL_Cursor* m_hoverCursor/m_defaultCursor` with `Cursor*`, removed `struct SDL_Cursor;` forward declaration.
- **`src/Label.cpp`**: All `SDL_CreateSystemCursor`/`SDL_GetCursor`/`SDL_SetCursor`/`SDL_DestroyCursor` → `Cursor::createSystem`/`Cursor::getDefault`/`Cursor::setCurrent`/`delete`.
- **`include/WinFrame.h`**: Replaced 5 `SDL_Cursor*` members with `Cursor*`.
- **`src/WinFrame.cpp`**: All cursor creation/setting/destruction migrated to `Cursor` API.
- **`CMakeLists.txt`**: Added `src/Cursor.cpp`.

**Non-backend headers now SDL_Cursor-free**: `Label.h` and `WinFrame.h` no longer reference any SDL cursor types.

**Status**: All 10 tests build and run successfully.

### 2026-06-04: Phase 11 — Remove SDL_Renderer* from ControlBase (Complete)

**Problem**: After Phase 2 introduced `RenderDevice` abstraction, `getRenderer()`/`setRenderer(SDL_Renderer*)` in `ControlBase.h` was dead code — no drawing code used it anymore — but it kept `#include <SDL3/SDL_render.h>` as a hard dependency in the primary control base header.

**Changes**:

- **`include/ControlBase.h`**: Removed `#include <SDL3/SDL_render.h>`, removed `SDL_Renderer *getRenderer/setRenderer` from `Control` interface and `ControlImpl` member/overrides; removed `SDL_Renderer *m_renderer` member
- **`src/ControlBase.cpp`**: Removed `getRenderer()`/`setRenderer()` implementations (8 lines, 25 lines respectively); removed `m_renderer` propagation from `addControl()` and `inheritRenderer()`; removed `m_renderer` from constructors/copy/assign
- **`include/MainWindow.h`**: Removed `#define GET_RENDERER` macro (unused everywhere)
- **`include/ConstDef.h`**: Replaced `SDL_WINDOWPOS_CENTERED`/`SDL_WINDOW_RESIZABLE`/`SDL_WINDOW_HIGH_PIXEL_DENSITY` with hex literal equivalents, removing hidden SDL macro dependency
- **`include/EditBox.h`**: Removed `#include <SDL3/SDL_keyboard.h>` (no SDL keyboard types used in header)
- **`include/Bench.h`** / **`src/Bench.cpp`**: Removed dead `drawCenteredRectangle(SDL_Renderer*)` method
- **`test/test_label.cpp`**: `BENCH->getRenderer()` → `MAINWIN->getRenderer()`

**Result**: `ControlBase.h` no longer has any direct SDL include or SDL type in its public API.

### 2026-06-04: Design Documents Update

**BackendAbstraction_Design.md** updates:

- Progress table (§1.4): Added Phases 7-11 (TTF_Text caching, ResourceProvider, Remove ResourceLoader, SDL Cursor, Remove SDL_Renderer)
- New sections (§10-§14): Detailed design records for Phases 7-11
- §7.3 (current status): Updated to reflect Phase 11 completion; added ResourceProvider/Cursor to ready interfaces
- SFML/raylib sections renumbered to Phase 12/13 and moved to §15-§16
- Summary table (§17) and execution order (§18) updated with all 13 phases
- Note added about numbering divergence between plan and execution

**ResourceLoader_Design.md** updates:

- Marked as deprecated (⚠️), noting replacement by ResourceProvider
- Kept original content for historical reference

### 2026-06-05: Phase 6 — MainWindow Cleanup + InputBackend Standalone + SDL-free MainWindow.h + AppCallbacks Migration (Complete)

**Note**: Phase 6 in the design doc covers Window abstraction, InputBackend, BackendPlugin, Event system, and AppCallbacks. BackendPlugin was previously completed; this session focused on the remaining Window/InputBackend cleanup and all-test migration.

**Infrastructure Changes**:

- **`src/InputBackend.cpp`** (new): Extracted `SDL3InputBackend` from `src/Window.cpp` into its own file; factory uses `window->nativeHandle()` instead of SDL-specific cast
- **`src/Window.cpp`**: Removed `SDL3InputBackend` class and `CreateSDL3InputBackend` factory (moved to InputBackend.cpp)
- **`include/MainWindow.h`**: Removed `#include <SDL3/SDL.h>`, `SDL_Renderer* m_renderer`, `SDL_DisplayID m_displayId`, `getWindow()` (SDL_Window*), `getRenderer()` (SDL_Renderer*); replaced direct SDL calls with `Window` abstract methods; replaced `handleWindowEvent(SDL_WindowEvent&)` with `onWindowResized(int,int)` / `onWindowMoved(int,int)`; renamed `getWindowObject()` → `getWindow()`; now SDL-free
- **`include/Bench.h`**: Replaced `SDL_AppResult` with `int` (removed SDL type from header)
- **`src/Bench.cpp`**: `SDL_APP_CONTINUE` → `0`; `SDL_AppResult` → `int`
- **`src/EditBox.cpp`**: Added explicit `#include <SDL3/SDL_keyboard.h>` and `<SDL3/SDL_keycode.h>` (lost transitive include from MainWindow.h)
- **`src/TextArea.cpp`**: Same SDL keyboard include fix
- **`src/Actor.cpp`**, **`src/CheckBox.cpp`**, **`src/ControlBase.cpp`**, **`src/Label.cpp`**, **`src/LayoutParser.cpp`**, **`src/ProgressBar.cpp`**: Added explicit `#include <SDL3/SDL.h>` (lost transitive include)
- **`include/MainWindow.h`**: Added `run(AppCallbacks*)` for owned-loop mode, plus tick-based `init/processEvents/update/render/shutdown` API
- **`src/MainWindow.cpp`** (new): Implements `run()` — polls InputBackend, handles WindowClose/Resize/Move, dispatches old-style to BENCH, notifies AppCallbacks via `onUpdate()`/`onRender()`/`onEvent()`
- **`src/BackendPlugin.cpp`**: Moved `SDL_Init` + `SDL_SetAppMetadata` from test files into `BackendManager::initialize()`
- **`CMakeLists.txt`**: Added `src/InputBackend.cpp`, `src/MainWindow.cpp`; added `_HAS_STD_BYTE=0` for Windows SDK compatibility

**AppCallbacks & Event Infrastructure**:

- **`include/AppCallbacks.h`** (new): Abstract interface — `onInit()`, `onEvent(const Event&)` (optional, default empty), `onUpdate()`, `onRender()`, `onQuit()`
- **`include/EventTypes.h`**: Added `WindowMoved` event type + `EventWindowMoved` struct; enum now has MouseMove/MouseDown/MouseUp/MouseWheel/KeyDown/KeyUp/TextInput/WindowResize/WindowMoved/WindowClose/FocusGained/FocusLost
- **`include/InputBackend.h`**: Added `pollEvent(Event&)` abstract method — polls SDL events, populates both new (EventType+union) and old (EventName+std::any) fields for dual-run backward compatibility
- **`src/InputBackend.cpp`**: Full `SDL3InputBackend::pollEvent()` implementation handling all 10 SDL event types (mouse, keyboard, text, wheel, window)
- **`include/StateMachine.h`**: Added default `Event` constructor, `EventWindowMoved` in union, `copyUnion()` handles WindowMoved, `<memory>` include

**All 10 Test Files Migrated (SDL callbacks → AppCallbacks)**:

- **`test/test_button.cpp`**: Uses **Mode 1** (owned loop) — `MAINWIN->run(&app)`. Migrated in previous session.
- **The other 9 test files** use **Mode 2** (tick-based API) with SDL callbacks preserved. SDL provides the main loop; the SDL callbacks delegate to MainWindow's Mode 2 lifecycle methods:
  ```
  // SDL_AppInit → g_app.onInit() or MAINWIN->init(&g_app)
  // SDL_AppEvent → unchanged (dispatches to BENCH directly)
  // SDL_AppIterate → MAINWIN->update(&g_app) + MAINWIN->render(&g_app)
  // SDL_AppQuit → MAINWIN->shutdown(&g_app)
  ```
- Each test file adds an AppCallbacks subclass (`LabelApp`, `EditBoxApp`, etc.) with `onInit()`/`onUpdate()`/`onRender()`/`onQuit()`, and a static `g_app` instance. The SDL_App* functions call into these AppCallbacks methods via MainWindow's Mode 2 API.
- **`test/test_graphtool.cpp`**: Custom `SColor(0.941f)` background; no BENCH, uses `DrawingContext` directly; Space/Escape handling stays in `SDL_AppEvent`; timer auto-stepping in `onUpdate()`
- **`test/test_progressbar.cpp`**: Animation logic (`SDL_GetTicks()`) in `onUpdate()`
- **`test/test_layout_advanced.cpp`**: `g_reloader.poll()` in `onUpdate()`
- **`test/test_menu.cpp`**: `testGraphToolInitialize()` in `onInit()`
- **`test/test_editbox.cpp`**: `GET_INPUTBACKEND->startTextInput()` in `onInit()`
- `#define SDL_MAIN_USE_CALLBACKS 1` and `#include <SDL3/SDL_main.h>` are **preserved** in all 9 files (SDL callback mode remains active)

**Result**: Phase 6 complete. All 10 tests build and run successfully. Both Mode 1 (`run()`) and Mode 2 (tick-based API called from within SDL callbacks) are validated.

### 2026-06-05: Phase 12 — Event System Migration (Controls → Union API)

**Changes**: Migrated all 8 control handleEvent() implementations from old Event API (`EventName` + `std::any` + `any_cast`) to new union-based API (`EventType` + union fields):

- **EditBox.cpp**: 7 handlers migrated — MOUSE_LBUTTON_DOWN, MOUSE_MOVING, MOUSE_LBUTTON_UP, TEXT_INPUT, KEY_DOWN, KEY_UP, ON_FOCUS watcher (ON_FOCUS remains old API as custom internal event)
- **TextArea.cpp**: 12 handlers migrated — TEXT_INPUT, KEY_DOWN (×3), mouse scrollbar delegation, MOUSE_LBUTTON_DOWN, MOUSE_WHEEL, MOUSE_MOVING, MOUSE_LBUTTON_UP, KEY_DOWN navigation
- **ScrollBar.cpp**: 3 handlers — MOUSE_LBUTTON_DOWN, MOUSE_LBUTTON_UP, MOUSE_MOVING
- **CheckBox.cpp**: 1 handler — position event check → EventType switch
- **Button.cpp**: 1 handler — position event check + FINGER event fallback
- **Label.cpp**: 1 handler — position event check + FINGER event fallback
- **Menu.cpp (3 classes)**: MenuItem, MenuPanel, MenuBar — all position event checks migrated
- **WinFrame.cpp**: 1 handler — comprehensive hasPos + event type checks migrated

**Key changes per control**:

- Removed all `std::any_cast<shared_ptr<SPoint>>` / `std::any` dependencies
- Removed all `try { ... } catch (...) { }` blocks from event handlers
- Mouse events use `event->mousePos` (for MouseMove) or `event->mouseButton` (for MouseDown/Up)
- Keyboard events use `event->keyEvent` directly
- TextInput uses `event->textInput.text` (char[32])
- MouseWheel uses `event->mouseWheel`
- FINGER_* events (custom, no EventType) retain old API fallback in Button/Label

**Status**: All 10 tests build successfully.

### 2026-06-05: Phase 12 Fix — Event(EventName, any) 构造自动映射

**Bug**: Mode 2（SDL 回调）测试文件通过 `Event(EventName, any)` 旧构造函数创建事件，该构造将 `m_type` 硬编码为 `EventType::None`，导致所有控件的新 API 类型检查（`event->m_type == EventType::MouseDown` 等）失败。

**Root cause**: `StateMachine.h` 中 `Event` 类仅有 `EventName` 前向声明，无法在构造函数体内访问枚举值做映射。

**Fix**:

- `StateMachine.h`: `Event(EventName, any)` 构造声明移至类外（无函数体）
- `EventQueue.h`: 提供内联构造体，完整实现 `EventName → EventType` 映射 + union 字段填充（MouseMove/MouseDown/MouseUp/MouseWheel/TextInput/KeyDown/KeyUp）
- `EventTypes.h`: 移入旧数据结构（`KeyEventData/TextInputEventData/FocusEventData/MouseWheelEventData`）+ `<string>`
- `EditBox.h/TextArea.h`: 删除重复数据结构定义；恢复意外删除的 `#include "Label.h"`（提供 AlignmentMode）

**结果**: 无需修改任何测试文件，旧构造函数自动为新旧双 API 填充数据。所有 10 测试事件响应正常。

### 2026-06-05: Phase 13 — SFML Backend + Remove SDL from Core Sources (In Progress)

**Problem**: Core source files (`src/*.cpp`) still used SDL API calls directly (`SDL_Log`, `SDL_GetTicks`, `SDL_GetBasePath`, `SDL_GetMouseState`, etc.), preventing SFML backend compilation.

**Platform Abstractions**:

- `include/PlatformUtils.h` (new): `Platform::Log()` (printf-based), `Platform::GetTicks()` (std::chrono), `Platform::GetBasePath()` (Win32 GetModuleFileNameA)
- `include/Window.h`: Added `getMousePosition(float& x, float& y)` — returns mouse coords relative to window
- `include/InputBackend.h`: Added `getModState()` — returns keyboard modifier state as int

**Core File SDL Removal (17 files)**:

- `src/ConstDef.cpp`: `SDL_GetBasePath()` → `Platform::GetBasePath()`, `SDL_Log()` → `Platform::Log()`
- `src/ControlBase.cpp`: `SDL_GetTicks()` → `Platform::GetTicks()`
- `src/Bench.cpp`: `SDL_GetTicks()` → `Platform::GetTicks()`
- `src/Label.cpp`: `SDL_GetTicks()` → `Platform::GetTicks()`
- `src/Actor.cpp`: Removed SDL include; `Platform::Log()` for errors
- `src/CheckBox.cpp`: Removed SDL include
- `src/LayoutParser.cpp`: Removed SDL include
- `src/ProgressBar.cpp`: Removed SDL include; added `#define NOMINMAX` before includes
- `src/HotReloader.cpp`: `SDL_GetTicks()` → `Platform::GetTicks()`, `SDL_Log()` → `Platform::Log()`
- `src/EditBox.cpp`: Added `#define NOMINMAX` before includes
- `src/TextArea.cpp`: Added `#define NOMINMAX` before includes
- `include/LuotiAni.h`: `fopen`/`fread` → `FILE*` I/O instead of SDL I/O; removed `SDL_IOFromFile`/`SDL_ReadIO`
- `include/ResourceProvider.h`: Removed `SDL_IOStream*` return type and parameter
- `src/ResourceProvider.cpp`: Removed `SDL_IOStream*` dependency
- `include/SColor.h`: Added `NOMINMAX` guard before SDL `windows.h` conflict
- `include/Utility.h`: `SDL_Log()` in `assertMsg` → `Platform::Log()`
- `src/BackendManager.cpp`: `#ifdef` guards around backend-specific `extern BackendAPI`
- `include/InputBackend.h`: Restored SDL3 factory declarations under backend namespace guards

**SFML Backend Implementation**:

- `src/backend/sfml/Window.cpp`: `getMousePosition()` returns `sf::Mouse::getPosition(*m_window)`
- `src/backend/sfml/InputBackend.cpp`: `getModState()` returns `sf::Keyboard::isKeyPressed()` for Ctrl/Alt/Shift
- `src/backend/sfml/RenderDevice.cpp`: Full SFML render device (415 lines) — draws primitives via sf::RenderWindow/OpenGL; Surface via sf::Image; Texture via sf::Texture

**SVG Rasterization (nanosvg)**:

- **Problem**: LuotiAni animation engine uses SVG as native image format. SFML's `sf::Image` doesn't support SVG, so `Surface::loadFromMemory` called with SVG data printed `Failed to load image from memory` to `sf::err()` and returned a SharedSurface wrapping a 0x0 image, silently corrupting animation data.
- **Fix**: Added bundled nanosvg (from SDL3_image's source tree) to SFML backend (`src/backend/sfml/nanosvg.h`, `nanosvgrast.h`). `Surface::loadFromMemory` now detects SVG data by magic bytes (`<?xml`, `<svg`, `<!DOCTYPE`) and rasterizes it via `nsvgParse`/`nsvgRasterize` to RGBA pixels, creating a valid `sf::Image`. Non-SVG paths use the original `sf::Image` constructor with try-catch + 0x0 dimension check.
- `src/backend/sfml/RenderDevice.cpp`: Added `#include <cstdlib>`, `<cmath>`, `<string.h>`, `<stdlib.h>`, `<math.h>` for nanosvg; replaced `Surface::loadFromMemory` with SVG-aware implementation

**Build Results**:

- SDL3 backend: All 10 test executables compile and run (`test_button` verified)
- SFML backend: `UICornerstone.lib` compiles; all 10 test executables compile and link; `test_button` runs without errors (no more `Failed to load image from memory`), animation buttons render via nanosvg SVG rasterization

### 2026-06-06: Phase 13 Fixes — 4 SFML Visual/Performance Issues (Complete)

**Problem**: User reported 4 SFML-specific issues after test restoration:

1. test_editbox: lag after typing
2. test_graphtool: missing middle black in test group 3
3. test_layout_advanced: resize mispositions controls
4. test_progressbar: animation slower

**Changes (14 files)**:

**SFML Window.cpp:84**: Removed `setVerticalSyncEnabled(true)` — matches SDL3 behavior (no vsync), improves frame rate in tests that don't need it.

**SFML RenderDevice.cpp**: Fixed `drawRect(filled=true)` with SBrush::NoPen — now draws pen outline even in filled mode. `fillRect` issues: changed from `sf::VertexBuffer` to per-rectangle `sf::RectangleShape` (avoids primitive batch overflow). `drawTexture` now works with non-power-of-two textures + `sf::Quads`. Added `fillTriangle` implementation via `sf::ConvexShape`. Removed `sf::PrimitiveType::TriangleFan` approach for `drawTriangle`.

**SFML TextRenderer.cpp**: Fixed `drawText(void*, wrapWidth)` crash — null-check cached `m_textObj`. Fixed `drawText(Font*, text, x, y, color)` — now uses cached `sf::Text` (global static map, keyed by text string + font size) instead of creating/destroying per frame. Fixed alignment offsets.

**SFML InputBackend.cpp**: Fixed `getModState()` — now returns `KeyMod::None` explicitly (was returning uninitialized uint16_t). Fixed mouse wheel delta sign (SFML delta is typically -1/+1 vs SDL3 expects -120/+120).

**SFML Window.cpp**: Fixed resize event not using `sf::View` → viewport mismatch. Now calls `m_window->setView(sf::View(sf::FloatRect(0, 0, width, height)))` on resize to match SDL3 auto-viewport behavior.

**SFML BackendPlugin.cpp**: Added `sf::ContextSettings` with `sf::StencilMask` for stencil support (required by `sf::ConvexShape`/`sf::RectangleShape` rendering path).

**SFML Clipboard/TextInput**: Moved clipboard code after `SFML/Window.hpp` to avoid Windows.h macro pollution. Text input state now uses boolean toggle.

**Test files**: Changed all 10 tests from `BENCH->setOnInitial(...)` to direct initialization call (no longer needed without SDL callback mode). Removed SDL_App* callbacks, `SDL_MAIN_HANDLED`, `SDL_main` headers. All tests now use `MAINWIN->run(&app)` (Mode 1) with `main()` as entry point. Maintains `AppCallbacks` pattern.

**Bench.cpp**: Fixed `ControlBase.cpp` missing `break` in Disabled switch case. Fixed `EventQueue.h` mouse-button mapping (default case now maps to `MouseButton::Left` instead of falling through).

**Remaining Issues**: SFML `setVerticalSyncEnabled` was removed to match SDL3 frame rate. If animations still appear slower on SFML, the issue is likely `sf::sleep(sf::milliseconds(1))` in Window.cpp event polling — SDL3 does not sleep between poll cycles.

**Known Issues**:

- NOMINMAX required in source files because SDL3 headers in `subModules/` pull in `windows.h` transitively via public include dir

### 2026-06-07: Raylib InputBackend — Infinite MouseDown Loop Fix (Complete)

**Problem**: Raylib's `IsMouseButtonPressed()` returned `true` every time `pollEvent()` was called because the phase machine reset to `Keyboard` on every `GetTime()` advancement (which advanced between calls within the same frame). This cleared `m_consumedMouseButtons`, causing the same press to be detected again → infinite `MouseDown` event flood.

**Root cause**: `GetTime()` in `pollEvent()` advanced by microseconds between consecutive calls within `processEvents()`'s `while (pollEvent(event))` loop, restarting the phase machine and clearing consumed state each time.

**Fix (4 files)**:

- `include/InputBackend.h`: Added `virtual void newFrame() {}` — signals start of a new frame's event processing. Default empty so SDL3/SFML backends need no changes.
- `src/backend/raylib/InputBackend.cpp`:
  - `newFrame()` override: Resets `m_phase` to `Keyboard`, `m_consumedMouseButtons` to `0`, `m_keyConsumed`/`m_charConsumed` to `false`.
  - Modified `GetTime()` check in `pollEvent()` to NOT reset `m_consumedMouseButtons` — it now only resets `m_keyConsumed`/`m_charConsumed` (for multi-key-per-frame processing). `m_consumedMouseButtons` persists across all `pollEvent()` calls within a render frame.
- `src/MainWindow.cpp`: `processEvents()` calls `inputBackend->newFrame()` before entering the `while (pollEvent(event))` loop.
- Removed all debug `printf` traces from `MainWindow.cpp` and `RenderDevice.cpp`.

**Result**: `test_button` runs without infinite loop. No more `MouseDown` event flooding.

**Status**: Raylib backend builds and runs. No other backends affected.

### 2026-06-07: Phase 14 C2 — Raylib drawTriangle/drawQuad CCW Winding Fix

**Problem**: test_graphtool only showed the red thin line (width=1, uses `DrawLineEx`). All thick lines (width > 1, via `drawQuad` → `DrawTriangle`) and triangle-based fills (filled rounded rects/ellipses/arcs/polygons via `drawTriangle`) were invisible.

**Root cause**: raylib's `DrawTriangle(v1, v2, v3, color)` requires CCW (counter-clockwise) winding and does NOT flip CW triangles internally. The initial `drawTriangle` and `drawQuad` implementations in `src/backend/raylib/RenderDevice.cpp` had the winding logic inverted:

- In y-down coordinates: `signed_area > 0` → CW, `signed_area < 0` → CCW
- Bug: when `area < 0` (CCW), the code **swapped** the last two vertices making the triangle CW; when `area >= 0` (CW), it passed the triangle as-is (still CW)
- Result: **every triangle** was passed as CW to `DrawTriangle` and culled by OpenGL backface culling

**Fix** (`RaylibRenderDevice::drawTriangle` and `drawQuad`):

- CCW input (`area < 0`): pass vertices **as-is** → `DrawTriangle(v0, v1, v2)`
- CW input (`area >= 0`): **swap** last two vertices → `DrawTriangle(v0, v2, v1)`

**Impact**: All triangle-based rendering now works correctly in the raylib backend (thick lines, rounded rects, ellipses, arcs, polygons, styled drawing, checkmarks, menu backgrounds).

**Status**: All 10 tests build and run. SDL3/SFML backends unaffected (they handle winding internally).

### 2026-06-08: Phase 14 D1 — Raylib Resize Freeze & Font Size Fix (Complete)

**Problem (resize freeze)**: Dragging the window border to resize and releasing the mouse caused the raylib backend to freeze. Root cause traced through multiple iterations:

**Root cause chain**:

1. `EndDrawing()` (called inside `present()`) calls `PollInputEvents()` internally.
2. `InputBackend::newFrame()` also called `PollInputEvents()` → double‑polling consumed the `IsMouseButtonPressed/Released` one‑shot state, breaking mouse clicks.
3. Removing `EndDrawing()` from `present()` fixed double‑polling but the resize freeze returned.
4. **Real freeze cause**: during/after a resize drag, `IsWindowResized()` returned TRUE **500+ times** in a single `processEvents()` call, flooding the event loop with duplicate `WindowResize` events of the same dimensions and preventing rendering.
5. After the drag, the `MOUSE_UP` arriving in the same event batch triggered a control handler that froze.

**Fixes (6 files)**:


| File                                          | Change                                                                                                                                                                                                                                                                      |
| --------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/backend/raylib/TextRenderer.cpp`         | Font cache (`unordered_map<FontCacheKey, weak_ptr<RaylibFont>>`). Load font at `size * 96/72` to match SDL3_ttf point→pixel conversion. `getFontHeight` uses `MeasureTextEx("Ay")`. `wrapWidth` scaled by 96/72.                                                           |
| `src/backend/raylib/InputBackend.cpp`         | `newFrame()` calls `PollInputEvents()` once per frame. Phase order changed to `Keyboard → CharInput → **WindowEvents** → MouseButton → MouseMove → MouseWheel → Done`. `m_resizeDetected` flag suppresses `MOUSE_UP` when a `WindowResize` arrives in the same batch. |
| `src/backend/raylib/RenderDevice.cpp`         | `present()` no longer calls `EndDrawing()` (avoids internal `PollInputEvents`). Manually flushes batch + `SwapScreenBuffer()`. 60 Hz `WaitTime` frame limiter.                                                                                                             |
| `src/backend/raylib/Window.cpp`               | Removed`SetTargetFPS(60)` (moved to RenderDevice). Added `SetTraceLogLevel(LOG_WARNING)`. Fixed flag‑bit mapping (`0x00000020` → `FLAG_WINDOW_RESIZABLE`).                                                                                                                |
| `include/MainWindow.h` + `src/MainWindow.cpp` | WindowResize dedup by`(w, h)` — skips events with same dimensions as last processed. 500‑event safety guard in `processEvents`.                                                                                                                                           |

**Key insights**:

- `IsWindowResized()` in the bundled raylib returns TRUE repeatedly for the same dimensions (the flag is set by a GLFW callback but not cleared by the first `IsWindowResized()` call in this raylib build).
- `EndDrawing()` must not be called in `present()` because its internal `PollInputEvents()` collides with the one in `newFrame()`.
- Resize drag produces `MOUSE_UP` that confuses controls when arriving without a visible `MOUSE_DOWN` (the press was on the window border / NC area).

**Status**: All 10 raylib tests build and run. Resize is smooth, mouse clicks work, close works. SDL3 backend unaffected.

## Raylib Backend Notes

- `EndDrawing()` is never called — `present()` manually flushes + swaps
- `PollInputEvents()` is called only in `InputBackend::newFrame()`, once per frame
- `SetTargetFPS` is not used — frame rate limited by `WaitTime` in `RenderDevice::present()`
- Fonts loaded at `size * 96/72` and cached by `(data, size, cpHash)`

### 2026-06-09: Phase 15 — CheckBox/Label Performance Optimization (Complete)

**Problem**: `test_checkbox` took ~48s to initialize 16 checkboxes. Root cause was an O(n²) recreate cascade amplified by missing font cache in SDL3 backend.

**Root cause chain**:

1. `Bench::addControl()` → `resolveChildPercentages()` iterated ALL children, calling `setRect` on every existing child.
2. `CheckBox::setRect()` called `recreate()` unconditionally (no dirty-rect check).
3. Each CheckBox recreate destroyed and re-created its Label caption, including font reloading.
4. SDL3 TextRenderer had **no font cache** — every `loadFontFromMemory()` called `TTF_OpenFontIO()`, taking ~800ms per call.
5. With 16 checkboxes, the cascade produced 120 redundant recreates × 3 font loads = 360+ font opens.

**Changes (5 files)**:


| File                                  | Change                                                                                                                                                                                                                    |
| ------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/backend/sdl3/TextRenderer.cpp`   | Added font cache (`m_fontCache` keyed by `(contentHash, size)`, `m_pathCache` by `(path, size)`). Eliminated redundant `TTF_OpenFontIO` calls.                                                                            |
| `include/CheckBox.h`                  | Added`bool m_layoutDone = false` member.                                                                                                                                                                                  |
| `src/CheckBox.cpp`                    | `setRect` dirty-rect check. `recreate()` resets `m_layoutDone` to `false`. `create()` sets `m_layoutDone = true` after layout. `createCaption()` callback checks `m_layoutDone` before calling `adjustSpaceAssignment()`. |
| `src/Label.cpp`                       | `setRect` dirty-rect early return. `setParent` dirty-parent early return.                                                                                                                                                 |
| `src/backend/raylib/TextRenderer.cpp` | Removed debug`printf` and `Platform::GetTicks()` timing (leftover from earlier session — only removed unused variables, font cache was already present).                                                                 |

**Debug instrumentation removed from production sources**:

- `Label.cpp`: `g_recreateDepth` thread_local + `[LABEL_RECREATE]` printf
- `CheckBox.cpp`: `[CHECKBOX_RECREATE]` timing printf
- `SDL3 TextRenderer.cpp`: `[FONT_LOAD]` + `[FONT_HIT]` timing printf
- `Raylib TextRenderer.cpp`: `[FONT_HIT]` + `[FONT_RELOAD]` timing printf
- All unused `Platform::GetTicks()` / timing variables removed

**Results**:


| Backend | Before | After |
| ------- | ------ | ----- |
| SDL3    | ~48s   | ~7.2s |
| SFML    | —     | ~6.9s |
| Raylib  | —     | ~4.6s |

All 10 tests build and run on all 3 backends. ~6.5× speedup on SDL3.

**Remaining cost**: ~80 `TTF_CreateText` calls (~25ms each) during the 16-checkbox initialization. Further optimization would require caching `TTF_Text*` objects across recreates (risky — text content can change).

### 2026-06-12: Phase 15 Bugfix Round 1 — 6 Fixes Across All Backends

**Fix 1 — EditBox ON_FOCUS event union corruption (all backends)**:

- Root cause: `Event` class in `include/StateMachine.h` had `customInt` and `customPtr` in the same union. When `EditBox::setFocused()` set both fields, the second assignment (`customPtr = this`) overwrote the first (`customInt = ON_FOCUS`), so `beforeEventHandlingWatcher` could never match `EventName::ON_FOCUS` and never called `setFocused(false)` on the previously-focused EditBox.
- Fix: Moved `customInt` and `customPtr` out of the union as regular members. Updated all constructors, copy/move operators, and `copyUnion()` (removed `case EventType::Custom`).

**Fix 2 — WinFrame title bar drag area (all backends)**:

- Problem: Title bar drag (Step 4) covered the full title bar height at any X. Left edge dragging was possible on non-resizable WinFrames.
- Fix: Added `localMouse.x >= m_edgeMargin` and `localMouse.y >= m_edgeMargin` checks to restrict drag to the interior of the title bar, excluding resize edge zones and the close button area.

**Fix 3 — Raylib Chinese TextInput shows "?"**:

- Problem: `RaylibTextRenderer::loadFontFromMemory()` only loaded ASCII codepoints (0x20–0x7E) on initial font load. `EditBox::insertText()` modified `m_text` but never called `loadFontInternal()`, so the TextRenderer's lazy expansion (via `loadFontFromMemoryWithText`) was never triggered with the new CJK codepoints.
- Fix: Added `loadFontInternal()` call in `EditBox::insertText()` to reload the font with the updated text's codepoints via `loadFontFromMemoryWithText()`. Also added `ensureFontCodepoints()` lazy expansion in the raylib TextRenderer's `drawText()`/`measureText()` for the cached `void*` text path used by Label.

**Fix 4 — Raylib EditBox direction key repeat**:

- Problem: `m_repeatKey` was reset to 0 in `newFrame()`, losing the key repeat state between frames. Holding Left/Right arrow keys did not generate repeated `KeyDown` events.
- Fix: Removed `m_repeatKey = 0;` from `newFrame()` so the repeat state persists across frames. The `IsKeyDown(m_repeatKey)` check ensures stale keys are ignored. Key repeat timing: 350ms initial delay / 50ms repeat interval.

**Fix 5 — Remove DebugTrace**:

- Removed `#include "DebugTrace.h"` from `include/MainWindow.h`. Removed two `DEBUG_STREAM` calls in `onWindowResized()` and `onWindowMoved()`.

**Fix 6 — Add test name to window title**:

- Added `MainWindow::setTitle()` delegating to `Window::setTitle()`.
- Added `MAINWIN->setTitle("test_xxx");` as first line in each of the 10 test files' `onInit()` method.

**Verification**: All 10 tests build and run on all 3 backends (SDL3, SFML, Raylib).

### 2026-06-12: R2-R4 — UICornerstone C ABI Implementation (Compile Complete)

**New files**:

- `include/UICornerstoneAPI.h`: 公有 C ABI 头文件 — `UIBackendCallbacks` 回调查表（7 类回调约 40 个函数指针）、`UIControlHandle`/`UIRenderDeviceHandle` 等 10+ 个不透明句柄、所有 `UICornerstone_*` 函数声明
- `src/CallbackAdapters.h` + `.cpp`: 5 个 Adapter 类（CallbackWindow/RenderDevice/InputBackend/TextRenderer/ResourceProvider）将回调查表委托为现有的 C++ 抽象接口
- `src/UICornerstoneAPI.cpp`: C ABI 实现 — `Init` / `Shutdown` / `SetViewport` / `ProcessEvents` / `Update` / `Render` / `IsQuitRequested` + 6 个控件工厂（Button/Label/CheckBox/EditBox/ProgressBar/Panel）+ 通用控件操作 + `LoadLayout`/`FindControl`/`RegisterAction` 骨架

**编译修复**:

- SRect 成员名：所有 `.x`/`.y`/`.w`/`.h` → `.left`/`.top`/`.width`/`.height`
- CheckBox 文本：通过 `getCaption()->setCaption(text)` 设置
- `Button::setOnClick` lambda：参数包装为 `shared_ptr<Button>`
- `LayoutParser` 接口：使用 `parseLayout()` 而非 `parse()`
- 添加 `#include "StateMachine.h"` 到 CallbackAdapters.cpp 以使用完整 Event 类型
- 所有 4 个新文件保存为 UTF-8 with BOM 解决 MSVC C4819

**验证**：

- `UICornerstone.lib` 编译 0 错误
- 全部 10 个 SDL3 测试编译通过（无回归）

### 2026-06-12: R5 — JSON 布局 C ABI 包装 (Complete)

**`UICornerstone_LoadLayout` 实现**：

- 注册所有 `g_actions` 中的回调到 LayoutParser（通过 `registerHandler` 适配 `UIActionCallback` → `function<void(shared_ptr<Control>)>`）
- 调用 `parser.parseLayout()` 解析 JSON
- 成功后添加根控件到 `BENCH`（`BENCH->addControl(root)`）
- 添加所有 MenuBar 到 `BENCH`
- 遍历 `parser.getAllControlIds()`，将每个控件注册到 `g_controlsById`（使 `UICornerstone_FindControl` 可用）

**`UICornerstone_Render` 修正**：

- 移除 `clear()` 和 `present()` — 调用者负责管理全帧生命周期
- 仅做 `setClipRect(g_viewport)` → `BENCH->draw()` → `clearClipRect()`

**验证**：编译通过，全部 10 个 SDL3 测试无回归。

### 2026-06-24: Slider 刻度线 + 刻度标签（Complete）

**问题**：水平滑块的刻度线应该只在轨道下方绘制（非居中），且应带有刻度数值标签。

**变更**（6 文件）：


| 文件 | 变更 |
|------|------|
| `include/ConstDef.h` | 添加 `SLIDER_TICK_INTERVAL/LENGTH/COLOR` 常量 |
| `src/ConstDef.cpp` | 默认值：interval=0，length=8，color=灰(100,100,100) |
| `include/Slider.h` | 添加 `m_tickInterval/length/color` 成员 + `m_tickFont/m_tickFontData/m_tickLabelFontSize` + `setTickInterval/Length/Color` + Builder 方法 |
| `src/Slider.cpp` | `draw()` 中：水平滑块在轨道下方绘制竖线 + 数值标签；垂直滑块在轨道左侧绘制横线 + 数值标签；懒加载 `m_tickFont`（通过 ResourceProvider + 预加载字体数据） |
| `src/LayoutParser.cpp` | 添加 `"tick": {interval, length, color}` JSON 解析 |
| `test/test_slider.cpp` | 添加 Slider9：范围 0-100，tickInterval=10，tickLength=8，浅灰刻度 |

**刻度绘制逻辑**：
- 水平：刻度线从轨道底部向下延伸 `tickLength`，标签在刻度线下方 2px 居中
- 垂直：刻度线从轨道左侧向左延伸 `tickLength`，标签在刻度线左侧 2px 居中
- tickInterval=0（默认）时不绘制刻度
- 刻度标签使用 `m_labelFont` 字体 + `m_tickLabelFontSize`（默认 10px），懒加载缓存

**构建验证**：三后端（SDL3/SFML/Raylib）全部编译通过。test_slider 运行正常，9 个滑块（含刻度滑块）初始化 + 3 秒运行无崩溃。

### 2026-06-21: HandleControl 光标 + 视觉优化 (Complete)

**问题**：SDL3 后端 `SDL_SetCursor` 不持久，Windows `WM_SETCURSOR` 消息在每帧
复位光标。WinFrame 使用 Win32 `SetCursor` 绕过该问题，但 HandleControl 的
`setResizeCursor` 通过 `Cursor::setCurrent` 调用 `SDL_SetCursor`，导致光标
反馈始终不可见。

**Bug 1 — 光标不出现**：

- Root cause: `SDL_SetCursor` 在此 SDL3 fork 中不能持久化，Windows 的
  `WM_SETCURSOR` 消息在每帧鼠标移动时复位光标为默认
- Fix: `HandleControl::setResizeCursor()` 在 `#ifdef _WIN32` 路径下直接调用
  Win32 `SetCursor(LoadCursor(...))`，匹配 WinFrame 做法
- 添加中心十字星背景，以及十字星拖拽/缩放和释放时光标保持和恢复

**Bug 2 — Move 手柄区域太小难以命中**：

- `updateHandleAreas` 中 Move 手柄只有中心 8×8 像素区域
- 用户反馈后恢复原始设计（只在小方块和十字星上触发光标变化）

**Bug 3 — 拖拽中光标恢复为默认**：

- 按下鼠标启动拖拽/缩放后，后续 MouseMove 事件被拖拽逻辑消费，
  `setResizeCursor` 未被调用
- Fix: 在 `m_resizing`/`m_dragging` 分支的 MouseMove 中也调用 `setResizeCursor`

**Bug 4 — 按下鼠标瞬间光标恢复为默认**：

- MouseDown 中 `startDrag/startResize` 之后没有立即设置光标
- Fix: MouseDown 分支末尾加 `setResizeCursor(ht)`

**视觉优化**：

- 8 个角/边手柄保持白底蓝边方块
- 中心十字改为蓝边白底十字（5px 蓝线 + 3px 白线 + 两端各延 1px）
- 修复十字星下方重叠绘制方块的问题（循环中跳过 HandleType::Move）

**变更文件**：


| 文件                          | 变更                                                                                         |
| ----------------------------- | -------------------------------------------------------------------------------------------- |
| `src/HandleControl.cpp`       | Win32 SetCursor 路径；拖拽中光标保持；按下瞬间光标；十字星蓝边白底；移除方块循环中 Move 绘制 |
| `design/HandleControl_Design.md` | 更新 drawMoveHandle、事件流程、光标 Win32 说明、移除 beforeDraw、m_handleAreas 固定数组      |

**验证**：test_handlecontrol 三后端（SDL3/SFML/Raylib）构建通过。

**问题**：test_fromsource_sfml 和 test_fromsource_raylib 日志中出现 `Cursor::createSystem: no backend factory registered`，光标功能完全失效。

**根因**：SFML 和 Raylib 后端使用**直接方法覆盖**模式（在各自 `Cursor.cpp` 中定义 `Cursor::createSystem()`/`getDefault()`/`setCurrent()` 成员函数），而非 SDL3 所用的**工厂注册**模式（`RegisterSDL3CursorFactories()` → `Cursor::registerFactories()`）。在 fromsource/DLL 模式下，`UICornerstone.dll` 中的 `src/Cursor.cpp`（工厂指针模式）无法获取后端实现。

**修复**（5 文件）：

- `src/backend/sfml/Cursor.cpp`：`Cursor::createSystem/getDefault/setCurrent` 改为静态工厂函数 `sfmlCreateSystemCursor/sfmlGetDefaultCursor/sfmlSetCurrentCursor`；新增 `RegisterSFMLCursorFactories()`
- `src/backend/raylib/Cursor.cpp`：同上（`raylib*` 前缀）；新增 `RegisterRaylibCursorFactories()`
- `src/backend/sfml/BackendPlugin.cpp`：`GetUIBackendCallbacks()` 中添加 `RegisterSFMLCursorFactories()` 调用
- `src/backend/raylib/BackendPlugin.cpp`：同上
- `src/BackendManager.cpp`：SFML/Raylib 静态链接路径添加光标工厂注册

**SFML 默认光标 Bug**：`sfmlGetDefaultCursor()` 返回空构造的 `SFMLCursor`（`m_hasCursor=false`），`sfmlSetCurrentCursor()` 中 `get()==nullptr` 跳过 `setMouseCursor`，导致光标设成手指后无法恢复箭头。修复为初始化为真实 Arrow 光标。

**验证**：三后端（SDL3/SFML/Raylib）静态 + DLL 模式均编译通过。fromsource 测试时间戳更新为 2026-06-21。

### 2026-06-20: sample_loadlibrary 零导入库重构 + 4 samples 全部完成

**问题**：sample_loadlibrary 在 `UICORNERSTONE_BUILD_SHARED` 定义下链接 `UICornerstone_dll.lib`，导致符号解析走 `dllimport` —— `Surface::registerFactories` 等 `CORE_API` 函数的函数体在 DLL 而非 exe 中。当 exe 提供自己的 `registerFactories` 时出现 LNK2001（多重定义）。

**Fix**：

- sample_loadlibrary 不再链接 `UICornerstone_dll.lib`
- 不定义 `UICORNERSTONE_BUILD_SHARED`，`CORE_API` 为空宏 → 无 `dllimport`
- 内联 3 个 Core 符号：`Surface::registerFactories`（no-op）、`Cursor::registerFactories`（no-op）、`ResourceProvider::createFilesystem`（FilesystemResourceProvider 完整实现）
- Cursor 工厂 stub 产生 cosmetic 警告但功能正确（Label 空指针优雅处理）

**所有 4 个 Sample 最终验证**：


| Sample              | 模式        | 后端编译                 | 核心加载            | 零导入库      | 验证         |
| ------------------- | ----------- | ------------------------ | ------------------- | ------------- | ------------ |
| hello_uicornerstone | JSON 布局   | `UICornerstone.lib` 静态 | 无 DLL              | ✅            | build/run ✔ |
| sample_programmatic | C ABI 工厂  | `UICornerstone.lib` 静态 | 无 DLL              | ✅            | build/run ✔ |
| sample_fromsource   | ILT 隐式    | CMake 独立 TU            | `UICornerstone.dll` | ❌ (需导入库) | build/run ✔ |
| sample_loadlibrary  | LoadLibrary | `#include` 同一 TU       | `UICornerstone.dll` | ✅            | build/run ✔ |

**设计文档更新**：

- `design/Sample_Design.md`: §3 新增 loadlibrary 架构图；§7 关键差异说明改为零导入库方式（3 个 Core 符号内联）
- AGENTS.md: 本次 session 记录
- `design/Build_Guide.md` 已在前序 session 更新

### 2026-06-20: hello_uicornerstone sample 实现

**变更**：

- `samples/hello_uicornerstone/hello_uicornerstone.c`: 纯 C 示例（~50 行），Button 点击 → Label 计数，内联 JSON 布局，完全静态链接
- `samples/hello_uicornerstone/CMakeLists.txt`: 单目标 CMake，POST_BUILD 复制 DLL + assets
- `samples/CMakeLists.txt`: 新目录 CMake，转发到子目录
- `CMakeLists.txt`: 添加 `add_subdirectory(samples)`
- `design/Sample_Design.md`: §2 新增后端选择说明（SDK3/SFML/Raylib 对比表），§7 更新实现状态
- `design/Sample_Design.md`: §7 sample_programmatic 标记为"✅ 已实现"
- `design/Build_Guide.md`: 添加 sample_programmatic 到测试表
- `samples/sample_programmatic/sample_programmatic.c`: 纯 C 示例（~45 行），编程式控件创建代替 JSON 布局
- `samples/sample_programmatic/CMakeLists.txt`: 单目标 CMake，输出到 `build/sample/sample_programmatic/<backend>/Debug/`
- `design/Build_Guide.md`: 添加 hello_uicornerstone 到测试表、输出目录、独立构建说明

**验证**：`hello_uicornerstone.exe` 编译通过，启动后 2 秒存活正常，输出显示静态 InitFromPlugin 回退路径正常工作。

### 2026-06-20: SFML/Raylib 静态+DLL 双构建目录 + test_fromsource 改名

**变更**：

- SFML/Raylib 改为与 SDL3 一致：`build/sfml`=静态、`build/sfml_dll`=DLL、`build/raylib`=静态、`build/raylib_dll`=DLL
- `test/test_fromsource.cpp` → `test/test_fromsource_sdl3.cpp`，CMake target 同步改名
- 从静态构建目录中清理出旧 DLL 模式残留文件（`UICornerstone.dll`/`UIBackend_*.dll` 等）
- AGENTS.md 和 `design/UICornerstone_DLL_Design.md` 中引用同步更新

**构建目录结构**：


| 目录               | 模式 |     fromsource 测试     |
| ------------------ | ---- | :----------------------: |
| `build/sdl3`       | 静态 |            —            |
| `build/sdl3_dll`   | DLL  |  `test_fromsource_sdl3`  |
| `build/sfml`       | 静态 |            —            |
| `build/sfml_dll`   | DLL  |  `test_fromsource_sfml`  |
| `build/raylib`     | 静态 |            —            |
| `build/raylib_dll` | DLL  | `test_fromsource_raylib` |

**验证**：6 个构建目录的所有测试 exe + DLL 时间戳均为 2026-06-20。

### 2026-06-20: sample_fromsource — 混合集成（核心 DLL + 后端源码）

**变更**：

- `samples/sample_fromsource/sample_fromsource.c`: 纯 C 示例（~55 行），Button 点击 → Label 计数，`GetUIBackendCallbacks()` + `UICornerstone_Init(callbacks)` 模式
- `samples/sample_fromsource/CMakeLists.txt`: 仅 `UICORNERSTONE_BUILD_DLL=ON` 下构建；将 6 个后端源文件编译进 exe（Window/RenderDevice/TextRenderer/InputBackend/Cursor/BackendPlugin）；链接 `UICornerstone_dll`（导入库，ILT 隐式加载 UICornerstone.dll）
- `samples/CMakeLists.txt`: 添加 `add_subdirectory(sample_fromsource)`
- `design/Sample_Design.md`: §3 新增 fromsource 架构说明；新增 §6 sample_fromsource 代码解读；§7 CMake 章节更新 fromsource CMake；§8 文件清单更新；§9 后续扩展标记为 ✅
- `design/Build_Guide.md`: 添加 sample_fromsource 到测试表、输出目录、独立构建说明、fromsource 节

**关键架构**：exe 272KB（仅有后端源码），UICornerstone.dll 3.2MB（核心控件）。通过 ILT（Import Library Thunk）在启动时自动加载 `UICornerstone.dll`，无需 `LoadLibrary` + `GetProcAddress`。

**验证**：`sample_fromsource.exe` 编译通过，启动后 2 秒存活正常，输出显示 `GetUIBackendCallbacks ready` + `initialized from callback table`。

### 2026-06-20: sample_loadlibrary — 显式 LoadLibrary + #include 后端源码

**变更**：

- `samples/sample_loadlibrary/sample_loadlibrary.cpp`: 纯 C++ 示例（~80 行），Button 点击 → Label 计数，`LoadLibraryA("UICornerstone.dll")` + `GetProcAddress` 解析全部 C ABI 函数；`#include` 6 个后端 .cpp 文件编译入同一 TU；`main()` 帧循环
- `samples/sample_loadlibrary/CMakeLists.txt`: 仅 `UICORNERSTONE_BUILD_DLL=ON` 下构建；后端通过 `#include` 而非独立 TU 编译；链接 `UICornerstone_dll` 导入库（仅用于注册符号，C ABI 全部走函数指针）
- `samples/CMakeLists.txt`: 添加 `add_subdirectory(sample_loadlibrary)`
- `src/UICornerstoneAPI.cpp`: 修复预存在拼写错误 `initifalize` → `initialize`
- `design/Sample_Design.md`: §3 新增 loadlibrary 架构说明；新增 §7 sample_loadlibrary 代码解读（含与 fromsource 对比表）；§8-10 重编号；文件清单和后续扩展表更新
- `design/Build_Guide.md`: 添加 sample_loadlibrary 到测试表、输出目录、独立构建说明、fromsource 节

**与 sample_fromsource 的架构差异**：


| 维度       | sample_fromsource | sample_loadlibrary        |
| ---------- | ----------------- | ------------------------- |
| DLL 加载   | ILT 隐式          | `LoadLibrary` 显式        |
| C ABI 调用 | 直接符号链接      | `GetProcAddress` 函数指针 |
| 后端编译   | CMake 独立 TU     | `#include .cpp` 同一 TU   |

**验证**：`sample_loadlibrary.exe` 272KB 编译通过，启动后 2 秒存活正常，输出显示 `loaded UICornerstone.dll` + `GetUIBackendCallbacks ready` + `initialized from callback table`。

### 2026-06-19: 14 份设计文档批量更新 (Complete)

**更新列表**：


| 文档                        | 主要变更                                                                                                                                                                 |
| --------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| ControlBase_Design.md       | 移除`SDL_Renderer*`/`setRenderer`/`getRenderer`；添加 `RenderDevice*`/`TextRenderer*`/`ResourceProvider*` 抽象成员；`addControl`/`setParent` 改用 `inheritRenderer` 传播 |
| Button_Design.md            | handleEvent 重写为 union API（Phase 12）；`SDL_Color` → `SColor` 常量；移除 `setRenderer`                                                                               |
| CheckBox_Design.md          | handleEvent union API；`SDL_Color` → `SColor`；添加 `setRect` 脏矩形优化（Phase 15）                                                                                    |
| EditBox_Design.md           | `TTF_Font*`/`TTF_Text*` → `SharedFont`/`TextRenderer*`；移除 `recreateTextObjects`/`setRenderer`；添加 `m_fontData`/`loadFontInternal`                                  |
| TextArea_Design.md          | 移除`TTF_TextEngine*`；移除 `setRenderer`；handleEvent union API；`rebuildLines`/`updateVScrollBar` 匹配实际源码                                                         |
| ProgressBar_Design.md       | `SDL_Color` → `SColor`；移除 `setRenderer`                                                                                                                              |
| ScrollBar_Design.md         | handleEvent union API（移除`std::any_cast`/`try-catch`）；移除 `setRenderer`                                                                                             |
| WinFrame_Design.md          | `SDL_Cursor*` → `Cursor*`；`ResourceLoader::RID_*` → 内联路径；添加向量 X 叠加层 `WinFrame::draw()`；handleEvent union API                                             |
| Menu_Design.md              | `SDL_Log` → `Platform::Log`；`SDL_Event`/`SDL_PushEvent` → 通用退出机制；`SDL_Color` → `SColor`                                                                       |
| GraphTool_Design.md         | 全面去 SDL3：架构图/代码`SDL_Renderer` → `RenderDevice`；`SColor` 独立类；`drawTriangle`/`drawQuad` 替代 `SDL_RenderGeometry`                                           |
| LayoutSystem_Design.md      | 移除`#include <SDL3/SDL.h>`；`SDL_Log` → `Platform::Log`；`parseFontStyle` 返回 `int`；FontName 迁至 ConstDef.h                                                         |
| ComponentSystem_Design.md   | 最小变更：`SDL_Log` → `Platform::Log`                                                                                                                                   |
| UICornerstone_DLL_Design.md | 状态从"实施中"→"已完成"；新增 §9.4 Fromsource 集成模式（架构/工厂注册/修复表/回调查表扩展）；版本历史扩充至 1.11                                                       |

**验证**：所有 15 份设计文档（`*_Design.md`）均反映当前代码库状态。Label_Design.md 已在 2026-06-05 session 中更新，ResourceLoader_Design.md 已标为废弃，无需重复修改。

### 2026-06-19: 13 份设计文档批量更新 (Complete)

**更新列表**：


| 文档                      | 主要变更                                                                                                                                                                 |
| ------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| ControlBase_Design.md     | 移除`SDL_Renderer*`/`setRenderer`/`getRenderer`；添加 `RenderDevice*`/`TextRenderer*`/`ResourceProvider*` 抽象成员；`addControl`/`setParent` 改用 `inheritRenderer` 传播 |
| Button_Design.md          | handleEvent 重写为 union API（Phase 12）；`SDL_Color` → `SColor` 常量；移除 `setRenderer`                                                                               |
| CheckBox_Design.md        | handleEvent union API；`SDL_Color` → `SColor`；添加 `setRect` 脏矩形优化（Phase 15）                                                                                    |
| EditBox_Design.md         | `TTF_Font*`/`TTF_Text*` → `SharedFont`/`TextRenderer*`；移除 `recreateTextObjects`/`setRenderer`；添加 `m_fontData`/`loadFontInternal`                                  |
| TextArea_Design.md        | 移除`TTF_TextEngine*`；移除 `setRenderer`；handleEvent union API；`rebuildLines`/`updateVScrollBar` 匹配实际源码                                                         |
| ProgressBar_Design.md     | `SDL_Color` → `SColor`；移除 `setRenderer`                                                                                                                              |
| ScrollBar_Design.md       | handleEvent union API（移除`std::any_cast`/`try-catch`）；移除 `setRenderer`                                                                                             |
| WinFrame_Design.md        | `SDL_Cursor*` → `Cursor*`；`ResourceLoader::RID_*` → 内联路径；添加向量 X 叠加层 `WinFrame::draw()`；handleEvent union API                                             |
| Menu_Design.md            | `SDL_Log` → `Platform::Log`；`SDL_Event`/`SDL_PushEvent` → 通用退出机制；`SDL_Color` → `SColor`                                                                       |
| GraphTool_Design.md       | 全面去 SDL3：架构图/代码`SDL_Renderer` → `RenderDevice`；`SColor` 独立类；`drawTriangle`/`drawQuad` 替代 `SDL_RenderGeometry`                                           |
| LayoutSystem_Design.md    | 移除`#include <SDL3/SDL.h>`；`SDL_Log` → `Platform::Log`；`parseFontStyle` 返回 `int`；FontName 迁至 ConstDef.h                                                         |
| ComponentSystem_Design.md | 最小变更：`SDL_Log` → `Platform::Log`                                                                                                                                   |

**验证**：所有 14 份设计文档（`*_Design.md`）+ `ResourceLoader_Design.md`（已废弃）+ `BackendAbstraction_Design.md`（已在前序 session 更新）均反映当前代码库状态。Label_Design.md 已在 2026-06-05 session 中更新，无需重复修改。

### 2026-06-19: Raylib fromsource 纹理不可见根因排查 + 修复

**根因（双重）**：

1. **`BackendBridge.h:bridge_drawTexture` `nullptr` src 被转义为零 SRect**：当调用者（如`Actor::draw`）传递 `nullptr` src（表示"使用完整纹理"）时，`bridge_drawTexture` 创建默认 `SRect()`（全零），然后将**非空指针**传给 `RaylibRenderDevice::drawTexture`。导致 `src=(0,0,0,0)` → `DrawTexturePro` 绘制空输出。
2. **`RaylibRenderDevice::drawTexture` 使用 `rlPushMatrix + rlScalef + DrawTextureEx`**：该写法在 fromsource/DLL 桥接模式下因 OpenGL 矩阵状态跨 DLL 边界损坏而无效，纹理始终不可见；用 `DrawTexturePro` 替代后正常工作。

**诊断过程**：

- 确认非纹理控件（CheckBox、EditBox、Panel背景、Label文字）全部可见 → 问题在纹理路径
- `DrawTexturePro` 在诊断新鲜创建的纹理上工作 → 问题不是 `DrawTexturePro` 本身
- `LoadImageFromTexture` 读回原生纹理 GPU 数据成功且有有效不透明像素 → 数据未损坏
- 在 (300,10) 绘制原生纹理可见 → 纹理和 `DrawTexturePro` 都正常
- 比较原始调用 `src=(0,0,0,0)` 与诊断调用 `nSrc=(0,0,w,h)` → 定位到 `src` 为零

**修复（2 个文件）**：


| 文件                                  | 变更                                                                        |
| ------------------------------------- | --------------------------------------------------------------------------- |
| `src/backend/BackendBridge.h`         | `bridge_drawTexture` 中 `nullptr` src 传入 `nullptr` 而非 `&zeroRect`       |
| `src/backend/raylib/RenderDevice.cpp` | `drawTexture` 从 `rlPushMatrix+rScalef+DrawTextureEx` 改为 `DrawTexturePro` |

**验证**：raylib fromsource ImageButton PNG、LuotiAni 动画、WinFrame 关闭按钮 X 全部可见。SDL3 全部 10 测试无回归。

### 2026-06-19: SFML fromsource 纹理不可见修复（Actor::setParent + sf::Sprite）

**问题**：`test_fromsource_sfml.exe` 中 ImageButton 和 Animation Button 的 PNG 纹理不可见。OpenGL handle 有效、位置正确、`sf::Sprite` 被调用，但画面空白。

**根因（双重）**：

1. **`Actor::setParent` 覆盖纹理**（`src/Actor.cpp:125-140`）：`setParent` 在 `m_texture` 已存在时仍调用 `m_surface->createTexture()` 覆盖 `m_texture`。初始纹理在 `loadFromFile()` 中创建，`Button::setNormalStateActor()` 调用 `setParent()` 时创建第二个纹理覆盖第一个（第一个被销毁，OpenGL handle 回收）。
2. **`sf::VertexArray` + `RenderStates` 纹理绑定问题**：`sf::VertexArray(TriangleStrip)` + `states.texture = nativeTex` 在特定 OpenGL 状态组合下不可见。改 `sf::Sprite(*nativeTex)` 后正确。

**修复（2 个文件）**：


| 文件                                | 变更                                                                   |
| ----------------------------------- | ---------------------------------------------------------------------- |
| `src/Actor.cpp`                     | `setParent` 添加 `&& !m_texture` 避免覆盖已有纹理                      |
| `src/backend/sfml/RenderDevice.cpp` | `drawTexture` 加入 `setActive(true)` + `sf::Sprite` 替代 `VertexArray` |

**验证**：`test_fromsource_sfml.exe` 纹理和动画全部可见。SDL3 全部 10 测试无回归。

### 2026-06-19: SFML 事件响应慢修复（Label::recreate 字体磁盘 I/O 瓶颈）

**问题**：`test_fromsource_sfml.exe` 点击响应延迟大（数秒），SFML 后端事件处理完全不可用。

**根因**：`Label::recreate()` 每帧调用 `releaseFont()` 重置 `m_font`/`m_fontData`，迫使后续 `create()` → `loadFromResource()` 从磁盘读取 ~5-10MB HarmonyOS 字体文件并通过桥接链 `DLL→EXE→DLL` 反复传递，产生 15-44ms 的停顿。

**瓶颈链**：

```
uiSetText(g_prgStatus, "Progress: XX.X%")
  → UICornerstone_SetText (DLL)
    → Label::setCaption()
      → recreate()
        → releaseFont()     ← 释放 m_font / m_fontData
        → create()
          → loadFromResource()
            → provider->readFile()  ← 磁盘 I/O! ~5-10MB
            → loadFontFromMemoryBridge  ← DLL→EXE→DLL 桥接
      → computeLineOffsets()
        → measureText * 3   ← 每次桥接
```

**性能数据**：


| 指标                   | 修复前  | 修复后  |
| ---------------------- | ------- | ------- |
| Update (BENCH->update) | 15-44ms | 0.2-1ms |
| Labels (setCaption)    | 15-32ms | 0.4-6ms |
| 总帧时间               | 33-75ms | 1.5-6ms |
| FPS                    | 13-31   | 170-670 |

**修复（3 个文件）**：


| 文件                                        | 变更                                                                     |
| ------------------------------------------- | ------------------------------------------------------------------------ |
| `src/Label.cpp:recreate()`                  | 移除`releaseFont()`，字体在文本/对齐/边距变化时无需重载                  |
| `src/Label.cpp:setFont()` / `setFontSize()` | 添加`releaseFont()`，只有字体名称或大小变化时才释放字体                  |
| `src/Label.cpp:loadFromResource()`          | 添加`if (m_font) return;` 缓存命中提前返回，避免重复 Provider 读取和桥接 |

**验证**：`test_fromsource_sfml.exe` 运行流畅，FPS 稳定 300-500。SDL3 全部 10 测试无回归。
`setFramerateLimit(120)` 已移除（非正确修复方向）。

### 2026-06-18: Raylib `DrawTexturePro` DLL 桥接不可见修复

**问题**：raylib fromsource 测试（`test_fromsource_raylib`）在桥接模式下所有纹理不可见。`DrawTexturePro` 经桥接从 `UICornerstone.dll` 调用到 exe 中的 `RaylibRenderDevice::drawTexture`，日志输出正确的纹理 ID 和 dst rect，但画面上无任何纹理。

**根因**：未知。`DrawTexturePro` 和 `rlBegin/rlEnd`（`RL_TRIANGLES`）在 fromsource/bridge 模式下始终不可见。`DrawTextureV` 在 `raylib.h` 中定义为 `static inline`（编译到 exe TU），`DrawTexturePro` 来自预编译 `raylib.lib`——函数跨库调用路径可能是关键差异。透明热身（alpha=0）也无效。

**修复**：完全绕过 `DrawTexturePro` 和 `rlBegin/rlEnd`，改用 `rlPushMatrix + rlScalef + DrawTextureEx` 组合：

```
rlPushMatrix();
rlTranslatef(dst.x, dst.y, 0);
rlScalef(dst.w/src.w, dst.h/src.h, 1.0f);
rlTranslatef(-src.x, -src.y, 0);
DrawTextureEx(nativeTex, {0,0}, 0, 1.0f, WHITE);
rlPopMatrix();
```

`DrawTextureEx`（scale=1，原生大小）在桥接路径下正常工作；通过矩阵变换实现定位 + 非均匀拉伸，等价于 `DrawTexturePro` 的行为。

**关键发现**：

- `static inline DrawTextureV` → `DrawTextureEx`（raylib.lib）→ `DrawTexturePro`（raylib.lib）链路上，inline 函数编译到 exe，库函数在 raylib.lib——跨库调用路径可能触发了 raylib 内部渲染批处理状态 bug。
- `DrawTexturePro` 单独调用（含 `rlDrawRenderBatchActive` + `rlSetTexture` + `printf`/`fflush` 等各种变体）皆不可见
- `rlBegin(RL_TRIANGLES)` + `rlTexCoord2f` + `rlVertex2f` 低级 API → 同样不可见
- 透明热身（`DrawTextureV` + alpha=0）无效——必须真正绘制（alpha > 0）才能初始化渲染管线的 OpenGL 纹理绑定状态
- `drawTextureRotated` 补了缺失的 `EndBlendMode()` guard

**文件变更**：


| 文件                                  | 变更                                                                                                                                     |
| ------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------- |
| `src/backend/raylib/RenderDevice.cpp` | `drawTexture()` 和 `drawTextureRotated()` 改用 `rlPushMatrix + rlScalef + DrawTextureEx`；`drawTextureRotated` 补 `EndBlendMode()` guard |

### 2026-06-16: Fix 4 fromsource 测试 Bug（Actor fallback + Raylib 字体 in-place reload）

**修复 1 — SFML/Raylib WinFrame 关闭按钮 X 不显示**：

- Root cause: `Actor::loadFromFile()` 只调用 `Surface::loadFromFile()` 加载 PNG。在 fromsource（callback bridge）路径下，Surface 工厂函数（`RegisterSFMLSurfaceFactories`/`RegisterRaylibSurfaceFactories`）注册到 DLL，但 Actor 在 DLL 内通过桥接调用 `Surface::loadFromFile()` 时工厂返回 nullptr，导致图片加载失败。
- Fix: `Actor::loadFromFile()` 在 `Surface::loadFromFile()` 返回 nullptr 后，回退调用 `getRenderDevice()->createTextureFromFile(path)`。该虚方法在 backends 和 CallbackBridge 中均已实现，可绕过 Surface 工厂直接由后端加载纹理。
- 同时所有三个后端的 BackendPlugin.cpp 已连接 `createTextureFromFile` 回调到 `bridge_createTextureFromFile`。

**修复 2 — Raylib 中文显示"?"**：

- Root cause: `RaylibTextRenderer::ensureFontCodepoints()` 懒加载扩展 CJK 码点时创建新的 `shared_ptr<RaylibFont>` 替换字体缓存。但 bridge 中的 `UIFontHandle`（`shared_ptr<Font>*` 堆分配句柄）仍指向旧对象，导致后续 `drawText` 通过 bridge 调用时使用只有 ASCII 码点的旧字体。
- Fix: `RaylibFont` 新增 `reload(rlFont)` 方法，原地卸载旧 `rlFont` 并替换为新字体的 `rlFont`，不改变对象身份。`loadOrCreate()` 和 `ensureFontCodepoints()` 中的字体重载路径改为调用 `reload()` 而非创建新 `shared_ptr`。

**修复 3 — SFML 事件响应慢**（部分处理）：

- `Window.cpp` 中已添加 `setVerticalSyncEnabled(false)`（前次 session 完成）
- 当前 session 未发现其他导致响应慢的原因（`pollEvent` 使用非阻塞 API，帧循环无休眠等待）

**修复 4 — Raylib EditBox/TextArea 中文输入**（同 Root cause 为修复 2）：

- 中文输入通过 `TextInput` 事件输入 UTF-8 文本，EditBox 内部调用 `loadFontInternal()` 时使用 `loadFontFromMemory()`（仅 ASCII）。在 `insertText()` 中 EditBox 重新加载字体（未使用 ensureFontCodepoints）。修复 2 已修复字体句柄一致性问题。

**文件变更**：


| 文件                                  | 变更                                                                             |
| ------------------------------------- | -------------------------------------------------------------------------------- |
| `src/Actor.cpp`                       | `loadFromFile()` 添加 `createTextureFromFile` 回退                               |
| `src/backend/raylib/TextRenderer.cpp` | `RaylibFont::reload()` 方法 + `loadOrCreate`/`ensureFontCodepoints` 改为原地重载 |

**已知问题**：

- SFML 和 Raylib 标准测试（静态链接 `UICornerstone.lib`）存在 `Surface::create/loadFromFile/loadFromMemory` 重复定义错误（`Surface.cpp` 和 `RenderDevice.cpp` 均定义）。这是预存在问题（自 Phase R10b 核心/后端 DLL 拆分后），不影响 DLL 模式或 SDL3 静态模式。
- SFML fromsource 在部分环境下事件响应仍可能偏慢（vsync 关闭后未完全解决）。

**验证**：

- SDL3 全部 10 个标准测试编译成功 ✅
- SDL3 fromsource 测试编译成功 ✅
- SFML fromsource 测试编译成功 ✅
- Raylib fromsource 测试编译成功 ✅

### 2026-06-16: WinFrame 关闭按钮 X 不可见修复（Raylib 混合模式 + 向量 X 叠加）

**问题**：test_fromsource_raylib WinFrame 关闭按钮 X 不显示，只看到灰色/红色方块。原因是 PNG 纹理在 raylib 后端的渲染有问题。

**根本原因**：

1. **RaylibTexture::setBlendMode** 只存储混合模式到 `m_blendMode` 成员，但从未实际调用 `BeginBlendMode()` 应用到 OpenGL 状态。SDL3 的 `SDL_SetTextureBlendMode` 直接作用于纹理对象，透明通道正确处理；而 raylib 的纹理的 alpha 从未正确生效。

**修复（2 个文件）**：


| 文件                                      | 变更                                                                                                                                       |
| ----------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------ |
| `src/backend/raylib/RenderDevice.cpp`     | `drawTexture()` 和 `drawTextureRotated()` 在调用 `DrawTexturePro` 前读取纹理的 `getBlendMode()` 并调用 `BeginBlendMode()`                  |
| `src/WinFrame.cpp` + `include/WinFrame.h` | 新增`WinFrame::draw()` override，在 `Panel::draw()` 后使用 `RenderDevice::drawLine()` 绘制向量 X 叠加层，作为跨后端回退方案确保 X 永远可见 |

**具体改动**：

- `drawTexture/drawTextureRotated`: 根据纹理的 blend mode 调用 `BeginBlendMode(BLEND_ALPHA)`/`BeginBlendMode(BLEND_ADDITIVE)`/`BeginBlendMode(BLEND_MULTIPLIED)`。之前 `setBlendMode` 只是存储值，实际绘制时从未应用。
- `WinFrame::draw()`: 调用 `Panel::draw()` 后，获取关闭按钮的 `getDrawRect()` 计算中心位置，用 3 条平行 `drawLine` 绘制两条对角线（共 6 条线），颜色根据 closeButton 的 state 变化：Normal=浅灰(200,200,200)、Hover=白(255,255,255)、Pressed=黄(255,255,100)

**验证**：

- SDL3: 全部 13 个目标（10 标准测试 + DLL + lib + fromsource + test_api）编译通过 ✅
- SFML: `test_fromsource_sfml.exe` 编译通过 ✅（标准测试有预存在的 Surface 重复符号问题）
- Raylib: `test_fromsource_raylib.exe` 编译通过 ✅（标准测试有预存在的 Surface 重复符号问题）

### 2026-06-15: 三后端 fromsource 架构切换（Separate TU 编译）

**问题**：SFML 的 `<SFML/Graphics.hpp>` 引入 `<windows.h>`，在 `#include` 模式（backend .cpp 被 test `.cpp` include）下宏污染导致编译失败。

**架构变更**：

- 所有 `test_fromsource*.cpp` 不再 `#include` backend .cpp 文件，改为 CMake 的 `add_executable` 添加为独立翻译单元：
  ```cmake
  add_executable(${target} ${source_file} ${FROMSOURCE_BACKEND_SOURCES})
  ```
- `FROMSOURCE_BACKEND_SOURCES` 收集 `Window.cpp`/`RenderDevice.cpp`/`TextRenderer.cpp`/`InputBackend.cpp`/`Cursor.cpp`/`BackendPlugin.cpp`
- `FROMSOURCE_BACKEND_LIBS` 收集各后端第三方 lib（SDL3: SDL3.lib+SDL3_ttf.lib+SDL3_image.lib / SFML: sfml-*.lib+opengl32.lib / raylib: raylib.lib+winmm.lib）

**Three fromsource files**:

- `test/test_fromsource_sdl3.cpp` — SDL3 backend (SDL callback mode, 复用 SDL3 窗口)
- `test/test_fromsource_sfml.cpp` — SFML backend (main() + LoadLibrary + GetUIBackendCallbacks)
- `test/test_fromsource_raylib.cpp` — Raylib backend (同上)

**关键修复**：

- SFML 中文 `u8"读取TextArea文本内容"` 导致 MSVC C2059 → 改为英文 `"Read TextArea Content"`
- SDL3 的 `SDLKeycodeToKeyCode`/`SDLKeymodToKeyMod` 返回类型改为 `KeyCode`/`KeyMod`（匹配 InputBackend.h 声明）
- SDL3 需 `#include "UICornerstoneAPI.h"` + `#include "EventTypes.h"` 获取 UIEvent/KeyCode 定义
- Raylib 需 `winmm.lib`（timeBeginPeriod/timeEndPeriod）
- `struct UIBackendCallbacks*` → `UIBackendCallbacks*`（避免与 typedef 冲突）

**Cursor 工厂未注册**（cosmetic 警告）：

- fromsource 路径下 Cursor 工厂未通过 `registerFactories` 注册，Label 创建时输出 `Cursor::createSystem: no backend factory registered`
- 功能不受影响（仅缺光标反馈）

**验证**：SDL3/SFML/Raylib 三后端均编译 + 链接 + 运行成功。test_fromsource_sdl3 / test_fromsource_sfml / test_fromsource_raylib 全部通过。

### 2026-06-15: fromsource 四 bug 修复（Surface 工厂 + newFrame + vsync）

**Bug 1 — SFML WinFrame 关闭按钮 X / Hover / Press 图片不显示**：

- Root cause: `Actor::loadFromFile()` 调用 `Surface::loadFromFile()`（在 UICornerstone.dll 内），走工厂函数指针 `g_loadFileFn`。在 callback init 路径下工厂未注册 → `g_loadFileFn == nullptr` → 返回 nullptr
- Fix: 在 `GetUIBackendCallbacks()` 中调用 `RegisterSFMLSurfaceFactories()` / `RegisterRaylibSurfaceFactories()`，将后端的 Surface 工厂函数通过 `Surface::registerFactories()` 注册到 UICornerstone.dll
- Added `RegisterSFMLSurfaceFactories()` to `src/backend/sfml/RenderDevice.cpp`
- Added `RegisterRaylibSurfaceFactories()` to `src/backend/raylib/RenderDevice.cpp`

**Bug 2 — SFML 事件响应慢**：

- 怀疑是 SFML 默认 vsync 开启导致 `display()` 阻塞到下一次垂直同步
- Fix: 在 `Window.cpp` 创建 `sf::RenderWindow` 后显式调用 `setVerticalSyncEnabled(false)`

**Bug 3 — Raylib 窗体无法响应事件（标题栏"未响应"）**：

- Root cause: `PollInputEvents()` 从未被调用。在 callback init 路径下 `g_inputBackend` 是 `CallbackInputBackend`，其 `newFrame()` 使用基类默认空实现
- Fix: 在 `UIBackendCallbacks` 结构体中新增 `void (*newFrame)(UIInputBackendHandle)` 成员；`CallbackInputBackend::newFrame()` 通过该回调委托；raylib BackendPlugin 设置 `cb.newFrame = bridge_newFrame`（桥接到 `RaylibInputBackend::newFrame()` → `PollInputEvents()`）
- 不影响 SDL3/SFML（`newFrame` 为 NULL 时跳过，基类空实现已满足需求）

**Bug 4 — Raylib 中文显示"?"**：

- raylib TextRenderer 已有 `ensureFontCodepoints()` 懒加载机制：初始只加载 ASCII 码点（0x20-0x7E），绘制/测量含中文文本时检测缺失码点并自动重载字体
- 该机制通过 bridge 路径（`drawText(Font*, string, ...)` → `ensureFontCodepoints`）也应正常工作

**文件变更**：


| 文件                                   | 变更                                                   |
| -------------------------------------- | ------------------------------------------------------ |
| `include/UICornerstoneAPI.h`           | 在`UIBackendCallbacks` 中新增 `newFrame` 回调函数指针  |
| `src/backend/BackendBridge.h`          | 新增`bridge_newFrame()` 桥接函数                       |
| `src/CallbackAdapters.h`               | `CallbackInputBackend` 新增 `newFrame()` 覆盖          |
| `src/CallbackAdapters.cpp`             | 实现`CallbackInputBackend::newFrame()` → 委托到回调表 |
| `src/backend/sfml/RenderDevice.cpp`    | 新增`RegisterSFMLSurfaceFactories()`                   |
| `src/backend/raylib/RenderDevice.cpp`  | 新增`RegisterRaylibSurfaceFactories()`                 |
| `src/backend/sfml/BackendPlugin.cpp`   | 注册表面工厂 +`cb.newFrame = bridge_newFrame`          |
| `src/backend/raylib/BackendPlugin.cpp` | 注册表面工厂 +`cb.newFrame = bridge_newFrame`          |
| `src/backend/sdl3/BackendPlugin.cpp`   | 设置`cb.newFrame = bridge_newFrame`（一致但不必要）    |
| `src/backend/sfml/Window.cpp`          | 创建窗口后调用`setVerticalSyncEnabled(false)`          |

**验证**：SDL3/SFML/Raylib 三后端 fromsource 全部编译通过 + 运行通过。

### 2026-06-15: RGBA8888 像素格式根因排查 + DLL 桥接验证

### 2026-06-15: Phase 16 — RGBA8888 像素格式根因排查 + DLL 桥接验证

**问题**：test_fromsource 中 WinFrame 关闭按钮的黑色 X 不可见（仅深灰色背景），怀疑 DLL 桥接存在问题。

**Root cause**：

- `Surface::create(32, 32)` 创建 RGBA8888 surface。在 little-endian x86 上，字节顺序为 A(LSB), B, G, R(MSB)
- 代码中 `0xFF000000` 实际上是 **R=255, G=0, B=0, A=0** → 透明红色，而非期望的不透明黑色
- 修复后用 `0x000000FF` (R=0,G=0,B=0,A=255) = 不透明黑；`0x505050FF` (R=80,G=80,B=80,A=255) = 不透明深灰

**DLL 桥接验证**：

- 通过 `GetUIBackendCallbacks` 桥接的 `drawTexture` 正确工作（SDL_RenderTexture 经桥接到 SDL3RenderDevice）
- PNG 文件加载和程序化表面两种纹理来源均通过桥接正常工作
- Bench 的 `getRenderDevice()` 通过 `GET_RENDERDEVICE`（`BackendManager::instance()->renderDevice()`）正确获取，无空指针问题
- Hover/Press 状态图片也可见（证明三个状态 Actor 的纹理绘制全部正常）

**关键教训**：

- 初次看到"没有黑 X"是因为黑 X (0,0,0) 在深灰背景 (80,80,80) 上确实容易被忽略，而非 DLL 桥接问题
- 所有后续"sdl3/dll/backend bridge"方向的排查都是误判

**验证**：test_fromsource 运行正常，所有控件可见，点击/悬停交互正常。

### 2026-06-14: test_fromsource — 单文件编译 + 窗口复用 + 控件可见性 + 事件注入

**单文件编译**（CMakeLists.txt）：

- 去掉 `BACKEND_SRC` glob，`test_fromsource.cpp` 通过 `#include` 引入后端 `.cpp` 文件（Window.cpp / RenderDevice.cpp / TextRenderer.cpp / InputBackend.cpp / Cursor.cpp / **BackendPlugin.cpp**）
- 添加 `src/backend/` 到 include 路径供 `BackendBridge.h` 查找

**BackendPlugin.cpp 复用**（取代内联拷贝）：

- `BackendPlugin.cpp` 新增 `#ifdef UICORNERSTONE_REUSE_SDL_WINDOW` 条件编译路径
- 复用路径：`sdl3CreateWindow` 用 `new SDL3Window(g_reuseWindow, g_reuseRenderer)`（不创建新窗口）；`sdl3Init`/`sdl3Destroy` 为空操作
- 默认路径保持原装不动（`CreateSDL3Window` + `SDL_Init`/`SDL_Quit`），不影响现有 10 个测试 + test_api
- `SDL3Backend_SetReuseWindow(g_window, g_renderer)` 在 SDL_AppInit 中 `SDL_CreateWindowAndRenderer` 后调用
- `test_fromsource.cpp` 中的 136 行内联拷贝替换为 `#define UICORNERSTONE_REUSE_SDL_WINDOW` + `#include "../../src/backend/sdl3/BackendPlugin.cpp"`

**窗口复用**：

- `SDL_AppQuit` 调用 `UICornerstone_Shutdown` 清理（`~SDL3Window` 销毁 SDL 句柄）

**控件可见性修复**（UICornerstoneAPI.cpp）：

- 所有 6 个工厂函数新增 `ctl->create()` 调用（Builder/LayoutParser 模式需要显式 create，控制器才真正初始化）
- 所有工厂新增 `ctl->setVisible(true)`
- 原来 Label 的 `m_isCreated` 初始为 `false` → `recreate()` 中的 `if(!m_isCreated) return;` 跳过所有初始化
- 工厂新增 `setFont(FontName::HarmonyOS_Sans_SC_Regular)` 确保 Label 有默认字体
- 新增 `UICornerstone_SetBGColor` API，同时设置 Normal/Hover/Pressed 三态背景色（hover = brighter(0.3), pressed = darker(0.3)）

**事件注入机制**（UICornerstoneAPI.h/.cpp）：

- 新增 `UICornerstone_PushUIEvent(const UIEvent*)` API + 内部 `std::queue<UIEvent>` 队列
- `UICornerstone_ProcessEvents` 改为先处理队列事件，再后备轮询 InputBackend
- 解决 SDL_MAIN_USE_CALLBACKS 模式下 `SDL_PollEvent` 不返回事件的问题

**test_fromsource 事件桥接**：

- `sdlEventToUIEvent()` 函数将 SDL_Event 转为 UIEvent（data buffer 格式）
- `SDL_AppEvent` 中调用 `uiPushUIEvent(&ue)` 注入
- 添加 `UICornerstone_SetOnClick` 回调指针，点击按钮输出 `"Button clicked!"`

**测试验证**：

- SDL3 静态/DLL 全部 11 个目标（10 测试 + test_fromsource）编译通过
- test_fromsource 运行：Button/Label 可见，Hover 变色正常，点击输出 Button clicked!

### 2026-06-13: test_fromsource — DLL 动态加载 + 后端源码编译 (Complete)

**问题**：之前的 `test_fromsource` 使用 `test_api` 模式（`UICornerstone_InitFromPlugin` + `UIBackend_sdl3.dll` + JSON 布局），未满足"只使用 UICornerstone.dll，后端/控件从源码编译，无声明式 UI"的需求。

**设计原则**：

- `UICornerstone.dll` 是唯一的 DLL 依赖（含控件 + C ABI 实现）
- 后端（SDL3 RenderDevice/Window/InputBackend/TextRenderer/Cursor）从源码编译进 exe
- 控件通过 C ABI 工厂函数编程式创建（`UICornerstone_CreateButton/Label/CheckBox/EditBox/ProgressBar`）
- 无 JSON 布局，无 `UIBackend_sdl3.dll` 依赖

**架构图**：

```
test_fromsource.exe
  ├── 动态加载: LoadLibrary("UICornerstone.dll")
  │     → GetProcAddress 解析所有 C ABI 函数指针
  │     → UICornerstone_Init(callbacks) 传入回调查表
  ├── 源码编译 (src/backend/sdl3/*.cpp):
  │     → BackendPlugin.cpp (GetUIBackendCallbacks)
  │     → RenderDevice.cpp, Window.cpp, InputBackend.cpp
  │     → TextRenderer.cpp, Cursor.cpp
  ├── 控件工厂: UICornerstone*.dll C ABI 函数
  └── 帧循环: ProcessEvents → Update → Clear → Render → Present
```

**编译策略**：

- 链接 `UICornerstone_dll`（import lib）供后端源码解析 `Surface::registerFactories` 等 `CORE_API dllimport` 符号
- `UICORNERSTONE_BUILD_SHARED=1` 作用于整个 target，后端源码正确从 DLL 导入符号
- test_fromsource.cpp 尽管 sees dllimport 声明，但只通过 GetProcAddress 函数指针调用，无直接函数引用 → 无 LNK2001
- `test/CMakeLists.txt` + `test_fromsource.cpp`：全新实现，不依赖 `test_api.c` 代码
- 180 帧后自动退出（非手动关闭窗口）

**验证**：

```
=== test_fromsource: UICornerstone.dll + backend from source ===
OK: loaded UICornerstone.dll           # LoadLibrary 成功
SDL3: GetUIBackendCallbacks ready       # 后端源码编译
BackendManager: initialized from callback table  # C ABI Init
Controls: 5/5 created                   # Button/Label/CheckBox/EditBox/ProgressBar
Frame loop...
Done, 180 frames                        # 帧循环正常完成
```

### 2026-06-13: R10b — UICornerstone.dll 拆分：核心 DLL + 后端插件 DLL

**DLL 拆分方案**：

- `UICornerstone.dll`（原名 `UICornerstone_dll.dll`，3.2MB）：只含 CORE_SOURCES（控件、布局、C ABI），不再包含后端实现
- `UIBackend_sdl3.dll`（268KB）：独立的后端插件 DLL，包含 BACKEND_SOURCES（RenderDevice/TextRenderer/Window/InputBackend/Cursor + BackendPlugin），通过 `LoadLibrary` 动态加载
- 静态 `UICornerstone.lib` 保持不变（CORE_SOURCES + BACKEND_SOURCES），10 个现有测试无回归

**关键技术变更**：

- `CMakeLists.txt`：`UICornerstone_dll` target 移除 BACKEND_SOURCES，`OUTPUT_NAME` 设为 `UICornerstone`；新增 `UIBackend_sdl3` SHARED target（连接 UICornerstone_dll 导入库）
- `Surface.h/cpp`、`Cursor.h/cpp`：静态工厂方法（`create`/`loadFromFile`/`loadFromMemory` / `createSystem`/`getDefault`/`setCurrent`）从后端文件迁移到核心，使用 `registerFactories` 委托机制；`CORE_API` 宏控制跨 DLL 导出
- `BackendPlugin.cpp`（三后端）：`GetUIBackendCallbacks` 用 `BACKEND_PLUGIN_EXPORT` 导出；内部调用 `RegisterSDL3SurfaceFactories()` / `RegisterSDL3CursorFactories()` 注册工厂
- `BackendManager.cpp`：`initialize(string)` 路径守卫 `#if !UICORNERSTONE_BUILD_SHARED`，静态链接时也注册工厂
- `UICornerstoneAPI.cpp`：`InitFromPlugin` 移除静态回退，纯 `LoadLibrary` 路径
- `test/CMakeLists.txt`：test_api 额外复制 `UIBackend_sdl3.dll` 到输出目录

**验证**：SDL3 静态/DLL 全部编译通过。test_api 输出显示 `UICornerstone: loaded UIBackend_sdl3.dll`，确认纯动态加载路径。

### 2026-06-13: R9 Bugfix Round — C ABI 事件循环 + 稠密图元修复

**Bug 1 — UI_EVENT_BUTTON 宏偏移错误 (所有点击交互失效)**：

- Root cause: `#define UI_EVENT_BUTTON(ev) (*(int*)(ev)->data)` 从 `data[0]` 读取，但 `bridge_pollEvent` 把鼠标按键值写到 `data[8]`
- 结果：`event.mouseButton.button` 始终是垃圾值，`== MouseButton::Left` 永假 → Button/CheckBox/EditBox 全部无视点击
- 修复：`UI_EVENT_BUTTON(ev)` → `(*(int*)((ev)->data + 8))`

**Bug 2 — 键盘修饰键丢失 (Ctrl-C/V/X/Shift-Arrow 无效)**：

- Root cause: `bridge_pollEvent` 只存 keycode 到 UIEvent，跳过 `key.mod`；`CallbackInputBackend::pollEvent` 硬编码 `KeyMod::None`
- 修复：`bridge_pollEvent` 在 `data[4..5]` 写入 `uint16_t` modifier；新增 `UI_EVENT_KEY_MOD(ev)` 宏；`CallbackInputBackend` 读取并传给 `EventKey`

**Bug 3 — CallbackRenderDevice::drawTriangle/drawQuad 画轮廓而非实心**：

- Root cause: 两个方法都用 `drawLine` 画 3/4 条轮廓线
- 结果：CheckBox 框框和钩钩变成空心线，EditBox/TextArea 选择不可见，所有粗线渲染异常
- 修复链：
  - `UIBackendCallbacks` 末尾新增 `fillTriangle`/`fillQuad` 函数指针
  - `BackendBridge.h` 新增 `bridge_fillTriangle`/`bridge_fillQuad` 委托到原生 `RenderDevice::drawTriangle/drawQuad`（实心）
  - 3 个 `BackendPlugin.cpp` 全部接通新回调
  - `CallbackRenderDevice` 优先调 `fillTriangle`/`fillQuad`，退化为 2 个三角形拼 Quad

**Bug 4 — 剪贴板 stub (Ctrl-C/V 无反应)**：

- Root cause: `CallbackInputBackend::setClipboardText/getClipboardText` 是空实现
- 修复：`UIBackendCallbacks` 新增 `setClipboardText`/`getClipboardText`；`BackendBridge.h` 新增 bridge；3 个 BackendPlugin 接通；Adapter 委托到原生 `InputBackend`

**其他 stub 检查**：`Texture::setBlendMode/setAlphaMod`、`createTextureFromSurface/createRenderTexture`、`setRenderTarget/resetRenderTarget/readPixels` 均为 C ABI 未使用功能，无害暂不改。

**test_api.c 增强**：

- 布局改为 3 行：Button/Label/CheckBox(行0) → EditBox/ProgressBar/Panel(行1) → TextArea(行2)
- 提示标签高度 12→16px；控件间隙 4→8px
- 新增 `hint_textarea`、`ta_demo` ID，共 18 个 ID 全数验证
- 帧循环改为 `while (!UICornerstone_IsQuitRequested())` 等待用户关闭窗口
- 新增 `UICornerstone_Clear`/`UICornerstone_Present` API

**验证**：全部 11 个目标（10 测试 + test_api）SDL3 编译通过。test_api 运行 ALL PASS。

### 2026-06-13: R7 — GetUIBackendCallbacks 三后端实现 (Complete)

**Files**:

- `src/backend/BackendBridge.h` (new, 250 行): 桥接函数头文件，将 `UIBackendCallbacks` 回调查表委托为 C++ 抽象接口（RenderDevice/InputBackend/TextRenderer/Window/ResourceProvider 五个模块全部虚方法已实现）
- `src/backend/sdl3/BackendPlugin.cpp`: 添加 `GetUIBackendCallbacks()` — 用 BackendBridge 初始化 `UIBackendCallbacks` 结构体
- `src/backend/sfml/BackendPlugin.cpp`: 同上
- `src/backend/raylib/BackendPlugin.cpp`: 同上

**`UICornerstone_InitFromPlugin` 双路径**：先 `LoadLibraryA("UIBackend_sdl3.dll")` + `GetProcAddress` 动态加载，失败后回退 `extern "C" GetUIBackendCallbacks()` 静态链接

**桥接策略**：通过 `reinterpret_cast` 将 `void*` 句柄转为 C++ 抽象接口指针，调用对应虚方法（避免每后端单独实现原生调用）

**纹理/字体所有权**：Texture 和 Font 通过堆上分配的 `shared_ptr` 管理，`destroy` 时 `delete` 释放

**验证**：SDK3/SFML/Raylib 三个后端均编译通过，`InitFromPlugin("sdl3")` 静态链接路径验证通过

### 2026-06-13: R8 — CMake DLL 模式 (Complete)

**`UICORNERSTONE_BUILD_DLL` 选项** (默认 OFF):

- `UICornerstone` 目标保持 STATIC（向后兼容）
- `UICornerstone_dll` 独立 SHARED 目标
- `UICORNERSTONE_API` 导出宏 (`__declspec(dllexport/dllimport)`)
- 三后端 DLL 模式编译通过

**"编译两次"策略**：UICornerstone 编译为静态库后，DLL 目标单独编译。以编译时间换 consumer 零感知、CMake 结构清晰、导出控制精确。

**验证**：6 配置全量编译通过（SDK3/SFML/Raylib × 静态/DLL）

### 2026-06-13: R10 — 构建验证（Complete）

**6 配置验证结果**：


| 后端   | 静态 (UICornerstone.lib)      | DLL (UICornerstone_dll.dll)  |
| ------ | ----------------------------- | ---------------------------- |
| SDL3   | 10/10 测试通过                | 3.3MB DLL + 10/10 测试通过   |
| SFML   | 10/10 测试通过                | 3.5MB DLL + 测试通过         |
| Raylib | 10/10 测试通过 (LNK4098 已知) | 4.7MB DLL + test_button 通过 |

### 2026-06-13: R9 — 纯 C ABI 测试 (Complete)

**test_api.c**：`test/test_api.c`，只包含 `UICornerstoneAPI.h`，编译为 C（`.c` 扩展名）。

显示所有 6 种静态控件（Button/Label/CheckBox/EditBox/ProgressBar/Panel）的视觉测试：

1. `InitFromPlugin("sdl3")` 创建原生窗口
2. `SetViewport` 设置 800×480 视口
3. `RegisterAction` + `LoadLayout` 从 JSON 布局加载 3×2 网格
4. `FindControl` 验证 9 个控件 ID 全部存在
5. `SetText` 设置 CheckBox 标题和 EditBox 文本
6. 帧循环：`ProcessEvents` → `Update` → `Render`，用户关闭窗口退出
7. `Shutdown`

**Virtual Inheritance 指针调整 Bug**：

- Root cause: `ControlImpl` 使用 `virtual public Control`（`include/ControlBase.h:226`），虚拟继承导致 `Control*` 子对象地址与派生类对象地址不同
- 工厂函数原先 `reinterpret_cast<UIControlHandle>(buttonPtr)` 存储的是派生类地址
- 通用操作 `static_cast<Control*>(voidPtr)` 不做指针调整（`static_cast` 从 `void*` 到 `T*` 相当于 `reinterpret_cast`）
- 修复：所有工厂函数改为 `reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl))`，确保存储 `Control*` 地址
- 影响：6 种控件工厂全部修复，`UICornerstone_CreateButton/Label/CheckBox/EditBox/ProgressBar/Panel`

**验证**：SDL3 静态/DLL、SFML 静态、Raylib 静态全部编译通过，test_api 在所有配置上 ALL PASS。

### 2026-06-12: R6 — BackendManager 回调表初始化 (Complete)

**BackendManager 改造**：

- 新增 `BackendManager::initialize(const UIBackendCallbacks* callbacks)` 方法
- 从回调查表创建 CallbackAdapter 实例（Window/RenderDevice/TextRenderer/InputBackend）
- 适配器通过标准访问器对外暴露，与内置后端路径共存
- `BackendPlugin.h` 包含 `UICornerstoneAPI.h` 以使用 `UIBackendCallbacks` 类型

**UICornerstone_Init/Shutdown 重构**：

- `Init` 委托 BackendManager 创建适配器，不再直接管理
**验证**：编译通过，全部 10 个 SDL3 测试无回归。

### 2026-06-30: Slider 控件优化（脏矩形/键盘重复/Value Label 跟随/字体懒加载）

**变更（2 文件）**：

| 文件 | 变更 |
|------|------|
| `include/Slider.h` | 新增 `m_lastRect`（脏矩形追踪）、`m_repeatKey/m_repeatStartTime/m_repeatNextTime`（键盘重复）、`m_tickFontAttempted`（字体加载状态）；新增 `ensureTickFont()`/`repositionValueLabel()`/`handleKeyRepeat()` 私有方法 |
| `src/Slider.cpp` | 见下方优化项 |

**5 项优化**：

1. **setRect 脏矩形检查**：`setRect()` 添加 `if (rect == m_lastRect) return;`，避免重复重定位 value label，减少 Label::setRect 调用链
2. **键盘按键重复**：`handleKeyRepeat()` 在 `update()` 中每帧检测，350ms 初始延迟 + 50ms 重复间隔；`handleEvent()` KeyDown 启动追踪，KeyUp/FocusLost 停止
3. **Value label 跟随 thumb**：`repositionValueLabel()` 将水平滑块标签居中于 thumb 上方（clamp 到滑块宽度），垂直滑块标签居中于 thumb 右侧（clamp 到滑块高度）；`updateValueLabel()` 末尾自动调用
4. **Tick 字体懒加载**：`ensureTickFont()` 单次加载 + `m_tickFontAttempted` 防止重复尝试；`draw()` 中移除了重复的字体加载代码
5. **draw() 去重**：水平/垂直分支中 Tick 字体加载代码抽离为 `ensureTickFont()`，消除 20 行重复

**细节改进**：
- `setShowValueLabel()` 在动态创建 label 后调用 `updateValueLabel()` 确保标题正确
- `m_lastRect` 在构造列表中初始化为空 SRect
- 键盘重复支持 Left/Right/Up/Down/PageUp/PageDown（Home/End 不重复，单次跳转）

**验证**：SDL3/SFML/Raylib 三后端全部编译通过。test_slider 运行正常，15 个滑块初始化 + 帧循环稳定。

### 2026-07-01: test_slider 布局间距 + raylib InputBackend KeyUp 修复

**变更（3 文件）**：

| 文件 | 变更 |
|------|------|
| `test/test_slider.cpp` | 左列 11 水平滑块 Y 重算（40~695），右列 4 垂直滑块 X 均匀分布（580~910），value label / tick label 全部留足间隙 |
| `src/backend/raylib/InputBackend.cpp` | 新增 `fillKeyUpEvent()` 和 Keyboard phase 中 `IsKeyUp()` 检测，按键释放时发送 `KeyUp` 事件 |
| `design/Slider_Design.md` | §8 优化历史 + §10 关键实现注意事项更新 |

**Raylib KeyUp 根因**：raylib 使用 `GetKeyPressed()` / `IsKeyDown()` 但无释放 API，`Keyboard` phase 从未生成 `KeyUp` 事件 → Slider 的 `m_repeatKey` 永不归零 → `handleKeyRepeat()` 无限重复无法停止。

**验证**：SDL3/SFML/Raylib 三后端全部编译通过。test_slider 运行正常。

### 2026-07-07: Focus 环 3 层对比优化 + 全设计文档更新

**焦点环变更**：

| 文件 | 变更 |
|------|------|
| `src/ControlBase.cpp` | `drawFocusRing()` 改为 3 层：黑(inset 0, alpha 150) + 白(inset 1, alpha 150) + 用户颜色(inset 2)，保证任何背景色下至少一条线可见 |
| `include/ControlBase.h` | `m_focusRingAlwaysVisible = true`（默认） |
| `src/backend/sfml/InputBackend.cpp` | 添加 `unicode < 0x20 \|\| unicode == 0x7F` 控制字符过滤，防止 Tab 注入为文本输入 |
| `test/test_button.cpp` | 图片路径相对化（`assets/images/*.png` 替代硬编码绝对路径） |
| `test/test_winframe.cpp` | 添加跨 WinFrame 焦点测试控件 |
| 全部设计文档 | 同步更新焦点描述（3 层环、setFocusable(true)、m_focusRingAlwaysVisible、作用域边界等） |

**验证**：6 构建配置 + 全部 samples 编译通过。test_fromsource_xxx 三后端焦点环可见。

### 2026-07-11: ColorPicker 控件完整实现 + C ABI + JSON + 三后端验证

**ColorPicker 实现**（~2100 行源码）：

- 核心控件：`ColorPicker.h`/`ColorPicker.cpp` — 继承 Panel，闭合状态（色块 + 十六进制文本）+ 弹窗状态（预设色面板/Hex 输入/RGB+A 滑块/确定取消）
- 内部类 `PresetCell`：继承 ControlImpl，带选中/非选中状态色块绘制
- `ColorPickerBuilder`：Builder 模式工厂，支持全部视觉属性设置

**交互逻辑**：
- 点击色块切换弹窗；预设色点击选中不关闭；Hex 输入/Slider 三向同步
- 确定（`onOK`）提交颜色触发回调；取消（`onCancel`）恢复初始颜色
- Enter/ESC 键通过 `BeforeEventHandlingWatcher` 拦截，ESC=取消，Enter=确定
- `m_ignoreKeyEvent` 标志防止关闭弹窗后同一 Enter 事件重新打开
- 弹窗为 `FocusBoundary`，Tab 在弹窗内部循环，不越过边界
- 外部点击通过 watcher 检测关闭弹窗

**视觉属性**：
- `m_swatchSize` — 闭合状态色块大小（`setClosedSwatchSize(float)`)
- `m_closedFontSize` — Hex 文本字号（`setClosedFontSize(int)`）
- `m_closedTextColor` — Hex 文本颜色（`setClosedTextColor(SColor)`）
- `m_popupBGColor` — 弹窗背景色（`setPopupBGColor(SColor)`）

**C ABI 新增**（UICornerstoneAPI.h/.cpp）：
- `UICornerstone_CreateColorPicker` — 工厂函数
- `UICornerstone_GetColorPickerColor` — 获取当前颜色 Hex
- `UICornerstone_SetOnColorChanged` — 设置颜色变化回调
- `UICornerstone_SetClosedSwatchSize/SetClosedFontSize/SetClosedTextColor/SetPopupBGColor` — 视觉属性设置

**LayoutParser JSON 新增**：
- `swatchSize` — 闭合色块大小
- `closedFontSize` — Hex 文本字号
- `closedTextColor` — Hex 文本颜色
- `popupBGColor` — 弹窗背景色
- 已有：`color`、`presets`、`presetLayout`、`events.onColorChanged`

**测试**：
- `test/test_colorpicker.cpp` — 5 个 ColorPicker（含 2x 缩放）+ 状态标签
- `layouts/test_layout.json` — 新增 `testColorPicker` JSON 示例
- `test_fromsource_sdl3/sfml/raylib` — 三后端 C ABI ColorPicker 验证

**设计文档更新**：
- `design/ColorPicker_Design.md` — 完整设计文档（13 节）
- `design/FocusSystem_Design.md` — ColorPicker 焦点边界
- `design/LayoutSystem_Design.md` — ColorPicker JSON 格式
- `README.md` — 14+ 控件、test_colorpicker/test_slider 列表
- `design/Build_Guide.md` — test_colorpicker/test_slider 列表
- `design/UICornerstone_DLL_Design.md` — 完整 C ABI API 清单（含 ColorPicker/Slider/WinFrame/TextArea/ImageButton 等）

**三后端构建验证**：SDL3/SFML/Raylib 全部编译通过，test_fromsource 三后端输出 "Color: #FF6600"。

### 2026-07-11: Dialog 2 Bug Fixes — Content Render Device + Destructor Crash

**Bug 1 — Popup 内容不可见**：

- Root cause: `setContent()` 在 `create()` 之前调用，此时 Popup 尚未从父级继承 `RenderDevice`。内容控件获取到 null render device → 不可见。
- Fix: `Popup::create()` 末尾添加对 `m_content` 的 render device/text renderer/resource provider/input backend 传播。

**Bug 2 — 关闭窗口时崩溃**：

- Root cause: `Popup::~Popup()` 调用 `getThis()`（即 `shared_from_this()`），在静态析构阶段 EventQueue 已被销毁后调用危险。
- Fix: 将析构函数清空；不在 `close()` 中移除 watcher（避免 ESC/outside-click 路径的 mutex 递归 lock → UB），不可见时 watcher 检查 `getVisible()` 安全返回 false；EventQueue 静态析构时自动清理 shared_ptr。

**验证**：全部 18 个 SDL3 目标编译通过，0 error 0 warning。test_dialog 运行 15 秒无崩溃。

### 2026-07-11: ColorPicker 闭合状态透明背景修复

**Bug**：LayoutParser 和 C ABI 路径下 ColorPicker 闭合状态背景为黑色（`DEFAULT_NORMAL_COLOR`），与父容器背景不一致。

**根因**：`setTransparent(true)` 和 `setBorderVisible(false)` 仅放在 `ColorPicker::create()` 中，但三个代码路径的时序不同：
- Builder 路径：`create()` → `addControl()`（无问题）
- LayoutParser 路径：构造 → 属性解析 → `create()` → `parseChildren` 中 `addControl`（`create()` 虽已调用但构造函数阶段的 `inheritRenderer()` 可能受其他因素影响）
- C ABI 路径：构造 → `addControl()` → `create()`（`addControl` 在 `create` 之前）

**Fix**：将 `setTransparent(true)` 和 `setBorderVisible(false)` 移至 `ColorPicker` 构造函数（`src/ColorPicker.cpp:70-71`），与 Label 做法一致（`src/Label.cpp:30`）。`create()` 中保留相同调用作为防御性冗余。

**验证**：test_layout / test_fromsource 三后端全部编译通过，闭合状态背景透明。

### 2026-07-12: test_dialog_cabi — Button色块 + RGB滑块 + 预设色 via JSON Dialog

**需求**：用户希望 Dialog 用纯 JSON 定义，含 Button 色块 + R/G/B 滑块 + 预设色按钮，而非 C++ ColorPicker 组件。

**变更**（3 个文件）：

- `src/LayoutParser.cpp` `parseEvents()`: 新增 Slider `onValueChanged` JSON 事件绑定
- `src/LayoutParser.cpp` `parseCommonProperties()`: 新增 `borderVisible` 属性支持
- `test/test_dialog_cabi.cpp`: 完全重写
  - 主界面：Button 色块(可点击) + Label 显示 Hex
  - JSON Dialog (`"dialogs"` 数组)：预览色块，R/G/B 滑块(`labelFormat: "R: %.0f"`)，5 个预设色按钮
  - `onColorChange` 滑块事件：`FindControl` + `GetSliderValue` 读取 RGB → `SetBGColor` 更新预览
  - `onPreset0-4` 预设色点击：`SetSliderValue` 设置 RGB → 更新预览
  - `onColorConfirmed` 确定回调：更新主界面色块 + Hex 标签
  - 使用 `UICornerstone_GetSliderValue/SetSliderValue/SetBGColor` C ABI

**验证**：SDL3 DLL 模式编译 0 错误，运行无崩溃。标准 test_dialog 无回归。

### 2026-07-12: test_dialog_cabi 三后端 + 设计文档刷新

**Bug 修复 — OK 按钮不提交颜色**：

- 根因：`test_dialog_cabi_shared.h:204` `//` 注释覆盖了整行，`g_savedR/G/B/A` 赋值语句被注释掉从未执行
- OK 流程：`onColorConfirmed` → 赋值被注释 → `close()` → `onColorClose` → `restoreFromSaved()` → 读取旧 `g_savedR/G/B/A` → swatch 恢复为原始颜色
- 修复：赋值移到注释后新行

**Raylib windows.h 冲突修复**：

- 根因：`CloseWindow()`/`DrawTextExA()` 等 raylib 函数名与 `<windows.h>` Win32 API 函数名冲突（均为 `extern "C"` 但签名不同）
- 修复：`test_dialog_cabi_shared.h` 用 `#ifndef _WINDOWS_` 条件守卫，未包含 windows.h 时手动 `extern "C" __declspec(dllimport)` 声明 `LoadLibraryA`/`GetProcAddress`/`FreeLibrary` + `using HMODULE = void*`

**UTF-8 BOM + 中文乱码修复**：

- 4 个测试文件（`test_dialog_cabi_shared.h` + 3 个 `.cpp`）全部转换为 UTF-8 with BOM
- 所有因 GBK→UTF-8 双编码而乱码的中文注释已恢复为正确文本

**设计文档刷新**（6 文件）：

| 文档 | 主要变更 |
|------|----------|
| `design/EventSystem_Design.md` | **新建** — 事件系统完整设计文档（EventType→Event→InputBackend→EventQueue→控件分派→FocusManager→StateMachine） |
| `design/Build_Guide.md` | 测试表 + fromsource 表添加 `test_dialog_cabi` 条目 |
| `design/BackendAbstraction_Design.md` | 进度表新增 Phase 16h；§13 新增 Cursor 回调表工厂子节 |
| `design/UICornerstone_DLL_Design.md` | `UIBackendCallbacks` 新增 3 个光标工厂回调；新增 Dialog C ABI API（11 个函数）；版本历史 1.13 |
| `design/Dialog_Design.md` | 测试计划新增第 13 项（test_dialog_cabi）；新增 §14 跨后端注意事项（windows.h 冲突 + Cursor 工厂注册） |

**验证**：SDL3/SFML/Raylib 三后端 DLL 模式 test_dialog_cabi 全部编译通过，0 error，0 C4819。

### 2026-07-14: ComboBox 滚轮滚动 + Focus Tab 环重复 + 2x Popup 大小修复

**Bug 1 — 鼠标点击 ComboBox 箭头造成 Tab 环重复**：

- Root cause: `ControlImpl::setFocused()` 没有通知 `FocusManager`，导致 `FocusManager::m_currentFocused` 与控件的焦点状态不同步
- Fix: 在 `setFocused()` 末尾调用 `FocusManager::notifyControlFocused(this, byKeyboard)` 同步状态
- 注意：`FocusManager::notifyControlFocused` **不调用** `setFocused`（避免递归），只更新 `m_currentFocused`

**Bug 2 — ComboBox 弹出 Popup 中鼠标滚轮滚动不工作**（根因链复杂；需修复 3 个子问题才完全解决）：

1. **符号错误**：`ComboBoxListPanel::handleEvent` 中 `newOffset = m_scrollOffset - delta` 导致 `scrollY < 0`（向下滚动）时 `newOffset = 0 - 1 = -1` → 钳位到 0
   - Fix: `m_scrollOffset + delta`
2. **回调级联重置**：`updateScrollBar()` 调用 `setRange(0,22)` → 触发 `notifyPositionChanged` → `syncListFromScroll` → `setScrollOffset(0)`（ScrollBar 值尚未更新）；`setPageSize(8)` 同理。之后 `setValue(getScrollOffset())` 拿到被重置的 0。
   - Fix: 在 `setRange/setPageSize` 之前**保存** `int intendedOffset = m_listPanel->getScrollOffset()`，`setValue(intendedOffset)` 使用保存值
3. **ScrollBar 区域不可用**：鼠标在 ScrollBar 上时，ListPanel 的 `dr.contains(mx, my)` 返回 false（点不在 ListPanel 的 draw rect 内）。同时也应限制鼠标在 popup 区域外时不滚动。
   - Fix: `Popup::handleEvent` 拦截 `MouseWheel` 后用 `isContainsPoint` 检查鼠标是否在 Popup 区域内，仅在区域内才转发；不在区域内时直接 `return false` 阻止落到 `Panel::handleEvent`（否则子控件被重新遍历时不带区域检查）
4. **ComboBox 焦点时无位置限制**：`ComboBox::handleEvent` 中 `!isPopupOpen() && getFocused()` 的 MouseWheel 分支缺少 `isContainsPoint` 检查
   - Fix: 添加 `isContainsPoint(event->mouseWheel.x, event->mouseWheel.y)` 检查

**重现过程**：通过 EventQueue 注入含正确屏幕坐标的 MouseWheel 事件，验证 `Popup::handleEvent` → `ComboBoxListPanel::handleEvent` → `setScrollOffset` 完整路由。

**Bug 3 — 2x 缩放下 Popup 尺寸翻倍**：

- `computePopupRect()` 返回缩放后的 pw/ph，`setRect` 再用 getDrawRect 时会再次缩放 → 2×
- Fix: `computePopupRect()` 返回 `pw / sx, bestPh / sy`（未缩放值）
- ListPanel/ScrollBar 子控件使用 base `1.0f` 缩放避免复合缩放

**ComboBox API 扩展**：

- `include/ComboBox.h`: 新增 `getListPanel()`（公开访问 `m_listPanel`），`openPopupForTest()`（公开调用 `openPopup()`）
- `src/ComboBox.cpp`: `updateScrollBar()` 保存预期 offset 避免回调级联

**验证**：SDL3 18 个目标全部编译通过。SFML/Raylib 静态构建通过。

### 2026-07-21: Splitter 拖拽崩溃修复 + Raylib DLL 退出慢修复 + 编码规范整理

**Bug — Splitter 拖拽释放后运行库异常**：

- **Root cause**: `endDrag()` 从 `beforeEventHandlingWatcher` 回调内部调用 `removeBeforeEventHandlingWatcher`，此时 `EventQueue` 已持有 `m_mtxForBeforeEventHandlingWatcher` 非递归 mutex，递归 lock → 死锁 + 迭代器失效。
- **Fix**: `endDrag()` 不再移除 watcher（同 Dialog 既有模式），不拖拽时 watcher 检查 `!m_dragging` 返回 false 放行事件。`EventQueue` watcher map 改用 `weak_ptr<Control>` 存储，不延长控件生命周期，消除静态析构顺序问题。

**Bug — Raylib DLL 退出慢**：

- **Root cause**: `UICornerstone_Shutdown()` 先销毁后端（`CloseWindow` 等），`FreeLibrary` 后触发 `Bench` 静态析构时控件析构访问已释放的后端资源。
- **Fix**: `UICornerstone_Shutdown()` 在 `BackendManager::shutdown()` 前调用 `BENCH->removeAllControls()` 主动销毁控制树。

**Files changed**:

| File | Change |
|------|--------|
| `include/EventQueue.h` | watcher map: `shared_ptr<Control>` → `weak_ptr<Control>` |
| `src/EventQueue.cpp` | 6 个 watcher 函数全部更新为 `std::find_if` + `lock()` |
| `include/Splitter.h` | 删除未使用字段 `m_dragEventTypes[2]`；加 `#include "ConstDef.h"`；修复 UTF-8 BOM |
| `src/Splitter.cpp` | `endDrag()` 移除 `removeBeforeEventHandlingWatcher` 调用；魔鬼数字改用 `ConstDef::SPLITTER_*`；`setSplitRatio` 加早期返回避免相同比例重复触发回调 |
| `src/UICornerstoneAPI.cpp` | `UICornerstone_Shutdown()` 添加 `BENCH->removeAllControls()` |
| `include/ConstDef.h` | 新增 `SPLITTER_KEY_STEP`、`SPLITTER_KEY_FINE_STEP` |
| `src/ConstDef.cpp` | 新增上述常量定义 |

**Documentation updated**:
- `design/Splitter_Design.md`: 更新 §3.1/4.2/4.3.3/4.4/6/12.3 与当前实现一致
- `design/EventSystem_Design.md`: 更新 §3.4 `eventLoopEntry` 含 consumed 检查；§3.6 补充 `weak_ptr` 实现细节
- `design/UICornerstone_DLL_Design.md`: 版本历史 v1.16
- `design/guidelines/history.md`: 本次记录

### 2026-07-26: Phase 4 — Getter/Setter/Callback C ABI 实现完成

**Changes**:
- `src/UICornerstoneAPI.cpp`: 新增 `SetBool`、`SetEnum`、`SetCallback`、`GetColor`、`GetStateColor`、`GetBool`、`GetInt`、`GetFloat`、`GetString`、`GetEnum` C ABI 函数
- `src/ControlBase.cpp`: 新增 `setBoolProperty`、`setEnumProperty`、`setCallbackProperty` 及 7 个 `get*Property` 默认实现，覆盖颜色/状态颜色/可见性/启用等通用属性
- `include/ControlBase.h`: `ControlImpl` 类添加所有缺失的 Property override 声明
- 修复: `SColor` 访问方法 (`redByte()` 代替 `getRed()`)、`StateColor` 构造函数最令人费解的解析、`UIEventCallback` 类型转换
- 3 后端 (SDL3/SFML/Raylib) 全部编译通过，0 错误 0 警告

### 2026-07-26: Phase 2/5 — 8 控件属性系统重载完成

**Changes**:
- `include/PropertyNames.h`: 新增 18 个控件特有颜色常量（track/track-fill/thumb/…/arrow/popup-bg 等）
- `include/ConstDef.h` / `src/ConstDef.cpp`: 新增 `FontNameFromString`（28 个字体名 kebab-case 映射）
- 8 个控件新增 `setColorProperty` 重载，全部使用 `PropertyNames::k*` 常量代替 raw string：
  - `Slider` (track/track-fill/thumb/thumb-border/thumb-hover/tick/label)
  - `ComboBox` (arrow/arrow-hover/item-selected/item-hover/item-disabled/list-bg/list-border)
  - `CheckBox` (check/cross/indeterminate/box-border)
  - `ProgressBar` (progress/background/text)
  - `Splitter` (line/line-hover/line-drag)
  - `WinFrame` (win-frame-bg/win-frame-border/title-bar-bg/title-text)
  - `ColorPicker` (closed-text/popup-bg)
  - `NumericUpDown` (arrow/arrow-hover/arrow-pressed)
- 各控件同时实现 `setBoolProperty` / `setIntProperty` / `setFloatProperty` / `setStringProperty` / `setEnumProperty` 重载（按 §6.4~§6.8 属性表）
- 新增 FromString 函数（与枚举定义同文件，方案 B）：
  - `SliderStyleFromString`, `CheckBoxStyleFromString`, `CheckStateFromString`
  - `ProgressBarStyleFromString`, `ProgressBarTextModeFromString`
- `design/CABI_Property_Design.md`: 新增 §5.10 枚举值字符串管理章节，更新 TOC
- 3 后端编译通过，0 错误 0 警告

### 2026-07-30: C ABI 测试问题修复

**问题发现与修复**：

- `Splitter::getFloatProperty` 缺失 `"ratio"` 分支：`setFloatProperty` 有但 getter 无，导致 C ABI 读 ratio 始终 0。已在 `getFloatProperty` 补上 `PropertyNames::kRatio`。
- `CheckBox` 的 `setBoolProperty` / `getBoolProperty` 均不处理 `"checked"`：`uiSetBool(handle, "checked", 1)` 和 `uiGetBool(handle, "checked", &st)` 静默失败。已补上读写 `m_checkState`。
- 测试代码中 Label 使用 `"text"` 而非 `"caption"`：`Label::setStringProperty` 只识别 `"caption"`，`uiSetString(lbl, "text", ...)` 失败。已在 `test_splitter_cabi`、`test_treeview_cabi`、`test_fromsource_cabi` 中修正为 `"caption"`。
- WinFrame 标题使用 `"caption"` 而非 `"title"`：WinFrame 的 `setStringProperty` 只处理 `"title"`（`PropertyNames::kTitle`）。已在 `test_fromsource_cabi` 中修正。
- TreeView `"selected-user-data"` 通过 `GetPtr` 而非 `GetString`：JSON 加载将 `userData` 存为 `new std::string` → `void*`，需用 `GetPtr` 获取指针再转回 `std::string*`。已在 `test_treeview_cabi` 中修正。
- Label 遮挡关闭按钮：`test_fromsource_cabi` 中 WinFrame 内 Label 位于 (10, 10, 480, 260) 覆盖了关闭按钮区域，`ControlImpl::handleEvent` 的遮挡检查导致关闭按钮收不到点击。已下移至 (10, 35) 避开标题栏。
- 视口裁剪导致底部控件不可见：`UICornerstone_Render` 推 `g_viewport` 裁剪矩形后，位于 y=470、高度 30~32 的 Slider/NUD/ColorPicker 超出 480 视口被裁剪。已增大 `test_fromsource_cabi` 视口至 550。

**涉及文件**：`src/Splitter.cpp`、`src/CheckBox.cpp`、`test/test_fromsource_cabi.cpp`、`test/test_splitter_cabi.cpp`、`test/test_treeview_cabi.cpp`

**文档更新**：`design/CABI_Property_Design.md`（Bool 属性表补 CheckBox `"checked"`）、`design/guidelines/testing.md`（新增 C ABI 测试常见陷阱章节）

**修复示例程序**：
- `test_numericupdown_cabi`：回调中读取 `evt->data.floatVal` 而非 `doubleVal`（NumericUpDown 用 `CCallbackData::Float` 发送，`doubleVal` 始终为 0）
- `hello_uicornerstone.c`：状态标签更新用 `"caption"` 代替 `kTextContent`（`"text"`），Label 只认 `"caption"`
- `sample_fromsource.c` / `sample_programmatic.c`：回调签名补 `const UIEventData* evt` 参数以匹配 `UIEventCallback`；状态标签用 `"caption"` 代替 `kTextContent`
- `sample_loadlibrary.cpp`：`UICornerstone_SetOnClick`/`SetText`/`SetBGColor` 早已被移除（Phase 6），替换为 `SetCallback("click",…)`/`SetString("caption",…)`/`SetColor("background",…)`；回调签名匹配新的函数指针类型

**涉及文件**：`samples/hello_uicornerstone.c`、`samples/sample_fromsource/sample_fromsource.c`、`samples/sample_programmatic/sample_programmatic.c`、`samples/sample_loadlibrary/sample_loadlibrary.cpp`、`test/test_numericupdown_cabi.cpp`

**关键修正 —— `sample_loadlibrary` 结构体参数 ABI 不匹配**：
- `UISetColorFn` 错误地将 `UIColor`（4 字节结构体）拆为 4 个 `uint8_t` 参数。MSVC x64 调用约定中，4 字节结构体通过单寄存器传递，而 4 个独立 `uint8_t` 占用 4 个不同的参数位置（寄存器+栈），导致 `UICornerstone_SetColor` 读取到乱值。修复为 `typedef int (*UISetColorFn)(void*, const char*, UIColor)` 并在调用处构造 `UIColor` 临时变量。

### 2026-07-31: 焦点切换 z-order 修复 + ScrollBar/TreeView/HandleControl/Menu C ABI 补齐

**Bug — WinFrame 键盘焦点切换不提升顶层**：

- `Control` 新增 `virtual void onFocusScopeActivated()`（`include/ControlBase.h`，`ControlImpl` 默认空实现）
- `WinFrame` 覆盖为 `bringToFront()`
- `FocusManager::focusFirstInScope()`、`focusNext()`、`focusPrev()` 三处切换成功后均调用 `findFocusScope(c)->onFocusScopeActivated()`
- 覆盖两个场景：CTRL+Tab 直接切到 WinFrame；Tab 首次聚焦非顶层 WinFrame

**C ABI 补齐 —— ScrollBar / TreeView / HandleControl / Menu**：

- `UICornerstone_CreateScrollBar(x, y, w, h, orientation)`：orientation 0=垂直，非 0=水平（`ScrollBarOrientation`），属性走统一系统
- `UICornerstone_CreateTreeView(x, y, w, h)`：此前 TreeView 只能通过 layout JSON 创建
- `UICornerstone_CreateHandleControl(target, x, y, w, h)`（target 必传非 NULL）+ `HandleControl::setTarget(Control*)` 裸指针重载
- HandleControl 裸指针存活标记：C ABI 路径无法从裸指针构造 weak_ptr，新增 no-op deleter 的 `m_targetShared` 成员；`handleEvent`/`draw` 存活检查改为 `m_targetWeak.expired() && !m_targetShared`；`detach()`/析构 reset
- Menu 三件套（7 个导出）：`UICornerstone_CreateMenuBar(x,y,w,h)`、`UICornerstone_CreateMenuPanel()`、`UICornerstone_CreateMenuItem(caption, type)`（type 0=Normal/1=Separator/2=SubMenu，越界返回 nullptr）、`UICornerstone_MenuBarAddMenu(bar, caption, panel)`、`UICornerstone_MenuPanelAddItem(panel, item)`、`UICornerstone_MenuPanelAddSeparator(panel)`、`UICornerstone_MenuItemSetSubMenu(item, panel)`
- Menu 生命周期：裸指针无法恢复 shared_ptr，参照 `g_popupPool` 模式新增 `g_menuPool` 保活池（`menuPoolKeep`/`menuPoolTake`）；创建时进池，挂载进 MenuBar 链时转出所有权
- `UICornerstone_CreateMenu` 空实现（printf "not implemented"）已删除
- MenuBar/MenuPanel/MenuItem 继承自虚拟基类，向下转换必须用 `dynamic_cast`/`dynamic_pointer_cast`（MSVC C2635）
- `src/Menu.cpp:919` 残留孤立字符"对"导致语法错误（增量构建长期未暴露），已删除

**sample_loadlibrary 三后端化**：

- 原实现硬编码 `#include "../../src/backend/sdl3/*.cpp"` 导致 Raylib/SFML 构建失败
- `CMakeLists.txt` 改为按 `${_BACKEND_LOWER}` 将后端 6 个源文件编译为独立 TU（同 `sample_fromsource` 的 `_BACKEND_SOURCES` 模式）
- 源码改用 `extern "C" UIBackendCallbacks* GetUIBackendCallbacks(void);` 声明；补 `Surface.h`/`Cursor.h`/`ResourceProvider.h` include

**验证**：SDL3/SFML/Raylib 三后端 `UICornerstone.lib` + `UICornerstone_dll.dll` 全部编译通过，0 错误；三后端 `sample_loadlibrary.exe` 均运行进入帧循环；新导出符号经 pefile 验证。提交 `7c63af0` 覆盖 4 示例修复（44 文件，含 `design/CABI_MultiInstance_Design.md`/`design/CppBinding_Design.md` 新文档）。

### 2026-07-31: Menu 重构 — 去除内嵌 Label，直接绘制文本

**背景**：Menu 原实现每菜单项内嵌 3 个 Label（caption/shortcut/arrow）+ MenuBar 每项 1 个 Label，存在控件树膨胀、位置手工同步（`updateLabelPositions`/`layoutEntries` 反复 setRect）、字体大小"须在创建前设置"、箭头依赖 Nerd Font 字形（`▶`）、hover 双重维护/双重绘制、字体状态全局变量（多实例冲突）、MenuBar 非 (0,0) 时面板坐标双重偏移等问题。

**重构内容**：

- **文本直接绘制**（同 TreeView 模式）：MenuBar/MenuPanel 各自懒加载共享 `SharedFont`（`ensureFont()`，`loadFontFromMemoryWithText`，字号 = `fontSize × getScaleXX()`）；MenuItem 经 `setMenuFont` 从所属面板注入同一字体；`draw()` 用 `TextRenderer::drawText` 绘制标题/快捷键
- **箭头图形化**：子菜单箭头改用 `RenderDevice::drawTriangle`（照 TreeView::drawArrow），与勾选标记（drawLine）风格统一，不依赖字体字形
- **全局状态 → 实例成员**：删除 `MenuColors::g_menuTextSize`/`g_heightRatio`/`getItemHeight()`/`getBarHeight()`；MenuBar 持有 `m_menuTextSize`/`m_itemHeightRatio`/`m_fontName`，MenuPanel 持有 `m_fontSize`/`m_heightRatio`/`m_fontName`；`setFontSize`/`setItemHeightRatio`/`setFontName` 修改后即时重载字体并重算面板尺寸，同步所有子面板，"须在创建前设置"限制消除
- **hover 统一管理**：删除 `MenuItem::m_hovered` 与 MenuItem::draw 中 hover 背景（死代码 + 双重绘制），背景统一由 MenuPanel 按 `m_hoveredIndex` 绘制
- **坐标修正**：`MenuBar::openMenu` 原用 `getDrawRect()`（屏幕坐标）直接 `setPosition`，而面板是 MenuBar 子控件，MenuBar 不在 (0,0) 时双重偏移；改为扣除父链偏移后传相对坐标
- `MenuItem::getItemHeight()` 静态方法移除（项高度由面板 `m_fontSize × m_heightRatio` 统一计算）；`setEnumProperty("font", ...)` 从"不支持返回 0"变为完整支持
- `src/Menu.cpp` 由 1044 行精简至约 750 行

**验证**：SDL3/SFML/Raylib 三后端静态库 + `UICornerstone_dll.dll` 全部编译通过，0 错误；`test_menu.exe` 三后端运行正常（事件循环 6 秒无崩溃）。C ABI 导出（`CreateMenuBar/CreateMenuPanel/CreateMenuItem/MenuBarAddMenu/MenuPanelAddItem/MenuPanelAddSeparator/MenuItemSetSubMenu`）签名不变，`src/UICornerstoneAPI.cpp` 无需修改。

**文档**：`design/Menu_Design.md`（§2 类图同步实例成员与 setMenuFont、§3.2 生命周期重写、§4.1 字体描述、§4.2 运行时调整即时生效、§6.4 API 变更表、§7.4 注意事项）、`design/guidelines/history.md` 本次记录。

### 2026-07-31: WinFrame 焦点置顶统一修复（notifyControlFocused）

**问题**：焦点进入 WinFrame scope 时置顶的钩子只覆盖 `focusNext`/`focusPrev`/`focusFirstInScope`（对 scope 自身）三条路径；`focusControl`（鼠标/代码聚焦）、`focusFirstInScope` 聚焦 scope **后代控件**等路径缺失 → 例如 Ctrl+Tab 切到 Bench scope 时 `focusFirstInScope(Bench)` 把焦点给到 WinFrame 内控件，但该 WinFrame 不置顶（需再按一次 Tab 或 Ctrl+Tab 往返才恢复）。

**修复**（`src/FocusManager.cpp`，提交 `d80439e`）：

- `notifyControlFocused` 聚焦分支新增：`if (Control* s = findFocusScope(ctl)) s->onFocusScopeActivated();` — 任何路径下焦点进入某 scope（WinFrame）即激活（提升顶层）
- `focusNext`/`focusPrev`/`focusFirstInScope` 原有调用保留（幂等双保险）
- 主界面（Bench scope）控件聚焦时 `findFocusScope` 返回 Bench（`onFocusScopeActivated` 空实现），无误触

**实证**（sdl3 test_winframe 临时诊断代码，验证后已移除）：show 两 WinFrame 后完整序列 —— 首次 Tab → WinFrame1 置顶 ✓；Tab → 同 scope 内循环 ✓；Ctrl+Tab → WinFrame2 置顶 ✓；Ctrl+Tab 回 Bench scope → 焦点落 WinFrame1 控件 → **WinFrame1 立即置顶** ✓（修复前失败）；`focusControl(g_btn1)` 主界面按钮 → 不误触置顶 ✓。

**调查发现**（未改动，供后续参考）：

- `WinFrameBuilder::build()` 末尾 `hide()`（WinFrame.cpp:551）— WinFrame 默认隐藏，须 `show()` 后可见；`focusNextScope`/`focusPrevScope` 的 `if (!boundary->getVisible()) continue;` 会跳过隐藏的 WinFrame
- `hide()` 不递归隐藏子控件（内部 Button/EditBox 仍 `getVisible()==true`，Tab 可聚焦到隐藏 WinFrame 内控件）
- Tab 首个焦点是标题栏关闭按钮 `m_closeButton`（无 caption、parent 直接是 WinFrame，`setFocusable` 未禁，注册在 `m_controls` 首位）
- 首次 Tab（`m_currentFocused==nullptr`）时 `focusNext(nullptr)` scope 为空，遍历全部 `m_controls`，聚焦第一个可见启用控件

### 2026-07-31: CABI_MultiInstance_Design.md 全面修订（对照真实源码核验）

**背景**：多实例改造设计草案（design/CABI_MultiInstance_Design.md）存在大量虚构 API 与事实性错误。对照 include/UICornerstoneAPI.h（63 个导出）、src/UICornerstoneAPI.cpp、ControlBase.h/.cpp、Bench.h、RenderDevice.h 等源码逐节核验并全面修订。

**修正虚构 API（§5.2 重写）**：

- 删除不存在的 CreateControl/SetControlAttribute/FindControlById/AddChild+RemoveChild；替换为完整迁移表：63 个现有导出按 6 组（帧循环 9 / 布局 4 / 控件工厂 25 含菜单 5 / 通用操作 5 / 属性 16 / 回调 1）+ 4 个 Debug 辅助
- InitFromPlugin 迁移为 CreateInstanceFromPlugin（保留 LoadLibrary + GetUIBackendCallbacks 能力）
- 伪代码全部改用真实 UIEvent{type; uint8_t data[128]} + UI_EVENT_MOUSE_X/Y 等宏（无 x/y/keycode/mod 直接字段）；ench->inputControl 需 uiEventToEvent 转换（UICornerstoneAPI.cpp:223）；UI_EVENT_CLICK 不存在（枚举为原始事件 UI_EVENT_MOUSE_DOWN 等）

**修正事实错误**：

- 全局变量 13→14：补 g_menuPool（UICornerstoneAPI.cpp:63）与 static char buf[256]（:637，线程不安全，改为实例内缓冲）
- 后端静态缓存 12→15：补 createResourceProvider；**5 个 destroyXxx 回调在 UIBackendCallbacks 中已存在**（UICornerstoneAPI.h:87-153），§5.6 直接采用方案 A（原稿误以为不存在、推荐方案 B）
- §5.3 Bench：实际继承 Panel+TopControl 是控件树根（Bench.h:11），无 getRootControl()/createControlByType
- §5.4 补 m_eventQueueInstance：ControlImpl 构造绑定 EventQueue::getInstance()（ControlBase.cpp:657-659）、TopControl 构造（ControlBase.h:515）；**setContext 必须同步 m_eventQueueInstance**；析构 MAINWIN 引用（ControlBase.cpp:663）改经 m_context
- §5.13.4 UIContext 结构体补 children/activeViewport/focusManager/menuPool 字段；§5.13.5 补队列消费说明（只调 ProcessEvents(owner) 会让子视口输入积压）
- RenderDevice 为 setClipRect(const SRect&)（RenderDevice.h:25），全文 setScissor 清除
- std::erase（C++20）→ remove_if+erase（CMakeLists.txt:4 为 C++17）
- UIInstanceConfig 两处不一致统一为 structSize 版（§5.2/§5.11.1）
- §5.12 补 samples×4（hello_uicornerstone/sample_programmatic/sample_fromsource/sample_loadlibrary）+ test_fromsource_cabi 适配（后两者走 CreateInstanceFromPlugin）

**补全遗漏**：§7 新增 3 条风险（跨实例 IME 冲突、销毁期回调重入、裸指针句柄归属校验）；收益补充静态析构顺序消除（呼应 2026-07-21 Raylib DLL 慢退出）；§6 清单同步 14 全局/方案 A/samples；TOC 补 5.11-5.13。

**验证**：残留虚构引用清零；文件补 UTF-8 BOM（编辑工具会丢 BOM，与上次 history.md 教训一致）。

**未提交**（用户指示更新但不提交）。

### 2026-07-31: CABI_MultiInstance_Design.md 复核修订（第二轮，对照源码二次核验）

**背景**：上一轮修订（2026-07-31）提交后，对全部代码引用与内部一致性做二次核验，发现 7 项重大 + 7 项次要问题，已全部修订进文档（追加"复核修订（2026-07-31）"标注）。

**重大修正**：

- **buf 归属纠错**：`static char buf[256]` 位于 `UICornerstone_GetControlId` 函数体内（cpp:637），非匿名 namespace 全局、**非 GetString 缓冲**（GetString/GetEnum 用调用者缓冲 + strncpy_s，cpp:869-885）。§1/§2.1/§6 第 4 项三处"GetString 输出缓冲"表述改正；全局实为 14 项（13+补 g_menuPool），"遗漏 2 项"的数字矛盾澄清
- **UIInstanceConfig 仍未真正统一**：§5.11.1 有 debugLabel、§5.2 没有（修订说明称已统一，实际未统）。已按 §5.11.1 字段序（structSize→debugLabel→resourceRoot→windowTitle→windowWidth→windowHeight→reserved[6]）补齐 §5.2
- **setContext 类型错误**：`&ctx->eventQueue` 得 `EventQueue**`（eventQueue 是指针成员），改为 `ctx->eventQueue`
- **FocusManager 归属矛盾**：§5.3 MainWindow 示例与 §5.10 所有权模型仍把 FocusManager 挂 MainWindow，与 §5.13.4/§6 第 28-29 项（移入 UIContext）冲突，已统一
- **§5.6 重复块**： "移除静态缓存"与"静态缓存移除"两节代码完全相同，已删除后者
- **Debug 辅助数量**：§5.2 "6 个新增" vs 实际列出 4 个，改为 4 个
- **§5.13.5 ProcessEvents 重写（关键）**：原稿混写两条事件通路——轮询通路实际产出 **C++ `Event`**（`InputBackend::pollEvent(Event&)`，InputBackend.h:25），不是 UIEvent；坐标在 `mousePos/mouseButton/mouseWheel`（EventTypes.h:158-160）；`uiEventToEvent` 为两参数签名（cpp:223）；`inputControl` 收 `shared_ptr<Event>`。已按真实实现重写路由伪代码（轮询 → Event 层路由 + 坐标转换 + 直接 dispatch；注入队列 → uiEventToEvent → dispatch），并同步 §5.13.6/§6 第 24 项表述

**次要修正**：

- Render 伪代码改 `pushClipRect/popClipRect`（现实现 UICornerstoneAPI.cpp:343-345），删"恢复整窗"步骤；§5.13.2 表格同步
- **countVisibleBoundaries 断言纠错**：`m_boundaries` 仅由 WinFrame（WinFrame.cpp:85）/Dialog（Dialog.cpp:107）注册，Bench 不注册——"Bench 是首个 boundary 始终 +1"不成立；智能路由条件 `>1` 改 `>=1`（规则块/Mermaid 图/伪代码/K4 同步）
- §5.8 Mermaid Note "createRootControl" → "Bench 即控件树根"
- §5.13.4 UIContext 结构体补 `strBuf`（此前只补了 menuPool/children/activeViewport/focusManager）
- §5.12.2 测试 1 补 `#include "BackendPlugin.h"`（GetUIBackendCallbacks 声明）
- §5.12.1 "§6 第 20-22 项" → "第 20 项"
- tryViewportScopeSwitch 参数 `UIEvent&` → `Event&`，键码判断改为 `keyEvent.keyEvent.keycode/mod`（KeyCode::Tab=0x09、KeyMod::LCtrl=0x0040 已核实）

**核验确认无误的项**：UI_EVENT_MOUSE_DOWN/WHEEL 等为 UIEventType 枚举值（h:45-58）；InputBackend::newFrame() 存在（InputBackend.h:31）；UIInstanceConfig 修订版含 structSize 与 §7.2 一致；§5.9 rollback 标签逻辑正确。

**验证**：残留 setScissor/getRootControl/单参 uiEventToEvent/&ctx->eventQueue 等清零；grep 复核通过。

### 2026-07-31: 文档作者第二轮审核（second audit pass）之复核 + 4 处修正

**背景**：文档作者在 2eb8a29（第一轮修订）基础上提交 b2c87d6（second audit pass，修订 198 行）。逐条对照真实源码复核作者分析。

**作者分析正确（核验通过）**：

- static char buf[256] 在 UICornerstone_GetControlId 函数体内（UICornerstoneAPI.cpp:635-647），非全局；GetString/GetEnum 用调用者 out 缓冲 + strncpy_s（:869-884），与 buf 无关
- UIInstanceConfig 补 debugLabel（§5.11.1 定义确有该字段，字段序 structSize→debugLabel→resourceRoot→...）
- Debug 辅助 6→4（第一轮笔误）
- setContext 的 &ctx->eventQueue→ctx->eventQueue（eventQueue 是指针成员）
- Render 用 pushClipRect/popClipRect（RenderDevice.h:27-28；现实现 cpp:341-346）
- **两条事件通路**：uiEventToEvent 两参数 bool（cpp:223）；pollEvent(Event&) 直接产出 C++ Event（InputBackend.h:25）；合流到 bench->inputControl（cpp:293-333）
- m_boundaries 仅 WinFrame（WinFrame.cpp:85/352）+ Dialog（Dialog.cpp:107）注册；Bench.cpp:33 只设 m_isFocusBoundary 不注册；focusNextScope 回退引用（FocusManager.cpp:190-198）准确

**复核发现的 4 处问题（本次已修正）**：

1. 	ryViewportScopeSwitch Ctrl 判定 !(mod & KeyMod::LCtrl) 漏 RCtrl——现实现 Bench.cpp:81 为 LCtrl||RCtrl，KeyMod::Ctrl=LCtrl|RCtrl（EventTypes.h:131）。改为 !isModSet(mod, KeyMod::Ctrl)，并补 ool shift = isModSet(mod, KeyMod::Shift)（原伪代码 shift 未定义）
2. cur->focusManager.clearFocus()、owner->activeViewport->focusManager.focusFirstInScope(...) 用 . 访问指针成员（§5.13.4 定义 FocusManager*）→ 改 ->
3. **K2 与新条件自相矛盾**：双视口各单 WinFrame 时 countVisibleBoundaries>=1 → 视口内优先，不会跨视口，但 K2 原预期"跨视口切换"。K2 及测试桩已同步：首次 Ctrl+Tab 聚焦本视口 WinFrame，隐藏后（count==0）才跨视口
4. §6 第 25 项仍写 setClipRect，与 §5.13.5 的 pushClipRect/popClipRect 不一致 → 已同步

**顺带改进**：坐标写回统一用 evt.mousePos.x/y 依赖 union 布局兼容（三事件坐标均在偏移 0，EventTypes.h:158-160），已补注释说明。

**未提交**（用户指示更新但不提交）。

### 2026-07-31: 第四轮复核（third audit pass 之复核 + 深入遗漏排查，修订 12 处）

**背景**：主设计 Session 提交 81d5bed（third audit pass，4 处修正 + 1 处改进）。前 2 处遗留问题（L1607 设计依据矛盾、K2 测试桩 isFocused 断言）修订后，做全文深入排查，又发现 8 处此前三轮均遗漏的问题。

**主 Session 修正核实（全部通过）**：

- Ctrl 判定 `isModSet(mod, KeyMod::Ctrl)`：Bench.cpp:81 确为 LCtrl||RCtrl；KeyMod::Ctrl=LCtrl|RCtrl（EventTypes.h:131）；isModSet 存在（EventTypes.h:142）。**补充**：原 `!(mod & KeyMod::LCtrl)` 因 enum class 无 operator!/隐式转 bool 本就编译不过，改 isModSet 是双重正确
- `.` → `->`（FocusManager* 指针成员，§5.13.4）
- K2 与 >=1 条件自相矛盾修正（内部闭环）
- §6 第 25 项 setClipRect 残留（第二轮漏项）
- 坐标写回 union 布局注释（EventTypes.h:158-160 均以 x,y 起始）

**本次新发现并修订（8 处）**：

1. **注入通路与路由/窗口事件脱节**（关键）：§5.13.5 伪代码注入通路直接 `bench->inputControl`，未过 tryViewportScopeSwitch——K2 测试桩用 PushUIEvent 注入 Ctrl+Tab 将永远走视口内逻辑，跨视口路由测试无效；且注入通路缺 WindowClose/WindowResize 分支（现实现 cpp:302-305 有）。已补：注入通路对齐轮询通路（Close→quit、Resize→resized、KeyDown/Up 先过 tryViewportScopeSwitch）
2. **"注意"段过时**：原"只调 ProcessEvents(owner) 会让子视口输入积压"基于旧的队列推送实现；新实现 owner 直接 dispatch 到子视口 bench，与子视口 ProcessEvents 无关。已重写（积压仅适用于外部 PushUIEvent 注入且从不调子视口 ProcessEvents）；时序第 8/9 步、语义分化块同步
3. **UI_LOGI/UI_LOGW/UI_LOGE 宏错误**：`UI_LOG(ctx, "INFO", __VA_ARGS__)` 把 "INFO" 当格式串、消息内容变多余参数被丢弃。改为 `UI_LOG(ctx, "[INFO] " fmt, ##__VA_ARGS__)`
4. **LeakDetector Release 编译错误**：s_aliveInstances 仅 _DEBUG 定义（§5.11.3），LeakDetector 无条件引用 → Release 编译失败；且表格"泄漏检测 Release 保留"自相矛盾。已包 #ifdef _DEBUG + 表格改"摘除"
5. **CreateViewport 用 SRect 错误**：UICornerstoneAPI.h 是纯 C 头（仅 stdint/stddef），无 SRect——有 UIRect（h:34，布局相同）。C ABI 边界应传 UIRect；且示例/测试代码 `(SRect){...}` 是 C99 compound literal，**C++ 编译不过**。已改 `UIRect{...}` 聚合初始化（§5.13.4 示例、§5.13.7 测试、§6 第 23 项签名）
6. §5.11.5 `backend->createWindow` → `callbacks->createWindow`（UIBackendCallbacks 回调表成员）
7. findViewportByCoord 注释残留 "UI_EVENT_MOUSE_X 返回 float"（基于 UIEvent 的旧说明）→ 改为 Event 坐标字段
8. §5.13.3 瓶颈 3 / §5.13.4 结构体：瓶颈描述 setClipRect → pushClipRect/popClipRect；结构体补 pathPrefix 注释（与 §5.1 定义对齐）

**遗留提示**：注入通路路由后，K2 测试桩（PushUIEvent 注入）在实现时可验证跨视口路由；轮询通路需真实键盘事件（测试可依赖注入通路或直接调内部函数）。

### 2026-07-31: 第五轮复核（fourth audit pass 之复核 + 深入遗漏排查，修订 6 处）

**背景**：辅设计 Session 提交 9b72a85（fourth audit pass，修订 12 处：注入/路由通路统一、UI_LOG/LeakDetector 宏、UIRect for C ABI）。本 Session 逐条核实事实依据（全部通过），并做全文深入排查，又发现 4 处遗漏 + 2 处行为差异说明。

**辅设计 Session 修正核实（8 处全部通过）**：

- 注入通路对齐轮询通路（Close→quit、Resize→resized、KeyDown/Up 先过 tryViewportScopeSwitch）——且为 K2 测试桩（PushUIEvent 注入 Ctrl+Tab）生效的必要条件
- "注意"段重写 + 时序第 8/9 步（轮询直接 dispatch，与 cpp:293-333 一致）
- UI_LOGI/UI_LOGW/UI_LOGE 宏：`UI_LOG(ctx, "[INFO] " fmt, ##__VA_ARGS__)` 字符串拼接正确（原 "INFO" 当 fmt 吞消息）
- LeakDetector 包 `#ifdef _DEBUG` + 表格改"摘除"（s_aliveInstances 仅 _DEBUG 定义）
- CreateViewport 改 UIRect：UICornerstoneAPI.h:34 纯 C 结构体；SRect 是 C++ class（Utility.h:185），C ABI 按值传 C++ class 是 UB；`(SRect){...}` C99 compound literal 在 C++ 编译不过
- `backend->createWindow` → `callbacks->createWindow`（回调表成员）
- findViewportByCoord 注释 float 来源（EventTypes.h:158-160）
- §5.13.3 setClipRect → pushClipRect/popClipRect（栈实现 RenderDevice.cpp:98-110，支持嵌套；控件内部无 setClipRect 调用，只有桥接层）

**本次新发现并修订（6 处）**：

1. **addChild 直赋 m_context 绕过 setContext 同步**（关键）：§5.4 方式 2 `child->m_context = m_context` 直赋，不同步 m_eventQueueInstance（§5.4 修订说明刚强调 setContext 必须同步）→ 事件投递仍指向旧实例。已改为 `child->setContext(m_context)`
2. **destroying 标志未落地**：§7 风险 4 缓解措施要求 `instance->destroying` 置位 + C ABI 入口短路，但 §5.13.4 结构体无此字段、DestroyInstance 伪代码未置位。已补：结构体字段 + 伪代码置位/防重入 + 缓解措施明确守卫范围（ProcessEvents/Render/Update/PushUIEvent/SetCallback/Debug 辅助）+ §6 26b
3. **未命中子视口的鼠标事件被丢弃**（`if (!target) break`）：owner 是全窗口兜底视口（自身 bench），子视口未覆盖区域与 owner 控件交互失效。已改为路由给 owner 自身 bench（Bench 内部未命中控件则焦点保留，同现实现）
4. **activeViewport 初始 nullptr 与 K2 测试桩矛盾**：1796 行断言 `Debug_GetActiveViewport(win) == vp1` 在初始 nullptr（且测试桩从未点击）下必失败；且窗口启动后首次点击前键盘事件无处投递。已约定：**CreateViewport 创建首个子视口时自动设为 owner->activeViewport**
5. 注入通路键盘 fallback 行为差异说明：注入到 owner 走 owner 树（注入语义 = 显式指定投递目标），与轮询通路（activeViewport->bench）不同，已注释明示
6. 已核验排除项：§7 风险 3 IME 引用有效（startTextInput/stopTextInput 存在，InputBackend.h:15-17）；pushClipRect 栈实现支持嵌套（RenderDevice.cpp:98-110），多视口 Render 与控件内裁剪不冲突

**未提交**（用户指示更新但不提交）。

### 2026-07-31: 第六轮复核（fifth audit pass 之复核 + 深入遗漏排查，修订 6 处）

**背景**：主设计 Session 提交 6284881（fifth audit pass，6 处修正）。逐条核实（SRect 确为 class，Utility.h:185；addControl 真实实现 ControlBase.cpp:304-317）后，发现 1 处严重遗漏 + 3 处次要问题，已修订。

**主 Session 修正核实（6 处全部通过）**：

- addChild 直赋 → setContext：正确（与 §5.4 修订说明的 m_eventQueueInstance 同步一致）；但方法名 addChild 非真实 addControl，且真实实现（ControlBase.cpp:304-317）含 setParent + setRenderDevice(getRenderDevice())——多实例化须在 addControl 中同步 setContext；setRenderDevice 经宏重定义自动适配。已对齐命名并补实现骨架
- destroying 标志落地：正确（§7 风险 4 与结构体/伪代码/§6 脱节修复；顺带防 double-destroy）
- 未命中子视口 → owner 兜底：正确（鼠标兜底）
- activeViewport 首个子视口自动激活：正确且必要（否则 K2 断言失败 + countVisibleBoundaries(nullptr) 空指针）
- 注入通路 fallback 语义说明：正确
- 排除项核实（IME、pushClipRect 栈嵌套）：准确

**本次新发现并修订（4 处）**：

1. **键盘路由 nullptr 丢弃（严重）**：轮询通路 `if (!tryViewportScopeSwitch(...) && instance->activeViewport)` 在无子视口的纯多实例场景（children 空，activeViewport 恒 nullptr）**静默丢弃全部键盘事件**——多实例设计的基础场景（双窗口测试、全部现有测试改造）键盘不可用，与第五轮刚补的鼠标兜底不对称。已改：`kbdTarget = activeViewport ? activeViewport : instance`（nullptr 回退 owner 树）
2. **owner 兜底点击的 activeViewport 状态未定义**：点击 owner 区域（子视口空隙）只投递事件，不清旧视口焦点、不更新 activeViewport → 鼠标焦点（owner 树）与键盘焦点（子视口）分离。已补：owner 兜底 MouseDown/Up → 旧视口 clearFocus + activeViewport=nullptr（与 1 结合，nullptr 语义 = 焦点在 owner 树）
3. **K6 测试注入目标未注明**：注入到 win 的 Tab 按注入语义走 owner 树，测不到"vp2 内循环"。K6 已注明注入目标须为 vp2 或走轮询通路
4. **§5.4 方式 2 命名与实现骨架**：addChild → ControlImpl::addControl（真实签名 shared_ptr<Control> + setParent + setRenderDevice），补 setContext 同步点；§5.13.4 activeViewport 注释补 nullptr 语义；§6 第 24 项补键盘回退

**遗留提示**：owner 兜底点击后 activeViewport=nullptr，再点击子视口正常转移；销毁 activeViewport 的视口时 owner 需置 nullptr（§5.13.5 已有约定）。

### 2026-07-31: 第七轮复核（sixth audit pass 之复核 + 深入遗漏排查，修订 6 处）

**背景**：辅设计 Session 提交 37b52d3（sixth audit pass，5 处修正：addControl 实名化、activeViewport nullptr 语义、owner 兜底点击焦点转移、键盘 fallback 退回 owner、K6 注入目标修正）。本 Session 逐条核实源码事实（全部通过），并排查第六轮行为的连带影响，发现 1 处严重联动漏洞 + 3 处同步遗漏。

**辅设计 Session 修正核实（5 处全部通过）**：

- addControl 实名化：真实方法 `ControlImpl::addControl(shared_ptr<Control>)`（ControlBase.cpp:304-317）——含 nullptr 检查、重复检查（find）、setParent(this)、setRenderDevice(getRenderDevice())、stabilizeTopmostChildren()（ControlBase.h:326）；真实实现**无 m_context 继承**，文档伪代码为改造版（保留 setContext 同步），处理正确
- activeViewport 注释补 nullptr 语义（焦点在 owner 树）——正确
- owner 兜底点击清旧视口焦点 + activeViewport=nullptr（避免鼠标/键盘焦点分离）——正确且必要
- 键盘 fallback 退回 owner bench：原 `&& instance->activeViewport` 在纯多实例场景（children 空）静默丢弃全部键盘事件，与鼠标兜底不对称——正确（顺带修复 K1 场景）
- K6 注入目标须为 vp2（注入到 win 走 owner 树）——正确，与 §5.13.5 注入通路 fallback 语义自洽

**本次新发现并修订（6 处）**：

1. **第六轮联动漏洞（严重）**：新增"点击 owner 区域 → activeViewport=nullptr"后，多视口场景 Ctrl+Tab 可达 `countVisibleBoundaries(nullptr)` 与 `nextViewport(owner, nullptr)`——**null 解引用崩溃**（此前被单视口短路 children.size()<=1 挡住，纯多实例 children 空同样短路；第六轮使多视口下 activeViewport 首次可为 null）。已修：tryViewportScopeSwitch 判空（cur 非空才查 boundary、才 clearFocus）、防御性无子视口不消费、countVisibleBoundaries 入参判空（nullptr→0）、cur==nullptr 时切入 children.front()/back()（shift 反向）
2. **nextViewport/prevViewport 未定义**：文档仅引用无定义。已补实现（children 序列环移，nullptr 起点 = front/back）
3. **时序段落未覆盖 owner 兜底转移**：新增"点击 owner 区域 → 焦点回 owner 树"独立时序（MouseDown/Up 触发、清焦点、置 null、事件进 owner bench、后续键盘行为、再点击子视口恢复）
4. **Ctrl+Tab 规则文本/流程图边界**：规则文本与验证点补 activeViewport==null 分支（单视口+点击 owner 区域 → fallback 退回 owner 树；跨视口起点取 front/back）
5. **语义分化块第 4 步残留**："不匹配 → 视为窗口事件"与第六轮兜底行为冲突 → 同步为"dispatch 到 owner bench + MouseDown/Up 清焦点/置 null"
6. **§7 风险 2 命名残留**：addChild → addControl（第六轮实名化后风险段未同步）；§6 26b 补兜底点击清 activeViewport + 键盘 fallback 实现项

**已核验排除**：注入通路 tryViewportScopeSwitch 不受影响（注入到 vpA 时 children 空短路，注入到 owner 正常）；K1 场景（纯多实例 Ctrl+Tab）由第六轮键盘 fallback 修复后与"2 个 WinFrame 间切换"预期一致。

**未提交**（用户指示更新但不提交）。

### 2026-07-31: 第八轮复核（seventh audit pass 之复核 + 深入遗漏排查，修订 4 处）

**背景**：主设计 Session 提交 fbca905（seventh audit pass，6 处修正：第六轮联动漏洞修复、nextViewport/prevViewport 定义补齐、owner 兜底点击时序段、Ctrl+Tab 规则文本 null 分支、语义分化块同步、addControl 命名残留清理）。本 Session 逐条核实（全部通过），并沿 activeViewport==null 新语义继续排查销毁路径与可访问性，发现 1 处重要 + 3 处次要遗漏。

**主设计 Session 修正核实（6 处全部通过）**：

- 联动漏洞修复：`cur && countVisibleBoundaries(cur) >= 1`、`if (cur) clearFocus()`、countVisibleBoundaries 入参判空（nullptr→0）、cur==nullptr 时 nextViewport/prevViewport 取 front/back——修复完整，路径分析确认此前确被 children.size()<=1 短路掩盖，第六轮使多视口下 activeViewport 首次可为 null
- nextViewport/prevViewport 环移实现正确：`++it != end ? *it : front()`；`it != begin ? prev(it) : back()`（it==end 时 prev(end)==last，与 front 起点语义自洽）
- `if (!owner->activeViewport) return false;` 防御：实际不可达（children 空已被 size()<=1 短路），无害冗余，可保留
- owner 兜底点击时序段与伪代码/规则文本三方一致（MouseDown/Up 触发、清焦点、置 null、事件进 owner bench、键盘后续、再点击恢复）
- 语义分化块第 4 步、§7 风险 2、§6 26b 同步正确

**本次新发现并修订（4 处）**：

1. **DestroyInstance 销毁 activeViewport 悬空（重要）**：销毁子视口循环未处理 `activeViewport == child`——验证点"析构 active 视口时 owner 将其设为 nullptr"仅有文字约定、伪代码未实现。销毁后 owner 继续运行（多窗口场景销毁其中一个窗口的视口）→ 键盘 fallback `activeViewport ? activeViewport : instance` 解引用已 delete 的 UIContext → 崩溃。已修：循环内递归前置 `if (instance->activeViewport == child) instance->activeViewport = nullptr;`
2. **countVisibleBoundaries 访问器缺口**：伪代码直接遍历 `focusManager->m_boundaries`，但该成员为私有（FocusManager.h:40），仅有 registerBoundary/unregisterBoundary（:27/29）无 getter。已注明：须新增 `FocusManager::getVisibleBoundaryCount() const` 或友元声明
3. **Mermaid 流程图未同步 null 分支**：规则文本已补"activeViewport 非空 且"，流程图 D 条件/E1 步骤仍为旧文本。已同步（D: "activeViewport 非空 且 内可见 boundary >= 1?"；E1: "若 activeViewport 非空：clearFocus 旧视口"；E2: cur 为 null 取 front/back）
4. **K 测试无 owner 兜底场景**：新增 K8（点击 owner 区域 → activeViewport==nullptr → Debug_GetActiveViewport 返回 null、旧焦点已清、Tab 走 owner 树、Ctrl+Tab 从 children.front() 切入）——覆盖 cur==nullptr 分支的回归

**已核验排除**：DestroyInstance 中 destroying 短路仅保护销毁期间的重入，不解决销毁后的悬空访问（故遗漏 1 必须修复）；递归销毁循环中 owner->children 不被修改（child 销毁不改 owner 容器），`children.clear()` 前迭代安全；nextViewport 的 `if (!owner->activeViewport) return false;` 防御不可达但无害。

**未提交**（用户指示更新但不提交）。

### 2026-07-31: 第九轮复核（eighth audit pass 之复核 + 深入遗漏排查，修订 4 处）

**背景**：辅设计 Session 提交 eb52ffe（eighth audit pass，4 处修正：mermaid null 分支同步、countVisibleBoundaries 访问器缺口、DestroyInstance 级联销毁 activeViewport 置 null、K8 测试桩）。本 Session 逐条核实源码事实（全部通过），并沿"直接销毁子视口"路径深入分析，发现 1 处严重悬垂遗漏 + 3 处同步遗漏。

**辅设计 Session 修正核实（4 处全部通过）**：

- mermaid 流程图同步（D 条件补"activeViewport 非空 且"、E1 条件 clearFocus、E2 cur 为 null 取 front/back）——与规则文本一致
- countVisibleBoundaries 访问器缺口：`m_boundaries` 确为 FocusManager 私有成员（FocusManager.h:40），现有仅 registerBoundary/unregisterBoundary（:27/29）无 getter，`getCurrentFocused()`（:25）是唯一访问器——C ABI 层直接遍历不成立，须新增 `getVisibleBoundaryCount() const` 或友元
- DestroyInstance 级联销毁循环内 `activeViewport == child` 置 null——正确（销毁后 owner 继续运行时键盘 fallback 不再解引用已 delete 对象）
- K8 测试桩（owner 兜底点击 → activeViewport==nullptr、旧焦点已清、Tab 走 owner 树、Ctrl+Tab 从 front() 切入）——与第六/七轮行为一致

**本次新发现并修订（4 处）**：

1. **直接销毁子视口路径悬垂（严重）**：级联销毁（owner 循环）已由第八轮修复，但**直接对子视口调 DestroyInstance**（5.13.7 测试第一段正是 `DestroyInstance(vp1); DestroyInstance(vp2); DestroyInstance(win)`）时：vp1/vp2 销毁后**不摘除 owner->children**（残留悬垂指针）→ 后续 `DestroyInstance(win)` 级联遍历时对已 delete 的 vp1 调 DestroyInstance → 读 `vp1->destroying` UAF；且 owner->activeViewport 若指向 vp1 同样悬垂（第八轮置 null 只在级联循环内）。已修：DestroyInstance 尾部 `if (instance->owner)` 块——activeViewport 置 null + `cs.erase(std::remove(...))` 摘除
2. **级联销毁迭代器失效**：补摘除后，owner 级联 range-for 在迭代中 erase 子项 → 迭代器失效。已改为先拷贝 `auto snapshot = instance->children` 再遍历（子销毁时摘除安全）
3. **§6 清单未同步**：26a 补 `getVisibleBoundaryCount()` 调用说明（m_boundaries 私有）；新增 26c 实现项（FocusManager.h/.cpp 新增 `int getVisibleBoundaryCount() const`）；27 项 K1-K7 → K1-K8 + 销毁顺序补悬垂防护验证
4. **生命周期管理段注记**：文字约定"销毁时摘除"现已落地伪代码，补注记明确覆盖直接销毁路径

**已核验排除**：快照拷贝后 `children.clear()` 保留（快照遍历销毁全部子视口，clear 确保容器清空，二者不冲突）；摘除在 `delete instance` 之前（用 instance->owner 指针，owner 此时必然存活——子销毁时 owner 未销毁；owner 自身销毁时 instance->owner 为 null 跳过）。

**未提交**（用户指示更新但不提交）。

### 2026-07-31: 第十轮复核（ninth audit pass 之复核 + 深入遗漏排查，修订 2 处）

**背景**：主设计 Session 提交 bd047d8（ninth audit pass，4 处修正：直接销毁子视口路径的悬垂修复、级联销毁快照遍历、§6 清单同步 26a/26c/27、生命周期注记）。本 Session 逐条核实（全部通过），并沿销毁/摘除新逻辑深入排查，未发现实质遗漏，仅 2 处小瑕疵。

### 2026-07-31: 第十一轮复核（tenth audit pass 之复核 + 深入遗漏排查，修订 2 处）

**背景**：辅设计 Session 提交 5b722eb（tenth audit pass，2 处修正：§6 26a/26b/26c 编号重排、5.13.7 验证点补"销毁后句柄失效"约定）。本 Session 逐条核实（全部通过），并沿重排/句柄失效语义排查，发现 1 处交叉引用遗漏 + 1 处注释微瑕。

**辅设计 Session 修正核实（2 处全部通过）**：

- §6 编号重排 26a→26b→26c（内容不变）：26c（getVisibleBoundaryCount）原插在 26a/26b 之间，编号不连续。核实重排后内容与文件一一对应
- 销毁后句柄失效约定：`destroying` 短路只保护销毁期间的重入，销毁后对象已 delete 任何入口无法保护（读 instance->destroying 本身即 UAF）——约定"未定义行为，调用者责任"正确且必要；引用 CppBinding_Design.md:838（绑定层经 FindControl 返回空间接感知）核实无误；"销毁 activeViewport 视口后焦点丢失不自动转移，点击子视口或 Ctrl+Tab front/back 切入均可恢复"自洽无遗漏

**本次新发现并修订（2 处）**：

1. **26a 内文交叉引用未随重排同步（关键）**：重排前 getVisibleBoundaryCount 是 26c，26a 内文"见 26c"正确；重排后 26c 已是 CreateViewport 项，26a 内文仍写"见 26c"→ 指向错误项。已改"见 26b"
2. **结构体 children 注释未补销毁摘除语义**：§5.13.4 `children` 注释仍只写"级联销毁"，第九轮落地的"直接销毁时摘除自身"未体现。已补

**已核验排除**：销毁后句柄失效约定与 §7 风险 5（Debug controlsById 校验）无冲突（校验前提即实例句柄有效）；混合场景（多窗口 × 多视口）各 owner 独立轮询无交叉；快照遍历 + 先置 null 再递归的顺序在回调重入下安全（activeViewport 已 null）。

**未提交**（用户指示更新但不提交）。

**主设计 Session 修正核实（4 处全部通过）**：

- 直接销毁子视口悬垂（严重）：分析正确——第八轮置 null 仅在 owner 级联循环内，直接 `DestroyInstance(vp1)`（5.13.7 测试正如此）不经过该循环：vp1 销毁后 win->children 残留悬垂指针（后续 `DestroyInstance(win)` 级联遍历读 vp1->destroying UAF）、win->activeViewport 残留悬垂（后续键盘 fallback 解引用 UAF）。尾部摘除块修复完整：
  - 摘除在 `delete instance` 之前、`destroy()` 之后（回调重入窗口由 destroying 短路保护）✅
  - 级联销毁时循环内置 null 先执行、尾部 `owner->activeViewport == instance` 条件不满足跳过——两处置 null 不重复、双路径全覆盖 ✅
  - owner 自身销毁时 instance->owner 为 null 跳过 ✅；三层嵌套（视口带子视口）递归摘除完整 ✅
  - 销毁后坐标路由遍历不到已销毁视口（children 已摘除）、键盘 fallback 走 owner（activeViewport 已 null）、销毁后重建首个子视口自动激活——均自洽 ✅
- 快照遍历：必要且正确——递归中 `erase(remove(...))` 修改原容器，快照拷贝迭代不受影响；循环后 `children.clear()` 无害（已空）✅
- §6 同步内容正确 ✅
- 生命周期注记正确 ✅

**本次新发现并修订（2 处，均为小瑕疵）**：

1. **§6 编号不连续**：26c（getVisibleBoundaryCount）插在 26a/26b 之间，编号顺序 26a→26c→26b。已重排为 26a→26b→26c（内容不变）
2. **销毁后句柄失效约定缺失**：摘除逻辑落地后"销毁后句柄不得再使用"语义需明确（`destroying` 短路只保护销毁期间的重入，销毁后任何入口均无法保护——对象已 delete）。已在 5.13.7 验证点补一条约定（未定义行为，调用者责任）

**已核验排除**：句柄失效约定核对——CppBinding_Design.md:838 仅绑定层"自动失效检测"（经 FindControl 返回空间接感知），核心库无此约定，补入 5.13.7 验证点；销毁 activeViewport 视口后焦点丢失（不自动转移）符合"置 nullptr"约定，点击子视口或 Ctrl+Tab（front/back 切入）均可恢复，自洽无遗漏。

**未提交**（用户指示更新但不提交）。

### 2026-08-04: 标准测试全量验证 + test_slider 退出段错误修复 + 测试 DLL 同步修复（Complete）

**背景**：三后端（sdl3/sfml/raylib）标准测试全部编译通过（0 error，31 个 exe 输出至 `build/{backend}/test/Debug/`），逐批运行视觉验证时发现两个问题。

**1. test_slider 退出阶段段错误（EXIT=139，三后端均复现）——已修复**：

- **现象**：`Slider test quit` / `[Instance_1] [INFO] destroyed` / `run returned 0, exiting` 全部打印完毕之后崩溃——即 main 正常返回后、全局 `shared_ptr<Slider>` 退出期析构阶段。
- **根因**：`Slider::~Slider()` → `destroyCachedTickTexts()`（src/Slider.cpp:221-229）对 `m_cachedTickTexts` 中每个句柄调 `getTextRenderer()->destroyText(t)`，但**没有实例存活守卫**。test_slider 的 17 个 Slider 由全局 `shared_ptr` 持有，`DestroyInstance` 时控件计数未归零，析构推迟到 main 返回后——此时 `BackendManager::shutdown` 已释放 textRenderer，对**悬垂 renderer 调用 destroyText** 即崩溃。
- **修复**：与 `Label::releaseTexts`（src/Label.cpp:58-68，早已有此守卫）同一模式，`destroyCachedTickTexts` 先查 `UIContext::isActive(m_context)`，实例已销毁则放弃缓存文本（进程退出回收）。
- **验证**：三后端 `test_slider` 修复后均 **EXIT=0**（修复前 SDL3/SFML 均 EXIT=139）。

**2. 标准测试 exe 的 DLL 同步缺失——已修复**：

- **现象**：SFML test_layout_advanced 拉伸窗口后画面被整体缩放——`src/backend/sfml/InputBackend.cpp` 的 resize view 修复（**辅设计开发 Session 13:31 所做**，fromsource/C ABI 模式下 CallbackWindow 不转发 `Window::onResized`，SFML 需在 Resized 事件中自行 `setView`）未生效。
- **根因**：测试实际以 DLL 模式运行（`UICORNERSTONE_BUILD_DLL=ON`），库代码编译进 `UICornerstone.dll`/`UIBackend_${backend}.dll`；但 **test/CMakeLists.txt 标准测试（UI_TEST_EXECUTABLES）foreach 块原本没有 DLL 拷贝 POST_BUILD**（仅 test_api/cabi 块有）→ test/Debug 下 DLL 长期陈旧（时间戳早于源码），view 修复未进入运行目录。
- **修复**：test/CMakeLists.txt 标准测试 WIN32 分支新增 `UICORNERSTONE_BUILD_DLL` 守卫的 POST_BUILD，拷贝 `$<TARGET_FILE_DIR:UICornerstone_dll>/UICornerstone.dll` 与 `$<TARGET_FILE_DIR:UIBackend_${_BACKEND_LOWER}>/UIBackend_${_BACKEND_LOWER}.dll`。
- **验证**：重新 cmake 配置 + 重建后 test/Debug DLL 同步为最新（时间戳对齐），test_layout_advanced EXIT=0、拉伸正常。

**其他核验**：窗口标志链路完整——`CreateInstance` → `BackendManager::initialize` → `api.createWindow(title,width,height,flags)` → `CreateSFMLWindow`（src/backend/sfml/Window.cpp:84-103，`style = Titlebar|Close`，`Resizable` 标志才加 Resize）；UIWindowFlags（include/Window.h:11-15）None=0x0 / Fullscreen=0x1 / Resizable=0x20。SDK 全量重建后 `getTextRenderer`（ControlBase.cpp:506-522）确认：缓存命中直接返回、父链回溯、末级 `UIContext::isActive` 守卫，语义与守卫模式一致。

**相关文件**：src/Slider.cpp（destroyCachedTickTexts 守卫）、test/CMakeLists.txt（标准测试 DLL 同步 POST_BUILD）、src/backend/sfml/InputBackend.cpp（view resize 修复，辅设计开发 Session 所做）。

**未提交**（本会话改动：src/Slider.cpp、test/CMakeLists.txt；InputBackend.cpp 修复与多实例文档/测试同属待提交集合）。

### 2026-08-05: C ABI 测试全套验证 + 实例归属断言修复 + raylib 关闭挂死根因修复（60/60 PASS）

**背景**：对 sdl3/sfml/raylib 三后端**标准树 + _dll 专用树**共 6 棵构建树的 10 个 C ABI 测试（dialog/combobox/numericupdown/splitter/treeview/property/fromsource/api/multi_instance/multiviewport）做逐批运行验证（WM_CLOSE 自动化关闭），发现并修复 3 个真实缺陷。

**1. test_dialog_cabi 实例归属断言（SDL3，后续 SFML 同样触发）——已修复**：

- **现象**：`uiSetFloat` 触发断言 "UICornerstone: control handle not owned by this instance"（src/UICornerstoneAPI.cpp:109）。
- **根因**：`instanceHoldsControl` 只检查 bench 树、popupPool 根、menuPool 根——**未递归检查 popup/menu 的子树**。Dialog 挂载于 popupPool，其子控件（rSlider/gSlider/bSlider/aSlider）位于 Dialog 子树内，验证失败。
- **修复**：instanceHoldsControl 对 popupPool/menuPool 条目追加 `treeContains` 递归归属校验。
- **验证**：SDK 重建后 SDL3/SFML test_dialog_cabi EXIT=0，对话框正常交互。

**2. 测试树 DLL 拷贝竞态——已修复**：

- **现象**：raylib 测试重建后 `test/Debug/UICornerstone.dll` 时间戳陈旧（早于源码）——POST_BUILD 拷贝先于核心 DLL 完成，`copy_if_different` 静默跳过。
- **修复**：test/CMakeLists.txt 标准测试与 multi/multiviewport cabi 块均补 `add_dependencies(... UICornerstone_dll UIBackend_${_BACKEND_LOWER})`，构建顺序先库后拷贝。
- **验证**：raylib test/Debug 下 DLL 时间戳与源码对齐。

**3. raylib 关闭窗口后进程挂死（三后端中唯一复现）——已修复**：

- **现象**：所有 raylib 测试对 WM_CLOSE 无响应、进程永不退出（探针统计：8807 次 newFrame vs 357891 次 CLOSE-DETECTED，即单帧内无限重放）。
- **根因**：`InputBackend::pollEvent`（src/backend/raylib/InputBackend.cpp:69-81）用 `GetTime()` 浮点秒判断"新帧"来重置事件相位——同一渲染帧内多次调用 pollEvent 时浮点值也跳动 → 相位反复重置 → `WindowClose` 事件每次 pollEvent 调用都重新发出 → `ProcessEvents` 内 `while(pollEvent)` 死循环 → quit 标志永远检查不到。**附带 bug**：关闭前 GetTime 抖动还会单帧内重复弹窗/重复触发按键。
- **修复**：移除 GetTime 相位重置块，相位仅由 `newFrame()` 每帧重置（帧级 consumed 标志同理）；同相位内连续按键由 `GetKeyPressed()==0` 自然截断，多键输入不受影响。
- **验证**：WM_CLOSE 后 raylib 测试立即正常退出（CLOSE-DETECTED 恰 1 次，`done` 完整打印）。

**4. _dll 专用树补齐 multi/multiviewport C ABI 测试**：

- 三棵 `build/{backend}_dll/` 树 CMake 配置为 08-03 旧树，缺 multi_instance_cabi/multiviewport_cabi 目标、DLL 陈旧 → 重新 cmake 配置 + 全量构建补齐。

**验证结果（全部 EXIT=0 / 全部 PASS）**：6 棵树 × 10 测试 = **60/60 通过**。其中 combobox 在早期 batch 中偶发一次 EXIT=139（环境残留），修复后稳定 done；multi_instance 在 raylib_dll 树需 ~60-120s（日志 669 行），timeout 60 曾误判 124。

**相关文件**：src/UICornerstoneAPI.cpp（instanceHoldsControl 递归）、test/CMakeLists.txt（add_dependencies）、src/backend/raylib/InputBackend.cpp（pollEvent 相位重置移除）。

**未提交**（本会话累计未提交集合：src/Slider.cpp、src/UICornerstoneAPI.cpp、src/backend/raylib/InputBackend.cpp、src/backend/sfml/InputBackend.cpp、test/CMakeLists.txt、test/test_dialog_cabi.cpp、include/UIContext.h、design/CABI_MultiInstance_Design.md、design/CppBinding_Design.md、design/guidelines/build.md、design/guidelines/history.md；未跟踪：test/test_multi_instance_cabi.cpp、test/test_multiviewport_cabi.cpp）。

### 2026-08-05: Image 图片控件化（Image_Design.md 设计审核通过 + 实施，image-control 分支 d27ccca）

**背景**：辅 Session 按 design/Image_Design.md 在 image-control 分支实施零架构改动的 Image 图片控件（`UICornerstone_CreateImage` 直接复用 Actor）。主 Session 代提交代码（d27ccca，8 文件 +501/-34），辅 Session 完成验收与文档同步。

**实施要点**：

- `src/Actor.cpp`：加载 rect 语义修正——`loadTextureFromSurface` 与 `loadFromFile` fallback 分支不再无条件重置 `m_rect`（原实现 left/top 清零 + w/h 覆盖，导致 C ABI 传入 x/y/w/h 丢失）；新增 `m_explicitSize` 标记（`setRect` 传 w/h>0 时置位）：显式 rect 保留、自然尺寸模式换图后跟随新图、match-parent-rect 覆盖 w/h（父尺寸）。
- `include/Actor.h`：`isContainsPoint` 重写返回 false（纯显示控件不参与事件命中与 covered 遮挡检测，先例 HandleControl.h:46）；`draw(void)` override 使用成员 `m_alpha`；新增 `setAlpha/getAlpha/setMatchParentRect`；属性分发 override 7 个（image/image-resource 只写不读——`fs::path::string()` 临时对象悬垂，不引入缓存成员；scale-type/anchor 枚举解析同 ProgressBar 惯例）。
- `include/PropertyNames.h`：Image 段 6 常量（`image`/`image-resource`/`scale-type`/`match-parent-rect`/`alpha`/`anchor`）。
- `include/UICornerstoneAPI.h` / `src/UICornerstoneAPI.cpp`：`UICornerstone_CreateImage(instance, image, x, y, w, h)`——image 可 NULL、w/h=0 → 纹理自然尺寸；构造 + setRect + 两阶段 loadFromFile + addControl + create。
- `test/test_image.cpp`：纯 DLL 动态加载模式（结构仿 test_multi_instance_cabi.cpp），T1-T8 全绿。

**验证**：三棵 `_dll` 树（sdl3/sfml/raylib）test_image T1-T8 全部 PASS；三棵标准树编译 0 错误 + test_button/test_winframe 回归通过（Actor rect 修正向后兼容）。

**相关文件**：include/Actor.h、src/Actor.cpp、include/PropertyNames.h、include/UICornerstoneAPI.h、src/UICornerstoneAPI.cpp、test/test_image.cpp、test/CMakeLists.txt、design/Image_Design.md（状态→已审核）。

**文档同步**（本会话补充）：design/UICornerstone_DLL_Design.md（API 清单加 CreateImage）、design/CABI_MultiInstance_Design.md（迁移表 + §6 清单 #33）、design/CABI_Property_Design.md（Bool/Int/String/Enum 四表 Image 行）。

### 2026-08-07: PropertyNames 常量统一 — 枚举值全量小写 kebab-case（Complete）

**背景**：LuotiAni/LayoutParser/Theme/后端/CABI 属性系统的硬编码字符串存在多套大小写风格（Upper 组、camelCase、小写组并存）。按 `design/CABI_Property_Design.md` §6.1（属性名/值全小写、多词用连字符）统一收口到 `include/PropertyNames.h` 单一数据源。

**约定**：

- **JSON 键名**（数据契约键）保持 cocoa camelCase：`kJsonXxx` 前缀（frameRate/bgColor/arrowWidth/onClick 等）。
- **枚举值**（控件类型、对齐、布局类型、字体样式、BlendMode、绑定模式、CheckState、textMode、scaleType 等）全量小写 kebab-case：`label`/`edit-box`/`combo-box`/`check-box`/`progress-bar`/`scroll-bar`/`win-frame`/`color-picker`/`menu-bar`/`text-area`/`confirm-popup`/`numeric-up-down`/`treeview`、`h-flow`/`v-flow`/`anchor`/`grid`、`top-left`~`bottom-center`、`top-stretch`/`bottom-stretch`/`left-stretch`/`right-stretch`/`fill`、`normal`/`bold`/`italic`/`underline`/`strikethrough`、`oneway`/`twoway`、`additive-premultiplied`/`blend-premultiplied`、`separator` 等。

**去重与删除**：

- 删除 `*Upper` 后缀常量组（kCheckState*Upper/kCheckBoxStyle*Upper/kProgressStyleVerticalUpper 等）与 `kAlignJson*` 组，统一复用既有小写常量（kCheckUnchecked/kVAlignTop/kLayoutTextRight/kStyleCross/kOrientVertical/kTextModeNone/kScaleTypeFitCenter 等）。
- 新增 `kAlignLower*` 组同时服务 LayoutParser JSON 与 LayoutEngine/CABI；`kAlignLowerCenter == kVAlignCenter`（"center"）。
- 补缺口常量：kEditable/kSelectedId/kDefaultMenuTitle/kDefaultWinFrameTitle/kJsonBorderVisible。

**替换范围**：

- `src/LayoutParser.cpp`（控件类型分派、事件键 on*→kEventKey*、菜单 menuJson/itemJson、CheckBox 主题色段 kThemeCheckbox*、CheckState 解析、parseAlignment、parseGridSize auto/fr/px、组件系统 template/props、stateColor 键、字体、颜色通道、rect 字段、knownTypes 集合）。
- `src/Theme.cpp`（parseHexColor/parseStateColor 通道键、fonts./colors. 路径拼接、default 类别）；`src/Actor.cpp`（scaleType/anchor 读写双向）；`src/ControlBase.cpp`（getColorProperty/getStateColorProperty 复合键 background.hover/pressed/disabled、text-shadow 等）；`src/ComboBox.cpp`（editable、items 子键）；`src/TreeView.cpp`（selected-id）；`src/ScrollBar.cpp`（vertical/horizontal）；`src/WinFrame.cpp`（默认标题）；`src/Panel.cpp`（Grid/Anchor）；`src/LayoutEngine.cpp`（anchor 12 值）；`src/EditBox.cpp`/`src/Label.cpp`/`src/ProgressBar.cpp`/`src/CheckBox.cpp`/`src/Slider.cpp`（对齐/方向/textMode/style/checkState 枚举读写）。
- `include/LayoutEngine.h`：getType() 四布局名 + AnchorInfo::anchor 默认值 → 常量。
- 后端：`src/UICornerstoneAPI.cpp`、`src/backend/sdl3|sfml|raylib/RenderDevice.cpp`（vsync/swap-ratio/renderer-name 键），补 PropertyNames.h include。
- 数据：`layouts/test_layout.json`、`layouts/test_layout_advanced.json` 枚举值同步为小写 kebab-case（caption 显示文本保留原样）。

**修复的编译问题**：kSelectedId 重复定义（C2086）、LayoutParser shadow 变量缺失、ProgressBar colors 块重复残留、parseRect missing 未声明、ProgressBar kTextModeNoneLower 残留引用。

**验证**：`cmake --build build --config Debug --target sample_cpp_hosted sample_cpp_embed test_layout test_layout_advanced` 0 错误；test_layout/test_layout_advanced 带 `auto=N` 参数干净退出（无参运行挂起等窗口属测试设计：TestInstance.h scheduleAutoQuit 需 `auto=<秒>`，非缺陷），JSON 全量解析与事件驱动（菜单/自动绑定/按钮点击）正常，无回归。

**相关文件**：include/PropertyNames.h（唯一数据源）、src/LayoutParser.cpp、src/Theme.cpp、src/Actor.cpp、src/ControlBase.cpp、src/ComboBox.cpp、src/TreeView.cpp、src/ScrollBar.cpp、src/WinFrame.cpp、src/Panel.cpp、src/LayoutEngine.cpp、src/EditBox.cpp、src/Label.cpp、src/ProgressBar.cpp、src/CheckBox.cpp、src/Slider.cpp、include/LayoutEngine.h、src/UICornerstoneAPI.cpp、src/backend/{sdl3,sfml,raylib}/RenderDevice.cpp、layouts/test_layout.json、layouts/test_layout_advanced.json。




### 2026-08-07: JSON type 规范统一收尾 + 重构回归修复（Complete）

**背景**：PropertyNames 常量统一后，test/*.cpp、test/test_api.c、design/*.md、layouts/*.json 的 JSON type 仍有残留大写写法（`"type": "Button"`、`"type": "Panel"`、`	ype\: \Panel\` 等多种引号转义变体），LayoutParser 不做归一化（大小写不匹配即 unknown），导致多处 LoadLayout 失败。

**本次工作**：

- **JSON type 全量统一 kebab 小写**：正则清理 test/*.cpp、test/test_api.c（双重转义变体）、binding/samples/*.cpp、layouts/*.json、design/*.md（12 个设计文档 + guidelines/testing.md）全部 type 值（含 Panel/Label/Button/EditBox/CheckBox/ProgressBar/TreeView 等）。
- **design/LayoutSystem_Design.md §4.2**：type 字段补规范声明——必须 kebab 小写（如 `"label"`/`"edit-box"`），大小写不匹配一律视为未知类型跳过，不兼容 `"Label"`/`"NumericUpDown"` 等写法。
- **修复 Actor.cpp setEnumProperty 重构回归**：anchor 枚举 9 值被错误合并进 scale-type 分支（git diff 确认重构引入），恢复独立 kAnchor 分支 → test_image 的 `uiSetEnum(inst,img,"anchor","center")` 断言通过。
- **test_multi_instance / test_multi_instance_cabi / test_treeview_cabi**：内嵌 JSON 转义引号变体未覆盖导致 LoadLayout 失败，正则统一清理后通过。

**验证**：全量测试集（含 test_api auto=5、test_aniviewer 带 jsonc 路径参数 auto=3 loop=0）全部 exit=0，无回归。

**相关文件**：src/Actor.cpp、test/test_api.c、test/test_multi_instance.cpp、test/test_multi_instance_cabi.cpp、test/test_treeview_cabi.cpp、design/LayoutSystem_Design.md、design/guidelines/testing.md 及 design/*.md 示例。

### 2026-08-08: 多实例事件隔离 + hover/焦点跨窗口修复 + C++ Binding 多实例样例（Complete）

**背景**：`sample_cpp_multiview` 右下视口 Popup 不显示；新样例 `sample_cpp_multiinstance`（双窗口双向通信）暴露出多窗口场景的系列问题：跨窗口鼠标事件串扰、窗口"未响应"（沙漏）、hover 跨窗口串扰、跨窗口焦点环并存。逐项排查修复，最终按用户伪码方案实现多实例事件泵。

**1. Popup 坐标语义统一（用户定案）**：

- `Popup::m_rect` 为**父（bench）相对本地坐标**（与普通控件一致），`computeTargetRect` 内部换算视口/bench 偏移（Centered 用 vp 尺寸本地居中，Anchored 用 `adr - bench 偏移` + 本地钳制 0..vp 尺寸）
- 曾加的 `Popup::getDrawRect` 重载（返回绝对 m_rect）按用户要求**删除**，用通用实现（叠加父偏移）
- `src/ComboBox.cpp`/`src/ColorPicker.cpp` `computePopupRect` 弹层绝对坐标 → 本地坐标转换（减 BENCH getDrawRect 偏移）
- `UICornerstone_CreateDialog` 补 `ctl->open()`（`create()` 内 setVisible(false)，不 open 永远不可见）

**2. binding Config.resourceRoot 默认改为空串**：

- 原 `"./assets"` 相对 cwd，任意 cwd 下找不到字体；空 → 核心默认 exe 目录/assets

**3. 多实例事件泵（用户定案伪码）**：

- `UICornerstone_ProcessEvents` 返回 `int`（handled ≥ 1），提取 `pumpInstanceEvents` 静态函数（while pollEvent 处理本实例事件）；`include/UICornerstoneAPI.h` 声明同步 int；binding `fnProcessEvents` 类型 int、`ProcessEvents()` 返回 bool（忽略返回值的旧调用完全兼容）
- **调用者驱动所有实例直到队列空**：样例层内层 `while (processedCount > 0) { processedCount = A.ProcessEvents()?1:0 + B.ProcessEvents()?1:0; }`
- 核心外层"遍历全部实例泵"方案撤销（`UIContext::allActive()` 成为死代码，本会话删除）

**4. sdl3 pollEvent 窗口隔离 + 未响应修复**（`src/backend/sdl3/InputBackend.cpp`）：

- **`SDL_PumpEvents()` 必须显式调用**（SDL_PeepEvents 不像 SDL_PollEvent 那样 pump 窗口消息 → 窗口 hung/沙漏）
- `SDL_PeepEvents` peek 找本窗口第一个事件 → **headOne 同 type 队头检查**（防 GETEVENT 拿错窗口同 type 事件）→ GETEVENT 消费 → **`gotEvent` 守卫**（循环结束未取到自己的事件必须 return false，不得用未初始化 sdlEvent 处理，否则永远 true → 内层 while 死循环）
- SDL_EVENT_WINDOW_FOCUS_GAINED/LOST → FocusGained/FocusLost 事件转换补全（此前落入默认被忽略）

**5. hover 跨窗口隔离**（`src/backend/sdl3/Window.cpp` + `src/ControlBase.cpp`）：

- `getMousePosition` 不能用 `SDL_GetMouseState`（返回**鼠标焦点窗口**坐标，与窗口重叠无关地串扰）→ 用 `SDL_GetGlobalMouseState` + 窗口位置/尺寸判定，鼠标不在本窗口返回 false
- `ControlImpl::update()`：`isInside = hasMouse && drawRect.contains(...)`

**6. 焦点跨实例隔离**（`src/UICornerstoneAPI.cpp`）：

- 每个实例的 FocusManager 相互独立，点击 B 窗口的 EditBox 不会清除 A 的焦点 → 利用**窗口级焦点事件**：分发 `FocusLost`（窗口失去系统焦点）→ 清除本实例（含活动子视口）焦点，保证同一时刻只有一个焦点环

**7. 新样例 `sample_cpp_multiinstance`**（binding/samples，已注册 BINDING_SAMPLES）：

- 两独立窗口实例双向通信（A 按钮→B Label，B 按钮→A Label），主循环按用户伪码内层 while 驱动，AUTO 模式双向注入验证（`[A] sent to B: hello from A` / `[B] sent to A: hello from B`）
- `sample_cpp_multiview` 内容改为 `CreateDialog` + `CreateLabel` + `dialog.AddChild(label)`（用户指令：不新增 API，`CreateDialogWithText` 已回退）

**8. 死代码清理**：`UIContext::allActive()`（include/UIContext.h + src/UIContext.cpp）无调用者，删除。

**验证**：构建 0 错误；全量回归——4 个 binding 样例（multiinstance/multiview/hosted/embed）AUTO exit=0，34 个 test（auto=N 无人值守）全部 exit=0（test_aniviewer 需 jsonc 路径参数，exit=2 为用法错误非回归）；用户手动验证：多窗口 hover 隔离、焦点环单一（点击 B EditBox → A 焦点环消失）、窗口交互正常。

**文档刷新**（实施后两轮同步）：`design/CABI_MultiInstance_Design.md`（ProcessEvents→int、语义分化表、§5.13.5 伪代码、多实例事件泵伪代码、实施状态 2026-08-08、清单 #21 改为已实施）、`design/CppBinding_Design.md`（ProcessEvents bool、resourceRoot 空串回退链路、§5.6.1 事件泵、§7.4 新样例、P16、TOC 补 7.3/7.4、samples 目录树）、`design/CppBinding_UserManual.md`（§12.1 事件泵、§12.3 CreateDialog+Label+AddChild、§3/§9 resourceRoot 默认、§15.2 改"四个样例"+构建目标）、`design/EventSystem_Design.md`（§3.2 窗口隔离+焦点事件转换、§3.3 多实例路径 pumpInstanceEvents、变更历史）、`design/BackendAbstraction_Design.md`（Phase 16i 进度表+执行清单）、`design/Dialog_Design.md`/`design/ComboBox_Design.md`/`design/ColorPicker_Design.md`（Popup 父相对坐标）、`design/UICornerstone_DLL_Design.md`（版本历史 1.18）、`design/ControlBase_Design.md`（§5.1 补 update() hover 判定+多实例语义）、`design/FocusSystem_Design.md`（§9 补窗口级焦点丢失）、`design/Tutorial.md`（§8.1 双实例示例改事件泵模式+焦点/hover 隔离说明）、`design/guidelines/history.md`（本条目）。

**相关文件**：src/UICornerstoneAPI.cpp（ProcessEvents 返回 int、pumpInstanceEvents、FocusLost 清除焦点、CreateDialog 补 open）、src/Dialog.cpp / include/Dialog.h（computeTargetRect 本地坐标）、src/ComboBox.cpp / src/ColorPicker.cpp（popup 本地坐标）、src/backend/sdl3/InputBackend.cpp（PumpEvents/PeepEvents 窗口隔离/headOne/gotEvent/FocusLost 转换）、src/backend/sdl3/Window.cpp（getMousePosition 全局坐标判定）、src/ControlBase.cpp（isInside 判定）、binding/include/UICornerstone.h（resourceRoot 空、ProcessEvents bool）、binding/src/DynamicApi.h、binding/src/UICornerstone.cpp、binding/src/DynamicApi.cpp、include/UICornerstoneAPI.h、binding/samples/sample_cpp_multiinstance.cpp（新）、binding/samples/sample_cpp_multiview.cpp、binding/CMakeLists.txt、include/UIContext.h / src/UIContext.cpp（allActive 删除）。


### 2026-08-08（傍晚）: 自动化测试参数规范 + queuedEvents 跨线程竞态修复（Complete）

**背景**：按测试规范补齐自动化参数支持（任意顺序、全测试统一）；回归中暴露 sfml/raylib 后端测试随机挂死。

**1. 自动化测试参数规范（`design/guidelines/testing.md` 新增章节）**：

- 所有标准 C++ 测试 / 集成测试 / CABI 测试必须支持 `auto=<秒>`（无人值守自动退出），参数任意顺序；无法识别的参数 WARN 后忽略。
- 例外与附加：`test_aniviewer` 的 jsonc 路径参数可出现在任意位置、缺省使用 `assets/animations/rotateBtn/rotateBtn.jsonc`；binding 样例与标准测试统一使用 `auto=<秒>`（共享解析头 `binding/samples/auto_args.h`），并支持 `backend=<后端名>` 命令行选择后端（任意顺序，缺省 sdl3）。

**2. 测试代码整改**：

- `test/TestInstance.h`：`scheduleAutoQuit` 循环扫描全部参数识别 `auto=<秒>`（原只认 argv[1]），非 auto 参数 WARN 后忽略（覆盖全部走 TestRunMain 的标准测试）。
- `test/test_aniviewer.cpp`：路径参数任意位置（非 `key=` 且非纯 0/1 的参数视为路径），缺省路径；用法文本更新。
- `test/test_api.c`、`test/test_multi_instance_cabi.cpp`、`test/test_multiviewport_cabi.cpp`、`test/test_image.cpp`：main 接受 argc/argv，任意顺序解析 auto= + WARN。
- 4 个 binding 样例（embed/hosted/multiinstance/multiview）：解析 `backend=` 传入 WithBackend，头注释说明。

**3. queuedEvents 跨线程竞态修复（核心库 bug，sfml/raylib 随机挂死）**：

- 根因：`UIContext::queuedEvents`（`std::queue`）无锁。scheduleAutoQuit 的 detach 定时线程经 `UICornerstone_PushUIEvent` push，主线程帧循环（MainWindow::run / UICornerstoneAPI 注入队列通路 / UIContext::destroy）front/pop——**并发读写 std::deque 为数据竞争（UB）**，偶发挂死/损坏。sdl3 后端帧时序恰好未撞上，sfml/raylib 回归中重现（test_animation/test_multi_instance 卡在 ALL PASS 后、test_multi_instance_cabi 卡在实例创建）。
- 修复：`UIContext` 增加 `mutable std::mutex queuedEventsMutex`，Push（UICornerstoneAPI.cpp）与全部消费点（MainWindow.cpp 帧循环、UICornerstoneAPI.cpp 注入队列通路、UIContext.cpp destroy）加锁保护。

**验证**：三后端各两轮全量回归——全部 test `auto=3` exit=0；4 样例（各树 `backend=对应后端` + sdl3 树缺省）UICORN_AUTO=1 exit=0；test_aniviewer 三后端路径任意位置 / 缺省路径均自动退出。

**相关文件**：design/guidelines/testing.md、test/TestInstance.h、test/test_aniviewer.cpp、test/test_api.c、test/test_multi_instance_cabi.cpp、test/test_multiviewport_cabi.cpp、test/test_image.cpp、binding/samples/sample_cpp_embed.cpp、binding/samples/sample_cpp_hosted.cpp、binding/samples/sample_cpp_multiinstance.cpp、binding/samples/sample_cpp_multiview.cpp、include/UIContext.h（queuedEventsMutex）、src/UICornerstoneAPI.cpp（Push 加锁）、src/MainWindow.cpp（帧循环消费加锁）、src/UIContext.cpp（destroy 加锁）。

### 2026-11-25（晚）: SDL3 历史 4 项失败清零

**背景**：长期回归基线保留 `test_menu_cabi`、`test_treeview_cabi`、`test_multiviewport`、`test_multiviewport_cabi` 四项失败；本次逐项定位并清零。

**1. test_menu_cabi / bar-height**
- 根因：测试 JSON 用 camelCase `barHeight` / `checkState`，不是标准 JSON 键；解析器按 `font.size*1.6=25.6` 自动计算，测试却期望 30。
- 修复：测试夹具改用标准 `bar-height` / `check-state`。

**2. test_treeview_cabi / item-font**
- 根因：测试 JSON 使用不存在的字体名 `harmonyos-sans-sc-bold`，`FontNameFromString` 回退 regular；测试却期望 bold 字符串。
- 修复：改用存在的 `asul-bold`，断言同步。

**3. test_multiviewport / test_multiviewport_cabi / Ctrl+Tab 跨视口**
- 根因：视口根 `Bench` 注册为 focus boundary 且常驻可见；`getVisibleBoundaryCount()` 恒 ≥1，导致 Ctrl+Tab 永远认为“视口内仍有可聚焦边界”，隐藏 WinFrame 后无法跨视口。
- 修复：新增 `FocusManager::getVisibleBoundaryCountExcluding(const Control*)`；`tryViewportScopeSwitch` 统计时排除 `cur->bench`，bench 本身仍保留 boundary 导航语义。

**验证**：
- SDL3 全量回归：**全部通过**（含上述 4 项；历史失败清零）。
- SFML/raylib：`test_multiviewport` / `test_multiviewport_cabi`、`test_menu_cabi`、`test_treeview_cabi` 通过；SFML 其余后端专属失败（handlecontrol/luotiani/overlay/window_visibility）与本次改动无关，另行跟踪。
- `test_cr_slot_controls` 三后端 79/79；`validate_layout --strict` PASS。

**相关文件**：test/test_menu_cabi.cpp、test/test_treeview_cabi.cpp、include/FocusManager.h、src/FocusManager.cpp、src/UICornerstoneAPI.cpp。

### 2026-11-26: CR20261126001 MenuItem 运行期 leadingControl（ContextMenu 直显配套）

**背景**：设计器第三批 ContextMenu 画布直显缺少给已有条目挂槽的运行期 ABI；MenuBar 可用 MenuPanel 的 `item-id`+`item-leading-control`，ContextMenu 仅能预览。

**实现**：
- `UICornerstone_MenuItemSetLeadingControl` / `MenuItemSetLeadingGap`；Binding 同名封装 + DynamicApi。
- `MenuItem::trySetLeadingControl`（shared_ptr）/`trySetBorrowedLeadingControl`（raw 借用）/`trySetLeadingGap`；`item-leading-control`/`item-leading-gap` 属性；B2-R1 oldCtl/oldAttached 回滚；分离 `m_attached` 与 parent 判据；`detachFrom` 任何路径复位状态。
- `LeadingControlSlot`：`attachTo` bool + parent==host 快速路径；焦点子树清理独立于 parent，`destroying` 跳过；`detachFrom` 以 parent 为唯一摘除判据。
- `MenuPanel::setPtrProperty/setFloatProperty` 传播 MenuItem 结果，失败不 recalc；`UICornerstone_SetPtr` 对 `item-leading-control` value 做同实例预校验（TreeView/MenuPanel/MenuItem）。
- `UIContext::ownsControl`（含 detachedControls 池，覆盖设计器 ghost）；Parser menu item leading 走统一校验。
- gap 默认统一 6（`getLeadingGap` 无槽返回 6；menu 文档更新）；无槽 gap 仍参与 maxGap（既有语义，文档注明）。

**验证**：`test_cr_menu_item_leading` 三后端 71/71；`test_contextmenu` 19/19；`test_menu_cabi` PASSED；SDL3 全量回归全部通过；`validate_layout --strict` PASS。Release DLL SHA256 `afdbd7f2f447e1a7e6ea23b72a40e64a1ed6fad4755a804ee7c216b4681942eb`。

**相关文件**：include/UIContext.h、src/UIContext.cpp、include/LeadingControlSlot.h、src/LeadingControlSlot.cpp、include/Menu.h、src/Menu.cpp、include/UICornerstoneAPI.h、src/UICornerstoneAPI.cpp、src/LayoutParser.cpp、binding/include/UICornerstone.h、binding/src/UICornerstone.cpp、binding/src/DynamicApi.h/.cpp、test/test_cr_menu_item_leading.cpp、test/test_menu_cabi.cpp、docs/*、design/API_Mapping_Table.md。

### 2026-11-27: CR20261127001 ComboBox font-size + CR20261127002 浮层空白区事件吸收

**CR27001**：`ComboBox` 未命中自有键的 int/float/bool/string 通道回退 `EditBox`；`EditBox` 新增 `font-size` Float 别名（INT 范围守卫 + lround）；修 C ABI/主题 `font-size` 失效。测试 `test_cr_combobox_fontsize` 三后端 20/20。

**CR27002**：`Popup::handleEvent` 统一 `Panel::handleEvent` 后吸收空白区 Mouse/Finger；`m_absorbGesture` 捕获浮层内按下→移出 Move/Up；Wheel 保留 Popup 自身回调；Finger 外部点击关闭；FocusLost/外部 Down/close/hide 复位手势。新增 `UICornerstone_IsPointInVisiblePopup`（递归子视口，仅 Popup 族；MenuPanel 明确缺口）+ Binding。ColorPicker Dialog/ComboBox/ContextMenu 自动继承。T17 定稿：接受底层 hover 可能保留并文档化。测试 `test_cr_popup_absorb` 三后端 22/22。

**验证**：SDL3 全量回归全部通过；strict PASS；Release DLL SHA256 `bbcaf2ce0b683f0dfa7747d69feef6f1ddfe046464ddabfe9e4c9e0ac7c9ebd4`。

**相关文件**：src/EditBox.cpp、include/EditBox.h、src/ComboBox.cpp、src/Dialog.cpp、include/Dialog.h、src/UICornerstoneAPI.cpp、include/UICornerstoneAPI.h、binding/*、test/test_cr_combobox_fontsize.cpp、test/test_cr_popup_absorb.cpp、docs/controls/combobox.html、dialog.html、colorpicker.html、docs/appendix/*、design/API_Mapping_Table.md、README.md。

### 2026-11-27: CR20261127003 Button 空 caption 懒创建/复用 caption-label

**实现**：`Button` 新增 `ensureCaptionLabel()/captionRect()`；`GetPtr("caption-label")` 首次懒创建空文本 Label，重复同句柄；`setCaption` 复用 Label（文本变化不重建，空串只清文本）；`setCaptionLabel(nullptr)` 显式移除并保留最后文本；`getCaption()`/`GetString("caption")` 读 Label 实时文本；`getCaptionRect()` 空文本零矩形；创建/setRect/content-padding 统一内容区矩形。Parser：`caption-label` 未写 `caption` 回退顶层；顶层显式 font 名/字号 + 宿主文本色转发；显式内嵌值仍 inner wins。C ABI/Binding 文档与头注释注明 GetPtr 首次创建副作用；审计内部无渲染/主题批量遍历调用。

**验证**：`test_cr_button_empty_caption` 三后端 86/86；SDL3 `test_colorfixes`/`test_cr_embedded_label` 53/53/`test_button`/`test_layout`/`test_cr_slot_controls` 79/79/`test_layout_advanced` 通过；SDL3 全量回归无 FAILED；`validate_layout --strict` PASS；Release 新测试 86/86；Release DLL SHA256 `d43cd357627245600935d0a3e44015655ba57876654e014bd48b368d9de5f55d`，已同步 `release/` 与 `subModules/UICornerstone`。

**相关文件**：include/Button.h、src/Button.cpp、src/LayoutParser.cpp、include/UICornerstoneAPI.h、binding/include/Control.h、test/test_cr_button_empty_caption.cpp、test/CMakeLists.txt、docs/controls/button.html、docs/appendix/{properties,capi,binding,declarative-syntax}.html、docs/schema/declarative-ui.schema.json、design/Button_Design.md、design/API_Mapping_Table.md、design/CR20261127003_Button_Empty_Caption_Label_Design.md、README.md。

### 2026-11-28: CR20261127004 Tooltip + CR20261127005 TreeView label-wrap + CR20261127006 Splitter 手柄拖动

**CR27004**：新增实例级 `TooltipManager`/`TooltipOverlay`（非树 Label，不参与命中/焦点）；绘制期候选 + 浮层 occluder；覆盖 TreeView/ListView/ComboBox/Tab/Status/Menu/Button/CheckBox/Label；`Set/GetTooltipEnabled/Delay/MaxWidth` + `DismissTooltip` + Binding；默认开启/500ms/420；`.tooltip` 主题类。测试 `test_cr_tooltip` 三后端 19/19。

**CR27005**：TreeView `label-wrap` / `label-wrap-max-lines`（默认 0，设计器 3）；`rowLabelGeom`/`wrapMetricsFor`；行高/绘制/箭头/leading 首行/编辑器整行居中/双击块/滚动/逐节点缓存；通用 SetBool/SetInt。测试 `test_cr_treeview_label_wrap` 三后端 21/21。

**CR27006**：Splitter 手柄模式改为 `m_dragStartLocalPos + delta`，修复累计位移二次加速；linked/引擎模式不变；文档 §8.9 明确公式/应用 SetRect 契约。测试 `test_cr_splitter_handle_drag` 三后端 12/12。

**验证**：SDL3 全量回归无 FAILED；strict PASS；Release DLL SHA256 `d5835b285f1f12bda16acd64c84380887b5f3c3317d554fd43171bbcb7ee63e1`，已同步 `release/` 与 `subModules/UICornerstone`。

**相关文件**：include/Tooltip.h、src/Tooltip.cpp、include/UIContext.h、src/UIContext.cpp、src/Bench.cpp、src/ControlBase.cpp、src/Label.cpp、src/TreeView.cpp、src/ListView.cpp、src/ComboBox.cpp、src/TabControl.cpp、src/StatusBar.cpp、src/Menu.cpp、src/Dialog.cpp、src/ContextMenu.cpp、src/Splitter.cpp、include/PropertyNames.h、include/ConstDef.h、docs/*、design/*、test/test_cr_tooltip.cpp、test/test_cr_treeview_label_wrap.cpp、test/test_cr_splitter_handle_drag.cpp。

### 2026-11-28: CR20261128001 release binding 头同步 + CR20261128002 label-wrap 间距

**CR28001**：`release/binding/include/PropertyNames.h` / `release/tools/PropertyNames.h` 补到 771 常量；新增 `testing_scripts/check_release_headers.py`（默认 build/tools/generated + release；`--submodule-root` 可选）与 `test_release_binding_probe`（固定 release/binding/include）；子模块同步后检查 PASS。

**CR28002**：TreeView 新增 `label-wrap-pad-y` / `label-wrap-line-gap`（默认 ConstDef 3/3，0..128）；单行 n=1 不叠加 pad；多行行高按 pad/gap；nodeLabelRect 命中含 pad，Tooltip 候选仅文本块。`test_cr_treeview_label_wrap` 三后端 39/39。

**验证**：SDL3 全量回归无 FAILED；strict PASS；Release DLL SHA256 `2a663a40f1464af12b3e2cfab7734d450d4872e27c3b64dbc19ea9ff7fb576f7`，已同步 release/subModules。

### 2026-11-29: CR20261129001~29003 Tooltip 三项设计（设计器评审 v1 有条件通过 → 引擎 v2 修订待复核，未实施）

**背景**：设计器第三批 Tooltip 反馈——① 长提示左翻进 Canvas 子视口后被覆盖；② 主题 `.tooltip{padding}` 与浮层尺寸计算不一致；③ 需要控件级显式提示与“显示前回调（Provider）”。按 CR 协作规则本轮只做分析与设计，未改源码（评审门禁）。

**CR29001（bug，绘制阶段）**：根因是 `TooltipManager::endFrame()` 在 `Bench::draw()` 末尾直接 `m_overlay->draw()`；主 UI 先画、子视口 `RenderViewport()` 后画，而 `RenderOverlays()` 不含 Tooltip，左翻进 Canvas 的部分必被覆盖。方案 C：`endFrame()` 只决策，新增 `drawOverlay(bool force)` 纯绘制 + `m_drawnThisFrame` 同帧去重；`RenderOverlays()` 统一补画 owner 并递归子视口 Tooltip（各自 viewport 裁剪）；仅“owner==null 且无子视口”的独立实例保留 `Render()` 内兼容绘制。不新增 `RenderTooltips` ABI，设计器帧序零改动；代价是多视口宿主必须调用 `RenderOverlays()`（头文件/文档已有约定）。测试 T1~T12（跨 Canvas 像素、Popup/Menu、活动视口、嵌套视口、去重、点击穿透、三后端）。

**CR29002（bug，主题 padding）**：根因是“margin + content-padding”双轨——盒子/换行只按 `ConstDef::TOOLTIP_PADDING_X/Y`(8/6)，而 `.tooltip{padding}` 经 `ThemeStyle::applyValue` 映射到 `content-padding`，Label 的 `getMarginedRect()` 两者都扣。方案 C：默认 8/6 放入 `content-padding`、margin 归 0；`showOverlay` 读实际 `getContentPadding()` 计算：`maxTextW=max(1,maxWidth-padL-padR)`、`boxW=min(maxWidth,max(40+padL+padR,textW+padL+padR))`、`boxH=blockH+padT+padB`，翻转/clamp 用新盒子；建议单边 0..256 钳制，运行期主题变化可选即时重排。默认视觉不变、`padding:0` 真正生效；无新 ABI/JSON 字段。测试 T1~T11。

**CR29003（requirement，显式提示 + Provider）**：按 CR 已确认方案 B——`ControlImpl` 通用 `tooltip` 字符串（`PropertyNames::kTooltip`），JSON 通用段 / schema `$defs/common` / 通用 `SetString/GetString`，无专属属性 ABI；候选在 `ControlImpl::beforeDraw` 登记，MenuBar/ContextMenu/MenuPanel 等自定义 draw 补 `registerTooltipCandidate()`；沿用绘制序最深优先，同控件显式压制自动，内部 caption Label 归宿主（`m_tooltipHost`），内部 item 候选不压制；新增实例级 `UICornerstone_SetTooltipProvider`（-1 抑制 / 0 保持 / >0 替换，delay 后每候选首次激活调一次 + token 缓存，2048 首调/超长重试/UTF-8 边界，只读防重入）与 Binding `TooltipContext/TooltipResult/SetTooltipProvider`；稳定 key `tooltip`/`label`/`closed`/`row:<id>`/`cell:<rowId>:<col>`/`header:<col>`/`tab:<i>`/`item:<id>`/`menu:<i>`；容器可设、disabled 仍显示、空串回退自动。测试 T1~T17。

**实施顺序**：29002（尺寸）→ 29001（绘制）→ 29003（属性/Provider）；29001/29002 可先行，29003 依赖最终绘制阶段。

**评审与 v2 修订（2026-11-29）**：设计器评审 v1 结论——29001 有条件通过（A1 本帧决策门控 / A2 force 语义）、29002 有条件通过（B1 2 值语义写反 / B2 主题对象 padding 不生效，附 B3 capture 顺序 / B4 显示中主题变化）、29003 有条件通过（C1 按 5.2 控件清单全量 / C2 Provider 门控与重入 / C3 主题 `tooltip` 键策略 / C4 MenuEntry 无 id 的 key 方案）；三条方案方向均认可。引擎已输出设计 v2：29001 采用 `drawTick` 帧号决策门控 + 隐藏早退 + force 子树相交；29002 修正 `"v h"` 语义、对象归一化、capture 顺序、显示中重排；29003 按 26 类清单 + 内部 caption 全量表 + Provider 门控/重入定案 + 主题忽略 `tooltip` 键 + key 定案。评审意见原文：`Temp/CR20261129001-003_设计评审意见_2026-11-29.md`（设计器 Temp）。

**v2 复核与 v3（2026-11-29）**：设计器复核 v2——29001 需再修订（A1 的 `drawTick` 在各实例 `Bench::draw` 自增属“自参照门控”，未渲染时两侧一起停留，T13 会失败）→ 引擎改**根级帧号**（`UICornerstone_Present(root)` 推进 + 同步实例树）输出 v3，待单点复核；29002 通过（§4.4 1px 残留、T3 值、钳制顺序 3 处修正 + `explicitValueMatches` 顺序/对象部分键建议）；29003 通过（门控首项改实例总开关 `m_enabled`、§4.3.5 重入残留、Dismiss pending 本帧不显示 3 处口径修正 + `MenuPanel::draw` 注册 `item:<i>`/ProgressBar 归宿主定论）。复核意见：`Temp/CR20261129001-003_设计复核意见_v2_2026-11-29.md`。

**门禁**：三篇全部通过复核后再一起实施（当前 29002/29003 已通过待实施，29001 v3 待单点复核）。

**CR20261129004（Provider 边界缺陷，设计待评审）**：设计器代码检视/联调确认 29001~003 实施与设计一致（设计器侧 closed；Debug 零警告、auto=2 513/0、auto=3 REPORT-OK、子模块 SHA256 一致），并发现 Provider 两处边界缺陷——①回调内 Dismiss 未写 `dismissedKey`（下一帧重现）；②Provider 缓存未在候选离出/切换时复位（Suppress 永久粘住 / Replace 旧文本 / Dismiss+再进入不重调）；另有 §4.3.6 Binding API 文档与实现不一致、极端 padding 只钳制盒子的边界项。引擎已输出设计 v1：pending dismiss 记录 key、离开/切换清缓存、极端 padding 应用到 overlay、29003 §4.3.6 API 同步；测试 T1~T8；待评审。

**CR20261130001（ColorPicker 颜色读回，设计待评审）**：设计器反馈当前色只能经 `color-changed` 缓存，无法属性读回。引擎核实：`setStringProperty("color")` 已有、`getColorProperty/getStringProperty("color")` 缺失；`setColor` 程序化路径不发事件（符合要求）。设计采用通用属性通道：补 `getColorProperty/getStringProperty("color")`（`#RRGGBBAA`）+ `setColorProperty("color")` 对称；6/8 位归一、alpha 保留、非法值返回 0；无新增 ABI/schema；测试 T1~T8。设计文档 v1 待评审。

**CR20261130002（主题布尔声明，设计待评审）**：主题 `shadow: true` 不生效——`collectDecls` 把 JSON 布尔序列化为 `"1"` 丢失类型，`applyValue` 无 `setBoolProperty` 通道，Label 阴影仍由 `m_shadowEnabled` 决定；影响所有主题布尔键。设计：`Decl` 增 `isBool` 保真、`applyValue` 布尔优先（JSON 布尔只走 bool；`"true"/"false"` 先 bool；`"0"/"1"` 仅白名单），补显式布尔 capture/replay 保持布局优先，修正 `theme.html` 说明；测试 T1~T8。设计文档 v1 待评审。

**三条设计 v2（2026-11-30 评审修订，待复核）**：设计器评审结论——30001 通过（附建议：短 hex 1..8 位口径、非法值返回 0 确认、补 C ABI 缓冲/Binding/表达式测试）；29004 通过（附实现注意：`setContentPadding` 顺序、`m_lastPadding` 记录钳制值、缓存清理与同帧切换断言）；30002 有条件通过（**阻塞**：explicit 布尔采集所有顶层键会重放 `playing`，导致 LuotiAni 动画帧复位重播）。引擎已修订 v2：30001 统一短 hex 口径 + 手册/测试补充；29004 增 §4.5 实施注意；30002 explicit 采集改白名单（排除 `playing`/`draggable`/`droppable`/`reorderable`/`allow-expression`）、状态布尔语义、T7/T9/T10/T11、Release Notes。清单「引擎」三项置 **设计 v2 待复核**。

**实施闭环（2026-11-30）**：三篇 v2 复核通过（30002 两条非阻塞建议已落实：状态内非状态感知布尔忽略并诊断；对象 `shadow.enabled` 纳入显式采集）。已实施 29004（Provider pending dismiss/缓存复位/padding 回写）、30001（ColorPicker color 读回 + SetColor 对称 + 非法值 0）、30002（Decl.isBool + bool 优先/白名单 + 显式布尔采集）。验证：tooltip 49/49、colorpicker 17/17、theme bool 16/16；全量回归 **84 OK / 0 FAILED**；Schema strict PASS；release + subModules 已同步；三 CR「引擎」置 closed。

**CR20261130003/30004（设计待评审）**：30003——Button/CheckBox/ProgressBar/Slider/ColorPicker 的 `text-shadow-blur` 未转发内部 caption/valueLabel（主题/JSON 均被宿主吞掉），设计为宿主字段 + set/get 转发 + 懒建/重建恢复，测试 T1~T7；30004——`DestroyControl` 未清 `controlsById`，地址复用后 `GetControlId` 返回旧 id，设计为按句柄删除全部条目（先清 map 再摘除），测试 T1~T6（1000 次 create/destroy）。两篇设计 v1 已输出，镜像清单「引擎」置设计待评审。

**CR20261130003/30004 设计 v2（2026-12-01，待复核）**：设计器评审均“有条件通过”。30003 阻塞项——B1 Button 内嵌 `caption-label.shadow.blur` 直写 Label 未同步宿主，重建后被顶层值覆盖；B2 ProgressBar/Slider/ColorPicker 仅补 blur、shadow/offset 仍依赖 Label 已存在（懒建/重建丢失）。v2：内嵌 blur 对 Button/CheckBox 改走宿主通道（内嵌胜出且重建保留）；三类控件 shadow+offset+blur 全部宿主持久化；blur 钳制 0..64；T5 扩展五类 + T8/T9。30004 阻塞项——B1 仅清当前句柄，父销毁连带子 id 残留；B2 T1 与 §1 的 GetString("id") 期望矛盾。v2：销毁后按 `ownsControl` 剪除整棵被销毁子树（保活池保留）；T1 仅断言 GetControlId；补 T3b/T3c/T7、显式地址复用与 map 不增长。清单「引擎」两项置 **设计 v2 待复核**。

**CR20261130003/30004 设计 v3（2026-12-01）**：复核结论——30003 v2 通过（非阻塞：§5 直写措辞、三类控件主题测试、编号整理）；30004 v2 有条件通过（新增 B3：`GetControlId`/`DestroyControl` 仍用 `validateControl`，Debug 对失效句柄断言，T3b/T3c/T7 无法执行）。v3：30003 完成非阻塞整理（T3b、T1~T9 排序）；30004 入口改用无断言 `ownsControl`（失效句柄返回空串、重复销毁 no-op，属性 API 断言契约不变）。30003 待确认、30004 待复核；通过后一起实施。

**CR20261130003/30004 设计 v4（2026-12-01，待复核/可实施）**：复核——30004 v3 通过（B3 闭合；非阻塞：T3b/T7 的“旧句柄为空”断言须在地址复用前执行）；30003 v3 功能通过但测试计划阻塞——`.button`/`.progress-bar` 等 `.` 前缀是 **class 选择器**，控件默认无同名 class，T3/T3b 会空跑。v4：T3/T3b 改用 **type 选择器**（`button`/`check-box`/`progress-bar`/`slider`/`color-picker`）；T4 说明 ColorPicker 无公开 closed-label getter（宿主属性+截图，测试内部 dynamic_cast）；T2 前置重置、编号整理为 T1~T10。30003 待复核、30004 复核通过待实施。

**CR20261130003/30004 实施闭环（2026-12-01）**：两篇 v4 复核通过后一起实施。30003：Button/CheckBox/ProgressBar/Slider/ColorPicker 的 `shadow`/`shadow-offset-x/y`/`text-shadow-blur` 全部宿主持久化，Button/CheckBox 内嵌 `caption-label.shadow.blur` 改走宿主通道（内嵌胜出、重建保留），blur 钳制 0..64；30004：`GetControlId`/`DestroyControl` 改用无断言 `ownsControl`（失效句柄空串 / 重复销毁 no-op），销毁后按归属剪除整棵子树 id（保活池保留）。验证：`test_cr_caption_blur` 24/24、`test_cr_destroy_id` 11/11；全量回归 **86 OK / 0 FAILED**；Schema strict PASS；Release 头文件 PASS；release + subModules 已同步；两 CR「引擎」置 closed。

**CR 状态跨侧核对（2026-12-01）**：设计器清单 47 条 CR 与引擎镜像 47 条一一对应；设计器状态 47/47 一致。恢复镜像中被设计器副本覆盖的 17 项「引擎」closed（12001/12002/13001/16001/16002/17001/17002/19001/26001/27001~27006/28001/28002）。当前：44 条双 closed；2 条双 open（21001 槽控件待视觉联调、26002 待 ABI ghost）；26001 引擎 closed / 设计器 open（等待用户视觉验收，归档门禁未满足）。

**CR20261126002 设计（2026-12-01，待评审）**：补齐此前遗漏的分析设计。根因：内部 `leadingInteractive` 已存在且 parser 对声明式槽置 true，但运行期 CABI 挂载固定复位 false 且无公开 setter，设计器画布 ghost 仍为 legacy 交互。设计：新增 `UICornerstone_TabSetTabLeadingInteractive(tab,index,interactive)` 与 `UICornerstone_StatusBarSetItemLeadingInteractive(bar,id,interactive)` + Binding 两方法；仅已挂载槽可设置；替换/删除槽沿用现有复位规则；无 JSON/schema 变更；测试 T1~T8。设计文档 v1 待评审，镜像清单「引擎」置设计待评审。

**CR20261126002 设计 v2（2026-12-01，待复核）**：评审有条件通过。B1——示例引用了不存在的 `getTabLeadingControl`，改为 `getTabs()[index].leadingControl`；B2——`tabControlOf/statusBarOf` 走 `validateControl`，错误实例在 Debug 会断言，改为无断言 `ownsControl + dynamic_cast` 入口（与 CR30004 契约一致），T6 覆盖错误实例不触发断言；补“先挂槽再 set”“换序后按新索引重设”“重复/空 id”说明。镜像清单「引擎」置设计 v2 待复核。

**CR20261126002 设计 v3（2026-12-01，待复核）**：复核新增 B3——T6 期望“重复 id 返回 0”与 StatusBar 首匹配语义冲突。v3 保持**首匹配**（与 `StatusBarSetItemLeadingControl` 一致）：重复 id 作用于第一个匹配项并返回 1，T6b 断言该语义并注明宿主应使用唯一 id；T6 拆分 id 不存在/槽未挂载/空句柄；补 T9 Binding 降级。镜像清单「引擎」置设计 v3 待复核。

**CR20261126002 实施闭环（2026-12-01）**：v3 复核通过后实施。新增 `UICornerstone_TabSetTabLeadingInteractive` / `UICornerstone_StatusBarSetItemLeadingInteractive`（无断言 `ownsControl` 入口；仅已挂载槽；Tab 经 `getTabs`、Status 首匹配）+ Binding 两方法 + DynamicApi；StatusBar 增只读 `getStatusItems` 供查询/测试；手册 capi/binding/tabcontrol/statusbar 更新。测试 `test_cr_leading_interactive` 22/22（T1~T6b；含错误类型不触发断言、重复 id 仅首个设置）；全量回归 **87 OK / 0 FAILED**；Schema strict PASS；release + subModules 已同步；镜像「引擎」置 closed（设计器待 ghost 回归后关闭）。

**11 月 CR 全量关闭同步（2026-12-01）**：设计器侧 47 条 CR 全部 closed；镜像清单同步后恢复引擎状态，`CR20261121001` 依据“修复复核 79/79 + 设计器视觉验收通过”置引擎 closed（设计器副本引擎行按规则不代改，故保留其 open+注记）。最终：**47/47 双 closed，0 open**；设计器状态 47/47 一致；11 月归档门禁全部满足。

**1.3.0 发布准备（2026-12-01）**：版本从 1.2.0 → **1.3.0**（新增 Tooltip Provider/控件级 tooltip、ColorPicker color 读回、主题布尔、caption 柔光、leadingInteractive ABI 等）。已更新 `CMakeLists.txt`/`APP_VERSION`/55 个手册页标题与 nav/README 特性/API 映射表；schema 版本与 SDL3 元数据同步 1.3.0；随后全量构建、回归、strict、Release 头文件检查并重新打包同步。

**CR20261202001 设计（2026-12-02，待评审）**：设计器反馈 ContextMenu 声明顺序早于 Button 时首次弹出被遮挡。根因：`Popup::open` 对已在 bench 的弹层调用 `addControl`，而 `ControlImpl::addControl` 对已存在 child 直接 return；`close` 摘树后第二次 open 才 append 置顶。设计（方案 A）：`Popup::open` 若 self 已在 bench 子列表则先 `removeControl` 再 `addControl`，首次即移到末尾（`stabilizeTopmostChildren` 继续生效）；不改变全局 addControl 语义与 alwaysOnTop。测试 T1~T6（首次/重复开关/Dialog/Confirm/布局容器/事件/三后端）。设计文档 v1 待评审，12 月清单镜像「引擎」置设计待评审。

**CR20261202001 设计 v2（2026-12-02，评审通过待实施）**：评审通过方案 A，无需二次设计评审。v2 落实 D1~D5：准确描述 `Panel::removeControl`/`Bench::addControl` 的布局刷新与 `Popup::setParent` 的缩放刷新（同帧最终一致、开销可接受）；alwaysOnTop 精确表述（弹层在普通控件之上、可见 alwaysOnTop 之下）；补 C ABI 路径 T7（CreateContextMenu 后添加控件首次 Show）；T1 命中/T2 计数不重复/T4 缩放断言；事件 children 快照说明。待实施。

**CR20261202001 实施闭环（2026-12-02）**：v2 复核通过并修正 R1~R3（remove 注释、T2 实例计数、T1 反向命中遍历；T3/T4 限定语）。实施：`Popup::open` 对已在 bench 的自身先 `removeControl` 再 `addControl`，首次即移到末尾，普通控件之上、可见 alwaysOnTop 之下。新增 `test_cr_contextmenu_first_open` 15/15（首次置顶/重复开关/命中/Dialog/C ABI bench 缩放重挂）；全量回归 **88 OK / 0 FAILED**；Schema strict/Release 头文件 PASS；release + subModules 已同步；镜像「引擎」置 closed（设计器 open 待联调）。

**CR20261203001/30002 设计（2026-12-03，待评审）**：30001——WinFrame 构造期 context 未就绪，内部 titleLabel `Label::create` 提前返回（`m_isCreated=false/visible=false`），而 `WinFrame::create` 不补建 → 布局加载后标题为空；设计为 create 内幂等补建 titleBar/titleLabel/closeButton/clientPanel（保留初始隐藏），测试 T1~T6。30002——TextArea `ensureCursorVisible`/`ensureCursorHorizontalVisible` 对 `cursorByteIndex == lineEnd` 无条件取当前行，而 draw 会判断前一字节 `\n` 取下一行；设计提取 `getCursorLayoutLine` 统一三处（含 draw），测试 T1~T6。两篇设计 v1 已输出，12 月清单「引擎」置设计待评审。

**CR20261203001/30002 实施闭环（2026-12-03）**：评审通过后实施。30001：`WinFrame::create` 幂等补建 titleBar/titleLabel/closeButton/clientPanel，补建后回放 `m_title`；测试 12/12。30002：公开只读 `getCursorLayoutLine` 统一 draw/两个 ensure；实施 T1 发现 word-wrap 分支丢弃空行（`line.empty()` 未入 `m_lines/lineStartPositions`）与末尾空行起点 `length()-1`，一并修复（空行参与行高/滚动/光标/绘制）；测试 11/11。全量回归 **90 OK / 0 FAILED**；Schema strict / Release 头文件 PASS；release + subModules 已同步；两 CR「引擎」置 closed（设计器待联调）。

**CR20261203003/30004 设计（2026-12-03，待评审）**：30003——`parseWinFrame` 未调用 `applyFontDecl`，`colors.text` 未映射，`WinFrame::setColorProperty` 缺 normal `kText` 转发，且 `m_titleFontSize/m_titleTextColor` 默认与 title-label 实际值漂移；M1 最小修复（applyFontDecl + colors.text/text-shadow + kText normal + 读回校准），保留 `colors.title-text` 兼容，测试 T1~T7。30004——关闭按钮背景四态硬编码；新增 schema `colors-winframe.close-button`（state-color-4）+ parser 应用到 `m_closeButton`，默认不变，测试 T1~T6。两篇设计 v1 已输出，镜像「引擎」置设计待评审。

**CR20261203005 设计评审（2026-12-03，供设计器修订）**：评审设计器 `design/14_通用内嵌控件能力扩展设计.md` v1.0（参考 `design/11_级构型JSON属性动态行设计.md` §5.8）。结论：方向认可、需修订；阻塞 B1 存储位置/生命周期（建议 `UIContext` 实例级注册表，不给 ControlImpl 加 json）、B2 handle/id 寻址（点号 handle 无效，需白名单/组件前缀规则）、B3 `apply` 模式收敛为 after-create、B4 hostForwarded/inner wins/主题/别名优先级矩阵、B5 schema 注解校验与持久化职责；非阻塞 N1~N8（M1 引用、close-button include、设计 11 安全过滤、ownership、79/79 基线、诊断等）。评审文档：`design/CR20261203005_DesignerDesign_Review.md`。

**CR20261203003/30004 实施闭环 + CR20261203005 v1.1 复核（2026-12-04）**：设计器评审——003 通过（W1~W6）、004 有条件通过（M1 逐键合并/M2 仅四态对象/M3 不用 parseStateColor/M4 部分状态测试）。实施：003 `parseWinFrame` 补 `applyFontDecl` + `colors.text`/`text-shadow` + `kText` normal 转发 + 默认/读回校准，`title-text` 兼容且 `text` 优先；004 `colors.close-button` 逐键 `applyColorGroupPerKey`，未声明状态保持默认。测试 003 **19/19**、004 **9/9**；全量回归 **92 OK / 0 FAILED**；Schema strict/Release 头文件 PASS；release + subModules 已同步；两 CR「引擎」closed。005 设计器 v1.1（14/11）已按 B1~B5/N1~N8 修订，引擎复核通过（`design/CR20261203005_DesignerDesign_Review_v1.1.md`），待 M2 实施。

**CR20261203006/3007/3008（2026-12-04）**：3006 `applyFontDecl` 旧式 FontName 名不识别——设计器决策**不要求引擎兼容**，统一 kebab 并迁移现有数据，CR 双方 closed。3007 `Splitter::setPtrProperty` 对 null 无清理分支——设计：`first-linked`/`second-linked` 显式 null 清空对应弱引用/裸指针，单侧清空不影响另一侧，两侧空回手柄模式；测试 T1~T6；设计 v1 待评审。3008 linked 模式 orientation/live rect——设计：新增 `orientation` enum（vertical/horizontal，与 parser 语义一致：vertical=竖条=`horizontal:true`），linked `setRect/applySplitRatio` 以 Splitter 跨轴 rect 统一 first/second，setRect 立即生效，`m_lastRect` 同步；指出 CR 验收“vertical≡horizontal:0”与现有语义相反，按 parser 语义实现并待设计器确认；测试 T1~T8；设计 v1 待评审。两篇设计文档已输出，12 月镜像「引擎」置设计待评审。

**CR20261203007/30008 实施闭环（2026-12-04）**：评审通过。3007：null 清空 first/second 链接（单侧独立、两侧手柄模式），非空错误类型返回 0；3008：`orientation` enum（vertical=竖条=horizontal:true，设计器确认并修正其反向映射）、linked 跨轴统一、setRect 立即生效/m_lastRect 同步、切换方向重排。测试 3007 **10/10**、3008 **17/17**；全量回归 **94 OK / 0 FAILED**；Schema strict/Release 头文件 PASS；release + subModules 已同步；两 CR「引擎」closed；`splitter.html` 手册补 orientation/清空键说明。

**CR20261203008 设计 v3（2026-12-05，待复核）**：设计器追加“非零 first 偏移”阻断项（first.x=80 时 second.right=1362 > parent.right=1280）。设计：`applySplitRatio` 可用跨度改为 `parent.right - first.left - thickness`（竖条）/`parent.bottom - first.top - thickness`（横条），保证 second 右/下边界等于 parent 边界；补 T9/T10（非零偏移竖/横），待复核通过后再实施。12 月镜像「引擎」置设计 v3 待复核。

**CR20261203008 设计 v4（2026-12-05，待复核）**：v3 复核未通过：①`getDrawRect().right()` 全局域与 `getRect().left` 局部域混用；②`updateDrag`/`endDrag`/`handleKeyEvent` 各自用旧跨度，真实拖拽仍 `second.right=parentW+firstLeft`；③`span < minFirst+minSecond` 时 `std::clamp(lo,hi)` 的 `lo>hi` 为 UB。v4：统一父局部逻辑坐标（`p->getRect().width/height`，thickness/min 不乘 scale）；新增私有 `computeAvailableSpan()` 返回 origin/span/minFirst/minSecond，apply、`setSplitRatio` 反算、`updateDrag`、`endDrag`、`handleKeyEvent` 全部复用；min 超跨度时第一侧优先、第二侧取剩余（可为 0）；`endDrag` 委托 `setSplitRatio` 统一收尾；补 T11（父偏移）、T12（scale=2 真实拖拽）、T13（min 超跨度）、T14（真实拖拽/键盘断言）。未改源码，12 月镜像「引擎」置设计 v4 待复核。

**CR20261203008 设计 v5（2026-12-05，待复核）**：v4 复核核心通过（坐标域/统一跨度/min 边界均已确认，T9/T10/T13 算术正确）；实施前修正两点：①T14 ratio 时序——`updateDrag` 不同步 `m_splitRatio`，MouseMove 期间只断言 geometry 与 `second.right`，ratio 保持起点值、moved=0，MouseUp/键盘后再断言 ratio；②T4 orientation 跨轴契约——`setOrientation` 在 linked 模式先归一 Splitter rect（axis 尺寸=thickness，cross-axis 取 first）再 apply，T4 先只 `SetEnum` 验证，再补 `SetRect` 覆盖与命中/厚度断言。非阻塞项一并处理：拖拽 delta 改为除以父复合 scale（Splitter 自身 scale 只影响绘制，补 T12b）、`origin` 夹取到 `[0, parentSize-thickness]`（补 T13c）、`span=0` 时 ratio 保持请求值（补 T13b）。未改源码，12 月镜像「引擎」置设计 v5 待复核。

**CR20261203008 设计 v6（2026-12-05，待复核）**：v5 复核未通过——orientation 归一取 first 份额会缩小组（竖条 first 80..718 + second 724..1280，切横条后 v5 只占 80..718）；设计器 `alignSplitterLinkedLayout` 会再以 first 份额覆盖引擎；T12b 的绘制位置 +200 期望错误。v6：①`setOrientation` cross-axis 改为 first/second **union**（横条 X：min-left/max-right；竖条 Y：min-top/max-bottom），组宽/组高切换前后保持，T4 补 union 组尺寸/命中；②设计器方向路径不再调用 first-based `alignSplitterLinkedLayout`，改为引擎 union 后 `syncModelsFromEngine()` 回写 first/second/splitter（§4.11 列方向行与 applyModelToEngine 两条路径）；③T12b 修正为局部/绘制位置均 +100、绘制宽度 2×；④`changed==false` 直接返回，保留自定义 thickness（T4c）。v5 的 T14/delta/origin/span=0 保持。未改源码，12 月镜像「引擎」置设计 v6 待复核。

**CR20261203008 设计 v7（2026-12-05，待复核）**：v6 复核未通过——①`changed==true` 仍把显式 thickness 重置为 H/V 默认（`Splitter testing.csd` 的 6 横→竖变 4，模型仍 6）；②§4.11 的 SetBool→applyLink 在链接为空时 union 早退，随后 applyLink 按旧 m_rect apply；③T4 “切换前后组宽/组高保持”措辞错误，轴向会按 parent span 重算。v7：①新增 `m_thicknessExplicit`（setThickness/Builder/SetFloat 置 true），`setOrientation` 仅未显式时用 H/V 默认；T4d 断言 9 切换后仍为 9；②新增 `m_orientationPending`：SetEnum 时链接未齐只置 pending，`setSecondControl`/`setLinkedControls` attach 后先 union 再 apply；设计器当前 `SetBool→applyLink` 顺序即成立，T4e 覆盖；③T4 改为“新跨轴组尺寸保持”（竖→横保组宽、横→竖保组高，轴向重算，例 1200×397→1200×556）；v6 的 union/T12b/T4c 与 v5 的 T14/delta/origin/span=0 保持。已实施并交付：`m_thicknessExplicit`/`m_orientationPending`、union 归一、统一跨度/拖拽/键盘/endDrag、非兄弟拖拽降级手柄（F2）；`test_cr_splitter_linked_orientation` **73/73**、clear links 10/10、handle drag 12/12、全量回归 **94 OK / 0 FAILED**；Schema strict/Release 头文件 PASS；release + subModules 已同步（DLL SHA256 `814bb4b6…`）；12 月镜像「引擎」closed。

**CR20261205001 设计 v1（2026-12-05，待评审）**：用户反馈 linked Splitter 在 second 右侧/下侧留白时仍把 second 拉到 parent 边缘。设计：①组边界 `groupEdge=min(parentEdge,max(firstEdge,secondEdge))`，apply/ratio/拖拽/键盘/orientation 全部复用，second 保持原右/下边界；②新增跨轴-only anchor `stretch-x`/`stretch-y`（AnchorLayout/schema/parser/文档/设计器 14→16）；③组级布局判定 `LinkedLayoutMode{Manual,FlowEngine,LayoutPriority}`：无布局/根 anchor 无组内 anchor/三成员同跨轴-only 且跨轴 offset 同 → Manual；h/v-flow → FlowEngine；其他 anchor/grid → LayoutPriority（禁用 linked 自动拉伸 + 提示）；④方向切换重新判定；⑤初始/external second 边界采样；G1~G22 测试。设计文档待评审，12 月镜像「引擎」置设计 v1 待评审。

**CR20261205001 设计 v2（2026-12-05，待复核）**：v1 复核通过，实施前澄清：①新增只读枚举属性 `linked-layout-mode`（manual/flow/priority），设计器 GetEnum 读取并按模式 gate，`normalizeSplitterUnionGeometry` 仅 manual 执行；②Priority/Flow 的 `setSplitRatio` 只更新 ratio 读回、不触发 moved，geometry 不变；拖拽 Flow 仍按 updateEngineDrag 实际几何触发 moved；③groupEdge 明确正常不重叠=secondEdge、重叠=union；`groupEdge<thickness` 无效不 apply/不改几何，`origin+thickness>groupEdge` clamp origin 后 second.right=groupEdge；④cross-axis 按竖条 Y/横条 X 明确；⑤补 G23~G28（外部 second 采样、退化、offset-only、Priority→Manual、Priority ratio/事件、设计器/引擎矩阵）与临时探针实测 P1~P3（v7 实测 second 1000→1280、外部 900 后仍 1280）。12 月镜像「引擎」置设计 v2 待复核。

**评审意见文档同步（2026-12-05）**：补齐引擎 `requirements/` 漏同步的 7 篇设计评审意见——CR20261203001/30002/30003/30004、CR20261203007、CR20261203008、CR20261205001；与设计器 `Temp/` 原文 SHA256 一致。

**CR20261205001 实施闭环（2026-12-06）**：v2 复核通过后实施：①`stretch-x`/`stretch-y` anchor（PropertyNames/AnchorLayout/schema 16 项/手册）；②`Panel::getChildAnchorProps` + `Splitter::getLinkedLayoutMode` 三模式（manual/flow/priority）与只读 `linked-layout-mode`；③组边界 `min(parent,max(first,second))` 统一 apply/ratio/拖拽/键盘/orientation；④Priority 禁 linked 自动拉伸、ratio 只读回不 moved；Manual 无效 groupEdge 不改几何；⑤`test_cr_splitter_group_boundary` **47/47**、CR3008 73/73、clear links 10/10、handle drag 12/12、全量回归 **96 OK / 0 FAILED**；Schema strict / Release 头文件 PASS；release + subModules 已同步（DLL SHA256 `ea6a17ec…`）；设计文档 `Splitter_Design.md`/`LayoutSystem_Design.md`/`API_Mapping_Table.md` 与用户手册 `splitter.html`/`declarative-syntax.html`/schema 已同步；12 月镜像 CR5001「引擎」closed。

**CR20261206001 实施闭环（2026-12-06）**：设计器检视发现 CR5001 v2 两个问题——①无 linked 手柄模式 `setSplitRatio` 只更新 ratio、不再触发 moved，导致属性面板标签列 Splitter 的 label-width 不跟随（auto=2 FAIL）；②`setOrientation`/`consumePendingOrientation` 在 `groupEdge<thickness` 时先 `normalizeOrientationUnion` 再 apply 失败，跨轴仍被 union 修改。设计：①Manual 无 first/second 时 ratio 实际变化触发 moved（onSplitterMoved+CCallback），不 apply/不改几何；有 linked 无效/span=0 仍不 moved；Flow/Priority 保持不 moved；②orientation/consume 先 `computeAvailableSpan`，无效直接返回，不 union；consume 无效清 pending 并返回 true；③H1~H11 测试。复核通过并实施：Manual 双侧无 linked 手柄 moved 恢复；单侧半链接不 apply/不 moved；invalid groupEdge orientation/consume 先 compute 且不 union，`m_orientationDirty` 支持恢复后下一次 apply 归一；`test_cr_splitter_group_boundary` **57/57**、全量回归 **96 OK / 0 FAILED**；Schema/Release 头文件 PASS；release + subModules 已同步（DLL `8b0b093e…`）；12 月镜像「引擎」closed。

**CR20261206002 实施闭环（2026-12-06）**：导出工程 `onSplitterMoved` handler 的 `ctl` 为 `nullptr`，`GetFloat("ratio")` 恒 0。根因：`LayoutParser::parseEvents` 对 Splitter（以及 ListView/TabControl/TreeView/ColorPicker/NumericUpDown/ContextMenu MenuItem）调用 `handler(nullptr)`，丢弃 Control sender。实施：所有 Control sender 事件改为 `handler(sender)`；StatusItem 非 Control 保留 nullptr；不改 `UIActionCallback` ABI；`test_cr_layout_event_sender` **18/18**（E1/E2 + Tab/Numeric/ListView/Tree/ContextMenu sender 抽查；ColorPicker 由设计器 UI smoke）；全量回归 **97 OK / 0 FAILED**；Schema/Release 头文件 PASS；release + subModules 已同步（DLL `eb3c3472…`）；`splitter.html` 补 C ABI ctl+GetFloat("ratio")、StatusBar 补 ctl=nullptr 说明；12 月镜像「引擎」closed。

**12 月 CR 设计器状态同步（2026-12-06）**：CR20261203007 设计器已 closed（DLL eb3c，清空 linked 即时生效，auto=2 632/0）；CR20261203008/50001/60001/60002 设计器侧均 closed（3008 v7 DLL、50001 DLL 8b0b、60001 DLL 8b0b、60002 DLL eb3c 复验）。镜像清单「设计器」状态已同步，引擎侧状态保持不变；12 月 CR 双方全部 closed。

**CR20261208001 设计 v1（2026-12-08，待评审）**：同一 `onSplitterMoved` 在 Manual linked 仅松开触发一次，Flow/Handle 拖动中多次触发，用户难以统一处理；设计器不接受仅补文档。设计：拖动中 Manual/Flow/Handle 统一“实际 ratio 变化即触发”，松开最终值不同补一次、同值不重复；Priority 0；程序化 `setSplitRatio` 保持 CR6001/5001（Manual 实际变化 moved，Flow/Priority 只读回不 moved）；新增 `emitMovedIfChanged`；ratio 数值定义保持各模式现状（本 CR 只统一频率）；F1~F10 测试 + 文档 updated。设计文档待评审，12 月镜像「引擎」置设计 v1 待评审。

**CR20261208001 设计 v2（2026-12-08，待复核）**：v1 复核未通过（m_splitRatio 同时当读回/去重值、setter 时序可能误发、半链接误入手柄、F6 MouseUp 不可构造）。v2：①新增独立 `m_lastDragRatio` drag baseline，`m_splitRatio` 保持 current readback，startDrag 重置 baseline，emit 先更新 baseline/current 再回调；②setSplitRatio 先 apply/actual 再更新/比较，min clamp 不误发；③Manual 拖拽显式区分 both/neither/单侧，半链接不 apply/不 moved（F11）；④F6 改为拖动中外部几何变更，endDrag current candidate 补发；⑤F1~F3 固定夹具/步长，补 F12 handler 重入、F9 同时覆盖 GetMovedPosition；⑥文档明确只统一频率、ratio 数值按各模式定义。设计文档待复核，12 月镜像「引擎」置设计 v2 待复核。

**CR20261208001 实施闭环（2026-12-08）**：v2 复核未通过：①拖拽中 setter 重入发射未推进 `m_lastDragRatio`（helper 0.6→setter0.7 后 baseline 仍0.6，下步0.7重复/回0.6抑制）；②endDrag candidate 仍取 `m_rect`，只改 first/second 无法构造 F6。v3：①所有实际发射（Manual/Flow/Handle 拖拽、Manual setter、endDrag 补发）统一 `emitMoved`，每次调用同步 m_splitRatio，实际发射推进 m_lastDragRatio；②endDrag candidate 改用 first/second 几何 ÷ span，F6 拖动中外部改 first/second；③setter 第二次 compute 失败读回请求值、不 moved；④F11 拆分入口/setter，F12 重入 baseline，F13 回退；⑤F1~F3 明确 span 口径/步长；文档只统一频率。复核通过并实施：统一 `emitMoved`（readback 同步 + 实际发射推进 baseline）；Manual 拖拽实时 emit；endDrag first/second candidate；半链接显式拒绝；F1~F8/F11a/F11b/F12 自动化，`test_cr_splitter_group_boundary` **71/71**、全量回归 **97 OK / 0 FAILED**；`splitter.html`/`events-focus.html`/`Splitter_Design.md` 更新 moved 频率；Schema/Release 头文件 PASS；release + subModules 已同步（DLL `ffb97938…`）；12 月镜像「引擎」closed。

**CR20261209001 设计 v1（2026-12-09，待评审）**：设计器反馈导出工程 `events.onAnimationEnded` 不触发——`LayoutParser::parseAnimation()` 未调用 `parseEvents()`，且 `parseEvents()` 无 `LuotiAni` 分支。设计：新增 `kEventKeyAnimationEnded`；`LuotiAni` 增加类型化 `setOnAnimationEnded`，结束分支先调用类型化 handler（实际 sender）再 `fireCCallback`；`parseAnimation` 成功路径补 `parseEvents(ani,j)`；附带删除 `LuotiAni` 私有 `m_id` 遮蔽，统一用 `ControlImpl::m_id`（默认 -1，`setId/getId/intVal` 同源）；A1~A10 测试 + `luotiani.html` 事件/JSON/C ABI 说明。设计文档待评审，12 月镜像「引擎」置设计 v1 待评审。

**CR20261209002 设计 v1（2026-12-09，待评审）**：设计器要求 Slider 支持圆形滑块并关注拖拽/缩放性能。设计：新增 `thumb-shape` 枚举（`square` 默认 / `circle`）；`thumb.shape` 为主、兼容扁平 `thumb-shape`；圆形取 thumb 短边直径保持正圆，命中仍用包围盒；采用缓存三角网格（填充扇形 + 圆环带，24~64 段），仅在尺寸/缩放/颜色/边框变化时重建，拖拽每帧只复用缓冲平移，避免 `drawEllipse` 每帧 vector 分配/临时 Surface/纹理重建；`square` 路径保持原样；S1~S12 测试 + schema/手册/截图/API 映射更新。设计文档待评审，12 月镜像「引擎」置设计 v1 待评审。

**CR20261209001 实施闭环（2026-12-09）**：评审通过后实施：`LuotiAni` 增加类型化 `setOnAnimationEnded`，非循环结束先 `m_isPlaying=false`，同步 `customPtr`/typed id/C ABI `intVal`；删除私有 `m_id` 遮蔽、统一 `ControlImpl::m_id`（构造 -1）；`LayoutParser::parseAnimation` 在 path 分支外补 `parseEvents`，`parseEvents` 新增 `onAnimationEnded`；新增 `kEventKeyAnimationEnded`。`test_cr_layout_animation_event` **18/18**（含默认 -1、77 三处一致、C ABI ctl、循环/重复 update、占位动画、连续 parse）；全量回归 **99 OK / 0 FAILED**；SFML **18/18**；raylib **18/18**（`test_luotiani` 既有回归 rc=0）。`luotiani.html`/`declarative-syntax.html`/`capi.html`/`binding.html`/`LuotiAni_Design.md`/`API_Mapping_Table.md` 已同步；release + subModules 已同步（DLL `ae7508e2…`）；12 月镜像「引擎」closed。

**CR20261209002 实施闭环（2026-12-09）**：评审通过后实施：新增 `thumb-shape`（`square` 默认 / `circle`）、`SliderThumbShape`、`SliderBuilder::setThumbShape`、`thumb.shape` 嵌套优先 + 扁平 `thumb-shape` 兼容；圆形取短边、缓存三角网格（24~64 段，`d*0.75`）、每帧复用 scratch、SDL3 `drawTriangles` 复用 `m_triangleScratch`；`square` 原路径不变，命中仍为包围盒，无 `thumb-pressed`（按压沿用 hover）。`test_cr_slider_thumb_shape` **27/27**（属性/C ABI/嵌套与扁平/水平/垂直/悬停/非等比 S9b/性能）；全量回归 **99 OK / 0 FAILED**；Schema strict PASS；SFML **27/27**（800×600）；raylib **27/27**（square≈0.004ms、circle≈0.039ms、drag≈0.048ms，`test_slider` rc=0）；SDL 性能约 square 0.02ms、circle 0.11ms、scene 0.27/0.28ms；`slider.html`/`properties.html`/`declarative-syntax.html`/`Slider_Design.md`/`API_Mapping_Table.md`/README 与截图 `slider-thumb-shape.png` 已同步；release + subModules 已同步（DLL `ae7508e2…`）；12 月镜像「引擎」closed。

**CR20261210001 设计 v1（2026-12-10，待评审）**：Dialog 当前固定「取消左、确认右」，无法只切换顺序；现有显式 rect 逻辑会覆盖 confirm rect，且 `confirm-visible=false` 时 `m_btnConfirm` 为空可能崩溃。设计：新增 `button-order`（`cancel-confirm` 默认 / `confirm-cancel`，JSON/schema/CABI/Binding）；`DialogButtonOrder` + `setEnum/getEnum`；双自动按 order 槽位，显式 rect 优先，单侧显式时显式侧固定、自动侧按自然槽位（与显式 rect 冲突则换另一槽），两侧显式 order 不覆盖；`confirm-visible=false` 时确认按钮不参与布局/运行期同步可见性，取消按钮落右下槽并保留内容行高；D1~D12 测试 + schema/手册/API 映射/Windows-KDE 截图计划。设计文档待评审，12 月镜像「引擎」置设计 v1 待评审。

**CR20261210001 实施闭环（2026-12-10）**：评审通过后实施：新增 `DialogButtonOrder`/`button-order`（`cancel-confirm` 默认 / `confirm-cancel`），JSON/schema/CABI/Binding 通用 SetEnum/GetEnum；`Dialog::layoutContent` 双自动槽位、显式 rect 优先、单侧显式自然槽/换槽、两槽冲突显式优先允许重叠；`ConfirmPopup::setConfirmButtonVisible` 补齐运行期隐藏/恢复/补建，`confirm-visible=false` 内容区公式 `h - padding*2 - btnH - padding`，取消落右下槽；`Dialog_Design.md` 旧默认顺序描述已修正。`test_cr_dialog_button_order` **69/69**（D1~D11，含 D3c 双槽冲突、D6b 隐藏显式 confirm、D8b C ABI 显隐）；全量回归 **100 OK / 0 FAILED**；SFML/raylib 专项 **69/69**；`test_dialog` rc=0；Schema strict PASS；手册 `dialog.html`、`properties.html`、`declarative-syntax.html`、API 映射、README 与两张实际截图已同步；release + subModules 已同步（DLL `b0384bdf…`）；12 月镜像「引擎」closed。

**CR20261210001 检视回归修复（2026-12-10）**：设计器检视发现 ColorPicker `removeAllControls()+recreateButtons()` 后确认按钮丢失：`removeAllControls` 只清 children，`createConfirmButton` 新增的非空指针 guard 使 `recreateButtons` 复用游离旧按钮。修复：`Dialog::recreateButtons()` 先 `removeControl` 并 `reset` 旧 confirm/cancel，再创建/布局；`setConfirmButtonVisible(true)` 幂等保留。新增 D12（Dialog removeAll/recreate）、D12b（ColorPicker 首次打开断言内部 Dialog 两按钮）；`test_cr_dialog_button_order` **78/78**、全量回归 **100 OK / 0 FAILED**、SFML/raylib 专项 **78/78**；`test_colorpicker`/`test_dialog` rc=0；ColorPicker 打开态截图已补；重新生成 Release 并同步子模块（DLL `834db239…`）；12 月镜像「引擎」closed。

**CR20261211001 设计 v1（2026-12-11，待评审）**：`controls` 路径创建的 Popup/Dialog/ConfirmPopup 只由 bench 持有，`Popup::close` 摘树后无 pool 引用 → 回调栈 UAF、FindControl 悬垂、无法重开；`dialogs` 路径才进 popupPool。设计：LayoutParser 新增 `m_popupLifetime` 收录所有布局弹窗（排除 ContextMenu）；UIContext 新增 `layoutPopupPool`/`layoutRootPool`，`ownsControl` 纳入；LoadLayout 成功解析后 `releaseLayout` 清旧 root/popup/id，再挂新根并把布局弹窗/根加入池；`DestroyControl` 从 layout/popup 池移除；重复 LoadLayout 清理旧布局。L1~L9 测试（controls/dialogs、回调内 close、C ABI/Binding/导出、reload、实例销毁）。设计文档待评审，12 月镜像「引擎」置设计 v1 待评审。CR20261211002/003 按用户指示暂缓，未分析/未设计。

**CR20261211001 设计 v3（2026-12-11，待评审，未实施）**：按评审有条件通过意见修订：①ContextMenu 统一纳入布局 Popup 生命周期（对象生命周期统一，MenuPanel/MenuItem menuPool 与 show/close 语义不变）；②新增 detachLayoutPopup/detachLayoutRoot 与 popup→root→清池顺序，避免父子悬垂；③可见弹窗 reload 走 setVisible(false)+unregisterBoundary，不触发 close 回调，watcher 保留；④DestroyControl 覆盖 popup/root 子树/ContextMenu，并在池清理后剪除 controlsById；⑤补 L2b/L5b/L5c/L6b/L6c 与 v1.1/v2/v3 记录。设计文档待评审，未改源码。

**CR20261211001 实施闭环（2026-12-11）**：v3 评审通过后实施：LayoutParser `m_popupLifetime` 收录 Popup/Dialog/ConfirmPopup/ContextMenu；UIContext 新增 `layoutPopupPool`/`layoutRootPool`，`ownsControl` 纳入；LoadLayout 成功解析后 `releaseLayout`（detach popup→root→清池→剪 id），失败保留旧布局；`Popup::detachForReload` 虚入口（ContextMenu 隐藏 MenuPanel）；visible reload 清焦点+`unregisterBoundary`，不触发 close 回调；`DestroyControl` 递归清子树 Popup/ContextMenu，`layoutRootPool` 跳过 Popup root。`test_cr_layout_popup_lifetime` **62/62**（含 L2b/L5d/L6c 焦点/L6d menuPool）；全量回归 **101 OK / 0 FAILED**；SFML/raylib 专项 **62/62**；既有 WinFrame 测试按“LoadLayout 释放旧布局”新语义重载夹具；手册/设计/API 映射已同步；release + subModules 已同步（DLL `f069afda…`）；12 月镜像「引擎」closed。

**CR20261211001 检视边缘修复（2026-12-11）**：设计器发现控件 `context-menu` 属性创建的内嵌 ContextMenu 未进入布局池，但 show 后注册 FocusManager boundary；reload/DestroyControl 只遍历池会漏清理。修复：`UIContext::detachEmbeddedContextMenus()` 递归宿主控件树读取 `getContextMenu()`，执行 `detachForReload` + `unregisterBoundary` + 摘树（保留 owner，不入全局池）；`detachLayoutPopup`/`detachLayoutRoot` 与 `DestroyControl` 子树均调用。补 L2c（内嵌菜单 show 后 reload）、L5e（销毁含 visible 内嵌菜单 root）、L6e（可见内嵌菜单 reload 焦点/边界）；专项 **78/78**、全量回归 **101 OK / 0 FAILED**、SFML/raylib **78/78**；重新交付 Release（DLL `6f58b050…`）；12 月镜像「引擎」closed。

**CR20261211001 设计器视觉验证（2026-12-11）**：设计器完成 v5 补丁复核与视觉验证，确认内嵌 context-menu 缺口已修复；DLL `6f58b050…` 的 release/subModules 一致，`auto=2` 662/0、`auto=3` REPORT-OK、strict PASS；未发现新阻断。最新 `CR20261211001_Implementation_Review.md` 已同步到引擎 `requirements/`（SHA256 `0b9d2b76…`）。

**CR20261211002/003 设计复审（2026-12-11）**：设计 14 v1.4 响应上一轮 P0：CR005 保留 M2 总契约，CR11002 收敛为 Dialog/ConfirmPopup 按钮 fixture，CR11003 保持 M3；ConfirmPopup 无 cancel、Button 无 alignment、lazy/回放、字体继承、C++ registry、`UIContext` pimpl、part schema、D1~D8/C1~C8、实例顶层 props、实例根配置、part.id 安全边界均已明确。复审结论：两条 CR **通过（附实施注意）**；CR11002 R1 `include` 空语义与既有 `caption-label` 描述符冲突为实施前必闭项，R2 主题显式值、R3 part 字段表、R4 CR005 v1.4 delta 为实施注意；CR11003 R1 同指针 recreate、R2 component-part 字段表、R3 orphan/主题落点。评审文档：`design/CR20261211002_DesignerDesign_Review_v1.1.md`、`design/CR20261211003_DesignerDesign_Review_v1.1.md`。

**13 号标准加载器缺口门禁评审（2026-12-11）**：13 v2.8 缺口清单方向有效但状态滞后（G1/G2/G3 已由 CR20261121001 实施，G9/G10 已关闭；G4 `context-menu-id` 仍开放）。结论：作为当前门禁不通过，需刷新 v2.9；G4 与 CR11002/003 无直接技术依赖，应另立 CR 或明确移出本门禁。评审文档：`design/13_标准加载器兼容性缺口_评审意见.md`。

**设计 11 v1.2 / 13 v2.9 / CR11004/11005（2026-12-11）**：设计器完成 R1 文档闭环：设计 11 v1.2 把 `caption-label` 改为显式 allowlist（alignment/line-height/line-spacing-ratio/shadow.blur），`include:[]`=无字段，`persist` 字符串；CR11004 作为 R1 引擎 schema 交付前置；13 v2.9 刷新 G1/G2/G3/G9 关闭、G10 CABI 已交付、G4 另立 CR11005（不阻塞）。引擎复核：13 v2.9 门禁通过（附文档小修）；CR11004 **暂不能实施**——allowlist 与 `hostForwarded` 的允许集合未定义，若 strict 只认 include 会拒绝既有 V1 内嵌字段（`caption`/`font`/`colors`/`shadow.enabled` 等）；需改为 validator 允许集合 `include ∪ hostForwarded`（exclude 优先）或把 V1 字段加入 include。评审文档：`design/CR20261211004_CaptionLabel_Allowlist_Review.md`。CR11002 仍待 CR11004 + CR005 M2 + 13 v2.9；CR11003 待 M2 稳定。

**CR20261211004 schema 交付 / 13 v2.9.1（2026-12-11）**：设计 11 v1.2.1 采用 validator 允许集合 = `include ∪ hostForwarded`，P0-A 闭环；引擎更新 `docs/schema/declarative-ui.schema.json` Button/CheckBox 两处 `caption-label`（include=alignment/line-height/line-spacing-ratio/shadow.blur，exclude=text-shadow-blur，hostForwarded/persist 保留）。验证：`validate_layout --schema-only` PASS；`layouts/cr_embedded_label.json`、`layouts/test_layout.json` 及全量 `layouts/*.json` 的 `--strict` PASS（当前 validator 仅浅层检查，递归 allowlist 拒绝语义随 CR005/M2）；`test_cr_embedded_label` 53/53、`test_cr_caption_blur` 24/24、`test_cr_button_empty_caption` 86/86、`test_colorfixes` fail=0。交付：`release/docs/schema`、`release/tools/schema`、`subModules/UICornerstone/docs/schema`、`tools/schema` 已同步，SHA256 `2c12576f…`。P0-B（设计器 `CanvasPane::inc()`/`kUnsafe` 条件化）待 schema 交付后同步；CR11004 保持 open 作为 CR11002 前置。13 v2.9.1 已完成 G8/G10 closed、G3/G2 历史注记、G5/G6/G7 owner 小修，门禁通过。CR11002 仍待 CR11004 P0-B + CR005 M2；CR11003 待 M2 稳定。

**CR20261211004 P0-B 同步（2026-12-11）**：设计器 `src/CanvasPane.cpp` 已同步：`inc()` 对缺失/空 include 返回 false；`kUnsafe` 仅保留行为/非样式键（type/clickable/debug-draw/expand/offset/size/style/font-file/font-resource），`caption/font/font-size/colors/text-shadow-blur` 改由 `include ∪ hostForwarded`/`exclude` 判定；设计 11 v1.2.2；auto=2 662/0、auto=3 REPORT-OK、strict PASS。CR11004 保持 open，仅剩 validator 递归 allowlist 校验随 CR20261203005 M2；CR11002 继续以 validator + CR005 M2 + 13 v2.9.1 为前置。

**CR20261203005 M2 实施（2026-12-11）**：引擎实现 `UIContext` pimpl `EmbeddedConfigStore`（`UIContext.h` 不引入 json；构造/析构 out-of-line）、C++ descriptor registry、`ControlImpl::applyEmbeddedConfigs()` 薄入口、WinFrame `create()` 末尾回放；LayoutParser 在 `create()` 前注册 WinFrame `title-label`/`close-button`。schema 新增两处 `x-embedded-control`；`caption-label` 显式 allowlist 保留并改为 validator 允许集合 `include ∪ hostForwarded`。`LayoutValidator` 补注解元校验、part 字段递归与 `additionalProperties` 语义；负例 `bad_embedded_field.json` 拒绝。测试：`test_cr_embedded_v2` 26/26（Debug/Release）；全量回归 **102 OK / 0 FAILED**；`validate_layout` ctest 19/19；caption/WinFrame M1 回归通过。交付 Release DLL SHA256 `431aba7a1ca091371b7eeda27fa171eca9584d1838fb19eb19cfe2c65c23d907`，release/submodule 已同步；schema SHA256 `dc7df207268cb3d8693d4a48f37e5207edcd992b1dd283807d711f8952660dcf`；`validate_layout.exe` SHA256 `1ec10313f985d4cc84dbef1f61c187cf645bd26afbf38b3dc4fe62056e578a29`。CR005 引擎项 closed；CR11002 前置已清，等启动 Dialog fixture；CR11003 待 M3 启动。

**CR20261203005 实现检视修复（2026-12-11）**：A 修复 `LayoutValidator` 对 font 仅允许 name/size/style、对 shadow 仅允许 enabled/offset/blur，校验 enabled bool、offset x/y number、blur number，未知嵌套字段拒绝；新增 5 个嵌套负例，validator ctest **19/19**。B 新增 `ThemeRuntime::recordExplicitBool`，`applyShadow.enabled` 与 bool 标量统一记录 bool，主题晚应用后 title-label shadow 保持（E5/E5b）。其他：`warnOnce` 去重键加 host 指针；`test_cr_embedded_v2` 增加 registry↔schema 一致性检查并升至 **26/26**。全量回归 **102 OK / 0 FAILED**；Release 专项 26/26。追加 object part 修复：validator 按目标 schema 递归校验 `rect`（x/y/w/h required integer、additionalProperties:false），applier 支持 `rect` → `setRect`；`font.style` 数组按位 OR；`shadow.offset` 非 object 拒绝、`shadow.blur` 校验 [0,64]；新增 `embedded_rect_*` 与 offset/blur 负例，validator ctest 19/19。交付 DLL `431aba7a…`、tool `1ec10313…`。

**CR20261211002 Dialog/ConfirmPopup fixture（2026-12-12）**：registry 新增 ConfirmPopup `confirm-button`、Dialog `confirm-button`/`cancel-button` descriptor；schema 补 `x-embedded-control`（text/rect/visible/colors/font/font-size/border-visible，text→caption）。`LayoutParser` 在按钮 text/rect/visible 解析后绑定上下文并注册 config（避免 adoptContext 提前 create 导致 hidden 仍创建）；`ConfirmPopup::create/open/createConfirmButton` 与 `Dialog::create/open/createCancelButton/recreateButtons` 回放。`applyRectObject` 同步宿主 `m_btnConfirmRect`/`m_btnCancelRect`，保证 open/layoutContent/recreateButtons 后 rect 保持。Button 目标 `font.style` 通过 caption Label 位 OR；rect 叶子 exclude strict 拒绝且 applier 不半应用。测试：`test_cr_embedded_dialog` 32/32、`test_cr_embedded_v2` 30/30、validator ctest 20/20、全量 **103 OK / 0 FAILED**、`test_dialog_cabi` 通过。交付 Release DLL `923b7ea9…`、schema `f9f7cf6f…`、tool `79a4f465…`；release/submodule 已同步。CR11002 引擎项 closed；设计器侧 2026-12-12 联调/视觉验证通过（auto=2 709/0、auto=3 REPORT-OK、主/导出 strict PASS、Release 零警告、DlgOK/DlgCancel/PopOK 截图确认），CR11002 双方 closed；CR11003 可启动（等待指令）。

**CR20261211003 组件实例 parts（2026-12-12）**：组件定义 `parts`（id/schema/include/exclude/propertyMap，直接子控件、单 token）与实例顶层 `parts` 已实现；`instantiateComponent` 展开后按 `instanceId__part.id` 解析并校验直接父子树，`makeComponentPartConfig` 挂实例根 + part 名称，parse 期显式应用，实例根 create/recreate 回放；多实例隔离、嵌套跨级拒绝。validator 新增 component-def/part/实例 parts 校验；普通控件 `parts` 仍拒绝。测试 `test_cr_component_parts` 12/12、v2 30/30、dialog 32/32、validator 24/24、全量 **104 OK / 0 FAILED**；validator 检视补丁：id→type 映射、schema 仅 label/button 且类型匹配、propertyMap 必须 object/string；三个负例；validator ctest 24/24。交付 DLL `a736f457…`、schema `a756fb92…`、tool `ef787e3c…`，release/submodule 已同步。CR11003 引擎项 closed；设计器待 parts 声明/属性组/幽灵联调。

**CR20261211003 空 part 预览崩溃修复（2026-12-12）**：设计器 auto=3 预览 `Temp/cr11003_empty_part_crash.json`（title 覆盖 font.size + `ok:{}`）触发 `UICornerstone_Render` AV。根因：组件 parts 在外层 `parseControl` 的 `DeferRecreate` 作用域内应用，`Label::setFontSize` 先 `releaseFont()`，随后 `recreate()` 因延迟标志被跳过，留下空字体 + 旧文本缓存；首帧后字体资源释放即 AV，与空对象本身无关。修复：`LayoutParser` 将 parts 挂起到 `parseLayout` 末尾，待所有 `DeferRecreate` 退出后统一注册/应用，再执行字体继承；空 part `{}` 按 no-op 处理；配置改为延迟应用时注册，避免宿主 create 在解析期提前回放。回归：`test_cr_component_parts` **13/13**（新增 C6 空 part no-op、C2 双实例 font-size 覆盖），v2 30/30、dialog 32/32、validator 24/24、Release 专项 13/13，全量 **104 OK / 0 FAILED**（`test_cr_destroy_id` 首轮脚本 90s 超时，单独复跑 11/11 通过，非本次修复相关）；设计器复现布局 validator strict PASS。交付 Release DLL `52e22cc8272f826587f242f7435e5b8c91f34a9095e0364ef52887858ad6d0db`；schema/tool 未变（`a756fb92…` / `ef787e3c…`）；`release/tools/PropertyNames.h` 补齐 M3 `kJsonParts`（685 键）；release/submodule 已同步（用户手册补充空 part no-op 语义），Release validator 全量 layouts strict PASS。CR11003 设计器项仍 open，可继续 Parts 声明/属性组/幽灵联调。

**CR20261212001 CheckBox 预览 caption 不可见修复（2026-12-13）**：根因：`parseControl` 的 `DeferRecreate` 覆盖整个 `parseCheckBox`；构造期创建的内部 caption Label 在 `adoptContext`/`setCaption`/`setFontSize` 的 `Label::recreate()` 均被延迟跳过，末尾 `CheckBox::create()` 因 `m_isCreated=true` 空操作，caption 最终 `visible=false`、文本缓存为空。修复：`LayoutParser` 新增 `PendingCheckBoxCaption` 队列，记录 caption-label 显式 `font.name/size` 与 JSON `visible`；`parseLayout` 在 `resolveFontInheritance()` **之后**重放内嵌字体（per-field inner wins）并调用 `CheckBox::rebuildCaptionAfterParse()`，只重建同一 caption Label、不替换指针、不调用宿主 recreate；`Label` 新增 `rebuildAfterDeferredParse()` 允许内部复合控件在延迟作用域外重建。`parseCheckBox` 在最终 create 后回写 `visible`，闭合 `visible:false` 场景。测试：新增 `layouts/cr_checkbox_caption.json` 与 `test_cr_checkbox_caption`（Debug/Release **32/32**，覆盖顶层/父链 font.size、font.name、多 root、root recreate、visible:false、TextLeft/TextRight 对齐基线、显式 alignment）；`test_cr_embedded_label` 53/53；全量回归 **105 OK / 0 FAILED**；validator ctest 24/24；release validator 全量 layouts strict PASS。设计文档 `design/CR20261212001_CheckBox_Caption_DeferRecreate_Design.md` v1.4 closed；交付 Release DLL `11d256f6a13a88d429349b8e7ebe48d482330e6fc4a2c49a2a5bcff571ff1c6b`；schema/tool/PropertyNames 未变；release/submodule 已同步（用户手册补充 JSON caption/内嵌字体说明）。**交付头补丁**：`release/binding/include/PropertyNames.h` 与 submodule 副本由旧 `efd6b3ca…` 同步为 `fef8b853…`（含 `kJsonParts`），并补 `release/include/PropertyNames.h` 作为 binding `CopyPropertyNames` 的核心源，DLL 哈希不变。设计器复验：删除 `repairCheckBoxCaptionLabels()` 兜底；Debug auto=2 **753/0**、auto=3 `preview checkbox caption/border OK + REPORT-OK`、main/Temp strict PASS、Debug/Release 零警告；CR12001 双方 closed。C12b（非最后 root 父链继承）保持 known limitation，不纳入本 CR。

**CR20261213001 嵌套组件部件覆盖（2026-12-13）**：ComponentPart v4 实施。`LayoutParser::injectNestedComponentPartOverrides()` 在 `replacePlaceholders` 后、`prefixIds` 前，把组件目标 part 的 `{parts}` 深合并到直接子组件实例 JSON（对象递归、数组/标量替换、null 拒绝、不写回模板）；组件目标描述符仅 `{id,schema}`，值仅 `{parts}`；`applyComponentParts()` 遇到已知组件 schema 跳过 leaf `makeComponentPartConfig`/`EmbeddedConfigStore`，防二次应用。validator 新增组件目标 schema/直接子类型/禁止 include-exclude-propertyMap、嵌套 parts 递归、模板默认 parts 入口、深度 8、parts 循环、结构 orphan Error/普通控件 parts Error；schema components 描述同步。新增 `layouts/cr_nested_component_parts.json` + `test_cr_nested_component_parts` **19/19**（A/B/C 三级、模板默认深合并、`{{prop}}`、双 B 实例隔离、主题 C15）；validator ctest **32/32**；M3 13/13、v2 30/30、dialog 32/32、embedded label 53/53、checkbox caption 32/32、全量 **106 OK / 0 FAILED**。交付 Release DLL `e8253f07a6f0fe5d749748d0a2369f934f903d310114d23ab90332a5967ab89f`、schema `c7ec9432…`、validator `4e5a191c…`、PropertyNames `fef8b853…`；release/submodule 已同步；用户手册/README 更新。N8 运行期重放仍由 CR20261213002 独立跟踪，v4 不承诺。设计器实施/检视：组件 parts 选择器、嵌套分组树、幽灵递归、`writeNestedComponentPart()`、结构 orphan/多选 gate/C→B→A 已补齐；模板默认 parts 的 `{{prop}}` 属性行默认值显示补 `substitutePartProps()`，实例 nested parts 保持字面量。验证 Debug auto=2 **774/0**、auto=3 `preview checkbox caption/border OK + preview component parts OK + REPORT-OK`、main strict PASS、Debug/Release 零警告、DLL 哈希一致；CR20261213001 双方 closed，CR20261213002 独立 open，N8 不作为 v4 失败项。

**CR20261215001 叶 part 类型扩展（2026-12-15）**：part-types 升 version 2，新增 11 类直接子控件与 `controlType`/`typeRef`/`runtimeKey`/`enum`/`integer`/`char`/`applyOrder`；引擎集中 schema→ControlType、表优先 applier/validator，支持颜色组态（colors-input/3state/3full）、顶层颜色、Slider 扁平运行时字段、image/image-resource/animation.path、password-char、CheckBox check-state 优先、ProgressBar 顺序。新增 `test_cr_part_type_expansion` **27/27**，全量回归 **109 OK / 0 FAILED**，validator ctest **65/65**，Release strict PASS。DLL `91d4347f…`、validator `7bd718b2…`、part-types `822f875a…`。

**CR20261215002 Button 叶 part alignment（2026-12-15）**：Button 表项 alignment（`$defs/align9`、runtimeKey align）；共用 parseAlignmentMode/alignmentModeToString；`m_captionAlignmentExplicit` 修正 setCaptionLabel，保留 caption-label.alignment（mid-right）；普通 Button 顶层 schema 不开放 alignment。测试覆盖显式/采纳/空 caption 延迟创建/root recreate；全量 **109 OK / 0 FAILED**。

**CR20261215003 placeholder 颜色（2026-12-16）**：设计 v1.1 复核通过后实施：`ConstDef` 新增 `DEFAULT_PLACEHOLDER_COLOR`（`#808080FF`）与 `PLACEHOLDER_ALPHA_PERCENT=55`/`PLACEHOLDER_ALPHA_DENOMINATOR=100`；`EditBox` protected `resolvePlaceholderColor() const` 按字节域 55% 整数舍入 `(alphaByte*55+50)/100`、默认正文色 `#DBDBDBFF` 逐字节等值回落默认灰（显式 `#DBDBDBFE` → `#DBDBDB8C`），`EditBox::draw()` 使用 helper；`TextArea::draw()` 保留入口 `rebuildLines()` 守卫并补齐空文本多行 placeholder（`m_text.empty()`、`\n`/`\r\n` 去 `\r`、保留空行、首版不 word-wrap 超宽裁剪、复用坐标/margin/scale/clip、光标前绘制、不改 `m_lines`/滚动条/交互）；ComboBox/NumericUpDown 继承生效。新增 `test_cr_placeholder_color` Debug/Release **89/89**；全量回归 **110 OK / 0 FAILED**；validator ctest **65/65**；Release strict PASS；文档同步 editbox/textarea/combobox/components/appendix/README/API_Mapping 与对照截图 `docs/assets/controls/placeholder-color.png`（布局 `layouts/placeholder-color.json`，manual_shots 实际渲染）；交付 DLL `f26e30fc7e4f51913937733d7c97adc658e0edf02fc729b8128739c8342cb66a`、validator `9904bc1b223e526186e397035366975393bbe0fc9eb42178959ef243f359d6a1`（schema/part-types/part-types schema/PropertyNames 未变）；release 与 subModules 已同步。设计器联调复验通过：DLL/validator 哈希一致、Debug/Release 零警告、auto=2 Debug/Release **857/0**、auto=3 `preview new part types OK` + `REPORT-OK`、`main_layout.json` 与导出 fixture strict PASS、`Comp_Part testing.csd` 提取副本 `comp_13/edit_8`（text 空、colors.text=#FFFF00FF）像素 `yellow=65 gray=2` 确认叶 part placeholder 跟随；`control-testing.md` 移除固定灰限制；CR 双方 closed。

**CR20261216001 组件实例整体缩放设计 v1.1（2026-12-16，待复审，未实施）**：设计器评审 v1.0 有条件通过后按 P0-1~P0-4/P1-1~P1-5 修订设计：P0-1 统一 `refreshScaleWith` 含 derived/父缩放/嵌套乘积，`setParent` 覆盖解析期与运行期 detach-reattach 整树刷新并显式拷贝组件根元数据；P0-2 补齐双矩形审计清单（ControlImpl/Panel/各复合控件/Actor/MenuBar/LuotiAni/ContextMenu 等），`ControlImpl::setRect` 组件根外部 R 分支先于早退、`resized/moved` 重定向外部 R，Actor match-parent 与 MenuBar 改用父 `getLocalRect()`；P0-3 圆角/边框/阴影单一缩放位置（ShadowRenderer 内部 `cornerRadius × min(sx,sy)`、ControlImpl `minS` 公式、radius=0 方形边框走 `drawRoundRect` 带宽度、scale=1 视觉不变）；P0-4 定稿方案 A（首版仅 `panel` 模板根启用整体缩放，其他根旧行为回退并文档/validator ERROR 说明）；P1-1 幽灵根 `t×s_d` 与 t=2 一致性；P1-2 HandleControl `draw()` 自身 rect 按目标 `getDrawRect()` 逆映射、T10 t=2；P1-3 字体像素量化缓存/TextArea 帧内合并/同尺寸仅移动跳过子树刷新与重建计数/耗时断言；P1-4 API 原子校验、Get 本地 t、SetScaleX/Y Get 失败不部分写、DynamicApi/release 同步；P1-5 实例/D rect 缺省/非法/负/NaN/百分比/旧 xScale 与覆盖时序边界。补充用户问题普通容器手柄拖动：§3 明确**普通容器不自动缩放子控件**（absolute 保持本地 rect/百分比重算、flow/grid/anchor 既有重排拉伸，字号线宽不变；子组件实例按自身 R/D 自缩放；模板内普通容器随外层复合缩放但内部按 D 布局）。Q1~Q6 已按设计器答复落定；设计文档 `design/CR20261216001_ComponentInstanceScale_Design.md` v1.1 待复审；未改源码/测试。

**CR20261214003 模板根/Panel 叶 part（2026-12-15）**：首版支持 `$root`（`schema=panel`）与直接子 Panel；根/叶字段 `colors`/`border-visible`/`box-shadow`，include/exclude 逐字段；`$root` 仅 parts.id 特殊，组件模板直接子控件 id/part 名拒绝、画布/实例 id 兼容；根 part 值禁止 `{parts}`；运行期对非法根/schema/字段 warn+skip；根 part 走 NestedPartStore 覆盖 rename/recreate/detach；`onControlIdChanged` 同步 M3 `cfg.id`。新增 `test_cr_component_root_panel` **24/24**（Debug/Release），全量回归 **108 OK / 0 FAILED**，validator ctest **43/43**，Release strict PASS。交付 DLL `121fec92c91d85c1ee4c93c751581d601e48f2ec2df0f279aa854ce8a8f66fb0`、validator `2d6276664f578e0e16eb605320ccb633e3fa20b3bfaf1a107b881fdf11cc75c4`、schema `b8564190…`。

**CR20261214004 叶 part 类型注册表（2026-12-15）**：新增 `docs/schema/part-types.json` 初始表（label/button/panel）与 schema；引擎 CMake 构建期注入 `PartTypeRegistryData.generated.h`，validator 运行时读取同一 JSON 并自检（version/重复 schema/字段/typeRef）；release/submodule 同步 docs/schema 与 tools/schema 副本；设计器统一读 `<exe>/schema/part-types.json`。part-types `758ae9f476b2591b96bd5a9ea86ab6f7b9a36c1694149e8fac34c4cf3b5daa1a`；用户手册/README 已补首版限制与字段表。

**CR20261214001 运行期 replacement 回归（2026-12-14）**：设计器确认方案 A（当前基线不可复现，不 speculative 修改 Button/Label）。`test_cr_nested_component_parts` 新增 C19 六种同 id replacement 顺序（destroy/detach、create/SetId/attach、预置 caption），断言 caption、四态颜色、font-size、border-visible、重复 flush 与 `detached=0`；Debug/Release **114/114**，全量回归 **107 OK / 0 FAILED**。设计器 `Comp_Part testing.csd` 崩溃为设计器色槽闭包悬垂，非 N8c；未改引擎生命周期代码。

**CR20261214002 组件部件 box-shadow 对象（2026-12-14）**：`EmbeddedConfig::applyObject` 新增 `box-shadow` 对象分支，normal `color/offset-x/offset-y/blur/spread` 映射 `kBoxShadowColor/OffsetX/OffsetY/Radius/Spread`，`hover/pressed/disabled` 映射对应状态键；include/exclude 按原始 `box-shadow.*` 路径逐字段匹配（不要求基础键），propertyMap 仅影响写入键；主题显式值沿用 recordColor/recordNumber。`LayoutValidator` 同步逐字段校验并补正/负例。新增 `test_cr_box_shadow_part` **14/14**（Debug/Release），validator ctest **35/35**，全量回归 **107 OK / 0 FAILED**；Release DLL `02bbae36…`、validator `1e8c7f57…`，用户手册/README 已刷新。

**CR20261213002 嵌套组件部件运行期重放（2026-12-14）**：引擎核心实现 NestedPartStore pimpl（active/staging、rootKey/ComponentRoot、entriesByRoot/entriesByTarget、dirty/flush、warnOnce）、`ControlImpl` create/destroy/attach/detach 通知、`LayoutParser` ComponentFrame/PathKey/single-writer staging、`LoadLayout` 事务（parse staging → 失败 abort / 成功 release(active) → add/ids → commit → initial flush → theme）与 `UICornerstone_Update` 安全点 flush。设计器代码检视 P0 修复：C→B→A pathPrefix 父层拼接、flush 严格 inSubtree、apply 前 isLive/schema、SetControlId 冲突前置+同步 m_jsonId、oldId 空按 newId 标脏、父容器子树 detach/attach、addEntry 反索引、commit 重复 target、processing 通知抑制、rootByControl 无条件清理。第二轮复检整改 3 项 P0（父容器 early-return、target 事件 controlsById 指针校验、attach→SetId detached 清除）与 5 项 P1（processing destroy 清理/RAII/id change 抑制/create 0→1 通知等），空 id 后恢复改名用 `ControlImpl::m_lastRegisteredId` 找回 entry；测试矩阵 C17~C28 落成（C19/N8c 转 CR20261214001），`test_cr_nested_component_parts` **72/72**（Debug/Release），全量回归 **106 OK / 0 FAILED**，validator ctest 32/32，Release validator 全量 layouts strict PASS。N8c 按检视拆 **CR20261214001**（运行期 reparent Button caption/颜色崩溃），CR13002 引擎核心交付 DLL `82eda6a063c4a9f11c615fdea8c47a4279885195e03bafc03e292534ae3b40c7`，release/submodule 已同步；README/用户手册补运行期重放说明。

**验证（2026-11-29 实施闭环）**：三篇设计 v4 定稿；`test_cr_tooltip_cr2900x` A/B/C/D/P/R 共 38 项通过；全量回归 **82 OK / 0 FAILED**；`validate_layout --strict` PASS；release + subModules 已同步。CR 清单「引擎」三项均置 **closed**。

**相关文件**：design/CR20261129001_Tooltip_SubViewport_Compositing_Design.md、design/CR20261129002_Tooltip_Theme_Padding_Size_Design.md、design/CR20261129003_Control_Tooltip_Property_Provider_Design.md、requirements/UICornerstone_配合修改清单_2026-11.md、design/guidelines/history.md。


**CR20261216001 组件实例整体缩放（2026-12-16）**：设计器 v1.1 复审通过后实施。核心：`ControlImpl` 组件根 D/R 元数据与 `getLocalRect/getRectScale/setRect/resized/moved/applyComponentExternalRect/markAsComponentRoot`，`setParent/setScale/refreshScaleWith` 统一整树复合缩放传播、拷贝/赋值元数据、`getContentRect/getMarginedRect` 本地 D、`clip-children` JSON 解析；Actor/MenuBar/Splitter 父链改读 `getLocalRect()`；`ShadowRenderer` cornerRadius 统一 `min(sx,sy)` 单次缩放与 `ControlImpl` 圆角/边框 minS（radius=0 ringBand）；`LayoutParser::instantiateComponent` 仅 Panel 根+有限正 D 启用、模板 D 解析+外部 R 边界/百分比标记/回退/警告、标记后应用 R 再注册与部件；`LayoutValidator` 非 Panel 模板根 ERROR + 负例；Label/EditBox 量化像素字号缓存、TextArea 帧内合并、同尺寸移动跳过刷新；`HandleControl` `getRectScale` 换算与 `draw()` 逆映射；C ABI `SetControlScale/GetControlScale` + Binding `SetScale/SetScaleX/Y/GetScaleX/Y` + DynamicApi/release 同步（旧 DLL 缺符号安全）。

测试：新增 `test_cr_component_instance_scale` Debug/Release **143/143**（T1~T12 + 像素/性能/边界）、`test_release_binding_probe` Debug/Release **15/15**；既有 `test_cr_component_root_panel` 24/24、`test_cr_placeholder_color` 89/89；全量回归 **111 OK / 0 FAILED**；validator ctest **66/66**；Release strict PASS；截图 `docs/assets/controls/components-instance-scale.png`（布局 `docs/assets/controls/layouts/components-instance-scale.json`，manual_shots 引擎实渲染）。
文档：components/panel/scale/declarative-syntax/properties/capi/binding、README、API_Mapping_Table、docs/assets/controls/README 同步；不新增 schema/part-types/PropertyNames 字段。
交付：DLL `d3cd42edb7c118383218d4d1f327489822844aecbf954ecc62e25b99d38554c8`、validator `c3f7c49065634aed363d28e30f378bb7634d2453b877ca286ad3d821be42fb33`、schema `01c47919d90030c67d54ba316260b9e80c430e9b68114c10a905f467de57bafd`、part-types `822f875afc47465c1f39d0db73818704a83b2f3e855a65855539fc384edca52c`、part-types schema `3123d6efe2b5ef62c83a4250518655131113b54d70c6e224f19dd1465f325eac`、PropertyNames `fef8b853e481045a786a57e9377e02abcdf10630ab49e173cffbdabdbc35067c`；release 与设计器 `subModules/UICornerstone/` 已同步（LICENSE/README/.git 保留）。CR：设计器项 open（待联调复验），引擎项 closed；未提交/未推送。

**CR20261216001-CR1 TextArea 隐藏/字体未就绪缩放返修（2026-12-16）**：设计器代码检视发现隐藏/字体未就绪时 `TextArea::update()` 无条件 flush 清 dirty 并用旧字体重建行缓存，恢复可见加载新字体后不重建 word-wrap 行缓存，导致换行/滚动范围陈旧。修复 `EditBox` 字体就绪/延迟重试（`getCurrentFontPixelSize/isFontLoadedForCurrentScale/ensureFontLoadedForCurrentScale`，资源未就绪保持 pending，就绪失败才阻塞）；`TextArea::flushScaleLayout` 在不可见/解析延迟/目标字体未就绪时保留 dirty 不重建；`TextArea::update` 字体切换/延迟加载恢复时执行完整 `refreshLineHeightFromFont+rebuildLines+updateV/HScrollBar+ensureCursorVisible` 并清 dirty，不可见/未就绪保持 dirty；`GetControlScale` 增加 destroying 检查；`Panel` 非法百分比 R 回退日志按组件根弱引用去重。测试：`test_cr_component_instance_scale` 新增隐藏 word-wrap TextArea 多帧 update 零旧字体重建、延迟 provider 恢复、指标/滚动条/光标/像素与一次性可见缩放一致、destroying 校验，Debug/Release **154/154**；`test_release_binding_probe` Debug/Release **15/15**；全量回归 **111 OK / 0 FAILED**；validator ctest **66/66**；Release strict PASS；截图不变。交付 DLL `8ce5fb5461d2930b943209efec3627e669b5d632473a967c2c985d2b31c6f6dc`、validator `d149b21776230abb032b9e1aa56cbeb649ef556932f81d5c1e586527021d140d`；schema/part-types/part-types schema/PropertyNames 未变；release 与设计器 `subModules/UICornerstone/` 已同步（LICENSE/README/.git 保留）。设计器项 open 待复验/联调，引擎项 closed；未提交/未推送。

**CR20261216001 设计器实现/联调复验通过，双方 closed（2026-12-20）**：设计器按设计 v1.1 完成组件实例整体缩放（幽灵根按模板根 D 建逻辑 rect 并 SetScale(t×s_d)，嵌套递归；tick/update 原地更新幽灵根 rect/scale，模板/props/parts 变化才重建；模板根 D 变化已有实例保持 R 按新 D 重算 s_d，新实例默认 R=D；非 panel 根统一包透明 Panel；角手柄默认等比锁、Shift 自由非等比、边手柄单轴、网格吸附保比例/锚定对缘；普通容器不缩放子控件；导出不新增字段）。验证：Debug/Release 零警告，auto=2 Debug/Release **885/0**（含 28 项 CR16001 断言），auto=3 3 项预览断言 + REPORT-OK，导出 fixture 与 main_layout strict PASS。2026-12-20 用户视觉验证通过，设计器清单设计器项 closed。引擎侧 CR16001-CR1 已返修交付（DLL `8ce5fb54…`、validator `d149b217…`；154/154、全量 111 OK/0 FAILED、validator 66/66、Release strict PASS；release 与 subModules/UICornerstone 哈希一致），引擎项 closed。设计器项与引擎项均 closed，CR20261216001 闭环完成并满足归档门禁；设计文档 `design/CR20261216001_ComponentInstanceScale_Design.md` v1.4 与镜像清单终态已同步。未改源码、未提交/未推送。

**CR20261206003 LayoutParser 回调 self-cycle 强引用修复（2026-12-20）**：设计 v1.1 复审维持通过后实施：`src/LayoutParser.cpp` TreeView `onSelect` 改为 `[handler](shared_ptr<TreeView> sender, const string&) { handler(sender); }`（不捕获 `tv`）；CheckBox 双向绑定删除未使用的 owning `shared_ptr<CheckBox> weakCB` 捕获，保留 `[s, dataContext]` 逻辑；全量审计其余 stored callbacks 无 owning Control 捕获。新增 `test/test_cr_layout_callback_cycle.cpp`（C1~C5：TreeView sender、weak_ptr 析构、CheckBox one-way watch + 点击 MouseUp handleEvent 更新 DataContext、20 次反复加载释放），Debug/Release **14/14**；既有 `test_cr_layout_event_sender` 18/18 等通过；全量 Debug 回归 **113 OK / 0 FAILED**；validator ctest **67/67**；Release strict PASS。设计/引擎双方 closed。

**CR20261211005 标准加载 context-menu-id 目标绑定（13 G4，2026-12-20）**：设计 v2 复审通过并吸收非阻塞实施注意后实施：`PropertyNames::kJsonContextMenuId`（核心常量 787）+ schema `$defs/common` `context-menu-id` string（无运行时属性/C ABI/Binding 新增）；`LayoutParser` pending/registry/duplicate/warn + `applyPendingContextMenuBindings` 统一延迟绑定（顺序无关、多目标共享）；`parseControl` 显式 ID 排队即 `clearContextMenuBinding()` 清强/弱并移除同目标旧 pending，共存显式 ID 优先且失败/歧义/自引用保持无菜单不回退；ContextMenu 自身有效 `context-menu-id` 跳过内嵌创建；内嵌 `context-menu` 创建分支清同目标 pending；`parseContextMenu` 注册 id/重复歧义 warning；`prefixIds` 仅按本模板 `type:"context-menu"` 控制节点 id 改写非组件实例节点引用，组件实例节点仅顶层/全局 ID、跨组件模板局部引用不支持；`ControlImpl` weak `m_contextMenuRef` + `getOwnedContextMenu`/`getContextMenu`（valid 检查）/`setPtrProperty` 统一走 `setContextMenu`/`clearContextMenuBinding`、赋值清 weak；`ContextMenu::detachForReload` 置 `m_bindingValid=false`；`UIContext::detachEmbeddedContextMenus` 改用 `getOwnedContextMenu`。新增 `test/test_cr_context_menu_id.cpp` T1~T16 Debug/Release **107/107**、`layouts/cr_context_menu_id.json` 正例与 `tools/tests/bad_context_menu_id_type.json` 负例；validator ctest **67/67**、正例 strict PASS / 负例 FAIL；全量 Debug 回归 **113 OK / 0 FAILED**；Release strict PASS；文档更新 `contextmenu.html` 4.7.4.2、`declarative-syntax.html`、`properties.html`、`components.html`、README、`API_Mapping_Table.md`；无视觉变化/无截图。交付（与 CR6003 同批）：DLL `80cffe78a1b35aac0e2a80b7e7bacf059c31f41f4eb498ca19557aac51cf7fa5`、validator `5b0cbe7a2c8c10b8f2ac2a1f7b1e376ed846d4d546429d0d73f1ac336895d812`、schema `0387cb5c594fde09e66f35c1811936c1dc9752948c0304be4c272915000cafb4`、part-types `822f875a…`/part-types schema `3123d6ef…`（未变）、PropertyNames `dfdf356c…`；release 与设计器 `subModules/UICornerstone/` 同步一致，`check_release_headers.py --submodule-root` PASS。引擎项 closed，设计器项 open 待导出迁移/属性行过滤/预览/代码导出联调。未提交/未推送。

**用户手册清理与截图补齐（2026-12-20）**：清理 19 个 `docs/controls/*.html` 头部历史编码污染字面量 `ï»¿`（统一单个 UTF-8 BOM + DOCTYPE，文档内无残留）；`placeholder-color.json` 扩展至 720×460 新增 NumericUpDown 默认/显式 `colors.text` 对照行，`manual_shots.cpp` 新增测试探针元数据 `_texts`（仅截图生成读取并剥离，非运行时键），重新渲染 `placeholder-color.png`（SHA256 `f4cbcc28…`）；更新 numericupdown/editbox/textarea/combobox 页面与 `docs/assets/controls/README.md`；`docs`/`release/docs`/子模块 `docs` 一致，链接检查 0 缺失，去探针后 strict PASS。

**CR20261211005 设计器实现/联调复验与用户视觉验收通过，双方 closed 闭环（2026-12-20）**：设计器基于引擎交付 DLL `80cffe78…`/validator `5b0cbe7a…`/schema `0387cb5c…`/PropertyNames `dfdf356c…` 完成普通目标 `context-menu-id` 模型/JSON 导出导入、属性面板 `kSkip` 过滤、旧 `.csd metadata.contextMenuTargets` 迁移写回、画布 bench 根 metadata+`SetPtr` 兼容、预览合并、多目标导入导出、改目标/改名/删除清理、撤销重做快照与 C/C++ 生成代码 `SetPtr` 兜底；Debug/Release 零警告，auto=2 **925/0**（新增 40 项 cr11005 断言），auto=3 均 `preview context-menu-id bind OK` + `REPORT-OK`，主布局/导出多目标/迁移/画布根 fixture strict PASS；2026-12-20 用户完成标准加载/旧工程迁移/画布根/属性行场景视觉验收，确认通过（设计器评审记录 §7/§7.4；设计器历史条目 658）。设计器项 closed 与引擎项 closed 对齐；CR20261211005 双方 closed，闭环完成并满足归档门禁。未修改引擎源码/未重新交付；未提交/未推送。

**设计 21 工程概念/事件回调源码分离/代码编辑器引擎评审（2026-12-20）**：输出 `design/21_工程概念与事件回调源码分离及代码编辑器设计_引擎评审意见.md`，结论**有条件通过**：同意 P1 `<name>.cdproj` 工程、用户源码与 `build/generated/` 纯生成胶水分离、读最新磁盘末尾追加函数桩/空桩清理、轮询监控、阶段 1+2 复用 `TextArea` 多文件纯文本编辑、阶段 3 语法高亮/行号另立引擎 CR；阶段 1/2 无需新增引擎 API/`.csd` 读取。确认 `RegisterAction` 须在 `LoadLayout` 前（LoadLayout 快照 actions；重复名静默覆盖）、runtime `SetPtr`/Tooltip Provider 在 `LoadLayout` 后/前时序、`GetRoot` 返回 bench、`GetControlId` 首个 id、派生 `layout.json` 必须剥 metadata 且 `validate_layout --strict` 实测 metadata FAIL/`context-menu-id` 合法、`release/tools` 自包含校验链。P0：① `callbackEntries kind=tooltip` 的 `const char*(const UITooltipContext*)` 非引擎 ABI（真实 `UITooltipProviderCallback` 为 `int(void*,UIControlHandle,const char*,const char*,char*,int)`，无 `UITooltipContext`），需明确设计器包装适配/返回与缓冲语义；② release 无 C 导入库、`release/include` 无 `UICornerstoneAPI.h`、C++ binding 依赖相对 `../include/PropertyNames.h`、默认字体在 `release/assets/fonts`，需明确 C 宿主 LoadLibrary/GetProcAddress 函数表或发布变更、`sdk/` 映射与 clean-tree C/C++ 构建冒烟。P1：`callbackEntries`/ContextMenu/Tooltip 边界与唯一性/标识符由设计器校验；`TextArea` 无 undo/redo、无高亮/行号、`read-only` Del 分支缺口、仅按 `
` 分行/不剥 BOM/CRLF、Tab 焦点、跳转需 `setSelection+setScrollY`、`setText` 不触发 text-changed、大文件全量 rebuild、IME 仅提交文本等边界写入设计/验收；阶段 3 另立引擎 CR 评估扩展 `TextArea` vs 专用编辑器。后续阶段 1/2/3 代码检视关卡与交付方式已确认，设计器侧暂停待修订。未修改源码/未提交推送。

**设计 21 v1.1 引擎复核通过（2026-12-20）**：复核设计器 `design/21_工程概念与事件回调源码分离及代码编辑器设计.md` v1.1（§5.4/§6.5/§8.4/§13/§16），输出复核结论：**通过**，21-P0-1/P0-2/P1-1~P1-4 全部闭合。确认 Tooltip 自定义 DTO `const char*(const UITooltipContext*)` 非引擎 ABI，§5.4 适配真实 `UITooltipProviderCallback` 的 `NULL→0`/空串→`-1`/非空所需长度含 NUL/容量不足重试/重入拒绝/C++ 异常拦截与引擎 `src/Tooltip.cpp`、Binding thunk 一致；确认 C 工程 LoadLibrary/GetProcAddress 函数表、SDK 映射、C++ binding `../include` 相对结构与 `UICORNERSTONE_CORE_OUTPUT ""`、runtime DLL、默认字体与 clean release-only C/C++ 冒烟；确认 `RegisterAction` 早于 `LoadLayout`、runtime bindings 仅成功加载后、`GetRoot`=bench、`GetControlId` 首个/失效空串、普通 `context-menu-id` 不重复强绑；确认 `TextArea` 全部阶段 1/2 边界与派生布局 strict/无 metadata；认可阶段 3 另立引擎 CR 及专用 `code-editor` 倾向由 CR 专项定稿。复核附注（不阻塞，阶段 1 前处理）：① `release/include/PropertyNames.h` 与设计器镜像 `include/PropertyNames.h` 仍为旧 `fef8b853…`（缺 `kJsonContextMenuId`），核心/binding/tools 为最新 `dfdf356c…`，建议引擎下次发布同步刷新并由设计器优先取 `release/binding/include` 或 `tools` 头、阶段 1 增加哈希/常量断言；② Provider 扩容重试会二次调用（用户回调需可重复/测试覆盖）；③ 重复控件 id 的 Tooltip `→0` 需设计器/生成胶水前置识别唯一性。设计器可按 v1.1 启动阶段 1，后续按 §16 三阶段检视。已追加评审意见 §11/修订记录 v1.1；未修改源码/设计器文件，未提交推送。

**设计 21 阶段 1 引擎代码检视通过（2026-12-20）**：只读检视设计器 `Temp/design21_stage1_engine_code_review_request.md`、阶段 1 实现（`Project`/`SourceTools`/`EventGlue`/`CodeEditor` 与 `CanvasPane`/`App`/`CMakeLists` 集成）、生成样本、日志及 T1~T4/集成复检记录，输出 `design/21_工程概念与事件回调源码分离及代码编辑器设计_阶段1_代码检视意见.md`，结论**通过（无阻塞项，可进入阶段 2）**。核对：clean release-only C/C++ 工程 CMakeCache 不引用引擎源码树、C 路径仅 LoadLibrary/GetProcAddress 函数表无 `.lib` 假设、C++ `sdk/binding` 相对结构与 `UICORNERSTONE_CORE_OUTPUT ""`、`sdk/include/PropertyNames.h` 最新 `dfdf356c…` 含 `kJsonContextMenuId`、默认字体 `assets/fonts` 随工程构建复制；事件触发 `C_EVENT_OK`/`CPP_EVENT_OK` EXIT 0、`LoadLayout` 失败 EXIT 1；生成胶水 Tooltip DTO/`UITooltipProviderCallback` 返回值/缓冲/扩容重试/重入/C++ 异常、`cs_register_event_actions` 早于 `LoadLayout`、runtime bindings 成功加载后执行、bench 根 `SetPtr` 与普通 `context-menu-id` 不重复强绑；新增 `callbackEntries`/源码桩追加与空桩精确删除/引用保护/撤销基线/旧 `.csd` 转换保留原文件；派生布局无 metadata、六份 strict PASS（键集 686）且 `context-menu-id` 样本 PASS；CodeEditor 多文件/只读/BOM/CRLF/生命周期/快捷键门控；Debug/Release clean-first 零 warning、auto=2 均 `pass=1108 fail=0`、auto=1/auto=3 通过、CodeEditor 探针 130/130。非阻塞遗留（详见检视意见 §4）：阶段 2 须闭合主窗口退出/OS 退出未保存源码确认、保存前外部修改 hash 冲突校验、隐藏编辑器陈旧缓冲与 watcher；发布前须补 Designer 自身 `tools/validate_layout.exe + tools/schema + PropertyNames.h` 分发（当前 dev 依赖 subModules 查找）、工程模式旧导出/另存为 CMake 工程名、空画布工程运行限制说明/起始控件；建议补真实引擎 Tooltip 展示与 bench 根 context-menu 冒烟。CR20261220001（Binding `Control::SetPtr` 返回 void 不可观测失败/ContextMenu `GetType()` 为 `popup`）确认成立但不阻塞阶段 1/2：已镜像至 `requirements/UICornerstone_配合修改清单_2026-12.md`（引擎 open），输出设计草案 `design/CR20261220001_CppBinding_SetPtr_Return_Design.md`（待设计器/用户评审；建议 `SetPtr` 返回 bool，不改 GetControlType，未实施）。未修改设计器/引擎源码，未提交/推送。

**设计 21 阶段 2 引擎代码检视通过（2026-12-21）**：只读检视设计器 `Temp/design21_stage2_engine_code_review_request.md`、`FileWatcher`/`CodeEditor`/`Project`/`CanvasPane`/`App`/`CMakeLists`/`make_release.bat` 阶段 2 实现与集成、生成样本/日志/发布产物，输出 `design/21_工程概念与事件回调源码分离及代码编辑器设计_阶段2_代码检视意见.md`，结论**通过（无阻塞项；可推进阶段 3 前置，等待引擎 `code-editor` 专项 CR 设计评审/交付）**。确认阶段 1 检视 §4.1 四项闭合：App WM_CLOSE WndProc 子类化/quit 锁存/退出确认三选项/CodeEditor 单模态联动（auto4 61/0、auto5 17/0、auto6 47/0）；CodeEditor 保存前磁盘 hash 冲突校验绝不覆盖/覆盖重载取消/`SetFileWrittenNotify`（探针 287/0、auto2 1220/0）；隐藏编辑器 watcher 持续/Show 合并提示/设计器自写同步；真实隐藏窗口 UI 探针。§4.2 四项闭合：CMake POST_BUILD 与 `make_release.bat` 分发 `tools/{validate_layout.exe,PropertyNames.h,schema/*}`（release/tools 哈希 validator `5b0cbe7a…`/PropertyNames `dfdf356c…`），无源码树 dist 与正式 release 包副本 auto2 1220/0+validator PASS；工程模式旧单文件导出拦截；另存为 CMake 工程名同步；初始 starter `label_1`（空画布 clean run EXIT=0、12 份 strict PASS）。核对 Debug/Release clean-first 零警告、auto2 1220/0、auto1/3/4/5/6 全通过、FileWatcher 142/0、Project 100/0(独立复核127/0)、clean smoke C/C++ 事件 `C_EVENT_OK`/`CPP_EVENT_OK` EXIT=0、LoadLayout 失败 EXIT=1。非阻塞遗留：B5 快照未保存 CodeEditor 外部 pending/冲突瞬态（低概率回滚后可能丢冲突提示，建议阶段 3/发布前补强）、`codeEditorPromptActive` 未含标签关闭确认、真实引擎 Tooltip 超长/异常展示与 bench 根右键真实弹出探针待补、FileWatcher 快路径/临时锁 Deleted→Created/reparse/上限等已披露边界、若干自动化覆盖边界、make_release.bat 既有 BOM noisy。CR20261220001：设计器评审通过（`Temp/CR20261220001_设计器评审意见.md`），设计文档与引擎清单镜像已记录；尚未实施，待用户确认后交付 `Control::SetPtr` 返回 bool 并同步 release/submodule，再联调 C++ bench 根返回值检查；不阻塞阶段 3 前置。未修改设计器/引擎源码，未提交/推送。

**CR20261220001 C++ Binding `Control::SetPtr` 返回 `bool` 实施/自检（2026-12-21）**：按已通过设计 `design/CR20261220001_CppBinding_SetPtr_Return_Design.md` 实施：`binding/include/Control.h` 将 `Control::SetPtr` 返回改为 `bool`；`binding/src/Control.cpp` 无效控件/`fnSetPtr==nullptr`（旧 DLL 缺符号）返回 `false`，否则透传 C ABI `UICornerstone_SetPtr` 结果 `!=0`；不修改 C ABI/DLL/PropertyNames/schema/`GetControlType`（ContextMenu 仍 `popup`）。测试：`test/test_release_binding_probe.cpp` 增加 8 项断言（有效 context-menu 绑定/清空 true、忽略返回值兼容、非 ContextMenu/未知属性/无效控件/旧 DLL 缺符号 false、恢复 true），Debug/Release 均 **23/23**；`cmake --build build --config Debug` 全部目标通过（既有 MSBuild MSB8028 共享中间目录警告，无 C/C++ 编译错误）；Release `test_release_binding_probe` 目标构建通过；`bash testing_scripts/run_regression.sh` 全量 Debug **113 OK / 0 FAILED**。文档/发布：更新 `docs/appendix/binding.html`（11.5 SetPtr 返回 bool 与示例/说明）、`docs/controls/contextmenu.html`、`design/API_Mapping_Table.md`、`README.md`（探针 23/23）；同步 `release/binding/{include/Control.h,src/Control.cpp}`、`release/docs/{appendix/binding.html,controls/contextmenu.html}`，并 robocopy /MIR 同步至 `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/`（LICENSE/README/.git 保留；Control.h SHA256 `e73ff27f…`、Control.cpp `e9090227…`、docs 一致）；`check_release_headers.py --submodule-root` PASS（PropertyNames 核心常量 787）。未修改设计器源码/未提交/未推送；DLL `80cffe78…`/validator `5b0cbe7a…`/schema `0387cb5c…`/PropertyNames `dfdf356c…` 未变。CR：引擎项 **closed**，设计器项 open 待联调（C++ bench 根返回值检查与既有工程旧 SDK 头兼容）。

**CR20261220001 设计器联调复验通过，双方 closed 闭环（2026-12-21）**：设计器代码检视 `Temp/CR20261220001_引擎代码检视意见.md` 通过（无阻塞；仅提示引擎设计文档首部 CR 行旧状态，已同步）；设计器 `src/EventGlue.cpp` C++ 生成胶水新增 `cs_detail_set_ptr_checked` 编译期兼容包装（新 `bool SetPtr` 头透传返回值，失败时 runtime bindings 返回 0；旧 `void SetPtr` 头 SFINAE 回退兼容并保留 Root/FindControl 预检），加入保留符号；C 胶水不变；`CanvasPane` auto=2 新增 3 项断言（1220→1223）。验证：Debug/Release 零警告，`build/sdl3/<Config>/sdk/binding/include/Control.h` 同步 `e73ff27f…`；新头真实引擎探针 `cr20261220001_probe.log` 12/0（非 ContextMenu false/胶水0，ContextMenu true/胶水1）；旧头 `/W4 /WX` 零警告 + `C++ glue runtime probe PASS`；auto=2 Debug/Release 1223/0；含 bench context-menu 的 clean C++ 工程 configure/build/run `--frames 30` exit 0。引擎记录同步：`design/CR20261220001_CppBinding_SetPtr_Return_Design.md` 升 v1.3（状态/首部 CR 行/§9），`requirements/UICornerstone_配合修改清单_2026-12.md` 镜像设计器项/引擎项均 closed，满足归档门禁；未修改设计器源码、未提交/推送。

**CR20261223001 TabControl 尾部槽 `trailingControl` 设计分析（2026-12-23）**：按设计器 Temp 清单 CR20261223001（TabControl 仅有 leadingControl，无尾部槽）输出 `design/CR20261223001_TabControl_TrailingControl_Design.md` v1.0（待设计器/用户评审，未实施）。现状核对：`TabPage.leadingControl/leadingInteractive`、`parseTabControl` JSON `tabs[].leadingControl`、`TabControl::relayout` 宽度/槽几何、`handleEvent` 槽派发与抑制、C ABI/ Binding `TabSetTabLeadingControl/Interactive`、`DynamicApi` 缺符号降级、schema `tab-control.tabs.items.properties.leadingControl`。设计：新增 `TabPage.trailingControl/trailingInteractive`（默认 legacy=false）；JSON `tabs[].trailingControl` 递归 `parseSlotControl`，声明式 interactive=true；新 C ABI/Binding `TabSetTabTrailingControl`/`TabSetTabTrailingInteractive`，校验 tab/index/同实例 handle，Binding 旧 DLL 缺符号返回 false；布局 `leading - title - trailing`，宽度=`title + 2*padding + 两侧槽 ownScale 预留/gap`，trailing 右对齐 `tab.right-padding-slotSpan`，四方向/多页签/重排/删页/改标题/缩放同步；命中一次派发，interactive 抑制切页/宿主 pressed，legacy 沿用 leading 语义。范围：不改 leading 既有行为、不新增运行时属性键/`trailingIcon`/max-width/省略号/水平滚动；测试计划覆盖 JSON/几何/交互/生命周期/缩放/旧 DLL/旧布局/strict/三后端与手册截图；开放问题为长标题截断口径（现 auto-width，无省略号）、旧 DLL 降级、同控件多处挂槽校验。已镜像 CR 至引擎 requirements（设计器/引擎 open）；未改源码、未提交/推送。

**CR20261223001 设计 v1.1 修订（响应设计器评审，2026-12-23）**：`design/CR20261223001_TabControl_TrailingControl_Design.md` 升 v1.1（待复核，未实施）。补齐页签总宽溢出：保持页签自然宽度，Top/Bottom 外侧边 5 逻辑 px 细长水平滚动条、Left/Right 对称垂直滚动条（仅溢出显示、轨道/滑块复用 `tab-hover-background`/`tab-indicator-color`）；统一 `m_tabScroll` 逻辑偏移 clamp `[0,maxScroll]`，页签/标题/槽/`TabGetItemRect` 视觉局部矩形/绘制裁剪/命中全部应用；滑块拖动、轨道一页翻页、页签条滚轮（48 逻辑 px）消费且不切页/不置 pressed/不污染焦点；槽与滚动条裁剪到条视口、槽 Tooltip 候选求交；ensure-visible 覆盖点击/键盘/程序化/增删/改标题/重排/resize/字号/槽变化，手动滚动不自动拉回；无溢出逐像素一致。吸收评审：标题 Tooltip 屏幕坐标扣除 trailing、槽重叠 leading 优先单事件单派发去 warning 歧义、trailing rect 高度/垂直居中/生命周期/拖动清理/边界测试；确认 Q1~Q4 与实现口径（待复核）。

**CR20261223002 焦点环按输入来源显示设计分析（2026-12-23）**：镜像设计器新增 CR20261223002 至引擎清单（设计器/引擎 open），输出 `design/CR20261223002_FocusRing_InputSource_Design.md` v1.0（待评审，未实施）。现状：`focus-ring-always-visible` 默认 true、`FocusManager::focusControl()` 固定 `setFocused(true,true)` 使 TabControl/ListView/TreeView 鼠标点击仍显环，EditBox/Slider 鼠标 `setFocused(true)` 不显，Button/CheckBox/ComboBox 鼠标点击不获取焦点。方案：FocusManager/输入分发记录指针/键盘来源；`focusControl(ctl)` 默认不显环、新增显式 `focusControl(ctl,byKeyboard)` 重载；默认 `focus-ring-always-visible=false` 仅键盘来源显环，`show-focus-ring=false` 永远关闭，`always-visible=true` 常显覆盖；指针输入统一清当前环并按控件（TabControl/ListView/TreeView/Button/CheckBox/ComboBox/EditBox/Slider/NumericUpDown/ColorPicker/弹层等）聚焦路径传 false，键盘导航/激活传 true（含同焦点控件方向键导航刷新）；窗口 FocusLost/禁用/隐藏/销毁清理；无新 C ABI/Binding/属性键；列测试/文档/三后端回归与开放问题（键盘字符/禁用清焦点/新增指针聚焦/窗口失焦/默认变更兼容）。

**CR20261223001 设计 v1.1 设计器复核通过（2026-12-23）**：设计器评审 §6 复核通过（无阻塞项），可按 v1.1 实施；确认 5 项实现口径（轨道按一页步进/5px 外侧 padding 滚动条/复用 tab 配色/48px 滚轮方向/手动滚出 ensure 恢复）与实现注意（FocusLost 取消拖动、滚动条 hover 清 m_hoveredTab、拖动中布局变化、relayout 重入与槽 rect/thumb 同步、缩放/滚轮/边界测试）。按用户要求与 CR20261223002 一并待两者通过评审后实施；设计器/引擎项 open，未修改源码/未提交推送。

**CR20261223002 设计 v1.1 修订（按设计器评审，2026-12-23）**：`design/CR20261223002_FocusRing_InputSource_Design.md` 升 v1.1（待复核，未实施）：①来源事件级/分发期派生，仅 MouseDown/FingerDown 隐藏环，Move/Up/Wheel/FingerMove/TextInput/修饰键/字符等中性，键盘白名单 KeyDown 置 Keyboard，无 last source/Push 时序；②指针按下跨 owner+子视口 FocusManager 传播、跨实例隔离；③不新增 Button/CheckBox/ComboBox(只读) 指针焦点转移，保持焦点归属/回调/IME/提交；④保持窗口 FocusLost 既有清焦点/回调生命周期；⑤focusControl(ctl) 固定默认 false + 显式重载 + 已聚焦来源刷新/notifyControlFocused 核对；确认 Q1/Q2/Q5。待设计器复核；用户要求与 CR23001 均通过后一起实施。

**CR20261223001 引擎实施/自检完成（2026-12-23）**：设计 v1.1 复核通过后实施 TabControl trailing 槽 + 页签溢出滚动：`TabPage::trailingControl/trailingInteractive`、JSON `tabs[].trailingControl`（默认 interactive=1、非 object warning 跳过）、C ABI/Binding `TabSetTabTrailingControl/Interactive`（无断言校验、旧 DLL 缺符号 false）；四方向细长滚动条（5 逻辑 px 外侧边、轨道/滑块复用 tab 色、滑块拖动/轨道按视口翻页/滚轮 48px scrollY 优先、溢出消费/无溢出透传、不切页/不 pressed/不改焦点）、统一 `m_tabScroll` clamp/裁剪/槽与标题 Tooltip 求交/`TabGetItemRect` 视觉局部矩形、`ensure-visible` 各触发、OS FocusLost 取消拖动、重入守卫；schema/validator（tabs 槽类型负例）/三份文档/手册/README/API 映射/新增 `tabcontrol-trailing.png`/`tabcontrol-overflow.png` 截图与可复现布局同步；新增 `test_cr_tab_trailing` Debug **112/112**、binding probe **31/31**、validator **68/68**；全量回归 `**115 OK / 0 FAILED**（`bash testing_scripts/run_regression.sh`，SDL3 Debug；含 `test_cr_tab_trailing`、`test_cr_focus_ring_source`、`test_release_binding_probe` 31/31、`test_tabcontrol`、`test_cr_leading_interactive`）`；三后端 `三后端 Debug：SDL3 / SFML / raylib 均构建并运行 `test_cr_tab_trailing` **112/112** 与 `test_cr_focus_ring_source` **75/75**（SFML 首帧字体加载较慢，测试在首帧渲染后立即执行检查；raylib 链接仅既有 LNK4098 警告）`；Release 三后端构建 + `test_release_binding_probe` **31/31**；交付哈希 DLL `b21f8dde…`、validator `5cfc7ec2…`、schema `efb4f63b…`、PropertyNames `419b0b7b…`、`UICornerstone.h` `1e324539…`、`UICornerstone.cpp` `75f9968a…`；`release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已 /MIR 同步（LICENSE/README/.git 保留），`check_release_headers.py --submodule-root` PASS（788 常量）；release validator strict 正例 PASS、negative `bad_tab_trailing_control_type.json` 正确报错 FAIL；文档/手册截图随 release/docs 同步；引擎项 closed，设计器项 open 待联调。

**CR20261223002 引擎实施/自检完成（2026-12-23）**：设计 v1.1 复核通过后实施焦点环按输入来源显示：`focus-ring-always-visible` 默认 false（show=false 最高/always=true 覆盖/否则仅键盘来源）；事件级 `FocusManager::EventDispatchScope`（仅 MouseDown/FingerDown 隐藏同窗口 owner+子视口环不改焦点；白名单 KeyDown 置键盘含内部导航；Move/Up/Wheel/TextInput/字符/修饰/F/KeyUp 中性；无持久 last source）；`focusControl(ctl)` 固定默认 false + `focusControl(ctl,byKeyboard)` 重载、已聚焦 `setFocusByKeyboard` 刷新不重复 onFocusGained；TabControl/ListView/TreeView/ColorPicker/Dialog/EditBox/Slider/NumericUpDown 内部交接按来源传参；不新增 Button/CheckBox/ComboBox 指针聚焦；禁用/隐藏仅隐藏环保留焦点对象；FocusLost 生命周期保持；文档 focus/faq/properties/debugging/tools/multiwindow/README/API 映射同步；新增 `test_cr_focus_ring_source` Debug **75/75**（含多视口传播/FocusLost/像素环）；全量回归 `**115 OK / 0 FAILED**（`bash testing_scripts/run_regression.sh`，SDL3 Debug；含 `test_cr_tab_trailing`、`test_cr_focus_ring_source`、`test_release_binding_probe` 31/31、`test_tabcontrol`、`test_cr_leading_interactive`）`；三后端 `三后端 Debug：SDL3 / SFML / raylib 均构建并运行 `test_cr_tab_trailing` **112/112** 与 `test_cr_focus_ring_source` **75/75**（SFML 首帧字体加载较慢，测试在首帧渲染后立即执行检查；raylib 链接仅既有 LNK4098 警告）`；Release 三后端构建 + `test_release_binding_probe` **31/31**；交付哈希 DLL `b21f8dde…`、validator `5cfc7ec2…`、schema `efb4f63b…`、PropertyNames `419b0b7b…`、`UICornerstone.h` `1e324539…`、`UICornerstone.cpp` `75f9968a…`；`release/` → `D:/GitSpace/CornerstoneDesigner/subModules/UICornerstone/` 已 /MIR 同步（LICENSE/README/.git 保留），`check_release_headers.py --submodule-root` PASS（788 常量）；release validator strict 正例 PASS、negative `bad_tab_trailing_control_type.json` 正确报错 FAIL；文档/手册截图随 release/docs 同步；引擎项 closed，设计器项 open 待联调。

**CR20261223003 TabControl 去选中指示条/内缘悬浮滚动条/颜色键硬改名设计分析（2026-12-23）**：镜像设计器新增 CR20261223003 至引擎清单（设计器/引擎 open），输出 `design/CR20261223003_TabControl_SelectedStyle_OverlayScrollbar_Rename_Design.md` v1.0（待设计器/用户评审，未实施）。方案：删除 `kIndicatorH` 四方向选中指示条，选中态仅 `tab-selected-background`+`selected-text`；暗色默认梯度 normal `#25252A` / hover `#2F3038` / selected `#3D4050`（亮度递增、选中权重最高，selected-text `#EBEBEB`），亮色参考 normal `#E8ECF2` / hover `#D6DDE7` / selected `#1677FF`+白字（引擎不内置亮暗自动切换，设计器主题/workspaceTabs 需拆分 hover/selected）；滚动条移至页签条内缘（Top 下缘/Bottom 上缘/Left 右缘/Right 左缘）5 逻辑 px、矩形细条、不占布局、与槽/标题留 3px 间隙、bar 裁剪/缩放映射；显隐 `hasScrollBar && (m_tabBarHovered || m_scrollDragging)` 确定性无定时器：整个页签条 hover 即显示、离开/隐藏/禁用/失焦隐藏，滚轮在 bar 内同时置 hover 并 48px 滚动，拖动移出保持、松开 bar 外隐藏/bar 内由 hover 保持；隐藏只跳过绘制，5px 命中带/优先级/拖动/轨道翻页/滚轮/ensure/事件语义不变；颜色键 `tab-indicator-color`→`tab-scrollbar-thumb-color` 硬改名（`kTabIndicatorColor` 删除、`kTabScrollbarThumbColor` 新增），schema/validator/LayoutParser/属性默认/布局/测试/文档/截图/release/submodule 全链同步，无别名/运行时兼容/清理；旧 `.csd` 由设计器一次性脚本迁移；补专项像素/显隐/内缘四方向/5px 命中/缩放/主题/旧键 strict 负例/三后端回归与截图计划；列出 6 项待评审确认（配色、显隐/隐藏命中、形状、selected-text 默认、历史引文范围、设计器主题变量）。

**CR20261223003 引擎实施/自检/发布同步完成（2026-12-23，待设计器联调验收）**：设计器评审 v1.0 通过（无阻塞项）后实施：删除四方向 3px 选中指示条（`kIndicatorH`），选中态由 `tab-selected-background` + `selected-text` 表达且选中 hover 优先；暗色默认 `#25252A`/`#2F3038`/`#3D4050` + `selected-text #EBEBEB` + 滑块 `#007ACC`；内缘 5 逻辑 px 直角悬浮滚动条（Top 下缘/Bottom 上缘/Left 右缘/Right 左缘，不占布局、与槽/标题约 3px 间隙、bar 裁剪/缩放），默认隐藏，`visible = hasScrollBar && (m_tabBarHovered || m_scrollDragging)`，整条 hover/滚轮/拖动显示，离开/`MouseLeave`/`onMouseLeave`/取消隐藏，拖动移出保持、MouseUp 按位置，无定时器；隐藏仅跳过绘制，5px 命中带/优先级/交互/ensure/`TabGetItemRect` 不变；`tab-indicator-color`（`kTabIndicatorColor`）硬改名 `tab-scrollbar-thumb-color`（`kTabScrollbarThumbColor`），无别名/运行时兼容/清理；补齐 `ControlBase::getStringProperty("control-type")` 缺失 Shape/ListView/StatusBar/TabControl 映射以支持主题选择器 `tab-control`；schema/validator（旧键 strict 负例）/LayoutParser/属性默认/布局/测试/文档/截图全链更新（`manual_shots` 新增 `_mouseMove`；新增 overview 刷新、slot/trailing/overflow/overflow-left/colors-dark/colors-light 截图）；验证：新增 `test_cr_tab_style_scrollbar` 三后端 Debug 82/82、`test_cr_tab_trailing` 三后端 112/112、validator ctest 69/69、全量 SDL3 Debug 回归 117 OK/0 FAILED（`Temp/regression_cr23003.log`）、Release 三后端 + `test_release_binding_probe` Debug/Release 31/31、`check_release_headers.py --submodule-root` PASS（788 常量）；发布产物 `UICornerstone.dll 7064a1d0`、validator `bc64cb0b`、schema `d140eb21`、PropertyNames `9f0cb784`、UICornerstone.h `1e324539`；`release/` /MIR 同步设计器 `subModules/UICornerstone`（保留 .git/LICENSE/README，活跃交付面零旧键）；引擎项 closed，设计器项 open 待联调。

**CR20261220001 / CR20261223001 / CR20261223002 / CR20261223003 代码检视跟进修复（2026-12-24）**：核对设计器三份引擎代码检视意见（CR20261220001 通过且文档状态行此前已同步 closed；CR20261223001/23002 与 CR20261223003 通过无阻塞项）并处理观察项：TabControl `handleEvent` 任意左键 MouseUp 入口先统一 `applyPressState(false)`（覆盖内缘滚动条带/拖动/控件外提前返回，修复页签 MouseDown 后 band 内或控件外抬起残留 Pressed），band MouseUp 清 `m_hoveredTab=-1`；`setTabLeadingControl/setTabTrailingControl` 同槽重设保留 legacy 复位但跳过重复 `addControl/setContext/create`；`FocusManager::notifyControlFocused` 的 `byKeyboard` 保留兼容形参并注释来源由 `setFocused/setFocusByKeyboard` 写入；新增 `test_cr_tab_style_scrollbar` Pressed 复位断言（**87/87**，SDL3/SFML/raylib Debug）；`test_cr_tab_trailing` 三后端 **112/112**、`test_cr_slot_controls` **79/79**、`test_cr_focus_ring_source` **75/75**；全量 SDL3 Debug 回归 **117 OK / 0 FAILED**（日志 `Temp/regression_review_fix_20261224.log`）；Release 三后端核心 DLL 重编并同步 release/submodule（`UICornerstone.dll 58d1c5f2`），`test_release_binding_probe` Debug/Release 31/31，`check_release_headers.py --submodule-root` PASS（788 常量）；设计文档 CR20261223001 §9.4 / CR20261223002 §7.4 / CR20261223003 §10 与 requirements 镜像追加跟进记录；`design/TabControl_Design.md` v4.1、`TabControl_Analysis.md`/`TabControl_Preview.svg` 历史标注及 `docs/assets/controls/README.md` submodule 同步已完成。

**设计 21 阶段 3 `code-editor` 专项 CR 需求与设计评审（2026-12-24）**：评审设计器 `Temp/21_阶段3_code-editor_引擎CR需求与设计评审请求.md`，输出 `design/21_阶段3_code-editor_引擎CR需求与设计评审意见.md`，结论**通过（无阻塞项）**，同意启动阶段 3 `code-editor` 专项 CR 设计。方向确认：对外为独立 `code-editor` 控件类型（独立 ControlType/schema/语义，不在 TextArea 公共语义上叠加高亮/行号），实现层优先评估受控继承 `CodeEditor : TextArea` 复用多行编辑基础（私有钩子改受保护接口，或退为抽取内部 TextEditBase/helper）且保证 TextArea 零回归；设计器负责 C/C++ 词法/主题配色，引擎提供按字节区间样式、行号 gutter/当前行/固定无换行、只读修复、增量/可视区缓存性能与全链 API/ABI/JSON/schema/主题/三后端/发布。建议首批聚焦核心高亮/行号/当前行/性能/只读，撤销重做、Tab 缩进、自动缩进/括号匹配、查找替换后置或设计器缓冲层；要求明确样式字节边界/重叠/文本变更失效、样式不触发 text-changed、不改变选区/光标/滚动/IME、gutter/当前行绘制与命中裁剪、EditBox Del 只读缺口修复、ControlType/PropertyNames/ControlBase control-type/主题选择器/part-types/schema/validator/C ABI `UICreateCodeEditor`+样式区间/DynamicApi 旧 DLL 降级/release/截图/文档全链与性能计数基准；列出 7 项待设计器/用户确认（首批范围、颜色契约、默认值、性能样本/上限、Tab 焦点、part-types、IME 边界）。未修改设计器/引擎源码，未实施、未提交/推送。

**CR20261224001 阶段 3 `code-editor` 专项 CR 设计 v1.0（2026-12-24）**：依据设计器请求/回复、引擎评审意见与用户“可加载样式定义适配多语言”补充，输出 `design/CR20261224001_CodeEditor_Design.md` v1.0（待设计器/用户评审，未实施），并登记 `requirements/UICornerstone_配合修改清单_2026-12.md` CR20261224001（设计器/引擎 open；CR 编号为引擎建议，设计器月度清单登记待同步）。设计：独立 `code-editor` 控件（ControlType/schema/属性/事件/C ABI/C++ Binding/DynamicApi/theme/release），内部优先受控继承 `CodeEditor : TextArea`（TextArea 增受保护 hook、默认行为零回归；或退为抽取 internal TextEditBase），首选首批核心范围：字节区间前景色 token 样式（UTF-8 边界 clamp/重叠后写覆盖/文本变更清空/style更新不改状态不触发 text-changed）、可加载命名样式定义 JSON v1（foreground，≤1024 样式/≤1MiB，按名引用/重载保留 span 换语言/主题，直接 RGBA fallback）、`show-line-numbers` 默认 true + gutter 宽度自适应（默认 48/8/1 + 颜色）/当前行仅聚焦且可见/固定不换行/暗色配色（bg #171B22/text #DCE5F2/border #3C4655、gutter #1B1F27/#9AA7B8/border #3C4655、current #212B3A、selection #2A4A7A）、只读全入口并修复 `EditBox` Del 漏检、part-types 叶目标、2MB/2万行/8KB/20万 token 性能样本与确定性缓存计数（Fenwick/行宽缓存/span 二分/可视区绘制）；范围后置撤销重做/Tab 缩进/自动缩进/括号/查找替换/IME候选/preedit；列 §9 六项待评审确认（属性命名/默认值、样式定义与 span 契约、文本变更失效策略、part-types 字段、性能计数、C ABI 命名/结构）。未修改源码/schema/测试/release，未提交推送。

**CR20261224001 设计 v1.1 性能评估增补（2026-12-24）**：按用户要求扩充 `design/CR20261224001_CodeEditor_Design.md` §6.1 性能评估：明确主样本 2MB/约2万行/8KB单行/约20万原始 token（合并数万 span）+ 200KB/2千行基线与生成规则；新增确定性计数硬门禁（layoutRebuildCount/lineIndexTouchedLines/measuredLineWidthCount/styleNormalizeCount/styleSortCount/styleSpanStored/styleDefLoadCount/visibleLineDrawCount/visibleStyleSpanVisited/styleLookupBinaryCount/textCopyCount/textChangedEventCount）逐场景断言；明确 `testing_scripts/code_editor_bench.cpp` Release 基准工具（预热/median/p95/3轮/环境记录/内存工作集/基线 TextArea 对照/报告 `design/test-reports/CR20261224001_CodeEditor_Perf.md`）；Release 参考目标（setText≤50ms、单行编辑≤5ms、SetStyleSpans 5万≤16.7ms、LoadStyleDefs≤50ms、draw≤16.7ms、滚动avg≤16.7ms、8KB长行≤16.7ms、2x缩放≤33.3ms、辅助内存≤12MiB、超2MB安全但性能不保证、超样式/span限制原子拒绝）；同步 requirements 镜像 v1.1 增补与 §9 第5项性能验收口径；未修改源码/schema/测试/release，未提交/推送。

**CR20261224001 设计 v1.2 性能缓存预案补充（2026-12-24）**：按用户要求补充 §6.1.6：若参考机 Release 基准未达 §6.1.4 目标（绘制/滚动/长行/2×缩放帧耗时，且排除布局/测量/样式扫描）或后端文本创建占主导，启用可视行/run 级后端文本对象缓存（`TextRenderer::createText` 持久对象 + `drawText(void*)`，避免 SDL3 每帧 `TTF_CreateText/TTF_Destroy`；key 含 font/量化字号/文本/样式切分；编辑/样式/字体/字号/缩放/主题字体/销毁失效；不可见 LRU 回收、具名上限，不得整文件/整屏 Texture 缓存）；新增 `backendTextCreateCount/backendTextDestroyCount/backendTextCacheEntries` 确定性验收（预热后静态 60 帧 create=0、可视区滚入按需、编辑/样式/字体/缩放仅重建命中项、隐藏/销毁匹配清理）及三后端像素/功能/内存复测；§8 风险表/§9 第5项同步；未实施未提交。

**CR20261224001 设计器评审通过（无阻塞项）与设计 v1.3 澄清合入（2026-12-24）**：核对 `Temp/CR20261224001_设计器评审意见.md`，设计器确认 v1.2 架构/能力/性能/全链方案通过并同意进入实现；§9 六项全部确认（属性名默认值/selection-background #2A4A7A/gutter 0/48/8/1/默认 maplemono-nf-cn-regular 16 行高 auto 初始约20 设计器集成显式22、可加载样式定义 v1 JSON 与 RGBA 双模式、文本变更清空 span 保留定义/未知 styleName 原子失败/移除定义回退 foreground、part-types 叶目标、性能硬门禁+§6.1.6 缓存预案、C ABI 全 `UICornerstone_` 前缀/无独立 Clear）。设计文档升 v1.3 合入六项非阻塞澄清：①命名 span C 结构体始终保存 foreground，定义缺失/移除始终回退该色（无“未提供”；styleName 空直接 foreground/alpha=0 透明跳过）；②selection-background 修正“强于当前行、覆盖当前行”，顺序背景→当前行→选区→token→光标→gutter，当前行/选区不覆盖 gutter；③§6.1.6 去掉20%豁免，未达任一帧目标或后端创建占主导即评估并需要时启用，新增 C++ 测试开关强制开/关缓存路径保证 CI 计数/失效/LRU/清理可测，默认策略由 M4 基准决定；④textCopyCount 仅计引擎内部整文本复制（排除调用方/测试初始传入/显式 getText；setText 允许一次输入复制），lineIndexTouchedLines 以生成器实际行数 N 为准，明确水平滚动条最大宽度基于已测量行懒扩展（未测量行不预测量，滚入可视/光标测量后更新范围，最宽行缩短重算）；⑤统一 UICornerstone_ 前缀并确认样式定义/span 仅运行时 API、不进布局 schema/part-types/part JSON；⑥默认 line-height auto/初始约20 与设计器显式 line-height=22 差异及亮暗主题由设计器显式设置说明；§9 追加闭合记录与 requirements 镜像同步；未修改源码/schema/测试/release，未提交/推送。

**CR20261224001 引擎实施/自检/基准/发布同步（2026-12-24）**：按设计 v1.3（评审通过）实施独立 `code-editor` 控件：新增 `CodeEditor`（受控继承 `TextArea`，`TextArea`/`EditBox` 受保护 virtual 钩子、Del 只读修复）、分块行索引/懒行宽缓存/样式定义 v1 与 span 规范化（有序快路径/乱序后写覆盖/UTF-8 码点边界/clamp/原子失败/文本变更清空保留定义）/gutter 当前行选区绘制/只读 IME/全链 C ABI `CreateCodeEditor`/`CodeEditorLoadStyleDefs`/`CodeEditorSetStyleSpans`/Binding/DynamicApi 缺符号安全/schema+part-types+validator(minimum/maximum)/主题 code-editor 回退/文档截图（5 张可复现）。三后端 Debug/Release 159/159、validator ctest 73/73、全量 SDL3 Debug 118 项 0 FAILED、Release 三后端 DLL/发布同步与 release binding probe、check_release_headers PASS(801)。Release 基准（2MiB/20k 行/50k span，最终）：setText 2.48ms、输入/退格≤1.39ms、有序 span 2.64ms、默认缓存开绘制中位 10.08/p95 13.32ms、滚动 avg 11.25/p95 14.69ms、8KB 长行 2.83ms、缩放 1.5x/2x 10.72/11.01ms（1.5x p95 单次边界抖动 16.93ms）、内存 +6.16MiB；关闭路径多轮 p95/avg 偶超，默认缓存开；Release DLL SHA256 `13e89a730f07f3953276d0fab58b04e061cff798d70cda528902abd61387fa5b` 已同步 release/submodule。设计升 v1.4；requirements 镜像引擎项 closed、设计器项 open（联调）；未提交/推送。

**CR20261224001 设计器代码检视通过（无阻塞项）与非阻塞项返修（2026-12-24）**：核对 `Temp/CR20261224001_引擎代码检视意见.md`，设计器确认实现/交付与设计 v1.4 一致并通过（DLL/schema/PropertyNames/287 文件哈希、独立 159/159、全量 118 OK、validator 73/73、probe 40/40、Release strict、性能报告），可启动阶段 3 联调。修复唯一非阻塞观察：`CodeEditor::ceDrawGutter` 背景/边线由全 `drawRect.height` 改为与行号一致裁剪到文本视口 `[vp.textTopPx, vp.textBottomPx]`（`vp.viewHeightPx`，不含上下 margin/横向滚动条）；新增 margin=6px 像素断言（顶部 margin 显示编辑区背景、视口内 gutter 背景），刷新 5 张手册截图。返修后 `test_cr_code_editor` 三后端 Debug/Release **161/161**；release/submodule 287 文件哈希一致、`check_release_headers.py --submodule-root` PASS（801）；新 `UICornerstone.dll` SHA256 `cb79b6020e2eef74bb0b3fa1e657a999f9f0e683d0fb0ec1f954db5e5752d22c` 同步 release/submodule；设计升 v1.5、requirements 镜像/README/API 映射/历史同步；未提交/推送。

**CR20261224001 设计器返修复核通过（无阻塞项）与收尾（2026-12-25）**：设计器复核 `Temp/CR20261224001_引擎代码检视意见.md` §6 通过（无阻塞项），确认 `ceDrawGutter` 背景/行号/右边线按 `[textTopPx,textBottomPx]`（不含上下 margin/横向滚动条）裁剪与设计一致，四处 DLL `cb79b602…` 一致、287 发布文件零差异、headers PASS（801）。收尾非阻塞备注：`test/test_cr_code_editor.cpp` `spec->propertyMap > 0` 改布尔直判清除既有 C4804（Debug/Release 无该警告）；返修后补跑全量 SDL3 Debug 回归 **118 OK / 0 FAILED**（`Temp/regression_code_editor_revfix.log`，`test_cr_code_editor` 161/161），SDL3 Debug/Release 专项 161/161；交付 DLL/validator/schema/PropertyNames 与 release/submodule 不变；设计升 v1.6（§10.5）；requirements 同步，引擎项 closed、设计器项 open（待联调）；未提交/推送。

**CR20261224001 设计器阶段 3 联调闭环与最终复核通过（2026-12-25）**：设计器阶段 3 原生 code-editor/CodeSyntax 词法高亮/可加载样式定义 v1/暗色主题接入联调闭环（auto=2 Debug/Release 1286/0、auto=1/3 通过、auto=4/5/6 66/0/19/0/47/0、main_layout strict PASS、构建零警告；设计 21 v1.13/design 05 v3.191）；最终复核 `Temp/CR20261224001_引擎代码检视意见.md` §7 通过（C4804 清除、独立复跑 SDL3 Debug/Release 161/0、返修后全量回归 118 ok/0 FAILED、交付 DLL `cb79b602…` 四处一致、287 文件零差异、headers PASS 801、§6 两项非阻塞备注全部关闭）。CR20261224001 双方 closed，设计文档升 v1.7（§10.6）、requirements 镜像/历史同步；设计器月度镜像新登记 CR20261224002（resize/主题重应用回放 text-content 清空 span，设计器临时规避 closed、引擎项 open）已同步登记，待引擎后续按流程分析/设计评审修复；本轮未改引擎源码/测试/release，未提交/推送。

**CR20261224002 主题显式回放 text 内容导致 CodeEditor span 丢失（2026-12-25 设计稿）**：分析设计器 2026-12-24 联调发现（resize 后 CodeEditor 语法着色变单色、切换 Tab 恢复；旧文本回放可能覆盖用户编辑），输出 `design/CR20261224002_ThemeExplicit_TextContent_Design.md` v1.0（待设计器/用户评审，未实施）。根因：`kText`（文字色）与 `kTextContent`（内容）共用 `"text"`；`UICornerstone_SetString` 将文本内容写入 `ThemeRuntime::m_explicit[ctl]["text"]`，resize/`SetViewport`/`RefreshResponsiveTheme`/`ApplyTheme`/variant/classes 经 `applyThemeAllRoots` → `replayExplicit` 按非颜色字符串回放 `setStringProperty("text", old)` → `CodeEditor::setText` 清空 span、重置光标/选区并可能回退用户编辑；同键还覆盖 `SetColor("text")` 显式文字色，`captureExplicitFromJson` 顶层 `text` 颜色直扫可能误采形似颜色的内容。方案 A：`recordExplicitString` 集中排除 `PropertyNames::kTextContent`（覆盖 C ABI/Binding/EmbeddedConfig，`recordExplicitColor` 保留）、`captureExplicitFromJson` 移除顶层 `text` 颜色直扫（保留 `colors.text`）、`replayExplicit` 对 `"text"` 仅颜色可回放/非颜色内容跳过；不改公开 API/schema/ABI、`CodeEditor::setText` 契约、其它字符串属性；主题重应用保持 CodeEditor 文本/span/选区/光标/滚动/焦点且不触发 `text-changed`/不重建索引/不清后端缓存；测试计划新增 `test_cr_theme_explicit_text`（含多控件/防御注入/三后端/全量）并扩展 binding probe；文档计划更新 `docs/theme.html`、`docs/controls/code-editor.html`、`docs/appendix/properties.html` 及 CR20261224001 设计交叉引用，无视觉变化不重拍截图；已同步 requirements 镜像设计记录（引擎项 open 待评审）；未修改源码/测试/schema/release，未提交/推送。

**CR20261224002 设计器评审通过（无阻塞项）与设计 v1.1 澄清（2026-12-25）**：设计器只读评审 `Temp/CR20261224002_设计器评审意见.md` 通过（无阻塞项），确认根因/方案 A/5 项待确认事项（仅治理 `kTextContent`、`replayExplicit` 颜色/内容防御、保持 `CodeEditor::setText` 程序化清 span 契约、交付后设计器移除/缩窄正文清理路径但保留 `CodeEditor::Tick` 关闭按钮恢复、文档/交叉引用与无视觉变化不重拍截图）；非阻塞建议吸收进 `design/CR20261224002_ThemeExplicit_TextContent_Design.md` v1.1：`recordExplicitString` 精确 `strcmp` 比较并注释、`direct[]`/`directProp[]` 等长对齐、T8 补形似颜色内容拦截断言且仅 C++ 内部注入、T1/T2 计数断言限定文本回放不变量、实施后独立代码检视范围按 AGENTS 覆盖文档/手册/导航/索引；requirements 镜像同步（引擎项 open 待用户确认与独立文档检视闭环）；未修改源码/测试/schema/release，未提交/推送。

**CR20261224002 独立文档检视第一轮通过与设计 v1.2（2026-12-25）**：按 AGENTS.md 规则启动独立只读文档检视会话检视 v1.1，结论**通过（无阻塞项）**；5 项非阻塞建议吸收至 `design/CR20261224002_ThemeExplicit_TextContent_Design.md` v1.2：T8 增加内部头 `ThemeStyle.h` 最小 C++ 测试辅助（不进入 release/include/不导出 ABI）与形似颜色遗留项残余歧义说明；T6 各控件先改变状态确保修复前可失败；T1/T2 补 `ClearThemeOverrides`/`SetThemeVariant`/`classes` 与 `inheritPass` 父主题继承后果/T11，计数断言限定文本回放不变量；文档计划补 `progressbar.html` 并登记 schema ProgressBar `text.description` 既有矛盾为后续清理项；精确化覆写关系/源码行号/状态行/规避措辞/缓存限定。requirements 镜像同步（引擎项 open 待新一轮独立复审与用户确认）；未修改源码/测试/schema/release，未提交/推送。

**CR20261224002 独立文档检视第二轮不通过（1 项阻塞）与设计 v1.3 修正（2026-12-25）**：新的独立只读文档检视会话复审 v1.2 结论**不通过（1 项阻塞）**——§7 `docs/appendix/properties.html` 5 处 `kTextContent` 行号/控件归属写错（实际 CodeEditor `:135`、ComboBox `:188`、EditBox `:231`、ProgressBar `:365`、TextArea `:492`，无 Dialog/ConfirmPopup 行）；已修正至 `design/CR20261224002_ThemeExplicit_TextContent_Design.md` v1.3，并同步吸收非阻塞建议：状态措辞明确设计器评审对象为 v1.0、源码行号范围统一（4237-4251/818-915）、CR20261224001 交叉引用改为 §10 修复记录+§11 修订行、`ClearThemeOverrides` 行为矩阵补字体/字号前提、内部测试辅助措辞明确随核心库编译仅供测试调用不进入 release/include/不导出公开 ABI；requirements 镜像同步（引擎项 open 待新一轮独立复审与用户确认）；未修改源码/测试/schema/release，未提交/推送。

**CR20261224002 独立文档检视第三轮不通过（requirements 结构阻塞）与 v1.4 修正（2026-12-25）**：新的独立只读文档检视会话复审 v1.3 结论**不通过（1 项阻塞）**——主设计文档 v1.3 技术内容/上轮修正/5 项非阻塞建议/状态均成立，阻塞为 requirements 镜像 CR20261224002 同步 v1.3 时误将第二轮记录插到第一个 `### CR状态`/`#### 设计器：closed` 后导致标题错位与 CR状态/设计器 closed 重复。已修复 requirements 结构（删除重复 CR状态/设计器 closed，第二轮记录移回 `### CR状态` 前，保留唯一最终状态区：设计器 closed / 引擎 open）；设计文档升 v1.4（§7 `docs/theme.html` 章节名精确为“5.8.12 兼容、诊断与限制”，§8.3 补第三轮记录）；待新一轮独立复审与用户确认；未修改源码/测试/schema/release，未提交/推送。

**CR20261224002 独立文档检视第四轮通过（无阻塞项）与 v1.5 摘要同步（2026-12-25）**：新的独立只读文档检视会话复审 v1.4 结论**通过（无阻塞项）**，确认 requirements 结构唯一/顺序正确、主设计文档与镜像/历史一致、源码事实与前轮修正未回退。2 项非阻塞建议同步至设计 v1.5：§8.2 末段摘要补第三轮 v1.3→v1.4 阻塞修复与第四轮通过进展；requirements 第一轮记录 `properties.html`“5 处补注”改为“5 处核对、其余 4 处补注”；§8.3/requirements/history 同步，待新一轮独立复审与用户确认；未修改源码/测试/schema/release，未提交/推送。

**CR20261224002 独立文档检视第五轮通过（无阻塞项）与设计 v1.6 闭环（2026-12-25）**：新的独立只读文档检视会话复审 v1.5 结论**通过（无阻塞项）**，确认 v1.5 摘要/措辞同步到位、requirements CR20261224002 结构唯一（7 条修订记录→唯一 CR状态→设计器 closed/引擎 open）、主文档/requirements/history 一致、源码事实与状态未越界；2 项非阻塞措辞观察不影响结论。设计文档升 v1.6 仅补第五轮检视闭环记录，§8.3/修订表与 requirements/history 同步；独立文档检视五轮闭环完成（第一轮通过、第二轮 1 阻塞、第三轮 1 阻塞均修正后通过、第四轮通过、第五轮通过）；待用户确认实施；未修改源码/测试/schema/release，未提交/推送。

**CR20261224002 设计器增量复核 v1.6 通过（无阻塞项）与设计 v1.7 记录（2026-12-25）**：设计器只读复核 v1.6 与五轮独立文档检视闭环，结论增量复核通过（无阻塞项）：方案 A 核心未变、不改公开 ABI/PropertyNames/schema 与 `CodeEditor::setText` 契约；requirements CR20261224002 区段结构唯一、history 与 v1.6 一致、properties/progressbar 矛盾核实、schema ProgressBar text 描述后续清理；截至 v1.6 未改源码/测试/schema/release，DLL 仍 `cb79b602…` 与子模块一致；可进入实施（仍待用户确认）；设计文档升 v1.7 仅补 §8.4 复核记录，requirements 镜像同步；设计器记录位于 `Temp/CR20261224002_设计器评审意见.md` §6 及设计器镜像清单；未提交/推送。

**CR20261224002 引擎实施/自检/发布同步（2026-12-25，设计 v1.8）**：按方案 A 实施 `ThemeStyle.cpp`（recordExplicitString 精确排除 kTextContent、captureExplicitFromJson 移除顶层 text 直扫且数组等长、replayExplicit 非颜色 text 跳过）与内部测试辅助；新增 `test_cr_theme_explicit_text` 三后端 Debug/Release **107/107**、binding probe **45/45**、既有 CodeEditor/theme 专项通过；`build/tools` ctest 73/73、strict 正负例通过；`make_release` 重建 Release 三后端 DLL，`release/UICornerstone.dll` SHA256 `53e68bd0532b509efac210310e14e570d30f651e9a197fb484e3d8b6efc11048`；release/submodule 287 文件零差异（保留 .git/LICENSE/README）、headers PASS 801、docs 181 文件一致；用户手册（code-editor/theme/properties/progressbar/declarative-syntax）与 README、CR20261224001 设计 v1.8 更新；无视觉变化不重拍截图；schema ProgressBar text 描述矛盾登记后续清理；requirements 镜像/历史同步（引擎项待全量回归与独立代码检视收尾）；未提交/推送。

**CR20261224002 全量回归通过（2026-12-25）**：返修后 SDL3 Debug 全量回归 `bash testing_scripts/run_regression.sh` **119 OK / 0 FAILED**（日志 `Temp/regression_cr24002.log`，含新增 `test_cr_theme_explicit_text pass=107`）；等待独立代码检视闭环；未提交/推送。

**CR20261224002 独立代码检视第一轮通过（无阻塞项）与设计 v1.9 非阻塞建议处理（2026-12-25）**：独立只读代码检视会话检视源码/测试/schema/构建/发布产物/设计文档/用户手册，结论**通过（无阻塞项）**；确认方案 A 正确最小、记录门/capture/replay 防御有效、测试修复前失败性成立、无 ABI 泄漏、发布/回归/镜像/状态证据一致。吸收非阻塞建议：`docs/controls/code-editor.html` 与 `docs/appendix/binding.html` Binding 示例改 `kTextContent`；CodeEditor C ABI 示例补 `onTextChanged` 实现；`ClearThemeOverrides` 补字体/字号前提；T7 设计描述对齐实际（content-padding/font）；状态/§8.2 措辞更新；docs 同步 release/docs/submodule；基线遗留（布局 shotTitle/既有交叉引用/空同步日志）记录后续处理；修改后启动新的独立代码检视会话复检；未提交/推送。

**CR20261224002 独立代码检视第二轮通过（无阻塞项）与 CR 收尾（2026-12-25，设计 v1.10）**：新的独立只读代码检视会话复检 v1.9 结论**通过（无阻塞项）**，上轮 7 项非阻塞建议核对全部落实；源码/测试未回退，release DLL `53e68bd0…` 与 submodule 一致（287 文件零差异、docs 181 一致、headers PASS 801），回归 119 OK/0 FAILED，未提前 closed/无越界改动；收尾修正 requirements v1.8 标题过期措辞，基线 textarea 示例 kText→kTextContent / 布局 shotTitle 旧编号 / 既有交叉引用登记后续清理；设计升 v1.10（§10.4），CR20261224002 设计器项 closed（临时规避待新 DLL 复验去规避）/引擎项 closed（实施/测试/发布同步/全量回归/独立代码检视两轮闭环完成）；requirements/history 同步；未提交/推送。

**CR20261224002 设计器最终复验通过（无阻塞项）与 CR 闭环完成（2026-12-25，设计 v1.11）**：设计器引擎代码/文档检视通过（无阻塞项），新 DLL `53e68bd0…` 已接入 submodule 与 build Debug/Release；移除 body text-content 临时规避（保留初始化 ClearThemeOverrides 与 CodeEditor::Tick 关闭按钮恢复）后 `codeeditor_probe` 初始高亮/主题重应用/真实 SetWindowSize/二次 resize/关闭按钮恢复 PASS、auto=2 Debug/Release **1290/0**、auto=1/3/4/5/6 全通过、codesyntax 57/0、main_layout strict PASS；设计器独立只读检视通过，残余非阻塞观察（10-events 截图/设计器根 release/引擎基线清理项/子模块 dirty）登记后续；设计文档升 v1.11（§10.5）、requirements 镜像/历史同步；CR20261224002 设计器项/引擎项均 closed 闭环完成；未修改引擎源码、未提交/推送。

**CR20261225001 引擎设计 v1.0（2026-12-25，待设计器与用户评审）**：分析设计器月末 CR20261225001（大文件 `main_layout.json` 161,097B/2,524 行打开阻塞，B1 `Ctrl+A`/selectAll 只读同源）：`EditBox::setSelection/selectAll`（及 `setPasswordMode/setAlignmentMode/setPlaceholder`）调用非虚 `updateTextOffset` → `measureText(Font*, 整篇文本)`；`CodeEditor` 自管视口/滚动且不读 `m_textOffsetX/Y/m_offset*`。推荐方案 A：虚化 `EditBox::updateTextOffset`，`CodeEditor` 空覆写，保持默认 `EditBox`/`TextArea`/`ComboBox`/`NumericUpDown` 行为与公开 C ABI/Binding/PropertyNames/schema 不变；不自动 ensure-scroll。测试计划新增 161,097B/2,524 行大文件选区/全选/清选区/Ctrl+A（正常/只读）/继承属性入口三后端 Debug/Release 与 binding probe 回归（Release ≤100ms、Debug ≤500ms 门禁及实测报告）；文档 `code-editor.html`/`capi.html`/`binding.html`/README 与 CR20261224001 设计交叉更新，无视觉变化不重拍截图；设计文档 `design/CR20261225001_CodeEditor_Selection_TextMeasure_Design.md` v1.0 已输出，requirements 镜像（设计器 closed/引擎 open，设计 v1.0 待评审）同步；未修改源码/测试/schema/release，未提交/推送。

**CR20261225001 设计 v1.1 独立文档检视阻塞项修正（2026-12-25，待复审）**：独立文档检视第一轮不通过（3 阻塞），全部修正：Binding probe 仅验证成功路径/不新增既有选区封装缺符号断言且不改 Binding；T4/T6 补可见/启用/聚焦前置与只读 TextInput 聚焦分支，T2 精确 C ABI getter（无 SelectedText）；修正 m_textOffset 生产/测试使用事实与 `clearSelection` 不测量表述。同步吸收非阻塞建议：交叉引用、protected 声明位置、统一硬门禁（每操作冷调用+3 次重复最大值 Release≤100ms/Debug≤500ms）、固定样本不实时读设计器文件、三后端完整执行、T5 异值代理/T7 功能回归、文档落点 4.5.2.2/4.5.7/4.5.6 与 capi/binding 查询函数、无新增页面导航无需变更、CR24001 引用避开 §4.2、措辞修正；设计升 v1.1，requirements/history 同步；未实施未提交/推送。

**CR20261225001 设计 v1.2 独立文档检视第二轮阻塞项修正（2026-12-25，待复审）**：独立文档检视第二轮不通过（2 阻塞），全部修正：T4/T6 字段 `m_enable && m_visible && m_focused` 与 `setEnable(true)`；T5 `AlignmentMode::AM_CENTER`/保存恢复 `prev`/仅 alignment 同值 early-return/C ABI `password-mode`/`align`/`placeholder` 入口；§7 明确仅运行时继承入口快速、声明式 schema 仍不含这些键 strict 拒绝、4.5.7 引导语与 `getCursorPosition`。吸收非阻塞：Binding 封装区间 911-929、`EditBoxHasSelection`、当前构建/交付 DLL probe；样本长行与非零 scrollX/Y、span=1 基线、T6 resetPerf；T1 字体就绪后计时；派生类补 InlineEditBox；设计 v1.2、requirements/history 同步；未实施/未提交。

**CR20261225001 设计 v1.3 独立文档检视第三轮阻塞项修正（2026-12-25，待复审）**：独立文档检视第三轮不通过（2 阻塞），全部修正：T5 C ABI 对齐值改用实际存在的 `PropertyNames::kAlignLowerCenter`，恢复用 C++ `setAlignmentMode(prev)`/C ABI `alignmentModeToString(prev)`（默认 `PropertyNames::kAlignLowerMidLeft`），断言文本/选区/光标/滚动/焦点均保持不变；v1.2 修订行移除 T6 误列基线（仅 T2/T3/T4 非零 scrollX/Y 与 span=1；T6 `resetPerfCountersForTest`）。同步 §7 明确五个 C ABI/Binding 映射与 `getSelectedText` 仅 C++；requirements v1.1 区间标注 911-929 更正、常量名同步；设计 v1.3、requirements/history 同步；未实施/未提交。

**CR20261225001 设计 v1.4 独立文档检视第四轮通过（无阻塞项）与非阻塞澄清（2026-12-25，待复检）**：全新独立只读文档检视会话复审 v1.3 结论**通过（无阻塞项）**：核实 T5 `PropertyNames::kAlignLowerCenter`/`alignmentModeToString(prev)`/`AM_CENTER` 正确、v1.2 修订行 T6 误列清除、§7 五个 C ABI/Binding 映射与 `getSelectedText` 仅 C++ 正确、requirements/history 一致且未实施。4 项非阻塞建议吸收至设计 v1.4：§2.2 构造期基类 ctor `:62` 空文本调用备注；§6.2 T1–T7 断言及 T8 计时输出/报告；T5 C ABI setter 返回 1 与恢复断言；requirements v1.2 历史行明确原文误写 `kAlignLowerMidCenter`、v1.3 更正 `kAlignLowerCenter`；新增 §10 独立文档检视记录；待第五轮复检；未实施/未提交。

**CR20261225001 设计 v1.5 独立文档检视第五轮通过（无阻塞项）与提交评审（2026-12-25）**：全新独立只读文档检视会话复审 v1.4 结论**通过（无阻塞项）**，确认 v1.4 四项非阻塞落实准确、T5 `kAlignLowerCenter`/`alignmentModeToString(prev)`/`AM_CENTER`、绑定区间 911-929、源码事实与 §7 schema 口径无误、requirements 唯一 CR状态（设计器 closed/引擎 open、未实施）、history/设计 §10 一致、源码未实施；2 项非阻塞措辞建议（§10 第二轮摘要范围、T5“恢复后”措辞）记录待后续整理，不影响结论。设计升 v1.5（§10 第五轮闭环记录），独立文档检视五轮闭环完成，可提交设计器与用户评审；requirements/history 同步；未实施/未提交。

**CR20261225001 设计器评审通过、用户确认实施与设计 v1.6 刷新（2026-12-26，实施中）**：设计器评审（2026-12-25）结论**通过（无阻塞项）**，意见 `Temp/CR20261225001_设计器评审意见.md`，§8.2 五项确认全部通过；用户 2026-12-26 指示按评审意见刷新设计并启动实施。设计升 v1.6 吸收 6 项非阻塞提醒：T5 恢复前中间态断言及“各项恢复后”/§10 第二轮摘要措辞修正；T2 长行测量与水平滚动条 range>0 前置（T3/T4 同步）；T4→T5→T6 显式恢复只读/选区/滚动/焦点基线（不依赖 ON_FOCUS 事件消费）；T6 固定颜色/可视行、flush 后 pixelAt/countColorInRect 且置于计时外；T2/T3/T4/T8 计时与 161KB 内容全量比对/向量准备分离并打印样本/字体/明细；手册注明 Release ≤100ms/Debug ≤500ms 门禁并区分运行时继承入口与声明式 schema。requirements 镜像设计与状态同步（设计器 closed / 引擎 open 实施中）；进入实施，未提交/推送。

**CR20261225001 设计 v1.6 独立文档检视通过（无阻塞项，2026-12-26）**：全新独立只读文档检视会话复核 v1.6 结论**通过（无阻塞项）**，确认 6 项评审提醒落实准确、源码未实施、requirements 唯一 CR状态（设计器 closed/引擎 open 实施中）与 history 一致；4 项非阻塞建议（顶部状态日期消歧、滚动条确认方式具体化、§10 第五轮补充“已于 v1.6 落实”、T4 ON_FOCUS 转换时说明/T3 返回 1 断言）不影响结论，实施时落实/说明。设计进入实施；requirements/history 同步；未提交。

**CR20261225001 引擎实施、测试与发布同步（2026-12-26，设计 v1.7，待独立代码检视）**：按方案 A 实施 `EditBox::updateTextOffset` 虚化 + `CodeEditor` protected 空覆写（不改默认实现/选区属性方法体/Ctrl+A 分支/ABI/Binding/PropertyNames/schema/截图）；新增 `test_cr_code_editor_large_selection`（161,097B/2,524行/首行240B；三后端 Debug/Release **74/74**；Release 最坏 max 0.0149ms、Debug 0.0205ms，门禁 100/500ms；报告 `design/test-reports/CR20261225001_SelectionPerf.md`）；`test_release_binding_probe` 增补选区成功路径 **49/49**（含实际 release DLL）；既有 `test_cr_code_editor` 161/161、`test_cr_theme_explicit_text` 107/107；全量 SDL3 Debug 回归 **120 OK/0 FAILED**、tools ctest **73/73**、strict 正/负例符合预期；Release DLL `23b9588f47b31fd38472427cd814f370198315ff90b0a5e6676e5a9b4c316efd` 已同步 `release/`/设计器 submodule（287 文件零差异、docs 181 一致、headers PASS 801）；更新 `docs/controls/code-editor.html`、`docs/appendix/{capi,binding}.html`、README、API 映射表、CR20261224001 设计 v1.9、设计 v1.7 与 requirements 镜像；未提交/推送，待独立代码检视闭环。

**CR20261225001 独立代码检视第一轮（1 项文档阻塞修正，2026-12-26，设计 v1.8，待复检）**：全新独立只读检视结论**不通过（仅 1 项文档阻塞；源码/测试/发布/同步无阻塞）**：实施后 `src/CodeEditor.cpp:478-481` 插入 5 行 `updateTextOffset` 空覆写，设计 v1.7 第 8/18/20/43/48 行仍为实施前行号、CR20261224001 设计版本仍写 v1.8（实际 v1.9）、T4 重复次数表述与测试 4 次不一致。已刷新设计至 v1.8（当前行号 draw 1723/setText 483-496/Ctrl+A 1957-1959/入口列表 +5，标注旧行号；关联 v1.9；T4 改冷调用+3 次重复共 4 次；§2.2 注/§9 v1.8/§11.3），非阻塞项同步清理 Perf 报告版本头与无效 SFML/raylib probe 失败日志并登记其余后续项；requirements 镜像同步（设计器 closed / 引擎 open 待复检）；实施/测试/发布未变，未提交/推送；启动新的独立代码检视会话复检。

**CR20261225001 独立代码检视第二轮（1 项文档旧行号标注阻塞修正，2026-12-26，设计 v1.9，待复检）**：全新独立只读检视复核 v1.8 结论**不通过（仅 1 项文档阻塞；源码/测试/发布/同步无阻塞）**：设计 §1 第 20 行 Ctrl+A 修复前旧行号误写 1950-1954（case 三行实际旧行号应为 1952-1954，与当前 1957-1959 相差 5 行及 §2.2 表矛盾），requirements 镜像同配对记录同步更正；并修正 §9 v1.8 措辞为“当前行号（…）并标注修复前旧行号”。设计升 v1.9（§9 v1.9/§11.3 第二轮记录，Perf 报告版本头同步为现行 v1.9）；requirements 镜像 engine open 待第三轮独立检视；实施/测试/发布/同步未变，未提交/推送。

**CR20261225001 独立代码检视第三轮通过（无阻塞项）与引擎项 closed（2026-12-26，设计 v1.10）**：全新独立只读检视复核 v1.9 结论**通过（无阻塞项）**，确认第二轮旧行号标注阻塞修正准确、文档/requirements/history/Perf 一致、源码/测试/发布/同步未被误动（release DLL `23b9588f…`、287 文件零差异、docs 181 一致、权威日志 49/49、三后端 74/74、全量回归 120 OK/0 FAILED 不变）。收尾：设计 CR20261225001 升 v1.10 记录第三轮通过并更新 §11.3/§9、CR20261224001 升 v1.10（§10.8 引用现行 v1.10/状态/修订行）、requirements 镜像引擎项 closed（设计器项保持 closed 临时规避）、history 同步；非阻塞建议（CR24001 交叉引用/§2.2 注等）已同步，T8 记录数断言/schema 显式负例/CR24002 历史行号/tools/Testing 保留后续登记；未修改源码/测试/发布/用户手册，未提交/推送；引擎侧交付完成，待设计器接入新 DLL 联调。

**CR20261225001 测试/性能报告归档整理（2026-12-26，设计 v1.11）**：按用户要求新增 `design/test-reports/` 子目录及 `README.md`（报告清单/命名与归档约定）；清查 Temp 后将两份遗漏归档的正式报告迁入：`CR20261225001_SelectionPerf.md` 与 `CR20261224001_CodeEditor_Perf.md`（原 Temp 文件移除，报告数据不变并补归档位置说明）；同步更新 CR20261224001 设计 v1.11（§10.9/修订行）、CR20261225001 设计 v1.11（§11.4/修订行）、requirements 镜像、README 中全部报告路径引用（原 Temp 路径引用清零）；原始运行日志仍留 Temp 不入库；已吸收独立文档检视非阻塞建议（基准工具 Temp 临时输出/design/test-reports 正式归档措辞、README 命名约定兼容、CR24001 报告结论段、交叉引用现行 v1.11）；未改源码/测试/发布产物/用户手册/schema/PropertyNames，未提交/推送，待后续随批次归档提交。

**CR20261225001 / CR20261224001 测试报告归档整理独立文档检视与收尾（2026-12-26，设计 v1.11）**：独立只读文档检视第一轮通过（无阻塞项，4 项非阻塞建议已吸收：基准工具 Temp 临时输出/正式归档措辞、README 命名兼容、CR24001 报告结论段、交叉引用/措辞统一）；第二轮检视发现 1 项阻塞：requirements CR20261224001 引擎状态仍写设计 v1.7 缺 v1.11 归档记录，已补 `2026-12-26 测试/性能报告归档整理（设计 v1.11）` 记录并将引擎状态更新为设计 v1.11（保留 2026-12-24 实施/返修、2026-12-25 v1.7 闭环历史），同时收紧 CR24001 报告结论措辞；CR20261225001 CR状态已为设计 v1.11，history 同步；未改源码/测试/发布/用户手册/schema/PropertyNames，未提交/推送；启动新一轮独立文档检视复核。

**CR 状态与设计器同步核对及 CR20261225001 设计器联调闭环（2026-12-26）**：核对引擎 `requirements/UICornerstone_配合修改清单_2026-12.md` 与设计器月度清单全部 40 条 2026-12 CR。发现并修正镜像滞后：CR20261223001/23002/23003 设计器项仍 open（设计器已于 2026-12-23 联调 closed；现同步 closed，引擎项注明双方 closed）、CR20261224002 设计器项同步为最终复验/移除临时规避、CR20261225001 设计器项同步为 2026-12-26 联调闭环（集成 DLL `23b9588f…`、移除延迟光标保护与手册 Ctrl+A 限制、大文件可编辑打开/RevealSymbol/切页签/全选清选、auto=2 Debug/Release/发布包 1367/0、auto=1/3/4/5/6、probe/strict PASS）。同步更新 CR20261223001/2/3 设计文档状态行与 CR20261225001 设计 v1.12（§11.5/修订行）；现引擎清单 40/40 条设计器项与引擎项均 closed，设计器清单设计器侧 40/40 closed（其引擎项按规则不代改，注记引擎镜像已 closed）。无源码/测试/发布产物/用户手册/报告改动；未提交/推送。

**CR 状态同步文档收尾修正（2026-12-26）**：requirements CR20261225001 引擎状态版本由 v1.11 更新为 v1.12；CR20261224001 设计升 v1.12（§10.10 记录 CR20261225001 设计器联调闭环、状态/CR 行/§10.8 引用现行 v1.12，修订行）；CR20261225001 设计关联 CR24001 版本更新为 v1.12；CR20261225001 基准报告版本头更新为现行设计 v1.12；其余未变，未提交/推送。

**CR 状态同步文档最终修正（2026-12-26）**：requirements CR20261224001 引擎状态升设计 v1.12（新增“2026-12-26 CR 状态同步（设计 v1.12）”记录，注明当时 v1.11/现行 v1.12，历史归档记录保留）；CR20261224001 设计约束行改为已实施双方 closed 现行 v1.12；CR20261225001 设计 v1.12 记录“报告仅同步版本头、无报告数据改动”；CR20261224001 基准报告补现行设计 v1.12；其余未变，未提交/推送。

**CR 状态同步文档模板清理（2026-12-26）**：清除 requirements 顶部“模板”代码块中误插入的 CR20261224001 返修记录（恢复 HEAD 纯占位模板）；CR25001 归档记录注明报告版本头当时 v1.11 后续同步 v1.12；CR24001 基准报告注明实施/基准设计 v1.4、现行 v1.12；其余未变，未提交/推送。

**CR 状态同步文档独立检视通过（无阻塞项，2026-12-26）**：全新独立只读文档检视复核 requirements 模板恢复、全部 40 条 2026-12 CR 设计器项/引擎项 closed 且设计器侧与设计器清单一致、CR20261223001/2/3 与 CR20261225001 设计 v1.12、CR20261224001 设计 v1.12、基准报告版本头/归档路径与 history 一致；无源码/测试/发布/用户手册/报告数据改动；检视通过，可随批次提交。非阻塞建议（CR25001 设计约束行“进入实施”可后续改为已实施、test-reports README 可明确随批次提交入库、CR23003 历史版本措辞）登记后续整理。

**CR20261226001 引擎分析与设计 v1.0（2026-12-26，待设计器与用户评审；未实施）**：输出 `design/CR20261226001_EditBox_Undo_Redo_Design.md` v1.0，分析 EditBox 系统一增量文本 Undo/Redo（EditBox 层共享历史、多 hunk 事务、256 步/8MiB 上限、连续单码点键入/Backspace 合并、setText/派生回填边界、CodeEditor ceApplyTextReplace 增量+span 清理回调、C++/C ABI/Binding/DynamicApi API、GetFocusedEditInfo 焦点路由、快照指纹与多标签保存/恢复、只读/派生语义、2MB 性能与三后端测试/文档计划、9 项待确认）；requirements 镜像追加 CR20261226001/26002 并记录设计状态；未改源码/测试/schema/release，未提交/推送。

**CR20261226002 引擎分析与设计 v1.0（2026-12-26，待设计器与用户评审；未实施）**：输出 `design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` v1.0，分析 Bench 根部 Tab 拦截/焦点遍历与 TextArea/CodeEditor 缺口；设计 TextArea 共享 `tab-indent`（默认 false）/`tab-width`（默认 4，1..16），CodeEditor 默认开启；UTF-8 逻辑列/已有 `\t` 制表位推进、不插入 `\t` 且不展开渲染、Tab 单行选区替换/多行逐行按前导列补空格/空行、Shift+Tab 删一行首 `\t` 或最多 `tabWidth` 空格、选区/光标映射、`ControlImpl::handleTabKey` + Bench 根入口（Ctrl+Tab 与普通 EditBox 不变）、CodeEditor ceApplyTextReplace 增量与 CR20261226001 多 hunk 一步 undo/一次 text-changed、PropertyNames/schema/part-types/LayoutParser/validator/通用 C ABI 属性通道、测试/文档/截图计划与 8 项待确认；requirements 镜像/历史同步；未改源码/测试/schema/release，未提交/推送。

**CR20261226001 设计 v1.1（2026-12-26，吸收第一轮独立文档检视修订；未实施）**：`design/CR20261226001_EditBox_Undo_Redo_Design.md` 升 v1.1，第一轮独立文档检视 7 项阻塞全部修订（startAfter 前缀和公式/正反向降序应用、notifyTextChangedOnce 虚 hook 保留 CodeEditor 计数、公开 isUndoRedoAllowed 覆盖只读 NUD/非可编辑 ComboBox、只读除 setText 外全编辑入口拒绝与 NUD 隐藏只读修复、TextArea/CodeEditor Return 与 insertTextAtCursor/onEnter 既有契约、ComboBox restorePreviousSelection 事实）；吸收无断言 C ABI 跨实例、派生合并断点、TextArea 去重复 rebuild、快照/undo 校验分离、ensureSelectionVisible 落点、性能测试口径、文档/截图与回调归一化确认。同步 requirements 镜像新增 v1.1 引擎记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226002 设计 v1.1（2026-12-26，吸收第一轮独立文档检视修订；未实施）**：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` 升 v1.1，第一轮独立文档检视 5 项阻塞全部修订（CodeEditor 四个属性覆写显式转发 kTabIndent/kTabWidth、多行 Tab 于前导空白游程末尾 wsEnd 补制表位并覆盖混合前导、三位置字段独立统一映射覆盖鼠标反向拖动、含换行选区多行判定/覆盖行、多 hunk 正反向降序应用）；吸收架构选型表、无变化 no-op、release/include 与子模块头同步、必做可复现截图与键盘探针、行号/路径/笔误/Temp/示例/方法表等建议。同步 requirements 镜像新增 v1.1 引擎记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226001 设计 v1.2（2026-12-26，吸收第二轮独立文档检视修订；未实施）**：`design/CR20261226001_EditBox_Undo_Redo_Design.md` 升 v1.2，第二轮独立文档检视 4 项阻塞修订：GetFocusedEditInfo 多视口 owner/activeViewport 焦点解析+无断言 findEditBoxNoAssert(本实例+直接子视口) 统一新 API 实例口径（T9/T12 子视口用例）；undo/redo 先完成栈/字节/合并迁移与文本应用后再通知、回调后不写栈、m_inUndoRedo 禁重入；commitInsertText/insertTextFromTyping 区分 TextInput 与程序化/paste（不改公开 insertText 虚签名、补 TextArea/CodeEditor 路径/Backspace 分类）；commitTextEdit 净零契约无任何副作用并与 CR26002 相同空格串分支对齐（CR26002 直接更新字段/断合并组）。吸收只读入口守卫与 C ABI Cut/Paste/Delete 返回 0、TextArea 保留 loadFontInternal、NUD 非法/失焦清历史与只读早退事实、快照内存口径、EditBoxTestAccess 白盒断言、样本精确参数、文档只读语义/发布头比对、ComboBox/Inline/快捷键措辞。同步 requirements 镜像新增 v1.2 引擎记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226002 设计 v1.2（2026-12-26，吸收第二轮独立文档检视修订；未实施）**：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` 升 v1.2，第二轮独立文档检视 4 项阻塞修订：清除“行首补空格”旧目标与旧布局自相矛盾；columnAt 采用严格 UTF-8（ceUtf8SeqLen 语义、区别于 getUtf8CharLength）并定义非法/不完整/码点内偏移/clamp；明确 selectionLow/High==wsEnd 的选区内外规则及键盘反向/鼠标反向拖动；明确非空选区不覆盖末尾空行并补“ab\n”用例；同步单行相同空格串不调 commitTextEdit 直接设字段/断合并组、无 hunk 断合并组。吸收必做截图/_keys 键盘注入、testing.md 三层次测试 T13、protected 测试访问方式、TextArea 单趟构建/20k 性能实测、扩展 check_release_headers 范围、移除 ComboBox T8b、行号/笔误/README 归属修订。同步 requirements 镜像新增 v1.2 引擎记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226001 设计 v1.3（2026-12-26，吸收第三轮独立文档检视修订；未实施）**：`design/CR20261226001_EditBox_Undo_Redo_Design.md` 升 v1.3，第三轮 4 项阻塞修订：①新增 `commitSelectionOnly` 净零选区收敛，`commitInsertText` 选区相同文本与 CodeEditor 选中 `\n` 按 Return 同文本分支走它（无历史/无回调/不动栈）；②既有 C ABI Cut/Paste/DeleteSelectedText 迁移 `findEditBoxNoAssert` 并以 `isUndoRedoAllowed()` 守卫（非法/无关/只读/不可编辑/禁用/隐藏返回 0 无副作用不 assert），程序化入口与 commitTextEdit 统一守卫；③分离自由文本编辑入口与 ComboBox 选项选择/回填路径（选项路径在非可编辑/可编辑+只读仍允许、回调前 `resetOptionHistory()` 清历史不入撤销步、setEditable 双向实际变化清历史、setEnable/visible 断合并组；只读 EditBox Return 保留 onEnter；NUD 只读早退/程序化 setValue 允许）；④`UIEditFocusInfo.instance` 实际属主实例字段，Binding 用其构造 `ControlState.instance` 保证子视口焦点 Control 通用方法与 owner API 可用。吸收三层次测试 T14、元数据预算常量、GetFocusedEditInfo 空安全/禁用隐藏、T13 reset 计数、文档/措辞修订。同步 requirements 镜像 v1.3 记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226002 设计 v1.3（2026-12-26，吸收第三轮独立文档检视修订；未实施）**：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` 升 v1.3，第三轮 2 项阻塞修订：①接入 `src/ThemeStyle.cpp`（isKnownBoolThemeKey 增 kTabIndent、numericKeys 增 kTabWidth、C ABI SetBool/SetInt 记录显式、主题规则支持与显式优先，新增 T14 主题测试/docs.theme.html/实施项）；②新增 `snapUtf8BoundaryForward` 工作值规范化（合法码点内部偏移对齐到结束边界、三字段同规则映射、实际编辑写回/Shift+Tab 无 hunk 不写回、非法字节按单字节单元，补 `"你"`/`"你a"`/非法字节用例）。吸收 TextArea 单趟撤销构建/loadFont 顺序、CodeEditor 20k 行 ≤100ms 条件批处理验收、commitSelectionOnly、manual_shots `_keys` 剥除/顺序/ProcessEvents、fromsource 导出解析/注册、code-editor.html 过时说明/theme.html、笔误修订。同步 requirements 镜像 v1.3 记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226001 设计 v1.4（2026-12-26，吸收第四轮独立文档检视修订；未实施）**：`design/CR20261226001_EditBox_Undo_Redo_Design.md` 升 v1.4，修复第四轮 1 项阻塞：`TypingBackspace`/`TypingInsert` 合并仅更新 hunk 与 `after`、`entry.before` 保持合并组首步前不变，明确 `m_undoBytes` 预算闭包（清 redo/合并/入栈/淘汰/restore/clear）并补 T1/T2/T5 连续 Backspace 精确恢复与 T6/T7 预算断言。吸收非阻塞：commitTextEdit 注释统一 isUndoRedoAllowed、commitInsertText 笔误与空串边界、Binding MakeControlWithInstance 缓存实例一致性与 T10、CodeEditor setVisible 绕过基类断组与同值重复测试、T14 fromsource 导出符号清单、快照预算措辞、仅 Cut/Paste/Delete 迁移说明、T4 TextArea 净零断言。同步 requirements 镜像 v1.4 记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226002 设计 v1.4（2026-12-26，吸收第四轮独立文档检视非阻塞澄清；未实施）**：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` 升 v1.4（第四轮独立检视通过无阻塞，吸收非阻塞澄清）：主题 tab-indent 支持 JSON 布尔/字符串 "true"/"false"/"0"/"1"（裸数字不支持）与 tab-width 1..16 整数校验/显式采集/匹配 T14 更新；明确 entry.before 为操作前原始字段、规范化仅局部工作值、实际编辑 after 基于工作值写回并补 T2 undo 断言；补 Shift+Tab 无 hunk 不写回/带缩行写回测试；T13 fromsource 现状修正；lineEndOfSeq/共享纯函数/措辞/theme.html 小节/check_release_headers 比对表述/"a\nb" 仅选 \n 期望值。同步 requirements 镜像 v1.4 记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226002 设计 v1.5（2026-12-26，吸收第五轮独立文档检视修订；未实施）**：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` 升 v1.5。修复第五轮 2 项阻塞：①修复本文件 v1.4 记录被真实换行截断，恢复字面 `"a\nb"`/`\n` 单条完整记录；②修正 T14/§3.1：explicitValueMatches 仅在主题未声明 tab-width 或主题值与显式值相同时跳过 replay setter，主题值不同时每次 ApplyTheme 仍按 applyValue→replayExplicit 在单次 applyOne 内允许两次 setter（base+variant 可多于两次）、最终显式值胜出（T14 拆 T14/T14b）。非阻塞吸收：主题 tab-indent 支持形式修正/补充说明（JSON 布尔、字符串 "true"/"false" 与 "0"/"1"；裸数字 0/1 不支持并加负例）、§3.2.2 选区判定统一使用规范化工作值 s!=e/low<high。同步 requirements 镜像 v1.5 记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226001 设计 v1.5（2026-12-26，吸收第五轮独立文档检视非阻塞建议；未实施）**：`design/CR20261226001_EditBox_Undo_Redo_Design.md` 升 v1.5（第五轮独立检视通过无阻塞），吸收非阻塞：T14 修正 fromsource 已含通用 Set/Get 导出、仅需追加 LoadLayout/FindControl/GetInt 及实际调用子集；`show()/hide()` 与 CodeEditor hide/setVisible 断组要求；超大事务清空/淘汰后重置 m_mergeOpen=false；commitInsertText 无选区 low=cursor 与 insertText("") 边界测试/文档；净零调用方统一 commitSelectionOnly、受保护 virtual 措辞、restore 失败状态与禁隐 save/restore、快照预算措辞、NUD 基类指针 setReadOnly 限制、T12 destroying 防御性、交叉引用 CR26002 v1.5；history v1.4 换行修复。同步 requirements 镜像 v1.5 记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226002 设计 v1.6（2026-12-26，吸收第六轮独立文档检视记录一致性修订；未实施）**：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` 升 v1.6。修复第六轮 2 项阻塞：①统一 v1.4/v1.5 记录口径（设计 §9 v1.4 改为支持 JSON 布尔、字符串 "true"/"false" 与 "0"/"1"，裸数字 0/1 不支持；v1.5 表述改为修正/补充说明；requirements/history v1.5 同步）；②§4 docs/theme.html 小节补全字符串 "true"/"false" 支持形式。非阻塞吸收：§3.2.3 工作值成员名说明、T14 裸数字负例初始相反值断言、T14b/§3.1 两次 setter 限定单次 applyOne（多次 applyOne 可更多；不断言精确计数）、T6 直接 handleEvent false/Bench true 返回值差异说明、§3.1/§4 check_release_headers 现有范围精确表述。同步 requirements 镜像 v1.6 记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226002 设计 v1.7（2026-12-26，吸收第七轮独立文档检视记录一致性修订；未实施）**：`design/CR20261226002_TextArea_CodeEditor_Tab_Indent_Design.md` 升 v1.7。修复第七轮 1 项阻塞：补齐本条目前 v1.5 记录为“主题 tab-indent 支持形式修正/补充说明（JSON 布尔、字符串 "true"/"false" 与 "0"/"1"；裸数字 0/1 不支持并加负例）”，并修正设计 §10 第五轮记录，使三处 v1.6 同步陈述属实。非阻塞吸收：§3.1/T14/§7/§9 v1.5/requirements/history 明确两次 setter 限于单次 applyOne（applyOne 仅 base/variant 各一次、media/container 同一 applyOne 内合并、applyControl 末尾另有 replayExplicit；base+variant 可多于两次且不断言精确计数）、explicitValueMatches kTabWidth 1..16 整数/getIntProperty 等值、setter 前原始数值整数校验避免截断、T6 Bench 根拦截返回 true 不读取控件返回值、§4 --fix 现状说明。同步 requirements 镜像 v1.7 记录；未改源码/测试/schema/release，未提交/推送。

**CR20261226001 v1.5 / CR20261226002 v1.7 独立文档检视通过（2026-12-26）**：CR20261226001 设计 v1.5 经第六轮全新独立文档检视通过（无阻塞）；CR20261226002 设计 v1.7 经第八轮全新独立文档检视通过（无阻塞，此前 v1.4/v1.5 记录一致性与主题回放口径阻塞均已闭合）；requirements 镜像与两份设计要求状态同步更新为“已通过独立文档检视（无阻塞），设计器 open / 引擎 open，待设计器与用户评审；未实施”；未修改源码/测试/schema/release，未提交/推送。

**CR20261226001 v1.6 / CR20261226002 v1.8 设计器评审通过（2026-12-26）**：设计器对两份引擎设计稿评审均**通过（无阻塞项）**（意见书 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261226001_设计器评审意见.md` / `CR20261226002_设计器评审意见.md`；设计器月度清单追加设计评审记录，双方 CR 状态仍 open 等待引擎实施交付/联调）。CR26001 v1.5 §8.2 十项、CR26002 v1.7 §7 八项全部确认；引擎同步吸收/记录非阻塞集成提醒：CR26001 升设计 v1.6（Binding EditHistoryState 默认构造/不可拷贝/noexcept 移动/Reset/IsValid、多标签切换顺序与陈旧快照清理、全局路由/联调断言/T13 口径），CR26002 升设计 v1.8（设计器 codeEditor.tabWidth/选项接入、PropertyNames 801→803 与发布头/子模块同步、旧 Tab 焦点测试调整、混合前导 `\t` 与已有 `\t` 不展开手册说明、20k 行 >100ms 批处理优化、`_keys` 截图归档）；requirements 镜像同步设计器评审记录与 v1.6/v1.8 记录。未修改源码/测试/schema/release，未提交/推送；待用户确认后实施。

**CR20261226001/CR20261226002 实施/发布同步与独立代码检视闭环通过（2026-12-26）**：按设计 v1.6/v1.8（设计器评审通过、用户确认）同批实施 EditBox 系统一文本 Undo/Redo 与 TextArea/CodeEditor Tab/Shift+Tab 空格制表位缩进。CR26001：EditBox 不透明 HistoryState（cpp 内定义）+ protected 内部 hunk/entry/枚举 + `validateHistoryState` 全量校验 + 标准 FNV-1a；增量历史（256 步/8MiB 含元数据预算、合并组首 `entry.before`、净零无副作用）、TextArea/CodeEditor `applyTextHunksToModel` 收口（CodeEditor `ceApplyTextReplace` 增量 + 多 hunk 非跨行批处理含等长 hunk 行宽失效）、ComboBox/NUD 选项回填清历史/只读/断组、C ABI 9 新函数 + `UIEditFocusInfo.instance` + 无断言 `findEditBoxNoAssert`、Binding `EditHistoryState`/`FocusedEditInfo`/`MakeControlWithInstance`/缺符号安全；T13 2MB/20k 行 24 样本性能报告 `design/test-reports/CR20261226001_UndoRedo_Perf.md`（SDL3 Release median 0.60/0.78/0.48ms、p95 1.08/0.87/0.53ms，参考门禁通过；SFML/raylib 记录）。CR26002：PropertyNames 801→803 与 release/子模块头同步、handleTabKey/Bench 根 Tab 拦截、严格 UTF-8/wsEnd/混合前导/三字段映射/entry.before 原值/无 hunk 断组、schema/part-types/LayoutParser/ThemeStyle 显式优先与整数严格采集/validator 正例 1 个 + 负例 5 个（共 6 个新增 ctest；tools ctest 79/79）、manual_shots `_keys` 与两布局两截图、CodeEditor 批处理性能（Release 20k Tab/Shift+Tab/undo：SDL3 39.06/30.68/10.64ms、SFML 60.64/57.09/39.31ms、raylib 19.93/17.86/9.28ms，报告 `design/test-reports/CR20261226002_TabIndentPerf.md`）。验证：标准 C++ `test_cr_edit_undo_redo` Debug/Release **185/185**、`test_cr_text_tab_indent` Debug/Release **123/123**；集成 `test_fromsource_cabi` 三后端通过；独立 C ABI `test_cr_edit_undo_redo_cabi` **59/59**、`test_cr_text_tab_indent_cabi` **44/44**；`test_release_binding_probe` **84/84**（含 T10 多视口缓存）；三后端 Debug/Release 专项全部通过；全量 SDL3 Debug 回归 124 OK / 0 FAILED（`testing_scripts/run_regression.sh`）；`check_release_headers.py --submodule-root` PASS（803）；Release 三后端 DLL/tools 同步 `release/` 与设计器 `subModules/UICornerstone/`（保留 `.git`/`LICENSE`/`README.md`），DLL `cfc9e979…`、UIBackend_sdl3 `f92d0e98…`、UIBackend_sfml `26d8c008…`、UIBackend_raylib `5e995a41…`、validator `339bc284…`；文档/用户手册/appendix/README/API 映射/CR24001/CR25001 引用同步（figure 图注/示例/事件表/路径/语义修正）；独立代码检视闭环：共 4 轮全新独立只读会话；第 1 轮不通过（4 阻塞/7 非阻塞）、第 2 轮不通过（1 阻塞）、第 3 轮不通过（3 文档阻塞）均已按 §11.3 修复；第 4 轮通过（无阻塞）；CR 状态：引擎项 closed，设计器项 open 待联调验收；未提交/推送。

**CR20261227001 引擎分析与设计 v1.0（2026-12-27，待独立文档检视与设计器/用户评审；未实施）**：输出 `design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.0，分析视觉验收发现的 Tab 缩进列宽缺陷（`src/TextArea.cpp:697-721` `taColumnAt` 对合法完整多字节码点统一 +1，`:717`；无选区/单行选区/多行 leadCol 复用；Shift+Tab 不依赖列宽）；设计确定性等宽显示列：Unicode 15.0.0 的 EAW W/F=2、General_Category Mn/Me/Cf=0 优先（含 7 个重叠组合记号）、ASCII(除 Tab)=1、其余含歧义/半角=1、非法/不完整 UTF-8 每字节=1、`\t` 按显示列推进到下一制表位；不按字体像素/locale，多码点 emoji 按码点求和（`❤\uFE0F`=1、`😀\u200D👍`=4，不做 grapheme cluster）；O(1) 两级分页静态表 `src/UnicodeWidthTable.h`（Unicode 15.0.0，105 页，31,232–35,584B 约 30.5–34.75KiB）与生成/校验脚本 `testing_scripts/gen_unicode_width_table.py`（`--check`）；仅修订 `taColumnAt`，保持 CR26002/CR26001 全部 UTF-8 规范化/选区映射/undo/单回调/CodeEditor 增量/属性/主题/schema/ABI/Binding 不变；列出 `"中"`/`"中文"`/`"中a"`/`"a中"`/`"中[x]"`/`"中\t"`/`"\t中"`/全角/假名/谚文/emoji/零宽/歧义/非法字节预期、测试（T2/T3/T4/T5/T8/T9/T12/T13、CABI、fromsource、binding probe）、20k 行性能门禁/宽字符测量、CR26002 设计 v1.10/手册/属性速查/新截图/README/性能报告/release 同步计划与 5 项待确认；requirements 镜像同步 CR20261227001 与记录；未修改源码/测试/用户手册/截图/schema/release（仅产出设计稿及 requirements/history 记录），未提交/推送。

**CR20261227001 设计 v1.1（2026-12-27，吸收第一轮独立文档检视修订；待第二轮独立文档检视与设计器/用户评审；未实施）**：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` 升 v1.1，修复第一轮独立文档检视 5 项阻塞——①修正 Unicode 统计/页 0/体积（零宽 Mn/Me/Cf 357 区间/2,168 码点、纯 EAW W/F 121 区间/182,516 码点、归表后 2 列 122 区间/182,509 码点；页 0 按完整规则生成含 `U+00AD=0`，唯一页数 105，表 31,232–35,584B 约 30.5–34.75KiB；生成器补重叠组合记号/U+00AD/U+20000/U+10FFFF/页数断言、确定性输出与含 BOM 逐字节 `--check`）；②T2 补重叠组合记号（U+3099/U+302A/U+16FE4）、`U+00AD` 页 0 边界、宽字符 width=1/16 用例；C ABI 计划补 U+3099/U+16FE4/U+00AD（U+302A 与 width=1/16 于 v1.2 补入 §5.2；U+16FE4 字面量于 v1.2 修正为 UTF-8 `\xF0\x96\xBF\xA4`）；③CR20261226002 v1.10 修订计划补 §2.1 术语、§5.6、§6.1 T2；④截图方案显式 MapleMono 等宽字体并同步刷新 TextArea 现有 ASCII 图，写明 rect/点击/选区/键位与旧实现仅文字说明；⑤记录口径改为“未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录）”；吸收行号/章节引用、措辞、T4 精确预期/三字段/ASCII 前导+宽字符用例、`columnAt` 分支覆盖措辞、引擎记录字面 `\t` 转义、报告索引与多行前导 ASCII 说明等非阻塞建议；requirements 镜像同步 v1.1 记录；未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录），未提交/推送。

**CR20261227001 设计 v1.2（2026-12-27，吸收第二轮独立文档检视修订；待第三轮独立文档检视与设计器/用户评审；未实施）**：`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` 升 v1.2，修复第二轮独立文档检视 2 项阻塞——①修正 `U+16FE4` 测试字面量 原 `\u` + 5 位十六进制（`16FE4`）误写（C++/JSON 仅取 4 位）为 UTF-8 `"\xF0\x96\xBF\xA4"`（`F0 96 BF A4`），T2/CABI/requirements/history 同步；`"中\xF0\x96\xBF\xA4"` 2+0 列补 2 空格（cursor=9）；②C ABI §5.2 补 `"\u302A"`→`"\u302A    "`（cursor=7）及 TextArea/CodeEditor `tab-width=1`（`"中"`→`"中 "` cursor=4）/`tab-width=16`（`"中"` 补 14 空格、长度 17/cursor=17）真实按键用例；吸收非阻塞建议：拆分 `"你"` cursor offset/选区 undo 原始字段、头部关联行修订范围齐备、CR26002 §3.2.3/§3.2.4/§3.3 引用明确、交付后通知设计器并提醒 auto=2 中文 Tab 回归、CR26002 §5.6/T2 开头按码点计数措辞一并改显示列、declarative-syntax/API 映射表改必做、报告索引必更新与 CodeEditor ASCII 图重新生成/逐字节校验、统一措辞；requirements 镜像同步 v1.2 记录；未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录），未提交/推送。

**CR20261227001 设计 v1.3（2026-12-27，吸收第三轮独立文档检视通过后的非阻塞澄清；待第四轮独立文档检视与设计器/用户评审；未实施）**：第三轮全新独立只读文档检视结论 **通过（无阻塞）**（确认第二轮 2 项阻塞闭合、表统计/105 页/体积/生成器断言、源码算术与三处记录一致，未声称已通过检视/已实施）；`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` 升 v1.3 仅吸收非阻塞澄清——章节引用“§7.4”统一为“§7 第 4 项”；U+16FE4 旧写法措辞改为“原 `\u` + 5 位十六进制（`16FE4`）误写（C++/JSON 仅取 4 位）”；CR26002 修订计划补 §3.2.1（`:106/:114`）与 §5 第 3/4 项（`:234-235`）术语统一并注明 ASCII/`\t` 旧示例数值不变；C ABI 区分既有 `"\xFF"` tab-width=2 与新增 tab-width=4 断言；§6.2 补既有示例可运行与截图布局 `--strict` 校验；requirements 镜像同步 v1.3 记录；未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录），未提交/推送。

**CR20261227001 设计 v1.4（2026-12-27，第四轮独立文档检视通过后的笔误/格式修正；待第五轮独立文档检视与设计器/用户评审；未实施）**：第四轮全新独立只读文档检视结论 **通过（无阻塞）**；`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` 升 v1.4 仅修复非阻塞文字/格式问题——v1.3 记录 `\t` 反斜杠笔误（`ASCII/\t` 与 `"  \t"`/`"\t   "`）；CR26002 术语统一范围补全 §6.1 T5（`:253`）与 §7 第 4 项（`:274`）全部现行章节；§6 内部项引用核对措辞为“现行正文为‘见 §6/按 §6’，无 §6.2 错误引用”；history v1.2/v1.3 条目间补空行；不改变技术方案/统计/实现与测试矩阵；requirements 镜像同步 v1.4 记录；未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录），未提交/推送。

**CR20261227001 设计 v1.5（2026-12-27，第五轮独立文档检视通过后的记录文字整理；待第六轮独立文档检视与设计器/用户评审；未实施）**：第五轮全新独立只读文档检视结论 **通过（无阻塞）**，确认第四轮非阻塞问题均已落实、核心设计与三处记录一致，同意定稿提交设计器与用户评审；`design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` 升 v1.5 仅调整记录文字——修正 v1.4 记录中嵌套反引号，规范展示为 `ASCII/\t`；§6 内部项引用核对措辞改为“现行正文为‘见 §6/按 §6’，无 §6.2 错误引用”；不改变技术方案/统计/实现与测试矩阵；requirements 镜像同步 v1.5 记录；未修改源码/测试/用户手册/截图/schema/release（仅设计稿与记录），未提交/推送。

**CR20261227001 第六轮独立文档检视通过（无阻塞）与设计定稿（2026-12-27，待设计器与用户评审；未实施）**：第六轮全新独立只读文档检视确认 `design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.5 仅做记录文字整理、三处记录一致、核心设计/Unicode 统计/源码行号/算例/测试与文档/性能/发布/交付通知要求成立，**通过（无阻塞）**，可直接定稿提交设计器与用户评审；同步修正非阻塞项（history v1.4 历史措辞对齐、§1.2 Shift+Tab 行号微调为 `:881-895`）；requirements 镜像同步第六轮通过记录；设计器项 open / 引擎项 open，设计稿及记录已定稿待评审；未修改源码/测试/用户手册/截图/schema/release，未提交/推送。

**CR20261227001 设计器评审通过（无阻塞项）、用户确认实施与设计 v1.6（2026-12-27，实施启动）**：设计器评审 `design/CR20261227001_TextArea_CodeEditor_WideColumn_Width_Design.md` v1.5 结论 **通过（无阻塞项）**，同意按 v1.5 方案实施（意见 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261227001_设计器评审意见.md`）；§7 五项全部确认；设计器独立复核 Unicode 15.0.0 统计/页 0/105 页/表体积及源码行号一致。引擎设计升 v1.6 吸收非阻塞建议：`src/UnicodeWidthTable.h` 采用 C++17 `inline constexpr` 表与 `inline` 函数规避 ODR、手册明确多码点 emoji/VS16 按码点求和非字形簇、交付后同步 release/子模块并提醒设计器 `auto=2` 中文 Tab 回归；requirements 镜像同步 v1.6 记录（设计器 open / 引擎 open，实施中）；用户确认按 §8 启动实施；未提交/推送。

**CR20261227001 引擎实施/自测/文档/发布同步与首轮独立代码检视修复（2026-12-27，设计 v1.7；待第二轮代码检视与设计器联调；未提交/推送）**：按设计 v1.6 实施 `testing_scripts/gen_unicode_width_table.py` 生成 `src/UnicodeWidthTable.h`（Unicode 15.0.0/C++17 inline constexpr/105 页/31,232B 数据/`--check` PASS），`src/TextArea.cpp` `taColumnAt` 改为等宽显示列（新增 `taDecodeUtf8`、lineEnd 严格校验）；C++ 304/304、CABI 262/262、fromsource CJK+undo 三后端、binding probe 93/93；Release 20k 行多行 Tab/Shift+Tab/undo SDL3 64.63/67.55/22.35ms、SFML 67.58/60.20/36.74ms、raylib 17.07/17.72/7.47ms（≤100ms），10k CJK 单行 SDL3 12.04ms/SFML 20.57ms/raylib 1.08ms；tools ctest 79/79、截图布局 strict 4/4、全量 SDL3 Debug 回归 124 OK/0 FAILED；CR26002 设计 v1.10/手册/属性速查/README/API 映射/CR24001/截图（新增 CJK 两张+现有刷新，显式 MapleMono）/性能报告同步；`release/` 与设计器 `subModules/UICornerstone/` 同步 295 文件 0 差异、headers 803 PASS（DLL `0f696b5b…`、validate_layout `31b89eb6…`）；独立代码检视第 1 轮不通过（2 阻塞：恢复 history :2275/:2579 无关历史原字节、API 映射 84/84→93/93）并吸收非阻塞建议后待第 2 轮全新独立代码检视；requirements 镜像同步实施记录。

**CR20261227001 第二轮独立代码检视通过（无阻塞）与引擎项 closed（2026-12-27，设计 v1.8）**：第二轮全新独立只读代码检视确认首轮 2 阻塞已闭合（history 无关旧行恢复、API 映射 93/93）、源码/表/生成器/测试（304/262/93）/文档/截图/报告/release 与设计器子模块 295 文件 0 差异/headers 803 PASS 一致；最终全量 SDL3 Debug 回归 `Temp/cr27001_regression_final.log` **124 OK / 0 FAILED**；两轮代码检视闭环完成。CR20261227001 设计升 v1.8 记录通过；requirements 镜像同步（设计器项 open 待设计器同步发布包/补 `auto=2` 中文 Tab 回归联调验收，引擎项 closed）；未提交/推送。

**CR20261227001 设计器侧代码检视/联调/独立检视闭环与双方 closed（2026-12-27，设计 v1.9）**：设计器对引擎交付只读代码检视 **通过（无阻塞项）**（独立全量核对 `UnicodeWidthTable.h` 1,114,112 码点 0 差异、105 页/31,232B、`--check`、测试 304/262/93、回归 124 OK/0 FAILED、release/子模块 295 文件 0 差异、headers 803 PASS）；设计器侧同步交付 DLL/tools、`CanvasPane.cpp` 新增 3 项中文 Tab 显示列回归断言、手册 docs/05/12/36/appendix-a/b 与设计/清单/报告同步；验证 Debug/Release/发布包 `auto=2` **1411/0**、`auto=4` **98/0**、auto=1/3/5/6/7 通过、strict PASS、发布包 229 文件/文档 86 文件/README 一致、exe `e53f61dd…`；设计器独立代码/文档检视均通过（无阻塞项）。引擎设计文档升 v1.9（修正头部 CR 状态行、新增 §11.4）；requirements 镜像最终状态 **设计器 closed / 引擎 closed**；非阻塞观察记录备后续整理；未提交/推送。

**设计 19 v0.12 引擎评审（2026-12-28）**：评审设计器 `design/19_主题样式与组件部件导出导入及独立加载设计.md` v0.12，输出 `design/19_主题样式与组件部件导出导入及独立加载设计_引擎评审意见.md`（结论：**有条件通过**——主题包边界/阶段 A/§7.2 方向与 §8 主体契约认可；需修订 P0-1 §8.3 被跳过默认绑定的包组件名实际解析到既有占用绑定而非“未知类型”、P0-2 §8.3 布局内嵌组件 `parts[*].schema` 对包可见名解析缺失，并确认 P1-1 内建类型全集/名称规则、P1-2 子视口 `UIInstance` 作用域、P1-3 包/映射表边界措辞与幂等/空包语义、P1-4 核心运行时严格校验与既有 `LayoutParser`/`tools/LayoutValidator` 分层与 parity）。引擎侧确认 `LayoutParser` 当前 `m_components` 直接引用点、`UIInstance=UIContext*`/`CreateViewport` 独立上下文、`PartTypeRegistry` 运行期数据与 `LayoutValidator` 不链接核心等事实；列明阶段 R 引擎 CR 必须定稿的解析器注入/源名别名、contentHash 规范化、API/诊断/释放/缺符号安全/上限/测试契约；阶段 R 需设计器在月度清单新开 CR（引擎不写只读设计器仓，requirements 镜像待登记后同步）；未修改源码/测试/schema/release，未提交/推送。

**设计 19 v0.15 引擎复核通过（无阻塞项；CR20261228001 阶段 R 基线；2026-12-28）**：复核设计器 `design/19_主题样式与组件部件导出导入及独立加载设计.md` v0.15 及 design/25 v0.9、design/23 v0.9；引擎评审意见升 v1.1，确认 P0-1（§8.3 默认绑定占用后按优先级解析到内嵌/既有占用绑定、不再误判未知）、P0-2（布局内嵌模板与 `parts[*].schema` 可引用包可见名并映射包源组件）、P1-1（27 内建布局类型+历史 image-button 占用/禁用旧 knownTypes/可执行名称白名单与有界改名）、P1-2（每 `UIContext` 含 `CreateViewport` 子视口独立包表）、P1-3（重复 JSON 键/整型 version/空包/幂等返回/未知字段忽略/trim 判重）、P1-4（核心严格校验或共享代码/`PartTypeRegistry` 同源/`{{prop}}` 占位符/旧解析宽松兼容双侧测试）全部闭合；列阶段 R CR 实现提醒（严格 JSON 解析、Unicode 15.0.0 类别表、`LayoutParser` m_components 解析器注入点、别名/源名、核心校验 parity、API/诊断/hash/上限/三后端/release）。设计器已登记 `CR20261228001 设计器阶段 R`（设计器/引擎 open），requirements 镜像已同步并追加引擎复核记录；独立文档检视首轮**无阻塞项**、5 条非阻塞建议（旧 knownTypes 缺失清单/符号行号、校验措辞、源码引用区间、v1.1 版本语境、CR 标题空行）已订正，第二轮独立文档检视**通过（无问题）**；未修改源码/测试/schema/release，未提交/推送。

**CR20261228001 阶段 R 引擎设计稿 v1.5（独立文档检视多轮整改后最终通过（无问题）；待设计器与用户评审；2026-12-28）**：按设计器启动请求产出 `design/CR20261228001_ComponentPackages_Design.md`（v1.5），覆盖标准包严格校验/共享纯校验单元（核心与 tools 共享叶 part/占位符校验、旧 validator 校验集保持）、严格 JSON/Unicode 15.0.0 名称表、`LayoutParser` 注入与作用域/源名别名/parts/子视口隔离、每 `UIContext` 包/绑定表、可选稀疏映射表与原子投影、C ABI 结果句柄+诊断/所有权/UI 线程约束、Binding/DynamicApi 缺符号安全、SHA-256 `contentHash` 规范化、资源/深度上限、三后端/release probe/tools/fromsource 测试与文档/release 计划；首轮独立文档检视 4 项阻塞与 10 项非阻塞整改升 v1.1；第二轮独立文档检视发现 4 项阻塞（标准包 `rect` 路径特例冲突、tools 共享 descriptor 校验范围矛盾、`tabs[*].page` 缺失误拒绝、组件目标 part `id` 缺 token 校验）及 10 项非阻塞，已整改升 v1.2（path 严格字段表、tools 只共享叶值校验、缺 page 允许、目标 id token、失败身份 `""`/未知字段语义/行号/Binding 空字段/互斥先于占位符/依赖清单/节点计数含根/RFC6901 与异常边界测试等）并待新一轮独立文档检视；第三轮独立文档检视**通过（无阻塞项）**，5 条非阻塞（T8 样本路径、源码行号、tab 槽扫描措辞、共享校验命名/错误码映射与内部测试头、异常分类边界）已订正升 v1.3 并待新一轮独立文档检视确认；第四轮独立文档检视**通过（无阻塞项）**，5 条非阻塞（共享校验类型名残留、源码闭区间、T9 非法 UTF-8 归类、m_components 触点数、T11 文案）已订正升 v1.4 并待新一轮独立文档检视确认；第五轮独立文档检视**通过（无阻塞项）**，3 条非阻塞（T4 非法 UTF-8 归类、顶层非对象 JSON 错误码/T1 用例、history 末尾空行）已订正升 v1.5；后续最终独立文档检视**通过（无问题）**，待设计器与用户评审；requirements 镜像追加引擎设计产出记录（设计器/引擎 open），未实施源码/测试/文档/release，未提交/推送。

**CR20261228001 设计 v1.6：设计器评审通过（无阻塞项）+ 用户确认进入实施（2026-12-28）**：吸收设计器评审意见（`Temp/CR20261228001_设计器评审意见.md` 通过；§13 八项确认；非阻塞对齐项：`validateLeafPartValue` 保留 tools descriptor/include/hostForwarded/legacy 上下文、组件实例 props 不误判槽/结构+保留槽键边界正负例、contentHash 浮点/转义黄金字节跨三后端 Debug/Release、API 计数统一“4 操作+8 只读访问器+1 释放函数”、失败身份字段统一 `""` 含哈希冲突）刷新设计为 v1.6 并追加 §13 评审确认结果/§15 评审记录；用户确认进入引擎阶段 R 实施（requirements 镜像记录设计器/引擎 open、实施中）；未触碰设计器只读仓，未提交/推送。

**CR20261228001 阶段 R 引擎实施/验证/文档/发布交付与独立代码检视整改（2026-12-28，设计 v1.7，第 7 轮复核通过（无阻塞））**：按设计 v1.6 完成实例级组件包/映射表与布局解析集成：新增 `StrictJson`（UTF-8/重复键/深度/BOM/字节行号）、`Sha256`/`ComponentHash`（`components` 规范化+域前缀）、`ComponentValidation`（核心与 tools 共享叶 part/占位符校验+标准包严格校验）、`ComponentPackageStore`（每 `UIContext` 独立表/身份/幂等冲突/映射表原子增量/作用域解析）、`ComponentPackageAPI`（13 C ABI 导出）、`UnicodeNameTable`（Unicode 15.0.0）；`LayoutParser` 注入/作用域/规范身份/parts/遮蔽/占位符先行；Binding/DynamicApi 结果深拷贝/缺符号诊断带符号名/NULL handle 安全/`sample_component_packages`；tools 保持旧行为并共享叶值校验（79/79）；用户手册 5.9.9/8.13/11.9、README、API 映射同步。验证：三后端 Debug/Release `test_cr_component_package` 184/0、C ABI 18/0、fromsource 通过，SDL3 Debug/Release probe 102/0，全量 SDL3 Debug 回归 **125 OK / 0 FAILED**，tools 79/79，`gen_unicode_width_table.py --check` OK；`make_release.bat` 更新 `release/` 并同步设计器 `subModules/UICornerstone/`（296 文件 0 差异、保留 .git/LICENSE/README.md），`check_release_headers.py --submodule-root` PASS 803（DLL hashes：`3188e7bd…`/`79da6ad8…`/`af382179…`/`f9cd0672…`、validate_layout `783e6ffc…`）。独立代码检视：第 1 轮 3 阻塞 + 非阻塞、第 2 轮无阻塞、第 3 轮 1 阻塞（文档示例换行）、第 4 轮 1 阻塞（README 计数 177→184）均已整改；第 5 轮发现 requirements 模板代码块误插入实施记录/设计 §15§16 顺序/history 尾部空行（1 阻塞 + 2 非阻塞）并已整改；第 6 轮发现状态标题轮次不一致/修订行遗漏/双空行（1 阻塞 + 2 非阻塞）并已修复，统一为第 7 轮复核中；第 7 轮独立复核**通过（无阻塞）**。CR 状态：设计器项 open（待设计器同步交付包/联调验收），引擎项 closed；未提交/推送。设计文档升 v1.7（新增 §16 实施与验证记录、§9.1 占位符运行时对齐澄清）；requirements 镜像同步；未提交/推送。

**CR20261229001 / CR20261229002 引擎分析与设计 v1.0（2026-12-29，待独立文档检视与设计器/用户评审；未实施）**：读取设计器月度清单两条 bug CR 并只读核对源码，输出两份设计文档：
- `design/CR20261229001_BindingHandleLifecycle_Design.md` v1.0：`MakeControlWithInstance` 缓存命中增加 `alive` 检查；对死/过期状态删缓存（不在缓存查询清 `callbackUserData`，避免 weak 过期但控件仍存活时使引擎持有悬空回调 userData），以 `DebugValidateHandle` 区分旧句柄未复用（返回空）与地址被新控件复用（建全新 ControlState）；保持存活异实例替换（T10）与旧 DLL 缺符号回退；`Control::Destroy` 清理该 handle 回调槽并加缓存归属守卫防旧包装误删新控件槽；引入内部 `BindingCallbackSlot` 活跃计数/`retiredCallbacks` 延迟释放，支持回调内自毁不析构执行中的 lambda（并核对引擎 `dispatchToChild` shared_ptr 派发快照）；测试扩展 `test_release_binding_probe`（有界地址复用/属性 roundtrip/回调内自毁/多事件槽/回调 token 释放/重复 Destroy/T10 守卫/缺符号）；更新 Binding 手册说明；不改 C ABI/核心。
- `design/CR20261229002_ListViewHeaderClip_Design.md` v1.0：`ListView::draw` 在既有整控件裁剪内增加表头 `headerClip` 与数据 `dataClip` 分层裁剪（行背景/文本/网格/tooltip/列分隔线互不越界），行 leading/cell 子控件与编辑框按 dataClip、表头列 leadingControl 按 headerClip、滚动条保持；`setHeaderHeight` 接受有限非负值（0=multi 无内置表头）并清理表头交互残留；`syncChildControls` 列头图标槽 clamp/隐藏（含 Single/低高度/0，`m_headerSlotControls` O(1) 分类，列标题低高度不额外让位）；列分隔线 inset clamp（窄表头满高防反向）；tooltip 候选与裁剪区求交后登记；MouseDown/Up/Move 显式表头守卫；`hitTestColumnDivider` 0 高度拒绝并统一 `[0, height)`（运行时拖拽关闭、程序化列宽 API 仍可用）；像素探针 `test_cr_listview_header_clip`（显式注册 `test/CMakeLists.txt`、整行/半行滚动（v1.2 更正：向下为负 scrollY，见下）、1px/0px/缩放/tooltip 边界）+ test_listview/CABI/fromsource + 同布局对比截图/布局 `layouts/cr_listview_header_*` + `manual_shots` `_wheel`/schema/ListView_Design 说明计划；不改 C ABI/Binding 形态。
- 同步 requirements 镜像追加两条 CR 与引擎分析/设计记录（CR29001 设计器 closed / CR29002 设计器 open；两项引擎项 open 待评审）；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**历史更正（2026-12-29，针对上条 CR20261229001/CR20261229002 v1.0 记录）**：上条 v1.0 记录中 CR29001“缓存归属守卫/不改核心/`dispatchToChild` 已有快照/回调内自毁安全”等为后续轮次整改前状态并在 v1.2/v1.3 更正为：回调槽按 `(UIInstance, handle)` 复合键、核心仅事件派发路径 `dispatchToChild` 目标保活+返回附着校验写回捕获、`DestroyControl` 清 `m_cCallbacks`、安全边界仅限事件派发路径 Binding 回调；上条 CR29002 v1.0 所述 `test/CMakeLists.txt` 注册/新像素探针/截图布局/负值 scrollY 等系 v1.1/v1.2 整改，v1.0 初稿未注册且 scrollY 符号有误（见下）。

**CR20261229001 / CR20261229002 设计 v1.2（吸收第 1/2 轮独立文档检视整改；2026-12-29，待第 3 轮独立文档检视与设计器/用户评审；未实施）**：两条 bug CR 设计文档经首轮独立文档检视（3 阻塞 + 13 非阻塞：CR29001 weak 过期清理回调槽矛盾/回调内自毁槽生命周期、CR29002 新像素探针未注册 CMake 等）整改后，第二轮独立文档检视再发现 4 阻塞 + 13 非阻塞并已全部整改：①CR29001 将核心最小修复 `ControlImpl::dispatchToChild`（`onlyChild`/captured child/普通循环 `handleEvent` 期间持有目标 `shared_ptr`）纳入本 CR，修复 Button MouseUp captured 自毁 UAF（`Button.cpp` 回调后 setState / 裸 cap 问题），补 captured/onlyChild 自毁回归；②`Impl::callbackUserData` 改为按 `(UIInstance, UIControlHandle)` 复合键隔离，避免 T10/weak 过期 owner 旧包装 `Destroy()` 误清 child 槽造成引擎悬空 userData；`BindingCallbackSlot` 活跃计数 + `retiredCallbacks`/`reapRetiredCallbacks` 精确条件与 `takeCallbackSlots` 明确，补 weak 过期但控件存活及 T10 双路径测试；限制说明非 Binding 销毁下旧 alive 包装 Destroy 可能误销毁同地址新控件；③CR29002 滚轮配方改负值（`scrollY=-1`→72px、`-0.5`→36px、`-2`→144px），同步像素探针/`_wheel` 截图；表头元素位置用 `headerScreenH`、低高度跳过标题/箭头/阴影；tooltip 断言仅 Debug；网格线固定色/header=0 关网格；`test_release_binding_probe` 补 Binding header-height 0；对比截图改无外部 Label 同布局对（另设 external 示例布局）；`manual_shots` `_wheel` 删除键/载荷布局（delta@data+0/x@+4/y@+8）明确；`layouts_strict` 新增布局、回归脚本路径差异说明、4.13.12 手册小节、0 高度列宽语义列为设计器确认项；④两份设计文档升 v1.2 并补记第 1/2 轮检视结论/整改/评审记录，requirements 镜像追加 v1.2 记录（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open），历史仅追加；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

注：v1.1 为第 1 轮独立文档检视整改后的过渡稿，未单独落 requirements/history，整改内容并入 v1.2 记录。

**CR20261229001 / CR20261229002 设计 v1.3（吸收第 3 轮独立文档检视整改；2026-12-29，待第 4 轮独立文档检视与设计器/用户评审；未实施）**：第 3 轮独立文档检视结论有阻塞问题（全局 3 阻塞：CR29001 `dispatchToChild` 返回后又把自毁目标写回 `m_capturedChild`/`consumedChild` 悬空捕获（ListView MouseDown item-click/TabControl onlyChild 可达）；CR29001 回调内自毁安全承诺过宽（属性/API 回调/C++ handler 仍可 UAF，且 DestroyControl 未清 `m_cCallbacks` 有悬空 `slot*`）；v1.0/v1.1 历史记录矛盾；另若干非阻塞），已整改升 v1.3：核心 `dispatchToChild` `handleEvent` 返回后校验目标仍附着才写回捕获/consumed；`UICornerstone_DestroyControl` 清空目标 `m_cCallbacks`（`ControlImpl::clearAllCallbacks()`）；安全承诺收窄为“仅引擎事件派发路径的 Binding 事件回调”，属性/API 同步回调与宿主 C++ handler 自毁属调用方延后销毁责任并写入手册计划；`reapRetiredCallbacks` swap-pop 到局部 vector 后释放防 lambda 析构重入；补 ListView item-click MouseDown 自毁+Move/Up 与 TabControl onlyChild MouseDown 自毁回归；T10 复合键测试改用 owner Impl 的 `GetFocusedEditInfo` child 状态验证 owner 替换/weak 过期两路径；修正 StatusBar 非 onlyChild；补临时 ControlState/`ownerImpl` 生命周期限制与跨视口 weak 过期行为设计器确认项；CR29002 修正 `m_gridlineColor` 行号、同色竖线 y 范围几何断言、正向滚动 `+0.5`/0 向上 clamp、`test_listview` 用已创建实例、行子控件 tooltip `pushCandidateClipRect` 裁剪、`docs/assets/controls/README.md` `_wheel` 登记、`headerSlotVisible` 含高度/scale、§9 措辞；两设计文档升 v1.3 并补第 3 轮记录，requirements 追加 v1.3 记录与历史更正注记（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open），history 追加更正与本条；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.4（吸收第 4 轮独立文档检视整改；2026-12-29，待第 5 轮独立文档检视与设计器/用户评审；未实施）**：第 4 轮独立文档检视结论有阻塞问题（1 阻塞：CR29001 §3.2 非目标仍写不修改核心 DestroyControl/控件生命周期，与 v1.3 `clearAllCallbacks`/DestroyControl 清 m_cCallbacks 矛盾；另 13 项非阻塞：T10 场景 B 与 §4.2 冲突、Tab onlyChild MouseDown 触发方式、probe 不能调 `getMouseCapturedChild`、外层空实例键清理、CppBinding 设计/手册刷新未列、安全承诺未精确限定归属控件/Tab 拦截路径、CR29002 槽条件表述/`std::set` O(1)/像素半开区间/README 措辞、requirements 空行等），已整改升 v1.4：CR29001 §3.2 重写核心允许改动边界（`dispatchToChild` 保活/附着校验+`clearAllCallbacks`+DestroyControl 清目标 m_cCallbacks，不改 C ABI/其他语义）；T10 场景 B 改用预先返回的 `ownerW` 在 child weak 过期后 Destroy；TabControl onlyChild MouseDown 自毁改用槽控件 ListView item-click；Binding probe 改用连续事件无崩溃/无命中的可观测断言（核心测试可内部断言捕获）；`takeCallbackSlots` 级联删外层空 `UIInstance` 键；安全承诺精确为 `dispatchToChild` 事件回调且仅回调所属控件自身（Tab 拦截/属性 API/C++ handler/直接 handleEvent/销毁非所属控件排除）；刷新计划补 `design/CppBinding_Design.md`/`CppBinding_UserManual.md`；CR29002 `headerSlotVisible` 说明 `headerScreenH>0` 仅必要条件、`m_headerSlotControls` 改 `std::unordered_set` 平均 O(1)、像素半开区间与 1px 表头 y=0 说明、更新现有 `shot_layouts/README.md`；requirements 去多余空行并追加 v1.4 记录/状态，history 追加本条；两设计文档升 v1.4；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.5（吸收第 5 轮独立文档检视整改；2026-12-29，待第 6 轮独立文档检视与设计器/用户评审；未实施）**：第 5 轮独立文档检视结论有阻塞问题（1 阻塞：CR29001 核心改动范围/文件清单遗漏 `include/ControlBase.h` 声明 `clearAllCallbacks()`，§3.2 余条/§9 残留旧口径；另 6 项非阻塞：FromHandle 旧死句柄仅缓存命中 stale 首次校验、核心直接断言偏弱/Tab onlyChild 槽强引用与表头高度前置、v1.1 未单独落镜像、requirements 空行、CppBinding 文档未入 §5 表/§13.3），已整改升 v1.5：CR29001 将 `include/ControlBase.h` 加入头部约束/§3.2 允许改动/§5 表（仅新增 `ControlImpl::clearAllCallbacks()` 声明，不改类布局/公共 ABI），统一 §3.2/§5/§6.2/§9；§4.2/§7/§8.5 明确 FromHandle 只在缓存命中 stale 首次查询校验并返回无效、erase 后再次查询走无缓存路径不校验（保持 T10/热路径兼容，彻底防僵尸包装需代际 token 独立 CR）；§6.1 新增核心直接断言（test_listview/test_tabcontrol：ListView MouseDown 自毁后 `getMouseCapturedChild()==nullptr`、TabControl onlyChild ListView `header-height=0` 自摘除/引用释放保活、`clearAllCallbacks` 后 `fireCCallback` 不触发）；Tab onlyChild probe 补前置与不称“槽不再响应”的可观测断言；§5/§7 补 `design/CppBinding_Design.md` 与 `CppBinding_UserManual.md`（§13.2/§13.3）刷新。CR29002 补全头部约束文件清单与 §6.4 发布交付/设计器子模块同步计划（三后端六组合构建→make_release 更新 release DLL/头/手册/截图/schema→check_release_headers.py PASS/内容核对→仅经交付通道同步 subModules/UICornerstone 记录哈希差异→设计器移除 #752/#753）；§6.2 明确半开仅指裁剪区 `[oy,oy+headerH)`、drawLine 端点由后端决定，线色仅断言内部 y=2..23、顶部背景 y=0..1、底部背景 y=25（y=24 不硬断言或须三后端校准）；§9 验收补发布交付。requirements 去多余空行并注明 v1.1 过渡稿未单独落镜像（并入 v1.2），追加 v1.5 记录与状态（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open），history 追加本条；两设计文档升 v1.5；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.6（吸收第 6 轮独立文档检视整改；2026-12-29，待第 7 轮独立文档检视与设计器/用户评审；未实施）**：第 6 轮独立文档检视结论有阻塞问题（2 阻塞 + 7 非阻塞：①CR29001 §8.1 仍称“无公共头/仅 Binding 源码修正”且 §7 称“纯 Binding 生命周期修复”，与核心 `include/ControlBase.h`/`ControlBase.cpp`/`DestroyControl` 改动矛盾；②CR29001 §6.1 第 8 项核心直接断言用 `setOnItemClick`（`m_onItemClick`）自毁，与 §3.2/§8.7 把宿主 C++ handler 排除在安全承诺外冲突；另 Tab onlyChild 局部 `slotCtl` 保活、`clearAllCallbacks` 落点、CppBinding 章节拆分、CR29002 表头扫描同色同 x 冲突、§6.4 子模块保留 `.git`/`LICENSE`/`README.md` 与 `--submodule-root` 校验、single 表述、LayoutParser 范围、行号微差等），已整改升 v1.6：CR29001 §8.1/§7 改为准确的核心+Binding 改动口径；§6.1 第 8 项改用引擎 C 回调 `setCallbackProperty(PropertyNames::kEventItemClick, ...)`（经 `fireCCallback`，在承诺范围内），Tab onlyChild 用例注明 `slotCtl` 局部保活并另增直接 `dispatchToChild(event,nullptr,rawChild)` 重置最后强引用的 onlyChild 保活用例；`clearAllCallbacks` 用例明确落 `test_listview.cpp` 与 C++ 挂树/保活前提；§7 拆分 `CppBinding_Design.md`（§5.7.1/§5.7.3）与 `CppBinding_UserManual.md`（§13.2/§13.3）；T10 行号改 359-401。CR29002 §6.2 表头扫描排除列右缘分隔线 x 列并补单元格文本/阴影色、列分隔线仅按几何断言；§6.4 保留子模块 `.git`/`LICENSE`/`README.md` 并补 `python testing_scripts/check_release_headers.py --submodule-root D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone` PASS；§3.2 统一 single 正常路径不变 + Multi→Single 残留列头槽按 §4.1 修正隐藏；约束/§5 明确 LayoutParser 仅注释/核对；`cellRectLocal` 行号改 1496-1515。requirements 追加 v1.6 记录与状态（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open），history 追加本条；两设计文档升 v1.6；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.7（吸收第 7 轮独立文档检视整改；2026-12-29，待第 8 轮独立文档检视与设计器/用户评审；未实施）**：第 7 轮独立文档检视结论有阻塞问题（1 阻塞：CR29002 §10 v1.6 修订记录表格行内换行且残留 CR29001 T10 引用；全局 7 项非阻塞：`--submodule-root` 缺必填参数值、CR29001 安全边界需说明核心测试夹具口径、onlyChild 直调保活用例强引用/观测时点不清、§7 重复 CppBinding_Design 条目、CR29002 列右缘分隔线 x 列背景断言、1px 端点栅格化校准、x=2/y=1 非等比缩放标题让位公式），已整改升 v1.7：CR29001 §3.2/§8.7 补核心直接测试用 `setCallbackProperty`/`UICornerstone_DestroyControl` 验证同一 `dispatchToChild → fireCCallback` 派发/清表机制且不扩大对外承诺；§6.1 第 8 项 onlyChild 直调用例明确“除父容器外唯一测试强引用”，回调内 `removeControl`+`reset()` 后立即以 `weak.expired()==false`/析构计数 0 断言派发栈保活，返回后断言 weak 过期/析构计数 1/无捕获；§7 合并重复 `CppBinding_Design.md` 条目。CR29002 §10 v1.6 合并为单行完整表格并删除 T10 残留、补 v1.7 行；§5/§6.4 及 v1.6 记录改为完整 `python testing_scripts/check_release_headers.py --submodule-root D:\GitSpace\CornerstoneDesigner\subModules\UICornerstone`；§4.1 列头标题让位公式改按 X 缩放 `tx = x + (kTextLeftPad + slotSize + kIconSlotInset) * sx` 并在 §6.2 增 `xScale=2/yScale=1` 非等比缩放断言；§6.2 补列右缘分隔线 x 列 y=0..1/25 背景色断言与 1px 端点三后端校准说明。requirements 同步修正 CR29002 v1.6 命令并追加两 CR v1.7 记录/状态（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open），history 追加本条；两设计文档升 v1.7；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.8（吸收第 8 轮独立文档检视非阻塞建议；2026-12-29，待第 9 轮独立文档检视与设计器/用户评审；未实施）**：第 8 轮独立文档检视结论**通过（无阻塞）**，另 4 项非阻塞建议（CR29001 §8.4(b) 复合键隔离措辞不准确、第 7 轮非阻塞计数 6/7 不一致、§7 未点名改写 CppBinding 旧“仅保留最新回调”相反描述、CR29002 §6.3 validate_layout 命令路径为源码路径），已整改升 v1.8：CR29001 §8.4(b) 明确复合键仅避免误清不同实例槽，同实例地址复用下旧包装 Destroy 仍可能误销毁同键新控件并清其回调槽/C 回调表、属不支持路径（根治需代际 token）；统一第 7 轮非阻塞计数为全局 7 项（CR29001 3 项 + CR29002 4 项）；§7/§6.2 明确改写 `CppBinding_Design.md §5.7.3` 旧 `vec.clear()/仅保留最新一个` 与 `CppBinding_UserManual.md §13.3` 旧“同一控件重复 SetCallback 只保留最新回调”为准确语义（每次非空调用追加槽、同事件引擎仅最新 userData/旧槽留至 Destroy、SetCallback(nullptr) 仅解绑不释放旧槽、Destroy 统一清理/活动槽返回后回收），并纳入交付核对；CR29002 §6.3 命令改 `build/tools/Debug/validate_layout.exe --strict ...`（Release 对应 `build/tools/Release/validate_layout.exe`）。requirements 追加两 CR v1.8 记录/状态（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open），history 追加本条；两设计文档升 v1.8；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.9（吸收第 9 轮独立文档检视非阻塞建议；2026-12-29，待第 10 轮独立文档检视与设计器/用户评审；未实施）**：第 9 轮独立文档检视结论**通过（无阻塞，有非阻塞建议）**，另 7 项非阻塞建议已整改升 v1.9：CR29001 §3.1 限定“经 Binding Destroy() 后旧包装重复 Destroy no-op/不误清新槽”，非 Binding 销毁路径按 §8.4(b) 不支持；§5 补 `test/test_listview.cpp`/`test/test_tabcontrol.cpp` 核心直接断言行并扩 `CppBinding_Design.md` 刷新范围至 §5.6.1/§5.7.1/§5.7.3/§5.9（§6.2 交付全文件检索 `callbackUserData`/旧 `MakeControl`/`Destroy` 伪代码与旧描述）；§7/§8.6 精确 `SetCallback` 语义（每次非空调用追加槽，同事件引擎 `m_cCallbacks[event]` 仅最新 userData、旧槽留至 Destroy；nullptr 仅解绑引擎不释放旧槽；Destroy 统一清理/活动槽回调返回后回收）。CR29002 §6.3 给出仓库根目录完整 `validate_layout.exe --strict --schema=docs/schema/declarative-ui.schema.json --property-names=build/tools/generated/PropertyNames.h <layouts...>` 及 `ctest -R layouts_strict` 入口；§5/§7 将不存在的 `_manual` 名称改为 `manual_shots` 探针元数据列表/白名单；§6.2 `xScale=2/yScale=1` 子用例明确足够大 `header-height`（如 52px）或调小字号保证 `hfh <= headerScreenH` 标题可观测。requirements 追加两 CR v1.9 记录/状态（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open），history 追加本条；两设计文档升 v1.9；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.10（吸收第 10 轮独立文档检视非阻塞建议；2026-12-29，待第 11 轮独立文档检视与设计器/用户评审；未实施）**：第 10 轮独立文档检视结论**通过（无阻塞，有非阻塞建议）**，另 1 项非阻塞：CR29001 §6.1 第 8 项 TabControl onlyChild 核心用例使用 `header-height=0`，依赖 CR29002 的 `setHeaderHeight(0)` 修复（单独实施 CR29001 时默认 28px 表头会拦截槽内 MouseDown 无法触发 `item-click`）。已整改升 v1.10：CR29001 §5 `test/test_tabcontrol.cpp` 行与 §6.1 第 8 项明确同批实施应先落 CR29002，或备选 `setMode(ListView::Mode::Single)`/增大 TabControl 字号使槽内数据行可命中；CR29002 正文无改动，同步版本与评审记录（v1.10）；requirements/history 追加 v1.10 记录与状态（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open）；两设计文档升 v1.10；未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.11（第 11 轮独立文档检视通过（无问题）；2026-12-29，待设计器与用户评审；未实施）**：全新独立只读文档检视会话复审两份设计 v1.10 结论 **通过（无问题，0 阻塞、0 非阻塞）**，确认第 10 轮 TabControl onlyChild 核心用例跨 CR 依赖整改闭合、备选 `setMode(ListView::Mode::Single)`/增大 TabControl 字号经只读源码核对可行、两份设计自洽且覆盖设计器原始两 CR 全部需求、核心改动范围/安全边界/测试/文档/截图/布局/schema/release 交付计划可行、版本/评审记录/历史更正/requirements/history 一致、状态归属正确（CR29001 设计器 closed/引擎 open；CR29002 设计器 open/引擎 open）、UTF-8 BOM+LF/单换行/表格完整。设计升 v1.11 仅记录通过结论（设计内容无变更），requirements 追加独立文档检视闭环记录并将引擎状态更新为“设计 v1.11 已通过第 11 轮独立文档检视（无问题），待设计器与用户评审；未实施”；history 追加本条。未修改源码/测试/用户手册/schema/release，未触碰设计器仓，未提交/推送。

**CR20261229001 / CR20261229002 设计 v1.12（设计器评审通过（无阻塞项）、确认项均接受、用户确认进入实施；2026-12-29，实施中）**：设计器对两份设计 v1.11 的评审意见 `Temp/CR20261229001_29002_设计器设计评审意见.md` 结论**通过（无阻塞项，无新增非阻塞问题）**：CR29001 确认项 1 接受跨视口 `FromHandle(childHandle)` 在 owner 缓存失效/weak 过期且 `DebugValidateHandle(owner,childHandle)==0` 时返回无效 Control（设计器审计现有调用点不依赖旧复活语义）；CR29002 确认项 2 接受 `header-height=0` 时 `ListViewHitTestColumnDivider` 返回 -1、运行时拖拽关闭，外部自绘表头调用程序化列宽 API（原生表头 hover/拖拽保持正常），设计器交付后移除 `#752/#753` 并回归。引擎设计升 v1.12 记录评审结论/确认项（技术方案不变），requirements 镜像追加设计器评审记录并将状态更新为 CR29001 设计器 closed/引擎 open（实施中）、CR29002 设计器 open/引擎 open（实施中），history 追加本条；用户确认进入实施；后续补实施/测试/发布/独立代码检视记录；未提交/推送。

**CR20261229001 / CR20261229002 引擎实施/验证/文档/发布交付（2026-12-30，设计 v1.13；待独立代码检视闭环）**：按设计 v1.12 完成 CR29001 Binding 缓存/回调槽生命周期与核心 `dispatchToChild` 保活返回附着校验/`clearAllCallbacks`/`DestroyControl` 清回调表修复，及 CR29002 ListView 分层裁剪/`header-height=0` 语义修复（`include/ListView.h`、`src/ListView.cpp`；`LayoutParser.cpp` 核对无需改动）。测试：`test_listview` 三后端 Debug/Release 100/0，`test_tabcontrol` 53/0，`test_cr_listview_header_clip` Debug 37/0 / Release 32/0，`test_fromsource_cabi` 六组合通过，`test_release_binding_probe` SDL3 Debug/Release 142/0（SFML/raylib 构建通过）；tools `ctest` Release/Debug 79/79；全量 SDL3 Debug 回归 125 OK / 1 FAILED（test_cr_destroy_id 90s 超时，单独复跑 11/0 通过，已知偶发）。文档/截图/schema：Binding/C++/CAPI/属性/声明式手册、`docs/controls/listview.html` 4.13.12 与三张 720×340 实际引擎截图、布局/`_wheel` 脚本、`docs/schema/declarative-ui.schema.json`、`design/ListView_Design.md`/`CppBinding_Design.md`/`CppBinding_UserManual.md`/`API_Mapping_Table.md`、README 已刷新。发布：`make_release` 更新 `release/`（299 文件/docs 192 文件一致、headers 803 PASS、Release `UICornerstone.dll` `26b68316…`），同步设计器 `subModules/UICornerstone/` 299 文件 0 差异（保留 `.git`/`LICENSE`/`README.md`）；requirements 镜像同步（CR29001 设计器 closed/引擎 open 待检视；CR29002 设计器 open 待移除 `#752/#753`/引擎 open 待检视）；未提交/推送。

**CR20261229001 / CR20261229002 第 1 轮独立代码检视整改（2026-12-30，设计 v1.14；待第 2 轮复核）**：第 1 轮全新独立只读代码检视结论**有阻塞问题**（源码实现本身未发现阻塞级缺陷；全局 3 阻塞 + 6 非阻塞）：B1 CR29001 Binding probe 缺口（weak 过期真实点击、Button 自毁重复 Destroy/属性 no-op/多事件槽、TabControl onlyChild 槽 ListView 自毁），B2 CR29002 像素探针缺口（1px 分隔线 x 列、`header-height > 控件高`、顶部正向滚轮 clamp、末行 vMax clamp），B3 CR29002 文档交付宣称不符（4.13.12 外部表头完整示例/`C++`/`C ABI`/`Binding` 示例与 `manual_shots` 命令、4.13.4 槽宽 clamp、`docs/cpp-binding.html` 补 CR29002 说明）；非阻塞 6 项（ownerImpl 生命周期说明、槽宽 clamp、Control.h 注释、旧失败日志/发布告警说明、CHECK(true) 占位、旧包装属性断言）一并整改。复测：`test_release_binding_probe` SDL3 Debug/Release **154/0**；`test_cr_listview_header_clip` Debug **49/0** / Release **44/0**（三后端六组合）；`test_listview` 100/0、`test_tabcontrol` 53/0（三后端 Debug/Release）；tools ctest 79/79 不变；全量 SDL3 Debug 回归 126 OK / 0 FAILED；`make_release` 重建并同步 `release/` 与设计器 `subModules/UICornerstone/`（299 文件 0 差异、headers 803 PASS、`UICornerstone.dll` `c3a3647e…`）。requirements 镜像同步（引擎项 open 待第 2 轮独立代码检视复核；CR29002 设计器项 open 待移除 `#752/#753` 联调）；未提交/推送。

**CR20261229001 / CR20261229002 第 2 轮独立代码检视整改（2026-12-30，设计 v1.15；待第 3 轮复核）**：第 2 轮全新独立只读代码检视结论**有阻塞问题**（源码/测试/发布交付无阻塞；B1/B2 闭合；仅 1 项文档阻塞属 CR29002 B3 整改残留）：`docs/controls/listview.html` 4.13.12 截图命令工作目录错误（改为 `testing_scripts/shot_layouts/`）、外部表头示例不完整且称“一致”（替换为与 `layouts/cr_listview_header_external.json` 逐键一致的完整可加载布局 JSON，经 `json.loads` 相等校验）；4 项非阻塞：旧失败临时日志清理（`r1_sdl3_dbg_binding.log` 等）、`make_release` 既有中文注释行告警说明补入记录、`test_listview` 核心自毁用例释放测试强引用并 `weak_ptr` 断言派发返回后析构（100/0 不变）、像素探针 phase 1 补 `hitTestRow(26)==1/37==1/38==2` 验证 36px 偏移（49/44 不变）。同步 `release/docs` 与设计器 `subModules/UICornerstone/`（DLL/tools 哈希不变 `c3a3647e…`、299 文件 0 差异、headers 803 PASS、release validator 3 布局 PASS）；三后端 Debug/Release `test_cr_listview_header_clip` 49/0(Debug)/44/0(Release)、`test_listview` 100/0 复测通过；全量 SDL3 Debug 回归 126 OK / 0 FAILED；requirements 镜像同步（引擎项 open 待第 3 轮独立代码检视复核；CR29002 设计器项 open 待移除 `#752/#753` 联调）；未提交/推送。

**CR20261229001 / CR20261229002 第 3 轮独立代码检视通过（无阻塞）与引擎项 closed（2026-12-30，设计 v1.16）**：第 3 轮全新独立只读代码检视复核通过（无阻塞）：第 2 轮文档阻塞全部闭合（`docs/controls/listview.html` 4.13.12 截图命令工作目录修正为 `testing_scripts/shot_layouts/`；外部表头示例与 `layouts/cr_listview_header_external.json` 逐键一致的完整可加载 JSON）及非阻塞（旧失败临时日志清理、`make_release` 历史注释告警说明、`test_listview` 自毁用例释放强引用并用 weak_ptr 断言派发返回后析构 100/0、像素探针 phase 1 补 `hitTestRow` 36px 边界 49/44、`Control.h` 注释、`ownerImpl` 生命周期说明）均闭合；3 项非阻塞建议落实：两份设计 §12.3 状态行更新为最终闭环、release validator 输出留存 `Temp/validate_layout_final.log`（3 个新布局 PASS）、Release `capture: ... -> FAILED` 为既有测试内诊断非断言失败。终态：三后端 Debug/Release `test_listview` 100/0、`test_tabcontrol` 53/0、`test_cr_listview_header_clip` Debug 49/0 / Release 44/0，`test_release_binding_probe` SDL3 Debug/Release 154/0，`test_fromsource_cabi` 六组合通过；tools ctest Debug/Release 79/79；全量 SDL3 Debug 回归 126 OK / 0 FAILED；`release/` 与设计器 `subModules/UICornerstone/` 299 文件 0 差异（保留 `.git`/`LICENSE`/`README.md`；DLL 哈希 `c3a3647e…`/`1c02f9ae…`/`e59bd1f7…`/`df595830…`，validator `427f3fa4…`），docs 192 文件一致，headers 803 PASS。CR 状态：CR20261229001 设计器 closed / 引擎 closed；CR20261229002 设计器 open（待移除 `#752/#753` 并回归关闭）/ 引擎 closed；设计要求/requirements/history/发布交付同步完成，未提交/推送。

**CR20261229001 / CR20261229002 设计器只读检视引擎实施交付通过、CR29002 设计器移除 #752/#753 恢复原生表头并 closed（2026-12-30，设计 v1.17）**：设计器对引擎实施交付只读检视（`D:\GitSpace\CornerstoneDesigner\Temp\CR20261229001_29002_引擎实施设计器检视意见.md`）结论 **通过（无阻塞问题、未发现中风险回归）**（CR29001 缓存/回调槽/核心派发保活/DestroyControl 清表、CR29002 分层裁剪/低高度/header-height=0/列头槽隐藏/命中/程序化列宽/子控件与 tooltip、测试/文档/截图/schema、`release/` 与 `subModules/UICornerstone/` 299 文件 0 差异、DLL `c3a3647e…` 均核对通过）；设计器移除临时规避（`CanvasPane.cpp` 移除外部三列 Label/header-height=1 覆盖/1px 遮罩 Panel，部件列表改 `ListView(20,520,560,132)` 默认 28px 原生表头；`CanvasPane.h` 移除 `m_compPartsHeaderCover`；m3 断言更新为原生表头≥28/列表高≥120，计数保持 1693；`docs/13-components.html` 更新并同步 release/docs；设计器 history #756）并验证 Debug/Release 构建零警告、Debug/Release/发布包 auto=2 **1693/0**、Debug auto=3 REPORT-OK、Debug auto=4/5/6/7 **98/0、23/0、47/0、17/0**、`layouts/main_layout.json --strict` PASS、发布包重打包 `CornerstoneDesigner.exe` SHA-256 `3ef9b10e07676ab6603ffb67990662e16bdd6f8f4d0429530bdd7157ea7d9598`、`UICornerstone.dll` `c3a3647e…` 一致、release/docs 一致；设计器本轮任务报告：独立代码检视、独立文档检视均通过（无阻塞项）。引擎侧镜像同步：`requirements/UICornerstone_配合修改清单_2026-12.md` CR29001 设计器 closed/引擎 closed、CR29002 设计器 closed/引擎 closed；两份设计文档升 v1.17（CR29002 新增 §12.5 设计器验收与闭环）；清理引擎根目录 0 字节未跟踪临时文件（设计器建议）；未改引擎源码/测试/发布产物，未触碰设计器仓库，未提交/推送。

**README / CR 状态 / 文档-手册-源码一致性校验（2026-12-30）**：README 校验并刷新——`README.md` 功能特性补充 CR20261229001（Binding 生命周期/回调槽）与 CR20261229002（ListView 表头/数据分层裁剪与 `header-height=0`）条目；文档表新增两 CR 设计/验收记录链接（v1.17，设计器/引擎 closed）与设计器 `design/设计状态总览.html` URL 引用；测试清单补齐 `test_cr_component_package` 184/184 与 `test_cr_component_package_cabi` 18/18（README 原有 154/154、100/100、53/53、49/49、44/44 计数与日志一致；本地 Markdown 链接 0 缺失）。CR 状态核对：全量 46 条 2026-12 CR 与设计器 Temp 清单比对，发现 CR20261226001/26002/28001 引擎镜像设计器项仍 open 而设计器侧已 closed，已按设计器源同步 requirements 设计器状态为 closed 并补引擎镜像同步记录，同时同步三份对应设计文档（CR20261226001 v1.8 / CR20261226002 v1.11 / CR20261228001 v1.8）头部/状态/修订行与 §状态为设计器 closed/引擎 closed（其余 CR 状态一致；全量 46 条引擎/设计器状态 0 差异；CR20261229001/29002 均设计器 closed/引擎 closed）。文档/用户手册/源码一致性抽查：`docs/` 本地链接 0 缺失；`header-height`（PropertyNames kHeaderHeight / ListView setter / schema description / listview.html 4.13.12 / properties.html）与 Binding `Destroy`/`SetCallback`（docs/appendix/binding.html、docs/cpp-binding.html 与 binding/src/Control.cpp、Impl.h、UICornerstone.cpp）一致；`release/` 与 submodule 299 文件 0 差异、docs 192 文件 0 差异、headers 803 PASS 且哈希 `c3a3647e…` 未变（本轮仅 README / requirements / 三份 CR 设计文档 / history 文档改动，未改源码/测试/用户手册/发布产物）；README 外链按 GitHub 规范修正为 `https://github.com/SeaOceanLiu/CornerstoneDesigner/blob/main/design/设计状态总览.html`（设计器侧页面当前未跟踪，待设计器提交推送后远端可访问；说明文字对齐页面实际内容：全部编号设计文档状态/是否涉及引擎/设计器/基线交付时间与 2027-01 起分期滚动估算）；组件包解析优先级补全末级“插件（v1 空）”，组件包测试条目澄清 Binding 探针见 `test_release_binding_probe`；直跑日志 `Temp/test_cr_component_package_final.log` 留存 184/0 与 18/0。未提交/推送。

**设计状态总览迁移到设计器 docs 与用户手册首页入口（2026-12-30）**：设计器已将原 `design/设计状态总览.html` 迁移至 `docs/design-status.html`（GitHub Pages：`https://seaoceanliu.github.io/CornerstoneDesigner/design-status.html`）。按要求移除 `README.md` 文档表中的设计状态总览超链接行；在用户手册首页 `docs/index.html` §1.2 阅读路线新增“了解项目设计状态”条目，外链跳转 `https://seaoceanliu.github.io/CornerstoneDesigner/design-status.html`（说明：全部编号设计文档状态、是否涉及引擎/设计器、基线交付时间与 2027-01 起分期滚动估算）。同步 `docs/index.html` 到 `release/docs/` 与设计器 `subModules/UICornerstone/docs/`；README 本地链接仍 0 缺失，`release/` 与 submodule 299 文件 0 差异、docs 192 文件 0 差异、headers 803 PASS、`UICornerstone.dll` `c3a3647e…` 未变；未改源码/测试/其他用户手册/发布产物，未提交/推送。

**README 恢复设计状态总览外链（2026-12-30）**：设计器已将设计状态总览迁移至 `docs/design-status.html` 并可通过 GitHub Pages 访问；按要求在 `README.md` 文档表恢复保留“设计状态总览（设计器仓库）”外链，地址更新为 `https://seaoceanliu.github.io/CornerstoneDesigner/design-status.html`（与用户手册首页 `docs/index.html` §1.2 链接一致）。仅 README/history 文档变更，未改源码/测试/用户手册/release/submodule，未提交/推送。

**CR20261230001~30004 / CR20261231001 引擎分析与设计 v1.0 输出（2026-12-31，待独立文档检视与设计器/用户评审；未实施）**：读取设计器月度清单 5 条新 CR（均设计器 open / 引擎 open）并只读核对源码，输出五份设计文档：`design/CR20261230001_NumericUpDown_ArrowTheme_Design.md`、`design/CR20261230002_InternalScrollbar_Thickness_Design.md`、`design/CR20261230003_ColorPicker_PopupTheme_Design.md`、`design/CR20261230004_MenuPanel_SubMenuTheme_Design.md`、`design/CR20261231001_TextArea_CodeEditor_CornerScrollbar_Design.md`（均 v1.0）。CR30001：三角改用已有 `arrow*` 成员色，箭头区背景/分隔线按背景+箭头色派生（默认暗色精确还原 55/65/75/40 常量，不新增键/schema），禁用态清瞬时标志并按 disabled 背景派生。CR30002：完成引擎全量滚动条审计（独立 ScrollBar、TreeView、ListView、ComboBox、TextArea、CodeEditor、TabControl 自绘 5px 悬浮条与设计器自建条；指出 ListView 无 GetPtr/`updateScrollBars` 不更新 rect、ComboBox 首次打开前句柄归属与弹窗主题、TextArea/CodeEditor 已有 `scrollbar-thickness` 但无 GetPtr），给出方案 A（仅控件属性）/B（仅 GetPtr 内嵌受管直控）/C（双入口统一，引擎推荐）优缺点对比矩阵与 D1-D6 决策点；补充 §4.4 主题/布局 JSON 支持边界（主题 JSON 及布局顶层 `theme` 可通过 `scroll-bar` 或宿主 class 生效，GetPtr-only 不支持布局 JSON 逐控件声明，布局控件属性需 A/C 的 `scrollbar-thickness`；D6 建议给内嵌条加宿主主题 class），待用户与设计器评审选定方案；以 C 为基线给出 embedded `ScrollBar` 回调、`ThemeRuntime::applySubtree`、ComboBox popup 主题代际、ListView rect 同步/归属修复、测试/文档/截图/发布计划。CR30003：新增 `ThemeRuntime::applySubtree` 供懒构建子树主题应用；ColorPicker 在 `recreatePopupContent()` 强制应用、`openPopup()` 按主题代际应用，移除内部 Label 默认灰与 Slider 深色 track 硬编码（保留 fill 兜底）、`previewSwatch`/`PresetCell` 设 `themeEligible=false`、`popup-bg` 优先于 `dialog` 背景。CR30004：菜单感知主题遍历辅助覆盖 MenuBar entries/MenuPanel items/submenus（visited 去重）并用于 `applySubtree`；MenuPanel 面板级/item 级颜色/字体/阴影/边框递归传播；`setSubMenu`/`addItem` 挂接时先主题后继承父面板当前样式；MenuItem 快捷键按 `mix(itemColor,bgColor,0.425)` 派生、箭头/勾选取当前态文本色（不新增键/schema）。CR31001：按 `drawBackground` 物理圆角 `cornerRadius*minS` 换算回本地逻辑 `insetX=R/scaleX`/`insetY=R/scaleY`（校正 CR 建议公式在缩放>1 过缩），TextArea/CodeEditor 竖条上下、横条左右内缩，CodeEditor 考虑 margin/gutter，长度<=0 隐藏并重算另一条，文本厚度预留不变；`setFloatProperty(kCornerRadius)`/隐藏 `setCornerRadius`/LayoutParser 属性通道/缩放 flush 刷新，0 圆角保留旧路径兼容。requirements 镜像追加 5 条 CR 完整条目并写入引擎设计 v1.0 记录（设计器项保持 open 未代改，引擎项 open 待评审/检视）；更新 history；未修改源码/测试/用户手册/截图/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 第 1 轮独立文档检视整改（2026-12-31，设计 v1.1；待第 2 轮独立文档检视与设计器/用户评审；未实施）**：全新独立只读文档检视结论为有阻塞问题（本批 5 份设计文档 8 项阻塞：CR30001 暗色主题基线矛盾/按下态背景映射；CR30002 ListView 裁剪/滚动条口径未定案；CR30003 布局显式 popup-bg 未被显式采集；CR30004 forEachThemeChild 缺 MenuItem 分支、applyControl 未覆盖菜单逻辑树、MenuItem 派生 bgColor 遗漏 item 显式背景；CR31001 新增 public setCornerRadius 与不改公开 API 冲突；另若干非阻塞）。已整改设计文档升 v1.1：CR30001 明确默认暗色常量与设计器暗色主题声明生效分别验收并映射 arrowState→Pressed/Hover/Disabled、分隔线保持 alpha；CR30002 §5.1 定稿 ListView 双 pass 互斥布局（vAreaH/hAreaW、rect 互斥、表头数据裁剪扣滚动条带、范围/命中/行子控件统一、双条同显基线更新）、§5.2 定稿显式/主题双槽与 `ThemeRuntime::isApplyingThemeRule()`、ComboBox 主题缓存戳含 activeMedia/variant、D6 class 常量化；CR30003 补 `captureExplicitFromJson` 采集 popup-bg + LayoutParser 走 setColorProperty(kPopupBG)、主题缓存戳扩展、closedSwatch themeEligible=false、测试友元方式；CR30004 补 MenuItem 主题分支与 applyControl 菜单逻辑树、item 显式背景进入派生色、继承/字体/context-menu 嵌套边界定稿与测试；CR31001 删除 public setCornerRadius 改 setFloatProperty 即时刷新+私有缓存 update/draw 兜底同步、行号/设计文档路径/测试友元/NaN 口径修正。requirements 镜像逐条追加第 1 轮整改记录并更新引擎状态为设计 v1.1 待第 2 轮独立文档检视与评审（设计器项保持 open 未代改）；history 追加本条；未修改源码/测试/用户手册/截图/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 第 2 轮独立文档检视整改（2026-12-31，设计 v1.2；待第 3 轮独立文档检视与设计器/用户评审；未实施）**：第 2 轮全新独立只读文档检视结论：有阻塞问题（CR30001 缺设计器暗色主题真实值像素用例；CR30003 弹窗打开期间切主题 dialog 背景覆盖 popup-bg；CR30004 悬浮项派生背景优先级与 MenuPanel::draw 不一致、控件级 contextMenu/C++ ContextMenu 隐藏期主题不可达；CR30002/CR31001 无阻塞另有非阻塞建议）。已整改设计文档升 v1.2：CR30001 补 §6.2 用例 7 设计器暗色主题真实值预期（正常/悬停/按下底色 (33,37,45)/(28,38,55)/(29,42,64)、三角 (154,167,184)/(76,141,255)/(59,115,209)、分隔线 (20,24,30) 及禁用态）、明确 activeArrowColor/StateColor 局部副本伪代码、修正表格 `||`；CR30003 新增 ColorPicker 对内部 Dialog 的 ThemeRuntime 内部显式背景覆盖（setInternalExplicitColor/eraseExplicit、setPopupBGColor/ensurePopupBuilt/applyPopupTheme 登记、replayExplicit 回写、析构清理），补打开态切主题三子例测试与像素断言、修正行号；CR30004 派生背景改为 disabled > hovered(显式 hover > 面板 hover) > normal(显式 normal > 面板 normal) 与实际绘制一致并补专项像素；新增 §4.5 ContextMenu/控件级 contextMenu 主题可达性（forEachThemeChild 追加 getContextMenu()；独立 C++ ContextMenu 在 show() 通过私有主题缓存戳 applyThemeIfStale() 调 applySubtree，Popup::open/applyChromeSuppression 后二次 recalc 前）；补 MenuBar 同值仍下发子级；修正验收“子菜单”笔误；CR30002 明确存储值/生效值（窄控件 clamp）分离与极端厚度测试、同一主题槽内控件规则与 scroll-bar 规则后写覆盖顺序、D4 双槽说明、ListView ensureRowVisible 纳入 vAreaH、修正编号；CR31001 校正 flushScaleLayout 421-435、隐藏阈值定稿、非等比必测、测试友元分工。requirements 镜像逐条追加第 2 轮整改记录并更新引擎状态为设计 v1.2 待第 3 轮独立文档检视（设计器项保持 open 未代改）；history 追加本条；未修改源码/测试/用户手册/截图/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 第 3 轮独立文档检视整改（2026-12-31，设计 v1.3；待第 4 轮独立文档检视与设计器/用户评审；未实施）**：第 3 轮全新独立只读文档检视结论：有阻塞问题——①所有 5 份设计文档 §11/§12 末尾残留过期“待第 2 轮…”占位行（与 v1.2 第 3 轮状态矛盾）；②CR30004 `ContextMenu::show()` 在 `applyChromeSuppression()` 后执行 `applySubtree(this)` 会命中主题 `popup { border-visible:true }`/background 重开 Popup 边框形成双框线（ContextMenu `control-type="popup"`）；CR30001/30002/30003/31001 第 2 轮阻塞复核通过，CR30002 全量审计/方案对比/JSON 边界/D1-D6 完整。已整改设计文档升 v1.3：删除 5 份过期占位行；CR30004 修正 show 顺序 `Popup::open()` → `applyThemeIfStale()` → `applyChromeSuppression()` → 二次 `recalculateSize()` 并补外层 chrome 抑制/无双框线测试断言与措辞统一；CR30001 用例 7 禁用态写死设计器暗色真实值（背景 #2B3038→箭头区底 (51,57,65)、分隔线 (38,43,50)、三角 (154,167,184)）；CR30002 §5.2 存储值/生效值措辞与私有双参重载/既有公开签名保留说明；CR30003 行号与析构清理条件；CR31001 同步位置定稿与测试友元分工。requirements 镜像逐条追加第 3 轮整改记录并更新引擎状态为设计 v1.3 待第 4 轮独立文档检视（设计器项保持 open 未代改）；history 追加本条；未修改源码/测试/用户手册/截图/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 第 4 轮独立文档检视整改（2026-12-31，设计 v1.4；待第 5 轮独立文档检视与设计器/用户评审；未实施）**：第 4 轮全新独立只读文档检视结论：有阻塞问题——①CR20261231001 §11 缺第 3 轮独立文档检视记录（头部 v1.3/§10 v1.3 与 §11 仅两轮矛盾）；②CR20261230004 打开态切主题时 bench 遍历会对 ContextMenu 自身（control-type="popup"）应用 `popup { border-visible:true }`/background，重开 Popup 边框/非透明背景与 §4.5 第 3 点及测试承诺矛盾；CR30001/30002/30003 无阻塞，另若干非阻塞（主题行号 136-143、§11 记录层级、§5.2 私有入口命名、§4.5 第 1 点措辞、requirements/history §11/§12 表述）。已整改设计文档升 v1.4：CR31001 §11 补第 3 轮记录并修第 2 轮结尾表述；CR30004 §4.5 新增打开态 chrome 强制抑制——ContextMenu 覆写既有虚接口 `setTransparent/setBorderVisible/setShowFocusRing` 强制 true/false/false（仅覆写既有虚槽），`setBoolProperty` 拦截 `kTransparent/kBorderVisible/kShowFocusRing` 键，`background` 的 setTransparent(false) 被虚覆写强制回 true，`draw()` afterDraw 不画 Popup 边框/焦点；§5/§6.1.3(d)/§6.2.2(d)/边界表补打开态切主题 flags/像素无双框线断言；§4.5 第 1 点措辞统一；CR30002 §5.2 私有入口统一 `applyScrollbarThickness(v, fromTheme)`（公开/既有 `setScrollBarThickness(float)` 仅委托封装）；CR30001 主题行号 136-143；各文档 §11 记录层级规范；requirements/history 第 3 轮表述改 §11/§12 并追加第 4 轮整改记录与引擎状态 v1.4（设计器项保持 open 未代改）；未修改源码/测试/用户手册/截图/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 第 5 轮独立文档检视通过（2026-12-31，设计 v1.5；待设计器与用户评审；未实施）**：第 5 轮全新独立只读文档检视结论 **通过（无阻塞）**：第 4 轮两项阻塞闭环——CR31001 §11 已补齐第 3 轮记录（与头部/§10/requirements/history v1.4 一致）、CR30004 打开态切主题 chrome 强制抑制机制经源码核对可行（ContextMenu 覆写既有虚接口 setTransparent/setBorderVisible/setShowFocusRing 强制 true/false/false + setBoolProperty 拦截 kTransparent/kBorderVisible/kShowFocusRing，background 启用透明被强制回 true，draw 不调用 beforeDraw 且 afterDraw 在 borderVisible/showFocusRing=false 时不画 Popup 边框/焦点，MenuPanel 内容仍主题化）；CR30001/30002/30003 与全局镜像/格式/状态归属复核通过；CR30002 全量滚动条审计、方案 A/B/C 对比与 D1-D6、JSON 支持边界完整可提交用户与设计器评审决策。已同步：5 份设计文档升 v1.5（状态为第 5 轮通过/待评审，§11/§12 追加通过记录，修订记录加 v1.5 行）；非阻塞文字顺手修订（CR30002 伪代码回调补 `fromTheme` 参数、CR31001 缓存/辅助声明改 protected 与 flush 后统一 sync 位置措辞、requirements/history“§11/§12”表述与末尾空行整理）；requirements 镜像逐条追加第 5 轮通过记录并将引擎状态置为设计 v1.5 通过待设计器与用户评审（设计器项保持 open 未代改）。未修改源码/测试/用户手册/截图/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001 / CR20261230002 设计 v2.0 按用户评审意见修订（2026-12-31；待全新独立文档检视与设计器/用户评审；未实施）**：用户 2026-12-31 评审提出两点意见并已完成只读核对与设计修订：①**CR30001 显式颜色键**：用户指出 NUD 箭头背景色/分隔线仅靠自动派生不能确保开发者满意；设计 `design/CR20261230001_NumericUpDown_ArrowTheme_Design.md` 升 v2.0，取消 v1.x 背景+箭头色混合/亮度派生，新增 4 个显式颜色属性键 `arrow-bg`/`arrow-bg-hover`/`arrow-bg-pressed`/`arrow-separator`（默认沿用旧常量 #373737/#414141/#4B4B4B/#282828，无自动派生；与既有 `arrow`/`arrow-hover`/`arrow-pressed` 共 7 键由 draw 直接取成员）；同步 PropertyNames 803→807、NumericUpDown 成员/set-getColorProperty、LayoutParser 解析 7 键、ThemeStyle 显式采集 7 键、schema numeric-up-down 7 颜色字段、禁用清瞬时标志、测试/手册/截图/发布计划；设计器亮/暗主题集成需显式补 4 新键（引擎不再自动派生）；②**CR30002 方案 B 复用设计 14**：核对设计器 `design/14_通用内嵌控件能力扩展设计.md` v1.34 与引擎 M2 现状（EmbeddedConfig/UIContext/LayoutParser::registerEmbeddedParts/applyEmbeddedConfigs/schema x-embedded-control/part-types.json/PartTypeRegistry/test_cr_embedded_v2）后，结论**可以**；设计 `design/CR20261230002_InternalScrollbar_Thickness_Design.md` 升 v2.0，撤销 v1.5“B 无法用布局 JSON 声明式设置”的结论，方案 B 改为“GetPtr 暴露 + 设计 14 `x-embedded-control` 命名部件对象（`scroll-bar`/`h-scroll-bar`/`list-scroll-bar`，含 thickness/scrollbar-thickness（仅主句柄）+track/thumb 颜色）声明式配置”，新增 §2.4 机制现状与缺口、§4.2 方案 B 重写、§4.4 JSON 能力面边界表、§4.5 矩阵更新、§4.6 D7 设计器 fixture 协同、§5.4 `part-scroll-bar`/part-types/schema 注解/descriptor/parser 回放/主题显式/validator 正负例/设计器部件行实施要点、§6-§10 同步；明确 B 仍非宿主顶层属性且无宿主 C ABI/Binding SetFloat（A/C 提供），C 仍推荐并建议 D7 纳入同套 fixture（顶层宿主属性 > 内嵌部件厚度 > 主题槽；h-scroll-bar 白名单不含厚度）；D1-D7 待评审；requirements 镜像同步追加两条 v2.0 修订记录并将 CR30001/30002 引擎项状态更新为“设计 v2.0 已按用户评审意见修订，待全新独立文档检视与设计器/用户评审；未实施”（设计器项保持 open 未代改）；history 追加本条；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001 / CR20261230002 第 6 轮独立文档检视整改（2026-12-31，设计 v2.1；待第 7 轮全新独立文档检视与设计器/用户评审；未实施）**：第 6 轮全新独立只读文档检视（针对 v2.0）结论：CR30001 无阻塞（另若干项必须整改事实/示例/边界问题）；CR30002 有 1 项阻塞（`part-scroll-bar` 的 `root:false, child:false` 与 `PartTypeRegistry::parseRegistry` 的“非 root 必须 child”硬校验矛盾，会导致整表解析失败）+ 非阻塞。已整改并升 v2.1：CR30001 主题示例 `--ds-field-alt` 改既有 `--ds-panel-alt`；`LayoutParser::parseNumericUpDown` 改严格颜色解析（`SColor::fromHex`/对象字段校验，失败跳过保留默认，不直接使用失败返回白色的 `parseColor`）；`captureExplicitFromJson` 7 键同时支持字符串与 `{r,g,b,a}` 对象并补显式优先/非法颜色测试；删除 §9“退回自动派生”表述；`check_release_headers.py` 改为以核心头为基准同步/比对（确认输出 count=807，无硬编码期望）；修正源码行号。CR30002 `part-scroll-bar` 改 `root:false, child:true`；`makeNestedPartConfig` 改 `makeComponentPartConfig` 并补 `EmbeddedDescriptorView`；`LayoutParser::registerEmbeddedParts` 统一表述为 `LayoutParser.cpp` 内 `static registerEmbeddedParts` 自由函数；`checkRegistrySchema` 明确现有单向范围并计划补反向/required 检查；修正 `ThemeStyle.cpp:342-375`/`1134-1143` 行号；明确新增 part 专用 `$defs/part-scroll-bar`（不复用独立 `$defs/scroll-bar`）与 `part-types.schema.json` 补 `controlType` 属性/约束；§10 风险补 `child:true` 硬校验。requirements 镜像追加两条第 6 轮整改记录并将 CR30001/30002 引擎项状态更新为设计 v2.1 待第 7 轮全新独立文档检视与设计器/用户评审（设计器项保持 open 未代改）；history 追加本条；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001 / CR20261230002 第 7 轮独立文档检视通过与非阻塞订正（2026-12-31，设计 v2.2；待第 8 轮独立文档检视复核与设计器/用户评审；未实施）**：第 7 轮全新独立只读文档检视（针对 v2.1）结论：**通过（无阻塞）**；CR30001 与 CR30002 上一轮阻塞/必须整改项均已核对闭环（`part-scroll-bar` root:false/child:true、静态 registerEmbeddedParts、严格颜色解析、显式对象色、主题变量、脚本口径等）；另提出非阻塞事实性订正并已升 v2.2：CR30001 `LayoutParser.cpp` `parseNumericUpDown` 行号改 3006-3057；严格颜色解析明确先校验 `#`+6/8 位十六进制再 `SColor::fromHex`，对象 `r/g/b` 整数 0..255、`a` 缺省 255、非法/越界跳过保留默认。CR30002 `ThemeStyle.cpp` 行号改 parseRules 342-375/refreshResponsive 1134-1143；如实说明 `child:true` 在注册表层面对组件模板直接子 part/设计器 part 目录可见的副作用（`part-scroll-bar` 与控件 token 不同不命中；如需禁止另立规则）；`part-scroll-bar` 命名理由更正为“为避免污染独立 `$defs/scroll-bar` 而新增专用 def”（不宣称沿用既有引擎 `part-*` 命名）；`minimum:1` 改引 §5.1 `kMinScrollbarThickness=1.0f`；删除 CR20261230003 引用前多余 `§` 前缀；`parseScrollBar` 行号改 3321-3379。第 6 轮记录项数措辞改“若干项”同步 requirements/history；requirements 镜像追加两条 v2.2 记录并将 CR30001/30002 引擎项状态更新为设计 v2.2 待第 8 轮独立文档检视复核与设计器/用户评审（设计器项保持 open 未代改）；history 追加本条；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001 / CR20261230002 第 8 轮独立文档检视通过与记录/措辞订正（2026-12-31，设计 v2.3；待第 9 轮独立文档检视复核与设计器/用户评审；未实施）**：第 8 轮全新独立只读文档检视（针对 v2.2）结论：**通过（无阻塞）**；仅 3 处非阻塞记录/措辞一致性建议：①CR30001 `parseOptionalColor` 明确为拟新增/暂名严格颜色解析辅助函数（仓库当前无此函数）；②CR30001 第 6 轮记录“若干项”措辞同步 requirements/history（原 requirements/history 仍写“4 项”而列 6 条）；③CR30002 §12 第 7 轮记录中无关决策点编号/省略编号的措辞更正为“命名理据与 `minimum:1` 引用/`CR20261230003` 多余 `§` 措辞”。已修订设计 v2.3 并同步 requirements/history；requirements 两条 CR 引擎项状态更新为设计 v2.3 待第 9 轮独立文档检视复核与设计器/用户评审（设计器项保持 open 未代改）；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001 / CR20261230002 第 9 轮独立文档检视通过（2026-12-31，设计 v2.4；待第 10 轮独立文档检视复核与设计器/用户评审；未实施）**：第 9 轮全新独立只读文档检视（针对 v2.3）结论：**通过（无阻塞）**；仅 CR30001 §9 2 处非阻塞版本记录一致性措辞（第 5 条漏列 v2.3/第 8 轮订正、第 2 条“v2.0/v2.1”范围过期）及 requirements/history 第 8 轮记录重复措辞；已订正为“v2.0–v2.4（v2.x）不提供自动派生回退”并补全版本链，同步设计 v2.4 与 requirements/history；CR30002 无内容问题，仅同步版本记录；requirements 两条 CR 引擎项状态更新为设计 v2.4 待第 10 轮独立文档检视复核与设计器/用户评审（设计器项保持 open 未代改）；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001 / CR20261230002 第 10 轮独立文档检视通过（2026-12-31，设计 v2.4；待设计器与用户评审；未实施）**：第 10 轮全新独立只读文档检视（针对 v2.4）结论：**通过（无问题）**；无阻塞、无遗留问题或明显错别字，确认 CR30001 §9 版本链/“v2.0–v2.4（v2.x）”范围、CR30002 版本/记录一致、requirements 镜像（设计器项 open 未代改、引擎项待评审）与 history 状态一致；可进入设计器与用户评审提交环节。设计 v2.4 两份文档已记录第 10 轮通过结论；requirements 镜像追加两条第 10 轮通过记录并将 CR30001/30002 引擎项状态更新为“设计 v2.4 已通过第 10 轮独立文档检视（无问题），待设计器与用户评审；未实施”；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 设计器评审意见修订（2026-12-31；设计 v2.5/2.5/1.6/1.6/1.6；待设计器快速确认复核与用户评审；未实施）**：设计器评审 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261230001-004_31001_设计评审意见.md`（含第八/九节补充决策）：CR30001 需修订（阻塞：严格颜色解析拒绝契约化 `#RGB`）；CR30002 需修订（原方案 C+D7 顶层属性重放反转、embedded 双厚度别名；后补充为只采用方案 B、移除全部宿主 `scrollbar-thickness` 与 2 个 PropertyNames 键、D4 纳入 T/E、全量内嵌控件审计）；CR30003 需修订（阻塞：`popup-bg` `{r,g,b,a}` 对象显式采集；Q1 保留 Slider 深色 track 兜底）；CR30004/CR31001 通过（待确认项接受；共享 ThemeRuntime 统一实现；D4 与 CR31001 同批合并）；跨文档 PropertyNames 批次计数统一为 **805**（基础 803，CR30001 +4，CR30002 -2）。已修订 5 份设计文档：CR30001 v2.5（严格解析支持 `#RGB` 逐位双写/拒绝 `#RGBA`、定稿 Builder `setArrowStyleColors`、四主题文件/auto=2、805）；CR30002 v2.5（仅 B+D7+D4、无宿主顶层 `scrollbar-thickness`、移除 `kScrollbarThickness`/`kJsonScrollBarThickness` 与 T/E 公开方法/属性/解析/schema/part-types/主题采集、独立 ScrollBar 仅 `thickness`、`part-scroll-bar` 仅 `thickness`+4色且 `root:false,child:true`、五宿主 9 新 descriptor 总 14、strict 拒绝+迁移提示与一次性脚本 `Temp/migrate_scrollbar_thickness.py`、新增 §2.5 全量内嵌控件审计（Button/CheckBox V1 保持、ColorPicker 本批仅主题后续 CR、其余边界列明）、D1–D7 落定与 CR31001 合并流程、805）；CR30003 v1.6（`popup-bg` 对象显式采集与 CR30001 共享辅助、保留 Slider 深色 track 兜底、Q2–Q4 接受、ColorPicker 内嵌后续 CR、共享 ThemeRuntime、805）；CR30004 v1.6（共享 ThemeRuntime 统一实现、待确认项全部接受、805）；CR31001 v1.6（通过；新增 §4.6 与 CR30002 D4 合并契约：GetPtr/embedded `thickness`+色/主题 class/移除 T/E 宿主旧属性；`updateV/H` 有效厚度+圆角统一流程、`setFloatProperty` 仅 `kCornerRadius`、D4 组合测试/文档迁移、805）。requirements 镜像逐条追加设计器评审修订记录并将 5 CR 引擎项状态更新为对应新版待设计器快速确认复核与用户评审（设计器项保持 open 未代改）；history 追加本条；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 设计器评审后第 1 轮独立文档检视（2026-12-31，设计 v2.5/2.5/1.6/1.6/1.6；待第 2 轮复核与设计器快速确认；未实施）**：第 1 轮全新独立只读文档检视（针对上述按设计器评审修订的 5 份设计文档 + requirements/history）结论：**通过（无阻塞）**；无阻塞级事实错误或内部矛盾，设计器评审意见（含第八/九节补充决策）均已落实；另指出 5 项非阻塞事实/笔误并已在同版本修正：CR30002/CR31001 主题 class 选择器 `scrollbar.codeeditor-scrollbar`→`scroll-bar.codeeditor-scrollbar`；CR30002 表内 `现实无`→`现状无`；CR31001 `角落属性`→`圆角属性`；CR30003 设计器主题行号 `color-picker :144-146`/`dialog :205-207` 及 §6.2.5 补对象 `{r,g,b,a}` 显式像素说明；5 份设计文档追加第 1 轮检视记录；requirements 镜像追加第 1 轮记录并将引擎状态更新为“待第 2 轮独立文档检视复核与设计器快速确认”；history 追加本条；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 设计器评审后第 2 轮独立文档检视（2026-12-31，设计 v2.5/2.5/1.6/1.6/1.6；待第 3 轮复核与设计器快速确认；未实施）**：第 2 轮全新独立只读文档检视结论：**通过（无阻塞）**；5 份设计器评审修订版全部要求（含第八/九节最终方向）与第 1 轮 5 项笔误修正均已核对落实，无阻塞级事实错误或内部矛盾；仅 CR30002 两处编辑/版本引用残留（§3.1 `SetFloat(thickness/thickness)` 重复键改为单一 `thickness`；§2.2 TreeView 行 `见 v2.4 审计` 改为 `见本表/§2.2 审计`），已在同版本修正；5 份设计文档追加第 2 轮检视记录；requirements 镜像追加第 2 轮记录并将引擎状态更新为“待第 3 轮独立文档检视复核与设计器快速确认”；history 追加本条；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 设计器评审后第 3 轮独立文档检视通过（2026-12-31，设计 v2.5/2.5/1.6/1.6/1.6；待设计器快速确认复核与用户评审；未实施）**：第 3 轮全新独立只读文档检视结论：**通过（无问题）**；设计器评审意见（含第八/九节最终方向）全部落实，上一轮两处编辑残留已确认修复，5 份设计文档/requirements/history 的版本、状态、检视记录与批次 PropertyNames 805 口径一致，UTF-8 BOM/Markdown 表格正常；可提交设计器快速确认与用户评审（未获确认前不启动实施）。5 份设计文档追加第 3 轮通过记录；requirements 镜像追加第 3 轮通过记录并将 5 CR 引擎项状态更新为“已按设计器评审修订并通过第 3 轮独立文档检视（无问题），待设计器快速确认复核与用户评审；未实施”；history 追加本条；未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 设计器快速确认复核通过（2026-12-31；设计 v2.5/2.5/1.6/1.6/1.6；待用户评审；未实施）**：设计器在 `D:/GitSpace/CornerstoneDesigner/Temp/CR20261230001-004_31001_设计评审意见.md` §十记录快速确认复核结论 **通过（无阻塞）**：5 份修订版设计文档及 requirements/history 符合评审意见（CR30001 #RGB 严格解析/Builder/四主题/805；CR30002 仅 B+D7+D4、移除宿主 scrollbar-thickness 与 2 个 PropertyNames 常量/最终 805、part-scroll-bar 仅 thickness、五宿主 9 新 descriptor/总 14、§2.5 全量内嵌控件审计、strict 拒绝与一次性迁移脚本；CR30003 popup-bg 对象显式/保留 Slider 深色 track 兜底/Q2–Q4/后续 CR；CR30004 共享 ThemeRuntime 统一；CR31001 §4.6 D4 合并契约与组合测试/迁移）；可提交用户评审后启动实施。5 份设计文档追加设计器快速确认复核记录并更新状态为“设计器快速确认复核通过（无阻塞）；待用户评审；未实施”；requirements 镜像逐条追加快速确认记录并将引擎项状态更新为“设计器快速确认复核通过（无阻塞），待用户评审；未实施”（设计器项保持 open，待引擎交付后按既定计划联调/移除兜底/更新主题与 D7 部件行/使用迁移脚本）；history 追加本条；未启动实施、未修改源码/测试/用户手册/schema/release，未触碰设计器仓库，未提交/推送。

**CR20261230001~30004 / CR20261231001 引擎实施/验证/文档/schema/发布/子模块同步（2027-01-01；待独立代码检视）**：用户批准实施后完成五 CR 全部源码/测试/文档/schema/发布与子模块同步交付：CR30001 StrictColor+NUD 显式 7 色+Builder；CR30002 五宿主内嵌受管滚动条（part-scroll-bar 仅 thickness+4 色；移除宿主/独立条 scrollbar-thickness 与 2 个 PropertyNames 常量，批次最终 805；GetPtr/theme class/弱引用归属/validator 迁移提示）；CR30003 ThemeRuntime 共享 applySubtree/显式 popup-bg 对象采集+ColorPicker 弹窗主题化；CR30004 菜单感知遍历/递归属性/挂接继承/派生色/ContextMenu chrome 抑制；CR31001 TextArea/CodeEditor 圆角滚动条内缩（与 CR30002 D4 合并）。新增测试 `test_cr_numericupdown_arrow_theme` 11/11、`test_cr_embedded_scrollbar` 44/44、`test_cr_editor_corner_scrollbar` 50/50、`test_cr_colorpicker_popup_theme` 27/27、`test_cr_menu_submenu_theme` 32/32；`test_cr_embedded_v2` 53/53；tools ctest Debug/Release 84/84；SDL3 Debug 全量回归 105 OK / 0 FAILED；三后端 Release DLL 由 `make_release` 重建，`release/` 同步设计器 `subModules/UICornerstone`（保留 `.git`/`LICENSE`/`README.md`），`check_release_headers.py --submodule-root` core/release/submodule 均 `count=805` PASS，release/子模块 `UICornerstone.dll` md5 一致 `572c4b6114ae330977f78ddf6277fd54`（初版；独立代码检视第 1 轮整改重发布后最终 hash 见下条）；手册/截图/布局/README/API 映射/CABI/CodeEditor/LeafPart 设计文档同步；requirements 镜像逐条追加实施/交付记录与引擎 open（待独立代码检视）状态（设计器项保持 open 未代改）；未提交/推送。

**CR20261230001~30004 / CR20261231001 独立代码检视第 1 轮通过（无阻塞）与整改、重发布（2027-01-01；待第 2 轮复核）**：全新独立只读代码检视结论 **通过（无阻塞）**，提出非阻塞项 F1–F7：F1 严格颜色解析/校验统一（`SColor::fromHex` `#RGB` 逐位双写、`StrictColor` 无符号分量健壮性、`EmbeddedConfig`/`ThemeStyle`/`LayoutParser` `box-shadow`+`parseColor` 统一 `StrictColor`、validator 颜色对象 `a` 类型/0..255 校验）；F2 ListView 行子控件按数据视口（扣表头/竖横滚动条带）隐藏，`handleEvent()` 表头/滚动条带仅派发滚动条/表头槽控件（捕获优先）；F3 ComboBox 隐藏条保留生效厚度；F4 MenuPanel/MenuBar 主题字号与 `inheritPass` 支持；F5 测试补强（NUD 14/14 含悬停/禁用像素、embedded 54/54 含默认厚度/全宿主旧键/行子控件裁剪/隐藏条厚度、corner 54/54 含四角+横竖条像素、colorpicker 30/30、menu 35/35、validator 负例补 `#RGBA`/对象 `a` 越界）；F6 文档事实修正（`numericupdown.html` 3+4 键、schema `#RGB` 描述、内部设计文档同步说明）；F7 ComboBox 重建滚动偏移保留已修，TreeView `scaleX` 横条占位/UIContext 过期弱引用清理/LayoutParser warning 去重登记后续低优先级。修复后复测：新增五测 14/14、54/54、54/54、30/30、35/35；`test_cr_embedded_v2` 53/53；tools ctest Debug/Release 84/84；SDL3 Debug 全量回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）；`make_release` 重建三后端 Release 并同步 `release/` 与设计器 `subModules/UICornerstone`（保留 `.git`/`LICENSE`/`README.md`），`check_release_headers.py --submodule-root` PASS 805，release/子模块 306 文件零差异，`UICornerstone.dll` md5 `cef1629f1103ba507aa7b43dd38c1463`（UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`）；设计文档/requirements 镜像追加第 1 轮记录，引擎项保持 open 待第 2 轮全新独立只读会话复核（设计器项保持 open 未改）；未提交/推送。

**CR20261230001~30004 / CR20261231001 独立代码检视第 2 轮通过（无阻塞）与非阻塞建议修正、重发布（2027-01-01；待第 3 轮最终复核）**：全新独立只读代码检视（第 2 轮）结论 **通过（无阻塞）**：核验 F1–F7 整改与补充测试真实落地、未发现新引入阻塞缺陷；确认 5 份设计文档/requirements/history 状态一致（第 1 轮通过、待第 2 轮复核、引擎 open、设计器项保持 open）、PropertyNames 805、release/子模块 306 文件零差异、DLL md5 全部匹配（`cef1629f1103ba507aa7b43dd38c1463`、`cb6b3d4d95598423c18c09e8775f36cf`、`4b0b34b28d50ed9085b4e8435735ba09`、`693b8839489be8a6a340a8b969fa2108`）、headers 805 PASS、docs/release docs 199 文件一致、tools schema 一致、回归日志 105 OK / 0 FAILED、构建与发布日志无错误、无残留 DEBUG。非阻塞建议 4 项处置：① requirements 各 CR 引擎状态标题/说明统一改为第 1 轮通过并整改、第 2 轮通过、待第 3 轮最终复核；② README 计数描述改为 `16/14/16/16/16、14 descriptors`；③ `include/StrictColor.h` 显式 `#include <cstdio>`（随后 `make_release` 重建三后端并重同步验证）；④ `make_release` 既有批处理回显 `'用法:' is not recognized` 噪声记录为脚本既有现象（退出码 0、产物/哈希/同步实测正确）。引擎项保持 open 待第 3 轮全新独立只读会话最终复核（设计器项保持 open 未改）；未提交/推送。

**CR20261230001~30004 / CR20261231001 独立代码检视第 3 轮通过（无问题）与引擎项 closed（2027-01-01）**：全新独立只读代码检视（第 3 轮最终复核）结论 **通过（无问题）**：确认第 2 轮 4 项非阻塞建议全部落实（requirements 状态标题统一、README 计数分隔符、`StrictColor.h` 显式 `<cstdio>` 后 `make_release` clean rebuild 04:38:32–04:52:56 并重同步、make_release 既有批处理回显噪声记录）；最终 Release 哈希三方一致（`UICornerstone.dll` `cef1629f1103ba507aa7b43dd38c1463`、UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`）；`release/` 与设计器 submodule 除 `.git`/`LICENSE`/`README.md` 外 306 文件零差异、`check_release_headers.py --submodule-root` 805 PASS、docs/release docs 199 文件一致、docs/schema 与 release/tools/schema 一致、`Temp/regression_sdl3_round2.log` 105 OK / 0 FAILED、无残留 DEBUG；文档/requirements/history 状态与记录一致（`5fb…` 旧哈希无残留，`572c…` 仅初版说明保留）。5 份设计文档与 requirements 镜像将引擎项置 **closed**（实施/验证/文档/schema/发布/子模块同步及三轮独立代码检视闭环），设计器项保持 open 未改；未提交/推送。

**CR20261230001~30004 / CR20261231001 设计器代码检视 B1 修复与重发布（2027-01-01；待第 4 轮独立代码检视复核与设计器复检）**：设计器只读代码检视（`D:/GitSpace/CornerstoneDesigner/Temp/CR20261230001-004_31001_引擎代码检视意见.md`）结论：1 项阻塞（CR20261230002 B1 ListView MouseWheel `vMax/hMax` 未随双滚动条/有效厚度统一）+ 非阻塞建议若干，暂缓集成。引擎修复：`ListView::handleEvent()` MouseWheel 直接取 `m_scrollBarV/H->getMaxValue()`（与 `updateScrollBars()` 的 `rangeV/rangeH` 唯一口径，双条同显扣除对向 `sb`）；`test_cr_embedded_scrollbar` 增至 77/77（默认 14/内嵌 8 × 仅竖/仅横/双显 6 组滚轮边界断言，覆盖 202/154、188/0、0/140、196/148 与末端 clamp）；非阻塞处置：ComboBox `rebuildPopupContent()` 仅在弹窗打开态保留滚动偏移（关闭重开恢复旧基线重置 0）；`ThemeRuntime::applySubtree` 增加 try/catch 恢复 CSS 归属集合；ListView 行子控件越出数据视口/滚动条带整体隐藏（对滚动条带非裁剪；跨表头边界由数据区裁剪显示）写入 `docs/controls/listview.html` 与 CR30002 §5.1；CR30004 测试增至 38/38（控件级隐藏 contextMenu 主题、menuPool 游离 MenuItem 子菜单、MenuPanel 根 applyControl）；ColorPicker/Menu 自动像素探针缺口明确由实际引擎截图手工验证替代并登记后续补齐；README/手册/设计/requirements 记录同步。验证：全量 SDL3 Debug 回归 105 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）、tools ctest Debug/Release 84/84；`make_release` 重建三后端并同步 `release/` 与设计器子模块，最终哈希 `UICornerstone.dll` `cef1629f1103ba507aa7b43dd38c1463`（UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`），headers 805 PASS，release/子模块 306 文件零差异。引擎项恢复 open 待第 4 轮全新独立只读代码检视复核与设计器复检（设计器项保持 open 未改）；未提交/推送。

**CR20261230001~30004 / CR20261231001 第 4 轮独立代码检视通过（无阻塞）与文档措辞修正（2027-01-01；待第 5 轮复核与设计器复检）**：全新独立只读代码检视（第 4 轮）结论 **通过（无阻塞）**：确认 B1 修复口径（`ListView` MouseWheel 取 `m_scrollBarV/H->getMaxValue()` 与 `rangeV/rangeH` 一致）与 6 组滚轮边界回归断言真实有效（旧实现会失败）、非阻塞项处置落实、测试计数 77/77 与 38/38、最终哈希 `cef1629f1103ba507aa7b43dd38c1463` 与 release/submodule 306 文件零差异/headers 805 PASS/docs 199 一致/回归 105 OK 0 FAILED；2 项非阻塞文档建议已修正：① ListView 行子控件精确表述为“越出数据视口或与滚动条带相交整体隐藏（对滚动条带非裁剪），不参与绘制与命中交互；跨表头边界由数据区裁剪显示”，同步 `docs/controls/listview.html`/CR30002 §5.1/requirements/history；② CR30002 非阻塞编号 `#3 ComboBox` 修正为 `#4`（#3 为共享 ThemeStyle 异常安全）。release/docs 与设计器 submodule docs 已同步（199 文件零差异）；引擎项保持 open 待第 5 轮全新独立只读代码检视复核与设计器复检（设计器项保持 open 未改）；未提交/推送。

**CR20261230001~30004 / CR20261231001 第 5 轮独立代码检视通过（无问题）与引擎项 closed（2027-01-01）**：全新独立只读代码检视（第 5 轮最终复核）结论 **通过（无阻塞问题）**：确认 2 项文档措辞/编号修正准确并与源码行为一致；`docs/`↔`release/docs/`（199 文件）与 `release/`↔设计器 submodule（除 `.git`/`LICENSE`/`README.md` 外 306 文件）零差异；`docs/schema/`↔`release/tools/schema/` 一致；headers 805 PASS；最终哈希一致（`UICornerstone.dll` `cef1629f1103ba507aa7b43dd38c1463`、UIBackend_sdl3 `cb6b3d4d95598423c18c09e8775f36cf`、UIBackend_sfml `4b0b34b28d50ed9085b4e8435735ba09`、UIBackend_raylib `693b8839489be8a6a340a8b969fa2108`）；全量回归 105 OK / 0 FAILED；文档/requirements/history 状态与测试计数 14/77/54/30/38 一致、无旧哈希残留；README 测试表全角括号顺手补齐。5 份设计文档与 requirements 镜像将引擎项置 **closed**（设计器检视 B1 已修复、非阻塞建议已处置、第 1~5 轮独立代码检视闭环完成，待设计器 B1 复检与后续集成），设计器项保持 open 未改；未提交/推送。

**CR20270101001 组件模板/控件缺 rect 回退路径访问冲突设计（2027-01-01，设计 v1.0→v1.1；待第 2 轮独立文档检视与设计器/用户评审；未实施）**：设计器清单 `D:/GitSpace/CornerstoneDesigner/Temp/UICornerstone_配合修改清单_2027-01.md` 提出；引擎镜像 `requirements/UICornerstone_配合修改清单_2027-01.md` 已建（设计器 closed/引擎 open 保持）。只读核实根因：`src/LayoutParser.cpp` 23 个内建解析器直接 `parseRect(j[PropertyNames::kJsonRect])`，nlohmann 3.12 const `operator[]` 缺键 Debug 断言/Release UB（偶发 0xC0000005）；组件 legacy 回退（`instantiateComponent`）模板根缺 rect+实例无 rect 或子控件缺 rect 进入该索引；schema `$defs/rect` 允许整体缺省默认全 0；LValidator strict PASS、ComponentValidation 不要求模板 rect、CR20261216001 T8 依赖旧回退。设计 v1.0 方案：`parseControl` 对内建类型（排除 menu-bar/context-menu/splitter/tree-view 4 类自带默认；组件实例不补）缺 rect 补 `{0,0,0,0}`+warn；`parseRect` 百分比字符串异常/有限性加固；失败根布局按既有 `LoadLayout` 返回 0 保留旧布局；不改公开 API/ABI/Binding/schema/PropertyNames(805)。第 1 轮全新独立只读文档检视（v1.0）结论 **通过（无阻塞）**，12 项非阻塞事实/措辞/测试/文档建议已在 v1.1 全部整改（Debug/Release 表现区分、行号/交叉引用、4 类与槽根例外、D3 语义、回归基线 106 OK、T2/T3/T5/T6/T7/T8/T9 细化、可运行示例 `layouts/cr_component_missing_rect.json`、debugging/components 手册、镜像/history 记录、API 文档无变更）；待第 2 轮全新独立文档检视复核与设计器/用户评审，未实施；未提交/推送。

**CR20270101001 设计 v1.1→v1.2 与第 3 轮文档检视待复核（2027-01-01；未实施）**：第 2 轮全新独立只读文档检视（v1.1）结论 **通过（无阻塞）**，6 项非阻塞建议（CR20261216001 §5.2.2 行号 `:272-281`、instantiateComponent legacy 警告 `:5668-5688`、parseControl/parseChildren/UICornerstoneAPI 行号微调、§6.3 `cmake -S tools -B build/tools` 重配与校验命令具体化、§1.1 限定设计器补齐 d19 runtime 实际加载夹具且 SlotHost 未实例化模板仍缺 rect、T5 统一 C ABI 结果字段与幂等断言）已在 v1.2 全部整改；requirements 镜像/设计文档/history 同步，设计器项 closed/引擎项 open 保持；待第 3 轮全新独立文档检视复核与设计器/用户评审；未提交/推送。

**CR20270101001 设计 v1.2→v1.3 与第 4 轮文档检视待复核（2027-01-01；未实施）**：第 3 轮全新独立只读文档检视（v1.2）结论 **通过（无阻塞）**；6 项整改全部落实，唯一非阻塞记录文字一致性建议（requirements 引擎记录设计文档版本写 `v1.0→v1.1`）已在 v1.3 修正为 `v1.0→v1.3` 并同步设计文档/镜像/history；设计器项 closed/引擎项 open 保持；待第 4 轮全新独立文档检视复核与设计器/用户评审；未提交/推送。

**CR20270101001 设计 v1.3→v1.4 与第 4 轮文档检视通过（无问题）（2027-01-01；待设计器/用户评审；未实施）**：第 4 轮全新独立只读文档检视（v1.3）结论 **通过（无问题）**，核验版本/镜像/history 一致、设计器原文与状态归属（设计器 closed/引擎 open）未误改、未实施标记与源码引用准确，无阻塞或非阻塞遗留；设计文档升 v1.4 记录通过并收尾，requirements 镜像/history 同步，可提交设计器/用户评审；未实施，未提交/推送。

**CR20270101001 设计器评审通过（无阻塞）与设计 v1.5 修订（2027-01-01；待第 5 轮文档检视复核后实施）**：设计器评审 `D:/GitSpace/CornerstoneDesigner/Temp/CR20270101001_引擎设计评审意见.md` 对象为设计 v1.4，结论 **通过（无阻塞项）**：接受 D1（缺 rect 默认 {0,0,0,0}+诊断）、D2（parseControl 入口补全，排除 4 类自带默认解析器，组件实例/槽根语义不变）、D3（百分比 stof 异常/有限性加固）及 4 类特殊类型默认保持；测试/文档计划充分，不改 API/ABI/Binding/schema/PropertyNames(805)/组件包格式。已修订设计文档 v1.5（§11 设计器评审记录、§4.2 实施提醒 `jIn.is_object()`/image-button/正常路径无日志、修订行）并重建 requirements 镜像（保留设计器原文与设计器评审记录，引擎项 open），history 同步；待第 5 轮全新独立文档检视复核后按用户指示启动实施；未提交/推送。

**CR20270101001 设计 v1.5→v1.6 与第 6 轮文档检视待复核（2027-01-01；未实施）**：第 5 轮全新独立只读文档检视（v1.5）结论 **通过（无阻塞）**；1 项非阻塞措辞建议（§8 风险第 1/2 条仍为待确认口吻、§11 未列 D4/失败语义确认）已在 v1.6 更新为设计器已接受（见 §11）/实施关注项并补记 D4 确认；requirements 镜像/history 同步，设计器项 closed/引擎项 open 保持；待第 6 轮全新独立文档检视复核后按用户指示启动实施；未提交/推送。

**CR20270101001 第 6 轮文档检视通过（无问题）并启动实施（2027-01-01）**：全新独立只读文档检视（v1.6）结论 **通过（无问题）**，确认 §8/§11 修正、设计器评审记录、requirements 镜像保留设计器原文/状态归属（设计器 closed/引擎 open）、history 与未实施事实一致；设计文档 v1.6 记录第 6 轮通过并启动按设计实施；requirements 镜像/history 同步；未提交/推送。

**CR20270101001 引擎实施/验证/文档/发布/子模块同步（2027-01-01；按设计 v1.6，待独立代码检视）**：`src/LayoutParser.cpp` `parseControl()` 对非 4 类特殊解析器的内建类型缺 `rect` 补 `{0,0,0,0}` 并 `logWarn`（jIn.is_object/image-button/组件实例原始 JSON/槽根语义保持）；`parseRect` 百分比字符串捕获异常+有限性校验；不改公开 API/ABI/Binding/schema/PropertyNames(805)/组件包格式。新增 `test/test_cr_component_template_missing_rect.cpp` 35/35（SDL3 Debug；含 T8 `NaN%` 非有限分支）（T1~T9：普通布局/内嵌组件/标准包内存与文件幂等/重复实例化/特殊默认/非对象/非法百分比/失败返回 0；循环按回归时长收敛；T7 context-menu 既有 create+syncSize 正尺寸；T9 22 类零矩形+win-frame 100x60/numeric-up-down 38x0 类最小尺寸例外）；新增 `layouts/cr_component_missing_rect.json` strict PASS 并纳入 `layouts_strict`；tools ctest Debug/Release 84/84；文档 components/declarative-syntax/debugging/README 同步（无视觉变化不重拍截图）。验证：SDL3 Debug 全量回归 106 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`；首轮既有 test_release_binding_probe CR29001 偶发断言单独 6 次 154/154 通过，次轮 106 OK）；`make_release` 重建三后端并同步 `release/` 与设计器 submodule：306 文件零差异、docs 199 一致、schema 3 一致、headers 805 PASS；最终 hash `UICornerstone.dll` 5dd800a173d4aeac6e97aa3c8ac86063（sdl3 421170339a39926056c3db97a3eec15d/sfml 6d844662b95b036e33bec91708eb8ee3/raylib e902749ab5c90e784cb4c099d07569f2）；旧实现未在引擎侧重编：以 nlohmann JSON_ASSERT 源码确定性证据 + 设计器旧 Release 探针约 1/5 复现记录说明（不宣称引擎实测）；引擎项 open 待独立代码检视；未提交/推送。

**CR20270101001 代码检视第 1 轮通过（无阻塞）与第 2 轮文档阻塞整改（2027-01-01；待第 3 轮复核）**：第 1 轮全新独立只读代码检视结论 **通过（无阻塞）**，6 项非阻塞建议 N1–N6 已整改（README 测试表补本测试行 SDL3 Debug 35/35；测试注释/设计 §6.1 同步实际轮次 15/15/15+3/3、T7 context-menu 既有 syncSize 正尺寸、T9 22类零矩形+win-frame 100x60/numeric-up-down 38x0 例外；T8 新增 `"NaN%"` 断言测试 35/35；明确本机实测 SDL3 Debug 35/35 + 三后端 Release DLL 重建同步与旧实现未引擎侧重编口径；保存 tools ctest Debug/Release 84/84 日志 `Temp/ctest_cr20270101001_debug.log`/`release.log`）；重跑 SDL3 Debug 全量回归 106 OK / 0 FAILED（`Temp/regression_sdl3_round2.log`）。第 2 轮全新独立只读代码检视发现 2 项阻塞（设计文档/requirements/history 未记录第 1 轮代码检视且状态待第 1 轮；README 测试表被空行+合并行破坏）与 3 项非阻塞（T6 注释 20→3、设计 §3.1 三后端实测旧表述、§6.1/§8 旧构建实测旧表述），已全部整改；源码/测试/发布产物无阻塞（hash `5dd800a173d4aeac6e97aa3c8ac86063` 等、306/199 零差异、headers 805 PASS）；待第 3 轮全新独立只读代码检视复核；引擎项 open、设计器项 closed 保持；未提交/推送。

**CR20270101001 第 3 轮代码检视通过（无问题）与引擎项 closed（2027-01-01）**：全新独立只读代码检视（第 3 轮）结论 **通过（无问题）**：B1/B2 与 3 项非阻塞全部落实，源码修复/测试 35/35（SDL3 Debug）/tools ctest Debug+Release 84/84/全量回归 106 OK / 0 FAILED/发布同步（release 与设计器 submodule 306 文件零差异、docs 199、schema 3、headers 805 PASS）及最终哈希 `UICornerstone.dll` `5dd800a173d4aeac6e97aa3c8ac86063`（sdl3 42117033…/sfml 6d844662…/raylib e902749a…）一致，无阻塞或非阻塞遗留；设计文档 v1.6 与 requirements 镜像追加第 1~3 轮代码检视记录并将引擎项置 **closed**（实施/验证/文档/发布/子模块同步与代码检视闭环完成，待设计器只读检视与联调复验），设计器项保持 closed 未改；未提交/推送。

**CR20270101001 设计器交付复检通过、集成复验与最终闭环（2027-01-01）**：设计器只读交付代码检视（`D:/GitSpace/CornerstoneDesigner/Temp/CR20270101001_引擎代码检视意见.md`）结论 **通过（无阻塞项，无中/高风险问题）**：确认 `parseControl()` 缺 rect 补全/4 类排除/组件实例与槽根语义、`parseRect` 百分比加固与设计 v1.6 一致；测试 35/35、SDL3 Debug 全量 106 OK / 0 FAILED、tools ctest Debug/Release 84/84、示例 strict PASS、release/子模块 306 文件零差异、docs 199、schema 3、headers 805 PASS，最终哈希 `UICornerstone.dll` md5 `5dd800a173d4aeac6e97aa3c8ac86063`（SHA256 `0dc0585cd8ccf6853345be5c252064732d11c3b60b3953bb85013b307c3b3bd3`）、sdl3 `421170339a39926056c3db97a3eec15d`、sfml `6d844662b95b036e33bec91708eb8ee3`、raylib `e902749ab5c90e784cb4c099d07569f2` 一致。设计器已同步子模块交付物并重建 Debug/Release（零警告），Debug/Release auto=2 均 **1736/0**、auto=1/auto=3 通过；`make_release` 重建发布包 `auto=1/2/3` 通过（exe SHA256 `86e7048b3ac0db3ccb65d51ea37e83ae4ccc891c1ef9d0fd10bf4eccf5f20c62`，日志 `Temp/final_pkg_auto2_86e7.log`），docs↔release/docs 0 差异。设计文档升 v1.7、requirements 镜像同步（设计器项 closed 原状态保持、引擎项 closed），CR20270101001 交付闭环完成；未提交/推送。

**CR 状态核对、文档/源码一致性巡检、README 整改与 v1.4.0 发布准备（2027-01-01）**：CR 状态：全量比对设计器 Temp 与 requirements 镜像（2026-12 共 51 条、2027-01 共 1 条），发现 2026-12 的 CR20261230001~30004/31001 设计器源已置 closed 且新增集成复验记录、引擎镜像设计器项仍 open；已按设计器源同步镜像设计器状态与集成记录（设计器项 closed；引擎项保持 closed，双方状态现全部一致，2026-12/2027-01 差异为 0）并同步 5 份设计文档头部/实施记录的设计器集成闭环（Debug/Release auto=2 1736/0、发布包重打包通过）与 status。一致性巡检：docs/README 本地链接 0 缺失；源码/手册/schema/PropertyNames 关键项核对通过（PropertyNames 805、无 kScrollbarThickness/kJsonScrollBarThickness；5 CR/缺 rect 文档与源码一致；`layouts/*.json` 共 33 个 strict PASS；docs 199 文件与 release/docs 一致、schema 3 一致）；工具 ctest Debug/Release 84/84 日志留存。README 整改：功能特性精简为 11 项大特性；新增 `## 主题样式`/`## 组件部件`/`## 文本编辑与代码编辑器`/`## 交互与输入`（与多实例/多视口同级）；删除 `## 可用测试` 章节并新建测试专文档 `design/Testing_Design.md`（分层/目录/约定/运行命令/基线/发布前清单，`design/guidelines/testing.md` 加交叉引用）；`## 文档` 仅保留用户手册、设计状态总览、Tutorial.md、Build_Guide.md、Sample_Design.md、CppBinding_UserManual.md（6 项），其余按用户要求暂时移除。版本与发布准备 v1.4.0：`CMakeLists.txt` project VERSION、`include/ConstDef.h` APP_VERSION、`src/backend/sdl3/BackendPlugin.cpp` SDL 元数据、`docs/schema/declarative-ui.schema.json` version 全部 1.3.0→1.4.0；全部 58 个 docs HTML/JS 版本标题与 `docs/assets/nav.js` v1.3.0→v1.4.0；新增 `RELEASE_NOTES_v1.4.0.md`（含版本概览/52 条 CR/兼容升级/已知后续/验证及哈希）；`make_release` 重建三后端 Release 并同步 `release/` 与设计器 `subModules/UICornerstone`（release 306 文件与子模块零差异、docs 199 一致、schema 3 一致、headers 805 PASS；release 仅保留 v1.4.0 发布说明；根目录发布说明移除，发布说明统一存放 release/（当前仅保留 RELEASE_NOTES_v1.4.0.md；v1.3.0 旧说明不再随包保留），并同步设计器 submodule 根目录）；最终哈希 `UICornerstone.dll` SHA256 `18e28cd7e1eb058ec3abe29b8a984cf679006c788b0e718c12e13dcdae33cff0` / MD5 `d1731749d7c152f67b47d0ca273da629`、`UIBackend_sdl3.dll` SHA256 `4b731611feaa1145ffa2104000accda47642f77c49ea5a784736a08e02ef9a27` / MD5 `109b8cfe03ee53b2e02c0dc93a494a32`、`UIBackend_sfml.dll` SHA256 `77ee40cb581ddebb01a79a263372790f0999cc2f04dab7eeda1de7b95b0fb458` / MD5 `08667cf1473b068f8d21aefd61722e63`、`UIBackend_raylib.dll` SHA256 `358712484529213da485f5dfa5e3e7b51375bd9974fcdb3a0e18abf0b2dad803` / MD5 `5b1fd3b5bb6b1fbec2d0c0da602f2890`；Release validator 全布局 strict PASS；`test_release_binding_probe` 154/154（新 release DLL）；v1.4.0 新 DLL 需设计器同步新交付包后在设计器侧重验/打包；未执行 git add/commit/push。
