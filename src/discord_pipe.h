#pragma once

#include <windows.h>
#include <json.hpp>

namespace vodka_rpc {
using Json = nlohmann::json;

class DiscordPipe {
public:
    DiscordPipe(HANDLE pipe, HANDLE event) noexcept;
    ~DiscordPipe();
    DiscordPipe(const DiscordPipe&) = delete;
    DiscordPipe& operator=(const DiscordPipe&) = delete;

    bool handshake(const std::string& client_id);
    bool set_activity(DWORD pid, const Json& activity, uint64_t nonce);
    bool poll();

private:
    enum class Opcode : uint32_t { Handshake, Frame, Close, Ping, Pong };
    struct Header {
        Opcode opcode{};
        uint32_t size{};
    };

    bool transfer(bool write, void* buffer, DWORD size);
    bool send(Opcode opcode, std::string_view payload);
    bool receive(Json& message);

    HANDLE pipe_;
    HANDLE event_;
};
}
