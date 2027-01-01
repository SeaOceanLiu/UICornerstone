#ifndef TreeViewH
#define TreeViewH

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <unordered_map>
#include <set>
#include <cstdint>

#include "ConstDef.h"
#include "ScrollBar.h"
#include "RenderDevice.h"
#include "Label.h"
#include "EventTypes.h"
#include "TextRenderer.h"
#include "ResourceProvider.h"

struct TreeNode {
    std::string id;
    std::string label;
    bool expanded = false;
    std::vector<std::shared_ptr<TreeNode>> children;
    void* userData = nullptr;
    bool userDataOwned = false;  // 节点销毁时是否由 TreeView 清理 userData（LayoutParser 创建的堆对象置 true；外部 CABI 置入的指针由调用方管理）
    // TreeView 增强：Item 前置控件容器 + 逐 Item 字体（见 design/TreeView_Enhancement_Design.md）
    std::shared_ptr<Control> leadingControl;  // 前置控件（CheckBox/Actor/Image 等）；高度自适应行高
    float leadingGap = 6.0f;                  // 控件与文字之间的空隙（局部 px，可调）
    AlignmentMode leadingAlign = AlignmentMode::AM_MID_LEFT;  // 槽位对齐（复用 Label 9 宫格；水平分量忽略，槽位贴文本起点）
    // CR20261117002：行内编辑器控件槽（借用，树不拥有；cloneNode 不复制）
    std::shared_ptr<Control> editorControl;
    float editorWidth = 0.0f;                 // 0=占满剩余宽；>0=固定宽（逻辑 px）
    float editorGap = 6.0f;                   // 标签列与编辑器之间（逻辑 px）
    AlignmentMode editorAlign = AlignmentMode::AM_MID_LEFT;  // 仅水平分量：left/center/right
    float rowHeight = 0.0f;                   // 0=继承 TreeView row-height
    FontName fontName = FontName::HarmonyOS_Sans_SC_Regular;  // 与 TreeView 默认一致；仅 fontSize>0 时生效
    int fontSize = 0;                         // 0 = 继承 TreeView 级字号
    StateColor textShadowColor{StateColor::Type::TextShadow};   // P032：item 文本阴影四态
    bool   shadowEnabled = false;
    // P0-62②：样式稀疏标记（未设 → 不参与绘制/继承控件级；hasStyle 保留为聚合兼容位）
    bool    hasBgStyle = false;         // 背景已显式设置（未设不填充，不遮挡选中/hover 缺省）
    bool    hasTextStyle = false;       // 文字色已显式设置
    uint8_t textColorMask = 0;          // bit0 normal / bit1 hover / bit2 pressed / bit3 disabled
    uint8_t bgMask = 0;                 // P0-64①：背景显式态掩码（仅对象路径置位；单色四态同色=0 → 叠加生效）
    bool    hasHoverBg = false;         // P0-65②：专用 hover API 置位（与 bgMask 解耦；不置 hasBgStyle）
    float  shadowOffsetX = 1.0f;
    float  shadowOffsetY = 1.0f;
    // P032：item 级四态（设置任一即 hasStyle=true，行绘制改用 item 样式）
    StateColor bgColor{StateColor::Type::Background};
    StateColor borderColor{StateColor::Type::Border};
    StateColor textColor{StateColor::Type::Text};
    bool borderVisible = false;
    bool disabled = false;
    bool hasStyle = false;
};

inline std::shared_ptr<TreeNode> makeNode(
    const std::string& id,
    const std::string& label,
    bool expanded = false,
    std::vector<std::shared_ptr<TreeNode>> children = {}) {
    auto node = std::make_shared<TreeNode>();
    node->id = id;
    node->label = label;
    node->expanded = expanded;
    node->children = std::move(children);
    return node;
}

inline std::shared_ptr<TreeNode> cloneNode(
    const std::shared_ptr<TreeNode>& src,
    const std::string& idPrefix = "",
    const std::string& labelPrefix = "") {
    std::vector<std::shared_ptr<TreeNode>> clonedChildren;
    for (const auto& child : src->children)
        clonedChildren.push_back(cloneNode(child, idPrefix, labelPrefix));
    auto node = std::make_shared<TreeNode>();
    node->id = idPrefix + src->id;
    node->label = labelPrefix + src->label;
    node->expanded = src->expanded;
    node->children = std::move(clonedChildren);
    node->userData = src->userData;
    node->fontName = src->fontName;
    node->fontSize = src->fontSize;
    node->leadingGap = src->leadingGap;
    node->leadingAlign = src->leadingAlign;
    // leadingControl 必须置空：项目无控件深拷贝（共享实例会 getParent 冲突/双树串扰），
    // 调用方按需对新树重新赋值（见 TreeView_Enhancement_Design.md 4.1）
    return node;
}

class InlineEditBox;

class TreeView : public ControlImpl {
    friend class TreeViewBuilder;
public:
    using OnSelectHandler = std::function<void(shared_ptr<TreeView>, const std::string& nodeId)>;
    using OnSelectDataHandler = std::function<void(shared_ptr<TreeView>, const std::string& nodeId, void* userData)>;
    using OnExpandHandler = std::function<void(shared_ptr<TreeView>, const std::string& nodeId)>;
    using OnCollapseHandler = std::function<void(shared_ptr<TreeView>, const std::string& nodeId)>;
    // P0-112：节点标签就地编辑事件（begin/cancel 的 newText 为空）
    using OnNodeEditHandler = std::function<void(shared_ptr<TreeView>, const std::string& id,
                                                 const std::string& oldText,
                                                 const std::string& newText, bool readOnly)>;
    using OnClearNodeHandler = std::function<void(shared_ptr<TreeView>, void* userData)>;

private:
    std::vector<std::shared_ptr<TreeNode>> m_rootItems;
    std::unordered_map<std::string, std::shared_ptr<TreeNode>> m_nodeMap;

    struct FlatRow {
        std::shared_ptr<TreeNode> node;
        int depth;
    };
    std::vector<FlatRow> m_flatRows;

    std::string m_selectedId;
    std::string m_itemTargetId;   // CABI "item-id" 定位：item 级属性（leadingGap/font/size/leadingControl）的作用目标
    int m_selectedRow = -1;
    int m_hoveredRow = -1;
    int m_pressedRow = -1;    // P032：item pressed 态（按下行）

    std::shared_ptr<ScrollBar> m_scrollBar;
    float m_scrollOffset = 0;
    std::shared_ptr<ScrollBar> m_hScrollBar;
    float m_hScrollOffset = 0;
    float m_contentWidth = 0;
    // CR20261230002：受管内建滚动条厚度状态（无宿主顶层属性）
    float m_scrollbarThicknessExplicit = ConstDef::SCROLLBAR_WIDTH;
    bool  m_scrollbarThicknessExplicitSet = false;
    float m_scrollbarThicknessTheme = ConstDef::SCROLLBAR_WIDTH;
    bool  m_scrollbarThicknessThemeSet = false;
    void applyScrollbarThickness(float v, bool fromTheme);
    float getStoredScrollbarThickness() const;
    float getEffectiveScrollbarThickness() const;

    float m_indentWidth;
    float m_rowHeight;
    float m_lineSpacing = 0;
    float m_arrowGap;
    // CR20261117002：逐行几何缓存（逻辑坐标）
    float m_labelWidth = 0.0f;
    std::vector<float> m_rowTops;
    std::vector<float> m_rowHeights;
    float m_contentHeight = 0.0f;
    float m_maxLabelStart = 0.0f;
    bool m_cycleNavigation = true;
    bool m_defaultExpand = false;

    // CR20261127005：节点标签换行 + 行数上限
    bool m_labelWrap = false;
    int  m_labelWrapMaxLines = 0;   // 0=不限
    float m_labelWrapPadY = ConstDef::TREEVIEW_LABEL_VPAD;       // CR20261128002
    float m_labelWrapLineGap = ConstDef::TREEVIEW_LABEL_LINE_GAP;
    struct NodeWrapCache {
        std::string text;
        float availableW = -1.0f;
        FontName fontName = FontName::HarmonyOS_Sans_SC_Regular;
        int fontSize = 0;
        int maxLines = 0;
        std::vector<std::string> lines;
        bool truncatedByMaxLines = false;
        float lineHeight = 0.0f;
    };
    std::unordered_map<const TreeNode*, NodeWrapCache> m_wrapCache;

    FontName m_fontName;
    int m_fontSize;
    SharedFont m_font;

    // TreeView 增强：行控件登记与逐节点字体缓存（生命周期与节点一致）
    std::vector<std::shared_ptr<Control>> m_rowControls;               // 行控件集合（绘制排除 + 挂摘同步）
    std::unordered_map<const TreeNode*, SharedFont> m_nodeFonts;       // 逐节点字体缓存（节点销毁时同点清理）

    SColor m_bgColor = ConstDef::TREEVIEW_BG_COLOR;
    SColor m_borderColor = ConstDef::TREEVIEW_BORDER_COLOR;
    SColor m_hoverColor = ConstDef::TREEVIEW_HOVER_COLOR;
    SColor m_selectedColor = ConstDef::TREEVIEW_SELECTED_COLOR;
    // 文本色使用基类 StateColor m_textColor（P0-26 复核：原自有 SColor 遮蔽基类 → 属性路径无效）

    OnSelectHandler m_onSelect;
    OnSelectDataHandler m_onSelectData;
    OnExpandHandler m_onExpand;
    OnCollapseHandler m_onCollapse;
    OnNodeEditHandler m_onNodeEditBegin;
    OnNodeEditHandler m_onNodeEdited;
    OnNodeEditHandler m_onNodeEditCancel;

    // P0-112：就地编辑状态
    bool m_labelEditing = false;
    std::string m_readOnlyIdsRaw;
    std::set<std::string> m_readOnlyIds;
    bool m_editing = false;
    std::string m_editNodeId, m_editOldText, m_editNewText;
    bool m_editReadOnly = false;
    std::shared_ptr<InlineEditBox> m_editBox;
    bool m_editDestroyPending = false;
    bool m_applyingEdit = false;
    uint64_t m_lastClickTick = 0;
    float m_lastClickX = 0.f, m_lastClickY = 0.f;
    std::string m_lastClickId;
    OnClearNodeHandler m_onClearNode;

    void ensureFont();
    void rebuildRowMetrics();                                       // CR20261117002：逐行 top/height/maxLabelStart
    // CR20261127005：统一行标签几何 / 换行缓存
    struct TreeRowLabelGeom {
        float labelX = 0.0f;        // 逻辑坐标
        float slotW = 0.0f;         // leading 槽宽（无则 0）
        float slotH = 0.0f;
        float availableW = 0.0f;
        float columnRight = 0.0f;
    };
    TreeRowLabelGeom rowLabelGeom(int row, float scaleX, float scaleY);
    const NodeWrapCache& wrapMetricsFor(int row, float availableW, float scaleX, float scaleY);
    int effectiveLineCount(int row, float availableW, float scaleX, float scaleY);
    void clearWrapCache() { m_wrapCache.clear(); }
    float effectiveRowHeight(const std::shared_ptr<TreeNode>& node) const;
    float rowSlotHeight(int row) const;
    int firstVisibleRow(float scrollOffset) const;
    int rowAtOffset(float contentY) const;
    float editorColumnX() const;
    void layoutRowEditor(int row, const SRect& contentRect, float rowTop,
                         float scaleX, float scaleY);
    void syncRowControls();                                         // rebuildFlatRows 内调用：行控件挂/摘 + 登记
    bool toggleExpand(const string& id);
    void rebuildFlatRows();
    bool hitTestArrow(int row, float mx);
    void updateScrollBar();
    void ensureSelectedVisible();
    void drawArrow(RenderDevice* dev, float x, float y, bool expanded, float rowHeight);
    float calcContentWidth();
    void clearNodeRecursive(const std::shared_ptr<TreeNode>& node);
    // P0-112：就地编辑
    void cleanupPendingEdit();
    void finishEdit(bool commit, bool fromFocusLost);
    void cancelEditForMutation();
    void fireNodeEditEvent(const char* eventName, const std::string& id,
                           const std::string& oldText, const std::string& newText, bool readOnly);
    bool nodeLabelRect(const std::string& id, SRect& outRect, bool& fullyVisible);
    int  flatRowIndexById(const std::string& id) const;
    bool applyNodeLabelInternal(const std::string& id, const std::string& label);
    float getStride() const { return m_rowHeight + m_lineSpacing; }
    void syncStateColor();

public:
    // P0-94（Phase 2）：换序支持——行命中（公共）/行→节点/父/序号查询 + 节点迁移（完整子树）
    int hitTestRow(float mx, float my);
    // P0-107：内容区（扣除滚动条，与绘制裁剪区同口径）内的行命中（窗口坐标）；MouseDown 与 C ABI 共用
    int hitTestRowInContent(float mx, float my);
    std::shared_ptr<TreeNode> getNodeAtRow(int row) const;
    std::string getParentId(const std::string& id);   // 根级返回 ""（调用方以 findNodeById 先行判定存在）
    int getChildIndex(const std::string& id);
    bool moveNode(const std::string& id, const std::string& newParentId, int index);   // index<0=追加

    TreeView(Control* parent, const SRect& rect,
             float xScale = 1.0f, float yScale = 1.0f);
    ~TreeView() override;

    void create() override;
    void draw() override;
    bool handleEvent(std::shared_ptr<Event> event) override;
    void refreshScaleWith(float parentXX, float parentYY) override;
    void setRect(SRect rect) override;
    void resized(SRect newRect) override;
    void setContentPadding(Margin padding) override;
    void setVisible(bool visible) override;
    void setEnable(bool enable) override;

    // ── CRUD ──
    void setItems(const std::vector<std::shared_ptr<TreeNode>>& items);
    const std::vector<std::shared_ptr<TreeNode>>& getItems() const { return m_rootItems; }
    bool addChild(const std::string& parentId, std::shared_ptr<TreeNode> node);
    bool addRootItem(std::shared_ptr<TreeNode> node);
    bool removeNode(const std::string& id);
    bool setNodeLabel(const std::string& id, const std::string& label);
    // P0-62②：节点级着色专用（直写节点字段；含未设态回退：bg 单色四态同色 / text 未设态回退节点 normal）
    void setNodeTextColor(const std::string& id, SColor color, ControlState state);
    void setNodeBackgroundColor(const std::string& id, SColor color);
    void setNodeShadow(const std::string& id, SColor color, float offsetX, float offsetY);
    void setNodeFont(const std::string& id, FontName name, int size);   // P0-63④（size<=0 继承控件级）
    void setNodeHoverBackgroundColor(const std::string& id, SColor color);   // P0-64④：显式 hover 背景（bgMask hover 位）
    SharedFont getNodeFont(const std::shared_ptr<TreeNode>& node);   // 逐节点字体（P0-63④：fontSize<=0 用控件级字号驱动）
    bool setNodeUserData(const std::string& id, void* userData);
    void clearItems();
    std::shared_ptr<TreeNode> findNodeById(const std::string& id);

    bool expandNode(const std::string& id);
    bool collapseNode(const std::string& id);
    void expandAll();
    void collapseAll();
    bool selectNode(const std::string& id);
    void clearSelection() { m_selectedId.clear(); m_selectedRow = -1; }
    std::string getSelectedId() const { return m_selectedId; }

    void setIndentWidth(float px);
    float getIndentWidth() const { return m_indentWidth; }
    void setRowHeight(float px);
    float getRowHeight() const { return m_rowHeight; }
    void setLineSpacing(float px);
    float getLineSpacing() const { return m_lineSpacing; }
    void setArrowGap(float px);
    float getArrowGap() const { return m_arrowGap; }
    // CR20261117002：行内编辑器 / 标签列 / 逐节点行高
    void setLabelWidth(float width);
    float getLabelWidth() const { return m_labelWidth; }
    // CR20261127005：节点标签可选换行 / 最大行数（0=不限）
    void setLabelWrap(bool wrap);
    bool getLabelWrap() const { return m_labelWrap; }
    void setLabelWrapMaxLines(int maxLines);
    int getLabelWrapMaxLines() const { return m_labelWrapMaxLines; }
    void setLabelWrapPadY(float px);
    float getLabelWrapPadY() const { return m_labelWrapPadY; }
    void setLabelWrapLineGap(float px);
    float getLabelWrapLineGap() const { return m_labelWrapLineGap; }
    bool setNodeEditorControl(const std::string& id, Control* editor);
    bool setNodeEditorLayout(const std::string& id, float width, float gap);
    bool setNodeEditorAlign(const std::string& id, const char* align);
    bool setNodeRowHeight(const std::string& id, float height);
    bool getNodeRect(const std::string& id, SRect& outRect) const;
    void setCycleNavigation(bool cycle) { m_cycleNavigation = cycle; }
    bool getCycleNavigation() const { return m_cycleNavigation; }
    void setDefaultExpand(bool expand) { m_defaultExpand = expand; }
    bool getDefaultExpand() const { return m_defaultExpand; }

    void setOnSelect(OnSelectHandler h) { m_onSelect = std::move(h); }
    void setOnSelectData(OnSelectDataHandler h) { m_onSelectData = std::move(h); }
    void setOnExpand(OnExpandHandler h) { m_onExpand = std::move(h); }
    void setOnCollapse(OnCollapseHandler h) { m_onCollapse = std::move(h); }
    void setOnNodeEditBegin(OnNodeEditHandler h)  { m_onNodeEditBegin = std::move(h); }
    void setOnNodeEdited(OnNodeEditHandler h)     { m_onNodeEdited = std::move(h); }
    void setOnNodeEditCancel(OnNodeEditHandler h) { m_onNodeEditCancel = std::move(h); }

    // ── P0-112：程序化编辑 API ──
    bool beginEditNode(const std::string& id);
    bool commitEdit();
    bool cancelEdit();
    bool isEditing() const { return m_editing; }
    int  getEditingId(char* out, int cap, bool* outReadOnly) const;   // P107 缓冲语义（返回完整长度）
    void setOnClearNode(OnClearNodeHandler h) { m_onClearNode = std::move(h); }

    void setBgColor(const SColor& c);
    SColor getBgColor() const { return m_bgColor; }
    void setBorderColor(const SColor& c);
    SColor getBorderColor() const { return m_borderColor; }
    void setHoverColor(const SColor& c) { m_hoverColor = c; }
    SColor getHoverColor() const { return m_hoverColor; }
    void setSelectedColor(const SColor& c) { m_selectedColor = c; }
    SColor getSelectedColor() const { return m_selectedColor; }
    void setTextColor(const SColor& c) { m_textColor.setNormal(c); }
    SColor getTextColor() const { return m_textColor.getNormal(); }

    void setFont(FontName fontName);

    // Property system override
    int setColorProperty(const char* prop, SColor color) override;
    int setBoolProperty(const char* prop, int value) override;
    int setIntProperty(const char* prop, int value) override;
    int setFloatProperty(const char* prop, float value) override;
    int setStringProperty(const char* prop, const char* value) override;
    int setPtrProperty(const char* prop, void* value) override;
    int setEnumProperty(const char* prop, const char* value) override;
    int getBoolProperty(const char* prop, int& out) override;
    int getIntProperty(const char* prop, int& out) override;
    int getFloatProperty(const char* prop, float& out) override;
    int getColorProperty(const char* prop, SColor& out) override;   // P0-26：item 阴影色读回
    int setStateColorProperty(const char* prop, StateColor stateColor) override;   // P032：item 色四态对象
    int getStateColorProperty(const char* prop, StateColor& out) override;         // P032
    int getEnumProperty(const char* prop, const char*& out) override;
    int setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) override;
    int getStringProperty(const char* prop, const char*& out) override;
    int getPtrProperty(const char* prop, void*& out) override;

    static constexpr float LEFT_PADDING = 4.0f;
    static constexpr float RIGHT_GAP = 4.0f;
    void setFontSize(int size);
    int getFontSize() const { return m_fontSize; }
    FontName getFontName() const { return m_fontName; }
    Font* getFont() const { return m_font.get(); }

    std::shared_ptr<ScrollBar> getScrollBar() const { return m_scrollBar; }
    std::shared_ptr<ScrollBar> getHScrollBar() const { return m_hScrollBar; }
    int getFlatRowCount() const { return (int)m_flatRows.size(); }
    int getSelectedRow() const { return m_selectedRow; }
};

class TreeViewBuilder {
private:
    std::shared_ptr<TreeView> m_treeView;
public:
    TreeViewBuilder(Control* parent, const SRect& rect,
                    float xScale = 1.0f, float yScale = 1.0f)
        : m_treeView(std::make_shared<TreeView>(parent, rect, xScale, yScale)) {}

    TreeViewBuilder& setItems(const std::vector<std::shared_ptr<TreeNode>>& items) {
        m_treeView->setItems(items); return *this;
    }
    TreeViewBuilder& setIndentWidth(float px) {
        m_treeView->setIndentWidth(px); return *this;
    }
    TreeViewBuilder& setRowHeight(float px) {
        m_treeView->setRowHeight(px); return *this;
    }
    TreeViewBuilder& setLineSpacing(float px) {
        m_treeView->setLineSpacing(px); return *this;
    }
    TreeViewBuilder& setArrowGap(float px) {
        m_treeView->setArrowGap(px); return *this;
    }
    TreeViewBuilder& setCycleNavigation(bool cycle) {
        m_treeView->setCycleNavigation(cycle); return *this;
    }
    TreeViewBuilder& setDefaultExpand(bool expand) {
        m_treeView->setDefaultExpand(expand); return *this;
    }
    TreeViewBuilder& setOnSelect(TreeView::OnSelectHandler h) {
        m_treeView->setOnSelect(h); return *this;
    }
    TreeViewBuilder& setOnSelectData(TreeView::OnSelectDataHandler h) {
        m_treeView->setOnSelectData(h); return *this;
    }
    TreeViewBuilder& setOnExpand(TreeView::OnExpandHandler h) {
        m_treeView->setOnExpand(h); return *this;
    }
    TreeViewBuilder& setOnCollapse(TreeView::OnCollapseHandler h) {
        m_treeView->setOnCollapse(h); return *this;
    }
    TreeViewBuilder& setOnClearNode(TreeView::OnClearNodeHandler h) {
        m_treeView->setOnClearNode(h); return *this;
    }
    TreeViewBuilder& setFont(FontName fontName) {
        m_treeView->setFont(fontName); return *this;
    }
    TreeViewBuilder& setFontSize(int size) {
        m_treeView->setFontSize(size); return *this;
    }
    TreeViewBuilder& setBackgroundStateColor(StateColor sc) {
        m_treeView->setBackgroundStateColor(sc); return *this;
    }
    TreeViewBuilder& setBorderStateColor(StateColor sc) {
        m_treeView->setBorderStateColor(sc); return *this;
    }
    TreeViewBuilder& setBgColor(const SColor& c) {
        m_treeView->setBgColor(c); return *this;
    }
    TreeViewBuilder& setBorderColor(const SColor& c) {
        m_treeView->setBorderColor(c); return *this;
    }
    TreeViewBuilder& setHoverColor(const SColor& c) {
        m_treeView->setHoverColor(c); return *this;
    }
    TreeViewBuilder& setSelectedColor(const SColor& c) {
        m_treeView->setSelectedColor(c); return *this;
    }
    TreeViewBuilder& setTextColor(const SColor& c) {
        m_treeView->setTextColor(c); return *this;
    }
    TreeViewBuilder& setId(int id) {
        m_treeView->setId(id); return *this;
    }

    std::shared_ptr<TreeView> build() {
        m_treeView->create();
        return m_treeView;
    }
};

#endif
