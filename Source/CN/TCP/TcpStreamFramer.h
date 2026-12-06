#pragma once

#include "../Packets/NetTypes.h"
#include "../ClientServer/ProtocolContract.h"
#include "../../DSA/DataStructures/DynamicArray/CustomDynamicArray.h"
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace IceBrawlerNet
{
	/**
	 * Length-prefixed TCP byte-stream framer.
	 *
	 * Because TCP is an unframed byte stream (partial reads and coalesced packets can arrive in a
	 * single recv() call), FTcpStreamFramer buffers incoming chunks in TCustomDynamicArray and extracts
	 * complete [FPacketHeader][Payload] frames using RemovePrefix() in O(n) single pass.
	 */
	class FTcpStreamFramer
	{
	public:
		enum class EFramePopResult : uint8_t
		{
			NeedMoreData = 0,
			PacketReady = 1,
			InvalidStream = 2
		};

		void AppendBytes(const uint8_t* Data, size_t Length)
		{
			if (Data == nullptr || Length == 0)
			{
				return;
			}
			for (size_t i = 0; i < Length; ++i)
			{
				Buffer.PushBack(Data[i]);
			}
		}

		EFramePopResult TryPopPacket(
			FPacketHeader& OutHeader,
			IceBrawlerDSA::TCustomDynamicArray<uint8_t>& OutPayload)
		{
			OutPayload.Clear();
			if (Buffer.Size() < sizeof(FPacketHeader))
			{
				return EFramePopResult::NeedMoreData;
			}

			std::memcpy(&OutHeader, Buffer.RawData(), sizeof(FPacketHeader));
			if (OutHeader.Magic != PACKET_MAGIC || OutHeader.PayloadLength > MAX_FRAMED_TCP_PAYLOAD_BYTES)
			{
				Buffer.Clear();
				return EFramePopResult::InvalidStream;
			}

			const size_t TotalPacketSize = sizeof(FPacketHeader) + OutHeader.PayloadLength;
			if (Buffer.Size() < TotalPacketSize)
			{
				return EFramePopResult::NeedMoreData;
			}

			if (OutHeader.PayloadLength > 0)
			{
				OutPayload.Reserve(OutHeader.PayloadLength);
				const uint8_t* PayloadPtr = Buffer.RawData() + sizeof(FPacketHeader);
				for (size_t i = 0; i < OutHeader.PayloadLength; ++i)
				{
					OutPayload.PushBack(PayloadPtr[i]);
				}
			}

			Buffer.RemovePrefix(TotalPacketSize);
			return EFramePopResult::PacketReady;
		}

		void Clear() noexcept
		{
			Buffer.Clear();
		}

		size_t BufferedBytes() const noexcept
		{
			return Buffer.Size();
		}

	private:
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> Buffer;
	};
}
