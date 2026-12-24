// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace SBM::Morphs
{
    void OnDataLoaded();
    bool Available();

    void Set(RE::Actor* a_actor, float a_belly, float a_breast, const std::vector<std::string>& a_old = {},
        std::function<void()> a_done = {});
    void Refresh(RE::Actor* a_actor);

    void Check(RE::Actor* a_actor, float a_belly, float a_breast);

    void Settle(RE::Actor* a_actor);

    void Forget(RE::Actor* a_actor, std::function<void()> a_done);

    void Everyone(std::function<void(const std::vector<RE::FormID>&)> a_done);

    void Reset();
}
