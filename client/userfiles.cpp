#include "main.h"

#include <shlobj.h>
#include <stdlib.h>

#pragma comment(lib, "shell32.lib")

#define USER_FILES_FOLDER	"Grand Theft Auto SA User Files"

static char s_szUserFiles[MAX_PATH] = { 0 };
static int s_iChatLog = 1;
static int s_iScreenshots = 1;
static int s_iNetStatsInterval = 30000;

//----------------------------------------------------

const char *UserFiles_GetPath()
{
	if(s_szUserFiles[0]) return s_szUserFiles;

	char szDocuments[MAX_PATH] = { 0 };

	if(FAILED(SHGetFolderPathA(NULL, CSIDL_PERSONAL | CSIDL_FLAG_CREATE, NULL, 0, szDocuments)) || !szDocuments[0]) {
		const char *szProfile = getenv("USERPROFILE");
		if(szProfile) {
			_snprintf(szDocuments, sizeof(szDocuments) - 1, "%s\\Documents", szProfile);
			szDocuments[sizeof(szDocuments) - 1] = '\0';
		}
	}

	if(!szDocuments[0]) {
		// Last resort: next to the DLL, so screenshots still land somewhere.
		GetModuleFileNameA(NULL, szDocuments, sizeof(szDocuments));
		char *pSeparator = strrchr(szDocuments, '\\');
		if(pSeparator) *pSeparator = '\0';
	}

	_snprintf(s_szUserFiles, sizeof(s_szUserFiles) - 1, "%s\\%s", szDocuments, USER_FILES_FOLDER);
	s_szUserFiles[sizeof(s_szUserFiles) - 1] = '\0';

	CreateDirectoryA(s_szUserFiles, NULL);

	return s_szUserFiles;
}

//----------------------------------------------------

static const char *ConfigPath()
{
	static char szPath[MAX_PATH];
	if(!szPath[0]) {
		_snprintf(szPath, sizeof(szPath) - 1, "%s\\config.ini", UserFiles_GetPath());
		szPath[sizeof(szPath) - 1] = '\0';
	}
	return szPath;
}

static void WriteDefaultConfig()
{
	const char *szPath = ConfigPath();

	if(GetFileAttributesA(szPath) != INVALID_FILE_ATTRIBUTES) return;

	FILE *pFile = fopen(szPath, "w");
	if(!pFile) return;

	fprintf(pFile,
		"; samp-modernmultiplayer client settings\r\n"
		"\r\n"
		"; Mirror the in-game chat to chatlog-YYYY-MM-DD.txt in this folder.\r\n"
		"chatlog=1\r\n"
		"\r\n"
		"; Allow F8 screenshots into the screenshots folder.\r\n"
		"screenshots=1\r\n"
		"\r\n"
		"; Milliseconds between the network stats lines in client.log.\r\n"
		"netstats_interval=30000\r\n");

	fclose(pFile);
}

static int ConfigReadInt(const char *szKey, int iDefault)
{
	FILE *pFile = fopen(ConfigPath(), "r");
	if(!pFile) return iDefault;

	char szLine[256];
	int iValue = iDefault;

	while(fgets(szLine, sizeof(szLine), pFile)) {
		char *pEquals = strchr(szLine, '=');
		if(!pEquals) continue;

		*pEquals = '\0';

		char *pKey = szLine;
		while(*pKey == ' ' || *pKey == '\t') pKey++;

		char *pKeyEnd = pEquals;
		while(pKeyEnd > pKey && (pKeyEnd[-1] == ' ' || pKeyEnd[-1] == '\t')) pKeyEnd--;
		*pKeyEnd = '\0';

		if(_stricmp(pKey, szKey) != 0) continue;

		iValue = atoi(pEquals + 1);
		break;
	}

	fclose(pFile);
	return iValue;
}

//----------------------------------------------------

void UserFiles_Init()
{
	UserFiles_GetPath();
	WriteDefaultConfig();

	char szScreenshots[MAX_PATH];
	_snprintf(szScreenshots, sizeof(szScreenshots) - 1, "%s\\screenshots", UserFiles_GetPath());
	szScreenshots[sizeof(szScreenshots) - 1] = '\0';
	CreateDirectoryA(szScreenshots, NULL);

	s_iChatLog = ConfigReadInt("chatlog", 1);
	s_iScreenshots = ConfigReadInt("screenshots", 1);

	s_iNetStatsInterval = ConfigReadInt("netstats_interval", 30000);
	if(s_iNetStatsInterval < 1000) s_iNetStatsInterval = 1000;

	LOG_INFO("User files: %s (chatlog=%d, screenshots=%d, netstats=%d ms)",
		UserFiles_GetPath(), s_iChatLog, s_iScreenshots, s_iNetStatsInterval);
}

//----------------------------------------------------

int ChatLog_IsEnabled()
{
	return s_iChatLog;
}

void ChatLog_Append(const char *szLine)
{
	if(!s_iChatLog || !szLine || !szLine[0]) return;

	SYSTEMTIME time;
	GetLocalTime(&time);

	char szPath[MAX_PATH];
	_snprintf(szPath, sizeof(szPath) - 1, "%s\\chatlog-%04d-%02d-%02d.txt",
		UserFiles_GetPath(), time.wYear, time.wMonth, time.wDay);
	szPath[sizeof(szPath) - 1] = '\0';

	FILE *pFile = fopen(szPath, "a");
	if(!pFile) return;

	fprintf(pFile, "[%02d:%02d:%02d] %s\r\n", time.wHour, time.wMinute, time.wSecond, szLine);
	fclose(pFile);
}

//----------------------------------------------------

int Screenshot_IsEnabled()
{
	return s_iScreenshots;
}

int NetStats_GetInterval()
{
	return s_iNetStatsInterval;
}
