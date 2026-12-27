/* The longer steps as a DLL for view_stride.py. */
#include "stride.h"
__declspec(dllexport) void stride(Mat *all, int count, const StrideBones *b, const float *forward, float longer, float calmer, Stride *s, float seconds) {
    stride_apply(all, count, b, (Vec){forward[0], forward[1], forward[2]}, longer, calmer, s, seconds);
}
