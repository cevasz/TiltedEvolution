#include <TiltedOnlinePCH.h>

#include <Services/HostService.h>

// Its header doesn't go along with the first version of Winsock, which the precompiled header comes with
#pragma comment(lib, "iphlpapi.lib")
extern "C" DWORD WINAPI GetExtendedUdpTable(void* apTable, DWORD* apSize, BOOL aOrder, ULONG aFamily, int aTableClass, ULONG aReserved);

namespace
{
// Two servers can share the port without an error, and then each one gets a part of the players.
// Looked up instead of tried out: a game that listens on a port has Windows ask about the firewall.
bool IsServerPortTaken() noexcept
{
    constexpr uint16_t cPort = 10578;
    constexpr int cUdpTableBasic = 0;

    // The size of a row in DWORDs, the port is the last one of them
    for (const auto& [cFamily, cRowSize] : {std::pair<ULONG, size_t>{2, 2}, std::pair<ULONG, size_t>{23, 6}})
    {
        DWORD size = 0;
        GetExtendedUdpTable(nullptr, &size, FALSE, cFamily, cUdpTableBasic, 0);
        // Some more in case a port was opened in between
        size += 1024;
        std::vector<DWORD> table(size / sizeof(DWORD) + 1);
        if (GetExtendedUdpTable(table.data(), &size, FALSE, cFamily, cUdpTableBasic, 0) != NO_ERROR)
            continue;

        for (size_t i = 0; i < table[0]; ++i)
        {
            if (_byteswap_ushort(static_cast<uint16_t>(table[(i + 1) * cRowSize])) == cPort)
                return true;
        }
    }

    return false;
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
