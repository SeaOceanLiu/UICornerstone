#pragma once
// CR20261228001：components 规范化 JSON 与 contentHash（域前缀 + SHA-256）。
#include <string>
#include <nlohmann/json.hpp>

namespace ui_component_hash {

// 规范化 JSON 字节：对象键按 UTF-8 字节升序、无空白、确定性字符串/数值输出。
std::string canonicalJson(const nlohmann::json& value);

// lowercase_hex(SHA-256("cornerstone.components.v1\n" || canonicalJson(components)))
std::string componentContentHash(const nlohmann::json& components);

} // namespace ui_component_hash
