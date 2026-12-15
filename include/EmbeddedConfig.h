#ifndef EMBEDDEDCONFIG_H
#define EMBEDDEDCONFIG_H

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>

class Control;
enum class ControlType;

// CR20261203005：内嵌部件运行时配置。
// 只由 LayoutParser/UIContext 的 .cpp 使用；UIContext.h 仅前向声明。
struct EmbeddedConfig {
    std::string persist;
    std::string schema;
    std::string handle;
    std::string id;
    bool lazy = true;
    bool owned = true;
    bool serializable = true;
    std::vector<std::string> include;
    std::vector<std::string> exclude;
    std::vector<std::string> hostForwarded;
    std::unordered_map<std::string, std::string> propertyMap;
    nlohmann::json value;
};

// 不透明存储的实际定义（只在 .cpp 中完整可见）。
struct EmbeddedConfigStore {
    std::unordered_map<Control*,
        std::unordered_map<std::string, std::shared_ptr<const EmbeddedConfig>>> configs;
    std::unordered_set<Control*> applying;
    std::unordered_set<std::string> warned;
};

// 按宿主类型 + JSON 属性键创建配置；无 descriptor 时返回 nullptr。
std::shared_ptr<const EmbeddedConfig> makeEmbeddedConfig(
    ControlType hostType, const std::string& key, const nlohmann::json& value);

// CR20261211003：按组件定义动态创建实例 part 配置（不依赖静态 host registry）。
std::shared_ptr<const EmbeddedConfig> makeComponentPartConfig(
    const std::string& partName, const std::string& schema,
    const std::string& fullTargetId, const nlohmann::json& descriptor,
    const nlohmann::json& value);

// CR20261203005：供测试/工具做 registry ↔ schema 一致性检查。
struct EmbeddedDescriptorView {
    std::string host;
    std::string key;
    std::string schema;
    std::string persist;
    std::vector<std::string> include;
    std::vector<std::string> exclude;
    std::vector<std::string> hostForwarded;
    std::unordered_map<std::string, std::string> propertyMap;
    bool lazy = true;
};

std::vector<EmbeddedDescriptorView> embeddedDescriptorSnapshot();

#endif // EMBEDDEDCONFIG_H
