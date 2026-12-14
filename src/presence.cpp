#include "discord_pipe.h"
#include "shared_gameplay.h"
#include "places.inc"

#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <string>

namespace {
using namespace vodka_rpc;

constexpr auto default_client_id = "1581823566062686361";
constexpr ULONGLONG snapshot_lifetime_ms = 6500;
constexpr ULONGLONG update_interval_ms = 5000;

struct Snapshot {
    Gameplay state{};
    ULONGLONG sampled_at{};
};

enum class VehicleKind { Car, Motorcycle, Bicycle, Watercraft, Helicopter, Airplane, Train, Other };
struct VehicleEntry {
    uint64_t model;
    const char* name;
    VehicleKind kind;
};
#include "vehicles.inc"

struct Settings {
    std::string client_id = default_client_id;
    bool show_character = true;
    bool show_location = true;
    bool show_activity = true;
    bool show_vehicle = true;
    bool show_artwork = true;
};

Settings read_settings() {
    Settings result;
    std::wstring path(32768, L'\0');
    const auto written = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (written == 0 || written >= path.size())
        return result;
    path.resize(written);
    const auto ini = std::filesystem::path(path).parent_path() / L"VodkaDiscordRPC.ini";
    wchar_t id[32]{};
    const auto length = GetPrivateProfileStringW(L"Discord", L"ApplicationId", L"", id, 32, ini.c_str());
    if (length > 0) {
        const bool valid = length >= 17 && length <= 20 &&
            std::all_of(id, id + length, [](wchar_t c) { return c >= L'0' && c <= L'9'; });
        if (valid) {
            result.client_id.clear();
            for (DWORD i = 0; i < length; ++i)
                result.client_id.push_back(static_cast<char>(id[i]));
        } else {
            OutputDebugStringW(L"VodkaDiscordRPC: invalid ApplicationId format. Using the default ID.\n");
        }
    }
    result.show_character = GetPrivateProfileIntW(L"Gameplay", L"ShowCharacter", 1, ini.c_str()) != 0;
    result.show_location = GetPrivateProfileIntW(L"Gameplay", L"ShowLocation", 1, ini.c_str()) != 0;
    result.show_activity = GetPrivateProfileIntW(L"Gameplay", L"ShowActivity", 1, ini.c_str()) != 0;
    result.show_vehicle = GetPrivateProfileIntW(L"Gameplay", L"ShowVehicle", 1, ini.c_str()) != 0;
    result.show_artwork = GetPrivateProfileIntW(L"Discord", L"ShowArtwork", 1, ini.c_str()) != 0;
    return result;
}

const VehicleEntry* find_vehicle(uint64_t model) noexcept {
    const auto entry = std::lower_bound(std::begin(vehicles), std::end(vehicles), model,
        [](const VehicleEntry& vehicle, uint64_t key) { return vehicle.model < key; });
    return entry != std::end(vehicles) && entry->model == model ? entry : nullptr;
}

std::string_view vehicle_activity(VehicleKind kind) noexcept {
    switch (kind) {
    case VehicleKind::Car: return "В машине";
    case VehicleKind::Motorcycle: return "На мотоцикле";
    case VehicleKind::Bicycle: return "На велосипеде";
    case VehicleKind::Watercraft: return "На воде";
    case VehicleKind::Helicopter: return "В вертолёте";
    case VehicleKind::Airplane: return "В самолёте";
    case VehicleKind::Train: return "В поезде";
    default: return "В транспорте";
    }
}

std::string location(const Gameplay& state) {
    if (!state.has_position)
        return {};
    float best = 1400.0f * 1400.0f;
    const PlaceName* nearest{};
    for (const auto& row : kPlaceRows) {
        const auto dx = row.x - state.x;
        const auto dy = row.y - state.y;
        const auto distance = dx * dx + dy * dy;
        if (distance < best) {
            best = distance;
            nearest = &kPlaceNames[row.name];
        }
    }
    if (!nearest)
        return {};
    if (best <= 60.0f * 60.0f && *nearest->landmark)
        return nearest->landmark;
    if (best <= 450.0f * 450.0f && *nearest->district)
        return nearest->district;
    return nearest->area;
}

std::string_view activity_name(Activity activity) noexcept {
    switch (activity) {
    case Activity::Loading: return "Загрузка";
    case Activity::Pause: return "В меню паузы";
    case Activity::Cutscene: return "В кат-сцене";
    case Activity::Mission: return "В сюжетной миссии";
    case Activity::InVehicle: return "В транспорте";
    case Activity::Swimming: return "Плывёт";
    case Activity::OnFoot: return "Исследует Леониду пешком";
    default: return {};
    }
}

void append_field(std::string& line, std::string_view field) {
    if (field.empty())
        return;
    if (!line.empty())
        line += " · ";
    line += field;
}

std::string discord_text(std::string line) {
    // Discord text fields permit up to 128 bytes. Do not cut inside a UTF-8 character.
    if (line.size() > 128) {
        size_t end = 128;
        while (end > 0 && (static_cast<unsigned char>(line[end]) & 0xC0) == 0x80)
            --end;
        line.resize(end);
    }
    return line;
}

Json make_activity(const Settings& settings, const Gameplay& state, int64_t started) {
    const auto* vehicle = state.activity == Activity::InVehicle && settings.show_vehicle
        ? find_vehicle(state.vehicle_model) : nullptr;
    std::string details;
    if (settings.show_activity)
        details = vehicle ? vehicle_activity(vehicle->kind) : activity_name(state.activity);
    if (vehicle)
        append_field(details, vehicle->name);
    if (settings.show_activity && state.activity == Activity::InVehicle && state.in_mission)
        append_field(details, "Миссия");
    if (details.empty())
        details = "GTA VI запущена";

    std::string_view character;
    const char* portrait = nullptr;
    if (settings.show_character && state.character == Character::Jason) {
        character = "Джейсон";
        portrait = "jason";
    } else if (settings.show_character && state.character == Character::Lucia) {
        character = "Люсия";
        portrait = "lucia";
    }
    std::string context(character);
    if (settings.show_location)
        append_field(context, location(state));
    if (context.empty())
        context = "Через VODKA";

    Json activity{{"type", 0}, {"details", discord_text(std::move(details))},
                  {"state", discord_text(std::move(context))}, {"timestamps", {{"start", started}}}};
    if (settings.show_artwork && settings.client_id == default_client_id) {
        activity["assets"] = {{"large_image", "gtavi_3"}, {"large_text", "GTA VI · VODKA"}};
        if (portrait) {
            activity["assets"]["small_image"] = portrait;
            activity["assets"]["small_text"] = character;
        }
    }
    return activity;
}

void run_connection(DiscordPipe& pipe, HANDLE game, SharedGameplay& shared,
                    const Settings& settings, DWORD pid, int64_t started) {
    if (!pipe.handshake(settings.client_id))
        return;
    Snapshot snapshot;
    Json last;
    ULONGLONG next_update{};
    uint64_t nonce = GetTickCount64();
    while (WaitForSingleObject(game, 0) == WAIT_TIMEOUT && pipe.poll()) {
        const auto now = GetTickCount64();
        if (now >= next_update) {
            read_gameplay(shared, snapshot.state, snapshot.sampled_at);
            const auto fresh = snapshot.sampled_at && GetTickCount64() - snapshot.sampled_at <= snapshot_lifetime_ms;
            auto activity = make_activity(settings, fresh ? snapshot.state : Gameplay{}, started);
            if (activity != last) {
                if (!pipe.set_activity(pid, activity, ++nonce)) {
                    OutputDebugStringW(L"VodkaDiscordRPC: Discord did not acknowledge SET_ACTIVITY.\n");
                    return;
                }
                last = std::move(activity);
                next_update = GetTickCount64() + update_interval_ms;
            }
        }
        if (WaitForSingleObject(game, 250) != WAIT_TIMEOUT)
            return;
    }
}

void run(HANDLE game, SharedGameplay& shared, DWORD pid, int64_t started) noexcept {
    try {
        const auto settings = read_settings();
        while (WaitForSingleObject(game, 0) == WAIT_TIMEOUT) {
            for (int i = 0; i < 10; ++i) {
                if (WaitForSingleObject(game, 0) != WAIT_TIMEOUT)
                    return;
                wchar_t name[32]{};
                swprintf_s(name, L"\\\\.\\pipe\\discord-ipc-%d", i);
                const auto handle = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                    OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
                if (handle == INVALID_HANDLE_VALUE)
                    continue;
                const auto event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
                if (!event) {
                    CloseHandle(handle);
                    break;
                }
                DiscordPipe pipe(handle, event);
                run_connection(pipe, game, shared, settings, pid, started);
            }
            if (WaitForSingleObject(game, 3000) != WAIT_TIMEOUT)
                return;
        }
    } catch (...) {
        OutputDebugStringW(L"VodkaDiscordRPC: RPC worker stopped.\n");
    }
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR command, int) {
    constexpr uint64_t filetime_at_epoch = 116444736000000000ULL;
    DWORD pid{};
    unsigned long long created{};
    if (swscanf_s(command, L"%lu %llu", &pid, &created) != 2 || created < filetime_at_epoch)
        return 1;
    const auto game = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!game)
        return 1;
    if (process_creation(game) == created) {
        wchar_t name[96]{};
        mapping_name(name, pid, created);
        if (const auto handle = OpenFileMappingW(FILE_MAP_WRITE, FALSE, name)) {
            if (auto* shared = static_cast<SharedGameplay*>(MapViewOfFile(handle, FILE_MAP_WRITE, 0, 0, sizeof(SharedGameplay)))) {
                const auto started = static_cast<int64_t>((created - filetime_at_epoch) / 10000000ULL);
                run(game, *shared, pid, started);
                UnmapViewOfFile(shared);
            }
            CloseHandle(handle);
        }
    }
    CloseHandle(game);
    return 0;
}
