// leaked by z y r o n i x 

#include "main.h"
#include "game/util.h"
#include "buildinfo.h"
#include <aclapi.h>
#include <intrin.h>
#include <string.h>

extern CGame			*pGame;

int						iGtaVersion=0;

GAME_SETTINGS			tSettings;
CChatWindow				*pChatWindow=0;
CCmdWindow				*pCmdWindow=0;
CDeathWindow			*pDeathWindow=0;
CSpawnScreen			*pSpawnScreen=0;
CNetGame				*pNetGame=0;
CFontRender				*pDefaultFont=0;

BOOL					bGameInited=FALSE;
BOOL					bNetworkInited=FALSE;

BOOL					bGameModded = FALSE;
BOOL					bQuitGame=FALSE;
DWORD					dwStartQuitTick=0;

HINSTANCE				hServerDll=NULL;

IDirect3D9				*pD3D;
IDirect3DDevice9		*pD3DDevice	= NULL;
//D3DMATRIX				matView;

HANDLE					hInstance=0;
CNewPlayerTags			*pNewPlayerTags=NULL;
CScoreBoard				*pScoreBoard=NULL;
CLabel					*pLabel=NULL;
CNetStats				*pNetStats=NULL;
CSvrNetStats			*pSvrNetStats=NULL;
CHelpDialog				*pHelpDialog=NULL;

bool					bShowDebugLabels = false;

CGame					*pGame=0;
DWORD					dwGameLoop=0;
DWORD					dwGraphicsLoop=0;
DWORD					dwUIMode=0;				// 0 = old mode, 1 = new MMOG mode, 2 = DXUT perhaps?
												// Have this settable from the server.. on Init.


CDXUTDialogResourceManager	*pDialogResourceManager=NULL;
CDXUTDialog					*pGameUI=NULL;

// forwards

BOOL SubclassGameWindow();
void SetupCommands();
void TheGameLoop();
void TheGraphicsLoop();
void MarkAsModdedGame();
void GameDebugDrawDebugScreens();
void CALLBACK OnGUIEvent( UINT nEvent, int nControlID, CDXUTControl* pControl, void* pUserContext );
LONG WINAPI exc_handler(_EXCEPTION_POINTERS* exc_inf);
void d3d9DestroyDeviceObjects();
void d3d9RestoreDeviceObjects();

UINT uiCounter=0;

DWORD dwOrgRwSetState=0;
DWORD dwSetStateCaller=0;
DWORD dwSetStateOption=0;
DWORD dwSetStateParam=0;
char dbgstr[256];

void SwitchWindowedMode();

// backwards
//----------------------------------------------------

extern void InstallGameAndGraphicsLoopHooks();
extern void InitScripting();
extern void ApplyDebugLevelPatches();

//----------------------------------------------------
// Writes the machine information to client.log. Called once at load time.

static void LogSystemInformation()
{
	// CPU brand string (CPUID leaves 0x80000002 - 0x80000004).
	int cpuInfo[4] = { 0 };
	char szCpu[64] = { 0 };

	__cpuid(cpuInfo, 0x80000000);
	if ((unsigned int)cpuInfo[0] >= 0x80000004) {
		char szVendor[49] = { 0 };
		__cpuid(cpuInfo, 0x80000002); memcpy(szVendor + 0,  cpuInfo, sizeof(cpuInfo));
		__cpuid(cpuInfo, 0x80000003); memcpy(szVendor + 16, cpuInfo, sizeof(cpuInfo));
		__cpuid(cpuInfo, 0x80000004); memcpy(szVendor + 32, cpuInfo, sizeof(cpuInfo));

		// Trim the padding spaces the brand string is aligned with.
		char *p = szVendor;
		while (*p == ' ') p++;
		int len = (int)strlen(p);
		while (len > 0 && p[len - 1] == ' ') p[--len] = '\0';
		_snprintf(szCpu, sizeof(szCpu) - 1, "%s", p);
		szCpu[sizeof(szCpu) - 1] = '\0';
	}

	if (szCpu[0]) {
		SYSTEM_INFO si;
		GetSystemInfo(&si);
		LOG_INFO("CPU: %s (%u core(s))", szCpu, si.dwNumberOfProcessors);
	}

	// Physical memory.
	MEMORYSTATUSEX mem;
	memset(&mem, 0, sizeof(mem));
	mem.dwLength = sizeof(mem);
	if (GlobalMemoryStatusEx(&mem)) {
		LOG_INFO("System Memory: %llu MB", mem.ullTotalPhys / (1024ULL * 1024ULL));
	}

	// Primary display adapter and monitor.
	DISPLAY_DEVICEA ddAdapter;
	memset(&ddAdapter, 0, sizeof(ddAdapter));
	ddAdapter.cb = sizeof(ddAdapter);

	const char *szGpu = "Unknown";
	const char *szMonitor = "Unknown";

	if (EnumDisplayDevicesA(NULL, 0, &ddAdapter, 0)) {
		szGpu = ddAdapter.DeviceString;

		DISPLAY_DEVICEA ddMonitor;
		memset(&ddMonitor, 0, sizeof(ddMonitor));
		ddMonitor.cb = sizeof(ddMonitor);
		if (EnumDisplayDevicesA(ddAdapter.DeviceName, 0, &ddMonitor, 0)) {
			szMonitor = ddMonitor.DeviceString;
		}
	}

	LOG_INFO("GPU: %s", szGpu);

	// Desktop resolution and refresh rate. Note this is the desktop mode, the
	// game may switch to a different one.
	DEVMODEA dm;
	memset(&dm, 0, sizeof(dm));
	dm.dmSize = sizeof(dm);
	if (EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm)) {
		LOG_INFO("Display: %s (%lux%lu@%luHz)", szMonitor, dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency);
	}

	char szPath[MAX_PATH] = { 0 };
	if (GetModuleFileNameA(NULL, szPath, MAX_PATH)) {
		LOG_INFO("Executable: %s", szPath);
	}

	if (GetCurrentDirectoryA(MAX_PATH, szPath)) {
		LOG_INFO("Working directory: %s", szPath);
	}
}

//----------------------------------------------------

// polls the game until it's able to run.
void LaunchMonitor(PVOID v)
{
	LOG_INFO("Initializing game...");

	pGame = new CGame();
	pGame->InitGame();

	while(1) {
		if(*(PDWORD)ADDR_ENTRY == 7) {
			if(tSettings.bPlayOnline) {
				LOG_INFO("Starting game (online mode)");
				pGame->StartGame();
				break;
			} else if(tSettings.bDebug) {
				LOG_INFO("Starting game (debug mode)");
				InitScripting();
				ApplyDebugLevelPatches();
				break;
			}
		}
		else {
			Sleep(5);
		}
	}

	ExitThread(0);
}

//----------------------------------------------------

#define ARCHIVE_FILE	"samp.saa"

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
	if(DLL_PROCESS_ATTACH==fdwReason)
	{
		Logger_Open();
		UserFiles_Init();

		OutputDebugString("SA-MP Process Attached\n");

		LOG_INFO("Client started. Version: %s (%s)", BUILD_INFO, SAMP_VERSION);
		LogSystemInformation();

		hInstance = hinstDLL;
		InitSettings();
		//InitKeybinds(); // unfinished

		if(tSettings.bPlayOnline) {
			LOG_INFO("Launch mode: online");
			LOG_INFO("Server: %s:%s", tSettings.szConnectHost, tSettings.szConnectPort);
			LOG_INFO("Nickname: %s", tSettings.szNickName);
		} else if(tSettings.bDebug) {
			LOG_INFO("Launch mode: debug");
		} else {
			LOG_INFO("Launch mode: idle (no -c or -d switch, client stays inactive)");
		}

		if(tSettings.bDebug || tSettings.bPlayOnline) {
			SetUnhandledExceptionFilter(exc_handler);
			//dwGameLoop = (DWORD)TheGameLoop;
			dwGraphicsLoop = (DWORD)TheGraphicsLoop;

			if(tSettings.bPlayOnline) {

			
			}

			_beginthread(LaunchMonitor,0,NULL);			
			OutputDebugString("SA:MP Inited\n");			
			LOG_INFO("Client attached to the game process");
		}
	}
	else if(DLL_PROCESS_DETACH==fdwReason)
	{
		if(tSettings.bDebug || tSettings.bPlayOnline) {
			OutputDebugString("Process Detached\n");
			if(tSettings.bPlayOnline) {
				
			}

			
		}

		LOG_INFO("Client shutting down");
		Logger_Close();
	}


	return TRUE;
}

//----------------------------------------------------

DWORD dwFogEnabled = 0;
DWORD dwFogColor = 0x00FF00FF;

// Fog is GTA's own business. Overriding it here washed out the sky and the
// distant terrain, so the client no longer forces fog on or off.
BOOL gDisableAllFog = FALSE;

void SetupD3DFog(BOOL bEnable)
{
	float fFogStart = 500.0f;
	float fFogEnd = 700.0f;

	if(pD3DDevice) {
		pD3DDevice->SetRenderState(D3DRS_FOGENABLE, bEnable);
		//pD3DDevice->SetRenderState(D3DRS_FOGCOLOR, dwFogColor);
		pD3DDevice->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
		pD3DDevice->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
		//pD3DDevice->SetRenderState(D3DRS_FOGSTART, *(DWORD*)(&fFogStart));
		//pD3DDevice->SetRenderState(D3DRS_FOGEND, *(DWORD*)(&fFogEnd));
	}
}

//----------------------------------------------------

void _declspec(naked) RwRenderStateSetHook()
{
	_asm mov eax, [esp]
	_asm mov dwSetStateCaller, eax
	_asm mov eax, [esp+4]
	_asm mov dwSetStateOption, eax
	_asm mov eax, [esp+8]
	_asm mov dwSetStateParam, eax

	if(dwSetStateOption == 14) {
		if(dwSetStateParam) {
			SetupD3DFog(TRUE);
			dwFogEnabled = 1;
		} else {
			SetupD3DFog(FALSE);
			dwFogEnabled = 0;
		}
		_asm mov [esp+8], 0 ; no fog
	}

	_asm mov eax, dwOrgRwSetState
	_asm jmp eax
}

//----------------------------------------------------

void HookRwRenderStateSet()
{
	DWORD dwNewRwSetState = (DWORD)RwRenderStateSetHook;

	_asm mov ebx, 0xC97B24
	_asm mov eax, [ebx]
	_asm mov edx, [eax+32]
	_asm mov dwOrgRwSetState, edx
	_asm mov edx, dwNewRwSetState
	_asm mov [eax+32], edx

#ifdef _DEBUG
	sprintf(dbgstr,"HookRwRenderStateSet(0x%X)",dwOrgRwSetState);
	OutputDebugString(dbgstr);
#endif

}

//----------------------------------------------------

void CallRwRenderStateSet(int state, int option)
{
	_asm push option
	_asm push state
	_asm mov ebx, 0xC97B24
	_asm mov eax, [ebx]
	_asm call dword ptr [eax+32]
	_asm add esp, 8
}

//----------------------------------------------------

void SetupGameUI()
{
	if(pGameUI) SAFE_DELETE(pGameUI);

	pGameUI = new CDXUTDialog();
    pGameUI->Init(pDialogResourceManager);
	pGameUI->SetCallback( OnGUIEvent );
	pGameUI->SetLocation(0,0);
	pGameUI->SetSize(pGame->GetScreenWidth(),pGame->GetScreenHeight());


	pGameUI->EnableMouseInput(true);
	pGameUI->EnableKeyboardInput(true);

	if(pChatWindow) pChatWindow->ResetDialogControls(pGameUI);
	if(pCmdWindow) pCmdWindow->ResetDialogControls(pGameUI);

}		

//----------------------------------------------------

void DoInitStuff()
{
	// GAME INIT
	if(!bGameInited)
	{	
		LOG_INFO("Initializing game hooks and UI");

		// Remove the filesystem hooks, since we no longer need them.

		// UninstallFileSystemHooks();

		//timeBeginPeriod(1); // increases the accuracy of Sleep()
		SubclassGameWindow();

		// Grab the real IDirect3D9 * from the game.
		pD3D = (IDirect3D9 *)pGame->GetD3D();

		// Grab the real IDirect3DDevice9 * from the game.
		pD3DDevice = (IDirect3DDevice9 *)pGame->GetD3DDevice();
		D3D9Hook_Install(pD3DDevice);

		// Time passing is stopped by the multiplayer patch even without the
		// explicit call; ret the routine so the in-game clock keeps running.
		*(BYTE *)0x52CF10 = 0xC3;
		LOG_INFO("Patched time passing at 0x52CF10");

		// Create instances of the chat and input classes.
		pDefaultFont = new CFontRender(pD3DDevice);
		pChatWindow = new CChatWindow(pD3DDevice,pDefaultFont->m_pD3DFont);
		pCmdWindow = new CCmdWindow(pD3DDevice);

		// DXUT GUI INITIALISATION
		pDialogResourceManager = new CDXUTDialogResourceManager();
		pDialogResourceManager->OnCreateDevice(pD3DDevice);
		pDialogResourceManager->OnResetDevice();
		
		SetupGameUI();	

		if(tSettings.bPlayOnline) {
			pDeathWindow = new CDeathWindow(pD3DDevice);
			pSpawnScreen = new CSpawnScreen(pD3DDevice);
			//pPlayerTags = new CPlayerTags(pD3DDevice);
			pNewPlayerTags = new CNewPlayerTags(pD3DDevice);
			pScoreBoard = new CScoreBoard(pD3DDevice, FALSE);
			pNetStats = new CNetStats(pD3DDevice);
			pSvrNetStats = new CSvrNetStats(pD3DDevice);
			pHelpDialog = new CHelpDialog(pD3DDevice);

			// The clock keeps running so GTA keeps interpolating the timecycle
			// (sky colours, sunlight); the server time is pinned every frame by
			// CNetGame::Process while HoldTime is active.
		}
		
		pLabel = new CLabel(pD3DDevice, "Verdana", false);

		LOG_INFO("Graphics initialized (%dx%d)", pGame->GetScreenWidth(), pGame->GetScreenHeight());


		// Setting up the commands.
		SetupCommands();
		//HookRwRenderStateSet();


		bGameInited = TRUE;
		return;
	}

	// NET GAME INIT
	if(!bNetworkInited && tSettings.bPlayOnline) {

		pNetGame = new CNetGame(tSettings.szConnectHost,atoi(tSettings.szConnectPort),
				tSettings.szNickName,tSettings.szConnectPass);

		LOG_INFO("Network initialized, connecting to %s:%s", tSettings.szConnectHost, tSettings.szConnectPort);

		bNetworkInited = TRUE;
		return;
	}
}

//----------------------------------------------------

void MarkAsModdedGame()
{
	bGameModded = TRUE;
}

//----------------------------------------------------

DWORD dwLastFrameRateCheck=0;
DWORD dwFrameTime=0;

void TheGraphicsLoop()
{	
	_asm pushad // because we're called from a hook

	DoInitStuff();

	// GTA can recreate its D3D9 device (mode switch, device loss). The overlay
	// hook would then still sit on the old vtable and Present would never fire
	// again, which silently kills chat, tags and screenshots.
	static IDirect3DDevice9 *pLoggedDevice = NULL;
	IDirect3DDevice9 *pCurrentDevice = (IDirect3DDevice9 *)pGame->GetD3DDevice();
	if(pCurrentDevice && pD3DDevice && pCurrentDevice != pD3DDevice && pCurrentDevice != pLoggedDevice) {
		pLoggedDevice = pCurrentDevice;
		LOG_WARN("D3D9 device changed: %p -> %p (overlay hooks are on the old device)",
			(void *)pD3DDevice, (void *)pCurrentDevice);
	}

	static bool bLoggedFirstFrame = false;
	if(!bLoggedFirstFrame) {
		bLoggedFirstFrame = true;
		LOG_INFO("First frame rendered");
	}

	// Diagnostics for the overlay disappearing: menu state and chat pointer.
	static bool bLoggedOverlayState = false;
	if(!bLoggedOverlayState && pNetGame) {
		bLoggedOverlayState = true;
		LOG_INFO("Overlay state: menu=%d chat=%p cmd=%p",
			pGame->IsMenuActive(), (void *)pChatWindow, (void *)pCmdWindow);
	}

	// Process the netgame if it's active.
	if (pNetGame) {
		pNetGame->Process();
		pGame->ForceFrameLimiterOn();
	}

	// We have to call the real Render2DStuff
	// because we overwrote its call to get here.
	_asm popad

	_asm mov edx, ADDR_RENDER2DSTUFF
	_asm call edx

	_asm pushad

	if (bQuitGame) {
		if ((GetTickCount() - dwStartQuitTick) > 1000) {
			if (pNetGame)
			{
				delete pNetGame;
				pNetGame = NULL;
			}
			LOG_INFO("Exiting process");
			Logger_Close();
			ExitProcess(0);
		}
		_asm popad
		return;
	}

	if (pGame) pGame->ProcessInputDisabling();

	//pGame->UpdateFarClippingPlane();
	// this causes invulnerability to car explosions!!
	if (bGameModded == TRUE)
	{
		FORCE_EXIT(0x4);
	}

	_asm popad
}

//----------------------------------------------------


void TheGameLoop()
{	
	_asm pushad
	

	//SetCursor(LoadCursor(NULL,IDC_ARROW));
	//ShowCursor(TRUE);
	//OutputDebugString("---- New Frame ----");

	_asm popad
}

//----------------------------------------------------

void QuitGame()
{
	LOG_INFO("Quit requested");

	if(pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED) {
		pNetGame->GetRakClient()->Disconnect(500);
	}	
	bQuitGame = TRUE;
	dwStartQuitTick = GetTickCount();
}

//----------------------------------------------------

void CALLBACK OnGUIEvent( UINT nEvent, int nControlID, CDXUTControl* pControl, void* pUserContext )
{

	switch( nControlID )
    {
        case IDC_CMDEDIT:
		{
			if(nEvent == EVENT_EDITBOX_STRING) {
				if(pCmdWindow) pCmdWindow->ProcessInput();
			}
			break;
		}
	}
	return;
}

//----------------------------------------------------

void InitSettings()
{
	PCHAR szCmdLine = GetCommandLineA();

	OutputDebugString(szCmdLine);
	OutputDebugString("\n");

	memset(&tSettings,0,sizeof(GAME_SETTINGS));

	while(*szCmdLine) {

		if(*szCmdLine == '-' || *szCmdLine == '/') {
			szCmdLine++;
			switch(*szCmdLine) {
				case 'd':
					tSettings.bDebug = TRUE;
					tSettings.bPlayOnline = FALSE;
					break;
				case 'c':
					tSettings.bPlayOnline = TRUE;
					tSettings.bDebug = FALSE;
					break;
				case 'z':
					szCmdLine++;
					SetStringFromCommandLine(szCmdLine,tSettings.szConnectPass);
					break;
				case 'h':
					szCmdLine++;
					SetStringFromCommandLine(szCmdLine,tSettings.szConnectHost);
					break;
				case 'p':
					szCmdLine++;
					SetStringFromCommandLine(szCmdLine,tSettings.szConnectPort);
					break;
				case 'n':
					szCmdLine++;
					SetStringFromCommandLine(szCmdLine,tSettings.szNickName);
					break;
			}
		}

		szCmdLine++;
	}
}


//----------------------------------------------------

void SetStringFromCommandLine(char *szCmdLine, char *szString)
{
	while(*szCmdLine == ' ') szCmdLine++;
	while(*szCmdLine &&
		  *szCmdLine != ' ' &&
		  *szCmdLine != '-' &&
		  *szCmdLine != '/') 
	{
		*szString = *szCmdLine;
		szString++; szCmdLine++;
	}
	*szString = '\0';
}

//----------------------------------------------------

void d3d9DestroyDeviceObjects()
{
	LOG_DEBUG("D3D9 device lost");
	//if (pPlayerTags)
	//	pPlayerTags->DeleteDeviceObjects();

	pDialogResourceManager->OnDestroyDevice();

	if (pNewPlayerTags)
		pNewPlayerTags->DeleteDeviceObjects();

	if (pScoreBoard)
		pScoreBoard->DeleteDeviceObjects();

	if (pLabel)
		pLabel->DeleteDeviceObjects();

	if (pDefaultFont)
		pDefaultFont->DeleteDeviceObjects();

	if(pSpawnScreen)
		pSpawnScreen->DeleteDeviceObjects();

	if(pDeathWindow && pDeathWindow->m_pD3DFont) pDeathWindow->m_pD3DFont->OnLostDevice();
	if(pDeathWindow && pDeathWindow->m_pWeaponFont) pDeathWindow->m_pWeaponFont->OnLostDevice();
	if(pDeathWindow && pDeathWindow->m_pSprite) pDeathWindow->m_pSprite->OnLostDevice();
	
	if(pChatWindow && pChatWindow->m_pChatTextSprite) pChatWindow->m_pChatTextSprite->OnLostDevice();

	pDialogResourceManager->OnLostDevice();

}

void d3d9RestoreDeviceObjects()
{
	LOG_DEBUG("D3D9 device restored");

	if(pDialogResourceManager) pDialogResourceManager->OnResetDevice();

	//if (pPlayerTags)
	//	pPlayerTags->RestoreDeviceObjects();

	if (pNewPlayerTags)
		pNewPlayerTags->RestoreDeviceObjects();

	if (pScoreBoard)
		pScoreBoard->RestoreDeviceObjects();

	if (pLabel)
		pLabel->RestoreDeviceObjects();

	if (pDefaultFont)
		pDefaultFont->RestoreDeviceObjects();

	if(pSpawnScreen) 
		pSpawnScreen->RestoreDeviceObjects();

	if(pDeathWindow && pDeathWindow->m_pD3DFont) pDeathWindow->m_pD3DFont->OnResetDevice();
	if(pDeathWindow && pDeathWindow->m_pWeaponFont) pDeathWindow->m_pWeaponFont->OnResetDevice();
	if(pDeathWindow && pDeathWindow->m_pSprite) pDeathWindow->m_pSprite->OnResetDevice();

	if(pChatWindow && pChatWindow->m_pChatTextSprite) pChatWindow->m_pChatTextSprite->OnResetDevice();

	pDialogResourceManager->OnCreateDevice(pD3DDevice);
	//pDialogResourceManager->OnResetDevice();
	//SetupGameUI();
}

//----------------------------------------------------