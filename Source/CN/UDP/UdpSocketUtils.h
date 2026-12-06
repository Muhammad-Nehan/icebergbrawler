#pragma once

#include "../Serialization/PacketSerializer.h"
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
		 * Broadcasts UdpLanDiscoverReq to loopback and INADDR_BROADCAST and awaits UdpLanDiscoverAck.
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

			int Broadcast = 1;
			setsockopt(DiscSock, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&Broadcast), sizeof(Broadcast));

			IceBrawlerDSA::TCustomDynamicArray<uint8_t> ReqBuf;
			if (FPacketSerializer::Serialize(EMessageType::UdpLanDiscoverReq, 0, 1, TimestampMs, nullptr, 0, ReqBuf))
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
			}

			bool bFound = false;
			fd_set ReadSet{};
			FD_ZERO(&ReadSet);
			FD_SET(DiscSock, &ReadSet);
			timeval Tv{};
			Tv.tv_sec = TimeoutMs / 1000;
			Tv.tv_usec = (TimeoutMs % 1000) * 1000;
			if (select(0, &ReadSet, nullptr, nullptr, &Tv) > 0)
			{
				uint8_t RecvBuf[256]{};
				sockaddr_in FromAddr{};
				const int BytesRead = ReceiveDatagram(DiscSock, RecvBuf, sizeof(RecvBuf), FromAddr);
				FPacketHeader Hdr{};
				if (BytesRead > 0 &&
					FPacketDeserializer::ValidateHeader(RecvBuf, static_cast<size_t>(BytesRead), Hdr) &&
					static_cast<EMessageType>(Hdr.MessageType) == EMessageType::UdpLanDiscoverAck)
				{
					char IpStr[64]{};
					if (inet_ntop(AF_INET, &FromAddr.sin_addr, IpStr, sizeof(IpStr)) != nullptr)
					{
						std::snprintf(OutIpBuf, OutIpCap, "%s", IpStr);
						bFound = true;
					}
				}
			}

			CloseSocketSafe(DiscSock);
			return bFound;
		}
	}
}
