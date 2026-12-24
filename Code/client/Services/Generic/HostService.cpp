#include <TiltedOnlinePCH.h>

#include <Services/HostService.h>

#ifndef _WINSOCKAPI_
#include <winsock2.h>
#endif

namespace
{
// Two servers can share the port without an error, and then each one gets a part of the players
bool IsServerPortTaken() noexcept
{
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
        return false;

    bool isTaken = false;
    // The server listens on IPv4 and IPv6 at once, only a socket that does the same notices it. These have no names in
    // the first version of Winsock, which the precompiled header comes with.
    constexpr int cAfInet6 = 23;
    constexpr int cIpProtoIpv6 = 41;
    constexpr int cIpv6Only = 27;
    constexpr int cExclusiveAddressUse = ~SO_REUSEADDR;
    struct Address
    {
        uint16_t Family;
        uint16_t Port;
        uint32_t Rest[6];
    };
    static_assert(sizeof(Address) == 28);

    const SOCKET cSocket = socket(cAfInet6, SOCK_DGRAM, IPPROTO_UDP);
    if (cSocket != INVALID_SOCKET)
    {
        const int cNo = 0;
        const int cYes = 1;
        setsockopt(cSocket, cIpProtoIpv6, cIpv6Only, reinterpret_cast<const char*>(&cNo), sizeof(cNo));
        setsockopt(cSocket, SOL_SOCKET, cExclusiveAddressUse, reinterpret_cast<const char*>(&cYes), sizeof(cYes));

        const Address cAddress{cAfInet6, htons(10578)};
        if (bind(cSocket, reinterpret_cast<const sockaddr*>(&cAddress), sizeof(cAddress)) != 0)
            isTaken = WSAGetLastError() == WSAEADDRINUSE || WSAGetLastError() == WSAEACCES;
        closesocket(cSocket);
    }

    WSACleanup();
    return isTaken;
}
} // namespace

bool HostService::LaunchServer() noexcept
{
    static HANDLE s_process = nullptr;
    if (s_process && WaitForSingleObject(s_process, 0) == WAIT_TIMEOUT)
        return true;

    if (IsServerPortTaken())
    {
        spdlog::info("A server is running already, joining that one");
        return true;
    }

    const auto cGamePath = TiltedPhoques::GetPath();
    const auto cExePath = cGamePath / "SkyrimTogetherServer.exe";
    // The server keeps its config and logs in the working directory
    const auto cWorkPath = cGamePath / "server";

    std::error_code ec;
    std::filesystem::create_directories(cWorkPath, ec);

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_SHOWMINNOACTIVE;
    PROCESS_INFORMATION process{};

    // It needs a console of its own, the server reads commands from it
    if (!CreateProcessW(cExePath.c_str(), nullptr, nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE | CREATE_SUSPENDED, nullptr, cWorkPath.c_str(), &startup, &process))
    {
        spdlog::error("Could not start the server, error {}", GetLastError());
        return false;
    }

    static HANDLE s_job = []()
    {
        HANDLE job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
        return job;
    }();
    AssignProcessToJobObject(s_job, process.hProcess);

    ResumeThread(process.hThread);
    CloseHandle(process.hThread);
    if (s_process)
        CloseHandle(s_process);
    s_process = process.hProcess;

    spdlog::info("Started the server, pid {}", process.dwProcessId);
    return true;
}

std::string HostService::GetAddress() noexcept
{
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
        return {};

    std::string address;
    char name[256]{};
    const hostent* cpHost = gethostname(name, sizeof(name)) == 0 ? gethostbyname(name) : nullptr;
    for (int i = 0; cpHost && cpHost->h_addrtype == AF_INET && cpHost->h_addr_list[i]; ++i)
    {
        const auto* cpBytes = reinterpret_cast<const uint8_t*>(cpHost->h_addr_list[i]);
        const bool cIsTailscale = cpBytes[0] == 100 && (cpBytes[1] & 0xC0) == 64;
        if (address.empty() || cIsTailscale)
            address = fmt::format("{}.{}.{}.{}", cpBytes[0], cpBytes[1], cpBytes[2], cpBytes[3]);
        if (cIsTailscale)
            break;
    }

    WSACleanup();
    return address;
}
