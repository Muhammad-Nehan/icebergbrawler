#pragma once

#include "../Serialization/PacketSerializer.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#if defined(PLATFORM_WINDOWS)
	#include "Windows/AllowWindowsPlatformTypes.h"
	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif
	#include <winsock2.h>
	#include <ws2tcpip.h>
	#include "Windows/HideWindowsPlatformTypes.h"
#elif defined(_WIN32)
	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif
	#ifndef NOMINMAX
	#define NOMINMAX
	#endif
	#include <winsock2.h>
	#include <ws2tcpip.h>
#endif

namespace IceBrawlerNet
{
	/**
	 * Reusable WinSock2 UDP socket and LAN broadcast discovery helpers.
	 * Note: Include only from .cpp files (never from UHT-processed Unreal headers).
	 */
	namespace UdpUtils
	{
		inline void CloseSocketSafe(SOCKET& Sock) noexcept
		{
			if (Sock != INVALID_SOCKET)
			{
				closesocket(Sock);
				Sock = INVALID_SOCKET;
			}
		}

		inline SOCKET CreateNonBlockingSocket() noexcept
		{
			SOCKET Sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
			if (Sock != INVALID_SOCKET)
			{
				u_long NonBlocking = 1;
				ioctlsocket(Sock, FIONBIO, &NonBlocking);
#if defined(_WIN32)
				// Prevent ICMP Port Unreachable (WSAECONNRESET) from poisoning subsequent UDP recvfrom/select calls
				BOOL bNewBehavior = 0;
				DWORD BytesReturned = 0;
				WSAIoctl(Sock, _WSAIOW(IOC_VENDOR, 12), &bNewBehavior, sizeof(bNewBehavior), nullptr, 0, &BytesReturned, nullptr, nullptr);
#endif
			}
			return Sock;
		}

		inline SOCKET CreateBoundNonBlockingSocket(uint16_t Port) noexcept
		{
			SOCKET Sock = CreateNonBlockingSocket();
			if (Sock == INVALID_SOCKET)
			{
				return INVALID_SOCKET;
			}

			sockaddr_in BindAddr{};
			BindAddr.sin_family = AF_INET;
			BindAddr.sin_addr.s_addr = INADDR_ANY;
			BindAddr.sin_port = htons(Port);

			if (bind(Sock, reinterpret_cast<sockaddr*>(&BindAddr), sizeof(BindAddr)) == SOCKET_ERROR)
			{
				CloseSocketSafe(Sock);
				return INVALID_SOCKET;
			}
			return Sock;
		}

		inline int SendDatagram(SOCKET Sock, const uint8_t* Data, size_t Len, const sockaddr_in& DestAddr) noexcept
		{
			if (Sock == INVALID_SOCKET || Data == nullptr || Len == 0)
			{
				return SOCKET_ERROR;
			}
			return sendto(
				Sock,
				reinterpret_cast<const char*>(Data),
				static_cast<int>(Len),
				0,
				reinterpret_cast<const sockaddr*>(&DestAddr),
				sizeof(DestAddr));
		}

		inline int ReceiveDatagram(SOCKET Sock, uint8_t* Buffer, size_t BufferCap, sockaddr_in& OutSenderAddr) noexcept
		{
			if (Sock == INVALID_SOCKET || Buffer == nullptr || BufferCap == 0)
			{
				return SOCKET_ERROR;
			}
			int AddrLen = sizeof(OutSenderAddr);
			return recvfrom(
				Sock,
				reinterpret_cast<char*>(Buffer),
				static_cast<int>(BufferCap),
				0,
				reinterpret_cast<sockaddr*>(&OutSenderAddr),
				&AddrLen);
		}

		/**
		 * Broadcasts UdpLanDiscoverReq to loopback, INADDR_BROADCAST, and every active interface's
		 * directed subnet broadcast address, waiting up to TimeoutMs for UdpLanDiscoverAck.
		 */
		inline bool DiscoverLanServer(
			uint16_t UdpPort,
			int TimeoutMs,
			uint32_t TimestampMs,
			char* OutIpBuf,
			size_t OutIpCap) noexcept
		{
			if (OutIpBuf == nullptr || OutIpCap == 0)
			{
				return false;
			}
			std::snprintf(OutIpBuf, OutIpCap, "127.0.0.1");

			SOCKET DiscSock = CreateNonBlockingSocket();
			if (DiscSock == INVALID_SOCKET)
			{
				return false;
			}

			sockaddr_in BindAddr{};
			BindAddr.sin_family = AF_INET;
			BindAddr.sin_addr.s_addr = INADDR_ANY;
			BindAddr.sin_port = 0;
			if (bind(DiscSock, reinterpret_cast<sockaddr*>(&BindAddr), sizeof(BindAddr)) == SOCKET_ERROR)
			{
				CloseSocketSafe(DiscSock);
				return false;
			}

			int Broadcast = 1;
			setsockopt(DiscSock, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&Broadcast), sizeof(Broadcast));

			IceBrawlerDSA::DynamicArray<uint8_t> ReqBuf;
			if (!FPacketSerializer::Serialize(EMessageType::UdpLanDiscoverReq, 0, 1, TimestampMs, nullptr, 0, ReqBuf))
			{
				CloseSocketSafe(DiscSock);
				return false;
			}

			auto SendDiscoveryBurst = [&]() noexcept
			{
				sockaddr_in LocalAddr{};
				LocalAddr.sin_family = AF_INET;
				LocalAddr.sin_port = htons(UdpPort);
				inet_pton(AF_INET, "127.0.0.1", &LocalAddr.sin_addr);
				SendDatagram(DiscSock, ReqBuf.RawData(), ReqBuf.Size(), LocalAddr);

				sockaddr_in BcastAddr{};
				BcastAddr.sin_family = AF_INET;
				BcastAddr.sin_port = htons(UdpPort);
				BcastAddr.sin_addr.s_addr = INADDR_BROADCAST;
				SendDatagram(DiscSock, ReqBuf.RawData(), ReqBuf.Size(), BcastAddr);

#if defined(_WIN32)
				INTERFACE_INFO IfList[32]{};
				DWORD BytesReturned = 0;
				if (WSAIoctl(DiscSock, SIO_GET_INTERFACE_LIST, nullptr, 0, IfList, sizeof(IfList), &BytesReturned, nullptr, nullptr) == 0)
				{
					const size_t Count = static_cast<size_t>(BytesReturned) / sizeof(INTERFACE_INFO);
					for (size_t i = 0; i < Count; ++i)
					{
						const u_long Flags = IfList[i].iiFlags;
						if ((Flags & IFF_UP) == 0 || (Flags & IFF_LOOPBACK) != 0 || (Flags & IFF_BROADCAST) == 0)
						{
							continue;
						}
						if (IfList[i].iiAddress.Address.sa_family != AF_INET ||
							IfList[i].iiNetmask.Address.sa_family != AF_INET)
						{
							continue;
						}
						const uint32_t Addr = IfList[i].iiAddress.AddressIn.sin_addr.s_addr;
						const uint32_t Mask = IfList[i].iiNetmask.AddressIn.sin_addr.s_addr;
						const uint32_t DirectedBcast = (Addr | ~Mask);
						if (DirectedBcast == INADDR_BROADCAST || DirectedBcast == 0)
						{
							continue;
						}
						sockaddr_in SubnetAddr{};
						SubnetAddr.sin_family = AF_INET;
						SubnetAddr.sin_port = htons(UdpPort);
						SubnetAddr.sin_addr.s_addr = DirectedBcast;
						SendDatagram(DiscSock, ReqBuf.RawData(), ReqBuf.Size(), SubnetAddr);
					}
				}
#endif
			};

			SendDiscoveryBurst();

			bool bFound = false;
			bool bSentRetry = false;
			const int EffectiveTimeoutMs = (TimeoutMs > 0) ? TimeoutMs : 1;
			const auto StartTime = std::chrono::steady_clock::now();

			while (!bFound)
			{
				const auto ElapsedMs = static_cast<int>(
					std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - StartTime).count());
				const int RemainingMs = EffectiveTimeoutMs - ElapsedMs;
				if (RemainingMs <= 0)
				{
					break;
				}
				if (!bSentRetry && ElapsedMs >= EffectiveTimeoutMs / 2)
				{
					bSentRetry = true;
					SendDiscoveryBurst();
				}

				const int WaitSliceMs = !bSentRetry
					? ((RemainingMs < (EffectiveTimeoutMs / 2 - ElapsedMs + 1)) ? RemainingMs : (EffectiveTimeoutMs / 2 - ElapsedMs + 1))
					: RemainingMs;

				fd_set ReadSet{};
				FD_ZERO(&ReadSet);
				FD_SET(DiscSock, &ReadSet);
				timeval Tv{};
				Tv.tv_sec = WaitSliceMs / 1000;
				Tv.tv_usec = (WaitSliceMs % 1000) * 1000;

				const int Sel = select(0, &ReadSet, nullptr, nullptr, &Tv);
				if (Sel <= 0)
				{
					continue;
				}

				while (true)
				{
					uint8_t RecvBuf[256]{};
					sockaddr_in FromAddr{};
					const int BytesRead = ReceiveDatagram(DiscSock, RecvBuf, sizeof(RecvBuf), FromAddr);
					if (BytesRead <= 0)
					{
						break;
					}
					FPacketHeader Hdr{};
					if (FPacketDeserializer::ValidateHeader(RecvBuf, static_cast<size_t>(BytesRead), Hdr) &&
						static_cast<EMessageType>(Hdr.MessageType) == EMessageType::UdpLanDiscoverAck)
					{
						char IpStr[64]{};
						if (inet_ntop(AF_INET, &FromAddr.sin_addr, IpStr, sizeof(IpStr)) != nullptr)
						{
							std::snprintf(OutIpBuf, OutIpCap, "%s", IpStr);
							bFound = true;
							break;
						}
					}
				}
			}

			CloseSocketSafe(DiscSock);
			return bFound;
		}
	}
}
