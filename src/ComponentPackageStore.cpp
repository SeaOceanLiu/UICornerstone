#include "ComponentPackageStore.h"
#include "ComponentPackageKeys.h"
#include "ComponentHash.h"
#include "StrictJson.h"
#include "PartTypeRegistry.h"
#include "UICornerstoneAPI.h"

#include <algorithm>
#include <set>
#include <utility>

namespace ui_component_package {
namespace {

using json = nlohmann::json;
using namespace ui_component_validation;

constexpr int kCodeOk = UI_COMPONENT_OK;
constexpr int kCodeFormat = UI_COMPONENT_ERR_FORMAT;
constexpr int kCodeVersion = UI_COMPONENT_ERR_VERSION;
constexpr int kCodeMeta = UI_COMPONENT_ERR_META;
constexpr int kCodeIdentity = UI_COMPONENT_ERR_IDENTITY;
constexpr int kCodeComponents = UI_COMPONENT_ERR_COMPONENTS;
constexpr int kCodeNameInvalid = UI_COMPONENT_ERR_NAME_INVALID;
constexpr int kCodeContentHashConflict = UI_COMPONENT_ERR_CONTENT_HASH_CONFLICT;
constexpr int kCodeLimit = UI_COMPONENT_ERR_LIMIT;
constexpr int kCodeJsonSyntax = UI_COMPONENT_ERR_JSON_SYNTAX;
constexpr int kCodeJsonDuplicate = UI_COMPONENT_ERR_JSON_DUPLICATE_KEY;
constexpr int kCodeJsonDepth = UI_COMPONENT_ERR_JSON_DEPTH;
constexpr int kCodeMapStructure = UI_COMPONENT_ERR_MAP_STRUCTURE;
constexpr int kCodeDuplicateGroup = UI_COMPONENT_ERR_DUPLICATE_PACKAGE_GROUP;
constexpr int kCodePackageNotLoaded = UI_COMPONENT_ERR_PACKAGE_NOT_LOADED;
constexpr int kCodePackageVersionMismatch = UI_COMPONENT_ERR_PACKAGE_VERSION_MISMATCH;
constexpr int kCodeUnknownComponent = UI_COMPONENT_ERR_UNKNOWN_COMPONENT;
constexpr int kCodeTargetNameInvalid = UI_COMPONENT_ERR_TARGET_NAME_INVALID;
constexpr int kCodeTargetConflict = UI_COMPONENT_ERR_TARGET_CONFLICT;
constexpr int kCodeBindingConflict = UI_COMPONENT_ERR_BINDING_CONFLICT;
constexpr int kCodeInternal = UI_COMPONENT_ERR_INTERNAL;
constexpr int kDiagError = UI_COMPONENT_DIAG_ERROR;
constexpr int kDiagWarning = UI_COMPONENT_DIAG_WARNING;
constexpr int kDiagInfo = UI_COMPONENT_DIAG_INFO;

bool byteLess(const std::string& a, const std::string& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char ca = static_cast<unsigned char>(a[i]);
        const unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

std::string ptrEscape(const std::string& key) {
    std::string out;
    out.reserve(key.size() + 4);
    for (char c : key) {
        if (c == '~') out += "~0";
        else if (c == '/') out += "~1";
        else out.push_back(c);
    }
    return out;
}

std::string trimAscii(const std::string& s) {
    auto isSpace = [](unsigned char c) {
        return c == 0x20 || (c >= 0x09 && c <= 0x0D);
    };
    std::size_t b = 0, e = s.size();
    while (b < e && isSpace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && isSpace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

OperationResult failure(int code, const std::string& path, const std::string& message) {
    OperationResult r;
    r.status = 0;
    r.errorCode = code;
    r.idempotent = 0;
    r.diagnostics.push_back(Diagnostic{kDiagError, code, path, message});
    return r;
}

int mapValidationCode(int code) {
    switch (code) {
        case static_cast<int>(ValidationCode::Ok): return kCodeOk;
        case static_cast<int>(ValidationCode::Limit): return kCodeLimit;
        case static_cast<int>(ValidationCode::Components): return kCodeComponents;
        case static_cast<int>(ValidationCode::NameInvalid): return kCodeNameInvalid;
        case static_cast<int>(ValidationCode::TemplateRoot): return UI_COMPONENT_ERR_TEMPLATE_ROOT;
        case static_cast<int>(ValidationCode::Props): return UI_COMPONENT_ERR_PROPS;
        case static_cast<int>(ValidationCode::Parts): return UI_COMPONENT_ERR_PARTS;
        case static_cast<int>(ValidationCode::Reference): return UI_COMPONENT_ERR_REFERENCE;
        case static_cast<int>(ValidationCode::DependencyCycle): return UI_COMPONENT_ERR_DEPENDENCY_CYCLE;
        default: return kCodeInternal;
    }
}

int strictJsonErrorCode(ui_strict_json::ErrorKind kind) {
    switch (kind) {
        case ui_strict_json::ErrorKind::DuplicateKey: return kCodeJsonDuplicate;
        case ui_strict_json::ErrorKind::TooDeep: return kCodeJsonDepth;
        case ui_strict_json::ErrorKind::Syntax:
        case ui_strict_json::ErrorKind::InvalidUtf8: return kCodeJsonSyntax;
        default: return kCodeJsonSyntax;
    }
}

class RegistryPartCatalog : public PartCatalog {
public:
    RegistryPartCatalog() {
        for (const PartTypeSpec& spec : PartTypeRegistry::types()) {
            PartTypeInfo ti;
            ti.schema = spec.schema;
            ti.root = spec.root;
            ti.child = spec.child;
            ti.propertyMap = spec.propertyMap;
            for (const PartFieldSpec& f : spec.fields) {
                PartFieldInfo fi;
                fi.path = f.path;
                fi.type = f.type;
                fi.typeRef = f.typeRef;
                fi.runtimeKey = f.runtimeKey;
                fi.enumValues = f.enumValues;
                ti.fields.push_back(std::move(fi));
            }
            types_.push_back(std::move(ti));
        }
    }
    const PartTypeInfo* find(const std::string& schema) const override {
        for (const auto& t : types_)
            if (t.schema == schema) return &t;
        return nullptr;
    }
    bool selfCheck(std::string* err = nullptr) const override {
        if (PartTypeRegistry::selfCheck(err)) return true;
        return false;
    }

private:
    std::vector<PartTypeInfo> types_;
};

bool parseDoc(const std::string& text, std::size_t maxBytes, json& out,
              std::string& path, std::string& msg, int& code) {
    if (text.size() > maxBytes) {
        code = kCodeLimit;
        path.clear();
        msg = "input exceeds maximum size limit";
        return false;
    }
    ui_strict_json::Error err;
    if (!ui_strict_json::parse(text, out, err, 64)) {
        code = strictJsonErrorCode(err.kind);
        path.clear();
        msg = err.message.empty() ? "invalid JSON" : err.message;
        if (err.hasOffset) {
            std::size_t line = 1;
            const std::size_t lim = err.offset > text.size() ? text.size() : err.offset;
            for (std::size_t i = 0; i < lim; ++i)
                if (text[i] == '\n') ++line;
            msg += " (byte " + std::to_string(err.offset + 1) +
                   ", line " + std::to_string(line) + ")";
        }
        return false;
    }
    if (!out.is_object()) {
        code = kCodeJsonSyntax;
        path.clear();
        msg = "top-level JSON must be an object";
        return false;
    }
    return true;
}

} // namespace

ComponentPackageStore::ComponentPackageStore()
    : catalog_(std::make_unique<RegistryPartCatalog>()) {}

ComponentPackageStore::~ComponentPackageStore() = default;

OperationResult ComponentPackageStore::loadPackageJson(
    const std::string& text, const std::string& packageIdOverride,
    const std::string& packageVersionOverride) {
    json doc;
    std::string path, msg;
    int parseCode = 0;
    if (!parseDoc(text, UI_COMPONENT_PACKAGE_MAX_BYTES, doc, path, msg, parseCode))
        return failure(parseCode, path, msg);

    if (!doc.contains(keys::kFormat) || !doc[keys::kFormat].is_string() ||
        doc[keys::kFormat].get<std::string>() != "cornerstone.components")
        return failure(kCodeFormat, "/format", "format must be cornerstone.components");

    if (!doc.contains(keys::kVersion) ||
        !(doc[keys::kVersion].is_number_integer() || doc[keys::kVersion].is_number_unsigned()))
        return failure(kCodeVersion, "/version", "version must be a JSON integer");
    bool versionOne = false;
    if (doc[keys::kVersion].is_number_unsigned())
        versionOne = doc[keys::kVersion].get<std::uint64_t>() == 1u;
    else
        versionOne = doc[keys::kVersion].get<std::int64_t>() == 1;
    if (!versionOne)
        return failure(kCodeVersion, "/version", "unsupported component package version");

    if (doc.contains(keys::kMeta)) {
        const json& meta = doc[keys::kMeta];
        if (!meta.is_object())
            return failure(kCodeMeta, "/meta", "meta must be an object");
        if (meta.contains(keys::kId) && !meta[keys::kId].is_string())
            return failure(kCodeMeta, "/meta/id", "meta.id must be a string");
        if (meta.contains("version") && !meta["version"].is_string())
            return failure(kCodeMeta, "/meta/version", "meta.version must be a string");
    }

    std::string package = trimAscii(packageIdOverride);
    if (package.empty() && doc.contains(keys::kMeta) && doc[keys::kMeta].is_object() &&
        doc[keys::kMeta].contains(keys::kId) && doc[keys::kMeta][keys::kId].is_string())
        package = trimAscii(doc[keys::kMeta][keys::kId].get<std::string>());
    std::string packageVersion = trimAscii(packageVersionOverride);
    if (packageVersion.empty() && doc.contains(keys::kMeta) && doc[keys::kMeta].is_object() &&
        doc[keys::kMeta].contains("version") &&
        doc[keys::kMeta]["version"].is_string())
        packageVersion = trimAscii(doc[keys::kMeta]["version"].get<std::string>());
    if (package.empty() || packageVersion.empty())
        return failure(kCodeIdentity, "/meta", "effective package/packageVersion must be non-empty");

    if (!doc.contains(keys::kComponents) || !doc[keys::kComponents].is_object())
        return failure(kCodeComponents, "/components", "components must be an object");
    const json& components = doc[keys::kComponents];
    if (components.empty())
        return failure(kCodeComponents, "/components", "components must be non-empty");
    if (components.size() > static_cast<std::size_t>(UI_COMPONENT_MAX_COMPONENTS))
        return failure(kCodeLimit, "/components", "too many components");

    ValidationResult vr = validateStandardComponents(components, *catalog_);
    if (!vr.ok) {
        return failure(mapValidationCode(vr.issue.code), vr.issue.path, vr.issue.message);
    }

    std::string hash;
    try {
        hash = ui_component_hash::componentContentHash(components);
    } catch (const std::exception& e) {
        return failure(kCodeInternal, "", std::string("content hash failed: ") + e.what());
    }

    PackageKey key{package, packageVersion};
    auto existing = packages_.find(key);
    if (existing != packages_.end()) {
        if (existing->second.contentHash == hash) {
            OperationResult r;
            r.status = 1;
            r.errorCode = kCodeOk;
            r.idempotent = 1;
            r.package = package;
            r.packageVersion = packageVersion;
            r.contentHash = hash;
            return r;
        }
        return failure(kCodeContentHashConflict, "/components",
                       "same package identity already loaded with different contentHash");
    }
    if (packages_.size() >= static_cast<std::size_t>(UI_COMPONENT_MAX_PACKAGES_PER_INSTANCE))
        return failure(kCodeLimit, "", "too many loaded packages in instance");

    std::vector<std::string> sortedNames;
    sortedNames.reserve(components.size());
    for (auto it = components.begin(); it != components.end(); ++it)
        sortedNames.push_back(it.key());
    std::sort(sortedNames.begin(), sortedNames.end(), byteLess);

    auto newPackages = packages_;
    auto newBindings = bindingsByTarget_;
    PackageRecord rec;
    rec.contentHash = hash;
    rec.components = components;
    rec.sortedSourceNames = sortedNames;
    newPackages.emplace(key, std::move(rec));

    OperationResult result;
    result.status = 1;
    result.errorCode = kCodeOk;
    result.package = package;
    result.packageVersion = packageVersion;
    result.contentHash = hash;
    result.idempotent = 0;
    std::vector<Diagnostic> warnings;
    for (const std::string& name : sortedNames) {
        auto bit = newBindings.find(name);
        if (bit == newBindings.end()) {
            BindingRecord br{package, packageVersion, name, name, true};
            newBindings.emplace(name, br);
            BindingInfo bi{package, packageVersion, name, name, true};
            result.bindings.push_back(std::move(bi));
        } else {
            const BindingRecord& occ = bit->second;
            std::string message = "default binding skipped: " + name +
                " is already bound to " + occ.package + "@" + occ.packageVersion +
                ":" + occ.sourceName;
            warnings.push_back(Diagnostic{kDiagWarning, UI_COMPONENT_WARN_DEFAULT_BINDING_SKIPPED,
                                          "/components/" + ptrEscape(name), message});
        }
    }
    if (newBindings.size() > static_cast<std::size_t>(UI_COMPONENT_MAX_BINDINGS_PER_INSTANCE))
        return failure(kCodeLimit, "", "too many bindings in instance");
    std::sort(result.bindings.begin(), result.bindings.end(),
              [](const BindingInfo& a, const BindingInfo& b) {
                  return byteLess(a.targetName, b.targetName);
              });
    result.diagnostics = std::move(warnings);
    packages_.swap(newPackages);
    bindingsByTarget_.swap(newBindings);
    return result;
}

OperationResult ComponentPackageStore::bindMapJson(const std::string& text) {
    json doc;
    std::string path, msg;
    int parseCode = 0;
    if (!parseDoc(text, UI_COMPONENT_MAP_MAX_BYTES, doc, path, msg, parseCode))
        return failure(parseCode, path, msg);

    if (!doc.contains(keys::kFormat) || !doc[keys::kFormat].is_string() ||
        doc[keys::kFormat].get<std::string>() != "cornerstone.component-map")
        return failure(kCodeFormat, "/format", "format must be cornerstone.component-map");
    if (!doc.contains(keys::kVersion) ||
        !(doc[keys::kVersion].is_number_integer() || doc[keys::kVersion].is_number_unsigned()))
        return failure(kCodeVersion, "/version", "version must be a JSON integer");
    bool mapVersionOne = false;
    if (doc[keys::kVersion].is_number_unsigned())
        mapVersionOne = doc[keys::kVersion].get<std::uint64_t>() == 1u;
    else
        mapVersionOne = doc[keys::kVersion].get<std::int64_t>() == 1;
    if (!mapVersionOne)
        return failure(kCodeVersion, "/version", "unsupported component map version");
    if (!doc.contains(keys::kBindings) || !doc[keys::kBindings].is_array() ||
        doc[keys::kBindings].empty())
        return failure(kCodeMapStructure, "/bindings", "bindings must be a non-empty array");
    const json& bindings = doc[keys::kBindings];
    if (bindings.size() > static_cast<std::size_t>(UI_COMPONENT_MAP_MAX_GROUPS))
        return failure(kCodeLimit, "/bindings", "too many binding groups");

    struct MapGroup {
        std::string package;
        std::string packageVersion;
        std::vector<std::pair<std::string, std::string>> entries;
        std::size_t groupIndex = 0;
    };
    std::vector<MapGroup> groups;
    std::set<std::pair<std::string, std::string>> seenGroups;
    std::size_t totalEntries = 0;
    for (std::size_t i = 0; i < bindings.size(); ++i) {
        const json& g = bindings[i];
        const std::string gpath = "/bindings/" + std::to_string(i);
        if (!g.is_object())
            return failure(kCodeMapStructure, gpath, "binding group must be an object");
        if (!g.contains(keys::kPackage) || !g[keys::kPackage].is_string() ||
            !g.contains(keys::kPackageVersion) || !g[keys::kPackageVersion].is_string())
            return failure(kCodeMapStructure, gpath,
                           "package/packageVersion must be strings");
        const std::string pkg = trimAscii(g[keys::kPackage].get<std::string>());
        const std::string ver = trimAscii(g[keys::kPackageVersion].get<std::string>());
        if (pkg.empty() || ver.empty())
            return failure(kCodeMapStructure, gpath,
                           "package/packageVersion must be non-empty after trim");
        if (!g.contains(keys::kMap) || !g[keys::kMap].is_object() || g[keys::kMap].empty())
            return failure(kCodeMapStructure, gpath + "/map", "map must be a non-empty object");
        MapGroup mg;
        mg.package = pkg;
        mg.packageVersion = ver;
        mg.groupIndex = i;
        for (auto mit = g[keys::kMap].begin(); mit != g[keys::kMap].end(); ++mit) {
            if (!mit.value().is_string())
                return failure(kCodeMapStructure,
                               gpath + "/map/" + ptrEscape(mit.key()),
                               "map values must be strings");
            mg.entries.emplace_back(mit.key(), mit.value().get<std::string>());
        }
        totalEntries += mg.entries.size();
        if (totalEntries > static_cast<std::size_t>(UI_COMPONENT_MAP_MAX_ENTRIES))
            return failure(kCodeLimit, gpath + "/map", "too many mapping entries");
        if (!seenGroups.insert(std::make_pair(pkg, ver)).second)
            return failure(kCodeDuplicateGroup, gpath, "duplicate package/packageVersion group");
        groups.push_back(std::move(mg));
    }

    auto newBindings = bindingsByTarget_;
    auto newExplicit = explicitTargets_;
    std::vector<BindingInfo> added;
    for (const MapGroup& g : groups) {
        const std::string gpath = "/bindings/" + std::to_string(g.groupIndex);
        PackageKey pk{g.package, g.packageVersion};
        auto pit = packages_.find(pk);
        if (pit == packages_.end()) {
            bool samePkg = false;
            for (const auto& kv : packages_) {
                if (kv.first.package == g.package) { samePkg = true; break; }
            }
            if (samePkg)
                return failure(kCodePackageVersionMismatch, gpath + "/packageVersion",
                               "loaded package version mismatch for " + g.package);
            return failure(kCodePackageNotLoaded, gpath + "/package",
                           "component package is not loaded: " + g.package);
        }
        const json& pkgComponents = pit->second.components;
        for (const auto& entry : g.entries) {
            const std::string& sourceName = entry.first;
            const std::string& targetName = entry.second;
            const std::string epath = gpath + "/map/" + ptrEscape(sourceName);
            if (!pkgComponents.contains(sourceName) || !pkgComponents[sourceName].is_object())
                return failure(kCodeUnknownComponent, epath,
                               "source component not found in package: " + sourceName);
            std::string nameErr;
            if (!isValidComponentName(targetName, &nameErr))
                return failure(kCodeTargetNameInvalid, epath,
                               "invalid target component name: " + targetName +
                                   (nameErr.empty() ? "" : " (" + nameErr + ")"));
            SourceKey sk{g.package, g.packageVersion, sourceName};
            auto eit = newExplicit.find(sk);
            if (eit != newExplicit.end()) {
                if (eit->second == targetName) continue;
                return failure(kCodeBindingConflict, epath,
                               "source component already has a different explicit binding");
            }
            bool hasDefault = false;
            auto bit = newBindings.find(sourceName);
            if (bit != newBindings.end() && bit->second.isDefault &&
                bit->second.package == g.package &&
                bit->second.packageVersion == g.packageVersion &&
                bit->second.sourceName == sourceName) {
                hasDefault = true;
            }
            if (hasDefault && targetName == sourceName) continue;
            if (newBindings.find(targetName) != newBindings.end())
                return failure(kCodeTargetConflict, epath,
                               "target name already bound: " + targetName);
            BindingRecord br{g.package, g.packageVersion, sourceName, targetName, false};
            newBindings.emplace(targetName, br);
            newExplicit.emplace(sk, targetName);
            added.push_back(BindingInfo{g.package, g.packageVersion, sourceName, targetName, false});
        }
    }
    if (newBindings.size() > static_cast<std::size_t>(UI_COMPONENT_MAX_BINDINGS_PER_INSTANCE))
        return failure(kCodeLimit, "", "too many bindings in instance");
    std::sort(added.begin(), added.end(),
              [](const BindingInfo& a, const BindingInfo& b) {
                  return byteLess(a.targetName, b.targetName);
              });
    OperationResult result;
    result.status = 1;
    result.errorCode = kCodeOk;
    result.idempotent = added.empty() ? 1 : 0;
    result.bindings = std::move(added);
    bindingsByTarget_.swap(newBindings);
    explicitTargets_.swap(newExplicit);
    return result;
}

bool ComponentPackageStore::hasVisibleBinding(const std::string& name) const {
    return bindingsByTarget_.find(name) != bindingsByTarget_.end();
}

bool ComponentPackageStore::findVisibleBinding(const std::string& name,
                                               ResolvedSource& out) const {
    auto bit = bindingsByTarget_.find(name);
    if (bit == bindingsByTarget_.end()) return false;
    const BindingRecord& br = bit->second;
    PackageKey pk{br.package, br.packageVersion};
    auto pit = packages_.find(pk);
    if (pit == packages_.end()) return false;
    auto cit = pit->second.components.find(br.sourceName);
    if (cit == pit->second.components.end()) return false;
    out.definition = &cit.value();
    out.package = br.package;
    out.packageVersion = br.packageVersion;
    out.sourceName = br.sourceName;
    return true;
}

bool ComponentPackageStore::findPackageSource(const std::string& package,
                                              const std::string& packageVersion,
                                              const std::string& sourceName,
                                              ResolvedSource& out) const {
    PackageKey pk{package, packageVersion};
    auto pit = packages_.find(pk);
    if (pit == packages_.end()) return false;
    auto cit = pit->second.components.find(sourceName);
    if (cit == pit->second.components.end()) return false;
    out.definition = &cit.value();
    out.package = package;
    out.packageVersion = packageVersion;
    out.sourceName = sourceName;
    return true;
}

} // namespace ui_component_package
