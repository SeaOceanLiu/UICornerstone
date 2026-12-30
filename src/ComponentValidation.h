#pragma once
// CR20261228001：组件包严格校验共享纯单元（核心库与 tools 共用；不包含任何核心控件头）。
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace ui_component_validation {

namespace keys {
inline constexpr const char* kFormat = "format";
inline constexpr const char* kVersion = "version";
inline constexpr const char* kMeta = "meta";
inline constexpr const char* kId = "id";
inline constexpr const char* kComponents = "components";
inline constexpr const char* kProps = "props";
inline constexpr const char* kParts = "parts";
inline constexpr const char* kTemplate = "template";
inline constexpr const char* kType = "type";
inline constexpr const char* kDefault = "default";
inline constexpr const char* kChildren = "children";
inline constexpr const char* kTabs = "tabs";
inline constexpr const char* kPage = "page";
inline constexpr const char* kLeadingControl = "leadingControl";
inline constexpr const char* kTrailingControl = "trailingControl";
inline constexpr const char* kEditorControl = "editorControl";
inline constexpr const char* kCellControls = "cellControls";
inline constexpr const char* kControl = "control";
inline constexpr const char* kItems = "items";
inline constexpr const char* kColumns = "columns";
inline constexpr const char* kRows = "rows";
inline constexpr const char* kCells = "cells";
inline constexpr const char* kMenus = "menus";
inline constexpr const char* kEvents = "events";
inline constexpr const char* kBind = "bind";
inline constexpr const char* kLayout = "layout";
inline constexpr const char* kSchema = "schema";
inline constexpr const char* kInclude = "include";
inline constexpr const char* kExclude = "exclude";
inline constexpr const char* kPropertyMap = "propertyMap";
inline constexpr const char* kHostForwarded = "hostForwarded";
inline constexpr const char* kBindings = "bindings";
inline constexpr const char* kMap = "map";
inline constexpr const char* kPackage = "package";
inline constexpr const char* kPackageVersion = "packageVersion";
inline constexpr const char* kPanel = "panel";
inline constexpr const char* kImage = "image";
inline constexpr const char* kImageResource = "image-resource";
inline constexpr const char* kChecked = "checked";
inline constexpr const char* kCheckState = "check-state";
} // namespace keys

struct PartFieldInfo {
    std::string path;
    std::string type;
    std::string typeRef;
    std::string runtimeKey;
    std::vector<std::string> enumValues;
};

struct PartTypeInfo {
    std::string schema;
    bool root = false;
    bool child = false;
    bool propertyMap = false;
    std::vector<PartFieldInfo> fields;
};

class PartCatalog {
public:
    virtual ~PartCatalog() = default;
    virtual const PartTypeInfo* find(const std::string& schema) const = 0;
    virtual bool selfCheck(std::string* err = nullptr) const = 0;
};

enum class ValidationCode : int {
    Ok = 0,
    Limit = 4,
    Components = 12,
    NameInvalid = 13,
    TemplateRoot = 14,
    Props = 15,
    Parts = 16,
    Reference = 17,
    DependencyCycle = 18,
    Internal = 29,
};

struct ValidationIssue {
    int code = 0;
    std::string path;
    std::string message;
};

struct ValidationResult {
    bool ok = true;
    ValidationIssue issue;
};

const PartFieldInfo* findPartField(const PartTypeInfo& spec, const std::string& path);

bool isBuiltinLayoutControlType(const std::string& name);
bool isReservedControlType(const std::string& name);
bool isValidComponentName(const std::string& name, std::string* err = nullptr);
bool isValidPartToken(const std::string& token);
bool isPlaceholderValue(const nlohmann::json& v);

// 标准包严格字段表路径：精确匹配或 "." 前缀；不接受 rect。
bool strictPartFieldPathMatches(const PartTypeInfo& spec, const std::string& path);

// 组件/模板默认 parts 的 descriptor 上下文。
struct LeafPartContext {
    std::string schema;
    nlohmann::json descriptor;   // 至少包含 schema/include/exclude/propertyMap/hostForwarded（可选）
    bool legacyRectCompat = false;
    bool includeHostForwarded = true; // 核心标准包为 false（忽略未识别 hostForwarded）；tools 保持旧行为 true
};

// 叶/根 part 值校验（模板默认 parts 值/组件实例默认值；与 LayoutValidator::validateEmbeddedPart 同顺序）。
// 返回 issues（可能多条）；调用方按需全部输出或取第一条。path 为该 part 值对象所在路径。
void validateLeafPartValue(const LeafPartContext& ctx,
                           const nlohmann::json& value,
                           const PartCatalog& catalog,
                           const std::string& path,
                           std::vector<ValidationIssue>& issues);

// 标准组件包 components 对象严格校验（不校验 meta/identity/JSON 外壳；
// 调用方已完成严格 JSON 解析及外壳/身份校验）。失败时 result.ok=false 且 issue 为首错。
ValidationResult validateStandardComponents(const nlohmann::json& components,
                                            const PartCatalog& catalog);

} // namespace ui_component_validation
