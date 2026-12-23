#pragma once

#include "common.h"
#include "game/fakerw/RenderWare.h"
#include "aimstuff.h"
#include "Camera.h"
#include "game/peds/playerped.h"
#include "game/actors/actor.h"
#include "game/vehicles/vehicle.h"
#include "game/net/ObjectMP.h"
#include "font.h"
#include "game/renderer/textdraw.h"
#include "game/control/scripting.h"
#include "util/util.h"
#include "radarcolors.h"
#include "pad.h"
#include "game/renderer/snapshothelper.h"
#include <queue>
#include <mutex>
#include "game/core/core/Quaternion.h"

class CGame
{
public:
	CGame();
	~CGame();
    bool isRegistrationActive = false;
    CCamera* m_pGameCamera;
    CCamera* GetCamera() { return m_pGameCamera; }

	void Initialize();
	void StartGame();

	void SetMaxStats();
	void ToggleThePassingOfTime(bool bOnOff);
	void EnableClock(bool bEnable);
	void EnableZoneNames(bool bEnable);
	void SetWorldTime(int iHour, int iMinute);
	void GetWorldTime(int *iHour, int *iMinute);
	void SetWorldWeather(int iWeatherID);
	void DisplayHUD(bool bDisp);
	void UpdateCheckpoints();
	uint8_t GetActiveInterior();
	uint8_t GetPedSlotsUsed();
	void PlaySound(int iSound, float fX, float fY, float fZ);
	void RefreshStreamingAt(float x, float y);
    static void QueueTextureScene(float x,float y,float z);
	void DisableTrainTraffic();
	void UpdateGlobalTimer(uint32_t dwTime);
	void SetGravity(float fGravity);
	float FindGroundZForCoord(float fX, float fY, float fZ);

	void DrawGangZone(float fPos[], uint32_t dwColor, uint32_t dwUnk);
	
	uint32_t CreatePickup(int iModel, int iType, float fX, float fY, float fZ, int* pdwindex);
	CObject* NewObject(int iModel, CVector vecPos, CVector vecRot, float fDrawDistance);
    //CObject *
    //NewObject(int iModel, float fPosX, float fPosY, float fPosZ, CVector vecRot,
    //          float fDrawDistance);
	CPlayerPed* NewPlayer(int iSkin, float fX, float fY, float fZ, float fRotation, bool unk, bool bIsNPC);
	bool RemovePlayer(CPlayerPed* pPlayer);

	CVehicle* NewVehicle(int iVehicleType, float fX, float fY, float fZ, float fRotation, bool bAddSiren);

	void DisableMarker(uint32_t dwMarker);

	uint32_t CreateRadarMarkerIcon(uint8_t byteType, float fPosX, float fPosY, float fPosZ, uint32_t dwColor, uint8_t byteStyle);

	bool IsAnimationLoaded(const char* szAnimLib);
	void RequestAnimation(const char* szAnimLib);

	// 0.3.7
	CPlayerPed* FindPlayerPed() {
		if (m_pGamePlayer == nullptr) {
			m_pGamePlayer = new CPlayerPed();
		}
		return m_pGamePlayer;
	}

	bool IsGamePaused();
	bool IsGameLoaded();
	void SetWantedLevel(uint8_t level);
	void EnableStuntBonus(bool bEnable);
	void DisplayGameText(const char* szStr, int iTime, int iSize);
	void AddToLocalMoney(int iAmmount);
	void ResetLocalMoney();
	int GetLocalMoney();
	void DisableEnterExits();

	void SetCheckpointInformation(CVector* vecPos, CVector* vecSize);
	CVector GetCheckpointPosition() const { return m_vecCheckpointPos; }
	void SetRaceCheckpointInformation(uint8_t byteType, CVector *vecPos, CVector* vecNextPos, float fRadius);
	void MakeRaceCheckpoint();
	void DisableRaceCheckpoint();

	void EnableGameInput(bool enable) { m_bInputEnable = enable; };
	bool IsGameInputEnabled() const { return m_bInputEnable; }

	void ToggleCJWalk(bool bUseCJWalk);

	static bool bIsGameExiting;

    static void InjectHooks();

    inline static int32 currArea;
    inline static RwMatrix* m_pWorkingMatrix1;
    inline static RwMatrix* m_pWorkingMatrix2;

    static bool CanSeeOutSideFromCurrArea();

    static void InitialiseOnceBeforeRW();

    static bool InitialiseRenderWare();

    static void PostToMainThread(std::function<void()> task);
    static void ProcessMainThreadTasks();
    static void StopRegistrationScene();
    static inline std::queue<std::function<void()>> tasks;
    static inline std::mutex mtx;
    static void Process();

    CVector m_vecRaceCheckpointPos;
public:
	bool m_bCheckpointsEnabled;
	bool m_bRaceCheckpointsEnabled;

    static uint8_t IsModelLoaded(unsigned int iModelID);
    static void LoadRequestedModels();
private:
	CPlayerPed* m_pGamePlayer;

	bool m_bClockEnabled;
	bool m_bPreloadedVehicleModels[212];

	CVector m_vecCheckpointPos;
	CVector m_vecCheckpointExtent;
	uint32_t m_dwCheckpointMarker;

    CVector m_vecRaceCheckpointNextPos;
	uint8_t m_byteRaceType;
	float m_fRaceCheckpointRadius;
	uint32_t m_dwRaceCheckpointMarker;
	uint32_t m_dwRaceCheckpointHandle;

	bool m_bInputEnable;
};