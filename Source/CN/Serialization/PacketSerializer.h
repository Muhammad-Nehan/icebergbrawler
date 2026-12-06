#pragma once

#include "../Packets/NetTypes.h"
#include "../../DSA/DataStructures/DynamicArray/CustomDynamicArray.h"
#include <cstdint>
#include <cstring>

namespace IceBrawlerNet
{
	/**
	 * Binary packet serializer producing contiguous byte frames [FPacketHeader][Payload].
	 * Uses IceBrawlerDSA::TCustomDynamicArray rather than std::vector for zero STL overhead.
	 */
	class FPacketSerializer
	{
	public:
		static bool Serialize(
			EMessageType Type,
			uint32_t PlayerId,
			uint32_t Sequence,
			uint32_t TimestampMs,
			const void* Payload,
			uint16_t PayloadLength,
			IceBrawlerDSA::TCustomDynamicArray<uint8_t>& OutBuffer)
		{
			if (PayloadLength > 0 && Payload == nullptr)
			{
				return false;
			}

			OutBuffer.Clear();
			OutBuffer.Reserve(sizeof(FPacketHeader) + PayloadLength);

			FPacketHeader Header{};
			Header.Magic = PACKET_MAGIC;
			Header.MessageType = static_cast<uint16_t>(Type);
			Header.PayloadLength = PayloadLength;
			Header.PlayerId = PlayerId;
			Header.SequenceNumber = Sequence;
			Header.TimestampMs = TimestampMs;

			const uint8_t* HeaderBytes = reinterpret_cast<const uint8_t*>(&Header);
			for (size_t i = 0; i < sizeof(FPacketHeader); ++i)
			{
				OutBuffer.PushBack(HeaderBytes[i]);
			}

			const uint8_t* PayloadBytes = reinterpret_cast<const uint8_t*>(Payload);
			for (uint16_t i = 0; i < PayloadLength; ++i)
			{
				OutBuffer.PushBack(PayloadBytes[i]);
			}

			return true;
		}

		template <typename T>
		static bool SerializeStruct(
			EMessageType Type,
			uint32_t PlayerId,
			uint32_t Sequence,
			uint32_t TimestampMs,
			const T& StructData,
			IceBrawlerDSA::TCustomDynamicArray<uint8_t>& OutBuffer)
		{
			return Serialize(
				Type,
				PlayerId,
				Sequence,
				TimestampMs,
				&StructData,
				static_cast<uint16_t>(sizeof(T)),
				OutBuffer);
		}
	};

	/**
	 * Binary packet deserializer validating magic signature, frame bounds, and typed struct sizes.
	 */
	class FPacketDeserializer
	{
	public:
		static bool ValidateHeader(const uint8_t* Data, size_t ByteCount, FPacketHeader& OutHeader)
		{
			if (Data == nullptr || ByteCount < sizeof(FPacketHeader))
			{
				return false;
			}
			std::memcpy(&OutHeader, Data, sizeof(FPacketHeader));
			if (OutHeader.Magic != PACKET_MAGIC)
			{
				return false;
			}
			if (ByteCount < sizeof(FPacketHeader) + OutHeader.PayloadLength)
			{
				return false;
			}
			return true;
		}

		template <typename T>
		static bool ExtractPayload(const uint8_t* Data, size_t ByteCount, FPacketHeader& OutHeader, T& OutStruct)
		{
			if (!ValidateHeader(Data, ByteCount, OutHeader))
			{
				return false;
			}
			if (OutHeader.PayloadLength != sizeof(T))
			{
				return false;
			}
			std::memcpy(&OutStruct, Data + sizeof(FPacketHeader), sizeof(T));
			return true;
		}
	};
}
