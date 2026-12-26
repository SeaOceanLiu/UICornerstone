// CR20261224001：CodeEditor 确定性合成样本生成器（测试与基准共用，xorshift64）
#ifndef CODE_EDITOR_SAMPLE_H
#define CODE_EDITOR_SAMPLE_H

#include <cstdint>
#include <string>
#include <vector>

namespace CodeEditorSample {

struct Sample {
    std::string text;
    int lineCount = 0;
    int longLineIndex = 0;
    int longLineBytes = 0;
};

inline uint64_t nextXorShift64(uint64_t& state) {
    uint64_t x = state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    state = x;
    return x;
}

inline Sample Generate(int targetBytes = 2 * 1024 * 1024,
                       int targetLines = 20000,
                       int longLineBytes = 8192) {
    Sample sample;
    if (targetLines < 3) targetLines = 3;
    if (longLineBytes < 64) longLineBytes = 64;
    if (targetBytes < targetLines * 8 + longLineBytes) targetBytes = targetLines * 8 + longLineBytes;
    sample.lineCount = targetLines;
    sample.longLineIndex = targetLines / 2;
    sample.longLineBytes = longLineBytes;

    uint64_t state = 0x9E3779B97F4A7C15ULL;
    const int normalLines = targetLines - 1;
    const int remainingBytes = targetBytes - (targetLines - 1) - longLineBytes;
    const int avgNormal = normalLines > 0 ? (remainingBytes / normalLines) : 0;

    static const char* kTokens[] = {
        "int", "return", "for", "if", "else", "while", "std::string", "std::vector",
        "value", "count", "index", "result", "data", "buffer", "state", "context",
        "0x1F3A", "42", "1024", "7u", "\"text\\n\"", "'x'", "++", "--", "==", "!=",
        "&&", "||", "->", "::", ";", "(", ")", "{", "}", "<", ">", "+", "-", "*", "/"
    };
    const int tokenCount = static_cast<int>(sizeof(kTokens) / sizeof(kTokens[0]));

    std::vector<std::string> lines;
    lines.reserve(static_cast<size_t>(targetLines));
    for (int i = 0; i < targetLines; ++i) {
        if (i == sample.longLineIndex) {
            std::string line = "int longLine = ";
            const std::string body = "identifier_123 + value_456 + ";
            while (static_cast<int>(line.size()) + 2 < longLineBytes) line += body;
            line += "0;";
            if (static_cast<int>(line.size()) < longLineBytes) {
                line.append(static_cast<size_t>(longLineBytes - static_cast<int>(line.size())), ' ');
            } else if (static_cast<int>(line.size()) > longLineBytes) {
                line.resize(static_cast<size_t>(longLineBytes - 2));
                line += "0;";
            }
            lines.push_back(std::move(line));
            continue;
        }
        int want = avgNormal;
        if (i == targetLines - 1) want = std::max(16, remainingBytes - avgNormal * (normalLines - 1));
        std::string line;
        if (i % 7 == 0) line = "// ";
        else if (i % 11 == 0) line = "#include <vector>";
        else if (i % 5 == 0) line = "    ";
        while (static_cast<int>(line.size()) < want) {
            const uint64_t r = nextXorShift64(state);
            line += kTokens[static_cast<int>(r % static_cast<uint64_t>(tokenCount))];
            if ((r & 3u) == 0u) line += ' ';
        }
        if (static_cast<int>(line.size()) > want) {
            if (want < 16) want = 16;
            line.resize(static_cast<size_t>(want));
        }
        if (line.empty()) line = "x";
        lines.push_back(std::move(line));
    }

    // 精确填充到 targetBytes（仅调整最后一行；保持行数不变）
    size_t total = static_cast<size_t>(targetLines - 1);
    for (const auto& line : lines) total += line.size();
    if (total < static_cast<size_t>(targetBytes)) {
        lines.back().append(static_cast<size_t>(targetBytes) - total, ' ');
    } else if (total > static_cast<size_t>(targetBytes)) {
        size_t need = total - static_cast<size_t>(targetBytes);
        if (need < lines.back().size() && !lines.back().empty()) {
            lines.back().resize(lines.back().size() - need);
        }
    }

    sample.text.reserve(static_cast<size_t>(targetBytes));
    for (int i = 0; i < targetLines; ++i) {
        if (i) sample.text += '\n';
        sample.text += lines[static_cast<size_t>(i)];
    }
    return sample;
}

// 有序/不重叠 50,000 span（每 40 字节 16 字节区间），覆盖主样本
inline std::vector<std::pair<uint32_t, uint32_t>> GenerateOrderedSpans(size_t textSize, int count) {
    std::vector<std::pair<uint32_t, uint32_t>> spans;
    spans.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const uint32_t start = static_cast<uint32_t>(static_cast<size_t>(i) * 40);
        if (static_cast<size_t>(start) + 16 > textSize) break;
        spans.emplace_back(start, start + 16);
    }
    return spans;
}

} // namespace CodeEditorSample

#endif
