#pragma once

namespace ParticleAllocationBurst
{
    struct State
    {
        bool active = false;
        bool full = false;
    };

    inline State& Get()
    {
        static State state;
        return state;
    }

    class Scope
    {
    public:
        explicit Scope(bool active = true) : previousActive(Get().active) { Get() = { active, false }; }
        ~Scope() { Get() = { previousActive, false }; }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        bool previousActive;
    };

    inline bool IsFull() { return Get().active && Get().full; }
    inline void MarkFull() { Get().full = Get().active; }
    inline void Invalidate() { Get().full = false; }
}
