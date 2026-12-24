// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Morphs.h"
#include "Papyrus.h"
#include "Settings.h"

#include <Windows.h>

namespace SBM::Morphs
{
    namespace
    {
        constexpr const char* kClass = "NiOverride";

        constexpr const char* kKey = "SimpleBabyMaking";

        bool                                          g_there{ false };
        bool                                          g_averaged{ false };
        std::atomic<std::uint32_t>                    g_session{ 0 };
        std::unordered_map<RE::FormID, std::uint32_t> g_newest;

        struct Job
        {
            RE::FormID            who{ 0 };
            std::uint32_t         number{ 0 };
            std::size_t           open{ 0 };
            bool                  check{ false };
            bool                  changed{ false };
            std::function<void()> done;
        };
        using JobPtr = std::shared_ptr<Job>;

        void Soon(std::function<void()> a_fn)
        {
            if (auto* tasks = SKSE::GetTaskInterface()) {
                tasks->AddTask([session = g_session.load(), fn = std::move(a_fn)]() {
                    if (session == g_session) {
                        fn();
                    }
                });
            }
        }

        RE::BSFixedString Text(const std::string& a_text) { return RE::BSFixedString(a_text.c_str()); }

        RE::TESObjectREFR* Ref(RE::Actor* a_actor) { return static_cast<RE::TESObjectREFR*>(a_actor); }

        RE::Actor* Who(const JobPtr& a_job)
        {
            const auto it = g_newest.find(a_job->who);
            return it != g_newest.end() && it->second == a_job->number ? RE::TESForm::LookupByID<RE::Actor>(a_job->who) : nullptr;
        }

        void Write(RE::Actor* a_actor, const std::string& a_name, float a_value)
        {
            Papyrus::CallStatic(kClass, "SetBodyMorph",
                RE::MakeFunctionArguments(Ref(a_actor), Text(a_name), RE::BSFixedString(kKey), static_cast<float>(a_value)));
        }

        void Delete(RE::Actor* a_actor, const std::string& a_name)
        {
            Papyrus::CallStatic(kClass, "ClearBodyMorph",
                RE::MakeFunctionArguments(Ref(a_actor), Text(a_name), RE::BSFixedString(kKey)));
        }

        using Keys = std::vector<std::string>;

        Keys Strings(const RE::BSScript::Variable& a_result)
        {
            Keys out;
            if (const auto array = a_result.IsLiteralArray() ? a_result.GetArray() : nullptr) {
                for (const auto& item : *array) {
                    if (item.IsString()) {
                        out.emplace_back(item.GetString());
                    }
                }
            }
            return out;
        }

        void AskKeys(RE::Actor* a_actor, const std::string& a_name, std::function<void(bool, Keys)> a_then)
        {
            const bool asked = Papyrus::AskStatic(kClass, "GetMorphKeys", RE::MakeFunctionArguments(Ref(a_actor), Text(a_name)),
                [a_then](const RE::BSScript::Variable& a_result) {
                    Keys       others = Strings(a_result);
                    const bool own = std::erase_if(others, [](const std::string& k) { return _stricmp(k.c_str(), kKey) == 0; }) > 0;
                    Soon([a_then, own, others]() { a_then(own, others); });
                });
            if (!asked) {
                a_then(true, {});
            }
        }

        void AskValue(RE::Actor* a_actor, const std::string& a_name, const std::string& a_key, std::function<void(float)> a_then)
        {
            const bool asked = Papyrus::AskStatic(kClass, "GetBodyMorph",
                RE::MakeFunctionArguments(Ref(a_actor), Text(a_name), Text(a_key)), [a_then](const RE::BSScript::Variable& a_result) {
                    const float value = a_result.IsFloat() ? a_result.GetFloat() : 0.0f;
                    Soon([a_then, value]() { a_then(value); });
                });
            if (!asked) {
                a_then(0.0f);
            }
        }

        void Finish(const JobPtr& a_job)
        {
            if (--a_job->open > 0) {
                return;
            }
            auto* actor = Who(a_job);
            if (!actor || !a_job->changed) {
                return;
            }
            Papyrus::AskStatic(kClass, "UpdateModelWeight", RE::MakeFunctionArguments(Ref(actor)),
                [done = a_job->done](const RE::BSScript::Variable&) {
                    if (done) {
                        Soon(done);
                    }
                });
        }

        void Store(const JobPtr& a_job, RE::Actor* a_actor, const std::string& a_name, float a_value, bool a_own)
        {
            if (!a_job->check || !a_own) {
                Write(a_actor, a_name, a_value);
                a_job->changed = true;
                Finish(a_job);
                return;
            }
            AskValue(a_actor, a_name, kKey, [=](float a_is) {
                if (auto* actor = Who(a_job)) {
                    if (std::abs(a_is - a_value) > 0.005f) {
                        SKSE::log::info("Morphs: '{}' of {:08X} is {:.2f} instead of {:.2f}, set again", a_name, a_job->who, a_is, a_value);
                        Write(actor, a_name, a_value);
                        a_job->changed = true;
                    }
                    Finish(a_job);
                }
            });
        }

        void Put(const JobPtr& a_job, RE::Actor* a_actor, const std::string& a_name, float a_value, bool a_old)
        {
            AskKeys(a_actor, a_name, [=](bool a_own, const Keys& a_others) {
                auto* actor = Who(a_job);
                if (!actor) {
                    return;
                }
                if (a_old && !a_own) {
                    Finish(a_job);
                    return;
                }
                if (a_value > 0.0f && g_averaged && !a_others.empty()) {
                    struct Sum
                    {
                        float       value{ 0.0f };
                        std::size_t open{ 0 };
                    };
                    const auto  sum = std::make_shared<Sum>(Sum{ 0.0f, a_others.size() });
                    const float count = static_cast<float>(a_others.size());
                    for (const auto& key : a_others) {
                        AskValue(actor, a_name, key, [=](float a_other) {
                            sum->value += a_other;
                            if (--sum->open == 0) {
                                if (auto* who = Who(a_job)) {
                                    Store(a_job, who, a_name, sum->value / count + a_value * (count + 1.0f), a_own);
                                }
                            }
                        });
                    }
                    return;
                }
                if (a_value > 0.0f || a_others.empty()) {
                    Store(a_job, actor, a_name, a_value, a_own);
                    return;
                }
                if (a_own) {
                    Delete(actor, a_name);
                    a_job->changed = true;
                }
                Finish(a_job);
            });
        }

        bool Same(const std::string& a_left, const std::string& a_right) { return _stricmp(a_left.c_str(), a_right.c_str()) == 0; }

        void Start(const JobPtr& a_job, RE::Actor* a_actor, float a_belly, float a_breast, const std::vector<std::string>& a_old)
        {
            struct Entry
            {
                std::string name;
                float       value{ 0.0f };
                bool        old{ false };
            };
            const auto&        s = GetSettings();
            std::vector<Entry> want;
            const auto         add = [&](const std::string& a_name, float a_value, bool a_gone) {
                if (!a_name.empty() && std::ranges::none_of(want, [&](const Entry& w) { return Same(w.name, a_name); })) {
                    want.push_back({ a_name, a_value > 0.001f ? a_value : 0.0f, a_gone });
                }
            };
            add(s.bellyMorph, a_belly, false);
            add(s.breastMorph, a_breast, false);
            for (const auto& name : a_old) {
                add(name, 0.0f, true);
            }
            a_job->open = want.size();
            for (const auto& w : want) {
                Put(a_job, a_actor, w.name, w.value, w.old);
            }
        }

        int Mode()
        {
            const wchar_t* name = REL::Module::IsVR() ? L"Data\\SKSE\\Plugins\\skeevr" : L"Data\\SKSE\\Plugins\\skee64";
            for (const auto* end : { L"_custom.ini", L".ini" }) {
                const auto mode = GetPrivateProfileIntW(L"General", L"iBodyMorphMode", -1, (std::wstring(name) + end).c_str());
                if (static_cast<int>(mode) >= 0) {
                    return static_cast<int>(mode);
                }
            }
            return 0;
        }
    }

    void OnDataLoaded()
    {
        g_there = Papyrus::HasStatic(kClass, "SetBodyMorph");
        if (!g_there) {
            SKSE::log::warn("RaceMenu not found: no belly");
            return;
        }
        const int mode = Mode();
        g_averaged = mode == 1;
        SKSE::log::info("RaceMenu: iBodyMorphMode {}", mode);
    }

    bool Available() { return g_there; }

    void Set(RE::Actor* a_actor, float a_belly, float a_breast, const std::vector<std::string>& a_old, std::function<void()> a_done)
    {
        if (!a_actor || !g_there) {
            return;
        }
        const auto job = std::make_shared<Job>();
        job->who = a_actor->GetFormID();
        job->number = ++g_newest[job->who];
        job->changed = true;
        job->done = std::move(a_done);
        Start(job, a_actor, a_belly, a_breast, a_old);
    }

    void Check(RE::Actor* a_actor, float a_belly, float a_breast)
    {
        if (!a_actor || !g_there) {
            return;
        }
        const auto job = std::make_shared<Job>();
        job->who = a_actor->GetFormID();
        job->number = g_newest[job->who];
        job->check = true;
        const Settings usual;
        Start(job, a_actor, a_belly, a_breast, { usual.bellyMorph, usual.breastMorph });
    }

    void Refresh(RE::Actor* a_actor)
    {
        if (a_actor && g_there) {
            Papyrus::CallStatic(kClass, "UpdateModelWeight", RE::MakeFunctionArguments(Ref(a_actor)));
        }
    }

    void Settle(RE::Actor* a_actor)
    {
        if (!a_actor || !g_there) {
            return;
        }
        const auto&    s = GetSettings();
        const Settings usual;
        Keys           names;
        for (const auto& name : { s.bellyMorph, s.breastMorph, usual.bellyMorph, usual.breastMorph }) {
            if (!name.empty() && std::ranges::none_of(names, [&](const auto& n) { return Same(n, name); })) {
                names.push_back(name);
            }
        }
        const auto job = std::make_shared<Job>();
        job->who = a_actor->GetFormID();
        job->number = g_newest[job->who];
        job->open = names.size();
        for (const auto& name : names) {
            AskKeys(a_actor, name, [job, name](bool a_own, const Keys& a_others) {
                auto* actor = Who(job);
                if (!actor) {
                    return;
                }
                if (!a_others.empty()) {
                    if (a_own) {
                        SKSE::log::info("Morphs: another mod moves '{}' of {:08X} now", name, job->who);
                        Delete(actor, name);
                        job->changed = true;
                    }
                    Finish(job);
                    return;
                }
                if (a_own) {
                    AskValue(actor, name, kKey, [=](float a_is) {
                        if (auto* who = Who(job)) {
                            if (std::abs(a_is) > 0.001f) {
                                SKSE::log::info("Morphs: '{}' of {:08X} was {:.2f} without a child, back to 0", name, job->who, a_is);
                                Write(who, name, 0.0f);
                                job->changed = true;
                            }
                            Finish(job);
                        }
                    });
                    return;
                }
                const bool asked = Papyrus::AskStatic(kClass, "HasBodyMorphName", RE::MakeFunctionArguments(Ref(actor), Text(name)),
                    [=](const RE::BSScript::Variable& a_result) {
                        const bool emptied = a_result.IsBool() && a_result.GetBool();
                        Soon([=]() {
                            if (auto* who = Who(job)) {
                                if (emptied) {
                                    SKSE::log::info("Morphs: '{}' of {:08X} had no entry left, mended", name, job->who);
                                    Write(who, name, 0.0f);
                                    job->changed = true;
                                }
                                Finish(job);
                            }
                        });
                    });
                if (!asked) {
                    Finish(job);
                }
            });
        }
    }

    void Everyone(std::function<void(const std::vector<RE::FormID>&)> a_done)
    {
        struct Round
        {
            std::vector<RE::FormID>                             people, own;
            std::size_t                                         next{ 0 };
            std::size_t                                         open{ 0 };
            std::function<void(const std::vector<RE::FormID>&)> done;

            static void Ask(const std::shared_ptr<Round>& r)
            {
                r->open = 1;
                for (int i = 0; i < 40 && r->next < r->people.size(); ++i) {
                    const auto who = r->people[r->next++];
                    auto*      actor = RE::TESForm::LookupByID<RE::Actor>(who);
                    if (!actor) {
                        continue;
                    }
                    ++r->open;
                    const bool asked = Papyrus::AskStatic(kClass, "HasBodyMorphKey",
                        RE::MakeFunctionArguments(Ref(actor), RE::BSFixedString(kKey)), [r, who](const RE::BSScript::Variable& a_result) {
                            const bool has = a_result.IsBool() && a_result.GetBool();
                            Soon([r, who, has]() {
                                if (has) {
                                    r->own.push_back(who);
                                }
                                Known(r);
                            });
                        });
                    if (!asked) {
                        --r->open;
                    }
                }
                Known(r);
            }

            static void Known(const std::shared_ptr<Round>& r)
            {
                if (--r->open > 0) {
                    return;
                }
                if (r->next < r->people.size()) {
                    Ask(r);
                    return;
                }
                SKSE::log::info("Morphs: {} of {} people in RaceMenu have an own entry", r->own.size(), r->people.size());
                r->done(r->own);
            }
        };
        const auto round = std::make_shared<Round>();
        round->done = std::move(a_done);
        const bool asked = g_there && Papyrus::HasStatic(kClass, "HasBodyMorphKey") &&
                           Papyrus::AskStatic(kClass, "GetMorphedReferences", RE::MakeFunctionArguments(), [round](const RE::BSScript::Variable& a_result) {
                               std::vector<RE::FormID> people;
                               if (const auto array = a_result.IsObjectArray() ? a_result.GetArray() : nullptr) {
                                   for (const auto& item : *array) {
                                       if (const auto* ref = item.IsObject() ? item.Unpack<RE::TESObjectREFR*>() : nullptr) {
                                           people.push_back(ref->GetFormID());
                                       }
                                   }
                               }
                               Soon([round, people]() {
                                   round->people = people;
                                   Round::Ask(round);
                               });
                           });
        if (!asked) {
            round->done({});
        }
    }

    void Forget(RE::Actor* a_actor, std::function<void()> a_done)
    {
        if (!a_actor || !g_there || !Papyrus::HasStatic(kClass, "GetMorphNames") || !Papyrus::HasStatic(kClass, "GetMorphKeys") ||
            !Papyrus::HasStatic(kClass, "ClearMorphs")) {
            a_done();
            return;
        }
        struct Entry
        {
            std::string name, key;
            float       value{ 0.0f };
        };
        struct Record
        {
            RE::FormID            who{ 0 };
            std::size_t           open{ 1 };
            std::size_t           own{ 0 };
            std::vector<Entry>    others;
            std::function<void()> done;
        };
        const auto rec = std::make_shared<Record>();
        rec->who = a_actor->GetFormID();
        rec->done = std::move(a_done);

        const auto read = [rec]() {
            if (--rec->open > 0) {
                return;
            }
            auto* actor = RE::TESForm::LookupByID<RE::Actor>(rec->who);
            if (!actor || !rec->own) {
                rec->done();
                return;
            }
            const bool sent = Papyrus::AskStatic(kClass, "ClearMorphs", RE::MakeFunctionArguments(Ref(actor)), [rec](const RE::BSScript::Variable&) {
                Soon([rec]() {
                    if (auto* who = RE::TESForm::LookupByID<RE::Actor>(rec->who)) {
                        for (const auto& e : rec->others) {
                            Papyrus::CallStatic(kClass, "SetBodyMorph",
                                RE::MakeFunctionArguments(Ref(who), Text(e.name), Text(e.key), static_cast<float>(e.value)));
                        }
                        SKSE::log::info("Morphs: {} entries of {:08X} removed, {} of other mods kept", rec->own, rec->who, rec->others.size());
                    }
                    rec->done();
                });
            });
            if (!sent) {
                rec->done();
            }
        };
        const bool asked = Papyrus::AskStatic(kClass, "GetMorphNames", RE::MakeFunctionArguments(Ref(a_actor)), [rec, read](const RE::BSScript::Variable& a_result) {
            Soon([rec, read, names = Strings(a_result)]() {
                auto* actor = RE::TESForm::LookupByID<RE::Actor>(rec->who);
                for (const auto& name : actor ? names : Keys{}) {
                    ++rec->open;
                    AskKeys(actor, name, [rec, read, name](bool a_own, const Keys& a_others) {
                        rec->own += a_own ? 1 : 0;
                        auto* who = RE::TESForm::LookupByID<RE::Actor>(rec->who);
                        for (const auto& key : who ? a_others : Keys{}) {
                            ++rec->open;
                            AskValue(who, name, key, [rec, read, name, key](float a_is) {
                                rec->others.push_back({ name, key, a_is });
                                read();
                            });
                        }
                        read();
                    });
                }
                read();
            });
        });
        if (!asked) {
            rec->done();
        }
    }

    void Reset()
    {
        ++g_session;
        g_newest.clear();
    }
}
