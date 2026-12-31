#pragma once
#include <cstring>
#include <cstddef>
namespace JointTailHistory {
// Callers cap count at MaxTails-1, as in the original history loop.
// memmove preserves overlapping history, including triangle corner ordering.
template<std::size_t Rows,std::size_t Points,std::size_t Components>
inline void Shift(float (&tails)[Rows][Points][Components],int count){
    if(count>0)std::memmove(tails[1],tails[0],static_cast<std::size_t>(count)*sizeof(tails[0]));
}
}
