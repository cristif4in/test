#include "../buildinfo.h"
#include "IDirect3DDevice9Hook.h"
#include "../main.h"
#include "../game/util.h"
#include "../game/aimstuff.h"
#include "../buildinfo.h"

#include <string>

extern IDirect3DDevice9 *pD3DDevice;
D3DXMATRIX matView, matProj;
extern void d3d9DestroyDeviceObjects();
extern void d3d9RestoreDeviceObjects();

void GetScreenshotFileName(std::string& FileName);
extern BOOL g_bTakeScreenshot;

extern CNetGame *pNetGame;
extern CGame *pGame;
extern CChatWindow *pChatWindow;
extern CCmdWindow *pCmdWindow;
extern CDeathWindow	*pDeathWindow;
extern CSpawnScreen *pSpawnScreen;
extern CNetStats *pNetStats;
extern CSvrNetStats	*pSvrNetStats;
extern CScoreBoard *pScoreBoard;
extern CNewPlayerTags *pNewPlayerTags;
extern CLabel	*pLabel;
extern CHelpDialog	*pHelpDialog;
extern CFontRender *pDefaultFont;

extern CDXUTDialogResourceManager * pDialogResourceManager;
extern CDXUTDialog  * pGameUI;

extern bool	bShowDebugLabels;

extern void DoCheatDataStoring();
extern GAME_SETTINGS tSettings;

typedef float (*FindGroundZForCoord_t)(float x, float y);
static FindGroundZForCoord_t FindGroundZForCoord = (FindGroundZForCoord_t)0x569660;

MATRIX4X4 matPlayer,matTest,matLocal;
D3DXVECTOR3 PlayerPos;

VECTOR vecCam;
VECTOR vecColPoint;
VECTOR vecRemotePlayer;
DWORD dwSavedEBP;

DWORD dwHitEntity = 0;
DWORD *pHitEntity = &dwHitEntity;

// Used by cheat checking
DWORD dwTestPtr=0;
DWORD dwD3DDev=0;

char szBuffer[128];

extern void CallRwRenderStateSet(int state, int option);
extern void SetupD3DFog(BOOL bEnable);

extern DWORD dwD3D9DllBaseAddr;
extern DWORD dwD3D9DllSize;

//-------------------------------------------
void __stdcall RenderPlayerTags()
{
	if(pNetGame && pNetGame->m_bShowPlayerTags)
	{
		pNewPlayerTags->Begin();

		CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
		pGame->FindPlayerPed()->GetMatrix(&matLocal);

		for (int x=0; x < MAX_PLAYERS; x++)
		{
			if (pPlayerPool->GetSlotState(x) == TRUE) // player is in use
			{
				CRemotePlayer* Player = pPlayerPool->GetAt(x);
				if(Player && Player->IsActive() && Player->m_bShowNameTag)
				{
					CPlayerPed* PlayerPed = Player->GetPlayerPed();
					if(PlayerPed && Player->GetDistanceFromLocalPlayer() <= pNetGame->m_fNameTagDrawDistance)
					{	
						if( Player->GetState() == PLAYER_STATE_DRIVER &&
							Player->m_pCurrentVehicle && 
							Player->m_pCurrentVehicle->IsRCVehicle() ) {
								// Use the vehicle pos for RC vehicles
								Player->m_pCurrentVehicle->GetMatrix(&matPlayer);
							} else {
								if(!PlayerPed->IsAdded()) continue;
								PlayerPed->GetMatrix(&matPlayer);
							}						

							// -- LINE OF SIGHT TESTING --

							PlayerPos.x = matPlayer.pos.X;
							PlayerPos.y = matPlayer.pos.Y;
							PlayerPos.z = matPlayer.pos.Z;

							CAMERA_AIM *pCam = GameGetInternalAim();
							dwHitEntity = 0;

							if (pNetGame->m_bNameTagLOS) {
								dwHitEntity = ScriptCommand( &get_line_of_sight,
									PlayerPos.x, PlayerPos.y, PlayerPos.z,
									pCam->pos1x, pCam->pos1y, pCam->pos1z,
									1, 0, 0, 0, 0 );
							}

							if(!pNetGame->m_bNameTagLOS || dwHitEntity) {
								sprintf(szBuffer, "%s(%d)", pPlayerPool->GetPlayerName(x), x);
								pNewPlayerTags->Draw(&PlayerPos,szBuffer,
									Player->GetPlayerColorAsARGB(),
									Player->GetReportedHealth(),Player->GetReportedArmour(),
									Player->GetDistanceFromLocalPlayer());

								// Tags
/*								TAG_INFO *pTagInfo = pPlayerPool->GetPlayerTag(x);
								if (pTagInfo && pTagInfo->bActive) {
									pChatWindow->AddDebugMessage("Drawing player %i's tag.", x);
									PlayerPos.z += 1.5f;
									pNewPlayerTags->Draw(&PlayerPos,pTagInfo->szTag,pTagInfo->dwColor,-1,0,Player->GetDistanceFromLocalPlayer());
								}*/

							}

							// Yeah, it's dirty.. but so is dry-humping a bunch
							/* of naked polygons.
							_asm mov dwSavedEBP, ebp
							_asm pushad
							_asm push 0
							_asm push 0
							_asm push 0
							_asm push 0
							_asm push 0
							_asm push 0
							_asm push 0
							_asm push 1
							_asm push pHitEntity
							_asm push offset vecColPoint
							_asm push offset vecRemotePlayer
							_asm push offset vecCam
							_asm mov ecx, 0x56BA00
							_asm call ecx
							_asm add esp, 48
							_asm popad
							_asm mov ebp, dwSavedEBP*/

					}						
				}
			}
		}

		pNewPlayerTags->End();

		/*
		#ifdef _DEBUG
		CLocalPlayer* pLocalPlayer = pPlayerPool->GetLocalPlayer();
		CPlayerPed* pLocalPlayerPed = pLocalPlayer->GetPlayerPed();
		MATRIX4X4 matLocPlayer;
		pLocalPlayerPed->GetMatrix(&matLocPlayer);
		D3DXVECTOR3 LocPlayerPos;
		LocPlayerPos.x = matLocPlayer.pos.X;
		LocPlayerPos.y = matLocPlayer.pos.Y;
		LocPlayerPos.z = matLocPlayer.pos.Z;
		pNewPlayerTags->Draw(&LocPlayerPos, pPlayerPool->GetLocalPlayerName(), pLocalPlayer->GetPlayerColorAsARGB(), 100.0f, 75.0f, 0.0f);
		#endif*/	

	} // if(pNetGame->m_byteShowPlayerTags)
}

//-----------------------------------------------------------

void __stdcall RenderActorTags()
{
	if(pNetGame && pNetGame->m_bShowPlayerTags)
	{
		pNewPlayerTags->Begin();

		CActorPool* pActorPool = pNetGame->GetActorPool();
		pGame->FindPlayerPed()->GetMatrix(&matLocal);

		for (int x=0; x < MAX_ACTORS; x++)
		{
			if (pActorPool->GetSlotState(x) == TRUE) // actor is in use
			{
				CRemoteActor* pActor = pNetGame->GetActorPool()->GetAt( x );
				if(pActor)
				{
					CActorPed* pActorPed = pActor->GetAtPed();
					if(pActorPed && pActorPed->GetDistanceFromLocalPlayerPed() <= pNetGame->m_fNameTagDrawDistance)
					{	
						/* if( pActorPed->GetState() == PLAYER_STATE_DRIVER &&
							Player->m_pCurrentVehicle && 
							Player->m_pCurrentVehicle->IsRCVehicle() ) {
								// Use the vehicle pos for RC vehicles
								Player->m_pCurrentVehicle->GetMatrix(&matPlayer);
							} else {
								if(!PlayerPed->IsAdded()) continue;
								PlayerPed->GetMatrix(&matPlayer);
							}	*/

						pActorPed->GetMatrix( &matPlayer );

							// -- LINE OF SIGHT TESTING --

							PlayerPos.x = matPlayer.pos.X;
							PlayerPos.y = matPlayer.pos.Y;
							PlayerPos.z = matPlayer.pos.Z;

							CAMERA_AIM *pCam = GameGetInternalAim();
							dwHitEntity = 0;

							if (pNetGame->m_bNameTagLOS) {
								dwHitEntity = ScriptCommand( &get_line_of_sight,
									PlayerPos.x, PlayerPos.y, PlayerPos.z,
									pCam->pos1x, pCam->pos1y, pCam->pos1z,
									1, 0, 0, 0, 0 );
							}

							if(!pNetGame->m_bNameTagLOS || dwHitEntity) {
								sprintf(szBuffer, "%s(%d)", pActorPool->GetAtName(x), x);
								pNewPlayerTags->Draw(&PlayerPos,szBuffer,
									0xFFFF00FF,	-1, -1, pActorPed->GetDistanceFromLocalPlayerPed());
							}
					}						
				}
			}
		}

		pNewPlayerTags->End();
	}
}

//-------------------------------------------------

static void SaveScreenshotToFile()
{
	std::string sFileName;
	GetScreenshotFileName(sFileName);

		// Grab the frame that was just rendered (the render target) instead of the
		// front buffer: the front buffer is the desktop composition and is black
		// or clipped in exclusive fullscreen.
		IDirect3DSurface9 *pRenderTarget = NULL;
		if (FAILED(pD3DDevice->GetRenderTarget(0, &pRenderTarget)) || !pRenderTarget)
		{
			pChatWindow->AddDebugMessage("Unable to save screenshot.");
			LOG_WARN("Screenshot failed: could not get the render target");
		}
		else
		{
			D3DSURFACE_DESC desc;
			pRenderTarget->GetDesc(&desc);

			IDirect3DSurface9 *pSystemMem = NULL;
			HRESULT hr = pD3DDevice->CreateOffscreenPlainSurface(desc.Width, desc.Height,
				desc.Format, D3DPOOL_SYSTEMMEM, &pSystemMem, NULL);

			if (SUCCEEDED(hr) && pSystemMem)
			{
				hr = pD3DDevice->GetRenderTargetData(pRenderTarget, pSystemMem);
				if (SUCCEEDED(hr))
					hr = D3DXSaveSurfaceToFileA(sFileName.c_str(), D3DXIFF_PNG, pSystemMem, NULL, NULL);

				if (SUCCEEDED(hr))
				{
					pChatWindow->AddInfoMessage("Screenshot Taken - %s", sFileName.c_str());
					LOG_INFO("Screenshot saved: %s (%ux%u)", sFileName.c_str(), desc.Width, desc.Height);
				}
				else
				{
					pChatWindow->AddDebugMessage("Unable to save screenshot.");
					LOG_WARN("Screenshot failed: 0x%08X while copying/saving %s", hr, sFileName.c_str());
				}

				pSystemMem->Release();
			}
			else
			{
				pChatWindow->AddDebugMessage("Unable to save screenshot.");
				LOG_WARN("Screenshot failed: could not create a %ux%u system memory surface (0x%08X)",
					desc.Width, desc.Height, hr);
			}

			pRenderTarget->Release();
		}
	}

//----------------------------------------------------
// Interface hooks. Only the slots we need are replaced in the real device's
// vtable, so the game keeps its own device pointer and every other call goes
// straight into d3d9.dll.

typedef HRESULT (__stdcall *PresentFn)(IDirect3DDevice9 *, CONST RECT *, CONST RECT *, HWND, CONST RGNDATA *);
typedef HRESULT (__stdcall *EndSceneFn)(IDirect3DDevice9 *);
typedef HRESULT (__stdcall *ResetFn)(IDirect3DDevice9 *, D3DPRESENT_PARAMETERS *);

static PresentFn	pPresentOriginal	= NULL;
static EndSceneFn	pEndSceneOriginal	= NULL;
static ResetFn		pResetOriginal		= NULL;
static void		  **ppDeviceVtable		= NULL;

HRESULT __stdcall Hooked_Present(IDirect3DDevice9 *pDevice, CONST RECT* pSourceRect, CONST RECT* pDestRect, HWND hDestWindowOverride, CONST RGNDATA* pDirtyRegion)
{
	// Save the whole device state and put it back after the overlay is drawn,
	// otherwise GTA renders the next frame with our text/draw state.
	IDirect3DStateBlock9 *pOverlayStateBlock = NULL;
	pDevice->CreateStateBlock(D3DSBT_ALL, &pOverlayStateBlock);

	if(!pGame->IsMenuActive())
	{
		if(pNetGame)
		{

			CVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
			CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();

			/*
			if (GetAsyncKeyState(VK_F10)&1)
			{
				pNewPlayerTags->m_DrawPlayerIDs = !pNewPlayerTags->m_DrawPlayerIDs;
			}*/

			RenderPlayerTags();
			RenderActorTags();
			
			// BUILD INFORMATION
			RECT rBuild;
			rBuild.top		= pGame->GetScreenHeight() - 20;
			rBuild.left		= 15;
			pDefaultFont->RenderText(BUILD_INFO, rBuild.left, rBuild.top, 0xDDFFFFFF);
			
			if(bShowDebugLabels)
			{
				for (VEHICLEID x=0; x < MAX_VEHICLES; x++)
				{
					if (pVehiclePool->GetSlotState(x) == TRUE)
					{
						CVehicle* Vehicle = pVehiclePool->GetAt(x);
						if (Vehicle && Vehicle->GetDistanceFromLocalPlayerPed() <= 20.0f)
						{
							MATRIX4X4 matVehicle;
							Vehicle->GetMatrix(&matVehicle);
							D3DXVECTOR3 vVehiclePos;
							vVehiclePos.x = matVehicle.pos.X;
							vVehiclePos.y = matVehicle.pos.Y;
							vVehiclePos.z = matVehicle.pos.Z;
							char label[255];
							sprintf(label, "[id: %d, type: %d Health: %.1f preloaded: %u]\nDistance: %.2fm\nTrailer: %X\nUndriven by: %s\ncPos: %.3f,%.3f,%.3f\nsPos: %.3f,%.3f,%.3f",
								x,
								Vehicle->GetModelIndex(), Vehicle->GetHealth(), pGame->m_byteKeepLoadedVehicles[Vehicle->GetModelIndex()-400],
								Vehicle->GetDistanceFromLocalPlayerPed(),
								Vehicle->m_pVehicle->dwTrailer,
								pPlayerPool->GetPlayerName(pVehiclePool->GetLastUndrivenID(x)),
								matVehicle.pos.X,matVehicle.pos.Y,matVehicle.pos.Z,
								pVehiclePool->m_vecSpawnPos[x].X,pVehiclePool->m_vecSpawnPos[x].Y,pVehiclePool->m_vecSpawnPos[x].Z);
                            
							pLabel->Draw(&vVehiclePos, label, 0xFF358BD4);
						}
					}
				}

				/*
				for (BYTE x=0; x < MAX_PLAYERS; x++)
				{
					if (pPlayerPool->GetSlotState(x) == TRUE)
					{
						CPlayerPed*	PlayerPed = pPlayerPool->GetAt(x)->GetPlayerPed();
						if (PlayerPed && PlayerPed->GetDistanceFromLocalPlayerPed() <= 80.0f)
						{
							MATRIX4X4 matPlayer;
							PlayerPed->GetMatrix(&matPlayer);
							D3DXVECTOR3 vPlayerPos;
							vPlayerPos.x = matPlayer.pos.X;
							vPlayerPos.y = matPlayer.pos.Y;
							vPlayerPos.z = matPlayer.pos.Z+0.5f;
							char label[255];
							sprintf(label, "Offset: %X\nPlayer [id: %d]\nHealth: %.1f\n Distance: %.2fm\nAction: %d",
								PlayerPed->m_pEntity,
								x,
								PlayerPed->GetHealth(),
								PlayerPed->GetDistanceFromLocalPlayerPed(),
								PlayerPed->GetActionTrigger());
							pLabel->Draw(&vPlayerPos, label, 0xFF358BD4);
						}
					}
				}*/
			}	
		}


		// Scoreboard
		if(pNetGame && !pCmdWindow->isEnabled() &&
			((GetAsyncKeyState(VK_TAB) && !pCmdWindow->isEnabled()) || pNetGame->GetGameState() == GAMESTATE_RESTARTING))
		{
			pGame->DisplayHud(FALSE);
//			pScoreBoard->Draw();
		}		
		// Help Dialog
		else if(pNetGame && GetAsyncKeyState(VK_F1))
		{
			pGame->DisplayHud(FALSE);
			pHelpDialog->Draw(); 
		} 
		// Net Statistics
		else if(pNetGame && GetAsyncKeyState(VK_F5) && pNetGame->GetGameState() == GAMESTATE_CONNECTED)
		{
			pGame->DisplayHud(FALSE);
			pNetStats->Draw(); 
		} 
		// Server Net Statistics
		else if(pNetGame && GetAsyncKeyState(VK_F10))
		{
			pGame->DisplayHud(FALSE);
			pSvrNetStats->Draw(); 
		} 
		else
		{
			pGame->DisplayHud(TRUE);
			if(pGameUI) pGameUI->OnRender(10.0f);
			if(pSpawnScreen) pSpawnScreen->Draw();
			if(pChatWindow) pChatWindow->Draw();
			if(pCmdWindow) pCmdWindow->Draw();
			if(pDeathWindow) pDeathWindow->Draw();
		}

#ifndef _DEBUG
		if(tSettings.bDebug)
			GameDebugDrawDebugScreens();
#else
			GameDebugDrawDebugScreens();
#endif
		
	} 
	else if (pGame->IsMenuActive())
	{
		if (pNetGame && (*(int*)0xBA6774 != 0) && GetAsyncKeyState(VK_RBUTTON)&1)
		{
			// ty to Racer_S for this
			float mapX, mapY;
			for(int i=0; i<(0xAF*0x28); i+=0x28) {
				if (*(short*)(0xBA873D + i) == 4611) {
					float* pos = (float*)(0xBA86F8 + 0x28 + i);
					mapX = *pos;
					mapY = *(pos+1);
				}
			}
			RakNet::BitStream bsSend;
			bsSend.Write(mapX);
			bsSend.Write(mapY);
			bsSend.Write(FindGroundZForCoord(mapX, mapY)+2.0f);

			pNetGame->GetRakClient()->RPC(&RPC_AdminMapTeleport,&bsSend,HIGH_PRIORITY,RELIABLE,0, FALSE, UNASSIGNED_NETWORK_ID, NULL);
		}
	}
	

	

#ifndef _DEBUG
	DoCheatDataStoring();
#endif

	// Captured here, after the chat, command box, build tag and player tags are
	// drawn, so the saved image matches what is on screen.
	if(pOverlayStateBlock) {
		pOverlayStateBlock->Apply();
		pOverlayStateBlock->Release();
	}

	if (g_bTakeScreenshot)
	{
		g_bTakeScreenshot = FALSE;
		SaveScreenshotToFile();
	}

	return pPresentOriginal(pDevice, pSourceRect, pDestRect, hDestWindowOverride, pDirtyRegion);
}
//----------------------------------------------------

static HRESULT __stdcall Hooked_EndScene(IDirect3DDevice9 *pDevice)
{
	if(GetAsyncKeyState(VK_F3)) {
		SaveCameraRaster("test.bmp");
	}

	return pEndSceneOriginal(pDevice);
}

//----------------------------------------------------

static HRESULT __stdcall Hooked_Reset(IDirect3DDevice9 *pDevice, D3DPRESENT_PARAMETERS *pPresentationParameters)
{
	d3d9DestroyDeviceObjects();

	HRESULT hr = pResetOriginal(pDevice, pPresentationParameters);

	if(SUCCEEDED(hr)) {
		d3d9RestoreDeviceObjects();
	}

	return hr;
}

//----------------------------------------------------

static void WriteVtableSlot(int iIndex, void *pNewFunction, void **ppOriginal, const char *szName)
{
	DWORD dwOldProtect = 0;

	*ppOriginal = ppDeviceVtable[iIndex];

	if(!VirtualProtect(&ppDeviceVtable[iIndex], sizeof(void *), PAGE_EXECUTE_READWRITE, &dwOldProtect)) {
		LOG_ERROR("D3D9 hook: cannot unprotect %s slot %d (error %lu)", szName, iIndex, GetLastError());
		return;
	}

	ppDeviceVtable[iIndex] = pNewFunction;

	VirtualProtect(&ppDeviceVtable[iIndex], sizeof(void *), dwOldProtect, &dwOldProtect);
	FlushInstructionCache(GetCurrentProcess(), &ppDeviceVtable[iIndex], sizeof(void *));

	LOG_INFO("D3D9 hook: %s slot %d -> %p (was %p)", szName, iIndex, pNewFunction, *ppOriginal);
}

void D3D9Hook_Install(IDirect3DDevice9 *pDevice)
{
	if(!pDevice) {
		LOG_ERROR("D3D9 hook: no device to hook");
		return;
	}

	if(ppDeviceVtable) {
		LOG_DEBUG("D3D9 hook: already installed");
		return;
	}

	ppDeviceVtable = *(void ***)pDevice;

	WriteVtableSlot(16, (void *)Hooked_Reset, (void **)&pResetOriginal, "Reset");
	WriteVtableSlot(17, (void *)Hooked_Present, (void **)&pPresentOriginal, "Present");
	WriteVtableSlot(42, (void *)Hooked_EndScene, (void **)&pEndSceneOriginal, "EndScene");

	LOG_INFO("D3D9 hook installed on device %p", pDevice);
}
