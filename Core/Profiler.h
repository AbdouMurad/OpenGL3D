#pragma once

#include <chrono>
#include <vector>

//fps + time per named section. PROFILE_SCOPE("name") at the top of a block measures the rest of that block
//times are summed and printed (averaged per frame) about once a second while printing is on (P in game)
class Profiler {
public:
	//adds a finished measurement to the named section
	static void Add(const char* name, double milliseconds);

	//once per frame, from the engine loop. measures the frame time and prints the report when due
	static void EndFrame();

	static void TogglePrinting();

	//averages over the whole run (fps, worst frame, every section). printed when the game closes
	static void PrintSummary();

private:
	struct Section {
		const char* name;	  //string literal, never freed
		double totalMs = 0.0; //summed since the last report
		int calls = 0;
		double runTotalMs = 0.0; //summed over the whole run, for the summary
		long long runCalls = 0;
	};
	static std::vector<Section> sections; //in the order they were first measured
};

//measures from construction to the end of the enclosing block
struct ProfileScope {
	const char* name;
	std::chrono::steady_clock::time_point start;

	ProfileScope(const char* n)
		: name(n), start(std::chrono::steady_clock::now()) {}
	~ProfileScope() {
		Profiler::Add(name, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
	}
};

//two levels so __LINE__ is expanded before pasting -> a unique variable name per scope
#define PROFILE_CONCAT_INNER(a, b) a##b
#define PROFILE_CONCAT(a, b) PROFILE_CONCAT_INNER(a, b)
//define NO_PROFILER to compile every scope away
#ifndef NO_PROFILER
#define PROFILE_SCOPE(name) ProfileScope PROFILE_CONCAT(profileScope, __LINE__)(name)
#else
#define PROFILE_SCOPE(name)
#endif
