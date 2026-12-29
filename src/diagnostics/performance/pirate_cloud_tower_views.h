// Included inside PiratePerformanceSuite. All camera and mode changes are
// confined to an explicit visual audit in its own process and empty profile.
namespace TowerViews
{
using namespace Detail;
using namespace DirectX;
inline constexpr char Variant[] = "cloud_tower_views_v1";
inline constexpr char OrbitVariant[] = "cloud_tower_orbit_v1";
inline constexpr int OrbitFrames=48; // Four seconds at 12 samples per second per material.
inline constexpr char SeaVariant[]="cloud_tower_seascape_v1";
inline constexpr char AerialWaveVariant[] = "aerial_wave_stations_v1";
inline bool AerialWaveStations(){return request.variant==AerialWaveVariant;}
inline bool IsVariant(const std::string& id){return id==AerialWaveVariant || id==Variant || id==OrbitVariant || id==SeaVariant || id=="cloud_tower_front_v1" || id=="cloud_tower_ocean_probe_v1" || id=="cloud_tower_surface_v1" || id=="cloud_tower_coast_v1" || id=="cloud_tower_player_v1" || id=="cirrocumulus_views_v1" || id=="cirrocumulus_survey_v1" || id=="cirrocumulus_parallax_v1" || id=="cloud_height_views_v1" || id=="cloud_height_survey_v1" || id=="cloud_height_flight_v1" || id=="cloud_height_parallax_v1";}
struct Shot { const char* name; int view; bool candidate; bool silhouette; };
inline constexpr Shot shots[]{
    {"deck_original",0,false,false},{"deck_original_repeat",0,false,false},{"deck_candidate",0,true,false},
    {"side_original",1,false,false},{"side_candidate",1,true,false},
    {"top_original",2,false,false},{"top_candidate",2,true,false},
    {"side_transmittance_original",1,false,true},{"side_transmittance_candidate",1,true,true}
};
inline int index=-1;
inline unsigned settled=0;
inline std::uint64_t settledGrid=0;
inline bool anchored=false,uploaded=false,copied=false,enabled=false;
inline XMFLOAT3 deck{},target{},eye{},lookAt{};
inline float fieldCoverage=0,base=0,height=0,distance=0,axisX=0,axisZ=1,fov=0;
inline float originalVariant=0;
inline int originalView=0;
inline bool Orbit(){return request.variant==OrbitVariant;}
inline bool Front(){return request.variant=="cloud_tower_front_v1";}
inline bool Surface(){return request.variant=="cloud_tower_surface_v1";}
inline bool Probe(){return request.variant=="cloud_tower_ocean_probe_v1";}
inline bool Coast(){return request.variant=="cloud_tower_coast_v1";}
inline bool Player(){return request.variant=="cloud_tower_player_v1";}
inline constexpr char CirroVariant[]="cirrocumulus_views_v1";
inline constexpr char CirroSurveyVariant[]="cirrocumulus_survey_v1";
inline bool HeightReview(){return request.variant.rfind("cloud_height_",0)==0;}
inline bool HeightFlight(){return request.variant=="cloud_height_flight_v1";}
inline bool HeightSurvey(){return request.variant=="cloud_height_survey_v1";}
inline bool OriginalHeightFlag=false;
inline bool CirroShift(){return request.variant=="cirrocumulus_parallax_v1" || request.variant=="cloud_height_parallax_v1";}
inline bool Cirro(){return HeightReview() || request.variant==CirroVariant || request.variant==CirroSurveyVariant || CirroShift();}
inline bool CirroSurvey(){return HeightSurvey() || request.variant==CirroSurveyVariant;}
inline bool OriginalCirroFlag=false;
inline int CirroPose(){return CirroShift()?2:index/3;}
inline bool CirroOn(){return CirroShift() || index%3==2;}
inline std::string CirroName()
{
    if(CirroShift()){
        const char* shift[]{"cirro_shift_base.bmp","cirro_shift_offset.bmp","cirro_shift_return.bmp"};
        return shift[index];
    }
    char name[80]{};
    std::snprintf(name,sizeof(name),"cirro_%02d_%s.bmp",CirroPose(),CirroOn()?"on":index%3==1?"off_repeat":"off");
    return name;
}

inline int Count(){if(AerialWaveStations())return 8;if(Cirro())return CirroShift()?3:CirroSurvey()?24:15;if(Coast()||Player())return 2;if(Front())return 8;if(Surface())return 3;return Orbit()?2*OrbitFrames:int(std::size(shots));}
inline bool Showing(){return enabled && index>=0 && index<Count();}
inline bool Candidate(){if(AerialWaveStations())return true;if(Cirro())return true;if(Front())return index>=4;if(Coast()||Player())return index==1;if(Surface()||Probe())return true;return Orbit()?index>=OrbitFrames:shots[index].candidate;}
inline int Diagnostic(){if(AerialWaveStations())return 0;if(Cirro())return 0;if(Front()||Surface()||Probe()||Coast()||Player())return 0;return !Orbit() && shots[index].silhouette?3:0;}
inline bool MeasureReviewFrames()
{
    static const bool requested=[] {
        wchar_t value[2]{};
        return GetEnvironmentVariableW(L"PIRATEDX_TOWER_FRAME_TIMING",value,2)==1 && value[0]==L'1';
    }();
    return requested && ((request.variant==Variant && index>=0 && index<5) || ((request.variant==CirroVariant || request.variant=="cloud_height_views_v1") && index>=6 && index<9));
}
inline unsigned SettleFrames()
{
    if(MeasureReviewFrames())return 144;
    return !Orbit() || index%OrbitFrames==0?16:1;
}
inline void TimeSettledFrame()
{
    if(!MeasureReviewFrames())return;
    using Clock=std::chrono::steady_clock;
    static Clock::time_point previous;
    static std::vector<double> intervals;
    const auto now=Clock::now();
    if(HeightReview() && settled>=32){
        const auto& all=g_game.debugOceanGpuPassTimings;
        const auto& span=all[static_cast<size_t>(OceanGpuPass::CloudPipeline)];
        const auto& trace=all[static_cast<size_t>(OceanGpuPass::CloudVolumeDensitySun)];
        const auto& composition=all[static_cast<size_t>(OceanGpuPass::AtmosphereRaymarch)];
        static uint64_t lastRecorded=0;
        if(span.sourceFrame!=lastRecorded && span.hasTiming && trace.hasTiming && composition.hasTiming &&
           span.executed && trace.executed && composition.executed && span.sourceFrame==trace.sourceFrame && trace.sourceFrame==composition.sourceFrame){
            lastRecorded=span.sourceFrame;
            std::ofstream log(request.output/"height_gpu_timing.jsonl",std::ios::app);
            log<<std::setprecision(9)<<"{\"file\":"<<Quote(CirroName())<<",\"frame\":"<<span.sourceFrame<<",\"cloud_pipeline_ms\":"<<span.ms<<",\"cloud_trace_ms\":"<<trace.ms<<",\"atmosphere_ms\":"<<composition.ms<<"}\n";
        }
    }
    if(settled==0)intervals.clear();
    if(settled>=32)intervals.push_back(std::chrono::duration<double,std::milli>(now-previous).count());
    previous=now;
    if(settled+1!=SettleFrames())return;
    std::ofstream log(request.output/"tower_frame_intervals.jsonl",std::ios::app);
    log.imbue(std::locale::classic());
    log<<"{\"file\":"<<Quote(Cirro()?CirroName():std::string(shots[index].name))<<",\"mode\":"<<CloudMaterial::settings.variant.x
       <<",\"foreground\":"<<(GetForegroundWindow()==g_renderer.hwnd?"true":"false")
       <<",\"ms\":[";
    for(size_t i=0;i<intervals.size();++i){if(i)log<<',';log<<intervals[i];}
    log<<"]}\n";
    if(!log)throw std::runtime_error("Cannot write atmospheric preview frame timings");
}

// Recorded world cameras from the completed R4 ship-rail capture. The static
// layout comparison reuses these transforms; the orbit selects the new towers.
inline bool UseR4Reference(){return request.variant==Variant && request.seed==2109 && (request.condition=="cloudy" || request.condition=="sunset");}
inline const XMFLOAT3 referenceEyes[]{{29.4182453f,6.0f,-593.093262f},{-845.099426f,189.374695f,-1613.92712f},{24.3308487f,779.97467f,-1300.17432f}};
inline const XMFLOAT3 sunsetEyes[]{{29.3717346f,6.f,-593.105896f},{-1028.33765f,186.45694f,-1833.57642f},{24.4442673f,777.056946f,-1519.17358f}};
inline const XMFLOAT3 sunsetTarget={22.7416191f,210.456955f,-1839.16907f};
inline const XMFLOAT3 referenceTarget={22.028532f,213.374695f,-1620.16602f};

inline XMFLOAT2 dryPort{},wetPort{};
inline float dryRain=0,wetRain=0;
inline float RainAt(const XMFLOAT2& position)
{
    const auto field=SampleWeatherFieldCpu(position);
    return ResolveRainState(field,ResolveCloudState(field)).precipitation;
}
inline bool AtSea(const XMFLOAT2& position)
{
    for(const auto& island:g_game.islands){
        if(std::hypot(position.x-island.position.x,position.y-island.position.z)<island.radius*1.45f+18.f)return false;
    }
    return true;
}
inline void ChooseRainFront()
{
    struct Site {XMFLOAT2 position;float rain;};
    std::vector<Site> sites;
    for(int z=-2240;z<=2240;z+=112){
        for(int x=-2240;x<=2240;x+=112){
            XMFLOAT2 p{float(x),float(z)};
            if(AtSea(p))sites.push_back({p,RainAt(p)});
        }
    }
    float best=-1.f;
    for(const auto& a:sites){
        for(const auto& b:sites){
            const float dx=b.position.x-a.position.x,dz=b.position.y-a.position.y;
            const float span=std::hypot(dx,dz);
            if(span<480.f || span>1760.f || b.rain<=a.rain)continue;
            const float score=b.rain-a.rain-.000045f*std::abs(span-850.f);
            if(score<=best)continue;
            if(!AtSea({a.position.x+dx*.5f,a.position.y+dz*.5f}))continue;
            best=score;dryPort=a.position;wetPort=b.position;dryRain=a.rain;wetRain=b.rain;
        }
    }
    if(best<0.f)throw std::runtime_error("No natural offshore rain contrast in this world");
}
inline void PlaceFrontStation()
{
    if(index==0)ChooseRainFront();
    const int station=index%4;
    const XMFLOAT2 p=(station==0||station==3)?dryPort:wetPort;
    g_game.shipPosition.x=p.x;g_game.shipPosition.z=p.y;
    UpdateLocalEnvironmentState(0.f);
    const float horizontal=std::hypot(wetPort.x-dryPort.x,wetPort.y-dryPort.y);
    const float dx=(wetPort.x-dryPort.x)/horizontal,dz=(wetPort.y-dryPort.y)/horizontal;
    const float direction=station==2?-1.f:1.f;
    eye={p.x+6.f*dz,15.f,p.y-6.f*dx};
    lookAt={eye.x+direction*dx*840.f,eye.y+24.f,eye.z+direction*dz*840.f};
    target=station==2?XMFLOAT3{dryPort.x,eye.y,dryPort.y}:XMFLOAT3{wetPort.x,eye.y,wetPort.y};
    fieldCoverage=SampleWeatherFieldCpu(p).coverage;
}

inline XMFLOAT3 coastIsland{};
inline void PlaceCoastStation()
{
    if(index==0){
        float best=std::numeric_limits<float>::max();
        for(const auto& island:g_game.islands){
            const float span=std::hypot(island.position.x-g_game.shipPosition.x,island.position.z-g_game.shipPosition.z);
            if(span<=island.radius+160.f || span>=best)continue;
            best=span;
            coastIsland=island.position;
        }
        if(best==std::numeric_limits<float>::max())throw std::runtime_error("No offshore island for coast camera");
        float dx=(coastIsland.x-g_game.shipPosition.x)/best,dz=(coastIsland.z-g_game.shipPosition.z)/best;
        axisX=dx;axisZ=dz;
        // Keep the real ship between the camera and an existing low island.
        float span=245.f;
        for(const auto& island:g_game.islands){
            if(island.position.x==coastIsland.x && island.position.z==coastIsland.z)
                span=std::max(span,island.radius*1.8f+115.f);
        }
        g_game.shipPosition.x=coastIsland.x-dx*span+dz*20.f;
        g_game.shipPosition.z=coastIsland.z-dz*span-dx*20.f;
        UpdateLocalEnvironmentState(0.f);
    }
    eye={g_game.shipPosition.x-axisX*155.f-axisZ*12.f,65.f,g_game.shipPosition.z-axisZ*155.f+axisX*12.f};
    lookAt={eye.x+axisX*420.f,eye.y-71.f,eye.z+axisZ*420.f};
    target=coastIsland;
    fieldCoverage=SampleWeatherFieldCpu({g_game.shipPosition.x,g_game.shipPosition.z}).coverage;
}
inline void ChooseTower()
{
    const auto material=CloudMaterial::Effective(CloudMaterial::Resolve());
    if(UseR4Reference()){
        const bool sunset=request.condition=="sunset";
        target=sunset?sunsetTarget:referenceTarget;
        deck=sunset?sunsetEyes[0]:referenceEyes[0];
        base=g_renderVolumetricCloudParams1.x;
        height=material.unifiedGeometry.x;
        fieldCoverage=SampleWeatherFieldCpu({target.x,target.z}).coverage;
        anchored=true;
        return;
    }
    const float pitch=.68f*material.unifiedGeometry.y;
    const auto wind=g_game.atmosphericWind.lowCloud.advection;
    const auto direction=g_game.atmosphericWind.lowCloud.direction;
    const float wx=direction.x+.0001f,wz=direction.y+.0001f;
    const float windLength=std::max(std::hypot(wx,wz),.00001f);
    deck=g_game.shipPosition;
    deck.y+=6.0f;
    const float ux=(deck.x-56*wind.x)/pitch, uz=(deck.z-56*wind.y)/pitch;
    const float latticeX=ux+PirateCloudField::TowerLayoutXOffset(uz);
    const float latticeZ=uz+PirateCloudField::TowerLayoutZOffset(latticeX);
    const int firstRow=int(std::floor(latticeZ+.5f));
    float best=1e30f;
    for(int row=firstRow-3;row<=firstRow+3;++row){
        const float stagger=.5f*(row-2*std::floor(row*.5f));
        const int firstCol=int(std::floor(latticeX+stagger+.5f));
        for(int col=firstCol-3;col<=firstCol+3;++col){
            const float v=float(row)-PirateCloudField::TowerLayoutZOffset(col-stagger);
            const float u=col-stagger-PirateCloudField::TowerLayoutXOffset(v);
            const float x=u*pitch+56*wind.x,z=v*pitch+56*wind.y;
            const float r=std::hypot(x-deck.x,z-deck.z);
            if(r<.85f*pitch||r>1.95f*pitch)continue;
            const auto field=SampleWeatherFieldCpu({x,z});
            const auto domain=PirateCloudField::TowerCumulusDomain(u,v,field.coverage,wx/windLength,wz/windLength);
            // Favour the resolved tall family when selecting a new hero-cloud
            // camera. Layout comparison A/B must instead keep world eyes fixed.
            const unsigned family=static_cast<unsigned>(domain.z*255.f+.5f)&7u;
            const float score=(1.f-domain.w)*2000.f + (family<6u?400.f:0.f) + std::abs(r-1.3f*pitch);
            if(score>=best)continue;
            best=score;target={x,0,z};fieldCoverage=field.coverage;
        }
    }
    if(best==1e30f)throw std::runtime_error("Tower audit has no framing anchor");
    base=g_renderVolumetricCloudParams1.x;
    height=material.unifiedGeometry.x;
    target.y=base+.33f*height;
    distance=std::hypot(target.x-deck.x,target.z-deck.z);
    axisX=(target.x-deck.x)/distance;axisZ=(target.z-deck.z)/distance;

    // Keep the same cloud and orbit reference. Place the deck-level eye just
    // outside the actual hull in the viewing direction. For the sunset pan,
    // use its angular midpoint so both ends still look away from the ship.
    float heading=std::atan2(axisX,axisZ);
    if(Orbit() && request.condition=="sunset"){
        const auto sun=WeatherSunWorldDirection(GameClockSeconds());
        heading=std::atan2(sun.x,sun.z)+XMConvertToRadians(48.f);
    }
    const float dx=std::sin(heading),dz=std::cos(heading);
    const auto right=ShipRight(g_game.shipYaw),forward=ShipForward(g_game.shipYaw);
    const float localX=dx*right.x+dz*right.z,localZ=dx*forward.x+dz*forward.z;
    float extent=0;
    for(const auto& section:ShipHullSections(g_ownShipHullKind))
        extent=std::max(extent,std::abs(localX)*section.halfWidth+localZ*section.forward);
    const float offset=extent*kFixedShipAssetScale+1.25f;
    deck.x+=dx*offset;deck.z+=dz*offset;
    anchored=true;
}

inline bool WeatherReady()
{
    if(g_game.debugWeatherPresetTransitionAlpha!=1.f || g_game.debugWeatherPresetWeights[request.weatherPreset]!=1.f){
        settledGrid=0;
        return false;
    }
    // RebuildWeatherField runs at 4 Hz of simulation time. Wait for two
    // subsequent evaluations and the final interpolated texture upload.
    if(!settledGrid)settledGrid=WeatherFieldUniformReuse::grids;
    return WeatherFieldUniformReuse::grids>=settledGrid+2 && (Front() || (Cirro() && request.condition=="natural") || !g_game.weatherFieldTransitionActive) &&
        !g_game.weatherFieldGpuDirty && g_renderer.uploadedWeatherFieldRevision==g_game.weatherFieldRevision;
}

inline std::string Filename();
inline void Record(const std::string& filename,HRESULT deviceResult);
inline void Step()
{
    if(index<0){
        originalView=g_game.debugCloudDiagnosticView;
        if(Cirro())OriginalCirroFlag=g_game.debugCloudCirrocumulus;
        if(HeightReview())OriginalHeightFlag=g_game.debugCloudMetricAltitude;
        originalVariant=CloudMaterial::settings.variant.x;
        if(AerialWaveStations()){
            // Both builds enter from a real 20-second warmup. Pick one common
            // forward sample for ocean displacement and daylight on all shots.
            g_game.timeSeconds=24.f;
            g_game.gameTimeSeconds=44640.f;
        }
        NearWaterOpt::visualFreeze=true;
        routeStarted=true;
        index=0;
    }else{
        if(!Showing() || !copied)return;
        const auto& present=PerformanceLog::readbackPresentation;
        const HRESULT device=g_renderer.device->GetDeviceRemovedReason();
        if(present.pending || present.minimized || present.result!=S_OK || device!=S_OK)
            throw std::runtime_error("Tower frame lacks a successful non-minimized Present or healthy device");
        Record(Filename(),device);
        ++index;
    }
    settled=0;copied=false;
    // Each moving camera takes the previous frame's temporal history. The
    // beginning of each independent A/B take gets the same cold start.
    const bool resetHistory=!Orbit()||!Showing()||index%OrbitFrames==0;
    if(Showing()){
        if(Cirro()){
            if(index==0 && request.condition=="natural"){
                ChooseRainFront();g_game.shipPosition.x=wetPort.x;g_game.shipPosition.z=wetPort.y;
                UpdateLocalEnvironmentState(0.f);
            }
            if(HeightReview())g_game.debugCloudMetricAltitude=CirroOn();
            else g_game.debugCloudCirrocumulus=CirroOn();
        }
        if(Front())PlaceFrontStation();
        if(Coast())PlaceCoastStation();
        if(Probe()){
            g_game.debugWaterPatchCullingEnabled=index!=3;
            WaterOccludedPixel::mainSeaRequested=index!=4;
            PirateGraphics::showcase.cullBackFaces=index!=5;
            PirateGraphics::showcase.tessellation=index==6?1:index==7?2:0;
        }
        CloudMaterial::SelectTowerCumulus(Candidate());
        g_game.debugCloudDiagnosticView=Diagnostic();
    }else{
        CloudMaterial::settings.variant.x=originalVariant;
        g_game.debugCloudDiagnosticView=originalView;
        if(Cirro())g_game.debugCloudCirrocumulus=OriginalCirroFlag;
        if(HeightReview())g_game.debugCloudMetricAltitude=OriginalHeightFlag;
        NearWaterOpt::visualFreeze=false;
    }
    if(resetHistory){g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;}
}

inline void MovingCamera()
{
    const float u=float(index%OrbitFrames)/float(OrbitFrames-1);
    const float t=u*u*(3.f-2.f*u);
    if(request.condition=="sunset"){
        const auto sun=WeatherSunWorldDirection(GameClockSeconds());
        const float yaw=std::atan2(sun.x,sun.z)+XMConvertToRadians(96.f)*t;
        eye=deck;
        // Initially keep horizon, light source and water in one frame, then
        // turn to the side sky with the same vertical framing and fixed EV path.
        const float aimHeight=std::clamp(sun.y*.45f,.02f,.20f);
        lookAt={eye.x+std::sin(yaw)*1000.f,eye.y+aimHeight*1000.f,eye.z+std::cos(yaw)*1000.f};
    }else if(request.condition=="storm" || request.condition=="rainstorm"){
        // A uniform storm preset demonstrates precipitation at multiple view
        // distances, rather than claiming a spatial weather front exists.
        const float yaw=std::atan2(axisX,axisZ)+XMConvertToRadians(55.f)*t;
        eye={deck.x+std::sin(yaw)*240.f*t,deck.y+32.f*t,deck.z+std::cos(yaw)*240.f*t};
        lookAt={eye.x+std::sin(yaw)*1000.f,eye.y+48.f*(1.f-t),eye.z+std::cos(yaw)*1000.f};
    }else{
        const float angle=XMConvertToRadians(108.f)*t;
        const float dx=-axisX*std::cos(angle)+axisZ*std::sin(angle);
        const float dz=-axisZ*std::cos(angle)-axisX*std::sin(angle);
        const float radius=distance*(.96f-.91f*t);
        // End at cloud-top height, looking back toward the same cloud. Actual
        // immersion depends on cloud density along the route.
        eye={target.x+dx*radius,base+height*(.20f+.94f*t*t),target.z+dz*radius};
        lookAt=target;
    }
}

inline bool CirroCamera(XMMATRIX& view,XMMATRIX& projection,XMFLOAT3& position)
{
    const auto sun=WeatherSunWorldDirection(GameClockSeconds());
    const int pose=CirroPose();
    if(!CirroSurvey() && !HeightFlight() && pose==0){
        eye=position;
        XMFLOAT3 forward{};
        XMStoreFloat3(&forward,XMMatrixInverse(nullptr,view).r[2]);
        lookAt={eye.x+forward.x*1000.f,eye.y+forward.y*1000.f,eye.z+forward.z*1000.f};
        target=lookAt;
        fov=XMConvertToDegrees(2.f*std::atan(1.f/XMVectorGetY(projection.r[1])));
        return true;
    }
    const auto ship=g_game.shipPosition;
    float yaw=std::atan2(sun.x,sun.z),pitch=0.f;
    if(HeightFlight()){
        constexpr float pitchDegrees[]{12.f,8.f,0.f,-8.f,-14.f};
        yaw=XMConvertToRadians(197.f);pitch=pitchDegrees[pose];
    }else if(CirroSurvey()){
        yaw=XMConvertToRadians(float(pose%4)*90.f+17.f);
        pitch=pose<4?34.f:58.f;
    }else if(pose==1){
        yaw=std::atan2(referenceTarget.x-ship.x,referenceTarget.z-ship.z);
        pitch=12.f;
    }else{
        constexpr float bearing[]{0,0,32.f,94.f,-128.f};
        constexpr float elevation[]{0,0,33.f,47.f,62.f};
        yaw+=XMConvertToRadians(bearing[pose]);pitch=elevation[pose];
    }
    eye={ship.x-std::sin(yaw)*14.f+std::cos(yaw)*5.f,8.5f,ship.z-std::cos(yaw)*14.f-std::sin(yaw)*5.f};
    if(HeightFlight()){constexpr float cameraHeight[]{8.5f,130.f,360.f,1300.f,4100.f};eye.y=cameraHeight[pose];}
    if(CirroShift() && index==1){eye.x+=std::cos(yaw)*140.f;eye.z-=std::sin(yaw)*140.f;}
    const float a=XMConvertToRadians(pitch),horizontal=std::cos(a)*1000.f;
    lookAt={eye.x+std::sin(yaw)*horizontal,eye.y+std::sin(a)*1000.f,eye.z+std::cos(yaw)*horizontal};
    target=lookAt;position=eye;fov=62.f;
    view=XMMatrixLookAtLH(XMLoadFloat3(&eye),XMLoadFloat3(&lookAt),XMVectorSet(0,1,0,0));
    projection=XMMatrixPerspectiveFovLH(XMConvertToRadians(fov),float(SceneRenderWidth())/float(SceneRenderHeight()),.15f,4600.f);
    return true;
}

inline bool Camera(XMMATRIX& view,XMMATRIX& projection,XMFLOAT3& position)
{
    uploaded=false;
    if(!Showing())return false;
    if(AerialWaveStations()){
        // Seed 2109 starts near (29,-590). Frame the hull from aft, then
        // look 73 degrees down at the same open-water point in all aerials.
        constexpr float levels[]{12.f,150.f,400.f,780.f};
        const int station=index/2;
        const float altitude=levels[station];
        lookAt=station==0?XMFLOAT3{30.f,1.f,-603.f}:XMFLOAT3{55.f,0.f,-623.f};
        eye=station==0?XMFLOAT3{44.f,altitude,-564.f}
                      :XMFLOAT3{lookAt.x+.163f*altitude,altitude,lookAt.z+.259f*altitude};
        position=eye;
        target=lookAt;
        fov=58.f;
        view=XMMatrixLookAtLH(XMLoadFloat3(&eye),XMLoadFloat3(&lookAt),XMVectorSet(0,1,0,0));
        const float aspect=float(SceneRenderWidth())/float(SceneRenderHeight());
        projection=XMMatrixPerspectiveFovLH(XMConvertToRadians(fov),aspect,.15f,4600.f);
        return true;
    }
    if(Cirro())return CirroCamera(view,projection,position);
    if(Front()||Coast()){
        position=eye;
        view=XMMatrixLookAtLH(XMLoadFloat3(&eye),XMLoadFloat3(&lookAt),XMVectorSet(0,1,0,0));
        fov=58.f;projection=XMMatrixPerspectiveFovLH(XMConvertToRadians(fov),float(SceneRenderWidth())/float(SceneRenderHeight()),.15f,4600.f);
        return true;
    }
    if(!anchored)ChooseTower();
    if((Probe() && index==0) || Player()){
        eye=position; XMFLOAT3 forward{}; XMStoreFloat3(&forward,XMMatrixInverse(nullptr,view).r[2]);
        lookAt={eye.x+forward.x*500.f,eye.y+forward.y*500.f,eye.z+forward.z*500.f};
        fov=XMConvertToDegrees(2.f*std::atan(1.f/XMVectorGetY(projection.r[1])));
        return true;
    }
    if(UseR4Reference()){eye=(request.condition=="sunset"?sunsetEyes:referenceEyes)[shots[index].view];lookAt=target;}
    else if(Orbit()) MovingCamera();
    else{
        const auto& shot=shots[index];eye=deck;lookAt=target;
        if(shot.view==1)eye={target.x+axisZ*distance*.84f,base+.28f*height,target.z-axisX*distance*.84f};
        if(shot.view==2)eye={target.x-axisX*320.f,base+height+245.f,target.z-axisZ*320.f};
    }

    if(request.variant==SeaVariant){
        // Keep the requested cloud directly ahead, with the horizon near the
        // middle of the frame. A three-quarter camera includes the ship as a
        // scale reference on the first row and open water on the second.
        const auto& shot=shots[index];
        if(shot.view==0){
            eye={g_game.shipPosition.x-axisX*26.f+axisZ*9.f,8.5f,
                 g_game.shipPosition.z-axisZ*26.f-axisX*9.f};
        } else if(shot.view==1){
            eye={deck.x+axisZ*32.f,6.f,deck.z-axisX*32.f};
        }
        if(shot.view!=2)lookAt={target.x,eye.y+.036f*distance,target.z};
    }
    if(Probe() || Surface()){
        const float elevation=Surface()?19.f:(index==2?19.f:6.f);
        if(Surface()){
            const auto sun=WeatherSunWorldDirection(GameClockSeconds());
            const float drop=(target.y-3.f)/std::max(.13f,sun.y);
            const float x=target.x-sun.x*drop,z=target.z-sun.z*drop;
            g_game.shipPosition.x=x;g_game.shipPosition.z=z;
            UpdateLocalEnvironmentState(0.f);
            eye={x-22.f*axisX+6.f*axisZ,elevation,z-22.f*axisZ-6.f*axisX};
            lookAt={x+6.f*axisX,1.3f,z+6.f*axisZ};
        }else {
            eye={g_game.shipPosition.x-26.f*axisX+9.f*axisZ,elevation,g_game.shipPosition.z-26.f*axisZ-9.f*axisX};
            lookAt={target.x,elevation+.036f*distance,target.z};
            if(index==8)lookAt={eye.x+30.f*axisX,eye.y-7.f,eye.z+30.f*axisZ};
        }
    }
    position=eye;
    view=XMMatrixLookAtLH(XMLoadFloat3(&eye),XMLoadFloat3(&lookAt),XMVectorSet(0,1,0,0));
    const float aspect=float(SceneRenderWidth())/float(SceneRenderHeight());
    fov=58.f;
    projection=XMMatrixPerspectiveFovLH(XMConvertToRadians(fov),aspect,.15f,4600.f);
    return true;
}

inline void Observe(const XMFLOAT4& position)
{
    if(!Showing())return;
    uploaded=position.x==eye.x && position.y==eye.y && position.z==eye.z;
}

inline std::string Filename()
{
    if(AerialWaveStations()){
        constexpr const char* names[]{"ship","150m","400m","780m"};
        return std::string("ocean_")+names[index/2]+(index%2?"_repeat.bmp":".bmp");
    }
    if(Cirro())return CirroName();
    if(Orbit()){
        char name[64]{};
        std::snprintf(name,sizeof(name),"tower_orbit_%s_%03d.bmp",Candidate()?"candidate":"original",index%OrbitFrames);
        return name;
    }
    if(Front()||Surface()||Probe()||Coast()||Player()){
        const char* kind=Front()?"front":Surface()?"surface":Coast()?"coast":Player()?"player":"probe";
        return std::string("tower_")+kind+"_"+std::to_string(index)+".bmp";
    }
    return std::string("tower_")+shots[index].name+".bmp";
}


// Water production already copies the opaque depth immediately before drawing
// its surface. Read that snapshot and the actual composed scene depth without
// changing any game render state or writing into the production resources.
inline bool CloudHeightCaptureDue()
{
    return Showing() && HeightReview() && !copied && settled+1>=SettleFrames();
}
inline void CaptureCloudAltitudes()
{
    static ComPtr<ID3D11ComputeShader> shader;
    auto* device=g_renderer.device.Get();auto* immediate=g_renderer.context.Get();
    if(!shader){
        wchar_t location[32768]{};
        const DWORD length=GetEnvironmentVariableW(L"PIRATEDX_CLOUD_HEIGHT_AUDIT_SHADER",location,32768);
        if(!length || length>=32768)throw std::runtime_error("Cloud altitude audit needs its matched diagnostic shader");
        std::ifstream file(std::filesystem::path(location),std::ios::binary|std::ios::ate);
        const auto count=file.tellg();
        if(count<=0 || count>1024*1024)throw std::runtime_error("Invalid cloud altitude audit bytecode");
        std::vector<char> data(static_cast<size_t>(count));file.seekg(0);file.read(data.data(),static_cast<std::streamsize>(count));
        if(!file)throw std::runtime_error("Cannot read cloud altitude audit bytecode");
        ThrowIfFailed(device->CreateComputeShader(data.data(),data.size(),nullptr,&shader),"Creating cloud altitude audit shader");
    }
    const bool densityColumns=index==0 || index==2;
    D3D11_TEXTURE2D_DESC desc{};desc.Width=64;desc.Height=densityColumns?64:32;desc.MipLevels=1;desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;desc.SampleDesc.Count=1;desc.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
    ComPtr<ID3D11Texture2D> result,staging;ComPtr<ID3D11UnorderedAccessView> uav;
    ThrowIfFailed(device->CreateTexture2D(&desc,nullptr,&result),"Cloud altitude audit output");
    ThrowIfFailed(device->CreateUnorderedAccessView(result.Get(),nullptr,&uav),"Cloud altitude audit UAV");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ThrowIfFailed(device->CreateTexture2D(&desc,nullptr,&staging),"Cloud altitude staging");
    ComPtr<ID3D11DeviceContext> recorder;ComPtr<ID3D11CommandList> list;
    ThrowIfFailed(device->CreateDeferredContext(0,&recorder),"Cloud altitude command list");
    ID3D11Buffer* cb[10]{};
    const auto& draw=CloudPathProbe::heightInputs;
    if(!draw.ready)throw std::runtime_error("Cloud altitude measurement lacks an atmospheric draw");
    for(UINT slot:{0u,2u,7u,8u,9u})cb[slot]=draw.cb[slot].Get();
    recorder->CSSetConstantBuffers(0,10,cb);
    auto* metadata=CloudVolume::current[1].srv.Get();recorder->CSSetShaderResources(8,1,&metadata);
    for(UINT slot:{4u,10u,11u,14u,15u,32u,33u}){
        auto* srv=draw.srv[slot].Get();recorder->CSSetShaderResources(slot,1,&srv);
    }
    for(UINT slot:{2u,3u,15u}){
        auto* sampler=draw.sampler[slot].Get();recorder->CSSetSamplers(slot,1,&sampler);
    }
    recorder->CSSetShader(shader.Get(),nullptr,0);auto* view=uav.Get();recorder->CSSetUnorderedAccessViews(0,1,&view,nullptr);
    recorder->Dispatch(8,desc.Height/4,1);
    ThrowIfFailed(recorder->FinishCommandList(FALSE,&list),"Finishing cloud height audit");
    immediate->ExecuteCommandList(list.Get(),TRUE);immediate->CopyResource(staging.Get(),result.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ThrowIfFailed(immediate->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped),"Reading cloud height samples");
    std::ofstream file(request.output/(CirroName()+".height.rgba32f"),std::ios::binary);
    for(UINT y=0;y<desc.Height;++y)file.write(static_cast<const char*>(mapped.pData)+y*mapped.RowPitch,desc.Width*16);
    immediate->Unmap(staging.Get(),0);
    if(!file)throw std::runtime_error("Cannot write cloud height samples");
}

inline void ReadCirroControls()
{
    if(!Cirro())return;
    auto* device=g_renderer.device.Get();auto* context=g_renderer.context.Get();
    D3D11_BUFFER_DESC d{};g_renderer.postProcessConstants->GetDesc(&d);
    if(d.ByteWidth!=sizeof(PostProcessConstantBuffer))throw std::runtime_error("Unexpected post constant layout");
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
    ComPtr<ID3D11Buffer> staging;
    ThrowIfFailed(device->CreateBuffer(&d,nullptr,&staging),"Cirrocumulus: constant readback");
    context->CopyResource(staging.Get(),HeightReview()?CloudPathProbe::heightInputs.cb[0].Get():g_renderer.postProcessConstants.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    ThrowIfFailed(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map),"Cirrocumulus: mapping constants");
    const auto cb=*static_cast<const PostProcessConstantBuffer*>(map.pData);
    context->Unmap(staging.Get(),0);
    if(HeightReview() && std::memcmp(&cb,&CloudPathProbe::heightInputs.submitted,sizeof(cb))!=0)
        throw std::runtime_error("Atmosphere CB differs from its submitted post constants");
    const auto focus=WeatherSampleFocusPosition();
    const auto field=SampleWeatherFieldCpu({focus.x,focus.z});
    const bool haveProbe=CloudVolume::seaCloudProbeValid && CloudVolume::seaCloudProbe.texture;
    UINT w=0,h=0;
    if(haveProbe){
        auto* probe=CloudVolume::seaCloudProbe.texture.Get();
        D3D11_TEXTURE2D_DESC tex{};probe->GetDesc(&tex);
        if(tex.Format!=DXGI_FORMAT_R16G16B16A16_FLOAT)throw std::runtime_error("Unexpected sea reflection format");
        w=tex.Width;h=tex.Height;
        tex.Usage=D3D11_USAGE_STAGING;tex.BindFlags=0;tex.CPUAccessFlags=D3D11_CPU_ACCESS_READ;tex.MiscFlags=0;
        ComPtr<ID3D11Texture2D> copy;
        ThrowIfFailed(device->CreateTexture2D(&tex,nullptr,&copy),"Cirrocumulus: reflection texture");
        context->CopyResource(copy.Get(),probe);
        ThrowIfFailed(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&map),"Cirrocumulus: mapping reflection");
        std::ofstream raw(request.output/(CirroName()+".rgba16f"),std::ios::binary);
        for(UINT y=0;y<h;++y)raw.write(static_cast<const char*>(map.pData)+y*map.RowPitch,w*8);
        context->Unmap(copy.Get(),0);
        if(!raw)throw std::runtime_error("Unable to save per-view sea reflection");
    }
    if(CloudVolume::surfaceSunValid && CloudVolume::towerSurfaceTransmission.texture){
        auto* sun=CloudVolume::towerSurfaceTransmission.texture.Get();
        D3D11_TEXTURE2D_DESC tex{};sun->GetDesc(&tex);
        if(tex.Format!=DXGI_FORMAT_R16_FLOAT || tex.Width!=96 || tex.Height!=96)throw std::runtime_error("Unexpected surface transmission format");
        tex.Usage=D3D11_USAGE_STAGING;tex.BindFlags=0;tex.CPUAccessFlags=D3D11_CPU_ACCESS_READ;tex.MiscFlags=0;
        ComPtr<ID3D11Texture2D> readback;
        ThrowIfFailed(device->CreateTexture2D(&tex,nullptr,&readback),"Cirrocumulus sun texture readback");
        context->CopyResource(readback.Get(),sun);
        ThrowIfFailed(context->Map(readback.Get(),0,D3D11_MAP_READ,0,&map),"Cirrocumulus sun transmission map");
        std::ofstream rawSun(request.output/(CirroName()+".sun.r16f"),std::ios::binary);
        for(UINT y=0;y<tex.Height;++y)rawSun.write(static_cast<const char*>(map.pData)+y*map.RowPitch,tex.Width*2);
        context->Unmap(readback.Get(),0);
        if(!rawSun)throw std::runtime_error("Unable to save per-view surface sun transmission");
    }
    std::ofstream log(request.output/"cirrocumulus_controls.jsonl",std::ios::app);
    log<<std::setprecision(9)<<"{\"file\":"<<Quote(CirroName())<<",\"pose\":"<<CirroPose()
       <<",\"metric_default_before_audit\":"<<OriginalHeightFlag<<",\"metric_cpu\":"<<g_game.debugCloudMetricAltitude<<",\"metric_b0_w\":"<<cb.cloudHighDistanceControls.w<<",\"default_before_audit\":"<<OriginalCirroFlag<<",\"cirrocumulus_cpu\":"<<g_game.debugCloudCirrocumulus<<",\"cirrus_cpu\":"<<g_game.debugCloudCirrusRework
       <<",\"cirrocumulus_b0_z\":"<<cb.cloudHighDistanceControls.z<<",\"cloud_draw_constants_match\":"<<HeightReview()<<",\"cloud_draw_base_world\":"<<cb.volumetricCloudParams1.x<<",\"high_enabled\":"<<cb.cloudRegimeDebugParams.z
       <<",\"high_wind\":["<<cb.highCloudWindParams.x<<','<<cb.highCloudWindParams.y<<']'
       <<",\"weather_focus\":["<<focus.x<<','<<focus.z<<"],\"local_rain\":"<<g_game.localEnvironment.rain.precipitation
       <<",\"coverage\":"<<field.coverage<<",\"probe_valid\":"<<haveProbe<<",\"probe_width\":"<<w<<",\"probe_height\":"<<h<<"}\n";
    if(!log)throw std::runtime_error("Unable to record cirrocumulus controls");
}

inline void ReadSeaDepth()
{
    ReadCirroControls();
    if(HeightReview())CaptureCloudAltitudes();
    if(Orbit() && index%OrbitFrames>2 && index%OrbitFrames!=23 && index%OrbitFrames!=47)return;
    auto* before=g_renderer.stylizedDepthTexture.Get();
    auto* after=g_renderer.depthTexture.Get();
    if(!before || !after)throw std::runtime_error("Tower visual route has no scene depth");
    D3D11_TEXTURE2D_DESC desc{};
    after->GetDesc(&desc);
    if(desc.Format!=DXGI_FORMAT_R24G8_TYPELESS || desc.SampleDesc.Count!=1)
        throw std::runtime_error("Unexpected tower visual scene depth format");
    desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    desc.MiscFlags=0;desc.Usage=D3D11_USAGE_STAGING;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> stagingDepth;
    if(FAILED(g_renderer.device->CreateTexture2D(&desc,nullptr,&stagingDepth)))
        throw std::runtime_error("Could not allocate tower visual depth readback");
    using Depths=std::array<unsigned,45>;
    auto sample=[&](ID3D11Texture2D* resource){
        g_renderer.context->CopyResource(stagingDepth.Get(),resource);
        D3D11_MAPPED_SUBRESOURCE map{};
        if(FAILED(g_renderer.context->Map(stagingDepth.Get(),0,D3D11_MAP_READ,0,&map)))
            throw std::runtime_error("Could not map tower visual depth");
        Depths values{};unsigned i=0;
        for(unsigned row=0;row<5;++row){
            const UINT y=desc.Height*(72+5*row)/100;
            const auto* pixels=reinterpret_cast<const unsigned*>(static_cast<const char*>(map.pData)+y*map.RowPitch);
            for(unsigned column=0;column<9;++column)values[i++]=pixels[desc.Width*(10+10*column)/100]&0xffffffu;
        }
        g_renderer.context->Unmap(stagingDepth.Get(),0);
        return values;
    };
    const auto opaque=sample(before),scene=sample(after);
    if(Probe()||Surface()){
        std::ofstream stats(request.output/"sea_submissions.jsonl",std::ios::app);
        for(const auto& draw:TowerSeaSubmission::draws){
            const auto& r=draw.counters;
            stats<<"{\"file\":"<<Quote(Filename())<<",\"world_inner\":"<<draw.inner<<",\"indices\":"<<draw.indices
                <<",\"index_format\":"<<draw.indexFormat<<",\"hs\":"<<draw.hs<<",\"ds\":"<<draw.ds
                <<",\"cull\":"<<draw.cull<<",\"fill\":"<<draw.fill<<",\"scissor_enabled\":"<<draw.scissor
                <<",\"viewport\":["<<draw.viewport.TopLeftX<<','<<draw.viewport.TopLeftY<<','<<draw.viewport.Width<<','<<draw.viewport.Height<<']'
                <<",\"scissor\":["<<draw.rect.left<<','<<draw.rect.top<<','<<draw.rect.right<<','<<draw.rect.bottom<<']'
                <<",\"eye\":["<<draw.eye.x<<','<<draw.eye.y<<','<<draw.eye.z<<']'
                <<",\"world_translation\":["<<draw.world._14<<','<<draw.world._24<<','<<draw.world._34<<']'
                <<",\"ia_primitives\":"<<r.IAPrimitives<<",\"vs_invocations\":"<<r.VSInvocations<<",\"hs_invocations\":"<<r.HSInvocations
                <<",\"ds_invocations\":"<<r.DSInvocations<<",\"clip_in\":"<<r.CInvocations<<",\"clip_out\":"<<r.CPrimitives
                <<",\"ps_invocations\":"<<r.PSInvocations<<",\"surviving_samples\":"<<draw.samples<<"}\n";
        }
        TowerSeaSubmission::draws.clear();
    }
    if(Front()){
        const auto pos=WeatherSampleFocusPosition();
        std::ofstream weather(request.output/"rain_front.jsonl",std::ios::app);
        weather<<std::setprecision(9)<<"{\"file\":"<<Quote(Filename())<<",\"dry_rain\":"<<dryRain
            <<",\"wet_rain\":"<<wetRain<<",\"dry_xz\":["<<dryPort.x<<','<<dryPort.y<<"],\"wet_xz\":["<<wetPort.x<<','<<wetPort.y
            <<"],\"ship_xz\":["<<g_game.shipPosition.x<<','<<g_game.shipPosition.z<<"],\"weather_focus_xz\":["<<pos.x<<','<<pos.z
            <<"],\"sampled_rain\":"<<RainAt({pos.x,pos.z})<<",\"ship_local_rain\":"<<g_game.localEnvironment.rain.precipitation
            <<",\"field_revision\":"<<g_game.weatherFieldRevision<<",\"uploaded_revision\":"<<g_renderer.uploadedWeatherFieldRevision<<"}\n";
    }
    unsigned surface=0,occupied=0,nearer=0;
    for(unsigned i=0;i<scene.size();++i){
        occupied+=scene[i]<0xffffffu;
        nearer+=scene[i]<opaque[i];
        surface+=scene[i]<opaque[i] && opaque[i]==0xffffffu;
    }
    std::ofstream file(request.output/"tower_sea_depth.jsonl",std::ios::app);
    file<<"{\"file\":"<<Quote(Filename())<<",\"water_draw_calls\":"<<endpointProbeDrawsThisFrame
        <<",\"lower_grid_samples\":"<<scene.size()<<",\"final_depth_below_clear\":"<<occupied
        <<",\"closer_than_opaque_pass\":"<<nearer<<",\"depth_added_over_clear\":"<<surface<<"}\n";
    if(!file)throw std::runtime_error("Could not record tower visual water depth");
}

inline void Record(const std::string& filename,HRESULT deviceResult)
{
    if(CloudMaterial::TowerCumulus()!=Candidate() || g_game.debugCloudDiagnosticView!=Diagnostic())
        throw std::runtime_error("Tower audit material or diagnostic changed during readback");
    std::ofstream log(request.output/"tower_cameras.jsonl",std::ios::app);
    log.imbue(std::locale::classic());
    const auto vector=[&](const XMFLOAT3& v){log<<'['<<v.x<<','<<v.y<<','<<v.z<<']';};
    const auto sun=WeatherSunWorldDirection(GameClockSeconds());
    const auto wind=g_game.atmosphericWind.lowCloud.advection;
    log<<std::setprecision(9)<<"{\"file\":"<<Quote(filename)<<",\"mode\":"<<CloudMaterial::settings.variant.x
        <<",\"foreground\":"<<(PerformanceLog::readbackPresentation.foreground?"true":"false")
        <<",\"minimized\":"<<(PerformanceLog::readbackPresentation.minimized?"true":"false")
        <<",\"present_hresult\":"<<PerformanceLog::readbackPresentation.result<<",\"device_hresult\":"<<deviceResult
        <<",\"diagnostic\":"<<g_game.debugCloudDiagnosticView<<",\"world_seed\":"<<g_game.worldSeed
        <<",\"weather_transition\":"<<g_game.debugWeatherPresetTransitionAlpha
        <<",\"weather_weight\":"<<g_game.debugWeatherPresetWeights[request.weatherPreset]
        <<",\"weather_field_revision\":"<<g_game.weatherFieldRevision
        <<",\"uploaded_weather_field_revision\":"<<g_renderer.uploadedWeatherFieldRevision
        <<",\"world_seconds\":"<<g_game.timeSeconds<<",\"game_clock\":"<<GameClockSeconds()
        <<",\"weather_preset\":"<<g_game.debugWeatherPreset<<",\"cell_coverage\":"<<fieldCoverage
        <<",\"low_wind_advection\":["<<wind.x<<','<<wind.y<<"],\"sun_direction\":";vector(sun);
    log<<",\"eye\":";vector(eye);log<<",\"target\":";vector(target);log<<",\"look_at\":";vector(lookAt);
    log<<",\"fov_y_degrees\":"<<fov<<",\"cloud_base\":"<<base<<",\"cloud_span\":"<<height<<"}\n";
    log.flush();
    if(!log)throw std::runtime_error("Cannot write cloud tower camera observations");
}
}
