// Included once before gameplay headers for the input-provider declarations,
// and again at the end of the game TU with the implementation macro defined.
#ifndef PIRATEDX_PERFORMANCE_SUITE_DECLARATIONS
#define PIRATEDX_PERFORMANCE_SUITE_DECLARATIONS
#include <filesystem>
#include <cstdint>
#include <DirectXMath.h>
struct PostProcessConstantBuffer;
namespace PiratePerformanceSuite
{
bool LoadRequest(const std::filesystem::path& path);
bool Active();
bool BackgroundDiagnostic();
bool CloudPathProbeRequested();
bool CloudPathProbeCapturing();
bool CloudMetadataProbeRequested();
bool CloudMetadataProbeCapturing();
bool CloudCameraProbeRequested();
bool CloudCameraProbeCapturing();
double CloudCameraProbeSeconds();
bool CloudDryCheckRequested();
bool CloudDryHighRoute();
bool CloudDryCheckCapturing();
bool TowerCloudVisualAuditRequested();
bool SceneVisualCaptureActive();
bool TowerSeaProbeRequested();
char TowerSurfaceReview(char requested);
bool CanLoadTowerReviewCache();
bool QuietBackground();
bool QuietBudgetReady();
float QuietSimulationDelta(float realDelta);
uint32_t QuietWorldSeed(uint32_t normalSeed);
void QuietLockCamera(DirectX::XMMATRIX& view,DirectX::XMMATRIX& projection,DirectX::XMFLOAT3& eye);
void QuietPostConditions(const PostProcessConstantBuffer& constants);
std::filesystem::path FailureLogPath();
bool WaterEndpointProbe();
void ObservePresentationViewport(float x,float y,float width,float height);
void ObserveWaterEndpointProbeSubmission(float ready);
void ObserveWaterEndpointProbePalette(bool water,const DirectX::XMFLOAT4& sky0,const DirectX::XMFLOAT4& sky1,
    const DirectX::XMFLOAT4& sky2,const DirectX::XMFLOAT4& sky3,const DirectX::XMFLOAT4& sunMoon,const DirectX::XMFLOAT4& sunReady);
bool ApplyCloudEdgeVisualCamera(DirectX::XMMATRIX& view,DirectX::XMMATRIX& projection,DirectX::XMFLOAT3& eye);
void ObserveCloudEdgeVisualCamera(const DirectX::XMFLOAT4& eyeTime,const DirectX::XMFLOAT4& cloudLayer,const DirectX::XMMATRIX& projection);
bool OwnsGameplayInput();
bool KeyDown(int key);
void ApplyHelm(float& throttle,float& rudder);
void StartScenario();
void BeforeSimulation();
void CaptureNativeVisualBeforePresent();
void NearWaterVisualBeforePresent();
void AfterFrame();
bool ExitRequested();
int ExitCode();
void Fail(const char* reason) noexcept;
void Cancel() noexcept;
}
#endif

#if defined(PIRATEDX_PERFORMANCE_SUITE_IMPLEMENTATION) && !defined(PIRATEDX_PERFORMANCE_SUITE_IMPLEMENTED)
#define PIRATEDX_PERFORMANCE_SUITE_IMPLEMENTED
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace PiratePerformanceSuite
{
namespace Audit
{
bool ConditionsMatch();
void Write(std::ostream& out);
void Validate();
void StartScenario();
void BeforeSimulation();
}
namespace Detail
{
using Clock=std::chrono::steady_clock;
namespace fs=std::filesystem;

// Protocol-only JSON reader: a root object, one settings object, and scalar
// values. No arrays, arbitrary nesting, extensions, duplicate keys or NaNs.
// Both request and cancellation documents are bounded before allocation.
struct Scalar { enum Kind { String,Number,Boolean } kind=String;std::string text; };
using Fields=std::map<std::string,Scalar>;
struct Reader
{
    const std::string& source;size_t at=0;Fields fields;
    [[noreturn]] void Bad() const {throw std::runtime_error("Malformed performance-suite JSON");}
    void White(){while(at<source.size()&&(source[at]==' '||source[at]=='\r'||source[at]=='\n'||source[at]=='\t'))++at;}
    bool Take(char c){White();if(at<source.size()&&source[at]==c){++at;return true;}return false;}
    void Need(char c){if(!Take(c))Bad();}
    unsigned Hex4(){unsigned n=0;for(int i=0;i<4;++i){if(at==source.size())Bad();const char c=source[at++];n<<=4;
        if(c>='0'&&c<='9')n+=c-'0';else if(c>='a'&&c<='f')n+=c-'a'+10;else if(c>='A'&&c<='F')n+=c-'A'+10;else Bad();}return n;}
    void Utf8(std::string& out,unsigned n){if(n<0x80)out+=char(n);else if(n<0x800){out+=char(0xc0|(n>>6));out+=char(0x80|(n&63));}
        else if(n<0x10000){out+=char(0xe0|(n>>12));out+=char(0x80|((n>>6)&63));out+=char(0x80|(n&63));}
        else {out+=char(0xf0|(n>>18));out+=char(0x80|((n>>12)&63));out+=char(0x80|((n>>6)&63));out+=char(0x80|(n&63));}}
    std::string String()
    {
        Need('"');std::string out;
        while(at<source.size()){
            const unsigned char c=static_cast<unsigned char>(source[at++]);
            if(c=='"')return out;
            if(c<0x20)Bad();
            if(c!='\\'){out+=char(c);continue;}
            if(at==source.size())Bad();
            switch(source[at++]){
            case '"':out+='"';break;case '\\':out+='\\';break;case '/':out+='/';break;
            case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;
            case 'u':{unsigned cp=Hex4();if(cp>=0xd800&&cp<=0xdbff){if(at+2>source.size()||source[at++]!='\\'||source[at++]!='u')Bad();
                const unsigned low=Hex4();if(low<0xdc00||low>0xdfff)Bad();cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);}
                else if(cp>=0xdc00&&cp<=0xdfff)Bad();Utf8(out,cp);break;}
            default:Bad();}
            if(out.size()>32768)Bad();
        }Bad();
    }
    Scalar Value()
    {
        White();if(at==source.size())Bad();
        if(source[at]=='"')return {Scalar::String,String()};
        for(const auto* word:{"true","false"})if(source.compare(at,std::char_traits<char>::length(word),word)==0){at+=std::char_traits<char>::length(word);return {Scalar::Boolean,word};}
        const size_t start=at;if(source[at]=='-')++at;
        if(at==source.size())Bad();
        if(source[at]=='0')++at;else {if(source[at]<'1'||source[at]>'9')Bad();while(at<source.size()&&source[at]>='0'&&source[at]<='9')++at;}
        if(at<source.size()&&source[at]=='.'){++at;const size_t first=at;while(at<source.size()&&source[at]>='0'&&source[at]<='9')++at;if(first==at)Bad();}
        if(at<source.size()&&(source[at]=='e'||source[at]=='E')){++at;if(at<source.size()&&(source[at]=='+'||source[at]=='-'))++at;
            const size_t first=at;while(at<source.size()&&source[at]>='0'&&source[at]<='9')++at;if(first==at)Bad();}
        return {Scalar::Number,source.substr(start,at-start)};
    }
    void Object(const std::string& prefix="")
    {
        Need('{');std::set<std::string> seen;if(Take('}'))return;
        do {const auto name=String();if(name.empty()||name.find('.')!=std::string::npos||!seen.insert(name).second)Bad();Need(':');White();
            if(at<source.size()&&source[at]=='{'){if(!prefix.empty()||name!="settings")Bad();Object("settings.");}
            else if(!fields.emplace(prefix+name,Value()).second)Bad();
        }while(Take(','));Need('}');
    }
    Fields Parse(){Object();White();if(at!=source.size())Bad();return std::move(fields);}
};
inline std::string Read(const fs::path& path)
{
    std::error_code ec;const auto bytes=fs::file_size(path,ec);
    if(ec||bytes==0||bytes>65536)throw std::runtime_error("Performance-suite document unavailable or larger than 64 KiB");
    std::ifstream in(path,std::ios::binary);std::string text(static_cast<size_t>(bytes),'\0');
    if(!in.read(text.data(),static_cast<std::streamsize>(bytes)))throw std::runtime_error("Cannot read performance-suite document");
    if(text.size()>=3&&static_cast<unsigned char>(text[0])==0xef&&static_cast<unsigned char>(text[1])==0xbb&&static_cast<unsigned char>(text[2])==0xbf)text.erase(0,3);
    return text;
}
inline Scalar Get(Fields& fields,const char* name,Scalar::Kind kind)
{
    const auto it=fields.find(name);if(it==fields.end()||it->second.kind!=kind)throw std::runtime_error(std::string("Missing or invalid suite field: ")+name);
    auto value=it->second;fields.erase(it);return value;
}
inline std::string Str(Fields& f,const char* name){return Get(f,name,Scalar::String).text;}
inline bool Bool(Fields& f,const char* name){return Get(f,name,Scalar::Boolean).text=="true";}
inline double Number(Fields& f,const char* name,double low,double high,bool integer=false)
{
    const auto text=Get(f,name,Scalar::Number).text;size_t consumed=0;const double value=std::stod(text,&consumed);
    if(consumed!=text.size()||!std::isfinite(value)||value<low||value>high||(integer&&std::floor(value)!=value))
        throw std::runtime_error(std::string("Out-of-range suite field: ")+name);
    return value;
}
inline bool Identifier(const std::string& value,size_t maximum)
{return !value.empty()&&value.size()<=maximum&&std::all_of(value.begin(),value.end(),[](char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-';});}
inline std::string Quote(const std::string& value)
{
    std::ostringstream out;out<<'"';for(unsigned char c:value){switch(c){case '"':out<<"\\\"";break;case '\\':out<<"\\\\";break;
    case '\n':out<<"\\n";break;case '\r':out<<"\\r";break;case '\t':out<<"\\t";break;
    default:if(c<32)out<<"\\u00"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(c)<<std::dec;else out<<char(c);}}out<<'"';return out.str();
}
inline fs::path CheckedPath(const std::string& text)
{
    if(text.empty()||text.find('\0')!=std::string::npos)throw std::runtime_error("Empty/NUL suite path");
    const fs::path path=fs::u8path(text).lexically_normal();
    if(!path.is_absolute()||path.root_name().wstring().size()!=2)throw std::runtime_error("Suite paths must be absolute local-drive paths");
    for(auto probe=path;!probe.empty();){const DWORD attrs=GetFileAttributesW(probe.c_str());
        if(attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_REPARSE_POINT))throw std::runtime_error("Redirected suite path rejected");
        const auto parent=probe.parent_path();if(parent==probe)break;probe=parent;}
    return path;
}
inline bool SamePath(const fs::path& a,const fs::path& b){return _wcsicmp(a.native().c_str(),b.native().c_str())==0;}
inline bool Inside(const fs::path& child,const fs::path& parent)
{auto c=child.begin(),p=parent.begin();for(;p!=parent.end();++p,++c)if(c==child.end()||!SamePath(*c,*p))return false;return c!=child.end();}
struct Request
{
    std::string run,owner,scenario,route,mode,variant,condition,expectedHash;
    uint32_t seed=0;int repeat=1;double warmup=20,measurement=30,timeout=180;
    fs::path profile,output,result,cancel;
    bool visualOnly=false,nativeVisualCapture=false,waterEndpointProbe=false;std::string visualDiagnostic;
    unsigned quietWarmupFrames=1200,quietSampleFrames=64;
    bool audit=false;unsigned sceneWidth=1920,sceneHeight=1080;int weatherPreset=0;
};
enum class Stage { Inactive,Prepared,Waiting,Transforming,Warming,Capturing,Draining,Done };
struct Event {double seconds=0;std::string name;bool accepted=false;};
inline Request request;
inline Stage stage=Stage::Inactive;
inline bool trustedOutput=false,routeStarted=false,routeCompleted=false,exportComplete=false,startedLogger=false,cancelled=false;
inline bool visualDiagnosticCompleted=false;
inline bool exitRequested=false,flightRequested=false,flightObserved=false,landingObserved=false,transformAttempted=false;
inline int exitCode=1;inline std::string failure,actualHash;
inline Clock::time_point began{},warmupBegan{},lastCancelPoll{};
inline std::array<bool,256> keys{};inline float throttle=0,rudder=0;
inline unsigned actionMask=0;inline uint64_t beamReleaseStart=0;
inline int initialAmmo=0,minimumAmmo=0;
inline float worldTimeStart=0,worldTimeEnd=0,gameClockStart=0,gameClockEnd=0;
inline DirectX::XMFLOAT3 positionStart{};
inline float maximumMovement=0,maximumHorizontalMovement=0;
inline size_t renderedFrames=0,presentedFrames=0,validGpuFrames=0,playerDischarges=0,enemyDischarges=0;
inline size_t visualPresentedFrames=0;
inline uint64_t visualFirstSource=0,visualLastSource=0;
inline uint64_t lastObservedFrame=0;
inline std::set<std::tuple<int,uint64_t,float>> observedDischarges;
inline std::set<uint64_t> presentedBeamReleases;
inline std::vector<Event> events;
struct CloudEdgeVisual
{
    bool initialized=false,observed=false,appliedThisFrame=false;uint64_t observedSourceFrame=0;
    DirectX::XMFLOAT3 eye{},direction{};
    float pitch=0,fov=0,nearClip=0,farClip=0,cloudBase=0,cloudThickness=0,cloudUpper=0;
};
inline CloudEdgeVisual cloudEdgeVisual;
struct NativeVisualCapture
{
    bool attempted=false,copied=false,validated=false,cameraApplied=false,cpuReady=false;
    UINT width=0,height=0,clientWidth=0,clientHeight=0,format=0;
    unsigned endpointProbeDraws=0;bool endpointProbeReady=false;
    bool endpointWaterPaletteObserved=false,endpointPostPaletteObserved=false;
    std::array<DirectX::XMFLOAT4,6> endpointWaterPalette{},endpointPostPalette{};
    uint64_t source=0;double elapsed=0,gameClock=0,interval=-1;
    unsigned flags=0;int32_t presentResult=E_PENDING;
    PerformanceLog::GpuState gpu=PerformanceLog::GpuState::NoQuery;
    DirectX::XMFLOAT3 eye{};float nearClip=0,farClip=0,fov=0,cloudUpper=0;
    std::string bmpHash,error;
};
inline NativeVisualCapture nativeVisualCapture;
inline unsigned endpointProbeDrawsThisFrame=0;
inline bool endpointProbeReadyThisFrame=true;
inline bool endpointWaterPaletteObserved=false,endpointPostPaletteObserved=false;
inline std::array<DirectX::XMFLOAT4,6> endpointWaterPalette{},endpointPostPalette{};
inline bool NativeVisualFrameEligible(const PerformanceLog::Frame& frame)
{
    // Native visual output tolerates only the existing background bits.
    // Keep the raw log flags and normal Eligible/foreground contract intact.
    return frame.cpuReady&&frame.cameraReady&&
        (frame.flags&~unsigned(PerformanceLog::Background|PerformanceLog::PreviousExcluded))==0&&
        frame.interval>0&&std::isfinite(frame.interval);
}
inline bool VisualPresentAccepted(const PerformanceLog::Frame& frame)
{
    return frame.presentObserved&&(frame.presentResult==S_OK||
        (request.nativeVisualCapture&&frame.presentResult==DXGI_STATUS_OCCLUDED));
}
inline void WriteEndpointPalette(std::ostream& out,const std::array<DirectX::XMFLOAT4,6>& palette)
{
    out<<'[';for(size_t i=0;i<palette.size();++i){if(i)out<<',';const auto& p=palette[i];
        out<<'['<<p.x<<','<<p.y<<','<<p.z<<','<<p.w<<']';}out<<']';
}
inline void WriteNativeCaptureJson(std::ostream& out)
{
    const auto& n=nativeVisualCapture;
    out<<"{\"status\":"<<Quote(n.validated?"captured":n.attempted?"failed":"not_captured")
       <<",\"relative_bmp_path\":\"cloud_edge_native.bmp\",\"bmp_sha256\":"<<Quote(n.bmpHash)
       <<",\"width\":"<<n.width<<",\"height\":"<<n.height
       <<",\"client_width\":"<<n.clientWidth<<",\"client_height\":"<<n.clientHeight
       <<",\"scene_width\":1920,\"scene_height\":1080,\"dxgi_format\":"<<n.format
       <<",\"frame_index\":"<<n.source<<",\"elapsed_seconds\":"<<n.elapsed
       <<",\"game_clock_seconds\":"<<n.gameClock<<",\"raw_frame_flags\":"<<n.flags
       <<",\"frame_interval_ms\":"<<n.interval<<",\"present_hresult\":"<<n.presentResult
       <<",\"gpu_frame_state\":"<<Quote(PerformanceLog::kGpuStates[static_cast<size_t>(n.gpu)])
       <<",\"cpu_ready\":"<<(n.cpuReady?"true":"false")
       <<",\"same_frame_validated\":"<<(n.validated?"true":"false")
       <<",\"camera_applied\":"<<(n.cameraApplied?"true":"false")
       <<",\"includes_ui\":"<<(n.copied?"true":"false")
       <<",\"before_present\":"<<(n.copied?"true":"false")
       <<",\"eye\":["<<n.eye.x<<','<<n.eye.y<<','<<n.eye.z<<"]"
       <<",\"near_clip\":"<<n.nearClip<<",\"far_clip\":"<<n.farClip
       <<",\"fov_degrees\":"<<n.fov<<",\"cloud_support_upper_bound\":"<<n.cloudUpper
       <<",\"endpoint_probe\":"<<(request.waterEndpointProbe?"true":"false")
       <<",\"endpoint_probe_draws\":"<<n.endpointProbeDraws
       <<",\"endpoint_probe_ready\":"<<(n.endpointProbeReady?"true":"false")
       <<",\"endpoint_water_palette_observed\":"<<(n.endpointWaterPaletteObserved?"true":"false")
       <<",\"endpoint_post_palette_observed\":"<<(n.endpointPostPaletteObserved?"true":"false");
    out<<",\"endpoint_water_palette\":";WriteEndpointPalette(out,n.endpointWaterPalette);
    out<<",\"endpoint_post_palette\":";WriteEndpointPalette(out,n.endpointPostPalette);
    out<<",\"readback_error\":"<<(n.error.empty()?"null":Quote(n.error))<<'}';
}
inline float ConservativeCloudUpper(const DirectX::XMFLOAT4& layer)
{
    // CloudVolumeBounds includes at most storm growth 1.55 and bank spread .42.
    // Use all supported extensions as a conservative bound, not measured density.
    const float span=std::max(layer.y,2.0f)*2.4f;
    float upper=layer.x+span;upper+=span*1.55f;upper+=span*.42f;return upper;
}
inline double Seconds(Clock::time_point start){return std::chrono::duration<double>(Clock::now()-start).count();}
inline double RouteSeconds(){return startedLogger?std::max(0.0,PerformanceLog::Seconds(PerformanceLog::Clock::now(),PerformanceLog::recordStart)):0;}
inline void EventAt(const char* name,bool accepted){if(events.size()<64)events.push_back({RouteSeconds(),name,accepted});}
inline void ClearControls()
{
    keys.fill(false);throttle=rudder=0;
    if(PirateSkyRavager::OwnsPlayer())PirateSkyRavager::Control::held.fill(false);
    if(PirateColossusTest::OwnsPlayer()){
        PirateColossusTest::Control::held.fill(false);
        PirateColossusTest::Beam::Release();
    }
}
inline void Conditions(std::ostream& out)
{
    out<<"{\"scene_width\":"<<SceneRenderWidth()<<",\"scene_height\":"<<SceneRenderHeight()
       <<",\"ocean_quality\":"<<g_game.debugOceanQuality<<",\"present_sync_interval\":"<<PirateGraphics::dx11PresentSyncInterval
       <<",\"time_scale\":"<<g_game.debugTimeScale<<",\"freeze_daylight\":"<<(PirateGraphics::workbench.freezeDaylight?1:0)
       <<",\"measurement_mode\":"<<Quote(request.mode)<<",\"world_seed\":"<<g_game.worldSeed
        <<",\"foam_zero_work_enabled\":"<<((PirateGraphics::NaturalSeaSurfaceFlags(PirateGraphics::showcase)&PirateGraphics::FoamZeroWorkFlag)?"true":"false")
        <<",\"cloud_sun_zero_work_enabled\":"<<((PirateGraphics::cloudSunZeroWorkUploadedObserved&&
            (PirateGraphics::cloudSunZeroWorkUploadedFlags&PirateGraphics::CloudSunZeroWorkFlag)!=0)?"true":"false")
        <<",\"cloud_sun_zero_work_observed\":"<<(PirateGraphics::cloudSunZeroWorkUploadedObserved?"true":"false")
        <<",\"cloud_sun_zero_work_flags\":"<<PirateGraphics::cloudSunZeroWorkUploadedFlags
        <<",\"wake_island_interaction_ignored\":"<<(ShipWakeRender::resources.frameDetails.islandInteractionIgnored?"true":"false")
        <<",\"wake_island_interaction_observed\":"<<(ShipWakeRender::resources.frameDetails.islandInteractionObserved?"true":"false")
        <<",\"wake_mrt_split_enabled\":"<<(ShipWakeRender::resources.frameDetails.mrtSplitEnabled?"true":"false")
        <<",\"wake_mrt_split_observed\":"<<(ShipWakeRender::resources.frameDetails.mrtSplitObserved?"true":"false")
       <<",\"weather_preset\":"<<g_game.debugWeatherPreset<<",\"weather_manual\":"<<(g_game.debugWeatherManual?"true":"false")
       <<",\"world_time_start\":"<<worldTimeStart<<",\"world_time_end\":"<<worldTimeEnd
       <<",\"game_clock_start\":"<<gameClockStart<<",\"game_clock_end\":"<<gameClockEnd
       <<",\"requested_warmup_seconds\":"<<request.warmup<<",\"recorder_warmup_seconds\":3"
       <<",\"background_flags_preserved\":true,\"normal_saves_allowed\":false,\"system_input_injected\":false}";
}
inline void CountCapturedFrames()
{
    // A partial or cancelled capture still contains real observations. Keep
    // their accounting independent of whether the route can pass validation.
    renderedFrames=presentedFrames=validGpuFrames=0;
    visualPresentedFrames=0;visualFirstSource=visualLastSource=0;nativeVisualCapture.validated=false;
    if(!startedLogger||!PerformanceLog::capture)return;
    for(const auto& frame:PerformanceLog::capture->frames){
        if(frame.cpuReady&&frame.cameraReady&&frame.submittedIndices>0)++renderedFrames;
        if(frame.presentObserved&&frame.presentResult==S_OK)++presentedFrames;
        if(frame.gpuFrame==PerformanceLog::GpuState::Valid)++validGpuFrames;
        // A sky/sea full-screen pass need not submit ordinary mesh indices.
        // Count only the SAME recorded frame with CPU, camera, Present and GPU evidence.
        if(request.nativeVisualCapture&&nativeVisualCapture.copied&&frame.source==nativeVisualCapture.source){
            nativeVisualCapture.cpuReady=frame.cpuReady;nativeVisualCapture.flags=frame.flags;
            nativeVisualCapture.interval=frame.interval;nativeVisualCapture.presentResult=frame.presentResult;
            nativeVisualCapture.gpu=frame.gpuFrame;
        }
        if(request.visualOnly&&(request.nativeVisualCapture?NativeVisualFrameEligible(frame):PerformanceLog::Eligible(frame))&&VisualPresentAccepted(frame)&&
           frame.gpuFrame==PerformanceLog::GpuState::Valid&&std::isfinite(frame.update)&&frame.update>=0&&
           std::isfinite(frame.render)&&frame.render>=0&&std::isfinite(frame.present)&&frame.present>=0&&
           std::isfinite(frame.projectionX)&&frame.projectionX>0&&std::isfinite(frame.projectionY)&&frame.projectionY>0&&
           std::isfinite(frame.forward.x)&&std::isfinite(frame.forward.y)&&std::isfinite(frame.forward.z)&&
           frame.eye.x==cloudEdgeVisual.eye.x&&frame.eye.y==cloudEdgeVisual.eye.y&&frame.eye.z==cloudEdgeVisual.eye.z){
            if(visualPresentedFrames==0)visualFirstSource=frame.source;
            ++visualPresentedFrames;visualLastSource=frame.source;
            if(request.nativeVisualCapture&&nativeVisualCapture.copied&&frame.source==nativeVisualCapture.source&&
               nativeVisualCapture.cameraApplied&&frame.gameClock==nativeVisualCapture.gameClock)
                nativeVisualCapture.validated=true;
        }
    }
}
inline void WriteResult()
{
    if(!trustedOutput)return;
    CountCapturedFrames();
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(12);
    out<<"{\n\"schema\":\"piratedx-performance-suite-result-v1\",\n\"run_id\":"<<Quote(request.run)
       <<",\n\"owner_token\":"<<Quote(request.owner)<<",\n\"scenario_id\":"<<Quote(request.scenario)
       <<",\n\"route_id\":"<<Quote(request.route)<<",\n\"measurement_mode\":"<<Quote(request.mode)
       <<",\n\"variant_id\":"<<Quote(request.variant)<<",\n\"condition_id\":"<<Quote(request.condition)
       <<",\n\"seed\":"<<request.seed<<",\n\"repeat\":"<<request.repeat
       <<",\n\"visual_only\":"<<((request.visualOnly||TowerCloudVisualAuditRequested())?"true":"false")
       <<",\n\"visual_diagnostic\":"<<Quote(TowerCloudVisualAuditRequested()?request.variant:request.visualDiagnostic)
       <<",\n\"visual_diagnostic_completed\":"<<(visualDiagnosticCompleted?"true":"false")
       <<",\n\"cloud_edge_visual\":{\"applied\":"<<(cloudEdgeVisual.observed?"true":"false")
       <<",\"cpu_camera_present_gpu_frames\":"<<visualPresentedFrames
       <<",\"first_source_frame\":"<<visualFirstSource<<",\"last_source_frame\":"<<visualLastSource
       <<",\"eye\":["<<cloudEdgeVisual.eye.x<<','<<cloudEdgeVisual.eye.y<<','<<cloudEdgeVisual.eye.z
       <<"],\"pitch_radians\":"<<cloudEdgeVisual.pitch<<",\"fov_degrees\":"<<cloudEdgeVisual.fov
       <<",\"near_clip\":"<<cloudEdgeVisual.nearClip<<",\"far_clip\":"<<cloudEdgeVisual.farClip
       <<",\"cloud_base\":"<<cloudEdgeVisual.cloudBase<<",\"cloud_thickness\":"<<cloudEdgeVisual.cloudThickness
       <<",\"cloud_support_upper_bound\":"<<cloudEdgeVisual.cloudUpper
       <<",\"ocean_radius\":"<<kWorldSeaMeshHalfSize<<",\"render_only\":true}"
       <<",\n\"status\":"<<Quote(cancelled?"cancelled":failure.empty()?"completed":"failed")
       <<",\n\"route_started\":"<<(routeStarted?"true":"false")<<",\n\"route_completed\":"<<(routeCompleted?"true":"false")
       <<",\n\"export_complete\":"<<(exportComplete?"true":"false")<<",\n\"frames_export_dir\":"<<Quote(exportComplete?PerformanceLog::exportPath:"")
       <<",\n\"executable_sha256\":"<<Quote(actualHash)
       <<",\n\"visual_capture_native\":"<<(request.nativeVisualCapture?"true":"false")
       <<",\n\"water_endpoint_probe\":"<<(request.waterEndpointProbe?"true":"false")
       <<",\n\"native_capture\":";WriteNativeCaptureJson(out);
    out<<",\n\"actual_conditions\":";Conditions(out);
    if(request.audit){out<<",\n\"audit_v1\":";Audit::Write(out);}
    uint64_t mrtGrouped=0,mrtFallback=0,mrtActual=0,mrtDuplicates=0;
    if(PerformanceLog::capture)for(const auto& frame:PerformanceLog::capture->frames){
        const auto& d=frame.wake.details;if(!d.observed)continue;
        mrtGrouped+=d.mrtGroupedMaps;mrtFallback+=d.mrtFallbackMaps;
        mrtActual+=d.mrtActualDrawInstances;mrtDuplicates+=d.mrtRadialDuplicateInstances;
    }
    out<<",\n\"route_observations\":{\"wake_mrt_grouped_maps\":"<<mrtGrouped
       <<",\"wake_mrt_fallback_maps\":"<<mrtFallback
       <<",\"wake_mrt_actual_draw_instances\":"<<mrtActual<<",\"wake_mrt_radial_duplicate_instances\":"<<mrtDuplicates
       <<",\"rendered_frames\":"<<renderedFrames<<",\"presented_frames\":"<<presentedFrames
       <<",\"valid_gpu_frames\":"<<validGpuFrames<<",\"maximum_movement_metres\":"<<maximumMovement
       <<",\"maximum_horizontal_movement_metres\":"<<maximumHorizontalMovement
       <<",\"naval_ammunition_consumed\":"<<std::max(0,initialAmmo-minimumAmmo)
       <<",\"player_cannon_ignitions\":"<<playerDischarges<<",\"enemy_cannon_ignitions\":"<<enemyDischarges
       <<",\"beam_releases\":"<<(PirateColossusTest::Beam::releaseId>=beamReleaseStart?PirateColossusTest::Beam::releaseId-beamReleaseStart:0)
       <<",\"beam_gpu_support_presented_releases\":"<<presentedBeamReleases.size()
       <<",\"flight_command_accepted\":"<<(flightRequested?"true":"false")
       <<",\"flight_observed\":"<<(flightObserved?"true":"false")<<",\"landing_observed\":"<<(landingObserved?"true":"false")<<"},\n\"actions\":[";
    for(size_t i=0;i<events.size();++i){if(i)out<<',';out<<"{\"seconds\":"<<events[i].seconds<<",\"action\":"<<Quote(events[i].name)<<",\"accepted\":"<<(events[i].accepted?"true":"false")<<'}';}
    out<<"],\n\"game_certified\":false,\n\"failure\":"<<(failure.empty()?"null":Quote(failure))<<"\n}\n";
    const auto text=out.str();const fs::path temporary=request.result.wstring()+L".writing";
    HANDLE handle=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(handle==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create suite result atomically");
    DWORD bytes=0;const bool wrote=WriteFile(handle,text.data(),static_cast<DWORD>(text.size()),&bytes,nullptr)&&bytes==text.size();
    const bool flushed=FlushFileBuffers(handle)!=0;CloseHandle(handle);
    if(!wrote||!flushed||!MoveFileExW(temporary.c_str(),request.result.c_str(),MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot publish suite result; existing files were preserved");
}
inline void Finish()
{
    ClearControls();stage=Stage::Done;exitCode=cancelled?2:failure.empty()?0:1;
    try{WriteResult();}catch(const std::exception& error){exitCode=1;WriteRuntimeDiagnostic("performance_suite_result_failed",error.what());}
    exitRequested=true;
}
inline void Stop(const char* reason,bool cancellation=false)
{
    if(stage==Stage::Inactive||stage==Stage::Done)return;
    if(failure.empty())failure=reason?reason:"Unspecified suite failure";
    cancelled=cancelled||cancellation;routeCompleted=false;visualDiagnosticCompleted=false;ClearControls();
    if(startedLogger&&PerformanceLog::Busy()){
        PerformanceLog::Stop(cancellation?"suite_cancelled":"suite_failed");stage=Stage::Draining;
    }else Finish();
}
inline bool VisualOvercast()
{return request.visualOnly&&request.condition=="cloud_edge_overcast";}
inline bool ConditionsMatch(bool requireUploaded=true)
{
    return SceneRenderWidth()==1920&&SceneRenderHeight()==1080&&g_game.debugOceanQuality==0&&
        !PirateGraphics::workbench.dx11VerticalSync&&PirateGraphics::dx11PresentSyncInterval==0&&
        g_game.debugTimeScale==1.0f&&!PirateGraphics::workbench.freezeDaylight&&
        !g_game.debugCloudDiagnosticFrozen&&g_game.worldSeed==request.seed&&
        !g_game.debugWeatherManual&&g_game.debugWeatherPreset==(VisualOvercast()?9:0)&&
        ((PirateGraphics::NaturalSeaSurfaceFlags(PirateGraphics::showcase)&PirateGraphics::FoamZeroWorkFlag)!=0)==
            (request.variant=="foam_zero_work_v1")&&
        PirateGraphics::cloudSunZeroWorkEnabled==(request.variant=="cloud_sun_zero_work_v1")&&
        ShipWakeRender::mrtSplitEnabled==(request.variant=="wake_mrt_split_v1")&&
        (!requireUploaded||(ShipWakeRender::resources.frameDetails.mrtSplitObserved&&
            ShipWakeRender::resources.frameDetails.mrtSplitEnabled==(request.variant=="wake_mrt_split_v1")))&&
        (!requireUploaded||(ShipWakeRender::resources.frameDetails.islandInteractionObserved&&
            ShipWakeRender::resources.frameDetails.islandInteractionIgnored))&&
        (!requireUploaded||(PirateGraphics::cloudSunZeroWorkUploadedObserved&&
        ((PirateGraphics::cloudSunZeroWorkUploadedFlags&PirateGraphics::CloudSunZeroWorkFlag)!=0)==
            (request.variant=="cloud_sun_zero_work_v1")));
}
inline std::string LiveScenarioState()
{
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<"flow="<<static_cast<int>(g_game.flow)<<" scene="<<static_cast<int>(g_game.scene)
       <<" mode="<<static_cast<int>(g_game.mode)<<" pause="<<g_game.pauseMenuOpen
       <<" player_health="<<g_game.playerHealth<<" ship_hull="<<g_game.ship.hull
       <<" naval_active="<<g_navalTestActive<<" naval_finished="<<g_navalTestFinished
       <<" naval_stage="<<static_cast<int>(g_navalTestStage)
       <<" battle_phase="<<static_cast<int>(g_game.shipBattlePhase)
       <<" colossus_owns_player="<<PirateColossusTest::OwnsPlayer();
    return out.str();
}
inline void PollCancel()
{
    if(lastCancelPoll!=Clock::time_point{}&&Seconds(lastCancelPoll)<.2)return;lastCancelPoll=Clock::now();
    std::error_code ec;if(!fs::exists(request.cancel,ec))return;
    try{const auto text=Read(request.cancel);auto f=Reader{text}.Parse();
        const auto schema=Str(f,"schema"),run=Str(f,"run_id"),owner=Str(f,"owner_token");
        // Unrelated or malformed requests never control this process.
        if(schema!="piratedx-performance-suite-cancel-v1"||run!=request.run||owner!=request.owner)return;
        Str(f,"requested_utc");Str(f,"reason");if(!f.empty())return;Stop("Cancelled by the owning runner",true);
    }catch(const std::exception&){}
}
inline int Ammo(){return g_game.ship.roundShot+g_game.ship.chainShot+g_game.ship.grapeShot;}
inline void BeginCapture()
{
    if(!ConditionsMatch()){Stop("Actual game conditions differ from requested High/1080p/weather-time settings");return;}
    if(VisualOvercast()&&(g_game.debugWeatherPresetTransitionAlpha!=1.0f||g_game.debugWeatherPresetWeights[9]!=1.0f)){
        Stop("The ordinary overcast preset transition did not settle before visual recording");return;}
    std::snprintf(PerformanceLog::captureLabel,sizeof(PerformanceLog::captureLabel),"suite_%s_%s",request.scenario.c_str(),request.mode.c_str());
    PerformanceLog::Start();
    if(PerformanceLog::phase!=PerformanceLog::Phase::Warmup||!PerformanceLog::capture){Stop("Performance recording could not start");return;}
    startedLogger=true;PerformanceLog::capture->root=request.output;PerformanceLog::capture->requestedSeconds=request.measurement;
    // Keep the recorder's own three-second warmup. It establishes real
    // previousEnd boundaries, so even the first recorded CPU interval exists.
    // Route state is captured only once recording actually begins below.
    stage=Stage::Capturing;
}
inline void InitializeRequestedSettings()
{
    // Deferred launch restores gameplay defaults. Apply the explicit request
    // once AFTER that transaction, before real warmup; later frames only
    // verify these values and fail on changes instead of forcing them back.
    g_game.debugOceanQuality=0;PirateGraphics::workbench.dx11VerticalSync=false;PirateGraphics::dx11PresentSyncInterval=0;
    g_game.debugTimeScale=1;PirateGraphics::workbench.freezeDaylight=false;
    PirateGraphics::foamZeroWorkEnabled=request.variant=="foam_zero_work_v1";
    PirateGraphics::cloudSunZeroWorkEnabled=request.variant=="cloud_sun_zero_work_v1";
    ShipWakeRender::mrtSplitEnabled=request.variant=="wake_mrt_split_v1";
}
inline void InitializeNaturalConditions()
{
    // One authored initial condition, before warmup. This is never a per-frame
    // clock/weather override: the complete natural weather and daylight update
    // continues throughout warmup, measurement and export draining.
    g_game.gameTimeSeconds=12.0f*3600.0f;
    g_game.debugWeatherManual=false;g_game.debugWeatherPreset=0;
    g_game.debugWeatherPresetWeights.fill(0.0f);g_game.debugWeatherPresetWeights[0]=1.0f;
    g_game.debugWeatherPresetTransitionSource=g_game.debugWeatherPresetWeights;
    g_game.debugWeatherPresetTransitionAlpha=1.0f;g_game.weatherFieldForceImmediate=true;
    RebuildWeatherField();g_game.targetWeatherBlend=TargetWeatherBlobBlend();g_game.currentWeatherBlend=g_game.targetWeatherBlend;
    g_game.windDirection=OceanWindDirection(GameClockSeconds());g_game.windStrength=Clamp01(g_game.currentWeatherBlend.wind);
    ++g_game.weatherRevision;InvalidateOriginalFftOcean();
}
inline std::string NavalShotState()
{
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(5);
    const int target=ShipBattleEnemyIndexForSide(g_game.selectedBroadsideSide);
    out<<"phase="<<static_cast<int>(g_game.shipBattlePhase)<<" side="<<static_cast<int>(g_game.selectedBroadsideSide)
       <<" ready="<<NavalReadyCannonCount(BroadsideSide::Port)<<','<<NavalReadyCannonCount(BroadsideSide::Starboard)
       <<" staffed="<<NavalStaffedCannonCount(BroadsideSide::Port)<<','<<NavalStaffedCannonCount(BroadsideSide::Starboard)
       <<" gunners="<<ActiveCannonCrewCount(g_game.selectedBroadsideSide)
       <<" ammo="<<static_cast<int>(g_game.selectedCannonAmmo)<<':'<<CannonAmmoStock(g_game.selectedCannonAmmo)
       <<" doctrine="<<static_cast<int>(g_game.fireDoctrine)<<" intent="<<static_cast<int>(g_navalCommand.intent)
       <<" focus="<<g_navalCommand.focusTarget<<" connection="<<static_cast<int>(g_navalConnection.phase)
       <<':'<<g_navalConnection.enemy<<" target="<<target<<" auto_target="<<SelectShipBattleAutoCannonTarget();
    if(const auto* enemy=ActiveShipBattleEnemy(target,g_game)){
        const float distance=ShipBattleEnemyDistance(*enemy);
        out<<" target_side="<<static_cast<int>(enemy->side)<<" distance="<<distance
           <<" alignment="<<std::abs(enemy->position.x)/std::max(.001f,distance)<<" approach="<<enemy->approach
           <<" connection_fire_block="<<NavalConnectionSuppressesFire(target)<<" friendly_aboard="<<NavalFriendlyAboardEnemy(target);
    }
    for(int i=0;i<std::min(6,ActiveCrewCount());++i){
        const auto& task=g_navalCrewTasks[static_cast<size_t>(i)];const auto* unit=NavalCrewActor(i);
        out<<" crew"<<i<<"={state:"<<static_cast<int>(task.state)<<",station:"<<task.stationId
           <<",work:"<<task.workSeconds<<",path:"<<task.path.size()<<",repair:"<<task.repairSpot<<",lines:"<<task.boarding;
        if(unit)out<<",alive:"<<unit->alive<<",health:"<<unit->health<<",owns:"<<NavalCrewOwnsMovement(*unit)
                   <<",distance:"<<Length2D(unit->navalDeckLocal,task.target)<<",dy:"<<unit->navalDeckLocal.y-task.target.y;
        else out<<",actor:missing";
        out<<'}';
    }
    return out.str();
}
struct AuditCloudSupport {uint64_t source=0;float eyeY=0,upper=0;};
inline std::vector<AuditCloudSupport> auditCloudSupport;
inline void RunRoute()
{
    if(PerformanceLog::phase!=PerformanceLog::Phase::Recording)return;
    if(!routeStarted){
        worldTimeStart=g_game.timeSeconds;gameClockStart=GameClockSeconds();
        initialAmmo=minimumAmmo=Ammo();beamReleaseStart=PirateColossusTest::Beam::releaseId;
        positionStart=request.scenario=="naval"?g_game.shipPosition:PirateColossusTest::Model::root;
        routeStarted=true;EventAt("measurement_begin",true);
    }
    const double t=RouteSeconds(),duration=request.measurement;
    if(request.scenario=="naval"){
        // Real helm commands, not a position/yaw trajectory override. The
        // normal crews, enemy AI, projectiles, damage and wave history run.
        throttle=t<duration*.70?1.0f:0.0f;
        rudder=t>duration*.24&&t<duration*.38?.28f:t>duration*.46&&t<duration*.60?-.28f:0.0f;
        keys['W']=throttle>0;keys['D']=rudder>0;keys['A']=rudder<0;
        const double first=duration>=90?26.0:duration>=60?20.0:4.0;
        const double second=duration>=90?46.0:duration>=60?33.0:12.0;
        for(unsigned shot=0;shot<2;++shot)if(!(actionMask&(1u<<shot))&&t>=(shot?second:first)){
            actionMask|=1u<<shot;const int before=Ammo();const std::string beforeState=NavalShotState();
            FireShipBattleCannon();const bool accepted=Ammo()<before;EventAt("naval_broadside_command",accepted);
            // Exactly two bounded command receipts, never per-frame logging.
            WriteRuntimeDiagnostic("suite_naval_broadside","t="+std::to_string(t)+" accepted="+std::to_string(accepted)+
                " before={"+beforeState+"} after={"+NavalShotState()+"}");
        }
        minimumAmmo=std::min(minimumAmmo,Ammo());
    }else{
        auto& held=PirateColossusTest::Control::held;held.fill(false);
        held[0]=t<duration*.65;held[3]=t>=duration*.22&&t<duration*.29;
        held[2]=t>=duration*.38&&t<duration*.45;
        const double first=duration>=90?24.0:duration>=60?18.0:2.0;
        const double second=duration>=90?44.0:duration>=60?31.0:9.0;
        for(unsigned shot=0;shot<2;++shot){const double start=shot?second:first;const unsigned beginBit=1u<<(shot*3),fireBit=beginBit<<1,releaseBit=beginBit<<2;
            const bool available=PirateColossusTest::Beam::phase==PirateColossusTest::Beam::Phase::Idle||PirateColossusTest::Beam::phase==PirateColossusTest::Beam::Phase::Recovery;
            if(!(actionMask&beginBit)&&t>=start&&available&&(shot==0||(actionMask&4u))){actionMask|=beginBit;PirateColossusTest::Beam::Begin();EventAt("beam_charge",PirateColossusTest::Beam::phase==PirateColossusTest::Beam::Phase::Charging);}
            // Slow simulation never turns a requested full charge into a
            // weaker effect merely to meet a wall-clock performance deadline.
            if((actionMask&beginBit)&&!(actionMask&fireBit)&&PirateColossusTest::Beam::phase==PirateColossusTest::Beam::Phase::Charging&&PirateColossusTest::Beam::elapsed>=PirateColossusTest::Beam::ChargeDuration){actionMask|=fireBit;
                PirateColossusTest::Beam::Fire(PirateColossusTest::Model::world[static_cast<size_t>(PirateColossusTest::Model::Part::Head)]);
                EventAt("beam_fire_command",PirateColossusTest::Beam::fireQueued);}
            if((actionMask&fireBit)&&!(actionMask&releaseBit)){actionMask|=releaseBit;PirateColossusTest::Beam::Release();EventAt("beam_release_input",true);}
        }
        if(request.route!="audit_colossus_water_v1"&&!(actionMask&64u)&&t>=duration*.57&&PirateColossusTest::Beam::releaseId>=beamReleaseStart+2){actionMask|=64u;PirateColossusTest::Control::RequestFlight();
            flightRequested=PirateColossusTest::Control::flight==PirateColossusTest::Control::FlightState::Preparing;
            EventAt("flight_command",flightRequested);}
        held[4]=(actionMask&64u)&&t<duration*.57+2.0;
        if(flightRequested&&PirateColossusTest::Control::InAir())flightObserved=true;
        if(flightObserved&&!PirateColossusTest::Control::InAir()&&PirateColossusTest::Control::onSupport)landingObserved=true;
    }
    const auto p=request.scenario=="naval"?g_game.shipPosition:PirateColossusTest::Model::root;
    const float dx=p.x-positionStart.x,dy=p.y-positionStart.y,dz=p.z-positionStart.z;
    maximumMovement=std::max(maximumMovement,std::sqrt(dx*dx+dy*dy+dz*dz));
    maximumHorizontalMovement=std::max(maximumHorizontalMovement,std::sqrt(dx*dx+dz*dz));
    worldTimeEnd=g_game.timeSeconds;gameClockEnd=GameClockSeconds();
}
inline void ObservePresentedActions()
{
    if(!routeStarted||!PerformanceLog::capture||PerformanceLog::capture->frames.empty())return;
    const auto& frame=PerformanceLog::capture->frames.back();
    if(frame.source==lastObservedFrame||!frame.cpuReady)return;lastObservedFrame=frame.source;
    if(!frame.presentObserved||frame.presentResult!=S_OK||!frame.cameraReady||frame.submittedIndices==0)return;
    if(request.scenario=="naval"){
        // These records are created only after a real projectile's muzzle,
        // velocity and cannonLaunched have been committed. A UI request or
        // ammunition decrement alone cannot fabricate an ignition here.
        for(const auto& discharge:g_game.navalCannonDischarges){
            if(discharge.started<worldTimeStart||!std::isfinite(discharge.started))continue;
            if(!observedDischarges.emplace(discharge.owner,discharge.gun,discharge.started).second)continue;
            if(discharge.owner<0){++playerDischarges;EventAt("player_cannon_ignited",true);}
            else {++enemyDischarges;EventAt("enemy_cannon_ignited",true);}
        }
    }else{
        // Frame carries the CURRENT beam support that was actually uploaded
        // to D3D11, not just a queued Fire input. Simulation does not advance
        // inside Render, so this releaseId/path belongs to that same frame.
        // Requiring both support and successful Present rejects DiscardStep,
        // invalid paths and a release that never reached a presented frame.
        if(frame.leviathanOwnsPlayer&&frame.beamCloudObserved&&frame.beamCloudIntensity>0&&frame.beamCloudRadius>0&&
            PirateColossusTest::Beam::pathValid&&PirateColossusTest::Beam::pulseResolved&&
            PirateColossusTest::Beam::releaseId>beamReleaseStart&&
            presentedBeamReleases.insert(PirateColossusTest::Beam::releaseId).second)
            EventAt("beam_gpu_support_presented",true);
    }
}
inline void ValidateRoute()
{
    CountCapturedFrames();
    if(!failure.empty())return;
    if(request.audit){Audit::Validate();return;}
    if(!PerformanceLog::capture||!PerformanceLog::capture->durationComplete){failure="Capture ended before its requested duration";return;}
    if(request.visualOnly){
        routeCompleted=false;
        if(!cloudEdgeVisual.observed||visualPresentedFrames<2||visualFirstSource>=visualLastSource||
           !routeStarted||worldTimeEnd<=worldTimeStart){
            failure="Visual diagnostic lacks an applied camera, advancing world or same-frame CPU/camera/Present/GPU evidence";return;
        }
        if(request.nativeVisualCapture&&!nativeVisualCapture.validated){
            failure="Native visual capture lacks its same-frame CPU/camera/Present/GPU readback evidence";return;
        }
        visualDiagnosticCompleted=true;
        return; // A completed visual observation is never a completed naval performance route.
    }
    if(renderedFrames<2||presentedFrames<2||validGpuFrames==0){failure="Real D3D11 render, successful Present or resolved GPU timing was not observed";return;}
    for(const auto& frame:PerformanceLog::capture->frames){
        if(!frame.cpuReady||!frame.presentObserved||frame.presentResult!=S_OK)continue;
        const auto& wet=frame.wake.details;
        if(!wet.mrtSplitObserved||wet.mrtSplitEnabled!=(request.variant=="wake_mrt_split_v1")||
            (wet.observed&&(wet.mrtActualDrawInstances!=wet.mrtWaveInstances+wet.mrtSurfaceInstances+wet.mrtBaselineInstances||
                wet.mrtActualDrawInstances!=frame.wake.submittedInstances||
                wet.mrtActualDrawInstances!=wet.nearSubmitted+wet.farSubmitted+wet.swimmerSubmitted+wet.mrtRadialDuplicateInstances||
                (!wet.mrtSplitEnabled&&(wet.mrtGroupedMaps||wet.mrtFallbackMaps||wet.mrtRadialDuplicateInstances))))){
            failure="Actual wake MRT selection or submission accounting did not match the requested variant";return;}
        if(!wet.islandInteractionObserved||!wet.islandInteractionIgnored){
            failure="Actual wake island-interaction policy was not observed";return;}
        if(!frame.cloudSunZeroWorkObserved||frame.cloudSunZeroWorkConflict||
            ((frame.cloudSunZeroWorkFlags&PirateGraphics::CloudSunZeroWorkFlag)!=0)!=(request.variant=="cloud_sun_zero_work_v1")){
            failure="Actual uploaded cloud candidate flag was missing, inconsistent or different from the requested variant";return;}
    }
    if(worldTimeEnd<=worldTimeStart||gameClockEnd<=gameClockStart||maximumHorizontalMovement<.25f){failure="World time or actual horizontal route movement did not advance";return;}
    if(request.scenario=="naval"&&(initialAmmo-minimumAmmo<=0||playerDischarges==0)){failure="Naval route did not observe both real player ammunition consumption and cannon ignition";return;}
    if(request.scenario=="colossus"&&(presentedBeamReleases.size()<2||!flightRequested||!flightObserved||!landingObserved)){
        failure="Colossus route did not observe two real beam GPU-support presentations and an accepted flight/landing";return;}
    routeCompleted=true;
}
}

inline bool Active(){return Detail::stage!=Detail::Stage::Inactive;}
inline bool CloudPathProbeRequested(){return Detail::request.audit&&Detail::request.variant=="cloud_path_observe_v1";}
inline bool CloudMetadataProbeRequested(){return Detail::request.audit&&Detail::request.variant=="cloud_metadata_observe_v1";}
inline bool CloudCameraProbeRequested(){return Detail::request.audit&&Detail::request.variant=="cloud_camera_density_v1";}
inline bool CloudCameraProbeCapturing(){
    if(!CloudCameraProbeRequested()||Detail::stage!=Detail::Stage::Capturing)return false;
    const double t=Detail::RouteSeconds();return t>=6.0&&t<=75.0;
}
inline double CloudCameraProbeSeconds(){return Detail::RouteSeconds();}
inline bool CloudDryCheckRequested(){return Detail::request.audit&&Detail::request.variant=="cloud_dry_zero_check_v1";}
inline bool CloudDryHighRoute(){return Detail::request.route=="audit_sky_cloud_v1";}
inline bool CloudDryCheckCapturing(){
    if(!CloudDryCheckRequested()||Detail::stage!=Detail::Stage::Capturing)return false;
    const double t=Detail::RouteSeconds();return t>=(CloudDryHighRoute()?6.0:20.0)&&t<=75.0;
}
inline bool CloudMetadataProbeCapturing(){
    if(!CloudMetadataProbeRequested()||Detail::stage!=Detail::Stage::Capturing)return false;
    const double t=Detail::RouteSeconds();return t>=30.0&&t<=75.0;
}
inline bool CloudPathProbeCapturing(){
    if(!CloudPathProbeRequested()||Detail::stage!=Detail::Stage::Capturing)return false;
    const double t=Detail::RouteSeconds();
    return Detail::request.route!="audit_sky_cloud_v1"||(t>=30.0&&t<=75.0);
}
// The launch mode is immutable before any shader worker starts. Do not read
// mutable stage here: a worker may check the cache-only policy while the main
// thread handles cancellation. Quiet identity also survives failure/shutdown.
inline bool QuietBackground(){return Detail::request.mode=="quiet_aabb_v1";}
inline bool BackgroundDiagnostic(){return Active()&&(Detail::request.mode=="background_diagnostic"||QuietBackground());}
inline bool WaterEndpointProbe(){return Active()&&Detail::request.waterEndpointProbe;}
inline void ObserveWaterEndpointProbeSubmission(float ready)
{
    if(!WaterEndpointProbe() && !TowerCloudVisualAuditRequested())return;
    ++Detail::endpointProbeDrawsThisFrame;
    Detail::endpointProbeReadyThisFrame=Detail::endpointProbeReadyThisFrame&&ready==2.0f;
}
inline void ObserveWaterEndpointProbePalette(bool water,const DirectX::XMFLOAT4& sky0,const DirectX::XMFLOAT4& sky1,
    const DirectX::XMFLOAT4& sky2,const DirectX::XMFLOAT4& sky3,const DirectX::XMFLOAT4& sunMoon,const DirectX::XMFLOAT4& sunReady)
{
    using namespace Detail;if(!WaterEndpointProbe())return;
    auto& palette=water?endpointWaterPalette:endpointPostPalette;palette={{sky0,sky1,sky2,sky3,sunMoon,sunReady}};
    (water?endpointWaterPaletteObserved:endpointPostPaletteObserved)=true;
}
#include "pirate_cloud_tower_views.h"

inline bool TowerCloudVisualAuditRequested()
{ return Detail::request.audit && TowerViews::IsVariant(Detail::request.variant); }

inline bool TowerSeaProbeRequested()
{
    return TowerViews::Showing() && (TowerViews::Probe()||TowerViews::Surface()) && !TowerViews::copied &&
        TowerViews::settled+1>=TowerViews::SettleFrames();
}
inline char TowerSurfaceReview(char requested)
{
    if(TowerViews::Showing() && TowerViews::Surface())return TowerViews::index==0?'0':TowerViews::index==1?'1':'2';
    return requested;
}
inline bool CanLoadTowerReviewCache()
{ return Detail::request.mode.empty() || TowerCloudVisualAuditRequested(); }

inline bool ApplyCloudEdgeVisualCamera(DirectX::XMMATRIX& view,DirectX::XMMATRIX& projection,DirectX::XMFLOAT3& eye)
{
    using namespace Detail;using namespace DirectX;
    cloudEdgeVisual.appliedThisFrame=false;
    endpointProbeDrawsThisFrame=0;endpointProbeReadyThisFrame=true;
    endpointWaterPaletteObserved=endpointPostPaletteObserved=false;
    if(TowerViews::Camera(view,projection,eye))return true;
    if(!Active()||!request.visualOnly||g_game.scene!=SceneKind::WorldMap||g_game.flow!=GameFlow::Playing||
       (stage!=Stage::Warming&&stage!=Stage::Capturing&&stage!=Stage::Draining))return false;
    XMFLOAT4X4 p{};XMStoreFloat4x4(&p,projection);
    if(!std::isfinite(p._11)||!std::isfinite(p._22)||!std::isfinite(p._33)||!std::isfinite(p._43)||
       p._11<=0||p._22<=0||p._33<=1||p._43>=0)throw std::runtime_error("Invalid cloud-edge visual projection");
    auto& visual=cloudEdgeVisual;
    if(!visual.initialized){
        const float upper=ConservativeCloudUpper(g_renderVolumetricCloudParams1);
        if(!std::isfinite(upper)||!std::isfinite(g_game.shipPosition.x)||!std::isfinite(g_game.shipPosition.z))
            throw std::runtime_error("Invalid cloud-edge visual anchor");
        visual.eye={g_game.shipPosition.x,std::max(1400.0f,upper+250.0f),g_game.shipPosition.z};
        XMFLOAT3 forward{};XMStoreFloat3(&forward,XMMatrixInverse(nullptr,view).r[2]);
        const float horizontal=std::hypot(forward.x,forward.z);
        if(!std::isfinite(horizontal)||horizontal<.001f)throw std::runtime_error("Invalid cloud-edge visual heading");
        const float radius=kWorldSeaMeshHalfSize;
        const float beyond=std::max(radius-70.0f,0.0f);
        const float edgeY=-beyond*beyond/(2.0f*16000.0f)-.27f;
        visual.pitch=std::atan2(edgeY-visual.eye.y,radius);
        const float cp=std::cos(visual.pitch);
        visual.direction={forward.x/horizontal*cp,std::sin(visual.pitch),forward.z/horizontal*cp};
        visual.farClip=std::max(3600.0f,std::hypot(radius,visual.eye.y-edgeY)+600.0f);
        visual.initialized=true;
    }
    visual.fov=XMConvertToDegrees(2.0f*std::atan(1.0f/p._22));
    visual.nearClip=-p._43/p._33;
    const float farClip=std::max(visual.farClip,-p._43/(p._33-1.0f));
    eye=visual.eye;
    view=XMMatrixLookToLH(XMLoadFloat3(&eye),XMLoadFloat3(&visual.direction),XMVectorSet(0,1,0,0));
    // Preserve the exact FOV/aspect coefficients; only extend the depth range.
    p._33=farClip/(farClip-visual.nearClip);p._43=-visual.nearClip*p._33;
    projection=XMLoadFloat4x4(&p);
    visual.farClip=farClip;
    visual.appliedThisFrame=true;
    return true;
}
inline void ObserveCloudEdgeVisualCamera(const DirectX::XMFLOAT4& eyeTime,const DirectX::XMFLOAT4& cloudLayer,const DirectX::XMMATRIX& projection)
{
    using namespace Detail;
    TowerViews::Observe(eyeTime);
    if(Active()&&request.audit&&request.scenario=="sky_ravager"&&
       PerformanceLog::phase==PerformanceLog::Phase::Recording&&
       PerformanceLog::activeRow!=PerformanceLog::kNoRow&&PerformanceLog::capture){
        const auto source=PerformanceLog::capture->frames[PerformanceLog::activeRow].source;
        if((auditCloudSupport.empty()||auditCloudSupport.back().source!=source)&&auditCloudSupport.size()<36000)
            auditCloudSupport.push_back({source,eyeTime.y,ConservativeCloudUpper(cloudLayer)});
    }
    if(!Active()||!request.visualOnly||!cloudEdgeVisual.appliedThisFrame)return;
    auto& visual=cloudEdgeVisual;const float upper=ConservativeCloudUpper(cloudLayer);
    if(!std::isfinite(upper)||!std::isfinite(cloudLayer.x)||!std::isfinite(cloudLayer.y)||
       eyeTime.x!=visual.eye.x||eyeTime.y!=visual.eye.y||eyeTime.z!=visual.eye.z||visual.eye.y<=upper)
        throw std::runtime_error("Cloud-edge visual camera did not reach the uploaded constants above cloud support");
    DirectX::XMFLOAT4X4 actualProjection{};DirectX::XMStoreFloat4x4(&actualProjection,projection);
    if(!std::isfinite(actualProjection._33)||!std::isfinite(actualProjection._43)||
       actualProjection._33<=1||actualProjection._43>=0)
        throw std::runtime_error("Invalid final cloud-edge visual projection");
    visual.nearClip=-actualProjection._43/actualProjection._33;
    visual.farClip=-actualProjection._43/(actualProjection._33-1.0f);
    visual.cloudBase=cloudLayer.x;visual.cloudThickness=cloudLayer.y;visual.cloudUpper=upper;
    if(PerformanceLog::activeRow!=PerformanceLog::kNoRow&&PerformanceLog::capture)
        visual.observedSourceFrame=PerformanceLog::capture->frames[PerformanceLog::activeRow].source;
    if(!visual.observed){
        std::ostringstream text;text.imbue(std::locale::classic());text<<std::setprecision(9)
            <<"visual_only=1 render_only=1 eye="<<visual.eye.x<<','<<visual.eye.y<<','<<visual.eye.z
            <<" pitch="<<visual.pitch<<" fov="<<visual.fov<<" near="<<visual.nearClip<<" far="<<visual.farClip
            <<" cloud_base="<<visual.cloudBase<<" cloud_thickness="<<visual.cloudThickness
            <<" conservative_cloud_upper="<<visual.cloudUpper<<" ocean_radius="<<kWorldSeaMeshHalfSize;
        WriteRuntimeDiagnostic("cloud_edge_visual_camera",text.str());visual.observed=true;
    }
}
inline void CaptureNativeVisualBeforePresent()
{
    using namespace Detail;
    if(!Active()||!request.nativeVisualCapture||stage!=Stage::Capturing||
       PerformanceLog::phase!=PerformanceLog::Phase::Recording||nativeVisualCapture.attempted||
       !PerformanceLog::capture||PerformanceLog::activeRow==PerformanceLog::kNoRow)return;
    const auto& frame=PerformanceLog::capture->frames[PerformanceLog::activeRow];
    // Exactly one native frame, at the first queried render after 10 seconds.
    // No desktop readback, focus request, simulated input or retry screenshot.
    if(frame.elapsed<10.0||frame.gpuFrame!=PerformanceLog::GpuState::Pending)return;
    auto& n=nativeVisualCapture;n.attempted=true;n.source=frame.source;n.elapsed=frame.elapsed;n.gameClock=frame.gameClock;
    n.endpointWaterPaletteObserved=endpointWaterPaletteObserved;n.endpointPostPaletteObserved=endpointPostPaletteObserved;
    n.endpointWaterPalette=endpointWaterPalette;n.endpointPostPalette=endpointPostPalette;
    n.endpointProbeDraws=endpointProbeDrawsThisFrame;
    n.endpointProbeReady=endpointProbeDrawsThisFrame>0&&endpointProbeReadyThisFrame;
    n.eye=frame.eye;n.nearClip=cloudEdgeVisual.nearClip;n.farClip=cloudEdgeVisual.farClip;
    n.fov=cloudEdgeVisual.fov;n.cloudUpper=cloudEdgeVisual.cloudUpper;
    n.cameraApplied=cloudEdgeVisual.appliedThisFrame&&cloudEdgeVisual.observedSourceFrame==frame.source&&frame.cameraReady&&
        frame.eye.x==cloudEdgeVisual.eye.x&&frame.eye.y==cloudEdgeVisual.eye.y&&frame.eye.z==cloudEdgeVisual.eye.z;
    try {
        if(!n.cameraApplied)throw std::runtime_error("Native visual readback has no same-frame uploaded camera");
        Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer,staging;
        HRESULT hr=g_renderer.swapChain->GetBuffer(0,IID_PPV_ARGS(&backBuffer));
        if(FAILED(hr))throw std::runtime_error("Native visual backbuffer unavailable");
        D3D11_TEXTURE2D_DESC desc{};backBuffer->GetDesc(&desc);
        n.width=desc.Width;n.height=desc.Height;n.format=static_cast<UINT>(desc.Format);
        RECT client{};if(!GetClientRect(g_renderer.hwnd,&client)||client.right<=0||client.bottom<=0)
            throw std::runtime_error("Native visual physical client extent unavailable");
        n.clientWidth=static_cast<UINT>(client.right);n.clientHeight=static_cast<UINT>(client.bottom);
        const bool rgba=desc.Format==DXGI_FORMAT_R8G8B8A8_UNORM;
        const bool bgra=desc.Format==DXGI_FORMAT_B8G8R8A8_UNORM;
        if((!rgba&&!bgra)||!desc.Width||!desc.Height||desc.Width>8192||desc.Height>8192||
           desc.SampleDesc.Count!=1||desc.ArraySize!=1||desc.MipLevels!=1||
           n.width!=n.clientWidth||n.height!=n.clientHeight)
            throw std::runtime_error("Unsupported or resizing native visual backbuffer");
        desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
        hr=g_renderer.device->CreateTexture2D(&desc,nullptr,&staging);
        if(FAILED(hr))throw std::runtime_error("Native visual staging allocation failed");
        g_renderer.context->CopyResource(staging.Get(),backBuffer.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};hr=g_renderer.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped);
        if(FAILED(hr))throw std::runtime_error("Native visual GPU readback failed");
        struct Unmap {ID3D11DeviceContext* context;ID3D11Texture2D* texture;~Unmap(){context->Unmap(texture,0);}} unmap{g_renderer.context.Get(),staging.Get()};
        if(!mapped.pData||mapped.RowPitch<n.width*4u)throw std::runtime_error("Native visual readback row pitch invalid");
        static_assert(sizeof(BITMAPFILEHEADER)==14&&sizeof(BITMAPINFOHEADER)==40,"Native BMP header layout changed");
        const DWORD pixelBytes=n.width*n.height*4u,totalBytes=54u+pixelBytes;
        std::vector<unsigned char> bytes(totalBytes,0);
        BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfSize=totalBytes;file.bfOffBits=54;
        BITMAPINFOHEADER info{};info.biSize=40;info.biWidth=static_cast<LONG>(n.width);info.biHeight=-static_cast<LONG>(n.height);
        info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;info.biSizeImage=pixelBytes;
        std::memcpy(bytes.data(),&file,sizeof(file));std::memcpy(bytes.data()+14,&info,sizeof(info));
        for(UINT y=0;y<n.height;++y){const auto* src=static_cast<const unsigned char*>(mapped.pData)+size_t(y)*mapped.RowPitch;
            auto* dst=bytes.data()+54+size_t(y)*n.width*4;
            for(UINT x=0;x<n.width;++x){dst[4*x]=src[4*x+(rgba?2:0)];dst[4*x+1]=src[4*x+1];
                dst[4*x+2]=src[4*x+(rgba?0:2)];dst[4*x+3]=255;}}
        const fs::path path=request.output/L"cloud_edge_native.bmp",temporary=request.output/L"cloud_edge_native.bmp.writing";
        HANDLE fileHandle=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(fileHandle==INVALID_HANDLE_VALUE)throw std::runtime_error("Native visual output already exists or is unavailable");
        DWORD written=0;const bool wrote=WriteFile(fileHandle,bytes.data(),totalBytes,&written,nullptr)&&written==totalBytes;
        const bool flushed=FlushFileBuffers(fileHandle)!=0;CloseHandle(fileHandle);
        if(!wrote||!flushed||!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Native visual output could not be published; existing files preserved");
        n.bmpHash=PerformanceLog::ExeSha256(path);n.copied=true;
        WriteRuntimeDiagnostic("cloud_edge_native_capture","source_frame="+std::to_string(n.source)+
            " elapsed="+std::to_string(n.elapsed)+" pixels="+std::to_string(n.width)+"x"+std::to_string(n.height)+
            " before_present=1 includes_ui=1 visual_only=1");
    }catch(const std::exception& error){n.error=error.what();throw;}
}
inline bool OwnsGameplayInput(){return Active()&&!Detail::exitRequested;}
inline bool KeyDown(int key){return OwnsGameplayInput()&&key>=0&&key<int(Detail::keys.size())&&Detail::keys[static_cast<size_t>(key)];}
inline void ApplyHelm(float& throttle,float& rudder)
{
    // Boarding audit issues the normal captain's order and leaves the actual
    // director's helm output intact; zero test keys must not erase its approach.
    if(OwnsGameplayInput()&&Detail::request.audit&&Detail::request.route=="audit_boarding_v1")return;
    if(OwnsGameplayInput()&&(Detail::request.scenario=="naval"||QuietBackground()||
        (Detail::request.audit&&Detail::request.scenario=="sailing"))){
        // Ownership replaces the physical input source, never the game's
        // existing modal, captain-at-helm or diagnostic exclusion decisions.
        const bool allowed=HelmInputBlockReason()==nullptr;
        throttle=allowed?Detail::throttle:0.0f;rudder=allowed?Detail::rudder:0.0f;
    }
}
inline bool ExitRequested(){return Detail::exitRequested;}
inline int ExitCode(){return Detail::exitCode;}
inline void Fail(const char* reason) noexcept
{
    try{
        Detail::Stop(reason);
        // This API is also called from the outer application exception handler,
        // where another render-loop iteration cannot be assumed. Preserve the
        // partial capture; unresolved GPU queries remain explicitly unresolved.
        if(Detail::stage!=Detail::Stage::Done&&Detail::startedLogger){
            PerformanceLog::Shutdown();
            if(PerformanceLog::phase==PerformanceLog::Phase::Ready){const auto path=Detail::CheckedPath(PerformanceLog::exportPath);
                Detail::exportComplete=Detail::Inside(path,Detail::request.output)&&Detail::fs::is_directory(path);}
            Detail::Finish();
        }
    }catch(...){Detail::exitCode=1;Detail::exitRequested=true;}
}
inline void Cancel() noexcept
{try{Detail::Stop("Cancellation requested by the game window",true);}catch(...){Detail::exitCode=2;Detail::exitRequested=true;}}

#include "pirate_quiet_aabb.h"
#include "pirate_performance_audit.h"

inline bool SceneVisualCaptureActive()
{
    return Active() && (Detail::request.visualOnly || TowerCloudVisualAuditRequested() ||
                        Audit::NearWaterVisual::requested);
}
inline void NearWaterVisualBeforePresent(){Audit::NearWaterVisualBeforePresent();}
inline void ObservePresentationViewport(float x,float y,float width,float height)
{ Audit::ObservePresentationViewport(x,y,width,height); }

inline bool LoadRequest(const std::filesystem::path& path)
{
    using namespace Detail;
    if(Active())throw std::runtime_error("Only one performance suite request is allowed per process");
    const auto text=Read(path);auto f=Reader{text}.Parse();Request r;
    if(Str(f,"schema")!="piratedx-performance-suite-run-v1")throw std::runtime_error("Unsupported suite request schema");
    r.run=Str(f,"run_id");r.owner=Str(f,"owner_token");r.scenario=Str(f,"scenario_id");r.route=Str(f,"route_id");
    r.mode=Str(f,"measurement_mode");r.variant=Str(f,"variant_id");r.condition=Str(f,"condition_id");r.expectedHash=Str(f,"expected_executable_sha256");
    if(!Identifier(r.run,160)||!Identifier(r.owner,80)||r.expectedHash.size()!=64||
       !std::all_of(r.expectedHash.begin(),r.expectedHash.end(),[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');}))
        throw std::runtime_error("Invalid suite owner/run/executable identity");
    const bool quiet=r.mode=="quiet_aabb_v1";
    r.audit=r.mode=="foreground_audit_v1";
    if(r.audit){
        if((!TowerViews::IsVariant(r.variant)&&r.variant.rfind("nw_",0)!=0&&r.variant!="water_empty_pages_v1"&&r.variant!="water_reference_v1"&&r.variant!="water_optical_bands_v1"&&r.variant!="water_camera_budget_v1"&&r.variant!="water_combined_v1"&&r.variant!="current_defaults_v1"&&r.variant!="cannon_pcm_legacy_v1"&&r.variant!="cannon_pcm_reuse_v1"&&r.variant!="cannon_pcm_check_v1"&&r.variant!="cannon_audio_reliable_v1"&&r.variant!="cannon_audio_legacy_v1"&&r.variant!="cannon_audio_check_v1"&&r.variant!="cannon_water_reuse_v1"&&r.variant!="cannon_water_original_v1"&&r.variant!="cannon_water_check_v1"&&r.variant!="weather_grid_reuse_v1"&&r.variant!="weather_grid_original_v1"&&r.variant!="weather_grid_check_v1"&&r.variant!="town_packet_storage_original_v1"&&r.variant!="town_packet_storage_reuse_v1"&&r.variant!="sea_crest_zero_work_v1"&&r.variant!="ssr4_diagnostic_v1"&&
            r.variant!="cel_style_v1"&&r.variant!="woodcut_style_v1"&&r.variant!="wake_mrt_append_masks_v1"&&r.variant!="wake_mrt_scan_masks_v1"&&r.variant!="contact_pair_index_v1"&&r.variant!="contact_pair_check_v1"&&r.variant!="contact_pair_scan_v1"&&r.variant!="sky_water_directions_v1"&&r.variant!="sky_water_direct_v1"&&r.variant!="sky_water_check_v1"&&r.variant!="fft_scope_reuse_v1"&&r.variant!="fft_scope_original_v1"&&r.variant!="fft_scope_check_v1"&&r.variant!="water_query_reuse_v1"&&r.variant!="water_query_original_v1"&&r.variant!="water_query_check_v1"&&r.variant!="town_aabb_v1"&&r.variant!="town_aabb_original_v1"&&r.variant!="town_aabb_check_v1"&&r.variant!="town_load_observe_v1"&&r.variant!="town_load_shared_v1"&&r.variant!="town_load_original_v1"&&r.variant!="town_hlod_shared_v1"&&r.variant!="town_hlod_original_v1"&&r.variant!="town_source_shared_v1"&&r.variant!="town_source_original_v1"&&r.variant!="cloud_path_observe_v1"&&r.variant!="cloud_metadata_observe_v1"&&r.variant!="cloud_camera_density_v1"&&r.variant!="cloud_dry_zero_check_v1")||
            !Audit::SupportedRoute(r.scenario,r.route))
            throw std::runtime_error("Unsupported dedicated audit route or variant");
        if((r.variant=="town_load_observe_v1"||r.variant=="town_load_shared_v1"||r.variant=="town_load_original_v1"||r.variant=="town_hlod_shared_v1"||r.variant=="town_hlod_original_v1"||r.variant=="town_source_shared_v1"||r.variant=="town_source_original_v1")&&r.scenario!="town")throw std::runtime_error("Town load observation requires town route");
        if(TowerViews::IsVariant(r.variant) && r.route!="audit_sailing_static_v1")
            throw std::runtime_error("Tower camera comparison requires the static sailing route");
        r.weatherPreset=Audit::WeatherPreset(r.condition);
    }
    if(!r.audit&&(quiet?(r.scenario!="sailing"||r.route!="quiet_fixed_v1"||(r.variant!="visual_equivalent_v1"&&r.variant!="wave_shape_v1")||r.condition!="baseline_natural"):
       (!((r.scenario=="naval"&&r.route=="naval_standard_v1")||(r.scenario=="colossus"&&r.route=="colossus_standard_v1"))||
        (r.variant!="baseline"&&r.variant!="foam_zero_work_v1"&&r.variant!="cloud_sun_zero_work_v1"&&r.variant!="wake_mrt_split_v1")||
        (r.condition!="baseline_natural"&&r.condition!="cloud_edge_overcast")||(r.mode!="background_diagnostic"&&r.mode!="foreground_presentation"))))
        throw std::runtime_error("Unsupported suite scenario/route/variant/condition/measurement mode");
    if(quiet&&r.variant=="wave_shape_v1"&&Str(f,"wave_b_preset")!="layered_crests_v1")
        throw std::runtime_error("Unsupported quiet wave parameter manifest");
    r.visualOnly=f.count("visual_only")?Bool(f,"visual_only"):false;
    r.visualDiagnostic=f.count("visual_diagnostic")?Str(f,"visual_diagnostic"):std::string{};
    r.nativeVisualCapture=f.count("visual_capture_native")?Bool(f,"visual_capture_native"):false;
    r.waterEndpointProbe=f.count("water_endpoint_probe")?Bool(f,"water_endpoint_probe"):false;
    wchar_t probeFlag[8]{};const DWORD probeLength=GetEnvironmentVariableW(L"PIRATEDX_CLOUD_EDGE_ENDPOINT_PROBE",probeFlag,DWORD(std::size(probeFlag)));
    const bool probeEnvironment=probeLength==1&&probeFlag[0]==L'1';
    if(probeEnvironment!=r.waterEndpointProbe||(r.waterEndpointProbe&&!r.nativeVisualCapture))
        throw std::runtime_error("Water endpoint probe requires matching explicit request/environment and native visual capture");
    wchar_t nativeFlag[8]{};const DWORD nativeLength=GetEnvironmentVariableW(L"PIRATEDX_CLOUD_EDGE_NATIVE_CAPTURE",nativeFlag,DWORD(std::size(nativeFlag)));
    const bool nativeEnvironment=nativeLength==1&&nativeFlag[0]==L'1';
    if(nativeEnvironment!=r.nativeVisualCapture||(r.nativeVisualCapture&&(!r.visualOnly||r.mode!="background_diagnostic")))
        throw std::runtime_error("Native visual readback requires matching explicit request/environment and background visual mode");
    wchar_t visualFlag[8]{};const DWORD visualLength=GetEnvironmentVariableW(L"PIRATEDX_CLOUD_EDGE_VISUAL",visualFlag,DWORD(std::size(visualFlag)));
    const bool visualEnvironment=visualLength==1&&visualFlag[0]==L'1';
    if(visualEnvironment!=r.visualOnly||(r.visualOnly?(r.visualDiagnostic!="cloud_edge_v1"||r.scenario!="naval"||
       r.variant!="baseline"||r.mode!=(r.nativeVisualCapture?"background_diagnostic":"foreground_presentation")):!r.visualDiagnostic.empty()))
        throw std::runtime_error("Cloud-edge visual mode requires matching explicit request/environment and one naval baseline in its declared mode");
    if(r.condition=="cloud_edge_overcast"&&!r.visualOnly)
        throw std::runtime_error("The overcast condition is only available to the explicit cloud-edge visual diagnostic");
    r.seed=static_cast<uint32_t>(Number(f,"seed",1,r.scenario=="naval"?9999.0:4294967295.0,true));
    if(r.audit&&r.scenario=="town"&&(r.seed!=0x47574B40u||
        r.condition!=((r.route=="audit_town_sunset_v1"||r.route=="audit_town_heat_v1")?"sunset":"clear")))
        throw std::runtime_error("Town audit requires its authored seed and route-specific clear/noon or sunset condition");
    if(r.audit&&(r.variant=="town_packet_storage_original_v1"||r.variant=="town_packet_storage_reuse_v1")&&r.scenario!="town")
        throw std::runtime_error("Packet storage candidate requires authored town route");
    const bool townHeat=r.audit&&r.scenario=="town"&&r.route=="audit_town_heat_v1";
    r.repeat=static_cast<int>(Number(f,"repeat",1,16,true));r.warmup=Number(f,"warmup_seconds",20,townHeat?1200:180);
    r.measurement=Number(f,"measurement_seconds",30,r.audit?185:120);r.timeout=Number(f,"timeout_seconds",60,quiet?14400:townHeat?1800:1200);
    if(r.route=="audit_naval_salvo36_v1"&&(r.variant!="current_defaults_v1" || r.condition!="clear" ||
        r.warmup!=20 || r.measurement!=30))throw std::runtime_error("Salvo requires the fixed 20/30 clear route");
    if(townHeat&&(r.warmup!=1020||r.measurement!=185||r.variant!="current_defaults_v1"))
        throw std::runtime_error("Town heat route requires fixed1020s warmup,185s capture and current defaults");
    if(r.audit&&r.variant=="cloud_dry_zero_check_v1"&&r.route!="audit_sky_cloud_v1"&&r.route!="audit_sailing_static_v1")
        throw std::runtime_error("Dry cloud fidelity requires fixed high or static sailing route");
    if(r.audit&&r.variant=="cloud_camera_density_v1"&&r.route!="audit_sky_cloud_v1")
        throw std::runtime_error("Camera density diagnostic requires fixed high-altitude route");
    if(r.audit&&r.variant=="cloud_metadata_observe_v1"&&r.route!="audit_sky_cloud_v1")
        throw std::runtime_error("Original cloud metadata observation requires fixed high-altitude route");
    if(r.audit&&r.variant=="cloud_path_observe_v1"&&r.scenario!="sailing"&&r.route!="audit_sky_cloud_v1")
        throw std::runtime_error("Cloud path probe requires sailing or the actual high cloud route");
    if(r.audit&&r.route=="audit_sky_cloud_v1"&&(r.condition!="overcast"||
       (r.variant!="water_empty_pages_v1"&&r.variant!="water_reference_v1"&&r.variant!="water_optical_bands_v1"&&r.variant!="water_camera_budget_v1"&&r.variant!="water_combined_v1"&&r.variant!="current_defaults_v1"&&r.variant!="cloud_path_observe_v1"&&r.variant!="cloud_metadata_observe_v1"&&r.variant!="cloud_camera_density_v1"&&r.variant!="cloud_dry_zero_check_v1")||r.measurement!=120||r.warmup!=20))
        throw std::runtime_error("High-altitude audit requires overcast, current defaults, 20 s warmup and full 120 s route");
    if(quiet){r.quietWarmupFrames=static_cast<unsigned>(Number(f,"quiet_warmup_frames",60,3600,true));
        r.quietSampleFrames=static_cast<unsigned>(Number(f,"quiet_sample_frames",8,256,true));}
    if(r.timeout<=r.warmup+r.measurement+15)throw std::runtime_error("Suite timeout lacks loading/export margin");
    r.sceneWidth=static_cast<unsigned>(Number(f,"settings.scene_width",1920,r.audit?2560:1920,true));
    r.sceneHeight=static_cast<unsigned>(Number(f,"settings.scene_height",1080,r.audit?1600:1080,true));
    if(!((r.sceneWidth==1920&&r.sceneHeight==1080)||(r.audit&&r.sceneWidth==2560&&r.sceneHeight==1600)))
        throw std::runtime_error("Audit only accepts exact 1080p or 2560x1600 scene extents");
    Number(f,"settings.ocean_quality",0,0,true);Number(f,"settings.present_sync_interval",0,0,true);
    Number(f,"settings.time_scale",1,1);Number(f,"settings.freeze_daylight",0,0,true);
    if(!Bool(f,"require_real_gameplay")||Bool(f,"allow_desktop_input")||Bool(f,"allow_normal_saves"))throw std::runtime_error("Unsafe suite execution policy");
    r.profile=CheckedPath(Str(f,"isolated_profile_dir"));r.output=CheckedPath(Str(f,"output_dir"));
    r.result=CheckedPath(Str(f,"result_file"));r.cancel=CheckedPath(Str(f,"cancel_file"));
    if(!f.empty())throw std::runtime_error("Unknown suite field: "+f.begin()->first);
    if(!SamePath(r.result.parent_path(),r.output)||r.result.filename()!=L"suite_result.json"||
       !SamePath(r.cancel.parent_path(),r.output)||r.cancel.filename()!=L"cancel.request.json"||
       SamePath(r.profile,r.output)||Inside(r.profile,r.output)||Inside(r.output,r.profile))throw std::runtime_error("Invalid suite result/profile isolation");
    if(!fs::is_directory(r.profile)||!fs::is_empty(r.profile)||!fs::is_directory(r.output)||!fs::is_empty(r.output))
        throw std::runtime_error("Suite profile and output must be fresh empty directories");
    wchar_t configured[32768]{};const DWORD n=GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",configured,DWORD(std::size(configured)));
    if(!n||n>=std::size(configured)||!SamePath(fs::path(configured).lexically_normal(),r.profile))
        throw std::runtime_error("PIRATEDX_SAVE_DIRECTORY does not match the isolated suite profile");
    request=std::move(r);trustedOutput=true;stage=Stage::Prepared;began=Clock::now();
    try {wchar_t exe[32768]{};const DWORD length=GetModuleFileNameW(nullptr,exe,DWORD(std::size(exe)));
        if(!length||length>=std::size(exe))throw std::runtime_error("Cannot establish suite executable identity");
        actualHash=PerformanceLog::ExeSha256(exe);if(_stricmp(actualHash.c_str(),request.expectedHash.c_str())!=0)throw std::runtime_error("Suite executable SHA256 mismatch");
    }catch(const std::exception& error){Fail(error.what());throw;}
    if(quiet&&!SetPriorityClass(GetCurrentProcess(),IDLE_PRIORITY_CLASS))
        throw std::runtime_error("Quiet worker could not enter idle CPU priority");
    return true;
}
inline void StartScenario()
{
    using namespace Detail;if(stage!=Stage::Prepared)return;
    if(request.audit){Audit::StartScenario();return;}
    stage=Stage::Waiting;
    if(QuietBackground()){
        BeginDeferredLaunch(DeferredLaunchKind::NewGame);
    }else if(request.scenario=="naval"){
        SelectNavalTestPreset(0);g_navalTestConfig.seed=static_cast<int>(request.seed);g_navalTestConfig.spawn=1;
        g_navalTestConfig.diagnostics=0;g_navalTestConfig.invulnerable=0;g_navalTestConfig.infiniteSupplies=0;
        BeginDeferredLaunch(DeferredLaunchKind::NavalTest);
    }else {PirateColossusTest::WorldSeed=request.seed;BeginDeferredLaunch(DeferredLaunchKind::ColossusTest);}
}
inline void BeforeSimulation()
{
    using namespace Detail;if(!Active()||exitRequested)return;
    if(request.audit){Audit::BeforeSimulation();return;}
    if(QuietBackground()){Quiet::BeforeSimulation();return;}
    try {
        PollCancel();if(exitRequested)return;
        if(stage!=Stage::Draining&&Seconds(began)>request.timeout){Stop("Suite loading/route deadline exceeded");return;}
        if(stage==Stage::Prepared||stage==Stage::Draining)return;
        if(stage==Stage::Waiting){
            if(g_deferredLaunchPlan.kind!=DeferredLaunchKind::None||g_startupLoading.active||g_game.flow!=GameFlow::Playing)return;
            if(request.mode=="foreground_presentation"&&GetForegroundWindow()!=g_renderer.hwnd){Stop("Foreground presentation requested but the game is not foreground; no focus was stolen");return;}
            InitializeRequestedSettings();InitializeNaturalConditions();
            // Use the existing six-second weather transition once, before
            // visual warmup. No cloud opacity/High controls or world clocks
            // are forced during the live simulation.
            if(VisualOvercast())SetDebugWeatherPreset(9);
            if(!ConditionsMatch(false)){Stop("Requested settings or world identity could not be initialized");return;}
            if(request.scenario=="naval"){
                if(!g_navalTestActive||g_navalTestFinished){Stop("Naval temporary scenario did not start");return;}
                EnterShipSteering();if(g_game.mode!=PlayerMode::ShipSteering){Stop("Naval captain could not enter the real helm");return;}
                // This route covers a cannon duel. The normal command prevents
                // Autonomous from starting boarding (and its friendly-fire
                // exclusion) as the target closes. Crew, aim and reload stay live.
                const bool keepDistance=IssueNavalOrder(2,-1);EventAt("naval_keep_distance_order",keepDistance);
                const bool focusFire=IssueNavalOrder(4,0);EventAt("naval_focus_fire_order",focusFire);
                if(!keepDistance||!focusFire){Stop("Normal naval cannon-duel orders were rejected");return;}
                stage=Stage::Warming;warmupBegan=Clock::now();
            }else {stage=Stage::Transforming;PirateColossusTest::Control::Enter();transformAttempted=true;
                if(!PirateColossusTest::OwnsPlayer()){Stop("Colossus transformation was rejected by normal gameplay");return;}}
            // Render follows this callback and uploads the newly applied bit.
            // The next callback requires that real observation; never compare
            // these settings against the previous frame's baseline upload.
            return;
        }
        if(stage==Stage::Transforming){if(PirateColossusTest::Control::Modal())return;stage=Stage::Warming;warmupBegan=Clock::now();}
        if(stage==Stage::Warming||stage==Stage::Capturing){
            if(!ConditionsMatch()){Stop("Requested settings or world identity changed during the route");return;}
            if(g_game.flow!=GameFlow::Playing||g_game.pauseMenuOpen||g_game.playerHealth<=0||
               (request.scenario=="naval"&&(!g_navalTestActive||g_navalTestFinished||g_game.mode!=PlayerMode::ShipSteering))||
               (request.scenario=="colossus"&&!PirateColossusTest::OwnsPlayer())){
                const std::string reason="Real gameplay left the requested live scenario: "+LiveScenarioState();
                WriteRuntimeDiagnostic("suite_live_scenario_exit",reason);Stop(reason.c_str());return;}
            if(request.mode=="foreground_presentation"&&(GetForegroundWindow()!=g_renderer.hwnd||IsIconic(g_renderer.hwnd))){Stop("Foreground presentation lost focus or was minimized");return;}
        }
        if(stage==Stage::Warming&&Seconds(warmupBegan)>=request.warmup)BeginCapture();
        if(stage==Stage::Capturing)RunRoute();
    }catch(const std::exception& error){Fail(error.what());}
}
inline void AfterFrame()
{
    using namespace Detail;if(!Active()||exitRequested)return;
    if(QuietBackground()){Quiet::AfterFrame();return;}
    try {
        if(stage==Stage::Capturing)ObservePresentedActions();
        if(stage==Stage::Capturing&&(PerformanceLog::phase==PerformanceLog::Phase::Draining||PerformanceLog::phase==PerformanceLog::Phase::Writing||
            PerformanceLog::phase==PerformanceLog::Phase::Ready||PerformanceLog::phase==PerformanceLog::Phase::Failed)){
            ClearControls();stage=Stage::Draining;
        }
        if(stage==Stage::Draining){
            if(PerformanceLog::phase==PerformanceLog::Phase::Failed){if(failure.empty())failure="Performance export failed: "+PerformanceLog::exportError;Finish();return;}
            if(PerformanceLog::phase==PerformanceLog::Phase::Ready){
                const auto exported=CheckedPath(PerformanceLog::exportPath);
                if(!Inside(exported,request.output)||!fs::is_directory(exported)){failure="Performance export escaped the owned output directory";Finish();return;}
                exportComplete=true;ValidateRoute();Finish();
            }
        }
    }catch(const std::exception& error){Fail(error.what());}
}
}
#endif
