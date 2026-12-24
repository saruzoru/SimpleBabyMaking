// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace SBM::Skeleton
{
    struct Bone
    {
        std::string          name;
        std::array<float, 3> place{};
        std::array<float, 9> turn{ 1, 0, 0, 0, 1, 0, 0, 0, 1 };
        float                scale{ 1.0f };
    };

    std::vector<Bone> Tail();

    bool HasNode(const std::vector<char>& a_file, std::string_view a_name);

    std::vector<char> WithChain(const std::vector<char>& a_file, std::string_view a_parent, const std::vector<Bone>& a_chain);
}
