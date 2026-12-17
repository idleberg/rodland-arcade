# Release is the default build

`CMakeLists.txt` sets `CMAKE_BUILD_TYPE` to Release when none is given, for single-config generators, so `mise run play` and `mise run test` build optimised. An explicit `-DCMAKE_BUILD_TYPE=Debug` still wins. Release adds `-DNDEBUG`, so every test file `#undef`s it before `<assert.h>`, and the checks still run.

Setting the build type only in `mise.toml` was rejected: a plain `cmake -B build` would still build unoptimised, and the choice would live away from the build it describes.
