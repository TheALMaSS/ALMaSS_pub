// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#pragma once
/**
 * \file CrashHandler.h
 * \brief Writes a crash report with a stack trace when ALMaSS stops unexpectedly (Windows, Linux and macOS).
 *
 * Call CrashHandler_Install() once near the start of main(), after the OpenMP thread count has been set.
 * If the program then crashes (invalid memory access, stack overflow, abort(), failed assert, ...):
 *  - a report is written to crash/almass-crash-job<SLURM_JOB_ID>-<pid>-<start time>.bt
 *    (the job part is left out when not running under Slurm),
 *  - on Windows a small minidump (.dmp, opens in Visual Studio or WinDbg) is written next to it,
 *  - the stack trace is also printed to stderr, so it appears in the Slurm log,
 *  - the program then ends with the original signal or exception, so the shell and Slurm report the crash as usual.
 *
 * Function names and source lines need debug information in the build (-g on Linux/macOS, a .pdb on Windows).
 * On Linux the lines are looked up with addr2line, on macOS with atos (both ship with the compiler tools).
 *
 * This builds on the crash handler of the former core/ platform layer written by Bjarke.
 */

void CrashHandler_Install(int argc, char** argv);
