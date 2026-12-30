#pragma once
// CR20261228001：自包含 SHA-256（FIPS 180-4），无外部依赖。
#include <cstdint>
#include <string>

namespace ui_sha256 {

std::string hex(const std::string& bytes);

} // namespace ui_sha256
