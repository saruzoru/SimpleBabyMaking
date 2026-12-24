// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru
// OStim plugin interface declarations adapted from VersuchDrei/OStimNG (GPL-3.0).

#pragma once

#include <cstdint>

namespace OStim
{
    class Node;
    class FurnitureType;

    class PluginInterface
    {
    public:
        PluginInterface() {}
        virtual ~PluginInterface() {}
        virtual std::uint32_t getVersion() = 0;
    };

    class InterfaceMap
    {
    public:
        virtual PluginInterface* queryInterface(const char* name) = 0;
        virtual bool             addInterface(const char* name, PluginInterface* pluginInterface) = 0;
        virtual PluginInterface* removeInterface(const char* name) = 0;
    };

    class ThreadActor
    {
    public:
        virtual void* getGameActor() = 0;
    };

    class ThreadActorVisitor
    {
    public:
        virtual bool visit(ThreadActor* actor) = 0;
    };

    class Thread
    {
    public:
        virtual std::int32_t  getThreadID() = 0;
        virtual bool          isPlayerThread() = 0;
        virtual std::uint32_t getActorCount() = 0;
        virtual ThreadActor*  getActor(std::uint32_t position) = 0;
        virtual void          forEachThreadActor(ThreadActorVisitor* visitor) = 0;
        virtual Node*         getCurrentNode() = 0;
    };

    class ThreadEventListener
    {
    public:
        virtual void listen(Thread* thread) = 0;
    };

    class ThreadActorEventListener
    {
    public:
        virtual void listen(Thread* thread, ThreadActor* actor) = 0;
    };

    class ThreadBuilder;

    class ThreadInterface : public PluginInterface
    {
    public:
        inline static const char* NAME = "Threads";

        virtual Thread* getThread(std::int32_t threadID) = 0;
        virtual void    registerThreadStartListener(ThreadEventListener* listener) = 0;
        virtual void    registerSpeedChangedListener(ThreadEventListener* listener) = 0;
        virtual void    registerNodeChangedListener(ThreadEventListener* listener) = 0;
        virtual void    registerClimaxListener(ThreadActorEventListener* listener) = 0;
        virtual void    registerThreadStopListener(ThreadEventListener* listener) = 0;
    };
}

namespace OstimNG_API::Thread
{
    enum class InterfaceVersion : std::uint8_t
    {
        V1,
        V2
    };

    class IThreadInterface
    {
    public:
        virtual std::uint32_t GetPlayerThreadID() noexcept = 0;
        virtual bool          IsThreadValid(std::uint32_t threadID) noexcept = 0;
        virtual const char*   GetCurrentSceneID(std::uint32_t threadID) noexcept = 0;
    };

    using RequestFn = IThreadInterface* (*)(InterfaceVersion, const char*, REL::Version);
}
