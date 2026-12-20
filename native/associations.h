// SPDX-License-Identifier: GPL-3.0-only
// Per-user registration only. The shell owns the user's default choices.
#include <shlobj.h>
static LONG register_value(const wchar_t *key,const wchar_t *name,const wchar_t *value){
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,name,REG_SZ,value,
                           (DWORD)((wcslen(value)+1)*sizeof(wchar_t)));
}
static int media_registration(const wchar_t *exe,int remove){
    static const wchar_t caps[]=L"Software\\quickplayer\\Capabilities";
    static const wchar_t types[]=L"Software\\quickplayer\\Capabilities\\FileAssociations";
    static const wchar_t registered[]=L"Software\\RegisteredApplications";
    static const wchar_t prog[]=L"Software\\Classes\\quickplayer.Media";
    static const wchar_t open[]=L"Software\\Classes\\quickplayer.Media\\shell\\open\\command";
    static const wchar_t *exts[]={
        L".mp4",L".m4v",L".mkv",L".webm",L".mov",L".avi",L".mpeg",L".mpg",
        L".ts",L".m2ts",L".mts",L".ogv",L".flv",L".wmv",L".3gp",L".mp3",
        L".m4a",L".aac",L".flac",L".wav",L".ogg",L".oga",L".opus",L".mka",
        L".wma",L".aif",L".aiff",NULL};
    wchar_t cmd[32800],icon[32800],key[128];
    swprintf(cmd,32800,L"\"%ls\" \"%%1\"",exe);
    swprintf(icon,32800,L"\"%ls\",0",exe);
    if(remove){
        // A newer installation or another portable copy may own the entry.
        wchar_t current[32800];
        DWORD bytes=sizeof(current);
        if(RegGetValueW(HKEY_CURRENT_USER,open,NULL,RRF_RT_REG_SZ,NULL,current,&bytes)
           || _wcsicmp(cmd,current)) return 0;
        RegDeleteKeyValueW(HKEY_CURRENT_USER,registered,L"quickplayer");
        RegDeleteTreeW(HKEY_CURRENT_USER,caps);
        RegDeleteTreeW(HKEY_CURRENT_USER,prog);
    }else if(register_value(prog,NULL,L"quickplayer media") ||
             register_value(L"Software\\Classes\\quickplayer.Media\\DefaultIcon",NULL,icon) ||
             register_value(open,NULL,cmd) ||
             register_value(caps,L"ApplicationName",L"quickplayer") ||
             register_value(caps,L"ApplicationDescription",L"Play video and audio with quickplayer") ||
             register_value(caps,L"ApplicationIcon",icon)) return 1;
    for(int i=0;exts[i];i++){
        swprintf(key,128,L"Software\\Classes\\%ls\\OpenWithProgids",exts[i]);
        if(remove) RegDeleteKeyValueW(HKEY_CURRENT_USER,key,L"quickplayer.Media");
        else if(register_value(types,exts[i],L"quickplayer.Media") ||
                RegSetKeyValueW(HKEY_CURRENT_USER,key,L"quickplayer.Media",REG_NONE,NULL,0))
            return 1;
    }
    if(!remove && register_value(registered,L"quickplayer",caps)) return 1;
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,NULL,NULL);
    return 0;
}
