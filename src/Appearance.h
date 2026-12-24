// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace SBM::Appearance
{
    struct Look
    {
        RE::FormID    donor{ 0 };
        std::uint32_t hairRGB{ 0 };
    };

    struct Parent
    {
        RE::TESNPC*        npc{ nullptr };
        const RE::TESRace* race{ nullptr };
    };

    void OnDataLoaded();

    std::string  RaceKey(const RE::TESRace* a_race);
    bool         IsBeast(const RE::TESRace* a_race);
    bool         IsPerson(const RE::TESRace* a_race);

    RE::TESRace* ChildRaceFor(const RE::TESRace* a_adult);
    bool         HasDonors(const RE::TESRace* a_childRace, bool a_female);

    Look Roll(const RE::TESRace* a_childRace, bool a_female, Parent a_mother, Parent a_father, std::mt19937& a_rng,
        RE::FormID a_not = 0);

    RE::FormID UsableDonor(RE::FormID a_donor);

    std::uint32_t SlotCount();
    RE::TESNPC*   Slot(std::uint32_t a_index);
    int           SlotIndexOf(const RE::TESNPC* a_npc);

    bool ApplyToSlot(std::uint32_t a_slot, const Look& a_look, bool a_female, const std::string& a_name);
    void ApplyLoaded(RE::Actor* a_actor, std::uint32_t a_hairRGB);

    std::string Summary();
}
