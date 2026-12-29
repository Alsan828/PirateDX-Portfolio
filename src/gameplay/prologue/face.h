#pragma once
// Metres in the same bind space as Record::xyz. Deliberately independent of
// the simulation and of UV seams. The two eyes need not straddle local X=0.
struct FaceChart {
    float left,right,eyes,eyeZ,lipX,lipY,lipZ,chin,corner,browY;
    bool navigator=false;
    // Lola A's original facial UV island. The brow shares positions, but
    // not UVs, with a lock of hair. Restrict this gate to this actor.
    static bool NavigatorUV(const XMFLOAT2& uv){
        return uv.x>=.403f && uv.x<=.544f && uv.y>=.819f && uv.y<=.919f;
    }
    bool IsSkin(const XMFLOAT2& uv)const{
        return !navigator || NavigatorUV(uv);
    }
    static FaceChart For(unsigned id){
        static constexpr FaceChart charts[]={
            {-.020f,.049f,1.750f,.152f,.012f,1.682f,.182f,1.619f,.029f,1.768f},
            {-.041f,.041f,1.745f,.099f,0,1.6665f,.109f,1.624f,.033f,1.756f},
            // Reprojected from the painted iris centres (415,415), (545,415)
            // and central lip seam (480,534) in the 960-pixel bind view.
            {-.03909f,.03909f,1.73961f,.110f,0,1.668045f,.131f,1.624f,.032f,1.766f,true},
            {-.035f,.035f,1.742f,.086f,0,1.6765f,.096f,1.6365f,.026f,1.752f},
            {-.036f,.041f,1.777f,.105f,0,1.701f,.120f,1.635f,.034f,1.792f}
        };
        return charts[id<5?id:0];
    }
    static float Ramp(float v,float a,float b){
        const float u=std::clamp((v-a)/(b-a),0.f,1.f);
        return u*u*(3.f-2.f*u);
    }
    float Mask(const XMFLOAT3& p)const{
        if(p.y<chin-.019f||p.y>browY+.038f||p.z<eyeZ-.060f)return 0.f;
        const float x=std::abs(p.x-(left+right)*.5f);
        if(navigator){
            // Exclude the underside of the chin, neck, ears and hairline.
            return Ramp(p.z,.061f,.103f)*Ramp(p.y,chin-.012f,chin)*
                (1.f-Ramp(p.y,browY+.005f,browY+.031f))*(1.f-Ramp(x,.048f,.075f));
        }
        const float fringe=Ramp(p.y,eyes-.003f,browY)*Ramp(p.z,eyeZ+.021f,eyeZ+.041f);
        return Ramp(p.z,eyeZ-.060f,eyeZ-.019f)*Ramp(p.y,chin-.019f,chin+.007f)*
            (1.f-Ramp(p.y,browY+.008f,browY+.038f))*(1.f-Ramp(x,.065f,.096f))*(1.f-fringe);
    }
    float Portrait(const XMFLOAT3& p,const XMFLOAT2& uv)const{
        if(!navigator)return Mask(p);
        // Keep broad illumination across the chin, even where the motion
        // fades out. Reject unrelated UV charts above the forehead.
        if(!IsSkin(uv)||p.y<chin-.025f || p.y>browY+.085f)return 0.f;
        return Ramp(p.z,.018f,.076f)*Ramp(p.y,chin-.018f,chin+.001f)*
               (1.f-Ramp(p.y,browY+.041f,browY+.076f));
    }
    XMFLOAT4 Encode(const XMFLOAT3& p,float code)const{
        // White tint after the material's saturate(). Never let interpolation
        // at the edge of the face mix charts belonging to separate UV islands.
        const float h=(p.y-lipY)/(eyes-lipY);
        const float origin=lipX+(.5f*(left+right)-lipX)*std::clamp(h,0.f,1.f);
        return {16.f+std::clamp((p.x-origin)*2.f/(right-left),-8.f,8.f),
                16.f+std::clamp(h,-8.f,8.f),code,1.f};
    }
};
struct FacePose {
    FaceChart chart{};
    float speech=0,smile=0,brow=0,blink=0;
    float Code(unsigned id)const {
        auto quant=[](float x){return unsigned(63.f*std::clamp(x,0.f,1.f)+.5f);};
        return float(2u+id*4096u+quant(speech)*64u+quant(blink));
    }
    void Apply(XMFLOAT3& p)const {
        const auto& c=chart;
        if(p.y<1.55f || (speech==0 && smile==0 && brow==0 && blink==0))return;
        const float mask=c.Mask(p);
        if(mask<=0.f)return;
        const float x=p.x-c.lipX, y=p.y-c.lipY;
        const float off=std::abs(x);
        const auto ramp=FaceChart::Ramp;
        if(c.navigator){
            // Work around the painted lip arc. The lower cheek follows the
            // hinge, the corners spread and lift, and the upper lip stays put.
            const float lateral=std::min(off/c.corner,1.f);
            const float seam=y-.0065f*lateral*lateral+.025f*x;
            const float jaw=mask*(1.f-ramp(seam,-.018f,.008f))*
                (1.f-ramp(off,.021f,.059f));
            const float a=jaw*.112f*speech;
            const float dy=y-.034f,dz=p.z-c.lipZ+.096f;
            const float cs=std::cos(a)-1.f,sn=std::sin(a);
            p.y+=dy*cs-dz*sn;
            p.z+=dy*sn+dz*cs;
            const float lip=mask*(1.f-ramp(std::abs(seam),.005f,.023f));
            const float corner=lip*(1.f-ramp(std::abs(off-c.corner),.005f,.024f));
            p.y+=.005f*corner*smile;
            p.x+=x*(.060f*corner*smile-.025f*lip*speech);
            // The shader covers the iris. Only the upper lid and brow pull
            // on the mesh. Their sloping tangent follows the outer lash.
            const float outer=off-.5f*(c.right-c.left);
            const float orbit=mask*(1.f-ramp(std::abs(outer),.010f,.027f));
            const float lid=p.y-c.eyes-.22f*outer-.006f;
            const float upper=1.f-ramp(std::abs(p.y-c.browY-.19f*outer),.003f,.019f);
            p.y+=orbit*(.0045f*upper*brow-.00145f*blink*(1.f-ramp(std::abs(lid),.002f,.013f)));
            return;
        }
        // Rotate the lower jaw about a hinge behind the lips. Fade into the
        // cheeks, without sliding the UVs or turning the whole head.
        const float chin=mask*(1.f-ramp(y,-.018f,.010f))*(1.f-ramp(off,.026f,.064f));
        const float turn=chin*.109f*speech;
        const float dy=y-.032f,dz=p.z-c.lipZ+.091f;
        const float cs=std::cos(turn)-1.f,sn=std::sin(turn);
        p.y+=dy*cs-dz*sn;
        p.z+=dy*sn+dz*cs;
        const float lip=mask*(1.f-ramp(std::abs(y),.006f,.031f));
        const float corner=lip*(1.f-ramp(std::abs(off-c.corner),.003f,.029f));
        p.y+=.006f*corner*smile;
        p.x+=x*(.076f*corner*smile-.035f*lip*speech);
        const float eye=std::min(std::abs(p.x-c.left),std::abs(p.x-c.right));
        const float orbit=mask*(1.f-ramp(eye,.012f,.034f));
        const float upper=1.f-ramp(std::abs(p.y-c.browY),.003f,.021f);
        p.y+=orbit*(.0050f*upper*brow-.0016f*blink*(1.f-ramp(std::abs(p.y-c.eyes-.004f),.002f,.012f)));
    }
};
