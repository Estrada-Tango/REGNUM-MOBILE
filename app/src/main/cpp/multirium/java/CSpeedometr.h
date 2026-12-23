#ifndef MULTIRIUM_CSPEEDOMETR_H
#define MULTIRIUM_CSPEEDOMETR_H

#include <jni.h>

static class CSpeedometr {
public:

    enum
    {
        BUTTON_ENGINE,
        BUTTON_LIGHT,
        BUTTON_TURN_LEFT,
        BUTTON_TURN_RIGHT,
        BUTTON_TURN_ALL,
        BUTTON_DOOR,
        BUTTON_FAR
    };

    static bool bIsShow;
    static jclass clazz;
    static jobject thiz;
    static float fFuel;
    static int iMilliage;

    static void hide();
    static void show();
    static void update();
    static void updateSpeed();
    static void updateTurn(bool isTurn);
    static void tempToggle(bool toggle);
    static void updateFuel(float fuel);
};

#endif