#pragma once

#include "main.h"

#define EXCEPTION_CHECK(env) \
	if ((env)->ExceptionCheck()) \
	{ \
		(env)->ExceptionDescribe(); \
		(env)->ExceptionClear(); \
		return; \
	}

class CJavaWrapper
{
public:
	CJavaWrapper(JNIEnv *env, jobject activity);
	~CJavaWrapper() {};

	std::string GetClipboardString();
	void SetPauseState(bool pause);
	void ShowLoadingScreen();
	void HideLoadingScreen();
	void ShowSpawn(int home, int fraction);
	void OnServerGuiPacket(int id, const char* data, int length);
	void ResetServerGui();
	jmethodID s_serverGuiPacket = nullptr;
	jmethodID s_resetServerGui = nullptr;
	//void ShowNumbers(int balance);
	//void BuyNumberResult(int status, int reason);
	//void ShowAZS(int fuelId, int maxFuel, float currentFuel, int price, int balance);
	void exitGame();

	jbyteArray as_byte_array(unsigned char* buf, int len) {
		JNIEnv* p;
		javaVM->GetEnv((void**)&p, JNI_VERSION_1_6);
		jbyteArray array = p->NewByteArray (len);
		p->SetByteArrayRegion (array, 0, len, reinterpret_cast<jbyte*>(buf));
		return array;
	}

	jobject activity;
	jmethodID s_setPauseState;
	jmethodID s_showLoadingScreen;
	jmethodID s_hideLoadingScreen;
	jmethodID s_exitGame;
	jmethodID s_showAuthorization;
	jmethodID s_hideAuthorization;
	jmethodID s_SetInterfaceWebUI;
	jmethodID s_showRegistration;
	jmethodID s_hideRegistration;
	jmethodID s_GetClipboardText;
	jmethodID s_showSpawn;
	//jmethodID s_showNumbers;
	//jmethodID s_buyNumberResult;
	//jmethodID s_showAZS;

	static JNIEnv *GetEnv();

	void HideAuthorization();
	void SetInterfaceWebUI(const char* url);

	void
	ShowAuthorization(char *nick, int id, bool ip_match, bool toggleAutoLogin, bool email_acvive);
};