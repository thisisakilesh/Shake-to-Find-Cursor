#include "core/UserSettings.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <sstream>

namespace shakecursor::core {
namespace {

constexpr std::size_t kMaxConfigBytes = 64 * 1024;  // 64 KB hard ceiling

bool isFiniteDouble(double v) noexcept {
    return std::isfinite(v);
}

void skipWhitespace(std::string_view s, std::size_t& pos) noexcept {
    while (pos < s.size() &&
           (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\r' || s[pos] == '\n')) {
        ++pos;
    }
}

bool parseJsonString(std::string_view s, std::size_t& pos, std::string& out) {
    skipWhitespace(s, pos);
    if (pos >= s.size() || s[pos] != '"') {
        return false;
    }
    ++pos;
    out.clear();
    while (pos < s.size()) {
        const char ch = s[pos++];
        if (ch == '"') {
            return true;
        }
        if (ch == '\\') {
            if (pos >= s.size()) {
                return false;
            }
            const char esc = s[pos++];
            switch (esc) {
                case '"':  out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/'); break;
                case 'b':  out.push_back('\b'); break;
                case 'f':  out.push_back('\f'); break;
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case 't':  out.push_back('\t'); break;
                default:   return false;
            }
        } else if (static_cast<unsigned char>(ch) < 0x20) {
            return false;  // unescaped control char
        } else {
            out.push_back(ch);
        }
    }
    return false;
}

bool parseJsonBool(std::string_view s, std::size_t& pos, bool& out) {
    skipWhitespace(s, pos);
    if (s.substr(pos, 4) == "true") {
        pos += 4;
        out = true;
        return true;
    }
    if (s.substr(pos, 5) == "false") {
        pos += 5;
        out = false;
        return true;
    }
    return false;
}

bool parseJsonNumber(std::string_view s, std::size_t& pos, double& out) {
    skipWhitespace(s, pos);
    const std::size_t start = pos;
    while (pos < s.size() &&
           (std::isdigit(static_cast<unsigned char>(s[pos])) ||
            s[pos] == '-' || s[pos] == '+' || s[pos] == '.' ||
            s[pos] == 'e' || s[pos] == 'E')) {
        ++pos;
    }
    if (pos == start) {
        return false;
    }
    std::string token(s.substr(start, pos - start));
    char* endPtr = nullptr;
    const double val = std::strtod(token.c_str(), &endPtr);
    if (endPtr != token.c_str() + token.size()) {
        return false;
    }
    out = val;
    return true;
}

bool skipUnknownJsonValue(std::string_view s, std::size_t& pos) {
    skipWhitespace(s, pos);
    if (pos >= s.size()) {
        return false;
    }
    if (s[pos] == '"') {
        std::string ignored;
        return parseJsonString(s, pos, ignored);
    }
    if (s[pos] == 't' || s[pos] == 'f') {
        bool ignored = false;
        return parseJsonBool(s, pos, ignored);
    }
    if (s.substr(pos, 4) == "null") {
        pos += 4;
        return true;
    }
    if (s[pos] == '{' || s[pos] == '[') {
        const char openCh = s[pos];
        const char closeCh = (openCh == '{') ? '}' : ']';
        int depth = 1;
        ++pos;
        bool inStr = false;
        while (pos < s.size() && depth > 0) {
            const char c = s[pos++];
            if (inStr) {
                if (c == '\\' && pos < s.size()) {
                    ++pos;
                } else if (c == '"') {
                    inStr = false;
                }
            } else {
                if (c == '"') {
                    inStr = true;
                } else if (c == openCh) {
                    ++depth;
                } else if (c == closeCh) {
                    --depth;
                }
            }
        }
        return depth == 0;
    }
    // Attempt numeric or invalid literal (e.g. NaN / Infinity).
    double ignored = 0.0;
    if (parseJsonNumber(s, pos, ignored)) {
        return true;
    }
    return false;
}

std::string escapeJson(std::string_view in) {
    std::string out;
    out.reserve(in.size() + 2);
    for (char ch : in) {
        switch (ch) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out.push_back(ch); break;
        }
    }
    return out;
}

bool checkRange(double& val, double minV, double maxV, double fallback,
                const char* field, std::vector<std::string>& warnings) {
    if (!isFiniteDouble(val) || val < minV || val > maxV) {
        warnings.push_back(std::string("Invalid ") + field + "; reverted to default");
        val = fallback;
        return true;
    }
    return false;
}

}  // namespace

bool UserSettings::validateAndRepair(UserSettings& s, std::vector<std::string>& warnings) {
    const UserSettings def = defaults();
    bool repaired = false;

    repaired |= checkRange(s.activationThreshold, 0.1, 1.0, def.activationThreshold,
                           "activation_threshold", warnings);
    repaired |= checkRange(s.deactivationThreshold, 0.0, 0.99, def.deactivationThreshold,
                           "deactivation_threshold", warnings);
    if (s.deactivationThreshold >= s.activationThreshold) {
        warnings.emplace_back("deactivation_threshold >= activation_threshold; reverted both to defaults");
        s.activationThreshold = def.activationThreshold;
        s.deactivationThreshold = def.deactivationThreshold;
        repaired = true;
    }

    repaired |= checkRange(s.cooldownMs, 50.0, 5000.0, def.cooldownMs, "cooldown_ms", warnings);
    repaired |= checkRange(s.microBinMs, 1.0, 20.0, def.microBinMs, "micro_bin_ms", warnings);
    repaired |= checkRange(s.targetScale, 1.5, 8.0, def.targetScale, "target_scale", warnings);
    repaired |= checkRange(s.appearDurationMs, 0.0, 2000.0, def.appearDurationMs, "appear_duration_ms", warnings);
    repaired |= checkRange(s.holdDurationMs, 0.0, 10000.0, def.holdDurationMs, "hold_duration_ms", warnings);
    repaired |= checkRange(s.disappearDurationMs, 0.0, 2000.0, def.disappearDurationMs, "disappear_duration_ms", warnings);

    if (s.preferredVisibilityBackend != "magnification" &&
        s.preferredVisibilityBackend != "none") {
        warnings.emplace_back("Unknown preferred_visibility_backend; reverted to magnification");
        s.preferredVisibilityBackend = def.preferredVisibilityBackend;
        repaired = true;
    }

    return !repaired;
}

std::string UserSettings::serializeJson(const UserSettings& s) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "{\n"
        << "  \"enabled\": " << (s.enabled ? "true" : "false") << ",\n"
        << "  \"launch_at_startup\": " << (s.launchAtStartup ? "true" : "false") << ",\n"
        << "  \"activation_threshold\": " << s.activationThreshold << ",\n"
        << "  \"deactivation_threshold\": " << s.deactivationThreshold << ",\n"
        << "  \"cooldown_ms\": " << s.cooldownMs << ",\n"
        << "  \"micro_bin_ms\": " << s.microBinMs << ",\n"
        << "  \"ignore_while_mouse_button_down\": " << (s.ignoreWhileMouseButtonDown ? "true" : "false") << ",\n"
        << "  \"target_scale\": " << s.targetScale << ",\n"
        << "  \"appear_duration_ms\": " << s.appearDurationMs << ",\n"
        << "  \"hold_duration_ms\": " << s.holdDurationMs << ",\n"
        << "  \"disappear_duration_ms\": " << s.disappearDurationMs << ",\n"
        << "  \"preferred_visibility_backend\": \"" << escapeJson(s.preferredVisibilityBackend) << "\",\n"
        << "  \"allow_visibility_fallback\": " << (s.allowVisibilityFallback ? "true" : "false") << "\n"
        << "}\n";
    return oss.str();
}

bool UserSettings::parseJson(std::string_view jsonText,
                             UserSettings& outSettings,
                             std::vector<std::string>& warnings) {
    outSettings = defaults();
    warnings.clear();

    if (jsonText.size() > kMaxConfigBytes) {
        warnings.emplace_back("Configuration file exceeds 64 KB limit; using defaults");
        return false;
    }

    std::size_t pos = 0;
    skipWhitespace(jsonText, pos);
    if (pos >= jsonText.size() || jsonText[pos] != '{') {
        warnings.emplace_back("Malformed configuration JSON (expected '{'); using defaults");
        return false;
    }
    ++pos;

    skipWhitespace(jsonText, pos);
    if (pos < jsonText.size() && jsonText[pos] == '}') {
        ++pos;
        skipWhitespace(jsonText, pos);
        return pos == jsonText.size();
    }

    while (pos < jsonText.size()) {
        std::string key;
        if (!parseJsonString(jsonText, pos, key)) {
            warnings.emplace_back("Malformed configuration JSON key; using repaired defaults");
            validateAndRepair(outSettings, warnings);
            return false;
        }
        skipWhitespace(jsonText, pos);
        if (pos >= jsonText.size() || jsonText[pos] != ':') {
            warnings.emplace_back("Malformed configuration JSON (expected ':'); using repaired defaults");
            validateAndRepair(outSettings, warnings);
            return false;
        }
        ++pos;
        skipWhitespace(jsonText, pos);

        bool ok = false;
        if (key == "enabled") {
            ok = parseJsonBool(jsonText, pos, outSettings.enabled);
        } else if (key == "launch_at_startup") {
            ok = parseJsonBool(jsonText, pos, outSettings.launchAtStartup);
        } else if (key == "activation_threshold") {
            ok = parseJsonNumber(jsonText, pos, outSettings.activationThreshold);
        } else if (key == "deactivation_threshold") {
            ok = parseJsonNumber(jsonText, pos, outSettings.deactivationThreshold);
        } else if (key == "cooldown_ms") {
            ok = parseJsonNumber(jsonText, pos, outSettings.cooldownMs);
        } else if (key == "micro_bin_ms") {
            ok = parseJsonNumber(jsonText, pos, outSettings.microBinMs);
        } else if (key == "ignore_while_mouse_button_down") {
            ok = parseJsonBool(jsonText, pos, outSettings.ignoreWhileMouseButtonDown);
        } else if (key == "target_scale") {
            ok = parseJsonNumber(jsonText, pos, outSettings.targetScale);
        } else if (key == "appear_duration_ms") {
            ok = parseJsonNumber(jsonText, pos, outSettings.appearDurationMs);
        } else if (key == "hold_duration_ms") {
            ok = parseJsonNumber(jsonText, pos, outSettings.holdDurationMs);
        } else if (key == "disappear_duration_ms") {
            ok = parseJsonNumber(jsonText, pos, outSettings.disappearDurationMs);
        } else if (key == "preferred_visibility_backend") {
            ok = parseJsonString(jsonText, pos, outSettings.preferredVisibilityBackend);
        } else if (key == "allow_visibility_fallback") {
            ok = parseJsonBool(jsonText, pos, outSettings.allowVisibilityFallback);
        } else {
            warnings.push_back("Ignoring unknown configuration key: " + key);
            ok = skipUnknownJsonValue(jsonText, pos);
        }

        if (!ok) {
            warnings.push_back("Malformed value for key '" + key + "'; using default");
            validateAndRepair(outSettings, warnings);
            return false;
        }

        skipWhitespace(jsonText, pos);
        if (pos >= jsonText.size()) {
            warnings.emplace_back("Unexpected end of configuration JSON");
            validateAndRepair(outSettings, warnings);
            return false;
        }
        if (jsonText[pos] == ',') {
            ++pos;
            continue;
        }
        if (jsonText[pos] == '}') {
            ++pos;
            break;
        }
        warnings.emplace_back("Malformed configuration JSON (expected ',' or '}')");
        validateAndRepair(outSettings, warnings);
        return false;
    }

    skipWhitespace(jsonText, pos);
    if (pos != jsonText.size()) {
        warnings.emplace_back("Trailing characters after JSON object");
        validateAndRepair(outSettings, warnings);
        return false;
    }

    validateAndRepair(outSettings, warnings);
    return true;
}

detection::ShakeDetectorConfig UserSettings::toDetectorConfig() const noexcept {
    detection::ShakeDetectorConfig cfg;
    cfg.activationThreshold = activationThreshold;
    cfg.deactivationThreshold = deactivationThreshold;
    cfg.cooldownDurationNs = static_cast<std::uint64_t>(std::llround(cooldownMs * 1e6));
    cfg.microBinDurationNs = static_cast<std::uint64_t>(std::llround(microBinMs * 1e6));
    cfg.ignoreWhileMouseButtonDown = ignoreWhileMouseButtonDown;
    return cfg;
}

rendering::OverlayConfig UserSettings::toOverlayConfig() const noexcept {
    rendering::OverlayConfig cfg;
    cfg.enlargedScale = targetScale;
    cfg.appearDurationMs = appearDurationMs;
    cfg.holdTimeoutMs = holdDurationMs;
    cfg.disappearDurationMs = disappearDurationMs;
    return rendering::OverlayConfig::clamped(cfg);
}

}  // namespace shakecursor::core
