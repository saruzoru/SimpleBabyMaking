// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Core.h"
#include "Appearance.h"
#include "Dialogs.h"
#include "Menu.h"
#include "EspForms.h"
#include "Morphs.h"
#include "Names.h"
#include "OStimBridge.h"
#include "Papyrus.h"
#include "Settings.h"
#include "Worn.h"

namespace SBM::Core
{
    namespace
    {
        constexpr std::uint32_t kSerialVersion = 3;
        constexpr std::uint32_t kSerialEnd = 'DONE';
        constexpr float         kRestDays = 3.0f;
        constexpr float         kLetterDays = 30.0f;
        constexpr float         kCourierDays = 10.0f;
        constexpr float         kForgetDays = 30.0f;
        constexpr RE::FormID    kPlayer = 0x14;
        constexpr RE::FormID    kRuntimeForms = 0xFF000000;

        constexpr RE::FormID kMarriageQuest = 0x021382;
        constexpr RE::FormID kCourierQuest = 0x039F82;
        constexpr RE::FormID kPlayerMarriedFaction = 0x0C6472;
        constexpr RE::FormID kNordChildRace = 0x02C65B;
        constexpr RE::FormID kAdoptionQuestLocal = 0x0042B4;
        constexpr RE::FormID kAdoptableQuestLocal = 0x004291;
        constexpr RE::FormID kAdoptableFactionLocal = 0x004290;
        constexpr RE::FormID kTownChildFactionLocal = 0x003F61;
        constexpr std::int32_t kAdoptableRank = 3;
        constexpr std::int32_t kAdoptedRank = 25;
        constexpr RE::FormID kCustomHomeQuestLocal = 0x009A15;
        constexpr int kCustomHome = 9;
        constexpr RE::FormID kCCHouseQuestLocal = 0x000DDB;
        constexpr int kFirstCCHouse = 101;
        constexpr int kCCHouses = 20;

        struct City
        {
            const char* name;
            RE::FormID  location;
            RE::FormID  hold;
            RE::FormID  marker;
            RE::FormID  town;
            RE::FormID  crime;
        };
        constexpr std::array<City, 9> kCities{ {
            { "Whiterun", 0x018A56, 0x016772, 0x029AAF, 0x028172, 0x0267EA },
            { "Solitude", 0x018A5A, 0x016770, 0x01B431, 0x02817C, 0x029DB0 },
            { "Windhelm", 0x018A57, 0x01676A, 0x02A975, 0x028173, 0x0267E3 },
            { "Riften", 0x018A58, 0x01676C, 0x01CDD6, 0x028186, 0x02816B },
            { "Markarth", 0x018A59, 0x016769, 0x01B38D, 0x028178, 0x02816C },
            { "Falkreath", 0x018A49, 0x01676F, 0x029DBB, 0x028177, 0x028170 },
            { "Morthal", 0x018A53, 0x01676E, 0x01C1BA, 0x02817D, 0x02816D },
            { "Dawnstar", 0x018A50, 0x01676D, 0x0284C5, 0x02817F, 0x02816E },
            { "Winterhold", 0x018A51, 0x01676B, 0x01C1B1, 0x028181, 0x02816F },
        } };

        std::uint32_t g_pregnancyKeys{ 0 };

        struct Pregnancy
        {
            RE::FormID mother{ 0 };
            RE::FormID father{ 0 };
            RE::FormID childRace{ 0 };
            float      conceived{ 0 };
            float      due{ 0 };
            bool       dueNotified{ false };
            bool       debuffOn{ false };
            float      belly{ -1 };
            float      breast{ -1 };

            RE::FormID    motherBase{ 0 };
            std::string   motherName;
            std::string   fatherName;
            bool          female{ false };
            RE::FormID    donor{ 0 };
            std::uint32_t hair{ 0 };
            std::int8_t   city{ -1 };
            bool          spouse{ false };

            int  shownDays{ -1 };
            bool hidden{ false };
            bool fresh{ true };
            std::uint32_t key{ ++g_pregnancyKeys };
        };

        struct Recovery
        {
            RE::FormID mother{ 0 };
            float      start{ 0 };
            float      belly{ 0 };
            float      breast{ 0 };
            RE::FormID motherBase{ 0 };

            float lastBelly{ -1 };
            float lastBreast{ -1 };
        };

        enum class ChildState : std::uint8_t
        {
            kGrowing = 0,
            kLetterSent = 1,
            kLetterArrived = 2,
            kAdoptPending = 3,
            kSpawned = 4,
            kNameThenAdopt = 5
        };

        struct Child
        {
            std::uint32_t id{ 0 };
            RE::FormID    mother{ 0 };
            RE::FormID    father{ 0 };
            RE::FormID    childRace{ 0 };
            bool          female{ false };
            bool          family{ false };
            std::string   name;
            float         born{ 0 };
            float         grown{ 0 };
            ChildState    state{ ChildState::kGrowing };
            std::int8_t   slot{ -1 };
            RE::FormID    ref{ 0 };
            RE::FormID    donor{ 0 };
            std::uint32_t hair{ 0 };
            std::int8_t   city{ -1 };
            bool          adopted{ false };
            bool          declined{ false };
            RE::FormID    motherBase{ 0 };
            std::string   motherName;
            bool          town{ false };

            std::uint8_t adoptStep{ 0 };
            std::uint8_t adoptTicks{ 0 };
            std::uint8_t adoptMoves{ 0 };
            std::uint8_t missing{ 0 };
            bool         settled{ false };
            bool         coming{ false };
            bool         repair{ false };
            bool         rebuild{ false };
            bool         updateWeight{ false };
        };

        std::vector<Pregnancy> g_pregnancies;
        std::vector<Recovery>  g_recoveries;
        std::vector<Child>     g_children;
        std::uint32_t          g_nextChildId{ 1 };

        std::unordered_set<std::int32_t> g_protectedThreads;
        std::unordered_map<RE::FormID, int> g_hairPending;

        std::unordered_map<RE::FormID, std::pair<const RE::NiAVObject*, const RE::NiAVObject*>> g_painted;
        bool                             g_forceMorphs{ true };
        std::vector<std::string>         g_savedMorphs{ "PregnancyBelly", "Breasts" };
        int                              g_settleTicks{ 0 };
        std::unordered_set<RE::FormID>   g_undone;
        std::unordered_set<RE::FormID>   g_looked;
        std::unordered_set<RE::FormID>   g_forget;
        int                              g_forgetWait{ 0 };
        int                              g_forgetList{ 0 };
        std::uint32_t                    g_forgetTurn{ 0 };
        std::uint32_t                    g_refits{ 0 };

        std::mutex          g_uiMutex;
        Status              g_status;
        std::vector<Popup>  g_popups;
        bool                g_asking{ false };
        int                 g_askTicks{ 0 };
        bool                g_letterOpen{ false };
        float               g_nextTry{ 0.0f };
        bool                g_faded{ false };
        bool                g_askOldLetters{ false };

        std::atomic<bool> g_inGame{ false };
        bool              g_loading{ false };
        int               g_loadTicks{ 0 };
        std::atomic<std::uint32_t> g_session{ 0 };
        bool              g_removed{ false };
        std::mt19937      g_rng{ std::random_device{}() };

        float Now()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? cal->GetDaysPassed() : 0.0f;
        }

        RE::PlayerCharacter* Player() { return RE::PlayerCharacter::GetSingleton(); }

        RE::Actor* ActorOf(RE::FormID a_id) { return a_id ? RE::TESForm::LookupByID<RE::Actor>(a_id) : nullptr; }

        std::string NameOf(RE::FormID a_id, const std::string& a_known = {})
        {
            if (a_id == kPlayer) {
                return "You";
            }
            auto*       a = a_known.empty() || a_id < kRuntimeForms ? ActorOf(a_id) : nullptr;
            const char* n = a ? a->GetDisplayFullName() : nullptr;
            return n && *n ? n : !a_known.empty() ? a_known : fmt::format("{:08X}", a_id);
        }

        std::string MotherName(const Child& c)
        {
            return c.motherName.empty() && !ActorOf(c.mother) ? "The mother" : NameOf(c.mother, c.motherName);
        }

        bool IsFemale(const RE::Actor* a)
        {
            const auto* npc = a ? a->GetActorBase() : nullptr;
            return npc && npc->GetSex() == RE::SEX::kFemale;
        }

        RE::FormID BaseOf(RE::Actor* a_actor)
        {
            const auto* npc = a_actor->GetActorBase();
            if (npc && npc->GetFormID() >= kRuntimeForms) {
                const auto* list = a_actor->extraList.GetByType<RE::ExtraLeveledCreature>();
                const auto* own = list && list->originalBase ? list->originalBase->As<RE::TESNPC>() : nullptr;

                if (own && !own->actorData.templateUseFlags.any(RE::ACTOR_BASE_DATA::TEMPLATE_USE_FLAG::kTraits)) {
                    npc = own;
                } else if (const auto* picked = a_actor->GetTemplateBase()) {
                    npc = picked;
                }
            }
            return npc ? npc->GetFormID() : 0;
        }

        RE::Actor* MotherOf(RE::FormID a_id, RE::FormID a_base)
        {
            auto*       a = ActorOf(a_id);
            const auto* npc = a ? a->GetActorBase() : nullptr;
            if (!npc || (a_id < kRuntimeForms && npc->GetFormID() < kRuntimeForms)) {
                return a;
            }
            const bool known = a_base && a_base < kRuntimeForms;
            const auto* picked = a->GetTemplateBase();
            const bool  same = !known || BaseOf(a) == a_base || (picked && picked->GetFormID() == a_base);
            return same && IsFemale(a) && !a->IsChild() ? a : nullptr;
        }

        bool StillHer(RE::FormID a_id, RE::FormID a_base) { return !ActorOf(a_id) || MotherOf(a_id, a_base); }

        bool On() { return GetSettings().enabled && !g_removed; }

        void Notify(const std::string& a_text)
        {
            SKSE::log::info("Notice: {}", a_text);
            Papyrus::CallStatic("Debug", "Notification", RE::MakeFunctionArguments(RE::BSFixedString(a_text.c_str())));
        }

        void MessageBox(const std::string& a_text)
        {
            SKSE::log::info("Message box: {}", a_text);
            Dialogs::Message(a_text, { "OK" }, {});
        }

        void Soon(std::function<void()> a_fn)
        {
            if (auto* tasks = SKSE::GetTaskInterface()) {
                tasks->AddTask([session = g_session.load(), fn = std::move(a_fn)]() {
                    if (session == g_session) {
                        fn();
                    }
                });
            }
        }

        void Later(std::chrono::milliseconds a_wait, std::function<void()> a_fn)
        {
            std::thread([a_wait, session = g_session.load(), fn = std::move(a_fn)]() {
                std::this_thread::sleep_for(a_wait);
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([session, fn]() {
                        if (session == g_session && g_inGame) {
                            fn();
                        }
                    });
                }
            }).detach();
        }

        bool Ready()
        {
            if (g_removed) {
                Notify("Simple Baby Making is prepared for uninstall. Load a save to use it again.");
            } else if (!GetSettings().enabled) {
                Notify("Simple Baby Making is switched off.");
            }
            return On();
        }

        void ApplyMorphs(RE::Actor* a_actor, float a_belly, float a_breast, std::function<void()> a_done = {})
        {
            Morphs::Set(a_actor, a_belly, a_breast, g_savedMorphs, std::move(a_done));
        }

        bool FitClothes(RE::Actor* a_actor) { return Morphs::Available() && Worn::Fit(a_actor); }

        RE::Actor* Spouse()
        {
            auto* quest = RE::TESForm::LookupByID<RE::TESQuest>(kMarriageQuest);
            if (!quest) {
                return nullptr;
            }
            for (auto* alias : quest->aliases) {
                if (alias && alias->GetVMTypeID() == RE::BGSRefAlias::VMTYPEID && alias->aliasName == "LoveInterest") {
                    return static_cast<RE::BGSRefAlias*>(alias)->GetActorReference();
                }
            }
            return nullptr;
        }

        RE::NiPointer<RE::Actor> g_testSpouse;
        std::vector<RE::TESConditionItem*> g_spouseChecks;

        void SetTestSpouse(RE::Actor* a_actor)
        {
            if (!a_actor && !g_testSpouse) {
                return;
            }
            if (a_actor && g_spouseChecks.empty()) {
                using Fn = RE::FUNCTION_DATA::FunctionID;
                auto* dh = RE::TESDataHandler::GetSingleton();
                auto* married = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerMarriedFaction);
                for (auto id : Esp::kAskInfos) {
                    auto* info = dh && married ? dh->LookupForm<RE::TESTopicInfo>(id, Esp::kPlugin) : nullptr;
                    for (auto* item = info ? info->objConditions.head : nullptr; item && item->next; item = item->next) {
                        const auto& d = item->data;
                        if (!d.flags.isOR || d.functionData.function != Fn::kGetInFaction ||
                            d.functionData.params[0] != married || item->next->data.functionData.function != Fn::kGetRelationshipRank) {
                            continue;
                        }
                        auto* match = new RE::TESConditionItem();
                        match->data.flags.isOR = true;
                        match->data.comparisonValue.f = 1.0f;
                        match->data.functionData.function = Fn::kGetIsReference;
                        match->data.functionData.params[0] = a_actor;
                        match->next = item->next;
                        item->next = match;
                        g_spouseChecks.push_back(match);
                        break;
                    }
                }
                SKSE::log::info("Test spouse dialogue: {} of {} answers linked", g_spouseChecks.size(), std::size(Esp::kAskInfos));
            }

            for (auto* check : g_spouseChecks) {
                check->data.functionData.params[0] = a_actor ? a_actor : Player();
            }
            g_testSpouse.reset(a_actor);
        }

        bool IsSpouse(RE::Actor* a)
        {
            if (!a || a->IsPlayerRef()) {
                return false;
            }
            auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerMarriedFaction);
            return a == Spouse() || (faction && a->IsInFaction(faction));
        }

        bool Near(RE::Actor* a, RE::Actor* b)
        {
            if (!a || !b || !a->Is3DLoaded() || !b->Is3DLoaded()) {
                return false;
            }
            const bool interior = a->GetParentCell() && a->GetParentCell()->IsInteriorCell();
            if (interior ? a->GetParentCell() != b->GetParentCell() : a->GetWorldspace() != b->GetWorldspace()) {
                return false;
            }
            return a->GetPosition().GetDistance(b->GetPosition()) < 4000.0f;
        }

        bool IsChildAlias(const RE::BGSBaseAlias* a_alias)
        {
            if (!a_alias || a_alias->GetVMTypeID() != RE::BGSRefAlias::VMTYPEID) {
                return false;
            }
            const std::string_view n = a_alias->aliasName.c_str();
            return n.size() >= 6 && n.size() <= 7 && n.starts_with("Child") && std::isdigit(static_cast<unsigned char>(n[5]));
        }

        bool InFamily(RE::TESQuest* a_quest, const RE::Actor* a_child)
        {
            return a_quest && a_child && std::ranges::any_of(a_quest->aliases, [&](auto* alias) {
                return IsChildAlias(alias) && static_cast<RE::BGSRefAlias*>(alias)->GetReference() == a_child;
            });
        }

        struct AdoptionInfo
        {
            bool        hearthfire{ false };
            int         capacity{ 0 };
            int         used{ 0 };
            bool        home{ false };
            int         house{ 0 };
            RE::TESQuest* quest{ nullptr };
        };

        constexpr const char* kAdoptableScript = "BYOHRelationshipAdoptableScript";
        constexpr const char* kAdoptionScript = "BYOHRelationshipAdoptionScript";

        RE::TESQuest* AdoptableQuest()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? dh->LookupForm<RE::TESQuest>(kAdoptableQuestLocal, "HearthFires.esm") : nullptr;
        }

        Papyrus::ObjectPtr AdoptableScript() { return Papyrus::Bound(AdoptableQuest(), kAdoptableScript); }

        Papyrus::ObjectPtr CCHouseScript()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return Papyrus::Bound(dh ? dh->LookupForm<RE::TESQuest>(kCCHouseQuestLocal, "HearthFires.esm") : nullptr, "CCHouseQuestScript");
        }

        AdoptionInfo Adoption()
        {
            AdoptionInfo info;
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh) {
                return info;
            }
            info.quest = dh->LookupForm<RE::TESQuest>(kAdoptionQuestLocal, "HearthFires.esm");
            if (!info.quest) {
                return info;
            }
            info.hearthfire = true;
            for (auto* alias : info.quest->aliases) {
                if (IsChildAlias(alias)) {
                    ++info.capacity;
                    info.used += static_cast<RE::BGSRefAlias*>(alias)->GetReference() ? 1 : 0;
                }
            }
            const auto manager = Papyrus::Bound(dh->LookupForm<RE::TESQuest>(kCustomHomeQuestLocal, "HearthfireMultiKid.esp"),
                "PHX_HomeManagerScript");
            const bool customBeds = Papyrus::IntProperty(manager, "newHomeBeds") >= 2 || Papyrus::IntProperty(manager, "currentHomeBeds") >= 2;

            if (const auto obj = AdoptableScript()) {
                constexpr std::array<const char*, 8> kHouses{ "Solitude", "Windhelm", "Markarth", "Riften", "Whiterun",
                    "BYOHFalkreath", "BYOHHjaalmarch", "BYOHPale" };

                const auto cc = Papyrus::HasProperty(Papyrus::Bound(info.quest, kAdoptionScript), "CCHouse") ? CCHouseScript() : Papyrus::ObjectPtr{};
                auto bedroom = [&](int a_house) {
                    if (a_house >= 1 && a_house <= static_cast<int>(kHouses.size())) {
                        return Papyrus::BoolProperty(obj, (std::string("BYOHAdoption_HasChildBedroom_") + kHouses[a_house - 1]).c_str());
                    }
                    return a_house >= kFirstCCHouse && a_house < kFirstCCHouse + kCCHouses &&
                           Papyrus::BoolVariable(cc, fmt::format("HasChildBedroom_CCHouse{:02}", a_house - kFirstCCHouse + 1).c_str());
                };
                const int spouse = Papyrus::IntProperty(Papyrus::Bound(RE::TESForm::LookupByID<RE::TESQuest>(kMarriageQuest),
                                                            "RelationshipMarriageSpouseHouseScript"), "SpouseCurrentHome");
                if (bedroom(spouse) || (spouse == kCustomHome && customBeds)) {
                    info.house = spouse;
                }
                for (int i = 1; i <= static_cast<int>(kHouses.size()) && !info.house; ++i) {
                    info.house = bedroom(i) ? i : 0;
                }
                for (int i = kFirstCCHouse; i < kFirstCCHouse + kCCHouses && !info.house; ++i) {
                    info.house = bedroom(i) ? i : 0;
                }

                info.home = info.house > 0 || Papyrus::BoolProperty(obj, "BYOHAdoption_HasChildBedroom_Any");
            }
            if (!info.house && customBeds) {
                info.home = true;
                info.house = kCustomHome;
            }
            return info;
        }

        RE::Actor* ChildActor(const Child& c)
        {
            auto*       a = ActorOf(c.ref);
            const auto* slot = c.slot >= 0 ? Appearance::Slot(static_cast<std::uint32_t>(c.slot)) : nullptr;
            return a && slot && a->GetActorBase() == slot && !a->IsDeleted() && !a->IsMarkedForDeletion() ? a : nullptr;
        }

        bool Room(const AdoptionInfo& a_info, const Child* a_for = nullptr)
        {
            const auto coming = std::ranges::count_if(g_children, [&](const Child& c) {
                return &c != a_for && (c.state == ChildState::kNameThenAdopt ||
                                          (c.state == ChildState::kAdoptPending && !InFamily(a_info.quest, ChildActor(c))));
            });
            return a_info.hearthfire && a_info.home && a_info.used + static_cast<int>(coming) < a_info.capacity;
        }

        bool CanAdopt(const Child* a_for = nullptr) { return Room(Adoption(), a_for); }

        const char* WhyNoRoom(const AdoptionInfo& a_info)
        {
            return a_info.home ? "Your family has no room for another child." : "You need a house with a child's bedroom first.";
        }

        int HomeCityOf(RE::Actor* a_mother)
        {
            if (!a_mother) {
                return -1;
            }
            for (auto* start : { a_mother->GetEditorLocation1(), a_mother->GetCurrentLocation() }) {
                for (const auto place : { &City::location, &City::hold }) {
                    auto* loc = start;
                    for (int depth = 0; loc && depth < 8; ++depth, loc = loc->parentLoc) {
                        for (std::size_t i = 0; i < kCities.size(); ++i) {
                            if (loc->GetFormID() == kCities[i].*place) {
                                return static_cast<int>(i);
                            }
                        }
                    }
                }
            }
            return -1;
        }

        int RandomCity()
        {
            std::uniform_int_distribution<int> d(0, static_cast<int>(kCities.size()) - 1);
            return d(g_rng);
        }

        RE::SpellItem* LaborSpell()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? dh->LookupForm<RE::SpellItem>(Esp::kLaborAbility, Esp::kPlugin) : nullptr;
        }

        void RefreshSpeed(RE::Actor* a)
        {
            if (auto* avo = a ? a->AsActorValueOwner() : nullptr) {
                avo->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kCarryWeight, 0.1f);
                avo->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kCarryWeight, -0.1f);
            }
        }

        void SetDebuff(Pregnancy& p, bool a_on)
        {
            auto* player = Player();
            auto* spell = LaborSpell();
            if (!player || !spell || p.mother != player->GetFormID()) {
                return;
            }
            if (a_on) {
                auto& s = GetSettings();
                const float mags[3] = { s.slowPercent, s.staminaPercent, s.magickaPercent };
                for (std::uint32_t i = 0; i < spell->effects.size() && i < 3; ++i) {
                    if (spell->effects[i]) {
                        spell->effects[i]->effectItem.magnitude = mags[i];
                    }
                }
                player->RemoveSpell(spell);
                player->AddSpell(spell);
            } else {
                player->RemoveSpell(spell);
            }
            RefreshSpeed(player);
            p.debuffOn = a_on;
        }

        RE::SpellItem* PregnantSpell()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? dh->LookupForm<RE::SpellItem>(Esp::kPregnantAbility, Esp::kPlugin) : nullptr;
        }

        void ShowPregnant(RE::Actor* a_mother, int a_daysLeft)
        {
            auto* spell = PregnantSpell();
            if (!a_mother || !spell) {
                return;
            }
            a_mother->RemoveSpell(spell);
            if (a_daysLeft >= 0) {
                if (!spell->effects.empty() && spell->effects[0]) {
                    spell->effects[0]->effectItem.magnitude = static_cast<float>(a_daysLeft);
                }
                a_mother->AddSpell(spell);
            }
        }

        void SetGlobal(RE::FormID a_local, float a_value)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (auto* g = dh ? dh->LookupForm<RE::TESGlobal>(a_local, Esp::kPlugin) : nullptr) {
                g->value = a_value;
            }
        }

        void PumpPopups();

        void PushPopup(Popup a_popup)
        {
            g_popups.push_back(std::move(a_popup));
            PumpPopups();
        }

        Child* FindChild(std::uint32_t a_id)
        {
            for (auto& c : g_children) {
                if (c.id == a_id) {
                    return &c;
                }
            }
            return nullptr;
        }

        std::string RaceKeyOf(const Child& c) { return Appearance::RaceKey(RE::TESForm::LookupByID<RE::TESRace>(c.childRace)); }

        bool NameTaken(const std::string& a_name, std::uint32_t a_child)
        {
            return std::ranges::any_of(g_children, [&](const Child& c) { return c.id != a_child && c.name == a_name; });
        }

        std::string NewName(const Child& c)
        {
            std::string name;
            for (int i = 0; i < 40; ++i) {
                name = Names::Random(RaceKeyOf(c), c.female, g_rng);
                if (!NameTaken(name, c.id)) {
                    break;
                }
            }
            return name;
        }

        void NamingPopup(Child& c)
        {
            Popup p;
            p.kind = PopupKind::kNaming;
            p.id = c.id;
            const char* sex = c.female ? "girl" : "boy";
            const char* them = c.female ? "her" : "him";
            if (c.state == ChildState::kNameThenAdopt) {
                p.body = fmt::format("The {} has no name yet. What will you call {}?", sex, them);
            } else if (c.mother == kPlayer) {
                p.body = fmt::format("It's a {}. What will you call {}?", sex, them);
            } else {
                p.body = fmt::format("{} had a {}. What will you call {}?", MotherName(c), sex, them);
            }
            p.raceKey = RaceKeyOf(c);
            p.female = c.female;
            PushPopup(std::move(p));
        }

        void LetterPopup(Child& c)
        {
            Popup p;
            p.kind = PopupKind::kLetter;
            p.id = c.id;
            p.body = fmt::format("{} asks if your {} can live with you.", MotherName(c), c.female ? "daughter" : "son");
            p.canAdopt = CanAdopt(&c);
            p.city = kCities[c.city >= 0 ? c.city : 0].name;
            p.raceKey = RaceKeyOf(c);
            p.female = c.female;
            PushPopup(std::move(p));
        }

        Pregnancy* PregnancyOf(RE::FormID a_mother)
        {
            for (auto& p : g_pregnancies) {
                if (p.mother == a_mother && StillHer(p.mother, p.motherBase)) {
                    return &p;
                }
            }
            return nullptr;
        }

        RE::TESRace* PickChildRace(RE::Actor* a_mother, RE::Actor* a_father, std::string& a_why)
        {
            auto& s = GetSettings();
            auto* mr = Appearance::ChildRaceFor(a_mother->GetRace());
            auto* fr = Appearance::ChildRaceFor(a_father->GetRace());
            auto rule = static_cast<RaceRule>(s.raceRule.load());
            if (rule == RaceRule::kBeast) {
                const bool mb = Appearance::IsBeast(a_mother->GetRace()), fb = Appearance::IsBeast(a_father->GetRace());
                rule = mb ? RaceRule::kMother : fb ? RaceRule::kFather : RaceRule::kFiftyFifty;
            }
            const bool block = s.blockMissingRace;
            std::uniform_int_distribution<int> coin(0, 1);
            RE::TESRace* first = nullptr;
            RE::TESRace* second = nullptr;
            bool needMother = false, needFather = false;
            switch (rule) {
            case RaceRule::kMother:
                first = mr, second = fr, needMother = true;
                break;
            case RaceRule::kFather:
                first = fr, second = mr, needFather = true;
                break;
            default:
                if (coin(g_rng)) {
                    first = mr, second = fr;
                } else {
                    first = fr, second = mr;
                }
                needMother = needFather = true;
                break;
            }
            if (block && ((needMother && !mr) || (needFather && !fr))) {
                a_why = fmt::format("no child race loaded for {}", !mr ? Appearance::RaceKey(a_mother->GetRace()) :
                                                                          Appearance::RaceKey(a_father->GetRace()));
                return nullptr;
            }
            if (first) {
                return first;
            }
            if (second) {
                return second;
            }
            a_why = "no child race loaded for either parent";
            return nullptr;
        }

        bool Resting(RE::FormID a_mother)
        {
            return std::ranges::any_of(g_recoveries, [&](const Recovery& r) {
                return r.mother == a_mother && Now() - r.start < kRestDays && StillHer(r.mother, r.motherBase);
            });
        }

        const char* WhyNot(RE::Actor* a_player, RE::Actor* a_partner)
        {
            const auto* npc = a_partner->GetActorBase();
            if (a_player->IsChild() || a_partner->IsChild() || a_partner->IsDead() || !npc || !Appearance::IsPerson(npc->race) ||
                IsFemale(a_player) == IsFemale(a_partner)) {
                return "You can't have a child together.";
            }
            if (!Appearance::IsPerson(a_player->GetRace()) || !Appearance::IsPerson(a_partner->GetRace())) {
                return "Not in this form.";
            }
            return nullptr;
        }

        std::string AlreadyPregnant(RE::FormID a_mother)
        {
            return a_mother == kPlayer ? "You are already with child." : fmt::format("{} is already with child.", NameOf(a_mother));
        }

        constexpr const char* kNoRace = "There are no children of your races in this game.";

        Appearance::Parent ParentOf(RE::FormID a_actor, RE::FormID a_base = 0)
        {
            auto* actor = a_base && !StillHer(a_actor, a_base) ? nullptr : ActorOf(a_actor);
            auto* npc = actor ? actor->GetActorBase() : RE::TESForm::LookupByID<RE::TESNPC>(a_base);
            return { npc, actor ? actor->GetRace() : npc ? npc->race : nullptr };
        }

        void DecideChild(Pregnancy& p)
        {
            const auto* race = RE::TESForm::LookupByID<RE::TESRace>(p.childRace);
            std::uniform_int_distribution<int> coin(0, 1);
            p.female = coin(g_rng) == 1;
            if (race && !Appearance::HasDonors(race, p.female)) {
                p.female = !p.female;
            }
            const auto look = Appearance::Roll(race, p.female, ParentOf(p.mother, p.motherBase), ParentOf(p.father), g_rng);
            p.donor = look.donor;
            p.hair = look.hairRGB;
        }

        void Remember(Pregnancy& p, RE::Actor* a_mother)
        {
            p.spouse = IsSpouse(a_mother);
            if (p.motherName.empty()) {
                p.motherName = NameOf(p.mother);
            }
            if (!p.motherBase || p.motherBase >= kRuntimeForms) {
                p.motherBase = BaseOf(a_mother);
            }
            if (p.fatherName.empty() && ActorOf(p.father)) {
                p.fatherName = NameOf(p.father);
            }
            if (p.city < 0) {
                p.city = static_cast<std::int8_t>(HomeCityOf(a_mother));
            }
            if (!p.donor) {
                DecideChild(p);
            }
        }

        bool Conceive(RE::Actor* a_mother, RE::Actor* a_father, const char* a_source, bool a_force)
        {
            if (!a_mother || !a_father || a_mother == a_father) {
                return false;
            }
            const auto id = a_mother->GetFormID();
            auto       no = [&](const std::string& a_why) {
                SKSE::log::info("{}: {} and {}: {}", a_source, NameOf(id), NameOf(a_father->GetFormID()), a_why);
                if (a_force) {
                    Notify(a_why);
                }
                return false;
            };
            if (const char* why = WhyNot(Player(), a_mother->IsPlayerRef() ? a_father : a_mother)) {
                return no(why);
            }
            if (PregnancyOf(id)) {
                return no(AlreadyPregnant(id));
            }
            if (!a_force && Resting(id)) {
                return no("too soon after the birth");
            }
            std::string why;
            auto* race = PickChildRace(a_mother, a_father, why);
            if (!race && a_force) {
                race = Appearance::ChildRaceFor(a_mother->GetRace());
                if (!race) {
                    race = Appearance::ChildRaceFor(a_father->GetRace());
                }
            }
            if (!race) {
                SKSE::log::info("{}: {}", a_source, why);
                return no(kNoRace);
            }
            Pregnancy p;
            p.mother = id;
            p.father = a_father->GetFormID();
            p.childRace = race->GetFormID();
            p.conceived = Now();
            p.due = p.conceived + GetSettings().pregnancyDays.load();
            Remember(p, a_mother);
            g_pregnancies.push_back(p);
            std::erase_if(g_recoveries, [&](const Recovery& r) { return r.mother == id; });
            SKSE::log::info("{}: {} conceived with {} (child race {}, {}, due day {:.1f})", a_source, NameOf(p.mother),
                NameOf(p.father), race->GetFormEditorID() ? race->GetFormEditorID() : "?", p.female ? "girl" : "boy", p.due);
            if (GetSettings().notifyConception) {
                Notify(a_mother->IsPlayerRef() ? "You are with child." : fmt::format("{} is with child.", NameOf(p.mother)));
            }
            return true;
        }

        bool Roll(RE::Actor* a_mother, RE::Actor* a_father, const char* a_source, float a_chance)
        {
            if (!On() || !a_mother || !a_father) {
                return false;
            }
            std::uniform_real_distribution<float> d(0.0f, 100.0f);
            const float roll = d(g_rng);
            SKSE::log::info("{}: {} + {} -> roll {:.1f} vs {:.1f}%", a_source, NameOf(a_mother->GetFormID()),
                NameOf(a_father->GetFormID()), roll, a_chance);
            return roll < a_chance && Conceive(a_mother, a_father, a_source, false);
        }

        void Fade(bool a_out, float a_wait, float a_time)
        {
            Papyrus::CallStatic("Game", "FadeOutGame", RE::MakeFunctionArguments(static_cast<bool>(a_out), true,
                static_cast<float>(a_wait), static_cast<float>(a_time)));
        }

        void TryWith(RE::Actor* a_partner, const char* a_source)
        {
            auto* player = Player();
            if (!player || !a_partner || a_partner == player || g_faded || !Ready()) {
                return;
            }
            if (const char* why = WhyNot(player, a_partner)) {
                Notify(why);
                return;
            }
            if (player->IsInCombat() || a_partner->IsInCombat()) {
                Notify("Not while fighting.");
                return;
            }
            RE::Actor* mother = IsFemale(player) ? static_cast<RE::Actor*>(player) : a_partner;
            RE::Actor* father = mother == player ? a_partner : static_cast<RE::Actor*>(player);
            if (PregnancyOf(mother->GetFormID())) {
                Notify(AlreadyPregnant(mother->GetFormID()));
                return;
            }
            if (Resting(mother->GetFormID())) {
                Notify("It is too soon after the birth.");
                return;
            }
            if (std::string why; !PickChildRace(mother, father, why)) {
                SKSE::log::info("{}: {}", a_source, why);
                Notify(kNoRace);
                return;
            }
            if (Now() < g_nextTry) {
                Notify("Wait until tomorrow.");
                return;
            }
            g_nextTry = Now() + 0.75f;
            SetGlobal(Esp::kCanAskGlobal, 0.0f);

            g_faded = true;
            Fade(true, 0.0f, 1.0f);
            Later(500ms, []() { Fade(false, 3.0f, 1.5f); });
            Later(2000ms, []() {
                if (auto* cal = RE::Calendar::GetSingleton(); cal && cal->gameHour) {
                    cal->gameHour->value += 1.0f;
                }
            });
            Later(4700ms, [m = mother->GetFormID(), f = father->GetFormID(), a_source]() {
                g_faded = false;
                if (auto *mo = ActorOf(m), *fa = ActorOf(f); mo && fa && !Roll(mo, fa, a_source, GetSettings().askChance)) {
                    Notify("Nothing came of it this time.");
                }
            });
        }

        int FreeSlot()
        {
            std::vector<bool> used(Appearance::SlotCount(), false);
            for (const auto& c : g_children) {
                if (c.slot >= 0 && c.slot < static_cast<int>(used.size())) {
                    used[c.slot] = true;
                }
            }
            for (std::size_t i = 0; i < used.size(); ++i) {
                if (!used[i] && Appearance::Slot(static_cast<std::uint32_t>(i))) {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        void RepairLook(Child& c)
        {
            auto* race = RE::TESForm::LookupByID<RE::TESRace>(c.childRace);
            auto  usable = [&](const RE::TESRace* a_race) { return a_race && Appearance::HasDonors(a_race, c.female); };
            if (!usable(race)) {
                const auto                old = c.childRace;
                std::array<Appearance::Parent, 2> parents{ ParentOf(c.mother, c.motherBase), ParentOf(c.father) };

                const auto rule = static_cast<RaceRule>(GetSettings().raceRule.load());
                const bool mother = Appearance::IsBeast(parents[0].race), father = Appearance::IsBeast(parents[1].race);
                if (rule == RaceRule::kBeast && mother != father ? father : rule == RaceRule::kFather) {
                    std::swap(parents[0], parents[1]);
                }
                for (const auto& parent : parents) {
                    if (race = Appearance::ChildRaceFor(parent.race); usable(race)) {
                        break;
                    }
                }
                if (!usable(race)) {
                    race = RE::TESForm::LookupByID<RE::TESRace>(kNordChildRace);
                }
                c.childRace = race ? race->GetFormID() : 0;
                c.donor = 0;
                SKSE::log::info("Child {}: no faces for race {:08X}, now {:08X}", c.id, old, c.childRace);
            }
            if (const auto donor = Appearance::UsableDonor(c.donor)) {
                c.donor = donor;
                return;
            }
            const auto look = Appearance::Roll(race, c.female, ParentOf(c.mother, c.motherBase), ParentOf(c.father), g_rng);
            c.donor = look.donor;
            c.hair = c.hair ? c.hair : look.hairRGB;
        }

        bool DressSlot(Child& c)
        {
            const auto  index = static_cast<std::uint32_t>(c.slot);
            const auto* slot = Appearance::Slot(index);
            const auto  kind = [&]() { return std::pair{ slot ? slot->race : nullptr, slot && slot->GetSex() == RE::SEX::kFemale }; };
            const auto  before = kind();

            const auto* traits = slot && slot->baseTemplateForm ? slot->baseTemplateForm->As<RE::TESNPC>() : nullptr;
            const float previousWeight = traits ? traits->weight : (slot ? slot->weight : 0.0F);
            const bool  ok = Appearance::ApplyToSlot(index, Appearance::Look{ c.donor, c.hair }, c.female, c.name);
            if (slot && slot->weight != previousWeight) {
                SKSE::log::info("Slot {}: weight {} -> {}, donor {:08X}", index + 1, previousWeight, slot->weight, c.donor);
                c.updateWeight = true;
                c.rebuild = true;
            }
            c.rebuild |= kind() != before;
            return ok;
        }

        void Rebuild(Child& c, RE::Actor* a_actor)
        {
            const auto* base = a_actor->GetActorBase();
            const auto* old = a_actor->GetRace();
            if (base && base->race && old != base->race) {
                a_actor->SwitchRace(base->race, false);
                c.rebuild |= a_actor->GetRace() == base->race;
            }
            auto* process = a_actor->GetActorRuntimeData().currentProcess;
            if (!a_actor->Is3DLoaded() || !process) {
                return;
            }
            const auto* race = a_actor->GetRace();
            SKSE::log::info("{} ({:08X}): new body, {} -> {}{}", c.name, c.ref, old ? old->GetFormEditorID() : "?",
                race ? race->GetFormEditorID() : "?", c.rebuild ? ", with the skeleton" : "");
            if (std::exchange(c.rebuild, false)) {
                process->Set3DUpdateFlag(RE::RESET_3D_FLAGS::kSkeleton);
            }
            a_actor->DoReset3D(std::exchange(c.updateWeight, false));
            g_hairPending[c.ref] = 2;
        }

        bool BodyOnItsWay(const RE::Actor* a_actor)
        {
            const auto* cell = a_actor->IsDisabled() ? nullptr : a_actor->GetParentCell();
            return cell && cell->cellState.underlying() >= static_cast<std::uint8_t>(RE::TESObjectCELL::CellState::kBuilding3D) &&
                   cell->cellState != RE::TESObjectCELL::CellState::kDetaching;
        }

        bool PrepareSlot(Child& c)
        {
            const bool fresh = c.slot < 0;
            if (fresh) {
                c.slot = static_cast<std::int8_t>(FreeSlot());
            }
            if (c.slot < 0 || !Appearance::Slot(static_cast<std::uint32_t>(c.slot))) {
                const bool esp = Appearance::SlotCount() > 0 && Appearance::Slot(0);
                Notify(esp ? "Simple Baby Making: no more room for children." :
                             "Simple Baby Making: SimpleBabyMaking.esp is not active.");
                return false;
            }
            RepairLook(c);
            if (c.name.empty()) {
                c.name = NewName(c);
            }
            const bool ok = DressSlot(c);
            if (!ok && fresh) {
                c.slot = -1;
            }
            return ok;
        }

        RE::Actor* PlaceChild(Child& c, RE::TESObjectREFR* a_at)
        {
            c.state = ChildState::kGrowing;
            c.grown = Now() + 1.0f;
            c.ref = 0;
            if (!a_at || !PrepareSlot(c)) {
                SKSE::log::warn("Child {} could not be placed; next try on day {:.1f}", c.id, c.grown);
                return nullptr;
            }
            auto* base = Appearance::Slot(static_cast<std::uint32_t>(c.slot));
            auto placed = a_at->PlaceObjectAtMe(base, true);
            auto* actor = placed ? placed->As<RE::Actor>() : nullptr;
            if (!actor) {
                SKSE::log::error("Placing {} failed", c.name);
                return nullptr;
            }
            c.ref = actor->GetFormID();
            c.state = ChildState::kSpawned;
            c.adopted = c.settled = c.rebuild = c.updateWeight = false;
            c.missing = 0;
            g_hairPending[c.ref] = 2;
            SKSE::log::info("Placed {} ({:08X}) at {:08X}", c.name, c.ref, a_at->GetFormID());
            return actor;
        }

        void Settle(Child& c, RE::Actor* a_actor)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            const auto& city = kCities[c.city];
            auto join = [&](RE::TESFaction* f, std::int32_t rank) {
                if (f && a_actor->GetFactionRank(f, false) < 0) {
                    a_actor->AddToFaction(f, static_cast<std::int8_t>(rank));
                }
            };
            join(dh->LookupForm<RE::TESFaction>(kAdoptableFactionLocal, "HearthFires.esm"), kAdoptableRank);
            join(dh->LookupForm<RE::TESFaction>(kTownChildFactionLocal, "HearthFires.esm"), 0);
            join(RE::TESForm::LookupByID<RE::TESFaction>(city.town), 0);
            auto* crime = RE::TESForm::LookupByID<RE::TESFaction>(city.crime);
            join(crime, 0);
            if (auto* base = Appearance::Slot(static_cast<std::uint32_t>(c.slot)); base && crime) {
                base->crimeFaction = crime;
            }
            c.settled = true;
        }

        RE::TESObjectREFR* CityMarker(int a_city)
        {
            if (auto* marker = RE::TESForm::LookupByID<RE::TESObjectREFR>(kCities[a_city].marker)) {
                return marker;
            }
            auto* loc = RE::TESForm::LookupByID<RE::BGSLocation>(kCities[a_city].location);
            return loc ? loc->worldLocMarker.get().get() : nullptr;
        }

        void TickChild(Child& c);

        void SendToCity(Child& c, int a_city)
        {
            c.city = static_cast<std::int8_t>(a_city < 0 ? RandomCity() : a_city);
            if (auto* old = ChildActor(c)) {
                old->Disable();
                old->SetDelete(true);
            }
            if (auto* actor = PlaceChild(c, CityMarker(c.city))) {
                c.town = true;
                c.coming = false;
                Settle(c, actor);
                TickChild(c);
                Notify(fmt::format("{} is old enough to live on {} own, and has settled in {}.", c.name, c.female ? "her" : "his", kCities[c.city].name));
            }
        }

        RE::TESObjectREFR* HouseMarker(const Papyrus::ObjectPtr& a_script, int a_house)
        {
            constexpr std::array<const char*, 8> kMarkers{ "HouseSolitudeMarker", "HouseWindhelmMarker", "HouseMarkarthMarker",
                "HouseRiftenMarker", "HouseWhiterunMarker", "HouseFalkreathMarker", "HouseHjaalmarchMarker", "HousePaleMarker" };
            if (a_house >= kFirstCCHouse) {
                return Papyrus::RefInArray(CCHouseScript(), "CCHouseMarkers", static_cast<std::uint32_t>(a_house - kFirstCCHouse));
            }
            return a_house >= 1 && a_house <= static_cast<int>(kMarkers.size()) ? Papyrus::RefProperty(a_script, kMarkers[a_house - 1]) : nullptr;
        }

        const RE::TESObjectCELL* CellOf(const RE::TESObjectREFR* a)
        {
            const auto* cell = a ? a->GetParentCell() : nullptr;
            return cell || !a ? cell : a->GetSaveParentCell();
        }

        int Destination(const AdoptionInfo& a_info, const Papyrus::ObjectPtr& a_script, const RE::Actor* a_child = nullptr)
        {
            std::string number;
            if (a_child && a_info.quest && Papyrus::ParamCount(a_script, "MoveFamily") == 1) {
                for (auto* alias : a_info.quest->aliases) {
                    if (IsChildAlias(alias) && static_cast<RE::BGSRefAlias*>(alias)->GetActorReference() == a_child) {
                        number = std::string_view(alias->aliasName.c_str()).substr(5);
                    }
                }
                number = number == "1" ? "" : number;
            }
            for (const std::string where : { "newHome", "currentHome" }) {
                if (const int house = a_info.used > 0 ? Papyrus::IntProperty(a_script, (where + number).c_str()) : 0; house > 0) {
                    return house;
                }
            }
            return a_info.house;
        }

        void StartAdoption(Child& c)
        {
            const auto info = Adoption();
            const auto script = Papyrus::Bound(info.quest, kAdoptionScript);
            auto*      at = HouseMarker(script, Destination(info, script));
            if (!PlaceChild(c, at ? at : CityMarker(c.city))) {
                return;
            }
            c.town = !at;
            c.coming = true;
            c.state = ChildState::kAdoptPending;
            c.adoptStep = c.adoptTicks = c.adoptMoves = 0;
        }

        bool Together(RE::Actor* a_child)
        {
            const auto* here = Player()->GetCurrentLocation();
            return Near(Player(), a_child) || (here && here == a_child->GetCurrentLocation());
        }

        constexpr std::uint8_t kWalking = 4;

        void TickAdoption(Child& c, bool a_mayMove)
        {
            const auto info = Adoption();
            auto*      actor = ChildActor(c);
            const auto script = Papyrus::Bound(info.quest, kAdoptionScript);
            if (!actor || !script) {
                SKSE::log::warn("Adoption of {}: {}", c.name, actor ? "no adoption quest" : "the child is gone");
                c.state = ChildState::kSpawned;
                c.settled = false;
                return;
            }
            auto next = [&](std::uint8_t a_step) {
                c.adoptStep = a_step;
                c.adoptTicks = 0;
            };
            auto*     av = actor->AsActorValueOwner();
            const int waited = c.adoptTicks;
            c.adoptTicks = static_cast<std::uint8_t>(std::min(waited + 1, 250));
            if (!InFamily(info.quest, actor)) {
                if (c.adoptStep == 0 && Room(info, &c)) {
                    Papyrus::CallMethod(info.quest, kAdoptionScript, "SetStage", RE::MakeFunctionArguments(static_cast<std::int32_t>(10)));
                    next(1);
                } else if (c.adoptStep == 1 && (info.quest->IsEnabled() || waited >= 5)) {
                    const int house = Destination(info, script);
                    av->SetActorValue(RE::ActorValue::kVariable07, static_cast<float>(house > 0 ? house : 1));
                    const bool ok = Papyrus::CallMethod(info.quest, kAdoptionScript, "AdoptChild", RE::MakeFunctionArguments(std::move(actor)));
                    SKSE::log::info("AdoptChild({}) sent: {}, to house {}", c.name, ok, house);
                    next(2);
                } else if (c.adoptStep == 1 && waited == 2) {
                    SKSE::log::info("The adoption quest did not start with its stage; starting it");
                    info.quest->Start();
                } else if (c.adoptStep == 0 || waited >= 20) {
                    SKSE::log::warn("Adoption of {} failed at step {}", c.name, c.adoptStep);
                    if (c.town) {
                        c.state = ChildState::kSpawned;
                        c.settled = c.coming = false;
                        Notify(fmt::format("{} stays in {}.", c.name, kCities[c.city].name));
                    } else {
                        SendToCity(c, c.city);
                    }
                }
                return;
            }
            c.adopted = c.family = true;
            auto* faction = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESFaction>(kAdoptableFactionLocal, "HearthFires.esm");
            if (c.adoptStep <= 2 && faction && actor->GetFactionRank(faction, false) != kAdoptedRank && waited < 20) {
                return;
            }
            auto*       home = HouseMarker(script, Destination(info, script, actor));
            const auto* cell = CellOf(home);
            const bool  inside = cell && CellOf(actor) == cell;
            const bool  playerInside = cell && Player()->GetParentCell() == cell;
            const float order = av->GetActorValue(RE::ActorValue::kVariable06);
            if (order >= 0.0f) {
                const bool arrived = inside || !home;
                if (!arrived && waited < 60) {
                    return;
                }
                const bool here = !arrived && Together(actor);
                if (!arrived && !here) {
                    actor->MoveTo(home);
                }
                SKSE::log::info("{} is part of the family{}", c.name, arrived ? " and at home" : here ? ", with the player" : ", brought home");
                c.state = ChildState::kSpawned;
                c.settled = true;
                c.town = false;
                if (std::exchange(c.coming, false) && !here) {
                    Notify(fmt::format("{} has come home.", c.name));
                }
                return;
            }
            if (c.adoptStep <= 2 && (c.town || (!inside && Together(actor)))) {
                SKSE::log::info("{} {}", c.name, order == -1.0f ? "walks home" : "waits until the player has left");
                next(kWalking);
                return;
            }
            const bool moving = Papyrus::BoolProperty(script, "MovingTogglePackageOn");
            if (c.adoptStep <= 2 && moving) {
                if (a_mayMove) {
                    next(3);
                }
                return;
            }
            if (c.adoptStep == kWalking) {
                if (Together(actor) && !playerInside) {
                    c.adoptTicks = 0;
                    return;
                }
                if ((moving && waited < 90) || waited < (order == -1.0f ? 60 : 10)) {
                    return;
                }
            } else if (c.adoptStep == 3 && (waited < 30 || (waited < 90 && moving))) {
                return;
            }
            if (!a_mayMove) {
                return;
            }

            const bool watched = playerInside || (home && std::ranges::any_of(info.quest->aliases, [&](auto* alias) {
                auto* other = IsChildAlias(alias) ? static_cast<RE::BGSRefAlias*>(alias)->GetActorReference() : nullptr;
                return other && other != actor && CellOf(other) != cell && Together(other);
            }));

            const bool byChild = Papyrus::ParamCount(script, "MoveFamily") == 1;
            if (byChild && watched && !playerInside) {
                return;
            }
            if (c.adoptMoves >= 3) {
                SKSE::log::warn("{} did not finish moving in; the next load tries again", c.name);
                c.state = ChildState::kSpawned;
                c.settled = true;
                c.coming = false;
                return;
            }
            ++c.adoptMoves;
            next(3);
            if (watched && !inside) {
                SKSE::log::info("{} is brought into the house", c.name);
                actor->MoveTo(home);
                if (!byChild) {
                    return;
                }
            }
            const char* fn = watched && !byChild ? "DirtyMoveFamily" : "MoveFamily";
            auto*       args = byChild ? RE::MakeFunctionArguments(std::move(actor)) : RE::MakeFunctionArguments();
            SKSE::log::info("{} for {}: {}", fn, c.name, Papyrus::CallMethod(info.quest, kAdoptionScript, fn, args));
        }

        void TickAdoptions()
        {
            if (RE::UI::GetSingleton()->GameIsPaused()) {
                return;
            }
            for (auto& c : g_children) {
                if (c.state != ChildState::kAdoptPending) {
                    continue;
                }
                const bool busy = std::ranges::any_of(g_children, [&](const Child& o) {
                    return &o != &c && o.state == ChildState::kAdoptPending &&
                           (o.adoptStep == 1 || o.adoptStep == 3 ||
                               (o.adoptStep == 2 && c.adoptStep != 3 && (c.adoptStep != 2 || &o < &c)));
                });
                if (!busy || c.adoptStep != 0) {
                    TickAdoption(c, !busy);
                }
            }
        }

        void OfferHome(const Child& c, std::int8_t a_rank)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* faction = dh ? dh->LookupForm<RE::TESFaction>(Esp::kOwnChildFaction, Esp::kPlugin) : nullptr;
            auto* base = c.slot >= 0 ? Appearance::Slot(static_cast<std::uint32_t>(c.slot)) : nullptr;
            if (!faction || !base) {
                return;
            }
            for (auto& f : base->factions) {
                if (f.faction == faction) {
                    f.rank = a_rank;
                    return;
                }
            }
            RE::FACTION_RANK entry{};
            entry.faction = faction;
            entry.rank = a_rank;
            base->factions.push_back(entry);
        }

        void AskedHome(RE::FormID a_ref)
        {
            const auto it = std::ranges::find(g_children, a_ref, &Child::ref);
            if (g_removed || it == g_children.end() || it->state != ChildState::kSpawned || it->adopted) {
                return;
            }
            const auto info = Adoption();
            SKSE::log::info("Asked {} to come home: bedroom {} (house {}), children {} of {}", it->name, info.home, info.house, info.used, info.capacity);
            if (!Room(info)) {
                Notify(WhyNoRoom(info));
                return;
            }
            it->family = true;
            it->coming = true;
            it->state = ChildState::kAdoptPending;
            it->adoptStep = it->adoptTicks = it->adoptMoves = 0;
            OfferHome(*it, -1);
            Notify(fmt::format("{} is on {} way home.", it->name, it->female ? "her" : "his"));
        }

        void TickChild(Child& c)
        {
            auto* actor = ChildActor(c);
            if (!actor) {
                if (c.slot >= 0 && Appearance::Slot(static_cast<std::uint32_t>(c.slot)) && ++c.missing >= 5) {
                    SKSE::log::warn("{} ({:08X}) is gone from the world and will be placed again", c.name, c.ref);
                    c.ref = 0;
                    c.state = ChildState::kGrowing;
                    c.grown = Now();
                    c.declined = !c.family;
                    c.adopted = c.settled = c.town = false;
                    c.missing = 0;
                }
                return;
            }
            c.missing = 0;
            if (c.adopted && c.settled) {
                OfferHome(c, -1);
                return;
            }
            const auto info = Adoption();
            if (InFamily(info.quest, actor)) {
                const bool fresh = !c.adopted;
                if (fresh || actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kVariable06) < 0.0f) {
                    SKSE::log::info("{} {}", c.name, fresh ? "was adopted" : "has not moved in yet");
                    c.state = ChildState::kAdoptPending;
                    c.coming = true;
                    c.adoptStep = 2, c.adoptTicks = 0, c.adoptMoves = 0;
                }
                c.adopted = c.family = c.settled = true;
            } else if (c.adopted) {
                c.adopted = false;
                if (c.repair && Room(info, &c)) {
                    c.state = ChildState::kAdoptPending;
                    c.adoptStep = c.adoptTicks = c.adoptMoves = 0;
                } else if (c.repair) {
                    SendToCity(c, c.city);
                } else {
                    SKSE::log::info("{} is no longer in the family", c.name);
                    c.town = true;
                }
                c.repair = false;
            } else if (!c.settled) {
                Settle(c, actor);
            }
            const bool waiting = c.state == ChildState::kSpawned && !c.adopted && info.hearthfire && !g_removed;
            OfferHome(c, waiting ? (Room(info) ? 1 : 0) : -1);
        }

        RE::TESObjectBOOK* Letter()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? dh->LookupForm<RE::TESObjectBOOK>(Esp::kAdoptionLetter, Esp::kPlugin) : nullptr;
        }

        int CountOf(RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_item)
        {
            const auto counts = a_ref->GetInventoryCounts([&](const RE::TESBoundObject& a_object) { return &a_object == a_item; });
            const auto it = counts.find(a_item);
            return it != counts.end() ? it->second : 0;
        }

        void TidyLetters()
        {
            auto*      letter = Letter();
            auto*      player = Player();
            const auto open = static_cast<int>(std::ranges::count(g_children, ChildState::kLetterArrived, &Child::state));
            if (const int spare = letter && player ? CountOf(player, letter) - open : 0; spare > 0) {
                player->RemoveItem(letter, spare, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                RE::SendUIMessage::SendInventoryUpdateMessage(player, nullptr);
            }
        }

        RE::TESObjectREFR* CourierBag()
        {
            return Papyrus::RefProperty(Papyrus::Bound(RE::TESForm::LookupByID<RE::TESQuest>(kCourierQuest), "WICourierScript"), "pCourierContainer");
        }

        void TakeFromCourier()
        {
            auto* letter = Letter();
            if (auto* bag = letter ? CourierBag() : nullptr; bag && CountOf(bag, letter) > 0) {
                bag->RemoveItem(letter, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                Papyrus::CallMethod(RE::TESForm::LookupByID<RE::TESQuest>(kCourierQuest), "WICourierScript", "decrementItemCount",
                    RE::MakeFunctionArguments());
            }
        }

        void HandLetter(Child& c)
        {
            c.state = ChildState::kLetterArrived;
            c.grown = Now();
            TakeFromCourier();
            if (auto* letter = Letter()) {
                Player()->AddObjectToContainer(letter, nullptr, 1, nullptr);
                Notify(fmt::format("You have a letter about your {}.", c.female ? "daughter" : "son"));
            } else {
                LetterPopup(c);
            }
        }

        void SendAgain(Child& c)
        {
            if (c.state == ChildState::kLetterArrived && !Letter()) {
                c.state = ChildState::kLetterSent;
                c.grown = Now();
            }
        }

        void SendLetter(Child& c)
        {
            auto* courier = RE::TESForm::LookupByID<RE::TESQuest>(kCourierQuest);
            c.state = ChildState::kLetterSent;
            c.grown = Now();
            RE::TESForm* letter = Letter();
            const bool sent = letter && courier && Papyrus::CallMethod(courier, "WICourierScript", "addItemToContainer",
                                                       RE::MakeFunctionArguments(std::move(letter), static_cast<std::int32_t>(1)));
            SKSE::log::info("Letter for child {} ({}) {}", c.id, MotherName(c), sent ? "handed to the courier" : "given directly");
            if (!sent) {
                HandLetter(c);
            }
        }

        void ComeOfAge(Child& c)
        {
            const auto* mother = MotherOf(c.mother, c.motherBase);
            const bool  orphan = !c.family && mother && mother->IsDead();
            if (!c.family && !c.declined && !orphan) {
                SendLetter(c);
                return;
            }
            if (c.name.empty()) {
                c.name = NewName(c);
            }
            if (c.family && CanAdopt(&c)) {
                StartAdoption(c);
            } else {
                SendToCity(c, c.city);
            }
        }

        void Birth(std::size_t a_index)
        {
            if (a_index >= g_pregnancies.size()) {
                return;
            }
            Pregnancy p = g_pregnancies[a_index];
            g_pregnancies.erase(g_pregnancies.begin() + static_cast<std::ptrdiff_t>(a_index));
            if (p.debuffOn) {
                SetDebuff(p, false);
            }
            auto* mother = MotherOf(p.mother, p.motherBase);
            if (mother) {
                Remember(p, mother);
            } else if (!p.donor) {
                DecideChild(p);
            }
            ShowPregnant(mother, -1);
            const float now = Now();
            Recovery    r;
            r.mother = p.mother;
            r.motherBase = p.motherBase;
            r.start = mother ? now : std::min(now, p.due);
            r.belly = std::max(p.belly, 0.0f);
            r.breast = std::max(p.breast, 0.0f);
            if (mother && GetSettings().recoveryDays.load() <= 0.0f) {
                ApplyMorphs(mother, 0.0f, 0.0f);
                r.belly = r.breast = r.lastBelly = r.lastBreast = 0.0f;
            }
            if (r.mother) {
                g_recoveries.push_back(r);
            }

            Child c;
            c.id = g_nextChildId++;
            c.mother = p.mother;
            c.motherBase = p.motherBase;
            c.motherName = p.motherName;
            c.father = p.father;
            c.childRace = p.childRace;
            c.female = p.female;
            c.donor = p.donor;
            c.hair = p.hair;
            c.family = p.mother == kPlayer || p.spouse || (mother && mother == g_testSpouse.get());
            c.born = r.start;
            c.grown = c.born + GetSettings().growthDays.load();
            if (!mother) {
                c.grown = std::max(c.grown, now + 1.0f);
            }
            const int home = HomeCityOf(mother);
            c.city = static_cast<std::int8_t>(home >= 0 ? home : p.city >= 0 ? p.city : RandomCity());
            g_children.push_back(c);
            auto& stored = g_children.back();

            const std::string kind = c.female ? "daughter" : "son";
            if (c.family) {
                NamingPopup(stored);
            } else {
                Notify(fmt::format("{} gave birth to your {}.", MotherName(c), kind));
            }
            SKSE::log::info("Birth: child {} ({}) of {} and {}, family {}, home city {}", c.id, kind, MotherName(c),
                NameOf(c.father, p.fatherName), c.family, kCities[c.city].name);
        }

        std::vector<RE::Actor*> SpousesNear(RE::Actor* a_player)
        {
            std::vector<RE::Actor*> out;
            if (auto* test = g_testSpouse.get()) {
                if (!test->IsDead() && Near(a_player, test)) {
                    out.push_back(test);
                }
                return out;
            }
            if (auto* lists = RE::ProcessLists::GetSingleton()) {
                for (auto& handle : lists->highActorHandles) {
                    if (auto a = handle.get(); a && !a->IsDead() && IsSpouse(a.get()) && Near(a_player, a.get())) {
                        out.push_back(a.get());
                    }
                }
            }
            return out;
        }

        const char* StateName(ChildState s)
        {
            switch (s) {
            case ChildState::kLetterSent:
                return "letter on its way";
            case ChildState::kLetterArrived:
                return "letter waiting for your answer";
            case ChildState::kAdoptPending:
                return "joining your family";
            case ChildState::kNameThenAdopt:
                return "waiting for a name";
            default:
                return "";
            }
        }

        bool Forgetting();

        void BuildStatus()
        {
            Status st;
            const float now = Now();
            const auto info = Adoption();
            if (g_removed) {
                st.lines.push_back(Forgetting() ? "Getting ready for uninstall. A message tells you when to save." :
                                                  "Prepared for uninstall. Load a save to use it again.");
            } else if (!GetSettings().enabled) {
                st.lines.push_back("Switched off: no pregnancies, births or letters.");
            }
            if (!Morphs::Available()) {
                st.lines.push_back("RaceMenu not found: the belly does not show.");
            }
            st.lines.push_back(fmt::format("Day {:.1f}. Pregnant: {}. Recovering: {}. Children: {}.", now,
                g_pregnancies.size(), g_recoveries.size(), g_children.size()));
            st.lines.push_back(info.hearthfire ?
                                   fmt::format("Children in your family: {} of {}. House with a child's bedroom: {}.", info.used,
                                       info.capacity, info.home ? "yes" : "no") :
                                   std::string("Hearthfire is not loaded: no adoption."));
            if (g_testSpouse) {
                st.lines.push_back(fmt::format("Test spouse: {}.", NameOf(g_testSpouse->GetFormID())));
            }
            auto* sp = Spouse();
            st.lines.push_back(fmt::format("{}: {}. OStim: {}.", g_testSpouse ? "Marriage quest" : "Spouse", sp ? NameOf(sp->GetFormID()) : "none",
                OStimBridge::StatusText()));
            st.lines.push_back(fmt::format("Faces for children (girls/boys): {}.", Appearance::Summary()));
            int usedSlots = 0;
            for (const auto& c : g_children) {
                usedSlots += c.slot >= 0;
            }
            st.lines.push_back(fmt::format("Grown children: {} of {}.", usedSlots, Appearance::SlotCount()));
            const auto parent = [](RE::FormID a_id, const std::string& a_known) { return a_id == kPlayer ? "you" : NameOf(a_id, a_known); };
            for (const auto& p : g_pregnancies) {
                const float len = std::max(p.due - p.conceived, 0.01f);
                st.pregnancyIds.push_back(p.key);
                st.pregnancies.push_back(fmt::format("{} (father: {}): day {:.1f} of {:.0f}, belly {:.2f}, breasts {:.2f}{}",
                    NameOf(p.mother, p.motherName), parent(p.father, p.fatherName), now - p.conceived, len, std::max(p.belly, 0.0f),
                    std::max(p.breast, 0.0f), now >= p.due ? ", due" : ""));
            }
            for (const auto& c : g_children) {
                st.childIds.push_back(c.id);
                st.children.push_back(fmt::format("#{} {} ({}, mother: {}): {}", c.id, c.name.empty() ? "No name yet" : c.name,
                    c.female ? "girl" : "boy", parent(c.mother, c.motherName),
                    c.state == ChildState::kGrowing ? fmt::format("grows up in {:.1f} days", std::max(c.grown - now, 0.0f)) :
                    c.state != ChildState::kSpawned ? std::string(StateName(c.state)) :
                    c.adopted                       ? std::string("lives with you") :
                                                      fmt::format("lives in {}", kCities[c.city].name)));
            }
            std::lock_guard lock(g_uiMutex);
            g_status = std::move(st);
        }

        bool IsQueued(PopupKind a_kind, std::uint32_t a_id)
        {
            return std::ranges::any_of(g_popups, [&](const Popup& p) { return p.kind == a_kind && p.id == a_id; });
        }

        void OnLetterRead()
        {
            const bool arrived = std::ranges::contains(g_children, ChildState::kLetterArrived, &Child::state);
            for (auto& c : g_children) {
                if (!arrived && c.state == ChildState::kLetterSent) {
                    TakeFromCourier();
                    c.state = ChildState::kLetterArrived;
                    c.grown = Now();
                }
                if (c.state == ChildState::kLetterArrived && !IsQueued(PopupKind::kLetter, c.id)) {
                    LetterPopup(c);
                }
            }
        }

        void Named(Child& c)
        {
            if (c.state == ChildState::kNameThenAdopt) {
                if (CanAdopt(&c)) {
                    StartAdoption(c);
                } else {
                    SendToCity(c, c.city);
                }
            } else if (c.slot >= 0 && c.ref) {
                DressSlot(c);
            }
        }

        void ApplyAnswer(PopupKind a_kind, std::uint32_t a_id, int a_choice, const std::string& a_name)
        {
            if (std::erase_if(g_popups, [&](const Popup& p) { return p.kind == a_kind && p.id == a_id; }) == 0) {
                return;
            }
            switch (a_kind) {
            case PopupKind::kProtection:
                if (a_choice == 1) {
                    g_protectedThreads.insert(static_cast<std::int32_t>(a_id));
                } else {
                    g_protectedThreads.erase(static_cast<std::int32_t>(a_id));
                }
                SKSE::log::info("OStim thread {}: protection {}", a_id, a_choice == 1 ? "yes" : "no");
                break;
            case PopupKind::kNaming:
                if (auto* c = FindChild(a_id)) {
                    c->name = a_name.empty() ? NewName(*c) : a_name;
                    SKSE::log::info("Child {} named {}", c->id, c->name);
                    if (c->state == ChildState::kGrowing && Now() < c->grown) {
                        Notify(fmt::format("A nurse will look after {} for now.", c->name));
                    }
                    Named(*c);
                } else {
                    SKSE::log::info("Naming test: '{}'", a_name);
                }
                break;
            case PopupKind::kLetter:
                if (auto* c = FindChild(a_id); c && c->state == ChildState::kLetterArrived) {
                    if (a_choice == 1) {
                        if (const auto info = Adoption(); !Room(info, c)) {
                            Notify(WhyNoRoom(info));
                            break;
                        }
                        c->family = true;
                        if (c->name.empty()) {
                            c->state = ChildState::kNameThenAdopt;
                            NamingPopup(*c);
                        } else {
                            StartAdoption(*c);
                        }
                    } else {
                        c->declined = true;
                        SendToCity(*c, c->city);
                    }
                    TidyLetters();
                }
                break;
            }
            BuildStatus();
        }

        bool CanAsk()
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !g_inGame) {
                return false;
            }
            for (auto name : { "Loading Menu"sv, "Main Menu"sv, "Fader Menu"sv, "Sleep/Wait Menu"sv, "Dialogue Menu"sv, "Book Menu"sv,
                     "MessageBoxMenu"sv, "CustomMenu"sv, "RaceSex Menu"sv, "Console"sv }) {
                if (ui->IsMenuOpen(name)) {
                    return false;
                }
            }
            return true;
        }

        void Answer(PopupKind a_kind, std::uint32_t a_id, int a_choice, const std::string& a_name)
        {
            g_asking = false;
            ApplyAnswer(a_kind, a_id, a_choice, a_name);
            PumpPopups();
        }

        void AskAgain()
        {
            g_asking = false;
            PumpPopups();
        }

        std::string Trimmed(const std::string& a_text)
        {
            const auto first = a_text.find_first_not_of(" \t\r\n");
            return first == std::string::npos ? std::string{} : a_text.substr(first, a_text.find_last_not_of(" \t\r\n") - first + 1).substr(0, 60);
        }

        void AskName(Popup& p)
        {
            if (p.names.empty()) {
                for (int guard = 0; p.names.size() < 3 && guard < 50; ++guard) {
                    auto n = Names::Random(p.raceKey, p.female, g_rng);
                    if ((guard < 40 || !p.seen.empty()) && NameTaken(n, p.id)) {
                        continue;
                    }
                    if (std::ranges::find(p.names, n) == p.names.end() && std::ranges::find(p.seen, n) == p.seen.end()) {
                        p.names.push_back(n);
                    }
                }
                if (p.names.size() < 3) {
                    p.names.clear();
                    p.seen.clear();
                    AskName(p);
                    return;
                }
                p.seen.insert(p.seen.end(), p.names.begin(), p.names.end());
            }
            auto buttons = p.names;
            buttons.push_back("Other names");
            if (Dialogs::CanType()) {
                buttons.push_back("Write a name");
            }
            Dialogs::Message(p.body, buttons, [id = p.id, names = p.names](int b) {
                if (b >= 0 && b < static_cast<int>(names.size())) {
                    Answer(PopupKind::kNaming, id, 1, names[static_cast<std::size_t>(b)]);
                } else if (b == static_cast<int>(names.size())) {
                    if (!g_popups.empty() && g_popups.front().kind == PopupKind::kNaming && g_popups.front().id == id) {
                        g_popups.front().names.clear();
                    }
                    AskAgain();
                } else if (!Dialogs::AskText({}, [id](std::string a_typed) {
                               if (const auto text = Trimmed(a_typed); text.empty()) {
                                   AskAgain();
                               } else {
                                   Answer(PopupKind::kNaming, id, 1, text);
                               }
                           })) {
                    AskAgain();
                }
            }, true);
        }

        void PumpPopups()
        {
            if (g_asking || g_popups.empty() || !CanAsk()) {
                return;
            }

            const bool fighting = Player()->IsInCombat();
            const auto next = std::ranges::find_if(g_popups, [&](const Popup& p) { return !fighting || p.kind == PopupKind::kProtection; });
            if (next == g_popups.end()) {
                return;
            }
            std::rotate(g_popups.begin(), next, next + 1);
            g_asking = true;
            g_askTicks = 0;
            auto& p = g_popups.front();
            switch (p.kind) {
            case PopupKind::kNaming:
                AskName(p);
                break;
            case PopupKind::kProtection:
                Dialogs::Message("Take precautions?", { "Yes", "No" },
                    [id = p.id](int b) { Answer(PopupKind::kProtection, id, b == 0 ? 1 : 0, {}); });
                break;
            case PopupKind::kLetter:
                {
                    const auto* child = FindChild(p.id);
                    p.canAdopt = CanAdopt(child);
                }
                {
                    std::string              body = p.body;
                    std::vector<std::string> buttons;
                    if (p.canAdopt) {
                        buttons.push_back(p.female ? "Bring her home" : "Bring him home");
                    } else {
                        body += "\n\nYou have no home with a free child's bed.";
                    }
                    buttons.push_back(fmt::format("Let {} live in {}", p.female ? "her" : "him", p.city));
                    buttons.push_back("Not yet");
                    Dialogs::Message(body, buttons, [id = p.id, offset = p.canAdopt ? 0 : 1](int b) {
                        switch (b + offset) {
                        case 0:
                            Answer(PopupKind::kLetter, id, 1, {});
                            break;
                        case 1:
                            Answer(PopupKind::kLetter, id, 0, {});
                            break;
                        default:
                            std::erase_if(g_popups, [&](const Popup& q) { return q.kind == PopupKind::kLetter && q.id == id; });
                            if (auto* c = FindChild(id)) {
                                SendAgain(*c);
                            }
                            AskAgain();
                            break;
                        }
                    });
                }
                break;
            }
        }

        void WatchPopups()
        {
            if (g_asking) {
                auto* ui = RE::UI::GetSingleton();
                const bool open = ui && (ui->IsMenuOpen("MessageBoxMenu") || ui->IsMenuOpen("CustomMenu"));
                g_askTicks = open ? 0 : g_askTicks + 1;
                if (g_askTicks >= 3) {
                    Dialogs::DropText();
                    g_asking = false;
                }
            }
            PumpPopups();
        }

        void Hide(Pregnancy& p, RE::Actor* a_mother)
        {
            if (p.debuffOn) {
                SetDebuff(p, false);
            }
            if (a_mother && !p.hidden) {
                ShowPregnant(a_mother, -1);
                ApplyMorphs(a_mother, 0.0f, 0.0f);
                p.belly = p.breast = -1.0f;
                p.shownDays = -1;
                p.hidden = true;
            }
        }

        void LeaveOn(const Pregnancy& p)
        {
            if (!p.mother) {
                return;
            }
            Recovery r;
            r.mother = p.mother;
            r.motherBase = p.motherBase;
            r.start = Now() - std::max(kRestDays, GetSettings().recoveryDays.load());
            r.belly = std::max(p.belly, 0.0f);
            r.breast = std::max(p.breast, 0.0f);
            g_recoveries.push_back(r);
        }

        void Undo(RE::FormID a_id, RE::FormID a_base)
        {
            auto*      other = StillHer(a_id, a_base) ? nullptr : ActorOf(a_id);
            const auto own = [&](const auto& x) { return x.mother == a_id && MotherOf(x.mother, x.motherBase); };
            if (std::ranges::any_of(g_pregnancies, own) || std::ranges::any_of(g_recoveries, own)) {
                return;
            }
            if (other && other->Is3DLoaded() && g_undone.insert(a_id).second) {
                SKSE::log::info("{:08X} is {} now: the belly is taken away", a_id, NameOf(a_id));
                ShowPregnant(other, -1);
                ApplyMorphs(other, 0.0f, 0.0f);
            }
        }

        void TickPregnancies(bool a_on, float a_now)
        {
            auto& s = GetSettings();
            for (std::size_t i = 0; i < g_pregnancies.size();) {
                auto& p = g_pregnancies[i];
                auto* mother = MotherOf(p.mother, p.motherBase);
                if (!a_on) {
                    Hide(p, mother);
                    ++i;
                    continue;
                }
                p.hidden = false;
                if (!mother) {
                    Undo(p.mother, p.motherBase);
                    if (a_now >= p.due) {
                        Birth(i);
                    } else {
                        ++i;
                    }
                    continue;
                }
                if (mother->IsDead() && !mother->IsPlayerRef()) {
                    SKSE::log::info("{} is dead: her pregnancy is over", NameOf(p.mother));
                    ShowPregnant(mother, -1);
                    ApplyMorphs(mother, 0.0f, 0.0f);
                    g_pregnancies.erase(g_pregnancies.begin() + static_cast<std::ptrdiff_t>(i));
                    continue;
                }
                Remember(p, mother);
                const float len = std::max(p.due - p.conceived, 0.01f);
                const float prog = std::clamp((a_now - p.conceived) / len, 0.0f, 1.0f);
                const float belly = s.bellyScale * prog;
                const float breast = s.breastScale * std::min(1.0f, prog * 1.3f);
                if (g_forceMorphs || p.fresh || std::abs(belly - p.belly) >= 0.01f || std::abs(breast - p.breast) >= 0.01f) {
                    p.fresh = false;
                    p.belly = belly;
                    p.breast = breast;
                    FitClothes(mother);
                    ApplyMorphs(mother, belly, breast);
                } else if (belly > 0.0f && FitClothes(mother)) {
                    Morphs::Refresh(mother);
                }
                if (const int left = std::max(0, static_cast<int>(std::ceil(p.due - a_now))); left != p.shownDays) {
                    p.shownDays = left;
                    ShowPregnant(mother, left);
                }
                if (a_now >= p.due) {
                    const bool self = mother->IsPlayerRef();
                    if (!self && !mother->IsPlayerTeammate()) {
                        Birth(i);
                        continue;
                    }
                    if (!p.dueNotified && CanAsk() && !Player()->IsInCombat()) {
                        p.dueNotified = true;
                        MessageBox(self ? std::string("The baby is coming. You need to find a bed and lie down.") :
                                          fmt::format("{}'s baby is coming. Find a bed and stop for the night.", NameOf(p.mother)));
                    }
                    if (self && p.dueNotified && s.overdueDebuff != p.debuffOn) {
                        SetDebuff(p, s.overdueDebuff);
                    }
                }
                ++i;
            }
        }

        void TickRecoveries(bool a_on, float a_now)
        {
            const float days = a_on ? GetSettings().recoveryDays.load() : 0.0f;
            for (std::size_t i = 0; i < g_recoveries.size();) {
                auto&       r = g_recoveries[i];
                auto*       mother = MotherOf(r.mother, r.motherBase);
                const float gone = a_now - r.start;
                if (!mother) {
                    Undo(r.mother, r.motherBase);
                    if ((r.mother >= kRuntimeForms || !StillHer(r.mother, r.motherBase)) && gone >= GetSettings().recoveryDays.load() + kForgetDays) {
                        g_recoveries.erase(g_recoveries.begin() + static_cast<std::ptrdiff_t>(i));
                    } else {
                        ++i;
                    }
                    continue;
                }
                const bool first = r.lastBelly < 0.0f;
                if (first) {
                    ShowPregnant(mother, -1);
                }
                const float k = days > 0.0f ? std::clamp(1.0f - gone / days, 0.0f, 1.0f) : 0.0f;
                if (k <= 0.0f) {
                    r.belly = r.breast = 0.0f;
                }
                const float belly = r.belly * k, breast = r.breast * k;
                const bool  cleared = belly <= 0.0f && breast <= 0.0f && r.lastBelly == 0.0f && r.lastBreast == 0.0f;
                if (!cleared && (g_forceMorphs || k <= 0.0f || std::abs(belly - r.lastBelly) >= 0.01f ||
                                    std::abs(breast - r.lastBreast) >= 0.01f)) {
                    r.lastBelly = belly;
                    r.lastBreast = breast;
                    FitClothes(mother);
                    ApplyMorphs(mother, belly, breast);
                } else if (belly > 0.0f && FitClothes(mother)) {
                    Morphs::Refresh(mother);
                }
                if (k <= 0.0f && (gone >= kRestDays || g_removed)) {
                    if (g_removed) {
                        g_forget.insert(mother->GetFormID());
                    }
                    g_recoveries.erase(g_recoveries.begin() + static_cast<std::ptrdiff_t>(i));
                    continue;
                }
                ++i;
            }
        }

        void TickEntries()
        {
            if (g_settleTicks-- > 0) {
                return;
            }
            g_settleTicks = 30;
            if (g_removed) {
                return;
            }
            std::unordered_set<RE::FormID> seen;
            const auto settle = [&](RE::Actor* a) {
                if (a && a->Is3DLoaded() && IsFemale(a) && seen.insert(a->GetFormID()).second) {
                    Morphs::Settle(a);
                }
            };
            for (const auto& p : g_pregnancies) {
                auto* mother = MotherOf(p.mother, p.motherBase);
                if (!mother || p.hidden) {
                    continue;
                }
                seen.insert(mother->GetFormID());
                if (mother->Is3DLoaded() && !p.fresh && p.belly >= 0.0f) {
                    Morphs::Check(mother, p.belly, p.breast);
                }
            }
            for (const auto& r : g_recoveries) {
                auto* mother = MotherOf(r.mother, r.motherBase);
                if (!mother || (r.belly <= 0.0f && r.breast <= 0.0f)) {
                    continue;
                }
                seen.insert(mother->GetFormID());
                if (mother->Is3DLoaded() && (r.lastBelly > 0.0f || r.lastBreast > 0.0f)) {
                    Morphs::Check(mother, r.lastBelly, r.lastBreast);
                }
            }
            settle(Player());
            for (const auto& c : g_children) {
                settle(MotherOf(c.mother, c.motherBase));
            }
            for (const auto& r : g_recoveries) {
                settle(MotherOf(r.mother, r.motherBase));
            }

            if (auto* lists = RE::ProcessLists::GetSingleton()) {
                int left = 8;
                for (auto& handle : lists->highActorHandles) {
                    const auto actor = handle.get();
                    if (!actor || !actor->Is3DLoaded() || !IsFemale(actor.get()) || g_looked.contains(actor->GetFormID())) {
                        continue;
                    }
                    if (left-- == 0) {
                        g_settleTicks = 2;
                        break;
                    }
                    g_looked.insert(actor->GetFormID());
                    settle(actor.get());
                }
            }
        }

        void TickChildren(bool a_on, float a_now)
        {
            for (auto& c : g_children) {
                switch (c.state) {
                case ChildState::kGrowing:
                    if (!c.family && !c.declined && IsSpouse(MotherOf(c.mother, c.motherBase))) {
                        c.family = true;
                        SKSE::log::info("Child {} belongs to the family now", c.id);
                        if (c.name.empty()) {
                            NamingPopup(c);
                        }
                    }
                    if (a_on && a_now >= c.grown && !IsQueued(PopupKind::kNaming, c.id)) {
                        ComeOfAge(c);
                    }
                    break;
                case ChildState::kSpawned:
                    TickChild(c);
                    break;
                case ChildState::kLetterSent:
                    if (a_on && a_now >= c.grown + kCourierDays) {
                        HandLetter(c);
                    }
                    break;
                case ChildState::kLetterArrived:
                    if (a_on && a_now >= c.grown + kLetterDays && !IsQueued(PopupKind::kLetter, c.id)) {
                        SKSE::log::info("Child {}: the letter was never answered", c.id);
                        c.declined = true;
                        c.state = ChildState::kGrowing;
                        TidyLetters();
                    }
                    break;
                default:
                    break;
                }
            }
            TickAdoptions();
        }

        std::pair<const RE::NiAVObject*, const RE::NiAVObject*> BodyAndHead(RE::Actor* a_actor)
        {
            auto* body = a_actor && a_actor->Is3DLoaded() ? a_actor->Get3D(false) : nullptr;
            return { body, body ? body->GetObjectByName("BSFaceGenNiNodeSkinned") : nullptr };
        }

        void TickLooks()
        {
            for (auto& c : g_children) {
                auto*      child = ChildActor(c);
                const auto now = BodyAndHead(child);
                if (!now.first) {
                    g_painted.erase(c.ref);
                    if (c.rebuild && (!child || !BodyOnItsWay(child))) {
                        c.rebuild = c.updateWeight = false;
                    }
                } else if (c.rebuild) {
                    Rebuild(c, child);
                } else if (const auto seen = g_painted.find(c.ref); seen == g_painted.end() || seen->second != now) {
                    g_hairPending.try_emplace(c.ref, 2);
                }
            }
            for (auto it = g_hairPending.begin(); it != g_hairPending.end();) {
                if (--it->second > 0) {
                    ++it;
                    continue;
                }
                const auto child = std::ranges::find(g_children, it->first, &Child::ref);
                auto*      actor = child != g_children.end() ? ChildActor(*child) : nullptr;
                const auto wrong = [&]() {
                    return actor->GetActorBase()->race && actor->GetRace() != actor->GetActorBase()->race && !actor->IsDead();
                };
                if (actor && wrong()) {
                    Rebuild(*child, actor);
                    if (!wrong()) {
                        it->second = 2;
                        ++it;
                        continue;
                    }
                }
                if (actor && actor->Is3DLoaded()) {
                    Appearance::ApplyLoaded(actor, child->hair);
                    g_painted[child->ref] = BodyAndHead(actor);
                }
                it = g_hairPending.erase(it);
            }
        }

        constexpr const char* kReady = "Simple Baby Making is ready to be removed. Save now.";

        void ForgetNext()
        {
            const auto turn = ++g_forgetTurn;
            if (g_forget.empty()) {
                g_forgetWait = 0;
                Notify(kReady);
                return;
            }
            auto* actor = ActorOf(*g_forget.begin());
            g_forget.erase(g_forget.begin());
            g_forgetWait = 15;
            Morphs::Forget(actor, [turn]() {
                if (turn == g_forgetTurn) {
                    ForgetNext();
                }
            });
        }

        bool Forgetting() { return g_forgetList > 0 || g_forgetWait > 0 || !g_forget.empty(); }

        void TickForget()
        {
            const int step = RE::UI::GetSingleton()->GameIsPaused() ? 0 : 1;
            if (g_forgetList > 0) {
                g_forgetList -= step;
                return;
            }
            if (g_forgetWait > 0 ? (g_forgetWait -= step) == 0 : !g_forget.empty()) {
                ForgetNext();
            }
        }

        void Tick()
        {
            auto* player = Player();
            if (!player || !player->Is3DLoaded() || !g_inGame) {
                return;
            }
            if (g_testSpouse && (g_testSpouse->IsDead() || g_testSpouse->IsDeleted() || g_testSpouse->IsChild())) {
                SetTestSpouse(nullptr);
            }
            const bool  on = On();
            const float now = Now();
            TickForget();
            TickPregnancies(on, now);
            TickRecoveries(on, now);
            g_forceMorphs = false;
            TickEntries();
            TickChildren(on, now);
            TickLooks();
            SetGlobal(Esp::kCanAskGlobal,
                on && GetSettings().askPartner && now >= g_nextTry && !PregnancyOf(kPlayer) && !Resting(kPlayer) ? 1.0f : 0.0f);
            WatchPopups();
            BuildStatus();
        }

        void ReapplySlots()
        {
            for (auto& c : g_children) {
                if (c.slot >= 0 && c.ref && Appearance::Slot(static_cast<std::uint32_t>(c.slot))) {
                    RepairLook(c);
                    DressSlot(c);
                }
            }
        }

        class EventSink final :
            public RE::BSTEventSink<RE::TESSleepStopEvent>,
            public RE::BSTEventSink<RE::TESContainerChangedEvent>,
            public RE::BSTEventSink<RE::TESObjectLoadedEvent>,
            public RE::BSTEventSink<RE::TESTopicInfoEvent>,
            public RE::BSTEventSink<RE::TESEquipEvent>,
            public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            std::atomic<RE::FormID> partner{ 0 };
            std::atomic<RE::FormID> child{ 0 };

            static EventSink* Get()
            {
                static EventSink s;
                return &s;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent*, RE::BSTEventSource<RE::TESSleepStopEvent>*) override
            {
                Soon([]() { OnSleepStop(); });
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event,
                RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
            {
                if (a_event && a_event->newContainer == kPlayer && a_event->oldContainer && a_event->baseObj == LetterID()) {
                    Soon([from = a_event->oldContainer]() {
                        if (const auto* bag = CourierBag(); bag && bag->GetFormID() != from) {
                            return;
                        }
                        for (auto& c : g_children) {
                            if (c.state == ChildState::kLetterSent) {
                                c.state = ChildState::kLetterArrived;
                                c.grown = Now();
                            }
                        }
                        TidyLetters();
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* a_event,
                RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override
            {
                if (a_event && a_event->loaded) {
                    Soon([id = a_event->formID]() {
                        for (const auto& c : g_children) {
                            if (c.ref == id) {
                                g_hairPending[c.ref] = 1;
                            }
                        }
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_event, RE::BSTEventSource<RE::TESEquipEvent>*) override
            {
                if (a_event && a_event->actor) {
                    Soon([id = a_event->actor->GetFormID()]() {
                        if (!PregnancyOf(id) || !On()) {
                            return;
                        }
                        for (const auto wait : { 100ms, 400ms }) {
                            Later(wait, [id]() {
                                if (auto* mother = ActorOf(id); mother && On() && PregnancyOf(id) && FitClothes(mother)) {
                                    Morphs::Refresh(mother);
                                }
                            });
                        }
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent* a_event, RE::BSTEventSource<RE::TESTopicInfoEvent>*) override
            {
                if (a_event && a_event->speakerRef && a_event->type == RE::TESTopicInfoEvent::TopicInfoEventType::kTopicBegin) {
                    if (Said(Esp::kAskTopic, *a_event)) {
                        partner = a_event->speakerRef->GetFormID();
                    } else if (Said(Esp::kHomeTopic, *a_event)) {
                        child = a_event->speakerRef->GetFormID();
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->menuName == RE::DialogueMenu::MENU_NAME && a_event->opening) {
                    partner = 0;
                    child = 0;
                } else if (a_event->menuName == RE::DialogueMenu::MENU_NAME && partner) {
                    Soon([id = partner.exchange(0)]() { TryWith(ActorOf(id), "Asked"); });
                } else if (a_event->menuName == RE::DialogueMenu::MENU_NAME && child) {
                    Soon([id = child.exchange(0)]() { AskedHome(id); });
                } else if (a_event->menuName == RE::BookMenu::MENU_NAME) {
                    if (a_event->opening) {
                        auto* book = RE::BookMenu::GetTargetForm();
                        g_letterOpen = book && book->GetFormID() == LetterID();
                    } else if (g_letterOpen) {
                        g_letterOpen = false;
                        Soon([]() { OnLetterRead(); });
                    }
                } else if (a_event->menuName == RE::MainMenu::MENU_NAME && a_event->opening) {
                    Soon([]() {
                        g_inGame = false;
                        Revert(nullptr);
                    });
                } else if (a_event->menuName == RE::RaceSexMenu::MENU_NAME && !a_event->opening) {
                    Soon([]() { g_settleTicks = 0; });
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:

            static bool Said(RE::FormID a_topic, const RE::TESTopicInfoEvent& a_event)
            {
                auto* dh = RE::TESDataHandler::GetSingleton();
                auto* topic = dh ? dh->LookupForm<RE::TESTopic>(a_topic, Esp::kPlugin) : nullptr;
                if (!topic || !topic->topicInfos) {
                    return false;
                }
                auto* mtm = RE::MenuTopicManager::GetSingleton();
                auto* said = mtm && mtm->menuOpen && mtm->speaker.get().get() == a_event.speakerRef.get() ? mtm->lastSelectedDialogue : nullptr;
                const bool chosen = said && said->parentTopic == topic;
                for (std::uint32_t i = 0; i < topic->numTopicInfos; ++i) {
                    const auto* info = topic->topicInfos[i];
                    if (info && (info->GetFormID() == a_event.topicInfoFormID ||
                                    (chosen && info->dataInfo && info->dataInfo->GetFormID() == a_event.topicInfoFormID))) {
                        return true;
                    }
                }
                return false;
            }

            static RE::FormID LetterID()
            {
                static const RE::FormID id = []() {
                    auto* dh = RE::TESDataHandler::GetSingleton();
                    auto* letter = dh ? dh->LookupForm(Esp::kAdoptionLetter, Esp::kPlugin) : nullptr;
                    return letter ? letter->GetFormID() : RE::FormID{ 0 };
                }();
                return id;
            }

            static void OnSleepStop()
            {
                auto& s = GetSettings();
                auto* player = Player();
                if (!On() || !player || !g_inGame) {
                    return;
                }
                bool born = false;

                for (std::size_t i = 0; i < g_pregnancies.size();) {
                    auto& p = g_pregnancies[i];
                    auto* mother = MotherOf(p.mother, p.motherBase);
                    if (Now() >= p.due && mother && (mother->IsPlayerRef() || (mother->IsPlayerTeammate() && !mother->IsDead()))) {
                        Birth(i);
                        born = true;
                        continue;
                    }
                    ++i;
                }
                if (s.sleepWithSpouse && !born) {
                    for (auto* spouse : SpousesNear(player)) {
                        if (IsFemale(player) != IsFemale(spouse)) {
                            RE::Actor* mother = IsFemale(player) ? static_cast<RE::Actor*>(player) : spouse;
                            RE::Actor* father = mother == player ? spouse : static_cast<RE::Actor*>(player);
                            Roll(mother, father, "Slept near spouse", s.spouseChance);
                        }
                    }
                }
            }
        };

        struct TestHouse
        {
            int         house;
            const char* name;
            const char* flag;
            const char* owned;
            const char* purchase;
            const char* bedroom;
            RE::FormID  price;
            RE::FormID  cell;
        };
        constexpr std::array<TestHouse, 4> kTestHouses{ {
            { 5, "Breezehome", "BYOHAdoption_HasChildBedroom_Whiterun", "WhiterunHouseVar", "Fragment_0", "Whiterun_EnableChildBedroom", 0x0F728B, 0x0165A8 },
            { 4, "Honeyside", "BYOHAdoption_HasChildBedroom_Riften", "RiftenHouseVar", "Fragment_5", "Riften_EnableChildBedroom", 0x0F728D, 0x016BDD },
            { 3, "Vlindrel Hall", "BYOHAdoption_HasChildBedroom_Markarth", "MarkarthHouseVar", "Fragment_6", "Markarth_EnableChildBedroom", 0x0F728E, 0x016DFA },
            { 1, "Proudspire Manor", "BYOHAdoption_HasChildBedroom_Solitude", "SolitudeHouseVar", "Fragment_3", "Solitude_EnableChildBedroom", 0x0F728C, 0x016A06 },
        } };
        constexpr RE::FormID  kHousePurchaseQuest = 0x0A7B33;
        constexpr const char* kPurchaseFragments = "QF_HousePurchase_000A7B33";
        constexpr const char* kBedroomScript = "BYOHRelationshipAdoptionHousePurchase";

        struct HouseJob
        {
            int house{ 0 };
            int step{ 0 };
            int ticks{ 0 };
        };
        HouseJob g_testHouse;
        bool     g_goHome{ false };

        const TestHouse& TestHouseOf(int a_house)
        {
            const auto it = std::ranges::find(kTestHouses, a_house, &TestHouse::house);
            return it == kTestHouses.end() ? kTestHouses.front() : *it;
        }

        void TickTestHouse()
        {
            if (!g_inGame || RE::UI::GetSingleton()->GameIsPaused()) {
                return;
            }
            if (g_testHouse.house) {
                auto&       job = g_testHouse;
                const auto& h = TestHouseOf(job.house);
                auto*       quest = RE::TESForm::LookupByID<RE::TESQuest>(kHousePurchaseQuest);
                const bool  owned = Papyrus::IntProperty(Papyrus::Bound(quest, "HousePurchaseScript"), h.owned) > 0;
                const auto  adoptable = AdoptableScript();
                const int   waited = job.ticks++;
                if (job.step == 0 && !owned) {
                    if (waited == 0) {
                        const auto* price = RE::TESForm::LookupByID<RE::TESGlobal>(h.price);
                        auto*       gold = RE::TESForm::LookupByID<RE::TESBoundObject>(0x00000F);
                        const bool  known = Papyrus::ParamCount(Papyrus::Bound(quest, kPurchaseFragments), h.purchase) == 0;
                        if (known && price && gold) {
                            Player()->AddObjectToContainer(gold, nullptr, static_cast<std::int32_t>(price->value), nullptr);
                        }
                        const bool sent = known && Papyrus::CallMethod(quest, kPurchaseFragments, h.purchase, RE::MakeFunctionArguments());
                        SKSE::log::info("Testing: buying {}: {}", h.name, sent);
                    }
                    if (waited < 8) {
                        return;
                    }
                }
                if (job.step == 0 && owned) {
                    job.step = 1, job.ticks = 0;
                } else if (job.step == 1) {
                    const bool sent = Papyrus::ParamCount(Papyrus::Bound(quest, kBedroomScript), h.bedroom) == 0 &&
                                      Papyrus::CallMethod(quest, kBedroomScript, h.bedroom, RE::MakeFunctionArguments());
                    SKSE::log::info("Testing: child's bedroom in {}: {}", h.name, sent);
                    job.step = 2, job.ticks = 0;
                } else if (job.step == 2 && Papyrus::BoolProperty(adoptable, h.flag)) {
                    if (!Papyrus::BoolProperty(adoptable, "BYOHAdoption_HasChildBedroom_Any") && waited < 6) {
                        if (waited == 2) {
                            Papyrus::CallMethod(AdoptableQuest(), kAdoptableScript, "UpdateHouseStatus", RE::MakeFunctionArguments());
                        }
                        return;
                    }
                    if (!owned) {
                        job.step = 0, job.ticks = 0;
                        return;
                    }
                    SKSE::log::info("Testing: {} is ready, bedroom known to Hearthfire: {}", h.name,
                        Papyrus::BoolProperty(adoptable, "BYOHAdoption_HasChildBedroom_Any"));
                    Notify(fmt::format("{} is yours, with a child's bedroom.", h.name));
                    job = {};
                } else if (waited >= 8) {
                    SKSE::log::warn("Testing: {} failed at step {} (owned {})", h.name, job.step, owned);
                    Notify(fmt::format("{} could not be set up.", h.name));
                    job = {};
                }
                return;
            }
            if (std::exchange(g_goHome, false)) {
                const auto info = Adoption();
                const auto script = Papyrus::Bound(info.quest, kAdoptionScript);
                const int  current = info.used > 0 ? Papyrus::IntProperty(script, "currentHome") : 0;
                const int  house = current > 0 ? current : info.house;
                auto*      marker = HouseMarker(script, house);
                const auto it = std::ranges::find(kTestHouses, house, &TestHouse::house);
                auto*      cell = it != kTestHouses.end() ? RE::TESForm::LookupByID<RE::TESObjectCELL>(it->cell) :
                                                            const_cast<RE::TESObjectCELL*>(CellOf(marker));
                if (cell && cell->IsInteriorCell()) {
                    Player()->CenterOnCell(cell);
                } else if (marker) {
                    Player()->MoveTo(marker);
                } else {
                    Notify(house > 0 ? "This button does not know the way to your house." : "Get a house with a child's bedroom first.");
                }
            }
        }

        bool GameRuns()
        {
            auto*      player = Player();
            auto*      ui = RE::UI::GetSingleton();
            const bool runs = player && player->Is3DLoaded() && player->GetParentCell() && ui &&
                              !ui->IsMenuOpen(RE::MainMenu::MENU_NAME) && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
            g_loadTicks = runs && g_loading ? g_loadTicks + 1 : 0;
            return runs && (!g_loading || g_loadTicks >= 10);
        }

        void TickThread()
        {
            static std::atomic<bool> queued{ false };
            while (true) {
                std::this_thread::sleep_for(2s);
                auto* tasks = SKSE::GetTaskInterface();
                if (!tasks || queued.exchange(true)) {
                    continue;
                }
                tasks->AddTask([]() {
                    struct Done
                    {
                        ~Done() { queued = false; }
                    } done;
                    Menu::SaveLeft();
                    if (!g_inGame && GameRuns()) {
                        SKSE::log::info("In a game without a load or new game message (coc from the main menu)");
                        OnGameLoaded();
                    }
                    Tick();
                    TickTestHouse();
                });
            }
        }

        template <class T>
        void W(SKSE::SerializationInterface* a, const T& v) { a->WriteRecordData(&v, sizeof(T)); }
        void WB(SKSE::SerializationInterface* a, bool v) { W(a, static_cast<std::uint8_t>(v ? 1 : 0)); }
        void WS(SKSE::SerializationInterface* a, const std::string& s)
        {
            const auto n = static_cast<std::uint16_t>(std::min<std::size_t>(s.size(), 255));
            W(a, n);
            a->WriteRecordData(s.data(), n);
        }
        template <class T>
        bool R(SKSE::SerializationInterface* a, T& v)
        {
            if (a->ReadRecordData(&v, sizeof(T)) == sizeof(T)) {
                return true;
            }
            v = T{};
            return false;
        }
        void RB(SKSE::SerializationInterface* a, bool& v)
        {
            std::uint8_t b = 0;
            R(a, b);
            v = b != 0;
        }
        void RS(SKSE::SerializationInterface* a, std::string& s)
        {
            std::uint16_t n = 0;
            R(a, n);
            s.resize(std::min<std::uint16_t>(n, 255));
            if (!s.empty() && a->ReadRecordData(s.data(), static_cast<std::uint32_t>(s.size())) != s.size()) {
                s.clear();
            }
        }
        std::uint32_t Count(SKSE::SerializationInterface* a)
        {
            std::uint32_t n = 0;
            R(a, n);
            return std::min<std::uint32_t>(n, 1000);
        }
        RE::FormID Fix(SKSE::SerializationInterface* a, RE::FormID id)
        {
            RE::FormID out = 0;
            return id && a->ResolveFormID(id, out) ? out : 0;
        }

        RE::Actor* CrosshairActor()
        {
            if (auto* pick = RE::CrosshairPickData::GetSingleton()) {
                if (auto ref = pick->GetActiveTarget().get()) {
                    if (auto* a = ref->As<RE::Actor>()) {
                        return a;
                    }
                }
            }
            auto  ref = RE::Console::GetSelectedRef();
            auto* a = ref ? ref->As<RE::Actor>() : nullptr;
            return a && !a->IsPlayerRef() && Near(Player(), a) ? a : nullptr;
        }

        RE::Actor* SpouseHere()
        {
            if (g_testSpouse) {
                return g_testSpouse.get();
            }
            const auto here = SpousesNear(Player());
            const auto it = std::ranges::find_if(here, [](RE::Actor* a) { return IsFemale(a) != IsFemale(Player()); });
            return it != here.end() ? *it : !here.empty() ? here.front() : Spouse();
        }
    }

    void Install()
    {
        if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
            holder->AddEventSink<RE::TESSleepStopEvent>(EventSink::Get());
            holder->AddEventSink<RE::TESContainerChangedEvent>(EventSink::Get());
            holder->AddEventSink<RE::TESObjectLoadedEvent>(EventSink::Get());
            holder->AddEventSink<RE::TESTopicInfoEvent>(EventSink::Get());
            holder->AddEventSink<RE::TESEquipEvent>(EventSink::Get());
        }
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(EventSink::Get());
        }
        std::thread(TickThread).detach();
        SKSE::log::info("Events and tick installed");
    }

    void OnDataLoaded()
    {
        Morphs::OnDataLoaded();
        auto* dh = RE::TESDataHandler::GetSingleton();
        std::size_t linked = 0;
        for (const auto& a : Esp::kHomeAnswers) {
            auto* info = dh ? dh->LookupForm<RE::TESTopicInfo>(a.info, Esp::kPlugin) : nullptr;
            auto* recording = dh ? dh->LookupForm<RE::TESTopicInfo>(a.recording, "HearthFires.esm") : nullptr;
            if (info && recording) {
                info->dataInfo = recording;
                ++linked;
            }
        }
        SKSE::log::info("Answers to \"Come home with me\": {} of {} linked", linked, std::size(Esp::kHomeAnswers));
    }

    void OnGameLoaded()
    {
        g_loading = false;
        g_loadTicks = 0;
        g_inGame = true;
        if (std::exchange(g_faded, false)) {
            Fade(false, 0.0f, 1.0f);
        }
        g_forceMorphs = true;
        g_settleTicks = 0;
        ReapplySlots();
        for (auto& c : g_children) {
            if (auto* a = ChildActor(c)) {
                Rebuild(c, a);
                if (c.rebuild && !BodyOnItsWay(a)) {
                    c.rebuild = c.updateWeight = false;
                }
                g_hairPending[c.ref] = 2;
            }
        }
        for (auto& p : g_pregnancies) {
            if (p.debuffOn && On()) {
                SetDebuff(p, true);
            }
        }

        for (auto& c : g_children) {
            const bool open = c.state == ChildState::kNameThenAdopt || (c.state == ChildState::kGrowing && c.family);
            if (open && c.name.empty() && !IsQueued(PopupKind::kNaming, c.id)) {
                NamingPopup(c);
            }
        }
        for (auto& c : g_children) {
            SendAgain(c);
        }
        if (std::exchange(g_askOldLetters, false)) {
            OnLetterRead();
        }
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (auto* quest = dh ? dh->LookupForm<RE::TESQuest>(Esp::kDialogueQuest, Esp::kPlugin) : nullptr) {
            if (!quest->IsEnabled()) {
                quest->Start();
            }
            SKSE::log::info("Dialogue quest {}", quest->IsEnabled() ? "runs" : "does not run");
        }
        BuildStatus();
    }

    void OnPreLoad()
    {
        ++g_session;
        Morphs::Reset();
        g_loading = true;
        g_loadTicks = 0;
        g_inGame = false;
        SetTestSpouse(nullptr);
        Dialogs::OnPreLoad();
        EventSink::Get()->partner = 0;
        EventSink::Get()->child = 0;
    }

    void Save(SKSE::SerializationInterface* a)
    {
        if (!a->OpenRecord('DATA', kSerialVersion)) {
            return;
        }
        W(a, g_nextChildId);
        W(a, static_cast<std::uint32_t>(g_pregnancies.size()));
        for (const auto& p : g_pregnancies) {
            W(a, p.mother), W(a, p.father), W(a, p.childRace), W(a, p.conceived), W(a, p.due), WB(a, p.dueNotified),
                WB(a, p.debuffOn), W(a, p.belly), W(a, p.breast);
            W(a, p.motherBase), WS(a, p.motherName), WS(a, p.fatherName), WB(a, p.female), W(a, p.donor), W(a, p.hair),
                W(a, p.city), WB(a, p.spouse);
        }
        W(a, static_cast<std::uint32_t>(g_recoveries.size()));
        for (const auto& r : g_recoveries) {
            W(a, r.mother), W(a, r.start), W(a, r.belly), W(a, r.breast), W(a, r.motherBase);
        }
        W(a, static_cast<std::uint32_t>(g_children.size()));
        for (const auto& c : g_children) {
            W(a, c.id), W(a, c.mother), W(a, c.father), W(a, c.childRace), WB(a, c.female), WB(a, c.family), WS(a, c.name),
                W(a, c.born), W(a, c.grown), W(a, c.state), W(a, c.slot), W(a, c.ref), W(a, c.donor), W(a, c.hair),
                W(a, c.city), WB(a, c.adopted), WB(a, c.declined);
            W(a, c.motherBase), WS(a, c.motherName), WB(a, c.town);
        }
        W(a, g_faded ? 0.0f : g_nextTry);

        WS(a, g_forceMorphs ? g_savedMorphs[0] : GetSettings().bellyMorph), WS(a, g_forceMorphs ? g_savedMorphs[1] : GetSettings().breastMorph);
        W(a, kSerialEnd);
        SKSE::log::info("Saved {} pregnancies, {} recoveries, {} children", g_pregnancies.size(), g_recoveries.size(),
            g_children.size());
    }

    void Load(SKSE::SerializationInterface* a)
    {
        Revert(a);
        std::uint32_t type = 0, version = 0, length = 0;
        while (a->GetNextRecordInfo(type, version, length)) {
            if (type != 'DATA' || version < 1 || version > kSerialVersion) {
                SKSE::log::warn("Co-save record {:08X} v{} skipped", type, version);
                continue;
            }
            const bool parents = version >= 3;
            R(a, g_nextChildId);
            for (auto n = Count(a); n > 0; --n) {
                Pregnancy p;
                R(a, p.mother), R(a, p.father), R(a, p.childRace), R(a, p.conceived), R(a, p.due), RB(a, p.dueNotified),
                    RB(a, p.debuffOn), R(a, p.belly), R(a, p.breast);
                if (parents) {
                    R(a, p.motherBase), RS(a, p.motherName), RS(a, p.fatherName), RB(a, p.female), R(a, p.donor), R(a, p.hair),
                        R(a, p.city), RB(a, p.spouse);
                }
                p.mother = Fix(a, p.mother), p.father = Fix(a, p.father), p.childRace = Fix(a, p.childRace);
                p.motherBase = Fix(a, p.motherBase), p.donor = Fix(a, p.donor);
                if (p.city >= static_cast<int>(kCities.size())) {
                    p.city = -1;
                }

                const bool gone = !p.mother && parents && p.due > 0.0f && !p.motherName.empty();
                if (gone) {
                    SKSE::log::warn("{} is not in this game any more: the child comes on its day", p.motherName);
                }
                if (p.mother || gone) {
                    g_pregnancies.push_back(std::move(p));
                }
            }
            for (auto n = Count(a); n > 0; --n) {
                Recovery r;
                R(a, r.mother), R(a, r.start), R(a, r.belly), R(a, r.breast);
                if (parents) {
                    R(a, r.motherBase);
                }
                r.mother = Fix(a, r.mother), r.motherBase = Fix(a, r.motherBase);
                if (r.mother) {
                    g_recoveries.push_back(r);
                }
            }
            for (auto n = Count(a); n > 0; --n) {
                Child c;
                R(a, c.id), R(a, c.mother), R(a, c.father), R(a, c.childRace), RB(a, c.female), RB(a, c.family), RS(a, c.name),
                    R(a, c.born), R(a, c.grown), R(a, c.state), R(a, c.slot), R(a, c.ref), R(a, c.donor), R(a, c.hair),
                    R(a, c.city), RB(a, c.adopted), RB(a, c.declined);
                if (parents) {
                    R(a, c.motherBase), RS(a, c.motherName), RB(a, c.town);
                } else {
                    c.town = c.state == ChildState::kSpawned && !c.adopted;
                }
                c.mother = Fix(a, c.mother), c.father = Fix(a, c.father), c.childRace = Fix(a, c.childRace);
                c.ref = Fix(a, c.ref), c.donor = Fix(a, c.donor), c.motherBase = Fix(a, c.motherBase);
                if (!c.id || c.state > ChildState::kNameThenAdopt || FindChild(c.id)) {
                    SKSE::log::warn("Co-save: a damaged child entry is skipped");
                    continue;
                }
                c.repair = version < 2 && c.adopted;
                c.coming = c.state == ChildState::kAdoptPending;
                if (c.state == ChildState::kAdoptPending && !c.ref) {
                    c.state = ChildState::kGrowing;
                    c.grown = Now();
                }
                if (version < 2 && c.state == ChildState::kLetterArrived) {
                    c.grown = Now();
                    g_askOldLetters = true;
                }
                if (version < 3 && c.state == ChildState::kLetterSent) {
                    c.grown = Now();
                }
                if (c.city < 0 || c.city >= static_cast<int>(kCities.size())) {
                    c.city = 0;
                }
                g_nextChildId = std::max(g_nextChildId, c.id + 1);
                g_children.push_back(std::move(c));
            }
            if (parents) {
                R(a, g_nextTry);
                for (auto& name : g_savedMorphs) {
                    RS(a, name);
                }
                if (std::uint32_t end = 0; !R(a, end) || end != kSerialEnd) {
                    SKSE::log::warn("Co-save: the record is damaged, some of it may be missing");
                }
            }
        }
        SKSE::log::info("Loaded {} pregnancies, {} recoveries, {} children", g_pregnancies.size(), g_recoveries.size(),
            g_children.size());
        for (const auto& c : g_children) {
            SKSE::log::info("Child {}: '{}' ({:08X})", c.id, c.name, c.ref);
        }
        ReapplySlots();
    }

    void Revert(SKSE::SerializationInterface*)
    {
        ++g_session;
        Morphs::Reset();
        SetTestSpouse(nullptr);
        g_savedMorphs = { "PregnancyBelly", "Breasts" };
        g_settleTicks = 0;
        g_looked.clear();
        g_undone.clear();
        g_forget.clear();
        g_forgetWait = g_forgetList = 0;
        ++g_forgetTurn;
        g_pregnancies.clear();
        g_recoveries.clear();
        g_children.clear();
        g_nextChildId = 1;
        g_protectedThreads.clear();
        g_hairPending.clear();
        g_painted.clear();
        g_popups.clear();
        g_asking = false;
        g_letterOpen = false;
        g_nextTry = 0.0f;
        g_testHouse = {};
        g_goHome = false;
        g_askOldLetters = false;
        g_removed = false;
        EventSink::Get()->partner = 0;
        EventSink::Get()->child = 0;
        Dialogs::Reset();
    }

    void OnOStimStart(std::int32_t a_thread, std::vector<RE::FormID> a_actors)
    {
        g_protectedThreads.erase(a_thread);
        auto& s = GetSettings();
        if (!On() || !s.ostim || !s.protectionPrompt) {
            return;
        }
        bool male = false, female = false, player = false;
        for (auto id : a_actors) {
            auto* a = ActorOf(id);
            if (!a) {
                continue;
            }
            (IsFemale(a) ? female : male) = true;
            player |= a->IsPlayerRef();
        }
        if (!player || !male || !female) {
            return;
        }
        Popup p;
        p.kind = PopupKind::kProtection;
        p.id = static_cast<std::uint32_t>(a_thread);
        PushPopup(std::move(p));
    }

    void OnOStimClimax(std::int32_t a_thread, RE::FormID a_climaxer, std::vector<RE::FormID> a_actors, bool a_vaginal)
    {
        auto& s = GetSettings();
        if (!On() || !s.ostim) {
            return;
        }
        auto* father = ActorOf(a_climaxer);
        if (!father || IsFemale(father)) {
            return;
        }
        if (g_protectedThreads.contains(a_thread)) {
            SKSE::log::info("OStim thread {}: protection worn, no conception roll", a_thread);
            return;
        }
        if (static_cast<SceneFilter>(s.sceneFilter.load()) == SceneFilter::kVaginalOnly && !a_vaginal) {
            SKSE::log::info("OStim thread {}: scene has no vaginal action, no conception roll", a_thread);
            return;
        }
        bool playerIn = false;
        for (auto id : a_actors) {
            playerIn |= id == 0x14;
        }
        if (!playerIn) {
            return;
        }
        for (auto id : a_actors) {
            auto* mother = ActorOf(id);
            if (!mother || mother == father || !IsFemale(mother)) {
                continue;
            }
            if (!mother->IsPlayerRef() && !father->IsPlayerRef()) {
                continue;
            }
            auto* partner = mother->IsPlayerRef() ? father : mother;
            Roll(mother, father, "OStim", (partner == g_testSpouse.get() || IsSpouse(partner)) ? s.spouseChance.load() : s.nonSpouseChance.load());
        }
    }

    void OnOStimStop(std::int32_t a_thread)
    {
        g_protectedThreads.erase(a_thread);
        std::erase_if(g_popups, [&](const Popup& p) {
            return p.kind == PopupKind::kProtection && p.id == static_cast<std::uint32_t>(a_thread);
        });
    }

    Status GetStatus()
    {
        std::lock_guard lock(g_uiMutex);
        return g_status;
    }

    void Tell(const std::string& a_text) { Notify(a_text); }

    void TryForBaby(int a_target)
    {
        if (!Ready()) {
            return;
        }
        auto* partner = a_target == 0 ? SpouseHere() : CrosshairActor();
        if (!partner) {
            Notify(a_target == 0 ? "You have no spouse." : "Look at someone first.");
            return;
        }
        if (a_target == 0 && !Near(Player(), partner)) {
            Notify(fmt::format("{} is not here.", NameOf(partner->GetFormID())));
            return;
        }
        g_nextTry = 0.0f;
        TryWith(partner, "F1 menu");
    }

    void DebugTestSpouse(bool a_clear)
    {
        if (a_clear) {
            SetTestSpouse(nullptr);
            BuildStatus();
            Notify("Test spouse cleared.");
            return;
        }
        if (!Ready() || !Player()) {
            return;
        }
        auto* target = CrosshairActor();
        if (!target || target->IsPlayerRef() || !Near(Player(), target) || target->IsDeleted() ||
            target->IsDead() || target->IsChild() || !target->GetActorBase() ||
            !Appearance::IsPerson(target->GetActorBase()->race) || !Appearance::IsPerson(target->GetRace()) ||
            Player()->IsChild()) {
            Notify("Select a living adult NPC nearby.");
            return;
        }
        SetTestSpouse(target);
        BuildStatus();
        Notify(fmt::format("Test spouse: {}.", NameOf(target->GetFormID())));
    }

    void DebugImpregnate(int a_partner)
    {
        if (!Ready()) {
            return;
        }
        auto* player = Player();
        RE::Actor* other = a_partner == 0 ? CrosshairActor() : SpouseHere();
        if (!player || !other || other == player) {
            Notify(a_partner == 0 ? "Look at someone first." : "You have no spouse.");
            return;
        }
        RE::Actor* mother = IsFemale(player) ? static_cast<RE::Actor*>(player) : other;
        RE::Actor* father = mother == player ? other : static_cast<RE::Actor*>(player);
        Conceive(mother, father, "Testing", true);
        BuildStatus();
    }

    void RefitClothes()
    {
        const auto run = ++g_refits;
        const auto again = [](RE::FormID a_id) {
            for (auto& p : g_pregnancies) {
                if (!a_id || p.mother == a_id) {
                    p.belly = -1.0f;
                }
            }
            for (auto& r : g_recoveries) {
                if ((r.belly > 0.0f || r.breast > 0.0f) && (!a_id || r.mother == a_id)) {
                    r.lastBelly = -1.0f;
                }
            }
            Tick();
        };
        if (GetSettings().fitClothes) {
            Soon([again]() { again(0); });
            return;
        }
        g_settleTicks = std::max(g_settleTicks, 3);

        const auto redo = [&](RE::FormID a_id, RE::FormID a_base) {
            auto* mother = MotherOf(a_id, a_base);
            if (!mother || !mother->Is3DLoaded()) {
                return;
            }
            ApplyMorphs(mother, 0.0f, 0.0f, [=]() {
                Later(300ms, [=]() {
                    if (run != g_refits) {
                        return;
                    }
                    Worn::Strip(MotherOf(a_id, a_base));
                    again(a_id);
                });
            });
        };
        for (const auto& p : g_pregnancies) {
            redo(p.mother, p.motherBase);
        }
        for (const auto& r : g_recoveries) {
            if (r.belly > 0.0f || r.breast > 0.0f) {
                redo(r.mother, r.motherBase);
            }
        }
    }

    namespace
    {
        int PregnancyIndex(std::uint32_t a_key)
        {
            for (int i = 0; i < static_cast<int>(g_pregnancies.size()); ++i) {
                if (g_pregnancies[i].key == a_key) {
                    return i;
                }
            }
            return -1;
        }
    }

    void DebugAdvancePregnancy(std::uint32_t a_key, float a_days)
    {
        for (auto& p : g_pregnancies) {
            if (p.key != a_key) {
                continue;
            }
            const float shift = a_days < 0 ? (p.due - Now()) : a_days;
            p.conceived -= shift;
            p.due = a_days < 0 ? Now() : p.due - shift;
            SKSE::log::info("Testing: {} moved on by {:.1f} days, {:.1f} left", NameOf(p.mother), shift, p.due - Now());
        }
        Tick();
        BuildStatus();
    }

    void DebugBirthNow(std::uint32_t a_key)
    {
        if (const int i = PregnancyIndex(a_key); i >= 0) {
            Birth(static_cast<std::size_t>(i));
            BuildStatus();
        }
    }

    namespace
    {
        void SayGrown(const Child& c) { Notify(fmt::format("{} has already grown up.", c.name.empty() ? "This child" : c.name)); }
    }

    void DebugAdvanceChild(std::uint32_t a_child, float a_days)
    {
        auto* c = FindChild(a_child);
        if (!c) {
            return;
        }
        const bool letter = c->state == ChildState::kLetterSent || c->state == ChildState::kLetterArrived;
        if (c->state != ChildState::kGrowing && (!letter || a_days < 0)) {
            SayGrown(*c);
            return;
        }
        c->grown = a_days < 0 ? Now() : c->grown - a_days;
        Tick();
    }

    void DebugSendLetter(std::uint32_t a_child)
    {
        auto* c = FindChild(a_child);
        if (!c) {
            return;
        }
        if (c->state == ChildState::kLetterArrived) {
            if (!IsQueued(PopupKind::kLetter, c->id)) {
                LetterPopup(*c);
            }
        } else if (c->mother == kPlayer) {
            Notify("Only the children of other mothers get a letter.");
        } else if (c->state == ChildState::kGrowing || c->state == ChildState::kLetterSent) {
            if (c->state == ChildState::kLetterSent) {
                TakeFromCourier();
            }
            c->family = false;
            c->declined = false;
            SendLetter(*c);
        } else {
            SayGrown(*c);
        }
        BuildStatus();
    }

    void DebugNamingPopup()
    {
        Popup p;
        p.kind = PopupKind::kNaming;
        p.id = 0;
        p.body = "It's a girl. What will you call her?";
        p.raceKey = "nord";
        p.female = true;
        PushPopup(std::move(p));
    }

    void DebugRerollCrosshairChild()
    {
        auto*      a = CrosshairActor();
        const auto it = a ? std::ranges::find(g_children, a->GetFormID(), &Child::ref) : g_children.end();
        if (it == g_children.end() || !ChildActor(*it)) {
            Notify("Look at a child from this mod first.");
            return;
        }
        const auto look = Appearance::Roll(RE::TESForm::LookupByID<RE::TESRace>(it->childRace), it->female,
            ParentOf(it->mother, it->motherBase), ParentOf(it->father), g_rng, it->donor);
        if (!look.donor || look.donor == it->donor) {
            Notify(fmt::format("There is no other face for {}.", it->name));
            return;
        }
        it->donor = look.donor;
        it->hair = look.hairRGB;
        DressSlot(*it);
        Rebuild(*it, a);
        Notify(fmt::format("New look for {}.", it->name));
    }

    void DebugHouse(int a_house)
    {
        if (g_testHouse.house && g_testHouse.house != a_house) {
            Notify(fmt::format("One house at a time: {} comes first.", TestHouseOf(g_testHouse.house).name));
            return;
        }
        if (!g_testHouse.house) {
            g_testHouse = { a_house, Papyrus::BoolProperty(AdoptableScript(), TestHouseOf(a_house).flag) ? 2 : 0, 0 };
        }
        Notify(fmt::format("Close this menu to get {}.", TestHouseOf(a_house).name));
    }

    void DebugGoHome()
    {
        g_goHome = true;
        Notify("Close this menu to go there.");
    }

    void DebugClearPregnancy(std::uint32_t a_key)
    {
        if (const int i = PregnancyIndex(a_key); i >= 0) {
            auto& p = g_pregnancies[i];
            auto* mother = MotherOf(p.mother, p.motherBase);
            Hide(p, mother);
            if (!mother) {
                LeaveOn(p);
            }
            g_pregnancies.erase(g_pregnancies.begin() + i);
            BuildStatus();
        }
    }

    void DebugClearChild(std::uint32_t a_child)
    {
        const auto it = std::ranges::find(g_children, a_child, &Child::id);
        if (it == g_children.end()) {
            return;
        }
        auto* actor = ChildActor(*it);
        if (it->adopted || it->state == ChildState::kAdoptPending || InFamily(Adoption().quest, actor)) {
            Notify(fmt::format("{} is part of your family and stays.", it->name));
            return;
        }
        if (actor) {
            actor->Disable();
            actor->SetDelete(true);
        }
        if (it->state == ChildState::kLetterSent) {
            TakeFromCourier();
        }
        std::erase_if(g_popups, [&](const Popup& p) { return p.kind != PopupKind::kProtection && p.id == a_child; });
        g_children.erase(it);
        TidyLetters();
        BuildStatus();
    }

    namespace
    {
        std::string List(const std::vector<std::string>& a_names)
        {
            std::string out;
            for (std::size_t i = 0; i < a_names.size(); ++i) {
                out += (i == 0 ? "" : i + 1 == a_names.size() ? " and " : ", ") + a_names[i];
            }
            return out;
        }

        bool MovingIn()
        {
            const auto it = std::ranges::find_if(g_children, [](const Child& c) {
                return c.state == ChildState::kAdoptPending && c.adoptStep > 0 && c.adoptStep < kWalking && c.adoptTicks < 30;
            });
            if (it == g_children.end()) {
                return false;
            }
            Notify(fmt::format("{} is just moving in. Try again in a moment.", it->name));
            return true;
        }

        void TakeOut()
        {
            if (MovingIn()) {
                return;
            }
            std::unordered_set<RE::FormID> had{ kPlayer };
            const auto                     add = [&](RE::FormID a_mother, RE::FormID a_base) {
                if (const auto* mother = MotherOf(a_mother, a_base)) {
                    had.insert(mother->GetFormID());
                }
            };
            std::ranges::for_each(g_pregnancies, [&](const Pregnancy& p) { add(p.mother, p.motherBase); });
            std::ranges::for_each(g_recoveries, [&](const Recovery& r) { add(r.mother, r.motherBase); });
            std::ranges::for_each(g_children, [&](const Child& c) { add(c.mother, c.motherBase); });
            std::erase_if(g_recoveries, [](const Recovery& r) { return r.lastBelly == 0.0f && r.lastBreast == 0.0f; });
            for (auto& p : g_pregnancies) {
                auto* mother = MotherOf(p.mother, p.motherBase);
                Hide(p, mother);
                if (!mother) {
                    LeaveOn(p);
                }
            }
            g_pregnancies.clear();
            for (auto& r : g_recoveries) {
                r.lastBelly = r.lastBreast = -1.0f;
            }
            if (auto* spell = LaborSpell(); spell && Player()) {
                Player()->RemoveSpell(spell);
                RefreshSpeed(Player());
            }
            std::erase_if(g_children, [](Child& c) {
                if (c.adopted) {
                    return false;
                }
                if (auto* actor = ChildActor(c)) {
                    actor->Disable();
                    actor->SetDelete(true);
                }
                if (c.state == ChildState::kLetterSent) {
                    TakeFromCourier();
                }
                return true;
            });
            TidyLetters();
            g_popups.clear();
            g_testHouse = {};
            g_goHome = false;
            SetTestSpouse(nullptr);
            g_removed = true;
            SetGlobal(Esp::kCanAskGlobal, 0.0f);

            Tick();
            g_forget.merge(had);

            g_forgetList = 15;
            Morphs::Everyone([](const std::vector<RE::FormID>& a_people) {
                g_forgetList = 0;
                g_forget.insert(a_people.begin(), a_people.end());
            });
        }
    }

    void PrepareForUninstall()
    {
        if (g_removed) {
            Notify(Forgetting() ? "Not ready yet. A message tells you when to save." : kReady);
            return;
        }
        if (MovingIn()) {
            return;
        }
        const auto               info = Adoption();
        std::vector<std::string> names;
        for (auto& c : g_children) {
            if (InFamily(info.quest, ChildActor(c))) {
                c.adopted = true;
                names.push_back(c.name);
            }
        }
        const bool others = names.size() < g_children.size();
        if (!others && names.empty() && g_pregnancies.empty()) {
            TakeOut();
            return;
        }
        std::string text = others && !g_pregnancies.empty() ? "Every pregnancy ends, and the children who do not live with you are gone at once." :
                           others                           ? "The children who do not live with you are gone at once." :
                           !g_pregnancies.empty()           ? "Every pregnancy ends." :
                                                              "";
        if (!names.empty()) {
            text += fmt::format("{}{} {} with you and will be gone without this mod.", text.empty() ? "" : "\n\n", List(names),
                names.size() == 1 ? "lives" : "live");
            if (info.used >= info.capacity) {
                text += " Hearthfire will not let you adopt anyone else.";
            }
        }
        Dialogs::Message(text, { "Go on", "Cancel" }, [](int b) {
            if (b == 0 && !g_removed) {
                TakeOut();
            }
        });
    }

    void RenameChild(std::uint32_t a_child, const std::string& a_name)
    {
        auto*             c = FindChild(a_child);
        const std::string name = Trimmed(a_name);
        if (!c || name.empty()) {
            return;
        }
        std::erase_if(g_popups, [&](const Popup& p) { return p.kind == PopupKind::kNaming && p.id == a_child; });
        c->name = name;
        Named(*c);
        BuildStatus();
    }

    void ApplyDebuffSettings()
    {
        for (auto& p : g_pregnancies) {
            if (p.debuffOn) {
                SetDebuff(p, GetSettings().overdueDebuff);
            }
        }
    }
}
