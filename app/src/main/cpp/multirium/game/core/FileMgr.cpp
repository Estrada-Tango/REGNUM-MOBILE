//
// Created by x1y2z on 14.04.2023.
//

#include "FileMgr.h"
#include "CachePaths.h"
#include <cstring>
#include "main.h"
#include "vendor/armhook/patch.h"

void CFileMgr::SetDir(const char *path) {
    ( ( void(*)(const char *path) )(g_libGTASA + (VER_x32 ? 0x003F0C54 + 1 : 0x4D293C)) )(path);
}

FILE* CFileMgr::OpenFile(const char *path, const char *mode) {
    if(!path || !mode || !g_pszStorage)return nullptr;
    if(CachePaths::NewCache(g_pszStorage) && mode[0]=='r' && !strchr(mode,'+')){
        const auto relative=CachePaths::Resolve(g_pszStorage,path);
        if(relative.empty()){Log("[CACHE] FileMgr unresolved %s",path);return nullptr;}
        return fopen(CachePaths::Absolute(g_pszStorage,relative).c_str(),mode);
    }
    if(snprintf(ms_path,sizeof(ms_path),"%s%s",g_pszStorage,path)>=int(sizeof(ms_path)))return nullptr;

    auto file = fopen(ms_path, mode);

    if(!file) {
        Log("Fail open file %s", ms_path);
    }
    return file;
}

int32_t CFileMgr::CloseFile(FILE* file) {
    return fclose(file);
}

void CFileMgr::Initialise() {
    CHook::CallFunction<void>("_ZN8CFileMgr10InitialiseEv"); // ������� ����� �����
}
