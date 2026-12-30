#pragma once
// CR20261228001：每实例组件包注册表/绑定表（UIContext 私有持有）。
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>

#include "ComponentValidation.h"

namespace ui_component_package {

struct ResolvedSource {
    const nlohmann::json* definition = nullptr;
    std::string package;
    std::string packageVersion;
    std::string sourceName;
};

struct BindingInfo {
    std::string package;
    std::string packageVersion;
    std::string sourceName;
    std::string targetName;
    bool isDefault = false;
};

struct Diagnostic {
    int severity = 2; // 0 info, 1 warning, 2 error (UIComponentDiagnosticSeverity)
    int code = 0;
    std::string path;
    std::string message;
};

struct OperationResult {
    int status = 0;      // 1 success, 0 failure
    int errorCode = 0;
    int idempotent = 0;
    std::string package;
    std::string packageVersion;
    std::string contentHash;
    std::vector<BindingInfo> bindings;
    std::vector<Diagnostic> diagnostics;
};

class ComponentPackageStore {
public:
    ComponentPackageStore();
    ~ComponentPackageStore();
    ComponentPackageStore(const ComponentPackageStore&) = delete;
    ComponentPackageStore& operator=(const ComponentPackageStore&) = delete;

    OperationResult loadPackageJson(const std::string& text,
                                    const std::string& packageIdOverride,
                                    const std::string& packageVersionOverride);
    OperationResult bindMapJson(const std::string& text);

    // 只读解析视图（LayoutParser 注入后只读访问）
    bool hasVisibleBinding(const std::string& name) const;
    bool findVisibleBinding(const std::string& name, ResolvedSource& out) const;
    bool findPackageSource(const std::string& package, const std::string& packageVersion,
                           const std::string& sourceName, ResolvedSource& out) const;

private:
    struct PackageKey {
        std::string package;
        std::string packageVersion;
        bool operator<(const PackageKey& o) const {
            if (package != o.package) return package < o.package;
            return packageVersion < o.packageVersion;
        }
    };
    struct SourceKey {
        std::string package;
        std::string packageVersion;
        std::string sourceName;
        bool operator<(const SourceKey& o) const {
            if (package != o.package) return package < o.package;
            if (packageVersion != o.packageVersion) return packageVersion < o.packageVersion;
            return sourceName < o.sourceName;
        }
    };
    struct PackageRecord {
        std::string contentHash;
        nlohmann::json components;
        std::vector<std::string> sortedSourceNames;
    };
    struct BindingRecord {
        std::string package;
        std::string packageVersion;
        std::string sourceName;
        std::string targetName;
        bool isDefault = false;
    };

    std::map<PackageKey, PackageRecord> packages_;
    std::map<std::string, BindingRecord> bindingsByTarget_;
    std::map<SourceKey, std::string> explicitTargets_;
    std::unique_ptr<ui_component_validation::PartCatalog> catalog_;
};

} // namespace ui_component_package
