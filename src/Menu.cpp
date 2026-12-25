// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Menu.h"
#include "Core.h"
#include "Settings.h"

#include <Windows.h>

namespace SBM::Menu
{
    namespace
    {
        struct ImVec2
        {
            float x, y;
        };
        struct Api
        {
            bool (*checkbox)(const char*, bool*) = nullptr;
            bool (*sliderFloat)(const char*, float*, float, float, const char*, int) = nullptr;
            bool (*button)(const char*, ImVec2) = nullptr;
            void (*text)(const char*, const char*) = nullptr;
            void (*separatorText)(const char*) = nullptr;
            void (*sameLine)(float, float) = nullptr;
            bool (*comboArr)(const char*, int*, const char* const*, int, int) = nullptr;
            bool (*selectable)(const char*, bool, int, ImVec2) = nullptr;
            void (*pushID)(int) = nullptr;
            void (*popID)() = nullptr;
            bool (*deactivatedAfterEdit)() = nullptr;
            bool (*inputText)(const char*, char*, std::size_t, int, void*, void*) = nullptr;
            void (*textWrapped)(const char*, ...) = nullptr;
        } g_ui;

        std::uint32_t g_selPreg = 0;
        std::uint32_t g_selChild = 0;
        char g_name[64]{};

        void Text(const std::string& s) { g_ui.text(s.c_str(), nullptr); }
        void Wrapped(const std::string& s)
        {
            if (g_ui.textWrapped) {
                g_ui.textWrapped("%s", s.c_str());
            } else {
                Text(s);
            }
        }
        void Section(const char* s)
        {
            if (g_ui.separatorText) {
                g_ui.separatorText(s);
            } else {
                Text(s);
            }
        }
        void SameLine()
        {
            if (g_ui.sameLine) {
                g_ui.sameLine(0.0f, -1.0f);
            }
        }
        bool Button(const char* s) { return g_ui.button(s, ImVec2{ 0.0f, 0.0f }); }

        void Task(std::function<void()> f)
        {
            if (auto* t = SKSE::GetTaskInterface()) {
                t->AddTask(std::move(f));
            }
        }
        void Save()
        {
            static bool told = false;
            if (!SaveSettings() && !std::exchange(told, true)) {
                Core::Tell("SimpleBabyMaking.ini cannot be written. The settings are lost when you quit.");
            }
        }
        void QueueSave() { Task(Save); }

        std::atomic<bool>          g_unsaved{ false };
        std::atomic<std::uint32_t> g_drawn{ 0 };

        bool Check(const char* label, std::atomic<bool>& v)
        {
            bool b = v.load();
            if (!g_ui.checkbox(label, &b)) {
                return false;
            }
            v = b;
            QueueSave();
            return true;
        }

        bool Slider(const char* label, std::atomic<float>& v, Range r, const char* fmtStr)
        {
            float f = v.load();
            const bool changed = g_ui.sliderFloat(label, &f, r.lo, r.hi, fmtStr, 0);
            if (changed) {
                v = std::clamp(fmtStr[0] == '-' ? std::abs(f) : f, r.lo, r.hi);
                g_unsaved = true;
            }
            const bool done = g_ui.deactivatedAfterEdit ? g_ui.deactivatedAfterEdit() : changed;
            if (done) {
                g_unsaved = false;
                QueueSave();
            }
            return done;
        }
        void Combo(const char* label, std::atomic<int>& v, const char* const* items, int count)
        {
            int i = v.load();
            if (g_ui.comboArr && g_ui.comboArr(label, &i, items, count, -1)) {
                v = i;
                QueueSave();
            }
        }

        struct Timing
        {
            const char* name;
            float       pregnancy, growth;
            const char* text;
            const char* active;
        };
        constexpr Timing kTimings[] = {
            { "Streamlined", 30.0f, 90.0f, "30 days pregnant, grown up 90 days later", "30 days pregnant, grown up 90 days later (in use)" },
            { "Balanced", 60.0f, 180.0f, "60 days pregnant, grown up half a year later", "60 days pregnant, grown up half a year later (in use)" },
            { "Immersive", 270.0f, 2920.0f, "9 months pregnant, grown up 8 years later", "9 months pregnant, grown up 8 years later (in use)" },
        };

        void __stdcall DrawSettings()
        {
            ++g_drawn;
            auto& s = GetSettings();
            Check("Enabled", s.enabled);

            Section("Timing");
            for (const auto& p : kTimings) {
                if (Button(p.name)) {
                    s.pregnancyDays = p.pregnancy;
                    s.growthDays = p.growth;
                    QueueSave();
                }
                SameLine();
                const bool active = s.pregnancyDays.load() == p.pregnancy && s.growthDays.load() == p.growth;
                Text(active ? p.active : p.text);
            }
            Text("In game time, for new pregnancies and for children born from now on.");

            Section("Trying for a child");
            Check("Partners can be asked in conversation", s.askPartner);
            Slider("Chance when asked", s.askChance, Limits::kPercent, "%.0f%%");
            Check("Sleeping near your spouse counts", s.sleepWithSpouse);
            Slider("Chance with your spouse", s.spouseChance, Limits::kPercent, "%.0f%%");
            if (Button("Ask your spouse")) {
                Task([]() { Core::TryForBaby(0); });
            }
            SameLine();
            if (Button("Ask the person in the crosshair")) {
                Task([]() { Core::TryForBaby(1); });
            }

            Section("OStim");
            Check("OStim scenes count", s.ostim);
            constexpr const char* filters[] = { "Any scene", "Vaginal sex only" };
            Combo("Scenes", s.sceneFilter, filters, 2);
            Text("With your spouse, \"Chance with your spouse\" counts.");
            Slider("Chance with others", s.nonSpouseChance, Limits::kPercent, "%.0f%%");
            Check("Ask about protection", s.protectionPrompt);

            Section("Pregnancy");
            Check("Tell me when someone gets pregnant", s.notifyConception);
            Slider("Length in days", s.pregnancyDays, Limits::kPregnancyDays, "%.0f");
            Slider("Belly size", s.bellyScale, Limits::kBodySize, "%.2f");
            Slider("Breast size", s.breastScale, Limits::kBodySize, "%.2f");
            if (Check("Show the belly in all clothes", s.fitClothes)) {
                Task([]() { Core::RefitClothes(); });
            }
            Slider("Days to lose the belly after birth", s.recoveryDays, Limits::kRecoveryDays, "%.0f");
            bool debuffChanged = Check("Overdue slows you down", s.overdueDebuff);
            debuffChanged |= Slider("Movement speed", s.slowPercent, Limits::kSlow, "-%.0f%%");
            debuffChanged |= Slider("Stamina regeneration", s.staminaPercent, Limits::kPercent, "-%.0f%%");
            debuffChanged |= Slider("Magicka regeneration", s.magickaPercent, Limits::kPercent, "-%.0f%%");
            if (debuffChanged) {
                Task([]() { Core::ApplyDebuffSettings(); });
            }

            Section("Children");
            Slider("Days until they grow up", s.growthDays, Limits::kGrowthDays, "%.0f");
            constexpr const char* rules[] = { "Either parent", "Mother only (lore)", "Father", "Khajiit and Argonian first" };
            Combo("Race", s.raceRule, rules, 4);
            Check("No pregnancy if there are no children of that race", s.blockMissingRace);
        }

        template <class T>
        bool Rows(const std::vector<std::string>& a_rows, const std::vector<T>& a_ids, std::uint32_t& a_chosen, int a_first)
        {
            if (a_rows.empty()) {
                Text("None.");
                a_chosen = 0;
                return false;
            }
            if (a_chosen == 0) {
                a_chosen = a_ids.front();
            }
            for (std::size_t i = 0; i < a_rows.size(); ++i) {
                g_ui.pushID(a_first + static_cast<int>(i));
                if (g_ui.selectable(a_rows[i].c_str(), a_ids[i] == a_chosen, 0, ImVec2{ 0.0f, 0.0f })) {
                    a_chosen = a_ids[i];
                }
                g_ui.popID();
            }
            if (std::ranges::contains(a_ids, a_chosen)) {
                return true;
            }
            Text("Click one in the list to choose it.");
            return false;
        }

        void __stdcall DrawTesting()
        {
            const auto st = Core::GetStatus();
            Section("Status");
            for (const auto& l : st.lines) {
                Wrapped(l);
            }

            Section("Test spouse");
            if (Button("Make target my test spouse")) {
                Task([]() { Core::DebugTestSpouse(false); });
            }
            SameLine();
            if (Button("Clear test spouse")) {
                Task([]() { Core::DebugTestSpouse(true); });
            }
            Wrapped("Aim at an adult NPC or select one in the console. Only this mod treats them as your spouse until you clear it or load a save.");

            Section("Pregnancies");
            if (Button("Start one with the person in the crosshair")) {
                Task([]() { Core::DebugImpregnate(0); });
            }
            SameLine();
            if (Button("Start one with your spouse")) {
                Task([]() { Core::DebugImpregnate(1); });
            }
            if (Rows(st.pregnancies, st.pregnancyIds, g_selPreg, 1000)) {
                const auto i = g_selPreg;
                if (Button("+5 days")) {
                    Task([i]() { Core::DebugAdvancePregnancy(i, 5.0f); });
                }
                SameLine();
                if (Button("+15 days")) {
                    Task([i]() { Core::DebugAdvancePregnancy(i, 15.0f); });
                }
                SameLine();
                if (Button("Due now")) {
                    Task([i]() { Core::DebugAdvancePregnancy(i, -1.0f); });
                }
                SameLine();
                if (Button("Give birth")) {
                    Task([i]() { Core::DebugBirthNow(i); });
                }
                SameLine();
                if (Button("End pregnancy")) {
                    Task([i]() { Core::DebugClearPregnancy(i); });
                }
            }

            Section("Children");
            if (Rows(st.children, st.childIds, g_selChild, 2000)) {
                const std::uint32_t i = g_selChild;
                if (Button("+30 days")) {
                    Task([i]() { Core::DebugAdvanceChild(i, 30.0f); });
                }
                SameLine();
                if (Button("Grow up")) {
                    Task([i]() { Core::DebugAdvanceChild(i, -1.0f); });
                }
                SameLine();
                if (Button("Send letter")) {
                    Task([i]() { Core::DebugSendLetter(i); });
                }
                SameLine();
                if (Button("Remove child")) {
                    Task([i]() { Core::DebugClearChild(i); });
                }
                if (g_ui.inputText) {
                    g_ui.inputText("##name", g_name, sizeof(g_name), 0, nullptr, nullptr);
                    SameLine();
                    if (Button("Rename")) {
                        Task([i, n = std::string(g_name)]() { Core::RenameChild(i, n); });
                    }
                }
            }

            Section("Other");
            if (Button("Naming box")) {
                Task([]() { Core::DebugNamingPopup(); });
            }
            SameLine();
            if (Button("New face for the child in the crosshair")) {
                Task([]() { Core::DebugRerollCrosshairChild(); });
            }

            Section("House with a child's bedroom");
            Text("Gives you the house, its key and the child's bedroom for free.");
            constexpr std::pair<const char*, int> kHouses[] = { { "Breezehome", 5 }, { "Honeyside", 4 }, { "Vlindrel Hall", 3 }, { "Proudspire Manor", 1 } };
            for (const auto& [name, house] : kHouses) {
                if (Button(name)) {
                    Task([h = house]() { Core::DebugHouse(h); });
                }
                SameLine();
            }
            if (Button("Go to your house")) {
                Task([]() { Core::DebugGoHome(); });
            }

            Section("Uninstall");
            Text("Ends every pregnancy, clears the body changes and takes out the children who do not live with you.");
            Text("Save when the message says it is ready, then remove the mod. The children at home go with it.");
            if (Button("Prepare for uninstall")) {
                Task([]() { Core::PrepareForUninstall(); });
            }
        }

        template <class T>
        bool Resolve(HMODULE m, const char* name, T& out)
        {
            out = reinterpret_cast<T>(GetProcAddress(m, name));
            return out != nullptr;
        }
    }

    void SaveLeft()
    {
        static std::uint32_t last = 0;
        const auto           now = g_drawn.load();
        if (std::exchange(last, now) == now && g_unsaved.exchange(false)) {
            Save();
            Core::ApplyDebuffSettings();
        }
    }

    void Install()
    {
        const HMODULE m = GetModuleHandleW(L"SKSEMenuFramework.dll");
        if (!m) {
            SKSE::log::warn("SKSE Menu Framework not found: settings only in SimpleBabyMaking.ini");
            return;
        }
        using FnAddSection = void (*)(const char*, void(__stdcall*)());
        FnAddSection addSection = nullptr;
        const bool ok = Resolve(m, "AddSectionItem", addSection) && Resolve(m, "igCheckbox", g_ui.checkbox) &&
                        Resolve(m, "igSliderFloat", g_ui.sliderFloat) && Resolve(m, "igButton", g_ui.button) &&
                        Resolve(m, "igTextUnformatted", g_ui.text) && Resolve(m, "igSelectable_Bool", g_ui.selectable) &&
                        Resolve(m, "igPushID_Int", g_ui.pushID) && Resolve(m, "igPopID", g_ui.popID);
        Resolve(m, "igSeparatorText", g_ui.separatorText);
        Resolve(m, "igSameLine", g_ui.sameLine);
        Resolve(m, "igCombo_Str_arr", g_ui.comboArr);
        Resolve(m, "igInputText", g_ui.inputText);
        Resolve(m, "igTextWrapped", g_ui.textWrapped);
        Resolve(m, "igIsItemDeactivatedAfterEdit", g_ui.deactivatedAfterEdit);
        if (!ok) {
            SKSE::log::warn("SKSE Menu Framework exports incomplete: settings only in SimpleBabyMaking.ini");
            return;
        }
        addSection("Simple Baby Making/Settings", &DrawSettings);
        addSection("Simple Baby Making/Testing", &DrawTesting);
        SKSE::log::info("SKSE Menu Framework pages registered");
    }
}
