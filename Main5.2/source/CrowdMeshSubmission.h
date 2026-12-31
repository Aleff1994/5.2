#pragma once

namespace CrowdMeshSubmission
{
    inline bool& Active()
    {
        static bool active = false;
        return active;
    }

    inline unsigned& RenderPass()
    {
        static unsigned renderPass = 0;
        return renderPass;
    }

    class Scope
    {
    public:
        explicit Scope(bool enabled) : previous(Active())
        {
            Active() = enabled;
            if (enabled) ++RenderPass();
        }

        ~Scope()
        {
            Active() = previous;
        }

        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        const bool previous;
    };
}
