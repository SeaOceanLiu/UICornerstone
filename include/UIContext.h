#ifndef UICONTEXT_H
#define UICONTEXT_H

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <queue>
#include <memory>
#include <vector>
#include <utility>
#include <mutex>
#include <thread>
#include <functional>
#include <cstdint>
#include "UICornerstoneAPI.h"
#include "SColor.h"
#include "Utility.h"

class Window;
class RenderDevice;
class InputBackend;
class TextRenderer;
class ResourceProvider;
class MainWindow;
class Bench;
class EventQueue;
class DataContext;
class FocusManager;
class Popup;
namespace ui_component_package { class ComponentPackageStore; }
class BackendManager;
class Control;
class ThemeRuntime;
class TooltipManager;
struct EmbeddedConfig;
struct EmbeddedConfigStore;
struct NestedPartStore;
namespace ShadowRenderer { class ShadowCache; }

// 实例上下文：聚合一个 UI 实例（窗口或视口）的全部状态。
// UIInstance = UIContext*（见 UICornerstoneAPI.h）。
struct UIContext {
    // ── 层级关系 ──
    UIContext* owner = nullptr;        // 拥有后端的父实例，nullptr = 自己是 owner
    bool ownsBackend = true;           // false = 共享 owner 的后端
    std::vector<UIContext*> children;  // 子视口列表（CreateViewport 注册）

    // ── Backend 资源 ──
    // 当 ownsBackend == false 时以下指针从 owner 继承
    const UIBackendCallbacks* callbacks = nullptr;
    BackendManager* backendManager = nullptr;
    Window* window = nullptr;
    RenderDevice* renderDevice = nullptr;
    InputBackend* inputBackend = nullptr;
    TextRenderer* textRenderer = nullptr;
    ResourceProvider* resourceProvider = nullptr;

    // ── 实例配置 ──
    std::string windowTitle;   // 窗口标题，空 → "UICornerstone"
    int windowWidth = 0;       // 0 → 默认 1024
    int windowHeight = 0;      // 0 → 默认 768
    uint32_t windowFlags = 0;  // 跨后端统一窗口标志（UIWindowFlags，见 Window.h）
    std::string resourceRoot;  // 资源根目录，空 → ConstDef::pathPrefix

    // ── 视口状态 ──
    bool initialized = false;
    bool quit = false;
    bool destroying = false;   // DestroyInstance 期间置位，防回调重入
    SRect viewport{0, 0, 1024, 768};
    // 视口背景色（Render 前填充视口区域；默认透明 = 不填充，透出外层 Clear 色）
    SColor viewportBackground = SColor(0, 0, 0, 0);
    // 显式基准画布（视口缩放适配基准）：0 → 跟随窗口（viewport）；>0 → SetCanvasSize 显式声明
    float canvasWidth = 0.0f;
    float canvasHeight = 0.0f;
    UIInstance activeViewport = nullptr;  // 仅 owner 使用，当前焦点视口；nullptr = 无子视口或焦点在 owner 树
    bool mouseButtonDown = false;         // P0-67：左键按下状态（子视口鼠标捕获：按下后 Move/Up 锁定 activeViewport）
    FocusManager* focusManager = nullptr;  // 每实例独立焦点管理

    // ── 原单例（由 UIContext 持有） ──
    Bench* bench = nullptr;
    MainWindow* mainWindow = nullptr;
    EventQueue* eventQueue = nullptr;
    DataContext* dataContext = nullptr;

    // ── CR20261102001/003：CSS-like 主题运行时（实例级；懒创建） ──
    std::shared_ptr<ThemeRuntime> themeRuntime;
    std::unique_ptr<ui_component_package::ComponentPackageStore> componentPackageStore; // CR20261228001
    std::thread::id uiThreadId; // CR20261228001：UI 线程约束
    std::string themeRawJson;

    // ── CR20261127004：实例级截断文本 Tooltip ──
    std::shared_ptr<TooltipManager> tooltip;

    // ── CR20261129001：根级帧号（仅根实例 Present 推进并递归同步实例树） ──
    uint64_t rootFrame = 0;

    // ── CR20261112001：实例级柔光阴影纹理缓存（懒创建；随实例销毁释放） ──
    std::shared_ptr<ShadowRenderer::ShadowCache> shadowCache;

    // ── 动作与控件查找 ──
    std::unordered_map<std::string, std::pair<UIActionCallback, void*>> actions;
    // HandleControl 实例级保留：C ABI 裸句柄场景下对象所有权在引擎（detach 移出容器不销毁，
    // 设计器可对同一句柄反复 attach/detach）。随实例销毁级联释放。
    std::vector<std::shared_ptr<class Control>> handleControls;
    std::unordered_map<std::string, UIControlHandle> controlsById;

    // ── 窗口 resize 用户回调（运行期窗口 API，§21）──
    UIWindowResizeCallback windowResizeCb = nullptr;
    void* windowResizeCbUserData = nullptr;
    // P0-100：OS 文件/文本拖放回调（ProcessEvents 泵内分发；ctl=nullptr）
    UIEventCallback dropFileCb = nullptr;
    void* dropFileCbUserData = nullptr;

    // ── 注入事件队列 ──
    // 跨线程（scheduleAutoQuit 的定时线程 → UICornerstone_PushUIEvent）与
    // 主线程（帧循环消费）访问，必须互斥保护。
    // P0-101：条目携带 DROP_FILE 路径深拷贝（指针式载荷 push 后源串即可释放）。
    struct QueuedUIEvent {
        UIEvent ev;
        std::string dropPath;
    };
    mutable std::mutex queuedEventsMutex;
    std::queue<QueuedUIEvent> queuedEvents;

    // P0-103：菜单点击回调延迟一帧队列——MenuItem 点击时入队（闭包持 sender 保活），
    // 下一次 ProcessEvents 起始统一 flush（上一帧已 Render/Present → 模态对话框不遮挡菜单关闭呈现）
    std::vector<std::function<void()>> deferredClicks;

    // ── 弹窗 / 菜单生命周期池 ──
    std::vector<std::shared_ptr<Popup>> popupPool;
    std::vector<std::shared_ptr<Control>> menuPool;
    std::vector<std::weak_ptr<Control>> auxiliaryOwnedControls;
    // CR20261211001：布局创建的 Popup 子类与顶层布局根分开保活；reload 只清这两个池
    std::vector<std::shared_ptr<Popup>> layoutPopupPool;
    std::vector<std::shared_ptr<Control>> layoutRootPool;

    // ── 容器子控件摘除保活池（P0-50 RemoveChild）：摘除不销毁，可反复 attach/detach；
    //     AddChildControl/DestroyControl 联动 Take；随实例销毁级联释放 ──
    std::vector<std::shared_ptr<Control>> detachedControls;
    void* dragState = nullptr;   // P0-94：通用拖拽状态（owner 持有；惰性创建/销毁）

    // ── 实例内字符串缓冲（GetControlId 输出） ──
    std::string strBuf;

    // ── 调试标识 ──
    uint32_t instanceId = 0;
    std::string debugLabel;

    // ── 调试鼠标注入（仅 _DEBUG 有效，无人值守测试驱动 hover 状态） ──
    // SetMousePosition 置位后，本实例控件树的 hover 判定用注入坐标替代
    // Window::getMousePosition（真实鼠标位置在无头测试中不可控）。
    // 注入坐标为窗口坐标系下的绝对坐标，与 getDrawRect 判定一致。
    bool debugMouseOverride = false;
    float debugMouseX = 0.0f;
    float debugMouseY = 0.0f;

    // ── 生命周期（全有或全无） ──
    UIContext();    // CR20261203005：pimpl 构造/析构定义在 .cpp
    ~UIContext();   // CR20261203005：EmbeddedConfigStore 不透明，析构必须在 .cpp
    bool initialize();
    void destroy();

    // ── CR20261203005：内嵌部件配置注册/回放/清理 ──
    void registerEmbeddedConfig(Control* host,
                                const std::shared_ptr<const EmbeddedConfig>& config);
    // CR20261230002：未挂树惰性内部控件（如 ComboBox popup/scrollbar）弱引用归属登记
    void registerAuxiliaryControl(const std::shared_ptr<Control>& ctl);
    void applyEmbeddedConfigs(Control* host);
    // CR20261211003：组件实例 parts 解析期目标已由 parser 解析，显式应用一次。
    bool applyEmbeddedConfigTo(Control* host,
                               const std::shared_ptr<const EmbeddedConfig>& config,
                               Control* target);
    void removeEmbeddedConfigs(Control* host);

    // CR20261213002：嵌套组件 parts 运行期重放（pimpl）
    uint64_t allocateNestedRootKey();
    void beginNestedPartBuild();
    void abortNestedPartBuild();
    void commitNestedPartBuild();
    void releaseNestedPartActive();
    void registerNestedComponentRoot(uint64_t rootKey, const std::string& instanceId,
                                     const std::string& componentName,
                                     const std::shared_ptr<Control>& root,
                                     uint64_t parentRootKey, uint64_t outerRootKey);
    void stageNestedPartEntry(uint64_t outerRootKey, const std::string& canonicalPath,
                              const std::string& targetId,
                              const std::shared_ptr<const EmbeddedConfig>& config);
    void markNestedPartDirty(uint64_t rootKey);
    void onControlCreated(Control* ctl);
    void onControlDestroyed(Control* ctl);
    void onControlAttached(Control* ctl);
    void onControlDetached(Control* ctl);
    void onControlIdChanged(Control* ctl, const std::string& oldId,
                            const std::string& newId);
    void flushNestedPartReapply(bool force = false);
    // CR20261213002：测试探针（不进入 CABI）
    void setNestedPartAutoFlush(bool enabled);
    std::string nestedPartDebugSnapshot() const;
    // CR20261213002：已由 v4 校验的 nested leaf 直接 apply（targetId 已解析）。
    bool applyNestedPartConfig(Control* host, const std::shared_ptr<const EmbeddedConfig>& config,
                               Control* target);

    // ── 最近实例解析（浮层控件无 parent 归属时的兜底） ──
    static UIContext* getLastInstance() { return s_lastInstance; }
    static void setLastInstance(UIContext* ctx) { s_lastInstance = ctx; }

    // ── 实例活跃注册表（析构守卫） ──
    // 静态/全局残留控件（shared_ptr 逃逸控件树）在进程退出阶段析构时，
    // 其 m_context 可能已随 DestroyInstance 释放（悬垂）。析构路径中的
    // 上下文访问（如 unregisterControl）必须通过 isActive 确认实例仍存活。
    // 实现用堆分配容器（永不析构）：跨编译单元的静态析构顺序无保证，
    // 若容器先于残留控件析构，查询即访问已销毁对象。
    static void registerActive(UIContext* ctx);
    static void unregisterActive(UIContext* ctx);
    static bool isActive(UIContext* ctx);
    // CR20261126001：句柄归属检查（bench/popupPool/menuPool/detachedControls/handleControls）。
    // 无断言；供 C ABI、MenuItem 属性层共用，避免非法句柄崩溃。
    bool ownsControl(Control* target) const;
    // CR20261211001：先 popup 后 root；不触发 close 回调；清理旧布局 id
    void detachLayoutPopup(const std::shared_ptr<Popup>& popup);
    void detachLayoutRoot(const std::shared_ptr<Control>& root);
    // CR20261211001：递归识别控件 contextMenu 属性创建的内嵌菜单
    void detachEmbeddedContextMenus(Control* root);
    void releaseLayout();

private:
    static UIContext* s_lastInstance;
    static std::unordered_set<UIContext*>& activeContexts();
    // CR20261203005：内嵌配置存储（pimpl；UIContext.h 不引入 json）
    std::unique_ptr<EmbeddedConfigStore> embeddedConfigStore;
    std::unique_ptr<NestedPartStore> nestedPartStore;
};

// 日志辅助：实例标签前缀 + 级别（I=Info / W=Warn / E=Error）
// Debug 构建：三个级别全部输出；
// Release 构建：INFO 编译为 no-op（发布版不刷信息日志），WARN/ERROR 保留（错误仍需可见）。
// UI_LOG 为 UI_LOGI 的兼容别名（历史调用不受影响）。
#ifdef _DEBUG
#define UI_LOGP(instance, fmt, ...) \
    do { \
        if ((instance) && !(instance)->debugLabel.empty()) { \
            printf("[%s] " fmt "\n", (instance)->debugLabel.c_str(), ##__VA_ARGS__); \
        } \
    } while (0)
#define UI_LOG(instance, fmt, ...)  UI_LOGP(instance, "[INFO] "  fmt, ##__VA_ARGS__)
#define UI_LOGI(instance, fmt, ...) UI_LOGP(instance, "[INFO] "  fmt, ##__VA_ARGS__)
#define UI_LOGW(instance, fmt, ...) UI_LOGP(instance, "[WARN] "  fmt, ##__VA_ARGS__)
#define UI_LOGE(instance, fmt, ...) UI_LOGP(instance, "[ERROR] " fmt, ##__VA_ARGS__)
#else
#define UI_LOG(instance, fmt, ...)  ((void)0)
#define UI_LOGI(instance, fmt, ...) ((void)0)
#define UI_LOGW(instance, fmt, ...) \
    do { \
        if ((instance) && !(instance)->debugLabel.empty()) { \
            printf("[%s] [WARN] " fmt "\n", (instance)->debugLabel.c_str(), ##__VA_ARGS__); \
        } \
    } while (0)
#define UI_LOGE(instance, fmt, ...) \
    do { \
        if ((instance) && !(instance)->debugLabel.empty()) { \
            printf("[%s] [ERROR] " fmt "\n", (instance)->debugLabel.c_str(), ##__VA_ARGS__); \
        } \
    } while (0)
#endif

#endif // UICONTEXT_H
