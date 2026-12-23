#pragma once

class CPlayerTags
{
public:
    CPlayerTags();
    ~CPlayerTags();

    void Render();
    void AddChatBubble(PLAYERID playerId, char* szText, uint32_t dwColor, float fDistance, uint32_t dwTime);
    void ResetChatBubble(PLAYERID playerId);
    void DrawChatBubble(PLAYERID playerId, CVector* vec, float fDistance);

private:
    uint32_t m_dwColors[MAX_PLAYERS];
    float m_fDistance[MAX_PLAYERS];
    float m_fTrueX[MAX_PLAYERS];
    uint32_t m_dwTime[MAX_PLAYERS];
    uint32_t m_dwStartTime[MAX_PLAYERS];
    char* m_pSzText[MAX_PLAYERS];
    char* m_pSzTextWithoutColors[MAX_PLAYERS];
    bool m_bChatBubbleStatus[MAX_PLAYERS];
    int m_iOffset[MAX_PLAYERS];

    uint32_t m_iVoiceTime[MAX_PLAYERS];
    uint32_t m_iLastVoiceTimeUpdated[MAX_PLAYERS];
    PLAYERID m_iPlayerIDs[MAX_PLAYERS];

    void Draw(CVector* vec, const char* name, PLAYERID playerId,
              float fDist, float fHealth, float fArmour, uint32_t afkSeconds);
};
