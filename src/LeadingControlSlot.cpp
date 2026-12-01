// LeadingControlSlot.cpp — 行内前置控件支持组件实现（见 LeadingControlSlot.h）
#include "LeadingControlSlot.h"
#include "FocusManager.h"
#include "UIContext.h"
#include "Actor.h"
#include "ControlBase.h"
#include "EventQueue.h"
#include "PropertyNames.h"

float LeadingControlSlot::naturalRatio(Control* ctl) {
    if (!ctl) return 1.0f;
    if (auto* actor = dynamic_cast<Actor*>(ctl)) {
        Texture* tex = actor->getTexture();
        if (tex && tex->height() > 0)
            return (float)tex->width() / tex->height();
    }
    float ow = ctl->getRect().width;
    float oh = ctl->getRect().height;
    if (oh > 0 && ow > 0) return ow / oh;
    return 1.0f;
}

float LeadingControlSlot::getSlotWidth(float fontH) const {
    return getSlotHeight(fontH) * naturalRatio(m_control.get());
}

float LeadingControlSlot::verticalFactor() const {
    return verticalFactor(m_align);
}

float LeadingControlSlot::verticalFactor(AlignmentMode align) {
    switch (align) {
        case AlignmentMode::AM_TOP_LEFT:
        case AlignmentMode::AM_TOP_CENTER:
        case AlignmentMode::AM_TOP_RIGHT:      return 0.0f;
        case AlignmentMode::AM_BOTTOM_LEFT:
        case AlignmentMode::AM_BOTTOM_CENTER:
        case AlignmentMode::AM_BOTTOM_RIGHT:   return 1.0f;
        default:                               return 0.5f;
    }
}

SRect LeadingControlSlot::layout(float rowTopPx, float rowHPx, float slotStartXPx,
                                 float crLeftPx, float crTopPx, float scaleX, float scaleY,
                                 float fontH) const {
    float slotH = getSlotHeight(fontH);
    SRect r;
    r.left = (slotStartXPx - crLeftPx) / scaleX;
    float slotTopPx = rowTopPx + (rowHPx - slotH * scaleY) * verticalFactor();
    r.top = (slotTopPx - crTopPx) / scaleY;
    r.width = getSlotWidth(fontH);
    r.height = slotH;
    return r;
}

float LeadingControlSlot::textStartX(float slotStartXPx, float scaleX, float fontH) const {
    return slotStartXPx + getSlotWidth(fontH) * scaleX + m_gap * scaleX;
}

bool LeadingControlSlot::attachTo(Control* host) {
    if (!m_control || !host) return false;
    if (m_control->getParent() == host) { m_attached = true; return true; }  // 脏状态修复：不重复 addControl
    if (m_control->getParent() != nullptr) return false;                     // 已挂其他父
    host->addControl(m_control);
    m_attached = true;
    return true;
}

void LeadingControlSlot::detachFrom(Control* host) {
    if (!m_control) { m_attached = false; return; }

    // P2：焦点清理独立于 parent 判据；parent=null/不匹配的 dirty state 也要清焦点
    UIContext* ctx = host ? host->getContext() : m_control->getContext();
    const bool destroying = (ctx && ctx->destroying);
    if (!destroying && ctx && ctx->focusManager) {
        Control* cur = ctx->focusManager->getCurrentFocused();
        for (Control* p = cur; p; p = p->getParent()) {
            if (p == m_control.get()) { ctx->focusManager->clearFocus(); break; }
        }
        m_control->setFocused(false);
    }

    // B2-R1a：以 parent 为唯一摘除判据；m_attached 仅缓存
    // 实例销毁期跳过 removeControl/setParent：宿主析构会级联释放，避免 Label 在
    // context destroying 时 recreate 崩溃；实例级句柄即将整体失效。
    if (!destroying && host && m_control->getParent() == host) {
        host->removeControl(m_control);
        m_control->setParent(nullptr);
    }
    m_attached = false;
}

bool LeadingControlSlot::containsPoint(float mx, float my) const {
    return m_control && m_control->isContainsPoint(mx, my);
}

bool LeadingControlSlot::handleEvent(const std::shared_ptr<Event>& ev) const {
    return m_control && m_control->handleEvent(ev);
}

const char* LeadingControlSlot::alignmentString() const {
    switch (m_align) {
        case AlignmentMode::AM_TOP_LEFT:      return PropertyNames::kAlignLowerTopLeft;
        case AlignmentMode::AM_TOP_CENTER:    return PropertyNames::kAlignLowerTopCenter;
        case AlignmentMode::AM_TOP_RIGHT:     return PropertyNames::kAlignLowerTopRight;
        case AlignmentMode::AM_MID_LEFT:      return PropertyNames::kAlignLowerMidLeft;
        case AlignmentMode::AM_CENTER:        return PropertyNames::kAlignLowerCenter;
        case AlignmentMode::AM_MID_RIGHT:     return PropertyNames::kAlignLowerMidRight;
        case AlignmentMode::AM_BOTTOM_LEFT:   return PropertyNames::kAlignLowerBottomLeft;
        case AlignmentMode::AM_BOTTOM_CENTER: return PropertyNames::kAlignLowerBottomCenter;
        case AlignmentMode::AM_BOTTOM_RIGHT:  return PropertyNames::kAlignLowerBottomRight;
    }
    return PropertyNames::kAlignLowerMidLeft;
}

bool LeadingControlSlot::parseAlignmentString(const char* value, AlignmentMode& out) {
    if (!value) return false;
    struct Pair { const char* name; AlignmentMode mode; };
    static const Pair kMap[] = {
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
    for (const auto& p : kMap) {
        if (strcmp(p.name, value) == 0) { out = p.mode; return true; }
    }
    return false;
}