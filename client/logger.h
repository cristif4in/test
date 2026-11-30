#pragma once

#include <windows.h>
#include <stdio.h>

// Simple leveled file logger.
//
// The log file is truncated every time the client is loaded, so client.log
// always describes exactly one session. Every line is flushed immediately so
// the file is still useful after a hard crash.

enum ELogLevel
{
	LOGLVL_DEBUG = 0,
	LOGLVL_INFO,
	LOGLVL_WARN,
	LOGLVL_ERROR
};

// Opens (and truncates) szFileName next to samp.dll. Safe to call twice.
void Logger_Open(const char *szFileName = "client.log");

// Flushes and closes the log file. Further logging still reaches the debugger
// output but is not written to disk.
void Logger_Close();

// Thread safe. Accepts printf style formatting; a trailing newline is optional.
void Logger_Log(ELogLevel level, const char *szFormat, ...);

// Full path of the current log file ("" if it was never opened).
const char *Logger_GetPath();
bool Logger_IsOpen();

#define LOG_DEBUG(...)	Logger_Log(LOGLVL_DEBUG, __VA_ARGS__)
#define LOG_INFO(...)	Logger_Log(LOGLVL_INFO, __VA_ARGS__)
#define LOG_WARN(...)	Logger_Log(LOGLVL_WARN, __VA_ARGS__)
#define LOG_ERROR(...)	Logger_Log(LOGLVL_ERROR, __VA_ARGS__)
