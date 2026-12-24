// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace SBM
{
    enum class SceneFilter : int
    {
        kAnyHetero = 0,
        kVaginalOnly = 1
    };

    enum class RaceRule : int
    {
        kFiftyFifty = 0,
        kMother = 1,
        kFather = 2,
        kBeast = 3
    };

    struct Range
    {
        float lo, hi;
    };

    namespace Limits
    {
        inline constexpr Range kPercent{ 0.0f, 100.0f };
        inline constexpr Range kSlow{ 0.0f, 90.0f };
        inline constexpr Range kPregnancyDays{ 1.0f, 365.0f };
        inline constexpr Range kGrowthDays{ 0.0f, 3650.0f };
        inline constexpr Range kRecoveryDays{ 0.0f, 60.0f };
        inline constexpr Range kBodySize{ 0.0f, 3.0f };
    }

    struct Settings
    {
        std::atomic<bool>  enabled{ true };

        std::atomic<bool>  ostim{ true };
        std::atomic<int>   sceneFilter{ 0 };
        std::atomic<float> spouseChance{ 25.0f };
        std::atomic<float> nonSpouseChance{ 10.0f };
        std::atomic<bool>  protectionPrompt{ false };

        std::atomic<bool>  sleepWithSpouse{ true };
        std::atomic<bool>  askPartner{ true };
        std::atomic<float> askChance{ 100.0f };

        std::atomic<float> pregnancyDays{ 30.0f };
        std::atomic<float> growthDays{ 90.0f };
        std::atomic<float> recoveryDays{ 0.0f };
        std::atomic<float> bellyScale{ 1.0f };
        std::atomic<float> breastScale{ 0.35f };
        std::atomic<bool>  notifyConception{ true };
        std::atomic<bool>  overdueDebuff{ true };
        std::atomic<float> slowPercent{ 15.0f };
        std::atomic<float> staminaPercent{ 35.0f };
        std::atomic<float> magickaPercent{ 25.0f };

        std::atomic<int>   raceRule{ 3 };
        std::atomic<bool>  blockMissingRace{ false };
        std::atomic<bool>  fitClothes{ true };

        std::string bellyMorph{ "PregnancyBelly" };
        std::string breastMorph{ "Breasts" };
    };

    Settings& GetSettings();
    void      LoadSettings();
    bool      SaveSettings();
}
