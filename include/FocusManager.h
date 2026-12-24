#ifndef FocusManagerH
#define FocusManagerH

#include <vector>
#include "SColor.h"

class Control;
class Event;
struct UIContext;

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

    // byKeyboard 为兼容形参保留：焦点来源实际由 setFocused()/setFocusByKeyboard() 写入控件
    void notifyControlFocused(Control* ctl, bool byKeyboard);
    void clearFocus();
    bool focusControl(Control* ctl);                       // CR20261223002：固定默认 byKeyboard=false
    bool focusControl(Control* ctl, bool byKeyboard);      // CR20261223002：显式来源（true=键盘导航/激活）
    bool focusNextScope();
    bool focusFirstBoundaryInteriorNext(Control* fromScope);   // 进入下一边界容器内部
    bool focusFirstBoundaryInteriorPrev(Control* fromScope);   // 进入上一边界容器内部
    bool focusPrevScope();
    bool focusFirstInScope(Control* scope, bool byKeyboard = true);

    // CR20261223002：事件级、分发期派生的焦点来源（无持久 last source）
    static void notifyPointerDownInWindow(UIContext* ctx);   // 同窗口/实例 owner+全部子视口隐藏当前焦点环
    static void notifyKeyboardInput(UIContext* ctx);         // 仅标记实际接收焦点的上下文
    static bool isKeyboardEventInProgress();                 // 仅当前事件分发作用域内有效
    class EventDispatchScope {
    public:
        EventDispatchScope(UIContext* ctx, const Event& event);
        ~EventDispatchScope();
        EventDispatchScope(const EventDispatchScope&) = delete;
        EventDispatchScope& operator=(const EventDispatchScope&) = delete;
    private:
        bool m_prevKeyboard = false;
    };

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
