//prints a stack trace (function names + lines when a .pdb is next to the exe) to stderr and crash_log.txt
//when the program crashes or aborts, so a crash on someone's machine can still be tracked down
#include "CrashHandler.h"

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#include <crtdbg.h>
#include <csignal>
#include <cstdio>
#include <atomic>
#include <thread>

namespace {
	void WriteTrace(const char* reason, CONTEXT* context, HANDLE thread = GetCurrentThread()) {
		FILE* file = nullptr;
		fopen_s(&file, "crash_log.txt", "w");
		auto out = [file](const char* text) {
			fputs(text, stderr);
			if (file) fputs(text, file);
		};
		char line[512];
		snprintf(line, sizeof(line), "\n=== CRASH: %s ===\n", reason);
		out(line);

		HANDLE process = GetCurrentProcess();
		SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
		SymInitialize(process, nullptr, TRUE);

		void* frames[64];
		USHORT count = 0;
		if (context) {
			//walk from the faulting instruction, not from inside the handler
			STACKFRAME64 frame = {};
			frame.AddrPC.Offset = context->Rip;
			frame.AddrFrame.Offset = context->Rbp;
			frame.AddrStack.Offset = context->Rsp;
			frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
			CONTEXT copy = *context;
			while (count < 64 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, GetCurrentThread(), &frame, &copy, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) {
				if (frame.AddrPC.Offset == 0) break;
				frames[count++] = reinterpret_cast<void*>(frame.AddrPC.Offset);
			}
		}
		else {
			count = CaptureStackBackTrace(0, 64, frames, nullptr);
		}

		alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256];
		SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
		for (USHORT i = 0; i < count; ++i) {
			DWORD64 address = reinterpret_cast<DWORD64>(frames[i]);
			symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
			symbol->MaxNameLen = 255;
			IMAGEHLP_LINE64 source = {};
			source.SizeOfStruct = sizeof(source);
			DWORD displacement = 0;
			const char* name = SymFromAddr(process, address, nullptr, symbol) ? symbol->Name : "?";
			if (SymGetLineFromAddr64(process, address, &displacement, &source))
				snprintf(line, sizeof(line), "  %2d %s  (%s:%lu)\n", i, name, source.FileName, source.LineNumber);
			else
				snprintf(line, sizeof(line), "  %2d %s\n", i, name);
			out(line);
		}
		if (file) fclose(file);
		fflush(stderr);
	}

	LONG WINAPI OnException(EXCEPTION_POINTERS* info) {
		char reason[64];
		snprintf(reason, sizeof(reason), "exception 0x%08lX", info->ExceptionRecord->ExceptionCode);
		WriteTrace(reason, info->ContextRecord);
		return EXCEPTION_EXECUTE_HANDLER;
	}

	void OnAbort(int) {
		WriteTrace("abort", nullptr);
		_exit(3);
	}
}

void InstallCrashHandler() {
	SetUnhandledExceptionFilter(OnException);
	signal(SIGABRT, OnAbort);
	//debug build asserts print instead of popping up a dialog
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
	_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
}
//---hang watchdog---
namespace {
	std::atomic<unsigned long long> lastBeat{ 0 }; //0 = not armed yet
	HANDLE mainThread = nullptr;
}

void WatchdogHeartbeat() {
	lastBeat = GetTickCount64();
}

void StartHangWatchdog(float seconds) {
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &mainThread, 0, FALSE, DUPLICATE_SAME_ACCESS);
	const unsigned long long limit = static_cast<unsigned long long>(seconds * 1000.0f);
	std::thread([limit]() {
		while (true) {
			Sleep(500);
			unsigned long long beat = lastBeat;
			if (beat == 0 || IsDebuggerPresent()) continue; //paused on a breakpoint is not a hang
			if (GetTickCount64() - beat < limit) continue;
			//stuck: record where the main thread is, then get out of the way so the PC is usable again
			SuspendThread(mainThread);
			CONTEXT context = {};
			context.ContextFlags = CONTEXT_FULL;
			GetThreadContext(mainThread, &context);
			char reason[96];
			snprintf(reason, sizeof(reason), "HANG (no frame for %.1f s)", limit / 1000.0f);
			WriteTrace(reason, &context, mainThread);
			TerminateProcess(GetCurrentProcess(), 4);
		}
	}).detach();
}
#else
void WatchdogHeartbeat() {}
void StartHangWatchdog(float) {}
void InstallCrashHandler() {}
#endif
