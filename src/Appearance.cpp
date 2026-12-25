// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Appearance.h"
#include "EspForms.h"
#include "Skeleton.h"
#include "Worn.h"

namespace SBM::Appearance
{
    namespace
    {
        struct Donor
        {
            RE::TESNPC* npc;
            std::string eyeTex;
        };

        std::unordered_map<const RE::TESRace*, std::vector<Donor>> g_donorsF;
        std::unordered_map<const RE::TESRace*, std::vector<Donor>> g_donorsM;
        std::unordered_map<std::string, const RE::TESRace*>       g_childRaceByKey;
        std::vector<RE::TESNPC*>                                   g_slots;

        constexpr std::array<std::string_view, 10> kKnownKeys{ "highelf", "woodelf", "darkelf", "nord", "imperial",
            "breton", "redguard", "orc", "khajiit", "argonian" };

        std::string Lower(std::string s)
        {
            std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }

        std::string EyeTexture(RE::TESNPC* a_npc)
        {
            if (!a_npc) {
                return {};
            }
            auto* eyes = a_npc->GetHeadPartByType(RE::BGSHeadPart::HeadPartType::kEyes);
            if (!eyes || !eyes->textureSet) {
                return {};
            }
            const char* path = eyes->textureSet->textures[0].textureName.c_str();
            return path ? Lower(path) : std::string{};
        }

        bool g_rs{ false };

        std::string SkeletonWithTail(const std::string& a_model)
        {
            const auto file = Worn::ReadResource("meshes\\" + a_model);
            const auto bones = Skeleton::Tail();
            if (Skeleton::HasNode(file, bones.back().name)) {
                return a_model;
            }
            const auto made = Skeleton::WithChain(file, "NPC Pelvis [Pelv]", bones);
            if (made.empty()) {
                return {};
            }
            const auto model = "SimpleBabyMaking\\skeleton\\" + std::filesystem::path(a_model).filename().string();
            const std::filesystem::path disk = "Data\\meshes\\" + model;
            if (const auto before = Worn::ReadResource("meshes\\" + model); before != made) {
                std::error_code ec;
                std::filesystem::create_directories(disk.parent_path(), ec);
                std::ofstream out(disk, std::ios::binary | std::ios::trunc);
                out.write(made.data(), static_cast<std::streamsize>(made.size()));
                out.close();
                if (!out) {
                    SKSE::log::warn("{} cannot be written", disk.string());
                    return {};
                }
                if (before.empty()) {
                    SKSE::log::info("{} is new: the tails move from the next start of the game", disk.string());
                    return {};
                }
            }
            RE::NiPointer<RE::NiNode> root;
            if (Worn::ReadResource("meshes\\" + model) != made ||
                RE::BSModelDB::Demand(model.c_str(), root, {}) != RE::BSResource::ErrorCode::kNone || !root ||
                !root->GetObjectByName(bones.back().name)) {
                SKSE::log::error("The game cannot use {}", disk.string());
                return {};
            }
            return model;
        }

        void SetUpOwnRaces()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* nord = RE::TESForm::LookupByID<RE::TESRace>(0x02C65B);
            g_rs = nord && nord->skeletonModels[0].GetModel() &&
                   Lower(nord->skeletonModels[0].GetModel()).find("ranaline\\") != std::string::npos;
            std::array<std::string, 2> tailSkeletons;
            for (std::size_t i = 0; g_rs && i < tailSkeletons.size(); ++i) {
                const std::string model = nord->skeletonModels[i].GetModel() ? nord->skeletonModels[i].GetModel() : "";
                tailSkeletons[i] = SkeletonWithTail(model);
                SKSE::log::info("Tail bones in {}: {}", model, tailSkeletons[i].empty() ? "not added, the tail stays still" : "ready");
            }
            for (const auto& entry : Esp::kOwnRaces) {
                auto* race = dh->LookupForm<RE::TESRace>(entry.race, Esp::kPlugin);
                auto* skin = dh->LookupForm<RE::TESObjectARMO>(entry.skinRS, Esp::kPlugin);
                if (!race || !skin) {
                    SKSE::log::error("Child race {:03X} is missing in {}", entry.race, Esp::kPlugin);
                    continue;
                }
                if (g_rs) {
                    for (std::size_t i = 0; i < tailSkeletons.size(); ++i) {
                        race->data.height[i] = nord->data.height[i];
                        if (!entry.hasTail || tailSkeletons[i].empty()) {
                            race->skeletonModels[i].SetModel(nord->skeletonModels[i].GetModel());
                            continue;
                        }
                        race->skeletonModels[i].SetModel(tailSkeletons[i].c_str());
                        for (auto* addon : skin->armorAddons) {
                            std::string path = addon && addon->bipedModels[i].GetModel() ? addon->bipedModels[i].GetModel() : "";
                            if (const auto at = path.find("ChildTailRS"); at != std::string::npos) {
                                path.replace(at, 11, "ChildTail");
                                addon->bipedModels[i].SetModel(path.c_str());
                            }
                        }
                    }
                    race->skin = skin;
                }

                g_childRaceByKey.insert_or_assign(entry.key, race);
            }
            SKSE::log::info("Built-in child races fit {}", g_rs ? "RS Children" : "the vanilla children");
        }

        std::uint32_t InactiveTwinLocal(const RE::TESNPC* a_npc)
        {
            const auto* file = a_npc ? a_npc->GetFile(0) : nullptr;
            if (!file || _stricmp(file->fileName, Esp::kPlugin) != 0) {
                return 0;
            }
            const auto id = a_npc->GetLocalFormID();
            for (const auto& pair : Esp::kDonorPairs) {
                if (g_rs && id == pair.van) {
                    return pair.rs;
                }
                if (!g_rs && id == pair.rs) {
                    return pair.van;
                }
            }
            return 0;
        }

        bool WrongSet(const RE::TESNPC* a_npc) { return InactiveTwinLocal(a_npc) != 0; }

        RE::Color SkinOf(const RE::TESNPC* npc)
        {
            return npc ? npc->bodyTintColor : RE::Color{ 200, 170, 150, 255 };
        }

        std::uint32_t HairOf(const RE::TESNPC* npc)
        {
            const RE::BGSColorForm* form = npc && npc->headRelatedData ? npc->headRelatedData->hairColor : nullptr;
            if (!form && npc && npc->race) {
                const auto* face = npc->race->faceRelatedData[npc->GetSex() == RE::SEX::kFemale];
                form = face ? face->defaultHairColor : nullptr;
            }
            if (form) {
                const auto& c = form->color;
                return (std::uint32_t(c.red) << 16) | (std::uint32_t(c.green) << 8) | c.blue;
            }
            return 0x3C2A1E;
        }

        std::uint32_t Mix(std::uint32_t a, std::uint32_t b)
        {
            auto ch = [](std::uint32_t v, int s) { return (v >> s) & 0xFF; };
            std::uint32_t out = 0;
            for (int s : { 16, 8, 0 }) {
                out |= ((ch(a, s) + ch(b, s)) / 2) << s;
            }
            return out;
        }
    }

    std::string RaceKey(const RE::TESRace* a_race)
    {
        if (!a_race) {
            return {};
        }
        const char* edid = a_race->GetFormEditorID();
        std::string e = Lower(edid ? edid : "");
        for (auto k : kKnownKeys) {
            if (e.find(k) != std::string::npos) {
                return std::string(k);
            }
        }
        if (e.find("elder") != std::string::npos) {
            return "imperial";
        }
        if (e.find("dremora") != std::string::npos || e.empty()) {
            return {};
        }
        for (auto cut : { "vampire"sv, "child"sv, "race"sv }) {
            for (auto p = e.find(cut); p != std::string::npos; p = e.find(cut)) {
                e.erase(p, cut.size());
            }
        }
        return e;
    }

    bool IsBeast(const RE::TESRace* a_race)
    {
        const auto key = RaceKey(a_race);
        return key == "khajiit" || key == "argonian";
    }

    bool IsPerson(const RE::TESRace* a_race)
    {
        static const auto* person = RE::TESForm::LookupByID<RE::BGSKeyword>(0x013794);
        return a_race && (!person || a_race->HasKeyword(person));
    }

    void OnDataLoaded()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (!dh) {
            return;
        }
        SetUpOwnRaces();
        g_slots.clear();
        for (std::uint32_t i = 0; i < Esp::kChildSlotCount; ++i) {
            g_slots.push_back(dh->LookupForm<RE::TESNPC>(Esp::kChildSlot01 + i, Esp::kPlugin));
        }
        const bool slotsOk = std::ranges::all_of(g_slots, [](auto* n) { return n != nullptr; });
        SKSE::log::info("Child slots: {} of {} found in {}", std::ranges::count_if(g_slots, [](auto* n) { return n; }),
            Esp::kChildSlotCount, Esp::kPlugin);
        if (!slotsOk) {
            SKSE::log::error("SimpleBabyMaking.esp is missing or incomplete: children cannot be placed in the world");
        }

        std::size_t total = 0;
        for (auto* npc : dh->GetFormArray<RE::TESNPC>()) {
            if (!npc || !npc->race || !npc->race->IsChildRace() || npc->baseTemplateForm) {
                continue;
            }
            if (npc->GetFormID() == 0x7 || npc->actorData.actorBaseFlags.any(RE::ACTOR_BASE_DATA::Flag::kIsChargenFacePreset)) {
                continue;
            }
            if (SlotIndexOf(npc) >= 0 || WrongSet(npc)) {
                continue;
            }
            const char* raceEdid = npc->race->GetFormEditorID();
            if (raceEdid && Lower(raceEdid).find("vampire") != std::string::npos) {
                continue;
            }
            const std::string key = RaceKey(npc->race);
            if (key.empty()) {
                continue;
            }
            auto& list = npc->GetSex() == RE::SEX::kFemale ? g_donorsF[npc->race] : g_donorsM[npc->race];
            list.push_back(Donor{ npc, EyeTexture(npc) });
            g_childRaceByKey.try_emplace(key, npc->race);
            ++total;
        }
        for (auto& [key, race] : g_childRaceByKey) {
            const auto f = g_donorsF.contains(race) ? g_donorsF[race].size() : 0;
            const auto m = g_donorsM.contains(race) ? g_donorsM[race].size() : 0;
            SKSE::log::info("Child race '{}' ({}): {} girls, {} boys to take faces from", key,
                race->GetFormEditorID() ? race->GetFormEditorID() : "?", f, m);
        }
        SKSE::log::info("{} child NPCs indexed as face donors", total);
    }

    RE::TESRace* ChildRaceFor(const RE::TESRace* a_adult)
    {
        if (!a_adult) {
            return nullptr;
        }
        if (a_adult->IsChildRace()) {
            return const_cast<RE::TESRace*>(a_adult);
        }
        const auto it = g_childRaceByKey.find(RaceKey(a_adult));
        return it != g_childRaceByKey.end() ? const_cast<RE::TESRace*>(it->second) : nullptr;
    }

    bool HasDonors(const RE::TESRace* a_childRace, bool a_female)
    {
        auto& map = a_female ? g_donorsF : g_donorsM;
        const auto it = map.find(a_childRace);
        return it != map.end() && !it->second.empty();
    }

    RE::FormID UsableDonor(RE::FormID a_donor)
    {
        const auto* npc = a_donor ? RE::TESForm::LookupByID<RE::TESNPC>(a_donor) : nullptr;
        if (!npc || !npc->race) {
            return 0;
        }
        const auto twinLocal = InactiveTwinLocal(npc);
        if (!twinLocal) {
            return a_donor;
        }
        const auto* twin = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESNPC>(twinLocal, Esp::kPlugin);
        return (twin && twin->race == npc->race && twin->GetSex() == npc->GetSex()) ? twin->GetFormID() : 0;
    }

    Look Roll(const RE::TESRace* a_childRace, bool a_female, Parent a_mother, Parent a_father, std::mt19937& a_rng, RE::FormID a_not)
    {
        Look look;
        auto& map = a_female ? g_donorsF : g_donorsM;
        const auto it = map.find(a_childRace);
        if (it == map.end() || it->second.empty()) {
            return look;
        }

        if (!a_mother.npc || !a_father.npc) {
            (a_mother.npc ? a_father : a_mother) = a_mother.npc ? a_mother : a_father;
        }

        if (IsBeast(a_childRace)) {
            const bool mb = IsBeast(a_mother.race), fb = IsBeast(a_father.race);
            if (mb != fb) {
                (mb ? a_father : a_mother) = mb ? a_mother : a_father;
            }
        }
        const RE::Color ms = SkinOf(a_mother.npc);
        const RE::Color fs = SkinOf(a_father.npc);
        const int tr = (ms.red + fs.red) / 2, tg = (ms.green + fs.green) / 2, tb = (ms.blue + fs.blue) / 2;
        std::uniform_int_distribution<int> coin(0, 1);
        const std::string eyes = EyeTexture(coin(a_rng) ? a_mother.npc : a_father.npc);

        std::vector<std::pair<int, const Donor*>> scored;
        for (const auto& d : it->second) {
            if (a_not && it->second.size() > 1 && d.npc->GetFormID() == a_not) {
                continue;
            }
            const auto& c = d.npc->bodyTintColor;
            int score = std::abs(c.red - tr) + std::abs(c.green - tg) + std::abs(c.blue - tb);
            if (!eyes.empty() && d.eyeTex != eyes) {
                score += 60;
            }
            scored.emplace_back(score, &d);
        }
        std::ranges::sort(scored, {}, &std::pair<int, const Donor*>::first);
        std::uniform_int_distribution<std::size_t> pick(0, std::min<std::size_t>(scored.size(), 3) - 1);
        look.donor = scored[pick(a_rng)].second->npc->GetFormID();

        const std::uint32_t mh = HairOf(a_mother.npc), fh = HairOf(a_father.npc);
        std::uniform_int_distribution<int> hairRule(0, 3);
        switch (hairRule(a_rng)) {
        case 0:
            look.hairRGB = mh;
            break;
        case 1:
            look.hairRGB = fh;
            break;
        default:
            look.hairRGB = Mix(mh, fh);
            break;
        }
        return look;
    }

    std::uint32_t SlotCount() { return static_cast<std::uint32_t>(g_slots.size()); }

    RE::TESNPC* Slot(std::uint32_t a_index) { return a_index < g_slots.size() ? g_slots[a_index] : nullptr; }

    int SlotIndexOf(const RE::TESNPC* a_npc)
    {
        for (std::size_t i = 0; i < g_slots.size(); ++i) {
            if (g_slots[i] && g_slots[i] == a_npc) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    static void GiveHeadParts(RE::TESNPC* a_child, RE::TESNPC* a_donor)
    {
        constexpr auto                  kHair = RE::BGSHeadPart::HeadPartType::kHair;
        auto*                           face = a_donor->GetRootFaceNPC();
        std::vector<RE::BGSHeadPart*>   parts;
        for (std::int8_t i = 0; face->headParts && i < face->numHeadParts; ++i) {
            if (face->headParts[i]) {
                parts.push_back(face->headParts[i]);
            }
        }

        const auto* data = face->race ? face->race->faceRelatedData[face->GetSex()] : nullptr;
        if (data && data->headParts && !face->GetHeadPartByType(kHair)) {
            for (auto* part : *data->headParts) {
                if (part && part->type == kHair) {
                    parts.push_back(part);
                }
            }
        }
        const std::size_t old = a_child->headParts && a_child->numHeadParts > 0 ? static_cast<std::size_t>(a_child->numHeadParts) : 0;
        if (std::equal(parts.begin(), parts.end(), a_child->headParts, a_child->headParts + old)) {
            return;
        }

        auto** list = RE::calloc<RE::BGSHeadPart*>(std::max(parts.size(), old));
        if (list) {
            std::ranges::copy(parts, list);
            a_child->headParts = list;
            a_child->numHeadParts = static_cast<std::int8_t>(parts.size());
        }
    }

    bool ApplyToSlot(std::uint32_t a_slot, const Look& a_look, bool a_female, const std::string& a_name)
    {
        auto* slot = Slot(a_slot);
        auto* donor = RE::TESForm::LookupByID<RE::TESNPC>(a_look.donor);
        if (!slot || !donor || !donor->race) {
            SKSE::log::warn("Slot {}: cannot apply (slot {}, donor {:08X})", a_slot + 1, slot ? "ok" : "missing", a_look.donor);
            return false;
        }
        slot->race = donor->race;
        if (a_female) {
            slot->actorData.actorBaseFlags.set(RE::ACTOR_BASE_DATA::Flag::kFemale);
        } else {
            slot->actorData.actorBaseFlags.reset(RE::ACTOR_BASE_DATA::Flag::kFemale);
        }
        slot->faceNPC = donor;
        slot->baseTemplateForm = donor;
        GiveHeadParts(slot, donor);
        slot->height = donor->height;
        slot->weight = donor->weight;
        slot->bodyTintColor = donor->bodyTintColor;

        if (auto* voice = RE::TESForm::LookupByID<RE::BGSVoiceType>(a_female ? 0x013AE9 : 0x013AE8)) {
            slot->voiceType = voice;
        }
        slot->skin = donor->skin;
        slot->fullName = a_name.empty() ? "Child" : a_name.c_str();
        SKSE::log::info("Slot {} -> '{}' ({}, face of {} {:08X})", a_slot + 1, a_name, a_female ? "girl" : "boy",
            donor->GetName(), donor->GetFormID());
        return true;
    }

    void ApplyLoaded(RE::Actor* a_actor, std::uint32_t a_hairRGB)
    {
        if (!a_actor) {
            return;
        }
        auto* root = a_actor->Get3D(false);
        if (!root) {
            return;
        }

        constexpr float   kTint = 2.0f / 255.0f;
        const RE::NiColor color{ ((a_hairRGB >> 16) & 0xFF) * kTint, ((a_hairRGB >> 8) & 0xFF) * kTint, (a_hairRGB & 0xFF) * kTint };

        RE::BSVisit::TraverseScenegraphGeometries(root, [&](RE::BSGeometry* a_geometry) {
            auto* shader = a_geometry->GetGeometryRuntimeData().shaderProperty.get();
            auto* prop = shader ? netimmerse_cast<RE::BSLightingShaderProperty*>(shader) : nullptr;
            if (prop && prop->material && prop->material->GetFeature() == RE::BSShaderMaterial::Feature::kHairTint &&
                static_cast<RE::BSLightingShaderMaterialHairTint*>(prop->material)->tintColor != color) {
                prop->SetMaterial(prop->material, true);
                static_cast<RE::BSLightingShaderMaterialHairTint*>(prop->material)->tintColor = color;
            }
            return RE::BSVisit::BSVisitControl::kContinue;
        });
    }

    std::string Summary()
    {
        std::string out;
        for (auto& [key, race] : g_childRaceByKey) {
            const auto f = g_donorsF.contains(race) ? g_donorsF.at(race).size() : 0;
            const auto m = g_donorsM.contains(race) ? g_donorsM.at(race).size() : 0;
            const char* name = race->GetFullName();
            out += fmt::format("{}{} {}/{}", out.empty() ? "" : ", ", name && *name ? name : key.c_str(), f, m);
        }
        return out.empty() ? "none" : out;
    }
}
