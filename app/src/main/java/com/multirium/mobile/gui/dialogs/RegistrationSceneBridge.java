package com.multirium.mobile.gui.dialogs;

/** UI requests only; native rendering state is owned by the game thread. */
final class RegistrationSceneBridge {
    private static native void nativeSelect(int sex,int skin);
    private static native int nativeStatus(int sex,int skin);
    private static native void nativeStop();
    static void select(int sex,int skin){try{nativeSelect(sex,skin);}catch(UnsatisfiedLinkError ignored){}}
    static int status(int sex,int skin){try{return nativeStatus(sex,skin);}catch(UnsatisfiedLinkError e){return -1;}}
    static void stop(){try{nativeStop();}catch(UnsatisfiedLinkError ignored){}}
}
