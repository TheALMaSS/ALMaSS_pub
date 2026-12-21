cmake_minimum_required (VERSION 3.10)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_INCLUDE_CURRENT_DIR ON) 

message("CMAKE VERSION = ${CMAKE_VERSION}")

if (UNIX AND NOT APPLE)
    set(LINUX TRUE)
endif ()

if (NOT EXISTS ${CMAKE_BINARY_DIR}/CMakeCache.txt)
  if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "" FORCE)
    message("CMAKE_BUILD_TYPE not set, defaulting to ${CMAKE_BUILD_TYPE}")
  endif()
endif()

message("CMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}")

project (almass)

# OpenMP is required: the sources include omp.h and use OpenMP locks.
# Apple Clang comes without an OpenMP library. Homebrew's (brew install libomp) is outside the default search paths,
# so look it up here; set OpenMP_ROOT to use another copy.
if (POLICY CMP0074)
  cmake_policy(SET CMP0074 NEW) # find_package uses <PackageName>_ROOT
endif()
if (CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND NOT OpenMP_ROOT AND NOT DEFINED ENV{OpenMP_ROOT})
  find_program(BREW_EXECUTABLE brew)
  if (BREW_EXECUTABLE)
    execute_process(COMMAND ${BREW_EXECUTABLE} --prefix libomp
      OUTPUT_VARIABLE OpenMP_ROOT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  endif()
endif()
find_package(OpenMP QUIET)
if (NOT OpenMP_CXX_FOUND)
  if (APPLE)
    message(FATAL_ERROR "OpenMP not found. With Apple Clang: brew install libomp (or set OpenMP_ROOT to its folder). "
      "Or build with Homebrew GCC, see README.md.")
  else()
    message(FATAL_ERROR "OpenMP not found. ALMaSS needs a C++17 compiler with OpenMP, for example GCC.")
  endif()
endif()

# zlib enables reading/writing gzip compressed .lsb maps (~50x smaller).
# Optional: without it ALMaSS still reads uncompressed maps exactly as before.
find_package(ZLIB QUIET)
if (ZLIB_FOUND)
  message("zlib found - compressed .lsb map support enabled")
  add_definitions(-DALMASS_USE_ZLIB=1)
else()
  message("zlib NOT found - .lsb maps must be uncompressed")
endif()

include_directories(./lib) 

add_definitions(-D_CRT_SECURE_NO_WARNINGS=1)
add_definitions(-D_CRT_NONSTDC_NO_WARNINGS=1)
add_definitions(-DEIGEN_USE_OPENMP)

set(COMMON_SOURCES
  Collembola/Collembola.cpp
  Collembola/Collembola_Population_Manager.cpp
  Collembola/CollembolaPreyLink.cpp
  BatchALMaSS/AOR_Probe.cpp 
  BatchALMaSS/BinaryMapBase.cpp 
  BatchALMaSS/CurveClasses.cpp 
  BatchALMaSS/MovementMap.cpp 
  BatchALMaSS/PopulationManager.cpp 
  BatchALMaSS/PositionMap.cpp 
  BatchALMaSS/ALMaSS_Random.cpp
  Beetles/Beetle_BaseClasses.cpp
  Beetles/Bembidion_All.cpp
  Beetles/Beetle_toletov.cpp
  Hare/Hare_All.cpp
  Hare/Hare_toletov.cpp
  Hare/HareForagenPeg.cpp 
  Hare/Hare_THare.cpp 
  Landscape/Calendar.cpp 
  Landscape/Configurator.cpp 
  Landscape/CropManager.cpp
  Landscape/GenericCrop.cpp
  Landscape/Elements.cpp
  Landscape/SludgeChemTable.cpp
  Landscape/VegetationModifiers.cpp
  Landscape/Farm.cpp 
  Landscape/FarmFuncs.cpp 
  Landscape/Hedgebanks.cpp 
  Landscape/Landscape.cpp 
  Landscape/Map_cfg.cpp 
  Landscape/MapErrorMsg.cpp 
  Landscape/Misc.cpp 
  BatchALMaSS/PesticideToxicity.cpp 
  Landscape/Plants.cpp 
  Landscape/FlowerResource.cpp
  Landscape/FlowerProbe.cpp
  Landscape/BBCHPhenology.cpp
  Landscape/Rastermap.cpp 
  Landscape/SolarTimes.cpp
  Landscape/Weather.cpp
  Osmia/Osmia.cpp
  Osmia/Osmia_Population_Manager.cpp 
  People/Farmers/Farmer.cpp
  People/Farmers/SocialNetworks.cpp
  RodenticideModelling/Rodenticide.cpp 
  RodenticideModelling/RodenticidePredators.cpp 
  Skylark/SkylarkConfigs.cpp 
  Skylark/skylarks_all.cpp
  Skylark/skylarks_toletov.cpp
  Spiders/Spider_BaseClasses.cpp
  Spiders/Spider_toletov.cpp
  Spiders/Erigone.cpp 
  Spiders/Erigone_Population_Manager.cpp
  SubPopulation/SubPopulation.cpp
  SubPopulation/SubPopulation_Population_Manager.cpp
  Vole/GeneticMaterial.cpp 
  Vole/Predators.cpp 
  Vole/Vole_all.cpp 
  Vole/VolePopulationManager.cpp 
  Vole/Vole_toletoc.cpp
  Landscape/pesticide.cpp
  Landscape/PesticideEngineCPU.cpp

  BatchALMaSS/CrashHandler.cpp
  BatchALMaSS/RunSetup.cpp
)

set(COMMON_HEADERS 
  ALMaSSDefines.h
  Collembola/Collembola.h
  Collembola/Collembola_Population_Manager.h
  Collembola/CollembolaPreyLink.h
  BatchALMaSS/AOR_Probe.h 
  BatchALMaSS/BinaryMapBase.h 
  BatchALMaSS/CurveClasses.h  
  BatchALMaSS/MovementMap.h 
  BatchALMaSS/PopulationManager.h 
  BatchALMaSS/PositionMap.h 
  BatchALMaSS/ALMaSS_Random.h 
  BatchALMaSS/ALMaSS_Setup.h 
  Beetles/Beetle_BaseClasses.h
  Beetles/Bembidion_All.h
  Beetles/Beetle_toletov.h
  Hare/Hare_All.h 
  Hare/Hare_toletov.h
  Landscape/Calendar.h 
  Landscape/Configurator.h 
  Landscape/CropManager.h
  Landscape/GenericCrop.h
  Landscape/Elements.h
  Landscape/SludgeChemTable.h
  Landscape/VegetationModifiers.h
  Landscape/Farm.h 
  Landscape/Landscape.h 
  Landscape/LandscapeFarmingEnums.h
  Landscape/Map_cfg.h 
  Landscape/MapErrorMsg.h 
  Landscape/Misc.h 
  BatchALMaSS/PesticideToxicity.h 
  Landscape/Plants.h 
  Landscape/FlowerResource.h 
  Landscape/FlowerProbe.h
  Landscape/Rastermap.h 
  Landscape/SolarTimes.h
  Landscape/Weather.h
  Osmia/Osmia.h 
  Osmia/Osmia_Population_Manager.h 
  People/Farmers/Farmer.h
  People/Farmers/SocialNetworks.h
  RodenticideModelling/Rodenticide.h 
  RodenticideModelling/RodenticidePredators.h 
  Skylark/skylarks_all.h
  Skylark/skylarks_toletov.h
  Spiders/Spider_BaseClasses.h
  Spiders/Spider_toletov.h
  Spiders/Erigone.h 
  Spiders/Erigone_Population_Manager.h 
  SubPopulation/Cohort.h
  SubPopulation/SubPopulation.h
  SubPopulation/SubPopulation_Population_Manager.h
  Vole/GeneticMaterial.h 
  Vole/Predators.h 
  Vole/vole_all.h 
  Vole/VolePopulationManager.h
  Vole/Vole_toletoc.h

  Landscape/pesticide.h
  Landscape/PesticideEngineCPU.h

  BatchALMaSS/CrashHandler.h
  BatchALMaSS/RunSetup.h
)
 
set(CL_SOURCES 
  BatchALMaSS/ALMaSS_CmdLine.cpp 
) 
 
# Group the sources by folder in IDEs such as Visual Studio.
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${COMMON_SOURCES} ${COMMON_HEADERS} ${CL_SOURCES})

# Command-line program; the graphical program (almass_imgui) is defined in imgui_poc/CMakeLists.txt.
if (WIN32)
  add_executable (almass_cmd ${COMMON_SOURCES} ${CL_SOURCES} ${COMMON_HEADERS})
elseif (LINUX)  
  add_executable (almass_cmd ${COMMON_SOURCES} ${CL_SOURCES} ${COMMON_HEADERS})
  # -rdynamic lets the crash handler (BatchALMaSS/CrashHandler.cpp) name functions in its stack traces
  target_link_libraries(almass_cmd -rdynamic)
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS_DEBUG} -ldl -pthread")
elseif (APPLE)
  add_executable (almass_cmd ${COMMON_SOURCES} ${CL_SOURCES} ${COMMON_HEADERS})
endif ()

# zlib for gzip compressed .lsb maps (all platforms)
if (ZLIB_FOUND)
  target_link_libraries(almass_cmd ZLIB::ZLIB)
endif()

# Graphical program (Dear ImGui): Win32/DirectX 11 on Windows, SDL2/OpenGL on Linux and macOS.
# On Linux and macOS it is skipped automatically when SDL2 or OpenGL is not found.
include(imgui_poc/CMakeLists.txt)

#openmp
if(OpenMP_CXX_FOUND)
  message("Found OpenMP, will parallelize")
  if (WIN32)
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /openmp /DOMP_DEBUG")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /openmp")
  elseif (LINUX)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -fopenmp" )
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -fopenmp" )
  elseif (APPLE AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    # Apple Clang rejects a plain -fopenmp; it gets its flags from OpenMP::OpenMP_CXX, linked to both programs
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -fopenmp" )
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -fopenmp" )
  endif()

  target_link_libraries(almass_cmd OpenMP::OpenMP_CXX)
endif()

# enables address sanitizer in code
if(CMAKE_ASAN)
    if(LINUX)
        set(RUNTIME_FLAGS "${RUNTIME_FLAGS} -D_ASAN_ENABLED -fsanitize=address")
    else()
        set(RUNTIME_FLAGS "${RUNTIME_FLAGS} /D_ASAN_ENABLED /fsanitize=address")
    endif()
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    set(COMMON_FLAGS "${RUNTIME_FLAGS} /D_HAS_STD_BYTE=0 /MT /EHsc /DCOMPILER_CL /arch:AVX2")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} ${COMMON_FLAGS} /Zi /Oy- /Ob0 /Od /D_DEBUG /MDd")
    set(CMAKE_EXE_LINKER_FLAGS_DEBUG "${CMAKE_EXE_LINKER_FLAGS_DEBUG} /link /DEBUG:FULL")
    # /Zi + /DEBUG write a .pdb next to the program so crash reports show source lines; /OPT:REF /OPT:ICF keep the
    # release program the same as without /DEBUG
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} ${COMMON_FLAGS} /D_HAS_STD_BYTE=0 /Ob2 /O2 /GL /D_NDEBUG /Zi") 
    set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /link /LTCG /DEBUG /OPT:REF /OPT:ICF")
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # using GCC -> enable all the warnings/errors etc in debug 
    set(COMMON_FLAGS "${RUNTIME_FLAGS} -D_HAS_STD_BYTE=0 -DLINUX -DCOMPILER_GCC -g")
    # AVX only exists on x86; Apple Silicon (arm64) GCC rejects -mavx
    if (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i[3-6]86")
        set(COMMON_FLAGS "${COMMON_FLAGS} -mavx -mavx2")
    endif()
    set(CMAKE_CXX_FLAGS_DEBUGWARN "${CMAKE_CXX_FLAGS_DEBUG}  -W -Wall -Wextra -Wno-unused-parameter -Wno-comment -DBZ_DEBUG")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} ${COMMON_FLAGS} -O0 -D_DEBUG")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} ${COMMON_FLAGS} -O3 -D_NDEBUG -D_HAS_STD_BYTE=0")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS_DEBUG} -ldl -rdynamic -pthread")
    #set(CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO "${CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO} -ldl -rdynamic -pthread -fno-omit-frame-pointer -fsanitize=address -static-libasan")
    set(CMAKE_EXE_LINKER_FLAGS_DEBUGWARN
            "-Wl,--warn-unresolved-symbols,--warn-once" CACHE STRING
            "Flags used for linking binaries during maintainer builds."
            FORCE)
    set(CMAKE_C_FLAGS_DEBUGWARN "-Wall -pedantic" CACHE STRING
            "Flags used by the C compiler during maintainer builds."
            FORCE)
    set(CMAKE_EXE_LINKER_FLAGS_DEBUGWARN
            "-Wl,--warn-unresolved-symbols,--warn-once" CACHE STRING
            "Flags used for linking binaries during maintainer builds."
            FORCE)
    set(CMAKE_SHARED_LINKER_FLAGS_DEBUGWARN
            "-Wl,--warn-unresolved-symbols,--warn-once" CACHE STRING
            "Flags used by the shared libraries linker during maintainer builds."
            FORCE)
endif()

if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  # using Clang -> enable all the warnings/errors etc in debug mode
    set(CMAKE_CXX_FLAGS_DEBUGWARN "${CMAKE_CXX_FLAGS_DEBUG}  -W -Wall -Wextra -Wno-comment -Wno-unused-parameter -stdlib=libstdc++ -v ")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --stdlib=libstdc++ -v")
endif()

mark_as_advanced(
        CMAKE_CXX_FLAGS_DEBUGWARN
        CMAKE_C_FLAGS_DEBUGWARN
        CMAKE_EXE_LINKER_FLAGS_DEBUGWARN
        CMAKE_SHARED_LINKER_FLAGS_DEBUGWARN)

set(CMAKE_BUILD_TYPE "${CMAKE_BUILD_TYPE}" CACHE STRING
        "Choose the type of build, options are: None Debug Release RelWithDebInfo MinSizeRel Debugwarn."
        FORCE)
