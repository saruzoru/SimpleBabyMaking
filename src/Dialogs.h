// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace SBM::Dialogs
{
    void Install();

    bool Message(const std::string& a_text, const std::vector<std::string>& a_buttons, std::function<void(int)> a_done, bool a_naming = false);

    bool CanType();

    bool AskText(const std::string& a_initial, std::function<void(std::string)> a_done);

    void DropText();
    void OnPreLoad();
    void Reset();
}
