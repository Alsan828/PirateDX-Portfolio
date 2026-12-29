#pragma once
#include "seamanship.h"
// The duel and chapter six share combat state. Neither writes voyage saves.
namespace Tidebreak {
using Vec=XMFLOAT3;
constexpr int count=5; // flagship response to the colossus
constexpr int patrolHealth=76;
constexpr int portsPerSide=19; // upper bound from the authored warship
constexpr int playerSlots=10;  // in flight, independent of the number of emitters
struct Port { Vec source{}; uint64_t station=0; float wait=0.f; int gun=0; };
struct BankState {
    Port port[portsPerSide]{};
    int used=0, cursor=0;
    float gap=0;
};
constexpr int fleetSize=kMaxShipBattleEnemyShips+1;
struct BodyHistory { XMFLOAT4X4 inverse{}; bool valid=false; };
constexpr float cooldown=5.6f, warning=2.85f, gustDelay=6.f;
// Five longitudinal zones on each side. A zone records a wound in ship space,
// while separated smoke, spray and splinters stay in world space.
struct Scar {
    int blows=0;
    float start=0, touched=0, heat=0, plume=0;
};
struct HullWear {
    std::array<Scar,10> scars{};
    int impacts=0;
    float rim=0, list=0, pulse=0, rate=0, yawTorque=0;
};
struct Veil {
    Vec origin{}, drift{};
    float age=0, life=0, radius=0, density=0, phase=0;
    bool ash=false;
};
struct Spark {
    Vec from{},at{},mark{},socket{};
    int gun=-1;uint64_t station=0;
    float age=0, duration=1;
    bool launched=false,done=false;
};
struct Wave {
    int vessel=0; // Captured at commitment, independent of subsequent focus changes.
    bool live=false, friendly=false, lane=false;
    float side=1;
    int hits=0, total=0, size=count;
    bool blocked=false,maneuver=false;
    Vec startShip{};
    std::array<Spark,portsPerSide> shots{};
};
struct Flotsam {
    Vec p{},velocity{};
    float age=0, size=0, yaw=0, spin=0, tilt=0;
    bool wet=false;
};
struct Wreck {
    std::array<Flotsam,46> planks{};
    int burst=0, pieces=0;
    float side=1, bearing=0, roll=0, nextWash=0;
    bool autoShot=true;
};
struct Round {
    float time=0, resultTime=0, nextThreat=4.8f, ready[2]{},gust=0, boost=0;
    float lost[3]{}, wake[3]{};
    float kick=0, shock=0, hit=0, miss=0, perfect=0, expiry=0;
    float offset=0, depth=0, look=0, zoom=1, cameraYaw=0;
    struct Observer {
        float last=-1,heading=0,heave=0,aim=0,roll=0;
        int mode=-1;
    } observer;
    float aimPulse=0,cameraPulse=0,viewPitch=0;
    float damage=0, turn=0, tack=1;
    float speed=.52f, lastCross=-30, nextLog=0;
    int result=0, view=0, fired=0, landed=0, dodged=0, incoming=0, volleys=0;
    bool volleyOrder=false; // queued tap, separate from the scripted single shots
    bool paused=false, hide=false, help=false, orbit=false, held=false, prime=true;
    std::array<bool,256> keys{};
    // The two player banks and each opposing vessel own independent timelines.
    std::array<Wave,playerSlots+kMaxShipBattleEnemyShips> waves{};
    BankState mounts[fleetSize][2]{};
    std::array<BodyHistory,fleetSize> hullFrames{};
    float rub[fleetSize][fleetSize]{};
    Shelter guard{};
    SailingOrder order{};
    Framing frame{};
    std::array<Flinch,kMaxShipBattleEnemyShips> flinch{};
    float focusCue=0,collisionCue=0;
    float collisionIn=0,warningRest=0;
    int crossingShip=0;
    int sighted=-1;
    float rollImpulse=0,lastSide=0;
    Vec hitPosition{};
    bool disrupted=false;
    float trim=0, heel=0;
    int contacts=0;
    int target=0, hitVessel=0;
    std::array<HullWear,3> wear{};
    std::array<Veil,88> vapour{};
    unsigned cursor=0;
    Vec eye{};
    Wreck wreck{};
    ShipVisualPose seakeeping{};
    bool waveReady=false;
    bool observed=false;
    bool observing=false;
    float tilt=0;
    float liftStops=0,liftHome=0,liftRate=0;
    bool keepHeight=false;
};
inline Round duel;
inline bool frameStep=false;
inline bool enabled=false, restart=false, storm=false, sundown=false;
inline bool Active(){return enabled && g_navalTestActive && g_game.flow==GameFlow::Playing;}
// A story encounter shares the voyage scene. Active() remains reserved
// for the standalone match so that its restart and exit keys cannot leak.
enum class Passage { None, Approach, Exchange, Clear, Flag };
struct Crossing {
    Passage phase=Passage::None;
    int count=0;
    int priorFog=-1;
    bool oldStorm=false,oldDusk=false;
    float next=1.1f;
    std::array<float,kMaxShipBattleEnemyShips> readyAt{};
    float separation=0;
    int sequence=0;
    std::array<float,2> foundered{-1.f,-1.f};
    std::array<float,2> bearing{};
    std::array<ShipVisualPose,2> heave{};
};
inline Crossing crossing;
inline bool InStory(){return crossing.phase!=Passage::None && PiratePrologue::Active() &&
    PiratePrologue::Stage()==6 && g_game.flow==GameFlow::Playing;}
inline bool Running(){return Active() || InStory();}
inline bool Exchange(){return InStory() && crossing.phase==Passage::Exchange;}
inline bool Playable(){return Active() || (Exchange() && !PiratePrologue::Auto());}
// Read the same contact and command clocks as the HUD. Delays are pose
// offsets only. No render pass advances the crew's state or affects input.
inline float DeckBrace(float delay){
    if(!InStory() || PiratePrologue::Auto() || crossing.phase==Passage::Flag)return 0;
    const auto& g=duel.guard;
    const auto ease=[](float v){v=std::clamp(v,0.f,1.f);return v*v*(3.f-2.f*v);};
    const float cover=ease((Shelter::span-g.cover-delay)*6.7f)*ease(g.cover*3.2f);
    const float blow=ease((.56f-duel.shock)*10.f)*ease(duel.shock*3.1f);
    return std::max(cover*(.78f+.22f*ease(g.response*2.f)),.52f*blow);
}
inline bool HelmActive(){return Active() || Exchange();}
inline int Vessels(){return InStory()?crossing.count:1;}
inline int Opponent(){return duel.target+1;}
struct Focus {
    int previous;
    explicit Focus(int i):previous(duel.target){duel.target=i;}
    ~Focus(){duel.target=previous;}
    Focus(const Focus&)=delete;
    Focus& operator=(const Focus&)=delete;
};
void OpenPassage(bool flagship);
void EnterExchange();
void SeaStep(float);
void EndPassage();
void Curtain();
void ResponseWave(Wave& wave,float dt,const Vec& centre,float yaw);
void DrawWave(const Wave& wave,const Vec& eye);
bool StoryInput(HWND,UINT,WPARAM,LPARAM);
void ApplyStoryPose(const ShipBattleEnemyShip&,Vec&,bool);
bool PassageClear();

void Launch(bool);
void Start();
void Update(float dt);
void Handling(float&,float,float,float);
void Helm(float&,float&);
bool Input(HWND,UINT,WPARAM,LPARAM);
void Look(float,float);
void Camera(XMMATRIX&,XMMATRIX&,Vec&,float);
void Project(const XMMATRIX&,const XMMATRIX&,const D3D11_VIEWPORT&);
void Draw();
void DrawDamage();
void Burning(std::vector<FireVolume>&);
void AlignEye();
void StartWreck();
void SailMotion(float);
void WreckFrame(float);
void WreckObjects();
void EndingCamera(XMMATRIX&,XMMATRIX&,Vec&,float);
void OtherVesselRotation(Vec&);
void OtherVesselPosition(Vec&);

const char* Glyphs();
}
