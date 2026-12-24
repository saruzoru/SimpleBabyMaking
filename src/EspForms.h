// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

#include <cstdint>

namespace SBM::Esp
{
    inline constexpr const char* kPlugin = "SimpleBabyMaking.esp";
    inline constexpr std::uint32_t kChildSlot01 = 0x000800;
    inline constexpr std::uint32_t kChildSlot02 = 0x000801;
    inline constexpr std::uint32_t kChildSlot03 = 0x000802;
    inline constexpr std::uint32_t kChildSlot04 = 0x000803;
    inline constexpr std::uint32_t kChildSlot05 = 0x000804;
    inline constexpr std::uint32_t kChildSlot06 = 0x000805;
    inline constexpr std::uint32_t kChildSlot07 = 0x000806;
    inline constexpr std::uint32_t kChildSlot08 = 0x000807;
    inline constexpr std::uint32_t kChildSlot09 = 0x000808;
    inline constexpr std::uint32_t kChildSlot10 = 0x000809;
    inline constexpr std::uint32_t kChildSlot11 = 0x00080A;
    inline constexpr std::uint32_t kChildSlot12 = 0x00080B;
    inline constexpr std::uint32_t kChildSlot13 = 0x00080C;
    inline constexpr std::uint32_t kChildSlot14 = 0x00080D;
    inline constexpr std::uint32_t kChildSlot15 = 0x00080E;
    inline constexpr std::uint32_t kChildSlot16 = 0x00080F;
    inline constexpr std::uint32_t kChildSlot17 = 0x000810;
    inline constexpr std::uint32_t kChildSlot18 = 0x000811;
    inline constexpr std::uint32_t kChildSlot19 = 0x000812;
    inline constexpr std::uint32_t kChildSlot20 = 0x000813;
    inline constexpr std::uint32_t kLaborSlowEffect = 0x000814;
    inline constexpr std::uint32_t kLaborStaminaEffect = 0x000815;
    inline constexpr std::uint32_t kLaborMagickaEffect = 0x000816;
    inline constexpr std::uint32_t kPregnantEffect = 0x000820;
    inline constexpr std::uint32_t kLaborAbility = 0x000817;
    inline constexpr std::uint32_t kPregnantAbility = 0x000821;
    inline constexpr std::uint32_t kCanAskGlobal = 0x000822;
    inline constexpr std::uint32_t kAdoptionLetter = 0x000818;
    inline constexpr std::uint32_t kAskTopic = 0x000825;
    inline constexpr std::uint32_t kDialogueQuest = 0x000823;
    inline constexpr std::uint32_t kOwnChildFaction = 0x000830;
    inline constexpr std::uint32_t kHomeTopic = 0x000832;
    inline constexpr std::uint32_t kKhajiitRaceChild = 0x000900;
    inline constexpr std::uint32_t kSkinKhajiitChildVan = 0x000902;
    inline constexpr std::uint32_t kSkinKhajiitChildRS = 0x000904;
    inline constexpr std::uint32_t kDonorVanKhajiitF1 = 0x000980;
    inline constexpr std::uint32_t kDonorVanKhajiitF2 = 0x000981;
    inline constexpr std::uint32_t kDonorVanKhajiitM1 = 0x000982;
    inline constexpr std::uint32_t kDonorVanKhajiitM2 = 0x000983;
    inline constexpr std::uint32_t kDonorRSKhajiitF1 = 0x000984;
    inline constexpr std::uint32_t kDonorRSKhajiitF2 = 0x000985;
    inline constexpr std::uint32_t kDonorRSKhajiitM1 = 0x000986;
    inline constexpr std::uint32_t kDonorRSKhajiitM2 = 0x000987;
    inline constexpr std::uint32_t kArgonianRaceChild = 0x000901;
    inline constexpr std::uint32_t kSkinArgonianChildVan = 0x000903;
    inline constexpr std::uint32_t kSkinArgonianChildRS = 0x000905;
    inline constexpr std::uint32_t kDonorVanArgonianF1 = 0x000988;
    inline constexpr std::uint32_t kDonorVanArgonianF2 = 0x000989;
    inline constexpr std::uint32_t kDonorVanArgonianM1 = 0x00098A;
    inline constexpr std::uint32_t kDonorVanArgonianM2 = 0x00098B;
    inline constexpr std::uint32_t kDonorRSArgonianF1 = 0x00098C;
    inline constexpr std::uint32_t kDonorRSArgonianF2 = 0x00098D;
    inline constexpr std::uint32_t kDonorRSArgonianM1 = 0x00098E;
    inline constexpr std::uint32_t kDonorRSArgonianM2 = 0x00098F;
    inline constexpr std::uint32_t kChildSlotCount = 20;
    inline constexpr std::uint32_t kAskInfos[] = { 0x000826, 0x000827, 0x000828, 0x000829, 0x00082A, 0x00082B, 0x00082C, 0x00082D, 0x00082E, 0x00082F };
    inline constexpr std::uint32_t kAskSerana[] = { 0x00082D, 0x00082E, 0x00082F };
    struct HomeAnswer { std::uint32_t info, recording; };
    inline constexpr HomeAnswer kHomeAnswers[] = { { 0x000833, 0x003E4D }, { 0x000834, 0x003E4E }, { 0x000835, 0x000997 }, { 0x000836, 0x000998 }, { 0x000837, 0x003E4B }, { 0x000838, 0x003E4C } };
}
