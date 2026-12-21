# Third-party software

ALMaSS is distributed under the BSD 3-Clause licence (see `LICENSE`). It includes, or links to, the
following software from other authors, each under its own licence.

## Included in `lib/`

| Library | Version | Used for | Licence | Licence text |
|---|---|---|---|---|
| [Eigen](https://eigen.tuxfamily.org) | 3.5.0 | matrices for the pesticide engine (`Dense`, `Sparse`) | MPL-2.0; a few files carry Apache-2.0, BSD or MINPACK notices | `lib/Eigen/COPYING.README`, `COPYING.MPL2`, `COPYING.APACHE`, `COPYING.BSD`, `COPYING.MINPACK` |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.92.6 WIP | graphical program (`almass_imgui`) | MIT | `lib/imgui/LICENSE.txt` |
| [ImPlot](https://github.com/epezent/implot) | 0.17 WIP | plots in the graphical program | MIT | header of `lib/implot/implot.h` |
| [nlohmann/json](https://github.com/nlohmann/json) | 3.11.3 | reading the JSON input files | MIT | header of `lib/nlohmann/json.hpp` |
| [stb_image, stb_image_write](https://github.com/nothings/stb) | 2.28, 1.16 | images in the graphical program | public domain or MIT, at your choice | end of each file in `lib/stb/` |

Eigen is used unmodified. Its source files are under MPL-2.0, which requires that they stay available
under that licence; it does not extend to the rest of ALMaSS.

## Linked libraries (not included)

| Library | Used for | Licence |
|---|---|---|
| [zlib](https://zlib.net) | reading gzip-compressed maps (`.lsb.gz`) | zlib licence |
| [SDL2](https://www.libsdl.org) | window and input of the graphical program on Linux and macOS | zlib licence |
| OpenMP runtime (GCC libgomp, LLVM libomp or the Visual C++ runtime) | parallel runs | that of the compiler's runtime library |

## Published methods implemented in ALMaSS code

These are written for ALMaSS from the published descriptions and carry no third-party code:

- Philox4x32-10 counter-based random numbers: Salmon, J. K., Moraes, M. A., Dror, R. O. and Shaw, D. E.
  (2011). Parallel random numbers: as easy as 1, 2, 3. SC11.
- xoshiro128++ random numbers: Blackman, D. and Vigna, S. (2021). Scrambled linear pseudorandom number
  generators. ACM Transactions on Mathematical Software 47(4). The authors' reference code is public domain.
- SplitMix64 mixing function (Steele, Lea and Flood 2014; public domain reference code).
- Sunrise and sunset times: NOAA solar calculator equations (NOAA Global Monitoring Laboratory, public domain).
