# Changes to libjamesdsp in this fork

`subtree/Main` is the DSP library of [JamesDSPManager](https://github.com/james34602/JamesDSPManager),
as JDSP4Linux carries it. This fork changes five of its files:

- `jdspController.c`
  - The scratch memory of a block has room for the internal block when that one is longer than the
    block of the device (sample rates below 44.1 kHz), and starts zeroed. One function allocates it
    in the three places that did.
  - `JamesDSPFree` destroys the mutex after its last use, not before.
  - With `JD_SINGLE_STAGE_CONVOLUTION` defined (this fork defines it) the convolver does all its work
    on the calling thread, so the audio thread never waits on a worker of normal priority.
  - Two includes are skipped on Windows.
- `generalDSP/TwoStageFFTConvolver.c`, `generalDSP/digitalFilters.c`: `inline` functions without an
  external definition are `static inline`, so they link with any compiler and optimization level.
- `generalDSP/spectralInterpolatorFloat.c`: the last pass of a loop read one element past the end of
  an array.
- `Effects/eel2/cpthread.c`: a missing `return` in the Windows shim of `pthread_detach`.

The effects themselves are untouched. The bass and clarity enhancers of this fork are not part of
the library: they live in `engine/src/Enhance.cpp`.
