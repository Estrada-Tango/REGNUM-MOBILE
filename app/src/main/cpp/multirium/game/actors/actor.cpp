#include "main.h"
#include "game.h"
#include "Streaming.h"
#include "game/modelinfo/ModelInfo.h"

extern CGame* pGame;

// 0.3.7
CActor::CActor(int iSkin, float fX, float fY, float fZ, float fAngle)
{
    m_spawnPosition = CVector(fX,fY,fZ);
    m_spawnAngle = fAngle;
    const int slot = CModelInfo::ResolvePedModelId(iSkin);
    if (slot < 0 || !CStreaming::TryLoadPedModel(iSkin))
        throw std::runtime_error("Ped model not loaded");

    ScriptCommand(&create_actor, 5, slot, fX, fY, fZ, &m_dwGTAId);

    m_pPed = GamePool_Ped_GetAt(m_dwGTAId);

    if (!m_pPed) throw std::runtime_error("Actor creation failed");
    ForceTargetRotation(fAngle);
    m_pPed->SetPosn(fX, fY, fZ);

    ScriptCommand(&set_actor_can_be_decapitated, m_dwGTAId, 0);
    ScriptCommand(&actor_set_collision, m_dwGTAId, 0);
    ScriptCommand(&task_stand_still, m_dwGTAId, -1);
    KeepStationary();
}
void CActor::KeepStationary()
{
    if (!m_pPed || GamePool_Ped_GetAt(m_dwGTAId) != m_pPed || !IsValidGamePed(m_pPed)) return;
    auto* p = m_pPed;
    p->m_bUsesCollision = false;
    p->physicalFlags.bCollidable = false;
    p->physicalFlags.bCanBeCollidedWith = false;
    p->physicalFlags.bApplyGravity = false;
    p->physicalFlags.bDisableCollisionForce = true;
    p->physicalFlags.bDisableMoveForce = true;
    p->physicalFlags.bDisableTurnForce = true;
    p->physicalFlags.bDontApplySpeed = true;
    p->bStayInSamePlace = true;
    p->bKindaStayInSamePlace = true;
    p->bFleeWhenStanding = false;
    p->bDontFight = true;
    p->bNeverEverTargetThisPed = true;
    p->m_nMoveState = PEDMOVE_STILL;
    p->SetVelocity(CVector(0,0,0));
    p->ResetTurnSpeed();
    p->m_vecFrictionMoveSpeed = CVector(0,0,0);
    p->m_vecFrictionTurnSpeed = CVector(0,0,0);
    const CVector d = p->GetPosition() - m_spawnPosition;
    if (d.SquaredMagnitude() > .0001f) p->SetPosn(m_spawnPosition);
    const float angle = DegToRad(m_spawnAngle);
    p->m_fCurrentRotation = angle;
    p->m_fAimingRotation = angle;
    p->SetHeading(angle);
}
// 0.3.7
CActor::~CActor()
{
    if (!m_pPed || GamePool_Ped_GetAt(m_dwGTAId) != m_pPed) return;
    auto modelId = m_pPed->m_nModelIndex;

    if (IsValidGamePed(m_pPed))
    {
        ((void (*)(CPed*))(g_libGTASA + (VER_x32 ? 0x004CE6A0 + 1 : 0x5CDC64)))(m_pPed);
    }

    m_pPed = nullptr;
    m_dwGTAId = 0;

    CStreaming::RemoveModelIfNoRefs(modelId);
}
void CActor::ForceTargetRotation(float fRotation)
{
    m_spawnAngle = fRotation;

    if (!m_pPed) return;
    if (!GamePool_Ped_GetAt(m_dwGTAId)) return;

    if (!IsValidGamePed(m_pPed))
    {
        return;
    }

    m_pPed->m_fCurrentRotation = DegToRad(fRotation);
    m_pPed->m_fAimingRotation = DegToRad(fRotation);

    ScriptCommand(&set_actor_z_angle, m_dwGTAId, fRotation);
}
// 0.3.7
void CActor::SetHealth(float fHealth)
{
	if (m_pPed) {
		m_pPed->m_fHealth = fHealth;
	}
}
// 0.3.7
void CActor::SetInvulnerable(bool bInvulnerable)
{
	m_bInvulnerable = bInvulnerable;

	if (bInvulnerable) {
		ScriptCommand(&set_actor_immunities, m_dwGTAId, 1, 1, 1, 1, 1);
	}
	else {
		ScriptCommand(&set_actor_immunities, m_dwGTAId, 0, 0, 0, 0, 0);
	}
}
// 0.3.7 (adapted)
void CActor::ApplyAnimation(const char* szAnimName, const char* szAnimLib, float fDelta,
	int bLoop, int bLockX, int bLockY, int bFreeze, int iTime)
{
	if (!m_pPed) return;
	if (!GamePool_Ped_GetAt(m_dwGTAId)) return;

	if (!strcasecmp(szAnimLib, "SEX")) return;

	if (!pGame->IsAnimationLoaded(szAnimLib)) {
		pGame->RequestAnimation(szAnimLib);

        ScriptCommand(&apply_animation, m_dwGTAId, szAnimName, szAnimLib, fDelta, bLoop, bLockX, bLockY, bFreeze, iTime);
		return;
	}

	ScriptCommand(&apply_animation, m_dwGTAId, szAnimName, szAnimLib, fDelta, bLoop, bLockX, bLockY, bFreeze, iTime);
}
// 0.3.7
void CActor::ClearAnimation()
{
	if (m_pPed) {
		// CPedIntelligence::FlushImmediately
		//((void (*)(PED_TASKS_TYPE*, bool))(g_libGTASA + 0x4C0A44 + 1))(m_pPed->Tasks, true);
	}
}
// 0.3.7
void CActor::SetFacingAngle(float fAngle)
{
    m_spawnAngle = fAngle;
	if (m_pPed && GamePool_Ped_GetAt(m_dwGTAId)) {
		m_pPed->m_fAimingRotation = DegToRad(fAngle);
	}
}