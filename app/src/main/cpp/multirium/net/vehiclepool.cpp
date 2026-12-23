#include "../main.h"
#include "game/core/game.h"
#include "netgame.h"
#include "vehiclepool.h"
#include "game/custom/AxiomStyling.h"

extern void AxiomWheelReset();
extern void AxiomWheelClear(int);
extern void AxiomWheelProcess(int,CVehicle*);
extern int AxiomWheelHeight(int);
extern CGame* pGame;
extern CNetGame* pNetGame;

// AXIOM per-car tuning. Only the currently driven owned car receives a private
// handling copy; model-global handling is never modified. Game thread only.
namespace {
struct TuneRequest { int v=0, mask=0, mode=0, drive=0, brake=0, boost=0, nitro=0, abs=0; } tune;
uint32_t tuneUntil=0, tuneRevision=1, tuneAppliedRevision=0;
int tuneHeight=0;
CVehicle* tuneGta=nullptr;
uint32_t tuneGtaId=0;
int tuneActiveId=-1;
tHandlingData* tuneOriginal=nullptr;
tHandlingData tunePrivate{};
void RestoreTune() {
    if(tuneGta && tuneGtaId && GamePool_Vehicle_GetAt(tuneGtaId)==tuneGta && tuneGta->m_pHandlingData==&tunePrivate)
        tuneGta->m_pHandlingData=tuneOriginal;
    tuneGta=nullptr; tuneGtaId=0; tuneOriginal=nullptr; tuneActiveId=-1; tuneAppliedRevision=0;
}
void ApplyTune(CVehiclePool* pool) {
    if(tune.boost && static_cast<int32_t>(GetTickCount()-tuneUntil)>=0){tune.boost=0;++tuneRevision;}
    CVehicle* w=(tune.v>0 && tune.v<MAX_VEHICLES)?pool->GetAt(tune.v):nullptr;
    CVehicle* gta=w?w->m_pVehicle:nullptr;
    if(!w || !gta || GamePool_Vehicle_GetAt(w->m_dwGTAId)!=gta || !w->IsDriverLocalPlayer() || w->GetVehicleSubtype()!=VEHICLE_SUBTYPE_CAR || !gta->m_pHandlingData) {RestoreTune();return;}
    int height=AxiomWheelHeight(tune.v);if(height!=tuneHeight){tuneHeight=height;++tuneRevision;}
    if(!tune.mask && !tune.boost && !height){RestoreTune();return;}
    if(tuneGta!=gta || tuneGtaId!=w->m_dwGTAId || tuneActiveId!=tune.v){RestoreTune();tuneGta=gta;tuneGtaId=w->m_dwGTAId;tuneActiveId=tune.v;tuneOriginal=gta->m_pHandlingData;}
    if(gta->m_pHandlingData!=tuneOriginal && gta->m_pHandlingData!=&tunePrivate){RestoreTune();return;}
    if(tuneAppliedRevision==tuneRevision && gta->m_pHandlingData==&tunePrivate)return;
    if(!tuneOriginal || tuneOriginal==&tunePrivate){RestoreTune();return;}
    float previousSpeed=gta->m_pHandlingData->m_transmissionData.m_fCurrentSpeed;
    tunePrivate=*tuneOriginal;
    auto& h=tunePrivate; auto& tr=h.m_transmissionData;
    h.m_fSuspensionLowerLimit-=height*.01f;h.m_fSuspensionUpperLimit-=height*.01f;
    float speed=1.f,accel=1.f,brake=1.f;
    if(tune.mask&(1<<0))speed*=1.075f;
    if(tune.mask&(1<<1))accel*=1.047f;
    if(tune.mask&(1<<2))speed*=1.038f;
    if(tune.mask&(1<<3))accel*=1.087f;
    if(tune.mask&(1<<4))accel*=1.078f;
    if(tune.mask&(1<<5))accel*=1.198f;
    if(tune.mask&(1<<6))accel*=1.779f;
    switch(tune.mode){
        case 1:accel*=0.9f;brake*=1.12f;h.m_fTractionMultiplier*=1.08f;break;
        case 2:accel*=1.12f;h.m_fTractionMultiplier*=0.78f;h.m_fTractionLoss*=0.85f;h.m_fSteeringLock*=1.22f;h.m_vecCentreOfMass.y-=0.12f;break;
        case 3:accel*=1.12f;speed*=1.05f;brake*=1.12f;h.m_fTractionMultiplier*=1.08f;break;
        case 4:accel*=1.22f;speed*=1.10f;brake*=1.2f;h.m_fTractionMultiplier*=1.12f;break;
    }
    if(tune.drive>=1&&tune.drive<=3)tr.m_nDriveType=tune.drive==1?'F':tune.drive==2?'R':'4';
    const float brakeMult[]={1.f,1.18f,1.3f,1.45f,1.7f};
    brake*=brakeMult[tune.brake];
    if(tune.mask&(1<<18))h.m_bABS=tune.abs!=0;
    if(tune.boost)accel*=tune.boost==1?1.45f:1.55f; // no change to max speed for nitro/launch
    if(accel>3.0f)accel=3.0f;
    tr.m_fEngineAcceleration*=accel;
    tr.m_fMaxGearVelocity*=speed;tr.m_fMaxVelocity*=speed;
    for(int i=1;i<6;i++){tr.m_aGears[i].m_maxVelocity*=speed;tr.m_aGears[i].m_changeUpVelocity*=speed;tr.m_aGears[i].m_changeDownVelocity*=speed;}
    tr.m_fCurrentSpeed=previousSpeed;h.m_fBrakeDeceleration*=brake;
    gta->m_pHandlingData=&tunePrivate;tuneAppliedRevision=tuneRevision;
}
}
void AxiomTuneRead(const char* bytes,int length) {
    if(!bytes||length<2||length>=200)return;char buf[200];memcpy(buf,bytes,length);buf[length]=0;TuneRequest r;
    if(sscanf(buf,"{\"v\":%d,\"mask\":%d,\"mode\":%d,\"drive\":%d,\"brake\":%d,\"boost\":%d,\"nitro\":%d,\"abs\":%d}",&r.v,&r.mask,&r.mode,&r.drive,&r.brake,&r.boost,&r.nitro,&r.abs)!=8)return;
    if(r.v<0||r.v>=MAX_VEHICLES||r.mask<0||r.mask>0x7fffff||r.mode<0||r.mode>4||r.drive<0||r.drive>3||r.brake<0||r.brake>4||r.boost<0||r.boost>2||r.abs<0||r.abs>1)return;
    if(!r.v){RestoreTune();tune={};++tuneRevision;return;}
    tune=r;tuneUntil=GetTickCount()+(r.boost==1?5000:2500);++tuneRevision;
}
void AxiomTuneReset(){RestoreTune();tune={};++tuneRevision;}


CVehiclePool::CVehiclePool()
{
    for (int i = 0; i < MAX_VEHICLES; i++)
    {
        m_pVehicles[i] = nullptr;
        m_bVehicleSlotState[i] = false;
        m_pGTAVehicles[i] = nullptr;
        m_bIsActive[i] = false;
        m_bIsWasted[i] = false;
        m_bIsMarker[i] = 0;
        m_dwWastedTime[i] = 0;
    }
}
// 0.3.7
CVehiclePool::~CVehiclePool()
{
    AxiomTuneReset();
    AxiomStyleReset(); AxiomWheelReset();
    for (int i = 0; i < MAX_VEHICLES; i++)
    {
        Delete(i);
    }
}
// 0.3.7
bool CVehiclePool::New(NEW_VEHICLE* new_veh)
{
    if(!new_veh || new_veh->VehicleID>=MAX_VEHICLES || new_veh->iVehicleType<400 || new_veh->iVehicleType>611)return false;
    if (m_pVehicles[new_veh->VehicleID]) {
        //if (pUI) gui->chat()->addDebugMessage("Warning: vehicle %u was not deleted", new_veh->VehicleID);
        Delete(new_veh->VehicleID);
    }

    CVehicle* pNewVehicle=nullptr;
    try { pNewVehicle = pGame->NewVehicle(
            new_veh->iVehicleType,
            new_veh->vecPos.x,
            new_veh->vecPos.y,
            new_veh->vecPos.z,
            new_veh->fRotation,
            new_veh->byteAddSiren); } catch(const std::exception& e){Log("AXIOM vehicle stream failed: %s",e.what());return false;} catch(...){Log("AXIOM vehicle stream failed");return false;}

    m_pVehicles[new_veh->VehicleID] = pNewVehicle;

    if (!m_pVehicles[new_veh->VehicleID]) return false;
    if(!pNewVehicle->m_pVehicle || GamePool_Vehicle_GetAt(pNewVehicle->m_dwGTAId)!=pNewVehicle->m_pVehicle){delete pNewVehicle;m_pVehicles[new_veh->VehicleID]=nullptr;return false;}

    if (new_veh->byteInteriorColor1 != 0xFF || new_veh->byteInreriorColor2 != 0xFF) {
        m_pVehicles[new_veh->VehicleID]->SetColor(new_veh->byteInteriorColor1, new_veh->byteInreriorColor2);
    }

    m_pVehicles[new_veh->VehicleID]->SetHealth(new_veh->fHealth);
    m_pGTAVehicles[new_veh->VehicleID] = m_pVehicles[new_veh->VehicleID]->m_pVehicle;
    m_bVehicleSlotState[new_veh->VehicleID] = true;

    m_vecPos[new_veh->VehicleID].x = new_veh->vecPos.x;
    m_vecPos[new_veh->VehicleID].y = new_veh->vecPos.y;
    m_vecPos[new_veh->VehicleID].z = new_veh->vecPos.z;

    if (new_veh->byteInterior) {
        m_pVehicles[new_veh->VehicleID]->LinkToInterior(new_veh->byteInterior);
    }

    if(new_veh->byteTireDamageStatus)
        m_pVehicles[new_veh->VehicleID]->SetWheelPoppedStatus(new_veh->byteTireDamageStatus);

    if(new_veh->dwPanelDamageStatus || new_veh->dwDoorDamageStatus || new_veh->byteLightDamageStatus)
    {
        m_pVehicles[new_veh->VehicleID]->UpdateDamageStatus(
                new_veh->dwPanelDamageStatus,
                new_veh->dwDoorDamageStatus,
                new_veh->byteLightDamageStatus);
    }

    // Pos & Rotation
    m_vecSpawnPos[new_veh->VehicleID].x = new_veh->vecPos.x;
    m_vecSpawnPos[new_veh->VehicleID].y = new_veh->vecPos.y;
    m_vecSpawnPos[new_veh->VehicleID].z = new_veh->vecPos.z;
    m_fSpawnRotation[new_veh->VehicleID] = new_veh->fRotation;

    m_bIsActive[new_veh->VehicleID] = true;
    m_bIsVehicleRespawned[new_veh->VehicleID] = false;
    m_bIsWasted[new_veh->VehicleID] = false;
    m_dwWastedTime[new_veh->VehicleID] = 0;
    m_bIsMarker[new_veh->VehicleID] = 0;
   // entityToIdMap[pVeh->m_pVehicle] = new_veh->VehicleID;

    //CountVehicles();

    return true;
}

bool CVehiclePool::Delete(VEHICLEID VehicleID)
{
    if(!GetSlotState(VehicleID) || !m_pVehicles[VehicleID])
        return false;

    AxiomStyleClear(VehicleID); AxiomWheelClear(VehicleID);
    if(tuneActiveId==VehicleID)RestoreTune();
    if(tune.v==VehicleID){tune={};++tuneRevision;}
    m_bIsActive[VehicleID] = false;
    m_bIsMarker[VehicleID] = 0;
    m_bVehicleSlotState[VehicleID] = false;
    delete m_pVehicles[VehicleID];
    m_pVehicles[VehicleID] = nullptr;
    m_pGTAVehicles[VehicleID] = nullptr;

    //CountVehicles();

    return true;
}
// 0.3.7
void CVehiclePool::AssignSpecialParamsToVehicle(VEHICLEID VehicleID, uint8_t byteObjective, uint8_t byteDoorsLocked)
{
    if (VehicleID < MAX_VEHICLES && m_bVehicleSlotState[VehicleID])
    {
        CVehicle* pVehicle = m_pVehicles[VehicleID];
        if (pVehicle && m_bIsActive[VehicleID])
        {
            if (byteObjective)
            {
                pVehicle->m_byteObjectiveVehicle = true;
                pVehicle->m_bSpecialMarkerEnabled = false;
            }

            pVehicle->SetDoorState(byteDoorsLocked);
        }
    }
}

void CVehiclePool::LinkToInterior(VEHICLEID VehicleID, uint8_t byteInterior)
{
    if (VehicleID<MAX_VEHICLES && m_bVehicleSlotState[VehicleID] && m_pVehicles[VehicleID] && m_pVehicles[VehicleID]->m_pVehicle && m_pVehicles[VehicleID]->VerifyInstance()) {
        m_pVehicles[VehicleID]->LinkToInterior(byteInterior);
    }
}
// 0.3.7
VEHICLEID CVehiclePool::FindNearestToLocalPlayerPed()
{
    float fLeastDistance = 10000.0f;
    float fThisDistance;
    VEHICLEID ClosestSoFar = INVALID_VEHICLE_ID;

    VEHICLEID x = 0;
    while (x < MAX_VEHICLES)
    {
        if (m_bVehicleSlotState[x] && m_bIsActive[x])
        {
            fThisDistance = m_pVehicles[x]->m_pVehicle->GetDistanceFromLocalPlayerPed();
            if (fThisDistance < fLeastDistance)
            {
                fLeastDistance = fThisDistance;
                ClosestSoFar = x;
            }
        }
        x++;
    }

    return ClosestSoFar;
}

/*
 if (pVehicle->GetHealth() <= 0.0f ||
					pVehicle->GetVehicleSubtype() != VEHICLE_SUBTYPE_BOAT &&
					pVehicle->HasSunk()) {
if (pLocalPlayer && pLocalPlayer->m_LastVehicle == VehicleID)
NotifyVehicleDeath(VehicleID);

continue;
}
*/

void CVehiclePool::Process()
{
    ApplyTune(this);
    uint8_t byteSentUndrivenSync = 0;
    uint32_t dwThisTick = GetTickCount();
    CLocalPlayer* pLocalPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();

    for (VEHICLEID VehicleID = 0; VehicleID < MAX_VEHICLES; VehicleID++)
    {
        if (m_bVehicleSlotState[VehicleID] && m_bIsActive[VehicleID])
        {
            if (m_bIsWasted[VehicleID] && (dwThisTick - m_dwWastedTime[VehicleID]) > 15000)
            {
                this->Delete(VehicleID);
            }
            else
            {
                CVehicle* pVehicle = m_pVehicles[VehicleID];
                if(!pVehicle || !pVehicle->m_pVehicle || GamePool_Vehicle_GetAt(pVehicle->m_dwGTAId)!=pVehicle->m_pVehicle)continue;
                if (pVehicle->IsDriverLocalPlayer()) {
                    pVehicle->SetInvulnerable(false);
                }
                else {
                    pVehicle->SetInvulnerable(true);
                }

                if (pVehicle->GetHealth() == 0.0f)
                {
                    NotifyVehicleDeath(VehicleID);
                    if (!m_bIsWasted[VehicleID])
                    {
                        m_bIsWasted[VehicleID] = true;
                        m_dwWastedTime[VehicleID] = GetTickCount();
                    }
                }
                else
                {
                    float fDistance = pVehicle->m_pVehicle->GetDistanceFromLocalPlayerPed();
                    if (pVehicle->GetVehicleSubtype() != VEHICLE_SUBTYPE_BOAT &&
                        fDistance < 200.0f &&
                        pVehicle->HasSunk()) {
                        NotifyVehicleDeath(VehicleID);
                    } else {
                        /*if ((GetTickCount() - m_dwLastUndrivenProcessTick[VehicleID]) > 100 &&
                            byteSentUndrivenSync < 3 &&
                            pLocalPlayer && pLocalPlayer->ProcessUnoccupiedSync(VehicleID,
                                                                                m_pVehicles[VehicleID])) {
                            m_lastUndrivenId[VehicleID] = pNetGame->GetPlayerPool()->GetLocalPlayerID();
                            m_dwLastUndrivenProcessTick[VehicleID] = GetTickCount();
                            byteSentUndrivenSync++;
                        }*/

                        if (pNetGame->m_pNetSet->bManualVehicleEngineAndLight) {
                            pVehicle->ApplyEngineState(pVehicle->GetEngineState());
                            pVehicle->ApplyLightState(pVehicle->GetLightState());
                        } else {
                            if (pVehicle->GetEngineState() == -1) {
                                if (!pVehicle->IsDriverLocalPlayer())
                                    pVehicle->ApplyEngineState(0);
                                else
                                    pVehicle->ApplyEngineState(1);
                            } else if (pVehicle->GetEngineState() != -1) {
                                pVehicle->ApplyEngineState(pVehicle->GetEngineState());
                            }

                            pVehicle->ApplyLightState(pVehicle->GetLightState());
                        }

                        if (pVehicle->m_pVehicle != m_pGTAVehicles[VehicleID])
                            m_pGTAVehicles[VehicleID] = pVehicle->m_pVehicle;

                        //ProcessColors();
                        pVehicle->UpdateLastDrivenTime();
                        pVehicle->UpdateColor();
                        pVehicle->NeonProcess();
                        AxiomStyleProcess(VehicleID,pVehicle);
                        AxiomWheelProcess(VehicleID,pVehicle);
                        pVehicle->ProcessMarkers();
                    }
                }
            }
        }
    }
}
/*if((GetTickCount() - m_dwLastUndrivenProcessTick[x]) < 100 &&
					byteSentUndrivenSync < 3 &&
					pLocalPlayer && pLocalPlayer->ProcessUnoccupiedSync(x, m_pVehicles[x]))
				{
					m_lastUndrivenId[x] = pPlayerPool->GetLocalPlayerID();
					m_dwLastUndrivenProcessTick[x] = GetTickCount();
					byteSentUndrivenSync++;
				}*/
// 0.3.7
void CVehiclePool::NotifyVehicleDeath(VEHICLEID VehicleID)
{
    RakNet::BitStream bsDeath;
    bsDeath.Write(VehicleID);
    pNetGame->GetRakClient()->RPC(&RPC_VehicleDestroyed, &bsDeath, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false, UNASSIGNED_NETWORK_ID, NULL);

    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if(pPlayerPool)
    {
        CLocalPlayer *pLocalPlayer = pPlayerPool->GetLocalPlayer();
        if(pLocalPlayer)
            pLocalPlayer->m_LastVehicle = INVALID_VEHICLE_ID;
    }
}
// by viski
int CVehiclePool::CountVehicles()
{
    int count = 0;

    for (int i = 0; i < MAX_VEHICLES; ++i) {
        if (m_pVehicles[i] != nullptr) {
            ++count;
        }
    }

    return count;
}