#include "UICornerstoneAPI.h"
#include "ComponentPackageAPIInternal.h"
#include "ComponentPackageStore.h"
#include "UIContext.h"

#include <filesystem>
#include <fstream>
#include <ios>
#include <memory>
#include <new>
#include <thread>
#include <string>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>

struct UIComponentResult {
    ui_component_package::OperationResult res;
    std::vector<UIComponentBindingInfo> cBindings;
    std::vector<UIComponentDiagnostic> cDiagnostics;
};

namespace ui_component_package {
namespace {

OperationResult apiFailure(int code, const std::string& path, const std::string& message) {
    OperationResult r;
    r.status = 0;
    r.errorCode = code;
    r.diagnostics.push_back(Diagnostic{UI_COMPONENT_DIAG_ERROR, code, path, message});
    return r;
}

UIComponentResultHandle makeHandle(OperationResult&& res) {
    try {
        auto h = std::make_unique<UIComponentResult>();
        h->res = std::move(res);
        h->cBindings.reserve(h->res.bindings.size());
        for (const auto& b : h->res.bindings) {
            UIComponentBindingInfo cb;
            cb.package = b.package.c_str();
            cb.packageVersion = b.packageVersion.c_str();
            cb.sourceName = b.sourceName.c_str();
            cb.targetName = b.targetName.c_str();
            cb.isDefault = b.isDefault ? 1 : 0;
            h->cBindings.push_back(cb);
        }
        h->cDiagnostics.reserve(h->res.diagnostics.size());
        for (const auto& d : h->res.diagnostics) {
            UIComponentDiagnostic cd;
            cd.severity = d.severity;
            cd.code = d.code;
            cd.path = d.path.c_str();
            cd.message = d.message.c_str();
            h->cDiagnostics.push_back(cd);
        }
        return h.release();
    } catch (...) {
        return nullptr;
    }
}

UIComponentResultHandle precheckResult(UIInstance instance, bool& ok, OperationResult& out) {
    ok = false;
    if (!instance || !instance->initialized || instance->destroying) {
        out = apiFailure(UI_COMPONENT_ERR_INVALID_ARGUMENT, "", "invalid or uninitialized instance");
        return nullptr;
    }
    if (instance->uiThreadId != std::this_thread::get_id()) {
        out = apiFailure(UI_COMPONENT_ERR_WRONG_THREAD, "", "component package API must be called on UI thread");
        return nullptr;
    }
    if (!instance->componentPackageStore) {
        out = apiFailure(UI_COMPONENT_ERR_INVALID_ARGUMENT, "", "component package store unavailable");
        return nullptr;
    }
    ok = true;
    return nullptr;
}

std::string readFileLimited(const std::string& filePath, std::size_t maxBytes,
                            OperationResult& fail) {
    std::filesystem::path fp = std::filesystem::u8path(filePath);
    std::error_code ec;
    const auto sz = std::filesystem::file_size(fp, ec);
    if (ec) {
        fail = apiFailure(UI_COMPONENT_ERR_IO, "", "cannot read file size: " + ec.message());
        return {};
    }
    if (sz > static_cast<std::uintmax_t>(maxBytes)) {
        fail = apiFailure(UI_COMPONENT_ERR_LIMIT, "", "input file exceeds maximum size limit");
        return {};
    }
    std::ifstream in(fp, std::ios::binary);
    if (!in) {
        fail = apiFailure(UI_COMPONENT_ERR_IO, "", "cannot open file");
        return {};
    }
    std::string data(static_cast<std::size_t>(sz), '\0');
    if (sz > 0 && !in.read(&data[0], static_cast<std::streamsize>(sz))) {
        fail = apiFailure(UI_COMPONENT_ERR_IO, "", "cannot read file");
        return {};
    }
    return data;
}

} // namespace

OperationResult withComponentApiBoundary(const std::function<OperationResult()>& op) {
    try {
        return op();
    } catch (const nlohmann::json::parse_error& e) {
        return apiFailure(UI_COMPONENT_ERR_JSON_SYNTAX, "", e.what());
    } catch (const std::filesystem::filesystem_error& e) {
        return apiFailure(UI_COMPONENT_ERR_IO, "", e.what());
    } catch (const std::ios_base::failure& e) {
        return apiFailure(UI_COMPONENT_ERR_IO, "", e.what());
    } catch (const std::bad_alloc&) {
        return apiFailure(UI_COMPONENT_ERR_INTERNAL, "", "allocation failed");
    } catch (const std::exception& e) {
        return apiFailure(UI_COMPONENT_ERR_INTERNAL, "", e.what());
    } catch (...) {
        return apiFailure(UI_COMPONENT_ERR_INTERNAL, "", "unknown internal error");
    }
}

} // namespace ui_component_package

using namespace ui_component_package;

namespace {

UIComponentResultHandle finishResult(OperationResult&& r) {
    return makeHandle(std::move(r));
}

OperationResult invalidArg(const std::string& msg) {
    return apiFailure(UI_COMPONENT_ERR_INVALID_ARGUMENT, "", msg);
}

} // namespace

extern "C" {

UIComponentResultHandle UICornerstone_LoadComponentPackage(
    UIInstance instance, const char* packageJson,
    const char* packageIdOverride, const char* packageVersionOverride) {
    try {
        OperationResult fail;
        bool ok = false;
        precheckResult(instance, ok, fail);
        if (!ok) return finishResult(std::move(fail));
        if (!packageJson) return finishResult(invalidArg("packageJson is null"));
        OperationResult r = withComponentApiBoundary([&]() {
            return instance->componentPackageStore->loadPackageJson(
                std::string(packageJson),
                packageIdOverride ? std::string(packageIdOverride) : std::string(),
                packageVersionOverride ? std::string(packageVersionOverride) : std::string());
        });
        return finishResult(std::move(r));
    } catch (...) {
        return nullptr;
    }
}

UIComponentResultHandle UICornerstone_LoadComponentPackageFromFile(
    UIInstance instance, const char* filePath,
    const char* packageIdOverride, const char* packageVersionOverride) {
    try {
        OperationResult fail;
        bool ok = false;
        precheckResult(instance, ok, fail);
        if (!ok) return finishResult(std::move(fail));
        if (!filePath) return finishResult(invalidArg("filePath is null"));
        OperationResult r = withComponentApiBoundary([&]() {
            OperationResult readFail;
            std::string data = readFileLimited(filePath, UI_COMPONENT_PACKAGE_MAX_BYTES, readFail);
            if (!readFail.diagnostics.empty()) return readFail;
            return instance->componentPackageStore->loadPackageJson(
                data,
                packageIdOverride ? std::string(packageIdOverride) : std::string(),
                packageVersionOverride ? std::string(packageVersionOverride) : std::string());
        });
        return finishResult(std::move(r));
    } catch (...) {
        return nullptr;
    }
}

UIComponentResultHandle UICornerstone_BindComponentMap(
    UIInstance instance, const char* mapJson) {
    try {
        OperationResult fail;
        bool ok = false;
        precheckResult(instance, ok, fail);
        if (!ok) return finishResult(std::move(fail));
        if (!mapJson) return finishResult(invalidArg("mapJson is null"));
        OperationResult r = withComponentApiBoundary([&]() {
            return instance->componentPackageStore->bindMapJson(std::string(mapJson));
        });
        return finishResult(std::move(r));
    } catch (...) {
        return nullptr;
    }
}

UIComponentResultHandle UICornerstone_BindComponentMapFromFile(
    UIInstance instance, const char* filePath) {
    try {
        OperationResult fail;
        bool ok = false;
        precheckResult(instance, ok, fail);
        if (!ok) return finishResult(std::move(fail));
        if (!filePath) return finishResult(invalidArg("filePath is null"));
        OperationResult r = withComponentApiBoundary([&]() {
            OperationResult readFail;
            std::string data = readFileLimited(filePath, UI_COMPONENT_MAP_MAX_BYTES, readFail);
            if (!readFail.diagnostics.empty()) return readFail;
            return instance->componentPackageStore->bindMapJson(data);
        });
        return finishResult(std::move(r));
    } catch (...) {
        return nullptr;
    }
}

void UICornerstone_FreeComponentResult(UIComponentResultHandle result) {
    delete result;
}

int UICornerstone_ComponentResult_GetStatus(UIComponentResultHandle result) {
    return result ? result->res.status : 0;
}

int UICornerstone_ComponentResult_GetErrorCode(UIComponentResultHandle result) {
    return result ? result->res.errorCode : 0;
}

int UICornerstone_ComponentResult_GetIdempotent(UIComponentResultHandle result) {
    return result ? result->res.idempotent : 0;
}

const char* UICornerstone_ComponentResult_GetString(UIComponentResultHandle result, int field) {
    if (!result) return nullptr;
    switch (field) {
        case UI_COMPONENT_RESULT_PACKAGE: return result->res.package.c_str();
        case UI_COMPONENT_RESULT_PACKAGE_VERSION: return result->res.packageVersion.c_str();
        case UI_COMPONENT_RESULT_CONTENT_HASH: return result->res.contentHash.c_str();
        default: return nullptr;
    }
}

int UICornerstone_ComponentResult_GetBindingCount(UIComponentResultHandle result) {
    return result ? static_cast<int>(result->cBindings.size()) : 0;
}

const UIComponentBindingInfo* UICornerstone_ComponentResult_GetBinding(
    UIComponentResultHandle result, int index) {
    if (!result || index < 0 || static_cast<std::size_t>(index) >= result->cBindings.size())
        return nullptr;
    return &result->cBindings[static_cast<std::size_t>(index)];
}

int UICornerstone_ComponentResult_GetDiagnosticCount(UIComponentResultHandle result) {
    return result ? static_cast<int>(result->cDiagnostics.size()) : 0;
}

const UIComponentDiagnostic* UICornerstone_ComponentResult_GetDiagnostic(
    UIComponentResultHandle result, int index) {
    if (!result || index < 0 || static_cast<std::size_t>(index) >= result->cDiagnostics.size())
        return nullptr;
    return &result->cDiagnostics[static_cast<std::size_t>(index)];
}

} // extern "C"
