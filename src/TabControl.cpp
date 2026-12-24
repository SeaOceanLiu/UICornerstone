// ============================================================================
// TabControl.cpp -- 选项卡控件（四方向页签条 + 内容区，一体自绘）
// ============================================================================
#include "TabControl.h"
#include "TextDraw.h"
#include "Tooltip.h"
#include "RenderDevice.h"
#include "TextRenderer.h"
#include "ResourceProvider.h"
#include "ConstDef.h"
#include "PropertyNames.h"
#include "EventTypes.h"
#include "FocusManager.h"
#include "UIContext.h"
#include <algorithm>
#include <cmath>

// ── 局域常量（design-rules §2：业务常量具名，控件局域文件级 constexpr）──
static constexpr SColor kSelTabColor     = SColor(61, 64, 80);     // 选中页签底 #3D4050（CR20261223003）
static constexpr SColor kHoverTabColor   = SColor(47, 48, 56);     // hover 页签底 #2F3038（兼滚动条轨道）
static constexpr SColor kNormTabColor    = SColor(37, 37, 42);     // 常态页签底 #25252A
static constexpr SColor kScrollbarThumbColor = SColor(0, 122, 204); // 滚动条滑块 #007ACC（CR20261223003 硬改名）
static constexpr SColor kSelTextColor    = SColor(235, 235, 235);  // 选中页签文字
static constexpr SColor kNormTextColor   = SColor(180, 180, 185);  // 常态页签文字
static constexpr SColor kContentBgColor  = SColor(50, 50, 56);     // 内容区底色
static constexpr float kBarFontRatio     = 1.4f;   // 条厚/图标槽 = 字号×1.4
static constexpr float kMinBarWidth      = 40.0f;  // Left/Right 条宽下限
static constexpr float kTextEstRatio     = 0.6f;   // 字体未就绪字宽估算系数
static constexpr float kIconTextGap      = 4.0f;   // 图标→文字间距 / 槽↔文字间距
// CR20261223001：页签溢出滚动条
static constexpr float kTabScrollBarThickness = 5.0f;   // 细长滚动条厚（逻辑 px）
static constexpr float kTabScrollBarMinThumb  = 24.0f;  // 滑块最小长度（逻辑 px）
static constexpr float kTabScrollWheelStep    = 48.0f;  // 滚轮每格滚动量（逻辑 px）

static float slotOwnScaleX(Control* host, Control* slot) {
    float hs = host ? host->getScaleXX() : 1.0f;
    float cs = slot ? slot->getScaleXX() : 1.0f;
    return hs > 0.0f ? cs / hs : cs;
}

static float clampFloat(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

TabControl::TabControl(Control* parent, const SRect& rect, float xScale, float yScale)
    : ControlImpl(parent, xScale, yScale)
    , m_normTabColor(kNormTabColor)          // P0-90/CR20261223003：默认配色梯度
    , m_hoverTabColor(kHoverTabColor)
    , m_selTabColor(kSelTabColor)
    , m_scrollbarThumbColor(kScrollbarThumbColor)
    , m_contentBgColor(kContentBgColor)
{
    m_ctlType = ControlType::TabControl;
    m_rect = rect;
    m_textColor.setNormal(kNormTextColor);         // P0-26：常态页签缺省色（原常量迁入四态）
    m_textShadowColor.setNormal(SColor(0, 0, 0, 120));
    setFocusable(true);
    // 焦点作用域边界（FocusSystem_Design §4.3 / TabControl_Design §3.6）：
    // Tab 在本控件页内循环，Ctrl+Tab 跨作用域
    setFocusBoundary(true);
    relayout();
}

void TabControl::ensureFont() {
    if (m_font) return;
    TextRenderer* renderer = getTextRenderer();
    ResourceProvider* provider = getResourceProvider();
    if (!renderer || !provider) return;
    auto it = ConstDef::fontFiles.find(m_fontName);   // P0-26：字体名可配
    if (it == ConstDef::fontFiles.end()) return;
    string fontPath = it->second;   // P0-54：统一相对路径约定（与 Label/Actor 一致）
    auto data = provider->readFile(fontPath);
    if (data && !data->empty()) {
        int scaledSize = static_cast<int>(m_fontSize * getScaleXX());
        m_font = renderer->loadFontFromMemoryWithText(data->data(), data->size(), scaledSize, "W");
    }
}

int TabControl::addTab(const string& title, shared_ptr<Control> page) {
    TabPage tp;
    tp.title = title;
    tp.page = page;
    m_tabs.push_back(std::move(tp));
    int idx = static_cast<int>(m_tabs.size()) - 1;
    if (page) {
        page->setParent(this);
        addControl(page);
    }
    relayout();
    if (m_currentIndex < 0) setCurrentIndex(0);
    return idx;
}

void TabControl::insertTab(int index, const string& title, shared_ptr<Control> page) {
    TabPage tp;
    tp.title = title;
    tp.page = page;
    if (index < 0) index = 0;
    if (index > static_cast<int>(m_tabs.size())) index = static_cast<int>(m_tabs.size());
    m_tabs.insert(m_tabs.begin() + index, std::move(tp));
    if (page) {
        page->setParent(this);
        addControl(page);
    }
    if (m_currentIndex >= index) ++m_currentIndex;
    relayout();
    if (m_currentIndex < 0) setCurrentIndex(0);
}

// P0-91：页序调整——完整 TabPage 迁移（title/page/slots 随迁，不走池）；
// currentIndex 重映射（复核补充1）：当前==from → to（跟随）；(from,to] → -1；[to,from) → +1
bool TabControl::moveTab(int from, int to) {
    const int n = static_cast<int>(m_tabs.size());
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) return false;
    TabPage tp = m_tabs[from];
    m_tabs.erase(m_tabs.begin() + from);
    m_tabs.insert(m_tabs.begin() + to, tp);
    int cur = m_currentIndex;
    if (cur == from) cur = to;
    else if (from < to && cur > from && cur <= to) --cur;
    else if (from > to && cur >= to && cur < from) ++cur;
    m_currentIndex = cur;
    relayout();
    applyCurrentPage();
    return true;
}

void TabControl::removeTab(int index) {
    if (index < 0 || index >= static_cast<int>(m_tabs.size())) return;
    if (m_tabs[index].page) removeControl(m_tabs[index].page);
    if (m_tabs[index].leadingControl) {
        m_tabs[index].leadingControl->setFocused(false);
        removeControl(m_tabs[index].leadingControl);
        m_tabs[index].leadingControl.reset();
    }
    if (m_tabs[index].trailingControl) {
        m_tabs[index].trailingControl->setFocused(false);
        removeControl(m_tabs[index].trailingControl);
        m_tabs[index].trailingControl.reset();
    }
    m_tabs.erase(m_tabs.begin() + index);
    if (m_currentIndex > index) --m_currentIndex;
    else if (m_currentIndex == index) {
        m_currentIndex = m_tabs.empty() ? -1 : std::min(m_currentIndex, static_cast<int>(m_tabs.size()) - 1);
    }
    relayout();
    applyCurrentPage();
}

void TabControl::setCurrentIndex(int index) {
    if (m_tabs.empty()) {
        m_currentIndex = -1;
        m_tabScroll = 0.0f;
        m_maxTabScroll = 0.0f;
        rebuildScrollVisualGeometry();
        return;
    }
    if (index < 0 || index >= static_cast<int>(m_tabs.size())) return;
    if (index == m_currentIndex) {
        ensureCurrentTabVisible();   // CR20261223001：同页再次选择也确保可见（不触发回调/不重设页）
        return;
    }
    m_currentIndex = index;
    applyCurrentPage();
    ensureCurrentTabVisible();
    if (m_onTabChange) m_onTabChange(std::static_pointer_cast<TabControl>(shared_from_this()), m_currentIndex);
    fireCCallback(PropertyNames::kEventTabChanged, CCallbackData::Int, &m_currentIndex);
}

void TabControl::applyCurrentPage() {
    for (int i = 0; i < static_cast<int>(m_tabs.size()); ++i) {
        auto& tp = m_tabs[i];
        if (!tp.page) continue;
        tp.page->setRect(SRect(m_contentRect.left, m_contentRect.top,
                               m_contentRect.width, m_contentRect.height));
        tp.page->setVisible(i == m_currentIndex);
    }
}

void TabControl::setTabText(int index, const string& title) {
    if (index < 0 || index >= static_cast<int>(m_tabs.size())) return;
    m_tabs[index].title = title;
    relayout();
}

void TabControl::setTabPage(int index, shared_ptr<Control> page) {
    if (index < 0 || index >= static_cast<int>(m_tabs.size())) return;
    if (m_tabs[index].page) removeControl(m_tabs[index].page);
    m_tabs[index].page = page;
    if (page) {
        page->setParent(this);
        addControl(page);
    }
    applyCurrentPage();
}

void TabControl::setTabLeadingControl(int index, shared_ptr<Control> ctl) {
    if (index < 0 || index >= static_cast<int>(m_tabs.size())) return;
    auto& old = m_tabs[index].leadingControl;
    if (old == ctl) {
        // 代码检视优化：同槽重设仍复位 legacy，但不重复 addControl/setContext/create
        m_tabs[index].leadingInteractive = false;
        relayout();
        return;
    }
    if (old) {
        old->setFocused(false);
        removeControl(old);
    }
    old = ctl;
    m_tabs[index].leadingInteractive = false;   // 新槽默认 legacy，parser 随后显式置 true
    if (ctl) {
        addControl(ctl);
        ctl->setContext(getContext());
        if (getContext()) ctl->create();
    }
    relayout();
}

void TabControl::setTabLeadingInteractive(int index, bool interactive) {
    if (index >= 0 && index < (int)m_tabs.size()) m_tabs[index].leadingInteractive = interactive;
}

void TabControl::setTabTrailingControl(int index, shared_ptr<Control> ctl) {
    if (index < 0 || index >= static_cast<int>(m_tabs.size())) return;
    auto& old = m_tabs[index].trailingControl;
    if (old == ctl) {
        // 代码检视优化：同槽重设仍复位 legacy，但不重复 addControl/setContext/create
        m_tabs[index].trailingInteractive = false;
        relayout();
        return;
    }
    if (old) {
        old->setFocused(false);
        removeControl(old);
    }
    old = ctl;
    m_tabs[index].trailingInteractive = false;  // 新槽默认 legacy，parser 随后显式置 true
    if (ctl) {
        addControl(ctl);
        ctl->setContext(getContext());
        if (getContext()) ctl->create();
    }
    relayout();
}

void TabControl::setTabTrailingInteractive(int index, bool interactive) {
    if (index >= 0 && index < (int)m_tabs.size()) m_tabs[index].trailingInteractive = interactive;
}

void TabControl::setPosition(TabPosition pos) {
    m_position = pos;
    relayout();
}

void TabControl::setFontSize(float px) {
    m_fontSize = px;
    m_font.reset();
    ensureFont();
    relayout();
}

void TabControl::relayout() {
    if (m_inScrollLayout) {
        m_scrollLayoutPending = true;   // CR20261223001：重入守卫，合并到当前 relayout 末尾
        return;
    }
    m_inScrollLayout = true;
    cancelScrollDrag();   // 拖动中标题/resize 等触发布局变化：安全取消拖动
    do {
        m_scrollLayoutPending = false;
        relayoutInternal();
    } while (m_scrollLayoutPending);
    m_inScrollLayout = false;
}

void TabControl::relayoutInternal() {
    const float barT = m_fontSize * kBarFontRatio + 2.f * m_padding;  // Top/Bottom 厚度
    const float fullW = m_rect.width, fullH = m_rect.height;
    const float slot = m_fontSize * kBarFontRatio;
    ensureFont();
    TextRenderer* r = getTextRenderer();
    const int n = static_cast<int>(m_tabs.size());

    // 自然页签宽（leading - title - trailing 预留）
    std::vector<float> widths(n, 0.0f);
    float maxTabW = kMinBarWidth;
    for (int i = 0; i < n; ++i) {
        const auto& tp = m_tabs[i];
        float titleW = (r && m_font) ? r->measureText(m_font.get(), tp.title).width
                                     : tp.title.length() * m_fontSize * kTextEstRatio;
        float leadExtra = tp.leadingControl
            ? slot * slotOwnScaleX(this, tp.leadingControl.get()) + kIconTextGap : 0.0f;
        float trailExtra = tp.trailingControl
            ? slot * slotOwnScaleX(this, tp.trailingControl.get()) + kIconTextGap : 0.0f;
        widths[i] = titleW + 2.f * m_padding + leadExtra + trailExtra;
        if (widths[i] > maxTabW) maxTabW = widths[i];
    }

    SRect bar, content;
    if (m_position == TabPosition::Top) {
        bar = SRect(0, 0, fullW, barT);
        content = SRect(0, barT, fullW, fullH - barT);
    } else if (m_position == TabPosition::Bottom) {
        bar = SRect(0, fullH - barT, fullW, barT);
        content = SRect(0, 0, fullW, fullH - barT);
    } else if (m_position == TabPosition::Left) {
        bar = SRect(0, 0, maxTabW, fullH);
        content = SRect(maxTabW, 0, fullW - maxTabW, fullH);
    } else { // Right
        bar = SRect(fullW - maxTabW, 0, maxTabW, fullH);
        content = SRect(0, 0, fullW - maxTabW, fullH);
    }

    // 未滚动内容坐标与总长（沿滚动轴）
    m_tabContentPos.assign(n, 0.0f);
    m_tabContentSize.assign(n, 0.0f);
    float pos = m_padding;
    const float tabH = m_fontSize * kBarFontRatio + 2.f * m_padding;
    const bool horizontal = isHorizontalTabs();
    for (int i = 0; i < n; ++i) {
        m_tabContentPos[i] = pos;
        m_tabContentSize[i] = horizontal ? widths[i] : tabH;
        pos += m_tabContentSize[i];
    }
    const float contentExtent = pos;   // m_padding + Σ 沿轴尺寸
    const float viewportLen = horizontal ? bar.width : bar.height;

    m_tabBarRect = bar;
    m_maxTabScroll = std::max(0.0f, contentExtent - viewportLen);
    if (n == 0 || m_maxTabScroll <= 0.0f) {
        m_tabScroll = 0.0f;
        if (n == 0) m_maxTabScroll = 0.0f;
    } else {
        m_tabScroll = clampFloat(m_tabScroll, 0.0f, m_maxTabScroll);
        if (m_currentIndex >= 0 && m_currentIndex < n) {
            const float start = m_tabContentPos[m_currentIndex];
            const float end = start + m_tabContentSize[m_currentIndex];
            float target = m_tabScroll;
            if (start < m_tabScroll) target = start;
            else if (end > m_tabScroll + viewportLen) target = end - viewportLen;
            m_tabScroll = clampFloat(target, 0.0f, m_maxTabScroll);
        }
    }

    rebuildScrollVisualGeometry();

    content.left += m_contentPadding.left;
    content.top += m_contentPadding.top;
    content.width -= m_contentPadding.left + m_contentPadding.right;
    content.height -= m_contentPadding.top + m_contentPadding.bottom;
    if (content.width < 0) content.width = 0;
    if (content.height < 0) content.height = 0;
    m_contentRect = content;
    applyCurrentPage();
}

void TabControl::updateScrollTrackGeometry() {
    const bool horizontal = isHorizontalTabs();
    const float trackLen = horizontal
        ? (m_tabBarRect.width - 2.f * m_padding)
        : (m_tabBarRect.height - 2.f * m_padding);
    if (m_maxTabScroll <= 0.0f || trackLen <= 0.0f) {
        m_scrollTrackRect = SRect();
        m_scrollThumbRect = SRect();
        return;
    }
    // CR20261223003：滚动条位于页签条内缘（贴内容区一侧），不占布局
    if (m_position == TabPosition::Top) {
        m_scrollTrackRect = SRect(m_tabBarRect.left + m_padding,
                                  m_tabBarRect.top + m_tabBarRect.height - kTabScrollBarThickness,
                                  trackLen, kTabScrollBarThickness);
    } else if (m_position == TabPosition::Bottom) {
        m_scrollTrackRect = SRect(m_tabBarRect.left + m_padding, m_tabBarRect.top,
                                  trackLen, kTabScrollBarThickness);
    } else if (m_position == TabPosition::Left) {
        m_scrollTrackRect = SRect(m_tabBarRect.left + m_tabBarRect.width - kTabScrollBarThickness,
                                  m_tabBarRect.top + m_padding,
                                  kTabScrollBarThickness, trackLen);
    } else { // Right
        m_scrollTrackRect = SRect(m_tabBarRect.left, m_tabBarRect.top + m_padding,
                                  kTabScrollBarThickness, trackLen);
    }

    const float viewportLen = horizontal ? m_tabBarRect.width : m_tabBarRect.height;
    const float contentExtent = viewportLen + m_maxTabScroll;
    float thumbLen = (contentExtent > 0.0f) ? (trackLen * viewportLen / contentExtent) : trackLen;
    const float minThumb = std::min(kTabScrollBarMinThumb, trackLen);
    thumbLen = clampFloat(thumbLen, minThumb, trackLen);
    const float travel = std::max(0.0f, trackLen - thumbLen);
    const float thumbPos = (m_maxTabScroll > 0.0f)
        ? (m_tabScroll / m_maxTabScroll) * travel : 0.0f;
    if (horizontal) {
        m_scrollThumbRect = SRect(m_scrollTrackRect.left + thumbPos, m_scrollTrackRect.top,
                                  thumbLen, kTabScrollBarThickness);
    } else {
        m_scrollThumbRect = SRect(m_scrollTrackRect.left, m_scrollTrackRect.top + thumbPos,
                                  kTabScrollBarThickness, thumbLen);
    }
}

void TabControl::rebuildScrollVisualGeometry() {
    const float slot = m_fontSize * kBarFontRatio;
    const bool horizontal = isHorizontalTabs();
    const int n = static_cast<int>(m_tabs.size());
    for (int i = 0; i < n; ++i) {
        auto& tp = m_tabs[i];
        if (horizontal) {
            tp.tabRect = SRect(m_tabContentPos[i] - m_tabScroll, m_tabBarRect.top,
                               m_tabContentSize[i], m_tabBarRect.height);
        } else {
            tp.tabRect = SRect(m_tabBarRect.left, m_tabContentPos[i] - m_tabScroll,
                               m_tabBarRect.width, m_tabContentSize[i]);
        }
        auto placeSlot = [&](std::shared_ptr<Control>& ctl, bool trailing) {
            if (!ctl) return;
            const float span = slot * slotOwnScaleX(this, ctl.get());
            const float left = trailing
                ? tp.tabRect.left + tp.tabRect.width - m_padding - span
                : tp.tabRect.left + m_padding;
            const float top = tp.tabRect.top + (tp.tabRect.height - slot) / 2.f;
            ctl->setRect(SRect(left, top, slot, slot));
        };
        placeSlot(tp.leadingControl, false);
        placeSlot(tp.trailingControl, true);
    }
    updateScrollTrackGeometry();
}

void TabControl::applyTabScroll(float newScroll) {
    const float clamped = clampFloat(newScroll, 0.0f, m_maxTabScroll);
    m_tabScroll = clamped;
    m_hoveredTab = -1;
    rebuildScrollVisualGeometry();
}

void TabControl::ensureCurrentTabVisible() {
    if (m_tabs.empty() || m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_tabs.size())) return;
    if (m_currentIndex >= static_cast<int>(m_tabContentPos.size())) return;
    const float viewportLen = isHorizontalTabs() ? m_tabBarRect.width : m_tabBarRect.height;
    const float start = m_tabContentPos[m_currentIndex];
    const float end = start + m_tabContentSize[m_currentIndex];
    float target = m_tabScroll;
    if (start < m_tabScroll) target = start;
    else if (end > m_tabScroll + viewportLen) target = end - viewportLen;
    target = clampFloat(target, 0.0f, m_maxTabScroll);
    if (std::fabs(target - m_tabScroll) > 1e-4f) applyTabScroll(target);
    else updateScrollTrackGeometry();
}

bool TabControl::hasScrollBar() const {
    return m_maxTabScroll > 0.0f && m_scrollTrackRect.width > 0.0f && m_scrollTrackRect.height > 0.0f;
}

bool TabControl::isScrollBarVisible() const {
    return hasScrollBar() && (m_tabBarHovered || m_scrollDragging);
}

bool TabControl::screenToLocal(float px, float py, float& lx, float& ly) const {
    auto* self = const_cast<TabControl*>(this);
    const SRect dr = self->getDrawRect();
    const float sx = self->getScaleXX() != 0.f ? self->getScaleXX() : 1.f;
    const float sy = self->getScaleYY() != 0.f ? self->getScaleYY() : 1.f;
    lx = (px - dr.left) / sx;
    ly = (py - dr.top) / sy;
    return true;
}

bool TabControl::pointInRect(const SRect& r, float x, float y) const {
    return r.width > 0.0f && r.height > 0.0f &&
           x >= r.left && x < r.left + r.width &&
           y >= r.top && y < r.top + r.height;
}

bool TabControl::pointInTabBar(float lx, float ly) const {
    return pointInRect(m_tabBarRect, lx, ly);
}

SRect TabControl::scrollBarBandRect() const {
    // CR20261223003：内缘 5 逻辑 px 命中带（隐藏只跳过绘制，不改变命中/优先级）
    if (m_position == TabPosition::Top) {
        return SRect(m_tabBarRect.left,
                     m_tabBarRect.top + m_tabBarRect.height - kTabScrollBarThickness,
                     m_tabBarRect.width, kTabScrollBarThickness);
    }
    if (m_position == TabPosition::Bottom) {
        return SRect(m_tabBarRect.left, m_tabBarRect.top,
                     m_tabBarRect.width, kTabScrollBarThickness);
    }
    if (m_position == TabPosition::Left) {
        return SRect(m_tabBarRect.left + m_tabBarRect.width - kTabScrollBarThickness,
                     m_tabBarRect.top, kTabScrollBarThickness, m_tabBarRect.height);
    }
    return SRect(m_tabBarRect.left, m_tabBarRect.top,
                 kTabScrollBarThickness, m_tabBarRect.height);
}

bool TabControl::isSlotChild(const Control* c) const {
    if (!c) return false;
    for (const auto& tp : m_tabs) {
        if (tp.leadingControl.get() == c || tp.trailingControl.get() == c) return true;
    }
    return false;
}

void TabControl::cancelScrollDrag() {
    m_scrollDragging = false;
    m_scrollDragOffset = 0.0f;
    m_tabBarHovered = false;
    m_hoveredTab = -1;
}

void TabControl::onMouseLeave(float x, float y) {
    m_tabBarHovered = false;
    m_hoveredTab = -1;
    ControlImpl::onMouseLeave(x, y);
}

void TabControl::setVisible(bool visible) {
    ControlImpl::setVisible(visible);
    if (!visible) cancelScrollDrag();
}

void TabControl::setEnable(bool enable) {
    ControlImpl::setEnable(enable);
    if (!enable) cancelScrollDrag();
}

int TabControl::hitTestTab(float screenX, float screenY) const {
    // 命中测试入参为屏幕坐标：逆变换到本地布局空间
    float x = 0.0f, y = 0.0f;
    screenToLocal(screenX, screenY, x, y);
    if (!pointInTabBar(x, y)) return -1;
    if (hasScrollBar() && pointInRect(scrollBarBandRect(), x, y)) return -1;
    const int n = static_cast<int>(m_tabs.size());
    for (int i = 0; i < n; ++i) {
        const auto& r = m_tabs[i].tabRect;
        if (r.width <= 0.0f || r.height <= 0.0f) continue;
        if (x >= r.left && x < r.left + r.width &&
            y >= r.top && y < r.top + r.height)
            return i;
    }
    return -1;
}

void TabControl::drawTabBar() {
    RenderDevice* dev = getRenderDevice();
    if (!dev) return;
    const SRect dr = getDrawRect();            // 缩放后绘制区
    const float sx = getScaleXX(), sy = getScaleYY();
    const float ox = dr.left, oy = dr.top;
    ensureFont();
    TextRenderer* r = getTextRenderer();

    const SRect barScreen(ox + m_tabBarRect.left * sx, oy + m_tabBarRect.top * sy,
                          m_tabBarRect.width * sx, m_tabBarRect.height * sy);
    dev->pushClipRect(barScreen);
    const float slot = m_fontSize * kBarFontRatio;

    for (int i = 0; i < static_cast<int>(m_tabs.size()); ++i) {
        const auto& tp = m_tabs[i];
        const SRect& tr = tp.tabRect;           // 本地布局坐标（已含滚动偏移）
        const bool sel = (i == m_currentIndex);
        const bool hov = (i == m_hoveredTab);
        const float rx = ox + tr.left * sx, ry = oy + tr.top * sy;
        const float rw = tr.width * sx, rh = tr.height * sy;

        // 页签底色（CR20261223003：取消选中指示条，选中态由背景 + selected-text 区分）
        if (sel) dev->setDrawColor(m_selTabColor);        // P0-90：可配
        else if (hov) dev->setDrawColor(m_hoverTabColor);
        else dev->setDrawColor(m_normTabColor);
        dev->fillRect(SRect(rx, ry, rw, rh));

        // 文字（字体已随 scale 加载，位置按本地 × scale）
        if (r && m_font) {
            const float leadExtra = tp.leadingControl
                ? slot * slotOwnScaleX(this, tp.leadingControl.get()) + kIconTextGap : 0.0f;
            const float trailExtra = tp.trailingControl
                ? slot * slotOwnScaleX(this, tp.trailingControl.get()) + kIconTextGap : 0.0f;
            const float tx = ox + (tr.left + m_padding + leadExtra) * sx;
            const float ty = oy + (tr.top + (tr.height - m_fontSize) / 2.f) * sy;
            SColor tabTextColor = sel ? m_selectedTextColor
                                      : ControlImpl::resolveStateColor(m_textColor, getState());   // P0-26：常态四态 + selected-text
            TextDraw::withShadow(r, m_font.get(), tp.title,
                                 tx, ty, tx + m_shadowOffset.x * sx, ty + m_shadowOffset.y * sy,
                                 tabTextColor, m_shadowEnabled,
                                 ControlImpl::resolveStateColor(m_textShadowColor, getState()));
            // CR20261127004/CR20261223001：页签标题截断 → Tooltip（可用宽在屏幕坐标扣除 trailing 槽）
            if (m_context && m_context->tooltip && !tp.title.empty()) {
                float textW = (float)r->measureText(m_font.get(), tp.title).width;
                const float titleRightScreen = ox + (tr.left + tr.width - m_padding - trailExtra) * sx;
                float avail = std::max(0.0f, titleRightScreen - tx);
                if (textW > avail + 0.01f) {
                    SRect tipRect = SRect(tx, ry, std::min(textW, avail), rh).intersected(barScreen);
                    if (tipRect.width > 0.0f && tipRect.height > 0.0f)
                        m_context->tooltip->addCandidate(this, "tab:" + std::to_string(i), tp.title, tipRect);
                }
            }
        }
    }
    dev->popClipRect();
}

void TabControl::drawScrollBar() {
    RenderDevice* dev = getRenderDevice();
    if (!dev || !isScrollBarVisible()) return;
    const SRect dr = getDrawRect();
    const float sx = getScaleXX(), sy = getScaleYY();
    const SRect barScreen(dr.left + m_tabBarRect.left * sx, dr.top + m_tabBarRect.top * sy,
                          m_tabBarRect.width * sx, m_tabBarRect.height * sy);
    auto mapRect = [&](const SRect& r) {
        return SRect(dr.left + r.left * sx, dr.top + r.top * sy, r.width * sx, r.height * sy);
    };
    dev->pushClipRect(barScreen);
    dev->setDrawColor(m_hoverTabColor);           // 轨道复用 tab-hover-background
    dev->fillRect(mapRect(m_scrollTrackRect));
    dev->setDrawColor(m_scrollbarThumbColor);     // 滑块使用 tab-scrollbar-thumb-color
    dev->fillRect(mapRect(m_scrollThumbRect));
    dev->popClipRect();
}

void TabControl::draw(void) {
    if (!m_visible) return;   // 可见性守卫（切页场景：页面 setVisible 为 false 时不被绘制）
    ControlImpl::beforeDraw();   // 整体背景 + 边框
    RenderDevice* dev = getRenderDevice();
    if (dev) {
        // 内容区底色（浅色）：本地内容区 × scale
        const SRect dr = getDrawRect();
        dev->setDrawColor(m_contentBgColor);              // P0-90：可配
        dev->fillRect(SRect(dr.left + m_contentRect.left * getScaleXX(),
                            dr.top + m_contentRect.top * getScaleYY(),
                            m_contentRect.width * getScaleXX(),
                            m_contentRect.height * getScaleYY()));
    }
    drawTabBar();
    // 子控件：页面不裁剪；页签槽仅绘制在页签条视口内（CR20261223001）
    for (auto& child : m_children) {
        if (!isSlotChild(child.get())) child->draw();
    }
    if (dev) {
        const SRect dr = getDrawRect();
        const float sx = getScaleXX(), sy = getScaleYY();
        const SRect barScreen(dr.left + m_tabBarRect.left * sx, dr.top + m_tabBarRect.top * sy,
                              m_tabBarRect.width * sx, m_tabBarRect.height * sy);
        dev->pushClipRect(barScreen);
        if (m_context && m_context->tooltip)
            m_context->tooltip->pushCandidateClipRect(barScreen);
        for (auto& child : m_children) {
            if (!isSlotChild(child.get()) || !child->getVisible()) continue;
            if (child->getDrawRect().intersected(barScreen).width <= 0.0f) continue;
            child->draw();
        }
        if (m_context && m_context->tooltip)
            m_context->tooltip->popCandidateClipRect();
        dev->popClipRect();
    }
    drawScrollBar();
    ControlImpl::afterDraw();
}

bool TabControl::handleEvent(shared_ptr<Event> event) {
    if (!m_enable || !m_visible || !event) return false;

    const EventType et = event->m_type;
    // 代码检视修复：任意左键抬起统一先复位按下态，覆盖滚动条带/拖动/控件外等提前返回分支
    if (et == EventType::MouseUp && event->mouseButton.button == MouseButton::Left) {
        applyPressState(false);
    }
    float px = 0, py = 0; bool hasPos = false;
    if (et == EventType::MouseMove) { px = event->mousePos.x; py = event->mousePos.y; hasPos = true; }
    else if (et == EventType::MouseDown || et == EventType::MouseUp) {
        px = event->mouseButton.x; py = event->mouseButton.y; hasPos = true;
    } else if (et == EventType::MouseWheel) {
        px = event->mouseWheel.x; py = event->mouseWheel.y; hasPos = true;
    }
    float lx = 0.0f, ly = 0.0f;
    if (hasPos) screenToLocal(px, py, lx, ly);

    // CR20261223003：整个页签条 hover（含滚轮/按下/抬起坐标）即显示悬浮滚动条
    if (hasPos && (et == EventType::MouseMove || et == EventType::MouseDown ||
                   et == EventType::MouseUp || et == EventType::MouseWheel)) {
        m_tabBarHovered = pointInTabBar(lx, ly);
    }
    if (et == EventType::MouseLeave) {
        m_tabBarHovered = false;
        m_hoveredTab = -1;
    }

    // 1. 进行中的滚动条拖动（指针移出条/控件仍持续到 MouseUp）
    if (m_scrollDragging) {
        if (et == EventType::MouseMove) {
            if (hasPos && hasScrollBar()) {
                const bool horizontal = isHorizontalTabs();
                const float trackStart = horizontal ? m_scrollTrackRect.left : m_scrollTrackRect.top;
                const float trackLen = horizontal ? m_scrollTrackRect.width : m_scrollTrackRect.height;
                const float thumbLen = horizontal ? m_scrollThumbRect.width : m_scrollThumbRect.height;
                const float travel = std::max(0.0f, trackLen - thumbLen);
                const float axis = horizontal ? lx : ly;
                const float thumbStart = clampFloat(axis - m_scrollDragOffset, trackStart, trackStart + travel);
                const float newScroll = (travel > 0.0f)
                    ? ((thumbStart - trackStart) / travel) * m_maxTabScroll : 0.0f;
                applyTabScroll(newScroll);
            }
            return true;
        }
        if (et == EventType::MouseUp) {
            // 松开：拖动取消，但保留按释放点更新的 m_tabBarHovered（bar 内 hover 继续显示，bar 外隐藏）
            m_scrollDragging = false;
            m_scrollDragOffset = 0.0f;
            return true;
        }
        if (et == EventType::MouseDown) return true;
    }

    // 2. 页签条区域滚轮（溢出时消费；无溢出透传）
    if (et == EventType::MouseWheel && hasPos && m_maxTabScroll > 0.0f && pointInTabBar(lx, ly)) {
        const float delta = (event->mouseWheel.scrollY != 0.0f)
            ? event->mouseWheel.scrollY : event->mouseWheel.scrollX;
        applyTabScroll(m_tabScroll - delta * kTabScrollWheelStep);
        m_hoveredTab = -1;
        return true;
    }

    // 3. 滚动条带优先（仅在溢出显示时；不切页/不置宿主 pressed/不聚焦）
    if (hasScrollBar() && hasPos && pointInRect(scrollBarBandRect(), lx, ly)) {
        if (et == EventType::MouseDown) {
            if (event->mouseButton.button == MouseButton::Left &&
                pointInRect(m_scrollTrackRect, lx, ly)) {
                if (pointInRect(m_scrollThumbRect, lx, ly)) {
                    const bool horizontal = isHorizontalTabs();
                    const float axis = horizontal ? lx : ly;
                    const float thumbStart = horizontal ? m_scrollThumbRect.left : m_scrollThumbRect.top;
                    m_scrollDragOffset = axis - thumbStart;
                    m_scrollDragging = true;
                    return true;
                }
                const bool horizontal = isHorizontalTabs();
                const float axis = horizontal ? lx : ly;
                const float thumbCenter = horizontal
                    ? (m_scrollThumbRect.left + m_scrollThumbRect.width * 0.5f)
                    : (m_scrollThumbRect.top + m_scrollThumbRect.height * 0.5f);
                const float viewportLen = horizontal ? m_tabBarRect.width : m_tabBarRect.height;
                applyTabScroll(m_tabScroll + (axis < thumbCenter ? -viewportLen : viewportLen));
            }
            m_hoveredTab = -1;
            return true;
        }
        if (et == EventType::MouseMove) {
            m_hoveredTab = -1;
            return true;
        }
        if (et == EventType::MouseUp) {
            m_hoveredTab = -1;
            if (event->mouseButton.button == MouseButton::Left) applyPressState(false);
            return true;
        }
    }

    if (et == EventType::MouseMove) {
        m_hoveredTab = hitTestTab(px, py);
    }

    // 控件外指针事件不向未裁剪子控件（槽）派发；已捕获子控件仍由基类继续派发
    if (hasPos && !isContainsPoint(px, py) && !getMouseCapturedChild()) {
        return false;
    }

    // 4. 页签槽命中（槽绘制/命中均裁剪到 bar 视口；leading 优先、单事件最多派发一个槽）
    bool slotDispatched = false;
    if (hasPos && pointInTabBar(lx, ly) &&
        !(hasScrollBar() && pointInRect(scrollBarBandRect(), lx, ly))) {
        std::shared_ptr<Control> slotCtl;
        bool slotInteractive = false;
        auto slotHit = [&](const std::shared_ptr<Control>& c) -> bool {
            return c && c->getVisible() && c->isContainsPoint(px, py);
        };
        for (auto& tp : m_tabs) {
            if (slotHit(tp.leadingControl)) {
                slotCtl = tp.leadingControl;
                slotInteractive = tp.leadingInteractive;
                break;
            }
        }
        if (!slotCtl) {
            for (auto& tp : m_tabs) {
                if (slotHit(tp.trailingControl)) {
                    slotCtl = tp.trailingControl;
                    slotInteractive = tp.trailingInteractive;
                    break;
                }
            }
        }
        if (slotCtl) {
            dispatchToChild(event, nullptr, slotCtl.get());   // 定向派发一次
            slotDispatched = true;
            if (slotInteractive) {
                if (et == EventType::MouseUp) applyPressState(false);
                return true;
            }
        }
    }

    if (et == EventType::MouseMove) {
        if (slotDispatched) return true;
        return ControlImpl::handleEvent(event);
    }

    if (et == EventType::MouseDown &&
        event->mouseButton.button == MouseButton::Left) {
        int idx = hitTestTab(px, py);
        if (idx >= 0) {
            // 点击页签 → 指针来源聚焦本控件（键盘导航只作用于焦点实例，多实例互不干扰）
            FocusManager* fm = m_context ? m_context->focusManager : nullptr;
            if (fm) fm->focusControl(this, false);
            applyPressState(true);   // P032：按下切态（text/shadow 四态可达）
            setCurrentIndex(idx);    // 包含 ensure-visible（同页也 ensure）
            return true;
        }
    }
    if (et == EventType::MouseUp && event->mouseButton.button == MouseButton::Left) {
        applyPressState(false);      // P032：抬起复位
    }

    if (et == EventType::KeyDown) {
        // 键盘导航门控：仅焦点在自身时响应（否则多实例同屏会一起切换）
        if (!getFocused()) return ControlImpl::handleEvent(event);
        int n = static_cast<int>(m_tabs.size());
        bool vertical = (m_position == TabPosition::Left || m_position == TabPosition::Right);
        auto nav = [&](int delta) {
            if (n == 0) return;
            int cur = m_currentIndex < 0 ? 0 : m_currentIndex;
            int next = (cur + delta + n) % n;
            setCurrentIndex(next);
        };
        switch (event->keyEvent.keycode) {
            case KeyCode::Left:  if (!vertical) nav(-1); break;
            case KeyCode::Right: if (!vertical) nav(1);  break;
            case KeyCode::Up:    if (vertical)  nav(-1); break;
            case KeyCode::Down:  if (vertical)  nav(1);  break;
            case KeyCode::Home:  setCurrentIndex(0); break;
            case KeyCode::End:   if (n) setCurrentIndex(n - 1); break;
            default: break;
        }
    }

    if (slotDispatched) {
        if (et == EventType::MouseUp) applyPressState(false);
        return true;   // 已派发一次，禁止末尾二次派发
    }
    return ControlImpl::handleEvent(event);
}

void TabControl::setRect(SRect rect) {
    ControlImpl::setRect(rect);
    relayout();
}

// P032：page-background 四态 → 转发所有页 panel 背景
int TabControl::setStateColorProperty(const char* prop, StateColor stateColor) {
    if (strcmp(prop, PropertyNames::kPageBackground) == 0) {
        m_pageBackground = stateColor;
        for (auto& t : m_tabs) {
            if (auto* impl = dynamic_cast<ControlImpl*>(t.page.get())) impl->setBackgroundStateColor(stateColor);
        }
        return 1;
    }
    return ControlImpl::setStateColorProperty(prop, stateColor);
}
int TabControl::getStateColorProperty(const char* prop, StateColor& out) {
    if (strcmp(prop, PropertyNames::kPageBackground) == 0) { out = m_pageBackground; return 1; }
    return ControlImpl::getStateColorProperty(prop, out);
}

void TabControl::setTextStateColor(StateColor stateColor) {   // P0-26：页签文字四态
    m_textColor = stateColor;
}
void TabControl::setTextShadowStateColor(StateColor stateColor) {   // P0-26：阴影色四态
    m_textShadowColor = stateColor;
}

int TabControl::setColorProperty(const char* prop, SColor color) {
    if (strcmp(prop, PropertyNames::kPageBackground) == 0) {   // P032：页背景（单态）
        m_pageBackground.setNormal(color);
        for (auto& t : m_tabs) {
            if (auto* impl = dynamic_cast<ControlImpl*>(t.page.get())) impl->setBackgroundStateColor(m_pageBackground);
        }
        return 1;
    }
    if (strcmp(prop, PropertyNames::kText) == 0)         { m_textColor.setNormal(color);   return 1; }
    if (strcmp(prop, PropertyNames::kTextHover) == 0)    { m_textColor.setHover(color);    return 1; }
    if (strcmp(prop, PropertyNames::kTextPressed) == 0)  { m_textColor.setPressed(color);  return 1; }
    if (strcmp(prop, PropertyNames::kTextDisabled) == 0) { m_textColor.setDisabled(color); return 1; }
    if (strcmp(prop, PropertyNames::kTextShadow) == 0)   { m_textShadowColor.setNormal(color); return 1; }
    if (strcmp(prop, PropertyNames::kSelectedText) == 0) { m_selectedTextColor = color;    return 1; }
    // P0-90：页签条配色（单色）
    if (strcmp(prop, PropertyNames::kTabBackground) == 0)          { m_normTabColor = color;    return 1; }
    if (strcmp(prop, PropertyNames::kTabHoverBackground) == 0)     { m_hoverTabColor = color;   return 1; }
    if (strcmp(prop, PropertyNames::kTabSelectedBackground) == 0)  { m_selTabColor = color;     return 1; }
    if (strcmp(prop, PropertyNames::kTabScrollbarThumbColor) == 0)  { m_scrollbarThumbColor = color; return 1; }
    if (strcmp(prop, PropertyNames::kTabContentBackground) == 0)   { m_contentBgColor = color;  return 1; }
    return ControlImpl::setColorProperty(prop, color);
}

int TabControl::getColorProperty(const char* prop, SColor& out) {
    if (strcmp(prop, PropertyNames::kPageBackground) == 0) { out = m_pageBackground.getNormal(); return 1; }
    if (strcmp(prop, PropertyNames::kText) == 0)         { out = m_textColor.getNormal();   return 1; }
    if (strcmp(prop, PropertyNames::kTextHover) == 0)    { out = m_textColor.getHover();    return 1; }
    if (strcmp(prop, PropertyNames::kTextPressed) == 0)  { out = m_textColor.getPressed();  return 1; }
    if (strcmp(prop, PropertyNames::kTextDisabled) == 0) { out = m_textColor.getDisabled(); return 1; }
    if (strcmp(prop, PropertyNames::kTextShadow) == 0)   { out = m_textShadowColor.getNormal(); return 1; }
    if (strcmp(prop, PropertyNames::kSelectedText) == 0) { out = m_selectedTextColor;       return 1; }
    if (strcmp(prop, PropertyNames::kTabBackground) == 0)          { out = m_normTabColor;    return 1; }   // P0-90
    if (strcmp(prop, PropertyNames::kTabHoverBackground) == 0)     { out = m_hoverTabColor;   return 1; }
    if (strcmp(prop, PropertyNames::kTabSelectedBackground) == 0)  { out = m_selTabColor;     return 1; }
    if (strcmp(prop, PropertyNames::kTabScrollbarThumbColor) == 0)  { out = m_scrollbarThumbColor; return 1; }
    if (strcmp(prop, PropertyNames::kTabContentBackground) == 0)   { out = m_contentBgColor;  return 1; }
    return ControlImpl::getColorProperty(prop, out);
}

int TabControl::setBoolProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kShadow) == 0) { m_shadowEnabled = (value != 0); return 1; }
    return ControlImpl::setBoolProperty(prop, value);
}

int TabControl::getBoolProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kShadow) == 0) { out = m_shadowEnabled ? 1 : 0; return 1; }
    return ControlImpl::getBoolProperty(prop, out);
}

int TabControl::setEnumProperty(const char* prop, const char* value) {
    if (strcmp(prop, PropertyNames::kFont) == 0) {
        m_fontName = FontNameFromString(value);
        m_font.reset();
        if (m_isCreated) ensureFont();
        return 1;
    }
    if (strcmp(prop, PropertyNames::kTabPosition) == 0) {
        if (strcmp(value, PropertyNames::kTabPositionTop) == 0) setPosition(TabPosition::Top);
        else if (strcmp(value, PropertyNames::kTabPositionBottom) == 0) setPosition(TabPosition::Bottom);
        else if (strcmp(value, PropertyNames::kTabPositionLeft) == 0) setPosition(TabPosition::Left);
        else if (strcmp(value, PropertyNames::kTabPositionRight) == 0) setPosition(TabPosition::Right);
        else return 0;
        return 1;
    }
    return ControlImpl::setEnumProperty(prop, value);
}
int TabControl::getEnumProperty(const char* prop, const char*& out) {
    if (strcmp(prop, PropertyNames::kFont) == 0) { out = FontNameToString(m_fontName); return 1; }
    if (strcmp(prop, PropertyNames::kTabPosition) == 0) {
        switch (m_position) {
            case TabPosition::Top:    out = PropertyNames::kTabPositionTop; break;
            case TabPosition::Bottom: out = PropertyNames::kTabPositionBottom; break;
            case TabPosition::Left:   out = PropertyNames::kTabPositionLeft; break;
            case TabPosition::Right:  out = PropertyNames::kTabPositionRight; break;
        }
        return 1;
    }
    return ControlImpl::getEnumProperty(prop, out);
}
int TabControl::setIntProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kTabCurrentIndex) == 0) { setCurrentIndex(value); return 1; }
    if (strcmp(prop, PropertyNames::kFontSize) == 0)        { setFontSize((float)value); return 1; }
    return ControlImpl::setIntProperty(prop, value);
}
int TabControl::getIntProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kHoveredTab) == 0) { out = m_hoveredTab; return 1; }   // P0-91 只读
    if (strcmp(prop, PropertyNames::kTabCurrentIndex) == 0) { out = m_currentIndex; return 1; }
    if (strcmp(prop, PropertyNames::kFontSize) == 0)        { out = (int)m_fontSize; return 1; }
    return ControlImpl::getIntProperty(prop, out);
}
int TabControl::setFloatProperty(const char* prop, float value) {
    if (strcmp(prop, PropertyNames::kShadowOffsetX) == 0) { m_shadowOffset.x = value; return 1; }
    if (strcmp(prop, PropertyNames::kShadowOffsetY) == 0) { m_shadowOffset.y = value; return 1; }
    return ControlImpl::setFloatProperty(prop, value);
}
int TabControl::getFloatProperty(const char* prop, float& out) {
    if (strcmp(prop, PropertyNames::kShadowOffsetX) == 0) { out = m_shadowOffset.x; return 1; }
    if (strcmp(prop, PropertyNames::kShadowOffsetY) == 0) { out = m_shadowOffset.y; return 1; }
    return ControlImpl::getFloatProperty(prop, out);
}

// ── TabControlBuilder（声明式构建，LabelBuilder 同款惯例） ──

TabControlBuilder::TabControlBuilder(Control* parent, SRect rect, float xScale, float yScale)
    : m_tc(nullptr)
{
    m_tc = std::make_shared<TabControl>(parent, rect, xScale, yScale);
}
TabControlBuilder& TabControlBuilder::setPosition(TabPosition pos)  { m_tc->setPosition(pos); return *this; }
TabControlBuilder& TabControlBuilder::setFontSize(float px)         { m_tc->setFontSize(px); return *this; }
TabControlBuilder& TabControlBuilder::addTab(const std::string& title, std::shared_ptr<Control> page) {
    m_tc->addTab(title, std::move(page)); return *this;
}
TabControlBuilder& TabControlBuilder::setCurrentIndex(int index)    { m_tc->setCurrentIndex(index); return *this; }
TabControlBuilder& TabControlBuilder::setOnTabChange(TabControl::OnTabChange cb) { m_tc->setOnTabChange(std::move(cb)); return *this; }
std::shared_ptr<TabControl> TabControlBuilder::build(void) {
    m_tc->create();
    return m_tc;
}
