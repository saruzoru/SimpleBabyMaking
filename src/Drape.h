// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace SBM::Drape
{
    using Vec3 = std::array<float, 3>;

    struct Body
    {
        std::vector<Vec3> pos;
        std::array<std::vector<Vec3>, 2> delta;
    };

    std::vector<Vec3> PlainBelly(const std::vector<Vec3>& a_pos);

    class Fitter
    {
    public:
        explicit Fitter(Body a_body);

        bool Fit(const std::vector<Vec3>& a_points, std::array<std::vector<Vec3>, 2>& a_out) const;

    private:
        bool FitRange(const std::vector<Vec3>& a_points, std::size_t a_from, std::size_t a_to,
            std::array<std::vector<Vec3>, 2>& a_out) const;

        Body m_body;
        Vec3 m_lo{}, m_hi{};
        Vec3               m_from{};
        std::array<int, 3> m_size{};
        std::vector<std::vector<std::uint32_t>> m_grid;
    };

    struct Morph
    {
        std::string       name;
        std::vector<Vec3> delta;
    };
    using Shapes = std::vector<std::pair<std::string, std::vector<Morph>>>;

    std::vector<char> WriteTri(const Shapes& a_shapes);

    std::vector<std::pair<std::uint32_t, Vec3>> ReadTri(const std::vector<char>& a_data, const std::string& a_shape,
        const std::string& a_morph);

    struct TriShape
    {
        std::string              name;
        std::vector<std::string> morphs;
        std::uint32_t            top{ 0 };
        std::size_t              from{ 0 }, to{ 0 };

        bool Has(const std::string& a_morph) const;
    };

    std::vector<TriShape> ListTri(const std::vector<char>& a_data);
    const TriShape* Find(const std::vector<TriShape>& a_shapes, const std::string& a_name);

    std::vector<char> MergeTri(const std::vector<char>& a_data, const std::vector<std::string>& a_drop, const Shapes& a_add);

    float Alike(const std::vector<std::pair<std::uint32_t, Vec3>>& a_tri, const std::vector<Vec3>& a_fit);
}
