#include <TiltedOnlinePCH.h>

#include <Services/SessionService.h>

#include <Services/HostService.h>
#include <Services/OverlayService.h>
#include <Services/PartyService.h>
#include <Services/TransportService.h>

#include <Events/ConnectionErrorEvent.h>
#include <Events/UpdateEvent.h>

#include <OverlayApp.hpp>
#include <World.h>

#include <random>

namespace
{
constexpr char cOwnEndpoint[] = "127.0.0.1:10578";
constexpr std::chrono::milliseconds cTimeAtOwnServer{8000};
constexpr std::chrono::milliseconds cTimeAtFriendsServer{5000};
// Keeps two friends from visiting each other in step forever
constexpr int cMaxExtraTime = 2000;
// In the game one side gives up well before the other, or both would end up hosting when they start together
constexpr std::chrono::milliseconds cTimeUntilHosting[]{std::chrono::milliseconds{9000}, std::chrono::milliseconds{4000}};
// Even so both may have ended up hosting. By the end of this the friend has surely decided, so they take turns to look
// again: a firewall may let only one of them in
constexpr std::chrono::milliseconds cTimeAlone[]{std::chrono::milliseconds{22000}, std::chrono::milliseconds{10000}};
} // namespace

SessionService::SessionService(World& aWorld, entt::dispatcher& aDispatcher, TransportService& aTransport) noexcept
    : m_world(aWorld)
    , m_transport(aTransport)
{
    m_updateConnection = aDispatcher.sink<UpdateEvent>().connect<&SessionService::OnUpdate>(this);
    m_connectionErrorConnection = aDispatcher.sink<ConnectionErrorEvent>().connect<&SessionService::OnConnectionError>(this);
}

void SessionService::Meet(const std::string& acFriendEndpoint) noexcept
{
    m_friendEndpoint = acFriendEndpoint;
    m_isLobby = m_world.GetOverlayService().IsInMainMenu();
    m_isMeeting = true;

    // Any order both sides agree on works
    const bool cIsFirst = HostService::GetAddress() + ":" < m_friendEndpoint;
    m_canLookAgain = true;
    m_timeAlone = cTimeAlone[cIsFirst];
    if (!m_isLobby)
    {
        Visit(false);
        m_leaveTime = std::chrono::steady_clock::now() + cTimeUntilHosting[cIsFirst];
        return;
    }

    HostService::LaunchServer();
    Visit(cIsFirst);

    // From here on it's waiting, whichever server that's on
    m_world.GetOverlayService().GetOverlayApp()->ExecuteAsync("connect");
}

void SessionService::Visit(const bool aOwnServer) noexcept
{
    static std::minstd_rand s_random{std::random_device{}()};

    m_atOwnServer = aOwnServer;
    m_leaveTime = std::chrono::steady_clock::now() + (aOwnServer ? cTimeAtOwnServer : cTimeAtFriendsServer) + std::chrono::milliseconds(s_random() % cMaxExtraTime);

    spdlog::info("Looking for the friend at {}", aOwnServer ? "the own server" : "their server");
    m_transport.Join(aOwnServer ? cOwnEndpoint : m_friendEndpoint, "", m_isLobby);
}

void SessionService::Update() noexcept
{
    if (!m_isMeeting)
        return;

    const bool cIsAlone = m_atOwnServer && m_world.GetPartyService().GetPartyMembers().size() < 2;
    if (!m_isLobby && ((m_transport.IsOnline() && !cIsAlone) || m_world.GetOverlayService().IsInMainMenu()))
    {
        Stop();
        return;
    }

    if (std::chrono::steady_clock::now() < m_leaveTime)
        return;

    if (m_isLobby)
    {
        Visit(!m_atOwnServer);
        return;
    }

    if (m_atOwnServer)
    {
        m_canLookAgain = false;
        Visit(false);
        return;
    }

    // Playing already, so wait at the own server instead of leaving the world again and again
    HostService::LaunchServer();
    auto pArguments = CefListValue::Create();
    pArguments->SetString(0, HostService::GetAddress());
    m_world.GetOverlayService().GetOverlayApp()->ExecuteAsync("hostAddress", pArguments);
    Visit(true);
    m_leaveTime = std::chrono::steady_clock::now() + m_timeAlone;
    if (!m_canLookAgain)
        Stop();
}
