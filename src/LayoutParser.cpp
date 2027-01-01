// 由AI(DeepSeek V4 Flash)生成，可能不完整或有错误，请自行检查和修改
#include "LayoutParser.h"
#include "StrictColor.h"
#include "ThemeStyle.h"
#include "ComponentPackageStore.h"
#include "ComponentValidation.h"
#include "PartTypeRegistry.h"
#include "Bench.h"
#include "WinFrame.h"
#include "Dialog.h"
#include "ComboBox.h"
#include "NumericUpDown.h"
#include "LuotiAni.h"
#include "Shape.h"
#include "ListView.h"
#include "StatusBar.h"
#include "ContextMenu.h"
#include "TabControl.h"
#include "CodeEditor.h"
#include "Actor.h"
#include "Menu.h"
#include "Slider.h"
#include "ColorPicker.h"
#include "LayoutEngine.h"
#include "PropertyNames.h"
#include "EmbeddedConfig.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <unordered_set>
#include "PlatformUtils.h"

// CR20261203005/11002：按宿主类型注册内嵌部件；必须在宿主 create 前调用。
static void registerEmbeddedParts(Control* host, const json& j, ControlType type,
                                  std::initializer_list<const char*> keys) {
    if (!host) return;
    UIContext* ctx = host->getContext();
    if (!ctx) return;
    for (const char* key : keys) {
        if (!j.contains(key) || !j[key].is_object()) continue;
        auto cfg = makeEmbeddedConfig(type, key, j[key]);
        if (cfg) ctx->registerEmbeddedConfig(host, cfg);
    }
}

LayoutParser::LayoutParser(DataContext* dataContext)
    : m_dataContext(dataContext), m_currentLineNo(0)
{
}

// ==================== 布局加载 ====================

void LayoutParser::setMaxParseDepth(int depth) {
    if (depth < 1 || depth > 64) {
        logWarn("max-nest-depth out of range (1..64), ignored");
        return;
    }
    m_maxParseDepth = depth;
}

// ==================== CR20261228001：实例组件包作用域解析 ====================

static string makeCanonicalPackageKey(const string& package, const string& packageVersion,
                                     const string& sourceName) {
    auto seg = [](char kind, const string& v) {
        return string(1, kind) + std::to_string(v.size()) + ":" + v + ";";
    };
    return string("P:") + seg('K', package) + seg('V', packageVersion) + seg('S', sourceName);
}

bool LayoutParser::resolveComponentInLayoutScope(const string& type, ComponentResolution& out) const {
    if (ui_component_validation::isReservedControlType(type)) return false;
    auto it = m_components.find(type);
    if (it != m_components.end()) {
        out = ComponentResolution{};
        out.definition = &it->second;
        out.sourceName = type;
        out.displayName = type;
        out.canonicalKey = "L:" + type;
        out.packageScope = false;
        return true;
    }
    if (m_componentPackageStore) {
        ui_component_package::ResolvedSource src;
        if (m_componentPackageStore->findVisibleBinding(type, src) && src.definition) {
            out = ComponentResolution{};
            out.definition = src.definition;
            out.sourceName = src.sourceName;
            out.displayName = type;
            out.package = src.package;
            out.packageVersion = src.packageVersion;
            out.packageScope = true;
            out.canonicalKey = makeCanonicalPackageKey(src.package, src.packageVersion, src.sourceName);
            return true;
        }
    }
    return false;
}

bool LayoutParser::resolveComponentInPackageScope(const string& type, ComponentResolution& out) const {
    if (ui_component_validation::isReservedControlType(type)) return false;
    if (m_componentFrames.empty() || !m_componentFrames.back().packageScope ||
        !m_componentPackageStore)
        return false;
    const ComponentFrame& frame = m_componentFrames.back();
    ui_component_package::ResolvedSource src;
    if (!m_componentPackageStore->findPackageSource(frame.package, frame.packageVersion, type, src) ||
        !src.definition)
        return false;
    out = ComponentResolution{};
    out.definition = src.definition;
    out.sourceName = src.sourceName;
    out.displayName = type;
    out.package = src.package;
    out.packageVersion = src.packageVersion;
    out.packageScope = true;
    out.canonicalKey = makeCanonicalPackageKey(src.package, src.packageVersion, src.sourceName);
    return true;
}

bool LayoutParser::resolveComponentInScope(const string& type, ComponentResolution& out) const {
    if (!m_componentFrames.empty() && m_componentFrames.back().packageScope)
        return resolveComponentInPackageScope(type, out);
    return resolveComponentInLayoutScope(type, out);
}

bool LayoutParser::isComponentInstanceTypeInScope(const string& type) const {
    if (ui_component_validation::isReservedControlType(type)) return false;
    ComponentResolution res;
    return resolveComponentInScope(type, res);
}

shared_ptr<Control> LayoutParser::parseLayout(const string& jsonContent) {
    m_pendingComponentParts.clear();
    m_pendingCheckBoxCaptions.clear();
    m_componentFrames.clear();
    m_componentInstanceIds.clear();
    m_componentInstanceSeq = 0;
    m_componentRootWarned.clear();
    m_pendingContextMenuBindings.clear();
    m_contextMenuById.clear();
    m_duplicateContextMenuIds.clear();
    m_contextMenuWarned.clear();
    m_rawJsonContent = jsonContent;
    m_currentLineNo = 1;
    m_currentJsonPath = "root";
    m_missingHandlerLogged.clear();   // P0-89：诊断去重按次重置

    json j;
    try {
        j = json::parse(jsonContent);
    } catch (const json::parse_error& e) {
        int lineNo = byteOffsetToLineNo(jsonContent, e.byte);
        Platform::Log("[LayoutParser] [Line %d] [root] ERROR: JSON parse error: %s",
            lineNo, e.what());
        return nullptr;
    }

    // CR20261121001：根级 max-nest-depth 单次覆盖（RAII 恢复）
    struct DepthCfgGuard {
        int& target; int saved;
        DepthCfgGuard(int& t) : target(t), saved(t) {}
        ~DepthCfgGuard() { target = saved; }
    } depthCfg(m_maxParseDepth);
    if (j.contains("max-nest-depth")) {
        if (j["max-nest-depth"].is_number_integer()) {
            int d = j["max-nest-depth"].get<int>();
            if (d >= 1 && d <= 64) m_maxParseDepth = d;
            else logWarn("invalid max-nest-depth (1..64), ignored");
        } else {
            logWarn("invalid max-nest-depth type, ignored");
        }
    }

    if (j.contains(PropertyNames::kJsonTheme) && j[PropertyNames::kJsonTheme].is_object()) {
        m_theme.parse(j[PropertyNames::kJsonTheme]);
        if (m_themeRuntime) m_themeRuntime->setTheme(j[PropertyNames::kJsonTheme]);
    } else if (m_themeRuntime) {
        m_themeRuntime->clear();
    }

    // 顶层 viewport 键：显式基准画布 + 初始缩放模式（先 canvas 后 mode，
    // mode 应用时按 canvas 重算根变换）；无实例目标（m_viewportTarget）时忽略
    if (m_viewportTarget != nullptr &&
        j.contains(PropertyNames::kJsonViewport) && j[PropertyNames::kJsonViewport].is_object()) {
        const json& vp = j[PropertyNames::kJsonViewport];
        if (vp.contains(PropertyNames::kJsonWidth) && vp.contains(PropertyNames::kJsonHeight)) {
            float w = vp[PropertyNames::kJsonWidth].get<float>();
            float h = vp[PropertyNames::kJsonHeight].get<float>();
            if (w > 0.0f && h > 0.0f) {
                m_viewportTarget->canvasWidth = w;
                m_viewportTarget->canvasHeight = h;
                // 三层模型：画布基准写入 bench rect（布局空间）；
                // off 下画布恒跟随视口，仅记录声明不生效
                if (m_viewportTarget->bench &&
                    m_viewportTarget->bench->getViewportScaleMode() != Bench::ViewportScaleMode::Off) {
                    m_viewportTarget->bench->setRect(SRect(0, 0, w, h));
                }
            }
        }
        // P0-74①：画布底色（含 alpha=0 透明语义：alpha=0 时不填充/不清屏，UI 透出底层画面）
        if (vp.contains(PropertyNames::kBackground)) {
            m_viewportTarget->viewportBackground = parseColor(vp[PropertyNames::kBackground]);
        }
        // P0-74⑥：画布 id（代码引用；宿主 FindControl(id) 定位根画布）
        if (vp.contains(PropertyNames::kId) && vp[PropertyNames::kId].is_string() &&
            m_viewportTarget->bench != nullptr) {
            const std::string vid = vp[PropertyNames::kId].get<std::string>();
            if (!vid.empty()) {
                m_viewportTarget->controlsById[vid] =
                    reinterpret_cast<UIControlHandle>(static_cast<Control*>(m_viewportTarget->bench));
            }
        }
        // P0-74⑥：画布 id（代码引用；宿主 FindControl(id) 定位根画布）
        if (vp.contains(PropertyNames::kId) && vp[PropertyNames::kId].is_string() &&
            m_viewportTarget->bench != nullptr) {
            const std::string vid = vp[PropertyNames::kId].get<std::string>();
            if (!vid.empty()) {
                m_viewportTarget->controlsById[vid] =
                    reinterpret_cast<UIControlHandle>(static_cast<Control*>(m_viewportTarget->bench));
            }
        }
        if (m_viewportTarget->bench &&
            vp.contains(PropertyNames::kJsonViewportScaleMode) &&
            vp[PropertyNames::kJsonViewportScaleMode].is_string()) {
            std::string sm = vp[PropertyNames::kJsonViewportScaleMode].get<std::string>();
            int mode = 0;
            if (sm == "fit") mode = 1;
            else if (sm == "stretch") mode = 2;
            m_viewportTarget->bench->setViewportScaleMode(
                static_cast<Bench::ViewportScaleMode>(mode));
        }
    }

    // Component system: parse components before layouts
    if (j.contains(PropertyNames::kJsonComponents)) {
        parseComponents(j);
    }

    // Support both "layouts" (component system) and "controls" (original)
    const json* controlsArray = nullptr;
    if (j.contains(PropertyNames::kJsonLayouts) && j[PropertyNames::kJsonLayouts].is_array()) {
        controlsArray = &j[PropertyNames::kJsonLayouts];
    } else if (j.contains(PropertyNames::kJsonControls) && j[PropertyNames::kJsonControls].is_array()) {
        controlsArray = &j[PropertyNames::kJsonControls];
    }

    if (!controlsArray) {
        logError("'controls' or 'layouts' array is required");
        return nullptr;
    }

    const json& controls = *controlsArray;
    if (controls.empty()) {
        logWarn("'controls' or 'layouts' array is empty");
        return nullptr;
    }

    shared_ptr<Control> root = nullptr;
    for (size_t i = 0; i < controls.size(); ++i) {
        auto ctrl = parseControl(controls[i], nullptr, (int)i);
        if (ctrl) {
            root = ctrl;
        }
    }

    // 解析独立的 Dialogs（从 controls 树外管理）
    if (j.contains(PropertyNames::kJsonDialogs) && j[PropertyNames::kJsonDialogs].is_array()) {
        const json& dialogs = j[PropertyNames::kJsonDialogs];
        for (size_t i = 0; i < dialogs.size(); ++i) {
            auto dlg = parseControl(dialogs[i], nullptr, (int)i);
            if (auto pop = dynamic_pointer_cast<Popup>(dlg)) {
                m_dialogs.push_back(pop);
            }
        }
    }
    // CR20261211003：parts 延迟到全部 parseControl 的 DeferRecreate 作用域结束后应用，
    // 确保 setFontSize/setCaption 等能真正 recreate（否则字体已释放、文本缓存仍旧）。
    applyPendingComponentParts();

    // CR20261211005：context-menu-id 延迟绑定（目标/菜单创建顺序无关）
    applyPendingContextMenuBindings();

    // 字体继承后处理：未显式声明 font/fontSize 的控件沿父链继承最近显式值
    resolveFontInheritance(root.get());

    // CR20261212001：继承可能覆盖 CheckBox 内部 caption 的内嵌字体；在所有继承完成后
    // 重放 caption-label 显式 font.name/size，再重建 caption（DeferRecreate 已退出）。
    finalizePendingCheckBoxCaptions();
    return root;
}

shared_ptr<Control> LayoutParser::parseLayoutFile(const fs::path& jsonPath) {
    if (!fs::exists(jsonPath)) {
        Platform::Log("[LayoutParser] ERROR: Layout file not found: %s",
            jsonPath.string().c_str());
        return nullptr;
    }

    ifstream file(jsonPath);
    if (!file.is_open()) {
        Platform::Log("[LayoutParser] ERROR: Failed to open layout file: %s",
            jsonPath.string().c_str());
        return nullptr;
    }

    stringstream buffer;
    buffer << file.rdbuf();
    string content = buffer.str();
    file.close();

    return parseLayout(content);
}

// ==================== ID 查找 ====================

shared_ptr<Control> LayoutParser::findControlById(const string& id) {
    auto it = m_controlsById.find(id);
    if (it != m_controlsById.end()) {
        return it->second;
    }
    return nullptr;
}

vector<string> LayoutParser::getAllControlIds() const {
    vector<string> ids;
    ids.reserve(m_controlsById.size());
    for (const auto& pair : m_controlsById) {
        ids.push_back(pair.first);
    }
    return ids;
}

// ==================== 处理器注册 ====================

void LayoutParser::registerHandler(const string& name,
                                    function<void(shared_ptr<Control>)> handler) {
    m_handlers[name] = move(handler);
}

void LayoutParser::unregisterHandler(const string& name) {
    m_handlers.erase(name);
}

void LayoutParser::clearHandlers() {
    m_handlers.clear();
}

// ==================== 状态管理 ====================

void LayoutParser::clear() {
    if (m_dataContext) m_dataContext->unwatchAll();
    m_controlsById.clear();
    m_menuBars.clear();
    m_dialogs.clear();
    m_popupLifetime.clear();
    m_currentJsonPath.clear();
    m_currentLineNo = 0;
    m_rawJsonContent.clear();
    m_components.clear();
    m_componentSourceLines.clear();
    m_instantiationStack.clear();
    m_pendingComponentParts.clear();
    m_pendingCheckBoxCaptions.clear();
    m_componentFrames.clear();
    m_componentInstanceIds.clear();
    m_componentInstanceSeq = 0;
    m_componentRootWarned.clear();
    m_pendingContextMenuBindings.clear();
    m_contextMenuById.clear();
    m_duplicateContextMenuIds.clear();
    m_contextMenuWarned.clear();
}

void LayoutParser::reset() {
    clear();
    m_handlers.clear();
}

const vector<shared_ptr<MenuBar>>& LayoutParser::getMenuBars() const {
    return m_menuBars;
}

// ==================== 错误追踪 ====================

void LayoutParser::logError(const string& message) const {
    Platform::Log("[LayoutParser] [Line %d] [%s] ERROR: %s",
        m_currentLineNo, m_currentJsonPath.c_str(), message.c_str());
}

void LayoutParser::logWarn(const string& message) const {
    Platform::Log("[LayoutParser] [Line %d] [%s] WARN: %s",
        m_currentLineNo, m_currentJsonPath.c_str(), message.c_str());
}

void LayoutParser::pushJsonPath(const string& segment) {
    if (m_currentJsonPath.empty() || m_currentJsonPath == "root") {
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

int LayoutParser::byteOffsetToLineNo(const string& content, size_t byteOffset) const {
    int line = 1;
    size_t limit = min(byteOffset, content.size());
    for (size_t i = 0; i < limit; ++i) {
        if (content[i] == '\n') {
            line++;
        }
    }
    return line;
}

// ==================== 控件工厂 ====================

shared_ptr<Control> LayoutParser::parseSlotControl(const json& slotJson, const std::string& ownerDesc) {
    if (!slotJson.is_object()) {
        logWarn(ownerDesc + ": slot must be an object, skipped");
        return nullptr;
    }
    json sj = slotJson;
    if (!sj.contains(PropertyNames::kJsonRect)) {
        sj[PropertyNames::kJsonRect] = {
            {PropertyNames::kJsonX, 0}, {PropertyNames::kJsonY, 0},
            {PropertyNames::kJsonW, 0}, {PropertyNames::kJsonH, 0}
        };
    }
    auto ctl = parseControl(sj, nullptr, 0);
    if (!ctl) {
        logWarn(ownerDesc + ": slot parse failed, skipped");
        return nullptr;
    }
    return ctl;
}

shared_ptr<Control> LayoutParser::parseControl(const json& jIn, Control* parent, int index) {
    struct DepthGuard {
        int& d;
        explicit DepthGuard(int& v) : d(v) { ++d; }
        ~DepthGuard() { --d; }
    } depthGuard(m_parseDepth);
    if (m_parseDepth > m_maxParseDepth) {
        logWarn("max-nest-depth exceeded, control skipped");
        return nullptr;
    }
    struct DeferRecreate {
        DeferRecreate() { ControlImpl::beginDeferredRecreate(); }
        ~DeferRecreate() { ControlImpl::endDeferredRecreate(); }
    } deferRecreate;
    string indexPath = "controls[" + to_string(index) + "]";
    pushJsonPath(indexPath);

    if (!jIn.contains(PropertyNames::kJsonType) || !jIn[PropertyNames::kJsonType].is_string()) {
        logError("'type' field is required");
        popJsonPath();
        return nullptr;
    }

    string type = jIn[PropertyNames::kJsonType].get<string>();

    // CR20270101001：23 个内建解析器直接读取 j[rect]；缺 rect 键在 nlohmann const
    // operator[] 下属未定义行为（Debug 断言/Release 偶发访问冲突）。按 schema
    // $defs/rect 约定（可整体缺省，缺省全 0）在内建分派入口补全；4 类自带缺省行为
    // 的解析器（menu-bar/context-menu/splitter/tree-view）与组件实例分派保持原语义。
    json normalized;
    const json* parseInput = &jIn;
    const bool isReservedBuiltin = ui_component_validation::isReservedControlType(type);
    const bool hasOwnRectDefault =
        type == PropertyNames::kControlTypeMenuBar ||
        type == PropertyNames::kControlTypeContextMenu ||
        type == PropertyNames::kControlTypeSplitter ||
        type == PropertyNames::kControlTypeTreeView;
    if (isReservedBuiltin && !hasOwnRectDefault && jIn.is_object() &&
        !jIn.contains(PropertyNames::kJsonRect)) {
        normalized = jIn;
        normalized[PropertyNames::kJsonRect] = {
            { PropertyNames::kJsonX, 0 }, { PropertyNames::kJsonY, 0 },
            { PropertyNames::kJsonW, 0 }, { PropertyNames::kJsonH, 0 }
        };
        parseInput = &normalized;
        logWarn("control type \"" + type +
                "\" missing 'rect', defaulting to {x:0, y:0, w:0, h:0}");
    }
    const json& j = *parseInput;

    shared_ptr<Control> result = nullptr;
    if (type == PropertyNames::kControlTypeLabel) {
        result = parseLabel(j, parent);
    } else if (type == PropertyNames::kControlTypeButton) {
        result = parseButton(j, parent);
    } else if (type == PropertyNames::kControlTypeImageButton) {
        // P0-31：image-button 已移除——降级为 button（同语法）+ 迁移提示（保留一个版本）
        logWarn("image-button 类型已移除，按 button 处理；请迁移为 button + 四态图（normal/hover/pressed/disabled-image）");
        result = parseButton(j, parent);
    } else if (type == PropertyNames::kControlTypeImage) {
        result = parseImage(j, parent);
    } else if (type == PropertyNames::kControlTypeShape) {
        result = parseShape(j, parent);
    } else if (type == PropertyNames::kControlTypeStatusBar) {
        result = parseStatusBar(j, parent);
    } else if (type == PropertyNames::kControlTypeAnimation) {
        result = parseAnimation(j, parent);
    } else if (type == PropertyNames::kControlTypeEditBox) {
        result = parseEditBox(j, parent);
    } else if (type == PropertyNames::kControlTypeComboBox) {
        result = parseComboBox(j, parent);
    } else if (type == PropertyNames::kControlTypeTextArea) {
        result = parseTextArea(j, parent);
    } else if (type == PropertyNames::kControlTypeCodeEditor) {
        result = parseCodeEditor(j, parent);
    } else if (type == PropertyNames::kControlTypeCheckBox) {
        result = parseCheckBox(j, parent);
    } else if (type == PropertyNames::kControlTypeProgressBar) {
        result = parseProgressBar(j, parent);
    } else if (type == PropertyNames::kControlTypeSlider) {
        result = parseSlider(j, parent);
    } else if (type == PropertyNames::kControlTypeScrollBar) {
        result = parseScrollBar(j, parent);
    } else if (type == PropertyNames::kControlTypePanel) {
        result = parsePanel(j, parent);
    } else if (type == PropertyNames::kControlTypeWinFrame) {
        result = parseWinFrame(j, parent);
    } else if (type == PropertyNames::kControlTypeColorPicker) {
        result = parseColorPicker(j, parent);
    } else if (type == PropertyNames::kControlTypePopup) {
        result = parsePopup(j, parent);
    } else if (type == PropertyNames::kControlTypeConfirmPopup) {
        result = parseConfirmPopup(j, parent);
    } else if (type == PropertyNames::kControlTypeDialog) {
        result = parseDialog(j, parent);
    } else if (type == PropertyNames::kControlTypeContextMenu) {   // P0-45：独立声明（挂父、隐藏）
        result = parseContextMenu(j, parent);
    } else if (type == PropertyNames::kControlTypeMenuBar) {
        auto menuBar = parseMenuBar(j, parent);
        if (menuBar) {
            // 容器 children 内（parent 非空，如 v-flow 布局）：正常返回挂树，
            // setParent 自动切换手动定位参与布局引擎重排（弹出面板顶层挂载机制保证不被裁剪）；
            // 顶层裸用（parent 为 null）：保持"独立存储 + 调用方挂 BENCH 顶层"的旧语义（兼容 test_layout 等）
            if (parent == nullptr) {
                m_menuBars.push_back(menuBar);
                result = nullptr;
                popJsonPath();
                return nullptr;
            }
            result = menuBar;
        }
    } else if (type == PropertyNames::kControlTypeNumericUpDown) {
        result = parseNumericUpDown(j, parent);
    } else if (type == PropertyNames::kControlTypeSplitter) {
        result = parseSplitter(j, parent);
    } else if (type == PropertyNames::kControlTypeTreeView) {
        result = parseTreeView(j, parent);
    } else if (type == PropertyNames::kControlTypeListView) {
        result = parseListView(j, parent);
    } else if (type == PropertyNames::kControlTypeTabControl) {
        result = parseTabControl(j, parent);
    } else {
        ComponentResolution res;
        if (resolveComponentInScope(type, res)) {
            result = instantiateComponent(res, j, parent, index);
        } else {
            logWarn("unknown control type \"" + type + "\", skipping");
            popJsonPath();
            return nullptr;
        }
    }

    popJsonPath();

    // P0-81：解析期上下文绑定——构造后立即挂目标实例上下文（与 CABI CreateXxx 以 bench 为父等价；
    // 会触发 recreate 链取目标实例 renderDevice/provider；两阶段守卫不变）。
    // 顶层裸 MenuBar 分支已提前 return nullptr（入 m_menuBars，由挂 BENCH 路径承担），天然豁免。
    adoptContext(result);

    // CR20261211005：context-menu-id 显式模式（延迟绑定，优先于同目标旧强/弱绑定与内嵌菜单）
    bool queuedIdBinding = false;
    if (result && j.contains(PropertyNames::kJsonContextMenuId)) {
        const auto& idVal = j[PropertyNames::kJsonContextMenuId];
        const string targetId = j.value(PropertyNames::kId, string());
        if (idVal.is_string() && !idVal.get<string>().empty()) {
            if (dynamic_cast<ContextMenu*>(result.get())) {
                // ContextMenu 自身不作为绑定目标：忽略并跳过内嵌创建（防自引用/环）
                warnContextMenuOnce("self:" + targetId,
                                    "context-menu-id ignored on context-menu control \"" + targetId + "\"");
                queuedIdBinding = true;
            } else if (auto* ci = dynamic_cast<ControlImpl*>(result.get())) {
                const string menuId = idVal.get<string>();
                // P0-1：进入显式 ID 模式即刻清除已有强/弱绑定并移除该目标旧 pending
                ci->clearContextMenuBinding();
                erasePendingContextMenuForTarget(ci);
                if (j.contains(PropertyNames::kJsonContextMenu) &&
                    j[PropertyNames::kJsonContextMenu].is_object()) {
                    warnContextMenuOnce("precedence:" + targetId,
                        "both context-menu-id and context-menu present on control \"" + targetId +
                        "\"; context-menu-id takes precedence");
                }
                auto targetSp = std::dynamic_pointer_cast<ControlImpl>(result);
                m_pendingContextMenuBindings.push_back(
                    {targetSp, menuId, targetId, m_currentJsonPath});
                queuedIdBinding = true;
            }
        } else {
            warnContextMenuOnce("invalid:" + targetId,
                                "context-menu-id must be a non-empty string; ignored (control \"" + targetId + "\")");
        }
    }

    // 右键上下文菜单（决策点 2-C）：控件级 "contextMenu" 键（内嵌 items，复用 populateMenuPanel）
    if (result && !queuedIdBinding &&
        j.contains(PropertyNames::kJsonContextMenu) && j[PropertyNames::kJsonContextMenu].is_object()) {
        auto cm = make_shared<ContextMenu>(parent, 1.f, 1.f);
        const auto& cmj = j[PropertyNames::kJsonContextMenu];
        if (cmj.contains(PropertyNames::kItems) && cmj[PropertyNames::kItems].is_array()) {
            populateMenuPanel(cm->getMenuPanel(), cmj[PropertyNames::kItems], 1.f, 1.f);
        }
        if (auto* ci = dynamic_cast<ControlImpl*>(result.get())) {
            ci->setContextMenu(cm);
            // 外层内嵌强绑定覆盖模板先前 pending 局部 ID 弱绑定（不因后置弱绑定反向覆盖）
            erasePendingContextMenuForTarget(ci);
        }
    }

    return result;
}

// ==================== Label ====================

shared_ptr<Label> LayoutParser::parseLabel(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto label = make_shared<Label>(parent, rect, xScale, yScale);
    adoptContext(label);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(label, PropertyNames::kThemeCatLabel);
    m_theme.applyFont(label, PropertyNames::kThemeCatLabel);
    parseCommonProperties(label, j);

    // caption
    if (j.contains(PropertyNames::kCaption) && j[PropertyNames::kCaption].is_string()) {
        label->setCaption(j[PropertyNames::kCaption].get<string>());
    }

    // alignment
    if (j.contains(PropertyNames::kJsonAlignment) && j[PropertyNames::kJsonAlignment].is_string()) {
        label->setAlignmentMode(parseAlignment(j[PropertyNames::kJsonAlignment].get<string>()));
    }

    // font
    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        pushJsonPath(PropertyNames::kFont);
        const json& font = j[PropertyNames::kFont];
        if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
            label->setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
        }
        if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
            label->setFontSize(font[PropertyNames::kJsonSize].get<int>());
        }
        if (font.contains(PropertyNames::kJsonStyle) && (font[PropertyNames::kJsonStyle].is_string() || font[PropertyNames::kJsonStyle].is_array())) {
            label->SetFontStyle(parseFontStyle(font[PropertyNames::kJsonStyle]));
        }
        popJsonPath();
    }

    // fontResource：内存字体引用（String 属性 font-resource，两阶段：create() 补读）
    if (j.contains(PropertyNames::kFontResource) && j[PropertyNames::kFontResource].is_string()) {
        label->setStringProperty(PropertyNames::kFontResource,
                                 j[PropertyNames::kFontResource].get<string>().c_str());
    }

    // fontFile：任意字体文件路径（String 属性 font-file，两阶段：create() 补读）
    if (j.contains(PropertyNames::kFontFile) && j[PropertyNames::kFontFile].is_string()) {
        label->setStringProperty(PropertyNames::kFontFile,
                                 j[PropertyNames::kFontFile].get<string>().c_str());
    }

    // shadow
    if (j.contains(PropertyNames::kShadow) && j[PropertyNames::kShadow].is_object()) {
        pushJsonPath(PropertyNames::kShadow);
        const json& shadow = j[PropertyNames::kShadow];
        label->setShadow(shadow.value(PropertyNames::kEnabled, false));
        if (shadow.contains(PropertyNames::kJsonOffset) && shadow[PropertyNames::kJsonOffset].is_object()) {
            float ox = shadow[PropertyNames::kJsonOffset].value(PropertyNames::kJsonX, 1.0f);
            float oy = shadow[PropertyNames::kJsonOffset].value(PropertyNames::kJsonY, 1.0f);
            label->setShadowOffset(SPoint(ox, oy));
        }
        popJsonPath();
    }

    // clickable（Label 属性系统既有键，JSON 此前漏解析）
    if (j.contains(PropertyNames::kClickable) && j[PropertyNames::kClickable].is_boolean()) {
        label->setClickable(j[PropertyNames::kClickable].get<bool>());
    }

    // lineHeight
    if (j.contains(PropertyNames::kLineHeight) && j[PropertyNames::kLineHeight].is_number()) {
        label->setLineHeight(j[PropertyNames::kLineHeight].get<int>());
    }

    // lineSpacingRatio
    if (j.contains(PropertyNames::kLineSpacingRatio) && j[PropertyNames::kLineSpacingRatio].is_number()) {
        label->setLineSpacingRatio(j[PropertyNames::kLineSpacingRatio].get<float>());
    }

    // enableExpand
    if (j.contains(PropertyNames::kJsonEnableExpand) && j[PropertyNames::kJsonEnableExpand].is_boolean()) {
        label->setEnableExpand(j[PropertyNames::kJsonEnableExpand].get<bool>());
    }

    // debugDraw
    if (j.contains(PropertyNames::kDebugDraw) && j[PropertyNames::kDebugDraw].is_boolean()) {
        label->setDebugDraw(j[PropertyNames::kDebugDraw].get<bool>());
    }

    // events
    parseEvents(label, j);
    parseBindings(label, j);

    // id
    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = label;
    }

    label->create();

    return label;
}

// ==================== Animation (LuotiAni) ====================

shared_ptr<Control> LayoutParser::parseAnimation(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto ani = make_shared<LuotiAni>(parent, xScale, yScale);
    adoptContext(ani);   // P0-81：构造即绑定目标实例上下文
    ani->setRect(rect);
    m_theme.applyCommonColors(ani, PropertyNames::kThemeCatPanel);
    parseCommonProperties(ani, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = ani;
    }

    // 动画描述文件路径（"path"）；w/h 传 0 → prepare 回退到画布尺寸。
    // parse 阶段尚无渲染设备：只解析描述（loadFromFile），挂树后由
    // LuotiAni::setRenderDevice 补 prepare（与 C ABI CreateAnimation 一致：
    // 创建后不自动播放，SetBool "playing" 控制）
    if (j.contains(PropertyNames::kJsonPath) && j[PropertyNames::kJsonPath].is_string()) {
        string p = j[PropertyNames::kJsonPath].get<string>();
        try {
            // 原值直传：basePath 解析与 provider: 分流统一在 loadFromFile（P0-21 原值读回）
            ani->loadFromFile(fs::u8path(p));   // P0-102：UTF-8 路径
        } catch (...) {
            logWarn("animation load failed: " + p);
            return nullptr;
        }
    }
    // 与 parseButton 内嵌 luotiAni 一致：JSON "playing": true → 挂树补 prepare 后自动播放
    if (j.contains(PropertyNames::kPlaying)) {
        ani->setBoolProperty(PropertyNames::kPlaying, j[PropertyNames::kPlaying].get<bool>() ? 1 : 0);
    }
    // CR20261209001：事件绑定放在 path 分支之外，占位动画（无 path）也先绑定；
    // load 失败已提前返回 nullptr，不注册悬挂回调。
    parseEvents(ani, j);
    return ani;
}

// ==================== Image（Actor 独立节点） ====================

shared_ptr<Control> LayoutParser::parseShape(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto shape = make_shared<Shape>(parent, rect, xScale, yScale);
    adoptContext(shape);   // P0-81：构造即绑定目标实例上下文
    m_theme.applyCommonColors(shape, PropertyNames::kThemeCatPanel);
    parseCommonProperties(shape, j);

    // CR20261117001：图元裁剪开关（默认 true）
    if (j.contains(PropertyNames::kClipShape) && j[PropertyNames::kClipShape].is_boolean())
        shape->setBoolProperty(PropertyNames::kClipShape, j[PropertyNames::kClipShape].get<bool>() ? 1 : 0);

    // 形状类型
    if (j.contains(PropertyNames::kShape) && j[PropertyNames::kShape].is_string()) {
        const std::string& st = j[PropertyNames::kShape].get<std::string>();
        if (st == PropertyNames::kShapeRect)              shape->setShape(ShapeType::Rect);
        else if (st == PropertyNames::kShapeFilledRect)   shape->setShape(ShapeType::FilledRect);
        else if (st == PropertyNames::kShapeRoundRect)    shape->setShape(ShapeType::RoundRect);
        else if (st == PropertyNames::kShapeCircle)       shape->setShape(ShapeType::Circle);
        else if (st == PropertyNames::kShapeEllipse)      shape->setShape(ShapeType::Ellipse);
        else if (st == PropertyNames::kShapePolyline)     shape->setShape(ShapeType::Polyline);
        else if (st == PropertyNames::kShapePolygon)      shape->setShape(ShapeType::Polygon);
        else logWarn("shape: unknown shape \"" + st + "\", keep default rect");
    }
    // 颜色（hex 字符串复用现有 parseColor 链路）
    if (j.contains(PropertyNames::kFill) && j[PropertyNames::kFill].is_string())
        shape->setFillColor(parseColor(j[PropertyNames::kFill]));
    if (j.contains(PropertyNames::kStroke) && j[PropertyNames::kStroke].is_string())
        shape->setStrokeColor(parseColor(j[PropertyNames::kStroke]));
    // 数值参数
    if (j.contains(PropertyNames::kJsonLineWidth) && j[PropertyNames::kJsonLineWidth].is_number())
        shape->setLineWidth(j[PropertyNames::kJsonLineWidth].get<float>());
    if (j.contains(PropertyNames::kRadius) && j[PropertyNames::kRadius].is_number())
        shape->setRadius(j[PropertyNames::kRadius].get<float>());
    if (j.contains(PropertyNames::kRingWidth) && j[PropertyNames::kRingWidth].is_number())
        shape->setRingWidth(j[PropertyNames::kRingWidth].get<float>());
    // 点集（本地像素，决策 3.3）
    if (j.contains(PropertyNames::kJsonPoints) && j[PropertyNames::kJsonPoints].is_array()) {
        std::vector<Shape::SPointF> pts;
        for (const auto& p : j[PropertyNames::kJsonPoints]) {
            if (p.is_object() && p.contains(PropertyNames::kJsonX) && p.contains(PropertyNames::kJsonY) &&
                p[PropertyNames::kJsonX].is_number() && p[PropertyNames::kJsonY].is_number())
                pts.push_back({p[PropertyNames::kJsonX].get<float>(), p[PropertyNames::kJsonY].get<float>()});
        }
        if (!pts.empty()) shape->setPoints(pts);
    }

    // 多图元（组合图形）：非空时替代单图元渲染
    if (j.contains(PropertyNames::kPrimitives) && j[PropertyNames::kPrimitives].is_array()) {
        pushJsonPath(PropertyNames::kPrimitives);
        for (const auto& pj : j[PropertyNames::kPrimitives]) {
            if (!pj.is_object()) continue;
            ShapeType t = ShapeType::Rect;
            const std::string st = pj.value(PropertyNames::kShape, std::string());
            if (!shapeTypeFromString(st, t)) {
                logWarn("shape primitive: unknown shape \"" + st + "\", skipped");
                continue;
            }
            SRect lr(0, 0, 0, 0);
            if (pj.contains(PropertyNames::kJsonRect) && pj[PropertyNames::kJsonRect].is_array() &&
                pj[PropertyNames::kJsonRect].size() >= 4) {
                const auto& ra = pj[PropertyNames::kJsonRect];
                lr = SRect(ra[0].get<float>(), ra[1].get<float>(),
                           ra[2].get<float>(), ra[3].get<float>());
            }
            const int idx = shape->addPrimitive(t, lr);
            if (pj.contains(PropertyNames::kFill) && pj[PropertyNames::kFill].is_string())
                shape->setPrimitiveFill(idx, parseColor(pj[PropertyNames::kFill]));
            if (pj.contains(PropertyNames::kStroke) && pj[PropertyNames::kStroke].is_string())
                shape->setPrimitiveStroke(idx, parseColor(pj[PropertyNames::kStroke]));
            if (pj.contains(PropertyNames::kJsonLineWidth) && pj[PropertyNames::kJsonLineWidth].is_number())
                shape->setPrimitiveLineWidth(idx, pj[PropertyNames::kJsonLineWidth].get<float>());
            if (pj.contains(PropertyNames::kRadius) && pj[PropertyNames::kRadius].is_number())
                shape->setPrimitiveRadius(idx, pj[PropertyNames::kRadius].get<float>());
            if (pj.contains(PropertyNames::kRingWidth) && pj[PropertyNames::kRingWidth].is_number())
                shape->setPrimitiveRingWidth(idx, pj[PropertyNames::kRingWidth].get<float>());
            if (pj.contains(PropertyNames::kJsonPoints) && pj[PropertyNames::kJsonPoints].is_array()) {
                std::vector<Shape::SPointF> pts;
                for (const auto& p : pj[PropertyNames::kJsonPoints]) {
                    if (p.is_object() && p.contains(PropertyNames::kJsonX) && p.contains(PropertyNames::kJsonY) &&
                        p[PropertyNames::kJsonX].is_number() && p[PropertyNames::kJsonY].is_number())
                        pts.push_back({p[PropertyNames::kJsonX].get<float>(), p[PropertyNames::kJsonY].get<float>()});
                }
                if (!pts.empty()) shape->setPrimitivePoints(idx, pts);
            }
        }
        popJsonPath();
    }

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<std::string>()] = shape;

    shape->create();
    return shape;
}

shared_ptr<Control> LayoutParser::parseListView(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto lv = make_shared<ListView>(parent, rect, xScale, yScale);
    adoptContext(lv);   // P0-81：构造即绑定目标实例上下文
    m_theme.applyCommonColors(lv, PropertyNames::kThemeCatPanel);
    parseCommonProperties(lv, j);

    // 属性（§5.6 矩阵一期全量）
    if (j.contains(PropertyNames::kMode) && j[PropertyNames::kMode].is_string()) {
        const string m = j[PropertyNames::kMode].get<string>();
        if (m == PropertyNames::kModeSingle) lv->setMode(ListView::Mode::Single);
        else if (m == PropertyNames::kModeMulti) lv->setMode(ListView::Mode::Multi);
        else logWarn("list-view: unknown mode \"" + m + "\"");
    }
    if (j.contains(PropertyNames::kMultiSelect) && j[PropertyNames::kMultiSelect].is_boolean())
        lv->setMultiSelect(j[PropertyNames::kMultiSelect].get<bool>());
    if (j.contains(PropertyNames::kSelectedIndex) && j[PropertyNames::kSelectedIndex].is_number_integer())
        lv->setSelectedRow(j[PropertyNames::kSelectedIndex].get<int>());
    if (j.contains(PropertyNames::kCycleNavigation) && j[PropertyNames::kCycleNavigation].is_boolean())
        lv->setCycleNavigation(j[PropertyNames::kCycleNavigation].get<bool>());
    if (j.contains(PropertyNames::kRowHeight) && j[PropertyNames::kRowHeight].is_number())
        lv->setRowHeight(j[PropertyNames::kRowHeight].get<float>());
    if (j.contains(PropertyNames::kHeaderHeight) && j[PropertyNames::kHeaderHeight].is_number())
        lv->setHeaderHeight(j[PropertyNames::kHeaderHeight].get<float>());
    // P0-56：控件级表头样式（header-text/background/shadow + offset-x/y）
    if (j.contains(PropertyNames::kHeaderText) && j[PropertyNames::kHeaderText].is_string())
        lv->setColorProperty(PropertyNames::kHeaderText, parseColor(j[PropertyNames::kHeaderText]));
    if (j.contains(PropertyNames::kHeaderBackground) && j[PropertyNames::kHeaderBackground].is_string())
        lv->setColorProperty(PropertyNames::kHeaderBackground, parseColor(j[PropertyNames::kHeaderBackground]));
    if (j.contains(PropertyNames::kHeaderShadow) && j[PropertyNames::kHeaderShadow].is_string())
        lv->setColorProperty(PropertyNames::kHeaderShadow, parseColor(j[PropertyNames::kHeaderShadow]));
    if (j.contains(PropertyNames::kHeaderShadowOffsetX) && j[PropertyNames::kHeaderShadowOffsetX].is_number())
        lv->setFloatProperty(PropertyNames::kHeaderShadowOffsetX, j[PropertyNames::kHeaderShadowOffsetX].get<float>());
    if (j.contains(PropertyNames::kHeaderShadowOffsetY) && j[PropertyNames::kHeaderShadowOffsetY].is_number())
        lv->setFloatProperty(PropertyNames::kHeaderShadowOffsetY, j[PropertyNames::kHeaderShadowOffsetY].get<float>());
    if (j.contains(PropertyNames::kGridlines) && j[PropertyNames::kGridlines].is_boolean())
        lv->setGridlines(j[PropertyNames::kGridlines].get<bool>());
    if (j.contains(PropertyNames::kHorizontalGridlines) && j[PropertyNames::kHorizontalGridlines].is_boolean())
        lv->setHorizontalGridlines(j[PropertyNames::kHorizontalGridlines].get<bool>());
    if (j.contains(PropertyNames::kJsonHover) && j[PropertyNames::kJsonHover].is_boolean())
        lv->setHoverHighlight(j[PropertyNames::kJsonHover].get<bool>());
    if (j.contains(PropertyNames::kMinColumnWidth) && j[PropertyNames::kMinColumnWidth].is_number())
        lv->setMinColumnWidth(j[PropertyNames::kMinColumnWidth].get<float>());
    // P0-111：就地编辑属性
    if (j.contains(PropertyNames::kCellEditing) && j[PropertyNames::kCellEditing].is_boolean())
        lv->setBoolProperty(PropertyNames::kCellEditing, j[PropertyNames::kCellEditing].get<bool>() ? 1 : 0);
    if (j.contains(PropertyNames::kEditableColumns) && j[PropertyNames::kEditableColumns].is_string())
        lv->setStringProperty(PropertyNames::kEditableColumns, j[PropertyNames::kEditableColumns].get<string>().c_str());
    if (j.contains(PropertyNames::kReadOnlyColumns) && j[PropertyNames::kReadOnlyColumns].is_string())
        lv->setStringProperty(PropertyNames::kReadOnlyColumns, j[PropertyNames::kReadOnlyColumns].get<string>().c_str());
    if (j.contains(PropertyNames::kReadOnlyRowIds) && j[PropertyNames::kReadOnlyRowIds].is_string())
        lv->setStringProperty(PropertyNames::kReadOnlyRowIds, j[PropertyNames::kReadOnlyRowIds].get<string>().c_str());

    // columns [{title,width,sortable,(icon 一期暂缓：StatusBar icon 机制未落地)}]
    if (j.contains(PropertyNames::kJsonColumns) && j[PropertyNames::kJsonColumns].is_array()) {
        for (const auto& cj : j[PropertyNames::kJsonColumns]) {
            const string title = cj.value(PropertyNames::kTitle, string());
            const float width = cj.value(PropertyNames::kJsonWidth, 100.0f);
            const bool sortable = cj.value(PropertyNames::kJsonSortable, false);
            const int ci = lv->addColumn(title, width, sortable);
            if (cj.contains(PropertyNames::kJsonLeadingControl) && cj[PropertyNames::kJsonLeadingControl].is_object()) {
                json lcJson = cj[PropertyNames::kJsonLeadingControl];
                // 占位 rect 用最终槽尺寸，避免 DeferRecreate 跳过 Label 的居中重排
                if (!lcJson.contains(PropertyNames::kJsonRect)) {
                    const float slot = std::max(0.0f, lv->getHeaderHeight() -
                        2.0f * ConstDef::LIST_ICON_SLOT_INSET);
                    lcJson[PropertyNames::kJsonRect] = {
                        {PropertyNames::kJsonX, 0}, {PropertyNames::kJsonY, 0},
                        {PropertyNames::kJsonW, slot}, {PropertyNames::kJsonH, slot}
                    };
                }
                auto slot = parseSlotControl(lcJson, "list-view column leadingControl");
                if (slot) lv->setColumnLeadingControl(ci, slot);
            }
            if (cj.contains(PropertyNames::kJsonIcon))
                logWarn("list-view: column icon deferred (StatusBar icon mechanism pending), skipped");
            // P0-56：per-column 表头样式（与控件级同名同义，作用域=该列）
            if (cj.contains(PropertyNames::kHeaderText) && cj[PropertyNames::kHeaderText].is_string()) {
                HeaderStyle st = lv->getColumnHeaderStyle(ci);
                st.textColor = parseColor(cj[PropertyNames::kHeaderText]);
                st.hasTextColor = true;
                lv->setColumnHeaderStyle(ci, st);
            }
            if (cj.contains(PropertyNames::kHeaderBackground) && cj[PropertyNames::kHeaderBackground].is_string())
                lv->setColumnHeaderBackground(ci, parseColor(cj[PropertyNames::kHeaderBackground]));
            if (cj.contains(PropertyNames::kHeaderShadow) && cj[PropertyNames::kHeaderShadow].is_string()) {
                const float sox = cj.value(PropertyNames::kHeaderShadowOffsetX, 1.0f);
                const float soy = cj.value(PropertyNames::kHeaderShadowOffsetY, 1.0f);
                lv->setColumnHeaderShadow(ci, parseColor(cj[PropertyNames::kHeaderShadow]), sox, soy);
            }
            // P0-66①：列头字号 / 字体名
            if (cj.contains(PropertyNames::kHeaderFontSize) && cj[PropertyNames::kHeaderFontSize].is_number()) {
                HeaderStyle st = lv->getColumnHeaderStyle(ci);
                st.fontSize = cj[PropertyNames::kHeaderFontSize].get<int>();
                lv->setColumnHeaderStyle(ci, st);
            }
            if (cj.contains(PropertyNames::kHeaderFontName) && cj[PropertyNames::kHeaderFontName].is_string())
                lv->setColumnHeaderFontName(ci, FontNameFromString(cj[PropertyNames::kHeaderFontName].get<string>().c_str()));
        }
    }
    // sortColumn/sortAscending（初始排序状态；列存在后触发重排）
    if (j.contains(PropertyNames::kSortColumn) && j[PropertyNames::kSortColumn].is_number_integer()) {
        lv->setSortColumn(j[PropertyNames::kSortColumn].get<int>());
        if (j.contains(PropertyNames::kSortAscending) && j[PropertyNames::kSortAscending].is_boolean())
            lv->setSortAscending(j[PropertyNames::kSortAscending].get<bool>());
    }

    // rows [{id,cells[](字符串或对象样式),cellControls}]
    if (j.contains(PropertyNames::kJsonRows) && j[PropertyNames::kJsonRows].is_array()) {
        for (const auto& rj : j[PropertyNames::kJsonRows]) {
            const string id = rj.value(PropertyNames::kId, string());
            vector<string> cells;
            const json* cellsJson = nullptr;
            if (rj.contains(PropertyNames::kJsonCells) && rj[PropertyNames::kJsonCells].is_array()) {
                cellsJson = &rj[PropertyNames::kJsonCells];
                for (const auto& c : *cellsJson) {
                    if (c.is_string()) cells.push_back(c.get<string>());
                    else if (c.is_object()) cells.push_back(c.value(PropertyNames::kText, string()));   // P0-66②：对象 cell 取 text
                    else cells.push_back(string());
                }
            }
            if (cells.empty() && !id.empty()) cells.push_back(id);   // 单列兜底
            lv->addRow(id, cells);
            const int rowIdx0 = lv->getRowCount() - 1;
            if (rj.contains(PropertyNames::kJsonLeadingControl) && rj[PropertyNames::kJsonLeadingControl].is_object()) {
                json lcJson = rj[PropertyNames::kJsonLeadingControl];
                if (!lcJson.contains(PropertyNames::kJsonRect)) {
                    const float slot = std::max(0.0f, lv->getRowHeight() -
                        2.0f * ConstDef::LIST_ICON_SLOT_INSET);
                    lcJson[PropertyNames::kJsonRect] = {
                        {PropertyNames::kJsonX, 0}, {PropertyNames::kJsonY, 0},
                        {PropertyNames::kJsonW, slot}, {PropertyNames::kJsonH, slot}
                    };
                }
                auto slot = parseSlotControl(lcJson, "list-view row leadingControl");
                if (slot) lv->setRowLeadingControl(rowIdx0, slot);
            }

            // P0-66②：对象 cell 样式解析（粒度组合式写入；行已存在后应用）
            if (cellsJson) {
                const int rowIdx = lv->getRowCount() - 1;
                const int colCount = (int)cellsJson->size();
                for (int cIdx = 0; cIdx < colCount; ++cIdx) {
                    const auto& c = (*cellsJson)[cIdx];
                    if (!c.is_object()) continue;
                    if (c.contains(PropertyNames::kItemBackgroundColor)) {
                        const auto& bc = c[PropertyNames::kItemBackgroundColor];
                        if (bc.is_string()) {
                            lv->setCellBackgroundColor(rowIdx, cIdx, parseColor(bc));
                        } else if (bc.is_object()) {   // 对象四态（cells 支持 normal/hover；pressed/disabled 忽略）
                            if (bc.contains(PropertyNames::kStateKeyNormal) && bc[PropertyNames::kStateKeyNormal].is_string())
                                lv->setCellBackgroundColor(rowIdx, cIdx, parseColor(bc[PropertyNames::kStateKeyNormal]));
                            if (bc.contains(PropertyNames::kStateKeyHover) && bc[PropertyNames::kStateKeyHover].is_string())
                                lv->setCellHoverBackgroundColor(rowIdx, cIdx, parseColor(bc[PropertyNames::kStateKeyHover]));
                        }
                    }
                    if (c.contains(PropertyNames::kHoverBackgroundColor) && c[PropertyNames::kHoverBackgroundColor].is_string())
                        lv->setCellHoverBackgroundColor(rowIdx, cIdx, parseColor(c[PropertyNames::kHoverBackgroundColor]));
                    if (c.contains(PropertyNames::kItemTextColor) && c[PropertyNames::kItemTextColor].is_string())
                        lv->setCellTextColor(rowIdx, cIdx, parseColor(c[PropertyNames::kItemTextColor]));
                    if (c.contains(PropertyNames::kFontSize) && c[PropertyNames::kFontSize].is_number())
                        lv->setCellFontSize(rowIdx, cIdx, c[PropertyNames::kFontSize].get<int>());
                    if (c.contains(PropertyNames::kItemFontName) && c[PropertyNames::kItemFontName].is_string())
                        lv->setCellFontName(rowIdx, cIdx, FontNameFromString(c[PropertyNames::kItemFontName].get<string>().c_str()));
                    if (c.contains(PropertyNames::kTextShadow) && c[PropertyNames::kTextShadow].is_string()) {
                        const float sox = c.value(PropertyNames::kItemTextShadowOffsetX, 1.0f);
                        const float soy = c.value(PropertyNames::kItemTextShadowOffsetY, 1.0f);
                        lv->setCellShadow(rowIdx, cIdx, parseColor(c[PropertyNames::kTextShadow]), sox, soy);
                    }
                }
            }
            const int rowIdx = lv->getRowCount() - 1;
            if (rj.contains(PropertyNames::kJsonIcon))
                logWarn("list-view: row icon deferred (StatusBar icon mechanism pending), skipped");
            // cellControls: [{"col":0,"control":{...}}]
            if (rj.contains(PropertyNames::kJsonCellControls) && rj[PropertyNames::kJsonCellControls].is_array()) {
                for (const auto& cc : rj[PropertyNames::kJsonCellControls]) {
                    if (!cc.is_object() || !cc.contains(PropertyNames::kJsonCol) || !cc[PropertyNames::kJsonCol].is_number_integer() ||
                        !cc.contains(PropertyNames::kJsonControl) || !cc[PropertyNames::kJsonControl].is_object())
                        continue;
                    json lcJson = cc[PropertyNames::kJsonControl];
                    const int col = cc[PropertyNames::kJsonCol].get<int>();
                    const std::string layout = cc.value(PropertyNames::kLayout, PropertyNames::kCellLayoutLeading);
                    const bool fill = (layout == PropertyNames::kCellLayoutFill);
                    // 占位 rect 直接给最终槽尺寸：解析期 DeferRecreate 会跳过后续 setRect 的
                    // Label 重排，0×0 占位会让内嵌 caption 的居中偏移残留。
                    if (!lcJson.contains(PropertyNames::kJsonRect)) {
                        const float rowH = lv->getRowHeight();
                        float colW = lv->getRect().width;
                        if (lv->getMode() == ListView::Mode::Multi && col >= 0 && col < lv->getColumnCount())
                            colW = lv->getColumns()[col].width;
                        const float slot = rowH - 8.0f;
                        const float w = fill ? std::max(0.0f, colW - 4.0f) : std::min(slot, std::max(0.0f, colW - 8.0f));
                        const float h = fill ? std::max(0.0f, rowH - 2.0f) : std::max(0.0f, slot);
                        lcJson[PropertyNames::kJsonRect] = {
                            {PropertyNames::kJsonX, 0}, {PropertyNames::kJsonY, 0},
                            {PropertyNames::kJsonW, w}, {PropertyNames::kJsonH, h}
                        };
                    }
                    auto lc = parseControl(lcJson, nullptr, 0);
                    if (!lc) { logWarn("list-view cellControl parse failed, skipped"); continue; }
                    if (layout == PropertyNames::kCellLayoutFill) {
                        if (!lv->setCellControl(rowIdx, col, lc, ListView::CellControlLayout::Fill))
                            logWarn("list-view cellControl fill layout rejected (col out of range?)");
                    } else {
                        if (layout != PropertyNames::kCellLayoutLeading)
                            logWarn("list-view cellControl unknown layout \"" + layout + "\", using leading");
                        lv->setCellLeadingControl(rowIdx, col, lc);
                    }
                }
            }
        }
    }

    parseEvents(lv, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<std::string>()] = lv;

    registerEmbeddedParts(lv.get(), j, ControlType::ListView,
        { PropertyNames::kScrollBarProp, PropertyNames::kHScrollBarProp });
    lv->create();
    if (UIContext* ctx = lv->getContext()) ctx->applyEmbeddedConfigs(lv.get());
    return lv;
}

shared_ptr<Control> LayoutParser::parseTabControl(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto tc = make_shared<TabControl>(parent, rect, xScale, yScale);
    adoptContext(tc);   // P0-81：构造即绑定目标实例上下文
    m_theme.applyCommonColors(tc, PropertyNames::kThemeCatPanel);
    parseCommonProperties(tc, j);

    if (j.contains(PropertyNames::kJsonPosition) && j[PropertyNames::kJsonPosition].is_string()) {
        const string p = j[PropertyNames::kJsonPosition].get<string>();
        if (p == PropertyNames::kTabPositionBottom) tc->setPosition(TabPosition::Bottom);
        else if (p == PropertyNames::kTabPositionLeft) tc->setPosition(TabPosition::Left);
        else if (p == PropertyNames::kTabPositionRight) tc->setPosition(TabPosition::Right);
        else tc->setPosition(TabPosition::Top);
    }
    if (j.contains(PropertyNames::kFontSize) && j[PropertyNames::kFontSize].is_number())
        tc->setFontSize(j[PropertyNames::kFontSize].get<float>());

    // P0-92：页签条配色 JSON 解析（与 ListView 表头同款：字符串 #RRGGBB[AA]）
    {
        static const char* kTabColorKeys[] = {
            PropertyNames::kTabBackground, PropertyNames::kTabHoverBackground,
            PropertyNames::kTabSelectedBackground, PropertyNames::kTabScrollbarThumbColor,
            PropertyNames::kTabContentBackground };
        for (const char* key : kTabColorKeys) {
            if (j.contains(key) && j[key].is_string()) {
                tc->setColorProperty(key, parseColor(j[key]));
            }
        }
        // selected-text（字符串）
        if (j.contains(PropertyNames::kSelectedText) && j[PropertyNames::kSelectedText].is_string()) {
            tc->setColorProperty(PropertyNames::kSelectedText, parseColor(j[PropertyNames::kSelectedText]));
        }
        // page-background：字符串=normal / 四态对象（P0-74④ 合并语义；未给态保持现值）
        if (j.contains(PropertyNames::kPageBackground)) {
            const json& pb = j[PropertyNames::kPageBackground];
            StateColor sc(StateColor::Type::Background);
            StateColor cur;
            if (tc->getStateColorProperty(PropertyNames::kPageBackground, cur)) sc = cur;
            if (pb.is_string()) {
                sc.setNormal(parseColor(pb));
            } else if (pb.is_object()) {
                if (pb.contains(PropertyNames::kStateKeyNormal))   sc.setNormal(parseColor(pb[PropertyNames::kStateKeyNormal]));
                if (pb.contains(PropertyNames::kStateKeyHover))    sc.setHover(parseColor(pb[PropertyNames::kStateKeyHover]));
                if (pb.contains(PropertyNames::kStateKeyPressed))  sc.setPressed(parseColor(pb[PropertyNames::kStateKeyPressed]));
                if (pb.contains(PropertyNames::kStateKeyDisabled)) sc.setDisabled(parseColor(pb[PropertyNames::kStateKeyDisabled]));
            }
            tc->setStateColorProperty(PropertyNames::kPageBackground, sc);
        }
    }

    if (j.contains(PropertyNames::kJsonTabs) && j[PropertyNames::kJsonTabs].is_array()) {
        pushJsonPath(PropertyNames::kJsonTabs);
        for (const auto& tj : j[PropertyNames::kJsonTabs]) {
            const string title = tj.value(PropertyNames::kTitle, string());
            shared_ptr<Control> page;
            if (tj.contains(PropertyNames::kJsonPage) && tj[PropertyNames::kJsonPage].is_object()) {
                json pj = tj[PropertyNames::kJsonPage];
                if (!pj.contains(PropertyNames::kJsonRect)) {
                    pj[PropertyNames::kJsonRect] = {
                        {PropertyNames::kJsonX, 0}, {PropertyNames::kJsonY, 0},
                        {PropertyNames::kJsonW, 0}, {PropertyNames::kJsonH, 0}
                    };
                }
                page = parseControl(pj, nullptr, 0);
            }
            tc->addTab(title, page);
            int idx = tc->getTabCount() - 1;
            if (tj.contains(PropertyNames::kJsonIcon) && tj[PropertyNames::kJsonIcon].is_string()) {
                string iconPath = tj[PropertyNames::kJsonIcon].get<string>();
                shared_ptr<Actor> actor = nullptr;
                if (iconPath.rfind(PropertyNames::kProviderPrefix, 0) == 0) {
                    actor = make_shared<Actor>(nullptr, iconPath.substr(strlen(PropertyNames::kProviderPrefix)), false, xScale, yScale);
                    adoptContext(actor);   // P0-81：构造即绑定目标实例上下文
                } else {
                    fs::path p(iconPath);
                    if (p.is_relative()) p = fs::path(Platform::GetBasePath()) / p;
                    actor = make_shared<Actor>(nullptr, p, false, xScale, yScale);
                    adoptContext(actor);   // P0-81：构造即绑定目标实例上下文
                }
                if (actor) { actor->create(); tc->setTabLeadingControl(idx, actor); }
            }
            // CR20261121001：声明式 leadingControl 优先于 legacy icon
            if (tj.contains(PropertyNames::kJsonLeadingControl) && tj[PropertyNames::kJsonLeadingControl].is_object()) {
                if (tj.contains(PropertyNames::kJsonIcon))
                    logWarn("tab: leadingControl overrides legacy icon");
                auto slot = parseSlotControl(tj[PropertyNames::kJsonLeadingControl], "tab-control leadingControl");
                if (slot) {
                    tc->setTabLeadingControl(idx, slot);
                    tc->setTabLeadingInteractive(idx, true);
                }
            }
            // CR20261223001：页签尾部槽（声明式默认 interactive=true 抑制切页）
            if (tj.contains(PropertyNames::kJsonTrailingControl)) {
                if (tj[PropertyNames::kJsonTrailingControl].is_object()) {
                    auto slot = parseSlotControl(tj[PropertyNames::kJsonTrailingControl], "tab-control trailingControl");
                    if (slot) {
                        tc->setTabTrailingControl(idx, slot);
                        tc->setTabTrailingInteractive(idx, true);
                    }
                } else {
                    logWarn("tab-control trailingControl: must be an object, skipped");
                }
            }
        }
        popJsonPath();
    }

    if (j.contains(PropertyNames::kJsonCurrentIndex) && j[PropertyNames::kJsonCurrentIndex].is_number_integer())
        tc->setCurrentIndex(j[PropertyNames::kJsonCurrentIndex].get<int>());

    parseEvents(tc, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<std::string>()] = tc;

    tc->create();
    return tc;
}

shared_ptr<Control> LayoutParser::parseImage(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    string filePath;
    string resourceId;
    if (j.contains(PropertyNames::kImage) && j[PropertyNames::kImage].is_string()) {
        filePath = j[PropertyNames::kImage].get<string>();
    } else if (j.contains(PropertyNames::kImageResource) && j[PropertyNames::kImageResource].is_string()) {
        resourceId = j[PropertyNames::kImageResource].get<string>();
    } else if (j.contains(PropertyNames::kJsonResourceId) && j[PropertyNames::kJsonResourceId].is_string()) {
        resourceId = j[PropertyNames::kJsonResourceId].get<string>();
    } else if (j.contains(PropertyNames::kJsonProviderName) && j[PropertyNames::kJsonProviderName].is_string()) {
        resourceId = j[PropertyNames::kJsonProviderName].get<string>();
    } else {
        logWarn("image control requires \"image\" or \"imageResource\" key, skipping");
        return nullptr;
    }

    bool matchRect = j.value(PropertyNames::kMatchParentRect, false);
    shared_ptr<Actor> actor = nullptr;
    if (!filePath.empty()) {
        actor = make_shared<Actor>(parent, fs::path(filePath), matchRect, xScale, yScale);
        adoptContext(actor);   // P0-81：构造即绑定目标实例上下文
    } else {
        actor = make_shared<Actor>(parent, resourceId, matchRect, xScale, yScale);
        adoptContext(actor);   // P0-81：构造即绑定目标实例上下文
    }
    actor->setRect(rect);
    if (j.contains(PropertyNames::kScaleType) && j[PropertyNames::kScaleType].is_string()) {
        string st = j[PropertyNames::kScaleType].get<string>();
        if (st == PropertyNames::kScaleTypeFitCenter)       actor->setScaleType(ScaleType::FIT_CENTER);
        else if (st == PropertyNames::kScaleTypeCenterCrop) actor->setScaleType(ScaleType::CENTER_CROP);
        else if (st == PropertyNames::kScaleTypeNone)       actor->setScaleType(ScaleType::NONE);
    }
    m_theme.applyCommonColors(actor, PropertyNames::kThemeCatPanel);
    parseCommonProperties(actor, j);

    if (j.contains(PropertyNames::kAlpha) && j[PropertyNames::kAlpha].is_number_integer()) {
        actor->setAlpha(static_cast<uint8_t>(j[PropertyNames::kAlpha].get<int>()));
    }

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = actor;
    }
    return actor;
}

// ==================== Button ====================

shared_ptr<Button> LayoutParser::parseButton(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto btn = make_shared<Button>(parent, rect, xScale, yScale);
    adoptContext(btn);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(btn, PropertyNames::kThemeCatButton);
    parseCommonProperties(btn, j);

    // caption-label embedding (Phase 2): 使用完整 Label 配置（键与运行时属性键同键同常量）
    if (j.contains(PropertyNames::kCaptionLabel) && j[PropertyNames::kCaptionLabel].is_object()) {
        pushJsonPath(PropertyNames::kCaptionLabel);

        const json& cl = j[PropertyNames::kCaptionLabel];
        if (cl.contains(PropertyNames::kTextShadowBlur)) {
            static bool loggedAlias = false;
            if (!loggedAlias) { Platform::Log("caption-label: text-shadow-blur is a standalone Label alias; use shadow.blur"); loggedAlias = true; }
        }

        auto builder = LabelBuilder(btn.get(), SRect(0, 0, rect.width, rect.height));

        builder.setFont(m_theme.getFontName(PropertyNames::kThemeCatButton));
        builder.setFontSize(m_theme.getFontSize(PropertyNames::kThemeCatButton));

        // CR20261127003：宿主字段转发（顶层显式 font 名/字号 + 宿主文本色），
        // 主题初值之后、caption-label 字段之前注入，保证内嵌显式值仍 inner wins。
        const bool hostFontName = j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object() &&
                                  j[PropertyNames::kFont].contains(PropertyNames::kJsonName) &&
                                  j[PropertyNames::kFont][PropertyNames::kJsonName].is_string();
        const bool hostFontSize = (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object() &&
                                   j[PropertyNames::kFont].contains(PropertyNames::kJsonSize) &&
                                   j[PropertyNames::kFont][PropertyNames::kJsonSize].is_number()) ||
                                  (j.contains(PropertyNames::kFontSize) && j[PropertyNames::kFontSize].is_number());
        if (hostFontName) {
            const char* hostFont = nullptr;
            if (btn->getEnumProperty(PropertyNames::kFont, hostFont) && hostFont)
                builder.setFont(FontNameFromString(hostFont));
        }
        if (hostFontSize) builder.setFontSize((int)btn->getCaptionSize());
        builder.setTextStateColor(btn->getTextStateColor());
        builder.setTextShadowStateColor(btn->getTextShadowStateColor());

        // CR20261127003：内嵌未写 caption 时回退顶层 caption；显式内嵌值（含空串）仍 inner wins
        if (cl.contains(PropertyNames::kCaption) && cl[PropertyNames::kCaption].is_string()) {
            builder.setCaption(cl[PropertyNames::kCaption].get<string>());
        } else if (j.contains(PropertyNames::kCaption) && j[PropertyNames::kCaption].is_string()) {
            builder.setCaption(j[PropertyNames::kCaption].get<string>());
        }
        if (cl.contains(PropertyNames::kFont) && cl[PropertyNames::kFont].is_object()) {
            const json& font = cl[PropertyNames::kFont];
            if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
                builder.setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
            }
            if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
                builder.setFontSize(font[PropertyNames::kJsonSize].get<int>());
            }
            if (font.contains(PropertyNames::kJsonStyle) && (font[PropertyNames::kJsonStyle].is_string() || font[PropertyNames::kJsonStyle].is_array())) {
                builder.SetFontStyle(parseFontStyle(font[PropertyNames::kJsonStyle]));
            }
        }

        if (cl.contains(PropertyNames::kJsonAlignment) && cl[PropertyNames::kJsonAlignment].is_string()) {
            builder.setAlignmentMode(parseAlignment(cl[PropertyNames::kJsonAlignment].get<string>()));
        }

        if (cl.contains(PropertyNames::kShadow) && cl[PropertyNames::kShadow].is_object()) {
            const json& shadow = cl[PropertyNames::kShadow];
            if (shadow.contains(PropertyNames::kEnabled) && shadow[PropertyNames::kEnabled].is_boolean()) {
                builder.setShadow(shadow[PropertyNames::kEnabled].get<bool>());
            }
            if (shadow.contains(PropertyNames::kJsonOffset) && shadow[PropertyNames::kJsonOffset].is_object()) {
                SPoint offset;
                offset.x = shadow[PropertyNames::kJsonOffset].value(PropertyNames::kJsonX, 1);
                offset.y = shadow[PropertyNames::kJsonOffset].value(PropertyNames::kJsonY, 1);
                builder.setShadowOffset(offset);
            }
        }

        auto label = builder.build();
        btn->setCaptionLabel(label);
        // P0-76：逐键写（Button 单态转发 → 基类 + label 双同步；字符串=normal；未给键不写）
        if (cl.contains(PropertyNames::kJsonColors) && cl[PropertyNames::kJsonColors].is_object()) {
            const json& colors = cl[PropertyNames::kJsonColors];
            if (colors.contains(PropertyNames::kText))       applyColorGroupPerKey(btn.get(), colors[PropertyNames::kText], PropertyNames::kText);
            if (colors.contains(PropertyNames::kTextShadow)) applyColorGroupPerKey(btn.get(), colors[PropertyNames::kTextShadow], PropertyNames::kTextShadow);
        }
        // CR20261116001：内嵌 Label 专有字段 + 内嵌优先（inner wins）
        if (label) {
            if (cl.contains(PropertyNames::kLineHeight) && cl[PropertyNames::kLineHeight].is_number())
                label->setLineHeight(cl[PropertyNames::kLineHeight].get<int>());
            if (cl.contains(PropertyNames::kLineSpacingRatio) && cl[PropertyNames::kLineSpacingRatio].is_number())
                label->setLineSpacingRatio(cl[PropertyNames::kLineSpacingRatio].get<float>());
            if (cl.contains(PropertyNames::kShadow) && cl[PropertyNames::kShadow].is_object()) {
                const json& shadow = cl[PropertyNames::kShadow];
                if (shadow.contains(PropertyNames::kEnabled) && shadow[PropertyNames::kEnabled].is_boolean())
                    btn->setBoolProperty(PropertyNames::kShadow, shadow[PropertyNames::kEnabled].get<bool>() ? 1 : 0);
                if (shadow.contains(PropertyNames::kJsonOffset) && shadow[PropertyNames::kJsonOffset].is_object()) {
                    const json& off = shadow[PropertyNames::kJsonOffset];
                    if (off.contains(PropertyNames::kJsonX)) btn->setFloatProperty(PropertyNames::kShadowOffsetX, off[PropertyNames::kJsonX].get<float>());
                    if (off.contains(PropertyNames::kJsonY)) btn->setFloatProperty(PropertyNames::kShadowOffsetY, off[PropertyNames::kJsonY].get<float>());
                }
                if (shadow.contains(PropertyNames::kBoxShadowBlur) && shadow[PropertyNames::kBoxShadowBlur].is_number())
                    btn->setFloatProperty(PropertyNames::kTextShadowBlur, shadow[PropertyNames::kBoxShadowBlur].get<float>());   // CR20261130003：走宿主通道，重建保留
            }
            if (cl.contains(PropertyNames::kFont) && cl[PropertyNames::kFont].is_object()) {
                const json& font = cl[PropertyNames::kFont];
                if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string())
                    btn->setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
            }
        }

        popJsonPath();
    } else {
        // 简单方式 (Phase 1): 仅 caption / captionSize / enableTextShadow
        int themeFontSize = m_theme.getFontSize(PropertyNames::kThemeCatButton);
        if (themeFontSize != 16) {
            btn->setCaptionSize((float)themeFontSize);
        }

        if (j.contains(PropertyNames::kCaption) && j[PropertyNames::kCaption].is_string()) {
            btn->setCaption(j[PropertyNames::kCaption].get<string>());
        }

        if (j.contains(PropertyNames::kFontSize) && j[PropertyNames::kFontSize].is_number()) {
            btn->setCaptionSize(j[PropertyNames::kFontSize].get<float>());
        }

    }

    // Actors (state images)
    bool normalFromActors = false, hoverFromActors = false, pressedFromActors = false, disabledFromActors = false;
    if (j.contains(PropertyNames::kJsonActors) && j[PropertyNames::kJsonActors].is_object()) {
        pushJsonPath(PropertyNames::kJsonActors);
        const json& actors = j[PropertyNames::kJsonActors];

        bool matchRect = actors.value(PropertyNames::kMatchParentRect, false);

        auto createActor = [&](const json& v) -> shared_ptr<Actor> {
            if (v.is_null()) return nullptr;
            string filePath;
            string resourceId;
            ScaleType scaleType = ScaleType::STRETCH;
            if (v.is_string()) {
                filePath = v.get<string>();
            } else if (v.is_object()) {
                if (v.contains(PropertyNames::kJsonFile) && v[PropertyNames::kJsonFile].is_string()) {
                    filePath = v[PropertyNames::kJsonFile].get<string>();
                }
                if (v.contains(PropertyNames::kJsonResourceId) && v[PropertyNames::kJsonResourceId].is_string()) {
                    resourceId = v[PropertyNames::kJsonResourceId].get<string>();
                }
                if (v.contains(PropertyNames::kJsonProviderName) && v[PropertyNames::kJsonProviderName].is_string()) {
                    resourceId = v[PropertyNames::kJsonProviderName].get<string>();
                }
                if (v.contains(PropertyNames::kScaleType) && v[PropertyNames::kScaleType].is_string()) {
                    string st = v[PropertyNames::kScaleType].get<string>();
                    if (st == PropertyNames::kScaleTypeFitCenter)      scaleType = ScaleType::FIT_CENTER;
                    else if (st == PropertyNames::kScaleTypeCenterCrop) scaleType = ScaleType::CENTER_CROP;
                    else if (st == PropertyNames::kScaleTypeNone)        scaleType = ScaleType::NONE;
                }
            }
            shared_ptr<Actor> actor = nullptr;
            if (!filePath.empty()) {
                actor = make_shared<Actor>(btn.get(), fs::path(filePath), matchRect, 1.0f, 1.0f);
            } else if (!resourceId.empty()) {
                actor = make_shared<Actor>(btn.get(), resourceId, matchRect, 1.0f, 1.0f);
            }
            if (actor) {
                actor->setScaleType(scaleType);
            }
            return actor;
        };

        if (actors.contains(PropertyNames::kStateKeyNormal) && !actors[PropertyNames::kStateKeyNormal].is_null()) {
            auto actor = createActor(actors[PropertyNames::kStateKeyNormal]);
            if (actor) { btn->setNormalStateActor(actor); normalFromActors = true; }
        }
        if (actors.contains(PropertyNames::kStateKeyHover) && !actors[PropertyNames::kStateKeyHover].is_null()) {
            auto actor = createActor(actors[PropertyNames::kStateKeyHover]);
            if (actor) { btn->setHoverStateActor(actor); hoverFromActors = true; }
        }
        if (actors.contains(PropertyNames::kStateKeyPressed) && !actors[PropertyNames::kStateKeyPressed].is_null()) {
            auto actor = createActor(actors[PropertyNames::kStateKeyPressed]);
            if (actor) { btn->setPressedStateActor(actor); pressedFromActors = true; }
        }
        if (actors.contains(PropertyNames::kStateKeyDisabled) && !actors[PropertyNames::kStateKeyDisabled].is_null()) {
            auto actor = createActor(actors[PropertyNames::kStateKeyDisabled]);
            if (actor) { btn->setDisabledStateActor(actor); disabledFromActors = true; }
    }

    

    popJsonPath();
    }

    // 运行时资源键字符串形式（P0-19；schema button def）：actors 对象优先，字符串键补空缺
    if (!normalFromActors && j.contains(PropertyNames::kNormalImage) && j[PropertyNames::kNormalImage].is_string())
        btn->setStringProperty(PropertyNames::kNormalImage, j[PropertyNames::kNormalImage].get<string>().c_str());
    if (!hoverFromActors && j.contains(PropertyNames::kHoverImage) && j[PropertyNames::kHoverImage].is_string())
        btn->setStringProperty(PropertyNames::kHoverImage, j[PropertyNames::kHoverImage].get<string>().c_str());
    if (!pressedFromActors && j.contains(PropertyNames::kPressedImage) && j[PropertyNames::kPressedImage].is_string())
        btn->setStringProperty(PropertyNames::kPressedImage, j[PropertyNames::kPressedImage].get<string>().c_str());
    if (!disabledFromActors && j.contains(PropertyNames::kDisabledImage) && j[PropertyNames::kDisabledImage].is_string())
        btn->setStringProperty(PropertyNames::kDisabledImage, j[PropertyNames::kDisabledImage].get<string>().c_str());

    // LuotiAni (particle animation)
    if (j.contains(PropertyNames::kLuotiAni) && !j[PropertyNames::kLuotiAni].is_null()) {
        pushJsonPath(PropertyNames::kLuotiAni);
        const json& la = j[PropertyNames::kLuotiAni];
        string filePath;
        string resourceId;
        if (la.is_string()) {
            filePath = la.get<string>();
        } else if (la.is_object()) {
            if (la.contains(PropertyNames::kJsonFile) && la[PropertyNames::kJsonFile].is_string()) {
                filePath = la[PropertyNames::kJsonFile].get<string>();
            }
            if (la.contains(PropertyNames::kJsonResourceId) && la[PropertyNames::kJsonResourceId].is_string()) {
                resourceId = la[PropertyNames::kJsonResourceId].get<string>();
            }
        }
        if (!filePath.empty()) {
            try {
                // 构造 scale 恒为 1.0：按钮 scale 经 setParent 复合缩放作用于
                // 内嵌动画（setParent 中 m_xxScale = m_xScale * parent scale），
                // 传按钮 scale 会造成双重缩放
                auto luotiAni = make_shared<LuotiAni>(btn.get(), 1.0f, 1.0f);
                // 原值直传：basePath 解析与 provider: 分流统一在 loadFromFile（P0-21 原值读回）
                luotiAni->loadFromFile(fs::u8path(filePath));   // P0-102：UTF-8 路径
                luotiAni->setRect(SRect(0, 0, rect.width, rect.height));
                // parse 阶段尚无渲染设备：不 prepare/play，挂树后由
                // LuotiAni::setRenderDevice 补 prepare（同 CreateAnimation 模式），
                // 播放由 SetBool "playing" 控制
                btn->setLuotiAni(luotiAni);
            } catch (const char* e) {
                logWarn("failed to load luotiAni from file: " + filePath + " (" + e + ")");
            } catch (...) {
                logWarn("failed to load luotiAni from file: " + filePath);
            }
        } else if (!resourceId.empty()) {
            try {
                auto luotiAni = make_shared<LuotiAni>(btn.get(), btn->getScaleXX(), btn->getScaleYY());
                luotiAni->loadAniDesc(resourceId);
                luotiAni->setRect(SRect(0, 0, rect.width, rect.height));
                luotiAni->prepare(0);
                luotiAni->play();
                btn->setLuotiAni(luotiAni);
            } catch (...) {
                logWarn("failed to load luotiAni from resource: " + resourceId);
            }
        }
        popJsonPath();
    }

    // 运行时资源键字符串形式（P0-19）：animation 字符串键（luotiAni 对象优先）
    if ((!j.contains(PropertyNames::kLuotiAni) || j[PropertyNames::kLuotiAni].is_null()) &&
        j.contains(PropertyNames::kAnimation) && j[PropertyNames::kAnimation].is_string()) {
        try {
            auto luotiAni = make_shared<LuotiAni>(btn.get(), 1.0f, 1.0f);
            luotiAni->loadFromFile(fs::u8path(j[PropertyNames::kAnimation].get<string>()));   // P0-102：UTF-8 路径
            luotiAni->setRect(SRect(0, 0, rect.width, rect.height));
            // parse 阶段尚无渲染设备：不 prepare/play（同 luotiAni 对象形式，挂树后由 setRenderDevice 补 prepare）
            btn->setLuotiAni(luotiAni);
        } catch (...) {
            logWarn("failed to load button animation from string key");
        }
    }

    // playing：声明式启动内嵌动画（挂树前设置 → 记录请求，prepare 完成后自动播放）
    if (j.contains(PropertyNames::kPlaying) && j[PropertyNames::kPlaying].is_boolean()
        && j[PropertyNames::kPlaying].get<bool>()) {
        btn->setBoolProperty(PropertyNames::kPlaying, 1);
    }

    parseEvents(btn, j);
    parseBindings(btn, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = btn;
    }

    btn->create();
    return btn;
}

// ==================== EditBox ====================

shared_ptr<EditBox> LayoutParser::parseEditBox(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto editBox = make_shared<EditBox>(parent, rect, xScale, yScale);
    adoptContext(editBox);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(editBox, PropertyNames::kThemeCatEditBox);
    editBox->setFont(m_theme.getFontName(PropertyNames::kThemeCatEditBox));
    editBox->setFontSize(m_theme.getFontSize(PropertyNames::kThemeCatEditBox));
    parseCommonProperties(editBox, j);

    if (j.contains(PropertyNames::kText) && j[PropertyNames::kText].is_string()) {
        editBox->setText(j[PropertyNames::kText].get<string>());
    }

    if (j.contains(PropertyNames::kPlaceholder) && j[PropertyNames::kPlaceholder].is_string()) {
        editBox->setPlaceholder(j[PropertyNames::kPlaceholder].get<string>());
    }

    if (j.contains(PropertyNames::kPasswordMode) && j[PropertyNames::kPasswordMode].is_boolean()) {
        editBox->setPasswordMode(j[PropertyNames::kPasswordMode].get<bool>());
    }

    if (j.contains(PropertyNames::kReadOnly) && j[PropertyNames::kReadOnly].is_boolean()) {
        editBox->setReadOnly(j[PropertyNames::kReadOnly].get<bool>());   // P0-83
    }

    if (j.contains(PropertyNames::kPasswordChar) && j[PropertyNames::kPasswordChar].is_string()) {
        string pc = j[PropertyNames::kPasswordChar].get<string>();
        if (!pc.empty()) {
            editBox->setPasswordChar(pc[0]);
        }
    }

    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        pushJsonPath(PropertyNames::kFont);
        const json& font = j[PropertyNames::kFont];
        if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
            editBox->setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
        }
        if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
            editBox->setFontSize(font[PropertyNames::kJsonSize].get<int>());
        }
        popJsonPath();
    }

    if (j.contains(PropertyNames::kJsonAlignment) && j[PropertyNames::kJsonAlignment].is_string()) {
        editBox->setAlignmentMode(parseAlignment(j[PropertyNames::kJsonAlignment].get<string>()));
    }

    if (j.contains(PropertyNames::kJsonMargin)) {
        editBox->setMargin(parseMargin(j[PropertyNames::kJsonMargin]));
    }

    parseEvents(editBox, j);
    parseBindings(editBox, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = editBox;
    }

    editBox->create();
    return editBox;
}

// ==================== ComboBox ====================

shared_ptr<ComboBox> LayoutParser::parseComboBox(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto combo = make_shared<ComboBox>(parent, rect, xScale, yScale);
    adoptContext(combo);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(combo, PropertyNames::kThemeCatEditBox);
    combo->setFont(m_theme.getFontName(PropertyNames::kThemeCatEditBox));
    combo->setFontSize(m_theme.getFontSize(PropertyNames::kThemeCatEditBox));
    parseCommonProperties(combo, j);

    if (j.contains(PropertyNames::kText) && j[PropertyNames::kText].is_string()) {
        combo->setText(j[PropertyNames::kText].get<string>());
    }

    if (j.contains(PropertyNames::kEditable) && j[PropertyNames::kEditable].is_boolean()) {
        combo->setEditable(j[PropertyNames::kEditable].get<bool>());
    }

    if (j.contains(PropertyNames::kPlaceholder) && j[PropertyNames::kPlaceholder].is_string()) {
        combo->setPlaceholder(j[PropertyNames::kPlaceholder].get<string>());
    }

    if (j.contains(PropertyNames::kItems) && j[PropertyNames::kItems].is_array()) {
        pushJsonPath(PropertyNames::kItems);
        vector<ComboBoxItem> items;
        for (size_t i = 0; i < j[PropertyNames::kItems].size(); ++i) {
            const json& ji = j[PropertyNames::kItems][i];
            ComboBoxItem item;
            item.label = ji.value(PropertyNames::kJsonLabel, "");
            item.value = ji.value(PropertyNames::kValue, item.label);
            item.disabled = ji.value(PropertyNames::kJsonDisabled, false);
            items.push_back(item);
        }
        combo->setItems(items);
        popJsonPath();
    }

    if (j.contains(PropertyNames::kSelectedIndex) && j[PropertyNames::kSelectedIndex].is_number()) {
        combo->setSelectedIndex(j[PropertyNames::kSelectedIndex].get<int>());
    }

    if (j.contains(PropertyNames::kArrowWidth) && j[PropertyNames::kArrowWidth].is_number()) {
        combo->setArrowWidth(j[PropertyNames::kArrowWidth].get<float>());
    }

    if (j.contains(PropertyNames::kItemHeight) && j[PropertyNames::kItemHeight].is_number()) {
        combo->setItemHeight(j[PropertyNames::kItemHeight].get<float>());
    }

    if (j.contains(PropertyNames::kMaxVisibleItems) && j[PropertyNames::kMaxVisibleItems].is_number()) {
        combo->setMaxVisibleItems(j[PropertyNames::kMaxVisibleItems].get<int>());
    }

    if (j.contains(PropertyNames::kCycleEnabled) && j[PropertyNames::kCycleEnabled].is_boolean()) {
        combo->setCycleEnabled(j[PropertyNames::kCycleEnabled].get<bool>());
    }

    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        pushJsonPath(PropertyNames::kFont);
        const json& font = j[PropertyNames::kFont];
        if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
            combo->setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
        }
        if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
            combo->setFontSize(font[PropertyNames::kJsonSize].get<int>());
        }
        popJsonPath();
    }

    if (j.contains(PropertyNames::kJsonAlignment) && j[PropertyNames::kJsonAlignment].is_string()) {
        combo->setAlignmentMode(parseAlignment(j[PropertyNames::kJsonAlignment].get<string>()));
    }

    parseEvents(combo, j);
    parseBindings(combo, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = combo;
    }

    registerEmbeddedParts(combo.get(), j, ControlType::ComboBox, { PropertyNames::kListScrollBar });
    combo->create();
    if (UIContext* ctx = combo->getContext()) ctx->applyEmbeddedConfigs(combo.get());
    return combo;
}

// ==================== Panel ====================

shared_ptr<Panel> LayoutParser::parsePanel(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto panel = make_shared<Panel>(parent, rect, xScale, yScale);
    adoptContext(panel);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(panel, PropertyNames::kThemeCatPanel);
    parseCommonProperties(panel, j);

    if (j.contains(PropertyNames::kTransparent) && j[PropertyNames::kTransparent].is_boolean()) {
        panel->setTransparent(j[PropertyNames::kTransparent].get<bool>());
    }
    // CR20261216001：clip-children 声明式解析（T6 组件实例按视觉 R*t 裁剪）
    if (j.contains(PropertyNames::kClipChildren) && j[PropertyNames::kClipChildren].is_boolean()) {
        panel->setClipChildren(j[PropertyNames::kClipChildren].get<bool>());
    }

    if (j.contains(PropertyNames::kJsonBgColor)) {
        SColor bgColor = parseColor(j[PropertyNames::kJsonBgColor]);
        StateColor sc(StateColor::Type::Background);
        sc.setNormal(bgColor);
        panel->setBackgroundStateColor(sc);
    }

    if (j.contains(PropertyNames::kJsonBorderColor)) {
        SColor borderColor = parseColor(j[PropertyNames::kJsonBorderColor]);
        StateColor sc(StateColor::Type::Border);
        sc.setNormal(borderColor);
        panel->setBorderStateColor(sc);
    }

    // Panel has no events in Phase 1

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = panel;
    }

    parseChildren(panel, j);

    // Layout engine
    if (j.contains(PropertyNames::kLayout) && j[PropertyNames::kLayout].is_object()) {
        pushJsonPath(PropertyNames::kLayout);
        const json& layoutJson = j[PropertyNames::kLayout];
        string layoutType = layoutJson.value(PropertyNames::kJsonType, PropertyNames::kLayoutTypeHFlow);
        float gap = layoutJson.value(PropertyNames::kJsonGap, 0.0f);

        Margin padding{0,0,0,0};
        if (layoutJson.contains(PropertyNames::kPadding) && layoutJson[PropertyNames::kPadding].is_object()) {
            padding = parseMargin(layoutJson[PropertyNames::kPadding]);
        }

        shared_ptr<LayoutEngine> engine;
        if (layoutType == PropertyNames::kLayoutTypeVFlow) {
            engine = make_shared<VFlowLayout>(gap, padding);
        } else if (layoutType == PropertyNames::kLayoutTypeAnchor) {
            engine = make_shared<AnchorLayout>(padding);
        } else if (layoutType == PropertyNames::kLayoutTypeGrid) {
            auto gridEngine = make_shared<GridLayout>(gap, padding);
            if (layoutJson.contains(PropertyNames::kJsonColumns) && layoutJson[PropertyNames::kJsonColumns].is_array()) {
                vector<GridSize> cols;
                for (const auto& c : layoutJson[PropertyNames::kJsonColumns]) {
                    cols.push_back(parseGridSize(c));
                }
                gridEngine->setColumns(cols);
            }
            if (layoutJson.contains(PropertyNames::kJsonRows) && layoutJson[PropertyNames::kJsonRows].is_array()) {
                vector<GridSize> rows;
                for (const auto& r : layoutJson[PropertyNames::kJsonRows]) {
                    rows.push_back(parseGridSize(r));
                }
                gridEngine->setRows(rows);
            }
            engine = gridEngine;
        } else {
            engine = make_shared<HFlowLayout>(gap, padding);
        }
        panel->setLayoutEngine(engine);

        // Per-child layout properties——children 与 panelChildren 一一对应
        // （menu-bar 在容器 children 内现已正常挂树；若将来出现别的"跳过挂树"特判类型，
        // 需在此恢复"实际挂树计数"匹配，避免 flowWeight 等按 JSON 下标错绑）
        if (j.contains(PropertyNames::kJsonChildren) && j[PropertyNames::kJsonChildren].is_array()) {
            const json& children = j[PropertyNames::kJsonChildren];
            auto& panelChildren = panel->getChildren();
            for (size_t i = 0; i < children.size() && i < panelChildren.size(); ++i) {
                if (children[i].contains(PropertyNames::kJsonFlowWeight) && children[i][PropertyNames::kJsonFlowWeight].is_number()) {
                    float fw = children[i][PropertyNames::kJsonFlowWeight].get<float>();
                    FlowItemProps props;
                    props.flexWeight = fw;
                    panel->setChildFlowProps(panelChildren[i].get(), props);
                }
                if (children[i].contains(PropertyNames::kAnchor) && children[i][PropertyNames::kAnchor].is_string()) {
                    AnchorInfo info;
                    info.anchor = children[i][PropertyNames::kAnchor].get<string>();
                    info.hasAnchor = true;   // P0-60：显式声明才激活锚定管理
                    if (children[i].contains(PropertyNames::kJsonAnchorOffset) && children[i][PropertyNames::kJsonAnchorOffset].is_object()) {
                        info.offset = parseMargin(children[i][PropertyNames::kJsonAnchorOffset]);
                    }
                    panel->setChildAnchorProps(panelChildren[i].get(), info);
                }
                if (children[i].contains(PropertyNames::kJsonGrid) && children[i][PropertyNames::kJsonGrid].is_object()) {
                    const json& g = children[i][PropertyNames::kJsonGrid];
                    GridItemProps props;
                    props.row = g.value(PropertyNames::kJsonRow, 0);
                    props.col = g.value(PropertyNames::kJsonCol, 0);
                    props.rowSpan = g.value(PropertyNames::kJsonRowSpan, 1);
                    props.colSpan = g.value(PropertyNames::kJsonColSpan, 1);
                    panel->setChildGridProps(panelChildren[i].get(), props);
                }
            }
        }

        panel->resolveChildPercentages();
        panel->reflowChildren();
        popJsonPath();
    } else {
        panel->resolveChildPercentages();
    }

    panel->create();
    return panel;
}


// ==================== StatusBar ====================

// parseStatusBar 暂时禁用（待 StatusBar 编译修复后恢复）
shared_ptr<Control> LayoutParser::parseStatusBar(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto bar = make_shared<StatusBar>(parent, rect, xScale, yScale);
    adoptContext(bar);   // P0-81：构造即绑定目标实例上下文
    m_theme.applyCommonColors(bar, PropertyNames::kThemeCatPanel);
    parseCommonProperties(bar, j);

    // P0-74⑤：控件级悬停反馈色（通用键 "hover"；段回退链：item hb → background.hover → hover → 缺省）
    if (j.contains(PropertyNames::kTreeHover))
        bar->setColorProperty(PropertyNames::kTreeHover, parseSingleColor(j[PropertyNames::kTreeHover]));

    if (j.contains(PropertyNames::kFontSize) && j[PropertyNames::kFontSize].is_number())
        bar->setFontSize(j[PropertyNames::kFontSize].get<float>());
    if (j.contains(PropertyNames::kItemHeight) && j[PropertyNames::kItemHeight].is_number())
        bar->setItemHeight(j[PropertyNames::kItemHeight].get<float>());

    if (j.contains(PropertyNames::kItems) && j[PropertyNames::kItems].is_array()) {
        pushJsonPath(PropertyNames::kItems);
        for (const auto& ij : j[PropertyNames::kItems]) {
            string id = ij.value(PropertyNames::kId, string());
            string text = ij.value(PropertyNames::kText, id);
            bool right = ij.value(PropertyNames::kAlign, "left") == "right";
            if (id.empty()) id = text;
            bar->addStatusItem(id, text, right);

            // icon → leadingControl（Actor 资源引用）
            if (ij.contains(PropertyNames::kItemIcon) && ij[PropertyNames::kItemIcon].is_string()) {
                string iconPath = ij[PropertyNames::kItemIcon].get<string>();
                shared_ptr<Actor> actor = nullptr;
                if (iconPath.rfind(PropertyNames::kProviderPrefix, 0) == 0) {
                    string rid = iconPath.substr(strlen(PropertyNames::kProviderPrefix));
                    actor = make_shared<Actor>(nullptr, rid, false, xScale, yScale);
                    adoptContext(actor);   // P0-81：构造即绑定目标实例上下文
                } else {
                    fs::path p(iconPath);
                    if (p.is_relative()) p = fs::path(Platform::GetBasePath()) / p;
                    actor = make_shared<Actor>(nullptr, p, false, xScale, yScale);
                    adoptContext(actor);   // P0-81：构造即绑定目标实例上下文
                }
                if (actor) {
                    actor->create();
                    bar->setStatusItemLeadingControl(id, actor);
                }
            }
            // CR20261121001：声明式 leadingControl 优先于 legacy icon
            if (ij.contains(PropertyNames::kJsonLeadingControl) && ij[PropertyNames::kJsonLeadingControl].is_object()) {
                if (ij.contains(PropertyNames::kItemIcon))
                    logWarn("status-bar: leadingControl overrides legacy icon");
                auto slot = parseSlotControl(ij[PropertyNames::kJsonLeadingControl], "status-bar leadingControl");
                if (slot) {
                    bar->setStatusItemLeadingControl(id, slot);
                    bar->setStatusItemLeadingInteractive(id, true);
                }
            }

            // menu → 内嵌 items 解析（复用 populateMenuPanel）
            if (ij.contains(PropertyNames::kJsonMenu) && ij[PropertyNames::kJsonMenu].is_object()) {
                const auto& mj = ij[PropertyNames::kJsonMenu];
                if (mj.contains(PropertyNames::kItems) && mj[PropertyNames::kItems].is_array()) {
                    auto panel = make_shared<MenuPanel>(nullptr, xScale, yScale);
                    populateMenuPanel(panel, mj[PropertyNames::kItems], xScale, yScale);
                    bar->setStatusItemMenu(id, panel);
                }
            }

            // P0-55 段着色：text-color（字符串=normal / 对象=四态）、background-color（字符串单色）
            if (ij.contains(PropertyNames::kItemTextColor)) {
                const auto& tc = ij[PropertyNames::kItemTextColor];
                if (tc.is_string()) {
                    bar->setStatusItemTextColor(id, parseColor(tc), ControlState::Normal);
                } else if (tc.is_object()) {
                    if (tc.contains(PropertyNames::kStateKeyNormal) && tc[PropertyNames::kStateKeyNormal].is_string())
                        bar->setStatusItemTextColor(id, parseColor(tc[PropertyNames::kStateKeyNormal]), ControlState::Normal);
                    if (tc.contains(PropertyNames::kStateKeyHover) && tc[PropertyNames::kStateKeyHover].is_string())
                        bar->setStatusItemTextColor(id, parseColor(tc[PropertyNames::kStateKeyHover]), ControlState::Hover);
                    if (tc.contains(PropertyNames::kStateKeyPressed) && tc[PropertyNames::kStateKeyPressed].is_string())
                        bar->setStatusItemTextColor(id, parseColor(tc[PropertyNames::kStateKeyPressed]), ControlState::Pressed);
                    if (tc.contains(PropertyNames::kStateKeyDisabled) && tc[PropertyNames::kStateKeyDisabled].is_string())
                        bar->setStatusItemTextColor(id, parseColor(tc[PropertyNames::kStateKeyDisabled]), ControlState::Disabled);
                }
            }
            if (ij.contains(PropertyNames::kItemBackgroundColor)) {
                const auto& bc = ij[PropertyNames::kItemBackgroundColor];
                if (bc.is_string()) {
                    bar->setStatusItemBackgroundColor(id, parseColor(bc));
                } else if (bc.is_object()) {
                    // P0-64：对象形态（normal → 段背景；hover → 显式悬停背景；pressed/disabled 段不支持，忽略）
                    if (bc.contains(PropertyNames::kStateKeyNormal) && bc[PropertyNames::kStateKeyNormal].is_string())
                        bar->setStatusItemBackgroundColor(id, parseColor(bc[PropertyNames::kStateKeyNormal]));
                    if (bc.contains(PropertyNames::kStateKeyHover) && bc[PropertyNames::kStateKeyHover].is_string())
                        bar->setStatusItemHoverBackgroundColor(id, parseColor(bc[PropertyNames::kStateKeyHover]));
                }
            }

            // P0-75：独立悬停背景键（与 list-view cell / 菜单项同族；独立键优先于对象 hover）
            if (ij.contains(PropertyNames::kHoverBackgroundColor)) {
                bar->setStatusItemHoverBackgroundColor(id, parseSingleColor(ij[PropertyNames::kHoverBackgroundColor]));
            }

            // P0-75：独立悬停背景键（与 list-view cell / 菜单项同族；独立键优先于对象 hover）
            if (ij.contains(PropertyNames::kHoverBackgroundColor)) {
                bar->setStatusItemHoverBackgroundColor(id, parseSingleColor(ij[PropertyNames::kHoverBackgroundColor]));
            }

            // P0-63⑤：段级字体名
            if (ij.contains(PropertyNames::kItemFontName) && ij[PropertyNames::kItemFontName].is_string())
                bar->setStatusItemFontName(id, FontNameFromString(ij[PropertyNames::kItemFontName].get<string>().c_str()));

            // P0-58：段级字号 / 文字阴影（font-size 0=继承；阴影未设继承控件级）
            if (ij.contains(PropertyNames::kFontSize) && ij[PropertyNames::kFontSize].is_number())
                bar->setStatusItemFontSize(id, ij[PropertyNames::kFontSize].get<float>());
            if (ij.contains(PropertyNames::kTextShadow) && ij[PropertyNames::kTextShadow].is_string()) {
                const float sox = ij.value(PropertyNames::kItemTextShadowOffsetX, 1.0f);
                const float soy = ij.value(PropertyNames::kItemTextShadowOffsetY, 1.0f);
                bar->setStatusItemTextShadow(id, parseColor(ij[PropertyNames::kTextShadow]), sox, soy);
            }

            // onClick 事件（CR20261109002）：events.onClick 优先，兼容旧直写 onClick。
            string statusAction;
            bool statusActionFromEvents = false;
            if (ij.contains(PropertyNames::kJsonEvents) && ij[PropertyNames::kJsonEvents].is_object()) {
                const auto& ev = ij[PropertyNames::kJsonEvents];
                if (ev.contains(PropertyNames::kEventKeyClick) && ev[PropertyNames::kEventKeyClick].is_string()) {
                    const string v = ev[PropertyNames::kEventKeyClick].get<string>();
                    if (!v.empty()) {
                        statusAction = v;
                        statusActionFromEvents = true;
                    }
                }
            }
            const bool hasLegacyClick = ij.contains(PropertyNames::kJsonOnClick)
                                     && ij[PropertyNames::kJsonOnClick].is_string()
                                     && !ij[PropertyNames::kJsonOnClick].get<string>().empty();
            if (statusActionFromEvents && hasLegacyClick)
                logWarn("status-bar item \"" + id + "\" has both events.onClick and onClick; using events.onClick");
            if (!statusActionFromEvents && hasLegacyClick)
                statusAction = ij[PropertyNames::kJsonOnClick].get<string>();

            if (!statusAction.empty()) {
                auto hit = m_handlers.find(statusAction);
                if (hit == m_handlers.end()) {
                    logMissingHandler(statusAction, id);
                } else {
                    auto handler = hit->second;   // 捕获副本，避免迭代器/parser 生命周期
                    bar->setStatusItemOnClick(id, [handler](shared_ptr<StatusItem>) {
                        handler(nullptr);          // StatusItem 不是 Control；与 Menu/StatusBar 约定一致
                    });
                }
            }
        }
        popJsonPath();
    }

    parseEvents(bar, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<std::string>()] = bar;

    bar->create();
    return bar;
}


// ==================== ColorPicker ====================

shared_ptr<ColorPicker> LayoutParser::parseColorPicker(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    auto cp = make_shared<ColorPicker>(parent, rect);
    adoptContext(cp);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(cp, PropertyNames::kThemeCatColorPicker);
    parseCommonProperties(cp, j);

    if (j.contains(PropertyNames::kColor))
        cp->setColor(parseColor(j[PropertyNames::kColor]));

    if (j.contains(PropertyNames::kJsonPresets) && j[PropertyNames::kJsonPresets].is_array()) {
        vector<SColor> colors;
        for (auto& c : j[PropertyNames::kJsonPresets])
            colors.push_back(parseColor(c));
        if (!colors.empty())
            cp->setPresetColors(colors);
    }

    if (j.contains(PropertyNames::kJsonPresetLayout) && j[PropertyNames::kJsonPresetLayout].is_object()) {
        const json& pl = j[PropertyNames::kJsonPresetLayout];
        int cols = pl.value(PropertyNames::kJsonPresetCols, ConstDef::COLORPICKER_PRESET_COLS);
        int rows = pl.value(PropertyNames::kJsonPresetRows, ConstDef::COLORPICKER_PRESET_ROWS);
        cp->setPresetLayout(cols, rows);
    }

    if (j.contains(PropertyNames::kJsonSwatchSize) && j[PropertyNames::kJsonSwatchSize].is_number())
        cp->setClosedSwatchSize(j[PropertyNames::kJsonSwatchSize].get<float>());

    if (j.contains(PropertyNames::kClosedFontSize) && j[PropertyNames::kClosedFontSize].is_number())
        cp->setClosedFontSize(j[PropertyNames::kClosedFontSize].get<int>());

    if (j.contains(PropertyNames::kJsonClosedTextColor))
        cp->setClosedTextColor(parseColor(j[PropertyNames::kJsonClosedTextColor]));

    if (j.contains(PropertyNames::kJsonPopupBGColor)) {
        SColor c;
        if (StrictColor::parseJson(j[PropertyNames::kJsonPopupBGColor], c))
            cp->setColorProperty(PropertyNames::kPopupBG, c);
        else
            logWarn("color-picker: invalid popup-bg color, ignored");
    }

    if (j.contains(PropertyNames::kAllowExpression) && j[PropertyNames::kAllowExpression].is_boolean())   // P0-110
        cp->setBoolProperty(PropertyNames::kAllowExpression, j[PropertyNames::kAllowExpression].get<bool>() ? 1 : 0);
    if (j.contains(PropertyNames::kColorExpression) && j[PropertyNames::kColorExpression].is_string())     // P0-110
        cp->setStringProperty(PropertyNames::kColorExpression, j[PropertyNames::kColorExpression].get<string>().c_str());

    parseEvents(cp, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = cp;

    cp->create();
    return cp;
}

// ==================== WinFrame ====================

shared_ptr<WinFrame> LayoutParser::parseWinFrame(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto winFrame = make_shared<WinFrame>(parent, rect, xScale, yScale);
    adoptContext(winFrame);   // P0-81：构造即绑定目标实例上下文
    applyFontDecl(std::static_pointer_cast<ControlImpl>(winFrame), j);   // CR20261203003：font{name,size}/font-size

    if (j.contains(PropertyNames::kTitle) && j[PropertyNames::kTitle].is_string()) {
        winFrame->setTitle(j[PropertyNames::kTitle].get<string>());
    }

    if (j.contains(PropertyNames::kEdgeMargin) && j[PropertyNames::kEdgeMargin].is_number()) {
        winFrame->setEdgeMargin(j[PropertyNames::kEdgeMargin].get<float>());
    }

    if (j.contains(PropertyNames::kResizable) && j[PropertyNames::kResizable].is_boolean()) {
        winFrame->setResizable(j[PropertyNames::kResizable].get<bool>());
    }

    // Color parsing
    if (j.contains(PropertyNames::kJsonColors) && j[PropertyNames::kJsonColors].is_object()) {
        const json& colors = j[PropertyNames::kJsonColors];
        // P0-76：特化路径逐键（子控件/子类 override 可达；字符串=normal）
        if (colors.contains(PropertyNames::kBackground)) {
            applyColorGroupPerKey(winFrame.get(), colors[PropertyNames::kBackground], PropertyNames::kBackground);
        }
        if (colors.contains(PropertyNames::kBorder)) {
            applyColorGroupPerKey(winFrame.get(), colors[PropertyNames::kBorder], PropertyNames::kBorder);
        }
        if (colors.contains(PropertyNames::kTitleBar) && colors[PropertyNames::kTitleBar].is_object()) {
            const json& tb = colors[PropertyNames::kTitleBar];
            if (tb.contains(PropertyNames::kJsonBg)) {
                applyColorGroupPerKey(winFrame->getTitleBar().get(), tb[PropertyNames::kJsonBg], PropertyNames::kBackground);
            }
        }
        if (colors.contains(PropertyNames::kTitleText)) {   // 旧兼容键：
            applyColorGroupPerKey(winFrame.get(), colors[PropertyNames::kTitleText], PropertyNames::kTitleText);
        }
        if (colors.contains(PropertyNames::kText)) {        // CR20261203003：标准 colors.text（后者覆盖 title-text）
            applyColorGroupPerKey(winFrame.get(), colors[PropertyNames::kText], PropertyNames::kText);
        }
        if (colors.contains(PropertyNames::kTextShadow)) {
            applyColorGroupPerKey(winFrame.get(), colors[PropertyNames::kTextShadow], PropertyNames::kTextShadow);
        }
        if (colors.contains(PropertyNames::kCloseButton) && colors[PropertyNames::kCloseButton].is_object() &&
            winFrame->getCloseButton()) {                    // CR20261203004：逐键合并，未给状态保持默认
            applyColorGroupPerKey(winFrame->getCloseButton().get(),
                                  colors[PropertyNames::kCloseButton], PropertyNames::kBackground);
        }
    }

    // Children go into ClientPanel
    if (j.contains(PropertyNames::kJsonChildren)) {
        parseChildren(static_pointer_cast<Control>(winFrame->getClientPanel()), j);
    }

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = winFrame;
    }

    // Events
    applyShadowDecl(std::static_pointer_cast<ControlImpl>(winFrame), j);   // #12：win-frame 不走 common，显式应用 shadow
    parseEvents(static_pointer_cast<ControlImpl>(winFrame), j);

    // CR20261203005：title-label / close-button 内嵌部件配置；必须在宿主 create 前注册。
    registerEmbeddedParts(winFrame.get(), j, ControlType::WinFrame,
                          { PropertyNames::kTitleLabel, PropertyNames::kCloseButton });

    winFrame->create();
    winFrame->hide();
    return winFrame;
}

// ==================== MenuBar ====================

shared_ptr<MenuBar> LayoutParser::parseMenuBar(const json& j, Control* parent) {
    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    // 使用 nullptr parent：MenuBar 独立于控件树，调用方负责添加到 BENCH 顶层
    auto menuBar = make_shared<MenuBar>(nullptr, xScale, yScale);
    adoptContext(menuBar);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(menuBar, PropertyNames::kThemeCatMenuBar);
    parseCommonProperties(menuBar, j);

    // rect：MenuBar 一直未解析通用 rect（历史遗留），容器内模式（自动手动定位）下
    // rect 生效（x/y/宽/高），顶层模式高度仍以 barHeight 为准（全宽贴顶布局覆盖 rect）
    if (j.contains(PropertyNames::kJsonRect) && j[PropertyNames::kJsonRect].is_object()) {
        pushJsonPath(PropertyNames::kJsonRect);
        menuBar->setRect(parseRect(j[PropertyNames::kJsonRect]));
        popJsonPath();
    }

    // font.size (static global setting)
    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        pushJsonPath(PropertyNames::kFont);
        if (j[PropertyNames::kFont].contains(PropertyNames::kJsonSize) && j[PropertyNames::kFont][PropertyNames::kJsonSize].is_number()) {
            float fontSize = (float)j[PropertyNames::kFont][PropertyNames::kJsonSize].get<int>();
            menuBar->setFontSize(fontSize);
            // auto-recalculate barHeight if not explicitly set。
            // 若 JSON 显式给出 rect.h（容器内优先经 rect 控高），则尊重 rect.h：
            // 容器内模式（自动手动定位）下 rect 生效，覆盖 auto（font.size×1.6）而非反向覆盖
            if (!j.contains(PropertyNames::kBarHeight)) {
                bool rectHasH = j.contains(PropertyNames::kJsonRect) &&
                                j[PropertyNames::kJsonRect].is_object() &&
                                j[PropertyNames::kJsonRect].contains(PropertyNames::kJsonH);
                if (!rectHasH) {
                    menuBar->setBarHeight(fontSize * 1.6f);
                }
            }
        }
        popJsonPath();
    }

    // barHeight (overrides auto-calculation from font.size)
    if (j.contains(PropertyNames::kBarHeight) && j[PropertyNames::kBarHeight].is_number()) {
        menuBar->setBarHeight(j[PropertyNames::kBarHeight].get<float>());
    }

    // manualPosition（手动定位：跳过全宽布局，setRect 自由生效——同屏多 MenuBar / 缩放对比）
    if (j.contains(PropertyNames::kManualPosition) && j[PropertyNames::kManualPosition].is_boolean()) {
        menuBar->setManualPosition(j[PropertyNames::kManualPosition].get<bool>());
        // manual 模式在通用 rect 解析之后才生效，重放 rect 使自由定位立即落地
        if (j.contains(PropertyNames::kJsonRect) && j[PropertyNames::kJsonRect].is_object()) {
            menuBar->setRect(parseRect(j[PropertyNames::kJsonRect]));
        }
    }

    // menus array
    if (j.contains(PropertyNames::kJsonMenus) && j[PropertyNames::kJsonMenus].is_array()) {
        pushJsonPath(PropertyNames::kJsonMenus);
        const json& menus = j[PropertyNames::kJsonMenus];
        for (size_t i = 0; i < menus.size(); ++i) {
            const json& menuJson = menus[i];
            string caption = menuJson.value(PropertyNames::kCaption, PropertyNames::kDefaultMenuTitle);

            if (menuJson.contains(PropertyNames::kItems) && menuJson[PropertyNames::kItems].is_array()) {
                auto panel = make_shared<MenuPanel>(nullptr, xScale, yScale);
                populateMenuPanel(panel, menuJson[PropertyNames::kItems], xScale, yScale);
                menuBar->addMenu(caption, panel);   // P0-72③：addMenu 首次回放 bar 状态
                // per-menu 属性在回放之后应用（避免被 bar 值覆盖；P0-72①③）
                if (menuJson.contains(PropertyNames::kFont) && menuJson[PropertyNames::kFont].is_object()) {
                    if (menuJson[PropertyNames::kFont].contains(PropertyNames::kJsonSize) &&
                        menuJson[PropertyNames::kFont][PropertyNames::kJsonSize].is_number()) {
                        panel->setFontSize((float)menuJson[PropertyNames::kFont][PropertyNames::kJsonSize].get<int>());
                    }
                    if (menuJson[PropertyNames::kFont].contains(PropertyNames::kJsonName) &&
                        menuJson[PropertyNames::kFont][PropertyNames::kJsonName].is_string()) {
                        panel->setFontName(FontNameFromString(menuJson[PropertyNames::kFont][PropertyNames::kJsonName].get<string>().c_str()));
                    }
                }
                if (menuJson.contains(PropertyNames::kItemHeightRatio) && menuJson[PropertyNames::kItemHeightRatio].is_number()) {
                    panel->setItemHeightRatio(menuJson[PropertyNames::kItemHeightRatio].get<float>());
                }
                if (menuJson.contains(PropertyNames::kShadowRadius) && menuJson[PropertyNames::kShadowRadius].is_number()) {
                    panel->setFloatProperty(PropertyNames::kShadowRadius, menuJson[PropertyNames::kShadowRadius].get<float>());
                }
            } else {
                pushJsonPath("menus[" + to_string(i) + "]");
                logWarn("menu entry \"" + caption + "\" has no 'items' array, skipping");
                popJsonPath();
            }
        }
        popJsonPath();
    }

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = menuBar;
    }

    return menuBar;
}

void LayoutParser::populateMenuPanel(shared_ptr<MenuPanel> panel, const json& items, float xScale, float yScale) {
    for (const auto& itemJson : items) {
        // Separator
        if (itemJson.contains(PropertyNames::kJsonType) && itemJson[PropertyNames::kJsonType].is_string() &&
            itemJson[PropertyNames::kJsonType].get<string>() == PropertyNames::kMenuTypeSeparator) {
            panel->addSeparator();
            continue;
        }

        // Determine type: SubMenu if has nested "items"
        MenuItemType type = MenuItemType::Normal;
        if (itemJson.contains(PropertyNames::kItems) && itemJson[PropertyNames::kItems].is_array()) {
            type = MenuItemType::SubMenu;
        }

        auto item = make_shared<MenuItem>(panel.get(), type, xScale, yScale);

        // Caption
        if (itemJson.contains(PropertyNames::kCaption) && itemJson[PropertyNames::kCaption].is_string()) {
            item->setCaption(itemJson[PropertyNames::kCaption].get<string>());
        }

        // Item id（CABI item-id 属性定位的目标）
        if (itemJson.contains(PropertyNames::kId) && itemJson[PropertyNames::kId].is_string()) {
            const string itemId = itemJson[PropertyNames::kId].get<string>();
            item->setItemId(itemId);
            // P0-87：注册进实例 id 表（FindControl 可达；与控件 id 同表，重名后注册覆盖；
            // 仅非空 id；子菜单项经同一递归天然覆盖）
            if (!itemId.empty()) {
                m_controlsById[itemId] = item;
            }
        }

        // Shortcut
        if (itemJson.contains(PropertyNames::kShortcut) && itemJson[PropertyNames::kShortcut].is_string()) {
            item->setShortcut(itemJson[PropertyNames::kShortcut].get<string>());
        }

        // Checked
        if (itemJson.contains(PropertyNames::kChecked) && itemJson[PropertyNames::kChecked].is_boolean()) {
            item->setChecked(itemJson[PropertyNames::kChecked].get<bool>());
        }

        // Enabled
        if (itemJson.contains(PropertyNames::kEnabled) && itemJson[PropertyNames::kEnabled].is_boolean()) {
            item->setEnable(itemJson[PropertyNames::kEnabled].get<bool>());
        }

        // P0-72④：item 级颜色（text-color 字符串=normal/对象四态；background-color 字符串或 {normal,hover}；hover-background-color 别名）
        if (itemJson.contains(PropertyNames::kItemTextColor)) {
            const auto& tc = itemJson[PropertyNames::kItemTextColor];
            StateColor sc(StateColor::Type::Text);
            if (tc.is_string()) {
                sc.setNormal(parseColor(tc));
            } else if (tc.is_object()) {
                if (tc.contains(PropertyNames::kStateKeyNormal))   sc.setNormal(parseColor(tc[PropertyNames::kStateKeyNormal]));
                if (tc.contains(PropertyNames::kStateKeyHover))    sc.setHover(parseColor(tc[PropertyNames::kStateKeyHover]));
                if (tc.contains(PropertyNames::kStateKeyPressed))  sc.setPressed(parseColor(tc[PropertyNames::kStateKeyPressed]));
                if (tc.contains(PropertyNames::kStateKeyDisabled)) sc.setDisabled(parseColor(tc[PropertyNames::kStateKeyDisabled]));
            }
            item->setTextStateColor(sc);
        }
        if (itemJson.contains(PropertyNames::kItemBackgroundColor)) {
            const auto& bg = itemJson[PropertyNames::kItemBackgroundColor];
            item->setBackgroundColor(parseSingleColor(bg));
            if (bg.is_object() && bg.contains(PropertyNames::kStateKeyHover)) {
                item->setHoverBackgroundColor(parseColor(bg[PropertyNames::kStateKeyHover]));
            }
        }
        if (itemJson.contains(PropertyNames::kHoverBackgroundColor)) {
            item->setHoverBackgroundColor(parseSingleColor(itemJson[PropertyNames::kHoverBackgroundColor]));
        }

        // SubMenu (recursive)
        if (itemJson.contains(PropertyNames::kItems) && itemJson[PropertyNames::kItems].is_array()) {
            auto subPanel = make_shared<MenuPanel>(nullptr, xScale, yScale);
            populateMenuPanel(subPanel, itemJson[PropertyNames::kItems], xScale, yScale);
            item->setSubMenu(subPanel);
        }

        // Events (onClick)
        if (itemJson.contains(PropertyNames::kJsonEvents) && itemJson[PropertyNames::kJsonEvents].is_object()) {
            parseEvents(item, itemJson);
        }

        // Menu 增强：前置控件容器（复用控件 JSON type 分发；缺 rect 补 {0,0,0,0} 占位，
        // 容器 rect 由 MenuItem::draw 按 icon 区布局覆盖；parent 传 nullptr，由 setLeadingControl 挂树）
        if (itemJson.contains(PropertyNames::kJsonLeadingControl) && itemJson[PropertyNames::kJsonLeadingControl].is_object()) {
            json lcJson = itemJson[PropertyNames::kJsonLeadingControl];
            if (!lcJson.contains(PropertyNames::kJsonRect)) {
                lcJson[PropertyNames::kJsonRect] = {
                    {PropertyNames::kJsonX, 0}, {PropertyNames::kJsonY, 0},
                    {PropertyNames::kJsonW, 0}, {PropertyNames::kJsonH, 0}
                };
            }
            auto lc = parseControl(lcJson, nullptr, 0);
            if (lc) {
                if (!item->trySetLeadingControl(lc, nullptr))
                    logWarn("menu item leadingControl rejected by validation, skipped");
            } else logWarn("menu item leadingControl parse failed, skipped");
        }
        if (itemJson.contains(PropertyNames::kJsonLeadingGap) && itemJson[PropertyNames::kJsonLeadingGap].is_number())
            item->setLeadingGap(itemJson[PropertyNames::kJsonLeadingGap].get<float>());
        if (itemJson.contains(PropertyNames::kJsonItemFont) && itemJson[PropertyNames::kJsonItemFont].is_string())
            item->setFontName(FontNameFromString(itemJson[PropertyNames::kJsonItemFont].get<string>().c_str()));
        if (itemJson.contains(PropertyNames::kJsonItemFontSize) && itemJson[PropertyNames::kJsonItemFontSize].is_number())
            item->setOwnFontSize(itemJson[PropertyNames::kJsonItemFontSize].get<int>());

        item->create();

        panel->addItem(item);
    }
}

// ==================== TextArea ====================

shared_ptr<TextArea> LayoutParser::parseTextArea(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto textArea = make_shared<TextArea>(parent, rect, xScale, yScale);
    adoptContext(textArea);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(textArea, PropertyNames::kThemeCatTextArea);
    textArea->setFont(m_theme.getFontName(PropertyNames::kThemeCatTextArea));
    textArea->setFontSize(m_theme.getFontSize(PropertyNames::kThemeCatTextArea));
    parseCommonProperties(textArea, j);

    if (j.contains(PropertyNames::kText) && j[PropertyNames::kText].is_string()) {
        textArea->setText(j[PropertyNames::kText].get<string>());
    }

    if (j.contains(PropertyNames::kPlaceholder) && j[PropertyNames::kPlaceholder].is_string()) {
        textArea->setPlaceholder(j[PropertyNames::kPlaceholder].get<string>());
    }

    if (j.contains(PropertyNames::kWordWrap) && j[PropertyNames::kWordWrap].is_boolean()) {
        textArea->setWordWrap(j[PropertyNames::kWordWrap].get<bool>());
    }

    if (j.contains(PropertyNames::kReadOnly) && j[PropertyNames::kReadOnly].is_boolean()) {
        textArea->setReadOnly(j[PropertyNames::kReadOnly].get<bool>());   // P0-83
    }

    if (j.contains(PropertyNames::kAutoScroll) && j[PropertyNames::kAutoScroll].is_boolean()) {
        textArea->setAutoScroll(j[PropertyNames::kAutoScroll].get<bool>());
    }
    if (j.contains(PropertyNames::kTabIndent) && j[PropertyNames::kTabIndent].is_boolean()) {
        textArea->setTabIndent(j[PropertyNames::kTabIndent].get<bool>());
    }
    if (j.contains(PropertyNames::kTabWidth) && j[PropertyNames::kTabWidth].is_number_integer()) {
        const int tw = j[PropertyNames::kTabWidth].get<int>();
        if (tw >= TextArea::kMinTabWidth && tw <= TextArea::kMaxTabWidth) textArea->setTabWidth(tw);
    }

    if (j.contains(PropertyNames::kLineHeight) && j[PropertyNames::kLineHeight].is_number()) {
        textArea->setLineHeight(j[PropertyNames::kLineHeight].get<int>());
    }

    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        pushJsonPath(PropertyNames::kFont);
        const json& font = j[PropertyNames::kFont];
        if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
            textArea->setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
        }
        if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
            textArea->setFontSize(font[PropertyNames::kJsonSize].get<int>());
        }
        popJsonPath();
    }

    if (j.contains(PropertyNames::kJsonAlignment) && j[PropertyNames::kJsonAlignment].is_string()) {
        textArea->setAlignmentMode(parseAlignment(j[PropertyNames::kJsonAlignment].get<string>()));
    }

    if (j.contains(PropertyNames::kJsonMargin)) {
        textArea->setMargin(parseMargin(j[PropertyNames::kJsonMargin]));
    }

    parseEvents(textArea, j);
    parseBindings(textArea, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = textArea;
    }

    registerEmbeddedParts(textArea.get(), j, ControlType::TextArea,
        { PropertyNames::kScrollBarProp, PropertyNames::kHScrollBarProp });
    textArea->create();
    if (UIContext* ctx = textArea->getContext()) ctx->applyEmbeddedConfigs(textArea.get());
    return textArea;
}

// ==================== CodeEditor（CR20261224001） ====================

shared_ptr<CodeEditor> LayoutParser::parseCodeEditor(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto editor = make_shared<CodeEditor>(parent, rect, xScale, yScale);
    adoptContext(editor);

    m_theme.applyCommonColors(editor, PropertyNames::kThemeCatCodeEditor);
    editor->setFont(m_theme.getFontName(PropertyNames::kThemeCatCodeEditor));
    editor->setFontSize(m_theme.getFontSize(PropertyNames::kThemeCatCodeEditor));
    parseCommonProperties(editor, j);

    if (j.contains(PropertyNames::kReadOnly) && j[PropertyNames::kReadOnly].is_boolean()) {
        editor->setReadOnly(j[PropertyNames::kReadOnly].get<bool>());
    }
    if (j.contains(PropertyNames::kTabIndent) && j[PropertyNames::kTabIndent].is_boolean()) {
        editor->setTabIndent(j[PropertyNames::kTabIndent].get<bool>());
    }
    if (j.contains(PropertyNames::kTabWidth) && j[PropertyNames::kTabWidth].is_number_integer()) {
        const int tw = j[PropertyNames::kTabWidth].get<int>();
        if (tw >= TextArea::kMinTabWidth && tw <= TextArea::kMaxTabWidth) editor->setTabWidth(tw);
    }

    if (j.contains(PropertyNames::kText) && j[PropertyNames::kText].is_string()) {
        editor->setText(j[PropertyNames::kText].get<string>());
    }

    if (j.contains(PropertyNames::kLineHeight) && j[PropertyNames::kLineHeight].is_number()) {
        const double lh = j[PropertyNames::kLineHeight].get<double>();
        if (lh >= 1.0 && lh <= 100000.0) editor->setLineHeight(static_cast<int>(std::lround(lh)));
    }

    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        pushJsonPath(PropertyNames::kFont);
        const json& font = j[PropertyNames::kFont];
        if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
            editor->setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
        }
        if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
            editor->setFontSize(font[PropertyNames::kJsonSize].get<int>());
        }
        popJsonPath();
    }

    if (j.contains(PropertyNames::kShowLineNumbers) && j[PropertyNames::kShowLineNumbers].is_boolean()) {
        editor->setBoolProperty(PropertyNames::kShowLineNumbers, j[PropertyNames::kShowLineNumbers].get<bool>() ? 1 : 0);
    }
    if (j.contains(PropertyNames::kCurrentLineHighlight) && j[PropertyNames::kCurrentLineHighlight].is_boolean()) {
        editor->setBoolProperty(PropertyNames::kCurrentLineHighlight, j[PropertyNames::kCurrentLineHighlight].get<bool>() ? 1 : 0);
    }

    const char* gutterNumericKeys[] = {
        PropertyNames::kGutterWidth, PropertyNames::kGutterMinWidth,
        PropertyNames::kGutterPadding, PropertyNames::kGutterBorderWidth
    };
    for (const char* key : gutterNumericKeys) {
        if (j.contains(key) && j[key].is_number()) {
            editor->setFloatProperty(key, j[key].get<float>());
        }
    }

    const char* colorKeys[] = {
        PropertyNames::kGutterBackground, PropertyNames::kGutterTextColor,
        PropertyNames::kGutterBorderColor, PropertyNames::kCurrentLineBackground,
        PropertyNames::kSelectionBackground
    };
    for (const char* key : colorKeys) {
        if (j.contains(key) && (j[key].is_string() || j[key].is_object())) {
            editor->setColorProperty(key, parseSingleColor(j[key]));
        }
    }

    parseEvents(editor, j);
    parseBindings(editor, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = editor;
    }

    registerEmbeddedParts(editor.get(), j, ControlType::CodeEditor,
        { PropertyNames::kScrollBarProp, PropertyNames::kHScrollBarProp });
    editor->create();
    if (UIContext* ctx = editor->getContext()) ctx->applyEmbeddedConfigs(editor.get());
    return editor;
}

// ==================== CheckBox ====================

static CheckState parseCheckState(const string& s) {
    if (s == PropertyNames::kCheckChecked)        return CheckState::Checked;
    if (s == PropertyNames::kCheckIndeterminate)  return CheckState::Indeterminate;
    return CheckState::Unchecked;
}

static CheckBoxStyle parseCheckBoxStyle(const string& s) {
    if (s == PropertyNames::kStyleCross)   return CheckBoxStyle::Cross;
    if (s == PropertyNames::kStyleCircle)  return CheckBoxStyle::Circle;
    return CheckBoxStyle::Classic;
}

static CheckBoxLayout parseCheckBoxLayout(const string& s) {
    if (s == PropertyNames::kLayoutTextLeft) return CheckBoxLayout::TextLeft;
    return CheckBoxLayout::TextRight;
}

static CheckBoxVerticalAlign parseCheckBoxVerticalAlign(const string& s) {
    if (s == PropertyNames::kVAlignTop)    return CheckBoxVerticalAlign::Top;
    if (s == PropertyNames::kVAlignBottom) return CheckBoxVerticalAlign::Bottom;
    return CheckBoxVerticalAlign::Center;
}

shared_ptr<CheckBox> LayoutParser::parseCheckBox(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    const bool requestedVisible = j.value(PropertyNames::kVisible, true);

    auto checkBox = make_shared<CheckBox>(parent, rect, xScale, yScale);
    adoptContext(checkBox);   // P0-81：构造即绑定目标实例上下文

    PendingCheckBoxCaption pendingCaption;
    pendingCaption.box = checkBox;

    m_theme.applyCommonColors(checkBox, PropertyNames::kThemeCatCheckBox);
    parseCommonProperties(checkBox, j);

    if (j.contains(PropertyNames::kCaption) && j[PropertyNames::kCaption].is_string()) {
        checkBox->setStringProperty(PropertyNames::kCaption, j[PropertyNames::kCaption].get<string>().c_str());   // #15：经宿主字段
    }

    int cbFontSize = m_theme.getFontSize(PropertyNames::kThemeCatCheckBox);
    checkBox->setCaptionSize((float)cbFontSize);   // #15：经宿主字段（recreate 不回落）

    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        const json& font = j[PropertyNames::kFont];
        if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string())
            checkBox->setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
    }

    if (j.contains(PropertyNames::kFontSize) && j[PropertyNames::kFontSize].is_number()) {
        checkBox->setCaptionSize(j[PropertyNames::kFontSize].get<float>());   // #15：经宿主字段
    }

    // 兼容别名：checked 布尔（运行时 kChecked 同义；check-state 显式优先）
    if (j.contains(PropertyNames::kChecked) && j[PropertyNames::kChecked].is_boolean())
        checkBox->setBoolProperty(PropertyNames::kChecked, j[PropertyNames::kChecked].get<bool>() ? 1 : 0);
    if (j.contains(PropertyNames::kCheckState) && j[PropertyNames::kCheckState].is_string()) {
        checkBox->setCheckState(parseCheckState(j[PropertyNames::kCheckState].get<string>()));
    }

    if (j.contains(PropertyNames::kJsonStyle) && j[PropertyNames::kJsonStyle].is_string()) {
        checkBox->setStyle(parseCheckBoxStyle(j[PropertyNames::kJsonStyle].get<string>()));
    }

    if (j.contains(PropertyNames::kLayout) && j[PropertyNames::kLayout].is_string()) {
        checkBox->setLayout(parseCheckBoxLayout(j[PropertyNames::kLayout].get<string>()));
    }

    if (j.contains(PropertyNames::kVerticalAlign) && j[PropertyNames::kVerticalAlign].is_string()) {
        checkBox->setVerticalAlign(parseCheckBoxVerticalAlign(j[PropertyNames::kVerticalAlign].get<string>()));
    }

    if (j.contains(PropertyNames::kSizeRatio) && j[PropertyNames::kSizeRatio].is_number()) {
        checkBox->setSizeRatio(j[PropertyNames::kSizeRatio].get<float>());
    }

    if (j.contains(PropertyNames::kTriState) && j[PropertyNames::kTriState].is_boolean()) {
        checkBox->setTriStateEnabled(j[PropertyNames::kTriState].get<bool>());
    }

    // Theme CheckBox-specific colors (defaults)
    SColor themeCheck;
    if (m_theme.getColorOpt(PropertyNames::kThemeCheckboxCheck, themeCheck))
        checkBox->setCheckColor(themeCheck);
    SColor themeCross;
    if (m_theme.getColorOpt(PropertyNames::kThemeCheckboxCross, themeCross))
        checkBox->setCrossColor(themeCross);
    SColor themeIndet;
    if (m_theme.getColorOpt(PropertyNames::kThemeCheckboxIndeterminate, themeIndet))
        checkBox->setIndeterminateColor(themeIndet);
    SColor themeBoxBorder;
    if (m_theme.getColorOpt(PropertyNames::kThemeCheckboxBoxBorder, themeBoxBorder))
        checkBox->setBoxBorderColor(themeBoxBorder);

    // CheckBox-specific colors (JSON overrides)
    if (j.contains(PropertyNames::kJsonColors) && j[PropertyNames::kJsonColors].is_object()) {
        const json& colors = j[PropertyNames::kJsonColors];
        if (colors.contains(PropertyNames::kJsonCheckColor)) {
            checkBox->setCheckColor(parseColor(colors[PropertyNames::kJsonCheckColor]));
        }
        if (colors.contains(PropertyNames::kJsonCrossColor)) {
            checkBox->setCrossColor(parseColor(colors[PropertyNames::kJsonCrossColor]));
        }
        if (colors.contains(PropertyNames::kJsonIndeterminateColor)) {
            checkBox->setIndeterminateColor(parseColor(colors[PropertyNames::kJsonIndeterminateColor]));
        }
        if (colors.contains(PropertyNames::kJsonBoxBorderColor)) {
            checkBox->setBoxBorderColor(parseColor(colors[PropertyNames::kJsonBoxBorderColor]));
        }
    }

    // CR20261116001：caption-label 内嵌 Label 配置（inner wins；宿主快照在 createCaption 应用）
    if (j.contains(PropertyNames::kCaptionLabel) && j[PropertyNames::kCaptionLabel].is_object()) {
        pushJsonPath(PropertyNames::kCaptionLabel);
        const json& cl = j[PropertyNames::kCaptionLabel];
        if (cl.contains(PropertyNames::kTextShadowBlur)) {
            static bool loggedAlias = false;
            if (!loggedAlias) { Platform::Log("caption-label: text-shadow-blur is a standalone Label alias; use shadow.blur"); loggedAlias = true; }
        }
        if (cl.contains(PropertyNames::kCaption) && cl[PropertyNames::kCaption].is_string())
            checkBox->setStringProperty(PropertyNames::kCaption, cl[PropertyNames::kCaption].get<string>().c_str());
        if (cl.contains(PropertyNames::kFont) && cl[PropertyNames::kFont].is_object()) {
            const json& font = cl[PropertyNames::kFont];
            if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
                const FontName name = parseFontName(font[PropertyNames::kJsonName].get<string>());
                checkBox->setFont(name);
                pendingCaption.fontName = name;
                pendingCaption.fontNameSet = true;
            }
            if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
                const float size = font[PropertyNames::kJsonSize].get<float>();
                checkBox->setCaptionSize(size);
                pendingCaption.fontSize = size;
                pendingCaption.fontSizeSet = true;
            }
            if (font.contains(PropertyNames::kJsonStyle) && (font[PropertyNames::kJsonStyle].is_string() || font[PropertyNames::kJsonStyle].is_array()))
                checkBox->setCaptionFontStyle(parseFontStyle(font[PropertyNames::kJsonStyle]));
        }
        if (cl.contains(PropertyNames::kJsonAlignment) && cl[PropertyNames::kJsonAlignment].is_string())
            checkBox->setCaptionAlignment(parseAlignment(cl[PropertyNames::kJsonAlignment].get<string>()));
        if (cl.contains(PropertyNames::kShadow) && cl[PropertyNames::kShadow].is_object()) {
            const json& shadow = cl[PropertyNames::kShadow];
            if (shadow.contains(PropertyNames::kEnabled) && shadow[PropertyNames::kEnabled].is_boolean())
                checkBox->setBoolProperty(PropertyNames::kShadow, shadow[PropertyNames::kEnabled].get<bool>() ? 1 : 0);
            if (shadow.contains(PropertyNames::kJsonOffset) && shadow[PropertyNames::kJsonOffset].is_object()) {
                const json& off = shadow[PropertyNames::kJsonOffset];
                if (off.contains(PropertyNames::kJsonX)) checkBox->setFloatProperty(PropertyNames::kShadowOffsetX, off[PropertyNames::kJsonX].get<float>());
                if (off.contains(PropertyNames::kJsonY)) checkBox->setFloatProperty(PropertyNames::kShadowOffsetY, off[PropertyNames::kJsonY].get<float>());
            }
            if (shadow.contains(PropertyNames::kBoxShadowBlur) && shadow[PropertyNames::kBoxShadowBlur].is_number())
                checkBox->setCaptionTextShadowBlur(shadow[PropertyNames::kBoxShadowBlur].get<float>());
        }
        if (cl.contains(PropertyNames::kLineHeight) && cl[PropertyNames::kLineHeight].is_number())
            checkBox->setCaptionLineHeight(cl[PropertyNames::kLineHeight].get<int>());
        if (cl.contains(PropertyNames::kLineSpacingRatio) && cl[PropertyNames::kLineSpacingRatio].is_number())
            checkBox->setCaptionLineSpacingRatio(cl[PropertyNames::kLineSpacingRatio].get<float>());
        if (cl.contains(PropertyNames::kJsonColors) && cl[PropertyNames::kJsonColors].is_object()) {
            const json& colors = cl[PropertyNames::kJsonColors];
            if (colors.contains(PropertyNames::kText))       applyColorGroupPerKey(checkBox.get(), colors[PropertyNames::kText], PropertyNames::kText);
            if (colors.contains(PropertyNames::kTextShadow)) applyColorGroupPerKey(checkBox.get(), colors[PropertyNames::kTextShadow], PropertyNames::kTextShadow);
        }
        popJsonPath();
    }

    parseEvents(checkBox, j);
    parseBindings(checkBox, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = checkBox;
    }

    checkBox->create();
    // 子控件构造时已继承父 context，adoptContext 不再触发 create；末尾 create 会把
    // ControlImpl::create 的默认 visible=true 恢复出来。解析后按 JSON 显式可见性回写。
    checkBox->setVisible(requestedVisible);

    // CR20261212001：caption 在解析期被 DeferRecreate 抑制；延迟到继承结束后统一重放/重建。
    m_pendingCheckBoxCaptions.push_back(std::move(pendingCaption));
    return checkBox;
}

// ==================== ProgressBar ====================

static ProgressBarStyle parseProgressBarStyle(const string& s) {
    if (s == PropertyNames::kOrientVertical) return ProgressBarStyle::Vertical;
    return ProgressBarStyle::Horizontal;
}

static ProgressBarTextMode parseProgressBarTextMode(const string& s) {
    if (s == PropertyNames::kTextModeNone)    return ProgressBarTextMode::None;
    if (s == PropertyNames::kTextModeCustom)  return ProgressBarTextMode::Custom;
    return ProgressBarTextMode::Percent;
}

shared_ptr<ProgressBar> LayoutParser::parseProgressBar(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto progressBar = make_shared<ProgressBar>(parent, rect, xScale, yScale);
    adoptContext(progressBar);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(progressBar, PropertyNames::kThemeCatProgressBar);
    progressBar->setFont(m_theme.getFontName(PropertyNames::kThemeCatProgressBar));
    progressBar->setFontSize(m_theme.getFontSize(PropertyNames::kThemeCatProgressBar));
    parseCommonProperties(progressBar, j);

    if (j.contains(PropertyNames::kValue) && j[PropertyNames::kValue].is_number()) {
        progressBar->setValue(j[PropertyNames::kValue].get<float>());
    }

    if (j.contains(PropertyNames::kJsonRange) && j[PropertyNames::kJsonRange].is_object()) {
        float minVal = j[PropertyNames::kJsonRange].value(PropertyNames::kJsonMin, 0.0f);
        float maxVal = j[PropertyNames::kJsonRange].value(PropertyNames::kJsonMax, 100.0f);
        progressBar->setRange(minVal, maxVal);
    }

    if (j.contains(PropertyNames::kJsonStyle) && j[PropertyNames::kJsonStyle].is_string()) {
        progressBar->setStyle(parseProgressBarStyle(j[PropertyNames::kJsonStyle].get<string>()));
    }

    if (j.contains(PropertyNames::kTextMode) && j[PropertyNames::kTextMode].is_string()) {
        progressBar->setTextMode(parseProgressBarTextMode(j[PropertyNames::kTextMode].get<string>()));
    }

    if (j.contains(PropertyNames::kTextContent) && j[PropertyNames::kTextContent].is_string()) {
        // P0-27c：text 键直达（自动切 custom 模式；后设 custom-text 可覆盖）
        progressBar->setCustomText(j[PropertyNames::kTextContent].get<string>());
        progressBar->setTextMode(ProgressBarTextMode::Custom);
    }
    if (j.contains(PropertyNames::kCustomText) && j[PropertyNames::kCustomText].is_string()) {
        progressBar->setCustomText(j[PropertyNames::kCustomText].get<string>());
    }

    if (j.contains(PropertyNames::kAnimationSpeed) && j[PropertyNames::kAnimationSpeed].is_number()) {
        progressBar->setAnimationSpeed(j[PropertyNames::kAnimationSpeed].get<float>());
    }

    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        pushJsonPath(PropertyNames::kFont);
        const json& font = j[PropertyNames::kFont];
        if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
            progressBar->setFont(parseFontName(font[PropertyNames::kJsonName].get<string>()));
        }
        if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
            progressBar->setFontSize(font[PropertyNames::kJsonSize].get<int>());
        }
        popJsonPath();
    }

    if (j.contains(PropertyNames::kJsonAlignment) && j[PropertyNames::kJsonAlignment].is_string()) {
        progressBar->setAlignmentMode(parseAlignment(j[PropertyNames::kJsonAlignment].get<string>()));
    }

    // Theme ProgressBar-specific colors (defaults)
    SColor themeProgress;
    if (m_theme.getColorOpt(PropertyNames::kThemeProgressbarProgress, themeProgress))
        progressBar->setProgressColor(themeProgress);
    SColor themeTrack;
    if (m_theme.getColorOpt(PropertyNames::kThemeProgressbarTrack, themeTrack))
        progressBar->setBackgroundColor(themeTrack);

    // ProgressBar-specific colors (JSON overrides)
    if (j.contains(PropertyNames::kJsonColors) && j[PropertyNames::kJsonColors].is_object()) {
        const json& colors = j[PropertyNames::kJsonColors];
        if (colors.contains(PropertyNames::kJsonProgressColor)) {
            progressBar->setProgressColor(parseColor(colors[PropertyNames::kJsonProgressColor]));
        }
        if (colors.contains(PropertyNames::kJsonBackgroundColor)) {
            progressBar->setBackgroundColor(parseColor(colors[PropertyNames::kJsonBackgroundColor]));
        }
    }

    parseEvents(progressBar, j);
    parseBindings(progressBar, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = progressBar;
    }

    progressBar->create();
    return progressBar;
}

// ==================== Slider ====================

static SliderStyle parseSliderStyle(const string& s) {
    if (s == PropertyNames::kOrientVertical) return SliderStyle::Vertical;
    return SliderStyle::Horizontal;
}

shared_ptr<Slider> LayoutParser::parseSlider(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    auto slider = make_shared<Slider>(parent, rect);
    adoptContext(slider);   // P0-81：构造即绑定目标实例上下文

    if (j.contains(PropertyNames::kJsonRange) && j[PropertyNames::kJsonRange].is_object()) {
        float minVal = j[PropertyNames::kJsonRange].value(PropertyNames::kJsonMin, 0.0f);
        float maxVal = j[PropertyNames::kJsonRange].value(PropertyNames::kJsonMax, 100.0f);
        slider->setRange(minVal, maxVal);
    }

    if (j.contains(PropertyNames::kValue) && j[PropertyNames::kValue].is_number())
        slider->setValue(j[PropertyNames::kValue].get<float>());

    if (j.contains(PropertyNames::kStep) && j[PropertyNames::kStep].is_number())
        slider->setStep(j[PropertyNames::kStep].get<float>());

    if (j.contains(PropertyNames::kJsonStyle) && j[PropertyNames::kJsonStyle].is_string())
        slider->setStyle(parseSliderStyle(j[PropertyNames::kJsonStyle].get<string>()));

    if (j.contains(PropertyNames::kReverse) && j[PropertyNames::kReverse].is_boolean())
        slider->setReverse(j[PropertyNames::kReverse].get<bool>());

    if (j.contains(PropertyNames::kTrack) && j[PropertyNames::kTrack].is_object()) {
        const json& track = j[PropertyNames::kTrack];
        if (track.contains(PropertyNames::kThickness) && track[PropertyNames::kThickness].is_number())
            slider->setTrackThickness(track[PropertyNames::kThickness].get<float>());
        if (track.contains(PropertyNames::kColor) && track[PropertyNames::kColor].is_object())
            slider->setTrackColor(parseSingleColor(track[PropertyNames::kColor]));
        if (track.contains(PropertyNames::kJsonFillColor) && track[PropertyNames::kJsonFillColor].is_object())
            slider->setTrackFillColor(parseSingleColor(track[PropertyNames::kJsonFillColor]));
    }

    if (j.contains(PropertyNames::kThumb) && j[PropertyNames::kThumb].is_object()) {
        const json& thumb = j[PropertyNames::kThumb];
        if (thumb.contains(PropertyNames::kJsonSize) && thumb[PropertyNames::kJsonSize].is_number())
            slider->setThumbSize(thumb[PropertyNames::kJsonSize].get<float>());
        if (thumb.contains(PropertyNames::kShape) && thumb[PropertyNames::kShape].is_string())
            slider->setEnumProperty(PropertyNames::kThumbShape,
                                    thumb[PropertyNames::kShape].get<string>().c_str());
        if (thumb.contains(PropertyNames::kColor) && thumb[PropertyNames::kColor].is_object())
            slider->setThumbColor(parseSingleColor(thumb[PropertyNames::kColor]));
        if (thumb.contains(PropertyNames::kJsonBorderColor) && thumb[PropertyNames::kJsonBorderColor].is_object())
            slider->setThumbBorderColor(parseSingleColor(thumb[PropertyNames::kJsonBorderColor]));
        if (thumb.contains(PropertyNames::kJsonHoverColor) && thumb[PropertyNames::kJsonHoverColor].is_object())
            slider->setThumbHoverColor(parseSingleColor(thumb[PropertyNames::kJsonHoverColor]));
    }
    // CR20261209002：扁平拇指属性键兼容（C ABI 属性名）；thumb.shape 优先，非法值不回退
    const bool hasNestedThumbShape =
        j.contains(PropertyNames::kThumb) && j[PropertyNames::kThumb].is_object() &&
        j[PropertyNames::kThumb].contains(PropertyNames::kShape);
    if (!hasNestedThumbShape &&
        j.contains(PropertyNames::kThumbShape) && j[PropertyNames::kThumbShape].is_string())
        slider->setEnumProperty(PropertyNames::kThumbShape,
                                j[PropertyNames::kThumbShape].get<string>().c_str());

    if (j.contains(PropertyNames::kShowValueLabel) && j[PropertyNames::kShowValueLabel].is_boolean())
        slider->setShowValueLabel(j[PropertyNames::kShowValueLabel].get<bool>());

    if (j.contains(PropertyNames::kLabelFormat) && j[PropertyNames::kLabelFormat].is_string())
        slider->setLabelFormat(j[PropertyNames::kLabelFormat].get<string>());

    if (j.contains(PropertyNames::kLabelGap) && j[PropertyNames::kLabelGap].is_number())
        slider->setLabelGap(j[PropertyNames::kLabelGap].get<float>());

    if (j.contains(PropertyNames::kTick) && j[PropertyNames::kTick].is_object()) {
        const json& tick = j[PropertyNames::kTick];
        if (tick.contains(PropertyNames::kJsonInterval) && tick[PropertyNames::kJsonInterval].is_number())
            slider->setTickInterval(tick[PropertyNames::kJsonInterval].get<float>());
        if (tick.contains(PropertyNames::kJsonLength) && tick[PropertyNames::kJsonLength].is_number())
            slider->setTickLength(tick[PropertyNames::kJsonLength].get<float>());
        if (tick.contains(PropertyNames::kColor) && tick[PropertyNames::kColor].is_object())
            slider->setTickColor(parseSingleColor(tick[PropertyNames::kColor]));
    }

    parseCommonProperties(std::static_pointer_cast<ControlImpl>(slider), j);
    parseEvents(std::static_pointer_cast<ControlImpl>(slider), j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = slider;

    slider->create();
    return slider;
}

// ==================== NumericUpDown ====================

shared_ptr<NumericUpDown> LayoutParser::parseNumericUpDown(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto nud = make_shared<NumericUpDown>(parent, rect, xScale, yScale);
    adoptContext(nud);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(nud, PropertyNames::kThemeCatNumericUpDown);
    parseCommonProperties(nud, j);

    if (j.contains(PropertyNames::kValue))
        nud->setValue(j[PropertyNames::kValue].get<double>());

    if (j.contains(PropertyNames::kJsonRange) && j[PropertyNames::kJsonRange].is_object()) {
        double mn = j[PropertyNames::kJsonRange].value(PropertyNames::kJsonMin, 0.0);
        double mx = j[PropertyNames::kJsonRange].value(PropertyNames::kJsonMax, 100.0);
        nud->setRange(mn, mx);
    }

    if (j.contains(PropertyNames::kStep))
        nud->setStep(j[PropertyNames::kStep].get<double>());

    if (j.contains(PropertyNames::kPageStep))
        nud->setPageStep(j[PropertyNames::kPageStep].get<double>());

    if (j.contains(PropertyNames::kDecimals))
        nud->setDecimals(j[PropertyNames::kDecimals].get<int>());

    if (j.contains(PropertyNames::kPlaceholder))
        nud->setPlaceholder(j[PropertyNames::kPlaceholder].get<string>());

    if (j.contains(PropertyNames::kReadOnly))
        nud->setReadOnly(j[PropertyNames::kReadOnly].get<bool>());

    if (j.contains(PropertyNames::kButtonWidth))
        nud->setButtonWidth(j[PropertyNames::kButtonWidth].get<float>());

    {
        const char* colorKeys[] = {
            PropertyNames::kArrow, PropertyNames::kArrowHover, PropertyNames::kArrowPressed,
            PropertyNames::kArrowBg, PropertyNames::kArrowBgHover,
            PropertyNames::kArrowBgPressed, PropertyNames::kArrowSeparator
        };
        for (const char* key : colorKeys) {
            if (!j.contains(key)) continue;
            SColor c;
            if (StrictColor::parseJson(j[key], c))
                nud->setColorProperty(key, c);
            else
                logWarn(string("numeric-up-down: invalid color for ") + key + ", ignored");
        }
    }

    parseEvents(nud, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = nud;

    nud->create();
    return nud;
}

// ==================== Splitter ====================

shared_ptr<Splitter> LayoutParser::parseSplitter(const json& j, Control* parent) {
    SRect rect = {0, 0, 10, 10};
    if (j.contains(PropertyNames::kJsonRect)) rect = parseRect(j[PropertyNames::kJsonRect]);

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto sp = make_shared<Splitter>(parent, rect, xScale, yScale);
    adoptContext(sp);   // P0-81：构造即绑定目标实例上下文
    m_theme.applyCommonColors(sp, PropertyNames::kThemeCatSplitter);
    parseCommonProperties(sp, j);

    if (j.contains(PropertyNames::kOrientation)) {
        string orient = j[PropertyNames::kOrientation].get<string>();
        sp->setOrientation(orient == PropertyNames::kOrientVertical);
    }

    if (j.contains(PropertyNames::kJsonFirstPanel) && j.contains(PropertyNames::kJsonSecondPanel)) {
        string firstId = j[PropertyNames::kJsonFirstPanel].get<string>();
        string secondId = j[PropertyNames::kJsonSecondPanel].get<string>();
        auto first = findControlById(firstId);
        auto second = findControlById(secondId);
        if (first && second) {
            sp->setLinkedControls(first, second);
            SRect fr = first->getRect();
            if (sp->isHorizontal()) {
                sp->setRect({fr.left + fr.width, fr.top,
                             sp->getThickness(), fr.height});
            } else {
                sp->setRect({fr.left, fr.top + fr.height,
                             fr.width, sp->getThickness()});
            }
        }
    }

    if (j.contains(PropertyNames::kJsonMinFirst))
        sp->setMinSize(j[PropertyNames::kJsonMinFirst].get<float>(), sp->getMinSecond());
    if (j.contains(PropertyNames::kJsonMinSecond))
        sp->setMinSize(sp->getMinFirst(), j[PropertyNames::kJsonMinSecond].get<float>());
    if (j.contains(PropertyNames::kThickness))
        sp->setThickness(j[PropertyNames::kThickness].get<float>());
    if (j.contains(PropertyNames::kRatio))
        sp->setSplitRatio(j[PropertyNames::kRatio].get<float>());

    parseEvents(sp, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = sp;

    sp->create();
    return sp;
}

// ==================== TreeView ====================

shared_ptr<TreeView> LayoutParser::parseTreeView(const json& j, Control* parent) {
    SRect rect = {0, 0, 200, 300};
    if (j.contains(PropertyNames::kJsonRect)) rect = parseRect(j[PropertyNames::kJsonRect]);

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto tv = make_shared<TreeView>(parent, rect, xScale, yScale);
    adoptContext(tv);   // P0-81：构造即绑定目标实例上下文
    m_theme.applyCommonColors(tv, PropertyNames::kThemeCatTreeView);
    parseCommonProperties(tv, j);

    // P0-74②：控件级行悬停/选中色（运行时键 "hover"/"selected"；color 单色）
    if (j.contains(PropertyNames::kTreeHover))
        tv->setColorProperty(PropertyNames::kTreeHover, parseSingleColor(j[PropertyNames::kTreeHover]));
    if (j.contains(PropertyNames::kTreeSelected))
        tv->setColorProperty(PropertyNames::kTreeSelected, parseSingleColor(j[PropertyNames::kTreeSelected]));

    if (j.contains(PropertyNames::kIndentWidth))
        tv->setIndentWidth(j[PropertyNames::kIndentWidth].get<float>());
    if (j.contains(PropertyNames::kRowHeight))
        tv->setRowHeight(j[PropertyNames::kRowHeight].get<float>());
    if (j.contains(PropertyNames::kLabelWidth) && j[PropertyNames::kLabelWidth].is_number())
        tv->setLabelWidth(j[PropertyNames::kLabelWidth].get<float>());
    // CR20261127005：节点标签换行 / 最大行数
    if (j.contains(PropertyNames::kLabelWrap) && j[PropertyNames::kLabelWrap].is_boolean())
        tv->setLabelWrap(j[PropertyNames::kLabelWrap].get<bool>());
    if (j.contains(PropertyNames::kLabelWrapMaxLines) && j[PropertyNames::kLabelWrapMaxLines].is_number_integer())
        tv->setLabelWrapMaxLines(j[PropertyNames::kLabelWrapMaxLines].get<int>());
    if (j.contains(PropertyNames::kLabelWrapPadY) && j[PropertyNames::kLabelWrapPadY].is_number())
        tv->setLabelWrapPadY(j[PropertyNames::kLabelWrapPadY].get<float>());
    if (j.contains(PropertyNames::kLabelWrapLineGap) && j[PropertyNames::kLabelWrapLineGap].is_number())
        tv->setLabelWrapLineGap(j[PropertyNames::kLabelWrapLineGap].get<float>());
    if (j.contains(PropertyNames::kCycleNavigation))
        tv->setCycleNavigation(j[PropertyNames::kCycleNavigation].get<bool>());
    if (j.contains(PropertyNames::kDefaultExpand))
        tv->setDefaultExpand(j[PropertyNames::kDefaultExpand].get<bool>());
    // P0-112：节点标签就地编辑属性
    if (j.contains(PropertyNames::kLabelEditing) && j[PropertyNames::kLabelEditing].is_boolean())
        tv->setBoolProperty(PropertyNames::kLabelEditing, j[PropertyNames::kLabelEditing].get<bool>() ? 1 : 0);
    if (j.contains(PropertyNames::kReadOnlyIds) && j[PropertyNames::kReadOnlyIds].is_string())
        tv->setStringProperty(PropertyNames::kReadOnlyIds, j[PropertyNames::kReadOnlyIds].get<string>().c_str());

    if (j.contains(PropertyNames::kItems) && j[PropertyNames::kItems].is_array()) {
        vector<shared_ptr<TreeNode>> items;
        function<void(const json&, vector<shared_ptr<TreeNode>>&)> parseItems;
        parseItems = [&](const json& arr, vector<shared_ptr<TreeNode>>& out) {
            for (const auto& item : arr) {
                auto node = make_shared<TreeNode>();
                node->id = item.value(PropertyNames::kId, "");
                node->label = item.value(PropertyNames::kJsonLabel, "");
                node->expanded = item.value(PropertyNames::kJsonExpanded, false);
                if (item.contains(PropertyNames::kJsonLeadingGap) && item[PropertyNames::kJsonLeadingGap].is_number())
                    node->leadingGap = item[PropertyNames::kJsonLeadingGap].get<float>();
                if (item.contains(PropertyNames::kJsonAlignment) && item[PropertyNames::kJsonAlignment].is_string())
                    node->leadingAlign = parseAlignment(item[PropertyNames::kJsonAlignment].get<string>());
                if (item.contains(PropertyNames::kJsonItemFont) && item[PropertyNames::kJsonItemFont].is_string())
                    node->fontName = FontNameFromString(item[PropertyNames::kJsonItemFont].get<string>().c_str());
                if (item.contains(PropertyNames::kJsonItemFontSize) && item[PropertyNames::kJsonItemFontSize].is_number())
                    node->fontSize = item[PropertyNames::kJsonItemFontSize].get<int>();
                // P0-62②：节点样式简写键（与 ListView 表头同族；text-color 字符串=normal / 对象=四态）
                if (item.contains(PropertyNames::kItemTextColor)) {
                    const auto& tc = item[PropertyNames::kItemTextColor];
                    if (tc.is_string()) {
                        node->textColor.setNormal(parseColor(tc));
                        node->textColorMask |= 1;
                        node->hasTextStyle = true;
                        node->hasStyle = true;
                    } else if (tc.is_object()) {
                        if (tc.contains(PropertyNames::kStateKeyNormal) && tc[PropertyNames::kStateKeyNormal].is_string()) {
                            node->textColor.setNormal(parseColor(tc[PropertyNames::kStateKeyNormal]));
                            node->textColorMask |= 1;
                        }
                        if (tc.contains(PropertyNames::kStateKeyHover) && tc[PropertyNames::kStateKeyHover].is_string()) {
                            node->textColor.setHover(parseColor(tc[PropertyNames::kStateKeyHover]));
                            node->textColorMask |= 2;
                        }
                        if (tc.contains(PropertyNames::kStateKeyPressed) && tc[PropertyNames::kStateKeyPressed].is_string()) {
                            node->textColor.setPressed(parseColor(tc[PropertyNames::kStateKeyPressed]));
                            node->textColorMask |= 4;
                        }
                        if (tc.contains(PropertyNames::kStateKeyDisabled) && tc[PropertyNames::kStateKeyDisabled].is_string()) {
                            node->textColor.setDisabled(parseColor(tc[PropertyNames::kStateKeyDisabled]));
                            node->textColorMask |= 8;
                        }
                        node->hasTextStyle = true;
                        node->hasStyle = true;
                    }
                }
                if (item.contains(PropertyNames::kItemBackgroundColor)) {
                    const auto& bc = item[PropertyNames::kItemBackgroundColor];
                    if (bc.is_string()) {
                        const SColor c = parseColor(bc);
                        node->bgColor = StateColor(c, c, c, c);   // 单色四态同色（bgMask=0 → 叠加生效）
                        node->hasBgStyle = true;
                        node->hasStyle = true;
                    } else if (bc.is_object()) {                  // P0-64②：对象四态（显式态经 bgMask 豁免叠加）
                        if (bc.contains(PropertyNames::kStateKeyNormal) && bc[PropertyNames::kStateKeyNormal].is_string()) {
                            node->bgColor.setNormal(parseColor(bc[PropertyNames::kStateKeyNormal]));
                            node->bgMask |= 1;
                        }
                        if (bc.contains(PropertyNames::kStateKeyHover) && bc[PropertyNames::kStateKeyHover].is_string()) {
                            node->bgColor.setHover(parseColor(bc[PropertyNames::kStateKeyHover]));
                            node->bgMask |= 2;
                        }
                        if (bc.contains(PropertyNames::kStateKeyPressed) && bc[PropertyNames::kStateKeyPressed].is_string()) {
                            node->bgColor.setPressed(parseColor(bc[PropertyNames::kStateKeyPressed]));
                            node->bgMask |= 4;
                        }
                        if (bc.contains(PropertyNames::kStateKeyDisabled) && bc[PropertyNames::kStateKeyDisabled].is_string()) {
                            node->bgColor.setDisabled(parseColor(bc[PropertyNames::kStateKeyDisabled]));
                            node->bgMask |= 8;
                        }
                        node->hasBgStyle = true;
                        node->hasStyle = true;
                    }
                }
                // P0-75：独立悬停背景键（专用 API 同语义：hasHoverBg 解耦，不置 bgMask/hasBgStyle；独立键优先）
                if (item.contains(PropertyNames::kHoverBackgroundColor)) {
                    node->bgColor.setHover(parseColor(item[PropertyNames::kHoverBackgroundColor]));
                    node->hasHoverBg = true;
                }
                // P0-75：独立悬停背景键（专用 API 同语义：hasHoverBg 解耦，不置 bgMask/hasBgStyle；独立键优先）
                if (item.contains(PropertyNames::kHoverBackgroundColor)) {
                    node->bgColor.setHover(parseColor(item[PropertyNames::kHoverBackgroundColor]));
                    node->hasHoverBg = true;
                }
                if (item.contains(PropertyNames::kTextShadow) && item[PropertyNames::kTextShadow].is_string()) {
                    const float sox = item.value(PropertyNames::kItemTextShadowOffsetX, 1.0f);
                    const float soy = item.value(PropertyNames::kItemTextShadowOffsetY, 1.0f);
                    const SColor c = parseColor(item[PropertyNames::kTextShadow]);
                    node->textShadowColor = StateColor(c, c, c, c);
                    node->shadowOffsetX = sox;
                    node->shadowOffsetY = soy;
                    node->shadowEnabled = true;
                    node->hasStyle = true;
                }
                if (item.contains(PropertyNames::kJsonLeadingControl) && item[PropertyNames::kJsonLeadingControl].is_object()) {
                    // 前置控件容器：复用控件 JSON（type + 控件属性），
                    // parent 传 nullptr，由 TreeView::syncRowControls 挂树（create 在挂树后重放）
                    json lcJson = item[PropertyNames::kJsonLeadingControl];
                    if (!lcJson.contains(PropertyNames::kJsonRect)) {
                        // 行控件 rect 由 TreeView 按行高/文字高自适应覆盖，解析期仅需占位
                        lcJson[PropertyNames::kJsonRect] = {
                            {PropertyNames::kJsonX, 0}, {PropertyNames::kJsonY, 0},
                            {PropertyNames::kJsonW, 0}, {PropertyNames::kJsonH, 0}
                        };
                    }
                    auto lc = parseControl(lcJson, nullptr, 0);
                    if (lc) node->leadingControl = lc;
                    else logWarn("treeview item \"" + node->id + "\" leadingControl parse failed, skipped");
                }
                // CR20261121001：行内编辑器声明式字段（直接写 public 字段，树拥有）
                if (item.contains(PropertyNames::kJsonEditorControl) && item[PropertyNames::kJsonEditorControl].is_object()) {
                    auto ec = parseSlotControl(item[PropertyNames::kJsonEditorControl],
                                               "treeview item editorControl");
                    if (ec) node->editorControl = ec;
                }
                if (item.contains(PropertyNames::kJsonEditorWidth) && item[PropertyNames::kJsonEditorWidth].is_number())
                    node->editorWidth = item[PropertyNames::kJsonEditorWidth].get<float>();
                if (item.contains(PropertyNames::kJsonEditorGap) && item[PropertyNames::kJsonEditorGap].is_number())
                    node->editorGap = item[PropertyNames::kJsonEditorGap].get<float>();
                if (item.contains(PropertyNames::kJsonEditorAlign) && item[PropertyNames::kJsonEditorAlign].is_string())
                    node->editorAlign = parseAlignment(item[PropertyNames::kJsonEditorAlign].get<std::string>());
                if (item.contains(PropertyNames::kJsonNodeRowHeight) && item[PropertyNames::kJsonNodeRowHeight].is_number())
                    node->rowHeight = item[PropertyNames::kJsonNodeRowHeight].get<float>();
                if (item.contains(PropertyNames::kJsonUserData) && item[PropertyNames::kJsonUserData].is_string()) {
                    node->userData = static_cast<void*>(new std::string(item[PropertyNames::kJsonUserData].get<string>()));
                    node->userDataOwned = true;
                }
                if (item.contains(PropertyNames::kJsonChildren) && item[PropertyNames::kJsonChildren].is_array()) {
                    parseItems(item[PropertyNames::kJsonChildren], node->children);
                }
                out.push_back(node);
            }
        };
        parseItems(j[PropertyNames::kItems], items);
        tv->setItems(items);
        tv->setOnClearNode([](shared_ptr<TreeView>, void* ud) {
            delete static_cast<std::string*>(ud);
        });
    }

    parseEvents(tv, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = tv;

    registerEmbeddedParts(tv.get(), j, ControlType::TreeView,
        { PropertyNames::kScrollBarProp, PropertyNames::kHScrollBarProp });
    tv->create();
    if (UIContext* ctx = tv->getContext()) ctx->applyEmbeddedConfigs(tv.get());
    return tv;
}

// ==================== ScrollBar ====================

static ScrollBarOrientation parseScrollBarOrientation(const string& s) {
    if (s == PropertyNames::kOrientHorizontal) return ScrollBarOrientation::Horizontal;
    return ScrollBarOrientation::Vertical;
}

shared_ptr<ScrollBar> LayoutParser::parseScrollBar(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    ScrollBarOrientation orientation = ScrollBarOrientation::Vertical;
    if (j.contains(PropertyNames::kOrientation) && j[PropertyNames::kOrientation].is_string()) {
        orientation = parseScrollBarOrientation(j[PropertyNames::kOrientation].get<string>());
    }

    auto scrollBar = make_shared<ScrollBar>(parent, rect, orientation, xScale, yScale);
    adoptContext(scrollBar);   // P0-81：构造即绑定目标实例上下文

    m_theme.applyCommonColors(scrollBar, PropertyNames::kThemeCatScrollBar);
    parseCommonProperties(scrollBar, j);

    if (j.contains(PropertyNames::kValue) && j[PropertyNames::kValue].is_number()) {
        scrollBar->setValue(j[PropertyNames::kValue].get<float>());
    }

    if (j.contains(PropertyNames::kJsonRange) && j[PropertyNames::kJsonRange].is_object()) {
        float minVal = j[PropertyNames::kJsonRange].value(PropertyNames::kJsonMin, 0.0f);
        float maxVal = j[PropertyNames::kJsonRange].value(PropertyNames::kJsonMax, 100.0f);
        scrollBar->setRange(minVal, maxVal);
    }

    if (j.contains(PropertyNames::kPageSize) && j[PropertyNames::kPageSize].is_number()) {
        scrollBar->setPageSize(j[PropertyNames::kPageSize].get<float>());
    }

    if (j.contains(PropertyNames::kStepSize) && j[PropertyNames::kStepSize].is_number()) {
        scrollBar->setStepSize(j[PropertyNames::kStepSize].get<float>());
    }

    if (j.contains(PropertyNames::kThickness) && j[PropertyNames::kThickness].is_number()) {
        float th = j[PropertyNames::kThickness].get<float>();
        scrollBar->setThickness(th);
        // P0-40①：厚度 = rect 短边（垂直→width / 水平→height），与 FLOAT 属性通道语义一致
        SRect r = scrollBar->getRect();
        if (orientation == ScrollBarOrientation::Vertical) r.width = th; else r.height = th;
        scrollBar->setRect(r);
    }

    parseEvents(scrollBar, j);
    parseBindings(scrollBar, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string()) {
        m_controlsById[j[PropertyNames::kId].get<string>()] = scrollBar;
    }

    scrollBar->create();
    return scrollBar;
}

// ==================== Popup ====================

shared_ptr<Popup> LayoutParser::parsePopup(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto popup = make_shared<Popup>(parent, rect, xScale, yScale);
    adoptContext(popup);   // P0-81：构造即绑定目标实例上下文
    m_theme.applyCommonColors(popup, PropertyNames::kThemeCatPopup);
    parseCommonProperties(popup, j);

    // Popup-specific
    if (j.contains(PropertyNames::kCentered) && j[PropertyNames::kCentered].is_boolean())
        popup->setCentered();
    if (j.contains(PropertyNames::kCloseOnEsc) && j[PropertyNames::kCloseOnEsc].is_boolean())
        popup->setCloseOnEsc(j[PropertyNames::kCloseOnEsc].get<bool>());
    if (j.contains(PropertyNames::kCloseOnClickOutside) && j[PropertyNames::kCloseOnClickOutside].is_boolean())
        popup->setCloseOnClickOutside(j[PropertyNames::kCloseOnClickOutside].get<bool>());

    parseEvents(popup, j);
    parseBindings(popup, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = popup;

    parseChildren(popup, j);
    popup->create();
    m_popupLifetime.push_back(popup);
    return popup;
}

// ==================== ContextMenu（P0-45：独立 type:"context-menu"） ====================

shared_ptr<ContextMenu> LayoutParser::parseContextMenu(const json& j, Control* parent) {
    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto cm = make_shared<ContextMenu>(parent, xScale, yScale);
    m_theme.applyCommonColors(cm, PropertyNames::kThemeCatPopup);
    parseCommonProperties(cm, j);
    // CR20261112002/B1：context-menu 位置/初始尺寸持久化（items 非空时 w/h 会被内容覆盖）
    if (j.contains(PropertyNames::kJsonRect) && j[PropertyNames::kJsonRect].is_object()) {
        pushJsonPath(PropertyNames::kJsonRect);
        cm->setRect(parseRect(j[PropertyNames::kJsonRect]));
        popJsonPath();
    }
    cm->setVisible(false);   // 保持隐藏：右键菜单由 show() 弹出（items 由 CR20261109003 解析）

    if (j.contains(PropertyNames::kCloseOnEsc) && j[PropertyNames::kCloseOnEsc].is_boolean())
        cm->setCloseOnEsc(j[PropertyNames::kCloseOnEsc].get<bool>());
    if (j.contains(PropertyNames::kCloseOnClickOutside) && j[PropertyNames::kCloseOnClickOutside].is_boolean())
        cm->setCloseOnClickOutside(j[PropertyNames::kCloseOnClickOutside].get<bool>());

    // CR20261109003：独立 context-menu 的声明式 items（V1：caption/shortcut/separator/onClick）。
    const string cmId = j.value(PropertyNames::kId, string());
    bool warnedNested = false;
    if (j.contains(PropertyNames::kItems) && j[PropertyNames::kItems].is_array()) {
        pushJsonPath(PropertyNames::kItems);
        for (const auto& ij : j[PropertyNames::kItems]) {
            if (!ij.is_object()) continue;
            const string itemType = ij.value(PropertyNames::kJsonType, string());
            if (itemType == PropertyNames::kMenuTypeSeparator) {
                cm->addSeparator();
                continue;
            }
            if (ij.contains(PropertyNames::kItems) && ij[PropertyNames::kItems].is_array() && !warnedNested) {
                logWarn("context-menu nested items unsupported; parent item treated as leaf");
                warnedNested = true;
            }
            const string caption = ij.value(PropertyNames::kCaption, string());
            if (caption.empty()) {
                logWarn("context-menu item missing caption; skipped");
                continue;
            }
            auto item = make_shared<MenuItem>(nullptr, MenuItemType::Normal, xScale, yScale);
            item->setCaption(caption);
            if (ij.contains(PropertyNames::kShortcut) && ij[PropertyNames::kShortcut].is_string())
                item->setShortcut(ij[PropertyNames::kShortcut].get<string>());

            // CR20261121001 联调补充：独立 context-menu 也复用 MenuItem 前置槽
            if (ij.contains(PropertyNames::kJsonLeadingControl) && ij[PropertyNames::kJsonLeadingControl].is_object()) {
                json lcJson = ij[PropertyNames::kJsonLeadingControl];
                if (!lcJson.contains(PropertyNames::kJsonRect)) {
                    lcJson[PropertyNames::kJsonRect] = {
                        {PropertyNames::kJsonX, 0}, {PropertyNames::kJsonY, 0},
                        {PropertyNames::kJsonW, 0}, {PropertyNames::kJsonH, 0}
                    };
                }
                auto lc = parseControl(lcJson, nullptr, 0);
                if (lc) {
                    if (!item->trySetLeadingControl(lc, nullptr))
                        logWarn("context-menu item \"" + caption + "\" leadingControl rejected by validation, skipped");
                } else logWarn("context-menu item \"" + caption + "\" leadingControl parse failed, skipped");
            }
            if (ij.contains(PropertyNames::kJsonLeadingGap) && ij[PropertyNames::kJsonLeadingGap].is_number())
                item->setLeadingGap(ij[PropertyNames::kJsonLeadingGap].get<float>());

            string action;
            bool actionFromEvents = false;
            if (ij.contains(PropertyNames::kJsonEvents) && ij[PropertyNames::kJsonEvents].is_object()) {
                const auto& ev = ij[PropertyNames::kJsonEvents];
                if (ev.contains(PropertyNames::kEventKeyClick) && ev[PropertyNames::kEventKeyClick].is_string()) {
                    const string v = ev[PropertyNames::kEventKeyClick].get<string>();
                    if (!v.empty()) {
                        action = v;
                        actionFromEvents = true;
                    }
                }
            }
            const bool hasLegacyClick = ij.contains(PropertyNames::kJsonOnClick)
                                     && ij[PropertyNames::kJsonOnClick].is_string()
                                     && !ij[PropertyNames::kJsonOnClick].get<string>().empty();
            if (actionFromEvents && hasLegacyClick)
                logWarn("context-menu item \"" + caption + "\" has both events.onClick and onClick; using events.onClick");
            if (!actionFromEvents && hasLegacyClick)
                action = ij[PropertyNames::kJsonOnClick].get<string>();

            if (!action.empty()) {
                auto hit = m_handlers.find(action);
                if (hit == m_handlers.end()) {
                    logMissingHandler(action, cmId);
                } else {
                    auto handler = hit->second;
                    item->setOnClick([handler](shared_ptr<MenuItem> sender) {
                        try {
                            handler(sender);
                        } catch (const std::exception& e) {
                            fprintf(stderr, "ContextMenu handler exception: %s\n", e.what());
                        } catch (...) {
                            fprintf(stderr, "ContextMenu handler exception: unknown\n");
                        }
                    });
                }
            }
            cm->addItem(item);   // 内部包装：先执行 handler（异常已捕获），再关闭菜单
        }
        popJsonPath();
    }

    parseEvents(cm, j);
    parseBindings(cm, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = cm;

    cm->create();
    cm->syncSize();   // CR20261112002/B3：create 后字体真实可用，强制重算并同步外框
    m_popupLifetime.push_back(cm);
    registerContextMenuId(cmId, cm);   // CR20261211005：注册独立菜单 id（延迟绑定用）
    return cm;
}

// ==================== ConfirmPopup ====================

shared_ptr<ConfirmPopup> LayoutParser::parseConfirmPopup(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto cp = make_shared<ConfirmPopup>(parent, rect, xScale, yScale);
    // CR20261211002：adoptContext 会触发 create；放到属性解析后，保证 visible=false 等先生效。
    m_theme.applyCommonColors(cp, PropertyNames::kThemeCatConfirmPopup);
    parseCommonProperties(cp, j);

    if (j.contains(PropertyNames::kCentered) && j[PropertyNames::kCentered].is_boolean())
        cp->setCentered();
    if (j.contains(PropertyNames::kCloseOnEsc) && j[PropertyNames::kCloseOnEsc].is_boolean())
        cp->setCloseOnEsc(j[PropertyNames::kCloseOnEsc].get<bool>());
    if (j.contains(PropertyNames::kCloseOnClickOutside) && j[PropertyNames::kCloseOnClickOutside].is_boolean())
        cp->setCloseOnClickOutside(j[PropertyNames::kCloseOnClickOutside].get<bool>());

    // confirm button
    if (j.contains(PropertyNames::kConfirmButton) && j[PropertyNames::kConfirmButton].is_object()) {
        const json& btn = j[PropertyNames::kConfirmButton];
        if (btn.contains(PropertyNames::kText) && btn[PropertyNames::kText].is_string())
            cp->setConfirmButtonText(btn[PropertyNames::kText].get<string>());
        if (btn.contains(PropertyNames::kJsonRect) && btn[PropertyNames::kJsonRect].is_object())
            cp->setConfirmButtonRect(parseRect(btn[PropertyNames::kJsonRect]));
        if (btn.contains(PropertyNames::kVisible) && btn[PropertyNames::kVisible].is_boolean())
            cp->setConfirmButtonVisible(btn[PropertyNames::kVisible].get<bool>());
    }

    if (j.contains(PropertyNames::kButtonHeight) && j[PropertyNames::kButtonHeight].is_number())
        cp->setButtonHeight(j[PropertyNames::kButtonHeight].get<float>());
    if (j.contains(PropertyNames::kButtonGap) && j[PropertyNames::kButtonGap].is_number())
        cp->setButtonGap(j[PropertyNames::kButtonGap].get<float>());
    if (j.contains(PropertyNames::kPadding) && j[PropertyNames::kPadding].is_number())
        cp->setPadding(j[PropertyNames::kPadding].get<float>());

    // CR20261211002：按钮 text/rect/visible 已解析后再绑定上下文；
    // adoptContext 会触发 create，避免 visible=false 时提前创建 confirm。
    adoptContext(cp);   // P0-81
    parseEvents(cp, j);
    parseBindings(cp, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = cp;

    parseChildren(cp, j);
    registerEmbeddedParts(cp.get(), j, ControlType::ConfirmPopup,
                          { PropertyNames::kConfirmButton });
    cp->create();
    // ConfirmPopup/Dialog 的 create 有幂等守卫；adoptContext 可能已提前 create，
    // 因此注册后显式回放一次（rect/colors/font 等）。
    if (UIContext* ctx = cp->getContext()) ctx->applyEmbeddedConfigs(cp.get());
    m_popupLifetime.push_back(cp);
    return cp;
}

// ==================== Dialog ====================

shared_ptr<Dialog> LayoutParser::parseDialog(const json& j, Control* parent) {
    pushJsonPath(PropertyNames::kJsonRect);
    SRect rect = parseRect(j[PropertyNames::kJsonRect]);
    popJsonPath();

    float xScale = 1.0f, yScale = 1.0f;
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        xScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        yScale = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
    }

    auto dlg = make_shared<Dialog>(parent, rect, xScale, yScale);
    // CR20261211002：adoptContext 会触发 create；放到属性解析后，保证 visible=false 等先生效。
    m_theme.applyCommonColors(dlg, PropertyNames::kThemeCatDialog);
    parseCommonProperties(dlg, j);

    if (j.contains(PropertyNames::kCentered) && j[PropertyNames::kCentered].is_boolean())
        dlg->setCentered();
    if (j.contains(PropertyNames::kCloseOnEsc) && j[PropertyNames::kCloseOnEsc].is_boolean())
        dlg->setCloseOnEsc(j[PropertyNames::kCloseOnEsc].get<bool>());
    if (j.contains(PropertyNames::kCloseOnClickOutside) && j[PropertyNames::kCloseOnClickOutside].is_boolean())
        dlg->setCloseOnClickOutside(j[PropertyNames::kCloseOnClickOutside].get<bool>());

    // CR20261210001：按钮顺序（仅 Dialog）；默认 cancel-confirm 保持旧外观
    if (j.contains(PropertyNames::kButtonOrder) && j[PropertyNames::kButtonOrder].is_string()) {
        dlg->setEnumProperty(PropertyNames::kButtonOrder,
                             j[PropertyNames::kButtonOrder].get<string>().c_str());
    }

    // confirm button
    if (j.contains(PropertyNames::kConfirmButton) && j[PropertyNames::kConfirmButton].is_object()) {
        const json& btn = j[PropertyNames::kConfirmButton];
        if (btn.contains(PropertyNames::kText) && btn[PropertyNames::kText].is_string())
            dlg->setConfirmButtonText(btn[PropertyNames::kText].get<string>());
        if (btn.contains(PropertyNames::kJsonRect) && btn[PropertyNames::kJsonRect].is_object())
            dlg->setConfirmButtonRect(parseRect(btn[PropertyNames::kJsonRect]));
        if (btn.contains(PropertyNames::kVisible) && btn[PropertyNames::kVisible].is_boolean())
            dlg->setConfirmButtonVisible(btn[PropertyNames::kVisible].get<bool>());
    }

    // cancel button
    if (j.contains(PropertyNames::kCancelButton) && j[PropertyNames::kCancelButton].is_object()) {
        const json& btn = j[PropertyNames::kCancelButton];
        if (btn.contains(PropertyNames::kText) && btn[PropertyNames::kText].is_string())
            dlg->setCancelButtonText(btn[PropertyNames::kText].get<string>());
        if (btn.contains(PropertyNames::kJsonRect) && btn[PropertyNames::kJsonRect].is_object())
            dlg->setCancelButtonRect(parseRect(btn[PropertyNames::kJsonRect]));
    }

    if (j.contains(PropertyNames::kButtonHeight) && j[PropertyNames::kButtonHeight].is_number())
        dlg->setButtonHeight(j[PropertyNames::kButtonHeight].get<float>());
    if (j.contains(PropertyNames::kButtonGap) && j[PropertyNames::kButtonGap].is_number())
        dlg->setButtonGap(j[PropertyNames::kButtonGap].get<float>());
    if (j.contains(PropertyNames::kPadding) && j[PropertyNames::kPadding].is_number())
        dlg->setPadding(j[PropertyNames::kPadding].get<float>());

    // CR20261211002：confirm/cancel text/rect/visible 已解析后再绑定上下文。
    adoptContext(dlg);   // P0-81
    parseEvents(dlg, j);
    parseBindings(dlg, j);

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        m_controlsById[j[PropertyNames::kId].get<string>()] = dlg;

    parseChildren(dlg, j);
    registerEmbeddedParts(dlg.get(), j, ControlType::Dialog,
                          { PropertyNames::kConfirmButton, PropertyNames::kCancelButton });
    dlg->create();
    // 同 ConfirmPopup：adoptContext 可能已提前 create，注册后显式回放一次。
    if (UIContext* ctx = dlg->getContext()) ctx->applyEmbeddedConfigs(dlg.get());
    // Dialog 默认隐藏：布局加载时不弹出，由事件驱动 open() 挂树显示；
    // 显式 visible:true 时立即打开（open() 以 getVisible()==false 为前提）
    dlg->setVisible(false);
    if (j.value(PropertyNames::kVisible, false)) {
        dlg->open();
    }
    m_popupLifetime.push_back(dlg);
    return dlg;
}

// ==================== 通用属性解析 ====================

// CR20261116002：box-shadow 对象解析（st<0=normal，0=hover/1=pressed/2=disabled）
static void applyBoxShadowJson(const shared_ptr<ControlImpl>& ctl, const json& sh, int st) {
    if (!ctl || !sh.is_object()) return;
    const char* colorKey = st < 0 ? PropertyNames::kBoxShadowColor :
        (st == 0 ? PropertyNames::kBoxShadowColorHover : st == 1 ? PropertyNames::kBoxShadowColorPressed : PropertyNames::kBoxShadowColorDisabled);
    const char* offXKey = st < 0 ? PropertyNames::kBoxShadowOffsetX :
        (st == 0 ? PropertyNames::kBoxShadowOffsetXHover : st == 1 ? PropertyNames::kBoxShadowOffsetXPressed : PropertyNames::kBoxShadowOffsetXDisabled);
    const char* offYKey = st < 0 ? PropertyNames::kBoxShadowOffsetY :
        (st == 0 ? PropertyNames::kBoxShadowOffsetYHover : st == 1 ? PropertyNames::kBoxShadowOffsetYPressed : PropertyNames::kBoxShadowOffsetYDisabled);
    const char* radiusKey = st < 0 ? PropertyNames::kBoxShadowRadius :
        (st == 0 ? PropertyNames::kBoxShadowRadiusHover : st == 1 ? PropertyNames::kBoxShadowRadiusPressed : PropertyNames::kBoxShadowRadiusDisabled);
    const char* spreadKey = st < 0 ? PropertyNames::kBoxShadowSpread :
        (st == 0 ? PropertyNames::kBoxShadowSpreadHover : st == 1 ? PropertyNames::kBoxShadowSpreadPressed : PropertyNames::kBoxShadowSpreadDisabled);

    if (sh.contains(PropertyNames::kColor) && sh[PropertyNames::kColor].is_string()) {
        SColor c; if (StrictColor::parseString(sh[PropertyNames::kColor].get<string>(), c)) ctl->setColorProperty(colorKey, c);
    }
    if (sh.contains(PropertyNames::kBoxShadowOffsetXKey)) ctl->setFloatProperty(offXKey, sh[PropertyNames::kBoxShadowOffsetXKey].get<float>());
    if (sh.contains(PropertyNames::kBoxShadowOffsetYKey)) ctl->setFloatProperty(offYKey, sh[PropertyNames::kBoxShadowOffsetYKey].get<float>());
    if (sh.contains(PropertyNames::kBoxShadowBlur)) ctl->setFloatProperty(radiusKey, sh[PropertyNames::kBoxShadowBlur].get<float>());
    if (sh.contains(PropertyNames::kBoxShadowSpreadKey)) ctl->setFloatProperty(spreadKey, sh[PropertyNames::kBoxShadowSpreadKey].get<float>());
}

void LayoutParser::parseCommonProperties(shared_ptr<ControlImpl> ctrl, const json& j) {
    if (!ctrl) return;

    // CR20261230002：旧宿主 scrollbar-thickness 已移除；运行期忽略并仅提示一次
    if (j.contains("scrollbar-thickness")) {
        static bool warnedRemovedScrollbarThickness = false;
        if (!warnedRemovedScrollbarThickness) {
            warnedRemovedScrollbarThickness = true;
            logWarn("scrollbar-thickness has been removed; use embedded scroll-bar.thickness (or GetPtr SetFloat(\"thickness\"))");
        }
    }

    if (j.contains(PropertyNames::kId) && j[PropertyNames::kId].is_string())
        ctrl->setJsonId(j[PropertyNames::kId].get<string>());

    // scale
    if (j.contains(PropertyNames::kJsonScale) && j[PropertyNames::kJsonScale].is_object()) {
        float sx = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonX, 1.0f);
        float sy = j[PropertyNames::kJsonScale].value(PropertyNames::kJsonY, 1.0f);
        ctrl->setScaleX(sx);
        ctrl->setScaleY(sy);
    }

    // margin
    if (j.contains(PropertyNames::kJsonMargin)) {
        ctrl->setMargin(parseMargin(j[PropertyNames::kJsonMargin]));
    }

    // visible
    ctrl->setVisible(j.value(PropertyNames::kVisible, true));

    // enabled
    ctrl->setEnable(j.value(PropertyNames::kEnabled, true));

    // borderVisible
    if (j.contains(PropertyNames::kBorderVisible) && j[PropertyNames::kBorderVisible].is_boolean())
        ctrl->setBorderVisible(j[PropertyNames::kBorderVisible].get<bool>());

    // colors
    if (j.contains(PropertyNames::kJsonColors) && j[PropertyNames::kJsonColors].is_object()) {
        pushJsonPath(PropertyNames::kJsonColors);
        const json& colors = j[PropertyNames::kJsonColors];
        // P0-76：逐键写（未给键不写=天然合并；MenuBar pressed 等子类 override 可达）
        if (colors.contains(PropertyNames::kBackground)) {
            applyColorGroupPerKey(ctrl.get(), colors[PropertyNames::kBackground], PropertyNames::kBackground);
        }
        if (colors.contains(PropertyNames::kBorder)) {
            applyColorGroupPerKey(ctrl.get(), colors[PropertyNames::kBorder], PropertyNames::kBorder);
        }
        if (colors.contains(PropertyNames::kText)) {
            applyColorGroupPerKey(ctrl.get(), colors[PropertyNames::kText], PropertyNames::kText);
        }
        if (colors.contains(PropertyNames::kTextShadow)) {
            applyColorGroupPerKey(ctrl.get(), colors[PropertyNames::kTextShadow], PropertyNames::kTextShadow);
        }
        popJsonPath();
    }

    // P0-94：通用拖拽键（所有控件）
    if (j.contains(PropertyNames::kDraggable) && j[PropertyNames::kDraggable].is_boolean())
        ctrl->setBoolProperty(PropertyNames::kDraggable, j[PropertyNames::kDraggable].get<bool>() ? 1 : 0);
    if (j.contains(PropertyNames::kDroppable) && j[PropertyNames::kDroppable].is_boolean())
        ctrl->setBoolProperty(PropertyNames::kDroppable, j[PropertyNames::kDroppable].get<bool>() ? 1 : 0);
    if (j.contains(PropertyNames::kReorderable) && j[PropertyNames::kReorderable].is_boolean())
        ctrl->setBoolProperty(PropertyNames::kReorderable, j[PropertyNames::kReorderable].get<bool>() ? 1 : 0);
    if (j.contains(PropertyNames::kDragVisual) && j[PropertyNames::kDragVisual].is_boolean())
        ctrl->setBoolProperty(PropertyNames::kDragVisual, j[PropertyNames::kDragVisual].get<bool>() ? 1 : 0);
    if (j.contains(PropertyNames::kDragThreshold) && j[PropertyNames::kDragThreshold].is_number())
        ctrl->setFloatProperty(PropertyNames::kDragThreshold, j[PropertyNames::kDragThreshold].get<float>());

    // CR20261129003：控件级显式 Tooltip（属性键；主题规则忽略该键）
    if (j.contains(PropertyNames::kTooltip) && j[PropertyNames::kTooltip].is_string())
        ctrl->setStringProperty(PropertyNames::kTooltip, j[PropertyNames::kTooltip].get<string>().c_str());

    if (j.contains(PropertyNames::kPlaceholder) && j[PropertyNames::kPlaceholder].is_string())
        ctrl->setStringProperty(PropertyNames::kPlaceholder, j[PropertyNames::kPlaceholder].get<string>().c_str());

    // 字体键（font{name,size} / font-size / fontSize）统一解析（显式声明）
    applyFontDecl(ctrl, j);

    applyShadowDecl(ctrl, j);

    // CR20261102002：通用 content-padding（number/string/object）
    if (j.contains(PropertyNames::kContentPadding)) {
        const json& p = j[PropertyNames::kContentPadding];
        if (p.is_number()) ctrl->setFloatProperty(PropertyNames::kContentPadding, p.get<float>());
        else if (p.is_string()) ctrl->setStringProperty(PropertyNames::kContentPadding, p.get<string>().c_str());
        else if (p.is_object()) {
            Margin m; m.left = p.value("left", 0.0f); m.top = p.value("top", 0.0f);
            m.right = p.value("right", 0.0f); m.bottom = p.value("bottom", 0.0f);
            ctrl->setContentPadding(m);
        }
    }
    if (j.contains(PropertyNames::kCornerRadius) && j[PropertyNames::kCornerRadius].is_number())
        ctrl->setFloatProperty(PropertyNames::kCornerRadius, j[PropertyNames::kCornerRadius].get<float>());
    if (j.contains("box-shadow") && j["box-shadow"].is_object()) {
        const json& sh = j["box-shadow"];
        applyBoxShadowJson(ctrl, sh, -1);
        if (sh.contains("hover") && sh["hover"].is_object())       applyBoxShadowJson(ctrl, sh["hover"], 0);
        if (sh.contains("pressed") && sh["pressed"].is_object())   applyBoxShadowJson(ctrl, sh["pressed"], 1);
        if (sh.contains("disabled") && sh["disabled"].is_object()) applyBoxShadowJson(ctrl, sh["disabled"], 2);
    }
    if (j.contains(PropertyNames::kThemeEligible) && j[PropertyNames::kThemeEligible].is_boolean())
        ctrl->setThemeEligible(j[PropertyNames::kThemeEligible].get<bool>());

    // CR20261102001：classes / theme-role（兼容别名）+ 显式覆盖登记
    if (j.contains(PropertyNames::kClasses)) {
        std::vector<std::string> cls;
        const json& c = j[PropertyNames::kClasses];
        if (c.is_string()) { std::string s = c.get<string>(); std::string cur; for (char ch : s) { if (ch==' '||ch==',') { if(!cur.empty()){cls.push_back(cur);cur.clear();} } else cur += ch; } if(!cur.empty()) cls.push_back(cur); }
        else if (c.is_array()) for (auto& e : c) if (e.is_string()) cls.push_back(e.get<string>());
        ctrl->setThemeClasses(cls);
    } else if (j.contains(PropertyNames::kThemeRole) && j[PropertyNames::kThemeRole].is_string()) {
        ctrl->setStringProperty(PropertyNames::kThemeRole, j[PropertyNames::kThemeRole].get<string>().c_str());
    }
    if (m_themeRuntime) m_themeRuntime->captureExplicitFromJson(ctrl.get(), j);
}

// P0-81：解析期上下文绑定（目标实例上下文；已带上下文者不覆盖——如内嵌子控件继承父链）
void LayoutParser::adoptContext(const std::shared_ptr<Control>& ctrl) {
    if (m_viewportTarget == nullptr || ctrl == nullptr) return;
    auto* ci = dynamic_cast<ControlImpl*>(ctrl.get());
    if (ci != nullptr && ci->getContext() == nullptr) {
        ci->setContext(m_viewportTarget);
    }
}

// #12：通用 shadow 对象解析（{enabled, offset:{x,y}, blur}；经属性系统转发内部 Label）
void LayoutParser::applyShadowDecl(std::shared_ptr<ControlImpl> ctl, const json& j) {
    if (!ctl) return;
    // CR20261112001：Label 字形柔光（顶层 text-shadow-blur 或 shadow.blur）
    if (j.contains(PropertyNames::kTextShadowBlur) && j[PropertyNames::kTextShadowBlur].is_number())
        ctl->setFloatProperty(PropertyNames::kTextShadowBlur, j[PropertyNames::kTextShadowBlur].get<float>());
    if (!(j.contains(PropertyNames::kShadow) && j[PropertyNames::kShadow].is_object())) return;
    const json& sh = j[PropertyNames::kShadow];
    if (sh.contains(PropertyNames::kBoxShadowBlur) && sh[PropertyNames::kBoxShadowBlur].is_number())
        ctl->setFloatProperty(PropertyNames::kTextShadowBlur, sh[PropertyNames::kBoxShadowBlur].get<float>());
    if (sh.contains(PropertyNames::kEnabled) && sh[PropertyNames::kEnabled].is_boolean())
        ctl->setBoolProperty(PropertyNames::kShadow, sh[PropertyNames::kEnabled].get<bool>() ? 1 : 0);
    if (sh.contains(PropertyNames::kJsonOffset) && sh[PropertyNames::kJsonOffset].is_object()) {
        const json& off = sh[PropertyNames::kJsonOffset];
        if (off.contains(PropertyNames::kJsonX) && off[PropertyNames::kJsonX].is_number())
            ctl->setFloatProperty(PropertyNames::kShadowOffsetX, off[PropertyNames::kJsonX].get<float>());
        if (off.contains(PropertyNames::kJsonY) && off[PropertyNames::kJsonY].is_number())
            ctl->setFloatProperty(PropertyNames::kShadowOffsetY, off[PropertyNames::kJsonY].get<float>());
    }
}

// 应用字体到支持的控件（继承/显式共用；仅设置，不写 context）
static void ApplyFontToControl(Control* ctl, FontName name, float size, bool applyName) {
    if (!ctl) return;
    if (size > 0.0f) {
        if (auto* l = dynamic_cast<Label*>(ctl)) l->setFontSize((int)size);
        else if (auto* e = dynamic_cast<EditBox*>(ctl)) e->setFontSize((int)size);
        else if (auto* p = dynamic_cast<ProgressBar*>(ctl)) p->setFontSize((int)size);
        else if (auto* tr = dynamic_cast<TreeView*>(ctl)) tr->setFontSize((int)size);
        else if (auto* tc = dynamic_cast<TabControl*>(ctl)) tc->setFontSize(size);
        else if (auto* sb = dynamic_cast<StatusBar*>(ctl)) sb->setFontSize(size);
        else if (auto* mb = dynamic_cast<MenuBar*>(ctl)) mb->setFontSize(size);
        else if (auto* lv = dynamic_cast<ListView*>(ctl)) lv->setFontSize((int)size);
        else if (auto* sl = dynamic_cast<Slider*>(ctl)) sl->setLabelFontSize((int)size);
        else if (auto* cp = dynamic_cast<ColorPicker*>(ctl)) cp->setClosedFontSize((int)size);
        else if (auto* b = dynamic_cast<Button*>(ctl)) b->setCaptionSize(size);          // P032
        else if (auto* cb = dynamic_cast<CheckBox*>(ctl)) cb->setCaptionSize(size);      // P032
        else if (auto* wf = dynamic_cast<WinFrame*>(ctl)) wf->setIntProperty(PropertyNames::kFontSize, (int)size);   // P032
    }
    // 字体名仅当父显式声明 font.name 时覆盖（未声明时沿用控件自身默认字体名）
    if (!applyName) return;
    if (auto* l = dynamic_cast<Label*>(ctl)) l->setFont(name);
    else if (auto* e = dynamic_cast<EditBox*>(ctl)) e->setFont(name);
    else if (auto* p = dynamic_cast<ProgressBar*>(ctl)) p->setFont(name);
    else if (auto* tr = dynamic_cast<TreeView*>(ctl)) tr->setFont(name);
    else if (auto* lv = dynamic_cast<ListView*>(ctl)) lv->setFont(name);
    else if (auto* sl = dynamic_cast<Slider*>(ctl)) sl->setLabelFont(name);
    else if (auto* cp = dynamic_cast<ColorPicker*>(ctl)) cp->setClosedFont(name);
    else if (auto* b = dynamic_cast<Button*>(ctl)) b->setFont(name);                 // P032
    else if (auto* cb = dynamic_cast<CheckBox*>(ctl)) cb->setFont(name);             // P032
    else if (auto* wf = dynamic_cast<WinFrame*>(ctl)) wf->setEnumProperty(PropertyNames::kFont, FontNameToString(name));   // P032
}

void LayoutParser::applyFontDecl(shared_ptr<ControlImpl> ctl, const json& j) {
    if (!ctl) return;
    bool hasName = false, hasSize = false;
    FontName name = ctl->getFontContextName();
    float size = 0.0f;

    if (j.contains(PropertyNames::kFont) && j[PropertyNames::kFont].is_object()) {
        const json& font = j[PropertyNames::kFont];
        if (font.contains(PropertyNames::kJsonName) && font[PropertyNames::kJsonName].is_string()) {
            name = FontNameFromString(font[PropertyNames::kJsonName].get<string>().c_str());
            hasName = true;
        }
        if (font.contains(PropertyNames::kJsonSize) && font[PropertyNames::kJsonSize].is_number()) {
            size = (float)font[PropertyNames::kJsonSize].get<int>();
            hasSize = true;
        }
    }
    if (j.contains(PropertyNames::kFontSize) && j[PropertyNames::kFontSize].is_number()) {
        size = (float)j[PropertyNames::kFontSize].get<float>();
        hasSize = true;
    }
    if (!hasName && !hasSize) return;
    ctl->setFontContext(name, size, true, hasName);
    ApplyFontToControl(ctl.get(), hasName ? name : ctl->getFontContextName(),
                       hasSize ? size : 0.0f, hasName);
}

void LayoutParser::resolveFontInheritance(Control* root) {
    if (!root) return;
    auto impl = dynamic_cast<ControlImpl*>(root);
    if (!impl) return;
    // 本控件 effective（显式 or 继承）；子无显式时沿用
    vector<shared_ptr<Control>>& kids = impl->getChildren();
    for (auto& child : kids) {
        auto cimpl = dynamic_cast<ControlImpl*>(child.get());
        if (!cimpl) continue;
        if (!cimpl->hasExplicitFont()) {
            // 从父继承最近显式字体（父若无显式、本身也是继承值）；仅父显式声明
            // font.name 时才覆盖子默认字体名，避免 fontSize-only 父把默认字体名强加给子
            ApplyFontToControl(child.get(),
                impl->getFontContextName(), impl->getFontContextSize(),
                impl->hasExplicitFontName());
            cimpl->setFontContext(impl->getFontContextName(), impl->getFontContextSize(),
                                  false, impl->hasExplicitFontName());
        }
        resolveFontInheritance(child.get());
    }
}

void LayoutParser::logMissingHandler(const std::string& name, const std::string& ctrlId) {
    if (name.empty()) return;
    if (!m_missingHandlerLogged.insert(name).second) return;   // 同次 LoadLayout 去重
    logWarn("handler not registered: " + name +
            (ctrlId.empty() ? std::string() : " (control: " + ctrlId + ")"));
}

void LayoutParser::parseEvents(shared_ptr<ControlImpl> ctrl, const json& j) {
    if (!j.contains(PropertyNames::kJsonEvents) || j[PropertyNames::kJsonEvents].is_null() || !j[PropertyNames::kJsonEvents].is_object()) return;

    pushJsonPath(PropertyNames::kJsonEvents);
    const json& events = j[PropertyNames::kJsonEvents];
    const string ctrlId = j.value(PropertyNames::kId, string());   // P0-89：诊断携带控件 id

    // Button: onClick
    if (auto btn = dynamic_pointer_cast<Button>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyClick) && events[PropertyNames::kEventKeyClick].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyClick].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                btn->setOnClick([handler](shared_ptr<Button> sender) {
                    handler(sender);
                });
            }
        }
    }

    // Label: onClick (supports hyperlink mode)
    if (auto label = dynamic_pointer_cast<Label>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyClick) && events[PropertyNames::kEventKeyClick].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyClick].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                label->setOnClick([handler](shared_ptr<Label> sender) {
                    handler(sender);
                });
            }
        }
        if (events.contains(PropertyNames::kEventKeyPropertyChanged) && events[PropertyNames::kEventKeyPropertyChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyPropertyChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                label->setOnPropertyChanged([handler](shared_ptr<Label> sender) {
                    handler(sender);
                });
            }
        }
    }

    // EditBox & TextArea: onTextChanged, onEnter
    if (auto editBox = dynamic_pointer_cast<EditBox>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyTextChanged) && events[PropertyNames::kEventKeyTextChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyTextChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                editBox->setOnTextChanged([handler](shared_ptr<Control> sender, string) {
                    handler(sender);
                });
            }
        }

        if (events.contains(PropertyNames::kEventKeyEnter) && events[PropertyNames::kEventKeyEnter].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyEnter].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                editBox->setOnEnter([handler](shared_ptr<Control> sender) {
                    handler(sender);
                });
            }
        }
    }

    // ComboBox: onSelectionChanged
    if (auto combo = dynamic_pointer_cast<ComboBox>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeySelectionChanged) && events[PropertyNames::kEventKeySelectionChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeySelectionChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                combo->setOnSelectionChanged([handler](shared_ptr<ComboBox> sender, int, const string&) {
                    handler(sender);
                });
            }
        }
    }

    // CheckBox: onCheckChanged
    if (auto cb = dynamic_pointer_cast<CheckBox>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyCheckChanged) && events[PropertyNames::kEventKeyCheckChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyCheckChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                cb->setOnCheckChanged([handler](shared_ptr<CheckBox> sender, CheckState, CheckState) {
                    handler(sender);
                });
            }
        }
    }

    // ListView: onSelectionChanged, onColumnSort（文档示例对齐）
    if (auto lv = dynamic_pointer_cast<ListView>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeySelectionChanged) && events[PropertyNames::kEventKeySelectionChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeySelectionChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);
            if (it != m_handlers.end()) {
                auto handler = it->second;
                lv->setOnSelectionChanged([handler](shared_ptr<ListView> sender) {
                    handler(sender);
                });
            }
        }
        if (events.contains(PropertyNames::kEventKeyColumnSort) && events[PropertyNames::kEventKeyColumnSort].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyColumnSort].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);
            if (it != m_handlers.end()) {
                auto handler = it->second;
                lv->setOnColumnSort([handler](shared_ptr<ListView> sender, int, bool) {
                    handler(sender);
                });
            }
        }
        // P0-111：就地编辑事件
        const std::pair<const char*, void (ListView::*)(ListView::OnCellEditHandler)> cellEvents[] = {
            { PropertyNames::kEventKeyCellEditBegin,  &ListView::setOnCellEditBegin },
            { PropertyNames::kEventKeyCellEdited,     &ListView::setOnCellEdited },
            { PropertyNames::kEventKeyCellEditCancel, &ListView::setOnCellEditCancel },
        };
        for (const auto& ev : cellEvents) {
            if (events.contains(ev.first) && events[ev.first].is_string()) {
                string handlerName = events[ev.first].get<string>();
                auto it = m_handlers.find(handlerName);
                if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);
                if (it != m_handlers.end()) {
                    auto handler = it->second;
                    (lv.get()->*(ev.second))([handler](shared_ptr<ListView> sender, int, int,
                                                       const std::string&, const std::string&, bool) {
                        handler(sender);
                    });
                }
            }
        }
    }

    // TabControl: onTabChange（文档示例对齐）
    if (auto tc = dynamic_pointer_cast<TabControl>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyTabChange) && events[PropertyNames::kEventKeyTabChange].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyTabChange].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);
            if (it != m_handlers.end()) {
                auto handler = it->second;
                tc->setOnTabChange([handler](shared_ptr<TabControl> sender, int) {
                    handler(sender);
                });
            }
        }
    }

    // TreeView: onSelect
    if (auto tv = dynamic_pointer_cast<TreeView>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeySelect) && events[PropertyNames::kEventKeySelect].is_string()) {
            string handlerName = events[PropertyNames::kEventKeySelect].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                tv->setOnSelect([handler](shared_ptr<TreeView> sender, const string&) {
                    handler(sender);
                });
            }
        }
        // P0-112：节点标签编辑事件
        const std::pair<const char*, void (TreeView::*)(TreeView::OnNodeEditHandler)> nodeEvents[] = {
            { PropertyNames::kEventKeyNodeEditBegin,  &TreeView::setOnNodeEditBegin },
            { PropertyNames::kEventKeyNodeEdited,     &TreeView::setOnNodeEdited },
            { PropertyNames::kEventKeyNodeEditCancel, &TreeView::setOnNodeEditCancel },
        };
        for (const auto& ev : nodeEvents) {
            if (events.contains(ev.first) && events[ev.first].is_string()) {
                string handlerName = events[ev.first].get<string>();
                auto it = m_handlers.find(handlerName);
                if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);
                if (it != m_handlers.end()) {
                    auto handler = it->second;
                    (tv.get()->*(ev.second))([handler](shared_ptr<TreeView> sender, const std::string&,
                                                       const std::string&, const std::string&, bool) {
                        handler(sender);
                    });
                }
            }
        }
    }

    // LuotiAni: onAnimationEnded（CR20261209001）
    if (auto ani = dynamic_pointer_cast<LuotiAni>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyAnimationEnded) &&
            events[PropertyNames::kEventKeyAnimationEnded].is_string()) {
            string handlerName =
                events[PropertyNames::kEventKeyAnimationEnded].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);
            if (it != m_handlers.end()) {
                auto handler = it->second;
                ani->setOnAnimationEnded(
                    [handler](shared_ptr<LuotiAni> sender, int) {
                        handler(sender);
                    });
            }
        }
    }

    // ProgressBar: onValueChanged
    if (auto pb = dynamic_pointer_cast<ProgressBar>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyValueChanged) && events[PropertyNames::kEventKeyValueChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyValueChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                pb->setOnValueChanged([handler](shared_ptr<ProgressBar> sender, float, float) {
                    handler(sender);
                });
            }
        }
    }

    // ScrollBar: onPositionChanged
    if (auto sb = dynamic_pointer_cast<ScrollBar>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyPositionChanged) && events[PropertyNames::kEventKeyPositionChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyPositionChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                sb->setOnPositionChanged([handler](shared_ptr<ScrollBar> sender, float, float, float, float) {
                    handler(sender);
                });
            }
        }
    }

    // Slider: onValueChanged
    if (auto sl = dynamic_pointer_cast<Slider>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyValueChanged) && events[PropertyNames::kEventKeyValueChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyValueChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                sl->setOnValueChanged([handler](shared_ptr<Slider> sender, float) {
                    handler(sender);
                });
            }
        }
    }

    // ColorPicker: onColorChanged
    if (auto cp = dynamic_pointer_cast<ColorPicker>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyColorChanged) && events[PropertyNames::kEventKeyColorChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyColorChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                cp->setOnColorChanged([handler](shared_ptr<ColorPicker> sender, const SColor&) {
                    handler(sender);
                });
            }
        }
    }

    // ColorPicker: onExpressionChanged（P0-110）
    if (auto cp = dynamic_pointer_cast<ColorPicker>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyExpressionChanged) && events[PropertyNames::kEventKeyExpressionChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyExpressionChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);
            if (it != m_handlers.end()) {
                auto handler = it->second;
                cp->setOnExpressionChanged([handler](shared_ptr<ColorPicker> sender, const string&) {
                    handler(sender);
                });
            }
        }
    }

    // Dialog/ConfirmPopup/Popup: onConfirm, onCancel, onClose
    if (auto dlg = dynamic_pointer_cast<Dialog>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyConfirm) && events[PropertyNames::kEventKeyConfirm].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyConfirm].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                dlg->setOnConfirm([handler](shared_ptr<ConfirmPopup> sender) {
                    handler(sender);
                });
            }
        }
        if (events.contains(PropertyNames::kEventKeyCancel) && events[PropertyNames::kEventKeyCancel].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyCancel].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                dlg->setOnCancel([handler](shared_ptr<Dialog> sender) {
                    handler(sender);
                });
            }
        }
        if (events.contains(PropertyNames::kEventKeyClose) && events[PropertyNames::kEventKeyClose].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyClose].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                dlg->setOnClose([handler](shared_ptr<Popup> sender, DialogResult) {
                    handler(sender);
                });
            }
        }
    } else if (auto cp = dynamic_pointer_cast<ConfirmPopup>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyConfirm) && events[PropertyNames::kEventKeyConfirm].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyConfirm].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                cp->setOnConfirm([handler](shared_ptr<ConfirmPopup> sender) {
                    handler(sender);
                });
            }
        }
    } else if (auto pop = dynamic_pointer_cast<Popup>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyClose) && events[PropertyNames::kEventKeyClose].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyClose].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                pop->setOnClose([handler](shared_ptr<Popup> sender, DialogResult) {
                    handler(sender);
                });
            }
        }
    }

    // MenuItem: onClick
    if (auto mi = dynamic_pointer_cast<MenuItem>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyClick) && events[PropertyNames::kEventKeyClick].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyClick].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                mi->setOnClick([handler](shared_ptr<MenuItem> sender) {
                    handler(sender);
                });
            }
        }
    }

    // NumericUpDown: onValueChanged
    if (auto nud = dynamic_pointer_cast<NumericUpDown>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeyValueChanged) && events[PropertyNames::kEventKeyValueChanged].is_string()) {
            string handlerName = events[PropertyNames::kEventKeyValueChanged].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                nud->setOnValueChanged([handler](shared_ptr<NumericUpDown> sender, double) {
                    handler(sender);
                });
            }
        }
    }

    // Splitter: onSplitterMoved
    if (auto sp = dynamic_pointer_cast<Splitter>(ctrl)) {
        if (events.contains(PropertyNames::kEventKeySplitterMoved) && events[PropertyNames::kEventKeySplitterMoved].is_string()) {
            string handlerName = events[PropertyNames::kEventKeySplitterMoved].get<string>();
            auto it = m_handlers.find(handlerName);
            if (it == m_handlers.end()) logMissingHandler(handlerName, ctrlId);   // P0-89
            if (it != m_handlers.end()) {
                auto handler = it->second;
                sp->setOnSplitterMoved([handler](shared_ptr<Splitter> sender, float) {
                    handler(sender);
                });
            }
        }
    }

    popJsonPath();
}

static void applyBinding(shared_ptr<ControlImpl> ctrl, const string& prop, const DataValue& val) {
    if (prop == PropertyNames::kVisible) { ctrl->setVisible(val.asBool()); return; }
    if (prop == PropertyNames::kEnabled) { ctrl->setEnable(val.asBool()); return; }

    if (prop == PropertyNames::kCaption) {
        if (auto label = dynamic_pointer_cast<Label>(ctrl)) { label->setCaption(val.asString()); return; }
        if (auto btn = dynamic_pointer_cast<Button>(ctrl)) { btn->setCaption(val.asString()); return; }
    }
    if (prop == PropertyNames::kText) {
        if (auto eb = dynamic_pointer_cast<EditBox>(ctrl)) { eb->setText(val.asString()); return; }
        if (auto ta = dynamic_pointer_cast<TextArea>(ctrl)) { ta->setText(val.asString()); return; }
    }
    if (prop == PropertyNames::kPlaceholder) {
        if (auto eb = dynamic_pointer_cast<EditBox>(ctrl)) { eb->setPlaceholder(val.asString()); return; }
    }
    if (prop == PropertyNames::kValue) {
        if (auto pb = dynamic_pointer_cast<ProgressBar>(ctrl)) { pb->setValue((float)val.asDouble()); return; }
        if (auto sb = dynamic_pointer_cast<ScrollBar>(ctrl)) { sb->setValue((float)val.asDouble()); return; }
    }
    if (prop == PropertyNames::kCheckState) {
        if (auto cb = dynamic_pointer_cast<CheckBox>(ctrl)) {
            CheckState s = CheckState::Unchecked;
            string vs = val.asString();
            if (vs == PropertyNames::kCheckChecked) s = CheckState::Checked;
            else if (vs == PropertyNames::kCheckIndeterminate) s = CheckState::Indeterminate;
            cb->setCheckState(s);
            return;
        }
    }
}

static void bindProperty(DataContext* dataContext, shared_ptr<ControlImpl> ctrl, const string& prop, const string& source, const string& mode) {
    if (!dataContext) return;
    weak_ptr<ControlImpl> weakCtrl = ctrl;
    if (mode == PropertyNames::kBindModeOneWay || mode == PropertyNames::kBindModeTwoWay) {
        dataContext->watch(source, [weakCtrl, prop](const DataValue& val) {
            auto locked = dynamic_pointer_cast<ControlImpl>(weakCtrl.lock());
            if (locked) applyBinding(locked, prop, val);
        });
    }
    if (mode == PropertyNames::kBindModeTwoWay) {
        if (prop == PropertyNames::kText) {
            if (auto eb = dynamic_pointer_cast<EditBox>(ctrl)) {
                auto s = source;
                eb->setOnTextChanged([s, dataContext](shared_ptr<Control>, string text) {
                    dataContext->set(s, text);
                });
            }
        }
    if (prop == PropertyNames::kCheckState) {
            if (auto cb = dynamic_pointer_cast<CheckBox>(ctrl)) {
                auto s = source;
                cb->setOnCheckChanged([s, dataContext](shared_ptr<CheckBox>, CheckState, CheckState newState) {
                    string vs = PropertyNames::kCheckUnchecked;
                    if (newState == CheckState::Checked) vs = PropertyNames::kCheckChecked;
                    else if (newState == CheckState::Indeterminate) vs = PropertyNames::kCheckIndeterminate;
                    dataContext->set(s, vs);
                });
            }
        }
        if (prop == PropertyNames::kValue) {
            if (auto sb = dynamic_pointer_cast<ScrollBar>(ctrl)) {
                auto s = source;
                sb->setOnPositionChanged([s, dataContext](shared_ptr<ScrollBar>, float, float newValue, float, float) {
                    dataContext->set(s, (double)newValue);
                });
            }
        }
    }

    // (bindProperty end)
}

void LayoutParser::parseBindings(shared_ptr<ControlImpl> ctrl, const json& j) {
    if (!j.contains(PropertyNames::kJsonBind) || !j[PropertyNames::kJsonBind].is_object()) return;
    pushJsonPath(PropertyNames::kJsonBind);
    const json& bind = j[PropertyNames::kJsonBind];
    for (auto it = bind.begin(); it != bind.end(); ++it) {
        string prop = it.key();
        string source;
        string mode = PropertyNames::kBindModeOneWay;
        if (it.value().is_string()) {
            source = it.value().get<string>();
        } else if (it.value().is_object()) {
            source = it.value().value(PropertyNames::kJsonSource, "");
            mode = it.value().value(PropertyNames::kMode, PropertyNames::kBindModeOneWay);
        } else {
            continue;
        }
        bindProperty(m_dataContext, ctrl, prop, source, mode);
    }
    popJsonPath();
}

// ==================== CR20261211005：context-menu-id 延迟绑定 ====================

void LayoutParser::warnContextMenuOnce(const string& key, const string& message) {
    if (m_contextMenuWarned.insert(key).second) logWarn(message);
}

void LayoutParser::registerContextMenuId(const string& id, const shared_ptr<ContextMenu>& menu) {
    if (id.empty()) return;
    if (m_contextMenuById.find(id) != m_contextMenuById.end()) {
        m_duplicateContextMenuIds.insert(id);
        warnContextMenuOnce("duplicate:" + id,
            "duplicate context-menu id \"" + id + "\"; targets referencing it will not be bound");
        return;
    }
    m_contextMenuById[id] = menu;
}

void LayoutParser::erasePendingContextMenuForTarget(Control* target) {
    if (!target) return;
    m_pendingContextMenuBindings.erase(
        std::remove_if(m_pendingContextMenuBindings.begin(), m_pendingContextMenuBindings.end(),
            [target](const PendingContextMenuBinding& p) {
                return p.target.lock().get() == target;
            }),
        m_pendingContextMenuBindings.end());
}

void LayoutParser::collectLocalContextMenuIds(const json& node, unordered_set<string>& out) const {
    if (node.is_object()) {
        auto tit = node.find(PropertyNames::kJsonType);
        auto iit = node.find(PropertyNames::kId);
        // P0-2：仅收集 type:"context-menu" 控制节点 id，不收集 items/rows/菜单条目的数据 id
        if (tit != node.end() && tit->is_string() &&
            tit->get<string>() == PropertyNames::kControlTypeContextMenu &&
            iit != node.end() && iit->is_string() && !iit->get<string>().empty()) {
            out.insert(iit->get<string>());
        }
        for (auto it = node.begin(); it != node.end(); ++it)
            collectLocalContextMenuIds(it.value(), out);
    } else if (node.is_array()) {
        for (const auto& item : node)
            collectLocalContextMenuIds(item, out);
    }
}

void LayoutParser::applyPendingContextMenuBindings() {
    unordered_set<string> warned;
    auto warnOnce = [&](const string& key, const string& msg) {
        if (warned.insert(key).second) logWarn(msg);
    };
    for (auto& pending : m_pendingContextMenuBindings) {
        auto target = pending.target.lock();
        if (!target) continue;
        const string who = pending.targetId.empty() ? string("<no-id>") : pending.targetId;
        auto fail = [&](const string& reason) {
            // 显式模式失败/跳过：保持/恢复为无强/弱绑定，绝不回退旧对象/内层绑定
            target->clearContextMenuBinding();
            warnOnce(reason + ":" + pending.menuId,
                     "context-menu-id \"" + pending.menuId + "\" on control \"" + who +
                     "\": " + reason + "; ignored");
        };
        auto menuIt = m_contextMenuById.find(pending.menuId);
        if (menuIt == m_contextMenuById.end()) {
            if (m_controlsById.count(pending.menuId))
                fail("does not reference a context-menu control");
            else
                fail("not found");
            continue;
        }
        if (m_duplicateContextMenuIds.count(pending.menuId)) {
            fail("ambiguous duplicate context-menu id");
            continue;
        }
        auto menu = menuIt->second.lock();
        if (!menu || !menu->isBindingValid()) {
            fail("context-menu unavailable or detached");
            continue;
        }
        if (target.get() == menu.get()) {
            fail("self reference");
            continue;
        }
        weak_ptr<ContextMenu> ref(menu);
        target->setContextMenuRef(ref);
    }
    m_pendingContextMenuBindings.clear();
    m_contextMenuById.clear();
    m_duplicateContextMenuIds.clear();
}

void LayoutParser::parseChildren(shared_ptr<Control> container, const json& j) {
    if (!j.contains(PropertyNames::kJsonChildren) || !j[PropertyNames::kJsonChildren].is_array()) return;

    pushJsonPath(PropertyNames::kJsonChildren);
    const json& children = j[PropertyNames::kJsonChildren];
    for (size_t i = 0; i < children.size(); ++i) {
        auto child = parseControl(children[i], container.get(), (int)i);
        if (child) {
            auto containerImpl = dynamic_pointer_cast<ControlImpl>(container);
            if (containerImpl) {
                containerImpl->addControl(child);
            }
        }
    }
    popJsonPath();
}

// ==================== 基础类型解析 ====================

SRect LayoutParser::parseRect(const json& j) {
    SRect rect;
    vector<string> missing;

    if (!j.is_object()) {
        pushJsonPath(PropertyNames::kJsonRect);
        logError("'rect' must be an object with {x, y, w, h}");
        popJsonPath();
        return rect;
    }

    auto parseField = [&](const string& key, float& pixel, bool& isPct, float& pct, float defaultVal) {
        if (!j.contains(key)) {
            pixel = defaultVal;
            return;
        }
        const json& v = j[key];
        if (v.is_string()) {
            string s = v.get<string>();
            if (s.size() > 1 && s.back() == '%') {
                // CR20270101001：非法/非有限百分比不再抛未捕获异常，诊断后默认 0
                try {
                    const float val = std::stof(s.substr(0, s.size() - 1));
                    if (std::isfinite(val)) {
                        isPct = true;
                        pct = val;
                        return;
                    }
                } catch (const std::exception&) {
                }
                logWarn("invalid rect percentage \"" + s + "\", defaulting to 0");
                return;
            }
        }
        if (v.is_number()) {
            pixel = v.get<float>();
        }
    };

    parseField(PropertyNames::kJsonX, rect.left,   rect.leftIsPct,   rect.leftPct,   0.0f);
    parseField(PropertyNames::kJsonY, rect.top,    rect.topIsPct,    rect.topPct,    0.0f);
    parseField(PropertyNames::kJsonW, rect.width,  rect.widthIsPct,  rect.widthPct,  0.0f);
    parseField(PropertyNames::kJsonH, rect.height, rect.heightIsPct, rect.heightPct, 0.0f);

    if (!j.contains(PropertyNames::kJsonX)) missing.push_back(PropertyNames::kJsonX);
    if (!j.contains(PropertyNames::kJsonY)) missing.push_back(PropertyNames::kJsonY);
    if (!j.contains(PropertyNames::kJsonW)) missing.push_back(PropertyNames::kJsonW);
    if (!j.contains(PropertyNames::kJsonH)) missing.push_back(PropertyNames::kJsonH);

    if (!missing.empty()) {
        string fields;
        for (size_t i = 0; i < missing.size(); ++i) {
            if (i > 0) fields += ", ";
            fields += missing[i];
        }
        logWarn("rect missing field(s): " + fields + ", defaulting to 0");
    }

    return rect;
}

Margin LayoutParser::parseMargin(const json& j) {
    Margin margin;

    if (!j.is_object()) {
        pushJsonPath(PropertyNames::kJsonMargin);
        logWarn("'margin' must be an object, using defaults");
        popJsonPath();
        return margin;
    }

    margin.left   = j.value(PropertyNames::kJsonLeft,   0.0f);
    margin.top    = j.value(PropertyNames::kJsonTop,    0.0f);
    margin.right  = j.value(PropertyNames::kJsonRight,  0.0f);
    margin.bottom = j.value(PropertyNames::kJsonBottom, 0.0f);

    return margin;
}

SColor LayoutParser::parseColor(const json& j) {
    // CR20261230001：统一严格颜色解析（#RGB/#RRGGBB/#RRGGBBAA/{r,g,b,a}；拒绝 #RGBA/非法分量）
    SColor out;
    if (StrictColor::parseJson(j, out)) return out;
    if (j.is_string())
        logWarn("invalid color format \"" + j.get<string>() + "\", using default white");
    else
        logWarn("invalid color value, using default white");
    return SColor(255, 255, 255, 255);
}

StateColor LayoutParser::parseStateColor(const json& j, StateColor::Type type) {
    StateColor stateColor(type);

    if (j.is_null()) return stateColor;

    if (j.is_string()) {   // P0-74④：字符串 = normal
        stateColor.setNormal(parseColor(j));
        return stateColor;
    }

    if (j.contains(PropertyNames::kStateKeyNormal)) {
        pushJsonPath(PropertyNames::kStateKeyNormal);
        stateColor.setNormal(parseColor(j[PropertyNames::kStateKeyNormal]));
        popJsonPath();
    }
    if (j.contains(PropertyNames::kStateKeyHover)) {
        pushJsonPath(PropertyNames::kStateKeyHover);
        stateColor.setHover(parseColor(j[PropertyNames::kStateKeyHover]));
        popJsonPath();
    }
    if (j.contains(PropertyNames::kStateKeyPressed)) {
        pushJsonPath(PropertyNames::kStateKeyPressed);
        stateColor.setPressed(parseColor(j[PropertyNames::kStateKeyPressed]));
        popJsonPath();
    }
    if (j.contains(PropertyNames::kStateKeyDisabled)) {
        pushJsonPath(PropertyNames::kStateKeyDisabled);
        stateColor.setDisabled(parseColor(j[PropertyNames::kStateKeyDisabled]));
        popJsonPath();
    }

    return stateColor;
}

// P0-74④：单色取值——字符串 / {r,g,b,a} / {normal: 色}（兼容状态色对象取 normal）
SColor LayoutParser::parseSingleColor(const json& j) {
    if (j.is_object() && j.contains(PropertyNames::kStateKeyNormal)) {
        return parseColor(j[PropertyNames::kStateKeyNormal]);
    }
    return parseColor(j);
}

// P0-76：按组逐键写回（子类 setColorProperty override 可达；未给键不写=合并；字符串=normal）
void LayoutParser::applyColorGroupPerKey(ControlImpl* ctrl, const json& v, const char* groupKey) {
    if (!ctrl || !groupKey) return;
    const char* kN = PropertyNames::kBackground;
    const char* kH = PropertyNames::kStateHover;
    const char* kP = PropertyNames::kStatePressed;
    const char* kD = PropertyNames::kStateDisabled;
    if (strcmp(groupKey, PropertyNames::kBorder) == 0) {
        kN = PropertyNames::kBorder;        kH = PropertyNames::kBorderHover;
        kP = PropertyNames::kBorderPressed; kD = PropertyNames::kBorderDisabled;
    } else if (strcmp(groupKey, PropertyNames::kText) == 0) {
        kN = PropertyNames::kText;        kH = PropertyNames::kTextHover;
        kP = PropertyNames::kTextPressed; kD = PropertyNames::kTextDisabled;
    } else if (strcmp(groupKey, PropertyNames::kTextShadow) == 0) {
        kN = PropertyNames::kTextShadow;        kH = PropertyNames::kTextShadowHover;
        kP = PropertyNames::kTextShadowPressed; kD = PropertyNames::kTextShadowDisabled;
    } else if (strcmp(groupKey, PropertyNames::kTitleText) == 0) {
        // CR20261203003：旧 title-text normal 走 kTitleText（同步 m_titleTextColor），
        // 其余状态转发 title-label 的 text 状态
        kN = PropertyNames::kTitleText;         kH = PropertyNames::kTextHover;
        kP = PropertyNames::kTextPressed;       kD = PropertyNames::kTextDisabled;
    }
    if (v.is_string()) {   // 字符串 = normal（修复字符串色静默缺省）
        ctrl->setColorProperty(kN, parseColor(v));
        return;
    }
    if (!v.is_object()) return;
    if (v.contains(PropertyNames::kStateKeyNormal))   ctrl->setColorProperty(kN, parseColor(v[PropertyNames::kStateKeyNormal]));
    if (v.contains(PropertyNames::kStateKeyHover))    ctrl->setColorProperty(kH, parseColor(v[PropertyNames::kStateKeyHover]));
    if (v.contains(PropertyNames::kStateKeyPressed))  ctrl->setColorProperty(kP, parseColor(v[PropertyNames::kStateKeyPressed]));
    if (v.contains(PropertyNames::kStateKeyDisabled)) ctrl->setColorProperty(kD, parseColor(v[PropertyNames::kStateKeyDisabled]));
}

FontName LayoutParser::parseFontName(const string& name) {
    static const unordered_map<string, FontName> nameMap = {
        {"HarmonyOS_Sans_SC_Regular",   FontName::HarmonyOS_Sans_SC_Regular},
        {"HarmonyOS_Sans_SC_Thin",      FontName::HarmonyOS_Sans_SC_Thin},
        {"MapleMono_NF_CN_Regular",     FontName::MapleMono_NF_CN_Regular},
        {"Muyao_Softbrush",             FontName::Muyao_Softbrush},
        {"Asul_Bold",                   FontName::Asul_Bold},
        {"Quando_Regular",              FontName::Quando_Regular},
        // schema font-name 使用 kebab 值；caption-label/内嵌 parser 与 standalone 保持一致
        {PropertyNames::kFontHarmonySansSCRegular, FontName::HarmonyOS_Sans_SC_Regular},
        {PropertyNames::kFontHarmonySansSCThin,    FontName::HarmonyOS_Sans_SC_Thin},
        {PropertyNames::kFontMapleMonoNFCNRegular, FontName::MapleMono_NF_CN_Regular},
        {PropertyNames::kFontMuYaoSoftBrush,       FontName::Muyao_Softbrush},
        {PropertyNames::kFontAsulBold,             FontName::Asul_Bold},
        {PropertyNames::kFontQuandoRegular,        FontName::Quando_Regular},
    };

    auto it = nameMap.find(name);
    if (it != nameMap.end()) return it->second;

    logWarn("unknown font name \"" + name + "\", using default");
    return FontName::HarmonyOS_Sans_SC_Regular;
}

AlignmentMode LayoutParser::parseAlignment(const string& align) {
    static const unordered_map<string, AlignmentMode> alignMap = {
        {PropertyNames::kAlignLowerTopLeft,     AlignmentMode::AM_TOP_LEFT},
        {PropertyNames::kAlignLowerTopCenter,   AlignmentMode::AM_TOP_CENTER},
        {PropertyNames::kAlignLowerTopRight,    AlignmentMode::AM_TOP_RIGHT},
        {PropertyNames::kAlignLowerMidLeft,     AlignmentMode::AM_MID_LEFT},
        {PropertyNames::kAlignLowerCenter,      AlignmentMode::AM_CENTER},
        {PropertyNames::kAlignLowerMidRight,    AlignmentMode::AM_MID_RIGHT},
        {PropertyNames::kAlignLowerBottomLeft,  AlignmentMode::AM_BOTTOM_LEFT},
        {PropertyNames::kAlignLowerBottomCenter,AlignmentMode::AM_BOTTOM_CENTER},
        {PropertyNames::kAlignLowerBottomRight, AlignmentMode::AM_BOTTOM_RIGHT},
    };

    auto it = alignMap.find(align);
    if (it != alignMap.end()) return it->second;

    logWarn("unknown alignment \"" + align + "\", using TOP_LEFT");
    return AlignmentMode::AM_TOP_LEFT;
}

int LayoutParser::parseFontStyle(const json& styleNode) {
    static const unordered_map<string, int> styleMap = {
        {PropertyNames::kFontStyleNormal,        0},
        {PropertyNames::kFontStyleBold,          1},
        {PropertyNames::kFontStyleItalic,        2},
        {PropertyNames::kFontStyleUnderline,     4},
        {PropertyNames::kFontStyleStrikethrough, 8},
    };

    auto toBits = [&](const string& s) -> int {
        auto it = styleMap.find(s);
        return it != styleMap.end() ? it->second : 0;
    };

    // 数组（组合，如 ["bold","italic"]）：各元素位 OR
    if (styleNode.is_array()) {
        int bits = 0;
        for (const auto& e : styleNode)
            if (e.is_string()) bits |= toBits(e.get<string>());
        return bits;
    }
    // 字符串（单值，向后兼容 "bold"）
    if (styleNode.is_string()) return toBits(styleNode.get<string>());
    return 0;
}

GridSize LayoutParser::parseGridSize(const json& j) {
    GridSize gs;
    if (j.is_string()) {
        string s = j.get<string>();
        if (s == PropertyNames::kGridSizeAuto) {
            gs.type = GridSize::Auto;
        } else if (s.size() > 2 && s.substr(s.size() - 2) == PropertyNames::kGridSizeFrSuffix) {
            gs.type = GridSize::Flex;
            gs.value = stof(s.substr(0, s.size() - 2));
        } else if (s.size() > 2 && s.substr(s.size() - 2) == PropertyNames::kGridSizePxSuffix) {
            gs.type = GridSize::Fixed;
            gs.value = stof(s.substr(0, s.size() - 2));
        } else {
            gs.type = GridSize::Fixed;
            gs.value = stof(s);
        }
    } else if (j.is_number()) {
        gs.type = GridSize::Fixed;
        gs.value = j.get<float>();
    }
    return gs;
}

// ==================== 组件系统 ====================

void LayoutParser::parseComponents(const json& j) {
    if (!j.contains(PropertyNames::kJsonComponents) || !j[PropertyNames::kJsonComponents].is_object()) return;

    pushJsonPath(PropertyNames::kJsonComponents);
    const json& comps = j[PropertyNames::kJsonComponents];

    // Known control type names to check against
    unordered_set<string> knownTypes = {
        PropertyNames::kControlTypeLabel, PropertyNames::kControlTypeButton, PropertyNames::kControlTypeEditBox,
        PropertyNames::kControlTypeComboBox, PropertyNames::kControlTypeTextArea, PropertyNames::kControlTypeCheckBox,
        PropertyNames::kControlTypeProgressBar, PropertyNames::kControlTypeScrollBar, PropertyNames::kControlTypePanel,
        PropertyNames::kControlTypeWinFrame, PropertyNames::kControlTypeMenuBar,
        PropertyNames::kControlTypeColorPicker, PropertyNames::kControlTypeSlider, PropertyNames::kControlTypePopup,
        PropertyNames::kControlTypeConfirmPopup, PropertyNames::kControlTypeDialog,
        PropertyNames::kControlTypeTreeView, PropertyNames::kControlTypeCodeEditor
    };

    for (auto it = comps.begin(); it != comps.end(); ++it) {
        const string& name = it.key();
        const json& def = it.value();

        if (knownTypes.find(name) != knownTypes.end()) {
            logWarn("component name \"" + name + "\" conflicts with built-in control type");
            continue;
        }

        if (!def.contains(PropertyNames::kJsonTemplate) || !def[PropertyNames::kJsonTemplate].is_object()) {
            logWarn("component \"" + name + "\" is missing 'template' object");
            continue;
        }

        if (def.contains(PropertyNames::kJsonProps) && !def[PropertyNames::kJsonProps].is_object()) {
            logWarn("component \"" + name + "\" 'props' must be an object");
            continue;
        }
        if (def.contains(PropertyNames::kJsonParts) && !def[PropertyNames::kJsonParts].is_object()) {
            logWarn("component \"" + name + "\" 'parts' must be an object");
            continue;
        }

        // Validate props
        if (def.contains(PropertyNames::kJsonProps)) {
            const json& props = def[PropertyNames::kJsonProps];
            bool propsValid = true;
            for (auto p = props.begin(); p != props.end(); ++p) {
                if (!p.value().contains(PropertyNames::kJsonType) || !p.value()[PropertyNames::kJsonType].is_string()) {
                    logWarn("component \"" + name + "\" prop \"" + p.key() + "\" missing 'type' field");
                    propsValid = false;
                } else {
                    string ptype = p.value()[PropertyNames::kJsonType].get<string>();
                    if (ptype != PropertyNames::kPropTypeString && ptype != PropertyNames::kPropTypeNumber && ptype != PropertyNames::kPropTypeBool) {
                        logWarn("component \"" + name + "\" prop \"" + p.key() + "\" invalid type \"" + ptype + "\"");
                        propsValid = false;
                    }
                }
            }
            if (!propsValid) continue;
        }

        m_components[name] = def;

        // CR20261228001：布局内嵌组件遮蔽实例可见绑定时告警（布局内嵌优先）
        if (m_componentPackageStore && m_componentPackageStore->hasVisibleBinding(name)) {
            logWarn("layout component \"" + name + "\" shadows package visible binding");
        }

        // Record source line number (approximate from JSON content position)
        ComponentSource src;
        src.name = name;
        // Try to get the component's approximate position in the raw content
        string searchStr = "\"" + name + "\"";
        size_t pos = m_rawJsonContent.find(searchStr);
        if (pos != string::npos) {
            src.lineStart = byteOffsetToLineNo(m_rawJsonContent, pos);
            src.lineEnd = src.lineStart;  // approximate
        } else {
            src.lineStart = 0;
            src.lineEnd = 0;
        }
        m_componentSourceLines[name] = src;
    }

    popJsonPath();
}

// P0-109：占位符取值（instance 非 null 优先 → default 非 null 回退；无值返回 nullptr）
static const json* findPlaceholderValue(const string& name, const json& props, const json& instanceJ) {
    if (instanceJ.contains(name) && !instanceJ[name].is_null()) return &instanceJ[name];
    if (props.contains(name) && props[name].contains(PropertyNames::kJsonDefault) &&
        !props[name][PropertyNames::kJsonDefault].is_null())
        return &props[name][PropertyNames::kJsonDefault];
    return nullptr;
}
static string trimPlaceholder(const string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

void LayoutParser::replacePlaceholders(json& node, const json& props, const json& instanceJ) {
    if (node.is_string()) {
        const string orig = node.get<string>();
        // P0-109：整串单占位（trim 后恰为 "{{name}}"）→ 继承值类型（number/bool 直传；string 保持字符串）
        const string trimmed = trimPlaceholder(orig);
        if (trimmed.size() > 4 && trimmed.rfind("{{", 0) == 0 &&
            trimmed.compare(trimmed.size() - 2, 2, "}}") == 0) {
            const string inner = trimmed.substr(2, trimmed.size() - 4);
            if (inner.find("{{") == string::npos && inner.find("}}") == string::npos) {
                const string name = trimPlaceholder(inner);
                const json* val = findPlaceholderValue(name, props, instanceJ);
                if (val && (val->is_number() || val->is_boolean() || val->is_string())) {
                    node = *val;   // 类型化直传（0/false 原样；不递归）
                    return;
                }
                if (!val) {
                    logWarn("placeholder \"{{" + name + "}}\" not provided and no default");
                    return;        // 保留字面占位
                }
            }
        }
        // P0-109：单遍扫描原串构造输出——替换结果不再扫描（保证不递归）
        string out;
        out.reserve(orig.size());
        size_t pos = 0;
        while (pos < orig.size()) {
            size_t start = orig.find("{{", pos);
            if (start == string::npos) { out.append(orig, pos, string::npos); break; }
            out.append(orig, pos, start - pos);
            size_t end = orig.find("}}", start + 2);
            if (end == string::npos) { out.append(orig, start, string::npos); break; }
            const string name = trimPlaceholder(orig.substr(start + 2, end - start - 2));
            const json* val = findPlaceholderValue(name, props, instanceJ);
            if (val) {
                if (val->is_string()) out.append(val->get<string>());
                else if (val->is_number()) out.append(to_string(val->get<double>()));
                else if (val->is_boolean()) out.append(val->get<bool>() ? "true" : "false");
                else out.append(orig, start, end - start + 2);
            } else {
                logWarn("placeholder \"{{" + name + "}}\" not provided and no default");
                out.append(orig, start, end - start + 2);
            }
            pos = end + 2;
        }
        node = out;
    } else if (node.is_object()) {
        for (auto it = node.begin(); it != node.end(); ++it) {
            replacePlaceholders(it.value(), props, instanceJ);
        }
    } else if (node.is_array()) {
        for (auto& item : node) {
            replacePlaceholders(item, props, instanceJ);
        }
    }
}

void LayoutParser::remapEvents(json& node, const json& instanceEvents) {
    if (node.is_object()) {
        // Check if this node has events
        if (node.contains(PropertyNames::kJsonEvents) && node[PropertyNames::kJsonEvents].is_object()) {
            json& events = node[PropertyNames::kJsonEvents];
            vector<string> keysToRemove;
            for (auto it = events.begin(); it != events.end(); ++it) {
                if (it.value().is_string()) {
                    string handlerName = it.value().get<string>();
                    if (handlerName.find("_comp_") == 0) {
                        // Internal event: _comp_onSearch -> look for onSearch in instanceEvents
                        string eventKey = handlerName.substr(6);  // Remove "_comp_"
                        if (instanceEvents.contains(eventKey) && instanceEvents[eventKey].is_string()) {
                            it.value() = instanceEvents[eventKey].get<string>();
                        } else {
                            logWarn("event \"_comp_" + eventKey + "\" has no mapping in instance events");
                        }
                    }
                }
            }
        }

        // Recurse into children
        for (auto it = node.begin(); it != node.end(); ++it) {
            remapEvents(it.value(), instanceEvents);
        }
    } else if (node.is_array()) {
        for (auto& item : node) {
            remapEvents(item, instanceEvents);
        }
    }
}

void LayoutParser::prefixIds(json& node, const string& prefix,
                             const unordered_set<string>* localContextMenuIds) {
    if (node.is_object()) {
        // Prefix the id if present
        if (node.contains(PropertyNames::kId) && node[PropertyNames::kId].is_string()) {
            string originalId = node[PropertyNames::kId].get<string>();
            node[PropertyNames::kId] = prefix + "__" + originalId;
        }
        // CR20261211005：仅非组件实例控制节点命中本模板局部 ContextMenu id 时改写引用；
        // 组件实例节点保持字面量（仅顶层/全局 ID）；数据条目同名字符串不参与。
        if (localContextMenuIds &&
            node.contains(PropertyNames::kJsonContextMenuId) &&
            node[PropertyNames::kJsonContextMenuId].is_string()) {
            const bool isComponentInstance =
                node.contains(PropertyNames::kJsonType) &&
                node[PropertyNames::kJsonType].is_string() &&
                isComponentInstanceTypeInScope(node[PropertyNames::kJsonType].get<string>());
            if (!isComponentInstance) {
                const string menuId = node[PropertyNames::kJsonContextMenuId].get<string>();
                if (localContextMenuIds->find(menuId) != localContextMenuIds->end())
                    node[PropertyNames::kJsonContextMenuId] = prefix + "__" + menuId;
            }
        }

        // Recurse
        for (auto it = node.begin(); it != node.end(); ++it) {
            prefixIds(it.value(), prefix, localContextMenuIds);
        }
    } else if (node.is_array()) {
        for (auto& item : node) {
            prefixIds(item, prefix, localContextMenuIds);
        }
    }
}

static bool validComponentPartToken(const string& s) {
    if (s.empty()) return false;
    if (s.find('.') != string::npos || s.find("__") != string::npos) return false;
    if (s.find('/') != string::npos || s.find('\\') != string::npos) return false;
    return true;
}

static string encodeComponentPathSegment(char kind, const string& value) {
    return string(1, kind) + to_string(value.size()) + ":" + value + ";";
}

static bool componentPartJsonHasNull(const json& v) {
    if (v.is_null()) return true;
    if (v.is_array()) {
        for (const auto& e : v)
            if (componentPartJsonHasNull(e)) return true;
        return false;
    }
    if (v.is_object()) {
        for (auto it = v.begin(); it != v.end(); ++it)
            if (componentPartJsonHasNull(it.value())) return true;
    }
    return false;
}

// CR20261213001：嵌套 parts 深合并；对象递归、数组/标量整体替换、null 由调用方拒绝。
static bool mergeComponentPartJson(json& dst, const json& src) {
    if (src.is_null()) return false;
    if (!src.is_object()) {
        dst = src;
        return true;
    }
    if (!dst.is_object()) dst = json::object();
    for (auto it = src.begin(); it != src.end(); ++it) {
        if (it.value().is_null()) return false;
        if (it.value().is_object()) {
            if (!dst.contains(it.key()) || !dst[it.key()].is_object())
                dst[it.key()] = json::object();
            if (!mergeComponentPartJson(dst[it.key()], it.value())) return false;
        } else {
            dst[it.key()] = it.value();
        }
    }
    return true;
}

void LayoutParser::buildComponentChildSegments(
    ComponentFrame& frame, const json& expanded, const json& compDef, const string& idPrefix) {
    if (!expanded.contains(PropertyNames::kJsonChildren) ||
        !expanded[PropertyNames::kJsonChildren].is_array())
        return;
    const json* partsDef = compDef.contains(PropertyNames::kJsonParts) &&
        compDef[PropertyNames::kJsonParts].is_object()
        ? &compDef[PropertyNames::kJsonParts] : nullptr;
    for (const auto& child : expanded[PropertyNames::kJsonChildren]) {
        if (!child.is_object()) continue;
        const string childId = child.value(PropertyNames::kId, string());
        const string childType = child.value(PropertyNames::kJsonType, string());
        if (childId.empty()) continue;
        ComponentResolution childRes;
        if (!resolveComponentInScope(childType, childRes)) continue;
        bool publicSeg = false;
        if (partsDef) {
            for (auto it = partsDef->begin(); it != partsDef->end(); ++it) {
                if (!it.value().is_object()) continue;
                const string schema = it.value().value("schema", string());
                ComponentResolution schemaRes;
                const bool schemaIsComp = resolveComponentInScope(schema, schemaRes);
                const bool match = schemaIsComp
                    ? (schemaRes.canonicalKey == childRes.canonicalKey)
                    : (schema == childType);
                if (!match) continue;
                if (idPrefix + "__" + it.value().value(PropertyNames::kId, string()) != childId)
                    continue;
                frame.childSegment[childId] = encodeComponentPathSegment('P', it.key());
                publicSeg = true;
                break;
            }
        }
        if (!publicSeg) frame.childSegment[childId] =
            encodeComponentPathSegment('I', childId);
    }
}

void LayoutParser::injectNestedComponentPartOverrides(
    const string& name, const json& compDef, const json& instanceJ, json& expanded) {
    if (!instanceJ.contains(PropertyNames::kJsonParts) ||
        !instanceJ[PropertyNames::kJsonParts].is_object() ||
        !compDef.contains(PropertyNames::kJsonParts) ||
        !compDef[PropertyNames::kJsonParts].is_object())
        return;
    if (!expanded.contains(PropertyNames::kJsonChildren) ||
        !expanded[PropertyNames::kJsonChildren].is_array())
        return;

    const json& partsDef = compDef[PropertyNames::kJsonParts];
    const json& partsVal = instanceJ[PropertyNames::kJsonParts];
    for (auto it = partsVal.begin(); it != partsVal.end(); ++it) {
        const string& partName = it.key();
        if (!validComponentPartToken(partName) ||
            !partsDef.contains(partName) || !partsDef[partName].is_object()) {
            continue;  // 由 applyComponentParts() 统一诊断
        }
        const json& desc = partsDef[partName];
        const string schema = desc.value("schema", string());
        // 只有组件目标 part 走结构注入；label/button leaf 仍由 M3 applier 处理。
        ComponentResolution schemaRes;
        if (!resolveComponentInScope(schema, schemaRes)) continue;

        const string id = desc.value("id", string());
        if (!validComponentPartToken(id)) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" nested target id invalid");
            continue;
        }
        if (!it.value().is_object()) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" nested value must be object");
            continue;
        }
        const json& value = it.value();
        bool hasNonParts = false;
        for (auto vit = value.begin(); vit != value.end(); ++vit) {
            if (vit.key() != PropertyNames::kJsonParts) {
                hasNonParts = true;
                break;
            }
        }
        if (hasNonParts) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" component target value only allows 'parts'");
            continue;
        }
        if (!value.contains(PropertyNames::kJsonParts) ||
            !value[PropertyNames::kJsonParts].is_object()) {
            continue;  // {} 或 parts:{} 均 no-op
        }
        if (componentPartJsonHasNull(value[PropertyNames::kJsonParts])) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" nested parts contains null (v4 rejects null)");
            continue;
        }

        json* child = nullptr;
        for (auto& ch : expanded[PropertyNames::kJsonChildren]) {
            if (!ch.is_object() || !ch.contains(PropertyNames::kId) ||
                !ch[PropertyNames::kId].is_string())
                continue;
            if (ch[PropertyNames::kId].get<string>() == id) {
                child = &ch;
                break;
            }
        }
        if (!child) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" nested target missing: " + id);
            continue;
        }
        const string childType = child->value(PropertyNames::kJsonType, string());
        ComponentResolution childRes;
        bool targetMatch = false;
        if (resolveComponentInScope(childType, childRes))
            targetMatch = (childRes.canonicalKey == schemaRes.canonicalKey);
        else
            targetMatch = (childType == schema);
        if (!targetMatch) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" nested target type mismatch: " + childType + " vs " + schema);
            continue;
        }
        if (!child->contains(PropertyNames::kJsonParts) ||
            !(*child)[PropertyNames::kJsonParts].is_object()) {
            if (child->contains(PropertyNames::kJsonParts)) {
                logWarn("component \"" + name + "\" part \"" + partName +
                        "\" nested target default parts must be object");
                continue;
            }
            (*child)[PropertyNames::kJsonParts] = json::object();
        }
        if (!mergeComponentPartJson((*child)[PropertyNames::kJsonParts],
                                    value[PropertyNames::kJsonParts])) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" nested parts merge failed");
        }
    }
}

void LayoutParser::applyComponentParts(const string& name, const json& compDef,
                                       const json& instanceJ,
                                       const shared_ptr<Control>& root,
                                       const string& idPrefix) {
    if (!root || !instanceJ.contains(PropertyNames::kJsonParts) ||
        !instanceJ[PropertyNames::kJsonParts].is_object())
        return;
    if (!compDef.contains(PropertyNames::kJsonParts) ||
        !compDef[PropertyNames::kJsonParts].is_object())
        return;
    const json& partsDef = compDef[PropertyNames::kJsonParts];
    const json& partsVal = instanceJ[PropertyNames::kJsonParts];
    UIContext* ctx = root->getContext();
    if (!ctx) {
        logWarn("component \"" + name + "\" parts skipped: no context");
        return;
    }

    for (auto it = partsVal.begin(); it != partsVal.end(); ++it) {
        const string& partName = it.key();
        if (!validComponentPartToken(partName) || partName == "$root") {
            logWarn("component \"" + name + "\" part \"" + partName + "\" invalid token");
            continue;
        }
        if (!partsDef.contains(partName) || !partsDef[partName].is_object()) {
            logWarn("component \"" + name + "\" instance part \"" + partName + "\" not declared");
            continue;
        }
        if (!it.value().is_object()) {
            logWarn("component \"" + name + "\" part \"" + partName + "\" value must be object");
            continue;
        }
        const json& desc = partsDef[partName];
        const string id = desc.value(PropertyNames::kId, string());
        const string schema = desc.value("schema", string());
        // CR20261213001：组件目标 part 已由 instantiateComponent() 做结构注入；
        // 这里不能走 makeComponentPartConfig()/EmbeddedConfigStore（防二次应用）。
        ComponentResolution schemaRes;
        if (resolveComponentInScope(schema, schemaRes))
            continue;
        if (!validComponentPartToken(id)) {
            logWarn("component \"" + name + "\" part \"" + partName + "\" invalid id");
            continue;
        }
        // CR20261214003/14004：叶 part 类型/字段由注册表约束；运行期做与 validator
        // 同口径的防护（LoadLayout 可能先于 validator 执行）。
        const PartTypeSpec* spec = PartTypeRegistry::find(schema);
        if (!spec) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" unsupported schema \"" + schema + "\"");
            continue;
        }
        if (it.value().contains(PropertyNames::kJsonParts)) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" value must not contain parts");
            continue;
        }
        bool unknownField = false;
        for (auto vit = it.value().begin(); vit != it.value().end(); ++vit) {
            // CR20261228001：与严格校验共享口径——合法占位符即使是未注册字段名也放行
            if (ui_component_validation::isPlaceholderValue(vit.value())) continue;
            if (!PartTypeRegistry::hasField(*spec, vit.key())) {
                logWarn("component \"" + name + "\" part \"" + partName +
                        "\" field not in part type registry: " + vit.key());
                unknownField = true;
                break;
            }
        }
        if (unknownField) continue;
        if (schema == "image" && it.value().contains("image") &&
            it.value().contains("image-resource")) {
            logWarn("component \"" + name + "\" part \"" + partName +
                    "\" image and image-resource are mutually exclusive");
            continue;
        }

        const bool isRootTarget = (id == "$root");
        string fullId;
        shared_ptr<Control> target;
        if (isRootTarget) {
            if (!spec->root) {
                logWarn("component \"" + name + "\" part \"" + partName +
                        "\" schema not allowed as root: " + schema);
                continue;
            }
            if (schema != PropertyNames::kControlTypePanel ||
                root->getControlType() != ControlType::Panel) {
                logWarn("component \"" + name + "\" part \"" + partName +
                        "\" template root must be panel");
                continue;
            }
            auto* rootImpl = dynamic_cast<ControlImpl*>(root.get());
            fullId = rootImpl ? rootImpl->getJsonId() : string();
            if (fullId.empty()) fullId = idPrefix;
            target = root;
        } else {
            if (!spec->child) {
                logWarn("component \"" + name + "\" part \"" + partName +
                        "\" schema not allowed as direct child: " + schema);
                continue;
            }
            fullId = idPrefix + "__" + id;
            auto targetIt = m_controlsById.find(fullId);
            if (targetIt == m_controlsById.end() || !targetIt->second) {
                logWarn("component \"" + name + "\" part \"" + partName +
                        "\" target missing: " + fullId);
                continue;
            }
            target = targetIt->second;
            if (target->getParent() != root.get()) {
                logWarn("component \"" + name + "\" part \"" + partName +
                        "\" target is not a direct child (cross-level rejected): " + fullId);
                continue;
            }
            ControlType expected = PartTypeRegistry::controlTypeForSchema(schema);
            if (expected != ControlType::None && target->getControlType() != expected) {
                logWarn("component \"" + name + "\" part \"" + partName +
                        "\" schema/type mismatch: " + schema);
                continue;
            }
        }
        auto cfg = makeComponentPartConfig(partName, schema, fullId, desc, it.value());
        if (!cfg) {
            logWarn("component \"" + name + "\" part \"" + partName + "\" config invalid");
            continue;
        }
        if (!m_componentFrames.empty()) {
            const ComponentFrame& frame = m_componentFrames.back();
            if (frame.rootKey && frame.outerRootKey &&
                (isRootTarget || frame.outerRootKey != frame.rootKey)) {
                ctx->stageNestedPartEntry(
                    frame.outerRootKey,
                    frame.pathPrefix + encodeComponentPathSegment('P', partName),
                    fullId, cfg);
                continue;
            }
        }
        m_pendingComponentParts.push_back({root, target, cfg, name, partName});
    }
}

void LayoutParser::applyPendingComponentParts() {
    if (m_pendingComponentParts.empty()) return;
    vector<PendingComponentPart> pending;
    pending.swap(m_pendingComponentParts);
    for (auto& entry : pending) {
        if (!entry.host || !entry.target || !entry.config) continue;
        UIContext* ctx = entry.host->getContext();
        if (!ctx) {
            logWarn("component \"" + entry.component + "\" part \"" + entry.part +
                    "\" apply skipped: no context");
            continue;
        }
        // 配置在延迟应用时才注册，避免宿主 create 在解析期提前回放（仍在 DeferRecreate 内）。
        ctx->registerEmbeddedConfig(entry.host.get(), entry.config);
        if (!ctx->applyEmbeddedConfigTo(entry.host.get(), entry.config, entry.target.get()))
            logWarn("component \"" + entry.component + "\" part \"" + entry.part +
                    "\" apply rejected");
    }
}

void LayoutParser::finalizePendingCheckBoxCaptions() {
    if (m_pendingCheckBoxCaptions.empty()) return;
    vector<PendingCheckBoxCaption> pending;
    pending.swap(m_pendingCheckBoxCaptions);

    for (auto& entry : pending) {
        if (!entry.box) continue;
        // 内嵌显式字体最后重放，覆盖 resolveFontInheritance() 写入的宿主/父链字体。
        if (entry.fontNameSet) entry.box->setFont(entry.fontName);
        if (entry.fontSizeSet) entry.box->setCaptionSize(entry.fontSize);
        entry.box->rebuildCaptionAfterParse();
    }
}

// CR20261216001：组件模板根设计尺寸 D（仅 panel + 有限正数 number w/h）与实例外部 R 解析。
// 复刻 parseRect 字段语义（number/百分比字符串，缺失补 0 诊断，非数值忽略），
// 并额外拒绝 NaN/Inf/非正尺寸：外部 R 统一回退模板 D（1:1）并诊断。
bool LayoutParser::extractComponentDesignSize(const json& expanded, float& outW, float& outH) const {
    if (!expanded.is_object()) return false;
    if (!expanded.contains(PropertyNames::kJsonType) || !expanded[PropertyNames::kJsonType].is_string())
        return false;
    if (expanded[PropertyNames::kJsonType].get<string>() != PropertyNames::kControlTypePanel)
        return false;
    if (!expanded.contains(PropertyNames::kJsonRect) || !expanded[PropertyNames::kJsonRect].is_object())
        return false;
    const json& rj = expanded[PropertyNames::kJsonRect];
    if (!rj.contains(PropertyNames::kJsonW) || !rj.contains(PropertyNames::kJsonH)) return false;
    if (!rj[PropertyNames::kJsonW].is_number() || !rj[PropertyNames::kJsonH].is_number()) return false;
    const double dw = rj[PropertyNames::kJsonW].get<double>();
    const double dh = rj[PropertyNames::kJsonH].get<double>();
    if (!std::isfinite(dw) || !std::isfinite(dh) || dw <= 0.0 || dh <= 0.0) return false;
    const float fw = static_cast<float>(dw);
    const float fh = static_cast<float>(dh);
    if (!std::isfinite(fw) || !std::isfinite(fh) || fw <= 0.0f || fh <= 0.0f) return false;
    outW = fw;
    outH = fh;
    return true;
}

void LayoutParser::parseComponentExternalRect(const json& instanceJ, const json& templateRootRect,
                                               float designW, float designH, const string& compName,
                                               SRect& outR) const {
    // 默认 R = 模板根 rect（1:1，保留模板根 x/y；缺失归一 0）
    SRect fallback;
    fallback.left = 0.0f; fallback.top = 0.0f;
    fallback.width = designW; fallback.height = designH;
    if (templateRootRect.is_object()) {
        auto readDefault = [&](const char* key, float& pixel, bool& isPct, float& pct) {
            if (!templateRootRect.contains(key)) return;
            const json& v = templateRootRect[key];
            if (v.is_number()) {
                const double d = v.get<double>();
                if (std::isfinite(d)) {
                    const float f = static_cast<float>(d);
                    if (std::isfinite(f)) pixel = f;
                }
            } else if (v.is_string()) {
                const string str = v.get<string>();
                if (str.size() > 1 && str.back() == '%') {
                    char* end = nullptr;
                    const float val = std::strtof(str.c_str(), &end);
                    if (end != str.c_str() && end == str.c_str() + (str.size() - 1) &&
                        std::isfinite(val)) {
                        isPct = true;
                        pct = val;
                    }
                }
            }
        };
        readDefault(PropertyNames::kJsonX, fallback.left, fallback.leftIsPct, fallback.leftPct);
        readDefault(PropertyNames::kJsonY, fallback.top, fallback.topIsPct, fallback.topPct);
    }

    if (!instanceJ.is_object() || !instanceJ.contains(PropertyNames::kJsonRect) ||
        !instanceJ[PropertyNames::kJsonRect].is_object()) {
        outR = fallback;   // 缺失/非对象：R = 模板根 D（保留模板 x/y）
        return;
    }

    const json& rj = instanceJ[PropertyNames::kJsonRect];
    bool nonFinite = false;
    auto parseField = [&](const char* key, float& pixel, bool& isPct, float& pct) {
        if (!rj.contains(key)) return;
        const json& v = rj[key];
        if (v.is_number()) {
            const double d = v.get<double>();
            if (!std::isfinite(d)) { nonFinite = true; return; }
            const float f = static_cast<float>(d);
            if (!std::isfinite(f)) { nonFinite = true; return; }
            pixel = f;
        } else if (v.is_string()) {
            const string str = v.get<string>();
            if (str.size() > 1 && str.back() == '%') {
                char* end = nullptr;
                const float val = std::strtof(str.c_str(), &end);
                if (end != str.c_str() && end == str.c_str() + (str.size() - 1)) {
                    if (!std::isfinite(val)) { nonFinite = true; return; }
                    isPct = true;
                    pct = val;
                }
                // 非法百分比字符串：按 parseRect 语义忽略补 0
            }
        }
        // 非 number / 非 percent string：忽略补 0（保持 parseRect 行为）
    };

    float l = 0.0f, t = 0.0f, w = 0.0f, h = 0.0f;
    bool lp = false, tp = false, wp = false, hp = false;
    float lv = 0.0f, tv = 0.0f, wv = 0.0f, hv = 0.0f;
    parseField(PropertyNames::kJsonX, l, lp, lv);
    parseField(PropertyNames::kJsonY, t, tp, tv);
    parseField(PropertyNames::kJsonW, w, wp, wv);
    parseField(PropertyNames::kJsonH, h, hp, hv);

    vector<string> missing;
    if (!rj.contains(PropertyNames::kJsonX)) missing.push_back(PropertyNames::kJsonX);
    if (!rj.contains(PropertyNames::kJsonY)) missing.push_back(PropertyNames::kJsonY);
    if (!rj.contains(PropertyNames::kJsonW)) missing.push_back(PropertyNames::kJsonW);
    if (!rj.contains(PropertyNames::kJsonH)) missing.push_back(PropertyNames::kJsonH);
    if (!missing.empty()) {
        string fields;
        for (size_t i = 0; i < missing.size(); ++i) {
            if (i > 0) fields += ", ";
            fields += missing[i];
        }
        logWarn("rect missing field(s): " + fields + ", defaulting to 0");
    }

    if (nonFinite) {
        logWarn("component \"" + compName +
                "\" instance rect contains non-finite value; falling back to template design rect");
        outR = fallback;
        return;
    }

    // 百分比尺寸在父解析前保留标记（像素暂 0，派生缩放暂 1）；数值尺寸必须 > 0
    const bool wPctOk = wp && std::isfinite(wv) && wv > 0.0f;
    const bool hPctOk = hp && std::isfinite(hv) && hv > 0.0f;
    const bool wNumOk = !wp && std::isfinite(w) && w > 0.0f;
    const bool hNumOk = !hp && std::isfinite(h) && h > 0.0f;
    if (!(wPctOk || wNumOk) || !(hPctOk || hNumOk)) {
        logWarn("component \"" + compName +
                "\" instance rect width/height invalid (need finite > 0); falling back to template design rect");
        outR = fallback;
        return;
    }

    SRect r(l, t, wp ? 0.0f : w, hp ? 0.0f : h);
    r.leftIsPct = lp; r.topIsPct = tp; r.widthIsPct = wp; r.heightIsPct = hp;
    r.leftPct = lv; r.topPct = tv; r.widthPct = wv; r.heightPct = hv;
    outR = r;
}

shared_ptr<Control> LayoutParser::instantiateComponent(const ComponentResolution& res, const json& instanceJ, Control* parent, int index) {
    const string name = res.sourceName;
    string indexPath = "controls[" + to_string(index) + "]";
    pushJsonPath(indexPath);

    // Detect circular reference (canonical identity includes scope/package)
    if (find(m_instantiationStack.begin(), m_instantiationStack.end(), res.canonicalKey) != m_instantiationStack.end()) {
        logWarn("circular component reference detected: \"" + name + "\"");
        popJsonPath();
        return nullptr;
    }

    if (!res.definition) {
        logWarn("component \"" + name + "\" not found");
        popJsonPath();
        return nullptr;
    }
    m_instantiationStack.push_back(res.canonicalKey);

    const json compDef = *res.definition;
    const json& templateJ = compDef[PropertyNames::kJsonTemplate];
    const json props = compDef.contains(PropertyNames::kJsonProps) ? compDef[PropertyNames::kJsonProps] : json::object();

    string instanceId = instanceJ.value(PropertyNames::kId, string());
    if (instanceId.empty())
        instanceId = PropertyNames::kCompEventPrefix + name + "_" + to_string(++m_componentInstanceSeq);
    if (!m_componentInstanceIds.insert(instanceId).second) {
        logWarn("component \"" + name + "\" duplicate instance id: " + instanceId);
        m_instantiationStack.pop_back();
        popJsonPath();
        return nullptr;
    }
    UIContext* ctx = m_viewportTarget;
    const uint64_t rootKey = ctx ? ctx->allocateNestedRootKey() : 0;
    uint64_t parentRootKey = 0, outerRootKey = rootKey;
    string pathPrefix;
    if (!m_componentFrames.empty()) {
        const ComponentFrame& pf = m_componentFrames.back();
        parentRootKey = pf.rootKey;
        outerRootKey = pf.outerRootKey ? pf.outerRootKey : pf.rootKey;
        auto seg = pf.childSegment.find(instanceId);
        pathPrefix = pf.pathPrefix + ((seg != pf.childSegment.end())
            ? seg->second
            : encodeComponentPathSegment('I', instanceId));
    }
    ComponentFrame frame;
    frame.rootKey = rootKey;
    frame.outerRootKey = outerRootKey;
    frame.parentRootKey = parentRootKey;
    frame.instanceId = instanceId;
    frame.componentName = name;
    frame.pathPrefix = pathPrefix;
    frame.packageScope = res.packageScope;
    frame.package = res.package;
    frame.packageVersion = res.packageVersion;
    frame.canonicalKey = res.canonicalKey;
    m_componentFrames.push_back(frame);

    // Get source line info for better error messages
    auto srcIt = res.packageScope ? m_componentSourceLines.end() : m_componentSourceLines.find(name);
    string srcInfo = "";
    if (srcIt != m_componentSourceLines.end() && srcIt->second.lineStart > 0) {
        srcInfo = " [defined at line " + to_string(srcIt->second.lineStart) + "]";
    }

    pushJsonPath("component:" + name + srcInfo + " instantiated at");

    // Deep copy the template JSON
    json expanded = templateJ;

    // Replace placeholders
    replacePlaceholders(expanded, props, instanceJ);

    // CR20261213001：B 实例的组件目标 part 在 prefixIds 前把 nested parts
    // 深合并到直接子组件实例 JSON，交给目标组件自己的 parts 机制递归应用。
    injectNestedComponentPartOverrides(name, compDef, instanceJ, expanded);

    // Remap events: _comp_xxx -> instance events
    json instanceEvents = instanceJ.contains(PropertyNames::kJsonEvents) ? instanceJ[PropertyNames::kJsonEvents] : json::object();
    remapEvents(expanded, instanceEvents);

    // Prefix IDs for uniqueness (BEFORE injecting instance id/rect, so root ID isn't double-prefixed)
    const string idPrefix = instanceId;
    // CR20261211005：仅收集模板内 type:"context-menu" 控制节点 id（P0-2）
    {
        unordered_set<string> localContextMenuIds;
        collectLocalContextMenuIds(expanded, localContextMenuIds);
        prefixIds(expanded, idPrefix, &localContextMenuIds);
    }
    buildComponentChildSegments(m_componentFrames.back(), expanded, compDef, idPrefix);

    // Inject instance attributes LAST so they override template/defaults without double-prefixing
    if (instanceJ.contains(PropertyNames::kId) && instanceJ[PropertyNames::kId].is_string()) {
        expanded[PropertyNames::kId] = instanceJ[PropertyNames::kId].get<string>();
    } else {
        expanded[PropertyNames::kId] = instanceId;
    }
    // 新路径保留模板 D；旧路径的实例 rect 覆盖已在上方完成
    // Forward other standard control attributes
    for (const string& attr : {"xScale", "yScale", "enable", "visible"}) {
        if (instanceJ.contains(attr)) {
            expanded[attr] = instanceJ[attr];
        }
    }

    // CR20261216001：先按模板根 panel + 有限正数 D 判定整体缩放路径；
    // 否则保持旧行为（实例 rect 覆盖模板根、无派生缩放、不崩溃）。
    float componentDesignW = 0.0f;
    float componentDesignH = 0.0f;
    const bool useComponentScale = extractComponentDesignSize(expanded, componentDesignW, componentDesignH);
    const bool templateRootIsPanel = expanded.is_object() &&
        expanded.contains(PropertyNames::kJsonType) && expanded[PropertyNames::kJsonType].is_string() &&
        expanded[PropertyNames::kJsonType].get<string>() == PropertyNames::kControlTypePanel;
    if (!useComponentScale) {
        if (!templateRootIsPanel && expanded.is_object() &&
            expanded.contains(PropertyNames::kJsonType) && expanded[PropertyNames::kJsonType].is_string()) {
            const string rootType = expanded[PropertyNames::kJsonType].get<string>();
            if (m_componentRootWarned.insert("nonpanel:" + name).second) {
                logWarn("component \"" + name + "\" template root type \"" + rootType +
                        "\" is not panel; overall instance scaling supports panel roots only, "
                        "falling back to legacy behavior (wrap non-container roots in a transparent panel)");
            }
        } else if (templateRootIsPanel) {
            if (m_componentRootWarned.insert("invalidd:" + name).second) {
                logWarn("component \"" + name +
                        "\" template root rect has no finite positive design w/h; "
                        "falling back to legacy behavior (instance will not scale)");
            }
        }
    }
    // 旧路径：实例 rect 覆盖模板根（保持既有兼容行为）；新路径保留模板根 D 供 parseControl 解析
    if (!useComponentScale && instanceJ.contains(PropertyNames::kJsonRect) &&
        instanceJ[PropertyNames::kJsonRect].is_object()) {
        expanded[PropertyNames::kJsonRect] = instanceJ[PropertyNames::kJsonRect];
    }

    // Parse the expanded template
    shared_ptr<Control> result = parseControl(expanded, parent, index);

    if (result && useComponentScale) {
        json emptyRootRect = json::object();
        const json& templateRootRect = (expanded.contains(PropertyNames::kJsonRect) &&
                                        expanded[PropertyNames::kJsonRect].is_object())
            ? expanded[PropertyNames::kJsonRect] : emptyRootRect;
        SRect externalR;
        parseComponentExternalRect(instanceJ, templateRootRect, componentDesignW, componentDesignH,
                                   name, externalR);
        if (auto* rootImpl = dynamic_cast<ControlImpl*>(result.get())) {
            rootImpl->markAsComponentRoot(componentDesignW, componentDesignH);
            rootImpl->applyComponentExternalRect(externalR);
            if (auto* rootPanel = dynamic_cast<Panel*>(result.get()))
                rootPanel->setRect(externalR);   // 以 D 幂等重排/解析百分比，保证时序确定
        }
    }

    if (result && ctx && rootKey)
        ctx->registerNestedComponentRoot(rootKey, instanceId, name, result,
                                         parentRootKey, outerRootKey);

    // CR20261211003：实例 parts 在模板展开/子控件登记后应用；目标必须是直接子控件。
    applyComponentParts(name, compDef, instanceJ, result, idPrefix);

    m_componentFrames.pop_back();
    m_instantiationStack.pop_back();
    popJsonPath();
    popJsonPath();
    return result;
}
