// 由AI(DeepSeek V4 Flash)生成，可能不完整或有错误，请自行检查和修改
#ifndef LayoutParserH
#define LayoutParserH

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <filesystem>
#include "SColor.h"
#include "nlohmann/json.hpp"
#include "ControlBase.h"
#include "Label.h"
#include "Button.h"
#include "EditBox.h"
#include "TextArea.h"
#include "CodeEditor.h"
#include "CheckBox.h"
#include "ProgressBar.h"
#include "Slider.h"
#include "ScrollBar.h"
#include "ComboBox.h"
#include "ColorPicker.h"
#include "NumericUpDown.h"
#include "Splitter.h"
#include "TreeView.h"
#include "Panel.h"
#include "WinFrame.h"
#include "Dialog.h"
#include "Menu.h"
#include "Theme.h"
#include "DataContext.h"

using namespace std;
using json = nlohmann::json;
namespace fs = std::filesystem;

class UIContext;
class ContextMenu;   // P0-45：独立 type:"context-menu" 返回类型（前置声明）
struct EmbeddedConfig;

class ThemeRuntime;
namespace ui_component_package { class ComponentPackageStore; }

class LayoutParser {
public:
    explicit LayoutParser(DataContext* dataContext = nullptr);
    ~LayoutParser() = default;

    // 延迟绑定数据上下文（实例创建后才可调用）
    void setDataContext(DataContext* dataContext) { m_dataContext = dataContext; }
    // 视口缩放目标实例（顶层 viewport 键的应用落点；nullptr = 忽略该键）
    void setViewportTarget(UIContext* ctx) { m_viewportTarget = ctx; }
    void setThemeRuntime(ThemeRuntime* rt) { m_themeRuntime = rt; }
    // CR20261228001：实例组件包只读解析视图注入（nullptr = 旧行为）
    void setComponentPackageStore(const ui_component_package::ComponentPackageStore* store) { m_componentPackageStore = store; }
    // CR20261121001：持久设置最大递归深度（非法值 warning 后忽略；JSON 根级单次覆盖优先）
    void setMaxParseDepth(int depth);

    shared_ptr<Control> parseLayout(const string& jsonContent);
    shared_ptr<Control> parseLayoutFile(const fs::path& jsonPath);

    shared_ptr<Control> findControlById(const string& id);
    vector<string> getAllControlIds() const;

    void registerHandler(const string& name,
                         function<void(shared_ptr<Control>)> handler);
    void unregisterHandler(const string& name);
    void clearHandlers();

    const vector<shared_ptr<MenuBar>>& getMenuBars() const;
    const vector<shared_ptr<Popup>>& getDialogs() const { return m_dialogs; }
    // CR20261211001：LayoutParser 创建的所有 Popup 子类（含 ContextMenu）
    const vector<shared_ptr<Popup>>& getPopupLifetime() const { return m_popupLifetime; }

    void clear();

    void reset();

    struct ComponentSource {
        string name;
        int lineStart;
        int lineEnd;
    };

private:
    Theme m_theme;
    ThemeRuntime* m_themeRuntime = nullptr;
    const ui_component_package::ComponentPackageStore* m_componentPackageStore = nullptr;
    // 数据绑定上下文（多实例：每个实例传入自己的 DataContext）
    DataContext* m_dataContext;
    // 视口缩放目标实例（顶层 viewport 键的应用落点）
    UIContext* m_viewportTarget = nullptr;

    unordered_map<string, shared_ptr<Control>> m_controlsById;
    unordered_map<string, function<void(shared_ptr<Control>)>> m_handlers;
    vector<shared_ptr<MenuBar>> m_menuBars;
    vector<shared_ptr<Popup>> m_dialogs;
    vector<shared_ptr<Popup>> m_popupLifetime;   // CR20261211001：controls/dialogs 全路径 Popup 子类

    // Component system
    unordered_map<string, json> m_components;
    unordered_map<string, ComponentSource> m_componentSourceLines;
    vector<string> m_instantiationStack;

    int m_currentLineNo;
    string m_currentJsonPath;
    string m_rawJsonContent;
    int m_parseDepth = 0;
    int m_maxParseDepth = ConstDef::MAX_PARSE_DEPTH;

    void logError(const string& message) const;
    void logWarn(const string& message) const;
    // P0-89：事件处理器未注册诊断（同次 LoadLayout 内按名去重）
    void logMissingHandler(const std::string& name, const std::string& ctrlId);
    std::unordered_set<std::string> m_missingHandlerLogged;
    void pushJsonPath(const string& segment);
    void popJsonPath();
    int byteOffsetToLineNo(const string& content, size_t byteOffset) const;

    shared_ptr<Control> parseControl(const json& j, Control* parent, int index);
    shared_ptr<Control> parseSlotControl(const json& slotJson, const std::string& ownerDesc);

    shared_ptr<Label>       parseLabel(const json& j, Control* parent);
    shared_ptr<Button>      parseButton(const json& j, Control* parent);
    shared_ptr<Control>     parseAnimation(const json& j, Control* parent);
    shared_ptr<Control>     parseImage(const json& j, Control* parent);
    shared_ptr<Control>     parseShape(const json& j, Control* parent);
    shared_ptr<Control>     parseStatusBar(const json& j, Control* parent);
    shared_ptr<Control>     parseListView(const json& j, Control* parent);
    shared_ptr<Control>     parseTabControl(const json& j, Control* parent);
    shared_ptr<EditBox>     parseEditBox(const json& j, Control* parent);
    shared_ptr<ComboBox>    parseComboBox(const json& j, Control* parent);
    shared_ptr<TextArea>    parseTextArea(const json& j, Control* parent);
    shared_ptr<CodeEditor>  parseCodeEditor(const json& j, Control* parent);
    shared_ptr<CheckBox>    parseCheckBox(const json& j, Control* parent);
    shared_ptr<ProgressBar> parseProgressBar(const json& j, Control* parent);
    shared_ptr<Slider>      parseSlider(const json& j, Control* parent);
    shared_ptr<ScrollBar>   parseScrollBar(const json& j, Control* parent);
    shared_ptr<Panel>       parsePanel(const json& j, Control* parent);
    shared_ptr<ColorPicker> parseColorPicker(const json& j, Control* parent);
    shared_ptr<NumericUpDown> parseNumericUpDown(const json& j, Control* parent);
    shared_ptr<Splitter> parseSplitter(const json& j, Control* parent);
    shared_ptr<TreeView> parseTreeView(const json& j, Control* parent);
    shared_ptr<Popup>       parsePopup(const json& j, Control* parent);
    shared_ptr<ConfirmPopup> parseConfirmPopup(const json& j, Control* parent);
    shared_ptr<ContextMenu>  parseContextMenu(const json& j, Control* parent);   // P0-45
    shared_ptr<Dialog>      parseDialog(const json& j, Control* parent);
    shared_ptr<WinFrame>    parseWinFrame(const json& j, Control* parent);
    shared_ptr<MenuBar>     parseMenuBar(const json& j, Control* parent);
    void populateMenuPanel(shared_ptr<MenuPanel> panel, const json& items, float xScale, float yScale);

    void parseCommonProperties(shared_ptr<ControlImpl> ctrl, const json& j);
    // P0-81：解析期上下文绑定（构造后立即 setContext(目标实例)，单漏斗于 parseControl 尾调用）
    void adoptContext(const std::shared_ptr<Control>& ctrl);
    // 字体：JSON 字体键解析（font{name,size} / font-size / fontSize）→ 控件上下文 + 应用；
    // 未声明时由 resolveFontInheritance 沿父链继承最近显式字体
    void applyFontDecl(shared_ptr<ControlImpl> ctl, const json& j);
    void applyShadowDecl(std::shared_ptr<ControlImpl> ctl, const json& j);
    void resolveFontInheritance(Control* root);
    void parseEvents(shared_ptr<ControlImpl> ctrl, const json& j);
    void parseBindings(shared_ptr<ControlImpl> ctrl, const json& j);
    void clearBindings();
    void parseChildren(shared_ptr<Control> container, const json& j);

    // CR20261211005：标准加载 context-menu-id 延迟绑定
    struct PendingContextMenuBinding {
        weak_ptr<ControlImpl> target;
        string menuId;
        string targetId;
        string sourcePath;
    };
    vector<PendingContextMenuBinding> m_pendingContextMenuBindings;
    unordered_map<string, weak_ptr<ContextMenu>> m_contextMenuById;
    unordered_set<string> m_duplicateContextMenuIds;
    unordered_set<string> m_contextMenuWarned;
    void warnContextMenuOnce(const string& key, const string& message);
    void registerContextMenuId(const string& id, const shared_ptr<ContextMenu>& menu);
    void erasePendingContextMenuForTarget(Control* target);
    void applyPendingContextMenuBindings();
    void collectLocalContextMenuIds(const json& node, unordered_set<string>& out) const;

    // Component system
    struct ComponentFrame {
        uint64_t rootKey = 0;
        uint64_t outerRootKey = 0;
        uint64_t parentRootKey = 0;
        string instanceId;
        string componentName;
        string pathPrefix;
        unordered_map<string, string> childSegment;
        // CR20261228001：当前展开作用域与包身份
        bool packageScope = false;
        string package;
        string packageVersion;
        string canonicalKey;
    };
    vector<ComponentFrame> m_componentFrames;
    unordered_set<string> m_componentInstanceIds;
    uint64_t m_componentInstanceSeq = 0;
    unordered_set<string> m_componentRootWarned;   // CR20261216001：非 Panel/无效 D 回退诊断按组件去重
    void buildComponentChildSegments(ComponentFrame& frame, const json& expanded,
                                     const json& compDef, const string& idPrefix);
    void parseComponents(const json& j);
    struct ComponentResolution {
        const json* definition = nullptr;
        string canonicalKey;
        string sourceName;
        string displayName;
        string package;
        string packageVersion;
        bool packageScope = false;
    };
    bool resolveComponentInScope(const string& type, ComponentResolution& out) const;
    bool resolveComponentInLayoutScope(const string& type, ComponentResolution& out) const;
    bool resolveComponentInPackageScope(const string& type, ComponentResolution& out) const;
    bool isComponentInstanceTypeInScope(const string& type) const;
    shared_ptr<Control> instantiateComponent(const ComponentResolution& res, const json& instanceJ, Control* parent, int index);
    // CR20261216001：模板根设计尺寸 D 与实例外部矩形 R 解析（panel 根 + 有限正数 D 才启用）
    bool extractComponentDesignSize(const json& expanded, float& outW, float& outH) const;
    void parseComponentExternalRect(const json& instanceJ, const json& templateRootRect,
                                    float designW, float designH, const string& compName,
                                    SRect& outR) const;
    // CR20261211003：应用组件实例顶层 parts（实例根 + part 名称注册/回放）。
    // 解析期先把配置挂起，待 DeferRecreate 作用域结束后统一应用，避免
    // Label::setFontSize 释放字体后 recreate 被跳过（空字体 + 旧文本缓存导致绘制 AV）。
    struct PendingComponentPart {
        shared_ptr<Control> host;
        shared_ptr<Control> target;
        shared_ptr<const EmbeddedConfig> config;
        string component;
        string part;
    };
    vector<PendingComponentPart> m_pendingComponentParts;
    void applyComponentParts(const string& name, const json& compDef,
                             const json& instanceJ, const shared_ptr<Control>& root,
                             const string& idPrefix);
    void applyPendingComponentParts();
    // CR20261213001：展开组件模板后、prefixIds 前，把外层组件目标 part 的
    // nested parts 深合并到对应直接子组件实例 JSON。
    void injectNestedComponentPartOverrides(const string& name, const json& compDef,
                                            const json& instanceJ, json& expanded);

    // CR20261212001：CheckBox 内部 caption 在解析期被 DeferRecreate 抑制。
    // 队列同时记录 caption-label 的显式 font.name/size，在 resolveFontInheritance()
    // 之后重放，保证 inner wins 同时覆盖顶层与父链继承。
    struct PendingCheckBoxCaption {
        shared_ptr<CheckBox> box;
        bool fontNameSet = false;
        FontName fontName = FontName::HarmonyOS_Sans_SC_Regular;
        bool fontSizeSet = false;
        float fontSize = 0.0f;
    };
    vector<PendingCheckBoxCaption> m_pendingCheckBoxCaptions;
    void finalizePendingCheckBoxCaptions();
    void replacePlaceholders(json& node, const json& props, const json& instanceJ);
    void remapEvents(json& node, const json& instanceEvents);
    void prefixIds(json& node, const string& prefix,
                   const unordered_set<string>* localContextMenuIds = nullptr);

    SRect      parseRect(const json& j);
    Margin     parseMargin(const json& j);
    SColor  parseColor(const json& j);
    StateColor parseStateColor(const json& j, StateColor::Type type);
    // P0-74④：单色取值（字符串 / {r,g,b,a} / {normal:...} 对象均可）
    SColor  parseSingleColor(const json& j);
    // P0-76：按组逐键写（未给键不写=天然合并；子类 setColorProperty override 可达；字符串=normal）
    void applyColorGroupPerKey(ControlImpl* ctrl, const json& v, const char* groupKey);
    FontName   parseFontName(const string& name);
    AlignmentMode parseAlignment(const string& align);
    int parseFontStyle(const json& styleNode);
    GridSize parseGridSize(const json& j);
};

#endif
