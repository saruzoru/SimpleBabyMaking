// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Papyrus.h"

namespace SBM::Papyrus
{
    namespace
    {
        RE::BSScript::Internal::VirtualMachine* VM() { return RE::BSScript::Internal::VirtualMachine::GetSingleton(); }

        class Answer final : public RE::BSScript::IStackCallbackFunctor
        {
        public:
            explicit Answer(std::function<void(const RE::BSScript::Variable&)> a_fn) : _fn(std::move(a_fn)) {}

            void operator()(RE::BSScript::Variable a_result) override { _fn(a_result); }
            void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

        private:
            std::function<void(const RE::BSScript::Variable&)> _fn;
        };
    }

    bool HasStatic(const char* a_class, const char* a_fn)
    {
        auto* vm = VM();
        const RE::BSFixedString script(a_class), fn(a_fn);
        if (!vm || !vm->TypeIsValid(script)) {
            return false;
        }
        RE::BSTSmartPointer<RE::BSScript::ObjectTypeInfo> type;
        if (!vm->GetScriptObjectType(script, type) || !type || !type->IsLinkedValid()) {
            return false;
        }
        const auto* it = type->GetGlobalFuncIter();
        for (std::uint32_t i = 0; it && i < type->GetNumGlobalFuncs(); ++i) {
            if (it[i].func && it[i].func->GetName() == fn) {
                return true;
            }
        }
        return false;
    }

    bool CallStatic(const char* a_class, const char* a_fn, RE::BSScript::IFunctionArguments* a_args)
    {
        if (!HasStatic(a_class, a_fn)) {
            delete a_args;
            return false;
        }
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
        return VM()->DispatchStaticCall(a_class, a_fn, a_args, cb);
    }

    bool AskStatic(const char* a_class, const char* a_fn, RE::BSScript::IFunctionArguments* a_args,
        std::function<void(const RE::BSScript::Variable&)> a_answer)
    {
        if (!HasStatic(a_class, a_fn)) {
            delete a_args;
            return false;
        }
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new Answer(std::move(a_answer)));
        return VM()->DispatchStaticCall(a_class, a_fn, a_args, cb);
    }

    RE::VMHandle HandleOf(RE::TESForm* a_form)
    {
        auto* vm = VM();
        auto* policy = vm && a_form ? vm->GetObjectHandlePolicy() : nullptr;
        return policy ? policy->GetHandleForObject(static_cast<RE::VMTypeID>(a_form->GetFormType()), a_form) : 0;
    }

    ObjectPtr Bound(RE::TESForm* a_form, const char* a_script)
    {
        ObjectPtr  obj;
        auto*      vm = VM();
        const auto handle = HandleOf(a_form);
        if (vm && handle) {
            vm->FindBoundObject(handle, a_script, obj);
        }
        return obj;
    }

    bool HasProperty(const ObjectPtr& a_object, const char* a_name)
    {
        return a_object && a_object->GetProperty(a_name);
    }

    bool BoolProperty(const ObjectPtr& a_object, const char* a_name)
    {
        const auto* var = a_object ? a_object->GetProperty(a_name) : nullptr;
        return var && var->IsBool() && var->GetBool();
    }

    bool BoolVariable(const ObjectPtr& a_object, const char* a_name)
    {
        const auto* var = a_object ? a_object->GetVariable(a_name) : nullptr;
        return var && var->IsBool() && var->GetBool();
    }

    int IntProperty(const ObjectPtr& a_object, const char* a_name)
    {
        const auto* var = a_object ? a_object->GetProperty(a_name) : nullptr;
        return var && var->IsInt() ? var->GetSInt() : 0;
    }

    RE::TESObjectREFR* RefProperty(const ObjectPtr& a_object, const char* a_name)
    {
        const auto* var = a_object ? a_object->GetProperty(a_name) : nullptr;
        return var && var->IsObject() ? var->Unpack<RE::TESObjectREFR*>() : nullptr;
    }

    RE::TESObjectREFR* RefInArray(const ObjectPtr& a_object, const char* a_name, std::uint32_t a_index)
    {
        const auto* var = a_object ? a_object->GetProperty(a_name) : nullptr;
        const auto  array = var && var->IsObjectArray() ? var->GetArray() : nullptr;
        if (!array || a_index >= array->size()) {
            return nullptr;
        }
        const auto& item = (*array)[a_index];
        return item.IsObject() ? item.Unpack<RE::TESObjectREFR*>() : nullptr;
    }

    int ParamCount(const ObjectPtr& a_object, const char* a_fn)
    {
        const RE::BSFixedString fn(a_fn);
        const auto*             type = a_object ? a_object->GetTypeInfo() : nullptr;
        const auto*             it = type ? type->GetMemberFuncIter() : nullptr;
        for (std::uint32_t i = 0; it && i < type->GetNumMemberFuncs(); ++i) {
            if (it[i].func && it[i].func->GetName() == fn) {
                return static_cast<int>(it[i].func->GetParamCount());
            }
        }
        return -1;
    }

    bool CallMethod(RE::TESForm* a_form, const char* a_script, const char* a_fn, RE::BSScript::IFunctionArguments* a_args)
    {
        auto* vm = VM();
        const auto handle = HandleOf(a_form);
        if (!vm || !handle) {
            delete a_args;
            return false;
        }
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
        return vm->DispatchMethodCall(handle, a_script, a_fn, a_args, cb);
    }
}
