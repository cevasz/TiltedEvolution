#pragma once

struct World;
struct Actor;
struct TransportService;
struct UpdateEvent;
struct ConnectedEvent;

/**
 * @brief Lets friends live through the game's intro together.
 *
 * They meet in a lobby from the main menu, and start a new game at the same time. The intro is scripted from start to
 * end, so each player runs their own: only the players are synced until it's over, no NPCs, quests or objects.
 */
struct IntroService
{
    IntroService(World& aWorld, entt::dispatcher& aDispatcher, TransportService& aTransport) noexcept;
    ~IntroService() noexcept = default;

    TP_NOCOPYMOVE(IntroService);

    // Whether the intro is under way, from the cart ride until leaving the cave
    [[nodiscard]] bool IsRunning() const noexcept { return m_running; }

    // Leaves the main menu for a new game, and joins the server again once on the cart
    void StartJourney() noexcept;

    // Keeps a remote player on the free seat of the local cart. Everyone's cart is a bit ahead or behind, so the
    // position they send would leave them floating next to it. Returns false when the actor isn't on the cart.
    bool HoldInCart(Actor* apActor, const glm::vec3& acSentPosition) noexcept;
    [[nodiscard]] bool IsHeldInCart(uint32_t aFormId) const noexcept { return m_passengerId != 0 && m_passengerId == aFormId; }

protected:
    void OnUpdate(const UpdateEvent& acEvent) noexcept;
    void OnConnected(const ConnectedEvent&) noexcept;

private:
    World& m_world;
    TransportService& m_transport;

    bool m_running = false;
    bool m_editorOpen = false;
    bool m_onJourney = false;
    bool m_joinPending = false;
    double m_joinTimer = 0.0;

    uint32_t m_passengerId = 0;
    bool m_isSeated = false;
    bool m_hasSeatOffset = false;
    glm::vec3 m_seatOffset{};
    double m_leaveTimer = 0.0;
    double m_delta = 0.0;

    entt::scoped_connection m_updateConnection;
    entt::scoped_connection m_connectedConnection;
};
