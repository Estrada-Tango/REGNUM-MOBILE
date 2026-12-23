#include "jniutil.h"
#include "game/core/game.h"
#include "..//net/netgame.h"
#include "game/custom/GPS.h"
extern CGame *pGame;
extern CNetGame *pNetGame;
JNIEnv *CJavaWrapper::GetEnv() {
    JNIEnv *env = nullptr;
    int getEnvStat = javaVM->GetEnv((void **) &env, JNI_VERSION_1_6);

    if (getEnvStat == JNI_EDETACHED) {
        Log("GetEnv: not attached");
        if (javaVM->AttachCurrentThread(&env, NULL) != 0) {
            Log("Failed to attach");
            return nullptr;
        }
    }
    if (getEnvStat == JNI_EVERSION) {
        Log("GetEnv: version not supported");
        return nullptr;
    }

    if (getEnvStat == JNI_ERR) {
        Log("GetEnv: JNI_ERR");
        return nullptr;
    }

    return env;
}
CJavaWrapper::CJavaWrapper(JNIEnv *env, jobject activity)
{
    this->activity = env->NewGlobalRef(activity);

    jclass clas = env->GetObjectClass(activity);
    if(!clas)
    {
        Log("no clas");
        return;
    }

    s_showLoadingScreen = env->GetMethodID(clas, "showLoadingScreen", "()V");
    s_hideLoadingScreen = env->GetMethodID(clas, "hideLoadingScreen", "()V");
    s_setPauseState = env->GetMethodID(clas, "setPauseState", "(Z)V");
    s_SetInterfaceWebUI = env->GetMethodID(clas, "SetInterfaceWebUI", "(Ljava/lang/String;)V");
    s_exitGame = env->GetMethodID(clas, "exitGame", "()V");
    s_showSpawn = env->GetMethodID(clas, "ShowSpawn", "(II)V");

    s_serverGuiPacket = env->GetMethodID(clas, "onServerGuiPacket", "(I[B)V");
    if (env->ExceptionCheck()) env->ExceptionClear();
    s_resetServerGui = env->GetMethodID(clas, "resetServerGui", "()V");
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(clas);
}
void CJavaWrapper::ShowLoadingScreen()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_showLoadingScreen);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::HideLoadingScreen()
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_hideLoadingScreen);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::SetPauseState(bool pause)
{
    JNIEnv* p;
    javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
    p->CallVoidMethod(activity, s_setPauseState, pause);
    EXCEPTION_CHECK(p);
}

void CJavaWrapper::SetInterfaceWebUI(const char* url)
{
    JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (!env)
    {
        Log("No env");
        return;
    }

    jstring jurl = env->NewStringUTF(url);

    env->CallVoidMethod(activity, s_SetInterfaceWebUI, jurl);

    env->DeleteLocalRef(jurl);

    EXCEPTION_CHECK(env);
}


extern "C"
JNIEXPORT void JNICALL Java_com_multirium_mobile_core_Samp_sendSpawnClick(JNIEnv* pEnv, jobject thiz, jint id)
{
    if (!pNetGame) return;

    Log("sendSpawnClick CALLED: id=%d", id);

    RakNet::BitStream bsSend;
    bsSend.Write((uint8_t)242);
    bsSend.Write((uint32_t)0x42);
    bsSend.Write((uint8_t)0);
    bsSend.Write((uint8_t)id);

    pNetGame->GetRakClient()->Send(&bsSend, SYSTEM_PRIORITY, RELIABLE_SEQUENCED, 0);
}

void CJavaWrapper::ShowSpawn(int home, int fraction)
{
    Log("ShowSpawn CALLED: home=%d fraction=%d", home, fraction);

    JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (!env)
    {
        Log("ShowSpawn: No env");
        return;
    }

    Log("ShowSpawn: Calling Java method s_showSpawn");
    env->CallVoidMethod(this->activity, this->s_showSpawn, (jint)home, (jint)fraction);
    Log("ShowSpawn: Java method called successfully");
}

void CJavaWrapper::exitGame() {

    JNIEnv* env;
    javaVM->GetEnv((void**)&env, JNI_VERSION_1_6);

    if (!env)
    {
        Log("No env");
        return;
    }

    env->CallVoidMethod(this->activity, this->s_exitGame);
}

extern "C" JNIEXPORT void JNICALL Java_com_nvidia_devtech_NvEventQueueActivity_sendCommand(JNIEnv* pEnv, jobject thiz, jbyteArray str)
{
jboolean isCopy = true;

jbyte* pMsg = pEnv->GetByteArrayElements(str, &isCopy);
jsize length = pEnv->GetArrayLength(str);

std::string szStr((char*)pMsg, length);

if(pNetGame) {
pNetGame->SendChatCommand((char*)szStr.c_str());
}

pEnv->ReleaseByteArrayElements(str, pMsg, JNI_ABORT);
}


void CJavaWrapper::OnServerGuiPacket(int id, const char* data, int length) {
    JNIEnv* env = GetEnv();
    if (!env || !s_serverGuiPacket || length < 2 || length > 2048) return;
    jbyteArray bytes = env->NewByteArray(length);
    if (!bytes) { if (env->ExceptionCheck()) env->ExceptionClear(); return; }
    env->SetByteArrayRegion(bytes, 0, length, reinterpret_cast<const jbyte*>(data));
    if (!env->ExceptionCheck()) env->CallVoidMethod(activity, s_serverGuiPacket, (jint)id, bytes);
    env->DeleteLocalRef(bytes);
    EXCEPTION_CHECK(env);
}
void CJavaWrapper::ResetServerGui() {
    JNIEnv* env = GetEnv();
    if (!env || !s_resetServerGui) return;
    env->CallVoidMethod(activity, s_resetServerGui);
    EXCEPTION_CHECK(env);
}
extern "C" JNIEXPORT void JNICALL
Java_com_multirium_mobile_core_Samp_sendServerGuiPacket(JNIEnv* env, jobject, jint id, jbyteArray payload) {
    if (!payload || id < 0 || id > 255 || !pNetGame || !pNetGame->GetRakClient() || !pNetGame->GetRakClient()->IsConnected()) return;
    const jsize length = env->GetArrayLength(payload);
    if (length < 2 || length > 2048) return;
    char data[2048];
    env->GetByteArrayRegion(payload, 0, length, reinterpret_cast<jbyte*>(data));
    if (env->ExceptionCheck()) { env->ExceptionClear(); return; }
    RakNet::BitStream bs;
    bs.Write((uint8_t)251);
    bs.Write((uint8_t)id);
    bs.Write((uint16_t)length);
    bs.Write(data, length);
    if(id==75)GPS::NoteMapRequest(data,length);
    const bool sent = pNetGame->GetRakClient()->Send(&bs, SYSTEM_PRIORITY, RELIABLE_ORDERED, 0);
    if (id == 75) Log("[MAP75] send bytes=%d ok=%d", (int)length, (int)sent);
}
