#include "../main.h"
#include "game/core/game.h"
#include "game/core/ConnectionScenePolicy.h"
#include "netgame.h"
#include "../gui/gui.h"
#include "../audiostream.h"
#include "../java/CHud.h"

// voice
#include "../voice/MicroIcon.h"
#include "../voice/SpeakerList.h"
#include "../voice/Network.h"
#include "java/jniutil.h"
#include "java/CSpeedometr.h"
#include "game/custom/GPS.h"
#include <chrono>
#include "game/custom/AdminTracer.h"

//#define AUTH_BS "39FB2DEEDB49ACFB8D4EECE6953D2507988CCCF4410"//main
#define AUTH_BS "E02262CF28BC542486C558D4BE9EFB716592AFAF8B"

#define RPC_SPAWN_SELECT 0x36

extern CGUI *pGUI;
extern CGame* pGame;
extern CJavaWrapper* g_pJavaWrapper;
extern CAudioStream* pAudioStream;
//extern CVoice* pVoice;

int iNetModeNormalOnFootSendRate = 30;
int iNetModeNormalInCarSendRate = 30;
int iNetModeFiringSendRate = 30;
int iNetModeSendMultiplier = 2;

void RegisterRPCs(RakClientInterface *pRakClient);
void UnregisterRPCs(RakClientInterface *pRakClient);
void RegisterScriptRPCs(RakClientInterface *pRakClient);
void UnregisterScriptRPCs(RakClientInterface *pRakClient);

void InstallVehicleEngineLightPatches();

// 0.3.7
unsigned char GetPacketID(Packet *p)
{
	if (p == 0) return 255;

	if ((unsigned char)p->data[0] == ID_TIMESTAMP)
		return (unsigned char)p->data[sizeof(unsigned char) + sizeof(unsigned long)];
	else
		return (unsigned char)p->data[0];
}

extern CJavaWrapper *pJavaWrapper;
extern void AxiomWheelRead(const char*,int);
extern void AxiomWheelReset();
extern void AxiomStyleRead(const char*,int);
extern void AxiomStyleGui(const char*,int);
extern void AxiomStyleReset();
extern void AxiomTuneRead(const char*,int);
extern void AxiomTuneReset();

// V47: green-zone immunity is controlled only by the server's world-status GUI.
// Execute on the same game thread as Packet_CustomRPC/Process. Preserve pre-zone proofs.
namespace {
    bool zoneRequested = false;
    CPed* zonePed = nullptr;
    bool savedProofs[5] = {};
    void ApplyZoneProtection() {
        if (!zoneRequested && !zonePed) return;
        if (!pGame) { zonePed = nullptr; return; }
        CPlayerPed* wrapper = pGame->FindPlayerPed();
        CPed* ped = wrapper ? wrapper->m_pPed : nullptr;
        if (!ped || GamePool_Ped_GetAt(wrapper->m_dwGTAId) != ped) {
            zonePed = nullptr;
            return;
        }
        if (zonePed != ped) zonePed = nullptr;
        if (!zoneRequested) {
            if (zonePed) wrapper->SetImmunities(savedProofs[0], savedProofs[1], savedProofs[2], savedProofs[3], savedProofs[4]);
            zonePed = nullptr;
            return;
        }
        if (wrapper->IsDead()) return;
        if (!zonePed) {
            savedProofs[0] = ped->physicalFlags.bBulletProof;
            savedProofs[1] = ped->physicalFlags.bFireProof;
            savedProofs[2] = ped->physicalFlags.bExplosionProof;
            savedProofs[3] = ped->physicalFlags.bCollisionProof;
            savedProofs[4] = ped->physicalFlags.bMeleeProof;
            zonePed = ped;
            wrapper->SetImmunities(1, 1, 1, 1, 1);
        } else if (!ped->physicalFlags.bBulletProof || !ped->physicalFlags.bFireProof ||
                   !ped->physicalFlags.bExplosionProof || !ped->physicalFlags.bCollisionProof ||
                   !ped->physicalFlags.bMeleeProof) {
            wrapper->SetImmunities(1, 1, 1, 1, 1);
        }
    }
    void ClearZoneProtection() { zoneRequested = false; ApplyZoneProtection(); }
    void ReadZoneStatus(const char* bytes, size_t length) {
        auto json = nlohmann::json::parse(bytes, bytes + length, nullptr, false);
        if (!json.is_object()) return;
        const auto close = json.find("c");
        if (close != json.end() && close->is_number_integer() && *close == 1) { ClearZoneProtection(); GPS::SetServerRouteActive(false); return; }
        const auto gps = json.find("gps");
        if (gps != json.end() && gps->is_number_integer()) GPS::SetServerRouteActive(*gps > 0);
        const auto active = json.find("zone");
        if (active == json.end() || !active->is_number_integer()) return;
        zoneRequested = (*active == 1);
        ApplyZoneProtection();
    }
}

CNetGame::CNetGame(const char* szHostOrIp, int iPort, const char *szPlayerName, const char* szPass)
{
	Log("CNetGame initializing..");

	// voice
	Network::OnRaknetConnect(szHostOrIp, iPort);

	//Log("Voice connect %s:%d", szHostOrIp, iPort);
	//Log("Voice connect %s:%d", szHostOrIp, iPort);
	//Log("Voice connect %s:%d", szHostOrIp, iPort);

	m_pNetSet = new NET_SETTINGS;
	memset(m_szHostName, 0, 256);
	memset(m_szHostOrIp, 0, 256);

	strcpy(m_szHostName, "LIVE RUSSIA");
	strncpy(m_szHostOrIp, szHostOrIp, sizeof(m_szHostOrIp));
	m_iPort = iPort;

	m_pRakClient = RakNetworkFactory::GetRakClientInterface();
	InitializePools();

	GetPlayerPool()->SetLocalPlayerName(szPlayerName);

	RegisterRPCs(m_pRakClient);
	RegisterScriptRPCs(m_pRakClient);
	m_pRakClient->SetPassword(szPass);

	memset(m_dwMapIcon, 0, sizeof(m_dwMapIcon));

	pGame->EnableClock(false);
	pGame->EnableZoneNames(false);

	m_pNetSet->iDeathDropMoney = 0;
	m_pNetSet->iSpawnsAvailable = 0;
	m_pNetSet->bNameTagLOS = 0;
	m_pNetSet->byteHoldTime = true;
	m_pNetSet->bUseCJWalk = 0;
	m_pNetSet->bDisableInteriorEnterExits = 0;
	m_pNetSet->bZoneNames = false;
	m_pNetSet->bInstagib = false;
	m_pNetSet->fNameTagDrawDistance = 70.0f;
	m_pNetSet->bFriendlyFire = true;
	m_pNetSet->byteWorldTime_Hour = 12;
	m_pNetSet->byteWorldTime_Minute = 0;
	m_pNetSet->byteWeather = 1;
	m_pNetSet->fGravity = 0.008f;

	m_bNameTagStatus = true;

	m_dwLastConnectAttempt = GetTickCount();
	SetGameState(GAMESTATE_WAIT_CONNECT);
	m_bLanMode = false;

    pJavaWrapper->HideLoadingScreen();

    const char* sampVer = SAMP_VERSION;
    if(pSettings)
        sampVer = pSettings->Get().szVersion;

	//if (pGUI) pGUI->AddDebugMessage("{FFFFFF}SA-MP {B9C9BF}%s {FFFFFF}Started", sampVer);
}
// 0.3.7
CNetGame::~CNetGame()
{
    AdminTracer::Clear();
    ClearZoneProtection();
    AxiomTuneReset(); AxiomStyleReset(); AxiomWheelReset();
    GPS::SetServerRouteActive(false);
    GPS::Set(CVector(0,0,0), false);
    if (pJavaWrapper) pJavaWrapper->ResetServerGui();
	// voice
	//Network::OnRaknetDisconnect();

	m_pRakClient->Disconnect(0);
	UnregisterRPCs(m_pRakClient);
	UnregisterScriptRPCs(m_pRakClient);
	RakNetworkFactory::DestroyRakClientInterface(m_pRakClient);

	UninitializePools();

	if (m_pNetSet) {
		delete m_pNetSet;
		m_pNetSet = nullptr;
	}
}

void CNetGame::InitializePools()
{
	m_pPools = new NET_POOLS;
	m_pPools->pPlayerPool = new CPlayerPool();
	m_pPools->pVehiclePool = new CVehiclePool();
	m_pPools->pGangZonePool = new CGangZonePool();
	m_pPools->pPickupPool = new CPickupPool();
	m_pPools->pObjectPool = new CObjectPool();
	m_pPools->pTextLabelPool = new C3DTextLabelPool();
	m_pPools->pTextDrawPool = new CTextDrawPool();
	m_pPools->pActorPool = new CActorPool();
}

void CNetGame::UninitializePools()
{
	if (m_pPools->pPlayerPool) {
		delete m_pPools->pPlayerPool;
		m_pPools->pPlayerPool = nullptr;
	}

	if (m_pPools->pVehiclePool) {
		delete m_pPools->pVehiclePool;
		m_pPools->pVehiclePool = nullptr;
	}

	if (m_pPools->pGangZonePool) {
		delete m_pPools->pGangZonePool;
		m_pPools->pGangZonePool = nullptr;
	}

	if (m_pPools->pPickupPool) {
		delete m_pPools->pPickupPool;
		m_pPools->pPickupPool = nullptr;
	}

	if (m_pPools->pObjectPool) {
		delete m_pPools->pObjectPool;
		m_pPools->pObjectPool = nullptr;
	}

	if (m_pPools->pTextLabelPool) {
		delete m_pPools->pTextLabelPool;
		m_pPools->pTextLabelPool = nullptr;
	}

	if (m_pPools->pTextDrawPool) {
		delete m_pPools->pTextDrawPool;
		m_pPools->pTextDrawPool = nullptr;
	}

	if (m_pPools->pActorPool) {
		delete m_pPools->pActorPool;
		m_pPools->pActorPool = nullptr;
	}

	if (m_pPools) {
		delete m_pPools;
		m_pPools = nullptr;
	}

	if (m_pNetSet) {
		delete m_pNetSet;
		m_pNetSet = nullptr;
	}
}
bool createdCar = false;
int last_process_cnetgame = 0;
void CNetGame::Process()
{
    PumpNetwork();
    // 30 fps for simulation and pools; not for networking.
    if (GetTickCount() - last_process_cnetgame >= 1000 / 30) {
        last_process_cnetgame = GetTickCount();
	} else {
        return;
    }
    CSpeedometr::update();
    ApplyZoneProtection();

    // server checkpoints update
    /*if(pGame->m_bCheckpointsEnabled) {
        CPlayerPed *pPlayerDed = GetPlayerPool()->GetLocalPlayer()->GetPlayerPed();
        if (pPlayerDed)
        {
            ScriptCommand(&is_actor_near_point_3d,pPlayerDed->m_dwGTAId,
                          pGame->m_vecCheckpointPos.x,
                          pGame->m_vecCheckpointPos.y,
                          pGame->m_vecCheckpointPos.z,
                          pGame->m_vecCheckpointExtent.x,
                          pGame->m_vecCheckpointExtent.y,
                          pGame->m_vecCheckpointExtent.z,
                          1);
        }
    }*/

	if (m_pNetSet->byteHoldTime) {
		pGame->SetWorldTime(m_pNetSet->byteWorldTime_Hour, m_pNetSet->byteWorldTime_Minute);
	}

	//pGame->PreloadObjectsAnims();

	if (GetGameState() == GAMESTATE_CONNECTED) {
		ProcessPools();
	}
	else {
        CPlayerPed* pPlayerPed = pGame->FindPlayerPed();
        if (pPlayerPed && pPlayerPed->m_pPed) {
            if (pPlayerPed->IsInVehicle()) {
                pPlayerPed->RemoveFromVehicleAndPutAt(ConnectionScene::PedX, ConnectionScene::PedY, ConnectionScene::PedZ);
            } else {
                pPlayerPed->m_pPed->SetPosn(ConnectionScene::PedX, ConnectionScene::PedY, ConnectionScene::PedZ);
            }
        }
        CCamera::SetPosition(ConnectionScene::CameraX, ConnectionScene::CameraY, ConnectionScene::CameraZ, 0.0f, 0.0f, 0.0f);
        CCamera::LookAtPoint(ConnectionScene::LookX, ConnectionScene::LookY, ConnectionScene::LookZ, 2);
        pGame->SetWorldWeather(m_pNetSet->byteWeather);
        pGame->DisplayHUD(false);
        CHud::toggleAll(false, true);
	}
    // Only start after Play was requested by Java; keep RakNet on the game thread.
    if (m_connectRequested.load(std::memory_order_acquire) &&
        GetGameState() == GAMESTATE_WAIT_CONNECT &&
        (!m_connectAttemptStarted ||
         GetTickCount() - static_cast<uint32_t>(m_dwLastConnectAttempt) >= 3000u)) {
        TryConnecting();
    }
}

void CNetGame::PumpNetwork()
{
    const uint64_t now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
    if (!m_pRakClient || pollingNetwork || (lastNetworkPollMs && now - lastNetworkPollMs < 33)) return;
    lastNetworkPollMs = now;
    pollingNetwork = true;
    UpdateNetwork();
    pollingNetwork = false;
}

void CNetGame::UpdateNetwork()
{
	bool breakStatus = false;
	Packet *pkt = nullptr;
	unsigned char packetIdentifier;

	while (pkt = m_pRakClient->Receive())
	{
		packetIdentifier = GetPacketID(pkt);

		switch (packetIdentifier) {
            case ID_AUTH_KEY:
                Packet_AuthKey(pkt);
                break;

            case ID_CONNECTION_ATTEMPT_FAILED:
                Packet_ConnectAttemptFailed(pkt);
                break;

            case ID_NO_FREE_INCOMING_CONNECTIONS:
                Packet_NoFreeIncomingConnections(pkt);
                break;

            case ID_DISCONNECTION_NOTIFICATION:
                Packet_DisconnectionNotification(pkt);
                //SetGameState(GAMESTATE_WAIT_CONNECT);
                break;

            case ID_CONNECTION_LOST:
                Packet_ConnectionLost(pkt);
                break;

            case ID_CONNECTION_REQUEST_ACCEPTED:
                Packet_ConnectionSucceeded(pkt);
                break;

            case ID_FAILED_INITIALIZE_ENCRIPTION:
                Packet_FailedInitializeEncription(pkt);
                break;

            case ID_CONNECTION_BANNED:
                Packet_ConnectionBanned(pkt);
                SetGameState(GAMESTATE_WAIT_CONNECT);
                break;

            case ID_INVALID_PASSWORD:
                Packet_InvalidPassword(pkt);
                break;

            case ID_VEHICLE_SYNC:
                Packet_VehicleSync(pkt);
                break;

            case ID_AIM_SYNC:
                Packet_AimSync(pkt);
                break;

            case ID_BULLET_SYNC:
                Packet_BulletSync(pkt);
                break;

            case ID_PLAYER_SYNC:
                Packet_PlayerSync(pkt);
                break;

            case ID_MARKERS_SYNC:
                Packet_MarkerSync(pkt);
                break;

            case ID_UNOCCUPIED_SYNC:
                Packet_UnoccupiedSync(pkt);
                break;

            case ID_TRAILER_SYNC:
                Packet_TrailerSync(pkt);
                break;

            case ID_PASSENGER_SYNC:
                Packet_PassengerSync(pkt);
                break;

            case Network::kRaknetPacketId: {
                Network::OnRaknetReceive(pkt);
                break;
            }

            case 251:
                Packet_CustomRPC(pkt);
                break;
        }

		// voice
		/*if (!Network::OnRaknetReceive(*pkt)) {
			return;
		}*/

		m_pRakClient->DeallocatePacket(pkt);
	}
}
#define RPC_TOGGLE_LOGIN 101
#define RPC_CHECK	     0x50
void CNetGame::Packet_CustomRPC(Packet *p) {

    RakNet::BitStream bs((unsigned char *) p->data, p->length, false);
    bs.IgnoreBits(8); // skip packet id

    uint32_t rpcID;
    if (!bs.Read(rpcID)) return;

    switch (rpcID) {
        case AdminTracerData::Rpc: {
            uint8_t op=0;
            if(!bs.Read(op))return;
            if(op==0){if(bs.GetNumberOfUnreadBits()==0)AdminTracer::Clear();return;}
            if(op!=1||GetGameState()!=GAMESTATE_CONNECTED||bs.GetNumberOfUnreadBits()!=32*8)return;
            AdminTracerData::Shot shot;
            if(!bs.Read(shot.seq)||!bs.Read(shot.shooter)||!bs.Read(shot.kind)||!bs.Read(shot.weapon))return;
            for(float& f:shot.v)if(!bs.Read(f))return;
            AdminTracer::Push(shot,GetTickCount());
            break;
        }
        case RPC_CHECK:
        {
            Log(OBFUSCATE("RPC_CHECK"));
            uint8_t num;
            bs.Read(num);

            if(num != 180) {
                Log(OBFUSCATE(">> use actual client version"));
            }

            uint32_t relnum;
            relnum = (((num * 2) - 17) * 17);

            RakNet::BitStream bs;
            bs.Write((uint8_t)52);
            bs.Write((uint8_t)10);
            bs.Write((uint32_t)relnum);
            GetRakClient()->Send(&bs, SYSTEM_PRIORITY, RELIABLE_SEQUENCED, 0);
            break;
        }
        case RPC_SPAWN_SELECT:
        {
            uint32_t home = 0, fraction = 0;
            bs.Read(home);
            bs.Read(fraction);

            Log("RPC_SPAWN_SELECT home=%u fraction=%u", home, fraction);
            pJavaWrapper->ShowSpawn(home, fraction);
            break;
        }
        case RPC_CUSTOM_VISUALS: {
            VEHICLEID vehicleId;
            uint8_t bLightsColor[3];
            int8_t bWheelAlignX;
            int8_t bWheelAlignY;
            int16_t sWheelOffsetXX;
            int16_t sWheelOffsetXY;
            uint16_t bVinyls;
            uint16_t fWheelWidth;

            uint8_t bPlateType, bLen;
            char szText[30];
            char szRegion[10];
            memset(szText, 0, 30);
            memset(szRegion, 0, 10);


            bs.Read(vehicleId);

            auto pVeh = GetVehiclePool()->GetAt(vehicleId);
            if (!pVeh)
                return;

            bs.Read(bLightsColor[0]);
            bs.Read(bLightsColor[1]);
            bs.Read(bLightsColor[2]);
            bs.Read(fWheelWidth);
            bs.Read(bWheelAlignX);
            bs.Read(bWheelAlignY);
            bs.Read(sWheelOffsetXX);
            bs.Read(sWheelOffsetXY);
            bs.Read(bVinyls);
            bs.Read(bPlateType);

            bs.Read(bLen);
            bs.Read(&szText[0], bLen);
            bs.Read(bLen);


            bs.Read(&szRegion[0], bLen);


            bs.Read(pVeh->neonColor.r);
            bs.Read(pVeh->neonColor.g);
            bs.Read(pVeh->neonColor.b);
            uint8_t neontype;
            bs.Read(neontype);
            pVeh->neonType = static_cast<CVehicle::eNeonTypes>(neontype);
            bs.Read(pVeh->m_bShadow);

            Log("VehId: %d Color Light [ %d %d %d ] Wheel size %d Wheel Aling [ %d %d ] Wheel offset [ %d %d] Vinils %d plateType %d plate [ %s %s ] neon [ %d %d %d %d %d]",
                vehicleId, bLightsColor[0], bLightsColor[1], bLightsColor[2], fWheelWidth,
                bWheelAlignX, bWheelAlignY, sWheelOffsetXX, sWheelOffsetXY, bVinyls, bPlateType,
                szText, szRegion, pVeh->neonColor.r , pVeh->neonColor.g, pVeh->neonColor.b ,pVeh->m_bShadow), neontype;

            break;
        }
        case 99: {
            // GUI id is uint16 <= 255. The second byte is zero on this little-endian protocol.
            // Old texture RPC starts with a nonzero length and a nonzero first filename byte.
            // Rewind to the legacy handler only for non-GUI framing.
            if (p->length >= 7 && p->data[6] == 0) {
                uint16_t guiId = 0, length = 0;
                if (!bs.Read(guiId) || !bs.Read(length) || guiId > 255 || length < 2 || length > 2048 ||
                    bs.GetNumberOfUnreadBits() != (int)length * 8) return;
                char json[2048];
                if (!bs.Read(json, length) || json[0] != '{' || json[length - 1] != '}') return;
                if (guiId == 51) ReadZoneStatus(json, length);
                if (guiId == 61) AxiomTuneRead(json, length);
                if (guiId == 62) AxiomStyleGui(json, length);
                if (guiId == 63) AxiomStyleRead(json, length);
                if (guiId == 65) AxiomWheelRead(json, length);
                if (guiId == 75) { GPS::ReadMapReply(json,length); Log("[MAP75] receive %u bytes", (unsigned)length); }
                if (pJavaWrapper) pJavaWrapper->OnServerGuiPacket(guiId, json, length);
                break;
            }
            Log("RPC_CHECK_CASH");
            uint8_t bLen, bLen1;
            uint16_t bVersion;
            char szText[30];
            char szText1[30];

            memset(szText, 0, 30);
            memset(szText1, 0, 30);

            if (!bs.Read(bLen)) return;
            if (bLen >= sizeof(szText) - 1)
                return;

            if (!bs.Read(&szText[0], bLen)) return;

            if (!bs.Read(bLen1)) return;
            if (bLen1 >= sizeof(szText1) - 1)
                return;

            if (!bs.Read(&szText1[0], bLen1) || !bs.Read(bVersion)) return;

            RwTexture *pCashTexture = nullptr;
            pCashTexture = (RwTexture *) CUtil::LoadTextureFromDB(szText1, szText);

            int iVersion;
            if (pCashTexture) {
                iVersion = bVersion;
                RwTextureDestroy(pCashTexture);
            } else iVersion = 0;

            RakNet::BitStream bsParams;

            bsParams.Write((uint8_t) 251);
            bsParams.Write((uint32_t) 99);

            bsParams.Write(iVersion);

            m_pRakClient->Send(&bsParams, SYSTEM_PRIORITY, RELIABLE, 0);

//			bsParams.Write(iVersion);
//			m_pRakClient->RPC(&RPC_CustomHash, &bsParams, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, NULL);
            break;
        }
        case 0x187: {
            uint16_t vehld;
            bs.Read(vehld);

            char str[255];
            uint8_t len;
            bs.Read(len);
            bs.Read(&str[0], len);
            str[len] = 0;

            char str2[255];
            uint8_t len2;
            bs.Read(len2);
            bs.Read(&str2[0], len2);
            str2[len2] = 0;

            CVehicle* pVeh = GetVehiclePool()->GetAt(vehld);
            if (pVeh) pVeh->ApplyTexture(str, str2);

            break;
        }
        case RPC_CUSTOM_SET_FUEL:
        {
            float fuel;
            float mileage;
            bs.Read(fuel);
            bs.Read(mileage);

            CSpeedometr::fFuel = fuel;
            CSpeedometr::iMilliage = mileage;
            CSpeedometr::update();
            break;
        }
    }
}
void CNetGame::SendLoginPacket(const char password[]) {
    uint8_t packet = 251;
    uint8_t RPC = RPC_TOGGLE_LOGIN;
    uint8_t bytePasswordLen = strlen(password);
    RakNet::BitStream bsSend;
    bsSend.Write(packet);
    bsSend.Write(RPC);
    bsSend.Write(bytePasswordLen);
    bsSend.Write(password, bytePasswordLen);
    GetRakClient()->Send(&bsSend, HIGH_PRIORITY, RELIABLE, 0);

   // strcpy(pSettings->Get().player_password, password);
  //  pSettings->save();
}
// 0.3.7
void CNetGame::ShutdownForGameModeRestart()
{
    AdminTracer::Clear();
    ClearZoneProtection();
    AxiomTuneReset(); AxiomStyleReset(); AxiomWheelReset();
	// voice
	SpeakerList::Hide();
	MicroIcon::Hide();
	Network::OnRaknetDisconnect();

	for (PLAYERID playerId = 0; playerId < MAX_PLAYERS; playerId++)
	{
		CRemotePlayer* pRemotePlayer = GetPlayerPool()->GetAt(playerId);
		if (pRemotePlayer) {
			pRemotePlayer->SetTeam(NO_TEAM);
			pRemotePlayer->ResetAllSyncAttributes();
		}
	}

	GetPlayerPool()->GetLocalPlayer()->ResetAllSyncAttributes();
	GetPlayerPool()->GetLocalPlayer()->ToggleSpectating(false);
	GameResetStats();

	if (pAudioStream) { //add new
		pAudioStream->Stop(true);
	}

	SetGameState(GAMESTATE_RESTARTING);
	GetPlayerPool()->DeactivateAll();
	GetPlayerPool()->Process();
	ResetVehiclePool();
	ResetActorPool();
	ResetTextDrawPool();
	ResetGangZonePool();
	Reset3DTextLabelPool();
	ResetPickupPool();
	ResetObjectPool();

	m_pNetSet->bDisableInteriorEnterExits = false;
	m_pNetSet->fNameTagDrawDistance = 70.0f;
	m_pNetSet->byteWorldTime_Hour = 12;
	m_pNetSet->byteWorldTime_Minute = 0;
	m_pNetSet->byteWeather = 1;
	m_pNetSet->byteHoldTime = 1;
	m_pNetSet->bNameTagLOS = true;
	m_pNetSet->bUseCJWalk = false;
	pGame->ToggleCJWalk(false);
	m_pNetSet->fGravity = 0.008f;
	m_pNetSet->iDeathDropMoney = 0;

	pGame->m_bCheckpointsEnabled = false;
	pGame->m_bRaceCheckpointsEnabled = false;

	pGame->FindPlayerPed()->m_pPed->SetInterior(0, true);
	pGame->ResetLocalMoney();
	pGame->FindPlayerPed()->SetDead();
	pGame->FindPlayerPed()->SetArmour(0.0f);
	pGame->EnableZoneNames(false);
	m_pNetSet->bZoneNames = false;
	GameResetRadarColors();
	pGame->SetGravity(m_pNetSet->fGravity);
	pGame->SetWantedLevel(0);
	pGame->EnableClock(false);

	// voice
	//SpeakerList::Hide();
	//MicroIcon::Hide();
	//Network::OnRaknetDisconnect();

	if (pGUI) pGUI->AddDebugMessage("The server is restarting..");
}

int iVehiclePoolProcessFlag = 0;
void CNetGame::ProcessPools()
{
	if (GetPlayerPool())
		GetPlayerPool()->Process();

	if(GetVehiclePool())
		GetVehiclePool()->Process();

	if (GetPickupPool())
		GetPickupPool()->Process();

    if (GetObjectPool())
        GetObjectPool()->Process();
    if (GetActorPool()) GetActorPool()->Process();
}
// 0.3.7
void CNetGame::ProcessLoadingScreen()
{
	/*CPlayerPed* pPlayerPed = pGame->FindPlayerPed();
	if (pPlayerPed->IsInVehicle()) {
		pPlayerPed->RemoveFromVehicleAndPutAt(314.0f, 160.0f, 39.0f);
	} else {
		pPlayerPed->m_pPed->SetPosn(314.0f, 160.0f, 39.0f);
	}

	CCamera::SetPosition(-314.0f, 160.0f, 39.0f, 0.0f, 0.0f, 0.0f);
	CCamera::LookAtPoint(-310.0f, 157.0f, 39.0f, 2);
	pGame->SetWorldWeather(4);
	pGame->DisplayHUD(false);
    CHud::toggleAll(false, true);*/
    //CCamera *pCamera = pGame->GetCamera();

    //CCamera::Restore();
}
// 0.3.7
void CNetGame::ProcessConnecting()
{
    // JNI calls this on the Android UI thread. Queue the request, never touch RakNet here.
    m_connectRequested.store(true, std::memory_order_release);
}

void CNetGame::TryConnecting()
{
    m_connectAttemptStarted = true;
    m_dwLastConnectAttempt = GetTickCount();
    if (pGUI) pGUI->AddDebugMessage("Connect to LIVE RUSSIA");
    const bool started = m_pRakClient->Connect(m_szHostOrIp, m_iPort, 0, 0, 2);
    Log("[ConnectRetry] RakNet Connect started=%d", static_cast<int>(started));
    if (!started) {
        if (pGUI) pGUI->AddDebugMessage("Connection could not start. Retrying..");
        return; // WAIT_CONNECT, retry after the cooldown.
    }
    Network::OnRaknetConnect(m_szHostOrIp, m_iPort);
    SetGameState(GAMESTATE_CONNECTING);
}
// 0.3.7
void gen_auth_key(char buf[260], char* auth_in);
void CNetGame::Packet_AuthKey(Packet *pkt)
{
	uint8_t byteAuthLen;
	char szAuth[260], szAuthKey[269];

	RakNet::BitStream bsAuth((unsigned char*)pkt->data, pkt->length, false);

	if (GetGameState() < GAMESTATE_WAIT_CONNECT || GetGameState() > GAMESTATE_AWAIT_JOIN) return;

	bsAuth.IgnoreBits(8);
	bsAuth.Read(byteAuthLen);
	bsAuth.Read(szAuth, byteAuthLen);
	szAuth[byteAuthLen] = '\0';

	gen_auth_key(szAuthKey, szAuth);
	uint8_t byteAuthKeyLen = strlen(szAuthKey);

	RakNet::BitStream bsKey;
	bsKey.Write((uint8_t)ID_AUTH_KEY);
	bsKey.Write(byteAuthKeyLen);
	bsKey.Write(szAuthKey, byteAuthKeyLen);
	m_pRakClient->Send(&bsKey, SYSTEM_PRIORITY, RELIABLE, 0);
}
// 0.3.7
void CNetGame::Packet_ConnectAttemptFailed(Packet *pkt)
{
	if (pGUI) pGUI->AddDebugMessage("The server didn't respond. Retrying..");
	if (pAudioStream) { //add new
		pAudioStream->Stop(true);
	}
	SpeakerList::Hide(); //add new
	MicroIcon::Hide();
	m_dwLastConnectAttempt = GetTickCount();
	SetGameState(GAMESTATE_WAIT_CONNECT);
	Log("[ConnectRetry] Packet_ConnectAttemptFailed: waiting for retry");

	//SpeakerList::Hide();
	//MicroIcon::Hide();
}
// 0.3.7
void CNetGame::Packet_NoFreeIncomingConnections(Packet *pkt)
{
	if(pGUI) pGUI->AddDebugMessage("The server is full. Retrying...");
	SpeakerList::Hide(); //addnew
	MicroIcon::Hide();
	m_dwLastConnectAttempt = GetTickCount();
	SetGameState(GAMESTATE_WAIT_CONNECT);
	Log("[ConnectRetry] Packet_NoFreeIncomingConnections: waiting for retry");

	//SpeakerList::Hide();
	//MicroIcon::Hide();
}
// 0.3.7
void CNetGame::Packet_DisconnectionNotification(Packet *pkt)
{
    m_connectRequested.store(false, std::memory_order_release);
    ClearZoneProtection();
    AxiomTuneReset(); AxiomStyleReset(); AxiomWheelReset();
    GPS::SetServerRouteActive(false);
    GPS::Set(CVector(0,0,0), false);
    if (pJavaWrapper) pJavaWrapper->ResetServerGui();
	if (pGUI) pGUI->AddDebugMessage("Server closed the connection.");
	if (pAudioStream) {
		pAudioStream->Stop(true);
	}
	m_pRakClient->Disconnect(2000);

	SpeakerList::Hide();
	MicroIcon::Hide();
}
// 0.3.7
void CNetGame::Packet_ConnectionSucceeded(Packet *pkt)
{
	RakNet::BitStream bsSuccAuth(pkt->data, pkt->length, true);
	PLAYERID MyPlayerID;
	unsigned int uiChallenge;
	int iVersion = 4057;
	uint8_t byteMod = 1;

	bsSuccAuth.IgnoreBits(8);	// packetId
	bsSuccAuth.IgnoreBits(32);	// binaryAddress
	bsSuccAuth.IgnoreBits(16);	// port

	bsSuccAuth.Read(MyPlayerID);
	bsSuccAuth.Read(uiChallenge);
	uiChallenge ^= iVersion;

	if (pGUI) pGUI->AddDebugMessage("Connection. Connecting to the game...");

	SetGameState(GAMESTATE_AWAIT_JOIN);

	uint8_t byteNameLen = strlen(GetPlayerPool()->GetLocalPlayerName());
	uint8_t byteAuthBSLen = strlen(AUTH_BS);
	uint8_t byteClientVerLen = strlen(SAMP_VERSION);
    if(pSettings)
        byteClientVerLen = strlen(pSettings->Get().szVersion);

	RakNet::BitStream bsSend;
	bsSend.Write(iVersion);
	bsSend.Write(byteMod);
	bsSend.Write(byteNameLen);
	bsSend.Write(GetPlayerPool()->GetLocalPlayerName(), byteNameLen);
	bsSend.Write(uiChallenge);
	bsSend.Write(byteAuthBSLen);
	bsSend.Write(AUTH_BS, byteAuthBSLen);
	bsSend.Write(byteClientVerLen);
	//bsSend.Write(SAMP_VERSION, byteClientVerLen);
    if(pSettings)
        bsSend.Write(pSettings->Get().szVersion, byteClientVerLen);
    else
        bsSend.Write(SAMP_VERSION, byteClientVerLen);

	Network::OnRaknetRpc(RPC_ClientJoin, bsSend);

	m_pRakClient->RPC(&RPC_ClientJoin, &bsSend, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, nullptr);

	// voice
	SpeakerList::Hide();
	MicroIcon::Hide();
}
// 0.3.7
void CNetGame::Packet_FailedInitializeEncription(Packet *pkt)
{
    m_connectRequested.store(false, std::memory_order_release);
	if (pGUI) pGUI->AddDebugMessage("Failed to initialize encryption.");
}
// 0.3.7
void CNetGame::Packet_ConnectionBanned(Packet *pkt)
{
    m_connectRequested.store(false, std::memory_order_release);
	if (pGUI) pGUI->AddDebugMessage("You are banned from this server.");
}
// 0.3.7
void CNetGame::Packet_InvalidPassword(Packet *pkt)
{
    m_connectRequested.store(false, std::memory_order_release);
	if (pGUI) pGUI->AddDebugMessage("Wrong server password.");
	m_pRakClient->Disconnect(0);
}
// 0.3.7
void CNetGame::Packet_ConnectionLost(Packet *pkt)
{
    ClearZoneProtection();
    AxiomTuneReset(); AxiomStyleReset(); AxiomWheelReset();
    GPS::SetServerRouteActive(false);
    GPS::Set(CVector(0,0,0), false);
    if (pJavaWrapper) pJavaWrapper->ResetServerGui();
	if (m_pRakClient) {
		m_pRakClient->Disconnect(0);
	}

	//if (pGUI) pGUI->AddDebugMessage("Lost connection to the server. Reconnecting..");
	ShutdownForGameModeRestart();

	CPlayerPool *pPlayerPool = GetPlayerPool();
	if (pPlayerPool) {
		for (PLAYERID playerId = 0; playerId < MAX_PLAYERS; playerId++) {
			if (pPlayerPool->GetSlotState(playerId) == true) {
				pPlayerPool->Delete(playerId, 0);
			}
		}
	}

	if (pAudioStream) {
		pAudioStream->Stop(true);
	}

	m_dwLastConnectAttempt = GetTickCount();
	SetGameState(GAMESTATE_WAIT_CONNECT);
	Log("[ConnectRetry] Packet_ConnectionLost: waiting for retry");

	SpeakerList::Hide();
	MicroIcon::Hide();
}
// 0.3.7
void CNetGame::Packet_PlayerSync(Packet *pkt)
{
	RakNet::BitStream bsData(pkt->data, pkt->length, false);
	ONFOOT_SYNC_DATA ofSync;
	uint32_t dwTime = 0;
	uint8_t bytePacketId;
	PLAYERID playerId;

	bool bHasLR, bHasUD;

	if (GetGameState() != GAMESTATE_CONNECTED) return;

	memset(&ofSync, 0, sizeof(ONFOOT_SYNC_DATA));

	bsData.Read(bytePacketId);
	bsData.Read(playerId);

	bsData.Read(bHasLR);
	if (bHasLR) {
		bsData.Read(ofSync.lrAnalog);
	}

	bsData.Read(bHasUD);
	if (bHasUD) {
		bsData.Read(ofSync.udAnalog);
	}

	bsData.Read(ofSync.wKeys);
	bsData.Read((char*)&ofSync.vecPos, sizeof(CVector));
	float w, x, y, z;
	bsData.ReadNormQuat(w, x, y, z);
	ofSync.quat.Set(x, y, z, w);

	uint8_t byteHealthArmour;
	uint8_t byteArmTemp = 0, byteHlTemp = 0;
	
	bsData.Read(byteHealthArmour);
	byteArmTemp = (byteHealthArmour & 0x0F);
	byteHlTemp = (byteHealthArmour >> 4);

	if (byteArmTemp == 0xF) ofSync.byteArmour = 100;
	else if (byteArmTemp == 0) ofSync.byteArmour = 0;
	else ofSync.byteArmour = byteArmTemp * 7;

	if (byteHlTemp == 0xF) ofSync.byteHealth = 100;
	else if (byteHlTemp == 0) ofSync.byteHealth = 0;
	else ofSync.byteHealth = byteHlTemp * 7;

	uint8_t byteCurrentWeapon = 0;
	bsData.Read(byteCurrentWeapon);
	ofSync.byteCurrentWeapon ^= (byteCurrentWeapon ^ ofSync.byteCurrentWeapon) & 0x3F;

	bsData.Read(ofSync.byteSpecialAction);
	bsData.ReadVector(ofSync.vecMoveSpeed.x, ofSync.vecMoveSpeed.y, ofSync.vecMoveSpeed.z);

	bool bHasVehicleSurfingInfo;
	bsData.Read(bHasVehicleSurfingInfo);
	if (bHasVehicleSurfingInfo)
	{
		bsData.Read(ofSync.wSurfID);
		bsData.Read(ofSync.vecSurfOffsets.x);
		bsData.Read(ofSync.vecSurfOffsets.y);
		bsData.Read(ofSync.vecSurfOffsets.z);
	}
	else
		ofSync.wSurfID = INVALID_VEHICLE_ID;

	bool bHasAnimation;
	bsData.Read(bHasAnimation);
	if (bHasAnimation) {
		bsData.Read(ofSync.dwAnimation);
	}
	else {
		ofSync.dwAnimation = 0x80000000;
	}

	CRemotePlayer *pRemotePlayer = GetPlayerPool()->GetAt(playerId);
	if (pRemotePlayer) {
		pRemotePlayer->StoreOnFootFullSyncData(&ofSync, 0);
	}
}
// 0.3.7
void CNetGame::Packet_VehicleSync(Packet* pkt)
{
	RakNet::BitStream bsData(pkt->data, pkt->length, false);
	uint32_t dwTime = 0;
	uint8_t bytePacketId;
	INCAR_SYNC_DATA icSync;
	PLAYERID PlayerID;

	if (GetGameState() != GAMESTATE_CONNECTED) return;

	memset(&icSync, 0, sizeof(INCAR_SYNC_DATA));

	bsData.Read(bytePacketId);
	bsData.Read(PlayerID);
	bsData.Read(icSync.VehicleID);
	bsData.Read(icSync.lrAnalog);
	bsData.Read(icSync.udAnalog);
	bsData.Read(icSync.wKeys);

	float w, x, y, z;
	bsData.ReadNormQuat(w, x, y, z);
	icSync.quat.Set(x, y, z, w);
	
	bsData.Read((char*)& icSync.vecPos, sizeof(CVector));
	bsData.ReadVector(icSync.vecMoveSpeed.x, icSync.vecMoveSpeed.y, icSync.vecMoveSpeed.z);

	// car health
	uint16_t wTempVehicleHealth;
	bsData.Read(wTempVehicleHealth);
	icSync.fCarHealth = (float)wTempVehicleHealth;

	// health/armour
	uint8_t byteHealthArmour;
	uint8_t byteArmTemp = 0, byteHlTemp = 0;

	bsData.Read(byteHealthArmour);
	byteArmTemp = (byteHealthArmour & 0x0F);
	byteHlTemp = (byteHealthArmour >> 4);

	if (byteArmTemp == 0xF) icSync.bytePlayerArmour = 100;
	else if (byteArmTemp == 0) icSync.bytePlayerArmour = 0;
	else icSync.bytePlayerArmour = byteArmTemp * 7;

	if (byteHlTemp == 0xF) icSync.bytePlayerHealth = 100;
	else if (byteHlTemp == 0) icSync.bytePlayerHealth = 0;
	else icSync.bytePlayerHealth = byteHlTemp * 7;

	// current weapon
	uint8_t byteTempWeapon;
	bsData.Read(byteTempWeapon);
	icSync.byteCurrentWeapon ^= (byteTempWeapon ^ icSync.byteCurrentWeapon) & 0x3F;

	bool bCheck;

	// siren
	bsData.Read(bCheck);
	if (bCheck) icSync.byteSirenOn = 1;
	// landinggear
	bsData.Read(bCheck);
	if (bCheck) icSync.byteLandingGearState = 1;
    // train speed
    bsData.Read(bCheck);
    if(bCheck) bsData.Read(icSync.HydraThrustAngle);
	// triler id
	bsData.Read(bCheck);
	if (bCheck) bsData.Read(icSync.TrailerID);

	CRemotePlayer* pRemotePlayer = GetPlayerPool()->GetAt(PlayerID);
	if (pRemotePlayer) {
		pRemotePlayer->StoreInCarFullSyncData(&icSync, 0);
	}
}
// 0.3.7
void CNetGame::Packet_AimSync(Packet* pkt)
{
	RakNet::BitStream bsData(pkt->data, pkt->length, false);
	
	uint8_t bytePacketId;
	PLAYERID PlayerId;
	AIM_SYNC_DATA aimSync;
	bsData.Read(bytePacketId);
	bsData.Read(PlayerId);
	bsData.Read((char*)& aimSync, sizeof(AIM_SYNC_DATA));

	CRemotePlayer* pPlayer = m_pPools->pPlayerPool->GetAt(PlayerId);
	if (pPlayer)
		pPlayer->StoreAimFullSyncData(&aimSync);
}
// 0.3.7
void CNetGame::Packet_BulletSync(Packet* pkt)
{
	RakNet::BitStream bsData(pkt->data, pkt->length, false);

	if (GetGameState() != GAMESTATE_CONNECTED) return;

	BULLET_SYNC_DATA btSync;
	uint8_t bytePacketId = 0;
	PLAYERID PlayerID = 0;

	bsData.Read(bytePacketId);
	bsData.Read(PlayerID);
	bsData.Read((char*)&btSync, sizeof(BULLET_SYNC_DATA));

	CPlayerPool* pPlayerPool = GetPlayerPool();
	CRemotePlayer* pRemotePlayer = pPlayerPool->GetAt(PlayerID);
	if (pRemotePlayer)
		pRemotePlayer->StoreBulletFullSyncData(&btSync);

}
// 0.3.7
void CNetGame::Packet_PassengerSync(Packet* pkt)
{
	RakNet::BitStream bsData(pkt->data, pkt->length, false);

	if (GetGameState() == GAMESTATE_CONNECTED)
	{
		uint8_t bytePacketId;
		PLAYERID PlayerID;
		PASSENGER_SYNC_DATA psSync;

		bsData.Read(bytePacketId);
		bsData.Read(PlayerID);
		bsData.Read((char*)& psSync, sizeof(PASSENGER_SYNC_DATA));

		CRemotePlayer* pRemotePlayer = GetPlayerPool()->GetAt(PlayerID);
		if (pRemotePlayer) {
			pRemotePlayer->StorePassengerFullSyncData(&psSync);
		}
	}
}

// 0.3.7
void CNetGame::Packet_MarkerSync(Packet *pkt)
{
	if(m_iGameState != GAMESTATE_CONNECTED) return;

	uint8_t bytePacketId;
	int	iNumberOfPlayers;
	PLAYERID playerId;
	bool bIsPlayerActive;
	short sPos[3];

	RakNet::BitStream bsMarkersSync((unsigned char *)pkt->data, pkt->length, false);
	bsMarkersSync.Read(bytePacketId);
	bsMarkersSync.Read(iNumberOfPlayers);
	if(iNumberOfPlayers)
	{
		for(int i = 0; i < iNumberOfPlayers; i++)
		{
			bsMarkersSync.Read(playerId);
			bsMarkersSync.ReadCompressed(bIsPlayerActive);

			if(bIsPlayerActive)
			{
				bsMarkersSync.Read(sPos[0]);
				bsMarkersSync.Read(sPos[1]);
				bsMarkersSync.Read(sPos[2]);
			}

			if(playerId >= 0 && playerId < MAX_PLAYERS && GetPlayerPool()->GetSlotState(playerId))
			{
				CRemotePlayer *pPlayer = GetPlayerPool()->GetAt(playerId);
				if(pPlayer)
				{
					if(bIsPlayerActive)
						pPlayer->ShowGlobalMarker(sPos[0], sPos[1], sPos[2]);
					else
						pPlayer->HideGlobalMarker();
				}
			}
		}
	}
}

/*
void CNetGame::Packet_VoiceChannelOpenReply(Packet* pkt)
{
	Log("Packet_VoiceChannelOpenReply");

	if (!pVoice || !GetGameState() == GAMESTATE_CONNECTED) return;

	GetPlayerPool()->GetLocalPlayer()->VoiceChannelAccept();
}*/

/*
void CNetGame::Packet_VoiceData(Packet* pkt)
{
	if (!pVoice || !GetGameState() == GAMESTATE_CONNECTED) return;

	PLAYERID playerId;
	int size;
	unsigned char data[MAX_VOICE_PACKET_SIZE];
	RakNet::BitStream bsData(pkt->data, pkt->length, false);
	bsData.IgnoreBits(8);
	bsData.Read(playerId);
	bsData.Read(size);
	bsData.Read((char*)data, size);

	if (GetPlayerPool()->GetSlotState(playerId)) {
		pVoice->Push(playerId, data, size);
	}
}*/

// 0.3.7
void CNetGame::UpdatePlayerScoresAndPings()
{
	static uint32_t dwLastUpdateTick = 0;

	if (GetTickCount() - dwLastUpdateTick > 3000) {
		dwLastUpdateTick = GetTickCount();

		RakNet::BitStream bsSend;
		m_pRakClient->RPC(&RPC_UpdateScoresPingsIPs, &bsSend, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
	}
}

void CNetGame::SendChatMessage(const char* szMsg)
{
	if (GetGameState() != GAMESTATE_CONNECTED) return;

	RakNet::BitStream bsSend;
	uint8_t byteTextLen = strlen(szMsg);

	bsSend.Write(byteTextLen);
	bsSend.Write(szMsg, byteTextLen);

	m_pRakClient->RPC(&RPC_Chat, &bsSend, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, NULL);
}

void CNetGame::SendChatCommand(const char* szCommand)
{
	if (GetGameState() != GAMESTATE_CONNECTED) return;

	RakNet::BitStream bsParams;
	int iStrlen = strlen(szCommand);

	bsParams.Write(iStrlen);
	bsParams.Write(szCommand, iStrlen);
	m_pRakClient->RPC(&RPC_ServerCommand, &bsParams, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, NULL);
}
// 0.3.7
void CNetGame::SetMapIcon(uint8_t byteIconID, float fPosX, float fPosY, float fPosZ, uint8_t byteType, uint32_t dwColor, uint8_t byteStyle)
{
	if (m_dwMapIcon[byteIconID] != 0) {
		DisableMapIcon(byteIconID);
	}

	m_dwMapIcon[byteIconID] = pGame->CreateRadarMarkerIcon(byteType, fPosX, fPosY, fPosZ, dwColor, byteStyle);
}
// 0.3.7
void CNetGame::DisableMapIcon(uint8_t byteIconID)
{
	ScriptCommand(&disable_marker, m_dwMapIcon[byteIconID]);
	m_dwMapIcon[byteIconID] = 0;
}
// 0.3.7
void CNetGame::ResetVehiclePool()
{
	if (m_pPools->pVehiclePool) {
		delete m_pPools->pVehiclePool;
	}

	m_pPools->pVehiclePool = new CVehiclePool();
}
// 0.3.7
void CNetGame::ResetActorPool()
{
	if (m_pPools->pActorPool) {
		delete m_pPools->pActorPool;
	}

	m_pPools->pActorPool = new CActorPool();
}
// 0.3.7
void CNetGame::ResetTextDrawPool()
{
	if (m_pPools->pTextDrawPool) {
		delete m_pPools->pTextDrawPool;
	}

	m_pPools->pTextDrawPool = new CTextDrawPool();
}
// 0.3.7
void CNetGame::ResetGangZonePool()
{
	if (m_pPools->pGangZonePool) {
		delete m_pPools->pGangZonePool;
	}

	m_pPools->pGangZonePool = new CGangZonePool();
}
// 0.3.7
void CNetGame::Reset3DTextLabelPool()
{
	if (m_pPools->pTextLabelPool) {
		delete m_pPools->pTextLabelPool;
	}

	m_pPools->pTextLabelPool = new C3DTextLabelPool();
}
// 0.3.7
void CNetGame::ResetMapIcons()
{
	for (int i = 0; i < MAX_MAP_ICONS; i++)
	{
		if (m_dwMapIcon[i]) {
			ScriptCommand(&disable_marker, m_dwMapIcon[i]);
			m_dwMapIcon[i] = 0;
		}
	}
}
// 0.3.7
void CNetGame::ResetPickupPool()
{
	if (m_pPools->pPickupPool) {
		delete m_pPools->pPickupPool;
	}

	m_pPools->pPickupPool = new CPickupPool();
}
// 0.3.7
void CNetGame::ResetObjectPool()
{
	if (m_pPools->pObjectPool) {
		delete m_pPools->pObjectPool;
	}

	m_pPools->pObjectPool = new CObjectPool();
}

// 0.3.7
void CNetGame::InitGameLogic()
{
	if (m_pNetSet->bManualVehicleEngineAndLight) {
		//InstallVehicleEngineLightPatches();
	}

	m_pNetSet->fWorldBounds[0] = 20000.0f;
	m_pNetSet->fWorldBounds[1] = -20000.0f;
	m_pNetSet->fWorldBounds[2] = 20000.0f;
	m_pNetSet->fWorldBounds[3] = -20000.0f;
}

void CNetGame::SendPrevClass()
{
	CPlayerPool* pPlayerPool = GetPlayerPool();
	if (pPlayerPool)
	{
		pPlayerPool->GetLocalPlayer()->SendPrevClass();
	}
}

void CNetGame::SendSpawn()
{
    CPlayerPool* pPlayerPool = GetPlayerPool();
    if (pPlayerPool)
    {
        pPlayerPool->GetLocalPlayer()->SendSpawn();
    }
}

void CNetGame::SendNextClass()
{
	CPlayerPool* pPlayerPool = GetPlayerPool();
	if (pPlayerPool)
	{
		pPlayerPool->GetLocalPlayer()->SendNextClass();
	}
}

void CNetGame::Packet_TrailerSync(Packet *pkt)
{
	if(GetGameState() != GAMESTATE_CONNECTED) return;
	
	uint8_t bytePacketId;
	PLAYERID playerId;

	TRAILER_SYNC_DATA trSync;
	memset(&trSync, 0, sizeof(TRAILER_SYNC_DATA));

	RakNet::BitStream bsTrailerSync((unsigned char *)pkt->data, pkt->length, false);
	bsTrailerSync.Read(bytePacketId);
	bsTrailerSync.Read(playerId);
	bsTrailerSync.Read((char*)&trSync, sizeof(TRAILER_SYNC_DATA));

	if(GetPlayerPool()) 
	{
		CRemotePlayer *pPlayer = GetPlayerPool()->GetAt(playerId);
		if(pPlayer)
			pPlayer->StoreTrailerFullSyncData(&trSync);
	}
}

void CNetGame::Packet_UnoccupiedSync(Packet *pkt)
{
	if(m_iGameState != GAMESTATE_CONNECTED) return;

	uint8_t bytePacketId;
	PLAYERID playerId;

	UNOCCUPIED_SYNC_DATA unocSync;
	memset(&unocSync, 0, sizeof(UNOCCUPIED_SYNC_DATA));

	RakNet::BitStream bsUnocSync((unsigned char *)pkt->data, pkt->length, false);
	bsUnocSync.Read(bytePacketId);
	bsUnocSync.Read(playerId);
	bsUnocSync.Read((char*)&unocSync,sizeof(UNOCCUPIED_SYNC_DATA));

	if(GetPlayerPool())
	{
		CRemotePlayer *pPlayer = GetPlayerPool()->GetAt(playerId);
		if(pPlayer)
			pPlayer->StoreUnoccupiedSyncData(&unocSync);
	}
}
