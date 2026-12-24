// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Worn.h"
#include "Appearance.h"
#include "Drape.h"
#include "Settings.h"

namespace SBM::Worn
{
    namespace
    {
        constexpr const char* kFolder = "Data\\meshes\\SimpleBabyMaking\\worn";
        constexpr const char* kDone = "SBM_Fitted";
        constexpr std::string_view kWas = "was|";
        constexpr float kSame = 0.25f;
        constexpr float kPlain = 0.4f;
        constexpr std::array kKeyBones{ "NPC Spine1 [Spn1]", "NPC Spine [Spn0]", "NPC Pelvis [Pelv]", "NPC Spine2 [Spn2]",
            "NPC L Thigh [LThg]", "NPC R Thigh [RThg]" };

        struct Reference
        {
            std::unique_ptr<Drape::Fitter>         fitter;
            std::array<std::optional<RE::NiTransform>, kKeyBones.size()> toBody;
            RE::NiTransform                        rootToBody;
            std::uint64_t                          hash{ 0 };
            bool                                   breasts{ false };
        };
        std::unordered_map<std::string, Reference> g_bodies;

        struct Skinned
        {
            std::vector<Drape::Vec3>    pos;
            const RE::NiSkinData*       data{ nullptr };
            const RE::NiSkinInstance*   skin{ nullptr };
        };

        std::uint64_t Hash(std::uint64_t h, const void* p, std::size_t n)
        {
            const auto* b = static_cast<const std::uint8_t*>(p);
            for (std::size_t i = 0; i < n; ++i) {
                h = (h ^ b[i]) * 0x100000001B3ull;
            }
            return h;
        }

        Drape::Vec3 Apply(const RE::NiTransform& t, const Drape::Vec3& v)
        {
            const auto p = t.rotate * RE::NiPoint3{ v[0], v[1], v[2] } * t.scale + t.translate;
            return { p.x, p.y, p.z };
        }

        std::optional<Skinned> ReadSkinned(RE::BSGeometry* a_geo)
        {
            if (!a_geo || a_geo->AsDynamicTriShape()) {
                return std::nullopt;
            }
            const auto* skin = a_geo->GetGeometryRuntimeData().skinInstance.get();
            const auto* part = skin ? skin->skinPartition.get() : nullptr;
            if (!skin || !skin->skinData || !part || part->numPartitions == 0 || part->vertexCount == 0 || part->vertexCount > 0xFFFF) {
                return std::nullopt;
            }
            const auto& first = part->partitions[0];
            if (!first.buffData || !first.buffData->rawVertexData) {
                return std::nullopt;
            }
            auto desc = first.vertexDesc;
            const auto size = desc.GetSize();
            if (!desc.HasFlag(RE::BSGraphics::Vertex::VF_VERTEX) || size < sizeof(Drape::Vec3)) {
                return std::nullopt;
            }

            const std::uint8_t* bytes = first.buffData->rawVertexData;
            const auto*         kept = a_geo->GetExtraData<RE::NiBinaryExtraData>("SHAPEDATA");
            if (kept && kept->data && kept->size >= static_cast<std::size_t>(part->vertexCount) * size) {
                bytes = kept->data;
            }
            Skinned out;
            out.skin = skin;
            out.data = skin->skinData.get();
            out.pos.resize(part->vertexCount);
            for (std::uint32_t i = 0; i < part->vertexCount; ++i) {
                std::memcpy(out.pos[i].data(), bytes + static_cast<std::size_t>(i) * size, sizeof(Drape::Vec3));
                if (!std::isfinite(out.pos[i][0] + out.pos[i][1] + out.pos[i][2])) {
                    return std::nullopt;
                }
            }
            return out;
        }

        const RE::NiTransform* SkinToBone(const Skinned& a_skin, std::size_t a_key)
        {
            const RE::BSFixedString name(kKeyBones[a_key]);
            const auto count = a_skin.data->GetBoneCount();
            for (std::uint32_t i = 0; a_skin.skin->bones && i < count; ++i) {
                if (a_skin.skin->bones[i] && a_skin.skin->bones[i]->name == name) {
                    return &a_skin.data->GetBoneDataSkinToBone(i);
                }
            }
            return nullptr;
        }

        const RE::NiTransform& RootToSkin(const Skinned& a_skin)
        {
            return a_skin.data->rootParentToSkin;
        }

        constexpr const char* kTri = "BODYTRI";
        constexpr std::string_view kOwn = "SimpleBabyMaking\\";

        std::pair<RE::NiAVObject*, std::string> TriHolder(RE::NiAVObject* a_root)
        {
            std::pair<RE::NiAVObject*, std::string> out{ nullptr, {} };
            RE::BSVisit::TraverseScenegraphObjects(a_root, [&](RE::NiAVObject* a_object) {
                if (const auto* tri = a_object->GetExtraData<RE::NiStringExtraData>(kTri); tri && tri->value && *tri->value) {
                    out = { a_object, tri->value };
                    return RE::BSVisit::BSVisitControl::kStop;
                }
                return RE::BSVisit::BSVisitControl::kContinue;
            });
            return out;
        }

        std::string TriOf(RE::NiAVObject* a_root) { return TriHolder(a_root).second; }

        bool Significant(const std::vector<Drape::Vec3>& a_moved)
        {
            return std::ranges::any_of(a_moved, [](const Drape::Vec3& d) { return d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 0.25f; });
        }

        std::vector<Drape::Vec3> Spread(const std::vector<std::pair<std::uint32_t, Drape::Vec3>>& a_rows, std::size_t a_count)
        {
            std::vector<Drape::Vec3> out(a_count, Drape::Vec3{});
            for (const auto& [i, d] : a_rows) {
                if (i < a_count) {
                    out[i] = d;
                }
            }
            return out;
        }

        const Reference* BodyOf(RE::Actor* a_actor)
        {
            std::string model;
            if (auto* skin = a_actor->GetSkin()) {
                if (auto* addon = skin->GetArmorAddonByMask(a_actor->GetRace(), RE::BGSBipedObjectForm::BipedObjectSlot::kBody)) {
                    if (const char* m = addon->bipedModels[RE::SEXES::kFemale].GetModel()) {
                        model = m;
                    }
                }
            }
            if (model.empty()) {
                model = "actors\\character\\character assets\\femalebody_1.nif";
            }
            std::ranges::transform(model, model.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (const auto it = g_bodies.find(model); it != g_bodies.end()) {
                return it->second.fitter ? &it->second : nullptr;
            }
            auto& ref = g_bodies[model];

            RE::NiPointer<RE::NiNode> root;
            if (RE::BSModelDB::Demand(model.c_str(), root, {}) != RE::BSResource::ErrorCode::kNone || !root) {
                SKSE::log::warn("Clothes: the body {} could not be read", model);
                return nullptr;
            }
            const auto tri = TriOf(root.get());
            auto       file = tri.empty() ? std::vector<char>{} : ReadResource("meshes\\" + tri);
            const auto& s = GetSettings();
            Drape::Body body;
            Skinned     best;
            std::string name;
            RE::BSVisit::TraverseScenegraphGeometries(root.get(), [&](RE::BSGeometry* a_geo) {
                if (auto skinned = ReadSkinned(a_geo); skinned && skinned->pos.size() > best.pos.size()) {
                    best = std::move(*skinned);
                    name = a_geo->name.c_str();
                }
                return RE::BSVisit::BSVisitControl::kContinue;
            });
            if (best.pos.empty()) {
                SKSE::log::warn("Clothes: the body {} has no readable skin", model);
                return nullptr;
            }
            ref.rootToBody = RootToSkin(best);
            for (std::size_t i = 0; i < kKeyBones.size(); ++i) {
                if (const auto* t = SkinToBone(best, i)) {
                    ref.toBody[i] = t->Invert();
                }
            }
            const std::array morphs{ s.bellyMorph, s.breastMorph };
            const auto toRoot = ref.rootToBody.Invert();
            auto standing = best.pos;
            for (auto& p : standing) {
                p = Apply(toRoot, p);
            }
            auto plain = Drape::PlainBelly(standing);
            for (auto& d : plain) {
                const auto v = ref.rootToBody.rotate * RE::NiPoint3{ d[0], d[1], d[2] } * ref.rootToBody.scale;
                d = { v.x, v.y, v.z };
            }

            const auto list = Drape::ListTri(file);
            const auto* entry = Drape::Find(list, name);
            const auto belly = Drape::ReadTri(file, name, morphs[0]);
            const float alike = Drape::Alike(belly, plain);
            if (entry && (entry->top >= best.pos.size() || (!belly.empty() && alike < kPlain))) {
                SKSE::log::warn("Clothes: {} was made for another body than {} (vertex {} of {}, likeness {:.2f})", tri, model,
                    entry->top, best.pos.size(), alike);
                file.clear();
            }
            for (std::size_t m = 0; m < morphs.size(); ++m) {
                if (const auto rows = Drape::ReadTri(file, name, morphs[m]); !rows.empty()) {
                    body.delta[m] = Spread(rows, best.pos.size());
                }
            }
            const bool own = !body.delta[0].empty();
            if (!own) {
                body.delta[0] = std::move(plain);
            }
            ref.breasts = !body.delta[1].empty();
            ref.hash = Hash(0xCBF29CE484222325ull, best.pos.data(), best.pos.size() * sizeof(Drape::Vec3));
            for (const auto& d : body.delta) {
                ref.hash = Hash(ref.hash, d.data(), d.size() * sizeof(Drape::Vec3));
            }
            for (const auto& m : morphs) {
                ref.hash = Hash(ref.hash, m.data(), m.size());
            }
            body.pos = std::move(best.pos);
            SKSE::log::info("Clothes: belly taken from {} ({} vertices, {})", model, body.pos.size(),
                own ? "its own morphs" : "no morphs of its own, plain shape");
            ref.fitter = std::make_unique<Drape::Fitter>(std::move(body));
            return &ref;
        }

        RE::NiStringExtraData* Tag(const char* a_name, const std::string& a_value)
        {
            static auto& tags = *new std::unordered_map<std::string, RE::NiPointer<RE::NiStringExtraData>>();
            auto& tag = tags[std::string(a_name) + "|" + a_value];
            if (!tag) {
                auto* made = static_cast<RE::NiStringExtraData*>(RE::NiExtraData::Create(sizeof(RE::NiStringExtraData),
                    RE::VTABLE_NiStringExtraData[0].address()));
                made->name = a_name;

                static_assert(sizeof(RE::BSFixedString) == sizeof(made->value));
                reinterpret_cast<RE::BSFixedString&>(made->value) = a_value.c_str();
                tag.reset(made);
            }
            return tag.get();
        }

        struct Part
        {
            enum class Entry
            {
                kNone,
                kRight,
                kLacks,
                kWrong
            };
            RE::BSGeometry*                         geo{ nullptr };
            std::string                             name;
            Skinned                                 skinned;
            RE::NiTransform                         toBody;
            std::array<std::vector<Drape::Vec3>, 2> moved;
            const Drape::TriShape*                  entry{ nullptr };
            Entry                                   state{ Entry::kNone };
            bool                                    moves{ false }, much{ false }, add{ false };
        };

        struct Known
        {
            std::string              tri;
            std::vector<std::string> names;
            std::size_t              at{ 0 };
        };
        std::unordered_map<std::uint64_t, Known> g_known;

        bool Use(const Known& a_known, std::vector<Part>& a_parts, RE::NiAVObject* a_holder)
        {
            if (a_known.tri.empty()) {
                return false;
            }
            for (std::size_t i = 0; i < a_parts.size() && i < a_known.names.size(); ++i) {
                if (!a_known.names[i].empty()) {
                    a_parts[i].geo->name = a_known.names[i].c_str();
                }
            }
            RE::NiAVObject* at = a_holder ? a_holder : a_parts[a_known.at].geo;
            while (at->RemoveExtraData(kTri)) {}
            at->AddExtraData(Tag(kTri, a_known.tri));
            return true;
        }

        bool FitPart(RE::NiAVObject* a_root, const Reference& a_body)
        {
            const auto [holder, tri] = TriHolder(a_root);
            const auto lower = [](std::string a_name) {
                std::ranges::transform(a_name, a_name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                return a_name;
            };
            std::vector<Part>                    parts;
            std::unordered_map<std::string, int> names;
            std::uint64_t                        key = Hash(a_body.hash, tri.data(), tri.size());
            RE::BSVisit::TraverseScenegraphGeometries(a_root, [&](RE::BSGeometry* a_geo) {
                Part part;
                part.geo = a_geo;
                part.name = a_geo->name.c_str() ? a_geo->name.c_str() : "";
                ++names[lower(part.name)];
                if (auto skinned = ReadSkinned(a_geo)) {
                    part.skinned = std::move(*skinned);
                    key = Hash(key, part.name.data(), part.name.size());
                    key = Hash(key, part.skinned.pos.data(), part.skinned.pos.size() * sizeof(Drape::Vec3));
                    parts.push_back(std::move(part));
                }
                return RE::BSVisit::BSVisitControl::kContinue;
            });
            if (const auto it = g_known.find(key); it != g_known.end()) {
                return Use(it->second, parts, holder);
            }
            auto& known = g_known[key];

            const auto file = tri.empty() ? std::vector<char>{} : ReadResource("meshes\\" + tri);
            const auto list = Drape::ListTri(file);
            const auto& s = GetSettings();
            const std::array text{ s.bellyMorph, s.breastMorph };
            std::unordered_set<std::string> seen;
            bool need = false;
            for (auto& part : parts) {
                part.toBody = a_body.rootToBody * RootToSkin(part.skinned).Invert();
                for (std::size_t i = 0; i < kKeyBones.size(); ++i) {
                    if (const auto* bone = a_body.toBody[i] ? SkinToBone(part.skinned, i) : nullptr) {
                        part.toBody = *a_body.toBody[i] * *bone;
                        break;
                    }
                }
                auto points = part.skinned.pos;
                for (auto& p : points) {
                    p = Apply(part.toBody, p);
                }
                part.moves = a_body.fitter->Fit(points, part.moved);
                part.much = part.moves && Significant(part.moved[0]);

                part.entry = seen.insert(lower(part.name)).second ? Drape::Find(list, part.name) : nullptr;
                if (part.entry && part.entry->top >= points.size()) {
                    part.state = Part::Entry::kWrong;
                } else if (part.entry && !part.entry->Has(text[0])) {
                    part.state = Part::Entry::kLacks;
                } else if (part.entry) {
                    auto rows = Drape::ReadTri(file, part.name, text[0]);
                    for (auto& [i, d] : rows) {
                        const auto v = part.toBody.rotate * RE::NiPoint3{ d[0], d[1], d[2] } * part.toBody.scale;
                        d = { v.x, v.y, v.z };
                    }
                    part.state = !part.much || Drape::Alike(rows, part.moved[0]) >= kSame ? Part::Entry::kRight : Part::Entry::kWrong;
                }
                part.add = part.state != Part::Entry::kRight && (list.empty() ? part.moves : part.much);
                need |= part.add;
            }
            if (!need) {
                return false;
            }

            if (names.contains("cbbe - uniboob") && names.contains("fur") && names.contains("torso")) {
                const auto hasShape = [&](std::string_view name, std::size_t vertices) {
                    return std::ranges::any_of(parts, [&](const Part& p) {
                        return p.skinned.pos.size() == vertices && lower(p.name) == name;
                    });
                };
                if (hasShape("torso", 1984) && hasShape("fur", 2834)) {
                    for (auto& part : parts) {
                        if (part.add && part.skinned.pos.size() == 13554 && lower(part.name) == "cbbe - uniboob") {
                            for (auto& delta : part.moved[0]) {
                                for (auto& component : delta) {
                                    component *= 0.8f;
                                }
                            }
                        }
                    }
                }
            }

            Drape::Shapes            shapes;
            std::vector<std::string> drop;
            bool                     wrong = false;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                auto&       part = parts[i];
                std::string name;
                if (part.state == Part::Entry::kWrong) {
                    drop.push_back(part.name);
                    wrong = true;
                }
                if (part.add) {
                    if (part.name.empty() || part.name.size() > 200 || (names[lower(part.name)] > 1 && !part.entry)) {
                        name = fmt::format("SBM_{}", shapes.size());
                        part.name = name;
                    }
                    const auto back = part.toBody.Invert();
                    std::vector<Drape::Morph> morphs;
                    for (std::size_t m = 0; m < part.moved.size(); ++m) {
                        if (part.moved[m].empty() || (part.state == Part::Entry::kLacks && part.entry->Has(text[m]))) {
                            continue;
                        }
                        for (auto& d : part.moved[m]) {
                            const auto v = back.rotate * RE::NiPoint3{ d[0], d[1], d[2] } * back.scale;
                            d = { v.x, v.y, v.z };
                        }
                        morphs.push_back({ text[m], std::move(part.moved[m]) });
                    }
                    if (shapes.empty()) {
                        known.at = i;
                    }
                    shapes.emplace_back(part.name, std::move(morphs));
                }
                known.names.push_back(name);
            }
            const auto made = fmt::format("{:016x}.tri", key);
            const auto disk = std::filesystem::path(kFolder) / made;
            std::error_code ec;
            std::filesystem::create_directories(kFolder, ec);
            const auto data = Drape::MergeTri(file, drop, shapes);
            std::ofstream out(disk, std::ios::binary | std::ios::trunc);
            out.write(data.data(), static_cast<std::streamsize>(data.size()));
            out.close();
            if (!out) {
                SKSE::log::error("Clothes: {} cannot be written", disk.string());
                std::filesystem::remove(disk, ec);
                return false;
            }
            const std::string rel = std::string(kOwn) + "worn\\" + made;
            if (RE::BSResourceNiBinaryStream check("meshes\\" + rel); !check.good()) {
                SKSE::log::error("Clothes: the game does not find {}", rel);
                return false;
            }
            SKSE::log::info("Clothes: fitted {} of {} mesh(es) of '{}' -> {}{}", shapes.size(), parts.size(),
                a_root->name.c_str() ? a_root->name.c_str() : "", made,
                tri.empty()  ? "" :
                file.empty() ? fmt::format(" ({} is not installed)", tri) :
                wrong        ? fmt::format(" ({} was made for another mesh)", tri) :
                               fmt::format(" ({} does not move them)", tri));
            known.tri = rel;
            return Use(known, parts, holder);
        }
    }

    std::vector<char> ReadResource(const std::string& a_path)
    {
        std::vector<char> out;
        RE::BSResourceNiBinaryStream in(a_path);
        if (!in.good() || !in.stream) {
            return out;
        }
        constexpr std::uint64_t kStep = 0x10000;
        for (std::uint64_t got = kStep; got == kStep;) {
            const auto at = out.size();
            out.resize(at + kStep);
            got = 0;
            if (in.stream->DoRead(out.data() + at, kStep, got) != RE::BSResource::ErrorCode::kNone) {
                got = std::min<std::uint64_t>(got, kStep - 1);
            }
            out.resize(at + static_cast<std::size_t>(std::min<std::uint64_t>(got, kStep)));
        }
        return out;
    }

    void OnDataLoaded()
    {
        std::error_code ec;
        for (std::filesystem::directory_iterator it(kFolder, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() == ".tri") {
                std::error_code gone;
                std::filesystem::remove(it->path(), gone);
            }
        }
    }

    bool Fit(RE::Actor* a_actor)
    {
        if (!GetSettings().fitClothes || !a_actor || !a_actor->Is3DLoaded() || !Appearance::IsPerson(a_actor->GetRace())) {
            return false;
        }
        const auto& biped = a_actor->GetBiped(false);
        if (!biped) {
            return false;
        }
        bool fitted = false;
        std::unordered_set<RE::NiAVObject*> seen;
        for (std::uint32_t i = 0; i < RE::BIPED_OBJECTS::kEditorTotal; ++i) {
            auto root = biped->objects[i].partClone;
            if (!root || !seen.insert(root.get()).second || root->GetExtraData(kDone)) {
                continue;
            }
            const auto* body = BodyOf(a_actor);
            if (!body) {
                return fitted;
            }
            const auto tri = TriOf(root.get());
            const bool now = FitPart(root.get(), *body);
            root->AddExtraData(Tag(kDone, now && !tri.empty() ? std::string(kWas) + tri : now ? "yes" : "own"));
            fitted |= now;
        }
        return fitted;
    }

    bool Strip(RE::Actor* a_actor)
    {
        const auto& biped = a_actor ? a_actor->GetBiped(false) : RE::BSTSmartPointer<RE::BipedAnim>{};
        if (!biped) {
            return false;
        }
        bool stripped = false;
        for (std::uint32_t i = 0; i < RE::BIPED_OBJECTS::kEditorTotal; ++i) {
            auto root = biped->objects[i].partClone;
            const auto* note = root ? root->GetExtraData<RE::NiStringExtraData>(kDone) : nullptr;
            if (!note) {
                continue;
            }
            const std::string was = note->value ? note->value : "";
            if (const auto [holder, tri] = TriHolder(root.get()); holder && tri.starts_with(kOwn)) {
                stripped |= holder->RemoveExtraData(kTri);
                if (was.starts_with(kWas)) {
                    holder->AddExtraData(Tag(kTri, was.substr(kWas.size())));
                }
            }
            root->RemoveExtraData(kDone);
        }
        return stripped;
    }
}
