#include "Profiler.h"
#include <cstdio>
#include <cstring>

std::vector<Profiler::Section> Profiler::sections;

//report timing state
static bool printing = false;
static std::chrono::steady_clock::time_point reportStart = std::chrono::steady_clock::now();
static int framesSinceReport = 0;

//whole run state, for the summary
static bool runStarted = false;
static std::chrono::steady_clock::time_point lastFrameEnd;
static long long runFrames = 0;
static double runFrameMs = 0.0;
static double worstFrameMs = 0.0;
static double bestFrameMs = 0.0;

void Profiler::Add(const char* name, double milliseconds) {
	//linear search is fine for a handful of sections
	//(strcmp, not pointer compare: the same literal can have different addresses in different .cpp files)
	for (Section& section : sections) {
		if (std::strcmp(section.name, name) == 0) {
			section.totalMs += milliseconds;
			++section.calls;
			section.runTotalMs += milliseconds;
			++section.runCalls;
			return;
		}
	}
	sections.push_back({ name, milliseconds, 1, milliseconds, 1 });
}

void Profiler::EndFrame() {
	auto now = std::chrono::steady_clock::now();

	//whole run: starts at the first frame end, so loading before the loop isn't counted as a frame
	if (runStarted) {
		double frameMs = std::chrono::duration<double, std::milli>(now - lastFrameEnd).count();
		++runFrames;
		runFrameMs += frameMs;
		if (runFrames == 1 || frameMs > worstFrameMs) worstFrameMs = frameMs;
		if (runFrames == 1 || frameMs < bestFrameMs) bestFrameMs = frameMs;
	}
	else {
		runStarted = true;
		//sections measured during the first (loading) frame don't belong to the run
		for (Section& section : sections) {
			section.runTotalMs = 0.0;
			section.runCalls = 0;
		}
	}
	lastFrameEnd = now;

	++framesSinceReport;
	double elapsedMs = std::chrono::duration<double, std::milli>(now - reportStart).count();
	if (elapsedMs < 1000.0) return;

	if (printing) {
		double frameMs = elapsedMs / framesSinceReport;
		std::printf("--- %.0f fps | %.2f ms per frame (averaged over %d frames) ---\n", 1000.0 / frameMs, frameMs, framesSinceReport);
		for (const Section& section : sections) {
			if (section.calls == 0) continue;
			//per frame (what it costs the frame) and per call (physics can step 0-4 times a frame)
			std::printf("  %-28s %8.3f ms/frame %6.1f%% | %8.3f ms per call, %.2f calls/frame\n", section.name,
				section.totalMs / framesSinceReport, 100.0 * (section.totalMs / framesSinceReport) / frameMs,
				section.totalMs / section.calls, static_cast<double>(section.calls) / framesSinceReport);
		}
	}

	//start the next report period
	for (Section& section : sections) {
		section.totalMs = 0.0;
		section.calls = 0;
	}
	framesSinceReport = 0;
	reportStart = now;
}

void Profiler::PrintSummary() {
	if (runFrames == 0) {
		std::printf("profiler: no frames measured\n");
		return;
	}
	double averageFrameMs = runFrameMs / runFrames;
	std::printf("\n=========================== PROFILE SUMMARY ===========================\n");
	std::printf("run time %.1f s | %lld frames\n", runFrameMs / 1000.0, runFrames);
	std::printf("average  %.1f fps | %.2f ms per frame\n", 1000.0 / averageFrameMs, averageFrameMs);
	std::printf("best     %.2f ms (%.0f fps) | worst %.2f ms (%.0f fps)\n", bestFrameMs, 1000.0 / bestFrameMs, worstFrameMs, 1000.0 / worstFrameMs);
	std::printf("\n  %-28s %12s %10s %8s %12s %12s\n", "section", "total ms", "ms/frame", "% frame", "ms per call", "calls/frame");
	for (const Section& section : sections) {
		if (section.runCalls == 0) continue;
		double perFrame = section.runTotalMs / runFrames;
		std::printf("  %-28s %12.1f %10.3f %7.1f%% %12.3f %12.2f\n", section.name, section.runTotalMs, perFrame,
			100.0 * perFrame / averageFrameMs, section.runTotalMs / section.runCalls, static_cast<double>(section.runCalls) / runFrames);
	}
	std::printf("=======================================================================\n");
	std::fflush(stdout);
}

void Profiler::TogglePrinting() {
	printing = !printing;
	std::printf("profiler report %s\n", printing ? "on (once a second)" : "off");
}
