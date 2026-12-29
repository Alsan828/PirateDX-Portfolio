#pragma once
#include "face.h"
struct Record {
    XMFLOAT3 xyz, normal;
    XMFLOAT4 tangent;
    XMFLOAT2 uv;
    float joint, adjacent, blend;
};
static_assert(sizeof(Record)==60);
// Dual quaternions preserve limb volume when elbows and shoulders fold.
// The sign correction selects the short arc for each pair of influences.
struct Rigid {
    XMVECTOR real,dual;
    static Rigid From(const XMMATRIX& m){
        const auto q=XMQuaternionNormalize(XMQuaternionRotationMatrix(m));
        return {q,.5f*XMQuaternionMultiply(q,XMVectorSetW(m.r[3],0))};
    }
    Rigid Mix(const Rigid& b,float t)const{
        if(t<=0)return *this;
        const float s=XMVectorGetX(XMVector4Dot(real,b.real))<0?-t:t;
        const auto q=real*(1.f-t)+b.real*s;
        const auto inv=XMVector4ReciprocalLength(q);
        return {q*inv,(dual*(1.f-t)+b.dual*s)*inv};
    }
    XMVECTOR Point(XMVECTOR v)const{
        return XMVector3Rotate(v,real)+2.f*XMQuaternionMultiply(XMQuaternionConjugate(real),dual);
    }
};
// The three existing meshes have fully modelled hands but no finger bones.
// Work in bind space, using the knuckle line and spread of each model.
struct Grip {
    float left=0, right=0, center=0, midZ=0;
    static Grip Pose(unsigned actor,int stage,float t,bool /*automatic*/,bool helm){
        if(actor>2)return {};
        Grip g{.21f,.24f,actor==0?.252f:actor==1?.237f:.225f,actor==0?.103f:actor==1?.079f:.046f};
        auto ramp=[](float x){
            const float u=std::clamp(x,0.f,1.f);return u*u*(3.f-2.f*u);
        };
        auto open=[&](float begin,float end){
            return ramp((t-begin)*2.1f)*ramp((end-t)*1.95f);
        };
        if(actor==0){
            if(helm)g.left=g.right=.96f;
            else if(stage==5)g.left+=.14f*open(.10f,2.22f);
        }else if(actor==1){
            if(stage==1){
                g.left-=.16f*open(15.79f,19.53f);
                g.right-=.20f*open(15.41f,19.16f)+.11f*open(22.92f,26.4f);
            }else if(stage==2){
                g.right-=.18f*open(4.94f,10.1f);
            }else if(stage==3){g.right-=.19f*open(10.44f,12.79f);
            }
        }else if(stage==1)g.left-=.17f*open(14.67f,16.66f);
        else if(stage==5)g.right=.065f;
        return g;
    }
    XMVECTOR Curl(XMFLOAT3& point,float side,XMVECTOR base)const{
        const float amount=side<0?left:right;
        if(amount<=0.f)return base;
        const float x=side*point.x,y=point.y,z=point.z;
        const float outer=std::clamp((midZ-z)*9.f+.5f,0.f,1.f);
        const float thumb=std::clamp((center-.019f-x)*43.f,0.f,1.f)*
                          std::clamp((z-midZ+.009f)*45.f,0.f,1.f);
        const float flex=amount*(.89f+.22f*outer)*(1.f-thumb);
        float roll=0;
        // Fold the tip first so the next hinge transports its entire subtree.
        const auto hinge=[&](float line,float angle){
            const float pivot=line+.010f*(outer-.5f);
            const float t=std::clamp((pivot-y+.008f)/.016f,0.f,1.f);
            const float a=angle*flex*t*t*(3.f-2.f*t);
            if(a==0.f)return;
            const float dx=side*point.x-center,dy=point.y-pivot;
            const float c=std::cos(a),s=std::sin(a);
            point.x=side*(center+c*dx+s*dy);point.y=pivot+c*dy-s*dx;
            roll-=side*a;
        };
        hinge(.757f,.52f);hinge(.794f,1.03f);hinge(.836f,.83f);
        const float oppose=.46f*thumb*amount*std::clamp((.856f-y)*15.f,0.f,1.f);
        if(oppose>0.f){
            const float cy=point.y-.855f,cz=point.z-midZ-.034f;
            point.y=.855f+cy*std::cos(oppose)-cz*std::sin(oppose);
            point.z=midZ+.034f+cy*std::sin(oppose)+cz*std::cos(oppose);
        }
        return XMQuaternionMultiply(XMQuaternionRotationRollPitchYaw(oppose,0,roll),base);
    }
};
// UV seams and mirrored tangent charts share a single position constraint.
// Rebuild from the current pose every draw, including after a checkpoint jump.
struct Surface {
    struct Edge {unsigned a,b;float limit;};
    std::vector<unsigned> groups,records;
    std::vector<unsigned char> navigatorSkin;
    // The navigator's auto weights skip the clavicle and attach the high
    // collar to the neck. Keep the correction on welded positions so split
    // normal and UV charts follow a single continuous sleeve.
    struct Yoke { unsigned char mid=0,tip=0;float carry=0,flex=0; };
    std::vector<Yoke> yoke;
    struct Sleeve { unsigned a,b;float ma,mb;XMFLOAT3 rest,direction;float limit; };
    std::vector<Sleeve> sleeve;
    struct Panel { unsigned a,b,c; XMFLOAT3 normal; float area; };
    std::vector<Panel> panels;
    std::vector<Edge> edges;
    std::vector<XMFLOAT3> points;
    std::vector<XMVECTOR> rotations;
    void Init(const std::vector<Record>& bind,const std::vector<uint16_t>& indices,bool navigator=false){
        *this=Surface{};
        groups.resize(bind.size());
        std::vector<unsigned> order;
        for(unsigned i=0;i<bind.size();++i)order.push_back(i);
        auto key=[&](unsigned i){
            const auto& p=bind[i].xyz;
            return std::array<float,3>{p.x,p.y,p.z};
        };
        std::sort(order.begin(),order.end(),[&](unsigned i,unsigned j){return key(i)<key(j);});
        for(auto i:order){
            if(records.empty() || key(records.back())!=key(i))records.push_back(i);
            groups[i]=unsigned(records.size()-1);
        }
        points.resize(records.size());rotations.resize(records.size());
        // Pin a position if ANY incident chart is hair or neck. Looking up a
        // single welded representative would make this depend on sort order.
        navigatorSkin.assign(records.size(),1);
        for(size_t i=0;i<bind.size();++i)
            if(!FaceChart::NavigatorUV(bind[i].uv))navigatorSkin[groups[i]]=0;
        std::vector<std::pair<unsigned,unsigned>> links;
        for(size_t i=0;i<indices.size();i+=3)for(int j=0;j<3;j++){
            const auto a=groups[indices[i+j]],b=groups[indices[i+(j+1)%3]];
            if(a!=b)links.emplace_back(std::min(a,b),std::max(a,b));
        }
        std::sort(links.begin(),links.end());
        links.erase(std::unique(links.begin(),links.end()),links.end());
        for(auto [a,b]:links){
            const auto delta=XMLoadFloat3(&bind[records[a]].xyz)-XMLoadFloat3(&bind[records[b]].xyz);
            const float len=XMVectorGetX(XMVector3Length(delta));
            edges.push_back({a,b,len+std::min(.023f,len*.21f+.006f)});
        }
        if(!navigator)return;
        yoke.resize(records.size());
        // Blend smoothly into the pinned sternum, collar and lower sleeves.
        auto move=[](const XMFLOAT3& p){
            return FaceChart::Ramp(std::abs(p.x),.075f,.145f)*FaceChart::Ramp(p.y,1.04f,1.25f)*
                (1.f-FaceChart::Ramp(p.y,1.52f,1.578f));
        };
        for(auto& e:edges){
            const auto& a=bind[records[e.a]].xyz;const auto& b=bind[records[e.b]].xyz;
            const float ma=move(a),mb=move(b);
            if(ma+mb<=0.f)continue;
            const float len=XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-XMLoadFloat3(&b)));
            e.limit=std::min(e.limit,1.32f*len);
            const float weight=.89f*std::min(1.f,.025f/len)/(.18f+ma+mb);
            sleeve.push_back({e.a,e.b,ma*weight,mb*weight,{b.x-a.x,b.y-a.y,b.z-a.z},{},1.5f*len});
        }
        for(size_t i=0;i<indices.size();i+=3){
            const unsigned a=groups[indices[i]],b=groups[indices[i+1]],c=groups[indices[i+2]];
            const auto& av=bind[records[a]].xyz;
            if(move(av)<=0.f && move(bind[records[b]].xyz)<=0.f && move(bind[records[c]].xyz)<=0.f)continue;
            const auto ab=XMLoadFloat3(&bind[records[b]].xyz)-XMLoadFloat3(&av);
            const auto ac=XMLoadFloat3(&bind[records[c]].xyz)-XMLoadFloat3(&av);
            const auto n=XMVector3Cross(ab,ac);
            const float area=XMVectorGetX(XMVector3Length(n));
            if(area<.00001f)continue;
            XMFLOAT3 normal;
            XMStoreFloat3(&normal,n/area);
            panels.push_back({a,b,c,normal,area});
        }
        const auto ramp=FaceChart::Ramp;
        for(size_t i=0;i<records.size();++i){
            const auto& v=bind[records[i]];
            const auto& p=v.xyz;
            const float x=std::abs(p.x);
            const unsigned char clav=p.x<0.f?6:11,arm=clav+1;
            const bool seam=(v.joint==3 && v.adjacent==arm)||(v.joint==arm && v.adjacent==3);
            if(seam || (v.joint==4 && v.adjacent==3 && x>.077f)){
                const float carry=ramp(x,.071f,.195f)*ramp(p.y,1.29f,1.455f);
                const float cuff=seam?(v.joint==3?v.blend:1.f-v.blend):0.f;
                const float flex=cuff*ramp(x,.062f,.157f);
                yoke[i]={clav,arm,carry,flex};
            }else if((v.joint==3 && v.adjacent==4)||v.joint==4||(v.joint==5 && v.adjacent==4)){
                const float neck=ramp(p.y,1.505f,1.592f);
                const float skull=ramp(p.y,1.567f,1.625f)*(1.f-ramp(x,.053f,.089f));
                yoke[i]={4,5,neck,skull};
            }
        }
    }
    void Skin(const std::vector<Record>& bind,const Rigid* skin,const Grip& grip={},const FacePose& face={}){
        for(size_t i=0;i<records.size();i++){
            const auto& v=bind[records[i]];
            const auto a=(!yoke.empty() && yoke[i].mid)
                ?skin[3].Mix(skin[yoke[i].mid],yoke[i].carry).Mix(skin[yoke[i].tip],yoke[i].flex)
                :skin[int(v.joint)].Mix(skin[int(v.adjacent)],v.blend);
            rotations[i]=a.real;
            XMFLOAT3 point=v.xyz;
            if(!face.chart.navigator || navigatorSkin[i])face.Apply(point);
            if(point.y<.856f && (v.joint==9 || v.joint==14 ||
               (v.adjacent==9 && v.blend>.99f && grip.left>0.f) ||
               (v.adjacent==14 && v.blend>.99f && grip.right>0.f)))
                rotations[i]=grip.Curl(point,(v.joint==9 || v.adjacent==9)?-1.f:1.f,a.real);
            XMStoreFloat3(&points[i],a.Point(XMLoadFloat3(&point)));
        }
        // Relax the sleeve towards the local rotated bind edges. Matching
        // edge direction as well as length resists folds on the raised arm.
        if(!sleeve.empty()){
            for(auto& e:sleeve){
                auto v=XMLoadFloat3(&e.rest);
                auto world=.5f*(XMVector3Rotate(v,rotations[e.a])+XMVector3Rotate(v,rotations[e.b]));
                XMStoreFloat3(&e.direction,world);
            }
            for(int pass=0;pass<12;++pass)for(size_t i=0;i<sleeve.size();++i){
                const auto& e=sleeve[pass&1?sleeve.size()-1-i:i];
                auto& a=points[e.a];auto& b=points[e.b];
                const auto d=XMLoadFloat3(&b)-XMLoadFloat3(&a)-XMLoadFloat3(&e.direction);
                XMStoreFloat3(&a,XMLoadFloat3(&a)+d*e.ma);
                XMStoreFloat3(&b,XMLoadFloat3(&b)-d*e.mb);
            }
        }
        // Project overstretched edges, not whole garments. Early exit on
        // relaxed poses. Reverse order on alternate passes to avoid drift.
        auto constrain=[&](const auto& e){
            auto& a=points[e.a];auto& b=points[e.b];
            const float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
            const float lengthSq=x*x+y*y+z*z;
            if(lengthSq<=e.limit*e.limit)return false;
            const float t=.49f*(1.f-e.limit/std::sqrt(lengthSq));
            a.x+=x*t;a.y+=y*t;a.z+=z*t;
            b.x-=x*t;b.y-=y*t;b.z-=z*t;
            return t>.003f;
        };
        for(int pass=0;pass<5;pass++){
            bool changed=false;
            for(size_t i=0;i<edges.size();i++){
                const auto& e=edges[(pass&1)?edges.size()-1-i:i];
                changed|=constrain(e);
            }
            if(!changed)break;
        }
        // Finish on local edges so longer torso links cannot pull the
        // underarm open again at the end of the last whole-body pass.
        for(const auto& e:sleeve)constrain(e);
        // The inner elbow compresses over a few narrow triangles when the
        // arm folds up. Preserve their winding in the local sleeve frame.
        for(const auto& f:panels){
            auto& a=points[f.a];auto& b=points[f.b];auto& c=points[f.c];
            const auto n=XMVector3Rotate(XMLoadFloat3(&f.normal),rotations[f.a]);
            const auto ab=XMLoadFloat3(&b)-XMLoadFloat3(&a);
            const auto ac=XMLoadFloat3(&c)-XMLoadFloat3(&a);
            const auto cross=XMVector3Cross(ab,ac);
            const float area=XMVectorGetX(XMVector3Dot(cross,n));
            const float target=.4f*std::max(f.area,XMVectorGetX(XMVector3Length(cross)));
            if(area>=target)continue;
            const auto db=XMVector3Cross(ac,n),dc=XMVector3Cross(n,ab),da=-db-dc;
            const float s=(target-area)/std::max(f.area*.1f,
                XMVectorGetX(XMVector3LengthSq(da)+XMVector3LengthSq(db)+XMVector3LengthSq(dc)));
            XMStoreFloat3(&a,XMLoadFloat3(&a)+s*da);
            XMStoreFloat3(&b,XMLoadFloat3(&b)+s*db);
            XMStoreFloat3(&c,XMLoadFloat3(&c)+s*dc);
        }
    }
};
