// UICornerstone C++ Binding — 内部 Impl 结构（不对外，仅 .cpp 可见）
// 注意：类 UICornerstone 与命名空间同名，MSVC 不支持其嵌套类外定义
// （struct UICornerstone::Impl），故 Impl 提升为命名空间级类型。
#ifndef UICORNERSTONE_BINDING_IMPL_H
#define UICORNERSTONE_BINDING_IMPL_H

#include <string>
#include <memory>
#include <functional>
#include <unordered_map>
#include <vector>
#include "UICornerstoneAPI.h"
#include "UICornerstone.h"   // 完整类定义（Impl 引用其 Config / ActionCallback）

struct ControlState;

namespace UICornerstone {

struct Impl;

// CR20261229001：Binding 回调槽（按 (UIInstance, UIControlHandle) 分组持有；
// activeCalls/retired 支持回调内 Destroy 的延迟回收，见 CR20261229001 设计 §4.3）
struct BindingCallbackSlot {
    Control::EventCallback cb;
    Impl* owner = nullptr;
    int activeCalls = 0;
    bool retired = false;
};

// P0-98①：动作回调载体（捕获注册时实例——动作处理器内 Control.GetId/GetString 可用）
struct ActionThunk {
    UICornerstone::ActionCallback cb;
    UIInstance inst = nullptr;
};

// 内部实现（pimpl）。类声明见 UICornerstone.h，此定义仅 .cpp 可见。
struct Impl {
    UICornerstone::Config config;
    UIInstance instance = nullptr;      // C ABI 实例句柄（唯一真源）
    bool ownsInstance = false;          // 由 Binding 创建（需析构销毁）
    bool initialized = false;
    std::string lastError;

    // 资源根（Binding 侧路径解析）
    std::string resourceRoot;

    // Memory ResourceProvider（懒创建；析构时经 destroyResourceProvider 释放）
    const UIBackendCallbacks* callbacks = nullptr;
    UIResourceProviderHandle memoryProvider = nullptr;

    // 后端插件 DLL 句柄（纯动态加载模式；实例析构时 FreeLibrary）
    // 核心 DLL 由 DynamicApi 进程级持有（不随实例卸载）
    void* dllHandle = nullptr;

    // Action 注册表（实例私有，无全局 static；P0-98①：ActionThunk 携带注册时实例）
    std::unordered_map<std::string, std::shared_ptr<ActionThunk>> actions;

    // 窗口 resize 回调（std::function + C thunk 的 userData/存活域）
    std::shared_ptr<UICornerstone::WindowResizeCallback> windowResize;  // nullptr = 未设置

    // P0-100：OS 文件拖放回调（std::function + C thunk 的 userData/存活域）
    std::shared_ptr<UICornerstone::DropFileCallback> dropFileCb;        // nullptr = 未设置

    // CR20261129003：Tooltip Provider（显示前回调）
    std::shared_ptr<UICornerstone::TooltipProvider> tooltipProvider;    // nullptr = 未设置
    bool inTooltipProvider = false;                                     // 回调期重入拒绝

    // Control 生命周期追踪（weak 不保活）
    std::unordered_map<UIControlHandle, std::weak_ptr<ControlState>> liveControls;

    // 回调 userData 注册表（Impl 级持有，与 Control 对象生命周期解耦）
    // CR20261229001：按 (UIInstance, UIControlHandle) 复合键隔离，支持跨实例同裸句柄；
    // 活动调用槽延迟释放，见 takeCallbackSlots/reapRetiredCallbacks。
    std::unordered_map<UIInstance, std::unordered_map<UIControlHandle,
        std::vector<std::shared_ptr<BindingCallbackSlot>>>> callbackUserData;
    std::vector<std::shared_ptr<BindingCallbackSlot>> retiredCallbacks;

    std::vector<std::shared_ptr<BindingCallbackSlot>> takeCallbackSlots(UIInstance inst, UIControlHandle h) {
        std::vector<std::shared_ptr<BindingCallbackSlot>> out;
        auto it = callbackUserData.find(inst);
        if (it == callbackUserData.end()) return out;
        auto jt = it->second.find(h);
        if (jt != it->second.end()) {
            out = std::move(jt->second);
            it->second.erase(jt);
        }
        if (it->second.empty()) callbackUserData.erase(it);
        return out;
    }

    void reapRetiredCallbacks() {
        std::vector<std::shared_ptr<BindingCallbackSlot>> toRelease;
        for (size_t i = 0; i < retiredCallbacks.size();) {
            auto& slot = retiredCallbacks[i];
            if (!slot || (slot->retired && slot->activeCalls == 0)) {
                if (slot) toRelease.push_back(std::move(slot));
                retiredCallbacks[i] = std::move(retiredCallbacks.back());
                retiredCallbacks.pop_back();
            } else {
                ++i;
            }
        }
        // 遍历结束后再清空局部 vector：lambda 捕获析构可能重入 Binding 调用，
        // 避免在遍历 retiredCallbacks 时析构造成迭代器失效/重入修改。
        toRelease.clear();
    }
};

} // namespace UICornerstone

#endif