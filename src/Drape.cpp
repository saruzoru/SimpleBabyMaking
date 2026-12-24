// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Drape.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <limits>
#include <thread>

namespace SBM::Drape
{
    namespace
    {
        constexpr float kCell = 3.0f;
        constexpr float kReach = 24.0f;
        constexpr float kFull = 9.0f;
        constexpr float kBlend = 1.6f;

        float Smooth(float t)
        {
            t = std::clamp(t, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        bool Same(const std::string& a, const std::string& b)
        {
            return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
                return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
            });
        }
    }

    std::vector<Vec3> PlainBelly(const std::vector<Vec3>& a_pos)
    {
        std::vector<Vec3> out(a_pos.size(), Vec3{});
        for (std::size_t i = 0; i < a_pos.size(); ++i) {
            const auto [x, y, z] = a_pos[i];
            const float u = x / 11.0f, w = (z - 76.0f) / (z > 76.0f ? 17.0f : 12.0f);
            const float r = u * u + w * w;
            if (r >= 1.0f) {
                continue;
            }
            const float k = (1.0f - r) * (1.0f - r) * Smooth((y + 3.0f) / 7.0f);
            out[i] = { 3.0f * k * u, 10.0f * k, -1.0f * k + 2.0f * k * w };
        }
        return out;
    }

    Fitter::Fitter(Body a_body) :
        m_body(std::move(a_body))
    {
        m_lo.fill(std::numeric_limits<float>::max());
        m_hi.fill(std::numeric_limits<float>::lowest());
        Vec3 to;
        m_from.fill(std::numeric_limits<float>::max());
        to.fill(std::numeric_limits<float>::lowest());
        for (const auto& p : m_body.pos) {
            for (int a = 0; a < 3; ++a) {
                m_from[a] = std::min(m_from[a], p[a]);
                to[a] = std::max(to[a], p[a]);
            }
        }
        std::size_t cells = m_body.pos.empty() ? 0 : 1;
        for (int a = 0; a < 3 && cells; ++a) {
            m_size[a] = static_cast<int>((to[a] - m_from[a]) / kCell) + 1;
            cells *= static_cast<std::size_t>(m_size[a]);
        }
        if (cells == 0 || cells > 4'000'000) {
            m_body.pos.clear();
            return;
        }
        m_grid.resize(cells);
        for (std::uint32_t i = 0; i < m_body.pos.size(); ++i) {
            const auto& p = m_body.pos[i];
            std::array<std::size_t, 3> c{};
            for (int a = 0; a < 3; ++a) {
                c[a] = static_cast<std::size_t>((p[a] - m_from[a]) / kCell);
            }
            m_grid[(c[0] * m_size[1] + c[1]) * m_size[2] + c[2]].push_back(i);
            for (const auto& d : m_body.delta) {
                if (!d.empty() && (std::abs(d[i][0]) + std::abs(d[i][1]) + std::abs(d[i][2])) > 0.01f) {
                    for (int a = 0; a < 3; ++a) {
                        m_lo[a] = std::min(m_lo[a], p[a] - kReach);
                        m_hi[a] = std::max(m_hi[a], p[a] + kReach);
                    }
                }
            }
        }
    }

    bool Fitter::Fit(const std::vector<Vec3>& a_points, std::array<std::vector<Vec3>, 2>& a_out) const
    {
        for (int m = 0; m < 2; ++m) {
            a_out[m].assign(m_body.delta[m].empty() ? 0 : a_points.size(), Vec3{});
        }
        const std::size_t workers = a_points.size() < 1500 ? 1 : 4;
        std::array<char, 4> moved{};
        const auto work = [&](std::size_t a_worker) {
            moved[a_worker] = FitRange(a_points, a_points.size() * a_worker / workers, a_points.size() * (a_worker + 1) / workers, a_out);
        };
        {
            std::vector<std::jthread> others;
            for (std::size_t w = 1; w < workers; ++w) {
                others.emplace_back(work, w);
            }
            work(0);
        }
        return std::ranges::any_of(moved, [](char m) { return m != 0; });
    }

    bool Fitter::FitRange(const std::vector<Vec3>& a_points, std::size_t a_from, std::size_t a_to,
        std::array<std::vector<Vec3>, 2>& a_out) const
    {
        bool moved = false;
        std::vector<std::pair<float, std::uint32_t>> close;
        for (std::size_t i = a_from; i < a_to; ++i) {
            const auto& p = a_points[i];
            if (p[0] < m_lo[0] || p[1] < m_lo[1] || p[2] < m_lo[2] || p[0] > m_hi[0] || p[1] > m_hi[1] || p[2] > m_hi[2]) {
                continue;
            }
            const int cx = static_cast<int>(std::floor((p[0] - m_from[0]) / kCell)),
                      cy = static_cast<int>(std::floor((p[1] - m_from[1]) / kCell)),
                      cz = static_cast<int>(std::floor((p[2] - m_from[2]) / kCell));
            close.clear();
            float best = std::numeric_limits<float>::max();

            for (int ring = 0; ring <= static_cast<int>(kReach / kCell) + 1; ++ring) {
                const float least = static_cast<float>(ring - 1) * kCell;
                if (ring > 0 && least > 0.0f && least > std::sqrt(best) + kBlend) {
                    break;
                }
                for (int x = std::max(-ring, -cx); x <= std::min(ring, m_size[0] - 1 - cx); ++x) {
                    for (int y = std::max(-ring, -cy); y <= std::min(ring, m_size[1] - 1 - cy); ++y) {
                        const bool side = std::abs(x) == ring || std::abs(y) == ring;
                        for (int z = -ring; z <= ring; z += side ? 1 : std::max(1, 2 * ring)) {
                            if (cz + z < 0 || cz + z >= m_size[2]) {
                                continue;
                            }
                            for (const auto v : m_grid[(static_cast<std::size_t>(cx + x) * m_size[1] + (cy + y)) * m_size[2] + (cz + z)]) {
                                const auto& b = m_body.pos[v];
                                const float dx = b[0] - p[0], dy = b[1] - p[1], dz = b[2] - p[2];
                                const float d = dx * dx + dy * dy + dz * dz;
                                best = std::min(best, d);
                                close.emplace_back(d, v);
                            }
                        }
                    }
                }
            }
            const float dist = std::sqrt(best);
            if (close.empty() || dist >= kReach) {
                continue;
            }
            const float hold = 1.0f - Smooth((dist - kFull) / (kReach - kFull));
            float sum = 0.0f;
            std::array<Vec3, 2> d{};
            for (const auto& [dd, v] : close) {
                const float t = (std::sqrt(dd) - dist) / kBlend;
                if (t >= 1.0f) {
                    continue;
                }
                const float w = (1.0f - t) * (1.0f - t);
                sum += w;
                for (int m = 0; m < 2; ++m) {
                    if (!m_body.delta[m].empty()) {
                        for (int a = 0; a < 3; ++a) {
                            d[m][a] += w * m_body.delta[m][v][a];
                        }
                    }
                }
            }
            for (int m = 0; m < 2 && sum > 0.0f; ++m) {
                if (m_body.delta[m].empty()) {
                    continue;
                }
                for (int a = 0; a < 3; ++a) {
                    a_out[m][i][a] = d[m][a] / sum * hold;
                    moved |= std::abs(a_out[m][i][a]) > 0.05f;
                }
            }
        }
        return moved;
    }

    namespace
    {
        struct Out
        {
            std::vector<char> data;

            void Put(const void* p, std::size_t n)
            {
                const auto* c = static_cast<const char*>(p);
                data.insert(data.end(), c, c + n);
            }
            void U16(std::size_t v)
            {
                const auto s = static_cast<std::uint16_t>(v);
                Put(&s, 2);
            }
            void Str(const std::string& s)
            {
                const auto n = static_cast<std::uint8_t>(std::min<std::size_t>(s.size(), 255));
                Put(&n, 1);
                Put(s.data(), n);
            }
            void Row(const Morph& m)
            {
                float top = 0.0f;
                for (const auto& d : m.delta) {
                    top = std::max({ top, std::abs(d[0]), std::abs(d[1]), std::abs(d[2]) });
                }
                const float mult = std::max(top, 0.001f) / 32767.0f;
                std::vector<std::pair<std::uint16_t, std::array<std::int16_t, 3>>> rows;
                for (std::size_t i = 0; i < m.delta.size() && i <= 0xFFFF; ++i) {
                    std::array<std::int16_t, 3> q{};
                    for (int a = 0; a < 3; ++a) {
                        q[a] = static_cast<std::int16_t>(std::lround(m.delta[i][a] / mult));
                    }
                    if (q[0] || q[1] || q[2]) {
                        rows.emplace_back(static_cast<std::uint16_t>(i), q);
                    }
                }
                if (rows.size() > 0xFFFF) {
                    rows.resize(0xFFFF);
                }
                Str(m.name);
                Put(&mult, 4);
                U16(rows.size());
                for (const auto& [i, q] : rows) {
                    U16(i);
                    Put(q.data(), 6);
                }
            }
        };

        struct In
        {
            const std::vector<char>& data;
            std::size_t              at{ 0 };
            bool                     ok{ true };

            void Take(void* p, std::size_t n)
            {
                if (!ok || data.size() - at < n) {
                    ok = false;
                    std::memset(p, 0, n);
                    return;
                }
                std::memcpy(p, data.data() + at, n);
                at += n;
            }
            std::uint16_t U16()
            {
                std::uint16_t v = 0;
                Take(&v, 2);
                return v;
            }
            std::string Str()
            {
                std::uint8_t n = 0;
                Take(&n, 1);
                std::string s(n, '\0');
                Take(s.data(), n);
                return s;
            }
            bool Magic()
            {
                char magic[4]{};
                Take(magic, 4);
                return std::memcmp(magic, "PIRT", 4) == 0;
            }
        };
    }

    std::vector<char> WriteTri(const Shapes& a_shapes)
    {
        Out out;
        out.Put("PIRT", 4);
        out.U16(a_shapes.size());
        for (const auto& [name, morphs] : a_shapes) {
            out.Str(name);
            out.U16(morphs.size());
            for (const auto& m : morphs) {
                out.Row(m);
            }
        }
        out.U16(0);
        return std::move(out.data);
    }

    std::vector<std::pair<std::uint32_t, Vec3>> ReadTri(const std::vector<char>& a_data, const std::string& a_shape,
        const std::string& a_morph)
    {
        std::vector<std::pair<std::uint32_t, Vec3>> out;
        In in{ a_data };
        if (!in.Magic()) {
            return out;
        }
        const int shapes = in.U16();
        for (int s = 0; s < shapes && in.ok; ++s) {
            const bool shape = Same(in.Str(), a_shape);
            const int  morphs = in.U16();
            for (int m = 0; m < morphs && in.ok; ++m) {
                const bool hit = Same(in.Str(), a_morph) && shape;
                float mult = 0.0f;
                in.Take(&mult, 4);
                const std::size_t rows = in.U16();
                if (a_data.size() - in.at < rows * 8) {
                    return {};
                }
                if (!hit) {
                    in.at += rows * 8;
                    continue;
                }
                out.reserve(rows);
                for (std::size_t i = 0; i < rows; ++i) {
                    const auto v = in.U16();
                    std::array<std::int16_t, 3> q{};
                    in.Take(q.data(), 6);
                    out.emplace_back(v, Vec3{ q[0] * mult, q[1] * mult, q[2] * mult });
                }
                return out;
            }
        }
        return out;
    }

    bool TriShape::Has(const std::string& a_morph) const
    {
        return std::ranges::any_of(morphs, [&](const std::string& m) { return Same(m, a_morph); });
    }

    std::vector<TriShape> ListTri(const std::vector<char>& a_data)
    {
        std::vector<TriShape> out;
        In in{ a_data };
        if (!in.Magic()) {
            return out;
        }
        const int shapes = in.U16();
        for (int s = 0; s < shapes; ++s) {
            TriShape shape;
            shape.from = in.at;
            shape.name = in.Str();
            const int morphs = in.U16();
            for (int m = 0; m < morphs && in.ok; ++m) {
                shape.morphs.push_back(in.Str());
                float mult = 0.0f;
                in.Take(&mult, 4);
                const std::size_t rows = in.U16();
                if (!in.ok || a_data.size() - in.at < rows * 8) {
                    return {};
                }
                for (std::size_t i = 0; i < rows; ++i, in.at += 8) {
                    std::uint16_t v = 0;
                    std::memcpy(&v, a_data.data() + in.at, 2);
                    shape.top = std::max<std::uint32_t>(shape.top, v);
                }
            }
            if (!in.ok) {
                return {};
            }
            shape.to = in.at;
            out.push_back(std::move(shape));
        }
        return out;
    }

    const TriShape* Find(const std::vector<TriShape>& a_shapes, const std::string& a_name)
    {
        const auto it = std::ranges::find_if(a_shapes, [&](const TriShape& s) { return Same(s.name, a_name); });
        return it != a_shapes.end() ? &*it : nullptr;
    }

    std::vector<char> MergeTri(const std::vector<char>& a_data, const std::vector<std::string>& a_drop, const Shapes& a_add)
    {
        const auto shapes = ListTri(a_data);
        if (shapes.empty()) {
            return WriteTri(a_add);
        }
        const auto dropped = [&](const std::string& a_name) {
            return std::ranges::any_of(a_drop, [&](const std::string& d) { return Same(d, a_name); });
        };
        std::vector<const std::pair<std::string, std::vector<Morph>>*> fresh;
        for (const auto& add : a_add) {
            if (const auto* old = Find(shapes, add.first); !old || dropped(add.first)) {
                fresh.push_back(&add);
            }
        }
        Out out;
        out.Put("PIRT", 4);
        out.U16(fresh.size() + static_cast<std::size_t>(std::ranges::count_if(shapes, [&](const TriShape& s) { return !dropped(s.name); })));
        for (const auto& s : shapes) {
            if (dropped(s.name)) {
                continue;
            }
            const auto more = std::ranges::find_if(a_add, [&](const auto& add) { return Same(add.first, s.name); });
            const auto head = s.from + 1 + s.name.size();
            out.Put(a_data.data() + s.from, head - s.from);
            out.U16(s.morphs.size() + (more != a_add.end() ? more->second.size() : 0));
            out.Put(a_data.data() + head + 2, s.to - head - 2);
            if (more != a_add.end()) {
                for (const auto& m : more->second) {
                    out.Row(m);
                }
            }
        }
        for (const auto* add : fresh) {
            out.Str(add->first);
            out.U16(add->second.size());
            for (const auto& m : add->second) {
                out.Row(m);
            }
        }

        if (const auto end = shapes.back().to; a_data.size() >= end + 2) {
            out.Put(a_data.data() + end, a_data.size() - end);
        } else {
            out.U16(0);
        }
        return std::move(out.data);
    }

    float Alike(const std::vector<std::pair<std::uint32_t, Vec3>>& a_tri, const std::vector<Vec3>& a_fit)
    {
        double both = 0.0, tri = 0.0, fit = 0.0;
        for (const auto& d : a_fit) {
            fit += d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        }
        for (const auto& [i, d] : a_tri) {
            tri += d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
            if (i < a_fit.size()) {
                both += d[0] * a_fit[i][0] + d[1] * a_fit[i][1] + d[2] * a_fit[i][2];
            }
        }
        return tri > 0.0 && fit > 0.0 ? static_cast<float>(both / std::sqrt(tri * fit)) : 0.0f;
    }
}
