#include "UdpTransport.h"

#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "SocketTypes.h"
#include "Sockets.h"

#include "sumo/InputPacket.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumoNet, Log, All);

namespace
{
ISocketSubsystem& Sockets()
{
	return *ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
}

bool IsPort(int32 Port)
{
	return Port > 0 && Port <= 65535;
}
}

TUniquePtr<FUdpTransport> FUdpTransport::Host(int32 Port)
{
	TUniquePtr<FUdpTransport> Transport(new FUdpTransport());
	if (IsPort(Port) && Transport->Open(Port))
	{
		UE_LOG(LogSumoNet, Display, TEXT("Waiting for the other player on port %d."), Port);
	}
	else
	{
		UE_LOG(LogSumoNet, Warning, TEXT("Can't use port %d. Another copy may be hosting on it."), Port);
	}
	return Transport;
}

TUniquePtr<FUdpTransport> FUdpTransport::Join(const FString& Address)
{
	TUniquePtr<FUdpTransport> Transport(new FUdpTransport());

	FString Host = Address;
	int32 Port = DefaultPort;
	FString PortText;
	if (Address.Split(TEXT(":"), &Host, &PortText))
	{
		Port = PortText.IsNumeric() ? FCString::Atoi(*PortText) : 0;
	}

	const TSharedRef<FInternetAddr> Other = Sockets().CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	bool bIsAddress = false;
	Other->SetIp(*Host, bIsAddress);
	if (!bIsAddress || !IsPort(Port))
	{
		UE_LOG(LogSumoNet, Warning, TEXT("\"%s\" isn't an address like 192.168.1.20 or 192.168.1.20:7777."), *Address);
		return Transport;
	}
	Other->SetPort(Port);
	Transport->OtherPlayer = Other;
	// Port 0 lets the system pick a free one.
	Transport->Open(0);
	UE_LOG(LogSumoNet, Display, TEXT("Joining %s."), *Other->ToString(true));
	return Transport;
}

bool FUdpTransport::Open(int32 Port)
{
	Socket = Sockets().CreateSocket(NAME_DGram, TEXT("Sumo direct link"), FNetworkProtocolTypes::IPv4);
	if (!Socket)
	{
		return false;
	}
	const TSharedRef<FInternetAddr> Here = Sockets().CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	Here->SetAnyAddress();
	Here->SetPort(Port);
	if (Socket->SetNonBlocking(true) && Socket->Bind(*Here))
	{
		return true;
	}
	Sockets().DestroySocket(Socket);
	Socket = nullptr;
	return false;
}

FUdpTransport::~FUdpTransport()
{
	if (Socket)
	{
		Socket->Close();
		Sockets().DestroySocket(Socket);
	}
}

void FUdpTransport::Send(const uint8* Bytes, std::size_t Size)
{
	if (Socket && OtherPlayer)
	{
		// A packet that can't go out now counts as lost. The next one repeats its contents.
		int32 Sent = 0;
		Socket->SendTo(Bytes, static_cast<int32>(Size), Sent, *OtherPlayer);
	}
}

std::size_t FUdpTransport::Receive(uint8* Buffer, std::size_t Capacity)
{
	if (!Socket)
	{
		return 0;
	}
	const TSharedRef<FInternetAddr> Sender = Sockets().CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	// Skips strangers, errors and empty packets, but never for long. It doesn't ask first
	// whether data is waiting: an empty packet counts as nothing there, and would block the
	// line forever.
	for (int32 Tries = 0; Tries < 64; ++Tries)
	{
		int32 Size = 0;
		const bool bRead = Socket->RecvFrom(Buffer, static_cast<int32>(Capacity), Size, *Sender);
		if (!bRead && Sockets().GetLastErrorCode() == SE_EWOULDBLOCK)
		{
			return 0;
		}
		if (!bRead || Size <= 0)
		{
			continue;
		}
		if (!OtherPlayer)
		{
			sumo::InputPacket Packet;
			if (!sumo::ReadPacket(Buffer, static_cast<std::size_t>(Size), Packet))
			{
				continue;
			}
			OtherPlayer = Sender->Clone();
			UE_LOG(LogSumoNet, Display, TEXT("The other player is at %s."), *Sender->ToString(true));
		}
		if (*Sender == *OtherPlayer)
		{
			bHeardFromOther = true;
			return static_cast<std::size_t>(Size);
		}
	}
	return 0;
}

sumo::LinkState FUdpTransport::State() const
{
	if (!Socket)
	{
		return sumo::LinkState::kFailed;
	}
	return bHeardFromOther ? sumo::LinkState::kConnected : sumo::LinkState::kWaiting;
}
