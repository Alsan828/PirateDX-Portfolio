#pragma once
// A small additive layer on top of an already sampled local pose. One file
// is shared by the editor and the opt-in prologue. No simulation state here.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <map>
#include <fstream>
#include <sstream>
#include <locale>
#include <iomanip>

namespace ActionProfile {
using namespace DirectX;
constexpr int Translation=24;
constexpr int End=60000;
inline int Tick(float phase){return int(std::clamp(phase,0.f,1.f)*End+.5f);}
inline bool Bone(int n){return n>=0 && n<=Translation && n!=10 && n!=15 && n!=19 && n!=23;}
inline bool Valid(const XMFLOAT3& v,int n) {
    const float lim=n==Translation?60.f:145.f;
    return std::abs(v.x)<=lim && std::abs(v.y)<=lim && std::abs(v.z)<=lim;
}
inline XMFLOAT3 Mix(XMFLOAT3 a,XMFLOAT3 b,float t){
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}
inline bool Zero(const XMFLOAT3& v){return v.x==0 && v.y==0 && v.z==0;}
struct Lane {
    XMFLOAT3 base{};
    std::map<int,XMFLOAT3> keys;
    XMFLOAT3 Local(int t) const {
        auto hi=keys.lower_bound(t);
        if(hi!=keys.end() && hi->first==t)return hi->second;
        if(keys.empty() || t<=0 || t>=End)return {};
        const bool first=hi==keys.begin(),last=hi==keys.end();
        const int a=first?0:std::prev(hi)->first,b=last?End:hi->first;
        const float u=float(t-a)/float(b-a);
        // Monotone cubic Hermite. Preserve velocity through intermediate
        // poses in the same direction. Stop at a reversal, never overshoot.
        const auto x=first?XMFLOAT3{}:std::prev(hi)->second;
        const auto y=last?XMFLOAT3{}:hi->second;
        const bool wrap=keys.size()>2&&keys.begin()->first==0&&keys.rbegin()->first==End&&
            keys.begin()->second.x==keys.rbegin()->second.x&&keys.begin()->second.y==keys.rbegin()->second.y&&
            keys.begin()->second.z==keys.rbegin()->second.z;
        XMFLOAT3 prev{},next{};
        int before=0,after=End;
        if(!first&&std::prev(hi)!=keys.begin()){
            auto p=std::prev(hi,2);prev=p->second;before=p->first;
        }else if(a==0&&wrap){
            auto p=std::prev(keys.end(),2);prev=p->second;before=p->first-End;
        }
        if(!last&&std::next(hi)!=keys.end()){
            auto p=std::next(hi);next=p->second;after=p->first;
        }else if(b==End&&wrap){
            auto p=std::next(keys.begin());next=p->second;after=p->first+End;
        }
        auto tangent=[](float d0,float d1,float h0,float h1){
            if(h0<=0||h1<=0||d0*d1<=0)return 0.f;
            const float w0=2*h1+h0,w1=2*h0+h1;
            return (w0+w1)/(w0*h0/d0+w1*h1/d1);
        };
        const float span=float(b-a),v=1-u;
        auto axis=[&](float p,float l,float r,float n){
            const float m0=tangent(l-p,r-l,float(a-before),span);
            const float m1=tangent(r-l,n-r,span,float(after-b));
            return std::clamp(l+(r-l)*(u*u*(3.f-2.f*u))+span*u*v*(v*m0-u*m1),std::min(l,r),std::max(l,r));
        };
        return {axis(prev.x,x.x,y.x,next.x),axis(prev.y,x.y,y.y,next.y),axis(prev.z,x.z,y.z,next.z)};
    }
    XMFLOAT3 Value(int tick) const {
        auto d=Local(tick);
        return {base.x+d.x,base.y+d.y,base.z+d.z};
    }
};
struct Track{
    std::map<int,Lane> lanes;
    const Lane& Get(int i) const {
        static const Lane none;
        auto it=lanes.find(i);return it==lanes.end()?none:it->second;
    }
    bool Empty()const {
        for(auto& part:lanes)if(!part.second.keys.empty() || !Zero(part.second.base))return false;
        return true;
    }
};
// Legacy clips have a bind-pose prop socket with its long axis pointed
// straight up the sleeve. Orient the display mesh in the palm frame only
// for that placeholder. Authored rotations and procedural poses win.
inline void FitDisplaySocket(CubeRigPose& p,std::string_view id){
    if(id!="cutlass/idle"&&id!="character/armed_idle"&&id!="character/guard"&&
       id.find("player/sword_")!=0&&id.find("melee/")!=0&&id.find("sword_shield/")!=0)return;
    auto& q=p.rotations[size_t(CubeRigNodeId::WeaponGrip)];
    if(std::abs(q.x)+std::abs(q.y)+std::abs(q.z)>.00001f)return;
    const bool rest=id=="character/armed_idle" || id=="cutlass/idle";
    const bool raised=id=="character/guard" || id=="melee/block";
    if(rest){
        // Separate the silhouette from the belt and soften the previously
        // straight line from the upper arm through the hand.
        const auto turn=[&](int n,float x,float y,float z){
            auto& rot=p.rotations[n];
            XMStoreFloat4(&rot,XMQuaternionNormalize(XMQuaternionMultiply(
                XMLoadFloat4(&rot),XMQuaternionRotationRollPitchYaw(x,y,z))));
        };
        turn(11,.008f,-.036f,.013f);
        turn(12,.143f,.066f,.147f);
        turn(13,-.048f,.016f,.018f);
        turn(14,.082f,.028f,-.067f);
    }
    const auto basis=rest?XMQuaternionRotationRollPitchYaw(2.436f,.47f,-.12f):
        raised?XMQuaternionRotationRollPitchYaw(2.22f,.19f,.05f):
               XMQuaternionRotationRollPitchYaw(2.105f,.22f,-.058f);
    XMStoreFloat4(&q,basis);
}
inline void Apply(CubeRigPose& p,const Track& track,float phase) {
    if(track.lanes.empty() || !std::isfinite(phase))return;
    int t=Tick(phase);
    for(auto& part:track.lanes){
        const int n=part.first;
        const auto v=part.second.Value(t);
        if(!Bone(n)||Zero(v))continue;
        if(n==Translation){
            auto& root=p.positions[0];
            root.x+=v.x*.01f;root.y+=v.y*.01f;root.z+=v.z*.01f;
        }else{
            auto& q=p.rotations[n];
            const auto add=XMQuaternionRotationRollPitchYaw(XMConvertToRadians(v.x),XMConvertToRadians(v.y),XMConvertToRadians(v.z));
            XMStoreFloat4(&q,XMQuaternionNormalize(XMQuaternionMultiply(add,XMLoadFloat4(&q))));
        }
    }
}
struct Profile {
    using Key=std::pair<int,std::string>;
    std::map<Key,Track> tracks;
    const Track* Find(int actor,const std::string& id)const {
        auto it=tracks.find({actor,id});return it==tracks.end() || it->second.Empty()?nullptr:&it->second;
    }
    std::string Encode()const {
        std::ostringstream ss;ss.imbue(std::locale::classic());ss<<std::setprecision(9)<<"PIRATEDX_ACTIONLAB 1\n";
        for(auto& row:tracks) for(auto& part:row.second.lanes){
            const auto put=[&](int t,const XMFLOAT3& v){
                ss<<row.first.first<<' '<<row.first.second<<' '<<part.first<<' '<<t<<' '<<v.x<<' '<<v.y<<' '<<v.z<<'\n';
            };
            if(!Zero(part.second.base))put(-1,part.second.base);
            for(auto& k:part.second.keys)put(k.first,k.second);
        }
        return ss.str();
    }
    bool Load(const std::wstring& file) {
        std::ifstream f(file.c_str(),std::ios::binary|std::ios::ate);
        if(!f || f.tellg()>16*1024*1024 || f.tellg()<=0)return false;
        f.seekg(0);
        std::string line;
        if(!std::getline(f,line) || (line!="PIRATEDX_ACTIONLAB 1" && line!="PIRATEDX_ACTIONLAB 1\r"))return false;
        Profile tmp;
        size_t count=0;
        while(std::getline(f,line)){
            if(line.empty()||line=="\r")continue;
            if(line.size()>250 || ++count>160000)return false;
            std::istringstream ss(line); ss.imbue(std::locale::classic());
            int actor,n,t;std::string id,extra;XMFLOAT3 v{};
            if(!(ss>>actor>>id>>n>>t>>v.x>>v.y>>v.z) || (ss>>extra) ||
               actor<0||actor>=5 || !Bone(n)|| t< -1 || t>End || !Valid(v,n) ||
               id.size()>80 || id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789/_-")!=std::string::npos)return false;
            auto& lane=tmp.tracks[{actor,id}].lanes[n];
            if(t<0)lane.base=v;
            else if(!lane.keys.emplace(t,v).second)return false;
        }
        if(!f.eof() || f.bad())return false;
        tracks.swap(tmp.tracks);
        return true;
    }
};
}
