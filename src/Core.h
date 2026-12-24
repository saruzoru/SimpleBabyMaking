// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace SBM::Core
{
    enum class PopupKind : std::uint8_t
    {
        kNaming,
        kProtection,
        kLetter
    };

    struct Popup
    {
        PopupKind     kind{};
        std::uint32_t id{ 0 };
        std::string   body;
        std::string   raceKey;
        bool          female{ false };
        bool          canAdopt{ false };
        std::string   city;
        std::vector<std::string> names;
        std::vector<std::string> seen;
    };

    struct Status
    {
        std::vector<std::string> lines;
        std::vector<std::string> pregnancies;
        std::vector<std::string> children;
        std::vector<std::uint32_t> pregnancyIds;
        std::vector<std::uint32_t> childIds;
    };

    void Install();
    void OnDataLoaded();
    void OnGameLoaded();
    void OnPreLoad();

    void Save(SKSE::SerializationInterface* a_intfc);
    void Load(SKSE::SerializationInterface* a_intfc);
    void Revert(SKSE::SerializationInterface* a_intfc);

    void OnOStimStart(std::int32_t a_thread, std::vector<RE::FormID> a_actors);
    void OnOStimClimax(std::int32_t a_thread, RE::FormID a_climaxer, std::vector<RE::FormID> a_actors, bool a_vaginal);
    void OnOStimStop(std::int32_t a_thread);

    Status GetStatus();

    void TryForBaby(int a_target);
    void DebugTestSpouse(bool a_clear);
    void DebugImpregnate(int a_partner);
    void DebugAdvancePregnancy(std::uint32_t a_key, float a_days);
    void DebugBirthNow(std::uint32_t a_key);
    void DebugAdvanceChild(std::uint32_t a_child, float a_days);
    void DebugSendLetter(std::uint32_t a_child);
    void DebugNamingPopup();
    void DebugRerollCrosshairChild();
    void DebugHouse(int a_house);
    void DebugGoHome();
    void DebugClearPregnancy(std::uint32_t a_key);
    void DebugClearChild(std::uint32_t a_child);
    void PrepareForUninstall();
    void RenameChild(std::uint32_t a_child, const std::string& a_name);
    void ApplyDebuffSettings();
    void RefitClothes();
    void Tell(const std::string& a_text);
}
