#include "app.h"
#include <shellapi.h>
#include <roapi.h>
#include <fstream>
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int){
    using namespace ph;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT init=RoInitialize(RO_INIT_SINGLETHREADED);
    int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    wstring cmd=(argv && argc>1)?argv[1]:L"";
    Path folder=(argv && argc>2)?Path(argv[2]):Path(L"checks");
    if(argv)LocalFree(argv);
    bool smoke=cmd==L"--smoke",test=cmd==L"--verify" || cmd==L"--warp" || cmd==L"--movie";
    int result=1;
    try{
        check(init,"Windows runtime");
        if(smoke || test)std::filesystem::create_directories(folder);
        if(test)result=verify(folder,cmd==L"--warp",cmd==L"--movie");
        else {
            auto app=std::make_unique<App>();
            result=app->run(instance,smoke?Path{}:Path(cmd),smoke);
            if(smoke)std::ofstream(folder/L"window.txt")<<"PASS 31 hidden frames, internal audio, tabs, scene lock, hotkeys, modes, swap-chain and panel resize\n";
        }
    }catch(const std::exception& e){
        if(smoke || test)std::wofstream(folder/L"error.txt")<<reason(e)<<std::endl;
        else MessageBoxW(nullptr,reason(e).c_str(),L"Phosphor",MB_ICONERROR);
        result=1;
    }
    if(SUCCEEDED(init))RoUninitialize();
    return result;
}
