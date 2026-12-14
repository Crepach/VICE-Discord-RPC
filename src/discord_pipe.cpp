#include "discord_pipe.h"

#include <cstring>
#include <vector>

namespace vodka_rpc {
namespace {
constexpr DWORD io_timeout_ms = 1800;
constexpr uint32_t max_payload = 64 * 1024;
}

DiscordPipe::DiscordPipe(HANDLE pipe, HANDLE event) noexcept : pipe_(pipe), event_(event) {}

DiscordPipe::~DiscordPipe() {
    CloseHandle(pipe_);
    CloseHandle(event_);
}

bool DiscordPipe::transfer(bool write, void* buffer, DWORD size) {
    auto* bytes = static_cast<unsigned char*>(buffer);
    const auto deadline = GetTickCount64() + io_timeout_ms;
    while (size != 0) {
        const auto now = GetTickCount64();
        if (now >= deadline)
            return false;
        ResetEvent(event_);
        OVERLAPPED operation{};
        operation.hEvent = event_;
        const BOOL immediate = write ? WriteFile(pipe_, bytes, size, nullptr, &operation)
                                     : ReadFile(pipe_, bytes, size, nullptr, &operation);
        if (!immediate && GetLastError() != ERROR_IO_PENDING)
            return false;
        if (!immediate &&
            WaitForSingleObject(event_, static_cast<DWORD>(deadline - now)) != WAIT_OBJECT_0) {
            CancelIoEx(pipe_, &operation);
            DWORD ignored{};
            // The kernel must finish with this stack buffer and OVERLAPPED before we return.
            GetOverlappedResult(pipe_, &operation, &ignored, TRUE);
            return false;
        }
        DWORD transferred{};
        if (!GetOverlappedResult(pipe_, &operation, &transferred, FALSE) || transferred == 0)
            return false;
        bytes += transferred;
        size -= transferred;
    }
    return true;
}

bool DiscordPipe::send(Opcode opcode, std::string_view payload) {
    static_assert(sizeof(Header) == 8);
    const Header header{opcode, static_cast<uint32_t>(payload.size())};
    std::vector<char> packet(sizeof(header) + payload.size());
    std::memcpy(packet.data(), &header, sizeof(header));
    if (!payload.empty())
        std::memcpy(packet.data() + sizeof(header), payload.data(), payload.size());
    return transfer(true, packet.data(), static_cast<DWORD>(packet.size()));
}

bool DiscordPipe::receive(Json& message) {
    message = nullptr;
    Header header{};
    DWORD available{};
    if (!PeekNamedPipe(pipe_, nullptr, 0, nullptr, &available, nullptr))
        return false;
    if (available < sizeof(header))
        return true;
    if (!transfer(false, &header, sizeof(header)) || header.size > max_payload)
        return false;
    std::string body(header.size, '\0');
    if (!transfer(false, body.data(), header.size))
        return false;

    switch (header.opcode) {
    case Opcode::Ping: return send(Opcode::Pong, body);
    case Opcode::Pong: return true;
    case Opcode::Frame:
        message = Json::parse(body, nullptr, false);
        return message.is_object();
    case Opcode::Close:
    default: return false;
    }
}

bool DiscordPipe::handshake(const std::string& client_id) {
    if (!send(Opcode::Handshake, Json{{"v", 1}, {"client_id", client_id}}.dump()))
        return false;
    const auto deadline = GetTickCount64() + io_timeout_ms;
    while (GetTickCount64() < deadline) {
        Json response;
        if (!receive(response))
            return false;
        if (response.is_object() && response["evt"] == "READY")
            return true;
        if (response.is_object() && response["evt"] == "ERROR")
            return false;
        Sleep(25);
    }
    return false;
}

bool DiscordPipe::set_activity(DWORD pid, const Json& activity, uint64_t nonce) {
    const auto id = std::to_string(nonce);
    const Json request{{"cmd", "SET_ACTIVITY"}, {"nonce", id},
                       {"args", {{"pid", pid}, {"activity", activity}}}};
    if (!send(Opcode::Frame, request.dump()))
        return false;
    const auto deadline = GetTickCount64() + io_timeout_ms;
    while (GetTickCount64() < deadline) {
        Json response;
        if (!receive(response))
            return false;
        if (response.is_object() && response["nonce"] == id)
            return response["cmd"] == "SET_ACTIVITY" && response["evt"] != "ERROR";
        Sleep(25);
    }
    return false;
}

bool DiscordPipe::poll() {
    Json ignored;
    return receive(ignored);
}
}
