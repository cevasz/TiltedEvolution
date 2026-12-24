#pragma once

struct World;
struct Actor;
struct TransportService;
struct UpdateEvent;
struct ConnectedEvent;
struct TESObjectREFR;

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

    // Others keep seeing the bag over the player's head until the new look and name are settled
    [[nodiscard]] bool IsEditingCharacter() const noexcept { return m_editorOpen; }

    // Leaves the main menu for a new game, and joins the server again once on the cart
    void StartJourney(bool aWithFriend) noexcept;

    // Starts the new game. The world loads during this call and queues tasks, so it can't be a task itself
    void RunMainMenuUpdates() noexcept;

    // Keeps a remote player on the free seat of the local cart. Everyone's cart is a bit ahead or behind, so the
    // position they send would leave them floating next to it. Returns false when the actor isn't on the cart.
    bool HoldInCart(Actor* apActor, const glm::vec3& acSentPosition) noexcept;
    // The intro walks everyone along the same marks, which puts a friend's neck right in front of the camera.
    // Gives how far to their right they have to be shown instead.
    [[nodiscard]] glm::vec3 GetSideStep(const glm::vec3& acPosition, float aHeading) const noexcept;
    [[nodiscard]] bool IsHeldInCart(uint32_t aFormId) const noexcept { return m_passengerId != 0 && m_passengerId == aFormId; }

    // The prisoners on the cart wake up two people instead of one: gives the subtitle to show for a line, and has its
    // speaker look at both of them in turn. The voices are recorded, those stay as they are.
    const char* AddressBoth(const Actor* apSpeaker, const char* apSubtitle) noexcept;
    void ShareLook(Actor* apActor) const noexcept;

protected:
    void OnUpdate(const UpdateEvent& acEvent) noexcept;
    void OnConnected(const ConnectedEvent&) noexcept;

private:
    void RemoveBag() noexcept;

    // Everyone's own game puts them on the player's seat. For them to see each other from where the other one sees them,
    // one of the two has to sit on the friend's seat instead.
    void SwapSeats(Actor* apFriend, TESObjectREFR* apCart) noexcept;
    void SeatFriend(Actor* apFriend, TESObjectREFR* apCart) const noexcept;
    [[nodiscard]] bool IsGuestOf(const Actor* apFriend) const noexcept;

    World& m_world;
    TransportService& m_transport;

    bool m_running = false;
    bool m_editorOpen = false;
    bool m_hasBag = false;
    bool m_withFriend = false;
    bool m_startPending = false;
    bool m_joinPending = false;
    double m_joinTimer = 0.0;

    uint32_t m_passengerId = 0;
    bool m_isSeated = false;
    double m_seatTimer = 0.0;
    bool m_isSwapped = false;
    // Where the friend is tied to the cart after swapping
    glm::vec3 m_friendSeat{};
    double m_leaveTimer = 0.0;
    double m_delta = 0.0;

    uint32_t m_speakerId = 0;
    std::chrono::steady_clock::time_point m_speakTime{};

    entt::scoped_connection m_updateConnection;
    entt::scoped_connection m_connectedConnection;
};
