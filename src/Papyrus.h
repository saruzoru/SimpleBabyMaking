// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace SBM::Papyrus
{
    bool HasStatic(const char* a_class, const char* a_fn);
    bool CallStatic(const char* a_class, const char* a_fn, RE::BSScript::IFunctionArguments* a_args);

    bool AskStatic(const char* a_class, const char* a_fn, RE::BSScript::IFunctionArguments* a_args,
        std::function<void(const RE::BSScript::Variable&)> a_answer);

    using ObjectPtr = RE::BSTSmartPointer<RE::BSScript::Object>;
    ObjectPtr           Bound(RE::TESForm* a_form, const char* a_script);
    bool                HasProperty(const ObjectPtr& a_object, const char* a_name);
    bool                BoolProperty(const ObjectPtr& a_object, const char* a_name);
    bool                BoolVariable(const ObjectPtr& a_object, const char* a_name);
    int                 IntProperty(const ObjectPtr& a_object, const char* a_name);
    RE::TESObjectREFR*  RefProperty(const ObjectPtr& a_object, const char* a_name);
    RE::TESObjectREFR*  RefInArray(const ObjectPtr& a_object, const char* a_name, std::uint32_t a_index);
    int                 ParamCount(const ObjectPtr& a_object, const char* a_fn);

    RE::VMHandle HandleOf(RE::TESForm* a_form);
    bool CallMethod(RE::TESForm* a_form, const char* a_script, const char* a_fn, RE::BSScript::IFunctionArguments* a_args);
}
