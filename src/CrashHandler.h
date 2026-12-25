#pragma once

//on a crash or abort: stack trace to stderr and crash_log.txt (Windows only, no-op elsewhere)
void InstallCrashHandler();

//if the game stops calling WatchdogHeartbeat for `seconds` (a hang), write where the main thread is stuck
//to crash_log.txt and end the process, so a frozen game never takes the whole PC with it.
//not armed until the first heartbeat, and ignored while a debugger is attached
void StartHangWatchdog(float seconds);
void WatchdogHeartbeat();
