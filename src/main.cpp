// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Appearance.h"
#include "Core.h"
#include "Dialogs.h"
#include "Menu.h"
#include "OStimBridge.h"
#include "Settings.h"
#include "Worn.h"

#include <ShlObj.h>
#include <Windows.h>
#include <combaseapi.h>

namespace
{
    std::optional<std::filesystem::path> ResolveLogDirectory()
    {
        PWSTR         buffer = nullptr;
        const HRESULT hr = SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, nullptr, &buffer);
        std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> knownPath(buffer, CoTaskMemFree);
        if (SUCCEEDED(hr) && knownPath) {
            std::filesystem::path path = knownPath.get();
            path /= "My Games";
            std::error_code ec;
            path /= REL::Module::IsVR()                              ? "Skyrim VR" :
                    std::filesystem::exists("steam_api64.dll", ec) ? "Skyrim Special Edition" :
                                                                     "Skyrim Special Edition GOG";
            path /= "SKSE";
            return path;
        }
        return SKSE::log::log_directory();
    }

    void InitLog()
    {
        auto path = ResolveLogDirectory();
        if (!path) {
            return;
        }
        std::error_code ec;
        std::filesystem::create_directories(*path, ec);
        *path /= "SimpleBabyMaking.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        auto logger = std::make_shared<spdlog::logger>("SimpleBabyMaking", std::move(sink));
        logger->set_level(spdlog::level::info);
        logger->flush_on(spdlog::level::info);
        logger->set_pattern("[%H:%M:%S.%e] [%l] %v");
        spdlog::set_default_logger(std::move(logger));
    }
}

SKSEPluginInfo(
    .Version = { 1, 1, 0, 0 },
    .Name = "SimpleBabyMaking",
    .Author = "Saruzoru",
    .StructCompatibility = SKSE::StructCompatibility::Independent,
    .RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary
)

extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSE::LoadInterface* a_skse)
{
    if (!a_skse) {
        return false;
    }

    SKSE::Init(a_skse, { .log = false });
    try {
        InitLog();
    } catch (...) {
    }
    SKSE::log::info("SimpleBabyMaking 1.1.0 loaded, game {} [{}]", a_skse->RuntimeVersion().string(),
        REL::Module::IsVR() ? "VR" : REL::Module::IsAE() ? "AE" : "SE");
    SBM::LoadSettings();

    if (auto* ser = SKSE::GetSerializationInterface()) {
        ser->SetUniqueID('SBMK');
        ser->SetSaveCallback(SBM::Core::Save);
        ser->SetLoadCallback(SBM::Core::Load);
        ser->SetRevertCallback(SBM::Core::Revert);
    }

    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
        switch (a_msg->type) {
        case SKSE::MessagingInterface::kPostLoad:
            SBM::Menu::Install();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            SBM::Appearance::OnDataLoaded();
            SBM::Worn::OnDataLoaded();
            SBM::Core::OnDataLoaded();
            SBM::Dialogs::Install();
            SBM::Core::Install();
            SBM::OStimBridge::Install();
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            SBM::Core::OnPreLoad();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            SBM::Core::OnGameLoaded();
            break;
        default:
            break;
        }
    });
    return true;
}
