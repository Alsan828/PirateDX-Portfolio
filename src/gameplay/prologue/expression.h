#pragma once
// Included after dialogue.h. Sample the simulation clock without accumulating
// time in the renderer: a hidden face or an extra shadow pass cannot change it.
namespace PiratePrologue {
namespace FaceTiming {
inline float Ease(float x){
    x=std::clamp(x,0.f,1.f);
    return x*x*(3.f-2.f*x);
}
inline float Blink(int id,float clock){
    // Independently jitter each turn, with sufficient space between the
    // slots that two faces in a reverse shot cannot close in unison.
    constexpr int slots[]={3,0,2,4,1};
    const int cycle=int(clock/4.85f);
    unsigned key=unsigned(cycle)*2654435761u+unsigned(id+1)*2246822519u;
    key=(key^(key>>16))*3266489917u;
    const float jitter=float((key>>16)&1023u)*(.66f/1023.f)-.33f;
    const float t=clock-4.85f*cycle-(.45f+.97f*slots[id]+jitter);
    return Ease(t/.053f)*Ease((.168f-t)/.097f);
}
// The Chinese script supplies syllable beats for all subtitle languages.
// Quotes take no time. A comma leaves a brief pause, a sentence a longer one.
inline float Pause(wchar_t c){
    switch(c){
    case L'「':case L'」':case L'“':case L'”':case L'"':return 0.f;
    case L'，':case L'、':case L',':case L' ':return .67f;
    case L'…':return .94f;
    case L'。':case L'？':case L'！':case L'.':case L'?':case L'!':return 1.f;
    default:return -1.f;
    }
}
inline float Jaw(const std::wstring& text,float age,float span){
    float units=0.f,spoken=0.f;
    for(const auto c:text){
        const float pause=Pause(c);
        units+=pause<0.f?1.f:pause;
        if(pause<0.f)spoken=units;
    }
    if(spoken==0.f)return 0.f;
    // A short command ends before its subtitle fades. Long edited lines
    // use grouped beats instead of rapid jaw chatter.
    const float speed=std::max(.01f,span-.17f);
    const float beat=std::min(.326f,speed/spoken);
    const float t=(age-.065f)/beat;
    if(t<0.f || t>spoken+.25f)return 0.f;
    const int group=std::max(1,int(std::ceil(.125f/beat)));
    float cursor=0.f,jaw=0.f;
    unsigned index=0;
    for(size_t i=0;i<text.size();++i){
        const float pause=Pause(text[i]);
        if(pause>=0.f){cursor+=pause;continue;}
        int count=1;
        while(count<group && i+1<text.size() && Pause(text[i+1])<0.f){++i;++count;}
        const unsigned seed=(unsigned(text[i])*73u+index++*151u)%101u;
        const float center=.42f+.15f*float(seed%11u)/10.f;
        const float accent=.50f+.43f*float(seed)/100.f;
        const float distance=std::abs((t-cursor)/count-center);
        jaw=std::max(jaw,accent*Ease((.72f-distance)/.65f));
        cursor+=count;
    }
    return jaw*Ease(t/.30f)*Ease((spoken+.25f-t)/.38f);
}
}
#include "studio_dialogue.h"
#include "studio_reading.h"
inline Expression ExpressionAt(int id){
    Expression face{};
    if(id<0 || id>4 || !Active() || !story.started)return face;
    face.blink=FaceTiming::Blink(id,Total());
    if(id<3 && Stage()==7 && Immersion()){
        const float alarm=FaceTiming::Ease((Elapsed()-.7f)/1.1f)*(.43f+.57f*FaceTiming::Ease((Elapsed()-3.82f)/.62f));
        face.brow=.76f*alarm;face.smile=-.5f*alarm;
        face.speech=(id==0?.13f:.35f)*alarm*(.72f+.27f*std::sin(3.5f*Elapsed()+id));
    }
    if(Stage()==7 && story.rescued){
        if(id>=3){
            const float shock=FaceTiming::Ease((Crest()-1.5f)/1.1f);
            const float recoil=FaceTiming::Ease((Crest()-1.08f)/.33f)
                               *FaceTiming::Ease((1.94f-Crest())/.46f);
            const float sustain=shock*(1.f-.72f*FaceTiming::Ease((Crest()-5.8f)/3.2f));
            face.brow=.82f*sustain;face.smile=-.66f*sustain;
            face.speech=(id==4?.389f:.266f)*recoil;
            face.alert=.392f*recoil;face.listen=.31f*recoil;
        }else if(id>0){
            face.brow=story.returnBegan?.41f:.66f;
            face.smile=story.returnBegan?.21f:-.24f;
        }
    }else if(Stage()>=8 && id>0 && id<3){
        const float relax=Stage()==9?1.f:FaceTiming::Ease((Elapsed()-23.f)/4.f);
        face.brow=.82f-.54f*relax;face.smile=-.17f+.83f*relax;
    }
    if(Dialogue::shown<0 || Dialogue::shown>=int(Dialogue::lines.size()))return face;
    const auto& line=Dialogue::lines[Dialogue::shown];
    const int speaker=line.speaker=="Bell"?0:line.speaker=="Joe"?1:line.speaker=="Lora"?2:line.speaker=="Chief"?3:4;
    const float age=Dialogue::lineAge,span=line.end-line.begin;
    if(age<0.f || age>=span)return face;
    const float envelope=FaceTiming::Ease(age/.22f)*FaceTiming::Ease((span-age)/.29f);
    const bool teasing=line.event=="sun" || line.event=="home" || line.event=="shares" || line.event=="first_hit" || (line.event=="sail" && (line.begin<27.f || line.begin>=50.f)) ||
                       (line.event=="orders" && speaker==1);
    if(speaker!=id){
        // A restrained response from the listener, no borrowed mouth motion.
        if(teasing && id!=0){
            const auto reply=envelope*FaceTiming::Ease((age-.20f)/.34f);
            face.smile+=(.17f-face.smile)*reply;
        }
        if(Stage()!=7 || !Immersion())StudioReading::Apply(face,id,Dialogue::shown,line.zh,age,span,false);
        return face;
    }
    const bool question=line.zh.find_first_of(L"？?")!=std::wstring::npos;
    const bool urgent=(Stage()==7&&!story.returnBegan) || line.event=="change" || line.event=="takeoff" || line.event=="ruins" || line.event=="flag" || line.event=="fall" || line.event=="struck" || line.event=="contact";
    const float lift=FaceTiming::Ease((age-.06f)/.23f)*FaceTiming::Ease((.95f-age)/.46f);
    const float ending=FaceTiming::Ease((age-span+.94f)/.47f);
    // A submerged character can exhale or gasp. It cannot deliver a deck line.
    if(Stage()==7 && Immersion())return face;
    if(!StudioSpeech::Sample(Dialogue::shown,line.zh,age,span,face)){
        // Newly edited script outside the performance library.
        face.articulation=envelope;
        face.speech=.81f*FaceTiming::Jaw(line.zh,age,span)*Dialogue::opacity;
        face.round=.12f*face.speech;
    }
    face.lineWeight=FaceTiming::Ease((age-.008f)/.188f)*FaceTiming::Ease((span-age-.017f)/.234f);
    const float roomSmile=face.smile,roomBrow=face.brow;
    face.smile=envelope*(teasing?(id==0?.27f:.51f):(urgent?-.30f:-.10f));
    face.brow=envelope*(question?.27f+.39f*ending:teasing?.14f+.37f*lift:
                        urgent?-.35f+.19f*lift:-.18f+.22f*lift);
    face.brow+=face.accent*(urgent?-.146f:.188f);
    face.smile*=1.f-.29f*face.round;
    StudioReading::Apply(face,id,Dialogue::shown,line.zh,age,span,true);
    face.smile+=roomSmile*(1.f-envelope);
    face.brow+=roomBrow*(1.f-envelope);
    return face;
}
}
