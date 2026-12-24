// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace SBM::Worn
{
    void OnDataLoaded();

    std::vector<char> ReadResource(const std::string& a_path);

    bool Fit(RE::Actor* a_actor);

    bool Strip(RE::Actor* a_actor);
}
