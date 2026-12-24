// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Dialogs.h"
#include "Papyrus.h"

namespace SBM::Dialogs
{
    namespace
    {
        std::atomic<std::uint32_t>       g_epoch{ 1 };
        bool                             g_hasTextMenu{ false };
        std::function<void(std::string)> g_textDone;
        std::string                      g_textInitial;
        RE::BSTSmartPointer<RE::IMessageBoxCallback> g_naming;

        void Task(std::function<void()> a_fn)
        {
            if (auto* t = SKSE::GetTaskInterface()) {
                t->AddTask(std::move(a_fn));
            }
        }

        class Callback final : public RE::IMessageBoxCallback
        {
        public:
            Callback(std::function<void(int)> a_done, std::uint32_t a_epoch) : done(std::move(a_done)), epoch(a_epoch) {}

            void Run(std::uint8_t a_button) override
            {
                Task([fn = done, e = epoch, b = static_cast<int>(a_button), source = RE::BSTSmartPointer<RE::IMessageBoxCallback>(this)]() {
                    if (e == g_epoch && g_naming.get() == source.get()) {
                        g_naming.reset();
                    }
                    if (fn && e == g_epoch) {
                        fn(b);
                    }
                });
            }

        private:
            std::function<void(int)> done;
            std::uint32_t            epoch;
        };

        void FinishText(std::string a_text)
        {
            if (g_textDone) {
                SKSE::log::info("Text field: '{}'", a_text);
                auto fn = std::move(g_textDone);
                g_textDone = nullptr;
                fn(std::move(a_text));
            }
        }

        class ModEvents final : public RE::BSTEventSink<SKSE::ModCallbackEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event,
                RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const std::string_view name = a_event->eventName.c_str();
                const auto             epoch = g_epoch.load();
                if (name == "UITextEntryMenu_LoadMenu") {
                    Task([epoch]() {
                        if (epoch == g_epoch && g_textDone) {
                            if (auto* ui = RE::UI::GetSingleton()) {
                                if (auto menu = ui->GetMenu("CustomMenu"); menu && menu->uiMovie) {
                                    RE::GFxValue arg(g_textInitial.c_str());
                                    menu->uiMovie->Invoke("_root.textEntry.setTextEntryMenuText", nullptr, &arg, 1);
                                }
                            }
                        }
                    });
                } else if (name == "UITextEntryMenu_TextChanged") {
                    Task([epoch, text = std::string(a_event->strArg.c_str())]() {
                        if (epoch == g_epoch) {
                            FinishText(text);
                        }
                    });
                } else if (name == "UITextEntryMenu_CloseMenu") {
                    Task([epoch]() {
                        Task([epoch]() {
                            if (epoch == g_epoch) {
                                FinishText({});
                            }
                        });
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        } g_modEvents;
    }

    void Install()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();

        const auto* file = dh ? dh->LookupModByName("UIExtensions.esp") : nullptr;
        g_hasTextMenu = file && file->compileIndex != 0xFF && Papyrus::HasStatic("UI", "OpenCustomMenu") &&
                        RE::BSResourceNiBinaryStream("interface\\textentrymenu.swf").good();
        if (auto* source = SKSE::GetModCallbackEventSource()) {
            source->AddEventSink(&g_modEvents);
        } else {
            g_hasTextMenu = false;
        }
        SKSE::log::info("Text field for names: {}", g_hasTextMenu ? "UIExtensions" : "none (suggested names only)");
    }

    bool Message(const std::string& a_text, const std::vector<std::string>& a_buttons, std::function<void(int)> a_done, bool a_naming)
    {
        auto* data = RE::UIMessageDataFactory::Create<RE::MessageBoxData>();
        if (!data) {
            SKSE::log::error("Message box could not be created");
            return false;
        }
        data->bodyText = a_text.c_str();
        for (const auto& b : a_buttons) {
            data->buttonText.push_back(b.c_str());
        }
        data->warningType = 25;
        data->cancelButtonIndex = -1;
        data->callback = RE::BSTSmartPointer<RE::IMessageBoxCallback>(new Callback(std::move(a_done), g_epoch));
        data->menuDepth = 4;
        data->buttonPressOffset = 0;
        data->useHtml = false;
        data->verticalButtons = a_buttons.size() > 3;
        data->isCancellable = false;
        if (a_naming) {
            g_naming = data->callback;
        }
        RE::MessageBoxMenu::QueueMessage(data);
        return true;
    }

    bool CanType() { return g_hasTextMenu; }

    bool AskText(const std::string& a_initial, std::function<void(std::string)> a_done)
    {
        if (!g_hasTextMenu || g_textDone) {
            return false;
        }
        g_textInitial = a_initial;
        g_textDone = std::move(a_done);
        Papyrus::CallStatic("UI", "OpenCustomMenu",
            RE::MakeFunctionArguments(RE::BSFixedString("textentrymenu"), static_cast<std::int32_t>(0)));
        return true;
    }

    void DropText() { g_textDone = nullptr; }

    void Reset()
    {
        ++g_epoch;
        g_naming.reset();
        g_textDone = nullptr;
    }

    void OnPreLoad()
    {
        auto naming = std::move(g_naming);
        Reset();

        if (!naming || REL::Module::IsVR()) {
            return;
        }
        auto* ui = RE::UI::GetSingleton();
        auto* messages = RE::UIMessageQueue::GetSingleton();
        if (!ui || !messages) {
            return;
        }
        auto menu = ui->GetMenu<RE::MessageBoxMenu>();
        if (!menu || !menu->OnStack() || !menu->GetRuntimeData().isPopulated) {
            return;
        }
        RE::BSSpinLockGuard guard{ RE::MessageBoxMenu::GetQueueLock() };
        auto* current = RE::MessageBoxMenu::GetCurrentMessageBoxData();
        if (!current || current->callback.get() != naming.get()) {
            return;
        }
        RE::MessageBoxMenu::RemoveMessageFromQueue(current);
        SKSE::log::info("Dismissed the naming question before loading");
        if (!RE::MessageBoxMenu::GetCurrentMessageBoxData()) {
            messages->AddMessage(RE::MessageBoxMenu::MENU_NAME.data(), RE::UI_MESSAGE_TYPE::kHide, nullptr);
        }
    }
}
