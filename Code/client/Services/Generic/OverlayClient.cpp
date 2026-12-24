#include <TiltedOnlinePCH.h>

#include <OverlayApp.hpp>
#include <OverlayRenderHandler.hpp>
#include <DInputHook.hpp>

#include <Services/HostService.h>
#include <Services/InputService.h>
#include <Services/OverlayClient.h>
#include <Services/TransportService.h>

#include <Messages/SendChatMessageRequest.h>
#include <Messages/TeleportRequest.h>

#include <Events/SetTimeCommandEvent.h>

#include <World.h>

OverlayClient::OverlayClient(TransportService& aTransport, TiltedPhoques::OverlayRenderHandler* apHandler)
    : TiltedPhoques::OverlayClient(apHandler)
    , m_transport(aTransport)
{
}

OverlayClient::~OverlayClient() noexcept
{
}

bool OverlayClient::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefProcessId source_process, CefRefPtr<CefProcessMessage> message)
{
    if (message->GetName() == "ui-event")
    {
        auto pArguments = message->GetArgumentList();

        auto eventName = pArguments->GetString(0).ToString();
        auto eventArgs = pArguments->GetList(1);

        spdlog::info(eventName);
        spdlog::info(eventArgs->GetString(0).ToString());
        spdlog::info(std::to_string(eventArgs->GetInt(1)));
        spdlog::info(eventArgs->GetString(2).ToString());

#ifndef PUBLIC_BUILD
        LOG(INFO) << "event=ui_event name=" << eventName;
#endif

        if (eventName == "connect")
            ProcessConnectMessage(eventArgs);
        else if (eventName == "disconnect")
            ProcessDisconnectMessage();
        else if (eventName == "hostGame")
            ProcessHostGameMessage();
        else if (eventName == "newCharacter")
            World::Get().GetRunner().Queue([]() { World::Get().GetOverlayService().StartNewCharacter(); });
        else if (eventName == "meet")
        {
            const std::string endpoint = eventArgs->GetString(0).ToString() + ":" + std::to_string(eventArgs->GetInt(1));
            World::Get().GetRunner().Queue([endpoint]() { World::Get().GetSessionService().Meet(endpoint); });
        }
        else if (eventName == "openStash")
            World::Get().GetRunner().Queue([]() { World::Get().GetCoopService().OpenStash(); });
        else if (eventName == "stashDeposit" || eventName == "stashWithdraw")
        {
            const bool cIsDeposit = eventName == "stashDeposit";
            const int32_t cId = eventArgs->GetInt(0);
            const int32_t cCount = eventArgs->GetInt(1);
            World::Get().GetRunner().Queue(
                [cIsDeposit, cId, cCount]()
                {
                    auto& coopService = World::Get().GetCoopService();
                    cIsDeposit ? coopService.Deposit(cId, cCount) : coopService.Withdraw(cId, cCount);
                });
        }
        else if (eventName == "interact")
        {
            const auto cTargetId = static_cast<uint32_t>(eventArgs->GetInt(0));
            const auto cKind = static_cast<InteractionKind>(eventArgs->GetInt(1));
            const auto cValue = static_cast<uint32_t>(eventArgs->GetInt(2));
            World::Get().GetRunner().Queue([cTargetId, cKind, cValue]() { World::Get().GetCoopService().Interact(cTargetId, cKind, cValue); });
        }
        else if (eventName == "startJourney")
            World::Get().GetRunner().Queue([]() { World::Get().GetIntroService().StartJourney(false); });
        else if (eventName == "uiReady")
            World::Get().GetOverlayService().SetReady();
        else if (eventName == "deactivate")
            World::Get().GetRunner().Queue([]() { InputService::SetUIActive(false); });
        else if (eventName == "revealPlayers")
            ProcessRevealPlayersMessage();
        else if (eventName == "sendMessage")
            ProcessChatMessage(eventArgs);
        else if (eventName == "setTime")
            ProcessSetTimeCommand(eventArgs);
        else if (eventName == "launchParty")
            World::Get().GetPartyService().CreateParty();
        else if (eventName == "leaveParty")
            World::Get().GetPartyService().LeaveParty();
        else if (eventName == "createPartyInvite")
        {
            uint32_t aPlayerId = eventArgs->GetInt(0);
            World::Get().GetPartyService().CreateInvite(aPlayerId);
        }
        else if (eventName == "acceptPartyInvite")
        {
            uint32_t aInviterId = eventArgs->GetInt(0);
            // push to main thread because the party service has to check validity of invite thread safely
            World::Get().GetRunner().Queue([aInviterId]() { World::Get().GetPartyService().AcceptInvite(aInviterId); });
        }
        else if (eventName == "kickPartyMember")
        {
            uint32_t aPlayerId = eventArgs->GetInt(0);
            World::Get().GetPartyService().KickPartyMember(aPlayerId);
        }
        else if (eventName == "changePartyLeader")
        {
            uint32_t aPlayerId = eventArgs->GetInt(0);
            World::Get().GetPartyService().ChangePartyLeader(aPlayerId);
        }
        else if (eventName == "teleportToPlayer")
            ProcessTeleportMessage(eventArgs);
        else if (eventName == "toggleDebugUI")
            ProcessToggleDebugUI();
        else if (eventName == "openPlayGuide")
            ProcessOpenPlayGuide();
        else if (eventName == "showHudMessage")
            ProcessShowHudMessage(eventArgs);

        return true;
    }

    return false;
}

void OverlayClient::ProcessConnectMessage(CefRefPtr<CefListValue> aEventArgs)
{
    std::string baseIp = aEventArgs->GetString(0);
    if (baseIp == "localhost")
    {
        baseIp = "127.0.0.1";
    }

    uint16_t port = aEventArgs->GetInt(1) ? aEventArgs->GetInt(1) : 10578;
    const std::string password = aEventArgs->GetString(2);

    std::string endpoint = baseIp + ":" + std::to_string(port);

    World::Get().GetRunner().Queue([endpoint, password] { World::Get().GetTransport().Join(endpoint, password, World::Get().GetOverlayService().IsInMainMenu()); });
}

void OverlayClient::ProcessDisconnectMessage()
{
    World::Get().GetRunner().Queue(
        []()
        {
            if (World::Get().GetSessionService().IsMeeting())
            {
                World::Get().GetSessionService().Stop();
                World::Get().GetOverlayService().GetOverlayApp()->ExecuteAsync("disconnect");
            }
            World::Get().GetTransport().Close();
        });
}

void OverlayClient::ProcessHostGameMessage()
{
    World::Get().GetRunner().Queue(
        []()
        {
            HostService::LaunchServer();

            auto pArguments = CefListValue::Create();
            pArguments->SetString(0, HostService::GetAddress());
            World::Get().GetOverlayService().GetOverlayApp()->ExecuteAsync("hostAddress", pArguments);

            // A server started by hand works too, so try even if this one didn't start
            World::Get().GetTransport().Join("127.0.0.1:10578", "", World::Get().GetOverlayService().IsInMainMenu());
        });
}

void OverlayClient::ProcessRevealPlayersMessage()
{
    SetUIVisible(false);
    World::Get().GetMagicService().StartRevealingOtherPlayers();
}

void OverlayClient::ProcessChatMessage(CefRefPtr<CefListValue> aEventArgs)
{
    std::string contents = aEventArgs->GetString(1).ToString();
    if (!contents.empty())
    {
        SendChatMessageRequest messageRequest;
        messageRequest.MessageType = static_cast<ChatMessageType>(aEventArgs->GetInt(0));
        messageRequest.ChatMessage = contents;

        spdlog::info(L"Send chat message of type {}: '{}' ", messageRequest.MessageType, aEventArgs->GetString(1).ToWString());

        m_transport.Send(messageRequest);
    }
}

void OverlayClient::ProcessSetTimeCommand(CefRefPtr<CefListValue> aEventArgs)
{
    const uint8_t hours = static_cast<uint8_t>(aEventArgs->GetInt(0));
    const uint8_t minutes = static_cast<uint8_t>(aEventArgs->GetInt(1));
    const uint32_t senderId = m_transport.GetLocalPlayerId();
    World::Get().GetDispatcher().trigger(SetTimeCommandEvent(hours, minutes, senderId));
}

void OverlayClient::ProcessTeleportMessage(CefRefPtr<CefListValue> aEventArgs)
{
    TeleportRequest request{};
    request.PlayerId = aEventArgs->GetInt(0);

    m_transport.Send(request);
}

void OverlayClient::ProcessToggleDebugUI()
{
    World::Get().GetDebugService().m_showDebugStuff = !World::Get().GetDebugService().m_showDebugStuff;
}

void OverlayClient::ProcessOpenPlayGuide()
{
    ShellExecuteW(nullptr, L"open", LR"(https://wiki.tiltedphoques.com/tilted-online/general-information/playguide)", nullptr, nullptr, SW_SHOWNORMAL);
}

void OverlayClient::ProcessShowHudMessage(CefRefPtr<CefListValue> aEventArgs)
{
    // Lets the UI show text it translated in the game's own notification area.
    String message(aEventArgs->GetString(0).ToString());
    World::Get().GetRunner().Queue([message]() { Utils::ShowHudMessage(message); });
}

void OverlayClient::SetUIVisible(bool aVisible) noexcept
{
    auto pRenderer = GetOverlayRenderHandler();
    if (!pRenderer)
        return;

    InputService::SetCaptured(aVisible);
    World::Get().GetOverlayService().SetActive(aVisible);
    pRenderer->SetCursorVisible(aVisible);
}
