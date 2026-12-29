#pragma once

namespace CloudScenes
{
namespace P=PirateGraphicsPresets;
namespace S=PirateGraphicsPresets::Storage;
inline bool LayoutKey(const std::string& key)
{return key.rfind("cloudLayout.",0)==0||key.rfind("cloudInk.",0)==0;}
inline bool SkyKey(const std::string& key)
{return (key.rfind("game.debugWeather",0)==0&&key!="game.debugWeatherFieldView")||
    key.rfind("environment.",0)==0||key=="workbench.freezeDaylight"||key=="game.debugNightDarkness";}
inline bool CloudKey(const std::string& key)
{
    return key.rfind("cloudMaterial.",0)==0||key.rfind("cloudBrush.",0)==0||
        key.rfind("sampling.cloud",0)==0||key.rfind("sampling.cirrus",0)==0||
        key.rfind("cloud.",0)==0||key=="game.debugVolumetricCloudsEnabled"||
        key=="game.debugCloudLightningEnabled"||key=="game.debugCloudLightningDensity"||
        key=="game.debugCloudQuality";
}
inline S::Document Document(const P::Snapshot& value,const std::string& name)
{
    auto document=P::ToDocument(value,name);
    document.values.erase(std::remove_if(document.values.begin(),document.values.end(),[](const auto& item){
        return !CloudKey(item.first)&&!SkyKey(item.first)&&!LayoutKey(item.first);}),document.values.end());
    document.values.emplace_back("cloudScene.format",1);
    return document;
}
inline bool Decode(const S::Document& document,bool sky,P::Snapshot& value,std::string& error)
{
    if(document.version!=S::kVersion){error="Unsupported cloud scene version.";return false;}
    std::unordered_set<std::string> known;
    for(const auto& field:P::Fields())if(CloudKey(field.key)||SkyKey(field.key))known.insert(field.key);
    std::unordered_map<std::string,double> saved;
    for(const auto& item:document.values)
    {
        if(item.first!="cloudScene.format"&&!known.count(item.first)&&!LayoutKey(item.first))
        {error="Unknown cloud scene parameter: "+item.first;return false;}
        if(!saved.emplace(item.first,item.second).second){error="Duplicate cloud scene parameter.";return false;}
    }
    saved.try_emplace(P::CirrocumulusKey,0.0);
    saved.try_emplace(P::MetricAltitudeKey,0.0);
    saved.try_emplace(P::CloudVisibilityKey,0.0);
    saved.try_emplace(P::MarineFogKey,0.0);
    const auto marker=saved.find("cloudScene.format");
    if(marker==saved.end()||marker->second!=1){error="Not a current cloud scene file.";return false;}
    for(const auto& field:P::Fields())if((CloudKey(field.key)||SkyKey(field.key))&&saved.find(field.key)==saved.end())
    {error="Missing cloud scene parameter: "+field.key;return false;}
    const auto current=P::Capture();auto merged=P::ToDocument(current,document.name);
    merged.values.erase(std::remove_if(merged.values.begin(),merged.values.end(),[](const auto& item){return LayoutKey(item.first);}),merged.values.end());
    for(auto& item:merged.values)if(CloudKey(item.first)||SkyKey(item.first))item.second=saved.at(item.first);
    for(const auto& item:document.values)if(LayoutKey(item.first))merged.values.push_back(item);
    if(!P::FromDocument(merged,value,error))return false;
    if(!sky)for(std::size_t i=0;i<P::Fields().size();++i)if(SkyKey(P::Fields()[i].key))value[i]=current[i];
    return P::Validate(value,error);
}
inline bool Save(const P::Snapshot& value,const std::string& name,bool overwrite,std::string& file,std::string& error)
{
    if(!P::Validate(value,error))return false;
    return S::Save(Document(value,name),overwrite,file,error,true);
}
inline bool Load(const std::string& file,bool sky,std::string& error)
{
    S::Document document;P::Snapshot value;
    return S::Load(file,document,error,true)&&Decode(document,sky,value,error)&&P::Apply(value,error);
}
inline const char* RefinedName="\xE5\xA4\x87\xE9\x80\x89\xE4\xB8\x80\xC2\xB7\xE4\xBC\x98\xE5\x8C\x96";
inline bool SaveExamples(std::string& error)
{
    try
    {
    // Import the actual accepted document, preserving its author's values.
    S::Document original;P::Snapshot accepted;
    S::Detail::DirectoryGuard presets(false);
    const auto originalFile=S::Detail::NameFile(CloudBrushAlternative::Name);
    const bool hasAccepted=presets.exists&&std::filesystem::exists(presets.resolvedPath/S::Detail::Wide(originalFile));
    if(hasAccepted)
    {
        if(!S::Load(originalFile,original,error)||!P::FromDocument(original,accepted,error))return false;
    }
    else accepted=CloudBrushAlternative::Parameters(false); // Fresh portable game: same authored original, no personal preset required.
    const auto ensure=[&](const P::Snapshot& value,const char* name){
        S::Detail::DirectoryGuard directory(true,true);
        const auto path=directory.resolvedPath/S::Detail::Wide(S::Detail::NameFile(name));
        const bool existing=std::filesystem::exists(path);std::string file=S::Detail::NameFile(name);
        if(!existing&&!Save(value,name,false,file,error))return false;
        S::Document written;P::Snapshot decoded;
        if(!S::Load(file,written,error,true)||!Decode(written,true,decoded,error))return false;
        if(!existing&&!P::SameBrush(value,decoded)){error="Saved cloud shape does not match its source.";return false;}
        return true;
    };
    if(!ensure(accepted,CloudBrushAlternative::Name))return false;
    auto refined=accepted;auto layout=std::make_shared<CloudBrush::Layout>(*accepted.brush);
    for(int band=0;band<CloudBrush::LayerCount;++band)
    {
        auto& layer=layout->layers[band];
        for(int z=1;z<CloudBrush::Size-1;++z)for(int x=1;x<CloudBrush::Size-1;++x)
        {
            const int index=z*CloudBrush::Size+x;if(layer.pixels[index]<=0)continue;
            const float px=(x+.5f)*CloudBrush::Cell-CloudBrush::Span*.5f;
            const float pz=(z+.5f)*CloudBrush::Cell-CloudBrush::Span*.5f;
            const float radius=std::sqrt(px*px+pz*pz),angle=std::atan2(pz,px);
            const float broad=CloudBrushAlternative::Noise(px/180+band*3.1f,pz/180-band*4.7f);
            const float fine=CloudBrushAlternative::Noise(px/65-band*7.3f,pz/65+band*2.7f);
            // Broken spiral seams and uneven scallops retain the original
            // radial structure while avoiding six mechanically clean rings.
            const float seam=CloudBrushAlternative::Smooth(.78f,1.0f,std::sin(angle*5+radius/135+band*.3f))*
                CloudBrushAlternative::Smooth(.40f,.80f,broad);
            if(band<6)layer.pixels[index]*=std::clamp(.86f+.28f*fine-.26f*seam,.58f,1.0f);
            CloudBrush::Ink weights{};
            if(band==7)weights={0,.25f,.75f,0};
            else if(band==6)weights={.18f,.02f,0,.80f};
            else if(band<2)weights={.30f,.05f,0,.65f};
            else weights={.62f,.13f+.08f*fine,.03f,.22f-.08f*fine};
            layer.ink[index]=CloudBrush::Pack(weights);
        }
    }
    CloudBrush::Rebuild(*layout);refined.brush=std::move(layout);refined.brushType=1;
    return ensure(refined,RefinedName);
    }
    catch(const std::exception& failure){error=failure.what();return false;}
}
}

namespace CloudScenesUi
{
inline std::array<char,65> name{};
inline std::vector<PirateGraphicsPresets::Storage::Entry> entries;
inline std::string message;
inline int selected=-1;
inline bool listed=false,loadSky=false;
inline bool Refresh(const std::string& file={})
{
    namespace S=PirateGraphicsPresets::Storage;
    listed=true;selected=-1;
    if(!S::List(entries,message,true))return false;
    for(int i=0;i<int(entries.size());++i)
    {
        auto& entry=entries[i];PirateGraphics::RequestPresetNameGlyphs(entry.name);
        if(entry.fileName==file)selected=i;
    }
    return true;
}
inline void Save(bool overwrite)
{
    std::string file,error;
    if(!CloudScenes::Save(PirateGraphicsPresets::Capture(),name.data(),overwrite,file,error)){message=error;return;}
    if(!Refresh(file)){message="Cloud scene saved, but list refresh failed: "+message;return;}
    message=overwrite?"Cloud scene replaced on disk.":"Cloud scene saved on disk.";
}
inline void Draw(bool busy)
{
    if(!ImGui::CollapsingHeader("Cloud scene library",ImGuiTreeNodeFlags_DefaultOpen))return;
    if(!listed&&!busy)Refresh();
    ImGui::BeginDisabled(busy);
    if(ImGui::InputText("Cloud scene name",name.data(),name.size()))PirateGraphics::RequestPresetNameGlyphs(name.data());
    ImGui::BeginDisabled(name[0]==0);
    if(ImGui::Button("Save new cloud scene"))Save(false);
    ImGui::EndDisabled();ImGui::SameLine();
    if(ImGui::Button("Refresh scenes"))Refresh();
    if(ImGui::BeginListBox("Saved cloud scenes",ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*5)))
    {
        if(entries.empty())ImGui::TextDisabled("No cloud scenes saved yet.");
        for(int i=0;i<int(entries.size());++i)
        {
            ImGui::PushID(i);const auto position=ImGui::GetCursorScreenPos();
            const bool clicked=ImGui::Selectable("##scene",selected==i,0,ImVec2(0,ImGui::GetTextLineHeight()));
            const auto next=ImGui::GetCursorScreenPos();ImGui::SetCursorScreenPos(position);
            const auto label=entries[i].valid?entries[i].name:"[invalid] "+entries[i].name;
            ImGui::TextUnformatted(label.c_str());ImGui::SetCursorScreenPos(next);
            if(clicked){selected=i;std::snprintf(name.data(),name.size(),"%s",entries[i].name.c_str());}
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }
    const bool valid=selected>=0&&selected<int(entries.size())&&entries[selected].valid;
    ImGui::Checkbox("Load saved sky and weather",&loadSky);
    ImGui::BeginDisabled(!valid);
    if(ImGui::Button("Load cloud scene"))
    {std::string error;message=CloudScenes::Load(entries[selected].fileName,loadSky,error)?"Cloud scene loaded.":error;}
    ImGui::SameLine();
    ImGui::BeginDisabled(!valid||entries[selected].name!=name.data());
    if(ImGui::Button("Replace selected scene"))ImGui::OpenPopup("Replace cloud scene?");
    ImGui::EndDisabled();
    if(ImGui::BeginPopupModal("Replace cloud scene?",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Replace this named file with the current cloud scene?");
        if(ImGui::Button("Replace")){Save(true);ImGui::CloseCurrentPopup();}
        ImGui::SameLine();if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();ImGui::EndPopup();
    }
    ImGui::EndDisabled();
    if(ImGui::Button("Open cloud scenes folder"))
    {
        try{PirateGraphicsPresets::Storage::Detail::DirectoryGuard folder(true,true);
            if(reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",folder.path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                throw std::runtime_error("Cannot open the cloud scenes folder.");}
        catch(const std::exception& error){message=error.what();}
    }
    if(ImGui::Button("Create original and refined examples"))
    {std::string error;if(CloudScenes::SaveExamples(error)){if(Refresh())message="Original and refined alternatives saved; existing files kept.";else message="Alternatives saved, but list refresh failed: "+message;}else message=error;}
    ImGui::TextWrapped("Use Save to write cloud shapes, eight height layers, brush types and motion to cloud_scenes. Files survive returning to the menu and exiting the game. Loading keeps water settings; enable saved sky/weather only when you also want the scene's lighting and weather.");
    const auto folder=PirateGraphicsPresets::Storage::DirectoryText(true);ImGui::TextWrapped("Folder: %s",folder.c_str());
    if(!message.empty())ImGui::TextWrapped("%s",message.c_str());
    ImGui::EndDisabled();
}
}
