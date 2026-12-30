#include "UICornerstoneAPI.h"
#include <new>
#include "DragDrop.h"
#include "UIContext.h"
#include "Tooltip.h"
#include "ShadowRenderer.h"
#include "SColor.h"
#include "CallbackAdapters.h"
#include "BackendPlugin.h"
#include "Bench.h"
#include "Button.h"
#include "Label.h"
#include "CheckBox.h"
#include "EditBox.h"
#include "ProgressBar.h"
#include "Panel.h"
#include "TextArea.h"
#include "CodeEditor.h"
#include "Slider.h"
#include "ColorPicker.h"
#include "ComboBox.h"
#include "NumericUpDown.h"
#include "Splitter.h"
#include "Dialog.h"
#include "WinFrame.h"
#include "TreeView.h"
#include "ScrollBar.h"
#include "HandleControl.h"
#include "Menu.h"
#include "LayoutParser.h"
#include "ComponentPackageStore.h"
#include "ThemeStyle.h"
#include "ResourceProvider.h"
#include "PlatformUtils.h"
#include "Actor.h"
#include "LuotiAni.h"
#include "Shape.h"
#include "ListView.h"
#include "StatusBar.h"
#include "ContextMenu.h"
#include "TabControl.h"
#include "EventTypes.h"
#include "PropertyNames.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <climits>
#include <string>
#include <unordered_map>
#include <functional>
#include <cmath>
#include <queue>
#include <vector>
#include <algorithm>
#include <atomic>
#include <mutex>
#include <cassert>

// ============================================================
// 调试：实例注册表（仅 _DEBUG 构建；Release 零开销）
// ============================================================
#ifdef _DEBUG
static std::mutex s_registryMutex;
static std::vector<UIInstance> s_aliveInstances;

static void registerInstance(UIInstance instance) {
    std::lock_guard<std::mutex> lock(s_registryMutex);
    s_aliveInstances.push_back(instance);
}

static void unregisterInstance(UIInstance instance) {
    std::lock_guard<std::mutex> lock(s_registryMutex);
    s_aliveInstances.erase(
        std::remove(s_aliveInstances.begin(), s_aliveInstances.end(), instance),
        s_aliveInstances.end());
}

struct LeakDetector {
    ~LeakDetector() {
        if (!s_aliveInstances.empty()) {
            printf("LEAK: %zu UICornerstone instance(s) not destroyed!\n", s_aliveInstances.size());
            for (auto* inst : s_aliveInstances) {
                printf("  - %s (ID=%u)\n", inst->debugLabel.c_str(), inst->instanceId);
            }
            __debugbreak();
        }
    }
};
static LeakDetector s_leakCheck;
#else
static inline void registerInstance(UIInstance) {}
static inline void unregisterInstance(UIInstance) {}
#endif

// ============================================================
// 后端配置：全局默认值（inst == NULL 的 Set/Get 落点）
// ============================================================
static std::mutex s_backendConfigMutex;
static std::unordered_map<std::string, std::string> s_backendDefaults;

// 把全局默认配置应用到已创建 renderer 的实例（创建期参数以字符串下发，
// 由后端自行解析；不支持的后端/键自然返回 0，忽略即可）。
static int applyBackendDefaults(UIInstance inst) {
    if (!inst || !inst->renderDevice) return 0;
    std::unordered_map<std::string, std::string> snapshot;
    {
        std::lock_guard<std::mutex> lock(s_backendConfigMutex);
        snapshot = s_backendDefaults;
    }
    int ok = 0;
    for (const auto& kv : snapshot) {
        if (inst->renderDevice->setConfig(kv.first.c_str(), 0, kv.second.c_str()) > 0) {
            ok = 1;
        }
    }
    return ok;
}

// ============================================================
// 句柄归属校验（P0-84a：全构建启用——跨实例句柄误用是调用方 bug（§7 风险 5），
// Release 此前静默透传导致"控件属错实例 → 输入通路不达"类问题不可诊断；
// 现统一 O(n) 遍历控件树 + popupPool/menuPool/detached/handleControls，
// 不属于本实例 → 日志 + 拒绝（Debug 另加断言）
// ============================================================
// CR20261126001：归属检查统一由 UIContext::ownsControl 提供（无断言，供 MenuItem 属性层复用）
static bool instanceHoldsControl(UIInstance instance, Control* target) {
    return instance && instance->ownsControl(target);
}

// CR20261211001：目标子树内 popup 判定（用于 DestroyControl 池清理）
static bool controlTreeContains(Control* root, Control* target) {
    if (!root || !target) return false;
    if (root == target) return true;
    auto* impl = dynamic_cast<ControlImpl*>(root);
    if (!impl) return false;
    for (auto& child : impl->getChildren()) {
        if (controlTreeContains(child.get(), target)) return true;
    }
    return false;
}

static void dropPopupPoolsForControl(UIInstance instance, Control* target) {
    if (!instance || !target) return;
    // 控件 contextMenu 属性创建的内嵌菜单不在池中，但可能已 show/注册 boundary
    instance->detachEmbeddedContextMenus(target);
    auto drop = [&](std::vector<std::shared_ptr<Popup>>& pool) {
        for (auto it = pool.begin(); it != pool.end();) {
            Popup* popup = it->get();
            if (controlTreeContains(target, popup)) {
                popup->detachForReload();
                if (instance->focusManager)
                    instance->focusManager->unregisterBoundary(popup);
                it = pool.erase(it);
            } else ++it;
        }
    };
    drop(instance->layoutPopupPool);
    drop(instance->popupPool);
}

static void applyThemeAllRoots(UIInstance instance);

static Control* validateControl(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return nullptr;
    Control* target = static_cast<Control*>(ctl);
    if (instanceHoldsControl(instance, target)) return target;
    UI_LOGE(instance, "control handle %p NOT owned by instance", ctl);
#ifdef _DEBUG
    assert(false && "UICornerstone: control handle not owned by this instance");
#endif
    return nullptr;
}

// ============================================================
// 实例内辅助（menuPool / controlsById）
// ============================================================
static void menuPoolKeep(UIInstance instance, std::shared_ptr<Control> ctl) {
    if (instance) instance->menuPool.push_back(std::move(ctl));
}

static std::shared_ptr<Control> menuPoolTake(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return nullptr;
    auto& pool = instance->menuPool;
    for (auto it = pool.begin(); it != pool.end(); ++it) {
        if (static_cast<Control*>(ctl) == it->get()) {
            auto sp = *it;
            pool.erase(it);
            return sp;
        }
    }
    return nullptr;
}

static void registerControlById(UIInstance instance, const std::string& id, UIControlHandle ctl) {
    if (instance && !id.empty()) instance->controlsById[id] = ctl;
}

// P0-50：容器子控件摘除保活池（RemoveChild 摘除不销毁；AddChild/Destroy 联动 Take）
static void detachPoolKeep(UIInstance instance, std::shared_ptr<Control> ctl) {
    if (!instance || !ctl) return;
    auto& pool = instance->detachedControls;
    if (std::find(pool.begin(), pool.end(), ctl) == pool.end()) pool.push_back(std::move(ctl));
}
static std::shared_ptr<Control> detachPoolTake(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return nullptr;
    auto& pool = instance->detachedControls;
    for (auto it = pool.begin(); it != pool.end(); ++it) {
        if (reinterpret_cast<UIControlHandle>(it->get()) == ctl) {
            auto sp = *it;
            pool.erase(it);
            return sp;
        }
    }
    return nullptr;
}

// ============================================================
// 事件转换（UIEvent → C++ Event）
// ============================================================
static bool uiEventToEvent(const UIEvent& ue, Event& event) {
    event = Event();
    event.customInt = 0;
    event.customPtr = nullptr;

    switch (ue.type) {
    case UI_EVENT_MOUSE_MOVE:
        event.m_type = EventType::MouseMove;
        event.mousePos = EventMousePos{UI_EVENT_MOUSE_X(&ue), UI_EVENT_MOUSE_Y(&ue)};
        return true;
    case UI_EVENT_MOUSE_DOWN:
        event.m_type = EventType::MouseDown;
        event.mouseButton = EventMouseButton{UI_EVENT_MOUSE_X(&ue), UI_EVENT_MOUSE_Y(&ue),
            static_cast<MouseButton>(UI_EVENT_BUTTON(&ue))};
        return true;
    case UI_EVENT_MOUSE_UP:
        event.m_type = EventType::MouseUp;
        event.mouseButton = EventMouseButton{UI_EVENT_MOUSE_X(&ue), UI_EVENT_MOUSE_Y(&ue),
            static_cast<MouseButton>(UI_EVENT_BUTTON(&ue))};
        return true;
    case UI_EVENT_MOUSE_WHEEL:
        event.m_type = EventType::MouseWheel;
        event.mouseWheel = EventMouseWheel{
            UI_EVENT_WHEEL_MOUSE_X(&ue),
            UI_EVENT_WHEEL_MOUSE_Y(&ue),
            0,
            UI_EVENT_WHEEL_DELTA(&ue)
        };
        return true;
    case UI_EVENT_KEY_DOWN:
        event.m_type = EventType::KeyDown;
        event.keyEvent = EventKey{static_cast<KeyCode>(UI_EVENT_KEY_CODE(&ue)),
            static_cast<KeyMod>(UI_EVENT_KEY_MOD(&ue)), 0, false};
        return true;
    case UI_EVENT_KEY_UP:
        event.m_type = EventType::KeyUp;
        event.keyEvent = EventKey{static_cast<KeyCode>(UI_EVENT_KEY_CODE(&ue)),
            static_cast<KeyMod>(UI_EVENT_KEY_MOD(&ue)), 0, false};
        return true;
    case UI_EVENT_TEXT_INPUT:
        event.m_type = EventType::TextInput;
        strncpy(event.textInput.text, UI_EVENT_TEXT(&ue), 31);
        event.textInput.text[31] = '\0';
        return true;
    case UI_EVENT_WINDOW_RESIZE: {
        int w = UI_EVENT_RESIZE_W(&ue), h = UI_EVENT_RESIZE_H(&ue);
        event.m_type = EventType::WindowResize;
        event.resizeEvent = EventResize{w, h};
        return true;
    }
    case UI_EVENT_WINDOW_CLOSE:
        event.m_type = EventType::WindowClose;
        return true;
    case UI_EVENT_FOCUS_GAINED:
        event.m_type = EventType::FocusGained;
        event.focusEvent = EventFocus{true};
        return true;
    case UI_EVENT_FOCUS_LOST:
        event.m_type = EventType::FocusLost;
        event.focusEvent = EventFocus{false};
        return true;
    case UI_EVENT_DROP_FILE: {   // P0-100/P0-101：合成 OS 拖放（指针式载荷；消费前有效，立即拷贝）
        const UIEventDropFile* df = UI_EVENT_DROP_FILE_DATA(&ue);
        event.m_type = EventType::DropFile;
        event.dropPath = (df->path) ? df->path : "";
        event.dropX = df->x;
        event.dropY = df->y;
        event.customInt = df->isText;
        return true;
    }
    default:
        return false;
    }
}

// ============================================================
// 多视口路由辅助
// ============================================================
static UIInstance findViewportByCoord(UIInstance owner, float x, float y) {
    for (auto* child : owner->children) {
        auto& r = child->viewport;
        if (x >= r.left && x < r.left + r.width
         && y >= r.top && y < r.top + r.height) {
            return child;
        }
    }
    return nullptr;
}

// ── P0-52：浮层判定与鼠标目标解析 ──
// 浮层 = bench 顶层可见、类型 ∈ {Popup, ConfirmPopup, Dialog, MenuPanel}（含其子树，
// ContextMenu 类型即 Popup；ComboBox 下拉为其内部 Popup 子树）
static bool isOverlayControl(Control* c) {
    if (!c || !c->getVisible()) return false;
    switch (c->getControlType()) {
        case ControlType::Popup:
        case ControlType::ConfirmPopup:
        case ControlType::Dialog:
        case ControlType::MenuPanel:
            return true;
        default:
            return false;
    }
}
static bool isPopupControl(Control* c) {
    if (!c || !c->getVisible()) return false;
    switch (c->getControlType()) {
        case ControlType::Popup:
        case ControlType::ConfirmPopup:
        case ControlType::Dialog:
            return true;
        default:
            return false;
    }
}

static bool pointInVisiblePopupOnInstance(UIInstance instance, float x, float y) {
    if (!instance || instance->destroying || !instance->initialized) return false;
    // 子视口查询：点必须落在该子视口可见区域内，避免把裁剪外 Popup 算入
    if (instance->owner) {
        const SRect& vp = instance->viewport;
        if (x < vp.left || x >= vp.left + vp.width || y < vp.top || y >= vp.top + vp.height)
            return false;
    }
    if (instance->bench) {
        for (auto& c : instance->bench->getChildren()) {
            if (isPopupControl(c.get()) && c->isContainsPoint(x, y)) return true;
        }
    }
    for (auto* child : instance->children) {
        if (pointInVisiblePopupOnInstance(child, x, y)) return true;
    }
    return false;
}

static bool hasVisibleOverlay(UIInstance instance) {
    if (!instance || !instance->bench) return false;
    for (auto& c : instance->bench->getChildren()) {
        if (isOverlayControl(c.get())) return true;
    }
    return false;
}
// P0-52②：鼠标目标解析——浮层可见 → owner 独占（不穿透）；否则按坐标命中子视口；
// 未命中返回 nullptr（调用方回退 owner）
static UIInstance resolveMouseTarget(UIInstance owner, float x, float y) {
    if (hasVisibleOverlay(owner)) return owner;
    return findViewportByCoord(owner, x, y);
}

static void dispatchToBench(UIInstance instance, const Event& event);   // 前向声明（定义见下）

// P0-67：鼠标事件统一路由（轮询/注入两通路共用）——捕获 > 浮层优先 > 坐标路由
static void dispatchMouseByRouting(UIInstance instance, const Event& evt) {
    float mx = 0.0f, my = 0.0f;
    if (evt.m_type == EventType::MouseWheel) {
        mx = evt.mouseWheel.x; my = evt.mouseWheel.y;
    } else if (evt.m_type == EventType::MouseDown || evt.m_type == EventType::MouseUp) {
        mx = evt.mouseButton.x; my = evt.mouseButton.y;
    } else {
        mx = evt.mousePos.x; my = evt.mousePos.y;
    }
    const bool isDown = (evt.m_type == EventType::MouseDown);
    const bool isUp = (evt.m_type == EventType::MouseUp);

    // P0-67 捕获：左键按下期间（Move/Up）一律发活动子视口（光标移出视口亦不丢失释放）
    if (instance->mouseButtonDown && instance->activeViewport
        && (evt.m_type == EventType::MouseMove || isUp)) {
        if (isUp) instance->mouseButtonDown = false;
        dispatchToBench(instance->activeViewport, evt);
        return;
    }

    UIInstance target = resolveMouseTarget(instance, mx, my);
    if (!target || target == instance) {
        // owner 路径（浮层独占或点击 owner 区域）：按下/抬起回收子视口焦点
        if (instance->activeViewport && (isDown || isUp)) {
            instance->activeViewport->focusManager->clearFocus();
            instance->activeViewport = nullptr;
        }
        if (isDown) instance->mouseButtonDown = true;
        if (isUp) instance->mouseButtonDown = false;
        dispatchToBench(instance, evt);
        return;
    }
    // 跨视口焦点转移（仅按下/抬起触发）
    if (target != instance->activeViewport && (isDown || isUp)) {
        if (instance->activeViewport) {
            instance->activeViewport->focusManager->clearFocus();
        }
        instance->activeViewport = target;
    }
    if (isDown) instance->mouseButtonDown = true;
    if (isUp) instance->mouseButtonDown = false;
    dispatchToBench(target, evt);
}

static UIInstance nextViewport(UIInstance owner, UIInstance cur) {
    auto& cs = owner->children;
    if (cs.empty()) return nullptr;
    if (!cur) return cs.front();
    auto it = std::find(cs.begin(), cs.end(), cur);
    return (it != cs.end() && ++it != cs.end()) ? *it : cs.front();
}

static UIInstance prevViewport(UIInstance owner, UIInstance cur) {
    auto& cs = owner->children;
    if (cs.empty()) return nullptr;
    if (!cur) return cs.back();
    auto it = std::find(cs.begin(), cs.end(), cur);
    return (it != cs.begin()) ? *std::prev(it) : cs.back();
}

// Ctrl+Tab 智能路由：跨视口切换。返回 true 表示事件已消费。
// P0-84b：键盘/文本输入目标——焦点归属优先：owner 聚焦 → owner；否则活动子视口；
// 否则 owner 兜底。消除 stale activeViewport（owner 已聚焦控件仍被发往子视口）类。
static UIInstance keyboardTarget(UIInstance instance) {
    if (instance->focusManager && instance->focusManager->getCurrentFocused() != nullptr) {
        return instance;
    }
    return instance->activeViewport ? instance->activeViewport : instance;
}

static bool tryViewportScopeSwitch(UIInstance owner, Event& keyEvent) {
    KeyCode code = keyEvent.keyEvent.keycode;
    KeyMod  mod  = keyEvent.keyEvent.mod;
    if (code != KeyCode::Tab || !isModSet(mod, KeyMod::Ctrl)) return false;
    if (owner->children.size() <= 1) return false;  // 单视口：交给视口内处理

    UIInstance cur = owner->activeViewport;
    // 视口根 bench 本身常驻可见且注册为 boundary，不能作为“视口内有可聚焦边界”的依据
    if (cur && cur->focusManager->getVisibleBoundaryCountExcluding(cur->bench) >= 1) return false;

    if (cur) cur->focusManager->clearFocus();
    bool shift = isModSet(mod, KeyMod::Shift);
    owner->activeViewport = shift ? prevViewport(owner, cur) : nextViewport(owner, cur);
    if (!owner->activeViewport) return false;
    owner->activeViewport->focusManager->focusFirstInScope(owner->activeViewport->bench);
    return true;
}

// 将事件分发到指定实例的 bench（供 ProcessEvents 两条通路共用）
static void dispatchToBench(UIInstance instance, const Event& event) {
    if (instance && instance->bench) {
        instance->bench->inputControl(std::make_shared<Event>(event));
    }
}

// ============================================================
// UICornerstone_CreateInstance / DestroyInstance / CreateViewport
// ============================================================
UIInstance UICornerstone_CreateInstance(
    const UIBackendCallbacks* callbacks,
    const UIInstanceConfig* config)
{
    // CR20261105004：接受 v1/v2 回调表；v1 不读取新增字段。
    if (!callbacks || (callbacks->version != 1 && callbacks->version != 2 && callbacks->version != 3)) return nullptr;

    auto* ctx = new UIContext();
    ctx->callbacks = callbacks;
    // P0-77：主实例缺省不透明深色（替代原 bench 自绘底；子视口保持透明，viewport.background 可覆盖）
    ctx->viewportBackground = ConstDef::DEFAULT_NORMAL_COLOR;

    if (config) {
        if (config->debugLabel) ctx->debugLabel = config->debugLabel;
        if (config->resourceRoot) ctx->resourceRoot = config->resourceRoot;
        if (config->windowTitle) ctx->windowTitle = config->windowTitle;
        ctx->windowWidth = config->windowWidth;
        ctx->windowHeight = config->windowHeight;
        // windowFlags 为新增字段：旧客户端 structSize 更小，按大小守卫读取
        if (config->structSize >= offsetof(UIInstanceConfig, windowFlags) + sizeof(config->windowFlags)) {
            ctx->windowFlags = config->windowFlags;
        }
    }
    // 全局默认后端配置（创建前设置，key=vsync）合并进窗口标志：
    // raylib 的 vsync 属创建期参数，须在 InitWindow 前以 FLAG_VSYNC_HINT 生效
    int gVsync = 0;
    if (UICornerstone_GetBackendConfigInt(nullptr, PropertyNames::kBackendKeyVsync, &gVsync) && gVsync)
        ctx->windowFlags |= UIWindowFlags::Vsync;

    if (!ctx->initialize()) {
        delete ctx;
        return nullptr;
    }

    if (ctx->window) {
        SSize sz = ctx->window->getSize();
        ctx->viewport = SRect(0, 0, sz.width, sz.height);
        ctx->bench->resized(ctx->viewport);
    }

    // Perform a dummy clear+present to ensure the OpenGL context is active
    // for subsequent texture creation (relevant for OpenGL-based backends).
    if (ctx->renderDevice) {
        ctx->renderDevice->setDrawColor(SColor(0, 0, 0, 0));
        ctx->renderDevice->clear();
        ctx->renderDevice->present();
    }

    registerInstance(ctx);
    // 应用全局后端默认配置（inst == NULL 的 SetBackendConfig* 落点）
    applyBackendDefaults(ctx);
    // 视口缩放初始配置（canvas + mode）：viewport 已就绪，模式应用即重算根变换
    if (config) {
        if (config->structSize >= offsetof(UIInstanceConfig, viewportScaleMode) + sizeof(config->viewportScaleMode)) {
            if (config->canvasWidth > 0.0f && config->canvasHeight > 0.0f) {
                UICornerstone_SetCanvasSize(ctx, config->canvasWidth, config->canvasHeight);
            }
            if (config->viewportScaleMode > 0) {
                ctx->bench->setViewportScaleMode(
                    static_cast<Bench::ViewportScaleMode>(config->viewportScaleMode));
            }
        }
    }
    UI_LOGI(ctx, "created");
    return ctx;
}

UIInstance UICornerstone_CreateViewport(UIInstance parent, UIRect rect) {
    if (!parent || !parent->initialized || parent->destroying) return nullptr;
    if (!parent->ownsBackend) return nullptr;  // 只能从 owner 创建

    auto* vp = new UIContext();
    vp->owner = parent;
    vp->ownsBackend = false;
    vp->callbacks = parent->callbacks;
    vp->viewport = SRect(rect.x, rect.y, rect.w, rect.h);

    if (!vp->initialize()) {
        delete vp;
        return nullptr;
    }
    // initialize() 内兜底 `viewport = owner->viewport` 会覆盖上文写入的区域，
    // 此处须在 initialize 之后重写视口区域（§5.13.4）
    vp->viewport = SRect(rect.x, rect.y, rect.w, rect.h);
    // 三层模型：视口区（含 left/top 偏移的屏幕可见区域）写入 viewport 数据层，
    // bench 恒为画布——off 默认模式下 resized 会将画布置为视口（含偏移）
    vp->bench->resized(vp->viewport);

    parent->children.push_back(vp);
    // 首个子视口自动设为活动视口（键盘事件投递目标）
    if (!parent->activeViewport) parent->activeViewport = vp;

    registerInstance(vp);
    UI_LOGI(vp, "created (viewport %g,%g %gx%g)",
        vp->viewport.left, vp->viewport.top, vp->viewport.width, vp->viewport.height);
    return vp;
}

void UICornerstone_DestroyInstance(UIInstance instance) {
    if (!instance || instance->destroying) return;
    instance->destroying = true;  // 置位：回调重入的 C ABI 入口直接短路
    DragRelease(instance);        // P0-94：拖拽状态清理（owner 销毁/子视口源悬垂防护）
    unregisterInstance(instance);

    // 快照遍历：子视口销毁时会从 owner->children 摘除自身
    auto snapshot = instance->children;
    for (auto* child : snapshot) {
        if (instance->activeViewport == child) {
            instance->activeViewport = nullptr;
        }
        UICornerstone_DestroyInstance(child);
    }
    instance->children.clear();

    instance->destroy();

    // 从 owner 摘除 + 清 activeViewport 引用（直接销毁子视口路径）
    if (instance->owner) {
        if (instance->owner->activeViewport == instance) {
            instance->owner->activeViewport = nullptr;
        }
        auto& cs = instance->owner->children;
        cs.erase(std::remove(cs.begin(), cs.end(), instance), cs.end());
    }

    UI_LOGI(instance, "destroyed");
    delete instance;
}

#if !UICORNERSTONE_BUILD_SHARED
extern "C" UIBackendCallbacks* GetUIBackendCallbacks(void);
#endif

UIInstance UICornerstone_CreateInstanceFromPlugin(
    const char* pluginName,
    const UIInstanceConfig* config)
{
    if (!pluginName || !pluginName[0]) return nullptr;

    char dllName[128];
    snprintf(dllName, sizeof(dllName), "UIBackend_%s.dll", pluginName);
    HMODULE dll = LoadLibraryA(dllName);
    if (!dll) {
#if !UICORNERSTONE_BUILD_SHARED
        printf("UICornerstone: CreateInstanceFromPlugin(%s) — LoadLibrary failed, trying static...\n", pluginName);
        UIBackendCallbacks* callbacks = GetUIBackendCallbacks();
        if (callbacks) {
            printf("UICornerstone: static GetUIBackendCallbacks ready\n");
            return UICornerstone_CreateInstance(callbacks, config);
        }
#endif
        printf("UICornerstone: CreateInstanceFromPlugin(%s) — LoadLibrary failed\n", pluginName);
        return nullptr;
    }

    auto getter = (UIBackendCallbacks*(*)())GetProcAddress(dll, "GetUIBackendCallbacks");
    if (!getter) {
        printf("UICornerstone: %s has no GetUIBackendCallbacks\n", dllName);
        FreeLibrary(dll);
        return nullptr;
    }

    UIBackendCallbacks* callbacks = getter();
    if (!callbacks) {
        printf("UICornerstone: %s GetUIBackendCallbacks returned null\n", dllName);
        FreeLibrary(dll);
        return nullptr;
    }

    printf("UICornerstone: loaded %s\n", dllName);
    return UICornerstone_CreateInstance(callbacks, config);
}

// ============================================================
// 后端配置（inst == NULL → 全局默认；否则运行期当前实例）
// type 约定（与 RenderDevice::setConfig/getConfig 一致）：
//   0 = string, 1 = int, 2 = bool
// ============================================================
int UICornerstone_SetBackendConfig(UIInstance inst, const char* key, const char* value) {
    if (!key || !value) return 0;
    if (!inst) {
        std::lock_guard<std::mutex> lock(s_backendConfigMutex);
        s_backendDefaults[key] = value;
        return 1;
    }
    if (!inst->initialized || inst->destroying || !inst->renderDevice) return 0;
    return inst->renderDevice->setConfig(key, 0, value);
}

int UICornerstone_SetBackendConfigInt(UIInstance inst, const char* key, int value) {
    if (!key) return 0;
    if (!inst) {
        std::lock_guard<std::mutex> lock(s_backendConfigMutex);
        s_backendDefaults[key] = std::to_string(value);
        return 1;
    }
    if (!inst->initialized || inst->destroying || !inst->renderDevice) return 0;
    return inst->renderDevice->setConfig(key, 1, &value);
}

int UICornerstone_SetBackendConfigBool(UIInstance inst, const char* key, int value) {
    return UICornerstone_SetBackendConfigInt(inst, key, value ? 1 : 0);
}

int UICornerstone_GetBackendConfig(UIInstance inst, const char* key, char* value, int maxLen) {
    if (!key || !value || maxLen <= 0) return 0;
    value[0] = '\0';
    if (!inst) {
        std::lock_guard<std::mutex> lock(s_backendConfigMutex);
        auto it = s_backendDefaults.find(key);
        if (it == s_backendDefaults.end()) return 0;
        strncpy(value, it->second.c_str(), static_cast<size_t>(maxLen) - 1);
        value[maxLen - 1] = '\0';
        return 1;
    }
    if (!inst->renderDevice) return 0;
    return inst->renderDevice->getConfig(key, 0, value, maxLen);
}

int UICornerstone_GetBackendConfigInt(UIInstance inst, const char* key, int* value) {
    if (!key || !value) return 0;
    *value = 0;
    if (!inst) {
        std::lock_guard<std::mutex> lock(s_backendConfigMutex);
        auto it = s_backendDefaults.find(key);
        if (it == s_backendDefaults.end()) return 0;
        *value = std::atoi(it->second.c_str());
        return 1;
    }
    if (!inst->renderDevice) return 0;
    return inst->renderDevice->getConfig(key, 1, value, sizeof(int));
}

int UICornerstone_GetBackendConfigBool(UIInstance inst, const char* key, int* value) {
    return UICornerstone_GetBackendConfigInt(inst, key, value);
}

// ============================================================
// 视口控制
// ============================================================
void UICornerstone_SetViewport(UIInstance instance, float x, float y, float w, float h) {
    if (!instance || instance->destroying) return;
    // 三层模型：viewport 恒为屏幕可见区域（数据层），bench 恒为画布顶层
    // （布局空间）——统一经 bench->resized 派发：off 画布=视口（含偏移），
    // fit/stretch 画布尺寸不变，仅重算根变换（anchor 携带视口偏移）
    instance->viewport = SRect(x, y, w, h);
    if (instance->bench) {
        instance->bench->resized(instance->viewport);
    }
    if (instance->themeRuntime) instance->themeRuntime->markResponsiveDirty();
}

void UICornerstone_GetViewport(UIInstance instance, float* x, float* y, float* w, float* h) {
    if (!instance) return;
    if (x) *x = instance->viewport.left;
    if (y) *y = instance->viewport.top;
    if (w) *w = instance->viewport.width;
    if (h) *h = instance->viewport.height;
}

int UICornerstone_SetViewportBackgroundColor(UIInstance instance, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (!instance || instance->destroying) return 0;
    instance->viewportBackground = SColor(r, g, b, a);
    return 1;
}

// ============================================================
// 视口缩放（ViewportScale）
// ============================================================
int UICornerstone_SetViewportScaleMode(UIInstance instance, int mode) {
    if (!instance || instance->destroying) return 0;
    if (mode < 0 || mode > 2) return 0;
    if (!instance->bench) return 0;
    instance->bench->setViewportScaleMode(static_cast<Bench::ViewportScaleMode>(mode));
    return 1;
}

int UICornerstone_GetViewportScaleMode(UIInstance instance, int* mode) {
    if (!instance || !mode || !instance->bench) return 0;
    *mode = static_cast<int>(instance->bench->getViewportScaleMode());
    return 1;
}

UIControlHandle UICornerstone_GetRoot(UIInstance instance) {
    if (!instance || instance->destroying || !instance->bench) return nullptr;
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(instance->bench));
}

int UICornerstone_SetCanvasSize(UIInstance instance, float w, float h) {
    if (!instance || instance->destroying || !instance->bench) return 0;
    if (w <= 0.0f || h <= 0.0f) return 0;
    instance->canvasWidth = w;
    instance->canvasHeight = h;
    // off 下画布恒跟随窗口（原语义），仅记录显式画布声明；
    // fit/stretch 下画布 = 显式声明，置 rect 并重算根变换。
    // 注意：布局空间（bench rect）= 画布原点 (0,0)——left/top 归零是
    // 有意的分层设计：视口偏移（子视口嵌入、窗口 resize）由
    // recomputeViewportTransform 的 anchorX/Y 携带（含 vp.left/top），
    // getDrawRect 以 {m_rect.left + m_anchorX} 计算不双算。若此处保留
    // bench 原 left/top 会与 anchor 叠加造成嵌入场景双重偏移。
    // P0-61③：全模式即时应用（显式画布优先与 recompute 的 off 分支语义一致；fit/stretch 行为不变），
    // 并在根存在布局引擎时重排（根级锚定跟随画布尺寸变化）
    instance->bench->setRect(SRect(0, 0, w, h));
    instance->bench->recomputeViewportTransform();
    instance->bench->reflowChildren();
    return 1;
}

int UICornerstone_GetViewportScale(UIInstance instance, float* sx, float* sy) {
    if (!instance || !instance->bench) return 0;
    if (sx) *sx = instance->bench->getScaleXX();
    if (sy) *sy = instance->bench->getScaleYY();
    return 1;
}

// 实例缩放（画布语义）：置手动缩放 override 后 setScale——off 分支 recompute
// 尊重手动值（不重置 1）；fit/stretch 切换时引擎接管（清除 override）。
// x/y ≤ 0 拒绝。返回 1 成功 / 0 参数无效。
int UICornerstone_SetInstanceScale(UIInstance instance, float xScale, float yScale) {
    if (!instance || instance->destroying || !instance->bench) return 0;
    if (xScale <= 0.0f || yScale <= 0.0f) return 0;
    instance->bench->setManualScale(xScale, yScale);
    return 1;
}

int UICornerstone_GetInstanceScale(UIInstance instance, float* outX, float* outY) {
    if (!instance || !instance->bench) return 0;
    if (outX) *outX = instance->bench->getScaleXX();
    if (outY) *outY = instance->bench->getScaleYY();
    return 1;
}

int UICornerstone_SetViewportAnchor(UIInstance instance, float ax, float ay) {
    if (!instance || instance->destroying || !instance->bench) return 0;
    instance->bench->setViewportAnchor(ax, ay);
    return 1;
}

uint32_t UICornerstone_GetBackendCapabilities(UIInstance instance) {
    if (!instance || !instance->backendManager) return 0;
    return instance->backendManager->capabilities();
}

// ============================================================
// 运行期窗口 API
// ============================================================
int UICornerstone_GetWindowSize(UIInstance instance, float* w, float* h) {
    if (!instance || !instance->window) return 0;
    SSize sz = instance->window->getSize();
    if (w) *w = sz.width;
    if (h) *h = sz.height;
    return 1;
}

int UICornerstone_SetWindowSize(UIInstance instance, float w, float h) {
    if (!instance || !instance->window) return 0;
    auto* win = instance->window;
    if (win->isHeadless()) return 0;
    int iw = w > 0 ? (int)(w + 0.5f) : 0;
    int ih = h > 0 ? (int)(h + 0.5f) : 0;
    win->setSize(iw, ih);
    return 1;
}

void* UICornerstone_GetNativeWindowHandle(UIInstance instance) {
    if (!instance || !instance->window) return nullptr;
    return instance->window->nativeHandle();
}

int UICornerstone_SetWindowVisible(UIInstance instance, int visible) {
    if (!instance || !instance->initialized || instance->destroying) return 0;
    if (instance->owner != nullptr || !instance->ownsBackend || !instance->window) return 0;
    return instance->window->setVisible(visible != 0) ? 1 : 0;
}

int UICornerstone_GetWindowVisible(UIInstance instance, int* visible) {
    if (!visible || !instance || !instance->initialized || instance->destroying) return 0;
    if (instance->owner != nullptr || !instance->ownsBackend || !instance->window) return 0;
    *visible = instance->window->isVisible() ? 1 : 0;
    return 1;
}

int UICornerstone_SetWindowAlwaysOnTop(UIInstance instance, int onTop) {
    if (!instance || !instance->initialized || instance->destroying) return 0;
    if (instance->owner != nullptr || !instance->ownsBackend || !instance->window) return 0;
    return instance->window->setAlwaysOnTop(onTop != 0) ? 1 : 0;
}

int UICornerstone_GetWindowAlwaysOnTop(UIInstance instance, int* onTop) {
    if (!onTop || !instance || !instance->initialized || instance->destroying) return 0;
    if (instance->owner != nullptr || !instance->ownsBackend || !instance->window) return 0;
    *onTop = instance->window->isAlwaysOnTop() ? 1 : 0;
    return 1;
}

int UICornerstone_SetWindowForeground(UIInstance instance) {
    if (!instance || !instance->initialized || instance->destroying) return 0;
    if (instance->owner != nullptr || !instance->ownsBackend || !instance->window) return 0;
    return instance->window->setForeground() ? 1 : 0;
}

void UICornerstone_SetWindowResizeCallback(UIInstance instance,
    UIWindowResizeCallback cb, void* userData) {
    if (!instance) return;
    instance->windowResizeCb = cb;
    instance->windowResizeCbUserData = userData;
}

// WindowResize 分发（pumpInstanceEvents 与注入队列两通路共用）
static void DispatchWindowResize(UIInstance instance, const EventResize& ev) {
    instance->viewport = SRect(0, 0, (float)ev.width, (float)ev.height);
    instance->bench->resized(instance->viewport);
    if (instance->themeRuntime) instance->themeRuntime->markResponsiveDirty();
    if (instance->windowResizeCb) {
        instance->windowResizeCb(ev.width, ev.height, instance->windowResizeCbUserData);
    }
}

// P0-100：OS 拖放分发（两通路共用；ctl=nullptr，eventName="drop-file"）
static void DispatchDropFile(UIInstance instance, const Event& ev) {
    if (!instance || !instance->dropFileCb) return;
    UIEventData d;
    d.eventName = "drop-file";
    d.data.dropFile.path = ev.dropPath.c_str();   // 引擎缓冲：事件存活期内有效
    d.data.dropFile.x = ev.dropX;
    d.data.dropFile.y = ev.dropY;
    d.data.dropFile.isText = ev.customInt;
    instance->dropFileCb(nullptr, &d, instance->dropFileCbUserData);
}

void UICornerstone_SetDropFileCallback(UIInstance instance, UIEventCallback cb, void* userData) {
    if (!instance) return;
    instance->dropFileCb = cb;
    instance->dropFileCbUserData = userData;
}

// P0-100：内部事件队列拖放（EventQueue 注入，如 C++ 层测试/自定义源）→ 实例回调
void DispatchDropFileEvent(UIContext* instance, const Event& evt) {
    if (!instance) return;
    UIInstance owner = instance->owner ? instance->owner : instance;
    DispatchDropFile(owner, evt);
}

// P0-103：菜单点击回调延迟一帧队列 flush（帧起始调用：上一帧已 Render/Present）。
// move-out 重入保护：回调内若再次调用 ProcessEvents，不重入本队列（新点击入新队列、下一帧执行）。
void FlushDeferredMenuClicks(UIContext* instance) {
    if (!instance) return;
    UIInstance owner = instance->owner ? instance->owner : instance;
    if (!owner || owner->deferredClicks.empty()) return;
    std::vector<std::function<void()>> pending;
    pending.swap(owner->deferredClicks);
    for (auto& fn : pending) {
        if (fn) fn();
    }
}

// ============================================================
// 帧循环
// ============================================================
void UICornerstone_PushUIEvent(UIInstance instance, const UIEvent* ue) {
    if (!instance || !instance->initialized || instance->destroying) return;
    if (ue) {
        UIContext::QueuedUIEvent q;
        q.ev = *ue;
        if (ue->type == UI_EVENT_DROP_FILE) {
            // P0-101：指针式载荷在此深拷贝——push 返回后源字符串即可释放/覆盖
            const UIEventDropFile* df = UI_EVENT_DROP_FILE_DATA(ue);
            q.dropPath = (df->path) ? df->path : "";
        }
        std::lock_guard<std::mutex> lock(instance->queuedEventsMutex);
        instance->queuedEvents.push(std::move(q));
    }
}

// CR20261223001：窗口失焦（OS 可能不向控件派发 FocusLost 事件）→ 取消同窗口/实例页签滚动条拖动
static void cancelTabScrollDragTree(Control* ctl) {
    auto* impl = dynamic_cast<ControlImpl*>(ctl);
    if (!impl) return;
    if (auto* tc = dynamic_cast<TabControl*>(ctl)) {
        tc->cancelScrollDrag();
        // 捕获复位：清理父链上对本控件的鼠标捕获（滚动条拖动由父级捕获 TabControl）
        for (Control* p = ctl->getParent(); p; p = p->getParent()) {
            auto* pi = dynamic_cast<ControlImpl*>(p);
            if (pi && pi->getMouseCapturedChild() == ctl) pi->clearMouseCapture(false);
        }
    }
    for (auto& child : impl->getChildren()) cancelTabScrollDragTree(child.get());
}

static void cancelWindowTransientInput(UIInstance instance) {
    if (!instance) return;
    UIInstance root = instance;
    while (root->owner) root = root->owner;
    std::vector<UIInstance> pending{root};
    while (!pending.empty()) {
        UIInstance ctx = pending.back();
        pending.pop_back();
        if (!ctx) continue;
        if (ctx->bench) {
            // bench 类型为 Bench/ControlImpl（含子树）
            cancelTabScrollDragTree(static_cast<Control*>(ctx->bench));
        }
        for (auto* child : ctx->children) pending.push_back(child);
    }
}

// 单实例事件泵：poll 属于本实例窗口的事件并分发（只消费自己的事件，
// 不消费其他窗口的事件，多实例共享全局队列时的隔离保证）。
// 返回是否处理了至少一个事件。
static bool pumpInstanceEvents(UIInstance instance) {
    if (!instance || !instance->initialized || instance->destroying) return false;
    if (!instance->ownsBackend || !instance->inputBackend) return false;

    bool handled = false;
    Event evt;
    while (instance->inputBackend->pollEvent(evt)) {
        handled = true;
        switch (evt.m_type) {
        case EventType::MouseMove:
        case EventType::MouseDown:
        case EventType::MouseUp:
        case EventType::MouseWheel:
            // P0-67：统一路由（捕获 > 浮层优先 > 坐标路由；事件保持窗口绝对坐标分发）
            dispatchMouseByRouting(instance, evt);
            break;
        case EventType::KeyDown:
        case EventType::KeyUp:
            // 键盘事件：先经 Ctrl+Tab 智能路由，未消费则发到当前活动视口
            // （activeViewport 为 null 时回退 owner 自身 bench）
            if (!tryViewportScopeSwitch(instance, evt)) {
                dispatchToBench(keyboardTarget(instance), evt);   // P0-84b
            }
            break;
        case EventType::FocusLost:
            // 窗口失去系统焦点（用户点击了其他窗口/实例）→ 清除本实例焦点，
            // 避免跨实例同时存在焦点环（每个实例的 FocusManager 相互独立）。
            if (instance->focusManager) instance->focusManager->clearFocus();
            if (instance->activeViewport && instance->activeViewport->focusManager)
                instance->activeViewport->focusManager->clearFocus();
            cancelWindowTransientInput(instance);   // CR20261223001：取消滚动条拖动/捕获
            break;
        case EventType::FocusGained:
            break;
        case EventType::TextInput:
            // 文本输入事件：焦点归属优先（P0-84b；owner 聚焦 → owner，否则活动子视口）
            dispatchToBench(keyboardTarget(instance), evt);
            break;
        case EventType::DropFile:   // P0-100：OS 拖放 → 实例级回调
            DispatchDropFile(instance, evt);
            break;
        default:
            // 窗口事件 → owner 自身处理
            if (evt.m_type == EventType::WindowClose) {
                instance->quit = true;
            } else if (evt.m_type == EventType::WindowResize) {
                DispatchWindowResize(instance, evt.resizeEvent);
            }
            break;
        }
    }
    return handled;
}

// 返回是否处理了至少一个事件（供多实例主循环调度：处理完所有实例的
// 事件为止——每个实例只消费自己窗口的事件，总有一个实例能处理队头）
int UICornerstone_ProcessEvents(UIInstance instance) {
    if (!instance || !instance->initialized || instance->destroying) return 0;

    // P0-103：帧起始 flush 延迟的菜单点击回调（上一帧已 Render/Present → 菜单关闭已呈现）
    FlushDeferredMenuClicks(instance);

    bool handled = false;
    if (instance->ownsBackend) {
        // 窗口级别：轮询属于本窗口的输入并分发到子视口（产出 C++ Event）。
        // newFrame 每帧一次（多实例主循环每帧调用一次 ProcessEvents）。
        if (instance->inputBackend) {
            instance->inputBackend->newFrame();
            if (pumpInstanceEvents(instance)) handled = true;
        }
    }

    // 注入队列通路（UIEvent → Event）：所有实例（owner 和 viewport）都处理自己的 queuedEvents
    while (true) {
        UIContext::QueuedUIEvent q;
        {
            std::lock_guard<std::mutex> lock(instance->queuedEventsMutex);
            if (instance->queuedEvents.empty()) break;
            q = std::move(instance->queuedEvents.front());
            instance->queuedEvents.pop();
        }

        UIEvent ue = q.ev;
        if (ue.type == UI_EVENT_DROP_FILE) {
            // P0-101：指针重指队列内深拷贝（消费期有效）
            UIEventDropFile df = *UI_EVENT_DROP_FILE_DATA(&ue);
            df.path = q.dropPath.c_str();
            memcpy(ue.data, &df, sizeof(df));
        }

        Event event;
        if (!uiEventToEvent(ue, event)) continue;

        handled = true;
        if (event.m_type == EventType::WindowClose) {
            instance->quit = true;
        } else if (event.m_type == EventType::WindowResize) {
            DispatchWindowResize(instance, event.resizeEvent);
        } else if (event.m_type == EventType::FocusLost) {
            // 与轮询通路（pumpInstanceEvents）语义一致：窗口失去系统焦点
            // → 清除本实例焦点（含活动子视口），避免跨实例焦点环并存
            if (instance->focusManager) instance->focusManager->clearFocus();
            if (instance->activeViewport && instance->activeViewport->focusManager)
                instance->activeViewport->focusManager->clearFocus();
            cancelWindowTransientInput(instance);   // CR20261223001：取消滚动条拖动/捕获
        } else if (event.m_type == EventType::KeyDown || event.m_type == EventType::KeyUp) {
            if (!tryViewportScopeSwitch(instance, event)) {
                dispatchToBench(keyboardTarget(instance), event);   // P0-84b
            }
        } else if (event.m_type == EventType::MouseMove || event.m_type == EventType::MouseDown ||
                   event.m_type == EventType::MouseUp || event.m_type == EventType::MouseWheel) {
            // P0-67（复核 Q-3）：注入与真实事件统一路由（浮层优先/子视口捕获/坐标路由）
            dispatchMouseByRouting(instance, event);
        } else if (event.m_type == EventType::TextInput) {
            dispatchToBench(keyboardTarget(instance), event);   // P0-84b
        } else if (event.m_type == EventType::DropFile) {
            DispatchDropFile(instance, event);   // P0-100：注入通路（合成拖放）
        } else {
            dispatchToBench(instance, event);
        }
    }
    return handled ? 1 : 0;
}

void UICornerstone_Update(UIInstance instance, double deltaTime) {
    (void)deltaTime;
    if (!instance || !instance->initialized || instance->destroying) return;
    instance->flushNestedPartReapply();
    if (instance->themeRuntime && instance->themeRuntime->consumeResponsiveDirty()) {
        applyThemeAllRoots(instance);
    }
    if (instance->bench) {
        instance->bench->eventLoopEntry();
        instance->bench->update();
    }
    // CR20261112001：渲染帧之外集中烘焙文字柔光，避免帧中切换 RenderTarget
    if (instance->shadowCache) instance->shadowCache->processPending();
}

void UICornerstone_Render(UIInstance instance) {
    if (!instance || !instance->initialized || instance->destroying) return;
    if (!instance->renderDevice || !instance->bench) return;
    instance->renderDevice->pushClipRect(instance->viewport);
    // 视口背景色：填充整个视口区域（fit/stretch 画布留白处也生效），
    // 默认透明（alpha=0）时跳过，行为与原"仅 clear 透出"一致
    if (instance->viewportBackground.alpha() > 0.0f) {
        instance->renderDevice->setDrawColor(instance->viewportBackground);
        instance->renderDevice->fillRect(instance->viewport);
    }
    instance->bench->draw();
    // CR20261129001：无 owner 且无子视口的独立实例保留 Render 内兼容绘制（根帧号门控/去重）
    if (instance->tooltip && instance->owner == nullptr && instance->children.empty())
        instance->tooltip->drawOverlay();
    instance->renderDevice->popClipRect();
}


// ============================================================
// P0-94：通用拖拽框架（Phase 1 核心 + Phase 2 内置行为）
//   状态机：Idle → Pending（阈值）→ Dragging → Drop/Abort；owner 实例持有；
//   拖动期 Move/Up/Esc 由本前置钩子消费；跨子视口经 resolveMouseTarget 解析目标。
// ============================================================
namespace {
struct DragState {
    bool pending = false;
    bool dragging = false;
    Control* source = nullptr;
    float startX = 0.0f, startY = 0.0f;
    float lastX = 0.0f, lastY = 0.0f;
    float threshold = 4.0f;
    // 载荷（MouseDown 捕获，拖动期不变）
    int kind = UI_DRAG_KIND_NONE;
    std::string id, text;
    int index = -1;
    void* userData = nullptr;
    // 目标/落点
    Control* target = nullptr;
    int hintKind = UI_DROP_HINT_NONE;
    int hintIndex = -1;
    std::string hintTargetId;
    bool accept = true;
    bool visual = true;
    SharedFont ghostFont;
};
} // namespace

static UIInstance dragOwnerOf(UIInstance instance) {
    return (instance && instance->owner) ? instance->owner : instance;
}
static DragState* dragStateOf(UIInstance instance, bool create) {
    UIInstance owner = dragOwnerOf(instance);
    if (!owner) return nullptr;
    if (!owner->dragState && create) owner->dragState = new DragState();
    return static_cast<DragState*>(owner->dragState);
}
static void dragReset(DragState& s) {
    s.pending = false;
    s.dragging = false;
    s.source = nullptr;
    s.target = nullptr;
    s.hintKind = UI_DROP_HINT_NONE;
    s.hintIndex = -1;
    s.hintTargetId.clear();
    s.kind = UI_DRAG_KIND_NONE;
    s.id.clear();
    s.text.clear();
    s.index = -1;
    s.userData = nullptr;
    s.accept = true;
}
static Control* deepHitControl(Control* root, float x, float y) {
    auto* impl = dynamic_cast<ControlImpl*>(root);
    if (!impl) return nullptr;
    auto& kids = impl->getChildren();
    for (auto it = kids.rbegin(); it != kids.rend(); ++it) {
        Control* c = it->get();
        if (!c->getVisible() || !c->isContainsPoint(x, y)) continue;
        Control* deeper = deepHitControl(c, x, y);
        return deeper ? deeper : c;
    }
    return nullptr;
}
static void captureDragPayload(DragState& s, Control* ctl, float x, float y) {
    s.kind = UI_DRAG_KIND_CONTROL;
    s.id.clear(); s.text.clear(); s.index = -1; s.userData = nullptr;
    if (auto* tv = dynamic_cast<TreeView*>(ctl)) {
        int row = tv->hitTestRow(x, y);
        auto node = (row >= 0) ? tv->getNodeAtRow(row) : nullptr;
        if (node) { s.kind = UI_DRAG_KIND_TREE_NODE; s.id = node->id; s.index = row; s.text = node->label; s.userData = node->userData; }
    } else if (auto* lv = dynamic_cast<ListView*>(ctl)) {
        SRect ldr = lv->getDrawRect();   // hitTestRow 期望内容局部 y
        float lsy = lv->getScaleYY() != 0.0f ? lv->getScaleYY() : 1.0f;
        int row = lv->hitTestRow((y - ldr.top) / lsy);
        if (row >= 0 && row < lv->getRowCount()) {
            auto& r = lv->getRow(row);
            s.kind = UI_DRAG_KIND_LIST_ROW; s.id = r.id; s.index = row;
            if (!r.cells.empty()) s.text = r.cells[0];
            s.userData = r.userData;
        }
    } else if (auto* tc = dynamic_cast<TabControl*>(ctl)) {
        SRect dr = tc->getDrawRect();
        float sx = tc->getScaleXX() != 0.0f ? tc->getScaleXX() : 1.0f;
        float sy = tc->getScaleYY() != 0.0f ? tc->getScaleYY() : 1.0f;
        float lx = (x - dr.left) / sx, ly = (y - dr.top) / sy;
        const auto& tabs = tc->getTabs();
        for (int i = 0; i < (int)tabs.size(); ++i) {
            const SRect& r = tabs[i].tabRect;
            if (lx >= r.left && lx < r.left + r.width && ly >= r.top && ly < r.top + r.height) {
                s.kind = UI_DRAG_KIND_TAB_PAGE; s.id = tabs[i].title; s.index = i; s.text = tabs[i].title;
                break;
            }
        }
    }
    // HostData 覆盖（drag-data/drag-userdata）
    const char* ds = nullptr;
    if (ctl->getStringProperty(PropertyNames::kDragData, ds) && ds && ds[0]) { s.kind = UI_DRAG_KIND_HOST; s.text = ds; }
    void* ud = nullptr;
    if (ctl->getPtrProperty(PropertyNames::kDragUserData, ud) && ud) { s.kind = UI_DRAG_KIND_HOST; s.userData = ud; }
}
static void computeDropHint(DragState& s, Control* target, float x, float y) {
    s.hintKind = UI_DROP_HINT_INSIDE;
    s.hintIndex = -1;
    s.hintTargetId.clear();
    if (auto* tv = dynamic_cast<TreeView*>(target)) {
        int row = tv->hitTestRow(x, y);
        auto node = (row >= 0) ? tv->getNodeAtRow(row) : nullptr;
        if (node) {
            s.hintTargetId = node->id;
            s.hintIndex = row;
            SRect dr = tv->getDrawRect();
            float sy = tv->getScaleYY() != 0.0f ? tv->getScaleYY() : 1.0f;
            float rh = tv->getRowHeight() * sy;
            float frac = (rh > 0.0f) ? std::fmod(std::max(0.0f, y - dr.top), rh) / rh : 0.5f;
            if (frac < 0.25f) s.hintKind = UI_DROP_HINT_BEFORE;
            else if (frac > 0.75f) s.hintKind = UI_DROP_HINT_AFTER;
            else s.hintKind = UI_DROP_HINT_INTO;
        }
    } else if (auto* lv = dynamic_cast<ListView*>(target)) {
        SRect ldr = lv->getDrawRect();
        float lsy = lv->getScaleYY() != 0.0f ? lv->getScaleYY() : 1.0f;
        int row = lv->hitTestRow((y - ldr.top) / lsy);
        s.hintKind = UI_DROP_HINT_ROW;
        s.hintIndex = row;
        if (row >= 0 && row < lv->getRowCount()) s.hintTargetId = lv->getRow(row).id;
    } else if (auto* tc = dynamic_cast<TabControl*>(target)) {
        SRect dr = tc->getDrawRect();
        float sx = tc->getScaleXX() != 0.0f ? tc->getScaleXX() : 1.0f;
        float lx = (x - dr.left) / sx;
        // P0-96：单轴（lx）计算插入位，clamp 到 [0, n]——自目标拖到页体/空白亦取最近插入位（不再一律落尾）
        const auto& tabs = tc->getTabs();
        int ins = (int)tabs.size();
        for (int i = 0; i < (int)tabs.size(); ++i) {
            const SRect& r = tabs[i].tabRect;
            if (lx < r.left + r.width * 0.5f) { ins = i; break; }
        }
        s.hintKind = UI_DROP_HINT_INDEX;
        s.hintIndex = ins;
    }
}
static Control* findDropTarget(UIInstance owner, float x, float y, Control* src) {
    UIInstance inst = resolveMouseTarget(owner, x, y);
    if (!inst) inst = owner;
    Control* hit = (inst->bench) ? deepHitControl(dynamic_cast<Control*>(inst->bench), x, y) : nullptr;
    for (Control* c = hit; c != nullptr; c = c->getParent()) {
        auto* impl = dynamic_cast<ControlImpl*>(c);
        if (impl && impl->isDroppable()) return c;
    }
    // P0-96：纯 reorderable 源自目标（外部 droppable 优先；光标在源子树内 → 返回源自身）
    if (src) {
        auto* si = dynamic_cast<ControlImpl*>(src);
        if (si && si->isReorderable()) {
            for (Control* c = hit; c != nullptr; c = c->getParent()) {
                if (c == src) return src;
            }
        }
    }
    return nullptr;
}
static void fireDragEvent(Control* ctl, const char* name, const DragState& s, int dropped) {
    auto* impl = dynamic_cast<ControlImpl*>(ctl);
    if (!impl) return;
    ControlImpl::DragEventBundle b;
    b.kind = s.kind;
    b.id = s.id.c_str();
    b.index = s.index;
    b.text = s.text.c_str();
    b.userData = s.userData;
    b.source = s.source;
    b.hintKind = s.hintKind;
    b.hintIndex = s.hintIndex;
    b.hintTargetId = s.hintTargetId.c_str();
    b.dropped = dropped;
    impl->fireCCallback(name, ControlImpl::CCallbackData::Drag, &b);
}
static void applyBuiltInReorder(DragState& s) {
    if (!s.source || s.source != s.target) return;
    auto* srcImpl = dynamic_cast<ControlImpl*>(s.source);
    if (!srcImpl || !srcImpl->isReorderable()) return;
    if (auto* tc = dynamic_cast<TabControl*>(s.source); tc && s.kind == UI_DRAG_KIND_TAB_PAGE) {
        const int n = tc->getTabCount();
        int from = s.index;
        int ins = s.hintIndex;
        if (ins < 0) ins = n;
        // hintIndex 为摘除前的插入槽位；moveTab 的 to=摘除后最终索引（源在槽前则 -1）
        int to = (from < ins) ? ins - 1 : ins;
        if (to < 0) to = 0;
        if (to >= n) to = n - 1;
        if (from >= 0 && from != to && tc->moveTab(from, to)) {
            DragState tmp = s;
            tmp.index = from;
            tmp.hintIndex = to;
            fireDragEvent(tc, PropertyNames::kEventTabReordered, tmp, 1);
        }
        return;
    }
    if (auto* tv = dynamic_cast<TreeView*>(s.source); tv && s.kind == UI_DRAG_KIND_TREE_NODE) {
        std::string parentId;
        int idx = -1;
        if (s.hintKind == UI_DROP_HINT_INTO) {
            if (s.hintTargetId == s.id) return;   // 自 INTO 无效
            parentId = s.hintTargetId;
        } else if (s.hintKind == UI_DROP_HINT_BEFORE || s.hintKind == UI_DROP_HINT_AFTER) {
            if (!s.hintTargetId.empty()) {
                if (s.hintTargetId == s.id) return;   // 自前后落点 → 无操作
                const bool after = (s.hintKind == UI_DROP_HINT_AFTER);
                parentId = tv->getParentId(s.hintTargetId);
                int tIdx = tv->getChildIndex(s.hintTargetId);
                if (tv->getParentId(s.id) == parentId) {
                    int srcIdx = tv->getChildIndex(s.id);
                    if (srcIdx >= 0) {
                        // 已紧邻目标（无变化）→ 不动作
                        if ((!after && srcIdx == tIdx - 1) || (after && srcIdx == tIdx + 1)) return;
                        // 同父且源在目标之前：摘除源使目标前移 1 → 补偿
                        if (srcIdx < tIdx) idx = tIdx + (after ? 0 : -1);
                        else idx = tIdx + (after ? 1 : 0);
                    }
                }
                if (idx < 0) idx = tIdx + (after ? 1 : 0);
            } else {
                return;
            }
        } else {
            return;
        }
        if (tv->moveNode(s.id, parentId, idx)) {
            fireDragEvent(tv, PropertyNames::kEventReordered, s, 1);
        }
        return;
    }
    if (auto* lv = dynamic_cast<ListView*>(s.source); lv && s.kind == UI_DRAG_KIND_LIST_ROW) {
        int from = s.index, to = s.hintIndex;
        if (from >= 0 && to >= 0 && from != to && lv->moveRow(from, to)) {
            fireDragEvent(lv, PropertyNames::kEventReordered, s, 1);
        }
        return;
    }
}

bool DragPreHandleEvent(UIContext* instance, const Event& evt) {
    if (!instance) return false;
    UIInstance owner = dragOwnerOf(instance);
    DragState* s = dragStateOf(owner, false);

    if (evt.m_type == EventType::MouseDown && evt.mouseButton.button == MouseButton::Left) {
        Control* hit = instance->bench ? deepHitControl(dynamic_cast<Control*>(instance->bench),
                                                        evt.mouseButton.x, evt.mouseButton.y) : nullptr;
        Control* src = nullptr;
        for (Control* c = hit; c != nullptr; c = c->getParent()) {
            auto* impl = dynamic_cast<ControlImpl*>(c);
            if (impl && (impl->isDraggable() || impl->isReorderable())) { src = c; break; }
        }
        if (!src) return false;
        s = dragStateOf(owner, true);
        if (!s) return false;
        dragReset(*s);
        s->pending = true;
        s->source = src;
        s->startX = s->lastX = evt.mouseButton.x;
        s->startY = s->lastY = evt.mouseButton.y;
        auto* srcImpl = dynamic_cast<ControlImpl*>(src);
        s->threshold = srcImpl ? srcImpl->dragThresholdValue() : 4.0f;
        s->visual = srcImpl ? srcImpl->dragVisualEnabled() : true;
        captureDragPayload(*s, src, evt.mouseButton.x, evt.mouseButton.y);
        if (srcImpl && !srcImpl->isDraggable() && s->kind == UI_DRAG_KIND_CONTROL) {
            dragReset(*s);   // P0-96：纯 reorderable 未命中可重排项（且无 drag-data/userdata 覆盖）→ 不起拖
            return false;
        }
        return false;   // 不消费：点击语义保留
    }

    if (!s || (!s->pending && !s->dragging)) return false;

    if (evt.m_type == EventType::MouseMove) {
        float x = evt.mousePos.x, y = evt.mousePos.y;
        s->lastX = x;
        s->lastY = y;
        if (s->pending && !s->dragging) {
            float dx = x - s->startX, dy = y - s->startY;
            if (dx * dx + dy * dy < s->threshold * s->threshold) return false;
            s->dragging = true;
            fireDragEvent(s->source, PropertyNames::kEventDragStart, *s, 0);
        }
        if (!s->dragging) return false;
        Control* tgt = findDropTarget(owner, x, y, s->source);
        int oldHintKind = s->hintKind, oldHintIndex = s->hintIndex;
        std::string oldTargetId = s->hintTargetId;
        Control* oldTarget = s->target;
        s->target = tgt;
        if (tgt) {
            computeDropHint(*s, tgt, x, y);
        } else {
            s->hintKind = UI_DROP_HINT_NONE;
            s->hintIndex = -1;
            s->hintTargetId.clear();
        }
        if (tgt != oldTarget || s->hintKind != oldHintKind || s->hintIndex != oldHintIndex
            || s->hintTargetId != oldTargetId) {
            s->accept = true;   // P0-94 补充 1：目标/落点变化重置接受态
            if (tgt) {
                fireDragEvent(tgt, PropertyNames::kEventDragOver, *s, 0);
            }
        }
        return true;   // 拖动期消费 Move
    }
    if (evt.m_type == EventType::MouseUp && evt.mouseButton.button == MouseButton::Left) {
        if (!s->dragging) { s->pending = false; return false; }   // 未达阈值 → 普通点击
        int dropped = 0;
        if (s->target && s->accept) {
            fireDragEvent(s->target, PropertyNames::kEventDrop, *s, 0);
            applyBuiltInReorder(*s);
            dropped = 1;
        }
        fireDragEvent(s->source, PropertyNames::kEventDragEnd, *s, dropped);
        dragReset(*s);
        return true;
    }
    if (evt.m_type == EventType::KeyDown && evt.keyEvent.keycode == KeyCode::Escape) {
        if (s->dragging) {
            fireDragEvent(s->source, PropertyNames::kEventDragEnd, *s, 0);
            dragReset(*s);
            return true;
        }
        s->pending = false;
        return false;
    }
    if (evt.m_type == EventType::FocusLost) {
        if (s->dragging) fireDragEvent(s->source, PropertyNames::kEventDragEnd, *s, 0);
        dragReset(*s);
        return false;
    }
    return false;
}

void DragRenderOverlay(UIInstance instance) {
    UIInstance owner = dragOwnerOf(instance);
    DragState* s = dragStateOf(owner, false);
    if (!s || !s->dragging || !s->visual) return;
    RenderDevice* dev = instance->renderDevice;
    if (!dev) return;
    SColor ghostBg{40, 40, 46, 220}, ghostTx{235, 235, 235}, ind{0, 122, 204};
    auto* srcImpl = dynamic_cast<ControlImpl*>(s->source);
    if (srcImpl) {
        srcImpl->getColorProperty(PropertyNames::kDragGhostBackground, ghostBg);
        srcImpl->getColorProperty(PropertyNames::kDragGhostText, ghostTx);
        srcImpl->getColorProperty(PropertyNames::kDragIndicatorColor, ind);
    }
    const std::string label = !s->text.empty() ? s->text : std::string();
    size_t labelChars = 0;   // P0-97：按码点计宽（UTF-8 多字节不再偏宽）
    for (size_t i = 0; i < label.size(); ++i) {
        if ((static_cast<unsigned char>(label[i]) & 0xC0) != 0x80) ++labelChars;
    }
    float gw = 24.0f + (float)labelChars * 8.0f;
    float gh = 22.0f;
    SRect g(s->lastX + 12.0f, s->lastY + 12.0f, gw, gh);
    dev->setDrawColor(ghostBg);
    dev->fillRect(g);
    dev->setDrawColor(ind);
    dev->fillRect(SRect(g.left, g.top, g.width, 1.0f));
    dev->fillRect(SRect(g.left, g.bottom() - 1.0f, g.width, 1.0f));
    dev->fillRect(SRect(g.left, g.top, 1.0f, g.height));
    dev->fillRect(SRect(g.right() - 1.0f, g.top, 1.0f, g.height));
    if (!label.empty() && s->source) {
        TextRenderer* tr = s->source->getTextRenderer();
        if (tr) {
            if (!s->ghostFont) {
                auto it = ConstDef::fontFiles.find(FontName::HarmonyOS_Sans_SC_Regular);
                if (it != ConstDef::fontFiles.end()) {
                    try {
                        // P0-97：与常规控件同口径——provider 内存流优先（消除 CWD 相对路径直开报错）
                        ResourceProvider* provider = s->source->getResourceProvider();
                        auto data = provider ? provider->readFile(it->second) : nullptr;
                        if (data && !data->empty()) {
                            s->ghostFont = tr->loadFontFromMemoryWithText(data->data(), data->size(), 14, label);
                        } else {
                            s->ghostFont = tr->loadFont(it->second, 14);   // 兜底：宿主直通路径语义
                        }
                    } catch (...) {}
                }
            }
            if (s->ghostFont) tr->drawText(s->ghostFont.get(), label, g.left + 6.0f, g.top + gh - 5.0f, ghostTx);
        }
    }
    if (s->target && s->hintKind != UI_DROP_HINT_NONE) {
        dev->setDrawColor(ind);
        SRect tr2 = s->target->getDrawRect();
        switch (s->hintKind) {
            case UI_DROP_HINT_INSIDE:
            case UI_DROP_HINT_INTO:
                dev->fillRect(SRect(tr2.left, tr2.top, tr2.width, 2.0f));
                dev->fillRect(SRect(tr2.left, tr2.bottom() - 2.0f, tr2.width, 2.0f));
                dev->fillRect(SRect(tr2.left, tr2.top, 2.0f, tr2.height));
                dev->fillRect(SRect(tr2.right() - 2.0f, tr2.top, 2.0f, tr2.height));
                break;
            case UI_DROP_HINT_BEFORE:
            case UI_DROP_HINT_AFTER:
            case UI_DROP_HINT_ROW:
                dev->fillRect(SRect(tr2.left, s->lastY - 1.0f, tr2.width, 2.0f));
                break;
            case UI_DROP_HINT_INDEX:
                dev->fillRect(SRect(s->lastX - 1.0f, tr2.top, 2.0f, tr2.height));
                break;
            default:
                break;
        }
    }
}

void DragRelease(UIInstance instance) {
    if (!instance) return;
    if (instance->dragState) {
        delete static_cast<DragState*>(instance->dragState);
        instance->dragState = nullptr;
        return;
    }
    // 子视口销毁：若拖拽源属于该视口，清理 owner 状态（防悬垂）
    UIInstance owner = dragOwnerOf(instance);
    DragState* s = dragStateOf(owner, false);
    if (s && s->source && s->source->getContext() == instance) {
        dragReset(*s);
    }
}

bool DragQueryActive(const Control* ctl) {
    if (!ctl) return false;
    UIInstance owner = dragOwnerOf(ctl->getContext());
    DragState* s = dragStateOf(owner, false);
    return s && (s->dragging || s->pending) && s->source == ctl;
}

void DragSetAccept(const Control* ctl, bool accept) {
    if (!ctl) return;
    UIInstance owner = dragOwnerOf(ctl->getContext());
    DragState* s = dragStateOf(owner, false);
    if (s && s->dragging && s->target == ctl) s->accept = accept;
}

// CR20261129001：Tooltip 子树并集（隐藏子树跳过，避免无意义 force）
static SRect tooltipSubtreeRect(Control* c) {
    auto* impl = dynamic_cast<ControlImpl*>(c);
    if (!c || !impl || !c->getVisible()) return SRect(0, 0, 0, 0);
    SRect r = c->getDrawRect();
    for (auto& ch : impl->getChildren()) {
        SRect cr = tooltipSubtreeRect(ch.get());
        if (cr.width <= 0.0f || cr.height <= 0.0f) continue;
        const float l = std::min(r.left, cr.left), t = std::min(r.top, cr.top);
        const float rr = std::max(r.left + r.width, cr.left + cr.width);
        const float bb = std::max(r.top + r.height, cr.top + cr.height);
        r = SRect(l, t, rr - l, bb - t);
    }
    return r;
}

static bool tooltipRectsIntersect(const SRect& a, const SRect& b) {
    return a.left < b.left + b.width && b.left < a.left + a.width &&
           a.top < b.top + b.height && b.top < a.top + a.height;
}

// 子视口递归补画（各自 viewport 裁剪；未渲染/隐藏由 A1 根帧号门控跳过）
static void renderTooltipsRecursive(UIInstance inst) {
    if (!inst || inst->destroying || !inst->renderDevice) return;
    if (inst->tooltip && inst->bench && inst->bench->getVisible()) {
        inst->renderDevice->pushClipRect(inst->viewport);
        inst->tooltip->drawOverlay();
        inst->renderDevice->popClipRect();
    }
    for (UIContext* child : inst->children) renderTooltipsRecursive(child);
}

void UICornerstone_RenderOverlays(UIInstance instance) {
    DragRenderOverlay(instance);   // P0-94：拖拽 ghost/落点指示（内部自判）
    if (!instance || !instance->initialized || instance->destroying) return;
    if (!instance->renderDevice || !instance->bench) return;
    // P0-52①：仅重绘 bench 顶层可见浮层（含子树），按 bench 子序（z-order），裁剪同 Render
    instance->renderDevice->pushClipRect(instance->viewport);
    for (auto& child : instance->bench->getChildren()) {
        if (isOverlayControl(child.get())) child->draw();
    }
    instance->renderDevice->popClipRect();

    // CR20261129001：最终浮层——owner Tooltip（A2：仅兼容路径本帧已画过且子树相交才 force）
    if (instance->tooltip) {
        bool force = false;
        if (instance->tooltip->isVisible() && instance->tooltip->wasDrawnThisFrame()) {
            const SRect tipRect = instance->tooltip->getOverlayRect();
            for (auto& child : instance->bench->getChildren()) {
                if (!isOverlayControl(child.get())) continue;
                if (tooltipRectsIntersect(tooltipSubtreeRect(child.get()), tipRect)) { force = true; break; }
            }
        }
        instance->renderDevice->pushClipRect(instance->viewport);
        instance->tooltip->drawOverlay(force);
        instance->renderDevice->popClipRect();
    }
    // 子视口 Tooltip：owner 阶段统一补画（子视口内容已在 RenderViewport 阶段绘制）
    renderTooltipsRecursive(instance);
}

void UICornerstone_Clear(UIInstance instance) {
    if (!instance || !instance->initialized || instance->destroying) return;
    if (!instance->renderDevice) return;
    instance->renderDevice->setDrawColor(SColor(0.2f, 0.2f, 0.22f, 1.0f));
    instance->renderDevice->clear();
}

// CR20261129001：根帧号同步（跳过 destroying 实例）
static void syncRootFrameRecursive(UIContext* ctx, uint64_t frame) {
    if (!ctx || ctx->destroying) return;
    ctx->rootFrame = frame;
    for (UIContext* child : ctx->children) syncRootFrameRecursive(child, frame);
}

void UICornerstone_Present(UIInstance instance) {
    if (!instance || !instance->initialized || instance->destroying) return;
    // CR20261129001：仅根实例推进帧号；宿主每帧 Present（RenderOverlays 在其之前）
    if (!instance->owner) {
        const uint64_t f = ++instance->rootFrame;
        for (UIContext* child : instance->children) syncRootFrameRecursive(child, f);
    }
    if (instance->renderDevice) instance->renderDevice->present();
}

int UICornerstone_IsQuitRequested(UIInstance instance) {
    return (instance && instance->quit) ? 1 : 0;
}

// ============================================================
// Debug 辅助
// ============================================================
int UICornerstone_Debug_GetAliveCount(void) {
#ifdef _DEBUG
    std::lock_guard<std::mutex> lock(s_registryMutex);
    return (int)s_aliveInstances.size();
#else
    return 0;
#endif
}

UIInstance UICornerstone_Debug_GetAliveInstance(int index) {
#ifdef _DEBUG
    std::lock_guard<std::mutex> lock(s_registryMutex);
    if (index >= 0 && index < (int)s_aliveInstances.size())
        return s_aliveInstances[index];
    return nullptr;
#else
    (void)index;
    return nullptr;
#endif
}

UIInstance UICornerstone_Debug_GetActiveViewport(UIInstance instance) {
    if (!instance || instance->destroying) return nullptr;
    return instance->activeViewport;
}

int UICornerstone_Debug_IsControlFocused(UIInstance instance, UIControlHandle control) {
    if (!instance || instance->destroying || !control) return 0;
    auto* c = static_cast<Control*>(control);
    return c->getFocused() ? 1 : 0;
}

// P0-52：鼠标目标解析探针（注入事件不经坐标路由，测试用本探针验证浮层优先/
// 关闭恢复；x/y 为窗口绝对坐标）。返回 1=owner（含浮层优先与空白区）/ 0=子视口。
// P0-84c：句柄归属校验（Release 可用；1=属于本实例 0=不属于/非法）——供调用方构建期自检
int UICornerstone_Debug_ValidateHandle(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return 0;
    return instanceHoldsControl(instance, static_cast<Control*>(ctl)) ? 1 : 0;
}

int UICornerstone_IsPointInVisiblePopup(UIInstance instance, float x, float y) {
    return pointInVisiblePopupOnInstance(instance, x, y) ? 1 : 0;
}

int UICornerstone_SetTooltipEnabled(UIInstance instance, int enabled) {
    if (!instance || instance->destroying) return 0;
    if (!instance->tooltip) instance->tooltip = std::make_shared<TooltipManager>(instance);
    instance->tooltip->setEnabled(enabled != 0);
    return 1;
}
int UICornerstone_GetTooltipEnabled(UIInstance instance, int* out) {
    if (!instance || !out || instance->destroying) return 0;
    if (!instance->tooltip) instance->tooltip = std::make_shared<TooltipManager>(instance);
    *out = instance->tooltip->isEnabled() ? 1 : 0;
    return 1;
}
int UICornerstone_SetTooltipDelay(UIInstance instance, int delayMs) {
    if (!instance || instance->destroying) return 0;
    if (delayMs < 0 || delayMs > 10000) return 0;
    if (!instance->tooltip) instance->tooltip = std::make_shared<TooltipManager>(instance);
    instance->tooltip->setDelayMs(delayMs);
    return 1;
}
int UICornerstone_GetTooltipDelay(UIInstance instance, int* out) {
    if (!instance || !out || instance->destroying) return 0;
    if (!instance->tooltip) instance->tooltip = std::make_shared<TooltipManager>(instance);
    *out = instance->tooltip->getDelayMs();
    return 1;
}
int UICornerstone_SetTooltipMaxWidth(UIInstance instance, float maxWidth) {
    if (!instance || instance->destroying) return 0;
    if (!std::isfinite(maxWidth) || maxWidth < 80.0f || maxWidth > 4096.0f) return 0;
    if (!instance->tooltip) instance->tooltip = std::make_shared<TooltipManager>(instance);
    instance->tooltip->setMaxWidth(maxWidth);
    return 1;
}
int UICornerstone_GetTooltipMaxWidth(UIInstance instance, float* out) {
    if (!instance || !out || instance->destroying) return 0;
    if (!instance->tooltip) instance->tooltip = std::make_shared<TooltipManager>(instance);
    *out = instance->tooltip->getMaxWidth();
    return 1;
}
int UICornerstone_DismissTooltip(UIInstance instance) {
    if (!instance || instance->destroying || !instance->tooltip) return 0;
    instance->tooltip->dismiss();
    return 1;
}

int UICornerstone_SetTooltipProvider(UIInstance instance, UITooltipProviderCallback cb, void* user) {
    if (!instance || instance->destroying) return 0;
    if (!instance->tooltip) instance->tooltip = std::make_shared<TooltipManager>(instance);
    return instance->tooltip->setProvider(
        reinterpret_cast<TooltipManager::ProviderCallback>(cb), user);
}

int UICornerstone_Debug_RouteMouseTarget(UIInstance instance, float x, float y) {
    if (!instance || !instance->initialized || instance->destroying) return 1;
    UIInstance t = resolveMouseTarget(instance, x, y);
    return (t == nullptr || t == instance) ? 1 : 0;   // nullptr=空白区（回退 owner）
}

int UICornerstone_Debug_IsControlHovered(UIInstance instance, UIControlHandle control) {
#ifdef _DEBUG
    if (!instance || instance->destroying || !control) return 0;
    auto* c = static_cast<Control*>(control);
    return c->isMouseInside() ? 1 : 0;
#else
    (void)instance; (void)control;
    return 0;
#endif
}

int UICornerstone_Debug_SetMousePosition(UIInstance instance, float x, float y) {
#ifdef _DEBUG
    if (!instance || instance->destroying) return 0;
    instance->debugMouseOverride = true;
    instance->debugMouseX = x;
    instance->debugMouseY = y;
    return 1;
#else
    (void)instance; (void)x; (void)y;
    return 0;
#endif
}

int UICornerstone_Debug_ClearMousePosition(UIInstance instance) {
#ifdef _DEBUG
    if (!instance || instance->destroying) return 0;
    instance->debugMouseOverride = false;
    return 1;
#else
    (void)instance;
    return 0;
#endif
}

int UICornerstone_SetContentPadding(UIInstance instance, UIControlHandle ctl, float left, float top, float right, float bottom) {
    if (!instance || !ctl) return 0;
    Control* c = validateControl(instance, ctl);
    auto* impl = dynamic_cast<ControlImpl*>(c);
    if (!impl) return 0;
    impl->setContentPadding(Margin{left, top, right, bottom});
    if (instance->themeRuntime) instance->themeRuntime->recordExplicitString(c, PropertyNames::kContentPadding,
        (std::to_string(left)+" "+std::to_string(top)+" "+std::to_string(right)+" "+std::to_string(bottom)).c_str());
    return 1;
}

int UICornerstone_GetContentPadding(UIInstance instance, UIControlHandle ctl, float* left, float* top, float* right, float* bottom) {
    if (!instance || !ctl) return 0;
    Control* c = validateControl(instance, ctl);
    auto* impl = dynamic_cast<ControlImpl*>(c);
    if (!impl) return 0;
    Margin m = impl->getContentPadding();
    if (left) *left = m.left; if (top) *top = m.top;
    if (right) *right = m.right; if (bottom) *bottom = m.bottom;
    return 1;
}

// ============================================================
// CR20261102001/003：CSS-like 主题 / 响应式
// ============================================================
static void applyThemeAllRoots(UIInstance instance) {
    if (!instance || !instance->themeRuntime || !instance->bench) return;
    auto* rt = instance->themeRuntime.get();
    if (!rt->hasThemableData()) return;
    const float w = (float)instance->viewport.width;
    const float h = (float)instance->viewport.height;
    const float scale = instance->bench->getScaleXX();
    if (!rt->hasResponsiveData()) {
        ThemeRuntime::ActiveConditions none;
        rt->setBenchActive(none);
        rt->applyAll(instance->bench, none);
        for (auto& pop : instance->popupPool) rt->applyAll(pop.get(), none);
        for (auto& pop : instance->layoutPopupPool) rt->applyAll(pop.get(), none);
        for (auto& root : instance->layoutRootPool) rt->applyAll(root.get(), none);
        for (auto& mb : instance->menuPool) rt->applyAll(mb.get(), none);
        return;
    }
    auto benchCond = rt->evaluateConditions(instance->bench, w, h, scale);
    rt->setBenchActive(benchCond);
    rt->applyAll(instance->bench, benchCond);
    for (auto& pop : instance->popupPool) {
        auto c = rt->evaluateConditions(pop.get(), w, h, scale);
        rt->applyAll(pop.get(), c);
    }
    for (auto& pop : instance->layoutPopupPool) {
        auto c = rt->evaluateConditions(pop.get(), w, h, scale);
        rt->applyAll(pop.get(), c);
    }
    for (auto& root : instance->layoutRootPool) {
        auto c = rt->evaluateConditions(root.get(), w, h, scale);
        rt->applyAll(root.get(), c);
    }
    for (auto& mb : instance->menuPool) {
        auto c = rt->evaluateConditions(mb.get(), w, h, scale);
        rt->applyAll(mb.get(), c);
    }
}

static void applyThemeControlInRoot(UIInstance instance, Control* ctl) {
    if (!instance || !instance->themeRuntime || !ctl || !instance->bench) return;
    auto* rt = instance->themeRuntime.get();
    if (!rt->hasThemableData()) return;
    Control* root = ctl;
    while (root->getParent()) root = root->getParent();
    ThemeRuntime::ActiveConditions cond;
    if (rt->hasResponsiveData()) {
        cond = rt->evaluateConditions(root, (float)instance->viewport.width,
            (float)instance->viewport.height, instance->bench->getScaleXX());
    }
    rt->applyControl(ctl, cond);
}

int UICornerstone_ApplyTheme(UIInstance instance, const char* themeJson) {
    if (!instance || !themeJson || instance->destroying) return 0;
    try {
        json j = json::parse(themeJson);
        if (!j.is_object()) return 0;
        // B2：有效数据为空时 no-op；必须在 setTheme 前判定，避免清空旧主题/显式状态。
        if (!ThemeRuntime::jsonHasThemableData(j)) return 1;
        if (!instance->themeRuntime) instance->themeRuntime = std::make_shared<ThemeRuntime>();
        instance->themeRuntime->setTheme(j);
        instance->themeRawJson = themeJson;
        applyThemeAllRoots(instance);
        return 1;
    } catch (...) { return 0; }
}

int UICornerstone_SetThemeVariant(UIInstance instance, const char* name) {
    if (!instance || !instance->themeRuntime) return 0;
    instance->themeRuntime->setVariant(instance->bench, name ? name : "");
    applyThemeAllRoots(instance);
    return 1;
}

int UICornerstone_GetThemeVariant(UIInstance instance, char* out, int cap, int* outLen) {
    if (!instance || !instance->themeRuntime) return 0;
    const std::string& v = instance->themeRuntime->getVariant();
    if (out && cap > 0) { int n = (int)v.size(); if (n >= cap) n = cap - 1; memcpy(out, v.c_str(), n); out[n] = 0; }
    if (outLen) *outLen = (int)v.size();
    return 1;
}

int UICornerstone_ClearThemeOverrides(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !instance->themeRuntime) return 0;
    if (!ctl) { applyThemeAllRoots(instance); return 1; }
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    instance->themeRuntime->clearOverrides(c);
    applyThemeAllRoots(instance);
    return 1;
}

int UICornerstone_RefreshResponsiveTheme(UIInstance instance, float viewportWidth, float viewportHeight) {
    if (!instance || !instance->themeRuntime) return 0;
    if (viewportWidth > 0) instance->viewport.width = viewportWidth;
    if (viewportHeight > 0) instance->viewport.height = viewportHeight;
    applyThemeAllRoots(instance);
    return 1;
}

int UICornerstone_GetActiveMedia(UIInstance instance, char* out, int cap, int* outLen) {
    if (!instance || !instance->themeRuntime) return 0;
    std::string v = instance->themeRuntime->getActiveMedia();
    if (out && cap > 0) { int n = (int)v.size(); if (n >= cap) n = cap - 1; memcpy(out, v.c_str(), n); out[n] = 0; }
    if (outLen) *outLen = (int)v.size();
    return 1;
}

// ============================================================
// 布局系统
// ============================================================
int UICornerstone_LoadLayout(UIInstance instance, const char* jsonContent) {
    if (!instance || !instance->initialized || instance->destroying || !jsonContent) return 0;

    // 顶层 resourceProviders 挂载：path 型条目注册进内存 provider（懒加载缓存）
    if (auto* mem = dynamic_cast<MemoryResourceProvider*>(instance->resourceProvider)) {
        try {
            auto j = json::parse(std::string(jsonContent));
            if (j.is_object() && j.contains(PropertyNames::kJsonResourceProviders) && j[PropertyNames::kJsonResourceProviders].is_array()) {
                for (auto& item : j[PropertyNames::kJsonResourceProviders]) {
                    if (!item.is_object()) continue;
                    std::string name = item.value(PropertyNames::kJsonRPMountName, "");
                    std::string path = item.value(PropertyNames::kJsonRPMountPath, "");
                    if (!name.empty() && !path.empty()) {
                        mem->mountPath(name, path, instance->resourceRoot);
                    }
                }
            }
        } catch (...) { /* 布局语法错误由 parseLayout 报告 */ }
    }

    if (!instance->themeRuntime) instance->themeRuntime = std::make_shared<ThemeRuntime>();
    LayoutParser parser(instance->dataContext);
    parser.setViewportTarget(instance);
    parser.setThemeRuntime(instance->themeRuntime.get());
    parser.setComponentPackageStore(instance->componentPackageStore.get());

    // 注册所有 actions 到 LayoutParser
    for (auto& [name, pair] : instance->actions) {
        UIActionCallback cb = pair.first;
        void* userData = pair.second;
        parser.registerHandler(name, [cb, userData](shared_ptr<Control> ctl) {
            cb(reinterpret_cast<UIControlHandle>(ctl.get()), userData);
        });
    }

    instance->beginNestedPartBuild();
    auto root = parser.parseLayout(std::string(jsonContent));
    if (!root) {
        instance->abortNestedPartBuild();
        return 0;                            // 解析失败保留旧布局（L6b）
    }

    // CR20261211001：先 popup→root 清旧布局，再挂新根
    instance->releaseLayout();
    instance->bench->addControl(root);

    auto keepLayoutRoot = [&](const shared_ptr<Control>& ctl) {
        if (!ctl) return;
        // 可能是 root 的 Popup 由 layoutPopupPool 持有，避免双池/主题双重遍历
        if (dynamic_pointer_cast<Popup>(ctl)) return;
        if (std::find(instance->layoutRootPool.begin(), instance->layoutRootPool.end(), ctl) ==
            instance->layoutRootPool.end())
            instance->layoutRootPool.push_back(ctl);
    };
    keepLayoutRoot(root);

    // 多平级根控件布局：parseLayout 只返回最后一个控件，其余未挂载
    // （无父）的控件若随 parser 析构销毁，FindControl 会返回悬垂句柄。
    // 将无父控件也挂到 bench 保持生命期与可见性（容器内子控件有父，跳过）。
    for (auto& id : parser.getAllControlIds()) {
        auto ctl = parser.findControlById(id);
        if (ctl && ctl != root && ctl->getParent() == nullptr) {
            instance->bench->addControl(ctl);
            keepLayoutRoot(ctl);
        }
    }

    for (auto& mb : parser.getMenuBars()) {
        instance->bench->addControl(mb);
        keepLayoutRoot(mb);
    }

    // CR20261211001：布局创建的 Popup 子类（含 ContextMenu）进入独立布局池，
    // 保留 close 后句柄；顶层 root/平级根/菜单栏进入 layoutRootPool 供 reload 清理。
    for (auto& pop : parser.getPopupLifetime()) {
        if (std::find(instance->layoutPopupPool.begin(), instance->layoutPopupPool.end(), pop) ==
            instance->layoutPopupPool.end())
            instance->layoutPopupPool.push_back(pop);
    }

    for (auto& id : parser.getAllControlIds()) {
        auto ctl = parser.findControlById(id);
        if (ctl) instance->controlsById[id] = reinterpret_cast<UIControlHandle>(ctl.get());
    }

    // 布局动画补 prepare：解析阶段无渲染设备，LuotiAni 挂树后设备就绪；
    // 此处统一补 prepare（语义同 CreateAnimation：创建不自动播放，SetBool "playing" 控制）
    std::function<void(Control*)> prepareLayoutAnis = [&](Control* node) {
        if (auto* ani = dynamic_cast<LuotiAni*>(node)) {
            if (!ani->isPrepared()) {
                try {
                    ani->prepare();
                } catch (...) {
                    UI_LOGE(instance, "layout animation prepare failed");
                }
            }
        }
        if (auto* impl = dynamic_cast<ControlImpl*>(node)) {
            for (auto& child : impl->getChildren()) {
                prepareLayoutAnis(child.get());
            }
        }
    };
    prepareLayoutAnis(instance->bench);

    instance->commitNestedPartBuild();
    instance->flushNestedPartReapply();

    // CR20261102001/002/003：旧主题→CSS-like→显式覆盖已由 parser 完成；此处仅在有效主题时应用一次。
    if (instance->themeRuntime && instance->themeRuntime->hasThemableData()) {
        applyThemeAllRoots(instance);
    }

    UI_LOGI(instance, "LoadLayout OK (%zu control ids, %zu menu bars, %zu dialogs)",
        parser.getAllControlIds().size(),
        parser.getMenuBars().size(), parser.getDialogs().size());
    return 1;
}

int UICornerstone_LoadLayoutFromFile(UIInstance instance, const char* filePath) {
    if (!instance || !filePath) return 0;
    if (!instance->resourceProvider) {
        printf("UICornerstone: LoadLayoutFromFile requires ResourceProvider\n");
        return 0;
    }
    auto data = instance->resourceProvider->readFile(filePath);
    if (!data || data->empty()) return 0;
    data->push_back('\0');
    return UICornerstone_LoadLayout(instance, data->data());
}

UIControlHandle UICornerstone_FindControl(UIInstance instance, const char* id) {
    if (!instance || !id) return nullptr;
    auto it = instance->controlsById.find(id);
    return (it != instance->controlsById.end()) ? it->second : nullptr;
}

// 给控件设置 id（注册到实例 controlsById，供 FindControl 查询）。
// 工厂创建（CreateButton 等）默认不注册——编程式创建后需按 id 定位时调用。
// id 空 → 移除注册（返回 1）。返回 1 成功 / 0 无效参数。
static bool controlStillInParentChildren(Control* c) {
    if (!c) return false;
    Control* p = c->getParent();
    if (!p) return true;
    auto* impl = dynamic_cast<ControlImpl*>(p);
    if (!impl) return true;
    for (const auto& child : impl->getChildren())
        if (child.get() == c) return true;
    return false;
}

int UICornerstone_SetControlId(UIInstance instance, UIControlHandle ctl, const char* id) {
    if (!instance || !ctl) return 0;
    auto* ctlV = static_cast<Control*>(ctl);
    auto* impl = dynamic_cast<ControlImpl*>(ctlV);
    std::string oldId;
    bool wasRegistered = false;
    for (const auto& pair : instance->controlsById)
        if (pair.second == ctl) { oldId = pair.first; wasRegistered = true; break; }
    if (oldId.empty() && impl) oldId = impl->getLastRegisteredId();
    const std::string newId = (id && id[0]) ? std::string(id) : std::string();
    if (!newId.empty()) {
        auto it = instance->controlsById.find(newId);
        if (it != instance->controlsById.end() && it->second != ctl &&
            controlStillInParentChildren(static_cast<Control*>(it->second))) {
            Platform::Log("UICornerstone_SetControlId: id conflict '%s'; keep old id '%s'",
                          newId.c_str(), oldId.c_str());
            return 0;
        }
        if (!oldId.empty() && oldId != newId) instance->controlsById.erase(oldId);
        instance->controlsById[newId] = ctl;
        if (impl) {
            impl->setJsonId(newId);
            impl->setLastRegisteredId(newId);
        }
    } else {
        for (auto it = instance->controlsById.begin(); it != instance->controlsById.end();) {
            it = (it->second == ctl) ? instance->controlsById.erase(it) : std::next(it);
        }
        if (impl) {
            impl->setJsonId(std::string());
            if (!oldId.empty()) impl->setLastRegisteredId(oldId);
        }
    }
    if (oldId != newId || !wasRegistered)
        instance->onControlIdChanged(ctlV, oldId, newId);
    return 1;
}

void UICornerstone_RegisterAction(UIInstance instance, const char* name, UIActionCallback cb, void* userData) {
    if (instance && name) instance->actions[name] = {cb, userData};
}

// ============================================================
// 控件工厂
// ============================================================
UIControlHandle UICornerstone_CreateButton(UIInstance instance, const char* text,
    float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<Button>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    if (text) ctl->setCaption(text);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreateLabel(UIInstance instance, const char* text, float fontSize,
    float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<Label>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    if (text) ctl->setCaption(text);
    ctl->setFont(FontName::HarmonyOS_Sans_SC_Regular);
    if (fontSize > 0) ctl->setFontSize((int)fontSize);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreateCheckBox(UIInstance instance, const char* text,
    float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<CheckBox>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    ctl->createCaption();
    if (text) ctl->setStringProperty(PropertyNames::kCaption, text);   // #15：经宿主字段（recreate 不丢）
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreateEditBox(UIInstance instance,
    float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<EditBox>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreateProgressBar(UIInstance instance,
    float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<ProgressBar>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreateSlider(UIInstance instance,
    float x, float y, float w, float h, float min, float max, float value,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<Slider>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    ctl->setRange(min, max);
    ctl->setValue(value);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreatePanel(UIInstance instance,
    float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<Panel>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreateTextArea(UIInstance instance,
    float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<TextArea>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

// ── CodeEditor C API（CR20261224001） ──
UIControlHandle UICornerstone_CreateCodeEditor(UIInstance instance,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<CodeEditor>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

static CodeEditor* codeEditorOfNoAssert(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = static_cast<Control*>(handle);
    if (!instance->ownsControl(ctl)) return nullptr;
    return dynamic_cast<CodeEditor*>(ctl);
}

int UICornerstone_CodeEditorLoadStyleDefs(UIInstance instance, UIControlHandle ctl, const char* json) {
    CodeEditor* editor = codeEditorOfNoAssert(instance, ctl);
    if (!editor || !json) return 0;
    return editor->loadStyleDefs(std::string(json));
}

int UICornerstone_CodeEditorSetStyleSpans(UIInstance instance, UIControlHandle ctl,
    const UICodeEditorStyleSpan* spans, int count) {
    if (!instance || !ctl || count < 0) return 0;
    if (count > 0 && !spans) return 0;
    CodeEditor* editor = codeEditorOfNoAssert(instance, ctl);
    if (!editor) return 0;
    if (count == 0) return editor->setStyleSpans(nullptr, 0);
    std::vector<CodeEditorStyleInput> input;
    input.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        CodeEditorStyleInput item;
        item.start = spans[i].start;
        item.end = spans[i].end;
        item.styleName = spans[i].styleName;
        item.foreground = SColor(static_cast<int>(spans[i].foreground.r),
                                 static_cast<int>(spans[i].foreground.g),
                                 static_cast<int>(spans[i].foreground.b),
                                 static_cast<int>(spans[i].foreground.a));
        input.push_back(item);
    }
    return editor->setStyleSpans(input.data(), count);
}

UIControlHandle UICornerstone_CreateWinFrame(UIInstance instance,
    const char* title, float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<WinFrame>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    if (title) ctl->setTitle(title);
    ctl->setTitleTextColor(SColor(0, 0, 0, 255));
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->show();
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreateMenuBar(UIInstance instance, float x, float y, float w, float h,
    float xScale, float yScale) {
    if (!instance || !instance->initialized) return nullptr;
    auto bar = make_shared<MenuBar>(instance->bench, xScale, yScale);
    bar->setRect(SRect(x, y, w, h));
    instance->bench->addControl(bar);
    bar->create();
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(bar.get()));
}

UIControlHandle UICornerstone_CreateMenuPanel(UIInstance instance,
    float xScale, float yScale) {
    if (!instance || !instance->initialized) return nullptr;
    auto panel = make_shared<MenuPanel>(nullptr, xScale, yScale);
    panel->create();
    auto* p = reinterpret_cast<UIControlHandle>(static_cast<Control*>(panel.get()));
    menuPoolKeep(instance, panel);
    return p;
}

UIControlHandle UICornerstone_CreateMenuItem(UIInstance instance, const char* caption, int type,
    float xScale, float yScale) {
    if (!instance || !instance->initialized) return nullptr;
    if (type < 0 || type > 2) return nullptr;
    auto item = make_shared<MenuItem>(nullptr, static_cast<MenuItemType>(type), xScale, yScale);
    if (caption) item->setCaption(caption);
    item->create();
    auto* p = reinterpret_cast<UIControlHandle>(static_cast<Control*>(item.get()));
    menuPoolKeep(instance, item);
    return p;
}

void UICornerstone_MenuBarAddMenu(UIInstance instance, UIControlHandle bar, const char* caption, UIControlHandle panel) {
    if (!instance || !bar || !panel) return;
    Control* barV = validateControl(instance, bar);
    Control* panelV = validateControl(instance, panel);
    if (!barV || !panelV) return;
    auto sp = menuPoolTake(instance, panel);
    if (!sp) return;
    auto* mb = dynamic_cast<MenuBar*>(barV);
    if (mb) mb->addMenu(caption ? caption : "", std::dynamic_pointer_cast<MenuPanel>(sp));
}

// P0-69①：菜单移除（P0-69 复核 Q-1：仅 RemoveMenu，无需 ClearMenus）。
// 摘除后面板放回 menuPool 保活：句柄持续有效、可经 MenuBarAddMenu 原句柄再挂载。
int UICornerstone_MenuBarRemoveMenu(UIInstance instance, UIControlHandle bar, const char* caption) {
    if (!instance || !bar || !caption) return 0;
    Control* barV = validateControl(instance, bar);
    auto* mb = barV ? dynamic_cast<MenuBar*>(barV) : nullptr;
    if (!mb) return 0;
    auto panel = mb->detachMenu(caption);
    if (!panel) return 0;
    menuPoolKeep(instance, panel);
    return 1;
}

void UICornerstone_MenuPanelAddItem(UIInstance instance, UIControlHandle panel, UIControlHandle item) {
    if (!instance || !panel || !item) return;
    Control* panelV = validateControl(instance, panel);
    Control* itemV = validateControl(instance, item);
    if (!panelV || !itemV) return;
    auto sp = menuPoolTake(instance, item);
    if (!sp) return;
    auto* pnl = dynamic_cast<MenuPanel*>(panelV);
    if (pnl) pnl->addItem(std::dynamic_pointer_cast<MenuItem>(sp));
}

int UICornerstone_MenuPanelRemoveItem(UIInstance instance, UIControlHandle panel, UIControlHandle item) {
    if (!instance || !panel || !item) return 0;
    Control* panelV = validateControl(instance, panel);
    Control* itemV = validateControl(instance, item);
    if (!panelV || !itemV) return 0;
    auto* pnl = dynamic_cast<MenuPanel*>(panelV);
    auto* mi = dynamic_cast<MenuItem*>(itemV);
    if (!pnl || !mi) return 0;
    std::shared_ptr<MenuItem> target;
    for (auto& it : pnl->getItems()) {
        if (it.get() == mi) { target = it; break; }
    }
    if (!target) return 0;
    // P0-98②：注销该 item 名下 id（若有注册）
    for (auto iter = instance->controlsById.begin(); iter != instance->controlsById.end();) {
        iter = (iter->second == item) ? instance->controlsById.erase(iter) : std::next(iter);
    }
    pnl->removeItem(target);   // 子菜单链 hide + 断父 + 摘除 + 重算；此后句柄失效
    return 1;
}

void UICornerstone_MenuPanelAddSeparator(UIInstance instance, UIControlHandle panel) {
    if (!instance || !panel) return;
    Control* panelV = validateControl(instance, panel);
    if (!panelV) return;
    auto* pnl = dynamic_cast<MenuPanel*>(panelV);
    if (pnl) pnl->addSeparator();
}

static MenuItem* menuItemOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = static_cast<Control*>(handle);
    if (!instance->ownsControl(ctl)) return nullptr;   // 无断言：供属性/测试路径安全返回 0
    return dynamic_cast<MenuItem*>(ctl);
}

void UICornerstone_MenuItemSetSubMenu(UIInstance instance, UIControlHandle item, UIControlHandle panel) {
    if (!instance || !item || !panel) return;
    Control* itemV = validateControl(instance, item);
    Control* panelV = validateControl(instance, panel);
    if (!itemV || !panelV) return;
    auto sp = menuPoolTake(instance, panel);
    if (!sp) return;
    auto* it = dynamic_cast<MenuItem*>(itemV);
    if (it) it->setSubMenu(std::dynamic_pointer_cast<MenuPanel>(sp));
}

int UICornerstone_MenuItemSetLeadingControl(UIInstance instance, UIControlHandle item,
    UIControlHandle leadingControl)
{
    auto* it = menuItemOf(instance, item);
    if (!it) return 0;
    Control* leading = nullptr;
    if (leadingControl) {
        leading = static_cast<Control*>(leadingControl);
        if (!instance->ownsControl(leading)) return 0;
    }
    return it->trySetBorrowedLeadingControl(leading, instance) ? 1 : 0;
}

int UICornerstone_MenuItemSetLeadingGap(UIInstance instance, UIControlHandle item, float gap) {
    auto* it = menuItemOf(instance, item);
    if (!it) return 0;
    return it->trySetLeadingGap(gap) ? 1 : 0;
}

UIControlHandle UICornerstone_CreateActor(UIInstance instance,
    const char* image, float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    // Actor 构造家族无 SRect 参数（Actor.h 仅 parent/xScale/yScale/filePath/resourceId），
    // 用构造 + setRect（构造时已 setParent(bench)，Actor.cpp:10）
    auto actor = std::make_shared<Actor>(instance->bench, xScale, yScale);
    actor->setRect(SRect(x, y, w, h));                 // 显式 rect 优先（见 Image_Design §6.1）
    if (image) actor->loadFromFile(fs::path(image));   // 两阶段：挂树后 create() 加载
    instance->bench->addControl(actor);                // shared_ptr 生命周期安全
    actor->create();
    actor->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(actor.get()));
}

static Actor* actorOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = validateControl(instance, handle);
    if (!ctl) return nullptr;
    return dynamic_cast<Actor*>(ctl);
}

UIControlHandle UICornerstone_CreateImage(UIInstance instance,
    const char* image, float x, float y, float w, float h, float xScale, float yScale)
{
    return UICornerstone_CreateActor(instance, image, x, y, w, h, xScale, yScale);
}

// Actor 源矩形（纹理子区域；对 STRETCH 与 TILE 生效）。
// 清除语义：x < 0 或 w ≤ 0 或 h ≤ 0 → 恢复整图。返回 1 成功 / 0 无效句柄。
int UICornerstone_ActorSetSourceRect(UIInstance instance, UIControlHandle ctl,
    float x, float y, float w, float h)
{
    auto* actor = actorOf(instance, ctl);
    if (!actor) return 0;
    if (x < 0.0f || w <= 0.0f || h <= 0.0f) {
        actor->clearSourceRect();
        return 1;
    }
    actor->setSourceRect(SRect(x, y, w, h));
    return 1;
}

UIControlHandle UICornerstone_CreateAnimation(UIInstance instance,
    const char* jsoncPath, float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ani = std::make_shared<LuotiAni>(instance->bench, xScale, yScale);   // 构造不加载（同 Button.cpp:345 用法）
    ani->setRect(SRect(x, y, w, h));                          // w/h 传 0 → prepare 回退到画布尺寸
    instance->bench->addControl(ani);                         // setContext 传播
    if (jsoncPath && jsoncPath[0]) {                          // 空串=占位创建（P0-25）：不 load/prepare，path 行运行时设置加载
        try {                                                 // §6.4-1：异常边界，失败回滚 + 返回 nullptr
            // 原值直传（P0-102 UTF-8）：basePath 解析与 provider: 分流统一在 loadFromFile（P0-21 原值读回）
            ani->loadFromFile(fs::u8path(jsoncPath));
            ani->prepare();
            // 设计语义（test_animation A2）：创建后不自动播放，由调用方 SetBool "playing" 启动
        } catch (...) {
            printf("UICornerstone_CreateAnimation: load/prepare failed for '%s'\n", jsoncPath);
            instance->bench->removeControl(ani);
            return nullptr;
        }
    }
    ani->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ani.get()));
}

// ── Shape 形状控件（design/Shape_Design.md §4.7）──
UIControlHandle UICornerstone_CreateShape(UIInstance instance,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto shape = std::make_shared<Shape>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(shape);
    shape->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(shape.get()));
}

int UICornerstone_ShapeSetPoints(UIInstance instance, UIControlHandle sh,
    int count, const float* xs, const float* ys)
{
    if (!instance || !sh || count < 0 || (count > 0 && (!xs || !ys))) return 0;
    Control* ctlV = validateControl(instance, sh);
    if (!ctlV) return 0;
    auto* shape = dynamic_cast<Shape*>(ctlV);
    if (!shape) return 0;
    std::vector<Shape::SPointF> pts;
    pts.reserve(count);
    for (int i = 0; i < count; ++i) pts.push_back({xs[i], ys[i]});
    shape->setPoints(pts);
    return 1;
}

// ── Shape 多图元（组合图形） ──
static Shape* shapeOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = validateControl(instance, handle);
    if (!ctl) return nullptr;
    return dynamic_cast<Shape*>(ctl);
}

int UICornerstone_ShapeAddPrimitive(UIInstance instance, UIControlHandle sh,
    const char* type, float x, float y, float w, float h)
{
    auto* shape = shapeOf(instance, sh);
    if (!shape || !type) return -1;
    ShapeType t;
    if (!shapeTypeFromString(type, t)) return -1;
    return shape->addPrimitive(t, SRect(x, y, w, h));
}

int UICornerstone_ShapeSetPrimitiveColor(UIInstance instance, UIControlHandle sh,
    int index, const char* prop, UIColor value)
{
    auto* shape = shapeOf(instance, sh);
    if (!shape || !prop) return 0;
    const SColor c(value.r, value.g, value.b, value.a);
    if (strcmp(prop, PropertyNames::kFill) == 0)         { shape->setPrimitiveFill(index, c);    return 1; }
    if (strcmp(prop, PropertyNames::kStroke) == 0)       { shape->setPrimitiveStroke(index, c);  return 1; }
    return 0;
}

int UICornerstone_ShapeSetPrimitiveFloat(UIInstance instance, UIControlHandle sh,
    int index, const char* prop, float value)
{
    auto* shape = shapeOf(instance, sh);
    if (!shape || !prop) return 0;
    if (strcmp(prop, PropertyNames::kLineWidthProp) == 0) { shape->setPrimitiveLineWidth(index, value); return 1; }
    if (strcmp(prop, PropertyNames::kRadius) == 0)        { shape->setPrimitiveRadius(index, value);    return 1; }
    if (strcmp(prop, PropertyNames::kRingWidth) == 0)     { shape->setPrimitiveRingWidth(index, value); return 1; }
    return 0;
}

int UICornerstone_ShapeSetPrimitivePoints(UIInstance instance, UIControlHandle sh,
    int index, int count, const float* xs, const float* ys)
{
    auto* shape = shapeOf(instance, sh);
    if (!shape || count < 0 || (count > 0 && (!xs || !ys))) return 0;
    std::vector<Shape::SPointF> pts;
    pts.reserve(count);
    for (int i = 0; i < count; ++i) pts.push_back({xs[i], ys[i]});
    shape->setPrimitivePoints(index, pts);
    return 1;
}

int UICornerstone_ShapeClearPrimitives(UIInstance instance, UIControlHandle sh)
{
    auto* shape = shapeOf(instance, sh);
    if (!shape) return 0;
    shape->clearPrimitives();
    return 1;
}

int UICornerstone_ShapeMapToDrawPoint(UIInstance instance, UIControlHandle sh,
    float lx, float ly, float* outX, float* outY)
{
    if (!instance || !sh || !outX || !outY) return 0;
    Control* ctlV = validateControl(instance, sh);
    if (!ctlV) return 0;
    auto* shape = dynamic_cast<Shape*>(ctlV);
    if (!shape) return 0;
    const SPoint g = shape->mapToDrawPoint(lx, ly);
    *outX = g.x;
    *outY = g.y;
    return 1;
}

// ── ListView 列表控件（design/ListView_Design.md §7）──
static ListView* listViewOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = validateControl(instance, handle);
    if (!ctl) return nullptr;
    return dynamic_cast<ListView*>(ctl);
}


static StatusBar* statusBarOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = validateControl(instance, handle);
    if (!ctl) return nullptr;
    return dynamic_cast<StatusBar*>(ctl);
}
// CR20261126002/B2：无断言入口（错误实例/失效句柄返回 null，不触发 Debug 断言）
static StatusBar* statusBarOfNoAssert(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = static_cast<Control*>(handle);
    if (!instance->ownsControl(ctl)) return nullptr;
    return dynamic_cast<StatusBar*>(ctl);
}

UIControlHandle UICornerstone_CreateStatusBar(UIInstance instance,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto bar = std::make_shared<StatusBar>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(bar);
    bar->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(bar.get()));
}

int UICornerstone_StatusBarAddItem(UIInstance instance, UIControlHandle bar,
    const char* id, const char* text, int rightAlign)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id || !text) return 0;
    v->addStatusItem(id, text, rightAlign != 0);
    return 1;
}

int UICornerstone_StatusBarSetItemText(UIInstance instance, UIControlHandle bar,
    const char* id, const char* text)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id || !text) return 0;
    v->updateStatusItemText(id, text);
    return 1;
}

int UICornerstone_StatusBarSetItemTextColor(UIInstance instance, UIControlHandle bar,
    const char* id, UIColor color, const char* state)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id) return 0;
    ControlState st = ControlState::Normal;
    if (state && state[0]) {
        if (strcmp(state, PropertyNames::kStateKeyHover) == 0)         st = ControlState::Hover;
        else if (strcmp(state, PropertyNames::kStateKeyPressed) == 0)  st = ControlState::Pressed;
        else if (strcmp(state, PropertyNames::kStateKeyDisabled) == 0) st = ControlState::Disabled;
        else if (strcmp(state, PropertyNames::kStateKeyNormal) != 0)   return 0;
    }
    v->setStatusItemTextColor(id, SColor(color.r, color.g, color.b, color.a), st);
    return 1;
}

int UICornerstone_StatusBarSetItemBackgroundColor(UIInstance instance, UIControlHandle bar,
    const char* id, UIColor color)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id) return 0;
    v->setStatusItemBackgroundColor(id, SColor(color.r, color.g, color.b, color.a));
    return 1;
}

int UICornerstone_StatusBarSetItemFontSize(UIInstance instance, UIControlHandle bar,
    const char* id, float size)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id || size < 0.0f) return 0;
    v->setStatusItemFontSize(id, size);
    return 1;
}

int UICornerstone_StatusBarSetItemTextShadow(UIInstance instance, UIControlHandle bar,
    const char* id, UIColor color, float offsetX, float offsetY)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id) return 0;
    v->setStatusItemTextShadow(id, SColor(color.r, color.g, color.b, color.a), offsetX, offsetY);
    return 1;
}
int UICornerstone_StatusBarSetItemFontName(UIInstance instance, UIControlHandle bar,
    const char* id, const char* name)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id || !name) return 0;
    v->setStatusItemFontName(id, FontNameFromString(name));
    return 1;
}
int UICornerstone_StatusBarSetItemHoverBackgroundColor(UIInstance instance, UIControlHandle bar,
    const char* id, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id) return 0;
    v->setStatusItemHoverBackgroundColor(id, SColor(r, g, b, a));
    return 1;
}

int UICornerstone_StatusBarRemoveItem(UIInstance instance, UIControlHandle bar, const char* id) {
    auto* v = statusBarOf(instance, bar);
    if (!v || !id) return 0;
    v->removeStatusItem(id);
    return 1;
}

int UICornerstone_StatusBarSetItemMenu(UIInstance instance, UIControlHandle bar,
    const char* id, UIControlHandle menuPanel)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id) return 0;
    Control* mp = menuPanel ? validateControl(instance, menuPanel) : nullptr;
    if (menuPanel && !mp) return 0;
    v->setStatusItemMenu(id, mp ? std::dynamic_pointer_cast<MenuPanel>(
        mp->getThis()) : nullptr);
    return 1;
}

int UICornerstone_StatusBarSetItemIcon(UIInstance instance, UIControlHandle bar,
    const char* id, UIControlHandle iconControl)
{
    auto* v = statusBarOf(instance, bar);
    if (!v || !id) return 0;
    Control* icon = iconControl ? validateControl(instance, iconControl) : nullptr;
    if (iconControl && !icon) return 0;
    v->setStatusItemLeadingControl(id, icon ? icon->getThis() : nullptr);
    return 1;
}

int UICornerstone_StatusBarSetItemLeadingInteractive(UIInstance instance,
    UIControlHandle bar, const char* id, int interactive)
{
    auto* v = statusBarOfNoAssert(instance, bar);
    if (!v || !id || !*id) return 0;
    auto* item = v->getStatusItem(id);                 // 首匹配（与 StatusBarSetItemLeadingControl 一致）
    if (!item || !item->leadingControl) return 0;      // 仅对已挂载槽生效
    v->setStatusItemLeadingInteractive(id, interactive != 0);
    return 1;
}

// ── ContextMenu C API ──
static ContextMenu* contextMenuOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = validateControl(instance, handle);
    if (!ctl) return nullptr;
    return dynamic_cast<ContextMenu*>(ctl);
}

UIControlHandle UICornerstone_CreateContextMenu(UIInstance instance,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto menu = std::make_shared<ContextMenu>(nullptr, xScale, yScale);
    menu->setRect(SRect(x, y, w, h));
    instance->bench->addControl(menu);   // 挂树，确保上下文/渲染设备就绪
    instance->popupPool.push_back(menu); // 保活（同 Dialog/Popup）：close 摘树后句柄仍有效，可重复 Show/Close
    menu->setVisible(false);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(menu.get()));
}

int UICornerstone_ContextMenuAddItem(UIInstance instance, UIControlHandle menu,
    const char* caption, const char* shortcut)
{
    auto* v = contextMenuOf(instance, menu);
    if (!v || !caption) return 0;
    auto item = std::make_shared<MenuItem>(v->getMenuPanel().get(), MenuItemType::Normal, 1.f, 1.f);
    item->setCaption(caption);
    if (shortcut) item->setShortcut(shortcut);
    v->addItem(item);
    return 1;
}

UIControlHandle UICornerstone_ContextMenuAddItemEx(UIInstance instance, UIControlHandle menu,
    const char* caption, const char* shortcut)
{
    auto* v = contextMenuOf(instance, menu);
    if (!v || !caption) return nullptr;
    auto item = std::make_shared<MenuItem>(v->getMenuPanel().get(), MenuItemType::Normal, 1.f, 1.f);
    item->setCaption(caption);
    if (shortcut) item->setShortcut(shortcut);
    v->addItem(item);
    // 条目由菜单面板持有（shared_ptr）→ 句柄在面板存活期内有效
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(item.get()));
}

int UICornerstone_ContextMenuAddSeparator(UIInstance instance, UIControlHandle menu) {
    auto* v = contextMenuOf(instance, menu);
    if (!v) return 0;
    v->addSeparator();
    return 1;
}

int UICornerstone_ContextMenuShow(UIInstance instance, UIControlHandle menu, float x, float y) {
    auto* v = contextMenuOf(instance, menu);
    if (!v) return 0;
    v->show(x, y);
    return 1;
}

int UICornerstone_ContextMenuClose(UIInstance instance, UIControlHandle menu) {
    auto* v = contextMenuOf(instance, menu);
    if (!v) return 0;
    v->close();
    return 1;
}

int UICornerstone_ContextMenuSyncSize(UIInstance instance, UIControlHandle menu) {
    auto* v = contextMenuOf(instance, menu);
    if (!v) return 0;
    return v->syncSize() ? 1 : 0;
}

int UICornerstone_ContextMenuGetMenuPanelRect(UIInstance instance, UIControlHandle menu,
                                              float* x, float* y, float* w, float* h) {
    auto* v = contextMenuOf(instance, menu);
    if (!v) return 0;
    SRect r = v->getMenuPanelRect();
    if (x) *x = r.left;
    if (y) *y = r.top;
    if (w) *w = r.width;
    if (h) *h = r.height;
    return 1;
}

// ── TabControl C API ──
static TabControl* tabControlOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = validateControl(instance, handle);
    if (!ctl) return nullptr;
    return dynamic_cast<TabControl*>(ctl);
}
// CR20261126002/B2：无断言入口
static TabControl* tabControlOfNoAssert(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = static_cast<Control*>(handle);
    if (!instance->ownsControl(ctl)) return nullptr;
    return dynamic_cast<TabControl*>(ctl);
}

UIControlHandle UICornerstone_CreateTabControl(UIInstance instance,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto tc = std::make_shared<TabControl>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(tc);
    tc->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(tc.get()));
}

int UICornerstone_TabAddPage(UIInstance instance, UIControlHandle tab, const char* title) {
    auto* v = tabControlOf(instance, tab);
    if (!v || !title) return -1;
    return v->addTab(title, nullptr);
}

int UICornerstone_TabSetTitle(UIInstance instance, UIControlHandle tab,
    int index, const char* title)
{
    auto* v = tabControlOf(instance, tab);
    if (!v || !title) return 0;
    v->setTabText(index, title);
    return 1;
}

int UICornerstone_TabSetPage(UIInstance instance, UIControlHandle tab,
    int index, UIControlHandle page)
{
    auto* v = tabControlOf(instance, tab);
    if (!v || index < 0) return 0;
    Control* pg = page ? validateControl(instance, page) : nullptr;
    if (page && !pg) return 0;
    // P0-91④：上界检查前置——越界时不得消费保活池（原实现先 take 后 no-op → 页悬垂）
    if (index >= v->getTabCount()) return 0;

    // P0-69②/Q-2：替换旧页全摘除 + 保活（防 bench 残留鬼影与句柄销毁）
    shared_ptr<Control> oldPage = v->getTabs()[index].page;
    shared_ptr<Control> newPage;
    if (pg) {
        // P0-91④：先取强引用，再移出保活池（原序 take 丢弃返回值 → 页析构 → shared_from_this UAF）
        try {
            auto* impl = dynamic_cast<ControlImpl*>(pg);
            if (impl) newPage = impl->shared_from_this();
        } catch (...) { /* 非托管对象，忽略 */ }
        if (!newPage) return 0;
        detachPoolTake(instance, page);   // 池内页移出（P0-50 同款）
        // 挂载前摘除旧父残留（CreatePanel 先挂 bench → 双挂载根因）
        Control* oldParent = pg->getParent();
        if (oldParent != nullptr && oldParent != static_cast<Control*>(v)) {
            oldParent->removeControl(newPage);
        } else if (oldParent == nullptr) {
            instance->bench->removeControl(newPage);
        }
    }
    v->setTabPage(index, newPage);
    if (oldPage && oldPage != newPage) {
        v->removeControl(oldPage);                 // setTabPage 已做；幂等防御
        instance->bench->removeControl(oldPage);   // 清 CreatePanel 双挂载残留
        oldPage->setParent(nullptr);
        oldPage->setVisible(false);
        detachPoolKeep(instance, oldPage);
    }
    return 1;
}

// P0-91：页序调整（完整 TabPage 迁移；currentIndex 重映射）；返回 1=移动 0=越界/同位
int UICornerstone_TabMovePage(UIInstance instance, UIControlHandle tab, int from, int to) {
    auto* v = tabControlOf(instance, tab);
    if (!v) return 0;
    return v->moveTab(from, to) ? 1 : 0;
}

// P0-91：页签项矩形（局部逻辑坐标；越界返回 0）——拖动排序落点/精确点击判定
int UICornerstone_TabGetItemRect(UIInstance instance, UIControlHandle tab, int index,
    float* x, float* y, float* w, float* h)
{
    auto* v = tabControlOf(instance, tab);
    if (!v || index < 0 || index >= v->getTabCount()) return 0;
    const SRect& r = v->getTabs()[index].tabRect;
    if (x) *x = r.left;
    if (y) *y = r.top;
    if (w) *w = r.width;
    if (h) *h = r.height;
    return 1;
}

// P0-69②：页移除（全摘除 + detachedControls 保活；句柄有效、可经 TabSetPage 再挂载）
int UICornerstone_TabRemovePage(UIInstance instance, UIControlHandle tab, int index) {
    auto* v = tabControlOf(instance, tab);
    if (!v || index < 0 || index >= v->getTabCount()) return 0;
    auto page = v->getTabs()[index].page;
    v->removeTab(index);
    if (page) {
        v->removeControl(page);                    // removeTab 已做；幂等防御
        instance->bench->removeControl(page);      // 清 CreatePanel 双挂载残留（防鬼影）
        page->setParent(nullptr);
        page->setVisible(false);
        detachPoolKeep(instance, page);
    }
    return 1;
}

int UICornerstone_TabSetTabLeadingControl(UIInstance instance, UIControlHandle tab,
    int index, UIControlHandle handle)
{
    auto* v = tabControlOf(instance, tab);
    if (!v || index < 0) return 0;
    Control* ctl = handle ? validateControl(instance, handle) : nullptr;
    if (handle && !ctl) return 0;
    v->setTabLeadingControl(index, ctl ? ctl->getThis() : nullptr);
    return 1;
}

int UICornerstone_TabSetTabLeadingInteractive(UIInstance instance, UIControlHandle tab,
    int index, int interactive)
{
    auto* v = tabControlOfNoAssert(instance, tab);
    if (!v) return 0;
    const auto& tabs = v->getTabs();   // TabControl 无 getTabLeadingControl；经 getTabs 读取 TabPage
    if (index < 0 || index >= (int)tabs.size() || !tabs[index].leadingControl) return 0;
    v->setTabLeadingInteractive(index, interactive != 0);
    return 1;
}

// CR20261223001：页签尾部槽（无断言校验；失败不改状态）
int UICornerstone_TabSetTabTrailingControl(UIInstance instance, UIControlHandle tab,
    int index, UIControlHandle handle)
{
    auto* v = tabControlOfNoAssert(instance, tab);
    if (!v || index < 0 || index >= v->getTabCount()) return 0;
    Control* ctl = nullptr;
    if (handle) {
        Control* raw = static_cast<Control*>(handle);
        if (!instance->ownsControl(raw)) return 0;
        ctl = raw;
    }
    v->setTabTrailingControl(index, ctl ? ctl->getThis() : nullptr);
    return 1;
}

int UICornerstone_TabSetTabTrailingInteractive(UIInstance instance, UIControlHandle tab,
    int index, int interactive)
{
    auto* v = tabControlOfNoAssert(instance, tab);
    if (!v) return 0;
    const auto& tabs = v->getTabs();
    if (index < 0 || index >= (int)tabs.size() || !tabs[index].trailingControl) return 0;
    v->setTabTrailingInteractive(index, interactive != 0);
    return 1;
}

UIControlHandle UICornerstone_CreateListView(UIInstance instance,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto lv = std::make_shared<ListView>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(lv);
    lv->create();
    lv->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(lv.get()));
}

int UICornerstone_ListViewAddRow(UIInstance instance, UIControlHandle lv,
    const char* id, int count, const char* const* cells)
{
    auto* v = listViewOf(instance, lv);
    if (!v || !id || count < 0 || (count > 0 && !cells)) return 0;
    std::vector<std::string> row;
    for (int i = 0; i < count; ++i) row.push_back(cells[i] ? cells[i] : "");
    return v->addRow(id ? id : "", row) >= 0 ? 1 : 0;
}

int UICornerstone_ListViewInsertRow(UIInstance instance, UIControlHandle lv,
    int index, const char* id, int count, const char* const* cells)
{
    auto* v = listViewOf(instance, lv);
    if (!v || !id || count < 0 || (count > 0 && !cells)) return 0;
    std::vector<std::string> row;
    for (int i = 0; i < count; ++i) row.push_back(cells[i] ? cells[i] : "");
    return v->insertRow(index, id ? id : "", row) >= 0 ? 1 : 0;
}

int UICornerstone_ListViewRemoveRow(UIInstance instance, UIControlHandle lv, int index) {
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    v->removeRow(index);
    return 1;
}

// P0-94（Phase 2，公开）：行换序（from→to 最终索引；行控件/样式随行迁移）
int UICornerstone_ListViewMoveRow(UIInstance instance, UIControlHandle lv, int from, int to)
{
    if (!instance || !lv) return 0;
    Control* c = validateControl(instance, lv);
    auto* listView = c ? dynamic_cast<ListView*>(c) : nullptr;
    if (!listView) return 0;
    return listView->moveRow(from, to) ? 1 : 0;
}

int UICornerstone_ListViewSetCellText(UIInstance instance, UIControlHandle lv,
    int row, int col, const char* text)
{
    auto* v = listViewOf(instance, lv);
    if (!v || !text) return 0;
    v->setCell(row, col, text);
    return 1;
}

int UICornerstone_ListViewGetCellText(UIInstance instance, UIControlHandle lv,
    int row, int col, char* outBuf, int maxLen)
{
    auto* v = listViewOf(instance, lv);
    if (!v || !outBuf || maxLen <= 0) return 0;
    const std::string t = v->getCell(row, col);
    snprintf(outBuf, static_cast<size_t>(maxLen), "%s", t.c_str());
    return 1;
}

int UICornerstone_ListViewSetRowCells(UIInstance instance, UIControlHandle lv,
    int index, int count, const char* const* cells)
{
    auto* v = listViewOf(instance, lv);
    if (!v || count < 0 || (count > 0 && !cells)) return 0;
    std::vector<std::string> row;
    for (int i = 0; i < count; ++i) row.push_back(cells[i] ? cells[i] : "");
    v->setRowCells(index, row);
    return 1;
}

int UICornerstone_ListViewSetColumnValues(UIInstance instance, UIControlHandle lv,
    int colIndex, int count, const char* const* values)
{
    auto* v = listViewOf(instance, lv);
    if (!v || colIndex < 0 || count < 0 || (count > 0 && !values)) return 0;
    std::vector<std::string> vals;
    for (int i = 0; i < count; ++i) vals.push_back(values[i] ? values[i] : "");
    v->setColumnValues(colIndex, vals);
    return 1;
}

int UICornerstone_ListViewAddColumn(UIInstance instance, UIControlHandle lv,
    const char* title, float width, int sortable)
{
    auto* v = listViewOf(instance, lv);
    if (!v || !title) return 0;
    return v->addColumn(title, width, sortable != 0) >= 0 ? 1 : 0;
}

int UICornerstone_ListViewInsertColumn(UIInstance instance, UIControlHandle lv,
    int index, const char* title, float width, int sortable)
{
    auto* v = listViewOf(instance, lv);
    if (!v || !title) return 0;
    return v->insertColumn(index, title ? title : "", width, sortable != 0) >= 0 ? 1 : 0;
}

int UICornerstone_ListViewRemoveColumn(UIInstance instance, UIControlHandle lv, int index) {
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    v->removeColumn(index);
    return 1;
}

int UICornerstone_ListViewSetColumnWidth(UIInstance instance, UIControlHandle lv,
    int index, float width)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    v->setColumnWidth(index, width);
    return 1;
}

// P0-111：单元格就地编辑
int UICornerstone_ListViewBeginEditCell(UIInstance instance, UIControlHandle lv, int row, int col) {
    auto* v = listViewOf(instance, lv);
    return v && v->beginEditCell(row, col) ? 1 : 0;
}
int UICornerstone_ListViewCommitEdit(UIInstance instance, UIControlHandle lv) {
    auto* v = listViewOf(instance, lv);
    return v && v->commitEdit() ? 1 : 0;
}
int UICornerstone_ListViewCancelEdit(UIInstance instance, UIControlHandle lv) {
    auto* v = listViewOf(instance, lv);
    return v && v->cancelEdit() ? 1 : 0;
}
int UICornerstone_ListViewIsEditing(UIInstance instance, UIControlHandle lv) {
    auto* v = listViewOf(instance, lv);
    return v && v->isEditing() ? 1 : 0;
}
int UICornerstone_ListViewGetEditingCell(UIInstance instance, UIControlHandle lv,
                                         int* outRow, int* outCol, int* outReadOnly) {
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    int row = -1, col = -1;
    bool ro = false;
    if (!v->getEditingCell(row, col, ro)) return 0;
    if (outRow) *outRow = row;
    if (outCol) *outCol = col;
    if (outReadOnly) *outReadOnly = ro ? 1 : 0;
    return 1;
}

// P0-113：设计态列宽手势
int UICornerstone_ListViewHitTestColumnDivider(UIInstance instance, UIControlHandle lv,
                                               float localX, float localY) {
    auto* v = listViewOf(instance, lv);
    return v ? v->hitTestColumnDivider(localX, localY) : -1;
}
int UICornerstone_ListViewBeginColumnResize(UIInstance instance, UIControlHandle lv,
                                            int col, float localX) {
    auto* v = listViewOf(instance, lv);
    return v && v->beginColumnResize(col, localX) ? 1 : 0;
}
float UICornerstone_ListViewUpdateColumnResize(UIInstance instance, UIControlHandle lv,
                                               float localX) {
    auto* v = listViewOf(instance, lv);
    return v ? v->updateColumnResize(localX) : -1.0f;
}
int UICornerstone_ListViewEndColumnResize(UIInstance instance, UIControlHandle lv, int commit) {
    auto* v = listViewOf(instance, lv);
    return v && v->endColumnResize(commit != 0) ? 1 : 0;
}
int UICornerstone_ListViewCancelColumnResize(UIInstance instance, UIControlHandle lv) {
    auto* v = listViewOf(instance, lv);
    return v && v->cancelColumnResize() ? 1 : 0;
}
int UICornerstone_ListViewSetColumnResizeCursor(UIInstance instance, UIControlHandle lv, int active) {
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    return v->setColumnResizeCursor(active != 0) ? 1 : 0;
}

int UICornerstone_ListViewSetColumnIcon(UIInstance instance, UIControlHandle lv,
    int colIndex, UIControlHandle iconControl)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    Control* icon = iconControl ? validateControl(instance, iconControl) : nullptr;
    if (iconControl && !icon) return 0;
    v->setColumnLeadingControl(colIndex,
        icon ? icon->getThis() : nullptr);
    return 1;
}

int UICornerstone_ListViewSetRowLeadingControl(UIInstance instance, UIControlHandle lv,
    int index, UIControlHandle iconControl)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    Control* icon = iconControl ? validateControl(instance, iconControl) : nullptr;
    if (iconControl && !icon) return 0;
    v->setRowLeadingControl(index, icon ? icon->getThis() : nullptr);
    return 1;
}

int UICornerstone_ListViewSetCellLeadingControl(UIInstance instance, UIControlHandle lv,
    int row, int col, UIControlHandle control)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    Control* ctl = control ? validateControl(instance, control) : nullptr;
    if (control && !ctl) return 0;
    v->setCellLeadingControl(row, col, ctl ? ctl->getThis() : nullptr);
    return 1;
}

int UICornerstone_ListViewSetCellControl(UIInstance instance, UIControlHandle lv,
    int row, int col, UIControlHandle control, int layout) {
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    if (!control) return v->clearCellControl(row, col) ? 1 : 0;
    Control* ctl = validateControl(instance, control);
    if (!ctl) return 0;
    if (layout != UI_LIST_CELL_LAYOUT_FILL && layout != UI_LIST_CELL_LAYOUT_LEADING) return 0;
    return v->setCellControl(row, col, ctl->getThis(),
        layout == UI_LIST_CELL_LAYOUT_FILL ? ListView::CellControlLayout::Fill
                                           : ListView::CellControlLayout::Leading) ? 1 : 0;
}
int UICornerstone_ListViewClearCellControl(UIInstance instance, UIControlHandle lv, int row, int col) {
    auto* v = listViewOf(instance, lv);
    return v && v->clearCellControl(row, col) ? 1 : 0;
}
UIControlHandle UICornerstone_ListViewGetCellControl(UIInstance instance, UIControlHandle lv, int row, int col) {
    auto* v = listViewOf(instance, lv);
    if (!v) return nullptr;
    auto ctl = v->getCellControl(row, col);
    return ctl ? reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get())) : nullptr;
}

int UICornerstone_ListViewSetCellStyle(UIInstance instance, UIControlHandle lv,
    int row, int col, uint8_t bgR, uint8_t bgG, uint8_t bgB, uint8_t bgA, int fontSize)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    CellStyle st;
    st.bgColor = SColor(bgR, bgG, bgB, bgA);
    st.fontSize = fontSize;
    v->setCellStyle(row, col, st);
    return 1;
}

int UICornerstone_ListViewSetCellShadow(UIInstance instance, UIControlHandle lv,
    int row, int col, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float offsetX, float offsetY)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    // P0-66③：粒度写入（精确保留其余字段；不再经 setCellStyle → 修复"仅设阴影常态填黑"回归）
    v->setCellShadow(row, col, SColor(r, g, b, a), offsetX, offsetY);
    return 1;
}
int UICornerstone_ListViewSetCellTextColor(UIInstance instance, UIControlHandle lv,
    int row, int col, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    if (row < 0 || row >= v->getRowCount() || col < 0 || col >= v->getColumnCount()) return 0;
    v->setCellTextColor(row, col, SColor(r, g, b, a));
    return 1;
}
int UICornerstone_ListViewSetCellFontName(UIInstance instance, UIControlHandle lv,
    int row, int col, const char* name)
{
    auto* v = listViewOf(instance, lv);
    if (!v || !name) return 0;
    if (row < 0 || row >= v->getRowCount() || col < 0 || col >= v->getColumnCount()) return 0;
    v->setCellFontName(row, col, FontNameFromString(name));
    return 1;
}
int UICornerstone_ListViewSetCellHoverBackgroundColor(UIInstance instance, UIControlHandle lv,
    int row, int col, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    if (row < 0 || row >= v->getRowCount() || col < 0 || col >= v->getColumnCount()) return 0;
    v->setCellHoverBackgroundColor(row, col, SColor(r, g, b, a));
    return 1;
}
int UICornerstone_ListViewSetColumnHeaderFontName(UIInstance instance, UIControlHandle lv,
    int colIndex, const char* name)
{
    auto* v = listViewOf(instance, lv);
    if (!v || !name) return 0;
    if (colIndex < 0 || colIndex >= v->getColumnCount()) return 0;
    v->setColumnHeaderFontName(colIndex, FontNameFromString(name));
    return 1;
}


int UICornerstone_ListViewSetColumnHeaderStyle(UIInstance instance, UIControlHandle lv,
    int colIndex, uint8_t r, uint8_t g, uint8_t b, uint8_t a, int fontSize)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    HeaderStyle hs;
    hs.textColor = SColor(r, g, b, a);
    hs.hasTextColor = true;   // P0-56：显式设色（区分占位黑）
    hs.fontSize = fontSize;
    v->setColumnHeaderStyle(colIndex, hs);
    return 1;
}

int UICornerstone_ListViewSetColumnHeaderBackground(UIInstance instance, UIControlHandle lv,
    int colIndex, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    v->setColumnHeaderBackground(colIndex, SColor(r, g, b, a));
    return 1;
}

int UICornerstone_ListViewSetColumnHeaderShadow(UIInstance instance, UIControlHandle lv,
    int colIndex, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float offsetX, float offsetY)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    v->setColumnHeaderShadow(colIndex, SColor(r, g, b, a), offsetX, offsetY);
    return 1;
}

int UICornerstone_ListViewSetColumnSorter(UIInstance instance, UIControlHandle lv,
    int colIndex, ListViewSortFn cmp, void* userData)
{
    auto* v = listViewOf(instance, lv);
    if (!v) return 0;
    if (!cmp) { v->clearColumnSorter(colIndex); return 1; }
    v->setColumnSorter(colIndex, [cmp, userData](const std::string& a, const std::string& b) {
        return cmp(a.c_str(), b.c_str(), userData) < 0;
    });
    return 1;
}

 UIControlHandle UICornerstone_CreateAnimatedButton(UIInstance instance,
    const char* jsoncPath, float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto btn = std::make_shared<Button>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    // 内嵌资源：不挂树，不响应鼠标；构造 scale 恒为 1.0，按钮 scale 经
    // setParent 复合缩放作用于动画（传 xScale/yScale 会造成双重缩放）
    auto ani = std::make_shared<LuotiAni>(btn.get(), 1.0f, 1.0f);   // 内嵌资源：不挂树，不响应鼠标
    ani->setRect(SRect(0, 0, w, h));
    if (jsoncPath) {
        try {
            // 原值直传：basePath 解析与 provider: 分流统一在 loadFromFile（P0-21 原值读回）
            ani->loadFromFile(fs::path(jsoncPath));
            ani->prepare();
        } catch (...) {
            printf("UICornerstone_CreateAnimatedButton: load/prepare failed for '%s'\n", jsoncPath);
            return nullptr;
        }
    }
    btn->setLuotiAni(ani);
    instance->bench->addControl(btn);
    btn->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(btn.get()));
}

// ── LuotiAni 动画操作 ──
int UICornerstone_AnimationPrepare(UIInstance instance, UIControlHandle ctl, int startFrame) {
    if (!instance || !ctl) return 0;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return 0;
    auto* ani = dynamic_cast<LuotiAni*>(ctlV);
    if (!ani) return 0;
    ani->prepare(static_cast<uint32_t>(startFrame < 0 ? 0 : startFrame));
    return 1;
}

int UICornerstone_AnimationSetFrameFilter(UIInstance instance, UIControlHandle ctl, int bilinear) {
    if (!instance || !ctl) return 0;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return 0;
    auto* ani = dynamic_cast<LuotiAni*>(ctlV);
    if (!ani) return 0;
    ani->setFrameFilter(bilinear != 0);
    return 1;
}

// ============================================================
// 控件通用操作
// ============================================================
int UICornerstone_SetControlScale(UIInstance instance, UIControlHandle ctl,
                                  float scaleX, float scaleY) {
    if (!instance || instance->destroying || !ctl) return 0;
    if (!std::isfinite(scaleX) || !std::isfinite(scaleY) || scaleX <= 0.0f || scaleY <= 0.0f)
        return 0;
    // 无断言归属校验：失效/跨实例句柄按契约返回 0（不触发 Debug 断言/弹窗）
    Control* ctlV = static_cast<Control*>(ctl);
    if (!instance->ownsControl(ctlV)) return 0;
    auto* impl = dynamic_cast<ControlImpl*>(ctlV);
    if (!impl) return 0;
    impl->setScale(scaleX, scaleY);
    return 1;
}

int UICornerstone_GetControlScale(UIInstance instance, UIControlHandle ctl,
                                  float* outScaleX, float* outScaleY) {
    if (!instance || instance->destroying || !ctl) return 0;
    Control* ctlV = static_cast<Control*>(ctl);
    if (!instance->ownsControl(ctlV)) return 0;
    auto* impl = dynamic_cast<ControlImpl*>(ctlV);
    if (!impl) return 0;
    if (outScaleX) *outScaleX = impl->getLocalScaleX();
    if (outScaleY) *outScaleY = impl->getLocalScaleY();
    return 1;
}

void UICornerstone_SetRect(UIInstance instance, UIControlHandle ctl, float x, float y, float w, float h) {
    if (!instance || !ctl) return;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return;
    ctlV->setRect(SRect(x, y, w, h));
}

void UICornerstone_GetRect(UIInstance instance, UIControlHandle ctl, float* x, float* y, float* w, float* h) {
    if (!instance || !ctl) return;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return;
    SRect r = ctlV->getRect();
    if (x) *x = r.left;
    if (y) *y = r.top;
    if (w) *w = r.width;
    if (h) *h = r.height;
}

void UICornerstone_AddChildControl(UIInstance instance, UIControlHandle parent, UIControlHandle child) {
    if (!instance || !parent || !child) return;
    Control* parentV = validateControl(instance, parent);
    Control* childV = validateControl(instance, child);
    if (!parentV || !childV) return;
    auto* ctlImpl = dynamic_cast<ControlImpl*>(childV);
    auto* panel = dynamic_cast<Panel*>(parentV);
    if (!ctlImpl || !panel) return;
    if (parentV == childV) return;   // P0-50 守卫：自身
    // P0-50 守卫：祖先环（child 不能是 parent 的祖先）
    for (Control* p = parentV->getParent(); p != nullptr; p = p->getParent()) {
        if (p == childV) return;
    }
    if (childV->getParent() == parentV) return;   // 已在目标父下：no-op（避免池联动误摘）
    try {
        auto sp = ctlImpl->shared_from_this();
        detachPoolTake(instance, child);           // P0-50：若在摘除保活池则移出（不销毁）
        // P0-50：任意旧父自动摘除（跨容器 reparent 无双挂载；旧实现仅摘 bench）
        Control* oldParent = childV->getParent();
        if (oldParent != nullptr) {
            oldParent->removeControl(sp);
        } else {
            instance->bench->removeControl(sp);
        }
        panel->addControl(sp);
    } catch (...) { /* shared_from_this 失败：非托管对象，忽略 */ }
}

const char* UICornerstone_GetControlId(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return "";
    Control* ctlV = static_cast<Control*>(ctl);
    // CR20261130004：无断言入口——失效/已销毁/重复销毁句柄返回空串（Debug 不触发 validateControl 断言）
    if (!instance->ownsControl(ctlV)) { instance->strBuf.clear(); return instance->strBuf.c_str(); }
    for (const auto& pair : instance->controlsById) {
        if (pair.second == ctl) {
            instance->strBuf = pair.first;
            return instance->strBuf.c_str();
        }
    }
    instance->strBuf.clear();
    return instance->strBuf.c_str();
}

void UICornerstone_DestroyControl(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return;
    Control* ctlV = static_cast<Control*>(ctl);
    // CR20261130004：无断言入口——无效/重复/已随父销毁句柄安全 no-op
    if (!instance->ownsControl(ctlV)) return;
    auto* ctrl = dynamic_cast<ControlImpl*>(ctlV);
    if (!ctrl) return;
    try {
        auto sp = ctrl->shared_from_this();
        // CR20261229001：成功销毁前清空目标 C 回调表，防止派发栈保活期间 fireCCallback 调用悬空 userData
        ctrl->clearAllCallbacks();
        // CR20261211001：递归清 target 子树内的布局/手工 popup 池；root 目标一并清
        dropPopupPoolsForControl(instance, ctlV);
        for (auto it = instance->layoutRootPool.begin(); it != instance->layoutRootPool.end();) {
            if (it->get() == ctlV) it = instance->layoutRootPool.erase(it);
            else ++it;
        }
        if (auto* pop = dynamic_cast<Popup*>(ctlV)) {
            pop->detachForReload();
            if (instance->focusManager)
                instance->focusManager->unregisterBoundary(pop);
        }
        detachPoolTake(instance, ctl);   // P0-50：保活池解除持有（池内对象此后随本函数归零销毁）
        Control* parent = ctrl->getParent();
        if (parent && parent != instance->bench) {
            parent->removeControl(sp);
        } else {
            instance->bench->removeControl(sp);
        }
        sp.reset();   // 无外部持有时触发实际销毁（含子树）
        // CR20261130004/B1：剪除不再归属实例的失效句柄（含被销毁子树；保活池/仍托管对象保留）
        for (auto it = instance->controlsById.begin(); it != instance->controlsById.end();) {
            if (!instance->ownsControl(static_cast<Control*>(it->second)))
                it = instance->controlsById.erase(it);
            else ++it;
        }
    } catch (...) {}
}

int UICornerstone_RemoveChild(UIInstance instance, UIControlHandle parent, UIControlHandle child) {
    if (!instance || !parent || !child) return 0;
    Control* parentV = validateControl(instance, parent);
    Control* childV = validateControl(instance, child);
    if (!parentV || !childV || parentV == childV) return 0;
    auto* ctlImpl = dynamic_cast<ControlImpl*>(childV);
    if (!ctlImpl) return 0;
    if (childV->getParent() != parentV) return 0;   // P0-50：防误摘（当前父必须匹配）
    try {
        auto sp = ctlImpl->shared_from_this();
        parentV->removeControl(sp);
        sp->setParent(nullptr);                     // 修正父指针/复合缩放（摘除不销毁）
        detachPoolKeep(instance, sp);               // 移入保活池：可反复 attach/detach
        return 1;
    } catch (...) { return 0; }
}

// ============================================================
// 截图（Capture_*，测试辅助）
// ============================================================
static bool captureRectRaw(UIInstance instance, float x, float y, float w, float h,
                           uint8_t* outPixels, int* outW, int* outH) {
    if (!instance || !instance->initialized || instance->destroying) return false;
    if (!instance->bench || !instance->renderDevice) return false;
    if (!outPixels || w <= 0.0f || h <= 0.0f) return false;
    if (!(instance->backendManager->capabilities() & UICORN_BACKEND_CAP_READBACK)) return false;
    // 与视口求交集：部分越界裁剪；交集为空 → 失败
    const SRect& vp = instance->viewport;
    float ix = x > vp.left ? x : vp.left;
    float iy = y > vp.top ? y : vp.top;
    float ix2 = x + w < vp.left + vp.width ? x + w : vp.left + vp.width;
    float iy2 = y + h < vp.top + vp.height ? y + h : vp.top + vp.height;
    if (ix2 <= ix || iy2 <= iy) return false;
    instance->renderDevice->readPixels(outPixels, SRect(ix, iy, ix2 - ix, iy2 - iy));
    if (outW) *outW = static_cast<int>(ix2 - ix);
    if (outH) *outH = static_cast<int>(iy2 - iy);
    return true;
}

int UICornerstone_CaptureRect(UIInstance instance, float x, float y, float w, float h,
                              uint8_t* outPixels, int* outW, int* outH) {
    return captureRectRaw(instance, x, y, w, h, outPixels, outW, outH) ? 1 : 0;
}

int UICornerstone_CaptureViewport(UIInstance instance, uint8_t* out, int* w, int* h) {
    if (!instance) return 0;
    return UICornerstone_CaptureRect(instance, instance->viewport.left, instance->viewport.top,
                                     instance->viewport.width, instance->viewport.height, out, w, h);
}

int UICornerstone_CaptureBench(UIInstance instance, uint8_t* out, int* w, int* h) {
    if (!instance || !instance->bench) return 0;
    SRect r = instance->bench->getDrawRect();
    return UICornerstone_CaptureRect(instance, r.left, r.top, r.width, r.height, out, w, h);
}

int UICornerstone_CaptureControl(UIInstance instance, UIControlHandle ctl,
                                 uint8_t* out, int* w, int* h) {
    if (!instance || !ctl) return 0;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return 0;
    SRect r = ctlV->getDrawRect();
    return UICornerstone_CaptureRect(instance, r.left, r.top, r.width, r.height, out, w, h);
}

int UICornerstone_SavePixelsToFile(const uint8_t* pixels, int w, int h, const char* filePath) {
    if (!pixels || !filePath || w <= 0 || h <= 0) return 0;
    const int rowSize = w * 4;
    const int dataSize = rowSize * h;
    const int fileSize = 54 + dataSize;
    FILE* fp = fopen(filePath, "wb");
    if (!fp) return 0;
    // BMP 32 位 BGRA：14 字节 BITMAPFILEHEADER + 40 字节 BITMAPINFOHEADER，
    // 像素 bottom-up（内存 top-down 逐行倒序写入），每像素 B,G,R,A
    uint8_t hdr[54] = {0};
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = static_cast<uint8_t>(fileSize);         hdr[3] = static_cast<uint8_t>(fileSize >> 8);
    hdr[4] = static_cast<uint8_t>(fileSize >> 16);   hdr[5] = static_cast<uint8_t>(fileSize >> 24);
    hdr[10] = 54;                                    // bfOffBits
    hdr[14] = 40;                                    // biSize
    hdr[18] = static_cast<uint8_t>(w);               hdr[19] = static_cast<uint8_t>(w >> 8);
    hdr[20] = static_cast<uint8_t>(w >> 16);         hdr[21] = static_cast<uint8_t>(w >> 24);
    hdr[22] = static_cast<uint8_t>(h);               hdr[23] = static_cast<uint8_t>(h >> 8);
    hdr[24] = static_cast<uint8_t>(h >> 16);         hdr[25] = static_cast<uint8_t>(h >> 24);
    hdr[26] = 1;                                     // biPlanes
    hdr[28] = 32;                                    // biBitCount
    hdr[34] = static_cast<uint8_t>(dataSize);        hdr[35] = static_cast<uint8_t>(dataSize >> 8);
    hdr[36] = static_cast<uint8_t>(dataSize >> 16);  hdr[37] = static_cast<uint8_t>(dataSize >> 24);
    if (fwrite(hdr, 1, 54, fp) != 54) { fclose(fp); return 0; }
    std::vector<uint8_t> row(static_cast<size_t>(rowSize));
    for (int y = h - 1; y >= 0; --y) {
        const uint8_t* src = pixels + static_cast<size_t>(y) * rowSize;
        for (int x = 0; x < w; ++x) {
            row[x * 4 + 0] = src[x * 4 + 2];   // B
            row[x * 4 + 1] = src[x * 4 + 1];   // G
            row[x * 4 + 2] = src[x * 4 + 0];   // R
            row[x * 4 + 3] = src[x * 4 + 3];   // A
        }
        if (fwrite(row.data(), 1, static_cast<size_t>(rowSize), fp) != static_cast<size_t>(rowSize)) {
            fclose(fp); return 0;
        }
    }
    fclose(fp);
    return 1;
}

// ============================================================
// 字体枚举清单（P0-48 扩展②：静态；索引按 FontName 枚举顺序，单一数据源）
// ============================================================
static const FontName kUIFontOrder[] = {
    FontName::Asul_Bold,
    FontName::HarmonyOS_Sans_SC_Regular,
    FontName::HarmonyOS_Sans_SC_Thin,
    FontName::MapleMono_NF_CN_Regular,
    FontName::Muyao_Softbrush,
    FontName::Quando_Regular
};

int UICornerstone_GetFontCount(void) {
    return static_cast<int>(sizeof(kUIFontOrder) / sizeof(kUIFontOrder[0]));
}

int UICornerstone_GetFontName(int index, char* out, int maxLen) {
    if (!out || maxLen <= 0) return 0;
    if (index < 0 || index >= UICornerstone_GetFontCount()) return 0;
    strncpy_s(out, maxLen, FontNameToString(kUIFontOrder[index]), _TRUNCATE);
    return 1;
}

// ============================================================
// ColorPicker
// ============================================================
UIControlHandle UICornerstone_CreateColorPicker(UIInstance instance,
    float x, float y, float w, float h, const char* color,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<ColorPicker>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    if (color) ctl->setColor(color);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

// ============================================================
// ComboBox
// ============================================================
UIControlHandle UICornerstone_CreateComboBox(UIInstance instance,
    float x, float y, float w, float h,
    float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<ComboBox>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(ctl);
    ctl->create();
    ctl->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

// ============================================================
// Dialog / Popup
// ============================================================
UIControlHandle UICornerstone_CreateDialog(UIInstance instance,
    const char* confirmText, const char* cancelText,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<Dialog>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    if (confirmText) ctl->setConfirmButtonText(confirmText);
    if (cancelText) ctl->setCancelButtonText(cancelText);
    ctl->setCentered();
    ctl->create();
    ctl->open();    // create() 内 setVisible(false)，须 open() 才显示（computeTargetRect 居中定位）

    // 保持 Dialog 生命期：加入 popupPool，close() 时自动清理
    instance->popupPool.push_back(ctl);

    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreatePopup(UIInstance instance,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<Popup>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(ctl);
    ctl->create();                 // 保持隐藏；显隐经 "visible" 属性（P0-27d：不自动 open）
    instance->popupPool.push_back(ctl);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

UIControlHandle UICornerstone_CreateConfirmPopup(UIInstance instance,
    const char* confirmText,
    float x, float y, float w, float h, float xScale, float yScale)
{
    if (!instance || !instance->initialized) return nullptr;
    auto ctl = std::make_shared<ConfirmPopup>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    if (confirmText) ctl->setConfirmButtonText(confirmText);   // ConfirmPopup 仅确认按钮（无取消）
    ctl->setCentered();            // 与 CreateDialog 对齐（居中）
    instance->bench->addControl(ctl);
    ctl->create();                 // 保持隐藏；显隐经 "visible" 属性（不自动 open）
    instance->popupPool.push_back(ctl);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(ctl.get()));
}

// ── NumericUpDown C ABI ──

UIControlHandle UICornerstone_CreateNumericUpDown(UIInstance instance, float x, float y, float w, float h,
    float xScale, float yScale) {
    if (!instance || !instance->initialized) return nullptr;
    auto nud = make_shared<NumericUpDown>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(nud);
    nud->create();
    nud->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(nud.get()));
}

// ── Splitter C ABI ──

UIControlHandle UICornerstone_CreateSplitter(UIInstance instance, float x, float y, float w, float h, int orientation,
    float xScale, float yScale) {
    if (!instance || !instance->initialized) return nullptr;
    auto sp = make_shared<Splitter>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    sp->setOrientation(orientation != 0);
    instance->bench->addControl(sp);
    sp->create();
    sp->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(sp.get()));
}

UIControlHandle UICornerstone_CreateScrollBar(UIInstance instance, float x, float y, float w, float h, int orientation,
    float xScale, float yScale) {
    if (!instance || !instance->initialized) return nullptr;
    auto sb = make_shared<ScrollBar>(instance->bench, SRect(x, y, w, h),
        orientation != 0 ? ScrollBarOrientation::Horizontal : ScrollBarOrientation::Vertical,
        xScale, yScale);
    instance->bench->addControl(sb);
    sb->create();
    sb->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(sb.get()));
}

UIControlHandle UICornerstone_CreateTreeView(UIInstance instance, float x, float y, float w, float h,
    float xScale, float yScale) {
    if (!instance || !instance->initialized) return nullptr;
    auto tv = make_shared<TreeView>(instance->bench, SRect(x, y, w, h), xScale, yScale);
    instance->bench->addControl(tv);
    tv->create();
    tv->setVisible(true);
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(tv.get()));
}

// ── TreeView 节点操作 ──
static TreeView* treeViewOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = validateControl(instance, handle);
    if (!ctl) return nullptr;
    return dynamic_cast<TreeView*>(ctl);
}

// ── EditBox / TextArea 文本操作 ──
static EditBox* editBoxOf(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = validateControl(instance, handle);
    if (!ctl) return nullptr;
    return dynamic_cast<EditBox*>(ctl);
}

static bool editBoxHandleOwnedNoAssert(UIInstance instance, Control* target) {
    if (!instance || !target || !ControlImpl::isLive(target)) return false;
    if (instance->ownsControl(target)) return true;
    for (UIInstance child : instance->children) {
        if (child && child->ownsControl(target)) return true;
    }
    return false;
}

static EditBox* findEditBoxNoAssert(UIInstance instance, UIControlHandle handle) {
    if (!instance || !handle) return nullptr;
    Control* ctl = static_cast<Control*>(handle);
    if (!editBoxHandleOwnedNoAssert(instance, ctl)) return nullptr;
    return dynamic_cast<EditBox*>(ctl);
}

int UICornerstone_EditBoxSelectAll(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = editBoxOf(instance, ctl);
    if (!eb) return 0;
    eb->selectAll();
    return 1;
}

int UICornerstone_EditBoxSetSelection(UIInstance instance, UIControlHandle ctl, int start, int end) {
    EditBox* eb = editBoxOf(instance, ctl);
    if (!eb) return 0;
    eb->setSelection(start, end);
    return 1;
}

int UICornerstone_EditBoxClearSelection(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = editBoxOf(instance, ctl);
    if (!eb) return 0;
    eb->clearSelection();
    return 1;
}

int UICornerstone_EditBoxHasSelection(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = editBoxOf(instance, ctl);
    if (!eb) return 0;
    return eb->hasSelection() ? 1 : 0;
}

int UICornerstone_EditBoxGetCursorPosition(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = editBoxOf(instance, ctl);
    if (!eb) return -1;
    return eb->getCursorPosition();
}

int UICornerstone_EditBoxCopy(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = editBoxOf(instance, ctl);
    if (!eb) return 0;
    eb->copy();
    return 1;
}

int UICornerstone_EditBoxCut(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb || !eb->isUndoRedoAllowed()) return 0;
    eb->cut();
    return 1;
}

int UICornerstone_EditBoxPaste(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb || !eb->isUndoRedoAllowed()) return 0;
    eb->paste();
    return 1;
}

int UICornerstone_EditBoxDeleteSelectedText(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb || !eb->isUndoRedoAllowed()) return 0;
    eb->deleteSelectedText();
    return 1;
}

struct UIEditHistoryState {
    EditBox::HistoryStatePtr state;
};

int UICornerstone_EditBoxCanUndo(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb) return 0;
    return eb->canUndo() ? 1 : 0;
}

int UICornerstone_EditBoxCanRedo(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb) return 0;
    return eb->canRedo() ? 1 : 0;
}

int UICornerstone_EditBoxUndo(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb) return 0;
    return eb->undo() ? 1 : 0;
}

int UICornerstone_EditBoxRedo(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb) return 0;
    return eb->redo() ? 1 : 0;
}

int UICornerstone_EditBoxClearUndoHistory(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb) return 0;
    eb->clearUndoHistory();
    return 1;
}

UIEditHistoryStateHandle UICornerstone_EditBoxSaveHistoryState(UIInstance instance, UIControlHandle ctl) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb) return nullptr;
    UIEditHistoryState* wrapper = new (std::nothrow) UIEditHistoryState();
    if (!wrapper) return nullptr;
    wrapper->state = eb->saveHistoryState();
    if (!wrapper->state) { delete wrapper; return nullptr; }
    return reinterpret_cast<UIEditHistoryStateHandle>(wrapper);
}

int UICornerstone_EditBoxRestoreHistoryState(UIInstance instance, UIControlHandle ctl, UIEditHistoryStateHandle state) {
    EditBox* eb = findEditBoxNoAssert(instance, ctl);
    if (!eb || !state) return 0;
    UIEditHistoryState* wrapper = reinterpret_cast<UIEditHistoryState*>(state);
    return eb->restoreHistoryState(wrapper->state) ? 1 : 0;
}

void UICornerstone_EditBoxDestroyHistoryState(UIEditHistoryStateHandle state) {
    if (!state) return;
    delete reinterpret_cast<UIEditHistoryState*>(state);
}

int UICornerstone_GetFocusedEditInfo(UIInstance instance, UIEditFocusInfo* outInfo) {
    if (outInfo) std::memset(outInfo, 0, sizeof(*outInfo));
    if (!instance || !outInfo || instance->destroying) return 0;
    UIInstance focusInstance = instance;
    Control* focused = nullptr;
    if (instance->focusManager) focused = instance->focusManager->getCurrentFocused();
    if (!focused && instance->activeViewport && instance->activeViewport->focusManager) {
        Control* activeFocused = instance->activeViewport->focusManager->getCurrentFocused();
        if (activeFocused) {
            focused = activeFocused;
            focusInstance = instance->activeViewport;
        }
    }
    if (!focused) return 0;
    EditBox* eb = dynamic_cast<EditBox*>(focused);
    if (!eb) return 0;
    outInfo->control = reinterpret_cast<UIControlHandle>(focused);
    outInfo->instance = focusInstance;
    outInfo->editable = eb->isUndoRedoAllowed() ? 1 : 0;
    outInfo->canUndo = eb->canUndo() ? 1 : 0;
    outInfo->canRedo = eb->canRedo() ? 1 : 0;
    return 1;
}

// ── NumericUpDown 数值操作 ──
int UICornerstone_NumericUpDownStep(UIInstance instance, UIControlHandle ctl, int dir) {
    if (!instance || !ctl) return 0;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return 0;
    auto* nud = dynamic_cast<NumericUpDown*>(ctlV);
    if (!nud) return 0;
    nud->stepValue(dir);
    return 1;
}

// ── ComboBox 选项操作 ──
int UICornerstone_ComboBoxAddItem(UIInstance instance, UIControlHandle ctl,
    const char* label, const char* value, int disabled) {
    if (!instance || !ctl || !label) return 0;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return 0;
    auto* combo = dynamic_cast<ComboBox*>(ctlV);
    if (!combo) return 0;
    combo->addItem(label ? label : "", value ? value : "", disabled != 0);
    return 1;
}

int UICornerstone_ComboBoxRemoveItem(UIInstance instance, UIControlHandle ctl, int index) {
    if (!instance || !ctl || index < 0) return 0;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return 0;
    auto* combo = dynamic_cast<ComboBox*>(ctlV);
    if (!combo) return 0;
    if (index >= combo->getItemCount()) return 0;
    combo->removeItem(index);
    return 1;
}

int UICornerstone_ComboBoxClearItems(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return 0;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return 0;
    auto* combo = dynamic_cast<ComboBox*>(ctlV);
    if (!combo) return 0;
    combo->clearItems();
    return 1;
}

int UICornerstone_ComboBoxGetItemCount(UIInstance instance, UIControlHandle ctl) {
    if (!instance || !ctl) return -1;
    Control* ctlV = validateControl(instance, ctl);
    if (!ctlV) return -1;
    auto* combo = dynamic_cast<ComboBox*>(ctlV);
    if (!combo) return -1;
    return combo->getItemCount();
}

int UICornerstone_TreeViewAddNode(UIInstance instance, UIControlHandle tree,
    const char* parentId, const char* id, const char* label, int expanded) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id || !label) return 0;
    auto node = makeNode(id ? id : "", label ? label : "", expanded != 0);
    if (parentId && parentId[0] != '\0')
        return tv->addChild(parentId, node) ? 1 : 0;
    return tv->addRootItem(node) ? 1 : 0;
}

// P0-94（Phase 2，公开）：节点迁移（换序/换父；完整子树；index<0=追加到目标末尾）
int UICornerstone_TreeViewMoveNode(UIInstance instance, UIControlHandle tree,
    const char* id, const char* newParentId, int index)
{
    if (!instance || !tree || !id) return 0;
    Control* c = validateControl(instance, tree);
    auto* tv = c ? dynamic_cast<TreeView*>(c) : nullptr;
    if (!tv) return 0;
    return tv->moveNode(id, newParentId ? newParentId : "", index) ? 1 : 0;
}

int UICornerstone_TreeViewRemoveNode(UIInstance instance, UIControlHandle tree, const char* id) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    return tv->removeNode(id) ? 1 : 0;
}

int UICornerstone_TreeViewSetNodeTextColor(UIInstance instance, UIControlHandle tree,
    const char* id, uint8_t r, uint8_t g, uint8_t b, uint8_t a, const char* state) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    ControlState st = ControlState::Normal;
    if (state && state[0]) {
        if (strcmp(state, PropertyNames::kStateKeyHover) == 0)         st = ControlState::Hover;
        else if (strcmp(state, PropertyNames::kStateKeyPressed) == 0)  st = ControlState::Pressed;
        else if (strcmp(state, PropertyNames::kStateKeyDisabled) == 0) st = ControlState::Disabled;
        else if (strcmp(state, PropertyNames::kStateKeyNormal) != 0)   return 0;
    }
    if (!tv->findNodeById(id)) return 0;
    tv->setNodeTextColor(id, SColor(r, g, b, a), st);
    return 1;
}
int UICornerstone_TreeViewSetNodeBackgroundColor(UIInstance instance, UIControlHandle tree,
    const char* id, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id || !tv->findNodeById(id)) return 0;
    tv->setNodeBackgroundColor(id, SColor(r, g, b, a));
    return 1;
}
int UICornerstone_TreeViewSetNodeShadow(UIInstance instance, UIControlHandle tree,
    const char* id, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float offsetX, float offsetY) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id || !tv->findNodeById(id)) return 0;
    tv->setNodeShadow(id, SColor(r, g, b, a), offsetX, offsetY);
    return 1;
}
int UICornerstone_TreeViewSetNodeFont(UIInstance instance, UIControlHandle tree,
    const char* id, const char* name, int size) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id || !name || !tv->findNodeById(id)) return 0;
    tv->setNodeFont(id, FontNameFromString(name), size);
    return 1;
}
int UICornerstone_TreeViewSetNodeHoverBackgroundColor(UIInstance instance, UIControlHandle tree,
    const char* id, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id || !tv->findNodeById(id)) return 0;
    tv->setNodeHoverBackgroundColor(id, SColor(r, g, b, a));
    return 1;
}
int UICornerstone_TreeViewSetNodeLabel(UIInstance instance, UIControlHandle tree,
    const char* id, const char* label) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id || !label) return 0;
    return tv->setNodeLabel(id, label) ? 1 : 0;
}

// P0-112：节点标签就地编辑
int UICornerstone_TreeViewBeginEditNode(UIInstance instance, UIControlHandle tree, const char* id) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    return tv->beginEditNode(id) ? 1 : 0;
}
int UICornerstone_TreeViewCommitEdit(UIInstance instance, UIControlHandle tree) {
    TreeView* tv = treeViewOf(instance, tree);
    return tv && tv->commitEdit() ? 1 : 0;
}
int UICornerstone_TreeViewCancelEdit(UIInstance instance, UIControlHandle tree) {
    TreeView* tv = treeViewOf(instance, tree);
    return tv && tv->cancelEdit() ? 1 : 0;
}
int UICornerstone_TreeViewIsEditing(UIInstance instance, UIControlHandle tree) {
    TreeView* tv = treeViewOf(instance, tree);
    return tv && tv->isEditing() ? 1 : 0;
}
int UICornerstone_TreeViewGetEditingId(UIInstance instance, UIControlHandle tree,
                                       char* out, int cap, int* outReadOnly) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv) return 0;
    bool ro = false;
    int len = tv->getEditingId(cap > 0 ? out : nullptr, cap, &ro);
    if (outReadOnly) *outReadOnly = ro ? 1 : 0;
    return len;
}

int UICornerstone_TreeViewSetNodeUserData(UIInstance instance, UIControlHandle tree,
    const char* id, void* userData) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    return tv->setNodeUserData(id, userData) ? 1 : 0;
}

int UICornerstone_TreeViewSetNodeEditorControl(UIInstance instance, UIControlHandle tree,
    const char* id, UIControlHandle editor) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    Control* c = editor ? validateControl(instance, editor) : nullptr;
    if (editor && !c) return 0;
    return tv->setNodeEditorControl(id, c) ? 1 : 0;
}
int UICornerstone_TreeViewSetNodeEditorLayout(UIInstance instance, UIControlHandle tree,
    const char* id, float width, float gap) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    return tv->setNodeEditorLayout(id, width, gap) ? 1 : 0;
}
int UICornerstone_TreeViewSetNodeEditorAlign(UIInstance instance, UIControlHandle tree,
    const char* id, const char* align) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id || !align) return 0;
    return tv->setNodeEditorAlign(id, align) ? 1 : 0;
}
int UICornerstone_TreeViewSetNodeRowHeight(UIInstance instance, UIControlHandle tree,
    const char* id, float height) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    return tv->setNodeRowHeight(id, height) ? 1 : 0;
}
int UICornerstone_TreeViewSetLabelWidth(UIInstance instance, UIControlHandle tree, float width) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv) return 0;
    tv->setLabelWidth(width);
    return 1;
}
int UICornerstone_TreeViewGetNodeRect(UIInstance instance, UIControlHandle tree,
    const char* id, float* x, float* y, float* w, float* h) {
    TreeView* tv = treeViewOf(instance, tree);
    SRect r;
    bool ok = tv && id && tv->getNodeRect(id, r);
    if (x) *x = ok ? r.left : 0.0f;
    if (y) *y = ok ? r.top : 0.0f;
    if (w) *w = ok ? r.width : 0.0f;
    if (h) *h = ok ? r.height : 0.0f;
    if (!x && !y && !w && !h) return 0;
    return ok ? 1 : 0;
}

int UICornerstone_TreeViewSelectNode(UIInstance instance, UIControlHandle tree, const char* id) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    return tv->selectNode(id) ? 1 : 0;
}

void UICornerstone_TreeViewClearSelection(UIInstance instance, UIControlHandle tree) {
    TreeView* tv = treeViewOf(instance, tree);
    if (tv) tv->clearSelection();
}

int UICornerstone_TreeViewExpandNode(UIInstance instance, UIControlHandle tree, const char* id) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    return tv->expandNode(id) ? 1 : 0;
}

int UICornerstone_TreeViewCollapseNode(UIInstance instance, UIControlHandle tree, const char* id) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !id) return 0;
    return tv->collapseNode(id) ? 1 : 0;
}

void UICornerstone_TreeViewExpandAll(UIInstance instance, UIControlHandle tree) {
    TreeView* tv = treeViewOf(instance, tree);
    if (tv) tv->expandAll();
}

void UICornerstone_TreeViewCollapseAll(UIInstance instance, UIControlHandle tree) {
    TreeView* tv = treeViewOf(instance, tree);
    if (tv) tv->collapseAll();
}

void UICornerstone_TreeViewClearItems(UIInstance instance, UIControlHandle tree) {
    TreeView* tv = treeViewOf(instance, tree);
    if (tv) tv->clearItems();
}

int UICornerstone_TreeViewGetSelectedId(UIInstance instance, UIControlHandle tree,
    char* outBuf, int outSize) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv || !outBuf || outSize <= 0) return 0;
    const string& id = tv->getSelectedId();
    if (id.empty()) return 0;
    int n = (int)id.size();
    if (n >= outSize) n = outSize - 1;
    memcpy(outBuf, id.c_str(), (size_t)n);
    outBuf[n] = '\0';
    return 1;
}

int UICornerstone_TreeViewGetNodeAt(UIInstance instance, UIControlHandle tree,
    float x, float y, char* outBuf, int outSize) {
    TreeView* tv = treeViewOf(instance, tree);
    if (!tv) return 0;
    // P0-107：内容区命中（与 MouseDown 共用 helper：扣除滚动条 + 行边界）
    int row = tv->hitTestRowInContent(x, y);
    if (row < 0) return 0;
    auto node = tv->getNodeAtRow(row);
    if (!node) return 0;
    const int need = (int)node->id.size() + 1;   // 含 NUL（snprintf 语义）
    if (outBuf && outSize > 0) {
        int n = (int)node->id.size();
        if (n > outSize - 1) n = outSize - 1;
        memcpy(outBuf, node->id.c_str(), (size_t)n);
        outBuf[n] = '\0';
    }
    return need;
}

UIControlHandle UICornerstone_CreateHandleControl(UIInstance instance,
    UIControlHandle target, float x, float y, float w, float h,
    float xScale, float yScale) {
    if (!instance || !target) return nullptr;
    Control* targetV = validateControl(instance, target);
    if (!targetV) return nullptr;
    auto hc = make_shared<HandleControl>();
    hc->setRect(SRect(x, y, w, h));
    hc->setScaleX(xScale);
    hc->setScaleY(yScale);
    hc->create();
    hc->setTarget(targetV);
    instance->handleControls.push_back(hc);   // 实例级保留：detach 不销毁，可重复 attach
    return reinterpret_cast<UIControlHandle>(static_cast<Control*>(hc.get()));
}

// ── HandleControl 集成扩展（第二批）──
static HandleControl* asHandleControl(UIInstance instance, UIControlHandle handle) {
    Control* c = validateControl(instance, handle);
    return c ? dynamic_cast<HandleControl*>(c) : nullptr;
}

int UICornerstone_SetHandleTarget(UIInstance instance,
    UIControlHandle handle, UIControlHandle target) {
    if (!instance || !handle) return 0;
    HandleControl* hc = asHandleControl(instance, handle);
    if (!hc) return 0;
    if (!target) { hc->detach(); return 1; }   // detach：自移出父容器 + 恢复光标
    Control* targetV = validateControl(instance, target);
    if (!targetV) return 0;
    hc->setTarget(targetV);
    return 1;
}

int UICornerstone_HandleHitTest(UIInstance instance,
    UIControlHandle handle, float x, float y, int* outHandleType) {
    if (!instance || !handle || !outHandleType) return 0;
    HandleControl* hc = asHandleControl(instance, handle);
    if (!hc) return 0;
    *outHandleType = 0;
    hc->updateHandleAreas();                       // 查询前强制刷新区域缓存（可能尚未 draw）
    auto ht = hc->hitTestHandle(x, y);
    *outHandleType = static_cast<int>(ht);
    return (ht != HandleControl::HandleType::None) ? 1 : 0;
}

int UICornerstone_SetHandleRectFilter(UIInstance instance, UIControlHandle handle,
    UIHandleRectFilter filter, void* userData) {
    if (!instance || !handle) return 0;
    HandleControl* hc = asHandleControl(instance, handle);
    if (!hc) return 0;
    // 核心层 RectFilter 与 UIHandleRectFilter 签名一致（target 均为 void*，值为 Control* 句柄）。
    hc->setRectFilter(filter, userData);
    return 1;
}

int UICornerstone_SetHandleMoveVisible(UIInstance instance, UIControlHandle handle, int show) {
    if (!instance || !handle) return 0;
    HandleControl* hc = asHandleControl(instance, handle);
    if (!hc) return 0;
    hc->setMoveHandleVisible(show != 0);
    return 1;
}

// ============================================================
// Property system (string-based, multi-type)
// ============================================================

int UICornerstone_SetColor(UIInstance instance, UIControlHandle ctl, const char* prop, UIColor value) {
    if (!instance || !ctl || !prop) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    int r = c->setColorProperty(prop, SColor(value.r, value.g, value.b, value.a));
    if (r && instance->themeRuntime) instance->themeRuntime->recordExplicitColor(c, prop, SColor(value.r, value.g, value.b, value.a));
    return r;
}

int UICornerstone_SetStateColor(UIInstance instance, UIControlHandle ctl, const char* prop, UIStateColor value) {
    if (!instance || !ctl || !prop) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    int r = c->setStateColorProperty(prop,
        StateColor(
            SColor(value.normal.r, value.normal.g, value.normal.b, value.normal.a),
            SColor(value.hover.r, value.hover.g, value.hover.b, value.hover.a),
            SColor(value.pressed.r, value.pressed.g, value.pressed.b, value.pressed.a),
            SColor(value.disabled.r, value.disabled.g, value.disabled.b, value.disabled.a)
        ));
    if (r && instance->themeRuntime) {
        instance->themeRuntime->recordExplicitColor(c, prop, SColor(value.normal.r, value.normal.g, value.normal.b, value.normal.a));
        std::string base = prop;
        instance->themeRuntime->recordExplicitColor(c, (base + ".hover").c_str(), SColor(value.hover.r, value.hover.g, value.hover.b, value.hover.a));
        instance->themeRuntime->recordExplicitColor(c, (base + ".pressed").c_str(), SColor(value.pressed.r, value.pressed.g, value.pressed.b, value.pressed.a));
        instance->themeRuntime->recordExplicitColor(c, (base + ".disabled").c_str(), SColor(value.disabled.r, value.disabled.g, value.disabled.b, value.disabled.a));
    }
    return r;
}

int UICornerstone_SetInt(UIInstance instance, UIControlHandle ctl, const char* prop, int value) {
    if (!instance || !ctl || !prop) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    int r = c->setIntProperty(prop, value);
    if (r && instance->themeRuntime && (strcmp(prop, PropertyNames::kFontSize) == 0 ||
                                        strcmp(prop, PropertyNames::kTabWidth) == 0))
        instance->themeRuntime->recordExplicitNumber(c, prop, value);
    return r;
}

int UICornerstone_SetFloat(UIInstance instance, UIControlHandle ctl, const char* prop, float value) {
    if (!instance || !ctl || !prop) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    int r = c->setFloatProperty(prop, value);
    if (r && instance->themeRuntime) instance->themeRuntime->recordExplicitNumber(c, prop, value);
    return r;
}

int UICornerstone_SetString(UIInstance instance, UIControlHandle ctl, const char* prop, const char* value) {
    if (!instance || !ctl || !prop) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    int r = c->setStringProperty(prop, value);
    if (r && instance->themeRuntime && strcmp(prop, PropertyNames::kClasses) != 0 &&
        strcmp(prop, PropertyNames::kThemeRole) != 0 && strcmp(prop, PropertyNames::kThemeEligible) != 0) {
        instance->themeRuntime->recordExplicitString(c, prop, value ? value : "");
        if (strcmp(prop, PropertyNames::kContentPadding) == 0) { /* explicit padding recorded */ }
    }
    if (r && instance->themeRuntime &&
        (strcmp(prop, PropertyNames::kClasses) == 0 || strcmp(prop, PropertyNames::kThemeRole) == 0))
        applyThemeControlInRoot(instance, c);
    return r;
}

int UICornerstone_SetBool(UIInstance instance, UIControlHandle ctl, const char* prop, int value) {
    if (!instance || !ctl || !prop) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    const int r = c->setBoolProperty(prop, value);
    if (r && instance->themeRuntime && strcmp(prop, PropertyNames::kTabIndent) == 0)
        instance->themeRuntime->recordExplicitBool(c, prop, value != 0);
    return r;
}

int UICornerstone_SetEnum(UIInstance instance, UIControlHandle ctl, const char* prop, const char* value) {
    if (!instance || !ctl || !prop || !value) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    int r = c->setEnumProperty(prop, value);
    if (r && instance->themeRuntime && strcmp(prop, PropertyNames::kFont) == 0)
        instance->themeRuntime->recordExplicitString(c, prop, value);
    return r;
}

int UICornerstone_SetPtr(UIInstance instance, UIControlHandle ctl, const char* prop, void* value) {
    if (!instance || !ctl || !prop) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    // CR20261126001：item-leading-control 的 value 必须同实例（TreeView/MenuPanel/MenuItem 通用）
    if (value && strcmp(prop, PropertyNames::kTreeItemLeadingControl) == 0) {
        if (!instance->ownsControl(static_cast<Control*>(value))) return 0;
    }
    return c->setPtrProperty(prop, value);
}

int UICornerstone_GetPtr(UIInstance instance, UIControlHandle ctl, const char* prop, void** out) {
    if (!instance || !ctl || !prop || !out) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    return c->getPtrProperty(prop, *out);
}

// 控件运行时类型查询：dynamic_cast 链（具体类在前），返回 JSON "type" 小写 kebab-case。
// 新增控件类型时须在此补充分支（与 PropertyNames::kControlType* 保持一致）。
int UICornerstone_GetControlType(UIInstance instance, UIControlHandle ctl, char* out, int maxLen) {
    if (!instance || !ctl || !out || maxLen <= 0) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    // 枚举→字符串（构造时由子类设置的 m_type，O(1) 查询）
    const char* type = nullptr;
    switch (c->getControlType()) {
        case ControlType::Label:         type = PropertyNames::kControlTypeLabel; break;
        case ControlType::Button:        type = PropertyNames::kControlTypeButton; break;   // 含 image-button
        case ControlType::EditBox:       type = PropertyNames::kControlTypeEditBox; break;
        case ControlType::ComboBox:      type = PropertyNames::kControlTypeComboBox; break;
        case ControlType::TextArea:      type = PropertyNames::kControlTypeTextArea; break;
        case ControlType::CheckBox:      type = PropertyNames::kControlTypeCheckBox; break;
        case ControlType::ProgressBar:   type = PropertyNames::kControlTypeProgressBar; break;
        case ControlType::Slider:        type = PropertyNames::kControlTypeSlider; break;
        case ControlType::ScrollBar:     type = PropertyNames::kControlTypeScrollBar; break;
        case ControlType::Panel:         type = PropertyNames::kControlTypePanel; break;
        case ControlType::WinFrame:      type = PropertyNames::kControlTypeWinFrame; break;
        case ControlType::ColorPicker:   type = PropertyNames::kControlTypeColorPicker; break;
        case ControlType::Splitter:      type = PropertyNames::kControlTypeSplitter; break;
        case ControlType::TreeView:      type = PropertyNames::kControlTypeTreeView; break;
        case ControlType::NumericUpDown: type = PropertyNames::kControlTypeNumericUpDown; break;
        case ControlType::Popup:         type = PropertyNames::kControlTypePopup; break;
        case ControlType::ConfirmPopup:  type = PropertyNames::kControlTypeConfirmPopup; break;
        case ControlType::Dialog:        type = PropertyNames::kControlTypeDialog; break;
        case ControlType::MenuItem:      type = PropertyNames::kControlTypeMenuItem; break;
        case ControlType::MenuPanel:     type = PropertyNames::kControlTypeMenuPanel; break;
        case ControlType::MenuBar:       type = PropertyNames::kControlTypeMenuBar; break;
        case ControlType::Image:         type = PropertyNames::kControlTypeImage; break;
        case ControlType::Animation:     type = PropertyNames::kControlTypeAnimation; break;
        case ControlType::Shape:         type = PropertyNames::kControlTypeShape; break;
        case ControlType::ListView:      type = PropertyNames::kControlTypeListView; break;
        case ControlType::StatusBar:     type = PropertyNames::kControlTypeStatusBar; break;
        case ControlType::TabControl:    type = PropertyNames::kControlTypeTabControl; break;
        case ControlType::CodeEditor:    type = PropertyNames::kControlTypeCodeEditor; break;
        case ControlType::HandleControl: type = PropertyNames::kControlTypeHandleControl; break;
        default:                         break;
    }
    if (!type) return 0;
    strncpy_s(out, maxLen, type, _TRUNCATE);
    return 1;
}

int UICornerstone_SetCallback(UIInstance instance, UIControlHandle ctl, const char* event, UIEventCallback cb, void* userData) {
    if (!instance || !ctl || !event) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    return c->setCallbackProperty(event, reinterpret_cast<void(*)(void*, const void*, void*)>(cb), userData);
}

int UICornerstone_GetColor(UIInstance instance, UIControlHandle ctl, const char* prop, UIColor* out) {
    if (!instance || !ctl || !prop || !out) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    SColor s;
    if (!c->getColorProperty(prop, s)) return 0;
    out->r = s.redByte(); out->g = s.greenByte();
    out->b = s.blueByte(); out->a = s.alphaByte();
    return 1;
}

int UICornerstone_GetStateColor(UIInstance instance, UIControlHandle ctl, const char* prop, UIStateColor* out) {
    if (!instance || !ctl || !prop || !out) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    SColor def = SColor();
    StateColor sc{def, def, def, def};
    if (!c->getStateColorProperty(prop, sc)) return 0;
    out->normal   = { sc.getNormal().redByte(),   sc.getNormal().greenByte(),   sc.getNormal().blueByte(),   sc.getNormal().alphaByte() };
    out->hover    = { sc.getHover().redByte(),    sc.getHover().greenByte(),    sc.getHover().blueByte(),    sc.getHover().alphaByte() };
    out->pressed  = { sc.getPressed().redByte(),  sc.getPressed().greenByte(),  sc.getPressed().blueByte(),  sc.getPressed().alphaByte() };
    out->disabled = { sc.getDisabled().redByte(), sc.getDisabled().greenByte(), sc.getDisabled().blueByte(), sc.getDisabled().alphaByte() };
    return 1;
}

int UICornerstone_GetBool(UIInstance instance, UIControlHandle ctl, const char* prop, int* out) {
    if (!instance || !ctl || !prop || !out) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    return c->getBoolProperty(prop, *out);
}

int UICornerstone_GetInt(UIInstance instance, UIControlHandle ctl, const char* prop, int* out) {
    if (!instance || !ctl || !prop || !out) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    return c->getIntProperty(prop, *out);
}

int UICornerstone_GetFloat(UIInstance instance, UIControlHandle ctl, const char* prop, float* out) {
    if (!instance || !ctl || !prop || !out) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    return c->getFloatProperty(prop, *out);
}

int UICornerstone_GetString(UIInstance instance, UIControlHandle ctl, const char* prop, char* out, int cap, int* outLen) {
    if (!instance || !ctl || !prop || !outLen) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    const char* s = nullptr;
    if (!c->getStringProperty(prop, s) || !s) return 0;
    const size_t slen = strlen(s);
    if (slen >= (size_t)INT_MAX) return 0;   // P0-108：len+1 溢出保护
    const int len = (int)slen;
    *outLen = len;                            // 完整长度（空串=0，仍属成功）
    if (out && cap > 0) {
        const int n = (len < cap - 1) ? len : cap - 1;
        memcpy(out, s, (size_t)n);
        out[n] = '\0';
    }
    return 1;
}

int UICornerstone_GetEnum(UIInstance instance, UIControlHandle ctl, const char* prop, char* out, int maxLen) {
    if (!instance || !ctl || !prop || !out || maxLen <= 0) return 0;
    Control* c = validateControl(instance, ctl);
    if (!c) return 0;
    const char* s = nullptr;
    if (!c->getEnumProperty(prop, s) || !s) return 0;
    strncpy_s(out, maxLen, s, _TRUNCATE);
    return 1;
}
