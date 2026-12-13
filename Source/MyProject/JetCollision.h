#pragma once
#include <algorithm>
#include "JetMath.h"

namespace JetCollision
{
    struct Plane { JetMath::V3 N; float D; };

    // Clip a swept probe against outward-facing planes in mesh-local metres.
    template<class Hull>
    bool Sweep(const Hull& Faces, JetMath::V3 A, JetMath::V3 B, float Radius, float& Best)
    {
        float Enter = 0, Exit = Best;
        for (const Plane& P : Faces)
        {
            const float Start = P.N.Dot(A) - P.D - Radius;
            const float End = P.N.Dot(B) - P.D - Radius;
            if (Start > 0 && End > 0) return false;
            if (Start > 0) Enter = std::max(Enter, Start / (Start - End));
            else if (End > 0) Exit = std::min(Exit, Start / (Start - End));
            if (Enter > Exit) return false;
        }
        if (Enter >= Best) return false;
        Best = Enter;
        return true;
    }
}
