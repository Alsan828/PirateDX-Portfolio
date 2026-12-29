#pragma once

// Read-only opt-in observation of a normal voyage. This does not select a
// gameplay/test mode, provide supplies, change input, or advance an encounter.
void RecordNavalVoyageFrame(float elapsed)
{
    struct TraceFile
    {
        HANDLE handle = INVALID_HANDLE_VALUE;
        TraceFile()
        {
            wchar_t value[32768]{};
            const DWORD length = GetEnvironmentVariableW(L"PIRATEDX_NAVAL_VOYAGE_TRACE", value, 32768);
            if (!length || length >= 32768) return;
            const std::filesystem::path requested(value);
            std::error_code error;
            if (!requested.is_absolute() || !std::filesystem::is_directory(requested.parent_path(), error) || error)
                return;
            // Never truncate an existing trace, save or arbitrary file, even
            // if the environment variable accidentally points at one.
            handle = CreateFileW(requested.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
                nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        }
        ~TraceFile() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
    };
    static TraceFile file;
    if (file.handle == INVALID_HANDLE_VALUE) return;
    static float clock = 0.0f, next = 0.0f;
    static int lastPhase = -1;
    static bool header = false;
    clock += std::max(0.0f, elapsed);
    const int phase = static_cast<int>(g_game.shipBattlePhase);
    if (clock < next && phase == lastPhase) return;
    next = clock + 0.5f;
    lastPhase = phase;
    std::ostringstream out;
    if (!header)
    {
        out << "seconds\tflow\ttemporary\tmode\tphase\tencounter\thull\thealth\tx\tz\tyaw\tspeed"
            "\tenemy_hull\tenemy_range\tround\tprojectiles\tconnection\tcan_finish\tclaims\toutcomes\tgold"
            "\tsave_block\tcaptain_support\tready_port\tready_starboard\tcrew_tasks"
            "\tcaptain_x\tcaptain_y\tcaptain_z\tship_crew_health\tenemy_living\tenemy_x\tenemy_z\tenemy_yaw"
            "\thelm_sequence\thelm_status\n";
        header = true;
    }
    int enemyHull = 0;
    float nearest = 99999.0f;
    for (const auto& enemy : g_game.enemyShips)
        if (enemy.active)
        {
            enemyHull += std::max(0, enemy.hull);
            nearest = std::min(nearest, ShipBattleEnemyDistance(enemy));
        }
    out << clock << '\t' << static_cast<int>(g_game.flow) << '\t' << PirateSave::IsTemporaryVoyage()
        << '\t' << static_cast<int>(g_game.mode) << '\t' << phase << '\t' << g_formalNavalEncounterId
        << '\t' << g_game.ship.hull << '\t' << g_game.playerHealth << '\t' << g_game.shipPosition.x
        << '\t' << g_game.shipPosition.z << '\t' << g_game.shipYaw << '\t' << g_game.shipSpeed
        << '\t' << enemyHull << '\t' << nearest << '\t' << g_game.ship.roundShot
        << '\t' << g_game.projectiles.size() << '\t' << static_cast<int>(g_navalConnection.phase)
        << '\t' << CanCompleteFormalNavalSession() << '\t' << g_game.progression.claimed.size()
        << '\t' << g_game.progression.encounters.size() << '\t' << g_game.ship.gold
        << '\t' << static_cast<int>(PirateProgression::CheckSave(PirateSave::CurrentSaveSafety()))
        << '\t' << g_navalCaptainLocation.supportedShip
        << '\t' << NavalReadyCannonCount(BroadsideSide::Port)
        << '\t' << NavalReadyCannonCount(BroadsideSide::Starboard) << '\t';
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        const auto& task = g_navalCrewTasks[static_cast<size_t>(i)];
        out << i << ':' << static_cast<int>(task.state) << ':' << task.stationId << ',';
    }
    int crewHealth = 0, enemiesAlive = 0;
    for (int i = 0; i < ActiveCrewCount(); ++i) crewHealth += g_game.crewMembers[static_cast<size_t>(i)].health;
    for (const auto& actor : g_game.footUnits)
        if (actor.team == UnitTeam::Enemy && actor.alive && actor.health > 0 && actor.hostile) ++enemiesAlive;
    out << '\t' << g_game.captainPosition.x << '\t' << g_game.captainPosition.y << '\t' << g_game.captainPosition.z
        << '\t' << crewHealth << '\t' << enemiesAlive << '\t' << g_game.enemyShips[0].worldPosition.x
        << '\t' << g_game.enemyShips[0].worldPosition.z << '\t' << g_game.enemyShips[0].yaw
        << '\t' << NavalHelmReplay::seen << '\t' << NavalHelmReplay::status << '\n';
    const std::string bytes = out.str();
    DWORD written = 0;
    if (!WriteFile(file.handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) || written != bytes.size())
    {
        CloseHandle(file.handle);
        file.handle = INVALID_HANDLE_VALUE;
    }
}
