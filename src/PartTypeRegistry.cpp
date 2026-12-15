// CR20261214004：叶 part 类型/字段注册表实现（数据由 docs/schema/part-types.json 注入）。
#include "PartTypeRegistry.h"
#include "PartTypeRegistryData.generated.h"
#include "nlohmann/json.hpp"

#include <unordered_set>

namespace {

struct RegistryParseResult {
    std::vector<PartTypeSpec> types;
    bool ok = false;
    std::string error;
};

bool knownTypeRef(const std::string& ref) {
    static const std::unordered_set<std::string> kRefs = {
        "#/$defs/color",
        "#/$defs/colors-full",
        "#/$defs/box-shadow",
        "#/$defs/box-shadow-state",
        "#/$defs/font-spec",
        "#/$defs/shadow",
    };
    return kRefs.count(ref) != 0;
}

RegistryParseResult parseRegistry() {
    RegistryParseResult out;
    try {
        const nlohmann::json root = nlohmann::json::parse(PartTypeRegistryData::kJson());
        if (!root.is_object()) {
            out.error = "part-types root must be object";
            return out;
        }
        if (!root.contains("version") || !root["version"].is_number_integer() ||
            root["version"].get<int>() < 1) {
            out.error = "part-types.version must be integer >= 1";
            return out;
        }
        if (!root.contains("types") || !root["types"].is_array() || root["types"].empty()) {
            out.error = "part-types.types must be non-empty array";
            return out;
        }
        std::unordered_set<std::string> schemas;
        for (const auto& item : root["types"]) {
            if (!item.is_object()) {
                out.error = "part-types.types item must be object";
                return out;
            }
            PartTypeSpec spec;
            spec.schema = item.value("schema", std::string());
            if (spec.schema.empty()) {
                out.error = "part-types type schema is empty";
                return out;
            }
            if (!schemas.insert(spec.schema).second) {
                out.error = "duplicate part-types schema: " + spec.schema;
                return out;
            }
            if (!item.value("root", false) && !item.value("child", false)) {
                out.error = "part-types type neither root nor child: " + spec.schema;
                return out;
            }
            spec.root = item.value("root", false);
            spec.child = item.value("child", true);
            spec.propertyMap = item.value("propertyMap", false);
            spec.doc = item.value("doc", std::string());
            if (!item.contains("fields") || !item["fields"].is_array() ||
                item["fields"].empty()) {
                out.error = "part-types fields must be non-empty array: " + spec.schema;
                return out;
            }
            std::unordered_set<std::string> paths;
            for (const auto& f : item["fields"]) {
                if (!f.is_object()) {
                    out.error = "part-types field must be object: " + spec.schema;
                    return out;
                }
                PartFieldSpec fs;
                fs.path = f.value("path", std::string());
                fs.type = f.value("type", std::string());
                fs.typeRef = f.value("typeRef", std::string());
                if (fs.path.empty()) {
                    out.error = "part-types field path empty: " + spec.schema;
                    return out;
                }
                if (!paths.insert(fs.path).second) {
                    out.error = "duplicate part-types field: " + spec.schema + "." + fs.path;
                    return out;
                }
                if (fs.type.empty() == fs.typeRef.empty()) {
                    out.error = "part-types field must have exactly one of type/typeRef: " +
                        spec.schema + "." + fs.path;
                    return out;
                }
                if (!fs.type.empty() &&
                    fs.type != "string" && fs.type != "number" &&
                    fs.type != "boolean" && fs.type != "color") {
                    out.error = "part-types unknown scalar type: " + fs.type;
                    return out;
                }
                if (!fs.typeRef.empty() && !knownTypeRef(fs.typeRef)) {
                    out.error = "part-types unknown typeRef: " + fs.typeRef;
                    return out;
                }
                spec.fields.push_back(std::move(fs));
            }
            out.types.push_back(std::move(spec));
        }
        out.ok = true;
    } catch (const std::exception& e) {
        out.error = std::string("part-types parse failed: ") + e.what();
    }
    return out;
}

const RegistryParseResult& cachedRegistry() {
    static const RegistryParseResult r = parseRegistry();
    return r;
}

} // namespace

namespace PartTypeRegistry {

const std::vector<PartTypeSpec>& types() {
    return cachedRegistry().types;
}

const PartTypeSpec* find(const std::string& schema) {
    for (const auto& t : types())
        if (t.schema == schema) return &t;
    return nullptr;
}

bool hasField(const PartTypeSpec& spec, const std::string& path) {
    for (const auto& f : spec.fields)
        if (f.path == path) return true;
    return false;
}

bool selfCheck(std::string* err) {
    const RegistryParseResult r = parseRegistry();
    if (err) *err = r.error;
    return r.ok;
}

} // namespace PartTypeRegistry
