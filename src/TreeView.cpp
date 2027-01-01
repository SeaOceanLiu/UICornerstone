#define NOMINMAX
#include "TreeView.h"
#include "TextDraw.h"
#include "Actor.h"
#include "Texture.h"
#include "PropertyNames.h"
#include "PlatformUtils.h"
#include "UIContext.h"
#include "ThemeStyle.h"
#include "EmbeddedConfig.h"
#include <cmath>
#include "EventQueue.h"
#include "LeadingControlSlot.h"
#include "InlineEditBox.h"
#include "Tooltip.h"
#include "FocusManager.h"
#include <algorithm>
#include <cmath>
#include <cstring>

// P0-62②：节点着色辅助（定义见 Property system 段；draw 先于此定义使用，需前置声明）
static uint8_t nodeStateBit(ControlState s);
static SColor resolveNodeTextColor(TreeNode* nd, StateColor& ctrl, ControlState st);

// CR20261117002：editorAlign 9 值/简称 → 水平分量
static AlignmentMode parseEditorAlign(const char* a) {
    if (!a) return AlignmentMode::AM_MID_LEFT;
    if (_stricmp(a, "center") == 0 || _stricmp(a, "top-center") == 0 ||
        _stricmp(a, "mid-center") == 0 || _stricmp(a, "bottom-center") == 0)
        return AlignmentMode::AM_CENTER;
    if (_stricmp(a, "right") == 0 || _stricmp(a, "top-right") == 0 ||
        _stricmp(a, "mid-right") == 0 || _stricmp(a, "bottom-right") == 0)
        return AlignmentMode::AM_MID_RIGHT;
    return AlignmentMode::AM_MID_LEFT;
}

TreeView::TreeView(Control* parent, const SRect& rect,
                   float xScale, float yScale)
    : ControlImpl(parent, xScale, yScale)
    , m_indentWidth(ConstDef::TREEVIEW_INDENT_WIDTH)
    , m_rowHeight(ConstDef::TREEVIEW_DEFAULT_ROW_HEIGHT)
    , m_arrowGap(16.0f)
    , m_fontName(FontName::HarmonyOS_Sans_SC_Regular)
    , m_fontSize(14)
    , m_font()
{
    m_ctlType = ControlType::TreeView;
    m_textColor.setNormal(ConstDef::TREEVIEW_TEXT_COLOR);   // P0-26：原自有缺省色迁入基类 StateColor
    m_rect = rect;
    setFocusable(true);
    setBorderVisible(true);
    syncStateColor();
}

TreeView::~TreeView() {
    m_editing = false;
    m_editDestroyPending = false;
    if (m_editBox) { removeControl(m_editBox); m_editBox.reset(); }
    for (auto& root : m_rootItems)
        clearNodeRecursive(root);
}

void TreeView::syncStateColor() {
    setBackgroundStateColor(StateColor(m_bgColor, m_bgColor, m_bgColor, m_bgColor));
    setBorderStateColor(StateColor(m_borderColor, m_borderColor, m_borderColor, m_borderColor));
}

void TreeView::clearNodeRecursive(const shared_ptr<TreeNode>& node) {
    shared_ptr<TreeView> self;
    try { self = std::dynamic_pointer_cast<TreeView>(getThis()); } catch (...) {}
    if (m_onClearNode && node->userData && node->userDataOwned)
        m_onClearNode(self, node->userData);
    TreeNodePayload tn = { node->id.c_str(), node->userData };
    fireCCallback(PropertyNames::kEventNodeRemoved, CCallbackData::TreeNode, &tn);
    for (auto& child : node->children)
        clearNodeRecursive(child);
}

static constexpr float kMinScrollbarThickness = 1.0f;

void TreeView::applyScrollbarThickness(float v, bool fromTheme) {
    if (!std::isfinite(v) || v <= 0.0f) return;
    if (fromTheme) { m_scrollbarThicknessThemeSet = true; m_scrollbarThicknessTheme = v; }
    else { m_scrollbarThicknessExplicitSet = true; m_scrollbarThicknessExplicit = v; }
    const float eff = getEffectiveScrollbarThickness();
    if (m_scrollBar) { m_scrollBar->setThickness(eff); }
    if (m_hScrollBar) { m_hScrollBar->setThickness(eff); }
    if (m_isCreated) updateScrollBar();
}

float TreeView::getStoredScrollbarThickness() const {
    if (m_scrollbarThicknessExplicitSet) return m_scrollbarThicknessExplicit;
    if (m_scrollbarThicknessThemeSet) return m_scrollbarThicknessTheme;
    return ConstDef::SCROLLBAR_WIDTH;
}

float TreeView::getEffectiveScrollbarThickness() const {
    const float stored = getStoredScrollbarThickness();
    const float maxV = std::max(kMinScrollbarThickness, std::min(m_rect.width, m_rect.height));
    return std::clamp(stored, kMinScrollbarThickness, maxV);
}

void TreeView::create() {
    if (m_isCreated) return;
    if (GET_CONTEXT == nullptr) return;  // 未挂入实例上下文：延迟创建
    ControlImpl::create();

    if (m_scrollBar) removeControl(m_scrollBar);
    m_scrollBar = ScrollBarBuilder(this,
        {m_rect.width - getEffectiveScrollbarThickness(), 0,
         getEffectiveScrollbarThickness(), m_rect.height},
        ScrollBarOrientation::Vertical, 1.0f, 1.0f)
        .setStepSize(getStride())
        .setPageSize(m_rect.height)
        .setOnPositionChanged([this](shared_ptr<ScrollBar>, float, float, float, float) {
            if (!m_scrollBar) return;
            const float nv = m_scrollBar->getValue();
            if (fabs(nv - m_scrollOffset) <= 0.01f) return;   // setValue 每帧重复通知
            cancelEditForMutation();
            m_scrollOffset = nv;
        })
        .build();
    addControl(m_scrollBar);

    if (m_hScrollBar) removeControl(m_hScrollBar);
    m_hScrollBar = ScrollBarBuilder(this,
        {0, m_rect.height - getEffectiveScrollbarThickness(),
         m_rect.width, getEffectiveScrollbarThickness()},
        ScrollBarOrientation::Horizontal, 1.0f, 1.0f)
        .setStepSize(m_indentWidth)
        .setOnPositionChanged([this](shared_ptr<ScrollBar>, float, float, float, float) {
            if (!m_hScrollBar) return;
            const float nv = m_hScrollBar->getValue();
            if (fabs(nv - m_hScrollOffset) <= 0.01f) return;
            cancelEditForMutation();
            m_hScrollOffset = nv;
        })
        .build();
    addControl(m_hScrollBar);

    auto lockBar = [](std::shared_ptr<ScrollBar>& bar, const char* cls) {
        if (!bar) return;
        auto classes = bar->getThemeClasses();
        classes.push_back(cls);
        bar->setThemeClasses(classes);
    };
    lockBar(m_scrollBar, ScrollBarThemeClass::kTreeView);
    lockBar(m_hScrollBar, ScrollBarThemeClass::kTreeView);
    if (m_scrollBar) {
        m_scrollBar->setOwnerManaged(true);
        m_scrollBar->setOnThicknessRequest([this](float v, bool fromTheme) { applyScrollbarThickness(v, fromTheme); });
    }
    if (m_hScrollBar) {
        m_hScrollBar->setOwnerManaged(true);
        m_hScrollBar->setOnThicknessRequest([this](float v, bool fromTheme) { applyScrollbarThickness(v, fromTheme); });
    }
    ensureFont();
    m_isCreated = true;
    applyEmbeddedConfigs();   // CR20261230002：create 后回放内嵌滚动条部件
}

void TreeView::ensureFont() {
    if (m_font) return;
    TextRenderer* renderer = getTextRenderer();
    if (!renderer) return;
    ResourceProvider* provider = getResourceProvider();
    if (!provider) return;

    auto it = ConstDef::fontFiles.find(m_fontName);
    if (it == ConstDef::fontFiles.end()) return;
    string fontPath = it->second;   // P0-54：统一相对路径约定（与 Label/Actor 一致）
    auto data = provider->readFile(fontPath);
    if (!data || data->empty()) return;

    int scaledSize = static_cast<int>(m_fontSize * getScaleXX());
    m_font = renderer->loadFontFromMemoryWithText(
        data->data(), data->size(), scaledSize, "W");
}

// 逐节点字体：fontSize>0 且与 TreeView 级不同 → 按节点 fontName/fontSize 创建并缓存；
// 否则（未设置/与级相同/加载失败）回退 m_font。节点销毁时缓存由 clearItems/setItems/removeNode 清理
SharedFont TreeView::getNodeFont(const shared_ptr<TreeNode>& node) {
    if (!node) return m_font;
    // P0-63④：fontSize<=0 时以控件级字号驱动逐节点字体（仅设字体名也生效；字号随控件级）
    const int effSize = node->fontSize > 0 ? node->fontSize : static_cast<int>(m_fontSize);
    if (node->fontName == m_fontName && effSize == static_cast<int>(m_fontSize)) return m_font;
    auto it = m_nodeFonts.find(node.get());
    if (it != m_nodeFonts.end()) return it->second;

    TextRenderer* renderer = getTextRenderer();
    ResourceProvider* provider = getResourceProvider();
    if (!renderer || !provider) return m_font;
    auto fit = ConstDef::fontFiles.find(node->fontName);
    if (fit == ConstDef::fontFiles.end()) return m_font;
    string fontPath = fit->second;   // P0-54：统一相对路径约定（与 Label/Actor 一致）
    auto data = provider->readFile(fontPath);
    if (!data || data->empty()) return m_font;

    int scaledSize = static_cast<int>(effSize * getScaleXX());
    SharedFont f = renderer->loadFontFromMemoryWithText(
        data->data(), data->size(), scaledSize, "W");
    m_nodeFonts[node.get()] = f;
    return f;
}

// 行控件挂/摘同步（rebuildFlatRows 内调用）：遍历当前 flatRows 收集 leadingControl
// 挂树并登记；对已摘除节点（收起/删除/替换）的控件 removeControl 并移出登记
void TreeView::syncRowControls() {
    vector<shared_ptr<Control>> keep;
    keep.reserve(m_flatRows.size() * 2);
    auto pushUnique = [&](const shared_ptr<Control>& c) {
        if (!c) return;
        for (auto& k : keep)
            if (k.get() == c.get()) {
                static bool logged = false;
                if (!logged) { Platform::Log("TreeView: control reused by multiple nodes; first attachment wins"); logged = true; }
                return;
            }
        keep.push_back(c);
    };
    for (auto& row : m_flatRows) {
        pushUnique(row.node->leadingControl);
        pushUnique(row.node->editorControl);
    }

    for (auto& c : m_rowControls) {
        bool still = false;
        for (auto& k : keep)
            if (k.get() == c.get()) { still = true; break; }
        if (!still) removeControl(c);
    }
    for (auto& k : keep) {
        bool exists = false;
        for (auto& c : m_rowControls)
            if (c.get() == k.get()) { exists = true; break; }
        if (!exists) addControl(k);
    }
    m_rowControls = std::move(keep);
}

// CR20261117002：逐行几何（逻辑坐标）
float TreeView::effectiveRowHeight(const shared_ptr<TreeNode>& node) const {
    float h = (node && node->rowHeight > 0.0f) ? node->rowHeight : m_rowHeight;
    return std::max(1.0f, h);
}

// CR20261127005：统一行标签几何（labelX/leading 槽/可用宽）。
TreeView::TreeRowLabelGeom TreeView::rowLabelGeom(int row, float scaleX, float scaleY) {
    TreeRowLabelGeom g;
    if (row < 0 || row >= (int)m_flatRows.size()) return g;
    const auto& flat = m_flatRows[row];
    g.labelX = LEFT_PADDING + flat.depth * m_indentWidth + m_arrowGap;
    if (flat.node && flat.node->leadingControl) {
        auto& lc = flat.node->leadingControl;
        float ratio = 1.0f;
        if (auto* actor = dynamic_cast<Actor*>(lc.get())) {
            Texture* tex = actor->getTexture();
            if (tex && tex->height() > 0) ratio = (float)tex->width() / tex->height();
        }
        if (ratio == 1.0f) {
            float ow = lc->getRect().width, oh = lc->getRect().height;
            if (oh > 0 && ow > 0) ratio = ow / oh;
        }
        SharedFont nf = getNodeFont(flat.node);
        float fontH = 0.0f;
        if (nf) {
            TextRenderer* r = getTextRenderer();
            if (r) fontH = (float)r->getFontHeight(nf.get()) / std::max(0.01f, scaleY);
        }
        g.slotH = (fontH > 0.0f) ? fontH : m_rowHeight;
        g.slotW = g.slotH * ratio;
        g.labelX += g.slotW + flat.node->leadingGap;
    }
    if (m_labelWidth > 0.0f) {
        g.columnRight = m_maxLabelStart + m_labelWidth;
        g.availableW = std::max(0.0f, g.columnRight - g.labelX);
    } else {
        // 保守预留竖滚动条，避免行高↔滚动条循环
        g.columnRight = std::max(0.0f, m_rect.width - getEffectiveScrollbarThickness());
        g.availableW = std::max(0.0f, g.columnRight - g.labelX - RIGHT_GAP);
    }
    return g;
}

// CR20261127005：换行缓存（text/availableW/字体/maxLines 不变时复用）。
const TreeView::NodeWrapCache& TreeView::wrapMetricsFor(int row, float availableW,
                                                        float scaleX, float scaleY) {
    static NodeWrapCache empty;
    if (row < 0 || row >= (int)m_flatRows.size()) return empty;
    auto node = m_flatRows[row].node;
    if (!node) return empty;
    SharedFont font = getNodeFont(node);
    FontName fn = node->fontSize > 0 ? node->fontName : m_fontName;
    int fs = node->fontSize > 0 ? node->fontSize : m_fontSize;
    auto it = m_wrapCache.find(node.get());
    if (it != m_wrapCache.end()) {
        const auto& c = it->second;
        if (c.text == node->label && std::fabs(c.availableW - availableW) < 0.01f &&
            c.fontName == fn && c.fontSize == fs && c.maxLines == m_labelWrapMaxLines)
            return c;
    }
    NodeWrapCache c;
    c.text = node->label;
    c.availableW = availableW;
    c.fontName = fn;
    c.fontSize = fs;
    c.maxLines = m_labelWrapMaxLines;
    TextRenderer* renderer = getTextRenderer();
    auto measure = [&](const std::string& s) -> float {
        if (!renderer || !font) return 0.0f;
        return renderer->measureText(font.get(), s).width / std::max(0.01f, scaleX);
    };
    c.lines = wrapTextLines(node->label, availableW, measure);
    float lineH = (renderer && font) ? (float)renderer->getFontHeight(font.get()) / std::max(0.01f, scaleY)
                                     : (float)fs;
    c.lineHeight = std::max(1.0f, lineH);
    if (m_labelWrapMaxLines > 0 && (int)c.lines.size() > m_labelWrapMaxLines) {
        c.lines.resize((size_t)m_labelWrapMaxLines);
        if (!c.lines.empty()) {
            std::string& last = c.lines.back();
            last = ::truncateText(last, availableW, measure);
            if (last.empty() && availableW > 0.0f) last = "...";
        }
        c.truncatedByMaxLines = true;
    }
    auto [ins, _] = m_wrapCache.emplace(node.get(), std::move(c));
    return ins->second;
}

int TreeView::effectiveLineCount(int row, float availableW, float scaleX, float scaleY) {
    if (!m_labelWrap) return 1;
    return (int)wrapMetricsFor(row, availableW, scaleX, scaleY).lines.size();
}
float TreeView::rowSlotHeight(int row) const {
    if (row < 0 || row >= (int)m_rowHeights.size()) return 0.0f;
    return m_rowHeights[row] + ((row == (int)m_rowHeights.size() - 1) ? 0.0f : m_lineSpacing);
}
void TreeView::rebuildRowMetrics() {
    m_rowTops.clear();
    m_rowHeights.clear();
    m_maxLabelStart = 0.0f;
    const float sx = getScaleXX();
    const float sy = getScaleYY();

    // pass 1：先确定全局 maxLabelStart（固定 label-width 的 columnRight 依赖它）
    for (int i = 0; i < (int)m_flatRows.size(); ++i) {
        auto g = rowLabelGeom(i, sx, sy);
        m_maxLabelStart = std::max(m_maxLabelStart, g.labelX);
    }

    float top = 0.0f;
    for (int i = 0; i < (int)m_flatRows.size(); ++i) {
        auto g = rowLabelGeom(i, sx, sy);
        float h = effectiveRowHeight(m_flatRows[i].node);
        if (m_labelWrap) {
            const auto& wm = wrapMetricsFor(i, g.availableW, sx, sy);
            int n = std::max(1, (int)wm.lines.size());
            // CR20261128002：仅多行应用上下留白；单行不因 wrap 变松。
            float padTerm = (n > 1) ? (2.0f * m_labelWrapPadY) : 0.0f;
            float textH = n * wm.lineHeight + (n - 1) * m_labelWrapLineGap + padTerm;
            h = std::max(h, textH);
        }
        m_rowTops.push_back(top);
        m_rowHeights.push_back(h);
        top += h + m_lineSpacing;
    }
    m_contentHeight = m_flatRows.empty() ? 0.0f : std::max(0.0f, top - m_lineSpacing);
}
int TreeView::firstVisibleRow(float scrollOffset) const {
    if (m_rowTops.empty()) return -1;
    auto it = std::upper_bound(m_rowTops.begin(), m_rowTops.end(), scrollOffset);
    if (it == m_rowTops.begin()) return 0;
    int cand = (int)(it - m_rowTops.begin()) - 1;
    if (scrollOffset < m_rowTops[cand] + rowSlotHeight(cand)) return cand;
    int next = cand + 1;
    return next < (int)m_rowTops.size() ? next : (int)m_rowTops.size() - 1;
}
int TreeView::rowAtOffset(float contentY) const {
    if (m_rowTops.empty() || contentY < 0.0f) return -1;
    auto it = std::upper_bound(m_rowTops.begin(), m_rowTops.end(), contentY);
    if (it == m_rowTops.begin()) return -1;
    int i = (int)(it - m_rowTops.begin()) - 1;
    if (contentY < m_rowTops[i] + rowSlotHeight(i)) return i;
    return -1;
}
float TreeView::editorColumnX() const {
    return m_maxLabelStart + m_labelWidth;   // 标签文本列末尾（逻辑）
}

void TreeView::layoutRowEditor(int row, const SRect& cr, float rowDeviceTop,
                               float scaleX, float scaleY) {
    if (row < 0 || row >= (int)m_flatRows.size()) return;
    auto node = m_flatRows[row].node;
    if (!node || !node->editorControl) return;

    auto geom = rowLabelGeom(row, scaleX, scaleY);
    float labelX = geom.labelX;

    float labelW = 0.0f;
    if (m_labelWidth <= 0.0f) {
        if (m_labelWrap) {
            const auto& wm = wrapMetricsFor(row, geom.availableW, scaleX, scaleY);
            SharedFont f = getNodeFont(node);
            TextRenderer* r = getTextRenderer();
            for (const auto& line : wm.lines) {
                if (r && f) labelW = std::max(labelW, r->measureText(f.get(), line).width / std::max(0.01f, scaleX));
            }
        } else {
            SharedFont f = getNodeFont(node);
            if (f) {
                SSize sz = getTextRenderer()->measureText(f.get(), node->label);
                labelW = sz.width / std::max(0.01f, scaleX);
            }
        }
    }
    float columnEnd = (m_labelWidth > 0.0f) ? editorColumnX() : (labelX + labelW);
    float editorX = columnEnd + node->editorGap;
    float avail = cr.width / std::max(0.01f, scaleX) - editorX - RIGHT_GAP;
    avail = std::max(0.0f, avail);

    float w = (node->editorWidth > 0.0f) ? std::min(node->editorWidth, avail) : avail;
    float rowH = m_rowHeights[row];
    float h = node->editorControl->getRect().height;
    h = (h > 0.0f) ? std::min(h, rowH) : rowH;
    if (w <= 0.0f || h <= 0.0f) return;

    float alignOff = 0.0f;
    if (node->editorWidth > 0.0f) {
        if (node->editorAlign == AlignmentMode::AM_MID_RIGHT ||
            node->editorAlign == AlignmentMode::AM_TOP_RIGHT ||
            node->editorAlign == AlignmentMode::AM_BOTTOM_RIGHT)
            alignOff = avail - w;
        else if (node->editorAlign == AlignmentMode::AM_CENTER ||
                 node->editorAlign == AlignmentMode::AM_TOP_CENTER ||
                 node->editorAlign == AlignmentMode::AM_BOTTOM_CENTER)
            alignOff = (avail - w) * 0.5f;
    }

    float localLeft = editorX + alignOff - m_hScrollOffset;
    float localTop = (m_rowTops[row] - m_scrollOffset) + (rowH - h) * 0.5f;
    node->editorControl->setRect(SRect(localLeft, localTop, w, h));
}

void TreeView::setFont(FontName fontName) {
    if (m_fontName == fontName && m_font) return;
    m_fontName = fontName;
    m_font.reset();
    m_nodeFonts.clear();  // 逐节点字体缓存随级字体失效
    clearWrapCache();     // CR20261127005：字体变化使换行失效
    if (m_isCreated) ensureFont();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setFontSize(int size) {
    if (m_fontSize == size) return;
    m_fontSize = size;
    m_font.reset();
    m_nodeFonts.clear();  // 逐节点字体缓存随级字体失效
    clearWrapCache();     // CR20261127005：字号变化使换行失效
    if (m_isCreated) ensureFont();
    rebuildRowMetrics();
    updateScrollBar();
}

// 父链缩放变更时重建字体（保持 setFontSize 语义：字号随复合缩放）
void TreeView::refreshScaleWith(float parentXX, float parentYY){
    cancelEditForMutation();
    float oldScaleX = getScaleXX();
    float oldScaleY = getScaleYY();
    ControlImpl::refreshScaleWith(parentXX, parentYY);
    if (oldScaleX != getScaleXX() || oldScaleY != getScaleYY()) {
        m_font.reset();
        m_nodeFonts.clear();  // 逐节点字体缓存随缩放失效
        clearWrapCache();     // CR20261127005：DPI/缩放变化使换行失效
        if (m_isCreated) ensureFont();
        rebuildRowMetrics();
        updateScrollBar();
    }
}

void TreeView::setBgColor(const SColor& c) {
    m_bgColor = c;
    syncStateColor();
}

void TreeView::setBorderColor(const SColor& c) {
    m_borderColor = c;
    syncStateColor();
}

void TreeView::draw() {
    cleanupPendingEdit();
    if (!m_visible) return;
    auto* dev = getRenderDevice();
    if (!dev) return;

    beforeDraw();

    updateScrollBar();

    float scaleX = getScaleXX();
    float scaleY = getScaleYY();
    float hSb = (m_hScrollBar && m_hScrollBar->getVisible()) ? getEffectiveScrollbarThickness() * scaleX : 0;
    float vSb = (m_scrollBar && m_scrollBar->getVisible()) ? getEffectiveScrollbarThickness() * scaleX : 0;

    SRect cr = m_frameDrawRect;
    cr.width -= vSb;
    cr.height -= hSb;
    dev->pushClipRect(cr);

    if (!m_flatRows.empty()) {
        int firstVisible = firstVisibleRow(m_scrollOffset);
        if (firstVisible < 0) firstVisible = 0;
        float leftX = cr.left - m_hScrollOffset * scaleX;
        TextRenderer* renderer = getTextRenderer();

        int fontHeight = 0;
        if (renderer && m_font)
            fontHeight = renderer->getFontHeight(m_font.get());

        for (int i = firstVisible; i < (int)m_flatRows.size(); i++) {
            // CR20261117002 B6：逻辑坐标 → 设备坐标
            float y = cr.top + (m_rowTops[i] - m_scrollOffset) * scaleY;
            float scaledRowH = m_rowHeights[i] * scaleY;
            float scaledSlotH = rowSlotHeight(i) * scaleY;   // CR B11：背景/命中同槽高
            if (y > cr.bottom()) break;

            float rowLeft = cr.left;
            float rowWidth = m_rect.width * scaleX - m_hScrollOffset * scaleX;
            if (rowLeft + rowWidth < cr.left) continue;

            auto& rowNode = m_flatRows[i].node;
            const ControlState rowSt = rowNode->disabled ? ControlState::Disabled
                                     : (i == m_pressedRow) ? ControlState::Pressed
                                     : (i == m_hoveredRow) ? ControlState::Hover
                                                           : ControlState::Normal;
            // P0-64①/P0-65②：背景绘制链（bgMask 位命中态填充；hover 显式解耦；selected 叠加）
            {
                const ControlState bgSt = (i == m_selectedRow) ? ControlState::Normal : rowSt;
                const bool bgHit = rowNode->hasBgStyle
                    && (rowNode->bgMask == 0 || (rowNode->bgMask & nodeStateBit(bgSt)));
                const bool hoverExplicit = (rowSt == ControlState::Hover)
                    && rowNode->hasHoverBg && (i != m_selectedRow);   // selected 优先（P0-64③ 同口径）
                if (bgHit) {
                    dev->setDrawColor(ControlImpl::resolveStateColor(rowNode->bgColor, bgSt));
                    dev->fillRect({cr.left, y, cr.width, scaledSlotH});
                } else if (i == m_selectedRow) {
                    dev->setDrawColor(m_selectedColor);
                    dev->fillRect({cr.left, y, cr.width, scaledSlotH});
                } else if (i == m_hoveredRow && !rowNode->hasHoverBg) {
                    dev->setDrawColor(m_hoverColor);
                    dev->fillRect({cr.left, y, cr.width, scaledSlotH});
                }
                if (hoverExplicit) {   // 显式 hover 优先（覆盖 base/既有链）
                    dev->setDrawColor(rowNode->bgColor.getHover());
                    dev->fillRect({cr.left, y, cr.width, scaledSlotH});
                }
                if (!rowNode->disabled) {   // 叠加 tint（hover 显式/掩码豁免；selected 恒叠加）
                    const SColor* tint = nullptr;
                    if (i == m_selectedRow) tint = &m_selectedColor;
                    else if (rowSt == ControlState::Hover && !hoverExplicit && !(rowNode->bgMask & 2)) tint = &m_hoverColor;
                    else if (rowSt == ControlState::Pressed && !(rowNode->bgMask & 4)) tint = &m_hoverColor;
                    if (tint) {
                        dev->setDrawColor(SColor(tint->red(), tint->green(), tint->blue(),
                                                 ConstDef::LIST_HIGHLIGHT_OVERLAY_ALPHA));
                        dev->fillRect({cr.left, y, cr.width, scaledSlotH});
                    }
                }
            }
            if (rowNode->borderVisible) {   // P0-62②：边框独立稀疏
                dev->setDrawColor(ControlImpl::resolveStateColor(rowNode->borderColor, rowSt));
                dev->drawRect(SRect(cr.left, y, cr.width, scaledSlotH));
            }

            auto geom = rowLabelGeom(i, scaleX, scaleY);
            float arrowX = leftX + LEFT_PADDING * scaleX + m_flatRows[i].depth * m_indentWidth * scaleX;
            float labelX = cr.left + geom.labelX * scaleX - m_hScrollOffset * scaleX;

            SharedFont nodeFont = getNodeFont(m_flatRows[i].node);
            int fontH = (renderer && nodeFont) ? renderer->getFontHeight(nodeFont.get()) : 0;

            // CR20261127005：换行行/文本块几何
            const std::vector<std::string>* lines = nullptr;
            NodeWrapCache oneLine;
            if (m_labelWrap) {
                lines = &wrapMetricsFor(i, geom.availableW, scaleX, scaleY).lines;
            } else {
                oneLine.lines.push_back(m_flatRows[i].node->label);
                oneLine.lineHeight = (fontH > 0) ? (float)fontH / std::max(0.01f, scaleY)
                                                 : std::max(1.0f, m_rowHeights[i]);
                lines = &oneLine.lines;
            }
            const float lineH = (m_labelWrap && lines) ? wrapMetricsFor(i, geom.availableW, scaleX, scaleY).lineHeight
                                                       : ((fontH > 0) ? (float)fontH / std::max(0.01f, scaleY)
                                                                      : std::max(1.0f, m_rowHeights[i]));
            const int lineCount = lines ? (int)lines->size() : 0;
            const float blockH = (lineCount > 0)
                ? lineCount * lineH + (lineCount - 1) * m_labelWrapLineGap : 0.0f;
            const float blockTop = y + (scaledRowH - blockH * scaleY) * 0.5f;
            const float firstLineH = m_labelWrap ? lineH : m_rowHeights[i];

            if (!m_flatRows[i].node->children.empty())
                drawArrow(dev, arrowX, m_labelWrap ? blockTop : y,
                          m_flatRows[i].node->expanded, firstLineH);

            // 行前置控件（TreeView 增强）：高自适应行高，宽按原始宽高比等比缩放；
            // rect 必须为局部坐标（绝对坐标会经 getDrawRect 二次叠加父偏移 = 双重偏移）
            float textX = labelX;
            if (m_flatRows[i].node->leadingControl) {
                auto& lc = m_flatRows[i].node->leadingControl;
                float slotH = geom.slotH;
                float slotW = geom.slotW;
                // 槽起点 = 文本起点向左让出槽宽+gap；wrap 时按首行带对齐
                float slotStartX = labelX - (slotW + m_flatRows[i].node->leadingGap) * scaleX;
                SRect r;
                r.left = (slotStartX - cr.left) / scaleX;
                float slotTopPx = (m_labelWrap ? blockTop : y) + (firstLineH * scaleY - slotH * scaleY)
                                  * LeadingControlSlot::verticalFactor(m_flatRows[i].node->leadingAlign);
                r.top = (slotTopPx - cr.top) / scaleY;
                r.width = slotW;
                r.height = slotH;
                lc->setRect(r);
                lc->draw();
            }

            if (renderer && nodeFont && lineCount > 0) {
                auto& nd = m_flatRows[i].node;
                // CR20261117002 B7：固定标签列裁剪（设备坐标）
                const bool clipLabel = m_labelWidth > 0.0f;
                if (clipLabel) {
                    float clipW = std::max(0.0f, m_maxLabelStart + m_labelWidth - m_hScrollOffset) * scaleX;
                    dev->pushClipRect(SRect(cr.left, y, clipW, scaledRowH));
                }
                const SColor textColor = resolveNodeTextColor(nd.get(), m_textColor, rowSt);
                const SColor shadowColor = ControlImpl::resolveStateColor(nd->textShadowColor, rowSt);
                for (int li = 0; li < lineCount; ++li) {
                    float textY = (m_labelWrap ? (blockTop + li * (lineH + m_labelWrapLineGap) * scaleY)
                                               : y + (scaledRowH - fontH) * 0.5f);
                    TextDraw::withShadow(renderer, nodeFont.get(), (*lines)[li],
                                         textX, textY,
                                         textX + nd->shadowOffsetX * scaleX, textY + nd->shadowOffsetY * scaleY,
                                         textColor, nd->shadowEnabled, shadowColor);
                }
                if (clipLabel) dev->popClipRect();
            }

            // CR20261127004：TreeView 水平截断 / max-lines 超限 → Tooltip 候选
            if (m_context && m_context->tooltip && renderer && nodeFont && lineCount > 0 && !m_flatRows[i].node->label.empty()) {
                bool truncated = false;
                if (m_labelWrap) {
                    truncated = wrapMetricsFor(i, geom.availableW, scaleX, scaleY).truncatedByMaxLines;
                } else {
                    float textW = (float)renderer->measureText(nodeFont.get(), m_flatRows[i].node->label).width
                                  / std::max(0.01f, scaleX);
                    truncated = textW > geom.availableW + 0.01f;
                }
                if (truncated) {
                    float textW = 0.0f;
                    if (m_labelWrap) {
                        const auto& wm = wrapMetricsFor(i, geom.availableW, scaleX, scaleY);
                        for (const auto& line : wm.lines)
                            textW = std::max(textW, (float)renderer->measureText(nodeFont.get(), line).width / std::max(0.01f, scaleX));
                    } else {
                        textW = (float)renderer->measureText(nodeFont.get(), m_flatRows[i].node->label).width
                                / std::max(0.01f, scaleX);
                    }
                    SRect cand{textX, blockTop, std::min(textW, geom.availableW) * scaleX,
                               std::max(1.0f, blockH * scaleY)};
                    m_context->tooltip->addCandidate(this, "row:" + m_flatRows[i].node->id,
                                                 m_flatRows[i].node->label, cand);
                }
            }

            // CR20261117002：行内编辑器槽（在树裁剪区内；与标签/leading 同帧单次绘制）
            if (m_flatRows[i].node->editorControl) {
                layoutRowEditor(i, cr, y, scaleX, scaleY);
                m_flatRows[i].node->editorControl->draw();
            }
        }
    }

    dev->popClipRect();

    for (auto& child : m_children) {
        // 行控件已在行循环内（clip 区内）绘制，此处跳过防同帧重复绘制
        bool isRowControl = false;
        for (auto& rc : m_rowControls)
            if (rc.get() == child.get()) { isRowControl = true; break; }
        if (isRowControl) continue;
        child->draw();
    }

    afterDraw();
}

void TreeView::drawArrow(RenderDevice* dev, float x, float y, bool expanded, float rowHeight) {
    float scale = getScaleYY();
    float cx = x + 6 * scale;
    float cy = y + rowHeight * scale / 2.0f;
    float size = 5.0f * scale;

    dev->setDrawColor(m_textColor.getNormal());
    if (expanded) {
        dev->drawTriangle(
            cx - size, cy - size * 0.577f,
            cx + size, cy - size * 0.577f,
            cx,        cy + size * 0.577f * 2,
            m_textColor.getNormal());
    } else {
        dev->drawTriangle(
            cx - size * 0.577f, cy - size,
            cx - size * 0.577f, cy + size,
            cx + size * 0.577f * 2, cy,
            m_textColor.getNormal());
    }
}

bool TreeView::handleEvent(shared_ptr<Event> event) {
    cleanupPendingEdit();
    if (!m_enable || !m_visible) return false;
    if (m_editing && m_editBox && m_editBox->handleEvent(event)) return true;

    if (event->m_type == EventType::KeyDown && getFocused()) {
        KeyCode kc = event->keyEvent.keycode;
        switch (kc) {
        case KeyCode::Up:
            if (m_selectedRow > 0) {
                selectNode(m_flatRows[m_selectedRow - 1].node->id);
            } else if (m_cycleNavigation && !m_flatRows.empty()) {
                selectNode(m_flatRows.back().node->id);
            }
            return true;

        case KeyCode::Down:
            if (m_selectedRow >= 0 && m_selectedRow < (int)m_flatRows.size() - 1) {
                selectNode(m_flatRows[m_selectedRow + 1].node->id);
            } else if (m_cycleNavigation && !m_flatRows.empty()) {
                selectNode(m_flatRows[0].node->id);
            }
            return true;

        case KeyCode::Left:
            if (m_selectedRow >= 0) {
                auto& node = m_flatRows[m_selectedRow].node;
                if (node->expanded)
                    collapseNode(node->id);
            }
            return true;

        case KeyCode::Right:
            if (m_selectedRow >= 0) {
                auto& node = m_flatRows[m_selectedRow].node;
                if (!node->children.empty() && !node->expanded)
                    expandNode(node->id);
            }
            return true;

        case KeyCode::PageUp: {
            if (m_flatRows.empty()) return true;
            if (m_selectedRow < 0) { selectNode(m_flatRows[0].node->id); return true; }
            float pageY = std::max(0.0f, m_rowTops[m_selectedRow] - m_rect.height + 1.0f);
            int target = rowAtOffset(pageY);
            if (target < 0) target = 0;
            selectNode(m_flatRows[target].node->id);
            return true;
        }

        case KeyCode::PageDown: {
            if (m_flatRows.empty()) return true;
            if (m_selectedRow < 0) { selectNode(m_flatRows[0].node->id); return true; }
            float pageY = m_rowTops[m_selectedRow] + m_rect.height - 1.0f;
            int target = rowAtOffset(pageY);
            if (target < 0) target = (int)m_flatRows.size() - 1;
            selectNode(m_flatRows[target].node->id);
            return true;
        }

        case KeyCode::Home:
            if (!m_flatRows.empty())
                selectNode(m_flatRows[0].node->id);
            return true;

        case KeyCode::End:
            if (!m_flatRows.empty())
                selectNode(m_flatRows.back().node->id);
            return true;

        default:
            break;
        }
    }

    if (event->m_type == EventType::MouseDown &&
        event->mouseButton.button == MouseButton::Left) {
        if (!isContainsPoint(event->mouseButton.x, event->mouseButton.y))
            return false;
        if (!getFocused()) setFocused(true);

        for (auto sb : {m_hScrollBar, m_scrollBar}) {
            if (sb && sb->getVisible() &&
                sb->isContainsPoint(event->mouseButton.x, event->mouseButton.y)) {
                return sb->handleEvent(event);
            }
        }

        // P0-107：内容区命中（与 C ABI TreeViewGetNodeAt 共用同一 helper）
        int row = hitTestRowInContent(event->mouseButton.x, event->mouseButton.y);
        if (row >= 0) {
            // CR20261119001：编辑器优先于箭头/行选中（正常布局不重叠；重叠时编辑器胜出）。
            // 编辑器是 TreeView 子控件；命中后必须在本控件内派发，不能返回 false 依赖父容器。
            if (m_flatRows[row].node->editorControl &&
                m_flatRows[row].node->editorControl->isContainsPoint(
                    event->mouseButton.x, event->mouseButton.y)) {
                ControlImpl::handleEvent(event);
                return true;   // 不选中行/不展开，事件已消费
            }
            m_pressedRow = row;   // P032：item pressed 态
            if (hitTestArrow(row, event->mouseButton.x)) {
                toggleExpand(m_flatRows[row].node->id);
                return true;
            }
            // TreeView 增强：点击行前置控件 → 选中该行 + 派发子控件事件
            if (m_flatRows[row].node->leadingControl &&
                m_flatRows[row].node->leadingControl->isContainsPoint(
                    event->mouseButton.x, event->mouseButton.y)) {
                selectNode(m_flatRows[row].node->id);
                ControlImpl::handleEvent(event);
                return true;
            }
            selectNode(m_flatRows[row].node->id);
            return true;
        }
    }

    if (event->m_type == EventType::MouseMove) {
        if (isContainsPoint(event->mousePos.x, event->mousePos.y)) {
            m_hoveredRow = hitTestRow(event->mousePos.x, event->mousePos.y);
        } else {
            m_hoveredRow = -1;
        }
    }

    if (event->m_type == EventType::MouseUp && event->mouseButton.button == MouseButton::Left) {
        m_pressedRow = -1;   // P032：抬起清除 item pressed
        if (m_labelEditing && !m_editing && isContainsPoint(event->mouseButton.x, event->mouseButton.y)) {
            const int row = hitTestRowInContent(event->mouseButton.x, event->mouseButton.y);
            if (row >= 0 && !hitTestArrow(row, event->mouseButton.x)) {
                auto& node = m_flatRows[row].node;
                const bool overLeading = node->leadingControl &&
                    node->leadingControl->isContainsPoint(event->mouseButton.x, event->mouseButton.y);
                const bool overEditor = node->editorControl &&
                    node->editorControl->isContainsPoint(event->mouseButton.x, event->mouseButton.y);
                if (!overLeading && !overEditor) {
                    SRect lr; bool vis = false;
                    if (nodeLabelRect(node->id, lr, vis) && vis) {
                        const SRect dr = getDrawRect();
                        const float sx = getScaleXX() != 0.f ? getScaleXX() : 1.f;
                        const float sy = getScaleYY() != 0.f ? getScaleYY() : 1.f;
                        const float lx = (event->mouseButton.x - dr.left) / sx;
                        const float ly = (event->mouseButton.y - dr.top) / sy;
                        if (lr.contains(lx, ly)) {
                            const uint64_t now = Platform::GetTicks();
                            const float dx = event->mouseButton.x - m_lastClickX;
                            const float dy = event->mouseButton.y - m_lastClickY;
                            if (node->id == m_lastClickId && (now - m_lastClickTick) <= 450 &&
                                fabs(dx) <= 4.f && fabs(dy) <= 4.f) {
                                beginEditNode(node->id);
                                m_lastClickTick = 0;
                                m_lastClickId.clear();
                            } else {
                                m_lastClickTick = now;
                                m_lastClickX = event->mouseButton.x;
                                m_lastClickY = event->mouseButton.y;
                                m_lastClickId = node->id;
                            }
                        }
                    }
                }
            }
        }
    }

    if (event->m_type == EventType::MouseWheel) {
        if (!isContainsPoint(event->mouseWheel.x, event->mouseWheel.y))
            return false;

        // 无滚动余量（纵向与横向均无）：透传给容器，不空转消费
        float vMax = (m_scrollBar && m_scrollBar->getVisible()) ? m_scrollBar->getMaxValue() : 0.f;
        float hMax = (m_hScrollBar && m_hScrollBar->getVisible()) ? m_hScrollBar->getMaxValue() : 0.f;
        if (vMax <= 0.f && hMax <= 0.f) return false;
        cancelEditForMutation();

        if (event->mouseWheel.scrollY != 0 && m_scrollBar) {
            float step = getStride() * ConstDef::TREEVIEW_SCROLL_STEP_LINES;
            float newOffset = m_scrollOffset - event->mouseWheel.scrollY * step;
            m_scrollOffset = max(0.0f, newOffset);
            m_scrollBar->setValue(m_scrollOffset);
        }
        if (event->mouseWheel.scrollX != 0 && m_hScrollBar) {
            float step = m_indentWidth;
            float newOffset = m_hScrollOffset - event->mouseWheel.scrollX * step;
            m_hScrollOffset = max(0.0f, newOffset);
            m_hScrollBar->setValue(m_hScrollOffset);
        }
        return true;
    }

    for (auto sb : {m_hScrollBar, m_scrollBar}) {
        if (sb && sb->getVisible()) {
            if (event->m_type == EventType::MouseDown ||
                event->m_type == EventType::MouseUp ||
                event->m_type == EventType::MouseMove) {
                if (sb->handleEvent(event)) return true;
            }
        }
    }

    return ControlImpl::handleEvent(event);
}

int TreeView::hitTestRow(float mx, float my) {
    (void)mx;
    // CR20261117002：逐行几何 + 逻辑坐标
    float relY = (my - getDrawRect().top) / std::max(0.01f, getScaleYY()) + m_scrollOffset;
    return rowAtOffset(relY);
}

// P0-107：内容区（扣除滚动条，与绘制裁剪区 cr 同口径）内的行命中（窗口坐标）。
// 供 MouseDown 与 C ABI TreeViewGetNodeAt 共用，避免坐标/边界口径漂移。
int TreeView::hitTestRowInContent(float mx, float my) {
    SRect dr = getDrawRect();
    float sx = getScaleXX();
    if (sx == 0.0f) sx = 1.0f;
    float hSb = (m_hScrollBar && m_hScrollBar->getVisible()) ? getEffectiveScrollbarThickness() * sx : 0.0f;
    float vSb = (m_scrollBar && m_scrollBar->getVisible()) ? getEffectiveScrollbarThickness() * sx : 0.0f;
    SRect cr(dr.left, dr.top, dr.width - vSb, dr.height - hSb);
    if (mx < cr.left || mx >= cr.left + cr.width || my < cr.top || my >= cr.top + cr.height)
        return -1;
    return hitTestRow(mx, my);
}

bool TreeView::hitTestArrow(int row, float mx) {
    if (row < 0 || row >= (int)m_flatRows.size()) return false;
    auto& flat = m_flatRows[row];
    if (flat.node->children.empty()) return false;

    float scale = getScaleXX();
    float arrowX = m_frameDrawRect.left - m_hScrollOffset * scale + LEFT_PADDING * scale + flat.depth * m_indentWidth * scale;
    return mx >= arrowX && mx <= arrowX + m_arrowGap * scale;
}

std::shared_ptr<TreeNode> TreeView::getNodeAtRow(int row) const {
    if (row < 0 || row >= (int)m_flatRows.size()) return nullptr;
    return m_flatRows[row].node;
}

std::string TreeView::getParentId(const std::string& id) {
    std::function<std::string(const std::vector<std::shared_ptr<TreeNode>>&, const std::string&)> scan =
        [&](const std::vector<std::shared_ptr<TreeNode>>& list, const std::string& parentId) -> std::string {
        for (auto& n : list) {
            if (n->id == id) return parentId;
            std::string r = scan(n->children, n->id);
            if (!r.empty()) return r;
        }
        return std::string();
    };
    return scan(m_rootItems, std::string());
}

int TreeView::getChildIndex(const std::string& id) {
    std::function<int(const std::vector<std::shared_ptr<TreeNode>>&)> scan =
        [&](const std::vector<std::shared_ptr<TreeNode>>& list) -> int {
        for (int i = 0; i < (int)list.size(); ++i) {
            if (list[i]->id == id) return i;
            int r = scan(list[i]->children);
            if (r >= 0) return r;
        }
        return -1;
    };
    return scan(m_rootItems);
}

bool TreeView::moveNode(const std::string& id, const std::string& newParentId, int index) {
    cancelEditForMutation();
    if (id.empty()) return false;
    auto node = findNodeById(id);
    if (!node) return false;
    if (!newParentId.empty() && newParentId == id) return false;
    // 目标父不能是自身后代
    if (!newParentId.empty()) {
        std::function<bool(const std::shared_ptr<TreeNode>&)> contains =
            [&](const std::shared_ptr<TreeNode>& n) -> bool {
            if (n->id == newParentId) return true;
            for (auto& c : n->children) if (contains(c)) return true;
            return false;
        };
        if (contains(node)) return false;
    }
    // 定位目标容器（先校验后摘除，失败无副作用）
    std::vector<std::shared_ptr<TreeNode>>* dst = nullptr;
    if (newParentId.empty()) {
        dst = &m_rootItems;
    } else {
        auto parent = findNodeById(newParentId);
        if (!parent) return false;
        dst = &parent->children;
    }
    std::function<bool(std::vector<std::shared_ptr<TreeNode>>&)> detach =
        [&](std::vector<std::shared_ptr<TreeNode>>& list) -> bool {
        for (auto it = list.begin(); it != list.end(); ++it) {
            if ((*it)->id == id) { list.erase(it); return true; }
            if (detach((*it)->children)) return true;
        }
        return false;
    };
    if (!detach(m_rootItems)) return false;
    if (index < 0 || index > (int)dst->size()) index = (int)dst->size();
    dst->insert(dst->begin() + index, node);
    clearWrapCache();
    rebuildFlatRows();
    // 选中/悬停行按 id 重定位（flat 顺序已变）
    m_selectedRow = -1;
    m_hoveredRow = -1;
    for (int i = 0; i < (int)m_flatRows.size(); ++i) {
        if (m_flatRows[i].node->id == m_selectedId) { m_selectedRow = i; break; }
    }
    return true;
}

void TreeView::rebuildFlatRows() {
    m_flatRows.clear();
    m_nodeMap.clear();
    m_selectedRow = -1;

    // 全量索引所有节点（含折叠子树），保证 findNodeById/removeNode 对折叠节点也有效
    function<void(const shared_ptr<TreeNode>&, int)> indexAll;
    indexAll = [&](const shared_ptr<TreeNode>& node, int) {
        m_nodeMap[node->id] = node;
        for (auto& child : node->children)
            indexAll(child, 0);
    };
    for (auto& root : m_rootItems) indexAll(root, 0);

    function<void(const shared_ptr<TreeNode>&, int)> flatten;
    flatten = [&](const shared_ptr<TreeNode>& node, int depth) {
        m_flatRows.push_back({node, depth});
        if (node->id == m_selectedId)
            m_selectedRow = (int)m_flatRows.size() - 1;
        if (node->expanded)
            for (auto& child : node->children)
                flatten(child, depth + 1);
    };

    for (auto& root : m_rootItems)
        flatten(root, 0);

    rebuildRowMetrics();
    syncRowControls();
    updateScrollBar();
}

void TreeView::setItems(const vector<shared_ptr<TreeNode>>& items) {
    cancelEditForMutation();
    for (auto& root : m_rootItems)
        clearNodeRecursive(root);
    m_nodeFonts.clear();  // 旧树节点已销毁，逐节点字体缓存 key 失效
    clearWrapCache();

    m_rootItems = items;

    function<void(shared_ptr<TreeNode>&)> applyDefault;
    applyDefault = [&](shared_ptr<TreeNode>& node) {
        if (!node->children.empty())
            node->expanded = m_defaultExpand;
        for (auto& child : node->children)
            applyDefault(child);
    };
    for (auto& root : m_rootItems)
        applyDefault(root);

    rebuildFlatRows();
}

bool TreeView::addChild(const string& parentId, shared_ptr<TreeNode> node) {
    cancelEditForMutation();
    if (!node) return false;
    auto parent = findNodeById(parentId);
    if (!parent) return false;

    parent->children.push_back(node);
    m_wrapCache.erase(node.get());
    if (!parent->expanded) {
        parent->expanded = true;
        if (m_onExpand) m_onExpand(std::dynamic_pointer_cast<TreeView>(getThis()), parentId);
        fireCCallback(PropertyNames::kEventExpand, CCallbackData::String, parentId.c_str());
    }
    rebuildFlatRows();
    return true;
}

bool TreeView::addRootItem(shared_ptr<TreeNode> node) {
    cancelEditForMutation();
    if (!node) return false;
    m_rootItems.push_back(node);
    m_wrapCache.erase(node.get());
    rebuildFlatRows();
    return true;
}

bool TreeView::removeNode(const string& id) {
    cancelEditForMutation();
    if (m_rootItems.empty()) return false;
    if (m_nodeMap.find(id) == m_nodeMap.end()) return false;

    // Check root items first
    for (auto it = m_rootItems.begin(); it != m_rootItems.end(); ++it) {
        if ((*it)->id == id) {
            clearNodeRecursive(*it);
            m_rootItems.erase(it);
            if (m_selectedId == id) {
                m_selectedId.clear();
                m_selectedRow = -1;
            }
            rebuildFlatRows();
            m_nodeFonts.clear();  // 被删节点销毁，缓存 key 失效
            clearWrapCache();
            return true;
        }
    }

    // Search children recursively
    function<bool(shared_ptr<TreeNode>&)> removeRecursive;
    removeRecursive = [&](shared_ptr<TreeNode>& node) -> bool {
        for (auto it = node->children.begin(); it != node->children.end(); ++it) {
            if ((*it)->id == id) {
                clearNodeRecursive(*it);
                node->children.erase(it);
                if (m_selectedId == id) {
                    m_selectedId.clear();
                    m_selectedRow = -1;
                }
                rebuildFlatRows();
                m_nodeFonts.clear();  // 被删节点销毁，缓存 key 失效
                clearWrapCache();
                return true;
            }
            if (removeRecursive(*it)) return true;
        }
        return false;
    };

    for (auto& root : m_rootItems) {
        if (removeRecursive(root)) return true;
    }
    return false;
}

bool TreeView::setNodeLabel(const string& id, const string& label) {
    cancelEditForMutation();
    return applyNodeLabelInternal(id, label);
}

bool TreeView::setNodeUserData(const string& id, void* userData) {
    auto node = findNodeById(id);
    if (!node) return false;
    node->userData = userData;
    node->userDataOwned = false;  // 外部指针由调用方管理，TreeView 不负责清理
    return true;
}

void TreeView::clearItems() {
    cancelEditForMutation();
    // 行控件先行摘除（节点随后销毁；clearItems 不触发 rebuildFlatRows）
    for (auto& c : m_rowControls)
        removeControl(c);
    m_rowControls.clear();
    m_nodeFonts.clear();
    for (auto& root : m_rootItems)
        clearNodeRecursive(root);
    m_rootItems.clear();
    m_flatRows.clear();
    m_nodeMap.clear();
    m_selectedId.clear();
    m_selectedRow = -1;
    m_hoveredRow = -1;
    m_scrollOffset = 0;
    updateScrollBar();
}

shared_ptr<TreeNode> TreeView::findNodeById(const string& id) {
    auto it = m_nodeMap.find(id);
    return it != m_nodeMap.end() ? it->second : nullptr;
}

bool TreeView::toggleExpand(const string& id) {
    cancelEditForMutation();
    auto node = findNodeById(id);
    if (!node || node->children.empty()) return false;
    if (node->expanded)
        return collapseNode(id);
    else
        return expandNode(id);
}

bool TreeView::expandNode(const string& id) {
    cancelEditForMutation();
    auto node = findNodeById(id);
    if (!node || node->expanded || node->children.empty()) return false;
    node->expanded = true;
    rebuildFlatRows();
    if (m_onExpand) m_onExpand(std::dynamic_pointer_cast<TreeView>(getThis()), id);
    fireCCallback(PropertyNames::kEventExpand, CCallbackData::String, id.c_str());
    return true;
}

bool TreeView::collapseNode(const string& id) {
    cancelEditForMutation();
    auto node = findNodeById(id);
    if (!node || !node->expanded) return false;
    node->expanded = false;
    rebuildFlatRows();
    if (m_onCollapse) m_onCollapse(std::dynamic_pointer_cast<TreeView>(getThis()), id);
    fireCCallback(PropertyNames::kEventCollapse, CCallbackData::String, id.c_str());
    return true;
}

void TreeView::expandAll() {
    function<void(vector<shared_ptr<TreeNode>>&)> expandRecursive;
    expandRecursive = [&](vector<shared_ptr<TreeNode>>& items) {
        for (auto& node : items) {
            if (!node->children.empty()) {
                node->expanded = true;
                expandRecursive(node->children);
            }
        }
    };
    expandRecursive(m_rootItems);
    rebuildFlatRows();
}

void TreeView::collapseAll() {
    function<void(vector<shared_ptr<TreeNode>>&)> collapseRecursive;
    collapseRecursive = [&](vector<shared_ptr<TreeNode>>& items) {
        for (auto& node : items) {
            if (!node->children.empty()) {
                node->expanded = false;
                collapseRecursive(node->children);
            }
        }
    };
    collapseRecursive(m_rootItems);
    rebuildFlatRows();
}

bool TreeView::selectNode(const string& id) {
    if (m_nodeMap.find(id) == m_nodeMap.end())
        return false;
    m_selectedId = id;
    rebuildFlatRows();
    ensureSelectedVisible();
    if (m_onSelect) m_onSelect(std::dynamic_pointer_cast<TreeView>(getThis()), id);
    if (m_onSelectData) {
        auto node = findNodeById(id);
        m_onSelectData(std::dynamic_pointer_cast<TreeView>(getThis()), id, node ? node->userData : nullptr);
    }
    {
        auto node = findNodeById(id);
        TreeNodePayload tn = { id.c_str(), node ? node->userData : nullptr };
        fireCCallback(PropertyNames::kEventSelect, CCallbackData::TreeNode, &tn);
    }
    return true;
}

void TreeView::ensureSelectedVisible() {
    if (m_selectedRow < 0 || !m_scrollBar) return;
    if (m_selectedRow >= (int)m_rowTops.size()) return;
    float rowTop = m_rowTops[m_selectedRow];
    float rowBottom = rowTop + m_rowHeights[m_selectedRow];
    float viewH = m_rect.height;

    if (rowTop < m_scrollOffset) {
        m_scrollOffset = rowTop;
    } else if (rowBottom > m_scrollOffset + viewH) {
        m_scrollOffset = rowBottom - viewH;
    }

    m_scrollOffset = max(0.0f, m_scrollOffset);
    m_scrollBar->setValue(m_scrollOffset);
}

float TreeView::calcContentWidth() {
    if (m_flatRows.empty() || !m_font) return 0;
    float maxW = 0;
    TextRenderer* renderer = getTextRenderer();
    float scaleX = getScaleXX();
    float scaleY = getScaleYY();
    for (int i = 0; i < (int)m_flatRows.size(); ++i) {
        auto& row = m_flatRows[i];
        auto geom = rowLabelGeom(i, scaleX, scaleY);
        float rowW = 0.0f;
        if (m_labelWrap) {
            if (m_labelWidth > 0.0f) {
                // 标签列宽度固定；文本换行不贡献额外内容宽
                rowW = geom.columnRight + RIGHT_GAP;
            } else {
                const auto& wm = wrapMetricsFor(i, geom.availableW, scaleX, scaleY);
                SharedFont nodeFont = getNodeFont(row.node);
                float maxLineW = 0.0f;
                if (renderer && nodeFont) {
                    for (const auto& line : wm.lines) {
                        SSize sz = renderer->measureText(nodeFont.get(), line);
                        maxLineW = std::max(maxLineW, sz.width / scaleX);
                    }
                }
                rowW = geom.labelX + maxLineW + RIGHT_GAP;
            }
        } else {
            float labelW = 0;
            SharedFont nodeFont = getNodeFont(row.node);
            if (renderer && nodeFont) {
                SSize sz = renderer->measureText(nodeFont.get(), row.node->label);
                labelW = sz.width / scaleX;
            }
            rowW = geom.labelX + labelW + RIGHT_GAP;
        }
        // 编辑器列/固定宽计入横向内容宽
        if (row.node->editorControl) {
            float base = (m_labelWidth > 0.0f)
                ? (m_maxLabelStart + m_labelWidth + row.node->editorGap)
                : (rowW + row.node->editorGap);
            float edW = (row.node->editorWidth > 0.0f) ? row.node->editorWidth : RIGHT_GAP;
            rowW = std::max(rowW, base + edW + RIGHT_GAP);
        }
        if (rowW > maxW) maxW = rowW;
    }
    return maxW;
}

void TreeView::setIndentWidth(float px) {    cancelEditForMutation();

    m_indentWidth = max(0.0f, px);
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setRowHeight(float px) {    cancelEditForMutation();

    m_rowHeight = max(1.0f, px);
    if (m_scrollBar) m_scrollBar->setStepSize(getStride());
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setLineSpacing(float px) {    cancelEditForMutation();

    m_lineSpacing = max(0.0f, px);
    if (m_scrollBar) m_scrollBar->setStepSize(getStride());
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setArrowGap(float px) {    cancelEditForMutation();

    m_arrowGap = max(0.0f, px);
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setLabelWidth(float width) {
    m_labelWidth = std::max(0.0f, width);
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setLabelWrap(bool wrap) {
    if (m_labelWrap == wrap) return;
    cancelEditForMutation();
    m_labelWrap = wrap;
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setLabelWrapMaxLines(int maxLines) {
    maxLines = std::max(0, maxLines);
    if (m_labelWrapMaxLines == maxLines) return;
    cancelEditForMutation();
    m_labelWrapMaxLines = maxLines;
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setLabelWrapPadY(float px) {
    if (!std::isfinite(px)) return;
    px = std::clamp(px, 0.0f, 128.0f);
    if (std::fabs(px - m_labelWrapPadY) < 0.001f) return;
    cancelEditForMutation();
    m_labelWrapPadY = px;
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

void TreeView::setLabelWrapLineGap(float px) {
    if (!std::isfinite(px)) return;
    px = std::clamp(px, 0.0f, 128.0f);
    if (std::fabs(px - m_labelWrapLineGap) < 0.001f) return;
    cancelEditForMutation();
    m_labelWrapLineGap = px;
    clearWrapCache();
    rebuildRowMetrics();
    updateScrollBar();
}

bool TreeView::setNodeEditorControl(const std::string& id, Control* editor) {
    auto node = findNodeById(id);
    if (!node) return false;
    if (editor)
        node->editorControl = std::shared_ptr<Control>(editor, [](Control*) {});
    else
        node->editorControl.reset();
    rebuildFlatRows();
    return true;
}

bool TreeView::setNodeEditorLayout(const std::string& id, float width, float gap) {
    auto node = findNodeById(id);
    if (!node) return false;
    node->editorWidth = std::max(0.0f, width);
    node->editorGap = std::max(0.0f, gap);
    return true;
}

bool TreeView::setNodeEditorAlign(const std::string& id, const char* align) {
    auto node = findNodeById(id);
    if (!node) return false;
    node->editorAlign = parseEditorAlign(align);
    return true;
}

bool TreeView::setNodeRowHeight(const std::string& id, float height) {
    auto node = findNodeById(id);
    if (!node) return false;
    node->rowHeight = std::max(0.0f, height);
    rebuildFlatRows();
    return true;
}

bool TreeView::getNodeRect(const std::string& id, SRect& outRect) const {
    outRect = SRect(0, 0, 0, 0);
    int row = flatRowIndexById(id);
    if (row < 0 || row >= (int)m_rowTops.size()) return false;
    const float vSb = (m_scrollBar && m_scrollBar->getVisible())
        ? getEffectiveScrollbarThickness() : 0.0f;
    outRect.left = -m_hScrollOffset;
    outRect.top = m_rowTops[row] - m_scrollOffset;
    outRect.width = std::max(0.0f, m_rect.width - vSb);
    outRect.height = m_rowHeights[row];
    return true;
}

void TreeView::updateScrollBar() {
    if (!m_scrollBar || !m_hScrollBar) return;

    float contentH = m_contentHeight;
    float contentW = calcContentWidth();
    float viewH = m_rect.height;
    float viewW = m_rect.width;

    const float sb = getEffectiveScrollbarThickness();
    m_scrollBar->setThickness(sb);
    m_hScrollBar->setThickness(sb);

    // Two-pass layout: scrollbar mutual exclusion
    bool vVis = contentH > viewH;
    bool hVis = contentW > (viewW - (vVis ? sb : 0));
    vVis = contentH > (viewH - (hVis ? sb : 0));
    hVis = contentW > (viewW - (vVis ? sb : 0));

    float vH = viewH - (hVis ? sb : 0);
    float hW = viewW - (vVis ? sb : 0);

    // Vertical scrollbar
    m_scrollBar->setVisible(vVis);
    if (vVis) {
        float maxScroll = contentH - vH;
        m_scrollOffset = min(m_scrollOffset, maxScroll);
        m_scrollBar->setRange(0, maxScroll);
        m_scrollBar->setPageSize(vH);
        m_scrollBar->setValue(m_scrollOffset);
    } else {
        m_scrollOffset = 0;
        m_scrollBar->setValue(0);
    }
    m_scrollBar->setRect({viewW - sb, 0, sb, vH});

    // Horizontal scrollbar
    m_hScrollBar->setVisible(hVis);
    if (hVis) {
        float maxScroll = contentW - hW;
        m_hScrollOffset = min(m_hScrollOffset, maxScroll);
        m_hScrollBar->setRange(0, maxScroll);
        m_hScrollBar->setPageSize(hW);
        m_hScrollBar->setValue(m_hScrollOffset);
    } else {
        m_hScrollOffset = 0;
        m_hScrollBar->setValue(0);
    }
    m_hScrollBar->setRect({0, viewH - sb, hW, sb});
}

// P0-62②：节点着色状态位与未设态回退（显式态 -> 节点 normal -> 控件级）
static uint8_t nodeStateBit(ControlState s) {
    switch (s) {
        case ControlState::Hover:    return 2;
        case ControlState::Pressed:  return 4;
        case ControlState::Disabled: return 8;
        default:                     return 1;
    }
}
static SColor resolveNodeTextColor(TreeNode* nd, StateColor& ctrl, ControlState st) {
    if (nd->textColorMask & nodeStateBit(st)) {
        switch (st) {
            case ControlState::Hover:    return nd->textColor.getHover();
            case ControlState::Pressed:  return nd->textColor.getPressed();
            case ControlState::Disabled: return nd->textColor.getDisabled();
            default:                     return nd->textColor.getNormal();
        }
    }
    if (nd->textColorMask & 1) return nd->textColor.getNormal();   // 未设态回退节点 normal
    return ControlImpl::resolveStateColor(ctrl, st);               // 未设文字色 -> 控件级
}
void TreeView::setNodeTextColor(const string& id, SColor color, ControlState state) {
    auto node = findNodeById(id);
    if (!node) return;
    switch (state) {
        case ControlState::Hover:    node->textColor.setHover(color);    break;
        case ControlState::Pressed:  node->textColor.setPressed(color);  break;
        case ControlState::Disabled: node->textColor.setDisabled(color); break;
        default:                     node->textColor.setNormal(color);   break;
    }
    node->textColorMask |= nodeStateBit(state);
    node->hasTextStyle = true;
    node->hasStyle = true;
}
void TreeView::setNodeBackgroundColor(const string& id, SColor color) {
    auto node = findNodeById(id);
    if (!node) return;
    node->bgColor = StateColor(color, color, color, color);   // 单色语义：四态同色（无回退需求）
    node->hasBgStyle = true;
    node->hasStyle = true;
}
void TreeView::setNodeHoverBackgroundColor(const string& id, SColor color) {   // P0-64④ / P0-65②
    auto node = findNodeById(id);
    if (!node) return;
    node->bgColor.setHover(color);   // hover 色存储
    node->hasHoverBg = true;         // P0-65②：解耦标记（不置 bgMask/hasBgStyle → 不影响常态背景）
}
void TreeView::setNodeFont(const string& id, FontName name, int size) {   // P0-63④
    auto node = findNodeById(id);
    if (!node) return;
    node->fontName = name;
    node->fontSize = size > 0 ? size : 0;   // <=0 继承控件级
    m_nodeFonts.clear();
}
void TreeView::setNodeShadow(const string& id, SColor color, float offsetX, float offsetY) {
    auto node = findNodeById(id);
    if (!node) return;
    node->textShadowColor = StateColor(color, color, color, color);
    node->shadowOffsetX = offsetX;
    node->shadowOffsetY = offsetY;
    node->shadowEnabled = true;
    node->hasStyle = true;
}

// Property system
// P032：item 级四态（对象路径；item-id 定位）
int TreeView::setStateColorProperty(const char* prop, StateColor stateColor) {
    if (strcmp(prop, PropertyNames::kItemBackground) == 0 ||
        strcmp(prop, PropertyNames::kItemBorder) == 0 ||
        strcmp(prop, PropertyNames::kItemText) == 0 ||
        strcmp(prop, PropertyNames::kTreeItemTextShadow) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (strcmp(prop, PropertyNames::kItemBackground) == 0)     { node->bgColor = stateColor; node->bgMask = 0xF; node->hasBgStyle = true; }
        else if (strcmp(prop, PropertyNames::kItemBorder) == 0)    node->borderColor = stateColor;
        else if (strcmp(prop, PropertyNames::kItemText) == 0)      { node->textColor = stateColor; node->textColorMask = 0xF; node->hasTextStyle = true; }
        else                                                       node->textShadowColor = stateColor;
        node->hasStyle = true;
        return 1;
    }
    return ControlImpl::setStateColorProperty(prop, stateColor);
}
int TreeView::getStateColorProperty(const char* prop, StateColor& out) {
    auto node = findNodeById(m_itemTargetId);
    if (!node) return 0;
    if (strcmp(prop, PropertyNames::kItemBackground) == 0)     { out = node->bgColor;         return 1; }
    if (strcmp(prop, PropertyNames::kItemBorder) == 0)         { out = node->borderColor;     return 1; }
    if (strcmp(prop, PropertyNames::kItemText) == 0)           { out = node->textColor;       return 1; }
    if (strcmp(prop, PropertyNames::kTreeItemTextShadow) == 0) { out = node->textShadowColor; return 1; }
    return ControlImpl::getStateColorProperty(prop, out);
}

int TreeView::setColorProperty(const char* prop, SColor color) {
    if (strcmp(prop, PropertyNames::kTreeSelected) == 0) { setSelectedColor(color); return 1; }
    if (strcmp(prop, PropertyNames::kTreeHover) == 0)    { setHoverColor(color);    return 1; }
    if (strcmp(prop, PropertyNames::kBackground) == 0)   { setBgColor(color);       return 1; }
    if (strcmp(prop, PropertyNames::kBorder) == 0)       { setBorderColor(color);   return 1; }
    if (strcmp(prop, PropertyNames::kText) == 0)         { setTextColor(color);     return 1; }
    if (strcmp(prop, PropertyNames::kTreeItemTextShadow) == 0) {   // P0-26/P032：item 文本阴影色（单色语义）
        auto node = findNodeById(m_itemTargetId);
        if (node) {
            node->textShadowColor = StateColor(color, color, color, color);   // P0-62②：单色四态同色（防未设态回退缺省）
            node->shadowEnabled = true;
            node->hasStyle = true;
            return 1;
        }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kItemBackground) == 0 ||
        strcmp(prop, PropertyNames::kItemBorder) == 0 ||
        strcmp(prop, PropertyNames::kItemText) == 0) {              // P032：item 色单态（normal）
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (strcmp(prop, PropertyNames::kItemBackground) == 0)      { node->bgColor = StateColor(color, color, color, color); node->hasBgStyle = true; }   // P0-62②：单色四态同色
        else if (strcmp(prop, PropertyNames::kItemBorder) == 0)     node->borderColor.setNormal(color);
        else                                                        { node->textColor.setNormal(color); node->textColorMask |= 1; node->hasTextStyle = true; }
        node->hasStyle = true;
        return 1;
    }
    return ControlImpl::setColorProperty(prop, color);
}

int TreeView::setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) {
    if (strcmp(event, PropertyNames::kEventSelect) == 0 ||
        strcmp(event, PropertyNames::kEventExpand) == 0 ||
        strcmp(event, PropertyNames::kEventCollapse) == 0) {
        return ControlImpl::setCallbackProperty(event, cb, userData);
    }
    return ControlImpl::setCallbackProperty(event, cb, userData);
}

int TreeView::setStringProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kReadOnlyIds) == 0) {
        cancelEditForMutation();
        m_readOnlyIdsRaw = value ? value : "";
        m_readOnlyIds.clear();
        size_t pos = 0;
        while (pos <= m_readOnlyIdsRaw.size()) {
            size_t comma = m_readOnlyIdsRaw.find(',', pos);
            std::string tok = m_readOnlyIdsRaw.substr(pos,
                comma == std::string::npos ? std::string::npos : comma - pos);
            size_t b = tok.find_first_not_of(" \t");
            size_t e = tok.find_last_not_of(" \t");
            if (b != std::string::npos) m_readOnlyIds.insert(tok.substr(b, e - b + 1));
            if (comma == std::string::npos) break;
            pos = comma + 1;
        }
        return 1;
    }
    if (strcmp(prop, PropertyNames::kTreeExpand) == 0)   { return value && expandNode(value) ? 1 : 0; }
    if (strcmp(prop, PropertyNames::kTreeCollapse) == 0) { return value && collapseNode(value) ? 1 : 0; }
    if (strcmp(prop, PropertyNames::kTreeItemId) == 0)   { m_itemTargetId = value ? value : ""; return 1; }
    return ControlImpl::setStringProperty(prop, value);
}

int TreeView::getStringProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kReadOnlyIds) == 0) { out = m_readOnlyIdsRaw.c_str(); return 1; }
    if (strcmp(prop, PropertyNames::kEditOldText) == 0) { out = m_editOldText.c_str();  return 1; }
    if (strcmp(prop, PropertyNames::kEditNewText) == 0) { out = m_editNewText.c_str();  return 1; }
    if (strcmp(prop, PropertyNames::kSelectedId) == 0) { out = m_selectedId.c_str(); return 1; }
    if (strcmp(prop, PropertyNames::kTreeItemId) == 0) { out = m_itemTargetId.c_str(); return 1; }
    return ControlImpl::getStringProperty(prop, out);
}

int TreeView::setPtrProperty(const char* prop, void* value) {
    if (strcmp(prop, PropertyNames::kSelectedUserData) == 0) {
        auto node = findNodeById(m_selectedId);
        if (node) { node->userData = value; return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kItemEditorControl) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (value) node->editorControl = shared_ptr<Control>(static_cast<Control*>(value), [](Control*) {});
        else node->editorControl.reset();
        rebuildFlatRows();
        return 1;
    }
    if (strcmp(prop, PropertyNames::kTreeItemLeadingControl) == 0) {
        // 前置控件容器（借用语义，生命周期由调用方保证，与 selected-user-data 同约定）：
        // 无删除器包装，避免 TreeView 误删外部控件；挂树由 syncRowControls 完成
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (value) {
            node->leadingControl = shared_ptr<Control>(static_cast<Control*>(value), [](Control*) {});
        } else {
            node->leadingControl.reset();   // NULL = 解除容器并摘树
        }
        m_wrapCache.erase(node.get());
        rebuildRowMetrics();
        syncRowControls();
        updateScrollBar();
        return 1;
    }
    return ControlImpl::setPtrProperty(prop, value);
}

int TreeView::getPtrProperty(const char* prop, void*& out) {
    if (strcmp(prop, PropertyNames::kSelectedUserData) == 0) {
        auto node = findNodeById(m_selectedId);
        if (node) { out = node->userData; return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kItemEditorControl) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node && node->editorControl) { out = node->editorControl.get(); return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kTreeItemLeadingControl) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node && node->leadingControl) { out = node->leadingControl.get(); return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kScrollBarProp) == 0)  { out = m_scrollBar  ? static_cast<Control*>(m_scrollBar.get())  : nullptr; return 1; }
    if (strcmp(prop, PropertyNames::kHScrollBarProp) == 0) { out = m_hScrollBar ? static_cast<Control*>(m_hScrollBar.get()) : nullptr; return 1; }
    return ControlImpl::getPtrProperty(prop, out);
}

int TreeView::setBoolProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kLabelEditing) == 0) {
        m_labelEditing = (value != 0);
        if (!m_labelEditing) cancelEditForMutation();
        return 1;
    }
    if (strcmp(prop, PropertyNames::kItemBorderVisible) == 0 ||
        strcmp(prop, PropertyNames::kItemShadow) == 0 ||
        strcmp(prop, PropertyNames::kItemDisabled) == 0) {   // P032：item 级开关（item-id 定位）
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (strcmp(prop, PropertyNames::kItemBorderVisible) == 0) node->borderVisible = (value != 0);
        else if (strcmp(prop, PropertyNames::kItemShadow) == 0)   node->shadowEnabled = (value != 0);
        else                                                      node->disabled = (value != 0);
        node->hasStyle = true;
        return 1;
    }
    if (strcmp(prop, PropertyNames::kCycleNavigation) == 0) { setCycleNavigation(value != 0); return 1; }
    if (strcmp(prop, PropertyNames::kDefaultExpand) == 0)   { setDefaultExpand(value != 0);   return 1; }
    if (strcmp(prop, PropertyNames::kLabelWrap) == 0)       { setLabelWrap(value != 0);       return 1; }
    if (strcmp(prop, PropertyNames::kExpandAll) == 0)       { expandAll(); return 1; }
    if (strcmp(prop, PropertyNames::kCollapseAll) == 0)     { collapseAll(); return 1; }
    return ControlImpl::setBoolProperty(prop, value);
}
int TreeView::setIntProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kFontSize) == 0) { setFontSize(value); return 1; }
    if (strcmp(prop, PropertyNames::kLabelWrapMaxLines) == 0) { setLabelWrapMaxLines(value); return 1; }
    if (strcmp(prop, PropertyNames::kTreeItemFontSize) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node) { node->fontSize = value; m_nodeFonts.clear(); m_wrapCache.erase(node.get()); rebuildRowMetrics(); updateScrollBar(); return 1; }
        return 0;
    }
    return ControlImpl::setIntProperty(prop, value);
}
int TreeView::setFloatProperty(const char* prop, float value) {
    if (strcmp(prop, PropertyNames::kIndentWidth) == 0) { setIndentWidth(value);  return 1; }
    if (strcmp(prop, PropertyNames::kRowHeight) == 0)   { setRowHeight(value);    return 1; }
    if (strcmp(prop, PropertyNames::kLineSpacing) == 0) { setLineSpacing(value);  return 1; }
    if (strcmp(prop, PropertyNames::kArrowGap) == 0)    { setArrowGap(value);     return 1; }
    if (strcmp(prop, PropertyNames::kLabelWidth) == 0)  { setLabelWidth(value);   return 1; }
    if (strcmp(prop, PropertyNames::kLabelWrapPadY) == 0)    { if (!std::isfinite(value)) return 0; setLabelWrapPadY(value);    return 1; }
    if (strcmp(prop, PropertyNames::kLabelWrapLineGap) == 0) { if (!std::isfinite(value)) return 0; setLabelWrapLineGap(value); return 1; }
    if (strcmp(prop, PropertyNames::kItemEditorWidth) == 0 ||
        strcmp(prop, PropertyNames::kItemEditorGap) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (strcmp(prop, PropertyNames::kItemEditorWidth) == 0) node->editorWidth = std::max(0.0f, value);
        else node->editorGap = std::max(0.0f, value);
        return 1;
    }
    if (strcmp(prop, PropertyNames::kItemRowHeight) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        node->rowHeight = std::max(0.0f, value);
        rebuildFlatRows();
        return 1;
    }
    if (strcmp(prop, PropertyNames::kTreeItemLeadingGap) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node) { node->leadingGap = value; m_wrapCache.erase(node.get()); rebuildRowMetrics(); updateScrollBar(); return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kTreeItemShadowOffsetX) == 0) {   // P0-26
        auto node = findNodeById(m_itemTargetId);
        if (node) { node->shadowOffsetX = value; return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kTreeItemShadowOffsetY) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node) { node->shadowOffsetY = value; return 1; }
        return 0;
    }
    return ControlImpl::setFloatProperty(prop, value);
}
static bool parseItemAlign(const char* value, AlignmentMode& out) {
    if (!value) return false;
    static const unordered_map<string, AlignmentMode> alignMap = {
        {PropertyNames::kAlignLowerTopLeft,      AlignmentMode::AM_TOP_LEFT},
        {PropertyNames::kAlignLowerTopCenter,    AlignmentMode::AM_TOP_CENTER},
        {PropertyNames::kAlignLowerTopRight,     AlignmentMode::AM_TOP_RIGHT},
        {PropertyNames::kAlignLowerMidLeft,      AlignmentMode::AM_MID_LEFT},
        {PropertyNames::kAlignLowerCenter,       AlignmentMode::AM_CENTER},
        {PropertyNames::kAlignLowerMidRight,     AlignmentMode::AM_MID_RIGHT},
        {PropertyNames::kAlignLowerBottomLeft,   AlignmentMode::AM_BOTTOM_LEFT},
        {PropertyNames::kAlignLowerBottomCenter, AlignmentMode::AM_BOTTOM_CENTER},
        {PropertyNames::kAlignLowerBottomRight,  AlignmentMode::AM_BOTTOM_RIGHT},
    };
    auto it = alignMap.find(value);
    if (it == alignMap.end()) return false;
    out = it->second;
    return true;
}

int TreeView::setEnumProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kFont) == 0) {
        setFont(FontNameFromString(value));
        return 1;
    }
    if (strcmp(prop, PropertyNames::kTreeItemFont) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node && value) { node->fontName = FontNameFromString(value); m_nodeFonts.clear(); m_wrapCache.erase(node.get()); rebuildRowMetrics(); updateScrollBar(); return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kItemEditorAlign) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        node->editorAlign = parseEditorAlign(value);
        return 1;
    }
    if (strcmp(prop, PropertyNames::kTreeItemLeadingAlign) == 0) {
        auto node = findNodeById(m_itemTargetId);
        AlignmentMode mode;
        if (!node || !parseItemAlign(value, mode)) return 0;
        node->leadingAlign = mode;
        return 1;
    }
    return ControlImpl::setEnumProperty(prop, value);
}
int TreeView::getBoolProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kLabelEditing) == 0) { out = m_labelEditing ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kItemBorderVisible) == 0 ||
        strcmp(prop, PropertyNames::kItemShadow) == 0 ||
        strcmp(prop, PropertyNames::kItemDisabled) == 0) {   // P032
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (strcmp(prop, PropertyNames::kItemBorderVisible) == 0) out = node->borderVisible ? 1 : 0;
        else if (strcmp(prop, PropertyNames::kItemShadow) == 0)   out = node->shadowEnabled ? 1 : 0;
        else                                                      out = node->disabled ? 1 : 0;
        return 1;
    }
    if (strcmp(prop, PropertyNames::kCycleNavigation) == 0) { out = m_cycleNavigation ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kDefaultExpand) == 0)   { out = m_defaultExpand ? 1 : 0;   return 1; }
    if (strcmp(prop, PropertyNames::kLabelWrap) == 0)       { out = m_labelWrap ? 1 : 0;       return 1; }
    return ControlImpl::getBoolProperty(prop, out);
}
int TreeView::getIntProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kFontSize) == 0) { out = m_fontSize; return 1; }
    if (strcmp(prop, PropertyNames::kLabelWrapMaxLines) == 0) { out = m_labelWrapMaxLines; return 1; }
    if (strcmp(prop, PropertyNames::kTreeItemFontSize) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node) { out = node->fontSize; return 1; }
        return 0;
    }
    return ControlImpl::getIntProperty(prop, out);
}
int TreeView::getColorProperty(const char* prop, SColor& out) {
    if (strcmp(prop, PropertyNames::kTreeItemTextShadow) == 0) {   // P0-26/P032：item 阴影色读回（normal）
        auto node = findNodeById(m_itemTargetId);
        if (node) { out = node->textShadowColor.getNormal(); return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kItemBackground) == 0 ||
        strcmp(prop, PropertyNames::kItemBorder) == 0 ||
        strcmp(prop, PropertyNames::kItemText) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (strcmp(prop, PropertyNames::kItemBackground) == 0)      out = node->bgColor.getNormal();
        else if (strcmp(prop, PropertyNames::kItemBorder) == 0)     out = node->borderColor.getNormal();
        else                                                        out = node->textColor.getNormal();
        return 1;
    }
    // P0-74②：控件级行悬停/选中色读回（此前落基类 → "hover"/"selected" 读回失败）
    if (strcmp(prop, PropertyNames::kTreeHover) == 0)    { out = getHoverColor();    return 1; }
    if (strcmp(prop, PropertyNames::kTreeSelected) == 0) { out = getSelectedColor(); return 1; }
    return ControlImpl::getColorProperty(prop, out);
}

int TreeView::getFloatProperty(const char* prop, float& out) {
    if (strcmp(prop, PropertyNames::kTreeItemShadowOffsetX) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node) { out = node->shadowOffsetX; return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kTreeItemShadowOffsetY) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node) { out = node->shadowOffsetY; return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kIndentWidth) == 0) { out = m_indentWidth; return 1; }
    if (strcmp(prop, PropertyNames::kRowHeight) == 0)   { out = m_rowHeight;   return 1; }
    if (strcmp(prop, PropertyNames::kLineSpacing) == 0) { out = m_lineSpacing; return 1; }
    if (strcmp(prop, PropertyNames::kArrowGap) == 0)    { out = m_arrowGap;    return 1; }
    if (strcmp(prop, PropertyNames::kLabelWidth) == 0)  { out = m_labelWidth;  return 1; }
    if (strcmp(prop, PropertyNames::kLabelWrapPadY) == 0)    { out = m_labelWrapPadY;    return 1; }
    if (strcmp(prop, PropertyNames::kLabelWrapLineGap) == 0) { out = m_labelWrapLineGap; return 1; }
    if (strcmp(prop, PropertyNames::kItemEditorWidth) == 0 ||
        strcmp(prop, PropertyNames::kItemEditorGap) == 0 ||
        strcmp(prop, PropertyNames::kItemRowHeight) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        if (strcmp(prop, PropertyNames::kItemEditorWidth) == 0) out = node->editorWidth;
        else if (strcmp(prop, PropertyNames::kItemEditorGap) == 0) out = node->editorGap;
        else out = node->rowHeight;
        return 1;
    }
    if (strcmp(prop, PropertyNames::kTreeItemLeadingGap) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node) { out = node->leadingGap; return 1; }
        return 0;
    }
    return ControlImpl::getFloatProperty(prop, out);
}
int TreeView::getEnumProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kFont) == 0) {
        out = FontNameToString(m_fontName);
        return 1;
    }
    if (strcmp(prop, PropertyNames::kTreeItemFont) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (node) { out = FontNameToString(node->fontName); return 1; }
        return 0;
    }
    if (strcmp(prop, PropertyNames::kTreeItemLeadingAlign) == 0) {
        auto node = findNodeById(m_itemTargetId);
        if (!node) return 0;
        switch (node->leadingAlign) {
            case AlignmentMode::AM_TOP_LEFT:      out = PropertyNames::kAlignLowerTopLeft;      return 1;
            case AlignmentMode::AM_TOP_CENTER:    out = PropertyNames::kAlignLowerTopCenter;    return 1;
            case AlignmentMode::AM_TOP_RIGHT:     out = PropertyNames::kAlignLowerTopRight;     return 1;
            case AlignmentMode::AM_MID_LEFT:      out = PropertyNames::kAlignLowerMidLeft;      return 1;
            case AlignmentMode::AM_CENTER:        out = PropertyNames::kAlignLowerCenter;       return 1;
            case AlignmentMode::AM_MID_RIGHT:     out = PropertyNames::kAlignLowerMidRight;     return 1;
            case AlignmentMode::AM_BOTTOM_LEFT:   out = PropertyNames::kAlignLowerBottomLeft;   return 1;
            case AlignmentMode::AM_BOTTOM_CENTER: out = PropertyNames::kAlignLowerBottomCenter; return 1;
            case AlignmentMode::AM_BOTTOM_RIGHT:  out = PropertyNames::kAlignLowerBottomRight;  return 1;
        }
        return 1;
    }
    return ControlImpl::getEnumProperty(prop, out);
}

// ==================== P0-112：节点标签就地编辑 ====================

void TreeView::cleanupPendingEdit() {
    if (!m_editDestroyPending || !m_editBox) return;
    m_editDestroyPending = false;
    auto box = m_editBox;
    m_editBox.reset();
    removeControl(box);
}

void TreeView::fireNodeEditEvent(const char* eventName, const std::string& id,
                                 const std::string& oldText, const std::string& newText, bool readOnly) {
    TreeNodePayload p{id.c_str(), nullptr};
    p.oldText = oldText.c_str();
    p.newText = newText.empty() ? nullptr : newText.c_str();
    p.readOnly = readOnly ? 1 : 0;
    fireCCallback(eventName, CCallbackData::TreeNode, &p);
    OnNodeEditHandler* typed = nullptr;
    if (eventName == PropertyNames::kEventNodeEditBegin)       typed = &m_onNodeEditBegin;
    else if (eventName == PropertyNames::kEventNodeEdited)     typed = &m_onNodeEdited;
    else if (eventName == PropertyNames::kEventNodeEditCancel) typed = &m_onNodeEditCancel;
    if (typed && *typed) {
        if (auto self = std::dynamic_pointer_cast<TreeView>(
                std::dynamic_pointer_cast<Control>(getThis())))
            (*typed)(self, id, oldText, newText, readOnly);
    }
}

void TreeView::finishEdit(bool commit, bool fromFocusLost) {
    if (!m_editing) return;
    m_editing = false;
    const std::string id = m_editNodeId;
    const std::string oldText = m_editOldText;
    std::string newText;
    const bool ro = m_editReadOnly;
    if (commit && !ro) {
        if (m_editBox) newText = m_editBox->getText();
        applyNodeLabelInternal(id, newText);
        m_editNewText = newText;
    }
    if (m_editBox) {
        m_editBox->setEditActive(false);
        m_editBox->setVisible(false);
        m_editDestroyPending = true;
    }
    if (!fromFocusLost && getContext())
        GET_FOCUSMANAGER->focusControl(this, FocusManager::isKeyboardEventInProgress());
    if (commit && !ro)
        fireNodeEditEvent(PropertyNames::kEventNodeEdited, id, oldText, newText, false);
    else
        fireNodeEditEvent(PropertyNames::kEventNodeEditCancel, id, oldText, "", ro);
    m_editNodeId.clear();
    m_editOldText.clear();
    m_editNewText.clear();
    m_editReadOnly = false;
}

void TreeView::cancelEditForMutation() {
    if (m_editing) finishEdit(false, false);
    cleanupPendingEdit();
}

int TreeView::flatRowIndexById(const std::string& id) const {
    for (int i = 0; i < (int)m_flatRows.size(); ++i)
        if (m_flatRows[i].node && m_flatRows[i].node->id == id) return i;
    return -1;
}

bool TreeView::nodeLabelRect(const std::string& id, SRect& outRect, bool& fullyVisible) {
    fullyVisible = false;
    const int row = flatRowIndexById(id);
    if (row < 0) return false;
    const auto& node = m_flatRows[row].node;
    const float scaleX = getScaleXX() != 0.f ? getScaleXX() : 1.f;
    const float scaleY = getScaleYY() != 0.f ? getScaleYY() : 1.f;
    const float hSb = (m_hScrollBar && m_hScrollBar->getVisible()) ? getEffectiveScrollbarThickness() : 0.f;
    const float vSb = (m_scrollBar && m_scrollBar->getVisible()) ? getEffectiveScrollbarThickness() : 0.f;
    const float contentW = m_rect.width - vSb;
    const float contentH = m_rect.height - hSb;
    if (row >= (int)m_rowTops.size()) return false;
    const float top = m_rowTops[row] - m_scrollOffset;
    const float rowH = m_rowHeights[row];

    auto geom = rowLabelGeom(row, scaleX, scaleY);
    const float labelX = geom.labelX - m_hScrollOffset;
    TextRenderer* renderer = getTextRenderer();
    SharedFont font = getNodeFont(node);
    float labelW = 0.f;
    float blockH = max(0.f, rowH - 2.f);
    float blockTop = top + 1.f;
    if (m_labelWrap) {
        const auto& wm = wrapMetricsFor(row, geom.availableW, scaleX, scaleY);
        if (renderer && font) {
            for (const auto& line : wm.lines) {
                SSize sz = renderer->measureText(font.get(), line);
                labelW = std::max(labelW, sz.width / scaleX);
            }
        }
        int n = std::max(1, (int)wm.lines.size());
        float textH = n * wm.lineHeight + (n - 1) * m_labelWrapLineGap;
        // 双击/编辑命中包含上下 pad（n>=2）；Tooltip 候选仍只用文本块。
        float hitH = textH + ((n > 1) ? 2.0f * m_labelWrapPadY : 0.0f);
        blockH = hitH;
        blockTop = top + (rowH - hitH) * 0.5f;
    } else if (renderer && font) {
        SSize sz = renderer->measureText(font.get(), node->label);
        labelW = sz.width / scaleX;
    }
    float w = max(20.f, labelW + 8.f);
    if (m_labelWidth > 0.0f) {
        float colEnd = m_maxLabelStart + m_labelWidth - m_hScrollOffset;
        w = max(0.f, min(labelX + labelW + 8.f, colEnd) - labelX);
    } else if (m_labelWrap) {
        w = max(0.f, min(labelW + 8.f, geom.availableW));
    }
    outRect = SRect(labelX, blockTop, w, max(0.f, blockH));
    fullyVisible = blockTop >= -0.5f && blockTop + blockH <= contentH + 0.5f &&
                   labelX >= -0.5f && labelX + labelW <= contentW + 0.5f;
    return true;
}

bool TreeView::beginEditNode(const std::string& id) {
    if (!m_labelEditing || id.empty() || !m_visible || !m_enable || !m_isCreated) return false;
    if (!findNodeById(id)) return false;
    SRect r; bool visible = false;
    if (!nodeLabelRect(id, r, visible) || !visible) return false;
    if (m_editing) finishEdit(false, false);
    cleanupPendingEdit();

    m_editing = true;
    m_editNodeId = id;
    m_editOldText = m_flatRows[flatRowIndexById(id)].node->label;
    m_editNewText.clear();
    m_editReadOnly = m_readOnlyIds.count(id) != 0;

    auto box = make_shared<InlineEditBox>(this, r);
    m_editBox = box;
    addControl(box);
    box->setContext(getContext());
    box->create();
    auto node = m_flatRows[flatRowIndexById(id)].node;
    box->setFontSize(node->fontSize > 0 ? node->fontSize : m_fontSize);
    box->setText(m_editOldText);
    box->setReadOnly(m_editReadOnly);
    box->setOnEnter([this](shared_ptr<Control>) { commitEdit(); });
    box->setCommitHandler([this](const std::string& text) {
        m_editNewText = text;
        finishEdit(true, true);
    });
    box->setCancelHandler([this]() { finishEdit(false, false); });   // Esc：恢复焦点
    box->setEditActive(true);
    if (getContext()) GET_FOCUSMANAGER->focusControl(box.get(), FocusManager::isKeyboardEventInProgress());

    fireNodeEditEvent(PropertyNames::kEventNodeEditBegin, id, m_editOldText, "", m_editReadOnly);
    return true;
}

bool TreeView::commitEdit() {
    if (!m_editing) return false;
    finishEdit(true, false);
    return true;
}

bool TreeView::cancelEdit() {
    if (!m_editing) return false;
    finishEdit(false, false);
    return true;
}

int TreeView::getEditingId(char* out, int cap, bool* outReadOnly) const {
    (void)outReadOnly;
    if (!m_editing) return 0;
    if (outReadOnly) *outReadOnly = m_editReadOnly;
    const int len = (int)m_editNodeId.size();
    if (out && cap > 0) {
        const int n = (len < cap - 1) ? len : cap - 1;
        memcpy(out, m_editNodeId.data(), (size_t)n);
        out[n] = '\0';
    }
    return len;
}

bool TreeView::applyNodeLabelInternal(const std::string& id, const std::string& label) {
    auto node = findNodeById(id);
    if (!node) return false;
    node->label = label;
    m_wrapCache.erase(node.get());
    rebuildRowMetrics();
    updateScrollBar();
    return true;
}

void TreeView::setVisible(bool visible) {
    if (!visible) {
        cancelEditForMutation();
    }
    ControlImpl::setVisible(visible);
}
void TreeView::setEnable(bool enable) {
    if (!enable) {
        cancelEditForMutation();
    }
    ControlImpl::setEnable(enable);
}
void TreeView::setRect(SRect rect) {
    cancelEditForMutation();
    ControlImpl::setRect(rect);
    // CR20261127005：label-width=0 时可用宽随控件宽变化
    if (m_labelWrap) {
        clearWrapCache();
        rebuildRowMetrics();
        updateScrollBar();
    }
}
void TreeView::resized(SRect newRect) {
    cancelEditForMutation();
    ControlImpl::resized(newRect);
    if (m_labelWrap) {
        clearWrapCache();
        rebuildRowMetrics();
        updateScrollBar();
    }
}
void TreeView::setContentPadding(Margin padding) {
    ControlImpl::setContentPadding(padding);
    if (m_labelWrap) {
        clearWrapCache();
        rebuildRowMetrics();
        updateScrollBar();
    }
}
