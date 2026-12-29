#pragma once
// Pose inspection for the isolated DX11 review profile. The recorder is
// disabled for normal play. Only final skeletal poses and scene clocks.
inline void ReviewPose(const Library& m,const Pose& p,Id id,const XMMATRIX& actor,const char* take,int prop,const XMMATRIX* platform=nullptr,float rideAge=-1.f){
    static const bool requested=PiratePrologue::Review() && TownEnvironmentFlag(L"PIRATEDX_STUDIO_KINESIS",false);
    if(!requested)return;
    static std::ofstream stream=[]{
        wchar_t path[2048]{},saved[2048]{};
        const auto a=GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",path,2048);
        const auto b=GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",saved,2048);
        if(a && a<2048 && a==b && std::wstring(path)==saved && std::wstring(path).find(L"ui_validation")!=std::wstring::npos)
            return std::ofstream(std::filesystem::path(path)/L"brio.poses",std::ios::binary);
        return std::ofstream();
    }();
    if(!stream.is_open() || !stream)return;
    const int idx[]={0x4F495242,1,Stage(),int(id),int(m.joints.size()),int(m.keys.size()),prop,int(m.cursor)};
    const float seconds[]={Elapsed(),Total(),platform?rideAge:PiratePrologue::InvestigationAge(),PiratePrologue::Crest(),
        g_game.shipRudder,DeckClock().seconds,ScaleOf(actor),float(DeckClock().chapter)};
    char label[24]{};
    std::snprintf(label,sizeof label,"%s",take);
    XMFLOAT4X4 world,frame;
    XMStoreFloat4x4(&world,actor);
    if(platform)XMStoreFloat4x4(&frame,*platform);
    else XMStoreFloat4x4(&frame,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw));
    auto put=[](const void* data,size_t n){stream.write(static_cast<const char*>(data),std::streamsize(n));};
    static_assert(sizeof(JointPose)==32);
    put(idx,sizeof idx);put(seconds,sizeof seconds);put(label,sizeof label);
    put(&world,sizeof world);put(&frame,sizeof frame);
    put(p.bone,m.joints.size()*sizeof(JointPose));put(p.value,m.keys.size()*sizeof(float));
}

