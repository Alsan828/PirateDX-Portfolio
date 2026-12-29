#pragma once
#include <fstream>
#include <sstream>
#include <filesystem>

// Explicit opt-in, isolated-profile UI regression driver. Commands enter the
// real window handlers; no test state or save/profile is created in normal play.
namespace PirateUiValidation
{
inline std::filesystem::path directory;
inline bool initialized=false;
inline std::string fixture="none",nameInputPath="none";
inline unsigned long long nextPoll=0,lastRequest=0;
inline void Tick(HWND hwnd)
{
    if(!initialized){
        initialized=true;
        wchar_t value[2048]{},profile[2048]{};
        GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",value,2048);
        GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",profile,2048);
        if(value[0] && profile[0] && std::wstring(value)==profile &&
            std::wstring(value).find(L"ui_validation")!=std::wstring::npos)directory=value;
    }
    if(directory.empty()||GetTickCount64()<nextPoll)return;
    if(g_game.flow==GameFlow::MainMenu)fixture="none";
    nextPoll=GetTickCount64()+200;
    std::ifstream input(directory/L"request.txt");
    unsigned long long request=0;std::string action;input>>request>>action;
    if(!input||request<=lastRequest)return;
    lastRequest=request;
    if(action=="key"||action=="down"||action=="up"){
        int key=0;input>>key;
        if(key>0&&key<256){
            if(action!="up")PirateUiValidationInput::Send(hwnd,WM_KEYDOWN,key,1);
            if(action!="down")PirateUiValidationInput::Send(hwnd,WM_KEYUP,key,1u<<31);
        }
    }else if(action=="tide_look" && Tidebreak::Playable()){
        int dx=0,dy=0;
        if(input>>dx>>dy && dx>=-4096 && dx<=4096 && dy>=-4096 && dy<=4096){
            Tidebreak::Look(float(dx),float(dy));
        }
    }else if(action=="audio_active_test"){
        int active=-1;input>>active;if(active==0||active==1)SetAudioAppActive(active==1);
    }else if(action=="click"){
        float x=0,y=0;input>>x>>y;
        if(x>=0&&x<=1&&y>=0&&y<=1){
            const LPARAM point=MAKELPARAM(int(x*g_renderer.width),int(y*g_renderer.height));
            PirateUiValidationInput::Send(hwnd,WM_MOUSEMOVE,0,point);
            PirateUiValidationInput::Send(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,point);
            PirateUiValidationInput::Send(hwnd,WM_LBUTTONUP,0,point);
        }
    }else if(action=="pointer"){
        std::string kind;float x=0,y=0;input>>kind>>x>>y;
        if(x>=0&&x<=1&&y>=0&&y<=1){
            const LPARAM point=MAKELPARAM(int(x*g_renderer.width),int(y*g_renderer.height));
            if(kind=="down")PirateUiValidationInput::Send(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,point);
            else if(kind=="up")PirateUiValidationInput::Send(hwnd,WM_LBUTTONUP,0,point);
            else if(kind=="move")PirateUiValidationInput::Send(hwnd,WM_MOUSEMOVE,g_game.inventoryDragging||g_game.shopDragging?MK_LBUTTON:0,point);
            else if(kind=="right_down")PirateUiValidationInput::Send(hwnd,WM_RBUTTONDOWN,MK_RBUTTON,point);
            else if(kind=="right_up")PirateUiValidationInput::Send(hwnd,WM_RBUTTONUP,0,point);
            else if(kind=="right"){
                PirateUiValidationInput::Send(hwnd,WM_RBUTTONDOWN,MK_RBUTTON,point);
                PirateUiValidationInput::Send(hwnd,WM_RBUTTONUP,0,point);
            }
        }
    }else if(action=="name" && g_game.flow==GameFlow::CaptainName){
        std::string value;std::getline(input>>std::ws,value);
        const int required=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0);
        if((value.empty()||required>0)&&required<=256){
            std::wstring wide(static_cast<std::size_t>(required),L'\0');
            MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),wide.data(),required);
            const HWND target=g_captainNameInput.Window();
            nameInputPath=target?"native_char":"host_char";
            if(target){
                PirateUiValidationInput::Send(target,EM_SETSEL,0,-1);
                PirateUiValidationInput::Send(target,WM_CHAR,VK_BACK,1);
            }else for(std::size_t i=std::wcslen(g_game.captainName);i>0;--i)
                PirateUiValidationInput::Send(hwnd,WM_CHAR,VK_BACK,1);
            for(const wchar_t character:wide)
                PirateUiValidationInput::Send(target?target:hwnd,WM_CHAR,character,1);
        }
    }else if(action=="language"){
        int language=0;input>>language;
        if(language>=0&&language<=2)SetGameLanguage(static_cast<GameLanguage>(language));
    }else if(action=="wheel"){
        int delta=0;float x=.5f,y=.5f;input>>delta>>x>>y;
        if(std::abs(delta)<=1200&&x>=0&&x<=1&&y>=0&&y<=1){
            POINT point{int(x*g_renderer.width),int(y*g_renderer.height)};ClientToScreen(hwnd,&point);
            PirateUiValidationInput::Send(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,delta),MAKELPARAM(point.x,point.y));
        }
    }else if(action=="resize"){
        int width=0,height=0;input>>width>>height;
        if(width>=1024&&width<=2560&&height>=576&&height<=1600){
            RECT r{0,0,width,height};AdjustWindowRectEx(&r,GetWindowLongW(hwnd,GWL_STYLE),FALSE,GetWindowLongW(hwnd,GWL_EXSTYLE));
            SetWindowPos(hwnd,nullptr,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }else if(action=="fixture" && g_game.flow==GameFlow::Playing && !IsShipBattleActive()){
        std::string kind;input>>kind;
        g_game.inventoryOpen=false;g_game.pauseMenuOpen=false;g_game.shopOpen=false;
        g_game.lootContainerOpen=false;g_game.narrative.open=false;
        CancelCabinMenuForTransition();
        if(kind=="merchant"){
            fixture=kind;OpenDynamicMerchantShop(2,0x55493031u);
        }else if(kind=="loot" || kind=="loot_items"){
            fixture=kind;
            LootContainer container{};container.entryCount=PirateUi::LootSlotCount;
            std::vector<int> fixtureItems;
            for(int item:g_game.inventory)if(IsValidItemIndex(item))fixtureItems.push_back(item);
            for(int i=0;i<container.entryCount;++i){
                auto& entry=container.entries[static_cast<std::size_t>(i)];
                entry.kind=LootEntryKind::Gold;entry.amount=i+1;entry.revealed=true;
                if(kind=="loot_items" && !fixtureItems.empty()){
                    entry.kind=LootEntryKind::Item;
                    entry.itemIndex=fixtureItems[static_cast<std::size_t>(i)%fixtureItems.size()];
                    entry.revealed=i<6;
                }
            }
            g_game.lootContainers.push_back(container);
            PirateLootInputOriginalCpu::Open(static_cast<int>(g_game.lootContainers.size()-1),hwnd);
        }else if(kind=="buffs"){
            fixture=kind;g_game.playerMorale=1.0f;
            g_game.playerRagePotionTimer=g_game.playerToughnessPotionTimer=18.0f;
            g_game.playerStaminaPotionTimer=g_game.playerFireEnchantTimer=g_game.playerLightningEnchantTimer=18.0f;
        }else if(kind=="cloud_alternative"){
            std::string error;
            fixture=CloudBrushAlternative::LoadOrCreate(error)?"cloud_alternative":"cloud_alternative_failed";
        }else if(kind=="swim"){
            fixture="swim_unavailable";
            for(int index=0;index<16;++index){
                const float angle=index*kPi/8.f;
                XMFLOAT3 point=g_game.shipPosition;
                point.x+=40.f*std::cos(angle);point.z+=40.f*std::sin(angle);
                point.y=PlayerSwimDecisionWaterY(point)+kSwimSurfaceOffset;
                IslandSurfaceHit terrain;
                if(QueryWorldSwimmingTerrainSurface(point,terrain)&&terrain.position.y>point.y-.4f)continue;
                EnterWorldSwimming(point,false);
                if(IsWorldSwimmingInWater()){fixture=kind;break;}
            }
        }else if(kind=="interaction_cabin"||kind=="interaction_helm"){
            fixture=kind;g_game.mode=PlayerMode::DeckWalk;g_game.shipArea=ShipArea::Deck;
            g_game.shipAnchorDeployed=true;g_game.shipAnchorDrop=1;
            g_game.shipVelocity={0,0};g_game.shipSpeed=0;
            XMFLOAT3 target=kind=="interaction_cabin"?CabinMenuEntrance():ShipHelmLocalPosition();
            target.z+=kind=="interaction_cabin"?.30f:.40f;
            SyncCaptainShipLocalFromWorld(ShipVisualLocalToWorld(target,g_game.shipPosition,g_game.shipYaw));
            SyncCaptainWorldFromShipLocal();
        }else if(kind=="interaction_loot"||kind=="interaction_multiple"){
            fixture=kind;g_game.mode=PlayerMode::DeckWalk;g_game.shipArea=ShipArea::Deck;
            const auto position=CaptainWorldPosition();
            const int count=kind=="interaction_multiple"?4:1;
            for(int i=0;i<count;++i){
                LootContainer container{};container.position=position;
                container.position.x+=.60f+float(i)*.12f;container.position.z+=.30f;
                container.entryCount=1;container.entries[0].kind=LootEntryKind::Gold;
                container.entries[0].amount=1;container.entries[0].revealed=true;
                g_game.lootContainers.push_back(container);
            }

        }else if(kind=="crew"){
            fixture=kind;BeginCrewNarrative(0);
        }else if(kind=="roster"){
            fixture=kind;
            while(ActiveCrewCount()<8){
                SceneRecruit recruit{};recruit.level=2;
                recruit.workPriority=static_cast<CrewWorkPriority>(ActiveCrewCount()%7);
                std::snprintf(recruit.name,sizeof(recruit.name),"QA MATE %d",ActiveCrewCount()+1);
                if(!AddCrewMemberFromRecruit(recruit))break;
            }
        }else if(kind=="board_preview" && Quiet::HiddenTest()){
            // Layout test only. The real island needs a lit, loaded port instance.
            g_game.questBoard.open=true;g_game.questBoard.selection=0;fixture=kind;
        }else if(kind=="forms_preview" && Quiet::HiddenTest()){
            // Open the real wheel without taking desktop focus or warping the user's cursor.
            PirateColossusFormWheel::open=true;PirateColossusFormWheel::hovered=-1;fixture=kind;
        }else if(kind=="board"){
            fixture="board_unavailable";
            if(HomePortNoticeBoardIsAvailable()){
                g_game.captainPosition=HomePortNoticeBoardWorldPosition();
                if(BeginHomePortNoticeBoardNarrative())fixture=kind;
            }
        }else if(kind=="chest"){
            fixture=kind;
            for(std::size_t i=0;i<g_game.shipStations.size();++i)
                if(g_game.shipStations[i].kind==ShipStationKind::StorageChest){UseShipStation(i,-1);break;}
        }else if(kind=="cabin"||kind=="cabin_stock"){
            fixture=kind;g_game.mode=PlayerMode::DeckWalk;g_game.shipArea=ShipArea::Deck;
            if(kind=="cabin_stock"){
                g_game.ship.fish=2;g_game.ship.food=10;
                g_game.playerHunger=.25f;g_game.stamina=.25f;g_game.playerMorale=.5f;
            }
            g_game.shipAnchorDeployed=true;g_game.shipAnchorDrop=1;
            g_game.shipVelocity={0,0};g_game.shipSpeed=0;
            SyncCaptainShipLocalFromWorld(ShipVisualLocalToWorld(CabinMenuEntrance(),g_game.shipPosition,g_game.shipYaw));
            SyncCaptainWorldFromShipLocal();
            OpenCabinMenu();
        }
    }else if(action=="interaction_point" && Quiet::HiddenTest()){
        for(const auto& target:GatherNearbyWalkInteractionCandidates()){
            float x=0,y=0;
            if(!PirateInteractionPrompt::Project(target,x,y))continue;
            PirateUiValidationInput::Send(hwnd,WM_MOUSEMOVE,0,MAKELPARAM(int(x*g_renderer.width),int(y*g_renderer.height)));
            break;
        }
    }else if(action=="interaction_look"||action=="interaction_away"){
        int kind=-1;input>>kind;
        const auto candidates=GatherNearbyWalkInteractionCandidates();
        const auto found=std::find_if(candidates.begin(),candidates.end(),[&](const auto& target){return kind<0||int(target.kind)==kind;});
        XMFLOAT3 point{};
        if(found!=candidates.end()&&WalkInteractionWorldPoint(*found,point)){
            auto eye=CaptainVisualBasePosition();eye.y+=kCaptainEyeHeight;
            const float dx=point.x-eye.x,dy=point.y-eye.y,dz=point.z-eye.z;
            g_game.firstPerson=true;
            g_game.camera.yaw=std::atan2(dx,dz)+(action=="interaction_away"?XM_PI:0.f);
            g_game.camera.pitch=ClampCameraPitch(std::atan2(dy,std::max(.001f,std::sqrt(dx*dx+dz*dz))));
            g_game.cameraDesiredInitialized=false;
        }
    }else if(action=="quit"){PostMessageW(hwnd,WM_CLOSE,0,0);}
    const auto uiTargets=GatherWalkInteractionTargets();
    WalkInteractionTarget uiSelected{};
    bool uiFound=false;
    for(const auto& target:uiTargets)if(target.key==g_selectedWalkInteractionKey){uiSelected=target;uiFound=true;break;}
    float uiAnchorX=.5f,uiAnchorY=.64f;
    const bool uiProjected=uiFound&&PirateInteractionPrompt::Project(uiSelected,uiAnchorX,uiAnchorY);
    std::ofstream output(directory/L"state.json");
    output<<"{\"request\":"<<request<<",\"flow\":"<<int(g_game.flow)
        <<",\"language\":"<<int(g_gameLanguage)<<",\"width\":"<<g_renderer.width<<",\"height\":"<<g_renderer.height
        <<",\"inventory\":"<<g_game.inventoryOpen<<",\"tab\":"<<g_game.inventoryTab
        <<",\"pause\":"<<g_game.pauseMenuOpen<<",\"cabin\":"<<g_cabinMenu.open
        <<",\"naval\":"<<g_navalTestActive<<",\"text_tiles\":"<<PirateUiText::cache.size()
        <<",\"text_bytes\":"<<PirateUiText::bytes<<",\"text_hits\":"<<PirateUiText::hits
        <<",\"text_misses\":"<<PirateUiText::misses
        <<",\"main_ui_progress\":"<<MainMenuUiIntroProgress()
        <<",\"foreground\":"<<(GetForegroundWindow()==hwnd)
        <<",\"music_x\":"<<g_audio.menuMusicPlayerLeft<<",\"music_y\":"<<g_audio.menuMusicPlayerTop
        <<",\"cloud_brush_enabled\":"<<CloudBrush::enabled
        <<",\"cloud_rotation_phase\":"<<CloudBrush::rotationPhase
        <<",\"cloud_rotation_speed\":"<<CloudBrush::rotationSpeed
        <<",\"cloud_storm\":"<<CloudBrush::storm
        <<",\"cloud_render_active\":"<<CloudBrush::renderActive
        <<",\"cloud_has_paint\":"<<CloudBrush::layout->hasPaint
        <<",\"cloud_thunder_active\":"<<CloudThunder::wasActive
        <<",\"cloud_thunder_cooldown\":"<<CloudThunder::cooldown
        <<",\"cloud_sample_sequence\":"<<CloudThunder::selectionSequence
        <<",\"audio_active\":"<<g_audio.appActive
        <<",\"cannon_pcm_ready\":"<<ExplosionPcmAudio::ready
        <<",\"cannon_pcm_starts\":"<<ExplosionPcmAudio::starts
        <<",\"cannon_pcm_failures\":"<<ExplosionPcmAudio::failures
        <<",\"cannon_pcm_playing\":"<<std::count_if(g_audio.explosionSfxChannels.begin(),g_audio.explosionSfxChannels.end(),[](const auto& c){return c.playing&&c.pcmVoice;})
        <<",\"naval_setup_player_kind\":"<<g_navalTestConfig.playerShipKind
        <<",\"naval_setup_enemy_kind\":"<<g_navalTestConfig.enemyShipKind
        <<",\"naval_setup_player_guns\":"<<g_navalTestConfig.cannonPairs
        <<",\"naval_setup_enemy_guns\":"<<g_navalTestConfig.enemyCannons
        <<",\"cloud_lightning_events\":"<<g_game.lightningEventCounter
        <<",\"cloud_thunder_file\":"<<AudioFileExists(CloudThunder::path)
        <<",\"cloud_thunder_playing\":"<<std::count_if(g_audio.explosionSfxChannels.begin(),g_audio.explosionSfxChannels.end(),[](const auto& channel){return channel.playing&&channel.path==CloudThunder::path;})
        <<",\"swimming\":"<<IsWorldSwimmingInWater()
        <<",\"quest_selection\":"<<g_game.questBoard.selection
        <<",\"appearance\":["<<g_game.appearance.hat<<","<<g_game.appearance.beard<<","<<g_game.appearance.shirt<<","<<g_game.appearance.pants<<"]"
        <<",\"blocked_native\":"<<PirateUiValidationInput::blockedNative
        <<",\"interaction_candidates\":"<<GatherNearbyWalkInteractionCandidates().size()
        <<",\"interaction_count\":"<<uiTargets.size()
        <<",\"interaction_selected_key\":"<<g_selectedWalkInteractionKey
        <<",\"interaction_kind\":"<<(uiFound?int(uiSelected.kind):0)
        <<",\"interaction_hold\":"<<(uiFound&&uiSelected.hold)
        <<",\"interaction_projected\":"<<uiProjected
        <<",\"interaction_anchor_x\":"<<uiAnchorX<<",\"interaction_anchor_y\":"<<uiAnchorY
        <<",\"interaction_progress\":"<<g_game.sailHoldProgress
        <<",\"interaction_label\":\""<<(uiFound?uiSelected.label:"")<<"\""
        <<",\"fixture\":\""<<fixture<<"\",\"gold\":"<<g_game.ship.gold
        <<",\"shop\":"<<g_game.shopOpen<<",\"loot\":"<<g_game.lootContainerOpen
        <<",\"narrative\":"<<g_game.narrative.open
        <<",\"crew_selection\":"<<g_game.crewSelection
        <<",\"selected_crew_duty\":"<<(g_game.crewSelection>=0&&g_game.crewSelection<ActiveCrewCount()?int(g_game.crewMembers[g_game.crewSelection].workPriority):-1)
        <<",\"selected_crew_points\":"<<(g_game.crewSelection>=0&&g_game.crewSelection<ActiveCrewCount()?g_game.crewMembers[g_game.crewSelection].statPoints:-1)
        <<",\"selected_crew_strength\":"<<(g_game.crewSelection>=0&&g_game.crewSelection<ActiveCrewCount()?g_game.crewMembers[g_game.crewSelection].strength:-1)
        <<",\"crew_count\":"<<ActiveCrewCount()<<",\"materials\":"<<g_game.shipMaterials
        <<",\"cabin_tab\":"<<g_cabinMenu.tab<<",\"cabin_view\":"<<int(g_cabinMenu.view)
        <<",\"gdi_objects\":"<<GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)
        <<",\"mode\":"<<int(g_game.mode)<<",\"pause_tab\":"<<g_game.pauseMenuTab
        <<",\"first_person\":"<<g_game.firstPerson
        <<",\"melee_active\":"<<g_game.playerMeleeActive<<",\"melee_armed\":"<<g_game.playerMeleeArmed
        <<",\"melee_serial\":"<<g_game.playerMeleeAttackSerial
        <<",\"melee_time\":"<<g_game.playerMeleeTimer<<",\"melee_duration\":"<<g_game.playerMeleeDuration
        <<",\"guard_blend\":"<<g_game.playerGuardBlend
        <<",\"food\":"<<g_game.ship.food<<",\"fish\":"<<g_game.ship.fish
        <<",\"fed\":"<<g_game.playerHunger<<",\"stamina\":"<<g_game.stamina<<",\"morale\":"<<g_game.playerMorale
        <<",\"cabin_job\":"<<int(g_cabinMenu.job)<<",\"map_weather\":"<<g_game.mapWeatherOpen
        <<",\"command_wheel\":"<<g_navalWheel.open<<",\"form_wheel\":"<<PirateColossusFormWheel::open
        <<",\"command_revision\":"<<g_navalCommand.revision
        <<",\"storage_open\":"<<g_game.storageChestOpen
        <<",\"quest_open\":"<<g_game.questBoard.open
        <<",\"colossus_form\":"<<int(PirateColossusFormWheel::Current())
        <<",\"name_units\":"<<std::wcslen(g_game.captainName)
        <<",\"native_edit\":"<<(g_captainNameInput.Window()!=nullptr)
        <<",\"native_edit_units\":"<<(g_captainNameInput.Window()?GetWindowTextLengthW(g_captainNameInput.Window()):0)
        <<",\"name_input_path\":\""<<nameInputPath<<"\""
        <<",\"map_zoom\":"<<g_game.mapViewZoom<<",\"map_x\":"<<g_game.mapViewOffsetX<<",\"map_z\":"<<g_game.mapViewOffsetZ
        <<",\"debug_open\":"<<g_game.debugPanelOpen
        <<",\"workbench_page\":"<<g_game.debugPanelPage<<",\"workbench\":"<<PirateGraphics::workbench.open
        <<",\"music_minimized\":"<<g_audio.menuMusicPlayerMinimized<<",\"music_paused\":"<<g_audio.menuMusicPaused
        <<",\"music_volume\":"<<g_game.musicVolume
        <<",\"attribute_points\":"<<g_game.playerStats.statPoints
        <<",\"attribute_pending\":"<<PendingCaptainAttributeTotal()
        <<",\"strength\":"<<g_game.playerStats.strength
        <<",\"composition_units\":"<<std::wcslen(g_game.captainNameComposition)
        <<",\"crew_duty\":"<<(g_cabinMenu.crew>=0&&g_cabinMenu.crew<ActiveCrewCount()?int(g_game.crewMembers[g_cabinMenu.crew].workPriority):-1)
        <<",\"crew_melee\":"<<(g_cabinMenu.crew>=0&&g_cabinMenu.crew<ActiveCrewCount()?g_game.crewEquipment[g_cabinMenu.crew].melee:-1)
        <<",\"crew_ranged\":"<<(g_cabinMenu.crew>=0&&g_cabinMenu.crew<ActiveCrewCount()?g_game.crewEquipment[g_cabinMenu.crew].ranged:-1)
        <<",\"shop_selected\":"<<g_game.shopSelection
        <<",\"dragging\":"<<g_game.inventoryDragging
        <<",\"storage_hash\":"<<PirateInventoryDropTransactionOriginalCpu::InventoryStorageSignatureCpu(g_game)
        <<",\"inventory_items\":[";
    bool separator=false;
    for(std::size_t i=0;i<g_game.inventory.size();++i){
        if(g_game.inventory[i]<0)continue;
        if(separator)output<<",";separator=true;
        output<<"["<<i<<","<<g_game.inventory[i]<<","<<g_game.inventoryCharges[i]
            <<","<<g_game.inventoryGridX[i]<<","<<g_game.inventoryGridY[i]
            <<","<<g_game.inventoryGridRotated[i]<<","<<g_game.inventoryContainer[i]<<"]";
    }
    output<<"]}";
}
}
