#include "main.h"
#include "game.h"
#include "net/netgame.h"
#include "vehicle.h"
#include "Streaming.h"
#include "game/custom/VehicleNeon.h"
#include "game/modelinfo/ModelInfo.h"
#include "game/renderer/Shadows.h"

extern CGame* pGame;
extern CNetGame* pNetGame;

bool bInProcessDetachTrailer = false;

CVehicle::CVehicle(int iType, float fX, float fY, float fZ, float fRotation, bool bPreloaded, bool bSiren)
{
	RwMatrix matEnt;
	static CVehicle* pCreatedTrain = nullptr;

	m_pVehicle = nullptr;
	m_dwGTAId = 0;
	m_pTrailer = nullptr;

	if ((iType != TRAIN_PASSENGER_LOCO) &&
		(iType != TRAIN_FREIGHT_LOCO) &&
		(iType != TRAIN_PASSENGER) &&
		(iType != TRAIN_FREIGHT) &&
		(iType != TRAIN_TRAM)) {

        if (!CStreaming::TryLoadModel(iType))
            throw std::runtime_error(OBFUSCATE("Model not loaded"));

		ScriptCommand(&create_car, iType, fX, fY, fZ, &m_dwGTAId);
		ScriptCommand(&set_car_z_angle, m_dwGTAId, fRotation);
		ScriptCommand(&car_gas_tank_explosion, m_dwGTAId, 0);
		ScriptCommand(&set_car_hydraulics, m_dwGTAId, 0);
		ScriptCommand(&toggle_car_tires_vulnerable, m_dwGTAId, 0);

		m_pVehicle = GamePool_Vehicle_GetAt(m_dwGTAId);

		if (m_pVehicle) 
		{
			m_pVehicle->m_nDoorLock = (eCarLock)0;
			m_bIsLocked = false;

			m_pVehicle->GetMatrix(&matEnt);
			matEnt.pos.x = fX;
			matEnt.pos.y = fY;
			matEnt.pos.z = fZ;

			if( GetVehicleSubtype() != VEHICLE_SUBTYPE_BIKE &&
				GetVehicleSubtype() != VEHICLE_SUBTYPE_PUSHBIKE)
				matEnt.pos.z += 0.25f;

			m_pVehicle->SetMatrix((CMatrix&)matEnt);
			m_bPreloaded = bPreloaded;
		}

		//Remove();
		//pGame->RemoveModel(iType, false);
	}
	else if ((iType == TRAIN_PASSENGER_LOCO) ||
		(iType == TRAIN_FREIGHT_LOCO) ||
		(iType == TRAIN_TRAM))
	{
		if (iType == TRAIN_PASSENGER_LOCO) iType = 5;
		else if (iType == TRAIN_FREIGHT_LOCO) iType = 3;
		else if (iType == TRAIN_TRAM) iType = 9;

		uint32_t dwDirection = 0;
		if (fRotation > 180.0f) {
			dwDirection = 1;
		}

        if (!CStreaming::TryLoadModel(TRAIN_PASSENGER_LOCO))
            throw std::runtime_error(OBFUSCATE("Model not loaded"));

        if (!CStreaming::TryLoadModel(TRAIN_PASSENGER))
            throw std::runtime_error(OBFUSCATE("Model not loaded"));

        if (!CStreaming::TryLoadModel(TRAIN_FREIGHT_LOCO))
            throw std::runtime_error(OBFUSCATE("Model not loaded"));

        if (!CStreaming::TryLoadModel(TRAIN_FREIGHT))
            throw std::runtime_error(OBFUSCATE("Model not loaded"));
        if (!CStreaming::TryLoadModel(TRAIN_TRAM))
            throw std::runtime_error(OBFUSCATE("Model not loaded"));

		ScriptCommand(&create_train, iType, fX, fY, fZ, dwDirection, &m_dwGTAId);
		m_pVehicle = GamePool_Vehicle_GetAt(m_dwGTAId);

		pCreatedTrain = m_pVehicle;

		GamePrepareTrain(m_pVehicle);
	}
	else if ((iType == TRAIN_PASSENGER) ||
		(iType == TRAIN_FREIGHT))
	{
		if (!pCreatedTrain)
		{
			m_pVehicle = nullptr;
			return;
		}

		m_dwGTAId = GamePool_Vehicle_GetIndex(m_pVehicle);
		pCreatedTrain = m_pVehicle;
	}
    /*for (size_t i = 0; i < MAX_REPLACED_TEXTURES; i++)
    {
        m_bReplaceTextureStatus[i] = false;
        memset(&(m_szReplacedTextures[i].szOld[0]), 0, MAX_REPLACED_TEXTURE_NAME);
        m_szReplacedTextures[i].pTexture = nullptr;
    }

    m_bReplacedTexture = false;*/

	m_bIsInvulnerable = false;
	m_byteObjectiveVehicle = 0;
	m_bSpecialMarkerEnabled = false;
	m_dwMarkerID = 0;
	//_this->field_6D = 0;
	//_this->field_69 = GetTickCount();
	m_iEngineState = -1;
	m_iLightState = -1;
	m_bDoorsLocked = false;
	m_bHaveColor = false;
	m_bHasBeenDriven = false;
	m_dwTimeSinceLastDriven = GetTickCount();

    m_bWheelSize = false;
    m_bWheelWidth = false;
    m_bWheelAlignmentX = false;
    m_bWheelAlignmentY = false;
    m_bWheelOffsetX = false;
    m_bWheelOffsetY = false;
    m_fWheelOffsetX = 0.0f;
    m_fWheelOffsetY = 0.0f;
    m_fNewOffsetX = 0.0f;
    m_fNewOffsetY = 0.0f;
    m_bWasWheelOffsetProcessedX = true;
    m_bWasWheelOffsetProcessedY = true;
    m_uiLastProcessedWheelOffset = 0;

    m_bShadow = false;
    m_Shadow.pTexture = nullptr;
    neonStage = 0;
    neonType = eNeonTypes::ON_TYPE_DEF;
    m_iTickTurnLight = GetTickCount();
    m_bIsTurnLight = false;
    m_iTurnState = eTurnState::TURN_OFF;
	//_this->field_71 = 0;
	//_this->field_75 = 0;
	//_this->field_8F = 0;
	memset(m_szPlateText, 0, sizeof(m_szPlateText));
}

CVehicle::~CVehicle()
{
	// Do not adopt a recycled pool entry during stream-out.
    if (!m_dwGTAId || !m_pVehicle || GamePool_Vehicle_GetAt(m_dwGTAId) != m_pVehicle)
        m_pVehicle = nullptr;

	if (m_pVehicle) {
        auto modelId = m_pVehicle->m_nModelIndex;
		if(m_dwMarkerID)
		{
			pGame->DisableMarker(m_dwMarkerID);
			m_dwMarkerID = 0;
		}

		RemoveEveryoneFromVehicle();

		if(SirenEnabled()) EnableSiren(false);

		if (m_pTrailer) {
			DetachTrailer();
			m_pTrailer = nullptr;
		}

		int iModel = m_pVehicle->m_nModelIndex;
		if (iModel == 538 || iModel == 537)
		{
			ScriptCommand(&destroy_train, m_dwGTAId);
		}
		else
		{
			ScriptCommand(&destroy_car, m_dwGTAId);
		}

        // The renderer/exit task may still reference the model after destroy_car.
        // Release streaming retention, but let the engine evict it safely.
        if (modelId >= 400 && modelId <= 611 && CModelInfo::GetModelInfo(modelId))
            CStreaming::SetModelIsDeletable(modelId);
        m_pVehicle = nullptr;
        m_dwGTAId = 0;
	}

    if (m_bShadow) {
        if (m_Shadow.pTexture) {
            RwTextureDestroy(m_Shadow.pTexture);
            m_Shadow.pTexture = nullptr;
        }
        m_bShadow = false;
        neonStage = 0;
        neonType = eNeonTypes::ON_TYPE_DEF;
    }
}
void CVehicle::ApplyTexture(const char* szTexture, const char* szNew)
{
    if (IsRetextured(szTexture))
    {
        //RemoveTexture(szTexture);
    }

    uint8_t bID = 255;
    /*for (uint8_t i = 0; i < MAX_REPLACED_TEXTURES; i++)
    {
        if (m_bReplaceTextureStatus[i] == false)
        {
            bID = i;
            break;
        }
    }

    if (bID == 255)
    {
        return;
    }

    m_bReplaceTextureStatus[bID] = true;
    strcpy(&(m_szReplacedTextures[bID].szOld[0]), szTexture);
    m_szReplacedTextures[bID].pTexture = (RwTexture*)LoadTextureFromDB("samp", szNew);

    m_bReplacedTexture = true;*/
}
bool CVehicle::IsRetextured(const char* szOldTexture)
{
   /* for (size_t i = 0; i < MAX_REPLACED_TEXTURES; i++)
    {
        if (m_bReplaceTextureStatus[i])
        {
            if (!strcmp(m_szReplacedTextures[i].szOld, szOldTexture))
            {
                return true;
            }
        }
    }*/
    return false;
}
// 0.3.7
bool CVehicle::IsRCVehicle()
{
	if (m_pVehicle)
	{
		if (GamePool_Vehicle_GetAt(m_dwGTAId))
		{
			int iModel = m_pVehicle->m_nModelIndex;
			if (iModel == 441
				|| iModel == 464
				|| iModel == 465
				|| iModel == 594
				|| iModel == 501
				|| iModel == 564) {
				return true;
			}
		}
	}

	return false;
}
// 0.3.7
float CVehicle::GetHealth()
{
	if (m_pVehicle) {
		return m_pVehicle->fHealth;
	}

	return 0.0f;
}
// 0.3.7
void CVehicle::SetHealth(float fHealth)
{
	if (m_pVehicle) {
		m_pVehicle->fHealth = fHealth;
	}
}
// 0.3.7
int CVehicle::GetVehicleSubtype()
{
	if (m_pVehicle) {
		return ::GetVehicleSubtype(m_pVehicle);
	}

	return 0;
}
// 0.3.7
void CVehicle::AddComponent(int iComponentID)
{
	if (!m_pVehicle || !GamePool_Vehicle_GetAt(m_dwGTAId)) return;
	if (GetVehicleSubtype() != VEHICLE_SUBTYPE_CAR) return;

    if (!CStreaming::TryLoadModel(iComponentID))
        throw std::runtime_error("Model not loaded");

	if (!ScriptCommand(&is_component_available, iComponentID)) {
		return;
	}

	uint32_t dwRet;
	ScriptCommand(&add_car_component, m_dwGTAId, iComponentID, &dwRet);
}
// 0.3.7
void CVehicle::SetPaintJob(uint8_t bytePaintJobID)
{
	if (m_pVehicle && GamePool_Vehicle_GetAt(m_dwGTAId))
	{
		if (GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
		{
			if (bytePaintJobID <= 3) {
                if (m_dwGTAId) ScriptCommand(&change_car_skin, m_dwGTAId, bytePaintJobID);
			}
		}
	}
}
// 0.3.7
void CVehicle::SetColor(uint8_t byteColor1, uint8_t byteColor2)
{
	if (m_pVehicle && GamePool_Vehicle_GetAt(m_dwGTAId))
	{
		m_pVehicle->m_nPrimaryColor = byteColor1;
		m_pVehicle->m_nSecondaryColor = byteColor2;
	}

	m_byteColor1 = byteColor1;
	m_byteColor2 = byteColor2;
	m_bHaveColor = true;
}
// 0.3.7
void CVehicle::DetachTrailer()
{
	bInProcessDetachTrailer = true;
	if (m_pTrailer)
	{
		if (m_dwGTAId && GamePool_Vehicle_GetAt(m_dwGTAId))
		{
			if (m_pTrailer->m_pVehicle)
				ScriptCommand(&detach_trailer_from_cab, m_pTrailer->m_dwGTAId, m_dwGTAId);
		}
	}
}
// 0.3.7
void CVehicle::SetTrailer(CVehicle* pTrailer)
{
	m_pTrailer = pTrailer;
}
// 0.3.7
void CVehicle::LinkToInterior(int iInterior)
{
	if(m_pVehicle)
        m_pVehicle->SetInterior(iInterior);
}

void CVehicle::SetDamageStatus(uint32_t dwPanelDamageStatus, uint32_t dwDoorDamageStatus, uint8_t byteLightDamageStatus)
{

}

void CVehicle::SetTireDamageStatus(uint8_t byteTireDamageStatus)
{

}
// 0.3.7
void CVehicle::RemoveEveryoneFromVehicle()
{
	if (!m_pVehicle) return;
	if (!GamePool_Vehicle_GetAt(m_dwGTAId)) return;

    if (!m_pVehicle) return;
    if(!m_dwGTAId)return;
    if (!GamePool_Vehicle_GetAt(m_dwGTAId)) return;

    if (m_pVehicle->pDriver)
    {
        m_pVehicle->pDriver->RemoveFromVehicle();
    }

    for (int i = 0; i < 7; i++)
    {
        if (m_pVehicle->m_apPassengers[i] != nullptr)
        {
            m_pVehicle->m_apPassengers[i]->RemoveFromVehicle();
        }
    }
}
// 0.3.7
CVehicle* CVehicle::GetTrailer()
{
	if (m_pVehicle)
	{
        CVehicle* pTrailer = m_pVehicle->m_pTrailer;
		if (pTrailer)
		{
			if (pNetGame)
			{
				CVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
				if (pVehiclePool) {
					VEHICLEID TrailerID = pVehiclePool->FindIDFromGtaPtr(pTrailer);
					if (TrailerID != INVALID_VEHICLE_ID)
					{
						return pVehiclePool->GetAt(TrailerID);
					}
				}
			}
		}
	}

	return nullptr;
}
// 0.3.7
CVehicle* CVehicle::GetTractor()
{
	if (!m_pVehicle) return nullptr;

	int iSubType = ::GetVehicleSubtype(m_pVehicle);
	if (iSubType == VEHICLE_SUBTYPE_BIKE
		|| iSubType == VEHICLE_SUBTYPE_BOAT
		|| iSubType == VEHICLE_SUBTYPE_TRAIN
		|| iSubType == VEHICLE_SUBTYPE_PUSHBIKE)
	{
		return nullptr;
	}

    CVehicle* pTractor = m_pVehicle->m_pTowingVehicle;
	if (pTractor)
	{
		if (pNetGame)
		{
			CVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
			if (pVehiclePool)
			{
				VEHICLEID TrailerID = pVehiclePool->FindIDFromGtaPtr(pTractor);
				if (TrailerID != INVALID_VEHICLE_ID)
				{
					return pVehiclePool->GetAt(TrailerID);
				}
			}
		}
	}

	return nullptr;
}
// 0.3.7
float CVehicle::GetTrainSpeed()
{
	//if (m_pVehicle) {
	//	return m_pVehicle->fTrainSpeed;
	//}
	
	return 0.0f;
}
// 0.3.7 (dword -> word)
uint16_t CVehicle::GetHydraThrusters()
{
	//if (m_pVehicle) {
	//	return m_pVehicle->wHydraThrusters;
	//}

	return 0.0f;
}

bool CVehicle::IsLandingGearNotUp()
{
	//if(m_pVehicle)
		//return m_pVehicle->fPlaneLandingGear != 0.0f;

	return 0;
}

float CVehicle::GetBikeLean()
{
	//if (m_pVehicle && GamePool_Vehicle_GetAt(m_dwGTAId))
		//return m_pVehicle->fBikeLean;

	return 0.0f;
}
// 0.3.7
bool CVehicle::IsATrainPart()
{
	if (m_pVehicle)
	{
		int iModelIndex = m_pVehicle->m_nModelIndex;
		if (iModelIndex == 538 || iModelIndex == 570 || iModelIndex == 537 ||
			iModelIndex == 569 || iModelIndex == 449) {
			return true;
		}
	}

	return false;
}
// 0.3.7
bool CVehicle::VerifyInstance()
{
	return m_dwGTAId && m_pVehicle && GamePool_Vehicle_GetAt(m_dwGTAId) == m_pVehicle;
}
// 0.3.7
void CVehicle::SetDoorState(int state)
{
	if (state)
	{
		m_pVehicle->m_nDoorLock = (eCarLock)2;
		m_bDoorsLocked = true;
	}
	else
	{
		m_pVehicle->m_nDoorLock =(eCarLock) 0;
		m_bDoorsLocked = false;
	}
}

void CVehicle::SetComponentOpenState(int iDoor, int iComponent, float fDoorOpenRatio)
{
	if (GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
	{
		ScriptCommand(&set_car_door_rotation_to, m_dwGTAId, iDoor, iComponent, fDoorOpenRatio);
	
	}
}

void CVehicle::OpenWindow(uint8_t component)
{
	if (m_pVehicle) {

	}
}

void CVehicle::CloseWindow(uint8_t component)
{
	if (m_pVehicle) {

	}
}
// 0.3.7
void CVehicle::AttachTrailer()
{
	if (m_pTrailer) {
		ScriptCommand(&put_trailer_on_cab, m_pTrailer->m_dwGTAId, m_dwGTAId);
	}
}
// 0.3.7
void CVehicle::RemoveComponent(int iComponentID)
{
	if (!m_pVehicle || !GamePool_Vehicle_GetAt(m_dwGTAId))
		return;

	ScriptCommand(&remove_component, m_dwGTAId, iComponentID);
}
// 0.3.7
void CVehicle::SetZAngle(float fAngle)
{
	if (GamePool_Vehicle_GetAt(m_dwGTAId)) {
		ScriptCommand(&set_car_z_angle, m_dwGTAId, fAngle);
	}
}
// 0.3.7
bool CVehicle::IsDriverLocalPlayer()
{
	if (m_pVehicle && m_pVehicle->pDriver == GamePool_FindPlayerPed())
		return true;

	return false;
}
// 0.3.7
void CVehicle::SetInvulnerable(bool bInv)
{
	if (m_pVehicle && GamePool_Vehicle_GetAt(m_dwGTAId))
	{
		if (bInv)
		{
			ScriptCommand(&set_car_immunities, m_dwGTAId, 1, 1, 1, 1, 1);
			ScriptCommand(&toggle_car_tires_vulnerable, m_dwGTAId, 0);
			m_bIsInvulnerable = true;
		}
		else
		{
			ScriptCommand(&set_car_immunities, m_dwGTAId, 0, 0, 0, 0, 0);
			ScriptCommand(&toggle_car_tires_vulnerable, m_dwGTAId, 1);
			m_bIsInvulnerable = false;
		}
	}
}
// 0.3.7
bool CVehicle::HasSunk()
{
	if (m_pVehicle) {
		return ScriptCommand(&has_car_sunk, m_dwGTAId);
	}

	return false;
}
// 0.3.7
bool CVehicle::HasADriver()
{
	if (m_pVehicle && GamePool_Vehicle_GetAt(m_dwGTAId))
	{
		if (m_pVehicle->pDriver)
		{
			if (m_pVehicle->pDriver->IsInVehicle() &&
				m_pVehicle->pDriver->m_nPedType == (ePedType)0)
				return true;
		}
	}

	return false;
}

void CVehicle::ApplyEngineState(int iState)
{
	if (!m_pVehicle) return;

	m_iEngineState = iState;

    m_pVehicle->m_nVehicleFlags.bEngineOn = iState;
}

void CVehicle::ApplyLightState(int iState)
{
	if (!m_pVehicle) return;
	//if(iState > 1)
	//	return;

	m_iLightState = iState;
    m_pVehicle->m_nVehicleFlags.bLightsOn = iState;
}
// 0.3.7
void CVehicle::ProcessMarkers()
{
	if(!m_pVehicle || !GamePool_Vehicle_GetAt(m_dwGTAId))
		return;

	if(m_byteObjectiveVehicle)
	{
		if(!m_bSpecialMarkerEnabled)
		{
			if(m_dwMarkerID)
			{
				pGame->DisableMarker(m_dwMarkerID);
				m_dwMarkerID = 0;
			}

			ScriptCommand(&tie_marker_to_car, m_dwGTAId, 1, 3, &m_dwMarkerID);
			ScriptCommand(&set_marker_color, m_dwMarkerID, 1006);
			ScriptCommand(&show_on_radar, m_dwMarkerID, 3);
			m_bSpecialMarkerEnabled = true;
		}

		return;
	}

	if(m_byteObjectiveVehicle && m_bSpecialMarkerEnabled)
	{
		if(m_dwMarkerID)
		{
			pGame->DisableMarker(m_dwMarkerID);
			m_dwMarkerID = 0;

			m_bSpecialMarkerEnabled = false;
		}
	}

	if(m_pVehicle->GetDistanceFromLocalPlayerPed() < 200.0f && GetTractor() == NULL &&
	   !IsOccupied())
	{
		if(!m_dwMarkerID)
		{
			ScriptCommand(&tie_marker_to_car, m_dwGTAId, 1, 2, &m_dwMarkerID);
			ScriptCommand(&set_marker_color, m_dwMarkerID, 1004);
		}
	}

	else if(IsOccupied() || GetTractor() != NULL ||
            m_pVehicle->GetDistanceFromLocalPlayerPed() >= 200.0f)
	{
		if(m_dwMarkerID)
		{
			pGame->DisableMarker(m_dwMarkerID);
			m_dwMarkerID = 0;
		}
	}
}
// 0.3.7
bool CVehicle::IsOccupied()
{
	if (m_pVehicle)
	{
		if (m_pVehicle &&
			(m_pVehicle->m_apPassengers[0] ||
			m_pVehicle->m_apPassengers[1] ||
			m_pVehicle->m_apPassengers[2] ||
			m_pVehicle->m_apPassengers[3] ||
			m_pVehicle->m_apPassengers[4] ||
			m_pVehicle->m_apPassengers[5] ||
			m_pVehicle->m_apPassengers[6])) {
			return true;
		}
	}

	return false;
}

bool CVehicle::IsATowTruck()
{
	if(!m_pVehicle) return false;
	return m_pVehicle->m_nModelIndex == 525;
}

bool CVehicle::IsATrailer()
{
	if(!m_pVehicle) return false;

  	int nModel = m_pVehicle->m_nModelIndex;
	return (nModel == 435 ||
		nModel == 450 || 
		nModel == 584 || 
		nModel == 591 || 
		nModel == 606 || 
		nModel == 607 || 
		nModel == 608 || 
		nModel == 610 || 
		nModel == 611
	);
}

void CVehicle::UpdateDamageStatus(uint32_t dwPanelDamage, uint32_t dwDoorDamage, uint8_t byteLightDamage)
{
	if(m_pVehicle)
	{
		if(GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
		{
			if(!dwPanelDamage && !dwDoorDamage && !byteLightDamage)
			{
				if(GetPanelDamageStatus() || GetDoorDamageStatus() || GetLightDamageStatus())
				{
					// CAutoMobile::Fix
					(( void (*)(CVehicle*))(g_libGTASA + (VER_x32 ? 0x55D5C0 + 1 : 0x67DF0C)))(m_pVehicle);
					return;
				}
			}

			SetDoorDamageStatus(dwDoorDamage);
			SetPanelDamageStatus(dwPanelDamage);
			SetLightDamageStatus(byteLightDamage);

			// CAutomobile::SetupDamageAfterLoad
			(( void (*)(CVehicle*))(g_libGTASA + (VER_x32 ? 0x55D886 + 1 : 0x67E368)))(m_pVehicle);
		}
	}
}

void CVehicle::SetPanelDamageStatus(uint32_t dwPanelStatus)
{
	//if(m_pVehicle && GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
		//m_pVehicle->dwPanelStatus = dwPanelStatus;
}

uint32_t CVehicle::GetPanelDamageStatus()
{
	//if(m_pVehicle && GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
		//return m_pVehicle->dwPanelStatus;

	return 0;
}

void CVehicle::SetDoorDamageStatus(uint32_t dwDoorStatus)
{
	/*if(m_pVehicle && GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
	{
		m_pVehicle->byteDoorStatus[0] = dwDoorStatus & 7;
		m_pVehicle->byteDoorStatus[1] = (dwDoorStatus >> 8) & 7;
		m_pVehicle->byteDoorStatus[2] = (dwDoorStatus >> 16) & 7;
		m_pVehicle->byteDoorStatus[3] = (dwDoorStatus >> 24) & 7;
	}*/
}

uint32_t CVehicle::GetDoorDamageStatus()
{
	/*if(m_pVehicle && GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
	{
		uint32_t dwDoorStatus = (m_pVehicle->byteDoorStatus[0] | (m_pVehicle->byteDoorStatus[1] << 8) | (m_pVehicle->byteDoorStatus[2] << 16) | (m_pVehicle->byteDoorStatus[3] << 24));
		return dwDoorStatus;
	}*/

	return 0;
}

void CVehicle::SetLightDamageStatus(uint8_t byteLightStatus)
{
	//if(m_pVehicle && GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
		//m_pVehicle->dwLightStatus = (uint32_t)byteLightStatus;
}

uint8_t CVehicle::GetLightDamageStatus()
{
	//if(m_pVehicle && GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
		//return (uint8_t)m_pVehicle->dwLightStatus;

	return 0;
}

void CVehicle::SetWheelPoppedStatus(uint8_t byteWheelStatus)
{
	/*if(m_pVehicle)
	{
		if(GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
		{
			m_pVehicle->byteWheelStatus[3] = byteWheelStatus & 1;
			m_pVehicle->byteWheelStatus[2] = (byteWheelStatus >> 1) & 1;
			m_pVehicle->byteWheelStatus[1] = (byteWheelStatus >> 2) & 1;
			m_pVehicle->byteWheelStatus[0] = (byteWheelStatus >> 3) & 1;
		}
		else if(GetVehicleSubtype() == VEHICLE_SUBTYPE_BIKE)
		{
			m_pVehicle->byteBikeWheelStatus[1] = byteWheelStatus & 1;
			m_pVehicle->byteBikeWheelStatus[0] = (byteWheelStatus >> 1) & 1;
		}
	}*/
}

uint8_t CVehicle::GetWheelPoppedStatus()
{
	/*if(m_pVehicle)
	{
		if(GetVehicleSubtype() == VEHICLE_SUBTYPE_CAR)
		{
			uint8_t byteWheelStatus = (m_pVehicle->byteWheelStatus[3] | (m_pVehicle->byteWheelStatus[2] << 1) | (m_pVehicle->byteWheelStatus[1] << 2) | (m_pVehicle->byteWheelStatus[0] << 3));
			return byteWheelStatus;
		}
		else if(GetVehicleSubtype() == VEHICLE_SUBTYPE_BIKE)
		{
			uint8_t byteWheelStatus = (m_pVehicle->byteBikeWheelStatus[1] | (m_pVehicle->byteBikeWheelStatus[0] << 1));
			return byteWheelStatus;
		}
	}*/

	return 0;
}

bool CVehicle::SirenEnabled()
{
	if(!m_pVehicle)
		return m_pVehicle->m_nVehicleFlags.bSirenOrAlarm;

	return false;
}

void CVehicle::EnableSiren(bool bState)
{
	if(!m_pVehicle) return;

	m_pVehicle->m_nVehicleFlags.bSirenOrAlarm = (int)bState;
}

void CVehicle::UpdateColor()
{
	if(m_pVehicle)
	{
		if(m_bHaveColor)
		{
			if(!m_bHasBeenDriven)
			{
				if(m_pVehicle->m_nPrimaryColor != m_byteColor1 || m_pVehicle->m_nSecondaryColor != m_byteColor2)
				{
					m_pVehicle->m_nPrimaryColor = m_byteColor1;
					m_pVehicle->m_nSecondaryColor = m_byteColor2;
				}
			}
		}
	}
}

bool CVehicle::UpdateLastDrivenTime()
{
	if(m_pVehicle)
	{
		if(m_pVehicle->pDriver)
		{
			m_bHasBeenDriven = true;
			m_dwTimeSinceLastDriven = GetTickCount();
			return true;
		}
	}

	return false;
}

void CVehicle::SetCustomShadow(uint8_t r, uint8_t g, uint8_t b, float fSizeX, float fSizeY, const char* szTex)
{
    if (fSizeX == 0.0f || fSizeY == 0.0f)
    {
        m_bShadow = false;

        if (m_Shadow.pTexture)
        {
            RwTextureDestroy(m_Shadow.pTexture);
            m_Shadow.pTexture = nullptr;
        }

        return;
    }

    m_bShadow = true;

    m_Shadow.r = r;
    m_Shadow.g = g;
    m_Shadow.b = b;
    m_Shadow.fSizeX = fSizeX;
    m_Shadow.fSizeY = fSizeY;
    m_Shadow.pTexture = CUtil::LoadTextureFromDB(OBFUSCATE("samp"), szTex);
}

void CVehicle::NeonRender() {
    float v5;
    float v6;
    float v8;
    float v9;
    float v10;
    float v11;
    float v12;
    float v13;
    char v14;
    int v15;
    int v16;
    CVector v17;
    CVector a3;
    CVector v19;

    if(m_bShadow) {
       /* Log("m_bShadow: %s r: %d g: %d b: %d neonType: %d",
            m_bShadow ? "true" : "false",
            neonColor.r,
            neonColor.g,
            neonColor.b,
            static_cast<int>(neonType));*/
        CVehicleModelInfo *pModelInfoStart = static_cast<CVehicleModelInfo *>(CModelInfo::GetModelInfo(
                this->m_pVehicle->m_nModelIndex));

        CVector * m_avDummyPos = pModelInfoStart->m_pVehicleStruct->m_avDummyPos;

        v5 = m_avDummyPos->x;
        v6 = m_avDummyPos->y;
        a3.z = 0.0;
        a3.x = 0.0;
        a3.y = 0.0;
        v19 = m_pVehicle->TransformFromObjectSpace(a3);
        v17.z = 0.0;
        v17.x = 0.0;
        v17.y = -0.5 - v6;
        a3 = m_pVehicle->TransformFromObjectSpace(v17);
        v8 = v19.x;
        v9 = v19.y;
        v10 = a3.x;
        v11 = a3.y;
        v17.y = 0.0;
        v17.z = 0.0;
        v17.x = v5 + 0.2f;
        a3 = m_pVehicle->TransformFromObjectSpace(v17);
        a3.z = v19.z;
        v12 = a3.x - v19.x;
        v13 = a3.y - v19.y;

        a3.y = v19.y;
        a3.x = v19.x;

    }
}

void CVehicle::NeonProcess() {
    if(neonType == eNeonTypes::ON_TYPE_DEF) return;
    if(neonType == eNeonTypes::ON_TYPE_RAINBOW){
        neonColor.RainbowCycle(CTimer::m_snTimeInMillisecondsNonClipped);
    }
}

void CVehicle::SetWheelAlignment(int iWheel, float angle)
{
    if (!m_pVehicle || !m_dwGTAId)
    {
        return;
    }

    if (GetVehicleSubtype() != VEHICLE_SUBTYPE_CAR)
    {
        return;
    }

    if (iWheel == 0)
    {
        m_bWheelAlignmentX = true;
        m_fWheelAlignmentX = (M_PI / 180.0f) * angle;
    }
    else
    {
        m_bWheelAlignmentY = true;
        m_fWheelAlignmentY = (M_PI / 180.0f) * angle;
    }
}

void CVehicle::SetWheelOffset(int iWheel, float offset)
{
    if (GetVehicleSubtype() != VEHICLE_SUBTYPE_CAR)
    {
        return;
    }

    if (iWheel == 0)
    {
        m_bWheelOffsetX = true;
        m_fNewOffsetX = offset;
        m_bWasWheelOffsetProcessedX = false;
    }
    else
    {
        m_bWheelOffsetY = true;
        m_fNewOffsetY = offset;
        m_bWasWheelOffsetProcessedY = false;
    }

    m_uiLastProcessedWheelOffset = GetTickCount();
}

void CVehicle::SetWheelWidth(float fValue)
{
    if (fValue == 20.0f)
    {
        m_bWheelWidth = false;
        return;
    }
    m_bWheelWidth = true;
    m_fWheelWidth = fValue;
}

RwMatrix* RwMatrixMultiplyByVector(CVector* out, RwMatrix* a2, CVector* in);

void CVehicle::ProcessWheelOffset(RwFrame* pFrame, bool bLeft, float fValue, int iID)
{
    CVector vecOffset;
    vecOffset.x = 0.0f - fValue;
    vecOffset.y = 0.0f;
    vecOffset.z = 0.0f;
    if (bLeft)
    {
        vecOffset.x *= -1.0f;
    }

    CVector vecOut;
    RwMatrixMultiplyByVector(&vecOut, &(m_vInitialWheelMatrix[iID]), &vecOffset);

    pFrame->modelling.pos.x = vecOut.x;
    pFrame->modelling.pos.y = vecOut.y;
    pFrame->modelling.pos.z = vecOut.z;
}

void CVehicle::ProcessWheelsOffset()
{
    if (GetTickCount() - m_uiLastProcessedWheelOffset <= 30)
    {
        return;
    }

    if (!m_bWasWheelOffsetProcessedX)
    {
        if (m_bWheelOffsetX)
        {
#if !VER_x32
            RwFrame* pWheelLF = ((RwFrame * (*)(RpClump*, const char*))(g_libGTASA + 0x0045BE78))(m_pVehicle->m_pRwClump, "wheel_lf_dummy"); // GetFrameFromname
            RwFrame* pWheelRF = ((RwFrame * (*)(RpClump*, const char*))(g_libGTASA + 0x0045BE78))(m_pVehicle->m_pRwClump, "wheel_rf_dummy"); // GetFrameFromname
#else
            RwFrame* pWheelLF = ((RwFrame * (*)(RpClump*, const char*))(g_libGTASA + 0x003856F4 + 1))(m_pVehicle->m_pRwClump, "wheel_lf_dummy"); // GetFrameFromname
			RwFrame* pWheelRF = ((RwFrame * (*)(RpClump*, const char*))(g_libGTASA + 0x003856F4 + 1))(m_pVehicle->m_pRwClump, "wheel_rf_dummy"); // GetFrameFromname
#endif
            m_fWheelOffsetX = m_fNewOffsetX;

            ProcessWheelOffset(pWheelLF, true, m_fWheelOffsetX, 0);
            ProcessWheelOffset(pWheelRF, false, m_fWheelOffsetX, 1);

        }
        m_bWasWheelOffsetProcessedX = true;
    }
    if (!m_bWasWheelOffsetProcessedY)
    {
        if (m_bWheelOffsetY)
        {
#if !VER_x32
            RwFrame* pWheelRB = ((RwFrame * (*)(RpClump*, const char*))(g_libGTASA + 0x0045BE78))(m_pVehicle->m_pRwClump, "wheel_rb_dummy"); // GetFrameFromname
            RwFrame* pWheelLB = ((RwFrame * (*)(RpClump*, const char*))(g_libGTASA + 0x0045BE78))(m_pVehicle->m_pRwClump, "wheel_lb_dummy"); // GetFrameFromname
#else
            RwFrame* pWheelRB = ((RwFrame * (*)(RpClump*, const char*))(g_libGTASA + 0x003856F4 + 1))(m_pVehicle->m_pRwClump, "wheel_rb_dummy"); // GetFrameFromname
			RwFrame* pWheelLB = ((RwFrame * (*)(RpClump*, const char*))(g_libGTASA + 0x003856F4 + 1))(m_pVehicle->m_pRwClump, "wheel_lb_dummy"); // GetFrameFromname
#endif

            m_fWheelOffsetY = m_fNewOffsetY;
            ProcessWheelOffset(pWheelRB, false, m_fWheelOffsetY, 2);
            ProcessWheelOffset(pWheelLB, true, m_fWheelOffsetY, 3);
        }
        m_bWasWheelOffsetProcessedY = true;
    }
}

// from CVehicle.cpp
#include "game/renderer/Coronas.h"

void CVehicle::RenderDriverAndPassengers() {
    if(IsRCVehicleModelID())
        return;

    if (pDriver && pDriver->m_nPedState == PEDSTATE_DRIVING) {
        CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x4A6964 + 1 : 0x59D3B8), pDriver);
        // pDriver->Render();
    }

    for (auto& passenger : m_apPassengers) {
        if (passenger && passenger->m_nPedState == PEDSTATE_DRIVING) {
            CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x4A6964 + 1 : 0x59D3B8), passenger);
            // passenger->Render();
        }
    }
}

void CVehicle::SetDriver(CPed* driver) {
    CEntity::ChangeEntityReference(pDriver, driver);

    ApplyTurnForceToOccupantOnEntry(driver);
}

bool CVehicle::AddPassenger(CPed* passenger) {
    ApplyTurnForceToOccupantOnEntry(passenger);

    // Now, find a seat and place them into it
    const auto seats = GetMaxPassengerSeats();

    for(auto & emptySeat : m_apPassengers) {
        emptySeat = passenger;
        CEntity::RegisterReference(emptySeat);
        m_nNumPassengers++;
        return false;
    }

    // No empty seats
    return false;
}

bool CVehicle::AddPassenger(CPed* passenger, uint8 seatIdx) {
    if (m_nVehicleFlags.bIsBus) {
        return AddPassenger(passenger);
    }

    // Check if seat is valid
    if (seatIdx >= m_nMaxPassengers) {
        return false;
    }

    // Check if anyone is already in that seat
    if (m_apPassengers[seatIdx]) {
        return false;
    }

    // Place passenger into seat, and add ref
    m_apPassengers[seatIdx] = passenger;
    CEntity::RegisterReference(m_apPassengers[seatIdx]);
    m_nNumPassengers++;

    return true;
}

void CVehicle::ApplyTurnForceToOccupantOnEntry(CPed* passenger) {
    // Apply some turn force
    switch (m_nVehicleType) {
        case VEHICLE_TYPE_BIKE: {
            ApplyTurnForce(
                    GetUp() * passenger->m_fMass / -50.f,
                    GetForward() / -10.f // Behind the bike
            );
            break;
        }
        default: {
            ApplyTurnForce(
                    CVector{ .0f, .0f, passenger->m_fMass / -5.f },
                    CVector{ CVector2D{passenger->GetPosition() - GetPosition()}, 0.f }
            );
            break;
        }
    }
}

int CVehicle::GetPassengerIndex(const CPed* passenger) {
    for(int i = 0; i <  std::size(m_apPassengers); i++) {
        if(passenger == m_apPassengers[i])
            return i;
    }
    return -1;
}

void CVehicle::AddVehicleUpgrade(int32 modelId) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x0058C66C + 1 : 0x6AFF4C), this, modelId);
}

void CVehicle::RemoveVehicleUpgrade(int32 upgradeModelIndex) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x58CC2C + 1 : 0x6B0718), this, upgradeModelIndex);
}

// 0x6D3000
void CVehicle::SetGettingInFlags(uint8 doorId) {
    m_nGettingInFlags |= doorId;
}

// 0x6D3020
void CVehicle::SetGettingOutFlags(uint8 doorId) {
    m_nGettingOutFlags |= doorId;
}

// 0x6D3040
void CVehicle::ClearGettingInFlags(uint8 doorId) {
    m_nGettingInFlags &= ~doorId;
}

// 0x6D3060
void CVehicle::ClearGettingOutFlags(uint8 doorId) {
    m_nGettingOutFlags &= ~doorId;
}

// ----------------------------------- hooks

void RenderDriverAndPassengers_hook(CVehicle *thiz)
{
    thiz->RenderDriverAndPassengers();
}

void SetDriver_hook(CVehicle *thiz, CPed *pPed)
{
    thiz->SetDriver(pPed);
}

bool CVehicle__GetVehicleLightsStatus_hook(CVehicle *pVehicle)
{
    return pVehicle->GetLightsStatus();
}

void (*CVehicle__DoVehicleLights)(CVehicle* thiz, CMatrix *matVehicle, uint32 nLightFlags);
void CVehicle__DoVehicleLights_hook(CVehicle* thiz, CMatrix *matVehicle, uint32 nLightFlags)
{
    uint8_t old = thiz->m_nVehicleFlags.bEngineOn;
    thiz->m_nVehicleFlags.bEngineOn = 1;
    CVehicle__DoVehicleLights(thiz, matVehicle, nLightFlags);
    thiz->m_nVehicleFlags.bEngineOn = old;
}

bool CVehicle__DoTailLightEffect(CVehicle* thisVehicle, int32_t lightId, CMatrix* matVehicle, int isRight, int forcedOff, uint32_t nLightFlags, int lightsOn) {
	CVehicle* pVehicle = pNetGame->GetVehiclePool()->FindVehicle(thisVehicle);
	if (!pVehicle) {
		return false;
	}

	pVehicle->ProcessTurnLight(isRight, lightId);

	constexpr int REVERSE_LIGHT_OFFSET = 5;

	auto pModelInfoStart = CModelInfo::GetVehicleModelInfo(thisVehicle->m_nModelIndex);
	if (!pModelInfoStart || !pModelInfoStart->m_pVehicleStruct) {
		return false;
	}

	CVector* m_avDummyPos = pModelInfoStart->m_pVehicleStruct->m_avDummyPos;
	auto v = CVector(m_avDummyPos[1]);

	if (!isRight) {
		v.x = -v.x;
	}

	uint8_t alpha = (thisVehicle->m_fBreakPedal > 0) ? 200 : 96;
	if (thisVehicle->GetLightsStatus() || (thisVehicle->m_fBreakPedal > 0 && thisVehicle->pDriver)) {
		CCoronas::RegisterCorona(
				(uintptr) &thisVehicle->m_placement.m_vPosn.y + 2 * lightId + isRight,
				thisVehicle,
				100, 0, 0, alpha,
				&v,
				1.65f,
				70.f,
				eCoronaType::CORONATYPE_HEADLIGHT,
				eCoronaFlareType::FLARETYPE_NONE,
				true,
				false,
				0,
				0.0f,
				false,
				0,
				0,
				15.0f,
				false,
				false
		);
	}

	if(thisVehicle->m_nCurrentGear == 0 && thisVehicle->m_pHandlingData->m_transmissionData.m_fCurrentSpeed < -0.01) {
		CCoronas::RegisterCorona(
				(uintptr) &thisVehicle->m_placement.m_vPosn.y + 2 * lightId + isRight + REVERSE_LIGHT_OFFSET,
				thisVehicle,
				255, 255, 255, 200,
				&v,
				0.7f,
				70.f,
				eCoronaType::CORONATYPE_HEADLIGHT,
				eCoronaFlareType::FLARETYPE_NONE,
				false,
				false,
				0,
				0.0f,
				false,
				0,
				0,
				15.0f,
				false,
				false
		);
	}

	return true;
}

void CVehicle::InjectHooks() {
    // var
    CHook::Write(g_libGTASA + (VER_x32 ? 0x675F10 : 0x849EA8), &CVehicle::m_aSpecialColModel);

    CHook::Redirect("_ZN8CVehicle25RenderDriverAndPassengersEv", &RenderDriverAndPassengers_hook);
    CHook::Redirect("_ZN8CVehicle9SetDriverEP4CPed", &SetDriver_hook);

    CHook::Redirect("_ZN8CVehicle17DoTailLightEffectEiR7CMatrixhhjh", &CVehicle__DoTailLightEffect);
    CHook::InlineHook("_ZN8CVehicle15DoVehicleLightsER7CMatrixj", CVehicle__DoVehicleLights_hook, &CVehicle__DoVehicleLights);
    CHook::Redirect("_ZN8CVehicle22GetVehicleLightsStatusEv", &CVehicle__GetVehicleLightsStatus_hook);
}

bool CVehicle::IsRCVehicleModelID() {
    switch (m_nModelIndex) {
        case 441:
        case 464:
        case 465:
        case 594:
        case 501:
        case 564:
            return true;

        default:
            break;
    }
    return false;
}

#include "../renderer/Coronas.h"
#include "../../java/CSpeedometr.h"

void CVehicle::ProcessTurnLight(int isRight, int lightId) {
	if (m_iTurnState == eTurnState::TURN_OFF) {
		m_bIsTurnLight = false;
		return;
	}

	auto *pModelInfoStart = static_cast<CVehicleModelInfo *>(CModelInfo::GetModelInfo(
			this->m_pVehicle->m_nModelIndex));
	if (!pModelInfoStart || !pModelInfoStart->m_pVehicleStruct) {
		return;
	}

	CVector *m_avDummyPos = pModelInfoStart->m_pVehicleStruct->m_avDummyPos;

	CVector vecFront;
	vecFront.x = m_avDummyPos[0].x;
	vecFront.y = m_avDummyPos[0].y;
	vecFront.z = m_avDummyPos[0].z;

	CVector vecRear;
	vecRear.x = m_avDummyPos[1].x;
	vecRear.y = m_avDummyPos[1].y;
	vecRear.z = m_avDummyPos[1].z;

	if (!isRight) {
		vecFront.x = -vecFront.x;
		vecRear.x = -vecRear.x;
	}

	uint32_t lastTick = GetTickCount();
	bool newTurnState = m_bIsTurnLight;

	if (lastTick - m_iTickTurnLight >= 400) {
		m_iTickTurnLight = lastTick;
		newTurnState = !m_bIsTurnLight;

		if (newTurnState != m_bIsTurnLight) {
			m_bIsTurnLight = newTurnState;

		}
	}

	if (m_bIsTurnLight) {
		bool shouldDraw = false;

		if (m_iTurnState == eTurnState::TURN_ALL) {
			shouldDraw = true;
		} else if (m_iTurnState == eTurnState::TURN_LEFT && !isRight) {
			shouldDraw = true;
		} else if (m_iTurnState == eTurnState::TURN_RIGHT && isRight) {
			shouldDraw = true;
		}

		if (shouldDraw) {
			CCoronas::RegisterCorona(
					(uintptr_t)this->m_pVehicle + lightId + (isRight ? 2 : 1),
					this->m_pVehicle,
					255, 180, 0, 170,
					&vecFront,
					0.5f,
					70.0f,
					eCoronaType::CORONATYPE_HEADLIGHT,
					eCoronaFlareType::FLARETYPE_NONE,
					0, 0, 0, 0.0f, 0, 0.0f, 0, 80.0f, 0, 0
			);

			CCoronas::RegisterCorona(
					(uintptr_t)this->m_pVehicle + lightId + (isRight ? 56 : 55),
					this->m_pVehicle,
					255, 180, 0, 170,
					&vecRear,
					0.5f,
					70.0f,
					eCoronaType::CORONATYPE_HEADLIGHT,
					eCoronaFlareType::FLARETYPE_NONE,
					0, 0, 0, 0.0f, 0, 0.0f, 0, 80.0f, 0, 0
			);

			CVehicle::ProcessShadowLight(this->m_pVehicle, vecFront, isRight, lightId);
		}
	}
}

void CVehicle::ProcessShadowLight(CVehicle* vehicle, CVector coords, int isRight, int id) {
    if(!CShadows::gpShadowHeadLightsTex2) return;

    CMatrix* matrix = vehicle->m_matrix;

    CVector worldPos = matrix->m_pos +
                       (matrix->m_forward * (coords.y * 1.3f)) +
                       (matrix->m_right * coords.x) +
                       (matrix->m_up * coords.z);

    if (!isRight) {
        worldPos -= matrix->m_forward * (coords.y * 2.6f);
    }

    float forwardX = matrix->m_forward.x;
    float forwardY = matrix->m_forward.y;

    float length2D = sqrtf(forwardX * forwardX + forwardY * forwardY);
    if (length2D > 0.0f) {
        forwardX /= length2D;
        forwardY /= length2D;
    }

    if (!isRight) {
        forwardX = -forwardX;
        forwardY = -forwardY;
    }

    float size = fabsf(coords.x);
    float shadowSizeX = size * forwardX * 0.7f;
    float shadowSizeY = size * forwardY * 0.7f;

    auto shadowId = static_cast<uint32_t>(id + isRight + 0x18 + (reinterpret_cast<uintptr_t>(vehicle) & 0xFFFF));

    CShadows::StoreStaticShadow(
            (uintptr_t )vehicle->m_pVehicle + id + isRight + 0x18,
            eShadowType::SHADOW_ADDITIVE,
            CShadows::gpShadowHeadLightsTex2,
            &worldPos,
            shadowSizeX,
            shadowSizeY,
            size * forwardY,
            -(size * forwardX),
            50, 127, 90, 0,
            6.0f, 1.0f, 70.0f, 0, 0.05f
    );
}