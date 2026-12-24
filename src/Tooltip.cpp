// CR20261127004：实例级截断文本 Tooltip
#include "Tooltip.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Bench.h"
#include "ConstDef.h"
#include "PlatformUtils.h"
#include "PropertyNames.h"
#include "ThemeStyle.h"
#include "UIContext.h"
#include "Window.h"

using namespace std;

TooltipOverlay::TooltipOverlay()
    : Label(nullptr, SRect(0, 0, 0, 0)) {
    setFocusable(false);
    setClickable(false);
    setVisible(false);
    setTransparent(false);
    setBorderVisible(true);
    setCornerRadius(ConstDef::TOOLTIP_CORNER_RADIUS);
    setBackgroundStateColor(StateColor(ConstDef::TOOLTIP_BG_COLOR, ConstDef::TOOLTIP_BG_COLOR,
                                       ConstDef::TOOLTIP_BG_COLOR, ConstDef::TOOLTIP_BG_COLOR));
    setBorderStateColor(StateColor(ConstDef::TOOLTIP_BORDER_COLOR, ConstDef::TOOLTIP_BORDER_COLOR,
                                   ConstDef::TOOLTIP_BORDER_COLOR, ConstDef::TOOLTIP_BORDER_COLOR));
    setTextStateColor(StateColor(ConstDef::TOOLTIP_TEXT_COLOR, ConstDef::TOOLTIP_TEXT_COLOR,
                                 ConstDef::TOOLTIP_TEXT_COLOR, ConstDef::TOOLTIP_TEXT_COLOR));
    setFont(FontName::HarmonyOS_Sans_SC_Regular);
    setFontSize(ConstDef::TOOLTIP_FONT_SIZE);
    setAlignmentMode(AlignmentMode::AM_TOP_LEFT);
    // CR20261129002：默认 8/6 放 content-padding（margin 归 0，主题 padding 直接覆盖）
    setMargin(Margin{0.0f, 0.0f, 0.0f, 0.0f});
    setContentPadding(Margin{ConstDef::TOOLTIP_PADDING_X, ConstDef::TOOLTIP_PADDING_Y,
                             ConstDef::TOOLTIP_PADDING_X, ConstDef::TOOLTIP_PADDING_Y});
    setThemeClasses({PropertyNames::kTooltipThemeClass});
    setThemeCategory(PropertyNames::kThemeCatTooltip);
    setThemeEligible(true);
}

TooltipManager::TooltipManager(UIContext* ctx) : m_ctx(ctx) {
    m_delayMs = ConstDef::TOOLTIP_DELAY_MS;
    m_maxWidth = ConstDef::TOOLTIP_MAX_WIDTH;
}

TooltipManager::~TooltipManager() = default;

void TooltipManager::setEnabled(bool enabled) {
    m_enabled = enabled;
    m_pointerDown = false;
    m_dismissedKey.clear();
    clearProviderCache();   // CR20261129004
    hideOverlay();
}

void TooltipManager::setDelayMs(int ms) {
    m_delayMs = std::clamp(ms, 0, 10000);
}

void TooltipManager::setMaxWidth(float width) {
    if (!std::isfinite(width)) return;
    m_maxWidth = std::clamp(width, 80.0f, 4096.0f);
}

int TooltipManager::setProvider(ProviderCallback cb, void* user) {
    if (m_inProvider) return 0;   // 回调内设置/解绑 → 失败
    m_provider = cb;
    m_providerUser = user;
    m_providerToken.clear();
    m_providerText.clear();
    m_providerAction = 0;
    m_pendingDismiss = false;
    m_pendingDismissKey.clear();
    hideOverlay();                // 设置/解绑清残留
    return 1;
}

void TooltipManager::clearProviderCache() {
    m_providerToken.clear();
    m_providerText.clear();
    m_providerAction = 0;
}

void TooltipManager::beginFrame() {
    m_candidates.clear();
    m_occluders.clear();
    m_candidateClips.clear();
    m_seq = 0;
    m_mouseValid = false;
    if (!m_ctx || !m_ctx->window) return;
    if (m_ctx->debugMouseOverride) {
        m_mouseValid = true;
        m_mouse = {m_ctx->debugMouseX, m_ctx->debugMouseY};
    } else {
        float x = 0, y = 0;
        if (m_ctx->window->getMousePosition(x, y)) {
            m_mouseValid = true;
            m_mouse = {x, y};
        }
    }
}

void TooltipManager::pushCandidateClipRect(const SRect& rect) {
    m_candidateClips.push_back(rect);
}

void TooltipManager::popCandidateClipRect() {
    if (!m_candidateClips.empty()) m_candidateClips.pop_back();
}

void TooltipManager::addCandidate(Control* owner, const std::string& key,
                                  const std::string& text, const SRect& rect) {
    if (!m_enabled || !m_mouseValid || text.empty()) return;
    SRect eff = rect;
    if (!m_candidateClips.empty()) eff = eff.intersected(m_candidateClips.back());
    if (eff.width <= 0.0f || eff.height <= 0.0f) return;
    if (m_mouse.x < eff.left || m_mouse.x > (eff.left + eff.width) || m_mouse.y < eff.top || m_mouse.y > (eff.top + eff.height)) return;
    m_candidates.push_back({owner, key, text, eff, m_seq++});
}

void TooltipManager::addOccluder(const SRect& rect) {
    if (!m_enabled || !m_mouseValid) return;
    if (rect.width <= 0.0f || rect.height <= 0.0f) return;
    if (m_mouse.x < rect.left || m_mouse.x > (rect.left + rect.width) || m_mouse.y < rect.top || m_mouse.y > (rect.top + rect.height)) return;
    m_occluders.push_back({rect, m_seq++});
}

bool TooltipManager::candidateAllowed(int* outIndex) const {
    const Candidate* best = nullptr;
    int bestIdx = -1;
    for (int i = 0; i < (int)m_candidates.size(); ++i) {
        const auto& c = m_candidates[i];
        if (!best || c.seq > best->seq) { best = &c; bestIdx = i; }
    }
    if (!best) return false;
    for (const auto& o : m_occluders) {
        if (o.seq > best->seq &&
            m_mouse.x >= o.rect.left && m_mouse.x <= (o.rect.left + o.rect.width) &&
            m_mouse.y >= o.rect.top && m_mouse.y <= (o.rect.top + o.rect.height)) return false;
    }
    if (outIndex) *outIndex = bestIdx;
    return true;
}

void TooltipManager::endFrame() {
    m_decidedFrame = m_ctx ? m_ctx->rootFrame : 0;

    if (!m_enabled) { hideOverlay(); return; }

    // 子视口激活时 owner 层不显示（由活动视口自己的 Manager 负责）
    if (m_ctx && m_ctx->owner && m_ctx->owner->activeViewport &&
        m_ctx->owner->activeViewport != m_ctx) {
        hideOverlay();
        return;
    }

    int idx = -1;
    if (!candidateAllowed(&idx)) {
        hideOverlay();
        m_activeKey.clear();
        m_dismissedKey.clear();
        clearProviderCache();   // CR20261129004：候选离出 → 下次进入重新调用
        return;
    }
    const Candidate& c = m_candidates[idx];
    const uint64_t now = Platform::GetTicks();
    const bool same = (m_activeKey == c.key) &&
                      std::fabs(m_activeRect.left - c.rect.left) <= 1.0f &&
                      std::fabs(m_activeRect.top - c.rect.top) <= 1.0f &&
                      std::fabs(m_activeRect.width - c.rect.width) <= 1.0f &&
                      std::fabs(m_activeRect.height - c.rect.height) <= 1.0f;
    if (!same) {
        hideOverlay();
        clearProviderCache();   // CR20261129004：候选切换 → 重新查询
        m_activeKey = c.key;
        m_activeRect = c.rect;
        m_hoverSince = now;
        m_dismissedKey.clear();
    } else {
        m_activeRect = c.rect;
    }

    if (m_pointerDown || m_dismissedKey == m_activeKey) { hideOverlay(); return; }
    if (now - m_hoverSince < (uint64_t)std::max(0, m_delayMs)) { hideOverlay(); return; }

    // CR20261129003：Provider（全部门控之后；同候选只调一次）
    std::string effText = c.text;
    if (m_provider) {
        const std::string token = c.key + "|" + c.text + "|" +
            std::to_string((uintptr_t)c.owner) + "|" +
            std::to_string((int)c.rect.left) + "," + std::to_string((int)c.rect.top) + "|" +
            std::to_string((int)c.rect.width) + "x" + std::to_string((int)c.rect.height);
        if (token != m_providerToken) {
            m_providerToken = token;
            m_providerAction = 0;
            m_providerText.clear();
            if (!m_inProvider) {
                char buf[2048]; buf[0] = '\0';
                m_inProvider = true;
                int r = m_provider(m_providerUser, c.owner, c.key.c_str(), c.text.c_str(), buf, (int)sizeof(buf));
                if (r > 0 && r >= (int)sizeof(buf)) {   // 超长重试
                    std::string big((size_t)r + 1, '\0');
                    r = m_provider(m_providerUser, c.owner, c.key.c_str(), c.text.c_str(), &big[0], (int)big.size());
                    if (r > 0) {
                        big.resize(strnlen(big.c_str(), big.size()));
                        m_providerText = big;
                        m_providerAction = 1;
                    } else if (r < 0) {
                        m_providerAction = -1;
                    }
                } else if (r > 0) {
                    buf[sizeof(buf) - 1] = '\0';
                    m_providerText = buf;
                    m_providerAction = 1;
                } else if (r < 0) {
                    m_providerAction = -1;
                }
                m_inProvider = false;
                if (m_pendingDismiss) {   // CR20261129004：回调返回后写 dismissedKey，后续帧保持隐藏
                    m_pendingDismiss = false;
                    hideOverlay();
                    if (!m_pendingDismissKey.empty()) m_dismissedKey = m_pendingDismissKey;
                    m_pendingDismissKey.clear();
                    m_hoverSince = 0;
                    return;
                }
            }
        }
        if (m_providerAction < 0) { hideOverlay(); return; }
        if (m_providerAction > 0) effText = m_providerText;
    }

    Candidate ec = c;
    ec.text = effText;

    // CR20261129002：显示中主题/配置变化 → 下一帧重排（B4）
    bool sigChanged = false;
    if (m_visible && m_visibleText == ec.text && m_overlay) {
        const Margin pad = m_overlay->getContentPadding();
        const uint32_t gen = (m_ctx && m_ctx->themeRuntime) ? m_ctx->themeRuntime->generation() : 0;
        const float sx = m_ctx && m_ctx->bench ? m_ctx->bench->getScaleXX() : 1.0f;
        const float sy = m_ctx && m_ctx->bench ? m_ctx->bench->getScaleYY() : 1.0f;
        sigChanged = std::fabs(pad.left - m_lastPadding.left) > 0.01f ||
                     std::fabs(pad.top - m_lastPadding.top) > 0.01f ||
                     std::fabs(pad.right - m_lastPadding.right) > 0.01f ||
                     std::fabs(pad.bottom - m_lastPadding.bottom) > 0.01f ||
                     std::fabs(m_maxWidth - m_lastMaxWidth) > 0.01f ||
                     m_overlay->getFontSize() != (int)m_lastFontSize ||
                     std::fabs(sx - m_lastScaleX) > 0.001f ||
                     std::fabs(sy - m_lastScaleY) > 0.001f ||
                     gen != m_lastThemeGeneration;
    }
    if (!(m_visible && m_visibleText == ec.text) || sigChanged) showOverlay(ec);
}

void TooltipManager::drawOverlay(bool force) {
    if (!m_visible || !m_overlay || !m_ctx) return;
    // A1：本帧未决策（子视口未渲染/仅调 RenderOverlays）→ 不画陈旧浮层
    if (m_decidedFrame != m_ctx->rootFrame) return;
    // A2：同帧去重（force 只跳过去重，不跳过决策门控）
    if (m_drawnFrame == m_decidedFrame && !force) return;
    m_drawingOverlay = true;
    m_overlay->draw();
    m_drawingOverlay = false;
    m_drawnFrame = m_decidedFrame;
}

bool TooltipManager::wasDrawnThisFrame() const {
    return m_ctx && m_visible && m_drawnFrame == m_ctx->rootFrame;
}

void TooltipManager::onEvent(const Event& event) {
    switch (event.m_type) {
    case EventType::MouseDown:
    case EventType::FingerDown:
        m_pointerDown = true;
        dismiss();
        break;
    case EventType::MouseUp:
    case EventType::FingerUp:
        m_pointerDown = false;
        break;
    case EventType::MouseWheel:
    case EventType::KeyDown:
    case EventType::FocusLost:
    case EventType::MouseLeave:
    case EventType::WindowClose:
        dismiss();
        break;
    default:
        break;
    }
}

void TooltipManager::dismiss() {
    if (m_inProvider) {   // 回调返回后立即应用（本帧不显示，并记录 dismissedKey）
        m_pendingDismiss = true;
        m_pendingDismissKey = m_activeKey;
        return;
    }
    hideOverlay();
    if (!m_activeKey.empty()) m_dismissedKey = m_activeKey;
    m_hoverSince = 0;
}

void TooltipManager::ensureOverlay() {
    if (m_overlay || !m_ctx || !m_ctx->bench) return;
    m_overlay = make_shared<TooltipOverlay>();
    m_overlay->setContext(m_ctx);
    m_overlay->setParent(m_ctx->bench);
    m_overlay->create();
}

void TooltipManager::hideOverlay() {
    m_visible = false;
    m_visibleText.clear();
    if (m_overlay) m_overlay->setVisible(false);
}

string TooltipManager::joinLines(const vector<string>& lines) {
    string out;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i) out += '\n';
        out += lines[i];
    }
    return out;
}

void TooltipManager::showOverlay(const Candidate& c) {
    ensureOverlay();
    if (!m_overlay) return;

    // CR20261129004：先恢复默认基线，避免主题移除 padding 后残留；再应用主题
    m_overlay->setMargin(Margin{0.0f, 0.0f, 0.0f, 0.0f});
    m_overlay->setContentPadding(Margin{ConstDef::TOOLTIP_PADDING_X, ConstDef::TOOLTIP_PADDING_Y,
                                        ConstDef::TOOLTIP_PADDING_X, ConstDef::TOOLTIP_PADDING_Y});
    if (m_ctx && m_ctx->themeRuntime &&
        (m_ctx->themeRuntime->hasTheme() || m_ctx->themeRuntime->hasLegacyData())) {
        m_ctx->themeRuntime->applyControl(m_overlay.get());
    }
    if (m_ctx && m_ctx->bench) {
        // overlay 不加入 children，缩放链需手动刷新（根/视口缩放）
        m_overlay->refreshScaleWith(m_ctx->bench->getScaleXX(), m_ctx->bench->getScaleYY());
    }

    TextRenderer* renderer = m_overlay->getTextRenderer();
    SharedFont font = m_overlay->getFont();
    const float sx = std::max(0.01f, m_overlay->getScaleXX());
    const float sy = std::max(0.01f, m_overlay->getScaleYY());
    auto measure = [&](const string& s) -> float {
        if (!renderer || !font) return 0.0f;
        return renderer->measureText(font.get(), s).width / sx;
    };

    // CR20261129002：尺寸只读实际 content-padding（默认 8/6；主题 padding 覆盖后生效）
    Margin pad = m_overlay->getContentPadding();
    const float padCap = std::min(256.0f, m_maxWidth * 0.5f);
    auto clampPad = [padCap](float v) { return std::clamp(std::isfinite(v) ? v : 0.0f, 0.0f, padCap); };
    float padL = clampPad(pad.left), padT = clampPad(pad.top);
    float padR = clampPad(pad.right), padB = clampPad(pad.bottom);
    const float padCapX = std::max(0.0f, m_maxWidth - 8.0f);   // 至少留 8px 文本区
    if (padL + padR > padCapX) {
        const float sum = padL + padR;
        if (sum > 0.0f) { const float k = padCapX / sum; padL *= k; padR *= k; }
        else { padL = padR = 0.0f; }
    }
    // CR20261129004：钳制后的 padding 回写 overlay（Label 行偏移同步），盒子/文本一致
    m_overlay->setContentPadding(Margin{padL, padT, padR, padB});
    const float maxTextW = std::max(8.0f, m_maxWidth - padL - padR);
    vector<string> lines = wrapTextLines(c.text, maxTextW, measure);
    float textW = 0.0f;
    for (const auto& line : lines) textW = std::max(textW, measure(line));
    float lineH = (renderer && font) ? (float)renderer->getFontHeight(font.get()) / sy
                                     : (float)ConstDef::TOOLTIP_FONT_SIZE;
    lineH = std::max(1.0f, lineH);
    const float lineGap = lineH * 0.2f;
    const int n = std::max(1, (int)lines.size());
    const float blockH = n * lineH + (n - 1) * lineGap;
    const float boxW = std::min(m_maxWidth, std::max(80.0f, textW + padL + padR));
    const float boxH = blockH + padT + padB;

    m_overlay->setCaption(joinLines(lines));
    m_overlay->setRect(SRect(0, 0, boxW, boxH));

    // 窗口坐标 → bench 局部；边缘翻转/钳制到当前视口
    SRect vp = m_ctx ? m_ctx->viewport : SRect(0, 0, 1024, 768);
    SRect br = m_ctx->bench ? m_ctx->bench->getDrawRect() : SRect(0, 0, 0, 0);
    const float bsx = std::max(0.01f, m_ctx->bench ? m_ctx->bench->getScaleXX() : 1.0f);
    const float bsy = std::max(0.01f, m_ctx->bench ? m_ctx->bench->getScaleYY() : 1.0f);
    float wPx = boxW * bsx, hPx = boxH * bsy;
    const float margin = 8.0f;
    float x = m_mouse.x + ConstDef::TOOLTIP_OFFSET_X;
    float y = m_mouse.y + ConstDef::TOOLTIP_OFFSET_Y;
    if (x + wPx > vp.right() - margin) x = m_mouse.x - ConstDef::TOOLTIP_OFFSET_X - wPx;
    if (y + hPx > vp.bottom() - margin) y = m_mouse.y - ConstDef::TOOLTIP_OFFSET_Y - hPx;
    x = std::clamp(x, vp.left + margin, std::max(vp.left + margin, vp.right() - margin - wPx));
    y = std::clamp(y, vp.top + margin, std::max(vp.top + margin, vp.bottom() - margin - hPx));
    const float localX = (x - br.left) / bsx;
    const float localY = (y - br.top) / bsy;
    m_overlay->setRect(SRect(localX, localY, boxW, boxH));
    m_overlay->setVisible(true);
    m_visible = true;
    m_visibleText = c.text;
    // CR20261129002：记录显示签名（显示中主题/配置变化检测，B4）
    m_lastPadding = m_overlay->getContentPadding();
    m_lastMaxWidth = m_maxWidth;
    m_lastFontSize = (float)m_overlay->getFontSize();
    m_lastScaleX = m_ctx && m_ctx->bench ? m_ctx->bench->getScaleXX() : 1.0f;
    m_lastScaleY = m_ctx && m_ctx->bench ? m_ctx->bench->getScaleYY() : 1.0f;
    m_lastThemeGeneration = (m_ctx && m_ctx->themeRuntime) ? m_ctx->themeRuntime->generation() : 0;
}

SRect TooltipManager::getOverlayRect() const {
    return m_overlay ? m_overlay->getDrawRect() : SRect(0, 0, 0, 0);
}

Margin TooltipManager::getOverlayContentPadding() const {
    return m_overlay ? m_overlay->getContentPadding() : Margin{0.0f, 0.0f, 0.0f, 0.0f};
}
