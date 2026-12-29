#pragma once
#include "dialogue.h"
namespace PiratePrologue {
inline void DrawSkipHint(){
    using namespace Logbook;
    speaking=false;
    if(Stage()>=1&&Stage()<=9)DrawConversation();
    const float opacity=std::max(.55f,Envelope(Elapsed(),.95f,6.4f));
    if(!Auto()&&(Stage()<=2 || (Stage()==3 && !Cove::route.ashore && !Cove::route.berthed))){
        Quiet::Type(.052f,.93f,Tr(L"J   Skip to pier",L"J   跳到栈桥",L"J   桟橋までスキップ"),
            .0185f,Quiet::Dim(Quiet::Mist,opacity),.212f,0,.02f,true);
    }
}
}
