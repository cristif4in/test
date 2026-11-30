#include "logger.h"

#include <stdarg.h>
#include <string.h>

static FILE *g_pLogFile = NULL;
static bool g_bLogOpen = false;
static char g_szLogPath[MAX_PATH] = { 0 };

// Initialized before DllMain runs, so logging is safe from any thread.
struct CLoggerLock
{
	CRITICAL_SECTION cs;

	CLoggerLock()
	{
		InitializeCriticalSection(&cs);
	}

	~CLoggerLock()
	{
		DeleteCriticalSection(&cs);
	}
};

static CLoggerLock g_LogLock;

//----------------------------------------------------

static const char *LevelName(ELogLevel level)
{
	switch (level)
	{
	case LOGLVL_DEBUG:	return "debug";
	case LOGLVL_WARN:	return "warn";
	case LOGLVL_ERROR:	return "error";
	case LOGLVL_INFO:
	default:			return "info";
	}
}

//----------------------------------------------------

static void BuildLogPath(const char *szFileName)
{
	char szModulePath[MAX_PATH] = { 0 };
	HMODULE hSelf = NULL;

	// Resolve our own module (samp.dll) so the log always lands next to it,
	// even if the working directory is somewhere else.
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
		GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		(LPCSTR)&Logger_Open, &hSelf) || !hSelf)
	{
		hSelf = NULL;
	}

	if (!GetModuleFileNameA(hSelf, szModulePath, MAX_PATH))
	{
		GetModuleFileNameA(NULL, szModulePath, MAX_PATH);
	}

	char *pSlash = strrchr(szModulePath, '\\');
	if (pSlash) pSlash[1] = '\0';
	else szModulePath[0] = '\0';

	_snprintf(g_szLogPath, sizeof(g_szLogPath) - 1, "%s%s", szModulePath, szFileName);
	g_szLogPath[sizeof(g_szLogPath) - 1] = '\0';
}

//----------------------------------------------------

void Logger_Open(const char *szFileName)
{
	EnterCriticalSection(&g_LogLock.cs);

	if (g_bLogOpen)
	{
		LeaveCriticalSection(&g_LogLock.cs);
		return;
	}

	BuildLogPath(szFileName);

	if (fopen_s(&g_pLogFile, g_szLogPath, "w") != 0 || !g_pLogFile)
	{
		g_pLogFile = NULL;
		g_bLogOpen = false;
		g_szLogPath[0] = '\0';
	}
	else
	{
		g_bLogOpen = true;
		setvbuf(g_pLogFile, NULL, _IONBF, 0);
	}

	LeaveCriticalSection(&g_LogLock.cs);
}

//----------------------------------------------------

void Logger_Close()
{
	EnterCriticalSection(&g_LogLock.cs);

	if (g_pLogFile)
	{
		fflush(g_pLogFile);
		fclose(g_pLogFile);
		g_pLogFile = NULL;
	}

	g_bLogOpen = false;

	LeaveCriticalSection(&g_LogLock.cs);
}

//----------------------------------------------------

void Logger_Log(ELogLevel level, const char *szFormat, ...)
{
	if (!szFormat) return;

	char szMessage[2048];
	va_list args;
	va_start(args, szFormat);
	_vsnprintf(szMessage, sizeof(szMessage) - 1, szFormat, args);
	va_end(args);
	szMessage[sizeof(szMessage) - 1] = '\0';

	// Strip the newline the caller may have supplied, we add our own.
	size_t nLen = strlen(szMessage);
	while (nLen > 0 && (szMessage[nLen - 1] == '\n' || szMessage[nLen - 1] == '\r'))
	{
		szMessage[--nLen] = '\0';
	}

	SYSTEMTIME st;
	GetLocalTime(&st);

	char szLine[2200];
	_snprintf(szLine, sizeof(szLine) - 1, "[%04d-%02d-%02d %02d:%02d:%02d] [%s] %s\n",
		st.wYear, st.wMonth, st.wDay,
		st.wHour, st.wMinute, st.wSecond,
		LevelName(level), szMessage);
	szLine[sizeof(szLine) - 1] = '\0';

	OutputDebugStringA(szLine);

	EnterCriticalSection(&g_LogLock.cs);

	if (g_pLogFile)
	{
		fputs(szLine, g_pLogFile);
		fflush(g_pLogFile);
	}

	LeaveCriticalSection(&g_LogLock.cs);
}

//----------------------------------------------------

const char *Logger_GetPath()
{
	return g_szLogPath;
}

bool Logger_IsOpen()
{
	return g_bLogOpen;
}
