#ifndef FocusManagerH
#define FocusManagerH

#include <vector>
#include "SColor.h"

class Control;

enum class FocusRingStyle {
    Solid,
    Dashed
};

class FocusManager {
public:
    FocusManager();
    ~FocusManager();

    void registerControl(Control* ctl);
    void unregisterControl(Control* ctl);

    bool focusNext(Control* current);
    bool focusPrev(Control* current);

    Control* getCurrentFocused() const { return m_currentFocused; }

    void registerBoundary(Control* boundary);

    void unregisterBoundary(Control* boundary);

    // 统计已注册 boundary 中 isVisible() 的项数（Ctrl+Tab 跨视口智能路由用）
    int getVisibleBoundaryCount() const;
    // 同上，但排除指定 boundary（如视口根 bench；其常驻可见，不应阻止跨视口切换）
    int getVisibleBoundaryCountExcluding(const Control* exclude) const;

    void notifyControlFocused(Control* ctl, bool byKeyboard);
    void clearFocus();
    bool focusControl(Control* ctl);
    bool focusNextScope();
    bool focusFirstBoundaryInteriorNext(Control* fromScope);   // 进入下一边界容器内部
    bool focusFirstBoundaryInteriorPrev(Control* fromScope);   // 进入上一边界容器内部
    bool focusPrevScope();
    bool focusFirstInScope(Control* scope);

private:
    std::vector<Control*> m_controls;
    std::vector<Control*> m_boundaries;
    Control* m_currentFocused = nullptr;

    Control* findFocusScope(Control* ctl);
    bool isInScope(Control* candidate, Control* scope);
    bool isEffectivelyVisible(Control* ctl);   // 自身或任一祖先隐藏 → false
    bool isDescendantOf(Control* ancestor, Control* candidate);
};

#endif
