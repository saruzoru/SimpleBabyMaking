// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "OStimBridge.h"
#include "Core.h"
#include "OStimAPI.h"

#include <Windows.h>

namespace SBM::OStimBridge
{
    namespace
    {
        OStim::ThreadInterface*                 g_threads = nullptr;
        OstimNG_API::Thread::IThreadInterface*  g_threadApi = nullptr;
        std::atomic<bool>                       g_ready{ false };

        std::mutex                                     g_sceneMutex;
        std::unordered_map<std::string, std::filesystem::path> g_scenePaths;
        std::unordered_map<std::string, bool>          g_sceneVaginal;

        std::string Lower(std::string s)
        {
            std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }

        void IndexScenes()
        {
            try {
                std::error_code ec;
                const std::filesystem::path root = "Data/SKSE/Plugins/OStim/scenes";
                std::size_t n = 0;
                for (auto it = std::filesystem::recursive_directory_iterator(root, ec);
                     !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
                    if (it->is_regular_file(ec) && _wcsicmp(it->path().extension().c_str(), L".json") == 0) {
                        const auto id = it->path().stem().u8string();
                        std::lock_guard lock(g_sceneMutex);
                        g_scenePaths[Lower(std::string(id.begin(), id.end()))] = it->path();
                        ++n;
                    }
                }
                SKSE::log::info("OStim scenes indexed: {}", n);
            } catch (const std::exception& e) {
                SKSE::log::warn("OStim scenes: the index is incomplete ({})", e.what());
            }
        }

        bool SceneIsVaginal(const std::string& a_id, bool& a_known)
        {
            const std::string id = Lower(a_id);
            std::lock_guard lock(g_sceneMutex);
            if (auto it = g_sceneVaginal.find(id); it != g_sceneVaginal.end()) {
                a_known = true;
                return it->second;
            }
            auto pit = g_scenePaths.find(id);
            if (pit == g_scenePaths.end()) {
                a_known = false;
                return false;
            }
            std::ifstream f(pit->second, std::ios::binary);
            std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            const bool v = Lower(text).find("\"vaginalsex\"") != std::string::npos;
            g_sceneVaginal[id] = v;
            a_known = true;
            return v;
        }

        std::vector<RE::FormID> ActorsOf(OStim::Thread* a_thread)
        {
            std::vector<RE::FormID> out;
            const auto n = a_thread->getActorCount();
            for (std::uint32_t i = 0; i < n && i < 16; ++i) {
                auto* ta = a_thread->getActor(i);
                auto* actor = ta ? static_cast<RE::Actor*>(ta->getGameActor()) : nullptr;
                if (actor) {
                    out.push_back(actor->GetFormID());
                }
            }
            return out;
        }

        class StartListener final : public OStim::ThreadEventListener
        {
        public:
            void listen(OStim::Thread* a_thread) override
            {
                if (!a_thread || !a_thread->isPlayerThread()) {
                    return;
                }
                const auto id = a_thread->getThreadID();
                auto actors = ActorsOf(a_thread);
                SKSE::GetTaskInterface()->AddTask([id, actors = std::move(actors)]() mutable { Core::OnOStimStart(id, std::move(actors)); });
            }
        } g_start;

        class StopListener final : public OStim::ThreadEventListener
        {
        public:
            void listen(OStim::Thread* a_thread) override
            {
                if (!a_thread) {
                    return;
                }
                const auto id = a_thread->getThreadID();
                SKSE::GetTaskInterface()->AddTask([id]() { Core::OnOStimStop(id); });
            }
        } g_stop;

        class ClimaxListener final : public OStim::ThreadActorEventListener
        {
        public:
            void listen(OStim::Thread* a_thread, OStim::ThreadActor* a_actor) override
            {
                if (!a_thread || !a_actor || !a_thread->isPlayerThread()) {
                    return;
                }
                auto* climaxer = static_cast<RE::Actor*>(a_actor->getGameActor());
                if (!climaxer) {
                    return;
                }
                const auto id = a_thread->getThreadID();
                auto actors = ActorsOf(a_thread);
                std::string scene;
                if (g_threadApi) {
                    if (const char* s = g_threadApi->GetCurrentSceneID(static_cast<std::uint32_t>(id))) {
                        scene = s;
                    }
                }
                bool known = false;
                bool vaginal = !scene.empty() && SceneIsVaginal(scene, known);
                if (!known) {
                    vaginal = true;
                }
                SKSE::log::info("OStim climax: thread {}, actor {:08X}, scene '{}' vaginal {}{}", id, climaxer->GetFormID(),
                    scene, vaginal, known ? "" : " (scene not found, filter not applied)");
                const auto who = climaxer->GetFormID();
                SKSE::GetTaskInterface()->AddTask([id, who, actors = std::move(actors), vaginal]() mutable {
                    Core::OnOStimClimax(id, who, std::move(actors), vaginal);
                });
            }
        } g_climax;
    }

    void Install()
    {
        const HMODULE ostim = GetModuleHandleW(L"OStim.dll");
        if (!ostim) {
            SKSE::log::info("OStim.dll not loaded: OStim conception off");
            return;
        }
        using RequestMap = OStim::InterfaceMap* (*)();
        auto requestMap = reinterpret_cast<RequestMap>(GetProcAddress(ostim, "requestInterfaceMap"));
        auto* map = requestMap ? requestMap() : nullptr;
        if (!map) {
            SKSE::log::warn("OStim has no requestInterfaceMap export (too old?): OStim conception off");
            return;
        }
        g_threads = static_cast<OStim::ThreadInterface*>(map->queryInterface(OStim::ThreadInterface::NAME));
        if (!g_threads) {
            SKSE::log::warn("OStim thread interface not found: OStim conception off");
            return;
        }
        SKSE::log::info("OStim thread interface version {}", g_threads->getVersion());
        g_threads->registerThreadStartListener(&g_start);
        g_threads->registerClimaxListener(&g_climax);
        g_threads->registerThreadStopListener(&g_stop);
        g_ready = true;

        if (auto request = reinterpret_cast<OstimNG_API::Thread::RequestFn>(GetProcAddress(ostim, "RequestPluginAPI_Thread"))) {
            g_threadApi = request(OstimNG_API::Thread::InterfaceVersion::V1, "SimpleBabyMaking", REL::Version{ 1, 0, 0, 0 });
        }
        SKSE::log::info("OStim listeners registered; scene id API {}", g_threadApi ? "found" : "missing (vaginal filter off)");
        std::thread(IndexScenes).detach();
    }

    std::string StatusText()
    {
        if (!g_ready) {
            return "not connected";
        }
        std::lock_guard lock(g_sceneMutex);
        return fmt::format("connected, {} scenes indexed", g_scenePaths.size());
    }
}
