// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Settings.h"

#include <Windows.h>

#include <charconv>

namespace SBM
{
    namespace
    {
        constexpr const wchar_t* kIni = L"Data\\SKSE\\Plugins\\SimpleBabyMaking.ini";

        std::wstring W(const char* s) { return std::wstring(s, s + std::strlen(s)); }

        std::string ReadS(const char* sec, const char* key, const std::string& def)
        {
            wchar_t buf[128]{};
            GetPrivateProfileStringW(W(sec).c_str(), W(key).c_str(), L"", buf, 128, kIni);
            std::string out;
            for (const wchar_t* p = buf; *p; ++p) {
                out.push_back(static_cast<char>(*p));
            }
            return out.empty() ? def : out;
        }

        std::optional<float> Number(std::string a_text)
        {
            std::ranges::replace(a_text, ',', '.');
            float f = 0.0f;
            const auto result = std::from_chars(a_text.data(), a_text.data() + a_text.size(), f);
            return result.ec == std::errc{} && std::isfinite(f) ? std::optional<float>(f) : std::nullopt;
        }

        void Unreadable(const char* sec, const char* key, const std::string& a_text)
        {
            SKSE::log::warn("SimpleBabyMaking.ini, [{}] {}: '{}' is not understood, the default is used", sec, key, a_text);
        }

        float ReadF(const char* sec, const char* key, float def, Range a_range)
        {
            const auto text = ReadS(sec, key, {});
            if (text.empty()) {
                return def;
            }
            const auto f = Number(text);
            if (!f) {
                Unreadable(sec, key, text);
                return def;
            }
            const float out = std::clamp(*f, a_range.lo, a_range.hi);
            if (out != *f) {
                SKSE::log::warn("SimpleBabyMaking.ini, [{}] {}: {} is outside {} to {}, {} is used", sec, key, text, a_range.lo,
                    a_range.hi, out);
            }
            return out;
        }

        int ReadI(const char* sec, const char* key, int def, int lo, int hi)
        {
            return static_cast<int>(ReadF(sec, key, static_cast<float>(def), { static_cast<float>(lo), static_cast<float>(hi) }));
        }

        bool ReadB(const char* sec, const char* key, bool def)
        {
            const auto text = ReadS(sec, key, {});
            if (text.empty()) {
                return def;
            }
            std::string word = text;
            std::ranges::transform(word, word.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (word == "true" || word == "yes" || word == "on") {
                return true;
            }
            if (word == "false" || word == "no" || word == "off") {
                return false;
            }
            if (const auto f = Number(text)) {
                return *f != 0.0f;
            }
            Unreadable(sec, key, text);
            return def;
        }

        DWORD g_error{ 0 };

        void Write(const char* sec, const char* key, const std::string& v)
        {
            if (!WritePrivateProfileStringW(W(sec).c_str(), W(key).c_str(), W(v.c_str()).c_str(), kIni) && !g_error) {
                g_error = std::max<DWORD>(GetLastError(), 1);
            }
        }
        void WriteF(const char* sec, const char* key, float v) { Write(sec, key, fmt::format("{:.2f}", v)); }
        void WriteB(const char* sec, const char* key, bool v) { Write(sec, key, v ? "1" : "0"); }
        void WriteI(const char* sec, const char* key, int v) { Write(sec, key, std::to_string(v)); }
    }

    Settings& GetSettings()
    {
        static Settings s;
        return s;
    }

    void LoadSettings()
    {
        auto& s = GetSettings();
        s.enabled = ReadB("General", "bEnabled", true);
        s.ostim = ReadB("OStim", "bOStim", true);
        s.sceneFilter = ReadI("OStim", "iSceneFilter", 0, 0, 1);
        s.spouseChance = ReadF("OStim", "fSpouseChance", 25.0f, Limits::kPercent);
        s.nonSpouseChance = ReadF("OStim", "fNonSpouseChance", 10.0f, Limits::kPercent);
        s.protectionPrompt = ReadB("OStim", "bProtectionPrompt", false);
        s.sleepWithSpouse = ReadB("NonOStim", "bSleepWithSpouse", true);
        s.askPartner = ReadB("NonOStim", "bAskPartner", true);
        s.askChance = ReadF("NonOStim", "fAskChance", 100.0f, Limits::kPercent);
        s.pregnancyDays = ReadF("Pregnancy", "fPregnancyDays", 30.0f, Limits::kPregnancyDays);
        s.growthDays = ReadF("Pregnancy", "fGrowthDays", 90.0f, Limits::kGrowthDays);
        s.recoveryDays = ReadF("Pregnancy", "fRecoveryDays", 0.0f, Limits::kRecoveryDays);
        s.bellyScale = ReadF("Pregnancy", "fBellyScale", 1.0f, Limits::kBodySize);
        s.breastScale = ReadF("Pregnancy", "fBreastScale", 0.35f, Limits::kBodySize);
        s.notifyConception = ReadB("Pregnancy", "bNotifyConception", true);
        s.overdueDebuff = ReadB("Pregnancy", "bOverdueDebuff", true);
        s.slowPercent = ReadF("Pregnancy", "fSlowPercent", 15.0f, Limits::kSlow);
        s.staminaPercent = ReadF("Pregnancy", "fStaminaPercent", 35.0f, Limits::kPercent);
        s.magickaPercent = ReadF("Pregnancy", "fMagickaPercent", 25.0f, Limits::kPercent);
        s.raceRule = ReadI("Races", "iRaceRule", 3, 0, 3);
        s.blockMissingRace = ReadB("Races", "bBlockMissingRace", false);
        s.fitClothes = ReadB("Morphs", "bFitClothes", true);
        s.bellyMorph = ReadS("Morphs", "sBellyMorph", "PregnancyBelly");
        s.breastMorph = ReadS("Morphs", "sBreastMorph", "Breasts");
    }

    bool SaveSettings()
    {
        auto& s = GetSettings();
        g_error = 0;
        WriteB("General", "bEnabled", s.enabled);
        WriteB("OStim", "bOStim", s.ostim);
        WriteI("OStim", "iSceneFilter", s.sceneFilter);
        WriteF("OStim", "fSpouseChance", s.spouseChance);
        WriteF("OStim", "fNonSpouseChance", s.nonSpouseChance);
        WriteB("OStim", "bProtectionPrompt", s.protectionPrompt);
        WriteB("NonOStim", "bSleepWithSpouse", s.sleepWithSpouse);
        WriteB("NonOStim", "bAskPartner", s.askPartner);
        WriteF("NonOStim", "fAskChance", s.askChance);
        WriteF("Pregnancy", "fPregnancyDays", s.pregnancyDays);
        WriteF("Pregnancy", "fGrowthDays", s.growthDays);
        WriteF("Pregnancy", "fRecoveryDays", s.recoveryDays);
        WriteF("Pregnancy", "fBellyScale", s.bellyScale);
        WriteF("Pregnancy", "fBreastScale", s.breastScale);
        WriteB("Pregnancy", "bNotifyConception", s.notifyConception);
        WriteB("Pregnancy", "bOverdueDebuff", s.overdueDebuff);
        WriteF("Pregnancy", "fSlowPercent", s.slowPercent);
        WriteF("Pregnancy", "fStaminaPercent", s.staminaPercent);
        WriteF("Pregnancy", "fMagickaPercent", s.magickaPercent);
        WriteI("Races", "iRaceRule", s.raceRule);
        WriteB("Races", "bBlockMissingRace", s.blockMissingRace);
        WriteB("Morphs", "bFitClothes", s.fitClothes);
        Write("Morphs", "sBellyMorph", s.bellyMorph);
        Write("Morphs", "sBreastMorph", s.breastMorph);
        if (g_error) {
            SKSE::log::warn("SimpleBabyMaking.ini cannot be written (error {}): the settings are lost when the game closes", g_error);
            return false;
        }
        SKSE::log::info("Settings saved to SimpleBabyMaking.ini");
        return true;
    }
}
