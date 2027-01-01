#include "UIContext.h"
#include "ComponentPackageStore.h"
#include "EmbeddedConfig.h"
#include "ShadowRenderer.h"
#include "ThemeStyle.h"
#include "BackendPlugin.h"
#include "Bench.h"
#include "MainWindow.h"
#include "EventQueue.h"
#include "DataContext.h"
#include "FocusManager.h"
#include "Dialog.h"
#include "ContextMenu.h"
#include "Tooltip.h"
#include <atomic>
#include <cstdio>

// 全局自增实例 ID
static std::atomic<uint32_t> s_nextInstanceId{1};

// 最近实例：无 parent 归属的浮层控件（Popup/Dialog）open 时兜底解析
UIContext* UIContext::s_lastInstance = nullptr;

// 实例活跃注册表（析构守卫）：堆分配、永不析构（静态析构顺序无保证）
std::unordered_set<UIContext*>& UIContext::activeContexts() {
    static std::unordered_set<UIContext*>* s = new std::unordered_set<UIContext*>();
    return *s;
}

void UIContext::registerActive(UIContext* ctx) { activeContexts().insert(ctx); }
void UIContext::unregisterActive(UIContext* ctx) { activeContexts().erase(ctx); }
bool UIContext::isActive(UIContext* ctx) { return ctx && activeContexts().count(ctx) > 0; }

static bool treeContainsControl(Control* root, Control* target) {
    auto* impl = dynamic_cast<ControlImpl*>(root);
    if (!impl) return false;
    for (auto& child : impl->getChildren()) {
        Control* c = child.get();
        if (c == target) return true;
        if (treeContainsControl(c, target)) return true;
    }
    return false;
}

void UIContext::registerAuxiliaryControl(const std::shared_ptr<Control>& ctl) {
    if (!ctl) return;
    auxiliaryOwnedControls.push_back(ctl);
}

bool UIContext::ownsControl(Control* target) const {
    if (!target || !ControlImpl::isLive(target)) return false;
    for (const auto& wk : auxiliaryOwnedControls) {
        auto sp = wk.lock();
        if (sp && sp.get() == target) return true;
    }
    for (Control* cur = target; cur != nullptr; ) {
        if (bench && (cur == bench || treeContainsControl(bench, cur))) return true;
        for (auto& sp : popupPool)
            if (sp.get() == cur || treeContainsControl(sp.get(), cur)) return true;
        for (auto& sp : layoutPopupPool)
            if (sp.get() == cur || treeContainsControl(sp.get(), cur)) return true;
        for (auto& sp : layoutRootPool)
            if (sp.get() == cur || treeContainsControl(sp.get(), cur)) return true;
        for (auto& sp : menuPool)
            if (sp.get() == cur) return true;
        for (auto& sp : detachedControls)
            if (sp.get() == cur || treeContainsControl(sp.get(), cur)) return true;
        for (auto& sp : handleControls)
            if (sp.get() == cur || treeContainsControl(sp.get(), cur)) return true;
        Control* next = cur->getParent();
        if (next && !ControlImpl::isLive(next)) return false;
        cur = next;
    }
    return false;
}

// CR20261211001：宿主控件的 contextMenu 属性不进入 layoutPool，但同样可能在 show()
// 后注册 FocusManager boundary；reload/DestroyControl 前必须递归 detach。
void UIContext::detachEmbeddedContextMenus(Control* root) {
    if (!root) return;
    auto* impl = dynamic_cast<ControlImpl*>(root);
    if (!impl) return;
    if (auto menu = impl->getOwnedContextMenu()) {
        if (focusManager) {
            Control* focused = focusManager->getCurrentFocused();
            if (focused && (focused == menu.get() || treeContainsControl(menu.get(), focused)))
                focusManager->clearFocus();
            focusManager->unregisterBoundary(menu.get());
        }
        menu->detachForReload();
        Control* parent = menu->getParent();
        if (parent) parent->removeControl(menu);
        else if (bench) bench->removeControl(menu);
    }
    for (auto& child : impl->getChildren())
        detachEmbeddedContextMenus(child.get());
}

// CR20261211001：reload 不是用户 close；不触发 m_onClose/fireCCallback。
void UIContext::detachLayoutPopup(const std::shared_ptr<Popup>& popup) {
    if (!popup) return;
    detachEmbeddedContextMenus(popup.get());
    // 显式清理当前焦点（可能在 popup 子控件内），避免依赖析构顺序
    if (focusManager) {
        Control* focused = focusManager->getCurrentFocused();
        if (focused && (focused == popup.get() || treeContainsControl(popup.get(), focused)))
            focusManager->clearFocus();
        focusManager->unregisterBoundary(popup.get());
    }
    popup->detachForReload();                 // 默认 setVisible(false)，ContextMenu 同时隐藏 menuPanel
    Control* parent = popup->getParent();
    if (parent) parent->removeControl(popup);
    else if (bench) bench->removeControl(popup);
}

void UIContext::detachLayoutRoot(const std::shared_ptr<Control>& root) {
    if (!root) return;
    detachEmbeddedContextMenus(root.get());
    if (focusManager) {
        Control* focused = focusManager->getCurrentFocused();
        if (focused && (focused == root.get() || treeContainsControl(root.get(), focused)))
            focusManager->clearFocus();
    }
    root->setVisible(false);
    Control* parent = root->getParent();
    if (parent) parent->removeControl(root);
    else if (bench) bench->removeControl(root);
}

void UIContext::releaseLayout() {
    releaseNestedPartActive();
    // 不变量：先 detach popup（其 parent 可能是 root），再 detach root；
    // 先清 popup 池，再清 root 池。
    for (auto& popup : layoutPopupPool) detachLayoutPopup(popup);
    for (auto& root : layoutRootPool) detachLayoutRoot(root);
    layoutPopupPool.clear();
    layoutRootPool.clear();
    // 池清理后剪除失效布局 id；bench/手工池持有的同 id 控件保留
    for (auto it = controlsById.begin(); it != controlsById.end();) {
        if (!ownsControl(reinterpret_cast<Control*>(it->second)))
            it = controlsById.erase(it);
        else ++it;
    }
}

bool UIContext::initialize() {
    instanceId = s_nextInstanceId++;
    uiThreadId = std::this_thread::get_id();
    if (!componentPackageStore) componentPackageStore = std::make_unique<ui_component_package::ComponentPackageStore>();
    setLastInstance(this);
    registerActive(this);
    if (debugLabel.empty()) {
        debugLabel = "Instance_" + std::to_string(instanceId);
    }

    // 步骤 1: Backend（仅 owner 创建；子视口共享 owner 后端）
    if (ownsBackend) {
        backendManager = new BackendManager();
        // 窗口标题标记（仅 Debug）：追加实例标签，便于多窗口调试识别（§5.11.5）
#ifdef _DEBUG
        std::string titleStr;
        if (!windowTitle.empty()) {
            titleStr = windowTitle;
            if (!debugLabel.empty()) titleStr += " [" + debugLabel + "]";
        }
        const char* title = titleStr.empty() ? nullptr : titleStr.c_str();
#else
        const char* title = windowTitle.empty() ? nullptr : windowTitle.c_str();
#endif
        if (!backendManager->initialize(callbacks, title, windowWidth, windowHeight, windowFlags)) {
            delete backendManager;
            backendManager = nullptr;
            return false;
        }
        window = backendManager->window();
        renderDevice = backendManager->renderDevice();
        inputBackend = backendManager->inputBackend();
        textRenderer = backendManager->textRenderer();
    } else if (owner) {
        backendManager = owner->backendManager;
        window = owner->window;
        renderDevice = owner->renderDevice;
        inputBackend = owner->inputBackend;
        textRenderer = owner->textRenderer;
        resourceProvider = owner->resourceProvider;
        viewport = owner->viewport;  // 兜底；CreateViewport 已在创建时写入
    }

    // 步骤 2: EventQueue / DataContext（Bench 构造绑定 ctx->eventQueue，须先建）
    eventQueue = new EventQueue();
    dataContext = new DataContext();

    // 步骤 3: MainWindow（仅 owner 创建；子视口共享 owner 的 ResourceProvider）
    if (ownsBackend) {
        mainWindow = new MainWindow(this);
        if (!mainWindow->getResourceProvider()) {
            delete mainWindow;
            mainWindow = nullptr;
            goto rollback;
        }
        resourceProvider = mainWindow->getResourceProvider();
    }

    // 步骤 4: FocusManager + Bench（控件树根）
    focusManager = new FocusManager();
    bench = new Bench(this);
    bench->show();
    tooltip = std::make_shared<TooltipManager>(this);

    initialized = true;
    quit = false;
    return true;

rollback:
    delete dataContext;     dataContext = nullptr;
    delete eventQueue;      eventQueue = nullptr;
    if (backendManager) {
        backendManager->shutdown();
        delete backendManager;
        backendManager = nullptr;
    }
    window = nullptr;
    renderDevice = nullptr;
    inputBackend = nullptr;
    textRenderer = nullptr;
    resourceProvider = nullptr;
    return false;
}

void UIContext::destroy() {
    if (tooltip) { tooltip->dismiss(); tooltip.reset(); }
    if (themeRuntime) { themeRuntime->clear(); themeRuntime.reset(); }
    // CR20261112001：先释放柔光阴影纹理（仍持有 RenderDevice 引用），再关闭后端
    ShadowRenderer::releaseCache(this);
    quit = true;
    abortNestedPartBuild();
    releaseLayout();
    releaseNestedPartActive();          // CR20261211001：先 popup→root，并 unregisterBoundary/清焦点
    popupPool.clear();
    menuPool.clear();
    detachedControls.clear();   // P0-50：摘除保活池随实例销毁级联释放
    controlsById.clear();
    actions.clear();
    deferredClicks.clear();     // P0-103：延迟点击队列随实例销毁清空（防悬垂闭包）
    while (true) {
        std::lock_guard<std::mutex> lock(queuedEventsMutex);
        if (queuedEvents.empty()) break;
        queuedEvents.pop();
    }

    delete dataContext;     dataContext = nullptr;
    delete eventQueue;      eventQueue = nullptr;
    delete bench;           bench = nullptr;
    delete mainWindow;      mainWindow = nullptr;
    delete focusManager;    focusManager = nullptr;

    if (ownsBackend && backendManager) {
        backendManager->shutdown();
        delete backendManager;
    }
    backendManager = nullptr;
    window = nullptr;
    renderDevice = nullptr;
    inputBackend = nullptr;
    textRenderer = nullptr;
    resourceProvider = nullptr;
    callbacks = nullptr;
    if (embeddedConfigStore) embeddedConfigStore.reset();   // CR20261203005
    if (componentPackageStore) componentPackageStore.reset();   // CR20261228001
    initialized = false;
    unregisterActive(this);
}
