#pragma once
// CR20261228001：严格 JSON 解析入口（组件包/映射表共用）。
// 在 nlohmann 解析基础上强制：UTF-8 合法、任意对象重复键拒绝、最大嵌套深度。
#include <cstddef>
#include <string>
#include <nlohmann/json.hpp>

namespace ui_strict_json {

enum class ErrorKind {
    None = 0,
    Syntax,
    DuplicateKey,
    TooDeep,
    InvalidUtf8,
};

struct Error {
    ErrorKind kind = ErrorKind::None;
    std::size_t offset = 0; // 0-based 原始输入字节偏移（含 BOM）
    bool hasOffset = false;
    std::string key;
    std::string message;
};

// 输入可为带单个 UTF-8 BOM 的文本；成功时 out 为解析后的 JSON。
bool parse(const std::string& input, nlohmann::json& out, Error& err, int maxDepth = 64);

// 严格 UTF-8 校验（拒绝过长编码/代理码点/截断/超过 U+10FFFF）。
bool isValidUtf8(const std::string& s);

} // namespace ui_strict_json
