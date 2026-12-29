#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <tuple>

// Opt-in load diagnostics, shared by decoder workers and the device owner.
// This ledger retains numbers/paths only, never file bytes or graphics objects.
namespace TownLoadObservation {
using Clock=std::chrono::steady_clock;
inline std::atomic<bool> enabled{false};
inline std::atomic<unsigned> phase{0}; // 0: before authored-entry ready, 1: after ready
inline std::atomic<uint64_t> dropped{0},nextLibrary{0};
inline thread_local uint64_t currentLibrary=0;
inline constexpr size_t maximumRows=8192,maximumViews=4096;
using Descriptor=std::array<uint64_t,16>;
struct Key {
    unsigned phase=0;std::string operation,path;
    uint64_t library=0,device=0;uint32_t kind=UINT32_MAX;
    uint64_t signature=0;Descriptor descriptor{};
    bool operator<(const Key& b)const{
        return std::tie(phase,operation,path,library,device,kind,signature,descriptor)<
            std::tie(b.phase,b.operation,b.path,b.library,b.device,b.kind,b.signature,b.descriptor);
    }
};
struct Value {uint64_t calls=0,failures=0,bytes=0;double totalMs=0,maxMs=0;};
struct View {Key key;uint64_t bytes=0,registryReferences=0;};
inline std::mutex mutex;
inline std::map<Key,Value> rows;
inline std::map<uintptr_t,View> views;
inline uint64_t registrations=0,releases=0,unmatchedReleases=0;
inline Clock::time_point began{},ready{};
inline void AddLocked(const Key& key,uint64_t bytes,double ms,bool success){
    auto found=rows.find(key);
    if(found==rows.end()){
        if(rows.size()>=maximumRows){++dropped;return;}
        found=rows.emplace(key,Value{}).first;
    }
    auto& v=found->second;++v.calls;v.failures+=!success;v.bytes+=bytes;
    v.totalMs+=ms;v.maxMs=std::max(v.maxMs,ms);
}
inline void Add(Key key,uint64_t bytes=0,double ms=0,bool success=true)noexcept{
    if(!enabled.load(std::memory_order_relaxed))return;
    try{std::lock_guard<std::mutex> lock(mutex);AddLocked(key,bytes,ms,success);}catch(...){++dropped;}
}
inline Key MakeKey(const char* operation,const std::filesystem::path& path={},uint32_t kind=UINT32_MAX,
    uintptr_t device=0,uint64_t signature=0){
    Key key;key.phase=phase.load(std::memory_order_relaxed);key.operation=operation;
    if(!path.empty())key.path=std::filesystem::absolute(path).lexically_normal().generic_u8string();
    key.library=currentLibrary;key.device=device;key.kind=kind;key.signature=signature;return key;
}
class Scope {
    bool active=false;Clock::time_point start{};Key key;
public:
    uint64_t bytes=0;
    explicit Scope(const char* operation,const std::filesystem::path& path={},uint32_t kind=UINT32_MAX,
        uintptr_t device=0)noexcept{
        if(!enabled.load(std::memory_order_relaxed))return;
        try{key=MakeKey(operation,path,kind,device);start=Clock::now();active=true;}catch(...){++dropped;}
    }
    Scope(const Scope&)=delete;
    void Finish(bool success=true,uint64_t signature=0)noexcept{
        if(!active)return;const auto stop=Clock::now();active=false;key.signature=signature;
        Add(std::move(key),bytes,std::chrono::duration<double,std::milli>(stop-start).count(),success);
    }
    ~Scope(){Finish(false);}
};
class LibraryScope {
    uint64_t previous=currentLibrary;
public:
    explicit LibraryScope(uint64_t id){currentLibrary=id;}
    ~LibraryScope(){currentLibrary=previous;}
};
inline uint64_t LibraryBegin(uintptr_t device)noexcept{
    if(!enabled.load(std::memory_order_relaxed))return 0;
    const auto id=++nextLibrary;
    try{auto key=MakeKey("library_begin",{},UINT32_MAX,device);key.library=id;Add(std::move(key));}catch(...){++dropped;}
    return id;
}
inline void LibraryEnd(uint64_t id,uintptr_t device)noexcept{
    if(!id||!enabled.load(std::memory_order_relaxed))return;
    try{auto key=MakeKey("library_end",{},UINT32_MAX,device);key.library=id;Add(std::move(key));}catch(...){++dropped;}
}
inline void Request(const std::filesystem::path& path,uint32_t kind,uintptr_t device,bool hit,bool prepared)noexcept{
    if(!enabled.load(std::memory_order_relaxed))return;
    try{Add(MakeKey(prepared?(hit?"prepared_library_hit":"prepared_library_miss"):
        (hit?"library_hit":"library_miss"),path,kind,device));}catch(...){++dropped;}
}
inline void Upload(uintptr_t view,uintptr_t device,const std::filesystem::path& path,uint32_t kind,
    uint64_t signature,uint64_t bytes,const Descriptor& descriptor)noexcept{
    if(!enabled.load(std::memory_order_relaxed))return;
    try{
        auto key=MakeKey("texture_upload",path,kind,device,signature);key.descriptor=descriptor;
        std::lock_guard<std::mutex> lock(mutex);AddLocked(key,bytes,0,true);
        if(views.size()>=maximumViews||views.count(view)){++dropped;return;}
        views.emplace(view,View{std::move(key),bytes,0});
    }catch(...){++dropped;}
}
inline void Register(uintptr_t view)noexcept{
    if(!enabled.load(std::memory_order_relaxed))return;
    try{std::lock_guard<std::mutex> lock(mutex);auto found=views.find(view);
        if(found!=views.end()){++found->second.registryReferences;++registrations;}
    }catch(...){++dropped;}
}
inline void Release(uintptr_t view)noexcept{
    if(!enabled.load(std::memory_order_relaxed))return;
    try{std::lock_guard<std::mutex> lock(mutex);auto found=views.find(view);
        if(found==views.end())return; // Unobserved resource can predate this audit.
        auto& v=found->second;
        if(!v.registryReferences){++unmatchedReleases;return;}
        --v.registryReferences;++releases;
        auto key=v.key;key.phase=phase.load(std::memory_order_relaxed);key.operation="registry_lease_release";
        AddLocked(key,v.bytes,0,true);
        if(!v.registryReferences)views.erase(found);
    }catch(...){++dropped;}
}
inline void Stop()noexcept{enabled.store(false,std::memory_order_relaxed);}
inline void Start(){
    // Constructed after program globals; disable callbacks before their teardown.
    struct ShutdownGuard{~ShutdownGuard(){Stop();}};static ShutdownGuard shutdownGuard;
    std::lock_guard<std::mutex> lock(mutex);
    if(enabled.load())throw std::runtime_error("Town load observation already active");
    rows.clear();views.clear();dropped=0;nextLibrary=0;registrations=releases=unmatchedReleases=0;
    phase=0;began=Clock::now();ready={};enabled=true;
}
inline void MarkReady(){if(enabled.load()){ready=Clock::now();phase=1;}}
inline bool Healthy()noexcept{
    try{std::lock_guard<std::mutex> lock(mutex);bool read=false,decoded=false,uploaded=false;
        for(const auto& item:rows){const auto& k=item.first;const auto& v=item.second;
            read|=k.operation=="reader_read_allocate"&&v.bytes>0;
            decoded|=k.operation=="ptown_decode"&&v.calls>v.failures;
            uploaded|=k.operation=="texture_upload"&&v.calls>0;
        }
        return enabled.load()&&ready!=Clock::time_point{}&&!dropped.load()&&!unmatchedReleases&&read&&decoded&&uploaded;
    }catch(...){return false;}
}
inline void String(std::ostream& out,const std::string& value){
    constexpr char hex[]="0123456789abcdef";out<<'"';
    for(unsigned char c:value){if(c=='"'||c=='\\')out<<'\\'<<char(c);
        else if(c<32)out<<"\\u00"<<hex[c>>4]<<hex[c&15];else out<<char(c);}
    out<<'"';
}
inline void Write(std::ostream& out){
    if(!enabled.load()){out<<"null";return;}
    std::lock_guard<std::mutex> lock(mutex);
    out<<"{\"enabled\":true,\"dropped\":"<<dropped.load()<<",\"row_limit\":"<<maximumRows
       <<",\"ready_seconds\":"<<(ready==Clock::time_point{}?-1:std::chrono::duration<double>(ready-began).count())
       <<",\"registrations\":"<<registrations<<",\"registry_lease_releases\":"<<releases
       <<",\"unmatched_releases\":"<<unmatchedReleases<<",\"retained_observed_views\":"<<views.size()
       <<",\"physical_eviction_observed\":false,\"rows\":[";
    bool first=true;for(const auto& item:rows){const auto& k=item.first;const auto& v=item.second;
        if(!first)out<<',';first=false;out<<"{\"phase\":"<<k.phase<<",\"operation\":";String(out,k.operation);
        out<<",\"path\":";String(out,k.path);out<<",\"library\":"<<k.library<<",\"device\":"<<k.device
           <<",\"kind\":"<<k.kind<<",\"fnv64\":\""<<k.signature<<"\",\"descriptor\":[";
        for(size_t i=0;i<k.descriptor.size();++i){if(i)out<<',';out<<k.descriptor[i];}
        out<<"],\"calls\":"<<v.calls<<",\"failures\":"<<v.failures<<",\"bytes\":"<<v.bytes
           <<",\"total_ms\":"<<v.totalMs<<",\"maximum_ms\":"<<v.maxMs<<'}';
    }
    out<<"]}";
}
}
