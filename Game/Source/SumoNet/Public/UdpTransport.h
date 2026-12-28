#pragma once

#include "CoreMinimal.h"

#include "sumo/Transport.h"

class FInternetAddr;
class FSocket;

// A direct link between two copies over UDP, for testing. It has no encryption and no way
// through a home router: Epic Online Services takes over in milestone 2.
class SUMONET_API FUdpTransport final : public sumo::Transport
{
public:
	static constexpr int32 DefaultPort = 7777;

	// Waits on a port. The first copy that sends a proper packet becomes the other player,
	// and everyone else is ignored from then on.
	static TUniquePtr<FUdpTransport> Host(int32 Port);

	// Address is an IPv4 address with an optional port, like 192.168.1.20 or
	// 192.168.1.20:7777.
	static TUniquePtr<FUdpTransport> Join(const FString& Address);

	virtual ~FUdpTransport() override;

	virtual void Send(const uint8* Bytes, std::size_t Size) override;
	virtual std::size_t Receive(uint8* Buffer, std::size_t Capacity) override;
	virtual sumo::LinkState State() const override;

private:
	FUdpTransport() = default;

	bool Open(int32 Port);

	FSocket* Socket = nullptr;
	TSharedPtr<FInternetAddr> OtherPlayer;
	bool bHeardFromOther = false;
};
