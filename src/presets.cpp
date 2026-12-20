#include "platform.h"
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <fstream>

namespace ph {
using namespace winrt::Windows::Data::Json;
namespace {
void number(JsonObject& obj,const winrt::hstring& key,double value){
    obj.SetNamedValue(key,JsonValue::CreateNumberValue(value));
}
double readNum(JsonObject& obj,const winrt::hstring& key,double value){
    return obj.HasKey(key)?obj.GetNamedNumber(key):value;
}
void storeFile(const Path& path,const std::string& bytes){
    // Write next to the target and atomically replace only after flushing.
    Path temp=path;temp+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    HANDLE f=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create preset here");
    DWORD written=0;
    bool ok=WriteFile(f,bytes.data(),DWORD(bytes.size()),&written,nullptr) &&
            written==bytes.size() && FlushFileBuffers(f);
    CloseHandle(f);
    if(!ok || !MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(temp.c_str());throw std::runtime_error("Cannot save preset");
    }
}
}
void savePreset(const Path& path,const Settings& s,const Art& art){
    try{
        JsonObject obj;
        number(obj,L"phosphor",1);number(obj,L"mode",s.mode);number(obj,L"pattern",s.pattern);
        number(obj,L"color",s.color);number(obj,L"sweep",s.sweep);
        number(obj,L"lockedScene",s.lockedScene);number(obj,L"folds",s.folds);
#define NAME_INNER(n) L##n
#define NAME(n) NAME_INNER(#n)
#define SAVE_NUM(n,v,lo,hi) number(obj,NAME(n),s.n);
        PH_VALUES(SAVE_NUM)
#undef SAVE_NUM
#define SAVE_BOOL(n,v) obj.SetNamedValue(NAME(n),JsonValue::CreateBooleanValue(s.n));
        PH_FLAGS(SAVE_BOOL)
#undef SAVE_BOOL
        if(!art.loops.empty()){
            obj.SetNamedValue(L"title",JsonValue::CreateStringValue(art.name));
            JsonArray loops;
            for(auto& loop:art.loops){
                JsonArray coords;
                for(auto& p:loop){
                    coords.Append(JsonValue::CreateNumberValue(p.x));
                    coords.Append(JsonValue::CreateNumberValue(p.y));
                }
                loops.Append(coords);
            }
            obj.SetNamedValue(L"paths",loops);
        }
        storeFile(path,winrt::to_string(obj.Stringify()));
    }catch(const winrt::hresult_error&){throw std::runtime_error("Could not serialize preset");}
}
void loadPreset(const Path& path,Settings& dst,Art& art){
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file || file.tellg()<=0 || file.tellg()>4*1024*1024)
        throw std::runtime_error("Invalid preset size");
    std::string bytes(size_t(file.tellg()),0);file.seekg(0);
    if(!file.read(bytes.data(),bytes.size()))throw std::runtime_error("Cannot read preset");
    if(bytes.starts_with("\xef\xbb\xbf"))bytes.erase(0,3);
    try{
        JsonObject obj=JsonObject::Parse(winrt::to_hstring(bytes));
        if(obj.GetNamedNumber(L"phosphor")!=1)throw std::runtime_error("Unknown preset version");
        Settings s;Art shape;
        s.mode=int(clamp(readNum(obj,L"mode",s.mode),0.,4.));
        s.pattern=int(clamp(readNum(obj,L"pattern",s.pattern),0.,6.));
        s.sweep=int(clamp(readNum(obj,L"sweep",s.sweep),0.,3.));
        s.color=int(clamp(readNum(obj,L"color",s.color),0.,5.));
        s.lockedScene=int(clamp(readNum(obj,L"lockedScene",-1),-1.,double(SceneCount)-1));
        s.folds=int(clamp(readNum(obj,L"folds",7),3.,15.));
#define LOAD_NUM(n,v,lo,hi) s.n=float(readNum(obj,NAME(n),s.n));
        PH_VALUES(LOAD_NUM)
#undef LOAD_NUM
#define LOAD_BOOL(n,v) if(obj.HasKey(NAME(n)))s.n=obj.GetNamedBoolean(NAME(n));
        PH_FLAGS(LOAD_BOOL)
#undef LOAD_BOOL
        s.validate();
        if(obj.HasKey(L"paths")){
            shape.name=wstring(obj.GetNamedString(L"title").c_str()).substr(0,240);
            JsonArray paths=obj.GetNamedArray(L"paths");unsigned count=0;
            if(paths.Size()>128)throw std::runtime_error("Too many paths");
            for(auto entry:paths){
                auto pts=entry.GetArray();
                count+=pts.Size()/2;
                if(pts.Size()%2 || pts.Size()<4 || count>16384)
                    throw std::runtime_error("Invalid preset path");
                Loop p;
                for(unsigned i=0;i<pts.Size();i+=2){
                    double x=pts.GetNumberAt(i),y=pts.GetNumberAt(i+1);
                    if(!(fabs(x)<=1.1 && fabs(y)<=1.1))throw std::runtime_error("Invalid coordinates");
                    p.push_back({float(x),float(y)});
                }
                shape.loops.push_back(std::move(p));
            }
        }
        if(s.mode==Svg && shape.loops.empty())throw std::runtime_error("SVG preset is missing paths");
        dst=s;art=std::move(shape);
    }catch(const winrt::hresult_error&){throw std::runtime_error("Invalid Phosphor JSON preset");}
}
}
