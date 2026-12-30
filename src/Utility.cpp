#include "Utility.h"
#include <mutex>
#include <spdlog/sinks/basic_file_sink.h>

bool SetupLog() {
    auto path = SKSE::log::log_directory();
    if (!path) {
        return false;
    }
    *path /= "BannerPhysics.log";
    auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
    auto log = std::make_shared<spdlog::logger>("BannerPhysics", std::move(sink));
    spdlog::set_default_logger(log);
    spdlog::set_level(spdlog::level::info);
    spdlog::flush_on(spdlog::level::info);
    return true;
}

namespace BP {
    std::filesystem::path DataFolder() {
        std::array<wchar_t, 32768> executable{};
        const auto size = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
        if (!size || size >= executable.size()) {
            return {};
        }
        return std::filesystem::path(executable.data()).parent_path() / L"Data";
    }
}

namespace BP::Settings {
    void Apply(const Values& values) {
        bEnableDegradation = values.degradation;
        bEnableMagicDegradation = values.magicDegradation;
        bEnableEnchantedBurnEffect = values.enchantedBurnEffect;
        increaseDegradationKeywords = values.increaseDegradationKeywords;
        triggerBurnKeywords = values.triggerBurnKeywords;
        bEnableInterior = values.interior;
        iMaxPhysicsBanners = values.maxPhysicsBanners;
        fBannerWeightMult = values.bannerWeightMult;
        bDebug = values.debug;
        bEnableTearing = values.tearing;
        fTearStretch = values.tearStretch;
        fTearSeconds = values.tearSeconds;
        iTearHits = values.tearHits;
        iTearSmoothing = values.tearSmoothing;
        bTearSplitWeights = values.tearSplitWeights;
        fTearFray = values.tearFray;
        fFallenPieceSeconds = values.fallenPieceSeconds;
        bClearWalls = values.clearWalls;
    }

    Values Current() {
        Values values;
        values.degradation = bEnableDegradation;
        values.magicDegradation = bEnableMagicDegradation;
        values.enchantedBurnEffect = bEnableEnchantedBurnEffect;
        values.increaseDegradationKeywords = increaseDegradationKeywords;
        values.triggerBurnKeywords = triggerBurnKeywords;
        values.interior = bEnableInterior;
        values.maxPhysicsBanners = iMaxPhysicsBanners;
        values.bannerWeightMult = fBannerWeightMult;
        values.debug = bDebug;
        values.tearing = bEnableTearing;
        values.tearStretch = fTearStretch;
        values.tearSeconds = fTearSeconds;
        values.tearHits = iTearHits;
        values.tearSmoothing = iTearSmoothing;
        values.tearSplitWeights = bTearSplitWeights;
        values.tearFray = fTearFray;
        values.fallenPieceSeconds = fFallenPieceSeconds;
        values.clearWalls = bClearWalls;
        return values;
    }

    std::filesystem::path File() {
        const auto data = DataFolder();
        return data.empty() ? data : data / L"SKSE/Plugins/BannerPhysics.ini";
    }

    void Load() {
        const auto path = File();
        if (path.empty()) {
            logger::warn("Could not locate BannerPhysics.ini; using defaults");
            return;
        }
        if (std::ifstream input(path); input) {
            Apply(Read(input));
        }
    }

    std::string WithSetting(const std::string& text, std::string_view section, std::string_view key,
                            std::string_view value) {
        const std::string newline = text.find("\r\n") != text.npos || text.empty() ? "\r\n" : "\n";
        std::string result;
        bool inSection = false, found = false;
        std::size_t insertAt = std::string::npos;
        for (std::size_t start = 0; start < text.size();) {
            const auto end = std::min(text.find('\n', start), text.size() - 1) + 1;
            std::string line = text.substr(start, end - start);
            start = end;
            const auto content = std::string_view(line).substr(line.starts_with("\xEF\xBB\xBF") ? 3 : 0);
            const auto setting = trim(content.substr(0, content.find_first_of(";#")));
            const auto split = setting.find('=');
            if (setting.starts_with('[') && setting.ends_with(']')) {
                inSection = equal(trim(setting.substr(1, setting.size() - 2)), section);
            } else if (inSection && split != setting.npos && equal(trim(setting.substr(0, split)), key)) {
                const auto from = static_cast<std::size_t>(setting.data() - line.data()) + split + 1;
                const auto to = static_cast<std::size_t>(setting.data() - line.data()) + setting.size();
                line.replace(from, to - from, value);
                found = true;
            }
            result += line;
            if (inSection && !trim(line).empty()) {
                insertAt = result.size();
            }
        }
        if (found) {
            return result;
        }
        std::string added = std::format("{}={}{}", key, value, newline);
        if (insertAt == std::string::npos) {
            added = std::format("[{}]{}{}", section, newline, added);
            insertAt = result.size();
        }
        if (insertAt > 0 && result[insertAt - 1] != '\n') {
            added.insert(0, newline);
        }
        return result.insert(insertAt, added);
    }
}
