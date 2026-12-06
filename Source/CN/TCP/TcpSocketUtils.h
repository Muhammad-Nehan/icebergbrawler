#pragma once

#include <cstddef>
#include <cstdint>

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
	 * Reusable WinSock2 TCP socket helpers shared between the dedicated server and UE5 client.
	 * Note: Include only from .cpp files (never from UHT-processed Unreal headers).
	 */
	namespace TcpUtils
	{
		inline bool SetNonBlocking(SOCKET Sock) noexcept
		{
			if (Sock == INVALID_SOCKET)
			{
				return false;
			}
			u_long NonBlocking = 1;
			return ioctlsocket(Sock, FIONBIO, &NonBlocking) == 0;
		}

		inline void CloseSocketSafe(SOCKET& Sock) noexcept
		{
			if (Sock != INVALID_SOCKET)
			{
				closesocket(Sock);
				Sock = INVALID_SOCKET;
			}
		}

		inline SOCKET CreateListenSocket(uint16_t Port, int Backlog = SOMAXCONN) noexcept
		{
			SOCKET ListenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
			if (ListenSock == INVALID_SOCKET)
			{
				return INVALID_SOCKET;
			}

			int ReuseAddr = 1;
			setsockopt(ListenSock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&ReuseAddr), sizeof(ReuseAddr));
			SetNonBlocking(ListenSock);

			sockaddr_in TcpAddr{};
			TcpAddr.sin_family = AF_INET;
			TcpAddr.sin_addr.s_addr = INADDR_ANY;
			TcpAddr.sin_port = htons(Port);

			if (bind(ListenSock, reinterpret_cast<sockaddr*>(&TcpAddr), sizeof(TcpAddr)) == SOCKET_ERROR ||
				listen(ListenSock, Backlog) == SOCKET_ERROR)
			{
				CloseSocketSafe(ListenSock);
				return INVALID_SOCKET;
			}
			return ListenSock;
		}

		/**
		 * Connects a non-blocking TCP client socket with a bounded select() timeout so the UI thread never stalls.
		 */
		inline SOCKET ConnectClientNonBlocking(
			const char* IpStr,
			uint16_t Port,
			int TimeoutMs,
			sockaddr_in& OutRemoteAddr) noexcept
		{
			OutRemoteAddr = {};
			OutRemoteAddr.sin_family = AF_INET;
			OutRemoteAddr.sin_port = htons(Port);
			if (IpStr == nullptr || inet_pton(AF_INET, IpStr, &OutRemoteAddr.sin_addr) != 1)
			{
				return INVALID_SOCKET;
			}

			SOCKET Sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
			if (Sock == INVALID_SOCKET)
			{
				return INVALID_SOCKET;
			}
			SetNonBlocking(Sock);

			const int ConnRes = connect(Sock, reinterpret_cast<sockaddr*>(&OutRemoteAddr), sizeof(OutRemoteAddr));
			if (ConnRes == SOCKET_ERROR)
			{
				const int Err = WSAGetLastError();
				if (Err != WSAEWOULDBLOCK)
				{
					CloseSocketSafe(Sock);
					return INVALID_SOCKET;
				}
				fd_set WriteSet{};
				FD_ZERO(&WriteSet);
				FD_SET(Sock, &WriteSet);
				timeval Tv{};
				Tv.tv_sec = TimeoutMs / 1000;
				Tv.tv_usec = (TimeoutMs % 1000) * 1000;
				const int Sel = select(0, nullptr, &WriteSet, nullptr, &Tv);
				int SoErr = 0;
				int SoLen = sizeof(SoErr);
				getsockopt(Sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&SoErr), &SoLen);
				if (Sel <= 0 || SoErr != 0)
				{
					CloseSocketSafe(Sock);
					return INVALID_SOCKET;
				}
			}
			return Sock;
		}

		inline bool SendAll(SOCKET Sock, const uint8_t* Data, size_t Len) noexcept
		{
			if (Sock == INVALID_SOCKET || Data == nullptr || Len == 0)
			{
				return false;
			}
			size_t TotalSent = 0;
			while (TotalSent < Len)
			{
				const int Sent = send(
					Sock,
					reinterpret_cast<const char*>(Data + TotalSent),
					static_cast<int>(Len - TotalSent),
					0);
				if (Sent == SOCKET_ERROR)
				{
					if (WSAGetLastError() == WSAEWOULDBLOCK)
					{
						continue;
					}
					return false;
				}
				TotalSent += static_cast<size_t>(Sent);
			}
			return true;
		}
	}
}
