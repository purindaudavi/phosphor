#pragma once
#include <windows.h>
#include <wrl/client.h>
#include <stdexcept>
#include "core.h"
namespace ph {
using Microsoft::WRL::ComPtr;
struct Failure : std::runtime_error {
    HRESULT code;
    Failure(HRESULT hr,const char* op):std::runtime_error(op),code(hr){}
};
inline void check(HRESULT hr,const char* op){
    if(FAILED(hr))throw Failure(hr,op);
}
inline wstring hexCode(HRESULT hr){
    wchar_t tmp[24];swprintf_s(tmp,L"0x%08X",unsigned(hr));return tmp;
}
inline wstring wide(const std::string& s){
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);
    wstring r(n,L' ');MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),r.data(),n);
    return r;
}
inline wstring reason(const std::exception& e){
    auto* f=dynamic_cast<const Failure*>(&e);
    return wide(e.what())+(f?L"  "+hexCode(f->code):L"");
}
}
