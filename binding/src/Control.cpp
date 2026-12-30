// UICornerstone C++ Binding — 控件代理实现
// 许可证 MIT。仅调用 C ABI。
#include "Control.h"
#include "Event.h"
#include "Impl.h"
#include "DynamicApi.h"

#include <cstring>
#include <vector>

namespace {
// 访问 Impl 中的回调 userData 注册表（ControlState::ownerImpl 指向 UICornerstone::Impl*）
UICornerstone::Impl* ownerOf(const ControlState& s) {
    return static_cast<UICornerstone::Impl*>(s.ownerImpl);
}
} // namespace

// ============================================================
// 构造 / 有效性
// ============================================================
Control::Control(std::shared_ptr<ControlState> state) : m_state(std::move(state)) {}

bool Control::IsValid() const {
    return m_state && m_state->alive && m_state->instance && m_state->handle;
}

// ============================================================
// 属性设置（全部经 C ABI 转发；悬挂/无效时静默忽略）
// ============================================================
void Control::SetColor(const char* prop, UIColor value) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetColor(m_state->instance, m_state->handle, prop, value);
}
void Control::SetStateColor(const char* prop, UIStateColor value) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetStateColor(m_state->instance, m_state->handle, prop, value);
}
void Control::SetBool(const char* prop, bool value) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetBool(m_state->instance, m_state->handle, prop, value ? 1 : 0);
}
void Control::SetInt(const char* prop, int value) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetInt(m_state->instance, m_state->handle, prop, value);
}
void Control::SetFloat(const char* prop, float value) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetFloat(m_state->instance, m_state->handle, prop, value);
}
void Control::SetString(const char* prop, const std::string& value) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetString(m_state->instance, m_state->handle, prop, value.c_str());
}
void Control::SetContentPadding(float left, float top, float right, float bottom) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetContentPadding(m_state->instance, m_state->handle, left, top, right, bottom);
}
bool Control::GetContentPadding(float& left, float& top, float& right, float& bottom) const {
    if (!IsValid()) return false;
    return UICornerstone::Dyn::API().fnGetContentPadding(m_state->instance, m_state->handle, &left, &top, &right, &bottom) != 0;
}
void Control::SetEnum(const char* prop, const std::string& value) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetEnum(m_state->instance, m_state->handle, prop, value.c_str());
}
bool Control::SetPtr(const char* prop, void* value) {
    if (!IsValid()) return false;
    auto& api = UICornerstone::Dyn::API();
    if (!api.fnSetPtr) return false;   // 旧 DLL 缺符号安全降级
    return api.fnSetPtr(m_state->instance, m_state->handle, prop, value) != 0;
}

// ============================================================
// 属性读取
// ============================================================
UIColor Control::GetColor(const char* prop) const {
    UIColor v{0, 0, 0, 255};
    if (IsValid()) UICornerstone::Dyn::API().fnGetColor(m_state->instance, m_state->handle, prop, &v);
    return v;
}
UIStateColor Control::GetStateColor(const char* prop) const {
    UIStateColor v{};
    if (IsValid()) UICornerstone::Dyn::API().fnGetStateColor(m_state->instance, m_state->handle, prop, &v);
    return v;
}
bool Control::GetBool(const char* prop) const {
    int v = 0;
    if (IsValid()) UICornerstone::Dyn::API().fnGetBool(m_state->instance, m_state->handle, prop, &v);
    return v != 0;
}
int Control::GetInt(const char* prop) const {
    int v = 0;
    if (IsValid()) UICornerstone::Dyn::API().fnGetInt(m_state->instance, m_state->handle, prop, &v);
    return v;
}
float Control::GetFloat(const char* prop) const {
    float v = 0.f;
    if (IsValid()) UICornerstone::Dyn::API().fnGetFloat(m_state->instance, m_state->handle, prop, &v);
    return v;
}
std::string Control::GetString(const char* prop) const {
    if (!IsValid() || !UICornerstone::Dyn::API().fnGetString) return std::string();
    int len = 0;
    char stackBuf[512];
    // P0-108：短文本快路径（1 次 C ABI；len=511 时 cap=512 可完整写入 + NUL）
    if (!UICornerstone::Dyn::API().fnGetString(m_state->instance, m_state->handle, prop,
                                               stackBuf, (int)sizeof(stackBuf), &len))
        return std::string();
    if (len == 0) return std::string();
    if (len < (int)sizeof(stackBuf)) return std::string(stackBuf, (size_t)len);
    // 长文本：按 len+1 精确分配再取（复核：got 可能大于 len，读取时取 min 防越界）
    std::vector<char> buf((size_t)len + 1);
    int got = 0;
    if (!UICornerstone::Dyn::API().fnGetString(m_state->instance, m_state->handle, prop,
                                               buf.data(), (int)buf.size(), &got))
        return std::string();
    return std::string(buf.data(), (size_t)((got < len) ? got : len));
}
std::string Control::GetEnum(const char* prop) const {
    char buf[64];
    buf[0] = '\0';
    if (IsValid()) UICornerstone::Dyn::API().fnGetEnum(m_state->instance, m_state->handle, prop, buf, sizeof(buf));
    return std::string(buf);
}
void* Control::GetPtr(const char* prop) const {
    void* v = nullptr;
    if (IsValid()) UICornerstone::Dyn::API().fnGetPtr(m_state->instance, m_state->handle, prop, &v);
    return v;
}

// ============================================================
// 回调桥接：C thunk → std::function
// ============================================================
void Control::CallbackThunk(UIControlHandle ctl, const UIEventData* event, void* userData) {
    (void)ctl;
    auto* slot = static_cast<UICornerstone::BindingCallbackSlot*>(userData);
    if (!slot) return;
    struct CallGuard {
        UICornerstone::BindingCallbackSlot* slot;
        ~CallGuard() {
            if (!slot) return;
            if (slot->activeCalls > 0) --slot->activeCalls;
            if (slot->retired && slot->activeCalls == 0) {
                auto* owner = slot->owner;
                if (owner) owner->reapRetiredCallbacks();   // 此后不再访问 slot
            }
        }
    };
    ++slot->activeCalls;
    CallGuard guard{slot};
    Event ev(event);
    slot->cb(ev);
}

void Control::SetCallback(const char* event, EventCallback callback) {
    if (!IsValid()) return;

    // P0-86：空 EventCallback = 解绑（传 nullptr 给引擎，语义=erase；不得先建槽防堆积）
    if (!callback) {
        UICornerstone::Dyn::API().fnSetCallback(m_state->instance, m_state->handle, event, nullptr, nullptr);
        return;
    }

    // CR20261229001：按 (UIInstance, handle) 复合键登记槽；每次非空调用均追加，
    // 销毁时由 Destroy 统一清理（活动槽延迟到回调返回后回收）。
    auto* impl = ownerOf(*m_state);
    if (!impl) return;
    auto slot = std::make_shared<UICornerstone::BindingCallbackSlot>();
    slot->cb = std::move(callback);
    slot->owner = impl;
    impl->callbackUserData[m_state->instance][m_state->handle].push_back(slot);

    UICornerstone::Dyn::API().fnSetCallback(m_state->instance, m_state->handle, event,
                              &Control::CallbackThunk, slot.get());
}

// ============================================================
// 控件操作（一一对应 C ABI 入口）
// ============================================================
void Control::SetRect(float x, float y, float w, float h) {
    if (IsValid()) UICornerstone::Dyn::API().fnSetRect(m_state->instance, m_state->handle, x, y, w, h);
}
UIRect Control::GetRect() const {
    UIRect r{0, 0, 0, 0};
    if (IsValid()) UICornerstone::Dyn::API().fnGetRect(m_state->instance, m_state->handle, &r.x, &r.y, &r.w, &r.h);
    return r;
}
void Control::SetScale(float scaleX, float scaleY) {
    if (!IsValid()) return;
    auto& api = UICornerstone::Dyn::API();
    if (!api.fnSetControlScale) return;   // 旧 DLL 缺符号：安全 no-op
    api.fnSetControlScale(m_state->instance, m_state->handle, scaleX, scaleY);
}
void Control::SetScaleX(float scaleX) {
    if (!IsValid()) return;
    auto& api = UICornerstone::Dyn::API();
    if (!api.fnSetControlScale || !api.fnGetControlScale) return;
    float curX = 0.0f, curY = 0.0f;
    if (!api.fnGetControlScale(m_state->instance, m_state->handle, &curX, &curY)) return;   // Get 失败不部分写
    api.fnSetControlScale(m_state->instance, m_state->handle, scaleX, curY);
}
void Control::SetScaleY(float scaleY) {
    if (!IsValid()) return;
    auto& api = UICornerstone::Dyn::API();
    if (!api.fnSetControlScale || !api.fnGetControlScale) return;
    float curX = 0.0f, curY = 0.0f;
    if (!api.fnGetControlScale(m_state->instance, m_state->handle, &curX, &curY)) return;   // Get 失败不部分写
    api.fnSetControlScale(m_state->instance, m_state->handle, curX, scaleY);
}
float Control::GetScaleX() const {
    if (!IsValid()) return 0.0f;
    auto& api = UICornerstone::Dyn::API();
    if (!api.fnGetControlScale) return 0.0f;
    float x = 0.0f, y = 0.0f;
    if (!api.fnGetControlScale(m_state->instance, m_state->handle, &x, &y)) return 0.0f;
    return x;
}
float Control::GetScaleY() const {
    if (!IsValid()) return 0.0f;
    auto& api = UICornerstone::Dyn::API();
    if (!api.fnGetControlScale) return 0.0f;
    float x = 0.0f, y = 0.0f;
    if (!api.fnGetControlScale(m_state->instance, m_state->handle, &x, &y)) return 0.0f;
    return y;
}
Control Control::AddChild(Control child) {
    if (IsValid() && child.IsValid())
        UICornerstone::Dyn::API().fnAddChildControl(m_state->instance, m_state->handle, child.Handle());
    return child;
}
bool Control::RemoveChild(Control child) {
    if (!IsValid() || !child.IsValid()) return false;
    if (!UICornerstone::Dyn::API().fnRemoveChild) return false;
    return UICornerstone::Dyn::API().fnRemoveChild(m_state->instance, m_state->handle, child.Handle()) != 0;
}
void Control::Destroy() {
    if (!m_state || !m_state->alive || !m_state->instance || !m_state->handle) return;
    const UIInstance inst = m_state->instance;
    const auto h = m_state->handle;
    auto* impl = ownerOf(*m_state);
    // 引擎销毁（派发栈中目标控件由 ControlImpl::dispatchToChild 的 shared_ptr 保活）
    UICornerstone::Dyn::API().fnDestroyControl(inst, h);
    m_state->alive = false;   // 悬挂检测：后续调用静默忽略
    if (impl) {
        auto slots = impl->takeCallbackSlots(inst, h);   // 取出并 erase (inst,h) 表项
        for (auto& slot : slots) {
            if (!slot) continue;
            if (slot->activeCalls > 0) {                 // 当前在回调栈上：延迟释放
                slot->retired = true;
                impl->retiredCallbacks.push_back(std::move(slot));
            }
            // activeCalls==0：slot 随局部 vector 析构立即释放
        }
    }
}
std::string Control::GetId() const {
    if (!IsValid()) return std::string();
    const char* id = UICornerstone::Dyn::API().fnGetControlId(m_state->instance, m_state->handle);
    return id ? std::string(id) : std::string();
}

std::string Control::GetType() const {
    if (!IsValid()) return std::string();
    char buf[64] = {0};
    if (!UICornerstone::Dyn::API().fnGetControlType(m_state->instance, m_state->handle, buf, (int)sizeof(buf)))
        return std::string();
    return std::string(buf);
}