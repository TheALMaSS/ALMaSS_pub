<h1>ALMaSS</h1>

ALMaSS (Animal, Landscape and Man Simulation System) simulates animal populations in agricultural landscapes.
The build makes two programs from the same sources:

* `almass_cmd`: runs a simulation from the command line, for batch runs
* `almass_imgui`: graphical interface to watch a running simulation (optional)

<h2>Building</h2>

You need:

* CMake 3.10 or newer
* a C++17 compiler with OpenMP (required)
* zlib (optional, needed to read compressed `.lsb.gz` landscape maps)
* SDL2 and OpenGL (optional, only for `almass_imgui`; not needed on Windows)

Run the commands below from the top folder of the repository. The programs are written to `build/` (on Windows to
`build\Release\`).

<h3>Linux (Debian and Ubuntu)</h3>

```sh
sudo apt-get install build-essential cmake zlib1g-dev libsdl2-dev libgl1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
```

On other distributions, install the same packages under their local names. On a computing cluster you can leave out SDL2
and OpenGL: `almass_imgui` is then skipped and only `almass_cmd` is built.

<h3>macOS</h3>

Install the command line tools (`xcode-select --install`) and [Homebrew](https://brew.sh), then choose a compiler.

With Homebrew GCC:

```sh
brew install cmake gcc sdl2
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc-16 -DCMAKE_CXX_COMPILER=g++-16
cmake --build build --parallel 4
```

Replace 16 with the version Homebrew installed (`brew list --versions gcc`). Give the compiler names: plain `gcc` and
`g++` are Apple Clang on macOS.

With Apple Clang, which has no OpenMP library of its own:

```sh
brew install cmake libomp sdl2
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
```

CMake finds Homebrew's libomp by itself. If yours is somewhere else, add `-DOpenMP_ROOT=/path/to/libomp`.

<h3>Windows (Visual Studio Community)</h3>

ALMaSS builds with Microsoft Visual C++, using its own OpenMP. On Windows `almass_imgui` draws with Win32 and
DirectX 11 instead of SDL2 and OpenGL, so it needs nothing else. The build was tested on Windows 11 with Visual Studio
2026 (version 18.10.2).

1. Install [Visual Studio Community](https://visualstudio.microsoft.com/vs/community/) (free) with the workload
   **Desktop development with C++**. It brings the compiler, CMake and the Windows SDK. Install
   [Git for Windows](https://git-scm.com/download/win) if Git is not installed yet.
2. Open **Developer PowerShell for VS** from the Start menu and install zlib with vcpkg:

   ```powershell
   git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
   C:\vcpkg\bootstrap-vcpkg.bat
   C:\vcpkg\vcpkg install zlib:x64-windows-static
   ```

   The static zlib matches the static C++ runtime that ALMaSS is built with, so no DLL has to be copied.
3. In the same window, from the top folder of the repository:

   ```powershell
   cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static
   cmake --build build --config Release --parallel 4
   ```

   CMake should report `zlib found` and `Found OpenMP`. The programs are `build\Release\almass_cmd.exe` and
   `build\Release\almass_imgui.exe`. They are compiled for processors with AVX2 (most processors from 2015 on).

You can instead open the repository folder in Visual Studio (File > Open > Folder), which reads the CMake files; give
the vcpkg toolchain and triplet above as CMake variables in its CMake settings, and choose a Release configuration.

To change compiler, delete the `build` folder first or use another folder name.

Use the same build for all runs you want to compare, such as a scenario and its baseline. Different compilers round
slightly differently, so the same seed can give small differences, for example a few farm events on other days.

<h2>Running</h2>

Start the program in the run folder, the folder with the input files, and give it a configuration file:

```sh
cd /path/to/run_folder
/path/to/ALMaSS/build/almass_cmd my_run.cfg
```

On Windows (PowerShell): `C:\path\to\ALMaSS\build\Release\almass_cmd.exe my_run.cfg`.

Without a file name, ALMaSS uses `TIALMaSSConfig.cfg` in the current folder. `almass_imgui` starts the same way. Warnings
and errors are written to `ErrorFile.txt` in the run folder. ALMaSS uses all processor cores unless the environment
variable `OMP_NUM_THREADS` is set.

Three species also read a file from the run folder and stop at start-up when it is missing:

* Field vole: `GeneticFrequencies.txt`
* Brown hare: `Hare_GrowthALMaSS_Input.txt`
* Osmia bicornis: `OsmiaNestsByHabitat.txt` (another name can be set with `OSMIA_NESTBYLEDATAFILE`)

<h2>Example inputs</h2>

The ALMaSS working directory (https://github.com/TheALMaSS/ALMaSS_working_dir) is a ready run folder with inputs for a
Danish example landscape and one configuration file per species in its `configs/` folder. Its README explains how to run
them, what each run writes and which settings to change.

<h2>Pesticides</h2>

Farm management plans name the pesticide products that are applied. When the pesticide fate engine is switched on
(`PEST_ENABLE_PESTICIDE_ENGINE true`), ALMaSS reads three JSON files from the folder `JSON_CAGS_PATH`: the products
(`JSON_PRODUCTS_FILENAME`), their active ingredients (`JSON_ACTIVE_INGREDIENTS_FILENAME`) and the environmental cumulative
assessment groups, eCAGs (`JSON_CAGS_FILENAME`), which group active ingredients with similar fate and toxicity. Each
product application is turned into doses of its eCAGs, which the engine then follows in soil, plants, pollen and nectar.
The working directory holds a Danish set of these files and an *Osmia bicornis* configuration that uses them.

In this release only the *Osmia bicornis* model responds to the residues that the engine follows. With the engine on, a
spray is recorded as a product treatment and handed to the engine, and the simple effects of the spray event that apply
with the engine off are not applied: the fixed mortality of *Bembidion lampros* and *Erigone atra* after an insecticide,
and the reduction of field insects and of weeds. Switching the engine on for another species therefore removes the
effect of sprays instead of adding exposure; ALMaSS writes a warning to the error file in that case. The residue
responses of the other models are compile-time options in `ALMaSSDefines.h` and are off in this release.

<h2>Authors and citation</h2>

Authors: Christopher John Topping, who started ALMaSS, and Xiaodong Duan, Social-Ecological Systems Simulation Centre,
Department of Agroecology, Aarhus University, Denmark.

Contributors to version 1.0: Elżbieta Ziółkowska (landscape generation and flower resource model), Geoffrey Brian
Groom (landscape generation), Luna Kondrup Marcussen (crop modelling), Elena Fini (crop and flower resource models),
Trine Poulsen, Bjarke Damsgaard Eriksen and Liyan Xie (pesticide modelling), all at Aarhus University, and Florian
Schunck (Osnabrück University, Germany; BufferGUTS toxicity for *Osmia bicornis*). The species models build on the
work of the authors of their model papers, and earlier contributors are named in the source files.

If you use ALMaSS, please cite: Duan, X., Topping, C.J. ALMaSS 1.0: an open multi-species agent-based simulation
system for agricultural landscapes. SoftwareX (submitted). `CITATION.cff` gives the citation in machine-readable form.

Version 1.0.0 is archived on Zenodo: code https://doi.org/10.5281/zenodo.25606412, inputs
https://doi.org/10.5281/zenodo.25606429.

<h2>Licence</h2>

ALMaSS is distributed under the BSD 3-Clause licence (`LICENSE`). The libraries it includes in `lib/`
(Eigen, Dear ImGui, ImPlot, nlohmann/json, stb) and the libraries it links to keep their own licences;
see `THIRD_PARTY_NOTICES.md`.
