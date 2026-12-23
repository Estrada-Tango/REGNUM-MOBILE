//
// Created by viski on 15.02.2025.
//

#include "CDialog.h"
#include "main.h"

#include "game/core/game.h"
#include "net/netgame.h"
#include "jniutil.h"
#include "util/CUtil.h"
#include <atomic>
extern CJavaWrapper *pJavaWrapper;
extern CNetGame *pNetGame;
extern CGame *pGame;

jobject CDialog::thiz = nullptr;
jclass  CDialog::clazz = nullptr;
bool    CDialog::bIsShow = false;
static std::atomic<int> activeDialogId{-1};
static std::atomic<unsigned> dialogRevision{0};
bool CDialog::IsRegistrationDialog(){return activeDialogId.load(std::memory_order_acquire)==2105;}

void CDialog::show(int id, int style, char caption[], char info[], char button1[], char button2[])
{
    activeDialogId.store(id,std::memory_order_release);
    ++dialogRevision;
    JNIEnv* env = CJavaWrapper::GetEnv();
    if (!env) return;

    jstring j_caption = env->NewStringUTF( caption );
    jstring j_info = env->NewStringUTF( info );
    jstring j_button1 = env->NewStringUTF( button1 );
    jstring j_button2 = env->NewStringUTF( button2 );


    jmethodID method = env->GetStaticMethodID(clazz, "show", "(IILjava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V");

    env->CallStaticVoidMethod(CDialog::clazz, method, id, style, j_caption, j_info, j_button1, j_button2);

    env->DeleteLocalRef(j_caption);
    env->DeleteLocalRef(j_info);
    env->DeleteLocalRef(j_button1);
    env->DeleteLocalRef(j_button2);

    CDialog::bIsShow = true;
}

void CDialog::rpcShowPlayerDialog(RPCParameters *rpcParams)
{
    unsigned char * Data = reinterpret_cast<unsigned char *>(rpcParams->input);
    int iBitLength = rpcParams->numberOfBitsOfData;

    uint16_t wDialogID = -1;
    uint8_t byteDialogStyle = 0;
    uint8_t len;
    char szBuff[4096+1];
    char title[64 * 3 + 1], info[4096+1], button1[20+1], button2[20+1];

    RakNet::BitStream bsData((unsigned char *)Data,(iBitLength/8)+1,false);

    bsData.Read(wDialogID);
    bsData.Read(byteDialogStyle);

    // title
    bsData.Read(len);
    bsData.Read(szBuff, len);
    szBuff[len] = '\0';
    cp1251_to_utf8(title, szBuff);

    // button1
    bsData.Read(len);
    bsData.Read(szBuff, len);
    szBuff[len] = '\0';
    cp1251_to_utf8(button1, szBuff);

    // button2
    bsData.Read(len);
    bsData.Read(szBuff, len);
    szBuff[len] = '\0';
    cp1251_to_utf8(button2, szBuff);

    // info
    stringCompressor->DecodeString(szBuff, 4096, &bsData);
    cp1251_to_utf8(info, szBuff);

    if(wDialogID < 0) return;

    CDialog::show(wDialogID, byteDialogStyle, title, info, button1, button2);
    pGame->DisplayHUD(false);
    pGame->FindPlayerPed()->ToggleControllable(false);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_dialogs_Dialog_nativeSendResponse(JNIEnv *env, jclass clazz, jint id,
                                                                jint button, jint item, jbyteArray str) {
    if (!str) return;
    jsize length = env->GetArrayLength(str);
    if(id==2105&&length>255)return;
    std::string message(length,'\0');
    if(length)env->GetByteArrayRegion(str,0,length,reinterpret_cast<jbyte*>(&message[0]));
    auto send=[id,button,item,message=std::move(message)](){
        if(!pNetGame||pNetGame->GetGameState()!=GAMESTATE_CONNECTED)return;
        RakNet::BitStream bsSend;
        bsSend.Write((uint16_t)id);bsSend.Write((uint8_t)button);bsSend.Write((uint16_t)item);
        uint8_t respLen=static_cast<uint8_t>(id==2105?message.size():strlen(message.c_str()));bsSend.Write(respLen);
        if(respLen)bsSend.Write(message.data(),respLen);
        pNetGame->m_pRakClient->RPC(&RPC_DialogResponse,&bsSend,HIGH_PRIORITY,RELIABLE,0,false,UNASSIGNED_NETWORK_ID,NULL);
        activeDialogId.store(-1,std::memory_order_release);
        CDialog::bIsShow=false;
        if(id!=2105&&pGame){pGame->DisplayHUD(true);pGame->FindPlayerPed()->ToggleControllable(true);}
    };
    if(id==2105){
        const auto revision=dialogRevision.load();
        CGame::PostToMainThread([revision,send=std::move(send)](){
            if(dialogRevision.load()!=revision||!CDialog::IsRegistrationDialog())return;
            CGame::StopRegistrationScene();send();
        });
    }else send();
}
