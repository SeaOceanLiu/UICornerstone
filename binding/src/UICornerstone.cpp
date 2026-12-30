// UICornerstone C++ Binding — 主类实现
// 许可证 MIT。仅调用 C ABI（经动态 API 层函数指针），不引用核心库内部头。
#include "UICornerstone.h"
#include "Control.h"
#include "Event.h"
#include "Impl.h"
#include "DynamicApi.h"
#include "UIEventFactory.h"   // UICornerstone::Input::* 内联定义

#include <chrono>
#include <algorithm>
#include <cstring>

// 仅需 kernel32 的 FreeLibrary（HMODULE 即 void*），不引入 windows.h，
// 避免其 UNICODE 条件宏（CreateDialog→CreateDialogA/W 等）污染 API 符号。
extern "C" int __stdcall FreeLibrary(void* hLibModule);

namespace UICornerstone {

// ============================================================
// 帧时钟（跨平台）
// ============================================================
namespace {

uint64_t nowMillis() {
    auto t = std::chrono::steady_clock::now().time_since_epoch();
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(t).count();
}

// 内存资源注册表的懒创建 + 挂载（首次 Register/Adopt 时生效）
bool ensureMemoryProvider(Impl* impl) {
    if (impl->memoryProvider) return true;
    if (!impl->callbacks || !impl->callbacks->createMemoryResourceProvider) return false;
    impl->memoryProvider = impl->callbacks->createMemoryResourceProvider();
    if (!impl->memoryProvider) return false;
    if (impl->instance && impl->callbacks->setResourceProvider)
        impl->callbacks->setResourceProvider(impl->instance, impl->memoryProvider);
    return true;
}

void releaseMemoryProvider(Impl* impl) {
    if (impl->callbacks && impl->callbacks->destroyResourceProvider && impl->memoryProvider) {
        impl->callbacks->destroyResourceProvider(impl->memoryProvider);
    }
    impl->memoryProvider = nullptr;
}

// std::function 无法直接作 C 函数指针：全局 trampoline（rawPtr 唯一，进程内单线程用例）
std::unordered_map<const void*, std::function<void(void*)>> g_adoptFreeFns;
void adoptFreeTrampoline(void* p) {
    auto it = g_adoptFreeFns.find(p);
    if (it == g_adoptFreeFns.end()) return;
    auto fn = std::move(it->second);
    g_adoptFreeFns.erase(it);
    fn(p);
}

} // namespace

// ============================================================
// 生命周期
// ============================================================
UICornerstone::UICornerstone(UIInstance instance, bool ownsInstance)
    : m_impl(new Impl())
{
    m_impl->instance = instance;
    m_impl->ownsInstance = ownsInstance;
    m_impl->initialized = (instance != nullptr);
    m_impl->resourceRoot = m_impl->config.resourceRoot;
}

UICornerstone::~UICornerstone() {
    if (m_impl && m_impl->ownsInstance && m_impl->instance)
        Dyn::API().fnDestroyInstance(m_impl->instance);
    if (m_impl) releaseMemoryProvider(m_impl.get());
    if (m_impl && m_impl->dllHandle) {   // 后端 DLL 句柄（实例级生命周期）
#ifdef _WIN32
        FreeLibrary(m_impl->dllHandle);
#endif
        m_impl->dllHandle = nullptr;
    }
}

UIInstance UICornerstone::Handle() const { return m_impl ? m_impl->instance : nullptr; }

std::unique_ptr<UICornerstone> UICornerstone::Create(const Config& config) {
    if (config.backend.empty()) return nullptr;

    // 纯动态加载模式：核心 DLL + 后端 DLL 全部经 LoadLibrary 显式加载
    // 核心 DLL：coreLibraryDir 非空 → 目录 + "UICornerstone.dll"；空 → 系统搜索（exe 同目录）
    std::string coreDll = config.coreLibraryDir.empty()
        ? std::string("UICornerstone.dll")
        : (config.coreLibraryDir + "/UICornerstone.dll");
    if (!Dyn::LoadCore(coreDll.c_str())) return nullptr;

    UIInstanceConfig cfg = UI_INSTANCE_CONFIG_DEFAULT;
    cfg.resourceRoot  = config.resourceRoot.c_str();
    cfg.windowTitle   = config.windowTitle.c_str();
    cfg.windowWidth   = config.windowWidth;
    cfg.windowHeight  = config.windowHeight;
    cfg.windowFlags   = config.windowFlags;

    // 后端插件 DLL：backendSearchPath 非空 → 指定路径；否则系统搜索（exe 同目录）
    auto [callbacks, h] = Dyn::LoadBackend(config.backendSearchPath, config.backend);
    if (!callbacks) return nullptr;

    UIInstance instance = Dyn::API().fnCreateInstance(callbacks, &cfg);
    if (!instance) {
#ifdef _WIN32
        FreeLibrary(h);
#endif
        return nullptr;
    }

    auto ui = std::unique_ptr<UICornerstone>(new UICornerstone(instance, true));
    ui->m_impl->config = config;
    ui->m_impl->resourceRoot = config.resourceRoot;
    ui->m_impl->callbacks = callbacks;
    ui->m_impl->dllHandle = h;
    return ui;
}

std::unique_ptr<UICornerstone> UICornerstone::Create(const UIBackendCallbacks* callbacks,
                                                     const Config& config) {
    if (!callbacks) return nullptr;
    std::string coreDll = config.coreLibraryDir.empty()
        ? std::string("UICornerstone.dll")
        : (config.coreLibraryDir + "/UICornerstone.dll");
    if (!Dyn::LoadCore(coreDll.c_str())) return nullptr;

    UIInstanceConfig cfg = UI_INSTANCE_CONFIG_DEFAULT;
    cfg.resourceRoot  = config.resourceRoot.c_str();
    cfg.windowTitle   = config.windowTitle.c_str();
    cfg.windowWidth   = config.windowWidth;
    cfg.windowHeight  = config.windowHeight;
    cfg.windowFlags   = config.windowFlags;

    UIInstance instance = Dyn::API().fnCreateInstance(callbacks, &cfg);
    if (!instance) return nullptr;

    auto ui = std::unique_ptr<UICornerstone>(new UICornerstone(instance, true));
    ui->m_impl->config = config;
    ui->m_impl->resourceRoot = config.resourceRoot;
    ui->m_impl->callbacks = callbacks;
    return ui;
}

std::unique_ptr<UICornerstone> UICornerstone::CreateViewport(float x, float y, float w, float h) {
    if (!m_impl->instance) return nullptr;
    UIRect rect{x, y, w, h};
    UIInstance vp = Dyn::API().fnCreateViewport(m_impl->instance, rect);
    if (!vp) return nullptr;
    // 视口共享 owner 后端：析构时不 DestroyInstance（owner 级联销毁）
    auto ui = std::unique_ptr<UICornerstone>(new UICornerstone(vp, false));
    ui->m_impl->config = m_impl->config;
    ui->m_impl->resourceRoot = m_impl->resourceRoot;
    return ui;
}

// ============================================================
// 双模式循环
// ============================================================
int UICornerstone::Run(FrameCallback update, RenderCallback onRender) {
    if (!m_impl->initialized) return 1;

    uint64_t lastTicks = nowMillis();
    while (!IsQuitRequested()) {
        ProcessEvents();

        uint64_t now = nowMillis();
        double dt = (now - lastTicks) / 1000.0;
        lastTicks = now;
        dt = std::min(dt, 0.1);   // 防止长时间挂起后的 dt 暴增

        Update(dt);
        if (update) update(dt);

        Clear();
        Render();
        if (onRender) onRender();
        Present();
    }
    Shutdown();
    return 0;
}

bool UICornerstone::ProcessEvents() { return m_impl->instance ? (Dyn::API().fnProcessEvents(m_impl->instance) != 0) : false; }
void UICornerstone::Update(double deltaTime) { if (m_impl->instance) Dyn::API().fnUpdate(m_impl->instance, deltaTime); }
void UICornerstone::RenderOverlays() {
    if (m_impl->instance && Dyn::API().fnRenderOverlays)
        Dyn::API().fnRenderOverlays(m_impl->instance);
}
void UICornerstone::Render() { if (m_impl->instance) Dyn::API().fnRender(m_impl->instance); }
void UICornerstone::Clear() { if (m_impl->instance) Dyn::API().fnClear(m_impl->instance); }
void UICornerstone::Present() { if (m_impl->instance) Dyn::API().fnPresent(m_impl->instance); }
bool UICornerstone::IsQuitRequested() const { return m_impl->instance && Dyn::API().fnIsQuitRequested(m_impl->instance); }
uint32_t UICornerstone::GetBackendCapabilities() const {
    return m_impl->instance && Dyn::API().fnGetBackendCapabilities
        ? Dyn::API().fnGetBackendCapabilities(m_impl->instance) : 0;
}

// ============================================================
// 运行期窗口 API
// ============================================================
bool UICornerstone::GetWindowSize(float& w, float& h) const {
    w = 0.0f; h = 0.0f;
    if (!m_impl->instance || !Dyn::API().fnGetWindowSize) return false;
    return Dyn::API().fnGetWindowSize(m_impl->instance, &w, &h) != 0;
}

bool UICornerstone::SetWindowSize(float w, float h) {
    if (!m_impl->instance || !Dyn::API().fnSetWindowSize) return false;
    return Dyn::API().fnSetWindowSize(m_impl->instance, w, h) != 0;
}

void* UICornerstone::GetNativeWindowHandle() const {
    if (!m_impl->instance || !Dyn::API().fnGetNativeWindowHandle) return nullptr;
    return Dyn::API().fnGetNativeWindowHandle(m_impl->instance);
}

bool UICornerstone::SetWindowVisible(bool visible) {
    if (!m_impl->instance || !Dyn::API().fnSetWindowVisible) return false;
    return Dyn::API().fnSetWindowVisible(m_impl->instance, visible ? 1 : 0) != 0;
}

bool UICornerstone::IsWindowVisible() const {
    if (!m_impl->instance || !Dyn::API().fnGetWindowVisible) return false;
    int visible = 0;
    return Dyn::API().fnGetWindowVisible(m_impl->instance, &visible) != 0 && visible != 0;
}

bool UICornerstone::SetWindowAlwaysOnTop(bool onTop) {
    if (!m_impl->instance || !Dyn::API().fnSetWindowAlwaysOnTop) return false;
    return Dyn::API().fnSetWindowAlwaysOnTop(m_impl->instance, onTop ? 1 : 0) != 0;
}
bool UICornerstone::IsWindowAlwaysOnTop() const {
    if (!m_impl->instance || !Dyn::API().fnGetWindowAlwaysOnTop) return false;
    int onTop = 0;
    return Dyn::API().fnGetWindowAlwaysOnTop(m_impl->instance, &onTop) != 0 && onTop != 0;
}
bool UICornerstone::SetWindowForeground() {
    if (!m_impl->instance || !Dyn::API().fnSetWindowForeground) return false;
    return Dyn::API().fnSetWindowForeground(m_impl->instance) != 0;
}

static void WindowResizeThunk(int width, int height, void* userData) {
    auto* cb = static_cast<UICornerstone::WindowResizeCallback*>(userData);
    if (cb) (*cb)(width, height);
}

void UICornerstone::SetWindowResizeCallback(WindowResizeCallback callback) {
    if (!m_impl->instance || !Dyn::API().fnSetWindowResizeCallback) return;
    if (callback) {
        m_impl->windowResize = std::make_shared<WindowResizeCallback>(std::move(callback));
        Dyn::API().fnSetWindowResizeCallback(
            m_impl->instance, &WindowResizeThunk, m_impl->windowResize.get());
    } else {
        m_impl->windowResize = nullptr;
        Dyn::API().fnSetWindowResizeCallback(m_impl->instance, nullptr, nullptr);
    }
}

// P0-100：OS 文件/文本拖放回调
static void DropFileThunk(UIControlHandle, const UIEventData* ev, void* userData) {
    auto* cb = static_cast<UICornerstone::DropFileCallback*>(userData);
    if (!cb || !ev || !ev->data.dropFile.path) return;
    (*cb)(ev->data.dropFile.path, ev->data.dropFile.x, ev->data.dropFile.y,
          ev->data.dropFile.isText);
}

void UICornerstone::SetDropFileCallback(DropFileCallback callback) {
    if (!m_impl->instance || !Dyn::API().fnSetDropFileCallback) return;
    if (callback) {
        m_impl->dropFileCb = std::make_shared<DropFileCallback>(std::move(callback));
        Dyn::API().fnSetDropFileCallback(
            m_impl->instance, &DropFileThunk, m_impl->dropFileCb.get());
    } else {
        m_impl->dropFileCb = nullptr;
        Dyn::API().fnSetDropFileCallback(m_impl->instance, nullptr, nullptr);
    }
}

void UICornerstone::Shutdown() {
    if (m_impl->instance) {
        if (m_impl->ownsInstance) Dyn::API().fnDestroyInstance(m_impl->instance);
        m_impl->instance = nullptr;
        m_impl->initialized = false;
    }
}

// ============================================================
// 资源路径
// ============================================================
void UICornerstone::SetResourceRoot(const std::string& path) { m_impl->resourceRoot = path; }
std::string UICornerstone::GetResourceRoot() const { return m_impl->resourceRoot; }
std::string UICornerstone::ResolveResource(const std::string& relativePath) const {
    return m_impl->resourceRoot + "/" + relativePath;
}

bool UICornerstone::RegisterResource(const std::string& name, const void* data, size_t len) {
    if (!m_impl || !m_impl->instance || name.empty() || !data || len == 0) return false;
    if (!ensureMemoryProvider(m_impl.get())) return false;
    return m_impl->callbacks->memoryProviderRegister(m_impl->memoryProvider, name.c_str(),
                                                     data, (int)len) != 0;
}

bool UICornerstone::AdoptResource(const std::string& name, void* data, size_t len,
                                  std::function<void(void*)> freeFn) {
    if (!m_impl || !m_impl->instance || name.empty() || !data || len == 0) return false;
    if (!ensureMemoryProvider(m_impl.get())) return false;
    if (freeFn) g_adoptFreeFns[data] = std::move(freeFn);
    int rc = m_impl->callbacks->memoryProviderAdopt(m_impl->memoryProvider, name.c_str(),
                                                    data, (int)len,
                                                    g_adoptFreeFns.count(data) ? &adoptFreeTrampoline : nullptr);
    if (!rc) g_adoptFreeFns.erase(data);
    return rc != 0;
}

// ============================================================
// 布局
// ============================================================
bool UICornerstone::LoadLayout(const std::string& jsonContent) {
    return m_impl->instance && Dyn::API().fnLoadLayout(m_impl->instance, jsonContent.c_str()) != 0;
}
bool UICornerstone::LoadLayoutFromFile(const std::string& filePath) {
    return m_impl->instance && Dyn::API().fnLoadLayoutFromFile(m_impl->instance, filePath.c_str()) != 0;
}

namespace {
ComponentOperationResult componentResultError(int code, const std::string& message) {
    ComponentOperationResult r;
    r.ok = false;
    r.errorCode = code;
    ComponentDiagnostic d;
    d.severity = UI_COMPONENT_DIAG_ERROR;
    d.code = code;
    d.path.clear();
    d.message = message;
    r.diagnostics.push_back(std::move(d));
    return r;
}

std::string componentApiMissingSymbol(const Dyn::Api& a) {
    if (!a.fnLoadComponentPackage) return "UICornerstone_LoadComponentPackage";
    if (!a.fnLoadComponentPackageFromFile) return "UICornerstone_LoadComponentPackageFromFile";
    if (!a.fnBindComponentMap) return "UICornerstone_BindComponentMap";
    if (!a.fnBindComponentMapFromFile) return "UICornerstone_BindComponentMapFromFile";
    if (!a.fnFreeComponentResult) return "UICornerstone_FreeComponentResult";
    if (!a.fnComponentResult_GetStatus) return "UICornerstone_ComponentResult_GetStatus";
    if (!a.fnComponentResult_GetErrorCode) return "UICornerstone_ComponentResult_GetErrorCode";
    if (!a.fnComponentResult_GetIdempotent) return "UICornerstone_ComponentResult_GetIdempotent";
    if (!a.fnComponentResult_GetString) return "UICornerstone_ComponentResult_GetString";
    if (!a.fnComponentResult_GetBindingCount) return "UICornerstone_ComponentResult_GetBindingCount";
    if (!a.fnComponentResult_GetBinding) return "UICornerstone_ComponentResult_GetBinding";
    if (!a.fnComponentResult_GetDiagnosticCount) return "UICornerstone_ComponentResult_GetDiagnosticCount";
    if (!a.fnComponentResult_GetDiagnostic) return "UICornerstone_ComponentResult_GetDiagnostic";
    return std::string();
}

ComponentOperationResult finishComponentResult(UIComponentResultHandle h, const Dyn::Api& a) {
    if (!h) return componentResultError(UI_COMPONENT_ERR_INTERNAL, "component result allocation failed");
    ComponentOperationResult r;
    try {
        r.ok = a.fnComponentResult_GetStatus(h) != 0;
        r.errorCode = a.fnComponentResult_GetErrorCode(h);
        r.idempotent = a.fnComponentResult_GetIdempotent(h) != 0;
        const char* ps = a.fnComponentResult_GetString(h, UI_COMPONENT_RESULT_PACKAGE);
        const char* pv = a.fnComponentResult_GetString(h, UI_COMPONENT_RESULT_PACKAGE_VERSION);
        const char* hh = a.fnComponentResult_GetString(h, UI_COMPONENT_RESULT_CONTENT_HASH);
        r.package = ps ? ps : "";
        r.packageVersion = pv ? pv : "";
        r.contentHash = hh ? hh : "";
        const int bc = a.fnComponentResult_GetBindingCount(h);
        for (int i = 0; i < bc; ++i) {
            const UIComponentBindingInfo* b = a.fnComponentResult_GetBinding(h, i);
            if (!b) continue;
            ComponentBindingInfo cb;
            cb.package = b->package ? b->package : "";
            cb.packageVersion = b->packageVersion ? b->packageVersion : "";
            cb.sourceName = b->sourceName ? b->sourceName : "";
            cb.targetName = b->targetName ? b->targetName : "";
            cb.isDefault = b->isDefault != 0;
            r.bindings.push_back(std::move(cb));
        }
        const int dc = a.fnComponentResult_GetDiagnosticCount(h);
        for (int i = 0; i < dc; ++i) {
            const UIComponentDiagnostic* d = a.fnComponentResult_GetDiagnostic(h, i);
            if (!d) continue;
            ComponentDiagnostic cd;
            cd.severity = d->severity;
            cd.code = d->code;
            cd.path = d->path ? d->path : "";
            cd.message = d->message ? d->message : "";
            r.diagnostics.push_back(std::move(cd));
        }
    } catch (...) {
        a.fnFreeComponentResult(h);
        return componentResultError(UI_COMPONENT_ERR_INTERNAL, "component result copy failed");
    }
    a.fnFreeComponentResult(h);
    return r;
}
} // namespace

ComponentOperationResult UICornerstone::LoadComponentPackage(
    const std::string& packageJson, const std::string& packageIdOverride,
    const std::string& packageVersionOverride) {
    if (!m_impl || !m_impl->instance)
        return componentResultError(UI_COMPONENT_ERR_INVALID_ARGUMENT, "invalid instance");
    const auto& a = Dyn::API();
    const std::string missingSymbol = componentApiMissingSymbol(a);
    if (!missingSymbol.empty())
        return componentResultError(UI_COMPONENT_ERR_UNSUPPORTED_API,
                                    "component package API not available: missing " + missingSymbol);
    UIComponentResultHandle h = a.fnLoadComponentPackage(
        m_impl->instance, packageJson.c_str(),
        packageIdOverride.empty() ? nullptr : packageIdOverride.c_str(),
        packageVersionOverride.empty() ? nullptr : packageVersionOverride.c_str());
    return finishComponentResult(h, a);
}

ComponentOperationResult UICornerstone::LoadComponentPackageFromFile(
    const std::string& filePath, const std::string& packageIdOverride,
    const std::string& packageVersionOverride) {
    if (!m_impl || !m_impl->instance)
        return componentResultError(UI_COMPONENT_ERR_INVALID_ARGUMENT, "invalid instance");
    const auto& a = Dyn::API();
    const std::string missingSymbol = componentApiMissingSymbol(a);
    if (!missingSymbol.empty())
        return componentResultError(UI_COMPONENT_ERR_UNSUPPORTED_API,
                                    "component package API not available: missing " + missingSymbol);
    UIComponentResultHandle h = a.fnLoadComponentPackageFromFile(
        m_impl->instance, filePath.c_str(),
        packageIdOverride.empty() ? nullptr : packageIdOverride.c_str(),
        packageVersionOverride.empty() ? nullptr : packageVersionOverride.c_str());
    return finishComponentResult(h, a);
}

ComponentOperationResult UICornerstone::BindComponentMap(
    const std::string& mapJson) {
    if (!m_impl || !m_impl->instance)
        return componentResultError(UI_COMPONENT_ERR_INVALID_ARGUMENT, "invalid instance");
    const auto& a = Dyn::API();
    const std::string missingSymbol = componentApiMissingSymbol(a);
    if (!missingSymbol.empty())
        return componentResultError(UI_COMPONENT_ERR_UNSUPPORTED_API,
                                    "component package API not available: missing " + missingSymbol);
    UIComponentResultHandle h = a.fnBindComponentMap(m_impl->instance, mapJson.c_str());
    return finishComponentResult(h, a);
}

ComponentOperationResult UICornerstone::BindComponentMapFromFile(
    const std::string& filePath) {
    if (!m_impl || !m_impl->instance)
        return componentResultError(UI_COMPONENT_ERR_INVALID_ARGUMENT, "invalid instance");
    const auto& a = Dyn::API();
    const std::string missingSymbol = componentApiMissingSymbol(a);
    if (!missingSymbol.empty())
        return componentResultError(UI_COMPONENT_ERR_UNSUPPORTED_API,
                                    "component package API not available: missing " + missingSymbol);
    UIComponentResultHandle h = a.fnBindComponentMapFromFile(m_impl->instance, filePath.c_str());
    return finishComponentResult(h, a);
}
bool UICornerstone::ApplyTheme(const std::string& themeJson) {
    return m_impl->instance && Dyn::API().fnApplyTheme && Dyn::API().fnApplyTheme(m_impl->instance, themeJson.c_str()) != 0;
}
bool UICornerstone::SetThemeVariant(const std::string& name) {
    return m_impl->instance && Dyn::API().fnSetThemeVariant && Dyn::API().fnSetThemeVariant(m_impl->instance, name.c_str()) != 0;
}
std::string UICornerstone::GetThemeVariant() const {
    if (!m_impl->instance || !Dyn::API().fnGetThemeVariant) return "";
    char buf[128] = {0}; int n = 0;
    Dyn::API().fnGetThemeVariant(m_impl->instance, buf, sizeof(buf), &n);
    return std::string(buf);
}
std::string UICornerstone::GetActiveMedia() const {
    if (!m_impl->instance || !Dyn::API().fnGetActiveMedia) return "";
    char buf[512] = {0}; int n = 0;
    Dyn::API().fnGetActiveMedia(m_impl->instance, buf, sizeof(buf), &n);
    return std::string(buf);
}
bool UICornerstone::RefreshResponsiveTheme(float viewportWidth, float viewportHeight) {
    return m_impl->instance && Dyn::API().fnRefreshResponsiveTheme &&
           Dyn::API().fnRefreshResponsiveTheme(m_impl->instance, viewportWidth, viewportHeight) != 0;
}
bool UICornerstone::ClearThemeOverrides(Control& ctl) {
    return m_impl->instance && ctl.IsValid() && Dyn::API().fnClearThemeOverrides &&
           Dyn::API().fnClearThemeOverrides(m_impl->instance, ctl.Handle()) != 0;
}
Control UICornerstone::FindControl(const std::string& id) {
    if (!m_impl->instance) return Control();
    return MakeControl(Dyn::API().fnFindControl(m_impl->instance, id.c_str()));
}

bool UICornerstone::SetControlId(Control ctl, const std::string& id) {
    if (!m_impl->instance) return false;
    UIControlHandle h = ctl.IsValid() ? ctl.Handle() : nullptr;
    if (!h) return false;
    return Dyn::API().fnSetControlId(m_impl->instance, h, id.c_str()) != 0;
}

Control UICornerstone::FromHandle(UIControlHandle handle) {
    if (!m_impl->instance) return Control();
    return MakeControl(handle);
}

int UICornerstone::DebugValidateHandle(Control& ctl) {
    if (!m_impl || !m_impl->instance || !Dyn::API().fnDebug_ValidateHandle) return 0;
    return Dyn::API().fnDebug_ValidateHandle(m_impl->instance, ctl.Handle());
}

Control UICornerstone::Root() {
    if (!m_impl->instance || !Dyn::API().fnGetRoot) return Control();
    return MakeControl(Dyn::API().fnGetRoot(m_impl->instance));
}

// ============================================================
// Control 生命周期注册
// ============================================================
Control UICornerstone::MakeControl(UIControlHandle h) {
    return MakeControlWithInstance(m_impl->instance, h);
}

Control UICornerstone::MakeControlWithInstance(UIInstance actualInstance, UIControlHandle h) {
    if (!h || !actualInstance) return Control();
    auto it = m_impl->liveControls.find(h);
    if (it != m_impl->liveControls.end()) {
        auto existing = it->second.lock();
        if (existing && existing->instance == actualInstance && existing->alive)
            return Control(std::move(existing));      // 正常存活缓存：保持共享状态/T10 兼容
        const bool staleOrExpired = !existing || !existing->alive;
        m_impl->liveControls.erase(it);
        if (staleOrExpired) {
            auto& api = Dyn::API();
            // 若旧句柄当前不再属于实例（未被新控件复用），返回无效 Control，避免复活死句柄
            if (api.fnDebug_ValidateHandle && api.fnDebug_ValidateHandle(actualInstance, h) == 0)
                return Control();
            // 注意：此处不清 callbackUserData——weak 过期不等于控件已销毁；
            // 回调槽统一由 Control::Destroy 按 (instance,handle) 清理（见设计 §4.3）
        }
        // existing 存活但 instance 不同：保留既有替换语义（T10 GetFocusedEditInfo 等）
    }
    auto state = std::make_shared<ControlState>();
    state->instance = actualInstance;
    state->handle = h;
    state->ownerImpl = m_impl.get();
    m_impl->liveControls[h] = state;
    return Control(std::move(state));
}

EditHistoryState::~EditHistoryState() { Reset(); }
EditHistoryState::EditHistoryState(EditHistoryState&& other) noexcept : m_handle(other.m_handle) {
    other.m_handle = nullptr;
}
EditHistoryState& EditHistoryState::operator=(EditHistoryState&& other) noexcept {
    if (this != &other) {
        Reset();
        m_handle = other.m_handle;
        other.m_handle = nullptr;
    }
    return *this;
}
bool EditHistoryState::IsValid() const noexcept { return m_handle != nullptr; }
void EditHistoryState::Reset() noexcept {
    if (m_handle) {
        auto& api = Dyn::API();
        if (api.fnEditBoxDestroyHistoryState) api.fnEditBoxDestroyHistoryState(m_handle);
        m_handle = nullptr;
    }
}

// ============================================================
// 控件工厂
// ============================================================
#define UI_FACTORY(name, argdecl, ...) \
    Control UICornerstone::name argdecl { \
        if (!m_impl->instance) return Control(); \
        return MakeControl(Dyn::API().fn##name(m_impl->instance, __VA_ARGS__)); \
    }

UI_FACTORY(CreateButton,
    (const std::string& text, float x, float y, float w, float h, float xScale, float yScale),
    text.c_str(), x, y, w, h, xScale, yScale)
UI_FACTORY(CreateLabel,
    (const std::string& text, float fontSize, float x, float y, float w, float h, float xScale, float yScale),
    text.c_str(), fontSize, x, y, w, h, xScale, yScale)
UI_FACTORY(CreateCheckBox,
    (const std::string& text, float x, float y, float w, float h, float xScale, float yScale),
    text.c_str(), x, y, w, h, xScale, yScale)
UI_FACTORY(CreateEditBox,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
UI_FACTORY(CreateProgressBar,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
UI_FACTORY(CreateSlider,
    (float x, float y, float w, float h, float min, float max, float value, float xScale, float yScale),
    x, y, w, h, min, max, value, xScale, yScale)
// ── 容器子控件挂载（P0-50）──
Control UICornerstone::AddChild(Control& parent, Control& child) {
    if (m_impl->instance && parent.IsValid() && child.IsValid())
        Dyn::API().fnAddChildControl(m_impl->instance, parent.Handle(), child.Handle());
    return child;
}
bool UICornerstone::RemoveChild(Control& parent, Control& child) {
    if (!m_impl->instance || !parent.IsValid() || !child.IsValid()) return false;
    if (!Dyn::API().fnRemoveChild) return false;
    return Dyn::API().fnRemoveChild(m_impl->instance, parent.Handle(), child.Handle()) != 0;
}

UI_FACTORY(CreatePanel,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
UI_FACTORY(CreateTextArea,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
Control UICornerstone::CreateCodeEditor(float x, float y, float w, float h, float xScale, float yScale) {
    if (!m_impl || !m_impl->instance || !Dyn::API().fnCreateCodeEditor) return Control();
    return MakeControl(Dyn::API().fnCreateCodeEditor(m_impl->instance, x, y, w, h, xScale, yScale));
}
UI_FACTORY(CreateWinFrame,
    (const std::string& title, float x, float y, float w, float h, float xScale, float yScale),
    title.c_str(), x, y, w, h, xScale, yScale)
UI_FACTORY(CreateComboBox,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
UI_FACTORY(CreateColorPicker,
    (float x, float y, float w, float h, const std::string& color, float xScale, float yScale),
    x, y, w, h, color.c_str(), xScale, yScale)
UI_FACTORY(CreateNumericUpDown,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
UI_FACTORY(CreateSplitter,
    (float x, float y, float w, float h, int orientation, float xScale, float yScale),
    x, y, w, h, orientation, xScale, yScale)
UI_FACTORY(CreateImage,
    (const std::string& image, float x, float y, float w, float h, float xScale, float yScale),
    image.c_str(), x, y, w, h, xScale, yScale)
UI_FACTORY(CreateAnimation,
    (const std::string& jsoncPath, float x, float y, float w, float h, float xScale, float yScale),
    jsoncPath.c_str(), x, y, w, h, xScale, yScale)
UI_FACTORY(CreateAnimatedButton,
    (const std::string& jsoncPath, float x, float y, float w, float h, float xScale, float yScale),
    jsoncPath.c_str(), x, y, w, h, xScale, yScale)
UI_FACTORY(CreateDialog,
    (const std::string& confirmText, const std::string& cancelText, float x, float y, float w, float h,
     float xScale, float yScale),
    confirmText.c_str(), cancelText.c_str(), x, y, w, h, xScale, yScale)
UI_FACTORY(CreatePopup,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
UI_FACTORY(CreateConfirmPopup,
    (const std::string& confirmText, float x, float y, float w, float h, float xScale, float yScale),
    confirmText.c_str(), x, y, w, h, xScale, yScale)
UI_FACTORY(CreateMenuBar,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
UI_FACTORY(CreateScrollBar,
    (float x, float y, float w, float h, int orientation, float xScale, float yScale),
    x, y, w, h, orientation, xScale, yScale)
UI_FACTORY(CreateTreeView,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)
UI_FACTORY(CreateShape,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)

UI_FACTORY(CreateContextMenu,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)

UI_FACTORY(CreateStatusBar,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)

UI_FACTORY(CreateTabControl,
    (float x, float y, float w, float h, float xScale, float yScale),
    x, y, w, h, xScale, yScale)

// ── StatusBar 段操作 ──
bool UICornerstone::StatusBarAddItem(Control& bar, const std::string& id, const std::string& text, bool rightAlign) {
    if (!m_impl->instance || !bar.Handle()) return false;
    return Dyn::API().fnStatusBarAddItem(m_impl->instance, bar.Handle(), id.c_str(), text.c_str(), rightAlign ? 1 : 0) != 0;
}
bool UICornerstone::StatusBarSetItemTextColor(Control& bar, const std::string& id, UIColor color, const char* state) {
    if (!m_impl->instance || !bar.IsValid()) return false;
    if (!Dyn::API().fnStatusBarSetItemTextColor) return false;
    return Dyn::API().fnStatusBarSetItemTextColor(m_impl->instance, bar.Handle(), id.c_str(), color, state) != 0;
}
bool UICornerstone::StatusBarSetItemBackgroundColor(Control& bar, const std::string& id, UIColor color) {
    if (!m_impl->instance || !bar.IsValid()) return false;
    if (!Dyn::API().fnStatusBarSetItemBackgroundColor) return false;
    return Dyn::API().fnStatusBarSetItemBackgroundColor(m_impl->instance, bar.Handle(), id.c_str(), color) != 0;
}
bool UICornerstone::StatusBarSetItemFontSize(Control& bar, const std::string& id, float size) {
    if (!m_impl->instance || !bar.IsValid()) return false;
    if (!Dyn::API().fnStatusBarSetItemFontSize) return false;
    return Dyn::API().fnStatusBarSetItemFontSize(m_impl->instance, bar.Handle(), id.c_str(), size) != 0;
}
bool UICornerstone::StatusBarSetItemTextShadow(Control& bar, const std::string& id, UIColor color, float offsetX, float offsetY) {
    if (!m_impl->instance || !bar.IsValid()) return false;
    if (!Dyn::API().fnStatusBarSetItemTextShadow) return false;
    return Dyn::API().fnStatusBarSetItemTextShadow(m_impl->instance, bar.Handle(), id.c_str(),
                                                   color, offsetX, offsetY) != 0;
}
bool UICornerstone::StatusBarSetItemText(Control& bar, const std::string& id, const std::string& text) {
    if (!m_impl->instance || !bar.Handle()) return false;
    return Dyn::API().fnStatusBarSetItemText(m_impl->instance, bar.Handle(), id.c_str(), text.c_str()) != 0;
}
bool UICornerstone::StatusBarRemoveItem(Control& bar, const std::string& id) {
    if (!m_impl->instance || !bar.Handle()) return false;
    return Dyn::API().fnStatusBarRemoveItem(m_impl->instance, bar.Handle(), id.c_str()) != 0;
}
bool UICornerstone::StatusBarSetItemIcon(Control& bar, const std::string& id, Control& iconControl) {
    if (!m_impl->instance || !bar.Handle()) return false;
    return Dyn::API().fnStatusBarSetItemIcon(m_impl->instance, bar.Handle(), id.c_str(), iconControl.Handle()) != 0;
}

// CR20261126002：运行期槽交互标志（函数缺失/句柄无效时降级返回 false）
bool UICornerstone::StatusBarSetItemLeadingInteractive(Control& bar, const std::string& id, bool interactive) {
    if (!m_impl->instance || !bar.Handle() || !Dyn::API().fnStatusBarSetItemLeadingInteractive) return false;
    return Dyn::API().fnStatusBarSetItemLeadingInteractive(m_impl->instance, bar.Handle(), id.c_str(), interactive ? 1 : 0) != 0;
}
bool UICornerstone::StatusBarSetItemMenu(Control& bar, const std::string& id, Control& menuPanel) {
    if (!m_impl->instance || !bar.Handle()) return false;
    return Dyn::API().fnStatusBarSetItemMenu(m_impl->instance, bar.Handle(), id.c_str(), menuPanel.Handle()) != 0;
}

// ── ContextMenu 组装/显示 ──
bool UICornerstone::ContextMenuAddItem(Control& menu, const std::string& caption, const std::string& shortcut) {
    if (!m_impl->instance || !menu.Handle()) return false;
    return Dyn::API().fnContextMenuAddItem(m_impl->instance, menu.Handle(), caption.c_str(), shortcut.c_str()) != 0;
}
Control UICornerstone::ContextMenuAddItemEx(Control& menu, const std::string& caption, const std::string& shortcut) {
    if (!m_impl->instance || !menu.Handle() || !Dyn::API().fnContextMenuAddItemEx) return Control();
    UIControlHandle h = Dyn::API().fnContextMenuAddItemEx(
        m_impl->instance, menu.Handle(), caption.c_str(), shortcut.c_str());
    return h ? MakeControl(h) : Control();
}
bool UICornerstone::ContextMenuAddSeparator(Control& menu) {
    if (!m_impl->instance || !menu.Handle()) return false;
    return Dyn::API().fnContextMenuAddSeparator(m_impl->instance, menu.Handle()) != 0;
}
bool UICornerstone::ContextMenuShow(Control& menu, float x, float y) {
    if (!m_impl->instance || !menu.Handle()) return false;
    return Dyn::API().fnContextMenuShow(m_impl->instance, menu.Handle(), x, y) != 0;
}
bool UICornerstone::ContextMenuClose(Control& menu) {
    if (!m_impl->instance || !menu.Handle()) return false;
    return Dyn::API().fnContextMenuClose(m_impl->instance, menu.Handle()) != 0;
}

bool UICornerstone::ContextMenuSyncSize(Control& menu) {
    if (!m_impl->instance || !menu.Handle() || !Dyn::API().fnContextMenuSyncSize) return false;
    return Dyn::API().fnContextMenuSyncSize(m_impl->instance, menu.Handle()) != 0;
}

bool UICornerstone::ContextMenuGetMenuPanelRect(Control& menu, float& x, float& y, float& w, float& h) {
    if (!m_impl->instance || !menu.Handle() || !Dyn::API().fnContextMenuGetMenuPanelRect) return false;
    return Dyn::API().fnContextMenuGetMenuPanelRect(
        m_impl->instance, menu.Handle(), &x, &y, &w, &h) != 0;
}

// ── TabControl 页操作 ──
int UICornerstone::TabMovePage(Control& tab, int from, int to) {
    if (!m_impl || !m_impl->instance || !Dyn::API().fnTabMovePage) return 0;
    return Dyn::API().fnTabMovePage(m_impl->instance, tab.Handle(), from, to);
}

bool UICornerstone::TabGetItemRect(Control& tab, int index, UIRect& out) {
    if (!m_impl || !m_impl->instance || !Dyn::API().fnTabGetItemRect) return false;
    return Dyn::API().fnTabGetItemRect(m_impl->instance, tab.Handle(), index,
                                       &out.x, &out.y, &out.w, &out.h) != 0;
}

int UICornerstone::TabRemovePage(Control& tab, int index) {
    if (!m_impl || !m_impl->instance || !Dyn::API().fnTabRemovePage) return 0;
    return Dyn::API().fnTabRemovePage(m_impl->instance, tab.Handle(), index);
}

int UICornerstone::TabAddPage(Control& tab, const std::string& title) {
    if (!m_impl->instance || !tab.Handle()) return -1;
    return Dyn::API().fnTabAddPage(m_impl->instance, tab.Handle(), title.c_str());
}
bool UICornerstone::TabSetPage(Control& tab, int index, Control& page) {
    if (!m_impl->instance || !tab.Handle()) return false;
    return Dyn::API().fnTabSetPage(m_impl->instance, tab.Handle(), index, page.Handle()) != 0;
}
bool UICornerstone::TabSetTitle(Control& tab, int index, const std::string& title) {
    if (!m_impl->instance || !tab.Handle()) return false;
    return Dyn::API().fnTabSetTitle(m_impl->instance, tab.Handle(), index, title.c_str()) != 0;
}
bool UICornerstone::TabSetTabLeadingControl(Control& tab, int index, Control& ctl) {
    if (!m_impl->instance || !tab.Handle()) return false;
    return Dyn::API().fnTabSetTabLeadingControl(m_impl->instance, tab.Handle(), index, ctl.Handle()) != 0;
}

// CR20261126002：运行期槽交互标志（函数缺失/句柄无效时降级返回 false）
bool UICornerstone::TabSetTabLeadingInteractive(Control& tab, int index, bool interactive) {
    if (!m_impl->instance || !tab.Handle() || !Dyn::API().fnTabSetTabLeadingInteractive) return false;
    return Dyn::API().fnTabSetTabLeadingInteractive(m_impl->instance, tab.Handle(), index, interactive ? 1 : 0) != 0;
}

// CR20261223001：页签尾部槽（旧 DLL 缺符号安全返回 false）
bool UICornerstone::TabSetTabTrailingControl(Control& tab, int index, Control& ctl) {
    if (!m_impl || !m_impl->instance || !tab.Handle() || !Dyn::API().fnTabSetTabTrailingControl) return false;
    return Dyn::API().fnTabSetTabTrailingControl(m_impl->instance, tab.Handle(), index, ctl.Handle()) != 0;
}

bool UICornerstone::TabSetTabTrailingInteractive(Control& tab, int index, bool interactive) {
    if (!m_impl || !m_impl->instance || !tab.Handle() || !Dyn::API().fnTabSetTabTrailingInteractive) return false;
    return Dyn::API().fnTabSetTabTrailingInteractive(m_impl->instance, tab.Handle(), index, interactive ? 1 : 0) != 0;
}

// ── CodeEditor 样式定义/区间（CR20261224001） ──
bool UICornerstone::CodeEditorLoadStyleDefs(Control& ctl, const std::string& json) {
    if (!m_impl || !m_impl->instance || !ctl.Handle() || !Dyn::API().fnCodeEditorLoadStyleDefs) return false;
    return Dyn::API().fnCodeEditorLoadStyleDefs(m_impl->instance, ctl.Handle(), json.c_str()) != 0;
}

bool UICornerstone::CodeEditorSetStyleSpans(Control& ctl, const std::vector<CodeEditorStyleSpan>& spans) {
    if (!m_impl || !m_impl->instance || !ctl.Handle() || !Dyn::API().fnCodeEditorSetStyleSpans) return false;
    std::vector<UICodeEditorStyleSpan> raw;
    raw.reserve(spans.size());
    for (const auto& span : spans) {
        UICodeEditorStyleSpan item{};
        item.start = span.start;
        item.end = span.end;
        item.styleName = span.styleName.empty() ? nullptr : span.styleName.c_str();
        item.foreground = span.foreground;
        raw.push_back(item);
    }
    return Dyn::API().fnCodeEditorSetStyleSpans(m_impl->instance, ctl.Handle(),
        raw.empty() ? nullptr : raw.data(), static_cast<int>(raw.size())) != 0;
}

// ── Shape 专用（点集与坐标映射） ──
void UICornerstone::ShapeSetPoints(Control& sh, const std::vector<std::pair<float, float>>& pts) {
    if (!m_impl->instance || !sh.Handle() || pts.empty()) return;
    std::vector<float> xs(pts.size()), ys(pts.size());
    for (size_t i = 0; i < pts.size(); ++i) { xs[i] = pts[i].first; ys[i] = pts[i].second; }
    Dyn::API().fnShapeSetPoints(m_impl->instance, sh.Handle(),
                                static_cast<int>(pts.size()), xs.data(), ys.data());
}
std::pair<float, float> UICornerstone::ShapeMapToDrawPoint(Control& sh, float lx, float ly) {
    if (m_impl->instance && sh.Handle()) {
        float gx = 0.f, gy = 0.f;
        if (Dyn::API().fnShapeMapToDrawPoint(m_impl->instance, sh.Handle(), lx, ly, &gx, &gy))
            return {gx, gy};
    }
    return {0.f, 0.f};
}

// ── Shape 多图元（组合图形）──
int UICornerstone::ShapeAddPrimitive(Control& sh, const std::string& type,
                                     float x, float y, float w, float h) {
    if (!m_impl->instance || !sh.Handle()) return -1;
    return Dyn::API().fnShapeAddPrimitive(m_impl->instance, sh.Handle(),
                                          type.c_str(), x, y, w, h);
}
void UICornerstone::ShapeClearPrimitives(Control& sh) {
    if (!m_impl->instance || !sh.Handle()) return;
    Dyn::API().fnShapeClearPrimitives(m_impl->instance, sh.Handle());
}
void UICornerstone::ShapeSetPrimitiveColor(Control& sh, int idx, const char* prop, UIColor value) {
    if (!m_impl->instance || !sh.Handle() || !prop) return;
    Dyn::API().fnShapeSetPrimitiveColor(m_impl->instance, sh.Handle(), idx, prop, value);
}
void UICornerstone::ShapeSetPrimitiveFloat(Control& sh, int idx, const char* prop, float value) {
    if (!m_impl->instance || !sh.Handle() || !prop) return;
    Dyn::API().fnShapeSetPrimitiveFloat(m_impl->instance, sh.Handle(), idx, prop, value);
}
void UICornerstone::ShapeSetPrimitivePoints(Control& sh, int idx,
                                            const std::vector<std::pair<float,float>>& pts) {
    if (!m_impl->instance || !sh.Handle() || pts.empty()) return;
    std::vector<float> xs(pts.size()), ys(pts.size());
    for (size_t i = 0; i < pts.size(); ++i) { xs[i] = pts[i].first; ys[i] = pts[i].second; }
    Dyn::API().fnShapeSetPrimitivePoints(m_impl->instance, sh.Handle(), idx,
                                         static_cast<int>(pts.size()), xs.data(), ys.data());
}

// ── Image/Actor 源矩形 ──
void UICornerstone::ImageSetSourceRect(Control& img, float x, float y, float w, float h) {
    if (!m_impl->instance || !img.Handle()) return;
    Dyn::API().fnActorSetSourceRect(m_impl->instance, img.Handle(), x, y, w, h);
}

Control UICornerstone::CreateMenuPanel(float xScale, float yScale) {
    if (!m_impl->instance) return Control();
    return MakeControl(Dyn::API().fnCreateMenuPanel(m_impl->instance, xScale, yScale));
}
Control UICornerstone::CreateMenuItem(const std::string& caption, int type,
    float xScale, float yScale) {
    if (!m_impl->instance) return Control();
    return MakeControl(Dyn::API().fnCreateMenuItem(m_impl->instance, caption.c_str(), type, xScale, yScale));
}
Control UICornerstone::CreateHandleControl(Control target, float x, float y, float w, float h,
    float xScale, float yScale) {
    if (!m_impl->instance) return Control();
    return MakeControl(Dyn::API().fnCreateHandleControl(m_impl->instance,
        target.Handle(), x, y, w, h, xScale, yScale));
}

bool UICornerstone::SetHandleTarget(Control handle, Control target) {
    if (!m_impl->instance) return false;
    return Dyn::API().fnSetHandleTarget(m_impl->instance, handle.Handle(), target.Handle()) != 0;
}

bool UICornerstone::HandleHitTest(Control handle, float x, float y, int& outHandleType) {
    if (!m_impl->instance) return false;
    return Dyn::API().fnHandleHitTest(m_impl->instance, handle.Handle(), x, y, &outHandleType) != 0;
}

bool UICornerstone::SetHandleRectFilter(Control handle, UIHandleRectFilter filter, void* userData) {
    if (!m_impl->instance) return false;
    return Dyn::API().fnSetHandleRectFilter(m_impl->instance, handle.Handle(), filter, userData) != 0;
}

bool UICornerstone::SetHandleMoveVisible(Control handle, bool show) {
    if (!m_impl->instance) return false;
    return Dyn::API().fnSetHandleMoveVisible(m_impl->instance, handle.Handle(), show ? 1 : 0) != 0;
}

int UICornerstone::MenuBarRemoveMenu(Control& bar, const std::string& caption) {
    if (!m_impl || !m_impl->instance || !Dyn::API().fnMenuBarRemoveMenu) return 0;
    return Dyn::API().fnMenuBarRemoveMenu(m_impl->instance, bar.Handle(), caption.c_str());
}

void UICornerstone::MenuBarAddMenu(Control& bar, const std::string& caption, Control& panel) {
    if (m_impl->instance && bar.Handle() && panel.Handle())
        Dyn::API().fnMenuBarAddMenu(m_impl->instance, bar.Handle(), caption.c_str(), panel.Handle());
}

// ── TreeView 节点操作 ──
bool UICornerstone::TreeViewAddNode(Control& tree, const std::string& parentId,
                                    const std::string& id, const std::string& label, bool expanded) {
    if (m_impl->instance && tree.Handle())
        return Dyn::API().fnTreeViewAddNode(m_impl->instance, tree.Handle(),
            parentId.c_str(), id.c_str(), label.c_str(), expanded ? 1 : 0) != 0;
    return false;
}
bool UICornerstone::TreeViewMoveNode(Control& tree, const std::string& id, const std::string& newParentId, int index) {
    if (!m_impl || !m_impl->instance || !Dyn::API().fnTreeViewMoveNode) return false;
    return Dyn::API().fnTreeViewMoveNode(m_impl->instance, tree.Handle(), id.c_str(), newParentId.c_str(), index) != 0;
}

bool UICornerstone::ListViewMoveRow(Control& lv, int from, int to) {
    if (!m_impl || !m_impl->instance || !Dyn::API().fnListViewMoveRow) return false;
    return Dyn::API().fnListViewMoveRow(m_impl->instance, lv.Handle(), from, to) != 0;
}

bool UICornerstone::TreeViewRemoveNode(Control& tree, const std::string& id) {
    if (m_impl->instance && tree.Handle())
        return Dyn::API().fnTreeViewRemoveNode(m_impl->instance, tree.Handle(), id.c_str()) != 0;
    return false;
}
bool UICornerstone::TreeViewSetNodeLabel(Control& tree, const std::string& id, const std::string& label) {
    if (m_impl->instance && tree.Handle())
        return Dyn::API().fnTreeViewSetNodeLabel(m_impl->instance, tree.Handle(),
            id.c_str(), label.c_str()) != 0;
    return false;
}
bool UICornerstone::TreeViewSetNodeUserData(Control& tree, const std::string& id, void* userData) {
    if (m_impl->instance && tree.Handle())
        return Dyn::API().fnTreeViewSetNodeUserData(m_impl->instance, tree.Handle(),
            id.c_str(), userData) != 0;
    return false;
}
bool UICornerstone::TreeViewSetNodeEditorControl(Control& tree, const std::string& id, Control* editor) {
    if (!m_impl->instance || !tree.Handle() || !Dyn::API().fnTreeViewSetNodeEditorControl) return false;
    return Dyn::API().fnTreeViewSetNodeEditorControl(m_impl->instance, tree.Handle(), id.c_str(),
        editor ? editor->Handle() : nullptr) != 0;
}
bool UICornerstone::TreeViewSetNodeEditorLayout(Control& tree, const std::string& id, float width, float gap) {
    if (!m_impl->instance || !tree.Handle() || !Dyn::API().fnTreeViewSetNodeEditorLayout) return false;
    return Dyn::API().fnTreeViewSetNodeEditorLayout(m_impl->instance, tree.Handle(), id.c_str(), width, gap) != 0;
}
bool UICornerstone::TreeViewSetNodeEditorAlign(Control& tree, const std::string& id, const std::string& align) {
    if (!m_impl->instance || !tree.Handle() || !Dyn::API().fnTreeViewSetNodeEditorAlign) return false;
    return Dyn::API().fnTreeViewSetNodeEditorAlign(m_impl->instance, tree.Handle(), id.c_str(), align.c_str()) != 0;
}
bool UICornerstone::TreeViewSetNodeRowHeight(Control& tree, const std::string& id, float height) {
    if (!m_impl->instance || !tree.Handle() || !Dyn::API().fnTreeViewSetNodeRowHeight) return false;
    return Dyn::API().fnTreeViewSetNodeRowHeight(m_impl->instance, tree.Handle(), id.c_str(), height) != 0;
}
bool UICornerstone::TreeViewSetLabelWidth(Control& tree, float width) {
    if (!m_impl->instance || !tree.Handle() || !Dyn::API().fnTreeViewSetLabelWidth) return false;
    return Dyn::API().fnTreeViewSetLabelWidth(m_impl->instance, tree.Handle(), width) != 0;
}
bool UICornerstone::TreeViewGetNodeRect(Control& tree, const std::string& id,
                                        float& x, float& y, float& w, float& h) {
    x = y = w = h = 0.0f;
    if (!m_impl->instance || !tree.Handle() || !Dyn::API().fnTreeViewGetNodeRect) return false;
    return Dyn::API().fnTreeViewGetNodeRect(m_impl->instance, tree.Handle(), id.c_str(),
        &x, &y, &w, &h) != 0;
}

bool UICornerstone::TreeViewBeginEditNode(Control& tree, const std::string& id) {
    if (!tree.IsValid() || !Dyn::API().fnTreeViewBeginEditNode) return false;
    return Dyn::API().fnTreeViewBeginEditNode(m_impl->instance, tree.Handle(), id.c_str()) != 0;
}
bool UICornerstone::TreeViewCommitEdit(Control& tree) {
    if (!tree.IsValid() || !Dyn::API().fnTreeViewCommitEdit) return false;
    return Dyn::API().fnTreeViewCommitEdit(m_impl->instance, tree.Handle()) != 0;
}
bool UICornerstone::TreeViewCancelEdit(Control& tree) {
    if (!tree.IsValid() || !Dyn::API().fnTreeViewCancelEdit) return false;
    return Dyn::API().fnTreeViewCancelEdit(m_impl->instance, tree.Handle()) != 0;
}
bool UICornerstone::TreeViewIsEditing(Control& tree) {
    if (!tree.IsValid() || !Dyn::API().fnTreeViewIsEditing) return false;
    return Dyn::API().fnTreeViewIsEditing(m_impl->instance, tree.Handle()) != 0;
}
bool UICornerstone::TreeViewGetEditingId(Control& tree, std::string& outId, bool* outReadOnly) {
    outId.clear();
    if (!tree.IsValid() || !Dyn::API().fnTreeViewGetEditingId) return false;
    int ro = 0;
    int len = Dyn::API().fnTreeViewGetEditingId(m_impl->instance, tree.Handle(), nullptr, 0, &ro);
    if (len <= 0) return false;
    std::string s((size_t)len, '\0');
    int got = Dyn::API().fnTreeViewGetEditingId(m_impl->instance, tree.Handle(), &s[0], len + 1, &ro);
    if (got < 0) return false;
    s.resize((size_t)got);
    outId = s;
    if (outReadOnly) *outReadOnly = (ro != 0);
    return true;
}

bool UICornerstone::TreeViewSelectNode(Control& tree, const std::string& id) {
    if (m_impl->instance && tree.Handle())
        return Dyn::API().fnTreeViewSelectNode(m_impl->instance, tree.Handle(), id.c_str()) != 0;
    return false;
}
void UICornerstone::TreeViewClearSelection(Control& tree) {
    if (m_impl->instance && tree.Handle())
        Dyn::API().fnTreeViewClearSelection(m_impl->instance, tree.Handle());
}
bool UICornerstone::TreeViewExpandNode(Control& tree, const std::string& id) {
    if (m_impl->instance && tree.Handle())
        return Dyn::API().fnTreeViewExpandNode(m_impl->instance, tree.Handle(), id.c_str()) != 0;
    return false;
}
bool UICornerstone::TreeViewCollapseNode(Control& tree, const std::string& id) {
    if (m_impl->instance && tree.Handle())
        return Dyn::API().fnTreeViewCollapseNode(m_impl->instance, tree.Handle(), id.c_str()) != 0;
    return false;
}
void UICornerstone::TreeViewExpandAll(Control& tree) {
    if (m_impl->instance && tree.Handle())
        Dyn::API().fnTreeViewExpandAll(m_impl->instance, tree.Handle());
}
void UICornerstone::TreeViewCollapseAll(Control& tree) {
    if (m_impl->instance && tree.Handle())
        Dyn::API().fnTreeViewCollapseAll(m_impl->instance, tree.Handle());
}
void UICornerstone::TreeViewClearItems(Control& tree) {
    if (m_impl->instance && tree.Handle())
        Dyn::API().fnTreeViewClearItems(m_impl->instance, tree.Handle());
}
std::string UICornerstone::TreeViewGetSelectedId(Control& tree) {
    if (m_impl->instance && tree.Handle()) {
        char buf[512];
        if (Dyn::API().fnTreeViewGetSelectedId(m_impl->instance, tree.Handle(), buf, (int)sizeof(buf)))
            return std::string(buf);
    }
    return std::string();
}

std::string UICornerstone::TreeViewGetNodeAt(Control& tree, float x, float y) {
    if (!m_impl->instance || !tree.Handle() || !Dyn::API().fnTreeViewGetNodeAt)
        return std::string();   // 旧 DLL 无该入口 → 空串（不崩溃）
    // 先查后取（snprintf 语义；避免静默截断成错误 id）
    int need = Dyn::API().fnTreeViewGetNodeAt(
        m_impl->instance, tree.Handle(), x, y, nullptr, 0);
    if (need <= 0) return std::string();
    std::vector<char> buf(static_cast<size_t>(need));
    int got = Dyn::API().fnTreeViewGetNodeAt(
        m_impl->instance, tree.Handle(), x, y, buf.data(), need);
    if (got <= 0) return std::string();
    return std::string(buf.data());
}

// ── EditBox / TextArea 文本操作 ──
void UICornerstone::EditBoxSelectAll(Control& ctl) {
    if (m_impl->instance && ctl.Handle()) Dyn::API().fnEditBoxSelectAll(m_impl->instance, ctl.Handle());
}
void UICornerstone::EditBoxSetSelection(Control& ctl, int start, int end) {
    if (m_impl->instance && ctl.Handle()) Dyn::API().fnEditBoxSetSelection(m_impl->instance, ctl.Handle(), start, end);
}
void UICornerstone::EditBoxClearSelection(Control& ctl) {
    if (m_impl->instance && ctl.Handle()) Dyn::API().fnEditBoxClearSelection(m_impl->instance, ctl.Handle());
}
bool UICornerstone::EditBoxHasSelection(Control& ctl) {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnEditBoxHasSelection(m_impl->instance, ctl.Handle()) != 0;
    return false;
}
int UICornerstone::EditBoxGetCursorPosition(Control& ctl) {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnEditBoxGetCursorPosition(m_impl->instance, ctl.Handle());
    return -1;
}
void UICornerstone::EditBoxCopy(Control& ctl) {
    if (m_impl->instance && ctl.Handle()) Dyn::API().fnEditBoxCopy(m_impl->instance, ctl.Handle());
}
void UICornerstone::EditBoxCut(Control& ctl) {
    if (m_impl->instance && ctl.Handle()) Dyn::API().fnEditBoxCut(m_impl->instance, ctl.Handle());
}
void UICornerstone::EditBoxPaste(Control& ctl) {
    if (m_impl->instance && ctl.Handle()) Dyn::API().fnEditBoxPaste(m_impl->instance, ctl.Handle());
}
void UICornerstone::EditBoxDeleteSelectedText(Control& ctl) {
    if (m_impl->instance && ctl.Handle()) Dyn::API().fnEditBoxDeleteSelectedText(m_impl->instance, ctl.Handle());
}

bool UICornerstone::EditBoxCanUndo(Control& ctl) {
    auto& api = Dyn::API();
    return m_impl->instance && ctl.Handle() && api.fnEditBoxCanUndo &&
           api.fnEditBoxCanUndo(m_impl->instance, ctl.Handle()) != 0;
}

bool UICornerstone::EditBoxCanRedo(Control& ctl) {
    auto& api = Dyn::API();
    return m_impl->instance && ctl.Handle() && api.fnEditBoxCanRedo &&
           api.fnEditBoxCanRedo(m_impl->instance, ctl.Handle()) != 0;
}

bool UICornerstone::EditBoxUndo(Control& ctl) {
    auto& api = Dyn::API();
    return m_impl->instance && ctl.Handle() && api.fnEditBoxUndo &&
           api.fnEditBoxUndo(m_impl->instance, ctl.Handle()) != 0;
}

bool UICornerstone::EditBoxRedo(Control& ctl) {
    auto& api = Dyn::API();
    return m_impl->instance && ctl.Handle() && api.fnEditBoxRedo &&
           api.fnEditBoxRedo(m_impl->instance, ctl.Handle()) != 0;
}

bool UICornerstone::EditBoxClearUndoHistory(Control& ctl) {
    auto& api = Dyn::API();
    return m_impl->instance && ctl.Handle() && api.fnEditBoxClearUndoHistory &&
           api.fnEditBoxClearUndoHistory(m_impl->instance, ctl.Handle()) != 0;
}

EditHistoryState UICornerstone::EditBoxSaveHistoryState(Control& ctl) {
    auto& api = Dyn::API();
    if (!m_impl->instance || !ctl.Handle() || !api.fnEditBoxSaveHistoryState) return EditHistoryState();
    return EditHistoryState(api.fnEditBoxSaveHistoryState(m_impl->instance, ctl.Handle()));
}

bool UICornerstone::EditBoxRestoreHistoryState(Control& ctl, const EditHistoryState& state) {
    auto& api = Dyn::API();
    if (!m_impl->instance || !ctl.Handle() || !state.Handle() || !api.fnEditBoxRestoreHistoryState) return false;
    return api.fnEditBoxRestoreHistoryState(m_impl->instance, ctl.Handle(), state.Handle()) != 0;
}

FocusedEditInfo UICornerstone::GetFocusedEditInfo() {
    FocusedEditInfo info;
    auto& api = Dyn::API();
    if (!m_impl->instance || !api.fnGetFocusedEditInfo) return info;
    UIEditFocusInfo out{};
    if (!api.fnGetFocusedEditInfo(m_impl->instance, &out) || !out.control) return info;
    info.control = MakeControlWithInstance(out.instance ? out.instance : m_impl->instance, out.control);
    info.editable = out.editable != 0;
    info.canUndo = out.canUndo != 0;
    info.canRedo = out.canRedo != 0;
    return info;
}

// ── NumericUpDown 数值操作 ──
void UICornerstone::NumericUpDownStep(Control& ctl, int dir) {
    if (m_impl->instance && ctl.Handle()) Dyn::API().fnNumericUpDownStep(m_impl->instance, ctl.Handle(), dir);
}

// ── ComboBox 选项操作 ──
bool UICornerstone::ComboBoxAddItem(Control& ctl, const std::string& label, const std::string& value, bool disabled) {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnComboBoxAddItem(m_impl->instance, ctl.Handle(), label.c_str(), value.c_str(), disabled ? 1 : 0) != 0;
    return false;
}
bool UICornerstone::ComboBoxRemoveItem(Control& ctl, int index) {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnComboBoxRemoveItem(m_impl->instance, ctl.Handle(), index) != 0;
    return false;
}
bool UICornerstone::ComboBoxClearItems(Control& ctl) {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnComboBoxClearItems(m_impl->instance, ctl.Handle()) != 0;
    return false;
}
int UICornerstone::ComboBoxGetItemCount(Control& ctl) {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnComboBoxGetItemCount(m_impl->instance, ctl.Handle());
    return -1;
}

// ── ListView 列表控件 ──
Control UICornerstone::CreateListView(float x, float y, float w, float h, float xScale, float yScale) {
    if (!m_impl->instance) return Control();
    return MakeControl(Dyn::API().fnCreateListView(m_impl->instance, x, y, w, h, xScale, yScale));
}
bool UICornerstone::ListViewBeginEditCell(Control& lv, int row, int col) {
    if (!lv.IsValid() || !Dyn::API().fnListViewBeginEditCell) return false;
    return Dyn::API().fnListViewBeginEditCell(m_impl->instance, lv.Handle(), row, col) != 0;
}
bool UICornerstone::ListViewCommitEdit(Control& lv) {
    if (!lv.IsValid() || !Dyn::API().fnListViewCommitEdit) return false;
    return Dyn::API().fnListViewCommitEdit(m_impl->instance, lv.Handle()) != 0;
}
bool UICornerstone::ListViewCancelEdit(Control& lv) {
    if (!lv.IsValid() || !Dyn::API().fnListViewCancelEdit) return false;
    return Dyn::API().fnListViewCancelEdit(m_impl->instance, lv.Handle()) != 0;
}
bool UICornerstone::ListViewIsEditing(Control& lv) {
    if (!lv.IsValid() || !Dyn::API().fnListViewIsEditing) return false;
    return Dyn::API().fnListViewIsEditing(m_impl->instance, lv.Handle()) != 0;
}
bool UICornerstone::ListViewGetEditingCell(Control& lv, int& row, int& col, bool& readOnly) {
    if (!lv.IsValid() || !Dyn::API().fnListViewGetEditingCell) return false;
    int r = -1, c = -1, ro = 0;
    if (!Dyn::API().fnListViewGetEditingCell(m_impl->instance, lv.Handle(), &r, &c, &ro)) return false;
    row = r; col = c; readOnly = (ro != 0);
    return true;
}
int UICornerstone::ListViewHitTestColumnDivider(Control& lv, float localX, float localY) {
    if (!lv.IsValid() || !Dyn::API().fnListViewHitTestColumnDivider) return -1;
    return Dyn::API().fnListViewHitTestColumnDivider(m_impl->instance, lv.Handle(), localX, localY);
}
bool UICornerstone::ListViewBeginColumnResize(Control& lv, int col, float localX) {
    if (!lv.IsValid() || !Dyn::API().fnListViewBeginColumnResize) return false;
    return Dyn::API().fnListViewBeginColumnResize(m_impl->instance, lv.Handle(), col, localX) != 0;
}
float UICornerstone::ListViewUpdateColumnResize(Control& lv, float localX) {
    if (!lv.IsValid() || !Dyn::API().fnListViewUpdateColumnResize) return -1.0f;
    return Dyn::API().fnListViewUpdateColumnResize(m_impl->instance, lv.Handle(), localX);
}
bool UICornerstone::ListViewEndColumnResize(Control& lv, bool commit) {
    if (!lv.IsValid() || !Dyn::API().fnListViewEndColumnResize) return false;
    return Dyn::API().fnListViewEndColumnResize(m_impl->instance, lv.Handle(), commit ? 1 : 0) != 0;
}
bool UICornerstone::ListViewCancelColumnResize(Control& lv) {
    if (!lv.IsValid() || !Dyn::API().fnListViewCancelColumnResize) return false;
    return Dyn::API().fnListViewCancelColumnResize(m_impl->instance, lv.Handle()) != 0;
}
bool UICornerstone::ListViewSetColumnResizeCursor(Control& lv, bool active) {
    if (!lv.IsValid() || !Dyn::API().fnListViewSetColumnResizeCursor) return false;
    return Dyn::API().fnListViewSetColumnResizeCursor(m_impl->instance, lv.Handle(), active ? 1 : 0) != 0;
}
bool UICornerstone::ListViewSetCellControl(Control& lv, int row, int col, Control& ctl, int layout) {
    if (!lv.IsValid() || !ctl.IsValid() || !Dyn::API().fnListViewSetCellControl) return false;
    return Dyn::API().fnListViewSetCellControl(m_impl->instance, lv.Handle(), row, col, ctl.Handle(), layout) != 0;
}
bool UICornerstone::ListViewClearCellControl(Control& lv, int row, int col) {
    if (!lv.IsValid() || !Dyn::API().fnListViewClearCellControl) return false;
    return Dyn::API().fnListViewClearCellControl(m_impl->instance, lv.Handle(), row, col) != 0;
}
Control UICornerstone::ListViewGetCellControl(Control& lv, int row, int col) {
    if (!lv.IsValid() || !Dyn::API().fnListViewGetCellControl) return Control();
    UIControlHandle h = Dyn::API().fnListViewGetCellControl(m_impl->instance, lv.Handle(), row, col);
    if (!h) return Control();
    return FromHandle(h);
}

bool UICornerstone::ListViewAddRow(Control& lv, const std::string& id,
                                   const std::vector<std::string>& cells) {
    if (!m_impl->instance || !lv.Handle()) return false;
    std::vector<const char*> ptrs;
    ptrs.reserve(cells.size());
    for (auto& c : cells) ptrs.push_back(c.c_str());
    return Dyn::API().fnListViewAddRow(m_impl->instance, lv.Handle(), id.c_str(),
        static_cast<int>(ptrs.size()), ptrs.data()) != 0;
}
bool UICornerstone::ListViewRemoveRow(Control& lv, int index) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewRemoveRow(m_impl->instance, lv.Handle(), index) != 0;
}
bool UICornerstone::ListViewSetCellText(Control& lv, int row, int col, const std::string& text) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetCellText(m_impl->instance, lv.Handle(), row, col, text.c_str()) != 0;
}
std::string UICornerstone::ListViewGetCellText(Control& lv, int row, int col) {
    if (!m_impl->instance || !lv.Handle()) return {};
    char buf[512];
    if (Dyn::API().fnListViewGetCellText(m_impl->instance, lv.Handle(), row, col, buf, sizeof(buf)))
        return std::string(buf);
    return {};
}
int UICornerstone::ListViewAddColumn(Control& lv, const std::string& title, float width, bool sortable) {
    if (!m_impl->instance || !lv.Handle()) return -1;
    return Dyn::API().fnListViewAddColumn(m_impl->instance, lv.Handle(), title.c_str(), width, sortable ? 1 : 0);
}
bool UICornerstone::ListViewSetColumnWidth(Control& lv, int index, float width) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetColumnWidth(m_impl->instance, lv.Handle(), index, width) != 0;
}
bool UICornerstone::ListViewInsertRow(Control& lv, int index, const std::string& id,
                                      const std::vector<std::string>& cells) {
    if (!m_impl->instance || !lv.Handle()) return false;
    std::vector<const char*> ptrs;
    ptrs.reserve(cells.size());
    for (auto& c : cells) ptrs.push_back(c.c_str());
    return Dyn::API().fnListViewInsertRow(m_impl->instance, lv.Handle(), index, id.c_str(),
        static_cast<int>(ptrs.size()), ptrs.data()) != 0;
}
bool UICornerstone::ListViewSetRowCells(Control& lv, int index, const std::vector<std::string>& cells) {
    if (!m_impl->instance || !lv.Handle()) return false;
    std::vector<const char*> ptrs;
    ptrs.reserve(cells.size());
    for (auto& c : cells) ptrs.push_back(c.c_str());
    return Dyn::API().fnListViewSetRowCells(m_impl->instance, lv.Handle(), index,
        static_cast<int>(ptrs.size()), ptrs.data()) != 0;
}
int UICornerstone::ListViewInsertColumn(Control& lv, int index, const std::string& title, float width, bool sortable) {
    if (!m_impl->instance || !lv.Handle()) return -1;
    return Dyn::API().fnListViewInsertColumn(m_impl->instance, lv.Handle(), index, title.c_str(), width, sortable ? 1 : 0);
}
bool UICornerstone::ListViewRemoveColumn(Control& lv, int index) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewRemoveColumn(m_impl->instance, lv.Handle(), index) != 0;
}
bool UICornerstone::ListViewSetRowLeadingControl(Control& lv, int index, Control& iconControl) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetRowLeadingControl(m_impl->instance, lv.Handle(), index, iconControl.Handle()) != 0;
}
bool UICornerstone::ListViewSetCellLeadingControl(Control& lv, int row, int col, Control& ctl) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetCellLeadingControl(m_impl->instance, lv.Handle(), row, col, ctl.Handle()) != 0;
}
bool UICornerstone::ListViewSetCellStyle(Control& lv, int row, int col, UIColor bg, int fontSize) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetCellStyle(m_impl->instance, lv.Handle(), row, col,
        bg.r, bg.g, bg.b, bg.a, fontSize) != 0;
}
bool UICornerstone::ListViewSetColumnHeaderBackground(Control& lv, int colIndex, UIColor color) {
    if (!m_impl->instance || !lv.IsValid()) return false;
    if (!Dyn::API().fnListViewSetColumnHeaderBackground) return false;
    return Dyn::API().fnListViewSetColumnHeaderBackground(m_impl->instance, lv.Handle(), colIndex,
                                                          color.r, color.g, color.b, color.a) != 0;
}
bool UICornerstone::ListViewSetColumnHeaderShadow(Control& lv, int colIndex, UIColor color, float offsetX, float offsetY) {
    if (!m_impl->instance || !lv.IsValid()) return false;
    if (!Dyn::API().fnListViewSetColumnHeaderShadow) return false;
    return Dyn::API().fnListViewSetColumnHeaderShadow(m_impl->instance, lv.Handle(), colIndex,
                                                      color.r, color.g, color.b, color.a, offsetX, offsetY) != 0;
}
bool UICornerstone::ListViewSetCellHoverBackgroundColor(Control& lv, int row, int col, UIColor color) {
    if (!m_impl->instance || !lv.IsValid()) return false;
    if (!Dyn::API().fnListViewSetCellHoverBackgroundColor) return false;
    return Dyn::API().fnListViewSetCellHoverBackgroundColor(m_impl->instance, lv.Handle(), row, col,
                                                            color.r, color.g, color.b, color.a) != 0;
}
bool UICornerstone::ListViewSetCellFontName(Control& lv, int row, int col, const std::string& name) {
    if (!m_impl->instance || !lv.IsValid()) return false;
    if (!Dyn::API().fnListViewSetCellFontName) return false;
    return Dyn::API().fnListViewSetCellFontName(m_impl->instance, lv.Handle(), row, col, name.c_str()) != 0;
}
bool UICornerstone::ListViewSetColumnHeaderFontName(Control& lv, int colIndex, const std::string& name) {
    if (!m_impl->instance || !lv.IsValid()) return false;
    if (!Dyn::API().fnListViewSetColumnHeaderFontName) return false;
    return Dyn::API().fnListViewSetColumnHeaderFontName(m_impl->instance, lv.Handle(), colIndex, name.c_str()) != 0;
}
bool UICornerstone::TreeViewSetNodeHoverBackgroundColor(Control& tree, const std::string& id, UIColor color) {
    if (!m_impl->instance || !tree.IsValid()) return false;
    if (!Dyn::API().fnTreeViewSetNodeHoverBackgroundColor) return false;
    return Dyn::API().fnTreeViewSetNodeHoverBackgroundColor(m_impl->instance, tree.Handle(), id.c_str(),
                                                            color.r, color.g, color.b, color.a) != 0;
}
bool UICornerstone::TreeViewSetNodeFont(Control& tree, const std::string& id, const std::string& name, int size) {
    if (!m_impl->instance || !tree.IsValid()) return false;
    if (!Dyn::API().fnTreeViewSetNodeFont) return false;
    return Dyn::API().fnTreeViewSetNodeFont(m_impl->instance, tree.Handle(), id.c_str(), name.c_str(), size) != 0;
}
bool UICornerstone::StatusBarSetItemHoverBackgroundColor(Control& bar, const std::string& id, UIColor color) {
    if (!m_impl->instance || !bar.IsValid()) return false;
    if (!Dyn::API().fnStatusBarSetItemHoverBackgroundColor) return false;
    return Dyn::API().fnStatusBarSetItemHoverBackgroundColor(m_impl->instance, bar.Handle(), id.c_str(),
                                                             color.r, color.g, color.b, color.a) != 0;
}
bool UICornerstone::StatusBarSetItemFontName(Control& bar, const std::string& id, const std::string& name) {
    if (!m_impl->instance || !bar.IsValid()) return false;
    if (!Dyn::API().fnStatusBarSetItemFontName) return false;
    return Dyn::API().fnStatusBarSetItemFontName(m_impl->instance, bar.Handle(), id.c_str(), name.c_str()) != 0;
}
bool UICornerstone::TreeViewSetNodeTextColor(Control& tree, const std::string& id, UIColor color, const char* state) {
    if (!m_impl->instance || !tree.IsValid()) return false;
    if (!Dyn::API().fnTreeViewSetNodeTextColor) return false;
    return Dyn::API().fnTreeViewSetNodeTextColor(m_impl->instance, tree.Handle(), id.c_str(),
                                                 color.r, color.g, color.b, color.a, state) != 0;
}
bool UICornerstone::TreeViewSetNodeBackgroundColor(Control& tree, const std::string& id, UIColor color) {
    if (!m_impl->instance || !tree.IsValid()) return false;
    if (!Dyn::API().fnTreeViewSetNodeBackgroundColor) return false;
    return Dyn::API().fnTreeViewSetNodeBackgroundColor(m_impl->instance, tree.Handle(), id.c_str(),
                                                       color.r, color.g, color.b, color.a) != 0;
}
bool UICornerstone::TreeViewSetNodeShadow(Control& tree, const std::string& id, UIColor color, float offsetX, float offsetY) {
    if (!m_impl->instance || !tree.IsValid()) return false;
    if (!Dyn::API().fnTreeViewSetNodeShadow) return false;
    return Dyn::API().fnTreeViewSetNodeShadow(m_impl->instance, tree.Handle(), id.c_str(),
                                              color.r, color.g, color.b, color.a, offsetX, offsetY) != 0;
}
bool UICornerstone::ListViewSetCellTextColor(Control& lv, int row, int col, UIColor color) {
    if (!m_impl->instance || !lv.IsValid()) return false;
    if (!Dyn::API().fnListViewSetCellTextColor) return false;
    return Dyn::API().fnListViewSetCellTextColor(m_impl->instance, lv.Handle(), row, col,
                                                 color.r, color.g, color.b, color.a) != 0;
}
bool UICornerstone::ListViewSetColumnHeaderStyle(Control& lv, int colIndex, UIColor color, int fontSize) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetColumnHeaderStyle(m_impl->instance, lv.Handle(), colIndex,
        color.r, color.g, color.b, color.a, fontSize) != 0;
}
bool UICornerstone::ListViewSetColumnIcon(Control& lv, int colIndex, Control& iconControl) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetColumnIcon(m_impl->instance, lv.Handle(), colIndex, iconControl.Handle()) != 0;
}
bool UICornerstone::ListViewSetColumnSorter(Control& lv, int colIndex, ListViewSortFn cmp, void* userData) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetColumnSorter(m_impl->instance, lv.Handle(), colIndex, cmp, userData) != 0;
}
bool UICornerstone::ListViewSetCellShadow(Control& lv, int row, int col, UIColor color, float offsetX, float offsetY) {
    if (!m_impl->instance || !lv.Handle()) return false;
    return Dyn::API().fnListViewSetCellShadow(m_impl->instance, lv.Handle(), row, col,
        color.r, color.g, color.b, color.a, offsetX, offsetY) != 0;
}
bool UICornerstone::ListViewSetColumnValues(Control& lv, int colIndex, const std::vector<std::string>& values) {
    if (!m_impl->instance || !lv.Handle()) return false;
    std::vector<const char*> ptrs;
    ptrs.reserve(values.size());
    for (auto& v : values) ptrs.push_back(v.c_str());
    return Dyn::API().fnListViewSetColumnValues(m_impl->instance, lv.Handle(), colIndex,
        static_cast<int>(ptrs.size()), ptrs.data()) != 0;
}

// ── LuotiAni 动画操作 ──
bool UICornerstone::AnimationPrepare(Control& ctl, int startFrame) {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnAnimationPrepare(m_impl->instance, ctl.Handle(), startFrame) != 0;
    return false;
}
bool UICornerstone::AnimationSetFrameFilter(Control& ctl, bool bilinear) {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnAnimationSetFrameFilter(m_impl->instance, ctl.Handle(), bilinear ? 1 : 0) != 0;
    return false;
}

// ── 截图读回 ──
bool UICornerstone::CaptureRect(float x, float y, float w, float h, uint8_t* outPixels, int* outW, int* outH) const {
    if (m_impl->instance)
        return Dyn::API().fnCaptureRect(m_impl->instance, x, y, w, h, outPixels, outW, outH) != 0;
    return false;
}
bool UICornerstone::CaptureViewport(uint8_t* out, int* w, int* h) const {
    if (m_impl->instance)
        return Dyn::API().fnCaptureViewport(m_impl->instance, out, w, h) != 0;
    return false;
}
bool UICornerstone::CaptureBench(uint8_t* out, int* w, int* h) const {
    if (m_impl->instance)
        return Dyn::API().fnCaptureBench(m_impl->instance, out, w, h) != 0;
    return false;
}
bool UICornerstone::CaptureControl(Control& ctl, uint8_t* out, int* w, int* h) const {
    if (m_impl->instance && ctl.Handle())
        return Dyn::API().fnCaptureControl(m_impl->instance, ctl.Handle(), out, w, h) != 0;
    return false;
}
bool UICornerstone::SavePixelsToFile(const uint8_t* pixels, int w, int h, const std::string& filePath) {
    return Dyn::API().fnSavePixelsToFile(pixels, w, h, filePath.c_str()) != 0;
}

// 字体枚举清单（P0-48 扩展②）：静态，不需要实例；核心库未加载时安全降级
int UICornerstone::GetFontCount() {
    auto& api = Dyn::API();
    if (!api.fnGetFontCount) return 0;
    return api.fnGetFontCount();
}
std::string UICornerstone::GetFontName(int index) {
    auto& api = Dyn::API();
    if (!api.fnGetFontName) return std::string();
    char buf[64] = {0};
    if (!api.fnGetFontName(index, buf, static_cast<int>(sizeof(buf)))) return std::string();
    return std::string(buf);
}
std::vector<std::string> UICornerstone::GetFontNames() {
    std::vector<std::string> names;
    const int n = GetFontCount();
    if (n > 0) names.reserve(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) names.push_back(GetFontName(i));
    return names;
}
void UICornerstone::MenuPanelAddItem(Control& panel, Control& item) {
    if (m_impl->instance && panel.Handle() && item.Handle())
        Dyn::API().fnMenuPanelAddItem(m_impl->instance, panel.Handle(), item.Handle());
}
void UICornerstone::MenuPanelAddSeparator(Control& panel) {
    if (m_impl->instance && panel.Handle())
        Dyn::API().fnMenuPanelAddSeparator(m_impl->instance, panel.Handle());
}
int UICornerstone::MenuPanelRemoveItem(Control& panel, Control& item) {
    if (!m_impl->instance || !panel.Handle() || !item.Handle() || !Dyn::API().fnMenuPanelRemoveItem)
        return 0;
    return Dyn::API().fnMenuPanelRemoveItem(m_impl->instance, panel.Handle(), item.Handle());
}
void UICornerstone::MenuItemSetSubMenu(Control& item, Control& panel) {
    if (m_impl->instance && item.Handle() && panel.Handle())
        Dyn::API().fnMenuItemSetSubMenu(m_impl->instance, item.Handle(), panel.Handle());
}
bool UICornerstone::MenuItemSetLeadingControl(Control& item, Control* leadingControl) {
    if (!m_impl->instance || !item.Handle() || !Dyn::API().fnMenuItemSetLeadingControl) return false;
    return Dyn::API().fnMenuItemSetLeadingControl(m_impl->instance, item.Handle(),
        leadingControl ? leadingControl->Handle() : nullptr) != 0;
}
bool UICornerstone::MenuItemSetLeadingGap(Control& item, float gap) {
    if (!m_impl->instance || !item.Handle() || !Dyn::API().fnMenuItemSetLeadingGap) return false;
    return Dyn::API().fnMenuItemSetLeadingGap(m_impl->instance, item.Handle(), gap) != 0;
}
bool UICornerstone::IsPointInVisiblePopup(float x, float y) {
    if (!m_impl->instance || !Dyn::API().fnIsPointInVisiblePopup) return false;
    return Dyn::API().fnIsPointInVisiblePopup(m_impl->instance, x, y) != 0;
}
bool UICornerstone::SetTooltipEnabled(bool enabled) {
    if (!m_impl->instance || !Dyn::API().fnSetTooltipEnabled) return false;
    return Dyn::API().fnSetTooltipEnabled(m_impl->instance, enabled ? 1 : 0) != 0;
}
bool UICornerstone::GetTooltipEnabled() const {
    int v = 0;
    return m_impl->instance && Dyn::API().fnGetTooltipEnabled &&
           Dyn::API().fnGetTooltipEnabled(m_impl->instance, &v) != 0 && v != 0;
}
bool UICornerstone::SetTooltipDelay(int delayMs) {
    if (!m_impl->instance || !Dyn::API().fnSetTooltipDelay) return false;
    return Dyn::API().fnSetTooltipDelay(m_impl->instance, delayMs) != 0;
}
int UICornerstone::GetTooltipDelay() const {
    int v = 0;
    if (m_impl->instance && Dyn::API().fnGetTooltipDelay)
        Dyn::API().fnGetTooltipDelay(m_impl->instance, &v);
    return v;
}
bool UICornerstone::SetTooltipMaxWidth(float maxWidth) {
    if (!m_impl->instance || !Dyn::API().fnSetTooltipMaxWidth) return false;
    return Dyn::API().fnSetTooltipMaxWidth(m_impl->instance, maxWidth) != 0;
}
float UICornerstone::GetTooltipMaxWidth() const {
    float v = 0.0f;
    if (m_impl->instance && Dyn::API().fnGetTooltipMaxWidth)
        Dyn::API().fnGetTooltipMaxWidth(m_impl->instance, &v);
    return v;
}
bool UICornerstone::DismissTooltip() {
    if (!m_impl->instance || !Dyn::API().fnDismissTooltip) return false;
    return Dyn::API().fnDismissTooltip(m_impl->instance) != 0;
}

// CR20261129003：Tooltip Provider C thunk（Keep/Replace/Suppress ↔ 0/>0/-1）
static int TooltipProviderThunk(void* user, UIControlHandle ctl, const char* key,
                                const char* defaultText, char* out, int cap) {
    auto* impl = static_cast<Impl*>(user);
    if (!impl || !impl->tooltipProvider || !*impl->tooltipProvider) return 0;
    UICornerstone::TooltipContext ctx;
    if (ctl && impl->instance) {
        auto st = std::make_shared<ControlState>();
        st->instance = impl->instance;
        st->handle = ctl;
        st->ownerImpl = impl;
        ctx.control = Control(st);
    }
    ctx.key = key ? key : "";
    ctx.defaultText = defaultText ? defaultText : "";
    std::string result;
    impl->inTooltipProvider = true;
    const UICornerstone::TooltipResult r = (*impl->tooltipProvider)(ctx, result);
    impl->inTooltipProvider = false;
    if (r == UICornerstone::TooltipResult::Suppress) return -1;
    if (r == UICornerstone::TooltipResult::Replace) {
        if (result.empty()) return -1;
        const int need = (int)result.size() + 1;
        if (cap <= 0) return need;
        if (cap < need) return need;
        std::memcpy(out, result.c_str(), (size_t)need);
        return need - 1;
    }
    return 0;
}

bool UICornerstone::SetTooltipProvider(TooltipProvider provider) {
    if (!m_impl->instance || !Dyn::API().fnSetTooltipProvider) return false;
    if (m_impl->inTooltipProvider) return false;
    if (provider) {
        m_impl->tooltipProvider = std::make_shared<TooltipProvider>(std::move(provider));
        return Dyn::API().fnSetTooltipProvider(m_impl->instance, &TooltipProviderThunk, m_impl.get()) != 0;
    }
    m_impl->tooltipProvider.reset();
    return Dyn::API().fnSetTooltipProvider(m_impl->instance, nullptr, nullptr) != 0;
}

// ============================================================
// 视口
// ============================================================
void UICornerstone::SetViewport(float x, float y, float w, float h) {
    if (m_impl->instance) Dyn::API().fnSetViewport(m_impl->instance, x, y, w, h);
}

bool UICornerstone::SetViewportBackgroundColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (!m_impl->instance || !Dyn::API().fnSetViewportBackgroundColor) return false;
    return Dyn::API().fnSetViewportBackgroundColor(m_impl->instance, r, g, b, a) != 0;
}
UIRect UICornerstone::GetViewport() const {
    UIRect r{0, 0, 0, 0};
    if (m_impl->instance) Dyn::API().fnGetViewport(m_impl->instance, &r.x, &r.y, &r.w, &r.h);
    return r;
}

bool UICornerstone::SetViewportScaleMode(int mode) {
    if (!m_impl->instance || !Dyn::API().fnSetViewportScaleMode) return false;
    return Dyn::API().fnSetViewportScaleMode(m_impl->instance, mode) != 0;
}
int UICornerstone::GetViewportScaleMode() const {
    int mode = 0;
    if (m_impl->instance && Dyn::API().fnGetViewportScaleMode)
        Dyn::API().fnGetViewportScaleMode(m_impl->instance, &mode);
    return mode;
}
bool UICornerstone::SetCanvasSize(float w, float h) {
    if (!m_impl->instance || !Dyn::API().fnSetCanvasSize) return false;
    return Dyn::API().fnSetCanvasSize(m_impl->instance, w, h) != 0;
}
bool UICornerstone::GetViewportScale(float& sx, float& sy) const {
    sx = sy = 0.0f;
    if (!m_impl->instance || !Dyn::API().fnGetViewportScale) return false;
    return Dyn::API().fnGetViewportScale(m_impl->instance, &sx, &sy) != 0;
}
bool UICornerstone::SetViewportAnchor(float ax, float ay) {
    if (!m_impl->instance || !Dyn::API().fnSetViewportAnchor) return false;
    return Dyn::API().fnSetViewportAnchor(m_impl->instance, ax, ay) != 0;
}
bool UICornerstone::SetInstanceScale(float xScale, float yScale) {
    if (!m_impl->instance || !Dyn::API().fnSetInstanceScale) return false;
    return Dyn::API().fnSetInstanceScale(m_impl->instance, xScale, yScale) != 0;
}
float UICornerstone::GetInstanceScaleX() const {
    float x = 1.0f, y = 1.0f;
    if (m_impl->instance && Dyn::API().fnGetInstanceScale)
        Dyn::API().fnGetInstanceScale(m_impl->instance, &x, &y);
    return x;
}
float UICornerstone::GetInstanceScaleY() const {
    float x = 1.0f, y = 1.0f;
    if (m_impl->instance && Dyn::API().fnGetInstanceScale)
        Dyn::API().fnGetInstanceScale(m_impl->instance, &x, &y);
    return y;
}

// ============================================================
// 事件注入
// ============================================================
void UICornerstone::PushEvent(const UIEvent& event) {
    if (m_impl->instance) Dyn::API().fnPushUIEvent(m_impl->instance, &event);
}
void UICornerstone::PushMouseButton(int button, float x, float y, bool down) {
    PushEvent(Input::MouseButton(button, x, y, down));
}
void UICornerstone::PushMouseMove(float x, float y) {
    PushEvent(Input::MouseMove(x, y));
}
void UICornerstone::PushMouseWheel(float dx, float dy, float x, float y) {
    PushEvent(Input::MouseWheel(dx, dy, x, y));
}
void UICornerstone::PushKey(int keyCode, uint16_t mod, bool down) {
    PushEvent(Input::Key(keyCode, mod, down));
}
void UICornerstone::PushTextInput(const std::string& text) {
    PushEvent(Input::TextInput(text));
}

// ============================================================
// Action 注册
// ============================================================
void UICornerstone::RegisterAction(const std::string& name, ActionCallback callback) {
    if (!m_impl->instance) return;
    // P0-98①：thunk 携带注册时实例 → 动作处理器内 ctl.GetId()/GetString() 等实例级调用可用
    auto thunk = std::make_shared<ActionThunk>();
    thunk->cb = std::move(callback);
    thunk->inst = m_impl->instance;
    m_impl->actions[name] = thunk;
    Dyn::API().fnRegisterAction(m_impl->instance, name.c_str(),
        [](UIControlHandle ctl, void* userData) {
            auto* t = static_cast<ActionThunk*>(userData);
            if (!t) return;
            // CR20261110002：StatusBar/ContextMenu item action 的 sender 为 nullptr；
            // 仍调用 callback，传 invalid Control（Handle()==nullptr），与 C ABI 一致。
            auto state = std::make_shared<ControlState>();
            state->instance = t->inst;
            state->handle = ctl;   // 允许 null
            t->cb(Control(std::move(state)));
        },
        thunk.get());
}

// ============================================================
// 后端配置
// ============================================================
bool UICornerstone::SetBackendConfig(const char* key, const char* value) {
    return m_impl->instance && Dyn::API().fnSetBackendConfig(m_impl->instance, key, value) != 0;
}
bool UICornerstone::SetBackendConfigBool(const char* key, bool value) {
    return m_impl->instance && Dyn::API().fnSetBackendConfigBool(m_impl->instance, key, value ? 1 : 0) != 0;
}
bool UICornerstone::GetBackendConfigBool(const char* key, bool& out) const {
    if (!m_impl->instance) return false;
    int v = 0;
    if (!Dyn::API().fnGetBackendConfigBool(m_impl->instance, key, &v)) return false;
    out = (v != 0);
    return true;
}

// ============================================================
// 错误查询 / Debug
// ============================================================
const std::string& UICornerstone::GetLastError() const { return m_impl->lastError; }

int UICornerstone::DebugGetAliveCount() {
    auto& api = Dyn::API();
    return api.fnDebug_GetAliveCount ? api.fnDebug_GetAliveCount() : 0;
}
UIInstance UICornerstone::DebugGetAliveInstance(int index) {
    auto& api = Dyn::API();
    return api.fnDebug_GetAliveInstance ? api.fnDebug_GetAliveInstance(index) : nullptr;
}
UIInstance UICornerstone::DebugGetActiveViewport(UIInstance instance) {
    auto& api = Dyn::API();
    return api.fnDebug_GetActiveViewport ? api.fnDebug_GetActiveViewport(instance) : nullptr;
}
bool UICornerstone::DebugIsControlFocused(UIInstance instance, UIControlHandle control) {
    auto& api = Dyn::API();
    return api.fnDebug_IsControlFocused ? api.fnDebug_IsControlFocused(instance, control) != 0 : false;
}

} // namespace UICornerstone