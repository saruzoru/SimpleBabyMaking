// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Skeleton.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <utility>

namespace SBM::Skeleton
{
    namespace
    {
        constexpr std::uint32_t kVersion = 0x14020007;
        constexpr std::uint32_t kUser = 12;
        constexpr std::uint32_t kOldest = 83;
        constexpr std::uint32_t kNewest = 100;
        constexpr std::uint32_t kFlags = 0x8000E;
        constexpr std::size_t   kMost = 0x10000;

        class Reader
        {
        public:
            explicit Reader(const std::vector<char>& a_data) :
                m_data(a_data) {}

            template <class T>
            T Get()
            {
                T out{};
                if (Room(sizeof(T))) {
                    std::memcpy(&out, m_data.data() + m_at, sizeof(T));
                    m_at += sizeof(T);
                }
                return out;
            }

            std::vector<char> Bytes(std::size_t a_size)
            {
                std::vector<char> out;
                if (Room(a_size)) {
                    out.assign(m_data.begin() + static_cast<std::ptrdiff_t>(m_at), m_data.begin() + static_cast<std::ptrdiff_t>(m_at + a_size));
                    m_at += a_size;
                }
                return out;
            }

            template <class Length>
            std::string Text()
            {
                const auto b = Bytes(Get<Length>());
                return { b.begin(), b.end() };
            }

            std::size_t Count(std::size_t a_number, std::size_t a_each)
            {
                if (!m_good || a_number > kMost || a_number * a_each > m_data.size() - m_at) {
                    m_good = false;
                    return 0;
                }
                return a_number;
            }

            void        Fail() { m_good = false; }
            bool        Good() const { return m_good; }
            bool        AtEnd() const { return m_good && m_at == m_data.size(); }

        private:
            bool Room(std::size_t a_size)
            {
                if (m_good && a_size <= m_data.size() - m_at) {
                    return true;
                }
                m_good = false;
                return false;
            }

            const std::vector<char>& m_data;
            std::size_t              m_at{ 0 };
            bool                     m_good{ true };
        };

        class Writer
        {
        public:
            template <class T>
            void Put(const T& a_value)
            {
                const auto* p = reinterpret_cast<const char*>(&a_value);
                m_data.insert(m_data.end(), p, p + sizeof(T));
            }

            template <class C>
            void Bytes(const C& a_bytes)
            {
                m_data.insert(m_data.end(), a_bytes.begin(), a_bytes.end());
            }

            template <class Length>
            void Text(const std::string& a_text)
            {
                Put(static_cast<Length>(a_text.size()));
                Bytes(a_text);
            }

            std::vector<char> Take() { return std::move(m_data); }

        private:
            std::vector<char> m_data;
        };

        struct Block
        {
            std::uint16_t     kind{ 0 };
            std::vector<char> data;
        };

        struct File
        {
            std::string              title;
            std::uint32_t            stream{ 0 };
            std::array<std::string, 3> notes;
            std::vector<std::string> kinds;
            std::vector<std::string> strings;
            std::vector<std::uint32_t> groups;
            std::vector<Block>       blocks;
            std::vector<std::int32_t> roots;
        };

        std::optional<File> Read(const std::vector<char>& a_data)
        {
            const auto line = std::find(a_data.begin(), a_data.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(a_data.size(), 80)), '\n');
            if (line == a_data.end() || *line != '\n') {
                return std::nullopt;
            }
            File   f;
            Reader in(a_data);
            const auto title = in.Bytes(static_cast<std::size_t>(line - a_data.begin()) + 1);
            f.title.assign(title.begin(), title.end());
            if (in.Get<std::uint32_t>() != kVersion || in.Get<std::uint8_t>() != 1 || in.Get<std::uint32_t>() != kUser) {
                return std::nullopt;
            }
            const std::size_t count = in.Get<std::uint32_t>();
            f.stream = in.Get<std::uint32_t>();
            if (f.stream < kOldest || f.stream > kNewest) {
                return std::nullopt;
            }
            for (auto& note : f.notes) {
                note = in.Text<std::uint8_t>();
            }
            f.kinds.resize(in.Count(in.Get<std::uint16_t>(), 4));
            for (auto& kind : f.kinds) {
                kind = in.Text<std::uint32_t>();
            }
            f.blocks.resize(in.Count(count, 6));
            for (auto& block : f.blocks) {
                block.kind = in.Get<std::uint16_t>();
                if ((block.kind & 0x7FFF) >= f.kinds.size()) {
                    in.Fail();
                }
            }
            std::vector<std::uint32_t> sizes(f.blocks.size());
            for (auto& size : sizes) {
                size = in.Get<std::uint32_t>();
            }
            const auto strings = in.Get<std::uint32_t>();
            in.Get<std::uint32_t>();
            f.strings.resize(in.Count(strings, 4));
            for (auto& text : f.strings) {
                text = in.Text<std::uint32_t>();
            }
            f.groups.resize(in.Count(in.Get<std::uint32_t>(), 4));
            for (auto& group : f.groups) {
                group = in.Get<std::uint32_t>();
            }
            for (std::size_t i = 0; i < f.blocks.size(); ++i) {
                f.blocks[i].data = in.Bytes(sizes[i]);
            }
            f.roots.resize(in.Count(in.Get<std::uint32_t>(), 4));
            for (auto& root : f.roots) {
                root = in.Get<std::int32_t>();
            }
            return in.AtEnd() && !f.blocks.empty() ? std::optional(std::move(f)) : std::nullopt;
        }

        std::vector<char> Write(const File& a_file)
        {
            Writer out;
            out.Bytes(a_file.title);
            out.Put(kVersion);
            out.Put(std::uint8_t{ 1 });
            out.Put(kUser);
            out.Put(static_cast<std::uint32_t>(a_file.blocks.size()));
            out.Put(a_file.stream);
            for (const auto& note : a_file.notes) {
                out.Text<std::uint8_t>(note);
            }
            out.Put(static_cast<std::uint16_t>(a_file.kinds.size()));
            for (const auto& kind : a_file.kinds) {
                out.Text<std::uint32_t>(kind);
            }
            for (const auto& block : a_file.blocks) {
                out.Put(block.kind);
            }
            for (const auto& block : a_file.blocks) {
                out.Put(static_cast<std::uint32_t>(block.data.size()));
            }
            std::size_t longest = 0;
            for (const auto& text : a_file.strings) {
                longest = std::max(longest, text.size());
            }
            out.Put(static_cast<std::uint32_t>(a_file.strings.size()));
            out.Put(static_cast<std::uint32_t>(longest));
            for (const auto& text : a_file.strings) {
                out.Text<std::uint32_t>(text);
            }
            out.Put(static_cast<std::uint32_t>(a_file.groups.size()));
            for (const auto group : a_file.groups) {
                out.Put(group);
            }
            for (const auto& block : a_file.blocks) {
                out.Bytes(block.data);
            }
            out.Put(static_cast<std::uint32_t>(a_file.roots.size()));
            for (const auto root : a_file.roots) {
                out.Put(root);
            }
            return out.Take();
        }

        bool IsNode(const File& a_file, const Block& a_block)
        {
            const auto& kind = a_file.kinds[a_block.kind & 0x7FFF];
            return kind == "NiNode" || kind == "BSFadeNode";
        }

        std::string NameOf(const File& a_file, const Block& a_block)
        {
            const auto i = Reader(a_block.data).Get<std::int32_t>();
            return i >= 0 && static_cast<std::size_t>(i) < a_file.strings.size() ? a_file.strings[static_cast<std::size_t>(i)] : std::string{};
        }

        Block* NodeOf(File& a_file, std::string_view a_name)
        {
            const auto it = std::ranges::find_if(a_file.blocks, [&](const Block& b) { return IsNode(a_file, b) && NameOf(a_file, b) == a_name; });
            return it == a_file.blocks.end() ? nullptr : &*it;
        }

        bool AddChild(Block& a_node, std::int32_t a_child)
        {
            Reader in(a_node.data);
            in.Get<std::int32_t>();
            const auto extra = in.Count(in.Get<std::uint32_t>(), 4);
            in.Bytes(extra * 4 + 4 + 4 + 13 * 4 + 4);
            const auto at = 4 + 4 + extra * 4 + 4 + 4 + 13 * 4 + 4;
            const auto children = in.Count(in.Get<std::uint32_t>(), 4);
            in.Bytes(children * 4);
            const auto effects = in.Count(in.Get<std::uint32_t>(), 4);
            in.Bytes(effects * 4);
            if (!in.AtEnd()) {
                return false;
            }
            const auto  more = static_cast<std::uint32_t>(children + 1);
            const auto* child = reinterpret_cast<const char*>(&a_child);
            std::memcpy(a_node.data.data() + at, &more, sizeof(more));
            a_node.data.insert(a_node.data.begin() + static_cast<std::ptrdiff_t>(at + 4 + children * 4), child, child + sizeof(a_child));
            return true;
        }

        std::vector<char> NodeData(const Bone& a_bone, std::int32_t a_name, std::optional<std::int32_t> a_child)
        {
            Writer out;
            out.Put(a_name);
            out.Put(std::uint32_t{ 0 });
            out.Put(std::int32_t{ -1 });
            out.Put(kFlags);
            out.Put(a_bone.place);
            out.Put(a_bone.turn);
            out.Put(a_bone.scale);
            out.Put(std::int32_t{ -1 });
            out.Put(std::uint32_t{ a_child ? 1u : 0u });
            if (a_child) {
                out.Put(*a_child);
            }
            out.Put(std::uint32_t{ 0 });
            return out.Take();
        }
    }

    std::vector<Bone> Tail()
    {
        std::vector<Bone> out(5);
        for (std::size_t i = 0; i < out.size(); ++i) {
            out[i].name = "TailBone0" + std::to_string(i + 1);
            out[i].place = { 0.0f, 0.0f, 14.25f };
        }
        out[0].place = { 0.0f, -8.26f, 3.28f };
        out[0].turn = { 1, 0, 0, 0, 0, -1, 0, 1, 0 };
        out[0].scale = 0.86f;
        return out;
    }

    bool HasNode(const std::vector<char>& a_file, std::string_view a_name)
    {
        auto file = Read(a_file);
        return file && NodeOf(*file, a_name);
    }

    std::vector<char> WithChain(const std::vector<char>& a_file, std::string_view a_parent, const std::vector<Bone>& a_chain)
    {
        auto file = Read(a_file);
        if (!file || a_chain.empty()) {
            return {};
        }
        auto*      parent = NodeOf(*file, a_parent);
        const auto kind = std::ranges::find(file->kinds, "NiNode");
        if (!parent || kind == file->kinds.end() || std::ranges::any_of(a_chain, [&](const Bone& b) { return NodeOf(*file, b.name) != nullptr; })) {
            return {};
        }
        auto next = static_cast<std::int32_t>(file->blocks.size());
        if (!AddChild(*parent, next)) {
            return {};
        }
        for (const auto& bone : a_chain) {
            auto text = std::ranges::find(file->strings, bone.name);
            const auto name = static_cast<std::int32_t>(text - file->strings.begin());
            if (text == file->strings.end()) {
                file->strings.push_back(bone.name);
            }
            ++next;
            const bool last = &bone == &a_chain.back();
            file->blocks.push_back({ static_cast<std::uint16_t>(kind - file->kinds.begin()),
                NodeData(bone, name, last ? std::nullopt : std::optional(next)) });
        }
        return Write(*file);
    }
}
