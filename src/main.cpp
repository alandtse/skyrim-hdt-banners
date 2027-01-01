#include "BannerRuntime.h"
#include "FSMPBridge.h"
#include "SettingsMenu.h"
#include "Utility.h"
#include "BannerDegradation.h"

SKSEPluginInfo(
    .Version = {BANNER_VERSION_MAJOR, BANNER_VERSION_MINOR, BANNER_VERSION_PATCH, 0},
    .Name = "BannerPhysics",
    .Author = "jpsteel, alandtse",
    .StructCompatibility = SKSE::StructCompatibility::Independent,
    .RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary
)

namespace {

    void FSMPMessageHandler(SKSE::MessagingInterface::Message* message) {
        if (message && message->type == hdt::PluginInterface::MSG_STARTUP) {
            BP::connect(static_cast<hdt::PluginInterface*>(message->data));
        }
    }

    void SKSEMessageHandler(SKSE::MessagingInterface::Message* message) {
        if (!message) {
            return;
        }
        switch (message->type) {
            case SKSE::MessagingInterface::kPostLoad:
                if (!SKSE::GetMessagingInterface()->RegisterListener("hdtsmp64", FSMPMessageHandler)) {
                    logger::critical("FSMP messaging unavailable; banners disabled");
                }
                break;
            case SKSE::MessagingInterface::kDataLoaded:
                BP::RegisterSettingsMenu();
                if (!hdt::BannerAlphaShaderBytecode()) {
                    logger::error("Banner alpha shader compilation failed");
                }
                if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
                    holder->AddEventSink<RE::TESCellAttachDetachEvent>(&hdt::BannerRuntime::GetSingleton());
                    holder->AddEventSink<RE::TESSpellCastEvent>(&hdt::BannerRuntime::GetSingleton());
                }
                break;
            case SKSE::MessagingInterface::kNewGame:
            case SKSE::MessagingInterface::kPreLoadGame:
                hdt::BannerRuntime::GetSingleton().QueueBannerDamageReset();
                break;
            default:
                break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    if (!SetupLog()) {
        return false;
    }

    if (skse->IsEditor() || !BP::supportsRuntime(skse->RuntimeVersion())) {
        logger::critical("Unsupported runtime {}; targets are 1.4.15 (VR), 1.5.97, 1.6.x and 1.7.104",
                         skse->RuntimeVersion().string());
        return false;
    }
    SKSE::Init(skse, false);
    BP::Settings::Load();
    logger::info("Banner Physics NG {}.{}.{} loaded (Skyrim {}); https://github.com/alandtse/skyrim-hdt-banners",
                 BANNER_VERSION_MAJOR, BANNER_VERSION_MINOR, BANNER_VERSION_PATCH, skse->RuntimeVersion().string());
    return SKSE::GetMessagingInterface()->RegisterListener(SKSEMessageHandler);
}
