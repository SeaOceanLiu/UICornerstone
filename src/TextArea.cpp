// 由AI(MinMax V2.5)生成，可能不完整或有错误，请自行检查和修改
#define NOMINMAX
#include "TextArea.h"
#include "MainWindow.h"
#include "PropertyNames.h"
#include "UnicodeWidthTable.h"
#include "UIContext.h"
#include "ThemeStyle.h"
#include <algorithm>
#include <cmath>

TextArea::TextArea(Control *parent, SRect rect, float xScale, float yScale)
    : EditBox(parent, rect, xScale, yScale)
    , m_scrollY(0)
    , m_scrollX(0)
    , m_wordWrap(false)
    , m_lineHeight(20)
    , m_vScrollBar(nullptr)
    , m_hScrollBar(nullptr)
    , m_autoScroll(false)   // P0-68：缺省编辑式（光标跟随）；日志式显式设 true
    , m_updatingScrollBar(false)
    , m_lineHeightCustom(false)
    , m_lastFontForLineHeight(nullptr)
{
    m_ctlType = ControlType::TextArea;
    m_lines.push_back("");

    SRect vScrollBarRect = SRect(
        rect.width - 16.0f,
        0.0f,
        16.0f,
        rect.height
    );

    m_vScrollBar = make_shared<ScrollBar>(this, vScrollBarRect, ScrollBarOrientation::Vertical, 1.0f, 1.0f);
    m_vScrollBar->setRange(0, 100);
    m_vScrollBar->setPageSize(rect.height);
    m_vScrollBar->setVisible(false);
    m_vScrollBar->setOnPositionChanged([this](shared_ptr<ScrollBar>, float, float newValue, float, float) {
        if (!m_updatingScrollBar) {
            setScrollY((int)newValue);
        }
    });

    addControl(m_vScrollBar);

    SRect hScrollBarRect = SRect(
        0.0f,
        rect.height - 16.0f,
        rect.width,
        16.0f
    );

    m_hScrollBar = make_shared<ScrollBar>(this, hScrollBarRect, ScrollBarOrientation::Horizontal, 1.0f, 1.0f);
    m_hScrollBar->setRange(0, 100);
    m_hScrollBar->setPageSize(rect.width);
    m_hScrollBar->setVisible(false);
    m_hScrollBar->setOnPositionChanged([this](shared_ptr<ScrollBar>, float, float newValue, float, float) {
        if (!m_updatingScrollBar) {
            setScrollX((int)newValue);
        }
    });

    addControl(m_hScrollBar);

    auto setupManagedBar = [this](const shared_ptr<ScrollBar>& bar) {
        if (!bar) return;
        auto classes = bar->getThemeClasses();
        classes.push_back(ScrollBarThemeClass::kTextArea);
        bar->setThemeClasses(classes);
        bar->setOwnerManaged(true);
        bar->setOnThicknessRequest([this](float v, bool fromTheme) { applyScrollbarThickness(v, fromTheme); });
    };
    setupManagedBar(m_vScrollBar);
    setupManagedBar(m_hScrollBar);
}

float TextArea::getCharWidth(const std::string& text, int byteIndex) {
    if (byteIndex < 0 || byteIndex >= (int)text.length() || !getTextRenderer() || !getFont()) {
        return 0;
    }

    int charLen = getUtf8CharLength(text[byteIndex]);
    if (byteIndex + charLen > (int)text.length()) {
        charLen = text.length() - byteIndex;
    }

    SSize size = getTextRenderer()->measureText(getFont(), text.substr(byteIndex, charLen));
    return size.width;
}

int TextArea::getLinePixelWidth(const std::string& line) {
    if (line.empty() || !getTextRenderer() || !getFont()) {
        return 0;
    }

    SSize size = getTextRenderer()->measureText(getFont(), line);
    return (int)size.width;
}

int TextArea::getByteIndexFromPixelX(const std::string& text, float pixelX) {
    if (text.empty()) {
        return 0;
    }

    if (!getTextRenderer() || !getFont()) {
        return 0;
    }

    if (pixelX <= 0) {
        return 0;
    }

    int fullWidth = getLinePixelWidth(text);
    if (pixelX >= fullWidth) {
        return (int)text.length();
    }

    int byteIndex = 0;

    while (byteIndex < (int)text.length()) {
        int charLen = getUtf8CharLength((unsigned char)text[byteIndex]);
        if (byteIndex + charLen > (int)text.length()) {
            charLen = text.length() - byteIndex;
        }

        int prefixWidth = 0;
        if (byteIndex > 0) {
            SSize size = getTextRenderer()->measureText(getFont(), text.substr(0, byteIndex));
            prefixWidth = (int)size.width;
        }

        int nextPrefixWidth = 0;
        SSize nextSize = getTextRenderer()->measureText(getFont(), text.substr(0, byteIndex + charLen));
        nextPrefixWidth = (int)nextSize.width;

        float charCenterX = (prefixWidth + nextPrefixWidth) / 2.0f;

        if (pixelX < charCenterX) {
            return byteIndex;
        }

        byteIndex += charLen;
    }

    return (int)text.length();
}

void TextArea::rebuildLines() {
    ++m_lineRebuildCount;
    m_lines.clear();
    m_lineStartPositions.clear();

    std::string text = getText();
    if (text.empty()) {
        m_lines.push_back("");
        m_lineStartPositions.push_back(0);
        return;
    }

    float availableWidth = getRect().width - getEffectiveScrollbarThickness() - 16.0f * getScaleXX();

    size_t start = 0;
    size_t newlinePos;
    int logicalLineStart = 0;

    while (start < text.length()) {
        newlinePos = text.find('\n', start);
        std::string line;
        int lineStartInText = (int)start;
        if (newlinePos == std::string::npos) {
            line = text.substr(start);
        } else {
            line = text.substr(start, newlinePos - start);
        }

        if (m_wordWrap && availableWidth > 0 && getTextRenderer() && getFont()) {
            if (line.empty()) {   // CR20261203002：空行也必须占一行（原实现跳过）
                m_lines.push_back("");
                m_lineStartPositions.push_back(lineStartInText);
            }
            std::string remaining = line;
            int wrapStartInLine = 0;
            while (!remaining.empty()) {
                m_lineStartPositions.push_back(lineStartInText + wrapStartInLine);

                int breakPos = (int)remaining.length();
                float lineWidth = 0;
                bool overflow = false;

                for (int i = 0; i <= (int)remaining.length(); ) {
                    int charLen = (i < (int)remaining.length()) ? getUtf8CharLength(remaining[i]) : 1;
                    std::string charStr = remaining.substr(i, charLen);

                    float charWidth = getCharWidth(remaining, i);

                    if (lineWidth + charWidth > availableWidth && i > 0) {
                        overflow = true;
                        breakPos = i;
                        for (int j = i - 1; j >= 0; --j) {
                            if (remaining[j] == ' ' || remaining[j] == '\t') {
                                breakPos = j;
                                break;
                            }
                        }
                        if (breakPos == i) {
                            breakPos = std::max(1, i - 1);
                        }
                        break;
                    }

                    lineWidth += charWidth;
                    i += charLen;
                }

                if (!overflow || breakPos == 0) {
                    m_lines.push_back(remaining);
                    break;
                } else {
                    m_lines.push_back(remaining.substr(0, breakPos));
                    wrapStartInLine += breakPos;
                    remaining = remaining.substr(breakPos);
                    while (!remaining.empty() && (remaining[0] == ' ' || remaining[0] == '\t')) {
                        remaining = remaining.substr(1);
                        wrapStartInLine++;
                    }
                }
            }
        } else {
            m_lines.push_back(line);
            m_lineStartPositions.push_back(lineStartInText);
        }

        if (newlinePos == std::string::npos) {
            break;
        }
        start = newlinePos + 1;
    }

    if (m_lines.empty()) {
        m_lines.push_back("");
        m_lineStartPositions.push_back(0);
    }

    std::string fullText = getText();
    if (!fullText.empty() && fullText.back() == '\n') {
        m_lines.push_back("");
        m_lineStartPositions.push_back((int)fullText.length());   // CR20261203002：末尾空行起点=文本长度
    }
}

void TextArea::applyScrollbarThickness(float v, bool fromTheme) {
    if (!std::isfinite(v) || v <= 0.0f) return;
    if (fromTheme) {
        m_scrollbarThicknessThemeSet = true;
        m_scrollbarThicknessTheme = v;
    } else {
        m_scrollbarThicknessExplicitSet = true;
        m_scrollbarThicknessExplicit = v;
    }
    updateVScrollBar();
    updateHScrollBar();
}

float TextArea::getStoredScrollbarThickness() const {
    if (m_scrollbarThicknessExplicitSet) return m_scrollbarThicknessExplicit;
    if (m_scrollbarThicknessThemeSet) return m_scrollbarThicknessTheme;
    return kDefaultScrollbarThickness;
}

float TextArea::getEffectiveScrollbarThickness() {
    const float stored = getStoredScrollbarThickness();
    const SRect r = getRect();
    const float maxV = std::max(kMinScrollbarThickness, std::min(r.width, r.height));
    return std::clamp(stored, kMinScrollbarThickness, maxV);
}

void TextArea::computeCornerInsets(float& insetX, float& insetY) {
    insetX = 0.0f;
    insetY = 0.0f;
    const SRect rect = getRect();
    const float sx = getScaleXX() > 0.0f ? getScaleXX() : 1.0f;
    const float sy = getScaleYY() > 0.0f ? getScaleYY() : 1.0f;
    const float minS = std::min(sx, sy);
    const float radiusPx = std::min(getCornerRadius() * minS,
                                    std::min(rect.width * sx, rect.height * sy) * 0.5f);
    if (radiusPx <= 0.0f) return;
    insetX = radiusPx / sx;
    insetY = radiusPx / sy;
}

void TextArea::syncCornerScrollBarInsets() {
    float insetX = 0.0f, insetY = 0.0f;
    computeCornerInsets(insetX, insetY);
    if (insetX != m_lastInsetX || insetY != m_lastInsetY) {
        updateVScrollBar();
        updateHScrollBar();
    }
}

void TextArea::recomputeScrollBars() {
    if (!m_vScrollBar || !m_hScrollBar) return;
    const SRect rect = getRect();
    if (rect.width <= 0.0f || rect.height <= 0.0f) return;

    const float sb = getEffectiveScrollbarThickness();
    m_vScrollBar->setThickness(sb);
    m_hScrollBar->setThickness(sb);
    float insetX = 0.0f, insetY = 0.0f;
    computeCornerInsets(insetX, insetY);
    m_lastInsetX = insetX;
    m_lastInsetY = insetY;

    const Margin margin = getMargin();
    const float scale = getScaleXX() > 0.0f ? getScaleXX() : 1.0f;
    const int marginX = (int)(margin.left * scale);
    const int marginRight = (int)(margin.right * scale);
    const int totalHeight = getTotalLines() * m_lineHeight;
    int maxLineWidth = 0;
    for (const auto& line : m_lines) {
        int lineWidth = getLinePixelWidth(line);
        if (lineWidth > maxLineWidth) maxLineWidth = lineWidth;
    }
    const int cursorWidth = (int)(2.0f * scale);
    const SRect drawRect = getDrawRect();

    auto availableHeightFor = [&](bool hVis) {
        int ah = (int)rect.height - (int)(margin.top + margin.bottom);
        if (hVis) ah -= (int)sb;
        return ah;
    };
    auto needV = [&](bool hVis) {
        return totalHeight > availableHeightFor(hVis);
    };
    auto availableWidthFor = [&](bool vVis) {
        int aw = (int)drawRect.width - marginX - marginRight;
        if (vVis) aw -= (int)(sb * scale);
        return aw;
    };
    auto needH = [&](bool vVis) {
        const int accumulatedWidth = availableWidthFor(vVis);
        return !m_wordWrap && (maxLineWidth + cursorWidth > accumulatedWidth);
    };
    auto vRectFor = [&](bool hVis) {
        const float baseBottom = rect.height - (hVis ? sb : 0.0f);
        const float top = std::max(0.0f, insetY);
        const float bottom = std::min(baseBottom, rect.height - insetY);
        const float h = std::max(0.0f, bottom - top);
        return SRect(rect.width - sb, top, sb, h);
    };
    auto hRectFor = [&](bool vVis) {
        const float baseRight = rect.width - (vVis ? sb : 0.0f);
        const float left = std::max(0.0f, insetX);
        const float right = std::min(baseRight, rect.width - insetX);
        const float w = std::max(0.0f, right - left);
        return SRect(left, rect.height - sb, w, sb);
    };

    bool vVis = m_vScrollBar->getVisible();
    bool hVis = m_hScrollBar->getVisible();
    for (int i = 0; i < 4; ++i) {
        const bool nv = needV(hVis);
        const bool nh = needH(nv);
        if (nv == vVis && nh == hVis) break;
        vVis = nv;
        hVis = nh;
    }
    bool vCornerHidden = false;
    bool hCornerHidden = false;
    if (vVis && vRectFor(hVis).height <= 0.0f) { vVis = false; vCornerHidden = true; }
    if (hVis && hRectFor(vVis).width <= 0.0f) { hVis = false; hCornerHidden = true; }
    if (vCornerHidden) {
        hVis = needH(false) && hRectFor(false).width > 0.0f;
    }
    if (hCornerHidden && !vCornerHidden) {
        vVis = needV(false) && vRectFor(false).height > 0.0f;
    }

    if (vVis) {
        const int availableHeight = availableHeightFor(hVis);
        int maxScroll = totalHeight - availableHeight;
        if (maxScroll < 0) maxScroll = 0;
        if (m_scrollY > maxScroll) m_scrollY = maxScroll;
        if (m_scrollY < 0) m_scrollY = 0;
        m_vScrollBar->setVisible(true);
        m_vScrollBar->setRange(0, maxScroll);
        m_vScrollBar->setPageSize(availableHeight);
        m_updatingScrollBar = true;
        m_vScrollBar->setValue((float)m_scrollY);
        m_updatingScrollBar = false;
    } else {
        m_vScrollBar->setVisible(false);
        m_scrollY = 0;
    }

    if (hVis) {
        const int availableWidth = availableWidthFor(vVis);
        int range = maxLineWidth + cursorWidth - availableWidth;
        if (range < 0) range = 0;
        if (m_scrollX > range) m_scrollX = range;
        if (m_scrollX < 0) m_scrollX = 0;
        m_hScrollBar->setVisible(true);
        m_hScrollBar->setRange(0, range);
        m_hScrollBar->setPageSize(availableWidth);
        m_updatingScrollBar = true;
        m_hScrollBar->setValue((float)m_scrollX);
        m_updatingScrollBar = false;
    } else {
        m_hScrollBar->setVisible(false);
        m_scrollX = 0;
    }

    m_vScrollBar->setRect(vRectFor(hVis));
    m_hScrollBar->setRect(hRectFor(vVis));
}

void TextArea::updateVScrollBar() {
    recomputeScrollBars();
}

void TextArea::updateHScrollBar() {
    recomputeScrollBars();
}

void TextArea::setScrollX(int x) {
    if (!m_hScrollBar) return;

    int maxScroll = (int)m_hScrollBar->getMaxValue();

    m_scrollX = std::max(0, std::min(x, maxScroll));

    if (!m_updatingScrollBar) {
        m_updatingScrollBar = true;
        m_hScrollBar->setValue((float)m_scrollX);
        m_updatingScrollBar = false;
    }
}

int TextArea::getVisibleLines() {
    SRect rect = getRect();
    if (rect.height <= 0 || m_lineHeight <= 0) return 0;
    Margin margin = getMargin();
    int availableHeight = (int)rect.height - (int)(margin.top + margin.bottom);
    float hThickness = m_hScrollBar ? m_hScrollBar->getThickness() : 16.0f;
    if (m_hScrollBar && m_hScrollBar->getVisible()) {
        availableHeight -= (int)hThickness;
    }
    return (int)(availableHeight / m_lineHeight);
}

// 行高自适应：默认 = 当前字号实际字体高度（屏幕）/ 垂直复合（本地单位），
// 保证缩放后行距 ≥ 字高不重叠；setLineHeight 显式定制后不再自动跟随。
void TextArea::refreshLineHeightFromFont() {
    m_lastFontForLineHeight = getFont();
    if (m_lineHeightCustom) return;
    TextRenderer* renderer = getTextRenderer();
    if (renderer == nullptr || getFont() == nullptr) return;
    int fontHeight = renderer->getFontHeight(getFont());
    if (fontHeight > 0) {
        m_lineHeight = std::max(1, (int)(fontHeight / getScaleYY()));
    }
}

void TextArea::flushScaleLayout() {
    if (!m_scaleLayoutDirty) return;
    // CR16001-CR1：不可见/解析期延迟/新字号字体尚未加载完成时保留 dirty，
    // 禁止用旧字体重建换行缓存/滚动范围；待可见且字体就绪后统一 flush。
    if (!m_visible) return;
    if (ControlImpl::isDeferredRecreate()) return;
    if (!isFontLoadedForCurrentScale()) return;
    m_scaleLayoutDirty = false;
    refreshLineHeightFromFont();
    rebuildLines();
    m_lastTextForRebuild = m_text;
    updateVScrollBar();
    updateHScrollBar();
    ensureCursorVisible();
}

void TextArea::update(void) {
    if (!getEnable()) return;   // enable 守卫（disabled 时不重建）
    EditBox::update();

    // 字体切换（含可见后延迟加载/重试成功）必须完整重建换行/滚动/光标，
    // 不能只刷新行高与滚动条；不可见或目标字体尚未就绪时保留 dirty 延后。
    if (getFont() != m_lastFontForLineHeight) {
        if (!m_visible || !isFontLoadedForCurrentScale()) {
            m_scaleLayoutDirty = true;
        } else {
            refreshLineHeightFromFont();
            rebuildLines();
            m_lastTextForRebuild = m_text;
            updateVScrollBar();
            updateHScrollBar();
            ensureCursorVisible();
            m_scaleLayoutDirty = false;
        }
    } else {
        flushScaleLayout();
    }
    syncCornerScrollBarInsets();

    if (m_text != m_lastTextForRebuild) {
        m_lastTextForRebuild = m_text;
        rebuildLines();
        updateVScrollBar();
        updateHScrollBar();
    }

    if (m_vScrollBar && m_vScrollBar->getVisible()) {
        m_vScrollBar->update();
    }

    if (m_hScrollBar && m_hScrollBar->getVisible()) {
        m_hScrollBar->update();
    }
}

void TextArea::draw(void) {
    if (!m_visible) return;

    flushScaleLayout();
    syncCornerScrollBarInsets();
    ControlImpl::beforeDraw();

    if (m_lines.empty() || m_lineStartPositions.empty()) {
        rebuildLines();
    }

    SRect drawRect = getDrawRect();
    float scaleX = getScaleXX();
    float scaleY = getScaleYY();

    if (drawRect.width <= 0 || drawRect.height <= 0 || m_lineHeight <= 0) {
        return;
    }

    if (m_hScrollBar && m_hScrollBar->getVisible()) {
        m_hScrollBar->draw();
    }

    if (m_vScrollBar && m_vScrollBar->getVisible()) {
        m_updatingScrollBar = true;
        m_vScrollBar->setValue((float)m_scrollY);
        m_updatingScrollBar = false;
        m_vScrollBar->draw();
    }

    int clipWidth = (int)drawRect.width;
    int clipHeight = (int)drawRect.height;
    Margin margin = getMargin();
    float marginX = margin.left * scaleX;
    float marginY = margin.top * scaleY;
    float marginRight = margin.right * scaleX;
    float marginBottom = margin.bottom * scaleY;
    clipHeight -= (int)(marginY + marginBottom);
    float vThickness = m_vScrollBar ? m_vScrollBar->getThickness() : 16.0f;
    float hThickness = m_hScrollBar ? m_hScrollBar->getThickness() : 16.0f;
    if (m_vScrollBar && m_vScrollBar->getVisible()) {
        clipWidth -= (int)(vThickness * scaleX);
    }
    if (m_hScrollBar && m_hScrollBar->getVisible()) {
        clipHeight -= (int)(hThickness * scaleY);
    }
    SRect clipRect(drawRect.left + marginX, drawRect.top + marginY,
                   (float)(clipWidth - (int)(marginX + marginRight)), (float)clipHeight);
    GET_RENDERDEVICE->pushClipRect(clipRect);

    int startLine = 0;
    int endLine = getTotalLines();
    int availableHeight = (int)drawRect.height;
    availableHeight -= (int)(marginY + marginBottom);
    if (m_hScrollBar && m_hScrollBar->getVisible()) {
        availableHeight -= (int)(hThickness * scaleY);
    }
    float fontHeight = (getTextRenderer() && getFont())
        ? (float)getTextRenderer()->getFontHeight(getFont()) : m_fontSize * scaleY;
    if (m_lineHeight > 0) {
        startLine = m_scrollY / m_lineHeight;
        int visibleLines = availableHeight / m_lineHeight;
        endLine = std::min(startLine + visibleLines + 1, getTotalLines());
    }

    // CR20261215003：空文本时按多行绘制 placeholder（不修改 m_lines / 滚动条测量）
    if (m_text.empty() && !m_placeholderText.empty() && getTextRenderer() && getFont()) {
        const SColor placeholderColor = resolvePlaceholderColor();
        const float textStartX = drawRect.left + marginX - static_cast<float>(m_scrollX);
        const size_t textLen = m_placeholderText.size();
        size_t lineStart = 0;
        int lineIndex = 0;
        while (true) {
            const size_t newlinePos = m_placeholderText.find('\n', lineStart);
            const size_t lineEnd = (newlinePos == std::string::npos) ? textLen : newlinePos;
            size_t lineLength = lineEnd - lineStart;
            if (lineLength > 0 && m_placeholderText[lineStart + lineLength - 1] == '\r') {
                --lineLength;
            }
            if (lineLength > 0) {
                const float y = drawRect.top + (lineIndex * m_lineHeight) * scaleY
                                - m_scrollY * scaleY + marginY;
                getTextRenderer()->drawText(getFont(),
                    m_placeholderText.substr(lineStart, lineLength),
                    textStartX, y, placeholderColor);
            }
            if (newlinePos == std::string::npos) break;
            lineStart = newlinePos + 1;
            ++lineIndex;
        }
    }

    if (hasSelection()) {
        int selStart = std::min(m_selectionStart, m_selectionEnd);
        int selEnd = std::max(m_selectionStart, m_selectionEnd);

        GET_RENDERDEVICE->setBlendMode(BlendMode::Blend);
        for (int i = startLine; i < endLine && i < getTotalLines(); ++i) {
            float y = drawRect.top + (i * m_lineHeight) * scaleY - m_scrollY * scaleY + marginY;

            if (i >= (int)m_lineStartPositions.size()) continue;
            int lineStartByte = m_lineStartPositions[i];
            int lineEndByte = lineStartByte + (int)m_lines[i].length();

            if (selEnd <= lineStartByte || selStart > lineEndByte) {
                continue;
            }

            int selStartInLine = std::max(0, selStart - lineStartByte);
            int selEndInLine = std::min((int)m_lines[i].length(), selEnd - lineStartByte);

            if (selStartInLine >= selEndInLine) continue;

            float selStartX = drawRect.left + marginX - (float)m_scrollX;
            std::string textBeforeSel = m_lines[i].substr(0, selStartInLine);
            if (!textBeforeSel.empty() && getTextRenderer() && getFont()) {
                SSize size = getTextRenderer()->measureText(getFont(), textBeforeSel);
                selStartX += size.width;
            }

            float selEndX = selStartX;
            std::string selectedText = m_lines[i].substr(selStartInLine, selEndInLine - selStartInLine);
            if (!selectedText.empty() && getTextRenderer() && getFont()) {
                SSize size = getTextRenderer()->measureText(getFont(), selectedText);
                selEndX += size.width;
            }

            SRect selRect(selStartX, y - marginY / 2, selEndX - selStartX, fontHeight + marginY);
            GET_RENDERDEVICE->setDrawColor(SColor(173, 214, 255, 128));
            GET_RENDERDEVICE->fillRect(selRect);
        }
        GET_RENDERDEVICE->setBlendMode(BlendMode::None);
    }

    for (int i = startLine; i < endLine; ++i) {
        if (i >= getTotalLines()) break;

        float y = drawRect.top + (i * m_lineHeight) * scaleY - m_scrollY * scaleY + marginY;

        if (!m_lines[i].empty()) {
            std::string displayLine = m_lines[i];
            if (isPasswordMode()) {
                displayLine = std::string(displayLine.length(), '*');
            }

            if (getTextRenderer() && getFont()) {
                SColor textColor = m_textColor.getNormal();
                float textStartX = drawRect.left + marginX - (float)m_scrollX;
                getTextRenderer()->drawText(getFont(), displayLine, textStartX, y, textColor);
            }
        }
    }

    int cursorByteIndex = getCursorPosition();

    int byteIndexInLine = 0;
    int currentLine = getCursorLayoutLine(cursorByteIndex, &byteIndexInLine);

    float cursorY = drawRect.top + (currentLine * m_lineHeight) * scaleY - m_scrollY * scaleY + marginY;
    float cursorH = fontHeight;

    std::string textOnCurrentLine;
    if (currentLine < getTotalLines() && currentLine < (int)m_lines.size()) {
        textOnCurrentLine = m_lines[currentLine].substr(0, std::min(byteIndexInLine, (int)m_lines[currentLine].length()));
    }

    int cursorX = (int)(drawRect.left + marginX - m_scrollX);
    if (!textOnCurrentLine.empty() && getTextRenderer() && getFont()) {
        SSize size = getTextRenderer()->measureText(getFont(), textOnCurrentLine);
        cursorX += (int)size.width;
    }

    if (m_focused && m_cursorVisible && cursorY >= drawRect.top && cursorY + cursorH <= drawRect.top + drawRect.height) {
        SRect cursorRect((float)cursorX, cursorY, 2.0f * scaleX, cursorH);
        GET_RENDERDEVICE->setDrawColor(m_textColor.getNormal());
        GET_RENDERDEVICE->fillRect(cursorRect);
    }

    GET_RENDERDEVICE->popClipRect();

    afterDraw();
}

void TextArea::setTabIndent(bool enable) {
    if (m_tabIndent == enable) return;
    m_tabIndent = enable;
    breakUndoMergeGroup();
}

bool TextArea::setTabWidth(int width) {
    if (width < kMinTabWidth || width > kMaxTabWidth) return false;
    if (m_tabWidth != width) {
        m_tabWidth = width;
        breakUndoMergeGroup();
    }
    return true;
}

namespace {
int taStrictUtf8SeqLen(const std::string& text, size_t pos, size_t lineEnd) {
    const size_t size = std::min(text.size(), lineEnd);
    if (pos >= size) return 1;
    const unsigned char c = static_cast<unsigned char>(text[pos]);
    auto isCont = [&](size_t idx) -> bool {
        return idx < size && (static_cast<unsigned char>(text[idx]) & 0xC0) == 0x80;
    };
    if (c < 0x80) return 1;
    if (c >= 0xC2 && c <= 0xDF) return isCont(pos + 1) ? 2 : 1;
    if (c >= 0xE0 && c <= 0xEF) {
        if (!isCont(pos + 1) || !isCont(pos + 2)) return 1;
        const unsigned char c1 = static_cast<unsigned char>(text[pos + 1]);
        if (c == 0xE0 && c1 < 0xA0) return 1;
        if (c == 0xED && c1 >= 0xA0) return 1;
        return 3;
    }
    if (c >= 0xF0 && c <= 0xF4) {
        if (!isCont(pos + 1) || !isCont(pos + 2) || !isCont(pos + 3)) return 1;
        const unsigned char c1 = static_cast<unsigned char>(text[pos + 1]);
        if (c == 0xF0 && c1 < 0x90) return 1;
        if (c == 0xF4 && c1 >= 0x90) return 1;
        return 4;
    }
    return 1;
}
std::uint32_t taDecodeUtf8(const std::string& text, int pos, int len) {
    const unsigned char b0 = static_cast<unsigned char>(text[static_cast<size_t>(pos)]);
    const unsigned char b1 = static_cast<unsigned char>(text[static_cast<size_t>(pos + 1)]);
    if (len == 2) return ((static_cast<std::uint32_t>(b0) & 0x1Fu) << 6) | (static_cast<std::uint32_t>(b1) & 0x3Fu);
    const unsigned char b2 = static_cast<unsigned char>(text[static_cast<size_t>(pos + 2)]);
    if (len == 3) {
        return ((static_cast<std::uint32_t>(b0) & 0x0Fu) << 12) |
               ((static_cast<std::uint32_t>(b1) & 0x3Fu) << 6) |
               (static_cast<std::uint32_t>(b2) & 0x3Fu);
    }
    const unsigned char b3 = static_cast<unsigned char>(text[static_cast<size_t>(pos + 3)]);
    return ((static_cast<std::uint32_t>(b0) & 0x07u) << 18) |
           ((static_cast<std::uint32_t>(b1) & 0x3Fu) << 12) |
           ((static_cast<std::uint32_t>(b2) & 0x3Fu) << 6) |
           (static_cast<std::uint32_t>(b3) & 0x3Fu);
}
int taColumnAt(const std::string& text, int lineStart, int offset, int tabWidth) {
    const int size = static_cast<int>(text.size());
    if (lineStart < 0) lineStart = 0;
    if (lineStart > size) lineStart = size;
    int lineEnd = lineStart;
    while (lineEnd < size && text[lineEnd] != '\n') ++lineEnd;
    offset = std::max(lineStart, std::min(offset, lineEnd));
    int col = 0;
    int pos = lineStart;
    while (pos < offset) {
        if (text[pos] == '\t') {
            col += tabWidth - (col % tabWidth);
            ++pos;
        } else if (static_cast<unsigned char>(text[pos]) < 0x80) {
            col += 1;
            ++pos;
        } else {
            const int len = taStrictUtf8SeqLen(text, static_cast<size_t>(pos), static_cast<size_t>(lineEnd));
            if (len <= 1) { col += 1; ++pos; }
            else if (pos + len > offset) { break; }
            else {
                col += ui_unicode_width_detail::unicodeDisplayWidth(taDecodeUtf8(text, pos, len));
                pos += len;
            }
        }
    }
    return col;
}

int taSnapBoundaryForward(const std::string& text, int offset) {
    const int size = static_cast<int>(text.size());
    if (offset < 0) return 0;
    if (offset > size) return size;
    if (offset <= 0 || offset >= size) return offset;
    for (int back = 1; back <= 3 && offset - back >= 0; ++back) {
        const int start = offset - back;
        const int len = taStrictUtf8SeqLen(text, static_cast<size_t>(start), text.size());
        if (len >= 2 && start < offset && offset < start + len) return start + len;
    }
    return offset;
}

std::vector<int> taLineStarts(const std::string& text) {
    std::vector<int> starts;
    starts.push_back(0);
    for (int i = 0; i < static_cast<int>(text.size()); ++i) {
        if (text[i] == '\n') starts.push_back(i + 1);
    }
    return starts;
}

int taLineOf(const std::string& text, int offset, const std::vector<int>& starts) {
    const int size = static_cast<int>(text.size());
    offset = std::max(0, std::min(offset, size));
    int line = 0;
    for (size_t i = 0; i + 1 < starts.size(); ++i) {
        if (starts[i + 1] <= offset) ++line; else break;
    }
    return line;
}

int taLineEnd(const std::string& text, int line, const std::vector<int>& starts) {
    if (line + 1 < static_cast<int>(starts.size())) return starts[static_cast<size_t>(line + 1)] - 1;
    return static_cast<int>(text.size());
}
}

bool TextArea::handleTabKey(bool shiftPressed) {
    if (!m_focused || !m_enable || !m_visible || !m_tabIndent || isReadOnly()) return false;
    if (!isUndoRedoAllowed()) return false;
    return applyTabIndent(shiftPressed);
}

bool TextArea::applyTabIndent(bool shiftPressed) {
    if (!isUndoRedoAllowed()) return false;
    const int size = static_cast<int>(m_text.size());
    int wc = taSnapBoundaryForward(m_text, m_cursorPosition);
    int ws = taSnapBoundaryForward(m_text, m_selectionStart);
    int we = taSnapBoundaryForward(m_text, m_selectionEnd);
    const bool hasSel = (ws != we);
    int low = hasSel ? std::min(ws, we) : wc;
    int high = hasSel ? std::max(ws, we) : wc;
    low = std::max(0, std::min(low, size));
    high = std::max(low, std::min(high, size));
    const int tabWidth = m_tabWidth;
    const std::vector<int> starts = taLineStarts(m_text);

    if (!shiftPressed) {
        if (!hasSel) {
            const int line = taLineOf(m_text, low, starts);
            const int lineStart = starts[static_cast<size_t>(line)];
            const int col = taColumnAt(m_text, lineStart, low, tabWidth);
            const int count = tabWidth - (col % tabWidth);
            TextEditHunk h;
            h.startBefore = low;
            h.startAfter = low;
            h.inserted.assign(static_cast<size_t>(count), ' ');
            EditSelectionState after;
            after.cursor = after.selectionStart = after.selectionEnd = low + count;
            commitTextEdit({ h }, after, TextEditMergeKind::None, false);
            return true;
        }
        const bool multiline = m_text.find('\n', static_cast<size_t>(low)) < static_cast<size_t>(high);
        if (!multiline) {
            const int line = taLineOf(m_text, low, starts);
            const int lineStart = starts[static_cast<size_t>(line)];
            const int col = taColumnAt(m_text, lineStart, low, tabWidth);
            const int count = tabWidth - (col % tabWidth);
            std::string spaces(static_cast<size_t>(count), ' ');
            const std::string selected = m_text.substr(static_cast<size_t>(low), static_cast<size_t>(high - low));
            EditSelectionState after;
            after.cursor = after.selectionStart = after.selectionEnd = low + count;
            if (selected == spaces) {
                commitSelectionOnly(after);
                return true;
            }
            TextEditHunk h;
            h.startBefore = low;
            h.startAfter = low;
            h.removed = selected;
            h.inserted = spaces;
            commitTextEdit({ h }, after, TextEditMergeKind::None, false);
            return true;
        }
        const int lineLow = taLineOf(m_text, low, starts);
        const int lineHigh = taLineOf(m_text, high - 1, starts);
        struct Pending { int wsEnd; int k; };
        std::vector<Pending> pending;
        std::vector<TextEditHunk> hunks;
        for (int line = lineLow; line <= lineHigh; ++line) {
            const int lineStart = starts[static_cast<size_t>(line)];
            const int lineEnd = taLineEnd(m_text, line, starts);
            int wsEnd = lineStart;
            while (wsEnd < lineEnd && (m_text[wsEnd] == ' ' || m_text[wsEnd] == '\t')) ++wsEnd;
            const int leadCol = taColumnAt(m_text, lineStart, wsEnd, tabWidth);
            int k = tabWidth - (leadCol % tabWidth);
            if (k < 1) k = tabWidth;
            pending.push_back({ wsEnd, k });
            TextEditHunk h;
            h.startBefore = wsEnd;
            h.startAfter = wsEnd;
            h.inserted.assign(static_cast<size_t>(k), ' ');
            hunks.push_back(std::move(h));
        }
        auto mapPos = [&](int p) {
            int delta = 0;
            for (const auto& item : pending) {
                if (item.wsEnd <= p) delta += item.k;
            }
            return p + delta;
        };
        EditSelectionState after;
        after.cursor = mapPos(wc);
        after.selectionStart = mapPos(ws);
        after.selectionEnd = mapPos(we);
        commitTextEdit(std::move(hunks), after, TextEditMergeKind::None, false);
        return true;
    }

    const int lineLow = hasSel ? taLineOf(m_text, low, starts) : taLineOf(m_text, wc, starts);
    const int lineHigh = hasSel ? taLineOf(m_text, high - 1, starts) : lineLow;
    struct RemoveHunk { int start; int len; };
    std::vector<RemoveHunk> removes;
    std::vector<TextEditHunk> hunks;
    for (int line = lineLow; line <= lineHigh; ++line) {
        const int lineStart = starts[static_cast<size_t>(line)];
        const int lineEnd = taLineEnd(m_text, line, starts);
        int removeLen = 0;
        if (lineStart < lineEnd && m_text[lineStart] == '\t') {
            removeLen = 1;
        } else {
            int spaces = 0;
            while (lineStart + spaces < lineEnd && m_text[lineStart + spaces] == ' ') ++spaces;
            removeLen = std::min(spaces, tabWidth);
        }
        if (removeLen <= 0) continue;
        removes.push_back({ lineStart, removeLen });
        TextEditHunk h;
        h.startBefore = lineStart;
        h.startAfter = lineStart;
        h.removed = m_text.substr(static_cast<size_t>(lineStart), static_cast<size_t>(removeLen));
        hunks.push_back(std::move(h));
    }
    if (hunks.empty()) {
        breakUndoMergeGroup();
        return true;
    }
    auto mapDeleted = [&](int p) {
        int removedBefore = 0;
        for (const auto& r : removes) {
            if (p < r.start) return p - removedBefore;
            if (p < r.start + r.len) return r.start - removedBefore;
            removedBefore += r.len;
        }
        return p - removedBefore;
    };
    EditSelectionState after;
    after.cursor = mapDeleted(wc);
    after.selectionStart = mapDeleted(ws);
    after.selectionEnd = mapDeleted(we);
    commitTextEdit(std::move(hunks), after, TextEditMergeKind::None, false);
    return true;
}

bool TextArea::handleEvent(shared_ptr<Event> event) {
    if (!m_enable || !m_visible) return false;

    if (event->m_type == EventType::TextInput) {
        if (m_focused && !isReadOnly()) {   // P0-83：只读禁输入（继承 EditBox 只读）
            std::string text(event->textInput.text);
            std::string filtered;
            for (char c : text) {
                if (c == '\r') continue;
                if (static_cast<unsigned char>(c) < 0x20 && c != '\t') continue;
                filtered += c;
            }
            if (!filtered.empty()) {
                insertTextFromTyping(filtered);
            }
            ensureSelectionVisible();
            return true;
        }
    }

    if (event->m_type == EventType::KeyDown && !m_focused) {
        return false;
    }

    if (event->m_type == EventType::KeyDown) {
        const auto& keyData = event->keyEvent;
        if (keyData.keycode == KeyCode::Return || keyData.keycode == KeyCode::KPEnter) {
                if (!isUndoRedoAllowed()) return true;
                const int cursor = std::max(0, std::min(m_cursorPosition, static_cast<int>(m_text.size())));
                TextEditHunk h;
                h.startBefore = cursor;
                h.startAfter = cursor;
                h.inserted = "\n";
                EditSelectionState after;
                after.cursor = cursor + 1;
                after.selectionStart = m_selectionStart;
                after.selectionEnd = m_selectionEnd;
                commitTextEdit({ h }, after, TextEditMergeKind::None, false);
                return true;
            }
        }

    {
        auto getMousePos = [&]() -> SPoint {
            switch (event->m_type) {
                case EventType::MouseMove: return SPoint(event->mousePos.x, event->mousePos.y);
                default: return SPoint(event->mouseButton.x, event->mouseButton.y);
            }
        };
        bool isMouseEvent = event->m_type == EventType::MouseDown ||
                           event->m_type == EventType::MouseUp ||
                           event->m_type == EventType::MouseMove;

        if (m_vScrollBar && m_vScrollBar->getVisible() && isMouseEvent) {
            bool isDragging = m_vScrollBar->isDragging();
            SPoint pos = getMousePos();
            if (isDragging || m_vScrollBar->isContainsPoint(pos.x, pos.y)) {
                if (m_vScrollBar->handleEvent(event)) {
                    breakUndoMergeGroup();
                    return true;
                }
            }
        }

        if (m_hScrollBar && m_hScrollBar->getVisible() && isMouseEvent) {
            bool isDragging = m_hScrollBar->isDragging();
            SPoint pos = getMousePos();
            if (isDragging || m_hScrollBar->isContainsPoint(pos.x, pos.y)) {
                if (m_hScrollBar->handleEvent(event)) {
                    breakUndoMergeGroup();
                    return true;
                }
            }
        }
    }

    if (event->m_type == EventType::MouseDown && event->mouseButton.button == MouseButton::Left) {
        if (isContainsPoint(event->mouseButton.x, event->mouseButton.y)) {
                breakUndoMergeGroup();
                setFocused(true);

                SRect drawRect = getDrawRect();
                float scaleX = getScaleXX();
                float scaleY = getScaleYY();
                Margin margin = getMargin();
                float marginX = margin.left * scaleX;
                float baseX = drawRect.left + marginX - (float)m_scrollX;
                float relX = event->mouseButton.x - baseX;
                float relY = (event->mouseButton.y - drawRect.top) / scaleY + m_scrollY;
                int targetLine = (int)(relY / m_lineHeight);
                targetLine = std::max(0, std::min(targetLine, getTotalLines() - 1));

                int targetByteIndex = 0;
                if (targetLine < getTotalLines() && targetLine < (int)m_lines.size()) {
                    std::string& targetLineText = m_lines[targetLine];
                    targetByteIndex = getByteIndexFromPixelX(targetLineText, relX);
                }

                int targetPos = 0;
                if (targetLine < (int)m_lineStartPositions.size()) {
                    targetPos = m_lineStartPositions[targetLine];
                }
                targetPos += targetByteIndex;

                KeyMod mod = getInputBackend() ? getInputBackend()->getModState() : KeyMod::None;
                bool shiftPressed = isModSet(mod, KeyMod::Shift);

                if (shiftPressed) {
                    m_selectionEnd = targetPos;
                    m_cursorPosition = targetPos;
                } else {
                    m_cursorPosition = targetPos;
                    clearSelection();
                }

                m_cursorVisible = true;
                m_cursorBlinkTime = 0;
                m_isDragging = true;
                m_dragStartPosition = targetPos;
                updateTextOffset();
                ensureCursorVisible();

                return true;
            }
    }

    if (event->m_type == EventType::MouseWheel) {
        if (!isContainsPoint(event->mouseWheel.x, event->mouseWheel.y)) {
            return false;
        }
        // 内容未超视口（滚动条隐藏 = 无滚动余量）：透传给容器滚动，不空转消费
        if (!m_vScrollBar || !m_vScrollBar->getVisible()) {
            return false;
        }
        int scrollAmount = (int)(event->mouseWheel.scrollY * m_lineHeight * 3);
        setScrollY(m_scrollY - scrollAmount);
        return true;
    }

    if (event->m_type == EventType::MouseMove) {
        if (m_focused && m_isDragging) {
            breakUndoMergeGroup();
            SRect drawRect = getDrawRect();
            float scaleX = getScaleXX();
            float scaleY = getScaleYY();
            Margin margin = getMargin();
            float marginX = margin.left * scaleX;
            float baseX = drawRect.left + marginX - (float)m_scrollX;
            float relX = event->mousePos.x - baseX;
            float relY = (event->mousePos.y - drawRect.top) / scaleY + m_scrollY;
            int targetLine = (int)(relY / m_lineHeight);
            targetLine = std::max(0, std::min(targetLine, getTotalLines() - 1));

            int targetByteIndex = 0;
            if (targetLine < getTotalLines() && targetLine < (int)m_lines.size()) {
                std::string& targetLineText = m_lines[targetLine];
                targetByteIndex = getByteIndexFromPixelX(targetLineText, relX);
            }

            int targetPos = 0;
            if (targetLine < (int)m_lineStartPositions.size()) {
                targetPos = m_lineStartPositions[targetLine];
            }
            targetPos += targetByteIndex;

            m_cursorPosition = targetPos;
            m_selectionStart = m_dragStartPosition;
            m_selectionEnd = targetPos;
            if (m_selectionEnd < m_selectionStart) {
                m_selectionEnd = m_selectionStart;
                m_selectionStart = targetPos;
            }
            ensureCursorVisible();
            ensureCursorHorizontalVisible();
            return true;
        }
    }

    if (event->m_type == EventType::MouseUp && event->mouseButton.button == MouseButton::Left) {
        m_isDragging = false;
    }

    if (event->m_type == EventType::KeyDown) {
        if (isFocused()) {
            const auto& keyData = event->keyEvent;

            if (keyData.keycode == KeyCode::Tab && !isModSet(keyData.mod, KeyMod::Ctrl)) {
                if (handleTabKey(isModSet(keyData.mod, KeyMod::Shift))) return true;
            }
            if (handleUndoRedoKey(keyData)) return true;

            if (isModSet(keyData.mod, KeyMod::Ctrl) && (keyData.keycode == KeyCode::C || keyData.keycode == KeyCode::V || keyData.keycode == KeyCode::X)) {
                if (keyData.keycode == KeyCode::C) {
                    copy();
                    return true;
                }
                if (keyData.keycode == KeyCode::V) {
                    if (isReadOnly()) return true;
                    paste();
                    return true;
                }
                if (keyData.keycode == KeyCode::X) {
                    if (isReadOnly()) return true;
                    cut();
                    return true;
                }
            }

            if (keyData.keycode == KeyCode::Up) {
                breakUndoMergeGroup();
                int currentLine = 0;
                int byteIndexInLine = 0;
                for (int i = 0; i < getTotalLines() && i < (int)m_lineStartPositions.size(); ++i) {
                    int lineStart = m_lineStartPositions[i];
                    int lineEnd;
                    if (i + 1 < getTotalLines()) {
                        lineEnd = m_lineStartPositions[i + 1];
                    } else {
                        lineEnd = (int)m_text.length();
                    }

                    if (m_cursorPosition >= lineStart && m_cursorPosition < lineEnd) {
                        currentLine = i;
                        byteIndexInLine = m_cursorPosition - lineStart;
                        break;
                    }

                    if (m_cursorPosition == lineEnd) {
                        if (m_cursorPosition > 0 && m_cursorPosition <= (int)m_text.length() && m_text[m_cursorPosition - 1] == '\n') {
                            if (i + 1 < getTotalLines()) {
                                currentLine = i + 1;
                                byteIndexInLine = 0;
                            } else {
                                currentLine = i;
                                byteIndexInLine = (int)m_lines[i].length();
                            }
                        } else {
                            currentLine = i;
                            byteIndexInLine = (int)m_lines[i].length();
                        }
                        break;
                    }
                }

                if (currentLine <= 0) return true;

                float scale = getScaleXX();
                Margin margin = getMargin();
                float marginX = margin.left * scale;
                float baseX = getDrawRect().left + marginX;

                std::string currentLineText = (currentLine < (int)m_lines.size()) ? m_lines[currentLine] : "";
                float cursorX = baseX;
                for (int i = 0; i < byteIndexInLine && i < (int)currentLineText.length(); ++i) {
                    cursorX += getCharWidth(currentLineText, i);
                }

                std::string targetLine = m_lines[currentLine - 1];
                int bestByteIndex = 0;
                float bestDiff = FLT_MAX;
                float x = baseX;
                for (int i = 0; i <= (int)targetLine.length(); ++i) {
                    float diff = fabs(x - cursorX);
                    if (diff < bestDiff) {
                        bestDiff = diff;
                        bestByteIndex = i;
                    }
                    if (i < (int)targetLine.length()) {
                        x += getCharWidth(targetLine, i);
                    }
                }

                int newCursorPos = m_lineStartPositions[currentLine - 1] + bestByteIndex;

                bool shiftPressed = isModSet(keyData.mod, KeyMod::Shift);
                if (shiftPressed) {
                    if (!hasSelection()) {
                        m_selectionStart = m_cursorPosition;
                    }
                    m_selectionEnd = newCursorPos;
                }
                m_cursorPosition = newCursorPos;
                ensureCursorVisible();
                return true;
            }

            if (keyData.keycode == KeyCode::Down) {
                breakUndoMergeGroup();
                int currentLine = 0;
                int byteIndexInLine = 0;
                for (int i = 0; i < getTotalLines() && i < (int)m_lineStartPositions.size(); ++i) {
                    int lineStart = m_lineStartPositions[i];
                    int lineEnd;
                    if (i + 1 < getTotalLines()) {
                        lineEnd = m_lineStartPositions[i + 1];
                    } else {
                        lineEnd = (int)m_text.length();
                    }

                    if (m_cursorPosition >= lineStart && m_cursorPosition < lineEnd) {
                        currentLine = i;
                        byteIndexInLine = m_cursorPosition - lineStart;
                        break;
                    }

                    if (m_cursorPosition == lineEnd) {
                        if (m_cursorPosition > 0 && m_cursorPosition <= (int)m_text.length() && m_text[m_cursorPosition - 1] == '\n') {
                            if (i + 1 < getTotalLines()) {
                                currentLine = i + 1;
                                byteIndexInLine = 0;
                            } else {
                                currentLine = i;
                                byteIndexInLine = (int)m_lines[i].length();
                            }
                        } else {
                            currentLine = i;
                            byteIndexInLine = (int)m_lines[i].length();
                        }
                        break;
                    }
                }

                if (currentLine == 0 && m_cursorPosition >= (int)m_text.length()) {
                    currentLine = getTotalLines() - 1;
                    byteIndexInLine = 0;
                }

                if (currentLine == 0 && m_cursorPosition == (int)m_text.length() &&
                    (!m_text.empty() && m_text.back() != '\n')) {
                    currentLine = getTotalLines() - 1;
                    byteIndexInLine = (int)m_lines[currentLine].length();
                }

                if (currentLine >= getTotalLines() - 1) return true;

                float scale = getScaleXX();
                Margin margin = getMargin();
                float marginX = margin.left * scale;
                float baseX = getDrawRect().left + marginX;

                std::string currentLineText = (currentLine < (int)m_lines.size()) ? m_lines[currentLine] : "";
                float cursorX = baseX;
                for (int i = 0; i < byteIndexInLine && i < (int)currentLineText.length(); ++i) {
                    cursorX += getCharWidth(currentLineText, i);
                }

                std::string targetLine = m_lines[currentLine + 1];
                int bestByteIndex = 0;
                float bestDiff = FLT_MAX;
                float x = baseX;
                for (int i = 0; i <= (int)targetLine.length(); ++i) {
                    float diff = fabs(x - cursorX);
                    if (diff < bestDiff) {
                        bestDiff = diff;
                        bestByteIndex = i;
                    }
                    if (i < (int)targetLine.length()) {
                        x += getCharWidth(targetLine, i);
                    }
                }

                int newCursorPos = m_lineStartPositions[currentLine + 1] + bestByteIndex;

                bool shiftPressed = isModSet(keyData.mod, KeyMod::Shift);
                if (shiftPressed) {
                    if (!hasSelection()) {
                        m_selectionStart = m_cursorPosition;
                    }
                    m_selectionEnd = newCursorPos;
                }
                m_cursorPosition = newCursorPos;
                ensureCursorVisible();
                return true;
            }

            if (keyData.keycode == KeyCode::Home) {
                breakUndoMergeGroup();
                bool shiftPressed = isModSet(keyData.mod, KeyMod::Shift);
                int oldCursorPosition = m_cursorPosition;
                int currentLine = 0;
                for (int i = 0; i < getTotalLines() && i < (int)m_lineStartPositions.size(); ++i) {
                    int lineStart = m_lineStartPositions[i];
                    int lineEnd;
                    if (i + 1 < getTotalLines()) {
                        lineEnd = m_lineStartPositions[i + 1];
                    } else {
                        lineEnd = (int)m_text.length();
                    }

                    if (m_cursorPosition >= lineStart && m_cursorPosition < lineEnd) {
                        currentLine = i;
                        break;
                    }
                    if (m_cursorPosition == lineEnd) {
                        currentLine = i;
                        break;
                    }
                }
                m_cursorPosition = m_lineStartPositions[currentLine];
                if (shiftPressed) {
                    if (!hasSelection()) {
                        m_selectionStart = oldCursorPosition;
                    }
                    m_selectionEnd = m_cursorPosition;
                } else {
                    clearSelection();
                }
                ensureCursorVisible();
                ensureCursorHorizontalVisible();
                return true;
            }

            if (keyData.keycode == KeyCode::End) {
                breakUndoMergeGroup();
                bool shiftPressed = isModSet(keyData.mod, KeyMod::Shift);
                int oldCursorPosition = m_cursorPosition;
                int currentLine = 0;
                for (int i = 0; i < getTotalLines() && i < (int)m_lineStartPositions.size(); ++i) {
                    int lineStart = m_lineStartPositions[i];
                    int lineEnd;
                    if (i + 1 < getTotalLines()) {
                        lineEnd = m_lineStartPositions[i + 1];
                    } else {
                        lineEnd = (int)m_text.length();
                    }

                    if (m_cursorPosition >= lineStart && m_cursorPosition <= lineEnd) {
                        currentLine = i;
                        break;
                    }
                }
                if (currentLine < getTotalLines() && currentLine < (int)m_lineStartPositions.size()) {
                    int lineStart = m_lineStartPositions[currentLine];
                    int lineEnd;
                    if (currentLine + 1 < getTotalLines()) {
                        lineEnd = m_lineStartPositions[currentLine + 1];
                    } else {
                        lineEnd = (int)m_text.length();
                    }
                    m_cursorPosition = lineStart + (currentLine < (int)m_lines.size() ? (int)m_lines[currentLine].length() : 0);
                }
                if (shiftPressed) {
                    if (!hasSelection()) {
                        m_selectionStart = oldCursorPosition;
                    }
                    m_selectionEnd = m_cursorPosition;
                } else {
                    clearSelection();
                }
                ensureCursorVisible();
                ensureCursorHorizontalVisible();
                return true;
            }

            if (keyData.keycode == KeyCode::Left) {
                breakUndoMergeGroup();
                bool shiftPressed = isModSet(keyData.mod, KeyMod::Shift);
                int oldCursorPosition = m_cursorPosition;
                if (m_cursorPosition > 0) {
                    if (m_cursorPosition > 0 && m_text[m_cursorPosition - 1] == '\n') {
                        for (int i = 0; i < getTotalLines() && i < (int)m_lineStartPositions.size(); ++i) {
                            int lineStart = m_lineStartPositions[i];
                            if (lineStart == m_cursorPosition - 1) {
                                if (i > 0) {
                                    m_cursorPosition = m_lineStartPositions[i - 1] + m_lines[i - 1].length();
                                    if (shiftPressed) {
                                        if (!hasSelection()) {
                                            m_selectionStart = oldCursorPosition;
                                        }
                                        m_selectionEnd = m_cursorPosition;
                                    } else {
                                        clearSelection();
                                    }
                                    ensureCursorVisible();
                                    ensureCursorHorizontalVisible();
                                    return true;
                                }
                            }
                        }
                    }
                    int newPos = m_cursorPosition;
                    while (newPos > 0 && (m_text[newPos - 1] & 0xC0) == 0x80) {
                        newPos--;
                    }
                    newPos--;
                    m_cursorPosition = std::max(0, newPos);
                    if (shiftPressed) {
                        if (!hasSelection()) {
                            m_selectionStart = oldCursorPosition;
                        }
                        m_selectionEnd = m_cursorPosition;
                    } else {
                        clearSelection();
                    }
                    ensureCursorVisible();
                    ensureCursorHorizontalVisible();
                }
                return true;
            }

            if (keyData.keycode == KeyCode::Right) {
                breakUndoMergeGroup();
                bool shiftPressed = isModSet(keyData.mod, KeyMod::Shift);
                int oldCursorPosition = m_cursorPosition;
                if (m_cursorPosition < (int)m_text.length()) {
                    if (m_text[m_cursorPosition] == '\n') {
                        for (int i = 0; i < getTotalLines() && i < (int)m_lineStartPositions.size(); ++i) {
                            int lineStart = m_lineStartPositions[i];
                            if (lineStart == m_cursorPosition) {
                                if (i + 1 < getTotalLines()) {
                                    m_cursorPosition = m_lineStartPositions[i + 1];
                                    if (shiftPressed) {
                                        if (!hasSelection()) {
                                            m_selectionStart = oldCursorPosition;
                                        }
                                        m_selectionEnd = m_cursorPosition;
                                    } else {
                                        clearSelection();
                                    }
                                    ensureCursorVisible();
                                    ensureCursorHorizontalVisible();
                                    return true;
                                }
                            }
                        }
                    }
                    int charLen = getUtf8CharLength((unsigned char)m_text[m_cursorPosition]);
                    m_cursorPosition = std::min((int)m_text.length(), m_cursorPosition + charLen);
                    if (shiftPressed) {
                        if (!hasSelection()) {
                            m_selectionStart = oldCursorPosition;
                        }
                        m_selectionEnd = m_cursorPosition;
                    } else {
                        clearSelection();
                    }
                    ensureCursorVisible();
                    ensureCursorHorizontalVisible();
                }
                return true;
            }
        }
    }

    return EditBox::handleEvent(event);
}

void TextArea::applyTextHunksToModel(const std::vector<TextEditHunk>& hunks, bool undo) {
    if (hunks.empty()) return;
    std::string newText;
    newText.reserve(m_text.size() + 64);
    int pos = 0;
    if (!undo) {
        for (const auto& h : hunks) {
            const int st = h.startBefore;
            if (st < pos || st > static_cast<int>(m_text.size())) return;
            newText.append(m_text, static_cast<size_t>(pos), static_cast<size_t>(st - pos));
            newText.append(h.inserted);
            pos = st + static_cast<int>(h.removed.size());
        }
    } else {
        for (const auto& h : hunks) {
            const int st = h.startAfter;
            if (st < pos || st > static_cast<int>(m_text.size())) return;
            newText.append(m_text, static_cast<size_t>(pos), static_cast<size_t>(st - pos));
            newText.append(h.removed);
            pos = st + static_cast<int>(h.inserted.size());
        }
    }
    if (pos <= static_cast<int>(m_text.size())) {
        newText.append(m_text, static_cast<size_t>(pos), m_text.size() - static_cast<size_t>(pos));
    }
    m_text.swap(newText);
    loadFontInternal();
    rebuildLines();
    m_lastTextForRebuild = m_text;
    updateVScrollBar();
    updateHScrollBar();
}

void TextArea::ensureSelectionVisible() {
    ensureCursorVisible();
    ensureCursorHorizontalVisible();
}

void TextArea::deleteSelectedText() {
    EditBox::deleteSelectedText();
}

void TextArea::setScrollY(int y) {
    if (!m_vScrollBar) return;

    int totalHeight = getTotalLines() * m_lineHeight;
    if (totalHeight <= 0) return;

    int maxScroll = (int)m_vScrollBar->getMaxValue();

    m_scrollY = std::max(0, std::min(y, maxScroll));

    m_updatingScrollBar = true;
    m_vScrollBar->setValue((float)m_scrollY);
    m_updatingScrollBar = false;
}

void TextArea::scrollToBottom() {
    SRect rect = getRect();
    int totalHeight = getTotalLines() * m_lineHeight;
    Margin margin = getMargin();
    int availableHeight = (int)rect.height - (int)(margin.top + margin.bottom);
    if (m_hScrollBar && m_hScrollBar->getVisible()) {
        availableHeight -= (int)m_hScrollBar->getThickness();
    }
    int targetScroll = totalHeight - availableHeight;
    if (targetScroll < 0) targetScroll = 0;

    setScrollY(targetScroll);
}

int TextArea::getCursorLayoutLine(int cursorByteIndex, int* byteIndexInLine) const {
    const int totalLines = getTotalLines();
    int line = 0, col = 0;
    if (totalLines > 0 && !m_lineStartPositions.empty()) {
        for (int i = 0; i < totalLines && i < (int)m_lineStartPositions.size(); ++i) {
            const int lineStart = m_lineStartPositions[i];
            const int lineEnd = (i + 1 < totalLines) ? m_lineStartPositions[i + 1]
                                                     : (int)m_text.length();
            if (cursorByteIndex >= lineStart && cursorByteIndex < lineEnd) {
                line = i; col = cursorByteIndex - lineStart;
                break;
            }
            if (cursorByteIndex == lineEnd) {
                if (cursorByteIndex > 0 && m_text[cursorByteIndex - 1] == '\n' &&
                    i + 1 < totalLines) {
                    line = i + 1; col = 0;          // 回车后：光标在新行行首
                } else {
                    line = i;
                    col = (i < (int)m_lines.size()) ? (int)m_lines[i].length() : 0;
                }
                break;
            }
        }
        if (cursorByteIndex > (int)m_text.length()) { line = totalLines - 1; col = 0; }
    }
    if (byteIndexInLine) *byteIndexInLine = col;
    return line;
}

void TextArea::ensureCursorHorizontalVisible() {
    if (!m_hScrollBar) return;

    SRect drawRect = getDrawRect();
    if (drawRect.width <= 0) return;

    float scale = getScaleXX();
    Margin margin = getMargin();
    int marginX = (int)(margin.left * scale);
    int marginRight = (int)(margin.right * scale);
    int availableWidth = (int)drawRect.width - marginX - marginRight;

    bool vScrollVisible = m_vScrollBar && m_vScrollBar->getVisible();

    if (vScrollVisible) {
        float vThickness = m_vScrollBar ? m_vScrollBar->getThickness() : 16.0f;
        availableWidth -= (int)(vThickness * scale);
    }

    if (availableWidth <= 0) return;

    int cursorByteIndexInLine = 0;
    int cursorLine = getCursorLayoutLine(getCursorPosition(), &cursorByteIndexInLine);
    int totalLines = getTotalLines();

    if (cursorLine >= totalLines || cursorLine >= (int)m_lines.size()) {
        return;
    }
    if (cursorLine < 0) return;

    int byteIndexInLine = cursorByteIndexInLine;
    if (byteIndexInLine < 0) byteIndexInLine = 0;

    std::string textBeforeCursor = m_lines[cursorLine].substr(0, std::min(byteIndexInLine, (int)m_lines[cursorLine].length()));
    int cursorPixelX = getLinePixelWidth(textBeforeCursor);

    int maxScroll = (int)m_hScrollBar->getMaxValue();
    int targetScrollX = m_scrollX;

    int cursorWidth = (int)(2.0f * scale);

    int visibleStart = m_scrollX;
    int visibleEnd = m_scrollX + availableWidth;

    if (cursorPixelX + cursorWidth > visibleEnd) {
        targetScrollX = cursorPixelX + cursorWidth - availableWidth;
    } else if (cursorPixelX < visibleStart) {
        targetScrollX = cursorPixelX;
    }

    if (targetScrollX > maxScroll) {
        targetScrollX = maxScroll;
    }
    if (targetScrollX < 0) {
        targetScrollX = 0;
    }

    if (targetScrollX != m_scrollX) {
        setScrollX(targetScrollX);
    }
}

void TextArea::ensureCursorVisible() {
    SRect drawRect = getDrawRect();
    SRect rect = getRect();
    if (drawRect.height <= 0) return;

    float scale = getScaleXX();
    Margin margin = getMargin();
    int marginY = (int)(margin.top * scale);
    int marginBottom = (int)(margin.bottom * scale);
    int availableHeightScaled = (int)drawRect.height - marginY - marginBottom;

    if (m_hScrollBar && m_hScrollBar->getVisible()) {
        float hThickness = m_hScrollBar ? m_hScrollBar->getThickness() : 16.0f;
        availableHeightScaled -= (int)(hThickness * scale);
    }

    int availableHeight = (int)(availableHeightScaled / scale);

    int totalHeight = getTotalLines() * m_lineHeight;
    int maxScroll = totalHeight - availableHeight;
    if (maxScroll < 0) maxScroll = 0;

    if (m_scrollY > maxScroll) {
        m_scrollY = maxScroll;
    }

    int cursorLine = getCursorLayoutLine(getCursorPosition());
    int totalLines = getTotalLines();

    if (m_autoScroll && cursorLine >= totalLines - 1) {
        scrollToBottom();
        return;
    }

    int cursorY = cursorLine * m_lineHeight;

    if (cursorY < m_scrollY) {
        m_scrollY = cursorY;
    } else if (cursorY + m_lineHeight > m_scrollY + availableHeight) {
        m_scrollY = cursorY + m_lineHeight - availableHeight;
    }

    if (m_scrollY > maxScroll) {
        m_scrollY = maxScroll;
    }
    if (m_scrollY < 0) {
        m_scrollY = 0;
    }

    if (m_autoScroll) {
        m_scrollY = maxScroll;
    }
}

void TextArea::insertTextAtCursor(const std::string& text) {
    if (!isUndoRedoAllowed() || text.empty()) return;
    const int cursor = std::max(0, std::min(m_cursorPosition, static_cast<int>(m_text.size())));
    TextEditHunk h;
    h.startBefore = cursor;
    h.startAfter = cursor;
    h.inserted = text;
    EditSelectionState after;
    after.cursor = cursor + static_cast<int>(text.size());
    after.selectionStart = m_selectionStart;
    after.selectionEnd = m_selectionEnd;
    commitTextEdit({ h }, after, TextEditMergeKind::None, false);
}

void TextArea::insertText(const std::string& text) {
    EditBox::insertText(text);
}

void TextArea::setRect(SRect rect) {
    EditBox::setRect(rect);
    updateVScrollBar();
    updateHScrollBar();
}

// 父链缩放变更时（EditBox 已更新字号）标记行缓存/滚动范围待刷新；
// 同帧多次缩放合并到下一次 update()/draw() 精确重建（P1-3 拖动性能）。
void TextArea::refreshScaleWith(float parentXX, float parentYY) {
    EditBox::refreshScaleWith(parentXX, parentYY);
    m_scaleLayoutDirty = true;
}

void TextArea::setText(const std::string& text) {
    EditBox::setText(text);
    rebuildLines();
    updateVScrollBar();
    updateHScrollBar();
}

void TextArea::setWordWrap(bool enable) {
    m_wordWrap = enable;
    rebuildLines();
    updateVScrollBar();
    updateHScrollBar();
}

void TextArea::setAutoScroll(bool enable) {
    m_autoScroll = enable;
}

void TextArea::setLineHeight(int height) {
    m_lineHeightCustom = true;
    m_lineHeight = height;
    updateVScrollBar();
    updateHScrollBar();
}

int TextArea::getMaxLinePixelWidth() {
    int maxWidth = 0;
    for (const auto& line : m_lines) {
        int width = getLinePixelWidth(line);
        if (width > maxWidth) maxWidth = width;
    }
    return maxWidth;
}

void TextArea::setOnTextChangedHandler(OnTextChangedHandler handler) {
    m_onTextChanged = handler;
}

// ── Property system overrides ──
int TextArea::setBoolProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kWordWrap) == 0) { setWordWrap(value != 0); return 1; }
    if (strcmp(prop, PropertyNames::kAutoScroll) == 0) { setAutoScroll(value != 0); return 1; }
    if (strcmp(prop, PropertyNames::kTabIndent) == 0) { setTabIndent(value != 0); return 1; }
    return EditBox::setBoolProperty(prop, value);
}
int TextArea::setIntProperty(const char* prop, int value) {
    if (strcmp(prop, PropertyNames::kLineHeight) == 0) { setLineHeight(value); return 1; }
    if (strcmp(prop, PropertyNames::kScrollX) == 0)    { setScrollX(value);    return 1; }
    if (strcmp(prop, PropertyNames::kScrollY) == 0)    { setScrollY(value);    return 1; }
    if (strcmp(prop, PropertyNames::kTabWidth) == 0)   { return setTabWidth(value) ? 1 : 0; }
    return EditBox::setIntProperty(prop, value);
}
int TextArea::setFloatProperty(const char* prop, float value) {
    if (prop && strcmp(prop, PropertyNames::kCornerRadius) == 0) {
        const int ok = EditBox::setFloatProperty(prop, value);
        if (ok) {
            updateVScrollBar();
            updateHScrollBar();
        }
        return ok;
    }
    return EditBox::setFloatProperty(prop, value);
}
int TextArea::getBoolProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kWordWrap) == 0) { out = m_wordWrap ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kAutoScroll) == 0) { out = m_autoScroll ? 1 : 0; return 1; }
    if (strcmp(prop, PropertyNames::kTabIndent) == 0) { out = m_tabIndent ? 1 : 0; return 1; }
    return EditBox::getBoolProperty(prop, out);
}
int TextArea::getIntProperty(const char* prop, int& out) {
    if (strcmp(prop, PropertyNames::kLineHeight) == 0) { out = m_lineHeight; return 1; }
    if (strcmp(prop, PropertyNames::kScrollX) == 0)    { out = m_scrollX;    return 1; }
    if (strcmp(prop, PropertyNames::kScrollY) == 0)    { out = m_scrollY;    return 1; }
    if (strcmp(prop, PropertyNames::kTabWidth) == 0)   { out = m_tabWidth;   return 1; }
    return EditBox::getIntProperty(prop, out);
}
int TextArea::getFloatProperty(const char* prop, float& out) {
    return EditBox::getFloatProperty(prop, out);
}

int TextArea::getPtrProperty(const char* prop, void*& out) {
    if (prop && strcmp(prop, PropertyNames::kScrollBarProp) == 0) {
        out = m_vScrollBar ? static_cast<Control*>(m_vScrollBar.get()) : nullptr;
        return 1;
    }
    if (prop && strcmp(prop, PropertyNames::kHScrollBarProp) == 0) {
        out = m_hScrollBar ? static_cast<Control*>(m_hScrollBar.get()) : nullptr;
        return 1;
    }
    return EditBox::getPtrProperty(prop, out);
}
int TextArea::setCallbackProperty(const char* event, void (*cb)(void*, const void*, void*), void* userData) {
    if (strcmp(event, PropertyNames::kEventTextChanged) == 0) {
        return ControlImpl::setCallbackProperty(event, cb, userData);
    }
    return EditBox::setCallbackProperty(event, cb, userData);
}

TextAreaBuilder::TextAreaBuilder(Control *parent, SRect rect, float xScale, float yScale)
    : m_textArea(make_shared<TextArea>(parent, rect, xScale, yScale))
{
}

TextAreaBuilder& TextAreaBuilder::setBackgroundStateColor(StateColor stateColor) {
    m_textArea->setBackgroundStateColor(stateColor);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setBorderStateColor(StateColor stateColor) {
    m_textArea->setBorderStateColor(stateColor);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setTextStateColor(StateColor stateColor) {
    m_textArea->setTextStateColor(stateColor);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setText(const std::string& text) {
    m_textArea->setText(text);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setPlaceholder(const std::string& placeholder) {
    m_textArea->setPlaceholder(placeholder);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setPasswordMode(bool enable) {
    m_textArea->setPasswordMode(enable);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setPasswordChar(char c) {
    m_textArea->setPasswordChar(c);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setFont(FontName fontName) {
    m_textArea->setFont(fontName);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setFontSize(int size) {
    m_textArea->setFontSize(size);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setWordWrap(bool enable) {
    m_textArea->setWordWrap(enable);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setLineHeight(int height) {
    m_textArea->setLineHeight(height);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setOnTextChanged(TextArea::OnTextChangedHandler handler) {
    m_textArea->setOnTextChangedHandler(handler);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setOnEnter(EditBox::OnEnterHandler handler) {
    m_textArea->setOnEnter(handler);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setId(int id) {
    m_textArea->setId(id);
    return *this;
}

TextAreaBuilder& TextAreaBuilder::setTransparent(bool isTransparent) {
    m_textArea->setTransparent(isTransparent);
    return *this;
}

shared_ptr<TextArea> TextAreaBuilder::build(void) {
    m_textArea->create();
    return m_textArea;
}
