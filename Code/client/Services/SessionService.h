#pragma once

struct World;
struct TransportService;
struct UpdateEvent;
struct ConnectionErrorEvent;

/**
 * @brief Brings two friends to the same server when both pick each other, without agreeing on who hosts.
 *
 * In the main menu's lobby both run a server and take turns between their own and the friend's, so they also meet when
 * only one of them can be reached from outside. In the game, whoever doesn't find the friend's server hosts, and one of
 * them looks a second time in case both did.
 */
struct SessionService
{
    SessionService(World& aWorld, entt::dispatcher& aDispatcher, TransportService& aTransport) noexcept;
    ~SessionService() noexcept = default;

    TP_NOCOPYMOVE(SessionService);

    void Meet(const std::string& acFriendEndpoint) noexcept;
    void Stop() noexcept { m_isMeeting = false; }
    [[nodiscard]] bool IsMeeting() const noexcept { return m_isMeeting; }

    void Update() noexcept;

protected:
    void OnUpdate(const UpdateEvent&) noexcept { Update(); }
    void OnConnectionError(const ConnectionErrorEvent&) noexcept { Stop(); }

private:
    void Visit(bool aOwnServer) noexcept;

    World& m_world;
    TransportService& m_transport;

    bool m_isMeeting = false;
    bool m_isLobby = false;
    bool m_atOwnServer = false;
    bool m_canLookAgain = false;
    std::chrono::milliseconds m_timeAlone{};
    std::string m_friendEndpoint{};
    std::chrono::steady_clock::time_point m_leaveTime{};

    entt::scoped_connection m_updateConnection;
    entt::scoped_connection m_connectionErrorConnection;
};
