#include "SettingsMenu.h"
#include "BannerRuntime.h"
#include "Utility.h"

#include <variant>

// The header passes a wide string to GetModuleHandle, which needs the W variant in a build without UNICODE.
#pragma push_macro("GetModuleHandle")
#undef GetModuleHandle
#define GetModuleHandle GetModuleHandleW
#pragma warning(push, 0)
#pragma warning(disable : 4996)
#include "SKSEMenuFramework.h"
#include <EmbedLicenses/MenuPage.h>
#pragma warning(pop)
#pragma pop_macro("GetModuleHandle")

namespace BP {
    namespace {
        using Settings::Values;

        struct Option {
            const char* section;
            const char* key;
            const char* label;
            const char* tip;
            std::variant<bool Values::*, int Values::*, float Values::*> member;
            float min = 0;
            float max = 1;
            bool rebuild = false;
        };

        struct Group {
            const char* title;
            std::vector<Option> options;
        };

        const std::vector<Group> groups{
            {"Physics",
             {{"General", "bEnableInterior", "Banners indoors", "Off: only banners outdoors move.", &Values::interior},
              {"General", "iMaxPhysicsBanners", "Moving banners at once",
               "The nearest ones move, the others hang still. Lower it if banners cost too much performance.",
               &Values::maxPhysicsBanners, 0, 256, true},
              {"General", "fBannerWeightMult", "Banner weight", "Lower is lighter, higher is heavier.",
               &Values::bannerWeightMult, .1f, 5, true},
              {"General", "bClearWalls", "Keep banners out of walls",
               "Moves banners that hang inside a wall in front of it. Turning it off shows once the area reloads.",
               &Values::clearWalls, 0, 1, true}}},
            {"Damage",
             {{"General", "bEnableDegradation", "Cuts and dirt",
               "Hits damage banners. Tearing needs this. Turning it off repairs them.", &Values::degradation},
              {"Magic", "bEnableMagicDegradation", "Spells damage banners", "Off: only weapons do.",
               &Values::magicDegradation},
              {"Magic", "bEnableEnchantedBurnEffect", "Enchanted weapons burn banners",
               "Fire and shock enchantments leave burning edges.", &Values::enchantedBurnEffect}}},
            {"Tearing",
             {{"General", "bEnableTearing", "Weapons tear the cloth",
               "Cuts really separate the cloth, and loose pieces fall. Changing this repairs all banners.",
               &Values::tearing, 0, 1, true},
              {"General", "iTearHits", "Hits before it tears", "How many weapon hits a banner takes first.",
               &Values::tearHits, 1, 20},
              {"General", "fFallenPieceSeconds", "Fallen pieces stay (seconds)", "0 keeps them.",
               &Values::fallenPieceSeconds, 0, 600},
              {"General", "fTearFray", "Fraying", "How far threads stick out of a torn edge. 0 is a clean cut.",
               &Values::tearFray, 0, 10, true}}},
            {"Advanced",
             {{"General", "fTearStretch", "Stretch before it rips",
               "How many times its longest length the cloth can be pulled.", &Values::tearStretch, 1.1f, 10},
              {"General", "fTearSeconds", "Seconds overstretched before it rips", "0 rips at once.",
               &Values::tearSeconds, 0, 10},
              {"General", "iTearSmoothing", "Torn edge smoothing", "Higher follows the cloth more closely.",
               &Values::tearSmoothing, 0, 16, true},
              {"General", "bTearSplitWeights", "Separate pieces fully",
               "Off: torn edges can still be pulled by the other side. Only matters with Fraying at 0.",
               &Values::tearSplitWeights, 0, 1, true},
              {"General", "bDebug", "Extra log messages", "Writes wall checks to BannerPhysics.log.",
               &Values::debug}}}};

        // Only the menu's thread uses this copy.
        Values shown;
        std::atomic<bool> saveFailed = false;

        std::string Text(bool value) {
            return value ? "1" : "0";
        }

        template <class T> std::string Text(T value) {
            return std::format("{}", value);
        }

        bool Save(const std::vector<std::array<std::string, 3>>& changes) {
            const auto path = Settings::File();
            if (path.empty()) {
                return false;
            }
            std::string text;
            if (std::error_code error; std::filesystem::exists(path, error)) {
                std::ifstream input(path, std::ios::binary);
                text.assign(std::istreambuf_iterator<char>(input), {});
                if (!input) {
                    return false;
                }
            }
            for (const auto& [section, key, value] : changes) {
                text = Settings::WithSetting(text, section, key, value);
            }
            std::ofstream output(path, std::ios::binary);
            output << text;
            output.close();
            return static_cast<bool>(output);
        }

        void Change(const Values& values) {
            const auto before = Settings::Current();
            std::vector<std::array<std::string, 3>> changes;
            bool rebuild = false;
            for (const auto& group : groups) {
                for (const auto& option : group.options) {
                    std::visit(
                        [&](auto member) {
                            if (before.*member != values.*member) {
                                changes.push_back({option.section, option.key, Text(values.*member)});
                                rebuild |= option.rebuild;
                            }
                        },
                        option.member);
                }
            }
            if (changes.empty()) {
                return;
            }
            Settings::Apply(values);
            auto& runtime = hdt::BannerRuntime::GetSingleton();
            if (before.tearing != values.tearing) {
                runtime.QueueBannerDamageReset();
            }
            if (rebuild) {
                runtime.QueueBannerRebuild();
            }
            saveFailed = !Save(changes);
            if (saveFailed) {
                logger::warn("Could not save BannerPhysics.ini");
            }
        }

        // The menu draws on the render thread; the game reads the settings on the main thread.
        void Commit() {
            SKSE::GetTaskInterface()->AddTask([values = shown] {
                Change(values);
            });
        }

        // Returns true once an edit is finished, so dragging a slider doesn't rebuild the banners all the time.
        bool Draw(const Option& option) {
            bool done = false;
            if (const auto* flag = std::get_if<bool Values::*>(&option.member)) {
                done = ImGuiMCP::Checkbox(option.label, &(shown.**flag));
            } else {
                ImGuiMCP::SetNextItemWidth(300);
                if (const auto* count = std::get_if<int Values::*>(&option.member)) {
                    ImGuiMCP::SliderInt(option.label, &(shown.**count), static_cast<int>(option.min),
                                        static_cast<int>(option.max), "%d", ImGuiMCP::ImGuiSliderFlags_AlwaysClamp);
                } else {
                    ImGuiMCP::SliderFloat(option.label, &(shown.*std::get<float Values::*>(option.member)), option.min,
                                          option.max, "%.2f", ImGuiMCP::ImGuiSliderFlags_AlwaysClamp);
                }
                done = ImGuiMCP::IsItemDeactivatedAfterEdit();
            }
            if (ImGuiMCP::IsItemHovered()) {
                ImGuiMCP::SetTooltip("%s", option.tip);
            }
            return done;
        }

        void __stdcall Render() {
            bool changed = false;
            for (const auto& group : groups) {
                ImGuiMCP::SeparatorText(group.title);
                for (const auto& option : group.options) {
                    changed |= Draw(option);
                }
            }
            ImGuiMCP::Separator();
            if (ImGuiMCP::Button("Reset to defaults")) {
                Values defaults;
                defaults.increaseDegradationKeywords = shown.increaseDegradationKeywords;
                defaults.triggerBurnKeywords = shown.triggerBurnKeywords;
                shown = defaults;
                changed = true;
            }
            ImGuiMCP::TextWrapped("%s", saveFailed ? "Could not save BannerPhysics.ini. Changes last until you quit."
                                                   : "Changes are saved to BannerPhysics.ini and apply right away.");
            if (changed) {
                Commit();
            }
        }
    }

    void RegisterSettingsMenu() {
        menuFramework = GetModuleHandleW(L"SKSEMenuFramework");
        if (!menuFramework) {
            logger::info("SKSE Menu Framework not installed; settings can only be changed in BannerPhysics.ini");
            return;
        }
        shown = Settings::Current();
        SKSEMenuFramework::SetSection("Banner Physics NG");
        SKSEMenuFramework::AddSectionItem("Settings", Render);
        EmbedLicenses::AddMenuPage({"Banner Physics was made by jpsteel. Banner Physics NG is a modified version, "
                                        "licensed under the GPL-3.0 and without any warranty.",
                                        "Original: https://github.com/jpsteel/skyrim-hdt-banners",
                                        "This version: https://github.com/alandtse/skyrim-hdt-banners"});
    }
}
