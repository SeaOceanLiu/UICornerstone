#pragma once
// CR20261228001：C ABI 边界异常处理 helper（内部头，可被单元测试包含）。
#include <functional>
#include "ComponentPackageStore.h"

namespace ui_component_package {

// 统一 C ABI 异常边界：文件系统/IO -> IO；JSON parse_error -> JSON_SYNTAX；
// 其余 std::exception/bad_alloc/未知异常 -> INTERNAL。
OperationResult withComponentApiBoundary(const std::function<OperationResult()>& op);

} // namespace ui_component_package
