// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
/**
 * \file CrashHandler.cpp
 * \brief Crash report with a stack trace for Windows, Linux and macOS. See CrashHandler.h for how it is used.
 *
 * The file has three parts:
 *  1. the shared part: report file names, Slurm job id, start time;
 *  2. Windows: an unhandled-exception filter that writes the report, a minidump and a DbgHelp stack trace;
 *  3. Linux and macOS: a signal handler that writes the report with backtrace(), then resolves function names and
 *     source lines with addr2line (Linux) or atos (macOS). The few differences between the two are marked.
 *
 * The handler only does work when a crash happens; installing it takes well under a millisecond.
 */

#include "CrashHandler.h"

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#if defined(_OPENMP)
#include <omp.h>
#endif

// AddressSanitizer builds report crashes themselves, with more detail, so the handler stays out of the way there.
#if defined(__SANITIZE_ADDRESS__)
#define CRASHHANDLER_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define CRASHHANDLER_ASAN 1
#endif
#endif

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#include <csignal>
#pragma comment(lib, "dbghelp.lib")
#else
#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <link.h>
#include <ucontext.h>
#endif
#endif

namespace {

//------------------------------------------------------------------------------
// 1. Shared part
//------------------------------------------------------------------------------

const char* const kCrashFolder = "crash";
const int kMaxFrames = 128;

char g_reportPath[512];   ///< crash/almass-crash-job<id>-<pid>-<time>.bt
char g_dumpPath[512];     ///< the same name with .dmp (Windows minidump)
char g_exePath[1024];     ///< full path of the running executable
char g_jobId[64];         ///< SLURM_JOB_ID, or empty when not running under Slurm
char g_startTime[32];     ///< "2026-10-08 14:22:33"
unsigned long g_pid = 0;
std::atomic<int> g_crashing{ 0 };  ///< set by the first thread that crashes; it alone writes the report

/** \brief Copies text into a fixed-size buffer, always terminated. */
void CopyText(char* destination, size_t size, const char* source)
{
	size_t i = 0;
	for (; source && source[i] != '\0' && i + 1 < size; ++i) destination[i] = source[i];
	destination[i] = '\0';
}

/** \brief Keeps only letters, digits and '_' from the Slurm job id, so it is safe in a file name. */
void SetJobId(const char* value)
{
	size_t n = 0;
	for (size_t i = 0; value && value[i] != '\0' && n + 1 < sizeof(g_jobId); ++i) {
		const char c = value[i];
		if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') g_jobId[n++] = c;
	}
	g_jobId[n] = '\0';
}

/** \brief Works out the report file names from the job id, process id and start time. */
void BuildReportPaths()
{
	const std::time_t now = std::time(nullptr);
	std::tm local{};
#if defined(_WIN32)
	localtime_s(&local, &now);
#else
	localtime_r(&now, &local);
#endif
	std::strftime(g_startTime, sizeof(g_startTime), "%Y-%m-%d %H:%M:%S", &local);
	char stamp[32];
	std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);

	char base[400];
	if (g_jobId[0] != '\0')
		std::snprintf(base, sizeof(base), "%s/almass-crash-job%s-%lu-%s", kCrashFolder, g_jobId, g_pid, stamp);
	else
		std::snprintf(base, sizeof(base), "%s/almass-crash-%lu-%s", kCrashFolder, g_pid, stamp);
	std::snprintf(g_reportPath, sizeof(g_reportPath), "%s.bt", base);
	std::snprintf(g_dumpPath, sizeof(g_dumpPath), "%s.dmp", base);
}

/** \brief Returns the part of a path after the last '/' or '\'. */
const char* FileName(const char* path)
{
	const char* name = path;
	for (const char* p = path; p && *p != '\0'; ++p)
		if (*p == '/' || *p == '\\') name = p + 1;
	return name;
}

#if defined(_WIN32)

//------------------------------------------------------------------------------
// 2. Windows
//------------------------------------------------------------------------------

const DWORD kAbortException = 0xE0000A01;             ///< raised by OnAbortSignal / OnPureCall
const DWORD kInvalidParameterException = 0xE0000A02;  ///< raised by OnInvalidParameter
const DWORD kCppException = 0xE06D7363;               ///< code MSVC uses for C++ exceptions

HANDLE g_reportFile = INVALID_HANDLE_VALUE;

/** \brief Everything the report thread needs to know about the crashed thread. */
struct CrashContext {
	EXCEPTION_POINTERS* exception;
	HANDLE thread;
	DWORD threadId;
	int ompThread;
	int ompThreads;
};

const char* ExceptionDescription(DWORD code)
{
	switch (code) {
	case EXCEPTION_ACCESS_VIOLATION:         return "EXCEPTION_ACCESS_VIOLATION (invalid memory access)";
	case EXCEPTION_STACK_OVERFLOW:           return "EXCEPTION_STACK_OVERFLOW (stack overflow, e.g. very deep recursion)";
	case EXCEPTION_INT_DIVIDE_BY_ZERO:       return "EXCEPTION_INT_DIVIDE_BY_ZERO (integer division by zero)";
	case EXCEPTION_INT_OVERFLOW:             return "EXCEPTION_INT_OVERFLOW (integer overflow)";
	case EXCEPTION_ILLEGAL_INSTRUCTION:      return "EXCEPTION_ILLEGAL_INSTRUCTION (illegal instruction)";
	case EXCEPTION_PRIV_INSTRUCTION:         return "EXCEPTION_PRIV_INSTRUCTION (privileged instruction)";
	case EXCEPTION_IN_PAGE_ERROR:            return "EXCEPTION_IN_PAGE_ERROR (memory page could not be loaded)";
	case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:    return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED (array index out of range)";
	case EXCEPTION_DATATYPE_MISALIGNMENT:    return "EXCEPTION_DATATYPE_MISALIGNMENT (misaligned memory access)";
	case EXCEPTION_FLT_DIVIDE_BY_ZERO:       return "EXCEPTION_FLT_DIVIDE_BY_ZERO (floating-point division by zero)";
	case EXCEPTION_FLT_INVALID_OPERATION:    return "EXCEPTION_FLT_INVALID_OPERATION (invalid floating-point operation)";
	case EXCEPTION_FLT_OVERFLOW:             return "EXCEPTION_FLT_OVERFLOW (floating-point overflow)";
	case kCppException:                      return "unhandled C++ exception";
	case kAbortException:                    return "abort() was called, e.g. a failed assert or an uncaught exception";
	case kInvalidParameterException:         return "invalid parameter passed to a C runtime function";
	default:                                 return "unknown exception";
	}
}

void WriteText(const char* text)
{
	if (g_reportFile != INVALID_HANDLE_VALUE) {
		DWORD written = 0;
		WriteFile(g_reportFile, text, (DWORD)std::strlen(text), &written, nullptr);
	}
	std::fputs(text, stderr);
}

void WriteFormat(const char* format, ...)
{
	char buffer[2048];
	va_list args;
	va_start(args, format);
	std::vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	WriteText(buffer);
}

void WriteHeader(const CrashContext& crash)
{
	const EXCEPTION_RECORD* record = crash.exception->ExceptionRecord;
	WriteText("\n=== ALMaSS crash report ===\n");
	WriteFormat("Exception    : 0x%08lX %s\n", (unsigned long)record->ExceptionCode, ExceptionDescription(record->ExceptionCode));
	if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2) {
		const ULONG_PTR kind = record->ExceptionInformation[0];
		const char* action = kind == 0 ? "reading" : (kind == 1 ? "writing" : "executing");
		WriteFormat("Address      : 0x%llx (%s)\n", (unsigned long long)record->ExceptionInformation[1], action);
	}
	WriteFormat("Code address : 0x%llx\n", (unsigned long long)(uintptr_t)record->ExceptionAddress);
	if (g_jobId[0] != '\0') WriteFormat("Process      : pid %lu, Slurm job %s\n", g_pid, g_jobId);
	else WriteFormat("Process      : pid %lu\n", g_pid);
	if (crash.ompThreads > 1) WriteFormat("Thread       : OpenMP thread %d of %d (thread id %lu)\n", crash.ompThread, crash.ompThreads, (unsigned long)crash.threadId);
	else WriteFormat("Thread       : thread id %lu\n", (unsigned long)crash.threadId);
	WriteFormat("Started      : %s\n", g_startTime);
	WriteFormat("Executable   : %s\n", g_exePath);
	WriteFormat("Report       : %s\n", g_reportPath);
}

/** \brief Writes a small minidump (thread stacks and registers, no heap) that opens in Visual Studio or WinDbg. */
void WriteMinidump(const CrashContext& crash)
{
	HANDLE file = CreateFileA(g_dumpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) {
		WriteText("Minidump     : could not be created\n");
		return;
	}
	MINIDUMP_EXCEPTION_INFORMATION info{};
	info.ThreadId = crash.threadId;
	info.ExceptionPointers = crash.exception;
	info.ClientPointers = FALSE;
	const MINIDUMP_TYPE type = (MINIDUMP_TYPE)(MiniDumpNormal | MiniDumpWithThreadInfo);
	const BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, type, &info, nullptr, nullptr);
	CloseHandle(file);
	WriteFormat("Minidump     : %s\n", ok ? g_dumpPath : "could not be written");
}

void WriteStackTrace(const CrashContext& crash)
{
	HANDLE process = GetCurrentProcess();
	SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS);
	const bool symbols = SymInitialize(process, nullptr, TRUE) != FALSE;

	CONTEXT context = *crash.exception->ContextRecord;  // StackWalk64 changes the context, so walk a copy
	STACKFRAME64 frame{};
	DWORD machine;
#if defined(_M_X64)
	machine = IMAGE_FILE_MACHINE_AMD64;
	frame.AddrPC.Offset = context.Rip;
	frame.AddrFrame.Offset = context.Rbp;
	frame.AddrStack.Offset = context.Rsp;
#elif defined(_M_ARM64)
	machine = IMAGE_FILE_MACHINE_ARM64;
	frame.AddrPC.Offset = context.Pc;
	frame.AddrFrame.Offset = context.Fp;
	frame.AddrStack.Offset = context.Sp;
#else
	machine = IMAGE_FILE_MACHINE_I386;
	frame.AddrPC.Offset = context.Eip;
	frame.AddrFrame.Offset = context.Ebp;
	frame.AddrStack.Offset = context.Esp;
#endif
	frame.AddrPC.Mode = AddrModeFlat;
	frame.AddrFrame.Mode = AddrModeFlat;
	frame.AddrStack.Mode = AddrModeFlat;

	WriteText("\nStack trace (innermost first):\n");
	for (int i = 0; i < kMaxFrames; ++i) {
		if (!StackWalk64(machine, process, crash.thread, &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
			break;
		const DWORD64 pc = frame.AddrPC.Offset;
		if (pc == 0) break;
		const DWORD64 lookup = i > 0 ? pc - 1 : pc;  // return addresses point just after the call

		char module[MAX_PATH] = "?";
		HMODULE handle = nullptr;
		if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(uintptr_t)pc, &handle))
			GetModuleFileNameA(handle, module, sizeof(module));

		alignas(SYMBOL_INFO) char symbolBuffer[sizeof(SYMBOL_INFO) + 512];
		SYMBOL_INFO* symbol = (SYMBOL_INFO*)symbolBuffer;
		std::memset(symbolBuffer, 0, sizeof(symbolBuffer));
		symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
		symbol->MaxNameLen = 511;
		DWORD64 displacement = 0;
		const bool hasName = symbols && SymFromAddr(process, lookup, &displacement, symbol);

		IMAGEHLP_LINE64 line{};
		line.SizeOfStruct = sizeof(line);
		DWORD lineDisplacement = 0;
		const bool hasLine = symbols && SymGetLineFromAddr64(process, lookup, &lineDisplacement, &line);

		if (hasName && hasLine)
			WriteFormat("  #%-2d %s at %s:%lu\n", i, symbol->Name, FileName(line.FileName), (unsigned long)line.LineNumber);
		else if (hasName)
			WriteFormat("  #%-2d %s+0x%llx (%s)\n", i, symbol->Name, (unsigned long long)displacement, FileName(module));
		else
			WriteFormat("  #%-2d 0x%llx (%s)\n", i, (unsigned long long)pc, FileName(module));
	}
	if (!symbols) WriteText("  (function names unavailable: DbgHelp could not load the symbols)\n");
	if (symbols) SymCleanup(process);
}

DWORD WINAPI WriteReportThread(LPVOID parameter)
{
	const CrashContext& crash = *(const CrashContext*)parameter;
	CreateDirectoryA(kCrashFolder, nullptr);
	g_reportFile = CreateFileA(g_reportPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	WriteHeader(crash);
	WriteMinidump(crash);
	WriteStackTrace(crash);
	WriteText("=== end of crash report ===\n");
	std::fflush(stderr);
	if (g_reportFile != INVALID_HANDLE_VALUE) CloseHandle(g_reportFile);
	return 0;
}

LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS* exception)
{
	if (g_crashing.exchange(1) != 0) {
		Sleep(INFINITE);  // another thread is already writing the report; the process ends when it is done
	}
	CrashContext crash{};
	crash.exception = exception;
	crash.threadId = GetCurrentThreadId();
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &crash.thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
#if defined(_OPENMP)
	crash.ompThread = omp_get_thread_num();
	crash.ompThreads = omp_get_num_threads();
#endif
	// The report is written from a new thread: it has a fresh stack, which matters after a stack overflow, and the
	// minidump then shows the crashed thread exactly as it was.
	HANDLE worker = CreateThread(nullptr, 1 << 20, WriteReportThread, &crash, 0, nullptr);
	if (worker) {
		WaitForSingleObject(worker, 120000);
		CloseHandle(worker);
	}
	else {
		WriteReportThread(&crash);
	}
	return EXCEPTION_EXECUTE_HANDLER;  // ends the process with the original exception code
}

void OnAbortSignal(int)
{
	RaiseException(kAbortException, EXCEPTION_NONCONTINUABLE, 0, nullptr);
}

void __cdecl OnPureCall()
{
	RaiseException(kAbortException, EXCEPTION_NONCONTINUABLE, 0, nullptr);
}

void __cdecl OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t)
{
	RaiseException(kInvalidParameterException, EXCEPTION_NONCONTINUABLE, 0, nullptr);
}

/** \brief Keeps some stack in reserve so the handler can still run after a stack overflow (per thread). */
void ReserveStackForHandler()
{
	ULONG reserve = 64 * 1024;
	SetThreadStackGuarantee(&reserve);
}

#else

//------------------------------------------------------------------------------
// 3. Linux and macOS
//------------------------------------------------------------------------------

const size_t kAltStackSize = 256 * 1024;
const unsigned kReadableTraceTimeoutSeconds = 60;

struct SignalInfo {
	int number;
	const char* name;
	const char* description;
};

const SignalInfo kSignals[] = {
	{ SIGSEGV, "SIGSEGV", "invalid memory access" },
	{ SIGBUS,  "SIGBUS",  "bus error, e.g. misaligned or unavailable memory" },
	{ SIGILL,  "SIGILL",  "illegal instruction" },
	{ SIGFPE,  "SIGFPE",  "arithmetic error, e.g. integer division by zero" },
	{ SIGABRT, "SIGABRT", "abort() was called, e.g. a failed assert or an uncaught exception" },
};

const void* g_exeBase = nullptr;   ///< load address of the executable, to recognise its frames
int g_reportFd = -1;
int g_signal = 0;
thread_local bool t_inHandler = false;

/// The readable trace: one entry per frame, filled in after the crash (not async-signal-safe).
struct ReadableFrame {
	const char* module;    ///< file the code belongs to (executable or shared library)
	const void* base;      ///< load address of that file
	uintptr_t lookup;      ///< address to look up with addr2line / atos
	char text[1024];       ///< "function at file:line", possibly followed by "inlined into" lines
};
ReadableFrame g_frames[kMaxFrames];

// --- async-signal-safe output (used before the readable trace) ----------------

void WriteFd(int fd, const char* text)
{
	if (fd < 0 || !text) return;
	size_t length = std::strlen(text);
	while (length > 0) {
		const ssize_t written = write(fd, text, length);
		if (written <= 0) return;
		text += written;
		length -= (size_t)written;
	}
}

void WriteBoth(const char* text)
{
	WriteFd(g_reportFd, text);
	WriteFd(STDERR_FILENO, text);
}

/** \brief Formats an unsigned number without printf, which is not safe inside a signal handler. */
const char* FormatNumber(char* out, unsigned long long value, unsigned base)
{
	char digits[32];
	int n = 0;
	do {
		const unsigned digit = (unsigned)(value % base);
		digits[n++] = (char)(digit < 10 ? '0' + digit : 'a' + digit - 10);
		value /= base;
	} while (value != 0 && n < 30);
	int i = 0;
	if (base == 16) { out[i++] = '0'; out[i++] = 'x'; }
	while (n > 0) out[i++] = digits[--n];
	out[i] = '\0';
	return out;
}

const SignalInfo* FindSignal(int number)
{
	for (const SignalInfo& s : kSignals)
		if (s.number == number) return &s;
	return nullptr;
}

void WriteHeader(int sig, const siginfo_t* info)
{
	char number[40];
	const SignalInfo* known = FindSignal(sig);
	WriteBoth("\n=== ALMaSS crash report ===\n");
	WriteBoth("Signal       : ");
	WriteBoth(known ? known->name : FormatNumber(number, (unsigned)sig, 10));
	WriteBoth(" (");
	WriteBoth(known ? known->description : "unknown signal");
	WriteBoth(")\n");
	// A signal sent from outside (e.g. kill -SEGV <pid>) has no faulting address; say where it came from instead.
	const bool sentFromOutside = info && info->si_code <= 0 && (unsigned long)info->si_pid != g_pid;
	if (sentFromOutside) {
		WriteBoth("Sent by      : process ");
		WriteBoth(FormatNumber(number, (unsigned long long)info->si_pid, 10));
		WriteBoth(" (not an error inside ALMaSS)\n");
	}
	else if (info && (sig == SIGSEGV || sig == SIGBUS)) {
		WriteBoth("Address      : ");
		WriteBoth(FormatNumber(number, (unsigned long long)(uintptr_t)info->si_addr, 16));
		WriteBoth("\n");
	}
	else if (info && (sig == SIGILL || sig == SIGFPE)) {
		WriteBoth("Code address : ");
		WriteBoth(FormatNumber(number, (unsigned long long)(uintptr_t)info->si_addr, 16));
		WriteBoth("\n");
	}
	WriteBoth("Process      : pid ");
	WriteBoth(FormatNumber(number, g_pid, 10));
	if (g_jobId[0] != '\0') {
		WriteBoth(", Slurm job ");
		WriteBoth(g_jobId);
	}
	WriteBoth("\n");
#if defined(_OPENMP)
	const int ompThreads = omp_get_num_threads();
	if (ompThreads > 1) {
		WriteBoth("Thread       : OpenMP thread ");
		WriteBoth(FormatNumber(number, (unsigned)omp_get_thread_num(), 10));
		WriteBoth(" of ");
		WriteBoth(FormatNumber(number, (unsigned)ompThreads, 10));
		WriteBoth("\n");
	}
#endif
	WriteBoth("Started      : ");
	WriteBoth(g_startTime);
	WriteBoth("\nExecutable   : ");
	WriteBoth(g_exePath);
	WriteBoth("\nReport       : ");
	WriteBoth(g_reportPath);
	WriteBoth("\n");
}

/** \brief Restores the default action and raises the signal again, so the program ends as it would without the handler. */
[[noreturn]] void EndWithSignal(int sig)
{
	struct sigaction defaultAction{};
	defaultAction.sa_handler = SIG_DFL;
	sigemptyset(&defaultAction.sa_mask);
	sigaction(sig, &defaultAction, nullptr);
	sigset_t unblock;
	sigemptyset(&unblock);
	sigaddset(&unblock, sig);
	pthread_sigmask(SIG_UNBLOCK, &unblock, nullptr);
	raise(sig);
	_exit(128 + sig);
}

void OnReadableTraceTimeout(int)
{
	WriteBoth("\n(the readable stack trace took too long and was stopped; the raw stack above is complete)\n");
	EndWithSignal(g_signal);
}

/** \brief Index of the frame where the program was interrupted; the frames before it belong to the handler itself. */
int FirstInterruptedFrame(void* const* frames, int count, void* context)
{
	uintptr_t pc = 0;
#if defined(__linux__) && defined(__x86_64__)
	pc = (uintptr_t)((ucontext_t*)context)->uc_mcontext.gregs[REG_RIP];
#elif defined(__linux__) && defined(__aarch64__)
	pc = (uintptr_t)((ucontext_t*)context)->uc_mcontext.pc;
#else
	(void)context;
#endif
	for (int i = 0; pc != 0 && i < count; ++i)
		if ((uintptr_t)frames[i] == pc) return i;
	return count > 2 ? 2 : 0;  // the handler itself and the signal trampoline
}

// --- readable trace (after the safe part; may allocate) ----------------------

/** \brief Removes the directory from "path/file.cpp:123" and drops a trailing " (discriminator N)". */
void ShortenLocation(char* text)
{
	char* discriminator = std::strstr(text, " (discriminator");
	if (discriminator) *discriminator = '\0';
	char* at = std::strstr(text, " at ");
	if (!at) return;
	char* location = at + 4;
	const char* name = FileName(location);
	if (name != location) std::memmove(location, name, std::strlen(name) + 1);
}

/** \brief Fills in the frames of one module with a single addr2line / atos call. */
void LookUpModule(int count, int firstOfModule)
{
	const char* module = g_frames[firstOfModule].module;
	if (std::strchr(module, '\'')) return;  // keep the shell command simple and safe

	char command[8192];
	int length;
#if defined(__APPLE__)
	length = std::snprintf(command, sizeof(command), "atos -o '%s' -l 0x%llx", module, (unsigned long long)(uintptr_t)g_frames[firstOfModule].base);
#else
	length = std::snprintf(command, sizeof(command), "addr2line -C -f -i -p -a -e '%s'", module);
#endif
	int indices[kMaxFrames];
	int n = 0;
	for (int i = firstOfModule; i < count && length < (int)sizeof(command) - 64; ++i) {
		if (g_frames[i].module != module) continue;
		indices[n++] = i;
		length += std::snprintf(command + length, sizeof(command) - length, " 0x%llx", (unsigned long long)g_frames[i].lookup);
	}
	std::snprintf(command + length, sizeof(command) - length, " 2>/dev/null");

	FILE* pipe = popen(command, "r");
	if (!pipe) return;
	char line[2048];
	int current = -1;
	while (std::fgets(line, sizeof(line), pipe)) {
		line[std::strcspn(line, "\r\n")] = '\0';
#if defined(__APPLE__)
		// atos prints one line per address: "function (in module) (file.cpp:123)", or just the address
		if (++current >= n) break;
		if (std::strncmp(line, "0x", 2) == 0) continue;  // unknown: keep the dladdr name
		char text[1024];
		char* in = std::strstr(line, " (in ");
		char* endOfModule = in ? std::strchr(in + 1, ')') : nullptr;
		char* location = endOfModule ? std::strchr(endOfModule, '(') : nullptr;
		if (in) *in = '\0';
		if (location) {
			char* close = std::strrchr(location, ')');
			if (close) *close = '\0';
			std::snprintf(text, sizeof(text), "%s at %s", line, location + 1);
		}
		else {
			std::snprintf(text, sizeof(text), "%s", line);
		}
		CopyText(g_frames[indices[current]].text, sizeof(g_frames[0].text), text);
		ShortenLocation(g_frames[indices[current]].text);
#else
		// addr2line -p -a prints "0x...: function at file:line", then " (inlined by) caller at file:line" lines
		if (std::strncmp(line, "0x", 2) == 0) {
			if (++current >= n) break;
			const char* text = std::strstr(line, ": ");
			text = text ? text + 2 : line;
			if (std::strncmp(text, "??", 2) == 0) continue;  // unknown: keep the dladdr name
			char* target = g_frames[indices[current]].text;
			if (std::strstr(text, " at ??")) {
				// No source line (e.g. a system library without debug information): the name would only be a guess
				// from the nearest symbol, so the dladdr form "name+offset (module)" or the plain address is shown.
				continue;
			}
			CopyText(target, sizeof(g_frames[0].text), text);
			ShortenLocation(target);
		}
		else if (current >= 0 && current < n && g_frames[indices[current]].text[0] != '\0') {
			const char* inlined = std::strstr(line, "(inlined by) ");
			if (!inlined) continue;
			char text[1024];
			std::snprintf(text, sizeof(text), "%s", inlined + 13);
			ShortenLocation(text);
			char* target = g_frames[indices[current]].text;
			const size_t used = std::strlen(target);
			std::snprintf(target + used, sizeof(g_frames[0].text) - used, "\n         inlined into %s", text);
		}
#endif
	}
	pclose(pipe);
}

void WriteReadableTrace(void* const* frames, int count)
{
	for (int i = 0; i < count; ++i) {
		ReadableFrame& frame = g_frames[i];
		frame.module = nullptr;
		frame.base = nullptr;
		frame.text[0] = '\0';
		const uintptr_t pc = (uintptr_t)frames[i] - (i > 0 ? 1 : 0);  // return addresses point just after the call
		frame.lookup = pc;
		Dl_info dl{};
		if (dladdr((void*)pc, &dl) && dl.dli_fname) {
			frame.base = dl.dli_fbase;
			frame.module = (dl.dli_fbase == g_exeBase && g_exePath[0] != '\0') ? g_exePath : dl.dli_fname;
#if !defined(__APPLE__)
			// position-independent files (shared libraries, PIE executables) are looked up by offset
			const ElfW(Ehdr)* header = (const ElfW(Ehdr)*)dl.dli_fbase;
			if (header && header->e_type == ET_DYN) frame.lookup = pc - (uintptr_t)dl.dli_fbase;
#endif
			// a first guess from the dynamic symbol table, used when the debug information has no answer
			if (dl.dli_sname) {
				int status = 0;
				char* demangled = abi::__cxa_demangle(dl.dli_sname, nullptr, nullptr, &status);
				std::snprintf(frame.text, sizeof(frame.text), "%s+0x%llx (%s)", status == 0 && demangled ? demangled : dl.dli_sname,
					(unsigned long long)(pc - (uintptr_t)dl.dli_saddr), FileName(frame.module));
				std::free(demangled);
			}
		}
	}
	// one addr2line / atos call per module
	for (int i = 0; i < count; ++i) {
		if (!g_frames[i].module) continue;
		bool seen = false;
		for (int j = 0; j < i && !seen; ++j) seen = g_frames[j].module == g_frames[i].module;
		if (!seen) LookUpModule(count, i);
	}

	WriteBoth("\nStack trace (innermost first):\n");
	char line[1200];
	for (int i = 0; i < count; ++i) {
		if (g_frames[i].text[0] == '\0')
			std::snprintf(g_frames[i].text, sizeof(g_frames[i].text), "0x%llx (%s)", (unsigned long long)(uintptr_t)frames[i],
				g_frames[i].module ? FileName(g_frames[i].module) : "?");
		// a deep recursion (stack overflow) repeats the same frame many times: show it once with a count
		int repeats = 0;
		while (i + repeats + 1 < count && std::strcmp(g_frames[i + repeats + 1].text, g_frames[i].text) == 0) ++repeats;
		std::snprintf(line, sizeof(line), "  #%-2d %s\n", i, g_frames[i].text);
		WriteBoth(line);
		if (repeats > 0) {
			std::snprintf(line, sizeof(line), "       ... the same frame repeated %d more time%s\n", repeats, repeats > 1 ? "s" : "");
			WriteBoth(line);
			i += repeats;
		}
	}
}

void OnCrashSignal(int sig, siginfo_t* info, void* context)
{
	if (t_inHandler) {
		WriteBoth("\n(a second error happened while the crash report was being written)\n");
		EndWithSignal(g_signal != 0 ? g_signal : sig);
	}
	t_inHandler = true;
	if (g_crashing.exchange(1) != 0) {
		for (;;) pause();  // another thread is already writing the report; it ends the process when done
	}
	g_signal = sig;

	void* frames[kMaxFrames];
	const int total = backtrace(frames, kMaxFrames);
	const int first = FirstInterruptedFrame(frames, total, context);

	// Part 1: async-signal-safe. Always completes, even if the heap is damaged.
	mkdir(kCrashFolder, 0755);
	g_reportFd = open(g_reportPath, O_CREAT | O_TRUNC | O_WRONLY, 0644);
	WriteHeader(sig, info);
	WriteFd(g_reportFd, "\nRaw stack (module(function+offset) [address]):\n");
	if (g_reportFd >= 0 && total > first) backtrace_symbols_fd(frames + first, total - first, g_reportFd);

	// Part 2: function names and source lines. This allocates memory and starts addr2line / atos, so it is
	// limited in time in case the crash has left the program in a state where that hangs.
	struct sigaction onTimeout{};
	onTimeout.sa_handler = OnReadableTraceTimeout;
	sigemptyset(&onTimeout.sa_mask);
	onTimeout.sa_flags = SA_ONSTACK;
	sigaction(SIGALRM, &onTimeout, nullptr);
	alarm(kReadableTraceTimeoutSeconds);
	WriteReadableTrace(frames + first, total - first);
	alarm(0);

	WriteBoth("=== end of crash report ===\n");
	if (g_reportFd >= 0) close(g_reportFd);
	EndWithSignal(sig);
}

/** \brief Gives the calling thread a separate signal stack, so the handler can run after a stack overflow. */
void SetUpAlternateStack()
{
	stack_t current{};
	if (sigaltstack(nullptr, &current) == 0 && (current.ss_flags & SS_DISABLE) == 0) return;  // already has one
	stack_t stack{};
	stack.ss_sp = std::malloc(kAltStackSize);  // kept for the lifetime of the thread
	if (!stack.ss_sp) return;
	stack.ss_size = kAltStackSize;
	stack.ss_flags = 0;
	if (sigaltstack(&stack, nullptr) != 0) std::free(stack.ss_sp);
}

#endif

} // namespace

void CrashHandler_Install(int argc, char** argv)
{
	(void)argc;
	static bool installed = false;
	if (installed) return;
	installed = true;

#if defined(CRASHHANDLER_ASAN)
	(void)argv;
#elif defined(_WIN32)
	char value[64] = "";
	if (GetEnvironmentVariableA("SLURM_JOB_ID", value, sizeof(value)) > 0) SetJobId(value);
	g_pid = GetCurrentProcessId();
	if (GetModuleFileNameA(nullptr, g_exePath, sizeof(g_exePath)) == 0 && argv && argv[0]) CopyText(g_exePath, sizeof(g_exePath), argv[0]);
	BuildReportPaths();

	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);  // no dialog box that would block a batch run
	SetUnhandledExceptionFilter(OnUnhandledException);
	std::signal(SIGABRT, OnAbortSignal);
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	_set_invalid_parameter_handler(OnInvalidParameter);
	_set_purecall_handler(OnPureCall);
	ReserveStackForHandler();
#if defined(_OPENMP)
#pragma omp parallel
	ReserveStackForHandler();
#endif
#else
	SetJobId(std::getenv("SLURM_JOB_ID"));
	g_pid = (unsigned long)getpid();
#if defined(__APPLE__)
	char path[PATH_MAX];
	uint32_t size = sizeof(path);
	if (_NSGetExecutablePath(path, &size) != 0 || !realpath(path, g_exePath)) g_exePath[0] = '\0';
#else
	const ssize_t length = readlink("/proc/self/exe", g_exePath, sizeof(g_exePath) - 1);
	g_exePath[length > 0 ? length : 0] = '\0';
#endif
	if (g_exePath[0] == '\0' && argv && argv[0]) CopyText(g_exePath, sizeof(g_exePath), argv[0]);
	Dl_info self{};
	if (dladdr((void*)&CrashHandler_Install, &self)) g_exeBase = self.dli_fbase;
	BuildReportPaths();

	// The first call to backtrace() loads the unwinder; do it now so it is not needed inside the handler.
	void* warmUp[4];
	backtrace(warmUp, 4);

	SetUpAlternateStack();
#if defined(_OPENMP)
#pragma omp parallel
	SetUpAlternateStack();
#endif

	struct sigaction action{};
	action.sa_sigaction = OnCrashSignal;
	sigemptyset(&action.sa_mask);
	action.sa_flags = SA_SIGINFO | SA_ONSTACK;
	for (const SignalInfo& s : kSignals) sigaction(s.number, &action, nullptr);
#endif
}
